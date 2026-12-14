# 80 - World Builder Test (`wb.*`): plano do lote 1 (2026-12-10)

Origem: `C:\Users\espir\Downloads\world_builder_test_especifica_o_t_cnica.md` (v1.0, R01-R100, fases em 7.3).
Papel deste documento: planejamento e revisao (Opus). O codigo e escrito por agentes Sonnet, uma tarefa por agente,
na ordem da secao 6. Uma build unica no fim do lote (T9), com ctest e verificacao pelo console visivel.

Decisao de escopo (resumo): **este lote entrega so a Fase 1** (geometria, hierarquia, `wb.build`/`wb.rebuild`/`wb.clear`/
`wb.stats`/`wb.lock_statics`) mais o isolamento de Undo/Save/Play que a Fase 1 precisa para nao corromper a cena.
A Fase 2 (trafego + protocolo de 10 s) vira Q-226/Q-227. Motivo na secao 3.

---

## 1. Diagnostico e questoes socraticas

### 1.1 Ganchos da especificacao conferidos no repositorio

Todos os arquivos citados nas secoes 2 e 7.2 existem (`apps/editor/*.hpp`, `assets/shaders/hlsl/*.hlsl`, `engine/ecs/include/tool/ecs/world.hpp`).
O que muda e **como** eles funcionam. Tabela de divergencias (spec -> codigo real -> consequencia):

| # | A especificacao supoe | O codigo real | Consequencia no plano |
|---|---|---|---|
| D1 | `wb.build ... --sliced --force` | `console_cmd::parse` trata `--force` como **posicional**; posicionais preenchem os `Arg` declarados na ordem (`argValue`), entao `--force` cairia em `preset`. Nome=valor nao declarado da `bad_arg`. | Sintaxe real: `force=1`. `sliced` nao e declarado neste lote (pedir `sliced=1` falha com `bad_arg`, honesto). |
| D2 | `HierarchyLink {parent, firstChild, nextSibling}` | Hierarquia = componente `Parent { tool::Entity e; }` (filho -> pai). "Empty" = entidade com `Name`+`Transform`+`RenderLayerComp` sem `MeshRenderer` (`Editor::make`). | Grupos vazios = `Editor::make(nome)`. Sem componente de hierarquia novo. |
| D3 | `LocalTransform {Vec3, Quat, Vec3}`, `WorldMatrix {current, previous}` | `Transform { float pos[3], rot[3] /*graus*/, scale[3]; }`; matriz de mundo calculada e cacheada em `editor_hier.hpp`. | Estaticos usam `Transform` com rot = 0. Quat/prev-matrix ficam para a Fase 2+ (motion vectors vem do caminho atual do editor). |
| D4 | `MeshInstanceRef`, `BoundsAABB`, `InstancedRenderSubmitSystem` | O Entity Manager (GPU-driven, doc 40) ja desenha toda entidade com `MeshRenderer`, com frustum/Hi-Z em compute (`entity_cull.hlsl`, `occlusion_cull.hlsl`, `hiz_reduce.hlsl`). Bounds vem da malha (`meshBounds`, cache por endereco+revisao). | WB **nao** cria caminho de render proprio. R47/R50 sao verificados medindo (`cull.stats`), nao implementados. |
| D5 | R81: oclusor = predio H>=10 e base>=6 | Selecao de oclusor e heuristica global do editor (`kOccluderMinPx = 8`, `kOccluderMaxTris`) em `editor_state.hpp:3131`. Nao ha flag por entidade. | R81 adiado (Q-231): exige flag de oclusor no motor, mudanca fora do modulo. |
| D6 | `material_cache.hpp` com paleta de 16-32 materiais | `MaterialCache` e cache de **arquivos** de material do projeto (nome -> `MaterialAsset`, lido do disco). | WB nao cria arquivo de material. Cor por instancia em `MeshRenderer.color`, `materialId = 0`. R79 cumprido com 0 materiais. |
| D7 | `render_layers.hpp` com 5 camadas | Camadas vivem em `project.json` (`ProjectSettings::renderLayers`): criar camada e mudar config persistente do projeto. | R80 adiado (Q-231) e precisa de decisao do usuario. WB usa a camada Default (que `Editor::make` ja poe). |
| D8 | `undo.hpp` com acoes registraveis | `UndoStack` guarda a **cena inteira** em JSON (`captureState` -> `saveAllEntities`) ao fim de cada interacao; limite 100 passos / 16 MB. | R71 so e possivel **excluindo** as entidades WB de `saveAllEntities` e **preservando-as** no `clearScene` do undo. Ver 3.2. |
| D9 | `play_runtime.hpp` restaura snapshot do tick 0 | O Stop chama `restoreState` = `clearScene` + recarrega o JSON do snapshot (mesmo `captureState`). | Sem o filtro de D8 a cidade inteira entra no snapshot (MBs) e e recriada a cada Stop; com o filtro ela seria **apagada** no Stop se `clearScene` nao a preservar. Mesmo remedio de D8. |
| D10 | `TransientTestTag` impede salvar | Nao existe conceito de transiente; `saveScene` grava todas as entidades. | Componente marcador novo `WbTransient` em `components.hpp` (nao e serializado; `saveEntity` so grava componentes conhecidos). |
| D11 | Malha Bezier procedural no pipeline | Nao ha registro de malha em memoria: `Editor::meshOf` faz `switch (mr.shape)`; `kSpriteShape = 10` usa `mr.node` como indice de uma tabela. Caches de GPU/RT/bounds usam endereco + `revision`. | Novo `kWbMeshShape = 11` + `Editor::wbMeshes` (`std::deque<tool::Mesh>`, endereco estavel). Revisao vem de um contador global que **nunca volta** (evita acerto falso de cache ao reaproveitar endereco). |
| D12 | Hierarquia com grupos recolhidos por padrao | `HierarchyModel` guarda so `collapsed_` (privado); todo no nasce aberto; nao ha API publica para recolher. | Campo `Item::startCollapsed` + conjunto `opened_` (ver T7). |
| D13 | `profiler.hpp` escopos `WB_*` | `Zone` e enum fixo cuja ordem e o CSV do bench (`z0..z13`); `zoneName` tem `static_assert`. | Fase 4 (Q-228): acrescentar no fim, antes de `Count`. Fora deste lote. |
| D14 | `bench_report.hpp` exporta `wb.bench` | `BenchRun`/`printBenchReport` servem o modo CLI `--bench` (main.cpp). O bench por console e `perf.bench` no `ConsoleHost`. | `wb.bench` (Fase 4) deve reusar `perf.bench`, nao `bench_report.hpp`. |
| D15 | `selftest.hpp` roda 600 ticks headless | `runSelfTest` e monolitico (`tool_editor --selftest`, ctest `editor_selftest`, SDL dummy). | Este lote: um bloco de selftest de construcao/limpeza/undo/play (T8). 600 ticks = Q-228. |
| D16 | ECS por arquetipos SoA | `tool::World` = sparse set por componente, `each`/`parallelEach` com `tool::parallelFor`, `each` usa `ScratchLease` (reusa capacidade). `tool::Entity {index, generation}`. | R69 ja cumprido pelo motor. R65 (lotes 64-128) usara `parallelEach(grain)` na Fase 2. |
| D17 | Tabela 2.2: ruas ~64/240/520 | Grade de BX x BZ quarteiroes tem `BX(BZ+1)+(BX+1)BZ` segmentos: 40/144/312; intersecoes `(BX+1)(BZ+1)`: 25/81/169. | Contagens reais sao relatadas por `wb.stats`; o criterio de aceite nao usa os numeros aproximados da tabela. |
| D18 | Tamanho do quarteirao | **Nao especificado.** | Assumido `planeSize = 60 m` (calibrado para ~19 predios por quarteirao). Ver Q1. |
| D19 | Jitter +-15% "sem invadir os Planes" | Com corredor fixo e no deslocado, a curva invade o Plane. | Resolvido na causa: o passo da grade cresce com o jitter (4.1). |
| D20 | `std::isfinite`, `Name` | `Name` e `char[40]`. | Nomes R77 cabem (maior: `Road_Bez_Batch_00` = 17). |
| D21 | Console thread-safe | `console_commands.hpp` (cabecalho): tudo roda na thread principal; a thread do pipe so enfileira. | Geracao sincrona no handler; sem trabalho em outra thread neste lote. |

