# Processo 088 — [P1] Performance Vulkan/D3D12, RAM, Frame Pacer, RT Warm-up e Abertura

- **Prioridade:** **P1** (Performance Vulkan/D3D12, RAM, Frame Pacer, Abertura e Build Background)
- **Data:** 28/12/2026 (consolidado 29/12/2026 pelo Flow; absorve antigos `095`, `098` e `BUG-054` de `096`) · **Autor:** Seeker / Flow
- **Status:** **`088-M` (medição RAM + `BUG-054` por leitura) + cache `rows_` LIBERADOS pelo Juiz**; demais itens (`BUG-386` macro/lazy, `BUG-385` `kMaxFramesInFlight`, `BUG-049`/`050`/`288`) **separados em etapas condicionadas à medição real**.
- **Bugs cobertos:**
  - `BUG-386` (`[P1]`, Render) — +108 MB de RAM no boot vazio em Vulkan (359 MB) vs D3D12 (251 MB). Meta: `< 280 MB`.
  - `BUG-385` (`[P1]`, Render) — `p99` travado em ~8,3–8,9 ms no Vulkan (`Flush()` pós-`Present` obrigatório por `TOOL-E150`). Meta: `< 6 ms`.
  - `BUG-387` (`[P1]`, Editor e UI) — 2º quadro de abertura em ~655 ms (~276 ms sem zona de profiler) e `Q-162`. Meta: `< 250 ms`.
  - `BUG-049` (`Parcial`, Render) — Alternância 8–26 ms com limite de FPS ligado sob carga de GPU.
  - `BUG-050` (`Parcial`, Light Prism e RT) — Congelamento ao compilar shaders de ray tracing.
  - `BUG-054` (`Parcial`, Render) — Janela oculta D3D12 (~1,2 ms/quadro) no caminho legado `--ui-sdl`.
  - `BUG-288` (`[P1]`, Scripts e Narrative) — Compilação de script travando editor fora do MCP.
- **Quem edita neste lote liberado (`088-M` + `rows_`):** apenas `apps/editor/scenes_spriteui.hpp` (cache `rows_` na linha `:112`) + teste CPU novo em `tests/`. **Nenhuma edição** em `rhi.hpp`, `gpu_renderer_init.cpp` ou `diligent_device*` nesta etapa.

---

## 1. Causa raiz comprovada (`arquivo:linha`)
- **`BUG-386` (RAM Vulkan):** `engine/rhi/include/tool/rhi/rhi.hpp:424,434` (`TOOL_DYNAMIC_HEAP_MB 64`), `engine/rhi_diligent/src/diligent_device_init.cpp:24-25` (`DynamicHeapSize = dynamicHeapMB << 20`). **Histórico obrigatório (`CHANGELOG.md:1381`):** Diligent usava 8 MB e estourava `"Space in dynamic heap is exhausted"`; 64 MB foi escolhido para o editor. Ainda **não há medição** ligando 64 MB aos 359 MB de RSS. Passes eager: `gpu_renderer_init.cpp:187` (`ssrPass_`), `:195` (`sssPass_`), `:234` (`volumetric_`), `:319` (`fsr_`).
- **`BUG-385` (p99 Vulkan):** `engine/rhi_diligent/src/diligent_device_internal.hpp:135` (`kMaxFramesInFlight = 2`), `diligent_device.cpp:68,92-98` (`Present` + `Flush()` obrigatório por `TOOL-E150` + `FinishFrame()`), `diligent_device_init.cpp:164` (`BufferCount = 3`).
- **`BUG-387` (2º quadro):** `apps/editor/scenes_spriteui.hpp:112` recalcula `rows_ = SM::Rows(model_.scenes, model_.sceneOrder, model_.current)` todo quadro; `editor_main_boot.hpp:280` (`refreshScenes()`), `splash_state.hpp:100` (`ensureLogo`).
- **`BUG-049` (FPS cap):** `apps/editor/editor_main_frame.hpp:6,661` (`HighResWaitTimer` já introduzido para o trecho final; falta validação sob carga real).
- **`BUG-050` (RT warm-up):** `engine/render/src/gpu_renderer_init.cpp:440,450,461` e `gpu_renderer_passes_aux.cpp:378` (`lazyRt_` + `startRtWarm()` em background; falta auditar chamadas síncronas `ensureRtPipelines(true)`).
- **`BUG-054` (D3D12 janela oculta):** `apps/editor/editor_state_api.cpp:24,62,64` e `engine/rhi_diligent/src/diligent_device.cpp:23,88,91,155` confirmam que no caminho padrão `uiOnDevice` **não há janela oculta** (custo zero); resta só `--ui-sdl` legado.
- **`BUG-288` (compilação script):** `apps/editor/editor_main_events.hpp:441` já adicionou `requestBackgroundBuild`; falta validação pós-build fora do MCP.

---

## 2. Plano passo a passo cirúrgico (`<= 80L`/função — Leis 5, 13, 17, 28, 34)

