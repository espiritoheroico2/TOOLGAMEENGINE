# 022: Limites de recursos e escala

**Autor:** Architech. **Data:** 30/12/2026. **Situação:** proposta, sem código. **Processo:** 117.
Nada foi compilado, executado ou medido aqui; números antigos vêm de documentos e podem estar desatualizados.

## 1. O que já existe

| Peça | O que faz | Onde |
|---|---|---|
| `SysMonitor` | CPU, RAM do sistema, working set do processo, VRAM usada e orçamento do DXGI, em outra thread | `apps/editor/sysmon.hpp:62-70`, `:306-319`, `:344-353` |
| Profiler | working set e pico de memória privada | `apps/editor/profiler.hpp:94-116` |
| Relatório de bancada | RAM e VRAM no fim | `apps/editor/bench_report.hpp:43`, `:174` |
| `perf.soak` | corrida longa com crescimento de RAM e VRAM | `console_host_cmds.cpp:540` |
| Teto de threads do `parallelFor` | `TOOL_THREADS` e `setMaxActiveThreads` | `engine/core/include/tool/core/parallel.hpp:52-63`, `:88` |
| Job Object em teste | já usado por um script de fumaça | `apps/gpu_test/gpu_window_smoke.py:48` |

Orçamento de streaming de texturas: **não achei** (busca por nomes; `texture_cache.hpp` é cache de compressão). Há descarte de textura invalidada (`engine/render/src/gpu_renderer_resources.cpp:325`) e de geometria sem uso (`gpu_renderer.hpp:220`), sem teto de bytes.

## 2. Limite de verdade ou simulação

| Recurso | Mecanismo | É limite? |
|---|---|---|
| RAM | Job Object com `JOB_OBJECT_LIMIT_PROCESS_MEMORY` sobre o **processo de teste** | **Sim**, de memória *comprometida* (commit), não de RAM física |
| RAM no editor | contagem e aviso | Não |
| Núcleos | máscara de afinidade no job (ou `SetProcessAffinityMask`) | **Sim** quanto a onde rodar; não reduz frequência nem cache |
| `TOOL_THREADS` | só o pool da engine | Simulação |
| VRAM | contabilidade própria da engine | **Simulação/aviso**. Não achei API do Windows que imponha teto de VRAM a um processo |

