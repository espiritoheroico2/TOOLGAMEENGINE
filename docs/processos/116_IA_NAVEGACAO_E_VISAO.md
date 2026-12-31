# 116. IA: perseguição, fuga, desvio, pulo, radar e cone de visão

**Aberto em:** 30/12/2026. **Situação:** APROVADO na 3ª sentença, só como plano; IA0 liberada. **Commit-base:** `ba3eedf`, com lotes não commitados.
**Plano julgado:** [arch/021](../arch/021_IA_NAVEGACAO_E_VISAO.md).

## Pedido do João

> Melhore a I.A, melhore as funções de perseguição, fuga, navegação... Faça a I.A pular sob obstáculos, subir rampas, desviar obstáculos, e ter um radar, um cone de visão para detectar um objeto no campo de visão. Quero a I.A extremamente otimizada.

## Quem produz e quem consome

A biblioteca `engine/ai` produz decisão e movimento; a Newtoon responde aos raios; `wb_ai_runtime.hpp` leva o resultado ao `Transform`; script e blocos consomem na IA8.

## Decisões de quem coordena

- A biblioteca é estendida, não refeita, e o agente continua cinemático.
- Primeiro medir (IA0). Nenhuma meta de tempo do plano é promessa: são critérios a confirmar.
- `chase` e `flee` da E3c em linha reta só são entregues ao João como passo intermediário: o pedido dele só fecha com desvio, rampa e pulo (IA4 a IA6).
- "Pular sob obstáculos" foi lido como pular **sobre** obstáculos. Passar por baixo, abaixado, não está no plano.
- 2D fica fora deste plano e isso é dito ao João.

## Perguntas ao Juiz

1. A fatia de percepção por índice mantém o determinismo que a biblioteca promete?
2. Os limites (degrau 0,4 m, 45 graus, pulo 1,2 m, queda 3 m) têm teste para os dois lados?
3. O que acontece com um agente cujo alvo é apagado ou desativado no meio do quadro?

## Testes

Nenhum foi feito: é planejamento, sem código. Cada etapa do plano traz o teste que falha antes e o critério de medida.

## Sentença do Juiz (30/12/2026)

PROCESSO 116 — IA: perseguição, fuga, desvio, pulo, radar e cone de visão
SENTENÇA: DEVOLVIDO (rito 1: autos sem leis aplicáveis, sem réu listado e sem "quem pode editar o quê")
LEIS: 13 e CLAUDE.md (código novo em arquivo próprio) — plano silente; systems.hpp tem 442 linhas. 15 — engine/CMakeLists.txt:18 `ai` depende só de `tool_ecs`; Newtoon só entra por interface, plano silente. 18 — Newtoon não exposto ao script, plano silente. 37/136 — fila de raios com teto sem contador de descarte. 47/56 — testes de limite incompletos. 74 — cumprida nos critérios; IA0 sem fonte de medição headless.
PERGUNTAS À DEFESA: (1) Determinismo da fatia por índice: sim, com leitura congelada e desempate por índice; o empate do `Raycast` comum segue sem prova (IA2). (2) Limites: não; degrau só tem o lado de subir, 45 graus sem teste nomeado, queda só o lado da recusa, pulo sem teste em 1,2 m; `normal.y >= 0,7` é 45,6 graus. (3) Alvo apagado no meio do quadro: o plano não responde; hoje `chase` para (`systems.hpp:169-170`, `world.hpp:180-186` checa geração).
LACUNAS QUE IMPEDEM O IA0: (a) autos: listar leis, arquivos do réu e quem edita; (b) IA0 diz "p99 pela zona existente", mas `AiTick` só existe no editor (`editor_play_lifecycle.cpp:176`); o bench sem janela precisa de fonte de tempo própria e das zonas por sistema; (c) medição com "menos de 5%" exige máquina ociosa (há build rodando); (d) citação: 1.968 ms e 300/1.200 estão em `CHANGELOG.md:420`, não `:386`.
LACUNAS POR ETAPA (declarar no plano já): IA1 — limiar do editor é `max(2048, n/8)` (`editor_hier.cpp:115`), não 4.096. IA2 — interface de raios injetada por `wb_ai_runtime.hpp`; contador de raios descartados. IA3 — grade só indexa pedestres (`systems.hpp:87-103`); radar por máscara exige grades por categoria; célula de 4 m exige `forRadius`. IA4 — decidir o alvo apagado e testar (`ai_target_removed_mid_tick`). IA5 — `ai_steps_0_4` sem o lado 0,5 recusado; teste de 45 graus; queda aceita até 3 m. IA6 — testes em 1,19 e 1,21 m. Todas — nomes dos arquivos novos.
CORREÇÕES FEITAS: nenhuma (processo devolvido; plano, código e livro intactos).
NÃO VERIFICADO: build, testes e medições não foram rodados; Newtoon lido só por trecho; estado mutável do `Raycast` não conferido; ABI "após 21" no plano 020 não conferido; "auditoria finalizada 01" não conferida.
DENÚNCIAS FORA DO PROCESSO: nenhuma.
COMO REVERTER: apagar a seção "Sentença do Juiz" deste arquivo.

