# 22 — ECS: mapa das ligações e correções

> Criado em 24/12/2026. Pedido do João: "Coloca o juiz para analisar os códigos de ECS. Faça um plano bem desenhado conectando tudo que esta ligado ao ecs".
> Situação: **APROVADO** nas cinco etapas em 25/12, no quinto julgamento ([processo 022](../processos/022_ECS.md)). Falta a resposta do João à D1, que rege a etapa 2. **Etapas 1, 2 e 5 prontas no build 33 (25/12), com os autotestes delas sem falha; falta medir o custo e ver na tela. Na 5, o arquivo de cena sai igual byte a byte na cena de amostra; as cenas de `samples/` ainda não foram comparadas.** A etapa 2 seguiu a recomendação da D1, por delegação; João pode trocar.

ECS é o banco de dados da cena. Cada objeto é um número (entidade) e cada característica dele (posição, malha, física) é um componente guardado numa lista própria.

## 1. Objetivo

Objeto duplicado, salvo ou desfeito não perde nada. Componente novo é declarado num lugar só. Quem só lê a cena não faz o resto do editor trabalhar à toa.

## 2. É necessário?

A tabela retrata o código de 24/12, antes das etapas 1, 2 e 5. P1, P2 e P3 estão corrigidos no build 33; P4 a P7 continuam.

| # | Problema | Prova |
|---|---|---|
| P1 | Duplicar um objeto perde `SpriteRenderer` (**um sprite duplicado vira malha 3D comum e perde folha e animações ao salvar**), `LightProbeComp`, `LightWindowComp`, `PlanarMirrorComp`, `SssLocalComp` e **todas as etiquetas** | `cloneEntityBinary` (`editor_state.hpp:1439`) copia por lista escrita à mão e não chama `addTag`. O arquivo grava os cinco (`components.hpp:629, 697, 750, 761, 767`; `sprite_component.hpp:96`). A câmera duplicada também leva `soundEar`, e duas câmeras disputam o ouvido. Também atinge a cópia criada por script (`spawnCopy`) |
| P2 | Ao abrir a cena, o que passa de 100 mil objetos **some sem aviso**; salvar depois grava a perda | `loadAllEntities` (`components.hpp:1181`) sai do laço com `break`. `saveAllEntities` não tem limite. Abrir e desfazer apagam a cena **antes** de conferir o que vão carregar (`project.hpp:1106`, `editor_state.hpp:3384`); no desfazer e no Stop, a leitura usa o limite padrão de 16 MB: cena maior volta **vazia** (BUG-341, por leitura do código) |
| P3 | O mesmo componente é registrado à mão em pelo menos quatro listas: salvar, abrir, duplicar e assinatura do Inspector | Seção 3.3. P1 é consequência direta |
| P4 | Acrescentar um componente dentro de um laço do mesmo componente deixa a referência apontando para memória velha | Programa isolado: `each` + `add` do mesmo tipo, referência velha = sim. A busca por texto não achou quem faça isso hoje; chamada indireta não foi conferida |
| P5 | `eachRead`, `forEachDense`, `parallelEach` e `parallelEachDense` percorrem a lista viva. Apagar dentro deles visita um objeto duas vezes ou lê além do fim | Programa do Juiz, com 4 objetos: visitas "0 1 3 3" em `eachRead` e `forEachDense`; `each` faz "0 1 3". Nos paralelos, por leitura (`world.hpp:298`) |
| P6 | Ler com o `get` comum conta como mudança | 10 mil leituras deixam o rastreador cheio, e os consumidores varrem tudo. Medido: 296 µs contra 135 µs do `get` const |
| P7 | Mudar etiqueta ou ligar/desligar a simulação não avisa ninguém | Programa isolado: 0 avisos. O Inspector contorna, somando as etiquetas à mão na assinatura |

P4 a P7 são riscos do núcleo, não defeitos vistos na tela.

## 3. O mapa

### 3.1 Quem escreve e quem lê

