// Ajuda, grupo Basics: primeiros passos, roteiro, cena, objetos, problemas comuns e glossario.
#pragma once
#include "help_types.hpp"

namespace editor {

inline std::vector<HelpTopic> helpBasicsTopics() {
  return {
  {"start", "Basics", "Getting started", "Primeiros passos",
R"H(# The basics
ToolEngine is a 3D engine (a program to make games) with an editor. Everything you see is a window that you can drag, dock (snap to a side) or close. The Window menu opens it again.
# The 4 windows you will use most
- Hierarchy: the list of objects in the scene. A scene is one level or screen of your game.
- Scene: where you build. You see and move the objects.
- Inspector: the details of the selected object.
- Game: what the player sees, through the camera.
# Your first playable cube
A new scene already has a ground, a sun light, a camera and a cube.
1. File > New scene... You see the ground and the cube.
2. Click "Cube" in the Hierarchy. The Inspector shows its data.
3. In Transform, change the Y position to 3. The cube goes up.
4. Press Play. The cube falls on the ground, because it has physics (weight and collisions).
5. Press Stop. The cube goes back to where it was.
6. In the Inspector, open Resources > + Add Resource and pick "Tool: Jump". A Tools section appears.
7. Press Play, wait for the cube to land and press Space. The cube jumps.
8. Press Ctrl+S. The scene is saved.
# Advanced
Ctrl+Z undoes and Ctrl+Y redoes. Every window has a "?" button that opens its help page. F1 opens this page.
To import your own files, drag them onto the editor window: models (.glb .gltf .fbx) and sounds (.wav .mp3 .flac .ogg .mka .mkv .webm).)H",
R"H(# O básico
A ToolEngine é uma engine 3D (um programa para fazer jogos) com editor. Tudo o que você vê é uma janela que pode arrastar, encaixar (grudar num lado) ou fechar. O menu Janela (Window) abre de novo.
# As 4 janelas que você mais vai usar
- Hierarquia (Hierarchy): a lista de objetos da cena. Uma cena é uma fase ou tela do jogo.
- Cena (Scene): onde você monta o jogo. Você vê e move os objetos.
- Inspetor (Inspector): os detalhes do objeto selecionado.
- Jogo (Game): o que o jogador vê, pela câmera.
# Seu primeiro cubo jogável
Uma cena nova já vem com chão, sol, câmera e um cubo.
1. Arquivo > Nova cena... Você vê o chão e o cubo.
2. Clique em "Cube" na Hierarquia. O Inspetor mostra os dados dele.
3. Em Transform, mude a posição Y para 3. O cubo sobe.
4. Aperte Tocar (Play). O cubo cai no chão, porque ele tem física (peso e colisão).
5. Aperte Parar (Stop). O cubo volta para onde estava.
6. No Inspetor, abra Resources > + Adicionar recurso e escolha "Tool: Jump". Aparece a seção Tools.
7. Aperte Tocar, espere o cubo pousar e aperte Espaço. O cubo pula.
8. Aperte Ctrl+S. A cena fica salva.
# Avançado
Ctrl+Z desfaz e Ctrl+Y refaz. Cada janela tem um botão "?" que abre a página de ajuda dela. F1 abre esta página.
Para importar os seus arquivos, arraste-os para a janela do editor: modelos (.glb .gltf .fbx) e sons (.wav .mp3 .flac .ogg .mka .mkv .webm).)H"},

  {"learn", "Basics", "Where to start", "Por onde começar",
R"H(Pick your level. The names in quotes are pages of this Help, in the list on the left.
# I never used a game engine
1. Read "Getting started" and make the cube jump.
2. Read "Scene view, gizmos and free navigation" to move around and move objects.
3. Read "Objects, tags and scripts" to know what objects are made of.
4. Read "Physics (Newtoon)" and "Tools (ready-made behaviors)". You can make a simple game without code.
5. If a word is new, open "Glossary". If something goes wrong, open "Common problems and fixes".
# I already used another engine
1. Read "Getting started" quickly.
2. Objects have components added in the Inspector: see "Objects, tags and scripts".
3. Read "Input Map (keyboard and gamepad)", "Materials and shaders" and "Lighting, shadows and post-processing".
4. Scripts are native C++, not C# or Lua: see "Script API (C++)".
5. When your game is ready, read "Export game: build for players".
# I want to write code
1. Read "Write your first script". You need Visual Studio with C++ installed.
2. Keep "Cheat sheet: every command" open, and copy from "Ready recipes".
3. Follow "Tutorial: make an FPS game" and "Tutorial: doors that open with E".
4. For the full form, read "Script API (C++)" and "Scripts: examples (C++)". Engine programmers: "Build a UI with SpriteUI".)H",
R"H(Escolha o seu nível. Os nomes entre aspas são páginas desta Ajuda, na lista à esquerda.
# Nunca usei uma engine
1. Leia "Primeiros passos" e faça o cubo pular.
2. Leia "Janela Scene, gizmos e navegação livre" para andar pela cena e mover objetos.
3. Leia "Objetos, tags e scripts" para saber do que um objeto é feito.
4. Leia "Física (Newtoon)" e "Tools (comportamentos prontos)". Dá para fazer um jogo simples sem código.
5. Se uma palavra for nova, abra "Glossário". Se algo der errado, abra "Problemas comuns e soluções".
# Já usei outra engine
1. Leia "Primeiros passos" rapidamente.
2. Os objetos ganham componentes no Inspetor: veja "Objetos, tags e scripts".
3. Leia "Mapa de botões (teclado e controle)", "Materiais e shaders" e "Iluminação, sombras e pós-processamento".
4. Os scripts são em C++ nativo, não em C# nem Lua: veja "API de script (C++)".
5. Quando o jogo ficar pronto, leia "Exportar jogo: gerar para o jogador".
# Quero escrever código
1. Leia "Escreva seu primeiro script". Você precisa do Visual Studio com C++ instalado.
2. Deixe "Cola: todos os comandos" aberta e copie de "Receitas prontas".
3. Siga "Tutorial: criar um jogo de FPS" e "Tutorial: portas que abrem com E".
4. Para a forma completa, leia "API de script (C++)" e "Scripts: exemplos (C++)". Quem mexe na engine: "Criar uma interface com SpriteUI".)H"},

