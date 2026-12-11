# 81 - World Builder Fase 2: nucleo de IA reutilizavel (ECS) e integracao (2026-12-11)

Origem: doc 80 (secoes 3.1, 7, Q-226/Q-227) e a spec `world_builder_test_especifica_o_t_cnica.md` (4.1, 4.2, 5.3, 5.4,
R24-R39, R51, R55, R56-R63, R74, R91-R93). Papel: planejamento (Opus). Codigo por agentes Sonnet, um sub-lote por vez,
cada um com build e verificacao proprios. Substitui Q-226/Q-227 pelos itens Q-233..Q-236 (doc 62).

**O primeiro lote e o 2a, e ele e headless**: so cabecalhos do motor + ctest, sem editor, sem GPU, sem gancho no laco.

---

## 0. Diagnostico (o que o codigo impoe)

| # | Fato no codigo | Consequencia |
|---|---|---|
| F1 | `tool::World` = sparse set por componente (`engine/ecs/include/tool/ecs/world.hpp`). Cada componente tem o proprio vetor denso (`data`, `denseIdx`, `sparse`). | "SoA" aqui = um vetor denso por componente. Componente pequeno e quente = linha de cache util. Juncao entre componentes = 1 leitura de `sparse[i]` (vetor u32), nunca ponteiro por entidade no heap. |
| F2 | `each/parallelEach/parallelEachDense` sobem a versao do componente **uma vez por chamada** (`touch()`); `get/getByIndex` mutavel sobe **uma vez por entidade** (`touchAt`). Acima de `kMarkPerEntityMax = 2048` entidades a chamada vira escrita em massa (`touchBulk`). | Regra: toda escrita de um componente por um sistema = **uma** chamada de iteracao. `Transform` e escrito numa unica chamada por tick -> `epochOf<Transform>` +1 por tick. |
| F3 | `Transform` e do editor (`apps/editor/components.hpp`: `pos[3]`, `rot[3]` em graus, `scale[3]`); o motor nao o conhece. | O nucleo escreve `AgentPose` (dele); o adaptador do editor copia para `Transform` (TransformSync). O nucleo fica reutilizavel. |
| F4 | `Editor::tick` (editor_state.hpp ~3829) roda so em Play; Pause retorna; `stepOnce` da 1/60. `main.cpp` chama `consoleTick` e logo depois `ed.tick(benchDt ou frameClock.dt())` (~6263-6265). | O gancho fica em `Editor::tick`; `main.cpp` nao muda. Ordem console -> IA ja bate com 5.4 passo 1. |
| F5 | Snapshot de Play = `captureState` (JSON) e ignora `WbTransient`; `restoreState` usa `clearScene(keepTransient = true)`. | Entidades de agentes sobrevivem ao Stop, mas o estado delas nao volta sozinho: precisa de snapshot binario proprio (secao 4). |
| F6 | O gerador nao guarda as cubicas no `Plan` (so malhas). `laneCurve` ja existe em `world_builder_bezier.hpp`. | 2c acrescenta `Plan.segments` (fora do hash: o hash nao muda). O motor recebe cubicas cruas, nao tipos `editor::wb`. |
| F7 | `tool::parallelFor(n, grain, fn)` com pool persistente; chamada aninhada trava. | Sistemas paralelos nunca chamam outro `parallelFor` dentro. Grao fixo 128 (R65). |
| F8 | `Zone` (profiler.hpp) e o CSV do bench: subzonas novas vao no fim, antes de `Count`. | Uma subzona `AiTick` (secao 6). |

Questoes socraticas (padrao vale ate resposta):
- **Q6 - pedestres sem NavGrid.** Na Fase 2 o pedestre patrulha a calcada do proprio quarteirao (anel a 1,25 m fora do Plane) e nunca
  atravessa rua. Isso cumpre R24 por construcao, sem NavGrid/faixa. Travessia, HPA* e ORCA ficam na Fase 3. Aceita?
- **Q7 - IA so em Play.** Em Edit os agentes ficam parados na pose do tick 0 (nada a desfazer, nada a salvar). Aceita?

---

## 1. Componentes do nucleo (`engine/ai`, namespace `tool::ai`)

