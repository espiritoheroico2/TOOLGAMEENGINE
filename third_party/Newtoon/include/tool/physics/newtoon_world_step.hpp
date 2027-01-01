// Newtoon Physics - PhysicsWorld: passo fixo (atividade, integracao, broad-phase, CCD, sono por corpo e eventos).
// Incluido por newtoon_world.hpp; nao inclua direto.
#pragma once
#include "newtoon_world.hpp"

namespace Newtoon {

// Contrato explicito (WS-02): valida igualdade estrita entre tf, rb e col e finitude de dt.
// Retorna false e preenche stats.contractError + LastError() em vez de truncar silenciosamente pelo menor vetor.
inline bool PhysicsWorld::Simulate(std::vector<Transform>& tf, std::vector<Rigidbody>& rb, const std::vector<Collider>& col, float dt) {
  stats = Stats{};
  if (tf.size() != rb.size() || tf.size() != col.size()) {
    stats.contractError = true;
    simError_ = "PhysicsWorld::Simulate: tamanhos divergentes entre Transform, Rigidbody e Collider";
    return false;
  }
  if (!std::isfinite(dt) || dt < 0.f || !std::isfinite(fixedDt) || fixedDt <= 0.f ||
      !std::isfinite(stepBudgetMs) || stepBudgetMs < 0.f || maxStepsPerFrame <= 0) {
    stats.contractError = true;
    simError_ = "PhysicsWorld::Simulate: configuracao numerica invalida (dt/fixedDt/stepBudgetMs/maxStepsPerFrame)";
    return false;
  }
  broadphaseCapped = false;
  simError_.clear();
  if (dt > 0.25f) {
    stats.dtClamped = true;
    simError_ = "PhysicsWorld::Simulate: dt acima de 0,25 s foi cortado; dt e em segundos";
  }

  const size_t n = tf.size();
  stats.bodies = static_cast<int>(n);
  if (enableInterpolation && prevPoses_.size() != n) {
    prevPoses_.resize(n);
    for (size_t i = 0; i < n; ++i) prevPoses_[i] = {tf[i].position, tf[i].rotation};
  } else if (!enableInterpolation && !prevPoses_.empty()) {
    std::vector<Pose>().swap(prevPoses_);
  }

  acc_ += std::clamp(dt, 0.f, 0.25f);
  int steps = 0;
  bool budgetHit = false;
  const auto simStart = std::chrono::steady_clock::now();
  // Quantos passos cabem no orcamento, pelo custo medio dos ultimos passos; o resto vira passo maior.
  int stretch = 1;
  if (keepRealTime && stepBudgetMs > 0.f && stepCostMs_ > 0.f) {
    const int needed = static_cast<int>(acc_ / fixedDt);
    const int fits = std::max(1, std::min(maxStepsPerFrame, static_cast<int>(stepBudgetMs / stepCostMs_)));
    if (needed > fits) stretch = std::clamp((needed + fits - 1) / fits, 1, std::max(1, maxStepStretch));
  }
  stats.stepStretch = stretch;
  stats.simulatedSec = 0.f;
  for (;;) {
    const bool slow = enableAdaptiveStep && slowHold_ >= slowHoldSteps && WorldStillSlow(rb);
    const int scale = std::max(slow ? 2 : 1, stretch);
    const float stepDt = fixedDt * static_cast<float>(scale);
    if (!(acc_ >= stepDt && steps < maxStepsPerFrame)) break;
    stepScale_ = scale;
    if (onFixedStep) onFixedStep(stepDt);
    const auto stepStart = std::chrono::steady_clock::now();
    Step({tf, rb, col, n, stepDt});
    const float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - stepStart).count();
    stepCostMs_ = stepCostMs_ > 0.f ? stepCostMs_ * 0.8f + ms * 0.2f : ms;
    acc_ -= stepDt;
    stats.simulatedSec += stepDt;
    ++steps;
    stats.slowStepping = slow;
    if (stepBudgetMs > 0.f && acc_ >= stepDt &&
        std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - simStart).count() >= stepBudgetMs) {
      budgetHit = true;
      break;
    }
  }
  // Corte por limite/orcamento: descarta so os passos INTEIROS atrasados e mantem a fracao (acc_ < stepDt),
  // assim Alpha() continua coerente e nao zera (antes zerava e um quadro desenhava a pose anterior).
  const float cutDt = fixedDt * static_cast<float>(stepScale_);
  if (budgetHit || steps == maxStepsPerFrame) {
    stats.hitStepLimit = budgetHit || acc_ >= cutDt;
    if (acc_ >= cutDt) acc_ = std::fmod(acc_, cutDt);
  }
  stats.steps = steps;
  if (stats.sanitizedBodies > 0 && simError_.empty()) {
    simError_ = "PhysicsWorld::Simulate: corpo com NaN ou infinito na pose, velocidade ou forca; o valor foi zerado";
  }
  if (badColliders_ > 0) RefreshBadColliders(col);
  if (badColliders_ > 0 && simError_.empty()) {
    simError_ = "PhysicsWorld::Simulate: colisor com medida invalida (NaN, infinito ou negativa); medida minima aplicada";
  }
  if (steps == 0 && cache_.size() != n) {
    if (Prepare(tf, rb, col, n)) ++stats.broadphaseBuilds;
    else ++stats.broadphaseRefits;
  }
  return true;
}

