# PLANO 046 (versão 3): ChaserNpc, líder e seguidores

Autor: Flow. Status: **PROPOSTA, sem código.** Processo 126 (versão 1 reprovada). Commit-base `61ecf29`, cópia `bancada/obra`. Sem build, sem git, sem editor.

## 1. Objetivo e escopo

Zumbis (NPCs) com um **nível de inteligência** sorteado. São 5 níveis (0 a 4). Onde há grupo há um líder: o de maior nível (seção 5). O que se poupa é **raio, busca do jogador e decisão** por zumbi. Perseguir em si é barato (116: 0,115 ms em 10 mil), então o ganho não é "perseguir mais barato".

Primeiro teste (pedido do João): **10 zumbis**, 2 líderes e 8 seguidores. Cada líder escolhe um caminho diferente, e os seguidores vão com o seu líder. 400 fica para etapa posterior, só para afirmar ganho. O teste de 10 prova **comportamento**, não desempenho.

## 2. Fatos (com arquivo)

| Já existe | Onde |
|---|---|
| Seguir trilha do líder (anel de 32 amostras por seguidor) | `engine/ai/include/tool/ai/systems.hpp:179` (`followTrail`); `components.hpp:23` |
| Perseguir com parada `stopDist` e desistir `loseDist` | `systems.hpp:165` (`chase`); `components.hpp:22` |
| Caminho por pontos (`AgentPath`) | `systems.hpp:136` (`pathFollow`); `components.hpp:20` (`flowFieldId` reservado) |
| Sorteio repetível `hashAgent` | `rng.hpp:39` |
| Semente padrão da IA = 1 (fixa) | `components.hpp:88` (`AiClock`) |
| Hash: 9 partes em `parts[9]` | `systems.hpp:427-431` |
| Snapshot do Play | `apps/editor/wb_ai_runtime.hpp:87-102` |
| Zumbi do FPS: por quadro, 1 busca do jogador, 1 raio, até 7 giros (1 em 3 quadros além de 25 m) | script `Boneco.tool.cpp`, **fora do repositório** (relido pela coordenação; não li) |

Falta: componente de nível e papel; regra de área; líder relativo; script que use o papel; ponte de script para a IA (ABI). Hoje o zumbi do FPS **não usa** `engine/ai`: anda por script e física.

## 3. Componente `ChaserNpc`

Arquivo novo: `engine/ai/include/tool/ai/chaser_npc.hpp` (leis 13 e 15). POD, `static_assert`, sem padding implícito.

| Campo | Tipo | Padrão | Faixa | Função |
|---|---|---|---|---|
| `level` | u8 | 0 | 0 a 4 | Nível sorteado ou fixo |
| `fixedLevel` | u8 | 255 | 255 ou 0 a 4 | 255 = sorteio; outro valor = fixo à mão |
| `role` | u8 | 0 | 0 Vagante, 1 Seguidor, 2 Líder | Trocado **por campo**, nunca por componente novo |
| `seed` | u32 | 0 | 0 ou outro | 0 = sorteio novo a cada Play; outro = repete |
| `maxFollowers` | u8 | 12 | 1 a 255 | Teto de seguidores por líder (4 no teste de 10) |
| `leader` | Entity | nulo | — | Líder, se seguidor. **É a identidade do grupo** |
| `routeId` | u8 | 0 | 0 a 2 | 0 = direto (líder a menos de 6 m do alvo); 1 = esquerda; 2 = direita (seção 8) |
| `memT`, `lastX`, `lastZ` | float | 0 | — | Memória do alvo do líder |

**Identidade do grupo (lacuna 3).** `groupId` sai do componente. Um índice de entidade é reaproveitado depois da morte (`engine/core/include/tool/core/handle.hpp:15-16`: `index` e `generation`), então um número guardado pode apontar para o líder errado. `Entity` é `Handle` (`engine/ecs/include/tool/ecs/world.hpp:23`) e `alive(Entity)` confere a geração (`world.hpp:131`; `handle.hpp:49`). Só `leader` identifica o grupo: se `alive(leader)` é falso, o seguidor vira Vagante.

Textos do Inspector: em inglês, com pt-BR e es, no plano do Painter (E4).

## 4. Sorteio do nível

