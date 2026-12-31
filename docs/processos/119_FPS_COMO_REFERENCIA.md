# Processo 119: o FPS como jogo de referência

Aberto em 2026-12-31, commit-base `ba3eedf`. Situação: **em andamento**.

## Pedido do João (31/12), item por item

| Nº | Pedido | Situação |
|---|---|---|
| 1 | Botão na janela Scene que oculta todos os canvas | a fazer |
| 2 | Ao clicar num canvas, os outros ficam invisíveis durante a edição | a fazer |
| 3 | Mais de um canvas na cena: agrupar num objeto "Canvas Group" | a fazer |
| 4 | Hierarchy, barra de layers: botão direito > organizar objetos | a fazer |
| 5 | Distância da luz volumétrica configurável, com entrada suave ao aproximar | a fazer |
| 6 | Luz do tiro mais fraca, sem volumétrica e sem aparecer na câmera | a fazer |
| 7 | Partículas só no primeiro disparo | código pronto (BUG-440), falta build |
| 8 | Parâmetro com o número de zumbis (até 400), sem nascer perto do jogador | a fazer |
| 9 | Várias fontes: já existe? | a responder |
| 10 | Por que os reflexos RT estão no LP? Não havia reflexos DXR? | a responder |
| 11 | Mapa maior no FPS | a fazer |
| 12 | Mãos duplicadas: um par só para as duas armas | a fazer |
| 13 | Ordem de renderização por layer; arma e mãos por cima da parede, HUD acima de tudo; layer por código | a fazer |
| 14 | Sprite de disparo no cano | a fazer |
| 15 | Trail renderer, com preset de fumaça para o cano depois de muitos tiros | a fazer |
| 16 | Fumaça em cantos do mapa | a fazer |
| 17 | Presets de ragdoll: boneco e humanoide, com limites de ângulo | a fazer |
| 18 | Menu das janelas: caixa de seleção mal se vê se está marcada | a fazer |
| 19 | Sons da internet, pacotes leves | a fazer |
| 20 | Botão direito no rifle: luneta no centro, retícula própria e zoom feito no Light Prism | a fazer |
| 21 | Denoise do RT até 20 vezes o máximo atual; o mesmo no GI do LP e do RT; denoise para SSAO e GTAO | a fazer |
| 22 | FPS como referência de desempenho; modelos melhores | a fazer |
| 23 | Corrigir bugs, desempenho e as lacunas de `docs/arch/DESCOBERTAS.md` durante o trabalho | a fazer |
| 24 | Ajuda com mais informação | a fazer |
| 25 | O FPS usa o Narrative Controller (cutscene, animação ou partículas) | a fazer |
| 26 | Sangue convincente: espirra, cai e mancha o chão | a fazer |
| 27 | Cor da névoa nas configurações | a fazer |
| 28 | Desfoque mais fraco nos objetos distantes: seria mais realista? | a responder |

Regras do pedido: no máximo 4 subagentes (2 Seeker, Juiz e Flow), todos em Haiku; quem coordena confere tudo.
