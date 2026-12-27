// Ajuda, grupo Scripts: exemplos em C++ e tutoriais. O formato "# N. Titulo" + bloco e lido por script_complete.hpp.
#pragma once
#include "help_samples.hpp"

namespace editor {

static const char* const kHelpScriptsUiCppEn = R"H(# 1. Show or hide a Canvas
Each Canvas is a scene object. Toggle it by name with `tool::Object(ctx, "CanvasName").active`:
```
#include "tool/core/script.hpp"

struct MenuToggle { bool open = false; };

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  tool::Object self(ctx);
  auto& st = tool::state<MenuToggle>(ctx);
  if (self.input.pressed("jump")) {
    st.open = !st.open;
    tool::Object(ctx, "MenuCanvas").active = st.open;
  }
}
```
# 2. Update text and Bar in real time
In the Canvas, set a Text to `HP: {vida}` and a Bar with Action `vida` and Max `100`. Your script updates `self.game.set("vida", ...)`:
```
#include "tool/core/script.hpp"

struct PlayerHud { float vida = 100.0f; int moedas = 0; };

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  tool::Object self(ctx);
  auto& st = tool::state<PlayerHud>(ctx);
  st.vida = st.vida > 0.0f ? st.vida - 2.0f * dt : 100.0f;
  self.game.set("vida", st.vida);
  if (self.input.pressed("jump")) {
    ++st.moedas;
    self.game.set("moedas", static_cast<float>(st.moedas));
  }
}
```
# 3. Notes (ABI 9)
- Use `tool::state<T>(ctx)` for per-object variables and push them to the HUD via `self.game.set` / `self.game.add` / `self.game.get`.
- Individual `UiElem` creation/positioning is authored in the Canvas editor and bound via `{variable}`.)H";

static const char* const kHelpScriptsUiCppPt = R"H(# 1. Mostrar ou esconder um Canvas
Cada Canvas é um objeto da cena. Ligue ou desligue pelo nome com `tool::Object(ctx, "NomeDoCanvas").active`:
```
#include "tool/core/script.hpp"

struct MenuToggle { bool open = false; };

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  tool::Object self(ctx);
  auto& st = tool::state<MenuToggle>(ctx);
  if (self.input.pressed("jump")) {
    st.open = !st.open;
    tool::Object(ctx, "MenuCanvas").active = st.open;
  }
}
```
# 2. Atualizar texto e Bar em tempo real
No Canvas, coloque `HP: {vida}` num Text e `Action = "vida"` (Max `100`) numa Bar. O script atualiza com `self.game.set("vida", ...)`:
```
#include "tool/core/script.hpp"

struct PlayerHud { float vida = 100.0f; int moedas = 0; };

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  tool::Object self(ctx);
  auto& st = tool::state<PlayerHud>(ctx);
  st.vida = st.vida > 0.0f ? st.vida - 2.0f * dt : 100.0f;
  self.game.set("vida", st.vida);
  if (self.input.pressed("jump")) {
    ++st.moedas;
    self.game.set("moedas", static_cast<float>(st.moedas));
  }
}
```
# 3. Notas (ABI 9)
- Use `tool::state<T>(ctx)` para variáveis por objeto e envie para o HUD com `self.game.set` / `self.game.add` / `self.game.get`.
- Os elementos `UiElem` são montados no editor de Canvas e ligados ao código por `{variavel}`.)H";

inline HelpTopic helpScriptsUiCppTopic() {
  return {"scripts_ui_cpp", "Scripts", "UI & Canvas in C++", "UI e Canvas em C++", kHelpScriptsUiCppEn, kHelpScriptsUiCppPt};
}

// Junta um array estatico de trechos usando joinHelp, mantendo o corpo das funcoes de topico curto (Lei 34).
template <std::size_t N>
inline const char* joinHelpArr(const char* const (&parts)[N]) {
  static std::list<std::string> pool;
  std::string joined;
  for (std::size_t i = 0; i < N; ++i) joined += parts[i] ? parts[i] : "";
  return pool.emplace_back(std::move(joined)).c_str();
}

