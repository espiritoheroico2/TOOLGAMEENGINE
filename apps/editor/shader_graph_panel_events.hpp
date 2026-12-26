#pragma once

// Tratamento de eventos SDL e acoes de botoes do ShaderGraphPanel.
// Incluido no fim de shader_graph_panel.hpp, depois da classe ShaderGraphPanel.

namespace editor {

inline bool ShaderGraphPanel::handleMouseDown(const SDL_MouseButtonEvent& btn) {
  if (btn.button != SDL_BUTTON_LEFT && btn.button != SDL_BUTTON_RIGHT && btn.button != SDL_BUTTON_MIDDLE) return false;
  const sui::Box body = body_;
  if (!body.contains(btn.x, btn.y)) {
    releaseKeyboard();
    return false;
  }
  const float x = btn.x - body.x, y = btn.y - body.y;
  keyboardOwned_ = true;
  if (popup_.isOpen()) {   // seletor de cor aberto: o clique dentro vai para ele; fora, so fecha
    if (btn.button == SDL_BUTTON_LEFT && popup_.contains(SU::Vec2{x, y})) {
      popup_.pointer(Elm::PointerPhase::Down, SU::Vec2{x, y}, window_);
      popupPressed_ = true;
    } else {
      popup_.close(window_);
    }
    return true;
  }
  if (nodeMenu_.control.open) {   // menu de criar no aberto: clique na lista ou fecha fora
    if (btn.button == SDL_BUTTON_LEFT) {
      if (nodeMenu_.Popup().Contains(SU::Vec2{x, y})) {
        (void)nodeMenu_.PopupPointerDown(SU::Vec2{x, y}, dropdownStyle_);
        capture_.down();
      } else {
        (void)nodeMenu_.CloseOutside();
      }
      return true;
    }
    (void)nodeMenu_.CloseOutside();
    if (btn.button == SDL_BUTTON_RIGHT) rightClick(x, y);
    return true;
  }
  if (btn.button == SDL_BUTTON_MIDDLE) {
    if (graphBox_.contains(x, y)) { drag_ = Drag::Pan; grabX_ = x; grabY_ = y; midPan_ = true; return true; }
    return false;
  }
  if (btn.button == SDL_BUTTON_RIGHT) { rightClick(x, y); return true; }
  pointerDown(x, y);
  capture_.down();
  return true;
}

inline bool ShaderGraphPanel::handleMouseUp(const SDL_MouseButtonEvent& btn) {
  if (btn.button == SDL_BUTTON_LEFT && popupPressed_) {
    popupPressed_ = false;
    popup_.pointer(Elm::PointerPhase::Up, SU::Vec2{btn.x - body_.x, btn.y - body_.y}, window_);
    return true;
  }
  if (btn.button == SDL_BUTTON_MIDDLE && midPan_) {
    midPan_ = false;
    drag_ = Drag::None;
    return true;
  }
  if (btn.button != SDL_BUTTON_LEFT) return false;
  if (nodeMenu_.control.open) {
    (void)capture_.up();
    if (nodeMenu_.ScrollbarDragging()) { (void)nodeMenu_.PopupPointerUp(); return true; }
    const SU::Vec2 p{btn.x - body_.x, btn.y - body_.y};
    if (nodeMenu_.Popup().Contains(p)) {
      const Elm::DropdownEvents ev = nodeMenu_.ChooseAt(p, menuWindow());
      if (ev.valueChanged && nodeMenu_.control.selectedIndex < menuOps_.size()) {
        addNode(menuOps_[nodeMenu_.control.selectedIndex], graphPoint(menuAt_.x, menuAt_.y));
        revalidate();
      }
    }
    return true;
  }
  if (!capture_.up()) return false;
  pointerUp(btn.x - body_.x, btn.y - body_.y);
  return true;
}

inline bool ShaderGraphPanel::handleMouseMotion(const SDL_MouseMotionEvent& mot) {
  const float x = mot.x - body_.x, y = mot.y - body_.y;
  lastX_ = x;
  lastY_ = y;
  if (popupPressed_) {
    const bool down = (mot.state & SDL_BUTTON_LMASK) != 0;
    if (!down) popupPressed_ = false;
    popup_.pointer(down ? Elm::PointerPhase::Move : Elm::PointerPhase::Up, SU::Vec2{x, y}, window_);
    return true;
  }
  if (nodeMenu_.control.open) {
    if (nodeMenu_.ScrollbarDragging()) {
      const bool down = (mot.state & SDL_BUTTON_LMASK) != 0;
      if (down) (void)nodeMenu_.PopupPointerMove(SU::Vec2{x, y}, dropdownStyle_);
      else (void)nodeMenu_.PopupPointerUp();
      return true;
    }
    if (nodeMenu_.Popup().Contains(SU::Vec2{x, y})) {
      (void)nodeMenu_.PopupPointerMove(SU::Vec2{x, y}, dropdownStyle_);
      if (!nodeMenu_.ScrollbarDragging()) (void)nodeMenu_.HoverAt(SU::Vec2{x, y});
      return true;
    }
    return false;
  }
  if (midPan_) {
    if ((mot.state & SDL_BUTTON_MMASK) == 0) { midPan_ = false; drag_ = Drag::None; return true; }
    pointerMove(x, y);
    return true;
  }
  if (capture_.move((mot.state & SDL_BUTTON_LMASK) != 0)) {   // botao solto sem Up: solta o arraste
    pointerUp(x, y);
    return true;
  }
  if (!capture_.active()) return false;
  pointerMove(x, y);
  return true;
}

inline bool ShaderGraphPanel::handleMouseWheel(const SDL_MouseWheelEvent& wh) {
  const float mx = wh.mouse_x - body_.x, my = wh.mouse_y - body_.y;
  if (nodeMenu_.control.open && nodeMenu_.Popup().Contains(SU::Vec2{mx, my})) {
    nodeMenu_.ScrollPopup(-wh.y * nodeMenu_.rowHeight * 2.f);
    return true;
  }
  if (listBox_.contains(mx, my)) { leftScroll_ -= wh.y * 28.f; return true; }
  if (paramBox_.contains(mx, my)) { paramScroll_ += wh.y > 0.f ? -1 : 1; return true; }
  if (graphBox_.contains(mx, my)) { applyZoom(wh.y > 0.f ? 1.15f : (1.f / 1.15f)); return true; }
  return false;
}

inline bool ShaderGraphPanel::handleEvent(const SDL_Event& e) {
  if (chrome_.handleEvent(e)) return true;
  if (!chrome_.visible()) return false;
  switch (e.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN: return handleMouseDown(e.button);
    case SDL_EVENT_MOUSE_BUTTON_UP: return handleMouseUp(e.button);
    case SDL_EVENT_MOUSE_MOTION: return handleMouseMotion(e.motion);
    case SDL_EVENT_MOUSE_WHEEL: return handleMouseWheel(e.wheel);
    case SDL_EVENT_TEXT_INPUT:
      if (!keyboardOwned_ || !e.text.text) return false;
      if (popup_.editingHex()) return popup_.text(e.text.text, window_);
      if (nodeMenu_.control.open) { nodeMenu_.TypeSearch(e.text.text); return true; }
      if (focus_ == Focus::None) return false;
      buffer_ += e.text.text;
      return true;
    case SDL_EVENT_KEY_DOWN:
      return keyboardOwned_ && keyDown(e.key.key, static_cast<SDL_Keymod>(e.key.mod));
    default:
      return false;
  }
}

inline void ShaderGraphPanel::pointerDown(float x, float y) {
  const HitItem* hit = topHit(x, y, {Hit::Button, Hit::Field, Hit::Swatch, Hit::InPort, Hit::OutPort, Hit::Grip, Hit::Node, Hit::Canvas});
  if (!hit) { commitFocus(); return; }
  commitFocus();
  switch (hit->kind) {
    case Hit::Button: buttonAction(hit->key); break;
    case Hit::Field:
      if (hit->index >= 0) { selected_ = hit->index; paramSel_ = -1; }
      if (isNumKey(hit->key) && numPtr(hit->key)) {
        drag_ = Drag::Scrub; scrubKey_ = hit->key; scrubStartX_ = x;
        scrubStartVal_ = *numPtr(hit->key); scrubMoved_ = false;
      } else {
        beginField(hit->key);
      }
      break;
    case Hit::Swatch:
      if (hit->index >= 0) { selected_ = hit->index; paramSel_ = -1; }
      openPicker(*hit);
      break;
    case Hit::InPort:
      graph_.nodes[static_cast<std::size_t>(hit->index)].in[hit->port] = -1;
      graph_.nodes[static_cast<std::size_t>(hit->index)].inPin[hit->port] = 0;
      break;
    case Hit::OutPort:
      selected_ = hit->index; paramSel_ = -1; drag_ = Drag::Link;
      linkFrom_ = hit->index; linkFromPin_ = hit->port; cursor_ = {x, y};
      break;
    case Hit::Grip:
      selected_ = hit->index; paramSel_ = -1; drag_ = Drag::Node;
      dragIdx_ = hit->index; grabX_ = x; grabY_ = y;
      break;
    case Hit::Node: selected_ = hit->index; paramSel_ = -1; break;
    case Hit::Canvas:
      if (hit->key == "list") break;
      selected_ = -1; paramSel_ = -1; drag_ = Drag::Pan; grabX_ = x; grabY_ = y;
      break;
    default: break;
  }
  revalidate();
}

inline void ShaderGraphPanel::pointerMove(float x, float y) {
  if (drag_ == Drag::Node && dragIdx_ < graph_.nodes.size()) {
    sg::Node& nd = graph_.nodes[dragIdx_];
    nd.x += (x - grabX_) / zoom_;
    nd.y += (y - grabY_) / zoom_;
    grabX_ = x;
    grabY_ = y;
  } else if (drag_ == Drag::Pan) {
    pan_.x += x - grabX_;
    pan_.y += y - grabY_;
    grabX_ = x;
    grabY_ = y;
  } else if (drag_ == Drag::Link) {
    cursor_ = {x, y};
  } else if (drag_ == Drag::Scrub && numPtr(scrubKey_)) {
    const float dx = x - scrubStartX_;
    if (!scrubMoved_ && std::abs(dx) >= 3.f) scrubMoved_ = true;
    if (scrubMoved_) {
      const bool fine = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
      const bool unit = isUnitKey(scrubKey_);
      const float base = unit ? 0.005f : std::max(0.01f, std::abs(scrubStartVal_) * 0.01f);   // escala o passo ao valor (Scale 8 anda mais que 0.3)
      writeNum(scrubKey_, scrubStartVal_ + dx * base * (fine ? 0.1f : 1.f));
      revalidate();
    }
  }
}

inline void ShaderGraphPanel::pointerUp(float x, float y) {
  if (drag_ == Drag::Scrub) {
    const bool clickOnly = !scrubMoved_;
    const std::string key = scrubKey_;
    drag_ = Drag::None;
    scrubKey_.clear();
    scrubMoved_ = false;
    if (clickOnly) beginField(key);
    return;
  }
  if (drag_ == Drag::Link && linkFrom_ >= 0) {
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
      if (it->kind == Hit::InPort && it->box.contains(x, y) && it->index != linkFrom_) {
        sg::Node& dst = graph_.nodes[static_cast<std::size_t>(it->index)];
        dst.in[it->port] = linkFrom_;
        dst.inPin[it->port] = linkFromPin_;
        break;
      }
    }
  }
  drag_ = Drag::None;
  linkFrom_ = -1;
  linkFromPin_ = 0;
  revalidate();
}

