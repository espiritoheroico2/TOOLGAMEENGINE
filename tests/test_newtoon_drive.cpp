// Motor, helice, casco, asas e equilibrio dos veiculos da Newtoon (newtoon_drive.hpp).
#include "test.hpp"
#include "tool/physics/newtoon.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace Newtoon;

namespace {

constexpr float kG = 9.81f;

// Um corpo dinamico com o centro de massa na origem dele e, se pedido, um chao plano em y = 0.
struct Rig {
  std::vector<Transform> t;
  std::vector<Rigidbody> r;
  std::vector<Collider> c;
  PhysicsWorld w;
  Entity body = 0;
  VehicleId id = kNoVehicle;
  Vehicle v;

  Entity add(Vec3 p, Vec3 half, float mass) {
    Transform tr; tr.position = p;
    Collider co; co.extents = half;
    Rigidbody rb; SetMassFromShape(rb, co, mass);
    t.push_back(tr); r.push_back(rb); c.push_back(co);
    return static_cast<Entity>(t.size() - 1);
  }
  Rig(Vec3 p, Vec3 half, float mass, bool ground) {
    body = add(p, half, mass);
    r[body].linearDamping = 0.f;                               // o arrasto aqui e o do veiculo
    if (ground) add({0, -0.5f, 0}, {5000, 0.5f, 5000}, 0.f);
    v.chassis = body;
  }
  void wheel(float x, float z, bool steers, bool drives, float radius, float load, float grip) {
    WheelCollider o;
    const float omega = 6.2831853f * 2.f;
    o.radius = radius; o.suspensionRestLength = 0.3f;
    o.springStiffness = load * omega * omega; o.springDamper = 1.4f * load * omega;
    o.attachPoint = {x, radius + 0.24f - t[body].position.y, z};
    o.mass = 0.05f * load; o.friction = grip; o.steers = steers; o.drives = drives;
    v.wheels.push_back(o);
  }
  void start() { id = w.AddVehicle(v); }
  Vehicle& car() { return *w.GetVehicle(id); }
  void run(float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60.f + 0.5f); ++i) w.Simulate(t, r, c, 1.f / 60.f); }
  Vec3 up() const { return t[body].rotation.Rotate({0, 1, 0}); }
  float speed() const { return Dot(r[body].velocity, t[body].rotation.Rotate({0, 0, -1})); }
  void push(Vec3 vel) { r[body].velocity = vel; r[body].WakeUp(); w.NotifyBodyAwake(body); }
};

// Carro de 1.300 kg: centro de massa a 0,55 m do chao, tracao na frente.
Rig makeCar(float mass = 1300.f) {
  Rig s({0, 0.55f, 0}, {0.85f, 0.3f, 2.f}, mass, true);
  for (int i = 0; i < 4; ++i) s.wheel(i % 2 ? 0.75f : -0.75f, i < 2 ? -1.3f : 1.3f, i < 2, i < 2, 0.3f, mass / 4.f, 1.f);
  s.v.engine.enabled = true;
  s.v.dragArea = 0.7f;
  s.v.rollingResistance = 0.013f;
  s.v.rollInfluence = 1.f;
  s.v.maxSpeed = 200.f;
  s.start();
  return s;
}

}  // namespace

TEST(newtoon_engine_torque_peaks_where_asked_and_stops_at_the_limit) {
  Engine e;
  CHECK(std::fabs(e.Torque(e.peakRpm) - e.peakTorque) < 0.01f);
  CHECK(e.Torque(e.idleRpm) < e.peakTorque * 0.9f); CHECK(e.Torque(e.idleRpm) > e.peakTorque * 0.4f);
  CHECK(e.Torque(e.maxRpm * 0.98f) < e.peakTorque); CHECK(e.Torque(e.maxRpm) == 0.f);
}

TEST(newtoon_engine_changes_gear_and_reaches_a_real_top_speed) {
  Rig s = makeCar();
  s.run(1.f);
  s.car().throttle = 1.f;
  float time100 = 0.f;
  int top = 0, falls = 0, last = 1;
  float best = 0.f;
  for (int i = 0; i < 60 * 90; ++i) {
    s.run(1.f / 60.f);
    if (time100 == 0.f && s.speed() > 27.78f) time100 = static_cast<float>(i) / 60.f;
    const Engine& e = s.car().engine;
    if (e.gear < last) ++falls;
    last = e.gear;
    top = std::max(top, e.gear);
    best = std::max(best, s.speed());
    CHECK(e.rpm <= e.maxRpm * 1.2f);
  }
  // Motor de 240 N.m num carro de 1.300 kg: 0 a 100 km/h entre 7 e 14 s, maxima entre 160 e 260 km/h.
  CHECK(time100 > 7.f); CHECK(time100 < 14.f);
  CHECK(best > 44.f); CHECK(best < 72.f);
  CHECK(top >= 4); CHECK(falls <= 1);                          // nao fica trocando para cima e para baixo
  CHECK(s.up().y > 0.99f);
}

