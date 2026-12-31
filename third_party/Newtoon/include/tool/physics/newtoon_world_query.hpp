// Newtoon Physics - PhysicsWorld: consultas de raio.
// Incluido por newtoon_world.hpp; nao inclua direto.
#pragma once
#include "newtoon_world.hpp"

namespace Newtoon {

inline RaycastHit PhysicsWorld::Raycast(const Vec3& origin, const Vec3& dirIn, float maxDistance, const RaycastFilter& filter) const {
  RaycastHit best;
  if (!origin.IsFinite() || !dirIn.IsFinite() || !std::isfinite(maxDistance) || maxDistance <= 0.f) return best;
  const Vec3 d = Normalized(dirIn);
  if (d.SqrMagnitude() < 0.5f) return best;
  float maxT = maxDistance;
  auto visit = [&](Entity e, float& mt) {
    float t;
    Vec3 nrm;
    if (RayBody(e, origin, d, mt, filter, t, nrm)) {
      mt = t;
      best.hit = true;
      best.distance = t;
      best.entity = e;
      best.normal = nrm;
      best.point = origin + d * t;
    }
  };
  staticBvh_.RayQuery(origin, d, maxT, visit);
  dynamicBvh_.RayQuery(origin, d, maxT, visit);
  kinematicBvh_.RayQuery(origin, d, maxT, visit);
  return best;
}

inline RaycastHit PhysicsWorld::Raycast(const Vec3& origin, const Vec3& dir, float maxDistance, Entity ignore) const {
  RaycastFilter f;
  f.ignore = ignore;
  return Raycast(origin, dir, maxDistance, f);
}

inline size_t PhysicsWorld::RaycastAll(const Vec3& origin, const Vec3& dirIn, float maxDistance, const RaycastFilter& filter,
                                       std::vector<RaycastHit>& out) const {
  out.clear();
  if (!origin.IsFinite() || !dirIn.IsFinite() || !std::isfinite(maxDistance) || maxDistance <= 0.f) return 0;
  const Vec3 d = Normalized(dirIn);
  if (d.SqrMagnitude() < 0.5f) return 0;
  float maxT = maxDistance;
  auto visit = [&](Entity e, float& mt) {
    float t;
    Vec3 nrm;
    if (!RayBody(e, origin, d, mt, filter, t, nrm)) return;
    RaycastHit h;
    h.hit = true;
    h.distance = t;
    h.entity = e;
    h.normal = nrm;
    h.point = origin + d * t;
    out.push_back(h);
  };
  staticBvh_.RayQuery(origin, d, maxT, visit);
  dynamicBvh_.RayQuery(origin, d, maxT, visit);
  kinematicBvh_.RayQuery(origin, d, maxT, visit);
  std::sort(out.begin(), out.end(), [](const RaycastHit& a, const RaycastHit& b) {
    return a.distance < b.distance || (a.distance == b.distance && a.entity < b.entity);
  });
  return out.size();
}

inline size_t PhysicsWorld::RaycastNonAlloc(const Vec3& origin, const Vec3& dirIn, float maxDistance, const RaycastFilter& filter,
                                            RaycastHit* buffer, size_t capacity) const {
  if (!origin.IsFinite() || !dirIn.IsFinite() || !std::isfinite(maxDistance) || maxDistance <= 0.f) return 0;
  const Vec3 d = Normalized(dirIn);
  if (buffer == nullptr || capacity == 0 || d.SqrMagnitude() < 0.5f) return 0;
  size_t count = 0;
  float maxT = maxDistance;
  auto visit = [&](Entity e, float& mt) {
    float t;
    Vec3 nrm;
    if (!RayBody(e, origin, d, mt, filter, t, nrm)) return;
    RaycastHit h;
    h.hit = true;
    h.distance = t;
    h.entity = e;
    h.normal = nrm;
    h.point = origin + d * t;
    size_t pos = count < capacity ? count : capacity - 1;
    if (count == capacity && !(t < buffer[pos].distance)) return;
    if (count < capacity) ++count;
    while (pos > 0 && buffer[pos - 1].distance > t) {
      buffer[pos] = buffer[pos - 1];
      --pos;
    }
    buffer[pos] = h;
  };
  staticBvh_.RayQuery(origin, d, maxT, visit);
  dynamicBvh_.RayQuery(origin, d, maxT, visit);
  kinematicBvh_.RayQuery(origin, d, maxT, visit);
  return count;
}

inline void PhysicsWorld::RaycastBatch(const Vec3* origins, const Vec3* directions, size_t count, float maxDistance,
                                       const RaycastFilter& filter,
                                       RaycastHit* out, size_t grain) const {
  if (count == 0 || !origins || !directions || !out) return;
  JobSystem::Get().ParallelFor(count, std::max<size_t>(grain, 1), [&](size_t b, size_t e) {
    for (size_t i = b; i < e; ++i) out[i] = Raycast(origins[i], directions[i], maxDistance, filter);
  });
}

inline void PhysicsWorld::SleepersTouching(const std::vector<Rigidbody>& rb, Entity e, std::vector<Entity>& out) const {
  if (e >= boxes_.size()) return;
  constexpr float kNear = 0.05f;                     // contato em repouso guarda uma folga pequena
  const AABB& a = boxes_[e];
  for (size_t i = 0; i < std::min(rb.size(), boxes_.size()); ++i) {
    if (i == e || !rb[i].IsDynamic() || !rb[i].isSleeping) continue;
    const AABB& b = boxes_[i];
    if (a.min.x > b.max.x + kNear || b.min.x > a.max.x + kNear || a.min.y > b.max.y + kNear || b.min.y > a.max.y + kNear ||
        a.min.z > b.max.z + kNear || b.min.z > a.max.z + kNear) continue;
    out.push_back(static_cast<Entity>(i));
  }
}

inline void PhysicsWorld::DisableBody(std::vector<Rigidbody>& rb, std::vector<Collider>& col, Entity e,
                                      std::vector<Entity>* woken) {
  if (e >= rb.size() || e >= col.size()) return;
  std::vector<Entity> resting;
  SleepersTouching(rb, e, resting);
  rb[e] = Rigidbody{};
  rb[e].SetMass(0.f);
  col[e].enabled = false;
  if (e < cache_.size()) cache_[e].flags &= static_cast<uint8_t>(~kShapeValid);   // os raios param de acertar ja
  RemoveJointsOf(e);
  NotifyBodyChanged(e);
  for (Entity i : resting) {
    rb[i].WakeUp();
    NotifyBodyAwake(i);
  }
  if (woken) woken->insert(woken->end(), resting.begin(), resting.end());
}

inline void PhysicsWorld::SetBodyEnabled(std::vector<Rigidbody>& rb, std::vector<Collider>& col, Entity e, bool on,
                                         std::vector<Entity>* woken) {
  if (e >= rb.size() || e >= col.size() || col[e].enabled == on) return;
  std::vector<Entity> up;
  SleepersTouching(rb, e, up);
  joints_.ForEach([&](JointId, const JointSlot& s) {
    const Entity other = s.joint.bodyA == e ? s.joint.bodyB : s.joint.bodyB == e ? s.joint.bodyA : kNoEntity;
    if (other != kNoEntity && other < rb.size() && rb[other].IsDynamic()) up.push_back(other);
  });
  col[e].enabled = on;
  if (on) {
    if (rb[e].IsDynamic()) up.push_back(e);
  } else {
    rb[e].isSleeping = true;
    if (e < cache_.size()) cache_[e].flags &= static_cast<uint8_t>(~kShapeValid);   // os raios param de acertar ja
  }
  NotifyBodyChanged(e);
  for (Entity i : up) {
    rb[i].WakeUp();
    NotifyBodyAwake(i);
  }
  if (woken) woken->insert(woken->end(), up.begin(), up.end());
}

inline RaycastHit PhysicsWorld::RaycastBruteForce(const Vec3& origin, const Vec3& dirIn, float maxDistance,
                                                   const RaycastFilter& filter) const {
  RaycastHit best;
  if (!origin.IsFinite() || !dirIn.IsFinite() || !std::isfinite(maxDistance) || maxDistance <= 0.f) return best;
  const Vec3 d = Normalized(dirIn);
  if (d.SqrMagnitude() < 0.5f) return best;
  float maxT = maxDistance;
  for (size_t i = 0; i < cache_.size(); ++i) {
    float t;
    Vec3 nrm;
    if (RayBody(static_cast<Entity>(i), origin, d, maxT, filter, t, nrm)) {
      maxT = t;
      best.hit = true;
      best.distance = t;
      best.entity = static_cast<Entity>(i);
      best.normal = nrm;
      best.point = origin + d * t;
    }
  }
  return best;
}

inline bool PhysicsWorld::PassesFilter(Entity e, const RaycastFilter& f) const {
  if (e >= cache_.size() || e == f.ignore) return false;
  const Shape& S = cache_[e];
  if (!S.IsValid()) return false;
  if (((f.layerMask >> (S.layer & 31u)) & 1u) == 0u) return false;
  if (S.IsTrigger() && (f.triggers == QueryTriggerInteraction::Ignore ||
                        (f.triggers == QueryTriggerInteraction::UseGlobal && !queryTriggersByDefault)))
    return false;
  return true;
}

inline bool PhysicsWorld::RayBody(Entity e, const Vec3& o, const Vec3& d, float maxT, const RaycastFilter& f,
                                  float& tOut, Vec3& nOut) const {
  if (!PassesFilter(e, f)) return false;
  const Shape& S = cache_[e];
  bool inside = false;
  if (!RayShape(S, o, d, maxT, tOut, nOut, &inside)) return false;
  return !(f.ignoreBackface && inside);
}

inline bool PhysicsWorld::RayShape(const Shape& S, const Vec3& o, const Vec3& d, float maxT, float& tOut, Vec3& nOut,
                                   bool* startsInside) {
  if (S.IsSphere()) {
    const Vec3 oc = o - S.c;
    const float b = Dot(oc, d), c = Dot(oc, oc) - S.r * S.r, disc = b * b - c;
    if (disc < 0.f) return false;
    float t = -b - std::sqrt(disc);
    bool in = false;
    if (t < 0.f) {
      t = -b + std::sqrt(disc);
      in = true;
      if (t < 0.f) return false;
    }
    if (t > maxT) return false;
    tOut = t;
    nOut = Normalized(o + d * t - S.c);
    if (startsInside) *startsInside = in;
    return true;
  }
  if (S.hull) return RayConvex(*S.hull, S.R, S.c, Vec3{S.hs[0], S.hs[1], S.hs[2]}, o, d, maxT, tOut, nOut, startsInside);
  if (S.IsCyl()) return RayCylinder(S.R, S.c, S.r, S.hh, o, d, maxT, tOut, nOut, startsInside);
  const Mat3 Rt = S.R.Transposed();
  const Vec3 lo = Rt * (o - S.c), ld = Rt * d;
  float t0 = 0.f, t1 = maxT;
  int axis = -1;
  float sgn = 1.f;
  for (int i = 0; i < 3; ++i) {
    const float oi = At(lo, i), di = At(ld, i), ei = At(S.e, i);
    if (std::fabs(di) < 1e-9f) {
      if (std::fabs(oi) > ei) return false;
      continue;
    }
    float a = (-ei - oi) / di, b = (ei - oi) / di, s = -1.f;
    if (a > b) {
      std::swap(a, b);
      s = 1.f;
    }
    if (a > t0) {
      t0 = a;
      axis = i;
      sgn = s;
    }
    t1 = std::min(t1, b);
    if (t0 > t1) return false;
  }
  tOut = t0;
  Vec3 nl{};
  if (axis == 0) nl.x = sgn;
  else if (axis == 1) nl.y = sgn;
  else if (axis == 2) nl.z = sgn;
  else nl = {0.f, 1.f, 0.f};
  nOut = S.R * nl;
  if (startsInside) *startsInside = axis < 0;
  return true;
}

}  // namespace Newtoon