- Regra: `nível = hashAgent(seed, ordinal, 0) mod 5` (faixa fixa 0 a 4). O `ordinal` é o número da cópia na onda, não o índice da entidade (o índice é reaproveitado).
- **Semente 0:** ao criar a cópia no Play, sorteia uma semente nova e grava em `seed`. Dentro de um Play é repetível (vai ao snapshot); entre Plays muda.
- **Semente diferente de 0:** sempre a mesma horda. É escolha do usuário para repetir.
- **Padrão é 0** (aleatório). A versão 1 tinha semente 1 fixa, que não cumpria "completamente aleatório".
- `fixedLevel` vence o sorteio.
- Hash: o termo do `ChaserNpc` é somado **fora** de `parts[9]`, e só se `storageCount<ChaserNpc>() > 0`. Cena sem o componente tem o hash de hoje.

## 5. Área e líder (uma distância só)

**Definição (lacuna 1):**
- **Área** = disco de raio **D = 10 m** no plano XZ, centrado no líder. Compara-se distância ao quadrado (sem raiz). Vale para todos os níveis.
- **Grupo** = um líder e os seguidores dentro da sua área, até `maxFollowers`. Não existe grupo sem líder: quem está sozinho é líder do próprio grupo (teste `chaser_lone_npc_is_own_leader`).
- **Rodada** (a cada 30 ticks, 0,5 s, a ajustar): recalcula todos os grupos do zero. Ordem: nível maior primeiro; no mesmo nível, o líder atual antes (evita troca à toa); depois menor índice. Cinco baldes por nível, sem ordenar. Para cada NPC, na ordem: se já é líder desta rodada, fica; senão, entra no primeiro líder desta rodada a até D com vaga; se não há, vira líder de grupo novo.
- **Dois grupos se encostam:** não se fundem. Cada um mantém o seu líder. Quem está na área de dois líderes vai para o primeiro da ordem acima (nível maior, depois líder atual, depois índice).
- **Dois do mesmo nível a menos de D:** um só grupo, lidera o de menor índice (decisão do João, C1, 31/12). Dois líderes só existem a mais de D, ou quando um grupo enche.
- **Sai do grupo:** quem morre, quem fica preso (seção 6), ou quem, na rodada, acha líder de nível maior. Quem muda de grupo espera 3 s para mudar de novo.
- **Morte não promove no ato:** o seguidor cujo líder morreu vira `role` 0 (Vagante) e persegue o alvo sozinho, sem parar, até a próxima rodada. Morte em massa não gera pico: cada Vagante refaz busca e raio só na sua vez (seção 9).
- **Custo:** a rodada é O(N × líderes), em fatias (seção 9). Medir (E5).
- **Só líderes percebem o alvo.** O nível decide quem lidera e o alcance (tabela abaixo).
- Ordem fixa e sem sorteio na rodada: mesmo resultado em toda execução.
- **Sem fila indiana:** cada seguidor anda com um desvio lateral próprio, fixo, sorteado ao nascer.

**O que cada nível faz quando não há horda** (descrição do João para 0, 1 e 2; 3 e 4 são proposta):

| Nível | Comportamento | Nota o alvo a | Decide |
|---|---|---|---|
| 0, o mais burro | parado quase sempre; às vezes anda uns 5 m, para, depois outros 5 m. Só vai atrás se passar uma horda | não nota | a cada 4 a 8 s |
| 1 | ora segue um nível 2 que passe perto, ora anda à toa | não nota | a cada 2 a 4 s |
| 2 | fica na dele, faz caminhadas longas; persegue só se o alvo estiver muito perto | 4 m | 2 vezes por segundo |
| 3 | persegue, e perde o alvo com facilidade | 12 m | 5 vezes por segundo |
| 4, o mais esperto | persegue, escolhe o lado do cerco, procura no último lugar visto | 16 m | 10 vezes por segundo |

- **Horda:** começa quando um líder nota o alvo, ou quando o jogo manda (`horde on`, o caso do FPS). Com ela ativa, **todos** os níveis do grupo vão junto, inclusive o 0.
- Andar à toa não usa raio nem busca do jogador: sorteia um ponto e vai. É o que faz o nível 0 e o 1 quase não custarem nada.

