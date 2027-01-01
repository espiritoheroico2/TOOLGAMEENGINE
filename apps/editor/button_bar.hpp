#pragma once

// Fila de botoes das janelas do editor. A conta (largura, vao, centro, icone, quebra) e da SpriteUI (Widgets/ButtonRow.hpp);
// aqui ficam so as cores do tema, o icone, a tecla de atalho, a animacao e a dica. Janela nova usa isto: funcao propria de
// botao e recusada por tools/editor/check_buttons.py.
//
//   Row row;
//   row.icon(1, tool_icons::Icon::Play, T("Play"), playing);
//   row.text(2, T("Local (Q)"), local);            // o "(Q)" vira tecla desenhada
//   for (const Placed& b : draw(out, painter, bar, row, colors, look)) buttons.push_back({b.box, b.id});

#include "button_canvas.hpp"   // labelIcon
#include "keycap.hpp"
#include "overflow_tips.hpp"
#include "theme_colors.hpp"
#include "tool_icons.hpp"
#include "ui_anim.hpp"
#include "ui_style.hpp"
#include "view_painter.hpp"
#include "view_shapes.hpp"

#include "SpriteUi/Widgets/ButtonRow.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace editor::button_bar {

namespace view = editor::view;
namespace Wd = ToolEngine::SpriteUi::Widgets;

struct Colors {
  view::Color fill, fillOn, text, textOn, textDim, accent;
};

// Quem anima (um grupo por janela) e onde esta o mouse.
struct Look {
  std::uint32_t group = 0;   // uianim::Tag
  float mouseX = -1.f, mouseY = -1.f;
};

struct Placed {
  sui::Box box;
  int id;
  bool enabled;
};

// "Move (W)" = rotulo "Move" e tecla "W". So conta o ultimo "(...)" curto no fim do texto, tambem no texto traduzido.
inline std::pair<std::string, std::string> splitKey(const std::string& full) {
  const std::size_t open = full.rfind(" (");
  if (open == std::string::npos || full.back() != ')' || full.size() - open - 3 > 5 || full.size() - open <= 3) return {full, {}};
  return {full.substr(0, open), full.substr(open + 2, full.size() - open - 3)};
}

class Row {
public:
  // Botao so com icone: o texto vira a dica.
  Wd::ButtonSpec& icon(int id, tool_icons::Icon icon, std::string tip, bool active = false, bool enabled = true) {
    Wd::ButtonSpec b;
    b.icon = static_cast<int>(icon);
    b.tooltip = std::move(tip);
    return add(id, std::move(b), active, enabled);
  }
  Wd::ButtonSpec& text(int id, const std::string& full, bool active = false, bool enabled = true) {
    Wd::ButtonSpec b;
    std::tie(b.label, b.key) = splitKey(full);
    return add(id, std::move(b), active, enabled);
  }
  // O proximo botao comeca outro grupo.
  Row& group() {
    group_ = !specs.empty();
    return *this;
  }

  std::vector<Wd::ButtonSpec> specs;
  std::vector<int> ids;

private:
  Wd::ButtonSpec& add(int id, Wd::ButtonSpec b, bool active, bool enabled) {
    b.active = active;
    b.enabled = enabled;
    b.newGroup = std::exchange(group_, false);
    ids.push_back(id);
    return specs.emplace_back(std::move(b));
  }
  bool group_ = false;
};

inline Wd::ButtonRowMetrics metrics() {
  Wd::ButtonRowMetrics m;
  m.height = ui_type::kControlH;
  m.fontSize = ui_type::kBody;
  return m;
}

inline Wd::MeasureTextFn measureText(const view::ShapePainter& p) {
  return [&p](std::string_view t, float size) { return p.measure(std::string(t), size); };
}
inline Wd::MeasureKeyFn measureKey(const view::ShapePainter& p) {
  return [&p](std::string_view k) { return keycap::width(std::string(k), [&p](const std::string& s) { return p.measure(s, keycap::kFont); }); };
}

