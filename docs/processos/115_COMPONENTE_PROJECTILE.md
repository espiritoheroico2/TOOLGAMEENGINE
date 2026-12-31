# Processo 115: componente Projectile (tiros leves e reutilizáveis)

**Data:** 30/12/2026. **Estado:** plano escrito, falta o Juiz. Nada programado neste processo.
**Pedido do João (na íntegra):**

> Lembra que eu queria criar um componente do tipo projectile, para criar tiros de forma otimizada. Nesse caso, o usuário cria um tiro, coloca o componente projectile e depois é só instanciar o tiro, que os recursos de projectile já vem incluso, como reutilização, fisica otimizada e simplificada para detecção rápida e movimentos só se o usuário quiser, como ricochete, gravidade. Etc. Projéteis não precisam de fisica avançada, o foco é detecção e otimização, para reuso, e não precisar criar varios na memória, inclusive, criar os projéteis de forma mais leve possível é uma prioridade. Veja se em algu plano ou documento tem essas menções. Esse é um recurso importante, você poderia testar criando canhões que diaparam varios tiros sem parar

## O que já existe

O pedido aparece como **PN-18** em [`PRESENTE_DE_NATAL.md`](../planos/PRESENTE_DE_NATAL.md) e no [processo 083](../finalizados/083_PN_ENTITY_MANAGER_PERFIS_E_PROJECTILE.md), marcado como **concluído em 29/12**. Pela leitura do código, essa marca está errada. Existe o depósito de tiros testado sozinho, mas nada na engine o usa:

| Prometido no 083 | No código |
|---|---|
| Disparar reaproveitando a memória | `ProjectilePool::spawn` existe e tem testes; só os testes a chamam |
| Detectar acerto | `stepPlayProjectiles` (`editor_play.cpp:458`) passa uma função que responde sempre "não acertou" |
| Desenhar os tiros | ninguém lê a posição dos tiros do depósito |
| Script disparar (`fire`) | não há função para script nem bloco no Narrative |
| Objeto com o componente andar | não anda: nada liga `active` nem preenche `velocity` |
| Pôr o componente num objeto | não achei entrada para adicionar pelo editor; só carregando a cena |

Hoje o exemplo de tiro da ajuda usa `spawnCopy`: cada tiro é um objeto inteiro, com nome, corpo físico e script próprios.

## Como fica para quem cria o jogo

1. Crie o objeto "Tiro" (qualquer forma, cor e tamanho) e adicione o componente **Projectile**. Ele vira o molde. **Proposta:** o molde some no Play; hoje continua visível.
2. Dispare:

```cpp
ON_START { every(0.1f, "fogo"); }                                     // proposta: depende da etapa E6 do plano 113
ON_EVENT { if (event == "fogo") spawn("Tiro", me.pos(), me.forward()); }
```

3. Quem leva o tiro recebe o evento escolhido no componente (exemplo: `dano`). Enquanto a sintaxe nova não chega, o `spawnCopy` que já existe **passará a** disparar pelo caminho leve quando o molde tem Projectile, na direção para a qual o canhão aponta.

**No Inspector, só o que a pessoa quiser usar:**

| Campo | Padrão | Para que serve |
|---|---|---|
| Launch on create | ligado | o tiro já sai andando ao ser criado; desligado, fica parado até o código dar a velocidade |
| Launch force | 20 | força da saída, em metros por segundo |
| Direction X, Y, Z | 0, 0, -1 (a frente na engine, `forwardOf` em `components.hpp:550`; em cena 2D, 1, 0, 0) | para onde sai, seguindo a rotação de quem atira; o tamanho não importa, só a direção |
| Life, Radius | 2 s, 0,15 m | duração e grossura do tiro |
| Gravity | 0 (desligada) | tiro que cai, em múltiplos da gravidade do jogo |
| Bounces, Bounciness | 0 (desligado), 0,8 | quantas vezes ricocheteia e quanto da velocidade sobra |
| Pierce | 0 (desligado) | quantos alvos atravessa |
| Hit event, Damage | vazio, 1 | o que o alvo recebe |
| Hit effect | vazio | partículas ou som no ponto do acerto |
| Max alive, Recycle oldest | 256, sim (hoje: não) | teto na memória; ao encher, reaproveita o mais antigo |

## Por baixo

- **Sem objeto por tiro.** Um tiro é só posição, velocidade, tempo e contadores (tamanho a medir no P1) numa lista contígua por molde, com tamanho reservado no começo do Play. Disparar não aloca, não duplica objeto, não cria corpo físico nem instância de script.
- **Detecção:** cada tiro varre o caminho do quadro com uma consulta da Newtoon (`Raycast` se o raio for pequeno, `SphereCast` se não; `CircleCast` em cena 2D). Por varrer o caminho inteiro, tiro rápido não atravessa parede fina. Tiro não bate em tiro. Quem disparou é ignorado até o tiro sair dele.
- **Ricochete:** reflete na normal do ponto e continua no resto do quadro, com limite de 4 batidas por quadro.
- **Vários núcleos:** as consultas rodam em paralelo com o mundo físico parado (em 2D, depois de uma consulta que prepara a árvore); os acertos são guardados e entregues depois, em ordem fixa, na linha principal.
- **Desenho:** uma malha e um material por molde, desenhados em lote, como as partículas com malha (`submitFxMeshJob`). Sem GPU, o caminho de CPU desenha um por um.
- **Dono do código:** o depósito e o movimento ficam em `projectile_pool.hpp` (biblioteca da engine); as consultas na Newtoon; o editor só liga as partes, em `play_projectiles.cpp` novo. `editor_play.cpp` perde a função atual.
- **Vida:** nasce no Play, some no Stop e na troca de cena. Nada disso é salvo na cena.
- **Limites ditos na ajuda:** o tiro não tem script, filhos nem animação próprios, e não aparece na Hierarchy. Quem precisa disso (míssil teleguiado com script) continua usando `spawnCopy` com um objeto comum.
- **Blocos:** o bloco Spawn do Narrative usa o mesmo caminho, sem bloco novo.

