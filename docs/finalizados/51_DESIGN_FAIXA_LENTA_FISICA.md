# 51 — Revisão de arquitetura: faixa lenta (G3) e sono da física Newtoon

Data: 2026-12-03. Status: **aprovada**. Escopo A (remoção da faixa lenta) concluído. Escopo B concluído em forma de observador: `Stats::restingBodies` conta corpos acordados com timer de sono correndo, sem mudar a física (hash da cena de 1000 caixas igual a `0c1b562672bf6897`, 65 testes passando). Escopos C e D pendentes.

**Limite do escopo B:** o estado é calculado a cada passo a partir do timer de sono, não guardado por ilha. Ilhas são recalculadas por passo (union-find), então não têm identidade estável; um estado persistente por ilha precisa de uma chave estável (ex.: menor id de corpo da ilha), que fica para o escopo C.
Base: implementação atual descrita em `50_ESTUDO_OTIMIZACAO_FISICA.md`, seção 8.6.

## 1. O que a implementação atual faz (e por que o design não serve)

Três mecanismos diferentes tratam "corpo lento", e nenhum se fala com os outros:

| Mecanismo | Onde | Estado | Problema |
|---|---|---|---|
| Sono por limiar | `UpdateIslandsAndSleepDense`, `sleepTimer` (types:198) | por corpo | só conta passos em que o corpo está na lista ativa |
| Passo adaptativo global | `enableAdaptiveStep`, `slowHold_` (world:207, 1498) | global | exige que **todo** o mundo esteja lento |
| Faixa lenta (G3) | `enableSlowBand`, `slowCount_`, `slowBandMark_` (world ~1092-1130) | por corpo | ver abaixo |

Problemas concretos da faixa lenta:

1. **dt misturado no solver.** O solver usa um `dt` global (warm start, Baumgarte, restituição, `contactHertz`). Escalar `dt` por corpo (`slowScale`, linhas de integração de velocidade e posição) deixa o corpo lento com um passo que o solver não conhece.
2. **Corpo pulado some do pipeline inteiro nos passos ímpares.** Ele sai de `activeIndices_`, então não entra na broad-phase, nem na narrow-phase, nem no sono. Um corpo awake que encosta nele só o resolve no passo ímpar dele, se o par aparecer.
3. **Interpolação de render com salto.** Nos passos em que o corpo fica parado, `prevPoses_ == pose atual`, então o render para e depois anda de uma vez. Isso é judder visual, e o teste de interpolação não cobre esse caso.
4. **O alvo não é atendido.** Caixas empilhadas nunca entram na faixa, porque tocam outro dinâmico. A pilha é o caso que motivou G3 (doc 50, G3). O teste de pilha passa sem atuar. Na cena de 1000 caixas, 771 → 758 acordadas.
5. **Quatro contadores para "lento".** `sleepTimer`, `slowHold_`, `slowCount_`, `slowBandMark_` se sobrepõem. Sono adia 2× quando a faixa está ligada, porque o `sleepTimer` só avança em passos ativos.

Conclusão: a faixa lenta, do jeito que está, faz duas coisas erradas ao mesmo tempo (altera a física e não atinge a pilha). Não deve ser ligada nem por padrão nem em cena real.

## 2. Requisitos (não negociáveis)

- **R1.** A física do solver usa um único `dt` por passo. Nada de dt por corpo.
- **R2.** Um corpo isolado que rasteja (0,06 m/s) continua integrando e se movendo sem atraso visível.
- **R3.** Um corpo que é atingido por outro acorda no passo do contato, com resolução normal.
- **R4.** O render interpola suavemente entre dois estados reais; sem passos parados seguidos de salto.
- **R5.** Pilhas em repouso (o alvo original) devem ter custo menor, não só o corpo solto.
- **R6.** Determinismo mantido (hash igual entre execuções com a mesma configuração).

## 3. Alternativas

**A. Manter dt por corpo (atual).** Rejeitada: viola R1 e R4.

**B. Pular o corpo fora da lista ativa (atual, sem dt por corpo).** Rejeitada: viola R3 em contato novo e não atinge R5.

**C. Sono antecipado por ilha** (dorme ilha inteira se lenta por N passos). Rejeitada como solução única: viola R2 (o corpo rastejando dormiria) e o próprio doc 50 já a descarta para o caso isolado.

**D. Sono de ilha em dois níveis: "repouso" e "dormindo".** Recomendada.

## 4. Proposta (opção D)

Uma única máquina de estados por **ilha** (não por corpo), reaproveitando `UpdateIslandsAndSleepDense` que já calcula ilhas.

