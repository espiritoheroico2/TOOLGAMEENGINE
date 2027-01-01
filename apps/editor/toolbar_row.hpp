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

#include "SpriteUi/Widgets/Toolbar.hpp"

#include <string>
#include <string_view>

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
      : out_(out),
        painter_(painter),
        c_(colors),
        layout_({x, y}, {kButtonH, kFontSize, kGap, 14.f, 2.f, 6.f, 10.f},
                [this](std::string_view t, float s) { return painter_.measure(std::string(t), s); }) {}

  // `label` e a chave de traducao (editor::T). Devolve a caixa do botao.
  sui::Box iconButton(const char* label, tool_icons::Icon icon, IconButtonOpts o = {}) {
    const std::string text = editor::T(label);
    const auto p = layout_.NextButton(text, true);
    const sui::Box b{p.buttonRect.position.x, p.buttonRect.position.y, p.buttonRect.size.x, p.buttonRect.size.y};
    const view::Color ink = o.dim ? c_.textDim : c_.text;
    out_.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, o.active ? c_.fillOn : c_.fill, editor::ui_style::buttonRadius());
    tool_icons::drawIcon(out_, icon, {p.iconRect.position.x, p.iconRect.position.y, p.iconRect.size.x, p.iconRect.size.y}, ink);
    out_.text({p.textPosition.x, p.textPosition.y}, text, kFontSize, ink);
    return b;
  }

  // Linha vertical fina entre grupos de botoes.
  void separator() {
    const auto sep = layout_.NextSeparator();
    out_.line({sep.position.x, sep.position.y}, {sep.position.x, sep.position.y + sep.size.y}, 1.f, c_.textDim);
  }

  [[nodiscard]] float x() const { return layout_.CursorX(); }

private:
  view::ShapeList& out_;
  const view::ShapePainter& painter_;
  Colors c_;
  ToolEngine::SpriteUi::Widgets::ToolbarRowLayout layout_;
};

}  // namespace editor::toolbar_row
