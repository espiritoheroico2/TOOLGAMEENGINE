#pragma once

// confirm_modal.hpp - Popup modal reutilizavel em SpriteUI (confirmacao e entrada de texto).
// Usado para:
//   - Confirmar exclusao de arquivo/material (Assets / Inspector)
//   - Criar nova cena ("Nome da nova cena" + campo de texto + Criar / Cancelar)
//   - Confirmar fechamento da engine (X da janela / File > Quit)
// Enquanto aberto, consome TODOS os eventos de mouse/teclado para nada vazar por baixo.

#include "canvas_text.hpp"
#include "sui_palette.hpp"
#include "spriteui_host.hpp"
#include "text_atlas_set.hpp"
#include "ui_style.hpp"
#include "view_painter.hpp"
#include "view_shapes.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace editor::modal {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;

class ConfirmModal {
 public:
  ConfirmModal(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl)
      : painter_{text}, sdl_{sdl} {
    paintList_.owner = sui::handleFor(0);
  }

  [[nodiscard]] bool isOpen() const { return open_; }

  // Abre um popup de confirmacao (dois botoes: confirmar e cancelar).
  void openConfirm(std::string title, std::string message, std::string confirmLabel, std::string cancelLabel,
                   std::function<void()> onConfirm, bool destructive = false) {
    open_ = true;
    hasInput_ = false;
    destructive_ = destructive;
    title_ = std::move(title);
    message_ = std::move(message);
    confirmLabel_ = std::move(confirmLabel);
    cancelLabel_ = std::move(cancelLabel);
    inputText_.clear();
    onConfirm_ = std::move(onConfirm);
    onSubmit_ = {};
  }

  // Abre um popup com campo de texto (ex.: "Nome da nova cena" + Criar / Cancelar).
  void openPrompt(SDL_Window* win, std::string title, std::string message, std::string initial,
                  std::string confirmLabel, std::string cancelLabel,
                  std::function<void(const std::string&)> onSubmit) {
    open_ = true;
    hasInput_ = true;
    destructive_ = false;
    title_ = std::move(title);
    message_ = std::move(message);
    confirmLabel_ = std::move(confirmLabel);
    cancelLabel_ = std::move(cancelLabel);
    inputText_ = std::move(initial);
    onConfirm_ = {};
    onSubmit_ = std::move(onSubmit);
    if (win) SDL_StartTextInput(win);
  }

  void close(SDL_Window* win = nullptr) {
    if (hasInput_ && win) SDL_StopTextInput(win);
    open_ = false;
    onConfirm_ = {};
    onSubmit_ = {};
  }

