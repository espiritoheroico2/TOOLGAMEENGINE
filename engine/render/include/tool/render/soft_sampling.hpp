// Leitura da textura de cor no desenho por CPU: a mesma conta do pbr.hlsl (tiling, offset e limite do recorte).
#pragma once
#include "tool/render/texture.hpp"

#include <algorithm>
#include <cmath>

namespace tool::render {

// Prende `uv` ao recorte que vai de `offset` a `offset + tiling`, meio pixel para dentro.
inline f32 clampToFrame(f32 uv, f32 tiling, f32 offset, u32 texels) {
  const f32 half = 0.5f / static_cast<f32>(std::max(1u, texels));
  const f32 lo = std::min(offset, offset + tiling) + half, hi = std::max(offset, offset + tiling) - half;
  return lo < hi ? std::clamp(uv, lo, hi) : 0.5f * (lo + hi);
}

template <class Material>
inline void sampleAlbedo(const Material& m, f32 u, f32 v, u8 out[4]) {
  const f32 tx = std::fabs(m.uvTiling[0]) > 1e-6f ? m.uvTiling[0] : 1.f, ty = std::fabs(m.uvTiling[1]) > 1e-6f ? m.uvTiling[1] : 1.f;
  u = u * tx + m.uvOffset[0]; v = v * ty + m.uvOffset[1];
  if (m.clampToRect) { u = clampToFrame(u, tx, m.uvOffset[0], m.albedoMap->w); v = clampToFrame(v, ty, m.uvOffset[1], m.albedoMap->h); }
  m.albedoMap->texel(u, v, out);
}

}  // namespace tool::render
