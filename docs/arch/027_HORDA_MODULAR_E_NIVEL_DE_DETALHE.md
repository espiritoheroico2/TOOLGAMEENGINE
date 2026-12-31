# 027. Horda modular e nível de detalhe (400 zumbis, FPS sem cortar o que o jogador vê)

**Aberto em:** 31/12/2026. **Autor:** Architech (`arch`). **Situação:** plano de arquitetura, sem código, sem build.
**Pedido do João (resumo):** máximo de desempenho com o máximo de zumbis; cada componente de entidade modular; zumbi longe sem som e com qualidade menor; otimizações já planejadas nos documentos executadas antes da próxima build.

**Medido por quem coordena (não por mim):** Vulkan, Release, RX 6500 XT, Xeon 10 núcleos. 400 zumbis = ~10 mil objetos (25 peças, script, cápsula, ragdoll de 11 corpos, som). 17 a 22 FPS, CPU 45 a 57 ms. Sem ragdoll: 35 FPS, CPU 28 ms. Ragdoll "Simplified" (7 corpos): 19 a 24 FPS. Amostragem: `RagdollController::Struck` 39% (já corrigido no código, não medido de novo); Newtoon `Simulate` 13%; `buildSunAccel` 13%; `updateFx` + `beginWorldMatFrame` 8%; scripts 6% (`findByName` 3,5%); `collectPointCasters` 2%; `emSyncScene` 2%.

**Limite:** li código em `apps/editor/`, `engine/` e `third_party/Newtoon/`. Não compilei, não rodei o jogo, não abri o editor. Números sem medição nesta sessão são estimativa e estão marcados.

---

## 1. Resposta curta

- **Falta um nível de importância por entidade, calculado uma vez por quadro.** Hoje cada sistema decide sozinho por conta própria (Newtoon pelo raio de simulação, o Entity Manager pelo tamanho na tela). Nenhum componente de script, som, ragdoll ou sombra sabe se o zumbi está perto.
- **Já existem peças boas, mas dispersas:** `simRadius` (`apps/editor/play_runtime.hpp:256`), `SimulationLodConfig` no Newtoon (`newtoon_types.hpp:436`, **desligado e sem nenhum uso em `apps/` ou `engine/`**), LOD por tamanho na tela na GPU (`assets/shaders/hlsl/entity_cull.hlsl:11`) e a cadeia de LOD do Entity Manager (`entity_manager.hpp:48`). Elas não se falam.
- **O gargalo de pico no Vulkan é a reconstrução do TLAS do sol** (`buildSunAccel`), disparada pelo `contentSerial` que sobe a cada quadro em que zumbis se movem (`gpu_scene.hpp:144-148`). É o item de maior ganho que não depende de física.
- **Ragdoll e script são o custo de CPU.** Ragdoll só deve existir de corpos perto; script de longe roda em taxa reduzida.
- **Uma única build** deve levar lotes pequenos com teste que falha antes. A ordem está na seção 4.

---

## 2. Desenho da horda modular

### 2.1 Nível de importância (um só, um dono)

| Nível | Critério (distância à câmera principal, com histerese de 10%) | Quem decide |
|---|---|---|
| **Perto** | até 25 m (valor inicial, a medir) | todo componente faz a versão completa |
| **Médio** | 25 a 60 m | ragdoll em 7 corpos; script a cada 2 quadros; som ativo |
| **Longe** | 60 a 150 m | sem ragdoll (pose); script a cada 8 quadros; som silenciado; sombra fora |
| **Fora** | além de 150 m ou fora do frustum | só a malha agregada (seção 3) |

- **Dono do dado:** novo `ImportanceComp` (1 byte: nível + distância²) em `engine/ecs/` ou `engine/scene/` (biblioteca dona). O editor só lê. Não entra em `components.hpp` (1.200 linhas exatas no `editor_state.hpp`, não pode crescer).
- **Dono da execução:** um sistema `ImportanceSystem` na engine, chamado uma vez por quadro antes de scripts, física e render. Produz o nível; não faz trabalho de componente.
- **Consumidores:** cada componente lê o nível e decide sozinho o que faz. Nenhum componente calcula distância por conta própria. Isso evita o que já acontece hoje (cada sistema com seu raio).
- **Opção por componente e chave global:** `ImportanceComp` tem máscara de "quem reage" (física, ragdoll, script, som, sombra, RT, malha). A chave global `Settings > Performance > Horde LOD` desliga tudo e volta ao comportamento atual. Essa chave precisa existir para medir A/B.

