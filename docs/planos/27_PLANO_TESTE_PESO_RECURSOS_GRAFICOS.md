# Plano 27 — Teste Determinístico de Peso de Recursos Gráficos (`perf.feature_weight`)

> Criado em 26/12/2026, a pedido do João, sob disciplina da **Lei 4** (Pilar 1: Render multi-backend estável; Pilar 3: Escala comprovada).
> **Somente planejamento:** nenhuma edição de código C++/Python nesta rodada.

## Capa

### 1. Objetivo
Medir de forma determinística o custo isolado de cada configuração gráfica da engine — partindo de um **baseline zerado** (tudo OFF) e ligando **um recurso por vez em 2 níveis (Mínimo e Máximo)** após aquecimento (`warmup`) — para comparar pares concorrentes (ex.: Sombras Locais RT vs Light Prism, DDGI vs RT GI, Forward vs Forward+ vs Deferred vs Prism+, GTAO vs SSAO) e exportar relatórios Markdown + CSV entre **Vulkan, D3D12 e OpenGL** sem alterar a cena do usuário.

### 2. É necessário?
Sim. Hoje `apps/editor/console_host_cmds.cpp:520` oferece apenas `perf.sweep`, que:
- Testa um subconjunto fixo de 9 flags (`console_features.hpp`) em **um único nível padrão** (não testa Mínimo vs Máximo, nem `rt.localShadows` em `dxr` vs `lightprism`, nem `Forward`/`Forward+`/`Deferred`/`Prism+`, nem `FSR`/`SSAO`).
- Não calcula `p95Ms`, nem exporta tabela comparativa lado a lado (Mínimo vs Máximo + pares concorrentes) em **Markdown + CSV** entre Vulkan, D3D12 e OpenGL.
Sem esse diagnóstico, decisões de renderização (ex.: quanto pesa `rt.localShadows` no DXR vs Light Prism em 1080p) ficam no achismo.

### 3. Estado real

| Peça | Onde está hoje | Situação |
|---|---|---|
| Registro de features e presets (`minimal`, `raster`, `rt`, `all`) | `apps/editor/console_features.hpp:118-170` | Pronto (faltam níveis Min/Max e pares) |
| Varredura simples (`perf.sweep`) e `perf.snapshot` | `apps/editor/console_host_cmds.cpp:503-520` | Em parte (1 nível só, sem `p95Ms`, sem CSV) |
| Métricas de quadro (`FrameRenderStats`, zonas GPU, VRAM, draw calls) | `apps/editor/profiler_export.hpp:44-52` | Pronto |
| Runner externo multi-API (`--api d3d12 vulkan`) | `tools/perf_roteiro.py:1-100` | Em parte (não gera tabela Min/Max nem CSV) |
| Comando `perf.feature_weight` + `tools/perf/feature_weight.py` | — | Não existe |

### 4. Fora do escopo
- Otimizar shaders ou corrigir gargalos encontrados (vai para os planos `03` e `08` após a medição).
- Alterar a cena aberta do usuário em disco (o comando sempre restaura o estado original ou roda em cena sintética determinística).

### 5. Depende de
- Fim do build/teste em andamento (`task-5853`).
- Aprovação do **Juiz-1** nos autos `049` antes de editar C++/Python.

### 6. Etapas

| Etapa | Título | Tamanho | O que libera | Situação |
|---|---|---|---|---|
| 1 | Catálogo Min/Max + Baseline Zerado em `console_features` | P | Matriz declarativa de todos os recursos gráficos com estado `Off`, `Min` e `Max` | Planejado |
| 2 | Comando `perf.feature_weight` em `console_host_cmds` | M | Execução automática `Baseline -> (Warmup + Medição Min/Max)` + pares concorrentes + `p95Ms` | Planejado |
| 3 | Runner `tools/perf/feature_weight.py` (Vulkan, D3D12, OpenGL) | P | Execução multi-API + exportação Markdown e CSV lado a lado | Planejado |

