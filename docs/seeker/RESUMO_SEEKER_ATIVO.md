# Resumo Seeker Ativo (Documento Vivo)

> Unico documento vivo para achados, comandos de medicao e revisoes curtas. **Proibido criar `.md` avulsos na raiz de `docs/seeker/`** — historico antigo arquivado em `C:\Notused\docs_seeker_historico_29_12\`.

---

## 1. Bugs Abertos (4) + Antigos a Reconferir (0) — `docs/referencia/BUGCOUT.md`

> **Status em 30/12/2026, 15:15:** **415/419 corrigidos (99,0%)**, **0 parciais**, **4 abertos**. Auditoria do [processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md): nota 7, INAPTO pelo `BUG-413`; corrigido depois, sem nova auditoria.

### Abertos (`BUGCOUT.md` secao 4)
- **BUG-408**: queda dos testes na CI; espera execução verde no GitHub.
- **BUG-385** `[P1]`: `p99` no Vulkan com mediana de 8,0 ms (meta < 6). Os picos aparecem também no D3D12.
- **BUG-386** `[P1]`: 315 MB de RAM no Vulkan (era 357; meta < 280; D3D12 256).
- **BUG-387** `[P1]`: segundo quadro de 421 a 435 ms no Vulkan e 474 a 499 no D3D12 (era 655 no D3D12; meta < 250).

### Antigos Reconferidos e Fechados em 30/12 (`BUGCOUT.md` secao 6)
- **BUG-062** (`0.7.19-beta`): obsoleto/inexistente — Dear ImGui removida (`0` ocorrencias em `apps/editor/`); `Delete`/`F2` isolados (`CHANGELOG.md:1223`); editor 100% `SpriteUi::TextField` (`test_elements.cpp:208-315`, `SpriteUI.Upstream099` 37/37, `editor_selftest` 1.651/1.651).
- **BUG-065** (`0.7.18-beta`): corrigido — `apps/gpu_test/main.cpp:200,320,486` valida `pointOk`/`emOk`/`brightOk` sem excecao OpenGL; `gpu_test_opengl` verde no `ctest` 207/207; `TOOL-W142` (`gpu_renderer_init.cpp:17`) sem divergencia; `shader-parity` `espelhos_divergentes=0`.
- **BUG-066** (`0.7.18-beta`): corrigido (paridade CPU↔GPU) — ambos aplicam bloom apenas sobre emissao (`apps/editor/editor_state_view.cpp:95` usa `applyGlowRgba8` + `glowLinear()`; `apps/gpu_test/main.cpp:301,313`; `CHANGELOG.md:912`).
- **BUG-070** (`0.7.2-beta`): fora do codigo da engine — 96 B eram `dlopen`/JACK no `miniaudio` em Linux (`docs/estudos/AUDITORIA_DESEMPENHO.md:37`); no Windows o audio usa WASAPI nativo (`TOOL_AUDIO_MINIAUDIO` so liga fora do Windows em `engine/audio/src/audio.cpp:116-123`).

---

## 2. Achado Comprovado — `BUG-384` (`TOOL_DUMP_BUG384=1`)

- **Sintoma:** `bench_open_editor.py` com `--api vulkan` e `TOOL_DUMP_BUG384=1` **nao gera** `build/diag/bug384_pass_dump.txt`.
- **Causa raiz:** `bench_open_editor.py:187-196` sempre passa `--ui-gpu` (caminho zero-copy GPU). Em `apps/editor/editor_render_scene.cpp:598-603`, `canZeroCopyView(0)` retorna `outPixels = nullptr`; `dumpBug384Pixel()` (`apps/editor/editor_state_view.cpp:12-13`) aborta imediatamente quando `!px`.
- **Como coletar:** rodar `ToolEditor.exe` **sem `--ui-gpu`** (forca readback CPU) ou adicionar readback pontual do pixel `(786, 368)` no gancho GPU.

---

## 3. Comandos Prontos de Medicao (`088-M`)

```powershell
# 088-M: D3D12 vs Vulkan em janela real (p99, gpuFrameMs, presentSwapMs, gpuTop)
python tools/bench_open_editor.py --project "<CAMINHO_DO_PROJETO>" --scene Main --api d3d12 --frames 120 --warmup 20
python tools/bench_open_editor.py --project "<CAMINHO_DO_PROJETO>" --scene Main --api vulkan --frames 120 --warmup 20

# 088-M: RAM/VRAM no mesmo fluxo aberto
python tools/bench_open_editor.py --project "<CAMINHO_DO_PROJETO>" --scene Main --api vulkan --cmds "perf.snapshot frames=120 warmup=20" "perf.bench quadros=120" "perf.soak 120"

# 088-M: Comparativo automatizado Vulkan vs D3D12 + diff contra run_*.json anterior
python tools/perf_roteiro.py --exe "Projeto Final\ToolEditor.exe" --project "<CAMINHO_DO_PROJETO>" --scene Main --frames 120 --soak 120
```

---

## 4. Ultimas Ondas e Fila Enxuta (30/12/2026)

- **Fechados e arquivados em `docs/finalizados/`:** `103`, `101` (`ctest` 205/205, Bloom `-66,7%` VRAM), `100`, `102` (`ctest` **207/207 (100%)**, `Editor.UiRetainedUber` `0.03s`, `Editor.PlaySnapshot` `0.55s`, `editor_selftest` `1.651/1.651` em `67.54s`, 18/18 GPU tests verdes), `086` (`BUG-057` fechado por A3 do Joao), `066` e Plano `19`.
- **Comprimidos / arquivados em `C:\Notused\docs_planos_processos_comprimidos_29_12\`:** `003`, `004`, `21_EXECUCAO`, `33` (e 3 arquivos de `ProbeGrid` legado em `C:\Notused\probe_grid_legado_29_12\`).
- **Processos ativos restantes (bugs/pendencias):** `087-B` (`BUG-384`), `088` (`BUG-385/386/387`), `089` (pos-build).
- **Verificadores estaticos (`mge_bot.py scan` 30/12):** `check_laws.py` (`13: 2, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`), `check_engine_invariants.py` (0 erros, 8 invariantes OK), `check_include_cycles.py` (603 arquivos, 0 ciclos), `bugcout.py` (**393 bugs, 389 corrigidos, 4 abertos**), `shader-parity` (`espelhos_divergentes=0`, 46 cbuffers).
