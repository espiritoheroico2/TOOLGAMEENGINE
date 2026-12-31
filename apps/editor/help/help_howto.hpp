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

inline constexpr const char* kHowtoRibbonEn = R"H(
# Trail that follows an object (ribbon)
1. Add Particles to an object and choose the preset trail_muzzle (thin smoke) or trail_light (light).
2. To make your own: in Particle body, choose Ribbon (follows the object).
3. Put it on the tip of the gun, on a sword or on a shot. It draws one strip along the path.
- Ribbon life, width and end width change its shape. Rise and wave make it look like smoke.
- In the script, particles("Hot Barrel") starts it and particles("Hot Barrel", false) stops it. What is in the air fades by itself.)H";

inline constexpr const char* kHowtoHordeEn = R"H(# Level of Detail component
- Add Component > Level of Detail, on the root of the enemy. It covers the object and its children.
- Medium and Far are distances from the camera. In each one the script runs every N frames and receives the skipped time in dt.
- Far can also stop sounds, shadows and ray tracing.
- Do not use it on the player: a key pressed between two turns of the script can be missed.
# A single mesh for enemies far away
- Give the enemy one more child, with a mesh that has the whole body in one piece.
- Add Level of Detail to that child and mark "Simple mesh: show only when the parent is far".
- Far away it replaces all the other meshes. When the ragdoll falls, the parts come back.
# Find what is expensive (console, during Play)
- perf.sweep mode=off measures the scene and then turns off one part at a time.
- feature.off physics (or ragdoll, scripts, audio, particles, detail) freezes one part. Stop brings it back.
- perf.counts shows bodies, contacts, voices, scripts and how many objects are in each level.
- input.key W 2 and input.mouse left 1 play without a keyboard.)H";

inline constexpr const char* kHowtoHordePt = R"H(# Componente Nível de detalhe
- Add Component > Nível de detalhe, na raiz do inimigo. Vale para o objeto e os filhos.
- Médio e Longe são distâncias da câmera. Em cada um o script roda a cada N quadros e recebe no dt o tempo pulado.
- Longe também pode parar sons, sombras e ray tracing.
- Não use no jogador: uma tecla apertada entre duas vezes do script pode se perder.
# Uma malha só para inimigos distantes
- Dê ao inimigo mais um filho, com uma malha que tenha o corpo inteiro numa peça.
- Ponha Nível de detalhe nesse filho e marque "Malha simples: mostrar só com o pai longe".
- De longe ela entra no lugar de todas as outras. Quando o ragdoll cai, as peças voltam.
# Ache o que está caro (console, com o Play ligado)
- perf.sweep mode=off mede a cena e depois desliga uma parte por vez.
- feature.off physics (ou ragdoll, scripts, audio, particles, detail) congela uma parte. O Stop religa.
- perf.counts mostra corpos, contatos, vozes, scripts e quantos objetos há em cada nível.
- input.key W 2 e input.mouse left 1 jogam sem teclado.)H";

inline constexpr const char* kHowtoRibbonPt = R"H(
# Rastro que segue um objeto (fita)
1. Ponha Partículas num objeto e escolha o preset trail_muzzle (fumaça fina) ou trail_light (luz).
2. Para fazer o seu: em Corpo da partícula, escolha Fita (segue o objeto).
3. Ponha na boca da arma, numa espada ou num tiro. Ela desenha uma faixa pelo caminho.
- Vida, largura e largura no fim mudam o formato. Subida e ondulação deixam com cara de fumaça.
- No script, particles("Cano Quente") liga e particles("Cano Quente", false) desliga. O que está no ar some sozinho.)H";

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
- A preset that fires once restarts on each particles("name").)H", kHowtoRibbonEn}),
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
- Um preset de um disparo só recomeça a cada particles("nome").)H", kHowtoRibbonPt})},

  {"howto_many", "Scripts", "Recipe: many enemies and performance", "Receita: muitos inimigos e desempenho",
joinHelp({R"H(# Choose how many in the Inspector)H", kHowtoManyCode, R"H(
# Names
- A name is exact text: spaces and capital letters count. The limit is 39 letters.
- "Enemy 3" and "Enemy 4" are different objects. Build the name with snprintf.
# Keep it light
- Far from the player, update every 2 or 3 frames instead of every frame.
- One ray per enemy per frame is fine for dozens. For hundreds, take turns.
- Objects turned off do not run scripts and have no physics body.
- Measure with the Profiler before and after each change.
)H", kHowtoHordeEn}),
joinHelp({R"H(# Escolha a quantidade no Inspetor)H", kHowtoManyCode, R"H(
# Nomes
- O nome é um texto exato: espaços e maiúsculas contam. O limite é de 39 letras.
- "Enemy 3" e "Enemy 4" são objetos diferentes. Monte o nome com snprintf.
# Mantenha leve
- Longe do jogador, atualize a cada 2 ou 3 quadros, não em todos.
- Um raio por inimigo por quadro serve para dezenas. Com centenas, faça rodízio.
- Objeto desligado não roda script e não tem corpo de física.
- Meça com o Profiler antes e depois de cada mudança.
)H", kHowtoHordePt})},
  };
}

}  // namespace editor
