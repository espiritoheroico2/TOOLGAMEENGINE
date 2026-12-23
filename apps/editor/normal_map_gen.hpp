#pragma once
// Altura (0..1) para gerar o mapa de normais a partir da textura do objeto.
#include "tool/render/texture.hpp"

#include <vector>

namespace editor {

// Luminancia de cada pixel. Le por texel(): DDS nao guarda RGBA, so os blocos comprimidos.
inline std::vector<float> heightFromTexture(const tool::Texture& t) {
  std::vector<float> h(static_cast<std::size_t>(t.w) * t.h);
  for (tool::u32 y = 0; y < t.h; ++y)
    for (tool::u32 x = 0; x < t.w; ++x) {
      tool::u8 c[4];
      t.texel((static_cast<float>(x) + 0.5f) / static_cast<float>(t.w), (static_cast<float>(y) + 0.5f) / static_cast<float>(t.h), c);
      h[static_cast<std::size_t>(y) * t.w + x] = (0.299f * c[0] + 0.587f * c[1] + 0.114f * c[2]) / 255.f;
    }
  return h;
}

} // namespace editor
