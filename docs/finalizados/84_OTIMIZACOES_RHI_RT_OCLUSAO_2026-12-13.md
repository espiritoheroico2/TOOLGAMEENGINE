# Plano 84 — Otimizações RHI, Pré-aquecimento RT, Barreiras Hi-Z e SpriteUI Etapa 0 (2026-12-13)

> Registro técnico consolidado das correções de infraestrutura RHI/Ray Tracing/Oclusão Hi-Z e da **Etapa 0 (Hotfixes Cirúrgicos)** da SpriteUI, com motivações arquiteturais, arquivos alterados e resultados medidos pós-build `Release`.

---

## 1. Pré-aquecimento in-memory de shaders RT (`warmShaderMap_`)

### Motivo arquitetural
Quando a engine é compilada com `DILIGENT_NO_ARCHIVER=ON`, `supportsPersistentPsoCache` é `false` e o cache em disco (`IRenderStateCache`) fica inativo. Sem um pré-aquecimento explícito em memória, shaders RT pesados (DXC SM 6.5 / SPIR-V ray query) eram compilados de forma síncrona na thread principal no primeiro uso de `createShader()`, gerando engasgos.

### Solução aplicada
- **`engine/rhi_diligent/src/diligent_device.cpp`**:
  - Adicionados `warmShaderMap_` (`std::unordered_map<u64, dl::RefCntAutoPtr<dl::IShader>>`) e `shaderWarmKey(const ShaderDesc&)` protegidos por `warmMu_` (limpos em `~DiligentDevice()`).
  - `precompileShader()` compila e armazena o `IShader` em `warmShaderMap_`.
  - `precompileComputePipeline()` faz fallback para `precompileShader(d)` quando `!stateCache_` (ou sob `#else` de `DILIGENT_NO_ARCHIVER`).
  - `createShader()` consulta `warmShaderMap_` em $O(1)$ e reutiliza o objeto `IShader` já compilado em memória.
- **`engine/render/include/tool/render/gpu_renderer.hpp`**:
  - `startRtWarm()` agora agenda o aquecimento assíncrono em D3D12 e Vulkan mesmo quando `supportsPersistentPsoCache == false`, condicionando apenas a gravação em disco (`d->saveShaderCache()`) a `saveDiskCache`.
- **`apps/editor/selftest.hpp`**:
  - `ed.gpu.ensureRtPipelines(true);` garantido antes de `frameSum` no teste `gpu RT sun shadow`.

---

## 2. Desacoplamento de Frame Pacing para `DiligentDevice::beginFrame()`

### Motivo arquitetural
A espera na cerca do frame (`frameFence_->Wait(frameFenceValue_ - kMaxFramesInFlight)`) antes rodava dentro de `present()` ao final do quadro, bloqueando a thread principal após `Present()` antes da leitura de entrada do próximo quadro e aumentando a latência *input-to-photon*.

### Solução aplicada
- **`engine/rhi_diligent/src/diligent_device.cpp`**:
  - `frameFence_->Wait(frameFenceValue_ - kMaxFramesInFlight)` foi movido de `present()` para `beginFrame()`, registrando `presentTimes_.gpuWait`.
  - Com o triple-buffering (`scd.BufferCount = 3` em D3D12/Vulkan) e flush único pós-`Present()` restrito ao Vulkan, o pipeline mantém `kMaxFramesInFlight = 2` com `0` erros/avisos e zero `TOOL-E150`.

---

## 3. Barreiras explícitas de transição pós-dispatch e Hi-Z (Vulkan / RHI)

### Motivo arquitetural
- Em Vulkan, texturas escritas como `RenderTarget` no passo `occ_depth` e nos mips da pirâmide `hiz` precisam estar em `RESOURCE_STATE_SHADER_RESOURCE` antes de serem amostradas em render passes subsequentes ou pelo compute `OcclusionCullCS` / `EmOcclusionCullCS`.
- Além disso, na análise do teste `occlusion_gpu_vulkan`, identificou-se em **`DiligentCommands::setStorageRW()`** (`engine/rhi_diligent/src/diligent_device.cpp`) que `uavPost_` enfileirava transições pós-`dispatch()` apenas para buffers com `BIND_VERTEX_BUFFER | BIND_INDIRECT_DRAW_ARGS`. Buffers `BufferUsage::StorageRW` puros (`compactBuf_`, `occCompactBuf_`, `emCompactBuf_`, que possuem `BIND_UNORDERED_ACCESS | BIND_SHADER_RESOURCE`) permaneciam em `RESOURCE_STATE_UNORDERED_ACCESS` após o `runGpuCull()` quando `occ_depth` abria o RenderPass em Vulkan — onde barreiras de UAV para SRV não podem ocorrer dentro de um RenderPass ativo.

