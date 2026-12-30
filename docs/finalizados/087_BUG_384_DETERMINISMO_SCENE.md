# Processo 087 — [P0] Determinismo de Render (`BUG-384`)

- **Prioridade:** **P0** (Determinismo de render)
- **Status:** **CONCLUÍDO (30/12)**: `BUG-384` fechado; provas na seção 6 do [104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md). O texto abaixo é o histórico de 29/12.

## 1. Delta Pendente — `087-B` (`BUG-384`)
- **Problema:** pixel não-determinístico `(786, 368)` na vista `Scene` (1280x720) entre execuções idênticas (`A12` / `968dc0f`).
- **Achado de execução (29/12):** `bench_open_editor.py` usa `--ui-gpu` (zero-copy, `editor_render_scene.cpp:598-603`), retornando `outPixels = nullptr` e fazendo `dumpBug384Pixel()` (`editor_state_view.cpp:12-13`) abortar antes de gravar `build/diag/bug384_pass_dump.txt`.
- **Próximo passo (`087-A -> 087-B`):**
  1. Rodar `ToolEditor.exe` 2x idênticas com `TOOL_DUMP_BUG384=1` **sem `--ui-gpu`** (ou rodar `scene_determinism_same_frame` + `tools/tests/run_n.py` 20x) para identificar o 1º passe divergente.
  2. Abrir `087-B` ao Juiz com a causa raiz exata e provar **20/20** execuções idênticas (tolerância `0`).
