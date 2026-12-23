// Tamanho da grade e custo por quadro das sondas de GI. Funcoes puras: a GPU e a janela Settings usam a mesma conta.
#pragma once
#include <algorithm>

#include "tool/core/types.hpp"

namespace tool::render {

struct DdgiGridDim { u32 x, y, z; };
constexpr DdgiGridDim ddgiGridDim(int preset) {
  constexpr DdgiGridDim kDims[3] = {{16u, 8u, 16u}, {24u, 12u, 24u}, {32u, 12u, 32u}};
  return kDims[std::clamp(preset, 0, 2)];
}

inline constexpr u32 kDdgiMinFrameRays = 1024u, kDdgiMaxFrameRays = 32768u, kDdgiDefaultFrameRays = 8192u;

// Enquanto a grade ainda tem sondas sem dado, o quadro pode gastar 50% a mais para a luz aparecer logo.
constexpr u32 ddgiWarmupRays(u32 frameRays) { return frameRays + frameRays / 2u; }

// Sondas atualizadas num quadro. O pedido (`budget`) vale ate o teto de raios; `minProbes` impede que a luz pare de vez.
constexpr u32 ddgiProbesPerFrame(u32 budget, u32 raysPerProbe, u32 frameRays, u32 minProbes, bool warmup) {
  const u32 cap = std::clamp(frameRays / std::max(raysPerProbe, 32u), minProbes, 512u);
  return warmup ? cap : std::min(budget, cap);
}

}  // namespace tool::render