inline bool PhysicsWorld::WorldStillSlow(const std::vector<Rigidbody>& rb) {
  if (kinematicCount_ > 0) {
    slowHold_ = 0;
    return false;
  }
  const float lin2 = slowSpeed * slowSpeed * 4.f, ang2 = slowAngular * slowAngular * 4.f;
  std::atomic<bool> fast{false};
  JobSystem::Get().ParallelFor(activeIndices_.size(), 2048, [&](size_t b, size_t e) {
    if (fast.load(std::memory_order_relaxed)) return;
    for (size_t k = b; k < e; ++k) {
      const Rigidbody& r = rb[activeIndices_[k]];
      if (r.velocity.SqrMagnitude() > lin2 || r.angularVelocity.SqrMagnitude() > ang2) {
        fast.store(true, std::memory_order_relaxed);
        return;
      }
    }
  });
  if (fast.load()) {
    slowHold_ = 0;
    return false;
  }
  return true;
}

// Sanitiza NaN/Inf em velocidades/forcas/poses para impedir corrupcao em cascata da simulacao (WS-02).
inline bool PhysicsWorld::SanitizeVelocityAndForces(Rigidbody& r) noexcept {
  bool fixed = false;
  if (!r.velocity.IsFinite()) {
    r.velocity = {};
    fixed = true;
  }
  if (!r.angularVelocity.IsFinite()) {
    r.angularVelocity = {};
    fixed = true;
  }
  if (!r.forceAccumulator.IsFinite()) {
    r.forceAccumulator = {};
    fixed = true;
  }
  if (!r.torqueAccumulator.IsFinite()) {
    r.torqueAccumulator = {};
    fixed = true;
  }
  return fixed;
}

inline bool PhysicsWorld::SanitizePose(Transform& t) noexcept {
  bool fixed = false;
  if (!t.position.IsFinite()) {
    t.position = {};
    fixed = true;
  }
  if (!t.rotation.IsFinite()) {
    t.rotation = {0.f, 0.f, 0.f, 1.f};
    fixed = true;
  }
  return fixed;
}

inline bool PhysicsWorld::KinematicMoves(const Rigidbody& r) noexcept {
  return r.isKinematic && (r.velocity.SqrMagnitude() > 1e-8f || r.angularVelocity.SqrMagnitude() > 1e-8f);
}
inline bool PhysicsWorld::IsBodyActive(const StepIO& io, size_t i) noexcept {
  if (!io.col[i].enabled) return false;
  const Rigidbody& r = io.rb[i];
  return (r.IsDynamic() && !r.isSleeping) || KinematicMoves(r);
}

