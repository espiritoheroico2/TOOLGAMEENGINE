// sss_profile_slots.hpp - Vaga de cada perfil de subsurface na tabela da GPU (deduplicacao e limite). Sem GPU.
// Slot 0 = sem perfil local.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace editor {

// Devolve o slot (1..N-1) de `p`, reusando perfis iguais. Tabela cheia: 0 (nunca o perfil de outro material) e `p`
// entra uma vez em `dropped`.
template <class P, std::size_t N>
std::uint8_t sssProfileSlot(std::array<P, N>& table, std::uint32_t& count, std::vector<P>& dropped, const P& p) {
  const auto same = [&p](const P& q) { return std::memcmp(&q, &p, sizeof(P)) == 0; };
  for (std::uint32_t s = 1u; s < count; ++s)
    if (same(table[s])) return static_cast<std::uint8_t>(s);
  if (count < N) { table[count] = p; return static_cast<std::uint8_t>(count++); }
  if (std::none_of(dropped.begin(), dropped.end(), same)) dropped.push_back(p);
  return 0u;
}

// true so na passagem de "cabe" para "estourou": o aviso nao repete a cada reconstrucao e volta se o estouro reaparecer.
inline bool sssOverflowStarted(bool& latched, std::size_t dropped) {
  const bool started = dropped != 0 && !latched;
  latched = dropped != 0;
  return started;
}

} // namespace editor
