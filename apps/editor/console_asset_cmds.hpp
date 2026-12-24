// Comandos de material (mat.*) e de assets (asset.*) do Console e do MCP.
#pragma once

#include "console_cmd.hpp"

#include <string>

namespace editor {
struct Editor;
namespace mcp_files { class FileUndoStack; }

namespace asset_cmds {

// `undo` e a pilha de file.undo: arquivo criado, alterado ou apagado aqui volta por ela.
void registerCommands(console_cmd::Registry& reg, Editor& ed, mcp_files::FileUndoStack& undo);

// Um arquivo do projeto mudou no disco: os caches esquecem dele e as listas se refazem.
void forgetFile(Editor& ed, const std::string& rel);

}  // namespace asset_cmds
}  // namespace editor
