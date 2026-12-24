// Autoteste do Vehicle Engine no Play: carro, moto, barco e aviao pelas teclas do Input Map padrao.
#pragma once
#include "physics_links.hpp"
#include "selftest_context.hpp"
#include "selftest_physics_scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace editor {

// Teclas do Input Map padrao (scancodes).
namespace vehicle_key {
constexpr int kW = 26, kS = 22, kD = 7, kJump = 44, kFire = 224;
}

// Um objeto com o preset aplicado (tamanho de um veiculo daquele tipo, apoiado no chao em y = 0) e as rodas do botao.
inline tool::Entity makeVehicle(PhysicsLinkScene s, int preset, const char* name, float x, float z = 0.f) {
  static constexpr float kSize[7][3] = {{1.8f, 0.8f, 4.f}, {1.9f, 0.7f, 4.4f}, {2.5f, 1.5f, 7.f}, {0.5f, 0.7f, 2.f}, {2.f, 1.f, 5.f}, {1.2f, 1.2f, 7.f}, {1.6f, 1.6f, 5.f}};
  static constexpr float kWheel[7] = {0.09f, 0.09f, 0.09f, 0.15f, 0.f, 0.03f, 0.f};   // raio das rodas do botao / comprimento
  const float* size = kSize[preset];
  const VehiclePreset& p = vehiclePresets()[static_cast<size_t>(preset)];
  const tool::Entity e = s.solid(name, 1, x, 0.5f * size[1] + kWheel[preset] * size[2], z, size[0], size[1], size[2], p.mass);
  VehicleEngineComp c;
  applyVehiclePreset(c, p);
  s.ed.scene.world().add<VehicleEngineComp>(e, c);
  addVehicleWheels(s.ed, e);
  return e;
}

inline float vehicleUp(Editor& ed, const char* name) {   // Y do eixo de cima, sem a escala
  const tool::Vec4 up = ed.worldMat(ed.findByName(name)).mul({0.f, 1.f, 0.f, 0.f});
  return up.y / std::max(1e-6f, std::hypot(up.x, up.y, up.z));
}

inline float vehicleSpeed(Editor& ed, const char* name) {
  VehicleState state;
  return vehicleState(ed, ed.findByName(name), state) ? state.speed : -1000.f;
}

