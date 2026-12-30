#pragma once

// Barra de status feita com SpriteUI.
// Os textos vem do statusbar_model.hpp. A faixa fica no pe da janela, no mesmo renderer.
// Sem interacao: so mostra os textos. Remonta o conteudo so quando o modelo muda ou a largura da janela muda.

#include "sui_panel.hpp"
#include "statusbar_model.hpp"
#include "theme_colors.hpp"
#include "ui_style.hpp"
#include "SpriteUi/Core/ThemeTokens.hpp"

#include <cstdint>
#include <vector>

namespace editor::statusbar {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace ST = ToolEngine::SpriteUi::Text;

class StatusBarPanel {
 public:
  StatusBarPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : canvas_{text}, sdl_{sdl} {}

  // Monta os itens da faixa (sem SDL), usado por draw() e por testes de layout.
  [[nodiscard]] std::vector<SR::UIRenderItem> buildItems(const Info& info, Translate tr, double nowSec, float windowW, float windowH,
                                                         float barHeight) {
    theme_ = sui::Theme{};   // cores da paleta em uso (Configuracoes > Appearance)
    const unsigned long long sig = theme_colors::Signature();   // tema novo: refaz as cores do desenho em cache
    if (model_.refresh(nowSec, info, tr) || windowW != builtWidth_ || barHeight != builtHeight_ || sig != themeSig_) {
      themeSig_ = sig;
      rebuild(windowW, barHeight);
    }
    const sui::Box bar{0.f, windowH - barHeight, windowW, barHeight};
    std::vector<SR::UIRenderItem> items;
    const sui::SU::UIHandle owner = sui::handleFor(0);
    std::uint64_t paint = 1;
    items.push_back(sui::Canvas::solidItem(bar.x, bar.y, bar.w, bar.h, theme_.panel, 0.f, owner, 0u, paint++));
    canvas_.appendItems(items, bar.x, bar.y, 0.f, bar.y, bar.y + bar.h, owner, 0u, paint);
    return items;
  }

  // Desenha a faixa de `barHeight` px no pe de uma janela `windowW` x `windowH`. Retorna false so em falha do SDL.
  bool draw(SDL_Renderer* renderer, const Info& info, Translate tr, double nowSec, float windowW, float windowH, float barHeight) {
    const sui::Box bar{0.f, windowH - barHeight, windowW, barHeight};
    std::vector<SR::UIRenderItem> items = buildItems(info, tr, nowSec, windowW, windowH, barHeight);
    const std::vector<SR::ClipRectGPU> clips{{bar.x, bar.y, bar.x + bar.w, bar.y + bar.h}};
    packet_ = extractor_.Build(++frameId_, items, nullptr, clips);
    if (!SR::IsFramePacketValid(packet_)) return true;
    return sdl_.draw(renderer, packet_);
  }

 private:
  // Monta os textos em coordenadas locais da faixa: segmentos da esquerda, idioma a direita.
  void rebuild(float windowW, float barHeight) {
    canvas_.clear();
    builtWidth_ = windowW;
    builtHeight_ = barHeight;
    const float fontSize = kFontSize;
    const float textY = (barHeight - canvas_.lineHeight(fontSize)) * 0.5f;
    const theme_colors::Colors tc = theme_colors::Active();
    const SU::Vec4 hairline = sui::PaletteColor(tc.hairline);
    canvas_.addSolid(0.f, 0.f, windowW, 1.f, hairline, 0.2f);   // filete de cima: separa a barra do dock
    float x = kPad;
    // Idioma fica a direita (linha 88). Limita cada segmento ao espaco antes dele, senao um segmento longo o cobre.
    const float langW = canvas_.layout(model_.language(), fontSize).size.x;
    const float rightLimit = windowW - kPad - langW - kSeparatorPad;
    bool first = true;
    for (const Segment& segment : model_.segments()) {
      if (!first) {
        x += kSeparatorPad;
        canvas_.addSolid(x, kSeparatorInset, 1.f, barHeight - 2.f * kSeparatorInset, hairline, 0.2f);
        x += 1.f + kSeparatorPad;
      }
      first = false;
      if (segment.dot != Dot::None) {   // bolinha viva (FPS): cor do semaforo do tema
        const palette::Rgb& c = segment.dot == Dot::Good ? tc.good : segment.dot == Dot::Warn ? tc.warn : tc.bad;
        const float dotRadius = SU::ConcentricRadius(tokens_.radiusSm, 0.f);
        canvas_.addSolid(x, (barHeight - kDotSize) * 0.5f, kDotSize, kDotSize, sui::PaletteColor(c), 0.3f, dotRadius);
        x += kDotSize + kDotGap;
        // Slot de largura fixa (o maior valor esperado): o texto seguinte nao treme quando o FPS muda de digitos.
        const float slot = canvas_.layout("888 FPS", fontSize).size.x;
        const float w = canvas_.addText(x, textY, segment.text, fontSize, colorOf(segment.tone), std::max(0.f, rightLimit - x));
        x += std::max(w, slot);
        continue;
      }
      x += canvas_.addText(x, textY, segment.text, fontSize, colorOf(segment.tone), std::max(0.f, rightLimit - x));
      if (segment.progress >= 0.f) {   // barra de progresso (shaders): trilho + preenchimento
        const float by = (barHeight - kBarH) * 0.5f;
        const float barRadius = SU::ConcentricRadius(tokens_.radiusSm, 1.f);
        x += kDotGap;
        canvas_.addSolid(x, by, kBarW, kBarH, hairline, 0.2f, barRadius);
        canvas_.addSolid(x, by, std::max(kBarH, kBarW * segment.progress), kBarH, sui::PaletteColor(tc.good), 0.3f, barRadius);
        x += kBarW;
      }
    }
    canvas_.addText(windowW - kPad, textY, model_.language(), fontSize, theme_.textDim, windowW * 0.25f, true);
  }

  [[nodiscard]] const SU::Vec4& colorOf(Tone tone) const {
    switch (tone) {
      case Tone::Error: return theme_.error;
      case Tone::Dim: return theme_.textDim;
      case Tone::Normal: break;
    }
    return theme_.text;
  }

  static constexpr float kFontSize = ui_type::kBody;
  static constexpr float kPad = 12.f;
  static constexpr float kDotSize = 8.f;   // bolinha de estado do FPS
  static constexpr float kDotGap = 8.f;
  static constexpr float kBarW = 80.f;   // barra de progresso de shaders
  static constexpr float kBarH = 6.f;
  static constexpr float kSeparatorPad = 8.f;   // grid 8pt antes e depois do filete de 1 px
  static constexpr float kSeparatorInset = 4.f;

  sui::Canvas canvas_;
  sui::SpriteUiSdlRenderer& sdl_;
  SU::ThemeTokens tokens_ = SU::ThemeTokens::Dark();
  sui::Theme theme_;
  StatusBarModel model_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;
  unsigned long long themeSig_ = 0;
  float builtWidth_ = -1.f;
  float builtHeight_ = -1.f;
};

}  // namespace editor::statusbar
