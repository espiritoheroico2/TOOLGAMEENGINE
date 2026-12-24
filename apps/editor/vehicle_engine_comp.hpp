// vehicle_engine_comp.hpp - componente Vehicle Engine: motor pronto para carro, moto, barco, aviao e helicoptero.
// Cada valor aparece uma vez em kVehicleFields: salvar, abrir, limitar, mostrar no Inspector e testar saem dessa tabela.
#pragma once
#include "scene_json.hpp"
#include "tool/physics/newtoon_vehicle.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace editor {

enum class VehicleKind { Car, Motorcycle, Boat, Airplane, Helicopter };
inline constexpr int kVehicleKinds = 5;

// Fica no chassi (corpo dinamico). A frente e o -Z do objeto; as rodas sao filhos com WheelComp.
struct VehicleEngineComp {
  static constexpr int kMaxGears = 8;
  int kind = 0;                                      // VehicleKind
  float torque = 240.f, torqueRpm = 4200.f;          // N.m e o giro em que ela acontece
  float idleRpm = 850.f, maxRpm = 6500.f;
  int gearCount = 6;
  float gears[kMaxGears] = {3.6f, 2.1f, 1.4f, 1.05f, 0.84f, 0.7f, 0.6f, 0.5f};
  float reverse = 3.4f, finalDrive = 3.7f, shiftTime = 0.25f, engineBrake = 0.15f;
  float braking = 10.f, maxSteer = 32.f, maxSpeed = 70.f;   // m/s2, graus e m/s
  float centerX = 0.f, centerY = -0.2f, centerZ = 0.f;      // centro de massa, em metros a partir do centro do objeto
  float roll = 1.f;                                  // 0 = nao inclina na curva; 1 = a inclinacao real
  float drag = 0.7f, rolling = 0.013f;               // Cd x area (m2) e resistencia dos pneus
  float assist = 1.f;                                // moto em pe e asas niveladas
  float thrust = 4000.f;                             // N da helice, com o veiculo parado
  float water = 0.f, hullDrag = 0.12f, hullSide = 1.1f;     // altura da agua no mundo e arrasto do casco
  float wingArea = 16.f, wingSpan = 10.f, tail = 4.5f, stall = 15.5f, trim = -0.6f;   // m2, m, m, graus e graus
  float lift = 16000.f, rotor = 5.f;                 // helicoptero: N que o rotor aguenta e raio dele em metros
  bool playerInput = true;                           // falso = so scripts dirigem
  int player = 1;
  char throttleAxis[40] = "moveY", steerAxis[40] = "moveX", pitchAxis[40] = "";
  char throttleAction[40] = "", brakeAction[40] = "jump";   // aviao: mais e menos potencia; helicoptero: sobe e desce
};

// Em quais tipos de veiculo o campo vale.
namespace vehicle_use {
constexpr int kCar = 1, kMoto = 2, kBoat = 4, kPlane = 8, kHeli = 16;
constexpr int kRoad = kCar | kMoto, kWheels = kRoad | kPlane, kPropeller = kBoat | kPlane, kGround = kRoad | kBoat, kSteered = kWheels | kBoat, kAll = kSteered | kHeli;
}

enum class VehicleGroup { Engine, Gearbox, Chassis, Water, Air, Steering };   // Steering aparece no Vehicle Controller, se houver

struct VehicleField {
  const char* key;
  float VehicleEngineComp::* value;
  float lo, hi;
  const char* label;
  int decimals, use;
  VehicleGroup group;
};

