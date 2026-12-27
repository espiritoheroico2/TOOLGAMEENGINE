# Area: testes / selftest / ctest
Ultima visita: 2026-12-27
Status: divida
Processos do Juiz ligados: 061, 032

## Diagrama (produtor -> consumidor)
- `tests/CMakeLists.txt:2` -> `tool_tests` (inclui `test_rhi_buffer_range.cpp`, `test_input.cpp`, `test_script_objects.cpp`)
- `apps/editor/CMakeLists.txt:529-532` -> `Editor.GamePointers` (`tests/test_game_pointers.cpp`)
- `apps/editor/CMakeLists.txt:882-889` -> `Editor.Dropdown` (`tests/test_dropdown.cpp`), `Editor.SettingsPanel` (`tests/test_settings_panel.cpp`)
- `apps/editor/selftest_light.cpp` -> `selfTestLight` (948L, 22 funcoes, maior 79L)

## Notas historicas
| Data | Nota geral | Veredito | Lote |
|------|------------|----------|------|
| 2026-12-27 | 7.5/10 | APTO COM DIVIDA | 001 |
| 2026-12-27 | 8.8/10 | APTO COM DIVIDA (IR-061-01 fechada; falta build/selftest) | 003 |

## Irregularidades abertas
| ID | Gravidade | Lei | Prova | Desde |
|----|-----------|-----|-------|-------|
| IR-061-02 | cheira mal | 13 | `tests/test_render.cpp` tem 1410 linhas e `third_party/SpriteUi/tests/test_main.cpp` tem 1637 linhas (no `baseline.json`) | 2026-12-27 |

## Irregularidades fechadas
| ID | Resolucao | Lote | Data |
|---|---|---|---|
| IR-061-01 | `selfTestLight` (1015L) fatiada em 20 helpers <= 79L em `apps/editor/selftest_light.cpp` (948L total) | 003 | 2026-12-27 |

## Ponto cego
- Execucao real de `ctest` e `ToolEditor.exe --selftest` nao rodada neste lote (sem builds).
- Demais arquivos de `selftest_*.cpp` fora de `selftest_light.cpp` e `selftest_input_actions.hpp`.
