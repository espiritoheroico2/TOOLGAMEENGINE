# 50 — Estudo de otimização da física (Newtoon)

Data: 2026-12-03. Escopo: estudo e plano, com uma primeira passada na seção 8 (testes e medição; a faixa lenta foi removida, ver 8.6). Nenhuma cena foi tocada e nada foi commitado. As medições das seções 2 e 8 vêm de execuções novas; a seção 2 cita `12_OTIMIZACAO_FISICA_ECS.md` (2 núcleos, 2026-11-24).

Caminhos abaixo são relativos à raiz do repositório. Linhas referem-se aos arquivos atuais.

## 1. Estado atual

### 1.1 Onde está a física

- Biblioteca header-only em `engine/physics/include/tool/physics/` (caminho atual: `third_party/Newtoon/include/tool/physics/`; verificado no código em 2026-12-06).
- `newtoon_world.hpp` (2681 linhas): `class PhysicsWorld` (linha 23). É o núcleo 3D.
- `newtoon_types.hpp` (430 linhas): `Transform` (176), `Rigidbody` (183, 120 B), `Collider` (246), `PhysicsBodyColdData` (264), `PhysicsBodyStorage` SoA (288), `SimulationLodConfig` (407), `PhysicsIsland` (418).
- `newtoon_bvh.hpp` (555 linhas): BVH de 4 filhos (BVH4), com build por Morton, refit parcial e refit completo.
- `newtoon_convex.hpp`, `newtoon_hull.hpp`: formas convexas e LOD de casco.
- `newtoon_jobs.hpp`: paralelismo (`JobSystem::ParallelFor`, delegado ao pool de `tool::parallelFor`).
- `newtoon_2d.hpp` (784 linhas): versão 2D, separada.
- Integração no editor: `apps/editor/editor_play.hpp` (configuração em 108-126; `Simulate` em 261; interpolação de render em 271-275) e `apps/editor/play_runtime.hpp` (culling por distância em 127-157).

### 1.2 Pipeline por passo fixo (`PhysicsWorld::Step`, linha 822)

1. Acumulador de tempo em `Simulate` (177-234): `acc_` soma `dt` limitado a 0,25 s e executa passos de `fixedDt` (padrão 1/60 s), com no máximo `maxStepsPerFrame = 5` (linha 27).
2. Seleção de corpos ativos (840-1043): caminho rápido por registro (`PhysicsActivityRegistry`, 840-1011), com custo O(A + K + D + L). Corpos dormindo e estáticos não são tocados. Caminho de debug/verificação (940-1011) varre tudo com stride de 32 quando `enableExternalVerifyProbe` está ligado, o que é padrão só em Debug (world:43-48).
3. Snapshot de pose anterior para interpolação (1014-1025), só para as entradas de `prepList_`.
4. Integração de velocidades (1045-1114): gravidade, forças, torque, amortecimento. Sanitização de NaN/Inf. LOD de simulação opcional (1047-1112).
5. Formas e BVH incrementais (1117-1119) via `PrepareBodies` (575-757).
6. Broad-phase paralela (1121-1224): consulta à BVH de estáticos, dinâmicos e cinemáticos por corpo ativo, com teto `maxBroadphasePairs`.
7. Narrow-phase paralela (1226-1331). Dentro de cada bloco de 128 pares há `std::vector<Pt> localPts` (1230), uma alocação de heap por bloco por passo.
8. Solver paralelo (1333-1376): `BuildSolverStorage` (1799) copia para SoA apenas os corpos que aparecem em contatos (laço sobre `contacts_`, 1815). Depois `PreSolveDense` (1872), resolução por cores e AoSoA SSE2 (2156-2315) e `SolveIslandsHybrid` (2348).
9. CCD (1378-1395), integração de posição e rotação (1397-1417, pula corpos estáticos e dormindo).
10. Sono e ilhas (1419-1442): `UpdateIslandsAndSleepDense` (2486). Union-find sobre corpos ativos, não sobre N.
11. Passo adaptativo global (1444-1458), desligado por padrão (`enableAdaptiveStep = false`, world:37).
12. Eventos Enter/Stay/Exit por merge de duas listas ordenadas (1460-1485).

### 1.3 O que já existe (e portanto não é proposta nova)