### 2.2 Como cada componente decide por nível

| Componente | Dono | Perto | Médio | Longe | Fora |
|---|---|---|---|---|---|
| Física (corpo) | Newtoon | simulação total | taxa reduzida (`SimulationLodConfig`) | dormindo ou congelado | removido do broadphase |
| Ragdoll | Newtoon (`RagdollController`) + editor | 11 corpos | 7 corpos | só pose, sem corpos | pose congelada |
| Script/IA | `editor_scripts.cpp:318` (chamada por instância) | todo quadro | a cada 2 quadros | a cada 8 quadros | parado |
| Som | `AudioSource` (`components.hpp:526`) + mixer | ativo | ativo, volume reduzido | silenciado | parado |
| Animação | `joinAnimation` (`play_animation.cpp:64`) | cheia | a cada 2 quadros | pose fixa | pose fixa |
| Sombra | `GpuRenderer` (sol e pontual) | entra | entra só no sol | fora | fora |
| RT (TLAS) | `buildSunAccel` (`gpu_renderer_rt_accel.cpp:450`) | entra | entra | fora | fora |
| Malha | Entity Manager (LOD GPU) | LOD0 | LOD1 | LOD2 | agregada (seção 3) |

### 2.3 Newtoon e Entity Manager: como entram sem duplicar

- **Newtoon:** `simRadius` do editor (`editor_play.cpp:428-429`) desliga corpos dinâmicos fora do raio por busca paralela (`play_runtime.hpp:256`, histerese 0,9). `SimulationLodConfig` faz a mesma coisa por distância, com taxa reduzida, e tem código para juntas (`newtoon_world_joints.hpp:122,159-171`). **Decisão proposta:** o nível de importância passa a ser a **única fonte**. `simRadius` vira o raio de "fora" e `SimulationLodConfig` recebe `fullRadius`/`reducedRadius` do nível, sem campo novo. Ligar `simLod.enabled` hoje mudaria física sem teste (ver seção 3, item F3).
- **Entity Manager:** o LOD que ele escolhe é por tamanho na tela (`entity_cull.hlsl:11`). Isso continua valendo para malha. Não usar distância para malha (duplicaria o critério). O nível de importância entra só para decidir **quais** instâncias existem no buffer (fora = agregada).

### 2.4 Diagrama (estado alvo)

```mermaid
flowchart LR
  CAM["Camera principal"] --> IMP["ImportanceSystem<br/>1 vez por quadro<br/>(engine/)"]
  IMP -->|"ImportanceComp"| PHY["Newtoon<br/>simRadius + SimLod"]
  IMP --> RAG["Ragdoll<br/>11 / 7 / pose"]
  IMP --> SCR["Scripts<br/>taxa por nivel"]
  IMP --> SND["Som<br/>ativo / silencio"]
  IMP --> SHD["Sombra e TLAS<br/>entra / sai"]
  IMP --> EM["Entity Manager<br/>instancias e agregada"]
  EM --> GPU["LOD GPU<br/>por tela (entity_cull)"]
```

**Pergunta aberta (João decide):** a partir de que distância o zumbi deixa de ser "entidade" e vira só parte da malha agregada (seção 3)? Sugestão: 150 m, a medir.

---

## 3. "Renderizados juntos": o que existe e o que falta

**Já existe (`engine/render/include/tool/render/entity_manager.hpp`):**
- Malha combinada com cadeia de LOD (LOD0 + 3 simplificados, `kEmMaxLods = 4`, linha 48). Os LODs são gerados em segundo plano (`em_sync.cpp:205`).
- Instâncias numa cena persistente, com culling e escolha de LOD na GPU (`entity_cull.hlsl:1-22`), um draw indireto por LOD.
- Proxies sem entidade ECS, tier `CrowdMass` (`ecs_test.cpp:434-470`, `editor_state.hpp:651`). Hoje é código de teste do editor, não da biblioteca.

