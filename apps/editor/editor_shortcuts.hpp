#pragma once

// Atalhos do editor inteiro. `taken`: a janela sob o ponteiro (Sprite Editor, Mesh Editor) ja usou a tecla, e entao a
// cena nao recebe: um Ctrl+Z desfaz em um lugar so.
#include "editor_state.hpp"
#include "help_state.hpp"

#include <SDL3/SDL.h>

namespace editor {

inline void globalShortcut(Editor& ed, const SDL_KeyboardEvent& k, bool playerMode, bool taken, bool& quit) {
  if (playerMode && k.key == SDLK_ESCAPE) quit = true;   // jogo exportado: Esc fecha
  if (taken) return;
  const bool ctrl = (k.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0, shift = (k.mod & SDL_KMOD_SHIFT) != 0;
  if (!playerMode && ctrl && k.key == SDLK_S) ed.saveScene();
  if (ctrl && !shift && k.key == SDLK_Z) ed.undo();
  if (ctrl && (k.key == SDLK_Y || (shift && k.key == SDLK_Z))) ed.redo();
  if (k.key == SDLK_F1) openHelp("start");   // o topico de cada janela vem do "?" da moldura
}

}  // namespace editor