## Etapas

- **P0, testes que falham hoje:** molde com Projectile e `spawnCopy` não cria objeto novo; o tiro anda; acerta uma parede fina a 500 m/s; o alvo recebe o evento uma vez; Stop limpa tudo.
- **P1, tiro reto:** depósito por molde, detecção 3D e 2D, evento no alvo, desenho, entrada no menu de componentes, Inspector.
- **P2, opcionais:** gravidade, ricochete, atravessar, efeito no acerto.
- **P3, medição e exemplo:** cena dos canhões abaixo, ajuda em inglês e português.
- **P4:** a sintaxe `spawn` do [processo 113](113_SINTAXE_INTUITIVA.md) passa pelo mesmo caminho.

## Teste dos canhões

Cena de teste com 20 canhões atirando sem parar contra paredes, alvos que contam os acertos e uma rampa de ricochete. Um canhão de comparação usa o jeito de hoje.

| Medida | Meta |
|---|---|
| Tiros vivos | 1.000, 5.000 e 10.000, 2 minutos cada |
| Tempo por quadro dos tiros com 5.000 vivos | até 1 ms de CPU na máquina do João (meta minha, a confirmar medindo) |
| Memória depois de 2 minutos | igual à do primeiro segundo |
| Alocações ao disparar | zero |
| Acertos contados | iguais aos esperados, e iguais em duas execuções |
| Comparação | mesmo número de tiros com `spawnCopy` de hoje, medido e não estimado |

Print dos canhões para o João.

## Leis e responsabilidade

Leis 13, 28, 46, 47, 74, 136 e 140. Um escritor: quem coordena. Cenas antigas com o componente continuam abrindo; os campos novos entram com os padrões acima.

## Não verificado

A tabela "No código" veio de leitura, não de execução. Não medi o custo da consulta por tiro nem o desenho em lote. Não conferi se a consulta da Newtoon pode rodar em várias linhas ao mesmo tempo com o mundo parado: o P1 confere antes de usar.

---

## Sentença

PROCESSO 115 — Componente Projectile (plano)
SENTENÇA: **REPROVADO**. O cargo não tem "aprovado com condições"; as lacunas abaixo reprovam o plano. Nada de código foi tocado.

**Admissão:** faltam provas reproduzíveis (comandos `git grep`/`rg` e nome dos testes do P0) e a lista de arquivos do réu. Entram como lacunas 14 e 15.

**LEIS**
- 13 cumprida: `editor_play.cpp` 506 linhas; `projectile_pool.hpp` 142 linhas.
- 28 violada: o plano cita a lei (linha 84), mas não diz o que o caminho sem GPU desenha. O 083 diz (`083_PN_ENTITY_MANAGER_PERFIS_E_PROJECTILE.md:42`), o 115 não (linha 53).
- 47 e 56 sem prova: P0 (linha 61) não nomeia arquivo nem teste. Lei 56 trata de correção de OpenGL (`140_LEIS_DE_ENGENHARIA.md:305`); a regra de teste de bug é a 47 (linha 260). CLAUDE.md cita as duas: a defesa deve dizer qual vale aqui.
- 74 violada: P1 otimiza antes de medir. A meta de 1 ms (linha 74) é "meta minha, a confirmar". Falta a medição de base antes de P1.
- 101 violada: o plano chama a 101 de "dono do dado" (linha 84). A Lei 101 (`140_LEIS...md:550`) trata de dado compartilhado entre threads. O plano põe consultas em paralelo (linha 52) e não documenta o acesso (ver item 2).
- 136 violada: o plano não diz o que acontece quando o depósito enche ou o disparo falha (`projectile_pool.hpp:83`: `spawn` devolve inválido sem aviso) nem quando o alvo morre.
- 140: não lida pelo Juiz nesta sentença. Não verificado.

**PROVAS, ITEM 1 (tabela "O que já existe")**
- Confirmado: `ProjectilePool::spawn` só é chamado em `tests/test_projectile_pool.cpp`; o editor só chama `step` (`editor_play.cpp:458`; `play_runtime.hpp:167`). `configure` nunca é chamado no editor, então a capacidade do depósito fica no padrão 256 e não no `maxCapacity` do componente.
- Confirmado: `stepPlayProjectiles` (`editor_play.cpp:457-467`); o callback da linha 458 responde sempre "não acertou".
- Confirmado: não há função de script para disparar (`script_kit.hpp:24`: `ToolComponent` só tem MeshRenderer, AudioSource, ParticleFxComp; `editor_scripts.cpp:397` recusa Projectile).
- Confirmado: não há entrada para adicionar Projectile pelo console (`console_scene_cmds.cpp:74-101`, sem Projectile) nem pelo menu; só pela leitura de cena (`scene_io_misc.hpp:177-187`).
- Confirmado: Inspector (`inspector_panel_components_extra.cpp:191-202`) mostra Speed, Max life, Radius, Pool capacity e Recycle oldest.
- Errado (linha 18): "só anda com `active` ligado e `velocity` preenchida". Nada no código liga `active` (só `pr.active = 0` em `editor_play.cpp:465`), e `loadProjectile` (`scene_io_misc.hpp:177-187`) não lê `active` nem `velocity`. Hoje o componente nunca anda na cena. O plano deve dizer isso.
- Errado (linha 45): "Recycle oldest, padrão Sim". No código o padrão é não (`projectile_pool.hpp:21`; `scene_io_misc.hpp:185`).
- Errado (linha 49): "cerca de 48 bytes". `Slot` tem cerca de 44 bytes (`projectile_pool.hpp:26-34`). Corrigir.
- Errado (linha 29 e 50): "`SphereCast` (newtoon_world.hpp e newtoon_world_query.hpp)". `SphereCast` está em `newtoon_world_cast.hpp:195`; `query.hpp` não o tem. `CircleCast` é implementado em `newtoon_2d_cast.hpp:193`, declarado em `newtoon_2d.hpp:281`.

