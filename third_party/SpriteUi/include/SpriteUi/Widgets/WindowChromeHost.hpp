#pragma once

// Hospedeiro agnostico de moldura (WindowChromeHost): gerencia posicao flutuante ou encaixada (dock),
// minimizacao, arraste pelo cabecalho/grip, redimensionamento pelas bordas e abertura de ajuda ("?").
// Sem dependencias de SDL ou editor.

#include "SpriteUi/Core/Math.hpp"
#include "SpriteUi/Widgets/DockInteraction.hpp"
#include "SpriteUi/Widgets/WindowFrame.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace ToolEngine::SpriteUi::Widgets {

enum class WindowChromeEvent : std::uint8_t {
    None,
    Close,
    DragStart,
    Help,
    Minimize,
    Resize
};

struct WindowChromeConfig {
    float margin = 16.0f;
    float bottomGap = 40.0f;
    float gripWidth = 14.0f;
    float keepVisibleX = 80.0f;
    float minWidth = 220.0f;
    float minContentHeight = 60.0f;
};

class WindowChromeHost {
public:
    explicit WindowChromeHost(
        WindowFrameMetrics metrics = {},
        WindowChromeConfig config = {}) noexcept
        : metrics_(metrics), baseTabWidth_(metrics.tabWidth), config_(config) {}

    void Place(Rect viewport, std::optional<Rect> dockRect, Vec2 requestedSize,
               float firstX = -1.0f) noexcept {
        lastViewport_ = viewport;
        if (dockRect) {
            docked_ = true;
            fullHeight_ = std::max(0.0f, dockRect->size.y);
            const float shown = minimized_ ? std::min(metrics_.headerHeight, fullHeight_) : fullHeight_;
            frame_ = {dockRect->position, {std::max(0.0f, dockRect->size.x), shown}};
            placed_ = true;
            return;
        }
        if (docked_) {
            Undock(frame_.position);
        }
        PlaceFloating(viewport, requestedSize, firstX);
    }

    void Undock(Vec2 at) noexcept {
        docked_ = false;
        pos_ = at;
        placed_ = true;
    }

    void ToggleMinimized() noexcept {
        minimized_ = !minimized_;
        frame_.size.y = minimized_ ? std::min(metrics_.headerHeight, frame_.size.y) : fullHeight_;
    }

    void ResetInteraction() noexcept {
        dragging_ = false;
        resizing_ = false;
    }

    [[nodiscard]] WindowChromeEvent ButtonAt(Vec2 p) noexcept {
        if (!placed_ || !IsFinite(p)) return WindowChromeEvent::None;
        const WindowFramePart part = WindowFramePartAt(frame_, metrics_, docked_, p);
        if (part == WindowFramePart::Close) return WindowChromeEvent::Close;
        if (part == WindowFramePart::Minimize) {
            ToggleMinimized();
            return WindowChromeEvent::Minimize;
        }
        if (part == WindowFramePart::Help) return WindowChromeEvent::Help;
        return WindowChromeEvent::None;
    }

    [[nodiscard]] bool BeginResize(Vec2 p) noexcept {
        if (!placed_ || docked_ || minimized_ || !IsFinite(p)) return false;
        const WindowResizeEdge edge = WindowFrameResizeEdgeAt(frame_, metrics_, p);
        if (edge == WindowResizeEdge::None) return false;
        const WindowFramePart part = WindowFramePartAt(frame_, metrics_, docked_, p);
        if (part == WindowFramePart::Close || part == WindowFramePart::Minimize) {
            constexpr float kOuterSide = 4.0f;
            const bool horizontal = (edge & (WindowResizeEdge::Left | WindowResizeEdge::Right)) !=
                                    WindowResizeEdge::None;
            const bool outerSide = horizontal &&
                                   (p.x < frame_.position.x + kOuterSide ||
                                    p.x >= frame_.position.x + frame_.size.x - kOuterSide);
            if (!outerSide) return false;
        }
        resizing_ = true;
        resizeMask_ = edge;
        startRect_ = frame_;
        startPointer_ = p;
        return true;
    }

    [[nodiscard]] WindowChromeEvent PointerDown(Vec2 p) noexcept {
        if (!placed_ || !IsFinite(p)) return WindowChromeEvent::None;
        const WindowChromeEvent btn = ButtonAt(p);
        if (btn != WindowChromeEvent::None) return btn;
        const Rect grip = GripRect();
        const Rect head = HeaderRect();
        if (Contains(grip, p) || (!docked_ && Contains(head, p))) {
            dragging_ = true;
            grab_ = {p.x - pos_.x, p.y - pos_.y};
            return WindowChromeEvent::DragStart;
        }
        if (BeginResize(p)) return WindowChromeEvent::Resize;
        return WindowChromeEvent::None;
    }

    void PointerMove(Vec2 p, Rect viewport) noexcept {
        if (!IsFinite(p)) return;
        lastViewport_ = viewport;
        if (dragging_) {
            pos_ = {p.x - grab_.x, p.y - grab_.y};
            frame_.position = pos_;
        }
        if (!resizing_) return;
        ApplyResize(p, viewport);
    }

    void PointerUp() noexcept { ResetInteraction(); }

    void FitTitle(float titleWidth, float textPadding = 8.0f) noexcept {
        const Rect title = TitleRect(textPadding);
        const float offset = title.position.x - frame_.position.x;
        metrics_.tabWidth = WindowFrameFitTitleTabWidth(baseTabWidth_, offset, titleWidth, metrics_);
    }