inline void PhysicsWorld::Step(const StepIO& io) {
  StepTimer timer;
  WakeVehicles(io);
  UpdateJointGroups(io);
  const bool incremental = cache_.size() == io.n && shapeHashes_.size() == io.n && boxes_.size() == io.n &&
                           bodyFlags_.size() == io.n && wasActive_.size() == io.n && bvhBodyCount_ == io.n && staticBuilt_;
  if (wasActive_.size() != io.n) wasActive_.assign(io.n, 1);

  const bool useRegistry = incremental && !enableExternalVerifyProbe && registryReady_ && regMask_.size() >= io.n;
  if (useRegistry) CollectActiveFromRegistry(io);
  else CollectActiveByScan(io, incremental);
  SavePreviousPoses(io, incremental);
  if (activeIndices_.empty()) {
    FinishIdleStep(io, useRegistry);
    return;
  }

  lodStep_ = lodTick_++;
  if (simLod.enabled && !FilterActiveByLod(io)) {
    ++stats.idleSteps;
    return;
  }

  IntegrateVelocities(io);
  timer.Lap(stats.integrateMs);

  if (PrepareBodies(io.tf, io.rb, io.col, io.n, incremental ? &prepList_ : nullptr)) ++stats.broadphaseBuilds;
  else ++stats.broadphaseRefits;
  StepVehicles(io);
  timer.Lap(stats.prepareMs);

  if (!BroadPhase(io)) return;
  timer.Lap(stats.broadphaseMs);

  NarrowPhase(io);
  timer.Lap(stats.narrowphaseMs);

  SolveConstraints(io);
  std::sort(curPairs_.begin(), curPairs_.end(), [](const PairEntry& x, const PairEntry& y) { return x.key < y.key; });
  timer.Lap(stats.solverMs);

  ApplyCcd(io);
  timer.Lap(stats.ccdMs);

  IntegratePositions(io);
  CorrectJointPositions(io);
  if (!enableIslands || io.n == 0) SleepBodiesAlone(io);
  else UpdateIslandsAndSleep(io);
  if (enableAdaptiveStep) UpdateSlowHold(io);
  EmitCollisionEvents(io);
  timer.Lap(stats.finishMs);
}

// ------------------------------------------------------------------ quem participa do passo
inline void PhysicsWorld::AddPrep(Entity e, size_t n) {
  if (e < n && prepStamp_[e] != prepEpoch_) {
    prepStamp_[e] = prepEpoch_;
    prepList_.push_back(e);
  }
}

// Caminho rapido WS-03: custo estritamente O(A + K + D + L), sem tocar nos corpos estaticos/dormindo.
inline void PhysicsWorld::CollectActiveFromRegistry(const StepIO& io) {
  if (prepStamp_.size() < io.n) prepStamp_.assign(io.n, 0);
  if (++prepEpoch_ == 0) {
    prepStamp_.assign(io.n, 0);
    prepEpoch_ = 1;
  }
  PromoteNotifiedBodies(io);
  if (autoWakeBodies) PromoteStrayBodies(io);
  activeIndices_.clear();
  prepList_.clear();
  CompactAwakeBodies(io);
  CompactMovingKinematics(io);
  DrainDirtyAndLodBodies(io);
}

// Corpos notificados de fora (NotifyBodyAwake / NotifyBodyChanged / NotifyBodyKinematic).
inline void PhysicsWorld::PromoteNotifiedBodies(const StepIO& io) {
  for (Entity e : activity_.newlyActivated) {
    if (e < regMask_.size()) regMask_[e] &= static_cast<uint8_t>(~kRegNewlyActive);
    if (e >= io.n) continue;
    const Rigidbody& r = io.rb[e];
    const Collider& c = io.col[e];
    if (c.enabled && r.IsDynamic() && !r.isSleeping && (regMask_[e] & kRegAwake) == 0) {
      regMask_[e] |= kRegAwake;
      activity_.awakeBodies.push_back(e);
    }
    if (c.enabled && r.isKinematic && (regMask_[e] & kRegKin) == 0) {
      regMask_[e] |= kRegKin;
      activity_.movingKinematics.push_back(e);
    }
    if (c.hullLods != nullptr && (regMask_[e] & kRegLod) == 0) {
      regMask_[e] |= kRegLod;
      activity_.lodBodies.push_back(e);
    }
  }
  activity_.newlyActivated.clear();
}

// Dinamico acordado (ou com forca guardada) que ninguem notificou. Forca em corpo dormindo ficaria acumulando.
inline void PhysicsWorld::PromoteStrayBodies(const StepIO& io) {
  strays_.clear();
  std::mutex mtx;
  JobSystem::Get().ParallelFor(io.n, 8192, [&](size_t b, size_t e) {
    for (size_t i = b; i < e; ++i) {
      Rigidbody& r = io.rb[i];
      if ((regMask_[i] & kRegAwake) != 0 || !r.IsDynamic() || !io.col[i].enabled) continue;
      if (r.isSleeping && r.forceAccumulator.SqrMagnitude() == 0.f && r.torqueAccumulator.SqrMagnitude() == 0.f) continue;
      std::lock_guard<std::mutex> lock(mtx);
      strays_.push_back(static_cast<Entity>(i));
    }
  });
  std::sort(strays_.begin(), strays_.end());   // a ordem nao pode depender das threads
  for (Entity e : strays_) {
    io.rb[e].WakeUp();
    regMask_[e] |= kRegAwake;
    activity_.awakeBodies.push_back(e);
  }
}