### 1.2 Questoes socraticas pendentes (nao bloqueiam o lote; os valores padrao abaixo valem ate resposta)

- **Q1 - tamanho do Plane.** Qual o lado util do quarteirao? Padrao: 60 m. O que quebra se mudar: so as contagens.
- **Q2 - Hard Cap (R99).** A spec da o Soft Cap (25.000) e nao o Hard. Padrao: 100.000 (mesmo limite de `loadAllEntities`).
- **Q3 - Calcadas (R03, +0,06 m).** Qual a utilidade visual na Fase 1, se pedestres so chegam na Fase 3? Padrao: adiadas (Q-232);
  o corredor recebe um chao unico `City_Ground` em Y = -0,05 m para nao mostrar o vazio.
- **Q4 - Camadas de render (R80).** Autoriza criar 5 camadas no `project.json` do projeto aberto? Sem resposta: nao cria.
- **Q5 - `Agents_Group` / `Navigation_Debug_Group` vazios.** Para que criar grupos vazios agora? Padrao: so nascem quando houver agentes (Fase 2/3).

---

## 2. Peca do quebra-cabeca (arquitetura do lote)

```mermaid
flowchart LR
  subgraph Puro["Nucleo puro (so std, testavel sem GPU)"]
    T[world_builder_types.hpp<br/>Config, presets, PCG32,<br/>validacao, Plan, WbMesh]
    B[world_builder_bezier.hpp<br/>cubica, LUT, raio, fita 2 pistas,<br/>intersecao costurada]
    G[world_builder_gen.hpp<br/>estagios 1-3 + grupos <=256<br/>-> Plan + hash]
    T --> B --> G
  end
  subgraph Editor["Adaptador do editor (precisa de Editor)"]
    E[world_builder_editor.hpp<br/>materializa Plan no World,<br/>clear, lock, stats]
    C[world_builder_cmds.hpp<br/>wb.build/rebuild/clear/stats/lock_statics]
  end
  G --> E --> C
  C -->|1 include + 1 chamada| CC[console_commands.hpp<br/>ConsoleHost::registerCommands]
  E --> ES[editor_state.hpp<br/>wbRoot, wbMeshes, meshOf case 11,<br/>captureState/restoreState]
  E --> CP[components.hpp<br/>WbTransient, kWbMeshShape,<br/>saveAllEntities filtra]
  ES --> PJ[project.hpp<br/>clearScene keepTransient]
  H[hierarchy_model.hpp<br/>Item.startCollapsed] --- M[main.cpp hierarchySource<br/>1 linha]
  TT[tests/test_world_builder.cpp] --> G
```

Fronteira de modularidade (build-time): o nucleo puro nao inclui nada do editor nem do motor; e o mesmo codigo no
ctest e no editor. Desligar o modulo = remover o include de `world_builder_cmds.hpp` em `console_commands.hpp`
(o `case 11` de `meshOf` vira codigo inerte, e `WbTransient` nunca aparece). Nao ha flag de CMake nova: o custo do modulo
desligado e zero entidade e zero malha; uma flag so se justifica quando houver sistemas por quadro (Fase 2).

Ciclo de vida:

```mermaid
stateDiagram-v2
  [*] --> SemCidade
  SemCidade --> Validando: wb.build args
  ComCidade --> Validando: wb.build / wb.rebuild
  Validando --> SemCidade: erro (cena intacta, R98)
  Validando --> Gerando: ok
  Gerando --> SemCidade: Plan.error (cena intacta)
  Gerando --> Limpando: Plan ok + caps ok (R99) + pads ok (R09)
  Limpando --> Materializando: wb.clear interno (R52)
  Materializando --> ComCidade
  ComCidade --> SemCidade: wb.clear | troca/nova cena | usuario apaga a raiz
  ComCidade --> ComCidade: undo/redo/Play-Stop (cidade preservada, fora do historico)
```

"Tem cidade" e sempre derivado de `world.alive(ed.wbRoot)`: handle geracional, entao apagar a raiz na mao, trocar de
cena ou limpar nunca deixa estado pendurado (R76 parcial).

---

## 3. Decisoes pela causa raiz

### 3.1 Escopo do lote: Fase 1 sim, Fase 2 nao

A Fase 2 nao entra porque exige, de uma vez:
1. gancho por quadro no laco de `main.cpp` (~6.500 linhas; perto de `consoleTick`, linha 6262) com politica de Play/Pause;
2. snapshot proprio do estado de IA para R74 (o snapshot do editor e JSON de cena e nao conhece `waitTimer`/tokens);
3. escrita de `Transform` de 300-900 carros por quadro, que sobe `epochOf<Transform>` e dispara refit de RT e caches de sombra
   (`rtSignature`, comentario "Cena grande com algo se movendo ... ~7 ms"); isso precisa de medicao propria;
4. inspecao (R75) e debug visual (R54).

Juntar isso a Fase 1 numa build unica (regra do projeto: uma build por lote, 16 GB de RAM) faz uma falha da Fase 2
esconder a Fase 1. A Fase 1 sozinha e verificavel por completo: ctest puro + selftest + console visivel.
O nucleo puro da Fase 2 (LaneGraph, IDM, arbitro, sorteio de paciencia) pode comecar logo depois da build (Q-226), em paralelo.

### 3.2 Isolamento de Undo, Save e Play (a peca que segura tudo)

Causa raiz: undo, snapshot de Play e save usam a mesma serializacao da cena inteira (`saveAllEntities`), e
undo/Stop recriam a cena com `clearScene` + `loadAllEntities`. Uma cidade de 5.000 entidades:
- vira ~4 MB de JSON a cada fim de interacao (soltar o mouse) -> engasgo e so ~4 passos de undo no teto de 16 MB;
- entra no historico: o primeiro Ctrl+Z depois de mexer em algo apagaria a cidade junto (viola R71);
- seria salva no `.scene.json` (viola R73) com `shape = 11`, que no proximo load vira cubo.