inline void checkVehicleInPlay(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  tool::World& w = ed.scene.world();
  (void)s.solid("CGround", 0, 0.f, -0.5f, 0.f, 400.f, 1.f, 400.f);
  const tool::Entity car = s.solid("Car", 1, 0.f, 0.76f, 0.f, 1.8f, 0.8f, 4.f, 1200.f);
  w.add<VehicleEngineComp>(car, VehicleEngineComp{});
  addVehicleWheels(ed, car);
  int steering = 0, wheels = 0;
  w.each<WheelComp>([&](tool::Entity e, WheelComp& c) { ++wheels; steering += c.steers; check(ed.parentOf(e) == car, "a wheel made by the button is a child of the car"); });
  check(wheels == 4 && steering == 2, "the button makes four wheels and only the front ones steer");
  const Transform wheel0 = s.at("Wheel FL");
  ed.startPlay();
  check(ed.play.links.vehicles.size() == 1, "the car enters the physics world");
  s.run(90);
  const Transform rest = s.at("Car");
  check(std::fabs(rest.pos[1] - 0.76f) < 0.04f && std::hypot(rest.pos[0], rest.pos[2]) < 0.05f, "a parked car stays where it was placed");
  check(std::fabs(s.at("Wheel FL").pos[1] - 0.36f) < 0.05f, "wheels stay on the ground");
  ed.rawInput.keys[vehicle_key::kW] = true;                      // W = acelera (moveY do Input Map padrao)
  s.run(120);
  const Transform fast = s.at("Car");
  check(fast.pos[2] < rest.pos[2] - 5.f && std::fabs(fast.pos[0]) < 0.3f, "W drives the car forward (-Z) in a straight line");
  VehicleState state;
  check(vehicleState(ed, ed.findByName("Car"), state) && state.speed > 5.f && state.rpm > 800.f && state.gear >= 1, "a script can read speed, rpm and gear");
  ed.rawInput.keys[vehicle_key::kD] = true;                      // D = direita
  float upright = 1.f;   // Y do eixo de cima do carro: independe da ordem dos angulos
  for (int i = 0; i < 180; ++i) {
    s.run(1);
    const tool::Vec4 up = ed.worldMat(ed.findByName("Car")).mul({0.f, 1.f / 0.8f, 0.f, 0.f});
    upright = std::min(upright, up.y);
  }
  check(upright > 0.95f, "a tight turn at speed does not roll the car over");
  check(s.at("Car").pos[0] > fast.pos[0] + 0.5f, "D turns the car to the right");
  ed.rawInput.keys[vehicle_key::kW] = ed.rawInput.keys[vehicle_key::kD] = false;
  ed.rawInput.keys[vehicle_key::kJump] = true;                   // espaco = freio
  s.run(180);
  const Transform a = s.at("Car");
  s.run(30);
  check(linkDistance(a, s.at("Car")) < 0.05f, "Space brakes the car to a stop");
  ed.rawInput.keys[vehicle_key::kJump] = false;
  check(!flyVehicle(ed, ed.findByName("Car"), 1.f, 0.f, 0.f, 0.f), "a car does not take flight commands");
  check(driveVehicle(ed, ed.findByName("Car"), 1.f, 0.f, 0.f), "a script can drive the car");
  s.run(60);
  check(linkDistance(a, s.at("Car")) > 1.f, "the car moves with the script command");
  ed.destroy(ed.findByName("Car"));
  s.run(2);
  check(!w.alive(ed.findByName("Wheel FL")) && ed.play.links.vehicles.empty(), "destroying the car also removes its wheels");
  ed.stopPlay();
  const Transform back = s.at("Wheel FL");
  check(linkDistance(back, wheel0) < 1e-4f && ed.parentOf(ed.findByName("Wheel FL")) == ed.findByName("Car"), "Stop puts the wheels back in the car");
}

// Os sete presets montam sem aviso, e o peso e o motor de cada um aparecem na aceleracao.
inline void checkVehiclePresetsInPlay(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  (void)s.solid("PGround", 0, 50.f, -0.5f, 0.f, 400.f, 1.f, 800.f);
  static constexpr const char* kNames[7] = {"PFamily", "PSport", "PTruck", "PMoto", "PBoat", "PPlane", "PHeli"};
  tool::Entity all[7];
  for (int i = 0; i < 7; ++i) all[i] = makeVehicle(s, i, kNames[i], 20.f * static_cast<float>(i));
  for (int i = 0; i < 7; ++i)
    check(physicsLinkProblem(ed, all[i]).empty(), (std::string(kNames[i]) + ": the Inspector has nothing to fix").c_str());
  const std::size_t h0 = tool::debug().history().size();
  ed.startPlay();
  bool warned = false;
  const auto hist = tool::debug().history();
  for (std::size_t i = h0; i < hist.size(); ++i) warned |= hist[i].code == "TOOL-W170";
  check(!warned && ed.play.links.vehicles.size() == 7, "the seven presets enter the physics world without a warning");
  s.run(60);
  ed.rawInput.keys[vehicle_key::kW] = true;
  s.run(300);
  ed.rawInput.keys[vehicle_key::kW] = false;
  check(vehicleSpeed(ed, "PTruck") > 5.f && vehicleSpeed(ed, "PTruck") < 0.7f * vehicleSpeed(ed, "PSport"),
        "the truck accelerates slower than the sports car");
  ed.stopPlay();
}