**Falta:**
- Cada zumbi tem **25 peças = 25 instâncias**. `emSyncScene` registra cada peça (`em_sync.cpp:440-446`, `extraSpecs`). Longe, o zumbi deveria ser **1 malha unida** (1 instância de 25 peças), ou seja, 400 instâncias em vez de 10 mil.
- A junção de malha (processo 114, `docs/processos/114_TRANSFORM_DE_FILHOS_E_MESH_JOIN.md`) está aprovada no plano. **Não há código** (`git grep` por `MeshJoin`/`mesh join` em `apps/` e `engine/` não acha nada).
- Regra de aceitação do 114: triângulos iguais com e sem junção; o zumbi que vira corpo no Play sai da junção (`physics_ragdoll.cpp:317-319`, ponto 5 do plano).
- **Proposta:** a agregada é a mesma junção, mas feita pelo Entity Manager, por zumbi, quando o nível for "fora". Ao voltar a "perto", o zumbi volta às 25 instâncias. Não há malha nova: reusa a cadeia de LOD e as faixas de `EmMeshLod`.

---

## 4. Tabela das otimizações já planejadas (estado real no código)

Legenda de ganho para a horda: **alto** (muda o pico de quadro ou o número de objetos), **médio** (reduz custo de CPU por zumbi), **baixo** (só custo de criação ou de RAM). Risco e custo são de quem executa.

| # | Item (fonte) | Arquivo:linha conferido | Estado real | Ganho para a horda | Risco | Custo |
|---|---|---|---|---|---|---|
| 1 | TLAS do sol refeito por quadro (medido 13%) | `gpu_renderer_rt_accel.cpp:472-478`; `gpu_scene.hpp:144-148` | `contentSerial` sobe com qualquer escrita de transformação; invalida o cache do TLAS. **Causa provável, não medida nesta sessão** | **alto** (pico de 13%) | médio: sombra por raio precisa dar imagem igual (diferença 0 com câmera parada) | médio |
| 2 | BUG-445: `syncDxrEmitters` varre todos os objetos por quadro (5 ms com 10 mil) | `editor_render_scene.cpp:446`, chamado em `:781` | **Conserto escrito, não provado.** Último autoteste: 6 falhas, todas do teste novo; "falta compilar" (`processos/121:148-149`) | **alto** se GI DXR estiver ligado | baixo | baixo |
| 3 | Ragdoll por nível (11 / 7 / pose) | `physics_ragdoll.cpp:546-556`; `newtoon_ragdoll.hpp:120` | `Struck` já recebe só os eventos do boneco (corrigido, não medido de novo). Nível de detalhe do ragdoll **não existe** | **alto** (ragdoll era 39% + 13% de `Simulate`) | médio: queda de boneco deve continuar igual perto | médio |
| 4 | Newtoon `SimulationLodConfig` (taxa por distância) | `newtoon_types.hpp:436-445`; `newtoon_world_step.hpp:181,444-482` | Código existe, **desligado (`enabled = false`) e nunca ligado em `apps/` ou `engine/`** (`git grep simLod`) | médio | **alto**: muda física sem teste de cena; juntas (`newtoon_world_joints.hpp:122`) | médio |
| 5 | `simRadius` como raio único (seção 2.3) | `editor_play.cpp:428-429`; `play_runtime.hpp:256` | Existe e funciona para corpo dinâmico. Não é o nível de importância | médio (usar como "fora") | baixo | baixo |
| 6 | Script por nível (taxa) | `editor_scripts.cpp:318` (`scriptCall` para toda instância, todo quadro) | Sem nível. Cada zumbi roda script por quadro | médio (scripts 6%) | médio: IA com timer precisa ver o `dt` acumulado | baixo |
| 7 | `findByName` (3,5%) | `scene_logic.cpp:144-146`; `script_targets.hpp:68` | Já usa índice por nome (`nameIndex`). **O 3,5% não é explicado pelo código lido** | baixo até medir | baixo | baixo |
| 8 | Atualização de matriz do mundo (8% com `updateFx`) | `editor_hier.cpp:173-190` | Caminho incremental por época existe. Zumbi que anda muda `Transform` todo quadro e pega o caminho incremental | médio: some quando a horda vira agregada | baixo | baixo |
| 9 | Partículas (`updateFx`) por zumbi | `fx_particles.cpp:39,102,171`; `editor_main_events.hpp:631` | Não sei se o zumbi tem efeito. **Não verificado** | a medir | baixo | baixo |
| 10 | Som por distância | `components.hpp:526` (`minDistance`/`maxDistance`); `play_sound.cpp`; `engine/audio/src/audio.cpp:28-29` | Só atenuação do mixer. **Nenhum corte por distância** no Play | médio (som só se tiver muitas fontes; a medir) | baixo | baixo |
| 11 | Junção de malha de longe (processo 114) | seção 3 | Plano aprovado (Juiz, 30/12). **Sem código** | **alto** (10 mil para 400 instâncias) | alto: deformação, ragdoll, RT e sombra | alto |
| 12 | Nome único de cópia O(N×k) (DESCOBERTAS 31/12, processo 025 E1) | `object_factory.cpp:156-159` (`names.take`); `object_factory.hpp:29` | **Já corrigido no código: `NameIndex` lê os nomes uma vez.** O registro no DESCOBERTAS está desatualizado (ver seção 7) | baixo (só criação) | baixo | baixo |
| 13 | Script relido do disco por cópia (DESCOBERTAS, 025 E2) | `editor_scripts.cpp:27-41` (`scriptEntryFor`) | Aberto (não reconferi o trecho de cache nesta sessão) | baixo (criação) | baixo | baixo |
| 14 | Teto de criação por quadro (DESCOBERTAS, 025 E5) | `editor_scripts.cpp:323` (`spawnCopy`) | Aberto, sem teto | baixo (pico de criação) | baixo | baixo |
| 15 | IA grava `Transform` de todos os agentes (DESCOBERTAS, plano 021 IA1) | `apps/editor/wb_ai_runtime.hpp:18-23` | Aberto, não medido | médio (se zumbi usa `engine/ai`) | médio | médio |
| 16 | Sombra com LOD que depende da câmera (processo 122, item 7) | `editor_hier.cpp:349` | Limite conhecido; só vale com EM | médio (sombra) | médio | médio |
| 17 | `kMaxFramesInFlight` / p99 (BUG-385) | `diligent_device_internal.hpp:135` | Não é da horda (ritmo do quadro, não carga) | nenhum para a horda | **proibido** remover `Flush()` (TOOL-E150) | — |
| 18 | RAM Vulkan (BUG-386), 2º quadro de abertura (BUG-387) | `rhi.hpp:424`; `scenes_spriteui.hpp:112` | Não é da horda | nenhum | — | — |
| 19 | Drag para Hierarchy (BUG-443) | `processos/121` | Correção de crash, não de desempenho | nenhum | — | — |
| 20 | `SimLod` e atlas de sombras só em teste (`CONFORMIDADE_LEIS` 39, plano 14:322) | — | Decisão do plano 14 pendente | depende do item 4 | — | — |
| 21 | Shadow Atlas virtual (DESCOBERTAS L-03) | `gpu_renderer_end_passes.cpp:104` | Sombra de luz pontual fixa em 4 | baixo para a horda | médio | alto |
| 22 | Culling de sombra por luz (`collectPointCasters`, 2%) | `editor_render_helpers.cpp:162-199` | Não medido com a horda | baixo (2%) | baixo | baixo |

