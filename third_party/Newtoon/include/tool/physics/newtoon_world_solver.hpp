// Newtoon Physics - PhysicsWorld: solver de contatos (corpos em SoA denso + lotes AoSoA de 4 contatos em SSE2).
// Incluido por newtoon_world.hpp; nao inclua direto.
#pragma once
#include "newtoon_world.hpp"

namespace Newtoon {

inline void PhysicsWorld::SolveConstraints(const StepIO& io) {
  ++frameStamp_;
  if (frameStamp_ == 0) {
    solverStamp_.assign(solverStamp_.size(), 0);
    activeMapStamp_.assign(activeMapStamp_.size(), 0);
    frameStamp_ = 1;
  }
  if (contacts_.empty()) {
    warmCache_.clear();
    warmPts_.clear();
  }
  CollectActiveJoints(io);
  if (contacts_.empty() && activeJoints_.empty()) return;
  StepTimer timer;
  BuildSolverStorage(io.rb, io.n);
  timer.Lap(stats.solverBuildMs);
  PreSolveDense(io.tf, io.dt);
  timer.Lap(stats.solverPreMs);
  if (enableWarmStarting) ApplyWarmStartDense();
  PreSolveJoints(io);
  timer.Lap(stats.solverWarmMs);
  SolveIslandsHybrid(io.rb);
  timer.Lap(stats.solverIterMs);
  StoreWarmCache();
  StoreJointImpulses(io);
  timer.Lap(stats.solverPostMs);
}

// Guarda os impulsos deste passo, por par, para o proximo comecar perto da solucao.
inline void PhysicsWorld::StoreWarmCache() {
  nextWarmCache_.clear();
  nextWarmPts_.clear();
  for (const Contact& c : contacts_) {
    curPairs_[c.pair].info.impulse += c.jn * c.strikeShare;
    if (!enableWarmStarting || !(c.jn > 1e-6f)) continue;
    const uint64_t k = Key(c.a, c.b);
    if (nextWarmCache_.empty() || nextWarmCache_.back().key != k) {
      nextWarmCache_.push_back({k, static_cast<uint32_t>(nextWarmPts_.size()), 0});
    }
    WarmEntry& we = nextWarmCache_.back();
    if (we.count < 8) {
      nextWarmPts_.push_back({c.p, c.n, c.jn, c.jt1, c.jt2});
      ++we.count;
    }
  }
  std::sort(nextWarmCache_.begin(), nextWarmCache_.end(), [](const WarmEntry& x, const WarmEntry& y) { return x.key < y.key; });
  warmCache_.swap(nextWarmCache_);
  warmPts_.swap(nextWarmPts_);
}

// ------------------------------------------------------------------ corpos participantes
inline uint32_t PhysicsWorld::PushSolverBody(Entity e, const Vec3& v, const Vec3& w) {
  const uint32_t slot = static_cast<uint32_t>(solverStorage_.linearVelocity.size());
  solverStorage_.linearVelocity.push_back(v);
  solverStorage_.angularVelocity.push_back(w);
  solverStorage_.inverseMass.push_back(0.f);
  solverStorage_.inverseInertiaWorld.push_back(SymMat3{});
  solverStorage_.entityIndex.push_back(e);
  return slot;
}

// Parado ou estatico usa o slot 0; cinematico em movimento ganha um slot somente leitura.
inline void PhysicsWorld::AssignFixedSlot(const std::vector<Rigidbody>& rb, Entity e) {
  if (e == kNoEntity || solverStamp_[e] == frameStamp_) return;
  const Rigidbody& r = rb[e];
  if (r.IsDynamic()) return;
  solverStamp_[e] = frameStamp_;
  const bool moving = r.isKinematic && (r.velocity.SqrMagnitude() > 0.f || r.angularVelocity.SqrMagnitude() > 0.f);
  solverSlot_[e] = moving ? PushSolverBody(e, r.velocity, r.angularVelocity) : 0u;
}

inline uint32_t PhysicsWorld::AssignDynamicSlot(Entity e) {
  if (e == kNoEntity) return 0u;
  if (solverStamp_[e] != frameStamp_) {
    solverStamp_[e] = frameStamp_;
    solverSlot_[e] = PushSolverBody(e, {}, {});
  }
  return solverSlot_[e];
}

// Slot 0 = corpo fixo; [1 .. firstDynamicSlot_-1] = cinematicos em movimento; depois, os dinamicos.
inline void PhysicsWorld::BuildSolverStorage(const std::vector<Rigidbody>& rb, size_t n) {
  if (solverStamp_.size() < n) {
    solverSlot_.resize(n, 0);
    solverStamp_.resize(n, 0);
  }
  solverStorage_.ClearSolverHot();
  solverStorage_.ReserveSolverHot(std::min(n + 1, (contacts_.size() + activeJoints_.size()) * 2 + 1));
  PushSolverBody(kNoEntity, {}, {});
  for (const Contact& c : contacts_) {
    AssignFixedSlot(rb, c.a);
    AssignFixedSlot(rb, c.b);
  }
  for (const JointSolve& j : activeJoints_) {
    AssignFixedSlot(rb, j.slot->joint.bodyA);
    AssignFixedSlot(rb, j.slot->joint.bodyB);
  }
  firstDynamicSlot_ = static_cast<uint32_t>(solverStorage_.linearVelocity.size());
  for (Contact& c : contacts_) {
    c.sa = AssignDynamicSlot(c.a);
    c.sb = AssignDynamicSlot(c.b);
  }
  for (JointSolve& j : activeJoints_) {
    j.sa = AssignDynamicSlot(j.slot->joint.bodyA);
    j.sb = AssignDynamicSlot(j.slot->joint.bodyB);
  }
  const size_t dynCount = solverStorage_.linearVelocity.size() - firstDynamicSlot_;
  JobSystem::Get().ParallelFor(dynCount, 512, [&](size_t b, size_t e) {
    for (size_t k = b; k < e; ++k) {
      const size_t s = firstDynamicSlot_ + k;
      const Entity id = solverStorage_.entityIndex[s];
      const Rigidbody& r = rb[id];
      solverStorage_.linearVelocity[s] = r.velocity;
      solverStorage_.angularVelocity[s] = r.angularVelocity;
      solverStorage_.inverseMass[s] = r.inverseMass;
      solverStorage_.inverseInertiaWorld[s] = InvInertiaWorldSym(r, cache_[id].R);
    }
  });
}

// ------------------------------------------------------------------ preparo dos contatos
// Restricao macia: hertz e amortecimento viram velocidade de correcao, massa e folga de impulso.
inline PhysicsWorld::Softness PhysicsWorld::MakeSoft(float hertz, float dampingRatio, float dt) noexcept {
  const float omega = 2.f * 3.14159265f * hertz;
  const float a1 = 2.f * dampingRatio + omega * dt;
  const float a2 = dt * omega * a1;
  return {omega / a1, a2 / (1.f + a2), 1.f / (1.f + a2)};
}

inline void PhysicsWorld::PreSolveDense(const std::vector<Transform>& tf, float dt) {
  const Softness soft = enableSoftConstraints ? MakeSoft(contactHertz, contactDampingRatio, dt) : Softness{baumgarte / dt, 1.f, 0.f};
  JobSystem::Get().ParallelFor(contacts_.size(), 256, [&](size_t b, size_t e) {
    for (size_t i = b; i < e; ++i) {
      Contact& c = contacts_[i];
      PreSolveContact(c, c.p - tf[c.a].position, c.p - tf[c.b].position, soft);
      LoadWarmImpulse(c);
    }
  });
}

inline void PhysicsWorld::PreSolveContact(Contact& c, const Vec3& ra, const Vec3& rbRel, const Softness& soft) const {
  const uint32_t sa = c.sa, sb = c.sb;
  const float ima = solverStorage_.inverseMass[sa], imb = solverStorage_.inverseMass[sb];
  const SymMat3& IA = solverStorage_.inverseInertiaWorld[sa];
  const SymMat3& IB = solverStorage_.inverseInertiaWorld[sb];
  c.invMassA = ima;
  c.invMassB = imb;

  c.jwaN = Cross(ra, c.n);
  c.jwbN = Cross(rbRel, c.n);
  c.wwaN = IA * c.jwaN;
  c.wwbN = IB * c.jwbN;
  const float kn = ima + imb + Dot(c.wwaN, c.jwaN) + Dot(c.wwbN, c.jwbN);
  c.normalMass = (kn > 1e-9f ? 1.f / kn : 0.f) * soft.massScale;
  c.impulseSoftScale = soft.impulseScale;

  const Vec3 vrel = (solverStorage_.linearVelocity[sb] + Cross(solverStorage_.angularVelocity[sb], rbRel)) -
                    (solverStorage_.linearVelocity[sa] + Cross(solverStorage_.angularVelocity[sa], ra));
  const float vn = Dot(vrel, c.n);
  const float pen = std::max(c.depth - slop, 0.f);
  const float push = std::min(4.f, soft.biasRate * pen), bounce = vn < -restitutionThreshold ? -c.e * vn : 0.f;
  c.bias = push + bounce;
  // Parte do impulso que e pancada; o resto so desfaz a sobreposicao e nao conta em impactForce.
  const float strike = std::max(0.f, -vn) + bounce;
  c.strikeShare = strike > 0.f ? strike / (strike + push) : 0.f;

  const Vec3 t = vrel - c.n * vn;
  if (t.SqrMagnitude() > 1e-8f) c.t1 = Normalized(t);
  else c.t1 = Normalized(Cross(c.n, std::fabs(c.n.x) > 0.9f ? Vec3{0.f, 1.f, 0.f} : Vec3{1.f, 0.f, 0.f}));
  c.t2 = Normalized(Cross(c.n, c.t1));

  c.jwaT1 = Cross(ra, c.t1);
  c.jwbT1 = Cross(rbRel, c.t1);
  c.wwaT1 = IA * c.jwaT1;
  c.wwbT1 = IB * c.jwbT1;
  const float kt1 = ima + imb + Dot(c.wwaT1, c.jwaT1) + Dot(c.wwbT1, c.jwbT1);
  c.tangentMass = kt1 > 1e-9f ? 1.f / kt1 : 0.f;

  c.jwaT2 = Cross(ra, c.t2);
  c.jwbT2 = Cross(rbRel, c.t2);
  c.wwaT2 = IA * c.jwaT2;
  c.wwbT2 = IB * c.jwbT2;
  const float kt2 = ima + imb + Dot(c.wwaT2, c.jwaT2) + Dot(c.wwbT2, c.jwbT2);
  c.tangentMass2 = kt2 > 1e-9f ? 1.f / kt2 : 0.f;
}

// Impulso inicial = o do ponto mais proximo do mesmo par no passo anterior.
inline void PhysicsWorld::LoadWarmImpulse(Contact& c) const {
  c.jn = c.jt1 = c.jt2 = 0.f;
  if (!enableWarmStarting || warmCache_.empty()) return;
  const uint64_t pairKey = Key(c.a, c.b);
  const auto it = std::lower_bound(warmCache_.begin(), warmCache_.end(), pairKey,
                                   [](const WarmEntry& e, uint64_t key) { return e.key < key; });
  if (it == warmCache_.end() || it->key != pairKey) return;
  const WarmPoint* wp = warmPts_.data() + it->first;
  float bestD2 = 0.04f;
  const WarmPoint* best = nullptr;
  for (uint8_t m = 0; m < it->count; ++m) {
    const float d2 = (c.p - wp[m].p).SqrMagnitude();
    if (d2 < bestD2 && Dot(c.n, wp[m].n) > 0.9f) {
      bestD2 = d2;
      best = wp + m;
    }
  }
  if (!best) return;
  c.jn = best->jn * warmStartFactor;
  c.jt1 = best->jt1 * warmStartFactor;
  c.jt2 = best->jt2 * warmStartFactor;
}

inline void PhysicsWorld::ApplyWarmStartDense() {
  int warmCount = 0;
  for (const auto& c : contacts_) {
    if (c.jn <= 0.f && std::fabs(c.jt1) <= 0.f && std::fabs(c.jt2) <= 0.f) continue;
    ++warmCount;
    const Vec3 P = c.n * c.jn + c.t1 * c.jt1 + c.t2 * c.jt2;
    if (c.sa >= firstDynamicSlot_) {
      solverStorage_.linearVelocity[c.sa] -= P * c.invMassA;
      solverStorage_.angularVelocity[c.sa] -= c.wwaN * c.jn + c.wwaT1 * c.jt1 + c.wwaT2 * c.jt2;
    }
    if (c.sb >= firstDynamicSlot_) {
      solverStorage_.linearVelocity[c.sb] += P * c.invMassB;
      solverStorage_.angularVelocity[c.sb] += c.wwbN * c.jn + c.wwbT1 * c.jt1 + c.wwbT2 * c.jt2;
    }
  }
  stats.warmStartedContacts += warmCount;
}

// ------------------------------------------------------------------ iteracoes
inline void PhysicsWorld::SolveSingleContactDense(Contact& c) {
  Vec3 va = solverStorage_.linearVelocity[c.sa];
  Vec3 wa = solverStorage_.angularVelocity[c.sa];
  Vec3 vb = solverStorage_.linearVelocity[c.sb];
  Vec3 wb = solverStorage_.angularVelocity[c.sb];

  // Resolve atrito (tangentes) ANTES do impulso normal (padrao Box2D v3): usa o estado de velocidades ja equilibrado
  // pelos 4 cantos da iteracao anterior e garante que a nao-penetracao normal seja a ultima projecao satisfeita.
  const float maxF = c.mu * c.jn;
  {
    const float vt1 = Dot(vb - va, c.t1) + Dot(wb, c.jwbT1) - Dot(wa, c.jwaT1);
    float dj = -c.tangentMass * vt1;
    const float old = c.jt1;
    c.jt1 = std::clamp(old + dj, -maxF, maxF);
    dj = c.jt1 - old;
    va -= c.t1 * (c.invMassA * dj);
    wa -= c.wwaT1 * dj;
    vb += c.t1 * (c.invMassB * dj);
    wb += c.wwbT1 * dj;
  }

  {
    const float vt2 = Dot(vb - va, c.t2) + Dot(wb, c.jwbT2) - Dot(wa, c.jwaT2);
    float dj = -c.tangentMass2 * vt2;
    const float old = c.jt2;
    c.jt2 = std::clamp(old + dj, -maxF, maxF);
    dj = c.jt2 - old;
    va -= c.t2 * (c.invMassA * dj);
    wa -= c.wwaT2 * dj;
    vb += c.t2 * (c.invMassB * dj);
    wb += c.wwbT2 * dj;
  }

  {
    const float vn = Dot(vb - va, c.n) + Dot(wb, c.jwbN) - Dot(wa, c.jwaN);
    float dj = c.normalMass * (c.bias - vn) - c.impulseSoftScale * c.jn;
    const float old = c.jn;
    c.jn = std::max(0.f, old + dj);
    dj = c.jn - old;
    va -= c.n * (c.invMassA * dj);
    wa -= c.wwaN * dj;
    vb += c.n * (c.invMassB * dj);
    wb += c.wwbN * dj;
  }

  if (c.sa >= firstDynamicSlot_) {
    solverStorage_.linearVelocity[c.sa] = va;
    solverStorage_.angularVelocity[c.sa] = wa;
  }
  if (c.sb >= firstDynamicSlot_) {
    solverStorage_.linearVelocity[c.sb] = vb;
    solverStorage_.angularVelocity[c.sb] = wb;
  }
}

inline void PhysicsWorld::LoadBatchLane(ContactSimdBatch4& batch, uint8_t l, uint32_t cIdx) const {
  const Contact& c = contacts_[cIdx];
  batch.bodyA[l] = c.sa;
  batch.bodyB[l] = c.sb;
  batch.contactIdx[l] = cIdx;
  batch.nx[l] = c.n.x;
  batch.ny[l] = c.n.y;
  batch.nz[l] = c.n.z;
  batch.t1x[l] = c.t1.x;
  batch.t1y[l] = c.t1.y;
  batch.t1z[l] = c.t1.z;
  batch.t2x[l] = c.t2.x;
  batch.t2y[l] = c.t2.y;
  batch.t2z[l] = c.t2.z;
  batch.jwaNx[l] = c.jwaN.x;
  batch.jwaNy[l] = c.jwaN.y;
  batch.jwaNz[l] = c.jwaN.z;
  batch.jwbNx[l] = c.jwbN.x;
  batch.jwbNy[l] = c.jwbN.y;
  batch.jwbNz[l] = c.jwbN.z;
  batch.jwaT1x[l] = c.jwaT1.x;
  batch.jwaT1y[l] = c.jwaT1.y;
  batch.jwaT1z[l] = c.jwaT1.z;
  batch.jwbT1x[l] = c.jwbT1.x;
  batch.jwbT1y[l] = c.jwbT1.y;
  batch.jwbT1z[l] = c.jwbT1.z;
  batch.jwaT2x[l] = c.jwaT2.x;
  batch.jwaT2y[l] = c.jwaT2.y;
  batch.jwaT2z[l] = c.jwaT2.z;
  batch.jwbT2x[l] = c.jwbT2.x;
  batch.jwbT2y[l] = c.jwbT2.y;
  batch.jwbT2z[l] = c.jwbT2.z;
  batch.wwaNx[l] = c.wwaN.x;
  batch.wwaNy[l] = c.wwaN.y;
  batch.wwaNz[l] = c.wwaN.z;
  batch.wwbNx[l] = c.wwbN.x;
  batch.wwbNy[l] = c.wwbN.y;
  batch.wwbNz[l] = c.wwbN.z;
  batch.wwaT1x[l] = c.wwaT1.x;
  batch.wwaT1y[l] = c.wwaT1.y;
  batch.wwaT1z[l] = c.wwaT1.z;
  batch.wwbT1x[l] = c.wwbT1.x;
  batch.wwbT1y[l] = c.wwbT1.y;
  batch.wwbT1z[l] = c.wwbT1.z;
  batch.wwaT2x[l] = c.wwaT2.x;
  batch.wwaT2y[l] = c.wwaT2.y;
  batch.wwaT2z[l] = c.wwaT2.z;
  batch.wwbT2x[l] = c.wwbT2.x;
  batch.wwbT2y[l] = c.wwbT2.y;
  batch.wwbT2z[l] = c.wwbT2.z;
  batch.invMassA[l] = c.invMassA;
  batch.invMassB[l] = c.invMassB;
  batch.normalMass[l] = c.normalMass;
  batch.tangentMass1[l] = c.tangentMass;
  batch.tangentMass2[l] = c.tangentMass2;
  batch.bias[l] = c.bias;
  batch.softScale[l] = c.impulseSoftScale;
  batch.mu[l] = c.mu;
  batch.jn[l] = c.jn;
  batch.jt1[l] = c.jt1;
  batch.jt2[l] = c.jt2;
}

// Faixa sem contato: massa zero, entao o lote nao altera corpo nenhum por ela.
inline void PhysicsWorld::ClearBatchLane(ContactSimdBatch4& batch, uint8_t l) noexcept {
  batch.bodyA[l] = batch.bodyB[l] = batch.contactIdx[l] = 0u;
  batch.invMassA[l] = batch.invMassB[l] = 0.f;
  batch.normalMass[l] = batch.tangentMass1[l] = batch.tangentMass2[l] = 0.f;
  batch.bias[l] = batch.softScale[l] = batch.mu[l] = 0.f;
  batch.jn[l] = batch.jt1[l] = batch.jt2[l] = 0.f;
}

inline void PhysicsWorld::BuildSimdBatches() {
  for (uint32_t colIdx = 0; colIdx < ConstraintColorGraph::kMaxColors - 1; ++colIdx) {
    const auto& bucket = colorGraph_.buckets[colIdx];
    auto& batches = colorBatches_[colIdx];
    batches.resize((bucket.size() + 3) / 4);
    JobSystem::Get().ParallelFor(batches.size(), 32, [&](size_t bb, size_t be) {
      for (size_t bi = bb; bi < be; ++bi) {
        const size_t base = bi * 4;
        const uint8_t lanes = static_cast<uint8_t>(std::min<size_t>(4, bucket.size() - base));
        batches[bi].laneCount = lanes;
        for (uint8_t l = 0; l < lanes; ++l) LoadBatchLane(batches[bi], l, bucket[base + l]);
        for (uint8_t l = lanes; l < 4; ++l) ClearBatchLane(batches[bi], l);
      }
    });
  }
}

#ifdef NEWTOON_SIMD_SSE2
inline __m128 PhysicsWorld::LoadVec3x4Component(const Vec3& v0, const Vec3& v1, const Vec3& v2, const Vec3& v3,
                                                __m128& outX, __m128& outY, __m128& outZ) noexcept {
  __m128 r0 = _mm_setr_ps(v0.x, v0.y, v0.z, 0.f);
  __m128 r1 = _mm_setr_ps(v1.x, v1.y, v1.z, 0.f);
  __m128 r2 = _mm_setr_ps(v2.x, v2.y, v2.z, 0.f);
  __m128 r3 = _mm_setr_ps(v3.x, v3.y, v3.z, 0.f);
  _MM_TRANSPOSE4_PS(r0, r1, r2, r3);
  outX = r0;
  outY = r1;
  outZ = r2;
  return r3;
}

inline __m128 PhysicsWorld::Dot3x4(__m128 x, __m128 y, __m128 z, const float* dx, const float* dy, const float* dz) noexcept {
  return _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, _mm_load_ps(dx)), _mm_mul_ps(y, _mm_load_ps(dy))), _mm_mul_ps(z, _mm_load_ps(dz)));
}

