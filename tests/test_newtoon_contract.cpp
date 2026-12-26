// Contrato da biblioteca com quem a usa: o que o jogo escreve tem de valer, e o que esta errado tem de avisar.
#include "test.hpp"
#include "tool/physics/newtoon.hpp"
#include "tool/physics/newtoon_2d.hpp"
#include "tool/physics/newtoon_ragdoll.hpp"

#include <cmath>
#include <type_traits>
#include <vector>

using namespace Newtoon;

// Rig e jogo retornam e reatribuem o mundo por valor: um membro que tire isso quebra quem usa a biblioteca.
static_assert(std::is_move_constructible_v<PhysicsWorld> && std::is_move_assignable_v<PhysicsWorld>);
static_assert(std::is_copy_constructible_v<PhysicsWorld>);

namespace {
constexpr float kDt = 1.f / 60.f;

// Chao estatico (indice 0) e caixas de 1 m, sem a sonda do Debug: e o mundo como o jogo o tem em Release.
struct Scene {
  std::vector<Transform> t;
  std::vector<Rigidbody> r;
  std::vector<Collider> c;
  PhysicsWorld w;

  Scene() {
    w.enableExternalVerifyProbe = false;
    add({0.f, 0.f, 0.f}, {50.f, 0.5f, 50.f}, 0.f);
  }
  Entity add(Vec3 pos, Vec3 half, float mass) {
    Transform tr;
    tr.position = pos;
    Collider co;
    co.extents = half;
    Rigidbody rb;
    SetMassFromShape(rb, co, mass);
    t.push_back(tr);
    r.push_back(rb);
    c.push_back(co);
    return static_cast<Entity>(t.size() - 1);
  }
  Entity box(float x, float y) { return add({x, y, 0.f}, {0.5f, 0.5f, 0.5f}, 1.f); }
  void run(int frames) {
    for (int i = 0; i < frames; ++i) w.Simulate(t, r, c, kDt);
  }
  Entity sleepingBox() {
    const Entity b = box(0.f, 1.f);
    run(120);
    CHECK(r[b].isSleeping);
    return b;
  }
};
}  // namespace

// ------------------------------------------------------------------ acordar sem avisar o mundo
TEST(contract_impulse_moves_a_sleeping_body) {
  Scene s;
  const Entity b = s.sleepingBox();
  s.r[b].AddImpulse({0.f, 10.f, 0.f});
  s.run(20);
  CHECK(s.t[b].position.y > 2.f);
}

TEST(contract_force_moves_a_sleeping_body_and_does_not_pile_up) {
  Scene s;
  const Entity b = s.sleepingBox();
  for (int i = 0; i < 60; ++i) {
    s.r[b].AddForce({30.f, 0.f, 0.f});
    s.run(1);
  }
  CHECK(s.t[b].position.x > 1.f);
  CHECK(s.r[b].forceAccumulator.SqrMagnitude() == 0.f);
}

TEST(contract_velocity_and_teleport_work_with_wake_up) {
  Scene s;
  const Entity b = s.sleepingBox();
  s.r[b].velocity = {3.f, 0.f, 0.f};
  s.r[b].WakeUp();
  s.run(30);
  CHECK(s.t[b].position.x > 0.3f);
  s.run(300);
  CHECK(s.r[b].isSleeping);
  s.t[b].position.y = 8.f;
  s.r[b].WakeUp();
  s.run(30);
  CHECK(s.t[b].position.y < 7.5f);
}

TEST(contract_auto_wake_can_be_turned_off) {
  Scene s;
  const Entity b = s.sleepingBox();
  s.w.autoWakeBodies = false;
  s.r[b].AddImpulse({0.f, 10.f, 0.f});
  s.run(20);
  CHECK(s.t[b].position.y < 1.1f);   // quem desliga a varredura avisa por conta propria
  s.w.NotifyBodyAwake(b);
  s.run(10);
  CHECK(s.t[b].position.y > 2.f);
}