inline void ShaderGraphPanel::rightClick(float x, float y) {
  commitFocus();
  for (const LinkCurve& c : curves_) {
    if (nearPolyline(c.pts, x, y, kLinkHit)) {
      graph_.nodes[static_cast<std::size_t>(c.target)].in[c.port] = -1;
      graph_.nodes[static_cast<std::size_t>(c.target)].inPin[c.port] = 0;
      revalidate();
      return;
    }
  }
  const HitItem* hit = topHit(x, y, {Hit::Node, Hit::Canvas});
  if (!hit) return;
  if (hit->kind == Hit::Node) {
    selected_ = hit->index;
    paramSel_ = -1;
  } else if (hit->kind == Hit::Canvas && hit->key != "list") {
    openNodeMenu(x, y);
  }
}

inline bool ShaderGraphPanel::keyDown(SDL_Keycode key, SDL_Keymod mod) {
  if (popup_.editingHex()) return popup_.keyDown(key, mod, window_);
  if (nodeMenu_.control.open) {
    nodeMenu_.states.focused = true;
    if (key == SDLK_BACKSPACE) { nodeMenu_.BackspaceSearch(); return true; }
    Elm::DropdownKey dk{};
    bool mapped = true;
    switch (key) {
      case SDLK_UP: dk = Elm::DropdownKey::Up; break;
      case SDLK_DOWN: dk = Elm::DropdownKey::Down; break;
      case SDLK_RETURN:
      case SDLK_KP_ENTER: dk = Elm::DropdownKey::Enter; break;
      case SDLK_ESCAPE: dk = Elm::DropdownKey::Escape; break;
      default: mapped = false; break;
    }
    if (mapped) {
      const Elm::DropdownEvents ev = nodeMenu_.KeyPressed(dk, menuWindow());
      if (ev.valueChanged && nodeMenu_.control.selectedIndex < menuOps_.size()) {
        addNode(menuOps_[nodeMenu_.control.selectedIndex], graphPoint(menuAt_.x, menuAt_.y));
        revalidate();
      }
    }
    return true;
  }
  if (focus_ != Focus::None) {
    if (key == SDLK_BACKSPACE) { panel_common::popUtf8(buffer_); return true; }
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER) { commitFocus(); return true; }
    if (key == SDLK_ESCAPE) { focus_ = Focus::None; buffer_.clear(); return true; }
    return true;
  }
  if (key == SDLK_ESCAPE) { (void)nodeMenu_.CloseOutside(); drag_ = Drag::None; popup_.close(window_); return true; }
  if (key == SDLK_DELETE && selectedValid() && graph_.nodes[static_cast<std::size_t>(selected_)].op != sg::Op::Output) {
    popup_.close(window_);
    deleteSelected();
    return true;
  }
  return false;
}

