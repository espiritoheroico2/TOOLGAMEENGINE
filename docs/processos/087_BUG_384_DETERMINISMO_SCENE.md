# Processo 087 — [P0] Determinismo de Render (`BUG-384`) e Validação GPU/Oclusão (`BUG-051`)

- **Prioridade:** **P0** (Determinismo de render + race intermitente de teste GPU Vulkan)
- **Data:** 28/12/2026 (consolidado 29/12/2026 pelo Flow; absorve antigo `092`) · **Autor:** Seeker / Flow
- **Status:** **`087-A` APROVADO** (`BUG-384`: comparador CPU + teste GPU + dump por passe); **`087-C` (`BUG-051`) PRONTO PARA O JUIZ** (reprodução 20x + `VK_LAYER_KHRONOS_validation`). Correções de código (`087-B` e `087-D`) só voltam ao Juiz após causa raiz provada.
- **Bugs cobertos:**
  - `BUG-384` (`[P0]`, Render) — Pixel não-determinístico `(786, 368)` na vista `Scene` em 1280x720 entre execuções idênticas (`A12` / `968dc0f`).
  - `BUG-051` (`[P1]`, Testes e build) — Teste `occlusion_gpu_vulkan` falhando de forma intermitente no Vulkan.
- **Dependência:** build verde (`091`) + máquina com GPU Vulkan/D3D12.

---

## 1. Causa raiz comprovada (`arquivo:linha`)

### 1.1 `BUG-384` (hipóteses lidas — causa ainda não provada em execução)
| # | Hipótese | Prova no código |
|---|---|---|
| H1 | Passo de sonda por quadro muda a cena entre renders | `apps/editor/editor_state_view.cpp:38`: `if (!probeBaking_ && !probeStepDone_) { probeStepDone_ = true; bakeAutoProbes(); captureProbeFace(); }` antes da vista (`:40`) |
| H2 | `TimeInfo.x` lendo relógio real | `assets/shaders/hlsl/motion_cull.hlsl:34,75` (`a = (TimeInfo.x + m.w)*m.y + m.z`) |
| H3 | Acumulação temporal RT/DDGI não convergida | `apps/editor/editor_state_view.cpp` (`setRtViewActive`, `ddgi2WarmingUp`, `rtTemporal_`), histórico resetado via `resetMotionHistory()` |
| H4 | `NaN` / variável `out` não inicializada | `pbr.hlsl` / `rt_lightprism.hlsl` (ver `086` para `out` já auditados) |

*Nota:* ruído espacial (`bloom.hlsl:29,89`, `gtao.hlsl:87`) é determinístico para o mesmo viewport; descartado até prova em contrário.

### 1.2 `BUG-051` (`occlusion_gpu_vulkan`)
- `apps/gpu_test/CMakeLists.txt:66-70`: alvo `occlusion_test` registrado no `ctest` como `occlusion_gpu_vulkan` (label `gpu`).
- `apps/gpu_test/occlusion_test.cpp:142-160`: `gpuFrame(...)` executa `gpu.end(); dev->endFrame();` (`:154-155`) e imediatamente chama `gpu.readGpuVisiblePositions(pos)` (`:157`).
- `apps/gpu_test/occlusion_test.cpp:166`: para cada pose, executa `gpuFrame(cam, false, frustumOnly)` e logo depois `gpuFrame(cam, true, withOcc)` no mesmo dispositivo.
- `engine/render/src/gpu_renderer_resources.cpp:297-315`: `GpuRenderer::readGpuVisiblePositions` chama `dev_->readBuffer(drawArgs_, args)` (`:301`) e `dev_->readBuffer(drawCompact_, inst)` (`:302`) sem `waitIdle()` explícito no teste nem garantia documentada de barreira `SHADER_WRITE -> TRANSFER_READ` entre o compute de oclusão e o readback.

---

## 2. Plano passo a passo cirúrgico (`<= 80L`/função — Leis 5, 13, 17, 28, 34)

### Etapa `087-A` — `BUG-384` Diagnóstico (APROVADO pelo Juiz)
1. **Comparador CPU-only** em `tests/`: função pura que compara dois buffers RGBA byte a byte e lista `(x, y)` + RGBA divergentes. Teste unitário sintético obrigatório provando que 1 único byte diferente falha.
2. **Teste GPU `scene_determinism_same_frame`** (label `gpu`, `SKIP` explícito sem GPU, fora do `ctest` CPU padrão): monta cena fixa -> `setAsyncTextures(false)` + `finishTextures()` -> `resetMotionHistory()` -> render #1 -> readback -> reset -> render #2 -> readback -> comparador byte a byte (tolerância `0`).
3. **Dump por passe (`<= 40L`):** gravar RGBA em `(786, 368)` após G-buffer, DDGI/RT, SSR/GTAO, bloom e composição final em `build/diag/bug384_pass_dump.txt` (não versionar). O 1º passe divergente define a causa raiz.
4. **Script `tools/tests/run_n.py`** (Python, sem build): repete o binário `N` vezes e compara hashes.
5. **Trava do Juiz:** nenhuma correção de produção (`H1..H4`, tempo fixo em produção) é autorizada em `087-A`; a correção volta como `087-B` após o dump.

### Etapa `087-C` — `BUG-051` Diagnóstico (PRONTO PARA O JUIZ)
1. Rodar `occlusion_test vulkan` **20 vezes** seguidas (`tools/tests/run_n.py`), registrando exit code, pose que falhou e contagem de falsos ocultos.
2. Rodar **5 vezes** com validação Vulkan ligada (`VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation`) capturando qualquer `SYNC-HAZARD-*` ou `VUID-*`.
3. Se 20/20 passarem com 0 erros de validação: colar log nos autos e encerrar `BUG-051` via `089`.
4. Se falhar ou houver hazard: abrir `087-D` ao Juiz com a causa raiz exata (barreira faltante ou `waitIdle()` no readback de teste; proibido usar `sleep`).

---

## 3. Testes objetivos (CPU/Python vs GPU)
| Teste | Tipo | O que prova |
|---|---|---|
| Comparador RGBA sintético | CPU-only (`ctest`) | 1 byte diferente falha (Lei 5) |
| `scene_determinism_same_frame` + `run_n.py` (20x) | GPU (`label gpu`, `SKIP` sem GPU) | Tolerância `0` em 20 execuções consecutivas |
| `occlusion_gpu_vulkan` (20x) + `VK_LAYER_KHRONOS_validation` (5x) | GPU Vulkan | 0 falsos ocultos e 0 hazards de sincronização |

## 4. Critérios de aceite mensuráveis
- `BUG-384`: comparador CPU verde; dump aponta o 1º passe divergente (`087-A`); após `087-B`, **20/20** execuções idênticas (tolerância `0`) sem regressão de `prof`.
- `BUG-051`: **20/20** execuções de `occlusion_gpu_vulkan` verdes e **0 erros** de `VK_LAYER_KHRONOS_validation`.
- `python tools/leis/check_laws.py` = 0; nenhuma função `> 80L`; nenhum teste afrouxado.

## 5. Riscos e Rollback
- **Riscos:** driver GPU flaky (mitigado por 20 execuções no mesmo driver); mascarar race com `sleep` (proibido).
- **Rollback:** `087-A`/`087-C` não alteram comportamento de produção; remover teste/dump ou reverter diff localizado em `087-B`/`087-D`.

## 6. Parecer do Juiz preservado (28/12/2026)
- `087-A` **APROVADO** (comparador + teste GPU com `SKIP` + dump + `run_n.py`). Seção de correção especulativa (`H1..H4`) cortada até o dump provar a causa raiz (`087-B`).
