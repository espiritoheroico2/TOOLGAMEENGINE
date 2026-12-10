// Q-210: cache do Inspector (reconstruir so quando a assinatura muda) e intervalo do stat de script, sem janela.
#include "inspector_cache.hpp"

#include <cstdio>

namespace {
int run = 0, failed = 0;
void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr); }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)
using namespace editor::inspector_cache;
}  // namespace

int main() {
  // Assinatura: ordem e valores importam; mesmos valores, mesma assinatura.
  {
    Sig a, b, c;
    a.add(1).add(2).add(3);
    b.add(1).add(2).add(3);
    c.add(1).add(3).add(2);
    CHECK(a.value() == b.value());
    CHECK(a.value() != c.value());
    Sig d;
    d.add(1).add(2).add(4);
    CHECK(a.value() != d.value());
  }

  // Portao: reconstroi na primeira vez, na mudanca de assinatura, ao forcar (evento/arraste) e ao invalidar.
  {
    RebuildGate g;
    CHECK(g.needsRebuild(10, false));    // nada construido ainda
    g.built(10);
    CHECK(!g.needsRebuild(10, false));   // mesma entidade e epoca: reaproveita
    CHECK(g.needsRebuild(11, false));    // outra assinatura (entidade ou epoca)
    CHECK(g.needsRebuild(10, true));     // evento do Inspector: refaz mesmo com a mesma assinatura
    g.built(10);
    g.invalidate();
    CHECK(g.needsRebuild(10, false));
    // Contagem: 1000 quadros parados = 1 reconstrucao so.
    RebuildGate h;
    int builds = 0;
    for (int i = 0; i < 1000; ++i) {
      if (h.needsRebuild(77, false)) { ++builds; h.built(77); }
    }
    CHECK(builds == 1);
  }

  // Intervalo do stat de script: primeira vez agora, depois so a cada `interval`; chaves independentes.
  {
    IntervalGate g;
    CHECK(g.due(1, 0.0, 0.5));
    CHECK(!g.due(1, 0.1, 0.5));
    CHECK(!g.due(1, 0.49, 0.5));
    CHECK(g.due(1, 0.5, 0.5));
    CHECK(!g.due(1, 0.6, 0.5));
    CHECK(g.due(2, 0.6, 0.5));          // outro objeto: primeira vez
    g.forget(1);
    CHECK(g.due(1, 0.61, 0.5));         // esquecido (trocou o script): confere de novo
    int stats = 0;
    IntervalGate h;
    for (int i = 0; i < 600; ++i) if (h.due(5, i / 60.0, 0.5)) ++stats;   // 10 s a 60 fps
    CHECK(stats == 20);                 // 2 por segundo, nao 600
  }

  std::printf("inspector cache: %d/%d checks passed\n", run - failed, run);
  return failed == 0 ? 0 : 1;
}