## Defesa (30/12)

- **Leis aplicáveis:** 13, 15, 18, 21, 22, 37, 47, 56, 74 e 136.
- **Réu e quem edita:** `engine/ai/include/tool/ai/` (`systems.hpp`, `components.hpp`, `spatial_grid.hpp` e os quatro arquivos novos), `apps/editor/wb_ai_runtime.hpp`, `apps/ai_bench/` (novo) e `tests/`. Só quem coordena edita, um lote por vez. Na IA8 entram Flow (nomes e blocos) e Painter (Inspector), cada um com plano próprio.
- As demais lacunas estão respondidas na seção 10 do plano, que vale sobre o resto.
- **Discordância:** a lacuna da IA1 trocava um limite pelo outro. Os dois existem no código e a seção 10 cita ambos.

## 2a sentença do Juiz (30/12/2026)

PROCESSO 116 — 2a julgamento, após a defesa
SENTENÇA: REPROVADO (lacuna única e pequena; sem ela, IA0 segue bloqueado)
LEIS: rito 1 — fechado (leis 13, 15, 18, 21, 22, 37, 47, 56, 74, 136; réu e editor listados). Lei 13/15 — cumprida no texto (arquivos novos; RayBatchFn). Lei 74 — cumprida na IA0 (steady_clock, p50/p99 próprios, PC sem build).
CONFERIDO: 4.096 (`world.hpp:54`, limite da janela do ECS) e max(2048, n/8) (`editor_hier.cpp:115`) são dois limites distintos; a discordância está correta. Retiro meu apontamento da 1a sentença: o texto antigo os misturava, o novo os separa.
LACUNAS QUE IMPEDEM O IA0: (1) `docs/arch/021` seção 8, linha de IA0 ainda diz "métrica tick:AiTick (p99) pela zona existente"; a seção 10 diz o contrário (steady_clock próprio). Por a seção 10 valer sobre o resto, o texto precisa ser corrigido na linha da seção 8.
LACUNAS POR ETAPA: IA6 — "profundidade de 1,5 m: o mesmo" não traz valores; fixar pares (1,49 pula e 1,51 recusa) antes da IA6. Demais etapas (IA1 a IA8): respostas bastam.
NÃO VERIFICADO: nada compilado ou medido; mesmos itens da 1a sentença.
CORREÇÕES FEITAS: nenhuma.
COMO REVERTER: apagar esta seção.

## 3a sentença do Juiz (30/12/2026)

PROCESSO 116 — 3o julgamento
SENTENÇA: APROVADO (somente como plano; a IA0 está liberada para começar)
LEIS: 74 — cumprida: IA0 mede p99 por sistema com steady_clock do próprio tool_ai_bench, sem zona do editor, PC sem build (`docs/arch/021` seção 8 linha 102 e seção 10). 13 e 15 — cumpridas (arquivos novos; RayBatchFn; tool_ai só depende de tool_ecs, `engine/CMakeLists.txt:18`). 18 — cumprida (nenhum tipo Newtoon na IA).
LACUNAS: nenhuma nos dois pontos pedidos. Cada item de IA1 a IA8 tem teste nomeado e critério, e as respostas das etapas bastam.
NÃO VERIFICADO: nada compilado, rodado ou medido; o empate do Raycast comum segue para a IA2.
CORREÇÕES FEITAS: nenhuma.
COMO REVERTER: apagar esta seção.

## IA0: linha de base medida (30/12)

`tool_ai_bench` (`apps/ai_bench/main.cpp`), Release, Xeon de 10 núcleos e 20 threads, sem build rodando. 300 ticks, mediana de 3 corridas, chão de 200 x 200 m sem obstáculos. Mede só a biblioteca: sem `Transform`, desenho, física ou script.

| Agentes | Tick (p50) | Maior p99 | Grade | Rota | Perseguir | Separação | Mover | Variação |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 mil | 0,122 ms | 1,458 ms | 0,034 | 0,022 | 0,010 | 0,030 | 0,021 | 8,3% |
| 10 mil | 1,413 ms | 1,971 ms | 0,214 | 0,321 | 0,115 | 0,503 | 0,245 | 6,6% |
| 50 mil | 13,795 ms | 21,341 ms | 1,147 | 0,473 | 0,171 | 11,401 | 0,583 | 4,1% |

As colunas por sistema trazem a mediana das três corridas.

- **Determinismo:** o estado final foi igual nas 3 corridas e com 1, 4 e todas as threads.
- **Critério de 5% não atingido** em 1 mil e 10 mil agentes. Ganho menor que uns 10% nesses tamanhos não deve ser declarado.
- **Gargalo:** com 50 mil, a separação entre agentes toma cerca de 83% do tick. A área é fixa, então a multidão fica densa (1,25 agente por m²) e cada um olha todos os vizinhos das células em volta. O teto de vizinhos da IA1 ataca isso.
- A extrapolação do plano (13 a 15 ms para 10 mil) estava errada para agentes a pé: ela vinha de uma cena com carros, dentro do editor.
- **Não medido:** o cenário do plano com 200 obstáculos, que só faz sentido depois do desvio (IA4).
