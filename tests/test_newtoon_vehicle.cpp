// Veiculo da Newtoon: suspensao, motor, freio, direcao e atrito dentro do passo.
#include "test.hpp"
#include "tool/physics/newtoon.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using namespace Newtoon;

namespace {

// Carro de 1.200 kg com quatro rodas; as da frente (z positivo: forward trocado aqui, o padrao e -Z) viram e as de tras puxam.
struct Car {
  std::vector<Transform> t;
  std::vector<Rigidbody> r;
  std::vector<Collider> c;
  PhysicsWorld w;
  Entity ground = 0, body = 0;
  VehicleId id = kNoVehicle;

  Entity add(Vec3 p, Vec3 ext, float mass) {
    Transform tr; tr.position = p;
    Collider co; co.extents = ext;
    Rigidbody rb; SetMassFromShape(rb, co, mass);
    t.push_back(tr); r.push_back(rb); c.push_back(co);
    return static_cast<Entity>(t.size() - 1);
  }
  explicit Car(float friction = 1.f, float slope = 0.f) {
    ground = add({0, -0.5f, 0}, {200, 0.5f, 200}, 0.f);
    const Quat tilt{std::sin(slope * 0.5f), 0, 0, std::cos(slope * 0.5f)};
    t[ground].rotation = tilt;
    t[ground].position = tilt.Rotate({0, -0.5f, 0});
    body = add(tilt.Rotate({0, 1.f, 0}), {0.9f, 0.3f, 2.f}, 1200.f);
    t[body].rotation = tilt;
    Vehicle v;
    v.chassis = body;
    v.forward = {0, 0, 1};
    for (int i = 0; i < 4; ++i) {
      WheelCollider wheel;
      wheel.attachPoint = {i % 2 ? 0.8f : -0.8f, 0.f, i < 2 ? 1.4f : -1.4f};
      wheel.friction = friction;
      wheel.steers = i < 2; wheel.drives = i >= 2;
      v.wheels.push_back(wheel);
    }
    id = w.AddVehicle(v);
  }
  Vehicle& car() { return *w.GetVehicle(id); }
  void run(int steps) { for (int i = 0; i < steps; ++i) w.Simulate(t, r, c, 1.f / 60.f); }
  float speed() const { return Dot(r[body].velocity, t[body].rotation.Rotate({0, 0, 1})); }
  Vec3 up() const { return t[body].rotation.Rotate({0, 1, 0}); }
};

}  // namespace

TEST(newtoon_vehicle_rests_on_its_springs) {
  Car s;
  s.run(300);
  const float squeeze = 1200.f * 9.81f / 4.f / 30000.f;      // peso por roda / rigidez da mola
  float force = 0.f;
  for (const WheelCollider& w : s.car().wheels) {
    CHECK(w.isGrounded);
    CHECK(std::fabs(0.5f - w.currentSuspensionLength - squeeze) < 0.005f);
    force += w.suspensionForce;
  }
  CHECK(std::fabs(force - 1200.f * 9.81f) < 120.f);
  CHECK(s.up().y > 0.9999f);
  CHECK(std::fabs(s.t[s.body].position.x) < 0.01f); CHECK(std::fabs(s.t[s.body].position.z) < 0.01f);
  CHECK(s.r[s.body].isSleeping);
}

TEST(newtoon_vehicle_stays_stable_with_a_very_stiff_spring) {
  Car s;
  for (WheelCollider& w : s.car().wheels) { w.springStiffness = 5.e6f; w.springDamper = 5.e4f; }
  s.t[s.body].position.y = 2.f;
  float top = 0.f;
  for (int i = 0; i < 300; ++i) { s.run(1); if (i > 60) top = std::max(top, s.t[s.body].position.y); }
  CHECK(top < 1.f); CHECK(s.up().y > 0.999f);
}

