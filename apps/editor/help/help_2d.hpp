// Ajuda: jogos 2D, Canvas, Sprite Editor e Mesh Editor. Os grupos se misturam aqui; help_content.hpp encaixa cada um no seu.
// Os trechos de codigo saem de samples/Plataforma2D, encurtados. Limites descritos valem para o codigo de hoje.
#pragma once
#include "help_types.hpp"

namespace editor {

// Os mesmos scripts aparecem nos dois idiomas.
static const char* const kHelp2dHero = R"H(```
#include "tool/core/script.hpp"
#include <math.h>

//[visible]
float velocidade = 6.0f;
//[visible]
float pulo = 12.5f;

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  tool::Object self(ctx);
  const float quer = self.input.axis("moveX");   // A e D, o analogico ou os botoes na tela
  const float falta = quer * velocidade - self.body.velocityX();
  self.body.impulse(falta * fminf(1.0f, 12.0f * dt), 0, 0);

  if (self.input.pressed("jump") && self.body.grounded()) self.body.impulse(0, pulo, 0);
}
```)H";

static const char* const kHelp2dCoin = R"H(```
#include "tool/core/script.hpp"
#include <string.h>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* evento) {
  const char* quem = tool::entered(evento);
  if (!quem || strcmp(quem, "Heroi") != 0) return;
  tool::Object self(ctx);
  self.game.add("moedas", 1);
  self.active = false;
}
```)H";

static const char* const kHelp2dCanvasEn = R"H(# The basics
A Canvas is a sheet of glass over the game: score, lives, buttons. It does not move with the level.
1. Press "+ Create" > Canvas.
2. In the Hierarchy, right-click the Canvas > "Add element" > Text.
3. Select the element. In the Inspector type the text, then move "Position X (anchor)" and "Position Y (anchor)".
4. Press Play: the text stays on the screen.
# Position and size
Position is the top left corner of the element, as a fraction of the canvas: 0 is left or top, 1 is right or bottom. "Width" and "Height" are fractions too. "Order Z" decides who is in front.
The Canvas itself has "Anchor X/Y", "Offset X/Y", "Canvas width" and "Canvas height". "Resize" = "Scale with camera" makes it grow with the screen.
# Showing variables
Write the name of a variable between braces: {moedas}. The variables are the ones of the Narrative Controller. A Bar has "Variable" and "Full at" instead.
A name that does not exist shows 0 and warns once in the Console (TOOL-W171). Check the spelling.
# Buttons
1. Add a Button and fill "Event name (on click)", for example abrir.
2. In the Narrative Controller, add a "trigger" node with event abrir and link what should happen.
3. Press Play and click the button.
Names starting with add_, sub_ or reset_ change a variable without any graph: add_moedas adds 1 to moedas.
If the name is an action of the Input Map (jump, moveX-, moveX+), the button also presses that action while it is held. That is how you make buttons for a phone; several fingers work at once.
The click goes to the Narrative Controller, not straight to your script. To reach a script, use an "action" node with name send and argument Object|event.
# Controlling Canvas from C++ (ABI 9)
In C++, a Canvas is a scene object. Show or hide it with `active`, and update `{variable}` texts or `Bar` values with `self.game.set(...)`:
```
#include "tool/core/script.hpp"