**PROVAS, ITEM 2 (thread safety das consultas)**
- Seguro: `Raycast` 3D (`newtoon_world_query.hpp:8-30`), `SphereCast`/`Cast` (`newtoon_world_cast.hpp:195-268`) e as `RayQuery`/`Query` das BVH (`newtoon_bvh.hpp:127-136`, `378-`) usam só variáveis locais e leitura de `cache_`. Sem estado mutável nem contador. Não verificado em execução.
- Não é só leitura: `CircleCast` 2D chama `EnsureRayBVH()` (`newtoon_2d_cast.hpp:226`), que reconstrói `rayNodes_` (`mutable`, `newtoon_2d.hpp:894-898`) sob `rayMutex_` (`newtoon_2d.hpp:362-371`). É seguro por mutex e atômico, mas a primeira consulta após mudar caixas (`rayDirty_`, `newtoon_2d.hpp:430`) reconstrói a BVH inteira numa só linha. O plano deve aquecer a BVH antes do paralelo ou dizer por quê não.
- Estatísticas (`newtoon_2d.hpp:164-170`) são escritas só no passo de física, não nas consultas.
- Fora da Newtoon: `ProjectilePool::step` (`projectile_pool.hpp:107-123`) escreve `slots_` e `freeList_` sem trava. Só a consulta pode ir para várias linhas; o depósito fica na linha principal. O plano não diz isso.

**PROVAS, ITEM 3 (quem lê ou escreve ProjectileComp)**
- `components.hpp:672` (salva), `:714` (carrega); `scene_components.hpp:32` (registro "projectile"); `play_snapshot.hpp:62` (captura do Play); `scene_io_misc.hpp:165-187`; `inspector_panel.hpp:132`, `inspector_panel.cpp:81`, `editor_workspace_inspector.cpp:159`, `inspector_panel_components_extra.cpp:191-202`; `editor_play.cpp:457-467` (move Transform, `life`, `active`); `apps/editor/tests/test_play_snapshot.cpp:39-40`.
- Lacuna: o plano não diz qual dos dois fica dono. `ProjectileComp` tem `velocity`, `life` e `active`, e o depósito tem `pos`, `vel`, `life`. São dois donos do mesmo dado (Lei 101).

**PROVAS, ITEM 4 (spawnCopy com molde Projectile)**
- Hoje (`editor_scripts.cpp:323-345`): `duplicate(t,true)` copia o objeto inteiro; `onCreated` empilha "Create:<nome>", "Create:<molde>" e "Create" (`scene_logic.cpp:265-270`); devolve `Entity`. A assinatura não tem direção: `(name, newName, pos)`.
- Errado (linha 33): "o mesmo `spawnCopy` de hoje já dispara pelo caminho leve quando o molde tem Projectile, na direção para a qual o canhão aponta". Não existe caminho leve. A cópia é um objeto completo, com `active=0`, que nunca anda (`editor_play.cpp:460`).
- Errado (linha 25): "some no Play". Nenhum código esconde o molde por causa de Projectile.
- Lacuna: o plano não diz o retorno do caminho leve, o nome da cópia, se "Create" continua disparando por tiro (hoje dispara, `scene_logic.cpp:265`) e o que scripts recebem.
- Não verificado: `ObjectFactory::duplicate` (se copia `ProjectileComp` como a sentença supõe).

**PROVAS, ITEM 5 (o que falta)**
Ausente no plano: 
- (a) morte do alvo no mesmo quadro;
- (b) molde destruído com tiros vivos;
- (c) pausa;
- (d) dois acertos no mesmo quadro (o `onHit` do depósito aceita um por tiro, `projectile_pool.hpp:116`);
- (e) tiro nascendo dentro de corpo (`RayShape` tem `startsInside`, `newtoon_world_query.hpp:204-220`);
- (f) corpos cinemáticos e gatilhos (`PassesFilter`, `newtoon_world_query.hpp:184-193`);
- (g) cena 2D: só cita `CircleCast`, sem Z nem camada;
- (h) ordem de entrega: diz "ordem fixa" (linha 52), sem regra;
- (i) luz e sombra do tiro;
- (j) "quem disparou é ignorado" (linha 50), mas `Slot` não guarda dono (`projectile_pool.hpp:26-34`);
- (k) gravidade e contador de batidas (P2): `Slot` não tem os campos;
- (l) "como reverter": falta a seção.
- Lacuna 14: provas reproduzíveis (comandos e nomes dos testes do P0).
- Lacuna 15: réu (lista de arquivos) e quem edita o quê, arquivo a arquivo.

**PERGUNTAS À DEFESA**
1. `ProjectileComp` fica só com configuração, e `velocity`, `life` e `active` saem dele? Qual é o dono?
2. O caminho leve do `spawnCopy` substitui o objeto ou convive com ele? Qual retorno e qual nome?
3. Teste de bug: Lei 47 ou 56?
4. `recycleOldest` padrão: Sim (plano) ou Não (código)?
5. Paralelismo: a BVH 2D será aquecida antes da fase paralela?

**NÃO VERIFICADO**
Execução (sem build, sem testes, git só leitura); custo da consulta por tiro; `ObjectFactory::duplicate`; se `Stop` chama `PlayRuntime::clear` (`play_runtime.hpp:183` define; quem chama não foi conferido); desenho em lote (`fx_particles.cpp`); texto da Lei 140.

**DENÚNCIAS FORA DO PROCESSO**
- `083_PN_ENTITY_MANAGER_PERFIS_E_PROJECTILE.md:42` diz que o SoftRenderer desenha os tiros ativos. Nada lê o depósito, então é falso.
- `PRESENTE_DE_NATAL.md:80` diz que `stepPlayProjectiles` foi entregue no 083. A função só move Transform.

**COMO REVERTER**
Nada de código mudou; a sentença só acrescenta texto a este arquivo e uma linha ao LIVRO. Para desfazer: apagar esta seção e a linha 115 do LIVRO.

---

## Versão 2 (30/12/2026): respostas ao Juiz

Onde a versão 2 diverge da 1, vale a 2.

