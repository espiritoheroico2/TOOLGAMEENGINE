# Processo 086 — [P1] `ProbeGrid` (`BUG-057`)

- **Prioridade:** **P1** (Light Prism)
- **Status:** `CONCLUÍDO` (2026-12-30 — arquivado em `docs/finalizados/`). `086-A` (`BUG-064` + `BUG-068`) validado em 29/12; `086-B` (`BUG-057`) fechado por decisão A3 do João (`ProbeGrid` legado aposentado, 3 arquivos movidos para `C:\Notused\probe_grid_legado_29_12\`, `Ddgi2` intacto, `ctest` **207/207**).

## 1. Delta Pendente — `086-B` (`BUG-057`)
- **Problema:** `lp_probe_grid_tests` (`third_party/LightPrism/tests/test_probe_grid.cpp:257-306`, `"canto com caixa"`) falhava isolado; `CMakeLists.txt:76` força `LP_BUILD_TESTS OFF`.
- **Provas:** `third_party/LightPrism/tests/CMakeLists.txt:28`, `third_party/LightPrism/CMakeLists.txt:25` (`src/Rt/ProbeGrid.cpp`), `tests/test_render.cpp:5` (`#include "LightPrism/Rt/ProbeGrid.hpp"`).
- **Opções para decisão A3 do João:**
  - **Opção A (aposentar `ProbeGrid` legado):** remover `lp_probe_grid_tests` e `ProbeGrid.cpp` do CMake, remover `#include` de `tests/test_render.cpp:5` e encerrar `BUG-057` por descontinuação.
  - **Opção B (manter e corrigir):** rodar `cmake -S third_party/LightPrism -B build/lightprism -DLP_BUILD_TESTS=ON -DLP_BUILD_SOFT=OFF -DLP_ENABLE_DILIGENT=OFF` + `ctest -R probe_grid` e corrigir sonda `{4,0,-5}` sem afrouxar tolerância.
