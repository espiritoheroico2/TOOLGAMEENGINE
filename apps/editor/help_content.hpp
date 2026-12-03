// ToolEngine Editor - conteudo da janela Help (topicos + exemplos). Texto em INGLES e PORTUGUES (escolhido pelo idioma da UI).
// Marcacao simples: "# titulo", "- item", bloco ``` ... ``` = codigo (com botao Copiar), o resto = paragrafo.
// Para adicionar um topico: acrescente uma entrada em helpTopics(). O "id" e o que o icone "?" de cada janela abre.
#pragma once
#include <string>
#include <vector>

namespace editor {

struct HelpTopic {
  const char* id;
  const char* group;
  const char* titleEn;
  const char* titlePt;
  const char* bodyEn;
  const char* bodyPt;
  const char* titleEs = nullptr;
  const char* bodyEs = nullptr;
};

inline const std::vector<HelpTopic>& helpTopics() {
  static const std::vector<HelpTopic> t = {
  // ------------------------------------------------------------------------------------------------ BASICS
  {"start", "Basics", "Getting started", "Primeiros passos",
R"H(# Welcome
ToolEngine is a light 3D engine with an editor. Everything you see is a window you can drag, dock or close (Window menu).
# The 5-minute tour
- Hierarchy: the list of objects in the scene. "+ Create" adds cubes, cameras, lights, audio. Double-click an object to focus it.
- Inspector: the components of the selected object (position, mesh, physics, tools, script, tags).
- Scene: the editor view. Left click selects, W/E/R = Move/Rotate/Scale gizmo, right-drag looks around, middle-drag pans, wheel zooms.
- Game: what the Principal camera sees. Press Play to run physics, tools and sound.
- Assets: your project files. Drop .glb/.gltf/.fbx models and .wav/.mp3 sounds into the window to import them.
# Your first playable cube
1. Create > Cube. In the Inspector press "Add Physics" (Dynamic). Move it up a little.
2. Create > Plane, scale it to 14 x 14, press "Add Physics" and set Body = Static (it is the ground).
3. On the cube press "Add Tool > Jump". Press Play, then Space (or the A button of a gamepad).
Everything is saved with the scene (Ctrl+S). Ctrl+Z / Ctrl+Y undo and redo.)H",
R"H(# Bem-vindo
A ToolEngine e uma engine 3D leve com editor. Tudo que voce ve e uma janela que pode arrastar, encaixar ou fechar (menu Window).
# Tour de 5 minutos
- Hierarchy: lista de objetos da cena. "+ Create" adiciona cubos, cameras, luzes, audio. Clique duas vezes em um objeto para focar nele.
- Inspector: os componentes do objeto selecionado (posicao, malha, fisica, tools, script, tags).
- Scene: a visao do editor. Clique esquerdo seleciona, W/E/R = gizmo Mover/Girar/Escalar, arrastar com o direito gira a visao, botao do meio move, roda aproxima.
- Game: o que a camera Principal ve. Aperte Play para rodar fisica, tools e som.
- Assets: os arquivos do projeto. Solte modelos .glb/.gltf/.fbx e sons .wav/.mp3 na janela para importar.
# Seu primeiro cubo jogavel
1. Create > Cube. No Inspector aperte "Add Physics" (Dynamic). Suba-o um pouco.
2. Create > Plane, escale para 14 x 14, aperte "Add Physics" e troque Body = Static (e o chao).
3. No cubo aperte "Add Tool > Jump". Aperte Play e depois Espaco (ou o botao A do controle).
Tudo e salvo junto com a cena (Ctrl+S). Ctrl+Z / Ctrl+Y desfazem e refazem.)H"},

  {"scene", "Basics", "Scene view, gizmos and free navigation", "Janela Scene, gizmos e navegacao livre",
R"H(# Mouse
- Left click: select (a ray is cast from the cursor to the objects). Drag a gizmo handle to change the object.
- Right-drag: look around. Middle-drag: pan. Wheel: zoom.
- Double-click an object in the Hierarchy: the Scene view focuses on it.
# Gizmos
- W = Move (drag an arrow: one axis). E = Rotate (drag a ring). R = Scale (drag an axis tip, or the center square for uniform).
- Hold Ctrl while dragging to snap: 0.25 m, 15 degrees, 0.1 scale.
# Free navigation (Alt)
Press Alt inside the Scene view to fly like a first-person player: mouse looks, W A S D move, Q/E down/up, Shift is faster, wheel changes speed. Esc or Alt again leaves.
# Undo
Ctrl+Z undoes the last change (gizmo, Inspector, create, delete). Ctrl+Y or Ctrl+Shift+Z redoes.)H",
R"H(# Mouse
- Clique esquerdo: seleciona (um raio sai do cursor ate os objetos). Arraste uma alca do gizmo para alterar o objeto.
- Arrastar com o direito: olhar em volta. Botao do meio: mover a visao. Roda: zoom.
- Clique duplo em um objeto na Hierarchy: a Scene foca nele.
# Gizmos
- W = Mover (arraste uma seta: um eixo). E = Girar (arraste um anel). R = Escalar (arraste a ponta de um eixo, ou o quadrado central para escala uniforme).
- Segure Ctrl ao arrastar para encaixar: 0,25 m, 15 graus, 0,1 de escala.
# Navegacao livre (Alt)
Aperte Alt dentro da Scene para voar como um jogador em primeira pessoa: o mouse olha, W A S D andam, Q/E descem/sobem, Shift acelera, a roda muda a velocidade. Esc ou Alt de novo sai.
# Desfazer
Ctrl+Z desfaz a ultima mudanca (gizmo, Inspector, criar, apagar). Ctrl+Y ou Ctrl+Shift+Z refaz.)H"},

