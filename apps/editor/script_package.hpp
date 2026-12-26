// Quais scripts o jogo usa: os das cenas, ja com os valores editados no Inspector (cada valor diferente e um texto diferente).
#pragma once
#include <string>
#include <vector>

namespace editor {

class Project;

std::vector<std::string> sceneScriptSources(const Project& project);

}  // namespace editor