inline void ShaderGraphPanel::buttonAction(const std::string& key) {
  if (key == "new") {
    graph_ = defaultGraph(); fitPending_ = true; selected_ = -1; paramSel_ = -1; status_ = editor::T("new graph");
  } else if (key == "open") openFile();
  else if (key == "save") saveFile();
  else if (key == "hlsl") exportCode(true);
  else if (key == "glsl") exportCode(false);
  else if (key == "delete") deleteSelected();
  else if (key == "zoom_in") applyZoom(1.2f);
  else if (key == "zoom_out") applyZoom(1.f / 1.2f);
  else if (key.rfind("expand:", 0) == 0) {
    const std::size_t idx = static_cast<std::size_t>(std::atoi(key.c_str() + 7));
    if (idx < graph_.nodes.size()) graph_.nodes[idx].expanded = !graph_.nodes[idx].expanded;
  } else if (key.rfind("add:", 0) == 0) {
    addNode(static_cast<sg::Op>(std::atoi(key.c_str() + 4)), graphPoint(graphCanvasCenterX(), graphCanvasCenterY()));
  } else if (key.rfind("padd:", 0) == 0) addParam(static_cast<sg::PKind>(std::atoi(key.c_str() + 5)));
  else if (key.rfind("psel:", 0) == 0) { paramSel_ = std::atoi(key.c_str() + 5); selected_ = -1; }
  else if (key == "pdel") { graph_.removeParam(paramSel_); paramSel_ = -1; }
  else if (key == "pnode") {
    if (paramValid()) {
      const std::string pn = graph_.params[static_cast<std::size_t>(paramSel_)].name;
      addNode(sg::Op::Parameter, graphPoint(graphCanvasCenterX(), graphCanvasCenterY()));
      graph_.nodes[static_cast<std::size_t>(selected_)].pname = pn;
    }
  } else if (key.rfind("pick:", 0) == 0) {
    const std::size_t p = static_cast<std::size_t>(std::atoi(key.c_str() + 5));
    if (selectedValid() && p < graph_.params.size()) graph_.nodes[static_cast<std::size_t>(selected_)].pname = graph_.params[p].name;
  } else if (key.rfind("vt:", 0) == 0) {
    if (selectedValid()) graph_.nodes[static_cast<std::size_t>(selected_)].vtype = static_cast<sg::Ty>(std::clamp(std::atoi(key.c_str() + 3), 1, 4));
  } else if (key.rfind("mode:", 0) == 0) {
    if (selectedValid()) graph_.nodes[static_cast<std::size_t>(selected_)].mode = std::atoi(key.c_str() + 5);
  }
  revalidate();
}

}  // namespace editor