    [[nodiscard]] WindowFrameMetrics& MutableMetrics() noexcept { return metrics_; }
    [[nodiscard]] const WindowFrameMetrics& Metrics() const noexcept { return metrics_; }
    [[nodiscard]] Rect FrameRect() const noexcept { return frame_; }
    [[nodiscard]] Rect HeaderRect() const noexcept { return WindowFrameHeader(frame_, metrics_, docked_); }
    [[nodiscard]] Rect ContentRect() const noexcept { return WindowFrameContent(frame_, metrics_); }
    [[nodiscard]] Rect TitleRect(float textPadding = 8.0f) const noexcept {
        return WindowFrameTitleRect(frame_, metrics_, docked_, textPadding);
    }
    [[nodiscard]] Rect HelpRect() const noexcept { return WindowFrameHelpRect(frame_, metrics_, docked_); }
    [[nodiscard]] Rect GripRect() const noexcept { return WindowGripRect(HeaderRect(), config_.gripWidth); }
    [[nodiscard]] bool Docked() const noexcept { return docked_; }
    [[nodiscard]] bool Minimized() const noexcept { return minimized_; }
    [[nodiscard]] bool Dragging() const noexcept { return dragging_; }
    [[nodiscard]] bool Resizing() const noexcept { return resizing_; }
    [[nodiscard]] bool Placed() const noexcept { return placed_; }

private:
    static bool Contains(Rect r, Vec2 p) noexcept {
        return p.x >= r.position.x && p.x < r.position.x + r.size.x &&
               p.y >= r.position.y && p.y < r.position.y + r.size.y;
    }

    void PlaceFloating(Rect viewport, Vec2 requestedSize, float firstX) noexcept {
        const float reqW = userSized_ ? userSize_.x : requestedSize.x;
        const float reqH = userSized_ ? userSize_.y : requestedSize.y;
        const float w = std::min(reqW, std::max(1.0f, viewport.size.x - 2.0f * config_.margin));
        const float h = std::min(reqH, std::max(1.0f, viewport.size.y - 2.0f * config_.margin));
        const float shown = minimized_ ? std::min(metrics_.headerHeight, h) : h;
        fullHeight_ = h;
        if (!placed_) {
            const float x = firstX >= 0.0f ? firstX : viewport.position.x + (viewport.size.x - w) * 0.5f;
            const float y = std::max(viewport.position.y,
                                     std::floor(viewport.position.y + viewport.size.y - h - config_.bottomGap));
            pos_ = {std::floor(x), y};
            placed_ = true;
        }
        pos_ = KeepInside(pos_, w, viewport);
        frame_ = {pos_, {w, shown}};
    }

    [[nodiscard]] Vec2 KeepInside(Vec2 p, float w, Rect viewport) const noexcept {
        const float minX = viewport.position.x - w + config_.keepVisibleX;
        const float maxX = viewport.position.x + viewport.size.x - config_.keepVisibleX;
        const float minY = viewport.position.y;
        const float maxY = std::max(minY, viewport.position.y + viewport.size.y - metrics_.headerHeight);
        return {std::clamp(p.x, minX, std::max(minX, maxX)), std::clamp(p.y, minY, maxY)};
    }

    void ApplyResize(Vec2 p, Rect viewport) noexcept {
        const float dx = p.x - startPointer_.x;
        const float dy = p.y - startPointer_.y;
        float x = startRect_.position.x;
        float y = startRect_.position.y;
        float w = startRect_.size.x;
        float h = startRect_.size.y;
        const float minW = std::min(config_.minWidth, std::max(1.0f, viewport.size.x));
        const float minH = std::min(metrics_.headerHeight + config_.minContentHeight,
                                    std::max(1.0f, viewport.size.y));

        if ((resizeMask_ & WindowResizeEdge::Left) != WindowResizeEdge::None) {
            const float nx = std::min(x + dx, x + w - minW);
            w = x + w - nx;
            x = nx;
        }
        if ((resizeMask_ & WindowResizeEdge::Right) != WindowResizeEdge::None) {
            w = std::max(minW, w + dx);
        }
        if ((resizeMask_ & WindowResizeEdge::Top) != WindowResizeEdge::None) {
            const float ny = std::min(y + dy, y + h - minH);
            h = y + h - ny;
            y = ny;
        }
        if ((resizeMask_ & WindowResizeEdge::Bottom) != WindowResizeEdge::None) {
            h = std::max(minH, h + dy);
        }

        w = std::min(w, std::max(minW, viewport.position.x + viewport.size.x - x));
        h = std::min(h, std::max(minH, viewport.size.y));
        pos_ = {x, y};
        userSize_ = {w, h};
        userSized_ = true;
        fullHeight_ = h;
        frame_ = {pos_, {w, minimized_ ? std::min(metrics_.headerHeight, h) : h}};
    }

    WindowFrameMetrics metrics_{};
    float baseTabWidth_ = 140.0f;
    WindowChromeConfig config_{};
    Rect lastViewport_{};
    Rect frame_{};
    Vec2 pos_{};
    Vec2 grab_{};
    bool placed_ = false;
    bool dragging_ = false;
    bool resizing_ = false;
    WindowResizeEdge resizeMask_ = WindowResizeEdge::None;
    Rect startRect_{};
    Vec2 startPointer_{};
    bool userSized_ = false;
    Vec2 userSize_{};
    bool minimized_ = false;
    bool docked_ = false;
    float fullHeight_ = 280.0f;
};

} // namespace ToolEngine::SpriteUi::Widgets