### 7. Decisões do usuário
1. **Usar cena sintética determinística como padrão do runner?** Recomendação: **Sim** (câmera fixa, N luzes pontuais + sol + materiais PBR), com opção `--project/--scene` para testar cenas reais sem gravar nelas.
2. **Estender `console_features.hpp` e `console_host_cmds.cpp` em vez de duplicar comando paralelo?** Recomendação: **Sim** — reaproveita `SnapArgs`, `featCtx()`, `FrameRenderStats` e o mecanismo de `sweep_` já existente.

---

## Ficha — Etapa 1: Catálogo Min/Max + Baseline Zerado

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Definir a tabela determinística de recursos gráficos com 3 estados explícitos (`Off`, `Min`, `Max`) e o comando de baseline zerado (`all_off`). |
| **Por que agora** | Sem definição única de "Mínimo" e "Máximo" por recurso (ex.: sombra `512` vs `4096`, `rt.scale 2` vs `0`, `pointShadows 1` vs `4`), cada medição usa parâmetros diferentes e não é comparável. |
| **Arquivos** | `apps/editor/console_features.hpp` (364 linhas — adicionar struct `WeightSpec` e lista `featureWeightSpecs()`), teste unitário em `tests/` (sem janela). |
| **Passos** | 1. Garantir que o baseline `all_off` desativa explicitamente: sombras CSM, `pointShadows`, DDGI/`gi.probes`, `rt` (`rt.reflections`, `rt.gi`, `rt.ao`, `rt.shadows`, `rt.localShadows`), `ssr`, `volumetric`, `bloom`, `ao` (GTAO/SSAO), `fsr`, `post-fx`. 2. Mapear cada recurso para `{nome, grupo, cfgMin, cfgMax}` incluindo pares concorrentes: `rt.localShadows (dxr)` vs `rt.localShadows (lightprism)` vs `pointShadows (raster)`, `gi.probes (ddgi)` vs `rt.gi`, `gtao` vs `ssao`, `render.path (forward|forward+|deferred|prism+)`. 3. Restaurar estado original ao fim. |
| **Testes** | `ConsoleFeatures.WeightSpecsValid`: verifica que toda chave de `cfgMin`/`cfgMax` é aceita por `console_features::set()` e que `all_off` desliga todos os recursos pesados. Falha antes (função não existe); passa após. |
| **Medição** | Não se aplica (etapa de configuração pura). |
| **Aceite** | - [ ] 100% dos recursos listados têm `Off`, `Min` e `Max` válidos.<br>- [ ] Estado original do editor é restaurado integralmente após o ciclo. |
| **Riscos** | Algum campo novo de `RenderSettings` ficar ligado no baseline. Mitigação: teste unitário verifica explicitamente cada flag após `applyAllOff()`. |
| **Como reverter** | Remover `WeightSpec` e `featureWeightSpecs()` de `console_features.hpp`. |
| **Leis** | Lei 4, Lei 13 (364L < 1.200L), Lei 34 (funções <= 80L). |

---

