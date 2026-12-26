#pragma once

// Fechar o editor sem perder a cena. closeSaving e a unica gravacao da saida; quem a chama:
//   - a pessoa (menu e X): stepQuit, um quadro depois do "Sair"; se nao gravou, pergunta de novo;
//   - as saidas automaticas (--frames, --console-script, bancada): finishQuit, depois do laco.
#include "editor_menu_controller.hpp"
#include "editor_persistence.hpp"

namespace editor {

struct QuitState {
  bool wants = false;     // a pessoa confirmou "Sair"
  bool settled = false;   // ja gravou, ou escolheu sair sem salvar
  bool failed = false;    // saiu sem gravar e ninguem escolheu isso: vira codigo de saida
};

inline bool closeSaving(Editor& ed) {
  bool ok = ed.saveScene();   // a falha ja sai no Console com o TOOL-xxx
  if (!sprite_doc::settle(ed.spriteDoc, [](const fs::path& p, const std::string& text) { return writeTextFile(p, text); })) {
    ed.statusLine = "Sprite file save failed: " + ed.spriteDoc.pending.begin()->first.string();
    ok = false;
  }
  const std::string keepErr = ok ? std::string{} : ed.statusLine;   // falha local de settings nao esconde o erro da cena/sprite
  saveSettings(ed);
  if (!ok) ed.statusLine = keepErr;
  ed.themeDirty = ed.langDirty = ed.settingsDirty = false;
  return ok;
}

// Uma vez por quadro. `saves` falso (jogo exportado, headless) fecha sem gravar.
inline void stepQuit(Editor& ed, QuitState& q, bool& quit, bool saves, const ConfirmFn& ask) {
  if (!q.wants || quit) return;
  q.wants = false;
  if (!saves) { quit = true; return; }
  const bool ok = closeSaving(ed);
  if (ok || !ask) { q.settled = true; q.failed = !ok; quit = true; return; }
  ask(T("The scene was not saved"), ed.statusLine, T("Exit without saving"), T("Go back"), [&q, &quit] { q.settled = quit = true; }, true);
  ed.requestFrame();
}

inline void finishQuit(Editor& ed, QuitState& q, bool saves) {
  if (saves && !q.settled) q.failed = !closeSaving(ed);
}

}  // namespace editor