// Compacta awakeBodies no lugar e monta activeIndices_ (O(A)).
inline void PhysicsWorld::CompactAwakeBodies(const StepIO& io) {
  size_t write = 0;
  for (size_t k = 0; k < activity_.awakeBodies.size(); ++k) {
    const Entity e = activity_.awakeBodies[k];
    if (e < io.n && io.col[e].enabled && io.rb[e].IsDynamic() && !io.rb[e].isSleeping) {
      activity_.awakeBodies[write++] = e;
      activeIndices_.push_back(e);
      AddPrep(e, io.n);
      wasActive_[e] = 1;
    } else if (e < io.n) {
      regMask_[e] &= static_cast<uint8_t>(~kRegAwake);
      if (wasActive_[e]) {
        AddPrep(e, io.n);  // sincroniza a pose final de repouso ou desativacao uma ultima vez
        wasActive_[e] = 0;
      }
    }
  }
  activity_.awakeBodies.resize(write);
}

inline void PhysicsWorld::CompactMovingKinematics(const StepIO& io) {
  size_t write = 0;
  for (size_t k = 0; k < activity_.movingKinematics.size(); ++k) {
    const Entity e = activity_.movingKinematics[k];
    if (e < io.n && io.col[e].enabled && io.rb[e].isKinematic) {
      activity_.movingKinematics[write++] = e;
      AddPrep(e, io.n);
      if (KinematicMoves(io.rb[e])) {
        activeIndices_.push_back(e);
        wasActive_[e] = 1;
      } else {
        wasActive_[e] = 0;
      }
    } else if (e < io.n) {
      regMask_[e] &= static_cast<uint8_t>(~kRegKin);
      if (wasActive_[e]) {
        AddPrep(e, io.n);
        wasActive_[e] = 0;
      }
    }
  }
  activity_.movingKinematics.resize(write);
  kinematicCount_ = write;
}

inline void PhysicsWorld::DrainDirtyAndLodBodies(const StepIO& io) {
  for (Entity e : activity_.dirtyBodies) {
    if (e < regMask_.size()) regMask_[e] &= static_cast<uint8_t>(~kRegDirty);
    AddPrep(e, io.n);
  }
  activity_.dirtyBodies.clear();

  size_t write = 0;
  for (size_t k = 0; k < activity_.lodBodies.size(); ++k) {
    const Entity e = activity_.lodBodies[k];
    if (e < io.n && io.col[e].hullLods != nullptr) {
      activity_.lodBodies[write++] = e;
      AddPrep(e, io.n);
    } else if (e < io.n) {
      regMask_[e] &= static_cast<uint8_t>(~kRegLod);
    }
  }
  activity_.lodBodies.resize(write);
}

// Caminho de integridade (Debug) ou primeiro passo, antes de o registro existir: varre todos, com 1 em 32 conferido sempre.
inline bool PhysicsWorld::ScanVerifies(size_t i, uint32_t phase) noexcept {
  constexpr uint32_t kVerifyStride = 32;
  return ((static_cast<uint32_t>(i) + phase) % kVerifyStride) == 0;
}
inline bool PhysicsWorld::ScanSkips(size_t i, uint32_t phase) const noexcept {
  return (bodyFlags_[i] & (kBodyDynamic | kBodyKinematic | kBodyHasLod)) == 0 && !wasActive_[i] && !ScanVerifies(i, phase);
}
inline bool PhysicsWorld::ScanNeedsPrep(const StepIO& io, size_t i, bool active, uint32_t phase) const noexcept {
  return active || wasActive_[i] || io.rb[i].isKinematic || (bodyFlags_[i] & kBodyHasLod) != 0 || ScanVerifies(i, phase);
}

