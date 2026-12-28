# Processo 079 — glTF Skins e Animações — Etapa 1 (Somente Importador CPU) (`C1` / `SK-22`)

> **Data:** 28/12/2026 · **Autor:** Seeker-2 · **Status:** **PLANO PRONTO PARA JULGAMENTO DO JUIZ** (somente leitura; zero C++/HLSL/CMake editado durante a build).
> **Escopo desta etapa:** **somente parse e dados em CPU** em `engine/assets/include/tool/assets/gltf.hpp` + reutilização das estruturas existentes de `engine/anim/`. **Skinning na GPU (SSBO/vertex shader) fica para a Etapa 2.**

---

## 1. Lacunas Reais Confirmadas em `engine/assets/include/tool/assets/gltf.hpp`

- **`L458`:** `if (!d.json["animations"].items().empty()) res.model.warnings.push_back("animacoes ignoradas (ainda nao suportadas)");`
- **`L459`:** `if (!d.json["skins"].items().empty()) res.model.warnings.push_back("skins/ossos ignorados");`
- **`L255-269`:** texturas embutidas (`data:` / `bufferView` de GLB) retornam vazio e marcam `d.skippedTexture = true`; `metallicRoughnessTexture` e `occlusionTexture` também são ignoradas (`L268`).

---

## 2. Estruturas de Dados (reutilizar `engine/anim/`, zero duplicação)

- **`engine/assets/include/tool/assets/model.hpp`:** adicionar campos opcionais em `ModelData` (default vazios, zero impacto em OBJ/FBX e cenas antigas):
  - `std::vector<ImportedSkin> skins;` (`name`, `joints` indices de nó, `inverseBindMatrices` `Mat4` em row/col-major alinhada com `tool::Mat4`, `skeletonRoot`).
  - `std::vector<ImportedAnimClip> animations;` (`name`, `duration`, `channels`: `targetNode`, `path` = `Translation`/`Rotation`/`Scale`, `interpolation` = `Step`/`Linear`/`CubicSpline`, `times`, `values`).
  - `std::vector<EmbeddedImage> embeddedImages;` (`mime`, `bytes` para `bufferView` GLB ou `data:` base64).
  - Em `ModelPart`: `std::string metallicRoughnessTex;` e `std::string occlusionTex;` (strings vazias quando ausentes).
- **Compatibilidade com `engine/anim/rig.hpp` e `clip.hpp`:** criar helper puro `toAnimRig(const ModelData&)` / `toAnimClip(const ImportedAnimClip&)` em header novo `engine/assets/include/tool/assets/gltf_anim_adapter.hpp` (`<= 75L`) para evitar acoplamento circular entre `tool::assets` e `tool::anim`.

---

## 3. Passos Cirúrgicos em `gltf.hpp` (funções `<= 80L`, Lei 34)

1. **`parseSkins(Doc& d)` (`<= 60L`, chamada antes de `L458`):**
   - Ler `d.json["skins"]`: `name`, `skeleton` (opcional), `joints[]` (validar `indexOk` contra `nodes.size()`).
   - Se `inverseBindMatrices` existir, usar o helper de accessor existente em `gltf.hpp:158-182` exigindo `type == "MAT4"`, `componentType == 5126` (`float`) e `count == joints.size()`; se ausente, preencher identidade (`Mat4::identity()`).
   - Capturar `JOINTS_0` (unsigned byte/short → `u16[4]`) e `WEIGHTS_0` (float/u8/u16 normalizados → `f32[4]`, renormalizando se soma `> 0`) na primitiva quando presentes (`ModelPart::joints`, `ModelPart::weights`).
2. **`parseAnimations(Doc& d)` (`<= 70L`, chamada antes de `L458`):**
   - Para cada entrada em `d.json["animations"]`: ler `samplers[]` (`input` = timestamps `SCALAR float`, `output` = `VEC3` para T/S ou `VEC4` para R, `interpolation` default `"LINEAR"`).
   - Validar `times.size() == values.size() / comps` e monotonicidade não-decrescente; em `CubicSpline`, validar `values.size() == times.size() * comps * 3`.
   - Para cada `channel`: validar `target.node` (`indexOk`) e `target.path` (`translation`/`rotation`/`scale`); ignorar `weights` (morph targets) com aviso único.
3. **`parseEmbeddedTexture(Doc& d, const tool::Json& texObj)` (`<= 45L`, em `L255`):**
   - Se `img["bufferView"]` existir (GLB): extrair fatia `[bvOff, bvOff + bvLen)` validando `checkedAdd` contra `d.buffers[0].size()`, armazenar em `d.model->embeddedImages` e retornar URI interna `"embedded://<idx>"`.
   - Se `uri` começar com `"data:"`: decodificar base64 e retornar `"embedded://<idx>"`.
4. **`metallicRoughnessTexture` e `occlusionTexture` (`L265-269`):**
   - Preencher `part.metallicRoughnessTex` e `part.occlusionTex` usando `texturePath(d, ...)` em vez de setar `d.skippedTexture = true`.
   - Remover os avisos de `L458-459` quando `skins`/`animations` forem parseados com sucesso (manter aviso apenas para features ainda ignoradas, ex.: morph targets).

---

## 4. Fixtures de Teste (inline, CPU-only, sem GPU nem arquivos externos)

Adicionar `tests/test_gltf_skins_anims.cpp` (ou estender `tests/test_import_models.cpp`) com **3 fixtures glTF mínimas inline em string**:
1. **`gltf_parses_skin_joints_and_ibm`:** triângulo de 3 vértices com 2 nós (`Root`, `Bone1`), `skins[0]` com `joints: [0, 1]`, `inverseBindMatrices` em `data:application/octet-stream;base64,...` (2 `MAT4` válidas), `JOINTS_0` e `WEIGHTS_0`. Verifica `skins.size() == 1`, `joints == {0, 1}`, IBM exata e soma dos pesos `== 1.0`.
2. **`gltf_parses_animation_trs_channels`:** 1 clipe `"Walk"` com 2 keyframes (`0.0s`, `1.0s`), canais `translation` (`VEC3`) e `rotation` (`VEC4`). Verifica `duration == 1.0f`, interpolação `Linear` e contagem de keyframes.
3. **`gltf_parses_mr_occlusion_and_rejects_bad_accessor`:** material com `metallicRoughnessTexture` e `occlusionTexture` externas populadas corretamente; acessor de IBM com `count` divergente retorna erro explícito sem crash/UB.

---

## 5. Verificadores Finais e Critérios de Aceite
- `python tools/leis/check_laws.py` (`13: 2`, `pioras: 0`).
- `python tools/leis/function_lines.py engine/assets/include/tool/assets/gltf.hpp` (funções novas `<= 80L`, Lei 34).
- `python tools/editor/check_include_cycles.py` (`0 ciclos`).
- Os 3 testes inline verdes em `tool_tests` e `Core.SingleThread`, sem alterar comportamento de modelos estáticos sem `skins`/`animations`.
- **Etapa 2 (fora deste plano):** SSBO `matrixPalette` + LBS no vertex shader (Leis 76–77).