Remedio unico, em dois pontos:
1. `saveAllEntities` **pula** entidades com `WbTransient` (sempre: os dois chamadores, save e captureState, querem isso).
   O indice de `selected` em `captureState` passa a contar com o **mesmo** filtro (senao a selecao restaurada aponta outro objeto).
2. `clearScene(sc, keepTransient)`: undo/redo/Stop (`restoreState`) passam `true`; trocar/criar cena passa `false`.

Consequencias aceitas e documentadas:
- Apagar/mover um objeto WB na mao nao entra no undo (coerente com R71: a cidade e descartavel).
- Objeto do usuario reparentado para dentro de um grupo WB: salvo como raiz (o pai nao existe no JSON). `wb.clear` o **solta
  mantendo a posicao de mundo** (`Editor::bakeWorld`) antes de apagar a cidade: nada do usuario e destruido.
- Duplicar um objeto WB (Ctrl+D) gera copia **sem** `WbTransient` (a lista de copia de `editor_state.hpp:1500` nao o conhece);
  se for uma rua (`shape 11`), salva vira cubo. Risco baixo; mitigacao: `wb.lock_statics on`. Registrado em Q-229.

### 3.3 Malhas procedurais (ruas e intersecoes)

- Vertices em **espaco de mundo**, entidade com `Transform` identidade. Motivo: costura exata (R15) exige que o mesmo float
  apareca nas duas malhas; com transforms locais diferentes a soma em float nao preserva igualdade bit a bit.
- `Editor::wbMeshes` e `std::deque<tool::Mesh>` (enderecos estaveis no push_back). `wb.clear` destroi as entidades **antes** de
  limpar o deque.
- `revision = ++ed.wbMeshRevision` (contador do Editor que nunca zera): o cache de bounds (`boundsCache_`, chave endereco +
  ponteiro de dados + tamanho + revisao), o de BLAS do RT e o de buffers de GPU nunca confundem uma malha nova com a velha
  que ocupava o mesmo endereco.
- `openScene`/`newScene`: `wbMeshes.clear(); wbRoot = {};` logo apos `clearScene` (as entidades ja morreram).

### 3.4 Determinismo (R01)

- PRNG proprio `Pcg32` (inteiro puro). Nunca `std::rand`, nunca `std::*_distribution` (implementacao varia entre bibliotecas).
- Fluxos independentes: `Pcg32(seed, stream)`; stream 1 = jitter dos nos; stream `1000 + indiceDoBloco` = lotes/alturas/props do bloco.
- `u01 = float(next() >> 8) * (1.0f / 16777216.0f)`; `uniform(a,b) = a + (b - a) * u01`.
- Geometria da curva em `double`, saida em `float`. Igualdade de hash so vale **dentro do mesmo binario** (FMA/flags do compilador
  podem mudar o ultimo bit entre compiladores). Declarado, nao escondido.

---

## 4. Tracado algoritmico deterministico (Fase 1)

Constantes (em `Config`, todas validadas): `laneW = 4`, `roadW = 2*laneW = 8`, `sidewalkW = 2.5`, `Wc = roadW + 2*sidewalkW = 13`,
`planeSize L = 60`, `setback = 1.5`, `gapBld = 1.0`, `gapProp = 0.5`, base `[6, 18]`, altura `[8, 55]`, `padMinH = 12`,
`padMinSide = 6`, `propStep = 24`, `chordTol = 0.05`, `lutMin = 32`, `lutMax = 1024`, `batchMax = 256`, `trim = roadW/2 = 4`,
`Rmin = 1.25*roadW = 10`, `jitter f em [0, 0.15]` (padrao 0), `softCap = 25000`, `hardCap = 100000`.

Presets: small 4x4 (npcs 250, cars 60, flyers 25); medium 8x8 (1200, 300, 100); stress 12x12 (4000, 900, 300).
Agentes sao **validados e guardados** no Config (faixas: npcs 0..20000, cars 0..5000, flyers 0..2000), nao gerados neste lote;
`flyers` ja e usado em R09.

### 4.1 Estagio 1 - Planes com reserva de corredor

Entrada: `BX, BZ` em [1, 32], `L`, `Wc`, `f`.
1. `pitch = (L + Wc) / (1 - 2f)`; `j = f * pitch` (deslocamento maximo de um no em X e em Z).
2. Origem centrada: `ox = -BX*pitch/2`, `oz = -BZ*pitch/2`.
3. No `(i, k)`, `i in [0,BX]`, `k in [0,BZ]`: base `(ox + i*pitch, oz + k*pitch)`; com `f > 0`, somar `(dx, dz)` com
   `dx = uniform(-j, j)`, `dz = uniform(-j, j)` do stream 1, na ordem `k` externo, `i` interno, `dx` antes de `dz`.
4. Plane do bloco `(bx, bz)`: retangulo `[ox + bx*pitch + Wc/2 + j, ox + (bx+1)*pitch - Wc/2 - j]` (idem em Z). Lado = `L` exato.
   Entidade: `shape 2` (plano de lado 1), `pos = (cx, 0.00, cz)`, `scale = (L, 1, L)`.

Invariante (prova de R02): a curva entre dois nos fica no fecho convexo de P0..P3 (4.3); as coordenadas laterais dos quatro pontos
distam no maximo `j` da linha da grade, logo a borda externa do corredor (`Wc/2` da curva) fica a no maximo `Wc/2 + j` da linha,
e o Plane comeca exatamente ai. Teste por amostragem em 4.7.

Falhas: `BX` ou `BZ` fora de [1, 32]; `f` fora de [0, 0.15]; `L < 10` -> `Plan.error`, nenhuma entidade criada.

### 4.2 Estagio 2 - Lotes BSP, predios, props e telhados

Entrada: retangulo do Plane `P`; stream do bloco.
1. Area util `U = P` encolhido de `setback` em cada lado (lado 57 m com os padroes).
2. BSP com pilha explicita, ordem em-ordem: `minLot = baseMin + gapBld = 7`, `maxLot = baseMax + gapBld = 19`.
   - Tira `r` da pilha. Se `max(w, d) <= maxLot`: `r` e folha (numerada 1, 2, ... na ordem de saida).
   - Senao: eixo = o lado maior (empate: X); `len` = esse lado; `cut = lo + minLot + uniform(0, len - 2*minLot)`;
     empilha a metade **alta** e depois a **baixa** (a baixa sai primeiro).
   - Termina: cada corte so acontece com `len > 19 >= 14 = 2*minLot`, as partes tem `>= 7` e o lado sempre diminui.
3. Predio por folha: footprint = folha encolhida `gapBld/2` em cada lado (lados em [6, 18], R06); `H = uniform(8, 55)`;
   entidade `shape 0` (cubo lado 1), `pos = (cx, H/2, cz)` (R07), `scale = (w, H, d)`; cor = paleta de 6 tons pelo stream.
   - Folgas: lotes sao particao disjunta, cada um encolhido 0,5 -> distancia entre predios >= 1,0 (R04).
     Distancia ate a borda do Plane >= 1,5 + 0,5 = 2,0 (R05).
4. `RooftopPad` se `H >= 12` e `min(w, d) >= 6` (todo cubo tem topo plano: R08). Guardado em `Plan.pads` (centro do topo,
   `Y = H`), sem entidade neste lote.
