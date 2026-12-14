#pragma once

#include "SpriteUi/Animation/Spring.hpp"
#include "SpriteUi/Core/ColorMix.hpp"
#include "SpriteUi/Core/Handle.hpp"
#include "SpriteUi/Core/Math.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace ToolEngine::SpriteUi::Animation {

struct SpringPresets {
    static constexpr SpringParams Snappy() noexcept { return {24.0f, 0.95f}; }
    static constexpr SpringParams Smooth() noexcept { return {14.0f, 1.0f}; }
    static constexpr SpringParams Bouncy() noexcept { return {18.0f, 0.68f}; }
};

enum class TransitionProps : std::uint32_t {
    Color        = 1u << 0,
    CornerRadius = 1u << 1,
    BorderColor  = 1u << 2,
    Scale        = 1u << 3,
    Elevation    = 1u << 4,
    All          = 0x1Fu
};

[[nodiscard]] constexpr std::uint32_t operator|(TransitionProps a, TransitionProps b) noexcept {
    return static_cast<std::uint32_t>(a) | static_cast<std::uint32_t>(b);
}

[[nodiscard]] constexpr std::uint32_t operator|(std::uint32_t a, TransitionProps b) noexcept {
    return a | static_cast<std::uint32_t>(b);
}

[[nodiscard]] constexpr std::uint32_t operator|(TransitionProps a, std::uint32_t b) noexcept {
    return static_cast<std::uint32_t>(a) | b;
}

[[nodiscard]] constexpr bool HasTransitionProp(std::uint32_t mask, TransitionProps prop) noexcept {
    return (mask & static_cast<std::uint32_t>(prop)) != 0u;
}

struct TransitionSpec {
    std::uint32_t propertyMask = static_cast<std::uint32_t>(TransitionProps::All);
    float durationSeconds = 0.14f;
    SpringParams spring = SpringPresets::Snappy();
    bool useSpring = true;
};

struct AnimatedStyleTarget {
    Vec4 fillColor{0.0f, 0.0f, 0.0f, 0.0f};
    Vec4 borderColor{0.0f, 0.0f, 0.0f, 0.0f};
    float cornerRadii[4]{0.0f, 0.0f, 0.0f, 0.0f};
    float scale = 1.0f;
    float elevation = 0.0f;
};

