# Processo 126: IA de líder e seguidores

**Aberto em:** 31/12/2026. **Situação:** plano pronto, sem código. Aguarda sentença. **Commit-base:** `61ecf29`, com lote não commitado na bancada.
**Plano julgado:** [`docs/flow/046_IA_LIDER_E_SEGUIDORES.md`](../flow/046_IA_LIDER_E_SEGUIDORES.md).

## Pedido do João (falado, transcrito)

> toda vez que tem um inimigo com a IA já embutida nele, eu quero que ele tenha [...] níveis de inteligência. E isso seja completamente aleatório. [...] o zumbi inteligente ele assume mais o papel de perseguidor de fato e os outros que são menos inteligentes acabam seguindo ele. Para poupar cálculo, poupar processamento [...] funcionaria como que fosse uma área.

Depois: um componente modular para esse personagem, que o Entity Manager possa pôr nas cópias iguais quando houver mais de uma. Nome: algo como "Chaser NPC", com "Follower NPC". **Só plano:** nada será programado agora.

## Conferido por quem coordena

- `followTrail` (`engine/ai/include/tool/ai/systems.hpp:179`), `hashAgent` (`rng.hpp:39`) e `Editor::spawnCopy` (`editor_scripts.cpp:337`) existem.
- As medições citadas (0,115 e 0,503 ms com 10 mil) estão no processo 116.
- O nome do componente mudou de `GroupMind` para `ChaserNpc` depois da entrega do Flow.

## Dúvidas de quem coordena

1. O pedido é poupar processamento, e o plano admite que na perseguição o ganho pode ser zero ou negativo, porque hoje perseguir é barato. O zumbi do FPS se move por script e física, não por `engine/ai`: o plano mede o custo certo? A linha de base deveria incluir o caminho que o jogo usa de verdade?
2. A tabela da seção 7 dá ao nível 1 "nunca líder" e o nível é sorteado de 0 a 3. O que acontece numa área em que só saíram níveis 0 e 1 e o jogador está ao lado deles? O João pediu "o mais inteligente assume": o relativo, não um mínimo absoluto.
3. A seção 9 manda perguntar "Decisão do João (seção 12)", mas as perguntas estão na 18.
4. "Completamente aleatório" combina com semente fixa padrão 1, que dá a mesma horda em toda partida?

## Limites do julgamento

Só o plano. Sem build, sem código. Leis principais: 3, 5, 13, 47, 56, 74 e 136.

## Sentença

