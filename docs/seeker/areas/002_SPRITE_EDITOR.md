# Area: editor / Sprite Editor
Ultima visita: 2026-12-27
Status: limpo
Processos do Juiz ligados: 028, 062

## Diagrama (produtor -> consumidor)
- `apps/editor/sprite_editor_topbar.hpp` -> `apps/editor/sprite_editor_panel.hpp` (barra responsiva usando `Toolbar` do SpriteUI)
- `apps/editor/sprite_editor_right_tabs.hpp` -> `apps/editor/sprite_editor_panel.hpp` (6 abas Slice/Pivot/Col/Lay/Anim/Warn <= 71L)
- `apps/editor/sprite_editor_panel.hpp` -> `apps/editor/editor_view_sprite.cpp` (26 funcoes, maior 62L)

## Notas historicas
| Data | Nota geral | Veredito | Lote |
|------|------------|----------|------|
| 2026-12-27 | 7.0/10 | APTO COM DIVIDA | 001 |
| 2026-12-27 | 9.0/10 | APTO (IR-062-01 fechada; falta build/ctest) | 003 |

## Irregularidades abertas
| ID | Gravidade | Lei | Prova | Desde |
|----|-----------|-----|-------|-------|
| IR-028-01 | cheira mal | — | `apps/editor/sprite_editor_panel.hpp:308` (`body_.h > kStripH + 120.f && body_.w > 260.f` oculta a fila de quadros em janelas pequenas; fora do escopo do 028) | 2026-12-27 |

## Irregularidades fechadas
| ID | Resolucao | Lote | Data |
|---|---|---|---|
| IR-062-01 | `drawSpriteSui`, `applySpritePaint` e `applySpriteAnimRequests` fatiadas em helpers <= 62L em `apps/editor/editor_view_sprite.cpp` | 003 | 2026-12-27 |

## Ponto cego
- Execucao visual de `Editor.SpriteEditorLayout` e `Editor.ThemeColors`.
