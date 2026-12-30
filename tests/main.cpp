#include "test.hpp"
#include <exception>

int main() {
  // Sem buffer em stdout para preservar o ultimo teste em caso de queda no CI.
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  int ran = 0;
  for (auto& c : tt::cases()) {
    const int before = tt::failures();
    try {
      c.fn();
    } catch (const std::exception& e) {
      std::printf("  EXCECAO [%s]: %s\n", c.name, e.what());
      ++tt::failures();
    } catch (...) {
      std::printf("  EXCECAO [%s]: erro desconhecido\n", c.name);
      ++tt::failures();
    }
    std::printf("[%s] %s\n", tt::failures() == before ? " OK " : "FAIL", c.name);
    std::fflush(stdout);
    ++ran;
  }
  std::printf("\n%d testes, %d falhas\n", ran, tt::failures());
  std::fflush(stdout);
  return tt::failures() == 0 ? 0 : 1;
}
