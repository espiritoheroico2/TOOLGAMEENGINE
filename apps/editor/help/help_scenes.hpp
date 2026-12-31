// Ajuda da troca de cenas no jogo: espera, minigame e fade.
#pragma once
#include "help_types.hpp"

namespace editor {

inline HelpTopic helpSceneChange() {
  return {"scene_change", "Scripts", "Change scenes, loading screens and minigames", "Trocar de cena, telas de espera e minigames",
R"H(# The basics
Two commands. The first gets a scene ready in the background, the second goes to it.
```
#include "tool/core/easy.hpp"
loadScene("Cave");            // only prepares
changeSceneOnLoad("Cave");    // goes when it is ready
```
You can use the name or the position in the Scenes window: changeSceneOnLoad(2).
Everything else is optional. Write only what you want, in this order:
```
changeSceneOnLoad("Cave", {
  .miniScene = "Jump",   // a small scene to play during the load
  .image = "cover",      // or a picture: Assets/Images/cover.png
  .music = "chapter4",   // Assets/Sounds/chapter4.wav, mp3, ogg or flac
  .fade = Black,         // or White, or Black.lasting(1)
  .leaveTime = 0.5f,     // time for your own animation
  .minTime = 3});        // the picture stays at least this long
```
# Minigame during the load
1. Make a small scene, like any other.
2. Get it ready early: loadScene("Jump"); in ON_START.
3. Ask for the big one: loadScene("Cave", {.miniScene = "Jump"});
4. In the minigame, call changeSceneOnLoad(); when the player may leave. sceneReady() tells if the big scene is loaded.
# Your animation instead of the fade
With .leaveTime, the scene gets the event "scene_leaving" and that time to animate. The new scene gets "scene_entered".
# Advanced
- Variables made with game("coins") go to the next scene. Sounds of the old scene stop.
- Stop always returns to the scene you were editing. Saving during Play also saves that scene, never the one running.
- Changes made in Settings while another scene runs are lost on Stop.
- A scene that does not exist gives TOOL-S014 and the game goes on where it is.
- In the Narrative, use the actions scene_load and scene_change. Ex: Cave|miniScene=Jump|fade=black)H",
R"H(# O básico
São dois comandos. O primeiro deixa a cena pronta em segundo plano, o segundo vai para ela.
```
#include "tool/core/easy.hpp"
loadScene("Caverna");            // só prepara
changeSceneOnLoad("Caverna");    // vai quando estiver pronta
```
Vale o nome ou a posição na janela Cenas: changeSceneOnLoad(2).
Todo o resto é opcional. Escreva só o que quiser, nesta ordem:
```
changeSceneOnLoad("Caverna", {
  .miniScene = "Pulo",   // uma cena pequena para jogar durante a carga
  .image = "capa",       // ou uma imagem: Assets/Images/capa.png
  .music = "capitulo4",  // Assets/Sounds/capitulo4.wav, mp3, ogg ou flac
  .fade = Black,         // ou White, ou Black.lasting(1)
  .leaveTime = 0.5f,     // tempo para a sua própria animação
  .minTime = 3});        // a imagem fica pelo menos esse tempo
```
# Minigame durante a carga
1. Faça uma cena pequena, como qualquer outra.
2. Deixe-a pronta cedo: loadScene("Pulo"); no ON_START.
3. Peça a grande: loadScene("Caverna", {.miniScene = "Pulo"});
4. No minigame, chame changeSceneOnLoad(); quando o jogador puder sair. sceneReady() diz se a cena grande carregou.
# A sua animação no lugar do fade
Com .leaveTime, a cena recebe o evento "scene_leaving" e esse tempo para animar. A cena nova recebe "scene_entered".
# Avançado
- Variáveis feitas com game("moedas") passam para a próxima cena. Os sons da cena antiga param.
- O Stop sempre volta à cena que você editava. Salvar durante o Play também salva essa cena, nunca a que está rodando.
- Mudanças feitas em Settings enquanto outra cena roda se perdem no Stop.
- Cena que não existe dá TOOL-S014 e o jogo continua onde está.
- No Narrative, use as ações scene_load e scene_change. Ex: Caverna|miniScene=Pulo|fade=black)H"};
}

inline std::vector<HelpTopic> helpSceneTopics() { return {helpSceneChange()}; }

}  // namespace editor
