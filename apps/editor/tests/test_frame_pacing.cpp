// Testes sem janela: decisao de ritmo dos quadros (frame_pacing.hpp). Roda no ctest como Editor.FramePacing.
#include "frame_pacing.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}

bool Near(double a, double b) { return a > b - 1e-6 && a < b + 1e-6; }

}  // namespace

int main() {
  namespace fp = editor::frame_pacing;

  {
    fp::Pacer p(0);
    fp::Inputs in;
    in.nowSec = 10.0;
    const fp::Decision d = p.decide(in);
    Check(!d.render && Near(d.waitMs, fp::kMaxWaitMs), "ocioso sem prazos: espera o teto");
  }
  {
    fp::Pacer p(0);
    fp::Inputs in;
    in.eventArrived = true;
    Check(p.decide(in).render, "evento forca um quadro");
  }
  {
    fp::Pacer p(0);
    fp::Inputs in;
    in.playing = true;
    Check(p.decide(in).render, "Play sempre desenha");
    in.playing = false;
    in.anyViewBusy = true;
    Check(p.decide(in).render, "vista 3D ocupada desenha");
    in.anyViewBusy = false;
    in.alwaysRender = true;
    Check(p.decide(in).render, "modo sempre desenhar desenha");
  }
  {
    fp::Pacer p(0);
    fp::Inputs in;
    in.nowSec = 1.0;
    in.deadlineSec = 1.005;
    fp::Decision d = p.decide(in);
    Check(!d.render && Near(d.waitMs, 5.0), "prazo a 5 ms: espera 5 ms");
    in.nowSec = 1.0051;
    d = p.decide(in);
    Check(d.render, "prazo vencido: desenha");
    in.deadlineSec = fp::kNoDeadline;
    d = p.decide(in);
    Check(!d.render, "sem settle, depois do prazo volta a esperar");
  }
  {
    fp::Pacer p(0);
    fp::Inputs in;
    in.nowSec = 1.0;
    in.deadlineSec = 1.0 + 10.0;
    const fp::Decision d = p.decide(in);
    Check(!d.render && Near(d.waitMs, fp::kMaxWaitMs), "prazo distante: espera no maximo o teto");
  }
  {
    fp::Pacer p(0, 100.0);
    fp::Inputs in;
    const fp::Decision d = p.decide(in);
    Check(Near(d.waitMs, 100.0), "teto configuravel");
  }
  {   // requestFrame: o chamador limpa o pedido ao desenhar; aqui o quadro seguinte (sem pedido) volta a esperar
    fp::Pacer p(0);
    fp::Inputs in;
    in.frameRequested = true;
    Check(p.decide(in).render, "quadro pedido desenha");
    in.frameRequested = false;
    Check(!p.decide(in).render, "pedido limpo: volta a esperar");
  }
  {   // quadros de assentamento depois de um evento
    fp::Pacer p(2);
    fp::Inputs in;
    in.eventArrived = true;
    Check(p.decide(in).render, "evento desenha");
    in.eventArrived = false;
    Check(p.decide(in).render, "assentamento 1");
    Check(p.decide(in).render, "assentamento 2");
    Check(!p.decide(in).render, "depois dos quadros de assentamento espera");
  }
  {   // decidir "espere" nao consome assentamento nem estado
    fp::Pacer p(0);
    fp::Inputs in;
    p.decide(in);
    p.decide(in);
    Check(p.settleLeft() == 0, "esperar nao muda o estado");
  }

  {   // relogio: o dt do jogo e o tempo entre inicios de quadro, com a espera do limitador dentro
    fp::FrameClock c;
    const std::uint64_t ms = 1000000ull;
    c.begin(1000 * ms, false);
    Check(c.dt() == 0.0, "o primeiro quadro nao tem tempo anterior");
    c.begin(1033 * ms, false);
    Check(std::fabs(c.dt() - 0.033) < 1e-9, "quadro de 33 ms vale 33 ms, trabalhando ou esperando o limite");
    double sum = 0.0;
    for (int i = 1; i <= 120; ++i) { c.begin(1033 * ms + static_cast<std::uint64_t>(i) * 1000000000ull / 120, false); sum += c.dt(); }
    Check(std::fabs(sum - 1.0) < 1e-6, "120 quadros a 120 FPS somam 1 segundo de jogo");
    c.begin(12033 * ms, true);
    Check(c.dt() == 0.0, "tempo parado do editor ocioso nao vira tempo de jogo");
    c.begin(19033 * ms, false);
    Check(c.dt() == fp::kMaxFrameSec, "uma travada longa vale no maximo o teto");
  }
  {   // limitador: prazos em grade fixa; o atraso de um quadro nao empurra os seguintes
    fp::Limiter l;
    const std::uint64_t period = 8333333ull;
    std::uint64_t now = 5000000000ull;
    const std::uint64_t first = l.next(now, now + 1000000, period);
    Check(first == now + period, "o primeiro prazo fica um periodo depois do inicio do quadro");
    std::uint64_t start = first + 300000;   // acordou 0,3 ms atrasado
    Check(l.next(start, start + 1000000, period) == first + period, "o atraso de um quadro e descontado do seguinte");
    start = first + period;
    const std::uint64_t slowEnd = start + 3 * period + 1000;
    Check(l.next(start, slowEnd, period) == slowEnd, "depois de um quadro lento nao espera");
    Check(l.next(slowEnd, slowEnd + 1000000, period) == slowEnd + period, "e recomeca a grade, sem correr para compensar");
    l.reset();
    Check(l.next(now, now, 2 * period) == now + 2 * period, "reset recomeca no quadro atual");
    Check(l.next(now + 2 * period, now + 2 * period, period) == now + 3 * period, "trocar o limite vale ja no quadro seguinte");
  }

  std::printf("%s\n", gFailures == 0 ? "FramePacing OK" : "FramePacing FALHOU");
  return gFailures == 0 ? 0 : 1;
}
