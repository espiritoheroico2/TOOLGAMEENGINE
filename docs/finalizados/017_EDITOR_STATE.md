# Processo 017 — `editor_state.hpp`: aplicar a lei 13

Aberto em 24/12/2026. Commit-base `a06e68c` mais as mudanças locais, sem commit.

## 1. Pedido do João

"tem mais codigos gigantes com mais de 3mil linhas ? se houver, manda pro juiz aplicar a lei"

Antes, ele já tinha dito: "acredito que só diminuir linhas não seja a solução mas separar partes do codigo em outras classes, ou arquivos separados".

## 2. Réu

`apps/editor/editor_state.hpp`, 3.660 linhas. Fora: `gpu_renderer.hpp` (018) e os arquivos entre 1.200 e 3.000 linhas (onda 5 do plano 19).

## 3. Provas

- Contagem de 24/12: 3.660 linhas; o limite é 1.200.
- `renderScene` começa na linha 2091 e tem 1.297 linhas; o limite de função é 80.
- 50 arquivos de código o incluem, então quase todo `.cpp` do editor recompila quando ele muda.

## 4. Acusações

| # | Acusação | Prova |
|---|---|---|
| A1 | Três vezes o limite de linhas | Contagem |
| A2 | `renderScene` tem 16 vezes o limite de função | Linha 2091 |
| A3 | Um objeto só guarda quase todo o estado do editor | Plano 19, seção 5 |

## 5. Leis em jogo

13 (arquivo), 14, 23, 34 (função), 74. A 47 e a 56 saíram: não há defeito a corrigir, e a prova é o comportamento continuar igual.

## 6. Defesa

O arquivo já caiu de 3.753 para 3.660 linhas. A divisão tem plano, mas ficou atrás do jogo 2D na fila.

## 7. Plano (é isto que se julga)

**Dono:** quem coordena. Base: etapas 3 a 5 do [plano 01](../planos/01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md) e seção 5 do [plano 19](../planos/19_PLANO_DIVISAO_E_LEIS.md).

| Passo | O que sai | Aceite |
|---|---|---|
| 1a | Câmera da Scene: classe `SceneCamera` em `scene_camera.hpp`, que o `Editor` possui. Leva órbita, navegação livre e `sceneView2D` (é ela que decide a projeção). `applyScene2DProfile` fica no `Editor` e só liga o campo. `mouseDX`, `mouseDY` e `flyChanged` vão junto: são a entrada do voo. A classe não conhece a cena: a distância de desenho entra como parâmetro de `sceneCamera(drawDistance)`, e o foco vira `focusOn(ponto, raio)`. Quem calcula ponto e raio a partir do objeto (`worldMat`, `worldPos`) continua sendo o `Editor` | Teste novo da classe sozinha (órbita, voo, foco, 2D); autoteste igual; nenhum desses campos continua no `Editor` |
| 1b | Criação e cópia: `ObjectFactory`, em `object_factory.hpp/.cpp`. Não tem estado próprio; recebe a cena e o projeto | Duplicar, desfazer e apagar iguais; o autoteste cobre os três |
| 2 | `renderScene`, nas três partes do plano 01 (caminhos de GPU e CPU; BVH de ray tracing; preparo e recorte). As assinaturas de sombra saem aqui, numa classe `ShadowSignatures`, porque dependem do cache que esta função reinicia | `renderScene` até 150 linhas; imagens iguais nas três APIs; tempo do quadro dentro da variação de três medidas |
| 3 | O que sobrar, até o arquivo ficar abaixo de 1.200 linhas | Lei 13 cumprida; tempo de recompilar medido antes e depois |

Regra: mover texto para outro arquivo sem levar o estado junto não conta como divisão.

## 8. Não verificado

- Quem lê e quem escreve cada campo dos grupos do passo 1.
- Se o passo 1 precisa das imagens de referência.

## 9. Quem pode editar

**Passo 1a liberado ao Juiz (24/12/2026)**, com o código do lote 2 parado. Arquivos:

