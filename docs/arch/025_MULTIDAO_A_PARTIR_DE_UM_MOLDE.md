# 025. Multidao a partir de um molde (400 zumbis sem poluir o Hierarchy)

**Aberto em:** 31/12/2026. **Autor:** Architech (`arch`). **Situação:** plano de arquitetura, sem código, sem build.
**Pedido do João (literal):** "porque deve ter tantas estancias para os zumbis, porque não ter 1 só, avisa o entity manager e ele gerar as copias sem precisar poluir o hierarchy, ele conseguiria arrumar isso e deixar mais otimizado ?"

**Limite desta análise:** li o código do editor e da engine citado abaixo. Não compilei, não rodei o jogo, não abri o editor. A cena FPS e o script `Horda` ficam fora do repositório (não os li). Todo número sem `arquivo:linha` de medição é **estimativa**.

---

## 1. Resposta curta

- **Sim, a ideia está certa:** um molde (1 objeto de cena, com 25 peças) e N cópias leves geradas pelo sistema. O objeto gravado não precisa existir 400 vezes.
- **O caminho de hoje já copia o molde no Play** (`Editor::spawnCopy`, `apps/editor/editor_scripts.cpp:323`). O que está errado não é a ideia de copiar: é o custo de cada cópia completa (25 entidades, nomes únicos em O(N), script relido do disco, corpo físico, animação) e o fato de as cópias entrarem no Hierarchy.
- **A engine já tem metade do caminho:** o Entity Manager cria proxies de render sem entidade ECS (`Tier::CrowdMass`, `apps/editor/ecs_test.cpp:444-470`). Falta o que o zumbi precisa e a multidão não tem: esqueleto, ragdoll, script por instância e a troca entre "agente leve" e "objeto completo".
- **Recomendação:** um componente de dados novo, `CrowdComp` (ou `SpawnerComp` ampliado, sem duplicar), guardado na biblioteca dona (`engine/`), com um dono de execução (`Crowd` no `engine/render` ao lado do `EntityManager`) e nível de detalhe em duas faixas: **perto/atingido = cópia completa**, **longe = proxy leve**. A ordem das etapas está na seção 8.

---

## 2. A corda: do molde até o pixel (caminho de hoje)

Fonte: a cena gravada com 400 zumbis. Fim: o pixel na tela e o custo de CPU por quadro.

```mermaid
flowchart LR
  A["Cena gravada<br/>400 x 25 objetos<br/>(10.000 de 10.214)"] --> B["Script Horda<br/>Instantiate / spawn"]
  B --> C["applySingleScriptCmd<br/>editor_scripts.cpp:488"]
  C --> D["spawnCopy<br/>editor_scripts.cpp:323"]
  D --> E["ObjectFactory::duplicate<br/>object_factory.cpp:141"]
  E --> F["cloneEntity x 25<br/>(scene_components.hpp:44)"]
  F --> G["uniqueEntityName x 25<br/>object_factory.hpp:29<br/>O(N) por candidato"]
  E --> H["cloneScript<br/>le o .tool.cpp do disco"]
  D --> I["joinAnimation<br/>play_animation.cpp:64"]
  D --> J["syncPlayBodies<br/>play_body_active.cpp:59"]
  J --> K["joinPhysics / addBodies2D<br/>physics_links.cpp:119"]
  D --> L["scriptHost.add<br/>script_host.hpp:183"]
  L --> M["scriptEntryFor<br/>readScript do disco<br/>editor_scripts.cpp:27-41"]
  D --> N["onCreated<br/>scene_logic.cpp:312"]
  F --> O["Hierarchy<br/>1 linha por objeto"]
  F --> P["em_sync: registerMesh + add<br/>em_sync.cpp:440-494"]
  P --> Q["Entity Manager GPU<br/>proxy por malha"]
  Q --> R["Cull / LOD / MultiDraw<br/>pixel"]
```

### 2.1 Passo a passo com prova

