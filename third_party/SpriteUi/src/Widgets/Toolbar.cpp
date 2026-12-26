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

// Medidas ja saneadas de uma barra, no eixo dela (main) e no outro (cross).
struct Track {
    const std::vector<ToolbarItem>& items;
    const std::vector<ToolbarItemForm>& forms;
    bool horizontal;
    bool fit;
    float gap;
    float sep;
    float size; // Tamanho padrao do item no eixo.
};

[[nodiscard]] float ItemExtent(const Track& t, std::size_t i) noexcept {
    if (t.forms[i] == ToolbarItemForm::Compact) return std::max(0.0f, t.items[i].compactExtent);
    return t.items[i].extent > 0.0f ? t.items[i].extent : t.size;
}

// Ha separador antes do item `i`, sendo `prev` o item visivel anterior do mesmo lado (NoControlIndex = nenhum)?
// Com Fit, um separador sem item de um dos lados some, e o separatorBefore de um item escondido continua valendo.
[[nodiscard]] bool SeparatorBetween(const Track& t, std::size_t prev, std::size_t i) noexcept {
    if (t.sep <= 0.0f) return false;
    if (prev == NoControlIndex) return !t.fit && t.items[i].separatorBefore;
    if (t.items[i].group != t.items[prev].group) return true;
    for (std::size_t k = prev + 1; k <= i; ++k) {
        if (t.items[k].separatorBefore) return true;
    }
    return false;
}

// Comprimento ocupado por um lado (comeco ou fim) da barra.
[[nodiscard]] float RunLength(const Track& t, bool trailing) noexcept {
    float length = 0.0f;
    std::size_t prev = NoControlIndex;
    for (std::size_t i = 0; i < t.items.size(); ++i) {
        if (t.items[i].trailing != trailing || t.forms[i] == ToolbarItemForm::Hidden) continue;
        if (SeparatorBetween(t, prev, i)) length += t.sep + t.gap;
        length += ItemExtent(t, i) + t.gap;
        prev = i;
    }
    return prev == NoControlIndex ? 0.0f : length - t.gap;
}

[[nodiscard]] float TotalLength(const Track& t) noexcept {
    const float head = RunLength(t, false);
    const float tail = RunLength(t, true);
    return head + tail + (head > 0.0f && tail > 0.0f ? t.gap : 0.0f);
}

