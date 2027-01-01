# Diário 017: criação do Pong 3D

Registro de quem coordena, a pedido do João em 30/12/2026, para o Flow analisar depois. Conta o caminho inteiro de criar um jogo pequeno na ToolEngine: o que foi feito, onde travou e o que faltou. Não é parecer nem plano.

**Jogo:** `C:\Users\espir\Desktop\Pong 3D` (fora do repositório). Bola num túnel que quica nas quatro paredes, jogador contra computador, vence quem faz 5 pontos.

## Como foi feito, em ordem

| # | Passo | Como | Atrito |
|---|---|---|---|
| 1 | Procurar um ponto de partida | Ajuda, `docs/referencia` e `assets/samples` | Não há modelo de jogo pronto. Há mais de 50 exemplos de script soltos; nenhum mostra um jogo com início, placar e fim |
| 2 | Entender a pasta do projeto | Leitura da cena de exemplo | O formato da cena não está documentado para quem cria jogos |
| 3 | Escolher onde fica a lógica | Um script só, no objeto `Ball` | Foi preciso decidir sozinho; a ajuda não sugere uma forma de organizar a partida |
| 4 | Descobrir a API | Ajuda e `native_script_api.hpp` | Duas formas convivem: `ctx->fn(ctx->host, ...)` e `tool::Object`. A nova não cobre câmera, partículas nem Canvas, então o script mistura as duas |
| 5 | Placar | Variáveis `player` e `cpu` no Narrative, texto `{player}` no Canvas, `self.game.add` no script | Bom de usar. Mas a variável precisa existir no grafo do Narrative antes |
| 6 | Telas de início, vitória e derrota | Três Canvas ligados e desligados com `setCanvasVisible` | O botão manda um evento de texto; o script compara a palavra na mão |
| 7 | Som do quique | **Não foi possível** | Ver "O que faltou" |
| 8 | Montar os objetos | Programa Python que escreve a cena | Não representa um usuário comum: ele criaria os 37 objetos com o mouse. Esse caminho **não foi testado** |

## O que aconteceu ao jogar no editor (Vulkan)

- Tela inicial, começo pelo botão, bola, raquetes, partículas, torcida, placar e fim de jogo funcionam. Partida inteira jogada até 0 x 5, entre 440 e 480 FPS. A tela de vitória **não foi vista**.
- **Erro meu, com mensagem ruim do editor:** o script estava em `Scripts/`, fora de `Assets/`. O editor respondeu "Script file missing", embora o arquivo existisse. A mensagem deveria dizer que a pasta é que está errada.
- **Aviso W019 ("Mutable static") nas variáveis `//[visible]`:** a ajuda ensina essa forma e o editor reclama dela.
- **Aviso TOOL-W302 no primeiro Play:** pico de 254 a 506 ms em "Update (audio, pool)". Causa não investigada.

## O que faltou

1. **Tocar um som pelo script.** Não há função de áudio em `native_script_api.hpp`, versão 11. O bloco `audio` do Narrative só escreve no Console (`apps/editor/scene_logic.cpp`, `narrativeAction`). O som só toca sozinho no começo do Play (`playOnStart`). Um jogo não consegue tocar quique, tiro ou moeda.
2. **Blocos que só escrevem no Console.** Além de `audio`: `material`, `camera`, `dialogue`, `quest` e `damage`.
3. **Modelo de jogo pronto** para abrir, jogar e mudar.

## Perguntas para o Flow

- Qual seria a forma mais simples de tocar um som: `self.sound.play()` no objeto que tem a fonte de áudio, ou pelo nome do arquivo? O bloco `audio` precisa andar junto.
- `tool::Object` deve cobrir Canvas, partículas e câmera, para o script não misturar duas formas?
- Vale a engine trazer este Pong como modelo de projeto?
- O script tem 186 linhas para um Pong. O que a biblioteca deveria fazer por quem cria?

---

## Segunda versão: Pong 3D Lateral (30/12/2026)

Projeto em `Desktop\Pong 3D Lateral`, com três cenas (Menu, Jogo e Minigame) e câmera de lado. Montado por programa Python; o caminho com o mouse continua **não testado**.

**Rodado no editor, Vulkan, cena por cena:**

| Troca | Como | Resultado |
|---|---|---|
| Menu para Jogo com minigame | `loadScene("Jogo", {.miniScene, .music, .fade})` | o minigame apareceu; o botão "Jogar" surgiu quando o jogo ficou pronto |
| Menu para Jogo com capa | `changeSceneOnLoad("Jogo", {.image, .minTime = 3})` | capa na tela, depois o jogo |
| Menu para Jogo direto | `changeSceneOnLoad("Jogo")` | trocou sem fade |
| Jogo para Menu | `changeSceneOnLoad("Menu", {.leaveTime = 0.5f})` | voltou |
| Stop no meio do jogo | botão Stop | voltou à cena Menu, que era a aberta |

**Não testado aqui:** clique do mouse nos botões (as trocas foram pedidas por evento), o som medido na saída, teclado no minigame, vitória, jogo exportado, D3D12 e OpenGL.

**Defeitos da engine que o jogo mostrou:** BUG-429 (aviso falso de variável na troca), BUG-430 (aviso falso no `//[visible]`) e BUG-431 (texto do botão sempre preto).

**O script do menu tem 12 linhas.** A partida inteira, com placar, computador, som e partículas, está em um arquivo só.