| Passo | Onde (arquivo:linha) | O que faz hoje | Custo por cópia (hipótese a medir) |
|---|---|---|---|
| Pedido do script | `editor_scripts.cpp:488` | `Instantiate` chama `spawnCopy(nome, novoNome, pos, dono)` | baixo |
| Molde com projétil | `editor_scripts.cpp:325` | se tem `ProjectileComp`, dispara e não copia | n/a aos zumbis |
| Duplicação com filhos | `object_factory.cpp:141-168` | `collectSubtree`, `cloneEntity` para as 25 peças | 25 entidades + 25 nomes |
| Nome único | `object_factory.cpp:156-159` + `object_factory.hpp:29-50` | `uniqueEntityName` percorre **todas** as entidades vivas (`w.eachAlive`) para cada candidato `Nome(k)` | **O(N x k) por peça**; ver 2.2 |
| Script | `object_factory.cpp:161` (`cloneScript`) e `editor_scripts.cpp:27-41` | a cópia relê o arquivo de script do disco (`readScript`) e aplica `ScriptVars` | leitura de arquivo por cópia |
| Hierarquia de pais | `object_factory.cpp:163-170` | `setParent` por peça | baixo |
| Animação | `editor_scripts.cpp:337` → `play_animation.cpp:64` | junta a cópia ao sistema de animação do Play | por peça animada |
| Corpo físico | `editor_scripts.cpp:338` → `play_body_active.cpp:59-75` | `syncPlayBodies` monta corpos novos; ragdoll fica para `physics_links` | ragdoll e colisores por cópia |
| Registro de script | `editor_scripts.cpp:341-344` → `script_host.hpp:183` | cada cópia vira uma instância própria na lista do `ScriptHost` | 1 chamada por instância por quadro (`editor_scripts.cpp:318`) |
| Evento de criação | `editor_scripts.cpp:340` → `scene_logic.cpp:312` | empilha `Create:` no fluxo Narrative | baixo |
| Hierarchy | `editor_workspace_hierarchy.cpp:149` | `WbTransient` só recolhe grupos da cidade; a cópia comum aparece como linha | 25 linhas por zumbi = 10.000 linhas |
| Render | `em_sync.cpp:440`, `:458`, `:494`, `:547` | cada malha vira `registerMesh` + `emr.add(ProxyDesc)` (`entity_manager.hpp:333`) | 1 proxy por malha: 11 malhas x 400 = 4.400 proxies |
| Entity Manager | `entity_manager.hpp:226-808` | agrupa malhas iguais em grupos, cull e LOD na GPU | ganho já existe para a parte estática |

**Onde está o custo por zumbi (ordem de suspeita, sem medição):**
1. **Nomes únicos** (2.2): provavelmente o maior custo de criação.
2. **Script relido do disco e reinstanciado** por cópia (`editor_scripts.cpp:41`, `:61`).
3. **Corpo físico e ragdoll** por cópia, no mesmo quadro (`syncPlayBodies`).
4. **Entidades ECS** (25 por zumbi, 10.000 no total) e linhas do Hierarchy.
5. **Proxies de render** (4.400 proxies de malha) e **uma chamada de script por instância por quadro**. A sombra e a animação por peça somam.

### 2.2 Custo do nome único (hipótese forte, a medir)

`uniqueEntityName` (`object_factory.hpp:29-50`) faz `taken()` para o nome inicial e depois, para cada `Nome(k)`, percorre `w.eachAlive` (linha 37) até achar um livre. Cada `taken()` é O(N), com N = entidades vivas (10.214 no início, mais as cópias).

Na criação da k-ésima cópia, cada uma das 25 peças testa até k candidatos. Soma aproximada por onda de 400 cópias:

`25 peças x N x Σk` ≈ `25 x 10.000 x 80.200` ≈ **2 x 10^10 comparações** (estimativa, não medida).

Mesmo que o número real seja menor, é a conta de maior crescimento do caminho. Ela cresce com o quadrado do número de cópias. Isso explica por que criar 400 no mesmo quadro pode travar.

---

## 3. O que `spawnCopy` já resolve e o que falha

