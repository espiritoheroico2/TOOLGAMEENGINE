#pragma once

// Helpers inline de eventos e desenho do MeshEditorPanel (extraidos para manter mesh_editor_panel.hpp < 1.200L e <= 80L).

namespace editor::mesh_editor_panel {

inline bool MeshEditorPanel::handleKeyEvent(const SDL_Event& e) {
  if (visible_ && gest_ != Gest::None && e.key.key == SDLK_ESCAPE) {   // Esc cancela o arrasto do gizmo ou a caixa
    cancelGesture();
    return true;
  }
  if (visible_ && rect_.contains(mouse_.x, mouse_.y)) {
    if (e.key.key == SDLK_1) { pendingMode_ = 0; return true; }
    if (e.key.key == SDLK_2) { pendingMode_ = 1; return true; }
    if (e.key.key == SDLK_3) { pendingMode_ = 2; return true; }
    const int hit = actionForKey(e.key.key, e.key.mod);
    if (hit >= 0) { pendingAction_ = hit; return true; }
  }
  return false;
}

inline bool MeshEditorPanel::handleMouseMotion(const SDL_Event& e) {
  mouse_ = {e.motion.x, e.motion.y};
  if (rightScrollBar_.pointerMove(mouse_.x, mouse_.y, rightScroll_)) return true;
  if (orbiting_) { pendingOrbitX_ += e.motion.xrel; pendingOrbitY_ += e.motion.yrel; }
  if (gest_ == Gest::Gizmo) gizmoMovePending_ = true;                 // gizmo: o host recalcula a previa neste quadro
  else if (gest_ == Gest::None && leftInBody_ && isBoxDrag(mouse_.x - pressAt_.x, mouse_.y - pressAt_.y))
    gest_ = Gest::Box;                                                // passou do limiar fora do gizmo: vira caixa
  return false;
}

inline bool MeshEditorPanel::handleMouseDown(const SDL_Event& e) {
  if (e.button.button == SDL_BUTTON_LEFT) {
    if (frameDown(e.button.x, e.button.y)) return true;
    if (zoomInBox_.contains(e.button.x, e.button.y)) { pendingZoom_ += 2.f; return true; }
    if (zoomOutBox_.contains(e.button.x, e.button.y)) { pendingZoom_ -= 2.f; return true; }
    if (rightScrollBar_.pointerDown(e.button.x, e.button.y, rightScroll_)) return true;
    if (layout_.bottomHeader.contains(e.button.x, e.button.y)) { bottomOpen_ = !bottomOpen_; return true; }
    for (const auto& tb : tabButtons_) {
      if (tb.box.contains(e.button.x, e.button.y)) { rightTab_ = tb.tab; rightScroll_ = 0.f; return true; }
    }
    for (const auto& mb : matSlotButtons_) {
      if (mb.box.contains(e.button.x, e.button.y)) { pendingMatSlot_ = mb.slot; return true; }
    }
    pressedMode_ = modeAt(e.button.x, e.button.y);
    if (pressedMode_ >= 0) return true;
    pressedAction_ = actionAt(e.button.x, e.button.y);
    if (pressedAction_ >= 0) return true;
    leftInBody_ = body_.contains(e.button.x, e.button.y);
    pressAt_ = {e.button.x, e.button.y};
    if (leftInBody_ && gz_.ok) {   // apertou sobre uma alca do gizmo: comeca o arrasto do gizmo (nao e clique nem caixa)
      const vm::Handle hot = vm::hitTest(gz_.proj, gz_.g, vm::Mode{static_cast<std::uint8_t>(gz_.mode)}, pressAt_);
      if (hot != vm::Handle::None) {
        gest_ = Gest::Gizmo; gzDrag_ = gz_; gizmoHandle_ = static_cast<int>(hot);
        gizmoStartMouse_ = pressAt_; gizmoStartPending_ = true; leftInBody_ = false;
        return true;
      }
    }
  } else if (e.button.button == SDL_BUTTON_RIGHT || e.button.button == SDL_BUTTON_MIDDLE) {
    if (gest_ != Gest::None) { cancelGesture(); return true; }   // botao direito durante o arrasto cancela
    if (body_.contains(e.button.x, e.button.y)) { orbiting_ = true; return true; }
  }
  return false;
}

inline bool MeshEditorPanel::handleMouseUp(const SDL_Event& e) {
  if (e.button.button == SDL_BUTTON_LEFT) {
    rightScrollBar_.pointerUp();
    if (pressedMode_ >= 0) {
      if (modeAt(e.button.x, e.button.y) == pressedMode_) pendingMode_ = pressedMode_;
      pressedMode_ = -1;
      return true;
    }
    if (pressedAction_ >= 0) {
      if (actionAt(e.button.x, e.button.y) == pressedAction_) pendingAction_ = pressedAction_;
      pressedAction_ = -1;
      return true;
    }
    if (gest_ == Gest::Gizmo) {   // soltou o gizmo: ultima atualizacao e fim (o host grava um unico passo)
      mouse_ = {e.button.x, e.button.y};
      gizmoMovePending_ = true; gizmoEndPending_ = 3; gest_ = Gest::None;
      return true;
    }
    if (gest_ == Gest::Box) {     // soltou a caixa: o ponto final decide o retangulo, os modificadores a operacao
      const SDL_Keymod mods = SDL_GetModState();
      boxRect_ = mesh_edit::makeBox(pressAt_.x, pressAt_.y, e.button.x, e.button.y);
      boxOp_ = boxOpFor((mods & SDL_KMOD_CTRL) != 0, (mods & SDL_KMOD_SHIFT) != 0);
      pendingBox_ = true; gest_ = Gest::None; leftInBody_ = false;
      return true;
    }
    if (leftInBody_) {
      leftInBody_ = false;
      if (!isBoxDrag(e.button.x - pressAt_.x, e.button.y - pressAt_.y)) {
        pendingPick_ = true; pickAt_ = {e.button.x, e.button.y};
        pickAdd_ = (SDL_GetModState() & (SDL_KMOD_CTRL | SDL_KMOD_SHIFT)) != 0;
      }
    }
  }
  if (e.button.button == SDL_BUTTON_RIGHT || e.button.button == SDL_BUTTON_MIDDLE) orbiting_ = false;
  return false;
}

inline bool MeshEditorPanel::handleMouseWheel(const SDL_Event& e) {
  if (visible_ && layout_.right.contains(mouse_.x, mouse_.y)) {
    rightScroll_ = ui_scrollbar::clampScroll(rightScroll_ - e.wheel.y * 28.f, rightContentH_, rightViewH_);
    return true;
  }
  if (body_.contains(mouse_.x, mouse_.y)) { pendingZoom_ += e.wheel.y; return true; }
  return false;
}

inline bool MeshEditorPanel::handleEvent(const SDL_Event& e) {
  if (modalActive_ && visible_ && handleModalEvent(e)) return true;
  switch (e.type) {
    case SDL_EVENT_KEY_DOWN: return handleKeyEvent(e);
    case SDL_EVENT_MOUSE_MOTION: return handleMouseMotion(e);
    case SDL_EVENT_MOUSE_BUTTON_DOWN: return handleMouseDown(e);
    case SDL_EVENT_MOUSE_BUTTON_UP: return handleMouseUp(e);
    case SDL_EVENT_MOUSE_WHEEL: return handleMouseWheel(e);
    default: break;
  }
  return false;
}

inline void MeshEditorPanel::resetHiddenState(Requests& out) {
  if (gest_ == Gest::Gizmo) out.gizmoEnd = 4;   // janela fechada no meio do arrasto: o host descarta a previa
  gest_ = Gest::None;
  gizmoStartPending_ = gizmoMovePending_ = pendingBox_ = false;
  gizmoEndPending_ = 0;
  gz_ = {};
  orbiting_ = leftInBody_ = pendingPick_ = false;
  pendingOrbitX_ = pendingOrbitY_ = pendingZoom_ = 0.f;
  pendingMode_ = pressedMode_ = -1;
  pendingAction_ = pressedAction_ = -1;
  pendingMatSlot_ = -1;
  modalActive_ = false;
  pendingOpDx_ = 0.f; pendingOpKeys_.clear(); pendingOpEnd_ = 0;
  frame_.reset();
}

inline void MeshEditorPanel::flushPendingRequests(const Values& v, Requests& out) {
  out.orbitX = pendingOrbitX_; out.orbitY = pendingOrbitY_; out.zoom = pendingZoom_;
  pendingOrbitX_ = pendingOrbitY_ = pendingZoom_ = 0.f;
  out.setMode = std::exchange(pendingMode_, -1);
  out.action = std::exchange(pendingAction_, -1);
  out.opDx = std::exchange(pendingOpDx_, 0.f);
  out.opKeys = std::move(pendingOpKeys_); pendingOpKeys_.clear();
  out.opEnd = std::exchange(pendingOpEnd_, 0);
  modalActive_ = v.modalActive;
  out.selectMatSlot = std::exchange(pendingMatSlot_, -1);
  gz_ = {};
  if (v.hasMesh && v.gizmoOk) {
    gz_.g = v.gizmo; gz_.proj = vm::Projection::make(v.cam, v.area);
    gz_.ok = gz_.proj.point(gz_.g.origin, gz_.g.center);
    gz_.mode = std::clamp(v.gizmoMode, 0, 2); gz_.local = v.gizmoLocal; gz_.eye = v.cam.eye;
  }
  if (gizmoStartPending_ || gizmoMovePending_ || gizmoEndPending_ != 0) {
    out.gizmoPhase = gizmoStartPending_ ? 1 : (gizmoMovePending_ ? 2 : 0);
    out.gizmoEnd = std::exchange(gizmoEndPending_, 0);
    out.gizmoHandle = gizmoHandle_; out.gizmoStartMouse = gizmoStartMouse_; out.gizmoMouse = mouse_;
    out.gizmo = gzDrag_.g; out.gizmoProj = gzDrag_.proj; out.gizmoEye = gzDrag_.eye;
    out.gizmoMode = gzDrag_.mode; out.gizmoLocal = gzDrag_.local;
    out.gizmoCtrl = (SDL_GetModState() & SDL_KMOD_CTRL) != 0;
    gizmoStartPending_ = gizmoMovePending_ = false;
  }
  if (std::exchange(pendingBox_, false) && v.hasMesh) {
    mesh_edit::BoxRect r = boxRect_;
    r.x0 = std::max(r.x0, body_.x); r.y0 = std::max(r.y0, body_.y);
    r.x1 = std::min(r.x1, body_.x + body_.w); r.y1 = std::min(r.y1, body_.y + body_.h);
    out.box = true; out.boxOp = boxOp_; out.boxIds = mesh_edit::boxSelectIds(v.px, v.pxB, v.ids, r);
  }
  if (std::exchange(pendingPick_, false)) {
    out.select = true; out.selectAdd = pickAdd_; out.selectIndex = pickId(v, pickAt_);
  }
}

inline void MeshEditorPanel::drawPanelFrameAndBody(const Values& v, bool framed, view::PaintList& list) {
  if (framed) {
    ToolEngine::SpriteUi::Widgets::WindowFrameState st;
    st.active = true; st.dragging = frame_.dragging(); st.docked = frame_.docked();
    auto frameItems = ToolEngine::SpriteUi::Widgets::BuildWindowFrameItems(
        list.owner, frame_.rect(), frame_.metrics(), st, pf_.colors.frame, -2.f, list.paint);
    list.paint += frameItems.size() + 1;
    list.items.insert(list.items.end(), frameItems.begin(), frameItems.end());
  }
  sui::Canvas::appendBody(list.items, rect_.x, rect_.y, rect_.w, rect_.h,
                          view::premultiplied(pf_.colors.panel), 0.f, list.owner, 0u, list.paint);
  if (body_.w > 0.f && body_.h > 0.f) {
    list.items.push_back(sui::Canvas::solidItem(body_.x, body_.y, body_.w, body_.h,
                                                view::premultiplied(pf_.colors.viewportBg), 0.f, list.owner, 0u, list.paint++));
  }
  if (v.hasMesh && v.image && body_.w >= 1.f && body_.h >= 1.f) {
    sdl_.setView(kMeshSlot, v.image);
    appendImage(v, list);
  }
}

inline bool MeshEditorPanel::draw(SDL_Renderer* renderer, const Values& v, Requests& out) {
  pf_.colors.refresh();
  out.close = std::exchange(closeRequested_, false);
  out.help = std::exchange(helpRequested_, false);
  visible_ = v.shown;
  if (!visible_) { resetHiddenState(out); return true; }
  flushPendingRequests(v, out);

  const sui::Box rect = rect_;
  const bool framed = frame_.placed();
  const ToolEngine::SpriteUi::Rect fr = frame_.rect();
  pf_.begin(rect, body_, framed ? &fr : nullptr, sui::handleFor(0));
  auto& clips = pf_.clips;
  auto& list = pf_.list;
  view::ShapeList& chrome = pf_.chrome;
  drawPanelFrameAndBody(v, framed, list);

  modes_.clear(); actions_.clear(); tabButtons_.clear(); matSlotButtons_.clear(); hoverTooltip_.clear();
  buildTopBar(v, chrome);
  if (layout_.showLeft) buildLeftBar(v, chrome);
  if (layout_.showRight) buildRightPanel(v, chrome);
  if (layout_.showBottom) buildBottomPanel(v, chrome);
  buildOverlay(v, chrome);
  if (v.hasMesh) buildViewportCornerStats(v, chrome);
  if (!v.hasMesh && !v.message.empty()) {
    chrome.text({body_.x + body_.w * 0.5f, body_.y + body_.h * 0.5f - 8.f},
                v.message, kFont, pf_.colors.textDim, true, std::max(40.f, body_.w - 24.f));
  }
  if (!v.note.empty()) {
    chrome.text({body_.x + kPad, body_.y + body_.h - 42.f}, v.note, kSmallFont, pf_.colors.textDim, false, body_.w - 2.f * kPad);
  }
  if (!hoverTooltip_.empty()) drawTooltip(chrome);
  if (framed) buildHeader(chrome);
  painter_.append(chrome, 0u, list);
  return view::drawPaintList(renderer, sdl_, extractor_, packet_, frameId_, clips, list);
}

} // namespace editor::mesh_editor_panel
