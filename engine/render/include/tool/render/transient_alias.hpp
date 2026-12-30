// Alocador puro de intervalos para aliasing de Render Targets transientes (Processo 101).
// Zero GPU e zero alocacao dinamica: recebe RenderGraph::Plan e devolve o slot fisico de cada imagem.
#pragma once
#include <array>

#include "tool/render/render_graph.hpp"

namespace tool::render {

struct ImageSpec {
  u32 w = 0;
  u32 h = 0;
  u32 format = 0;
  bool operator==(const ImageSpec& o) const { return w == o.w && h == o.h && format == o.format; }
};

struct AliasPlan {
  static constexpr u8 kNoSlot = 0xFF;
  std::array<u8, RenderGraph::kMaxImages> slotOf{};
  u32 physicalCount = 0;
};

// Colore intervalos [first[i], last[i]] de forma gulosa em O(kMaxImages^2).
// Imagens em persistentMask recebem slot exclusivo e nunca sao aliasadas.
inline AliasPlan planTransientAliases(const RenderGraph::Plan& plan,
                                      const std::array<ImageSpec, RenderGraph::kMaxImages>& specs,
                                      u32 persistentMask) {
  AliasPlan out;
  out.slotOf.fill(AliasPlan::kNoSlot);
  if (!plan.ok()) return out;

  std::array<ImageSpec, RenderGraph::kMaxImages> slotSpec{};
  std::array<bool, RenderGraph::kMaxImages> slotExclusive{};

  for (u32 i = 0; i < RenderGraph::kMaxImages; ++i) {
    if (specs[i].w == 0 || specs[i].h == 0) continue;
    const bool persistent = ((persistentMask >> i) & 1u) != 0;
    const bool active = plan.first[i] != RenderGraph::kNoPass && plan.last[i] != RenderGraph::kNoPass;
    if (!persistent && !active) continue;

    if (persistent) {
      const u32 s = out.physicalCount++;
      slotSpec[s] = specs[i];
      slotExclusive[s] = true;
      out.slotOf[i] = static_cast<u8>(s);
      continue;
    }

    u32 chosen = RenderGraph::kMaxImages;
    for (u32 s = 0; s < out.physicalCount; ++s) {
      if (slotExclusive[s] || !(slotSpec[s] == specs[i])) continue;
      bool overlap = false;
      for (u32 j = 0; j < i; ++j) {
        if (out.slotOf[j] != s) continue;
        // Estritamente disjuntos: last[j] < first[i] ou last[i] < first[j].
        if (!(plan.last[j] < plan.first[i] || plan.last[i] < plan.first[j])) {
          overlap = true;
          break;
        }
      }
      if (!overlap) {
        chosen = s;
        break;
      }
    }

    if (chosen == RenderGraph::kMaxImages) {
      chosen = out.physicalCount++;
      slotSpec[chosen] = specs[i];
    }
    out.slotOf[i] = static_cast<u8>(chosen);
  }
  return out;
}

}  // namespace tool::render