static const char* const kHelpScriptExamplesEn[] = {R"H(# Before you start
Scripts are optional: an object has no script until you press "Add Script" in the Inspector. You need Visual Studio with C++ installed.
To try an example:
1. Select an object. Inspector > ToolObject Script > Add Script > Edit script.
2. Press "Copy" on an example below and paste it over the file.
3. Press Ctrl+S, then Play. You see the object do what the title says.
Objects named in an example must exist in the scene with exactly those names.
# Advanced
Each script is a C++ file (Assets/Scripts/<Name>.tool.cpp), compiled when you save and when you press Play. The editor's selftest compiles every example here. A file is shared by every object that uses it: so a static variable is one value for all of them. Give each object its own variables with tool::state<T>(ctx), as the examples do.
# 1. Move and spin
)H",
  kHelpSample02,
  R"H(

# 2. Walk with WASD (no physics)
)H",
  kHelpSample03,
  R"H(

# 3. First person
Put this on the player. The camera must be a separate object named "Camera" (not a child of the player) with the Principal tag.
)H",
  kHelpSample04,
  R"H(

# 4. Third person
Put this on the player. The camera "Camera" is a separate object and follows behind.
)H",
  kHelpSample05,
  R"H(

# 5. Projectile and shoot (player)
Put this on the player. Create a cube named "Bala" in the scene (it stays still; only the copies fly). Press F to shoot.
)H",
  kHelpSample06,
  R"H(

# 6. Projectile and shoot (bullet)
Put this on the object "Bala" too. It makes each copy fly, hit the object "Alvo" and disappear.
)H",
  kHelpSample07,
  R"H(

# 7. Projectile and shoot (target)
On the object "Alvo", react to the hit:
)H",
  kHelpSample08,
  R"H(

# 8. Change the mesh color
Cycles the object's color every half second (values from 0 to 1).
)H",
  kHelpSample09,
  R"H(

# 9. Send an event
Needs objects named "Porta" and "Guarda" in the scene. Events go to one object by name: there are no tags or broadcast yet.
)H",
  kHelpSample10,
  R"H(

# 10. Receive an event
)H",
  kHelpSample11,
  R"H(

# 11. Move toward another object
Needs an object named "Alvo" in the scene.
)H",
  kHelpSample12,
  R"H(

# 12. Start, spawn and destroy
)H",
  kHelpSample13,
  R"H(

# 13. Turn objects on and off
Needs an object named "Inimigo 3" in the scene.
)H",
  kHelpSample14,
  R"H(

# 14. Bounce with |sin|
)H",
  kHelpSample15,
  R"H(

# 15. Orbit around a point (facing the center)
)H",
  kHelpSample16,
  R"H(

# 16. Follow a target with lerp
Needs an object named "Jogador" in the scene.
)H",
  kHelpSample17,
  R"H(

# 17. Color pulse
)H",
  kHelpSample18,
  R"H(

# 18. Blink by squashing the scale
)H",
  kHelpSample19,
  R"H(

# 19. Toggle on a key press
)H",
  kHelpSample20,
  R"H(

# 20. Drag to rotate (hold Shift and move the mouse)
The native API gives the mouse movement; the Shift key is the button.
)H",
  kHelpSample21,
  R"H(

# 21. Countdown with dt
Sends the event "tempo" to the object "Jogador" when the time is up.
)H",
  kHelpSample22,
  R"H(

# 22. Spawn a copy every 2 seconds
The copy is removed after 3 seconds. The template "Moeda" must exist in the scene.
)H",
  kHelpSample23,
  R"H(

# 23. Count events
Put this on the object that counts. The coin in the next example sends the "moeda" event to "Jogador".
)H",
  kHelpSample24,
  R"H(

# 24. Pick up by proximity
Put this on the coin. The player must be named "Jogador".
)H",
  kHelpSample25,
  R"H(

# 25. Patrol between waypoints
)H",
  kHelpSample26,
  R"H(

# 26. Scale pulse
)H",
  kHelpSample27,
  R"H(

# 27. Clamp and wrap helpers
)H",
  kHelpSample28,
  R"H(

