#pragma once

// Casca responsiva 4-zonas (Top, Left, Viewport, Right, Bottom recolhivel) e ajuste de barra lateral
// (FitRailBar). Em janelas estreitas ou baixas, protege a area da Viewport antes de cortar.
// Sem dependencias de SDL, i18n ou editor.

#include "SpriteUi/Core/Math.hpp"

#include <cstddef>
#include <cstdint>

namespace ToolEngine::SpriteUi::Widgets {

enum class ShellZone : std::uint8_t { Top, Left, Right, Bottom, Viewport };

struct ShellMetrics {
    float topH = 34.0f;
    float leftW = 42.0f;
    float rightW = 228.0f;
    float bottomOpenH = 96.0f;
    float bottomCollapsedH = 26.0f;
    float minViewportW = 140.0f;
    float minViewportH = 96.0f;
    float minRightW = 110.0f;
    float minBottomMarginH = 40.0f;
};

struct ShellLayout {
    Rect content{};
    Rect top{};
    Rect left{};
    Rect viewport{};
    Rect right{};
    Rect bottom{};
    Rect bottomHeader{};
    Rect bottomBody{};
    bool bottomOpen = false;
    bool showLeft = true;
    bool showRight = true;
    bool showBottom = true;
};

// Calcula as 5 regioes da casca a partir de `content`, preservando a Viewport minima.
[[nodiscard]] ShellLayout ComputeShellLayout(
    Rect content,
    bool bottomOpen,
    const ShellMetrics& metrics = {}) noexcept;

struct RailBarMetrics {
    float buttonSize = 28.0f;
    float gap = 4.0f;
    float separatorSpace = 6.0f;
    float padding = 8.0f;
    float minButtonSize = 14.0f;
};

// Encolhe botoes e espacos da barra lateral quando `availableHeight` e pequena, ate `minButtonSize`.
[[nodiscard]] RailBarMetrics FitRailBar(
    std::size_t itemCount,
    std::size_t groupChanges,
    float availableHeight,
    const RailBarMetrics& base = {}) noexcept;

} // namespace ToolEngine::SpriteUi::Widgets