inline constexpr VehicleField kVehicleFields[] = {
    {"torque", &VehicleEngineComp::torque, 0.f, 1e6f, "Engine torque (N.m)", 1, vehicle_use::kAll, VehicleGroup::Engine},
    {"torqueRpm", &VehicleEngineComp::torqueRpm, 2.f, 49998.f, "Strongest at (rpm)", 0, vehicle_use::kAll, VehicleGroup::Engine},
    {"idleRpm", &VehicleEngineComp::idleRpm, 1.f, 49997.f, "Idle (rpm)", 0, vehicle_use::kAll, VehicleGroup::Engine},
    {"maxRpm", &VehicleEngineComp::maxRpm, 3.f, 50000.f, "Limit (rpm)", 0, vehicle_use::kAll, VehicleGroup::Engine},
    {"engineBrake", &VehicleEngineComp::engineBrake, 0.f, 1.f, "Engine braking", 3, vehicle_use::kRoad, VehicleGroup::Engine},
    {"thrust", &VehicleEngineComp::thrust, 0.f, 1e7f, "Propeller thrust (N)", 0, vehicle_use::kPropeller, VehicleGroup::Engine},
    {"lift", &VehicleEngineComp::lift, 1.f, 1e7f, "Rotor lift (N)", 0, vehicle_use::kHeli, VehicleGroup::Engine},
    {"rotor", &VehicleEngineComp::rotor, 0.1f, 100.f, "Rotor radius (m)", 2, vehicle_use::kHeli, VehicleGroup::Engine},
    {"maxSpeed", &VehicleEngineComp::maxSpeed, 0.1f, 500.f, "Speed limiter (m/s)", 2, vehicle_use::kAll, VehicleGroup::Engine},
    {"reverse", &VehicleEngineComp::reverse, 0.01f, 100.f, "Reverse gear ratio", 3, vehicle_use::kRoad, VehicleGroup::Gearbox},
    {"finalDrive", &VehicleEngineComp::finalDrive, 0.01f, 100.f, "Final drive ratio", 3, vehicle_use::kRoad, VehicleGroup::Gearbox},
    {"shiftTime", &VehicleEngineComp::shiftTime, 0.f, 5.f, "Gear change time (s)", 3, vehicle_use::kRoad, VehicleGroup::Gearbox},
    {"braking", &VehicleEngineComp::braking, 0.f, 200.f, "Braking (m/s2)", 2, vehicle_use::kWheels, VehicleGroup::Chassis},
    {"centerX", &VehicleEngineComp::centerX, -100.f, 100.f, "Weight position X (m)", 3, vehicle_use::kAll, VehicleGroup::Chassis},
    {"centerY", &VehicleEngineComp::centerY, -100.f, 100.f, "Weight position Y (m)", 3, vehicle_use::kAll, VehicleGroup::Chassis},
    {"centerZ", &VehicleEngineComp::centerZ, -100.f, 100.f, "Weight position Z (m)", 3, vehicle_use::kAll, VehicleGroup::Chassis},
    {"rolling", &VehicleEngineComp::rolling, 0.f, 1.f, "Tire rolling resistance", 4, vehicle_use::kWheels, VehicleGroup::Chassis},
    {"drag", &VehicleEngineComp::drag, 0.f, 1000.f, "Air drag (m2)", 3, vehicle_use::kAll, VehicleGroup::Chassis},
    {"water", &VehicleEngineComp::water, -1e5f, 1e5f, "Water height (m)", 3, vehicle_use::kBoat, VehicleGroup::Water},
    {"hullDrag", &VehicleEngineComp::hullDrag, 0.f, 100.f, "Water drag, front", 3, vehicle_use::kBoat, VehicleGroup::Water},
    {"hullSide", &VehicleEngineComp::hullSide, 0.f, 100.f, "Water drag, side", 3, vehicle_use::kBoat, VehicleGroup::Water},
    {"wingArea", &VehicleEngineComp::wingArea, 0.01f, 1e5f, "Wing area (m2)", 2, vehicle_use::kPlane, VehicleGroup::Air},
    {"wingSpan", &VehicleEngineComp::wingSpan, 0.1f, 1000.f, "Wingspan (m)", 2, vehicle_use::kPlane, VehicleGroup::Air},
    {"tail", &VehicleEngineComp::tail, 0.1f, 1000.f, "Distance to the tail (m)", 2, vehicle_use::kPlane, VehicleGroup::Air},
    {"stall", &VehicleEngineComp::stall, 1.f, 45.f, "Stall angle", 2, vehicle_use::kPlane, VehicleGroup::Air},
    {"trim", &VehicleEngineComp::trim, -20.f, 20.f, "Pitch trim (degrees)", 2, vehicle_use::kPlane, VehicleGroup::Air},
    {"maxSteer", &VehicleEngineComp::maxSteer, 0.f, 80.f, "Steering angle", 2, vehicle_use::kSteered, VehicleGroup::Steering},
    {"roll", &VehicleEngineComp::roll, 0.f, 1.f, "Leaning in turns", 3, vehicle_use::kCar, VehicleGroup::Steering},
    {"assist", &VehicleEngineComp::assist, 0.f, 1.f, "Balance help", 3, vehicle_use::kMoto | vehicle_use::kPlane, VehicleGroup::Steering},
};