```mermaid
flowchart LR
  A[Ativa: integra + broad + narrow + solver] -->|ilha lenta ha N passos\nsem contato com ilha ativa| B[Repouso]
  B -->|AABB moveu mais que eps\nou impulso de contato| A
  B -->|ilha parada ha M passos| C[Dormindo: sem nada]
  C -->|contato ou forca externa| A
```

- **Ativa (solto ou em contato):** igual ao caminho atual. Dt global. Sem mudança de física.
- **Repouso (novo):** integração e solver continuam para a ilha, com dt global, porque é só isso que garante R1/R2. Ganho vem de **pular a broad-phase e a narrow-phase** da ilha: reaproveitar os contatos e manifolds do passo anterior e só checar se algum AABB saiu de uma margem `eps`. Isso ataca a fatia de ~26% (BVH) e parte da narrow-phase, que é onde a pilha gasta.
- **Dormindo:** o que já existe (`isSleeping`), sem custo por passo.

Por que não "pular o solver" em repouso: o solver é ~51% do tempo (doc 50, G1). Se a ilha está em repouso e estável, o próprio solver pode usar menos iterações, mas isso altera a física e precisa de métrica própria (fase 2). Fica fora deste passo.

### 4.1 Interface proposta

- `PhysicsWorld::enableRestState` (padrão `false` até medir). Substitui `enableSlowBand`.
- Remover `slowCount_`, `slowBandMark_`, `slowBandDiv`, `slowScale`. Um contador por ilha, `IslandState` (`Active`, `Resting`, `Sleeping`), guardado em `PhysicsIsland` (types:418).
- `slowSpeed`, `slowAngular`, `slowHoldSteps` continuam, mas valem para a ilha inteira (máximo entre os corpos).
- `restEps` (margem de AABB, padrão 1 cm) e `restMaxPasses` (padrão 60 passos em repouso antes de dormir).

### 4.2 Pontos de atenção

- **Contatos reaproveitados** precisam ser invalidados quando qualquer corpo da ilha sair da margem. Caso contrário, penetração silenciosa. Teste: caixa que sai da margem em 1 passo deve voltar para Ativa no mesmo passo.
- **Ilha com corpo cinemático** nunca entra em repouso (já é o caso hoje via `kinematicCount_`).
- **Corpo em repouso atingido por corpo rápido:** o corpo rápido está em ilha Ativa; o contato o une à ilha de repouso, que volta para Ativa no mesmo passo (R3).
- **Warm start:** manter o cache de contatos da ilha em repouso, senão o primeiro passo de volta faz o solver partir do zero (jitter).

## 5. Impacto esperado (a medir, não prometido)

- Cena de caixas caindo (1000 e 3000): a maior parte do tempo acaba em pilha. Espera-se ganho na broad-phase e na narrow-phase depois que a pilha assenta. Ganho no solver: nenhum neste passo.
- Corpo solto a 0,06 m/s: sem mudança de comportamento; sem perda de render.
- Risco: penetração em contato reaproveitado. Mitigação: teste de margem e de contato novo.

## 6. Plano de implementação (escopos pequenos, um por vez)

1. **Escopo A — remover o caminho atual.** Tirar `enableSlowBand` e seus contadores; manter os testes de corpo livre e de pilha como linha de base. Critério: 63 testes originais passando, hash da cena de 1000 caixas igual ao da seção 8.4 (`0c1b562672bf6897`).
2. **Escopo B — estado por ilha.** `IslandState` e transições sem mudar a física. Critério: hash igual ao de A com `enableRestState = false`.
3. **Escopo C — repouso com reaproveitamento de contato.** Critérios: corpo solto a 0,06 m/s se move 0,18 m em 3 s (±2 cm); caixa que sai da margem volta a Ativa no mesmo passo; pilha de 10 com `enableRestState` diferença < 1 cm da linha de base.
4. **Escopo D — medição.** Tabela de tempo por fase (`stats.*Ms`) com `enableRestState` ligado e desligado, 1000/3000 caixas, duas execuções pareadas.

Cada escopo: no máximo 3 a 5 arquivos (`newtoon_world.hpp`, `newtoon_types.hpp`, `tests/test_newtoon_sleep_interp.cpp`, `tests/physics_boxes_bench.cpp`, doc 50).

## 7. O que revisitar

- Se a medição do escopo D mostrar que a broad-phase não é o gargalo na pilha, o ganho real está no solver (opção fase 2 do doc 50) e este design vira só a base de estado.
- Quando grupos de rigidbody entrarem (item 3 do pedido original), a unidade de repouso deve ser a ilha, não o pai do transform. Hoje o contrato de grupo não está definido.
- Com 8+ núcleos, o custo de reaproveitar contato pode mudar; não medido.