Modulo novo: `tool_module(ai DEPS tool_ecs)` em `engine/CMakeLists.txt` (so cabecalhos, como `ecs`). Nada do editor entra.
Arquivos: `engine/ai/include/tool/ai/{rng,lane_graph,idm,arbiter,spatial_grid,components,systems}.hpp`.
Os cinco primeiros so usam std (testaveis sem `World`); `components.hpp` so usa `tool::Entity`; `systems.hpp` usa `tool::World`.

`tool::Entity` = `{u32 index, u32 generation}` (8 B). Todo campo e POD, sem ponteiro, sem `std::vector` (R48, snapshot por memcpy).

| Componente | Campos (tipo) | Tam. | Escreve | Le |
|---|---|---|---|---|
| `AgentPose` | `float x, y, z, yaw` (yaw em rad) | 16 B | Integrate | SpatialGridBuild, Chase, FollowTrail, Steer, TransformSync, Snapshot |
| `AgentSteer` | `float vx, vz, dvx, dvz, maxSpeed, maxAccel, radius; u32 flags` | 32 B | PathFollow/Chase/FollowTrail (`dvx,dvz`), Steer (`vx,vz`) | Integrate, SpatialGridBuild (`radius`) |
| `AgentPath` | `u32 pathId; u16 wp, count; u32 flowFieldId; float arriveR` | 16 B | PathFollow (`wp`), Patrol (`wp`) | PathFollow |
| `PatrolRoute` | `u8 mode (0 loop, 1 vai-e-volta, 2 uma vez); i8 dir; u16 pad; float waitAtWp, waitT` | 12 B | Patrol | Patrol |
| `ChaseTarget` | `Entity target; float stopDist, loseDist` | 16 B | - | Chase |
| `FollowTrail` | `Entity leader; float spacing; u32 trailId` | 16 B | - (o anel fica em `TrailPool`) | FollowTrail |
| `LaneFollower` | `u32 lane, nextLane; float s, v, a, latErr` | 24 B | Idm (`a,v,s`), Integrate (`lane,nextLane,s,latErr`) | LaneOccBuild, Arbiter, Integrate |
| `IdmParams` | `float v0, T, s0, aMax, b, len` | 24 B | - (so no spawn) | Idm, LaneOccBuild (`len`), Arbiter |
| `TrafficToken` | `u32 inter, exitLane; float wait, patience, slowT; u8 state, holds; u16 pad` | 24 B | Arbiter (todos), Integrate (`inter`, `exitLane` ao trocar de pista) | Idm (linha de parada) |

Estados de `TrafficToken.state` (spec 4.2): `Cruising, Approaching, Yielding, AssertiveOverride, ForcedYield, Crossing`.
`AgentPath.pathId` = deslocamento em `PathPool` (vetor de `float2` contiguo); `flowFieldId` = 0 na Fase 2 (reservado, Fase 3).
`ChaseTarget.target` precisa ter `AgentPose`; sem isso o Chase fica parado (nao le `Transform` do editor).

Por agente: carro = `AgentPose + LaneFollower + IdmParams + TrafficToken` = 88 B; pedestre = `AgentPose + AgentSteer + AgentPath + PatrolRoute` = 76 B.
Stress (900 carros + 4000 pedestres): ~0,38 MB de estado quente.

Recursos (nao sao componentes; vivem em `struct AiWorld`, dono = adaptador):

| Recurso | Conteudo | Mutavel por tick? |
|---|---|---|
| `LaneGraph` | pistas SoA (`firstPt, nPts, length, fromNode, toNode, kind road/turn, firstOut, nOut`), pontos SoA (`x[], z[], s[]`), saidas, intersecoes (`firstArc, nArcs`, `u16 conflictMask[arc]`) | nao (montado no build) |
| `LaneOcc` | por pista: faixa em `occEntity[]`, `occS[]`, `occV[]`, `occLen[]` ordenada por `s` decrescente (empate: menor `index`) | reconstruido no tick |
| `InterState[]` | `Entity holder; u16 inBoxMask; u32 deadlocksResolved` por intersecao | sim (so Arbiter) |
| `SpatialGrid` | grade densa sobre a caixa da cidade + 25 m: `cellStart[nCells+1]`, `cellItems[]` | reconstruido no tick |
| `PathPool`, `TrailPool` | `float2` contiguos; anel de 32 amostras por trilha | Trail: sim (cada seguidor escreve so o proprio anel) |
| `AiStats` | contadores inteiros (secao 2, regra D5) | sim |
| `AiClock` | `u64 tick; float dt = 1/60; u32 seed; double acc` | sim |