// Transpoe de volta para AoS e escreve so nos corpos dinamicos (nunca no slot estatico ou cinematico).
inline void PhysicsWorld::StoreBatchBodies(const uint32_t* slots, uint8_t lanes, __m128 vx, __m128 vy, __m128 vz,
                                           __m128 wx, __m128 wy, __m128 wz) {
  __m128 vPad = _mm_setzero_ps(), wPad = _mm_setzero_ps();
  _MM_TRANSPOSE4_PS(vx, vy, vz, vPad);
  _MM_TRANSPOSE4_PS(wx, wy, wz, wPad);
  alignas(16) float v[4][4], w[4][4];
  _mm_store_ps(v[0], vx);
  _mm_store_ps(v[1], vy);
  _mm_store_ps(v[2], vz);
  _mm_store_ps(v[3], vPad);
  _mm_store_ps(w[0], wx);
  _mm_store_ps(w[1], wy);
  _mm_store_ps(w[2], wz);
  _mm_store_ps(w[3], wPad);
  for (uint8_t l = 0; l < lanes; ++l) {
    if (slots[l] < firstDynamicSlot_) continue;
    solverStorage_.linearVelocity[slots[l]] = {v[l][0], v[l][1], v[l][2]};
    solverStorage_.angularVelocity[slots[l]] = {w[l][0], w[l][1], w[l][2]};
  }
}

