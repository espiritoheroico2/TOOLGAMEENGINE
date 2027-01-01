#pragma once
// Logo da Malus na abertura: roda antes de ajustes, placa de video, tela de projetos e cena.
#include "splash_state.hpp"

namespace editor {

// Bloqueia por cerca de 2 segundos. Clique ou tecla pula; fechar a janela pula e o pedido segue para o editor.
inline void runBootSplash(SDL_Window* window, SDL_Renderer* renderer) {
  SplashState splash;
  splash.reset(true);
  splash_ui::Overlay overlay;
  overlay.startPreload();
  sui::TextAtlasSet text;
  text.load("assets/fonts/Xmind-Regular.ttf", SDL_GetWindowDisplayScale(window));
  sui::SpriteUiSdlRenderer sdl;
  sdl.setTextSet(&text);
  Uint64 before = SDL_GetTicksNS();
  while (!splash.done()) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_KEY_DOWN) splash.skip();
      if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) { splash.skip(); SDL_PushEvent(&e); break; }
    }
    if (splash.done()) break;
    const Uint64 now = SDL_GetTicksNS();
    // O relogio so anda com o logo pronto, senao o disco lento comeria a abertura.
    if (overlay.initTried) splash.advance(std::min(0.05f, static_cast<float>(now - before) * 1e-9f));
    before = now;
    SDL_SetRenderDrawColor(renderer, 8, 8, 10, 255);
    SDL_RenderClear(renderer);
    overlay.ensureLogo(renderer, sdl);
    if (!overlay.draw(renderer, window, sdl, text, splash)) { tool::logWarn(std::string("Splash render failed: ") + SDL_GetError()); break; }
    SDL_RenderPresent(renderer);
    SDL_Delay(8);
  }
  SDL_SetRenderDrawColor(renderer, 8, 8, 10, 255);
  SDL_RenderClear(renderer);
  SDL_RenderPresent(renderer);
}

}  // namespace editor
