#include "SpriteUi/Animation/Spring.hpp"

#include "SpriteUi/Core/Math.hpp"

#include <algorithm>

namespace ToolEngine::SpriteUi::Animation {

namespace {

constexpr float kMaxDt = 1.0f / 30.0f;
// 8 subpassos de 1/240 s: omega*h <= 0.84 < 2, entao o Euler semi-implicito fica estavel.
constexpr int kSubsteps = 8;

} // namespace

bool SpringState::Step(float target, float dt, const SpringParams& params) noexcept {
    if (!IsFinite(value) || !IsFinite(velocity)) {
        value = 0.0f;
        velocity = 0.0f;
        return false;
    }
    if (!IsFinite(target) || !IsFinite(dt) || !IsFinite(params.frequency) ||
        !IsFinite(params.dampingRatio)) {
        return false;
    }
    if (dt <= 0.0f) return true;

    const float omega = std::clamp(params.frequency, 0.0f, 200.0f);
    const float zeta = std::clamp(params.dampingRatio, 0.0f, 20.0f);
    const float h = std::min(dt, kMaxDt) / static_cast<float>(kSubsteps);
    for (int i = 0; i < kSubsteps; ++i) {
        const float accel = omega * omega * (target - value) - 2.0f * zeta * omega * velocity;
        velocity += accel * h;
        value += velocity * h;
    }
    return true;
}

} // namespace ToolEngine::SpriteUi::Animation
