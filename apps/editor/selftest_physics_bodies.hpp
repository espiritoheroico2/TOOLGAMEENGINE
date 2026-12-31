// Autoteste do editor: corpos que entram, saem ou mudam de tamanho com o Play andando (play_body_active.hpp).
#pragma once
#include "play_body_active.hpp"
#include "play_body_sync.hpp"
#include "selftest_context.hpp"
#include "selftest_physics_scene.hpp"

#include <cmath>
#include <string>

namespace editor {

// O script e o Narrative ligam e desligam os filhos junto, como o Inspector; o filho apagado sozinho continua apagado.
inline void checkActiveTree(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  tool::World& w = ed.scene.world();
  const tool::Entity root = ed.makeMesh("TreeRoot", 0, 0.f, 0.f, 0.f), kid = ed.makeMesh("TreeKid", 0, 0.f, 1.f, 0.f);
  const tool::Entity tip = ed.makeMesh("TreeTip", 0, 0.f, 2.f, 0.f), alone = ed.makeMesh("TreeAlone", 0, 0.f, 3.f, 0.f);
  ed.setParent(kid, root); ed.setParent(tip, kid); ed.setParent(alone, root);
  const auto off = [&](tool::Entity e) { return w.has<Inactive>(e); };
  ed.setActiveByName("TreeAlone", false);
  ed.setActiveByName("TreeRoot", false);
  check(off(root) && off(kid) && off(tip) && off(alone), "turning an object off from a script turns its children off");
  check(saveEntity(ed.scene, alone)["inactiveSelf"].asBool(false) && !saveEntity(ed.scene, kid).has("inactiveSelf"),
        "the scene file tells a child turned off alone from one turned off by its parent");
  ed.setActiveByName("TreeRoot", true);
  check(!off(root) && !off(kid) && !off(tip) && off(alone), "turning it on again leaves the child that was already off");
  ed.setHiddenTree(root, true);
  ed.setHiddenTree(kid, false);
  check(off(root) && !off(kid) && !off(tip), "a child can be shown while its parent is off");
  ed.setHiddenTree(root, false);
}

inline void checkBodyActivation(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  tool::World& w = ed.scene.world();
  (void)s.solid("BBase", 0, 0.f, 0.f, 0.f);
  (void)s.solid("BTop", 1, 0.f, 1.f, 0.f);
  (void)s.solid("BDrop", 1, 4.f, 9.f, 0.f);
  w.add<Inactive>(s.solid("BLate", 1, 8.f, 5.f, 0.f), Inactive{});
  ed.startPlay();
  const int late = ed.play.resolveBody(ed.findByName("BLate"));
  s.run(120);
  check(late < 0 && std::fabs(s.at("BLate").pos[1] - 5.f) < 1e-4f, "an object that starts disabled has no body and stays still");
  check(std::fabs(s.at("BTop").pos[1] - 1.f) < 0.05f, "the base holds the cube");
  ed.setActiveByName("BBase", false);
  ed.setActiveByName("BLate", true);
  s.run(60);
  check(s.at("BTop").pos[1] < -1.f, "a disabled object stops holding what was on it");
  check(s.at("BLate").pos[1] < 2.f, "an object enabled during Play gets a body and falls");
  ed.setActiveByName("BLate", false);
  const float held = s.at("BLate").pos[1];
  s.run(30);
  check(s.at("BLate").pos[1] == held, "a disabled dynamic object stops falling");
  ed.setActiveByName("BLate", true);
  s.run(30);
  check(s.at("BLate").pos[1] < held - 0.5f, "enabled again, it falls from where it was");
  w.remove<PhysicsComp>(ed.findByName("BLate"));
  const float free = s.at("BLate").pos[1];
  s.run(10);
  check(s.at("BLate").pos[1] == free, "removing the Physics component during Play takes the body away");
  ed.stopPlay();
}

inline void checkBodyCopies(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  tool::World& w = ed.scene.world();
  (void)s.solid("CFloor", 0, 0.f, 0.f, 0.f, 20.f, 1.f, 20.f);
  const tool::Entity mold = s.solid("CMold", 1, 0.f, 30.f, 0.f);
  (void)s.joint(mold, "", 0);
  w.add<Inactive>(mold, Inactive{});
  const tool::Entity flat = ed.make("CFlat");
  { RigidBody2DComp r; r.mass = 1.f; w.add<RigidBody2DComp>(flat, r); }
  w.add<Inactive>(flat, Inactive{});
  ed.startPlay();
  const float at[3] = {2.f, 6.f, 0.f}, at2[3] = {5.f, 6.f, 0.f};
  const tool::Entity copy = ed.spawnCopy("CMold", "CCopy", at);
  (void)ed.spawnCopy("CFlat", "CFlat2", at2);
  check(!w.has<Inactive>(copy) && w.has<Inactive>(ed.findByName("CMold")), "the copy of a disabled mold is born enabled");
  s.run(1);
  check(ed.play.resolveBody(copy) >= 0 && ed.play.links.joints.size() == 1, "a copy made during Play gets its body and its joint");
  s.run(60);
  check(std::fabs(s.at("CCopy").pos[1] - 6.f) < 0.05f, "the joint of the copy holds it");
  check(s.at("CFlat2").pos[1] < 3.f, "a copy with a 2D body falls");
  w.remove<JointComp>(copy);
  (void)ed.play.world.RemoveJoint(ed.play.links.joints[0].id);
  ed.play.links.joints.clear();
  s.run(180);
  check(std::fabs(s.at("CCopy").pos[1] - 1.f) < 0.05f, "without the joint the copy lands on the floor");
  ed.stopPlay();
}

// Regressao BUG-041/042/043: copia no Play nasce com corpo na mesma hora e voxel redimensionado/clonado atualiza a BVH4.
inline void checkVoxelScaleAndImmediateClone(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  const tool::Entity mold = s.solid("VCloneMold", 1, 0.f, 40.f, 0.f);
  ed.scene.world().add<Inactive>(mold, Inactive{});
  const tool::Entity vox = ed.make("VScaleVox");
  { VoxelChunk c; c.blocks[VoxelChunk::index(0, 0, 0)] = 1; ed.scene.world().add<VoxelChunk>(vox, c); }
  ed.scene.world().get<Transform>(vox)->pos[1] = 20.f;
  ed.startPlay();
  const float at[3] = {50.f, 6.f, 0.f};
  const tool::Entity copy = ed.spawnCopy("VCloneMold", "VCloneNow", at);
  check(ed.play.resolveBody(copy) >= 0 && ed.play.world.Raycast({50.f, 10.f, 0.f}, {0.f, -1.f, 0.f}, 10.f).hit,
        "BUG-042: spawnCopy during Play creates the physics body immediately");
  Transform* vt = ed.scene.world().get<Transform>(vox);
  vt->scale[0] = vt->scale[1] = vt->scale[2] = 4.f;
  resizeBody(ed, vox);
  const float cell = VoxelChunk{}.cell;
  check(ed.play.world.Raycast({3.5f * cell, 30.f, 0.5f * cell}, {0.f, -1.f, 0.f}, 20.f).hit,
        "BUG-041: resized VoxelChunk updates the physics BVH immediately");
  ed.stopPlay();
}

inline void checkBodySizeAndVoxels(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  (void)s.solid("SFloor", 0, 0.f, 0.f, 0.f, 40.f, 1.f, 40.f);
  (void)s.solid("SBox", 1, 0.f, 1.f, 0.f);
  const tool::Entity vox = ed.make("SVox");
  { VoxelChunk c; for (int x = 0; x < kChunkSize; ++x) for (int z = 0; z < kChunkSize; ++z) c.blocks[VoxelChunk::index(x, 0, z)] = 1; ed.scene.world().add<VoxelChunk>(vox, c); }
  ed.scene.world().get<Transform>(vox)->pos[1] = 60.f;
  ed.startPlay();
  s.run(60);
  const tool::Entity box = ed.findByName("SBox");
  { Transform* t = ed.scene.world().get<Transform>(box); t->scale[0] = t->scale[1] = t->scale[2] = 3.f; }
  resizeBody(ed, box);
  s.run(240);
  check(std::fabs(s.at("SBox").pos[1] - 2.f) < 0.1f, "a body scaled to 3 rests with its new size");
  const tool::Entity v = ed.findByName("SVox");
  Transform* t = ed.scene.world().get<Transform>(v);
  const float to[3] = {t->pos[0] + 100.f, t->pos[1], t->pos[2]};
  moveBody(ed.play, v, t->pos, t->rot, to, t->rot);
  const float mid = 0.5f * static_cast<float>(kChunkSize) * VoxelChunk{}.cell + 0.01f;
  const auto hit = [&](float x) { return ed.play.world.Raycast({x + mid, 80.f, mid}, {0.f, -1.f, 0.f}, 50.f).hit; };
  s.run(2);
  check(hit(100.f) && !hit(0.f), "voxel blocks follow the movement given by a script");
  ed.stopPlay();
  checkVoxelScaleAndImmediateClone(s, check);
}

// Animator + Rig em objeto Inactive ativado/desativado (BUG-307), limpeza de vars no Stop (BUG-309) e TOOL-W173 unico (BUG-310).
inline void checkPlayAnimAndVars(PhysicsLinkScene s, const SelfTestCheck& check) {
  namespace A = tool::anim;
  Editor& ed = s.ed;
  tool::World& w = ed.scene.world();
  A::Graph g;
  A::Clip cl; cl.name = "mv"; A::Track tr; tr.prop = g.propIndex("pos.x");
  tr.keys = {{0.f, 0.f, A::Interp::Linear}, {1.f, 10.f, A::Interp::Linear}};
  cl.tracks.push_back(tr); cl.updateLength(); g.clips.push_back(cl); g.states.push_back({"S", 0, -1, 1.f});
  A::Rig rg;
  rg.skeleton.bones = {{"base", -1, {}}, {"top", 0, {}}};
  rg.skeleton.bones[0].bind.pos[1] = -0.5f; rg.skeleton.bones[1].bind.pos[1] = 0.5f;
  rg.skeleton.bake();
  for (const auto& p : ed.cube.pos) { A::VertexSkin v; v.bone[0] = p.y > 0.f ? 1 : 0; v.w[0] = 1.f; rg.skin.push_back(v); }
  const std::string relAnim = "Assets/inact_bug307.toolanim", relRig = "Assets/inact_bug307.toolrig";
  ed.project.ensure();
  writeTextFile(ed.project.resolve(relAnim), A::toText(g));
  writeTextFile(ed.project.resolve(relRig), A::toText(rg));

  const tool::Entity hero = ed.makeMesh("InactHero", 0, 0.f, 0.f, 0.f);
  { AnimatorComp ac; ser::copyStr(ac.graph, sizeof ac.graph, relAnim);
    AnimParam bp; ser::copyStr(bp.name, sizeof bp.name, "bone:1.rz"); bp.value = 90.f; ac.params.push_back(bp);
    w.add<AnimatorComp>(hero, ac);
    RigComp rc; ser::copyStr(rc.rig, sizeof rc.rig, relRig); w.add<RigComp>(hero, rc);
    w.add<Inactive>(hero, Inactive{}); }
  for (const char* nm : {"BadAnimA", "BadAnimB"}) {
    const tool::Entity b = ed.makeMesh(nm, 0, 0.f, 0.f, 0.f);
    AnimatorComp ac; ser::copyStr(ac.graph, sizeof ac.graph, "Assets/missing_bug310.toolanim");
    w.add<AnimatorComp>(b, ac);
  }

  const std::size_t w0 = tool::debug().count(tool::Severity::Warning);
  ed.startPlay();
  check(tool::debug().count(tool::Severity::Warning) == w0 + 1 && !tool::debug().history().empty() &&
            tool::debug().history().back().code == "TOOL-W173",
        "unreadable Animator reports TOOL-W173 once per Play even across multiple objects");
  auto rigShift = [&] {
    const tool::Entity h = ed.findByName("InactHero");
    const MeshRenderer* mr = w.alive(h) ? w.get<MeshRenderer>(h) : nullptr;
    const tool::Mesh* sk = mr ? ed.meshOf(*mr) : nullptr;
    float mx = 0.f;
    if (sk && sk->pos.size() == ed.cube.pos.size())
      for (std::size_t i = 0; i < sk->pos.size(); ++i) mx = std::max(mx, std::fabs(sk->pos[i].x - ed.cube.pos[i].x));
    return mx;
  };
  for (int i = 0; i < 15; ++i) ed.tick(1.0 / 60.0);
  check(std::fabs(s.at("InactHero").pos[0]) < 1e-4f && rigShift() < 1e-4f,
        "an Inactive object does not advance Animator or deform Rig");
  ed.setActiveByName("InactHero", true);
  for (int i = 0; i < 15; ++i) ed.tick(1.0 / 60.0);
  const float xOn = s.at("InactHero").pos[0], shiftOn = rigShift();
  check(xOn > 1.5f && shiftOn > 0.1f, "enabling an Inactive object during Play starts its Animator and Rig");
  ed.setActiveByName("InactHero", false);
  w.get<AnimatorComp>(ed.findByName("InactHero"))->params[0].value = 0.f;
  for (int i = 0; i < 15; ++i) ed.tick(1.0 / 60.0);
  check(std::fabs(s.at("InactHero").pos[0] - xOn) < 1e-4f && std::fabs(rigShift() - shiftOn) < 1e-4f,
        "disabling the object during Play freezes both Animator and Rig");

  ed.vars["runtime_only_score"] = 77.f;
  ed.stopPlay();
  check(ed.vars.empty(), "Stop clears runtime game variables (ed.vars)");
  std::error_code ec;
  fs::remove(ed.project.resolve(relAnim), ec);
  fs::remove(ed.project.resolve(relRig), ec);
}

// Duas cameras Principais a 200 m com simRadius = 50 m e Move relativo a camera por jogador (A2).
inline void checkMultiCameraPlay(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  tool::World& w = ed.scene.world();
  const InputMap keepMap = ed.inputMap;
  ed.inputMap = InputMap::defaults();
  ed.inputMap.schemes.push_back(ed.inputMap.schemes[0]);
  ed.inputMap.schemes[1].pad = 1;
  ed.sceneInfo.physics.simRadius = 50.f;

  const tool::Entity cam1 = ed.makeCamera(true);
  { Transform* t = w.get<Transform>(cam1); t->pos[0] = t->pos[1] = t->pos[2] = 0.f; t->rot[0] = t->rot[1] = t->rot[2] = 0.f; }
  const tool::Entity cam2 = ed.makeCamera(true);
  { Transform* t = w.get<Transform>(cam2); t->pos[0] = 200.f; t->pos[1] = t->pos[2] = 0.f; t->rot[0] = t->rot[2] = 0.f; t->rot[1] = 90.f; }

  (void)s.solid("NearCam1", 1, 2.f, 5.f, 0.f);
  (void)s.solid("NearCam2", 1, 202.f, 5.f, 0.f);
  (void)s.solid("FarBothCams", 1, 100.f, 5.f, 0.f);

  auto makeMover = [&](const char* name, float x, int player) {
    const tool::Entity e = ed.makeMesh(name, 0, x, 0.f, 0.f);
    ToolsComp tc; tc.count = 1;
    ToolItem& it = tc.items[0];
    it.kind = static_cast<int>(ToolKind::Move); it.mode = 1; it.player = player; it.a = 6.f;
    ser::copyStr(it.action, sizeof it.action, "moveX");
    ser::copyStr(it.target, sizeof it.target, "moveY");
    w.add<ToolsComp>(e, tc);
  };
  makeMover("MoveP1", 0.f, 1);
  makeMover("MoveP2", 200.f, 2);

  ed.rawInput = tool::RawInput{};
  ed.rawInput.pads[0].connected = true; ed.rawInput.pads[0].axes[1] = -1.f;
  ed.rawInput.pads[1].connected = true; ed.rawInput.pads[1].axes[1] = -1.f;
  ed.startPlay();
  s.run(45);
  check(s.at("NearCam1").pos[1] < 3.f && s.at("NearCam2").pos[1] < 3.f && std::fabs(s.at("FarBothCams").pos[1] - 5.f) < 1e-4f,
        "simulation radius simulates bodies near either Principal camera and culls distant ones");
  check(s.at("MoveP1").pos[2] < -1.f && std::fabs(s.at("MoveP1").pos[0]) < 1e-3f &&
            s.at("MoveP2").pos[0] < 199.f && std::fabs(s.at("MoveP2").pos[2]) < 1e-3f,
        "camera-relative Move uses each player's Principal camera");
  ed.stopPlay();
  ed.rawInput = tool::RawInput{};
  ed.inputMap = keepMap;
  ed.applyInputMap();
}

// Regressao Processo 038 (Bug B): AnimatorComp::enabled e RigComp::enabled desligados/religados no Play (sem Inactive).
inline void checkAnimAndRigEnabledInPlay(PhysicsLinkScene s, const SelfTestCheck& check) {
  namespace A = tool::anim;
  Editor& ed = s.ed;
  tool::World& w = ed.scene.world();
  A::Graph g;
  A::Clip cl; cl.name = "mv"; A::Track tr; tr.prop = g.propIndex("pos.x");
  tr.keys = {{0.f, 0.f, A::Interp::Linear}, {1.f, 10.f, A::Interp::Linear}};
  cl.tracks.push_back(tr); cl.updateLength(); g.clips.push_back(cl); g.states.push_back({"S", 0, -1, 1.f});
  A::Rig rg;
  rg.skeleton.bones = {{"base", -1, {}}, {"top", 0, {}}};
  rg.skeleton.bones[0].bind.pos[1] = -0.5f; rg.skeleton.bones[1].bind.pos[1] = 0.5f;
  rg.skeleton.bake();
  for (const auto& p : ed.cube.pos) { A::VertexSkin v; v.bone[0] = p.y > 0.f ? 1 : 0; v.w[0] = 1.f; rg.skin.push_back(v); }
  const std::string relAnim = "Assets/en_bug038.toolanim", relRig = "Assets/en_bug038.toolrig";
  ed.project.ensure();
  writeTextFile(ed.project.resolve(relAnim), A::toText(g));
  writeTextFile(ed.project.resolve(relRig), A::toText(rg));

  const tool::Entity hero = ed.makeMesh("EnHero", 0, 0.f, 0.f, 0.f);
  { AnimatorComp ac; ser::copyStr(ac.graph, sizeof ac.graph, relAnim);
    AnimParam bp; ser::copyStr(bp.name, sizeof bp.name, "bone:1.rz"); bp.value = 90.f; ac.params.push_back(bp);
    w.add<AnimatorComp>(hero, ac);
    RigComp rc; ser::copyStr(rc.rig, sizeof rc.rig, relRig); w.add<RigComp>(hero, rc); }

  auto rigShift = [&] {
    const MeshRenderer* mr = w.alive(hero) ? w.get<MeshRenderer>(hero) : nullptr;
    const tool::Mesh* sk = mr ? ed.meshOf(*mr) : nullptr;
    float mx = 0.f;
    if (sk && sk->pos.size() == ed.cube.pos.size())
      for (std::size_t i = 0; i < sk->pos.size(); ++i) mx = std::max(mx, std::fabs(sk->pos[i].x - ed.cube.pos[i].x));
    return mx;
  };
  ed.startPlay();
  for (int i = 0; i < 15; ++i) ed.tick(1.0 / 60.0);
  const float x1 = s.at("EnHero").pos[0], shift1 = rigShift();
  check(x1 > 1.5f && shift1 > 0.1f, "enabled Animator and Rig advance and deform during Play");

  w.get<AnimatorComp>(hero)->enabled = false;
  w.get<RigComp>(hero)->enabled = false;
  w.get<AnimatorComp>(hero)->params[0].value = 0.f;
  for (int i = 0; i < 15; ++i) ed.tick(1.0 / 60.0);
  check(!w.has<Inactive>(hero) && std::fabs(s.at("EnHero").pos[0] - x1) < 1e-4f && std::fabs(rigShift() - shift1) < 1e-4f,
        "AnimatorComp::enabled=false and RigComp::enabled=false freeze during Play without Inactive");

  w.get<AnimatorComp>(hero)->enabled = true;
  w.get<RigComp>(hero)->enabled = true;
  for (int i = 0; i < 15; ++i) ed.tick(1.0 / 60.0);
  check(s.at("EnHero").pos[0] > x1 + 1.0f && rigShift() < 1e-4f,
        "re-enabling AnimatorComp and RigComp resumes animation and rig skinning in Play");

  ed.stopPlay();
  std::error_code ec;
  fs::remove(ed.project.resolve(relAnim), ec);
  fs::remove(ed.project.resolve(relRig), ec);
}

}  // namespace editor