  {"objects", "Basics", "Objects, tags and scripts", "Objetos, tags e scripts",
R"H(# Objects
Every object has a Name and a Transform. Add what you need: Mesh Renderer (draws a shape or model), Light, Camera, Audio Source, Physics, Tools, Script.
# Tags
Tags group objects (for example "enemy"). Rename a tag in the Inspector and it changes on every object. Built-in tags (Principal, player, enemy) cannot be renamed, but you can link your own tag to one in Settings > Tags (for example "jogador" -> "player").
# Scripts (ToolObject)
Scripts are optional. "Add Script" in the Inspector creates Assets/Scripts/<Name>.tool.cpp with ToolScript_Start(ctx), ToolScript_Update(ctx, dt) and ToolScript_OnEvent(ctx, name). See "Script API (C++)".
- "Edit script" edits it inside the Inspector. "Edit external" opens it in your code editor (Settings > Project sets which one).
- Tools (Jump, Move, Follow, Spin, OnCollision) work without code. A C++ script can make the same movements: see the Script API topic.
# Script variables: //[visible]
Put the comment //[visible] alone on the line above a variable (let, var or const with a number, text or true/false) and it shows in the Inspector of the object that has the script. A text like "#FF8800" shows a color picker. The value you set in the Inspector is the one the variable has when Play starts.
# Entity Manager
Every scene has one Entity Manager object. It cannot be deleted or duplicated. Its script is Scripts/EntityManagerScript.tool.cpp in the game folder (created from a template the first time): the place where the game manages entities (LODs, impostors, mesh groups). You can edit it freely.)H",
R"H(# Objetos
Todo objeto tem Nome e Transform. Adicione o que precisar: Mesh Renderer (desenha uma forma ou modelo), Light, Camera, Audio Source, Physics, Tools, Script.
# Tags
Tags agrupam objetos (por exemplo "enemy"). Renomear uma tag no Inspector muda em todos os objetos. As tags pre-definidas (Principal, player, enemy) nao podem ser renomeadas, mas voce pode ligar uma tag sua a uma delas em Settings > Tags (por exemplo "jogador" -> "player").
# Scripts (ToolObject)
Scripts sao opcionais. "Add Script" no Inspector cria Assets/Scripts/<Nome>.tool.cpp com ToolScript_Start(ctx), ToolScript_Update(ctx, dt) e ToolScript_OnEvent(ctx, nome). Veja "API de script (C++)".
- "Edit script" edita dentro do Inspector. "Edit external" abre no seu editor de codigo (Settings > Project escolhe qual).
- Os scripts rodam durante o Play (C++ nativo, DLL com hot-reload). Sem codigo, use os Tools (Jump, Move, Follow, Spin, OnCollision). Veja o topico Script API.
# Variaveis do script: //[visible]
Escreva o comentario //[visible] sozinho na linha acima de uma variavel (let, var ou const com numero, texto ou true/false) e ela aparece no Inspector do objeto que tem o script. Um texto como "#FF8800" mostra um seletor de cor. O valor definido no Inspector e o que a variavel tem quando o Play comeca.
# Entity Manager
Toda cena tem um objeto Entity Manager. Ele nao pode ser apagado nem duplicado. O script dele e o Scripts/EntityManagerScript.tool.cpp na pasta do jogo (criado de um modelo na primeira vez): o lugar onde o jogo gerencia as entidades (LODs, impostores, grupos de malhas). Edite livremente.)H"},

  // ------------------------------------------------------------------------------------------------ PHYSICS
  {"physics", "Physics", "Physics (Newtoon)", "Fisica (Newtoon)",
R"H(# Add physics to an object
Inspector > Add Physics. Choose the Body:
- Static: never moves (ground, walls).
- Dynamic: falls, bounces and is pushed by others. Mass, friction and bounciness change how it behaves.
- Kinematic: moves only when YOU move it (platforms, doors); it pushes dynamic objects.
The collider size comes from the object's Scale. Collider = Auto uses a sphere for spheres and a box for everything else.
# World gravity (any axis)
Settings > Physics > Gravity X / Y / Z. Earth is (0, -9.81, 0). Try (0, 0, -9.81) to make the world "fall" toward -Z, or (0,0,0) for zero-g.
# Vector physics (per object)
Turn on "Vector physics" in an object's Physics component and give it its own gravity vector. It REPLACES the world gravity for that object only: a ball that falls sideways, a leaf that floats up, an enemy that walks on the ceiling.
# Triggers and events
Trigger = the object detects overlaps but does not push anything (pickup zones, damage areas). Use the OnCollision tool (Inspector > Add Tool).
# Tips
- Fast small objects: tick CCD so they cannot pass through walls.
- Stacks and piles: raise Solver iterations in Settings > Physics.
- Objects at rest go to sleep automatically (zero cost) and wake when touched.)H",
R"H(# Adicionar fisica a um objeto
Inspector > Add Physics. Escolha o Body:
- Static: nunca se move (chao, paredes).
- Dynamic: cai, quica e e empurrado pelos outros. Massa, atrito e quique mudam o comportamento.
- Kinematic: so se move quando VOCE o move (plataformas, portas); empurra os dinamicos.
O tamanho do collider vem da Escala do objeto. Collider = Auto usa esfera para esferas e caixa para o resto.
# Gravidade do mundo (qualquer eixo)
Settings > Physics > Gravity X / Y / Z. A Terra e (0, -9,81, 0). Teste (0, 0, -9,81) para o mundo "cair" para -Z, ou (0,0,0) para gravidade zero.
# Vector physics (por objeto)
Ligue "Vector physics" no componente Physics do objeto e de a ele um vetor de gravidade proprio. Ele SUBSTITUI a gravidade do mundo so para aquele objeto: uma bola que cai de lado, uma folha que sobe, um inimigo que anda no teto.
# Triggers e eventos
Trigger = o objeto detecta sobreposicao mas nao empurra nada (areas de coleta, areas de dano). Para isso use o tool OnCollision (Inspector > Add Tool).
# Dicas
- Objetos pequenos e rapidos: marque CCD para nao atravessarem paredes.
- Pilhas de objetos: aumente Solver iterations em Settings > Physics.
- Objetos parados dormem sozinhos (custo zero) e acordam ao serem tocados.)H"},

  {"tools", "Physics", "Tools (ready-made behaviors)", "Tools (comportamentos prontos)",
R"H(A Tool is a behavior you attach to an object, like adding an addon to its main code. Inspector > Add Tool.
- Jump: when the action (for example "jump") is pressed, the object jumps. Height = how high (m). "Allow air jump" enables double jumps. Needs a Dynamic Physics body.
- Move: reads two axes (moveX, moveY) from the Input Map and moves the object. Speed in m/s. "Face direction" turns the object. "Camera relative" moves relative to the Principal camera.
- Follow Target: moves this object (usually a camera) toward another object by name, keeping an offset. Smoothing 0 = glued, 8 = soft. "Look at target" aims at it.
- Spin: rotates continuously (degrees per second on X/Y/Z).
- On Collision: when this object touches another (optionally only objects with a tag): log a message, destroy the other, destroy itself, or bounce.
Tools can be combined: Move + Jump + Follow Target on the camera is a complete third-person controller. Each Tool has a "Player" field: which Input Map controller it listens to.)H",
R"H(Um Tool e um comportamento que voce acopla ao objeto, como adicionar um addon ao codigo principal dele. Inspector > Add Tool.
- Jump: quando a acao (por exemplo "jump") e apertada, o objeto pula. Height = altura (m). "Allow air jump" permite pulo duplo. Precisa de um corpo Dynamic.
- Move: le dois eixos (moveX, moveY) do Input Map e move o objeto. Speed em m/s. "Face direction" vira o objeto. "Camera relative" move em relacao a camera Principal.
- Follow Target: move este objeto (normalmente uma camera) ate outro objeto pelo nome, mantendo um deslocamento. Smoothing 0 = colado, 8 = suave. "Look at target" mira nele.
- Spin: gira continuamente (graus por segundo em X/Y/Z).
- On Collision: quando este objeto toca outro (opcionalmente so objetos com uma tag): escreve no Console, destroi o outro, destroi a si mesmo, ou quica.
Tools se combinam: Move + Jump no personagem e Follow Target na camera formam um controle em terceira pessoa completo. Cada Tool tem um campo "Player": qual controle do Input Map ele escuta.)H"},

  {"inputmap", "Physics", "Input Map (keyboard and gamepad)", "Mapa de botoes (teclado e controle)",
R"H(Window > Input Map. An Input Map has one controller map per player. Each map has actions:
- Button action: "jump" = key Space OR gamepad A. Both work at the same time.
- Axis action: "moveX" = key A (-) and D (+) OR the left stick X.
Pick keys and buttons from the lists, or press "Listen" and touch the key / button you want.
# Controllers
- Add as many maps as you want (Player 1, Player 2, ...). Each map picks its gamepad (1 to 4) or "keyboard only".
- Xbox controllers are read through XInput on Windows (SDL3); PlayStation and Switch pads work too. Buttons are by position: South = A on Xbox = Cross on PlayStation.
# Using actions
In Tools choose the action name and the Player. In C++ scripts, read the keys directly: ctx->keyPressed(ctx->host, "Space"), ctx->keyDown(ctx->host, "W"), ctx->mouseDx (see "Scripts: examples (C++)").
The map is saved in Project/input_map.json (plain text you can edit).)H",
R"H(Window > Input Map. Um Input Map tem um mapa de controle por jogador. Cada mapa tem acoes:
- Acao de botao: "jump" = tecla Espaco OU botao A do controle. Os dois funcionam juntos.
- Acao de eixo: "moveX" = tecla A (-) e D (+) OU o analogico esquerdo X.
Escolha teclas e botoes nas listas, ou aperte "Listen" e toque na tecla / botao desejado.
# Controles
- Adicione quantos mapas quiser (Player 1, Player 2, ...). Cada mapa escolhe seu controle (1 a 4) ou "so teclado".
- Controles Xbox sao lidos pelo XInput no Windows (via SDL3); controles de PlayStation e Switch tambem funcionam. Os botoes sao por posicao: South = A no Xbox = Cruz no PlayStation.
# Usando as acoes
Nos Tools escolha o nome da acao e o Player. Nos scripts C++, leia as teclas direto: ctx->keyPressed(ctx->host, "Space"), ctx->keyDown(ctx->host, "W"), ctx->mouseDx (veja "Scripts: exemplos (C++)").
O mapa fica em Project/input_map.json (texto que voce pode editar).)H"},

  {"node", "Physics", "Node (edit one object alone)", "Node (editar um objeto isolado)",
R"H(Right-click an object in the Hierarchy > Edit individual (or Window > Node). The Scene then shows only that object and its children; everything else is hidden for drawing and clicking. The Node window lists the object and its children: click a row to select it, and use the Inspector as usual.
"Exit isolation" brings the whole scene back. Isolation is only a view: the saved scene is not changed.)H",
R"H(Botao direito num objeto da Hierarchy > Edit individual (ou Window > Node). A Scene passa a mostrar so esse objeto e os filhos dele; o resto fica oculto para desenhar e clicar. A janela Node lista o objeto e os filhos: clique numa linha para seleciona-la e use o Inspector como sempre.
"Exit isolation" traz a cena inteira de volta. O isolamento e so uma visao: a cena salva nao muda.)H"},

  // ------------------------------------------------------------------------------------------------ EXAMPLES
  {"ex_jump", "Examples", "Example: make a cube jump", "Exemplo: fazer um cubo pular",
R"H(# With Tools (works today)
1. Create > Cube, then Add Physics (Dynamic). Put a static ground under it.
2. Add Tool > Jump. Action = jump, Height = 2, Player = 1.
3. Input Map: "jump" is Space and gamepad A by default. Change them to anything from the lists.
4. Press Play and press the key or button.
# The same thing in a C++ script
Scripted version (C++): not written for this case yet. Use the native Tool above, or see the C++ script examples in "Scripts: examples (C++)".
# Double jump
Scripted version (C++): not written for this case yet. Use the native Tool above, or see the C++ script examples in "Scripts: examples (C++)".
# Jump with only a gamepad button
In the Input Map clear the Keyboard field of "jump" and keep "A / Cross (South)".)H",
R"H(# Com Tools (funciona hoje)
1. Create > Cube e depois Add Physics (Dynamic). Coloque um chao estatico embaixo.
2. Add Tool > Jump. Action = jump, Height = 2, Player = 1.
3. Input Map: "jump" e Espaco e o botao A do controle por padrao. Troque por qualquer coisa das listas.
4. Aperte Play e a tecla ou botao.
# A mesma coisa em script C++
Versao em C++: ainda nao escrita para este caso. Use o Tool nativo acima, ou veja os exemplos de script em C++ em "Scripts: exemplos (C++)".
# Pulo duplo
Versao em C++: ainda nao escrita para este caso. Use o Tool nativo acima, ou veja os exemplos de script em C++ em "Scripts: exemplos (C++)".
# Pulo so com botao de controle
No Input Map limpe o campo Keyboard de "jump" e mantenha "A / Cross (South)".)H"},

  {"ex_move", "Examples", "Example: walk with WASD or the stick", "Exemplo: andar com WASD ou analogico",
R"H(# With Tools
Add Physics (Dynamic, "Freeze rotation" on) and Add Tool > Move: X axis = moveX, Y axis = moveY, Speed = 5. W A S D and the left stick move the object.
Turn on "Camera relative" so "forward" is where the Principal camera looks, and "Face direction" so the object turns.
# In a script
Scripted version (C++): not written for this case yet. Use the native Tool above, or see the C++ script examples in "Scripts: examples (C++)".
)H",
R"H(# Com Tools
Add Physics (Dynamic, "Freeze rotation" ligado) e Add Tool > Move: eixo X = moveX, eixo Y = moveY, Speed = 5. W A S D e o analogico esquerdo movem o objeto.
Ligue "Camera relative" para "frente" ser para onde a camera Principal olha, e "Face direction" para o objeto virar.
# Em script
Versao em C++: ainda nao escrita para este caso. Use o Tool nativo acima, ou veja os exemplos de script em C++ em "Scripts: exemplos (C++)".
)H"},

  {"ex_camera", "Examples", "Example: camera follows an object", "Exemplo: camera seguindo um objeto",
R"H(# With Tools
1. Name your player object "Player".
2. Select the Camera (tagged Principal). Add Tool > Follow Target.
3. Target = Player, Offset = (0, 4, 8), Smoothing = 6, tick "Look at target".
Press Play: the camera trails the player. Smoothing 0 glues it; higher = snappier, lower = lazier.
# Top-down camera
Offset = (0, 12, 0.1) and Look at target.
# In a script (on the camera)
Scripted version (C++): not written for this case yet. Use the native Tool above, or see the C++ script examples in "Scripts: examples (C++)".
)H",
R"H(# Com Tools
1. De o nome "Player" ao seu objeto jogador.
2. Selecione a Camera (com a tag Principal). Add Tool > Follow Target.
3. Target = Player, Offset = (0, 4, 8), Smoothing = 6, marque "Look at target".
Aperte Play: a camera acompanha o jogador. Smoothing 0 cola; maior = mais rapido, menor = mais preguicoso.
# Camera de cima
Offset = (0, 12, 0,1) e Look at target.
# Em script (na camera)
Versao em C++: ainda nao escrita para este caso. Use o Tool nativo acima, ou veja os exemplos de script em C++ em "Scripts: exemplos (C++)".
)H"},

  {"ex_collision", "Examples", "Example: collisions, pickups and damage zones", "Exemplo: colisoes, coletaveis e areas de dano",
R"H(# Pickup (coin) with Tools
1. Create a Sphere named "Coin", Add Physics: Body = Static, tick Trigger.
2. Give the Player object the tag "player" (or link your tag in Settings > Tags).
3. On the Coin: Add Tool > On Collision. Only tag = player, Action = Destroy this object.
The coin disappears when the player touches it. Pressing Stop brings the scene back.
# Bounce pad
On a Static box: On Collision, Only tag = player, Action = Bounce with speed 12 (it launches the object that has the tool; put the tool on the player to launch it).
# In scripts
Scripted version (C++): not written for this case yet. Use the native Tool above, or see the C++ script examples in "Scripts: examples (C++)".
# Ray cast (is something in front?)
Scripted version (C++): not written for this case yet. Use the native Tool above, or see the C++ script examples in "Scripts: examples (C++)".
)H",
R"H(# Coletavel (moeda) com Tools
1. Crie uma Sphere chamada "Coin", Add Physics: Body = Static, marque Trigger.
2. De ao objeto Player a tag "player" (ou ligue a sua tag em Settings > Tags).
3. Na Coin: Add Tool > On Collision. Only tag = player, Action = Destroy this object.
A moeda some quando o jogador encosta. Ao apertar Stop a cena volta.
# Trampolim
Numa caixa Static: On Collision, Only tag = player, Action = Bounce com velocidade 12 (lanca o objeto que tem o tool; ponha o tool no jogador para lanca-lo).
# Em scripts
Versao em C++: ainda nao escrita para este caso. Use o Tool nativo acima, ou veja os exemplos de script em C++ em "Scripts: exemplos (C++)".
# Raycast (tem algo na frente?)
Versao em C++: ainda nao escrita para este caso. Use o Tool nativo acima, ou veja os exemplos de script em C++ em "Scripts: exemplos (C++)".
)H"},

  {"ex_gravity", "Examples", "Example: wall walking, zero-g and moon gravity", "Exemplo: andar na parede, gravidade zero e gravidade da lua",
R"H(# Moon
Settings > Physics > preset Moon: gravity (0, -1.62, 0). Jumps become much higher with the same Jump tool.
# Zero-g room
Preset Zero-G. Use Add Force in scripts or the Spin tool for floating objects.
# A ball that rolls to the wall
Select the ball > Physics > tick "Vector physics" > press the "Right" button: gravity (9.81, 0, 0). The rest of the world still falls down.
# Gravity switch
Scripted version (C++): not written for this case yet. Use the native Tool above, or see the C++ script examples in "Scripts: examples (C++)".
)H",
R"H(# Lua
Settings > Physics > preset Moon: gravidade (0, -1,62, 0). Os pulos ficam bem mais altos com o mesmo tool Jump.
# Sala de gravidade zero
Preset Zero-G. Use AddForce em scripts ou o tool Spin para objetos flutuando.
# Uma bola que rola para a parede
Selecione a bola > Physics > marque "Vector physics" > aperte "Right": gravidade (9,81, 0, 0). O resto do mundo continua caindo.
# Botao de gravidade
Versao em C++: ainda nao escrita para este caso. Use o Tool nativo acima, ou veja os exemplos de script em C++ em "Scripts: exemplos (C++)".
)H"},

  {"ex_platform", "Examples", "Example: spinning and bouncing platform", "Exemplo: plataforma girando e quicando",
R"H(# Spinning platform
1. Create > Cube, scale it to 6 x 0.5 x 6. In Physics press "Add Physics" and set Body = Static (it does not fall, but it moves when you tell it to).
2. Add Tool > Spin. In "Degrees / second (X Y Z)" set Y = 45.
3. Create a second cube above the platform and give it Physics (Dynamic).
Press Play: the cube lands on the platform while it turns.
# Bouncing pad
On the small cube, Add Tool > On Collision. Action = "Bounce this object", Bounce speed = 12 (m/s). Use "Only objects with tag" to bounce only the objects with a tag (for example "Player").
Note: the On Collision tool needs a Physics component on the same object.
)H",
R"H(# Plataforma girando
1. Create > Cube, escale para 6 x 0,5 x 6. Em Physics aperte "Add Physics" e troque Body = Static (ela nao cai, mas se move quando voce manda).
2. Add Tool > Spin. Em "Degrees / second (X Y Z)" coloque Y = 45.
3. Crie outro cubo acima da plataforma e de a ele Physics (Dynamic).
Aperte Play: o cubo pousa na plataforma enquanto ela gira.
# Trampolim
No cubo pequeno, Add Tool > On Collision. Action = "Bounce this object", Bounce speed = 12 (m/s). Use "Only objects with tag" para quicar so os objetos com uma tag (por exemplo "Player").
Obs.: o tool On Collision precisa de um componente Physics no mesmo objeto.
)H"},

  {"ex_hud", "Examples", "Example: health bar with the Narrative Controller", "Exemplo: barra de vida com o Narrative Controller",
R"H(# Health bar
1. In the Narrative window, create a "start" node and connect a "set" node after it: variable = health, value = 100.
2. Add a UI element of kind Bar: Variable = health, "Full at" = 100. The bar fills with health / Full at.
3. Add a UI element of kind Button with "Event name (on click)" = hurt. Its click emits the event "hurt".
4. Add a "trigger" node with event = hurt, connected to an "add" node: variable = health, value = -25.
Press Play and click the button: the bar drops by a quarter each time.
# Note
Narrative variables are shared by the whole scene, so any node can read or change health. Use the Save/Load example to keep them between sessions.
)H",
R"H(# Barra de vida
1. Na janela Narrative, crie um no "start" e ligue depois dele um no "set": variable = health, value = 100.
2. Adicione um elemento de UI do tipo Bar: Variable = health, "Full at" = 100. A barra enche com health / Full at.
3. Adicione um elemento de UI do tipo Button com "Event name (on click)" = hurt. Ao clicar, ele dispara o evento "hurt".
4. Adicione um no "trigger" com event = hurt, ligado a um no "add": variable = health, value = -25.
Aperte Play e clique no botao: a barra cai um quarto a cada clique.
# Obs.
As variaveis do Narrative sao compartilhadas pela cena inteira, entao qualquer no pode ler ou mudar a vida. Use o exemplo de Salvar/Carregar para guardar entre sessoes.
)H"},

  {"ex_saveload", "Examples", "Example: save and load the game", "Exemplo: salvar e carregar o jogo",
R"H(# Save and load
Narrative window:
1. A "trigger" node with event = save, connected to a "savepoint" node with slot = slot1.
2. A "trigger" node with event = load, connected to a "loadpoint" node with slot = slot1.
3. Two UI buttons: one with "Event name (on click)" = save, another = load.
Press Play, change health, click Save, change it again, then click Load: health goes back to the saved value.
The file is written to Saves/slot1.save.json in the project folder.
# What is saved
Only the Narrative variables and flows. Object positions and physics are not saved by this node.
)H",
R"H(# Salvar e carregar
Janela Narrative:
1. Um no "trigger" com event = save, ligado a um no "savepoint" com slot = slot1.
2. Um no "trigger" com event = load, ligado a um no "loadpoint" com slot = slot1.
3. Dois botoes de UI: um com "Event name (on click)" = save, outro = load.
Aperte Play, mude a vida, clique em Save, mude de novo e clique em Load: a vida volta ao valor salvo.
O arquivo e gravado em Saves/slot1.save.json dentro da pasta do projeto.
# O que e salvo
Somente as variaveis e os fluxos do Narrative. Posicoes de objetos e fisica nao sao salvas por esse no.
)H"},

  {"api", "Examples", "Script API (C++)", "API de script (C++)",
R"H(Scripts are native C++ files (Assets/Scripts/<Name>.tool.cpp). The editor compiles them into a DLL and reloads it when you save (Ctrl+S), so changes apply without restarting the editor.
# Entry points
- ToolScript_Start(ctx): once, when Play starts
- ToolScript_Update(ctx, dt): every frame. dt is in seconds.
- ToolScript_OnEvent(ctx, name): every event sent to the object
Each one is declared as extern "C" TOOL_SCRIPT_EXPORT and receives the context pointer ToolScriptCtx* ctx.
# The object (ctx)
- ctx->name: the object's name
- ctx->pos, ctx->rot, ctx->scale: arrays of 3 floats. Rotation is in DEGREES. Change them in place: ctx->rot[1] += 45.0f * dt; spins 45 degrees per second.
- ctx->timeNow: game seconds. ctx->mouseDx and ctx->mouseDy: mouse movement in this frame.
# Commands (call them as ctx->function(ctx->host, ...))
- logInfo(host, msg), logWarn(host, msg), logError(host, msg): write to the Console
- keyDown(host, key) / keyPressed(host, key): key held now / pressed this frame, for example "W" or "Space"
- sendEvent(host, target, event): target = object name
- setActive(host, target, on)
- destroyObject(host, target, delaySec)
- setPosition(host, target, x, y, z) / setRotation(host, target, x, y, z) / setColor(host, target, r, g, b)
- lookupPos(host, target, outPos): returns true and fills outPos when the object exists
- spawnCopy(host, source, newName, pos3): copy of the object source, named newName, at pos3
- setMaterialValue(host, target, prop, value): prop = roughness, metallic, emissive (intensity) or opacity
# Example
```
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  ctx->rot[1] += 45.0f * dt;
  if (ctx->keyPressed(ctx->host, "Space")) ctx->sendEvent(ctx->host, "Door", "open");
}
```
# Errors
A compile error appears in the editor with its line and column (code TOOL-S001). Other codes: docs/referencia/ERROS_SCRIPT.md.
)H",
R"H(Scripts sao arquivos C++ nativos (Assets/Scripts/<Nome>.tool.cpp). O editor compila cada um numa DLL e recarrega ao salvar (Ctrl+S), entao as mudancas valem sem reiniciar o editor.
# Funcoes de entrada
- ToolScript_Start(ctx): uma vez, quando o Play comeca
- ToolScript_Update(ctx, dt): todo quadro. dt em segundos.
- ToolScript_OnEvent(ctx, nome): cada evento enviado ao objeto
Cada uma e declarada como extern "C" TOOL_SCRIPT_EXPORT e recebe o ponteiro de contexto ToolScriptCtx* ctx.
# O objeto (ctx)
- ctx->name: o nome do objeto
- ctx->pos, ctx->rot, ctx->scale: listas de 3 floats. A rotacao e em GRAUS. Mude no lugar: ctx->rot[1] += 45.0f * dt; gira 45 graus por segundo.
- ctx->timeNow: segundos de jogo. ctx->mouseDx e ctx->mouseDy: movimento do mouse neste quadro.
# Comandos (chame como ctx->funcao(ctx->host, ...))
- logInfo(host, msg), logWarn(host, msg), logError(host, msg): escrevem no Console
- keyDown(host, tecla) / keyPressed(host, tecla): tecla mantida agora / apertada neste quadro, por exemplo "W" ou "Space"
- sendEvent(host, alvo, evento): alvo = nome do objeto
- setActive(host, alvo, ligado)
- destroyObject(host, alvo, segundos)
- setPosition(host, alvo, x, y, z) / setRotation(host, alvo, x, y, z) / setColor(host, alvo, r, g, b)
- lookupPos(host, alvo, outPos): devolve true e preenche outPos quando o objeto existe
- spawnCopy(host, origem, novoNome, pos3): copia do objeto origem, com nome novoNome, na posicao pos3
- setMaterialValue(host, alvo, propriedade, valor): propriedade = roughness, metallic, emissive (intensidade) ou opacity
# Exemplo
```
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  ctx->rot[1] += 45.0f * dt;
  if (ctx->keyPressed(ctx->host, "Space")) ctx->sendEvent(ctx->host, "Door", "open");
}
```
# Erros
Erro de compilacao aparece no editor com linha e coluna (codigo TOOL-S001). Outros codigos: docs/referencia/ERROS_SCRIPT.md.
)H"},
  // ------------------------------------------------------------------------------------------------ RENDER
  {"lighting", "Rendering", "Lighting, shadows and post-processing", "Iluminacao, sombras e pos-processamento",
R"H(# Light Prism in ToolEngine
Light Prism supplies the engine's physically based lighting. The editor uses it from both the CPU renderer and the Diligent GPU renderer.
# Light types
- Global Light is the sun. Its direction and color drive cascaded shadow maps (CSM).
- Point and Spot lights illuminate nearby objects. The editor can render their shadows when the point/spot shadow budget is above zero.
- Lighting is evaluated with clustered light lists on supported GPU paths; the CPU renderer evaluates the same scene lighting on the CPU.
# Ambient occlusion and shadows
SSAO darkens ambient lighting around nearby surfaces; it does not replace direct-light shadows. Objects can independently cast and receive shadows. Point and Spot shadow work is limited by Settings > Lighting > shadow-light budget (0 to 4) and the selected face resolution.
# Settings
Settings > Lighting controls quality presets, light budgets, sun shadow cascades, ambient lighting and point/spot shadow limits. Higher resolutions and more shadowed lights cost more memory and render time.
# Post-processing
Exposure, contrast, saturation, tint, vignette and sharpening are controlled globally or per camera. CPU and GPU implementations exist, but backend support and performance should be checked on the target graphics API.)H",
R"H(# Light Prism na ToolEngine
A Light Prism fornece a iluminacao fisicamente baseada da engine. O editor a usa no renderizador de CPU e no renderizador de GPU Diligent.
# Tipos de luz
- Global Light e o sol. A direcao e a cor dele controlam as cascatas de sombra (CSM).
- Luzes Point e Spot iluminam objetos proximos. O editor pode desenhar as sombras delas quando o orcamento de sombras pontuais/spot e maior que zero.
- Nos caminhos de GPU compatíveis, as luzes sao avaliadas em listas por cluster; o renderizador de CPU avalia a mesma cena na CPU.
# Oclusao ambiente e sombras
SSAO escurece a iluminacao ambiente perto de superficies; nao substitui as sombras da luz direta. Cada objeto pode projetar e receber sombras. O custo das sombras Point e Spot e limitado por Settings > Lighting > shadow-light budget (0 a 4) e pela resolucao de cada face.
# Configuracoes
Settings > Lighting controla presets de qualidade, orcamento de luzes, cascatas de sombra do sol, iluminacao ambiente e limite de sombras Point/Spot. Mais resolucao e mais luzes com sombra aumentam o uso de memoria e o tempo de renderizacao.
# Pos-processamento
Exposicao, contraste, saturacao, tinta, vinheta e nitidez podem ser ajustados globalmente ou por camera. Existem implementacoes de CPU e GPU; confira suporte e desempenho na API grafica de destino.)H",
"Iluminacion, sombras y posprocesado",
R"H(# Light Prism en ToolEngine
Light Prism proporciona la iluminacion basada en fisica de la engine. El editor la usa tanto en el renderizador de CPU como en el renderizador de GPU Diligent.
# Tipos de luz
- Global Light es el sol. Su direccion y color controlan las cascadas de sombras (CSM).
- Las luces Point y Spot iluminan objetos cercanos. El editor puede dibujar sus sombras cuando el presupuesto de sombras Point/Spot es mayor que cero.
- En las rutas de GPU compatibles, las luces se evalúan mediante listas por cluster; el renderizador de CPU evalua la misma escena en la CPU.
# Oclusion ambiental y sombras
SSAO oscurece la iluminacion ambiental cerca de superficies; no sustituye las sombras de la luz directa. Cada objeto puede proyectar y recibir sombras. El coste de las sombras Point y Spot esta limitado por Settings > Lighting > shadow-light budget (0 a 4) y la resolucion de cada cara.
# Configuracion
Settings > Lighting controla los perfiles de calidad, el presupuesto de luces, las cascadas de sombras del sol, la iluminacion ambiental y el limite de sombras Point/Spot. Una mayor resolucion y mas luces con sombras consumen mas memoria y tiempo de renderizado.
# Posprocesado
Exposicion, contraste, saturacion, tinte, viñeta y nitidez se pueden ajustar globalmente o por camara. Hay implementaciones de CPU y GPU; comprueba el soporte y el rendimiento en la API grafica de destino.)H"},

  {"materials", "Rendering", "Materials and shaders", "Materiais e shaders",
R"H(Inspector > Material. A Material file (.tmat) holds color, roughness, metallic, emissive and an optional shader file. Assign it to a Mesh Renderer.
- Create: Assets > right-click > New material (or Inspector > Material > New).
- Shader file: a .hlsl / .glsl pixel shader applied on top of the object's color/texture. It runs on the GPU backends (Vulkan / OpenGL / D3D12); the CPU renderer ignores it and shows the plain color.
- Keep shaders small: they run for every pixel of the object.)H",
R"H(Inspector > Material. Um arquivo de Material (.tmat) guarda cor, rugosidade, metalico, emissivo e um arquivo de shader opcional. Atribua a um Mesh Renderer.
- Criar: Assets > botao direito > New material (ou Inspector > Material > New).
- Arquivo de shader: um pixel shader .hlsl / .glsl aplicado por cima da cor/textura do objeto. Roda nos backends de GPU (Vulkan / OpenGL / D3D12); o renderizador de CPU ignora e mostra a cor simples.
- Mantenha shaders pequenos: rodam para cada pixel do objeto.)H"},

  // ------------------------------------------------------------------------------------------------ WINDOWS
  {"narrative", "Windows", "Narrative Controller", "Narrative Controller",
R"H(A visual script made of nodes: triggers, conditions, variables and actions. Drag from a node's output pin to another node's input pin to connect them. Save writes a .json file; the graph runs on the same events as scripts.)H",
R"H(Um script visual feito de nos: gatilhos, condicoes, variaveis e acoes. Arraste do pino de saida de um no ate o pino de entrada de outro para ligar. Save grava um arquivo .json; o grafo roda nos mesmos eventos dos scripts.)H"},

  {"profiler", "Windows", "Profiler and graphics settings", "Profiler e configuracoes graficas",
R"H(Profiler: FPS, frame time, 1% low, per-zone times (events, update, panels, scene, game, post-fx, UI, present), memory and draw counters, and the physics step (bodies, awake, pairs, contacts).
Settings > Graphics: API (CPU / Vulkan / OpenGL / D3D12), render scale / fixed resolution, FPS limit, GPU info, shadow quality. If a GPU backend reports errors for several frames the editor falls back to CPU by itself.)H",
R"H(Profiler: FPS, tempo de quadro, 1% low, tempos por zona (eventos, update, paineis, cena, jogo, pos-fx, UI, present), memoria e contadores de desenho, e o passo de fisica (corpos, acordados, pares, contatos).
Settings > Graphics: API (CPU / Vulkan / OpenGL / D3D12), escala de render / resolucao fixa, limite de FPS, info da GPU, qualidade de sombras. Se um backend de GPU der erro por varios quadros o editor volta para CPU sozinho.)H"},

  {"console", "Windows", "Console: messages, filter and command line", "Console: mensagens, filtro e linha de comando",
R"H(The Console lists the editor and game messages. Info, Warnings and Errors filter the levels. The filter box finds text in the messages and object names.
Clear empties the list. Copy copies the visible lines. Auto-scroll keeps the last message in view.
Check scripts verifies the scripts of the scene. Click a line with [object name] to select that object.
The command line at the bottom runs editor commands (for example "test ecs: 10000" creates instances that move without physics, and "test ecsf: 10000" creates falling spheres with physics).)H",
R"H(O Console lista as mensagens do editor e do jogo. Info, Warnings e Errors filtram os niveis. A caixa de filtro acha texto nas mensagens e nos nomes dos objetos.
Clear esvazia a lista. Copy copia as linhas visiveis. Auto-scroll mantem a ultima mensagem a vista.
Check scripts verifica os scripts da cena. Clique numa linha com [nome do objeto] para selecionar esse objeto.
A linha de comando embaixo executa comandos do editor (por exemplo "test ecs: 10000" cria instancias que se movem sem fisica, e "test ecsf: 10000" cria esferas com fisica caindo).)H"},

  {"hierarchy", "Windows", "Hierarchy: list of objects", "Hierarchy: lista de objetos",
R"H(The Hierarchy lists every object of the scene. Click to select; the selection is shared with the Inspector and the Scene view.
Double-click an object: the Scene view focuses on it.
+ Create adds an object, Duplicate copies the selected one and Delete removes it.
The eye hides or shows the object in the view. The lock prevents editing it in the Scene view and in the Inspector (scripts still change it).)H",
R"H(A Hierarchy lista todos os objetos da cena. Clique para selecionar; a selecao e compartilhada com o Inspector e com a janela Scene.
Clique duplo num objeto: a janela Scene foca nele.
+ Create cria um objeto, Duplicate copia o selecionado e Delete o apaga.
O olho esconde ou mostra o objeto na tela. O cadeado impede editar o objeto na janela Scene e no Inspector (os scripts continuam podendo mudar).)H"},

  {"game", "Windows", "Game view: what the player sees", "Janela Game: o que o jogador ve",
R"H(The Game view shows the scene as the player sees it, from the Principal camera(s). With more than one Principal camera, the screen is split (set in the Camera section of the Inspector).
Play starts the game in this view. Editor changes made while playing are not saved.
Game UI (the UI of the camera layer) appears over this view.)H",
R"H(A janela Game mostra a cena como o jogador ve, pela(s) camera(s) Principal(is). Com mais de uma camera Principal, a tela e dividida (ajuste na secao Camera do Inspector).
Play inicia o jogo nesta janela. Mudancas feitas no editor durante o Play nao sao salvas.
A Game UI (a UI da camada da camera) aparece sobre esta janela.)H"},

  {"assets", "Windows", "Assets: project files", "Assets: arquivos do projeto",
R"H(Assets is the project folder: models, images, sounds and scripts. Import copies a file into the project.
Select an asset to see it; the Inspector uses assets through the lists (Model file, Texture, Sound file).
Scripts go in Assets/Scripts. Edit external opens a file in your code editor (Settings > Project).)H",
R"H(Assets e a pasta do projeto: modelos, imagens, sons e scripts. Importar copia um arquivo para o projeto.
Selecione um asset para ve-lo; o Inspector usa os assets pelas listas (Model file, Texture, Sound file).
Os scripts ficam em Assets/Scripts. Edit external abre o arquivo no seu editor de codigo (Settings > Project).)H"},

  {"scenes", "Windows", "Scenes: list and switching", "Cenas: lista e troca",
R"H(Scenes lists the scenes of the project. The current one is marked with *, which means it has changes not saved yet.
Save scene writes the current scene. New scene creates an empty one. Switching scenes saves the current one first.)H",
R"H(Cenas lista as cenas do projeto. A atual e marcada com *, que indica mudancas ainda nao salvas.
Save scene grava a cena atual. New scene cria uma vazia. Trocar de cena salva a atual antes.)H"},

  {"export", "Windows", "Export game: build for players", "Exportar jogo: gerar para o jogador",
R"H(Export game packs the project into a build that runs without the editor. Choose the scene to start from and the output folder, then Export.
The export shows its progress in this window. Errors are listed in the Console.)H",
R"H(Exportar jogo empacota o projeto numa versao que roda sem o editor. Escolha a cena inicial e a pasta de saida e clique em Exportar.
O progresso aparece nesta janela. Os erros aparecem no Console.)H"},

  {"script", "Windows", "Script editor: write the code of an object", "Editor de script: escrever o codigo de um objeto",
R"H(The Script window edits the native C++ script (.tool.cpp) of the selected object.
Autocomplete and snippets help while typing. The checks report errors before you Play.
Scripts run while the game is playing; Reload scripts restarts them.)H",
R"H(A janela Script edita o script C++ nativo (.tool.cpp) do objeto selecionado.
Autocompletar e snippets ajudam ao digitar. As verificacoes mostram erros antes do Play.
Os scripts rodam durante o Play; Reload scripts os reinicia.)H"},

  {"settings", "Windows", "Settings: appearance, graphics, physics and more", "Settings: aparencia, graficos, fisica e mais",
R"H(Settings has the editor options. Appearance: the palette of the windows (Dark blue, Graphite, Light, Night), chosen here and saved with the editor.
Settings > Graphics: API (CPU / Vulkan / OpenGL / D3D12) and quality. Settings > Physics: world gravity and the simulation of the scene.
Sections fold: click a section title to open or close it.)H",
R"H(Settings tem as opcoes do editor. Appearance: a paleta das janelas (Dark blue, Graphite, Light, Night), escolhida aqui e salva com o editor.
Settings > Graphics: API (CPU / Vulkan / OpenGL / D3D12) e qualidade. Settings > Physics: gravidade do mundo e a simulacao da cena.
As secoes recolhem: clique no titulo de uma secao para abrir ou fechar.)H"},

  {"shortcuts", "Windows", "Keyboard shortcuts", "Atalhos de teclado",
R"H(- Ctrl+S save scene   - Ctrl+Z undo   - Ctrl+Y / Ctrl+Shift+Z redo   - Delete remove selected (Hierarchy)
- W / E / R move / rotate / scale gizmo   - Alt free navigation (Esc leaves)   - Ctrl while dragging = snap
- Double-click in Hierarchy = focus   - F1 = this Help window)H",
R"H(- Ctrl+S salvar cena   - Ctrl+Z desfazer   - Ctrl+Y / Ctrl+Shift+Z refazer   - Delete remove o selecionado (Hierarchy)
- W / E / R gizmo mover / girar / escalar   - Alt navegacao livre (Esc sai)   - Ctrl ao arrastar = encaixe
- Clique duplo na Hierarchy = focar   - F1 = esta janela de Help)H"},
  // ------------------------------------------------------------------------------------------------ SCRIPTS (novo)
  {"script_examples", "Scripts", "Scripts: examples (C++)", "Scripts: exemplos (C++)",
R"H(# Status
Scripts are OPTIONAL: an object has no script until you press "Add Script" in the Inspector. Each script is a native C++ file (Assets/Scripts/<Name>.tool.cpp), compiled into a DLL when you save (Ctrl+S) and when you press Play.
Every example below is compiled by the editor's selftest, so the code is valid. Copy an example into the script of an object (Inspector > Script > Edit) and press Play. Objects named in the examples must exist in the scene with exactly those names.
Each file is compiled once and shared by every object that uses it. Keep state that belongs to one object in an array indexed by ctx->entityIndex, as the examples do.
# 1. Move and spin
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  ctx->pos[1] = 1.0f + std::sin(static_cast<float>(ctx->timeNow)) * 0.5f;  // go up and down
  ctx->rot[1] += 45.0f * dt;                                              // spin 45 degrees per second (Y axis)
}
```

# 2. Walk with WASD (no physics)
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  const float r = ctx->rot[1] * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r);   // object's forward
  const float rx = std::cos(r),  rz = -std::sin(r);   // object's right
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(ctx->host, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(ctx->host, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(ctx->host, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(ctx->host, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
}
```

