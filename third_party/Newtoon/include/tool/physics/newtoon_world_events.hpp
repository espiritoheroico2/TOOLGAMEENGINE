// Newtoon Physics - PhysicsWorld: eventos de colisao. Exit quer dizer separacao, nao "parou de ser testado".
// Incluido por newtoon_world.hpp; nao inclua direto.
#pragma once
#include "newtoon_world.hpp"

namespace Newtoon {

// Para um par que o passo nao testou (os dois parados): as caixas ainda encostam e os dois colliders existem?
inline bool PhysicsWorld::StillTouching(const StepIO& io, Entity a, Entity b) const noexcept {
  if (a >= io.n || b >= io.n || a >= boxes_.size() || b >= boxes_.size()) return false;
  if (!io.col[a].enabled || !io.col[b].enabled) return false;
  constexpr float kNear = 0.05f;   // a mesma folga de SleepersTouching
  const AABB &x = boxes_[a], &y = boxes_[b];
  return x.min.x <= y.max.x + kNear && y.min.x <= x.max.x + kNear && x.min.y <= y.max.y + kNear &&
         y.min.y <= x.max.y + kNear && x.min.z <= y.max.z + kNear && y.min.z <= x.max.z + kNear;
}

// Devolve os pares guardados a comparacao quando um corpo deles acordou ou mudou. O(1) enquanto nada disso acontece.
inline void PhysicsWorld::RecheckRestingPairs(const StepIO& io) {
  bool recheck = recheckRest_;
  recheckRest_ = false;
  if (restPairs_.empty()) return;
  for (size_t k = 0; !recheck && k < activeIndices_.size(); ++k) {
    const Entity e = activeIndices_[k];
    recheck = e < hasRestPair_.size() && hasRestPair_[e] != 0;
  }
  if (!recheck) return;
  prevPairs_.insert(prevPairs_.end(), restPairs_.begin(), restPairs_.end());
  std::sort(prevPairs_.begin(), prevPairs_.end(), [](const PairEntry& x, const PairEntry& y) { return x.key < y.key; });
  restPairs_.clear();
  hasRestPair_.assign(io.n, 0);
}

// Enter/Stay/Exit comparando as listas ordenadas deste passo e do anterior: O(P).
inline void PhysicsWorld::EmitCollisionEvents(const StepIO& io) {
  RecheckRestingPairs(io);
  auto push = [this](const PairInfo& p, CollisionType type) { PushEvent({p.a, p.b, p.p, p.n, p.impulse, type, p.trigger}); };
  tested_.resize(io.n, 0);
  for (Entity e : activeIndices_) tested_[e] = 1;
  auto leave = [&](const PairEntry& gone) {
    const Entity a = gone.info.a, b = gone.info.b;
    const bool untested = a < io.n && b < io.n && !tested_[a] && !tested_[b];
    if (untested && StillTouching(io, a, b)) {
      if (hasRestPair_.size() < io.n) hasRestPair_.resize(io.n, 0);
      hasRestPair_[a] = hasRestPair_[b] = 1;
      restPairs_.push_back(gone);
    } else {
      PushEvent({a, b, {}, {}, 0.f, CollisionType::Exit, gone.info.trigger});
    }
  };
  size_t i = 0, j = 0;
  while (i < curPairs_.size() && j < prevPairs_.size()) {
    if (curPairs_[i].key < prevPairs_[j].key) {
      push(curPairs_[i++].info, CollisionType::Enter);
    } else if (prevPairs_[j].key < curPairs_[i].key) {
      leave(prevPairs_[j++]);
    } else {
      if (emitStayEvents) push(curPairs_[i].info, CollisionType::Stay);
      ++i;
      ++j;
    }
  }
  while (i < curPairs_.size()) push(curPairs_[i++].info, CollisionType::Enter);
  while (j < prevPairs_.size()) leave(prevPairs_[j++]);
  for (Entity e : activeIndices_) tested_[e] = 0;
  prevPairs_.swap(curPairs_);
}

}  // namespace Newtoon