inline void PhysicsWorld::CollectActiveByScan(const StepIO& io, bool incremental) {
  constexpr size_t kScanGrain = 2048;
  const size_t n = io.n, numScan = n > 0 ? (n + kScanGrain - 1) / kScanGrain : 0;
  scanActOff_.assign(numScan + 1, 0);
  scanPrepOff_.assign(numScan + 1, 0);
  const uint32_t phase = stepCounter_++;
  std::atomic<size_t> kinematicTotal{0};
  const size_t grain = n < 65536 ? std::max<size_t>(numScan, 1) : 1;

  JobSystem::Get().ParallelFor(numScan, grain, [&](size_t cb, size_t ce) {
    for (size_t c = cb; c < ce; ++c) {
      size_t nAct = 0, nPrep = 0, kin = 0;
      const size_t b = c * kScanGrain, e = std::min(n, b + kScanGrain);
      for (size_t i = b; i < e; ++i) {
        if (incremental && ScanSkips(i, phase)) continue;
        if (io.rb[i].isKinematic && io.col[i].enabled) ++kin;
        const bool a = IsBodyActive(io, i);
        if (a) ++nAct;
        if (incremental && ScanNeedsPrep(io, i, a, phase)) ++nPrep;
      }
      scanActOff_[c + 1] = nAct;
      scanPrepOff_[c + 1] = nPrep;
      if (kin > 0) kinematicTotal.fetch_add(kin, std::memory_order_relaxed);
    }
  });
  for (size_t c = 0; c < numScan; ++c) {
    scanActOff_[c + 1] += scanActOff_[c];
    scanPrepOff_[c + 1] += scanPrepOff_[c];
  }
  kinematicCount_ = kinematicTotal.load(std::memory_order_relaxed);
  activeIndices_.resize(scanActOff_[numScan]);
  prepList_.resize(scanPrepOff_[numScan]);
  if (numScan == 0) return;

  JobSystem::Get().ParallelFor(numScan, grain, [&](size_t cb, size_t ce) {
    for (size_t c = cb; c < ce; ++c) {
      size_t aOut = scanActOff_[c], pOut = scanPrepOff_[c];
      const size_t b = c * kScanGrain, e = std::min(n, b + kScanGrain);
      for (size_t i = b; i < e; ++i) {
        if (incremental && ScanSkips(i, phase)) continue;
        const bool a = IsBodyActive(io, i);
        if (a) activeIndices_[aOut++] = static_cast<Entity>(i);
        if (incremental && ScanNeedsPrep(io, i, a, phase)) prepList_[pOut++] = static_cast<Entity>(i);
        wasActive_[i] = a ? 1 : 0;
      }
    }
  });
}

inline void PhysicsWorld::SavePreviousPoses(const StepIO& io, bool incremental) {
  if (!enableInterpolation || prevPoses_.size() != io.n) return;
  if (!incremental) {
    for (size_t i = 0; i < io.n; ++i) prevPoses_[i] = {io.tf[i].position, io.tf[i].rotation};
    return;
  }
  JobSystem::Get().ParallelFor(prepList_.size(), 2048, [&](size_t b, size_t e) {
    for (size_t k = b; k < e; ++k) {
      const Entity idx = prepList_[k];
      prevPoses_[idx] = {io.tf[idx].position, io.tf[idx].rotation};
    }
  });
}

// Ninguem ativo: so atualiza a BVH do que mudou e fecha os contatos abertos.
inline void PhysicsWorld::FinishIdleStep(const StepIO& io, bool usedRegistry) {
  if (usedRegistry) {
    if (!prepList_.empty()) {
      if (PrepareBodies(io.tf, io.rb, io.col, io.n, &prepList_)) ++stats.broadphaseBuilds;
      else ++stats.broadphaseRefits;
    }
  } else if (ShapeInputsChanged(io.tf, io.rb, io.col, io.n)) {
    if (Prepare(io.tf, io.rb, io.col, io.n)) ++stats.broadphaseBuilds;
    else ++stats.broadphaseRefits;
  }
  curPairs_.clear();
  if (!prevPairs_.empty() || recheckRest_) EmitCollisionEvents(io);   // mundo parado continua O(1)
  ++stats.idleSteps;
}

// ------------------------------------------------------------------ integracao
// Simulation LOD (WS-05/4.1.E). Devolve false se ninguem sobrou para o passo completo.
inline bool PhysicsWorld::FilterActiveByLod(const StepIO& io) {
  const float redR2 = simLod.reducedRadius * simLod.reducedRadius;
  const float proxR2 = simLod.proxyRadius * simLod.proxyRadius;
  const uint32_t proxDiv = std::max<uint32_t>(1u, simLod.proxyDivisor);
  lodFilteredActive_.clear();
  lodFilteredActive_.reserve(activeIndices_.size());
  for (Entity i : activeIndices_) {
    const float d2 = LodDistance2(io, i);
    if (!LodStepsSkipped(d2, lodStep_)) {
      lodFilteredActive_.push_back(i);
    } else if (d2 > redR2 && d2 <= proxR2) {
      // Proxy: integracao balistica leve a cada proxDiv passos, preservando velocidade e sem narrowphase/solver.
      if ((lodStep_ % proxDiv) == 0u && io.rb[i].IsDynamic() && !io.rb[i].isSleeping) {
        const float pdt = io.dt * static_cast<float>(proxDiv);
        Rigidbody& r = io.rb[i];
        const Vec3 g = r.overrideGravity ? r.gravity : gravity;
        if (r.useGravity && g.IsFinite()) r.velocity += g * (r.gravityScale * pdt);
        r.velocity *= 1.f / (1.f + std::max(0.f, r.linearDamping) * pdt);
        r.Restrain();
        io.tf[i].position += r.velocity * pdt;
        if (SanitizePose(io.tf[i])) ++stats.sanitizedBodies;
      }
    }
    // > proxyRadius => Dormant: velocidade e estado preservados na memoria com 0 custo de CPU.
  }
  activeIndices_.swap(lodFilteredActive_);
  return !activeIndices_.empty();
}

