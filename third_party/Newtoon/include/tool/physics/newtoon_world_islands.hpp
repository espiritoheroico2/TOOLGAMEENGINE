// Newtoon Physics - PhysicsWorld: ilhas do solver (quem se resolve junto) e do sono (quem dorme junto).
// Incluido por newtoon_world.hpp; nao inclua direto.
#pragma once
#include "newtoon_world.hpp"

namespace Newtoon {

// Ilha pequena resolve todas as iteracoes numa barreira so, com os dados em L1; ilha grande usa cores + SSE2.
// Corpo estatico ou cinematico nunca une ilhas.
inline void PhysicsWorld::SolveIslandsHybrid(std::vector<Rigidbody>& rb) {
  const size_t solverCount = solverStorage_.linearVelocity.size();
  if (solverCount <= firstDynamicSlot_) {
    solverIslands_.clear();
    return;
  }
  StepTimer timer;
  BuildSolverIslands(solverCount - firstDynamicSlot_);
  SortContactsByIsland();
  SortJointsByIsland();
  stats.colorsUsed = 0;
  stats.largestColorBucket = 0;
  stats.fallbackContacts = 0;
  timer.Lap(stats.hybridSetupMs);

  SolveSmallIslands();
  timer.Lap(stats.hybridSmallMs);
  const bool hasLarge = !largeIslandContacts_.empty();
  if (hasLarge) SolveLargeIslands(solverCount, timer);
  FlushSimdImpulsesAndBodies(rb, hasLarge);
  timer.Lap(stats.hybridFlushMs);
}

inline void PhysicsWorld::BuildSolverIslands(size_t dynCount) {
  solverSets_.Reset(dynCount);
  for (const Contact& c : contacts_) {
    if (c.sa >= firstDynamicSlot_ && c.sb >= firstDynamicSlot_) solverSets_.Unite(c.sa - firstDynamicSlot_, c.sb - firstDynamicSlot_);
  }
  for (const JointSolve& j : activeJoints_) {
    if (j.sa >= firstDynamicSlot_ && j.sb >= firstDynamicSlot_) solverSets_.Unite(j.sa - firstDynamicSlot_, j.sb - firstDynamicSlot_);
  }
  // Cada raiz vira um numero denso de ilha.
  solverIslId_.assign(dynCount, kNoEntity);
  solverIslands_.clear();
  for (size_t i = 0; i < dynCount; ++i) {
    const uint32_t r = solverSets_.Find(static_cast<uint32_t>(i));
    if (solverIslId_[r] == kNoEntity) {
      solverIslId_[r] = static_cast<uint32_t>(solverIslands_.size());
      PhysicsIsland isl{};
      isl.id = solverIslId_[r];
      solverIslands_.push_back(isl);
    }
    ++solverIslands_[solverIslId_[r]].bodyCount;
  }
}

inline uint32_t PhysicsWorld::IslandOf(uint32_t sa, uint32_t sb) noexcept {
  return solverIslId_[solverSets_.Find((sa >= firstDynamicSlot_ ? sa : sb) - firstDynamicSlot_)];
}

// Indices dos contatos em fatias contiguas por ilha, e separacao entre ilhas pequenas e grandes.
inline void PhysicsWorld::SortContactsByIsland() {
  const size_t contactCount = contacts_.size(), islandCount = solverIslands_.size();
  contactIslId_.resize(contactCount);
  for (size_t i = 0; i < contactCount; ++i) {
    contactIslId_[i] = IslandOf(contacts_[i].sa, contacts_[i].sb);
    ++solverIslands_[contactIslId_[i]].contactCount;
  }
  uint32_t bOff = 0, cOff = 0;
  solverIslCursor_.resize(islandCount);
  for (size_t id = 0; id < islandCount; ++id) {
    PhysicsIsland& isl = solverIslands_[id];
    isl.bodyBegin = bOff;
    bOff += isl.bodyCount;
    isl.contactBegin = solverIslCursor_[id] = cOff;
    cOff += isl.contactCount;
  }
  islandContactOrder_.resize(contactCount);
  for (size_t i = 0; i < contactCount; ++i) islandContactOrder_[solverIslCursor_[contactIslId_[i]]++] = static_cast<uint32_t>(i);

  smallIslands_.clear();
  largeIslandContacts_.clear();
  for (const PhysicsIsland& isl : solverIslands_) {
    if (isl.contactCount <= kLargeIslandContacts) {
      smallIslands_.push_back(isl.id);
      continue;
    }
    const auto first = islandContactOrder_.begin() + isl.contactBegin;
    largeIslandContacts_.insert(largeIslandContacts_.end(), first, first + isl.contactCount);
  }
}

// Juntas em fatias contiguas por ilha, na ordem de cadastro.
inline void PhysicsWorld::SortJointsByIsland() {
  largeIslandJoints_.clear();
  if (activeJoints_.empty()) return;
  const size_t jointCount = activeJoints_.size();
  jointIslId_.resize(jointCount);
  for (size_t i = 0; i < jointCount; ++i) {
    jointIslId_[i] = IslandOf(activeJoints_[i].sa, activeJoints_[i].sb);
    PhysicsIsland& isl = solverIslands_[jointIslId_[i]];
    ++isl.jointCount;
    if (isl.contactCount > kLargeIslandContacts) largeIslandJoints_.push_back(static_cast<uint32_t>(i));
  }
  uint32_t off = 0;
  for (size_t id = 0; id < solverIslands_.size(); ++id) {
    solverIslands_[id].jointBegin = solverIslCursor_[id] = off;
    off += solverIslands_[id].jointCount;
  }
  islandJointOrder_.resize(jointCount);
  for (size_t i = 0; i < jointCount; ++i) islandJointOrder_[solverIslCursor_[jointIslId_[i]]++] = static_cast<uint32_t>(i);
}

inline void PhysicsWorld::SolveSmallIslands() {
  if (smallIslands_.empty()) return;
  stats.colorsUsed = 1;
  stats.largestColorBucket = static_cast<int>(smallIslands_.size());
  JobSystem::Get().ParallelFor(smallIslands_.size(), 16, [&](size_t b, size_t e) {
    for (size_t k = b; k < e; ++k) {
      const PhysicsIsland& isl = solverIslands_[smallIslands_[k]];
      const uint32_t cb = isl.contactBegin, ce = cb + isl.contactCount;
      for (int it = 0; it < solverIterations; ++it) {
        for (uint32_t q = 0; q < isl.jointCount; ++q) SolveJoint(activeJoints_[islandJointOrder_[isl.jointBegin + q]]);
        for (uint32_t idx = cb; idx < ce; ++idx) SolveSingleContactDense(contacts_[islandContactOrder_[idx]]);
      }
    }
  });
}

inline void PhysicsWorld::SolveLargeIslands(size_t solverCount, StepTimer& timer) {
  colorGraph_.BuildDenseSubset(contacts_, largeIslandContacts_, firstDynamicSlot_, solverCount);
  timer.Lap(stats.hybridColorMs);
  stats.fallbackContacts = static_cast<int>(colorGraph_.buckets[ConstraintColorGraph::kMaxColors - 1].size());
  int largeColors = 0;
  for (const auto& bucket : colorGraph_.buckets) {
    if (bucket.empty()) continue;
    ++largeColors;
    stats.largestColorBucket = std::max(stats.largestColorBucket, static_cast<int>(bucket.size()));
  }
  stats.colorsUsed = std::max(stats.colorsUsed, largeColors);
  BuildSimdBatches();
  timer.Lap(stats.hybridBatchMs);
  // shortcut: juntas de ilhas grandes rodam em uma thread; colorir junto com os contatos se passar de alguns milhares.
  for (int it = 0; it < solverIterations; ++it) {
    for (uint32_t i : largeIslandJoints_) SolveJoint(activeJoints_[i]);
    SolveContactsColoredAoSoA();
  }
  timer.Lap(stats.hybridAoSoAMs);
}

// ------------------------------------------------------------------ sono
// Uma ilha so dorme quando todos os corpos dela estao parados ha meio segundo.
inline void PhysicsWorld::UpdateIslandsAndSleep(const StepIO& io) {
  stats.islands = 0;
  if (activeIndices_.empty()) return;
  UpdateSleepTimers(io);
  sleepSets_.Reset(activeIndices_.size());
  for (const PairEntry& kv : curPairs_) {
    if (!kv.info.trigger) UniteForSleep(io, kv.info.a, kv.info.b);
  }
  for (const JointSolve& j : activeJoints_) {
    const Joint& joint = j.slot->joint;
    if (joint.type == JointType::Hinge && joint.enableMotor && joint.motorSpeed != 0.f && joint.maxMotorTorque > 0.f) {
      KeepAwake(joint.bodyA);   // motor fraco arranca devagar: parado agora nao quer dizer em repouso
      KeepAwake(joint.bodyB);
    }
    if (joint.bodyA != kNoEntity && joint.bodyB != kNoEntity) UniteForSleep(io, joint.bodyA, joint.bodyB);
  }
  vehicles_.ForEach([&](VehicleId, const Vehicle& v) {
    if (!VehicleUsable(io, v)) return;
    for (const WheelCollider& w : v.wheels)
      if (w.isGrounded && w.ground < io.n) UniteForSleep(io, v.chassis, w.ground);
  });
  ApplyIslandSleep(io);
}

inline void PhysicsWorld::UniteForSleep(const StepIO& io, Entity a, Entity b) {
  if (io.rb[a].IsDynamic() && io.rb[b].IsDynamic() && activeMapStamp_[a] == frameStamp_ && activeMapStamp_[b] == frameStamp_) {
    sleepSets_.Unite(entityToActive_[a], entityToActive_[b]);
  }
}

inline void PhysicsWorld::KeepAwake(Entity e) noexcept {
  if (e != kNoEntity && activeMapStamp_[e] == frameStamp_) islandKeep_[entityToActive_[e]] = 1;
}

inline void PhysicsWorld::UpdateSleepTimers(const StepIO& io) {
  const size_t activeCount = activeIndices_.size();
  if (activeMapStamp_.size() < io.n) {
    entityToActive_.resize(io.n, 0);
    activeMapStamp_.resize(io.n, 0);
  }
  islandKeep_.resize(activeCount);
  JobSystem::Get().ParallelFor(activeCount, 1024, [&](size_t b, size_t e) {
    for (size_t k = b; k < e; ++k) {
      const Entity ent = activeIndices_[k];
      entityToActive_[ent] = static_cast<uint32_t>(k);
      activeMapStamp_[ent] = frameStamp_;
      Rigidbody& r = io.rb[ent];
      uint8_t keep = 0;
      if (r.IsDynamic() && !r.isSleeping) {
        const float thr2 = r.sleepThreshold * r.sleepThreshold;
        if (r.velocity.SqrMagnitude() < thr2 && r.angularVelocity.SqrMagnitude() < thr2) {
          r.sleepTimer += io.dt;
          keep = r.sleepTimer <= 0.5f ? 1 : 0;
        } else {
          r.sleepTimer = 0.f;
          keep = 1;
        }
      }
      islandKeep_[k] = keep;
    }
  });
}

inline void PhysicsWorld::ApplyIslandSleep(const StepIO& io) {
  const size_t activeCount = activeIndices_.size();
  islandAwake_.assign(activeCount, 0);
  islandSeen_.assign(activeCount, 0);
  for (size_t k = 0; k < activeCount; ++k) {
    if (!io.rb[activeIndices_[k]].IsDynamic()) continue;
    const uint32_t root = sleepSets_.Find(static_cast<uint32_t>(k));
    if (islandKeep_[k]) islandAwake_[root] = 1;
    if (!islandSeen_[root]) {
      islandSeen_[root] = 1;
      ++stats.islands;
    }
  }
  std::atomic<int> awakeTotal{0}, restingTotal{0};
  JobSystem::Get().ParallelFor(activeCount, 1024, [&](size_t b, size_t e) {
    int awake = 0, resting = 0;
    for (size_t k = b; k < e; ++k) {
      Rigidbody& r = io.rb[activeIndices_[k]];
      if (!r.IsDynamic()) continue;
      if (islandAwake_[sleepSets_.Root(static_cast<uint32_t>(k))]) {
        r.isSleeping = false;
        ++awake;
        if (r.sleepTimer > 0.f) ++resting;   // parado, com o timer de sono correndo
      } else {
        r.isSleeping = true;
        r.velocity = r.angularVelocity = {};
      }
    }
    awakeTotal.fetch_add(awake, std::memory_order_relaxed);
    restingTotal.fetch_add(resting, std::memory_order_relaxed);
  });
  stats.awake += awakeTotal.load(std::memory_order_relaxed);
  stats.restingBodies = restingTotal.load(std::memory_order_relaxed);
}

}  // namespace Newtoon
