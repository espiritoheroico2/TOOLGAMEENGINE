# Processo 049 — Plano 27: Teste Determinístico de Peso de Recursos Gráficos

- **Autor:** Professor Flow
- **Juiz:** Juiz-1 (`28ffb3ac-909c-4778-838b-8f4af13bd5b0`)
- **Plano:** [docs/planos/27_PLANO_TESTE_PESO_RECURSOS_GRAFICOS.md](../planos/27_PLANO_TESTE_PESO_RECURSOS_GRAFICOS.md)
- **Data:** 26/12/2026
- **Situação:** Plano **aprovado** em 26/12; nada programado (recurso novo, fora da fila de correções).

---

## 1. Objeto e Alinhamento à Lei 4
Solicitação de aprovação de plano para criar o teste determinístico de peso de recursos gráficos (`perf.feature_weight` + `tools/perf/feature_weight.py`), atendendo diretamente a **Lei 4**:
- **Pilar 1 (Render multi-backend estável):** compara o custo real de cada recurso em Vulkan, D3D12 e OpenGL.
- **Pilar 3 (Escala comprovada):** mede com dados objetivos (`avgMs`, `p95Ms`, `p99Ms`, `gpuMs`, `drawCalls`, `vramMB`, `deltaMs` vs baseline zerado) em dois níveis (**Mínimo** e **Máximo**), além de pares concorrentes (ex.: Sombras Locais RT vs Light Prism, DDGI vs RT GI, Forward vs Forward+ vs Deferred vs Prism+, GTAO vs SSAO).

---

## 2. Provas de Código e Leis

### Lei 3 (<= 2 páginas por etapa)
Capa curta + 3 fichas compactas dentro do limite do `MODELO_DE_PLANO.md`.

### Lei 13 (Arquivo > 1.200 linhas não cresce)
- `apps/editor/console_features.hpp`: **364 linhas** (< 1.200L)
- `apps/editor/console_host_cmds.cpp`: **663 linhas** (< 1.200L)
- `apps/editor/profiler_export.hpp`: **269 linhas** (< 1.200L)
- `tools/perf/feature_weight.py`: **novo arquivo**

### Lei 34 (Funções <= 80 linhas)
Toda nova função em `console_features.hpp` e `console_host_cmds.cpp` será mantida <= 80 linhas, reaproveitando `SnapArgs`, `beginSweep` e `FrameRenderStats` já existentes.

### Reaproveitamento (sem duplicar infraestrutura)
- `apps/editor/console_host_cmds.cpp:520` já possui `perf.sweep` (que testa 9 features em 1 nível só). O Plano 27 estende essa base com baseline `all_off`, catálogo Min/Max, `warmup`, `p95Ms`, comparação de pares e exportação Markdown + CSV.
- `tools/perf_roteiro.py` já estabelece o padrão `--console-script` e leitura de `#json {...}` sem alterar a cena do usuário.

---

## 3. Arquivos Liberados (somente após `SENTENÇA: APROVADO`)
- **Etapa 1:** `apps/editor/console_features.hpp`, teste unitário em `tests/`.
- **Etapa 2:** `apps/editor/console_host_cmds.cpp`, `apps/editor/profiler_export.hpp`, teste unitário em `tests/`.
- **Etapa 3:** `tools/perf/feature_weight.py` + teste unitário Python.

---

## 4. NÃO VERIFICADO
- Compilação e execução de `ToolEditor.exe` e `ctest` (nenhum código foi editado ou compilado nesta rodada).

---

## 5. Sentença do Juiz-1
**SENTENÇA:** `APROVADO (plano)` (26/12/2026).

- Leis 3, 4, 5, 13, 34, 47 e 74 cumpridas.
- Observação: as 2 decisões da seção 7 do Plano 27 aguardam aceite do João antes da execução.
- `NÃO VERIFICADO`: compilação C++, execução de `ToolEditor.exe` e `ctest`.
