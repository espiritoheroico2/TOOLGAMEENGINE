// Dono do clique (press_owner.hpp): um clique que cai num menu, lista suspensa, aba ou menu de contexto nao pode
// atravessar para a vista Scene/Game (selecionar objeto, iniciar gizmo) nem na pressao, nem na soltura, nem no arraste.
#include "press_owner.hpp"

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

using editor::press_owner::Phase;
using editor::press_owner::PressOwner;

constexpr int kLeft = 1;
constexpr int kRight = 3;

}  // namespace

int main() {
  // Menu principal / aba do dock / item da lista: o painel consome a pressao; a vista nao ve nem pressao nem soltura,
  // mesmo que a lista ja tenha fechado na soltura (uiOwns false) e o ponteiro agora esteja sobre a vista.
  {
    PressOwner p;
    CHECK(!p.lowerMaySee(Phase::Down, kLeft, true));
    CHECK(!p.lowerMaySee(Phase::Move, kLeft, false));   // arrastando com o clique do menu preso
    CHECK(!p.lowerMaySee(Phase::Up, kLeft, false));
    // Depois da soltura o dono some: o proximo clique na vista funciona normalmente.
    CHECK(p.lowerMaySee(Phase::Down, kLeft, false));
    CHECK(p.lowerMaySee(Phase::Up, kLeft, false));
  }

  // Menu "+ Create" da Hierarchy / lista do Inspector aberta e clique FORA dela: o painel so fecha o menu e devolve
  // "nao tratei". A lista estava aberta na chegada, entao o clique e do popup e nao chega a vista.
  {
    PressOwner p;
    CHECK(!p.lowerMaySee(Phase::Down, kLeft, true));    // uiOwns = popup aberto na chegada do evento
    CHECK(!p.lowerMaySee(Phase::Up, kLeft, false));
  }

  // Clique normal na vista: ela recebe. A soltura sempre chega, mesmo sobre um painel (senao o gizmo ficaria preso).
  {
    PressOwner p;
    CHECK(p.lowerMaySee(Phase::Down, kLeft, false));
    CHECK(p.lowerMaySee(Phase::Move, kLeft, true));     // arraste de gizmo passando por cima de um painel
    CHECK(p.lowerMaySee(Phase::Up, kLeft, true));
  }

  // Passar o mouse (sem botao) sobre uma lista aberta nao destaca nada na vista; sem popup, a vista recebe.
  {
    PressOwner p;
    CHECK(!p.lowerMaySee(Phase::Move, 0, true));
    CHECK(p.lowerMaySee(Phase::Move, 0, false));
    CHECK(!p.lowerMaySee(Phase::Wheel, 0, true));       // roda sobre a lista nao rola a vista
    CHECK(p.lowerMaySee(Phase::Wheel, 0, false));
  }

  // Botoes independentes: contexto da Hierarchy (direito) consumido nao rouba o esquerdo da vista e vice-versa.
  {
    PressOwner p;
    CHECK(!p.lowerMaySee(Phase::Down, kRight, true));
    CHECK(p.lowerMaySee(Phase::Down, kLeft, false));
    CHECK(!p.lowerMaySee(Phase::Up, kRight, false));
    CHECK(p.lowerMaySee(Phase::Up, kLeft, false));
  }

  // reset (janela perdeu o foco): descarta os donos.
  {
    PressOwner p;
    CHECK(!p.lowerMaySee(Phase::Down, kLeft, true));
    p.reset();
    CHECK(p.lowerMaySee(Phase::Move, 0, false));        // sem dono: a vista volta a receber
    CHECK(!p.lowerMaySee(Phase::Up, kLeft, false));     // soltura sem pressao da vista nao e entregue
  }

  std::printf("press owner: %d/%d checks passed\n", run - failed, run);
  return failed == 0 ? 0 : 1;
}
