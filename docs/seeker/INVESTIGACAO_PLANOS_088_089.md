# Investigacao Tecnica — Subsidio para os Planos 088 e 089

**Data:** 2026-12-28
**Runtime:** Gemini/Hydrogen (Medium)
**Modo:** 100% somente leitura de codigo C++/HLSL/CMake (zero edicao em producao).

---

## Grupo A — Gargalos `BUG-385`, `BUG-386`, `BUG-387` e `BUG-054` (Plano 088)

### 1. `BUG-386` (+108 MB RAM no boot vazio em Vulkan vs D3D12)
- **Provas encontradas (`arquivo:linha`):**
  1. **`TOOL_DYNAMIC_HEAP_MB = 64`:** `engine/rhi/include/tool/rhi/rhi.hpp:424,434` define `dynamicHeapMB = 64` por padrao, e `engine/rhi_diligent/src/diligent_device_init.cpp:24-25` aloca `ci.DynamicHeapSize = 64 << 20` (**64 MB** imediatos no boot Vulkan, com pagina de 1 MB), enquanto D3D12 nao pre-aloca esse bloco via `EngineD3D12CreateInfo`.
  2. **Compilacao eager de todos os passes + `spv_dxcompiler.dll`:** `diligent_device_init.cpp:31` carrega `spv_dxcompiler.dll` (~35–45 MB em RAM) e `engine/render/src/gpu_renderer_init.cpp:174,184,187,195,234,258,261,266,319` compila eagerly `ddgi_`, `bloom_`, `ssrPass_`, `sssPass_`, `volumetric_`, `fxaa_`, `postFxPass_`, `particles_` e `fsr_` no boot mesmo com cena vazia e efeitos desligados.
  3. **Swapchain buffers:** `diligent_device_init.cpp:163-164` usa `BufferCount = 3` (Vulkan) e `4` (D3D12).
- **Receita cirurgica (`<= 40L`/funcao):**
  1. Reduzir `TOOL_DYNAMIC_HEAP_MB` padrao de `64` para `16` (ou `24`) em `rhi.hpp:424` (mantendo override por `-DTOOL_DYNAMIC_HEAP_MB`).
  2. Tornar `ssrPass_`, `sssPass_`, `volumetric_` e `fsr_` lazy-init (so compilar na 1a vez que a flag correspondente for ligada no frame, seguindo o padrao do `DdgiPass` no `073`).

### 2. `BUG-385` (Vulkan `p99` ~8,3–8,9 ms com `vsync == false`)
- **Provas encontradas (`arquivo:linha`):**
  - `engine/rhi_diligent/src/diligent_device_internal.hpp:135`: `kMaxFramesInFlight = 2`.
  - `engine/rhi_diligent/src/diligent_device.cpp:68`: `frameFence_->Wait(frameFenceValue_ - kMaxFramesInFlight);`
  - `engine/rhi_diligent/src/diligent_device.cpp:92-98`: `swapchain->Present(vsync_ ? 1u : 0u);` seguido de `ctx->Flush();` (Vulkan) e `ctx->FinishFrame();`.
  - `engine/rhi_diligent/src/diligent_device_init.cpp:164`: `scd.BufferCount = 3` sem especificar `PresentMode` explicito (`VK_PRESENT_MODE_IMMEDIATE_KHR` / `MAILBOX_KHR`).
- **Causa e receita (`<= 40L`):** `Present(0)` sem preferencia explicita de `IMMEDIATE_KHR` / `MAILBOX_KHR` no `SwapChainDesc` do Diligent Vulkan + `BufferCount = 3` com `kMaxFramesInFlight = 2` pode travar em FIFO/vsync do driver ou bloquear no `vkAcquireNextImageKHR`. Medir `presentTimes()` (`flush`, `swap`, `gpuWait`, `finish`, `postFlush`) e testar `kMaxFramesInFlight = 3` com `BufferCount = 3` + modo `IMMEDIATE` quando `!vsync_`.

### 3. `BUG-387` (2o quadro de abertura ~655 ms + `ui:Scenes` + `Q-162`)
- **Provas encontradas (`arquivo:linha`):**
  - `apps/editor/scenes_spriteui.hpp:113`: `rows_ = SM::Rows(model_.scenes, model_.sceneOrder, model_.current);` (faz copia/sort/alocacao de strings e `tree_.Layout(...)` todo quadro em que `Scenes` desenha).
  - `apps/editor/editor_main_boot.hpp:280`: `ed.refreshScenes()` -> `project.listScenes()` + `recursive_directory_iterator` em `assets_panel.hpp:91` / `coding_panel_files.hpp:57` na 1a abertura de paineis.
  - `apps/editor/splash_state.hpp:100`: `ensureLogo` carrega PNG do disco no 1o frame de render.
