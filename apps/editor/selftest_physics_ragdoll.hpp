// Autoteste do editor: boneco (Ragdoll) do componente ate a pose na cena: membros, animacao, queda, volta e pancada.
#pragma once
#include "components.hpp"
#include "editor_hier.hpp"
#include "editor_state.hpp"
#include "play_body_sync.hpp"
#include "selftest_context.hpp"
#include "selftest_physics_scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace editor {

struct DollScene : PhysicsLinkScene {
  explicit DollScene(PhysicsLinkScene s) : PhysicsLinkScene(s) {}
  // Raiz 0,6 m abaixo do peito; o pe fica 0,5 m abaixo da raiz. bodies = os membros ja tem Physics.
  tool::Entity doll(const RagdollComp& comp, float x, float y, bool bodies) {
    tool::World& w = ed.scene.world();
    const tool::Entity root = ed.make("Doll");
    w.get<Transform>(root)->pos[0] = x; w.get<Transform>(root)->pos[1] = y;
    w.add<RagdollComp>(root, comp);
    const auto part = [&](const char* name, tool::Entity up, float px, float py, float sx, float sy, float sz, float mass) {
      const tool::Entity e = solid(name, 1, x + px, y + py, 0.f, sx, sy, sz, mass);
      if (!bodies) w.remove<PhysicsComp>(e);
      ed.setParent(e, up);
      return e;
    };
    const tool::Entity chest = part("DChest", root, 0.f, 0.6f, 0.4f, 0.7f, 0.25f, 30.f);
    (void)part("DHead", chest, 0.f, 1.12f, 0.25f, 0.3f, 0.25f, 5.f);
    (void)part("DLeg", chest, 0.1f, -0.15f, 0.16f, 0.7f, 0.16f, 9.f);
    const tool::Entity arm = part("DArm", chest, 0.4f, 0.85f, 0.36f, 0.14f, 0.14f, 3.f);
    (void)part("DFore", arm, 0.77f, 0.85f, 0.34f, 0.12f, 0.12f, 2.f);
    return root;
  }
  static RagdollComp listed(bool loose) {
    RagdollComp c;
    c.startLoose = loose;
    for (const char* n : {"DChest", "DHead", "DArm", "DFore", "DLeg"}) {
      RagdollMember m;
      std::snprintf(m.name, sizeof m.name, "%s", n);
      c.members.push_back(m);
    }
    return c;
  }
  // Pose de mundo: enquanto animado, o Transform do membro e local.
  Transform world(const char* name) {
    Transform t;
    const tool::Entity e = ed.findByName(name);
    if (ed.scene.world().alive(e)) decomposeTRS(ed.worldMat(e), t.pos, t.rot, t.scale);
    return t;
  }
  tool::Entity doll() { return ed.findByName("Doll"); }
  bool loose() { return ragdollLoose(ed, doll()); }
  size_t body(const char* name) { return static_cast<size_t>(std::max(0, ed.play.resolveBody(ed.findByName(name)))); }
  void floor() { (void)solid("DGround", 0, 0.f, -0.5f, 0.f, 80.f, 1.f, 80.f); }
};

inline void checkRagdollFalls(PhysicsLinkScene base, const SelfTestCheck& check) {
  DollScene s(base);
  Editor& ed = s.ed;
  s.floor();
  (void)s.doll(RagdollComp{}, 0.f, 2.5f, true);        // lista vazia: vale quem tem Physics
  ed.startPlay();
  check(ed.play.links.ragdolls.size() == 1 && ed.play.links.ragdolls[0].control.Joints().size() == 4 && s.loose(), "an empty list uses the children with Physics and starts loose");
  s.run(180);
  const Transform chest = s.world("DChest");
  check(chest.pos[1] < 0.8f && chest.pos[1] > 0.05f, "the ragdoll falls and rests on the ground");
  bool together = true;
  for (const char* n : {"DHead", "DArm", "DLeg"}) together &= linkDistance(chest, s.world(n)) < 1.1f;
  check(together, "the parts of the ragdoll stay together after the fall");
  check(std::fabs(s.world("Doll").pos[0] - chest.pos[0]) < 0.3f, "the object of the ragdoll goes with the fallen body");
  ed.stopPlay();
  check(ed.parentOf(ed.findByName("DHead")) == ed.findByName("DChest") && std::fabs(s.world("DChest").pos[1] - 3.1f) < 1e-3f, "Stop gives the parts back to their parents");
}

