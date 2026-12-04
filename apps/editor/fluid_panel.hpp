#pragma once
// Janela do Fluid Mechanics em SpriteUI: lista de emissores, parametros do fluido (SPH) e visao de cima das particulas.
// Dados e regras: fluid_mechanics.hpp. A janela so le e altera o fluido recebido por referencia.
//
// Layout do corpo (coordenadas locais):
//   - barra: Play/Pause, Step (1/60 s), Reset, + Emitter e o contador de particulas vivas;
//   - esquerda: emissores (ligar/desligar, remover, taxa, vida, velocidade, espalhamento, posicao) com rolagem;
//   - centro: visao de cima (XZ) da caixa de colisao e das particulas (cor pela velocidade);
//   - direita: parametros do fluido (raio, rigidez, viscosidade, gravidade, quique, capacidade).
//
// Campos numericos: clique para editar, Enter aplica (valor limitado a faixa do parametro). Esc cancela.
// A simulacao so anda quando Play esta ligado; tick(dt) e chamado pelo loop do editor a cada quadro.

#include "fluid_mechanics.hpp"
#include "framed_window.hpp"
#include "i18n.hpp"
#include "panel_common.hpp"
#include "pointer_capture.hpp"
#include "sui_panel.hpp"
#include "spriteui_host.hpp"
#include "text_atlas_set.hpp"
#include "ui_style.hpp"

#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/RenderFlags.hpp"
#include "SpriteUi/Rendering/SpriteInstanceGPU.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace editor {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace fl = editor::fluid;

class FluidPanel {
public:
  FluidPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl, fl::Sim& sim)
      : chrome_{text, sdl}, canvas_{text}, viewCanvas_{text}, sdl_{sdl}, sim_{sim} {}

  framed::Chrome& chrome() { return chrome_; }
  bool running() const { return running_; }

  // Avanca a simulacao quando Play esta ligado. Chamado uma vez por quadro do editor.
  void tick(float dt) {
    if (running_) sim_.step(dt);
  }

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
        return true;
      }
      case SDL_EVENT_MOUSE_WHEEL: {   // rolagem da lista de emissores quando o mouse esta sobre ela
        if (lastX_ < 0.f || lastX_ > kLeftW || lastY_ < 0.f || lastY_ > body_.h) return false;   // so sobre a lista da esquerda
        emitterScroll_ = std::max(0, emitterScroll_ - static_cast<int>(e.wheel.y));
        return true;
      }
      case SDL_EVENT_MOUSE_MOTION:
        lastX_ = e.motion.x - body_.x;
        lastY_ = e.motion.y - body_.y;
        return false;
      case SDL_EVENT_TEXT_INPUT:
        if (!keyboardOwned_ || focus_ == Focus::None || !e.text.text) return false;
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
    if (SDL_Window* win = renderer ? sui::UiWindowOf(renderer) : nullptr; win && (focus_ != Focus::None) != textInputOn_) {
      if (focus_ != Focus::None) SDL_StartTextInput(win);
      else SDL_StopTextInput(win);
      textInputOn_ = focus_ != Focus::None;
    }
    if (!chrome_.draw(renderer, editor::T("Fluid Mechanics"))) return false;

    theme_ = sui::Theme{};
    hits_.clear();
    canvas_.clear();
    viewCanvas_.clear();
    const float scale = editor::ui_style::textScale();
    canvas_.setFontScale(scale);
    viewCanvas_.setFontScale(scale);
    layout(body);

    const SU::UIHandle owner = sui::handleFor(0);
    std::vector<SR::UIRenderItem> items;
    std::uint64_t paint = 1;
    const float bottom = body.y + body.h, top = body.y;
    items.push_back(sui::Canvas::solidItem(body.x, body.y, body.w, body.h, theme_.panel, 0.f, owner, kBodyClip, paint++));
    canvas_.appendItems(items, body.x, body.y, 0.f, top, bottom, owner, kBodyClip, paint);
    viewCanvas_.appendItems(items, body.x, body.y, 0.f, top, bottom, owner, kViewClip, paint);

    packet_ = extractor_.Build(++frameId_, items, nullptr, clipsFor(body));
    if (!SR::IsFramePacketValid(packet_)) return true;
    return sdl_.draw(renderer, packet_);
  }