## 8. Decisões a aprovar

1. Substituir a faixa lenta por estado de repouso por ilha (opção D). Sim/não.
2. Começar pelo escopo A (remoção) antes de qualquer código novo. Sim/não.

## 9. Escopo C: medição que muda o plano (2026-12-03)

Antes de implementar o reaproveitamento de contato, medi a divisão de tempo por fase com `tool_physics_boxes_bench` (Release, 600 passos, mesma cena da seção 8.4):

| Corpos | Simulate médio | integra | broad | narrow | solver | ccd | fim |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 1000 | 4,20 ms | 0,15 | 0,35 | 0,55 | **2,56** | 0,11 | 0,19 |
| 3000 | 6,57 ms | 0,27 | 0,66 | 0,86 | **3,74** | 0,13 | 0,51 |

O solver é ~60% do passo. Broad-phase e narrow-phase juntas são ~20%. Reaproveitar contato e pular broad/narrow para corpos em repouso tem teto de ~20% na cena de pilha, e na prática menos, porque o custo de reaproveitamento (cópia de resultados e busca por chave) também conta.

**Consequência:** o escopo C como está em 3 não compensa como primeiro passo. Não foi implementado.

**Plano revisado:**
1. Medir o solver por fase interna (`PreSolveDense`, `SolveSingleContact` por cor, `FlushSimdImpulsesAndBodies`) antes de qualquer mudança.
2. Candidatos de solver (fase 2 do doc 50, G1): menos iterações em ilhas estáveis, com métrica de altura média (1% de tolerância, como no doc 50). É aqui que está o ganho.
3. Reaproveitamento de contato (narrow) fica como segundo passo, só se a medição do solver mostrar que o restante pesa.
4. O estado por ilha continua necessário para o passo 2, porque o critério "ilha estável" precisa de identidade de ilha entre passos.

### 9.1 Sub-fases do solver (medição, 2026-12-03)

`Stats` ganhou cinco campos de sub-fase do solver (só medição; física inalterada). Bench 1000 caixas, 600 passos, Release, duas execuções:

| Sub-fase | ms/passo (run 1) | ms/passo (run 2) | Fração do solver |
|---|---:|---:|---:|
| build (BuildSolverStorage) | 0,19 | 0,19 | ~7% |
| pre (PreSolveDense) | 0,16 | 0,16 | ~6% |
| warm (ApplyWarmStartDense) | 0,04 | 0,04 | ~1% |
| **iter (SolveIslandsHybrid)** | **2,06** | **1,98** | **~79%** |
| pos-pass (warm cache) | 0,10 | 0,10 | ~4% |

Ou seja: as iterações do solver são ~80% do solver e ~48% do passo. Em 3000 caixas o padrão se mantém (iter 3,04 de 4,08 ms). Hash da cena de 1000 caixas igual a `0c1b562672bf6897`; 65 testes passando.

**Conclusão:** o alvo é o número de iterações do solver (`solverIterations = 10`) e o custo por iteração. Reduzir iterações em ilhas estáveis (plano revisado, passo 2) é o caminho com teto real de ~40% do passo nessa cena. Medir antes de mudar: a métrica de altura média do doc 50 continua sendo o critério.

### 9.2 Reduzir iterações: medição (não implementado)

Bench 1000 caixas, 600 passos, Release, uma execução por configuração (`tool_physics_boxes_bench 1000 600 <iter>`):

| Iterações | Simulate médio | iter (SolveIslandsHybrid) | Acordados no fim | Hash final |
|---:|---:|---:|---:|---|
| 10 (padrão) | 3,96 ms | 1,80 ms | 771 | 0c1b562672bf6897 |
| 5 | 3,61 ms (-9%) | 1,54 ms | 821 | 6a49b521b40d1ec6 |
| 3 | 3,39 ms (-14%) | 1,33 ms | 753 | 2bf7c9b589de4890 |

**Conclusão:**
- Cortar iterações corta o tempo, mas pouco: de 10 para 3 cai só ~14% do passo, bem abaixo dos ~40% que a medição de 9.1 sugeria. Quase todo o custo de `iter` é fixo por chamada (montagem de batches SIMD e escrita de volta), não proporcional ao número de iterações.
- O estado final muda (hash diferente) e o número de corpos acordados não é monotônico (771, 821, 753). Não há métrica de qualidade medida ainda, então não dá para aceitar a mudança.
- Por isso **não foi implementada** a redução de iterações em produção. O próximo alvo é o custo fixo dentro de `SolveIslandsHybrid` (montagem de batches e `FlushSimdImpulsesAndBodies`), com medição separada por sub-fase.