**Correções aceitas:** ninguém liga `active` nem carrega `velocity`, então nem o objeto com o componente anda hoje. `SphereCast` está em `newtoon_world_cast.hpp:195`. O tamanho por tiro será medido e escrito no fim do P1, não estimado. "Caminho leve", "some no Play" e o novo padrão de "Recycle oldest" são **propostas**; hoje `spawnCopy` cria um objeto completo e o padrão no código é "não".

**Dono do dado:** só `ProjectilePool` guarda posição, velocidade e tempo. O componente passa a ter apenas a configuração; `velocity`, `life` e `active` saem dele. Eles não são salvos na cena, então nenhum arquivo antigo muda. Um componente salvo sem os campos que entram (gravidade, ricochete, atravessar, evento, dano, efeito, empurrão) abre com eles desligados e mantém o seu `recycleOldest`.

**Linhas de execução:** a fase 1 (consultas) roda em paralelo e só lê o mundo e o próprio tiro; escreve num resultado por tiro. A fase 2 (mover, matar, criar, entregar acertos) roda só na linha principal, na ordem do depósito. Em 2D a primeira consulta pode refazer a árvore sob trava (`EnsureRayBVH`): uma consulta é feita antes, na linha principal, para que as outras só leiam.

### O que acontece em cada caso

| Caso | Regra |
|---|---|
| `spawnCopy` de molde com Projectile | dispara; não cria objeto, não devolve objeto, não envia o evento "Create". O nome pedido é ignorado, com aviso único no Console. Molde com script: o script não roda nos tiros, com aviso único |
| Molde sem Projectile | nada muda |
| Molde no Play | fica desativado; o Stop devolve como era |
| Molde apagado com tiros vivos | os tiros daquele molde somem no mesmo quadro |
| Alvo apagado no mesmo quadro | cada evento confere se o alvo está vivo antes de entregar; o tiro morre do mesmo jeito |
| Dois tiros no mesmo alvo no quadro | dois eventos, na ordem do depósito |
| Um tiro que atravessa | cada alvo recebe uma vez; o tiro lembra só o último atingido |
| Nasce dentro de um corpo | se for de quem disparou, ignora até sair; se for de outro, acerta na hora, no ponto de saída do cano |
| Gatilhos | ignorados, como nas consultas de script |
| Corpo cinemático ou estático | conta como alvo e ricocheteia; a velocidade do corpo não passa para o tiro |
| Objeto sem corpo físico | não é atingido; a ajuda diz isso |
| Pausa e tela de carregamento | o tempo dos tiros para junto com a física |
| Depósito cheio | com reciclagem, some o mais antigo; sem, o disparo é recusado e avisado uma vez |
| Cena 2D | usa o mundo 2D se o molde tiver `RigidBody2D` ou a cena for 2D; o tiro anda em X e Y |
| Luz e sombra | recebe luz; não projeta sombra, para ser leve |

**Quem disparou:** o objeto do script que chamou, ou o objeto que recebeu o evento no Narrative.
**Gravidade:** a do mundo físico vezes o campo Gravity. **Ricochete:** até 4 batidas por quadro; depois disso o tiro para ali e continua no quadro seguinte. Tiro com velocidade zero, ou valor que não é número, é recusado com aviso.

### Leis e testes

Leis pelo texto do documento das 140: 13, 28, 46, 47, 74, 136 e 140. O número das leis de dono do dado e de OpenGL que o Juiz corrigiu não é mais citado.

Testes: `tests/test_projectile_pool.cpp` ganha gravidade, ricochete, atravessar e reciclagem; `apps/editor/selftest_projectile.hpp`, suíte `play`, cobre cada linha da tabela acima, 3D e 2D. Todos escritos antes. Os cinco do P0 têm de falhar no código de hoje. Medição pela cena dos canhões: 5 execuções, mediana e p95, comando e números gravados aqui.

**Reverter:** `play_projectiles.cpp` e a chamada em `spawnCopy` são os únicos pontos de ligação. Tirar os dois devolve o comportamento de hoje, e cenas salvas com os campos novos continuam abrindo.

---

## Acréscimo do João (30/12/2026): empurrar o alvo

> O projectile pode também empurrar objetos fisicamente, acessando o newtoon do objeto colidido e empurrando, mas isso deve ser algo opcional no componente, com um parâmetro de força que o tiro tem

- **No componente:** campo **Push force**, padrão 0 (desligado). Com 0 o tiro não escreve nada no mundo físico.
- **Como age:** um impulso único no ponto do acerto (função nova na Newtoon, `AddImpulseAtPoint`), na direção em que o tiro voava, no corpo Newtoon do alvo. Acertar fora do centro também faz o objeto girar. O mesmo valor empurra menos um objeto mais pesado.
- **Quando:** na fase 2, na linha principal, depois das consultas e na ordem do depósito. As consultas em paralelo continuam só lendo. O corpo empurrado acorda e se move a partir do passo de física seguinte.
- **Quem é empurrado:** só corpo dinâmico, 3D ou 2D. Parede e corpo cinemático não se movem. Membro de ragdoll e carro são corpos dinâmicos e recebem o impulso como qualquer outro.
- **Ricochete e atravessar:** empurra uma vez a cada acerto.
- **Limite:** valor que não é número, infinito ou negativo vira 0 ao carregar e no Inspector.
- **Etapa:** P2, com os outros opcionais.
- **Testes antes:** caixa parada anda na direção do tiro; caixa com o dobro da massa ganha metade da velocidade; acerto fora do centro gira; Push 0 não mexe nem acorda o corpo; parede não se move; corpo que dormia acorda; duas execuções dão o mesmo resultado; versão 2D.
- **Cena dos canhões:** um dos canhões derruba uma pilha de caixas. Medir com e sem empurrão, porque manter muitos corpos acordados custa mais na física do que o próprio tiro.

---

## Segunda sentença (30/12, Haiku): versão 2 e acréscimo do João

SEGUNDA SENTENÇA: **REPROVADO**. A versão 2 resolve a maior parte das lacunas, mas restam quatro, e a versão 2 cria duas contradições.