inline void checkBoatInPlay(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  const tool::Entity boat = makeVehicle(s, 4, "Boat", 0.f);
  ed.scene.world().get<Transform>(boat)->pos[1] = 0.2f;         // agua em y = 0 e nenhum chao
  ed.startPlay();
  s.run(180);
  check(std::fabs(s.at("Boat").pos[1] - 0.385f) < 0.05f, "the boat floats at the height of its weight");
  ed.rawInput.keys[vehicle_key::kW] = true;
  s.run(300);
  ed.rawInput.keys[vehicle_key::kW] = false;
  const Transform t = s.at("Boat");
  check(t.pos[2] < -20.f && vehicleSpeed(ed, "Boat") > 8.f, "W moves the boat forward");
  check(t.pos[1] > 0.2f && t.pos[1] < 0.6f && vehicleUp(ed, "Boat") > 0.95f, "the moving boat stays on the water");
  ed.stopPlay();
}

inline void checkMotorcycleInPlay(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  (void)s.solid("MGround", 0, 0.f, -0.5f, 0.f, 600.f, 1.f, 600.f);
  (void)makeVehicle(s, 3, "Moto", 0.f);
  ed.startPlay();
  s.run(90);
  check(vehicleUp(ed, "Moto") > 0.99f, "a parked motorcycle stands up");
  ed.rawInput.keys[vehicle_key::kW] = true;
  s.run(180);
  check(s.at("Moto").pos[2] < -20.f && vehicleUp(ed, "Moto") > 0.95f, "the motorcycle stays up while it runs");
  ed.rawInput.keys[vehicle_key::kW] = false;
  ed.rawInput.keys[vehicle_key::kD] = true;
  s.run(60);
  ed.rawInput.keys[vehicle_key::kD] = false;
  check(s.at("Moto").pos[0] > 0.5f && vehicleUp(ed, "Moto") > 0.4f, "the motorcycle turns leaning, without falling");
  s.run(180);
  check(vehicleUp(ed, "Moto") > 0.95f, "after the turn the motorcycle stands up again");
  ed.rawInput.keys[vehicle_key::kW] = true;
  s.run(120);
  ed.rawInput.keys[vehicle_key::kD] = true;
  float lowest = 1.f;
  for (int i = 0; i < 20; ++i) { s.run(9); lowest = std::min(lowest, vehicleUp(ed, "Moto")); }
  ed.rawInput.keys[vehicle_key::kW] = ed.rawInput.keys[vehicle_key::kD] = false;
  check(lowest > 0.6f && vehicleSpeed(ed, "Moto") > 10.f, "a fast motorcycle keeps turning for seconds without falling");
  ed.stopPlay();
}

inline void checkAirplaneInPlay(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  (void)s.solid("AGround", 0, 0.f, -0.5f, -700.f, 100.f, 1.f, 1600.f);
  (void)makeVehicle(s, 5, "Plane", 0.f);
  const float rest = s.at("Plane").pos[1];
  ed.startPlay();
  s.run(60);
  ed.rawInput.keys[vehicle_key::kJump] = true;                   // pular = mais potencia
  s.run(150);
  ed.rawInput.keys[vehicle_key::kJump] = false;
  s.run(1);
  check(ed.play.links.vehicles.size() == 1 && ed.play.links.vehicles[0].lever == 1.f, "the throttle lever stays where it was left");
  for (int i = 0; i < 2400 && s.at("Plane").pos[1] < rest + 3.f; ++i) {
    ed.rawInput.keys[vehicle_key::kS] = vehicleSpeed(ed, "Plane") > 33.f;   // S = puxa o manche
    s.run(1);
  }
  ed.rawInput.keys[vehicle_key::kS] = false;
  check(s.at("Plane").pos[1] >= rest + 3.f, "with full throttle, pulling back takes off");
  ed.stopPlay();

  // No ar: nivelado com potencia total.
  ed.scene.world().get<Transform>(ed.findByName("Plane"))->pos[1] = 200.f;   // o Stop recria os objetos: o handle antigo morreu
  ed.startPlay();
  const int body = ed.play.resolveBody(ed.findByName("Plane"));
  if (body >= 0) ed.play.rb[static_cast<size_t>(body)].velocity = {0.f, 0.f, -50.f};
  check(flyVehicle(ed, ed.findByName("Plane"), 1.f, 0.f, 0.f, 0.f), "a script can fly the airplane");
  s.run(600);
  check(s.at("Plane").pos[1] > 180.f && s.at("Plane").pos[2] < -400.f && vehicleUp(ed, "Plane") > 0.9f, "the airplane stays in the air");
  ed.stopPlay();

  // No chao: a tecla de menos potencia zera a alavanca e freia.
  ed.scene.world().get<Transform>(ed.findByName("Plane"))->pos[1] = rest;
  ed.startPlay();
  ed.rawInput.keys[vehicle_key::kJump] = true;
  s.run(300);
  ed.rawInput.keys[vehicle_key::kJump] = false;
  check(vehicleSpeed(ed, "Plane") > 8.f, "the airplane rolls on the ground");
  ed.rawInput.keys[vehicle_key::kFire] = true;
  s.run(600);
  ed.rawInput.keys[vehicle_key::kFire] = false;
  check(ed.play.links.vehicles.size() == 1 && ed.play.links.vehicles[0].lever == 0.f && std::fabs(vehicleSpeed(ed, "Plane")) < 0.5f,
        "with the lever at zero the same key brakes the wheels");
  ed.stopPlay();
}

