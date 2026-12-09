// Testes sem janela: transicoes da interface (ui_anim.hpp) e troca de tema suave (sui_palette.hpp). Roda no ctest como Editor.UiAnim.
#include "sui_palette.hpp"
#include "ui_anim.hpp"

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
  using editor::uianim::Transitions;
  constexpr float dt = 1.f / 60.f;
  {  // converge ao alvo, sobe e desce, e para de pedir quadro
    Transitions t;
    float v = 0.f;
    int frames = 0;
    t.beginFrame(dt);
    v = t.level(1, true);
    Check(t.busy() && v > 0.f && v < 1.f, "hover: comeca em movimento, nao estala");
    for (; frames < 60 && t.busy(); ++frames) { t.beginFrame(dt); v = t.level(1, true); }
    Check(v == 1.f && !t.busy(), "hover: converge a 1 e busy() cai");
    Check(frames <= 12, "hover: leva ~0,1 s (<= 12 quadros a 60 Hz)");
    t.beginFrame(dt);
    v = t.level(1, false);
    Check(v < 1.f && v > 0.f && t.busy(), "saida do hover tambem anima");
    for (int i = 0; i < 30; ++i) { t.beginFrame(dt); v = t.level(1, false); }
    Check(v == 0.f && !t.busy(), "saida converge a 0");
  }
  {  // id desconhecido com alvo falso nao cria entrada; startAtTarget nao anima
    Transitions t;
    t.beginFrame(dt);
    Check(t.level(5, false) == 0.f && t.size() == 0, "alvo falso de id novo nao aloca");
    Check(t.level(6, true, true) == 1.f && !t.busy(), "startAtTarget: ja no alvo, sem animar");
  }
  {  // varios pedidos no mesmo quadro avancam uma vez so
    Transitions a, b;
    a.beginFrame(dt); b.beginFrame(dt);
    a.level(1, true); a.level(1, true); a.level(1, true);
    b.level(1, true);
    Check(a.level(1, true) == b.level(1, true), "pedidos repetidos no quadro nao aceleram");
  }
  {  // ids nao vistos sao podados
    Transitions t;
    t.beginFrame(dt);
    t.level(1, true, true);
    t.level(2, true, true);
    Check(t.size() == 2, "dois ids guardados");
    for (int i = 0; i < static_cast<int>(editor::uianim::kKeepFrames) + 2; ++i) { t.beginFrame(dt); t.level(1, true, true); }
    Check(t.size() == 1, "id sem pedido some do mapa; o visto fica");
  }
  {  // desligado = instantaneo e sem busy
    Transitions t;
    t.setEnabled(false);
    t.beginFrame(dt);
    Check(t.level(1, true) == 1.f && t.level(2, false) == 0.f && !t.busy() && t.size() == 0, "off: valores instantaneos, sem estado");
  }
  {  // troca de tema: parte da paleta antiga, termina na nova, pode ser instantanea
    using namespace editor::palette;
    activeIndex() = 0;
    const Palette before = active();
    activeIndex() = 2;   // Light
    const Palette start = active();
    Check(samePalette(start, before), "tema: no instante da troca ainda mostra a paleta antiga");
    bool busy = tickFade(dt);
    const Palette mid = active();
    Check(busy && !samePalette(mid, before) && !samePalette(mid, kPresets[2]), "tema: no meio mistura as duas");
    for (int i = 0; i < 30; ++i) busy = tickFade(dt);
    Check(!busy && samePalette(active(), kPresets[2]), "tema: termina na paleta nova e para de pedir quadro");
    fade().enabled = false;
    activeIndex() = 0;
    Check(samePalette(active(), kPresets[0]) && !tickFade(dt), "tema: desligado troca na hora");
    fade().enabled = true;
  }
  if (gFailures) { std::printf("%d falha(s)\n", gFailures); return 1; }
  std::printf("tudo ok\n");
  return 0;
}