- `apps/editor/editor_state.hpp` (só a câmera), o novo `scene_camera.hpp` e o novo `tests/test_scene_camera.cpp`;
- só as linhas de chamada em: `editor_view_scene.cpp`, `console_commands.hpp`, `console_host_cmds.cpp`, `editor_menu_controller.hpp`, `assets_panel.hpp`, `view_overlays.hpp`, `main.cpp`, `selftest_play.cpp`, `selftest_project.cpp`, `selftest_render.cpp` e qualquer outro que use esses campos, menos os listados abaixo.

Fora do alcance, porque outros subagentes escrevem neles: `sprite_editor_panel.hpp`, `sprite_sheet_overlay.hpp`, `editor_play.cpp`, `physics2d_events.hpp`, `components.hpp` e `CMakeLists.txt` (a coordenação registra o teste).

## 10. Sentença e resposta

**Primeiro julgamento (24/12/2026): REPROVADO.** As assinaturas de sombra estavam no passo errado, faltava a lei 34 e duas leis foram citadas por engano. A coordenação conferiu no código; os três pontos procedem e o plano acima já foi corrigido.

- **Ordem aceita:** 1a (câmera, 13 campos e 6 funções), 1b (criação e cópia, mais de 90 chamadas em cerca de 25 arquivos) e 2.
- **Denúncia recusada:** o Juiz disse que o plano 01 está desatualizado porque `renderScene` começa na linha 2091. O plano fala do fim da função, que vai até perto da 3388.

**Segundo julgamento: REPROVADO** só no passo 1a, por duas lacunas: o destino de três campos e as dependências da cena. As duas foram fechadas no plano. O Juiz retirou a denúncia sobre o plano 01, mantendo que o intervalo escrito lá é impreciso.

**Terceiro julgamento: passo 1a APROVADO.** Não verificado pelo Juiz: a lista de chamadas em `main.cpp` e `editor_view_scene.cpp`, e se o foco mantém o comportamento do voo livre no código real. Os dois entram no teste da classe.

## Execução do passo 1a (24/12/2026)

Feita pelo Juiz. `editor_state.hpp`: 3.660 → 3.612 linhas; a câmera virou `SceneCamera` (`scene_camera.hpp`, 82 linhas), com 34 verificações em `tests/test_scene_camera.cpp`. 115 usos trocados, em 11 arquivos.

A coordenação leu o diff do `editor_state.hpp` e registrou o teste no CMake. O roteiro automático do Juiz apagaria 19 campos que não eram da câmera; a coordenação avisou antes e eles ficaram.

**Não verificado ainda:** build completo e autotestes (vão no build 32).

---

## 11. Plano do Passo 1b (`ObjectFactory`) + Redução de `scenes_spriteui.hpp` (< 1.200L)

**Data:** 26/12/2026 | **Autor:** Painter (Leon) | **Juiz:** Juiz-2 (`f914a5ba-d4c3-47ff-99ef-870ee5b0720b`) | **Base:** `990c90c`

### 11.1 Quick-Win Lei 13 — `apps/editor/scenes_spriteui.hpp` (1.215L -> ~1.161L)
- **Problema:** `apps/editor/scenes_spriteui.hpp` tem `1.215` linhas (15 linhas acima do teto de `1.200L` da Lei 13).
- **Extração SOLID:**
  - Criar `apps/editor/scenes_spriteui_style.hpp` (`<= 80L`, bem abaixo de `120L`), recebendo o bloco coeso de medidas e helpers de cor/estilo das linhas `61-114` de `scenes_spriteui.hpp`:
    - `struct Theme`
    - `using Colors = editor::file_panel_colors::Colors;` e `PaletteColors()`
    - `ClearTint()` e `Srgb(...)`
  - Em `apps/editor/scenes_spriteui.hpp`: incluir `"scenes_spriteui_style.hpp"` e remover as linhas `61-114`.
  - **Resultado esperado:** `scenes_spriteui.hpp` cai de `1.215L` para `~1.161L` (`< 1.200L`), **eliminando 1 monólito inteiro** da dívida conhecida da Lei 13 (de 13 casos para 12).
  - **Funções > 80L em `scenes_spriteui.hpp`:** `Frame` (112L), `handleClick` (82L), `addContent` (168L) — **intactas**.
  - **Teste:** `Editor.ScenesView` (`apps/editor/tests/test_scenes_view.cpp`) continua cobrindo `Theme`, `PaletteColors` e layout sem alteração de comportamento.

