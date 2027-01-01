# Livro do Painter

Registro mantido por quem coordena. As regras do cargo estão em [`.claude/agents/painter.md`](../../.claude/agents/painter.md).

**Titular:** Painter (modelo Sonnet), criado em 24/12/2026 a pedido do João, para cuidar do visual e do uso da interface. O Juiz é o porteiro: nenhum plano dele muda código sem aprovação.

| Plano | Janela | Parecer | Conferência |
|---|---|---|---|
| [001](../finalizados/painter/001_SPRITE_EDITOR.md) | Sprite Editor | Fase 2 aprovada pelo Juiz na quarta vez ([028](../finalizados/028_PAINTER.md)); **entregue em 25/12** | Diff lido e testes repetidos no build 33, sem falha. Falta: o Juiz julgar a entrega, ver na tela, escala de 125 a 200% e o tempo de desenho |
| [002](../finalizados/painter/002_ASSETS.md) | Assets | Plano aprovado inteiro na segunda vez ([031](../finalizados/031_PAINTER_ASSETS.md)); **entregue em 26/12** | Mudanças 0 a 5 aprovadas pelo Juiz antes e depois da entrega |
| [003](../finalizados/painter/003_POPUPS_DROPDOWN_E_FULLSCREEN.md) | Popups/Dropdown e Fullscreen | Aprovado na 2ª rodada ([033](../finalizados/033_PAINTER_DROPDOWN_E_FULLSCREEN.md)); **entregue e auditado em 26/12** | Diff conferido pelo Juiz-2; `main.cpp` caiu para 2.207L; `check_laws.py` = 0; aguarda build manual e inclusão de `test_dropdown.cpp`/`test_settings_panel.cpp` no CMake |
| [004](../finalizados/painter/004_VARREDURA_UI_EDITOR.md) | Varredura de UI do Editor | Entregue em 26/12 (7 achados + `subMenuBox()` em 5 planos pequenos independentes) | `MAPA_DA_UI.md` atualizado com fatos confirmados no código; planos futuros aguardam fila |
| [005](../finalizados/painter/005_HIERARCHY_E_ASSETS_POPUPS.md) | Popups `Hierarchy`, `Assets` e `routeFramed` | Aprovado ([037](../finalizados/037_PAINTER_HIERARCHY_E_ASSETS_POPUPS.md)); **entregue e auditado em 26/12** | Diff conferido pelo Juiz-2; `main.cpp` = 2.207L; `check_laws.py` = 0; aguarda build manual |
| [006](../finalizados/painter/006_SCENES_E_ASSETS_ASSIGN.md) | `Scenes` (`BUG-034`) e `Assets Assign` (`BUG-302`) | Aprovado na 2ª rodada ([041](../finalizados/041_PAINTER_SCENES_E_ASSETS_ASSIGN.md)); **entregue e auditado em 26/12** | `scenes_spriteui.hpp` 1.219L -> 1.214L com `wrapRowStyle` + `CheckToolbarWrap`; `CheckAssignTip` em `test_assets_view.cpp`; `check_laws.py` = 0; aguarda build manual |
| [007](../finalizados/painter/007_INSPECTOR_DROP_E_MESH_EDITOR.md) | Inspector drop (`BUG-305`) e Mesh Editor (`BUG-036`/`037`/`044`) | Aprovado ([043](../finalizados/043_PAINTER_INSPECTOR_DROP_E_MESH_EDITOR.md)); **entregue e auditado em 26/12** | `editor_state.hpp` caiu para 3.450L (-3L); `applyMeshRequests` e `buildRightPanel` quebradas `<= 80L`; `check_laws.py` = `13: 10 | pioras: 0`; aguarda build |
| [008](../finalizados/painter/008_CANVAS_LAYERS_JANELA_E_HELP.md) | Auto-Canvas, abas coloridas, título arredondado, filhos em Window e Help C++ | **APROVADO no plano** na 1ª rodada ([044](../finalizados/044_PAINTER_CANVAS_LAYERS_JANELA_E_HELP.md)); **entregue em 26/12** | Entrega aprovada pelo Juiz |
| [009](../finalizados/painter/009_HIERARCHY_REORDENACAO_DRAG_DROP.md) | Reordenação na Hierarchy por drag-and-drop | **APROVADO no plano** na 1ª rodada ([046](../finalizados/046_PAINTER_HIERARCHY_REORDENACAO_DRAG_DROP.md)); **entregue em 26/12** | Entrega aprovada pelo Juiz |

## Fila

Uma janela por vez. A ordem depois da primeira é sugestão da coordenação: as mais usadas primeiro.

1. Sprite Editor
2. Assets (pedido do João em 24/12)
3. Hierarchy (junto com as abas de camadas do plano 21)
4. Inspector
5. Scene e Game (barra e menu flutuante)
6. Mesh Editor
7. Settings
8. Narrative, Shader Nodes e Animator
9. Coding, Console e Profiler
10. Tela inicial, Help, exportação e demais janelas pequenas