TEST(newtoon_vehicle_weight_changes_how_it_accelerates) {
  float gained[2];                                             // ja andando: na largada quem limita e o pneu, nao o motor
  int k = 0;
  for (const float mass : {1300.f, 2600.f}) {
    Rig s = makeCar(mass);
    s.run(1.f);
    s.push({0, 0, -20.f});
    s.car().throttle = 1.f;
    s.run(5.f);
    gained[k++] = s.speed() - 20.f;
  }
  CHECK(gained[0] > 5.f);
  CHECK(std::fabs(gained[1] / gained[0] - 0.5f) < 0.12f);      // o dobro do peso, metade da aceleracao
}

TEST(newtoon_vehicle_weight_moves_to_the_front_when_braking) {
  Rig s = makeCar();
  s.run(1.f);
  s.push({0, 0, -20.f});
  s.run(0.1f);
  s.car().brake = 1.f; s.car().brakeTorque = 1300.f * 6.f * 0.3f / 4.f;   // 6 m/s2
  s.run(0.8f);
  const auto& w = s.car().wheels;
  const float front = w[0].suspensionForce + w[1].suspensionForce, rear = w[2].suspensionForce + w[3].suspensionForce;
  // Transferencia = m.a.h / entre-eixos, com a de 6 m/s2 mais os arrastos.
  const float expected = 1300.f * 6.f * 0.55f / 2.6f;
  CHECK(std::fabs((front - rear) * 0.5f - expected) < expected * 0.35f);
}

TEST(newtoon_vehicle_coasts_down_with_drag_and_engine_brake) {
  Rig s = makeCar();
  s.run(1.f);
  s.push({0, 0, -30.f});
  s.run(5.f);
  CHECK(s.speed() < 28.f); CHECK(s.speed() > 10.f);
}

TEST(newtoon_vehicle_pulls_back_brakes_first_then_reverses) {
  Rig s = makeCar();
  s.run(1.f);
  s.push({0, 0, -10.f});
  s.car().throttle = -1.f;
  s.run(0.5f);
  CHECK(s.speed() > 0.f); CHECK(s.car().engine.gear > 0);      // ainda freando
  s.run(5.f);
  CHECK(s.speed() < -1.f); CHECK(s.car().engine.gear == -1);
}

TEST(newtoon_motorcycle_stays_up_and_leans_into_the_turn) {
  for (const float side : {-1.f, 1.f}) {
    Rig s({0, 0.6f, 0}, {0.2f, 0.35f, 0.9f}, 260.f, true);
    s.wheel(0.f, -0.7f, true, false, 0.3f, 130.f, 1.2f);
    s.wheel(0.f, 0.7f, false, true, 0.3f, 130.f, 1.2f);
    s.v.engine.enabled = true; s.v.engine.peakTorque = 60.f;
    s.v.balance = 1.f; s.v.rollInfluence = 0.f; s.v.maxSpeed = 200.f;
    s.start();
    s.run(2.f);
    CHECK(s.up().y > 0.999f);                                  // parada, em pe
    s.car().throttle = 0.6f;
    s.run(3.f);
    CHECK(s.speed() > 6.f); CHECK(s.up().y > 0.99f);
    s.car().throttle = 0.1f; s.car().steer = 0.15f * side;
    s.run(1.5f);
    const Vec3 right = Cross(s.t[s.body].rotation.Rotate({0, 0, -1}), {0, 1, 0});
    const float lean = Dot(s.up(), Normalized(right)) * side;
    CHECK(lean > 0.08f); CHECK(lean < 0.85f);                  // deita para dentro da curva
  }
  Rig off({0, 0.6f, 0}, {0.2f, 0.35f, 0.9f}, 260.f, true);     // sem equilibrio ela cai
  off.wheel(0.f, -0.7f, true, false, 0.3f, 130.f, 1.2f); off.wheel(0.f, 0.7f, false, true, 0.3f, 130.f, 1.2f);
  off.start();
  off.r[off.body].angularVelocity = {0, 0, 0.3f};
  off.run(4.f);
  CHECK(off.up().y < 0.7f);
}

