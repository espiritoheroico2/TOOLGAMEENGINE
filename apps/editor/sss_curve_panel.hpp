#pragma once
// Janela do Subsurface Prismatic em SpriteUI: curva de tres tons (sombra em t=0, neutro em t=0.5, highlight em t=1).
// Dados e regras: sss_prismatic.hpp. A janela so le e altera a curva recebida por referencia.
//
// Layout do corpo (coordenadas locais):
//   - barra: Enabled (liga/desliga o efeito), Reset (valores padrao) e o estado;
//   - esquerda: cor de cada tom (R, G, B em 0..1);
//   - centro: grafico da curva (x = luz 0..1, y = brilho do tom) com as tres alcas arrastaveis verticalmente
//     (arrastar muda o brilho do tom e mantem a matiz), faixa de cores da curva e a previa do terminador;
//   - direita: wrap (quanto a luz passa do terminador) e strength (0 = difuso comum, 1 = so a curva).
//
// Campos numericos: clique para editar, Enter aplica (valor cortado na faixa 0..1). Esc cancela.

#include "framed_window.hpp"
#include "i18n.hpp"
#include "panel_common.hpp"
#include "pointer_capture.hpp"
#include "sss_prismatic.hpp"
#include "sui_panel.hpp"
#include "spriteui_host.hpp"
#include "text_atlas_set.hpp"
#include "ui_style.hpp"

#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/RenderFlags.hpp"
#include "SpriteUi/Rendering/SpriteInstanceGPU.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace editor {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace ss = editor::sss;

class SssCurvePanel {
public:
  SssCurvePanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl, ss::Curve& curve)
      : chrome_{text, sdl}, canvas_{text}, graphCanvas_{text}, sdl_{sdl}, curve_{curve} {}

  framed::Chrome& chrome() { return chrome_; }

  // Eventos do SDL. True quando a janela usou o evento.
  bool handleEvent(const SDL_Event& e) {
    if (chrome_.handleEvent(e)) return true;
    if (!chrome_.visible()) return false;
    switch (e.type) {
      case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (e.button.button != SDL_BUTTON_LEFT) return false;
        const float x = e.button.x - body_.x, y = e.button.y - body_.y;
        if (!body_.contains(x, y)) {
          releaseKeyboard();
          return false;
        }
        keyboardOwned_ = true;
        pointerDown(x, y);
        capture_.down();
        return true;
      }
      case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (e.button.button != SDL_BUTTON_LEFT) return false;
        if (!capture_.up()) return false;
        drag_ = -1;
        return true;
      }
      case SDL_EVENT_MOUSE_MOTION: {
        const float x = e.motion.x - body_.x, y = e.motion.y - body_.y;
        lastX_ = x;
        lastY_ = y;
        if (capture_.move((e.motion.state & SDL_BUTTON_LMASK) != 0)) {
          drag_ = -1;
          return true;
        }
        if (!capture_.active() || drag_ < 0) return false;
        dragHandle(y);
        return true;
      }
      case SDL_EVENT_TEXT_INPUT:
        if (!keyboardOwned_ || focus_.empty() || !e.text.text) return false;
        buffer_ += e.text.text;
        return true;
      case SDL_EVENT_KEY_DOWN:
        return keyboardOwned_ && keyDown(e.key.key);
      default:
        return false;
    }
  }

  // Clique em outra janela (ou fora daqui): solta o teclado e aplica o campo em edicao.
  void releaseKeyboard() {
    commitFocus();
    keyboardOwned_ = false;
  }

  // Desenha a janela. Fica escondida (sem moldura) quando `visible` e falso.
  bool draw(SDL_Renderer* renderer, float winW, float winH, bool visible) {
    if (!visible) {
      chrome_.hide();
      return true;
    }
    const sui::Box body = chrome_.prepare(winW, winH, kWindowW, kWindowH);
    if (body.w <= 0.f || body.h <= 0.f) return true;
    body_ = body;
    if (SDL_Window* win = renderer ? sui::UiWindowOf(renderer) : nullptr; win && (!focus_.empty()) != textInputOn_) {
      if (!focus_.empty()) SDL_StartTextInput(win);
      else SDL_StopTextInput(win);
      textInputOn_ = !focus_.empty();
    }
    if (!chrome_.draw(renderer, editor::T("Subsurface Prismatic"))) return false;

    theme_ = sui::Theme{};
    hits_.clear();
    canvas_.clear();
    graphCanvas_.clear();
    const float scale = editor::ui_style::textScale();
    canvas_.setFontScale(scale);
    graphCanvas_.setFontScale(scale);
    layout(body);

    const SU::UIHandle owner = sui::handleFor(0);
    std::vector<SR::UIRenderItem> items;
    std::uint64_t paint = 1;
    const float bottom = body.y + body.h, top = body.y;
    items.push_back(sui::Canvas::solidItem(body.x, body.y, body.w, body.h, theme_.panel, 0.f, owner, kBodyClip, paint++));
    canvas_.appendItems(items, body.x, body.y, 0.f, top, bottom, owner, kBodyClip, paint);
    graphCanvas_.appendItems(items, body.x, body.y, 0.f, top, bottom, owner, kGraphClip, paint);

    packet_ = extractor_.Build(++frameId_, items, nullptr, clipsFor(body));
    if (!SR::IsFramePacketValid(packet_)) return true;
    return sdl_.draw(renderer, packet_);
  }