```mermaid
flowchart LR
  subgraph ENTRA["Quem escreve"]
    ARQ["Abrir, desfazer, Stop<br/>components.hpp, project.hpp"]
    UI["Hierarchy e Inspector<br/>editor_workspace_*.cpp"]
    MCP["Console e MCP<br/>console_*_cmds.cpp"]
    SCR["Scripts e Narrative<br/>editor_scripts.cpp, scene_logic.cpp"]
    FIS["Física (Newtoon 3D e 2D)<br/>editor_play.cpp, play_body_sync.cpp"]
    ANI["Animator, Rig e sprites<br/>editor_state.hpp, sprite_play.cpp"]
    IA["IA e World Builder<br/>engine/ai, wb_ai_runtime.hpp"]
  end
  subgraph NUCLEO["Núcleo: engine/ecs/world.hpp"]
    ID["Entidades<br/>índice + geração"]
    COMP["Componentes<br/>uma lista densa por tipo"]
    EXTRA["Etiquetas, dormência,<br/>simulando"]
    REG["Avisos de mudança<br/>epochOf, changedSince,<br/>structuralEpoch"]
    COMP --> REG
    ID --> REG
    EXTRA -. "só a dormência avisa" .-> REG
  end
  subgraph SAI["Quem lê"]
    MAT["Matrizes de mundo<br/>editor_hier.cpp"]
    EM["Entity Manager da GPU<br/>em_sync.cpp"]
    DES["Desenho, sombras, luzes<br/>editor_state.hpp"]
    RT["Ray tracing e Light Prism<br/>editor_state_rt.cpp"]
    PART["Partículas<br/>fx_particles.cpp"]
    SOM["Som (PSS)<br/>updateAudio"]
    CAN["Canvas e HUD<br/>view_overlays.hpp"]
    TELA["Painéis do editor<br/>assinatura por epochOf"]
    SAVE["Salvar e desfazer<br/>saveAllEntities"]
  end
  ENTRA --> NUCLEO
  REG --> MAT
  REG --> EM
  REG --> RT
  REG --> TELA
  MAT --> EM
  MAT --> DES
  MAT --> PART
  EM --> DES
  COMP --> DES
  COMP --> SOM
  COMP --> CAN
  COMP --> SAVE
```

As partículas têm um mundo próprio em `engine/particles_ecs`; só o componente `ParticleFxComp` mora neste.

### 3.2 A ordem do quadro no Play

```mermaid
flowchart LR
  A[Narrative] --> B[Scripts] --> C[Spawners e Movers] --> D[Sprites] --> E[Animator e Rig] --> F["Física: escreve Transform"] --> G["Som"] --> H["Matrizes de mundo"] --> I["Entity Manager"] --> J[Desenho]
```

Cada etapa vê o que a anterior escreveu. Contato de física chega ao script no quadro seguinte. Fonte: `editor_state.hpp:3582-3605`, por leitura; matrizes e Entity Manager são refeitos quando a vista é preparada.

### 3.3 Por onde passa um componente

```mermaid
flowchart TB
  N["Componente novo"] --> S["saveEntity"]
  N --> L["loadEntity"]
  N --> D["cloneEntityBinary"]
  N --> I["inspectorSignature"]
  N --> P["Painel do Inspector"]
  S --> R1["Esqueceu: some ao salvar"]
  D --> R2["Esqueceu: some ao duplicar (P1)"]
  I --> R3["Esqueceu: o painel mostra valor velho"]
```

### 3.4 Números

- 60 tipos de componente e de dados em uso; 30 arquivos leem ou escrevem `Transform` fora dos testes, contando por nome de tipo.
- Acessos no código, fora dos testes: 410 `get`, 220 `has`, 96 `eachRead`, 46 `each`, 89 `epochOf`, 10 `changedSince`, 17 `parallelEach`.
- Só dois arquivos usam a lista de mudanças: `editor_hier.cpp` e `em_sync.cpp`.
- `eachTagged` e `SimLod` não têm uso fora dos testes.

Contagem por busca de texto em 24/12: `get` inclui os acessos const e os que não são da cena, então serve como ordem de grandeza.

### 3.5 Tempo do núcleo (Release isolado, mediana de 9, microssegundos)