// ------------------------------------------------------------------ Exit so na separacao
namespace {
struct Tally {
  int enter = 0, exit = 0;
};
// Roda quadro a quadro contando e limpando os eventos, como o jogo faz.
Tally count(Scene& s, int frames) {
  Tally n;
  for (int i = 0; i < frames; ++i) {
    s.run(1);
    for (const CollisionEvent& ev : s.w.GetCollisionEvents()) {
      n.enter += ev.type == CollisionType::Enter;
      n.exit += ev.type == CollisionType::Exit;
    }
    s.w.ClearEvents();
  }
  return n;
}
}  // namespace

TEST(contract_sleeping_contact_is_not_an_exit_nor_a_new_enter) {
  for (int islands = 0; islands < 2; ++islands) {
    Scene s;
    s.w.enableIslands = islands != 0;
    const Entity b = s.box(0.f, 1.f);
    const Tally land = count(s, 180);
    CHECK(s.r[b].isSleeping);
    CHECK(land.enter == 1 && land.exit == 0);
    s.r[b].WakeUp();
    const Tally wake = count(s, 120);
    CHECK(wake.enter == 0 && wake.exit == 0);
    s.r[b].AddImpulse({0.f, 6.f, 0.f});
    const Tally hop = count(s, 20);
    CHECK(hop.exit == 1);
  }
}

TEST(contract_kinematic_stopped_in_a_trigger_stays_inside) {
  Scene s;
  const Entity zone = s.add({0.f, 3.f, 0.f}, {1.f, 1.f, 1.f}, 0.f);
  s.c[zone].isTrigger = true;
  const Entity p = s.add({-4.f, 3.f, 0.f}, {0.5f, 0.5f, 0.5f}, 1.f);
  s.r[p].isKinematic = true;
  s.r[p].inverseMass = 0.f;
  Tally in;
  for (int i = 0; i < 60; ++i) {
    s.w.MoveKinematic(s.t, s.r, p, {std::fmin(0.f, -4.f + 0.1f * static_cast<float>(i)), 3.f, 0.f}, {}, kDt);
    const Tally one = count(s, 1);
    in.enter += one.enter;
    in.exit += one.exit;
  }
  const Tally still = count(s, 30);
  CHECK(in.enter == 1 && in.exit + still.exit == 0 && still.enter == 0);
  s.w.MoveKinematic(s.t, s.r, p, {500.f, 3.f, 0.f}, {}, kDt);   // salto direto para fora
  CHECK(count(s, 2).exit == 1);
}

TEST(contract_removing_the_floor_under_a_sleeper_is_an_exit) {
  Scene s;
  const Entity b = s.box(0.f, 1.f);
  count(s, 180);
  CHECK(s.r[b].isSleeping);
  s.c[0].enabled = false;
  s.w.NotifyBodyChanged(0);
  CHECK(count(s, 3).exit == 1);
}

TEST(contract_spawning_a_body_keeps_resting_contacts_quiet) {
  Scene s;
  s.box(0.f, 1.f);
  count(s, 180);
  s.box(10.f, 8.f);   // muda o tamanho dos vetores: o mundo refaz tudo
  const Tally n = count(s, 5);
  CHECK(n.enter == 0 && n.exit == 0);
}

TEST(contract_2d_sleeping_contact_is_not_an_exit_nor_a_new_enter) {
  std::vector<Transform2D> t(2);
  std::vector<Rigidbody2D> r(2);
  std::vector<Collider2D> c(2);
  c[0].halfExtents = {20.f, 0.5f};
  r[0].SetMass(0.f);
  t[1].position = {0.f, 1.f};
  SetMassFromShape2D(r[1], c[1], 1.f);
  PhysicsWorld2D w;
  int enter = 0, exit = 0;
  auto run = [&](int frames) {
    for (int i = 0; i < frames; ++i) w.Simulate(t, r, c, kDt);
    for (const CollisionEvent2D& ev : w.GetCollisionEvents()) {
      enter += ev.type == CollisionType::Enter;
      exit += ev.type == CollisionType::Exit;
    }
    w.ClearEvents();
  };
  run(180);
  CHECK(r[1].isSleeping && enter == 1 && exit == 0);
  r[1].WakeUp();
  run(120);
  CHECK(enter == 1 && exit == 0);
  r[1].AddImpulse({0.f, 6.f});
  run(20);
  CHECK(exit == 1);
}