Tudo e reservado no build com as contagens exatas; o tick nao aloca (R48).

---

## 2. Sistemas e ordem fixa por tick

Funcao unica: `void tool::ai::tick(tool::World&, AiWorld&)` com `dt = 1/60` fixo. Mapa para a spec 5.4:

```mermaid
flowchart TD
  C["1 ConsoleCommandSystem (consoleTick, ja existe, antes de ed.tick)"] --> G
  G["2 SpatialGridBuild + LaneOccBuild (serial)"] --> L
  L["3 AiLodScheduler: Fase 3 (todos ativos a 60 Hz)"] --> P
  P["4 Patrol -> PathFollow -> Chase -> FollowTrail (paralelo, desejo)"] --> S
  S["5 Steer: separacao Reynolds pela grade (paralelo; ORCA = Fase 3)"] --> A
  A["6 IntersectionArbiter (serial, ordem fixa)"] --> I
  I["7 GroundTrafficIdm (paralelo)"] --> F
  F["8-9 Voadores: Fase 3"] --> K
  K["10 KinematicsIntegrate + guarda isfinite (paralelo)"] --> T
  T["11 TransformSync (adaptador do editor, 1 chamada)"] --> R
  R["12 Render: Entity Manager existente (sem sistema novo)"]
```

| # | Sistema | Entrada | Saida | Regra de determinismo |
|---|---|---|---|---|
| 2a | `SpatialGridBuild` | `AgentPose`, `AgentSteer.radius` | `SpatialGrid` | Contagem + prefixo + preenchimento percorrendo os agentes em ordem crescente de `Entity.index` (lista `order[]` refeita so em mudanca estrutural). Celula fora da caixa -> borda. Dentro da celula, ordem = ordem de `index`. |
| 2b | `LaneOccBuild` | `LaneFollower`, `IdmParams.len` | `LaneOcc` (copias de `s, v, len`) | Contagem por pista, insercao ordenada por (`s` desc, `index` asc). O IDM le **so** essas copias: nunca le o `LaneFollower` de outro carro que pode estar sendo escrito. |
| 4 | `Patrol`, `PathFollow`, `Chase`, `FollowTrail` | `AgentPose`, `AgentPath`, `PatrolRoute`, `ChaseTarget`, `FollowTrail`, `PathPool`, `TrailPool` | `AgentSteer.dvx/dvz`, `AgentPath.wp`, `PatrolRoute.waitT`, anel proprio da trilha | Cada agente escreve so os proprios componentes; a pose de outro agente (alvo, lider) e a do tick anterior (Integrate ainda nao rodou). |
| 5 | `Steer` | `AgentSteer`, `AgentPose`, `SpatialGrid` | `AgentSteer.vx/vz` | Vizinhos 3x3 celulas na ordem da grade; soma em ordem fixa; limite de aceleracao `maxAccel`; separacao alvo `2*radius + 0.3` (R27 parcial). |
| 6 | `IntersectionArbiter` | `TrafficToken`, `LaneOcc`, `LaneGraph`, `IdmParams`, `InterState` | `TrafficToken`, `InterState` | Serial. Intersecoes em ordem de id; candidatos ordenados por (`wait` desc, `index` asc) (R56). Ver 2.1. |
| 7 | `GroundTrafficIdm` | `LaneFollower`, `IdmParams`, `TrafficToken`, `LaneOcc` | `LaneFollower.a, v, s` | IDM da spec com `s* = s0 + max(0, vT + v dv / (2 sqrt(aMax b)))`; `s` minimo 0,01; desaceleracao limitada a 9 m/s2; passo balistico (se `v + a dt < 0`: anda `-v^2/(2a)` e para). Lider = proximo em `LaneOcc` (mesma pista ou primeira da `nextLane`) ou linha de parada virtual (`v = 0`) se `state` nao e `Crossing`/`AssertiveOverride`. |
| 10 | `KinematicsIntegrate` | `AgentSteer`, `LaneFollower`, `LaneGraph` | `AgentPose`, `LaneFollower.lane/nextLane/s/latErr`, `TrafficToken.inter/exitLane` | Pedestre: `pos += v dt`, projeta no corredor do caminho (desvio <= 0,8 m). Carro: pose = polilinha da pista em `s` (busca binaria em `s[]`), yaw = direcao do trecho. `s >= length` -> pista seguinte; saida escolhida por hash sem estado `splitmix64(seed, index, tick)` com peso 0,25 para pista >= 85% ocupada (R59). Nao finito -> congela o agente, `stats.nanFrozen++` (R92). `s` fora de `[0, len]` ou `latErr > 0,05` -> `stats.splineGuard++` (R60). |
| 11 | `TransformSync` (editor) | `AgentPose` | `Transform` | Uma chamada `w.each<Transform, AgentPose>` por tick: `epochOf<Transform>` sobe 1 vez. `rot[1] = yaw` em graus; `pos.y` = pose + meia altura. |

