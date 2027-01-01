#pragma once

// Elementos de jogo do Canvas em cima da SpriteUI: estilos prontos (ControlSkin), reticula e controles de toque.
// O desenho e as contas sao da biblioteca; aqui fica so a ponte com o elemento do Canvas. Sem Editor, para testar.

#include "canvas_model.hpp"
#include "canvas_paint.hpp"
#include "game_pointers.hpp"
#include "SpriteUi/Elements/TouchControls.hpp"
#include "SpriteUi/Widgets/ControlSkin.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace editor::canvas_hud {

namespace SE = ToolEngine::SpriteUi::Elements;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace SW = ToolEngine::SpriteUi::Widgets;
using Rect = ToolEngine::SpriteUi::Rect;

inline Rect rectOf(view::Pixel a, view::Pixel b) { return {{a.x, a.y}, {b.x - a.x, b.y - a.y}}; }
inline bool isPad(int kind) { return kind == static_cast<int>(UiKind::Stick) || kind == static_cast<int>(UiKind::DPad); }
inline bool isTouch(int kind) { return isPad(kind) || kind == static_cast<int>(UiKind::TouchButton); }
// Tipos que aceitam um estilo pronto no lugar do desenho classico.
inline bool acceptsSkin(int kind) {
  const auto k = static_cast<UiKind>(kind);
  return k == UiKind::Button || k == UiKind::Panel || k == UiKind::Bar || k == UiKind::Window || k == UiKind::Menu;
}

struct Look {
  float k = 1.f;           // pixels de tela por pixel de projeto
  float font = 16.f;
  float time = 0.f;
  bool hover = false, down = false;
  view::Color color = 0xFFFFFFFFu;   // cor do elemento, com a animacao aplicada
};

// Fundo no estilo do elemento. `skin` 0 = classico (quem chama desenha como sempre).
inline SW::SkinText drawSkin(view::ShapeList& out, const UiElem& it, view::Pixel a, view::Pixel b, const Look& look) {
  SR::ShapeList shapes;
  const auto state = look.down ? SW::SkinState::Pressed : look.hover ? SW::SkinState::Hover : SW::SkinState::Normal;
  const auto text = SW::DrawControlSkin(shapes, static_cast<SW::ControlSkin>(std::max(0, it.skin - 1)), rectOf(a, b),
                                        {.accent = look.color, .radius = it.radius, .scale = look.k, .state = state, .time = look.time});
  out.append(shapes);
  return text;
}

// Window e Menu no estilo escolhido: a janela ganha o fundo, o menu ganha um botao por linha.
inline void drawSkinnedWindow(view::ShapeList& out, const UiElem& it, view::Pixel a, view::Pixel b, const Look& look, const std::string& title) {
  const auto t = drawSkin(out, it, a, b, look);
  const float bar = std::min(look.font * 2.f, (b.y - a.y) * 0.5f);
  out.rectFilled({a.x + look.font * 0.5f, a.y + bar}, {b.x - look.font * 0.5f, a.y + bar + std::max(1.f, look.k)}, (t.color & 0x00FFFFFFu) | 0x50000000u);
  if (!title.empty()) out.textAligned({a.x + look.font * 0.7f, a.y + bar * 0.5f}, title, look.font, t.color, 0.f, 0.5f, b.x - a.x - look.font * 1.4f, 0.f);
}

template <class EntryList>
inline void drawSkinnedMenu(view::ShapeList& out, const UiElem& it, view::Pixel a, view::Pixel b, const Look& look, const EntryList& entries, int count) {
  const int n = std::max(1, count);
  const float gap = 6.f * look.k, h = std::max(1.f, ((b.y - a.y) - gap * static_cast<float>(n - 1)) / static_cast<float>(n));
  for (int i = 0; i < n; ++i) {
    const float y = a.y + (h + gap) * static_cast<float>(i);
    const auto t = drawSkin(out, it, {a.x, y}, {b.x, y + h}, look);
    if (i < count) out.textAligned({(a.x + b.x) * 0.5f + t.offset.x, y + h * 0.5f + t.offset.y}, entries[i], look.font, t.color, 0.5f, 0.5f, b.x - a.x, 0.f);
  }
}

// Barra no estilo: trilho escuro e a parte cheia desenhada pelo estilo, recortada na altura do trilho.
inline void drawSkinnedBar(view::ShapeList& out, const UiElem& it, view::Pixel a, view::Pixel b, const Look& look, float fraction) {
  const float radius = canvas_paint::clampRadius(it.radius * look.k, b.x - a.x, b.y - a.y);
  out.panel(a, b, radius, view::Rgba(12, 13, 18, 200), view::Rgba(255, 255, 255, 60), std::max(1.f, look.k));
  const float w = (b.x - a.x) * std::clamp(fraction, 0.f, 1.f);
  if (w >= 1.f) (void)drawSkin(out, it, a, {a.x + w, b.y}, look);
}

// Reticula no centro da caixa do elemento. A abertura vem do estado guardado no elemento (stepReticle).
inline void drawReticle(view::ShapeList& out, const UiElem& it, view::Pixel a, view::Pixel b, float k) {
  SR::ShapeList shapes;
  SE::DrawReticle(shapes, it.reticle, {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f}, k * it.scale);
  out.append(shapes);
}

// Alavanca, direcional e botao redondo. `pad` = dedo em cima agora, ou nullptr.
inline void drawTouch(view::ShapeList& out, const UiElem& it, view::Pixel a, view::Pixel b, const Look& look, const game_pointers::PadHold* pad,
                      const std::string& label) {
  SR::ShapeList shapes;
  const SE::TouchLook touch{look.color | 0xFF000000u, static_cast<float>(look.color >> 24) / 255.f, look.k};
  const Rect box = rectOf(a, b);
  const auto kind = static_cast<UiKind>(it.kind);
  if (kind == UiKind::Stick) {
    const float r = 0.5f * std::min(box.size.x, box.size.y);
    SE::DrawStick(shapes, box, pad ? ToolEngine::SpriteUi::Vec2{pad->knobX * r, pad->knobY * r} : ToolEngine::SpriteUi::Vec2{}, pad != nullptr, touch);
  } else if (kind == UiKind::DPad) {
    SE::DrawPad(shapes, box, pad ? pad->bits : static_cast<std::uint8_t>(SE::PadNone), touch);
  } else {
    SE::DrawTouchButton(shapes, box, label, look.down, touch);
  }
  out.append(shapes);
}

// Um passo da reticula: a abertura segue a velocidade da camera do jogador. `it.maxValue` = velocidade (m/s) da
// abertura inteira; subir ou cair a mais de 1,5 m/s conta como estar no ar. O primeiro passo so guarda a posicao.
inline void stepReticle(UiElem& it, const float camera[3], bool aiming, float dt) {
  if (!(dt > 0.f)) return;
  SE::ReticleMotion m{0.f, false, aiming || it.reticleAim};
  if (it.reticleSeen) {
    const float vx = (camera[0] - it.reticleLast[0]) / dt, vy = (camera[1] - it.reticleLast[1]) / dt, vz = (camera[2] - it.reticleLast[2]) / dt;
    const float flat = std::sqrt(vx * vx + vz * vz);
    if (flat < 200.f) {    // salto de posicao (renascer, trocar de lugar) nao e corrida
      m.speed = flat / std::max(0.1f, it.maxValue);
      m.airborne = std::fabs(vy) > 1.5f;
    }
  }
  std::copy(camera, camera + 3, it.reticleLast);
  it.reticleSeen = true;
  SE::StepReticle(it.reticle, m, dt);
}

}  // namespace editor::canvas_hud
