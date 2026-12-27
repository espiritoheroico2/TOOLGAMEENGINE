# Area: scripts / ABI / hot-reload e input/touch
Ultima visita: 2026-12-27
Status: limpo
Processos do Juiz ligados: 032, 027, 062

## Diagrama (produtor -> consumidor)
- `apps/editor/editor_main_events.hpp:337` -> `apps/editor/editor_view_panels.hpp:87` (`forwardTouch`) -> `apps/editor/game_screen_input.hpp` -> `apps/editor/game_pointers.hpp`
- `apps/editor/editor_play_lifecycle.cpp:172` (`readPlayInput`) -> `engine/input/include/tool/input/touch.hpp` (`TouchState`) + `input.hpp` (`setVirtual`)
- `apps/editor/editor_play_lifecycle.cpp:181,183,190` (`tickNarrative` -> `tickScripts` -> `stepPlay`) -> `engine/core/include/tool/core/native_script_api.hpp:7,82,85` (ABI 9: `actionState`, `touchState`)
- `apps/editor/editor_scripts.cpp` (422L, <= 56L/func)

## Notas historicas
| Data | Nota geral | Veredito | Lote |
|------|------------|----------|------|
| 2026-12-27 | 9.0/10 | APTO | 001 |

## Irregularidades abertas
Nenhuma. (Nota de arquitetura: `apps/editor/editor_state.hpp` segue no `baseline.json` da Lei 13 com 1995L, sem crescimento neste lote).

## Ponto cego
- Teste fisico em tela touch real (apenas injecao SDL prevista nos testes).
- Hot-reload de DLL sob carga prolongada.