5. Props no anel de recuo: perimetro do Plane percorrido anti-horario a partir do canto `(x0, z0)`; posicoes
   `p = off + n*propStep` com `off = uniform(0, propStep)`, enquanto `p < 4L`. Mapear `p` em (lado, `a`); pular se
   `a < 2.5` ou `a > L - 2.5` (exclusao de canto); centro = ponto da borda movido 0,75 m para dentro; tamanho
   `w, d = uniform(0.4, 1.0)`, `h = uniform(0.5, 2.5)`; `pos.y = h/2` (R07).
   - Folgas: o prop ocupa [0,25; 1,25] m da borda; predio comeca em 2,0 -> folga >= 0,75 >= 0,5. Entre props do mesmo lado:
     centros a >= 24 m. Em lados vizinhos: exclusao de 2,5 m garante >= 0,5 (prova: o prop do lado A comeca em >= 2,0 no eixo
     em que o do lado B termina em 1,25).
6. Ordem de sorteio dentro do bloco (fixa): BSP inteiro (cortes), depois alturas e cores na ordem das folhas, depois props.
7. R09 (apos todos os blocos): se `pads < ceil(1.5 * flyers)` -> `Plan.error = "rooftops"`.

### 4.3 Estagio 3a - Cubica, raio minimo e LUT de comprimento de arco

Segmentos: horizontais `(i,k)-(i+1,k)` com eixo `a = +X`, depois verticais `(i,k)-(i,k+1)` com `a = +Z`; numerados
`Road_Bez_001...` nessa ordem (k externo, i interno em cada familia).

1. `P0 = no A`, `P3 = no B`, `D = |P3 - P0|`. Para `h` na lista fixa `{D/3, D/2.5, D/2, D/4}`: `P1 = P0 + h*a`, `P2 = P3 - h*a`
   (R12: tangente nos nos sempre no eixo da grade, entao bracos opostos do mesmo no sao colineares -> C1).
   Aceita o primeiro `h` com `minRadius >= Rmin`. Nenhum serve -> `Plan.error = "rmin"` (falha alto, sem remendo).
2. `minRadius`: 256 amostras uniformes em t, plano XZ:
   `B'(t) = 3[(1-t)^2 (P1-P0) + 2(1-t)t (P2-P1) + t^2 (P3-P2)]`, `B''(t) = 6[(1-t)(P2 - 2P1 + P0) + t(P3 - 2P2 + P1)]`,
   `k = |x'z'' - z'x''| / (x'^2 + z'^2)^1.5`, `R = 1/k` (k = 0 -> infinito). Reta: R infinito.
3. LUT (R11, R85): `N = 32`; `t_n = n/N`; `s_0 = 0`, `s_n = s_{n-1} + |B(t_n) - B(t_{n-1})|`.
   Erro cordal do intervalo = distancia de `B((t_n + t_{n+1})/2)` ao segmento `[B(t_n), B(t_{n+1})]`. Se o maior erro > `chordTol`:
   `N *= 2` e refaz; `N > 1024` -> `Plan.error = "chord"`.
   Invariantes: `s` estritamente crescente; `N >= 32`; reta da exatamente `D` (tolerancia 1e-4).
4. `tAt(s)`: `s` limitado a `[0, Ltot]`; busca binaria do maior `n` com `s_n <= s`; interpolacao linear de t no intervalo.

### 4.4 Estagio 3b - Extrusao de 2 pistas sem torcao

Entrada: cubica, LUT, `halfW = roadW/2 = 4`, `y = 0.01`, `trim = 4`.
1. Se `Ltot <= 2*trim + 0.5` -> `Plan.error = "short"`.
2. Aneis em t: `{tAt(trim)}` + todo `t_n` com `trim < s_n < Ltot - trim` + `{tAt(Ltot - trim)}`, crescente.
3. Em cada anel: `T = normalize(B'(t))` (no plano XZ), `U = (0,1,0)`, `R = normalize(T x U)` (R14; nunca Frenet).
   `VL = B - halfW*R`, `VR = B + halfW*R`, ambos com `y = 0.01` (R03). Normal `(0,1,0)`. UV: `u = 0` em VL, `u = 1` em VR,
   `v = s / roadW` (R17).
4. Indices por quadra (anel m, m+1), com `L_m = 2m`, `R_m = 2m+1`: triangulos `(L_m, R_m, L_{m+1})` e `(L_{m+1}, R_m, R_{m+1})`.
   Convencao conferida contra `Mesh::plane` (`idx {0,2,1}`): para todo triangulo `(a,b,c)`, `cross(b-a, c-a).y > 0`.
   Exemplo `T = +X`: `R = +Z`, `L = (x, -4)`, `R = (x, +4)`, os dois triangulos dao `y = 8*dx > 0`.
5. Guarda os 4 vertices extremos (inicio e fim) no registro do no: `arm[no][direcao] = {VL, VR}` (copia dos floats ja gravados na malha).
   Direcoes do braco: `+X = 0, +Z = 1, -X = 2, -Z = 3`. No A do segmento horizontal usa `+X`; no B usa `-X` (idem Z).

### 4.5 Estagio 3c - Intersecao costurada (watertight)

Entrada: centro `c` (no, `y = 0.01`), `arm[4]` opcionais.
1. Para cada direcao `d`: braco real -> copia os 2 vertices de `arm`; braco ausente (borda da cidade) -> 2 vertices virtuais
   `c + trim*d -/+ halfW*R(d)`, `R(d) = normalize(d x U)`. Sempre 8 vertices (no caso reto, viram os 4 cantos de um quadrado 8x8,
   repetidos).
2. Ordena os 8 por `theta = atan2(-(z - cz), (x - cx))` crescente; empate por (direcao, lado esquerdo antes de direito).
3. Malha: vertice 0 = `c`, depois os 8 ordenados; leque `(0, v_i, v_{i+1})`, ciclico. Normal +Y; UV planar
   `u = (x - cx)/roadW + 0.5`, `v = (z - cz)/roadW + 0.5`.
   Invariante: ordem angular -> todo triangulo tem `cross.y >= 0` (triangulos de area ~0 entre vertices repetidos sao permitidos).
4. Invariante R15: os 2 vertices de cada braco real existem **bit a bit** na malha da intersecao.

Chao do corredor: `City_Ground`, `shape 2`, `pos = (0, -0.05, 0)`, escala = caixa da cidade + 2 m (resposta padrao de Q3).

### 4.6 Hierarquia e lotes de 256 filhos

`Plan.nodes` sai em ordem pai-antes-de-filho (indice do pai < indice do filho; R23 por construcao). Arvore deste lote:

```text
WorldBuilder_Root                       (raiz; nao recolhida)
├── City_Blocks_Group                   (recolhido)
│   └── Block_XX_YY                     (XX = bx, YY = bz, base 0)
│       ├── Ground_Plane_XX_YY
│       ├── Buildings_Group  -> Bld_XX_YY_NN   (NN base 1)
│       └── Props_Group      -> Prop_XX_YY_NN
└── Roads_Group                         (recolhido)
    ├── City_Ground
    ├── Bezier_Segments_Group -> Road_Bez_NNN       (ou Road_Bez_Batch_00.. se > 256)
    └── Intersections_Group   -> Intersection_NNN   (ou Intersection_Batch_00..)
```

