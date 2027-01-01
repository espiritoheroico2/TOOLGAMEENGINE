# Processo 119: o FPS como jogo de referência

Aberto em 2026-12-31, commit-base `ba3eedf`. Situação: **em andamento**.

## Pedido do João (31/12), item por item

| Nº | Pedido | Situação |
|---|---|---|
| 1 | Botão na janela Scene que oculta todos os canvas | código compilado, falta ver na tela |
| 2 | Ao clicar num canvas, os outros ficam invisíveis durante a edição | código compilado, falta ver na tela |
| 3 | Mais de um canvas na cena: agrupar num objeto "Canvas Group" | código compilado, falta ver na tela |
| 4 | Hierarchy, barra de layers: botão direito > organizar objetos | código compilado, falta ver na tela |
| 5 | Distância da luz volumétrica configurável, com entrada suave ao aproximar | código compilado, falta ver na tela |
| 6 | Luz do tiro mais fraca, sem volumétrica e sem aparecer na câmera | no jogo novo (camada "Armas", sem volumétrica); falta rodar |
| 7 | Partículas só no primeiro disparo | código compilado (BUG-440), falta ver na tela |
| 8 | Parâmetro com o número de zumbis (até 400), sem nascer perto do jogador | no jogo novo (`zumbis`, até 400); falta rodar e medir |
| 9 | Várias fontes: já existe? | respondido: hoje só uma fonte fixa; recurso a fazer |
| 10 | Por que os reflexos RT estão no LP? Não havia reflexos DXR? | respondido: o DXR ainda existe; o rótulo é que enganava, e foi trocado |
| 11 | Mapa maior no FPS | no jogo novo; falta rodar |
| 12 | Mãos duplicadas: um par só para as duas armas | no jogo novo; falta rodar |
| 13 | Ordem de renderização por layer; arma e mãos por cima da parede, HUD acima de tudo; layer por código | código compilado (`inFront`, `.layer()`); falta ver na tela |
| 14 | Sprite de disparo no cano | no jogo novo; falta rodar |
| 15 | Trail renderer, com preset de fumaça para o cano depois de muitos tiros | código compilado (`emitter.perMeter` e presets); falta ver na tela |
| 16 | Fumaça em cantos do mapa | no jogo novo; falta rodar |
| 17 | Presets de ragdoll: boneco e humanoide, com limites de ângulo | código compilado (`ragdoll.style`); falta ver na tela |
| 18 | Menu das janelas: caixa de seleção mal se vê se está marcada | código compilado, falta ver na tela |
| 19 | Sons da internet, pacotes leves | sons CC0 no jogo novo; falta ouvir |
| 20 | Botão direito no rifle: luneta no centro, retícula própria e zoom feito no Light Prism | código compilado (`.zoom()`); falta ver na tela |
| 21 | Denoise do RT até 20 vezes o máximo atual; o mesmo no GI do LP e do RT; denoise para SSAO e GTAO | código compilado, falta ver na tela |
| 22 | FPS como referência de desempenho; modelos melhores | jogo novo montado, falta medir; modelo CC0 avaliado e não usado |
| 23 | Corrigir bugs, desempenho e as lacunas de `docs/arch/DESCOBERTAS.md` durante o trabalho | em andamento |
| 24 | Ajuda com mais informação | receitas novas na ajuda; faltam tópicos do plano 023 |
| 25 | O FPS usa o Narrative Controller (cutscene, animação ou partículas) | abertura pelo Narrative no jogo novo; falta rodar |
| 26 | Sangue convincente: espirra, cai e mancha o chão | código compilado (`blood_hit` e mancha no impacto); falta ver na tela |
| 27 | Cor da névoa nas configurações | código compilado, falta ver na tela |
| 28 | Desfoque mais fraco nos objetos distantes: seria mais realista? | respondido: a engine não tem desfoque de profundidade |

Regras do pedido: no máximo 4 subagentes (2 Seeker, Juiz e Flow), todos em Haiku; quem coordena confere tudo.

## Pedido de 31/12/2026, 22:20

> "não faz sentido aparecer um X ao acertar o inimigo, o correto seria trocar a cor da reticula(adiciona esse recurso na reticula) e as vezes aparece um quadrado branco no jogo quando dá os primeiros disparos na arma, talvez um erro. ou usar outro indicador para demonstrar que matou o inimigo, essa forma ficou ruim. o sangue tá uma merda, enfim, trabalhe no desempenho do android"

| Item | Decisão | Estado |
|---|---|---|
| X ao acertar | Sai. A retícula ganha cor de acerto (laranja) e de morte (vermelho, com um pulso de abertura) | programando na cópia |
| Quadrado branco | BUG-471: sprite sem imagem pronta não é desenhado, e o Play carrega as imagens antes | programando na cópia |
| Sangue | BUG-472: ver na tela primeiro, depois refazer gotas, névoa e mancha | na fila, depois da build |
| Desempenho do Android | prioridade da frente Android (BUG-468 e medidas) | em andamento |