| Entidades | `each` 2 tipos | `eachRead` 2 tipos | `parallelEach` | `get` comum | `get` const |
|---:|---:|---:|---:|---:|---:|
| 1.000 | 6 | 2 | 8 | 9 | 6 |
| 10.000 | 33 | 23 | 402 | 296 | 135 |
| 100.000 | 303 | 210 | 323 | 2.118 | 753 |

Dividir entre núcleos não ganhou em nenhum tamanho com trabalho pequeno por objeto. Uma rodada só; o 402 pode ser o custo de acordar as threads.

## 4. Fora do escopo

| Assunto | Dono |
|---|---|
| Varredura total acima de 4.096 mudanças; escala; colisões | [Plano 04](04_PLANO_ECS_FISICA_E_ESCALA.md), etapas 2 e 3 |
| Script por nome, cópia sem corpo físico (BUG-019 a 027, 042) | [Flow 002](../flow/002_OBJETOS_E_COMPONENTES.md) e plano 04 |
| Sistema com complemento por entidade | Plano 04, seção 8 |
| Dividir `editor_state.hpp` | [Processo 017](../finalizados/017_EDITOR_STATE.md) |
| Mundo das partículas | Processo 021 |

## 5. Depende de

O lote 3 do plano 21 (em `C:\Notused`) fechar antes: as camadas mexem em `components.hpp`, `project.hpp` e na mesma lista de cópia.

## 6. Etapas

| # | Etapa | Resolve | Tamanho | Libera |
|---|---|---|---|---|
| 1 | Lista única de componentes e cópia completa | P1, P3 | M | 2 e 4 |
| 2 | Cena grande abre inteira ou recusa | P2 | P | — |
| 3 | Laço seguro no núcleo | P4, P5 | M | — |
| 4 | Avisos completos e leitura que não suja | P6, P7 | M | Etapa 3 do plano 04 |
| 5 | Dividir salvar e abrir objeto | Lei 34 | M | Etapa 3 do processo 017 |

Ordem: 1, 2, 5, 3, 4. A 5 vem depois da 2 porque as duas mexem em `components.hpp`.

### Como medir (etapas 1, 3 e 4)

Uma rodada só não serve: o Juiz viu até 2x de diferença. O método é o mesmo nas três:

1. Dois programas, antes (A) e depois (B), no mesmo computador, sem build e sem outro editor aberto.
2. 10 pares alternados, A B B A, e 10 pares de controle, A A.
3. Resultado: mediana da diferença de cada par. Ruído: mediana do valor absoluto da diferença nos pares de controle.
4. **Aprova** se o resultado mais o ruído fica dentro da meta. **Reprova** se o resultado menos o ruído passa dela. Entre os dois, repete com 30 pares; se continuar, o documento diz "não provado" e a etapa não entra.

### Etapa 1 — Lista única de componentes e cópia completa

