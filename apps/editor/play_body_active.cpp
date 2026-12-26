// Corpos de play_body_active.hpp.
#include "play_body_active.hpp"

#include "editor_play.hpp"
#include "physics_links_internal.hpp"
#include "tool/debug/debug.hpp"

#include <algorithm>
#include <cmath>

namespace editor {
namespace {

std::array<tool::u64, 6> sourcesOf(const tool::World& w) {
  return {w.epochOf<Inactive>(), w.epochOf<PhysicsComp>(), w.epochOf<SolidBodyComp>(),
          w.epochOf<RigidBody2DComp>(), w.epochOf<VoxelChunk>(), w.epochOf<RagdollComp>()};
}

bool hasBodyComp(const tool::World& w, tool::Entity e) {
  return w.has<PhysicsComp>(e) || w.has<SolidBodyComp>(e) || w.has<VoxelChunk>(e);
}

// Objetos ativos que deviam ter corpo e ainda nao tem.
std::vector<tool::Entity> bodiesMissing(const Editor& ed) {
  const tool::World& w = ed.scene.world();
  const PlayRuntime& play = ed.play;
  std::vector<tool::Entity> out;
  const auto wants = [&](tool::Entity e) { return !w.has<Inactive>(e) && w.has<Transform>(e) && play.resolveBody(e) < 0; };
  w.eachRead<PhysicsComp>([&](tool::Entity e, const PhysicsComp&) {
    if (wants(e) && !physics_links::isRagdollMember(play, e)) out.push_back(e);
  });
  w.eachRead<SolidBodyComp>([&](tool::Entity e, const SolidBodyComp&) {
    if (wants(e) && !w.has<PhysicsComp>(e) && !physics_links::isRagdollMember(play, e)) out.push_back(e);
  });
  w.eachRead<RagdollComp>([&](tool::Entity e, const RagdollComp&) {
    const auto& tried = play.links.triedDolls;
    if (!w.has<Inactive>(e) && std::find(tried.begin(), tried.end(), e) == tried.end() && std::find(out.begin(), out.end(), e) == out.end()) out.push_back(e);
  });
  return out;
}

void addVoxels(Editor& ed) {
  const tool::World& w = ed.scene.world();
  bool any = false;
  w.eachRead<VoxelChunk, Transform>([&](tool::Entity e, const VoxelChunk& chunk, const Transform& t) {
    if (w.has<Inactive>(e) || ed.play.voxelOwners.count(e.index)) return;
    ed.pushVoxelChunkPhysics(e, chunk, t);
    any = true;
  });
  if (!any || ed.play.ents.empty()) return;
  ed.play.world.Rebuild(ed.play.tf, ed.play.rb, ed.play.col);   // inclui as colunas novas na BVH4 mesmo se o mundo ja estava pronto
  ed.play.built = true;
}

}  // namespace

void markPlayBodiesSynced(Editor& ed) { ed.play.bodySources = sourcesOf(ed.scene.world()); }

void syncPlayBodies(Editor& ed) {
  const tool::World& w = ed.scene.world();
  PlayRuntime& play = ed.play;
  if (!ed.sceneInfo.physics.enabled || play.bodySources == sourcesOf(w)) return;
  if (const auto born = bodiesMissing(ed); !born.empty()) joinPhysics(ed, born);
  addVoxels(ed);
  for (size_t i = 0; i < play.ents.size(); ++i) {
    const tool::Entity e = play.ents[i];
    if (play.dead[i] || physics_links::isRagdollMember(play, e)) continue;   // o boneco liga e desliga as proprias partes
    const bool alive = w.alive(e);
    if (alive && !hasBodyComp(w, e)) play.disableBody(e, static_cast<uint32_t>(i));   // o componente foi tirado
    else play.enableBody(i, alive && !w.has<Inactive>(e));
  }
  if (play.phys2d.world) {
    addBodies2D(w, play.phys2d);
    play.phys2d.built = !play.phys2d.ents.empty();
  }
  markPlayBodiesSynced(ed);
}

bool Editor::pushRuntimeBody(tool::Entity e) {
  const tool::World& w = scene.world();
  const PhysicsComp* p = w.get<PhysicsComp>(e);
  const SolidBodyComp* sb = w.get<SolidBodyComp>(e);
  if ((!p && !sb) || !w.has<Transform>(e) || w.has<Inactive>(e) || !sceneInfo.physics.enabled) return false;
  const Newtoon::Transform pose = physics_links::poseOf(*this, e);
  if (p) addPhysicsBody(play, e, *p, pose, colliderFor(e));
  else addSolidBody(play, e, *sb, pose, colliderFor(e));
  return true;
}

void resizeBody(Editor& ed, tool::Entity e) {
  const tool::World& w = ed.scene.world();
  PlayRuntime& play = ed.play;
  const Transform* t = w.get<Transform>(e);
  if (!t || physics_links::isRagdollMember(play, e)) return;
  Physics2DRuntime& p2 = play.phys2d;
  if (const auto it = p2.indexOf.find(e.index); p2.built && it != p2.indexOf.end() && p2.ents[it->second] == e) {
    p2.tf[it->second].scale = {std::fabs(t->scale[0]), std::fabs(t->scale[1])};
    p2.rb[it->second].WakeUp();
  }
  if (!play.built) return;
  if (const VoxelChunk* chunk = w.get<VoxelChunk>(e); chunk && play.voxelOwners.count(e.index)) {   // a escala muda cada coluna
    for (size_t i = 0; i < play.ents.size(); ++i)
      if (play.ents[i] == e && !play.dead[i]) play.disableBody(e, static_cast<uint32_t>(i));
    ed.pushVoxelChunkPhysics(e, *chunk, *t);
    play.world.Rebuild(play.tf, play.rb, play.col);   // colunas novas precisam entrar na BVH4 na mesma hora
    return;
  }
  const int body = play.resolveBody(e);
  if (body < 0) return;
  const size_t i = static_cast<size_t>(body);
  Newtoon::Collider& col = play.col[i];
  Newtoon::Collider c = ed.colliderFor(e);
  c.isTrigger = col.isTrigger; c.materialId = col.materialId; c.layer = col.layer; c.enabled = col.enabled;
  if (const PhysicsComp* p = w.get<PhysicsComp>(e); p && play.rb[i].IsDynamic()) {
    Newtoon::Rigidbody m;
    Newtoon::SetMassFromShape(m, c, p->mass);
    play.rb[i].inverseInertiaLocal = m.inverseInertiaLocal;
  }
  if (i < play.com.size()) c.offset -= play.com[i];   // o corpo pode ter o centro de massa fora da origem
  col = c;
  std::vector<Newtoon::Entity> touching;
  play.world.SleepersTouching(play.rb, static_cast<Newtoon::Entity>(i), touching);   // quem dormia encostado reage ao tamanho novo
  touching.push_back(static_cast<Newtoon::Entity>(i));
  for (Newtoon::Entity k : touching) { if (play.rb[k].IsDynamic()) play.rb[k].WakeUp(); play.world.NotifyBodyChanged(k); }
  play.keepCulledAsleep(touching);
}

void reportPhysicsError(PlayRuntime& play) {
  const std::string& now = play.world.LastError();
  if (now == play.physicsError) return;
  play.physicsError = now;
  if (!now.empty()) tool::debug().report("TOOL-W172", tool::Severity::Warning, "Fisica: " + now);
}

}  // namespace editor