// ------------------------------------------------------------------ erros que falam
TEST(contract_ragdoll_without_build_is_refused_with_a_reason) {
  Scene s;
  const Entity torso = s.box(0.f, 4.f), head = s.box(0.f, 4.6f);
  RagdollController doll;
  RagdollPart a, b;
  a.body = torso;
  b.body = head;
  b.parent = torso;
  b.anchor = {0.f, 4.3f, 0.f};
  doll.parts = {a, b};
  CHECK(!doll.Enable(s.w, s.r, s.c));
  CHECK(!doll.Active() && !s.w.LastError().empty());
  doll.Build(s.t);
  CHECK(doll.Enable(s.w, s.r, s.c));
  CHECK(doll.Joints().size() == 1);
}

TEST(contract_ragdoll_with_a_missing_parent_is_refused_with_a_reason) {
  Scene s;
  const Entity torso = s.box(0.f, 4.f), head = s.box(0.f, 4.6f);
  RagdollController doll;
  RagdollPart a, b;
  a.body = torso;
  b.body = head;
  b.parent = 999;
  b.anchor = {0.f, 4.3f, 0.f};
  doll.parts = {a, b};
  doll.Build(s.t);
  CHECK(!doll.Enable(s.w, s.r, s.c));
  CHECK(!doll.Active() && !s.w.LastError().empty());
}

TEST(contract_vehicle_without_a_chassis_body_explains_itself) {
  Scene s;
  Vehicle v;
  v.chassis = 999;
  v.wheels.resize(1);
  CHECK(s.w.AddVehicle(v) != kNoVehicle);   // o corpo pode ser criado depois
  s.run(1);
  CHECK(s.w.LastError().find("chassi") != std::string::npos);
}

TEST(contract_nan_is_reported_and_other_bodies_go_on) {
  Scene s;
  const Entity good = s.box(0.f, 1.f), bad = s.box(5.f, 3.f);
  s.t[bad].position.y = std::nanf("");
  s.run(1);
  CHECK(s.w.stats.sanitizedBodies == 1 && !s.w.LastError().empty());
  s.run(120);
  CHECK(s.w.LastError().empty());
  CHECK(std::fabs(s.t[good].position.y - 1.f) < 0.05f);
}

TEST(contract_error_survives_the_next_good_simulate) {
  Scene s;
  CHECK(s.w.AddJoint(Joint{}) == kNoJoint);
  CHECK(!s.w.LastError().empty());
  s.run(3);
  CHECK(!s.w.LastError().empty());
  s.w.ClearLastError();
  CHECK(s.w.LastError().empty());
}

TEST(contract_simulate_errors_clear_when_the_game_fixes_them) {
  Scene s;
  s.r.pop_back();
  CHECK(!s.w.Simulate(s.t, s.r, s.c, kDt));
  CHECK(!s.w.LastError().empty());
  s.r.push_back(Rigidbody{});
  s.r[0].SetMass(0.f);
  CHECK(s.w.Simulate(s.t, s.r, s.c, kDt));
  CHECK(s.w.LastError().empty());
}

TEST(contract_huge_dt_is_reported_without_failing) {
  Scene s;
  CHECK(s.w.Simulate(s.t, s.r, s.c, 16.6f));   // milissegundos por engano: corta, mas avisa
  CHECK(s.w.stats.dtClamped && !s.w.LastError().empty());
  CHECK(s.w.Simulate(s.t, s.r, s.c, kDt));
  CHECK(!s.w.stats.dtClamped && s.w.LastError().empty());
}

