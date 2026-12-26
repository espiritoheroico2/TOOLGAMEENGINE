#pragma once

// Tratamento de eventos SDL do Sprite Editor (teclado, mouse, arraste de canal/pivo/quadro e texto).
// Incluido no fim de sprite_editor_panel.hpp, depois da classe SpriteEditorPanel.

namespace editor::sprite_editor_panel {

inline bool SpriteEditorPanel::handleRenameEvent(const SDL_Event& e) {
  if (e.type == SDL_EVENT_TEXT_INPUT && e.text.text) {
    if (renameBuf_.size() < 32) renameBuf_ += e.text.text;
    return true;
  }
  if (e.type == SDL_EVENT_KEY_DOWN) {
    if (e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) { renameCommit_ = true; stopRename(); }
    else if (e.key.key == SDLK_ESCAPE) { renameTarget_ = 0; stopRename(); }
    else if (e.key.key == SDLK_BACKSPACE && !renameBuf_.empty()) {
      do renameBuf_.pop_back(); while (!renameBuf_.empty() && (static_cast<unsigned char>(renameBuf_.back()) & 0xC0) == 0x80);   // UTF-8
    }
    return true;
  }
  return false;
}

inline bool SpriteEditorPanel::handleKeyDownEvent(const SDL_Event& e) {
  // Atalhos lidos da tabela unica (so quando o ponteiro esta sobre a janela).
  if (!visible_ || !rect_.contains(mouse_.x, mouse_.y)) return false;
  const std::string kn = sdlKeyName(e.key.key);
  const bool ctrl = (e.key.mod & SDL_KMOD_CTRL) != 0;
  const bool shift = (e.key.mod & SDL_KMOD_SHIFT) != 0;
  const bool alt = (e.key.mod & SDL_KMOD_ALT) != 0;
  const auto& reg = toolRegistry();
  const int hit = tool_shell::matchToolShortcut(reg.data(), reg.size(), kn, ctrl, shift, alt);
  if (hit > 0) {
    pendingAction_ = static_cast<Action>(hit);
    return true;
  }
  return false;
}

inline bool SpriteEditorPanel::handleMouseMotionEvent(const SDL_Event& e) {
  mouse_ = {e.motion.x, e.motion.y};
  if (panning_) { pan_.x += e.motion.xrel; pan_.y += e.motion.yrel; return true; }
  if (rightScrollBar_.pointerMove(mouse_.x, mouse_.y, rightScroll_)) return true;
  if (dragChannel_ >= 0) {
    updateChannelDrag(mouse_.x);
    return true;
  }
  if (dragPivot_ >= 0 && sliceScreen_.w > 1.f && sliceScreen_.h > 1.f) {
    pivotDragPos_ = {std::clamp((mouse_.x - sliceScreen_.x) / sliceScreen_.w, 0.f, 1.f),
                     std::clamp((mouse_.y - sliceScreen_.y) / sliceScreen_.h, 0.f, 1.f)};
    pivotDragMoved_ = true;
    return true;
  }
  if (strokeDown_) strokeScreen_.push_back(mouse_);
  return false;
}

inline bool SpriteEditorPanel::handleMouseWheelEvent(const SDL_Event& e) {
  if (visible_ && layout_.right.contains(mouse_.x, mouse_.y)) {
    rightScroll_ = ui_scrollbar::clampScroll(rightScroll_ - e.wheel.y * 28.f, rightContentH_, rightViewH_);
    return true;
  }
  if (visible_ && strip_.contains(mouse_.x, mouse_.y)) {
    stripScroll_ = std::max(0.f, stripScroll_ - e.wheel.y * 40.f);
    return true;
  }
  if (visible_ && body_.contains(mouse_.x, mouse_.y)) {
    zoom_ = std::clamp(zoom_ * (e.wheel.y > 0.f ? 1.15f : (1.f / 1.15f)), 0.25f, kMaxZoom);
    return true;
  }
  return false;
}

inline bool SpriteEditorPanel::handleMouseDownPanelTargets(float mx, float my) {
  if (frameDown(mx, my)) return true;
  if (zoomInBox_.contains(mx, my)) { zoom_ = std::clamp(zoom_ * 1.25f, 0.25f, kMaxZoom); return true; }
  if (zoomOutBox_.contains(mx, my)) { zoom_ = std::clamp(zoom_ / 1.25f, 0.25f, kMaxZoom); return true; }
  if (rightScrollBar_.pointerDown(mx, my, rightScroll_)) return true;
  if (layout_.bottomHeader.contains(mx, my)) { bottomOpen_ = !bottomOpen_; return true; }
  for (int c = 0; c < 4; ++c) {
    if (channelBoxes_[c].contains(mx, my)) { dragChannel_ = c; updateChannelDrag(mx); return true; }
  }
  for (const auto& sw : swatches_) {
    if (sw.box.contains(mx, my)) { pendingColor_ = sw.rgba; return true; }
  }
  for (const auto& tb : tabButtons_) {
    if (tb.box.contains(mx, my)) { rightTab_ = tb.tab; rightScroll_ = 0.f; return true; }
  }
  for (const auto& pb : pivotButtons_) {
    if (pb.box.contains(mx, my)) { pendingPivotPreset_ = pb.preset; return true; }
  }
  for (const auto& lb : layerButtons_) {
    if (lb.visBox.contains(mx, my)) { pendingToggleLayerVis_ = lb.index; return true; }
    if (lb.rowBox.contains(mx, my)) { pendingSelectLayer_ = lb.index; return true; }
  }
  for (const auto& sb : sliceRowButtons_) {
    if (sb.box.contains(mx, my)) {
      pendingPickSlice_ = sb.index;
      const SDL_Keymod mod = SDL_GetModState();
      pendingPickCtrl_ = (mod & SDL_KMOD_CTRL) != 0;
      pendingPickShift_ = (mod & SDL_KMOD_SHIFT) != 0;
      return true;
    }
  }
  for (const auto& cb : clipRowButtons_) {
    if (cb.box.contains(mx, my)) { pendingClipSelect_ = cb.index; return true; }
  }
  for (const auto& pb : pivotRowButtons_) {
    if (pb.box.contains(mx, my)) { pendingPivotSelect_ = pb.index; return true; }
  }
  for (const auto& fc : frameCells_) {
    if (fc.box.contains(mx, my)) { dragFrame_ = fc.index; pendingFrameSelect_ = fc.index; return true; }
  }
  return false;
}

inline bool SpriteEditorPanel::handleMouseDownEvent(const SDL_Event& e) {
  if ((e.button.button == SDL_BUTTON_MIDDLE || e.button.button == SDL_BUTTON_RIGHT) && body_.contains(e.button.x, e.button.y)) {
    panning_ = true;   // arrastar a imagem (zoom alto: chegar nas bordas)
    return true;
  }
  if (e.button.button != SDL_BUTTON_LEFT) return false;
  if (handleMouseDownPanelTargets(e.button.x, e.button.y)) return true;
  pressedAction_ = actionAt(e.button.x, e.button.y);
  if (pressedAction_ != Action::None) return true;
  // Pivo nomeado sob o ponteiro (modo Pivot): comeca o arraste do ponto.
  if (pivotMode_ && body_.contains(e.button.x, e.button.y)) {
    int best = -1;
    float bestD = 10.f * 10.f;
    for (const auto& h : pivotHandles_) {
      const float dx = h.pos.x - e.button.x, dy = h.pos.y - e.button.y;
      if (dx * dx + dy * dy <= bestD) { bestD = dx * dx + dy * dy; best = h.index; }
    }
    if (best >= 0) {
      dragPivot_ = best;
      pendingPivotSelect_ = best;
      pivotDragBegin_ = true;
      return true;
    }
  }
  if (paintMode_ && body_.contains(e.button.x, e.button.y)) {
    strokeDown_ = true;
    strokeBeginPending_ = true;
    strokeScreen_.push_back({e.button.x, e.button.y});
    return true;
  }
  leftInBody_ = body_.contains(e.button.x, e.button.y);
  pressAt_ = {e.button.x, e.button.y};
  return false;
}

inline bool SpriteEditorPanel::handleMouseUpEvent(const SDL_Event& e) {
  if (panning_ && (e.button.button == SDL_BUTTON_MIDDLE || e.button.button == SDL_BUTTON_RIGHT)) { panning_ = false; return true; }
  if (e.button.button != SDL_BUTTON_LEFT) return false;
  rightScrollBar_.pointerUp();
  if (dragChannel_ >= 0) { dragChannel_ = -1; return true; }
  if (dragPivot_ >= 0) { dragPivot_ = -1; pivotDragEnded_ = true; return true; }
  if (dragFrame_ >= 0) {
    for (const auto& fc : frameCells_) {
      if (fc.box.contains(e.button.x, e.button.y)) {
        if (fc.index != dragFrame_) { pendingMoveFrom_ = dragFrame_; pendingMoveTo_ = fc.index; }
        break;
      }
    }
    dragFrame_ = -1;
    return true;
  }
  if (strokeDown_) { strokeDown_ = false; strokeEndPending_ = true; return true; }
  if (pressedAction_ != Action::None) {
    if (actionAt(e.button.x, e.button.y) == pressedAction_) pendingAction_ = pressedAction_;
    pressedAction_ = Action::None;
    return true;
  }
  if (leftInBody_) {
    leftInBody_ = false;
    const float dx = e.button.x - pressAt_.x, dy = e.button.y - pressAt_.y;
    clickAt_ = {e.button.x, e.button.y};
    pendingDrag_ = dx * dx + dy * dy > 16.f;
    if (!pendingDrag_) {
      pendingClick_ = true;
      const SDL_Keymod mod = SDL_GetModState();
      pendingPickCtrl_ = (mod & SDL_KMOD_CTRL) != 0;
      pendingPickShift_ = (mod & SDL_KMOD_SHIFT) != 0;
    }
  }
  return false;
}

inline bool SpriteEditorPanel::handleEvent(const SDL_Event& e) {
  // Renomear clipe/ponto: o texto digitado fica no painel ate Enter (confirma) ou Esc (cancela).
  if (renaming_ && handleRenameEvent(e)) return true;
  switch (e.type) {
    case SDL_EVENT_KEY_DOWN: return handleKeyDownEvent(e);
    case SDL_EVENT_MOUSE_MOTION: return handleMouseMotionEvent(e);
    case SDL_EVENT_MOUSE_WHEEL: return handleMouseWheelEvent(e);
    case SDL_EVENT_MOUSE_BUTTON_DOWN: return handleMouseDownEvent(e);
    case SDL_EVENT_MOUSE_BUTTON_UP: return handleMouseUpEvent(e);
    default: break;
  }
  return false;
}

} // namespace editor::sprite_editor_panel