inline void checkRagdollAnimated(PhysicsLinkScene base, const SelfTestCheck& check) {
  DollScene s(base);
  Editor& ed = s.ed;
  tool::World& w = ed.scene.world();
  s.floor();
  const tool::Entity root = s.doll(DollScene::listed(false), 0.f, 0.5f, false);
  ed.startPlay();
  const auto& links = ed.play.links.ragdolls;
  check(links.size() == 1 && links[0].parts.size() == 5 && !s.loose(), "members without Physics get bodies of their own");
  if (links.size() != 1 || links[0].parts.size() != 5) { ed.stopPlay(); return; }
  const Newtoon::Collider arm = ed.play.col[s.body("DArm")];
  check(std::fabs(arm.extents.x - 0.18f) < 2e-3f && std::fabs(arm.extents.y - 0.07f) < 2e-3f, "the body of a member has the size of its mesh");
  check(std::fabs(links[0].control.TotalMass() - 70.f) < 0.5f, "the weight of the ragdoll is shared by the members");
  // "Animacao": o boneco anda a 3 m/s e balanca o braco, sem fisica nenhuma no caminho.
  bool exact = true;
  for (int i = 1; i <= 60; ++i) {
    w.get<Transform>(root)->pos[0] = 0.05f * static_cast<float>(i);
    Transform* a = w.get<Transform>(ed.findByName("DArm"));
    a->rot[2] = 20.f * std::sin(0.1f * static_cast<float>(i));
    const Transform want = *a;
    s.run(1);
    const Transform got = s.at("DArm");
    exact &= std::fabs(got.rot[2] - want.rot[2]) < 1e-4f && linkDistance(got, want) < 1e-5f && ed.parentOf(ed.findByName("DArm")) == ed.findByName("DChest");
  }
  check(exact, "while animated the ragdoll does not touch the animation");
  const Transform local = s.at("DArm");
  const float standing = s.world("Doll").pos[1], before = s.world("DChest").pos[0];
  check(setRagdoll(ed, root, true) && s.loose(), "a script can let the ragdoll go");
  s.run(10);
  check(s.world("DChest").pos[0] > before + 0.3f, "the fall keeps the speed of the animation");
  s.run(170);
  const Transform fallen = s.world("DChest");
  check(fallen.pos[1] < 0.75f && fallen.pos[1] > 0.05f, "after the script the ragdoll falls");
  check(setRagdoll(ed, root, false) && !s.loose(), "a script can hold the ragdoll again");
  s.run(30);
  const Transform up = s.world("Doll"), chest = s.world("DChest"), back = s.at("DArm");
  check(std::fabs(up.pos[1] - standing) < 0.08f && std::fabs(chest.rot[2]) < 0.1f && std::fabs(chest.pos[0] - fallen.pos[0]) < 0.1f, "a held ragdoll stands up where it fell");
  check(ed.parentOf(ed.findByName("DArm")) == ed.findByName("DChest") && linkDistance(back, local) < 1e-4f && std::fabs(back.rot[2] - local.rot[2]) < 1e-3f, "a held ragdoll returns to the animated pose");
  check(setRagdoll(ed, root, true) && s.loose(), "the ragdoll can fall a second time");
  s.run(5);
  ed.stopPlay();
  check(std::fabs(s.world("DChest").pos[0]) < 1e-3f && !w.has<PhysicsComp>(ed.findByName("DArm")), "Stop restores the doll and leaves no Physics behind");
}