| Ideia do pedido | Situação no código | Evidência |
|---|---|---|
| Interpolação para suavizar render | Já existe. Render usa `GetInterpolatedTransforms` com `Alpha()` (world:108-135). Editor usa (`editor_play.hpp:271-275`). | `enableInterpolation = true` (world:35) |
| Objetos parados não integram | Já existe. Dormentes saem de `activeIndices_` (1424, 1404). Sono por limiar e timer de 0,5 s (1428-1432, 2512-2516). | `sleepThreshold = 0,05` (types:197) |
| Ilhas e dados contíguos (SoA, lotes) | Em grande parte existe. `PhysicsBodyStorage` SoA (types:288), fatias de ilha em buffers lineares (types:418), AoSoA SIMD de 4 contatos (types:325 em diante, world:2156). | world:2486, 2348 |
| Broad-phase sem O(N²) | Já é BVH4 com refit incremental. Reconstrução dinâmica a cada 60 passos (world:716-752). | `newtoon_bvh.hpp` |
| Passo mais lento para o mundo parado | Existe, mas global e desligado: `enableAdaptiveStep`. Exige que **todos** os corpos estejam lentos por 30 passos (world:207, 763-785). | editor não liga (grep em `apps/` sem ocorrência) |
| LOD de simulação por distância | Existe (`SimulationLodConfig`, types:407) mas **desligado**: `enabled = false` e o editor não o configura (grep em `apps/` sem `simLod`). | types:408 |
| Culling de corpos longe da câmera | Existe no editor: marca o corpo como dormindo, chama `setSimulating(false)` e guarda velocidade para restaurar depois (`play_runtime.hpp:127-165`). Custa uma varredura O(N) por quadro. | `editor_play.hpp:247-250` |
| Testes de regressão | Existem: queda livre, caixa em repouso e sono, esfera com restituição, empilhamento, atrito, eventos, raycast, CCD, determinismo com muitos corpos, 500 corpos dormindo sem reconstrução de BVH. | `tests/test_physics.cpp:18-188`; `tests/test_newtoon_advanced.cpp:19-519` |

Conclusão: a arquitetura já é orientada a dados e a ativos. As lacunas são menores e mais específicas (seção 2).

## 2. Gargalos com evidência

### 2.1 Medições existentes (linha de base)

Fonte: `docs/planos/12_OTIMIZACAO_FISICA_ECS.md`, seção "Perfil da física com carga real" (linhas 81-96). Cena: pilha de esferas caindo sobre o chão, 300 quadros, `Simulate` por quadro, 2 núcleos.

| Corpos | Média/quadro | Pior quadro | Dormindo |
|---:|---:|---:|---:|
| 1000 | ~1,4–1,6 ms | ~4,4–5,0 ms | 175 |
| 3000 | ~3,9–4,1 ms | ~7,6–24 ms | 17 |

Perfil (callgrind, 3000 corpos, 60 quadros):

- `SolveSingleContact` (solver por cores, 10 iterações): ~51%.
- `BVH::Query` na broad-phase: ~26%.
- `PreSolve`, `Step`, `Prepare`: ~10%. `MakeShape` e alocação: ~2%.

### 2.2 Gargalos priorizados

**G1. Solver de contatos domina (~51%).** É o alvo principal. Já é SIMD e por cores. Opções são menos iterações quando a ilha está estável, ou pular ilhas sem movimento (ver fase 2). Qualquer mudança em iterações altera o resultado, então precisa de métrica de qualidade.

**G2. Broad-phase por consulta de corpo ativo (~26%).** Já é BVH, então não é O(N²). A travessia árvore contra árvore foi testada e rejeitada (doc 12, 114-128): menos instruções, mas tempo de parede pior em 2 núcleos e ordem de pares diferente. Próximo passo registrado no doc 12: medir isolado com mais núcleos antes de aceitar.

**G3. Corpos lentos continuam no caminho quente.** Corpos com velocidade logo acima de `sleepThreshold` (0,05 m/s) nunca dormem, e são integrados, consultados e resolvidos todo passo. Não há faixa intermediária por corpo ou por ilha. O único mecanismo de "lento" é `enableAdaptiveStep`, que é global e desligado. Este é o gargalo que mais se encaixa no pedido do dono.