Conferido na documentação da Microsoft (sem enviar dados do projeto):
- [Job Objects](https://learn.microsoft.com/en-us/windows/win32/procthread/job-objects): a associação do processo ao job não se desfaz; filhos entram no job por padrão; há aninhamento desde o Windows 8.
- [Basic limits](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-jobobject_basic_limit_information): ao passar o limite de memória por processo, o **commit falha** (o processo não é morto pelo limite); `LIMIT_WORKINGSET` só fixa o working set (o resto vai para a paginação, não serve de teto); a afinidade do job vale para todos os processos dele.
- [Extended limits](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-jobobject_extended_limit_information): o job guarda `PeakProcessMemoryUsed`; há notificação sem bloquear (`JobObjectNotificationLimitInformation`).
- [SetProcessAffinityMask](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setprocessaffinitymask): bits são processadores lógicos; é herdada; acima de 64 processadores há regras de grupo.
- [SetVideoMemoryReservation](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_4/nf-dxgi1_4-idxgiadapter3-setvideomemoryreservation): declara o **mínimo** necessário, não um máximo.

## 3. Desenho

```mermaid
flowchart LR
  P["Projeto: requisitos (RAM, nucleos, VRAM)"] --> E["Editor: mede e avisa"]
  E -->|"botao Testar com limites"| L["Lancador (biblioteca)"]
  L -->|"CREATE_SUSPENDED, job, retoma"| J["Processo filho: jogo ou bancada"]
  J -->|"pico, saida, avisos"| R["Relatorio passa ou falha"]
  R --> E
```

Regra central: **o editor nunca entra em job com teto.** Um commit que falha vira `bad_alloc` ou falha de driver em qualquer linha; isso derrubaria o editor com trabalho na mão. O teto vale só para o filho. Antes de lançar, o editor salva uma **cópia** da cena em pasta temporária; o projeto não é tocado.

Nasce em biblioteca (`engine/core`, `tool/core/resource_limits.hpp`): `Budget{ramMB, cores, vramMB}`, lançador, amostragem de commit (`PrivateUsage`, já usado em `tests/newtoon_scale_test.cpp:42`) e de `QueryVideoMemoryInfo`. O editor só mostra.

| Ao estourar | No editor | No processo de teste |
|---|---|---|
| RAM | aviso `TOOL-` a 80% e 100% do orçamento; nada é apagado nem recusado | commit falha; o filho termina ou registra; o pai grava código de saída e pico. Resultado: **reprovado** |
| Núcleos | não se aplica | não há estouro: fica mais lento; o relatório compara p50 e p99 |
| VRAM | aviso; opção de reduzir textura no Play (com aviso, nunca calada) | a engine recusa a alocação nova acima do orçamento e usa textura de falta, com `TOOL-`; o driver ainda pode paginar sozinho |

Cuidados: usar commit, não working set (o `SysMonitor` hoje mostra working set, `sysmon.hpp:317`); commit inclui o que o driver mapeia, então o teto precisa de folga medida no jogo vazio. Com afinidade, passar também `TOOL_THREADS` igual ao número de núcleos: não confirmei que `hardware_concurrency` respeite a máscara (`parallel.hpp:61`). Há threads fora do pool (compilação de scripts `script_compiler.hpp:307`, texturas, log, vigia, console): só a afinidade as contém. A mensagem de limite na porta de conclusão não tem entrega garantida; confiar no código de saída e no pico.

## 4. Vazamento: Play/Stop repetido

| Item | Decisão |
|---|---|
| Rotina | comando `perf.leak cycles=50`: Play por 2 s, Stop, amostra; descarta os 5 primeiros |
| Amostra | commit, VRAM `CurrentUsage`, handles, threads; contagens: entidades, texturas (`gpu_renderer.hpp:535`), instâncias de script, DLLs, vozes, corpos |
| Reprova | contagem que não volta ao valor inicial; inclinação de commit acima de 0,2 MB por ciclo (proposta, calibrar) |
| Variantes | recarga de script, troca de cena, abrir e fechar projeto |
| Atribuição | build Debug dos testes de biblioteca com o heap de depuração do CRT; o contador de Release só diz **que** vaza |
| Teste do detector | vazamento plantado em cópia fora do repositório precisa reprovar (lei 47) |

## 5. Escada de escala

| Objetos | Parado | Em movimento | Com física |
|---|---|---|---|
| 10 mil | 3,58 ms (`--instances`, D3D12, CHANGELOG:537) | 24,71 ms (antigo, `--ecs-mover`, CHANGELOG:833) | 18 ms (estudo `RENDER_MILHOES.md`, data não registrada) |
| 50 mil | 6,1 ms (D3D12, CHANGELOG:812) | 104,04 ms (antigo) | não medido |
| 100 mil | 1,8 Vulkan / 2,6 D3D12 (CHANGELOG:811) | 221,09 ms antigo; 155 a 157 ms depois (`finalizados/35_PLANO_V09.md:52`) | 222,80 ms (física 56,9) |
| 500 mil | **não medido** | **não medido** | **não medido** |
| 1 milhão | 5,2 Vulkan / 5,8 D3D12 (CHANGELOG:811) | **não medido** (extrapolação antiga de 2,2 s) | **não medido** |

Os "parados" são de antes de várias mudanças: remedir é o primeiro passo. A matriz completa já está planejada e não feita ([plano 04, etapa 2](../planos/04_PLANO_ECS_FISICA_E_ESCALA.md)); este plano a usa. Uma cena salva tem teto de **100 mil** (`scene_limits.hpp:12`); 500 mil e 1 milhão só por geração em execução (`bench_cli.hpp:50`, `:64`) até esse teto ser revisto com medição.

## 6. Gargalos lidos no código

| Gargalo | Evidência | Efeito |
|---|---|---|
| Janela de mudanças satura em 4.096 | `world.hpp:54`; consumidores em `editor_hier.cpp:119`, `em_sync.cpp:226` | muito objeto movendo: varredura e sincronização totais |
| Matrizes: incremental só até `max(2048, n/8)` mudadas | `editor_hier.cpp:115` | acima disso, reconstrução completa |
| Objetos fora do Entity Manager (sombra, emissivo, translúcido, selecionado) vão pela CPU | CHANGELOG:811 | custo por objeto volta |
| Componentes grandes com texto (`MeshRenderer`) | `components.hpp:91`; estimativa de cerca de 650 B no estudo `RENDER_FILA_MEMORIA.md` | 1 milhão: cerca de 650 MB só nele (estimativa) |
| Instâncias reenviadas e ordenação de `Draw` no caminho da CPU | estudo `RENDER_FILA_MEMORIA.md` (linhas citadas lá são antigas, não reconferidas) | heap dinâmico e CPU |
| IA marca todo `Transform` | `wb_ai_runtime.hpp:18-23` | ver plano 021 |
| Script por objeto | uma chamada por instância por quadro (`editor_scripts.cpp`) | milhares de scripts não medidos |
| Física de corpos acordados | 56,9 ms a 100 mil (CHANGELOG:833) | teto prático da linha "com física" |

## 7. Ordem de ataque

| # | Etapa | Teste nomeado | Medida e critério (proposta) |
|---|---|---|---|
| L1 | Medir e avisar: orçamento no projeto, commit no `SysMonitor` | `budget_warns_at_80_and_100` | custo da amostra fora da linha principal; quadro igual |
| L2 | Lançador com job e afinidade | `limited_child_fails_alloc_parent_survives`, `affinity_child_sees_2_cores` | filho com 512 MB reprova; editor intacto |
| L3 | `perf.leak` | `leak_probe_catches_planted_leak` | 50 ciclos na cena de referência sem reprovar |
| L4 | VRAM por orçamento da engine (contar textura e buffer) | `vram_budget_refuses_with_code` | soma própria a menos de 15% do `CurrentUsage` descontada a base |
| S1 | Matriz 10 mil a 1 milhão, parado e movendo, 2 APIs, RAM e VRAM | medição (plano 04) | 3 rodadas; caso que não termina é registrado; rodar dentro de job com teto, para não paginar o PC |
| S2 | Saturação: limite proporcional ou lista direta de quem moveu | `change_tracker_lists_8000_writes` | movendo 50 mil melhor que S1; física até 3% mais lenta |
| S3 | O que sobrar na CPU: sombra e desenho no Entity Manager | `em_shadow_image_matches_cpu` | imagem igual; 100 mil parados com sombra |
| S4 | Enxugar componentes (texto vira identificador) | ida e volta de cena antiga | bytes por objeto antes e depois |
| S5 | Física: repouso por ilha e LOD de simulação | `sleeping_island_costs_near_zero` | 100 mil dormindo sem custo mensurável |
| S6 | Subir o teto de 100 mil da cena, se S1 a S4 permitirem | `scene_500k_saves_and_reloads` | tempo de abrir e RAM registrados |

Metas, sem promessa: 100 mil movendo abaixo de 33 ms; 500 mil parados abaixo de 16,6 ms; 1 milhão movendo na CPU não tem caminho provado e pediria movimento na GPU (plano próprio).

## 8. Não verificado

Nada foi medido agora. Comportamento do driver AMD e do Diligent quando o commit falha; `hardware_concurrency` sob afinidade; job aninhado quando o editor é aberto por outra ferramenta que já usa job; estado atual dos estudos de render (são anteriores); versões não Windows (Job Object não existe: só aviso).

## 9. Respostas à primeira sentença (30/12, vale sobre o texto acima)

**Ordem declarada:** L1, L2, S1, L3, L4, S2 a S6. A S1 só começa com a memória comprometida medida (L1) e o processo com teto (L2).

**Base da medição:** quem faz commit é o João, então o commit sozinho não identifica o que rodou. Cada resultado grava o commit, o SHA-256 do executável medido, a API, a resolução e a data. Comparações só valem com o "antes" e o "depois" medidos na mesma máquina, no mesmo dia, sem build rodando: mediana de 3, com p50 e p99. O instrumento é a bancada que já existe (`bench_cli.hpp`, `bench_report.hpp`).

| Etapa | Acréscimo |
|---|---|
| L1 | chave ausente no projeto = sem orçamento, como hoje (lei 134). Teste: projeto antigo abre e não avisa nada |
| L2 | cada corrida tem uma pasta própria no diretório temporário. O filho grava `relatorio.json.tmp` e renomeia no fim; o pai só lê o nome final. Sem ele, o resultado é "o processo caiu", com código de saída e pico lidos do job. A pasta é apagada pelo pai ao terminar; sobras de um pai que caiu saem na próxima corrida. Handles em objeto RAII (lei 36), funções até 80 linhas (lei 34). Teste: `limited_child_crash_leaves_no_partial_report` |
| L3 | limiar calibrado com 5 corridas limpas: maior inclinação vista vezes 2. Até lá, 0,2 MB por ciclo é só proposta. Build Debug em pasta própria, sem tocar no `ToolEditor.exe` Release |
| L4 | aviso com contexto (lei 38): `TOOL-Exxx: textura "<nome>" (<MB> MB) recusada: orcamento de VRAM <usado>/<limite> MB`. Uma vez por textura; o código é reservado ao programar |

## 10. Respostas à segunda sentença (30/12)

- **`project.hpp` (1.188 linhas):** recebe no máximo 2 linhas, o `#include` e a chamada, e fica em até 1.190. Ler, gravar e validar o orçamento moram em `apps/editor/resource_budget.hpp`, novo.
- **Tela:** L1 e L2 entregam biblioteca, comando de console e avisos no Console. Botão e painel ficam fora das duas e só começam com plano do Painter aprovado.
- **Códigos reservados** (livres na busca de 30/12 em `engine`, `apps` e `docs`): `TOOL-W250` orçamento de RAM a 80%; `TOOL-W251` a 100%; `TOOL-W252` fila de raios da IA cheia ([021](021_IA_NAVEGACAO_E_VISAO.md)); `TOOL-W253` orçamento de VRAM a 80%; `TOOL-E250` processo de teste reprovado pelo limite; `TOOL-E251` textura recusada pelo orçamento de VRAM.
