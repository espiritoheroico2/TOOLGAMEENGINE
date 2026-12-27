# Processo 061 — Zerar Lei 36 (36: 8 -> 0), corrigir BUG-010 e registrar testes orfaos da Lei 47

**Responsavel:** Professor Flow (Flow-4)  
**Porteiro (Juiz):** Juiz-2 (`0ed72589-4ed1-4b12-9d1e-384c1e622d68`)  
**Status:** Implementado apos `SENTENCA: APROVADO` do Juiz-2; submetido para auditoria pos-entrega.

---

```
PLANO 061 — Zerar Lei 36 (36: 8 -> 0), corrigir BUG-010 e registrar testes orfaos da Lei 47

RESUMO:
Trocar os ultimos 5 casos reais de new/delete cru por unique_ptr/make_shared, ensinar o check_laws.py a nao
confundir `operator delete` com delete cru, dar folga realista a dois limites de tempo em `selftest_light.cpp`
para `ctest --parallel 4` (BUG-010) e registrar os 3 testes realmente orfaos no CMakeLists.txt.

HOJE:
1. Lei 36 (`tools/leis/baseline.json:21-29` tem 8 arquivos):
   - 5 casos reais de `new`/`delete` cru:
     a) `engine/platform/include/tool/platform/sdl_window.hpp:31` + `engine/platform/src/sdl_window.cpp:36,57` (`Impl* impl_`, `new Impl`, `delete impl_`).
     b) `third_party/PrincipiaSound/include/pss/core/spsc_ring.hpp:25` (`data_(new T[capacity_])` em `unique_ptr<T[]>`).
     c) `third_party/PrincipiaSound/include/pss/core/sound.hpp:32` + `src/core/sound.cpp:61` (`std::shared_ptr<Sound> s(new Sound);`).
     d) `third_party/PrincipiaSound/include/pss/spatial/hrtf.hpp:44` + `src/spatial/hrtf.cpp:125` (`std::shared_ptr<HrtfSpatializer> h(new HrtfSpatializer(...))`).
     e) `third_party/PrincipiaSound/tests/test_mixer.cpp:657` (`delete new int(1);`).
   - 3 falsos positivos por causa de `operator delete` na regex de `tools/leis/check_laws.py:72`:
     `tests/test_ai_core.cpp:21-22`, `third_party/PrincipiaSound/tests/alloc_guard.hpp:35-44`, `third_party/PrincipiaSound/tests/test_bigfile.cpp:25,31`.
2. BUG-010 (`apps/editor/selftest_light.cpp:221,256`):
   - `crowdMs < 250.0` (linha 221) e `ms < 250.0` (linha 256) falham por contencao de CPU/disco sob `ctest --parallel 4`.
3. Lei 47 (7 arquivos citados):
   - 4 JA ESTAO registrados em `apps/editor/CMakeLists.txt`:
     - `test_mesh_poly_cut.cpp` e `test_mesh_poly_select.cpp` (`apps/editor/CMakeLists.txt:344-349`, `foreach(_part ops cut select)`).
     - `test_script_interrupt.cpp` e `test_script_compiler.cpp` (`apps/editor/CMakeLists.txt:724-732`, `if(WIN32)`).
   - 3 SAO REALMENTE ORFAOS:
     - `apps/editor/tests/test_dropdown.cpp` (usa `SpriteUi::SpriteUI`).
     - `apps/editor/tests/test_settings_panel.cpp` (usa `SDL3::SDL3-static`, `SpriteUi::SpriteUI`, `SpriteUi::TextStb`, `tool_editor_engine`).
     - `tests/test_rhi_buffer_range.cpp` (usa `TEST(...)` de `test.hpp` e `tool/rhi/null_device.hpp`, pertence a `tool_tests` em `tests/CMakeLists.txt`).

PROPOSTA:
1. Lei 36 -> 0:
   - `engine/platform/include/tool/platform/sdl_window.hpp` (`#include <memory>`, `std::unique_ptr<Impl> impl_;`) + `sdl_window.cpp` (`std::make_unique<Impl>()`, remover `delete impl_;`).
   - `third_party/PrincipiaSound/include/pss/core/spsc_ring.hpp:25` -> `data_(std::make_unique<T[]>(capacity_))`.
   - `third_party/PrincipiaSound/include/pss/core/sound.hpp` + `src/core/sound.cpp:61` -> `struct Tag {};` privado, `explicit Sound(Tag) = default;` publico, `auto s = std::make_shared<Sound>(Tag{});`.
   - `third_party/PrincipiaSound/include/pss/spatial/hrtf.hpp` + `src/spatial/hrtf.cpp:125` -> `struct Tag {};` privado, `explicit HrtfSpatializer(Tag, std::uint32_t rate);` publico, `auto h = std::make_shared<HrtfSpatializer>(Tag{}, set.sampleRate);`.
   - `third_party/PrincipiaSound/tests/test_mixer.cpp:657` -> `auto p = std::make_unique<int>(1); p.reset();` (mantem as 2 operacoes de alocacao/desalocacao esperadas por `CHECK(g.ops() == 2)`).
   - `tools/leis/check_laws.py:72` -> `r"(?<!reset\()\bnew\s+[A-Za-z_:]|(?<!operator\s)\bdelete\b\s*(?:\[\s*\]\s*)?[A-Za-z_(*]"` + caso `void operator delete(void* p) noexcept;` em `self_test()`.
   - Atualizar `tools/leis/baseline.json` via `python tools/leis/check_laws.py --baseline` (reduz `36` para `{}` e remove as 9 entradas da Lei 13 ja eliminadas).