# 3. First person
Put this on the player. The camera must be a separate object named "Camera" (not a child of the player) with the Principal tag.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

// Yaw and pitch are kept per object (see the note about entityIndex below).
struct Look { float yaw = 0.0f, pitch = 0.0f; };
static Look look[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Look& L = look[ctx->entityIndex & 255];
  L.yaw -= ctx->mouseDx * 0.2f;                                         // moving the mouse sideways turns
  L.pitch -= ctx->mouseDy * 0.2f;                                       // moving the mouse up looks up
  if (L.pitch > 80.0f) L.pitch = 80.0f;
  if (L.pitch < -80.0f) L.pitch = -80.0f;
  ctx->rot[1] = L.yaw;
  const float r = L.yaw * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r), rx = std::cos(r), rz = -std::sin(r);
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(ctx->host, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(ctx->host, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(ctx->host, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(ctx->host, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
  ctx->setPosition(ctx->host, "Camera", ctx->pos[0], ctx->pos[1] + 1.6f, ctx->pos[2]);  // eyes 1.6 m above the ground
  ctx->setRotation(ctx->host, "Camera", L.pitch, L.yaw, 0.0f);
}
```

# 4. Third person
Put this on the player. The camera "Camera" is a separate object and follows behind.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

struct Orbit { float yaw = 0.0f; };
static Orbit orbit[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Orbit& O = orbit[ctx->entityIndex & 255];
  O.yaw -= ctx->mouseDx * 0.3f;                          // dragging the mouse orbits the camera
  ctx->rot[1] = O.yaw;
  const float r = O.yaw * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r), rx = std::cos(r), rz = -std::sin(r);
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(ctx->host, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(ctx->host, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(ctx->host, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(ctx->host, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
  const float d = 4.0f, alt = 1.8f;                      // camera distance and height
  ctx->setPosition(ctx->host, "Camera", ctx->pos[0] - fx * d, ctx->pos[1] + alt, ctx->pos[2] - fz * d);
  ctx->setRotation(ctx->host, "Camera", -15.0f, O.yaw, 0.0f);  // looks slightly down at the player
}
```

# 5. Projectile and shoot (player)
Put this on the player. Create a cube named "Bala" in the scene (it stays still; only the copies fly). Press F to shoot.
```
#include "tool/core/native_script_api.hpp"
#include <cstdio>

static int shots = 0;

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (!ctx->keyPressed(ctx->host, "F")) return;
  char name[64];
  std::snprintf(name, sizeof name, "Bala_%d", ++shots);       // unique name for each copy
  const float p[3] = {ctx->pos[0], ctx->pos[1] + 1.0f, ctx->pos[2]};
  ctx->spawnCopy(ctx->host, "Bala", name, p);                 // copy of the object "Bala"
  ctx->setRotation(ctx->host, name, 0.0f, ctx->rot[1], 0.0f); // same direction as the player
  ctx->destroyObject(ctx->host, name, 3.0f);                  // the copy is removed after 3 s
}
```

# 6. Projectile and shoot (bullet)
Put this on the object "Bala" too. It makes each copy fly, hit the object "Alvo" and disappear.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (std::strncmp(ctx->name, "Bala_", 5) != 0) return;      // the model "Bala" stays still
  const float r = ctx->rot[1] * 3.14159265f / 180.0f, v = 25.0f * dt;
  ctx->pos[0] -= std::sin(r) * v;
  ctx->pos[2] -= std::cos(r) * v;
  float a[3];
  if (ctx->lookupPos(ctx->host, "Alvo", a)) {
    const float dx = a[0] - ctx->pos[0], dy = a[1] - ctx->pos[1], dz = a[2] - ctx->pos[2];
    if (dx * dx + dy * dy + dz * dz < 0.25f) {
      ctx->sendEvent(ctx->host, "Alvo", "acertado");          // tell the target
      ctx->destroyObject(ctx->host, ctx->name, 0.0f);         // the bullet disappears
    }
  }
}
```

# 7. Projectile and shoot (target)
On the object "Alvo", react to the hit:
```
#include "tool/core/native_script_api.hpp"
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "acertado") == 0) {
    ctx->setColor(ctx->host, ctx->name, 1.0f, 0.0f, 0.0f);
    ctx->logInfo(ctx->host, "hit the target!");
  }
}
```

# 8. Change the mesh color
Cycles the object's color every half second (values from 0 to 1).
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const int i = static_cast<int>(ctx->timeNow * 2.0) % 3;
  if (i == 0) ctx->setColor(ctx->host, ctx->name, 1.0f, 0.2f, 0.2f);
  else if (i == 1) ctx->setColor(ctx->host, ctx->name, 0.2f, 1.0f, 0.2f);
  else ctx->setColor(ctx->host, ctx->name, 0.2f, 0.4f, 1.0f);
}
```

