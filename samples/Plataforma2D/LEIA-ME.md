# Plataforma 2D

Um jogo de plataforma pequeno e completo, para abrir, jogar e modificar. Abra a pasta `samples/Plataforma2D` na tela inicial do editor e aperte **Play**.

| Tecla | O que faz |
|---|---|
| A / D ou setas | Anda |
| Espaço, W ou seta para cima | Pula (segurar pula mais alto) |
| R, ou o botão "Jogar de novo" | Recomeça |

Pegue as moedas, pule em cima dos inimigos e chegue à bandeira em 120 segundos, com 3 vidas. Cair no buraco ou encostar no inimigo tira uma vida.

## Onde mexer

| Quero mudar | Lugar |
|---|---|
| Velocidade e altura do pulo | Objeto `Heroi`, variáveis `velocidade` e `pulo` do script |
| Até onde a câmera vai e a suavidade | Objeto `Main Camera`, variáveis `minX`, `maxX` e `suavidade` |
| Quanto da fase aparece | Objeto `Main Camera`, altura visível (10) |
| Onde o inimigo anda | Objetos `Inimigo 1` a `4`, variáveis `centro`, `alcance` e `velocidade` |
| Placar, vidas e tempo | Aba Controlador Narrativo (`Assets/Narrative/Fase 1.narr.json`) |
| HUD e telas de fim | Canvas `HUD`, `Tela vitoria` e `Tela derrota` |

Ao criar mais moedas ou inimigos, continue a numeração do nome e aumente `kMoedas` ou `kInimigos` no começo de `Heroi.tool.cpp`.

## Como as partes conversam

O script do herói e o das moedas só mandam avisos (`moeda`, `inimigo`, `dano`, `chegada`). O Narrative recebe cada um, muda as variáveis (`vidas`, `moedas`, `pontos`, `tempo`), e o Canvas mostra o valor de quem estiver entre chaves, como `{moedas}`.

## Limites da engine que o jogo contorna

- Script não lê velocidade nem contato de corpo 2D: "está no chão" é calculado pela altura parada por 50 ms.
- Script não troca a animação do sprite: o herói tem três filhos (parado, correndo, pulando) e o script mostra um por vez.
- Script não escreve direto no Canvas: por isso o placar passa pelo Narrative.
- Moeda e inimigo encostam por distância, sem corpo físico.
- O primeiro Play compila os scripts e o editor fica parado; aqui levou 50 segundos. Os seguintes são imediatos.