// Corpo fora do raio completo pula passos; alem do raio reduzido nunca entra no passo completo.
inline bool PhysicsWorld::LodStepsSkipped(float dist2, uint32_t lodStep) const noexcept {
  if (dist2 <= simLod.fullRadius * simLod.fullRadius) return false;
  if (dist2 > simLod.reducedRadius * simLod.reducedRadius) return true;
  return (lodStep % std::max<uint32_t>(1u, simLod.reducedDivisor)) != 0u;
}

// Corpo em LOD reduzido anda menos vezes, com um passo maior.
inline float PhysicsWorld::EffectiveDt(const StepIO& io, Entity i) const noexcept {
  if (!simLod.enabled || LodDistance2(io, i) <= simLod.fullRadius * simLod.fullRadius) return io.dt;
  return io.dt * static_cast<float>(std::max<uint32_t>(1u, simLod.reducedDivisor));
}

inline void PhysicsWorld::IntegrateVelocities(const StepIO& io) {
  std::atomic<int> sanitizedTotal{0};
  JobSystem::Get().ParallelFor(activeIndices_.size(), 512, [&](size_t b, size_t e) {
    int localSanitized = 0;
    for (size_t idx = b; idx < e; ++idx) {
      const Entity i = activeIndices_[idx];
      Rigidbody& r = io.rb[i];
      if (SanitizeVelocityAndForces(r) | SanitizePose(io.tf[i])) ++localSanitized;
      r.grounded = false;
      if (!r.IsDynamic()) {
        r.forceAccumulator = r.torqueAccumulator = {};
        continue;
      }
      const float effDt = EffectiveDt(io, i);
      const Vec3 g = r.overrideGravity ? r.gravity : gravity;
      if (r.useGravity && g.IsFinite()) r.velocity += g * (r.gravityScale * effDt);
      r.velocity += r.forceAccumulator * (r.inverseMass * effDt);
      if (!r.freezeRotation && r.torqueAccumulator.SqrMagnitude() != 0.f) {
        r.angularVelocity += InvInertiaWorldSym(r, io.tf[i].rotation.ToMat3()) * r.torqueAccumulator * effDt;
      }
      r.forceAccumulator = r.torqueAccumulator = {};
      r.velocity *= 1.f / (1.f + std::max(0.f, r.linearDamping) * effDt);
      r.angularVelocity *= 1.f / (1.f + std::max(0.f, r.angularDamping) * effDt);
      r.Restrain();
    }
    if (localSanitized > 0) sanitizedTotal.fetch_add(localSanitized, std::memory_order_relaxed);
  });
  stats.sanitizedBodies += sanitizedTotal.load(std::memory_order_relaxed);
}

// Gira `q` por um vetor de rotacao pequeno (radianos, no mundo).
inline void PhysicsWorld::Rotate(Quat& q, const Vec3& turn) noexcept {
  const Quat d = Quat{turn.x * 0.5f, turn.y * 0.5f, turn.z * 0.5f, 0.f} * q;
  q = Quat{q.x + d.x, q.y + d.y, q.z + d.z, q.w + d.w}.Normalized();
}

inline void PhysicsWorld::IntegratePositions(const StepIO& io) {
  JobSystem::Get().ParallelFor(activeIndices_.size(), 512, [&](size_t b, size_t e) {
    for (size_t idx = b; idx < e; ++idx) {
      const Entity i = activeIndices_[idx];
      const Rigidbody& r = io.rb[i];
      if (r.IsStatic() || (r.isSleeping && !r.isKinematic)) continue;
      const float effDt = EffectiveDt(io, i);
      Transform& t = io.tf[i];
      t.position += r.velocity * effDt;
      const Vec3 w = r.angularVelocity;
      if (w.SqrMagnitude() > 1e-12f) {
        Rotate(t.rotation, w * effDt);
      }
      SanitizePose(t);
    }
  });
}

