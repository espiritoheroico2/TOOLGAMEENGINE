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

static float xAntes = 0.0f, yAntes = 0.0f, noChao = 0.0f;

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  xAntes = ctx->pos[0];
  yAntes = ctx->pos[1];
  noChao = 0.0f;
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (dt <= 0.0f) return;
  tool::Object self(ctx);
  const float vx = (ctx->pos[0] - xAntes) / dt, vy = (ctx->pos[1] - yAntes) / dt;
  xAntes = ctx->pos[0];
  yAntes = ctx->pos[1];
  noChao = fabsf(vy) < 0.4f ? noChao + dt : 0.0f;

  float quer = 0.0f;
  if (ctx->keyDown(ctx->host, "D") || ctx->keyDown(ctx->host, "Right")) quer += 1.0f;
  if (ctx->keyDown(ctx->host, "A") || ctx->keyDown(ctx->host, "Left")) quer -= 1.0f;
  self.body.impulse((quer * velocidade - vx) * fminf(1.0f, 12.0f * dt), 0, 0);

  if (ctx->keyPressed(ctx->host, "Space") && noChao > 0.05f) {
    self.body.impulse(0, pulo, 0);
    noChao = 0.0f;
  }
}
```)H";

static const char* const kHelp2dCoin = R"H(```
#include "tool/core/script.hpp"
#include <math.h>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float heroi[3];
  if (!ctx->lookupPos(ctx->host, "Heroi", heroi)) return;
  if (fabsf(heroi[0] - ctx->pos[0]) > 0.65f || fabsf(heroi[1] - ctx->pos[1]) > 0.95f) return;
  tool::Object(ctx, "Heroi").send("moeda");
  tool::Object(ctx).active = false;
}
```)H";

inline std::vector<HelpTopic> help2dTopics() {
  return {
  {"game_2d", "Basics", "Making a 2D game", "Como montar um jogo 2D",
R"H(# The basics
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
- Hero, box, ball: Sprite plus Rigidbody 2D with mass above 0. Turn on "Freeze rotation" for characters.
- Coin or anything you only touch: Sprite plus a script that measures the distance.
Add the body in the Inspector: "+ Add Resource" > Rigidbody 2D. The half width and half height are multiplied by the object's scale, so 0.5 fits a square sprite.
# Limits today
- A script cannot read the speed or the contacts of a 2D body. "On the ground" is measured by how little the height changes.
- The "On Collision" tool does not work with 2D bodies. Use distance in a script.
- A script cannot change the animation of a sprite. Make one child object per animation and turn them on and off.
- A script cannot write on the Canvas. Send an event and let the Narrative Controller change the variable.)H",
R"H(# O básico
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
- Herói, caixa, bola: Sprite mais Rigidbody 2D com massa acima de 0. Ligue "Travar rotação" em personagens.
- Moeda ou o que só se encosta: Sprite mais um script que mede a distância.
O corpo entra pelo Inspector: "+ Adicionar recurso" > Rigidbody 2D. A meia largura e a meia altura são multiplicadas pela escala do objeto, então 0,5 serve num sprite quadrado.
# Limites de hoje
- Script não lê a velocidade nem os contatos de um corpo 2D. "Está no chão" se mede por quase não mudar de altura.
- A ferramenta "On Collision" não funciona com corpos 2D. Use a distância num script.
- Script não troca a animação de um sprite. Faça um objeto filho por animação e ligue e desligue.
- Script não escreve no Canvas. Mande um evento e deixe o Controlador Narrativo mudar a variável.)H"},

  {"canvas", "Windows", "Canvas (screen UI)", "Canvas (interface na tela)",
R"H(# The basics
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
A name that does not exist shows 0 without any warning. Check the spelling.
# Buttons
1. Add a Button and fill "Event name (on click)", for example abrir.
2. In the Narrative Controller, add a "trigger" node with event abrir and link what should happen.
3. Press Play and click the button.
Names starting with add_, sub_ or reset_ change a variable without any graph: add_moedas adds 1 to moedas.
The click goes to the Narrative Controller, not straight to your script. To reach a script, use an "action" node with name send and argument Object|event.
# Advanced
- Hide a whole screen at the start: turn off "Visible in game". The "action" node ui_show (argument: the Canvas name) shows it, ui_hide hides it.
- Other kinds: Panel, Image, Window, Menu, List, Inventory and List container.
- Limit: text cannot be aligned yet. In the game it sits at the top of its box, so lower "Position Y" until it looks centered.)H",
R"H(# O básico
O Canvas é um vidro na frente do jogo: placar, vidas, botões. Ele não anda junto com a fase.
1. Aperte "+ Criar" > Canvas.
2. Na Hierarchy, botão direito no Canvas > "Add element" > Texto.
3. Selecione o elemento. No Inspector escreva o texto e mexa em "Posição X (âncora)" e "Posição Y (âncora)".
4. Aperte Play: o texto fica na tela.
# Posição e tamanho
A posição é o canto de cima à esquerda do elemento, em fração do canvas: 0 é esquerda ou topo, 1 é direita ou base. "Largura" e "Altura" também são frações. "Ordem Z" decide quem fica na frente.
O próprio Canvas tem "Âncora X/Y", "Offset X/Y", "Largura do canvas" e a altura. "Redimensionar" = "Escalar com a câmera" faz ele crescer com a tela.
# Mostrar variáveis
Escreva o nome da variável entre chaves: {moedas}. As variáveis são as do Controlador Narrativo. O elemento Barra usa "Variável" e "Cheio em".
Um nome que não existe mostra 0 sem nenhum aviso. Confira a grafia.
# Botões
1. Adicione um elemento "Botão" e preencha "Nome do evento (ao clicar)", por exemplo abrir.
2. No Controlador Narrativo, crie um nó "trigger" com o evento abrir e ligue o que deve acontecer.
3. Aperte Play e clique no botão.
Nomes que começam com add_, sub_ ou reset_ mudam uma variável sem grafo nenhum: add_moedas soma 1 em moedas.
O clique vai para o Controlador Narrativo, não direto para o seu script. Para chegar num script, use um nó "action" com nome send e argumento Objeto|evento.
# Avançado
- Tela escondida no começo: desligue "Visível no jogo". O nó "action" ui_show (argumento: o nome do Canvas) mostra, ui_hide esconde.
- Outros tipos: Painel, Imagem, Janela, Menu, Lista, Inventory e List container.
- Limite: ainda não dá para alinhar o texto. No jogo ele fica no topo da caixa; abaixe a "Posição Y" até parecer centrado.)H"},

  {"sprite_editor", "Windows", "Sprite Editor", "Editor de Sprite",
R"H(# The basics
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
6. In the Inspector of the Sprite, write andando in "Animation clip" and turn on "Play on start".
7. Press Play: the character moves.
One sheet can hold many clips: press "+New" again for jumping, running and so on.
# Pivot and collider
Tab "Pivot": the pivot is the point that sits at the object's position. Use one of the nine buttons, or the Pivot tool (P) and drag.
Tab "Col": Box or Circle per frame. Today the game does not use these colliders: to collide, give the object a Rigidbody 2D.
# Saving
- Changes to clips and named points are written to the file image.sprite.json on their own.
- Names, colliders and pivots chosen by the nine buttons are not: press "Export" (Ctrl+E) before leaving.
- "Save PNG" saves the painted picture.
# Careful
- Set Cols and Rows first. Changing them later erases slice names, pivots and colliders, and your clips point to other drawings.
- Cols and Rows only work with a Sprite object selected.
- Ctrl+Z also undoes things in the scene. Use the Undo button of this window.
- If the .sprite.json is broken it is ignored without warning, and the next change overwrites it. Keep a copy.
- The "Alpha" button finds drawings by transparency. It is good to show one of them, but they are not frames for clips.
- Make the window bigger if the strip at the bottom is missing.
Wheel zooms, right or middle button drags the view. The other tools on the left paint: Pencil, Brush, Eraser, Fill, Line, Rectangle.)H",
R"H(# O básico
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
6. No Inspector do Sprite, escreva andando em "Clipe de animação" e ligue "Tocar ao iniciar".
7. Aperte Play: o personagem se mexe.
Uma folha guarda vários clipes: aperte "+New" de novo para pular, correr e assim por diante.
# Pivô e colisor
Aba "Pivot": o pivô é o ponto que fica na posição do objeto. Use um dos nove botões, ou a ferramenta Pivot (P) e arraste.
Aba "Col": Box ou Circle por quadro. Hoje o jogo não usa esses colisores: para colidir, dê ao objeto um Rigidbody 2D.
# Salvar
- Mudanças em clipes e em pontos nomeados são gravadas sozinhas no arquivo imagem.sprite.json.
- Nomes, colisores e pivôs escolhidos pelos nove botões não: aperte "Export" (Ctrl+E) antes de sair.
- "Save PNG" salva a imagem pintada.
# Cuidado
- Acerte Cols e Rows primeiro. Mudar depois apaga nomes, pivôs e colisores dos recortes, e os clipes passam a apontar para outros desenhos.
- Cols e Rows só funcionam com um objeto Sprite selecionado.
- Ctrl+Z também desfaz coisas na cena. Use o botão Undo desta janela.
- Um .sprite.json estragado é ignorado sem aviso, e a próxima mudança grava por cima. Guarde uma cópia.
- O botão "Alpha" acha os desenhos pela transparência. Serve para mostrar um deles, mas eles não viram quadros de clipe.
- Aumente a janela se a fila de baixo não aparecer.
A rodinha aproxima, o botão direito ou o do meio arrasta a vista. As outras ferramentas à esquerda pintam: Pencil, Brush, Eraser, Fill, Line, Rectangle.)H"},

  {"mesh_editor", "Windows", "Mesh Editor", "Editor de malha",
R"H(# The basics
A mesh is the shape of a 3D object, made of points (vertices), lines (edges) and faces. Here you reshape it.
1. Press "+ Create" > Cube and keep it selected.
2. Open Window > Edit Mesh. The cube appears alone.
3. Drag with the right or middle button to look around. The wheel zooms. F frames the selection.
4. With the mouse over the window press 3 (Face). 1 is Vertex, 2 is Edge.
5. Click a face: it lights up. Shift or Ctrl with a click adds more.
6. Press E, move the mouse and click. A new block grows out of the face.
7. Press "Save": the scene is saved with the new shape.
# Moving things
G moves, R rotates, S scales: drag the colored handles. A selects all, Ctrl+I inverts. Drag on empty space to select with a box (Shift adds, Ctrl removes).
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
- "OBJ" and "glTF" export to Meshes/export_mesh.obj and .gltf. The next export overwrites them: rename the file if you want to keep it.
- Ctrl+Z also acts on the scene. Use the Undo button of this window.
- A locked object cannot be edited.
- There is no paint brush here yet.)H",
R"H(# O básico
Uma malha é a forma de um objeto 3D, feita de pontos (vértices), linhas (arestas) e faces. Aqui você muda essa forma.
1. Aperte "+ Criar" > Cubo e deixe o cubo selecionado.
2. Abra Janela > Editar malha. O cubo aparece sozinho.
3. Arraste com o botão direito ou o do meio para olhar em volta. A rodinha aproxima. F enquadra a seleção.
4. Com o mouse em cima da janela aperte 3 (Face). 1 é Vertex (vértice), 2 é Edge (aresta).
5. Clique numa face: ela acende. Shift ou Ctrl no clique soma outras.
6. Aperte E, mova o mouse e clique. Um bloco novo cresce da face.
7. Aperte "Save": a cena é salva com a forma nova.
# Mexer
G move, R gira, S escala: arraste as alças coloridas. A seleciona tudo, Ctrl+I inverte. Arraste no vazio para selecionar com uma caixa (Shift soma, Ctrl tira).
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
- "OBJ" e "glTF" exportam para Meshes/export_mesh.obj e .gltf. A próxima exportação grava por cima: renomeie o arquivo se quiser guardar.
- Ctrl+Z também age na cena. Use o botão Undo desta janela.
- Objeto travado não pode ser editado.
- Ainda não há pincel de pintura aqui.)H"},

  {"tutorial_platform_2d", "Scripts", "Tutorial: a 2D platform hero", "Tutorial: herói de plataforma 2D",
joinHelp({R"H(# What you will build
A square hero that walks, jumps, picks up a coin and shows the score. The complete game, with enemies and animation, is the folder samples/Plataforma2D: on the start screen use "Open folder".
You need Visual Studio with C++ installed to compile scripts.
# 1. Project
1. "New project", choose 2D, press "Create project". You see a floor and some squares.
2. Delete "Block A" and "Block B".
# 2. The hero
1. Select "Player" and change its "Name" to Heroi. The coin looks for this name.
2. In "Rigidbody 2D (plane XY)": "Mass" 1, "Gravity scale" 3, "Freeze rotation" on.
3. In "ToolObject Script" press "Add Script", then "Edit script". Replace everything with this and save:
)H",
  kHelp2dHero,
  R"H(
4. Press Play. The first time the editor compiles and stays still for a while. Then A and D (or the arrows) walk and Space jumps.
# 3. The coin
1. Press Stop. Select "Coin" and change its name to Moeda.
2. Add Script, "Edit script", replace everything and save:
)H",
  kHelp2dCoin,
  R"H(
3. Press Play and jump into the coin: it disappears.
# 4. Count it
1. Open Window > Narrative Controller. It already shows the graph of this scene.
2. In "Variables", type moedas in the empty field and press +.
3. Right-click the empty graph, add a "trigger" node. Set event = moeda and mode = reactivable.
4. Add an "add" node. Set variable = moedas and value = 1.
5. Drag a cable from the first to the second and press Save.
# 5. Show it
1. "+ Create" > Canvas.
2. Right-click the Canvas > "Add element" > Text.
3. In "Text" type: Moedas: {moedas}
4. Press Play. Take the coin: the number goes from 0 to 1.
# Where to go next
- More coins: copy the Moeda object. Each copy works alone.
- Camera that follows: read Camera.tool.cpp in samples/Plataforma2D.
- Animation: see the topic "Sprite Editor". A script cannot switch clips, so the example uses one child object for standing, one for running and one for jumping.
- The jump test above is simple: the top of the jump can fool it for an instant.)H"}),
joinHelp({R"H(# O que você vai construir
Um herói quadrado que anda, pula, pega uma moeda e mostra o placar. O jogo completo, com inimigos e animação, é a pasta samples/Plataforma2D: na tela inicial use "Abrir pasta".
Para compilar scripts é preciso ter o Visual Studio com C++ instalado.
# 1. Projeto
1. "Novo projeto", escolha 2D, aperte "Criar projeto". Aparecem um chão e alguns quadrados.
2. Apague "Block A" e "Block B".
# 2. O herói
1. Selecione "Player" e mude o "Nome" para Heroi. A moeda procura esse nome.
2. Em "Rigidbody 2D (plano XY)": "Massa" 1, "Escala da gravidade" 3, "Travar rotação" ligado.
3. Em "Script ToolObject" aperte "Adicionar Script" e depois "Editar script". Troque tudo por este e salve:
)H",
  kHelp2dHero,
  R"H(
4. Aperte Play. Na primeira vez o editor compila e fica parado um tempo. Depois A e D (ou as setas) andam e Espaço pula.
# 3. A moeda
1. Aperte Parar. Selecione "Coin" e mude o nome para Moeda.
2. Adicionar Script, "Editar script", troque tudo e salve:
)H",
  kHelp2dCoin,
  R"H(
3. Aperte Play e pule na moeda: ela some.
# 4. Contar
1. Abra Janela > Controlador Narrativo. Ele já mostra o grafo desta cena.
2. Em "Variáveis", digite moedas no campo vazio e aperte +.
3. Botão direito no grafo vazio, crie um nó "trigger". Deixe event = moeda e mode = reactivable.
4. Crie um nó "add". Deixe variable = moedas e value = 1.
5. Puxe um cabo do primeiro ao segundo e aperte "Salvar".
# 5. Mostrar
1. "+ Criar" > Canvas.
2. Botão direito no Canvas > "Add element" > Texto.
3. Em "Texto" escreva: Moedas: {moedas}
4. Aperte Play. Pegue a moeda: o número vai de 0 para 1.
# Próximos passos
- Mais moedas: copie o objeto Moeda. Cada cópia funciona sozinha.
- Câmera que segue: leia o Camera.tool.cpp em samples/Plataforma2D.
- Animação: veja o tópico "Editor de Sprite". Script não troca clipes, então o exemplo usa um objeto filho para parado, um para correndo e um para pulando.
- O teste de pulo acima é simples: o alto do pulo pode enganar por um instante.)H"})},
  };
}

}  // namespace editor
