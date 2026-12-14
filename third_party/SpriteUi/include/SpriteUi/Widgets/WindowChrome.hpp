#pragma once

// WindowChrome unificado (Etapa 2): concentra metricas de moldura, slots configuraveis
// (headerLeft, headerCenter, headerRight), bordas redimensionaveis e emissao em primitiva unica
// com 4 raios independentes para o shader Uber-SDF.

#include "SpriteUi/Core/Handle.hpp"
#include "SpriteUi/Core/Math.hpp"
#include "SpriteUi/Elements/Paint.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Widgets/WindowFrame.hpp"
#include "SpriteUi/Widgets/WindowFramePaint.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <vector>

namespace ToolEngine::SpriteUi::Widgets {

enum class ChromeEdge : std::uint8_t {
    None   = 0,
    Left   = 1u << 0,
    Right  = 1u << 1,
    Top    = 1u << 2,
    Bottom = 1u << 3,
    All    = Left | Right | Top | Bottom
};

[[nodiscard]] constexpr ChromeEdge operator|(ChromeEdge a, ChromeEdge b) noexcept {
    return static_cast<ChromeEdge>(static_cast<std::uint8_t>(a) | static_cast<std::uint8_t>(b));
}
[[nodiscard]] constexpr ChromeEdge operator&(ChromeEdge a, ChromeEdge b) noexcept {
    return static_cast<ChromeEdge>(static_cast<std::uint8_t>(a) & static_cast<std::uint8_t>(b));
}

struct ChromeSlots {
    using SlotEmitter = std::function<void(Rect slotRect, std::uint64_t& paint, std::vector<Rendering::UIRenderItem>& out)>;
    SlotEmitter headerLeft;
    SlotEmitter headerCenter;
    SlotEmitter headerRight;
};

struct WindowChromeDesc {
    WindowFrameMetrics metrics{};
    WindowFrameState state{};
    WindowFrameColors colors{};
    ChromeEdge resizableEdges = ChromeEdge::All;
    float resizeMargin = 6.0f;
    bool customRadiiEnabled = false;
    float cornerRadii[4]{0.0f, 0.0f, 0.0f, 0.0f}; // TL, TR, BR, BL
};

class WindowChrome {
public:
    [[nodiscard]] static ChromeEdge HitEdges(Rect frame, Vec2 point, const WindowChromeDesc& desc) noexcept {
        if (desc.state.docked || desc.resizeMargin <= 0.0f || desc.resizableEdges == ChromeEdge::None) {
            return ChromeEdge::None;
        }
        const Rect outer{
            {frame.position.x - desc.resizeMargin * 0.5f, frame.position.y - desc.resizeMargin * 0.5f},
            {frame.size.x + desc.resizeMargin, frame.size.y + desc.resizeMargin}};
        if (!outer.Contains(point)) return ChromeEdge::None;

        ChromeEdge hit = ChromeEdge::None;
        if ((desc.resizableEdges & ChromeEdge::Left) != ChromeEdge::None &&
            point.x <= frame.position.x + desc.resizeMargin) {
            hit = hit | ChromeEdge::Left;
        }
        if ((desc.resizableEdges & ChromeEdge::Right) != ChromeEdge::None &&
            point.x >= frame.position.x + frame.size.x - desc.resizeMargin) {
            hit = hit | ChromeEdge::Right;
        }
        if ((desc.resizableEdges & ChromeEdge::Top) != ChromeEdge::None &&
            point.y <= frame.position.y + desc.resizeMargin) {
            hit = hit | ChromeEdge::Top;
        }
        if ((desc.resizableEdges & ChromeEdge::Bottom) != ChromeEdge::None &&
            point.y >= frame.position.y + frame.size.y - desc.resizeMargin) {
            hit = hit | ChromeEdge::Bottom;
        }
        return hit;
    }

    [[nodiscard]] static std::vector<Rendering::UIRenderItem> BuildItems(
        UIHandle owner,
        Rect frame,
        const WindowChromeDesc& desc,
        float zOrder,
        std::uint64_t paintOrder,
        std::uint32_t clipIndex = Rendering::NoClipIndex,
        const ChromeSlots* slots = nullptr) {
        std::vector<Rendering::UIRenderItem> out =
            BuildWindowFrameItems(owner, frame, desc.metrics, desc.state, desc.colors, zOrder, paintOrder);
        if (out.empty()) return out;

        if (clipIndex != Rendering::NoClipIndex) {
            for (Rendering::UIRenderItem& item : out) item.clipIndex = clipIndex;
        }
        if (desc.customRadiiEnabled) {
            const float limit = 0.5f * std::min(frame.size.x, frame.size.y);
            for (int k = 0; k < 4; ++k) {
                out[0].cornerRadii[k] = std::clamp(desc.cornerRadii[k], 0.0f, std::max(0.0f, limit));
            }
            out[0].flags |= Rendering::FlagRoundedPanel;
        }

        if (slots) {
            const Rect hdr = WindowFrameHeader(frame, desc.metrics, desc.state.docked);
            std::uint64_t paint = out.back().paintOrder + 1;
            const float bw = desc.metrics.borderWidth;
            const Rect innerHdr{{hdr.position.x + bw, hdr.position.y + bw},
                                {std::max(0.0f, hdr.size.x - 2.0f * bw), std::max(0.0f, hdr.size.y - bw)}};
            const float third = innerHdr.size.x / 3.0f;
            if (slots->headerLeft) {
                slots->headerLeft({innerHdr.position, {third, innerHdr.size.y}}, paint, out);
            }
            if (slots->headerCenter) {
                slots->headerCenter({{innerHdr.position.x + third, innerHdr.position.y}, {third, innerHdr.size.y}},
                                    paint, out);
            }
            if (slots->headerRight) {
                slots->headerRight({{innerHdr.position.x + 2.0f * third, innerHdr.position.y},
                                    {std::max(0.0f, innerHdr.size.x - 2.0f * third), innerHdr.size.y}},
                                   paint, out);
            }
        }
        return out;
    }
};

} // namespace ToolEngine::SpriteUi::Widgets
