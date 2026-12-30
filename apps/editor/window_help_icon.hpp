#pragma once

// Icone "?" da moldura (SpriteUI): um circulo com o simbolo ao lado do nome da janela. O circulo e um painel com
// cantos no raio da metade do lado, entao vira redondo. A geometria (onde fica e o que o clique faz) esta em
// window_frame.hpp; aqui so o desenho, para o painel de cada janela chamar com as suas cores e a sua ordem de z.
// Clique: window_frame::Event::Help, que o painel transforma no pedido de abrir a Help na secao da janela.
//
// Q-198: o circulo e neutro (theme_colors helpBubble); o destaque do tema so aparece com o mouse em cima, na
// mesma transicao de hover do resto da interface. BubbleRgb/Bubble leem o mouse do SDL, entao nenhuma janela
// precisa guardar a posicao do ponteiro so para isso.

#include "SpriteUi/Elements/Panel.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Text/TextLayout.hpp"

#include "sui_panel.hpp"
#include "theme_colors.hpp"
#include "ui_anim_color.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace editor::window_help_icon {

namespace SU = ToolEngine::SpriteUi;
namespace El = ToolEngine::SpriteUi::Elements;
namespace ST = ToolEngine::SpriteUi::Text;

// Cor do circulo (sRGB): neutra, indo ao destaque conforme o hover.
inline palette::Rgb BubbleRgb(const SU::Rect& box) {
  float mx = -1e9f, my = -1e9f;
  SDL_GetMouseState(&mx, &my);
  const bool hot = mx >= box.position.x && my >= box.position.y && mx < box.position.x + box.size.x && my < box.position.y + box.size.y;
  const theme_colors::Colors c = theme_colors::Active();
  const float k = uianim::level(uianim::keyXY(uianim::kHelpBubble, box.position.x, box.position.y), hot);
  return k > 0.f ? uianim::mix(c.helpBubble, c.accent, k) : c.helpBubble;
}
inline SU::Vec4 Bubble(const SU::Rect& box) { return sui::PaletteColor(BubbleRgb(box)); }

// Itens do circulo. paint e o contador de ordem de pintura do quadro (igual aos outros builders).
inline std::vector<SU::Rendering::UIRenderItem> BuildCircleItems(SU::UIHandle owner, SU::Rect box, SU::Vec4 background, float z,
                                                                 std::uint64_t& paint) {
  El::PanelStyle style;
  style.cornerRadius = 0.5f * box.size.y;   // metade do lado: circulo
  style.background = background;
  style.border = background;
  style.borderWidth = 0.f;
  El::Panel circle;
  circle.border = box;
  std::vector<SU::Rendering::UIRenderItem> items = El::BuildPanelItems(circle, style, z, paint);
  paint += items.size() + 1;
  for (SU::Rendering::UIRenderItem& item : items) item.handle = owner;
  return items;
}

// Caixa real da tinta dos glifos (uniao de GlyphQuad::bounds) para centrar opticamente o "?".
inline SU::Rect InkBounds(const ST::TextLayoutResult& layout) noexcept {
  if (layout.quads.empty()) return {};
  float minX = layout.quads[0].bounds.position.x;
  float minY = layout.quads[0].bounds.position.y;
  float maxX = minX + layout.quads[0].bounds.size.x;
  float maxY = minY + layout.quads[0].bounds.size.y;
  for (std::size_t i = 1; i < layout.quads.size(); ++i) {
    const SU::Rect& b = layout.quads[i].bounds;
    minX = std::min(minX, b.position.x);
    minY = std::min(minY, b.position.y);
    maxX = std::max(maxX, b.position.x + b.size.x);
    maxY = std::max(maxY, b.position.y + b.size.y);
  }
  return {{minX, minY}, {std::max(0.f, maxX - minX), std::max(0.f, maxY - minY)}};
}

// Origem do layout para centrar a tinta do "?" dentro do disco `box`.
inline SU::Vec2 GlyphOrigin(const SU::Rect& box, const ST::TextLayoutResult& layout) noexcept {
  const SU::Rect ink = InkBounds(layout);
  if (ink.size.x <= 0.f && ink.size.y <= 0.f) {
    return {box.position.x + (box.size.x - layout.size.x) * 0.5f,
            box.position.y + (box.size.y - layout.lineHeight) * 0.5f};
  }
  return {box.position.x + (box.size.x - ink.size.x) * 0.5f - ink.position.x,
          box.position.y + (box.size.y - ink.size.y) * 0.5f - ink.position.y};
}

}  // namespace editor::window_help_icon