  // Consome todos os eventos enquanto o popup esta aberto.
  bool handleEvent(const SDL_Event& e, SDL_Window* win) {
    if (!open_) return false;
    if (e.type == SDL_EVENT_MOUSE_MOTION) {
      mx_ = e.motion.x;
      my_ = e.motion.y;
      return true;
    }
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) {
      const float x = e.button.x, y = e.button.y;
      if (inside(okBtn_, x, y)) { confirm(win); return true; }
      if (inside(cancelBtn_, x, y)) { close(win); return true; }
      return true; // clique fora nao vaza para o editor
    }
    if (e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_MOUSE_WHEEL) return true;
    if (e.type == SDL_EVENT_TEXT_INPUT && hasInput_ && e.text.text) {
      if (inputText_.size() < 64) inputText_ += e.text.text;
      return true;
    }
    if (e.type == SDL_EVENT_KEY_DOWN) {
      if (e.key.key == SDLK_ESCAPE) { close(win); return true; }
      if (e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) { confirm(win); return true; }
      if (hasInput_ && e.key.key == SDLK_BACKSPACE && !inputText_.empty()) {
        inputText_.pop_back();
        return true;
      }
      return true;
    }
    return false;
  }

  bool draw(SDL_Renderer* renderer, float winW, float winH) {
    if (!open_ || winW <= 0.f || winH <= 0.f) return true;
    const palette::Palette& p = palette::active();
    auto col = [](const palette::Rgb& x, float a = 1.f) { return view::rgbaF(x.r, x.g, x.b, a); };

    const float boxW = std::min(420.f, winW - 40.f);
    // A mensagem inteira aparece (ela diz o que sera apagado ou substituido): a caixa cresce com as linhas.
    constexpr float kMsg = 13.f;
    const float textW = boxW - 40.f, lineH = painter_.lineHeight(kMsg);
    const float extra = message_.empty() ? 0.f
        : canvas_text::wrappedHeight(message_, textW, lineH, [&](const std::string& t) { return painter_.measure(t, kMsg); }) - lineH;
    const float boxH = (hasInput_ ? 186.f : 154.f) + extra;
    const float bx = (winW - boxW) * 0.5f;
    const float by = (winH - boxH) * 0.5f;

    const float btnW = 112.f, btnH = 32.f;
    okBtn_ = {{bx + boxW - 18.f - btnW, by + boxH - 18.f - btnH}, {btnW, btnH}};
    cancelBtn_ = {{okBtn_.position.x - 10.f - btnW, okBtn_.position.y}, {btnW, btnH}};

    view::ShapeList s;
    // Fundo escuro semi-transparente cobrindo a tela toda.
    s.rectFilled({0.f, 0.f}, {winW, winH}, view::Rgba(8, 10, 15, 165), 0.f);
    // Card central arredondado com borda sutil.
    s.rectFilled({bx - 1.f, by - 1.f}, {bx + boxW + 1.f, by + boxH + 1.f}, col(p.border), 11.f);
    s.rectFilled({bx, by}, {bx + boxW, by + boxH}, col(p.panel), 10.f);

    // Titulo e mensagem.
    s.text({bx + 20.f, by + 18.f}, title_, 16.f, col(p.text), false, boxW - 40.f);
    if (!message_.empty()) {
      s.textWrapped({bx + 20.f, by + 48.f}, message_, kMsg, col(p.textDim), textW);
    }

    // Campo de texto (quando em modo Prompt, ex.: Nova Cena).
    if (hasInput_) {
      const float fx = bx + 20.f, fy = by + 76.f + extra, fw = boxW - 40.f, fh = 32.f;
      s.rectFilled({fx - 1.f, fy - 1.f}, {fx + fw + 1.f, fy + fh + 1.f}, col(p.accent), 7.f);
      s.rectFilled({fx, fy}, {fx + fw, fy + fh}, col(p.surface), 6.f);
      const std::string shown = inputText_ + "|";
      s.text({fx + 10.f, fy + 8.f}, shown, 14.f, col(p.text), false, fw - 20.f);
    }

    // Botao Cancelar.
    const bool hoverCancel = inside(cancelBtn_, mx_, my_);
    s.rectFilled({cancelBtn_.position.x, cancelBtn_.position.y},
                 {cancelBtn_.position.x + cancelBtn_.size.x, cancelBtn_.position.y + cancelBtn_.size.y},
                 hoverCancel ? col(palette::mixRgb(p.surface, p.text, 0.14f)) : col(p.surface),
                 editor::ui_style::buttonRadius());
    s.textMiddle({cancelBtn_.position.x + cancelBtn_.size.x * 0.5f, cancelBtn_.position.y + cancelBtn_.size.y * 0.5f},
                 cancelLabel_, 13.f, col(p.text), true);

    // Botao Confirmar (vermelho se destrutivo, azul accent caso contrario).
    const bool hoverOk = inside(okBtn_, mx_, my_);
    const view::Color okCol = destructive_
        ? (hoverOk ? view::Rgba(235, 82, 82, 255) : view::Rgba(205, 62, 62, 255))
        : (hoverOk ? col(palette::mixRgb(p.accent, p.text, 0.15f)) : col(p.accent));
    s.rectFilled({okBtn_.position.x, okBtn_.position.y},
                 {okBtn_.position.x + okBtn_.size.x, okBtn_.position.y + okBtn_.size.y},
                 okCol, editor::ui_style::buttonRadius());
    s.textMiddle({okBtn_.position.x + okBtn_.size.x * 0.5f, okBtn_.position.y + okBtn_.size.y * 0.5f},
                 confirmLabel_, 13.f, view::Rgba(255, 255, 255, 255), true);

    const std::vector<SR::ClipRectGPU> clips{{0.f, 0.f, winW, winH}};
    paintList_ = view::PaintList{};
    paintList_.owner = sui::handleFor(0);
    painter_.append(s, 0u, paintList_);
    return view::drawPaintList(renderer, sdl_, extractor_, packet_, frameId_, clips, paintList_);
  }

 private:
  static bool inside(const SU::Rect& r, float x, float y) {
    return x >= r.position.x && x < r.position.x + r.size.x && y >= r.position.y && y < r.position.y + r.size.y;
  }

  void confirm(SDL_Window* win) {
    auto cbConfirm = std::move(onConfirm_);
    auto cbSubmit = std::move(onSubmit_);
    const std::string txt = inputText_;
    const bool isInput = hasInput_;
    close(win);
    if (isInput) {
      if (cbSubmit) cbSubmit(txt);
    } else {
      if (cbConfirm) cbConfirm();
    }
  }

  bool open_ = false;
  bool hasInput_ = false;
  bool destructive_ = false;
  std::string title_, message_, confirmLabel_, cancelLabel_, inputText_;
  std::function<void()> onConfirm_;
  std::function<void(const std::string&)> onSubmit_;
  SU::Rect okBtn_{}, cancelBtn_{};
  float mx_ = -1.f, my_ = -1.f;

  view::ShapePainter painter_;
  sui::SpriteUiSdlRenderer& sdl_;
  view::PaintList paintList_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;
};

}  // namespace editor::modal
