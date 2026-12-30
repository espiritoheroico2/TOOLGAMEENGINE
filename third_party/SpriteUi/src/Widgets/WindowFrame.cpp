#include "SpriteUi/Widgets/WindowFrame.hpp"

#include <algorithm>

namespace ToolEngine::SpriteUi::Widgets {

namespace {

bool ContainsPoint(Rect rect, Vec2 point) noexcept {
    return point.x >= rect.position.x && point.x <= rect.position.x + rect.size.x &&
           point.y >= rect.position.y && point.y <= rect.position.y + rect.size.y;
}

Rect InsetRect(Rect rect, float inset) noexcept {
    const float width = std::max(0.0f, rect.size.x - 2.0f * inset);
    const float height = std::max(0.0f, rect.size.y - 2.0f * inset);
    return {{rect.position.x + inset, rect.position.y + inset}, {width, height}};
}

} // namespace

Rect WindowFrameHeader(Rect frame, const WindowFrameMetrics& metrics, bool docked) noexcept {
    const float height = std::clamp(metrics.headerHeight, 0.0f, std::max(0.0f, frame.size.y));
    const float width = docked ? std::min(std::max(0.0f, metrics.tabWidth), frame.size.x) : frame.size.x;
    return {frame.position, {width, height}};
}

Rect WindowFrameContent(Rect frame, const WindowFrameMetrics& metrics) noexcept {
    const Rect inside = InsetRect(frame, std::max(0.0f, metrics.borderWidth));
    const float top = std::clamp(metrics.headerHeight, 0.0f, inside.size.y);
    return {{inside.position.x, inside.position.y + top}, {inside.size.x, inside.size.y - top}};
}

Rect WindowFrameButtonRect(Rect frame, const WindowFrameMetrics& metrics, bool docked,
                           WindowFrameButton button) noexcept {
    const Rect header = WindowFrameHeader(frame, metrics, docked);
    const float size = std::max(0.0f, metrics.buttonSize);
    if (size <= 0.0f || header.size.y < size) return {};

    const float top = header.position.y + 0.5f * (header.size.y - size);
    const float closeX = header.position.x + header.size.x - metrics.buttonInset - size;
    if (button == WindowFrameButton::Help) {
        return WindowFrameHelpRect(frame, metrics, docked);
    }
    if (button == WindowFrameButton::Close) {
        if (closeX < header.position.x) return {};
        return {{closeX, top}, {size, size}};
    }
    if (docked) return {}; // a aba so tem o botao de fechar
    const float minimizeX = closeX - metrics.buttonGap - size;
    if (minimizeX < header.position.x) return {};
    return {{minimizeX, top}, {size, size}};
}

Rect WindowFrameTitleRect(Rect frame, const WindowFrameMetrics& metrics, bool docked, float textPadding) noexcept {
    const Rect header = WindowFrameHeader(frame, metrics, docked);
    // O botao mais a esquerda que coube limita o titulo. Sem botoes, o titulo vai ate a borda direita.
    const Rect minimize = WindowFrameButtonRect(frame, metrics, docked, WindowFrameButton::Minimize);
    const Rect close = WindowFrameButtonRect(frame, metrics, docked, WindowFrameButton::Close);
    float right = header.position.x + header.size.x;
    if (close.size.x > 0.0f) right = close.position.x - metrics.buttonGap;
    if (minimize.size.x > 0.0f) right = minimize.position.x - metrics.buttonGap;
    float left = header.position.x + textPadding;
    const Rect help = WindowFrameHelpRect(frame, metrics, docked);
    if (help.size.x > 0.0f) {
        left = help.position.x + help.size.x + std::max(0.0f, metrics.helpGap);
    }
    return {{left, header.position.y}, {std::max(0.0f, right - left), header.size.y}};
}

float WindowFrameCornerRadius(Rect frame, float requested) noexcept {
    if (!IsFinite(requested) || !IsFinite(frame.size)) return 0.0f;
    const float limit = 0.5f * std::min(frame.size.x, frame.size.y);
    return std::clamp(requested, 0.0f, std::max(0.0f, limit));
}

WindowFramePart WindowFramePartAt(Rect frame, const WindowFrameMetrics& metrics, bool docked, Vec2 point) noexcept {
    if (!IsFinite(point) || !ContainsPoint(frame, point)) return WindowFramePart::Outside;
    // Botao ausente tem tamanho zero: nao pode casar com o ponto (0, 0).
    const Rect close = WindowFrameButtonRect(frame, metrics, docked, WindowFrameButton::Close);
    if (close.size.x > 0.0f && ContainsPoint(close, point)) return WindowFramePart::Close;
    const Rect minimize = WindowFrameButtonRect(frame, metrics, docked, WindowFrameButton::Minimize);
    if (minimize.size.x > 0.0f && ContainsPoint(minimize, point)) return WindowFramePart::Minimize;
    const Rect help = WindowFrameHelpRect(frame, metrics, docked);
    if (help.size.x > 0.0f && ContainsPoint(help, point)) return WindowFramePart::Help;
    if (ContainsPoint(WindowFrameHeader(frame, metrics, docked), point)) return WindowFramePart::Header;
    if (ContainsPoint(WindowFrameContent(frame, metrics), point)) return WindowFramePart::Content;
    return WindowFramePart::Border;
}

float WindowFrameClampScroll(float offset, float contentExtent, float viewExtent) noexcept {
    if (!IsFinite(offset) || !IsFinite(contentExtent) || !IsFinite(viewExtent)) return 0.0f;
    const float range = std::max(0.0f, contentExtent - viewExtent);
    return std::clamp(offset, 0.0f, range);
}

Rect WindowFrameHelpRect(Rect frame, const WindowFrameMetrics& metrics, bool docked, float leftInset) noexcept {
    if (!metrics.showHelpButton || !IsFinite(frame.position) || !IsFinite(frame.size)) return {};
    const Rect header = WindowFrameHeader(frame, metrics, docked);
    const float size = std::max(0.0f, metrics.helpButtonSize);
    if (size <= 0.0f || header.size.y < size) return {};
    const float inset = leftInset >= 0.0f ? leftInset : metrics.helpLeftInset;
    const float x = header.position.x + std::max(0.0f, inset);
    const float y = header.position.y + 0.5f * (header.size.y - size);
    const Rect close = WindowFrameButtonRect(frame, metrics, docked, WindowFrameButton::Close);
    const float limitX = (close.size.x > 0.0f) ? (close.position.x - metrics.buttonGap) : (header.position.x + header.size.x);
    if (x + size > limitX) return {};
    return {{x, y}, {size, size}};
}

WindowResizeEdge WindowFrameResizeEdgeAt(Rect frame, const WindowFrameMetrics& metrics, Vec2 point) noexcept {
    if (!IsFinite(point) || !IsFinite(frame.position) || !IsFinite(frame.size)) return WindowResizeEdge::None;
    const float band = metrics.resizeBand;
    if (!IsFinite(band) || band <= 0.0f || frame.size.x <= 0.0f || frame.size.y <= 0.0f) {
        return WindowResizeEdge::None;
    }
    const Rect outer{{frame.position.x - band, frame.position.y - band},
                     {frame.size.x + 2.0f * band, frame.size.y + 2.0f * band}};
    if (!ContainsPoint(outer, point)) return WindowResizeEdge::None;

    WindowResizeEdge mask = WindowResizeEdge::None;
    if (point.x < frame.position.x + band) mask = mask | WindowResizeEdge::Left;
    if (point.x >= frame.position.x + frame.size.x - band) mask = mask | WindowResizeEdge::Right;
    if (point.y < frame.position.y + band) mask = mask | WindowResizeEdge::Top;
    if (point.y >= frame.position.y + frame.size.y - band) mask = mask | WindowResizeEdge::Bottom;
    return mask;
}

float WindowFrameFitTitleTabWidth(float baseTabWidth, float titleStartOffset, float titleWidth,
                                  const WindowFrameMetrics& metrics) noexcept {
    if (!IsFinite(baseTabWidth) || !IsFinite(titleStartOffset) || !IsFinite(titleWidth)) {
        return std::max(0.0f, baseTabWidth);
    }
    const float need = std::max(0.0f, titleStartOffset) + std::max(0.0f, titleWidth) +
                       2.0f * std::max(0.0f, metrics.buttonGap) + std::max(0.0f, metrics.buttonSize) +
                       std::max(0.0f, metrics.buttonInset);
    return std::max(baseTabWidth, std::ceil(need));
}

} // namespace ToolEngine::SpriteUi::Widgets