PROCESSO 126 — IA de líder e seguidores (plano 046)
SENTENÇA: REPROVADO
LEIS: 3 — violada: plano com 274 linhas e 26 KB, longe de 2 páginas; sem estimativa grosseira (nenhuma linha com "estimativa"). 13 — cumprida: `group.hpp` novo; `systems.hpp` tem 442 linhas. 15 — não reconferida neste julgamento (vem do 116, `engine/CMakeLists.txt:18`). 74 — cumprida no plano: G0 mede antes de G1, com 400 zumbis. 5, 47, 56 — não se aplicam (sem OpenGL, sem correção de bug). 136 — sem violação aparente.
PROVAS: símbolos conferidos pelo bot (`show`): followTrail (systems.hpp:179), chase (165), steer (222), tick (360), patrol (106), stateHash (425), hashAgent (rng.hpp:39), hashU01 (42), Pcg32 (11), forNeighbors (spatial_grid.hpp:54), FollowTrail (components.hpp:23), ChaseTarget (22), TrailPool (56-69), Snap (wb_ai_runtime.hpp:87-102), syncTransforms (16-24), ProxyDesc (entity_manager.hpp:328-330), groupFor (651). spawnCopy: templateName na 344, duplicate na 345 (editor_scripts.cpp).
PERGUNTAS À DEFESA:
1. Medição: NÃO. O bench (`ai_bench`) mede só `engine/ai`. Fora de `engine/ai` e do bench, `AgentPose` só aparece no editor (world_builder_cmds.hpp, selftest_content.cpp, carros e pedestres). Não achei no repositório o zumbi do jogo usando `engine/ai`; a Horda roda por script com `spawnCopy` (025, linha 177). Condição: G0 inclui a linha de base do caminho real (400 zumbis com Horda, medida como 025 E0) antes de G1, e o plano declara que o ganho em perseguir pode ser zero.
2. Área só com nível 0 e 1: NÃO respondido. A seção 7 diz que nível 0 e 1 nunca são líder e não percebem o alvo; a seção 8 só aceita líder de nível 2 ou 3. Logo, um grupo de 0 e 1 com o jogador ao lado não reage. Isso não é o "o mais inteligente assume" do João, que é relativo. A correção muda o pedido: CONSULTA AO JOÃO (ver lacuna 3).
3. Referência da seção 9: CORRIGIDA por mim. "seção 12" virou "seção 18, pergunta 3". A pergunta 3 é a da cópia sozinha.
4. Semente fixa 1 (seção 5, `seed` padrão 1): SIM, dá a mesma horda em toda partida. "Completamente aleatório" não se cumpre por padrão. Condição: ver lacuna 2.
LACUNAS (condição de conserto):
1. Lei 3: reduzir o plano a 2 páginas, com objetivo, escopo, riscos, critérios e uma seção "Estimativa" curta (horas por etapa). Seções 14 (sintaxe), 15 (blocos) e 19 (pesquisa) saem para planos próprios ou anexo.
2. Semente: trocar em seção 5 "`seed` (padrão 1)" por "`seed` (padrão 0 = sorteada a cada Play a partir de `AiClock.seed`, gravada na cópia ao sortear; outro valor = fixa e repetível)". Incluir teste `group_seed_zero_varies_per_play`.
3. Área sem nível 2 ou 3 (dúvida 2): escolher, com o João: (a) líder relativo, o de maior nível da área, mesmo nível 0 ou 1, que então precisam perceber o alvo (muda a tabela da seção 7); ou (b) absoluto, com o texto "área sem nível 2 ou 3 não persegue; o jogador passa sem reação". Recomendação: (a), porque é o pedido literal. Teste: `group_all_low_area_has_leader_when_relative`.
4. Hash (achado novo, seção 9/13 G1): o plano manda "uma parte a mais no hash". `stateHash` soma `parts[9]` e faz fnv sobre `sizeof(parts)` (systems.hpp:427-431). Uma décima parte muda o hash de toda cena, mesmo sem o componente, e o teste `group_hash_unchanged_without_component` falha por construção. Condição: somar o termo do ChaserNpc fora do array, só se `storageCount<ChaserNpc>() > 0`.
5. Contradição de área: seção 7 manda nível 0 entrar no grupo a 8 m; seção 8 define área a 10 m para qualquer nível. Condição: uma distância só, dita na seção 8.
NÃO VERIFICADO: build, testes e medições (nada rodado, como pedido); `Entity` como líder no snapshot (seção 20); cobertura real de 025 E3 e E4 (só li o cabeçalho e as linhas 103-106, 169-177, 191, 213); `forRadius` é futuro (021 IA3, correto); cenas de FPS fora do repositório; custo do IDM (systems.hpp:293-355, não lido).
CORREÇÕES FEITAS no plano 046 (docs/flow/046_IA_LIDER_E_SEGUIDORES.md), só referência:
- linha 34: "10 partes na soma, hoje 9 componentes" -> "9 partes na soma, `parts[9]`, uma por componente".
- linha 37: `editor_scripts.cpp:337-343` -> `337-345`.
- linha 60: `wb_ai_runtime.hpp:93-110` -> `87-102`.
- linha 56: `systems.hpp:186` -> `185` (linha do `dv = 0`).
- linha 127: duplicate linha 342 -> 345; templateName linha 343 -> 344.
- linha 135: "seção 12" -> "seção 18, pergunta 3".
- linha 203: "seção 12" -> "seções 9 e 16.2".
- linha 237: "o 025 pede a troca de spawnCopy por crowd.spawn" -> "o 025 cria crowd.spawn como comando e mantém spawnCopy (025, linha 177)".
- linha 244: "seção 12 e 16.2" -> "seções 9 e 16.2".
Nada de código foi tocado. LIVRO_DO_JUIZ.md não foi tocado.
COMO REVERTER: restaurar o plano pelo commit-base ou pela cópia anterior; apagar esta seção "Sentença" para voltar ao estado de espera.