| Pergunta | Resposta com prova |
|---|---|
| Copia com filhos? | Sim: `collectSubtree` + `setParent` (`object_factory.cpp:147-170`). |
| Copia animação, corpo e script? | Sim, no Play (`editor_scripts.cpp:335-345`). |
| Funciona sem mudar a engine? | Funciona para **poucas** cópias. Para 400, o custo cresce mais que linear (2.2) e a lista do Hierarchy cresce 10.000 linhas. |
| Os scripts acham as peças por nome? | **Falha.** As peças ganham nomes com sufixo `(k)` (`object_factory.cpp:156-159`). O script procura `"Zumbi/Braço"` pelo nome original; `scriptHost.found` só guarda a raiz (`editor_scripts.cpp:340`). Peça com nome novo quebra a busca por nome. Não verifiquei o script Horda, que está fora do repositório. |
| Ragdoll copiado no meio do Play? | **Parcial.** `syncPlayBodies` monta corpos novos (`play_body_active.cpp:59-75`) e pula membros de ragdoll (`:67`); a montagem do ragdoll fica em `physics_links`. Não verifiquei se a cópia nasce com o ragdoll já montado no mesmo quadro. |
| Custo de criar 400 no mesmo quadro? | Alto e cresce com N (2.2). Não há limite de criação por quadro no `spawnCopy` (diferente do `Projectile`, que tem `maxCapacity`, `projectile_pool.hpp:20`). |
| Stop? | As cópias são entidades comuns no `world`. A restauração do snapshot do Play deve removê-las (`ecs_test.cpp:279`, `play.hasSnapshot`), mas não li o caminho de Stop com 400 cópias. **Não verificado.** |

**Conclusão da corda:** `spawnCopy` é o caminho certo para um molde, mas a cópia é "completa e cara" por padrão. Ele não diferencia cópia que precisa de física de cópia que só precisa aparecer.

---

## 4. Desenho proposto: 1 objeto na cena, N cópias geradas

### 4.1 Dono do dado e dono da execução

| Papel | Dono | Onde mora (código) |
|---|---|---|
| Dado gravado: molde, quantidade, semente, regras de posição | Cena (`SceneJson`) | componente `CrowdComp` novo em `engine/scene` (biblioteca dona), ao lado de `ProjectileComp` (`engine/scene/include/tool/scene/projectile_pool.hpp:12`). |
| Estado de execução: lista de agentes, pose em lote, LOD | Biblioteca de render | `engine/render`, junto do `EntityManager` (`entity_manager.hpp:226`). Um novo `CrowdSystem` em arquivo próprio. |
| Ponte de cena e Play (quem liga e desliga) | Editor | `apps/editor/`, como ponte fina: lê o `CrowdComp`, chama a biblioteca. Sem lógica de multidão no editor. |
| Script | Script do jogo | recebe eventos e pede `crowd.spawn/kill/promote`, sem ver cada cópia. |

**Por que na biblioteca e não no editor:** "recurso importante nasce na biblioteca dona" (memória do projeto). A multidão precisa rodar no runtime exportado, sem o editor. Hoje o `CrowdMass` vive em `apps/editor/ecs_test.cpp` (teste) e `editor_state.hpp:651` (`emCrowd_`): é um teste que virou dono de recurso. Ele deve migrar para a biblioteca, não ser copiado.

### 4.2 O que muda no Hierarchy

- O molde aparece como **uma linha**: `Zumbi x400` (nó com contador), com a contagem vinda de `CrowdComp`.
- As cópias **completas** (promovidas, perto ou atingidas) aparecem como filhos de um grupo recolhido `Zumbi x400 (ativas: 6)`. Reutiliza `WbTransient` e o `startCollapsed` de `editor_workspace_hierarchy.cpp:149`.
- As cópias **leves** não têm linha. São proxies no Entity Manager.
- **Clique na tela não se perde:** o picking do editor resolve o proxy leve para o `CrowdComp` pai (`owner`, `entity_manager.hpp:330`). Clique em um zumbi leve seleciona "Zumbi x400, índice 137"; o Inspector mostra o molde. Clique em zumbi ativo seleciona a cópia completa.
- O campo `owner` do `ProxyDesc` já existe (`entity_manager.hpp:330`) e em `em_sync.cpp:494` já é preenchido com `generation << 32 | i`. Basta reaproveitar para o pick.