// Primeiro encurta, depois esconde, sempre do item menos importante, ate caber em `available`.
void FitForms(const Track& t, std::vector<ToolbarItemForm>& forms, float available) {
    std::vector<std::size_t> order(t.items.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = t.items.size() - 1 - i;
    std::stable_sort(order.begin(), order.end(), [&t](std::size_t a, std::size_t b) {
        return t.items[a].priority < t.items[b].priority;
    });
    for (const std::size_t i : order) {
        if (TotalLength(t) <= available) return;
        const float compact = t.items[i].compactExtent;
        if (compact > 0.0f && compact < ItemExtent(t, i)) forms[i] = ToolbarItemForm::Compact;
    }
    for (const std::size_t i : order) {
        if (TotalLength(t) <= available) return;
        forms[i] = ToolbarItemForm::Hidden;
    }
}

// Poe os retangulos de um lado, a partir de `cursor` no eixo da barra.
void PlaceRun(const Track& t, bool trailing, float cursor, float cross, const ToolbarStyle& style,
              ToolbarLayout& layout) {
    const float pad = std::max(0.0f, style.padding);
    const Vec2 origin = layout.bounds.position;
    const Vec2 size = layout.bounds.size;
    const float availCross = std::max(0.0f, (t.horizontal ? size.y : size.x) - 2.0f * pad);
    const float crossOrigin = (t.horizontal ? origin.y : origin.x) + pad;
    const float crossStart = crossOrigin + 0.5f * std::max(0.0f, availCross - cross);
    std::size_t prev = NoControlIndex;
    for (std::size_t i = 0; i < t.items.size(); ++i) {
        if (t.items[i].trailing != trailing || t.forms[i] == ToolbarItemForm::Hidden) continue;
        if (SeparatorBetween(t, prev, i)) {
            const float margin = std::max(0.0f, style.separatorMargin);
            const float length = std::max(0.0f, availCross - 2.0f * margin);
            if (t.horizontal) {
                layout.separatorRects.push_back({{cursor, crossOrigin + margin}, {t.sep, length}});
            } else {
                layout.separatorRects.push_back({{crossOrigin + margin, cursor}, {length, t.sep}});
            }
            cursor += t.sep + t.gap;
        }
        const float extent = ItemExtent(t, i);
        if (t.horizontal) {
            layout.itemRects[i] = {{cursor, crossStart}, {extent, cross}};
        } else {
            layout.itemRects[i] = {{crossStart, cursor}, {cross, extent}};
        }
        cursor += extent + t.gap;
        prev = i;
    }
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
    layout.itemRects.resize(items.size());
    layout.forms.assign(items.size(), ToolbarItemForm::Full);

    const float pad = std::max(0.0f, style.padding);
    const float itemW = std::max(0.0f, style.itemWidth);
    const float itemH = std::max(0.0f, style.itemHeight);
    const bool horizontal = (toolbar.orientation == ToolbarOrientation::Horizontal);
    const Track track{items,
                      layout.forms,
                      horizontal,
                      style.overflow == ToolbarOverflow::Fit,
                      std::max(0.0f, style.gap),
                      std::max(0.0f, style.separatorThickness),
                      horizontal ? itemW : itemH};
    const float main = horizontal ? w : h;
    const float start = (horizontal ? bx : by) + pad;
    if (track.fit) FitForms(track, layout.forms, std::max(0.0f, main - 2.0f * pad));

    // Tamanho no outro eixo: o do estilo, limitado ao que a barra tem (0 no estilo = o que houver).
    const float availCross = std::max(0.0f, (horizontal ? h : w) - 2.0f * pad);
    const float wanted = horizontal ? itemH : itemW;
    const float cross = wanted > 0.0f ? std::min(wanted, availCross) : availCross;
    PlaceRun(track, false, start, cross, style, layout);
    const float tail = RunLength(track, true);
    PlaceRun(track, true, (horizontal ? bx : by) + main - pad - tail, cross, style, layout);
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

ToolbarRowLayout::ToolbarRowLayout(Vec2 origin, ToolbarRowMetrics metrics, MeasureTextFn measureText) noexcept
    : origin_(origin), cursorX_(origin.x), metrics_(metrics), measureText_(std::move(measureText)) {}

void ToolbarRowLayout::Reset(Vec2 origin) noexcept {
    origin_ = origin;
    cursorX_ = origin.x;
}

ToolbarRowPlacement ToolbarRowLayout::NextButton(std::string_view label, bool hasIcon) {
    const float h = std::max(0.0f, metrics_.buttonHeight);
    const float textW = measureText_
        ? std::max(0.0f, measureText_(label, metrics_.fontSize))
        : static_cast<float>(label.size()) * metrics_.fontSize * 0.55f;
    const float iconSlot = hasIcon ? h : 0.0f;
    const float w = iconSlot + textW + std::max(0.0f, metrics_.textPadding);

    ToolbarRowPlacement out;
    out.buttonRect = {{cursorX_, origin_.y}, {w, h}};
    if (hasIcon) {
        const float inset = std::max(0.0f, metrics_.iconInset);
        const float iconSide = std::max(0.0f, h - 2.0f * inset);
        out.iconRect = {{cursorX_ + inset, origin_.y + inset * 0.5f}, {iconSide, iconSide}};
    }
    const float textOffsetX = hasIcon ? (h + 2.0f) : (metrics_.textPadding * 0.5f);
    out.textPosition = {cursorX_ + textOffsetX, origin_.y + (h - metrics_.fontSize) * 0.5f};
    cursorX_ += w + std::max(0.0f, metrics_.gap);
    return out;
}

Rect ToolbarRowLayout::NextSeparator() noexcept {
    cursorX_ += std::max(0.0f, metrics_.separatorLead);
    const float h = std::max(0.0f, metrics_.buttonHeight - 4.0f);
    const Rect sep{{cursorX_, origin_.y + 2.0f}, {1.0f, h}};
    cursorX_ += std::max(0.0f, metrics_.separatorTrail);
    return sep;
}

} // namespace ToolEngine::SpriteUi::Widgets
