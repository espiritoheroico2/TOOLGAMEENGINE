#pragma once

// Splash screen de abertura da MALUS GAME ENGINE: curva deterministica de fade + overlay SpriteUI. Quem mostra: boot_splash.hpp.
#include "image_io.hpp"
#include "spriteui_host.hpp"
#include "sui_panel.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <future>
#include <string>
#include <vector>

namespace editor {

class SplashState {
 public:
  enum class Phase : std::uint8_t { FadeIn, Hold, FadeOut, Done };

  static constexpr float kDefaultFadeIn = 0.30f;
  static constexpr float kDefaultHold = 2.00f;
  static constexpr float kDefaultFadeOut = 0.60f;
  static constexpr float kMaxTotalSec = 3.0f;

  explicit SplashState(float fadeInSec = kDefaultFadeIn, float holdSec = kDefaultHold, float fadeOutSec = kDefaultFadeOut)
      : fadeInSec_{std::max(0.f, fadeInSec)},
        holdSec_{std::max(0.f, holdSec)},
        fadeOutSec_{std::max(0.f, fadeOutSec)} {}

  void reset(bool enabled) noexcept {
    skipped_ = !enabled;
    elapsed_ = enabled ? 0.f : totalSec();
  }

  void skip() noexcept {
    skipped_ = true;
    elapsed_ = totalSec();
  }

  // Avanca o tempo de forma segura: dt NaN/Inf/negativo e ignorado sem corromper o estado.
  void advance(float dt) noexcept {
    if (done() || !std::isfinite(dt) || dt <= 0.f) return;
    const float cap = totalSec();
    elapsed_ = std::min(cap, elapsed_ + dt);
  }

  [[nodiscard]] float totalSec() const noexcept {
    return std::min(fadeInSec_ + holdSec_ + fadeOutSec_, kMaxTotalSec);
  }

  [[nodiscard]] float elapsed() const noexcept { return elapsed_; }
  [[nodiscard]] bool done() const noexcept { return skipped_ || elapsed_ >= totalSec(); }

  [[nodiscard]] Phase phase() const noexcept {
    if (done()) return Phase::Done;
    if (elapsed_ < fadeInSec_) return Phase::FadeIn;
    if (elapsed_ < fadeInSec_ + holdSec_) return Phase::Hold;
    return Phase::FadeOut;
  }

  [[nodiscard]] float alpha() const noexcept {
    if (done()) return 0.f;
    if (elapsed_ < fadeInSec_) {
      return fadeInSec_ > 0.f ? std::clamp(elapsed_ / fadeInSec_, 0.f, 1.f) : 1.f;
    }
    const float holdEnd = fadeInSec_ + holdSec_;
    if (elapsed_ < holdEnd) return 1.f;
    const float rem = totalSec() - holdEnd;
    if (rem <= 0.f) return 0.f;
    return std::clamp(1.f - (elapsed_ - holdEnd) / rem, 0.f, 1.f);
  }

 private:
  float fadeInSec_ = kDefaultFadeIn;
  float holdSec_ = kDefaultHold;
  float fadeOutSec_ = kDefaultFadeOut;
  float elapsed_ = 0.f;
  bool skipped_ = false;
};

namespace splash_ui {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;

struct Overlay {
  bool initTried = false;
  bool hasLogo = false;
  bool preloadStarted = false;
  std::uint64_t frameId = 0;
  SR::RenderExtractor extractor;
  std::future<tool::Texture> preload;

  static tool::Texture loadLogoTexture() {
    tool::Texture tex;
    std::string err;
    // Roda em thread de preload; o Logger e seguro entre threads, entao o aviso sai daqui mesmo.
    if (!loadImageFile("assets/branding/malus_logo_dark.png", tex, &err) &&
        !loadImageFile("docs/imagens/malus logotipo inverted fundo preto.png", tex, &err)) {
      tool::logWarn("logo do splash nao carregou: " + err);
    }
    return tex;
  }

  // Decodifica o PNG do logo em paralelo durante o boot para nao bloquear o 2o quadro (BUG-387).
  void startPreload() {
    if (initTried || preloadStarted) return;
    preloadStarted = true;
    preload = std::async(std::launch::async, &loadLogoTexture);
  }

  void ensureLogo(SDL_Renderer* renderer, sui::SpriteUiSdlRenderer& sdl) {
    if (initTried) return;
    tool::Texture tex;
    if (preloadStarted) {
      if (!preload.valid()) { initTried = true; return; }
      // Nao bloqueia o 1o/2o quadro: sobe o logo assim que a decodificacao em paralelo terminar.
      if (preload.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
      tex = preload.get();
    } else {
      tex = loadLogoTexture();
    }
    initTried = true;
    if (tex.w > 0 && tex.h > 0 && !tex.rgba.empty()) {
      hasLogo = sdl.uploadSplash(renderer, static_cast<int>(tex.w), static_cast<int>(tex.h), tex.rgba.data());
    }
  }

  bool draw(SDL_Renderer* renderer, SDL_Window* window, sui::SpriteUiSdlRenderer& sdl,
            const sui::TextAtlasSet& text, const SplashState& splash) {
    if (splash.done() || !window) return true;
    const float a = splash.alpha();
    if (a <= 0.001f) return true;
    int ww = 0, wh = 0;
    if (!SDL_GetWindowSize(window, &ww, &wh) || ww <= 0 || wh <= 0) return true;
    ensureLogo(renderer, sdl);

    const float fw = static_cast<float>(ww);
    const float fh = static_cast<float>(wh);
    const SU::UIHandle owner = sui::handleFor(0);
    std::vector<SR::UIRenderItem> items;
    const std::vector<SR::ClipRectGPU> clips{{0.f, 0.f, fw, fh}};
    std::uint64_t paint = 1;

    items.push_back(sui::Canvas::solidItem(0.f, 0.f, fw, fh, sui::Srgb(0.03f, 0.03f, 0.04f, 0.94f * a), 0.f, owner, 0u, paint++));

    const float logoSide = std::min(220.f, std::min(fw, fh) * 0.35f);
    const float lx = (fw - logoSide) * 0.5f;
    const float ly = (fh - logoSide) * 0.5f - 28.f;
    if (hasLogo) {
      SR::UIRenderItem img = sui::Canvas::solidItem(lx, ly, logoSide, logoSide, sui::Srgb(1.f, 1.f, 1.f, a), 12.f, owner, 0u, paint++);
      img.textureSlice = sui::kSplashSlice;
      items.push_back(img);
    }

    if (text.ready()) {
      sui::Canvas c{text};
      const std::string title = "MALUS GAME ENGINE";
      const auto lay = c.layout(title, 20.f);
      c.addText((fw - lay.size.x) * 0.5f, ly + logoSide + 18.f, title, 20.f, sui::Srgb(0.95f, 0.95f, 0.97f, a), fw - 32.f);
      c.appendItems(items, 0.f, 0.f, 0.f, 0.f, fh, owner, 0u, paint);
    }

    const SR::FramePacket pkt = extractor.Build(++frameId, items, nullptr, clips);
    if (!SR::IsFramePacketValid(pkt)) return true;
    return sdl.draw(renderer, pkt);
  }
};

}  // namespace splash_ui

}  // namespace editor