## Ficha — Etapa 2: Comando `perf.feature_weight` (`warmup` + `p95/p99` + GPU zones)

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Implementar `perf.feature_weight [frames=120] [warmup=30] [json]` no console de diagnóstico para medir baseline + cada recurso em Mínimo e Máximo e calcular deltas e comparações entre pares concorrentes. |
| **Por que agora** | `perf.sweep` hoje não mede `p95Ms`, não testa Min/Max e não calcula a tabela de comparação entre pares concorrentes. |
| **Arquivos** | `apps/editor/console_host_cmds.cpp` (663 linhas), `apps/editor/profiler_export.hpp` (269 linhas — helper opcional de estatística `p95`/`p99` se ainda não existir). |
| **Passos** | 1. Reusar a máquina de estados `sweep_` de `console_host_cmds.cpp`: primeiro mede `baseline (all_off)` após `warmup` quadros (evita contar compilação de shader); depois percorre cada item em `Min` e `Max`. 2. Coletar por passo: `avgMs`, `p95Ms`, `p99Ms`, `gpuMs`, top 3 zonas de GPU, `drawCalls`, `vramMB`, e `deltaMs = step.avgMs - baseline.avgMs`. 3. Gerar seção `comparisons` no JSON comparando: `rt.localShadows (dxr)` vs `lightprism`, `ddgi` vs `rt.gi`, `gtao` vs `ssao`, `forward` vs `forward+` vs `deferred` vs `prism+`. 4. Restaurar configurações originais ao terminar ou cancelar. |
| **Testes** | `PerfFeatureWeight.StatsAndComparisons`: teste unitário da agregação (`avg`, `p95`, `p99`, `deltaMs` e cálculo de vencedor nos pares concorrentes) com amostras sintéticas. |
| **Medição** | Cena sintética determinística 1080p: baseline `all_off` + ~12 recursos x 2 níveis (~25 passos x 150 quadros = ~3.750 quadros por API). |
| **Aceite** | - [ ] `perf.feature_weight` roda sem travar e restaura as configurações.<br>- [ ] Saída `#json {...}` contém `baseline`, `steps[]` (min/max) e `comparisons[]`.<br>- [ ] `warmup` descarta os primeiros N quadros antes de acumular `avg`/`p95`/`p99`. |
| **Riscos** | Compilação de shader ou troca de pipeline (`Forward` -> `Deferred`) demorar mais que 30 quadros de warmup em algum driver. Mitigação: `warmup` parametrizável (padrão `30`, até `600`) e descarte de picos de troca. |
| **Como reverter** | Remover o registro de `perf.feature_weight` em `console_host_cmds.cpp`. |
| **Leis** | Lei 4, Lei 13 (663L < 1.200L), Lei 34 (funções <= 80L). |

---

## Ficha — Etapa 3: Runner `tools/perf/feature_weight.py` (Vulkan, D3D12, OpenGL)

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Criar o script `tools/perf/feature_weight.py` para rodar `perf.feature_weight` nos backends `vulkan`, `d3d12` e `opengl`, e gerar um único relatório comparativo em Markdown + CSV. |
| **Por que agora** | Rodar manualmente em 3 APIs e cruzar JSONs na mão é lento e propenso a erro; `tools/perf_roteiro.py` já provou o padrão `--console-script` sem janela. |
| **Arquivos** | Novo `tools/perf/feature_weight.py` (reaproveitando o padrão de `tools/perf_roteiro.py`, sem alterar projetos do usuário). |
| **Passos** | 1. Aceitar `--apis vulkan,d3d12,opengl`, `--frames`, `--warmup`, `--out`, e `--project/--scene` (ou gerar cena sintética temporária em `--out` e apagar no fim). 2. Invocar `ToolEditor.exe --api <api> --console-script <script>` e capturar `#json {...}`. 3. Gerar `<out>/feature_weight_report.md` (tabela de peso Min/Max por recurso + tabela de pares concorrentes por API) e `<out>/feature_weight_report.csv`. |
| **Testes** | Teste unitário em Python (`unittest` sem abrir `ToolEditor.exe`) validando o parser de `#json` e a geração de Markdown + CSV com fixture simulada das 3 APIs. |
| **Medição** | Tempo total de execução das 3 APIs e legibilidade da tabela comparativa (delta ms e % sobre baseline). |
| **Aceite** | - [ ] Gera `.md` e `.csv` válidos comparando Vulkan, D3D12 e OpenGL.<br>- [ ] Não grava nenhum arquivo dentro do projeto testado (só em `--out`).<br>- [ ] Se uma API não for suportada no host, registra `unavailable` sem abortar as outras. |
| **Riscos** | OpenGL não suportar recursos exclusivos de DXR/RT hardware. Mitigação: marcar passo como `unsupported` no JSON/CSV quando a feature não existir na API. |
| **Como reverter** | Apagar `tools/perf/feature_weight.py`. |
| **Leis** | Lei 4, Lei 47 (critério objetivo e saída determinística), Lei 74. |