// Quatro contatos de uma vez, sem corpos em comum: carrega as velocidades, resolve os tres eixos em registradores e grava.
inline void PhysicsWorld::SolveBatch4AoSoA(ContactSimdBatch4& b) {
  const auto& lv = solverStorage_.linearVelocity;
  const auto& av = solverStorage_.angularVelocity;
  const uint32_t *A = b.bodyA, *B = b.bodyB;
  __m128 vax, vay, vaz, wax, way, waz, vbx, vby, vbz, wbx, wby, wbz;
  LoadVec3x4Component(lv[A[0]], lv[A[1]], lv[A[2]], lv[A[3]], vax, vay, vaz);
  LoadVec3x4Component(av[A[0]], av[A[1]], av[A[2]], av[A[3]], wax, way, waz);
  LoadVec3x4Component(lv[B[0]], lv[B[1]], lv[B[2]], lv[B[3]], vbx, vby, vbz);
  LoadVec3x4Component(av[B[0]], av[B[1]], av[B[2]], av[B[3]], wbx, wby, wbz);
  const __m128 zero = _mm_setzero_ps(), ima = _mm_load_ps(b.invMassA), imb = _mm_load_ps(b.invMassB);

  auto relVel = [&](const float* dx, const float* dy, const float* dz, const float* jwax, const float* jway, const float* jwaz,
                    const float* jwbx, const float* jwby, const float* jwbz) noexcept {
    const __m128 lin = Dot3x4(_mm_sub_ps(vbx, vax), _mm_sub_ps(vby, vay), _mm_sub_ps(vbz, vaz), dx, dy, dz);
    return _mm_sub_ps(_mm_add_ps(lin, Dot3x4(wbx, wby, wbz, jwbx, jwby, jwbz)), Dot3x4(wax, way, waz, jwax, jway, jwaz));
  };
  auto apply = [&](__m128 delta, const float* dx, const float* dy, const float* dz, const float* wwax, const float* wway,
                   const float* wwaz, const float* wwbx, const float* wwby, const float* wwbz) noexcept {
    const __m128 dX = _mm_load_ps(dx), dY = _mm_load_ps(dy), dZ = _mm_load_ps(dz);
    const __m128 da = _mm_mul_ps(ima, delta), db = _mm_mul_ps(imb, delta);
    vax = _mm_sub_ps(vax, _mm_mul_ps(dX, da));
    vay = _mm_sub_ps(vay, _mm_mul_ps(dY, da));
    vaz = _mm_sub_ps(vaz, _mm_mul_ps(dZ, da));
    wax = _mm_sub_ps(wax, _mm_mul_ps(_mm_load_ps(wwax), delta));
    way = _mm_sub_ps(way, _mm_mul_ps(_mm_load_ps(wway), delta));
    waz = _mm_sub_ps(waz, _mm_mul_ps(_mm_load_ps(wwaz), delta));
    vbx = _mm_add_ps(vbx, _mm_mul_ps(dX, db));
    vby = _mm_add_ps(vby, _mm_mul_ps(dY, db));
    vbz = _mm_add_ps(vbz, _mm_mul_ps(dZ, db));
    wbx = _mm_add_ps(wbx, _mm_mul_ps(_mm_load_ps(wwbx), delta));
    wby = _mm_add_ps(wby, _mm_mul_ps(_mm_load_ps(wwby), delta));
    wbz = _mm_add_ps(wbz, _mm_mul_ps(_mm_load_ps(wwbz), delta));
  };

  // Tangentes antes da normal (Box2D v3): a nao-penetracao e a ultima projecao de cada iteracao.
  const __m128 oldJn = _mm_load_ps(b.jn);
  const __m128 maxF = _mm_mul_ps(_mm_load_ps(b.mu), oldJn), minF = _mm_sub_ps(zero, maxF);
  auto friction = [&](float* jt, const float* mass, __m128 vt) noexcept {
    const __m128 old = _mm_load_ps(jt);
    const __m128 dj = _mm_sub_ps(zero, _mm_mul_ps(_mm_load_ps(mass), vt));
    const __m128 now = _mm_min_ps(maxF, _mm_max_ps(minF, _mm_add_ps(old, dj)));
    _mm_store_ps(jt, now);
    return _mm_sub_ps(now, old);
  };
  const __m128 d1 = friction(b.jt1, b.tangentMass1, relVel(b.t1x, b.t1y, b.t1z, b.jwaT1x, b.jwaT1y, b.jwaT1z, b.jwbT1x, b.jwbT1y, b.jwbT1z));
  apply(d1, b.t1x, b.t1y, b.t1z, b.wwaT1x, b.wwaT1y, b.wwaT1z, b.wwbT1x, b.wwbT1y, b.wwbT1z);
  const __m128 d2 = friction(b.jt2, b.tangentMass2, relVel(b.t2x, b.t2y, b.t2z, b.jwaT2x, b.jwaT2y, b.jwaT2z, b.jwbT2x, b.jwbT2y, b.jwbT2z));
  apply(d2, b.t2x, b.t2y, b.t2z, b.wwaT2x, b.wwaT2y, b.wwaT2z, b.wwbT2x, b.wwbT2y, b.wwbT2z);

  const __m128 vn = relVel(b.nx, b.ny, b.nz, b.jwaNx, b.jwaNy, b.jwaNz, b.jwbNx, b.jwbNy, b.jwbNz);
  const __m128 dj = _mm_sub_ps(_mm_mul_ps(_mm_load_ps(b.normalMass), _mm_sub_ps(_mm_load_ps(b.bias), vn)),
                               _mm_mul_ps(_mm_load_ps(b.softScale), oldJn));
  const __m128 newJn = _mm_max_ps(zero, _mm_add_ps(oldJn, dj));
  _mm_store_ps(b.jn, newJn);
  apply(_mm_sub_ps(newJn, oldJn), b.nx, b.ny, b.nz, b.wwaNx, b.wwaNy, b.wwaNz, b.wwbNx, b.wwbNy, b.wwbNz);

  StoreBatchBodies(A, b.laneCount, vax, vay, vaz, wax, way, waz);
  StoreBatchBodies(B, b.laneCount, vbx, vby, vbz, wbx, wby, wbz);
}
#endif

