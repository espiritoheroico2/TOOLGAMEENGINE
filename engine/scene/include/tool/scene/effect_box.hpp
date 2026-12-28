#pragma once

// Caixa de Efeitos (EffectBoxComp / Efx Area): volume espacial com prioridade e fade na borda.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tool::scene {

struct EffectBoxComp {
  enum class Shape : std::uint8_t { Box = 0, Sphere = 1, Global = 2 };

  Shape shape = Shape::Box;
  float halfExtents[3]{5.f, 3.f, 5.f};
  float radius = 5.f;
  float blendDistance = 1.5f;
  int priority = 0;
  bool enabled = true;

  bool overridePostFx = false;
  float exposure = 1.f;
  float saturation = 1.f;

  bool overrideFog = false;
  float fogDensity = 0.02f;
  float fogColor[3]{0.6f, 0.7f, 0.8f};

  bool overrideReverb = false;
  float reverbWet = 0.35f;
  float reverbRoomSize = 1.5f;

  bool overrideParticles = false;
  float particleRateScale = 1.f;
};

[[nodiscard]] inline bool finiteVec3(const float v[3]) noexcept {
  return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}

[[nodiscard]] inline float evaluateWeight(const EffectBoxComp& b, const float center[3],
                                          const float samplePos[3]) noexcept {
  if (!b.enabled || !finiteVec3(center) || !finiteVec3(samplePos)) return 0.f;
  if (b.shape == EffectBoxComp::Shape::Global) return 1.f;

  float dist = 0.f;
  if (b.shape == EffectBoxComp::Shape::Sphere) {
    const float dx = samplePos[0] - center[0];
    const float dy = samplePos[1] - center[1];
    const float dz = samplePos[2] - center[2];
    const float r = std::isfinite(b.radius) ? std::max(0.f, b.radius) : 0.f;
    dist = std::sqrt(dx * dx + dy * dy + dz * dz) - r;
  } else {
    const float hx = std::isfinite(b.halfExtents[0]) ? std::max(0.f, b.halfExtents[0]) : 0.f;
    const float hy = std::isfinite(b.halfExtents[1]) ? std::max(0.f, b.halfExtents[1]) : 0.f;
    const float hz = std::isfinite(b.halfExtents[2]) ? std::max(0.f, b.halfExtents[2]) : 0.f;
    const float ox = std::max(0.f, std::fabs(samplePos[0] - center[0]) - hx);
    const float oy = std::max(0.f, std::fabs(samplePos[1] - center[1]) - hy);
    const float oz = std::max(0.f, std::fabs(samplePos[2] - center[2]) - hz);
    dist = std::sqrt(ox * ox + oy * oy + oz * oz);
  }
  if (dist <= 0.f) return 1.f;
  const float blend = std::isfinite(b.blendDistance) ? std::max(0.f, b.blendDistance) : 0.f;
  if (blend <= 1e-6f) return 0.f;
  return std::clamp(1.f - dist / blend, 0.f, 1.f);
}

}  // namespace tool::scene
