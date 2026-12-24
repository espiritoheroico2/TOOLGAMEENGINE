// Dirigibilidade, helicoptero, vento e transmissao realista dos veiculos da Newtoon (newtoon_handling.hpp).
#include "test.hpp"
#include "tool/physics/newtoon.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

using namespace Newtoon;

namespace {

constexpr float kG = 9.81f;

// Um veiculo sobre um chao plano em y = 0. A frente e -Z.
struct Ride {
  std::vector<Transform> t;
  std::vector<Rigidbody> r;
  std::vector<Collider> c;
  PhysicsWorld w;
  VehicleId id = kNoVehicle;

  void add(Vec3 p, Vec3 half, float mass) {
    Transform tr; tr.position = p;
    Collider co; co.extents = half;
    Rigidbody rb; SetMassFromShape(rb, co, mass);
    rb.linearDamping = 0.f;
    t.push_back(tr); r.push_back(rb); c.push_back(co);
  }
  Vehicle& v() { return *w.GetVehicle(id); }
  void run(float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60.f + 0.5f); ++i) w.Simulate(t, r, c, 1.f / 60.f); }
  Vec3 up() const { return t[0].rotation.Rotate({0, 1, 0}); }
  Vec3 ahead() const { return t[0].rotation.Rotate({0, 0, -1}); }
  float speed() const { return Dot(r[0].velocity, ahead()); }
  float turn() const { return r[0].angularVelocity.y; }
};

using Edit = std::function<void(Vehicle&)>;

// Carro de 1.300 kg com tracao em `front` e/ou `rear`.
void makeCar(Ride& s, bool front, bool rear, const Edit& edit) {
  s.add({0, 0.55f, 0}, {0.85f, 0.3f, 2.f}, 1300.f);
  s.add({0, -0.5f, 0}, {5000, 0.5f, 5000}, 0.f);
  Vehicle v;
  v.chassis = 0;
  for (int i = 0; i < 4; ++i) {
    const float omega = 6.2831853f * 2.f, load = 325.f;
    WheelCollider o;
    o.radius = 0.3f; o.suspensionRestLength = 0.3f;
    o.springStiffness = load * omega * omega; o.springDamper = 1.4f * load * omega;
    o.attachPoint = {i % 2 ? 0.75f : -0.75f, -0.01f, i < 2 ? -1.3f : 1.3f};
    o.mass = 16.f; o.steers = i < 2; o.drives = i < 2 ? front : rear;
    v.wheels.push_back(o);
  }
  v.engine.enabled = true;
  v.dragArea = 0.7f; v.rollingResistance = 0.013f; v.rollInfluence = 0.3f; v.maxSpeed = 200.f; v.brakeTorque = 1000.f;
  if (edit) edit(v);
  s.id = s.w.AddVehicle(v);
  s.run(1.f);
}
void push(Ride& s, float speed) {
  s.r[0].velocity = {0, 0, -speed};
  for (WheelCollider& w : s.v().wheels) w.spinSpeed = speed / w.radius;
  s.r[0].WakeUp();
  s.w.NotifyBodyAwake(0);
}

// Helicoptero leve de 1.000 kg: rotor de 5 m e motor de 157 kW.
void makeHeli(Ride& s, float height, bool hold, const Edit& edit = nullptr) {
  s.add({0, height, 0}, {0.8f, 0.8f, 2.5f}, 1000.f);
  s.add({0, -0.5f, 0}, {5000, 0.5f, 5000}, 0.f);
  Vehicle v;
  v.chassis = 0;
  v.engine.enabled = true; v.engine.peakTorque = 600.f; v.engine.peakRpm = 2500.f; v.engine.maxRpm = 2800.f; v.engine.idleRpm = 700.f;
  v.rotor.enabled = true; v.rotor.hold = hold; v.dragArea = 1.2f;
  if (edit) edit(v);
  s.id = s.w.AddVehicle(v);
}

}  // namespace

// O carro parado dorme; virar o volante sem acelerar tem de mexer as rodas mesmo assim, e solto ele volta a dormir.
TEST(newtoon_steering_turns_the_wheels_of_a_sleeping_car) {
  Ride s;
  makeCar(s, true, false, [](Vehicle& v) { v.handling.steerTime = v.handling.steerReturn = 0.5f; });
  s.run(3.f);
  CHECK(s.r[0].isSleeping);
  s.v().steer = 1.f;
  s.run(0.1f);
  const float early = std::fabs(s.v().wheels[0].steerAngle);
  s.run(1.f);
  const float full = std::fabs(s.v().wheels[0].steerAngle);
  CHECK(early > 0.f && early < 0.4f * full);
  s.run(3.f);
  CHECK(s.r[0].isSleeping);
  s.v().steer = 0.f;
  s.run(1.f);
  CHECK(s.v().wheels[0].steerAngle == 0.f);
}