# 28. Deterministic zigzag
Same path every time: no random numbers.
)H",
  kHelpSample29,
  R"H(

# 29. State machine (idle, move, return)
)H",
  kHelpSample30,
  R"H(

# 30. Log once per second
)H",
  kHelpSample31,
  R"H(

# 31. Show a hint when the player is near
Put this on an invisible trigger object. The object "Dica" (the hint) starts inactive in the scene.
)H",
  kHelpSample32,
  R"H(

# 32. Face a point with atan2
Needs an object named "Alvo" in the scene.
)H",
  kHelpSample33,
  R"H(

# 33. Warn when too far (only once)
Needs an object named "Alvo" in the scene.
)H",
  kHelpSample34,
  R"H(

# 34. Ease-out animation
)H",
  kHelpSample35,
  R"H(

# 35. Sine on three axes (Lissajous)
)H",
  kHelpSample36,
  R"H(

# 36. Jump with gravity (no physics engine)
Press Space to jump.
)H",
  kHelpSample37,
  R"H(

# 37. Reset to the start with R
)H",
  kHelpSample38,
  R"H(

# 38. Color lerp
)H",
  kHelpSample39,
  R"H(

# 39. Enter and exit a zone
Put this on an invisible object. Each change sends one event, not one per frame.
)H",
  kHelpSample40,
  R"H(

# 40. Helper functions at the top
)H",
  kHelpSample41,
  R"H(

# 41. Orbiting shield around the player
Put this on "Jogador". The object "Escudo" is moved by the script (it does not need a script).
)H",
  kHelpSample42,
  R"H(

# 42. Clock hand with setRotation
Put this on the object "Relogio". The object "Ponteiro" is the second hand.
)H",
  kHelpSample43,
  R"H(

# 43. Pause with Escape
)H",
  kHelpSample44,
  R"H(

# 44. Hold Shift to grow
)H",
  kHelpSample45,
  R"H(

# 45. E and Q raise and lower
)H",
  kHelpSample46,
  R"H(

# 46. Bobbing out of sync
The phase comes from the name, so each object with this script bobs at its own moment.
)H",
  kHelpSample47,
  R"H(

# 47. Remove itself after an event
)H",
  kHelpSample48,
  R"H(

# 48. Relay an event to another object
Native events go to one object by name (no tags yet). Here the alarm is passed to "Guarda".
)H",
  kHelpSample49,
  R"H(

# 49. Press R to cycle colors
)H",
  kHelpSample50,
  R"H(

# 50. Hold Space to spin faster
)H",
  kHelpSample51,
  R"H(

# 51. Grow when the player is near
Needs an object named "Jogador" in the scene.
)H",
  kHelpSample52,
  R"H(

# 52. Periodic event with a timer
Sends the event "blink" to the object "Luz" every 3 seconds.
)H",
  kHelpSample53,
  R"H(

# 53. Snap to a grid on Enter
)H",
  kHelpSample54,
  R"H(

# Not in C++ yet
Adding or removing components from code. An object copied during Play (spawnCopy) has no physics body. Scripts change the material with setMaterialValue (roughness, metallic, emissive, opacity) and the color with setColor. Mouse buttons are the keys "Mouse0" (left), "Mouse1" (middle) and "Mouse2" (right). An event sent with sendEvent also fires Narrative triggers with the same name.
# Common mistakes
- ctx->pos, ctx->rot and ctx->scale are the object's transform: change them directly. Rotation is in degrees.
- Names are exact: "Alvo" is not "alvo".
- lookupPos returns false when the object does not exist: check it before using the position.
- Functions from other languages do not exist here: use ToolScript_Start, ToolScript_Update and ToolScript_OnEvent.)H"};
static const char* const kHelpScriptExamplesPt[] = {R"H(# Antes de começar
Scripts são opcionais: um objeto só tem script depois que você aperta "Adicionar Script" no Inspetor. Você precisa do Visual Studio com C++ instalado.
Para testar um exemplo:
1. Selecione um objeto. Inspetor > ToolObject Script > Adicionar Script > Editar script.
2. Aperte "Copiar" num exemplo abaixo e cole por cima do arquivo.
3. Aperte Ctrl+S e depois Tocar. Você vê o objeto fazer o que o título diz.
Os objetos citados num exemplo devem existir na cena com exatamente esses nomes.
# Avançado
Cada script é um arquivo C++ (Assets/Scripts/<Nome>.tool.cpp), compilado ao salvar e ao apertar Tocar. O selftest do editor compila todos os exemplos daqui. Um arquivo é compartilhado por todos os objetos que o usam: por isso uma variável static vale para todos ao mesmo tempo. Para cada objeto ter as suas variáveis, use tool::state<T>(ctx), como nos exemplos.
# 1. Mover e girar
)H",
  kHelpSample02,
  R"H(

