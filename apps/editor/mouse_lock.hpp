// mouse_lock.hpp - mouse preso no jogo (tool::lockMouse): o cursor some e o movimento nao para na borda da janela.
#pragma once
#include <SDL3/SDL.h>

namespace editor {

// Quem pede e o script; quem manda e o jogador: Esc solta, e um clique na imagem do jogo prende de novo.
class MouseLock {
public:
  [[nodiscard]] bool held() const { return held_; }

  // Uma vez por quadro. wanted = o jogo roda, sem pausa, e um script pediu. Verdadeiro quando mudou.
  bool update(bool wanted) {
    if (!wanted) released_ = false;
    const bool on = wanted && !released_;
    const bool changed = on != held_;
    held_ = on;
    return changed;
  }

  // Verdadeiro = o evento e so do jogo. O cursor parado podia estar em cima do botao Stop, e o tiro apertaria o botao.
  // O soltar do botao passa, para fechar um clique que comecou antes de prender.
  bool takes(const SDL_Event& e, bool overGame) {
    if (held_ && e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) { released_ = true; return false; }
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && released_ && overGame) released_ = false;
    return held_ && (e.type == SDL_EVENT_MOUSE_MOTION || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_WHEEL);
  }

private:
  bool held_ = false, released_ = false;
};

inline MouseLock& mouseLock() {
  static MouseLock m;
  return m;
}

}  // namespace editor
