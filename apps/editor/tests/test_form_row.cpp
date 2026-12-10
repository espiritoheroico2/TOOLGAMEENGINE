// Q-209: largura de rotulo e controle da linha de formulario (Settings e Inspector), sem janela.
#include "form_row.hpp"

#include <cstdio>

namespace {
int run = 0, failed = 0;
void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr); }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)
bool near(float a, float b) { return a - b < 0.01f && b - a < 0.01f; }

using namespace editor::form_row;
}  // namespace

int main() {
  const float pad = 8.f, minL = 80.f, maxC = 360.f;

  // Rotulo = maior rotulo medido + folga, entre o minimo e 50% da largura.
  CHECK(near(split(600.f, 150.f, pad, minL, maxC).labelW, 158.f));
  CHECK(near(split(600.f, 20.f, pad, minL, maxC).labelW, 80.f));      // rotulos curtos: minimo
  CHECK(near(split(400.f, 900.f, pad, minL, maxC).labelW, 200.f));    // rotulo enorme: 50% da largura
  CHECK(near(split(100.f, 20.f, pad, minL, maxC).labelW, 50.f));      // janela estreita: 50% vence o minimo

  // Esticar a janela: o rotulo cresce primeiro (ate caber inteiro); o controle para no maximo.
  const Split narrow = split(400.f, 250.f, pad, minL, maxC);   // rotulo 200 (cortado), controle 200
  const Split mid = split(520.f, 250.f, pad, minL, maxC);      // rotulo 258 (cabe), controle 262
  const Split wide = split(1500.f, 250.f, pad, minL, maxC);    // rotulo 258, controle parado em 360
  CHECK(near(narrow.labelW, 200.f) && near(narrow.controlW, 200.f));
  CHECK(near(mid.labelW, 258.f) && near(mid.controlW, 262.f));
  CHECK(near(wide.labelW, 258.f) && near(wide.controlW, maxC));
  CHECK(wide.labelW >= mid.labelW && mid.labelW >= narrow.labelW);
  CHECK(near(split(1500.f, 250.f, pad, minL, maxC).controlW, split(1200.f, 250.f, pad, minL, maxC).controlW));

  // Largura nunca negativa.
  CHECK(split(0.f, 100.f, pad, minL, maxC).controlW >= 0.f);

  // Medidor: o maior rotulo do quadro vale no proximo; avisa quando mudou (para pedir outro quadro).
  {
    LabelWidths w;
    CHECK(near(w.widest(), 0.f));
    w.note(120.f);
    w.note(300.f);
    w.note(40.f);
    CHECK(near(w.widest(), 0.f));    // ainda vale o quadro anterior
    CHECK(w.endFrame());             // mudou: 0 -> 300
    CHECK(near(w.widest(), 300.f));
    w.note(300.f);
    CHECK(!w.endFrame());            // igual: sem quadro extra
    CHECK(w.endFrame());             // quadro sem rotulos: volta a 0 (mudou)
    CHECK(near(w.widest(), 0.f));
  }

  std::printf("form row: %d/%d checks passed\n", run - failed, run);
  return failed == 0 ? 0 : 1;
}
