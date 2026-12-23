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
  std::printf("%s\n", failures ? "FALHOU" : "ok");
  return failures ? 1 : 0;
}
