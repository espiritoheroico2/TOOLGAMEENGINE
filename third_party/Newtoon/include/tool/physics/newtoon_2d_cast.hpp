// Newtoon Physics - PhysicsWorld2D: consultas com volume (CircleCast e BoxCast 2D).
// Incluido por newtoon_2d.hpp; nao inclua direto.
//
// Em 2D ha resposta exata, sem repeticao: circulo contra caixa e um raio contra a caixa arredondada, e caixa contra
// caixa usa os quatro eixos separadores em movimento.
#pragma once
#include "newtoon_2d.hpp"

#include <cfloat>

namespace Newtoon {
namespace cast_detail_2d {

constexpr float kGraze = 1e-4f;      // sobreposicao menor que isto, de lado, e so raspar

struct Box {
  Vec2 c;
  Rot2 rot;
  Vec2 e;
  Vec2 Corner(int i) const noexcept { return c + rot.Rotate({(i & 1) ? e.x : -e.x, (i & 2) ? e.y : -e.y}); }
};

inline RaycastHit2D Inside(const Vec2& at, const Vec2& d) noexcept {
  RaycastHit2D h;
  h.hit = h.inside = true;
  h.point = at;
  h.normal = -d;
  return h;
}

// Entrada do raio no circulo. Falso se nao entra; `t` negativo quando comeca dentro.
inline bool EnterCircle(const Vec2& o, const Vec2& d, const Vec2& c, float r, float& t) noexcept {
  const Vec2 oc = o - c;
  const float b = Dot(oc, d);
  const Vec2 off = oc - d * b;       // desvio da reta ao centro: b * b - c perderia a precisao com raio pequeno
  const float disc = r * r - Dot(off, off);
  if (Dot(oc, oc) < r * r) {
    t = -1.f;
    return true;
  }
  if (disc < 0.f || b >= 0.f) return false;
  t = -b - std::sqrt(disc);
  return true;
}

// Entrada do raio numa caixa alinhada e centrada na origem.
inline bool EnterBox(const Vec2& o, const Vec2& d, const Vec2& e, float& t, Vec2& n) noexcept {
  float t0 = -FLT_MAX, t1 = FLT_MAX;
  for (int i = 0; i < 2; ++i) {
    const float oi = i ? o.y : o.x, di = i ? d.y : d.x, ei = i ? e.y : e.x;
    if (std::fabs(di) < 1e-9f) {
      if (std::fabs(oi) >= ei - kGraze) return false;
      continue;
    }
    const float side = di > 0.f ? -1.f : 1.f, a = (side * ei - oi) / di, b = (-side * ei - oi) / di;
    if (a > t0) {
      t0 = a;
      n = i ? Vec2{0.f, side} : Vec2{side, 0.f};
    }
    t1 = std::min(t1, b);
  }
  t = t0;
  return t0 <= t1 && t1 > 0.f;
}

// Circulo contra circulo: o raio do centro contra um circulo com os dois raios somados.
inline RaycastHit2D CircleCircle(const Vec2& o, float r, const Vec2& d, float maxT, const Vec2& c, float rb) noexcept {
  RaycastHit2D h;
  float t = 0.f;
  if (!EnterCircle(o, d, c, r + rb, t) || t > maxT) return h;
  if (t < 0.f) return Inside(o, d);
  h.hit = true;
  h.distance = t;
  h.normal = Normalized(o + d * t - c);
  h.point = c + h.normal * rb;
  return h;
}

// Primeira entrada achada ate agora.
struct Entry {
  float t;
  Vec2 n;
  bool hit;
  void Take(float at, const Vec2& normal) noexcept {
    if (at > t || at < -kGraze) return;
    t = std::max(at, 0.f);
    n = normal;
    hit = true;
  }
};

// Os quatro cantos arredondados: de cada circulo so vale o quarto de fora.
inline void EnterCorners(const Vec2& lo, const Vec2& ld, float r, const Vec2& e, Entry& in) noexcept {
  for (int i = 0; i < 4; ++i) {
    const Vec2 corner{(i & 1) ? e.x : -e.x, (i & 2) ? e.y : -e.y};
    float t = 0.f;
    if (!EnterCircle(lo, ld, corner, r, t) || t < 0.f) continue;
    const Vec2 off = lo + ld * t - corner;
    if (off.x * corner.x >= 0.f && off.y * corner.y >= 0.f) in.Take(t, Normalized(off));
  }
}

// Circulo contra caixa: o raio do centro contra a caixa arredondada (duas caixas esticadas e quatro cantos).
inline RaycastHit2D CircleBox(const Vec2& o, float r, const Vec2& d, float maxT, const Box& b) noexcept {
  const Vec2 lo = b.rot.InvRotate(o - b.c), ld = b.rot.InvRotate(d);
  const Vec2 out{std::max(std::fabs(lo.x) - b.e.x, 0.f), std::max(std::fabs(lo.y) - b.e.y, 0.f)};
  if (out.SqrMagnitude() < (r - kGraze) * (r - kGraze)) return Inside(o, d);
  Entry in{maxT, {}, false};
  float t = 0.f;
  Vec2 face;
  if (EnterBox(lo, ld, {b.e.x + r, b.e.y}, t, face) && face.x != 0.f) in.Take(t, face);
  if (EnterBox(lo, ld, {b.e.x, b.e.y + r}, t, face) && face.y != 0.f) in.Take(t, face);
  EnterCorners(lo, ld, r, b.e, in);
  RaycastHit2D h;
  if (!in.hit) return h;
  h.hit = true;
  h.distance = in.t;
  h.normal = b.rot.Rotate(in.n);
  h.point = o + d * in.t - h.normal * r;
  return h;
}

// Meio do trecho em que as duas caixas se encostam, olhando pela normal `n` (de B para A).
inline Vec2 TouchPoint(const Box& a, const Box& b, const Vec2& n) noexcept {
  const Vec2 side{-n.y, n.x};
  float lo = -FLT_MAX, hi = FLT_MAX, level = 0.f;
  for (const bool onB : {false, true}) {
    const Box& x = onB ? b : a;
    const Vec2 out = onB ? n : -n;
    float top = -FLT_MAX, from = FLT_MAX, to = -FLT_MAX;
    for (int i = 0; i < 4; ++i) top = std::max(top, Dot(x.Corner(i), out));
    for (int i = 0; i < 4; ++i) {
      const Vec2 p = x.Corner(i);
      if (Dot(p, out) < top - 1e-3f) continue;
      from = std::min(from, Dot(p, side));
      to = std::max(to, Dot(p, side));
    }
    lo = std::max(lo, from);
    hi = std::min(hi, to);
    if (onB) level = top;
  }
  return n * level + side * (0.5f * (lo + hi));
}

inline RaycastHit2D BoxBox(const Box& a, const Vec2& d, float maxT, const Box& b) noexcept {
  const Vec2 axes[4] = {a.rot.Rotate({1.f, 0.f}), a.rot.Rotate({0.f, 1.f}), b.rot.Rotate({1.f, 0.f}), b.rot.Rotate({0.f, 1.f})};
  float t0 = -FLT_MAX, t1 = FLT_MAX;
  Vec2 n;
  RaycastHit2D h;
  for (const Vec2& ax : axes) {
    float reach = 0.f;
    for (const Box* x : {&a, &b})
      reach += x->e.x * std::fabs(Dot(x->rot.Rotate({1.f, 0.f}), ax)) + x->e.y * std::fabs(Dot(x->rot.Rotate({0.f, 1.f}), ax));
    const float s = Dot(b.c - a.c, ax), v = Dot(d, ax);
    if (std::fabs(v) < 1e-7f) {
      if (std::fabs(s) >= reach - kGraze) return h;
      continue;
    }
    const float side = v > 0.f ? 1.f : -1.f, enter = (s - side * reach) / v, leave = (s + side * reach) / v;
    if (enter > t0) {
      t0 = enter;
      n = ax * -side;
    }
    t1 = std::min(t1, leave);
  }
  if (t0 > t1 || t1 <= 0.f || t0 > maxT) return h;
  if (t0 < -kGraze) return Inside(a.c, d);
  h.hit = true;
  h.distance = std::max(t0, 0.f);
  h.normal = n;
  h.point = TouchPoint({a.c + d * h.distance, a.rot, a.e}, b, n);
  return h;
}

template <class Bounds>
inline bool Meets(const Bounds& b, const Vec2& lo, const Vec2& hi) noexcept {
  return b.min.x <= hi.x && b.max.x >= lo.x && b.min.y <= hi.y && b.max.y >= lo.y;
}

// Empate de distancia: fica a menor entidade, para o resultado nao depender da ordem da arvore.
inline bool Closer(const RaycastHit2D& h, const RaycastHit2D& best) noexcept {
  return !best.hit || h.distance < best.distance || (h.distance == best.distance && h.entity < best.entity);
}

// Direcao de tamanho 1, ou zero quando a consulta e invalida.
inline Vec2 Heading(const Vec2& origin, const Vec2& dir, float maxDistance) noexcept {
  const bool ok = origin.IsFinite() && dir.IsFinite() && std::isfinite(maxDistance) && maxDistance > 0.f;
  return ok ? Normalized(dir) : Vec2{};
}

}  // namespace cast_detail_2d

inline RaycastHit2D PhysicsWorld2D::CircleCast(const Vec2& origin, float radius, const Vec2& dir, float maxDistance,
                                               const RaycastFilter& filter) const {
  if (!std::isfinite(radius) || radius <= 0.f) return {};
  return Cast2D(origin, {radius, radius}, dir, maxDistance, filter, [&](const Shape2D& s, const Vec2& d, float maxT) {
    return s.circle ? cast_detail_2d::CircleCircle(origin, radius, d, maxT, s.c, s.r)
                    : cast_detail_2d::CircleBox(origin, radius, d, maxT, {s.c, s.rot, s.e});
  });
}

inline RaycastHit2D PhysicsWorld2D::BoxCast(const Vec2& center, const Vec2& halfExtents, float angle, const Vec2& dir,
                                            float maxDistance, const RaycastFilter& filter) const {
  if (!halfExtents.IsFinite() || !std::isfinite(angle) || std::min(halfExtents.x, halfExtents.y) <= 0.f) return {};
  const cast_detail_2d::Box box{center, Rot2::FromAngle(angle), halfExtents};
  const float c = std::fabs(box.rot.c), k = std::fabs(box.rot.s);
  const Vec2 reach{c * halfExtents.x + k * halfExtents.y, k * halfExtents.x + c * halfExtents.y};
  return Cast2D(center, reach, dir, maxDistance, filter, [&](const Shape2D& s, const Vec2& d, float maxT) {
    if (!s.circle) return cast_detail_2d::BoxBox(box, d, maxT, {s.c, s.rot, s.e});
    // Caixa andando ate o circulo e o mesmo que o circulo andando ao contrario ate a caixa.
    RaycastHit2D h = cast_detail_2d::CircleBox(s.c, s.r, -d, maxT, box);
    if (!h.hit) return h;
    if (h.inside) return cast_detail_2d::Inside(center, d);
    h.normal = -h.normal;
    h.point = h.point + d * h.distance;
    return h;
  });
}

template <class Test>
RaycastHit2D PhysicsWorld2D::Cast2D(const Vec2& origin, const Vec2& reach, const Vec2& dirIn, float maxDistance,
                                    const RaycastFilter& filter, Test&& test) const {
  RaycastHit2D best;
  const Vec2 d = cast_detail_2d::Heading(origin, dirIn, maxDistance);
  if (d.SqrMagnitude() < 0.5f) return best;
  EnsureRayBVH();
  if (rayNodes_.empty()) return best;
  const Vec2 end = origin + d * maxDistance;
  const Vec2 lo{std::min(origin.x, end.x) - reach.x, std::min(origin.y, end.y) - reach.y};
  const Vec2 hi{std::max(origin.x, end.x) + reach.x, std::max(origin.y, end.y) + reach.y};
  int stack[64], sp = 0;             // a arvore divide pela mediana: 64 niveis sobram
  stack[sp++] = 0;
  while (sp > 0) {
    const RayNode2D& n = rayNodes_[static_cast<size_t>(stack[--sp])];
    if (!cast_detail_2d::Meets(n.box, lo, hi)) continue;
    if (n.left >= 0) {
      stack[sp++] = n.left;
      stack[sp++] = n.right;
      continue;
    }
    if (!BodyPassesFilter2D(n.entity, filter)) continue;
    RaycastHit2D h = test(cache_[n.entity], d, best.hit ? best.distance : maxDistance);
    h.entity = n.entity;
    if (h.hit && !(h.inside && filter.ignoreBackface) && cast_detail_2d::Closer(h, best)) best = h;
  }
  return best;
}

}  // namespace Newtoon
