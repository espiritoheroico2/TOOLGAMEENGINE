// Newtoon Physics - PhysicsWorld: consultas com volume (SphereCast e BoxCast).
// Incluido por newtoon_world.hpp; nao inclua direto.
//
// Metodo: avanco conservador. O GJK mede a distancia entre o volume e o corpo; o volume anda exatamente o que essa
// distancia permite sem atravessar, e mede de novo. Um so caminho cobre esfera, caixa, cilindro e casco.
#pragma once
#include "newtoon_world.hpp"

#include <cfloat>

namespace Newtoon {
namespace cast_detail {

constexpr float kTouch = 1e-4f;      // folga em que os dois volumes contam como encostados
constexpr float kSkin = 1e-3f;       // parte da caixa que vira margem, para saber a direcao mesmo encostada
constexpr int kMaxGjk = 48, kMaxAdvance = 64;

struct Vec3d {
  double x = 0.0, y = 0.0, z = 0.0;
  Vec3d operator+(const Vec3d& o) const noexcept { return {x + o.x, y + o.y, z + o.z}; }
  Vec3d operator-(const Vec3d& o) const noexcept { return {x - o.x, y - o.y, z - o.z}; }
  Vec3d operator*(double s) const noexcept { return {x * s, y * s, z * s}; }
};
inline double Dot(const Vec3d& a, const Vec3d& b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3d Cross(const Vec3d& a, const Vec3d& b) noexcept {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Vec3d D(const Vec3& v) noexcept { return {v.x, v.y, v.z}; }
inline Vec3 F(const Vec3d& v) noexcept { return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)}; }

// Volume convexo: um miolo (ponto, caixa, cilindro ou casco) mais uma margem redonda. A esfera e um ponto com margem.
struct Volume {
  enum class Core : uint8_t { Point, Box, Cylinder, Hull };
  Mat3 R;
  Vec3 c;
  Vec3 e;                            // meia caixa; no cilindro, (raio, meia altura, raio); no casco, a escala
  const ConvexHull* hull = nullptr;
  float margin = 0.f;
  Core core = Core::Point;