Regra de lote (R21), funcao unica `addBatched(parent, batchPrefix, count, emit)`:
- `count <= 256`: filhos direto em `parent`.
- senao: para o filho `n`, se `n % 256 == 0` cria antes o grupo `<batchPrefix>_Batch_%02d` sob `parent`; o filho vai para o lote atual.
- Um nivel basta: o Hard Cap (100.000) garante `count <= 256*256`. Afirmar isso com `assert`.
- Vale para **todo** grupo da arvore (Buildings, Props, Bezier, Intersections, City_Blocks). Stress (312 ruas) exercita o lote.
Grupos: `Transform` identidade (R22). Unicos filhos diretos da raiz: `City_Blocks_Group` e `Roads_Group` (R19).

Hash do plano: FNV-1a 64 sobre, por no, `kind`, `parent`, bytes do nome, bits de `pos`/`scale`/`color`, `mesh`; depois todos os floats
e indices das malhas. Exposto em `wb.build`/`wb.stats` como `"hash":"0x..."`.

### 4.7 Materializacao, limpeza e comandos (adaptador)

`wb.build [preset] [seed] [blocks] [npcs] [cars] [flyers] [jitter] [force]` (ordem dos posicionais = esta):
1. Parse e validacao completa -> `Config` (falha: `bad_arg`, cena intacta; R98). `blocks` no formato `AxB`.
2. Em Play -> `fail("error", "wb.build: pare o Play antes")` (neste lote a cidade nao roda em Play).
3. `generate(cfg)` (puro). `Plan.error` -> falha, cena intacta.
4. Caps (R99) pelo tamanho **exato** do plano: `> hardCap` falha sempre; `> softCap` sem `force=1` falha.
5. `wb.clear` interno (R52).
6. `w.reserve(liveCount + N)` e `reserveAdditional<T>(N)` para `Name`, `Transform`, `RenderLayerComp`, `Parent`, `MeshRenderer`, `WbTransient`.
7. Malhas: `wbMeshes.push_back(converter(WbMesh))`, `revision = ++wbMeshRevision`.
8. Por no, na ordem: `e = ed.make(nome)`; `Transform` do plano; `Parent{ents[parent]}` se `parent >= 0`; `WbTransient{}`;
   se nao e grupo: `MeshRenderer` com `shape` (0 cubo, 2 plano, 11 malha WB com `node = indiceDaMalha`), `color`.
9. `wbRoot = ents[0]`; guarda `Config` e estatisticas; `requestViews()`.
10. Resposta: `{"wb_schema_version":"1.0","seed":..,"preset":..,"blocks":[x,z],"jitter":..,"counts":{"groups","planes","buildings",
    "props","roads","intersections","total"},"rooftopPads":..,"meshVerts":..,"meshTris":..,"genMs":..,"spawnMs":..,"hash":".."}`.

`wb.clear`: (a) todo objeto **sem** `WbTransient` cujo pai tem `WbTransient` -> `ed.bakeWorld(e)`; (b) `ed.destroy(e)` para toda entidade
`WbTransient` ainda viva (coleta numa lista antes; `destroy` ja apaga a subarvore e limpa `selected`); (c) `wbMeshes.clear()`, `wbRoot = {}`.
Idempotente: sem cidade responde ok com `removed: 0`.

`wb.rebuild [seed]`: sem config anterior -> erro; senao config anterior com a seed nova (ou a mesma) e o fluxo do build.
`wb.stats` (Read): ultimas estatisticas + `alive` (raiz viva?) + contagem atual de entidades `WbTransient`.
`wb.lock_statics on|off`: adiciona/remove `Locked` em toda entidade `WbTransient` com `MeshRenderer` (R78); responde a contagem.

---

## 5. Registro de seguranca (STRIDE / ASVS 5.0 / CVSS v4.0)

| Ponto | STRIDE | Controle | CVSS v4.0 (estimado) |
|---|---|---|---|
| `wb.build` chamado pelo canal externo (`console_server.hpp`, pipe local) com `blocks=32x32 force=1` -> RAM/VRAM | D (negacao de servico) | Caps pelo plano exato antes de alocar (R99); `Perm::Edit`; limites de faixa em todo argumento (ASVS V5 validacao de entrada). | AV:L/AC:L/AT:N/PR:L/UI:N/VC:N/VI:N/VA:L -> ~2.0 (baixo) |
| Argumento numerico malformado (`seed=1e99`, `blocks=99999x1`, NaN em `jitter`) | T | `parseInt`/`parseNum` existentes (rejeitam nao finito e lixo no fim) + faixas; erro antes de `wb.clear` (R98). | baixo |
| Cidade gravada sem querer no `.scene.json` e exportada no jogo | I/T (integridade do projeto) | `WbTransient` filtrado em `saveAllEntities` (R73). | baixo |
| Objeto do usuario dentro de um grupo WB apagado pelo `wb.clear` | T (perda de dados) | `bakeWorld` antes de destruir (3.2). Teste no selftest. | medio se ausente; coberto |

Pedido formal de revisao: nenhum ponto exige revisor externo neste lote (sem rede nova, sem arquivo novo gravado, sem parse de arquivo).

---

## 6. Plano de tarefas (Sonnet codifica; sem build ate T9)

Regras para cada agente: invocar a skill `ponytail` primeiro; nao compilar; nao commitar; tocar **so** os arquivos da tarefa;
comentarios em portugues sem acento, no estilo do arquivo; nada de `std::rand` nem `std::*_distribution`.

Ordem e paralelismo (nenhum par paralelo toca o mesmo arquivo):

```mermaid
flowchart LR
  T1 --> T2 & T5 & T7
  T2 --> T3
  T3 --> T4 & T6
  T5 --> T6
  T6 --> T8
  T4 & T7 & T8 --> T9
```

### T1 - Tipos, presets, PCG32 e validacao (novo `apps/editor/world_builder_types.hpp`)
- Entradas: secoes 3.4, 4 (constantes, presets, faixas), D1, D18, Q2.
- Conteudo (namespace `editor::wb`, so std): `kSchemaVersion = "1.0"`; `struct V3 { float x, y, z; }`; `enum class Preset`;
  `struct Config` (campos da secao 4 + `npcs/cars/flyers/jitter/force/seed/blocksX/blocksZ`); `Config presetConfig(Preset)`;
  `bool parsePreset(std::string_view, Preset&)`; `bool parseBlocks(std::string_view, int& x, int& z)` (`AxB`, A e B em 1..32);
  `std::string validate(const Config&)` (vazio = ok; mensagem cita o campo); `struct Pcg32 { Pcg32(uint64_t seed, uint64_t stream); uint32_t next(); float u01(); float uniform(float a, float b); }`;
  `enum class NodeKind : uint8_t { Group, Ground, Plane, Building, Prop, Road, Intersection }`;
  `struct PlanNode { char name[40]; int32_t parent; NodeKind kind; V3 pos, scale; float color[3]; int32_t mesh = -1; }`;
  `struct WbMesh { std::vector<float> pos, normal, uv; std::vector<uint32_t> idx; }` (pos/normal xyz, uv 2 por vertice);
  `struct RooftopPad { V3 center; float sizeX, sizeZ; }`;
  `struct PlanCounts { uint32_t groups, planes, buildings, props, roads, intersections, total; }`;
  `struct Plan { std::vector<PlanNode> nodes; std::vector<WbMesh> meshes; std::vector<RooftopPad> pads; PlanCounts counts{}; uint64_t hash = 0; std::string error; }`.