// Antes a moto deitava sozinha ate raspar o chassi, ou rodava: qualquer curva de alguns segundos derrubava.
TEST(newtoon_motorcycle_keeps_turning_at_any_speed_without_falling) {
  for (const float speed : {4.f, 12.f, 24.f, 45.f}) {
    for (const float steer : {0.25f, 1.f}) {
      for (const bool slalom : {false, true}) {
        Rig s({0, 0.6f, 0}, {0.2f, 0.35f, 0.9f}, 260.f, true);
        s.wheel(0.f, -0.7f, true, false, 0.3f, 130.f, 1.2f);
        s.wheel(0.f, 0.7f, false, true, 0.3f, 130.f, 1.2f);
        s.v.balance = 1.f; s.v.rollInfluence = 0.f; s.v.maxSpeed = 200.f; s.v.maxSteerAngle = 0.44f;
        s.start();
        s.run(1.f);
        s.push({0, 0, -speed});
        for (WheelCollider& w : s.car().wheels) w.spinSpeed = speed / w.radius;   // rodando, e nao com a roda travada
        float lowest = 1.f, slide = 1.f;
        for (int i = 0; i < 300; ++i) {
          s.car().steer = slalom && (i / 72) % 2 ? -steer : steer;
          s.run(1.f / 60.f);
          const Vec3 vel = s.r[s.body].velocity;
          lowest = std::min(lowest, s.up().y);
          if (vel.Magnitude() > 2.f) slide = std::min(slide, s.speed() / vel.Magnitude());
        }
        CHECK(lowest > 0.6f);                                  // inclina, mas nao deita
        CHECK(slide > 0.9f);                                   // anda para onde aponta: a traseira nao escapa
      }
    }
  }
}

TEST(newtoon_boat_floats_at_the_height_of_its_weight) {
  for (const float mass : {600.f, 2400.f}) {
    Rig s({0, 11.f, 0}, {1.f, 0.5f, 2.5f}, mass, false);       // agua em y = 10
    s.v.hull.enabled = true; s.v.hull.halfSize = {1.f, 0.5f, 2.5f}; s.v.hull.waterLevel = 10.f;
    s.start();
    s.run(20.f);
    const float draft = mass / (1000.f * 2.f * 5.f);           // Arquimedes
    CHECK(std::fabs(s.t[s.body].position.y - (10.5f - draft)) < 0.03f);
    CHECK(s.up().y > 0.999f);
  }
}

TEST(newtoon_boat_heavier_than_water_sinks_and_a_tilted_one_rights_itself) {
  Rig heavy({0, 10.f, 0}, {1.f, 0.5f, 2.5f}, 14000.f, false);
  heavy.v.hull.enabled = true; heavy.v.hull.halfSize = {1.f, 0.5f, 2.5f}; heavy.v.hull.waterLevel = 10.f;
  heavy.start(); heavy.run(10.f);
  CHECK(heavy.t[heavy.body].position.y < 5.f);
  Rig s({0, 10.4f, 0}, {1.f, 0.5f, 2.5f}, 1200.f, false);
  s.v.hull.enabled = true; s.v.hull.halfSize = {1.f, 0.5f, 2.5f}; s.v.hull.waterLevel = 10.f;
  s.t[s.body].rotation = Quat::FromAxisAngle({0, 0, 1}, 0.4f);
  s.start(); s.run(15.f);
  CHECK(s.up().y > 0.99f);
}

TEST(newtoon_boat_moves_with_the_propeller_only_in_the_water_and_steers) {
  for (const float side : {-1.f, 1.f}) {
    Rig s({0, 10.3f, 0}, {1.f, 0.5f, 2.5f}, 1200.f, false);
    s.v.hull.enabled = true; s.v.hull.halfSize = {1.f, 0.5f, 2.5f}; s.v.hull.waterLevel = 10.f;
    s.v.engine.enabled = true;
    s.v.propeller.enabled = true; s.v.propeller.needsWater = true; s.v.propeller.steers = true;
    s.v.propeller.maxThrust = 4000.f; s.v.propeller.point = {0, -0.45f, 2.5f};
    s.start(); s.run(3.f);
    s.car().throttle = 1.f;
    s.run(6.f);
    CHECK(s.speed() > 4.f); CHECK(std::fabs(s.t[s.body].position.x) < 0.5f);
    s.car().steer = side;
    s.run(2.f);
    CHECK(s.t[s.body].rotation.Rotate({0, 0, -1}).x * side > 0.3f);
    CHECK(s.up().y > 0.8f);
  }
  Rig dry({0, 0.5f, 0}, {1.f, 0.5f, 2.5f}, 1200.f, true);      // no seco a helice gira no ar
  dry.v.hull.enabled = true; dry.v.hull.halfSize = {1.f, 0.5f, 2.5f}; dry.v.hull.waterLevel = -10.f;
  dry.v.engine.enabled = true; dry.v.propeller.enabled = true; dry.v.propeller.needsWater = true;
  dry.v.propeller.maxThrust = 50000.f; dry.v.propeller.point = {0, -0.45f, 2.5f};
  dry.start(); dry.car().throttle = 1.f; dry.run(3.f);
  CHECK(std::fabs(dry.t[dry.body].position.z) < 0.05f);
}

