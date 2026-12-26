# Processo 009 — Editor: o Play

Aberto em 24/12/2026. Commit-base `39955c9` mais as mudanças locais, sem commit.

## 1. Pedido do João

"o que o juiz ainda não fez auditoria? manda ele analisar os codigos de funcionamento do editor"

## 2. Réu

- `apps/editor/editor_play.cpp`, `play_runtime.hpp`, `play_body_sync.hpp/.cpp`, `physics_links.hpp/.cpp`, `physics_links_internal.hpp`.
- `apps/editor/editor_state.hpp`, só `startPlay`, `stopPlay`, `startAnimators` e `tickAnimators` (perto de 3.510 a 3.590).

Fora: a biblioteca Newtoon (003 e 005), veículo e ragdoll por dentro, scripts (futuro 010) e salvar a cena ([008](008_EDITOR_ABRIR_SALVAR_DESFAZER.md)). Defeito visto ali é denúncia.

## 3. Provas

- Autoteste da parte `play` no build 27: 442 verificações, 0 falhas.
- O medidor de funções longas de quem coordena: `stepPlay` tem 166 linhas, com quatro assuntos (Tools, física, eventos de colisão, destruição).
- As demais são por leitura.

## 4. Acusações

| # | Acusação | Prova |
|---|---|---|
| A1 | `stepPlay` tem 166 linhas e mistura quatro responsabilidades | `editor_play.cpp:244` |
| A2 | No raio de simulação, no foco de colisão e no movimento relativo à câmera vale só a primeira câmera Principal. Em tela dividida, o segundo jogador pode ter a física desligada em volta dele | `cams[0]` em `stepPlay` |
| A3 | Objeto criado por cópia durante o jogo não tem corpo físico | BUG-042, já aberto |
| A4 | Mudar a escala por script não muda o colisor | BUG-041, já aberto |
| A5 | Blocos de voxel não acompanham o script | BUG-043, já aberto |

## 5. Leis em jogo

1, 5, 13, 14, 23, 34, 37, 46, 47, 56, 66, 74, 136, 140. O Juiz pode acrescentar outras.

## 6. Defesa

- O Stop devolve a cena pela fotografia tirada ao ligar o Play; o desfazer fica desligado durante o jogo.
- A3 a A5 têm dono no [plano 04](../planos/04_PLANO_ECS_FISICA_E_ESCALA.md).
- A2 não foi reproduzida na tela.

## 7. Plano (é isto que se julga)

**Dono:** quem coordena. **Fila:** depois do 008.

| Passo | O que muda | Aceite |
|---|---|---|
| 1 (A2) | O raio e o foco usam todas as câmeras Principais: o objeto fica ligado se estiver perto de qualquer uma | Teste com duas câmeras a 200 m, raio de 50 m: os corpos das duas caem. Precisa falhar antes |
| 2 (A1) | `stepPlay` vira quatro funções no mesmo dono, sem mudar a ordem | Cada uma até 80 linhas; `play` do autoteste igual; tempo do quadro dentro da variação de três medidas |
| 3 (A3 a A5) | Ficam no plano 04, etapas próprias | Testes daquelas etapas |

## 8. Não verificado

- A2 em jogo de verdade.
- Custo de memória da fotografia da cena em cena grande.

## 9. Quem pode editar

**Ninguém.** O Juiz lê, julga e devolve a sentença no texto da resposta. Sem compilar, sem git que mude algo, sem abrir o editor e sem criar arquivo em lugar nenhum: outro trabalho está sendo escrito na mesma pasta.

## 10. Perguntas ao Juiz

1. A1 e A2 procedem?
2. Os autos podem ter deixado passar defeitos de comportamento. Procure, com arquivo, linha e a entrada que provoca: referência guardada para objeto destruído no meio do quadro; estado que sobra depois do Stop; ordem entre destruir objeto, som, script e física; objeto desativado durante o Play; `play.clear()` com trabalho em paralelo ainda rodando.
3. `startPlay` que falha no meio deixa o editor em que estado?
4. O plano tem lacuna? Se tiver, escreva a frase que a fecha.

## 11. Sentença (24/12/2026)

**REPROVADO**, código e plano. A1 e A2 procedem. Leis violadas: 34, 37, 38 e 136; o plano também feria a 74 e a 92.

| Achado do Juiz | Conferência | Destino |
|---|---|---|
| D1. Objeto desativado no Play mantém o corpo físico | Confirmado por leitura | BUG-306 |
| D2. Objeto ativado no Play não ganha corpo, Animator nem Rig | Confirmado por leitura | BUG-307 |
| D3. Juntas de objeto destruído ficariam no mundo | **Errado.** `DisableBody` chama `RemoveJointsOf` (`newtoon_world_query.hpp`). Ele tinha marcado como suspeita | Recusado |
| D4. Variáveis do jogo sobram depois do Stop | Confirmado por leitura; não visto na tela | BUG-309 |
| Animator com arquivo ilegível é ignorado calado | Confirmado por leitura | BUG-310 |
| `startPlay` que falha no meio deixa a cena alterada | Plausível, só com falta de memória. Não reproduzido | Fica nestes autos |

## 12. Plano corrigido (a julgar de novo antes de entrar)

