# Revisao Pos-Juiz — Lote 074..079 (Somente Leitura)

**Data:** 2026-12-28
**Runtime:** Gemini/Hydrogen (Medium)
**Modo:** 100% somente leitura de codigo (zero edicao C++/HLSL/CMake/`BUGCOUT.md`)

## Verificacoes estaticas globais

- `python tools/leis/check_laws.py`: `Divida conhecida (lei: casos): 13: 2, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`
- `python tools/tests/check_engine_invariants.py`: 0 erros (7 invariantes OK)
- `python tools/shaders/check_bindings.py`: Bindings sem conflito (HLSL por variante e GLSL por arquivo)
- `python tools/shaders/check_mirror.py`: 24 shaders espelhados, 0 divergentes
- `python tools/shaders/build_glsl.py --check`: GLSL em dia com HLSL (43 arquivos)
- `python tools/editor/check_include_cycles.py`: 595 arquivos, 0 ciclos de include
- `python tools/editor/check_translations.py`: `es: 1573` (0 sem traducao), `pt-BR: 1573` (0 sem traducao)

---

## Achados Criticos / Bugs Antes da Build

1. **[BLOQUEANTE / BUG DE RUNTIME — Processo 077]** `apps/editor/view_overlays.hpp:318-319` (`drawCanvasAnchorMarkers`):
   - Chamada atual:
     `out.line({cx - 5.f, cy}, {cx + 5.f, cy}, col, 1.5f);`
     `out.line({cx, cy - 5.f}, {cx, cy + 5.f}, col, 1.5f);`
   - Assinatura real em `apps/editor/view_shapes.hpp:73`:
     `void line(Pixel a, Pixel b, float thickness, Color col)`
   - **Efeito:** argumentos `(col, 1.5f)` estao invertidos; como `Color` e `uint32_t` e `thickness` e `float`, compila com conversao implicita passando `col` (~3e9 px) como espessura e `1` como cor! Corrigir para `out.line(..., 1.5f, col);`.

2. **[RISCO DE ABI — Processo 074]** `engine/core/include/tool/core/native_script_api.hpp:7,21` + `apps/editor/script_host.hpp:636-637`:
   - `TOOL_SCRIPT_API_VERSION` subiu para `10u` e `uint32_t structSize;` foi inserido na **segunda posicao** do `struct ToolScriptCtx` (logo apos `apiVersion`), deslocando `entityIndex`, `entityGen`, `name`, `pos`, `rot`, `scale` e todos os ponteiros de callback.
   - **Risco:** DLLs de scripts ja compiladas na ABI 1..9 que nao forem recompiladas lerao `entityIndex` no offset errado (crash/UB). Garantir recompilacao de DLLs antigas ou validacao de `apiVersion` na carga.

3. **[RISCO MENOR — Processo 077]** `apps/editor/narrative_codegen.hpp:213-216` (`emitCustomActionNode`):
   - `lhs` ja passou por `escapeCppString(arg.substr(0, bar))` na linha `205`; na linha `214`, `escapeCppString(lhs.empty() ? arg : lhs)` aplica **double-escaping** quando `lhs` nao esta vazio e contem `\` ou `"`.

---

## Revisao por Processo

### 1. Processo `074`
- **`editor_settings_rows.cpp:103` (`A13`):** `if (fgOk)` oculta `kOptFrameGen` quando Frame Generation nao e suportado — **OK**.
  - **Lei 34:** `apps/editor/editor_settings_rows.cpp:349` (`addAdvancedLightRows`) tem **89 linhas** (`> 80L`, pre-existente).
- **`native_script_api.hpp:7,21` + `script_host.hpp:637` (`C3`):** ABI 10 + `structSize` preenchido; atencao ao risco de offset em DLLs pre-ABI 10 (acima).
- **`.github/workflows/ci.yml:1-40` (`E1`):** roda todos os 9 checks estaticos no Ubuntu + `cmake --preset dev -DTOOL_BUILD_TESTS=ON -DTOOL_CXX23=ON` e `ctest --test-dir build/dev -C Release --parallel 4` no Windows; preset `"dev"` confirmado em `CMakePresets.json:42,149,216` (`binaryDir: build/dev`).
- **Bugs residuais do `074` ainda em aberto em `docs/referencia/BUGCOUT.md` (precisam de ataque em codigo):**
  - `BUG-288` (Aberto, `BUGCOUT.md:78`): compilacao de script trava editor fora do MCP.
  - `BUG-035` (Aberto, `BUGCOUT.md:84`): modos de depuracao "Irradiance" e "Probe State" com cor fixa.
  - `BUG-039` (Parcial, `BUGCOUT.md:86`): vigia de arquivos nao recarrega textura que falhou ao carregar.
  - `BUG-047` (Parcial, `BUGCOUT.md:87`): `export_panel.hpp:87` usa `std::async`, falta barra/Cancelar.
  - `BUG-051` (Aberto, `BUGCOUT.md:90`): teste de oclusao no Vulkan intermitente.
  - `BUG-053` (Parcial, `BUGCOUT.md:92`): pedaco de voxel sem malha nao selecionavel com clique.
  - `BUG-057` (Aberto, `BUGCOUT.md:95`): teste isolado da grade de sondas da Light Prism falhava.

