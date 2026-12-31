// Autoteste do editor: componente Projectile no Play (play_projectiles.hpp).
#pragma once
#include "play_projectiles.hpp"
#include "selftest_context.hpp"
#include "selftest_physics_scene.hpp"

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

namespace editor {

struct ProjectileScene {
  PhysicsLinkScene s;
  tool::Entity mold, gun;

  // Molde "Shot", canhao "Gun" na origem e parede fina "Wall" a 10 m, na frente (-Z).
  // Comeca com a cena vazia: com dois "Shot", o canhao atiraria o molde do caso anterior.
  static ProjectileScene make(PhysicsLinkScene s, const std::function<void(tool::scene::ProjectileComp&)>& tune = {}) {
    clearScene(s.ed.scene, true);
    ProjectileScene p{s, s.ed.makeMesh("Shot", 1, 0.f, 50.f, 0.f), s.ed.make("Gun")};
    tool::scene::ProjectileComp c;
    std::snprintf(c.hitEvent, sizeof c.hitEvent, "%s", "damage");
    if (tune) tune(c);
    s.ed.scene.world().add<tool::scene::ProjectileComp>(p.mold, c);
    (void)s.solid("Wall", 0, 0.f, 0.f, -10.f, 6.f, 6.f, 0.05f);
    s.ed.startPlay();
    return p;
  }
  void fire() { (void)s.ed.spawnCopy("Shot", "", nullptr, gun); }
  [[nodiscard]] std::size_t alive() const { return s.ed.play.projectiles.alive(); }
  [[nodiscard]] std::size_t hits() const { return s.ed.play.projectiles.hits; }
  [[nodiscard]] tool::scene::ProjectilePool::Slot shot() const { return s.ed.play.projectiles.molds.at(0).pool.slots().at(0); }
};

inline void checkProjectileHits(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  {
    ProjectileScene p = ProjectileScene::make(s, [](auto& c) { c.speed = 500.f; });
    std::size_t before = 0, after = 0;
    ed.scene.world().eachRead<Name>([&](tool::Entity, const Name&) { ++before; });
    p.fire();
    ed.scene.world().eachRead<Name>([&](tool::Entity, const Name&) { ++after; });
    check(before == after && p.alive() == 1, "projectile: firing creates a shot and no scene object");
    check(ed.scene.world().has<Inactive>(p.mold), "projectile: the template is hidden during Play");
    s.run(3);
    check(p.hits() == 1 && p.alive() == 0, "projectile: a 500 m/s shot hits a thin wall once and is destroyed on collide by default");
    const auto got = ed.objectInbox.find(ed.findByName("Wall").index);
    check(got != ed.objectInbox.end() && !got->second.empty() && got->second.back() == "damage", "projectile: who was hit receives the hit event");
    p.fire();
    ed.stopPlay();
    check(ed.play.projectiles.alive() == 0 && !ed.scene.world().has<Inactive>(ed.findByName("Shot")), "projectile: Stop clears the shots and shows the template again");
  }
  ProjectileScene p = ProjectileScene::make(s, [](auto& c) { c.destroyOnCollide = false; c.speed = 100.f; c.maxLife = 1.f; });
  p.fire();
  s.run(30);
  check(p.hits() == 1 && p.alive() == 1 && std::fabs(p.shot().pos[2] + 9.8f) < 0.2f, "projectile: with destroy off, the shot stops at the wall and hits once");
  s.run(40);
  check(p.alive() == 0, "projectile: life ends a shot that stopped");
  ed.stopPlay();
}

inline void checkProjectileLaunch(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  ProjectileScene p = ProjectileScene::make(s, [](auto& c) { c.maxDistance = 5.f; });
  ed.scene.world().get<Transform>(p.gun)->rot[1] = 90.f;   // frente -Z girada 90 graus: -X
  p.fire();
  s.run(6);
  check(p.shot().pos[0] < -1.f && std::fabs(p.shot().pos[2]) < 0.05f, "projectile: launch follows the shooter rotation");
  s.run(30);
  check(p.alive() == 0 && p.hits() == 0, "projectile: a shot past max distance goes back to the pool");
  ed.stopPlay();

  {
    ProjectileScene p = ProjectileScene::make(s, [](auto& c) { c.launchOnCreate = false; });
    p.fire();
    s.run(10);
    check(p.alive() == 1 && std::fabs(p.shot().pos[2]) < 1e-5f, "projectile: launch off keeps the shot still");
    ed.stopPlay();
  }
  {
    ProjectileScene p = ProjectileScene::make(s, [](auto& c) { c.direction[2] = 0.f; });
    p.fire();
    check(p.alive() == 0, "projectile: zero direction is refused");
    ed.stopPlay();
  }
  {
    ProjectileScene p = ProjectileScene::make(s, [](auto& c) { c.maxCapacity = 3; });
    for (int i = 0; i < 5; ++i) p.fire();
    check(p.alive() == 3, "projectile: max alive is respected");
    ed.stopPlay();
  }
}

inline void checkProjectileFile(PhysicsLinkScene s, const SelfTestCheck& check) {
  tool::World& w = s.ed.scene.world();
  const tool::Entity e = s.ed.make("ShotFile");
  tool::scene::ProjectileComp c;
  c.direction[0] = 1.f; c.direction[2] = 0.f; c.maxDistance = 0.f; c.launchOnCreate = false; c.destroyOnCollide = false;
  std::snprintf(c.hitEvent, sizeof c.hitEvent, "%s", "hurt");
  w.add<tool::scene::ProjectileComp>(e, c);
  tool::Json j = tool::Json::object();
  scene_io::saveProjectile(w, e, j);
  const tool::Entity b = s.ed.make("ShotBack");
  scene_io::loadProjectile(w, b, j);
  const auto* r = w.get<tool::scene::ProjectileComp>(b);
  check(r && r->direction[0] == 1.f && r->direction[2] == 0.f && r->maxDistance == 0.f && !r->launchOnCreate && !r->destroyOnCollide &&
        std::string(r->hitEvent) == "hurt", "projectile: every field survives saving");
  const auto old = tool::Json::parse(R"({"projectile":{"speed":35}})");
  scene_io::loadProjectile(w, b, *old);
  r = w.get<tool::scene::ProjectileComp>(b);
  check(r && r->speed == 35.f && r->launchOnCreate && r->destroyOnCollide && r->direction[2] == -1.f, "projectile: an old scene keeps its speed and gets the defaults");
}

}  // namespace editor
