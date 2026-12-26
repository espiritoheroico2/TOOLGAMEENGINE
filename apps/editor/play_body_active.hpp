// play_body_active.hpp - Quem entra, sai ou muda de tamanho na fisica com o Play andando.
//
// startPhysics cria os corpos da cena. Depois dele, objeto ativado, desativado, copiado ou com componente de fisica
// novo passa por aqui. Quem move um corpo continua usando play_body_sync.hpp.
#pragma once
#include "editor_state.hpp"

namespace editor {

// Uma vez por quadro, antes dos Tools e da simulacao. Sem mudanca nos componentes, so compara as versoes deles.
void syncPlayBodies(Editor& ed);
void markPlayBodiesSynced(Editor& ed);           // fim de startPhysics: os corpos ja estao em dia

// A escala do objeto mudou: refaz o colisor e a inercia. Objeto sem corpo: nada acontece.
void resizeBody(Editor& ed, tool::Entity e);

// Mostra o erro da Newtoon uma vez, ate ele mudar.
void reportPhysicsError(PlayRuntime& play);

}  // namespace editor
