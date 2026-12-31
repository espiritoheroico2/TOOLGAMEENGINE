// O que liga e desliga com uma cena durante o Play: fisica, animacao, sons, Narrative e scripts. Play, Stop e a troca de
// cena usam o mesmo caminho.
#pragma once
#include "editor_state.hpp"

namespace editor {

void startSceneSystems(Editor& ed);
void stopSceneSystems(Editor& ed);
// Objetos trocados: caches por malha, sondas de reflexo, historico de movimento e Entity Manager recomecam.
void resetSceneView(Editor& ed);
// Estado de jogo novo, guardando o que e do Play inteiro: retrato da cena editada, Configuration Canvas e a troca de cenas.
void keepOnlySnapshot(PlayRuntime& play);

}  // namespace editor
