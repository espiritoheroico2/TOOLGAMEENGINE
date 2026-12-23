// scene_logic.hpp - Codigo da cena + execucao do Narrative Controller durante o Play.
//   Toda cena tem: um grafo (Assets/Narrative/<cena>.narr.json) e um codigo (.js) que o chama. O Play compila o grafo e o executa
//   com os gatilhos Start / Update / Create(objeto) e os blocos SavePoint/LoadPoint; botoes da UI disparam eventos com o mesmo nome.
#pragma once
#include "editor_state.hpp"

namespace editor {

inline std::string sceneGraphRel(const std::string& scene) { return "Assets/Narrative/" + scene + ".narr.json"; }
inline std::string sceneScriptRel(const std::string& scene) { return "Assets/Scripts/Scenes/" + scene + ".scene.tool.js"; }

} // namespace editor