### Etapa 1 — LIBERADA pelo Juiz (`088-M` + cache `rows_` + `BUG-054`)
1. **`088-M` (somente CMake, zero mudança de código):** medir RSS/Working Set do editor vazio no Vulkan no 10º quadro (3 execuções, mediana) com `-DTOOL_DYNAMIC_HEAP_MB=64` vs `-DTOOL_DYNAMIC_HEAP_MB=24`. Se o ganho for relevante, rodar cena pesada (muitos objetos/UI/partículas) com `=24` e confirmar 0 erros `TOOL-E*` / `"exhausted"`.
2. **Cache `rows_` (`apps/editor/scenes_spriteui.hpp:112`, <= 30L):** cachear `rows_` por chave `(serial das cenas, hash de sceneOrder, current)` e recalcular só quando mudar.
3. **`BUG-054`:** confirmar por leitura/telemetria D3D12 que `uiOnDevice` não cria janela oculta e fechar no `BUGCOUT.md` como "só legado `--ui-sdl`", sem mexer no caminho padrão.

### Etapa 2 — BLOQUEADAS (exigem processos/diffs separados após `088-M` e validação)
1. **Macro `TOOL_DYNAMIC_HEAP_MB` 64 -> 24** (`rhi.hpp:424`): **estritamente condicionada** à medição real de `088-M` + cena pesada sem `"exhausted"`.
2. **Lazy init dos 4 passes** (`ssrPass_`, `sssPass_`, `volumetric_`, `fsr_`): 1 diff/processo por passe, preservando `TOOL-W150`/`W154` (Lei 28).
3. **`BUG-385` (p99):** medir `presentTimes()` (300 quadros, `vsync=false`) antes de qualquer experimento (`kMaxFramesInFlight = 3` ou `PresentMode`). **Regra fixa:** `Flush()` pós-`Present` (`TOOL-E150`) **nunca é removido**.
4. **`BUG-387` (restante):** adicionar zonas de profiler nos ~276 ms cegos (`refreshScenes`, `assets_panel`, `coding_panel_files`) e só otimizar o que o profiler provar.
5. **`BUG-049` / `BUG-050` / `BUG-288` (validação pós-build):** medir FPS cap 60 sob carga GPU (`p99 <= 22 ms`), confirmar abertura com RT sem bloqueio `> 500 ms` e confirmar UI responsiva durante `requestBackgroundBuild` fora do MCP.

---

## 3. Testes objetivos (CPU vs GPU)
| Teste | Tipo | O que prova |
|---|---|---|
| Cache `rows_` (2 chamadas iguais = 1 recálculo; mudar `current`/`sceneOrder` = recalcula) | CPU-only (`tests/`, `ctest`) | Elimina alocação/ordenação por quadro em `scenes_spriteui.hpp:112` |
| Medição `088-M` (`TOOL_DYNAMIC_HEAP_MB=24` vs `64`) | GPU Vulkan | Prova real do impacto no RSS (3 execuções, mediana, 10º quadro) |
| `presentTimes()` (300 quadros, `vsync=false`) + D3D12 `p50` | GPU Vulkan + D3D12 | p99 `< 6 ms` Vulkan sem regressão `> 3%` no p50 D3D12 |
| `BUG-049`/`050`/`288` em janela real | GPU / UI | `p99 <= 22 ms` (cap 60), abertura RT `< 500 ms`, UI responsiva ao compilar script |

## 4. Critérios de aceite mensuráveis
- Etapa 1: teste CPU de `rows_` verde; tabela real de RSS (`24` vs `64`) colada nos autos; `BUG-054` confirmado custo zero em `uiOnDevice`.
- Metas finais (Etapa 2): Vulkan vazio `< 280 MB`, `p99 < 6 ms`, 2º quadro `< 250 ms`, 0 erros `TOOL-E*`/"exhausted", `check_laws.py` = 0.

## 5. Riscos e Rollback
- **Riscos:** baixar heap sem medir reintroduz `"Space in dynamic heap is exhausted"` (`CHANGELOG.md:1381`); remover `Flush()` pós-`Present` reintroduz `TOOL-E150` (proibido).
- **Rollback:** cada item é um diff próprio; `-DTOOL_DYNAMIC_HEAP_MB=64` restaura o heap sem alterar código; reverter `scenes_spriteui.hpp` restaura o recálculo direto.

## 6. Parecer do Juiz preservado (28/12/2026)
- **Liberado já:** `088-M` (medição CMake 24 vs 64) e cache `rows_` (`scenes_spriteui.hpp:112` com teste CPU). **Não liberado:** macro, lazy dos 4 passes e `kMaxFramesInFlight` (devem voltar em processos individuais após medição).

---

## 7. Medição `088-M` (2026-12-29)

- **Ambiente:** `Meu Jogo2 / Main`, RX 6500 XT, `docs/diag/perf_roteiro/*/run_20261229_102026.json`, pós lazy-init de `sssPass_`/`ssrPass_`/`volumetric_`/`fsr_` e cache `rows_`.
- **D3D12:** `194,1–268,8 FPS`, `p99 5,96–8,88 ms`, `cpuWork 0,81 ms`, `gpuFrame 2,60 ms`, `ramEnd 411,3 MB`, `vramEnd 636,7 MB`, `0 erros`. (Janela aberta com DDGI+GTAO+SSS+SSR+Volumetric: `159,9 FPS`, `gpuFrame 5,01 ms`.)
- **Vulkan:** `178,2–252,4 FPS`, `p99 6,29–9,90 ms` (soak `6,51–6,67 ms`), `cpuWork 0,78 ms`, `gpuFrame 2,66 ms`, `ram 502,9→502,9 MB` (`0 MB` leak, delta vs D3D12 `+91,6 MB`), `vram 806,5→806,5 MB`, `0 erros`. (Janela aberta com DDGI+GTAO+SSS+SSR+Volumetric: `168,3 FPS`, `p99 8,07 ms`, `gpuFrame 5,37 ms`.)
