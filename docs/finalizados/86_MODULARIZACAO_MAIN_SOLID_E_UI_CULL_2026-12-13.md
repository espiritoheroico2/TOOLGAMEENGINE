# Plano 86 — Modularização SOLID de `main.cpp`, Compute Culling Runtime da UI e Dual Kawase 4K (2026-12-13)

> Registro técnico consolidado do fechamento do **compute culling da UI em runtime** (`ui_cull.hlsl` + `UiGpuBackend`), da **validação do blur Dual Kawase em 4K** e da **modularização arquitetural de `apps/editor/main.cpp` segundo princípios SOLID** (redução de **7.137 para 2.063 linhas**), com suítes pós-build `Release` e smoke test `--ui-gpu` aprovados em D3D12, Vulkan e OpenGL.

---

## A. Fechamento do Culling Compute GPU da UI (`ui_cull.hlsl` + `UiGpuBackend`)

1. **Shader de Culling (`assets/shaders/hlsl/ui_cull.hlsl`, `cs_6_0`)**:
   - Constant buffer `UiCullCB` (`register(b0)`, **32 B**): `float4 viewport` (`xy` = largura/altura do alvo em pixels de framebuffer; `zw` = escala DPI `scaleX`, `scaleY`), `uint primitiveCount`, `uint clipCount`, `uint firstPrimitive`, `uint drawArgsByteOffset`.
   - Recursos ligados: `SrcPrimitives` (`t0`, `StructuredBuffer<UIPrimitiveGPU>`), `ClipVolumes` (`t1`, `StructuredBuffer<ClipVolumeGPU>`), `VisibleIndices` (`u0`, `RWStructuredBuffer<uint>`) e `DrawArgs` (`u1`, `RWByteAddressBuffer`).
   - Em `CSMain` (`[numthreads(64, 1, 1)]`):
     - Thread `dtid.x == 0u` inicializa `DrawArgs` com `IndexCountPerInstance = 6u` em `drawArgsByteOffset` e `StartInstanceLocation = firstPrimitive` em `drawArgsByteOffset + 16u`.
     - Calcula a AABB exata do quad unitário afim `[0, 1]^2` escalada por `viewport.zw` (`scale`, com fallback `1.0` quando `<= 0`) para alinhar ao espaço de framebuffer dos `ClipVolumes`.
     - Descarta primitivas não finitas, degeneradas ou fora de `[0, 0, viewport.x, viewport.y]`; quando `clipId != 0xFFFFFFFFu && clipId < clipCount`, testa também contra `ClipVolumes[clipId].rect`.
     - Compacta índices visíveis via `DrawArgs.InterlockedAdd(drawArgsByteOffset + 4u, 1u, slot)` gravando `VisibleIndices[firstPrimitive + slot] = primIdx`.

2. **Integração em Runtime (`apps/editor/ui_gpu_backend.hpp`)**:
   - `initCullPipeline(bool gl)`: cria `cullCs_`, `cullPipe_` (`ui compute cull`) e `cullCb_` (`UiCullCB`, 32 B) quando `!gl && dev_.supportsCompute() && dev_.supportsIndirect()`; exposto via `usingComputeCull()` (`cullReady_`).
   - Buffers dedicados: `cullVisBuf_` (`BufferUsage::StorageRW`, stride `4` B, `vertexBuffer = true` para reuso como `instanceBuffer`) e `cullArgsBuf_` (`BufferUsage::Indirect`), com `uploadBuffers()` pré-populando `cullArgsCpu_` (`DrawIndexedIndirectArgs{6u, 0u, 0u, 0, d.first}`) por draw Uber.
   - Ordem compatível com Vulkan em `recordPass()`: todos os dispatches `cl->setPipeline(cullPipe_)` + `cl->dispatch((d.count + 63u) / 64u, 1u, 1u)` executam **antes de `cl->begin(...)`** (fora de render pass).
   - Emissão dentro do pass Uber: alterna para `cullVisBuf_` via `cl->setInstanceBuffer(useCull ? cullVisBuf_ : identityInstBuf_)` e emite via `cl->drawIndexedIndirect(cullArgsBuf_, ...)`, mantendo **fallback transparente** para `identityInstBuf_` + `cl->drawIndexed(6, d.count, d.first)` quando `!cullReady_` (OpenGL / CPU).

---

## B. Validação de Blur Dual Kawase em Alta Resolução (4K)

- **Clamp 1/4-res sem realocação redundante (`apps/editor/ui_gpu_backend.hpp::runKawaseIfNeeded`)**:
  - Calcula `kw = std::max(1u, tw / 4u)` e `kh = std::max(1u, th / 4u)` (`3840x2160` -> `960x540`).
  - Só recria `kawaseTexA_` e `kawaseTexB_` quando nulos ou quando `(kawaseW_, kawaseH_) != (kw, kh)`.
- **Cobertura de teste (`third_party/SpriteUi/tests/test_evolution_stages.cpp`)**:
  - Adicionado `TestEtapa5BackdropBlur4KAndClipping()` validando emissão de primitiva `FlagBackdropBlur | FlagRoundedPanel` (`1280x720` em `(320, 180)`, `cornerRadii = 16`) com `ClipRectGPU` em alvo `3840x2160`.

---

