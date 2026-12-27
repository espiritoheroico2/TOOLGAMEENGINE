// Newtoon Physics - PhysicsWorld: narrow-phase (geracao dos pontos de contato e montagem da lista do solver).
// Incluido por newtoon_world.hpp; nao inclua direto.
#pragma once
#include "newtoon_world.hpp"

namespace Newtoon {

inline void PhysicsWorld::ViewOf(const Shape& s, ConvexView& v) {
  if (s.hull) BuildConvexView(*s.hull, s.R, s.c, Vec3{s.hs[0], s.hs[1], s.hs[2]}, v);
  else if (s.IsCyl()) BuildCylinderView(s.R, s.c, s.r, s.hh, v);
  else BuildBoxView(s.R, s.c, s.e, v);
}

inline bool PhysicsWorld::CollideHull(const Shape& A, const Shape& B, std::vector<Pt>& out) {
  if (A.IsSphere() || B.IsSphere()) {
    const Shape& S = A.IsSphere() ? A : B;
    const Shape& X = A.IsSphere() ? B : A;
    ConvexView xv;
    ViewOf(X, xv);
    ConvexContact cc;
    if (!SphereConvexCollide(S.c, S.r, xv, cc)) return false;
    out.push_back({cc.p, A.IsSphere() ? cc.n : -cc.n, cc.depth});
    return true;
  }
  ConvexView av, bv;
  ViewOf(A, av);
  ViewOf(B, bv);
  ConvexContact cc[kConvexMaxContacts];
  const int n = ConvexCollide(av, bv, cc);
  for (int i = 0; i < n; ++i) out.push_back({cc[i].p, cc[i].n, cc[i].depth});
  return n > 0;
}

inline bool PhysicsWorld::Collide(const Shape& A, const Shape& B, std::vector<Pt>& out) const {
  if (A.hull || B.hull || A.IsCyl() || B.IsCyl()) return CollideHull(A, B, out);
  if (A.IsSphere() && B.IsSphere()) return SphereSphere(A, B, out);
  if (A.IsSphere()) return SphereBox(A, B, out);
  if (B.IsSphere()) {
    const size_t first = out.size();
    if (!SphereBox(B, A, out)) return false;
    for (size_t i = first; i < out.size(); ++i) out[i].n = -out[i].n;
    return true;
  }
  return BoxBox(A, B, out);
}

inline bool PhysicsWorld::SphereSphere(const Shape& A, const Shape& B, std::vector<Pt>& out) {
  const Vec3 d = B.c - A.c;
  const float dist = d.Magnitude(), rr = A.r + B.r;
  if (dist >= rr) return false;
  const Vec3 n = dist > 1e-6f ? d * (1.f / dist) : Vec3{0.f, 1.f, 0.f};
  out.push_back({A.c + n * (A.r - (rr - dist) * 0.5f), n, rr - dist});
  return true;
}

inline bool PhysicsWorld::SphereBox(const Shape& S, const Shape& X, std::vector<Pt>& out) {
  const Vec3 rel = S.c - X.c;
  const Vec3 p = X.R.Transposed() * rel;
  Vec3 q{std::clamp(p.x, -X.e.x, X.e.x), std::clamp(p.y, -X.e.y, X.e.y), std::clamp(p.z, -X.e.z, X.e.z)};
  Vec3 nLocal;
  float depth;
  const Vec3 d = p - q;
  const float dist = d.Magnitude();
  if (dist > 1e-6f) {
    if (dist >= S.r) return false;
    nLocal = d * (1.f / dist);
    depth = S.r - dist;
  } else {
    const float dx = X.e.x - std::fabs(p.x), dy = X.e.y - std::fabs(p.y), dz = X.e.z - std::fabs(p.z);
    if (dx <= dy && dx <= dz) {
      nLocal = {p.x >= 0.f ? 1.f : -1.f, 0.f, 0.f};
      q.x = nLocal.x * X.e.x;
      depth = S.r + dx;
    } else if (dy <= dz) {
      nLocal = {0.f, p.y >= 0.f ? 1.f : -1.f, 0.f};
      q.y = nLocal.y * X.e.y;
      depth = S.r + dy;
    } else {
      nLocal = {0.f, 0.f, p.z >= 0.f ? 1.f : -1.f};
      q.z = nLocal.z * X.e.z;
      depth = S.r + dz;
    }
  }
  const Vec3 nBoxToSphere = X.R * nLocal;
  out.push_back({X.c + X.R * q, -nBoxToSphere, depth});
  return true;
}

// Eixo de menor penetracao entre duas caixas (teste dos eixos separadores).
struct PhysicsWorld::BoxAxes {
  Vec3 Aax[3], Bax[3];
  float ae[3], be[3];
  Vec3 T, bn;
  float best = 1e30f;
  int kind = 0, ia = 0, ib = 0;  // kind 1 = aresta x aresta (eixos ia e ib)

