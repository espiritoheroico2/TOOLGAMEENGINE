// Mistura da nevoa de um volume (Efx Area) sobre a nevoa global enviada a GPU. Puro, sem GPU.
#pragma once
#include <algorithm>

#include "tool/render/postfx.hpp"

namespace tool::render {

// `weight` 0..1. O volume so define densidade e cor: dentro dele (peso 1) a nevoa comeca na camera e nao cai com a altura.
inline void blendFogVolume(AerialFogSettings& fog, const Vec3& color, f32 density, f32 weight) {
  const f32 w = std::clamp(weight, 0.f, 1.f);
  if (w <= 0.f) return;
  if (!fog.enabled) {   // sem nevoa global: parte do zero, sem herdar os padroes desligados
    fog.enabled = true;
    fog.color = color;
    fog.density = fog.startDist = fog.heightFalloff = 0.f;
  }
  auto mix = [w](f32 a, f32 b) { return a * (1.f - w) + b * w; };
  fog.color = {mix(fog.color.x, color.x), mix(fog.color.y, color.y), mix(fog.color.z, color.z)};
  fog.density = mix(fog.density, density);
  fog.startDist = mix(fog.startDist, 0.f);
  fog.heightFalloff = mix(fog.heightFalloff, 0.f);
}

}  // namespace tool::render
