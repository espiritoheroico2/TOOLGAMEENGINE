// ToolEngine - Particulas ECS: funcoes basicas de cor e de faixa (ver types.hpp).
#include "tool/particles_ecs/types.hpp"

#include <cmath>

namespace tool::particles_ecs {

// Corta em 0..1; NaN vira 0 (a comparacao "nao maior que zero" pega NaN).
f32 clamp01(f32 v) {
  if (!(v > 0.0f)) return 0.0f;
  if (v > 1.0f) return 1.0f;
  return v;
}

// Converte cada canal 0..1 para 0..255 com arredondamento.
u32 packRgbaF(f32 r, f32 g, f32 b, f32 a) {
  const auto to8 = [](f32 v) { return static_cast<u32>(clamp01(v) * 255.0f + 0.5f); };
  return packRgba8(to8(r), to8(g), to8(b), to8(a));
}

// Interpolacao linear canal a canal; t ja e cortado em 0..1, entao o resultado fica em 0..255.
u32 lerpRgba8(u32 a, u32 b, f32 t) {
  const f32 k = clamp01(t);
  u32 out = 0;
  for (u32 i = 0; i < 4; ++i) {
    const f32 ca = static_cast<f32>(channel(a, i));
    const f32 cb = static_cast<f32>(channel(b, i));
    const u32 v = static_cast<u32>(ca + (cb - ca) * k + 0.5f);
    out |= (v & 0xFFu) << (8u * i);
  }
  return out;
}

} // namespace tool::particles_ecs