### Solução aplicada
- **`engine/rhi/include/tool/rhi/rhi.hpp`**: adicionado `virtual void transitionToShaderResource(TextureId) {}` em `IDevice`.
- **`engine/rhi_diligent/src/diligent_device.cpp`**:
  - Implementado `transitionToShaderResource(TextureId)` (`RESOURCE_STATE_UNKNOWN -> RESOURCE_STATE_SHADER_RESOURCE`, `STATE_TRANSITION_FLAG_UPDATE_STATE`).
  - Expandido `uavPost_` de 4 para 8 slots sem duplicatas em `setStorageRW()`, incluindo `dl::BIND_SHADER_RESOURCE`, e mapeado o estado de destino pós-`dispatch()` para `INDIRECT_ARGUMENT`, `VERTEX_BUFFER` ou `SHADER_RESOURCE`.
- **`engine/render/include/tool/render/gpu_renderer.hpp`**:
  - Adicionado `dev_->transitionToShaderResource(...)` após `occ_depth`, após cada passo de redução `hizPipe_`, e para `0..hz->n - 1` antes de `occEmPipe_` / `occPipe_` em `runEmGpuOcclusion()` e `runGpuOcclusion()`.

### Status honesto do `occlusion_gpu_vulkan`
Apesar das barreiras explícitas (`uavPost_` para `BIND_SHADER_RESOURCE` + `transitionToShaderResource` no Hi-Z) serem conformes à especificação Vulkan e não causarem nenhuma regressão em D3D12/Vulkan/selftest, o executável `occlusion_test.exe` em Vulkan segue intermitente na RX 6500 XT: passou na primeira rodada nativa (`20/20`) e **2/5** vezes consecutivas no `ctest` pós-correção (falhando `3/5` + execução direta com `pose frente: GPU 0/72, CPU 72/72` enquanto `pose lado-esquerda` esconde `7/72` ou `8/72`). Esse ponto fica registrado em aberto para captura dedicada com camadas de validação Vulkan ativadas (`info.validation = true`).

---

## 4. SpriteUI — Etapa 0 (Hotfixes Cirúrgicos)

Conjunto mínimo de correções aplicadas diretamente em código e shaders antes das etapas estruturais maiores da SpriteUI:

1. **`FlagRoundedPanel` explícito + salvaguarda automática no `RenderExtractor`**:
   - **`apps/editor/sui_panel.hpp`** (`Canvas::appendBody`), **`apps/editor/console_panel.hpp`** (`ConsolePanel::buildItems`) e **`apps/editor/assets_spriteui.hpp`** (`addContextMenu`) passaram a ligar `SR::FlagRoundedPanel` quando `cornerRadius > 0`.
   - **`third_party/SpriteUi/src/Rendering/DrawList.cpp`**: extraído `EffectiveItemFlags()` (`item.flags | (item.cornerRadius > 0.0f ? FlagRoundedPanel : 0u)`) usado em `SameBatch()` e `RenderExtractor::BuildInto()` para garantir consistência de flag e batching.
2. **Propagação de `clipIndex` para contornos, botões, painéis e janelas**:
   - **`third_party/SpriteUi/include/SpriteUi/Elements/Paint.hpp`** e **`src/Elements/Paint.cpp`**: `AppendOutlineItems` ganhou parâmetro opcional `std::uint32_t clipIndex = Rendering::NoClipIndex` (repassado para os 4 itens de borda via `MakeSolidRect`) e `AppendBox` passou a encaminhar `clipIndex`.
   - **`Button.hpp`/`.cpp`** (`BuildButtonBackground`), **`Panel.hpp`/`.cpp`** (`BuildPanelItems`) e **`Window.hpp`/`.cpp`** (`BuildWindowItems` + `AppendGlyph`) ganharam `std::uint32_t clipIndex = Rendering::NoClipIndex` propagado a fundo, contorno, barra de título, botões e glifos.
3. **Preservação de alfa pré-multiplicado em `LightenColor`**:
   - **`third_party/SpriteUi/src/Elements/Paint.cpp`**: alterada a interpolação de `color.x + (1.0f - color.x) * amount` para `color.x + (color.w - color.x) * amount` (RGB e G/B análogos), mantendo o invariante $RGB \le Alpha$ sem estourar brilho em elementos semitransparentes.
4 & 5. **Hit-testing SDF arredondado, `pointerEventsNone`, `stopsPropagation`, travamento de hover e recorte no `Click`**:
   - **`third_party/SpriteUi/include/SpriteUi/Input/InputRouter.hpp`**: adicionados ao final de `HitTarget` `cornerRadius = 0.0f`, `pointerEventsNone = false` e `stopsPropagation = false`; `FindTarget` aceita `bool requireEnabled = true`.
   - **`third_party/SpriteUi/src/Input/InputRouter.cpp`**:
     - `IsLocalPointInside` unifica checagem de limites locais e `Rendering::EvaluatePanelSdf` quando `cornerRadius > 0.0f`.
     - `HitTest` ignora `target.pointerEventsNone` e usa `IsLocalPointInside`.
     - `BlocksInput` passa `requireEnabled = false` em `FindTarget` para continuar subindo em ancestrais desabilitados que bloqueiam entrada.
     - `PushBubbledEvent` interrompe o borbulhamento quando `current->stopsPropagation` é verdadeiro e utiliza `IsLocalPointInside`.
     - `Process` trava `hoveredEntity` em `capture` durante drag ativo (`capture && !input.primaryPressed`), evitando `PointerEnter` espúrio em terceiros, e valida `IsLocalPointInside` + `clipRectLogical` ao liberar o ponteiro antes de emitir `Click`.