// Animator de verdade: um clipe que leva o braco para cima; solto, o clipe para de escrever no braco.
inline void checkRagdollAnimator(PhysicsLinkScene base, const SelfTestCheck& check) {
  namespace A = tool::anim;
  DollScene s(base);
  Editor& ed = s.ed;
  s.floor();
  A::Graph g;
  A::Clip c; c.name = "up";
  A::Track tr; tr.prop = g.propIndex("rot.z"); tr.keys = {{0.f, 0.f, A::Interp::Linear}, {2.f, 60.f, A::Interp::Linear}};
  c.tracks.push_back(tr); c.updateLength(); g.clips.push_back(c); g.states.push_back({"S", 0, -1, 1.f});
  const std::string rel = "Assets/ragdoll_selftest.toolanim";
  ed.project.ensure(); writeTextFile(ed.project.resolve(rel), A::toText(g));
  const tool::Entity root = s.doll(DollScene::listed(false), 0.f, 0.5f, false);
  AnimatorComp ac; ser::copyStr(ac.graph, sizeof ac.graph, rel);
  ed.scene.world().add<AnimatorComp>(ed.findByName("DArm"), ac);
  ed.startPlay();
  for (int i = 0; i < 30; ++i) ed.tick(1.0 / 60.0);
  check(std::fabs(s.at("DArm").rot[2] - 15.f) < 2.f, "the Animator moves a member of the ragdoll");
  check(setRagdoll(ed, root, true), "the animated ragdoll is let go");
  for (int i = 0; i < 120; ++i) ed.tick(1.0 / 60.0);
  check(s.world("DChest").pos[1] < 0.75f && linkDistance(s.world("DArm"), s.world("DChest")) < 0.8f, "the Animator stops while the ragdoll is loose");
  check(setRagdoll(ed, root, false), "the ragdoll goes back to the Animator");
  const float held = s.at("DArm").rot[2];
  for (int i = 0; i < 30; ++i) ed.tick(1.0 / 60.0);
  check(std::fabs(s.at("DArm").rot[2] - held) > 5.f, "the Animator continues when the ragdoll is held");
  ed.stopPlay();
  ed.scene.world().get<RagdollComp>(ed.findByName("Doll"))->startLoose = true;
  ed.startPlay();
  for (int i = 0; i < 90; ++i) ed.tick(1.0 / 60.0);
  check(linkDistance(s.world("DArm"), s.world("DChest")) < 0.8f && s.loose(), "a ragdoll that starts loose ignores the Animator from the first frame");
  ed.stopPlay();
}

// Dois bonecos: a pancada em um nao mexe com o outro, e o que ficou de pe continua acompanhando a cena.
inline void checkRagdollPair(PhysicsLinkScene base, const SelfTestCheck& check) {
  DollScene s(base);
  Editor& ed = s.ed;
  s.floor();
  RagdollComp comp;                                    // lista vazia: os nomes das partes se repetem entre os dois
  comp.startLoose = false; comp.onHit = true; comp.hitForce = 60.f;
  const tool::Entity left = s.doll(comp, 0.f, 0.5f, true), right = s.doll(comp, 10.f, 0.5f, true);
  const tool::Entity rock = s.solid("PairRock", 1, 10.f, 1.1f, 3.f, 0.4f, 0.4f, 0.4f, 20.f);
  ed.scene.world().get<PhysicsComp>(rock)->useGravity = false;
  ed.startPlay();
  const float fast[3] = {0.f, 0.f, -8.f};
  check(ed.play.links.ragdolls.size() == 2 && setBodyVelocity(ed.play, rock, fast), "two ragdolls enter the physics");
  ed.scene.world().get<Transform>(left)->pos[0] = -1.f;
  s.run(60);
  check(ragdollLoose(ed, right) && !ragdollLoose(ed, left), "only the ragdoll that was hit falls");
  const auto& held = ed.play.links.ragdolls[0];
  const int body = ed.play.resolveBody(held.parts[0]);
  check(held.root == left && body >= 0 && std::fabs(ed.play.tf[static_cast<size_t>(body)].position.x + 1.f) < 0.05f,
        "the bodies of the standing ragdoll follow the scene");
  ed.stopPlay();
}