// Controles gravados como texto (acao ou eixo do Input Map).
struct VehicleControl {
  const char* key;
  char (VehicleEngineComp::* name)[40];
};
inline constexpr VehicleControl kVehicleControls[] = {
    {"throttleAxis", &VehicleEngineComp::throttleAxis}, {"steerAxis", &VehicleEngineComp::steerAxis}, {"pitchAxis", &VehicleEngineComp::pitchAxis},
    {"throttleAction", &VehicleEngineComp::throttleAction}, {"brakeAction", &VehicleEngineComp::brakeAction}};

inline int vehicleUse(const VehicleEngineComp& v) { return 1 << std::clamp(v.kind, 0, kVehicleKinds - 1); }

// Prende cada valor na faixa dele e mantem os giros em ordem (marcha lenta < forca maxima < limite).
inline void clampVehicle(VehicleEngineComp& v) {
  v.kind = std::clamp(v.kind, 0, kVehicleKinds - 1);
  v.gearCount = std::clamp(v.gearCount, 1, VehicleEngineComp::kMaxGears);
  v.player = std::clamp(v.player, 1, 8);
  for (const VehicleField& f : kVehicleFields) v.*f.value = std::clamp(v.*f.value, f.lo, f.hi);
  for (float& g : v.gears) g = std::clamp(g, 0.01f, 100.f);
  v.torqueRpm = std::max(v.torqueRpm, v.idleRpm + 1.f);
  v.maxRpm = std::max(v.maxRpm, v.torqueRpm + 1.f);
}

inline tool::Json saveVehicle(const VehicleEngineComp& v) {
  tool::Json o = tool::Json::object();
  o.set("kind", v.kind); o.set("gearCount", v.gearCount); o.set("gears", ser::vec(v.gears, VehicleEngineComp::kMaxGears));
  for (const VehicleField& f : kVehicleFields) o.set(f.key, static_cast<double>(v.*f.value));
  o.set("playerInput", v.playerInput); o.set("player", v.player);
  for (const VehicleControl& c : kVehicleControls) o.set(c.key, std::string(v.*c.name));
  return o;
}
inline VehicleEngineComp loadVehicle(const tool::Json& o) {
  VehicleEngineComp v;
  v.kind = static_cast<int>(o["kind"].asNumber(v.kind));
  v.gearCount = static_cast<int>(o["gearCount"].asNumber(v.gearCount));
  if (o.has("gears")) ser::readVec(o["gears"], v.gears, VehicleEngineComp::kMaxGears);
  for (const VehicleField& f : kVehicleFields) v.*f.value = ser::num(o, f.key, v.*f.value);
  v.playerInput = ser::flag(o, "playerInput", true);
  v.player = static_cast<int>(o["player"].asNumber(1));
  for (const VehicleControl& c : kVehicleControls)
    if (o.has(c.key)) ser::copyStr(v.*c.name, sizeof(v.*c.name), o[c.key].asString());
  clampVehicle(v);
  return v;
}