### 4.3 Nível de detalhe (LOD de agente)

| Faixa | Representação | O que tem | Custo esperado |
|---|---|---|---|
| Longe | proxy de Entity Manager (`Tier::CrowdMass`) | 1 proxy por zumbi; pose em lote; sem ECS, sem script, sem corpo | baixo (estimativa: sem 25 entidades e sem 25 linhas) |
| Perto | cópia completa do molde | 25 entidades, ragdoll, script, áudio | igual ao de hoje |
| Atingido | cópia completa, com ragdoll | promovido a objeto completo por tiro ou evento | igual ao de hoje |

**Atenção, dependência:** o proxy leve **não anima sozinho**. A pose de esqueleto hoje é feita por CPU por quadro (`rig_play.hpp` + `editor_state.hpp:15`, descoberta L-01 em `DESCOBERTAS.md`). Para 400 zumbis andando, a pose em lote na CPU vira o gargalo novo. Por isso a faixa "longe" depende do L-01 (skinning em GPU com `StructuredBuffer` de matrizes de ossos). Sem isso, a faixa leve pode ser um **ciclo de animação pré-calculado por instância** (um índice de frame) e não pose real.

**Vale agora ou depois?** Depois, em etapa própria. A faixa "longe" sem skinning em GPU não tem ganho claro. Antes disso, vale o item 2.2 (nome único) e o reuso de cópias (seção 5), que são baratos e não dependem da GPU.

### 4.4 Diagrama proposto (estado alvo)

```mermaid
flowchart LR
  subgraph Cena
    M["CrowdComp<br/>molde Zumbi + N=400<br/>semente, regras"]
  end
  subgraph Biblioteca_engine_render
    CS["CrowdSystem<br/>agentes, LOD, pool"]
    EM["EntityManager<br/>proxy leve por agente"]
  end
  subgraph Editor_ponte
    H["Hierarchy<br/>1 linha: Zumbi x400"]
    P["Picking<br/>proxy -> pai"]
  end
  subgraph Ativas
    C1["copia completa<br/>25 entidades, ragdoll, script"]
  end
  M --> CS
  CS -->|longe| EM
  CS -->|perto ou atingido| C1
  C1 -->|volta ao pool| CS
  EM --> P
  M --> H
  C1 --> H
```

---

## 5. Reuso (pool), teto e compatibilidade

### 5.1 Reuso em vez de criar e destruir

- Reaproveitar o padrão do `ProjectilePool` (`engine/scene/include/tool/scene/projectile_pool.hpp`): slots em vetor, `freeList_` para O(1), `generation` contra referência velha (`:34`). Não copiar o código; reutilizar a ideia e o teste.
- Cópia completa **volta ao pool** quando sai de perto (não é destruída). Evita o custo de `duplicate` a cada onda.
- Nome da cópia: fixar um **nome base por slot** (`Zumbi#17`) em vez de `uniqueEntityName` a cada criação. Se o script precisa do nome `Zumbi`, o `CrowdSystem` aceita o alias, sem O(N).

### 5.2 Teto e aviso

- `CrowdComp.maxComplete` (ex.: 16 ativas) e `maxAgents` (ex.: 400 ou mais). Ao passar do teto de cópias completas, o sistema **não cria** e avisa com `TOOL-xxx` (leis 37 e 38), nunca engole (lei 136).
- Os números 16 e 400 são **estimativa inicial**, a ajustar por medição.

### 5.3 Compatibilidade

