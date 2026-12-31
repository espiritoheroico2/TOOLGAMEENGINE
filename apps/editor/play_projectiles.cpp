// Corpos de play_projectiles.hpp.
#include "play_projectiles.hpp"

#include "editor_hier.hpp"
#include "editor_state.hpp"
#include "play_queries.hpp"
#include "script_targets.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace editor {
namespace {

using tool::scene::ProjectileComp;
using Slot = tool::scene::ProjectilePool::Slot;

struct Hit { tool::Entity target; const char* event; };

std::string nameOf(const Editor& ed, tool::Entity e) {
  const Name* n = std::as_const(ed.scene.world()).get<Name>(e);
  return n ? n->text : "";
}

// O molde do disparo. O deposito nasce aqui, uma vez por Play.
PlayProjectiles::Mold& moldFor(Editor& ed, tool::Entity e, const ProjectileComp& cfg) {
  auto& molds = ed.play.projectiles.molds;
  for (auto& m : molds) if (m.entity == e) return m;
  PlayProjectiles::Mold m;
  m.entity = e;
  m.cfg = cfg;
  m.pool.configure(cfg.maxCapacity, cfg.recycleOldest);
  m.shooters.resize(std::clamp(cfg.maxCapacity, 1u, 16384u));
  m.flat = ed.sceneInfo.twoD || ed.scene.world().has<RigidBody2DComp>(e);
  const auto& w = std::as_const(ed.scene.world());
  if (w.has<ScriptComp>(e)) {
    ed.scriptHost.warn(nullptr, "TOOL-S052", "Projectile: o script do molde '" + nameOf(ed, e) + "' nao roda nos tiros (use o evento do acerto)");
  }
  molds.push_back(std::move(m));
  return molds.back();
}

// Direcao do componente nos eixos de quem atira, sem escala. Em 2D o padrao (0,0,-1) sairia da tela: vale +X.
tool::Vec3 launchDirection(const PlayProjectiles::Mold& m, const tool::Mat4& from) {
  tool::Vec3 d{m.cfg.direction[0], m.cfg.direction[1], m.cfg.direction[2]};
  if (m.flat) d = d.x == 0.f && d.y == 0.f && d.z != 0.f ? tool::Vec3{1.f, 0.f, 0.f} : tool::Vec3{d.x, d.y, 0.f};
  float pos[3], rot[3], scale[3];
  decomposeTRS(from, pos, rot, scale);
  Transform turn;
  std::copy(rot, rot + 3, turn.rot);
  const tool::Vec4 r = worldMatrix(turn).mul({d.x, d.y, d.z, 0.f});
  return {r.x, r.y, r.z};
}

// Varre o passo do tiro. Guarda o acerto para depois: um evento pode mexer na cena.
bool sweepShot(Editor& ed, const PlayProjectiles::Mold& m, tool::Entity shooter, Slot& s, const float (&step)[3], std::vector<Hit>& hits) {
  ToolCastQuery q{};
  q.space = m.flat ? 2 : 3;
  q.shape = TOOL_CAST_ROUND;
  q.size[0] = s.radius;
  std::copy(s.pos, s.pos + 3, q.origin);
  std::copy(step, step + 3, q.direction);
  q.maxDistance = std::sqrt(step[0] * step[0] + step[1] * step[1] + step[2] * step[2]);
  ToolCastHit hit;
  if (!castPhysics(ed, shooter, q, hit)) return false;
  ScriptRef ref;
  if (decodeScriptRef(hit.ref, ref)) hits.push_back({tool::Entity{ref.index, ref.generation}, m.cfg.hitEvent});
  if (m.cfg.destroyOnCollide) return true;
  for (int k = 0; k < 3; ++k) {
    s.pos[k] += s.dir[k] * hit.distance;
    s.vel[k] = 0.f;
  }
  return false;
}

// Gira -Z para a direcao do tiro e aplica a escala do molde.
tool::Mat4 shotMatrix(const Slot& s, const Transform& mold) {
  Transform t;
  std::copy(s.pos, s.pos + 3, t.pos);
  std::copy(mold.scale, mold.scale + 3, t.scale);
  t.rot[0] = std::asin(std::clamp(s.dir[1], -1.f, 1.f)) / kDeg2Rad;
  t.rot[1] = std::atan2(-s.dir[0], -s.dir[2]) / kDeg2Rad;
  return worldMatrix(t);
}

}  // namespace