Valores são propostas. **Na horda o alcance não vale:** o alvo é dado (o jogador) e o líder persegue de qualquer distância, como hoje. O alcance serve a NPC que patrulha e precisa notar o alvo. **Sem parede até a IA3 do 021** (percepção por raio). O script já tem raio; a parede pode ficar no script até lá.

## 6. Falhas

| Caso | O que acontece | Atraso |
|---|---|---|
| Líder morre | Cada seguidor persegue o alvo sozinho, sem parar. Na próxima rodada o grupo ganha outro líder | até 0,5 s sem líder, 0 s parado |
| Líder preso (andou menos de 0,5 m em 2 s com alvo a até 10 m) | Na próxima rodada perde o papel e vira seguidor; a histerese de 2 s não vale para ele; fica 3 s de fora | 2 s + a rodada |
| Líder perde o alvo | Vai à última posição por `memT`, depois solta o papel | `memT` |
| Alvo apagado no meio do tick | Vale até o fim do tick; no seguinte zera a memória (`ai_target_removed_mid_tick`, do 021) | 1 tick |

## 7. Seguidor: o que faz e o que deixa de fazer

**Engine (seguidor):** anda pelo `followTrail` até `spacing` atrás do líder; separação com **teto de 6 vizinhos** (depende da IA1 do 021); para na `stopDist` do alvo, lida no líder.

**Script (seguidor, `role` 1), o que deixa de fazer:** **não** faz busca do jogador, **não** faz raio, **não** decide. Só chama `npc.follow()` (anda pela trilha) e toca a animação de andar. **Os giros das partes continuam iguais para todos:** seguidor sem mexer as pernas deslizaria pelo chão, e o João não aceita cortar recurso para ganhar desempenho.

**Script (líder):** decide no ritmo do seu nível (até 10 Hz), em fatia por índice: busca, raio, escolha do lado. Entre decisões, mantém a última direção e anda a cada quadro.

## 8. Caminhos diferentes para os dois líderes

| Opção | Cena | Custo | Quando serve | Já aprovada? |
|---|---|---|---|---|
| A. Pontos de rota fixos (`AgentPath`) | criador desenha 2 rotas | O(1) por agente; sem cálculo | patrulha; alvo parado | sim (021, seção 6, "agora") |
| B. Ângulo de flanco (líder A à esquerda, B à direita, ±50° em torno do alvo) | nenhuma | um vetor por líder por decisão | perseguição, alvo que anda | **não** (nova; o 021 não cobre) |
| C. Campo de fluxo compartilhado (`flowFieldId`, grade de ocupação) | nenhuma | um cozimento por alvo; meta do 021 IA7 (200x200 m em 500 ms), **não medida** | muitos agentes, mesmo alvo | não (IA7, depois) |

**Recomendação para o teste de 10: B.** Não exige mapa, serve a alvo que anda e cada líder tem um lado. Limite: sem parede, o flanco pode atravessar muro. A rua do FPS tem paredes e carros: o líder **mantém o raio e o desvio que o script já tem**, e o flanco só muda para onde ele quer ir. Abaixo de 6 m do alvo o flanco some e ele vai direto (proposta). **Trocar para C** quando houver mais de 2 alvos distintos, ou mais de ~50 agentes no mesmo alvo, ou o flanco bater em parede de cena real. **A** fica para patrulha.

**Lado (lacuna 5):** o líder de grupo nº 1 (ordem de criação na rodada) recebe `routeId` 1 (esquerda); o nº 2, 2 (direita); o nº 3 repete o lado do nº 1, e assim por diante (ímpar = esquerda, par = direita). Com três grupos, dois deles dividem um lado: **dois lados não dão três rotas**. Mais de dois alvos ou muitos grupos: trocar para C. Teste: `chaser_two_leaders_take_different_routes` (seção 11).

## 9. Decidir e agir (fatias)

