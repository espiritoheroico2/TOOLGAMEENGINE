// Autoteste do editor: juntas, veiculo e ragdoll do componente ate a pose na cena, com a gravidade padrao.
#pragma once
#include "components.hpp"
#include "editor_state.hpp"
#include "inspector_panel.hpp"
#include "selftest_context.hpp"
#include "selftest_physics_bodies.hpp"
#include "selftest_projectile.hpp"
#include "selftest_physics_ragdoll.hpp"
#include "selftest_detail.hpp"
#include "selftest_physics_scene.hpp"
#include "selftest_physics_vehicle.hpp"
#include "selftest_vehicle_tuning.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace editor {

inline void checkJointsInPlay(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  (void)s.solid("JBase", 0, 0.f, 10.f, 0.f);
  // Pendulo: preso por uma ancora 2 m acima do centro (com escala 0.5, ancora local 4).
  { JointComp& j = s.joint(s.solid("JPend", 1, 1.5f, 8.f, 0.f, 0.5f, 0.5f, 0.5f), "", 2); j.anchor[1] = 4.f; }
  // Helice com motor, sem gravidade do lado: gira em torno do Z do objeto a 90 graus/s.
  { const tool::Entity e = s.solid("JFan", 1, 0.f, 10.f, 3.f); JointComp& j = s.joint(e, "JBase", 1); j.motor = true; j.motorTorque = 1000.f; }
  // Vidro: quebra com 5 N e o corpo pesa 9,8 N.
  { JointComp& j = s.joint(s.solid("JWeak", 1, 5.f, 10.f, 0.f), "", 0); j.breakForce = 5.f; }
  (void)s.joint(s.solid("JGlue", 1, 8.f, 10.f, 0.f), "", 0);
  (void)s.joint(s.solid("JLost", 1, 11.f, 10.f, 0.f), "NobodyHere", 1);
  const std::size_t h0 = tool::debug().history().size();
  ed.startPlay();
  check(ed.play.links.joints.size() == 4, "every valid joint of the scene enters the physics world");
  bool warned = false;
  const auto hist = tool::debug().history();
  for (std::size_t i = h0; i < hist.size(); ++i) warned |= hist[i].code == "TOOL-W170";
  check(warned, "a joint that points to a missing object warns (W170)");
  s.run(30);
  const float fan = s.at("JFan").rot[2];
  check(std::fabs(fan - 45.f) < 3.f, "hinge motor turns the object at the speed typed in the Inspector");
  check(setJointMotor(ed, ed.findByName("JFan"), 0.f), "a script can change the motor of a hinge");
  s.run(30);
  check(std::fabs(s.at("JFan").rot[2] - fan) < 3.f, "motor at speed 0 holds the object still");
  Transform pivot; pivot.pos[0] = 1.5f; pivot.pos[1] = 10.f;
  check(std::fabs(linkDistance(s.at("JPend"), pivot) - 2.f) < 0.02f, "ball joint keeps the distance to the anchor");
  check(std::fabs(s.at("JGlue").pos[1] - 10.f) < 0.01f, "fixed joint to the world holds the weight");
  check(s.at("JWeak").pos[1] < 7.f && ed.play.links.joints.size() == 3, "a joint breaks above its force limit and lets go");
  ed.stopPlay();
  check(std::fabs(s.at("JWeak").pos[1] - 10.f) < 1e-4f && ed.play.links.joints.empty(), "Stop restores the joined objects");
}

