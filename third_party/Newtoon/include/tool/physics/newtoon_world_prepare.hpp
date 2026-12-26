// Newtoon Physics - PhysicsWorld: formas, caixas, hash de mudanca e BVHs por mobilidade.
// Incluido por newtoon_world.hpp; nao inclua direto.
#pragma once
#include "newtoon_world.hpp"

namespace Newtoon {

inline uint64_t PhysicsWorld::HashShapeInput(const Transform& t, const Rigidbody& r, const Collider& c) noexcept {
  uint64_t h = 0xcbf29ce484222325ULL;
  h = Mix64(h, PairFloatBits(t.position.x, t.position.y));
  h = Mix64(h, PairFloatBits(t.position.z, t.rotation.x));
  h = Mix64(h, PairFloatBits(t.rotation.y, t.rotation.z));
  h = Mix64(h, PairFloatBits(t.rotation.w, c.radius));
  h = Mix64(h, PairFloatBits(c.extents.x, c.extents.y));
  h = Mix64(h, PairFloatBits(c.extents.z, c.offset.x));
  h = Mix64(h, PairFloatBits(c.offset.y, c.offset.z));
  h = Mix64(h, PairFloatBits(r.inverseInertiaLocal.x, r.inverseInertiaLocal.y));
  h = Mix64(h, PairFloatBits(r.inverseInertiaLocal.z, c.halfHeight));
  h = Mix64(h, PairFloatBits(c.hullScale.x, c.hullScale.y));
  h = Mix64(h, FloatBits(c.hullScale.z));
  h = Mix64(h, reinterpret_cast<uintptr_t>(c.hull));
  h = Mix64(h, reinterpret_cast<uintptr_t>(c.hullLods));
  const uint64_t meta = (static_cast<uint64_t>(c.layer) << 32) | (static_cast<uint64_t>(c.materialId) << 16) |
                        (static_cast<uint64_t>(c.type) << 8) | (c.isTrigger ? 1ULL : 0ULL) |
                        (c.enabled ? 2ULL : 0ULL) | (r.IsDynamic() ? 4ULL : 0ULL) | (r.isKinematic ? 8ULL : 0ULL);
  return Mix64(h, meta);
}

inline float ClampShapeDim(float v) noexcept { return (std::isfinite(v) && v > 1e-4f) ? v : 1e-4f; }
inline Vec3 FiniteOrZero(const Vec3& v) noexcept {
  return {std::isfinite(v.x) ? v.x : 0.f, std::isfinite(v.y) ? v.y : 0.f, std::isfinite(v.z) ? v.z : 0.f};
}
inline float ClampHullScale(float v) noexcept { return (std::isfinite(v) && v != 0.f) ? std::fabs(v) : 1.f; }

inline uint8_t PhysicsWorld::ComputeBodyFlags(const Rigidbody& r, const Collider& c) noexcept {
  uint8_t f = 0;
  if (r.IsDynamic()) f |= kBodyDynamic;
  if (r.isKinematic) f |= kBodyKinematic;
  if (r.isSleeping) f |= kBodySleeping;
  if (c.enabled) f |= kBodyEnabled;
  if (c.hullLods != nullptr) f |= kBodyHasLod;
  if (!HasValidSize(c)) f |= kBodyBadCol;
  return f;
}

inline const ConvexHull* PhysicsWorld::PickHull(const Transform& t, const Collider& c) const {
  if (c.type != ShapeType::CustomConvex) return nullptr;
  const ConvexHull* h = c.hull;
  if (c.hullLods) {
    if (!collisionFocus_.empty()) {
      float d2 = (t.position - collisionFocus_[0]).SqrMagnitude();
      for (size_t i = 1; i < collisionFocus_.size(); ++i) d2 = std::min(d2, (t.position - collisionFocus_[i]).SqrMagnitude());
      h = c.hullLods->Pick(chooseColliderLod(std::sqrt(d2), collisionLod));
    }
    else if (!h) h = c.hullLods->Max();
  }
  return h && h->Solid() ? h : nullptr;
}

inline PhysicsWorld::Shape PhysicsWorld::MakeShape(const Transform& t, const Collider& c, const Rigidbody& r, bool active,
                                                   const ConvexHull* hull,
                                                   AABB& outBox) {
  Shape s;
  if (active && c.enabled) s.flags |= kShapeValid;
  if (c.isTrigger) s.flags |= kShapeTrigger;
  s.layer = c.layer;

  if (!t.position.IsFinite() || !t.rotation.IsFinite()) {
    s.flags &= ~kShapeValid;
    outBox = {{1.f, 1.f, 1.f}, {-1.f, -1.f, -1.f}};
    return s;
  }

  const Vec3 off = FiniteOrZero(c.offset);
  if (hull) {
    s.R = t.rotation.ToMat3();
    s.c = t.position;
    s.hull = hull;
    s.hs[0] = ClampHullScale(c.hullScale.x);
    s.hs[1] = ClampHullScale(c.hullScale.y);
    s.hs[2] = ClampHullScale(c.hullScale.z);
    const Vec3 lc = (hull->bounds.min + hull->bounds.max) * 0.5f, he = (hull->bounds.max - hull->bounds.min) * 0.5f;
    const Vec3 hc{lc.x * s.hs[0], lc.y * s.hs[1], lc.z * s.hs[2]};
    s.e = {he.x * s.hs[0], he.y * s.hs[1], he.z * s.hs[2]};
    const Vec3 wc = s.c + s.R * hc;
    const Vec3 ex{std::fabs(s.R.r[0].x) * s.e.x + std::fabs(s.R.r[0].y) * s.e.y + std::fabs(s.R.r[0].z) * s.e.z,
                  std::fabs(s.R.r[1].x) * s.e.x + std::fabs(s.R.r[1].y) * s.e.y + std::fabs(s.R.r[1].z) * s.e.z,
                  std::fabs(s.R.r[2].x) * s.e.x + std::fabs(s.R.r[2].y) * s.e.y + std::fabs(s.R.r[2].z) * s.e.z};
    outBox = {wc - ex, wc + ex};
  } else if (c.type == ShapeType::Sphere) {
    s.flags |= kShapeSphere;
    s.r = ClampShapeDim(c.radius);
    s.e = {s.r, s.r, s.r};
    s.c = t.position;
    const bool rotateOffset = off.SqrMagnitude() != 0.f;
    const bool anisotropicInertia = r.IsDynamic() &&
                                    (r.inverseInertiaLocal.x != r.inverseInertiaLocal.y ||
                                     r.inverseInertiaLocal.y != r.inverseInertiaLocal.z);
    if (rotateOffset || anisotropicInertia) s.R = t.rotation.ToMat3();
    if (rotateOffset) s.c += s.R * off;
    outBox = {s.c - s.e, s.c + s.e};
  } else if (c.type == ShapeType::Cylinder) {
    s.flags |= kShapeCyl;
    s.r = ClampShapeDim(c.radius);
    s.hh = ClampShapeDim(CylHalfHeight(c));
    s.e = {s.r, s.hh, s.r};
    s.R = t.rotation.ToMat3();
    s.c = t.position + s.R * off;
    float ex[3];
    for (int k = 0; k < 3; ++k) {
      const float ay = std::fabs(At(s.R.r[k], 1));
      ex[k] = ay * s.hh + s.r * std::sqrt(std::max(0.f, 1.f - ay * ay));
    }
    outBox = {s.c - Vec3{ex[0], ex[1], ex[2]}, s.c + Vec3{ex[0], ex[1], ex[2]}};
  } else {
    s.R = t.rotation.ToMat3();
    s.c = t.position + s.R * off;
    s.e = {ClampShapeDim(c.extents.x), ClampShapeDim(c.extents.y), ClampShapeDim(c.extents.z)};
    const Vec3 ex{std::fabs(s.R.r[0].x) * s.e.x + std::fabs(s.R.r[0].y) * s.e.y + std::fabs(s.R.r[0].z) * s.e.z,
                  std::fabs(s.R.r[1].x) * s.e.x + std::fabs(s.R.r[1].y) * s.e.y + std::fabs(s.R.r[1].z) * s.e.z,
                  std::fabs(s.R.r[2].x) * s.e.x + std::fabs(s.R.r[2].y) * s.e.y + std::fabs(s.R.r[2].z) * s.e.z};
    outBox = {s.c - ex, s.c + ex};
  }
  return s;
}

inline bool PhysicsWorld::ShapeInputsChanged(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb,
                                             const std::vector<Collider>& col, size_t n) const {
  if (shapeHashes_.size() != n) return true;
  std::atomic<bool> changed{false};
  JobSystem::Get().ParallelFor(n, 8192, [&](size_t b, size_t e) {
    if (changed.load(std::memory_order_relaxed)) return;
    for (size_t i = b; i < e; ++i) {
      if (shapeHashes_[i] != HashShapeInput(tf[i], rb[i], col[i])) {
        changed.store(true, std::memory_order_relaxed);
        return;
      }
    }
  });
  return changed.load();
}

inline void PhysicsWorld::RebuildActivityRegistry(const std::vector<Rigidbody>& rb, const std::vector<Collider>& col, size_t n) {
  activity_.Clear();
  regMask_.assign(n, 0);
  for (size_t i = 0; i < n; ++i) {
    uint8_t m = 0;
    if (col[i].enabled && rb[i].IsDynamic() && !rb[i].isSleeping) {
      m |= kRegAwake;
      activity_.awakeBodies.push_back(static_cast<Entity>(i));
    } else if (col[i].enabled && rb[i].isKinematic) {
      m |= kRegKin;
      activity_.movingKinematics.push_back(static_cast<Entity>(i));
    }
    if (col[i].hullLods != nullptr) {
      m |= kRegLod;
      activity_.lodBodies.push_back(static_cast<Entity>(i));
    }
    regMask_[i] = m;
  }
  registryReady_ = true;
}

inline bool PhysicsWorld::Prepare(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb,
                                  const std::vector<Collider>& col, size_t n, bool forceFull) {
  return PrepareBodies(tf, rb, col, n, nullptr, forceFull);
}

// list = so estes corpos mudaram (nullptr = conferir todos). Devolve true se alguma BVH foi refeita.
inline bool PhysicsWorld::PrepareBodies(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb,
                                        const std::vector<Collider>& col, size_t n, const std::vector<Entity>* list,
                                        bool forceFull) {
  if (forceFull || !staticBuilt_ || bvhBodyCount_ != n || cache_.size() != n || shapeHashes_.size() != n ||
      boxes_.size() != n || bodyFlags_.size() != n || valid_.size() != n) {
    RebuildAllBodies(tf, rb, col, n);
    return true;
  }
  const MobilityChange changed = RefreshBodies(tf, rb, col, list);
  staticChanged_.clear();
  dynamicChanged_.clear();
  kinematicChanged_.clear();
  for (Entity e : prepChanged_) {
    const uint8_t bf = bodyFlags_[e];
    if (bf & kBodyDynamic) dynamicChanged_.push_back(e);
    else if (bf & kBodyKinematic) kinematicChanged_.push_back(e);
    else staticChanged_.push_back(e);
  }
  bool rebuilt = UpdateStaticBvh(changed.statics);
  rebuilt |= UpdateMovingBvh(dynamicBvh_, dynamicEntities_, dynamicChanged_, dynRefitSteps_, kBodyDynamic, changed.dynamics);
  rebuilt |= UpdateMovingBvh(kinematicBvh_, kinematicEntities_, kinematicChanged_, kinRefitSteps_, kBodyKinematic, changed.kinematics);
  return rebuilt;
}

inline void PhysicsWorld::RebuildAllBodies(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb,
                                           const std::vector<Collider>& col, size_t n) {
  cache_.resize(n);
  boxes_.resize(n);
  shapeHashes_.resize(n);
  bodyFlags_.resize(n, 0);
  wasActive_.assign(n, 1);
  valid_.assign(n, 1);
  badColliders_ = static_cast<size_t>(std::count_if(col.begin(), col.end(), [](const Collider& c) { return !HasValidSize(c); }));
  JobSystem::Get().ParallelFor(n, kPrepGrain, [&](size_t b, size_t e) {
    for (size_t i = b; i < e; ++i) {
      cache_[i] = MakeShape(tf[i], col[i], rb[i], true, PickHull(tf[i], col[i]), boxes_[i]);
      shapeHashes_[i] = HashShapeInput(tf[i], rb[i], col[i]);
      bodyFlags_[i] = ComputeBodyFlags(rb[i], col[i]);
      valid_[i] = cache_[i].IsValid() ? 1 : 0;
    }
  });
  RebuildActivityRegistry(rb, col, n);
  staticEntities_.clear();
  dynamicEntities_.clear();
  kinematicEntities_.clear();
  for (size_t i = 0; i < n; ++i) {
    if (!valid_[i]) continue;
    const uint8_t bf = bodyFlags_[i];
    if (bf & kBodyDynamic) dynamicEntities_.push_back(static_cast<Entity>(i));
    else if (bf & kBodyKinematic) kinematicEntities_.push_back(static_cast<Entity>(i));
    else staticEntities_.push_back(static_cast<Entity>(i));
  }
  staticBvh_.BuildSubset(boxes_, valid_, staticEntities_, true);
  dynamicBvh_.BuildSubset(boxes_, valid_, dynamicEntities_, false);
  kinematicBvh_.BuildSubset(boxes_, valid_, kinematicEntities_, false);
  bvhBodyCount_ = n;
  dynRefitSteps_ = 0;
  kinRefitSteps_ = 0;
  staticBuilt_ = true;
  prepChanged_.clear();
  recheckRest_ = true;
}

// Recalcula a forma de um corpo se algo mudou. Devolve true se so a caixa mudou; troca de mobilidade vai para `mob`.
inline bool PhysicsWorld::RefreshBody(size_t i, const Transform& t, const Rigidbody& r, const Collider& c, MobilityFlags& mob) {
  const uint8_t oldFlags = bodyFlags_[i], newFlags = ComputeBodyFlags(r, c);
  bodyFlags_[i] = newFlags;
  const uint64_t h = HashShapeInput(t, r, c);
  if (shapeHashes_[i] == h && !c.hullLods && oldFlags == newFlags) return false;
  if ((oldFlags ^ newFlags) & kBodyBadCol)
    mob.badColDelta.fetch_add((newFlags & kBodyBadCol) ? 1 : -1, std::memory_order_relaxed);
  if ((shapeHashes_[i] != h || oldFlags != newFlags) && i < hasRestPair_.size() && hasRestPair_[i])
    mob.resting.store(true, std::memory_order_relaxed);
  const AABB oldBox = boxes_[i];
  const char oldValid = valid_[i];
  cache_[i] = MakeShape(t, c, r, true, PickHull(t, c), boxes_[i]);
  shapeHashes_[i] = h;
  const char newValid = cache_[i].IsValid() ? 1 : 0;
  valid_[i] = newValid;

  constexpr uint8_t kMobMask = kBodyDynamic | kBodyKinematic;
  if (oldValid == newValid && (oldFlags & kMobMask) == (newFlags & kMobMask)) return newValid && !SameBox(oldBox, boxes_[i]);
  auto mark = [&](uint8_t f, char v) {
    if (!v) return;
    if (f & kBodyDynamic) mob.dynamics.store(true, std::memory_order_relaxed);
    else if (f & kBodyKinematic) mob.kinematics.store(true, std::memory_order_relaxed);
    else mob.statics.store(true, std::memory_order_relaxed);
  };
  mark(oldFlags, oldValid);
  mark(newFlags, newValid);
  return false;
}

inline PhysicsWorld::MobilityChange PhysicsWorld::RefreshBodies(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb,
                                                                const std::vector<Collider>& col, const std::vector<Entity>* list) {
  const size_t count = list ? list->size() : tf.size();
  const size_t numChunks = count > 0 ? (count + kPrepGrain - 1) / kPrepGrain : 0;
  MobilityFlags mob;
  prepOff_.assign(numChunks + 1, 0);
  prepChangedFlags_.assign(count, 0);
  JobSystem::Get().ParallelFor(numChunks, 1, [&](size_t cb, size_t ce) {
    for (size_t c = cb; c < ce; ++c) {
      size_t localChanged = 0;
      const size_t b = c * kPrepGrain, e = std::min(count, b + kPrepGrain);
      for (size_t idx = b; idx < e; ++idx) {
        const size_t i = list ? static_cast<size_t>((*list)[idx]) : idx;
        if (!RefreshBody(i, tf[i], rb[i], col[i], mob)) continue;
        prepChangedFlags_[idx] = 1;
        ++localChanged;
      }
      prepOff_[c + 1] = localChanged;
    }
  });
  for (size_t c = 0; c < numChunks; ++c) prepOff_[c + 1] += prepOff_[c];
  prepChanged_.resize(prepOff_[numChunks]);
  if (!prepChanged_.empty()) {
    JobSystem::Get().ParallelFor(numChunks, 1, [&](size_t cb, size_t ce) {
      for (size_t c = cb; c < ce; ++c) {
        size_t out = prepOff_[c];
        const size_t b = c * kPrepGrain, e = std::min(count, b + kPrepGrain);
        for (size_t idx = b; idx < e; ++idx) {
          if (prepChangedFlags_[idx]) prepChanged_[out++] = list ? (*list)[idx] : static_cast<Entity>(idx);
        }
      }
    });
  }
  if (mob.resting.load(std::memory_order_relaxed)) recheckRest_ = true;
  const int badDelta = mob.badColDelta.load(std::memory_order_relaxed);
  if (badDelta != 0) {
    const ptrdiff_t next = static_cast<ptrdiff_t>(badColliders_) + static_cast<ptrdiff_t>(badDelta);
    badColliders_ = next > 0 ? static_cast<size_t>(next) : 0;
  }
  return {mob.statics.load(std::memory_order_relaxed), mob.dynamics.load(std::memory_order_relaxed),
          mob.kinematics.load(std::memory_order_relaxed)};
}

// Revalida colisores quando badColliders_ > 0 (inclusive corpos dormindo que nao passaram por RefreshBodies).
inline void PhysicsWorld::RefreshBadColliders(const std::vector<Collider>& col) noexcept {
  size_t stillBad = 0;
  const size_t n = col.size();
  for (size_t i = 0; i < n; ++i) {
    const bool bad = !HasValidSize(col[i]);
    if (bad) ++stillBad;
    if (i < bodyFlags_.size()) {
      if (bad) bodyFlags_[i] |= kBodyBadCol;
      else bodyFlags_[i] &= static_cast<uint8_t>(~kBodyBadCol);
    }
  }
  badColliders_ = stillBad;
}

// Intocada quando nenhum corpo estatico mudou.
inline bool PhysicsWorld::UpdateStaticBvh(bool topologyChanged) {
  if (topologyChanged) {
    staticEntities_.clear();
    for (size_t i = 0; i < valid_.size(); ++i) {
      if (valid_[i] && (bodyFlags_[i] & (kBodyDynamic | kBodyKinematic)) == 0) staticEntities_.push_back(static_cast<Entity>(i));
    }
  } else if (staticChanged_.empty() || staticBvh_.RefitPartial(boxes_, valid_, staticChanged_)) {
    return false;
  }
  staticBvh_.BuildSubset(boxes_, valid_, staticEntities_, true);
  return true;
}

// Ajuste rapido das caixas; refaz a arvore a cada 60 passos ou quando um corpo entra ou sai do grupo.
inline bool PhysicsWorld::UpdateMovingBvh(BVH4& bvh, std::vector<Entity>& entities, const std::vector<Entity>& changed,
                                          size_t& refitSteps, uint8_t mask, bool topologyChanged) {
  constexpr size_t kRebuildInterval = 60;
  if (topologyChanged) {
    entities.clear();
    for (size_t i = 0; i < valid_.size(); ++i) {
      if (valid_[i] && (bodyFlags_[i] & mask) != 0) entities.push_back(static_cast<Entity>(i));
    }
  } else if (changed.empty()) {
    return false;
  } else if (!bvh.Empty() && refitSteps < kRebuildInterval && bvh.Refit(boxes_, valid_)) {
    ++refitSteps;
    return false;
  }
  bvh.BuildSubset(boxes_, valid_, entities, false);
  refitSteps = 0;
  return true;
}

}  // namespace Newtoon