- **Decidir:** líder, alvo, lado, raio, busca. Cada decisão custa 1 busca e 1 raio.
- **Teto (lacuna 4, proposta a medir):** `kChaserDecisionsPerFrame = 8` decisões por quadro. Quem não coube espera o próximo quadro; a fila anda em ordem circular de índice, sem pular ninguém.
- **Conta do teto:** 10 zumbis com 2 líderes a 10 Hz = 20 decisões/s = 0,33 por quadro: o teto **não corta**. 400 zumbis com 40 líderes a 10 Hz = 400/s = 6,7 por quadro: **não corta**. 400 líderes sozinhos (pior caso) = 4.000/s = 67 por quadro: o teto corta, e cada líder decide a cada ~50 quadros (0,8 s) em vez de 6. Pior caso medido na E5.
- **Agir** (todo quadro): mover, seguir trilha, separar, animar.
- Fatia por **índice**, nunca por tempo de orçamento (perde o determinismo, como no 021).
- Parecido com malhas de controle em taxas diferentes (robótica). Percepção em fatias aparece nas fontes do Gemini (não conferido por nós).

## 10. Contas (raios e decisões por segundo, 10 zumbis, 60 quadros/s)

| Item | Antes (cada zumbi decide todo quadro) | Depois (2 líderes a 10 Hz; 8 seguidores sem decisão) |
|---|---|---|
| Buscas do jogador por segundo | 10 × 60 = **600** | 2 × 10 = **20** |
| Raios por segundo | **600** | **20** |
| Decisões por segundo | **600** | **20** |
| Giros de partes por segundo (até) | 10 × 7 × 60 = **4.200** (menos além de 25 m) | **4.200**: não muda |

São **contagens do script**, não milissegundos. **Medir** (E1 e E5), com a mesma cena. Milissegundos do script do FPS: **a medir**; não há fonte.

## 11. Etapas (cinco)

Cada uma com teste que falha antes e reversão por commit. O tamanho é **estimativa grosseira**.

| Etapa | O que faz | Arquivos (estim.) | Teste que falha antes | Como reverter |
|---|---|---|---|---|
| **E1** | Linha de base no FPS com 10 zumbis: contador de buscas, raios e giros por segundo no script | script do FPS (fora do repo); contador de ~40 linhas | `chaser_baseline_counts_match_script` (600 buscas por segundo esperadas) | Apagar o contador |
| **E2** | `ChaserNpc`, sorteio, semente 0 ou fixa, hash condicional | `chaser_npc.hpp` novo (~220 linhas); `systems.hpp` (~10); `wb_ai_runtime.hpp` (~8) | `chaser_level_within_min_max`, `chaser_seed_zero_varies_per_play`, `chaser_seed_fixed_repeats`, `chaser_hash_unchanged_without_component` | Apagar o arquivo e as linhas de hash e snapshot |
| **E3** | Área D = 10 m, líder relativo, histerese, reeleição | `chaser_election.hpp` novo (~260 linhas) | `chaser_same_level_promotes_one`, `chaser_two_groups_two_leaders` (10 NPCs, teto 4), `chaser_promotion_only_on_interval` (10 líderes mortos seguidos; cada grupo troca no máximo uma vez por rodada), `chaser_orphan_keeps_chasing`, `chaser_all_leaders_die_no_spike` (todos os líderes morrem no mesmo quadro: ninguém para, e as buscas e raios por quadro não passam de 8), `chaser_two_level3_two_groups` (dois níveis 3 a 15 m um do outro, 4 seguidores cada), `chaser_lone_npc_is_own_leader`, `chaser_decision_cap_per_frame` (400 líderes: no máximo 8 decisões por quadro e nenhum líder fica sem vez), `chaser_level0_idles_until_horde`, `chaser_all_low_area_has_leader`, `chaser_tie_picks_lowest_index`, `chaser_leader_death_promotes_next_round`, `chaser_hysteresis_holds` | Desligar a chamada em `tick` |
| **E4** | Ponte para script (campos no fim da struct, versão ABI nova) e uso no zumbi: decisão a 10 Hz; seguidor sem busca nem raio | `engine/core/.../script.hpp` (ABI); `native_script_api.hpp`; script do FPS (fora do repo) | `chaser_follower_makes_no_ray_or_search` (contador da E1 = 0 para seguidor) | Voltar ao script anterior |
| **E5** | Medição: 10 zumbis antes e depois (contagem e ms do `cpu:script`). 400 em etapa própria | nenhum código | — | — |

