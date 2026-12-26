// Tela cheia do jogo (plano 21, E3): so o estado. Sem SDL e sem paineis; a janela chega como funcoes (o teste usa uma falsa).
// Os pedidos (botao, Esc) so marcam; quem muda o estado e o update, uma vez por quadro, para o quadro inteiro ver o mesmo.
#pragma once

#include <cstdint>
#include <functional>

namespace editor {

struct FullscreenWindow {
  std::function<bool(bool)> setFullscreen;   // false: o sistema recusou
  std::function<bool()> isFullscreen;
  std::function<void(int&, int&, bool&)> getSize;   // largura, altura, maximizada
  std::function<void(int, int)> setSize;
};

struct FullscreenFrame {
  bool playing = false;
  unsigned sceneLoads = 0;
  bool scriptError = false;
  float mouseY = -1.f;   // negativo: ponteiro fora da janela
  double now = 0.0;      // segundos
};

// O que o host faz depois do update: nada, ou avisar que a janela recusou.
enum class FullscreenAction : std::uint8_t { None, Failed };

class GameFullscreen {
public:
  enum class State : std::uint8_t { Off, Armed, On };
  static constexpr float kEdgePx = 4.f;
  static constexpr float kBarH = 30.f;
  static constexpr double kBarSeconds = 1.5;

  [[nodiscard]] State state() const { return state_; }
  [[nodiscard]] bool armed() const { return state_ == State::Armed; }
  [[nodiscard]] bool on() const { return state_ == State::On; }
  [[nodiscard]] bool barVisible() const { return bar_; }

  // Fora do Play: arma/desarma sem iniciar o Play. Durante o Play: entra ou sai da tela cheia.
  void toggle() {
    if (state_ == State::Off) {
      state_ = State::Armed;
      exit_ = false;
    } else if (state_ == State::Armed) {
      state_ = State::Off;
      exit_ = false;
    } else {
      requestExit();
    }
  }
  void requestExit() { exit_ = true; }
  // true: o Esc era da tela cheia ativa (On) e nao segue para o jogo nem para os atalhos.
  bool consumeEsc() {
    if (state_ != State::On) return false;
    exit_ = true;
    return true;
  }

  FullscreenAction update(const FullscreenWindow& win, const FullscreenFrame& f) {
    if (state_ == State::Armed) return f.playing ? enter(win, f) : FullscreenAction::None;
    if (state_ != State::On) return FullscreenAction::None;
    if (exit_ || !f.playing || f.scriptError || f.sceneLoads != loads_) {
      off();
      win.setFullscreen(false);
      if (!maximized_) win.setSize(w_, h_);
      return FullscreenAction::None;
    }
    if (!win.isFullscreen() && !win.setFullscreen(true)) {   // troca de dispositivo pode derrubar: repoe
      off();
      return FullscreenAction::Failed;
    }
    const bool atEdge = f.mouseY >= 0.f && f.mouseY < kEdgePx;
    if (atEdge || (bar_ && f.mouseY >= 0.f && f.mouseY < kBarH)) barUntil_ = f.now + kBarSeconds;
    bar_ = f.now < barUntil_;
    return FullscreenAction::None;
  }

private:
  FullscreenAction enter(const FullscreenWindow& win, const FullscreenFrame& f) {
    if (exit_) { off(); return FullscreenAction::None; }
    win.getSize(w_, h_, maximized_);
    if (!win.setFullscreen(true)) { off(); return FullscreenAction::Failed; }
    state_ = State::On;
    loads_ = f.sceneLoads;
    barUntil_ = 0.0;
    return FullscreenAction::None;
  }
  void off() {
    state_ = State::Off;
    bar_ = exit_ = false;
  }

  State state_ = State::Off;
  bool exit_ = false, bar_ = false, maximized_ = false;
  int w_ = 0, h_ = 0;
  unsigned loads_ = 0;
  double barUntil_ = 0.0;
};

// Um so editor, uma so janela: os botoes pedem aqui sem atravessar as requisicoes de cada painel.
inline GameFullscreen& gameFullscreen() {
  static GameFullscreen f;
  return f;
}

}  // namespace editor
