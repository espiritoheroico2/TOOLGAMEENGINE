// Estado da tela cheia do jogo (game_fullscreen.hpp) com uma janela falsa. Sem SDL. Roda no ctest como Editor.GameFullscreen.
#include "game_fullscreen.hpp"
#include <cstdio>

namespace {
int run = 0, failed = 0;
const char* current = "";
#define CHECK(x) do { ++run; if (!(x)) { ++failed; std::printf("FAIL %s:%d %s\n", current, __LINE__, #x); } } while (0)

using FS = editor::GameFullscreen;
using A = editor::FullscreenAction;

struct FakeWindow {
  bool full = false, refuse = false, maximized = false;
  int w = 1280, h = 720, sets = 0, sizes = 0;
  editor::FullscreenWindow fns() {
    return {[this](bool on) { ++sets; if (refuse && on) return false; full = on; if (on) { w = 1920; h = 1080; } return true; },
            [this] { return full; },
            [this](int& ow, int& oh, bool& m) { ow = w; oh = h; m = maximized; },
            [this](int nw, int nh) { ++sizes; w = nw; h = nh; }};
  }
};

editor::FullscreenFrame playing(double now = 0.0, float mouseY = 500.f) { return {true, 1u, false, mouseY, now}; }

// Fora do Play: arma, nao inicia Play; ao iniciar Play entra em tela cheia.
void enter(FS& fs, FakeWindow& win) {
  if (!fs.armed() && !fs.on()) fs.toggle();
  CHECK(fs.update(win.fns(), {false, 1u, false, 500.f, 0.0}) == A::None);
  CHECK(fs.armed() && !win.full && !fs.on());
  CHECK(fs.update(win.fns(), playing()) == A::None);
  CHECK(fs.on() && win.full);
}
}  // namespace

int main() {
  {
    current = "fullscreen_escape_leaves_and_keeps_playing";
    FS fs; FakeWindow win;
    CHECK(!fs.consumeEsc());   // desligada: o Esc segue para o editor
    enter(fs, win);
    CHECK(fs.consumeEsc());
    CHECK(fs.update(win.fns(), playing()) == A::None);   // nao pede Stop
    CHECK(!fs.on() && !win.full);
  }
  {
    current = "fullscreen_ends_on_stop";
    FS fs; FakeWindow win;
    enter(fs, win);
    fs.update(win.fns(), {false, 1u, false, 500.f, 1.0});
    CHECK(!fs.on() && !win.full);
    enter(fs, win);
    fs.update(win.fns(), {true, 1u, true, 500.f, 1.0});   // erro de script
    CHECK(!fs.on() && !win.full);
    enter(fs, win);
    fs.update(win.fns(), {true, 2u, false, 500.f, 1.0});   // troca de cena
    CHECK(!fs.on() && !win.full);
    enter(fs, win);
    fs.requestExit();   // botao Sair da barra
    fs.update(win.fns(), playing());
    CHECK(!fs.on());
  }
  {
    current = "fullscreen_restores_window_size";
    FS fs; FakeWindow win;
    win.w = 1234; win.h = 567;
    enter(fs, win);
    fs.requestExit();
    fs.update(win.fns(), playing());
    CHECK(win.w == 1234 && win.h == 567);
    win.maximized = true;   // maximizada: o sistema devolve sozinho, mexer no tamanho tiraria a maximizacao
    const int before = win.sizes;
    enter(fs, win);
    fs.requestExit();
    fs.update(win.fns(), playing());
    CHECK(win.sizes == before);
  }
  {
    current = "fullscreen_survives_device_reset";
    FS fs; FakeWindow win;
    win.w = 800; win.h = 600;
    enter(fs, win);
    win.full = false;   // a troca de dispositivo derrubou a tela cheia
    CHECK(fs.update(win.fns(), playing()) == A::None);
    CHECK(fs.on() && win.full);
    fs.requestExit();
    fs.update(win.fns(), playing());
    CHECK(win.w == 800 && win.h == 600);   // o tamanho guardado e o da primeira entrada
    enter(fs, win);
    win.full = false; win.refuse = true;
    CHECK(fs.update(win.fns(), playing()) == A::Failed);
    CHECK(!fs.on());
  }
  {
    current = "armed_outside_play_and_escape";
    FS fs; FakeWindow win;
    fs.toggle();
    CHECK(fs.armed() && fs.state() == FS::State::Armed);
    CHECK(fs.update(win.fns(), {false, 1u, false, 500.f, 0.0}) == A::None);
    CHECK(fs.armed() && !win.full);
    // Esc em Armed nao e consumido pelo Fullscreen (segue para o editor) e mantem o estado armado.
    CHECK(!fs.consumeEsc());
    CHECK(fs.armed() && fs.state() == FS::State::Armed);
    // Segundo clique desarma para Off.
    fs.toggle();
    CHECK(!fs.armed() && fs.state() == FS::State::Off);
    // Durante Play: toggle entra em On, segundo toggle sai para Off mantendo Play.
    fs.toggle();
    CHECK(fs.update(win.fns(), playing()) == A::None);
    CHECK(fs.on() && win.full);
    fs.toggle();
    CHECK(fs.update(win.fns(), playing()) == A::None);
    CHECK(!fs.on() && !fs.armed() && !win.full);
  }
  {
    current = "sdl_refuses_and_play_fails";
    FS fs; FakeWindow win;
    win.refuse = true;
    fs.toggle();
    CHECK(fs.update(win.fns(), playing()) == A::Failed);
    CHECK(!fs.on() && !fs.armed() && !win.full);
  }
  {
    current = "bar_shows_at_top_and_hides";
    FS fs; FakeWindow win;
    enter(fs, win);
    CHECK(!fs.barVisible());
    fs.update(win.fns(), playing(10.0, 5.f));
    CHECK(!fs.barVisible());
    fs.update(win.fns(), playing(10.0, 3.f));
    CHECK(fs.barVisible());
    fs.update(win.fns(), playing(11.4, 500.f));
    CHECK(fs.barVisible());
    fs.update(win.fns(), playing(11.6, 500.f));
    CHECK(!fs.barVisible());
    fs.update(win.fns(), playing(20.0, 0.f));
    fs.update(win.fns(), playing(22.0, 20.f));   // ponteiro sobre a barra: ela fica
    CHECK(fs.barVisible());
    fs.requestExit();
    fs.update(win.fns(), playing(22.1));
    CHECK(!fs.barVisible());
  }
  std::printf("Editor.GameFullscreen: %d checks, %d failed\n", run, failed);
  return failed ? 1 : 0;
}