class StyleAnimator {
public:
    AnimatedStyleTarget Advance(
        UIHandle id,
        const AnimatedStyleTarget& target,
        float dt,
        const TransitionSpec& spec = {},
        bool reducedMotion = false)
    {
        if (!id.IsValid()) return target;

        const std::uint64_t key = id.Pack();
        auto it = entries_.find(key);

        if (reducedMotion) {
            if (it != entries_.end()) {
                it->second.from = target;
                it->second.goal = target;
                it->second.progress = {1.0f, 0.0f};
                it->second.active = false;
                it->second.useSpring = spec.useSpring;
                it->second.lastEpoch = epoch_;
            }
            return target;
        }

        if (it == entries_.end()) {
            Entry e{};
            e.from = target;
            e.goal = target;
            e.progress = {1.0f, 0.0f};
            e.active = false;
            e.useSpring = spec.useSpring;
            e.lastEpoch = epoch_;
            entries_.emplace(key, e);
            return target;
        }

        Entry& e = it->second;
        e.lastEpoch = epoch_;

        if (!TargetsEqual(e.goal, target)) {
            const AnimatedStyleTarget current = Evaluate(e, spec.propertyMask, target);
            const float prevVel = e.progress.velocity;

            // Project previous progress velocity onto the new target delta so mid-flight
            // interruptions (e.g. hover-on -> hover-off) preserve momentum without exploding.
            float dotOldNew = 0.0f;
            float normOldSq = 0.0f;
            float normNewSq = 0.0f;
            auto accum = [&](float dOld, float dNew, float weight = 1.0f) noexcept {
                dotOldNew += dOld * dNew * weight;
                normOldSq += dOld * dOld * weight;
                normNewSq += dNew * dNew * weight;
            };
            if (HasTransitionProp(spec.propertyMask, TransitionProps::Color)) {
                accum(e.goal.fillColor.x - e.from.fillColor.x, target.fillColor.x - current.fillColor.x);
                accum(e.goal.fillColor.y - e.from.fillColor.y, target.fillColor.y - current.fillColor.y);
                accum(e.goal.fillColor.z - e.from.fillColor.z, target.fillColor.z - current.fillColor.z);
                accum(e.goal.fillColor.w - e.from.fillColor.w, target.fillColor.w - current.fillColor.w);
            }
            if (HasTransitionProp(spec.propertyMask, TransitionProps::BorderColor)) {
                accum(e.goal.borderColor.x - e.from.borderColor.x, target.borderColor.x - current.borderColor.x);
                accum(e.goal.borderColor.y - e.from.borderColor.y, target.borderColor.y - current.borderColor.y);
                accum(e.goal.borderColor.z - e.from.borderColor.z, target.borderColor.z - current.borderColor.z);
                accum(e.goal.borderColor.w - e.from.borderColor.w, target.borderColor.w - current.borderColor.w);
            }
            if (HasTransitionProp(spec.propertyMask, TransitionProps::CornerRadius)) {
                for (int i = 0; i < 4; ++i) {
                    accum(e.goal.cornerRadii[i] - e.from.cornerRadii[i],
                          target.cornerRadii[i] - current.cornerRadii[i], 0.01f);
                }
            }
            if (HasTransitionProp(spec.propertyMask, TransitionProps::Scale)) {
                accum(e.goal.scale - e.from.scale, target.scale - current.scale);
            }
            if (HasTransitionProp(spec.propertyMask, TransitionProps::Elevation)) {
                accum(e.goal.elevation - e.from.elevation, target.elevation - current.elevation, 0.01f);
            }

            e.from = current;
            e.goal = target;
            e.useSpring = spec.useSpring;

            if (normNewSq <= 1.0e-8f) {
                e.progress = {1.0f, 0.0f};
                e.active = false;
                return target;
            }

            e.progress.value = 0.0f;
            if (spec.useSpring && normOldSq > 1.0e-8f && IsFinite(prevVel)) {
                const float cosTheta = dotOldNew / std::sqrt(normOldSq * normNewSq);
                const float ratio = std::clamp(std::sqrt(normOldSq / normNewSq), 0.25f, 2.0f);
                e.progress.velocity = prevVel * cosTheta * ratio;
            } else {
                e.progress.velocity = 0.0f;
            }
            e.active = true;
        }

        if (!e.active) {
            return target;
        }

        const float safeDt = (IsFinite(dt) && dt > 0.0f) ? dt : 0.0f;
        e.useSpring = spec.useSpring;

        if (spec.useSpring) {
            if (safeDt > 0.0f) {
                if (!e.progress.Step(1.0f, safeDt, spec.spring)) {
                    e.from = target;
                    e.progress = {1.0f, 0.0f};
                    e.active = false;
                    return target;
                }
            }
            constexpr float kSettlePosEps = 1.0e-3f;
            constexpr float kSettleVelEps = 1.0e-3f;
            if (std::abs(1.0f - e.progress.value) <= kSettlePosEps &&
                std::abs(e.progress.velocity) <= kSettleVelEps) {
                e.from = target;
                e.progress = {1.0f, 0.0f};
                e.active = false;
                return target;
            }
        } else {
            const float dur = IsFinite(spec.durationSeconds) ? spec.durationSeconds : 0.0f;
            if (dur <= 1.0e-6f) {
                e.from = target;
                e.progress = {1.0f, 0.0f};
                e.active = false;
                return target;
            }
            if (safeDt > 0.0f) {
                e.progress.value = std::min(1.0f, e.progress.value + safeDt / dur);
            }
            e.progress.velocity = 0.0f;
            if (e.progress.value >= 1.0f) {
                e.from = target;
                e.progress = {1.0f, 0.0f};
                e.active = false;
                return target;
            }
        }

        return Evaluate(e, spec.propertyMask, target);
    }