private:
  enum class Hit : std::uint8_t { Button, Field, Handle, Canvas };

  struct HitItem {
    sui::Box box;
    Hit kind = Hit::Canvas;
    std::string key;   // botao, campo ou "handle:<0..2>"
  };

  static constexpr float kWindowW = 860.f, kWindowH = 520.f;
  static constexpr float kToolbarH = 40.f, kLeftW = 200.f, kRightW = 220.f;
  static constexpr float kFontSize = 12.f, kLabelSize = 13.f, kHandle = 10.f;
  static constexpr std::size_t kBodyClip = 0, kGraphClip = 1;

  // Tons: 0 = sombra (t=0), 1 = neutro (t=0.5), 2 = highlight (t=1).
  ss::V3& tone(int i) { return i == 0 ? curve_.shadow : i == 1 ? curve_.neutral : curve_.highlight; }
  static float lum(const ss::V3& c) { return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z; }
  static float toneT(int i) { return i == 0 ? 0.f : i == 1 ? 0.5f : 1.f; }

  void layout(const sui::Box& body) {
    const float pad = 8.f;
    const float W = body.w, H = body.h;
    const SU::Vec4 text = theme_.text, dim = theme_.textDim;

    button(pad, pad, 110.f, 24.f, curve_.enabled ? editor::T("Enabled") : editor::T("Disabled"), "enabled");
    button(pad + 116.f, pad, 80.f, 24.f, editor::T("Reset"), "reset");
    canvas_.addText(pad, pad + 32.f, editor::T("Off = plain diffuse (albedo x N.L). On = albedo x tone curve."), kFontSize, dim, W - 2 * pad);

    // Esquerda: cores dos tons.
    const float lx = pad, rowTop = kToolbarH + 32.f;
    canvas_.addText(lx, rowTop, editor::T("Tones"), kLabelSize, text, kLeftW - pad);
    static const char* names[] = {"Shadow", "Neutral", "Highlight"};
    float y = rowTop + 24.f;
    for (int i = 0; i < 3; ++i) {
      canvas_.addText(lx, y, editor::T(names[i]), kFontSize, theme_.accent, kLeftW - pad);
      y += 16.f;
      const std::string base = std::string(1, "snh"[i]) + ".";   // s. = sombra, n. = neutro, h. = highlight
      numberCell(lx, y, 56.f, "R", base + "r");
      numberCell(lx + 62.f, y, 56.f, "G", base + "g");
      numberCell(lx + 124.f, y, 56.f, "B", base + "b");
      y += 34.f + 14.f;
    }

    // Centro: grafico e faixa de cores.
    graphBox_ = {kLeftW, kToolbarH + 32.f, std::max(10.f, W - kLeftW - kRightW), std::max(10.f, H - kToolbarH - 42.f - 110.f)};
    graphCanvas_.addSolid(graphBox_.x, graphBox_.y, graphBox_.w, graphBox_.h, theme_.surface, 0.1f, 0.f);
    drawGrid();
    drawCurve();
    drawHandles();
    const sui::Box strip{graphBox_.x, graphBox_.y + graphBox_.h + 12.f, graphBox_.w, 22.f};
    drawStrip(strip);
    stripBox_ = strip;

    // Previa do terminador: faixa de N.L de -1 a 1 sombreada pela curva (albedo branco).
    const sui::Box terminator{graphBox_.x, strip.y + strip.h + 18.f, graphBox_.w, 36.f};
    canvas_.addText(terminator.x, terminator.y - 16.f, editor::T("Terminator preview (N.L from -1 to 1)"), kFontSize, dim, terminator.w);
    drawTerminator(terminator);

    // Direita: wrap e strength.
    const float rx = W - kRightW + pad, rw = kRightW - 2 * pad;
    float py = rowTop;
    canvas_.addText(rx, py, editor::T("Blend"), kLabelSize, text, rw);
    py += 24.f;
    py = numberField(rx, py, rw, editor::T("wrap (0..1)"), "wrap");
    py = numberField(rx, py, rw, editor::T("strength (0..1)"), "strength");
    py += 8.f;
    canvas_.addParagraph(rx, py, editor::T("wrap: how far the light passes the terminator. strength: 0 = plain diffuse, 1 = tone curve only."), kFontSize, dim, rw);
  }

  // Campo numerico com rotulo (uma linha inteira). Devolve a linha de baixo.
  float numberField(float x, float y, float w, const std::string& label, const std::string& key) {
    numberCell(x, y, w, label, key);
    return y + 34.f;
  }

  // Caixa numerica: rotulo em cima, valor embaixo (editavel). Devolve a linha de baixo.
  float numberCell(float x, float y, float w, const std::string& label, const std::string& key) {
    canvas_.addText(x, y, label, kFontSize, theme_.textDim, w);
    const float fy = y + 14.f;
    const bool focused = focus_ == key;
    canvas_.addSolid(x, fy, w, 20.f, focused ? theme_.accent : theme_.surface, 0.3f, 4.f);
    const std::string shown = focused ? buffer_ + "|" : panel_common::numberText(read(key));
    canvas_.addText(x + 6.f, fy + 3.f, shown, kFontSize, theme_.text, w - 12.f);
    hits_.push_back({{x, fy, w, 20.f}, Hit::Field, key});
    return fy + 20.f;
  }

  void button(float x, float y, float w, float h, const std::string& label, const std::string& key) {
    const bool hot = mouseIn({x, y, w, h});
    canvas_.addSolid(x, y, w, h, hot ? theme_.accent : theme_.surface, 0.3f, 4.f);
    canvas_.addText(x + 6.f, y + (h - 14.f) * 0.5f, label, kFontSize, theme_.text, w - 12.f);
    hits_.push_back({{x, y, w, h}, Hit::Button, key});
  }

  void drawGrid() {
    const SU::Vec4 c = theme_.divider;
    const SU::Vec4 line{c.x * 0.45f, c.y * 0.45f, c.z * 0.45f, c.w * 0.45f};
    for (int i = 1; i < 4; ++i) {   // linhas de 25%, 50%, 75%
      const float fx = graphBox_.x + graphBox_.w * static_cast<float>(i) * 0.25f;
      const float fy = graphBox_.y + graphBox_.h * static_cast<float>(i) * 0.25f;
      graphCanvas_.addLine(fx, graphBox_.y, fx, graphBox_.y + graphBox_.h, 1.f, line, 0.12f);
      graphCanvas_.addLine(graphBox_.x, fy, graphBox_.x + graphBox_.w, fy, 1.f, line, 0.12f);
    }
  }

  // Margem interna do grafo: as alcas das pontas (t=0 e t=1, brilho 0 e 1) ficam inteiras dentro do recorte.
  float plotInset() const { return kHandle + 6.f; }

  // Ponto do grafo para (t, brilho): t no eixo x, brilho (0..1) de baixo para cima, dentro da margem interna.
  SU::Vec2 point(float t, float brightness) const {
    const float m = plotInset();
    const float w = std::max(1.f, graphBox_.w - 2.f * m), h = std::max(1.f, graphBox_.h - 2.f * m);
    return {graphBox_.x + m + t * w, graphBox_.y + m + (1.f - std::clamp(brightness, 0.f, 1.f)) * h};
  }

  // Curva: amostra toneAt() em 64 pontos e liga com segmentos; a cor do traco e a do tom no ponto.
  void drawCurve() {
    constexpr int kSteps = 64;
    SU::Vec2 prev{};
    for (int s = 0; s <= kSteps; ++s) {
      const float t = static_cast<float>(s) / static_cast<float>(kSteps);
      const ss::V3 c = ss::toneAt(curve_, t);
      const SU::Vec2 p = point(t, lum(c));
      if (s > 0) graphCanvas_.addLine(prev.x, prev.y, p.x, p.y, 2.f, theme_.accent, 0.15f);
      prev = p;
    }
  }

  // Alcas dos tres tons: quadrado com a cor do tom; arrastar (vertical) muda o brilho.
  void drawHandles() {
    for (int i = 0; i < 3; ++i) {
      const SU::Vec2 p = point(toneT(i), lum(tone(i)));
      const SU::Vec4 col{tone(i).x, tone(i).y, tone(i).z, 1.f};
      graphCanvas_.addSolid(p.x - kHandle, p.y - kHandle, kHandle * 2.f, kHandle * 2.f, theme_.text, 0.3f, 3.f);
      graphCanvas_.addSolid(p.x - kHandle + 2.f, p.y - kHandle + 2.f, kHandle * 2.f - 4.f, kHandle * 2.f - 4.f, col, 0.31f, 2.f);
      hits_.push_back({{p.x - kHandle - 4.f, p.y - kHandle - 4.f, kHandle * 2.f + 8.f, kHandle * 2.f + 8.f}, Hit::Handle, "handle:" + std::to_string(i)});
    }
  }

  // Faixa de cores: toneAt() de 0 a 1 em 64 quadrados (mostra a transicao sombra -> neutro -> highlight).
  // Fica fora do grafo, entao e desenhada no canvas do corpo (recorte do corpo, nao o do grafo).
  void drawStrip(const sui::Box& b) {
    constexpr int kCells = 64;
    const float cw = b.w / static_cast<float>(kCells);
    for (int i = 0; i < kCells; ++i) {
      const ss::V3 c = ss::toneAt(curve_, (static_cast<float>(i) + 0.5f) / static_cast<float>(kCells));
      canvas_.addSolid(b.x + static_cast<float>(i) * cw, b.y, cw + 0.5f, b.h, SU::Vec4{c.x, c.y, c.z, 1.f}, 0.2f, 0.f);
    }
  }

  // Previa: N.L de -1 a 1 sombreado pela curva com albedo branco (o terminador aparece onde a cor muda de tom).
  // Tambem fica fora do grafo, entao usa o canvas do corpo.
  void drawTerminator(const sui::Box& b) {
    constexpr int kCells = 64;
    const float cw = b.w / static_cast<float>(kCells);
    for (int i = 0; i < kCells; ++i) {
      const float ndotl = -1.f + 2.f * (static_cast<float>(i) + 0.5f) / static_cast<float>(kCells);
      const ss::V3 c = ss::shade(curve_, ss::V3{1.f, 1.f, 1.f}, ndotl);
      canvas_.addSolid(b.x + static_cast<float>(i) * cw, b.y, cw + 0.5f, b.h, SU::Vec4{std::clamp(c.x, 0.f, 1.f), std::clamp(c.y, 0.f, 1.f), std::clamp(c.z, 0.f, 1.f), 1.f}, 0.2f, 0.f);
    }
  }

  // ---- Valores ligados aos campos -----------------------------------------------------------------------
  // Chaves: "s.r", "n.g", "h.b" (tom: s = sombra, n = neutro, h = highlight), "wrap", "strength".
  float* slot(const std::string& key) {
    if (key == "wrap") return &curve_.wrap;
    if (key == "strength") return &curve_.strength;
    if (key.size() == 3 && key[1] == '.') {
      ss::V3* c = nullptr;
      if (key[0] == 's') c = &curve_.shadow;
      else if (key[0] == 'n') c = &curve_.neutral;
      else if (key[0] == 'h') c = &curve_.highlight;
      if (!c) return nullptr;
      return key[2] == 'r' ? &c->x : key[2] == 'g' ? &c->y : &c->z;
    }
    return nullptr;
  }
  float read(const std::string& key) {
    const float* p = slot(key);
    return p ? *p : 0.f;
  }

  // Alca de brilho: arrastar muda a luz do tom (mantem a matiz; tom preto vira cinza).
  // Usa a mesma margem de point(), para que o brilho lido na tela bata com a alca.
  void dragHandle(float y) {
    const float m = plotInset();
    const float h = std::max(1.f, graphBox_.h - 2.f * m);
    const float brightness = 1.f - std::clamp((y - graphBox_.y - m) / h, 0.f, 1.f);
    ss::V3& c = tone(drag_);
    const float old = lum(c);
    if (old > 1e-4f) {
      const float k = brightness / old;
      c.x = std::clamp(c.x * k, 0.f, 1.f);
      c.y = std::clamp(c.y * k, 0.f, 1.f);
      c.z = std::clamp(c.z * k, 0.f, 1.f);
    } else {
      c.x = c.y = c.z = brightness;
    }
  }

  // ---- Eventos -----------------------------------------------------------------------------------------
  void pointerDown(float x, float y) {
    const HitItem* hit = topHit(x, y, {Hit::Button, Hit::Field, Hit::Handle, Hit::Canvas});
    if (!hit) {
      commitFocus();
      return;
    }
    switch (hit->kind) {
      case Hit::Button:
        commitFocus();
        if (hit->key == "enabled") curve_.enabled = !curve_.enabled;
        else if (hit->key == "reset") curve_ = ss::Curve{};
        break;
      case Hit::Field:
        commitFocus();
        focus_ = hit->key;
        buffer_ = panel_common::numberText(read(hit->key));
        break;
      case Hit::Handle:
        commitFocus();
        drag_ = std::atoi(hit->key.c_str() + 7);
        dragHandle(y);
        break;
      default:
        commitFocus();
        break;
    }
  }

  // Aplica o texto digitado e sai do foco. Cores e valores ficam entre 0 e 1.
  void commitFocus() {
    if (focus_.empty()) return;
    if (float* p = slot(focus_)) {
      *p = std::clamp(static_cast<float>(std::strtod(buffer_.c_str(), nullptr)), 0.f, 1.f);
    }
    focus_.clear();
    buffer_.clear();
  }

  bool keyDown(SDL_Keycode key) {
    if (!focus_.empty()) {
      if (key == SDLK_BACKSPACE) {
        panel_common::popUtf8(buffer_);
        return true;
      }
      if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        commitFocus();
        return true;
      }
      if (key == SDLK_ESCAPE) {
        focus_.clear();
        buffer_.clear();
        return true;
      }
      return true;
    }
    return false;
  }

  const HitItem* topHit(float x, float y, std::initializer_list<Hit> kinds) const {
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
      if (!it->box.contains(x, y)) continue;
      for (Hit k : kinds)
        if (it->kind == k) return &*it;
    }
    return nullptr;
  }
  bool mouseIn(const sui::Box& b) const { return b.contains(lastX_, lastY_); }

  std::vector<SR::ClipRectGPU> clipsFor(const sui::Box& body) const {
    return {{body.x, body.y, body.x + body.w, body.y + body.h},
            {graphBox_.x + body.x, graphBox_.y + body.y, graphBox_.x + body.x + graphBox_.w, graphBox_.y + body.y + graphBox_.h}};
  }

  framed::Chrome chrome_;
  sui::Canvas canvas_;        // painel (barra, tons, parametros): recorte do corpo
  sui::Canvas graphCanvas_;   // grafo, faixa e previa: recorte da area do grafo
  sui::Theme theme_{};
  sui::SpriteUiSdlRenderer& sdl_;
  ss::Curve& curve_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;

  sui::Box body_{};
  sui::Box graphBox_{};
  sui::Box stripBox_{};
  std::vector<HitItem> hits_;
  pointer_capture::PointerCapture capture_;
  int drag_ = -1;   // tom sendo arrastado (0..2), ou -1
  float lastX_ = -1.f, lastY_ = -1.f;
  bool textInputOn_ = false;
  bool keyboardOwned_ = false;
  std::string focus_;   // chave do campo em edicao ("" = nenhum)
  std::string buffer_;
};

}  // namespace editor