  BoxAxes(const Shape& A, const Shape& B)
      : Aax{A.R.Col(0), A.R.Col(1), A.R.Col(2)}, Bax{B.R.Col(0), B.R.Col(1), B.R.Col(2)},
        ae{A.e.x, A.e.y, A.e.z}, be{B.e.x, B.e.y, B.e.z}, T(B.c - A.c) {}

  bool Test(Vec3 L, bool edge, int i, int j) {
    const float len = L.Magnitude();
    if (len < 1e-6f) return true;
    L = L * (1.f / len);
    float ra = 0.f, rb = 0.f;
    for (int k = 0; k < 3; ++k) {
      ra += ae[k] * std::fabs(Dot(Aax[k], L));
      rb += be[k] * std::fabs(Dot(Bax[k], L));
    }
    const float dist = std::fabs(Dot(T, L)), ov = ra + rb - dist;
    if (ov < 0.f) return false;
    const float score = edge ? ov * 1.05f + 1e-4f : ov;
    if (score < best) {
      best = score;
      bn = Dot(T, L) >= 0.f ? L : -L;
      kind = edge ? 1 : 0;
      ia = i;
      ib = j;
    }
    return true;
  }

  bool Overlap() {
    for (int i = 0; i < 3; ++i)
      if (!Test(Aax[i], false, i, 0)) return false;
    for (int i = 0; i < 3; ++i)
      if (!Test(Bax[i], false, 0, i)) return false;
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j)
        if (!Test(Cross(Aax[i], Bax[j]), true, i, j)) return false;
    return true;
  }
};

inline bool PhysicsWorld::BoxBox(const Shape& A, const Shape& B, std::vector<Pt>& out) {
  BoxAxes ax(A, B);
  if (!ax.Overlap()) return false;
  const size_t first = out.size();
  BoxVertexContacts(A, B, ax, out);
  if (out.size() == first) out.push_back({BoxMiddlePoint(A, B, ax), ax.bn, std::max(ax.best, 1e-4f)});
  if (out.size() - first > kMaxManifoldPoints) {
    std::stable_sort(out.begin() + static_cast<long>(first), out.end(), [](const Pt& x, const Pt& y) { return x.depth > y.depth; });
    out.resize(first + kMaxManifoldPoints);
  }
  return true;
}

// Cantos de uma caixa dentro da outra.
inline void PhysicsWorld::BoxVertexContacts(const Shape& A, const Shape& B, const BoxAxes& ax, std::vector<Pt>& out) {
  const Vec3& bn = ax.bn;
  float raN = 0.f, rbN = 0.f;
  for (int k = 0; k < 3; ++k) {
    raN += ax.ae[k] * std::fabs(Dot(ax.Aax[k], bn));
    rbN += ax.be[k] * std::fabs(Dot(ax.Bax[k], bn));
  }
  auto inside = [](const Shape& S, const Vec3& pt) {
    const Vec3 l = S.R.Transposed() * (pt - S.c);
    return std::fabs(l.x) <= S.e.x + 1e-3f && std::fabs(l.y) <= S.e.y + 1e-3f && std::fabs(l.z) <= S.e.z + 1e-3f;
  };
  auto corner = [](const Vec3& c, const Vec3* axes, const float* e, int s) {
    return c + axes[0] * ((s & 1) ? e[0] : -e[0]) + axes[1] * ((s & 2) ? e[1] : -e[1]) + axes[2] * ((s & 4) ? e[2] : -e[2]);
  };
  const size_t first = out.size();
  for (int s = 0; s < 8; ++s) {
    const Vec3 v = corner(B.c, ax.Bax, ax.be, s);
    if (!inside(A, v)) continue;
    const float d = raN - Dot(v - A.c, bn);
    if (d > 0.f) out.push_back({v, bn, d});
  }
  for (int s = 0; s < 8; ++s) {
    const Vec3 v = corner(A.c, ax.Aax, ax.ae, s);
    if (!inside(B, v)) continue;
    const float d = Dot(v - B.c, bn) + rbN;
    if (d <= 0.f) continue;
    bool dup = false;
    for (size_t q = first; q < out.size() && !dup; ++q) dup = (v - out[q].p).SqrMagnitude() < 1e-3f;
    if (!dup) out.push_back({v, bn, d});
  }
}