// ------------------------------------------------------------------ 2D
namespace {
struct Scene2D {
  std::vector<Transform2D> t;
  std::vector<Rigidbody2D> r;
  std::vector<Collider2D> c;
  PhysicsWorld2D w;
  void add(Vec2 pos, float mass) {
    Transform2D tr;
    tr.position = pos;
    Collider2D co;
    Rigidbody2D rb;
    SetMassFromShape2D(rb, co, mass);
    t.push_back(tr);
    r.push_back(rb);
    c.push_back(co);
  }
};
}  // namespace

TEST(contract_2d_rebuild_sees_what_the_game_moved_while_all_asleep) {
  Scene2D s;
  s.add({0.f, 0.f}, 0.f);
  for (int i = 0; i < 5; ++i) s.w.Simulate(s.t, s.r, s.c, kDt);
  s.t[0].position = {20.f, 0.f};
  CHECK(s.w.Rebuild(s.t, s.r, s.c));
  CHECK(s.w.Raycast({20.f, 5.f}, {0.f, -1.f}, 100.f).hit);
  CHECK(!s.w.Raycast({0.f, 5.f}, {0.f, -1.f}, 100.f).hit);
}

TEST(contract_2d_reports_size_mismatch_and_keeps_simulating) {
  Scene2D s;
  s.add({0.f, 5.f}, 1.f);
  s.add({3.f, 5.f}, 1.f);
  CHECK(s.w.Simulate(s.t, s.r, s.c, kDt));
  s.r.pop_back();
  CHECK(!s.w.Simulate(s.t, s.r, s.c, kDt));
  CHECK(s.w.stats.contractError && !s.w.LastError().empty());
  CHECK(s.w.stats.bodies == 1 && s.w.stats.steps == 1);   // o jogo que funcionava com o corte continua andando
  s.r.push_back(Rigidbody2D{});
  CHECK(s.w.Simulate(s.t, s.r, s.c, kDt));
  CHECK(s.w.LastError().empty());
}

TEST(contract_2d_bad_numbers_do_not_poison_the_world) {
  const float nan = std::nanf("");
  Scene2D s;
  s.add({0.f, 5.f}, nan);
  CHECK(s.r[0].inverseMass == 0.f && s.r[0].inverseInertia == 0.f);
  s.add({3.f, 5.f}, 1.f);
  s.r[1].AddImpulse({nan, 0.f});
  s.r[1].AddForce({0.f, nan});
  s.r[1].AddTorque(nan);
  CHECK(!s.w.Simulate(s.t, s.r, s.c, nan));
  CHECK(s.w.Simulate(s.t, s.r, s.c, kDt));
  CHECK(std::isfinite(s.t[1].position.y) && s.t[1].position.y < 5.f && std::isfinite(s.t[1].position.x));
}

// ------------------------------------------------------------------ tirar um corpo
TEST(contract_disable_body_drops_what_was_on_it) {
  Scene s;
  const Entity low = s.box(0.f, 1.f), high = s.box(0.f, 2.f);
  Joint pin = MakeJoint(JointType::Fixed, low, kNoEntity, {0.f, 1.f, 0.f}, {0.f, 1.f, 0.f}, s.t);
  pin.collideConnected = true;
  CHECK(s.w.AddJoint(pin) != kNoJoint);
  s.run(180);
  CHECK(s.r[high].isSleeping);
  std::vector<Entity> woken;
  s.w.DisableBody(s.r, s.c, low, &woken);
  CHECK(woken.size() == 1 && woken[0] == high);
  CHECK(!s.c[low].enabled && s.r[low].inverseMass == 0.f);
  CHECK(s.w.RemoveJointsOf(low) == 0);
  CHECK(s.w.Raycast({0.f, 1.f, 5.f}, {0.f, 0.f, -1.f}, 100.f).hit == false);   // antes do proximo passo
  s.run(60);
  CHECK(s.t[high].position.y < 1.2f);
  s.w.DisableBody(s.r, s.c, 999);   // indice inexistente: nada acontece
}

