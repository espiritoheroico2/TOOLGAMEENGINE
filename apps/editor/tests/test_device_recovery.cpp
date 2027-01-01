// Decisao apos perder o dispositivo grafico (device_recovery.hpp).
#include "../device_recovery.hpp"
#include <cstdio>

int main() {
  using editor::apiAfterDeviceLoss;
  int failures = 0;
  const auto check = [&](bool ok, const char* what) { if (!ok) { std::printf("FALHA: %s\n", what); ++failures; } };
  check(apiAfterDeviceLoss(1, -1, -1.0) == 1, "primeira perda recria a mesma API");
  check(apiAfterDeviceLoss(3, -1, 5.0) == 0, "perda repetida em seguida vai para a CPU");
  check(apiAfterDeviceLoss(3, -1, editor::kDeviceLossRepeatSeconds) == 3, "perda isolada, bem depois da outra, recria a mesma API");
  check(apiAfterDeviceLoss(1, 3, 5.0) == 3, "troca pedida pelo usuario vale sobre a politica");
  check(apiAfterDeviceLoss(1, 0, -1.0) == 0, "o usuario pode ter pedido a CPU");
  using editor::requestedAfterSwitch;
  using editor::savedApiChoice;
  using editor::startApiOrder;
  check(savedApiChoice(0, false) == -1, "CPU gravada por uma falha vira escolha automatica");
  check(savedApiChoice(0, true) == 0, "CPU escolhida pela pessoa e respeitada");
  check(savedApiChoice(3, false) == 3 && savedApiChoice(-1, false) == -1, "o resto passa como esta");
  check(startApiOrder(-1, true) == std::vector<int>{1, 3, 4, 2}, "automatico no Windows tenta as quatro placas");
  check(startApiOrder(3, true) == std::vector<int>{3, 1, 4, 2}, "a preferida vem primeiro, sem repetir");
  check(startApiOrder(-1, false) == std::vector<int>{1, 2}, "fora do Windows nao ha Direct3D");
  check(requestedAfterSwitch(1, 0, true) == 1, "queda automatica nao apaga a escolha");
  check(requestedAfterSwitch(1, 0, false) == 0 && requestedAfterSwitch(1, 3, true) == 3, "troca pedida vale");
  std::printf("%s\n", failures ? "FALHOU" : "ok");
  return failures ? 1 : 0;
}
