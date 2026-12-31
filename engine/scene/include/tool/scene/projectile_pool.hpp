#pragma once

// Pool/Cache compartilhado de projeteis em CPU (O(1) via freeList_, sem new/delete em disparo) + fallback CPU (Lei 28).
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace tool::scene {

struct ProjectileComp {
  float direction[3]{0.f, 0.f, -1.f};   // nos eixos de quem atira; o tamanho nao importa
  float speed = 20.f;
  float maxLife = 2.f;
  float maxDistance = 500.f;            // do ponto do disparo; 0 = sem limite (maxLife vale sempre)
  float radius = 0.15f;
  std::uint32_t maxCapacity = 256;
  bool recycleOldest = false;
  bool launchOnCreate = true;           // falso: nasce parado
  bool destroyOnCollide = true;         // falso: para no ponto do acerto ate o fim do maxLife
  char hitEvent[32]{};                  // evento entregue a quem leva o tiro
};

class ProjectilePool {
 public:
  struct Slot {
    float pos[3]{0.f, 0.f, 0.f};
    float vel[3]{0.f, 0.f, 0.f};
    float dir[3]{0.f, 0.f, -1.f};   // para onde aponta, mesmo parado
    float origin[3]{0.f, 0.f, 0.f};
    float life = 0.f;
    float maxLife = 2.f;
    float radius = 0.15f;
    std::uint32_t generation = 1;
    bool active = false;
    [[nodiscard]] bool moving() const noexcept { return vel[0] != 0.f || vel[1] != 0.f || vel[2] != 0.f; }
  };

  struct Handle {
    std::uint32_t index = ~0u;
    std::uint32_t generation = 0;
    [[nodiscard]] bool valid() const noexcept { return index != ~0u; }
  };

  ProjectilePool() = default;
  explicit ProjectilePool(std::uint32_t maxCapacity, bool recycleOldest = false) {
    configure(maxCapacity, recycleOldest);
  }

  void configure(std::uint32_t maxCapacity, bool recycleOldest = false) {
    maxCapacity_ = std::clamp(maxCapacity, 1u, 16384u);
    recycleOldest_ = recycleOldest;
    slots_.reserve(maxCapacity_);
    freeList_.reserve(maxCapacity_);
  }

  void clear() {
    // Slot novo nasce acima de tudo que ja saiu: handle de antes do clear nunca volta a valer.
    for (const Slot& s : slots_) firstGeneration_ = std::max(firstGeneration_, s.generation + 1u);
    slots_.clear();
    freeList_.clear();
    activeCount_ = 0;
    reusedCount_ = 0;
    oldestCursor_ = 0;
  }

  Handle spawn(const float origin[3], const float dir[3], float speed, float maxLife, float radius = 0.15f) {
    const float len = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (!(len > 1e-6f) || !std::isfinite(len + speed + origin[0] + origin[1] + origin[2])) return {};   // sem direcao nao ha tiro
    std::uint32_t idx = ~0u;
    if (!freeList_.empty()) {
      idx = freeList_.back();
      freeList_.pop_back();
      ++reusedCount_;
    } else if (slots_.size() < maxCapacity_) {
      idx = static_cast<std::uint32_t>(slots_.size());
      slots_.emplace_back();
      slots_.back().generation = firstGeneration_;
    } else if (recycleOldest_ && !slots_.empty()) {
      idx = oldestCursor_ % static_cast<std::uint32_t>(slots_.size());
      oldestCursor_ = (idx + 1u) % static_cast<std::uint32_t>(slots_.size());
      if (slots_[idx].active) {
        ++slots_[idx].generation;   // o projetil antigo morreu: o handle dele nao pode apontar para o novo
        if (activeCount_ > 0) --activeCount_;
      }
      ++reusedCount_;
    } else {
      return {};
    }

    Slot& s = slots_[idx];
    for (int k = 0; k < 3; ++k) {
      s.pos[k] = s.origin[k] = origin[k];
      s.dir[k] = dir[k] / len;
      s.vel[k] = s.dir[k] * speed;
    }
    s.life = 0.f;
    s.maxLife = std::max(0.01f, maxLife);
    s.radius = std::max(0.01f, radius);
    s.active = true;
    ++activeCount_;
    return {idx, s.generation};
  }

  Handle fire(const float origin[3], const float dir[3], float speed, float maxLife, float radius = 0.15f) {
    return spawn(origin, dir, speed, maxLife, radius);
  }

  template <class OnHit>
  void step(float dt, OnHit&& onHit) {
    if (!(dt > 0.f) || !std::isfinite(dt)) return;
    for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(slots_.size()); ++i) {
      Slot& s = slots_[i];
      if (!s.active) continue;
      s.pos[0] += s.vel[0] * dt;
      s.pos[1] += s.vel[1] * dt;
      s.pos[2] += s.vel[2] * dt;
      s.life += dt;
      if (s.life >= s.maxLife || onHit(i, s.pos)) release(i);
    }
  }

  // Anda varrendo o caminho: sweep(slot, passo) olha de s.pos a s.pos + passo, antes de mover, e pode mudar o slot.
  // Verdadeiro = o tiro acabou. Se zerar s.vel, o tiro fica parado onde sweep o deixou.
  template <class Sweep>
  void advance(float dt, float maxDistance, Sweep&& sweep) {
    if (!(dt > 0.f) || !std::isfinite(dt) || activeCount_ == 0) return;
    const float limit = maxDistance > 0.f ? maxDistance * maxDistance : 0.f;
    for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(slots_.size()); ++i) {
      Slot& s = slots_[i];
      if (!s.active) continue;
      const float step[3] = {s.vel[0] * dt, s.vel[1] * dt, s.vel[2] * dt};
      if (s.moving()) {
        if (sweep(s, step)) { release(i); continue; }
        if (s.moving()) for (int k = 0; k < 3; ++k) s.pos[k] += step[k];
      }
      s.life += dt;
      const float d[3] = {s.pos[0] - s.origin[0], s.pos[1] - s.origin[1], s.pos[2] - s.origin[2]};
      if (s.life >= s.maxLife || (limit > 0.f && d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > limit)) release(i);
    }
  }

  [[nodiscard]] std::size_t activeCount() const noexcept { return activeCount_; }
  [[nodiscard]] std::size_t capacity() const noexcept { return slots_.capacity(); }
  [[nodiscard]] std::size_t reusedCount() const noexcept { return reusedCount_; }
  [[nodiscard]] const std::vector<Slot>& slots() const noexcept { return slots_; }

 private:
  void release(std::uint32_t i) {
    slots_[i].active = false;
    ++slots_[i].generation;
    if (activeCount_ > 0) --activeCount_;
    freeList_.push_back(i);
  }

  std::uint32_t maxCapacity_ = 256;
  bool recycleOldest_ = false;
  std::uint32_t oldestCursor_ = 0;
  std::uint32_t firstGeneration_ = 1;
  std::size_t activeCount_ = 0;
  std::size_t reusedCount_ = 0;
  std::vector<Slot> slots_;
  std::vector<std::uint32_t> freeList_;
};

}  // namespace tool::scene
