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
| Até onde a câmera vai e a suavidade | Objeto `Camera 2D`, variáveis `minX`, `maxX` e `suavidade` |
| Quanto da fase aparece | Objeto `Camera 2D`, altura visível (10) |
| Onde o inimigo anda | Objetos `Inimigo 1` a `4`, variáveis `centro`, `alcance` e `velocidade` |
| Desenho e animações do herói | Clique duas vezes em `Assets/Sprites/heroi.toolsprite` |
| Placar, vidas e tempo | Aba Controlador Narrativo (`Assets/Narrative/Fase 1.narr.json`) |
| HUD e telas de fim | Canvas `HUD`, `Tela vitoria` e `Tela derrota` |

Para criar mais moedas ou inimigos, duplique um deles e dê um nome novo. A tag (`moeda` ou `inimigo`) vai junto, e é por ela que o jogo os encontra.

## Como as partes conversam

Moeda, inimigo e bandeira são **sensores**: Rigidbody 2D com "Trigger" ligado. Eles percebem quem encosta, sem empurrar. O script recebe o aviso em `ToolScript_OnEvent`, e `tool::entered(evento)` diz o nome de quem chegou. "Está no chão" é `self.body.grounded()`.

O script do herói e o das moedas só mandam avisos (`moeda`, `inimigo`, `dano`, `chegada`). O Narrative recebe cada um, muda as variáveis (`vidas`, `moedas`, `pontos`, `tempo`), e o Canvas mostra o valor de quem estiver entre chaves, como `{moedas}`.

O herói é um objeto só. As animações `parado`, `correndo` e `pulando` ficam em `heroi.toolsprite`, e o script escolhe uma com `self.sprite.play("correndo")`.

## Limites da engine que o jogo contorna

- A câmera segue o herói por script: a Tool "Follow" ainda não tem limites de fase.
- O primeiro Play compila os scripts e o editor fica parado; aqui levou 50 segundos. Os seguintes são imediatos.
