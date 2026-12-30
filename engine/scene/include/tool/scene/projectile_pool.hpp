#pragma once

// Pool/Cache compartilhado de projeteis em CPU (O(1) via freeList_, sem new/delete em disparo) + fallback CPU (Lei 28).
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace tool::scene {

struct ProjectileComp {
  float velocity[3]{0.f, 0.f, 0.f};
  float life = 0.f;
  float maxLife = 2.f;
  float speed = 20.f;
  float radius = 0.15f;
  std::uint32_t poolId = 0;
  std::uint32_t maxCapacity = 256;
  std::uint32_t active = 0;
  bool recycleOldest = false;
};

class ProjectilePool {
 public:
  struct Slot {
    float pos[3]{0.f, 0.f, 0.f};
    float vel[3]{0.f, 0.f, 0.f};
    float life = 0.f;
    float maxLife = 2.f;
    float radius = 0.15f;
    std::uint32_t generation = 1;
    bool active = false;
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

    const float dx = dir[0], dy = dir[1], dz = dir[2];
    const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
    const float inv = len > 1e-6f ? (1.f / len) : 0.f;
    Slot& s = slots_[idx];
    s.pos[0] = origin[0]; s.pos[1] = origin[1]; s.pos[2] = origin[2];
    s.vel[0] = (inv > 0.f ? dx * inv : 0.f) * speed;
    s.vel[1] = (inv > 0.f ? dy * inv : 0.f) * speed;
    s.vel[2] = (inv > 0.f ? dz * inv : 1.f) * speed;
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
      if (s.life >= s.maxLife || onHit(i, s.pos)) {
        s.active = false;
        ++s.generation;
        if (activeCount_ > 0) --activeCount_;
        freeList_.push_back(i);
      }
    }
  }

  [[nodiscard]] std::size_t activeCount() const noexcept { return activeCount_; }
  [[nodiscard]] std::size_t capacity() const noexcept { return slots_.capacity(); }
  [[nodiscard]] std::size_t reusedCount() const noexcept { return reusedCount_; }
  [[nodiscard]] const std::vector<Slot>& slots() const noexcept { return slots_; }

 private:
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
