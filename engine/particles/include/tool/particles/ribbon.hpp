// Historico do rastro em fita: guarda por onde o objeto passou e entrega um no por dobra (o shader liga cada no ao seguinte).
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

#include "tool/particles/quads.hpp"

namespace tool::particles {

inline constexpr u32 kRibbonBit = 0x80000000u;   // QuadInstance::material: este quad e um no de fita

class RibbonTrail {
 public:
  void clear() { *this = RibbonTrail{}; }
  bool alive() const { return !nodes_.empty(); }
  size_t count() const { return nodes_.size() + (on_ ? 1u : 0u); }

  // Um no novo por intervalo de TEMPO, nao por distancia: com o objeto parado a fumaca continua a sair e a subir, e o
  // total de nos nunca passa do limite, seja qual for a velocidade.
  void update(const RibbonDesc& d, const f32 pos[3], bool emitting, f32 dt) {
    if (dt <= 0.0f) return;
    ageNodes(d, dt);
    if (emitting && on_ && distance2(pos, head_) > kMaxStep * kMaxStep) on_ = false;   // teleporte: comeca outra fita
    if (emitting) grow(d, pos, dt);
    else if (on_) { push(head_, true); on_ = false; }
    while (nodes_.size() > static_cast<size_t>(std::clamp(d.points, kMinRibbonPoints, kMaxRibbonPoints))) nodes_.erase(nodes_.begin());
    if (nodes_.empty() && !on_) { clock_ = 0.0f; along_ = 0.0f; }
  }

  void build(const Effect& fx, std::vector<QuadInstance>& out) const {
    out.clear();
    if (nodes_.empty()) return;
    out.reserve(count());
    const u32 material = (packBillboardMaterial(fx, static_cast<u32>(fx.emitter.seed), 1.0f) & ~3u) | kRibbonBit;
    const u32 color = mulRgba(fx.init.color, fx.tint);
    for (size_t i = 0; i < nodes_.size(); ++i) {
      const bool toHead = on_ && i + 1 == nodes_.size();
      out.push_back(quad(fx.ribbon, nodes_[i], nodes_[i].linked || toHead, color, material));
    }
    if (on_) out.push_back(quad(fx.ribbon, Node{{head_[0], head_[1], head_[2]}, 0.0f, 0.0f, along_, false}, false, color, material));
  }

 private:
  static constexpr f32 kMaxStep = 25.0f;   // metros num passo: acima disso o objeto foi teleportado, nao andou
  struct Node { f32 p[3]; f32 age, phase, along; bool linked; };   // linked = ligado ao no seguinte (mais novo)

  static f32 distance2(const f32 a[3], const f32 b[3]) {
    const f32 x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return x * x + y * y + z * z;
  }

  void ageNodes(const RibbonDesc& d, f32 dt) {
    clock_ += dt;
    const f32 life = std::max(d.life, 0.05f);
    for (Node& n : nodes_) {
      n.age += dt;
      const f32 side = d.wave * std::min(n.age / life, 1.0f) * dt;
      n.p[0] += std::cos(clock_ * 1.7f + n.phase) * side;
      n.p[1] += d.rise * dt;
      n.p[2] += std::sin(clock_ * 1.3f + n.phase * 1.4f) * side;
    }
    const auto fresh = std::find_if(nodes_.begin(), nodes_.end(), [life](const Node& n) { return n.age < life; });
    nodes_.erase(nodes_.begin(), fresh);
  }

  void grow(const RibbonDesc& d, const f32 pos[3], f32 dt) {
    if (on_) along_ += std::sqrt(distance2(pos, head_)) + dt * 0.25f;   // parado, o desenho da fumaca tambem anda
    std::copy_n(pos, 3, head_);
    if (!on_) { on_ = true; push(pos, false); return; }
    since_ += dt;
    if (since_ >= std::max(d.life, 0.05f) / static_cast<f32>(std::max(d.points - 1, 1))) push(pos, true);
  }

  void push(const f32 pos[3], bool link) {
    if (link && !nodes_.empty()) nodes_.back().linked = true;
    nodes_.push_back(Node{{pos[0], pos[1], pos[2]}, 0.0f, clock_ * 5.0f, along_, false});
    since_ = 0.0f;
  }

  static QuadInstance quad(const RibbonDesc& d, const Node& n, bool linked, u32 color, u32 material) {
    const f32 t = std::clamp(n.age / std::max(d.life, 0.05f), 0.0f, 1.0f);
    const u32 alpha = static_cast<u32>(static_cast<f32>(color >> 24) * (1.0f - t) * (1.0f - t) + 0.5f);
    QuadInstance q{};
    q.cx = n.p[0]; q.cy = n.p[1]; q.cz = n.p[2];
    q.size = d.width + (d.widthEnd - d.width) * t;
    q.rot = n.along;
    q.color = (color & 0x00FFFFFFu) | (alpha << 24);
    q.material = material;
    q.temp = linked ? 1.0f : 0.0f;
    return q;
  }

  std::vector<Node> nodes_;   // do mais velho para o mais novo
  f32 head_[3] = {};
  f32 clock_ = 0.0f, since_ = 0.0f, along_ = 0.0f;
  bool on_ = false;
};

}  // namespace tool::particles