inline void checkRagdollHit(PhysicsLinkScene base, const SelfTestCheck& check) {
  DollScene s(base);
  Editor& ed = s.ed;
  s.floor();
  RagdollComp comp = DollScene::listed(false);
  comp.startLoose = false; comp.onHit = true; comp.hitForce = 60.f;
  (void)s.doll(comp, 0.f, 0.5f, false);
  for (const char* n : {"Pebble", "Rock"}) {
    const bool rock = n[0] == 'R';
    const tool::Entity e = s.solid(n, 1, rock ? 10.f : 0.f, 1.1f, 3.f, 0.4f, 0.4f, 0.4f, rock ? 20.f : 2.f);
    ed.scene.world().get<PhysicsComp>(e)->useGravity = false;
  }
  ed.startPlay();
  const float fast[3] = {0.f, 0.f, -8.f};
  check(setBodyVelocity(ed.play, ed.findByName("Pebble"), fast), "the small stone is thrown");
  s.run(60);
  check(!s.loose() && s.at("Pebble").pos[2] > 0.f, "a weak hit bounces and does not knock the ragdoll down");
  ed.destroy(ed.findByName("Pebble"));
  const tool::Entity rock = ed.findByName("Rock");
  const float in[3] = {0.f, 1.1f, 3.f}, still[3] = {0.f, 0.f, 0.f}, from[3] = {10.f, 1.1f, 3.f};
  moveBody(ed.play, rock, from, still, in, still);
  check(setBodyVelocity(ed.play, rock, fast), "the rock is thrown");
  int frames = 0;
  while (!s.loose() && frames < 60) { s.run(1); ++frames; }
  check(s.loose() && frames > 10, "a hit above the limit lets the ragdoll go, and only when it arrives");
  s.run(15);
  const Transform chest = s.world("DChest");
  check(chest.pos[2] < -0.15f && chest.pos[2] > -2.5f, "the hit pushes the body away");
  s.run(150);
  check(s.world("DChest").pos[1] < 0.75f, "the ragdoll that was hit falls");
  ed.stopPlay();
}

// Personagem com corpo proprio (capsula): so a queda alta derruba.
inline void checkRagdollMover(PhysicsLinkScene base, const SelfTestCheck& check) {
  DollScene s(base);
  Editor& ed = s.ed;
  tool::World& w = ed.scene.world();
  s.floor();
  RagdollComp comp = DollScene::listed(false);
  comp.onHit = comp.hitScenery = true; comp.hitForce = 350.f;
  const tool::Entity root = s.doll(comp, 0.f, 0.9f, false);
  PhysicsComp p; p.body = 1; p.mass = 70.f; p.lockedAxes = Newtoon::kLockRotation;
  w.add<PhysicsComp>(root, p);
  ed.startPlay();
  check(ed.play.links.ragdolls.size() == 1 && ed.play.links.ragdolls[0].mover >= 0, "the Physics of the ragdoll object carries the animated character");
  s.run(90);
  check(!s.loose() && std::fabs(s.world("Doll").pos[1] - 0.5f) < 0.03f && std::fabs(s.world("DChest").pos[1] - 1.1f) < 0.03f, "a small drop does not knock the character down");
  ed.stopPlay();
  { Transform* t = w.get<Transform>(ed.findByName("Doll")); t->pos[1] = 5.f; }
  ed.startPlay();
  int frames = 0;
  while (!s.loose() && frames < 120) { s.run(1); ++frames; }
  const size_t mover = static_cast<size_t>(std::max(0, ed.play.links.ragdolls[0].mover));
  check(s.loose() && frames > 40 && !ed.play.col[mover].enabled, "a high fall lets the ragdoll go and turns the character body off");
  s.run(150);
  check(s.world("DChest").pos[1] < 0.75f && s.world("DChest").pos[1] > 0.05f, "after the high fall the ragdoll rests on the ground");
  check(setRagdoll(ed, ed.findByName("Doll"), false) && ed.play.col[mover].enabled, "holding the ragdoll turns the character body on again");
  s.run(60);
  check(!s.loose() && std::fabs(s.world("Doll").pos[1] - 0.5f) < 0.05f, "the character stands on its own body again");
  ed.stopPlay();
}

