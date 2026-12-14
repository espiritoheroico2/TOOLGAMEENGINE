# Plano 85 — Evolução SpriteUI: Etapas 1 a 5 (2026-12-13)

> Registro técnico consolidado da conclusão completa das **Etapas 1 a 5 do plano de evolução da SpriteUI**, cobrindo o pipeline 100% GPU Uber-SDF, consolidação de legado, design system OKLCH e layout 2D, tipografia MTSDF e motion, UX primitives, preparação GPU-driven e verificações pós-build `Release`.

---

## 1. Etapa 1 — Pipeline 100% GPU Uber-SDF Instanced

- **ABI e Estruturas GPU (`third_party/SpriteUi`)**:
  - `UIPrimitiveGPU` (128 B) e `ClipVolumeGPU` (32 B) adicionados à fronteira de renderização.
  - `RenderFlags` expandido com `FlagDropShadow`, `FlagBackdropBlur`, `FlagGradient`, `FlagLinearFilter`, `FlagSrgbTexture` e `FlagPointFilter`.
  - `DrawList` e `FramePacket` passaram a emitir `uberPrimitives` e `clipVolumes`.
- **Eliminação de 2 quads sobrepostos**:
  - `WindowFramePaint.cpp`, `apps/editor/sui_panel.hpp` e `apps/editor/console_panel.hpp` passaram a emitir primitiva única com `cornerRadii[4]` em vez do workaround de dois quads sobrepostos.
- **Shaders e Backend GPU do Editor**:
  - Shaders `spriteui_uber.hlsl` / `spriteui_uber.{vs,ps}.430.glsl` e `ui_kawase_blur.hlsl` / `ui_kawase_blur.{vs,ps}.430.glsl`.
  - Integração em `apps/editor/ui_gpu_backend.hpp` com Dual Kawase 1/4-res, `unitVb_`/`unitIb_` e `identityInstBuf_`.

---

## 2. Etapa 2 — Consolidação e Remoção de Legado

- **Menu unificado**: `Widgets/Legacy/MenuBar.hpp` e `Widgets/Menu.hpp` unificados em `Widgets/MenuBar.hpp` (remoção do arquivo legado e da pasta `Legacy/`); `apps/editor/mainmenu_panel.hpp` atualizado para `Widgets::MenuBar`.
- **Chrome e Arbitragem de Ponteiro**: criação de `WindowChrome.hpp` e `PointerSession.hpp` (`LayerPressArbitrator`, `PointerSession`).
- **Clipping Arredondado**: propagação de `ClipVolumeGPU` com cantos arredondados em `LayoutBridge`.

---

## 3. Etapa 3 — Design System, OKLCH e Layout 2D

- **Cores em OKLCH (`ColorMix`)**: `AdjustLightnessOklch`, `DeriveHoverColor` e `DerivePressedColor`.
- **Tokens e Config (`Core/ThemeTokens.hpp`, `UIConfig`)**: `ThemeTokens::Dark()`, `StyleScope`, `ConcentricRadius` e `ContainerSizeClass`; `reducedMotion` e `radiusMd` em `UIConfig`.
- **Layout 2D, Portais e Builder Fluente**: `GridLayout.hpp`, `Portal.hpp` (`PortalManager`, `ComputeSmartPopoverRect`) e `Fluent/UIBuilder.hpp`, aplicados em `apps/editor/statusbar_panel.hpp`.

---

## 4. Etapa 4 — Tipografia MTSDF e Motion

- **Tipografia**: `Text/MsdfAtlas.hpp` (`MsdfAtlas`).
- **Animação e Acessibilidade**: `SpringPresets`, `TransitionSpec` e `StyleAnimator` em `Animation/Transitions.hpp`; suporte a `reducedMotion` em `apps/editor/ui_anim.hpp`.

---

## 5. Etapa 5 — UX Primitives, GPU-Driven Ready e Testes

- **Primitivas de UX (`UxPrimitives.hpp`)**: `FocusTrap`, `RovingTabIndex`, `SafeTriangle`, `NumericScrubber` + `EvaluateMathExpression`, `CommandPalette` e `FocusVisualBridge`.
- **Retained GPU & Compute Culling**: `RetainedGpuBuffer.hpp` (`RetainedPrimitiveTracker`) e compute shader `assets/shaders/hlsl/ui_cull.hlsl`.
- **Cobertura de Testes**:
  - `test_evolution_stages.cpp` (`SpriteUI.EvolutionStages` / `Editor.SpriteUiEvolution`).
  - Expansão de `test_layers_and_input.cpp`.
  - Cobertura de cantos arredondados, DPI, clipe e MSDF no `VisualHarness`.

---

## 6. Resultados verificados (build Release final)

- **Standalone `SpriteUI` (Release + `ctest`)**: **42/42** testes passaram (`100%`, `10.59 sec`).
- **Engine Release + Suítes Nativas**:
  - `tool_tests.exe` (`SDL_VIDEODRIVER=dummy`): **306 testes, 0 falhas**.
  - `ctest` nativo (`Editor.*` + `spriteui_gpu_opengl` + `Render.CameraMath` + `Ai.Core` + `ParticlesGpu.Core`): **25/25** passaram (`100%`, `3.92 sec`).
  - `ToolEditor.exe --selftest`: **1110 checks, 0 failed**.
- **Validação offline de shaders (`SHADER_CHECK_FAILURES=0`)**:
  - `dxc.exe`: `vs_6_0`/`ps_6_0` em `spriteui_uber.hlsl` e `ui_kawase_blur.hlsl`; `cs_6_0` em `ui_cull.hlsl` (validado sintaticamente via `dxc` neste marco; despacho em runtime no `UiGpuBackend` e smoke test `--ui-gpu` em OpenGL concluídos posteriormente no [Doc 86](86_MODULARIZACAO_MAIN_SOLID_E_UI_CULL_2026-12-13.md)).
  - `glslangValidator.exe -G`: `spriteui_uber.{vs,ps}.430.glsl` e `ui_kawase_blur.{vs,ps}.430.glsl`.
- **Smoke test real `--ui-gpu` (`Meu Jogo2` / cena `teste`, `1280x720`, 30 quadros, 10 warmup, AMD Radeon RX 6500 XT)**:
  - **D3D12**: `avg 6.20 ms (161.3 fps)`, `p99 8.65 ms`, `UI draw 0.02 ms`, `0` erros, `0` avisos.
  - **Vulkan**: `avg 6.50 ms (153.8 fps)`, `p99 14.08 ms`, `UI draw 0.02 ms`, `0` erros, `0` avisos.