  {"scene", "Basics", "Scene view, gizmos and free navigation", "Janela Scene, gizmos e navegação livre",
R"H(# The basics
The Scene view is your camera while you build. It does not change what the player sees.
- Click an object: it is selected. A gizmo (arrows or rings on the object) appears.
- Drag a gizmo handle: the object moves.
- Hold the right mouse button and drag: look around.
- Hold the middle button (wheel) and drag: slide the view.
- Turn the wheel: zoom in and out.
- Double-click an object in the Hierarchy: the view goes to it.
# The 3 gizmo modes
Keep the mouse over the Scene view and press:
- W: Move. Drag an arrow to move along one axis.
- E: Rotate. Drag a ring.
- R: Scale (size). Drag the tip of an axis, or the center square to scale everything.
# Advanced
- Q switches the gizmo between world axes and the object's own axes.
- Hold Ctrl while dragging to snap (jump in fixed steps): 0.25 m, 15 degrees, 0.1 of scale. The Magnet button keeps snapping on.
- Look around: with the mouse over the Scene view, hold the left Alt key and move the mouse. Release it and the mouse goes back to normal.
- Free navigation: tap the left Alt key instead (press and release at once). You fly like in a game: mouse looks, W A S D move, Q and E go down and up, Shift is faster, the wheel changes the speed. Esc or Alt leaves.
- The "Selection" button in the bar changes how the selected object is marked: Outline, Box or Nothing.
- Click an axis of the small compass in the corner to look straight along it.
- Right-click an object in the Scene view for its menu.
- Ctrl+Z undoes. Ctrl+Y or Ctrl+Shift+Z redoes.)H",
R"H(# O básico
A janela Cena (Scene) é a sua câmera de montagem. Ela não muda o que o jogador vê.
- Clique num objeto: ele fica selecionado. Aparece o gizmo (setas ou anéis sobre o objeto).
- Arraste uma alça do gizmo: o objeto se mexe.
- Segure o botão direito e arraste: olhar em volta.
- Segure o botão do meio (a roda) e arraste: deslizar a visão.
- Gire a roda: aproximar e afastar.
- Clique duas vezes num objeto na Hierarquia: a visão vai até ele.
# Os 3 modos do gizmo
Deixe o mouse sobre a janela Cena e aperte:
- W: Mover. Arraste uma seta para mover num eixo.
- E: Girar. Arraste um anel.
- R: Escalar (tamanho). Arraste a ponta de um eixo, ou o quadrado central para escalar tudo.
# Avançado
- Q troca o gizmo entre os eixos do mundo e os eixos do próprio objeto.
- Segure Ctrl ao arrastar para encaixar (andar em passos fixos): 0,25 m, 15 graus, 0,1 de escala. O botão Ímã (Magnet) deixa o encaixe sempre ligado.
- Olhar em volta: com o mouse sobre a janela Cena, segure a tecla Alt da esquerda e mova o mouse. Ao soltar, o mouse volta ao normal.
- Navegação livre: dê só um toque na tecla Alt da esquerda (aperte e solte logo). Você voa como num jogo: o mouse olha, W A S D andam, Q e E descem e sobem, Shift acelera, a roda muda a velocidade. Esc ou Alt sai.
- O botão "Seleção" da barra muda como o objeto selecionado é marcado: Contorno, Caixa ou Nada.
- Clique num eixo da bússola no canto para olhar direto por ele.
- Clique com o botão direito num objeto na janela Cena para abrir o menu dele.
- Ctrl+Z desfaz. Ctrl+Y ou Ctrl+Shift+Z refaz.)H"},

  {"objects", "Basics", "Objects, tags and scripts", "Objetos, tags e scripts",
R"H(# The basics
Everything in a scene is an object. An object has a name and a Transform (position, rotation and size). The rest comes from components: parts that you add to it.
1. In the Hierarchy, press "+ Create" and pick Cube, Sphere, Plane, Camera, a light or Audio Source. The new object appears in the list.
2. Select it. The Inspector shows its components.
3. To add a component, open Resources > + Add Resource (physics, tools, camera and others).
4. To remove one, use Resources > - Remove Resource.
Rename with F2 or right-click > Rename. To delete, press the Delete key, use the Delete button or right-click > Delete.
# Tags
A tag is a label that groups objects, for example "enemy". The built-in tags are Principal (the active game camera), player and enemy. They cannot be renamed. You can link your own tag to one of them in Settings > Project (for example "jogador" -> "player").
# Scripts
A script is code that gives an object its own behavior. It is optional. In the Inspector, section ToolObject Script, press "Add Script". "Edit script" opens the Script window. "Edit external" opens your code editor. Scripts run only while the game is playing. Without code, use the Tools.
# Advanced
- Every scene has one Entity Manager object. It cannot be deleted or duplicated. Its script is Scripts/EntityManagerScript.tool.cpp in the project folder.
- Mesh (the shape of an object) can be edited: Window > Edit Mesh. There, "Tris to Quads" (Alt+J) joins pairs of triangles into four-sided faces, which Loop Cut needs.)H",
R"H(# O básico
Tudo na cena é um objeto. Um objeto tem um nome e um Transform (posição, rotação e tamanho). O resto vem dos componentes: peças que você coloca nele.
1. Na Hierarquia, aperte "+ Criar" e escolha Cubo, Esfera, Plano, Câmera, uma luz ou Fonte de áudio. O objeto novo aparece na lista.
2. Selecione o objeto. O Inspetor mostra os componentes dele.
3. Para colocar um componente, abra Resources > + Adicionar recurso (física, tools, câmera e outros).
4. Para tirar, use Resources > - Remove Resource.
Renomeie com F2 ou botão direito > Renomear. Para apagar, aperte a tecla Delete, use o botão Apagar ou botão direito > Apagar.
# Tags
Uma tag é uma etiqueta que agrupa objetos, por exemplo "enemy". As tags prontas são Principal (a câmera ativa do jogo), player e enemy. Elas não podem ser renomeadas. Você pode ligar uma tag sua a uma delas em Configurações > Projeto (por exemplo "jogador" -> "player").
# Scripts
Um script é um código que dá um comportamento próprio ao objeto. Ele é opcional. No Inspetor, seção ToolObject Script, aperte "Adicionar Script". "Editar script" abre a janela de Script. "Editar externo" abre o seu editor de código. Os scripts só rodam enquanto o jogo está tocando. Sem código, use os Tools.
# Avançado
- Toda cena tem um objeto Entity Manager. Ele não pode ser apagado nem duplicado. O script dele é Scripts/EntityManagerScript.tool.cpp, na pasta do projeto.
- A malha (a forma do objeto) pode ser editada: Janela > Editar malha. Lá, "Tris to Quads" (Alt+J) junta pares de triângulos em faces de quatro lados, que o Loop Cut precisa.)H"},

  {"help_fix", "Basics", "Common problems and fixes", "Problemas comuns e soluções",
R"H(First step for any problem: open Window > Console and read the red and yellow lines.
# The Game view is black or empty
- Check that a camera has "Principal" ticked in the Inspector.
- Add a light: + Create > Global Light.
- If only the 3D picture is wrong: Settings > Graphics API > CPU.
# The object falls through the ground
- The ground needs physics: + Add Resource > Physics body, with Body = Static.
- Check that Settings > Physics > Physics enabled is on.
- Small and fast object: tick CCD on it.
- Tick "View collision shape" to see where the collision really is.
# The object does not fall or move
- Press Play. Physics, Tools and scripts only run during Play.
- To fall, Body must be Dynamic.
# The script does not work
- The computer needs Visual Studio with C++: scripts are compiled (turned into a program) there.
- Code TOOL-S001 means it does not compile. The message has the line and column.
- Console > Check scripts verifies all scripts of the scene.
- Object names must be exact: "Alvo" is not "alvo".
- Scripts read all the common keys: letters, numbers, F1 to F12, arrows, Space, Enter, the keypad (Kp0 to Kp9) and the mouse (Mouse0 left, Mouse1 middle, Mouse2 right). A wrong name shows TOOL-S004 with the full list.
# There is no sound
- Sounds play during Play. Check "Sound file", "Play on start" and "Volume" in the Audio Source.
- With "3D sound", you may be too far from it: beyond "Max distance" it is silent. The Inspector shows it in red. The distance counts from the camera with Sound Ear. From a script: self.sound.play(), self.sound.stop() or self.sound.playFile("Assets/shot.wav"). In the Narrative: the audio block, or the actions sound_play and sound_stop.
- Check that no channel is muted in Settings > Sound.
# The game is slow
- Open Window > Profiler to see what takes the time.
- Pick a lower preset in Settings > Quality.
- Turn off ray tracing, reduce point light shadows and reduce the render scale.
# No global illumination (bounced light)
It needs Direct3D 12 or Vulkan. With OpenGL or CPU the scene keeps a flat ambient light.
# Other surprises
- The screen split in two: two cameras have "Principal". Untick one.
- My changes disappeared: changes made during Play are undone by Stop.
- The Delete key does nothing: click the object in the Hierarchy first, or keep the mouse over the Scene image. It does not work in Play or while editing a mesh.
- In the Mesh Editor, Hide, Unhide, Isolate, UV Checker and the 3D Cursor pivot have no effect yet.
- Export fails: fill in File > Editor info. See "Export game: build for players".)H",
R"H(Primeiro passo para qualquer problema: abra Janela > Console e leia as linhas vermelhas e amarelas.
# A janela Jogo está preta ou vazia
- Confira se uma câmera está com "Principal" marcado no Inspetor.
- Coloque uma luz: + Criar > Luz Global.
- Se só a imagem 3D está errada: Configurações > API gráfica > CPU.
# O objeto atravessa o chão
- O chão precisa de física: + Adicionar recurso > Corpo físico, com Corpo = Estático.
- Confira se Configurações > Física > Física ativada está ligada.
- Objeto pequeno e rápido: marque CCD nele.
- Marque "Ver collision shape" para ver onde a colisão realmente está.
# O objeto não cai nem se mexe
- Aperte Tocar (Play). Física, Tools e scripts só rodam durante o jogo.
- Para cair, o Corpo tem de ser Dinâmico.
# O script não funciona
- O computador precisa do Visual Studio com C++: é nele que o script é compilado (virado em programa).
- O código TOOL-S001 quer dizer que não compila. A mensagem traz a linha e a coluna.
- Console > Verificar scripts confere todos os scripts da cena.
- Os nomes dos objetos têm de ser exatos: "Alvo" não é "alvo".
- Os scripts leem todas as teclas comuns: letras, números, F1 a F12, setas, Space, Enter, teclado numérico (Kp0 a Kp9) e mouse (Mouse0 esquerdo, Mouse1 meio, Mouse2 direito). Nome errado mostra TOOL-S004 com a lista inteira.
# Não sai som
- O som toca durante o jogo. Confira "Arquivo de som", "Tocar ao iniciar" e "Volume" na fonte de áudio.
- Com "Som 3D", você pode estar longe demais dela: além da "Distância máxima" ela fica muda, e o Inspetor avisa em vermelho. A distância conta da câmera com Sound Ear. Por script: self.sound.play(), self.sound.stop() ou self.sound.playFile("Assets/tiro.wav"). No Narrative: o bloco audio, ou as ações sound_play e sound_stop.
- Confira se nenhum canal está mudo em Configurações > Sound.
# O jogo está lento
- Abra Janela > Profiler para ver o que gasta o tempo.
- Escolha um preset mais baixo em Configurações > Qualidade.
- Desligue o ray tracing, reduza as sombras de luzes pontuais e a escala de render.
# Sem iluminação global (luz rebatida)
Ela precisa de Direct3D 12 ou Vulkan. Com OpenGL ou CPU a cena fica com uma luz ambiente uniforme.
# Outras surpresas
- A tela dividiu em duas: duas câmeras estão com "Principal". Desmarque uma.
- Minhas mudanças sumiram: o que você muda durante o jogo é desfeito ao parar.
- A tecla Delete não faz nada: antes, clique no objeto na Hierarquia ou deixe o mouse sobre a imagem da Cena. Ela não vale no Play nem ao editar uma malha.
- No Editor de malha, Hide, Unhide, Isolate, UV Checker e o pivô Cursor 3D ainda não têm efeito.
- A exportação falha: preencha Arquivo > Editor info. Veja "Exportar jogo: gerar para o jogador".)H"},

  {"glossary", "Basics", "Glossary", "Glossário",
R"H(# Building blocks
- Engine: the program that runs the game and gives you the tools to make it.
- Editor: the windows where you build the game.
- Project: the folder with all files of your game.
- Scene: one level or screen of the game.
- Object: anything inside a scene.
- Component: a part added to an object that gives it something (physics, light, sound).
- Transform: the position, rotation and size of an object.
- Asset: a project file, such as a model, image, sound or script.
- Tag: a label that groups objects.
# Looks
- Mesh: the 3D shape, made of points and faces.
- Material: how a surface looks (color, shine, texture).
- Texture: an image painted on a surface.
- Shader: a small program for the graphics card that decides the color of each pixel.
- Camera: the eye of the player. "Principal" marks the active one.
- Light: what makes objects visible. The Global Light is the sun.
- Shadow: the dark area where light does not arrive.
- Global illumination: light that bounces from one surface to another.
- Sprite: a flat image used as an object, common in 2D games.
- Canvas: the layer of buttons, texts and bars over the game.
# Behavior
- Script: code (C++) that controls an object.
- Tool: a ready behavior that needs no code, such as Jump or Move.
- Event: a message sent to an object, such as "open".
- Physics: weight, falling and collisions.
- Body: the physics kind: Static (never moves), Dynamic (falls and is pushed) or Kinematic (you move it).
- Collider: the invisible shape used for collisions.
- Trigger: a collider that only detects, without pushing.
- Input Map: the table that says which key or button does each action.
- Action: what the player wants to do, such as jump. A key, a gamepad button or a button on the screen can do the same action.
# Performance and delivery
- Frame: one picture of the game.
- FPS: frames per second. More is smoother.
- GPU: the graphics card. CPU: the main processor.
- Graphics API: the way the engine talks to the GPU (Vulkan, Direct3D, OpenGL).
- Console: the window with messages and errors.
- Export: making a copy of the game that runs without the editor.)H",
R"H(# Peças básicas
- Engine: o programa que roda o jogo e dá as ferramentas para criá-lo.
- Editor: as janelas onde você monta o jogo.
- Projeto: a pasta com todos os arquivos do seu jogo.
- Cena: uma fase ou tela do jogo.
- Objeto: qualquer coisa dentro da cena.
- Componente: uma peça colocada num objeto que dá algo a ele (física, luz, som).
- Transform: a posição, a rotação e o tamanho de um objeto.
- Asset: um arquivo do projeto, como modelo, imagem, som ou script.
- Tag: uma etiqueta que agrupa objetos.
# Aparência
- Malha: a forma 3D, feita de pontos e faces.
- Material: como é a superfície (cor, brilho, textura).
- Textura: uma imagem pintada sobre a superfície.
- Shader: um programinha da placa de vídeo que decide a cor de cada pixel.
- Câmera: o olho do jogador. "Principal" marca a ativa.
- Luz: o que faz os objetos aparecerem. A Luz Global é o sol.
- Sombra: a área escura onde a luz não chega.
- Iluminação global: a luz que rebate de uma superfície em outra.
- Sprite: uma imagem plana usada como objeto, comum em jogos 2D.
- Canvas: a camada de botões, textos e barras por cima do jogo.
# Comportamento
- Script: um código (C++) que controla um objeto.
- Tool: um comportamento pronto que não precisa de código, como pular ou andar.
- Evento: um recado enviado a um objeto, como "abrir".
- Física: peso, queda e colisões.
- Corpo: o tipo de física: Estático (nunca se move), Dinâmico (cai e é empurrado) ou Cinemático (você o move).
- Colisor (collider): a forma invisível usada nas colisões.
- Gatilho (trigger): um colisor que só detecta, sem empurrar.
- Mapa de botões (Input Map): a tabela que diz qual tecla ou botão faz cada ação.
- Ação: o que o jogador quer fazer, como pular. Uma tecla, um botão do controle ou um botão na tela podem fazer a mesma ação.
# Desempenho e entrega
- Quadro (frame): uma imagem do jogo.
- FPS: quadros por segundo. Quanto mais, mais suave.
- GPU: a placa de vídeo. CPU: o processador principal.
- API gráfica: o jeito de a engine falar com a GPU (Vulkan, Direct3D, OpenGL).
- Console: a janela com mensagens e erros.
- Exportar: gerar uma cópia do jogo que roda sem o editor.)H"},
  };
}

}  // namespace editor
