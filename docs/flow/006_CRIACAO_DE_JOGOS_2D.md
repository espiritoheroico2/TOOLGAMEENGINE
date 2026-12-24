# Flow 006 — O caminho para criar um jogo 2D

Aberto em 24/12/2026. Commit-base `be4d833` mais as mudanças locais, sem commit.

## 1. Pedido do João

"quero uma melhoria completa de tudo o que envolve o canvas e jogos 2d na tool engine [...] manda pro flow analisar o fluxo de criação de games 2D."

Ele também disse que não faz sentido criar três sprites para as animações de um personagem ("em engines como GameMaker e Construct 3, é possível criar várias animações no mesmo boneco"), que o corpo precisa de trava de rotação por eixo, e que textos e imagens do Canvas parecem tortos.

## 2. Material: um jogo que já foi feito

O exemplo de plataforma 2D (quatro scripts, um grafo do Narrative e uma cena) foi montado e jogado do começo ao fim em 24/12. Leia-o como se fosse o código de um usuário. Contornos que ele precisou:

1. três filhos (parado, correndo, pulando) ligados e desligados, porque script não troca `animClip` nem `flipX`;
2. "está no chão" por altura parada durante 50 ms, porque script não lê velocidade nem contato de corpo 2D;
3. moeda e inimigo por distância e por nome numerado, porque não há evento de contato 2D nem busca por tag no script;
4. placar pelo Narrative, porque script não escreve variável do Canvas;
5. câmera e fundo em profundidade feitos à mão em script;
6. texto do Canvas sem alinhamento: só dá para escolher o canto de cima à esquerda.

## 3. O que analisar

1. Os passos de zero até "ando e pulo", e daí até "placar, inimigo, fim de jogo". Onde o ritmo se perde?
2. Para cada contorno acima: o código que o usuário gostaria de escrever, e o nome certo em C++, Narrative, Inspector e ajuda.
3. Animação: `hero.sprite.play("correndo")` ou outro nome? Trocar para o clipe que já toca reinicia? Aviso ao terminar um clipe? Clipe com nome errado?
4. Câmera 2D (seguir, limites, zona morta) e fundo com profundidade: componente pronto ou exemplo de script?
5. Canvas: alinhamento horizontal e vertical, âncora, margem interna, texto com variável, telas que aparecem e somem.
6. Abas de camada na Hierarchy (Environment, Characters, Efx, Hud): reaproveitar as Render Layers do projeto ou criar um conceito separado? O que confunde menos?

## 4. Arquivos de partida

`engine/core/include/tool/core/script.hpp`, `native_script_api.hpp`, `apps/editor/script_host.hpp`, `components.hpp` (SpriteRenderer, RigidBody2DComp, UiElem, CanvasComp), `sprite_anim.hpp`, `view_overlays.hpp`, `canvas_*.hpp`, `defaults_2d.hpp`, `scene_logic.cpp`, `project_layers`/`renderLayers`, `inspector_panel_object.cpp`, `docs/flow/001`, `docs/planos/05` e `09`. O exemplo está na pasta temporária informada no pedido.

## 5. Fase 1: só leitura

Não edite nem crie arquivo no repositório. Entregue no texto da resposta: tabela "quero × como é hoje × como deveria ser"; defeitos com arquivo e linha, separados de gosto; os nomes propostos; o que é essencial e o que é luxo; e o que quebraria cenas ou scripts existentes.

## 7. Parecer (24/12/2026) e conferência

O ritmo se perde no básico: animar, saber se está no chão, encostar e mostrar o placar. Conferido no código por quem coordena:

| Achado do Flow | Conferência | Destino |
|---|---|---|
| Eventos de colisão 2D não chegam a ninguém | Confere: `editor_play.cpp` só lê o mundo 3D | Plano 21, E9; BUG-318 |
| Clipe inexistente para sem aviso | Confere: `tickSpriteAnims` | Plano 21, E7; BUG-319 |
| `{variavel}` errada mostra 0, calada | Confere: `uiFormat` | Plano 21, E9; BUG-320 |
| HUD desalinhado | Confere: texto preso ao topo da caixa | Plano 21, E2; BUG-321 |
| Herói deitado; hipótese da escala negativa | Defeito certo, causa errada: era o BUG-315, a trava de rotação ignorada em contato | Já corrigido; falta ver na tela |
| `Follow` já existe e o exemplo refez a câmera | Confere | Plano 21, D4 |
| Camadas da Hierarchy separadas das Render Layers | Aceito: arrumar a lista não pode mudar a imagem | Plano 21, D1 |

Sintaxe aceita: `sprite.play`, `sprite.flip`, `sprite.restart`, `body.grounded`, `body.velocity`, `hasTag` e `tool::var`. Tocar o clipe que já toca não o reinicia. Nada foi publicado: esse código ainda não compila.

## 6. Aceite

Script e cena de hoje continuam iguais. Um nome por ideia. Blocos e código andam juntos.