TEST(newtoon_handling_eases_the_controls_in_the_time_asked) {
  Ride slow, fast;
  makeCar(slow, true, false, [](Vehicle& v) { v.handling.steerTime = 0.5f; v.handling.steerReturn = 0.25f; });
  makeCar(fast, true, false, nullptr);
  slow.v().steer = fast.v().steer = 1.f;
  slow.v().throttle = fast.v().throttle = 0.1f;
  slow.run(0.25f); fast.run(0.25f);
  CHECK(std::fabs(slow.v().used.steer - 0.5f) < 0.04f); CHECK(fast.v().used.steer == 1.f);
  slow.run(0.3f);
  CHECK(slow.v().used.steer == 1.f);
  slow.v().steer = 0.f;
  slow.run(0.125f);
  CHECK(std::fabs(slow.v().used.steer - 0.5f) < 0.08f);
}

TEST(newtoon_handling_limits_speed_and_steering_angle) {
  Ride s;
  makeCar(s, true, false, [](Vehicle& v) { v.handling.topSpeed = 15.f; v.handling.reverseSpeed = 4.f; v.handling.fastSteer = 0.25f; v.handling.fastSpeed = 15.f; });
  s.v().steer = 1.f; s.run(0.1f);
  s.v().throttle = 0.01f; s.run(0.1f);
  CHECK(std::fabs(s.v().wheels[0].steerAngle - s.v().maxSteerAngle) < 0.02f);
  s.v().steer = 0.f; s.v().throttle = 1.f;
  s.run(15.f);
  CHECK(std::fabs(s.speed() - 15.f) < 1.f);
  s.v().steer = 1.f; s.run(0.05f);
  CHECK(s.v().wheels[0].steerAngle < 0.35f * s.v().maxSteerAngle);
  s.v().steer = 0.f; s.v().throttle = -1.f;
  s.run(15.f);
  CHECK(std::fabs(s.speed() + 4.f) < 0.8f);
}

TEST(newtoon_handling_side_grip_and_turn_help_change_the_curve) {
  float slide[3] = {}, turned[3] = {};
  for (int i = 0; i < 3; ++i) {                                // normal, derrapa, derrapa com ajuda
    Ride s;
    makeCar(s, false, true, [i](Vehicle& v) {
      for (WheelCollider& w : v.wheels) w.sideGrip = i > 0 ? 0.5f : 1.f;
      v.handling.turnHelp = i == 2 ? 1.f : 0.f;
    });
    push(s, 18.f);
    s.v().steer = 0.5f;
    s.run(1.2f);
    slide[i] = std::fabs(Dot(s.r[0].velocity, s.t[0].rotation.Rotate({1, 0, 0})));
    turned[i] = -s.turn();
    CHECK(s.up().y > 0.95f);
  }
  CHECK(turned[0] > 0.3f); CHECK(slide[1] > slide[0] + 0.5f || turned[1] < 0.75f * turned[0]);
  CHECK(turned[2] > turned[1]);
}

TEST(newtoon_motorcycle_leans_only_as_far_as_allowed) {
  for (const float most : {0.3f, 0.7f}) {
    Ride s;
    s.add({0, 0.7f, 0}, {0.2f, 0.35f, 0.8f}, 260.f);
    s.add({0, -0.5f, 0}, {5000, 0.5f, 5000}, 0.f);
    Vehicle v;
    v.chassis = 0; v.balance = 1.f; v.rollInfluence = 0.f; v.engine.enabled = true; v.maxSpeed = 200.f;
    for (int i = 0; i < 2; ++i) {
      WheelCollider o;
      o.radius = 0.3f; o.suspensionRestLength = 0.3f; o.springStiffness = 20500.f; o.springDamper = 2280.f;
      o.attachPoint = {0, -0.16f, i ? 0.7f : -0.7f}; o.mass = 8.f; o.steers = i == 0; o.drives = i == 1;
      v.wheels.push_back(o);
    }
    v.handling.maxLean = most;
    s.id = s.w.AddVehicle(v);
    s.run(1.f); push(s, 18.f);
    s.v().steer = 1.f; s.v().throttle = 0.2f;
    float lean = 0.f;
    for (int i = 0; i < 180; ++i) { s.run(1.f / 60.f); lean = std::max(lean, std::acos(std::clamp(s.up().y, -1.f, 1.f))); }
    CHECK(lean < most + 0.08f); CHECK(lean > 0.5f * most);
  }
}