# 2. Andar com WASD (sem física)
)H",
  kHelpSample03,
  R"H(

# 3. Primeira pessoa
Coloque no jogador. A câmera deve ser um objeto separado chamado "Camera" (não filho do jogador) com a tag Principal.
)H",
  kHelpSample04,
  R"H(

# 4. Terceira pessoa
Coloque no jogador. A câmera "Camera" é um objeto separado e segue por trás.
)H",
  kHelpSample05,
  R"H(

# 5. Projétil e tiro (jogador)
Coloque no jogador. Crie um cubo chamado "Bala" na cena (ele fica parado; só as cópias voam). Aperte F para atirar.
)H",
  kHelpSample06,
  R"H(

# 6. Projétil e tiro (bala)
Coloque também no objeto "Bala". Faz cada cópia voar, acertar o objeto "Alvo" e sumir.
)H",
  kHelpSample07,
  R"H(

# 7. Projétil e tiro (alvo)
No objeto "Alvo", reaja ao acerto:
)H",
  kHelpSample08,
  R"H(

# 8. Mudar a cor da malha
Troca a cor do objeto a cada meio segundo (valores de 0 a 1).
)H",
  kHelpSample09,
  R"H(

# 9. Enviar um evento
Precisa de objetos chamados "Porta" e "Guarda" na cena. O evento vai para um objeto pelo nome: ainda não há tags nem envio geral.
)H",
  kHelpSample10,
  R"H(

# 10. Receber um evento
)H",
  kHelpSample11,
  R"H(

# 11. Mover em direção a outro objeto
Precisa de um objeto chamado "Alvo" na cena.
)H",
  kHelpSample12,
  R"H(

# 12. Start, criar cópia e destruir
)H",
  kHelpSample13,
  R"H(

# 13. Ligar e desligar objetos
Precisa de um objeto chamado "Inimigo 3" na cena.
)H",
  kHelpSample14,
  R"H(

# 14. Quicar com |sen|
)H",
  kHelpSample15,
  R"H(

# 15. Orbitar um ponto (olhando para o centro)
)H",
  kHelpSample16,
  R"H(

# 16. Seguir um alvo com lerp
Precisa de um objeto chamado "Jogador" na cena.
)H",
  kHelpSample17,
  R"H(

# 17. Pulso de cor
)H",
  kHelpSample18,
  R"H(

# 18. Piscar achatando a escala
)H",
  kHelpSample19,
  R"H(

# 19. Alternar com a tecla
)H",
  kHelpSample20,
  R"H(

# 20. Arrastar para girar (segure Shift e mova o mouse)
A API nativa dá o movimento do mouse; a tecla Shift faz o papel do botão.
)H",
  kHelpSample21,
  R"H(

# 21. Contagem regressiva com dt
Envia o evento "tempo" ao objeto "Jogador" quando o tempo acaba.
)H",
  kHelpSample22,
  R"H(

# 22. Criar uma cópia a cada 2 segundos
A cópia é removida depois de 3 segundos. O modelo "Moeda" deve existir na cena.
)H",
  kHelpSample23,
  R"H(

# 23. Contar eventos
Coloque no objeto que conta. A moeda do exemplo seguinte envia o evento "moeda" ao "Jogador".
)H",
  kHelpSample24,
  R"H(

# 24. Pegar por proximidade
Coloque na moeda. O jogador deve se chamar "Jogador".
)H",
  kHelpSample25,
  R"H(

