// Ajuda, grupo Windows: uma pagina por janela do editor.
#pragma once
#include "help_types.hpp"

namespace editor {

inline std::vector<HelpTopic> helpWindowTopics() {
  return {
  {"narrative", "Windows", "Narrative Controller", "Narrative Controller",
R"H(# The basics
Visual scripting: you build logic with blocks (nodes) instead of code.
1. Right-click the empty graph and pick a node.
2. Drag from the output pin of one node to the input pin of another. A line links them.
3. Press Save. The graph is saved in a .json file and runs during Play.
Triggers react to events, for example the click of a Canvas button.
# Actions and targets
Many actions use Target|value (with a dot for decimals, like 1.5).
You can pick an object by name, or by its number with #N or id:N (for example #12). #N and id:N use the object number and win over an object with the same name.
- setPos: moves to an exact place. Ex: Player|0, 2.5, 0
- setRot: sets rotation in degrees. Ex: Door|0, 90, 0
- setScale: sets size. Ex: Box|2, 2, 2
- move: adds to the current position. Ex: Platform|0, 0.5, 0
- getParam: reads active, pos.x/y/z, rot.x/y/z or scale.x/y/z into a variable. Ex: Player|pos.x|playerX
  In generated code, getParam reads the value from the start of the frame, before changes requested in the same frame.
- select: picks the object in the editor only (does nothing in the exported game). Ex: #12
- ui_show / ui_hide: shows or hides a Canvas. Ex: HUD
- particles_on / particles_off: starts or stops particles. Ex: Sparks
- sound_play / sound_stop: plays or stops the Audio Source of an object. Ex: Radio
- scene_load / scene_change: prepares a scene, or goes to it. Ex: Cave|miniScene=Jump|fade=black
# Advanced
Right-click a cable to remove it. Variables on the left belong to the whole scene. "Quick test" fires an event by hand.)H",
R"H(# O básico
Programação visual: você monta a lógica com blocos (nós) em vez de código.
1. Botão direito no grafo vazio e escolha um nó.
2. Arraste do pino de saída de um nó até o pino de entrada de outro. Uma linha liga os dois.
3. Aperte Save. O grafo vai para um arquivo .json e roda durante o jogo.
Os gatilhos reagem a eventos, por exemplo o clique num botão do Canvas.
# Ações e alvos
Várias ações usam Alvo|valor (com ponto no decimal, como 1.5).
Você escolhe um objeto pelo nome, ou pelo número com #N ou id:N (por exemplo #12). #N e id:N usam o número do objeto e vencem um nome igual.
- setPos: coloca em um lugar exato. Ex: Player|0, 2.5, 0
- setRot: gira em graus. Ex: Door|0, 90, 0
- setScale: muda o tamanho. Ex: Box|2, 2, 2
- move: soma na posição atual. Ex: Platform|0, 0.5, 0
- getParam: lê active, pos.x/y/z, rot.x/y/z ou scale.x/y/z para uma variável. Ex: Player|pos.x|playerX
  No código gerado, getParam lê o valor do começo do quadro, antes das mudanças pedidas no mesmo quadro.
- select: seleciona o objeto só no editor (não faz nada no jogo exportado). Ex: #12
- ui_show / ui_hide: mostra ou esconde um Canvas. Ex: HUD
- particles_on / particles_off: liga ou desliga partículas. Ex: Sparks
- sound_play / sound_stop: toca ou para a fonte de som de um objeto. Ex: Radio
- scene_load / scene_change: prepara uma cena, ou vai para ela. Ex: Caverna|miniScene=Pulo|fade=black
# Avançado
Botão direito num cabo o remove. As variáveis à esquerda valem para a cena inteira. "Quick test" dispara um evento à mão.)H"},

  {"shadergraph", "Windows", "Shader Nodes", "Shader Nodes",
R"H(# The basics
Make a look for a material by linking blocks. A shader is the program that paints each pixel.
1. Press New. You get the "Material Output" node.
2. Add nodes (color, texture, noise, motion) from the list. Use the search box.
3. Drag from a node's right pin to a left pin of another. The preview sphere changes live.
4. Press Save.
# Advanced
- Material Output takes Albedo (color), Emissive, Roughness, Metallic, Opacity and Normal. Unlinked inputs have a value field.
- Parameters (left) are named values that can be edited.
- HLSL and GLSL write code files next to the graph, if it has no errors.
- To use it on a material: see "Materials and shaders".)H",
R"H(# O básico
Crie a aparência de um material ligando blocos. Um shader é o programa que pinta cada pixel.
1. Aperte New. Aparece o nó "Material Output".
2. Adicione nós (cor, textura, ruído, movimento) pela lista. Use a busca.
3. Arraste do pino direito de um nó até um pino esquerdo de outro. A esfera de prévia muda na hora.
4. Aperte Save.
# Avançado
- A saída do material recebe Albedo (cor), Emissive, Roughness, Metallic, Opacity e Normal. Entradas soltas têm um campo de valor.
- Os Parameters (à esquerda) são valores com nome que podem ser editados.
- HLSL e GLSL gravam arquivos de código ao lado do grafo, se ele não tiver erros.
- Para usar num material: veja "Materiais e shaders".)H"},

