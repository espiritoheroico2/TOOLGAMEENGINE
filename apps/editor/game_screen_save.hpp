#pragma once

#include "editor_state.hpp"

// Tela do jogo: fica no projeto (vai no jogo exportado) e nas configuracoes do editor (padrao de projeto antigo).
inline void saveGameScreen(editor::Editor& ed) {
  if (!ed.projSettings.save(ed.project)) tool::debug().report("TOOL-E019", tool::Severity::Error, "Could not save the game screen in project.json: " + ed.project.root.string());
  ed.settingsDirty = true;
  ed.requestViews();
}
