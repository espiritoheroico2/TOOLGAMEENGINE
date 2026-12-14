#pragma once

#include "SpriteUi/Core/Math.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ToolEngine::SpriteUi {

// Design-system tokens in premultiplied linear RGBA and logical pixels.
struct ThemeTokens {
    Vec4 surface0{0.015f, 0.016f, 0.020f, 1.0f};
    Vec4 surface1{0.024f, 0.026f, 0.032f, 1.0f};
    Vec4 surface2{0.042f, 0.045f, 0.055f, 1.0f};
    Vec4 surface3{0.068f, 0.072f, 0.086f, 1.0f};

    Vec4 textPrimary{0.86f, 0.87f, 0.90f, 1.0f};
    Vec4 textSecondary{0.52f, 0.54f, 0.59f, 1.0f};
    Vec4 textMuted{0.28f, 0.30f, 0.34f, 1.0f};

    Vec4 accent{0.07f, 0.32f, 0.85f, 1.0f};
    Vec4 danger{0.76f, 0.09f, 0.11f, 1.0f};
    Vec4 hairline{0.14f, 0.14f, 0.15f, 0.16f};

    float spaceScale[5]{4.0f, 8.0f, 12.0f, 16.0f, 24.0f};

    float radiusSm = 4.0f;
    float radiusMd = 8.0f;
    float radiusLg = 12.0f;

    float elevation[4]{0.0f, 2.0f, 6.0f, 16.0f};

    float fontSizeSm = 11.0f;
    float fontSizeMd = 12.0f;
    float fontSizeLg = 14.0f;
    float fontSizeTitle = 16.0f;

    [[nodiscard]] static constexpr ThemeTokens Dark() noexcept {
        return ThemeTokens{};
    }
};

[[nodiscard]] inline float ConcentricRadius(float outerRadius, float padding) noexcept {
    if (!IsFinite(outerRadius) || !IsFinite(padding)) return 0.0f;
    return std::max(0.0f, outerRadius - padding);
}

// Scoped theme stack; Push() inherits the active tokens, Pop() restores the previous level.
class StyleScope {
public:
    explicit StyleScope(ThemeTokens root = ThemeTokens::Dark()) : stack_{root} {}

    void Push() {
        stack_.push_back(stack_.back());
    }

    void Push(const ThemeTokens& tokens) {
        stack_.push_back(tokens);
    }

    void Pop() noexcept {
        if (stack_.size() > 1) {
            stack_.pop_back();
        }
    }

    [[nodiscard]] const ThemeTokens& Current() const noexcept {
        return stack_.back();
    }

    [[nodiscard]] ThemeTokens& Current() noexcept {
        return stack_.back();
    }

    [[nodiscard]] std::size_t Depth() const noexcept {
        return stack_.size();
    }

private:
    std::vector<ThemeTokens> stack_;
};

enum class OverflowMode : std::uint8_t {
    Visible,
    Hidden,
    Clip,
    Scroll,
    Auto
};

enum class PointerEventsMode : std::uint8_t {
    Auto,
    None,
    SelfOnly,
    ChildrenOnly
};

enum class FocusSource : std::uint8_t {
    None,
    Pointer,
    Keyboard
};

enum class PseudoState : std::uint8_t {
    None         = 0,
    Hover        = 1u << 0,
    Active       = 1u << 1,
    FocusVisible = 1u << 2,
    Disabled     = 1u << 3,
    Selected     = 1u << 4,
    FocusWithin  = 1u << 5
};

[[nodiscard]] constexpr PseudoState operator|(PseudoState a, PseudoState b) noexcept {
    return static_cast<PseudoState>(
        static_cast<std::uint8_t>(a) | static_cast<std::uint8_t>(b));
}

[[nodiscard]] constexpr PseudoState operator&(PseudoState a, PseudoState b) noexcept {
    return static_cast<PseudoState>(
        static_cast<std::uint8_t>(a) & static_cast<std::uint8_t>(b));
}

constexpr PseudoState& operator|=(PseudoState& a, PseudoState b) noexcept {
    a = a | b;
    return a;
}

constexpr PseudoState& operator&=(PseudoState& a, PseudoState b) noexcept {
    a = a & b;
    return a;
}

enum class ContainerSizeClass : std::uint8_t {
    Compact,
    Medium,
    Expanded
};

[[nodiscard]] inline ContainerSizeClass ClassifyContainer(float width) noexcept {
    if (!IsFinite(width) || width < 280.0f) return ContainerSizeClass::Compact;
    if (width < 640.0f) return ContainerSizeClass::Medium;
    return ContainerSizeClass::Expanded;
}

[[nodiscard]] constexpr bool FocusRingVisible(PseudoState state, FocusSource source) noexcept {
    return (state & PseudoState::FocusVisible) != PseudoState::None &&
           source == FocusSource::Keyboard;
}

} // namespace ToolEngine::SpriteUi
