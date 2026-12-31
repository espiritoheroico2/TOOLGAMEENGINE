// Tipos de cache de bounds, matrizes mundiais, slots multimaterial e verificacao de versoes (Plano 29, E-E1).
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "hier_fast.hpp"

namespace editor {

struct Bounds { tool::Vec3 center{}; float radius = 0.f; tool::Vec3 lo{}, hi{}; };
struct BoundsEntry { size_t n = 0; const void* data = nullptr; tool::u32 revision = 0; Bounds b; };

// Cache de matrizes mundiais por quadro de preparacao: vetor plano indexado por e.index (sem alocar no por objeto).
// Uma entrada vale se `stamp` == renderWorldMatStamp_ e a geracao confere; limpar o cache = ++stamp (O(1)).
struct WorldMatSlot { tool::Mat4 m; std::uint32_t gen = 0; std::uint32_t stamp = 0; };

// Cache dos pedacos de multimaterial por objeto (chave = indice da entidade). So e usado na thread de desenho.
struct SlotCacheEntry {
  const tool::Mesh* src = nullptr;
  std::uint32_t srcRevision = 0;
  std::size_t slots = 0;
  std::vector<std::uint16_t> faces;
  std::vector<mesh_slots::SlotPart> parts;
};

// Verificador por VALOR (nao e o mecanismo): somas dos vetores densos para pegar escrita sem passar pela versao.
struct ValueSums { std::uint64_t tf = 0, par = 0, mr = 0, inactive = 0; bool operator==(const ValueSums&) const = default; };
struct VersionSample { std::uint64_t tf = 0, par = 0, mr = 0, inact = 0, st = 0; ValueSums v; bool valid = false; };

} // namespace editor
