// Corpos de play_queries.hpp.
#include "play_queries.hpp"

#include "script_targets.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace editor {

namespace {

constexpr std::size_t kMaxTraces = 256;   // por quadro: um laco no script nao pode encher a tela

Newtoon::Vec3 vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }
void put(float (&to)[3], float x, float y, float z) { to[0] = x; to[1] = y; to[2] = z; }

Newtoon::RaycastFilter filterFor(std::uint32_t self) {
  Newtoon::RaycastFilter f;
  f.ignore = self;
  f.triggers = Newtoon::QueryTriggerInteraction::Ignore;
  return f;
}

// Corpo atingido, ou kNoEntity.
Newtoon::Entity cast3D(const PlayRuntime& play, tool::Entity self, const ToolCastQuery& q, ToolCastHit& hit) {
  if (!play.built) return Newtoon::kNoEntity;
  const int own = play.resolveBody(self);
  const Newtoon::RaycastFilter f = filterFor(own >= 0 ? static_cast<std::uint32_t>(own) : Newtoon::kNoEntity);
  const Newtoon::Vec3 from = vec(q.origin), dir = vec(q.direction);
  Newtoon::RaycastHit h;
  if (q.shape == TOOL_CAST_ROUND) h = play.world.SphereCast(from, q.size[0], dir, q.maxDistance, f);
  else if (q.shape == TOOL_CAST_BOX) h = play.world.BoxCast(from, vec(q.size), eulerToQuat(q.rotation), dir, q.maxDistance, f);
  else h = play.world.Raycast(from, dir, q.maxDistance, f);
  if (!h.hit) return Newtoon::kNoEntity;
  hit.distance = h.distance;
  hit.inside = h.inside;
  put(hit.point, h.point.x, h.point.y, h.point.z);
  put(hit.normal, h.normal.x, h.normal.y, h.normal.z);
  return h.entity;
}

Newtoon::Entity cast2D(const Physics2DRuntime& p2, tool::Entity self, const ToolCastQuery& q, ToolCastHit& hit) {
  if (!p2.built || !p2.world) return Newtoon::kNoEntity;
  const auto own = p2.indexOf.find(self.index);
  const Newtoon::RaycastFilter f = filterFor(own != p2.indexOf.end() ? own->second : Newtoon::kNoEntity);
  const Newtoon::Vec2 from{q.origin[0], q.origin[1]}, dir{q.direction[0], q.direction[1]};
  Newtoon::RaycastHit2D h;
  if (q.shape == TOOL_CAST_ROUND) h = p2.world->CircleCast(from, q.size[0], dir, q.maxDistance, f);
  else if (q.shape == TOOL_CAST_BOX) h = p2.world->BoxCast(from, {q.size[0], q.size[1]}, q.rotation[2] * kDeg2Rad, dir, q.maxDistance, f);
  else h = p2.world->Raycast(from, dir, q.maxDistance, f);
  if (!h.hit) return Newtoon::kNoEntity;
  hit.distance = h.distance;
  hit.inside = h.inside;
  put(hit.point, h.point.x, h.point.y, q.origin[2]);
  put(hit.normal, h.normal.x, h.normal.y, 0.f);
  return h.entity;
}

}  // namespace

bool castPhysics(Editor& ed, tool::Entity self, const ToolCastQuery& q, ToolCastHit& hit) {
  hit = {};
  const bool flat = q.space == 2;
  const Newtoon::Entity body = flat ? cast2D(ed.play.phys2d, self, q, hit) : cast3D(ed.play, self, q, hit);
  const std::vector<tool::Entity>& ents = flat ? ed.play.phys2d.ents : ed.play.ents;
  const bool found = body != Newtoon::kNoEntity && body < ents.size();
  if (found) {
    const tool::Entity e = ents[body];
    const Name* n = std::as_const(ed.scene.world()).get<Name>(e);
    std::snprintf(hit.name, sizeof hit.name, "%s", n ? n->text : "");
    std::snprintf(hit.ref, sizeof hit.ref, "%s", scriptRefOf(e.index, e.generation).c_str());
  }
  if (q.draw && ed.play.castTraces.size() < kMaxTraces) ed.play.castTraces.push_back({q, hit, found});
  return found;
}