void hideProjectileMolds(Editor& ed) {
  auto& w = ed.scene.world();
  std::vector<tool::Entity> molds;
  w.eachRead<ProjectileComp>([&](tool::Entity e, const ProjectileComp&) { if (!w.has<Inactive>(e)) molds.push_back(e); });
  for (const tool::Entity e : molds) w.add<Inactive>(e, Inactive{});
}

bool fireProjectile(Editor& ed, tool::Entity mold, tool::Entity shooter, const float* pos) {
  const auto& w = std::as_const(ed.scene.world());
  const ProjectileComp* cfg = w.get<ProjectileComp>(mold);
  if (!cfg) return false;
  PlayProjectiles::Mold& m = moldFor(ed, mold, *cfg);
  const bool shot = w.alive(shooter);
  const tool::Mat4 from = ed.worldMat(shot ? shooter : mold);
  const float origin[3] = {pos ? pos[0] : from.m[3][0], pos ? pos[1] : from.m[3][1], pos ? pos[2] : from.m[3][2]};
  const tool::Vec3 d = launchDirection(m, from);
  const float dir[3] = {d.x, d.y, d.z};
  if (!(d.x * d.x + d.y * d.y + d.z * d.z > 1e-12f)) {
    ed.scriptHost.warn(nullptr, "TOOL-S050", "Projectile: a direcao de '" + nameOf(ed, mold) + "' e zero ou nao e numero; o tiro nao saiu");
    return false;
  }
  const auto h = m.pool.spawn(origin, dir, m.cfg.launchOnCreate ? m.cfg.speed : 0.f, m.cfg.maxLife, m.cfg.radius);
  if (!h.valid()) {
    ed.scriptHost.warn(nullptr, "TOOL-S051", "Projectile: '" + nameOf(ed, mold) + "' ja tem " + std::to_string(m.cfg.maxCapacity) +
                       " tiros vivos; aumente Max alive ou ligue Recycle oldest");
    return false;
  }
  m.shooters[h.index] = shot ? shooter : tool::Entity{};
  return true;
}

void stepProjectiles(Editor& ed, float dt) {
  auto& w = ed.scene.world();
  PlayProjectiles& shots = ed.play.projectiles;
  std::erase_if(shots.molds, [&](const PlayProjectiles::Mold& m) { return !w.alive(m.entity); });
  std::vector<Hit> hits;
  for (PlayProjectiles::Mold& m : shots.molds) {
    const Slot* first = m.pool.slots().data();
    m.pool.advance(dt, m.cfg.maxDistance, [&](Slot& s, const float (&step)[3]) {
      return sweepShot(ed, m, m.shooters[static_cast<std::size_t>(&s - first)], s, step, hits);
    });
  }
  shots.hits += hits.size();
  // `event` aponta para o molde: nada aqui muda a lista de moldes (o destroy dos scripts so roda depois).
  for (const Hit& h : hits) {
    if (h.event[0] && w.alive(h.target)) ed.sendEvent(scriptRefOf(h.target.index, h.target.generation), h.event);
  }
}

void submitProjectiles(Editor& ed) {
  const auto& w = std::as_const(ed.scene.world());
  Editor::MaterialMemo memo;
  std::vector<tool::Mat4> worlds;
  for (const PlayProjectiles::Mold& m : ed.play.projectiles.molds) {
    if (m.pool.activeCount() == 0 || !w.alive(m.entity)) continue;
    const MeshRenderer* mr = w.get<MeshRenderer>(m.entity);
    const Transform* t = w.get<Transform>(m.entity);
    if (!mr || !t) continue;
    const tool::Mesh* mesh = ed.meshOf(*mr);
    if (!mesh) continue;
    tool::Material mat = ed.materialFor(m.entity, *mr, memo);
    mat.castShadow = false;   // muitos e pequenos: sombra custaria mais que o tiro
    worlds.clear();
    for (const Slot& s : m.pool.slots()) if (s.active) worlds.push_back(shotMatrix(s, *t));
    const std::vector<tool::Vec3> albedo(worlds.size(), mat.albedo), emissive(worlds.size(), mat.emissive);
    ed.gpu.drawMany(*mesh, worlds.data(), albedo.data(), emissive.data(), worlds.size(), mat);
  }
}

}  // namespace editor