    [[nodiscard]] bool IsBusy() const noexcept {
        for (const auto& [key, entry] : entries_) {
            (void)key;
            if (entry.active) return true;
        }
        return false;
    }

    std::size_t PruneStale(std::uint32_t maxStaleFrames = 3) noexcept {
        std::size_t removed = 0;
        for (auto it = entries_.begin(); it != entries_.end();) {
            if ((epoch_ - it->second.lastEpoch) > maxStaleFrames) {
                it = entries_.erase(it);
                ++removed;
            } else {
                ++it;
            }
        }
        ++epoch_;
        return removed;
    }

    [[nodiscard]] std::size_t Size() const noexcept { return entries_.size(); }
    void Clear() noexcept { entries_.clear(); }

private:
    struct Entry {
        AnimatedStyleTarget from{};
        AnimatedStyleTarget goal{};
        SpringState progress{1.0f, 0.0f};
        std::uint64_t lastEpoch = 0;
        bool useSpring = true;
        bool active = false;
    };

    [[nodiscard]] static bool Vec4Equal(Vec4 a, Vec4 b) noexcept {
        return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
    }

    [[nodiscard]] static bool TargetsEqual(const AnimatedStyleTarget& a, const AnimatedStyleTarget& b) noexcept {
        return Vec4Equal(a.fillColor, b.fillColor) &&
               Vec4Equal(a.borderColor, b.borderColor) &&
               a.cornerRadii[0] == b.cornerRadii[0] &&
               a.cornerRadii[1] == b.cornerRadii[1] &&
               a.cornerRadii[2] == b.cornerRadii[2] &&
               a.cornerRadii[3] == b.cornerRadii[3] &&
               a.scale == b.scale &&
               a.elevation == b.elevation;
    }

    [[nodiscard]] static float EaseOutCubic(float t) noexcept {
        const float u = 1.0f - Clamp01(t);
        return 1.0f - u * u * u;
    }

    [[nodiscard]] static AnimatedStyleTarget Evaluate(
        const Entry& e,
        std::uint32_t mask,
        const AnimatedStyleTarget& target) noexcept
    {
        const float rawT = e.useSpring ? e.progress.value : EaseOutCubic(e.progress.value);
        const float t01 = Clamp01(rawT);
        AnimatedStyleTarget out = target;
        if (HasTransitionProp(mask, TransitionProps::Color)) {
            out.fillColor = MixOklabPremultiplied(e.from.fillColor, e.goal.fillColor, t01);
        }
        if (HasTransitionProp(mask, TransitionProps::BorderColor)) {
            out.borderColor = MixOklabPremultiplied(e.from.borderColor, e.goal.borderColor, t01);
        }
        if (HasTransitionProp(mask, TransitionProps::CornerRadius)) {
            for (int i = 0; i < 4; ++i) {
                out.cornerRadii[i] = std::max(
                    0.0f,
                    e.from.cornerRadii[i] + (e.goal.cornerRadii[i] - e.from.cornerRadii[i]) * rawT);
            }
        }
        if (HasTransitionProp(mask, TransitionProps::Scale)) {
            out.scale = std::max(0.0f, e.from.scale + (e.goal.scale - e.from.scale) * rawT);
        }
        if (HasTransitionProp(mask, TransitionProps::Elevation)) {
            out.elevation = e.from.elevation + (e.goal.elevation - e.from.elevation) * rawT;
        }
        return out;
    }

    std::unordered_map<std::uint64_t, Entry> entries_;
    std::uint64_t epoch_ = 0;
};

} // namespace ToolEngine::SpriteUi::Animation