| Campo | Conteúdo |
|---|---|
| Objetivo | Duplicar leva todos os componentes que o arquivo grava e as etiquetas. |
| Por que agora | P1 perde trabalho do usuário hoje, e no caso mais comum dos jogos 2D. |
| Arquivos | Novo: `apps/editor/scene_components.hpp`. Mudam: `editor_state.hpp` (`cloneEntityBinary` sai de lá, o arquivo encolhe), `editor_workspace_inspector.cpp:72` (assinatura). Consomem: `duplicate`, `spawnCopy`, menu da Scene, Hierarchy, console. |
| Desenho | Uma tabela em compilação, `kSceneComponents`, com uma linha por componente: tipo, chaves que ele grava no JSON e regra de cópia. Lista completa: os 32 que `cloneEntityBinary` já copia, mais `SpriteRenderer`, `SssLocalComp`, `LightProbeComp`, `LightWindowComp` e `PlanarMirrorComp`. `forEachSceneComponent(f)` percorre a tabela; `cloneEntity(w, src)` copia componentes e etiquetas. |
| Não copiados | `Parent` (religado por `duplicate`), `EntityManagerTag` e o `SceneLayers` que mora nele (um por cena), `WbTransient` (só de execução, não vai para o arquivo). Ficam na mesma tabela, com a regra "não copia" e o motivo. `SceneLayerComp`, a camada **do objeto**, é copiado, como hoje. |
| Acerto depois da cópia | `CameraComp.soundEar` nasce desligado. `AudioSource.voice` zerado, como hoje. Etiqueta "Principal" e apelidos (`tagIdsFor`) não vão. `SpriteRenderer` copia o clipe escolhido; o tempo da animação recomeça. |
| `JointComp.target` | Continua apontando pelo nome, igual a hoje, dentro ou fora da cópia. Religar por identidade muda o formato do arquivo e é do plano 04. Fica escrito no código e na ajuda. |
| Lei 34 | `saveEntity` (214 linhas) e `loadEntity` (328) já passam do limite. Esta etapa não toca neles; a divisão é a etapa 5. |
| Passos | 1. Escrever os testes e ver falhar. 2. Criar a tabela e `cloneEntity`; `duplicate` passa a usá-la. 3. A assinatura do Inspector percorre a mesma tabela, inclusive `EntityManagerTag` e `SceneLayerComp`, mais `Parent`. |
| Testes | `duplicate_keeps_every_saved_component`: percorre a tabela, monta um objeto com cada componente e etiquetas, duplica e compara `saveEntity` dos dois, com nome, script e `soundEar` normalizados; o relato diz qual componente faltou. `every_component_is_classified`: grava um objeto com todos e percorre as **chaves do JSON**; chave que nenhuma linha da tabela declara reprova. `duplicate_sprite_stays_sprite`: duplica, salva, abre e confere folha, clipe e pivô. `duplicate_camera_is_not_principal`, que confere também `soundEar`. `spawn_copy_keeps_tags`, no Play. |
| Limite do teste | Um componente novo gravado no arquivo, mas nunca posto no objeto do teste, escaparia. A tabela é quem monta o objeto; o `static_assert` compara o número de linhas dela com o total esperado, para a mudança ser consciente. |
| Medição | Duplicar um objeto com 1.000 filhos, mediana de 9, antes e depois. Meta: no máximo 10% mais lento. Assinatura do Inspector: no máximo 5% mais lenta. |
| Aceite | ☐ Testes passam. ☐ Na tela: sprite animado duplicado continua animado; espelho plano duplicado continua espelho. ☐ Cena salva igual, byte a byte, à de antes. |
| Riscos | Cena que já tem cópias defeituosas não é consertada: o dado perdido não está no arquivo. |
| Como reverter | Um commit. |
| Leis | 13, 34, 47, 56, 136. |

### Etapa 2 — Cena grande abre inteira ou recusa

| Campo | Conteúdo |
|---|---|
| Objetivo | Nenhum objeto some em silêncio, e falha ao carregar não apaga o que está aberto. |
| Por que agora | P2 apaga dados depois de um salvar. |
| Arquivos | `components.hpp:1179` (`loadAllEntities`, sem crescer: máximo 1.196 linhas); `project.hpp:1106-1121` (abrir); `editor_state.hpp:3384-3390` (desfazer, refazer e Stop); `project.hpp:1069` (`saveSceneFile`, que serializa) e `editor_scene_file.cpp:14` (salvar durante o Play, que grava o retrato de antes dele). `world_builder_types.hpp:50` passa a usar a mesma constante. |
| Desenho | Constante única, `kMaxSceneObjects`. Função pura `checkSceneEntities(json, limite)` devolve erro se a lista não é uma lista ou passa do limite. **Abrir:** confere antes do `clearScene`; se recusar, a cena aberta fica como estava. **Salvar:** os dois caminhos passam por uma função só, que recebe a quantidade de objetos e recusa acima do limite, antes de tocar no arquivo. O retrato do Play guarda a quantidade ao lado do texto. **Desfazer, refazer e Stop:** lê o JSON antes do `clearScene`; se a leitura falhar, relata e mantém a cena; não aplica o limite, porque o dado veio da memória desta sessão. `loadAllEntities` perde o `break`. |
| Erro | `TOOL-E016`, com arquivo, quantidade e limite. O `TOOL-E007` citado na sentença **já é usado** por `editor_scene_file.cpp:19`; o último da faixa em uso é o `TOOL-E015`. Entra na lista de códigos da documentação. |
| Dois limites | Já existe o de tamanho, `kMaxSceneBytes` (128 MiB, `TOOL-E008`). Valem os dois, e o que vier primeiro recusa, cada um com a sua mensagem: tamanho ao ler ou gravar o texto, quantidade depois de interpretar. Medido em 25/12 nas oito cenas com objetos do projeto Bistro e de `samples/`: de 406 a 1.320 bytes por objeto (531 na maior, com 1.443 objetos). Com 100 mil, dá de 41 a 132 MB, contra 134 MB de limite: na prática, a quantidade vence primeiro. |
| Por que não só tirar o limite | Ele protege contra arquivo malformado. O valor certo sai da etapa 2 do plano 04, que mede a escala. |
| Passos | 1. Testes. 2. Constante e função. 3. Abrir e salvar. 4. Desfazer. |
| Testes | O limite é parâmetro, para usar 10 objetos. `scene_over_limit_is_refused_and_keeps_open_scene` (falha hoje). `scene_at_limit_opens_complete`. `save_over_limit_keeps_file`, parado e durante o Play. `undo_over_limit_keeps_every_object` (falha hoje). `undo_with_broken_snapshot_keeps_scene` (falha hoje). |
| Medição | Não se aplica: só acrescenta uma comparação ao abrir. |
| Aceite | ☐ Testes passam. ☐ Na tela: a mensagem aparece e a cena anterior continua aberta. |
| Riscos | Projeto existente acima do limite deixa de abrir. Hoje ele abre faltando objetos; a mensagem é a troca honesta. |
| Como reverter | Um commit. |
| Leis | 37, 38, 47, 136. |