inline void checkPhysicsLinkFiles(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  tool::World& w = ed.scene.world();
  const tool::Entity e = s.solid("LinkAll", 1, 0.f, 0.f, 0.f);
  JointComp j; std::snprintf(j.target, sizeof j.target, "Other");
  j.type = 2; j.anchor[1] = 0.5f; j.axis[0] = 1.f; j.collide = j.limit = j.motor = true; j.lower = -10.f; j.upper = 20.f; j.swing = 30.f;
  j.motorSpeed = -5.f; j.motorTorque = 7.f; j.breakForce = 8.f; j.breakTorque = 9.f; j.softness = 3.f; j.damping = 0.5f;
  // Cada campo do Vehicle Engine recebe um valor proprio, fora do padrao.
  VehicleEngineComp v; v.kind = 3; v.gearCount = 8; v.playerInput = false; v.player = 2;
  for (const VehicleField& f : kVehicleFields) v.*f.value = f.lo + 0.25f * (f.hi - f.lo);
  for (int g = 0; g < VehicleEngineComp::kMaxGears; ++g) v.gears[g] = 1.f + 0.25f * static_cast<float>(g);
  for (const VehicleControl& c : kVehicleControls) std::snprintf(v.*c.name, sizeof(v.*c.name), "%s", c.key);
  clampVehicle(v);
  WheelComp wh; wh.radius = 0.4f; wh.suspension = 0.2f; wh.stiffness = 3.f; wh.damping = 0.6f; wh.friction = 0.9f; wh.steers = true; wh.drives = false;
  RagdollComp r; r.members.resize(2); std::snprintf(r.members[1].name, sizeof r.members[1].name, "Arm"); std::snprintf(r.members[0].name, sizeof r.members[0].name, "Leg");
  r.startLoose = false; r.onHit = r.hitScenery = true; r.hitForce = 11.f; r.detail = 1; r.mass = 14.f; r.style = 1; r.swing = 12.f; r.twist = 13.f;
  w.add<JointComp>(e, j); w.add<VehicleEngineComp>(e, v); w.add<WheelComp>(e, wh); w.add<RagdollComp>(e, r);
  // Um campo esquecido ao salvar ou ao abrir muda o JSON da segunda volta ou volta ao valor padrao.
  const std::string first = saveEntity(ed.scene, e).dump();
  const tool::Entity copy = loadEntity(ed.scene, saveEntity(ed.scene, e));
  check(saveEntity(ed.scene, copy).dump() == first, "joint, vehicle, wheel and ragdoll survive saving and opening the scene");
  const JointComp& jc = *w.get<JointComp>(copy);
  const VehicleEngineComp& vc = *w.get<VehicleEngineComp>(copy);
  const WheelComp& wc = *w.get<WheelComp>(copy);
  check(std::string(jc.target) == "Other" && jc.type == 2 && jc.collide && jc.limit && jc.motor && jc.motorSpeed == -5.f && jc.breakTorque == 9.f &&
            jc.softness == 3.f && jc.lower == -10.f && jc.axis[0] == 1.f, "the values of the joint come back from the file");
  bool same = vc.kind == 3 && vc.gearCount == 8 && !vc.playerInput && vc.player == 2;
  for (const VehicleField& f : kVehicleFields) same = same && vc.*f.value == v.*f.value;
  for (int g = 0; g < VehicleEngineComp::kMaxGears; ++g) same = same && vc.gears[g] == v.gears[g];
  for (const VehicleControl& c : kVehicleControls) same = same && std::string(vc.*c.name) == c.key;
  check(same && wc.steers && !wc.drives && wc.radius == 0.4f, "the values of the car come back from the file");
  const RagdollComp& rc = *w.get<RagdollComp>(copy);
  check(rc.members.size() == 2 && std::string(rc.members[1].name) == "Arm" && !rc.startLoose && rc.onHit && rc.hitScenery && rc.hitForce == 11.f && rc.detail == 1 &&
            rc.mass == 14.f && rc.twist == 13.f, "the values of the ragdoll come back from the file");
  const tool::Entity twin = ed.duplicate(e, true);
  check(w.has<JointComp>(twin) && w.has<VehicleEngineComp>(twin) && w.has<WheelComp>(twin) && w.has<RagdollComp>(twin), "Duplicate copies the physics links");
}

inline void selfTestPhysicsLinks(SelfTestContext& t) {
  Editor& ed = t.ed;
  const UndoState before = ed.captureState();
  const auto physicsBefore = ed.sceneInfo.physics;
  const bool injectBefore = ed.injectInput;
  const auto fresh = [&] {
    clearScene(ed.scene, true);
    ed.selected = {};
    ed.sceneInfo.physics = {};
    ed.sceneInfo.physics.enabled = true;
    ed.injectInput = true;
  };
  using Part = void (*)(PhysicsLinkScene, const SelfTestCheck&);
  for (const Part part : {Part{checkJointsInPlay}, Part{checkVehicleInPlay}, Part{checkVehiclePresetsInPlay}, Part{checkBoatInPlay}, Part{checkMotorcycleInPlay},
                          Part{checkAirplaneInPlay}, Part{checkHelicopterInPlay}, Part{checkVehicleControllerInPlay}, Part{checkVehicleAdvancedInPlay}, Part{checkVehicleTuningFiles},
                          Part{checkVehicleCenterOfMassInPlay}, Part{checkVehicleJointInPlay}, Part{checkRagdollFalls}, Part{checkRagdollAnimated},
                          Part{checkRagdollAnimator}, Part{checkRagdollHit}, Part{checkRagdollPair}, Part{checkActiveTree}, Part{checkRagdollMover}, Part{checkRagdollPivots}, Part{checkRagdollDetail}, Part{checkDetailLevel}, Part{checkGameSwitches}, Part{checkPhysicsLinkFiles},
                          Part{checkBodyActivation}, Part{checkBodyCopies}, Part{checkBodySizeAndVoxels}, Part{checkPlayAnimAndVars}, Part{checkMultiCameraPlay}, Part{checkAnimAndRigEnabledInPlay}, Part{checkProjectileHits}, Part{checkProjectileLaunch}, Part{checkProjectileFile}}) {
    fresh();
    part(PhysicsLinkScene{ed}, t.check);
  }
  ed.restoreState(before);
  ed.sceneInfo.physics = physicsBefore;
  ed.injectInput = injectBefore;
}

}  // namespace editor