# 9. Send an event
Needs objects named "Porta" and "Guarda" in the scene. Events go to one object by name: there are no tags or broadcast yet.
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (ctx->keyPressed(ctx->host, "E")) {
    ctx->sendEvent(ctx->host, "Porta", "abrir");
    ctx->sendEvent(ctx->host, "Guarda", "alerta");
  }
}
```

# 10. Receive an event
```
#include "tool/core/native_script_api.hpp"
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "abrir") == 0) {
    ctx->setColor(ctx->host, ctx->name, 0.2f, 1.0f, 0.2f);
    ctx->logInfo(ctx->host, "open event received");
  }
}
```

# 11. Move toward another object
Needs an object named "Alvo" in the scene.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  float a[3];
  if (!ctx->lookupPos(ctx->host, "Alvo", a)) return;      // false if the object does not exist
  const float dx = a[0] - ctx->pos[0], dz = a[2] - ctx->pos[2];
  const float d = std::sqrt(dx * dx + dz * dz);
  if (d > 0.1f) { ctx->pos[0] += dx / d * 2.0f * dt; ctx->pos[2] += dz / d * 2.0f * dt; }
}
```

# 12. Start, spawn and destroy
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  const float p[3] = {0.0f, 2.0f, 0.0f};
  ctx->spawnCopy(ctx->host, "Bala", "Bala_teste", p);      // copy of "Bala", named Bala_teste
  ctx->destroyObject(ctx->host, "Bala_teste", 2.0f);       // removes the copy after 2 s
}
```

# 13. Turn objects on and off
Needs an object named "Inimigo 3" in the scene.
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (ctx->keyPressed(ctx->host, "1")) ctx->setActive(ctx->host, "Inimigo 3", false);
  if (ctx->keyPressed(ctx->host, "2")) ctx->setActive(ctx->host, "Inimigo 3", true);
}
```

# 14. Bounce with |sin|
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float height = std::fabs(std::sin(static_cast<float>(ctx->timeNow) * 3.0f)) * 2.0f;  // never negative
  ctx->pos[1] = 0.5f + height;                             // 0.5 m base + bounce height
}
```

# 15. Orbit around a point (facing the center)
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float a = static_cast<float>(ctx->timeNow) * 0.8f, radius = 3.0f;   // center is (0, 0, 0)
  ctx->pos[0] = std::cos(a) * radius;
  ctx->pos[2] = std::sin(a) * radius;
  ctx->rot[1] = (1.5707963f - a) * 180.0f / 3.14159265f;  // always turns toward the center
}
```

# 16. Follow a target with lerp
Needs an object named "Jogador" in the scene.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  float t[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", t)) return;   // no target: do nothing
  const float k = std::fmin(1.0f, 3.0f * dt);             // fraction of the gap closed this frame
  for (int i = 0; i < 3; i++) ctx->pos[i] += (t[i] - ctx->pos[i]) * k;
}
```

# 17. Color pulse
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float f = (static_cast<float>(std::sin(ctx->timeNow * 4.0)) + 1.0f) * 0.5f;  // 0 to 1 and back
  ctx->setColor(ctx->host, ctx->name, f, 0.2f, 1.0f - f);
}
```

# 18. Blink by squashing the scale
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const bool on = (static_cast<int>(ctx->timeNow * 2.0) % 2) == 0;   // switches every 0.5 s
  ctx->scale[1] = on ? 1.0f : 0.05f;                                 // 5% of the height is almost invisible
}
```

# 19. Toggle on a key press
```
#include "tool/core/native_script_api.hpp"
struct Toggle { bool on = true; };
static Toggle toggle[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Toggle& T = toggle[ctx->entityIndex & 255];
  if (ctx->keyPressed(ctx->host, "Space")) {               // only on the frame the key goes down
    T.on = !T.on;
    const float v = T.on ? 1.0f : 0.1f;                    // white when on, dark gray when off
    ctx->setColor(ctx->host, ctx->name, v, v, v);
  }
}
```

# 20. Drag to rotate (hold Shift and move the mouse)
The native API gives the mouse movement; the Shift key is the button.
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (!ctx->keyDown(ctx->host, "Shift")) return;          // only while Shift is held
  ctx->rot[1] += ctx->mouseDx * 0.5f;                     // horizontal drag spins on Y
  ctx->rot[0] += ctx->mouseDy * 0.5f;                     // vertical drag tilts on X
}
```

# 21. Countdown with dt
Sends the event "tempo" to the object "Jogador" when the time is up.
```
#include "tool/core/native_script_api.hpp"
struct Countdown { float left = 10.0f; };
static Countdown countdown[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  countdown[ctx->entityIndex & 255].left = 10.0f;          // restart on every Play
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Countdown& C = countdown[ctx->entityIndex & 255];
  if (C.left <= 0.0f) return;                              // already finished
  C.left -= dt;                                            // subtract the frame time
  if (C.left <= 0.0f) {
    ctx->logInfo(ctx->host, "Time is up!");
    ctx->sendEvent(ctx->host, "Jogador", "tempo");
  }
}
```

# 22. Spawn a copy every 2 seconds
The copy is removed after 3 seconds. The template "Moeda" must exist in the scene.
```
#include "tool/core/native_script_api.hpp"
#include <cstdio>

struct Spawner { double next = 0.0; int count = 0; };
static Spawner spawner[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  spawner[ctx->entityIndex & 255] = Spawner{};
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Spawner& S = spawner[ctx->entityIndex & 255];
  if (ctx->timeNow < S.next) return;                       // not time yet
  S.next = ctx->timeNow + 2.0;                             // next copy in 2 seconds
  char name[64];
  std::snprintf(name, sizeof name, "Coin_%u_%d", ctx->entityIndex, ++S.count);
  const float p[3] = {ctx->pos[0], 1.0f, ctx->pos[2]};
  ctx->spawnCopy(ctx->host, "Moeda", name, p);
  ctx->destroyObject(ctx->host, name, 3.0f);               // the copy is removed after 3 s
}
```

# 23. Count events
Put this on the object that counts. The coin in the next example sends the "moeda" event to "Jogador".
```
#include "tool/core/native_script_api.hpp"
#include <cstring>

struct Points { int value = 0; };
static Points points[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  Points& P = points[ctx->entityIndex & 255];
  if (std::strcmp(name, "moeda") == 0) {                   // sent by a coin
    P.value += 1;
    ctx->logInfo(ctx->host, "coin collected");
  }
  if (std::strcmp(name, "reset") == 0) P.value = 0;        // another event resets the count
}
```

# 24. Pick up by proximity
Put this on the coin. The player must be named "Jogador".
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const float dx = p[0] - ctx->pos[0], dy = p[1] - ctx->pos[1], dz = p[2] - ctx->pos[2];
  if (std::sqrt(dx * dx + dy * dy + dz * dz) < 1.5f) {     // close enough to pick it up
    ctx->sendEvent(ctx->host, "Jogador", "moeda");         // the player's script gets the event
    ctx->destroyObject(ctx->host, ctx->name, 0.0f);        // the coin disappears
  }
}
```

# 25. Patrol between waypoints
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

static const float waypoints[4][3] = {{-3, 0, 0}, {3, 0, 0}, {3, 0, 3}, {-3, 0, 3}};
struct Patrol { int target = 0; };
static Patrol patrol[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Patrol& P = patrol[ctx->entityIndex & 255];
  const float* w = waypoints[P.target];
  const float dx = w[0] - ctx->pos[0], dy = w[1] - ctx->pos[1], dz = w[2] - ctx->pos[2];
  const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
  if (d < 0.1f) { P.target = (P.target + 1) % 4; return; }  // arrived: next waypoint
  const float step = std::fmin(d, 2.0f * dt);               // do not overshoot
  ctx->pos[0] += dx / d * step;
  ctx->pos[1] += dy / d * step;
  ctx->pos[2] += dz / d * step;
}
```

# 26. Scale pulse
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float s = 1.0f + static_cast<float>(std::sin(ctx->timeNow * 6.0)) * 0.15f;  // grows and shrinks by 15%
  ctx->scale[0] = ctx->scale[1] = ctx->scale[2] = s;
}
```

# 27. Clamp and wrap helpers
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static float wrapf(float v, float lo, float hi) {
  const float t = hi - lo;
  float m = std::fmod(v - lo, t);
  if (m < 0.0f) m += t;
  return m + lo;
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  ctx->pos[0] = clampf(ctx->pos[0], -5.0f, 5.0f);          // stays inside -5 .. 5 on X
  ctx->pos[2] = wrapf(ctx->pos[2] + 2.0f * dt, -5.0f, 5.0f);  // walks forever on Z, back on the other side
}
```

# 28. Deterministic zigzag
Same path every time: no random numbers.
```
#include "tool/core/native_script_api.hpp"
struct Zig { float dir = 1.0f, x = 0.0f, z = 0.0f; };
static Zig zig[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Zig& Z = zig[ctx->entityIndex & 255];
  Z.x += Z.dir * 3.0f * dt;
  if (Z.x > 3.0f) { Z.x = 3.0f; Z.dir = -1.0f; Z.z += 1.0f; }   // right side: turn back, step forward on Z
  if (Z.x < -3.0f) { Z.x = -3.0f; Z.dir = 1.0f; Z.z += 1.0f; }  // left side: turn back, step forward on Z
  ctx->pos[0] = Z.x;
  ctx->pos[2] = Z.z;
}
```

# 29. State machine (idle, move, return)
```
#include "tool/core/native_script_api.hpp"
enum class Phase { Idle, Move, Return };
struct Machine { Phase phase = Phase::Idle; float timer = 0.0f; };
static Machine machine[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  machine[ctx->entityIndex & 255] = Machine{};
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Machine& M = machine[ctx->entityIndex & 255];
  M.timer += dt;
  if (M.phase == Phase::Idle && M.timer > 1.0f) { M.phase = Phase::Move; M.timer = 0.0f; }   // wait 1 s, then go
  else if (M.phase == Phase::Move) {
    ctx->pos[0] += 2.0f * dt;
    if (ctx->pos[0] > 3.0f) { M.phase = Phase::Return; M.timer = 0.0f; }                     // far enough: come back
  } else if (M.phase == Phase::Return) {
    ctx->pos[0] -= 2.0f * dt;
    if (ctx->pos[0] <= 0.0f) { ctx->pos[0] = 0.0f; M.phase = Phase::Idle; M.timer = 0.0f; }  // home: rest again
  }
}
```

# 30. Log once per second
```
#include "tool/core/native_script_api.hpp"
#include <cstdio>

struct Logger { int last = -1; };
static Logger logger[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Logger& L = logger[ctx->entityIndex & 255];
  const int sec = static_cast<int>(ctx->timeNow);          // whole seconds since Play
  if (sec == L.last) return;                               // same second as before: stay quiet
  L.last = sec;
  char msg[128];
  std::snprintf(msg, sizeof msg, "%s has been running for %d s", ctx->name, sec);
  ctx->logInfo(ctx->host, msg);
}
```

