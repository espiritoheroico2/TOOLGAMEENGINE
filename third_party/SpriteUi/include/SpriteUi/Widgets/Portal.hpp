#pragma once

#include "SpriteUi/Core/Handle.hpp"
#include "SpriteUi/Core/Math.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>

namespace ToolEngine::SpriteUi::Widgets {

enum class PortalKind : std::uint8_t {
    Dropdown,
    ContextMenu,
    Tooltip,
    Modal
};

// Places a popover below/left-aligned to `anchor`, flipping vertically above or horizontally left
// when overflowing `viewport` (inset by `margin`), then clamping safely inside the inset viewport.
[[nodiscard]] inline Rect ComputeSmartPopoverRect(
    Rect anchor,
    Vec2 popoverSize,
    Rect viewport,
    float margin = 4.0f) noexcept
{
    if (!IsFinite(anchor.position) || !IsFinite(anchor.size) ||
        !IsFinite(popoverSize) || !IsFinite(viewport.position) ||
        !IsFinite(viewport.size) || !IsFinite(margin)) {
        return {};
    }

    const float w = std::max(0.0f, popoverSize.x);
    const float h = std::max(0.0f, popoverSize.y);
    const float m = std::max(0.0f, margin);
    const float vpW = std::max(0.0f, viewport.size.x);
    const float vpH = std::max(0.0f, viewport.size.y);

    float minX = viewport.position.x + m;
    float maxX = viewport.position.x + vpW - m;
    if (maxX < minX) {
        minX = maxX = viewport.position.x + vpW * 0.5f;
    }

    float minY = viewport.position.y + m;
    float maxY = viewport.position.y + vpH - m;
    if (maxY < minY) {
        minY = maxY = viewport.position.y + vpH * 0.5f;
    }

    const float anchorW = std::max(0.0f, anchor.size.x);
    const float anchorH = std::max(0.0f, anchor.size.y);

    float x = anchor.position.x;
    if (x + w > maxX) {
        const float flippedX = anchor.position.x + anchorW - w;
        if (flippedX >= minX) {
            x = flippedX;
        }
    }
    x = std::clamp(x, minX, std::max(minX, maxX - w));

    float y = anchor.position.y + anchorH;
    if (y + h > maxY) {
        const float flippedY = anchor.position.y - h;
        if (flippedY >= minY) {
            y = flippedY;
        }
    }
    y = std::clamp(y, minY, std::max(minY, maxY - h));

    return {{x, y}, {w, h}};
}

// Posiciona um submenu em cascata ao lado de `parentItem` (tenta a direita; vira a esquerda se
// estourar `viewport` com `margin`) e faz clamp vertical seguro dentro da viewport.
[[nodiscard]] inline Rect ComputeSubmenuRect(
    Rect parentItem,
    Vec2 submenuSize,
    Rect viewport,
    float margin = 4.0f) noexcept
{
    if (!IsFinite(parentItem.position) || !IsFinite(parentItem.size) ||
        !IsFinite(submenuSize) || !IsFinite(viewport.position) ||
        !IsFinite(viewport.size) || !IsFinite(margin)) {
        return {};
    }

    const float w = std::max(0.0f, submenuSize.x);
    const float h = std::max(0.0f, submenuSize.y);
    const float m = std::max(0.0f, margin);
    const float vpW = std::max(0.0f, viewport.size.x);
    const float vpH = std::max(0.0f, viewport.size.y);

    float minX = viewport.position.x + m;
    float maxX = viewport.position.x + vpW - m;
    if (maxX < minX) {
        minX = maxX = viewport.position.x + vpW * 0.5f;
    }

    float minY = viewport.position.y + m;
    float maxY = viewport.position.y + vpH - m;
    if (maxY < minY) {
        minY = maxY = viewport.position.y + vpH * 0.5f;
    }

    const float parentW = std::max(0.0f, parentItem.size.x);

    float x = parentItem.position.x + parentW;
    if (x + w > maxX) {
        const float flippedX = parentItem.position.x - w;
        if (flippedX >= minX) {
            x = flippedX;
        }
    }
    x = std::clamp(x, minX, std::max(minX, maxX - w));

    const float y = std::clamp(parentItem.position.y, minY, std::max(minY, maxY - h));
    return {{x, y}, {w, h}};
}

struct PortalEntry {
    UIHandle handle{};
    PortalKind kind = PortalKind::Dropdown;
    Rect anchor{};
    Vec2 size{};
    std::int32_t layer = 1000;
    bool dismissOnOutsideClick = true;
    bool open = true;
};

class PortalManager {
public:
    void Open(PortalEntry entry) {
        entry.open = true;
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->handle == entry.handle) {
                entries_.erase(it);
                break;
            }
        }
        entries_.push_back(entry);
    }

    void Close(UIHandle handle) noexcept {
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->handle == handle) {
                entries_.erase(it);
                return;
            }
        }
    }

    [[nodiscard]] const PortalEntry* Topmost() const noexcept {
        const PortalEntry* best = nullptr;
        for (const PortalEntry& entry : entries_) {
            if (!entry.open) continue;
            if (!best || entry.layer >= best->layer) {
                best = &entry;
            }
        }
        return best;
    }

    [[nodiscard]] std::span<const PortalEntry> Entries() const noexcept {
        return entries_;
    }

private:
    std::vector<PortalEntry> entries_;
};

} // namespace ToolEngine::SpriteUi::Widgets