Regras de determinismo gerais:
- D1 `dt` fixo 1/60 com acumulador; no maximo 3 ticks por quadro; excesso descartado e contado (`stats.droppedTicks`). R51 cumprido (1/60 < 0,05).
- D2 Sistema paralelo: cada agente escreve so os proprios componentes e le so dados congelados no inicio da fase (grade, ocupacao, poses do tick anterior). O resultado nao depende de quantas threads rodaram.
- D3 Sorteio sem estado compartilhado: paciencia sorteada no spawn com `Pcg32(seed, 5000 + ordinalDoCarro)`; escolhas por tick via hash de `(seed, index, tick)`. Nada de `std::*_distribution`.
- D4 Box-Muller proprio: `u1 = ((next() >> 8) + 1) * 2^-24`, `u2 = (next() >> 8) * 2^-24`, `z = sqrt(-2 ln u1) cos(2 pi u2)`, `patience = clamp(10 + 1.2 z, 7.5, 12.5)` (R35). `log/cos` da libm: igual so dentro do mesmo binario (mesma ressalva do doc 80, 3.4).
- D5 Estatisticas so inteiras; acumuladores por bloco `alignas(64)` (R67) somados em ordem de bloco; o grao e fixo, entao os blocos sao os mesmos em qualquer maquina.
- D6 Hash de estado (`stateHash`): FNV-1a 64 sobre os vetores densos dos componentes de IA em ordem de `index` + `InterState` + `AiClock.tick`. E o que os testes comparam.

### 2.1 Arbitro de intersecao (por intersecao, por tick)

1. Detentor do token morto (`!alive`) ou fora da caixa -> libera: `holds = 0`, `wait = 0`, `deadlocksResolved++` (R39, R76).
2. Aproximando = carros em pista de entrada com `length - s <= 12 m` (R34): `Approaching`.
3. Admissao gulosa na ordem (`wait` desc, `index` asc): entra (`Crossing`) se o arco nao conflita (`conflictMask`) com arco ocupado ou ja admitido neste tick, a pista de saida tem espaco (`ultimo.s >= len + s0` na saida) e nao ha token de outro carro. Senao `Yielding`, `wait += dt`.
4. Sem token: o melhor `Yielding` com `wait >= patience` e saida livre recebe o token -> `AssertiveOverride` (R36). So entra quando os arcos conflitantes estao fisicamente vazios.
5. Com token: todo outro carro aproximando ou esperando (nao `Crossing`) -> `ForcedYield` (R37).
6. `wait >= 20 s` com saida bloqueada: sorteia outra saida livre (desbloqueio, R38). `v < 0,1` por `> 30 s` na mesma intersecao -> `stats.gridlockTimeouts++` (R93).

Conflito: dois arcos conflitam se as polilinhas se cruzam ou se tem a mesma pista de saida; calculado no build (`u16` por arco: no maximo 4 entradas x 3 saidas = 12 arcos).
LaneGraph: 2 pistas por segmento a `+-laneW/2` ao longo de `R = T x U` (A->B a direita da direcao de marcha, R32) + arcos de conversao
(cubica do fim da pista de entrada ao inicio da pista de saida, tangentes alinhadas, sem retorno). Conexao forte verificada por Tarjan iterativo (R16).

