// ToolEngine - Estado leve de animacao para entidades e instanciamento VAT.
#pragma once
#include <cmath>
#include <cstdint>

namespace tool::scene {

struct AnimStateComp {
  std::uint32_t clipId = 0;
  float time = 0.f;
  float speed = 1.f;
  float blend = 1.f;
  std::uint32_t boneOffset = 0;
  bool useVat = false;
  bool playing = true;
};

inline void advanceAnim(AnimStateComp& a, float dt, float clipDuration, bool loop = true) noexcept {
  if (!a.playing || !std::isfinite(dt) || !std::isfinite(a.speed) || !std::isfinite(clipDuration) || dt <= 0.f || clipDuration <= 0.f) return;
  if (!std::isfinite(a.time)) a.time = 0.f;
  a.time += dt * a.speed;
  if (loop) {
    a.time = std::fmod(a.time, clipDuration);
    if (a.time < 0.f) a.time += clipDuration;
  } else if (a.time >= clipDuration) {
    a.time = clipDuration;
    if (a.speed >= 0.f) a.playing = false;
  } else if (a.time <= 0.f) {
    a.time = 0.f;
    if (a.speed < 0.f) a.playing = false;
  }
}

}  // namespace tool::scene