### Etapa 3 — Laço seguro no núcleo

| Campo | Conteúdo |
|---|---|
| Objetivo | Criar, apagar ou acrescentar dentro de um laço é detectado na hora, com o nome do problema. |
| Por que agora | Nenhum caso visto hoje, mas o erro dá memória inválida e aparece longe da causa. |
| Arquivos | `world.hpp` (536 linhas), `tests/test_ecs.cpp`. Consomem: todos os laços do mapa. |
| Desenho | Cada lista ganha dois contadores atômicos. `iterating` sobe em qualquer laço; `iteratingLive` sobe também nos que percorrem a lista viva. A guarda sobe uma vez por laço e desce ao sair, inclusive por exceção. |
| Cobre | `each` (cópia dos índices: só `iterating`); `eachRead`, `forEachDense`, `parallelEach` e `parallelEachDense` (os dois). |
| Regra única | Dentro de um laço, mudança que moveria a memória de uma lista em uso **não acontece na hora**: é relatada (`TOOL-E017`, uma vez por ponto do código) e adiada para o fim do laço mais externo. Vale em Debug e Release. Nada é lançado: uma exceção no meio do quadro fecharia o editor (`main.cpp:150`). |
| Fila | **Uma fila só, do mundo, na ordem dos pedidos.** Cada pedido guarda `Entity` (índice e geração), nunca o índice sozinho: lugar reaproveitado não recebe nada. O valor de um `add` adiado fica num `std::deque<T>` da lista, que não move o que já guardou: a referência devolvida vale até o fim do laço. Nos laços paralelos, a fila tem trava. |
| Fila e "na hora" | Uma operação só acontece na hora se a lista está livre **e a fila está vazia**. Com algo na fila, `add`, `remove` e `destroy` entram atrás, mesmo em lista livre. Assim um pedido antigo nunca passa por cima de um novo. Segundo `add` do mesmo tipo no mesmo objeto troca o valor do pedido pendente **só se não há, depois dele, outro pedido para o mesmo objeto**; havendo, entra um pedido novo no fim. Pedido que veio só por causa da fila é adiado sem relato. |
| Aplicar | Na saída normal do laço mais externo, por uma chamada comum, fora da destruidora: pode lançar falta de memória como qualquer `add`. Se o laço saiu por exceção, a destruidora da guarda só baixa os contadores (`noexcept`) e a fila é aplicada no começo da próxima operação ou laço que encontrar **zero laços vivos no mundo inteiro**; se a exceção foi pega dentro de um laço externo, espera a saída dele. |
| Como reverter | Um commit. |
| Leis | 37, 47, 74, 136. |

"Em uso" quer dizer: existe um laço vivo naquela lista, mesmo que o laço de fora seja de outro tipo.

