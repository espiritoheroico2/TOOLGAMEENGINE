#pragma once

#include "SpriteUi/Animation/ToonMotion.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>

namespace ToolEngine::SpriteUi::Animation {

struct AnimState {
  float offsetX = 0.f;
  float offsetY = 0.f;
  float scaleX = 1.f;
  float scaleY = 1.f;
  float rotationRad = 0.f;
  float opacity = 1.f;
};

[[nodiscard]] inline float clampUnit(float t) noexcept {
  return std::isfinite(t) ? std::clamp(t, 0.f, 1.f) : 0.f;
}

[[nodiscard]] inline float applyEasing(Easing easing, float t) noexcept {
  return EvaluateEasing(easing, clampUnit(t));
}

using AnimatorFn = std::function<void(AnimState& out, float tEased, float strength)>;

class AnimRegistry {
 public:
  AnimRegistry() { registerBuiltins(); }

  void registerCustom(const std::string& name, AnimatorFn fn) {
    if (name.empty() || !fn) return;
    animators_[name] = std::move(fn);
  }

  [[nodiscard]] bool has(const std::string& name) const {
    return animators_.find(name) != animators_.end();
  }

  bool evaluate(const std::string& name, float tNorm, float strength, Easing easing, AnimState& out) const {
    const auto it = animators_.find(name);
    if (it == animators_.end()) return false;
    const float s = std::isfinite(strength) ? strength : 1.f;
    const float te = applyEasing(easing, tNorm);
    out = AnimState{};
    it->second(out, te, s);
    return true;
  }

 private:
  void registerBuiltins() {
    animators_["Fade"] = [](AnimState& out, float t, float) {
      out.opacity = std::clamp(t, 0.f, 1.f);
    };
    animators_["ScalePulse"] = [](AnimState& out, float t, float s) {
      const float pulse = 1.f + 0.15f * s * std::sin(t * 3.14159265f);
      out.scaleX = pulse;
      out.scaleY = pulse;
    };
    animators_["Shake"] = [](AnimState& out, float t, float s) {
      const float amp = 8.f * s * (1.f - std::clamp(t, 0.f, 1.f));
      out.offsetX = amp * std::sin(t * 6.2831853f * 4.f);
      out.offsetY = amp * 0.5f * std::cos(t * 6.2831853f * 3.f);
    };
    animators_["Rotate"] = [](AnimState& out, float t, float s) {
      out.rotationRad = t * 6.2831853f * s;
    };
    animators_["Slide"] = [](AnimState& out, float t, float s) {
      out.offsetX = (1.f - t) * 40.f * s;
    };
  }

  std::unordered_map<std::string, AnimatorFn> animators_;
};

}  // namespace ToolEngine::SpriteUi::Animation
