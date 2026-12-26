// Mouse e varios dedos na tela do jogo (game_pointers.hpp): botoes do Canvas ao mesmo tempo, toque solto, cancelar.
// Sem janela. Roda como Editor.GamePointers.
#include "game_pointers.hpp"

#include <cstdio>
#include <string>
#include <vector>

static int g_fail = 0;
static void check(bool ok, const char* what) {
  if (!ok) { std::printf("FALHOU: %s\n", what); ++g_fail; }
}

namespace {

using namespace editor::game_pointers;
using K = Event::Kind;
using T = TouchEvent::Kind;

struct P { float x, y; };
struct Hit { P a, b; std::string action; };
struct Rect { float x, y, w, h; };
struct Cell { std::vector<Hit> hits; Rect image; };
using Cells = std::vector<Cell>;
using Names = std::vector<std::string>;

// Imagem de 200 x 100 em (10, 20); "andar" embaixo a esquerda, "jump" embaixo a direita.
Cells screen() {
  return {{{{{10, 90}, {40, 120}, "moveX+"}, {{180, 90}, {210, 120}, "jump"}}, {10, 20, 200, 100}}};
}

void twoFingersHoldTwoButtons() {
  const Cells c = screen();
  Pointers p;
  Out o;
  p.handle({K::Down, 1, 20, 100}, c, o);
  p.handle({K::Down, 2, 190, 100}, c, o);
  check(o.pressed == Names{"moveX+", "jump"} && p.held(c) == Names{"moveX+", "jump"}, "dois dedos seguram dois botoes");
  check(p.pressedIn(0) == std::vector<int>{0, 1}, "os dois botoes aparecem apertados");
  check(o.touches.empty(), "dedo num botao nao vira toque do jogo");
  p.handle({K::Up, 2, 190, 100}, c, o);
  check(o.clicks == Names{"jump"} && p.held(c) == Names{"moveX+"}, "soltar um clica nele e o outro segue apertado");
}

void clickNeedsTheSameButton() {
  const Cells c = screen();
  Pointers p;
  Out o;
  p.handle({K::Down, kMouse, 20, 100}, c, o);
  p.handle({K::Move, kMouse, 190, 100}, c, o);
  p.handle({K::Up, kMouse, 190, 100}, c, o);
  check(o.clicks.empty() && p.held(c).empty(), "apertar num e soltar no outro nao clica em nenhum");
}

void cancelNeverClicks() {
  const Cells c = screen();
  Pointers p;
  Out o;
  p.handle({K::Down, 1, 20, 100}, c, o);
  p.handle({K::Cancel, 1, 20, 100}, c, o);
  check(o.clicks.empty() && p.held(c).empty(), "dedo cancelado solta sem clicar");
  p.handle({K::Down, 1, 20, 100}, c, o);
  p.handle({K::Down, 2, 110, 50}, c, o);
  p.cancelAll(o);
  check(o.clicks.empty() && p.held(c).empty() && o.touches.size() == 2 && o.touches[1].kind == T::End, "cancelar tudo solta botao e toque");
}

void freeTouchIsNormalized() {
  const Cells c = screen();
  Pointers p;
  Out o;
  p.handle({K::Down, 5, 110, 45}, c, o);
  p.handle({K::Move, 5, 500, 70}, c, o);
  p.handle({K::Up, 5, 60, 20}, c, o);
  check(o.touches.size() == 4 && o.touches[0].kind == T::Begin && o.touches[0].x == 0.5f && o.touches[0].y == 0.25f, "o toque sai de 0 a 1 na imagem");
  check(o.touches.size() == 4 && o.touches[1].x == 1.f && o.touches[1].y == 0.5f, "fora da imagem o toque para na borda");
  check(o.touches.size() == 4 && o.touches[2].x == 0.25f && o.touches[3].kind == T::End && o.touches[3].id == 5, "a ultima posicao chega antes do fim");
  o = {};
  p.handle({K::Down, 6, 5, 5}, c, o);
  check(o.touches.empty(), "a faixa preta fora da imagem nao e do jogo");
}

void splitScreenUsesItsOwnImage() {
  Cells c = screen();
  c.push_back({{}, {210, 20, 200, 100}});
  Pointers p;
  Out o;
  p.handle({K::Down, 1, 310, 70}, c, o);
  p.handle({K::Move, 1, 110, 70}, c, o);
  check(o.touches.size() == 2 && o.touches[0].x == 0.5f && o.touches[1].x == 0.f, "tela dividida: vale a imagem onde o dedo comecou");
}

void vanishedButtonIsReleased() {
  Cells c = screen();
  Pointers p;
  Out o;
  p.handle({K::Down, 1, 190, 100}, c, o);
  c[0].hits.pop_back();
  check(p.held(c).empty(), "botao que saiu da tela deixa de contar");
  c = screen();
  p.handle({K::Down, 1, 190, 100}, c, o);
  c[0].hits[1].action = "outro";
  check(p.held(c).empty(), "botao que virou outro deixa de contar");
  p.handle({K::Up, 1, 190, 100}, c, o);
  check(o.clicks.empty(), "e soltar nele nao clica");
}

void lostUpDoesNotStick() {
  const Cells c = screen();
  Pointers p;
  Out o;
  p.handle({K::Down, 1, 20, 100}, c, o);
  p.handle({K::Down, 1, 190, 100}, c, o);
  check(p.held(c) == Names{"jump"}, "o mesmo dedo de novo larga o botao anterior");
}

}  // namespace

int main() {
  twoFingersHoldTwoButtons();
  clickNeedsTheSameButton();
  cancelNeverClicks();
  freeTouchIsNormalized();
  splitScreenUsesItsOwnImage();
  vanishedButtonIsReleased();
  lostUpDoesNotStick();
  if (g_fail == 0) std::printf("game_pointers: ok\n");
  return g_fail == 0 ? 0 : 1;
}
