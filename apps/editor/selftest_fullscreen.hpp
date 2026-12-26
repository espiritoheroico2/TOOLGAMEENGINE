// Autoteste da tela cheia com o Play de verdade e o painel do jogo (o resto esta em tests/test_game_fullscreen.cpp).
#pragma once

#include "editor_state.hpp"
#include "game_view_panel.hpp"

namespace editor {

template <class Check>
inline void runFullscreenChecks(Editor& ed, Check&& check) {
  bool full = false;
  int width = 1280, height = 720;
  const FullscreenWindow win{[&](bool on) { full = on; return true; }, [&] { return full; },
                             [&](int& w, int& h, bool& m) { w = width; h = height; m = false; },
                             [&](int w, int h) { width = w; height = h; }};
  GameFullscreen& fs = gameFullscreen();
  const auto step = [&] { (void)fs.update(win, {ed.playing, ed.sceneLoads, false, 500.f, 0.0}); };
  fs.toggle();
  step();
  check(!ed.playing && fs.armed() && !full, "fullscreen: the button arms without starting Play");
  ed.startPlay();
  step();
  check(ed.playing && fs.on() && full, "fullscreen: starting Play enters fullscreen when armed");
  SDL_Event esc{};
  esc.type = SDL_EVENT_KEY_DOWN;
  esc.key.key = SDLK_ESCAPE;
  check(fullscreenEscape(esc), "fullscreen: Escape is consumed");
  step();
  check(!fs.on() && !full && ed.playing, "fullscreen: Escape leaves and the game keeps playing");
  check(!fullscreenEscape(esc), "fullscreen: Escape in a window goes on to the game");
  fs.toggle();
  step();
  ed.stopPlay();
  step();
  check(!fs.on() && !fs.armed() && !full, "fullscreen: Stop leaves");

  // Botao da UI do jogo com o painel ocupando a janela inteira: o clique chega a acao.
  namespace gp = game_view_panel;
  sui::TextAtlasSet text;
  text.load("", 1.f);
  sui::SpriteUiSdlRenderer suiSdl;
  gp::GamePanel panel{text, suiSdl};
  SDL_Surface* surf = SDL_CreateSurface(1920, 1080, SDL_PIXELFORMAT_RGBA32);
  SDL_Renderer* sdl = surf ? SDL_CreateSoftwareRenderer(surf) : nullptr;
  gp::Values v;
  v.shown = v.player = v.playing = true;
  gp::Cell cell;
  cell.box = {0.f, 0.f, 1920.f, 1080.f};
  cell.hits.push_back({{900.f, 500.f}, {1020.f, 560.f}, "vida.cura"});
  v.cells.push_back(std::move(cell));
  panel.setBody({0.f, 0.f, 1920.f, 1080.f});
  SDL_Event click{};
  click.button.button = SDL_BUTTON_LEFT;
  click.button.x = 960.f;
  click.button.y = 530.f;
  click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  panel.handleEvent(click);
  click.type = SDL_EVENT_MOUSE_BUTTON_UP;
  panel.handleEvent(click);
  gp::Requests out;
  if (sdl) panel.draw(sdl, v, out);
  check(out.screen.clicks.size() == 1 && out.screen.clicks[0] == "vida.cura", "fullscreen: a Canvas button click hits the button");
  // Um dedo de verdade chega duas vezes: por touch() e como o mouse que o SDL cria dele. So pode contar uma.
  using Kind = game_pointers::Event::Kind;
  out = {};
  click.button.which = SDL_TOUCH_MOUSEID;
  click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  panel.handleEvent(click);
  panel.touch({Kind::Down, 1, 960.f, 530.f});
  if (sdl) panel.draw(sdl, v, out);
  check(out.heldActions.size() == 1 && out.screen.pressed.size() == 1, "fullscreen: a finger on a Canvas button counts once");
  out = {};
  click.type = SDL_EVENT_MOUSE_BUTTON_UP;
  panel.handleEvent(click);
  panel.touch({Kind::Up, 1, 960.f, 530.f});
  if (sdl) panel.draw(sdl, v, out);
  check(out.heldActions.empty() && out.screen.clicks.size() == 1, "fullscreen: lifting the finger clicks once and lets go");
  if (sdl) SDL_DestroyRenderer(sdl);
  if (surf) SDL_DestroySurface(surf);
}

}  // namespace editor