- **Receita (`<= 40L`):** cachear `rows_` em `scenes_spriteui.hpp` por `(scenesSerial, sceneOrderHash, current)` e mover `ensureLogo` / pre-aquecimento leve antes do 2o quadro interativo.

### 4. `BUG-054` (D3D12 janela oculta ~1,2 ms/quadro)
- **Provas encontradas (`arquivo:linha`):**
  - `apps/editor/editor_state_api.cpp:24,62,64`: quando `uiOnDevice == true` (UI no Diligent, padrao no Windows), **a janela oculta ja NAO e criada** (`/* sem janela oculta: usa a principal (HWND acima) */`). Ela so existe no caminho legado `--ui-sdl` (`!uiOnDevice`).
  - **Status:** Ja mitigado no caminho padrao; resta apenas para `--ui-sdl` legado.

---

## Grupo B — Antigos a Reconferir e Suspeitas Tecnicas (Plano 089)

### 1. `BUG-064` (Avisos HLSL `X4000: potentially uninitialized variable`)
- **Provas encontradas (`arquivo:linha`):**
  - `assets/shaders/hlsl/ssr.hlsl:69-71`: `bool Probe(..., out int2 hp, out float rayD, out float sd)` faz `if (any(sp < 0.0) || any(sp >= float2(Size))) return false;` **antes** de atribuir `hp`, `rayD` e `sd` -> dispara `X4000` garantido no `fxc`!
  - Outros candidatos com `out` + `return` condicional para checar/zerar no inicio: `occlusion_common.hlsl:15` (`WorldSphere`), `rt_lightprism.hlsl:87,147,156` (`BvhIntersect`), `ddgi_sample.hlsl:66`, `particles.hlsl:153,179`.
- **Receita (`<= 20L`):** inicializar `out` parameters no inicio da funcao (ex.: `hp = int2(0, 0); rayD = 0.0; sd = 0.0;` em `ssr.hlsl:70`).

### 2. `BUG-068` (CSM cortando sombras de `VoxelChunk` em mundos grandes)
- **Provas encontradas (`arquivo:linha`):**
  - `apps/editor/editor_render_scene.cpp:178-181` (`drawChunks`):
    `const float half = vc.cell * kChunkSize * 0.5f, r = half * 1.7321f;`
    `if (!(shadows && sunShadowNeeded(c, r)))`
    Diferente de `skipCulled` (`:135`), `drawChunks` **nao multiplica `r` pela escala maxima `sc` da matriz `wm`**, e alem disso `sunShadowNeeded` (`:115-118`) corta em `shadowDistance + casterExtension` (`100 + 60 = 160 m`).
- **Receita (`<= 15L`):** multiplicar `r` pela escala maxima de `wm` em `editor_render_scene.cpp:179` (igual ao `:132-135`).

### 3. `BUG-062` (Campos de texto apagando sozinhos)
- **Provas encontradas:** sem ocorrencia ativa localizada em `coding_panel.hpp:952` ou `color_popup.hpp:99-113` (que ja guardam `editing_` e preservam caret). Requer caso reproduzivel de UI para fechar.

### 4. Suspeitas `SUS-004`, `SUS-006`, `SUS-007`, `SUS-011`
- **`SUS-004` (espelho planar):** `editor_render_scene.cpp:247,466` e `gpu_renderer_end.cpp:18,114,499` isolam `PlanarMirrorComp` do EM e rodam `renderMirrorComposite`; requer apenas inspecao visual de particulas/chao no reflexo.
- **`SUS-006` (RT giro rapido):** `gpu_renderer_end.cpp:27` liga `mvConsumers` quando `rtTemporalWanted()` esta ativo; depende de teste visual RT.
- **`SUS-007` (sleep pilha de caixas Newtoon):** `editor_play.cpp:116,328,350` sincroniza `wasSleeping` e `NotifyBodyAwake`; testar pilha de caixas em `test_physics.cpp` / `selftest`.
- **`SUS-011` (GPU timers Vulkan):** `diligent_device.cpp:109` (`TOOL-W205`) e `diligent_device_init.cpp:177-178` checam `TimestampQueries == ENABLED`; requer execucao de `editor_selftest --gpu-timers` em Vulkan para encerrar.