struct HudState { float hp = 100.0f; bool open = true; };

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  tool::Object self(ctx);
  auto& st = tool::state<HudState>(ctx);
  if (self.input.pressed("jump")) {
    st.open = !st.open;
    tool::Object(ctx, "HudCanvas").active = st.open;   // show or hide whole Canvas
  }
  st.hp = st.hp > 0.0f ? st.hp - 5.0f * dt : 100.0f;
  self.game.set("vida", st.hp);   // updates {vida} in Text and Bar with Action = "vida"
}
```
# Advanced
- Hide a whole screen at the start: turn off "Visible in game". The "action" node ui_show (argument: the Canvas name) shows it, ui_hide hides it.
- Other kinds: Panel, Image, Window (can hold child elements), Menu, List, Inventory and List container.
- Style: Button, Panel, Bar, Window and Menu have ready-made looks (Modern, Retro, Pixel, Neon, Glow, Binary...). The color of the element is the base.
- Touch stick and Touch D-pad: "Axes" = move drives moveX and moveY of the Input Map. Touch button works like a Button. They also answer to the mouse, for testing.
# Reticle
1. Add element > Reticle. It is born in the middle of the screen, with one entry in the list.
2. "New" creates another one, "Copy" repeats the active one, "Delete" removes it. Give each one the name of a weapon.
3. In the script: setReticle("Hud", "Reticle", "Rifle"); on each shot, reticleShot("Hud", "Reticle"); The first name is the Canvas, the second is the element.
It opens by itself when the player runs, jumps or falls, and closes with the zoom of the camera. In split screen, make one Canvas for each camera, each one with its own Reticle.
# More about text
- Text in its box: "Text horizontal" and "Text vertical" choose left, center or right and top, middle or bottom; "Text margin" keeps it away from the edge. To line text up with an icon, give both the same "Position Y" and "Height" and set "Text vertical" to Middle.)H";

static const char* const kHelp2dCanvasPt = R"H(# O básico
O Canvas é um vidro na frente do jogo: placar, vidas, botões. Ele não anda junto com a fase.
1. Aperte "+ Criar" > Canvas.
2. Na Hierarchy, botão direito no Canvas > "Adicionar elemento" > Texto.
3. Selecione o elemento. No Inspector escreva o texto e mexa em "Posição X (âncora)" e "Posição Y (âncora)".
4. Aperte Play: o texto fica na tela.
# Posição e tamanho
A posição é o canto de cima à esquerda do elemento, em fração do canvas: 0 é esquerda ou topo, 1 é direita ou base. "Largura" e "Altura" também são frações. "Ordem Z" decide quem fica na frente.
O próprio Canvas tem "Âncora X/Y", "Offset X/Y", "Largura do canvas" e a altura. "Redimensionar" = "Escalar com a câmera" faz ele crescer com a tela.
# Mostrar variáveis
Escreva o nome da variável entre chaves: {moedas}. As variáveis são as do Controlador Narrativo. O elemento Barra usa "Variável" e "Cheio em".
Um nome que não existe mostra 0 e avisa uma vez no Console (TOOL-W171). Confira a grafia.
# Botões
1. Adicione um elemento "Botão" e preencha "Nome do evento (ao clicar)", por exemplo abrir.
2. No Controlador Narrativo, crie um nó "trigger" com o evento abrir e ligue o que deve acontecer.
3. Aperte Play e clique no botão.
Nomes que começam com add_, sub_ ou reset_ mudam uma variável sem grafo nenhum: add_moedas soma 1 em moedas.
Se o nome é uma ação do Mapa de botões (jump, moveX-, moveX+), o botão também aperta essa ação enquanto está segurado. É assim que se faz botão para celular; vários dedos valem ao mesmo tempo.
O clique vai para o Controlador Narrativo, não direto para o seu script. Para chegar num script, use um nó "action" com nome send e argumento Objeto|evento.
# Controlando o Canvas em C++ (ABI 9)
Em C++, um Canvas é um objeto da cena. Mostre ou esconda com `active`, e atualize textos `{variavel}` ou barras `Bar` com `self.game.set(...)`:
```
#include "tool/core/script.hpp"

