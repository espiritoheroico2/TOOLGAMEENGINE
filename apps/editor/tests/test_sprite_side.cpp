// Tamanho de sprite digitado: valido passa, fora do limite e cortado, invalido usa o padrao COM aviso.
#include "../sprite_side.hpp"

#include <cstdio>

static int fails = 0;
#define CHECK(c) do { if (!(c)) { ++fails; std::printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)

int main() {
  auto& d = tool::debug();
  d.reset();
  CHECK(editor::parseSpriteSide("64", 32) == 64);
  CHECK(editor::parseSpriteSide("0", 32) == 1);
  CHECK(editor::parseSpriteSide("99999", 32) == 8192);
  CHECK(d.count(tool::Severity::Warning) == 0);
  for (const char* bad : {"", "abc", "12abc", "1.5"}) { d.reset(); CHECK(editor::parseSpriteSide(bad, 32) == 32); CHECK(d.count(tool::Severity::Warning) == 1); }
  std::printf("%s (%d falha(s))\n", fails ? "FALHOU" : "TODOS OS TESTES PASSARAM", fails);
  return fails ? 1 : 0;
}