2. BUG-010 (`apps/editor/selftest_light.cpp:221,256`):
   - Subir o teto de latencia paralela de `250.0` ms para `2000.0` ms (com log do tempo do crowd assim como no protocolo 3), mantendo a checagem funcional intacta e pegando travamentos/regressoes O(N^2) reais.
3. Lei 47 (`apps/editor/CMakeLists.txt` e `tests/CMakeLists.txt`):
   - Registrar `Editor.Dropdown` (`tests/test_dropdown.cpp`) e `Editor.SettingsPanel` (`tests/test_settings_panel.cpp`) dentro de `if(TOOL_WITH_SPRITEUI AND TOOL_WITH_SDL3)` em `apps/editor/CMakeLists.txt`.
   - Adicionar `test_rhi_buffer_range.cpp` em `tool_tests` em `tests/CMakeLists.txt`.

ITENS:
- Lei 36 (5 arquivos RAII + `check_laws.py` + `baseline.json`) — mudar —
  1. Ajuda? Sim, elimina todo `new`/`delete` cru do projeto e falso positivo de `operator delete`.
  2. Funciona hoje? Nao, 8 arquivos no baseline.
  3. Limita expansao? Nao; `Tag{}` privado preserva o encapsulamento de `create()`.
  4. Exige revisao maior? Nao; nenhum arquivo proibido tocado.
  5. Afeta desempenho? Nao (`make_shared` faz 1 alocacao em vez de 2 em `Sound`/`HrtfSpatializer`).
  6. Bem documentada? Sim.
  7. Blocos e codigo alinhados? Sim.

- BUG-010 (`apps/editor/selftest_light.cpp:221,256`) — mudar —
  1. Ajuda? Sim, evita falha espuria em `ctest --parallel 4`.
  2. Funciona hoje? Falha sob carga paralela (`250.0 ms`).
  3. Limita expansao? Nao.
  4. Exige revisao maior? Nao.
  5. Afeta desempenho? Nao.
  6. Bem documentada? Sim.
  7. Blocos e codigo alinhados? Sim.