inline void PhysicsWorld::ApplyCcd(const StepIO& io) {
  JobSystem::Get().ParallelFor(activeIndices_.size(), 512, [&](size_t b, size_t e) {
    for (size_t idx = b; idx < e; ++idx) {
      const Entity i = activeIndices_[idx];
      const Rigidbody& r = io.rb[i];
      if (!r.useCCD || !r.IsDynamic() || r.isSleeping) continue;
      const float reach = r.velocity.Magnitude() * io.dt;
      const float size = cache_[i].IsSphere() ? cache_[i].r : std::min({cache_[i].e.x, cache_[i].e.y, cache_[i].e.z});
      if (reach <= size) continue;
      const RaycastHit h = Raycast(cache_[i].c, r.velocity, reach + size, i);
      if (h.hit && !io.col[h.entity].isTrigger) {
        // Entra `slop` na superficie: encostar sem sobrepor nao gera contato e o corpo pararia no ar, sem quicar nem avisar.
        const float allow = std::max(0.f, h.distance - size + slop);
        io.tf[i].position += Normalized(r.velocity) * std::min(allow, reach) - r.velocity * io.dt;
      }
    }
  });
}

// ------------------------------------------------------------------ broad-phase
// Buffer linear plano por bloco (zero vector<vector>, WS-05/4.1.F). Devolve false se o tamanho nao cabe em size_t.
inline bool PhysicsWorld::BroadPhase(const StepIO& io) {
  const size_t activeCount = activeIndices_.size();
  const size_t numChunks = activeCount > 0 ? (activeCount + kBroadGrain - 1) / kBroadGrain : 0;
  if (broadChunkCap_ != 0 && numChunks > std::numeric_limits<size_t>::max() / broadChunkCap_) {
    broadphaseCapped = true;
    return false;
  }
  if (broadLinear_.size() < numChunks * broadChunkCap_) broadLinear_.resize(numChunks * broadChunkCap_);
  broadCount_.assign(numChunks, 0);
  broadOverflow_.clear();
  BroadShared shared;
  shared.budget = std::max<size_t>(1u, maxBroadphasePairs);
  JobSystem::Get().ParallelFor(numChunks, 1, [&](size_t cb, size_t ce) {
    for (size_t c = cb; c < ce; ++c) QueryBroadChunk(io, c, shared);
  });
  if (shared.hitCap.load(std::memory_order_relaxed)) broadphaseCapped = true;
  CompactBroadPairs(numChunks);
  stats.pairs += static_cast<int>(pairs_.size());
  return true;
}

inline bool PhysicsWorld::IdleAnimatedPair(const StepIO& io, Entity a, Entity b) noexcept {
  const Rigidbody &x = io.rb[a], &y = io.rb[b];
  if ((x.animatedGroup | y.animatedGroup) == 0 || x.IsDynamic() || y.IsDynamic()) return false;
  if (io.col[a].isTrigger || io.col[b].isTrigger) return false;
  if (x.animatedGroup == y.animatedGroup || x.IsStatic() || y.IsStatic()) return true;
  if (x.animatedGroup == 0 || y.animatedGroup == 0) return false;
  const float need = std::min(x.animatedHitSpeed, y.animatedHitSpeed);
  return (x.velocity - y.velocity).SqrMagnitude() < need * need;
}

inline void PhysicsWorld::QueryBroadChunk(const StepIO& io, size_t c, BroadShared& shared) {
  std::pair<Entity, Entity>* dst = broadLinear_.data() + c * broadChunkCap_;
  size_t cnt = 0;
  const size_t end = std::min(activeIndices_.size(), (c + 1) * kBroadGrain);
  for (size_t idx = c * kBroadGrain; idx < end; ++idx) {
    const Entity i = activeIndices_[idx];
    if (!valid_[i]) continue;
    auto emitPair = [&](Entity j) {
      if (IdleAnimatedPair(io, i, j) || JointBlocksPair(i, j)) return;
      if (shared.emitted.fetch_add(1, std::memory_order_relaxed) >= shared.budget) {
        shared.hitCap.store(true, std::memory_order_relaxed);
        return;
      }
      if (cnt < broadChunkCap_) {
        dst[cnt++] = {i, j};
      } else {
        std::lock_guard<std::mutex> lk(shared.overflowMtx);
        broadOverflow_.push_back({static_cast<uint32_t>(c), {i, j}});
        ++cnt;
      }
    };
    // O par de dois corpos ativos sai uma vez so: quem tem o menor indice emite.
    auto emitOnce = [&](Entity j) {
      if (j == i || (j < i && IsBodyActive(io, j))) return;
      emitPair(j);
    };
    const AABB& box = boxes_[i];
    if (io.rb[i].IsDynamic()) {
      staticBvh_.Query(box, emitPair);
      dynamicBvh_.Query(box, emitOnce);
      if (!kinematicBvh_.Empty()) kinematicBvh_.Query(box, emitOnce);
    } else {
      dynamicBvh_.Query(box, emitOnce);
      staticBvh_.Query(box, emitPair);
      kinematicBvh_.Query(box, emitOnce);
    }
  }
  broadCount_[c] = cnt;
}

