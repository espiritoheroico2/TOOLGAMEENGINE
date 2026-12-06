// Agendamento do poll de arquivos (poll_schedule.hpp): no maximo uma fatia por quadro (global, nao por vista), N arquivos por
// chamada em rodizio, e uma nova varredura so a cada `intervalSec`. Funcao pura, sem disco nem relogio. Roda no ctest como Editor.PollSchedule.
#include "poll_schedule.hpp"

#include <cstdio>

namespace {

int run = 0;
int failed = 0;

void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) {
    ++failed;
    std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr);
  }
}
#define CHECK(x) Check((x), #x, __LINE__)

using editor::PollSchedule;
using editor::PollSlice;

}  // namespace

int main() {
  // Varredura em fatias: 10 arquivos, 4 por chamada -> [0,4) [4,8) [8,10), depois descansa ate o proximo intervalo.
  {
    PollSchedule s;
    PollSlice a = s.next(0.0, 10, 4, 1.0);
    CHECK(a.first == 0 && a.count == 4);
    PollSlice b = s.next(0.016, 10, 4, 1.0);
    CHECK(b.first == 4 && b.count == 4);
    PollSlice c = s.next(0.032, 10, 4, 1.0);
    CHECK(c.first == 8 && c.count == 2);
    CHECK(s.next(0.048, 10, 4, 1.0).count == 0);    // varredura completa: espera o intervalo
    CHECK(s.next(0.9, 10, 4, 1.0).count == 0);
    PollSlice d = s.next(1.1, 10, 4, 1.0);          // 1 s depois do inicio da varredura anterior: recomeca do 0
    CHECK(d.first == 0 && d.count == 4);
  }
  // No maximo uma fatia por quadro: duas vistas chamando dentro do mesmo quadro (< minGap) so consomem uma fatia.
  {
    PollSchedule s;
    CHECK(s.next(0.000, 10, 4, 1.0).count == 4);    // vista 1
    CHECK(s.next(0.001, 10, 4, 1.0).count == 0);    // vista 2, mesmo quadro
    CHECK(s.next(0.002, 10, 4, 1.0).count == 0);
    PollSlice n = s.next(0.016, 10, 4, 1.0);        // quadro seguinte continua de onde parou
    CHECK(n.first == 4 && n.count == 4);
  }
  // Lista vazia ou menor que a fatia.
  {
    PollSchedule s;
    CHECK(s.next(0.0, 0, 4, 1.0).count == 0);
    CHECK(s.next(1.5, 3, 4, 1.0).first == 0);
    PollSchedule t;
    PollSlice u = t.next(0.0, 3, 4, 1.0);
    CHECK(u.first == 0 && u.count == 3);
    CHECK(t.next(0.016, 3, 4, 1.0).count == 0);
  }
  // A lista encolheu no meio da varredura: a fatia nunca passa do fim.
  {
    PollSchedule s;
    CHECK(s.next(0.0, 10, 4, 1.0).count == 4);
    PollSlice p = s.next(0.016, 5, 4, 1.0);         // so restam 5; cursor em 4
    CHECK(p.first == 4 && p.count == 1);
    CHECK(s.next(0.032, 5, 4, 1.0).count == 0);
    PollSchedule q;
    CHECK(q.next(0.0, 10, 4, 1.0).count == 4);
    CHECK(q.next(0.016, 2, 4, 1.0).count == 0);     // cursor (4) alem do fim (2): termina a varredura sem fatia
  }
  // Maximo por chamada 0 nunca trava nem repete: vira "nada a fazer".
  {
    PollSchedule s;
    CHECK(s.next(0.0, 10, 0, 1.0).count == 0);
  }

  std::printf("%d checks, %d failed\n", run, failed);
  return failed == 0 ? 0 : 1;
}
