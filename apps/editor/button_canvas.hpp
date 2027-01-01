#pragma once

// Um botao numa caixa ja pronta, para as janelas que desenham em sui::Canvas. Mesma conta das filas (SpriteUI
// ButtonRow): icone e texto no meio exato da caixa. Quem chama guarda a caixa do clique.
//
//   button_canvas::draw(canvas_, box, "+ Emitter", {fill, border, ink}, {.z = 0.3f});   // o "+" vira icone

#include "sui_panel.hpp"
#include "tool_icons.hpp"
#include "ui_style.hpp"

#include "SpriteUi/Widgets/ButtonRow.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

namespace editor::button_canvas {

namespace SU = ToolEngine::SpriteUi;
namespace Wd = ToolEngine::SpriteUi::Widgets;

struct Colors {
  SU::Vec4 fill, border, ink;
};

struct Options {
  float z = 0.3f;                          // ordem de desenho: contorno um pouco atras, texto na frente
  float font = ui_type::kBody;
  std::optional<tool_icons::Icon> icon{};  // sem icone pedido, o sinal do rotulo decide (labelIcon)
};

// Sinal escrito no rotulo vira desenho: "+ State", "+", "-", "x", "<" e ">". `label` perde o sinal.
inline std::optional<tool_icons::Icon> labelIcon(std::string& label) {
  using I = tool_icons::Icon;
  const auto whole = [&](const char* s, I icon) -> std::optional<I> {
    if (label != s) return std::nullopt;
    label.clear();
    return icon;
  };
  if (label.size() > 1 && label[0] == '+') {
    label.erase(0, label[1] == ' ' ? 2 : 1);
    return I::Plus;
  }
  for (const auto& [text, icon] : {std::pair{"+", I::Plus}, {"-", I::Minus}, {"x", I::Close}, {"X", I::Close}, {"<", I::ChevronLeft}, {">", I::ChevronRight}})
    if (const auto found = whole(text, icon)) return found;
  return std::nullopt;
}

namespace detail {
// Triangulo cheio em faixas de 1 px: o Canvas so tem retangulo, linha e texto.
inline void triangle(sui::Canvas& cv, const view::Shape& s, SU::Vec4 color, float z) {
  const float top = std::floor(std::min({s.a.y, s.b.y, s.c.y})), bottom = std::max({s.a.y, s.b.y, s.c.y});
  for (float y = top; y < bottom; y += 1.f) {
    float lo = 1e9f, hi = -1e9f;
    const auto edge = [&](auto p, auto q) {
      const float mid = y + 0.5f;
      if ((p.y <= mid) == (q.y <= mid)) return;
      const float x = p.x + (q.x - p.x) * (mid - p.y) / (q.y - p.y);
      lo = std::min(lo, x);
      hi = std::max(hi, x);
    };
    edge(s.a, s.b); edge(s.b, s.c); edge(s.c, s.a);
    if (hi > lo) cv.addSolid(lo, y, hi - lo, 1.f, color, z);
  }
}
}  // namespace detail

inline void drawIcon(sui::Canvas& cv, tool_icons::Icon icon, const sui::Box& box, SU::Vec4 ink, float z) {
  view::ShapeList list;
  tool_icons::drawIcon(list, icon, box, 0xffffffffu);
  for (const view::Shape& s : list.shapes()) {
    SU::Vec4 c = ink;
    c.w *= static_cast<float>(s.color >> 24) / 255.f;   // partes suaves do icone
    switch (s.kind) {
      case view::ShapeKind::Line: cv.addLine(s.a.x, s.a.y, s.b.x, s.b.y, s.thickness, c, z); break;
      case view::ShapeKind::CircleFilled: cv.addSolid(s.a.x - s.r, s.a.y - s.r, 2.f * s.r, 2.f * s.r, c, z, s.r); break;
      case view::ShapeKind::Triangle: detail::triangle(cv, s, c, z); break;
      case view::ShapeKind::RoundRect: cv.addSolid(s.a.x, s.a.y, s.b.x - s.a.x, s.b.y - s.a.y, c, z, s.radius); break;
      default: break;
    }
  }
}

// So o icone e o texto, no meio da caixa: para quem ja pintou o fundo.
inline void content(sui::Canvas& cv, const sui::Box& box, std::string label, SU::Vec4 ink, const Options& o = {}) {
  Wd::ButtonSpec spec;
  const auto fromLabel = labelIcon(label);
  const auto icon = o.icon ? o.icon : fromLabel;
  spec.label = std::move(label);
  Wd::ButtonRowMetrics m;
  m.height = box.h;
  m.fontSize = o.font;
  m.padding = 6.f;
  m.iconSize = std::min(14.f, box.h - 4.f);
  const auto measure = [&](std::string_view t, float size) { return cv.layout(std::string(t), size).size.x; };
  if (icon) spec.icon = static_cast<int>(*icon);
  // Caixa estreita: o texto vale mais que o enfeite.
  if (icon && !spec.label.empty() && Wd::ButtonWidth(spec, m, measure) > box.w) spec.icon = -1;
  const auto at = Wd::PlaceInBox({{box.x, box.y}, {box.w, box.h}}, spec, m, measure);
  if (at.icon.size.x > 0.f) drawIcon(cv, *icon, {at.icon.position.x, at.icon.position.y, at.icon.size.x, at.icon.size.y}, ink, o.z + 0.005f);
  if (at.text.size.x > 0.f) cv.addText(at.text.position.x, box.y + (box.h - cv.lineHeight(o.font)) * 0.5f, spec.label, o.font, ink, at.text.size.x + 1.f);
}

inline void draw(sui::Canvas& cv, const sui::Box& box, std::string label, const Colors& c, const Options& o = {}) {
  const float radius = ui_style::buttonRadius();
  if (c.border.w > 0.f) cv.addSolid(box.x - 1.f, box.y - 1.f, box.w + 2.f, box.h + 2.f, c.border, o.z - 0.02f, radius + 1.f);
  cv.addSolid(box.x, box.y, box.w, box.h, c.fill, o.z, radius);
  content(cv, box, std::move(label), c.ink, o);
}

// Largura que o botao pede com este rotulo (o sinal ja contado como icone).
[[nodiscard]] inline float width(const sui::Canvas& cv, std::string label, float height, const Options& o = {}) {
  Wd::ButtonSpec spec;
  const auto icon = labelIcon(label);
  if (o.icon || icon) spec.icon = 0;
  spec.label = std::move(label);
  Wd::ButtonRowMetrics m;
  m.height = height;
  m.fontSize = o.font;
  m.padding = 8.f;
  m.iconSize = std::min(14.f, height - 4.f);
  return Wd::ButtonWidth(spec, m, [&](std::string_view t, float size) { return cv.layout(std::string(t), size).size.x; });
}

}  // namespace editor::button_canvas
