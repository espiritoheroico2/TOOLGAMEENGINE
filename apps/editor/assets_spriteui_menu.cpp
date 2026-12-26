// Menu de contexto da janela Assets (extraido de assets_spriteui.cpp para manter funcoes <= 80 linhas).
#include "assets_spriteui.hpp"

namespace editor::assetsui {

bool View::handleContextMenu(const FrameInput& in, std::vector<Action>& actions) {
  if (in.rightPressed && !state_.textOpen) {
    ctxOpen_ = false;
    for (int r = 0; r < kMaxRows && !ctxOpen_; ++r) {
      for (int c = 0; c < kMaxCols && !ctxOpen_; ++c) {
        const SU::Rect cr = nodeRect(cell_[r][c]);
        if (in.pointerX >= cr.position.x && in.pointerX <= cr.position.x + cr.size.x &&
            in.pointerY >= cr.position.y && in.pointerY <= cr.position.y + cr.size.y) {
          const std::size_t v = cellVisible(r, c);
          if (v != kNone && visible_[v] < state_.items.size()) {
            pickedItem_ = visible_[v];
            state_.selected = state_.items[pickedItem_].rel;
            ctxOpen_ = true;
            ctxPos_ = {in.pointerX, in.pointerY};
          }
        }
      }
    }
    return true;
  }
  if (ctxOpen_ && in.pointerPressed) {
    const SU::Rect mr = contextMenuRect();
    if (in.pointerX >= mr.position.x && in.pointerX <= mr.position.x + mr.size.x &&
        in.pointerY >= mr.position.y && in.pointerY <= mr.position.y + mr.size.y) {
      const int row = static_cast<int>((in.pointerY - mr.position.y - 4.f) / 24.f);
      switch (row) {
        case 0: actions.push_back(Action::Open); break;
        case 1: AM::Begin(state_, AM::State::Mode::Rename, AM::BaseName(state_.selected)); break;
        case 2: actions.push_back(Action::Duplicate); break;
        case 3: actions.push_back(Action::CopyPath); break;
        case 4: actions.push_back(Action::Delete); break;   // abre o popup modal direto sem travar a barra em Mode::Delete
        default: break;
      }
    }
    ctxOpen_ = false;
    return true;
  }
  return false;
}

SU::Rect View::contextMenuRect() const {
  constexpr float kW = 152.f, kH = 5.f * 24.f + 8.f;
  const float maxX = std::max(4.f, winW_ - kW - 4.f);
  const float maxY = std::max(4.f, winH_ - kH - 4.f);
  const float rawY = (ctxPos_.y + kH > winH_ - 4.f) ? (ctxPos_.y - kH) : ctxPos_.y;
  const float x = std::clamp(ctxPos_.x, 4.f, maxX);
  const float y = std::clamp(rawY, 4.f, maxY);
  return {{x, y}, {kW, kH}};
}

void View::addContextMenu(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint, float mx, float my) {
  const SU::Rect mr = contextMenuRect();
  const auto solid = [&](SU::Rect r, const SU::Vec4& col, float z, float rad) {
    SR::UIRenderItem it;
    it.handle = panelHandle_;
    it.layout.resolvedPosition = r.position; it.layout.resolvedSize = r.size;
    it.tintPremultipliedLinear = col; it.zOrder = z; it.cornerRadius = rad;
    if (rad > 0.f) it.flags |= SR::FlagRoundedPanel;
    it.textureSlice = SR::WhiteTextureSlice;
    it.clipIndex = SR::NoClipIndex; it.paintOrder = paint++;
    out.push_back(it);
  };
  solid(mr, panelColor_, 200.f, 5.f);
  const char* labels[5] = {"Open", "Rename", "Duplicate", "Copy path", "Delete"};
  for (int i = 0; i < 5; ++i) {
    const SU::Rect rr{{mr.position.x + 4.f, mr.position.y + 4.f + static_cast<float>(i) * 24.f}, {mr.size.x - 8.f, 22.f}};
    const bool hot = mx >= rr.position.x && mx <= rr.position.x + rr.size.x && my >= rr.position.y && my <= rr.position.y + rr.size.y;
    if (hot) solid(rr, i == 4 ? colors_.buttonDanger : colors_.buttonHover, 201.f, 3.f);
    const Shaped sh = fitShape(T(labels[i]), Theme::kFontSize, rr.size.x - 12.f);
    if (!sh.utf8.empty()) {
      SU::UILayoutRect box;
      box.resolvedPosition = {rr.position.x + 8.f, rr.position.y + (rr.size.y - sh.layout.lineHeight) * 0.5f};
      box.resolvedSize = {sh.layout.size.x, sh.layout.size.y};
      auto items = ST::GenerateTextRenderItems(sh.layout, box, colors_.text, sh.slice, SR::NoClipIndex, 202.f, paint, panelHandle_, 0u);
      paint += items.size() + 1;
      out.insert(out.end(), items.begin(), items.end());
    }
  }
}

}  // namespace editor::assetsui