### 11.2 Passo 1b — `ObjectFactory` (`apps/editor/object_factory.hpp` / `apps/editor/object_factory.cpp`)
- **Problema:** `apps/editor/editor_state.hpp` tem `3.540L` (Lei 13), misturando estado global do editor com toda a fábrica de criação/cópia de entidades (`:1270-1447`).
- **Extração SOLID (sem estado próprio, funções `<= 80L`, zero mudança de comportamento):**
  - **Novos arquivos:**
    - `apps/editor/object_factory.hpp` (`<= 60L`): declara `struct ObjectFactory` (stateless, recebe `tool::Scene&`, `const Project&`, e `Editor&` apenas onde precisa de `collectSubtree`/`setParent`/`isEntityManager` em `duplicate`).
    - `apps/editor/object_factory.cpp` (`<= 160L`): implementa os métodos (todos `<= 30L <= 80L`):
      - `make(tool::Scene&, const char* name, bool withTransform)`
      - `makeMesh(...)`, `makeSprite(...)`, `makeCamera(...)`, `makeCamera2D(...)`, `makeCanvas(...)`, `makeGlobalLight(...)`, `makePointLight(...)`, `makeAudio(...)`
      - `attachScript(...)`, `cloneScript(...)`, `releaseScript(...)`
      - `duplicate(Editor&, tool::Entity e, bool shareScript)`
  - **Em `apps/editor/editor_state.hpp`:**
    - Inclui `"object_factory.hpp"`.
    - Os métodos `make*`, `attachScript`, `cloneScript`, `releaseScript`, `makeScriptUnique` e `duplicate` permanecem como **encaminhadores de 1 linha** para `ObjectFactory::...` (preservando 100% dos ~90 callers existentes sem risco de regressão).
    - **Redução esperada em `editor_state.hpp`:** de `3.540L` para `~3.435L` (`-105L`).
    - `renderScene` (`:2015`, 1.299L) — **não será tocada** (fica para o Passo 2).
  - **Em `apps/editor/CMakeLists.txt`:**
    - Registrar `object_factory.cpp` em `tool_editor_state` (`:8`) e o novo teste unitário `apps/editor/tests/test_object_factory.cpp` (`Editor.ObjectFactory`).
  - **Fora de escopo (proibido tocar):** `gpu_renderer.hpp`, `diligent_device.cpp`, `soft_renderer.hpp`.

### 11.3 Testes e Verificações Previstas

---

## 12. Plano Final — Extração de `renderScene()`, `ShadowSignatures` e Fechamento da Lei 13 (< 1.200L)

> **Data:** 27/12/2026 · **Status:** **PLANO PRONTO PARA JULGAMENTO DO JUIZ** (nenhum arquivo C++ editado ainda).
> **Base atual medida:** `apps/editor/editor_state.hpp` = **1.995 linhas** (`renderScene` em L1122–L1910 = **789 linhas**); `tests/test_render.cpp` = **1.410 linhas**.

### 12.1 Objetivo e Resultado de Linhas Esperado

Tirar `apps/editor/editor_state.hpp` da Lei 13 (`<= 1.200L`) e zerar a dívida de `tests/test_render.cpp`, **sem alterar nenhuma assinatura pública do `Editor` nem comportamento visual/funcional**, com todas as funções novas `<= 80L` (Lei 34).