**Verificado no código**
- Stop chama a limpeza do PlayRuntime: `editor_play_lifecycle.cpp:106` (`play.clear()`), que zera `projectilePool` (`play_runtime.hpp:183`). Também no Play (`editor_play_lifecycle.cpp:43`).
- `velocity`, `life` e `active` podem sair do componente: o retrato do Play é em memória e tipado (`play_snapshot.hpp:20-21`, `69-84`), sem tamanho nem versão gravados. A cena salva não tem esses campos (`scene_io_misc.hpp:165-187`). O JSON do retrato (`play_snapshot.hpp:170-175`) passa por `saveAllEntities`, então também não os inclui.

**Lacunas da sentença anterior**
- Resolvidas: Lei 28 (linha 200, caminho de CPU); Lei 47 no lugar da 56 e Lei 56 fora (linha 207); Lei 101 (linhas 180, 221: fase 1 só lê, fase 2 na linha principal); Lei 136 (linhas 190, 198, 203); os itens (a) a (l) da tabela de casos; "como reverter" (linha 211); caminho leve e padrão do `recycleOldest` marcados como proposta (linha 176).
- Não resolvidas (lacuna):
  1. Lei 74: o plano não exige medição de base antes do P1. Linha 176 mede o tamanho "no fim do P1". Tem de haver medição de base, em P0.
  2. Provas reproduzíveis: linha 61 (P0) continua sem nome de arquivo nem de teste, e falta o comando de cada prova.
  3. Quem lê ou escreve o componente (item 3): o plano não diz que a lambda de `editor_play.cpp:457-467` (que lê `velocity`, `life` e `active`) é substituída por `play_projectiles.cpp`.
  4. Impulso no ponto (acréscimo do João): não existe função pública de impulso num ponto. `AddImpulse` é linear e ajusta só a velocidade (`newtoon_types.hpp:264-268` em 3D; `newtoon_2d.hpp:112-116` em 2D). `AddTorque` é acumulador de torque, não impulso instantâneo (`newtoon_types.hpp:258-262`; `newtoon_2d.hpp:106-110`). O giro do acerto fora do centro, exigido na linha 220, não tem API. O plano precisa dizer como calcula (r x J com a inércia inversa) ou pedir à Newtoon uma função de impulso no ponto, que é o caminho certo porque recurso importante nasce na biblioteca.
- Acréscimo: o empurrão fica seguro se passar pelos auxiliares do editor (`play_body_sync.cpp:100-112`, que tratam corpo 2D, corpo fora do raio com `savedVel` e acordar com `wake`), e não direto no Newtoon. A Newtoon aceita escrita externa entre passos (`newtoon_2d.hpp:64`). O plano não diz isso.

**Contradições novas**
- Linha 200: "desenhado pelo caminho de CPU, um por um" contra "desenho em lote" (linha 53). Dizer qual vale no caminho sem GPU.
- Linha 25: "some no Play" continua afirmado como fato no texto da versão 1; a versão 2 diz que é proposta (linha 176). Corrigir o texto da versão 1.
- Linha 178: "campos novos" deveria ser "campos removidos".

**Perguntas à defesa**
1. Medição de base (Lei 74): em qual etapa, e com que cena?
2. Impulso no ponto: a Newtoon ganha função pública, ou o editor calcula o giro?
3. Quais são os nomes dos arquivos e testes do P0?

**Não verificado:** execução e testes; o custo do empurrão; a ordem exata da fase 2 em relação ao passo de física seguinte (só lida).

**Como reverter:** apagar esta seção. Nada de código mudou.

---

## Versão 3 (30/12/2026): respostas à segunda sentença

- **Impulso num ponto:** confirmado, a Newtoon só tem o impulso reto (`AddImpulse`). O recurso nasce na biblioteca dona: `AddImpulseAtPoint(impulso, ponto)` em `newtoon_types.hpp` e `newtoon_2d.hpp`, com testes próprios na Newtoon (centro não gira; fora do centro gira para o lado certo; massa e inércia; corpo não dinâmico ignora; acorda o corpo). O editor chama por um auxiliar ao lado dos que já existem em `play_body_sync.cpp`. Depois, copiar para a pasta da biblioteca, como de costume.
- **Desenho:** com GPU, em lote. O "um por um" vale só para o caminho de CPU, usado sem GPU.
- **"Some no Play"** é proposta deste plano; hoje o molde continua visível.
- **Campos:** saem `velocity`, `life` e `active`; entram gravidade, ricochete, atravessar, evento, dano, efeito e empurrão. Ao voltar atrás, os campos que entraram são ignorados na leitura.
- **O que é substituído:** a função `stepPlayProjectiles` inteira (`editor_play.cpp:457-467`), com a lambda que responde sempre "não" e o laço que move o `Transform`.
- **Medição de base, antes do P1:** a cena dos canhões roda primeiro com o `spawnCopy` de hoje, em 100, 500 e 1.000 tiros vivos, e os números entram aqui.

| Prova | Arquivo e nome | Comando |
|---|---|---|
| Depósito | `tests/test_projectile_pool.cpp`: `projectile_gravity_falls`, `projectile_bounces_and_loses_speed`, `projectile_pierces_n_targets`, `projectile_recycles_oldest` | `ctest --test-dir out -C Release -R projectile` |
| Impulso | testes da Newtoon: `impulse_at_center_does_not_spin`, `impulse_off_center_spins`, versões 2D | `ctest --test-dir out -C Release -R newtoon` |
| P0 no Play | `apps/editor/selftest_projectile.hpp`: "copy of a projectile creates no object", "shot moves", "shot at 500 m/s hits a thin wall", "target gets the event once", "Stop clears every shot" | `ToolEditor.exe --selftest --selftest-suite play` |
| Canhões | `tools/testes/canhoes.py`, que gera a cena, abre o editor, mede e imprime a tabela | `python tools/testes/canhoes.py --tiros 5000` |

---

## Terceira sentença (30/12, Haiku): versão 3

TERCEIRA SENTENÇA: **REPROVADO**. A versão 3 fecha as lacunas de prova, mas o corpo do plano continua com os erros apontados, e um ponto está sem prova.