| Item | Situação | Ação |
|---|---|---|
| Cenas salvas | As cenas atuais têm 400 zumbis gravados. | Manter a cena antiga funcionando. Um conversor de "400 objetos iguais" para `CrowdComp` é opcional e só com aviso ao João. Não converter sem pedir. |
| Scripts atuais (`Horda`) | Chamam `spawnCopy`/`Instantiate` e buscam peças por nome. | `spawnCopy` continua funcionando (é o caminho de cópia completa). A criação de multidão vira um comando novo (`crowd.spawn`), sem quebrar o antigo. |
| Narrative | Recebe `Create:<nome>` (`scene_logic.cpp:312`). | Emitir `Create:<molde>` para cada agente criado; o nome do molde é o mesmo. |
| Ray tracing (BVH) | Cópia completa vira malha na BVH. A BVH é reconstruída com travadas (`perf-rt-bvh-stutter`, memória do projeto: ~140 ms). | Proxies leves **não entram na BVH de RT** por padrão. Medir antes de decidir. |
| Exportação | O runtime exportado não tem editor. | Por isso o dado mora em `engine/`. Testar a exportação com a multidão. |
| Sombra | `em_sync` marca `castShadow` por malha (`em_sync.cpp:425`). | Proxy leve com `castShadow` controlado por distância. |

---

## 6. Relação com os processos 115, 116 e 117

| Processo | O que já existe | O que reaproveitar | O que não duplicar |
|---|---|---|---|
| **115** (Projectile) | `ProjectileComp`, `ProjectilePool`, `fireProjectile` (`editor_scripts.cpp:325`). | Pool, geração, `maxCapacity`, `recycleOldest`, conta de distância. | Não criar um segundo pool. O `CrowdSystem` usa o mesmo pool genérico, movido para `engine/scene` se ainda não estiver. |
| **116** (IA de navegação e visão) | `engine/ai` não tem fuga, desvio, altura nem percepção (`DESCOBERTAS.md`, `engine/ai/include/tool/ai/systems.hpp:165-290`). A IA grava `Transform` de todos os agentes por tick (`wb_ai_runtime.hpp:18-23`). | A IA de multidão (perseguir, espalhar) entra como **estado do agente** no `CrowdSystem`, não como entidade ECS. | Não criar um agente de IA paralelo. O zumbi da multidão é um agente de `CrowdSystem` que o processo 116 alimenta. |
| **117** (limites, meta 1 milhão) | Plano 022 aprovado como plano; orçamento de RAM e CPU (`docs/processos/117_LIMITES_DE_RECURSOS_E_ESCALA.md`). | O `CrowdComp` é a forma de chegar a 1 milhão sem 1 milhão de entidades. O orçamento do 117 mede o teto. | Não criar outro contador de limite. Usar o orçamento do 117. |
| **Entity Manager** (`CrowdMass`) | Proxies sem ECS (`ecs_test.cpp:444`), `emCrowd_` (`editor_state.hpp:651`). | Proxy leve, grupos, cull e LOD na GPU. | Não criar um segundo "crowd" no editor. Migrar o teste para a biblioteca. |

---

## 7. Riscos

1. **Pose em lote na CPU** (L-01): sem skinning em GPU, a faixa "longe" pode não ganhar. Mitigação: ciclo pré-calculado por instância na primeira etapa.
2. **Scripts por cópia**: o contrato do `Horda` pode depender de nome de peça (2.1). Mitigação: o `CrowdSystem` expõe o nome base e a peça por índice, com teste de compatibilidade.
3. **Picking**: o clique no proxy leve precisa resolver o pai. Risco de regressão no pick do editor. Mitigação: teste de seleção antes de mudar.
4. **Ragdoll no meio do Play**: não verificado se nasce montado no mesmo quadro. Mitigação: medir antes da etapa 4.
5. **Stop e snapshot**: não verificado com 400 cópias. Mitigação: teste de Play, Stop, Play com contagem de entidades.
6. **Taxa de ação**: 1 build por etapa (memória do projeto). Não compilar entre etapas.

---

## 8. Etapas pequenas (uma por build, cada uma com teste que falha antes)

Medição em todas: 400 zumbis, FPS, ms de CPU (`cpu:*` do painel de telemetria), memória (RAM e VRAM), tempo para abrir a cena e tempo de criar a onda. Números sem medição são **estimativa**.

