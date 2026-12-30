# Resumo Seeker Ativo (Documento Vivo)

> Unico documento vivo para achados, comandos de medicao e revisoes curtas. **Proibido criar `.md` avulsos na raiz de `docs/seeker/`** — historico antigo arquivado em `C:\Notused\docs_seeker_historico_29_12\`.

---

## 1. Bugs Abertos (5) + Antigos a Reconferir (4) — `docs/referencia/BUGCOUT.md`

### Abertos (`BUGCOUT.md` secao 4)
- **BUG-057** `[P1]`: teste isolado da grade de sondas Light Prism (`lp_probe_grid_tests`, `"canto com caixa"`) falhava.
- **BUG-384** `[P0]`: pixel nao-deterministico (`x=786, y=368`) na vista `Scene` entre execucoes identicas.
- **BUG-385** `[P1]`: latencia `p99` travada em ~8,3–8,9 ms no Vulkan com CPU livre (`Flush()` pos-`Present` por `TOOL-E150`).
- **BUG-386** `[P1]`: +108 MB de RAM no boot do editor vazio em Vulkan (359 MB) vs D3D12 (251 MB).
- **BUG-387** `[P1]`: 2º quadro de abertura ~655 ms (~276 ms sem zona de profiler) + GPU 2–4x mais lenta nos primeiros quadros (`Q-162`).

### Antigos a Reconferir (`BUGCOUT.md` secao 5)
- **BUG-062** (`0.7.19-beta`): campos de texto apagando sozinhos (nao reproduzido).
- **BUG-065** (`0.7.18-beta`): no OpenGL, bloom e sombra pontual diferentes do Vulkan.
- **BUG-066** (`0.7.18-beta`): na GPU, ceu nao entra no bloom (ao contrario da CPU).
- **BUG-070** (`0.7.2-beta`): vazamento de 96 bytes em bibliotecas de terceiros.

---

## 2. Achado Comprovado — `BUG-384` (`TOOL_DUMP_BUG384=1`)

- **Sintoma:** `bench_open_editor.py` com `--api vulkan` e `TOOL_DUMP_BUG384=1` **nao gera** `build/diag/bug384_pass_dump.txt`.
- **Causa raiz:** `bench_open_editor.py:187-196` sempre passa `--ui-gpu` (caminho zero-copy GPU). Em `apps/editor/editor_render_scene.cpp:598-603`, `canZeroCopyView(0)` retorna `outPixels = nullptr`; `dumpBug384Pixel()` (`apps/editor/editor_state_view.cpp:12-13`) aborta imediatamente quando `!px`.
- **Como coletar:** rodar `ToolEditor.exe` **sem `--ui-gpu`** (forca readback CPU) ou adicionar readback pontual do pixel `(786, 368)` no gancho GPU.

---

## 3. Comandos Prontos de Medicao (`088-M` e `BUG-057`)

```powershell
# 088-M: D3D12 vs Vulkan em janela real (p99, gpuFrameMs, presentSwapMs, gpuTop)
python tools/bench_open_editor.py --project "<CAMINHO_DO_PROJETO>" --scene Main --api d3d12 --frames 120 --warmup 20
python tools/bench_open_editor.py --project "<CAMINHO_DO_PROJETO>" --scene Main --api vulkan --frames 120 --warmup 20

# 088-M: RAM/VRAM no mesmo fluxo aberto
python tools/bench_open_editor.py --project "<CAMINHO_DO_PROJETO>" --scene Main --api vulkan --cmds "perf.snapshot frames=120 warmup=20" "perf.bench quadros=120" "perf.soak 120"

# 088-M: Comparativo automatizado Vulkan vs D3D12 + diff contra run_*.json anterior
python tools/perf_roteiro.py --exe "Projeto Final\ToolEditor.exe" --project "<CAMINHO_DO_PROJETO>" --scene Main --frames 120 --soak 120

# BUG-057: Compilar e rodar lp_probe_grid_tests isolado (sem mexer no CMake raiz)
cmake -S third_party/LightPrism -B build/lightprism -DLP_BUILD_TESTS=ON -DLP_BUILD_SOFT=OFF -DLP_ENABLE_DILIGENT=OFF
cmake --build build/lightprism --config Release --target lp_probe_grid_tests
ctest --test-dir build/lightprism -C Release -R probe_grid --output-on-failure
```

---

## 4. Ultimas Ondas e Fila Enxuta (30/12/2026)

- **Fechados e arquivados em `docs/finalizados/`:** `103`, `101` (`ctest` **205/205**, `pass_snapshot_test` **106/106 `max 0`**, Bloom `-66,7%` VRAM), `066` e Plano `19`.
- **Comprimidos / arquivados em `C:\Notused\docs_planos_processos_comprimidos_29_12\`:** `003`, `004`, `21_EXECUCAO`, `33`.
- **Em compilacao/validacao (`task-8382`):** Processos `100` (Uber-SDF retido) e `102` (`PlayWorldSnapshot` + `emSyncScene`), ambos `APTO` na revisao pre-build.
- **Processos ativos restantes (bugs/pendencias):** `086-B` (`BUG-057`), `087-B` (`BUG-384`), `088` (`BUG-385/386/387`), `089` (pos-build).
- **Verificadores estaticos:** `check_laws.py` (0 pioras), `check_engine_invariants.py` (0 erros, 8 invariantes OK), `check_include_cycles.py` (600 arquivos, 0 ciclos).
