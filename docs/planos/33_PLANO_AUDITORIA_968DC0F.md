# Plano 33 — Priorização Ponta a Ponta da Auditoria `968dc0f`

- **Data:** 27–28/12/2026
- **Base comparativa:** Relatório Técnico `968dc0f` confrontado com o estado REAL do repositório após Processos `017`, `018`, `019`, `061`, `062`, `070` (C++23 Etapas 0–3), Ondas 1 e 2 (`BUG-356`..`BUG-383`) e `tools/tests/check_engine_invariants.py`.
- **Restrição preservada:** `DILIGENT_NO_ARCHIVER=ON` permanece forçado em `cmake/Dependencies.cmake:90` (decisão arquitetural vigente no Diligent 2.5.6; cache próprio de bytecode ativo).

---

## 1. Matriz Completa (`A1..A13`, `B1..B6`, `C1..C5`, `D1..D3`, `E1..E5`)

| Grupo | Itens | Status em 27–28/12/2026 | Evidência / Observação |
|---|---|---|---|
| **A — Render / RHI / RT / Desempenho** | `A1`, `A4`, `A5`, `A6`, `A7`, `A8`, `A10`, `A11`, `A13` | **Parcial / Concluído em parte** | `A8` guarda `TOOL-W176` (`SssProfileGPU[64]` clamp/overflow) **FEITO**; `A6`/`A11` (`gpu_renderer.hpp` → `1.133L`, `BvhVerts` em `t6` de `DdgiTraceDxr`/`rt_refl`, `PointShadowVisibility` guards) **FEITO** nas Ondas 1B/2B. |
| **A — Abertos concretos** | `A2` (p99 Vulkan ~8,3–8,9 ms), `A3` (+108 MB RAM Vulkan), `A9` (276 ms cegos / Q-162 single-slot), `A12` (pixel não-determinístico `x=786, y=368` na Scene) | **ABERTO (P0/P1)** | Registrados no `BUGCOUT.md` como `BUG-384`..`BUG-387`. `A2` exige manter `Flush()` pós-`Present` no Vulkan (`TOOL-E150`) e investigar `frameFence_->Wait` / pacing. `A3` não medido em runtime ainda. |
| **B — Arquitetura / Monólitos / C++** | `B1`, `B2`, `B3`, `B4`, `B5`, `B6` | **Majoritariamente FEITO** | `B2` **FEITO**: **0 monólitos de produção** na Lei 13 (`check_laws.py`: `13: 2`, apenas testes; `gpu_renderer.hpp` `1.133L`, `editor_state.hpp` `< 1.200L`). C++23 escopado (`TOOL_CXX23`, `cpp23_compat.hpp`, Etapas 0–3) **FEITO**. Leis 15/16/32/36/136 todas em `0`. |
| **C — Física / ECS / Entity Manager / Narrative / Particles** | `C1`, `C2`, `C3`, `C4`, `C5` | **Fechados em código (aguarda validação final)** | `SK-17` (`localPts` `thread_local` na Newtoon), `BUG-373`..`BUG-378` (UAF `emSyncScene`, bounds `world.hpp`, `movedList_`, singular matrix, streaming `Transform`), `CB-NAR-01..03`, `CB-PAR-01..04` todos corrigidos nas Ondas 1A/2A. |
| **D — Exportação / Samples / Scripts** | `D1`, `D2`, `D3` | **Majoritariamente FEITO** | `D3` **FEITO**: bugs `Plataforma2D` (`Heroi.tool.cpp:78` typo + soma duplicada, `Inimigo.tool.cpp` tempo relativo) corrigidos. `CB-EXP-01..03` (cópia de DLLs, `writeTextFile`, `baseName` UTF-8) e `SK-23` (`.recovery` atômico) **FEITOS**. |
| **E — Testes / CI / Governança / Docs** | `E1`, `E2`, `E3`, `E4`, `E5` | **Parcial / Em fechamento** | `E3` (`Editor.HierarchyModel`) **FEITO**. `tools/tests/check_engine_invariants.py` (7 invariantes) **ATIVO**. `0` pontos cegos na Teia do Seeker. Pendente: workflow de CI automático em `.github/` (`SK-25`), atualização de `CHANGELOG.md` e golden images por backend (Lei 48). |

---

## 2. Plano de Execução Ponta a Ponta (`P0 → P1 → P2`)

### Prioridade `P0` (Estabilidade, determinismo e latência)
1. **`A12` (`BUG-384`):** isolar e eliminar o pixel não-determinístico (`x=786, y=368`) na `Scene` (conferir inicialização em shaders/RT/TAA e criar teste de repetibilidade de quadro).
2. **`A2` (`BUG-385`):** medir separadamente `gpuWait`, `flush`, `swap` e `finish` no Vulkan (`diligent_device.cpp`), mantendo o `Flush()` pós-`Present` obrigatório (`TOOL-E150`), e atacar o piso do `p99` (~8,3–8,9 ms).
3. **Concluir validação do build atual:** confirmar `tool_tests`, `Core.SingleThread`, `Editor.ScriptWatchdog`, `editor_selftest` e `pass_snapshot_test.exe` nas 3 APIs.

### Prioridade `P1` (Memória, abertura e CI)
1. **`A3` (`BUG-386`):** instrumentar alocações eager no boot vazio Vulkan (359 MB vs 251 MB D3D12) separando driver, `BufferCount` e caches de bytecode.
2. **`A9` (`BUG-387`):** instrumentar os ~276 ms sem zona no 2º quadro de abertura (655 ms total) e atacar `Q-162` (estado de energia/aquecimento da GPU em vista recém-aberta) e `ui:Scenes` (134 ms).
3. **`E` / `SK-25`:** criar o 1º workflow de CI CPU-only (`.github/workflows/`) rodando `check_laws.py`, `check_engine_invariants.py`, `check_bindings.py`, `build_glsl.py --check` e `ctest` headless.

### Prioridade `P2` (Qualidade contínua e limpeza de dívida)
1. **Unificação de shaders Light Prism (`SK-04`):** consolidar fonte única entre `third_party/LightPrism/shaders/`, `assets/shaders/lightprism/` e `Projeto Final/assets/shaders/lightprism/`.
2. **Paridade visual e oráculo (Leis 26 e 48):** documentar ou suportar normal map no `SoftRenderer` e gravar golden images/hashes por backend.
3. **BC4 VRAM (`SK-14`) & glTF (`SK-22`):** caminho 1-canal/swizzle na RHI para BC4 em VRAM e importação de `skins`/`animations`/GLB embutido no `gltf.hpp`.