| Arquivo | Linhas hoje | Linhas após | Papel |
|---|---:|---:|---|
| `apps/editor/editor_state.hpp` | **1.995** | **~1.180** | Só declaração de `renderScene(...)` + membro `ShadowSignatures shadowSigs;` |
| `apps/editor/shadow_signatures.hpp` *(novo)* | 0 | ~75 | Classe pura `ShadowSignatures` (sem GPU/SDL), encapsulando `sigGpu`, `sigCpu[2]`, `psigCpu[2]` e flags |
| `apps/editor/editor_render_scene.cpp` *(novo)* | 0 | ~790 (em funções <= 80L) | Corpo de `Editor::renderScene(...)` fatiado em helpers privados/internos |
| `apps/editor/tests/test_shadow_signatures.cpp` *(novo)* | 0 | ~90 | Teste unitário CPU-only para `ShadowSignatures` (`Editor.ShadowSignatures`) |
| `apps/editor/editor_api_init.cpp` (L231) | 1 linha | 1 linha | `sigGpuValid = false;` → `shadowSigs.invalidateGpu();` (único uso externo encontrado no repo) |
| `apps/editor/CMakeLists.txt` | +2 linhas | +2 linhas | Registrar `editor_render_scene.cpp` em `tool_editor_state` e `test_shadow_signatures.cpp` no `ctest` |

### 12.2 Desenho de `ShadowSignatures` (`apps/editor/shadow_signatures.hpp`)

Campos migrados de `editor_state.hpp`:
- Linha `379`: `sigGpu`, `sigCpu[2]`, `sigGpuValid`, `sigCpuValid[2]`
- Linha `549`: `psigCpu[2]`, `psigCpuValid[2]`

Interface mínima (sem alocação, sem GPU, `<= 80L` total):
```cpp
namespace editor {

struct ShadowSignatures {
  std::uint64_t gpu = 0;
  bool gpuValid = false;
  std::array<std::uint64_t, 2> cpu{0, 0};
  std::array<bool, 2> cpuValid{false, false};
  std::array<std::uint64_t, 2> pointCpu{0, 0};
  std::array<bool, 2> pointCpuValid{false, false};

  void invalidateGpu() noexcept { gpuValid = false; }
  void invalidateView(int vi) noexcept {
    if (vi < 0 || vi >= 2) return;
    gpuValid = false;
    cpuValid[static_cast<std::size_t>(vi)] = false;
  }
  void invalidatePoint(int vi) noexcept {
    if (vi >= 0 && vi < 2) pointCpuValid[static_cast<std::size_t>(vi)] = false;
  }
  bool matchesCpu(int vi, std::uint64_t sig) const noexcept;
  bool matchesPointCpu(int vi, std::uint64_t sig) const noexcept;
  void recordGpu(std::uint64_t sig) noexcept;
  void recordCpu(int vi, std::uint64_t sig) noexcept;
  void recordPointCpu(int vi, std::uint64_t sig) noexcept;
};

} // namespace editor
```

**Callers externos verificados (`Select-String` em `apps/editor/*.hpp,*.cpp`):**
- Único caller fora de `renderScene()`: `apps/editor/editor_api_init.cpp:231` (`sigGpuValid = false;` → `shadowSigs.invalidateGpu();`).

### 12.3 Fatiamento de `Editor::renderScene(...)` (`apps/editor/editor_render_scene.cpp`)

O bloco `editor_state.hpp:1122-1910` (789 linhas) é movido para `apps/editor/editor_render_scene.cpp` mantendo a assinatura `const tool::u8* Editor::renderScene(const tool::Camera& cam, int w, int h, int vi, std::size_t gameGridSlot)` intacta, decomposto em helpers coesos **todos <= 80 linhas** (Lei 34):

1. `prepareSceneLightsAndWindows(...)` — `collectLights`, ajuste `cam.ortho`/`meshStudioView`, `windows`, atualização de `shadowSigs` (`L1127–L1175`).
2. `emitObjectDrawables(...)` — despacho de `MeshRenderer` (subnós/parts, `MeshSlotsComp`, malha LOD/override + `applyLocalSssToMaterial` + `applyUvChecker`, `L1180–L1233`).
3. `collectEmissiveTriangles(...)` — extração dos triângulos emissivos `rt2Emissive_` (`L1234–L1255`).
4. `syncGpuCullAndMotion(...)` — `setGpuCulling` e `gpuMotion` (`L1256–L1280+`).
5. `syncLightPrismBvh(...)` — atualização de `rtSig_`, `rtFlat_`, `setLightPrismBvh` (`L1535–L1630`).
6. `renderSceneGpuPath(...)` — submissão ao `gpu`, atualização de `shadowSigs.recordGpu(...)` e contadores de profiler.
7. `renderSceneCpuPath(...)` — caminho `SoftRenderer`, checagem `matchesCpu`/`matchesPointCpu`, `setRayTracingFx` e contadores (`L1855–L1910`).
8. `Editor::renderScene(...)` — orquestrador curto (`<= 60L`) chamando os helpers na mesma ordem exata de execução.