- PCG32 (oficial): `state = 0; inc = (stream << 1) | 1; next(); state += seed; next();`
  `next(): old = state; state = old * 6364136223846793005 + inc; x = uint32(((old >> 18) ^ old) >> 27); r = uint32(old >> 59); return (x >> r) | (x << ((-r) & 31));`
- Aceite: compila isolado (sem include do editor); nenhuma funcao com estado global.
- Paralelo: nao (base das outras). Tamanho: ~150 linhas.

### T2 - Bezier, LUT, fita e intersecao (novo `apps/editor/world_builder_bezier.hpp`)
- Entradas: 4.3, 4.4, 4.5; tipos de T1 (assinaturas acima sao contrato).
- API: `struct Cubic { double p[4][2]; }` (XZ); `eval`, `d1`, `d2`; `double minRadius(const Cubic&, int samples = 256)`;
  `struct ArcLut { std::vector<double> t, s; double length() const; double tAt(double s) const; }`;
  `std::string buildLut(const Cubic&, double chordTol, int minN, int maxN, ArcLut&)` (vazio = ok);
  `struct ArmEnds { V3 a, b; }`; `std::string extrudeRibbon(const Cubic&, const ArcLut&, float halfW, float y, float trim, float roadW, WbMesh&, ArmEnds& start, ArmEnds& end)`;
  `void buildIntersection(V3 c, const ArmEnds* arms[4] /*nullptr = virtual*/, float trim, float halfW, float roadW, WbMesh&)`.
- Aceite: invariantes de 4.3-4.5 escritos como comentario de uma linha onde o codigo nao mostra o porque; sem alocacao alem dos vetores de saida.
- Paralelo: com T5 e T7. Tamanho: ~220 linhas.

### T3 - Gerador (novo `apps/editor/world_builder_gen.hpp`)
- Entradas: 4.1, 4.2, 4.6 (ordem de sorteio, nomes, `addBatched`, hash, ordem dos segmentos).
- API: `Plan generate(const Config&)`; `uint64_t planHash(const Plan&)`; `addBatched` exposto (o teste usa direto).
- Cores: tabelas fixas pequenas (predio 6 tons, prop 4, plane, asfalto `0.12,0.12,0.13`, chao).
- Aceite: `generate` nunca lanca; erro vai em `Plan.error` com o codigo (`"rmin"`, `"chord"`, `"short"`, `"rooftops"`, mensagem de `validate`).
- Paralelo: nao (depende de T2). Tamanho: ~260 linhas.

### T4 - Teste headless R100 (novo `apps/editor/tests/test_world_builder.cpp` + `apps/editor/CMakeLists.txt`)
- CMake: bloco no nivel de topo (fora de `if(TOOL_WITH_SPRITEUI)`), no mesmo formato de `Editor.ThemeColors` (linhas 548-550):
  `add_executable(editor_world_builder_tests tests/test_world_builder.cpp)`, include `${CMAKE_CURRENT_SOURCE_DIR}`, `add_test(NAME Editor.WorldBuilder ...)`.
- Estilo do arquivo: `CHECK` igual a `tests/test_hierarchy_model.cpp`; retorna 1 se falhou; roda em < 2 s.
- Casos (cada um cita a regra):
  1. R01: `planHash` igual em duas geracoes (small, seed 42); diferente para seed 43. PCG32 seed 42 stream 54: primeiros valores
     `0xa15c02b7, 0x7b47f409, 0xba1d3330` (vetor do pcg32-demo; o agente deve conferir na fonte oficial antes de fixar).
  2. R02: para cada segmento (small e medium, `jitter = 0` e `0.15`, seeds 1..5), 256 amostras de `B(t)`: distancia ao retangulo de
     cada Plane vizinho >= `Wc/2 - 1e-3`.
  3. R04/R05/R06/R07: por bloco, pares predio-predio separados >= 1,0, prop-qualquer >= 0,5 (separacao em X ou Z das AABBs);
     predios dentro do Plane encolhido 1,5; base em [6,18], altura em [8,55]; `|pos.y - scale.y/2| < 1e-5`;
     no medium: menor altura < 15 e maior > 45.
  4. R08/R09: pads so com H >= 12; small/medium/stress seed 42 passam; `flyers = 2000` em small falha com `"rooftops"`.
  5. R10/R14/R17: todo anel com `|VR - VL| = 8 +- 1e-3`, `R.y == 0`; todo triangulo de rua com `cross.y > 0`, de intersecao `>= 0`
     (e a soma das areas do leque > 0); `u` em [0,1].
  6. R11/R85: `N >= 32`; reta: `length == D +- 1e-4`; curva: `|length - L_ref| <= 0.01` com `L_ref` de 8192 passos; erro cordal <= 0,05;
     `tAt` monotona.
  7. R12/R13: `cross(P1-P0, a) == 0` exato; `minRadius >= 10` para todo segmento com `jitter = 0.15`, seeds 1..20, small.
  8. R15: cada braco real: os 2 vertices aparecem bit a bit (`std::memcmp`) na malha da intersecao do no.
  9. R16: BFS no grafo de nos pelos segmentos visita todos os nos.
  10. R19/R21/R22/R23: pai < filho; filhos diretos da raiz = 2; nenhum no com > 256 filhos (stress); grupos com transform identidade;
      `addBatched` com 0, 1, 256, 257, 513 filhos (contagem de lotes 0/0/0/2/3 e tamanhos).
  11. R77: prefixos e digitos dos nomes (`Block_`, `Bld_`, `Prop_`, `Road_Bez_`, `Intersection_`).
  12. R98/R99: `validate` recusa preset invalido, `blocks` `0x3`/`33x1`/`abc`, `jitter 0.2`, NaN; `32x32` acima do Soft Cap exige `force`.
- Paralelo: com T6. Tamanho: ~300 linhas.

### T5 - Isolamento no editor (`components.hpp`, `project.hpp`, `editor_state.hpp`)
- `components.hpp`: `struct WbTransient {};` ao lado de `Locked`; `inline constexpr int kWbMeshShape = 11;` ao lado de `kSpriteShape`;
  `saveAllEntities` pula `WbTransient` nas **duas** passadas (indice e gravacao).
- `project.hpp`: `clearScene(tool::Scene&, bool keepTransient = false)`: com `true`, nao destroi entidades com `WbTransient`.
- `editor_state.hpp`:
  - `#include "world_builder_types.hpp"`; membros `tool::Entity wbRoot{}; std::deque<tool::Mesh> wbMeshes; std::uint32_t wbMeshRevision = 0; wb::Config wbLastCfg{}; bool wbHasCfg = false; std::string wbLastStats;`
  - `meshOf`: `case kWbMeshShape: return (mr.node >= 0 && size_t(mr.node) < wbMeshes.size()) ? &wbMeshes[size_t(mr.node)] : &cube;`
  - `captureState`: o contador de `sel` pula `WbTransient` (mesmo filtro de `saveAllEntities`).
  - `restoreState`: `clearScene(scene, true)`.
  - `openScene` (depois de `loadSceneFile`) e `newScene` (depois de `clearScene`): `wbMeshes.clear(); wbRoot = {};`.