[[nodiscard]] inline float width(const view::ShapePainter& p, const Row& row) {
  return Wd::ButtonRowWidth(row.specs, metrics(), measureText(p), measureKey(p));
}

inline view::Color mix(view::Color a, view::Color b, float t) {
  const auto ch = [&](int s) { return static_cast<int>(static_cast<float>((a >> s) & 255u) * (1.f - t) + static_cast<float>((b >> s) & 255u) * t + 0.5f); };
  return view::Rgba(ch(0), ch(8), ch(16), ch(24));
}

// Um botao ja posicionado. on e hot vao de 0 a 1 (ligado e mouse em cima).
inline void drawOne(view::ShapeList& out, const view::ShapePainter& painter, const Wd::ButtonPlacement& at, const Wd::ButtonSpec& b, const Colors& c, float on, float hot, float font = ui_type::kBody) {
  const auto corner = [](const ToolEngine::SpriteUi::Rect& r) { return editor::scene_view_model::Pixel{r.position.x, r.position.y}; };
  const auto a = corner(at.box);
  const float right = a.x + at.box.size.x, bottom = a.y + at.box.size.y;
  const view::Color fill = mix(mix(c.fill, c.fillOn, on), c.text, 0.08f * hot);
  const view::Color ink = !b.enabled ? c.textDim : mix(c.text, c.textOn, on);
  out.rectFilled(a, {right, bottom}, fill, ui_style::buttonRadius());
  // Ligado nao depende so de cor: um traco de 2 px embaixo.
  if (on > 0.01f) out.rectFilled({a.x + 6.f, bottom - 3.f}, {right - 6.f, bottom - 1.f}, mix(fill, c.accent, on), 1.f);
  if (at.icon.size.x > 0.f) tool_icons::drawIcon(out, static_cast<tool_icons::Icon>(b.icon), {at.icon.position.x, at.icon.position.y, at.icon.size.x, at.icon.size.y}, ink);
  if (at.text.size.x > 0.f) out.text(corner(at.text), b.label, font, ink, false, at.text.size.x + 1.f);
  if (at.key.size.x > 0.f) keycap::draw(out, painter, at.key.position.x, a.y + at.box.size.y * 0.5f, b.key);
}

// Desenha a fila inteira, registra as dicas e devolve as caixas para o clique, na ordem da fila.
inline std::vector<Placed> draw(view::ShapeList& out, const view::ShapePainter& painter, const sui::Box& bar, const Row& row, const Colors& c, const Look& look) {
  const auto places = Wd::LayoutButtonRow({{bar.x, bar.y}, {bar.w, bar.h}}, row.specs, metrics(), measureText(painter), Wd::RowAlign::Start, measureKey(painter));
  std::vector<Placed> hits;
  hits.reserve(places.size());
  for (std::size_t i = 0; i < places.size(); ++i) {
    const Wd::ButtonSpec& b = row.specs[i];
    const auto& r = places[i].box;
    const sui::Box box{r.position.x, r.position.y, r.size.x, r.size.y};
    const std::uint64_t id = static_cast<std::uint64_t>(row.ids[i]);
    const float on = uianim::level(uianim::key(look.group, id, 1), b.active, true);
    const float hot = uianim::level(uianim::key(look.group, id, 2), b.enabled && box.contains(look.mouseX, look.mouseY));
    drawOne(out, painter, places[i], b, c, on, hot);
    if (!b.tooltip.empty()) editor::tooltip::overflow().add(box.x, box.y, box.w, box.h, b.tooltip);
    hits.push_back({box, row.ids[i], b.enabled});
  }
  return hits;
}

// Um botao numa caixa ja pronta, para o painel em ShapeList que calcula a caixa e guarda o clique.
struct InBox {
  bool active = false, enabled = true, hovered = false;
  float font = ui_type::kBody;
  std::optional<tool_icons::Icon> icon{};   // sem icone pedido, o sinal do rotulo decide
  std::string tip{};                        // obrigatoria quando so ha icone e o desenho nao se explica
};

