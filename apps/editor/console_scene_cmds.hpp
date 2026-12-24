// ToolEngine Editor - comandos de console para cena e objeto: so a declaracao; o corpo esta em console_scene_cmds.cpp.
#pragma once

#include "console_cmd.hpp"

namespace editor {
struct Editor;
}  // namespace editor

namespace editor::scene_cmds {

// Registra os comandos de cena (ordem fixa: cena, objeto, transform, componente, selecao, undo).
void registerSceneCommands(console_cmd::Registry& reg, Editor& ed);

// Propriedades dos componentes e tags (console_prop_cmds.cpp).
void registerPropCommands(console_cmd::Registry& reg, Editor& ed);

}  // namespace editor::scene_cmds