**Fechado pela versão 3**
- Impulso num ponto: API proposta na Newtoon (`AddImpulseAtPoint`), com testes nomeados e comando (linhas 266, 276). Plano aceito.
- Lei 74: medição de base antes do P1, com `spawnCopy` de hoje em 100, 500 e 1.000 tiros (linha 271). Plano aceito; os números ainda não existem.
- P0 e depósito: arquivos, nomes de teste e comandos (linhas 275-277). Aceito.
- Lambda de `editor_play.cpp:457-467` substituída (linha 270). Aceito.

**Ainda aberto**
1. Corpo do plano contradiz a versão 3, e a versão 3 não substitui o texto. Linha 25: "some no Play" como fato. Linha 33: "já dispara pelo caminho leve" como fato. Linha 84: "101 (dono do dado)" e "56 (teste antes)", que a sentença já corrigiu. Linha 178: "campos novos". Linha 200: "um por um" contra o lote da linha 53 (a versão 3 esclarece, linha 267, mas o corpo não muda). Um plano não pode ter duas versões de um fato: reescrever o corpo.
2. `ToolEditor.exe --selftest-suite play` (linha 277): `--selftest` existe (`apps/editor/selftest.cpp`); `--selftest-suite` não foi achado no código. Não verificado.

**Como reverter:** apagar a seção "Terceira sentença" e a versão 3 do 115. Nada de código mudou.

---

## Quarta sentença (30/12, Haiku): corpo reescrito

QUARTA SENTENÇA: **APROVADO no plano**. Sem código, sem build, sem execução.

- Corpo conferido nos pontos abertos: linha 25 (molde some marcado como proposta), linha 33 (caminho leve não aparece como fato), linha 84 (lista de leis sem 101 e 56), linha 53 (desenho em lote com GPU; caminho de CPU um por um), linha 178 (sem "campos novos" ambíguo na definição). Nenhum dos cinco pontos contradiz a terceira sentença.
- `--selftest-suite` existe: `apps/editor/editor_main_boot.hpp:59` e `apps/editor/selftest.hpp:18`.
- Medições (Lei 74), contagens e os números de canhões ainda não existem: são etapas do P0 e do P1, com comando e critério nomeados. Não entram como prova do plano.

**Como reverter:** apagar a seção "Quarta sentença" do 115. Nada de código mudou.

---

## Acréscimo do João (30/12/2026): força ao criar

> No campo do componente projectile, adicione a opção de já ter força ao criar, colocando um valor e x y ou z. Ou o usuário coloca no código ao criar.

- **No componente:** `Launch on create`, `Launch force` e `Direction X, Y, Z` (tabela do Inspector acima). O `Speed` que já existe vira `Launch force`; cenas salvas continuam lendo o valor antigo.
- **No código:** a velocidade dada ao criar vale no lugar da do componente. Três formas, todas propostas:

```cpp
spawn("Tiro", me.pos());                          // usa a força e a direção do componente
spawn("Tiro", me.pos()).launch(30, 0, 5, 0);      // força 30, direção x y z
spawn("Tiro", me.pos()).body.velocity(0, 5, 30);  // velocidade completa em x y z
```

- **Direção:** segue a rotação de quem atira. No código, `launch` usa os eixos do mundo, como as outras funções de velocidade.
- **Por que m/s:** o tiro não tem massa nem corpo físico, então "força" aqui é a velocidade de saída. A força que ele passa ao alvo é outro campo, `Push force`.
- **Casos:** desligado e sem código, o tiro fica parado, mas ainda acerta quem encostar nele, até o fim do Life. Direção 0, 0, 0 com força é recusada, com aviso único. Valor que não é número também.
- **Etapa:** os campos entram no P1; `launch` entra no P4, com a sintaxe do processo 113. Até lá o P1 dá aos scripts uma função que recebe molde, ponto e velocidade.
- **Testes antes:** sai na direção do componente com quem atira girado; o código vence o componente; desligado fica parado; cena antiga com `speed` mantém o valor; direção zero avisa e não dispara.

---

## Quinta sentença (30/12, Haiku): força ao criar

QUINTA SENTENÇA: **REPROVADO**. A seção "força ao criar" e a tabela do Inspector são coerentes entre si, mas o padrão da direção está errado.

- **Frente da engine é -Z.** `apps/editor/components.hpp:549-553` (`forwardOf`) usa `(0, 0, -1)` como "para frente". `selftest_play.cpp:53` confirma. O padrão `Direction X, Y, Z = 0, 0, 1` (linha 41) aponta para trás do objeto. Corrigir para `0, 0, -1` em espaço local, ou dizer que o padrão é o `forward()` do objeto.
- **Conflito com o depósito.** `engine/scene/include/tool/scene/projectile_pool.hpp:93` cai para `+Z` quando a direção é zero. O plano (linha 330) diz que direção zero é recusada. A versão atual do código não recusa, e o plano não diz que muda o depósito.
- **Assinatura da função do P1 não nomeada.** Linha 331 diz "uma função que recebe molde, ponto e velocidade", sem nome nem assinatura. Linhas 323 a 325 mostram `spawn(...)` devolvendo um objeto, mas a segunda sentença diz que `spawnCopy` não devolve objeto. Nomear a função do P1 e dizer se `spawn` do 113 é a mesma.
- **Migração:** `Speed` vira `Launch force` e cenas antigas leem `speed` (`scene_io_misc.hpp:181`). Correto.
- **Testes:** linha 332 nomeia os casos, sem arquivo nem comando. Nomear, como nas outras provas (linhas 275-277).

**Como reverter:** apagar a seção "Quinta sentença" do 115. Nada de código mudou.

---

## Versão 4 (30/12/2026): respostas à quinta sentença

