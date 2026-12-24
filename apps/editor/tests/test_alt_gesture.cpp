// Gesto do Alt na Scene (alt_gesture.hpp): toque liga o modo livre, segurar so olha em volta. Sem janela.
// Roda no ctest como Editor.AltGesture.
#include "alt_gesture.hpp"

#include <cstdio>

namespace {

int run = 0;
int failed = 0;

void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr); }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)

using editor::alt_gesture::Gesture;
using editor::alt_gesture::Result;

Gesture Pressed() { Gesture g; g.press(10.0); return g; }

}  // namespace

// Sair do modo livre com Alt funciona mesmo com o mouse fora da Scene; entrar, nao.
void TestLeavingDoesNotNeedHover() {
  CHECK(editor::alt_gesture::canPress(false, true));
  CHECK(editor::alt_gesture::canPress(true, false));
  CHECK(!editor::alt_gesture::canPress(false, false));
}

int main() {
  TestLeavingDoesNotNeedHover();
  { Gesture g; CHECK(g.frame(1.0, 5.f, 5.f, false, true, true) == Result::None && !g.active()); }   // sem apertar, nada
  { Gesture g = Pressed();   // toque
    CHECK(g.active() && g.frame(10.05, 1.f, 1.f, false, true, true) == Result::None);
    CHECK(g.frame(10.1, 0.f, 0.f, false, false, true) == Result::KeepFlying && !g.active()); }
  { Gesture g = Pressed();   // apertou e soltou no mesmo quadro
    CHECK(g.frame(10.0, 0.f, 0.f, false, false, true) == Result::KeepFlying); }
  { Gesture g = Pressed();   // segurar sem mexer o mouse
    CHECK(g.frame(10.5, 0.f, 0.f, false, true, true) == Result::None);
    CHECK(g.frame(10.6, 0.f, 0.f, false, false, true) == Result::StopLooking); }
  { Gesture g = Pressed();   // rapido, mas com o mouse em movimento
    CHECK(g.frame(10.05, 20.f, 0.f, false, true, true) == Result::None);
    CHECK(g.frame(10.1, 0.f, 0.f, false, false, true) == Result::StopLooking); }
  { Gesture g = Pressed();   // Alt+Tab: a janela perde o teclado com o Alt ainda apertado
    CHECK(g.frame(10.05, 0.f, 0.f, false, true, false) == Result::StopLooking && !g.active()); }
  { Gesture g = Pressed();   // Alt+Tab em que o "soltar" chega junto com a perda de foco
    CHECK(g.frame(10.05, 0.f, 0.f, false, false, false) == Result::StopLooking); }
  { Gesture g = Pressed();   // outra tecla ou botao no meio: nao e toque
    CHECK(g.frame(10.05, 0.f, 0.f, true, true, true) == Result::None);
    CHECK(g.frame(10.1, 0.f, 0.f, false, false, true) == Result::StopLooking); }
  { Gesture g = Pressed(); g.cancel(); CHECK(g.frame(10.1, 0.f, 0.f, false, false, true) == Result::None); }
  { Gesture g = Pressed();   // o segundo gesto nao herda nada do primeiro
    (void)g.frame(11.0, 50.f, 50.f, true, false, true);
    g.press(20.0);
    CHECK(g.frame(20.1, 0.f, 0.f, false, false, true) == Result::KeepFlying); }
  std::printf("alt gesture: %d checks, %d failed\n", run, failed);
  return failed == 0 ? 0 : 1;
}
