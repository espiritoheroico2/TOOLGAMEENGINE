# Area: editor / Assets
Ultima visita: 2026-12-27
Status: limpo
Processos do Juiz ligados: 031, 048

## Diagrama (produtor -> consumidor)
- `apps/editor/assets_model.hpp` -> `apps/editor/assets_spriteui.cpp` (986L, <= 72L/func) -> `apps/editor/editor_workspace_assets.cpp` (<= 71L/func)
- `apps/editor/editor_workspace_assets.cpp:354` (`requestCloseText`) -> `gModal->openConfirm` (confirmacao antes de descartar texto sujo)

## Notas historicas
| Data | Nota geral | Veredito | Lote |
|------|------------|----------|------|
| 2026-12-27 | 9.0/10 | APTO | 001 |

## Irregularidades abertas
Nenhuma.

## Ponto cego
- `assets_sprite_panel.hpp` e busca em subpastas (adiada em 031).
- `assets / glTF / FBX` (importacao 3D) segue ponto cego separado.