---

## 3. Layout orientado a dados e sincronizacao

- **Quente/frio (R68).** Quente: os 9 componentes acima (<= 32 B cada). Frio: `Name`, `Parent`, `WbTransient`, `MeshRenderer` do editor, nunca lidos pelos sistemas.
  `IdmParams` separado de `LaneFollower` porque e so leitura: o vetor escrito por tick fica em 24 B.
- **Sem ponteiro por entidade.** O laco principal de cada sistema anda no vetor denso do componente que ele escreve (`parallelEachDense<T>`
  ou `parallelEach<A, B>`, que escolhe o menor conjunto). Componente lido de outra entidade vem de copia congelada (grade, `LaneOcc`)
  ou de `getByIndex` **const** (nao sobe versao, so `sparse[i]` -> `data[]`).
- **Grade espacial reconstruida 1 vez por tick.** Grade densa (nao hash): celula 4 m para pedestres. Dois passes O(N + celulas), vetores
  reservados no build para o maximo de agentes. Carros nao usam grade (seguem `LaneOcc`; pedestre nao cruza rua na Fase 2).
  Construcao termina antes de qualquer leitura paralela (R64).
- **Escrita de Transform em lote.** So `TransformSync` escreve `Transform`, numa unica `each<Transform, AgentPose>`: 1 incremento de `epochOf<Transform>` por tick.
  Ate 2048 agentes o `World` marca por entidade (consumidores como cache de matrizes e Entity Manager veem so os agentes); acima disso
  vira escrita em massa e eles revarrem a cena. Stress (4900 agentes) cai nesse caso: medir em 2d; se custar, a correcao e no `World`
  (limite ou `markMany`), tarefa propria, nunca escrever Transform entidade por entidade.
- **Nada estatico no laco (R49).** Predios/ruas nao tem componente de IA; nenhum sistema os visita.
- **Alinhamento denso.** Carros recebem `LaneFollower, IdmParams, TrafficToken` no mesmo laco de spawn e ninguem os remove um a um,
  entao as posicoes densas coincidem. O sistema confere (`denseIdx` iguais, so quando a estrutura mudou); se divergir usa `getByIndex`
  (correto, mais lento) e conta `stats.unaligned`.

---

## 4. Isolamento Play/Edit (R74) sem tocar no snapshot JSON

- `captureState` continua ignorando `WbTransient` (doc 80, 3.2): o JSON da cena nao ve a IA.
- `AiSnapshot` (no adaptador): para cada componente de IA, copia binaria do vetor denso + `denseIdx` + geracoes; mais `InterState`, `AiStats`, `AiClock`.
  Reservado no build (tamanho exato); medium ~30 KB.
- `Editor::startPlay`: se ha agentes, `snapshot()` antes do primeiro tick. `Editor::stopPlay`: depois de `restoreState`, `restore()`
  regrava por `Entity` (entidade morta durante o Play e pulada, R76) e roda `TransformSync` uma vez.
- `wb.build/rebuild/clear` continuam recusados em Play. `wb.clear` zera `AiWorld` antes de destruir as entidades.
- Undo/redo em Edit nao tocam na IA (as entidades sao `WbTransient`).
- Aceite: `stateHash` antes do Play == `stateHash` depois do Stop; `Transform` de um carro volta igual bit a bit.

---

## 5. Sub-lotes (cada um com build e verificacao proprios)

Regras de agente iguais as do doc 80, secao 6 (ponytail primeiro, nada de `std::rand`/`distribution`, so os arquivos do lote).
Build: `--parallel 3`, `CL_MPCount=2`, editor fechado; exe do editor em Release antes de medir.

### 2a - Nucleo puro, headless (Q-233) - PRIMEIRO LOTE
- Arquivos: `engine/ai/include/tool/ai/*.hpp` (7 cabecalhos da secao 1); `engine/CMakeLists.txt` (`tool_module(ai DEPS tool_ecs)`);
  `tests/test_ai_core.cpp`; `tests/CMakeLists.txt` (`tool_ai_tests` + `add_test(NAME Ai.Core ...)`, mesmo formato de `Particles.Core`).