# 25. Patrulhar entre pontos
)H",
  kHelpSample26,
  R"H(

# 26. Pulso de escala
)H",
  kHelpSample27,
  R"H(

# 27. Funções de limitar e dar a volta
)H",
  kHelpSample28,
  R"H(

# 28. Zigue-zague determinístico
Mesmo caminho sempre: sem números aleatórios.
)H",
  kHelpSample29,
  R"H(

# 29. Máquina de estados (parado, andar, voltar)
)H",
  kHelpSample30,
  R"H(

# 30. Registrar uma vez por segundo
)H",
  kHelpSample31,
  R"H(

# 31. Mostrar uma dica quando o jogador está perto
Coloque num objeto invisível de gatilho. O objeto "Dica" começa desligado na cena.
)H",
  kHelpSample32,
  R"H(

# 32. Olhar para um ponto com atan2
Precisa de um objeto chamado "Alvo" na cena.
)H",
  kHelpSample33,
  R"H(

# 33. Avisar quando longe (só uma vez)
Precisa de um objeto chamado "Alvo" na cena.
)H",
  kHelpSample34,
  R"H(

# 34. Animação com desaceleração
)H",
  kHelpSample35,
  R"H(

# 35. Seno em três eixos (Lissajous)
)H",
  kHelpSample36,
  R"H(

# 36. Pular com gravidade (sem motor de física)
Aperte Espaço para pular.
)H",
  kHelpSample37,
  R"H(

# 37. Voltar ao início com R
)H",
  kHelpSample38,
  R"H(

# 38. Mistura de cores (lerp)
)H",
  kHelpSample39,
  R"H(

# 39. Entrar e sair de uma zona
Coloque num objeto invisível. Cada mudança envia um evento, não um por quadro.
)H",
  kHelpSample40,
  R"H(

# 40. Funções auxiliares no topo
)H",
  kHelpSample41,
  R"H(

# 41. Escudo orbitando o jogador
Coloque em "Jogador". O objeto "Escudo" e movido pelo script (ele não precisa de script).
)H",
  kHelpSample42,
  R"H(

# 42. Ponteiro de relógio com setRotation
Coloque no objeto "Relogio". O objeto "Ponteiro" é o ponteiro dos segundos.
)H",
  kHelpSample43,
  R"H(

# 43. Pausar com Esc
)H",
  kHelpSample44,
  R"H(

# 44. Segure Shift para crescer
)H",
  kHelpSample45,
  R"H(

# 45. E e Q sobem e descem
)H",
  kHelpSample46,
  R"H(

# 46. Oscilar fora de sincronia
A fase vem do nome, então cada objeto com este script oscila no seu próprio momento.
)H",
  kHelpSample47,
  R"H(

# 47. Remover a si mesmo depois de um evento
)H",
  kHelpSample48,
  R"H(

# 48. Repassar um evento a outro objeto
Eventos nativos vão a um objeto pelo nome (ainda sem tags). Aqui o alarme é repassado a "Guarda".
)H",
  kHelpSample49,
  R"H(

# 49. Apertar R para trocar as cores
)H",
  kHelpSample50,
  R"H(

# 50. Segure Espaço para girar mais rapido
)H",
  kHelpSample51,
  R"H(

# 51. Crescer quando o jogador está perto
Precisa de um objeto chamado "Jogador" na cena.
)H",
  kHelpSample52,
  R"H(

# 52. Evento periódico com temporizador
Envia o evento "blink" ao objeto "Luz" a cada 3 segundos.
)H",
  kHelpSample53,
  R"H(

# 53. Encaixar na grade ao apertar Enter
)H",
  kHelpSample54,
  R"H(

# Ainda não em C++
Adicionar ou remover componentes pelo código. Um objeto copiado durante o jogo (spawnCopy) não tem corpo de física. Os scripts mudam o material com setMaterialValue (roughness, metallic, emissive, opacity) e a cor com setColor. Os botões do mouse são as teclas "Mouse0" (esquerdo), "Mouse1" (meio) e "Mouse2" (direito). Um evento enviado com sendEvent também dispara os gatilhos do Narrative com o mesmo nome.
# Erros comuns
- ctx->pos, ctx->rot e ctx->scale são o transform do objeto: mude-os direto. A rotação é em graus.
- Os nomes são exatos: "Alvo" não é "alvo".
- lookupPos devolve false quando o objeto não existe: confira antes de usar a posição.
- Funções de outras linguagens não existem aqui: use ToolScript_Start, ToolScript_Update e ToolScript_OnEvent.)H"};

