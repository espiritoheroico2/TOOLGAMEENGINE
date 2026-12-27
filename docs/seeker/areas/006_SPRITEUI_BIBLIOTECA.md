# Area: SpriteUI (biblioteca)
Ultima visita: 2026-12-27
Status: limpo
Processos do Juiz ligados: 028, 048

## Diagrama (produtor -> consumidor)
- `third_party/SpriteUi/include/SpriteUi/Input/PanelInputSession.hpp` -> `apps/editor/panel_router.hpp` (<= 9L/func)
- `third_party/SpriteUi/include/SpriteUi/Core/ThemePalette.hpp` -> `apps/editor/sui_palette.hpp` + `theme_colors.hpp` + `ui_style.hpp`
- `third_party/SpriteUi/include/SpriteUi/Widgets/WindowChromeHost.hpp` -> `apps/editor/window_frame.hpp` + `framed_window.hpp`
- `third_party/SpriteUi/include/SpriteUi/Widgets/ToolLayoutShell.hpp` + `Toolbar.hpp` -> `apps/editor/tool_editor_shell.hpp` + `toolbar_row.hpp`
- `third_party/SpriteUi/include/SpriteUi/Rendering/ShapeList.hpp` + `ShapeDrawBuilder.hpp` + `TextLayoutCache.hpp` -> `apps/editor/view_shapes.hpp` + `view_painter.hpp` + `sui_panel.hpp` (<= 60L/func)

## Notas historicas
| Data | Nota geral | Veredito | Lote |
|------|------------|----------|------|
| 2026-12-27 | 9.5/10 | APTO | 001 |

## Irregularidades abertas
Nenhuma (fronteira limpa verificada: 0 includes de `tool/`, `apps/editor/` ou `SDL3/` fora do adapter; todas as funcoes novas <= 65L). Nota: `ElementCaptures.cpp` (1504L) e `test_main.cpp` (1637L) seguem no `baseline.json` da Lei 13.

## Ponto cego
- Execucao de `python tools/testes/spriteui_tests.py` e `-DSPRITEUI_CHECK_HEADERS=ON` (sem builds neste lote).