- Pode compilar em worktree com `TOOL_WITH_DILIGENT=OFF`, `TOOL_WITH_EDITOR=OFF` (so motor + testes).
- Entrada do `LaneGraph`: `struct SegmentIn { double p[4][2]; u32 nodeA, nodeB; }` + posicoes dos nos + `laneW`, `trim`. Nao inclui nada de `apps/`.
- Testes (`Ai.Core`, < 2 s, sem GPU):
  1. LaneGraph em grade 2x2 sintetica: `2 * segmentos` pistas de rua; arcos por no = entradas x (saidas - 1); uma unica SCC (R16); lado direito (R32); comprimento da polilinha = LUT +- 1e-3; desvio lateral <= 0,05 m (R60).
  2. IDM: estrada livre converge a `v0 +- 0,1` em 20 s; lider parado: seguidor de 14 m/s a 100 m para com folga em [1,7; 2,5] e folga nunca < 0 (R33); `v >= 0` sempre.
  3. Paciencia: 10.000 sorteios: media 10 +- 0,1, desvio em [1,05; 1,25], tudo em [7,5; 12,5] (R35); mesma seed -> mesma sequencia.
  4. Arbitro, 4 carros em conflito mutuo num no de 4 bracos: <= 1 token por intersecao em todo tick (R36); empate de `wait` vai ao menor `index` (R56); demais em `ForcedYield` com token ativo (R37); sem token com saida cheia (R38); token liberado ao sair, `wait = 0`, `deadlocksResolved++` (R39); os 4 cruzam em <= 60 s simulados, `gridlockTimeouts == 0` (R93).
  5. Grade: vizinhos de 2.000 pontos (3 seeds) iguais a forca bruta; ordem do resultado deterministica.
  6. Chase alcanca o alvo e para a `stopDist +- 0,2`; FollowTrail mantem espacamento `+- 0,5`; Patrol em quadrado volta ao waypoint 0 (loop) e inverte (vai-e-volta).
  7. Determinismo: mini-sim (2x2, 20 carros, 50 pedestres, `tool::World` real, 600 ticks) rodada 2 vezes -> mesmo `stateHash`.
  8. R48: `operator new` global contado no exe de teste: 0 alocacoes nos 600 ticks depois de 10 de aquecimento.
- Aceite do lote: `Ai.Core` verde; nenhum include de `apps/`; nenhum estado global; `tick` nao aloca.

### 2b - Integracao no tick do editor (Q-234)
- Arquivos: novo `apps/editor/wb_ai_runtime.hpp` (dono de `AiWorld`, acumulador, `snapshot/restore`, `TransformSync`);
  `editor_state.hpp` (membro `wbAi`; chamada em `tick()` logo apos `playSec += dt`; ganchos em `startPlay`/`stopPlay`);
  `world_builder_cmds.hpp` (`clearCity` zera `wbAi`); `profiler.hpp` (subzona `AiTick` antes de `Count`, `zoneName`);
  `apps/editor/CMakeLists.txt` (`tool::ai`). `main.cpp` nao muda (F4).
- Politica: tick so com `playing && !paused`; `stepOnce` = exatamente 1 tick; com `benchDt` o passo continua 1/60 (acumulador).
- Teste (bloco no `selftest.hpp`): 3 entidades com `AgentPose + AgentSteer + AgentPath + PatrolRoute` num quadrado (sem cidade).
- Aceite: (1) em Edit, 0 ticks; (2) Play 60 quadros de 1/60 -> 60 ticks; Pause + Step -> +1; (3) `epochOf<Transform>` sobe exatamente 10 em 10 ticks;
  (4) Stop -> `stateHash` e `Transform` iguais ao pre-Play; (5) cena sem agentes: `AiTick` < 0,01 ms.

### 2c - Spawn de agentes no gerador, estagio 5 (Q-235)
- Arquivos: `world_builder_types.hpp` (`NodeKind::Car, Npc`; `Plan.segments`; `Plan.agents {node, kind, lane, s, patience, pathId}`;
  `using Pcg32 = tool::ai::Pcg32` com o mesmo algoritmo), `world_builder_gen.hpp` (estagio 5), `world_builder_cmds.hpp` (componentes no build,
  `LaneGraph` montado do `Plan.segments`), `tests/test_world_builder.cpp`, `apps/editor/CMakeLists.txt` (teste liga `tool::ai`).