// ------------------------------------------------------------------ forca igual em qualquer FPS
TEST(contract_fixed_step_hook_gives_the_same_push_at_any_frame_rate) {
  for (int fps : {30, 60, 144}) {
    Scene s;
    const Entity b = s.box(0.f, 20.f);
    s.r[b].useGravity = false;
    s.r[b].linearDamping = 0.f;
    s.r[b].isSleeping = true;   // o gancho acorda sem avisar o mundo
    int calls = 0;
    s.w.onFixedStep = [&](float step) {
      ++calls;
      CHECK(std::fabs(step - s.w.fixedDt) < 1e-6f);
      s.r[b].AddForce({10.f, 0.f, 0.f});
    };
    for (int i = 0; i < 2 * fps; ++i) s.w.Simulate(s.t, s.r, s.c, 1.f / static_cast<float>(fps));
    CHECK(calls >= 118 && calls <= 121);
    CHECK(std::fabs(s.r[b].velocity.x - 20.f) < 0.4f);
  }
}

TEST(contract_2d_fixed_step_hook_gives_the_same_push_at_any_frame_rate) {
  for (int fps : {30, 144}) {
    Scene2D s;
    s.add({0.f, 20.f}, 1.f);
    s.r[0].useGravity = false;
    s.r[0].linearDamping = 0.f;
    s.w.onFixedStep = [&](float) { s.r[0].AddForce({10.f, 0.f}); };
    for (int i = 0; i < 2 * fps; ++i) s.w.Simulate(s.t, s.r, s.c, 1.f / static_cast<float>(fps));
    CHECK(std::fabs(s.r[0].velocity.x - 20.f) < 0.4f);
  }
}

TEST(contract_a_car_without_a_driving_wheel_explains_itself) {
  Scene s;
  Vehicle v;
  v.chassis = s.box(0.f, 2.f);
  v.wheels.resize(4);
  for (int i = 0; i < 4; ++i) {
    v.wheels[static_cast<size_t>(i)].attachPoint = {i % 2 ? 0.5f : -0.5f, -0.5f, i < 2 ? -0.5f : 0.5f};
    v.wheels[static_cast<size_t>(i)].drives = false;
  }
  CHECK(s.w.AddVehicle(v) != kNoVehicle);            // reboque e valido
  CHECK(s.w.LastError().find("drives") != std::string::npos);
  s.w.ClearLastError();
  v.wheels[2].drives = true;
  CHECK(s.w.AddVehicle(v) != kNoVehicle);
  CHECK(s.w.LastError().empty());
}

// ------------------------------------------------------------------ colisor invalido (BUG-279)
TEST(contract_invalid_collider_does_not_tunnel_and_reports_error) {
  const float nan = std::nanf("");
  const float inf = std::numeric_limits<float>::infinity();
  {
    Scene s;
    const Entity b = s.add({0.f, 2.f, 0.f}, {0.5f, nan, 0.5f}, 1.f);
    s.run(120);
    CHECK(std::isfinite(s.t[b].position.y));
    CHECK(s.t[b].position.y > 0.45f);   // nao atravessa o chao (topo em y = 0.5)
    CHECK(!s.w.LastError().empty());
    s.c[b].extents = {0.5f, 0.5f, 0.5f};
    s.run(1);
    CHECK(s.w.LastError().empty());
  }
  {
    Scene s;
    const Entity b = s.add({0.f, 2.f, 0.f}, {inf, -0.5f, 0.5f}, 1.f);
    s.run(120);
    CHECK(std::isfinite(s.t[b].position.y) && s.t[b].position.y > 0.45f);
    CHECK(!s.w.LastError().empty());
  }
}
