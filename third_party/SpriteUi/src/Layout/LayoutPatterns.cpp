#include "SpriteUi/Layout/LayoutPatterns.hpp"

#include "SpriteUi/Core/Math.hpp"

#include <algorithm>
#include <cmath>

namespace ToolEngine::SpriteUi::Patterns {

namespace {

constexpr float kMediumMin = 600.0f;
constexpr float kExpandedMin = 1024.0f;
constexpr float kWideMin = 1440.0f;

} // namespace

Breakpoint BreakpointFromWidth(float width) noexcept {
    if (!IsFinite(width) || width < kMediumMin) return Breakpoint::Compact;
    if (width < kExpandedMin) return Breakpoint::Medium;
    if (width < kWideMin) return Breakpoint::Expanded;
    return Breakpoint::Wide;
}

std::uint32_t GridColumnCount(float availableWidth, float minItemWidth, float gap,
                              std::uint32_t maxColumns) noexcept {
    const std::uint32_t limit = std::max<std::uint32_t>(maxColumns, 1u);
    if (!IsFinite(availableWidth) || !IsFinite(minItemWidth) || availableWidth <= 0.0f ||
        minItemWidth <= 0.0f) {
        return 1u;
    }
    if (!IsFinite(gap) || gap < 0.0f) gap = 0.0f;
    // n itens ocupam n*min + (n-1)*gap, entao n <= (avail+gap)/(min+gap). Em double para nao perder precisao.
    const double fit = (static_cast<double>(availableWidth) + gap) / (static_cast<double>(minItemWidth) + gap);
    // Clamp antes do cast: evita UB de double->inteiro fora da faixa.
    const double clamped = std::clamp(std::floor(fit), 1.0, static_cast<double>(limit));
    return static_cast<std::uint32_t>(clamped);
}

bool ShouldUseRow(float availableWidth, std::uint32_t childCount, float minChildWidth, float gap) noexcept {
    if (childCount == 0u || !IsFinite(availableWidth) || !IsFinite(minChildWidth) || availableWidth < 0.0f ||
        minChildWidth < 0.0f) {
        return false;
    }
    if (!IsFinite(gap) || gap < 0.0f) gap = 0.0f;
    // childCount >= 1 aqui, entao childCount - 1 nao da underflow.
    const double need = static_cast<double>(childCount) * minChildWidth +
                        static_cast<double>(childCount - 1u) * gap;
    return need <= static_cast<double>(availableWidth);
}

} // namespace ToolEngine::SpriteUi::Patterns