**G4. Nível de simulação por distância existe, mas não é usado.** `SimulationLodConfig` (types:407) e a lógica em 1047-1112 estão prontos mas desligados. O editor só faz culling por distância (`play_runtime.hpp:127`), o que desliga colisão em vez de reduzir frequência.

**G5. Cópia AoS para SoA por passo.** `BuildSolverStorage` (1799) e o `FlushSimdImpulsesAndBodies` (2315) copiam dados dos corpos de contato a cada passo, ida e volta. O custo não aparece no perfil do doc 12 (o agrupado "PreSolve/Step/Prepare" é ~10%), então é hipótese que precisa de medição.

**G6. Alocação por bloco no narrow-phase.** `std::vector<Pt> localPts` (1230) é criado por bloco de 128 pares a cada passo. O doc 12 mede ~2% para `MakeShape` e alocação somados, sem separar este caso. Corrigir é barato (buffer reutilizável por thread), mas o ganho provável é pequeno.

**G7. Trabalho O(N) por quadro fora do solver.**
- `GetInterpolatedTransforms` (world:113-135) copia todos os N corpos em paralelo a cada quadro de render, mesmo quando quase nenhum se moveu.
- `updateSimulationRadiusParallel` (`play_runtime.hpp:127`) varre todos os corpos a cada quadro na editor.
- Em Debug, a sonda de verificação (1 em 32) varre tudo. Medições em Debug não representam o Release.

**G8. Risco de interpolação obsoleta (a verificar, não confirmado).** O snapshot `prevPoses_` (1014-1020) só atualiza as entradas de `prepList_`. Um corpo movido por código externo sem `NotifyBodyDirty` pode ser interpolado a partir de uma pose antiga durante um quadro. Existe teste (`newtoon_external_moves_are_picked_up_by_incremental_prepare`, test_newtoon_advanced.cpp:266), mas vale confirmar que cobre a interpolação e não só a broad-phase.

## 3. Plano por fases

Princípio: medir antes, mudar uma coisa por vez, e aceitar só com métrica de comportamento. O projeto já rejeitou mudanças por falta de ganho ou por alterar a simulação (doc 12). Este plano segue a mesma regra.

### Fase 0 — Medição (obrigatória antes de qualquer mudança)

- Usar `tests/newtoon_scale_test.cpp` (já aceita `--report`) e `tests/hybrid_physics_bench.cpp`, em build **Release**.
- Cenários: (a) pilha de esferas caindo, (b) montão de caixas que já dormiu, (c) corpos rastejando a ~0,06 m/s (acima do limiar, abaixo de `slowSpeed` 0,25), (d) cena da editor com culling ativo.
- Tamanhos: 1k, 3k, 10k corpos. 2 e N núcleos se possível.
- Métricas: média, p50, p95, p99 e pior quadro de `Simulate` em ms; `stats.integrateMs`, `prepareMs`, `broadphaseMs`, `narrowphaseMs`, `solverMs`, `ccdMs`, `finishMs`; corpos acordados, pares, contatos, bytes (`AllocatedBytes()`); hash de estado final para determinismo.
- Saída: uma tabela antes e outra depois de cada fase, no formato do doc 12.

Critério de saída: linha de base reproduzível (variação menor que 10% entre execuções) para os quatro cenários.

### Fase 1 — Sono e faixa de lentidão por ilha (G3)

Ideia: manter a integração completa para corpos em movimento e reduzir a frequência só para ilhas inteiras lentas e isoladas.

- Ilhas já são calculadas por passo (2486). Acrescentar, por ilha, um contador de passos com velocidade abaixo de um limiar. Acima de N passos, a ilha passa a "lenta".
- Ilha lenta e isolada (sem contato com corpo acordado) pode:
  - integrar a cada K passos com `dt` multiplicado por K (ou simplesmente dormir se o limiar for mais alto);
  - ou ficar com sono antecipado, se a ilha estiver abaixo de um limiar mais alto que o atual.
- Segurança: só ilhas sem contato com corpo acordado. Ilha que recebe impacto precisa acordar no mesmo passo (`WakeUp`, types:221).

Quando é seguro: corpos em repouso sobre o chão, montes, objetos de cena parados. Não é seguro para corpos em contato com corpos rápidos, nem para CCD (`useCCD`), nem para corpos que sofrem força externa contínua.