| Etapa | Mudança | Teste que falha antes | Medição antes/depois |
|---|---|---|---|
| **E0** | Medir a linha de base do FPS com 400 zumbis (sem mudar código): tempo de `spawnCopy` por onda, tempo de `uniqueEntityName`, linhas do Hierarchy. | Teste de telemetria local, desligável (lei 9), que registra o tempo do `duplicate`. | Linha de base. Sem ela, nenhuma etapa tem prova. |
| **E1** | Nome único sem O(N x k): cache de nomes por base (ou contador por base), mantendo o formato `Nome(k)`. | Teste: criar 400 cópias da mesma peça em O(1) amortizado e nomes únicos iguais aos de hoje (`test_hierarchy_model.cpp:323-330` como base). | Ms por onda de 400 (esperado: queda grande, a confirmar). |
| **E2** | Script por cópia sem reler o disco: cache do código-fonte por caminho dentro da onda. | Teste: 400 cópias leem o arquivo 1 vez (contador de leitura). | Ms de `scriptHost.add` por onda. |
| **E3** | `CrowdComp` na biblioteca (`engine/scene`), sem comportamento ainda: dado, serialização e a contagem no Hierarchy como uma linha. | Teste de ida e volta de cena com `CrowdComp` e de cena antiga intacta. | Tempo de abrir a cena; entidades ECS (esperado: de 10.214 para menos). |
| **E4** | `CrowdSystem` com proxies leves (longe) para os agentes, sem skinning novo (ciclo pré-calculado). Migrar o teste `CrowdMass` para a biblioteca. | Teste: 400 agentes sem entidade ECS e com pick resolvendo o pai. | FPS, ms de CPU de render, RAM, VRAM. |
| **E5** | Promoção para cópia completa (perto ou atingido) com teto `maxComplete` e pool de volta. | Teste: teto respeitado, aviso `TOOL-xxx` ao passar do teto, cópia volta ao pool. | ms de criação da cópia promovida; ragdoll no mesmo quadro. |
| **E6** | Skinning em GPU (L-01) para a faixa longe com pose real. Depende de o processo L-01 ser aberto. | Teste de pose em GPU igual à pose em CPU (tolerância definida). | FPS e ms de CPU de animação. |
| **E7** | Ray tracing e exportação com a multidão. | Teste de exportação com `CrowdComp` e de RT com proxies leves. | Tempo de travada da BVH (ver `perf-rt-bvh-stutter`). |

**Ordem recomendada:** E0, E1, E2, E3, E4, E5. E6 e E7 só depois de medição. E1 e E2 não dependem da GPU e já reduzem o custo do caminho de hoje, sem mudar a ideia.

---

## 9. Plano de documentação

- Este arquivo é o plano `025`. Não é processo julgado: o Juiz precisa de autos em `docs/processos/` (ver `CLAUDE.md`, seção "Subagentes").
- Uma linha em `docs/arch/LIVRO_DO_ARCH.md`.
- Descobertas novas em `docs/arch/DESCOBERTAS.md` (itens datados de 31/12).
- Não atualizei `docs/00_INDICE.md`, `README` ou `BOOK` (fora do meu escopo nesta entrega).

---

## 10. O que não verifiquei

- Não compilei, não rodei o FPS, não medi nada. Todo número de custo é hipótese.
- Não li o script `Horda` nem a cena FPS (fora do repositório).
- Não li o caminho completo de Stop com 400 cópias nem o código de `physics_links` de ragdoll na criação.
- Não li `rig_play.hpp` por dentro (só a descoberta L-01 já registrada).
- Não verifiquei a BVH de RT com proxies leves.

## Conferência da coordenação (31/12/2026)