# 31. Show a hint when the player is near
Put this on an invisible trigger object. The object "Dica" (the hint) starts inactive in the scene.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const float dx = p[0] - ctx->pos[0], dz = p[2] - ctx->pos[2];
  const bool near = std::sqrt(dx * dx + dz * dz) < 2.0f;   // horizontal distance under 2 m
  ctx->setActive(ctx->host, "Dica", near);                 // show the hint only when near
}
```

# 32. Face a point with atan2
Needs an object named "Alvo" in the scene.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float t[3];
  if (!ctx->lookupPos(ctx->host, "Alvo", t)) return;
  const float dx = t[0] - ctx->pos[0], dz = t[2] - ctx->pos[2];
  ctx->rot[1] = std::atan2(-dx, -dz) * 180.0f / 3.14159265f;  // the front is (-sin, -cos) of the yaw
}
```

# 33. Warn when too far (only once)
Needs an object named "Alvo" in the scene.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstdio>

struct Warn { bool warned = false; };
static Warn warn[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Warn& W = warn[ctx->entityIndex & 255];
  float t[3];
  if (!ctx->lookupPos(ctx->host, "Alvo", t)) return;
  const float dx = t[0] - ctx->pos[0], dy = t[1] - ctx->pos[1], dz = t[2] - ctx->pos[2];
  const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
  if (d > 10.0f && !W.warned) {
    W.warned = true;                                       // warn once, not on every frame
    char msg[128];
    std::snprintf(msg, sizeof msg, "%s is more than 10 m from Alvo", ctx->name);
    ctx->logWarn(ctx->host, msg);
  }
  if (d <= 10.0f) W.warned = false;                        // back in range: warn again next time
}
```

# 34. Ease-out animation
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

struct Ease { float t = 0.0f; };
static Ease ease[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  ease[ctx->entityIndex & 255] = Ease{};
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Ease& E = ease[ctx->entityIndex & 255];
  if (E.t >= 1.0f) return;                                 // animation finished
  E.t = std::fmin(1.0f, E.t + dt * 0.5f);                  // takes 2 seconds
  const float e = 1.0f - std::pow(1.0f - E.t, 3.0f);       // fast at the start, slow at the end
  ctx->pos[0] = e * 4.0f;                                  // moves from 0 to 4 on X
}
```

# 35. Sine on three axes (Lissajous)
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const double t = ctx->timeNow;
  ctx->pos[0] = static_cast<float>(std::sin(t)) * 2.0f;          // X: back and forth
  ctx->pos[1] = 1.0f + static_cast<float>(std::sin(t * 2.0)) * 0.5f;  // Y: faster up and down
  ctx->pos[2] = static_cast<float>(std::sin(t * 0.5)) * 3.0f;   // Z: slow drift
}
```

# 36. Jump with gravity (no physics engine)
Press Space to jump.
```
#include "tool/core/native_script_api.hpp"
struct Jump { float vy = 0.0f; };
static Jump jump[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Jump& J = jump[ctx->entityIndex & 255];
  const float floorY = 0.5f;                               // height of the ground
  if (ctx->keyPressed(ctx->host, "Space") && ctx->pos[1] <= floorY + 0.01f) J.vy = 6.0f;  // jump speed
  J.vy -= 15.0f * dt;                                      // gravity pulls down
  ctx->pos[1] += J.vy * dt;
  if (ctx->pos[1] < floorY) { ctx->pos[1] = floorY; J.vy = 0.0f; }   // landed
}
```

# 37. Reset to the start with R
```
#include "tool/core/native_script_api.hpp"
struct Start0 { float pos[3] = {0, 0, 0}; };
static Start0 start0[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  Start0& S = start0[ctx->entityIndex & 255];              // remember where it started
  for (int i = 0; i < 3; i++) S.pos[i] = ctx->pos[i];
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (!ctx->keyPressed(ctx->host, "R")) return;
  const Start0& S = start0[ctx->entityIndex & 255];
  for (int i = 0; i < 3; i++) { ctx->pos[i] = S.pos[i]; ctx->rot[i] = 0.0f; }   // back to the start
}
```

# 38. Color lerp
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float a[3] = {1.0f, 0.2f, 0.2f}, b[3] = {0.2f, 0.4f, 1.0f};   // two colors
  const float t = (static_cast<float>(std::sin(ctx->timeNow)) + 1.0f) * 0.5f;   // 0 to 1 and back
  ctx->setColor(ctx->host, ctx->name,
                a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t);
}
```

# 39. Enter and exit a zone
Put this on an invisible object. Each change sends one event, not one per frame.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

struct Zone { bool inside = false; };
static Zone zone[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Zone& Z = zone[ctx->entityIndex & 255];
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const bool now = std::fabs(p[0] - ctx->pos[0]) < 1.0f && std::fabs(p[2] - ctx->pos[2]) < 1.0f;  // 2 x 2 m box
  if (now && !Z.inside) { Z.inside = true; ctx->sendEvent(ctx->host, "Porta", "enter_zone"); }   // just entered
  if (!now && Z.inside) { Z.inside = false; ctx->sendEvent(ctx->host, "Porta", "exit_zone"); }   // just left
}
```

# 40. Helper functions at the top
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

static float distance3(const float* a, const float* b) {
  const float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  float t[3];
  if (!ctx->lookupPos(ctx->host, "Alvo", t)) return;
  const float step = 2.0f * dt;                            // at most 2 m/s
  const float d = distance3(ctx->pos, t);
  if (d <= step) { for (int i = 0; i < 3; i++) ctx->pos[i] = t[i]; return; }
  for (int i = 0; i < 3; i++) ctx->pos[i] += (t[i] - ctx->pos[i]) / d * step;
}
```

# 41. Orbiting shield around the player
Put this on "Jogador". The object "Escudo" is moved by the script (it does not need a script).
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const float a = static_cast<float>(ctx->timeNow) * 2.0f; // angle grows with time
  ctx->setPosition(ctx->host, "Escudo", p[0] + std::cos(a) * 1.2f, p[1] + 1.0f, p[2] + std::sin(a) * 1.2f);
}
```

# 42. Clock hand with setRotation
Put this on the object "Relogio". The object "Ponteiro" is the second hand.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const double sec = std::fmod(ctx->timeNow, 60.0);        // seconds inside the current minute
  ctx->setRotation(ctx->host, "Ponteiro", 0.0f, 0.0f, static_cast<float>(-sec * 6.0));  // 6 degrees per second
}
```

# 43. Pause with Escape
```
#include "tool/core/native_script_api.hpp"
struct Pause { bool paused = false; };
static Pause pause[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Pause& P = pause[ctx->entityIndex & 255];
  if (ctx->keyPressed(ctx->host, "Escape")) P.paused = !P.paused;   // Escape toggles the pause
  if (P.paused) return;                                    // paused: skip the rotation below
  ctx->rot[1] += 90.0f * dt;
}
```

# 44. Hold Shift to grow
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (!ctx->keyDown(ctx->host, "Shift")) return;           // only while Shift is held
  const float s = std::fmin(3.0f, ctx->scale[0] + dt);     // grows 1 unit per second, up to 3
  ctx->scale[0] = ctx->scale[1] = ctx->scale[2] = s;
}
```

# 45. E and Q raise and lower
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (ctx->keyDown(ctx->host, "E")) ctx->pos[1] += 2.0f * dt;   // E raises
  if (ctx->keyDown(ctx->host, "Q")) ctx->pos[1] -= 2.0f * dt;   // Q lowers
  if (ctx->pos[1] < 0.0f) ctx->pos[1] = 0.0f;                   // never below the floor
}
```

# 46. Bobbing out of sync
The phase comes from the name, so each object with this script bobs at its own moment.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float phase = static_cast<float>(std::strlen(ctx->name)) * 0.7f;   // each name gives a different phase
  ctx->pos[1] = 1.0f + static_cast<float>(std::sin(ctx->timeNow * 2.0 + phase)) * 0.3f;
}
```

# 47. Remove itself after an event
```
#include "tool/core/native_script_api.hpp"
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "fim") == 0) {                     // another object sent "fim"
    ctx->setColor(ctx->host, ctx->name, 1.0f, 1.0f, 1.0f);
    ctx->destroyObject(ctx->host, ctx->name, 1.0f);        // removes itself 1 s later
  }
}
```

# 48. Relay an event to another object
Native events go to one object by name (no tags yet). Here the alarm is passed to "Guarda".
```
#include "tool/core/native_script_api.hpp"
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "alarme") == 0) {                  // heard the alarm
    ctx->sendEvent(ctx->host, "Guarda", "alerta");         // pass it on
    ctx->logInfo(ctx->host, "relayed the alarm");
  }
}
```

# 49. Press C to cycle colors
The native API has no mouse button yet, so this uses the C key.
```
#include "tool/core/native_script_api.hpp"
struct Cycle { int index = 0; };
static Cycle cycle[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Cycle& C = cycle[ctx->entityIndex & 255];
  if (!ctx->keyPressed(ctx->host, "C")) return;           // one press
  static const float colors[3][3] = {{1.0f, 0.2f, 0.2f}, {0.2f, 1.0f, 0.2f}, {0.2f, 0.4f, 1.0f}};
  C.index = (C.index + 1) % 3;                             // next color in the list
  ctx->setColor(ctx->host, ctx->name, colors[C.index][0], colors[C.index][1], colors[C.index][2]);
}
```

# 50. Hold Space to spin faster
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

struct Spin { float speed = 30.0f; };
static Spin spin[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Spin& S = spin[ctx->entityIndex & 255];
  const float target = ctx->keyDown(ctx->host, "Space") ? 360.0f : 30.0f;   // fast while Space is held
  S.speed += (target - S.speed) * std::fmin(1.0f, 4.0f * dt);               // eases toward the target
  ctx->rot[1] += S.speed * dt;
}
```

# 51. Grow when the player is near
Needs an object named "Jogador" in the scene.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const float dx = p[0] - ctx->pos[0], dz = p[2] - ctx->pos[2];
  const float d = std::sqrt(dx * dx + dz * dz);
  const float s = std::fmax(0.5f, std::fmin(2.0f, 4.0f - d));   // 2 when close, 0.5 when far
  ctx->scale[0] = ctx->scale[1] = ctx->scale[2] = s;
}
```

# 52. Periodic event with a timer
Sends the event "blink" to the object "Luz" every 3 seconds.
```
#include "tool/core/native_script_api.hpp"
struct Timer { double next = 3.0; };
static Timer timer[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  timer[ctx->entityIndex & 255] = Timer{};
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Timer& T = timer[ctx->entityIndex & 255];
  if (ctx->timeNow < T.next) return;
  T.next = ctx->timeNow + 3.0;                             // every 3 seconds
  ctx->sendEvent(ctx->host, "Luz", "blink");
}
```

# 53. Snap to a grid on Enter
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (!ctx->keyPressed(ctx->host, "Enter")) return;        // snap only when Enter is pressed
  const float grid = 0.5f;                                 // grid size: 0.5 m
  ctx->pos[0] = std::round(ctx->pos[0] / grid) * grid;     // snaps X to the grid
  ctx->pos[2] = std::round(ctx->pos[2] / grid) * grid;     // snaps Z to the grid
}
```

# Not in C++ yet
Shader parameters and material properties (only the base color, with setColor), adding or removing components from code, events to tags or to the Narrative graph, and mouse buttons. The commands available are listed in "Script API (C++)".
# Common mistakes
- ctx->pos, ctx->rot and ctx->scale are the object's transform: change them directly. Rotation is in degrees.
- Names are exact: "Alvo" is not "alvo".
- lookupPos returns false when the object does not exist: check it before using the position.
- Functions from other languages do not exist here: use ToolScript_Start, ToolScript_Update and ToolScript_OnEvent.)H",
R"H(# Status
Scripts sao OPCIONAIS: um objeto so tem script depois que voce aperta "Add Script" no Inspector. Cada script e um arquivo C++ nativo (Assets/Scripts/<Nome>.tool.cpp), compilado numa DLL ao salvar (Ctrl+S) e ao apertar Play.
Cada exemplo abaixo e compilado pelo selftest do editor, entao o codigo e valido. Copie um exemplo para o script de um objeto (Inspector > Script > Edit) e aperte Play. Os objetos citados nos exemplos devem existir na cena com exatamente esses nomes.
Cada arquivo e compilado uma vez e compartilhado por todos os objetos que o usam. Guarde o estado de um objeto num array indexado por ctx->entityIndex, como nos exemplos.
# 1. Mover e girar
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  ctx->pos[1] = 1.0f + std::sin(static_cast<float>(ctx->timeNow)) * 0.5f;  // go up and down
  ctx->rot[1] += 45.0f * dt;                                              // spin 45 degrees per second (Y axis)
}
```

# 2. Andar com WASD (sem fisica)
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  const float r = ctx->rot[1] * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r);   // object's forward
  const float rx = std::cos(r),  rz = -std::sin(r);   // object's right
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(ctx->host, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(ctx->host, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(ctx->host, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(ctx->host, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
}
```

# 3. Primeira pessoa
Coloque no jogador. A camera deve ser um objeto separado chamado "Camera" (nao filho do jogador) com a tag Principal.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

// Yaw and pitch are kept per object (see the note about entityIndex below).
struct Look { float yaw = 0.0f, pitch = 0.0f; };
static Look look[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Look& L = look[ctx->entityIndex & 255];
  L.yaw -= ctx->mouseDx * 0.2f;                                         // moving the mouse sideways turns
  L.pitch -= ctx->mouseDy * 0.2f;                                       // moving the mouse up looks up
  if (L.pitch > 80.0f) L.pitch = 80.0f;
  if (L.pitch < -80.0f) L.pitch = -80.0f;
  ctx->rot[1] = L.yaw;
  const float r = L.yaw * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r), rx = std::cos(r), rz = -std::sin(r);
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(ctx->host, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(ctx->host, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(ctx->host, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(ctx->host, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
  ctx->setPosition(ctx->host, "Camera", ctx->pos[0], ctx->pos[1] + 1.6f, ctx->pos[2]);  // eyes 1.6 m above the ground
  ctx->setRotation(ctx->host, "Camera", L.pitch, L.yaw, 0.0f);
}
```

# 4. Terceira pessoa
Coloque no jogador. A camera "Camera" e um objeto separado e segue por tras.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

struct Orbit { float yaw = 0.0f; };
static Orbit orbit[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Orbit& O = orbit[ctx->entityIndex & 255];
  O.yaw -= ctx->mouseDx * 0.3f;                          // dragging the mouse orbits the camera
  ctx->rot[1] = O.yaw;
  const float r = O.yaw * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r), rx = std::cos(r), rz = -std::sin(r);
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(ctx->host, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(ctx->host, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(ctx->host, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(ctx->host, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
  const float d = 4.0f, alt = 1.8f;                      // camera distance and height
  ctx->setPosition(ctx->host, "Camera", ctx->pos[0] - fx * d, ctx->pos[1] + alt, ctx->pos[2] - fz * d);
  ctx->setRotation(ctx->host, "Camera", -15.0f, O.yaw, 0.0f);  // looks slightly down at the player
}
```

# 5. Projetil e tiro (jogador)
Coloque no jogador. Crie um cubo chamado "Bala" na cena (ele fica parado; so as copias voam). Aperte F para atirar.
```
#include "tool/core/native_script_api.hpp"
#include <cstdio>

static int shots = 0;

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (!ctx->keyPressed(ctx->host, "F")) return;
  char name[64];
  std::snprintf(name, sizeof name, "Bala_%d", ++shots);       // unique name for each copy
  const float p[3] = {ctx->pos[0], ctx->pos[1] + 1.0f, ctx->pos[2]};
  ctx->spawnCopy(ctx->host, "Bala", name, p);                 // copy of the object "Bala"
  ctx->setRotation(ctx->host, name, 0.0f, ctx->rot[1], 0.0f); // same direction as the player
  ctx->destroyObject(ctx->host, name, 3.0f);                  // the copy is removed after 3 s
}
```

# 6. Projetil e tiro (bala)
Coloque tambem no objeto "Bala". Faz cada copia voar, acertar o objeto "Alvo" e sumir.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (std::strncmp(ctx->name, "Bala_", 5) != 0) return;      // the model "Bala" stays still
  const float r = ctx->rot[1] * 3.14159265f / 180.0f, v = 25.0f * dt;
  ctx->pos[0] -= std::sin(r) * v;
  ctx->pos[2] -= std::cos(r) * v;
  float a[3];
  if (ctx->lookupPos(ctx->host, "Alvo", a)) {
    const float dx = a[0] - ctx->pos[0], dy = a[1] - ctx->pos[1], dz = a[2] - ctx->pos[2];
    if (dx * dx + dy * dy + dz * dz < 0.25f) {
      ctx->sendEvent(ctx->host, "Alvo", "acertado");          // tell the target
      ctx->destroyObject(ctx->host, ctx->name, 0.0f);         // the bullet disappears
    }
  }
}
```

# 7. Projetil e tiro (alvo)
No objeto "Alvo", reaja ao acerto:
```
#include "tool/core/native_script_api.hpp"
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "acertado") == 0) {
    ctx->setColor(ctx->host, ctx->name, 1.0f, 0.0f, 0.0f);
    ctx->logInfo(ctx->host, "hit the target!");
  }
}
```

# 8. Mudar a cor da malha
Troca a cor do objeto a cada meio segundo (valores de 0 a 1).
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const int i = static_cast<int>(ctx->timeNow * 2.0) % 3;
  if (i == 0) ctx->setColor(ctx->host, ctx->name, 1.0f, 0.2f, 0.2f);
  else if (i == 1) ctx->setColor(ctx->host, ctx->name, 0.2f, 1.0f, 0.2f);
  else ctx->setColor(ctx->host, ctx->name, 0.2f, 0.4f, 1.0f);
}
```