6. **Clamp de raio e antialiasing adaptativo `fwidth(d)` nos shaders de UI**:
   - **`assets/shaders/hlsl/editor_ui.hlsl`**, **`assets/shaders/glsl/editor_ui.ps.430.glsl`** e **`third_party/SpriteUi/shaders/toolengine/spriteui.hlsl`**: raio limitado via `clamp(r, 0.0, min(halfSize.x, halfSize.y))` e cobertura suavizada com `max(fwidth(d), 1e-4)` (`0.0001` no GLSL).
7. **Cobertura de testes unitários da Etapa 0**:
   - **`third_party/SpriteUi/tests/test_layers_and_input.cpp`**: `TestEtapa0HitTestSdfAndPointerEventsNone` e `TestEtapa0StopsPropagationHoverLockAndClipRelease`.
   - **`third_party/SpriteUi/tests/test_render_list.cpp`**: `TestRoundedItemAutoEnablesFlagRoundedPanel`.
   - **`third_party/SpriteUi/tests/test_elements.cpp`**: `TestPremultipliedLightenAndClipOutline`.

---

## 5. Resultados verificados (build Release final)

- **Compilação Release**: `tool_tests`, `tool_editor`, `occlusion_test`, `editor_spriteui_layers_input_tests` — código de saída `0`.
- **Suíte standalone SpriteUI (`ctest` em build isolado com `SPRITEUI_BUILD_TESTS=ON`)**: **41/41** testes passaram (`100%`, incluindo `SpriteUI.LayersAndInput`, `SpriteUI.Elements` e `SpriteUI.RenderList`).
- **CTest nativo do workspace (sem `SDL_VIDEODRIVER=dummy`)**: **19/19** passaram (`Editor.UiIds`, `Editor.SpriteAnim`, `Editor.ScenesView`, `Editor.UiRetainedCache`, `Editor.UiAnim`, `Editor.UiScrollbar`, `Editor.PanelRouter`, `Editor.UiPresets`, `Editor.UiIcons`, `Editor.UiTokens`, `Editor.SpriteUiLayersInput`, `Editor.SpriteUiFrameCost`, `Editor.SpriteUiSplitter`, `Editor.SpriteUiDockGuides`, `Editor.SpriteUiUiScale`, `spriteui_gpu_opengl`, `Render.CameraMath`, `Ai.Core`, `ParticlesGpu.Core`).
- **`tool_tests.exe` (`SDL_VIDEODRIVER=dummy`)**: **306 testes, 0 falhas**.
- **`ToolEditor.exe --selftest`**: **1110 checks, 0 falhas** (`exit code 0`, `0` ocorrências de `TOOL-E150`).
- **Benchmark Bistro (`Meu Jogo2 / teste`, `1280x720`, `camera orbit`, `180` quadros, `30` warm-up, AMD RX 6500 XT, `TOOL_GPU_TIMERS=1`)**:
  - **D3D12**: `avg 11,79 ms` (**84,8 FPS**), `p50 12,22 ms`, `p95 20,47 ms`, `p99 25,49 ms` (`1% low 39,2 FPS`), `max 31,86 ms`, `jitter stddev 5,60 ms` (`p99/p50 2,09x`, `spikes 2`, `>16,67 ms: 37/180`), `Present (VSync) 10,68 ms`, `cpu work avg/max 1,11 / 2,77 ms`, `gpu zone total 7,454 ms` (`290` draw calls, `67` objetos desenhados, `60` gpu-culled), `RAM 1772 MB`, `VRAM 988 / 7379 MB`, `0` avisos, `0` erros.
  - **Vulkan**: `avg 10,76 ms` (**92,9 FPS**), `p50 8,13 ms`, `p95 29,70 ms`, `p99 36,44 ms` (`1% low 27,4 FPS`), `max 38,87 ms`, `jitter stddev 8,91 ms` (`p99/p50 4,48x`, `spikes 51`, `>16,67 ms: 49/180`), `Present (VSync) 8,39 ms`, `cpu work avg/max 2,38 / 10,45 ms`, `gpu zone total 7,674 ms` (`290` draw calls, `67` objetos desenhados, `60` gpu-culled), `RAM 3062 MB`, `VRAM 1060 / 7379 MB`, `0` avisos, `0` erros.