Riscos:
- Jitter: mudar `dt` entre passos desalinha o solver e o warm start (`warmStartFactor`, world:33). Usar multiplicador constante por ilha durante a permanência no estado.
- Tunelamento: `dt` maior aumenta o deslocamento por passo. Corpos com `useCCD` devem ficar fora desta fase. Testar com `newtoon_ccd_prevents_tunneling` (test_physics.cpp:124).
- Corpo "preso no ar": sono antecipado com contato parcial. Testar com caixa em aresta.

Critério de aceitação: queda livre idêntica (`newtoon_free_fall_matches_gravity`); caixa em repouso dorme no mesmo instante ou antes; diferença de posição final menor que 1 cm em pilha de 10 caixas em relação à linha de base; nenhum tunelamento em CCD.

### Fase 2 — Solver em ilhas inativas (G1)

- Pular o solver para ilhas dormentes ou em faixa lenta (com o mesmo critério da fase 1). Hoje `SolveIslandsHybrid` (2348) já separa ilhas pequenas (uma barreira paralela) e grandes (coloração).
- Medir antes: reduzir iterações para ilhas pequenas, com métrica de qualidade (altura média e velocidade média, como no doc 12).

Riscos: o solver depende da ordem dos contatos. Qualquer mudança altera a simulação, então o teste de determinismo precisa ser refeito com o novo baseline.

Critério de aceitação: ganho de tempo no solver de pelo menos 20% no cenário (b) sem alterar altura média em mais de 1%.

### Fase 3 — Dados persistentes em SoA (G5)

- Hoje o solver recebe cópia dos corpos de contato a cada passo (1799-1837) e devolve as velocidades (2315). Manter `PhysicsBodyStorage` como fonte de verdade dos corpos ativos evitaria a cópia.
- Isso muda a API: `rb` (vetor de `Rigidbody`) deixa de ser a fonte de velocidade durante a simulação. Exige coordenação com a camada de ECS do editor (`editor_play.hpp`, `play_runtime.hpp`).

Pré-requisito: medir `BuildSolverStorage` e `Flush` separados. Se somados forem abaixo de 5% do tempo do passo, esta fase não compensa.

Riscos: quebra de contrato com o editor, desincronização entre `rb` e o armazenamento SoA, e regressão no acesso externo (`SolverStorage()` é público, world:368).

Critério de aceitação: nenhuma diferença de estado final bit a bit em 1 núcleo (determinismo mantido) e ganho de tempo medido.

### Fase 4 — Broad-phase (G2)

- Medir `BVH::Query` isolado em 1, 2 e N núcleos antes de qualquer mudança.
- Candidatos já listados no doc 12: consultar só pares `i < j`, evitar consultas de corpos que já dormem (já parcialmente feito, world:1144 e 1161-1189).
- A travessia árvore contra árvore só volta com medição isolada e aceitação explícita de mudança na ordem dos pares.

Critério de aceitação: mesmo conjunto de pares (teste de equivalência, como `newtoon_bvh4_partial_refit_equals_full_refit`, test_newtoon_advanced.cpp:208) e tempo de broad-phase menor no cenário (a) com 3k corpos.

### Fase 5 — Limpeza de custo fixo por quadro (G4, G6, G7)

- G6: buffer `localPts` reutilizável por thread (world:1230). Ganho pequeno, risco baixo.
- G7 (interpolação): copiar só entradas com `prevPoses_` alterado, ou usar o `prepList_` do passo. Evita o `parallelFor` de N corpos quando a cena está parada.
- G7 (culling no editor): trocar a varredura O(N) por consulta à BVH ou por lista de corpos que cruzam o raio. Só depois de medir o custo real na cena de demonstração.
- G4 (`SimulationLodConfig`): ligar de forma controlada no editor (opção de Settings > Physics) só depois da fase 1, e medir. Cuidado: o LOD atual escala `dt` das forças e da gravidade, e a divisão de proxy pula passos (1047-1112). Isso é aproximação física e precisa de teste de queda e de empilhamento antes de ser padrão.

Critério de aceitação: cada item medido isoladamente, com mudança de tempo reportada.

### Fase 6 (opcional) — Verificação do risco G8

