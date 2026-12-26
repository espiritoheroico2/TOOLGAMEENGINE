#include "SpriteUi/Widgets/ToolLayoutShell.hpp"

#include <algorithm>
#include <cmath>

namespace ToolEngine::SpriteUi::Widgets {

ShellLayout ComputeShellLayout(Rect content, bool bottomOpen, const ShellMetrics& metrics) noexcept {
    ShellLayout out;
    out.content = content;
    out.bottomOpen = bottomOpen;
    if (!IsFinite(content.position) || !IsFinite(content.size) ||
        content.size.x <= 0.0f || content.size.y <= 0.0f) {
        out.showLeft = false;
        out.showRight = false;
        out.showBottom = false;
        return out;
    }

    const float topH = std::min(std::max(0.0f, metrics.topH), content.size.y);
    out.top = {content.position, {content.size.x, topH}};

    const float remH = std::max(0.0f, content.size.y - topH);
    float botH = bottomOpen ? std::max(0.0f, metrics.bottomOpenH)
                            : std::max(0.0f, metrics.bottomCollapsedH);
    if (remH - botH < metrics.minViewportH) {
        if (bottomOpen && remH - metrics.bottomCollapsedH >= metrics.minViewportH) {
            botH = metrics.bottomCollapsedH;
            out.bottomOpen = false;
        } else if (remH >= metrics.bottomCollapsedH + metrics.minBottomMarginH) {
            botH = metrics.bottomCollapsedH;
            out.bottomOpen = false;
        } else {
            botH = 0.0f;
            out.showBottom = false;
            out.bottomOpen = false;
        }
    }

    const float midH = std::max(0.0f, remH - botH);
    const float midY = content.position.y + topH;

    float leftW = std::max(0.0f, metrics.leftW);
    float rightW = std::max(0.0f, metrics.rightW);
    if (content.size.x - leftW - rightW < metrics.minViewportW) {
        rightW = std::max(0.0f, content.size.x - leftW - metrics.minViewportW);
        if (rightW < metrics.minRightW) {
            rightW = 0.0f;
            out.showRight = false;
        }
        if (content.size.x - leftW < metrics.minViewportW) {
            leftW = 0.0f;
            out.showLeft = false;
        }
    }

    if (out.showLeft) out.left = {{content.position.x, midY}, {leftW, midH}};
    if (out.showRight) out.right = {{content.position.x + content.size.x - rightW, midY}, {rightW, midH}};
    out.viewport = {{content.position.x + leftW, midY},
                    {std::max(0.0f, content.size.x - leftW - rightW), midH}};

    if (out.showBottom && botH > 0.0f) {
        out.bottom = {{content.position.x, midY + midH}, {content.size.x, botH}};
        const float hdrH = std::min(std::max(0.0f, metrics.bottomCollapsedH), botH);
        out.bottomHeader = {out.bottom.position, {out.bottom.size.x, hdrH}};
        if (out.bottomOpen && botH > hdrH) {
            out.bottomBody = {{out.bottom.position.x, out.bottom.position.y + hdrH},
                              {out.bottom.size.x, botH - hdrH}};
        }
    }
    return out;
}

RailBarMetrics FitRailBar(std::size_t itemCount, std::size_t groupChanges,
                          float availableHeight, const RailBarMetrics& base) noexcept {
    RailBarMetrics out = base;
    if (itemCount == 0 || !IsFinite(availableHeight)) return out;

    const float n = static_cast<float>(itemCount);
    const float g = static_cast<float>(groupChanges);
    auto needed = [&]() noexcept {
        return 2.0f * out.padding + n * out.buttonSize + (n - 1.0f) * out.gap + g * out.separatorSpace;
    };
    if (needed() <= availableHeight) return out;

    out.gap = std::min(out.gap, 2.0f);
    out.separatorSpace = std::min(out.separatorSpace, 4.0f);
    out.padding = std::min(out.padding, 4.0f);
    const float excess = needed() - availableHeight;
    if (excess > 0.0f) {
        out.buttonSize = std::clamp(std::floor(out.buttonSize - excess / n),
                                    out.minButtonSize, base.buttonSize);
    }
    return out;
}

} // namespace ToolEngine::SpriteUi::Widgets