- Regras: carros em vagas de pista de rua a cada `len + s0 + 2 m`, sorteio parcial Fisher-Yates com `Pcg32(seed, 3)`; vagas insuficientes ->
  `Plan.error = "cars"` antes de tocar na cena (R98). Pedestres no anel de calcada (1,25 m fora do Plane), espacamento >= `2r + 0,5`.
  Caixa do carro 4,5 x 1,5 x 2 (shape 0); pedestre = capsula (shape 6). Nomes `Car_0001`, `NPC_0001` (R77).
  `Agents_Group` (com `Cars_Group`, `NPCs_Group`, lotes de 256) so existe se `cars + npcs > 0` (Q5 do doc 80). Caps R99 contam agentes.
- Aceite: U10 passa a esperar 3 filhos da raiz quando ha agentes; nenhum par de carros na mesma pista com folga < `s0`; pedestres sem sobreposicao;
  SCC unica em small/medium/stress com `jitter` 0 e 0,15; mesmo `Plan` para a mesma seed; `planHash` de uma cidade sem agentes nao muda.

### 2d - Console e selftest de 600 ticks (Q-236)
- Arquivos: `world_builder_cmds.hpp` (`wb.ai.stats`, Read: tick, carros/pedestres, contagem por estado, tokens ativos, `deadlocksResolved`,
  `gridlockTimeouts`, `nanFrozen`, `splineGuard`, `droppedTicks`, `unaligned`, ultimo `AiTick` ms, `stateHash`), `selftest.hpp`.
- Selftest (R55, absorve a parte de 600 ticks da Q-228): `wb.build small seed 42` -> `startPlay` -> 600x `Editor::tick(1/60)`:
  populacao constante (R91), `nanFrozen == 0` (R92), folga nunca < 0 e `splineGuard == 0` (R33, R60), <= 1 token por intersecao em todo tick (R36),
  `gridlockTimeouts == 0` (R93); `stopPlay` -> `stateHash` igual ao do tick 0 (R74); repetir -> mesmo `stateHash` no tick 600 (R01).
- Console visivel (`--console-server` + `console_client.py`): medium e stress, `perf.bench` em Play, `wb.ai.stats`, RT on/off.

---

## 6. Metas de desempenho e medicao

| Meta | Alvo | Como medir |
|---|---|---|
| `AiTick` small (60 carros, 250 ped.) | <= 0,3 ms | subzona `AiTick` em `perf.bench` (Play, 600 quadros) |
| `AiTick` medium (300, 1200) | <= 1,0 ms | idem |
| `AiTick` stress (900, 4000) | <= 3,0 ms | idem |
| TransformSync medium | <= 0,3 ms | `CpuPassScope "upd:ai sync"` |
| Alocacoes por tick | 0 | teste 2a (contador de `operator new`) |
| Quadro medium com agentes vs `cars=0 npcs=0` | registrar fps e p95; meta de perda <= 15% sem RT | `perf.bench` nas duas cenas |
| RT ligado com agentes andando | registrar `RtBvh` e fps (base para doc 74 P2c) | `perf.snapshot` com `rt` on/off |
| `Ai.Core` | < 2 s | ctest |

Recalibragem: acima do alvo, medir antes de mudar: `LaneOccBuild` (insercao ordenada) e `Steer` (vizinhos) sao os suspeitos; LOD temporal (4.4) so entra se o
`AiTick` passar do alvo depois disso.

Adiado para a Fase 3 (Q-230): NavGrid, HPA*/flow field (`AgentPath.flowFieldId`), ORCA (R27 completo), FSM de pedestre com faixa (R25-R30, R28, R57, R58),
`AiLodScheduler` e orcamento de 16 buscas (4.4, R26), voadores e `RooftopPadRegistry` (R40-R46, R61, R62), heatmap/debug visual (R54, R86),
Inspector de IA (R75, Q-229), motion vectors e LOD de agentes (R82, R84, Q-231).

Seguranca: so leitura nova pelo canal externo (`wb.ai.stats`, `Perm::Read`); contagens de agentes ja validadas e limitadas (doc 80, secao 5). Sem risco novo.
