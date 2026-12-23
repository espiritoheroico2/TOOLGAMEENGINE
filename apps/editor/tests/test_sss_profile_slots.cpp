// Teste das vagas de perfil de subsurface (sss_profile_slots.hpp): deduplicacao, limite e trava do aviso.
// Sem janela e sem GPU. Roda como Editor.SssProfileSlots.
#include "sss_profile_slots.hpp"
#include "test_summary.hpp"

#include <array>
#include <cstdio>
#include <vector>

static int g_fail = 0;
static void check(bool ok, const char* what) {
  if (!ok) { std::printf("FALHOU: %s\n", what); ++g_fail; }
}

struct Profile { int v; };

int main() {
  constexpr std::size_t kSlots = 64;   // mesma capacidade de Editor::kMaxSssProfiles
  std::array<Profile, kSlots> table{};
  std::uint32_t count = 1;
  std::vector<Profile> dropped;
  auto slotOf = [&](int v) { return editor::sssProfileSlot(table, count, dropped, Profile{v}); };

  bool sequential = true;
  for (int i = 1; i < static_cast<int>(kSlots); ++i) sequential = sequential && slotOf(i) == i;
  check(sequential && count == kSlots, "63 perfis diferentes ocupam os slots 1..63");
  check(slotOf(5) == 5 && dropped.empty(), "perfil repetido reusa o slot");
  check(slotOf(1000) == 0, "perfil alem do limite vai para o slot 0, nao para o de outro material");
  check(table[kSlots - 1].v == static_cast<int>(kSlots) - 1, "o ultimo slot nao e sobrescrito");
  check(slotOf(1000) == 0 && slotOf(1001) == 0 && dropped.size() == 2, "conta perfis de fora, nao objetos");
  check(slotOf(63) == 63, "com a tabela cheia os perfis existentes continuam");

  bool latched = false;
  check(!editor::sssOverflowStarted(latched, 0), "sem estouro nao avisa");
  check(editor::sssOverflowStarted(latched, 2), "primeiro estouro avisa");
  check(!editor::sssOverflowStarted(latched, 2) && !editor::sssOverflowStarted(latched, 3), "nao repete enquanto durar");
  check(!editor::sssOverflowStarted(latched, 0), "ao sumir nao avisa");
  check(editor::sssOverflowStarted(latched, 1), "reapareceu: avisa de novo");
  return editor::tests::finish(g_fail);
}
