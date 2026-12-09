#pragma once

// Mistura de cores das transicoes (ui_anim.hpp) em OKLab, pela SpriteUI (Core/ColorMix.hpp).
// OKLab evita o "meio sujo" e a variacao de brilho da mistura linear entre cores distantes.
#include "sui_palette.hpp"
#include "ui_anim.hpp"

#include "SpriteUi/Core/ColorMix.hpp"

#include <cmath>

namespace editor::uianim {

// Cor da SpriteUI (linear, alfa premultiplicado, como sui::Srgb) entre a e b.
inline ToolEngine::SpriteUi::Vec4 mix(const ToolEngine::SpriteUi::Vec4& a, const ToolEngine::SpriteUi::Vec4& b, float t) {
  return ToolEngine::SpriteUi::MixOklabPremultiplied(a, b, t);
}

namespace detail {
inline float toLinear(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }
inline float toSrgb(float c) {
  c = c < 0.f ? 0.f : (c > 1.f ? 1.f : c);
  return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.f / 2.4f) - 0.055f;
}
}  // namespace detail

// Cor sRGB (palette::Rgb, alfa reto) entre a e b, misturada em OKLab.
inline palette::Rgb mix(const palette::Rgb& a, const palette::Rgb& b, float t) {
  using ToolEngine::SpriteUi::Vec4;
  const Vec4 m = ToolEngine::SpriteUi::MixOklabStraight(
      Vec4{detail::toLinear(a.r), detail::toLinear(a.g), detail::toLinear(a.b), a.a},
      Vec4{detail::toLinear(b.r), detail::toLinear(b.g), detail::toLinear(b.b), b.a}, t);
  return palette::Rgb{detail::toSrgb(m.x), detail::toSrgb(m.y), detail::toSrgb(m.z), m.w};
}

// Liga a mistura OKLab na troca de tema (sui_palette.hpp). Chamar uma vez na partida.
inline void installPaletteMix() {
  palette::mixHook() = [](const palette::Rgb& a, const palette::Rgb& b, float t) { return mix(a, b, t); };
}

}  // namespace editor::uianim
