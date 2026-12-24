// Cena minima dos autotestes de fisica do editor: criar corpo, ligar junta, rodar quadros e ler a pose.
#pragma once
#include "components.hpp"
#include "editor_state.hpp"

#include <cmath>
#include <cstdio>

namespace editor {

struct PhysicsLinkScene {
  Editor& ed;
  tool::Entity solid(const char* name, int body, float x, float y, float z, float sx = 1.f, float sy = 1.f, float sz = 1.f, float mass = 1.f) {
    const tool::Entity e = ed.makeMesh(name, 0, x, y, z);
    Transform* t = ed.scene.world().get<Transform>(e);
    t->scale[0] = sx; t->scale[1] = sy; t->scale[2] = sz;
    PhysicsComp p; p.body = body; p.mass = mass;
    ed.scene.world().add<PhysicsComp>(e, p);
    return e;
  }
  JointComp& joint(tool::Entity e, const char* target, int type) {
    JointComp j; j.type = type;
    std::snprintf(j.target, sizeof j.target, "%s", target);
    return ed.scene.world().add<JointComp>(e, j);
  }
  Transform at(const char* name) {
    const tool::Entity e = ed.findByName(name);
    const Transform* t = ed.scene.world().alive(e) ? std::as_const(ed.scene.world()).get<Transform>(e) : nullptr;
    return t ? *t : Transform{{-1000.f, -1000.f, -1000.f}, {0.f, 0.f, 0.f}, {1.f, 1.f, 1.f}};
  }
  void run(int frames) { for (int i = 0; i < frames; ++i) ed.stepPlay(1.f / 60.f); }
};

inline float linkDistance(const Transform& a, const Transform& b) {
  return std::hypot(a.pos[0] - b.pos[0], a.pos[1] - b.pos[1], a.pos[2] - b.pos[2]);
}

}  // namespace editor