inline Wd::ButtonRowMetrics boxMetrics(float height, float font) {
  Wd::ButtonRowMetrics m;
  m.height = height;
  m.fontSize = font;
  m.padding = 2.f;   // o conteudo vai no meio; folga pequena para nao cortar rotulo em caixa estreita
  m.iconSize = std::min(14.f, height - 4.f);
  return m;
}

inline void drawBox(view::ShapeList& out, const view::ShapePainter& painter, const sui::Box& box, std::string label, const Colors& c, const InBox& o = {}) {
  Wd::ButtonSpec b;
  const auto sign = button_canvas::labelIcon(label);
  const auto icon = o.icon ? o.icon : sign;
  b.label = std::move(label);
  b.active = o.active;
  b.enabled = o.enabled;
  if (icon) b.icon = static_cast<int>(*icon);
  const auto m = boxMetrics(box.h, o.font);
  // Caixa estreita: o texto vale mais que o enfeite.
  if (icon && !b.label.empty() && Wd::ButtonWidth(b, m, measureText(painter)) > box.w) b.icon = -1;
  const auto at = Wd::PlaceInBox({{box.x, box.y}, {box.w, box.h}}, b, m, measureText(painter));
  drawOne(out, painter, at, b, c, o.active ? 1.f : 0.f, o.hovered && o.enabled ? 1.f : 0.f, o.font);
  if (!o.tip.empty()) editor::tooltip::overflow().add(box.x, box.y, box.w, box.h, o.tip);
}

// Largura que o drawBox pede para este rotulo.
[[nodiscard]] inline float boxWidth(const view::ShapePainter& p, const std::string& label, float font = ui_type::kBody, bool icon = false) {
  Wd::ButtonSpec b;
  b.label = label;
  if (icon) b.icon = 0;
  Wd::ButtonRowMetrics m = boxMetrics(ui_type::kControlH, font);
  m.padding = 8.f;
  return Wd::ButtonWidth(b, m, measureText(p));
}

// Icone ao lado do texto em janela que monta os proprios itens (Console, Assets, Scenes). Desenha o icone e devolve o x
// do texto (textW = 0: so o icone). Caixa estreita fica so com o texto. So para icones sem triangulo.
inline float iconLabel(view::ShapePainter& painter, tool_icons::Icon icon, const sui::Box& box, float textW, view::Color ink, ToolEngine::SpriteUi::UIHandle owner,
                       std::uint32_t clip, float z, std::uint64_t& paint, std::vector<ToolEngine::SpriteUi::Rendering::UIRenderItem>& out) {
  Wd::ButtonSpec b;
  b.icon = static_cast<int>(icon);
  if (textW > 0.f) b.label = " ";   // a largura vem de textW
  const auto m = boxMetrics(box.h, ui_type::kBody);
  const auto measure = [textW](std::string_view, float) { return textW; };
  if (textW > 0.f && Wd::ButtonWidth(b, m, measure) > box.w) return box.x + (box.w - textW) * 0.5f;
  const auto at = Wd::PlaceInBox({{box.x, box.y}, {box.w, box.h}}, b, m, measure);
  view::ShapeList list;
  tool_icons::drawIcon(list, icon, {at.icon.position.x, at.icon.position.y, at.icon.size.x, at.icon.size.y}, ink);
  view::PaintList built;
  built.owner = owner;
  built.paint = paint;
  painter.append(list, clip, built);
  for (auto& item : built.items) {
    item.zOrder = z;
    out.push_back(item);
  }
  paint = built.paint;
  return textW > 0.f ? at.text.position.x : box.x;
}

// Cor do texto do tema no formato das formas (para o icone dessas janelas).
inline view::Color themeInk(bool enabled = true) {
  const auto t = editor::theme_colors::Active();
  const auto& c = enabled ? t.text : t.textDim;
  return view::rgbaF(c.r, c.g, c.b, c.a);
}

}  // namespace editor::button_bar
