#include "SpriteUi/Widgets/DragDrop.hpp"

#include <algorithm>
#include <utility>

namespace ToolEngine::SpriteUi::Widgets {

bool DragDropControl::PointerDown(UIHandle source, Vec2 pointer, DragPayload payload) {
    if (phase_ != DragPhase::Idle || !source.IsValid() || !IsFinite(pointer)) return false;
    phase_ = DragPhase::Pending;
    source_ = source;
    payload_ = std::move(payload);
    pressPoint_ = pointer;
    pointer_ = pointer;
    return true;
}

bool DragDropControl::PointerMove(Vec2 pointer, std::span<const DropTarget> targets) {
    if (phase_ == DragPhase::Idle || !IsFinite(pointer)) return false;
    pointer_ = pointer;

    if (phase_ == DragPhase::Pending) {
        if (!PastThreshold(pointer)) return false;
        phase_ = DragPhase::Dragging;
        hovered_ = FindTarget(pointer, targets);
        return true;
    }

    const std::optional<UIHandle> next = FindTarget(pointer, targets);
    const bool changed = next != hovered_;
    hovered_ = next;
    return changed;
}

std::optional<DropResult> DragDropControl::PointerUp(Vec2 pointer, std::span<const DropTarget> targets) {
    if (phase_ == DragPhase::Idle) return std::nullopt;

    std::optional<DropResult> result;
    if (phase_ == DragPhase::Dragging) {
        const Vec2 at = IsFinite(pointer) ? pointer : pointer_;
        if (const std::optional<UIHandle> target = FindTarget(at, targets)) {
            result = DropResult{source_, *target, payload_};
        }
    }
    Reset();
    return result;
}

bool DragDropControl::Cancel() noexcept {
    if (phase_ == DragPhase::Idle) return false;
    Reset();
    return true;
}

bool AcceptsTypeList(std::string_view accepted, std::string_view type) noexcept {
    if (accepted.empty()) return true;
    if (type.empty()) return false;

    std::size_t i = 0;
    while (i < accepted.size()) {
        while (i < accepted.size() &&
               (accepted[i] == ' ' || accepted[i] == ',' || accepted[i] == '\t' ||
                accepted[i] == '\r' || accepted[i] == '\n')) {
            ++i;
        }
        const std::size_t start = i;
        while (i < accepted.size() &&
               accepted[i] != ' ' && accepted[i] != ',' && accepted[i] != '\t' &&
               accepted[i] != '\r' && accepted[i] != '\n') {
            ++i;
        }
        if (i > start && accepted.substr(start, i - start) == type) {
            return true;
        }
    }
    return false;
}

bool DragDropControl::Accepts(const DropTarget& target, const DragPayload& payload) noexcept {
    return AcceptsTypeList(target.acceptedType, payload.type);
}

std::optional<UIHandle> DragDropControl::FindTarget(Vec2 pointer,
                                                    std::span<const DropTarget> targets) const noexcept {
    // Do fim para o inicio: o ultimo alvo da lista e o que esta por cima.
    for (auto it = targets.rbegin(); it != targets.rend(); ++it) {
        if (it->handle.IsValid() && it->bounds.Contains(pointer) && Accepts(*it, payload_)) {
            return it->handle;
        }
    }
    return std::nullopt;
}

bool DragDropControl::PastThreshold(Vec2 pointer) const noexcept {
    const float dx = pointer.x - pressPoint_.x;
    const float dy = pointer.y - pressPoint_.y;
    const float limit = std::max(0.0f, threshold);
    return dx * dx + dy * dy >= limit * limit;
}

void DragDropControl::Reset() noexcept {
    phase_ = DragPhase::Idle;
    source_ = {};
    payload_ = {};
    hovered_.reset();
}

int ComputeListDropIndex(float pointerY, float listTopY, float rowHeight, int count) noexcept {
    if (count <= 0 || !IsFinite(pointerY) || !IsFinite(listTopY) || !IsFinite(rowHeight) || rowHeight <= 0.0f) {
        return 0;
    }
    const float rel = (pointerY - listTopY) / rowHeight + 0.5f;
    return std::clamp(static_cast<int>(rel), 0, count);
}

Rendering::UIRenderItem BuildDropIndicatorLine(UIHandle handle, Rect listRect, int dropIndex,
                                               float rowHeight, Vec4 color, std::uint32_t clipIndex,
                                               float zOrder, std::uint64_t paintOrder) noexcept {
    constexpr float kLineThickness = 2.0f;
    const float rawY = listRect.position.y + static_cast<float>(std::max(0, dropIndex)) * std::max(0.0f, rowHeight) - 1.0f;
    const float maxY = std::max(listRect.position.y, listRect.Max().y - kLineThickness);
    const float y = std::clamp(rawY, listRect.position.y, maxY);
    const Rect lineRect{{listRect.position.x, y}, {std::max(0.0f, listRect.size.x), kLineThickness}};
    Rendering::UIRenderItem item;
    item.handle = handle;
    item.layout = {lineRect.position, lineRect.size, true, false};
    item.tintPremultipliedLinear = color;
    item.clipIndex = clipIndex;
    item.zOrder = zOrder;
    item.paintOrder = paintOrder;
    return item;
}

void BeginListDragReorder(ListDragReorderState& state, int fromIndex, Vec2 pointer) noexcept {
    state.armed = fromIndex >= 0 && IsFinite(pointer);
    state.dragging = false;
    state.fromIndex = state.armed ? fromIndex : -1;
    state.dropIndex = state.fromIndex;
    state.pressPoint = state.armed ? pointer : Vec2{};
}

void UpdateListDragReorder(ListDragReorderState& state, Vec2 pointer, float listTopY,
                           float rowHeight, int count) noexcept {
    if (!state.armed || !IsFinite(pointer)) return;
    if (!state.dragging) {
        const float dx = pointer.x - state.pressPoint.x;
        const float dy = pointer.y - state.pressPoint.y;
        const float lim = std::max(0.0f, state.threshold);
        if (dx * dx + dy * dy < lim * lim) return;
        state.dragging = true;
    }
    state.dropIndex = ComputeListDropIndex(pointer.y, listTopY, rowHeight, count);
}

std::optional<std::pair<int, int>> FinishListDragReorder(ListDragReorderState& state) noexcept {
    std::optional<std::pair<int, int>> move;
    if (state.dragging && state.fromIndex >= 0 && state.dropIndex >= 0) {
        move = std::pair<int, int>{state.fromIndex, state.dropIndex};
    }
    state.armed = false;
    state.dragging = false;
    state.fromIndex = -1;
    state.dropIndex = -1;
    return move;
}

} // namespace ToolEngine::SpriteUi::Widgets