| Operação | Lista sem laço vivo | Só `each` nela | `eachRead` ou `forEachDense` nela | Paralelo nela |
|---|---|---|---|---|
| `add` e `tryAdd`, objeto que já tem | Na hora | Na hora: troca o valor no lugar | Na hora | Na hora; é o chamador que garante um objeto por tarefa, como hoje |
| `add` e `tryAdd`, objeto que não tem | Na hora | Relata e adia | Relata e adia | Relata e adia |
| `remove` | Na hora | Na hora: cada item é reconferido | Relata e adia | Relata e adia |
| `destroy` | Na hora, se **nenhuma** lista do objeto tem laço das duas últimas colunas | Na hora, com a mesma condição | Relata e adia inteiro: nenhum componente sai antes | Relata e adia inteiro |
| `create` | Na hora | Na hora: não mexe nas listas de componentes, e os vetores de entidade são lidos por índice | Na hora | Relata e devolve entidade inválida: criar em várias threads já é corrida hoje |

Enquanto adiado, `has` e `get` respondem o estado antigo; está escrito no comentário de cada função. `remove` continua sem devolver nada. `destroy` adiado devolve `true`: o pedido foi aceito.

| Campo | Conteúdo |
|---|---|
| Passos | 1. Testes que falham. 2. Contadores e guarda. 3. Filas. 4. Rodar todos os autotestes: relato novo é caso real, corrigido na origem. |
| Testes | Um por célula que adia, conferindo o relato, o estado durante o laço e o estado depois. `read_loops_visit_each_entity_once`: apaga dentro de `eachRead` e `forEachDense`; hoje visita "0 1 3 3" e passa a visitar 0, 1, 2 e 3, uma vez cada, com o objeto fora ao terminar. `add_reference_survives_the_loop`. `destroy_with_other_type_loop_is_deferred`. `each_remove_self_still_works`. `queue_is_applied_after_exception`. `later_change_wins_over_queued_add` (dois `add`; `add` e `remove`; `add`, `remove` e `add`; `add` e `destroy`). `exception_inside_outer_loop_waits_for_it`. `queued_add_ignores_reused_slot`. `nested_loops_apply_only_at_the_end`. |
| Medição | "Como medir". Meta: no máximo 3% mais lento em `each` e `eachRead`, com 10 mil e 100 mil objetos. |
| Aceite | ☐ Testes. ☐ Autotestes sem relato novo. ☐ Meta cumprida. |
| Riscos | Código que lê logo depois de `add` dentro do laço veria o valor antigo: o relato aponta o lugar. |

### Etapa 4 — Avisos completos e leitura que não suja

| Campo | Conteúdo |
|---|---|
| Objetivo | Quem só lê não acorda ninguém; quem muda etiqueta avisa. |
| Por que agora | Depois de medir. O ganho no quadro **não foi medido**. |
| Arquivos | `world.hpp`; os leitores que rodam todo quadro (`editor_state.hpp`, `editor_play.cpp`, `view_overlays.hpp`); `editor_workspace_inspector.cpp`. |
| Como contar | Unidade: **quadros em que a versão de um componente subiu**, de 60 parados. `epochOf<T>()` sobe por chamada de escrita, não por objeto, então o tamanho do salto não quer dizer nada; só interessa se mudou. O autoteste percorre `kSceneComponents`, da etapa 1, e escreve a tabela. |
| Passos | 1. **Medir primeiro**, com a cena parada, no Bistro e na `Plataforma2D`, por 60 quadros. 2. Se tudo der zero, registrar, fazer só o passo 4 e parar. 3. Trocar por leitura const cada chamada que aparecer. 4. Etiqueta ganha versão própria, `tagEpoch`, e o Inspector deixa de somar à mão. 5. `setSimulating` só ganha aviso se a leitura de quem o consome (`play_runtime.hpp:212-246`, `editor_play.cpp:303`, `physics_ragdoll.cpp:329`) mostrar alguém que guarda o valor entre passos; o resultado fica escrito no código. |
| Testes | `idle_scene_raises_no_epoch`. `tag_change_raises_tag_epoch`. `inspector_sees_scene_layer_change`. |
| Medição | Tempo de quadro, Bistro e `Plataforma2D`, D3D12 e Vulkan, por "Como medir", no editor, em Release: `ToolEditor.exe --project <pasta> --scene <cena> --bench-scene --bench-warmup 300 --bench-frames 600 --bench-render 1280x720 --bench-camera fixed --api <vulkan ou d3d12>`. O número é o **p50 em ms** da linha `ECS bench: avg`, sem sincronismo vertical. É tempo de quadro inteiro, não só de CPU: o relatório não separa os dois. As zonas de CPU, no mesmo relatório, só explicam a diferença. "Sem editor aberto" quer dizer nenhum **outro** editor. O Bistro é só lido, nunca salvo. |
| Aceite | ☐ Testes. ☐ Tempo de quadro (p50): meta de no máximo 1% acima, nas quatro combinações. ☐ Se a melhora não passar do ruído, o documento diz que não houve ganho. ☐ Na tela: mudar etiqueta atualiza o Inspector na hora. |
| Riscos | Trocar por const uma chamada que escreve depois. O compilador acusa; ponteiro guardado não, e o `verifyVersionsByValue` cobre. |
| Como reverter | Um commit por arquivo. |
| Leis | 22, 47, 74. |