namespace {

// Aviao leve de 1.000 kg, asa de 16 m2 e 10 m, cauda 4,5 m atras. Voa para -Z.
Rig makePlane(Vec3 p, float speed) {
  Rig s(p, {0.6f, 0.6f, 3.5f}, 1000.f, false);
  Vehicle& v = s.v;
  v.engine.enabled = true; v.engine.peakTorque = 400.f; v.engine.peakRpm = 2300.f; v.engine.maxRpm = 2700.f; v.engine.idleRpm = 600.f;
  v.propeller.enabled = true; v.propeller.maxThrust = 3500.f; v.propeller.point = {0, 0, -3.5f};
  v.dragArea = 0.5f; v.maxSpeed = 200.f;
  v.surfaces = MakeAirplaneSurfaces(16.f, 10.f, 4.5f, 0.27f, -0.011f);   // equilibrado para 50 m/s
  s.start();
  s.push({0, 0, -speed});
  return s;
}

}  // namespace

TEST(newtoon_airplane_needs_speed_to_fly) {
  Rig slow = makePlane({0, 500.f, 0}, 8.f);
  slow.run(1.5f);
  CHECK(slow.t[slow.body].position.y < 495.f);                 // devagar, cai
  Rig s = makePlane({0, 500.f, 0}, 50.f);
  s.car().throttle = 0.7f; s.car().balance = 1.f;
  s.run(20.f);
  CHECK(s.t[s.body].position.y > 440.f);                       // rapido, plana
  CHECK(s.t[s.body].position.z < -700.f);
  CHECK(s.up().y > 0.9f);
}

TEST(newtoon_airplane_answers_pitch_and_roll) {
  Rig calm = makePlane({0, 500.f, 0}, 50.f), up = makePlane({0, 500.f, 0}, 50.f), right = makePlane({0, 500.f, 0}, 50.f);
  for (Rig* s : {&calm, &up, &right}) s->car().throttle = 0.8f;
  up.car().pitch = 0.4f; right.car().roll = 0.5f;
  for (Rig* s : {&calm, &up, &right}) s->run(1.5f);
  CHECK(up.t[up.body].rotation.Rotate({0, 0, -1}).y > calm.t[calm.body].rotation.Rotate({0, 0, -1}).y + 0.1f);
  CHECK(right.up().x > 0.2f);                                  // rolar para a direita baixa a asa direita
  CHECK(std::fabs(calm.up().x) < 0.01f);
}

TEST(newtoon_airplane_wing_stalls_at_a_steep_angle) {
  AeroSurface wing; wing.area = 16.f; wing.aspect = 6.f;
  float lift = 0.f, drag = 0.f, stalled = 0.f;
  wing.Coefficients(0.17f, lift, drag);
  CHECK(lift > 0.6f); CHECK(lift < 1.1f); CHECK(drag < 0.12f);
  wing.Coefficients(0.6f, stalled, drag);
  CHECK(stalled < wing.MaxLift()); CHECK(drag > 0.4f);
  wing.Coefficients(-0.17f, stalled, drag);
  CHECK(std::fabs(stalled + lift) < 1e-5f);
}

TEST(newtoon_drive_rejects_bad_data_and_stays_finite) {
  Rig s = makeCar();
  auto refused = [&](auto edit) { Vehicle v = s.car(); edit(v); return s.w.AddVehicle(v) == kNoVehicle && !s.w.LastError().empty(); };
  CHECK(refused([](Vehicle& v) { v.engine.gearCount = 0; }));
  CHECK(refused([](Vehicle& v) { v.engine.gearCount = 9; }));
  CHECK(refused([](Vehicle& v) { v.engine.gears[1] = -1.f; }));
  CHECK(refused([](Vehicle& v) { v.engine.maxRpm = v.engine.peakRpm; }));
  CHECK(refused([](Vehicle& v) { v.hull.enabled = true; v.hull.halfSize.y = 0.f; }));
  CHECK(refused([](Vehicle& v) { v.engine.enabled = false; v.propeller.enabled = true; }));
  CHECK(refused([](Vehicle& v) { v.surfaces.push_back({}); v.surfaces[0].area = -1.f; }));
  CHECK(refused([](Vehicle& v) { v.dragArea = -1.f; }));
  Rig fast = makePlane({0, 500.f, 0}, 900.f);                  // velocidade absurda: a asa freia, nao explode
  fast.car().pitch = 1.f; fast.car().roll = 1.f;
  fast.run(5.f);
  CHECK(fast.t[fast.body].position.IsFinite()); CHECK(fast.r[fast.body].velocity.Magnitude() < 900.f);
}