- Teste novo: corpo movido por `Transform` sem `NotifyBodyDirty`, com `alpha` em 0,5, verificando que a pose renderizada não fica presa na antiga por mais de um quadro.
- Se falhar, o correto é marcar o corpo como sujo no snapshot (1014-1020).

## 4. Riscos gerais

- Medição em Debug. Debug ativa a sonda de verificação (world:43-48) e varre todos os corpos. Medir sempre em Release.
- Mudança de comportamento disfarçada de otimização. Dormir mais cedo muda o estado final. Cada fase precisa de critério de qualidade, não só de tempo.
- Concorrência. Broad-phase e narrow-phase usam buffers compartilhados com `mutex` pontual (world:1134, 1155). Qualquer mudança de chunk precisa manter a saída determinística.
- Número de núcleos. A máquina de desenvolvimento tem 2 núcleos (doc 12). Ganho em 8+ núcleos não foi medido e pode ser diferente.
- Memória. `AllocatedBytes()` (world:68-106) deve permanecer estável; SoA persistente aumenta o uso.

## 5. Critérios de aceitação globais

- Testes existentes de `tool_physics_tests` passam sem alteração de expectativa (exceto quando a fase muda o comportamento e o novo valor é documentado).
- `newtoon_many_bodies_is_deterministic_and_fast` (test_physics.cpp:134) e `newtoon_ws05_islands_simlod_and_mt_determinism` (test_newtoon_advanced.cpp:519) passam.
- Medição com a tabela da fase 0, em Release, com a mesma máquina e mesma cena.

## 6. Testes de regressão sugeridos

Já existem em `tests/test_physics.cpp` e servem de base:

| Comportamento | Teste atual | Lacuna |
|---|---|---|
| Queda livre | `newtoon_free_fall_matches_gravity` (linha 18) | nenhuma |
| Esfera contra plano (quique) | `newtoon_sphere_bounces_with_restitution` (46) | falta checar altura após N quiques |
| Caixa em repouso e sono | `newtoon_box_rests_on_ground_and_sleeps` (37) | falta checar que o sono ocorre antes e não depois da fase 1 |
| Empilhamento | `newtoon_box_stack_is_stable` (55) | falta medir deslocamento máximo |
| Determinismo | `newtoon_many_bodies_is_deterministic_and_fast` (134) | falta hash entre 1 e N threads |
| Tunelamento | `newtoon_ccd_prevents_tunneling` (124) | falta cenário de corpo lento com CCD ligado |

Testes novos sugeridos:

1. Corpo lento isolado (velocidade 0,06 m/s, acima do limiar) sobre o chão: deve continuar integrado e não dormir antes de N segundos. Garante que a fase 1 não congela corpo que se move.
2. Ilha lenta ao lado de corpo rápido sem contato: a ilha lenta não pode acordar nem atrasar o corpo rápido. Garante isolamento.
3. Ilha lenta tocada por corpo que cai: deve acordar no mesmo passo do impacto.
4. Determinismo com 1 e N threads: hash de estado final igual após 300 quadros.
5. Interpolação de corpo movido externamente (G8).
6. Equivalência de broad-phase: mesmo conjunto de pares antes e depois de qualquer mudança na consulta.

## 7. Resumo para decisão

- O motor já cobre a maior parte do pedido: interpolação de render, sono por ilha, SoA e AoSoA, BVH incremental e paralelismo.
- O gargalo mais concreto é o solver (~51%), seguido da broad-phase (~26%). Ambos já são otimizados; ganhos futuros são incrementais e exigem medição.
- A lacuna de maior valor para o pedido do dono é G3: faixa de lentidão por ilha, que hoje não existe. Ela tem risco de jitter e tunelamento, e precisa de teste específico.
- Recomendação: começar pela fase 0 (medição com os quatro cenários e a tabela) e só então a fase 1.

## 8. Primeira passada medida (2026-12-03)

Atualização: esta passada adicionou testes e um benchmark. **Nenhum código de simulação (`engine/physics/include`) foi alterado**, então o "depois" é igual ao "antes" para a física.

### 8.1 Opções que o estudo já propunha (seções 2.2 e 3)