## C. Modularização Arquitetural de `apps/editor/main.cpp` (Princípios SOLID)

- **Redução medida**: `apps/editor/main.cpp` reduzido de **7.137 linhas para 2.063 linhas** (-71,1%), preservando o loop principal SDL/RHI e sem duplicação de lógica.

| Módulo extraído | Princípios SOLID | Responsabilidades e símbolos principais |
|---|---|---|
| `apps/editor/editor_persistence.hpp` | **SRP** | Persistência de `editor_settings.json` / `editor_theme.json` e raiz de trabalho: `syncThemeBaseFrom`, `saveSettings`, `loadSettings`, `enterProjectRoot`. |
| `apps/editor/editor_menu_controller.hpp` | **SRP + DIP** | Estado e despacho da barra de menus e troca de projeto: `openSettings`, `menuStateOf`, `toggleFromMenu`, `switchProject`, `applyMenuRequest` desacoplado de modais/layout via `MenuActionHooks`. |
| `apps/editor/editor_workspace_panels.hpp` | **SRP** | Orquestração dos painéis de workspace: Hierarchy (`syncUiElemSelection`, `createFromHierarchyMenu`, `applyHierarchyRequests`), Scenes (`syncScenesPanel`, `applyScenesActions`), Editor info (`applyEditorInfoActions`), Assets (`syncAssetsPanel`, `applyAssetsActions`, `deleteSelectedAsset`), Inspector (`CompClipboard`, `copyResourceFrom`, `pasteResourceInto`, assinatura de sprite), Console (`applyConsoleRequests`) e Profiler (`gProfilerExportRequested`, `gProfilerExportActive`). |
| `apps/editor/editor_view_panels.hpp` | **SRP + ISP** | Helpers de dock (`dockShown`, `addDockWindow`, `beginViewsFrame`) e orquestração das janelas gráficas: Scene (`drawSceneSui`, `applySceneRequests`), Game (`drawGameSui`, `applyGameRequests`), Mesh Editor (`drawMeshPass`, `applyMeshRequests`), Sprite Editor (`drawSpritePass`, `applySpriteRequests`), `drawViewPanelsPass` e `forwardViewEvent`. |
| `apps/editor/editor_settings_controller.hpp` | **SRP + OCP** | Roteamento de ponteiro (`gPanelRouter`, `gPressOwner`), DSL `formrow`, construtores de seção `add*Rows` (`addConfigRows` .. `addProjectRows`), despacho `applyFormRequest`, `selfTestSettingsLayout` e `SettingsEditorTarget` (reutilizando `editor::syncThemeBaseFrom` sem duplicação). |

### Ordem acíclica de inclusão em `apps/editor/main.cpp`

```mermaid
flowchart TD
    Base["editor_state.hpp + painéis e modelos base"] --> Persist["editor_persistence.hpp"]
    Base --> Work["editor_workspace_panels.hpp"]
    Base --> Menu["editor_menu_controller.hpp"]
    Persist --> Settings["editor_settings_controller.hpp"]
    Base --> Settings
    Base --> Views["editor_view_panels.hpp"]
    Persist --> Main["apps/editor/main.cpp"]
    Work --> Main
    Menu --> Main
    Views --> Main
    Settings --> Main
```

---

## D. Resultados Verificados (pós-build `Release` final)

- **Shaders (`SHADER_CHECK_FAILURES=0`)**: compilação/validação limpa com `dxc` (`vs_6_0`/`ps_6_0`/`cs_6_0`) e `glslangValidator -G`.
- **Suíte unitária do motor (`tool_tests.exe`, `SDL_VIDEODRIVER=dummy`)**: **306 testes, 0 falhas**.
- **Selftest completo do editor (`ToolEditor.exe --selftest`)**: **1110 checks, 0 failed**.
- **CTest direcionado** (`Editor.*` UI/Modularização + `spriteui_gpu_opengl` + `rhi_compute_vulkan` + `gpu_test_vulkan` + `gpu_time_vulkan` + `fsr4_vulkan` + `fsr1_vulkan` + `Render.CameraMath` + `Ai.Core` + `Particles.Core` + `ParticlesGpu.Core` + `Shaders.Bindings`): **35/35 passaram** (`100%`, `3.87 sec`).
- **Baseline completo anterior (`ctest`, 128 testes)**: **126/128** (`98%`) — únicas falhas pré-existentes foram `gpu_test_opengl` (`TOOL-W142` GLSL 430) e `occlusion_gpu_vulkan` (intermitência conhecida na RX 6500 XT).
- **Smoke test `--ui-gpu` (`Meu Jogo2` / cena `teste`, `1280x720`, 30 quadros, 10 warmup, AMD Radeon RX 6500 XT)**:
  - **D3D12**: `avg 6.19 ms (161.6 fps)`, `p99 8.32 ms`, `UI draw 0.02 ms`, `0` erros, `0` avisos.
  - **Vulkan**: `avg 6.32 ms (158.1 fps)`, `p99 9.11 ms`, `UI draw 0.02 ms`, `0` erros, `0` avisos.
  - **OpenGL (`--api opengl`)**: `avg 5.81 ms (172.0 fps)`, `p99 9.19 ms`, `UI draw 0.01 ms`, `0` erros, `1` aviso (`TOOL-W142`).
