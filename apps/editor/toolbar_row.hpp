#pragma once

// Linha de botoes de barra (plano 46, item A3): botao com icone a esquerda e texto, e separador vertical.
// Cada chamada desenha fundo + icone + texto, avanca o x e devolve a caixa do botao (para o clique); quem chama
// decide se registra a caixa (botao "em breve" nao registra). O raio vem de ui_style::buttonRadius() (Appearance).
//
//   ToolbarRow row{out, painter, x, y, colors};
//   if (auto b = row.iconButton("Pivot", Icon::Pivot, {.active = on})) buttons.push_back({*b, Action::X});
//   row.separator();
//   row.iconButton("Crop", Icon::Crop, {.dim = true});   // cinza, sem acao

#include "i18n.hpp"
#include "sui_panel.hpp"
#include "tool_icons.hpp"
#include "ui_style.hpp"
#include "view_painter.hpp"
#include "view_shapes.hpp"

#include <string>

namespace editor::toolbar_row {

namespace view = editor::view;

struct Colors {
  view::Color fill, fillOn, text, textDim;
};

struct IconButtonOpts {
  bool active = false;   // fundo destacado (modo ligado)
  bool dim = false;      // icone e texto em cinza (ferramenta ainda nao ligada)
};

class ToolbarRow {
public:
  static constexpr float kButtonH = 22.f;   // altura do botao
  static constexpr float kFontSize = 12.f;
  static constexpr float kGap = 4.f;        // espaco entre botoes

  ToolbarRow(view::ShapeList& out, const view::ShapePainter& painter, float x, float y, const Colors& colors)
      : out_(out), painter_(painter), x_(x), y_(y), c_(colors) {}

  // `label` e a chave de traducao (editor::T). Devolve a caixa do botao.
  sui::Box iconButton(const char* label, tool_icons::Icon icon, IconButtonOpts o = {}) {
    const std::string text = editor::T(label);
    const float w = kButtonH + painter_.measure(text, kFontSize) + 14.f;
    const sui::Box b{x_, y_, w, kButtonH};
    const view::Color ink = o.dim ? c_.textDim : c_.text;
    out_.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, o.active ? c_.fillOn : c_.fill, editor::ui_style::buttonRadius());
    tool_icons::drawIcon(out_, icon, {b.x + 2.f, b.y + 1.f, kButtonH - 2.f, kButtonH - 2.f}, ink);
    out_.text({b.x + kButtonH + 2.f, b.y + (b.h - kFontSize) * 0.5f}, text, kFontSize, ink);
    x_ += w + kGap;
    return b;
  }

  // Linha vertical fina entre grupos de botoes.
  void separator() {
    x_ += 6.f;
    out_.line({x_, y_ + 2.f}, {x_, y_ + kButtonH - 2.f}, 1.f, c_.textDim);
    x_ += 10.f;
  }

  [[nodiscard]] float x() const { return x_; }

private:
  view::ShapeList& out_;
  const view::ShapePainter& painter_;
  float x_, y_;
  Colors c_;
};

}  // namespace editor::toolbar_row
