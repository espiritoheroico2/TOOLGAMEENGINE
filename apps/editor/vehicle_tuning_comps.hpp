// vehicle_tuning_comps.hpp - Vehicle Controller, Vehicle Engine Advanced e Vehicle Controller Advanced.
// Todos ficam no mesmo objeto do Vehicle Engine e sao opcionais: sem eles o veiculo anda como sempre andou.
// Como no Vehicle Engine, cada valor aparece uma vez na tabela do componente.
#pragma once
#include "vehicle_engine_comp.hpp"

#include <iterator>
#include <type_traits>

namespace editor {

// Dirigibilidade: como o veiculo responde ao jogador. Os valores daqui sao os do preset Balanced.
struct VehicleControllerComp {
  float steerTime = 0.18f, steerReturn = 0.12f;                // segundos
  float throttleTime = 0.15f, releaseTime = 0.1f, brakeTime = 0.1f;
  float fastSteer = 0.35f, fastSpeed = 40.f;                   // fracao do angulo e m/s
  float turnHelp = 0.35f, sideGrip = 1.f;
  float topSpeed = 0.f, reverseSpeed = 8.f;                    // m/s; 0 = quem limita e o motor
  float maxLean = 45.f, leanRate = 8.f;                        // graus e 1/s
  float climbSpeed = 6.f, tilt = 25.f, stopTime = 1.2f, turnRate = 70.f;   // helicoptero: m/s, graus, s e graus/s
  int speedUnit = 0;                                           // 0 km/h, 1 mph, 2 m/s
  char speedVar[40] = "speed";                                 // variavel do jogo que recebe a velocidade: {speed} no Canvas
};

// O que um motor de verdade tem a mais: volante, turbo, diferencial, pneus que patinam e aerodinamica.
struct VehicleEngineAdvancedComp {
  int differential = 1;                                        // Newtoon::Differential
  float flywheel = 0.15f, turbo = 0.f, turboLag = 1.2f;
  float lockTorque = 250.f, frontShare = 0.5f, brakeFront = 0.6f;
  float slipPeak = 0.12f, slideGrip = 0.8f, loadLoss = 0.12f;
  float antiRollFront = 0.4f, antiRollRear = 0.3f, downforce = 0.f;
  float rotorStart = 5.f, torqueReaction = 0.4f;
};

// Comandos completos: cambio manual, freio de mao, ajudas eletronicas e voo sem piloto automatico.
struct VehicleControllerAdvancedComp {
  float abs = 1.f, traction = 1.f, stability = 1.f;
  float tiltRate = 60.f, turnRate = 70.f, level = 0.3f;        // helicoptero sem piloto automatico: graus/s e 0 a 1
  bool manualGears = false, realFlight = true;
  char gearUp[40] = "", gearDown[40] = "", handbrake[40] = "", sideAxis[40] = "";
};

template <class C>
struct TuneField {
  const char* key;
  float C::* value;
  float lo, hi;
  const char* label;
  int decimals, use;
  const char* group;
};

inline constexpr TuneField<VehicleControllerComp> kControllerFields[] = {
    {"steerTime", &VehicleControllerComp::steerTime, 0.f, 3.f, "Time to turn fully (s)", 2, vehicle_use::kAll, "Response"},
    {"steerReturn", &VehicleControllerComp::steerReturn, 0.f, 3.f, "Time to straighten (s)", 2, vehicle_use::kAll, "Response"},
    {"throttleTime", &VehicleControllerComp::throttleTime, 0.f, 3.f, "Throttle response (s)", 2, vehicle_use::kAll, "Response"},
    {"releaseTime", &VehicleControllerComp::releaseTime, 0.f, 3.f, "Throttle release (s)", 2, vehicle_use::kAll, "Response"},
    {"brakeTime", &VehicleControllerComp::brakeTime, 0.f, 3.f, "Brake response (s)", 2, vehicle_use::kWheels, "Response"},
    {"fastSteer", &VehicleControllerComp::fastSteer, 0.f, 1.f, "Steering left at speed", 2, vehicle_use::kGround, "Turning"},
    {"fastSpeed", &VehicleControllerComp::fastSpeed, 1.f, 200.f, "Reached at (m/s)", 1, vehicle_use::kGround, "Turning"},
    {"turnHelp", &VehicleControllerComp::turnHelp, 0.f, 1.f, "Turning help", 2, vehicle_use::kGround, "Turning"},
    {"sideGrip", &VehicleControllerComp::sideGrip, 0.1f, 3.f, "Side grip", 2, vehicle_use::kRoad, "Turning"},
    {"maxLean", &VehicleControllerComp::maxLean, 5.f, 60.f, "Most lean (degrees)", 1, vehicle_use::kMoto, "Turning"},
    {"leanRate", &VehicleControllerComp::leanRate, 0.5f, 20.f, "Leaning quickness", 1, vehicle_use::kMoto, "Turning"},
    {"turnRate", &VehicleControllerComp::turnRate, 5.f, 360.f, "Turning speed (deg/s)", 0, vehicle_use::kHeli, "Turning"},
    {"topSpeed", &VehicleControllerComp::topSpeed, 0.f, 500.f, "Top speed (m/s, 0 = engine)", 1, vehicle_use::kAll, "Movement"},
    {"reverseSpeed", &VehicleControllerComp::reverseSpeed, 0.f, 500.f, "Top speed in reverse (m/s)", 1, vehicle_use::kGround, "Movement"},
    {"climbSpeed", &VehicleControllerComp::climbSpeed, 0.5f, 60.f, "Climbing speed (m/s)", 1, vehicle_use::kHeli, "Movement"},
    {"tilt", &VehicleControllerComp::tilt, 2.f, 60.f, "Most tilt (degrees)", 1, vehicle_use::kHeli, "Movement"},
    {"stopTime", &VehicleControllerComp::stopTime, 0.2f, 6.f, "Time to reach the speed (s)", 2, vehicle_use::kHeli, "Movement"},
};

inline constexpr TuneField<VehicleEngineAdvancedComp> kEngineAdvancedFields[] = {
    {"flywheel", &VehicleEngineAdvancedComp::flywheel, 0.f, 20.f, "Flywheel (kg.m2)", 3, vehicle_use::kRoad, "Engine"},
    {"turbo", &VehicleEngineAdvancedComp::turbo, 0.f, 3.f, "Turbo (extra torque)", 2, vehicle_use::kRoad, "Engine"},
    {"turboLag", &VehicleEngineAdvancedComp::turboLag, 0.f, 5.f, "Turbo delay (s)", 2, vehicle_use::kRoad, "Engine"},
    {"lockTorque", &VehicleEngineAdvancedComp::lockTorque, 0.f, 1e5f, "Limited-slip torque (N.m)", 0, vehicle_use::kCar, "Power to the wheels"},
    {"frontShare", &VehicleEngineAdvancedComp::frontShare, 0.f, 1.f, "Front share in 4x4", 2, vehicle_use::kCar, "Power to the wheels"},
    {"brakeFront", &VehicleEngineAdvancedComp::brakeFront, 0.f, 1.f, "Front share of the brakes", 2, vehicle_use::kRoad, "Power to the wheels"},
    {"slipPeak", &VehicleEngineAdvancedComp::slipPeak, 0.02f, 1.f, "Slip with the most grip", 2, vehicle_use::kRoad, "Tires"},
    {"slideGrip", &VehicleEngineAdvancedComp::slideGrip, 0.1f, 1.f, "Grip while sliding", 2, vehicle_use::kRoad, "Tires"},
    {"loadLoss", &VehicleEngineAdvancedComp::loadLoss, 0.f, 0.5f, "Grip lost under weight", 2, vehicle_use::kRoad, "Tires"},
    {"antiRollFront", &VehicleEngineAdvancedComp::antiRollFront, 0.f, 3.f, "Front anti-roll bar", 2, vehicle_use::kCar, "Chassis"},
    {"antiRollRear", &VehicleEngineAdvancedComp::antiRollRear, 0.f, 3.f, "Rear anti-roll bar", 2, vehicle_use::kCar, "Chassis"},
    {"downforce", &VehicleEngineAdvancedComp::downforce, 0.f, 20.f, "Downforce (m2)", 2, vehicle_use::kRoad, "Chassis"},
    {"rotorStart", &VehicleEngineAdvancedComp::rotorStart, 0.f, 60.f, "Rotor start time (s)", 1, vehicle_use::kHeli, "Rotor"},
    {"torqueReaction", &VehicleEngineAdvancedComp::torqueReaction, 0.f, 2.f, "Body turns against the rotor", 2, vehicle_use::kHeli, "Rotor"},
};

inline constexpr TuneField<VehicleControllerAdvancedComp> kControllerAdvancedFields[] = {
    {"abs", &VehicleControllerAdvancedComp::abs, 0.f, 1.f, "Anti-lock brakes (ABS)", 2, vehicle_use::kRoad, "Driving aids"},
    {"traction", &VehicleControllerAdvancedComp::traction, 0.f, 1.f, "Traction control", 2, vehicle_use::kRoad, "Driving aids"},
    {"stability", &VehicleControllerAdvancedComp::stability, 0.f, 1.f, "Stability control", 2, vehicle_use::kCar, "Driving aids"},
    {"tiltRate", &VehicleControllerAdvancedComp::tiltRate, 5.f, 360.f, "Tilting speed (deg/s)", 0, vehicle_use::kHeli, "Real flight"},
    {"turnRate", &VehicleControllerAdvancedComp::turnRate, 5.f, 360.f, "Pedal turning speed (deg/s)", 0, vehicle_use::kHeli, "Real flight"},
    {"level", &VehicleControllerAdvancedComp::level, 0.f, 1.f, "Levels by itself", 2, vehicle_use::kHeli, "Real flight"},
};

struct AdvancedControl {
  const char* key;
  char (VehicleControllerAdvancedComp::* name)[40];
};
inline constexpr AdvancedControl kAdvancedControls[] = {
    {"gearUp", &VehicleControllerAdvancedComp::gearUp}, {"gearDown", &VehicleControllerAdvancedComp::gearDown},
    {"handbrake", &VehicleControllerAdvancedComp::handbrake}, {"sideAxis", &VehicleControllerAdvancedComp::sideAxis}};

// A tabela de cada componente.
template <class C>
constexpr const auto& tuneFields() {
  if constexpr (std::is_same_v<C, VehicleControllerComp>) return kControllerFields;
  else if constexpr (std::is_same_v<C, VehicleEngineAdvancedComp>) return kEngineAdvancedFields;
  else return kControllerAdvancedFields;
}

template <class C>
struct TunePreset {
  const char* name;
  C values;
};

inline const std::array<TunePreset<VehicleControllerComp>, 6>& tunePresets(const VehicleControllerComp&) {
  static const auto list = [] {
    std::array<TunePreset<VehicleControllerComp>, 6> p{{{"Balanced", {}}, {"Arcade", {}}, {"Sporty", {}}, {"Drift", {}}, {"Heavy", {}}, {"Direct (no help)", {}}}};
    VehicleControllerComp& arcade = p[1].values;
    arcade.steerTime = 0.08f; arcade.steerReturn = 0.06f; arcade.throttleTime = arcade.releaseTime = 0.05f; arcade.brakeTime = 0.03f;
    arcade.fastSteer = 0.6f; arcade.turnHelp = 0.9f; arcade.sideGrip = 1.5f; arcade.maxLean = 50.f; arcade.leanRate = 11.f;
    arcade.climbSpeed = 10.f; arcade.tilt = 35.f; arcade.stopTime = 0.7f; arcade.turnRate = 110.f;
    VehicleControllerComp& sport = p[2].values;
    sport.steerTime = 0.1f; sport.steerReturn = 0.08f; sport.throttleTime = 0.08f; sport.releaseTime = 0.06f; sport.brakeTime = 0.05f;
    sport.fastSteer = 0.4f; sport.turnHelp = 0.5f; sport.sideGrip = 1.15f; sport.maxLean = 48.f; sport.leanRate = 10.f;
    sport.climbSpeed = 8.f; sport.tilt = 30.f; sport.stopTime = 0.9f; sport.turnRate = 90.f;
    VehicleControllerComp& drift = p[3].values;
    drift.steerTime = 0.1f; drift.steerReturn = 0.1f; drift.throttleTime = drift.releaseTime = drift.brakeTime = 0.05f;
    drift.fastSteer = 0.8f; drift.turnHelp = 0.6f; drift.sideGrip = 0.6f;
    VehicleControllerComp& heavy = p[4].values;
    heavy.steerTime = 0.5f; heavy.steerReturn = 0.35f; heavy.throttleTime = 0.5f; heavy.releaseTime = heavy.brakeTime = 0.3f;
    heavy.fastSteer = 0.3f; heavy.fastSpeed = 25.f; heavy.turnHelp = 0.15f; heavy.maxLean = 30.f; heavy.leanRate = 4.f; heavy.reverseSpeed = 5.f;
    heavy.climbSpeed = 3.f; heavy.tilt = 14.f; heavy.stopTime = 2.2f; heavy.turnRate = 35.f;
    VehicleControllerComp& direct = p[5].values;
    direct.steerTime = direct.steerReturn = direct.throttleTime = direct.releaseTime = direct.brakeTime = 0.f;
    direct.fastSteer = 1.f; direct.turnHelp = 0.f; direct.reverseSpeed = 0.f;
    return p;
  }();
  return list;
}

inline const std::array<TunePreset<VehicleEngineAdvancedComp>, 4>& tunePresets(const VehicleEngineAdvancedComp&) {
  static const auto list = [] {
    std::array<TunePreset<VehicleEngineAdvancedComp>, 4> p{{{"Street", {}}, {"Race", {}}, {"Rally", {}}, {"Old car", {}}}};
    VehicleEngineAdvancedComp& race = p[1].values;
    race.flywheel = 0.06f; race.lockTorque = 600.f; race.brakeFront = 0.58f; race.slipPeak = 0.1f; race.slideGrip = 0.75f; race.loadLoss = 0.08f;
    race.antiRollFront = 0.9f; race.antiRollRear = 0.7f; race.downforce = 3.f; race.rotorStart = 3.f;
    VehicleEngineAdvancedComp& rally = p[2].values;
    rally.flywheel = 0.1f; rally.turbo = 0.5f; rally.turboLag = 0.8f; rally.lockTorque = 800.f; rally.frontShare = 0.45f; rally.brakeFront = 0.55f;
    rally.slipPeak = 0.2f; rally.slideGrip = 0.9f; rally.antiRollFront = 0.3f; rally.antiRollRear = 0.2f; rally.downforce = 0.8f;
    VehicleEngineAdvancedComp& old = p[3].values;
    old.differential = 0; old.flywheel = 0.35f; old.brakeFront = 0.5f; old.slideGrip = 0.7f; old.loadLoss = 0.2f; old.antiRollFront = 0.1f; old.antiRollRear = 0.f;
    old.rotorStart = 9.f; old.torqueReaction = 0.8f;
    return p;
  }();
  return list;
}

inline const std::array<TunePreset<VehicleControllerAdvancedComp>, 3>& tunePresets(const VehicleControllerAdvancedComp&) {
  static const auto list = [] {
    std::array<TunePreset<VehicleControllerAdvancedComp>, 3> p{{{"All aids", {}}, {"Sport aids", {}}, {"Expert (no aids)", {}}}};
    VehicleControllerAdvancedComp& sport = p[1].values;
    sport.traction = 0.5f; sport.stability = 0.4f; sport.level = 0.1f;
    VehicleControllerAdvancedComp& expert = p[2].values;
    expert.abs = expert.traction = expert.stability = expert.level = 0.f;
    return p;
  }();
  return list;
}

// Os ajustes da tabela (e o tipo de diferencial). Teclas, unidade e caixas marcadas sao escolha do usuario e ficam.
template <class C>
void applyTunePreset(C& c, const C& preset) {
  for (const auto& f : tuneFields<C>()) c.*f.value = preset.*f.value;
  if constexpr (std::is_same_v<C, VehicleEngineAdvancedComp>) c.differential = preset.differential;
}
template <class C>
int matchingTunePreset(const C& c) {
  const auto& list = tunePresets(c);
  for (std::size_t i = 0; i < list.size(); ++i) {
    bool same = true;
    for (const auto& f : tuneFields<C>()) same = same && c.*f.value == list[i].values.*f.value;
    if constexpr (std::is_same_v<C, VehicleEngineAdvancedComp>) same = same && c.differential == list[i].values.differential;
    if (same) return static_cast<int>(i);
  }
  return -1;
}

template <class C>
tool::Json saveTuning(const C& c) {
  tool::Json o = tool::Json::object();
  for (const auto& f : tuneFields<C>()) o.set(f.key, static_cast<double>(c.*f.value));
  if constexpr (std::is_same_v<C, VehicleControllerComp>) {
    o.set("speedUnit", c.speedUnit); o.set("speedVar", std::string(c.speedVar));
  } else if constexpr (std::is_same_v<C, VehicleEngineAdvancedComp>) {
    o.set("differential", c.differential);
  } else {
    o.set("manualGears", c.manualGears); o.set("realFlight", c.realFlight);
    for (const AdvancedControl& k : kAdvancedControls) o.set(k.key, std::string(c.*k.name));
  }
  return o;
}
template <class C>
C loadTuning(const tool::Json& o) {
  C c;
  for (const auto& f : tuneFields<C>()) c.*f.value = ser::clampNum(o, f.key, c.*f.value, f.lo, f.hi);
  if constexpr (std::is_same_v<C, VehicleControllerComp>) {
    c.speedUnit = std::clamp(static_cast<int>(o["speedUnit"].asNumber(c.speedUnit)), 0, 2);
    if (o.has("speedVar")) ser::copyStr(c.speedVar, sizeof c.speedVar, o["speedVar"].asString());
  } else if constexpr (std::is_same_v<C, VehicleEngineAdvancedComp>) {
    c.differential = std::clamp(static_cast<int>(o["differential"].asNumber(c.differential)), 0, 2);
  } else {
    c.manualGears = ser::flag(o, "manualGears", c.manualGears); c.realFlight = ser::flag(o, "realFlight", c.realFlight);
    for (const AdvancedControl& k : kAdvancedControls)
      if (o.has(k.key)) ser::copyStr(c.*k.name, sizeof(c.*k.name), o[k.key].asString());
  }
  return c;
}

// Os tres ajustes de um veiculo; nulo = o objeto nao tem o componente.
struct VehicleTuning {
  const VehicleControllerComp* controller = nullptr;
  const VehicleEngineAdvancedComp* engine = nullptr;
  const VehicleControllerAdvancedComp* expert = nullptr;
};

// Passa os ajustes para o veiculo da Newtoon. Nao toca no estado (rotor girando, turbo cheio): pode rodar todo quadro,
// e assim mudar um valor no Inspector durante o Play vale na hora.
inline void setupTuning(Newtoon::Vehicle& o, const VehicleEngineComp& base, const VehicleTuning& t) {
  constexpr float kRad = 3.14159265f / 180.f;
  Newtoon::Handling h;
  Newtoon::Rotor& r = o.rotor;
  const Newtoon::Rotor plain;
  r.moveSpeed = base.maxSpeed;
  r.climbSpeed = plain.climbSpeed; r.maxTilt = plain.maxTilt; r.response = plain.response; r.turnRate = plain.turnRate;
  if (const VehicleControllerComp* c = t.controller) {
    h.steerTime = c->steerTime; h.steerReturn = c->steerReturn;
    h.throttleTime = c->throttleTime; h.releaseTime = c->releaseTime; h.brakeTime = c->brakeTime;
    h.fastSteer = c->fastSteer; h.fastSpeed = c->fastSpeed; h.turnHelp = c->turnHelp;
    h.maxLean = c->maxLean * kRad; h.leanRate = c->leanRate;
    if (!r.enabled) { h.topSpeed = c->topSpeed; h.reverseSpeed = c->reverseSpeed; }
    if (c->topSpeed > 0.f) r.moveSpeed = std::min(r.moveSpeed, c->topSpeed);
    r.climbSpeed = c->climbSpeed; r.maxTilt = c->tilt * kRad; r.response = c->stopTime; r.turnRate = c->turnRate * kRad;
  }
  // No barco e no aviao so existe o tempo de resposta e o limite: a re e a mudanca de angulo sao das rodas.
  if (!o.surfaces.empty()) { h.fastSteer = 1.f; h.reverseSpeed = 0.f; }
  o.handling = h;
  for (Newtoon::WheelCollider& w : o.wheels) w.sideGrip = t.controller ? t.controller->sideGrip : 1.f;

  const VehicleEngineAdvancedComp e = t.engine ? *t.engine : VehicleEngineAdvancedComp{};
  const VehicleControllerAdvancedComp* x = t.expert;
  Newtoon::Drivetrain& d = o.drivetrain;
  d.enabled = (t.engine || x) && (vehicleUse(base) & vehicle_use::kRoad);
  d.flywheel = e.flywheel; d.turbo = e.turbo; d.turboLag = e.turboLag;
  d.differential = static_cast<Newtoon::Differential>(std::clamp(e.differential, 0, 2)); d.lockTorque = e.lockTorque;
  d.frontShare = e.frontShare; d.brakeFront = e.brakeFront;
  d.slipPeak = e.slipPeak; d.slideGrip = e.slideGrip; d.loadLoss = e.loadLoss;
  const bool car = base.kind == static_cast<int>(VehicleKind::Car);     // barra e estabilidade precisam de rodas dos dois lados
  d.antiRollFront = car ? e.antiRollFront : 0.f; d.antiRollRear = car ? e.antiRollRear : 0.f; d.downforce = e.downforce;
  d.abs = x ? x->abs : 0.f; d.traction = x ? x->traction : 0.f; d.stability = x && car ? x->stability : 0.f;
  o.engine.manual = x && x->manualGears && d.enabled;
  r.hold = !(x && x->realFlight);
  r.spinUp = t.engine ? e.rotorStart : plain.spinUp;
  r.torqueReaction = t.engine ? e.torqueReaction : 0.f;
  r.stability = x ? x->level : 0.f; r.tiltRate = x && !r.hold ? x->tiltRate * kRad : plain.tiltRate;
  if (!r.hold) r.turnRate = x->turnRate * kRad;
  o.windInfluence = t.engine || x ? 1.f : 0.f;                 // so os veiculos avancados sentem o vento do mundo
}

}  // namespace editor
