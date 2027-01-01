#pragma once

// Transicoes da interface: hover, selecao, liga/desliga e troca de aba deixam de "estalar" e andam ~0,1 s.
// Estado por widget (id -> nivel 0..1) num mapa pequeno; o id some do mapa se nao for pedido por alguns quadros.
// A UI e remontada todo quadro: o widget pergunta level(id, alvo) ao desenhar e mistura as cores com o nivel.
// Sem dependencia de SpriteUI (teste sem janela); a mistura OKLab de cores fica em ui_anim_color.hpp.
//
// Redesenho sob demanda: busy() e true enquanto algum nivel ainda se move; o laco principal pede outro quadro
// so nesse caso (e para de pedir quando tudo assenta). Desligado (enabled=false) = valores instantaneos.
#include "sui_palette.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace editor::uianim {

inline constexpr float kDuration = 0.12f;       // segundos de 0 a 1
inline constexpr std::uint32_t kKeepFrames = 3; // quadros sem pedido antes de esquecer o id

// Mesma curva do EaseOutCubic da SpriteUI (Animation/ToonMotion.hpp), sem puxar a biblioteca para o teste.
inline float easeOutCubic(float t) {
  const float u = 1.f - std::clamp(t, 0.f, 1.f);
  return 1.f - u * u * u;
}

// Etiquetas de widget (primeiro argumento de key): uma por uso, para ids de paineis diferentes nao colidirem.
enum Tag : std::uint32_t { kHierBtn = 1, kHierRow, kHierSel, kSetHeader, kSetToggle, kSetToggleHot, kSetButton, kDockTab, kMenuItem,
                         kConsBtn, kConsRow, kInspHeader, kInspField, kAssetHot, kAssetSel, kHelpBubble, kSceneBtn, kScenesBtn, kGameBtn };

// Mistura de ids: chave de widget a partir de uma etiqueta do painel e de ate dois numeros.
inline std::uint64_t key(std::uint32_t tag, std::uint64_t a = 0, std::uint64_t b = 0) {
  std::uint64_t h = 1469598103934665603ull ^ tag;
  h = (h ^ a) * 1099511628211ull;
  h = (h ^ b) * 1099511628211ull;
  return h;
}

// Chave por posicao (px arredondados; negativos validos). Para widgets sem id proprio.
inline std::uint64_t keyXY(std::uint32_t tag, float x, float y) {
  return key(tag, static_cast<std::uint64_t>(static_cast<std::int64_t>(x)), static_cast<std::uint64_t>(static_cast<std::int64_t>(y)));
}

class Transitions {
 public:
  void setEnabled(bool on) { enabled_ = on; }
  [[nodiscard]] bool enabled() const { return enabled_; }
  void setReducedMotion(bool on) { reducedMotion_ = on; }
  [[nodiscard]] bool reducedMotion() const { return reducedMotion_; }

  // Chamar uma vez por quadro, antes de desenhar. Avanca o relogio, zera busy e esquece ids parados e nao vistos.
  void beginFrame(float dt) {
    ++frame_;
    dt_ = std::clamp(dt, 0.f, 0.1f);
    busy_ = false;
    for (auto it = map_.begin(); it != map_.end();) {
      const Entry& e = it->second;
      if (frame_ - e.seen > kKeepFrames) it = map_.erase(it);
      else ++it;
    }
  }

  // Nivel suavizado (0..1) do widget `id` rumo ao alvo. Ids novos comecam em 0 (animam a entrada) ou, com
  // startAtTarget, ja no alvo (estado que nao deve animar ao aparecer, ex.: toggle ligado, aba ativa).
  // Alvo falso de id desconhecido nao cria entrada (as linhas sem hover custam so uma busca).
  float level(std::uint64_t id, bool target, bool startAtTarget = false) {
    const float goal = target ? 1.f : 0.f;
    if (!enabled_ || reducedMotion_) return goal;
    auto it = map_.find(id);
    if (it == map_.end()) {
      if (!target && !startAtTarget) return 0.f;
      it = map_.emplace(id, Entry{startAtTarget ? goal : 0.f, frame_ - 1}).first;   // seen antigo: o primeiro passo conta ja neste quadro
    }
    Entry& e = it->second;
    if (e.seen != frame_) {   // varios pedidos do mesmo id no quadro avancam so uma vez
      e.seen = frame_;
      const float step = dt_ / kDuration;
      if (e.t < goal) e.t = std::min(goal, e.t + step);
      else if (e.t > goal) e.t = std::max(goal, e.t - step);
    }
    if (e.t != goal) busy_ = true;
    return easeOutCubic(e.t);
  }

  [[nodiscard]] bool busy() const { return busy_; }
  [[nodiscard]] std::size_t size() const { return map_.size(); }

 private:
  struct Entry {
    float t;
    std::uint32_t seen;
  };
  std::unordered_map<std::uint64_t, Entry> map_;
  std::uint32_t frame_ = 1;   // nunca 0: "frame_ - 1" de um id novo nao estoura
  float dt_ = 0.f;
  bool busy_ = false;
  bool enabled_ = true;
  bool reducedMotion_ = false;
};

inline Transitions& anim() {
  static Transitions t;
  return t;
}

// Atalhos para os paineis.
inline float level(std::uint64_t id, bool target, bool startAtTarget = false) { return anim().level(id, target, startAtTarget); }
inline bool enabled() { return anim().enabled(); }
inline bool reducedMotion() { return anim().reducedMotion(); }

// Liga/desliga todas as animacoes (transicoes e troca de tema).
inline void setEnabled(bool on) {
  anim().setEnabled(on);
  palette::fade().enabled = on && !anim().reducedMotion();
}

inline void setReducedMotion(bool on) {
  anim().setReducedMotion(on);
  palette::fade().enabled = anim().enabled() && !on;
}

}  // namespace editor::uianim