### 2. Processo `075`
- **`fxaa.hlsl` + `fxaa_pass.cpp`:** `SamplerState LinearClamp : register(s0)` (e `#ifdef TOOL_COMBINED_SAMPLERS` `Src_sampler : register(s0)`) alinhado com `separateSamplers = true` e `immutableSamplers = {{"LinearClamp", ...}}` em `fxaa_pass.cpp:15-17`; `sizeof(FxaaCB) == 16` validado por `static_assert`. **OK** (maior funcao `10L`).
- **`sunvis_copy.hlsl` + `gpu_renderer_init.cpp:532-539`:** `SunCB`, `GBuf`, `SunVisSrc`, `PointClamp` com `separateSamplers = true` e `immutableSamplers = {{"PointClamp", ...}}`. **OK** (maior funcao `67L`).
- **`rhi.hpp:336` + `diligent_device.cpp:90-100` (`PresentTimes::postFlush`):** campo `postFlush` inicializado em `0.0`, medido apenas em `Backend::Vulkan` apos `ctx->Flush()` pos-`Present()`. **OK** (maior funcao `34L`).

### 3. Processo `076`
- **`gpu_renderer_passes_aux.cpp:383-416` (`BUG-013/014/015`):** filtra `intensity > 0 && radius > 0`, exige `LightFlag_CastShadows`, exclui `LightFlag_HasShadowMap` (sem dupla oclusao), pontua por `intensity / max(d2, 1.0f)` e usa `std::partial_sort` para top-32. **OK** (maior funcao `69L`).
- **`rt_lightprism.hlsl:600-604` (`BUG-012`):** acumula `shadowSub += contrib` sem teto fixo de 75% e limita ao final em `:605` com `o.giAo.rgb -= min(shadowSub, base);`. **OK**.

### 4. Processo `077`
- **`canvas_model.hpp:97-98` (`safeMargin`, `showAnchors`):** campos presentes em `CanvasComp` (maior funcao `44L`).
- **`view_overlays.hpp:312-319`:** **BUG DE ARGUMENTOS INVERTIDOS** em `out.line(..., col, 1.5f)` nas linhas `318-319` (ver Achado #1). Alem disso, `buildParticles` (`:59`, `115L`) e `buildPhysics` (`:627`, `113L`) seguem `> 80L` (Lei 34, pre-existentes).
- **`inspector_panel_components.cpp:500`:** `slider(T("Safe margin (px)"), &ui.safeMargin, {0.f, 128.f});` e `checkField(T("Show anchors"), &ui.showAnchors);` — **OK**. Pre-existentes Lei 34: `particlesFx` (`:168`, `249L`) e `entityManagerSection` (`:910`, `167L`).
- **`canvas_widgets.hpp:75-115` (`ScrollBar`):** `drawScrollBar` e `drawList` com `<= 16L`/funcao. **OK**.
- **`narrative_codegen.hpp:213-216` (`canvasShow`/`canvasHide`):** gera `ctx->setActive(...)`; double-escaping menor em `escapeCppString(lhs)` na `:214` (ver Achado #3). Maior funcao `46L`.

### 5. Processo `078`
- **`shadow_atlas_adapter.hpp` + `lighting.hpp:93`:** `ShadowAtlasAdapter` fino (maior funcao `18L`) atras de `bool useShadowAtlas = false;` em `lighting.hpp:93`. **OK**. Pre-existente Lei 34: `lighting.hpp:373` (`build`, `129L`).
- **`em_sync.cpp:125-136,423,440` (`emCanBatchDeferred`):** criterio unificado em `namespace {}` (`opacity >= 1`, `!emissive`, `shaderMode == 0`, `transmission <= 0.004`, `fogAmount <= 0`, `!sspEnabled` salvo `TOOL_EM_DEFERRED_SSP`). **OK**. Pre-existente Lei 34: `emSyncScene` (`:153`, `647L`).
- **`world.hpp` (`setChangeLimit`, `saturationCount`):** `satCount` (`std::atomic<u64>`) incrementado na saturacao (`:83`) e exposto sem lock; `engine/ecs/include/tool/ecs/world.hpp` com 79 funcoes, maior `23L`. **OK**.

### 6. Processo `079`
- **`model.hpp`:** `metallicRoughnessTex`, `occlusionTex`, `ImportedSkin`, `ImportedAnimChannel`, `ImportedAnimClip` (maior funcao `19L`). **OK**.
- **`gltf_anim_adapter.hpp`:** `gltfMat4ToTool`, `normalizeSkinWeights`, `validateAnimChannel`, `computeClipDuration`, `validateSkin` (maior funcao `11L`, zero ciclo com `tool::anim`). **OK**.
- **`gltf.hpp` (`parseSkins`, `parseAnimations`, `metallicRoughnessTex`, `occlusionTex`):** `:269-270`, `:274-301`, `:303-336`, `:526-527` validam indices/acessores/monotonicidade e emitem aviso em IBM invalida (maior funcao `66L`). **OK**.
- **`tests/test_gltf_anim.cpp`:** 4 testes CPU-only (maior `34L`), registrado em `tests/CMakeLists.txt:2` (Lei 47 OK).
