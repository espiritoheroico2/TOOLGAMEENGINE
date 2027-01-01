// Testes sem janela: geometria do simbolo da Malus na tela de carregamento (load_spinner.hpp). Roda no ctest como Editor.LoadSpinner.
#include "load_spinner.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
int gFailures = 0;
void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}
}  // namespace

namespace {
using namespace editor::load_spinner;

struct Box { float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; };
Box boxOf(const std::vector<Vert>& v) {
  Box b;
  for (const Vert& p : v) { b.x0 = std::min(b.x0, p.x); b.y0 = std::min(b.y0, p.y); b.x1 = std::max(b.x1, p.x); b.y1 = std::max(b.y1, p.y); }
  return b;
}

void cabeECentra() {   // PC, celular em pe e deitado, 4K e janela pequena
  const float sizes[][2] = {{800, 600}, {1920, 1080}, {1080, 2400}, {2400, 1080}, {3840, 2160}, {320, 200}};
  for (const auto& s : sizes) {
    const Layout l = layout(s[0], s[1]);
    const auto v = build(s[0], s[1], 0.3);
    const Box b = boxOf(v);
    Check(!v.empty() && v.size() % 3 == 0, "simbolo: triangulos inteiros");
    Check(std::fabs((b.x0 + b.x1) * 0.5f - s[0] * 0.5f) < 1.5f, "simbolo: centrado na horizontal");
    Check(b.x0 >= 0.f && b.x1 <= s[0] && b.y0 >= 0.f, "simbolo: cabe na tela");
    Check(l.textY > b.y1 && l.textY + l.textSize * 1.3f <= s[1], "nome fica embaixo do simbolo e dentro da tela");
    Check(std::fabs(b.y0 - (s[1] - (l.textY + l.textSize * 1.3f))) < 3.f, "simbolo e nome: margem igual em cima e embaixo");
  }
}

void acompanhaATela() {
  const Box a = boxOf(build(800, 600, 0.0)), b = boxOf(build(1600, 1200, 0.0));
  Check(std::fabs((b.y1 - b.y0) / (a.y1 - a.y0) - 2.f) < 0.03f, "simbolo dobra quando a janela dobra");
}

void coloridoEVivo() {
  const Color top = logoColor(104.f, 71.f, 0.0), low = logoColor(517.f, 544.f, 0.8);
  Check(top.b > top.r && low.r > low.b, "cor muda de um canto ao outro");
  const auto v0 = build(800, 600, 0.0), v1 = build(800, 600, 0.5);
  bool moved = false;
  for (std::size_t i = 0; i < v0.size() && i < v1.size(); ++i) moved = moved || std::fabs(v0[i].r - v1[i].r) > 0.02f;
  Check(v0.size() == v1.size() && moved, "a faixa de luz anda com o tempo");
  bool range = true;
  for (const Vert& p : v1) range = range && p.r >= 0.f && p.r <= 1.f && p.g >= 0.f && p.g <= 1.f && p.b >= 0.f && p.b <= 1.f;
  Check(range, "cores entre 0 e 1");
}

void limitador() {
  Throttle th;
  Check(th.due(10.0), "throttle: primeiro redesenho passa");
  Check(!th.due(10.01), "throttle: dentro de 1/30 s nao passa");
  Check(th.due(10.05), "throttle: depois de 1/30 s passa");
}
}   // namespace

int main() {
  cabeECentra();
  acompanhaATela();
  coloridoEVivo();
  limitador();
  return gFailures == 0 ? 0 : 1;
}