// Personagem comum: o objeto do membro fica na junta (ombro) e a malha e filha dele.
inline void checkRagdollPivots(PhysicsLinkScene base, const SelfTestCheck& check) {
  DollScene s(base);
  Editor& ed = s.ed;
  tool::World& w = ed.scene.world();
  s.floor();
  const tool::Entity root = ed.make("Doll");
  RagdollComp comp; comp.startLoose = false; comp.members.resize(2);
  std::snprintf(comp.members[0].name, sizeof comp.members[0].name, "Hip");
  std::snprintf(comp.members[1].name, sizeof comp.members[1].name, "Leg");
  w.add<RagdollComp>(root, comp);
  const auto limb = [&](const char* name, const char* mesh, tool::Entity up, float pivot, float middle, float height) {
    const tool::Entity e = ed.make(name);
    w.get<Transform>(e)->pos[1] = pivot;
    const tool::Entity m = ed.makeMesh(mesh, 0, 0.f, middle, 0.f);
    Transform* t = w.get<Transform>(m); t->scale[0] = t->scale[2] = 0.2f; t->scale[1] = height;
    ed.setParent(m, e); ed.setParent(e, up);
    return e;
  };
  const tool::Entity hip = limb("Hip", "HipMesh", root, 3.f, 3.2f, 0.4f);
  (void)limb("Leg", "LegMesh", hip, 3.f, 2.6f, 0.8f);
  ed.startPlay();
  s.run(5);
  const size_t leg = s.body("Leg");
  check(std::fabs(ed.play.tf[leg].position.y - 2.6f) < 1e-3f && std::fabs(ed.play.col[leg].extents.y - 0.4f) < 1e-3f, "the weight of a member is in the middle of its mesh, not on the joint");
  check(std::fabs(s.world("Leg").pos[1] - 3.f) < 1e-3f, "the member itself stays on the joint");
  check(setRagdoll(ed, root, true), "a doll with members on the joints is let go");
  s.run(15);
  const Transform a = s.world("Leg"), b = s.world("LegMesh");
  check(a.pos[1] < 2.95f && std::fabs(linkDistance(a, b) - 0.4f) < 5e-3f, "the mesh stays in place inside its member during the fall");
  s.run(200);
  check(linkDistance(s.world("Leg"), s.world("Hip")) < 0.06f, "the joint of the member does not come apart");
  ed.stopPlay();
}

inline void checkRagdollDetail(PhysicsLinkScene base, const SelfTestCheck& check) {
  DollScene s(base);
  Editor& ed = s.ed;
  tool::World& w = ed.scene.world();
  s.floor();
  RagdollComp comp = DollScene::listed(true);
  comp.detail = 1;
  const tool::Entity root = s.doll(comp, 0.f, 1.5f, false);
  check(physicsLinkProblem(ed, root).empty(), "a complete list has no warning");
  ed.startPlay();
  check(ed.play.links.ragdolls.size() == 1 && ed.play.links.ragdolls[0].parts.size() == 4 && ed.play.links.ragdolls[0].members.size() == 5, "simplified: the forearm joins the arm and the trunk stays exact");
  check(ed.play.resolveBody(ed.findByName("DFore")) < 0 && ed.play.col[s.body("DArm")].extents.x > 0.3f, "simplified: one body covers the whole arm");
  const float reach = linkDistance(s.world("DArm"), s.world("DFore"));
  s.run(150);
  check(s.world("DChest").pos[1] < 0.75f && std::fabs(linkDistance(s.world("DArm"), s.world("DFore")) - reach) < 1e-3f, "simplified: the forearm goes with the arm");
  ed.stopPlay();
  RagdollComp& c = *w.get<RagdollComp>(ed.findByName("Doll"));
  std::snprintf(c.members[1].name, sizeof c.members[1].name, "Nobody");
  check(physicsLinkProblem(ed, ed.findByName("Doll")) == "A member of the list is not inside this object.", "a member that does not exist is explained in the Inspector");
  c.members.resize(1);
  check(!physicsLinkProblem(ed, ed.findByName("Doll")).empty(), "one member is not a ragdoll");
  ed.startPlay();
  check(ed.play.links.ragdolls.empty(), "a ragdoll with one member stays out of the physics");
  ed.stopPlay();
}

}  // namespace editor