- G1: solver de contatos (~51%): menos iterações em ilhas estáveis, ou pular ilhas sem movimento (fase 2).
- G2: broad-phase (~26%): medir `BVH::Query` isolado, consultar só pares `i < j` (fase 4).
- G3: faixa de lentidão por ilha, com integração a cada K passos ou sono antecipado (fase 1). Maior ganho previsto para o pedido.
- G4: `SimulationLodConfig` ligado de forma controlada (fase 5).
- G5: dados persistentes em SoA, sem cópia por passo (fase 3).
- G6: buffer `localPts` reutilizável por thread (fase 5).
- G7: interpolação copiar só o que mudou; culling do editor sem varredura O(N) (fase 5).
- G8: verificar interpolação de corpo movido externamente sem `NotifyBodyDirty` (fase 6).

### 8.2 O que já existe no motor (verificado nesta passada)

- Sono: corpo dinâmico abaixo de `sleepThreshold` (0,05 m/s) por 0,5 s dorme; ilhas com Union-Find (`UpdateIslandsAndSleepDense`, `newtoon_world.hpp`).
- Corpo dormindo sai da integração e do solver (`activeIndices_`, passo 7 de integração pula `isSleeping`).
- Acordar por contato: corpo dormindo que toca corpo ativo recebe `WakeUp` (`newtoon_world.hpp`, ~1313).
- Interpolação de render: `GetInterpolatedTransforms` com `Alpha()` entre `prevPoses_` (estado antes do último passo) e o atual. Alpha é limitado a [0, 1].

Conclusão: o item "sono e interpolação" do pedido já estava implementado. Esta passada o fixou com testes. A lacuna real é G3 (faixa intermediária para corpos lentos, acima de 0,05 m/s e abaixo de 0,25 m/s), que **não foi implementada**.

### 8.3 Testes novos (`tests/test_newtoon_sleep_interp.cpp`, no alvo `tool_physics_tests`)

| Teste | O que garante |
|---|---|
| `newtoon_sleeping_body_does_not_move` | Caixa dormindo fica na mesma posição e rotação por 2 s |
| `newtoon_sleeping_body_wakes_on_contact` | Esfera que cai sobre caixa dormindo a acorda e a desloca (>1 mm) |
| `newtoon_interpolation_stays_between_two_simulated_states` | Com alpha 0,5, a pose de render é o ponto médio entre os dois últimos estados (tolerância 2 mm) e alpha fica em [0, 1] |

Resultado: `tool_physics_tests` em Release, **63 testes, 0 falhas**.

Não escrito: teste de "grupo igual ao não agrupado", porque grupos de rigidbody não foram implementados (ver 8.5).

### 8.4 Medição (`tests/physics_boxes_bench.cpp`, alvo `tool_physics_boxes_bench`)

Cena: N caixas (1 m) em grade de 20 colunas, 1,1 m de espaçamento, caindo sobre chão estático. 30 passos de aquecimento, 600 passos medidos, passo fixo 1/60 s. Release, mesma máquina, duas execuções por tamanho. Núcleos desta máquina não foram registrados nesta passada.

| Corpos | Execução | Média/passo | p95 | Pior passo | Acordados no fim | Hash do estado final |
|---:|---|---:|---:|---:|---:|---|
| 1000 | 1 | 5,88 ms | 12,84 ms | 22,05 ms | 771 | 0c1b562672bf6897 |
| 1000 | 2 | 6,30 ms | 12,48 ms | 20,89 ms | 771 | 0c1b562672bf6897 |
| 3000 | 1 | 15,58 ms | 37,54 ms | 177,8 ms | 2683 | b7acbd1aaecd8c92 |
| 3000 | 2 | 15,54 ms | 29,40 ms | 100,1 ms | 2683 | b7acbd1aaecd8c92 |

Leitura honesta:
- A variação de média entre execuções é de 1 a 7%. A do p95 em 3000 corpos chega a 28%, e o pior passo varia quase 2×. Os números de pior passo são ruído de máquina compartilhada e não devem ser comparados entre si sem repetição.
- O hash é idêntico entre execuções, então o estado final é determinístico nesta cena.
- Em 10 s de cena, 771 de 1000 e 2683 de 3000 corpos continuam acordados. Isso confirma G3: a pilha não dorme porque pequenas velocidades acima de 0,05 m/s se mantêm, e esses corpos seguem no caminho quente.
- Ganho desta passada: **zero no tempo de simulação**. Nada na física mudou.

### 8.5 O que não foi feito (e por quê)