private:
  enum class Focus : std::uint8_t { None, Field };
  enum class Hit : std::uint8_t { Button, Field, Toggle, Remove, Canvas };

  struct HitItem {
    sui::Box box;
    Hit kind = Hit::Canvas;
    std::string key;
  };

  static constexpr float kWindowW = 880.f, kWindowH = 560.f;
  static constexpr float kToolbarH = 40.f, kLeftW = 230.f, kRightW = 230.f;
  static constexpr float kFontSize = 12.f, kLabelSize = 13.f;
  static constexpr std::size_t kBodyClip = 0, kViewClip = 1;

  // Layout: barra, lista de emissores, visao de cima e parametros do fluido.
  void layout(const sui::Box& body) {
    const float pad = 8.f;
    const float W = body.w, H = body.h;
    const SU::Vec4 text = theme_.text, dim = theme_.textDim;

    button(pad, pad, 66.f, 24.f, running_ ? editor::T("Pause") : editor::T("Play"), "play");
    button(pad + 72.f, pad, 66.f, 24.f, editor::T("Step"), "step");
    button(pad + 144.f, pad, 66.f, 24.f, editor::T("Reset"), "reset");
    button(pad + 216.f, pad, 90.f, 24.f, editor::T("+ Emitter"), "add");
    canvas_.addText(W - 210.f, pad + 6.f, std::to_string(sim_.alive()) + " / " + std::to_string(sim_.cfg.capacity) + " " + editor::T("particles"), kFontSize, dim, 200.f);

    // Esquerda: emissores (rolagem por clique nos botoes e pela roda do mouse).
    float y = kToolbarH + 22.f;
    canvas_.addText(pad, y, editor::T("Emitters"), kLabelSize, text, kLeftW - pad);
    y += 22.f;
    const float listBottom = H - pad;
    const std::size_t total = sim_.emitters.size();
    emitterScroll_ = std::min(emitterScroll_, static_cast<int>(total) - 1);
    for (std::size_t i = static_cast<std::size_t>(emitterScroll_); i < total && y < listBottom - 60.f; ++i) {
      y = emitterBlock(pad, y, i);
    }
    if (total == 0) canvas_.addText(pad, y, editor::T("no emitter: press + Emitter"), kFontSize, dim, kLeftW - 2 * pad);

    // Direita: parametros do fluido.
    const float rx = W - kRightW + pad, rw = kRightW - 2 * pad;
    float py = kToolbarH + 22.f;
    canvas_.addText(rx, py, editor::T("Fluid"), kLabelSize, text, rw);
    py += 24.f;
    py = numberField(rx, py, rw, editor::T("smoothing radius h"), "h");
    py = numberField(rx, py, rw, editor::T("stiffness"), "stiffness");
    py = numberField(rx, py, rw, editor::T("rest density"), "rest");
    py = numberField(rx, py, rw, editor::T("viscosity"), "viscosity");
    py = numberField(rx, py, rw, editor::T("gravity Y"), "gravityY");
    py = numberField(rx, py, rw, editor::T("bounce"), "bounce");
    py = numberField(rx, py, rw, editor::T("capacity"), "capacity");
    py += 8.f;
    canvas_.addText(rx, py, editor::T("Box min / max (XZ, Y)"), kFontSize, dim, rw);
    py += 18.f;
    canvas_.addText(rx, py, panel_common::numberText(sim_.cfg.boxMin.x) + " .. " + panel_common::numberText(sim_.cfg.boxMax.x) + "  x", kFontSize, dim, rw);
    py += 16.f;
    canvas_.addText(rx, py, panel_common::numberText(sim_.cfg.boxMin.y) + " .. " + panel_common::numberText(sim_.cfg.boxMax.y) + "  y", kFontSize, dim, rw);

    // Centro: visao de cima.
    viewBox_ = {kLeftW, kToolbarH + 22.f, std::max(10.f, W - kLeftW - kRightW), std::max(10.f, H - kToolbarH - 30.f)};
    viewCanvas_.addSolid(viewBox_.x, viewBox_.y, viewBox_.w, viewBox_.h, theme_.surface, 0.1f, 0.f);
    drawView();
    hits_.push_back({viewBox_, Hit::Canvas, ""});
  }

  // Um emissor: cabecalho (ligar, remover) e quatro linhas de campos (taxa/vida, velocidade/espalhamento, posicao).
  float emitterBlock(float x, float y, std::size_t i) {
    const float w = kLeftW - 16.f;
    const fl::Emitter& e = sim_.emitters[i];
    const std::string idx = "e" + std::to_string(i) + ".";
    canvas_.addText(x, y + 4.f, std::string(editor::T("Emitter")) + " " + std::to_string(i + 1), kFontSize, theme_.accent, 110.f);
    smallButton(x + w - 118.f, y, 56.f, 20.f, e.on ? editor::T("On") : editor::T("Off"), "toggle:" + std::to_string(i));
    smallButton(x + w - 56.f, y, 56.f, 20.f, editor::T("Remove"), "remove:" + std::to_string(i));
    y += 24.f;
    const float half = (w - 6.f) * 0.5f;
    y = pairRow(x, y, half, editor::T("rate"), idx + "rate", editor::T("life"), idx + "life");
    y = pairRow(x, y, half, editor::T("speed"), idx + "speed", editor::T("spread"), idx + "spread");
    y = pairRow(x, y, half, editor::T("pos X"), idx + "x", editor::T("pos Y"), idx + "y");
    y = pairRow(x, y, half, editor::T("pos Z"), idx + "z", "", "");
    return y + 6.f;
  }

  // Duas caixas numericas lado a lado (a segunda pode estar vazia). Devolve a linha de baixo.
  float pairRow(float x, float y, float half, const std::string& l1, const std::string& k1, const std::string& l2, const std::string& k2) {
    numberCell(x, y, half, l1, k1);
    if (!k2.empty()) numberCell(x + half + 6.f, y, half, l2, k2);
    return y + 34.f;
  }

  // Campo numerico de uma linha inteira (rotulo em cima, caixa embaixo). Devolve a linha de baixo.
  float numberField(float x, float y, float w, const std::string& label, const std::string& key) {
    numberCell(x, y, w, label, key);
    return y + 34.f;
  }

  // Caixa numerica com rotulo: o valor vem de target(key). Clique edita; o rotulo fica acima.
  void numberCell(float x, float y, float w, const std::string& label, const std::string& key) {
    canvas_.addText(x, y, label, kFontSize, theme_.textDim, w);
    const float fy = y + 14.f;
    const bool focused = focus_ == Focus::Field && focusKey_ == key;
    canvas_.addSolid(x, fy, w, 20.f, focused ? theme_.accent : theme_.surface, 0.3f, 4.f);
    std::string shown = focused ? buffer_ + "|" : panel_common::numberText(read(key));
    canvas_.addText(x + 6.f, fy + 3.f, shown, kFontSize, theme_.text, w - 12.f);
    hits_.push_back({{x, fy, w, 20.f}, Hit::Field, key});
  }

  void button(float x, float y, float w, float h, const std::string& label, const std::string& key) {
    const bool hot = mouseIn({x, y, w, h});
    canvas_.addSolid(x, y, w, h, hot ? theme_.accent : theme_.surface, 0.3f, 4.f);
    canvas_.addText(x + 6.f, y + (h - 14.f) * 0.5f, label, kFontSize, theme_.text, w - 12.f);
    hits_.push_back({{x, y, w, h}, Hit::Button, key});
  }
  void smallButton(float x, float y, float w, float h, const std::string& label, const std::string& key) {
    const bool hot = mouseIn({x, y, w, h});
    canvas_.addSolid(x, y, w, h, hot ? theme_.accent : theme_.surface, 0.3f, 3.f);
    canvas_.addText(x + 5.f, y + 3.f, label, kFontSize, theme_.text, w - 8.f);
    const bool isRemove = key.rfind("remove:", 0) == 0;
    hits_.push_back({{x, y, w, h}, isRemove ? Hit::Remove : Hit::Toggle, key});
  }

  // Visao de cima: caixa de colisao e particulas (XZ). Cor pela velocidade: parado = azul, rapido = quente.
  void drawView() {
    const float bx0 = sim_.cfg.boxMin.x, bx1 = sim_.cfg.boxMax.x, bz0 = sim_.cfg.boxMin.z, bz1 = sim_.cfg.boxMax.z;
    const float spanX = std::max(1e-3f, bx1 - bx0), spanZ = std::max(1e-3f, bz1 - bz0);
    const float sx = viewBox_.w / spanX, sz = viewBox_.h / spanZ;
    const float s = std::min(sx, sz);   // escala uniforme: a caixa nunca fica distorcida
    const float ox = viewBox_.x + (viewBox_.w - spanX * s) * 0.5f, oz = viewBox_.y + (viewBox_.h - spanZ * s) * 0.5f;
    viewCanvas_.addLine(ox, oz, ox + spanX * s, oz, 1.5f, theme_.accent, 0.15f);
    viewCanvas_.addLine(ox, oz + spanZ * s, ox + spanX * s, oz + spanZ * s, 1.5f, theme_.accent, 0.15f);
    viewCanvas_.addLine(ox, oz, ox, oz + spanZ * s, 1.5f, theme_.accent, 0.15f);
    viewCanvas_.addLine(ox + spanX * s, oz, ox + spanX * s, oz + spanZ * s, 1.5f, theme_.accent, 0.15f);
    // Emissores: pequeno X no ponto de emissao.
    for (const fl::Emitter& e : sim_.emitters) {
      const float px = ox + (e.pos.x - bx0) * s, pz = oz + (e.pos.z - bz0) * s;
      viewCanvas_.addSolid(px - 3.f, pz - 3.f, 6.f, 6.f, e.on ? theme_.accent : theme_.textDim, 0.4f, 3.f);
    }
    // Particulas: cada uma e um quadradinho; cor pela velocidade (lenta = azul, rapida = laranja).
    for (const fl::Particle& q : sim_.ps) {
      if (q.life <= 0.f) continue;
      const float px = ox + (q.p.x - bx0) * s, pz = oz + (q.p.z - bz0) * s;
      const float speed = std::min(1.f, std::sqrt(fl::dot(q.v, q.v)) * 0.2f);
      const SU::Vec4 c{0.35f + 0.6f * speed, 0.55f - 0.2f * speed, 0.95f - 0.6f * speed, 1.f};
      viewCanvas_.addSolid(px - 1.5f, pz - 1.5f, 3.f, 3.f, c, 0.25f, 0.f);
    }
  }

  // ---- Valores ligados aos campos -----------------------------------------------------------------------
  // Le e escreve o valor do campo `key` (emissores: "e<i>.<campo>"; fluido: nome curto).
  float* slot(const std::string& key) {
    if (key.size() > 1 && key[0] == 'e' && key.find('.') != std::string::npos) {
      const std::size_t dot = key.find('.');
      const std::size_t i = static_cast<std::size_t>(std::atoi(key.substr(1, dot - 1).c_str()));
      if (i >= sim_.emitters.size()) return nullptr;
      fl::Emitter& e = sim_.emitters[i];
      const std::string f = key.substr(dot + 1);
      if (f == "rate") return &e.rate;
      if (f == "life") return &e.life;
      if (f == "speed") return &e.speed;
      if (f == "spread") return &e.spread;
      if (f == "x") return &e.pos.x;
      if (f == "y") return &e.pos.y;
      if (f == "z") return &e.pos.z;
      return nullptr;
    }
    if (key == "h") return &sim_.cfg.h;
    if (key == "stiffness") return &sim_.cfg.stiffness;
    if (key == "rest") return &sim_.cfg.restDensity;
    if (key == "viscosity") return &sim_.cfg.viscosity;
    if (key == "gravityY") return &sim_.cfg.gravity.y;
    if (key == "bounce") return &sim_.cfg.bounce;
    return nullptr;
  }
  float read(const std::string& key) {
    if (key == "capacity") return static_cast<float>(sim_.cfg.capacity);
    const float* p = slot(key);
    return p ? *p : 0.f;
  }
  // Limites de cada campo (valores fora da faixa sao cortados; a faixa nao impede valores grandes com cuidado).
  static void clampField(const std::string& key, float& v) {
    if (key == "h") v = std::clamp(v, 0.02f, 4.f);
    else if (key == "bounce") v = std::clamp(v, 0.f, 1.f);
    else if (key == "rest") v = std::max(v, 1e-4f);
    else if (key.rfind("e", 0) == 0 && key.find(".life") != std::string::npos) v = std::max(v, 0.f);
    else if (key.rfind("e", 0) == 0 && key.find(".rate") != std::string::npos) v = std::max(v, 0.f);
    else if (key.rfind("e", 0) == 0 && key.find(".spread") != std::string::npos) v = std::clamp(v, 0.f, 89.f);
  }

  // ---- Eventos -----------------------------------------------------------------------------------------
  void pointerDown(float x, float y) {
    const HitItem* hit = topHit(x, y, {Hit::Button, Hit::Field, Hit::Toggle, Hit::Remove, Hit::Canvas});
    if (!hit) {
      commitFocus();
      return;
    }
    switch (hit->kind) {
      case Hit::Button:
        commitFocus();
        buttonAction(hit->key);
        break;
      case Hit::Field:
        commitFocus();
        focus_ = Focus::Field;
        focusKey_ = hit->key;
        buffer_ = panel_common::numberText(read(hit->key));
        break;
      case Hit::Toggle: {
        commitFocus();
        const std::size_t i = static_cast<std::size_t>(std::atoi(hit->key.c_str() + 7));
        if (i < sim_.emitters.size()) sim_.emitters[i].on = !sim_.emitters[i].on;
        break;
      }
      case Hit::Remove: {
        commitFocus();
        const std::size_t i = static_cast<std::size_t>(std::atoi(hit->key.c_str() + 7));
        if (i < sim_.emitters.size()) sim_.emitters.erase(sim_.emitters.begin() + static_cast<std::ptrdiff_t>(i));
        break;
      }
      default:
        commitFocus();
        break;
    }
  }

  void buttonAction(const std::string& key) {
    if (key == "play") running_ = !running_;
    else if (key == "step") sim_.step(1.f / 60.f);
    else if (key == "reset") sim_.ps.clear();
    else if (key == "add") {
      fl::Emitter e;
      e.pos = {0.f, sim_.cfg.boxMax.y * 0.8f, 0.f};
      sim_.emitters.push_back(e);
      emitterScroll_ = static_cast<int>(sim_.emitters.size()) > 3 ? static_cast<int>(sim_.emitters.size()) - 3 : 0;
    }
  }

  // Aplica o texto digitado e sai do foco. Valor invalido vira 0 (strtod) e e cortado pela faixa do campo.
  void commitFocus() {
    if (focus_ == Focus::None) return;
    if (float* p = slot(focusKey_)) {
      float v = static_cast<float>(std::strtod(buffer_.c_str(), nullptr));
      clampField(focusKey_, v);
      *p = v;
    } else if (focusKey_ == "capacity") {
      sim_.cfg.capacity = static_cast<std::size_t>(std::max(1.0, std::strtod(buffer_.c_str(), nullptr)));
      if (sim_.ps.size() > sim_.cfg.capacity) sim_.ps.resize(sim_.cfg.capacity);
    }
    focus_ = Focus::None;
    focusKey_.clear();
    buffer_.clear();
  }

  bool keyDown(SDL_Keycode key) {
    if (focus_ != Focus::None) {
      if (key == SDLK_BACKSPACE) {
        panel_common::popUtf8(buffer_);
        return true;
      }
      if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        commitFocus();
        return true;
      }
      if (key == SDLK_ESCAPE) {
        focus_ = Focus::None;
        buffer_.clear();
        return true;
      }
      return true;
    }
    if (key == SDLK_SPACE) {   // espaco: Play/Pause (quando nenhum campo esta em edicao)
      running_ = !running_;
      return true;
    }
    return false;
  }

  // Alvo de cima que contem o ponto, entre os tipos pedidos.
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
            {viewBox_.x + body.x, viewBox_.y + body.y, viewBox_.x + body.x + viewBox_.w, viewBox_.y + body.y + viewBox_.h}};
  }

  framed::Chrome chrome_;
  sui::Canvas canvas_;       // painel (barra, emissores, parametros): recorte do corpo
  sui::Canvas viewCanvas_;   // visao de cima: recorte da area central
  sui::Theme theme_{};
  sui::SpriteUiSdlRenderer& sdl_;
  fl::Sim& sim_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;

  sui::Box body_{};
  sui::Box viewBox_{};
  std::vector<HitItem> hits_;
  bool running_ = false;       // Play: a simulacao anda a cada quadro
  int emitterScroll_ = 0;      // primeiro emissor visivel na lista
  float lastX_ = -1.f, lastY_ = -1.f;
  bool textInputOn_ = false;
  bool keyboardOwned_ = false;
  Focus focus_ = Focus::None;
  std::string focusKey_, buffer_;
};

}  // namespace editor