  // Ponto do miolo mais longe na direcao `d` (mundo), relativo ao centro.
  Vec3 Support(const Vec3& d) const noexcept {
    if (core == Core::Point) return {};
    const Vec3 l = R.Transposed() * d;
    if (core == Core::Box) return R * Vec3{l.x < 0.f ? -e.x : e.x, l.y < 0.f ? -e.y : e.y, l.z < 0.f ? -e.z : e.z};
    if (core == Core::Cylinder) {
      const float side = std::sqrt(l.x * l.x + l.z * l.z), k = side > 1e-12f ? e.x / side : 0.f;
      return R * Vec3{l.x * k, l.y < 0.f ? -e.y : e.y, l.z * k};
    }
    Vec3 best{};
    float top = -FLT_MAX;
    for (const Vec3& p : hull->points) {
      const Vec3 q{p.x * e.x, p.y * e.y, p.z * e.z};
      const float h = Newtoon::Dot(q, l);
      if (h > top) {
        top = h;
        best = q;
      }
    }
    return R * best;
  }
};

struct Simplex {
  Vec3d w[4], b[4];                  // vertices da diferenca B - A e o ponto de B que gerou cada um
  double k[4] = {1.0, 0.0, 0.0, 0.0};
  int n = 0;
};

// Pesos do ponto do plano dos vertices `id` mais perto da origem. Falso se ele cai fora do segmento ou triangulo.
inline bool Weights(const Simplex& s, const int* id, int n, double* k) noexcept {
  if (n == 1) {
    k[0] = 1.0;
    return true;
  }
  const Vec3d a = s.w[id[0]], u = s.w[id[1]] - a;
  const double uu = Dot(u, u), ua = -Dot(u, a);
  if (n == 2) {
    if (uu <= 0.0) return false;
    k[1] = ua / uu;
    k[0] = 1.0 - k[1];
    return k[0] > 0.0 && k[1] > 0.0;
  }
  const Vec3d v = s.w[id[2]] - a;
  const double uv = Dot(u, v), vv = Dot(v, v), va = -Dot(v, a), det = uu * vv - uv * uv;
  if (det <= 1e-14 * uu * vv) return false;
  k[1] = (ua * vv - va * uv) / det;
  k[2] = (va * uu - ua * uv) / det;
  k[0] = 1.0 - k[1] - k[2];
  return k[0] > 0.0 && k[1] > 0.0 && k[2] > 0.0;
}

inline bool ContainsOrigin(const Simplex& s) noexcept {
  const Vec3d a = s.w[1] - s.w[0], b = s.w[2] - s.w[0], c = s.w[3] - s.w[0], o = s.w[0] * -1.0;
  const double vol = Dot(a, Cross(b, c));
  if (std::fabs(vol) < 1e-18) return false;
  const double x = Dot(o, Cross(b, c)) / vol, y = Dot(a, Cross(o, c)) / vol, z = Dot(a, Cross(b, o)) / vol;
  return x >= 0.0 && y >= 0.0 && z >= 0.0 && x + y + z <= 1.0;
}

// Reduz o simplex a face, aresta ou vertice mais perto da origem e devolve esse ponto. Falso: a origem esta dentro.
inline bool Reduce(Simplex& s, Vec3d& nearest) noexcept {
  if (s.n == 4 && ContainsOrigin(s)) return false;
  Simplex best;
  double bestLen = DBL_MAX;
  for (int mask = 1; mask < (1 << s.n); ++mask) {
    int id[4], n = 0;
    for (int i = 0; i < s.n; ++i)
      if (mask & (1 << i)) id[n++] = i;
    double k[4];
    if (n > 3 || !Weights(s, id, n, k)) continue;
    Vec3d p;
    for (int i = 0; i < n; ++i) p = p + s.w[id[i]] * k[i];
    const double len = Dot(p, p);
    if (len >= bestLen) continue;
    bestLen = len;
    nearest = p;
    best.n = n;
    for (int i = 0; i < n; ++i) {
      best.w[i] = s.w[id[i]];
      best.b[i] = s.b[id[i]];
      best.k[i] = k[i];
    }
  }
  s = best;
  return true;
}

struct Gap {
  float distance = 0.f;              // 0 = miolos se tocam ou se cruzam
  Vec3 toB;                          // direcao de A para B
  Vec3 onB;                          // ponto do miolo de B mais perto de A
};

// Distancia entre os miolos de A (deslocado de `move`) e B. As contas usam o centro de A como origem.
inline Gap Distance(const Volume& A, const Vec3& move, const Volume& B) noexcept {
  const Vec3d rel = D(B.c) - D(A.c) - D(move);
  Simplex s;
  Vec3d v = Dot(rel, rel) > 0.0 ? rel : Vec3d{1.0, 0.0, 0.0};
  for (int it = 0; it < kMaxGjk; ++it) {
    const Vec3 dir = Normalized(F(v));
    const Vec3d b = rel + D(B.Support(-dir)), w = b - D(A.Support(dir));
    const double vv = Dot(v, v);
    bool known = false;
    for (int i = 0; i < s.n; ++i) {
      const Vec3d diff = w - s.w[i];
      known = known || Dot(diff, diff) <= 1e-14;
    }
    if (it > 0 && (known || vv - Dot(v, w) <= 1e-6 * vv)) break;   // nao da para chegar mais perto
    s.w[s.n] = w;
    s.b[s.n++] = b;
    if (!Reduce(s, v) || Dot(v, v) <= 1e-12) return {};
  }
  Gap g;
  Vec3d onB;
  for (int i = 0; i < s.n; ++i) onB = onB + s.b[i] * s.k[i];
  const double len = std::sqrt(Dot(v, v));
  g.distance = static_cast<float>(len);
  g.toB = F(v * (1.0 / len));
  g.onB = F(onB + D(A.c) + D(move));
  return g;
}

// `A` anda em linha reta na direcao `d` (unitaria) ate tocar `B`. Ja encostado ou dentro: distancia 0 e `hit.inside`.
inline bool Sweep(const Volume& A, const Vec3& d, float maxT, const Volume& B, RaycastHit& hit) noexcept {
  const float margin = A.margin + B.margin;
  float t = 0.f;
  for (int it = 0; it < kMaxAdvance; ++it) {
    const Gap g = Distance(A, d * t, B);
    const float gap = g.distance - margin;
    if (it == 0 && (g.distance <= 0.f || gap < -kTouch)) {
      hit.inside = true;
      hit.distance = 0.f;
      hit.normal = -d;
      hit.point = A.c;
      return true;
    }
    const float closing = Dot(d, g.toB);
    if (gap <= kTouch || g.distance <= 0.f) {
      if (g.distance > 0.f && closing <= 1e-4f) return false;       // passa raspando ou se afasta
      hit.distance = t;
      hit.normal = g.distance > 0.f ? -g.toB : -d;
      hit.point = g.distance > 0.f ? g.onB + hit.normal * B.margin : A.c + d * t;
      return true;
    }
    if (closing <= 1e-6f) return false;
    t += std::max(gap - 0.5f * kTouch, 0.5f * kTouch) / closing;     // para antes de encostar: a direcao continua conhecida
    if (t > maxT) return false;
  }
  return false;
}

}  // namespace cast_detail

inline RaycastHit PhysicsWorld::SphereCast(const Vec3& origin, float radius, const Vec3& dir, float maxDistance,
                                           const RaycastFilter& filter) const {
  cast_detail::Volume v;
  v.c = origin;
  v.margin = radius;
  if (!std::isfinite(radius) || radius <= 0.f) return {};
  return Cast(v, {radius, radius, radius}, dir, maxDistance, filter);
}

inline RaycastHit PhysicsWorld::BoxCast(const Vec3& center, const Vec3& halfExtents, const Quat& rotation, const Vec3& dir,
                                        float maxDistance, const RaycastFilter& filter) const {
  if (!halfExtents.IsFinite() || !rotation.IsFinite() || std::min({halfExtents.x, halfExtents.y, halfExtents.z}) <= 0.f) return {};
  cast_detail::Volume v;
  v.core = cast_detail::Volume::Core::Box;
  v.R = rotation.Normalized().ToMat3();
  v.c = center;
  v.margin = std::min(cast_detail::kSkin, 0.1f * std::min({halfExtents.x, halfExtents.y, halfExtents.z}));
  v.e = halfExtents - Vec3{v.margin, v.margin, v.margin};
  Vec3 reach;
  for (int i = 0; i < 3; ++i) {
    const Vec3& r = v.R.r[i];
    const float h = std::fabs(r.x) * halfExtents.x + std::fabs(r.y) * halfExtents.y + std::fabs(r.z) * halfExtents.z;
    (i == 0 ? reach.x : i == 1 ? reach.y : reach.z) = h;
  }
  return Cast(v, reach, dir, maxDistance, filter);
}

// O corpo como o avanco conservador o enxerga. O cilindro e o exato, igual ao Raycast (na colisao ele e um prisma).
inline cast_detail::Volume PhysicsWorld::VolumeOf(const Shape& s) {
  using Core = cast_detail::Volume::Core;
  cast_detail::Volume v;
  v.R = s.R;
  v.c = s.c;
  if (s.IsSphere()) {
    v.margin = s.r;
  } else if (s.hull) {
    v.core = Core::Hull;
    v.hull = s.hull;
    v.e = {s.hs[0], s.hs[1], s.hs[2]};
  } else if (s.IsCyl()) {
    v.core = Core::Cylinder;
    v.e = {s.r, s.hh, s.r};
  } else {
    v.core = Core::Box;
    v.e = s.e;
  }
  return v;
}

inline RaycastHit PhysicsWorld::Cast(const cast_detail::Volume& volume, const Vec3& reach, const Vec3& dirIn, float maxDistance,
                                     const RaycastFilter& filter) const {
  RaycastHit best;
  if (!volume.c.IsFinite() || !dirIn.IsFinite() || !std::isfinite(maxDistance) || maxDistance <= 0.f) return best;
  const Vec3 d = Normalized(dirIn);
  if (d.SqrMagnitude() < 0.5f) return best;
  const Vec3 end = volume.c + d * maxDistance;
  // shortcut: uma caixa cobre o trajeto inteiro; cast longo na diagonal testa corpos a mais. Trocar por raio x caixa
  // inflada se aparecer numa medicao.
  const AABB path{Min(volume.c, end) - reach, Max(volume.c, end) + reach};
  auto visit = [&](Entity e) {
    if (!PassesFilter(e, filter)) return;
    RaycastHit h;
    if (!cast_detail::Sweep(volume, d, best.hit ? best.distance : maxDistance, VolumeOf(cache_[e]), h)) return;
    if (h.inside && filter.ignoreBackface) return;
    if (best.hit && h.distance == best.distance && e > best.entity) return;   // empate: menor entidade, sempre igual
    h.hit = true;
    h.entity = e;
    best = h;
  };
  staticBvh_.Query(path, visit);
  dynamicBvh_.Query(path, visit);
  kinematicBvh_.Query(path, visit);
  return best;
}

}  // namespace Newtoon
