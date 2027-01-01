#pragma once

// Reticulas do Canvas durante o Play (canvas_hud_play.cpp).

#include "tool/ecs/world.hpp"

#include <string>
#include <vector>

namespace editor {
struct Editor;
}

namespace editor::canvas_hud_play {

// Uma vez por quadro do jogo. `cams` = Editor::principalCameras().
void step(Editor& ed, const std::vector<tool::Entity>& cams, float dt);
// Pedido de um script: op 0 = tiro (abre), 1 = mirando (value > 0). Falso = nao existe essa reticula.
bool command(Editor& ed, const std::string& canvas, const std::string& element, int op, float value);

}  // namespace editor::canvas_hud_play
