# Processo 048 (Adendo Final) — Tempo B das Etapas 2, 5, 6 e 7 (`apps/editor/`)

- **Autor:** Professor Flow (`Flow-A`)
- **Juiz:** Juiz-1 (`22bfabc3-c951-4c55-818b-84275e7dc8af`)
- **Plano:** [docs/planos/26_PLANO_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md](../planos/26_PLANO_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md)
- **Processo Principal:** [docs/processos/048_FLOW_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md](048_FLOW_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md)
- **Data:** 27/12/2026
- **Situação:** Aguardando `SENTENÇA: APROVADO` do Juiz-1 antes de editar qualquer arquivo C++.

---

## 1. Escopo da Rodada (Tempo B — Etapas 2, 5, 6 e 7)

1. **Etapa 2 Tempo B (`apps/editor/hierarchy_panel.hpp`, `apps/editor/hierarchy_panel.cpp`):**
   - `hierarchy_panel.hpp` (`contextMenuBox`): delegar clamp na viewport para `SU::Widgets::ComputeSmartPopoverRect`.
   - `hierarchy_panel.cpp` (`subMenuBox`): delegar flip esquerda/direita + clamp para `SU::Widgets::ComputeSubmenuRect`.
   - Preservar `popupOpen()`, `popupBox()`, `contextMenuOpen()` (`037`) e **não tocar** em funções > 80L pré-existentes (`inspector_panel.cpp::prepare/routePointer`, `assets_spriteui.cpp::Frame/handleClick/addContent`). (`inspector_panel.cpp::dropWindow` e `settings_panel.hpp::popupWindowRect` já usam `SDL_GetWindowSize` sem `4096.f`).

2. **Etapa 5 Tempo B (`apps/editor/window_frame.hpp`, `apps/editor/framed_window.hpp`):**
   - `window_frame.hpp`: configurar `metrics_.showHelpButton = true`, `helpButtonSize`, `helpGap`, `resizeBand` no `SW::WindowFrameMetrics` e delegar `helpRect()`, `titleRect()`, `fitTitle()` e `edgeAt()` para `SW::WindowFrameHelpRect`, `SW::WindowFrameFitTitleTabWidth` e `SW::WindowFrameResizeEdgeAt`.
   - `framed_window.hpp`: manter `Chrome` alinhado a `window_frame::Frame` / `SW::WindowFrameMetrics` sem quebrar `dock_host.hpp`.

3. **Etapa 6 Tempo B (`apps/editor/tool_editor_shell.hpp`, `apps/editor/toolbar_row.hpp`):**
   - `tool_editor_shell.hpp`: delegar `computeLayout` para `ToolEngine::SpriteUi::Widgets::ComputeShellLayout` e `fitLeftBar` para `ToolEngine::SpriteUi::Widgets::FitRailBar`.
   - `toolbar_row.hpp`: delegar posicionamento de `iconButton` e `separator` para `ToolEngine::SpriteUi::Widgets::ToolbarRowLayout` com callback de medição injetado, preservando `editor::T` e `tool_icons::drawIcon`.

4. **Etapa 7 Tempo B (`apps/editor/view_shapes.hpp`, `apps/editor/view_painter.hpp`, `apps/editor/sui_panel.hpp`):**
   - `view_shapes.hpp`: preservar **exatamente** a ordem/valores atuais de `enum class ShapeKind` (incluindo `RoundRectTop`, `PushClip`, `PopClip`, compatível com `Editor.SpriteEditorLayout` e `044`) e delegar `fitAspect` para `SR::FitAspectRect`.
   - `view_painter.hpp`: delegar `premultiplied(Color)` para `SR::UnpackRgbaToLinearPremultiplied`, adicionar `setFontScale(float)` em `ShapePainter` (padrão `1.0f`, propagando para `text_.setFontScale`) e preservar `PaintList::clips` + `RoundRectTop` (`044`).
   - `sui_panel.hpp`: conectar `ST::TextCacheStats` / `TextLayoutCache` mantendo `Canvas::cacheStats()` e `GenerationCache` compatíveis.

---

## 2. Verificação de Leis e Restrições
- **Lei 13:** todos os arquivos abaixo de 1.200L (`hierarchy_panel.hpp` 646L, `hierarchy_panel.cpp` 1039L, `window_frame.hpp` 284L, `framed_window.hpp` 177L, `tool_editor_shell.hpp` 294L, `toolbar_row.hpp` 72L, `view_shapes.hpp` 137L, `view_painter.hpp` 496L, `sui_panel.hpp` 466L).
- **Lei 34:** nenhuma função > 80L será criada ou aumentada.
- **Arquivos proibidos intocados:** `CMakeLists.txt`, `mesh_editor_panel.hpp`, `editor_view_sprite.cpp`, `editor_scripts.cpp`, `selftest_light.cpp`, `third_party/PrincipiaSound/*`.
- **NÃO VERIFICADO:** compilação e execução de `ToolEditor.exe` / `ctest` (proibido executar builds nesta rodada).