static const char* const kHelpTutorialFpsEn[] = {R"H(# What you will build
A small first-person shooting range: walk with WASD, look with the mouse, shoot with F, and hit a target that turns red.
You need Visual Studio with C++. Read "Getting started" first.
# 1. Create the objects
1. File > New scene... It already has a Ground, a camera and a Cube. Delete the Cube.
2. In the Hierarchy, rename "Main Camera" to "Camera" (F2). Keep its Principal tag.
3. + Create > Cube, name it "Player". Scale 0.6 x 1.8 x 0.6, position y = 0.9 (feet on the ground).
4. + Create > Cube, name it "Bala". Scale 0.1 x 0.1 x 0.3, position y = -50 (under the ground: the copies appear where you shoot).
5. + Create > Cube, name it "Alvo". Position (0, 1, -10).
The names matter: the scripts use "Camera", "Bala" and "Alvo".
# 2. Player script (look, walk and shoot)
Add Script to Player, press Edit script, paste this and press Ctrl+S:
)H",
  kHelpSample55,
  R"H(
# 3. Bala script (the bullet)
Add Script to Bala and paste this:
)H",
  kHelpSample56,
  R"H(
# 4. Alvo script (the target)
Add Script to Alvo and paste this:
)H",
  kHelpSample57,
  R"H(
# 5. Test it
Press Play. WASD walks, the mouse looks, F shoots. A hit turns the target red and the Console shows "hit the target!".
If something does not work, open the Console and press "Check scripts": each problem shows the object and the line.
# Advanced
The scripts move objects without physics, so the bullet and the player go through walls. For real collisions give the objects a Physics body.
- Ammo: keep a number in the Player script and shoot only while it is above zero.
- Enemies: create them with spawnCopy, as in the "Projectile and shoot" examples, and send them events with sendEvent.)H"};
static const char* const kHelpTutorialFpsPt[] = {R"H(# O que você vai construir
Um estande de tiro em primeira pessoa: anda com WASD, olha com o mouse, atira com F e acerta um alvo que fica vermelho.
Você precisa do Visual Studio com C++. Leia "Primeiros passos" antes.
# 1. Crie os objetos
1. Arquivo > Nova cena... Ela já vem com um Ground (chão), uma câmera e um Cube. Apague o Cube.
2. Na Hierarquia, renomeie "Main Camera" para "Camera" (F2). Mantenha a tag Principal.
3. + Criar > Cubo, com o nome "Player". Escala 0,6 x 1,8 x 0,6 e posição y = 0,9 (pés no chão).
4. + Criar > Cubo, com o nome "Bala". Escala 0,1 x 0,1 x 0,3 e posição y = -50 (embaixo do chão: as cópias aparecem onde você atira).
5. + Criar > Cubo, com o nome "Alvo". Posição (0, 1, -10).
Os nomes importam: os scripts usam "Camera", "Bala" e "Alvo".
# 2. Script do Player (olhar, andar e atirar)
Adicione um script no Player, aperte Editar script, cole isto e aperte Ctrl+S:
)H",
  kHelpSample55,
  R"H(
# 3. Script da Bala (o projétil)
Adicione um script na Bala e cole:
)H",
  kHelpSample56,
  R"H(
# 4. Script do Alvo
Adicione um script no Alvo e cole:
)H",
  kHelpSample57,
  R"H(
# 5. Teste
Aperte Tocar. WASD anda, o mouse olha, F atira. Ao acertar, o alvo fica vermelho e o Console mostra "hit the target!".
Se algo não funcionar, abra o Console e clique em "Verificar scripts": cada problema mostra o objeto e a linha.
# Avançado
Os scripts movem os objetos sem física, então a bala e o jogador atravessam paredes. Para colisão de verdade, dê um Corpo físico aos objetos.
- Munição: guarde um número no script do Player e só atire enquanto ele for maior que zero.
- Inimigos: crie com spawnCopy, como nos exemplos de "Projétil e tiro", e mande eventos com sendEvent.)H"};