# 9. Enviar um evento
Precisa de objetos chamados "Porta" e "Guarda" na cena. O evento vai para um objeto pelo nome: ainda nao ha tags nem envio geral.
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (ctx->keyPressed(ctx->host, "E")) {
    ctx->sendEvent(ctx->host, "Porta", "abrir");
    ctx->sendEvent(ctx->host, "Guarda", "alerta");
  }
}
```

# 10. Receber um evento
```
#include "tool/core/native_script_api.hpp"
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "abrir") == 0) {
    ctx->setColor(ctx->host, ctx->name, 0.2f, 1.0f, 0.2f);
    ctx->logInfo(ctx->host, "open event received");
  }
}
```

# 11. Mover em direcao a outro objeto
Precisa de um objeto chamado "Alvo" na cena.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  float a[3];
  if (!ctx->lookupPos(ctx->host, "Alvo", a)) return;      // false if the object does not exist
  const float dx = a[0] - ctx->pos[0], dz = a[2] - ctx->pos[2];
  const float d = std::sqrt(dx * dx + dz * dz);
  if (d > 0.1f) { ctx->pos[0] += dx / d * 2.0f * dt; ctx->pos[2] += dz / d * 2.0f * dt; }
}
```

# 12. Start, criar copia e destruir
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  const float p[3] = {0.0f, 2.0f, 0.0f};
  ctx->spawnCopy(ctx->host, "Bala", "Bala_teste", p);      // copy of "Bala", named Bala_teste
  ctx->destroyObject(ctx->host, "Bala_teste", 2.0f);       // removes the copy after 2 s
}
```

# 13. Ligar e desligar objetos
Precisa de um objeto chamado "Inimigo 3" na cena.
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (ctx->keyPressed(ctx->host, "1")) ctx->setActive(ctx->host, "Inimigo 3", false);
  if (ctx->keyPressed(ctx->host, "2")) ctx->setActive(ctx->host, "Inimigo 3", true);
}
```

# 14. Quicar com |sen|
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float height = std::fabs(std::sin(static_cast<float>(ctx->timeNow) * 3.0f)) * 2.0f;  // never negative
  ctx->pos[1] = 0.5f + height;                             // 0.5 m base + bounce height
}
```

# 15. Orbitar um ponto (olhando para o centro)
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float a = static_cast<float>(ctx->timeNow) * 0.8f, radius = 3.0f;   // center is (0, 0, 0)
  ctx->pos[0] = std::cos(a) * radius;
  ctx->pos[2] = std::sin(a) * radius;
  ctx->rot[1] = (1.5707963f - a) * 180.0f / 3.14159265f;  // always turns toward the center
}
```

# 16. Seguir um alvo com lerp
Precisa de um objeto chamado "Jogador" na cena.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  float t[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", t)) return;   // no target: do nothing
  const float k = std::fmin(1.0f, 3.0f * dt);             // fraction of the gap closed this frame
  for (int i = 0; i < 3; i++) ctx->pos[i] += (t[i] - ctx->pos[i]) * k;
}
```

# 17. Pulso de cor
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float f = (static_cast<float>(std::sin(ctx->timeNow * 4.0)) + 1.0f) * 0.5f;  // 0 to 1 and back
  ctx->setColor(ctx->host, ctx->name, f, 0.2f, 1.0f - f);
}
```

# 18. Piscar achatando a escala
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const bool on = (static_cast<int>(ctx->timeNow * 2.0) % 2) == 0;   // switches every 0.5 s
  ctx->scale[1] = on ? 1.0f : 0.05f;                                 // 5% of the height is almost invisible
}
```

# 19. Alternar com a tecla
```
#include "tool/core/native_script_api.hpp"
struct Toggle { bool on = true; };
static Toggle toggle[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Toggle& T = toggle[ctx->entityIndex & 255];
  if (ctx->keyPressed(ctx->host, "Space")) {               // only on the frame the key goes down
    T.on = !T.on;
    const float v = T.on ? 1.0f : 0.1f;                    // white when on, dark gray when off
    ctx->setColor(ctx->host, ctx->name, v, v, v);
  }
}
```

# 20. Arrastar para girar (segure Shift e mova o mouse)
A API nativa da o movimento do mouse; a tecla Shift faz o papel do botao.
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (!ctx->keyDown(ctx->host, "Shift")) return;          // only while Shift is held
  ctx->rot[1] += ctx->mouseDx * 0.5f;                     // horizontal drag spins on Y
  ctx->rot[0] += ctx->mouseDy * 0.5f;                     // vertical drag tilts on X
}
```

# 21. Contagem regressiva com dt
Envia o evento "tempo" ao objeto "Jogador" quando o tempo acaba.
```
#include "tool/core/native_script_api.hpp"
struct Countdown { float left = 10.0f; };
static Countdown countdown[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  countdown[ctx->entityIndex & 255].left = 10.0f;          // restart on every Play
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Countdown& C = countdown[ctx->entityIndex & 255];
  if (C.left <= 0.0f) return;                              // already finished
  C.left -= dt;                                            // subtract the frame time
  if (C.left <= 0.0f) {
    ctx->logInfo(ctx->host, "Time is up!");
    ctx->sendEvent(ctx->host, "Jogador", "tempo");
  }
}
```

# 22. Criar uma copia a cada 2 segundos
A copia e removida depois de 3 segundos. O modelo "Moeda" deve existir na cena.
```
#include "tool/core/native_script_api.hpp"
#include <cstdio>

struct Spawner { double next = 0.0; int count = 0; };
static Spawner spawner[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  spawner[ctx->entityIndex & 255] = Spawner{};
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Spawner& S = spawner[ctx->entityIndex & 255];
  if (ctx->timeNow < S.next) return;                       // not time yet
  S.next = ctx->timeNow + 2.0;                             // next copy in 2 seconds
  char name[64];
  std::snprintf(name, sizeof name, "Coin_%u_%d", ctx->entityIndex, ++S.count);
  const float p[3] = {ctx->pos[0], 1.0f, ctx->pos[2]};
  ctx->spawnCopy(ctx->host, "Moeda", name, p);
  ctx->destroyObject(ctx->host, name, 3.0f);               // the copy is removed after 3 s
}
```

# 23. Contar eventos
Coloque no objeto que conta. A moeda do exemplo seguinte envia o evento "moeda" ao "Jogador".
```
#include "tool/core/native_script_api.hpp"
#include <cstring>

struct Points { int value = 0; };
static Points points[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  Points& P = points[ctx->entityIndex & 255];
  if (std::strcmp(name, "moeda") == 0) {                   // sent by a coin
    P.value += 1;
    ctx->logInfo(ctx->host, "coin collected");
  }
  if (std::strcmp(name, "reset") == 0) P.value = 0;        // another event resets the count
}
```

# 24. Pegar por proximidade
Coloque na moeda. O jogador deve se chamar "Jogador".
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const float dx = p[0] - ctx->pos[0], dy = p[1] - ctx->pos[1], dz = p[2] - ctx->pos[2];
  if (std::sqrt(dx * dx + dy * dy + dz * dz) < 1.5f) {     // close enough to pick it up
    ctx->sendEvent(ctx->host, "Jogador", "moeda");         // the player's script gets the event
    ctx->destroyObject(ctx->host, ctx->name, 0.0f);        // the coin disappears
  }
}
```

# 25. Patrulhar entre pontos
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

static const float waypoints[4][3] = {{-3, 0, 0}, {3, 0, 0}, {3, 0, 3}, {-3, 0, 3}};
struct Patrol { int target = 0; };
static Patrol patrol[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Patrol& P = patrol[ctx->entityIndex & 255];
  const float* w = waypoints[P.target];
  const float dx = w[0] - ctx->pos[0], dy = w[1] - ctx->pos[1], dz = w[2] - ctx->pos[2];
  const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
  if (d < 0.1f) { P.target = (P.target + 1) % 4; return; }  // arrived: next waypoint
  const float step = std::fmin(d, 2.0f * dt);               // do not overshoot
  ctx->pos[0] += dx / d * step;
  ctx->pos[1] += dy / d * step;
  ctx->pos[2] += dz / d * step;
}
```

# 26. Pulso de escala
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float s = 1.0f + static_cast<float>(std::sin(ctx->timeNow * 6.0)) * 0.15f;  // grows and shrinks by 15%
  ctx->scale[0] = ctx->scale[1] = ctx->scale[2] = s;
}
```

# 27. Funcoes de limitar e dar a volta
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static float wrapf(float v, float lo, float hi) {
  const float t = hi - lo;
  float m = std::fmod(v - lo, t);
  if (m < 0.0f) m += t;
  return m + lo;
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  ctx->pos[0] = clampf(ctx->pos[0], -5.0f, 5.0f);          // stays inside -5 .. 5 on X
  ctx->pos[2] = wrapf(ctx->pos[2] + 2.0f * dt, -5.0f, 5.0f);  // walks forever on Z, back on the other side
}
```

# 28. Zigue-zague deterministico
Mesmo caminho sempre: sem numeros aleatorios.
```
#include "tool/core/native_script_api.hpp"
struct Zig { float dir = 1.0f, x = 0.0f, z = 0.0f; };
static Zig zig[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Zig& Z = zig[ctx->entityIndex & 255];
  Z.x += Z.dir * 3.0f * dt;
  if (Z.x > 3.0f) { Z.x = 3.0f; Z.dir = -1.0f; Z.z += 1.0f; }   // right side: turn back, step forward on Z
  if (Z.x < -3.0f) { Z.x = -3.0f; Z.dir = 1.0f; Z.z += 1.0f; }  // left side: turn back, step forward on Z
  ctx->pos[0] = Z.x;
  ctx->pos[2] = Z.z;
}
```

# 29. Maquina de estados (parado, andar, voltar)
```
#include "tool/core/native_script_api.hpp"
enum class Phase { Idle, Move, Return };
struct Machine { Phase phase = Phase::Idle; float timer = 0.0f; };
static Machine machine[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  machine[ctx->entityIndex & 255] = Machine{};
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Machine& M = machine[ctx->entityIndex & 255];
  M.timer += dt;
  if (M.phase == Phase::Idle && M.timer > 1.0f) { M.phase = Phase::Move; M.timer = 0.0f; }   // wait 1 s, then go
  else if (M.phase == Phase::Move) {
    ctx->pos[0] += 2.0f * dt;
    if (ctx->pos[0] > 3.0f) { M.phase = Phase::Return; M.timer = 0.0f; }                     // far enough: come back
  } else if (M.phase == Phase::Return) {
    ctx->pos[0] -= 2.0f * dt;
    if (ctx->pos[0] <= 0.0f) { ctx->pos[0] = 0.0f; M.phase = Phase::Idle; M.timer = 0.0f; }  // home: rest again
  }
}
```

# 30. Registrar uma vez por segundo
```
#include "tool/core/native_script_api.hpp"
#include <cstdio>

struct Logger { int last = -1; };
static Logger logger[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Logger& L = logger[ctx->entityIndex & 255];
  const int sec = static_cast<int>(ctx->timeNow);          // whole seconds since Play
  if (sec == L.last) return;                               // same second as before: stay quiet
  L.last = sec;
  char msg[128];
  std::snprintf(msg, sizeof msg, "%s has been running for %d s", ctx->name, sec);
  ctx->logInfo(ctx->host, msg);
}
```

# 31. Mostrar uma dica quando o jogador esta perto
Coloque num objeto invisivel de gatilho. O objeto "Dica" comeca desligado na cena.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const float dx = p[0] - ctx->pos[0], dz = p[2] - ctx->pos[2];
  const bool near = std::sqrt(dx * dx + dz * dz) < 2.0f;   // horizontal distance under 2 m
  ctx->setActive(ctx->host, "Dica", near);                 // show the hint only when near
}
```

# 32. Olhar para um ponto com atan2
Precisa de um objeto chamado "Alvo" na cena.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float t[3];
  if (!ctx->lookupPos(ctx->host, "Alvo", t)) return;
  const float dx = t[0] - ctx->pos[0], dz = t[2] - ctx->pos[2];
  ctx->rot[1] = std::atan2(-dx, -dz) * 180.0f / 3.14159265f;  // the front is (-sin, -cos) of the yaw
}
```

# 33. Avisar quando longe (so uma vez)
Precisa de um objeto chamado "Alvo" na cena.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstdio>

struct Warn { bool warned = false; };
static Warn warn[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Warn& W = warn[ctx->entityIndex & 255];
  float t[3];
  if (!ctx->lookupPos(ctx->host, "Alvo", t)) return;
  const float dx = t[0] - ctx->pos[0], dy = t[1] - ctx->pos[1], dz = t[2] - ctx->pos[2];
  const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
  if (d > 10.0f && !W.warned) {
    W.warned = true;                                       // warn once, not on every frame
    char msg[128];
    std::snprintf(msg, sizeof msg, "%s is more than 10 m from Alvo", ctx->name);
    ctx->logWarn(ctx->host, msg);
  }
  if (d <= 10.0f) W.warned = false;                        // back in range: warn again next time
}
```

# 34. Animacao com desaceleracao
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

struct Ease { float t = 0.0f; };
static Ease ease[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  ease[ctx->entityIndex & 255] = Ease{};
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Ease& E = ease[ctx->entityIndex & 255];
  if (E.t >= 1.0f) return;                                 // animation finished
  E.t = std::fmin(1.0f, E.t + dt * 0.5f);                  // takes 2 seconds
  const float e = 1.0f - std::pow(1.0f - E.t, 3.0f);       // fast at the start, slow at the end
  ctx->pos[0] = e * 4.0f;                                  // moves from 0 to 4 on X
}
```

