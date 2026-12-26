#include "SpriteUi/Input/PanelInputSession.hpp"

#include <algorithm>

namespace ToolEngine::SpriteUi::Input {

void PanelInputSession::BeginFrame() noexcept {
    targets_.clear();
    order_ = 0;
}

void PanelInputSession::Add(UIHandle handle, Rect area, UILayer layer, float zOrder) {
    if (!handle.IsValid() || !IsFinite(area.position) || !IsFinite(area.size) || !IsFinite(zOrder)) {
        return;
    }
    if (!(area.size.x > 0.0f) || !(area.size.y > 0.0f)) {
        return;
    }

    HitTarget target;
    target.handle = handle;
    target.localSize = area.size;
    target.localToScreen.tx = area.position.x;
    target.localToScreen.ty = area.position.y;
    target.layer = static_cast<std::int32_t>(layer);
    target.zOrder = zOrder;
    target.paintOrder = ++order_;
    targets_.push_back(target);
}

bool PanelInputSession::MayReceive(UIHandle handle, Vec2 point) const noexcept {
    const UIHandle top = UIEventRouter::TopmostAt(targets_, point);
    return !top.IsValid() || top == handle;
}

void PanelInputSession::AddPopup(UIHandle owner, Rect screenArea, Rect listArea) {
    // O fundo de captura vem primeiro; a lista vem depois para `OnPopupList` pular o fundo.
    Add(owner, screenArea, UILayer::Popup);
    Add(owner, listArea, UILayer::Popup);
}

void PanelInputSession::AddModal(UIHandle owner, Rect screenArea, float zOrder) {
    Add(owner, screenArea, UILayer::Popup, zOrder);
}

bool PanelInputSession::PopupOpen() const noexcept {
    return CaptureOwner().IsValid();
}

UIHandle PanelInputSession::CaptureOwner() const noexcept {
    const HitTarget* best = nullptr;
    const std::int32_t popupLayer = static_cast<std::int32_t>(UILayer::Popup);
    for (const HitTarget& target : targets_) {
        if (target.layer < popupLayer) continue;
        if (!best || target.zOrder > best->zOrder ||
            (target.zOrder == best->zOrder && target.paintOrder > best->paintOrder)) {
            best = &target;
        }
    }
    return best ? best->handle : UIHandle{};
}

bool PanelInputSession::ConsumesOutsidePopup(UIHandle owner, Vec2 point) const noexcept {
    return owner.IsValid() && CaptureOwner() == owner && !OnPopupList(owner, point);
}

void PanelInputSession::BeginPress(UIHandle owner, PointerId id) {
    if (!owner.IsValid()) return;
    for (ActivePress& press : presses_) {
        if (press.id == id) {
            press.owner = owner;
            return;
        }
    }
    presses_.push_back({id, owner});
}

void PanelInputSession::EndPress(PointerId id) noexcept {
    presses_.erase(
        std::remove_if(presses_.begin(), presses_.end(),
            [id](const ActivePress& press) { return press.id == id; }),
        presses_.end());
}

UIHandle PanelInputSession::PressOwner(PointerId id) const noexcept {
    for (const ActivePress& press : presses_) {
        if (press.id == id) return press.owner;
    }
    return UIHandle{};
}

PanelRouteDecision PanelInputSession::Route(
    UIHandle handle,
    PanelPointerPhase phase,
    Vec2 point,
    PointerId id) const noexcept
{
    const UIHandle owner = PressOwner(id);
    const bool deliver = owner.IsValid() ? (owner == handle) : MayReceive(handle, point);
    if (deliver) return PanelRouteDecision::Deliver;
    return phase == PanelPointerPhase::Move ? PanelRouteDecision::HoverOff : PanelRouteDecision::Skip;
}

bool PanelInputSession::CoveredByAny(Vec2 point) const noexcept {
    return UIEventRouter::TopmostAt(targets_, point).IsValid();
}

bool PanelInputSession::OnPopupList(UIHandle owner, Vec2 point) const noexcept {
    if (!IsFinite(point)) return false;
    bool skippedBackdrop = false;
    const std::int32_t popupLayer = static_cast<std::int32_t>(UILayer::Popup);
    for (const HitTarget& target : targets_) {
        if (target.handle != owner || target.layer < popupLayer) continue;
        if (!skippedBackdrop) {
            skippedBackdrop = true;
            continue;
        }
        const float tx = target.localToScreen.tx;
        const float ty = target.localToScreen.ty;
        if (point.x >= tx && point.y >= ty &&
            point.x < tx + target.localSize.x &&
            point.y < ty + target.localSize.y) {
            return true;
        }
    }
    return false;
}

} // namespace ToolEngine::SpriteUi::Input