- Aceite: diff minimo; nenhum outro chamador de `clearScene`/`saveAllEntities` muda de comportamento sem `WbTransient` na cena.
- Paralelo: com T2 e T7. Tamanho: ~25 linhas alteradas.

### T6 - Adaptador e comandos (novos `world_builder_editor.hpp`, `world_builder_cmds.hpp`; `console_commands.hpp`)
- Entradas: 4.7, 3.2, 3.3; APIs reais: `Editor::make`, `Editor::destroy`, `Editor::bakeWorld`, `World::reserve/reserveAdditional`,
  `console_detail::arg/parseInt/parseNum/q/jn`, `console_cmd::okText/fail`.
- `world_builder_editor.hpp` (namespace `editor::wb`): `console_cmd::Result build(Editor&, const Config&)`, `Result clear(Editor&)`,
  `Result rebuild(Editor&, std::optional<uint32_t> seed)`, `Result stats(const Editor&)`, `Result lockStatics(Editor&, bool)`.
  Conversao `WbMesh -> tool::Mesh` (pos/normal em `Vec3`, uv/idx copiados).
- `world_builder_cmds.hpp`: `inline void registerWorldBuilderCommands(console_cmd::Registry&, Editor&)` com os 5 comandos, grupo `"wb"`,
  `Arg` na ordem de 4.7; perm: `wb.stats` Read, demais Edit.
- `console_commands.hpp`: `#include "world_builder_cmds.hpp"` e uma chamada no fim de `ConsoleHost::registerCommands()`.
- Aceite: nenhum comando deixa a cena parcialmente montada (toda falha acontece antes do passo 5 de 4.7); tempos `genMs`/`spawnMs` por `steady_clock`.
- Paralelo: com T4. Depende de T3 e T5. Tamanho: ~250 linhas.

### T7 - Grupos recolhidos por padrao (`hierarchy_model.hpp`, `tests/test_hierarchy_model.cpp`, `main.cpp`)
- `hierarchy_model.hpp`: `Item::startCollapsed` (padrao false); membro `std::unordered_set<Id> opened_`.
  Em `rebuild`: no com filhos expandido = `startCollapsed ? opened_.count(id) : !collapsed_.count(id)`.
  Em `afterTreeChange`: atualizar `opened_` para itens `startCollapsed` e `collapsed_` para os demais (consultar o item via `index_`).
- `tests/test_hierarchy_model.cpp`: caso novo - item `startCollapsed` nasce recolhido; `Toggle` abre; `Sync` com a mesma lista mantem aberto;
  item comum continua nascendo aberto.
- `main.cpp` (`hierarchySource`, laco `eachEntity`): `item.startCollapsed = w.has<ed_::WbTransient>(e) && !w.has<ed_::MeshRenderer>(e) && w.alive(par);`
  (raiz aberta, grupos recolhidos: R72). Conferir o alias `ed_` usado no arquivo.
- Paralelo: com T2 e T5 (T7 depende de T5 so para o nome `WbTransient`; se rodar antes, usar o nome fixado aqui).
- Tamanho: ~30 linhas.

### T8 - Bloco de selftest (`selftest.hpp`)
- Chamar `editor::wb::build/clear/...` direto (sem `ConsoleHost`), num bloco novo antes de `selfTestExtra()` (linha ~4860).
- Checagens: build small seed 42 ok; contagem de `WbTransient` == `counts.total`; toda entidade WB chega a `wbRoot` por `Parent` em <= 8 passos (R18/R23);
  filhos diretos da raiz == 2 (R19); `captureState()` antes e depois do build iguais (R71) e `saveAllEntities` sem WB (R73);
  build de novo com a mesma seed: mesma contagem e mesmo hash (R52/R01); objeto do usuario com `PhysicsComp` (forca snapshot) ->
  `startPlay()` / `stopPlay()` -> `wbRoot` vivo e contagem igual (R74 parcial); undo de um passo do usuario -> cidade intacta;
  objeto do usuario reparentado num grupo WB sobrevive ao `clear` e fica sem pai (3.2); `ed.destroy(wbRoot)` na mao e depois `clear` ok (R76 parcial);
  `lockStatics(true)` poe `Locked` em todos os WB com malha (R78); `clear` deixa 0 `WbTransient` e `wbMeshes` vazio.
- Paralelo: nao (depende de T6). Tamanho: ~70 linhas.

### T9 - Revisao, build unica e verificacao (Opus)
1. Revisar os diffs de T1-T8 contra este documento (sem tocar no codigo; achados voltam como tarefa).
2. Conferir que o exe do editor esta em Release antes de medir (memoria do projeto). Build unica: `--parallel 3`, `CL_MPCount=2`, editor fechado.
3. `ctest`: `Editor.WorldBuilder`, `Editor.HierarchyModel`, `editor_selftest`.
4. Editor com janela, `--console-server` + `console_client.py`: `wb.build preset=medium seed=42`, `cull.stats`, `perf.snapshot` (com e sem RT),
   `wb.stats`, `wb.lock_statics on`, `wb.rebuild 7`, `wb.clear`, RAM/VRAM antes e depois; `wb.build blocks=32x32` sem `force` deve recusar.

---

## 7. Mapa regra -> tarefa -> teste

Legenda de teste: U = `Editor.WorldBuilder` (T4), S = selftest (T8), H = `Editor.HierarchyModel` (T7), C = console visivel (T9).

| Regra | Estado no lote | Tarefa | Teste |
|---|---|---|---|
| R01 | sim | T1, T3 | U1, S |
| R02 | sim | T3 | U2 |
| R03 | parcial: Plane 0,00 / asfalto 0,01; calcada adiada (Q-232) | T2, T3 | U5 (y dos vertices), C |
| R04, R05, R06, R07 | sim | T3 | U3 |
| R08, R09 | sim (pads como dados) | T3 | U4 |
| R10, R14, R17 | sim | T2 | U5 |
| R11, R85 | sim | T2 | U6 |
| R12, R13 | sim | T2, T3 | U7 |
| R15 | sim | T2, T3 | U8 |
| R16 | parcial: conexo no grafo de nos; SCC de pistas dirigidas na Q-226 | T3 | U9 |
| R18, R19, R20, R21, R22, R23 | sim | T3, T6 | U10, S |
| R47, R50 | verificacao: caminho do Entity Manager | - | C (`cull.stats`) |
| R52 | sim | T6 | S |
| R53 | parcial: contagens, tempos, hash; draw calls/FPS via `cull.stats`/`perf.snapshot` | T6 | C |
| R69 | sim pelo motor (`tool::Entity` geracional) | - | - |
| R71 | sim | T5 | S |
| R72 | sim | T7 | H, C |
| R73 | parcial: nao salva; `wb.bake` adiado (Q-229: malha 11 nao e serializavel) | T5 | S |
| R74 | parcial: estaticos sobrevivem ao Stop; comandos recusados em Play | T5, T6 | S |
| R76 | parcial: apagar na mao nao quebra; tokens/pads na Q-229 | T6 | S |
| R77 | sim | T3 | U11 |
| R78 | sim | T6 | S |
| R79 | sim (0 materiais, cor por instancia) | T3, T6 | C |
| R87 | parcial: painel + canal externo pelo mesmo registro; `bench_cli` na Q-228 | T6 | C |
| R95 | parcial: flags do console; JSON na Q-228 | T1 | U12 |
| R97 | parcial: `wb_schema_version` em `wb.build`/`wb.stats` | T6 | C |
| R98, R99 | sim | T1, T6 | U12, C |
| R100 | parcial: Bezier, nao-sobreposicao, conectividade, lotes de 256; protocolo 10 s e pads exclusivos na Q-226/Q-227 | T4 | U |

