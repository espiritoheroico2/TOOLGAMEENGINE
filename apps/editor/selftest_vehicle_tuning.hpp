// Autoteste do helicoptero, do Vehicle Controller e dos dois componentes Advanced: do componente ate o movimento na cena.
#pragma once
#include "selftest_physics_vehicle.hpp"

namespace editor {

inline const Newtoon::Vehicle* playVehicle(Editor& ed) {
  return ed.play.links.vehicles.size() == 1 ? ed.play.world.GetVehicle(ed.play.links.vehicles[0].id) : nullptr;
}

inline void checkHelicopterInPlay(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  auto& keys = ed.rawInput.keys;
  (void)s.solid("HGround", 0, 0.f, -0.5f, 0.f, 600.f, 1.f, 600.f);
  const tool::Entity heli = makeVehicle(s, 6, "Heli", 0.f);
  check(physicsLinkProblem(ed, heli).empty(), "the helicopter needs no wheels");
  const float rest = s.at("Heli").pos[1];
  ed.startPlay();
  s.run(120);
  check(std::fabs(s.at("Heli").pos[1] - rest) < 0.05f && vehicleUp(ed, "Heli") > 0.99f, "a landed helicopter stays on the ground");
  keys[vehicle_key::kJump] = true;                               // espaco = sobe
  s.run(420);
  keys[vehicle_key::kJump] = false;
  s.run(120);
  const Transform high = s.at("Heli");
  check(high.pos[1] > rest + 8.f, "Space makes the helicopter climb");
  s.run(180);
  const Transform still = s.at("Heli");
  check(linkDistance(still, high) < 0.6f && vehicleUp(ed, "Heli") > 0.99f, "with no key pressed the helicopter hovers in place");
  keys[vehicle_key::kW] = true;
  s.run(240);
  check(s.at("Heli").pos[2] < still.pos[2] - 20.f && std::fabs(s.at("Heli").pos[1] - still.pos[1]) < 3.f, "W moves the helicopter forward without losing height");
  keys[vehicle_key::kW] = false;
  s.run(360);
  check(std::fabs(vehicleSpeed(ed, "Heli")) < 1.f, "releasing W stops the helicopter");
  const float x0 = s.at("Heli").pos[0];
  keys[vehicle_key::kD] = true;
  s.run(60);
  keys[vehicle_key::kD] = false;
  s.run(30);
  keys[vehicle_key::kW] = true;
  s.run(150);
  keys[vehicle_key::kW] = false;
  check(s.at("Heli").pos[0] > x0 + 5.f, "D turns the nose to the right");
  s.run(360);
  keys[vehicle_key::kFire] = true;                               // tiro = desce
  float fastest = 0.f;
  for (int i = 0; i < 1800 && s.at("Heli").pos[1] > rest + 0.1f; ++i) {
    const float before = s.at("Heli").pos[1];
    s.run(1);
    fastest = std::max(fastest, (before - s.at("Heli").pos[1]) * 60.f);
  }
  s.run(60);
  keys[vehicle_key::kFire] = false;
  check(std::fabs(s.at("Heli").pos[1] - rest) < 0.1f && vehicleUp(ed, "Heli") > 0.98f, "the fire key lands the helicopter on its skids");
  check(fastest < 8.f, "the descent is not a fall");
  check(flyVehicle(ed, ed.findByName("Heli"), 1.f, 0.f, 0.f, 0.f), "a script can fly the helicopter");
  s.run(420);
  check(s.at("Heli").pos[1] > rest + 5.f, "the helicopter climbs with the script command");
  ed.stopPlay();
}

inline void checkVehicleControllerInPlay(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  auto& keys = ed.rawInput.keys;
  (void)s.solid("VGround", 0, 0.f, -0.5f, 0.f, 800.f, 1.f, 800.f);
  const tool::Entity car = makeVehicle(s, 0, "VCar", 0.f);
  VehicleControllerComp tune;
  tune.topSpeed = 10.f; tune.steerTime = 0.5f;
  std::snprintf(tune.speedVar, sizeof tune.speedVar, "kmh");
  ed.scene.world().add<VehicleControllerComp>(car, tune);
  check(physicsLinkProblem(ed, car).empty(), "a car with Vehicle Controller has nothing to fix");
  ed.startPlay();
  s.run(60);
  keys[vehicle_key::kD] = true;
  s.run(6);
  const float early = playVehicle(ed) ? std::fabs(playVehicle(ed)->wheels[0].steerAngle) : 0.f;
  s.run(60);
  const float full = playVehicle(ed) ? std::fabs(playVehicle(ed)->wheels[0].steerAngle) : 0.f;
  keys[vehicle_key::kD] = false;
  check(early > 0.f && early < 0.4f * full, "the steering takes the time typed in Vehicle Controller");
  s.run(60);
  keys[vehicle_key::kW] = true;
  s.run(600);
  const float speed = vehicleSpeed(ed, "VCar");
  check(speed > 8.f && speed < 11.f, "Top speed limits the car");
  check(std::fabs(ed.vars["kmh"] - speed * 3.6f) < 2.f, "the speed counter fills the game variable in km/h");
  ed.scene.world().get<VehicleControllerComp>(ed.findByName("VCar"))->topSpeed = 20.f;
  s.run(600);
  check(vehicleSpeed(ed, "VCar") > 15.f, "a value changed during Play works right away");
  keys[vehicle_key::kW] = false;
  ed.stopPlay();
}

inline void checkVehicleAdvancedInPlay(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  auto& keys = ed.rawInput.keys;
  (void)s.solid("XGround", 0, 0.f, -0.5f, 0.f, 800.f, 1.f, 800.f);
  const tool::Entity car = makeVehicle(s, 1, "XCar", 0.f);
  ed.scene.world().add<VehicleEngineAdvancedComp>(car, VehicleEngineAdvancedComp{});
  VehicleControllerAdvancedComp expert;
  expert.manualGears = true;
  std::snprintf(expert.gearUp, sizeof expert.gearUp, "fire");
  std::snprintf(expert.handbrake, sizeof expert.handbrake, "jump");
  ed.scene.world().add<VehicleControllerAdvancedComp>(car, expert);
  std::snprintf(ed.scene.world().get<VehicleEngineComp>(car)->brakeAction, sizeof(VehicleEngineComp::brakeAction), "%s", "");
  ed.startPlay();
  s.run(60);
  check(playVehicle(ed) && playVehicle(ed)->drivetrain.enabled && playVehicle(ed)->engine.manual, "the Advanced components turn the realistic drivetrain on");
  keys[vehicle_key::kW] = true;
  s.run(240);
  VehicleState state;
  check(vehicleState(ed, ed.findByName("XCar"), state) && state.gear == 1, "with manual gears the car stays in first gear");
  keys[vehicle_key::kFire] = true;
  s.run(30);
  keys[vehicle_key::kFire] = false;
  s.run(30);
  check(vehicleState(ed, ed.findByName("XCar"), state) && state.gear == 2, "one press goes up one gear only");
  s.run(120);
  keys[vehicle_key::kW] = false;
  keys[vehicle_key::kJump] = true;
  s.run(20);
  const Newtoon::Vehicle* o = playVehicle(ed);
  float front = 0.f, rear = 1e9f;
  if (o) for (const Newtoon::WheelCollider& w : o->wheels) (w.steers ? front : rear) = std::fabs(w.spinSpeed);
  check(front > 10.f && rear < 1.f, "the handbrake locks only the rear wheels");
  keys[vehicle_key::kJump] = false;
  ed.stopPlay();

  // Helicoptero sem piloto automatico: a alavanca fica onde foi deixada e nada segura a altura.
  clearScene(ed.scene, true);
  (void)s.solid("XGround2", 0, 0.f, -0.5f, 0.f, 600.f, 1.f, 600.f);
  ed.scene.world().add<VehicleControllerAdvancedComp>(makeVehicle(s, 6, "XHeli", 0.f), VehicleControllerAdvancedComp{});
  ed.startPlay();
  check(playVehicle(ed) && !playVehicle(ed)->rotor.hold, "real flight turns the autopilot off");
  keys[vehicle_key::kJump] = true;
  s.run(300);
  keys[vehicle_key::kJump] = false;
  s.run(60);
  const float y = s.at("XHeli").pos[1];
  s.run(120);
  check(ed.play.links.vehicles.size() == 1 && ed.play.links.vehicles[0].lever == 1.f && s.at("XHeli").pos[1] > y + 2.f, "in real flight the lever keeps its place and the helicopter keeps climbing");
  ed.stopPlay();
}

template <class C>
void checkTuningFile(Editor& ed, tool::Entity e, const SelfTestCheck& check, const char* name) {
  tool::World& w = ed.scene.world();
  C c;
  for (const auto& f : tuneFields<C>()) c.*f.value = f.lo + 0.25f * (f.hi - f.lo);
  if constexpr (std::is_same_v<C, VehicleControllerComp>) { c.speedUnit = 2; std::snprintf(c.speedVar, sizeof c.speedVar, "v"); }
  else if constexpr (std::is_same_v<C, VehicleEngineAdvancedComp>) c.differential = 2;
  else {
    c.manualGears = true; c.realFlight = false;
    for (const AdvancedControl& k : kAdvancedControls) std::snprintf(c.*k.name, sizeof(c.*k.name), "%s", k.key);
  }
  w.add<C>(e, c);
  const tool::Entity copy = loadEntity(ed.scene, saveEntity(ed.scene, e)), twin = ed.duplicate(e, true);
  for (const tool::Entity other : {copy, twin}) {
    const C* o = w.get<C>(other);
    bool same = o != nullptr;
    if (o) for (const auto& f : tuneFields<C>()) same = same && o->*f.value == c.*f.value;
    check(same && saveTuning(*o).dump() == saveTuning(c).dump(), (std::string(name) + ": every value survives saving, opening and Duplicate").c_str());
  }
  // Cada preset e reconhecido pela lista do Inspector.
  bool found = true;
  const auto& list = tunePresets(c);
  for (std::size_t i = 0; i < list.size(); ++i) { applyTunePreset(c, list[i].values); found = found && matchingTunePreset(c) == static_cast<int>(i); }
  check(found, (std::string(name) + ": the list shows the preset that was picked").c_str());
}

inline void checkVehicleTuningFiles(PhysicsLinkScene s, const SelfTestCheck& check) {
  const tool::Entity e = s.solid("TuneAll", 1, 0.f, 0.f, 0.f);
  s.ed.scene.world().add<VehicleControllerComp>(e, VehicleControllerComp{});
  check(!physicsLinkProblem(s.ed, e).empty(), "Vehicle Controller without Vehicle Engine explains what is missing");
  checkTuningFile<VehicleControllerComp>(s.ed, e, check, "Vehicle Controller");
  checkTuningFile<VehicleEngineAdvancedComp>(s.ed, e, check, "Vehicle Engine Advanced");
  checkTuningFile<VehicleControllerAdvancedComp>(s.ed, e, check, "Vehicle Controller Advanced");
}

}  // namespace editor