inline void PhysicsWorld::SolveBatchRange(std::vector<ContactSimdBatch4>& batches, size_t begin, size_t end) {
  for (size_t bi = begin; bi < end; ++bi) {
#ifdef NEWTOON_SIMD_SSE2
    SolveBatch4AoSoA(batches[bi]);
#else
    for (uint8_t l = 0; l < batches[bi].laneCount; ++l) SolveSingleContactDense(contacts_[batches[bi].contactIdx[l]]);
#endif
  }
}

inline void PhysicsWorld::SolveContactsColoredAoSoA() {
  for (uint32_t colIdx = 0; colIdx < ConstraintColorGraph::kMaxColors - 1; ++colIdx) {
    auto& batches = colorBatches_[colIdx];
    // Menos de 16 lotes roda nesta thread: acordar o pool custaria mais do que resolver.
    if (batches.size() < 16) SolveBatchRange(batches, 0, batches.size());
    else JobSystem::Get().ParallelFor(batches.size(), 16, [&](size_t bb, size_t be) { SolveBatchRange(batches, bb, be); });
  }
  for (uint32_t contactIdx : colorGraph_.buckets[ConstraintColorGraph::kMaxColors - 1]) {
    SolveSingleContactDense(contacts_[contactIdx]);
  }
}

inline void PhysicsWorld::FlushSimdImpulsesAndBodies(std::vector<Rigidbody>& rb, bool flushBatches) {
#ifdef NEWTOON_SIMD_SSE2
  if (flushBatches) {
    for (uint32_t colIdx = 0; colIdx < ConstraintColorGraph::kMaxColors - 1; ++colIdx) {
      for (const ContactSimdBatch4& b : colorBatches_[colIdx]) {
        for (uint8_t l = 0; l < b.laneCount; ++l) {
          Contact& c = contacts_[b.contactIdx[l]];
          c.jn = b.jn[l];
          c.jt1 = b.jt1[l];
          c.jt2 = b.jt2[l];
        }
      }
    }
  }
#else
  (void)flushBatches;
#endif
  const size_t dynCount = solverStorage_.linearVelocity.size() - firstDynamicSlot_;
  JobSystem::Get().ParallelFor(dynCount, 512, [&](size_t b, size_t e) {
    for (size_t k = b; k < e; ++k) {
      const size_t s = firstDynamicSlot_ + k;
      const Entity id = solverStorage_.entityIndex[s];
      rb[id].velocity = solverStorage_.linearVelocity[s];
      rb[id].angularVelocity = solverStorage_.angularVelocity[s];
      rb[id].Restrain();
    }
  });
}

}  // namespace Newtoon