// Centro de massa fora do meio: dar Play nao pode deslocar o objeto nem as rodas desenhadas.
inline void checkVehicleCenterOfMassInPlay(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  (void)s.solid("OGround", 0, 0.f, -0.5f, 0.f, 60.f, 1.f, 60.f);
  const tool::Entity car = makeVehicle(s, 0, "OCar", 0.f);
  VehicleEngineComp& c = *ed.scene.world().get<VehicleEngineComp>(car);
  c.centerX = 0.3f; c.centerY = -0.5f; c.centerZ = 0.4f;
  static constexpr const char* kParts[] = {"OCar", "Wheel FL", "Wheel FR", "Wheel RL", "Wheel RR"};
  // No mundo: parada, a roda e filha do carro; no Play ela fica solta.
  const auto world = [&](int i) {
    Transform t;
    decomposeTRS(ed.worldMat(ed.findByName(kParts[i])), t.pos, t.rot, t.scale);
    return t;
  };
  Transform placed[5];
  for (int i = 0; i < 5; ++i) placed[i] = world(i);
  const auto moved = [&] {
    float most = 0.f;
    for (int i = 0; i < 5; ++i) most = std::max(most, linkDistance(placed[i], world(i)));
    return most;
  };
  const auto within = [&](float limit, const char* what) {
    const float d = moved();
    if (d >= limit) std::printf("    moved %.4f m, limit %.4f m\n", d, limit);
    check(d < limit, what);
  };
  ed.startPlay();
  s.run(1);
  within(0.02f, "a moved weight position does not move the car or its wheels on Play");
  s.run(90);
  within(0.06f, "the car with a moved weight position rests where it was placed");
  ed.stopPlay();
  within(1e-4f, "Stop restores the car and its wheels");
}

// A junta presa no chassi tem de juntar os mesmos pontos depois que o centro de massa mudou.
inline void checkVehicleJointInPlay(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  (void)s.solid("TGround", 0, 0.f, -0.5f, 0.f, 60.f, 1.f, 60.f);
  (void)makeVehicle(s, 0, "TCar", 0.f);
  (void)s.joint(s.solid("Trailer", 1, 0.f, 0.76f, 3.5f), "TCar", 0);
  ed.startPlay();
  const Newtoon::Joint* j = ed.play.links.joints.size() == 1 ? ed.play.world.GetJoint(ed.play.links.joints[0].id) : nullptr;
  bool meet = false;
  if (j) {
    const auto at = [&](Newtoon::Entity b, const Newtoon::Vec3& local) { return ed.play.tf[b].position + ed.play.tf[b].rotation.Rotate(local); };
    meet = (at(j->bodyA, j->anchorPointA) - at(j->bodyB, j->anchorPointB)).Magnitude() < 0.01f;
  }
  check(meet, "a joint on the chassis keeps its anchor when the weight position moves");
  ed.stopPlay();
}

}  // namespace editor