## Conferência de quem coordena (31/12/2026)

Lido o script do zumbi do FPS (`Boneco.tool.cpp`). A cada quadro, cada zumbi vivo faz: uma busca do jogador por nome, um raio para a parede (`me.physics.raycast`) e até 7 giros de partes do corpo achadas por nome. Além de 25 m, os giros caem para 1 em cada 3 quadros; o raio e a busca não.

Consequências para a versão 2 do plano:

1. O que se poupa com o seguidor é o **raio, a busca e a decisão**, não a conta de perseguir. Contar quantos raios e decisões cada técnica faz já no teste de 10.
2. Separar **decidir** de **agir**: decidir poucas vezes por segundo, em fatias, e mover a cada quadro. É a ideia das malhas de controle em ritmos diferentes, comum em robótica. Falta medir.
3. Comparar com campo de direções compartilhado (flow field): um só cálculo serve a todos que vão ao mesmo alvo. O plano 1 não avaliou essa opção.
4. Líder = maior nível **da área**, mesmo que seja 0 ou 1: é o que o João pediu.
5. Semente 0 = sorteio novo a cada Play. Somar ao hash só quando existir `ChaserNpc`. Uma distância só para entrar na área.

Pesquisa pedida pelo João em andamento; entra na versão 2.

### Escopo do primeiro teste, definido pelo João (31/12/2026)

- **10 zumbis:** 2 muito inteligentes (líderes) e 8 seguidores. Não começar com 400.
- Cada líder pode escolher um **caminho diferente** até o jogador, e os seguidores vão com o seu líder.
- Passa se: há 2 grupos visíveis, chegando por caminhos diferentes; ninguém fica parado sem líder; ao cair um líder, o grupo escolhe outro.
- 10 provam o **comportamento**, não o ganho de desempenho. O ganho em horda grande só se afirma depois de medir, numa etapa posterior.
- Lacuna nova: escolher caminhos diferentes exige um mapa de caminhos (ou pontos de rota) na cena. O zumbi de hoje anda em linha reta e desvia da parede.

## Versão 2 do plano, para a 2ª leitura

Escrita pelo Flow e corrigida por quem coordena em 5 pontos: pernas dos seguidores não param; horda persegue de qualquer distância; o líder mantém o raio e o desvio de hoje; dois líderes na mesma área (todo nível 3 lidera, teto de 4 seguidores no teste); sem estimativa em horas.

## Sentença, 2ª leitura (31/12/2026)