namespace view_overlays {

namespace {

tool::Vec3 toTool(const Newtoon::Vec3& v) { return {v.x, v.y, v.z}; }

void ring(const vm::Projection& proj, tool::Vec3 c, tool::Vec3 u, tool::Vec3 v, view::Color col, view::ShapeList& out) {
  constexpr int kSides = 24;
  tool::Vec3 prev = c + u;
  for (int i = 1; i <= kSides; ++i) {
    const float a = 6.2831853f * static_cast<float>(i) / kSides;
    const tool::Vec3 cur = c + u * std::cos(a) + v * std::sin(a);
    axisSeg(proj, prev, cur, col, 1.5f, out);
    prev = cur;
  }
}

void boxEdges(const vm::Projection& proj, const ToolCastQuery& q, tool::Vec3 at, view::Color col, view::ShapeList& out) {
  const bool flat = q.space == 2;
  const float depth = flat ? 0.f : q.size[2];
  const float turn[3] = {flat ? 0.f : q.rotation[0], flat ? 0.f : q.rotation[1], q.rotation[2]};
  const Newtoon::Mat3 R = eulerToQuat(turn).ToMat3();
  tool::Vec3 corner[8];
  for (int i = 0; i < 8; ++i)
    corner[i] = at + toTool(R * Newtoon::Vec3{(i & 1) ? q.size[0] : -q.size[0], (i & 2) ? q.size[1] : -q.size[1], (i & 4) ? depth : -depth});
  const int corners = flat ? 4 : 8;
  for (int bit = 1; bit < corners; bit <<= 1)
    for (int i = 0; i < corners; ++i)
      if (!(i & bit)) axisSeg(proj, corner[i], corner[i | bit], col, 1.5f, out);
}

void volume(const vm::Projection& proj, const ToolCastQuery& q, tool::Vec3 at, view::Color col, view::ShapeList& out) {
  const bool flat = q.space == 2;
  if (q.shape == TOOL_CAST_ROUND) {
    const tool::Vec3 x{q.size[0], 0.f, 0.f}, y{0.f, q.size[0], 0.f}, z{0.f, 0.f, q.size[0]};
    ring(proj, at, x, y, col, out);
    if (!flat) { ring(proj, at, y, z, col, out); ring(proj, at, z, x, col, out); }
  } else if (q.shape == TOOL_CAST_BOX) {
    boxEdges(proj, q, at, col, out);
  }
}

}  // namespace

void buildCastTraces(const Editor& ed, const vm::Projection& proj, view::ShapeList& out) {
  for (const CastTrace& t : ed.play.castTraces) {
    const view::Color col = t.found ? view::Rgba(255, 80, 70, 235) : view::Rgba(90, 230, 120, 220);
    const tool::Vec3 from{t.query.origin[0], t.query.origin[1], t.query.origin[2]};
    const tool::Vec3 dir = tool::normalize(tool::Vec3{t.query.direction[0], t.query.direction[1], t.query.space == 2 ? 0.f : t.query.direction[2]});
    const tool::Vec3 end = from + dir * (t.found ? t.hit.distance : t.query.maxDistance);
    axisSeg(proj, from, end, col, 2.f, out);
    volume(proj, t.query, end, col, out);
    if (!t.found) continue;
    const tool::Vec3 p{t.hit.point[0], t.hit.point[1], t.hit.point[2]}, n{t.hit.normal[0], t.hit.normal[1], t.hit.normal[2]};
    axisSeg(proj, p, p + n * 0.6f, view::Rgba(255, 220, 70, 240), 2.f, out);
    vm::Pixel s{};
    if (proj.point(p, s)) out.circleFilled(s, 4.f, view::Rgba(255, 220, 70, 240));
  }
}

}  // namespace view_overlays
}  // namespace editor
