// Testes sem janela: geometria do indicador circular de carregamento (load_spinner.hpp). Roda no ctest como Editor.LoadSpinner.
#include "load_spinner.hpp"

#include <cmath>
#include <cstdio>

namespace {
int gFailures = 0;
void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}
}  // namespace

int main() {
  using namespace editor::load_spinner;
  const Color t{0.2f, 0.2f, 0.2f, 1.f}, a{0.2f, 0.5f, 1.f, 1.f};
  {  // arco vazio ou raios invertidos: nada
    std::vector<Vert> v;
    ringArc(v, 0, 0, 5, 10, 1.f, 1.f, t);
    ringArc(v, 0, 0, 10, 5, 0.f, 3.f, t);
    Check(v.empty(), "arco sem varredura ou raios invertidos nao gera triangulos");
  }
  {  // anel completo: multiplo de 3, vertices entre os raios, cor repassada
    std::vector<Vert> v;
    ringArc(v, 100, 50, 8, 10, 0.f, 2.f * kPi, a);
    Check(!v.empty() && v.size() % 3 == 0, "anel completo: triangulos inteiros");
    bool inside = true;
    for (const Vert& p : v) {
      const float d = std::hypot(p.x - 100, p.y - 50);
      inside = inside && d > 7.99f && d < 10.01f && p.b == a.b;
    }
    Check(inside, "anel completo: vertices entre raio interno e externo");
    Check(v.size() == 64 * 6, "anel completo: 64 segmentos");
  }
  {  // build: trilho + arco, centrado, e o arco anda com o tempo
    const auto v0 = build(800, 600, 0.0, t, a);
    const auto v1 = build(800, 600, 0.5, t, a);
    Check(v0.size() % 3 == 0 && v0.size() > 64 * 6, "build: trilho e arco");
    Check(v0.size() == v1.size() && (v0.back().x != v1.back().x || v0.back().y != v1.back().y), "build: o arco gira com o tempo");
    float minX = 1e9f, maxX = -1e9f;
    for (const Vert& p : v0) { minX = std::min(minX, p.x); maxX = std::max(maxX, p.x); }
    Check(std::fabs((minX + maxX) * 0.5f - 400.f) < 1.f, "build: centrado na janela");
    Check(!build(10, 10, 0.0, t, a).empty(), "build: janela minuscula ainda desenha (raio minimo)");
  }
  {  // limitador de redesenho
    Throttle th;
    Check(th.due(10.0), "throttle: primeiro redesenho passa");
    Check(!th.due(10.01), "throttle: dentro de 1/30 s nao passa");
    Check(th.due(10.05), "throttle: depois de 1/30 s passa");
  }
  return gFailures == 0 ? 0 : 1;
}
