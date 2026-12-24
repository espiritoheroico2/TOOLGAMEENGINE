// Teste do contorno da selecao (silhouette.hpp): forma, buraco, borda da vista, objeto minusculo e tempo.
#include "silhouette.hpp"

#include <chrono>
#include <cstdio>
#include <limits>

namespace sl = editor::silhouette;

static int gChecks = 0, gFails = 0;
#define CHECK(c) do { ++gChecks; if (!(c)) { ++gFails; std::printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)

static void quad(sl::Mask& m, float x0, float y0, float x1, float y1) {
  m.triangle({x0, y0}, {x1, y0}, {x1, y1});
  m.triangle({x0, y0}, {x1, y1}, {x0, y1});
}

static float length(const std::vector<sl::Line>& ls) {
  float s = 0.f;
  for (const auto& l : ls) s += std::hypot(l.b.x - l.a.x, l.b.y - l.a.y);
  return s;
}

int main() {
  { sl::Mask m(400, 300); CHECK(sl::outline(m).empty()); }
  {   // retangulo: poucas linhas, no lugar certo, sem a diagonal entre os dois triangulos
    sl::Mask m(400, 300);
    quad(m, 100, 80, 300, 220);
    const auto ls = sl::outline(m);
    CHECK(ls.size() >= 4 && ls.size() <= 10);
    CHECK(std::fabs(length(ls) - 680.f) < 25.f);
    for (const auto& l : ls)
      for (const sl::P p : {l.a, l.b}) {
        const float dx = std::min(std::fabs(p.x - 100.f), std::fabs(p.x - 300.f)), dy = std::min(std::fabs(p.y - 80.f), std::fabs(p.y - 220.f));
        CHECK(std::min(dx, dy) <= 3.f);
      }
  }
  {   // duas pecas separadas e um buraco: cada borda aparece
    sl::Mask m(400, 300);
    quad(m, 20, 20, 60, 60);
    quad(m, 200, 20, 240, 60);
    CHECK(std::fabs(length(sl::outline(m)) - 320.f) < 40.f);
    sl::Mask r(400, 300);   // moldura de 100..300 com furo 150..250
    quad(r, 100, 50, 300, 100); quad(r, 100, 200, 300, 250); quad(r, 100, 100, 150, 200); quad(r, 250, 100, 300, 200);
    CHECK(std::fabs(length(sl::outline(r)) - 1200.f) < 60.f);
  }
  {   // objeto maior que a vista: nada para contornar; meio fora: sem linha na borda
    sl::Mask all(400, 300);
    quad(all, -5000, -5000, 5000, 5000);
    CHECK(sl::outline(all).empty());
    sl::Mask half(400, 300);
    quad(half, -100, 100, 200, 200);
    for (const auto& l : sl::outline(half)) CHECK(!(l.a.x < 3.f && l.b.x < 3.f));
  }
  { sl::Mask m(400, 300); m.triangle({200, 150}, {200.4f, 150}, {200, 150.4f}); CHECK(!sl::outline(m).empty()); }   // longe: ainda se ve
  { sl::Mask m(400, 300); m.triangle({50, 50}, {350, 50.3f}, {50, 50.2f}); CHECK(!sl::outline(m).empty()); }        // plano visto de lado
  {   // valores invalidos e enormes nao quebram
    sl::Mask m(400, 300);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    m.triangle({nan, 0}, {10, nan}, {0, 10});
    m.triangle({-1e9f, -1e9f}, {1e9f, 0}, {0, 1e9f});
    CHECK(sl::outline(m).size() < 1000);
  }
  {   // 100 mil triangulos em 1080p
    sl::Mask m(1920, 1080);
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 100000; ++i) {
      const float a = static_cast<float>(i) * 0.0123f, r = 300.f + 80.f * std::sin(a * 7.f), x = 960.f + r * std::cos(a), y = 540.f + r * std::sin(a);
      m.triangle({x, y}, {x + 6.f, y}, {x, y + 6.f});
    }
    const auto ls = sl::outline(m);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("silhouette: 100000 triangles, %.2f ms, %zu lines\n", ms, ls.size());
    CHECK(ms < 100.0);
  }
  std::printf("silhouette: %d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