// Nenhum canto dentro da outra caixa (cruz, aresta com aresta): um ponto so, no meio da sobreposicao.
inline Vec3 PhysicsWorld::BoxMiddlePoint(const Shape& A, const Shape& B, const BoxAxes& ax) {
  if (ax.kind == 0) {
    auto clampToObb = [](const Shape& S, const Vec3& pt) noexcept {
      const Vec3 l = S.R.Transposed() * (pt - S.c);
      const Vec3 cl{std::clamp(l.x, -S.e.x, S.e.x), std::clamp(l.y, -S.e.y, S.e.y), std::clamp(l.z, -S.e.z, S.e.z)};
      return S.c + S.R * cl;
    };
    if (ax.ae[0] + ax.ae[1] + ax.ae[2] <= ax.be[0] + ax.be[1] + ax.be[2]) {
      const Vec3 pb = clampToObb(B, A.c);
      return (clampToObb(A, pb) + pb) * 0.5f;
    }
    const Vec3 pa = clampToObb(A, B.c);
    return (pa + clampToObb(B, pa)) * 0.5f;
  }
  Vec3 pa = A.c, pb = B.c;
  for (int k = 0; k < 3; ++k) {
    if (k == ax.ia) continue;
    pa += ax.Aax[k] * (Dot(ax.Aax[k], ax.bn) > 0.f ? ax.ae[k] : -ax.ae[k]);
  }
  for (int k = 0; k < 3; ++k) {
    if (k == ax.ib) continue;
    pb += ax.Bax[k] * (Dot(ax.Bax[k], ax.bn) > 0.f ? -ax.be[k] : ax.be[k]);
  }
  const Vec3 d1 = ax.Aax[ax.ia], d2 = ax.Bax[ax.ib], r = pa - pb;
  const float a = Dot(d1, d1), e2 = Dot(d2, d2), b2 = Dot(d1, d2), c = Dot(d1, r), f = Dot(d2, r), den = a * e2 - b2 * b2;
  if (std::fabs(den) <= 1e-8f) return (pa + pb) * 0.5f;
  const float s = (b2 * f - c * e2) / den, t = (a * f - b2 * c) / den;
  return ((pa + d1 * s) + (pb + d2 * t)) * 0.5f;
}

// ------------------------------------------------------------------ etapa do passo
inline void PhysicsWorld::NarrowPhase(const StepIO& io) {
  const size_t pairCount = pairs_.size();
  narrowResults_.resize(pairCount);
  JobSystem::Get().ParallelFor(pairCount, 128, [&](size_t b, size_t e) {
    thread_local std::vector<Pt> localPts;
    if (localPts.capacity() < 16) localPts.reserve(16);
    localPts.clear();
    for (size_t idx = b; idx < e; ++idx) {
      auto& res = narrowResults_[idx];
      res.count = 0;
      const Entity a = pairs_[idx].first, bEnt = pairs_[idx].second;
      if (!Collide(cache_[a], cache_[bEnt], localPts)) continue;
      res.trig = (io.col[a].isTrigger || io.col[bEnt].isTrigger) ? 1 : 0;
      // Sem lado dinamico nao ha o que resolver (nem ilha para o contato); o par ainda gera evento.
      res.solve = !res.trig && (io.rb[a].IsDynamic() || io.rb[bEnt].IsDynamic()) ? 1 : 0;
      const uint8_t cnt = static_cast<uint8_t>(std::min<size_t>(localPts.size(), 8));
#if defined(__has_cpp_attribute) && __has_cpp_attribute(assume) >= 202207L
      [[assume(cnt <= 8)]];
#endif
      res.count = cnt;
      for (uint8_t k = 0; k < cnt; ++k) res.pts[k] = localPts[k];
      localPts.clear();
    }
  });
  CompactContacts(io);
  WakeAndGroundTouching(io);
  stats.contacts += static_cast<int>(contacts_.size());
}