**Não ajudam a horda:** 17, 18, 19, 21 (fora do pico de zumbi) e 22 (2%).

---

## 5. Ordem de execução para UMA build

Regras: cada lote tem o teste que falha antes (com a horda isolada em cópia, fora do repositório, ou no `selftest`). Um escritor por arquivo. Medir antes e depois (lei 74). Nenhum arquivo novo passa de 1.200 linhas. **`editor_state.hpp` tem 1.200 linhas e não cresce**: estado novo vai em arquivo próprio.

| Lote | O que faz | Arquivos (cada um só num lote) | Teste que falha antes | Medição |
|---|---|---|---|---|
| **L0** | Medir o estado atual (sem código): 400 zumbis com e sem ragdoll, com e sem RT do sol, com e sem script | nenhum (só leitura e console) | — | FPS, CPU por zona, contagem de rebuild do TLAS (`console_commands_perf.hpp:47`, `tlasBuildSah`/`tlasBuildStruct`) |
| **L1** | Provar BUG-445 (conserto escrito) e corrigir as 6 falhas do autoteste | `editor_render_scene.cpp` (ou arquivo novo para `syncDxrEmitters`) | o autoteste de 445 já falha em 6 pontos | mesmo L0 com GI DXR |
| **L2** | Separar mudança de transformação de mudança de conteúdo no TLAS: transformação só faz refit | `gpu_scene.hpp`, `gpu_renderer_rt_accel.cpp` | novo teste: 60 quadros com zumbis andando e câmera parada, sombra com diferença 0, e contagem de rebuild = 0 | `buildSunAccel` em ms |
| **L3** | Criar `ImportanceComp` e `ImportanceSystem` na biblioteca dona, sem consumidores ainda | `engine/ecs/` (arquivo novo) | teste de níveis e histerese (quadro a quadro) | custo do sistema (deve ser < 0,1 ms com 10 mil) |
| **L4** | Ragdoll por nível (11 / 7 / pose) | `physics_ragdoll.cpp` (589 linhas), `play_runtime.hpp` (394) | selftest de ragdoll: queda perto igual à atual; longe não cria corpos | CPU de `Simulate` e `Struck` |
| **L5** | Script por nível (taxa) | `editor_scripts.cpp` (526) | IA com timer: contagem de chamadas por nível | CPU de `scriptCall` |
| **L6** | Som: silenciar por nível | `play_sound.cpp`, `editor_play_lifecycle.cpp` | teste: fonte longe não toca e volta ao chegar | número de fontes ativas |
| **L7** | Newtoon `SimLod` ligado pelo nível (decisão do plano 14 antes) | `third_party/Newtoon` (biblioteca dona), `editor_play.cpp` (429) | teste de juntas em taxa reduzida (`newtoon_world_joints.hpp`) | CPU de `Simulate` |
| **L8** | Criação: NameIndex já existe; falta script por leitura única (025 E2) e teto por quadro (025 E5) | `editor_scripts.cpp`, `object_factory.cpp` | teste de carga de 400 cópias: tempo de criação e aviso `TOOL-xxx` | tempo de criação |
| **L9 (plano)** | Junção de malha de longe (processo 114 e seção 3) | `em_sync.cpp` (998), arquivo novo para a agregada | triângulos iguais com e sem junção (regra do 114) | draw calls, instâncias |

