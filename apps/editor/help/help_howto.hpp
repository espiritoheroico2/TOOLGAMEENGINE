// Ajuda, grupo Scripts: receitas prontas (cutscene, arma em primeira pessoa, muitos objetos, desempenho).
#pragma once
#include "help_types.hpp"

namespace editor {

inline constexpr const char* kHowtoCutsceneCode = R"H(
```
ON_UPDATE(dt) {
  if (game("cutscene") > 0.5f) return;   // the Narrative holds the player
  me.body.move(moveX() * 5, moveY() * -5);
}
```
)H";
inline constexpr const char* kHowtoWeaponCode = R"H(
```
ON_START {
  obj("Rifle").layer("Weapons");       // a layer with "In front of the scene" on
}
ON_UPDATE(dt) {
  obj("Main Camera").zoom(key("Mouse2") ? 5.0f : 1.0f);
  Timer& wait = my<Timer>();
  if (key("Mouse0") && !wait.running()) {
    wait.start(0.12f);
    particles("Muzzle Flash");
    play("shot");                       // Assets/Sounds/shot.wav
  }
}
```
)H";
inline constexpr const char* kHowtoManyCode = R"H(
```
//[visible]
static float enemies = 12.0f;           // edit it in the Inspector

ON_START {
  char name[24];
  for (int i = 0; i < (int)enemies; ++i) {
    snprintf(name, sizeof name, "Enemy %d", i);
    obj(name).active = true;            // they wait turned off in the scene
  }
}
```
)H";

inline std::vector<HelpTopic> helpHowtoTopics() {
  return {
  {"howto_cutscene", "Scripts", "Recipe: a cutscene with the Narrative", "Receita: uma cutscene com o Narrative",
joinHelp({R"H(# The idea
The Narrative tells the order and the time. A script moves the camera. A game variable connects the two.
1. Open the Narrative of the scene. Add a "set" block: variable "cutscene", value 1.
2. Add "ui" to show a canvas with the title, "audio" for a sound and "delay" for the time of each shot.
3. End with "ui_hide" and another "set" with value 0. The player gets the control back.
4. In the player script, leave early while the variable is on:)H", kHowtoCutsceneCode, R"H(
# What each block does today
- "ui" turns a canvas on or off. It does not write text.
- "particle" and "audio" work during Play.
- "move" jumps to the new place: for a smooth camera, move it in a script.
- "camera", "dialogue", "quest", "material" and "damage" only write in the Console.
- A canvas name that does not exist gives no warning yet: check the name in the Hierarchy.)H"}),
joinHelp({R"H(# A ideia
O Narrative conta a ordem e o tempo. Um script move a câmera. Uma variável do jogo liga os dois.
1. Abra o Narrative da cena. Ponha um bloco "set": variável "cutscene", valor 1.
2. Ponha "ui" para mostrar um canvas com o título, "audio" para um som e "delay" para o tempo de cada plano.
3. Termine com "ui_hide" e outro "set" com valor 0. O jogador recebe o controle de volta.
4. No script do jogador, saia cedo enquanto a variável estiver ligada:)H", kHowtoCutsceneCode, R"H(
# O que cada bloco faz hoje
- "ui" liga ou desliga um canvas. Não escreve texto.
- "particle" e "audio" funcionam durante o Play.
- "move" salta para o lugar novo: para a câmera deslizar, mova por script.
- "camera", "dialogue", "quest", "material" e "damage" só escrevem no Console.
- Nome de canvas que não existe ainda não gera aviso: confira o nome na Hierarquia.)H"})},

  {"howto_fps", "Scripts", "Recipe: first person weapon", "Receita: arma em primeira pessoa",
joinHelp({R"H(# The weapon does not enter the wall
1. Put the weapon and the hands as children of the Main Camera.
2. In the Entity Manager, create a layer called "Weapons" and turn on "In front of the scene (weapon, hands)".
3. Choose this layer on the weapon and on the hands, in the Inspector or in the script.
The Canvas is always above everything. The front layer only applies in the Game view.
# Scope, shot and sound)H", kHowtoWeaponCode, R"H(
# Details that help
- zoom goes from 1 to 40 and is undone on Stop. Divide the mouse speed by the zoom.
- Turn off the volumetric light of the shot light, and keep its intensity low.
- Ready particle presets: muzzle_flash, gun_smoke, bullet_impact, impact_dust, blood_hit and trail_muzzle.
- A preset that fires once restarts on each particles("name").)H"}),
joinHelp({R"H(# A arma não entra na parede
1. Ponha a arma e as mãos como filhas da Main Camera.
2. No Entity Manager, crie uma camada chamada "Weapons" e ligue "Na frente do cenário (arma, mãos)".
3. Escolha essa camada na arma e nas mãos, no Inspetor ou no script.
O Canvas fica sempre acima de tudo. A camada da frente só vale na vista do jogo.
# Luneta, tiro e som)H", kHowtoWeaponCode, R"H(
# Detalhes que ajudam
- O zoom vai de 1 a 40 e é desfeito no Stop. Divida a velocidade do mouse pelo zoom.
- Desligue a luz volumétrica da luz do tiro e deixe a intensidade baixa.
- Presets prontos de partícula: muzzle_flash, gun_smoke, bullet_impact, impact_dust, blood_hit e trail_muzzle.
- Um preset de um disparo só recomeça a cada particles("nome").)H"})},

  {"howto_many", "Scripts", "Recipe: many enemies and performance", "Receita: muitos inimigos e desempenho",
joinHelp({R"H(# Choose how many in the Inspector)H", kHowtoManyCode, R"H(
# Names
- A name is exact text: spaces and capital letters count. The limit is 39 letters.
- "Enemy 3" and "Enemy 4" are different objects. Build the name with snprintf.
# Keep it light
- Far from the player, update every 2 or 3 frames instead of every frame.
- One ray per enemy per frame is fine for dozens. For hundreds, take turns.
- Objects turned off do not run scripts and have no physics body.
- Measure with the Profiler before and after each change.)H"}),
joinHelp({R"H(# Escolha a quantidade no Inspetor)H", kHowtoManyCode, R"H(
# Nomes
- O nome é um texto exato: espaços e maiúsculas contam. O limite é de 39 letras.
- "Enemy 3" e "Enemy 4" são objetos diferentes. Monte o nome com snprintf.
# Mantenha leve
- Longe do jogador, atualize a cada 2 ou 3 quadros, não em todos.
- Um raio por inimigo por quadro serve para dezenas. Com centenas, faça rodízio.
- Objeto desligado não roda script e não tem corpo de física.
- Meça com o Profiler antes e depois de cada mudança.)H"})},
  };
}

}  // namespace editor