# 35. Seno em tres eixos (Lissajous)
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const double t = ctx->timeNow;
  ctx->pos[0] = static_cast<float>(std::sin(t)) * 2.0f;          // X: back and forth
  ctx->pos[1] = 1.0f + static_cast<float>(std::sin(t * 2.0)) * 0.5f;  // Y: faster up and down
  ctx->pos[2] = static_cast<float>(std::sin(t * 0.5)) * 3.0f;   // Z: slow drift
}
```

# 36. Pular com gravidade (sem motor de fisica)
Aperte Espaco para pular.
```
#include "tool/core/native_script_api.hpp"
struct Jump { float vy = 0.0f; };
static Jump jump[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Jump& J = jump[ctx->entityIndex & 255];
  const float floorY = 0.5f;                               // height of the ground
  if (ctx->keyPressed(ctx->host, "Space") && ctx->pos[1] <= floorY + 0.01f) J.vy = 6.0f;  // jump speed
  J.vy -= 15.0f * dt;                                      // gravity pulls down
  ctx->pos[1] += J.vy * dt;
  if (ctx->pos[1] < floorY) { ctx->pos[1] = floorY; J.vy = 0.0f; }   // landed
}
```

# 37. Voltar ao inicio com R
```
#include "tool/core/native_script_api.hpp"
struct Start0 { float pos[3] = {0, 0, 0}; };
static Start0 start0[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  Start0& S = start0[ctx->entityIndex & 255];              // remember where it started
  for (int i = 0; i < 3; i++) S.pos[i] = ctx->pos[i];
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (!ctx->keyPressed(ctx->host, "R")) return;
  const Start0& S = start0[ctx->entityIndex & 255];
  for (int i = 0; i < 3; i++) { ctx->pos[i] = S.pos[i]; ctx->rot[i] = 0.0f; }   // back to the start
}
```

# 38. Mistura de cores (lerp)
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float a[3] = {1.0f, 0.2f, 0.2f}, b[3] = {0.2f, 0.4f, 1.0f};   // two colors
  const float t = (static_cast<float>(std::sin(ctx->timeNow)) + 1.0f) * 0.5f;   // 0 to 1 and back
  ctx->setColor(ctx->host, ctx->name,
                a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t);
}
```

# 39. Entrar e sair de uma zona
Coloque num objeto invisivel. Cada mudanca envia um evento, nao um por quadro.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

struct Zone { bool inside = false; };
static Zone zone[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Zone& Z = zone[ctx->entityIndex & 255];
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const bool now = std::fabs(p[0] - ctx->pos[0]) < 1.0f && std::fabs(p[2] - ctx->pos[2]) < 1.0f;  // 2 x 2 m box
  if (now && !Z.inside) { Z.inside = true; ctx->sendEvent(ctx->host, "Porta", "enter_zone"); }   // just entered
  if (!now && Z.inside) { Z.inside = false; ctx->sendEvent(ctx->host, "Porta", "exit_zone"); }   // just left
}
```

# 40. Funcoes auxiliares no topo
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

static float distance3(const float* a, const float* b) {
  const float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  float t[3];
  if (!ctx->lookupPos(ctx->host, "Alvo", t)) return;
  const float step = 2.0f * dt;                            // at most 2 m/s
  const float d = distance3(ctx->pos, t);
  if (d <= step) { for (int i = 0; i < 3; i++) ctx->pos[i] = t[i]; return; }
  for (int i = 0; i < 3; i++) ctx->pos[i] += (t[i] - ctx->pos[i]) / d * step;
}
```

# 41. Escudo orbitando o jogador
Coloque em "Jogador". O objeto "Escudo" e movido pelo script (ele nao precisa de script).
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const float a = static_cast<float>(ctx->timeNow) * 2.0f; // angle grows with time
  ctx->setPosition(ctx->host, "Escudo", p[0] + std::cos(a) * 1.2f, p[1] + 1.0f, p[2] + std::sin(a) * 1.2f);
}
```

# 42. Ponteiro de relogio com setRotation
Coloque no objeto "Relogio". O objeto "Ponteiro" e o ponteiro dos segundos.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const double sec = std::fmod(ctx->timeNow, 60.0);        // seconds inside the current minute
  ctx->setRotation(ctx->host, "Ponteiro", 0.0f, 0.0f, static_cast<float>(-sec * 6.0));  // 6 degrees per second
}
```

# 43. Pausar com Esc
```
#include "tool/core/native_script_api.hpp"
struct Pause { bool paused = false; };
static Pause pause[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Pause& P = pause[ctx->entityIndex & 255];
  if (ctx->keyPressed(ctx->host, "Escape")) P.paused = !P.paused;   // Escape toggles the pause
  if (P.paused) return;                                    // paused: skip the rotation below
  ctx->rot[1] += 90.0f * dt;
}
```

# 44. Segure Shift para crescer
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (!ctx->keyDown(ctx->host, "Shift")) return;           // only while Shift is held
  const float s = std::fmin(3.0f, ctx->scale[0] + dt);     // grows 1 unit per second, up to 3
  ctx->scale[0] = ctx->scale[1] = ctx->scale[2] = s;
}
```

# 45. E e Q sobem e descem
```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (ctx->keyDown(ctx->host, "E")) ctx->pos[1] += 2.0f * dt;   // E raises
  if (ctx->keyDown(ctx->host, "Q")) ctx->pos[1] -= 2.0f * dt;   // Q lowers
  if (ctx->pos[1] < 0.0f) ctx->pos[1] = 0.0f;                   // never below the floor
}
```

# 46. Oscilar fora de sincronia
A fase vem do nome, entao cada objeto com este script oscila no seu proprio momento.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float phase = static_cast<float>(std::strlen(ctx->name)) * 0.7f;   // each name gives a different phase
  ctx->pos[1] = 1.0f + static_cast<float>(std::sin(ctx->timeNow * 2.0 + phase)) * 0.3f;
}
```

# 47. Remover a si mesmo depois de um evento
```
#include "tool/core/native_script_api.hpp"
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "fim") == 0) {                     // another object sent "fim"
    ctx->setColor(ctx->host, ctx->name, 1.0f, 1.0f, 1.0f);
    ctx->destroyObject(ctx->host, ctx->name, 1.0f);        // removes itself 1 s later
  }
}
```

# 48. Repassar um evento a outro objeto
Eventos nativos vao a um objeto pelo nome (ainda sem tags). Aqui o alarme e repassado a "Guarda".
```
#include "tool/core/native_script_api.hpp"
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "alarme") == 0) {                  // heard the alarm
    ctx->sendEvent(ctx->host, "Guarda", "alerta");         // pass it on
    ctx->logInfo(ctx->host, "relayed the alarm");
  }
}
```

# 49. Apertar C para trocar as cores
A API nativa ainda nao tem botao do mouse, entao esta usa a tecla C.
```
#include "tool/core/native_script_api.hpp"
struct Cycle { int index = 0; };
static Cycle cycle[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Cycle& C = cycle[ctx->entityIndex & 255];
  if (!ctx->keyPressed(ctx->host, "C")) return;           // one press
  static const float colors[3][3] = {{1.0f, 0.2f, 0.2f}, {0.2f, 1.0f, 0.2f}, {0.2f, 0.4f, 1.0f}};
  C.index = (C.index + 1) % 3;                             // next color in the list
  ctx->setColor(ctx->host, ctx->name, colors[C.index][0], colors[C.index][1], colors[C.index][2]);
}
```

# 50. Segure Espaco para girar mais rapido
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

struct Spin { float speed = 30.0f; };
static Spin spin[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Spin& S = spin[ctx->entityIndex & 255];
  const float target = ctx->keyDown(ctx->host, "Space") ? 360.0f : 30.0f;   // fast while Space is held
  S.speed += (target - S.speed) * std::fmin(1.0f, 4.0f * dt);               // eases toward the target
  ctx->rot[1] += S.speed * dt;
}
```

# 51. Crescer quando o jogador esta perto
Precisa de um objeto chamado "Jogador" na cena.
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const float dx = p[0] - ctx->pos[0], dz = p[2] - ctx->pos[2];
  const float d = std::sqrt(dx * dx + dz * dz);
  const float s = std::fmax(0.5f, std::fmin(2.0f, 4.0f - d));   // 2 when close, 0.5 when far
  ctx->scale[0] = ctx->scale[1] = ctx->scale[2] = s;
}
```

# 52. Evento periodico com temporizador
Envia o evento "blink" ao objeto "Luz" a cada 3 segundos.
```
#include "tool/core/native_script_api.hpp"
struct Timer { double next = 3.0; };
static Timer timer[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  timer[ctx->entityIndex & 255] = Timer{};
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Timer& T = timer[ctx->entityIndex & 255];
  if (ctx->timeNow < T.next) return;
  T.next = ctx->timeNow + 3.0;                             // every 3 seconds
  ctx->sendEvent(ctx->host, "Luz", "blink");
}
```

# 53. Encaixar na grade ao apertar Enter
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (!ctx->keyPressed(ctx->host, "Enter")) return;        // snap only when Enter is pressed
  const float grid = 0.5f;                                 // grid size: 0.5 m
  ctx->pos[0] = std::round(ctx->pos[0] / grid) * grid;     // snaps X to the grid
  ctx->pos[2] = std::round(ctx->pos[2] / grid) * grid;     // snaps Z to the grid
}
```

# Ainda nao em C++
Parametros de shader e propriedades de material (so a cor base, com setColor), adicionar ou remover componentes pelo codigo, eventos para tags ou para o grafo do Narrative, e botoes do mouse. Os comandos disponiveis estao em "API de script (C++)".
# Erros comuns
- ctx->pos, ctx->rot e ctx->scale sao o transform do objeto: mude-os direto. A rotacao e em graus.
- Os nomes sao exatos: "Alvo" nao e "alvo".
- lookupPos devolve false quando o objeto nao existe: confira antes de usar a posicao.
- Funcoes de outras linguagens nao existem aqui: use ToolScript_Start, ToolScript_Update e ToolScript_OnEvent.)H"},

  {"tutorial_fps", "Scripts", "Tutorial: make an FPS game", "Tutorial: criar um jogo de FPS",
R"H(# What you will build
A small first-person shooting range: walk with WASD, look with the mouse, shoot with F, and hit a target that turns red.
Objects: Player, Camera, Bala (bullet model), Alvo (target) and a floor.
# 1. Create the objects
1. Add > Cube, rename it "Player". Scale 0.6 x 1.8 x 0.6, position y = 0.9 (feet on the floor).
2. Add > Camera, rename it "Camera" and tick Principal. It is NOT a child of Player.
3. Add > Cube, rename it "Bala". Scale 0.1 x 0.1 x 0.3, position y = -50 (under the floor: the copies appear where you shoot).
4. Add > Cube, rename it "Alvo". Position (0, 1, -10).
5. Floor: a Cube with scale 40 x 0.1 x 40 at y = 0.
The names matter: the scripts use "Camera", "Bala" and "Alvo".
# 2. Player script (look, walk and shoot)
Add Script to Player and paste this:
```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstdio>

// First-person player: look with the mouse, walk with WASD, shoot with F.
struct Look { float yaw = 0.0f, pitch = 0.0f, cooldown = 0.0f; };
static Look look[256];
static int shots = 0;

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Look& L = look[ctx->entityIndex & 255];
  void* h = ctx->host;
  // 1. look with the mouse
  L.yaw -= ctx->mouseDx * 0.2f;
  L.pitch -= ctx->mouseDy * 0.2f;
  if (L.pitch > 80.0f) L.pitch = 80.0f;
  if (L.pitch < -80.0f) L.pitch = -80.0f;
  ctx->rot[1] = L.yaw;
  // 2. walk with WASD, in the direction you look
  const float r = L.yaw * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r), rx = std::cos(r), rz = -std::sin(r);
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(h, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(h, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(h, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(h, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
  // 3. camera at eye height
  ctx->setPosition(h, "Camera", ctx->pos[0], ctx->pos[1] + 1.6f, ctx->pos[2]);
  ctx->setRotation(h, "Camera", L.pitch, L.yaw, 0.0f);
  // 4. shoot with F (hold it for automatic fire, one shot every 0.25 s)
  L.cooldown -= dt;
  if (ctx->keyDown(h, "F") && L.cooldown <= 0.0f) {
    L.cooldown = 0.25f;
    char name[64];
    std::snprintf(name, sizeof name, "Bala_%d", ++shots);
    const float p[3] = {ctx->pos[0] + fx * 0.8f, ctx->pos[1] + 1.5f, ctx->pos[2] + fz * 0.8f};
    ctx->spawnCopy(h, "Bala", name, p);
    ctx->setRotation(h, name, L.pitch, L.yaw, 0.0f);       // the bullet follows where you look (up and down too)
    ctx->destroyObject(h, name, 2.0f);                     // the copy disappears after 2 s
  }
}
```
# 3. Bala script (the bullet)
Add Script to Bala and paste this:
```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstring>

// The copies (Bala_1, Bala_2...) fly and hit the target. The model "Bala" stays still under the floor.
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (std::strncmp(ctx->name, "Bala_", 5) != 0) return;     // the model does not move
  const float rx = ctx->rot[0] * 3.14159265f / 180.0f, ry = ctx->rot[1] * 3.14159265f / 180.0f;
  const float speed = 40.0f * dt;
  ctx->pos[0] += -std::cos(rx) * std::sin(ry) * speed;
  ctx->pos[1] += std::sin(rx) * speed;
  ctx->pos[2] += -std::cos(rx) * std::cos(ry) * speed;
  // hit the target? (distance under 0.8 m)
  float t[3];
  if (ctx->lookupPos(ctx->host, "Alvo", t)) {
    const float dx = t[0] - ctx->pos[0], dy = t[1] - ctx->pos[1], dz = t[2] - ctx->pos[2];
    if (std::sqrt(dx * dx + dy * dy + dz * dz) < 0.8f) {
      ctx->sendEvent(ctx->host, "Alvo", "acertado");
      ctx->destroyObject(ctx->host, ctx->name, 0.0f);
    }
  }
}
```
# 4. Alvo script (the target)
Add Script to Alvo and paste this:
```
#include "tool/core/native_script_api.hpp"
#include <cstring>

// Target: turns red when a bullet hits it.
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "acertado") == 0) {
    ctx->setColor(ctx->host, ctx->name, 1.0f, 0.1f, 0.1f);
    ctx->logInfo(ctx->host, "hit the target!");
  }
}
```
# 5. Test it
Press Play. WASD walks, the mouse looks, F shoots. A hit turns the target red and the Console shows "hit the target!".
If something does not work, open the Console and press Check scripts: each problem shows the object and the line.
Limits: the bullet has no physics, so it goes through walls. For real collisions use the Tools (Inspector > Add Tool).
# Next steps
- Ammo: keep a number in the Player script and shoot only while it is above zero.
- Enemies: create them with spawnCopy, as in the "Projectile and shoot" examples, and send them events with sendEvent.
)H",
R"H(# O que voce vai construir
Um estande de tiro em primeira pessoa: anda com WASD, olha com o mouse, atira com F e acerta um alvo que fica vermelho.
Objetos: Player, Camera, Bala (modelo da bala), Alvo e um chao.
# 1. Crie os objetos
1. Add > Cube, renomeie para "Player". Escala 0,6 x 1,8 x 0,6 e posicao y = 0,9 (pes no chao).
2. Add > Camera, renomeie para "Camera" e marque Principal. Ela NAO e filha do Player.
3. Add > Cube, renomeie para "Bala". Escala 0,1 x 0,1 x 0,3 e posicao y = -50 (embaixo do chao: as copias aparecem onde voce atira).
4. Add > Cube, renomeie para "Alvo". Posicao (0, 1, -10).
5. Chao: um Cube com escala 40 x 0,1 x 40 em y = 0.
Os nomes importam: os scripts usam "Camera", "Bala" e "Alvo".
# 2. Script do Player (olhar, andar e atirar)
Add Script no Player e cole:
```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstdio>