  {"fluid", "Windows", "Fluid Mechanics", "Fluid Mechanics",
R"H(# The basics
A test window for liquids made of particles.
1. Press Play in this window. Particles come out of the emitters and flow together.
2. Press Pause to freeze, or Step to advance a little at a time.
3. Change rate, life, speed and spread of each emitter.
The top view shows the collision box. Blue particles are slow and orange ones are fast.)H",
R"H(# O básico
Uma janela de teste para líquidos feitos de partículas.
1. Aperte Play nesta janela. Partículas saem dos emissores e se movem juntas.
2. Aperte Pause para congelar, ou Step para avançar aos poucos.
3. Ajuste taxa, vida, velocidade e espalhamento de cada emissor.
A visão de cima mostra a caixa de colisão. Partículas azuis são lentas e laranjas são rápidas.)H"},

  {"sss", "Windows", "Subsurface Prismatic", "Subsurface Prismatic",
R"H(# The basics
Changes how light spreads on soft surfaces such as skin or wax (subsurface scattering), in a stylized way.
1. Turn it on with the Enabled button.
2. Drag the handles up or down to brighten or darken the shadow, neutral and highlight tones.
Reset goes back to the default. Off = normal lighting.
# Advanced
The RGB fields set exact colors. "wrap" says how far light passes into the dark side and "strength" mixes the effect (0 to 1).)H",
R"H(# O básico
Muda como a luz se espalha em superfícies macias como pele ou cera (subsurface scattering), de um jeito estilizado.
1. Ligue no botão Enabled.
2. Arraste as alças para cima ou para baixo para clarear ou escurecer os tons de sombra, neutro e brilho.
Reset volta ao padrão. Desligado = luz comum.
# Avançado
Os campos RGB definem a cor exata. "wrap" diz quanto a luz passa para o lado escuro e "strength" mistura o efeito (0 a 1).)H"},

  {"profiler", "Windows", "Profiler and graphics settings", "Profiler e configurações gráficas",
R"H(# The basics
The Profiler shows where the time of each frame goes. Open it in Window > Profiler.
- FPS: frames per second. Higher is better.
- Frame time: milliseconds for one frame. Lower is better.
- 1% low: how bad the slowest moments are.
# If the game is slow
1. Settings > Quality: pick a lower preset.
2. Settings > Graphics API: check that a graphics card option (Vulkan or Direct3D 12) is chosen, not CPU.
3. Lower the render scale (the image is drawn smaller and enlarged).
# Advanced
It also shows the time of each part (events, update, panels, scene, game, effects, interface, present), memory, draw counts and physics (bodies, awake, pairs, contacts). Settings > Graphics API has the FPS limit, VSync and graphics card information. If the card reports errors for several frames, the editor goes back to CPU by itself.)H",
R"H(# O básico
O Profiler mostra onde vai o tempo de cada quadro. Abra em Janela > Profiler.
- FPS: quadros por segundo. Quanto mais, melhor.
- Tempo de quadro: milissegundos de um quadro. Quanto menos, melhor.
- 1% low: o quão ruins são os momentos mais lentos.
# Se o jogo estiver lento
1. Configurações > Qualidade: escolha um preset mais baixo.
2. Configurações > API gráfica: confira se está numa opção da placa de vídeo (Vulkan ou Direct3D 12), não na CPU.
3. Diminua a escala de render (a imagem é desenhada menor e ampliada).
# Avançado
Ele mostra também o tempo de cada parte (eventos, update, painéis, cena, jogo, efeitos, interface, present), memória, contagem de desenhos e física (corpos, acordados, pares, contatos). Configurações > API gráfica tem o limite de FPS, o VSync e os dados da placa. Se a placa der erro por vários quadros, o editor volta sozinho para a CPU.)H"},

  {"console", "Windows", "Console: messages, filter and command line", "Console: mensagens, filtro e linha de comando",
R"H(# The basics
The Console shows messages and errors of the editor and of your game.
- Info, Warnings and Errors show or hide each kind.
- The filter box searches by text or object name.
- Click a line with [object name] to select that object.
- Clear empties the list. Copy copies what is visible. Auto-scroll follows the last message.
- Check scripts verifies all scripts of the scene.
# Advanced: commands
Type at the bottom and press Enter. "help" lists all commands and "help <command>" explains one. Examples: scene.list, obj.info, settings.get, settings.set, play, stop, profiler.stats, perf.bench. The command "wait <frames>" delays the next commands. "test ecs: 10000" creates many moving objects without physics, and "test ecsf: 10000" many falling spheres.)H",
R"H(# O básico
O Console mostra mensagens e erros do editor e do seu jogo.
- Info, Warnings e Errors mostram ou escondem cada tipo.
- A caixa de filtro procura por texto ou nome de objeto.
- Clique numa linha com [nome do objeto] para selecionar o objeto.
- Limpar esvazia a lista. Copiar copia o que aparece. Rolagem automática acompanha a última mensagem.
- Verificar scripts confere todos os scripts da cena.
# Avançado: comandos
Digite embaixo e aperte Enter. "help" lista todos os comandos e "help <comando>" explica um. Exemplos: scene.list, obj.info, settings.get, settings.set, play, stop, profiler.stats, perf.bench. O comando "wait <quadros>" atrasa os próximos comandos. "test ecs: 10000" cria muitos objetos que se movem sem física, e "test ecsf: 10000" muitas esferas caindo.)H"},

  {"hierarchy", "Windows", "Hierarchy: list of objects", "Hierarchy: lista de objetos",
R"H(# The basics
The list of everything in the scene.
- Click: select the object. The Inspector and the Scene view follow.
- "+ Create": adds an object.
- Duplicate copies the selected one. Delete removes it.
- Double-click: the Scene view goes to the object.
- Eye: hides or shows it. Lock: stops you from editing it by accident (scripts can still change it). Locking a parent locks everything inside it.
- Icon: click it to keep the object collapsed (the name and the icon border turn yellow). Click again to release it.
# Search
Type in the field above the list. Part of a name finds objects; the icon name filters by type.
- tri: lights. quad: Canvas. ring: cameras. circle: objects. diamond: audio. dots: particles.
- mesh: has a mesh. script: has a script.
- tri bar: lights with "bar" in the name. "tri" with quotes: always a name.
- help: writes the rules in the Console. Esc or the X clears.
# Layers (optional)
Layers split a long list into tabs on the left side. Every object stays in the same scene.
1. Right-click the list > "Show layers bar".
2. Click "+". Pick the ready-made set (Environment, Characters, Efx, Hud) or an empty layer.
3. Drag an object onto a tab. Its children go with it.
4. Click a tab: the list shows only that layer, and new objects are born in it. "All" shows everything.
- Right-click a tab to rename or delete it. Deleting a layer keeps its objects: they go back to Default.
- Right-click the list > "Organize objects" puts each object in the layer that fits its type.
- "Layers" in the floating bar of the Scene fades everything outside the open tab. The game never changes.
- These are not the render layers, which choose what each camera draws.
# Advanced
- F2 renames. Right-click has Focus, Edit individual, Rename, Duplicate, Delete, Hide / Show and Lock / Unlock.
- Drag an object onto another to make it a child: it moves together with the parent.)H",
R"H(# O básico
A lista de tudo que existe na cena.
- Clique: seleciona o objeto. O Inspetor e a janela Cena acompanham.
- "+ Criar": adiciona um objeto.
- Duplicar copia o selecionado. Apagar remove.
- Clique duplo: a janela Cena vai até o objeto.
- Olho: esconde ou mostra. Cadeado: impede editar sem querer (os scripts ainda podem mudar). Trancar o pai tranca tudo o que está dentro dele.
- Ícone: clique nele para o objeto ficar recolhido (o nome e a borda do ícone ficam amarelos). Clique de novo para soltar.
# Busca
Escreva no campo acima da lista. Parte do nome acha objetos; o nome do ícone filtra por tipo.
- tri: luzes. quad: Canvas. ring: câmeras. circle: objetos. diamond: áudio. dots: partículas.
- mesh: tem malha. script: tem script.
- tri bar: luzes com "bar" no nome. "tri" entre aspas: sempre nome.
- help: escreve as regras no Console. Esc ou o X limpa.
# Camadas (opcional)
As camadas dividem uma lista grande em abas, no lado esquerdo. Todos os objetos continuam na mesma cena.
1. Botão direito na lista > "Mostrar barra de camadas".
2. Clique no "+". Escolha o conjunto pronto (Environment, Characters, Efx, Hud) ou uma camada vazia.
3. Arraste um objeto para uma aba. Os filhos vão junto.
4. Clique numa aba: a lista mostra só aquela camada, e objeto novo nasce nela. "All" mostra tudo.
- Botão direito na aba renomeia ou apaga. Apagar a camada não apaga os objetos: eles voltam para Default.
- Clique com o botão direito na lista > "Organizar objetos" põe cada objeto na camada que combina com o tipo dele.
- "Camadas", na barra flutuante da Cena, apaga um pouco tudo o que está fora da aba aberta. O jogo nunca muda.
- Não são as camadas de render, que escolhem o que cada câmera desenha.
# Avançado
- F2 renomeia. O botão direito tem Focar, Edit individual, Renomear, Duplicar, Apagar, Hide / Show e Lock / Unlock.
- Arraste um objeto sobre outro para virar filho: ele passa a se mover junto com o pai.)H"},

  {"game", "Windows", "Game view: what the player sees", "Janela Game: o que o jogador vê",
R"H(# The basics
Shows the scene as the player will see it, through the camera marked "Principal".
1. Press Play. The game starts here.
2. Press Stop to end it. Everything goes back to how it was before Play.
The interface of the game (Canvas) appears on top.
On a touch screen, up to 10 fingers work here at the same time. In the other windows, only one finger, as if it were the mouse.
# Screen shape
The button with "Free", "16:9", "16:10" or "9:16" in the bar changes the shape of the game screen. Each click goes to the next one.
- 16:9 and 16:10 are computer screens. 9:16 is a phone held upright.
- "Free" follows the window.
- The same choice is in Settings > Project > Screen shape. It is saved in the project, so the exported game opens with it.
- For 4K, choose "3840 x 2160 (4K)" in Game resolution. It has four times the pixels of Full HD, so it is much heavier.
- Changing the shape does not rearrange the Canvas: check your texts and buttons in each shape.
# Advanced
Local multiplayer: keep one main camera and turn on "Split screen (another player)" in the cameras of the other players (2 to 4). Choose how the screen is divided in the main camera or in Settings. Pause freezes the game.)H",
R"H(# O básico
Mostra a cena como o jogador vai ver, pela câmera marcada como "Principal".
1. Aperte Tocar (Play). O jogo começa aqui.
2. Aperte Parar para encerrar. Tudo volta a como estava antes.
A interface do jogo (Canvas) aparece por cima.
Em tela de toque, até 10 dedos valem aqui ao mesmo tempo. Nas outras janelas, só um dedo, como se fosse o mouse.
# Formato da tela
O botão com "Livre", "16:9", "16:10" ou "9:16" na barra muda o formato da tela do jogo. Cada clique passa ao próximo.
- 16:9 e 16:10 são telas de computador. 9:16 é um celular em pé.
- "Livre" acompanha a janela.
- A mesma escolha está em Configurações > Projeto > Formato da tela. Ela fica salva no projeto, então o jogo exportado abre com ela.
- Para 4K, escolha "3840 x 2160 (4K)" em Resolução do jogo. São quatro vezes mais pixels que Full HD, então pesa bem mais.
- Mudar o formato não reorganiza o Canvas: confira textos e botões em cada formato.
# Avançado
Com duas câmeras "Principal", a tela se divide em duas. A direção da divisão fica em Configurações > Projeto. Pausar congela o jogo.)H"},

  {"assets", "Windows", "Assets: project files", "Assets: arquivos do projeto",
R"H(# The basics
Assets is the project folder: models, images, sounds, scripts and materials.
1. To bring a file in, drag it onto the editor window or press "Import...". It shows up in the list.
2. To use it, pick it in the Inspector (Model file, Texture, Sound file) or drag it onto the field.
# Advanced
- Buttons: New folder, New text file, New material.
- Right-click: Open, Rename, Duplicate, Copy path, Delete. Delete cannot be undone.
- Scripts are in Assets/Scripts.)H",
R"H(# O básico
Assets é a pasta do projeto: modelos, imagens, sons, scripts e materiais.
1. Para trazer um arquivo, arraste-o para a janela do editor ou aperte "Importar...". Ele aparece na lista.
2. Para usar, escolha no Inspetor (Model file, Texture, Arquivo de som) ou arraste para o campo.
# Avançado
- Botões: Nova pasta, Novo arquivo de texto, New material.
- Botão direito: Open, Rename, Duplicate, Copy path, Delete. Apagar não pode ser desfeito.
- Os scripts ficam em Assets/Scripts.)H"},

  {"scenes", "Windows", "Scenes: list and switching", "Cenas: lista e troca",
R"H(# The basics
Lists the scenes (levels or screens) of the project. The one marked (open) is being edited.
- New creates a scene. Open (or double-click) switches to the selected one.
- Rename and Delete change the selected scene. Delete cannot be undone.
- Ctrl+S saves the current scene. Switching scenes also saves the current one first.
# Advanced
Each scene can have its own settings file (the gear next to the name).)H",
R"H(# O básico
Lista as cenas (fases ou telas) do projeto. A marcada como (open) é a que está sendo editada.
- Novo cria uma cena. Abrir (ou clique duplo) troca para a selecionada.
- Renomear e Apagar mudam a cena selecionada. Apagar não pode ser desfeito.
- Ctrl+S salva a cena atual. Trocar de cena também salva a atual antes.
# Avançado
Cada cena pode ter o próprio arquivo de ajustes (a engrenagem ao lado do nome).)H"},

  {"export", "Windows", "Export game: build for players", "Exportar jogo: gerar para o jogador",
R"H(# The basics
Makes a folder with your game that runs without the editor.
1. File > Editor info... Fill in Product name, Creator, Studio, Country, Version and Description.
2. File > Export game...
3. Choose the Target platform. Today the editor exports to the system it runs on; Android, Web and UWP are not available.
4. Press "Export game". The window freezes for a while on big projects.
5. Open the "Export" folder next to the editor. On Windows, double-click Play.bat.
# Important limits
- If the game has scripts, the player's computer also needs Visual Studio with C++, because the scripts are compiled there.
- There is no field to choose the first scene.
# Advanced
The Data/Project folder of the export keeps the game files as plain text. Errors are listed in the Console. Exporting again replaces the previous folder.)H",
R"H(# O básico
Cria uma pasta com o seu jogo, que roda sem o editor.
1. Arquivo > Editor info... Preencha nome do produto, criador, estúdio, país, versão e descrição.
2. Arquivo > Exportar jogo...
3. Escolha a plataforma de destino. Hoje o editor exporta para o sistema em que está rodando; Android, Web e UWP não estão disponíveis.
4. Aperte "Exportar jogo". A janela trava por um tempo em projetos grandes.
5. Abra a pasta "Export" ao lado do editor. No Windows, clique duas vezes em Play.bat.
# Limites importantes
- Se o jogo tem scripts, o computador do jogador também precisa do Visual Studio com C++, porque os scripts são compilados lá.
- Não há campo para escolher a primeira cena.
# Avançado
A pasta Data/Project da exportação guarda os arquivos do jogo em texto. Os erros aparecem no Console. Exportar de novo substitui a pasta anterior.)H"},

  {"script", "Windows", "Script editor: write the code of an object", "Editor de script: escrever o código de um objeto",
R"H(# The basics
Where you write the C++ code of an object.
1. Select an object with a script and press "Edit script" in the Inspector.
2. Type. Ctrl+Space completes what you are writing.
3. Press Ctrl+S to save. Errors show with their line.
4. Press Play to test. Scripts only run during Play.
# Advanced
"Snippets" inserts ready examples. During Play, "Reload scripts" in the Inspector restarts them. Window > Coding lists all code files of the project. See "Script API (C++)".)H",
R"H(# O básico
Onde você escreve o código C++ de um objeto.
1. Selecione um objeto com script e aperte "Editar script" no Inspetor.
2. Digite. Ctrl+Espaço completa o que você está escrevendo.
3. Aperte Ctrl+S para salvar. Os erros aparecem com a linha.
4. Aperte Tocar para testar. Os scripts só rodam durante o jogo.
# Avançado
"Trechos de código" insere exemplos prontos. Durante o jogo, "Recarregar scripts" no Inspetor os reinicia. Janela > Coding lista os arquivos de código do projeto. Veja "API de script (C++)".)H"},

  {"settings", "Windows", "Settings: appearance, graphics, physics and more", "Settings: aparência, gráficos, física e mais",
R"H(# The basics
All options of the editor and of the scene. Open with File > Settings... or the Options menu. Click a section title to open or close it.
- Interface: colors of the windows (palette: Dark blue, Graphite, Light, Night) and interface size.
- Language: English, Portuguese or Spanish.
- Quality: ready presets, from Ultra Low to Ultimate.
- Graphics API: CPU, Vulkan, OpenGL or Direct3D.
# Advanced
Other sections: Raytracing, Light, Shadows, Advanced Light, Post Processing, Optimization And Tools, Physics, Sound, Project (grid, split screen, tags, code editor), Export Settings and Platform Settings. Physics is saved with each scene.)H",
R"H(# O básico
Todas as opções do editor e da cena. Abra por Arquivo > Configurações... ou pelo menu Opções. Clique no título de uma seção para abrir ou fechar.
- Interface: cores das janelas (paleta: Dark blue, Graphite, Light, Night) e tamanho da interface.
- Idioma: inglês, português ou espanhol.
- Qualidade: presets prontos, de Ultra Low a Ultimate.
- API gráfica: CPU, Vulkan, OpenGL ou Direct3D.
# Avançado
Outras seções: Raytracing, Luz, Sombras, Advanced Light, Post Processing, Otimização e ferramentas, Física, Sound, Projeto (grade, tela dividida, tags, editor de código), Export Settings e Platform Settings. A física é salva em cada cena.)H"},

  {"shortcuts", "Windows", "Keyboard shortcuts", "Atalhos de teclado",
R"H(# Everywhere
- F1: this Help.
- Ctrl+S: save the scene.
- Ctrl+Z: undo.
- Ctrl+Y or Ctrl+Shift+Z: redo.
# Scene view (mouse over it)
- W, E, R: move, rotate, scale.
- Q: world or object axes.
- Ctrl while dragging: snap.
- Left Alt, tap: free navigation (Alt or Esc leaves).
- Left Alt, hold: look around with the mouse; release to go back.
# Lists and editors
- F2 in the Hierarchy: rename.
- Ctrl+Space in the Script window: complete.
- Alt+J in the Mesh Editor: Tris to Quads.)H",
R"H(# Em qualquer lugar
- F1: esta Ajuda.
- Ctrl+S: salvar a cena.
- Ctrl+Z: desfazer.
- Ctrl+Y ou Ctrl+Shift+Z: refazer.
# Janela Cena (com o mouse sobre ela)
- W, E, R: mover, girar, escalar.
- Q: eixos do mundo ou do objeto.
- Ctrl ao arrastar: encaixar.
- Alt da esquerda, toque: navegação livre (Alt ou Esc sai).
- Alt da esquerda, segurar: olhar em volta com o mouse; soltar volta ao normal.
# Listas e editores
- F2 na Hierarquia: renomear.
- Ctrl+Espaço na janela de Script: completar.
- Alt+J no Editor de malha: Tris to Quads.)H"},
  };
}

}  // namespace editor
