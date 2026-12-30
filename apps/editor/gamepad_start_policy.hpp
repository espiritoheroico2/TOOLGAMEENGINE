#pragma once
// Quando o editor sobe o subsistema de gamepad (BUG-387): Play, Input Map ou modo player.
// Funcao pura, sem SDL, para o teste cobrir as combinacoes.
namespace editor {

inline bool gamepadStartNeeded(bool playing, bool showInputMap, bool playerMode) {
  return playing || showInputMap || playerMode;
}

}  // namespace editor