struct HudState { float hp = 100.0f; bool open = true; };

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  tool::Object self(ctx);
  auto& st = tool::state<HudState>(ctx);
  if (self.input.pressed("jump")) {
    st.open = !st.open;
    tool::Object(ctx, "HudCanvas").active = st.open;   // mostra ou esconde o Canvas inteiro
  }
  st.hp = st.hp > 0.0f ? st.hp - 5.0f * dt : 100.0f;
  self.game.set("vida", st.hp);   // atualiza {vida} em Text e Bar com Action = "vida"
}
```
# Avançado
- Tela escondida no começo: desligue "Visível no jogo". O nó "action" ui_show (argumento: o nome do Canvas) mostra, ui_hide esconde.
- Outros tipos: Painel, Imagem, Janela (aceita elementos filhos), Menu, Lista, Inventory e List container.
- Estilo: Botão, Painel, Barra, Janela e Menu têm visuais prontos (Moderno, Retrô, Pixel, Neon, Brilho, Binário...). A cor do elemento é a base.
- Alavanca de toque e Direcional de toque: "Eixos" = move aciona moveX e moveY do Mapa de botões. O Botão de toque funciona como um Botão. Todos respondem ao mouse, para testar.
# Retícula
1. Adicionar elemento > Retícula. Ela nasce no meio da tela, com uma mira na lista.
2. "Nova" cria outra, "Copiar" repete a ativa, "Excluir" apaga. Dê a cada uma o nome de uma arma.
3. No script: setReticle("Hud", "Reticle", "Rifle"); a cada tiro, reticleShot("Hud", "Reticle"); O primeiro nome é o do Canvas, o segundo é o do elemento.
Ela abre sozinha quando o jogador corre, pula ou cai, e fecha com o zoom da câmera. Na tela dividida, faça um Canvas para cada câmera, cada um com a sua Retícula.
# Mais sobre texto
- Texto na caixa: "Texto na horizontal" e "Texto na vertical" escolhem esquerda, centro ou direita e topo, meio ou base; "Margem do texto" afasta da borda. Para alinhar com um ícone, dê aos dois a mesma "Posição Y" e "Altura" e deixe "Texto na vertical" em Meio.)H";

inline HelpTopic help2dCanvasTopic() {
  return {"canvas", "Windows", "Canvas (screen UI)", "Canvas (interface na tela)", kHelp2dCanvasEn, kHelp2dCanvasPt};
}

inline constexpr const char* kHelp2dGame2dEn = R"H(# The basics
A 2D game uses five things. Each one has a single job.
- 2D scene: the flat world, X goes right and Y goes up. Z only decides depth for the camera.
- Camera 2D: what the player sees, without perspective.
- Sprite: a picture on an object. It does not collide with anything.
- Rigidbody 2D: the body that falls, pushes and is pushed.
- Canvas: text and buttons stuck to the screen (score, lives, menus).
# Your first 2D scene
1. On the start screen, under "New project", choose 2D and press "Create project". The scene comes with a camera, a Floor, a Player and a few colored squares.
2. In an existing project, look at the button next to Play: it shows the type of the scene. Press "3D" and it becomes "2D".
3. Press Play. The Player falls and lands on the Floor.
4. Add more pictures with "+ Create" > Sprite, then pick the file in the Inspector, field "Image".
# Camera
Select the camera. "2D camera (orthographic)" must be on. "Visible height (world units)" says how much of the level fits on screen: bigger number, smaller characters. "Principal" marks the camera the game uses.
# Which one do I need?
- Scenery you only look at: just a Sprite. "Order" decides who is in front (bigger is in front).
- Floor and walls: Sprite plus Rigidbody 2D with "Mass (0 = static)" at 0.
- Hero, box, ball: Sprite plus Rigidbody 2D with mass above 0. For characters, tick Z in "Freeze rotation": they stop tipping over.
- Elevator or door that slides on one line: tick X or Y in "Freeze position".
- Coin or anything you only touch: Sprite plus Rigidbody 2D with "Mass" 0 and "Trigger (detects, does not push)" on.
Add the body in the Inspector: "+ Add Resource" > Rigidbody 2D. The half width and half height are multiplied by the object's scale, so 0.5 fits a square sprite.
# One character, many animations
A character is ONE object. Standing, running and jumping are animations of the same Sprite, kept in one file (.toolsprite). The script picks one:
tool::Object self(ctx);
self.sprite.play("running");      // asking again does not restart it
self.sprite.flip = true;          // looks to the other side
The step by step is in the topic "Sprite Editor".
# Play in full screen
Press "Full screen" next to Play. If the game is stopped, it starts. Esc leaves and the game keeps running in the window. You can also move the mouse to the top of the screen: a bar with "Pause" and "Exit full screen" shows up. The first Esc belongs to the full screen; the game only gets Esc in the window.
# Keyboard, gamepad and touch with one script
Ask for the action, not for the key. The actions are the ones in Window > Input Map (jump, fire, moveX, moveY).
- self.input.pressed("jump"): only in the frame it was pressed. down is while held, released is when it lets go.
- self.input.axis("moveX"): from -1 (left) to 1 (right).
- Second player: self.input.down("Player 2/jump").
Buttons on the screen, to play on a phone:
1. In the Canvas, add a Button element. In "Event name (on click)", type jump.
2. Add two more, with moveX- and moveX+. They walk while held.
3. Press Play. Several fingers work at the same time; with the mouse, one button at a time.
A finger outside the buttons: for (int i = 0; auto t = self.input.touch(i); ++i). t.x and t.y go from 0 to 1, starting at the top left; t.finger is the same until the finger leaves. Up to 10 fingers. The mouse counts as one.
A button with the name of an action presses that action, and still sends its event as before.
# Touching, ground and score
- Who touched me: in ToolScript_OnEvent, tool::entered(event) gives the name of who arrived and tool::left(event) the name of who left.
- On the ground: self.body.grounded(). Speed: self.body.velocityX() and velocityY().
- Is it an enemy? tool::Object(ctx, name).hasTag("inimigo").
- Score: self.game.add("moedas", 1). The Canvas shows it with {moedas}. Create the variable in the Narrative Controller first.
- Without code: the "On Collision" tool also works with 2D bodies.)H";
inline constexpr const char* kHelp2dGame2dPt = R"H(# O básico
Um jogo 2D usa cinco coisas. Cada uma tem um trabalho só.
- Cena 2D: o mundo plano, X vai para a direita e Y para cima. O Z só decide a profundidade para a câmera.
- Câmera 2D: o que o jogador vê, sem perspectiva.
- Sprite: uma imagem num objeto. Ela não colide com nada.
- Rigidbody 2D: o corpo que cai, empurra e é empurrado.
- Canvas: textos e botões presos na tela (placar, vidas, menus).
# A primeira cena 2D
1. Na tela inicial, em "Novo projeto", escolha 2D e aperte "Criar projeto". A cena já vem com uma câmera, um Floor (chão), um Player e alguns quadrados coloridos.
2. Num projeto que já existe, olhe o botão ao lado do Play: ele mostra o tipo da cena. Aperte "3D" e ele vira "2D".
3. Aperte Play. O Player cai e para no chão.
4. Ponha mais imagens com "+ Criar" > Sprite e escolha o arquivo no Inspector, campo "Imagem".
# Câmera
Selecione a câmera. "Câmera 2D (ortográfica)" precisa estar ligada. "Altura visível (unidades do mundo)" diz quanto da fase cabe na tela: número maior, personagem menor. "Principal" marca a câmera que o jogo usa.
# Qual eu uso?
- Cenário que só se olha: apenas Sprite. "Ordem" decide quem fica na frente (maior fica na frente).
- Chão e paredes: Sprite mais Rigidbody 2D com "Massa (0 = estático)" em 0.
- Herói, caixa, bola: Sprite mais Rigidbody 2D com massa acima de 0. Em personagens, marque Z em "Travar rotação": eles param de tombar.
- Elevador ou porta que corre numa linha só: marque X ou Y em "Travar posição".
- Moeda ou o que só se encosta: Sprite mais Rigidbody 2D com "Massa" 0 e "Gatilho (detecta, não empurra)" ligado.
O corpo entra pelo Inspector: "+ Adicionar recurso" > Rigidbody 2D. A meia largura e a meia altura são multiplicadas pela escala do objeto, então 0,5 serve num sprite quadrado.
# Um personagem, várias animações
O personagem é UM objeto. Parado, correndo e pulando são animações do mesmo Sprite, guardadas num arquivo só (.toolsprite). O script escolhe:
tool::Object self(ctx);
self.sprite.play("correndo");     // pedir de novo não reinicia
self.sprite.flip = true;          // olha para o outro lado
O passo a passo está no tópico "Editor de Sprite".
# Jogar em tela cheia
Aperte "Tela cheia" ao lado do Play. Se o jogo está parado, ele começa. Esc sai, e o jogo continua rodando na janela. Também dá para levar o mouse ao topo da tela: aparece uma barra com "Pausar" e "Sair da tela cheia". O primeiro Esc é da tela cheia; o jogo só recebe o Esc na janela.
# Teclado, controle e toque com um script só
Pergunte pela ação, não pela tecla. As ações são as de Janela > Mapa de botões (jump, fire, moveX, moveY).
- self.input.pressed("jump"): só no quadro em que apertou. down é enquanto segura, released é quando solta.
- self.input.axis("moveX"): de -1 (esquerda) a 1 (direita).
- Segundo jogador: self.input.down("Player 2/jump").
Botões na tela, para jogar no celular:
1. No Canvas, adicione um elemento Botão. Em "Nome do evento (ao clicar)", escreva jump.
2. Adicione mais dois, com moveX- e moveX+. Eles andam enquanto estão segurados.
3. Aperte Play. Vários dedos funcionam ao mesmo tempo; com o mouse, um botão por vez.
Um dedo fora dos botões: for (int i = 0; auto t = self.input.touch(i); ++i). t.x e t.y vão de 0 a 1, começando no canto de cima à esquerda; t.finger é o mesmo até o dedo sair. São até 10 dedos. O mouse conta como um.
Um botão com o nome de uma ação aperta essa ação, e continua mandando o evento dele como antes.
# Encostar, chão e placar
- Quem encostou em mim: em ToolScript_OnEvent, tool::entered(evento) dá o nome de quem chegou, e tool::left(evento) o de quem saiu.
- Está no chão: self.body.grounded(). Velocidade: self.body.velocityX() e velocityY().
- É inimigo? tool::Object(ctx, nome).hasTag("inimigo").
- Placar: self.game.add("moedas", 1). O Canvas mostra com {moedas}. Antes, crie a variável no Controlador Narrativo.
- Sem código: a ferramenta "On Collision" também funciona com corpos 2D.)H";

inline constexpr const char* kHelp2dSpriteEn = R"H(# The basics
A sprite sheet is one picture with many drawings side by side. Here you cut it into frames and make animations. The buttons inside the window are in English.
1. Press "+ Create" > Sprite and pick your sheet in the Inspector, field "Image".
2. Open Window > Sprite Editor. The sheet appears.
3. Tab "Slice": press + on "Cols" and "Rows" until each drawing has its own cell. You see the grid lines.
4. Click a cell: the object in the scene shows that drawing.
# Make an animation
1. Tab "Anim": press "+New". A clip appears.
2. Press "Name", type andando and press Enter.
3. Click the first drawing on the sheet, then "+Frame" in the strip at the bottom. Do the same for the next ones.
4. Press "Play" in the strip to watch. "<-" and "->" change the order, "Del" removes a frame.
5. Set "FPS" and "Play: Loop" (or Once, or Ping-pong).
6. In the Inspector of the Sprite, set "Animation clip" to andando and turn on "Play on start".
7. Press Play: the character moves.
# Many animations in one character
1. In the Inspector of the Sprite, press "Create sprite file". A .toolsprite file appears next to the picture, with the slices and clips you already made. The old .sprite.json stays where it is.
2. Here, tab "Anim": press "+New" for each animation (standing, running, jumping). The Inspector field "Animation clip" becomes a list with all of them.
3. In the object's script, choose which one plays:
tool::Object self(ctx);
self.sprite.play("running");       // starts it; if it is already playing, nothing changes
self.sprite.restart("punch");      // always from the first frame
self.sprite.flip = true;           // mirror
self.sprite.speed = 2.0f;          // twice as fast
if (self.sprite.playing("punch")) { }
4. When a "Once" animation ends, the script receives the event anim: plus its name, such as anim:punch, in ToolScript_OnEvent.
Each animation needs its own name. A wrong name shows up in the Console as TOOL-E013, and the object keeps the drawing it had.
# More than one picture
A .toolsprite can join several sheets: choose another picture in "Image" and cut it. It joins the file with the first change. The editor shows one sheet at a time and keeps the others. Use the same .toolsprite in as many objects as you like.
In the Assets window, double-click a .toolsprite to open it here.
# Pivot and collider
Tab "Pivot": the pivot is the point that sits at the object's position. Use one of the nine buttons, or the Pivot tool (P) and drag.
Tab "Col": Box or Circle per frame. To use them in the game, the object needs a .toolsprite file and a Rigidbody 2D: turn on "Use frame collider" in the Inspector and the body changes shape with each frame. "Use frame pivot" does the same for the pivot.
# Saving
- Slices, names, pivots, colliders and clips are written on their own to the .toolsprite, or to image.sprite.json while there is none, when you release the mouse.
- "Save sprite" (Ctrl+E) writes right away. If you resized the image, the slices wait until you press "Save image".
- "Save image" saves the painted picture.
# Careful
- Changing Cols or Rows keeps name, pivot and collider of slices that stay in the same place. Frames whose slice disappears leave the clip, and the editor says how many.
- Cols and Rows only work with a Sprite object selected.
- Ctrl+Z acts on the window under the mouse: over this one it undoes here, over the scene it undoes the scene.
- If the .sprite.json is broken, the editor warns, makes a .bak copy and saves nothing. "Save sprite" recreates the file.
- The "Alpha" button finds the drawings by transparency. "Apply" turns them into slices, which can then be clip frames.
- Make the window bigger if the strip at the bottom is missing.
Wheel zooms, right or middle button drags the view. The other tools on the left paint: Pencil, Brush, Eraser, Fill, Line, Rectangle.)H";
inline constexpr const char* kHelp2dSpritePt = R"H(# O básico
Uma folha de sprites é uma imagem com vários desenhos lado a lado. Aqui você corta a folha em quadros e faz animações. Os botões de dentro da janela estão em inglês.
1. Aperte "+ Criar" > Sprite e escolha a folha no Inspector, campo "Imagem".
2. Abra Janela > Editor de Sprite. A folha aparece.
3. Aba "Slice": aperte + em "Cols" (colunas) e "Rows" (linhas) até cada desenho ter a sua célula. As linhas da grade aparecem.
4. Clique numa célula: o objeto na cena mostra aquele desenho.
# Fazer uma animação
1. Aba "Anim": aperte "+New". Surge um clipe.
2. Aperte "Name", digite andando e aperte Enter.
3. Clique no primeiro desenho da folha e depois em "+Frame" na fila de baixo. Faça o mesmo com os próximos.
4. Aperte "Play" na fila para assistir. "<-" e "->" mudam a ordem, "Del" tira um quadro.
5. Ajuste "FPS" e "Play: Loop" (ou Once, ou Ping-pong).
6. No Inspector do Sprite, ponha andando em "Clipe de animação" e ligue "Tocar ao iniciar".
7. Aperte Play: o personagem se mexe.
# Várias animações num personagem só
1. No Inspector do Sprite, aperte "Criar arquivo de sprite". Aparece um arquivo .toolsprite ao lado da imagem, com os recortes e clipes que você já fez. O .sprite.json antigo fica onde está.
2. Aqui, na aba "Anim", aperte "+New" para cada animação (parado, correndo, pulando). O campo "Clipe de animação" do Inspector vira uma lista com todas.
3. No script do objeto, escolha qual toca:
tool::Object self(ctx);
self.sprite.play("correndo");      // começa; se já está tocando, nada muda
self.sprite.restart("soco");       // sempre do primeiro quadro
self.sprite.flip = true;           // espelha
self.sprite.speed = 2.0f;          // duas vezes mais rápido
if (self.sprite.playing("soco")) { }
4. Quando uma animação "Once" acaba, o script recebe o evento anim: mais o nome dela, como anim:soco, em ToolScript_OnEvent.
Cada animação precisa de um nome próprio. Nome errado aparece no Console como TOOL-E013, e o objeto fica com o desenho que tinha.
# Mais de uma imagem
Um .toolsprite pode juntar várias folhas: escolha outra imagem em "Imagem" e recorte. Ela entra no arquivo na primeira alteração. O editor mostra uma folha por vez e guarda as outras. Use o mesmo .toolsprite em quantos objetos quiser.
Na janela Assets, clique duas vezes num .toolsprite para abrir aqui.
# Pivô e colisor
Aba "Pivot": o pivô é o ponto que fica na posição do objeto. Use um dos nove botões, ou a ferramenta Pivot (P) e arraste.
Aba "Col": Box ou Circle por quadro. Para usar no jogo, o objeto precisa de um arquivo .toolsprite e de um Rigidbody 2D: ligue "Usar colisor do quadro" no Inspector e o corpo muda de forma a cada quadro. "Usar pivô do quadro" faz o mesmo com o pivô.
# Salvar
- Recortes, nomes, pivôs, colisores e clipes são gravados sozinhos no .toolsprite, ou no imagem.sprite.json enquanto ele não existe, quando você solta o mouse.
- "Save sprite" (Ctrl+E) grava na hora. Se você redimensionou a imagem, os recortes esperam o "Save image".
- "Save image" salva a imagem pintada.
# Cuidado
- Mudar Cols ou Rows mantém nome, pivô e colisor dos recortes que ficam no mesmo lugar. Quadro cujo recorte some sai do clipe, e o editor diz quantos.
- Cols e Rows só funcionam com um objeto Sprite selecionado.
- Ctrl+Z vale para a janela embaixo do mouse: em cima desta, desfaz aqui; em cima da cena, desfaz a cena.
- Se o .sprite.json estiver estragado, o editor avisa, faz uma cópia .bak e não grava nada. "Save sprite" recria o arquivo.
- O botão "Alpha" acha os desenhos pela transparência. "Apply" transforma cada um em recorte, que pode ser quadro de clipe.
- Aumente a janela se a fila de baixo não aparecer.
A rodinha aproxima, o botão direito ou o do meio arrasta a vista. As outras ferramentas à esquerda pintam: Pencil, Brush, Eraser, Fill, Line, Rectangle.)H";

inline constexpr const char* kHelp2dMeshEn = R"H(# The basics
A mesh is the shape of a 3D object, made of points (vertices), lines (edges) and faces. Here you reshape it.
1. Press "+ Create" > Cube and keep it selected.
2. Open Window > Edit Mesh. The cube appears alone.
3. Drag with the right or middle button to look around. The wheel zooms. F frames the selection.
4. With the mouse over the window press 3 (Face). 1 is Vertex, 2 is Edge.
5. Click a face: it lights up. Shift or Ctrl with a click adds more.
6. Press E, move the mouse and click. A new block grows out of the face.
7. Press "Save scene": the scene is saved with the new shape.
# Moving things
G moves, R rotates, S scales: drag the colored handles. A selects all, Ctrl+I inverts. Drag on empty space to select with a box (Shift adds, Ctrl removes). Alt+A selects nothing.
# Hiding parts
- H hides the selected faces, Shift+H hides everything else and Alt+H shows all again.
- Hidden parts are only out of sight: nothing is deleted or saved.
# Tools
- E extrude and I inset: select faces first.
- Ctrl+B bevel: rounds the selected edges.
- Ctrl+R loop cut: select an edge. It needs four sided faces; if not, press Alt+J (Tris to Quads).
- Subdivide, Fill Holes, Merge (M), Weld (Alt+M), Dissolve (Ctrl+X), Flip Normals (Alt+N), Delete (Del).
During E, I, Ctrl+B and Ctrl+R you can type the value. Click or Enter applies, Esc or right button cancels.
# Tabs on the right
Props (views, smooth or flat shading), Mod (mirror, decimate), UV (checker), Mat (material slots) and Stats (counts and mesh problems).
# Careful
- Once edited, the object becomes a model: each step is a file in Meshes/edit.
- "Export OBJ" and "Export glTF" write to Meshes/export_mesh.obj and .gltf. The next export overwrites them: rename the file if you want to keep it.
- Ctrl+Z acts on the window under the mouse: over this one it undoes here, over the scene it undoes the scene.
- A locked object cannot be edited.
- There is no paint brush here yet.)H";
inline constexpr const char* kHelp2dMeshPt = R"H(# O básico
Uma malha é a forma de um objeto 3D, feita de pontos (vértices), linhas (arestas) e faces. Aqui você muda essa forma.
1. Aperte "+ Criar" > Cubo e deixe o cubo selecionado.
2. Abra Janela > Editar malha. O cubo aparece sozinho.
3. Arraste com o botão direito ou o do meio para olhar em volta. A rodinha aproxima. F enquadra a seleção.
4. Com o mouse em cima da janela aperte 3 (Face). 1 é Vertex (vértice), 2 é Edge (aresta).
5. Clique numa face: ela acende. Shift ou Ctrl no clique soma outras.
6. Aperte E, mova o mouse e clique. Um bloco novo cresce da face.
7. Aperte "Save scene": a cena é salva com a forma nova.
# Mexer
G move, R gira, S escala: arraste as alças coloridas. A seleciona tudo, Ctrl+I inverte. Arraste no vazio para selecionar com uma caixa (Shift soma, Ctrl tira). Alt+A tira toda a seleção.
# Esconder partes
- H esconde as faces selecionadas, Shift+H esconde todo o resto e Alt+H mostra tudo de novo.
- O que está escondido só some da vista: nada é apagado nem salvo.
# Ferramentas
- E (extrude) e I (inset): selecione faces antes.
- Ctrl+B (bevel): arredonda as arestas selecionadas.
- Ctrl+R (loop cut): selecione uma aresta. Precisa de faces de quatro lados; se não houver, aperte Alt+J (Tris to Quads).
- Subdivide, Fill Holes, Merge (M), Weld (Alt+M), Dissolve (Ctrl+X), Flip Normals (Alt+N), Delete (Del).
Durante E, I, Ctrl+B e Ctrl+R dá para digitar o valor. Clique ou Enter aplica, Esc ou botão direito cancela.
# Abas da direita
Props (vistas, sombreamento liso ou facetado), Mod (espelho, simplificar), UV (xadrez), Mat (materiais por face) e Stats (contagens e defeitos da malha).
# Cuidado
- Depois de editado, o objeto vira um modelo: cada passo é um arquivo em Meshes/edit.
- "Export OBJ" e "Export glTF" gravam Meshes/export_mesh.obj e .gltf. A próxima exportação grava por cima: renomeie o arquivo se quiser guardar.
- Ctrl+Z vale para a janela embaixo do mouse: em cima desta, desfaz aqui; em cima da cena, desfaz a cena.
- Objeto travado não pode ser editado.
- Ainda não há pincel de pintura aqui.)H";

inline HelpTopic help2dTutorialTopic() {
  return {"tutorial_platform_2d", "Scripts", "Tutorial: a 2D platform hero", "Tutorial: herói de plataforma 2D",
joinHelp({R"H(# What you will build
A square hero that walks, jumps, picks up a coin and shows the score. The complete game, with enemies and animation, is the folder samples/Plataforma2D: on the start screen use "Open folder".
You need Visual Studio with C++ installed to compile scripts.
# 1. Project
1. "New project", choose 2D, press "Create project". You see a floor and some squares.
2. Delete "Block A" and "Block B".
# 2. The hero
1. Select "Player" and change its "Name" to Heroi. The coin looks for this name.
2. In "Rigidbody 2D (plane XY)": "Mass" 1, "Gravity scale" 3, and tick Z in "Freeze rotation".
3. In "ToolObject Script" press "Add Script", then "Edit script". Replace everything with this and save:
)H",
  kHelp2dHero,
  R"H(
4. Press Play. The first time the editor compiles and stays still for a while. Then A and D walk and Space jumps. A gamepad works too: left stick and the bottom button. To play with fingers, see "Keyboard, gamepad and touch" in "Making a 2D game".
# 3. The coin
1. Press Stop. Select "Coin" and change its name to Moeda.
2. "+ Add Resource" > Rigidbody 2D. Put "Mass" in 0 and turn on "Trigger (detects, does not push)": the coin notices the hero without pushing.
3. Add Script, "Edit script", replace everything and save:
)H",
  kHelp2dCoin,
  R"H(
4. Press Play and jump into the coin: it disappears.
# 4. Count it
1. Open Window > Narrative Controller. It already shows the graph of this scene.
2. In "Variables", type moedas in the empty field, press + and then Save.
The script already adds 1 with self.game.add. To do it with blocks: change that line to tool::Object(ctx, "Heroi").send("moeda"), then in the graph link a "trigger" node (event = moeda, mode = reactivable) to an "add" node (variable = moedas, value = 1). Use one way or the other, or each coin counts twice.
# 5. Show it
1. "+ Create" > Canvas.
2. Right-click the Canvas > "Add element" > Text.
3. In "Text" type: Moedas: {moedas}
4. Press Play. Take the coin: the number goes from 0 to 1.
# Where to go next
- More coins: copy the Moeda object. Each copy works alone.
- Camera that follows: read Camera.tool.cpp in samples/Plataforma2D.
- Animation: see the topic "Sprite Editor". The hero of the example is one object with three animations, and Heroi.tool.cpp picks one with self.sprite.play.
- Enemies: give them a tag and read Heroi.tool.cpp in the same folder.)H"}),
joinHelp({R"H(# O que você vai construir
Um herói quadrado que anda, pula, pega uma moeda e mostra o placar. O jogo completo, com inimigos e animação, é a pasta samples/Plataforma2D: na tela inicial use "Abrir pasta".
Para compilar scripts é preciso ter o Visual Studio com C++ instalado.
# 1. Projeto
1. "Novo projeto", escolha 2D, aperte "Criar projeto". Aparecem um chão e alguns quadrados.
2. Apague "Block A" e "Block B".
# 2. O herói
1. Selecione "Player" e mude o "Nome" para Heroi. A moeda procura esse nome.
2. Em "Rigidbody 2D (plano XY)": "Massa" 1, "Escala da gravidade" 3, e marque Z em "Travar rotação".
3. Em "Script ToolObject" aperte "Adicionar Script" e depois "Editar script". Troque tudo por este e salve:
)H",
  kHelp2dHero,
  R"H(
4. Aperte Play. Na primeira vez o editor compila e fica parado um tempo. Depois A e D andam e Espaço pula. O controle também vale: analógico esquerdo e o botão de baixo. Para jogar com os dedos, veja "Teclado, controle e toque" em "Como montar um jogo 2D".
# 3. A moeda
1. Aperte Parar. Selecione "Coin" e mude o nome para Moeda.
2. "+ Adicionar recurso" > Rigidbody 2D. Deixe "Massa" em 0 e ligue "Gatilho (detecta, não empurra)": a moeda percebe o herói sem empurrar.
3. Adicionar Script, "Editar script", troque tudo e salve:
)H",
  kHelp2dCoin,
  R"H(
4. Aperte Play e pule na moeda: ela some.
# 4. Contar
1. Abra Janela > Controlador Narrativo. Ele já mostra o grafo desta cena.
2. Em "Variáveis", digite moedas no campo vazio, aperte + e depois "Salvar".
O script já soma 1 com self.game.add. Para fazer com blocos: troque essa linha por tool::Object(ctx, "Heroi").send("moeda") e, no grafo, ligue um nó "trigger" (event = moeda, mode = reactivable) a um nó "add" (variable = moedas, value = 1). Use um jeito ou o outro, senão cada moeda conta duas vezes.
# 5. Mostrar
1. "+ Criar" > Canvas.
2. Botão direito no Canvas > "Adicionar elemento" > Texto.
3. Em "Texto" escreva: Moedas: {moedas}
4. Aperte Play. Pegue a moeda: o número vai de 0 para 1.
# Próximos passos
- Mais moedas: copie o objeto Moeda. Cada cópia funciona sozinha.
- Câmera que segue: leia o Camera.tool.cpp em samples/Plataforma2D.
- Animação: veja o tópico "Editor de Sprite". O herói do exemplo é um objeto com três animações, e o Heroi.tool.cpp escolhe uma com self.sprite.play.
- Inimigos: dê uma tag a eles e leia o Heroi.tool.cpp da mesma pasta.)H"})};
}

inline std::vector<HelpTopic> help2dTopics() {
  return {
    {"game_2d", "Basics", "Making a 2D game", "Como montar um jogo 2D", kHelp2dGame2dEn, kHelp2dGame2dPt},
    help2dCanvasTopic(),
    {"sprite_editor", "Windows", "Sprite Editor", "Editor de Sprite", kHelp2dSpriteEn, kHelp2dSpritePt},
    {"mesh_editor", "Windows", "Mesh Editor", "Editor de malha", kHelp2dMeshEn, kHelp2dMeshPt},
    help2dTutorialTopic(),
  };
}

}  // namespace editor