- **Procede:** `uniqueEntityName` varre a cena para cada nome testado, e o script é relido do disco a cada cópia.
- **Respondido:** o ragdoll de uma cópia é montado no meio do Play. `joinPhysics` (`apps/editor/physics_links.cpp`) coleta, cria os corpos e chama `buildRagdoll`. Lido no código, ainda não testado com muitas cópias.
- **Nomes das peças:** a coordenação espera que, copiando sempre o mesmo molde, todas as peças de uma cópia recebam o mesmo número (`Coxa E(3)` é da cópia 3). Isso permitiria ao script achar as peças. Falta testar.
- **Primeiro passo, sem recurso novo:** o jogo FPS passa a ter um zumbi na cena e a Horda cria as cópias. Serve de linha de base da E0.
- A E3 em diante espera a sentença do Juiz.

### GameManager e zumbis desenhados sem estar ligados (31/12/2026)

- Pedido do João: um objeto vazio `GameManager` guarda as regras da partida (hordas, zumbis por horda, aumento, descanso, vida, velocidade, dano e distância). Ele substitui o `Horda.tool.cpp` e passa a ser quem cria as cópias do molde.
- **Achado:** `Inactive` vale por objeto. O editor marca a subárvore inteira (`setHiddenTree`, `apps/editor/editor_hier.cpp`), mas o leitor da cena só marca o que está no arquivo. O gerador do jogo marcava só a raiz de cada zumbi, então as malhas dos 400 eram desenhadas mesmo desligados.
- Consequência: as medições da Rua feitas com essa cena (40 a 53 FPS "com 12 zumbis") incluíam os 400 parados. Precisam ser refeitas.
- Corrigido no gerador (as 25 peças marcadas). Falta decidir se o leitor da cena deve completar a marca nos filhos de um objeto desligado.
- `setHiddenTree` percorre a cena inteira a cada objeto ligado: com 400 zumbis em 10 mil objetos, é outro custo de criação a medir na E0.
- **Bug da engine (a corrigir):** ligar ou desligar pelo Inspector vale para a subárvore (`setHiddenTree`). Pelo script (`setActiveByName`) e pelo Narrative (ação `setActive`), ambos em `scene_logic.cpp`, vale só para o próprio objeto. Proposta: um caminho só, com `Inactive` guardando se a marca veio do pai, para que religar o pai não acenda filhos que já estavam apagados sozinhos. Teste que falha antes: filho some e volta pelos três caminhos, e o filho apagado sozinho continua apagado.
- No jogo, até o conserto, o `GameManager` liga as 25 peças de cada zumbi pelo nome, quatro zumbis por quadro.
- Medido de novo (Vulkan, build das 04:00, com uma compilação rodando ao mesmo tempo, por isso só uma referência): 12 zumbis, 99,6 FPS e 9,3 ms de CPU; 400 zumbis, 15,9 FPS e 61,6 ms de CPU, dos quais 31,5 ms na zona "Update (audio, pool)" e 16,5 ms em "GPU render/submit".

### Passo 1 feito: um molde e as cópias (31/12/2026)

- A cena Rua tem um `Boneco` desligado, e o `GameManager` cria as cópias com `spawn("Boneco")`. A cena caiu de 10.621 para 261 objetos (3,8 MB para 179 KB).
- **A suposição sobre os números das peças foi abandonada.** No jogo, as peças da cópia guardam o nome do molde. O script acha a dele com `me.child("Coxa E")`, que procura só dentro do próprio objeto e confere o achado subindo pelos pais.
- `spawn` devolve a cópia, que já aceita comandos. Os dois comandos entram na ABI 16, com `tool/core/script.hpp` e `easy/objects.hpp`.
- **Defeito achado:** a copia de um boneco com lista de membros procurava os nomes do original, e a junta apontava para o original. Corrigido em `copy_links.hpp`, no jogo e no editor. Teste `TestCopyPointsToItsOwnParts`.
- As vozes viraram 24 fontes de som da cena, divididas pela horda. Antes eram 800.
- Consequência a saber: `obj("Coxa E")` no meio do jogo acha a peça de uma cópia qualquer. Para uma certa, use `child`.
- Falta: medir, e a etapa 2 (não mostrar as cópias uma a uma na Hierarchy), que espera o Juiz.