- **Direção:** padrão `0, 0, -1` nos eixos de quem atira (linha 41, corrigida antes desta sentença).
- **Direção zero:** `ProjectilePool::spawn` deixa de cair para +Z (`projectile_pool.hpp:93`) e devolve um tiro inválido; quem chama avisa uma vez, com `TOOL-S050`.
- **Códigos reservados** (faixa S050, longe da usada pelo processo 113): `TOOL-S050` direção zero ou valor que não é número; `TOOL-S051` depósito cheio, disparo recusado; `TOOL-S052` molde com script, nome pedido para a cópia ou uso do tiro como objeto. Cada um avisa uma vez por molde e entra em `ERROS_SCRIPT.md` no P1.
- **Função do P1 para scripts:** `int (*fireProjectile)(void* host, const char* source, const float* pos3, const float* velocity3)`, no fim da tabela de `native_script_api.hpp`, antes de `structSize`. `velocity3` nulo usa a força e a direção do componente. Devolve 1 se disparou. Ela aumenta a versão da API em um; os scripts são recompilados.
- **O que `spawn` devolve no P4:** um pedido de disparo que vale só naquela linha (`launch`, `body.velocity`), e não um objeto. O disparo acontece no fim do quadro, já com esses valores. `obj()`, `send()` e `var()` sobre um tiro avisam que tiro não é objeto. `spawnCopy` continua sem devolver nada.
- **Testes da força ao criar:** em `apps/editor/selftest_projectile.hpp`, suíte `play`: "launch follows the shooter rotation", "velocity from code wins over the component", "launch off keeps the shot still", "old scene keeps its speed", "zero direction is refused". Comando: `ToolEditor.exe --selftest --selftest-suite play`. Em `tests/test_projectile_pool.cpp`: `projectile_zero_direction_is_refused`.

---

## Sexta sentença (30/12, Haiku): versão 4

SEXTA SENTENÇA: **REPROVADO**, por uma lacuna só.

- Direção padrão `0, 0, -1`: conferido (linha 41).
- Direção zero: a mudança em `projectile_pool.hpp:93` está dita (linha 353).
- Função do P1: `fireProjectile` com assinatura, no fim da tabela de `native_script_api.hpp`, antes de `structSize` (linha 133). Conferido.
- Disparo do P4: `spawn` devolve pedido de disparo, não objeto (linha 355). `spawnCopy` continua sem retorno. Conferido.
- Testes: arquivo, nomes e comandos (linhas 356 e 275-277). Conferido.
- **Lacuna:** o aviso de direção zero usa `TOOL-xxx` "reservado no P1" (linha 353). Lei 37 e 38 pedem código concreto com contexto. Nomear o código agora, sem deixar para o P1.

**Como reverter:** apagar a seção "Sexta sentença" do 115. Nada de código mudou.

---

## Sétima sentença (30/12, Haiku): códigos TOOL-S050 a S052

SÉTIMA SENTENÇA: **APROVADO no plano**. Sem código, sem build, sem execução.

- `TOOL-S050`, `S051` e `S052` (linha 354) não aparecem em nenhum arquivo fora do 115. Não há colisão com os códigos de script existentes (`TOOL-S005`, `S010`, `S011`, `S015`).
- Cada código diz o que avisa, uma vez por molde, e entra em `ERROS_SCRIPT.md` no P1.

**Como reverter:** apagar a seção "Sétima sentença" do 115. Nada de código mudou.

---

## Acréscimo do João (30/12/2026): destruir ao colidir e filtros

> O projectile deve ter a opção de destroy on collide, pra não ficar infinito por ai, isso ja vem ativado por padrão no componente, mas também coloque a opção de timer para destruir depois de colidir ou só destruir ou colidir com objeto de layer x ou id x.

| Campo | Padrão | O que faz |
|---|---|---|
| Destroy on collide | **ligado** | o tiro some ao acertar |
| Destroy delay | 0 s | com valor, o tiro para no ponto do acerto e some depois desse tempo |
| Collide with | Everything | com quem o tiro bate: tudo, camadas, tag ou objetos escolhidos. O resto ele atravessa como se não existisse, sem evento nem empurrão |
| Destroy on | Anything hit | entre os que ele bate, em quais ele some: qualquer um, camadas, tag ou objetos escolhidos |

**"Destruir" é devolver ao depósito**, para o próximo disparo reaproveitar. Não apaga objeto nem memória.

- **Nunca infinito:** o `Life` vale sempre, mesmo com `Destroy on collide` desligado. Não existe a opção "sem fim": o menor dos dois tempos vence.
- **Com ricochete:** bater gasta um ricochete; `Destroy on collide` age quando eles acabam. Acertar alguém da lista `Destroy on` some na hora, mesmo com ricochetes sobrando, se a lista não for "Anything hit".
- **Com atravessar (Pierce):** o mesmo, com a contagem de alvos.
- **Desligado, sem ricochete nem atravessar:** o tiro para onde bateu e fica até o fim do `Life`. Parado assim, não acerta mais ninguém.
- **Durante o Destroy delay:** o tiro fica visível e parado no ponto. Se o alvo se mexer, o tiro **não acompanha**; grudar no alvo fica fora deste plano. Um evento e um empurrão só, no momento do acerto.
- **Id:** o Inspector escolhe objetos da cena pela lista, guardando a referência do objeto, e não o número interno, que muda a cada abertura. Cópias criadas no Play não têm como estar na lista: para elas, usar camada ou tag.
- **Custo:** camada, tag e objeto são conferidos depois do acerto; se o tiro não servir, a consulta continua dali. O limite de 4 continuações por quadro vale para os três filtros (Versão 5).
- **Etapa:** `Destroy on collide` e `Life` no P1. `Destroy delay` e os filtros no P2.
- **Testes antes** (`apps/editor/selftest_projectile.hpp`, suíte `play`): "destroyed on collide by default", "delay keeps the shot still and then removes it", "filtered layer is crossed without event", "destroy only on the chosen layer", "destroy only on the chosen object", "life ends a shot that never hits", "bounces run out before it is destroyed".
- **Cena dos canhões:** um canhão atira para o céu, sem alvo. O número de tiros vivos tem de parar de crescer depois do `Life`.

---

## Oitava sentença (30/12, Haiku): destruir ao colidir e filtros

