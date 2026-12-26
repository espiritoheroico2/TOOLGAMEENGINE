// Ajuda, grupo Examples: receitas passo a passo e a API de script.
#pragma once
#include "help_samples.hpp"

namespace editor {

inline std::vector<HelpTopic> helpExampleTopics() {
  return {
  {"ex_jump", "Examples", "Example: make a cube jump", "Exemplo: fazer um cubo pular",
R"H(# With Tools (no code)
1. File > New scene... You get a ground and a cube with physics.
2. Select the Cube. Open Resources > + Add Resource > "Tool: Jump".
3. Set Height (m) to 2.
4. Press Play and press Space (or A on the gamepad). The cube jumps about 2 m. Press Stop.
# Advanced
- Double jump: tick "Allow air jump".
- Another key: change the action "jump" in the Input Map.
- With code: example 36 of "Scripts: examples (C++)".)H",
R"H(# Com Tools (sem código)
1. Arquivo > Nova cena... Vem um chão e um cubo com física.
2. Selecione o Cube. Abra Resources > + Adicionar recurso > "Tool: Jump".
3. Coloque Altura (m) em 2.
4. Aperte Tocar e depois Espaço (ou A no controle). O cubo pula uns 2 m. Aperte Parar.
# Avançado
- Pulo duplo: marque "Permitir pulo no ar".
- Outra tecla: troque a ação "jump" no Mapa de botões.
- Com código: exemplo 36 de "Scripts: exemplos (C++)".)H"},

  {"ex_move", "Examples", "Example: walk with WASD or the stick", "Exemplo: andar com WASD ou analógico",
R"H(# With Tools (no code)
1. Use the Cube of a new scene. In the Physics section, tick X and Z in "Freeze rotation" so it does not tumble.
2. + Add Resource > "Tool: Move". Keep X axis = moveX, Y axis = moveY and Speed = 5.
3. Press Play. W A S D or the left stick move the cube.
# Advanced
- "Camera relative": forward becomes the direction the camera looks.
- "Face direction": the object turns to where it walks.
- With code: example 2 of "Scripts: examples (C++)" reads the keys. To accept the gamepad and touch too, use self.input.axis("moveX") and self.input.axis("moveY").
- On a phone: two Canvas buttons with the events moveX- and moveX+ move the cube.)H",
R"H(# Com Tools (sem código)
1. Use o Cube de uma cena nova. Na seção Física, marque X e Z em "Travar rotação" para ele não tombar.
2. + Adicionar recurso > "Tool: Move". Deixe X axis = moveX, Y axis = moveY e Velocidade = 5.
3. Aperte Tocar. W A S D ou o analógico esquerdo movem o cubo.
# Avançado
- "Relativo à câmera": a frente passa a ser para onde a câmera olha.
- "Virar para a direção": o objeto vira para onde anda.
- Com código: o exemplo 2 de "Scripts: exemplos (C++)" lê as teclas. Para aceitar também controle e toque, use self.input.axis("moveX") e self.input.axis("moveY").
- No celular: dois botões do Canvas com os eventos moveX- e moveX+ movem o cubo.)H"},