// Soma de prefixos por bloco: a lista final sai na mesma ordem com qualquer numero de threads.
inline void PhysicsWorld::CompactContacts(const StepIO& io) {
  constexpr size_t kConsGrain = 256;
  const size_t pairCount = pairs_.size(), numCons = pairCount > 0 ? (pairCount + kConsGrain - 1) / kConsGrain : 0;
  consPairs_.assign(numCons + 1, 0);
  consContacts_.assign(numCons + 1, 0);
  JobSystem::Get().ParallelFor(numCons, 1, [&](size_t cb, size_t ce) {
    for (size_t c = cb; c < ce; ++c) {
      size_t np = 0, nc = 0;
      const size_t b = c * kConsGrain, e = std::min(pairCount, b + kConsGrain);
      for (size_t idx = b; idx < e; ++idx) {
        const NarrowResult& r = narrowResults_[idx];
        if (r.count == 0) continue;
        ++np;
        if (r.solve) nc += r.count;
      }
      consPairs_[c + 1] = np;
      consContacts_[c + 1] = nc;
    }
  });
  for (size_t c = 0; c < numCons; ++c) {
    consPairs_[c + 1] += consPairs_[c];
    consContacts_[c + 1] += consContacts_[c];
  }
  curPairs_.resize(consPairs_[numCons]);
  contacts_.resize(consContacts_[numCons]);
  JobSystem::Get().ParallelFor(numCons, 1, [&](size_t cb, size_t ce) {
    for (size_t c = cb; c < ce; ++c) {
      size_t pOut = consPairs_[c], cOut = consContacts_[c];
      const size_t b = c * kConsGrain, e = std::min(pairCount, b + kConsGrain);
      for (size_t idx = b; idx < e; ++idx) {
        const NarrowResult& res = narrowResults_[idx];
        if (res.count == 0) continue;
        if (res.solve) cOut = AppendContacts(io, pairs_[idx], res, pOut, cOut);
        PairInfo info;
        info.a = pairs_[idx].first;
        info.b = pairs_[idx].second;
        info.trigger = res.trig != 0;
        info.p = res.pts[0].p;
        info.n = res.pts[0].n;
        info.depth = res.pts[0].depth;
        curPairs_[pOut++] = PairEntry{Key(info.a, info.b), info};
      }
    }
  });
}

// Escreve os contatos de um par a partir de `cOut` e devolve a proxima posicao livre.
inline size_t PhysicsWorld::AppendContacts(const StepIO& io, const std::pair<Entity, Entity>& pair, const NarrowResult& res,
                                           size_t pairIndex, size_t cOut) {
  const PhysicsMaterial& ma = Mat(io.col[pair.first].materialId);
  const PhysicsMaterial& mb = Mat(io.col[pair.second].materialId);
  const float mu = Combine(ma.frictionCombine, ma.friction, mb.friction);
  const float bounce = Combine(ma.bounceCombine, ma.bounciness, mb.bounciness);
  for (uint8_t i = 0; i < res.count; ++i) {
    const Pt& pt = res.pts[i];
    Contact k{};
    k.a = pair.first;
    k.b = pair.second;
    k.p = pt.p;
    k.n = pt.n;
    k.depth = pt.depth;
    k.e = bounce;
    k.mu = mu;
    k.pair = static_cast<uint32_t>(pairIndex);
    contacts_[cOut++] = k;
  }
  return cOut;
}

// Quem toca um corpo ativo acorda; quem tem apoio por baixo fica com grounded.
inline void PhysicsWorld::WakeAndGroundTouching(const StepIO& io) {
  auto wake = [&](Entity e, Entity by) {
    if (!io.rb[e].isSleeping || !IsBodyActive(io, by)) return;
    io.rb[e].WakeUp();
    NotifyBodyAwake(e);
  };
  for (size_t idx = 0; idx < pairs_.size(); ++idx) {
    const NarrowResult& res = narrowResults_[idx];
    if (res.count == 0 || res.trig) continue;
    const Entity a = pairs_[idx].first, b = pairs_[idx].second;
    wake(a, b);
    wake(b, a);
    const Vec3& n = res.pts[0].n;
    if (n.y > 0.7f) {
      io.rb[b].grounded = true;
      io.rb[b].groundNormal = n;
    }
    if (n.y < -0.7f) {
      io.rb[a].grounded = true;
      io.rb[a].groundNormal = -n;
    }
  }
}

}  // namespace Newtoon