### Etapa 5 — Dividir salvar e abrir objeto

| Campo | Conteúdo |
|---|---|
| Objetivo | `saveEntity` e `loadEntity` com até 80 linhas cada (lei 34), chamando um par de funções por grupo. |
| Por que agora | Depois da etapa 1, que cria o teste que protege a mudança, e depois da 2, que mexe no mesmo `components.hpp`. |
| Arquivos | `components.hpp` (encolhe) e novos `scene_io_render.hpp`, `scene_io_physics.hpp`, `scene_io_misc.hpp`. |
| Desenho | Só mover: mesmas chaves, mesma ordem, mesmos padrões. |
| Testes | Os da etapa 1. `scene_file_is_identical`: uma cena montada pela tabela `kSceneComponents`, com **todas** as chaves e valores fora do padrão, é gravada antes da mudança como arquivo de referência em `apps/editor/tests/data/`; depois, abrir e salvar devolve os mesmos bytes. As cenas de `samples/` entram também, mas sozinhas não bastam: nenhuma tem sonda, janela de luz, espelho, SSS local, voxel, camada ou ajuste de malha. |
| Tamanho | Nenhuma função nova passa de 80 linhas: o `check_laws.py` **não mede** a lei 34 hoje. A etapa traz um contador de linhas por função para `tools/leis/`, com teste próprio, que recebe a lista de arquivos e reprova acima de 80. |
| Aceite | ☐ `check_laws` sem piora e as duas funções fora da lista. ☐ Arquivos idênticos. |
| Riscos | Trocar a ordem das chaves: a comparação de bytes acusa. |
| Como reverter | Um commit. |
| Leis | 13, 34, 47. |

## 7. Decisões do usuário

| # | Pergunta | Recomendação | Consequência |
|---|---|---|---|
| D1 | Cena acima de 100 mil objetos: recusar com mensagem ou abrir sem limite? | Recusar por enquanto e rever o número quando a escala for medida (plano 04) | Sem limite, um arquivo estragado pode travar o editor |
| D2 | `SimLod` e `eachTagged` não têm uso. Remover? | Manter o `eachTagged`, que é pequeno e testado; decidir o `SimLod` no plano 04 | Nenhuma agora |

## 8. Não verificado

- Riscos latentes achados pelo Juiz, sem uso no editor hoje e fora deste plano: reaproveitamento de objetos em `scene.hpp:352` (geração esgotada; uma só marca de dormência para dois donos), `Scene::clock_` nunca definido e `each` sem trava entre threads. Vão para o processo 030, com `engine/scene`.
- Nada do plano foi rodado no editor. P1 e P2 são por leitura; P4 a P7 vêm de programas pequenos fora do projeto.
- `engine/scene` (criação em lote e reaproveitamento), `engine/core` e `engine/events` foram lidos só em parte.
- O uso do ECS pela IA em várias threads não foi conferido com ferramenta de corrida.