inline void PhysicsWorld::CompactBroadPairs(size_t numChunks) {
  const size_t chunkCap = broadChunkCap_;
  size_t maxChunkCnt = 0;
  broadOff_.assign(numChunks + 1, 0);
  for (size_t c = 0; c < numChunks; ++c) {
    maxChunkCnt = std::max(maxChunkCnt, broadCount_[c]);
    broadOff_[c + 1] = broadOff_[c] + std::min(broadCount_[c], chunkCap);
  }
  const size_t linearTotal = broadOff_[numChunks];
  pairs_.resize(linearTotal + broadOverflow_.size());
  if (linearTotal > 0) {
    JobSystem::Get().ParallelFor(numChunks, 4, [&](size_t cb, size_t ce) {
      for (size_t c = cb; c < ce; ++c) {
        const size_t inSlice = std::min(broadCount_[c], chunkCap);
        if (inSlice > 0) {
          std::memcpy(pairs_.data() + broadOff_[c], broadLinear_.data() + c * chunkCap,
                      inSlice * sizeof(std::pair<Entity, Entity>));
        }
      }
    });
  }
  if (broadOverflow_.empty()) return;
  // Deterministico mesmo em caso raro de overflow: ordena por bloco e cresce broadChunkCap_ para o proximo passo.
  std::stable_sort(broadOverflow_.begin(), broadOverflow_.end(),
                   [](const BroadOverflowEntry& x, const BroadOverflowEntry& y) { return x.chunk < y.chunk; });
  for (size_t k = 0; k < broadOverflow_.size(); ++k) pairs_[linearTotal + k] = broadOverflow_[k].pair;
  while (broadChunkCap_ < maxChunkCnt && broadChunkCap_ < 65536) broadChunkCap_ *= 2;
}

// ------------------------------------------------------------------ fim do passo
// Sem ilhas: cada corpo dorme sozinho quando fica parado meio segundo.
inline void PhysicsWorld::SleepBodiesAlone(const StepIO& io) {
  for (const Entity i : activeIndices_) {
    Rigidbody& r = io.rb[i];
    if (!r.IsDynamic() || r.isSleeping) {
      if (!r.isSleeping) ++stats.awake;
      continue;
    }
    const float thr2 = r.sleepThreshold * r.sleepThreshold;
    if (r.velocity.SqrMagnitude() < thr2 && r.angularVelocity.SqrMagnitude() < thr2) {
      r.sleepTimer += io.dt;
      if (r.sleepTimer > 0.5f) {
        r.isSleeping = true;
        r.velocity = r.angularVelocity = {};
      }
    } else {
      r.sleepTimer = 0.f;
    }
    if (!r.isSleeping) ++stats.awake;
  }
}

inline void PhysicsWorld::UpdateSlowHold(const StepIO& io) {
  std::atomic<bool> fast{false};
  const float lin2 = slowSpeed * slowSpeed, ang2 = slowAngular * slowAngular;
  JobSystem::Get().ParallelFor(activeIndices_.size(), 2048, [&](size_t b, size_t e) {
    if (fast.load(std::memory_order_relaxed)) return;
    for (size_t k = b; k < e; ++k) {
      const Rigidbody& r = io.rb[activeIndices_[k]];
      if (r.velocity.SqrMagnitude() > lin2 || r.angularVelocity.SqrMagnitude() > ang2) {
        fast.store(true, std::memory_order_relaxed);
        return;
      }
    }
  });
  slowHold_ = (fast.load() || kinematicCount_ > 0) ? 0 : std::min(slowHold_ + 1, 1 << 20);
}

}  // namespace Newtoon