- **Build única:** L1 a L6 e L8 num lote só (Release, `--parallel 5`, editor fechado). L7 e L9 **não** entram nessa build: L7 precisa de decisão do plano 14 e L9 precisa do Juiz e de testes de deformação.
- **Antes de começar:** Juiz julga o nível de importância (seção 2) e o Flow não entra (não é sintaxe).

---

## 6. Plano de documentação

- `docs/arch/DESCOBERTAS.md`: corrigir o registro de 31/12 sobre nome único (já corrigido por `NameIndex`) e registrar: `SimulationLodConfig` nunca ligado; causa provável do TLAS por `contentSerial`.
- `docs/arch/LIVRO_DO_ARCH.md`: uma linha para este documento.
- `docs/processos/025`, `114` e `121`: atualizar só o que mudar no código (não criar processo novo sem Juiz).
- BOOK e README: nada até haver build com medição.

---

## 7. O que não verifiquei

- **Não compilei, não rodei, não abri o editor.** Nenhum número de FPS é meu.
- **Causa do TLAS (item 1):** li o caminho de `contentSerial` (`gpu_scene.hpp:144-148`) e o cache (`gpu_renderer_rt_accel.cpp:472-478`). Não provei que é o zumbi que o invalida, nem o tamanho do ganho. Precisa de L0.
- **`findByName` 3,5%:** o código tem índice (`script_targets.hpp:68`). Não sei de onde vem o 3,5% sem perfil de chamadas.
- **Efeitos de partícula e IA dos zumbis:** não li a cena FPS nem o script `Horda` (estão fora do repositório). Itens 9 e 15 são hipótese.
- **Som:** não medi o custo do mixer com muitas fontes.
- **DESCOBERTAS 31/12 (nome único):** o registro diz "aberto", o código tem `NameIndex`. Conferi a linha 156-159 de `object_factory.cpp`, mas não rodei a cópia para medir o tempo.
- **Limite de 1.200 linhas:** conferi só `editor_state.hpp` (1.200) e os arquivos da seção 5; os outros números são do `wc -l` desta sessão.
- **Shadow Atlas (item 21) e `collectPointCasters` (item 22):** não medi com horda.
- **Nível de distância 25/60/150 m:** valores iniciais, sem medição.