// First-person player: look with the mouse, walk with WASD, shoot with F.
struct Look { float yaw = 0.0f, pitch = 0.0f, cooldown = 0.0f; };
static Look look[256];
static int shots = 0;

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Look& L = look[ctx->entityIndex & 255];
  void* h = ctx->host;
  // 1. look with the mouse
  L.yaw -= ctx->mouseDx * 0.2f;
  L.pitch -= ctx->mouseDy * 0.2f;
  if (L.pitch > 80.0f) L.pitch = 80.0f;
  if (L.pitch < -80.0f) L.pitch = -80.0f;
  ctx->rot[1] = L.yaw;
  // 2. walk with WASD, in the direction you look
  const float r = L.yaw * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r), rx = std::cos(r), rz = -std::sin(r);
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(h, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(h, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(h, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(h, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
  // 3. camera at eye height
  ctx->setPosition(h, "Camera", ctx->pos[0], ctx->pos[1] + 1.6f, ctx->pos[2]);
  ctx->setRotation(h, "Camera", L.pitch, L.yaw, 0.0f);
  // 4. shoot with F (hold it for automatic fire, one shot every 0.25 s)
  L.cooldown -= dt;
  if (ctx->keyDown(h, "F") && L.cooldown <= 0.0f) {
    L.cooldown = 0.25f;
    char name[64];
    std::snprintf(name, sizeof name, "Bala_%d", ++shots);
    const float p[3] = {ctx->pos[0] + fx * 0.8f, ctx->pos[1] + 1.5f, ctx->pos[2] + fz * 0.8f};
    ctx->spawnCopy(h, "Bala", name, p);
    ctx->setRotation(h, name, L.pitch, L.yaw, 0.0f);       // the bullet follows where you look (up and down too)
    ctx->destroyObject(h, name, 2.0f);                     // the copy disappears after 2 s
  }
}
```
# 3. Script da Bala (o projetil)
Add Script na Bala e cole:
```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstring>

// The copies (Bala_1, Bala_2...) fly and hit the target. The model "Bala" stays still under the floor.
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (std::strncmp(ctx->name, "Bala_", 5) != 0) return;     // the model does not move
  const float rx = ctx->rot[0] * 3.14159265f / 180.0f, ry = ctx->rot[1] * 3.14159265f / 180.0f;
  const float speed = 40.0f * dt;
  ctx->pos[0] += -std::cos(rx) * std::sin(ry) * speed;
  ctx->pos[1] += std::sin(rx) * speed;
  ctx->pos[2] += -std::cos(rx) * std::cos(ry) * speed;
  // hit the target? (distance under 0.8 m)
  float t[3];
  if (ctx->lookupPos(ctx->host, "Alvo", t)) {
    const float dx = t[0] - ctx->pos[0], dy = t[1] - ctx->pos[1], dz = t[2] - ctx->pos[2];
    if (std::sqrt(dx * dx + dy * dy + dz * dz) < 0.8f) {
      ctx->sendEvent(ctx->host, "Alvo", "acertado");
      ctx->destroyObject(ctx->host, ctx->name, 0.0f);
    }
  }
}
```
# 4. Script do Alvo
Add Script no Alvo e cole:
```
#include "tool/core/native_script_api.hpp"
#include <cstring>

// Target: turns red when a bullet hits it.
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "acertado") == 0) {
    ctx->setColor(ctx->host, ctx->name, 1.0f, 0.1f, 0.1f);
    ctx->logInfo(ctx->host, "hit the target!");
  }
}
```
# 5. Teste
Aperte Play. WASD anda, o mouse olha, F atira. Ao acertar, o alvo fica vermelho e o Console mostra "hit the target!".
Se algo nao funcionar, abra o Console e clique em Check scripts: cada problema mostra o objeto e a linha.
Limites: a bala nao tem fisica, entao atravessa paredes. Para colisao real use os Tools (Inspector > Add Tool).
# Proximos passos
- Municao: guarde um numero no script do Player e so atire enquanto ele for maior que zero.
- Inimigos: crie com spawnCopy, como nos exemplos de "Projetil e tiro", e mande eventos com sendEvent.
)H"},
  {"tutorial_doors", "Scripts", "Tutorial: doors that open with E", "Tutorial: portas que abrem com E",
R"H(# What you will build
A door that slides up when you stand near it (less than 2.5 m) and press E. An event named "abrir" (for example from another script) opens it too.
# 1. Create the objects
1. Add > Cube, rename it "Porta". Scale 2 x 3 x 0.2, position (0, 1.5, -3). The door starts closed.
2. Add > Cube, rename it "Jogador". Scale 0.6 x 1.8 x 0.6, position (0, 0.9, 0).
3. Add a Camera (Principal) to see the scene while you play; it can be anywhere.
The name "Jogador" matters: the door looks for it.
# 2. Player movement
Add Script to Jogador and paste the WASD walk script of example 2:
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

// WASD movement (same as example 2 of the examples list).
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  const float r = ctx->rot[1] * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r), rx = std::cos(r), rz = -std::sin(r);
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(ctx->host, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(ctx->host, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(ctx->host, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(ctx->host, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
}
```
# 3. Door script
Add Script to Porta and paste this:
```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

// Door: press E near "Jogador" (under 2.5 m) to open it. The event "abrir" opens it too.
struct Door { bool open = false, ready = false; float closedY = 0.0f; };
static Door door[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  Door& D = door[ctx->entityIndex & 255];
  D.closedY = ctx->pos[1];
  D.ready = true;
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Door& D = door[ctx->entityIndex & 255];
  if (!D.ready) return;
  if (!D.open && ctx->keyPressed(ctx->host, "E")) {
    float p[3];
    if (ctx->lookupPos(ctx->host, "Jogador", p)) {          // false when the player is not in the scene
      const float dx = p[0] - ctx->pos[0], dz = p[2] - ctx->pos[2];
      const float dist = std::sqrt(dx * dx + dz * dz);
      if (dist < 2.5f) { D.open = true; ctx->logInfo(ctx->host, "door opened"); }
      else {
        char msg[96];
        std::snprintf(msg, sizeof msg, "get closer to the door (%.1f m)", dist);
        ctx->logInfo(ctx->host, msg);
      }
    }
  }
  // rises 3 m slowly, or goes back to the floor
  const float target = D.open ? D.closedY + 3.0f : D.closedY;
  ctx->pos[1] += (target - ctx->pos[1]) * std::fmin(1.0f, dt * 4.0f);
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "abrir") == 0) door[ctx->entityIndex & 255].open = true;
}
```
# 4. Test it
Press Play, walk toward the door and press E. The door slides up 3 m. Too far away, the Console says how far you are.
Limits: the door has no physics, so the player walks through it while it is closed. To block passage, use the Tools (Inspector > Add Tool).
# Next steps
- Two doors: copy the object and rename it; the script uses the object's own position, so each door works alone.
- Locked door: check a key in your script before setting open to true.
)H",
R"H(# O que voce vai construir
Uma porta que sobe quando voce fica perto dela (menos de 2,5 m) e aperta E. Um evento chamado "abrir" (por exemplo, de outro script) tambem abre a porta.
# 1. Crie os objetos
1. Add > Cube, renomeie para "Porta". Escala 2 x 3 x 0,2, posicao (0, 1.5, -3). A porta comeca fechada.
2. Add > Cube, renomeie para "Jogador". Escala 0,6 x 1,8 x 0,6, posicao (0, 0.9, 0).
3. Adicione uma Camera (Principal) para ver a cena ao jogar; ela pode estar em qualquer lugar.
O nome "Jogador" importa: a porta procura por ele.
# 2. Movimento do jogador
Add Script no Jogador e cole o script de andar com WASD do exemplo 2:
```
#include "tool/core/native_script_api.hpp"
#include <cmath>

// WASD movement (same as example 2 of the examples list).
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  const float r = ctx->rot[1] * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r), rx = std::cos(r), rz = -std::sin(r);
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(ctx->host, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(ctx->host, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(ctx->host, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(ctx->host, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
}
```
# 3. Script da porta
Add Script na Porta e cole:
```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

// Door: press E near "Jogador" (under 2.5 m) to open it. The event "abrir" opens it too.
struct Door { bool open = false, ready = false; float closedY = 0.0f; };
static Door door[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  Door& D = door[ctx->entityIndex & 255];
  D.closedY = ctx->pos[1];
  D.ready = true;
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Door& D = door[ctx->entityIndex & 255];
  if (!D.ready) return;
  if (!D.open && ctx->keyPressed(ctx->host, "E")) {
    float p[3];
    if (ctx->lookupPos(ctx->host, "Jogador", p)) {          // false when the player is not in the scene
      const float dx = p[0] - ctx->pos[0], dz = p[2] - ctx->pos[2];
      const float dist = std::sqrt(dx * dx + dz * dz);
      if (dist < 2.5f) { D.open = true; ctx->logInfo(ctx->host, "door opened"); }
      else {
        char msg[96];
        std::snprintf(msg, sizeof msg, "get closer to the door (%.1f m)", dist);
        ctx->logInfo(ctx->host, msg);
      }
    }
  }
  // rises 3 m slowly, or goes back to the floor
  const float target = D.open ? D.closedY + 3.0f : D.closedY;
  ctx->pos[1] += (target - ctx->pos[1]) * std::fmin(1.0f, dt * 4.0f);
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "abrir") == 0) door[ctx->entityIndex & 255].open = true;
}
```
# 4. Teste
Aperte Play, ande ate a porta e aperte E. A porta sobe 3 m. Se estiver longe, o Console diz a distancia.
Limites: a porta nao tem fisica, entao o jogador atravessa a porta fechada. Para bloquear a passagem, use os Tools (Inspector > Add Tool).
# Proximos passos
- Duas portas: copie o objeto e renomeie; o script usa a posicao do proprio objeto, entao cada porta funciona sozinha.
- Porta trancada: confira uma chave no seu script antes de colocar open como verdadeiro.
)H"},
  {"spriteui", "Code", "Build a UI with SpriteUI", "Criar uma interface com SpriteUI",
R"H(# What SpriteUI is
SpriteUI is the UI library of the engine: buttons, checkboxes, sliders, windows and text. Your code creates the elements, reads their events and sends the frame to the renderer. Today the editor draws the UI through the SDL renderer (on the GPU when a driver is available). Drawing the UI in the game through Diligent, in the same frame as the 3D scene, is planned and not ready yet.
# Step 1 - Turn it on
Build with the option TOOL_WITH_SPRITEUI=ON (it is on by default in the editor build). In your code include the headers you use, like the example below.
# Step 2 - Create elements and place them
Each element has a border (position and size in logical pixels). Set it once, or update it when the window resizes.
# Step 3 - Read events
Every frame, pass the pointer (or key) events to the element. It returns what happened: clicked, pressStarted, pressEnded. When something happens, emit an event on the engine bus; any code that subscribed to that number receives it.
# Step 4 - Draw every frame
Build the frame with the RenderExtractor and send it to the backend. The backend uses the GPU when you run the game with Diligent; the software backend works without a GPU.
# Full example
```
// Exemplo: um botao na tela. O clique dispara um evento do engine; o botao sai como FramePacket para o backend.
#include "SpriteUi/Elements/Button.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "tool/events/events.hpp"

#include <cstdint>

namespace Elm = ToolEngine::SpriteUi::Elements;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace SU = ToolEngine::SpriteUi;

constexpr tool::EventId kEventStart = 1;   // numero unico do evento (o mesmo usado em subscribe)

struct StartMenu {
  Elm::Button startButton;
  Elm::ButtonStyle style;
  SR::RenderExtractor extractor;
  std::uint64_t frame = 0;

  StartMenu() { startButton.border = SU::Rect{SU::Vec2{20.f, 20.f}, SU::Vec2{160.f, 40.f}}; }

  // Chamado pela entrada (mouse ou teclado) a cada evento de ponteiro.
  void onPointer(Elm::PointerPhase phase, SU::Vec2 p, tool::EventBus& bus, double now) {
    const bool inside = startButton.border.Contains(p);
    const Elm::ButtonEvents ev = startButton.OnPointer(Elm::PointerEvent{phase, p, 0u, inside});
    if (ev.clicked) bus.emit(kEventStart, now);
  }

  // Chamado a cada quadro: vira geometria pronta para o backend (GPU ou CPU).
  SR::FramePacket build() {
    const auto items = Elm::BuildButtonBackground(startButton, style, 0.f, 1);
    return extractor.Build(++frame, items);
  }
};

void wire(tool::EventBus& bus) {
  bus.subscribe(kEventStart, [](const std::any&) { /* abrir o jogo, trocar de cena... */ });
}
```
# Rules that avoid bugs
- Event numbers must be unique. Use one constant per event, as in kEventStart.
- Do not draw in the event handler: handle the event there, draw in build().
- A label needs a text layout; add it in the next step of your UI (the example draws only the background).
# Where to go next
Planned: the game will choose whether to use SpriteUI, as a plugin rendered on the GPU. This is not available yet.)H",
R"H(# O que e o SpriteUI
O SpriteUI e a biblioteca de interface da engine: botoes, caixas de selecao, deslizantes, janelas e texto. Seu codigo cria os elementos, le os eventos deles e envia o quadro para o renderizador. Hoje o editor desenha a interface pelo renderizador SDL (na GPU quando ha driver). Desenhar a interface no jogo pelo Diligent, no mesmo quadro da cena 3D, esta planejado e ainda nao esta pronto.
# Passo 1 - Ative
Compile com a opcao TOOL_WITH_SPRITEUI=ON (ja vem ligada no build do editor). No seu codigo, inclua os cabecalhos que usar, como no exemplo abaixo.
# Passo 2 - Crie os elementos e posicione
Cada elemento tem uma caixa (border): posicao e tamanho em pixels logicos. Defina uma vez, ou atualize quando a janela mudar de tamanho.
# Passo 3 - Leia os eventos
A cada quadro, passe os eventos do ponteiro (ou da tecla) para o elemento. Ele devolve o que aconteceu: clicked, pressStarted, pressEnded. Quando algo acontece, emita um evento no barramento da engine; todo codigo que assinou aquele numero recebe o aviso.
# Passo 4 - Desenhe a cada quadro
Monte o quadro com o RenderExtractor e envie ao backend. Hoje o editor usa o renderizador SDL (GPU quando ha driver); o desenho da UI no jogo pelo Diligent esta planejado e ainda nao esta pronto.
# Exemplo completo
```
// Exemplo: um botao na tela. O clique dispara um evento do engine; o botao sai como FramePacket para o backend.
#include "SpriteUi/Elements/Button.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "tool/events/events.hpp"

#include <cstdint>

namespace Elm = ToolEngine::SpriteUi::Elements;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace SU = ToolEngine::SpriteUi;

constexpr tool::EventId kEventStart = 1;   // numero unico do evento (o mesmo usado em subscribe)

struct StartMenu {
  Elm::Button startButton;
  Elm::ButtonStyle style;
  SR::RenderExtractor extractor;
  std::uint64_t frame = 0;

  StartMenu() { startButton.border = SU::Rect{SU::Vec2{20.f, 20.f}, SU::Vec2{160.f, 40.f}}; }

  // Chamado pela entrada (mouse ou teclado) a cada evento de ponteiro.
  void onPointer(Elm::PointerPhase phase, SU::Vec2 p, tool::EventBus& bus, double now) {
    const bool inside = startButton.border.Contains(p);
    const Elm::ButtonEvents ev = startButton.OnPointer(Elm::PointerEvent{phase, p, 0u, inside});
    if (ev.clicked) bus.emit(kEventStart, now);
  }

  // Chamado a cada quadro: vira geometria pronta para o backend (GPU ou CPU).
  SR::FramePacket build() {
    const auto items = Elm::BuildButtonBackground(startButton, style, 0.f, 1);
    return extractor.Build(++frame, items);
  }
};

void wire(tool::EventBus& bus) {
  bus.subscribe(kEventStart, [](const std::any&) { /* abrir o jogo, trocar de cena... */ });
}
```
# Regras que evitam erros
- Numeros de evento devem ser unicos. Use uma constante por evento, como kEventStart.
- Nao desenhe dentro do tratador de evento: trate o evento ali e desenhe em build().
- Rotulo precisa de layout de texto; adicione no proximo passo da sua interface (o exemplo desenha so o fundo).
# Proximos passos
Planejado: o jogo vai escolher se usa o SpriteUI, como plugin desenhado na GPU. Isso ainda nao esta disponivel.)H"},
  };
  return t;
}

} // namespace editor