// ------------------------------------------------------------------ helicoptero
TEST(newtoon_helicopter_waits_on_the_ground_and_takes_off) {
  Ride s;
  makeHeli(s, 0.8f, true);
  s.run(3.f);
  CHECK(s.v().rotor.landed); CHECK(std::fabs(s.t[0].position.y - 0.8f) < 0.05f); CHECK(s.v().rotor.turn == 0.f);
  s.v().throttle = 1.f;
  s.run(1.f);
  CHECK(s.t[0].position.y < 1.2f);                             // o rotor ainda ganha giro
  s.run(7.f);
  CHECK(s.t[0].position.y > 15.f); CHECK(s.up().y > 0.999f);
  CHECK(std::fabs(s.r[0].velocity.y - s.v().rotor.climbSpeed) < 0.6f);
  s.v().throttle = 0.f;
  s.run(3.f);
  const float still = s.t[0].position.y;
  s.run(10.f);
  CHECK(std::fabs(s.t[0].position.y - still) < 0.3f);          // solto, fica parado no ar
  CHECK(s.r[0].velocity.Magnitude() < 0.1f);
}

TEST(newtoon_helicopter_moves_and_turns_where_asked) {
  Ride s;
  makeHeli(s, 60.f, true, [](Vehicle& v) { v.rotor.moveSpeed = 25.f; });
  s.run(2.f);
  CHECK(std::fabs(s.t[0].position.y - 60.f) < 1.5f);           // comeca voando
  s.v().pitch = -1.f;                                          // nariz para baixo: para a frente
  s.run(1.f);
  CHECK(s.ahead().y < -0.1f);
  s.run(9.f);
  CHECK(std::fabs(s.speed() - 25.f) < 3.f); CHECK(std::fabs(s.t[0].position.y - 60.f) < 4.f);
  s.v().pitch = 0.f;
  s.run(10.f);
  CHECK(s.r[0].velocity.Magnitude() < 0.5f); CHECK(s.up().y > 0.999f);
  const float x = s.t[0].position.x;
  s.v().roll = 1.f; s.run(4.f); s.v().roll = 0.f;
  CHECK(s.t[0].position.x > x + 20.f);
  s.run(6.f);
  s.v().yaw = 1.f;
  s.run(1.f);
  CHECK(std::fabs(s.turn() + s.v().rotor.turnRate) < 0.1f);    // para a direita
}

TEST(newtoon_helicopter_lands_softly_and_stops_the_rotor) {
  Ride s;
  makeHeli(s, 20.f, true);
  s.v().throttle = -1.f;
  float fastest = 0.f;
  for (int i = 0; i < 1500; ++i) {
    s.run(1.f / 60.f);
    if (s.t[0].position.y < 1.2f) fastest = std::max(fastest, -s.r[0].velocity.y);
  }
  CHECK(s.v().rotor.landed); CHECK(fastest < 1.5f); CHECK(s.v().rotor.turn == 0.f); CHECK(s.up().y > 0.99f);
}

TEST(newtoon_helicopter_too_heavy_for_the_engine_stays_down) {
  Ride s;
  makeHeli(s, 0.8f, true, [](Vehicle& v) { v.engine.peakTorque = 200.f; });
  s.v().throttle = 1.f;
  s.run(10.f);
  CHECK(s.t[0].position.y < 1.5f);
}

