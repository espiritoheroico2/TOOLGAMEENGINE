// Testes sem janela: DRS (drs.hpp, Q-013) e a conta do tempo fora das zonas (spike_log::untracked). Roda no ctest como Editor.Drs.
#include "drs.hpp"
#include "spike_log.hpp"

#include <cmath>
#include <cstdio>

namespace {
int gFailures = 0;
void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}
// Carga simulada: custo de GPU proporcional a area (escala^2).
float cost(float k, float scale) { return k * scale * scale; }
// Roda `frames` quadros e devolve quantas vezes a escala mudou.
int run(editor::DrsController& d, float k, int frames) {
  int changes = 0;
  float last = d.scale();
  for (int i = 0; i < frames; ++i) {
    const float s = d.update(cost(k, d.scale()));
    if (std::fabs(s - last) > 1e-4f) { ++changes; last = s; }
  }
  return changes;
}
}  // namespace

int main() {
  {  // carga pesada: desce e assenta com o custo dentro do alvo
    editor::DrsController d;
    run(d, 30.f, 400);
    Check(d.scale() < 1.f && d.scale() >= d.config().minScale, "carga pesada: escala desce");
    Check(cost(30.f, d.scale()) <= d.config().targetMs * 1.05f, "carga pesada: custo final cabe no alvo");
    const float settled = d.scale();
    const int more = run(d, 30.f, 400);
    Check(more == 0 && d.scale() == settled, "carga pesada: sem oscilacao depois de assentar");
  }
  {  // carga leve: fica na escala maxima
    editor::DrsController d;
    run(d, 8.f, 300);
    Check(d.scale() == d.config().maxScale, "carga leve: escala fica em 1.0");
  }
  {  // carga cai: a escala volta a subir, degrau a degrau
    editor::DrsController d;
    run(d, 30.f, 400);
    const float low = d.scale();
    run(d, 10.f, 1500);
    Check(d.scale() > low && d.scale() == d.config().maxScale, "carga alivia: escala volta a 1.0");
  }
  {  // carga impossivel: prende no minimo, nunca abaixo
    editor::DrsController d;
    run(d, 400.f, 2000);
    Check(std::fabs(d.scale() - d.config().minScale) < 1e-4f, "carga impossivel: prende em minScale");
  }
  {  // ruido nas amostras perto do alvo nao faz a escala trocar sem parar
    editor::DrsController d;
    run(d, 30.f, 400);
    int changes = 0; float last = d.scale();
    for (int i = 0; i < 2000; ++i) {
      const float noise = (i % 7 == 0 ? 1.5f : 0.f) - (i % 5 == 0 ? 1.0f : 0.f);   // +-1,5 ms
      const float s = d.update(cost(30.f, d.scale()) + noise);
      if (std::fabs(s - last) > 1e-4f) { ++changes; last = s; }
    }
    Check(changes <= 2, "amostras com ruido: no maximo 2 trocas em 2000 quadros");
  }
  {  // amostras invalidas sao ignoradas; reset volta ao maximo
    editor::DrsController d;
    const float s0 = d.update(NAN); const float s1 = d.update(-3.f); const float s2 = d.update(0.f);
    Check(s0 == 1.f && s1 == 1.f && s2 == 1.f, "amostra invalida nao muda a escala");
    run(d, 30.f, 400); d.reset();
    Check(d.scale() == d.config().maxScale, "reset volta a escala maxima");
  }
  {  // tempo fora das zonas
    namespace sl = editor::spike_log;
    Check(std::fabs(sl::untracked(1365.7f, 0.f, 110.7f) - 1255.f) < 0.1f, "untracked: quadro de 1,3 s com zonas somando 110 ms = ~1255 ms");
    Check(sl::untracked(20.f, 5.f, 15.f) == 0.f, "untracked: espera ociosa nao conta");
    Check(sl::untracked(10.f, 0.f, 12.f) == 0.f, "untracked: nunca negativo");
  }
  std::printf(gFailures ? "FALHOU: %d\n" : "todos ok\n", gFailures);
  return gFailures ? 1 : 0;
}