| Passo | O que muda | Aceite |
|---|---|---|
| 1 (D1, D2) | Ativar e desativar no Play liga e desliga corpo, Animator e Rig, num lugar só | Teste: cubo desativado não segura outro que cai nele; cubo ativado cai. Falham antes |
| 2 (A2) | O raio de simulação usa todas as câmeras Principais. O foco do detalhe de colisão aceita só um ponto na Newtoon: a biblioteca passa a receber uma lista, com teste próprio. O movimento relativo à câmera usa a câmera do jogador | Teste com duas câmeras a 200 m e raio de 50 m: os corpos das duas caem. Falha antes |
| 3 (D4, BUG-310) | O Stop limpa as variáveis; Animator ilegível avisa uma vez | Um teste por caso |
| 4 (A1) | `stepPlay` vira quatro funções. Antes de mexer, três medidas do tempo de quadro na cena "3 Carro" ficam registradas aqui | Até 80 linhas cada; tempo dentro da variação |
| 5 (A3 a A5) | Continuam no plano 04 | Testes de lá |

**Fila:** depois do MCP de materiais e assets. Sem data: o João decide a ordem.

## 13. Atualização para julgamento (25/12/2026)

Estado real conferido no código vivo antes de reenviar ao Juiz:

| Item | Estado real no código (25/12/2026) | Prova |
|---|---|---|
| D1, D2 (BUG-306, BUG-307, BUG-335) | **Parcialmente implementado (25/12)** | `apps/editor/play_body_active.hpp` e `apps/editor/play_body_active.cpp:58-76` (`syncPlayBodies`) já ativam/desativam/criam corpos físicos e voxels; falta conferir se Animator e Rig também reagem ao ligar/desligar durante o Play e se `selftest_physics_bodies.hpp` cobre os casos |
| A2 (múltiplas câmeras) | **Parcialmente implementado** | `play.world.setCollisionFocus(eyes.data(), eyes.size())` já recebe todas as câmeras (`apps/editor/editor_play.cpp:408-414`), porém `ToolKind::Move` (`editor_play.cpp:344`) ainda lê `cams[0]` |
| D4 (BUG-309: variáveis do jogo no Stop) | **Implementado** | `vars.clear()` em `apps/editor/editor_state.hpp:3414` (`stopPlay`); conferir se há teste específico |
| BUG-310 (Animator ilegível) | **Implementado** | `TOOL-W173` em `apps/editor/play_animation.cpp:9,19`; conferir se há teste específico |
| A1 (`stepPlay` > 80 linhas) | **Pendente** | `apps/editor/editor_play.cpp:310-454` ainda tem ~145 linhas (viola Lei 34) |

### Plano para julgamento e execução (v2 — lacunas da sentença de 25/12 fechadas)

1. **A1 (`apps/editor/editor_play.cpp:310-454`, Lei 34):** fatiar `Editor::stepPlay` (145 linhas) em funções auxiliares estáticas `<= 80` linhas no mesmo arquivo, preservando a ordem exata: entrada/`syncPlayBodies` -> Tools -> física 2D e 3D -> sincronia/interpolação -> contatos e `destroyQueue`.
2. **A2 (`apps/editor/editor_play.cpp:344`, Lei 1):** em `ToolKind::Move` (`mode == 1`), trocar `cams[0]` por `cams[std::min(schemeOf(it.player), cams.size() - 1)]`, alinhado com a divisão de células de Game (`editor_view_panels.cpp:123-131`).
3. **Testes obrigatórios (`apps/editor/selftest_physics_bodies.hpp`, chamados por `selftest_physics_links.hpp:106`, cada função `<= 80` linhas, Lei 47):**
   - (a) **BUG-307 (Animator + Rig):** entidade que começa `Inactive` com `AnimatorComp` e `RigComp` não anima/deforma enquanto `Inactive`, passa a animar/deformar ao ativar no Play e congela ao desativar;
   - (b) **A2 (2 câmeras):** duas câmeras Principais a 200 m com `simRadius = 50.f` fazem cair corpos próximos de ambas (enquanto um corpo longe das duas não cai), e `ToolKind::Move` (`mode = 1`, `player = 2`) usa o yaw de `cams[1]`;
   - (c) **BUG-309 (D4):** variável gravada em `ed.vars` durante o Play é limpa por `ed.stopPlay()` (`ed.vars.empty()`);
   - (d) **BUG-310:** `.toolanim` inexistente/ilegível emite `TOOL-W173` uma única vez mesmo consultado por múltiplos objetos no mesmo Play.
4. **Arquivos liberados após `APROVADO`:** `apps/editor/editor_play.cpp`, `apps/editor/selftest_physics_bodies.hpp` (e `apps/editor/selftest_physics_links.hpp` somente se precisar chamar as novas funções de teste; NÃO crescer `apps/editor/editor_state.hpp` — Lei 13).
5. **Leis aplicáveis:** 1, 13, 14, 34, 37, 38, 46, 47, 56, 66, 74, 136.
6. **Critérios de aceite:** nenhuma função > 80 linhas em `editor_play.cpp` e `selftest_physics_bodies.hpp` (`python tools/leis/function_lines.py`); os 4 testes escritos; `python tools/leis/check_laws.py` sai com 0.
7. **Não verificado:** compilação, execução de `ToolEditor --selftest`, `ctest` (`test_newtoon_toggle`) e medição de 3 rodadas do tempo de quadro na cena "3 Carro" (sem build automático neste ciclo).
8. **Denúncia fora deste lote (registrada para processo futuro):** `editor_state.hpp:3436-3445,3459-3470` (`tickAnimators`/`tickRigs` se `enabled` mudar em runtime sem `Inactive`).
9. **Como reverter:** desfazer somente as linhas alteradas nos arquivos liberados acima.