TEST(newtoon_helicopter_real_controls_need_a_pilot) {
  Ride s;
  makeHeli(s, 100.f, false);
  const Rotor& r = s.v().rotor;
  // Coletivo exato para pairar, contando o que o rotor entrega a esta altura.
  const float most = std::min(r.maxLift, r.LiftFromPower(600.f * 2500.f * Engine::kRadPerSecond)) * 1.f;
  s.v().throttle = 1000.f * kG / most;
  s.run(3.f);
  CHECK(std::fabs(s.t[0].position.y - 100.f) < 6.f);
  s.v().roll = 0.3f; s.run(0.5f); s.v().roll = 0.f;
  s.run(3.f);
  CHECK(s.up().x > 0.08f); CHECK(s.r[0].velocity.x > 2.f);     // segue inclinado e escorrega
  Ride calm;
  makeHeli(calm, 100.f, false, [](Vehicle& v) { v.rotor.stability = 1.f; });
  calm.v().throttle = s.v().throttle;
  calm.run(1.f);
  calm.v().roll = 0.3f; calm.run(0.5f); calm.v().roll = 0.f;
  calm.run(3.f);
  CHECK(std::fabs(calm.up().x) < 0.03f);                       // a estabilidade nivela sozinha
  Ride spin;
  makeHeli(spin, 100.f, false, [](Vehicle& v) { v.rotor.torqueReaction = 1.f; });
  spin.v().throttle = 1.f;
  spin.run(2.f);
  CHECK(std::fabs(spin.turn()) > 0.1f);
}

TEST(newtoon_wind_pushes_only_vehicles_that_feel_it) {
  for (const float feels : {0.f, 1.f}) {
    Ride s;
    makeHeli(s, 100.f, false, [feels](Vehicle& v) { v.windInfluence = feels; v.dragArea = 6.f; v.rotor.stability = 1.f; });
    s.w.wind = {12.f, 0, 0};
    s.v().throttle = 0.7f;
    s.run(8.f);
    CHECK((s.t[0].position.x > 5.f) == (feels > 0.f));
  }
}

// ------------------------------------------------------------------ transmissao realista
TEST(newtoon_abs_keeps_the_steering_while_braking) {
  float side[2] = {}, stopped[2] = {}, rolling[2] = {};
  for (int i = 0; i < 2; ++i) {
    const Edit abs = [i](Vehicle& v) { v.brakeTorque = 4000.f; v.drivetrain.enabled = true; v.drivetrain.abs = i ? 1.f : 0.f; };
    Ride line, bend;
    makeCar(line, true, false, abs);
    push(line, 25.f);
    line.v().brake = 1.f;
    line.run(0.7f);
    rolling[i] = line.v().wheels[0].spinSpeed;
    line.run(5.f);
    stopped[i] = -line.t[0].position.z;
    CHECK(std::fabs(line.speed()) < 0.1f);
    makeCar(bend, true, false, abs);
    push(bend, 25.f);
    bend.v().brake = 1.f; bend.v().steer = 0.05f;
    bend.run(1.5f);
    side[i] = bend.t[0].position.x;
  }
  CHECK(rolling[0] < 1.f); CHECK(rolling[1] > 20.f);           // travada e rodando
  CHECK(stopped[1] < 0.95f * stopped[0]); CHECK(side[1] > 1.5f * side[0]);
}

TEST(newtoon_handbrake_locks_only_the_rear_wheels) {
  Ride s;
  makeCar(s, true, false, [](Vehicle& v) { v.drivetrain.enabled = true; });
  push(s, 18.f);
  s.v().handbrake = 1.f; s.v().steer = 0.3f;
  s.run(0.8f);
  CHECK(std::fabs(s.v().wheels[2].spinSpeed) < 0.5f); CHECK(s.v().wheels[0].spinSpeed > 20.f);
  CHECK(-s.turn() > 0.8f);                                     // a traseira escapa
}

TEST(newtoon_traction_control_stops_the_wheels_from_spinning) {
  float spin[2] = {}, speed[2] = {};
  for (int i = 0; i < 2; ++i) {
    Ride s;
    makeCar(s, false, true, [i](Vehicle& v) { v.engine.peakTorque = 700.f; v.drivetrain.enabled = true; v.drivetrain.traction = i ? 1.f : 0.f; });
    s.v().throttle = 1.f;
    s.run(1.5f);
    spin[i] = s.v().wheels[2].spinSpeed * 0.3f - s.speed();
    speed[i] = s.speed();
  }
  CHECK(spin[0] > 3.f); CHECK(spin[1] < 1.f); CHECK(speed[1] > speed[0]);
}

TEST(newtoon_locked_differential_pulls_with_one_wheel_on_ice) {
  float speed[2] = {};
  for (int i = 0; i < 2; ++i) {
    Ride s;
    makeCar(s, false, true, [i](Vehicle& v) {
      v.drivetrain.enabled = true;
      v.drivetrain.differential = i ? Differential::Locked : Differential::Open;
      v.wheels[2].friction = 0.02f;
    });
    s.v().throttle = 0.5f;
    s.run(3.f);
    speed[i] = s.speed();
  }
  CHECK(speed[1] > 1.2f * speed[0]);
}