// Passa o componente para o veiculo da Newtoon. As rodas ja vem em `o`; `center` e `half` sao a caixa do colisor
// contada do centro de massa, que e a origem de tudo no veiculo.
inline void setupVehicle(Newtoon::Vehicle& o, const VehicleEngineComp& c, float mass, const Newtoon::Vec3& center, const Newtoon::Vec3& half) {
  constexpr float kRad = 3.14159265f / 180.f;
  const VehicleKind kind = static_cast<VehicleKind>(std::clamp(c.kind, 0, kVehicleKinds - 1));
  Newtoon::Engine& e = o.engine;
  e.enabled = true;
  e.peakTorque = c.torque; e.peakRpm = c.torqueRpm; e.idleRpm = c.idleRpm; e.maxRpm = c.maxRpm;
  std::copy(c.gears, c.gears + VehicleEngineComp::kMaxGears, e.gears.begin());
  e.gearCount = c.gearCount; e.reverseRatio = c.reverse; e.finalDrive = c.finalDrive;
  e.shiftTime = c.shiftTime; e.engineBrake = c.engineBrake;
  o.maxSpeed = c.maxSpeed; o.maxSteerAngle = c.maxSteer * kRad;
  o.dragArea = c.drag; o.rollingResistance = c.rolling;
  // Inclinar na curva so existe no carro: moto e aviao tem o proprio equilibrio.
  o.rollInfluence = kind == VehicleKind::Car ? c.roll : 0.f;
  o.balance = kind == VehicleKind::Motorcycle || kind == VehicleKind::Airplane ? c.assist : 0.f;
  float radius = 0.f;
  for (Newtoon::WheelCollider& w : o.wheels) {
    radius += w.radius / static_cast<float>(o.wheels.size());
    if (kind == VehicleKind::Airplane || kind == VehicleKind::Helicopter) w.drives = false;   // quem empurra e a helice ou o rotor
  }
  if (!o.wheels.empty()) o.brakeTorque = c.braking * mass * radius / static_cast<float>(o.wheels.size());
  if (kind == VehicleKind::Boat) {
    o.hull.enabled = true;
    o.hull.center = center; o.hull.halfSize = half; o.hull.waterLevel = c.water;
    o.hull.drag.x = c.hullSide; o.hull.drag.z = c.hullDrag;
    o.propeller.enabled = o.propeller.needsWater = o.propeller.steers = true;
    o.propeller.point = center + Newtoon::Vec3{0.f, -0.9f * half.y, half.z};   // popa
  }
  if (kind == VehicleKind::Airplane) {
    o.surfaces = Newtoon::MakeAirplaneSurfaces(c.wingArea, c.wingSpan, c.tail, c.stall * kRad, c.trim * kRad);
    o.propeller.enabled = true;
    o.propeller.point = center + Newtoon::Vec3{0.f, 0.f, -half.z};             // nariz
  }
  if (o.propeller.enabled) o.propeller.maxThrust = c.thrust;
  if (kind == VehicleKind::Helicopter) {
    o.rotor.enabled = true;
    o.rotor.radius = c.rotor; o.rotor.maxLift = c.lift;
  }
}

struct VehiclePreset {
  const char* name;
  float mass;                                        // kg, vai para o PhysicsComp
  VehicleEngineComp values;
};

