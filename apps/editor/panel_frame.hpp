#pragma once

// Base comum do draw() dos paineis com moldura SpriteUI (Mesh Editor, Sprite Editor): cores resolvidas uma vez por tema
// (UiColors) e os membros de quadro reaproveitados (PanelFrame: recortes, PaintList e ShapeList mantem a capacidade).
// Plano 46, itens A4 e M1.

#include "theme_colors.hpp"
#include "view_painter.hpp"
#include "view_shapes.hpp"
#include "window_palette.hpp"

#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Widgets/WindowFramePaint.hpp"

#include <cstdint>
#include <vector>

namespace editor::panel_frame {

// Cores do painel e da moldura. refresh() so refaz quando a assinatura da paleta muda (theme_colors::Signature():
// qualquer token novo muda o hash), entao nao depende de alguem incrementar uma geracao ao trocar o tema.
struct UiColors {
  view::Color panel = view::Rgba(14, 19, 28, 250);
  view::Color viewportBg = view::Rgba(9, 13, 20, 255);
  view::Color border = view::Rgba(56, 64, 78, 200);
  view::Color button = view::Rgba(33, 41, 54);
  view::Color buttonOn = view::Rgba(51, 92, 133);
  view::Color buttonHover = view::Rgba(49, 61, 78);   // mouse em cima: degrau de superficie, o texto continua legivel
  view::Color text = view::Rgba(233, 234, 238);
  view::Color textDim = view::Rgba(143, 144, 153);
  view::Color accent = view::Rgba(64, 102, 178);
  ToolEngine::SpriteUi::Widgets::WindowFrameColors frame{};

  void refresh() {
    const palette::Palette p = palette::active();
    const unsigned long long sig = theme_colors::Signature(p);
    if (valid_ && sig == sig_) return;
    valid_ = true;
    sig_ = sig;
    const theme_colors::Colors t = theme_colors::From(p);
    auto c = [](const palette::Rgb& x) { return view::rgbaF(x.r, x.g, x.b, x.a); };
    panel = c(theme_colors::WithAlpha(t.panel, 250.f / 255.f));
    viewportBg = view::rgbaF(std::max(0.f, t.panel.r - 0.045f), std::max(0.f, t.panel.g - 0.045f), std::max(0.f, t.panel.b - 0.045f), 1.f);
    border = c(t.hairline);
    button = c(t.btn);
    buttonHover = c(t.btnHover);
    buttonOn = c(t.toggleOn);   // Q-198: ligado = degrau de superficie (o destaque fica para texto/filete)
    text = c(t.text);
    textDim = c(t.textDim);
    accent = c(t.accent);
    frame = window_palette::Standard();
  }

private:
  unsigned long long sig_ = 0;
  bool valid_ = false;
};

// Membros do quadro de uma janela. begin() limpa tudo e deixa a lista pronta (paint = 1, dono definido).
struct PanelFrame {
  std::vector<ToolEngine::SpriteUi::Rendering::ClipRectGPU> clips;   // 0 = janela (ou moldura inteira), 1 = corpo
  view::PaintList list;
  view::ShapeList chrome;
  UiColors colors;

  // `frameRect` != nullptr quando ha moldura: o recorte 0 passa a cobrir a moldura inteira (o cabecalho tambem aparece).
  template <class Box>
  void begin(const Box& rect, const Box& body, const ToolEngine::SpriteUi::Rect* frameRect, ToolEngine::SpriteUi::UIHandle owner) {
    clips.clear();
    clips.push_back({rect.x, rect.y, rect.x + rect.w, rect.y + rect.h});
    clips.push_back({body.x, body.y, body.x + body.w, body.y + body.h});
    if (frameRect) {
      clips[0] = {frameRect->position.x, frameRect->position.y, frameRect->position.x + frameRect->size.x,
                  frameRect->position.y + frameRect->size.y};
    }
    list.items.clear();
    list.runs.clear();
    list.paint = 1;
    list.owner = owner;
    chrome.clear();
  }
};

}  // namespace editor::panel_frame
