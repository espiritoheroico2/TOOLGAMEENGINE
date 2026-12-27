# Area: editor / Hierarchy e Canvas
Ultima visita: 2026-12-27
Status: divida
Processos do Juiz ligados: 027, 044, 046

## Diagrama (produtor -> consumidor)
- `apps/editor/hierarchy_layers_bar.cpp:175` (`layerTabColor`) -> `apps/editor/hierarchy_panel.cpp` (abas coloridas WCAG AA)
- `apps/editor/hierarchy_panel.cpp:565,601` (`dropOn`, `buildTargets`) -> `apps/editor/editor_workspace_hierarchy.cpp:310` (`applyReorder`) -> `apps/editor/components.hpp:161` (`HierOrder`)
- `apps/editor/editor_workspace_hierarchy.cpp:236` (`resolveOrCreateCanvas`) -> `apps/editor/canvas_elems_model.hpp:102,117` (`SetParent`, `Add` com `parentId`) -> `apps/editor/canvas_model.hpp:33`
- `apps/editor/canvas_widgets.hpp:38` (`rectFilledTop`) + `apps/editor/view_overlays.hpp:271-308` (`canvasDrawOrder`, `drawCanvas`, `pushClip`/`popClip`) -> `gp::Cell::overlay`

## Notas historicas
| Data | Nota geral | Veredito | Lote |
|------|------------|----------|------|
| 2026-12-27 | 8.0/10 | APTO COM DIVIDA | 001 |
| 2026-12-27 | 8.5/10 | APTO COM DIVIDA (IR-044-02 corrigida; falta build/ctest) | 002 |
| 2026-12-27 | 8.7/10 | APTO COM DIVIDA (`help_2d.hpp` e `help_scripts.hpp` zerados; `onDown` aguarda `hierarchy_panel.hpp`) | 004 |

## Irregularidades abertas
| ID | Gravidade | Lei | Prova | Desde |
|----|-----------|-----|-------|-------|
| IR-044-01 | atrapalha | 34 | Restam `hierarchy_panel.cpp:331` (`onDown` 121L, bloqueado por `hierarchy_panel.hpp` fora da lista) e `view_overlays.hpp:57,508,597` (115L, 83L, 113L, fora do lote) | 2026-12-27 |

## Irregularidades fechadas
| ID | Resolucao | Lote | Data |
|---|---|---|---|
| IR-044-02 | `canvasDrawOrder` em `apps/editor/view_overlays.hpp:271-300` + `testWindowChildZOrder` em `apps/editor/tests/test_canvas_widgets.cpp:27-59` | 002 | 2026-12-27 |

## Ponto cego
- Execucao em runtime de `Editor.CanvasWidgets` (apos correcao do Lote 002), drag-and-drop e clipping de filhos de `Window`.
- Fluxo completo de animacoes de sprite e fisica 2D de `027_PLANO_JOGOS_2D.md`.