### 9.3 Overhead dentro de SolveIslandsHybrid (medição, 2026-12-03)

`Stats` ganhou campos `hybrid*Ms` (só medição). Bench 1000 caixas, 600 passos, Release, uma execução:

| Parte de SolveIslandsHybrid | ms/passo | Fração de `iter` (1,86 ms) |
|---|---:|---:|
| ilhas pequenas (1 barreira paralela) | 0,14 | ~7% |
| coloração + batches SIMD (`BuildDenseSubset`, `BuildSimdBatches`) | **0,64** | ~35% |
| iterações AoSoA (`SolveContactsColoredAoSoA` × 10) | **0,99** | ~53% |
| flush (escrita de volta) | 0,02 | ~1% |

Em 3000 caixas: batches 1,01 ms, iterações 1,25 ms, de um `iter` de 2,70 ms.

**Correção da seção 9.2:** eu tinha concluído que o custo de `iter` era fixo por chamada. A medição mostra que não é: as iterações AoSoA são a maior parte (~53%), e a coloração + batches (~35%) é o overhead fixo. Mesmo assim, a redução de 10 para 3 iterações só deu ~14% do passo, porque o overhead fixo não cai.

**Alvos com teto real na cena de pilha (1000 caixas, ~4 ms/passo):**
- Coloração + batches: ~16% do passo. Reconstruir batches só quando o conjunto de contatos muda (cache entre passos) é o candidato direto.
- Iterações AoSoA: ~25% do passo. Só com redução de iterações, que já mostrou efeito pequeno e mudança de estado (seção 9.2).

### 9.4 Cachear batches: medição e decisão (não implementado)

Separei a coloração (`BuildDenseSubset`) do empacotamento SIMD (`BuildSimdBatches`) dentro de "batches+cor" (1000 caixas, 600 passos, Release):

| Parte | ms/passo |
|---|---:|
| batches+cor (total) | 0,71 |
| coloração (`BuildDenseSubset`) | **0,07** |
| empacotamento SIMD (`BuildSimdBatches`, restante) | ~0,64 |

Em 3000 caixas: coloração 0,16 ms de 0,84 ms.

**Decisão:** não cachear. O que daria para reaproveitar entre passos é só o agrupamento (coloração), que custa ~0,07 ms, ~2% do passo. O empacotamento copia geometria de contato (normais, bases de tangente e termos de Jacobiano) que é recalculada a cada passo, então não pode ser reaproveitado sem mudar a física. Validar a reutilização do agrupamento também custaria O(contatos) por passo, o que come o ganho.

**Alvo real:** o empacotamento SIMD (~15% do passo em 1000 caixas). Reduzir isso exige guardar o contato já no layout do batch, e não copiar depois. É uma mudança de layout de dados, equivalente à fase 3 deste doc, e fica como próximo passo se for prioridade.

**Ruído:** nesta execução a parte AoSoA veio em 2,45 ms, contra ~1,0 ms nas execuções anteriores, sem mudança de código. A máquina estava carregada. Os valores de fase devem ser comparados em execuções pareadas.

## 10. Resumo de status (2026-12-03)

| Escopo | Estado |
|---|---|
| A — remover faixa lenta | Concluído. Motor igual ao HEAD; hash `0c1b562672bf6897`. |
| B — observador de repouso | Concluído (`Stats::restingBodies`). Sem mudança de física. |
| C — repouso com reuso de contato | Não feito. Medição (9.1) mostrou teto baixo; plano revisado. |
| D — medição com repouso ligado | Não feito (depende de C). |
| Sub-fases e overhead do solver | Medido (9.1, 9.3). Só observação. |
| Redução de iterações | Medido (9.2). Não aplicado: ganho ~9–14%, estado final muda. |
| Cache de batches | Medido e descartado (9.4). |
| Layout SIMD (empacotamento) | Não feito. Alvo real (~15% do passo). Exige sessão própria. |

Arquivos alterados no worktree e não commitados: `engine/physics/include/tool/physics/newtoon_world.hpp` (só cronômetros em `Stats`), `tests/CMakeLists.txt`, `tests/test_newtoon_sleep_interp.cpp`, `tests/physics_boxes_bench.cpp`, `docs/planos/50_ESTUDO_OTIMIZACAO_FISICA.md` e `docs/planos/51_DESIGN_FAIXA_LENTA_FISICA.md`.