PROCESSO 126 — 2ª leitura da versão 2 do plano 046
SENTENÇA: REPROVADO
LEIS: 3 — ainda violada: a v2 tem 13 KB (estimativa: 3 a 4 páginas); seção 14 (pesquisa) continua no plano. Estimativa em linhas (seção 11, 540 linhas) cumpre o "grosseira". 13 e 15 — arquivos novos listados (`chaser_npc.hpp`, `chaser_election.hpp`); 15 não reconferida. 74 — cumprida (E1 mede o script antes de E2). 47/56 — não se aplicam.
PROVAS (símbolos novos): pathFollow (systems.hpp:136) ok; AgentPath.flowFieldId (components.hpp:20) ok; AiClock.seed padrão 1 (components.hpp:88) ok; 021 seção 6 "agora" (pontos de rota) ok; 021 IA7 (200x200 m, 500 ms) ok; script.hpp e native_script_api.hpp existem em engine/core/include/tool/core/. O FPS (Boneco.tool.cpp) não está no repositório: conferido só pela coordenação.
LACUNAS CONFERIDAS:
- Respondidas: dúvida 1 (medição no caminho real: E1 e seção 2); dúvida 2 (área só 0 e 1: seção 5, líder relativo); semente (seção 4, 0 = novo a cada Play); hash (seção 4, somado só com storageCount > 0); área única de 10 m (seção 5).
- Pendentes: Lei 3 (ver acima).
CONTRADIÇÕES NO TEXTO (não corrigidas: são decisões de desenho):
1. Seção 5 (greedy com D = 10 m, cada área com um líder) x seção 13.4 ("todo nível 3 lidera"). Dois níveis 3 a menos de 10 m não podem liderar os dois pelo greedy, e o teste de 10 depende disso. Texto a acrescentar na seção 5: "Todo nível 3 é líder, sem greedy. O greedy de D = 10 m vale para níveis 0 a 2, que entram no grupo do líder mais próximo a até D. Área sem nível 3: vale o maior nível."
2. Seção 5 (reavaliação a cada 30 ticks) x seção 6 (líder morto: reeleição no próximo tick). Texto a acrescentar na seção 5: "Morte ou perda de líder é evento: reelege no mesmo tick. A reavaliação de 30 ticks só troca líder por nível estritamente maior, com histerese."
3. Teto de seguidores: 13.4 fixa 4 no teste, mas as seções 3 e 5 não têm campo nem regra. Texto a acrescentar na seção 3: "maxFollowers (padrão 4 no teste): teto por líder. Quem sobra vai ao líder seguinte ou fica vagante."
4. `groupId` (seção 3): "índice do líder", padrão 0. Índice 0 e "sem grupo" ficam iguais. Texto: "groupId = índice do líder + 1; 0 = sem grupo."
5. `routeId` 0 a 3 (seção 3) x flanco B com dois lados (seção 8). Texto: "routeId 0 = esquerda, 1 = direita."
DECISÕES DO JOÃO: a seção 13 traz recomendações, não decisões do João. Itens 1 (líder relativo, muda o pedido literal) e 4 (dois líderes de nível 3) precisam da resposta dele. Consulta ao João pendente.
OUTROS: seção 14 cita `scratchpad/gem/ia_neon.txt` por caminho relativo; a fonte é externa ao repositório e a pesquisa não foi conferida. Mover para anexo, com caminho completo.
NÃO VERIFICADO: build e testes (nada rodado); o FPS fora do repositório; `Entity` no snapshot; 025 E3 e E4; `forRadius` (futuro).
CORREÇÕES FEITAS nesta leitura: nenhuma no plano 046 (contradições são de desenho; o plano não foi alterado).
COMO REVERTER: apagar esta seção.

## Correções para a 3ª leitura

As cinco contradições foram resolvidas no plano (seções 3, 5, 6 e 13) e a pesquisa saiu para `docs/estudos/IA_DE_HORDAS.md`. As decisões 1 e 4 já tinham sido dadas pelo João por voz: "vamos supor assim que tenha dois inimigos muito inteligentes, então eles vão perseguir e eles podem optar até por cada um seguir caminhos diferentes e os seguidores vão com eles".

## Sentença, 3ª leitura (31/12/2026)

PROCESSO 126 — 3ª leitura da versão 2 do plano 046
SENTENÇA: REPROVADO
CONFERIDO: as 5 contradições da 2ª leitura estão resolvidas: seção 3 (groupId = índice + 1; maxFollowers; routeId 0 a 2), seção 5 (regra 1: todo nível 3 lidera; regra 2: maior nível onde não há nível 3; reavaliação de rotina separada de morte), seção 6 (morte refeita no tick). `docs/estudos/IA_DE_HORDAS.md` existe (2,3 KB). Símbolos novos inalterados.
CONTRADIÇÃO NOVA, CORRIGIDA: seção 1 dizia "quem tem o maior nível lidera", em conflito com a regra 1 da seção 5. Texto trocado para "o de maior nível lidera, e todo nível 3 lidera sempre (seção 5)".
CORREÇÃO DE CITAÇÃO, FEITA: seção 13.1 atribuía o líder relativo à fala de 31/12, mas essa fala só trata dos dois níveis 3. O líder relativo vem do pedido original (o zumbi inteligente assume; os menos inteligentes seguem). Texto separado nas duas origens.
LACUNAS:
1. Teste do cenário do João ausente. A seção 11 (E3) não tem teste de dois níveis 3 liderando dois grupos. Condição: acrescentar em E3 `chaser_two_level3_two_groups` (dois líderes de nível 3 a menos de 10 m um do outro, 4 seguidores cada, caminhos de rota diferentes). Sem ele, o passa-se da seção 1 (dois grupos visíveis) não tem prova.
2. Lei 3: o plano tem 12,9 KB, ainda acima de 2 páginas (estimativa: cerca de 3). Condição: reduzir a cerca de 8 KB, por exemplo tirando a tabela de textos do Inspector (seção 3) para o plano de Painter.
NÃO VERIFICADO: build e testes (nada rodado); o FPS fora do repositório; `Entity` no snapshot; 025 E3 e E4; o conteúdo da pesquisa (`docs/estudos/IA_DE_HORDAS.md`) não foi conferido, só existência e link.
CORREÇÕES FEITAS nesta leitura no plano 046: seção 1 e seção 13.1 (texto, listadas acima). Nenhum código.
COMO REVERTER: restaurar as duas frases do plano pela cópia anterior e apagar esta seção.