TEST(newtoon_anti_roll_bar_and_stability_control_hold_the_car) {
  float lean[2] = {};
  for (int i = 0; i < 2; ++i) {
    Ride s;
    makeCar(s, true, false, [i](Vehicle& v) {
      v.rollInfluence = 1.f; v.drivetrain.enabled = true;
      v.drivetrain.antiRollFront = v.drivetrain.antiRollRear = i ? 1.f : 0.f;
    });
    push(s, 16.f);
    s.v().steer = 0.3f;
    for (int k = 0; k < 120; ++k) { s.run(1.f / 60.f); lean[i] = std::max(lean[i], std::acos(std::min(1.f, s.up().y))); }
  }
  CHECK(lean[1] < 0.75f * lean[0]);
  float turn[2] = {};
  for (int i = 0; i < 2; ++i) {                                // traseira solta: sem controle o carro roda
    Ride s;
    makeCar(s, false, true, [i](Vehicle& v) {
      v.wheels[2].friction = v.wheels[3].friction = 0.8f;
      v.drivetrain.enabled = true; v.drivetrain.stability = i ? 1.f : 0.f;
    });
    push(s, 25.f);
    s.v().steer = 0.25f; s.run(1.f); s.v().steer = 0.f; s.run(1.5f);
    turn[i] = s.ahead().z;                                     // -1 = ainda aponta para a frente
  }
  CHECK(turn[0] > 0.f); CHECK(turn[1] < -0.5f);
}

TEST(newtoon_turbo_flywheel_and_manual_gears) {
  float speed[3] = {};
  for (int i = 0; i < 3; ++i) {
    Ride s;
    makeCar(s, true, true, [i](Vehicle& v) {
      v.drivetrain.enabled = true;
      v.drivetrain.turbo = i == 1 ? 0.5f : 0.f;
      v.drivetrain.flywheel = i == 2 ? 1.5f : 0.1f;
    });
    s.v().throttle = 1.f;
    s.run(6.f);
    speed[i] = s.speed();
  }
  CHECK(speed[1] > speed[0] + 1.f); CHECK(speed[2] < speed[0] - 0.5f);
  Ride m;
  makeCar(m, true, false, [](Vehicle& v) { v.engine.manual = true; });
  m.v().throttle = 1.f;
  m.run(12.f);
  CHECK(m.v().engine.gear == 1);
  const float first = m.speed();
  m.v().ShiftGear(1, m.speed()); m.run(4.f);
  CHECK(m.v().engine.gear == 2); CHECK(m.speed() > first + 2.f);
  m.v().ShiftGear(-1, m.speed()); m.v().ShiftGear(-1, m.speed());
  CHECK(m.v().engine.gear == 1);                               // andando, a re nao entra
  m.v().throttle = 0.f; m.v().brake = 1.f; m.run(10.f);
  m.v().ShiftGear(-1, m.speed());
  m.v().brake = 0.f; m.v().throttle = 0.5f; m.run(2.f);
  CHECK(m.v().engine.gear == -1); CHECK(m.speed() < -1.f);
}

TEST(newtoon_handling_rejects_bad_data) {
  Ride s;
  makeCar(s, true, false, nullptr);
  auto refused = [&](const Edit& edit) { Vehicle v = s.v(); edit(v); return s.w.AddVehicle(v) == kNoVehicle && !s.w.LastError().empty(); };
  CHECK(refused([](Vehicle& v) { v.handling.steerTime = -1.f; }));
  CHECK(refused([](Vehicle& v) { v.handling.fastSpeed = 0.f; }));
  CHECK(refused([](Vehicle& v) { v.rotor.enabled = true; v.rotor.radius = 0.f; }));
  CHECK(refused([](Vehicle& v) { v.rotor.enabled = true; v.engine.enabled = false; }));
  CHECK(refused([](Vehicle& v) { v.drivetrain.enabled = true; v.drivetrain.slipPeak = 0.f; }));
  CHECK(refused([](Vehicle& v) { v.windInfluence = 2.f; }));
  CHECK(refused([](Vehicle& v) { v.wheels[0].sideGrip = 0.f; }));
}