**Testes de comportamento (lacunas 2 e 4; valores dos níveis 3 e 4 são proposta).** Cada um conta buscas, raios e decisões do script (E1) e falha antes de E2:
- `chaser_level0_walks_5m_then_stops`: sem horda, anda 5 m, para, e fica 4 s sem busca nem raio.
- `chaser_level1_follows_nearby_level2`: nível 1 a 6 m de um nível 2; após a rodada, o líder é o nível 2.
- `chaser_level2_notice_4m_rate_2hz`: alvo a 3 m é perseguido; a 5 m não é notado; ~2 decisões por segundo.
- `chaser_level3_notice_12m_rate_5hz`: alvo a 11 m é notado; a 13 m não; ~5 decisões por segundo.
- `chaser_level4_notice_16m_rate_10hz`: alvo a 15 m é notado; a 17 m não; ~10 decisões por segundo; sem alvo, vai ao último `memT`.
- `chaser_two_leaders_take_different_routes`: dois líderes de nível 3 a 15 m um do outro, alvo parado a 30 m: `routeId` 1 e 2; ângulo entre as direções acima de 60°.
- `chaser_leader_index_reuse_no_wrong_group` (lacuna 3): o líder morre; outra entidade nasce no mesmo índice com geração nova; o seguidor com `leader` antigo vê `alive` falso e vira Vagante, sem seguir a entidade nova.

**Tamanho (grosseiro):** cerca de 540 linhas de código novas, mais os testes; 1 build.

**Dependências:** E2 depois da IA1 do 021 (mesmos arquivos). Teto de 6 vizinhos depende da IA1. Parede depende da IA3.

## 12. Entity Manager (fora deste teste)

Para 10 zumbis, o componente é posto à mão no molde ou no zumbi. O Entity Manager (`Editor::spawnCopy`, `apps/editor/editor_scripts.cpp:337`, `templateName` na linha 344) só entra depois, com `autoAttach` **desligada** por padrão. "Objetos iguais" = mesmo molde (`templateName`), não `groupFor(mesh, material)` (`entity_manager.hpp:354`, que é de render). "Mais de um" = 2 ou mais cópias na mesma onda. Nunca troca valor que o usuário pôs à mão. A Hierarchy só melhora com o plano de multidão `docs/arch/025_MULTIDAO_A_PARTIR_DE_UM_MOLDE.md` (lacuna 8: não é `docs/flow/025_PENUMBRA_VARIAVEL.md`).

## 13. Decisões do João (com recomendação)

**Decidido pelo João (31/12, por voz):** uma área, um líder; dois do mesmo nível a menos de 10 m viram um grupo, e o sistema escolhe um (C1). Dois líderes do teste vêm de dois grupos (seção 5). Tamanho do plano: limite de 24 KB.

1. **Respondido pelo João em 31/12:** 5 níveis; o maior nível lidera; empate, o sistema escolhe um; onde há grupo há líder; promoção com intervalo.
2. **Caminho dos líderes no teste de 10:** **recomendo B (flanco)**; C quando houver mais alvos ou muros.
3. **Semente 0 = aleatória a cada Play** por padrão: **recomendo sim**; semente fixa só por escolha.
4. **Área de 10 m** para todos os níveis: **recomendo sim** (uma só).
5. **Cópia sozinha com `autoAttach` ligado:** **recomendo que o componente fique** (grupo de um), sem remover.
6. **Hierarchy com 400:** **recomendo esperar o plano 025**; este plano não resolve isso.

## 14. Pesquisa

Fica em [`docs/estudos/IA_DE_HORDAS.md`](../estudos/IA_DE_HORDAS.md). Os números de lá são de outros motores e **não** são meta.

## 15. Não verificado

Nada foi compilado, rodado ou medido. Falta provar: `Entity` como líder no snapshot, o flanco com paredes, o teto de 8 decisões por quadro (proposta, E5) e as taxas dos níveis 3 e 4 (proposta). Símbolos conferidos por grep nesta versão (`handle.hpp`, `world.hpp`, `rng.hpp`, `systems.hpp`, `components.hpp`), não pelo `mge_bot show`.

## COMO REVERTER

Restaurar o plano pela cópia anterior ou apagar este arquivo. Nenhum código foi alterado.
