// Mouse preso no jogo (mouse_lock.hpp). Sem janela. Roda como Editor.MouseLock.
#include "mouse_lock.hpp"

#include <cstdio>

static int gFails = 0;
static void check(bool ok, const char* what) {
  if (!ok) { ++gFails; std::printf("FALHOU: %s\n", what); }
}

int main() {
  editor::MouseLock m;
  SDL_Event down{}, up{}, move{}, esc{};
  down.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  up.type = SDL_EVENT_MOUSE_BUTTON_UP;
  move.type = SDL_EVENT_MOUSE_MOTION;
  esc.type = SDL_EVENT_KEY_DOWN; esc.key.key = SDLK_ESCAPE;

  check(!m.takes(down, true) && !m.held(), "solto: o evento segue para os paineis");
  check(m.update(true) && m.held() && !m.update(true), "prende uma vez quando o script pede");
  check(m.takes(down, false) && m.takes(move, false) && !m.takes(up, false), "preso: clique e movimento sao so do jogo; o soltar passa");
  check(!m.takes(esc, false) && m.update(true) && !m.held(), "Esc solta, mesmo com o script pedindo");
  check(!m.takes(down, false) && !m.update(true), "clique fora do jogo nao prende");
  check(!m.takes(down, true) && m.update(true) && m.held(), "clique na imagem do jogo prende de novo");
  m.takes(esc, false);
  check(m.update(false) && m.update(true), "um Play novo nao herda o Esc do anterior");
  std::printf("mouse lock: %d falha(s)\n", gFails);
  return gFails;
}