**Quem coordena, 31/12/2026:** o teste `chaser_two_level3_two_groups` entrou na E3 e o texto foi encurtado, mas segue acima de 8 KB. Não houve 4ª leitura: antes de qualquer código, o Juiz lê de novo.

## Regras do João para a versão 3 (31/12/2026, por voz)

- Liderança: "Qualquer zumbi ali que for o nível mais alto pode ser o líder"; se todos têm o mesmo nível, "o sistema pode escolher um deles"; "tem que ter um líder ali no onde tiver grupo".
- Níveis: "5 níveis". O 2 "fica na dele [...] só persegue se tiver muito perto mesmo"; o 1 "às vezes, segue esse nível 2"; o 0 "fica parado a maior parte do tempo, ele só se move ali, se tiver uma horda [...] anda tipo 5 metros e depois escolhe outros 5 metros [...] não gasta nada".
- Ouvido na mesma chamada: promoção com intervalo, não a cada morte; sem líder, seguem o alvo e não param.
- Substitui "todo nível 3 lidera", que era de quem coordena. O comportamento dos níveis 3 e 4 é proposta. Falta a 4ª leitura do Juiz.

## Sentença, 4ª leitura da versão 3 (31/12/2026)

PROCESSO 126 — 4ª leitura da versão 3 do plano 046
SENTENÇA: REPROVADO. Consulta ao João pendente (item C1).
LEIS: 3 — violada: plano com 14.342 bytes (cerca de 3 páginas). A v3 cresceu em relação aos 12,9 KB da 3ª leitura; não encolheu. 13 e 15 — arquivos novos (`chaser_npc.hpp`, `chaser_election.hpp`) ainda inexistentes, como previsto. 74 — cumprida: E1 mede o script antes de E2. 47 e 56 — não se aplicam. 136 — sem violação aparente.
PROVAS (bot e grep): followTrail (`systems.hpp:179`); hashAgent (`rng.hpp:39-41`); AiClock.seed = 1 (`components.hpp:88`); stateHash com parts[9] (`systems.hpp:427-431`); storageCount (`ecs/include/tool/ecs/world.hpp:340`); AgentPath.flowFieldId (`components.hpp:20`); ChaseTarget stopDist e loseDist (`components.hpp:22`); spawnCopy 337, templateName 344, duplicate 345 (`editor_scripts.cpp`); groupFor (`render/include/tool/render/entity_manager.hpp:354`); 0,115 e 0,503 ms (processo 116, linha 81); ai_target_removed_mid_tick, IA1, IA3 e IA7 (`docs/arch/021`, linhas 107, 109, 113); `docs/estudos/IA_DE_HORDAS.md` existe.
CORREÇÕES FEITAS no plano 046 (texto apenas, sem decisão do João):
1. §4, linha 46: a fórmula usava minLevel e maxLevel, que o componente não tem. Virou `hashAgent(seed, ordinal, 0) mod 5`.
2. §5, "Quem segue quem": o grupo que sobrava ficava sem líder. Agora ele elege líder pela mesma regra.
3. §5, "Promoção quase de graça": "se o candidato é melhor" não tinha definição e conflitava com a histerese. Agora: nível maior, líder morto ou líder preso.
4. §5, "Ninguém para": o órfão não tinha papel. Agora é `role` 0 (Vagante), que decide como líder de um, o que conferia com a §7.
5. §6, líder preso: "promove outro" conflitava com a histerese (troca só por nível maior). Agora ele vira seguidor, sem histerese.
6. §7 e E3: "seguidor" passou a ser `role` 1; "no máximo 1 promoção por rodada" passou a "por grupo", porque grupos diferentes trocam líder em paralelo.
LACUNAS (condição de conserto):
1. Lei 3: cortar para perto de 8 KB sem perder decisão. §2 repete §3 (cortar a tabela de fatos para a lista de arquivos); §8, linhas A e C, em uma frase cada; §10, três linhas; §12 (Entity Manager) para o plano 025; §3, textos do Inspector, que já estão em E4.
2. Teste do cenário do João ausente. A nota de quem coordena de 31/12 diz que `chaser_two_level3_two_groups` entrou na E3. Não entrou: a E3 não tem esse nome. Registro: a nota estava errada. Condição: incluir o teste, com dois níveis 3 a menos de 10 m, depende da consulta C1.
3. "Área" e "grupo" não estão definidos. Condição: dizer como a área se forma a partir do líder escolhido, com teste `chaser_lone_npc_is_own_leader` (NPC sozinho é líder do próprio grupo).
4. Níveis 1 a 4 não têm teste de comportamento; só o nível 0 tem (`chaser_level0_idles_until_horde`, sem o passo de 5 m). Condição: `chaser_level0_walks_5m_then_stops`, `chaser_level1_follows_nearby_level2`, `chaser_level2_chases_only_when_close`, `chaser_notice_range_by_level` (4, 12 e 16 m) e `chaser_decision_rate_by_level` (4 a 8 s, 2 a 4 s, 2 Hz, 5 Hz e 10 Hz).
5. Caminhos diferentes: falta teste que prove rotas distintas. Condição: `chaser_two_leaders_take_different_routes` (routeId diferente). Com três grupos, routeId 0 a 2 não basta: definir o que acontece com o terceiro.
6. `groupId` guarda índice, que é reaproveitado (§4). Quem manda é `leader` (Entity com geração). Condição: dizer isso na §3 e testar `chaser_leader_index_reuse_no_wrong_group`.
7. "Teto da fatia" (E3) não tem número. Condição: definir a fatia, por exemplo índice módulo 6 (10 Hz em 60 quadros), e o teste correspondente.
8. "025" é ambíguo: `docs/arch/025` é multidão; `docs/flow/025` é penumbra. Condição: escrever o caminho completo.
CONSULTA AO JOÃO (C1), por contradição de regras: dois líderes de nível 3 a menos de 10 m. Pela §5 (uma área, um líder), eles formam um grupo só, e lidera o de menor índice. O pedido de 31/12 (dois muito inteligentes, caminhos diferentes) e a §1 (2 líderes) pedem dois líderes. Opção (a): uma área, um líder, como está no texto; o teste de dois grupos põe os líderes a mais de 10 m. Opção (b): líderes do mesmo nível a menos de 10 m viram grupos separados. Recomendação: (a), porque a regra de 31/12 da versão 3 diz "tem que ter um líder ali onde tiver grupo". Pergunta: o João confirma (a)?
NÃO VERIFICADO: build e testes (nada rodado, como pedido); script do FPS (`Boneco.tool.cpp`), fora do repositório; `Entity` no snapshot; `docs/arch/025` linhas 177 e 106 (só o trecho lido); conteúdo da pesquisa `IA_DE_HORDAS.md` (só existência); custo do IDM.
DENÚNCIAS FORA DO PROCESSO: nenhuma.
COMO REVERTER: restaurar `docs/flow/046_IA_LIDER_E_SEGUIDORES.md` pela cópia da v3 (sem as seis correções) e apagar esta seção.

**Decisões do João depois da 4ª leitura (31/12/2026, por voz):**

- **Tamanho:** a lacuna "cortar para perto de 8 KB" cai. "Fala que foi eu que obriguei ele a mudar. Que o plano pode ter aí o triplo desse tamanho." Limite novo: 24 KB, gravado em `.claude/agents/juiz.md`.
- **C1 respondida:** dois do mesmo nível na mesma área: "só um", "o sistema automaticamente promova um deles", "para não ter essa disputa". Fica uma área, um líder; no teste, os dois líderes vêm de dois grupos.
- **Ainda abertas, do plano:** definir área e grupo, teste de comportamento para os níveis 1 a 4, teste de rotas distintas, `groupId` com índice reaproveitado, número do teto da fatia.