OITAVA SENTENÇA: **REPROVADO**, por duas lacunas.

- **(a) Camada de física não existe no componente.** A Newtoon tem camada por forma (`newtoon_types.hpp:282`, `uint32_t layer`) e máscara na consulta (`newtoon_types.hpp:172`, `RaycastFilter::layerMask`). O editor não expõe camada em `PhysicsComp` (`components.hpp:281-294`), `SolidBodyComp` (`:298-305`) nem `RigidBody2DComp` (`:310-319`). "Collide with camadas" precisa de campo novo nesses componentes, com a ponte até a forma Newtoon. O plano não diz isso.
- **Ambiguidade de "camada":** o projeto tem três sistemas: camada de física (acima), `RenderLayer` (`CameraComp::layerMask`, `components.hpp:260`) e `SceneLayer` (`SceneLayerComp`, `editor_workspace_hierarchy.cpp:151`). A linha 395 não diz qual. Escolher um e dizer.
- **(b) Referência de objeto salvo.** Não existe id persistente na cena. `ComponentId id` (`engine/scene/include/tool/scene/scene.hpp:79`) é de componente. A cena grava `parent` como índice (`tests/data/scene_file_reference.txt`, campo `"parent":0`). O plano diz "guardando a referência do objeto, e não o número interno", mas não há referência estável. Falta criar um id gravado na cena, com regra para cena antiga sem ele.
- **Coerência com o resto:** "Life vale sempre" (linha 400) e "Destroy on collide ligado" (linha 393) batem com o plano. Linha 406 mistura o limite de 4 batidas com a repetição da consulta de filtro; separar.

**Como reverter:** apagar a seção "Oitava sentença" do 115. Nada de código mudou.

---

## Versão 5 (30/12/2026): respostas à oitava sentença

- **"Camada" quer dizer a camada da Hierarchy** (`SceneLayerComp`, `scene_layers.hpp`), a que tem nome, aparece em abas e já é gravada na cena com número que nunca se repete. A RenderLayer é de câmera e não entra. Não será criada uma terceira camada, só de física: seria mais um conceito para quem cria o jogo.
- **Consequência no custo:** o filtro por camada é conferido **depois** do acerto, como tag e objeto, e a consulta continua dali. O texto anterior, que o punha dentro da consulta (`layerMask`), está superado: essa camada existe na Newtoon, mas o editor não a oferece. O limite de 4 continuações por quadro vale para os três filtros. Atravessar mais do que isso no mesmo quadro continua no quadro seguinte, do ponto em que parou, sem pular ninguém.
- **Id de objeto:** não há id fixo na cena. A escolha é gravada como o `parent` já é: na memória, a referência do objeto; no arquivo, a posição dele na lista, refeita a cada gravação e leitura. Objeto apagado sai da lista. Se a lista ficar vazia, o Inspector avisa e o filtro não aceita ninguém, em vez de virar "tudo". Até 8 objetos por componente.
- **Copiar para outra cena:** a referência não vai junto; o Inspector mostra a lista vazia com o mesmo aviso.
- **Testes a mais:** "chosen object survives save and load after reorder", "chosen object survives undo and Play/Stop", "deleted chosen object matches nobody", "crossing five filtered bodies in one frame still hits the sixth".

---

## Nona sentença (30/12, Haiku): versão 5

NONA SENTENÇA: **APROVADO no plano**. Sem código, sem build, sem execução.

- Camada = Hierarquia: `SceneLayerComp` em `apps/editor/scene_layers.hpp:32`, com `SceneLayers` (`:27`) e `next` gravado (`apps/editor/scene_layers.hpp`, cena de amostra com `"next":3`). Conferido. Não há camada de física nova.
- Filtro depois do acerto: conferido; o texto que o punha dentro da consulta foi corrigido no corpo (linha 406).
- Objeto gravado como `parent`: conferido. `components.hpp:732-742` grava a posição na lista e `components.hpp:755-756` lê. Mesmo padrão, então a regra é a já usada pela cena.
- Resíduo no corpo: linha 406 contradizia a versão 5; corrigido nesta sentença, com a nota da versão 5.

**Como reverter:** apagar a seção "Nona sentença" do 115 e restaurar a linha 406 da versão anterior. Nada de código mudou.

## Acréscimo do João (30/12/2026): tiro que sai do cenário

> se o tiro sair do cenário para o infinito, então é apagado

- Além do `Life`, o tiro volta ao depósito quando se afasta mais que `Max distance` do ponto do disparo. Padrão: 500 m. O valor aparece no Inspector.
- Vale sempre, mesmo com `Destroy on collide` desligado, e não gera evento de acerto. Etapa P1.
- Custo: uma comparação de distância ao quadrado por tiro, no laço que já existe.
- **Teste antes:** "a shot past max distance goes back to the pool".

---

## Etapa P1 programada (31/12/2026, sem build ainda)

- **Feito:** `apps/editor/play_projectiles.cpp` (disparo, acerto, evento, desenho), `ProjectilePool::advance` na biblioteca, campos `direction`, `maxDistance`, `launchOnCreate`, `destroyOnCollide` e `hitEvent`, entrada em Resources, Inspector, console, dicas em três idiomas. `spawnCopy` e o bloco Spawn do Narrative disparam quando o molde tem Projectile.
- **Diferenças do plano:** as consultas rodam em série, e não em paralelo (medir antes, lei 74). `fireProjectile` na API dos scripts fica para depois, porque muda a versão da API. `Recycle oldest` continua desligado por padrão. Sem posição, o tiro sai de quem disparou. Quem disparou é ignorado o tempo todo. O tiro não aparece no ray tracing nem no desenho por CPU.
- **Falta (P2):** gravidade, ricochete, atravessar, empurrão, efeito no acerto, atraso para destruir e filtros por camada, tag e objeto. **Falta (P3):** cena dos canhões e medição.
- **Testes:** 8 em `tests/test_projectile_pool.cpp` (4 já existiam), e `apps/editor/selftest_projectile.hpp`, suíte `play`. **Ainda não rodados.**