static const char* const kHelpTutorialDoorsEn[] = {R"H(# What you will build
A door that slides up when you stand near it (less than 2.5 m) and press E. An event named "abrir" (for example from another script) opens it too.
# 1. Create the objects
1. File > New scene... It already has a Ground and a camera. Delete the Cube.
2. + Create > Cube, name it "Porta". Scale 2 x 3 x 0.2, position (0, 1.5, -3). The door starts closed.
3. + Create > Cube, name it "Jogador". Scale 0.6 x 1.8 x 0.6, position (0, 0.9, 0).
The name "Jogador" matters: the door looks for it.
# 2. Player movement
Add Script to Jogador and paste the WASD walk script:
)H",
  kHelpSample58,
  R"H(
# 3. Door script
Add Script to Porta and paste this:
)H",
  kHelpSample59,
  R"H(
# 4. Test it
Press Play, walk toward the door and press E. The door slides up 3 m. Too far away, the Console says how far you are.
# Advanced
The scripts move objects without physics, so the player walks through the closed door. To block the way, give the door a Kinematic physics body and move the player with "Tool: Move" on a Dynamic body instead of the walk script.
- Two doors: copy the object and rename it. The script uses the object's own position, so each door works alone.
- Locked door: check a key in your script before setting open to true.)H"};
static const char* const kHelpTutorialDoorsPt[] = {R"H(# O que você vai construir
Uma porta que sobe quando você fica perto dela (menos de 2,5 m) e aperta E. Um evento chamado "abrir" (por exemplo, de outro script) também abre a porta.
# 1. Crie os objetos
1. Arquivo > Nova cena... Ela já vem com um Ground (chão) e uma câmera. Apague o Cube.
2. + Criar > Cubo, com o nome "Porta". Escala 2 x 3 x 0,2, posição (0, 1,5, -3). A porta começa fechada.
3. + Criar > Cubo, com o nome "Jogador". Escala 0,6 x 1,8 x 0,6, posição (0, 0,9, 0).
O nome "Jogador" importa: a porta procura por ele.
# 2. Movimento do jogador
Adicione um script no Jogador e cole o script de andar com WASD:
)H",
  kHelpSample58,
  R"H(
# 3. Script da porta
Adicione um script na Porta e cole:
)H",
  kHelpSample59,
  R"H(
# 4. Teste
Aperte Tocar, ande até a porta e aperte E. A porta sobe 3 m. Se estiver longe, o Console diz a distância.
# Avançado
Os scripts movem os objetos sem física, então o jogador atravessa a porta fechada. Para bloquear a passagem, dê à porta um corpo físico Cinemático e mova o jogador com "Tool: Move" num corpo Dinâmico, no lugar do script de andar.
- Duas portas: copie o objeto e renomeie. O script usa a posição do próprio objeto, então cada porta funciona sozinha.
- Porta trancada: confira uma chave no seu script antes de colocar open como verdadeiro.)H"};

inline std::vector<HelpTopic> helpScriptTopics() {
  return {
    {"script_examples", "Scripts", "Scripts: examples (C++)", "Scripts: exemplos (C++)",
     joinHelpArr(kHelpScriptExamplesEn), joinHelpArr(kHelpScriptExamplesPt)},
    {"tutorial_fps", "Scripts", "Tutorial: make an FPS game", "Tutorial: criar um jogo de FPS",
     joinHelpArr(kHelpTutorialFpsEn), joinHelpArr(kHelpTutorialFpsPt)},
    {"tutorial_doors", "Scripts", "Tutorial: doors that open with E", "Tutorial: portas que abrem com E",
     joinHelpArr(kHelpTutorialDoorsEn), joinHelpArr(kHelpTutorialDoorsPt)},
    helpScriptsUiCppTopic()
  };
}

}  // namespace editor