1. **Faixa intermediária por ilha (G3)**: não implementada. Mudaria o estado final e exige a fase 1 completa, com os testes de jitter, tunelamento e corpo preso no ar listados na seção 3. Próximo passo recomendado.
2. **Rigidbody groups** (pedido 3): não implementados. O pedido condiciona grupos a uma fase 2 concluída, e a fase de faixa lenta ainda não existe. Grupos com dado compartilhado também mexem na API `rb` (fase 3).
3. **Teste de equivalência de grupo**: depende do item 2.
4. **Medição de corpos lentos (cenário c) e de culling do editor (cenário d)**: só o cenário (a) foi medido. Os cenários b, c e d ficam para a fase 0 completa.
5. **Benchmark em mais núcleos**: não medido.

### 8.6 Faixa lenta (G3): implementada e depois removida

- A faixa lenta (`enableSlowBand`, `slowBandDiv`) foi implementada, depois removida no escopo A do doc 51, porque mudava o estado final com dt por corpo, dava judder de render e não atuava em pilhas (771 → 758 acordados na cena de 1000 caixas, e a pilha de caixas nunca entrava na faixa).
- O estado de repouso por ilha que a substitui está em [51_DESIGN_FAIXA_LENTA_FISICA.md](51_DESIGN_FAIXA_LENTA_FISICA.md), ainda não implementado.
- Após a remoção: 64 testes de `tool_physics_tests` passam (Release) e o hash da cena de 1000 caixas volta a `0c1b562672bf6897`, igual à linha de base da seção 8.4.

## 9. Estado atual e pendências (2026-12-03)

Resumo do que foi feito depois da seção 8. Detalhes e números em [51_DESIGN_FAIXA_LENTA_FISICA.md](51_DESIGN_FAIXA_LENTA_FISICA.md).

**Feito**
- Testes de sono, acordar por contato e interpolação (`tests/test_newtoon_sleep_interp.cpp`), incluindo teste de estado de repouso.
- Bench de caixas caindo (`tests/physics_boxes_bench.cpp`), com tempo por fase e por sub-fase do solver.
- Faixa lenta (G3) implementada e depois removida (seção 8.6).
- Medição de sub-fases do solver e do hibrido (doc 51, seções 9.1 e 9.3).
- Medição de redução de iterações (doc 51, seção 9.2), sem mudar o padrão.
- Medição da coloração contra o empacotamento SIMD (doc 51, seção 9.4).

**Resultado de desempenho até aqui:** nenhum ganho de tempo de simulação foi entregue. A única mudança de código de física (G3) foi removida. Os ganhos medidos são de conhecimento, não de velocidade.

**Pendências**
1. Grupos de rigidbody (item 3 do pedido original): não implementados.
2. Teste de equivalência de grupo: depende do item 1.
3. Redução de custo real do solver: o alvo é o empacotamento SIMD (~15% do passo em 1000 caixas) e as iterações AoSoA (~25%). Nenhum dos dois foi implementado.
4. Estado de repouso por ilha (doc 51, escopos C e D): não implementado. O escopo C foi revisto depois da medição.
5. Selftest em Vulkan não foi rodado depois das últimas mudanças. O último resultado completo é de antes da faixa lenta.
6. Cenas B, C e D da fase 0, e medição com mais núcleos: não feitas.
7. Opção de faixa lenta no editor (Settings > Physics): não feita. A opção existe só no código.


## F5: estabilidade de FPS no Play (limite de passos)

- O Play limita o dt da simulacao a 1/30 s, `maxStepsPerFrame = 3` e `stepBudgetMs = 4` (`apps/editor/editor_play.hpp`). Um quadro de 55 ms deixa de gerar 3 a 5 passos no quadro seguinte.
- Corte por limite ou orcamento: so os passos inteiros atrasados sao descartados; a fracao do acumulador fica (`fmod`). Antes o acumulador ia a 0 e `Alpha()` valia 0, entao um quadro desenhava a pose anterior.
- Novo `PhysicsWorld::lastStepCount()` (passos do ultimo `Simulate`), ainda nao ligado ao profiler/console.
- Testes: `third_party/Newtoon/tests/standalone_tests.cpp` (secao 5). `tests/test_physics.cpp` passou a usar um mundo novo no caso "exatamente 5 passos".