  {"ex_camera", "Examples", "Example: camera follows an object", "Exemplo: câmera seguindo um objeto",
R"H(# With Tools (no code)
1. Name your player object "Player" (F2 renames).
2. Select the camera marked "Principal". + Add Resource > "Tool: Follow Target".
3. Target = Player, Offset = (0, 4, 8), Smoothing = 6, tick "Look at target".
4. Press Play. The camera follows the player.
# Advanced
- View from the top: Offset = (0, 12, 0.1) with "Look at target".
- Smoothing 0 glues the camera. Higher values follow faster, lower values follow more lazily.
- With code: examples 3 and 4 of "Scripts: examples (C++)".)H",
R"H(# Com Tools (sem código)
1. Dê o nome "Player" ao objeto do jogador (F2 renomeia).
2. Selecione a câmera marcada como "Principal". + Adicionar recurso > "Tool: Follow Target".
3. Nome do objeto alvo = Player, Deslocamento = (0, 4, 8), Suavização = 6, marque "Olhar para o alvo".
4. Aperte Tocar. A câmera segue o jogador.
# Avançado
- Visão de cima: Deslocamento = (0, 12, 0,1) com "Olhar para o alvo".
- Suavização 0 cola a câmera. Valores maiores seguem mais rápido, menores seguem com mais preguiça.
- Com código: exemplos 3 e 4 de "Scripts: exemplos (C++)".)H"},

  {"ex_collision", "Examples", "Example: collisions, pickups and damage zones", "Exemplo: colisões, coletáveis e áreas de dano",
R"H(# Pick up a coin
1. + Create > Sphere and name it "Coin". Put it next to the player.
2. + Add Resource > Physics body, Body = Static, tick Trigger.
3. Give the player object the tag "player". The player needs a Dynamic physics body.
4. On the Coin: + Add Resource > "Tool: On Collision". Only objects with tag = player, Action = "Destroy this object".
5. Press Play and walk into the coin. It disappears. Stop brings it back.
# Bounce pad
On the object that should bounce: "Tool: On Collision", Action = "Bounce this object", Bounce speed = 12. It bounces when it touches something.
# Advanced
The action "Destroy the other object" works the other way round, for damage zones. With code, send events: examples 9, 10 and 24 of "Scripts: examples (C++)".)H",
R"H(# Pegar uma moeda
1. + Criar > Esfera e dê o nome "Coin". Coloque perto do jogador.
2. + Adicionar recurso > Corpo físico, Corpo = Estático, marque Gatilho.
3. Dê ao objeto do jogador a tag "player". O jogador precisa de um corpo físico Dinâmico.
4. Na Coin: + Adicionar recurso > "Tool: On Collision". Só objetos com a tag = player, Ação = "Destruir este objeto".
5. Aperte Tocar e ande até a moeda. Ela some. Parar traz de volta.
# Trampolim
No objeto que deve quicar: "Tool: On Collision", Ação = "Quicar este objeto", Velocidade do quique = 12. Ele quica ao encostar em algo.
# Avançado
A ação "Destroy the other object" faz o contrário, para áreas de dano. Com código, envie eventos: exemplos 9, 10 e 24 de "Scripts: exemplos (C++)".)H"},

  {"ex_gravity", "Examples", "Example: wall walking, zero-g and moon gravity", "Exemplo: andar na parede, gravidade zero e gravidade da lua",
R"H(# Moon
1. Settings > Physics > press "Moon". Gravity becomes (0, -1.62, 0).
2. Press Play. Objects fall slowly and jumps go much higher.
# No gravity
Press "Zero-G". Objects float. The tool Spin makes them turn.
# One object falls to the side
1. Select a ball. In the Physics section, tick "Vector physics".
2. Press "Right". The ball falls toward +X. The rest still falls down.
# Advanced
You can type any gravity vector, per scene (Settings > Physics) or per object (Vector physics).)H",
R"H(# Gravidade da Lua
1. Configurações > Física > aperte "Lua". A gravidade vira (0, -1,62, 0).
2. Aperte Tocar. Os objetos caem devagar e os pulos vão bem mais alto.
# Sem gravidade
Aperte "Gravidade zero". Os objetos flutuam. O tool Spin faz eles girarem.
# Um objeto cai para o lado
1. Selecione uma bola. Na seção Física, marque "Vector physics".
2. Aperte "Direita". A bola cai para +X. O resto continua caindo para baixo.
# Avançado
Você pode digitar qualquer vetor de gravidade, por cena (Configurações > Física) ou por objeto (Vector physics).)H"},

  {"ex_platform", "Examples", "Example: spinning and bouncing platform", "Exemplo: plataforma girando e quicando",
R"H(# Spinning platform
1. + Create > Cube. Set Scale to 6 x 0.5 x 6.
2. + Add Resource > Physics body, Body = Kinematic (it does not fall, but it can be moved).
3. + Add Resource > "Tool: Spin". Set Y = 45 degrees per second.
4. Create a second cube above it, with a Dynamic physics body.
5. Press Play. The small cube lands while the platform turns.
# Bouncing cube
On the small cube: "Tool: On Collision", Action = "Bounce this object", Bounce speed = 12 (m/s). Use "Only objects with tag" to react only to some objects.)H",
R"H(# Plataforma girando
1. + Criar > Cubo. Coloque a escala em 6 x 0,5 x 6.
2. + Adicionar recurso > Corpo físico, Corpo = Cinemático (não cai, mas pode ser movido).
3. + Adicionar recurso > "Tool: Spin". Coloque Y = 45 graus por segundo.
4. Crie outro cubo acima dela, com um corpo físico Dinâmico.
5. Aperte Tocar. O cubo pequeno pousa enquanto a plataforma gira.
# Cubo que quica
No cubo pequeno: "Tool: On Collision", Ação = "Quicar este objeto", Velocidade do quique = 12 (m/s). Use "Só objetos com a tag" para reagir só a alguns objetos.)H"},

  {"ex_hud", "Examples", "Example: health bar with the Narrative Controller", "Exemplo: barra de vida com o Narrative Controller",
R"H(The Canvas draws the bar and the button. The Narrative Controller (visual scripting with blocks) changes the value.
# The interface
1. + Create > Canvas. Right-click the Canvas in the Hierarchy > Add element > Bar.
2. In the Inspector: Variable = health, Full at = 100.
3. Add another element of kind Button. Event name (on click) = hurt.
# The logic
1. Window > Narrative Controller. Right-click the empty graph to add nodes.
2. Add "start" and link it to a "set" node: var = health, value = 100. Link by dragging from one pin to the other.
3. Add "trigger" with event = hurt, linked to an "add" node: var = health, value = -25.
4. Save the graph, press Play and click the button. The bar drops by a quarter each click.
# Advanced
Narrative variables are shared by the whole scene. To keep them between sessions, see "Example: save and load the game".)H",
R"H(O Canvas desenha a barra e o botão. O Narrative Controller (programação visual com blocos) muda o valor.
# A interface
1. + Criar > Canvas. Botão direito no Canvas na Hierarquia > Add element > Barra.
2. No Inspetor: Variável = health, Cheio em = 100.
3. Adicione outro elemento do tipo Botão. Nome do evento (ao clicar) = hurt.
# A lógica
1. Janela > Controlador Narrativo. Botão direito no grafo vazio para criar nós.
2. Crie "start" e ligue a um nó "set": var = health, value = 100. Ligue arrastando de um pino até o outro.
3. Crie "trigger" com event = hurt, ligado a um nó "add": var = health, value = -25.
4. Salve o grafo, aperte Tocar e clique no botão. A barra cai um quarto a cada clique.
# Avançado
As variáveis do Narrative são da cena inteira. Para guardar entre sessões, veja "Exemplo: salvar e carregar o jogo".)H"},

  {"ex_saveload", "Examples", "Example: save and load the game", "Exemplo: salvar e carregar o jogo",
R"H(# Steps
Do "Example: health bar with the Narrative Controller" first. Then, in the Narrative window:
1. A "trigger" node with event = save, linked to a "savepoint" node with slot = slot1.
2. A "trigger" node with event = load, linked to a "loadpoint" node with slot = slot1.
3. In the Canvas, two buttons: Event name (on click) = save and load.
4. Press Play, change the health, click Save, change it again and click Load. The value saved comes back.
# Advanced
The file is Saves/slot1.save.json in the project folder. Only Narrative variables and flows are saved: object positions and physics are not.)H",
R"H(# Passos
Faça antes "Exemplo: barra de vida com o Narrative Controller". Depois, na janela do Narrative:
1. Um nó "trigger" com event = save, ligado a um nó "savepoint" com slot = slot1.
2. Um nó "trigger" com event = load, ligado a um nó "loadpoint" com slot = slot1.
3. No Canvas, dois botões: Nome do evento (ao clicar) = save e load.
4. Aperte Tocar, mude a vida, clique em save, mude de novo e clique em load. O valor salvo volta.
# Avançado
O arquivo é Saves/slot1.save.json, na pasta do projeto. Só as variáveis e os fluxos do Narrative são salvos: posições de objetos e física não.)H"},

  {"api", "Examples", "Script API (C++)", "API de script (C++)",
joinHelp({R"H(# The basics
A script is a C++ file (Assets/Scripts/<Name>.tool.cpp) that controls one object. The editor compiles it (turns it into a program) and reloads it when you save.
1. Select an object. Inspector > ToolObject Script > Add Script. A file is created.
2. Press "Edit script", change the code and press Ctrl+S. Errors show up with line and column.
3. Press Play. The code runs.
You need Visual Studio with C++ installed.
# The 3 functions
- ToolScript_Start(ctx): once, when Play starts.
- ToolScript_Update(ctx, dt): every frame. dt is the time of the frame, in seconds.
- ToolScript_OnEvent(ctx, name): every event sent to the object.
Each one is declared as extern "C" TOOL_SCRIPT_EXPORT and receives ToolScriptCtx* ctx (the object's information). There is also ToolScript_Cleanup(ctx), called when Play stops.
# Example
)H",
  kHelpSample01,
  R"H(
# A value you can change in the Inspector
Write //[visible] alone on the line above a variable, outside the functions:
```cpp
//[visible]
static float speed = 3.f;
```
The Inspector then shows "speed" with a field. It works with numbers, true/false, text and colors ("#FF8800").
The next Play compiles the script again with the new value, so it takes a few seconds the first time.
# Physics
- An object with a Dynamic body keeps falling and colliding while the script moves it.
- To push it, use ctx->setVelocity(ctx->host, ctx->name, x, y, z) (meters per second) or ctx->addImpulse(ctx->host, ctx->name, x, y, z) (a hit: heavier objects move less). Both work in 3D and 2D.
# Advanced: the object (ctx)
- ctx->name: the object's name.
- ctx->pos, ctx->rot, ctx->scale: 3 numbers each. Rotation is in degrees. Change them in place.
- ctx->timeNow: game seconds. ctx->mouseDx and ctx->mouseDy: mouse movement in this frame.
# Advanced: commands (ctx->function(ctx->host, ...))
- logInfo(host, msg), logWarn(host, msg), logError(host, msg): write in the Console.
- keyDown(host, key) / keyPressed(host, key): key held / pressed in this frame.
- tool::Object self(ctx); self.input.pressed("jump") and self.input.axis("moveX"): actions of the Input Map. They work with keyboard, gamepad and Canvas buttons.
- sendEvent(host, target, event): target is an object name, "tag:name" or "*" (every object).
- setActive(host, target, on)
- destroyObject(host, target, delaySec)
- setPosition(host, target, x, y, z), setRotation(host, target, x, y, z), setColor(host, target, r, g, b)
- lookupPos(host, target, outPos): true if the object exists.
- spawnCopy(host, source, newName, pos3): copies the object source.
- setMaterialValue(host, target, prop, value): roughness, metallic, emissive or opacity.
- setVelocity(host, target, x, y, z), addImpulse(host, target, x, y, z): only objects with a Dynamic body.
# Errors
TOOL-S001: does not compile. TOOL-S004: the key name does not exist. TOOL-S005: the object does not exist. TOOL-S006: invalid value. TOOL-S010: the object has no Dynamic body. TOOL-S012: the action is not in the Input Map. The full list is in docs/referencia/ERROS_SCRIPT.md.)H"}),
joinHelp({R"H(# O básico
Um script é um arquivo C++ (Assets/Scripts/<Nome>.tool.cpp) que controla um objeto. O editor o compila (transforma em programa) e recarrega quando você salva.
1. Selecione um objeto. Inspetor > ToolObject Script > Adicionar Script. Um arquivo é criado.
2. Aperte "Editar script", mude o código e aperte Ctrl+S. Os erros aparecem com linha e coluna.
3. Aperte Tocar. O código roda.
Você precisa do Visual Studio com C++ instalado.
# As 3 funções
- ToolScript_Start(ctx): uma vez, quando o jogo começa.
- ToolScript_Update(ctx, dt): todo quadro. dt é o tempo do quadro, em segundos.
- ToolScript_OnEvent(ctx, nome): a cada evento enviado ao objeto.
Cada uma é declarada como extern "C" TOOL_SCRIPT_EXPORT e recebe ToolScriptCtx* ctx (os dados do objeto). Existe também ToolScript_Cleanup(ctx), chamada quando o jogo para.
# Exemplo
)H",
  kHelpSample01,
  R"H(
# Um valor que você muda no Inspetor
Escreva //[visible] sozinho na linha acima de uma variável, fora das funções:
```cpp
//[visible]
static float speed = 3.f;
```
O Inspetor passa a mostrar "speed" com um campo. Funciona com números, true/false, texto e cor ("#FF8800").
O próximo Tocar compila o script de novo com o valor novo, por isso demora alguns segundos na primeira vez.
# Física
- Um objeto com corpo Dynamic continua caindo e colidindo enquanto o script o move.
- Para empurrar, use ctx->setVelocity(ctx->host, ctx->name, x, y, z) (metros por segundo) ou ctx->addImpulse(ctx->host, ctx->name, x, y, z) (uma pancada: objetos pesados andam menos). Os dois valem em 3D e 2D.
# Avançado: o objeto (ctx)
- ctx->name: o nome do objeto.
- ctx->pos, ctx->rot, ctx->scale: 3 números cada. A rotação é em graus. Mude direto neles.
- ctx->timeNow: segundos de jogo. ctx->mouseDx e ctx->mouseDy: movimento do mouse neste quadro.
# Avançado: comandos (ctx->funcao(ctx->host, ...))
- logInfo(host, msg), logWarn(host, msg), logError(host, msg): escrevem no Console.
- keyDown(host, tecla) / keyPressed(host, tecla): tecla mantida / apertada neste quadro.
- tool::Object self(ctx); self.input.pressed("jump") e self.input.axis("moveX"): ações do Mapa de botões. Valem para teclado, controle e botões do Canvas.
- sendEvent(host, alvo, evento): o alvo é o nome de um objeto, "tag:nome" ou "*" (todos os objetos).
- setActive(host, alvo, ligado)
- destroyObject(host, alvo, segundos)
- setPosition(host, alvo, x, y, z), setRotation(host, alvo, x, y, z), setColor(host, alvo, r, g, b)
- lookupPos(host, alvo, outPos): true se o objeto existe.
- spawnCopy(host, origem, novoNome, pos3): copia o objeto origem.
- setMaterialValue(host, alvo, propriedade, valor): roughness, metallic, emissive ou opacity.
- setVelocity(host, alvo, x, y, z), addImpulse(host, alvo, x, y, z): só objetos com corpo Dynamic.
# Erros
TOOL-S001: não compila. TOOL-S004: o nome da tecla não existe. TOOL-S005: o objeto não existe. TOOL-S006: valor inválido. TOOL-S010: o objeto não tem corpo Dynamic. TOOL-S012: a ação não está no Mapa de botões. A lista completa está em docs/referencia/ERROS_SCRIPT.md.)H"})},
  };
}

}  // namespace editor
