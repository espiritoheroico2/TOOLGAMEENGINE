// Consultas de fisica para scripts (ABI 12): raio e volume que anda em linha reta ate o primeiro corpo.
// Uso, dentro de um script, com `tool::Object self(ctx)`:
//   if (auto hit = self.physics.raycast(ctx->pos, {0, -1, 0}, 1.1f)) ...            // chao logo abaixo
//   auto hit = self.physics.sphereCast(ctx->pos, 0.5f, {1, 0, 0}, 10);              // 3D: hit.name, hit.point, hit.normal
//   auto hit = self.physics2D.boxCast(ctx->pos, {0.5f, 1}, 0, {1, 0}, 3);           // 2D: outro mundo, so x e y
//   self.physics.debug().raycast(ctx->pos, {0, 0, -1}, 20);                         // o mesmo, e desenha na janela Scene
// O proprio objeto e as zonas de gatilho nunca sao acertados.
#pragma once
#include "tool/core/native_script_api.hpp"

#include <string.h>

namespace tool {

struct Point {
  float x = 0.0f, y = 0.0f, z = 0.0f;
  Point() = default;
  Point(float px, float py, float pz = 0.0f) : x(px), y(py), z(pz) {}
  Point(const float (&p)[3]) : x(p[0]), y(p[1]), z(p[2]) {}   // ctx->pos entra direto
};

struct CastHit {
  bool hit = false;
  bool inside = false;      // sphereCast e boxCast: ja comecou encostado neste corpo (distance 0)
  float distance = 0.0f;    // quanto o raio, ou o centro do volume, andou
  Point point, normal;      // onde encostou e para onde a superficie aponta
  char name[40] = {};       // nome do objeto acertado
  char ref[40] = {};        // o objeto exato, mesmo com nomes repetidos: tool::Object(ctx, hit.ref)
  explicit operator bool() const { return hit; }
};

namespace detail {

class Caster {
public:
  Caster(ToolScriptCtx* ctx, int space, bool draw) : ctx_(ctx), space_(space), draw_(draw) {}

protected:
  CastHit cast(int shape, const Point& from, const Point& size, const Point& turn, const Point& dir, float distance) const {
    CastHit out;
    if (ctx_->apiVersion < 12u || !ctx_->castPhysics) return out;
    ToolCastQuery q = {};
    q.space = space_;
    q.shape = shape;
    q.draw = draw_;
    q.maxDistance = distance;
    put(q.origin, from);
    put(q.size, size);
    put(q.rotation, turn);
    put(q.direction, dir);
    ToolCastHit h = {};
    if (!ctx_->castPhysics(ctx_->host, &q, &h)) return out;
    out.hit = true;
    out.inside = h.inside;
    out.distance = h.distance;
    out.point = Point(h.point);
    out.normal = Point(h.normal);
    memcpy(out.name, h.name, sizeof out.name);
    memcpy(out.ref, h.ref, sizeof out.ref);
    return out;
  }
  ToolScriptCtx* ctx_;
  int space_;
  bool draw_;

private:
  static void put(float (&to)[3], const Point& p) { to[0] = p.x; to[1] = p.y; to[2] = p.z; }
};

}  // namespace detail

// Mundo 3D. `rotation` em graus, como no Inspector.
class Physics : public detail::Caster {
public:
  explicit Physics(ToolScriptCtx* ctx, bool draw = false) : Caster(ctx, 3, draw) {}
  Physics debug() const { return Physics(ctx_, true); }
  CastHit raycast(Point from, Point dir, float distance) const { return cast(TOOL_CAST_RAY, from, {}, {}, dir, distance); }
  CastHit sphereCast(Point from, float radius, Point dir, float distance) const { return cast(TOOL_CAST_ROUND, from, {radius, 0.0f}, {}, dir, distance); }
  CastHit boxCast(Point center, Point halfSize, Point rotation, Point dir, float distance) const {
    return cast(TOOL_CAST_BOX, center, halfSize, rotation, dir, distance);
  }
};

// Mundo 2D (Rigidbody 2D): so x e y contam; angulo em graus.
class Physics2D : public detail::Caster {
public:
  explicit Physics2D(ToolScriptCtx* ctx, bool draw = false) : Caster(ctx, 2, draw) {}
  Physics2D debug() const { return Physics2D(ctx_, true); }
  CastHit raycast(Point from, Point dir, float distance) const { return cast(TOOL_CAST_RAY, from, {}, {}, dir, distance); }
  CastHit circleCast(Point from, float radius, Point dir, float distance) const { return cast(TOOL_CAST_ROUND, from, {radius, 0.0f}, {}, dir, distance); }
  CastHit boxCast(Point center, Point halfSize, float angle, Point dir, float distance) const {
    return cast(TOOL_CAST_BOX, center, halfSize, {0.0f, 0.0f, angle}, dir, distance);
  }
};

}  // namespace tool