TEST(newtoon_vehicle_accelerates_with_its_engine) {
  Car s;
  s.run(120);
  s.car().throttle = 1.f;
  s.run(60);
  // 800 N.m / 0,3 m = 2.667 N empurrando 1.200 kg mais o giro das rodas: perto de 2 m/s em 1 s.
  CHECK(s.speed() > 1.8f); CHECK(s.speed() < 2.3f);
  s.run(120);
  for (const WheelCollider& w : s.car().wheels) CHECK(std::fabs(w.spinSpeed * w.radius - s.speed()) < 0.3f);   // rola sem patinar
  CHECK(std::fabs(s.t[s.body].position.x) < 0.02f);
  s.car().throttle = -1.f;
  s.run(400);
  CHECK(s.speed() < -1.f);                                   // re
}

TEST(newtoon_vehicle_brakes_within_the_friction_limit) {
  for (const float friction : {1.f, 0.2f}) {
    Car s(friction);
    s.run(120);
    s.r[s.body].velocity = {0, 0, 15.f}; s.r[s.body].WakeUp(); s.w.NotifyBodyAwake(s.body);
    s.car().brake = 1.f;
    const float z0 = s.t[s.body].position.z;
    s.run(600);
    const float ideal = 15.f * 15.f / (2.f * friction * 9.81f), used = s.t[s.body].position.z - z0;
    CHECK(std::fabs(s.speed()) < 0.02f);
    CHECK(used > ideal * 0.9f); CHECK(used < ideal * 1.35f);
    CHECK(s.up().y > 0.99f);
  }
}

TEST(newtoon_vehicle_steers_to_the_asked_side) {
  for (const float side : {-1.f, 1.f}) {
    Car s;
    const Vec3 right = Cross({0, 0, 1}, {0, 1, 0});          // de quem olha para a frente do carro
    s.run(120);
    s.r[s.body].velocity = {0, 0, 6.f}; s.r[s.body].WakeUp(); s.w.NotifyBodyAwake(s.body);
    s.car().steer = 0.5f * side;
    s.run(90);
    const Vec3 ahead = s.t[s.body].rotation.Rotate({0, 0, 1});
    CHECK(Dot(ahead, right) * side > 0.3f);
    // Aderindo ao chao, a velocidade acompanha o nariz do carro.
    CHECK(Dot(Normalized(s.r[s.body].velocity), ahead) > 0.97f);
    CHECK(s.up().y > 0.98f);
  }
}

TEST(newtoon_vehicle_holds_on_a_slope_only_with_the_brake) {
  for (const float brake : {1.f, 0.f}) {
    Car s(1.f, 0.2f);
    s.car().brake = brake;
    s.run(60);
    const Vec3 p0 = s.t[s.body].position;
    s.run(300);
    const float moved = (s.t[s.body].position - p0).Magnitude();
    if (brake > 0.f) CHECK(moved < 0.05f);
    else CHECK(moved > 5.f);
  }
}

TEST(newtoon_vehicle_wheel_never_pulls_and_frees_in_the_air) {
  Car s;
  s.t[s.body].position.y = 20.f;
  s.car().throttle = 1.f;
  s.run(60);
  CHECK(std::fabs(s.r[s.body].velocity.y + 9.81f) < 0.35f);  // queda livre
  for (const WheelCollider& w : s.car().wheels) { CHECK(!w.isGrounded); CHECK(w.suspensionForce == 0.f); }
  CHECK(s.car().wheels[3].spinSpeed > 10.f);                 // roda motriz gira no ar
  CHECK(s.car().wheels[0].spinSpeed == 0.f);
}

TEST(newtoon_vehicle_wakes_with_the_throttle_and_ignores_triggers) {
  Car s;
  const Entity zone = s.add({0, 0.5f, 0}, {5, 0.5f, 5}, 0.f);
  s.c[zone].isTrigger = true;
  s.run(300);
  CHECK(std::fabs(s.t[s.body].position.y - (0.8f - 1200.f * 9.81f / 4.f / 30000.f)) < 0.01f);   // apoiado no chao, nao na zona
  CHECK(s.r[s.body].isSleeping);
  s.car().throttle = 1.f;
  s.run(30);
  CHECK(!s.r[s.body].isSleeping); CHECK(s.speed() > 0.5f);
}