// Valores de veiculos comuns; o jogador e as teclas que o usuario escolheu nao entram na comparacao.
inline const std::array<VehiclePreset, 7>& vehiclePresets() {
  static const std::array<VehiclePreset, 7> list = [] {
    const auto gears = [](VehicleEngineComp& v, std::initializer_list<float> g) {
      v.gearCount = static_cast<int>(g.size());
      std::copy(g.begin(), g.end(), v.gears);
    };
    VehicleEngineComp sport;
    sport.torque = 600.f; sport.torqueRpm = 5000.f; sport.idleRpm = 900.f; sport.maxRpm = 8000.f;
    gears(sport, {3.1f, 2.1f, 1.55f, 1.2f, 1.f, 0.84f, 0.7f});
    sport.finalDrive = 3.9f; sport.shiftTime = 0.08f; sport.braking = 12.f; sport.drag = 0.65f; sport.maxSpeed = 95.f; sport.centerY = -0.25f;
    VehicleEngineComp truck;
    truck.torque = 1600.f; truck.torqueRpm = 1300.f; truck.idleRpm = 600.f; truck.maxRpm = 2600.f;
    gears(truck, {7.5f, 5.2f, 3.6f, 2.5f, 1.8f, 1.3f, 1.f, 0.78f});
    truck.reverse = 7.f; truck.shiftTime = 0.5f; truck.braking = 6.f; truck.drag = 5.f; truck.rolling = 0.008f;
    truck.maxSteer = 38.f; truck.maxSpeed = 30.f; truck.centerY = -0.5f;
    VehicleEngineComp moto;
    moto.kind = static_cast<int>(VehicleKind::Motorcycle);
    moto.torque = 110.f; moto.torqueRpm = 8500.f; moto.idleRpm = 1300.f; moto.maxRpm = 11500.f;
    gears(moto, {2.6f, 1.9f, 1.55f, 1.3f, 1.15f, 1.05f});
    moto.finalDrive = 5.f; moto.shiftTime = 0.1f; moto.braking = 8.f; moto.drag = 0.4f; moto.maxSteer = 25.f; moto.roll = 0.f; moto.centerY = -0.1f;
    VehicleEngineComp boat;
    boat.kind = static_cast<int>(VehicleKind::Boat);
    boat.torque = 400.f; boat.torqueRpm = 4500.f; boat.idleRpm = 700.f; boat.maxRpm = 6000.f;
    boat.thrust = 6000.f; boat.maxSpeed = 25.f; boat.maxSteer = 30.f;
    VehicleEngineComp plane;
    plane.kind = static_cast<int>(VehicleKind::Airplane);
    plane.torque = 600.f; plane.torqueRpm = 2300.f; plane.idleRpm = 600.f; plane.maxRpm = 2700.f;
    plane.thrust = 3500.f; plane.drag = 0.5f; plane.maxSpeed = 80.f; plane.braking = 4.f; plane.maxSteer = 20.f; plane.roll = 0.f; plane.centerY = 0.f;
    ser::copyStr(plane.throttleAxis, sizeof plane.throttleAxis, "");
    ser::copyStr(plane.pitchAxis, sizeof plane.pitchAxis, "moveY");
    ser::copyStr(plane.throttleAction, sizeof plane.throttleAction, "jump");
    ser::copyStr(plane.brakeAction, sizeof plane.brakeAction, "fire");
    VehicleEngineComp heli = plane;                  // as mesmas teclas do aviao; sem alavanca: solto, para no ar
    heli.kind = static_cast<int>(VehicleKind::Helicopter);
    heli.torqueRpm = 2500.f; heli.idleRpm = 700.f; heli.maxRpm = 2800.f;
    heli.thrust = VehicleEngineComp{}.thrust; heli.drag = 1.2f; heli.maxSpeed = 45.f; heli.maxSteer = VehicleEngineComp{}.maxSteer; heli.centerY = -0.2f;
    return std::array<VehiclePreset, 7>{{{"Family car", 1300.f, {}}, {"Sports car", 1500.f, sport}, {"Truck", 9000.f, truck},
                                         {"Motorcycle", 260.f, moto}, {"Speedboat", 1200.f, boat}, {"Light airplane", 1000.f, plane},
                                         {"Light helicopter", 1000.f, heli}}};
  }();
  return list;
}

// Copia o preset e mantem quem dirige.
inline void applyVehiclePreset(VehicleEngineComp& v, const VehiclePreset& p) {
  const bool playerInput = v.playerInput;
  const int player = v.player;
  v = p.values;
  v.playerInput = playerInput; v.player = player;
}

// Posicao do preset igual a estes valores, ou -1 (o usuario mudou alguma coisa).
inline int matchingVehiclePreset(const VehicleEngineComp& v, float mass) {
  const auto& list = vehiclePresets();
  for (std::size_t i = 0; i < list.size(); ++i) {
    const VehicleEngineComp& p = list[i].values;
    bool same = p.kind == v.kind && p.gearCount == v.gearCount && std::fabs(list[i].mass - mass) < 0.01f;
    for (const VehicleField& f : kVehicleFields) same = same && p.*f.value == v.*f.value;
    for (int g = 0; g < v.gearCount; ++g) same = same && p.gears[g] == v.gears[g];
    if (same) return static_cast<int>(i);
  }
  return -1;
}

}  // namespace editor