Adiadas (motivo):

| Q | Conteudo | Regras | Motivo |
|---|---|---|---|
| Q-226 | Fase 2a - nucleo puro: LaneGraph (2 pistas por segmento + arcos internos), SCC (Tarjan), IDM, sorteio de paciencia (Box-Muller proprio sobre PCG32), arbitro com token, testes U | R16 (dirigido), R31-R39, R56, R59, R60, R93; parte de R100 | Pode comecar ja; sem gancho no laco |
| Q-227 | Fase 2b - integracao: tick por quadro em `main.cpp`, dt clampado, spatial hash, snapshot proprio de IA no Play, carros como entidades em lotes de 256, R48 medido | R33, R48, R51, R63-R66, R74 (completo), R91, R92 | Precisa de gancho no laco, medicao de RT/sombra com objetos em movimento |
| Q-228 | Fase 4 - `wb.bench` sobre `perf.bench`, zonas `WB_*` no fim do enum `Zone`, `wb.stress_ramp`, `wb.heatmap`, selftest de 600 ticks, auditoria de RAM/VRAM, `--sliced`, config JSON, `bench_cli` | R53, R54, R55, R70, R86, R87, R88, R89, R90, R94, R95, R97 | Depende de agentes rodando |
| Q-229 | Editor: `wb.bake` (exportar malhas 11 como asset), Inspector de IA, liberar tokens/pads no destroy, `WbTransient` na copia do duplicar | R73, R75, R76 | Depende de Fase 2/3 e de formato de malha em disco |
| Q-230 | Fase 3 - NavGrid, HPA*/flow field, ORCA, FSM de pedestre; voadores, `RooftopPadRegistry` | R24-R30, R40-R46, R57, R58, R61, R62 | Depende de Q-227 |
| Q-231 | Render: flag de oclusor por entidade no motor, 5 camadas (com consentimento, Q4), LOD/proxy de agente, sombra por distancia, motion vectors de agentes | R80, R81, R82, R83, R84 | Mudanca no motor ou na config do projeto |
| Q-232 | Calcadas elevadas (+0,06) e faixas de pedestre como malha | R03 (completo) | Q3 sem resposta; sem uso antes da Fase 3 |
| - | Regras de job system e telemetria | R49, R64-R68 | Sem sistema por quadro neste lote; R49 e cumprido por omissao (estatico nao tem sistema) |

---

## 8. Riscos

**Memoria (16 GB RAM, 8 GB VRAM).** Estimativa de pior caso deste lote (so estaticos):

| Preset | Entidades WB | RAM ECS (~350 B/ent.) | Malhas de rua (CPU ~ GPU) | Snapshot de undo/Play |
|---|---|---|---|---|
| small | ~580 | ~0,2 MB | 65 malhas, ~0,4 MB | 0 (filtrado) |
| medium | ~2.300 | ~0,8 MB | 225 malhas, ~1,4 MB | 0 |
| stress | ~5.100 | ~1,8 MB | 481 malhas, ~3 MB | 0 |

(Por bloco: 1 bloco + 1 Plane + 2 grupos + ~19 predios + ~9 props = ~32; mais ruas, intersecoes e ~6 grupos.)
Sem o filtro de 3.2, o mesmo stress custaria ~4-5 MB de JSON por interacao e no Play. Risco real de memoria neste lote: baixo.
Risco de **tempo**: cada malha de rua e uma BLAS distinta no RT; stress = 481 builds de BLAS no primeiro quadro com RT ligado.
Medir em T9 (`perf.snapshot` com `rt` on/off, contador `blasBuilds`). Se o pico incomodar, a correcao na raiz e juntar as fitas por
ladrilho de 4x4 blocos (uma malha por ladrilho; entidades `Road_Bez_*` continuam como registro) - nova tarefa, nao remendo.

**Threads.** Tudo na thread principal (D21). O nucleo puro nao tem estado global; `MeshStringPool` (mutex) nao e usado pelo WB
(`materialId = 0`, sem modelo). Nada roda em `parallelFor` neste lote.

**Undo.** Coberto em 3.2. Ponto fragil: qualquer novo chamador de `saveAllEntities` herda o filtro (desejado) - registrar isso
no comentario da funcao.

**Play.** Estaticos sobrevivem ao Stop porque `restoreState` preserva `WbTransient`. Comandos `wb.build/clear/rebuild` sao recusados
em Play para nao misturar a cidade com o snapshot. A Fase 2 precisa de snapshot proprio (Q-227).

**R48 (sem alocacao por quadro).** Nao se aplica a este lote (nenhum sistema por quadro). Para a Q-227: `World::each` usa `ScratchLease`
(reusa capacidade; pode alocar so no primeiro crescimento), `std::function` no console nao entra no laco; exigir contador de
alocacoes no teste (operador `new` instrumentado no exe de teste) em vez de confiar em leitura de codigo.

**Editor.** (a) Inspector: o dropdown de forma tem 10 itens; `shape = 11` pode aparecer como item invalido -> conferir em T9 e, se
quebrar, tratar como bug do Inspector (forma fora da lista mostra "Custom" somente leitura). (b) Hierarquia > 512 entidades ja e
limitada a 4 Hz (`main.cpp`); `wb.build` gera uma reconstrucao. (c) Duplicar objeto WB (3.2).

**Ambiente.** Exe do editor precisa estar em Release na medicao; uma build so; sem editor aberto durante a build.

---

## 9. Painel de metas adaptativas do ciclo

| Meta | Alvo | Como medir | Resultado |
|---|---|---|---|
| Regras da Fase 1 cobertas por teste automatico | >= 30 regras com teste U/S/H | tabela da secao 7 | pendente (T9) |
| `Editor.WorldBuilder` | passa, < 2 s, sem GPU | ctest | pendente |
| `wb.build medium` (geracao + spawn) | < 300 ms no PC de dev | `genMs + spawnMs` | pendente |
| Undo depois do build | 0 passos criados; `captureState` identico | selftest | pendente |
| RAM apos `wb.clear` | volta a +- 1% do valor antes do build (estaticos) | `profiler.stats`/RAM do processo | pendente |
| Primeiro quadro com RT apos `wb.build stress` | registrar (base para decidir ladrilhos) | `perf.snapshot` | pendente |

Recalibragem: se `medium` passar de 300 ms, o gargalo provavel e `ed.make` por entidade (3 `add` + `snprintf`) - medir antes de propor
`--sliced`. Se todas as metas passarem, a proxima meta sobe: Q-226 com o protocolo de 10 s provado em teste puro antes de qualquer gancho no laco.
