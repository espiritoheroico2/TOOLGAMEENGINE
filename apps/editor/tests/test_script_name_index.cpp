// Busca de objeto por nome (script_targets.hpp): certa sempre, e sem remontar o indice a cada objeto que nasce ou morre.
#include "script_targets.hpp"
#include "components.hpp"

#include <cstdio>

namespace {
int failed = 0;
void check(bool ok, const char* what) { if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] %s\n", what); } }

tool::Entity make(tool::World& w, const char* name) {
  const tool::Entity e = w.create();
  std::snprintf(w.add<editor::Name>(e).text, sizeof(editor::Name::text), "%s", name);
  return e;
}
}  // namespace

int main() {
  tool::World w;
  const tool::World& cw = w;
  editor::ScriptNameIndex<editor::Name, tool::Entity> index;
  const tool::Entity player = make(w, "Player");
  tool::Entity mob = make(w, "Mob");
  check(index.find(cw, "Player") == player && index.rebuilds() == 1, "a primeira busca monta o indice");

  for (int i = 0; i < 100; ++i) {   // horda: um morre e outro nasce a cada quadro
    w.destroy(mob);
    mob = make(w, "Mob");
    check(index.find(cw, "Player") == player, "o jogador continua achado");
  }
  check(index.rebuilds() == 1, "nascer e morrer objeto nao remonta o indice de quem procura o jogador");

  check(index.find(cw, "Mob") == mob, "o objeto novo e achado, nunca o que morreu");
  check(index.find(cw, "Ninguem").isNull(), "nome que nao existe");
  const auto before = index.rebuilds();
  check(index.find(cw, "Ninguem").isNull() && index.rebuilds() == before, "procurar de novo sem mudanca nao remonta");

  std::snprintf(w.get<editor::Name>(player)->text, sizeof(editor::Name::text), "%s", "Hero");
  check(index.find(cw, "Player").isNull() && index.find(cw, "Hero") == player, "trocar o nome vale na busca seguinte");
  w.setDormant(player, true);
  check(index.find(cw, "Hero").isNull(), "objeto dormente nao e achado");
  w.setDormant(player, false);
  check(index.find(cw, "Hero") == player, "acordou, volta a ser achado");

  tool::World other;
  const tool::Entity there = make(other, "Hero");
  const tool::World& cother = other;
  check(index.find(cother, "Hero") == there, "outro mundo monta o proprio indice");
  std::printf("script name index: %s\n", failed ? "FALHOU" : "ok");
  return failed ? 1 : 0;
}