TEST(newtoon_vehicle_pushes_the_dynamic_body_it_stands_on) {
  Car s;
  s.w.gravity = {0, -9.81f, 0};
  const Entity raft = s.add({0, 30.f, 0}, {3, 0.2f, 4}, 600.f);
  s.r[raft].useGravity = false;
  s.r[raft].linearDamping = s.r[raft].angularDamping = s.r[s.body].linearDamping = 0.f;
  s.t[s.body].position = {0, 31.f, 0};
  s.run(60);
  // So o peso do carro atua: o momento total cresce m.g.t.
  const float momentum = s.r[raft].velocity.y * 600.f + s.r[s.body].velocity.y * 1200.f;
  CHECK(std::fabs(momentum + 1200.f * 9.81f) < 120.f);
  CHECK(s.r[raft].velocity.y < -1.f);
}

TEST(newtoon_vehicle_rejects_bad_data) {
  Car s;
  auto refused = [&](auto edit) { Vehicle v = s.car(); edit(v); return s.w.AddVehicle(v) == kNoVehicle && !s.w.LastError().empty(); };
  CHECK(refused([](Vehicle& v) { v.chassis = kNoEntity; }));
  CHECK(refused([](Vehicle& v) { v.wheels.clear(); }));
  CHECK(refused([](Vehicle& v) { v.forward = v.up; }));
  CHECK(refused([](Vehicle& v) { v.wheels[1].radius = 0.f; }));
  CHECK(refused([](Vehicle& v) { v.wheels[2].springStiffness = std::numeric_limits<float>::quiet_NaN(); }));
  Vehicle late = s.car(); late.chassis = 500;                // corpo que ainda nao existe: espera sem quebrar
  const VehicleId id = s.w.AddVehicle(late);
  CHECK(id != kNoVehicle);
  s.run(5);
  CHECK(s.w.RemoveVehicle(id)); CHECK(!s.w.RemoveVehicle(id)); CHECK(s.w.GetVehicle(id) == nullptr);
}

// O carro e o corpo embaixo dele dormem juntos; separados, um acordaria o outro para sempre.
TEST(newtoon_vehicle_and_dynamic_ground_sleep_together) {
  Car s;
  const Entity plate = s.add({0, 0.5f, 0}, {3, 0.5f, 4}, 5000.f);
  s.t[s.body].position = {0, 2.f, 0};
  s.run(100);
  s.r[s.body].sleepTimer = -0.25f;                           // os dois param em momentos diferentes
  s.run(500);
  CHECK(s.r[s.body].isSleeping); CHECK(s.r[plate].isSleeping);
  CHECK(s.car().wheels[0].ground == plate);
}

// Curva fechada em velocidade: com pneu que segura muito, o carro derrapa ou vira, mas nao tomba em chao plano.
TEST(newtoon_vehicle_does_not_roll_over_in_a_fast_turn) {
  for (const float side : {1.f, -1.f}) {
    Car s(1.6f);
    s.car().throttle = 1.f; s.car().engineTorque = 3000.f;
    s.run(180);
    const float x = s.t[s.body].position.x;
    CHECK(s.speed() > 12.f);
    s.car().steer = side;
    float lowest = 1.f;
    for (int i = 0; i < 300; ++i) { s.run(1); lowest = std::min(lowest, s.up().y); }
    CHECK(lowest > 0.95f);
    CHECK(std::fabs(s.t[s.body].position.x - x) > 3.f);        // virou de verdade
  }
}

// A direcao escreve o giro direto no chassi, sem passar pela inercia: a trava tem de valer depois dela.
TEST(frozen_axes_hold_in_vehicle) {
  Car locked, free;
  locked.r[locked.body].lockedAxes = kLockRotationY;
  for (Car* s : {&locked, &free}) {
    s->run(120);
    s->r[s->body].velocity = {0, 0, 6.f}; s->r[s->body].WakeUp(); s->w.NotifyBodyAwake(s->body);
    s->car().steer = 0.5f;
    s->run(90);
  }
  const auto nose = [](const Car& s) { return s.t[s.body].rotation.Rotate({0, 0, 1}); };
  CHECK(std::fabs(nose(free).x) > 0.3f);
  CHECK(std::fabs(nose(locked).x) < 1e-3f);
  CHECK(locked.r[locked.body].angularVelocity.y == 0.f);
}
