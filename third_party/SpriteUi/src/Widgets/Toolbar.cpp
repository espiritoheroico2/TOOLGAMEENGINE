#include "SpriteUi/Widgets/Toolbar.hpp"

#include "SpriteUi/Elements/Paint.hpp"
#include "SpriteUi/Rendering/Primitives.hpp"
#include "SpriteUi/Rendering/SpriteInstanceGPU.hpp"

#include <algorithm>
#include <utility>

namespace ToolEngine::SpriteUi::Widgets {

namespace {

[[nodiscard]] Vec4 ItemColor(Vec4 srgbStraight) noexcept {
    return Rendering::SrgbStraightToLinearPremultiplied(srgbStraight);
}

[[nodiscard]] bool NeedsSeparatorBefore(const std::vector<ToolbarItem>& items, std::size_t index) noexcept {
    if (index == 0) return items[index].separatorBefore;
    return items[index].separatorBefore || items[index].group != items[index - 1].group;
}

} // namespace

void ToolbarControl::SetItems(std::vector<ToolbarItem> items) {
    items_ = std::move(items);
    hoveredIndex_ = NoControlIndex;
    pressedIndex_ = NoControlIndex;
    if (activeIndex_ >= items_.size() || items_[activeIndex_].disabled) {
        activeIndex_ = NoControlIndex;
    }
}

const ToolbarItem* ToolbarControl::ActiveItem() const noexcept {
    if (activeIndex_ >= items_.size()) return nullptr;
    return &items_[activeIndex_];
}

bool ToolbarControl::Select(std::size_t index) {
    if (index >= items_.size() || items_[index].disabled) return false;
    if (activeIndex_ == index) return false;
    activeIndex_ = index;
    if (onSelect) onSelect(activeIndex_, items_[activeIndex_]);
    return true;
}

bool ToolbarControl::SelectById(std::string_view id) {
    for (std::size_t i = 0; i < items_.size(); ++i) {
        if (items_[i].id == id) return Select(i);
    }
    return false;
}

bool ToolbarControl::SetItemDisabled(std::size_t index, bool itemDisabled) noexcept {
    if (index >= items_.size() || items_[index].disabled == itemDisabled) return false;
    items_[index].disabled = itemDisabled;
    if (itemDisabled) {
        if (hoveredIndex_ == index) hoveredIndex_ = NoControlIndex;
        if (pressedIndex_ == index) pressedIndex_ = NoControlIndex;
        if (activeIndex_ == index) activeIndex_ = NoControlIndex;
    }
    return true;
}

ControlState ToolbarControl::ItemState(std::size_t index) const noexcept {
    if (disabled || index >= items_.size() || items_[index].disabled) return ControlState::Disabled;
    if (pressedIndex_ == index) return ControlState::Pressed;
    if (hoveredIndex_ == index) return ControlState::Hover;
    return ControlState::Normal;
}

std::size_t ToolbarControl::HitTest(Vec2 point, const ToolbarLayout& layout) const noexcept {
    return HitTestToolbar(point, layout);
}

ToolbarPointerResult ToolbarControl::OnPointer(const Elements::PointerEvent& event, const ToolbarLayout& layout) {
    ToolbarPointerResult result;
    if (disabled) {
        hoveredIndex_ = NoControlIndex;
        pressedIndex_ = NoControlIndex;
        return result;
    }

    if (event.phase == Elements::PointerPhase::Leave) {
        hoveredIndex_ = NoControlIndex;
        return result;
    }
    if (event.phase == Elements::PointerPhase::Cancel) {
        hoveredIndex_ = NoControlIndex;
        pressedIndex_ = NoControlIndex;
        return result;
    }

    const std::size_t hit = HitTest(event.position, layout);
    const bool hitEnabled = hit < items_.size() && !items_[hit].disabled;

    if (event.phase == Elements::PointerPhase::Move) {
        hoveredIndex_ = hitEnabled ? hit : NoControlIndex;
        return result;
    }
    if (event.phase == Elements::PointerPhase::Down) {
        if (!hitEnabled) return result;
        hoveredIndex_ = hit;
        pressedIndex_ = hit;
        result.consumed = true;
        return result;
    }
    if (event.phase == Elements::PointerPhase::Up) {
        const std::size_t wasPressed = pressedIndex_;
        pressedIndex_ = NoControlIndex;
        hoveredIndex_ = hitEnabled ? hit : NoControlIndex;
        if (wasPressed != NoControlIndex && hit == wasPressed && hitEnabled) {
            result.clickedIndex = hit;
            result.selectionChanged = Select(hit);
            result.consumed = true;
        } else if (wasPressed != NoControlIndex) {
            result.consumed = true;
        }
        return result;
    }
    return result;
}

ToolbarLayout LayoutToolbar(Rect bounds, const ToolbarControl& toolbar, const ToolbarStyle& style) noexcept {
    ToolbarLayout layout;
    const float w = IsFinite(bounds.size.x) ? std::max(0.0f, bounds.size.x) : 0.0f;
    const float h = IsFinite(bounds.size.y) ? std::max(0.0f, bounds.size.y) : 0.0f;
    const float bx = IsFinite(bounds.position.x) ? bounds.position.x : 0.0f;
    const float by = IsFinite(bounds.position.y) ? bounds.position.y : 0.0f;
    layout.bounds = {{bx, by}, {w, h}};

    const auto& items = toolbar.Items();
    layout.itemRects.reserve(items.size());

    const float pad = std::max(0.0f, style.padding);
    const float gap = std::max(0.0f, style.gap);
    const float sepThick = std::max(0.0f, style.separatorThickness);
    const float sepMargin = std::max(0.0f, style.separatorMargin);
    const float itemW = std::max(0.0f, style.itemWidth);
    const float itemH = std::max(0.0f, style.itemHeight);

    const bool horizontal = (toolbar.orientation == ToolbarOrientation::Horizontal);
    float cursor = horizontal ? (bx + pad) : (by + pad);

    for (std::size_t i = 0; i < items.size(); ++i) {
        if (NeedsSeparatorBefore(items, i) && sepThick > 0.0f) {
            if (horizontal) {
                const float sepH = std::max(0.0f, h - 2.0f * (pad + sepMargin));
                layout.separatorRects.push_back({{cursor, by + pad + sepMargin}, {sepThick, sepH}});
                cursor += sepThick + gap;
            } else {
                const float sepW = std::max(0.0f, w - 2.0f * (pad + sepMargin));
                layout.separatorRects.push_back({{bx + pad + sepMargin, cursor}, {sepW, sepThick}});
                cursor += sepThick + gap;
            }
        }

        if (horizontal) {
            const float availH = std::max(0.0f, h - 2.0f * pad);
            const float rectH = itemH > 0.0f ? std::min(itemH, availH) : availH;
            const float rectY = by + pad + 0.5f * std::max(0.0f, availH - rectH);
            layout.itemRects.push_back({{cursor, rectY}, {itemW, rectH}});
            cursor += itemW + gap;
        } else {
            const float availW = std::max(0.0f, w - 2.0f * pad);
            const float rectW = itemW > 0.0f ? std::min(itemW, availW) : availW;
            const float rectX = bx + pad + 0.5f * std::max(0.0f, availW - rectW);
            layout.itemRects.push_back({{rectX, cursor}, {rectW, itemH}});
            cursor += itemH + gap;
        }
    }
    return layout;
}

std::size_t HitTestToolbar(Vec2 point, const ToolbarLayout& layout) noexcept {
    if (!IsFinite(point)) return NoControlIndex;
    for (std::size_t i = 0; i < layout.itemRects.size(); ++i) {
        if (layout.itemRects[i].Contains(point)) return i;
    }
    return NoControlIndex;
}

std::vector<Rendering::UIRenderItem> BuildToolbarItems(const ToolbarControl& toolbar, const ToolbarLayout& layout,
                                                       UIHandle owner, const ToolbarStyle& style, float zOrder,
                                                       std::uint64_t paintOrder) {
    std::vector<Rendering::UIRenderItem> out;
    std::uint64_t paint = paintOrder;

    if (IsFinite(layout.bounds.position) && IsFinite(layout.bounds.size) && layout.bounds.size.x > 0.0f &&
        layout.bounds.size.y > 0.0f) {
        Elements::AppendBox(owner, layout.bounds, style.cornerRadius, style.borderWidth, ItemColor(style.background),
                            ItemColor(style.border), Rendering::NoClipIndex, zOrder, paint, out);
    }

    const Vec4 sepColor = ItemColor(style.separatorColor);
    for (const Rect& sep : layout.separatorRects) {
        if (!IsFinite(sep.position) || !IsFinite(sep.size) || sep.size.x <= 0.0f || sep.size.y <= 0.0f) continue;
        out.push_back(Rendering::MakeSolidRect(owner, sep, sepColor, Rendering::NoClipIndex, zOrder, paint++));
    }

    const auto& items = toolbar.Items();
    const std::size_t count = std::min(items.size(), layout.itemRects.size());
    for (std::size_t i = 0; i < count; ++i) {
        const Rect& rect = layout.itemRects[i];
        if (!IsFinite(rect.position) || !IsFinite(rect.size) || rect.size.x <= 0.0f || rect.size.y <= 0.0f) continue;

        const ControlState state = toolbar.ItemState(i);
        const bool active = toolbar.IsActive(i) && state != ControlState::Disabled;

        Vec4 fill = style.itemFill;
        if (state == ControlState::Disabled) {
            fill = style.itemDisabled;
        } else if (active) {
            fill = style.itemActive;
        } else if (state == ControlState::Pressed) {
            fill = style.itemPressed;
        } else if (state == ControlState::Hover) {
            fill = style.itemHover;
        }

        const Vec4 border = active ? style.itemActiveBorder : style.itemBorder;
        Elements::AppendBox(owner, rect, style.cornerRadius, style.borderWidth, ItemColor(fill), ItemColor(border),
                            Rendering::NoClipIndex, zOrder, paint, out);

        if (items[i].icon.has_value() && owner.IsValid()) {
            const float pad = std::max(0.0f, style.iconPadding);
            const Rect iconRect{{rect.position.x + pad, rect.position.y + pad},
                                {std::max(0.0f, rect.size.x - 2.0f * pad),
                                 std::max(0.0f, rect.size.y - 2.0f * pad)}};
            const Vec4 tint = ItemColor(state == ControlState::Disabled ? style.iconDisabledTint : style.iconTint);
            if (auto iconItem = Rendering::MakeIconRenderItem(*items[i].icon, iconRect, tint, owner,
                                                             Rendering::NoClipIndex, zOrder, paint)) {
                out.push_back(*iconItem);
                ++paint;
            }
        }
    }
    return out;
}

} // namespace ToolEngine::SpriteUi::Widgets
