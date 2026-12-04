#pragma once

// Multimaterial por faces (estilo Blender). Cada triangulo do objeto guarda o indice do seu slot de material;
// o desenho separa a malha em um pedaco por slot, e cada pedaco usa o material do seu slot.
// Esta parte e pura (sem SDL e sem ECS): so separa a malha, para poder ser testada no selftest.

#include "tool/render/soft_renderer.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace editor::mesh_slots {

// Um pedaco da malha: os triangulos de um slot. Os vertices sao os da malha original (copiados).
struct SlotPart {
  std::uint16_t slot = 0;
  tool::Mesh mesh;
};

// Separa `base` em um pedaco por slot usado. faces[t] e o slot do triangulo t; triangulos sem entrada ficam no slot 0.
// Slots fora da faixa [0, slotCount) caem no slot 0. Slots sem triangulos nao geram pedaco.
// revisionBase e somado ao indice do slot para dar a cada pedaco uma revisao de geometria propria (caches da GPU).
inline std::vector<SlotPart> split(const tool::Mesh& base, const std::vector<std::uint16_t>& faces, std::size_t slotCount,
                                   std::uint32_t revisionBase) {
  std::vector<SlotPart> out;
  if (slotCount == 0) return out;
  const std::size_t tris = base.idx.size() / 3;
  // Conta e separa os indices de cada slot em uma passada.
  std::vector<std::vector<std::uint32_t>> idxBySlot(slotCount);
  for (std::size_t t = 0; t < tris; ++t) {
    std::size_t s = t < faces.size() ? faces[t] : 0;
    if (s >= slotCount) s = 0;
    auto& dst = idxBySlot[s];
    dst.push_back(base.idx[3 * t]); dst.push_back(base.idx[3 * t + 1]); dst.push_back(base.idx[3 * t + 2]);
  }
  for (std::size_t s = 0; s < slotCount; ++s) {
    if (idxBySlot[s].empty()) continue;
    SlotPart part;
    part.slot = static_cast<std::uint16_t>(s);
    part.mesh.pos = base.pos;
    part.mesh.normal = base.normal;
    part.mesh.uv = base.uv;
    part.mesh.idx = std::move(idxBySlot[s]);
    part.mesh.revision = revisionBase + static_cast<std::uint32_t>(s) + 1u;
    out.push_back(std::move(part));
  }
  return out;
}

}  // namespace editor::mesh_slots