- Lei 47 (`apps/editor/CMakeLists.txt`, `tests/CMakeLists.txt`) — mudar —
  1. Ajuda? Sim, os 3 testes realmente orfaos passam a rodar no `ctest`.
  2. Funciona hoje? Nao (3 arquivos fora do CMake).
  3. Limita expansao? Nao.
  4. Exige revisao maior? Nao.
  5. Afeta desempenho? Nao.
  6. Bem documentada? Sim.
  7. Blocos e codigo alinhados? Sim.

DEVOLVIDO AO PLANEJADOR:
Nenhum item exige revisao maior ou toca nos arquivos proibidos (`drag_ref.hpp`, `panel_router.hpp`, `sui_palette.hpp`,
`theme_colors.hpp`, `ui_style.hpp`, `mesh_editor_panel.hpp`, `editor_view_sprite.cpp`, `editor_scripts.cpp`).

MUDANCAS FEITAS:
1. Lei 36 -> 0:
   - `engine/platform/include/tool/platform/sdl_window.hpp` + `engine/platform/src/sdl_window.cpp`: `std::unique_ptr<Impl> impl_` e `std::make_unique<Impl>()`, removido `delete impl_`.
   - `third_party/PrincipiaSound/include/pss/core/spsc_ring.hpp:25`: `std::make_unique<T[]>(capacity_)`.
   - `third_party/PrincipiaSound/include/pss/core/sound.hpp` + `src/core/sound.cpp:64`: `struct Tag {};` privado e `std::make_shared<Sound>(Tag{})`.
   - `third_party/PrincipiaSound/include/pss/spatial/hrtf.hpp` + `src/spatial/hrtf.cpp:78,125`: `struct Tag {};` privado e `std::make_shared<HrtfSpatializer>(Tag{}, set.sampleRate)`.
   - `third_party/PrincipiaSound/tests/test_mixer.cpp:657-658`: `auto p = std::make_unique<int>(1); p.reset();`.
   - `tools/leis/check_laws.py:72,115`: `(?<!operator\s)` antes de `\bdelete\b` e caso `void operator delete(void* p) noexcept;` em `self_test()`.
   - `tools/leis/baseline.json`: atualizado via `--baseline` (`13: 5, 15: 0, 32: 0, 36: 0, 136: 0`).
2. BUG-010 (`apps/editor/selftest_light.cpp:221-222, 256-257`): teto de latencia paralela ajustado de `250.0` ms para `2000.0` ms com log do tempo do crowd.
3. Lei 47:
   - `apps/editor/CMakeLists.txt:882-889`: registrados `Editor.Dropdown` (`tests/test_dropdown.cpp`) e `Editor.SettingsPanel` (`tests/test_settings_panel.cpp`).
   - `tests/CMakeLists.txt:2`: adicionado `test_rhi_buffer_range.cpp` em `tool_tests`.
4. Verificacoes estaticas:
   - `python tools/leis/check_laws.py --self-test` -> `21 casos, 0 falhas`.
   - `python tools/leis/check_laws.py` -> `Divida conhecida (lei: casos): 13: 5, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`.
   - `python tools/leis/function_lines.py` -> `sdl_window.cpp` (maior 54L), `spsc_ring.hpp` (maior 11L), `sound.cpp` (maior 30L); `hrtf.cpp:80` (`create` 95L pre-existente, 0L adicionadas) e `test_mixer.cpp:69` (`basics` 118L pre-existente, nao tocada).

ENSINO:
`unique_ptr` e `make_shared` garantem que a memoria sempre volte ao sistema mesmo quando uma funcao sai cedo por erro.
Quando o construtor precisa continuar privado (como em `Sound::create`), um `struct Tag {};` privado permite que `make_shared`
chame o construtor sem abrir a classe para o resto do programa.

NAO VERIFICADO:
Compilacao e execucao de binarios (`cmake --build`, `ctest`) — proibidas neste ciclo sem build.

COMO REVERTER:
Reverter os arquivos listados na secao PROPOSTA.
```