### 12.4 Teste Unitário Novo (`apps/editor/tests/test_shadow_signatures.cpp`)

Teste headless CPU-only registrado como `Editor.ShadowSignatures`:
- Estado inicial inválido (`gpuValid == false`, `cpuValid[0..1] == false`, `pointCpuValid[0..1] == false`).
- `recordGpu` + `invalidateGpu`.
- `recordCpu(0, 0xA)` não invalida nem casa com vista `1`; `matchesCpu(0, 0xA)` verdadeiro e `0xB` falso.
- `invalidateView(0)` limpa `gpuValid` e `cpuValid[0]` mantendo `cpuValid[1]`.
- `recordPointCpu` + `invalidatePoint` isolados por vista e protegidos contra índice fora de `0..1` (`-1`, `2`).

### 12.5 Plano Enxuto para `tests/test_render.cpp` (1.410L → 2 arquivos <= 800L)

1. Manter `tests/test_render.cpp` com as linhas `1–745` (`math_*`, `lightrig_*`, `rhi_*`, `soft_renderer_*`, `shadows_*`, `postfx_*`, `upscale_*`, `fxaa_*`, `texture_*`, `occlusion_*`, `bloom_*`, `mipmap_*` → **~745L**, `<= 800L`).
2. Mover as linhas `746–1410` para `tests/test_render_lighting.cpp` (`rhi_null_sampler_and_mips`, `restir_*`, `shadow_atlas_*`, `cascade_cache_*`, `probe_grid_*`, `tonemap_*`, `lighting_*`, `sss_*`, `entity_manager_proxy_params_*`, `rhi_null_device_mrt_*` → **~665L**, `<= 800L`).
3. Registrar `test_render_lighting.cpp` no target `tool_tests` em `tests/CMakeLists.txt` (sem alterar nenhum `TEST(...)` nem `CHECK(...)`).
4. Validar que `tool_tests` e `Core.SingleThread` mantêm a mesma contagem de testes e que `check_laws.py` cai de `13: 5` para **`13: 3`** (com `editor_state.hpp` e `test_render.cpp` fora da Lei 13).

### 12.6 Critérios de Aceite e Rollback

- [ ] `apps/editor/editor_state.hpp <= 1.200L` (previsto `~1.180L`).
- [ ] Todas as funções novas em `editor_render_scene.cpp` e `shadow_signatures.hpp` com `<= 80L` (Lei 34).
- [ ] `check_laws.py` sem pioras (`13` caindo de `5` para `3`); `check_include_cycles.py` com `0 ciclos`.
- [ ] `Editor.ShadowSignatures`, `editor_selftest` (1.647/1.647) e `ctest` (200/200) verdes.
- [ ] Comparação visual (D3D12/Vulkan/OpenGL) idêntica antes e depois.
- **Como reverter:** um único revert do lote (`editor_render_scene.cpp`, `shadow_signatures.hpp`, `test_shadow_signatures.cpp`, `editor_state.hpp`, `editor_api_init.cpp:231`, `CMakeLists.txt` e `test_render_lighting.cpp`).
- `apps/editor/tests/test_object_factory.cpp` (`<= 80L`): testa `ObjectFactory::make`, `makeMesh`, `makeCamera` (criação automática do filho `Audio Listener` + tag `Principal`), `makeCamera2D`, `makeCanvas`, `makeGlobalLight`, `makePointLight`, `makeAudio`.
- Após `SENTENÇA: APROVADO`: rodar `python tools/leis/check_laws.py` e `python tools/leis/function_lines.py` em todos os arquivos criados/editados (sem builds e sem git de escrita).
- **NÃO VERIFICADO (regra do ciclo):** compilação e execução de `ctest` aguardam janela de build do Coordenador.
