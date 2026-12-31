// Ragdoll da Newtoon: soltar da animacao, cair articulado e voltar.
#include "test.hpp"
#include "tool/physics/newtoon.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

using namespace Newtoon;

namespace {

// Boneco de 7 partes: tronco, cabeca, dois bracos e duas pernas (uma com joelho).
struct Doll {
  std::vector<Transform> t;
  std::vector<Rigidbody> r;
  std::vector<Collider> c;
  PhysicsWorld w;
  RagdollController doll;

  Entity add(Vec3 p, Vec3 ext, float mass, bool kinematic) {
    Transform tr; tr.position = p;
    Collider co; co.extents = ext;
    Rigidbody rb; rb.isKinematic = kinematic; SetMassFromShape(rb, co, mass);
    t.push_back(tr); r.push_back(rb); c.push_back(co);
    return static_cast<Entity>(t.size() - 1);
  }
  void part(Vec3 p, Vec3 ext, float mass, Entity parent, Vec3 anchor, JointType type = JointType::BallAndSocket) {
    RagdollPart x;
    x.body = add(p, ext, 1.f, true); x.parent = parent; x.mass = mass; x.anchor = anchor; x.joint = type;
    if (type == JointType::Hinge) { x.axis = {1, 0, 0}; x.lowerAngle = 0.f; x.upperAngle = 2.f; }
    doll.parts.push_back(x);
  }
  Doll() {
    add({0, -0.5f, 0}, {20, 0.5f, 20}, 0.f, false);
    part({0, 2.f, 0}, {0.2f, 0.35f, 0.12f}, 30.f, kNoEntity, {});
    part({0, 2.55f, 0}, {0.12f, 0.15f, 0.12f}, 5.f, 1, {0, 2.37f, 0});
    part({-0.35f, 2.f, 0}, {0.07f, 0.3f, 0.07f}, 4.f, 1, {-0.3f, 2.3f, 0});
    part({0.35f, 2.f, 0}, {0.07f, 0.3f, 0.07f}, 4.f, 1, {0.3f, 2.3f, 0});
    part({-0.12f, 1.2f, 0}, {0.09f, 0.4f, 0.09f}, 9.f, 1, {-0.12f, 1.63f, 0});
    part({0.12f, 1.4f, 0}, {0.09f, 0.2f, 0.09f}, 5.f, 1, {0.12f, 1.63f, 0});
    part({0.12f, 0.95f, 0}, {0.08f, 0.2f, 0.08f}, 4.f, 6, {0.12f, 1.18f, 0}, JointType::Hinge);
    doll.Build(t);
  }
  void run(int steps) { for (int i = 0; i < steps; ++i) w.Simulate(t, r, c, 1.f / 60.f); }
};

}  // namespace

TEST(newtoon_ragdoll_animated_doll_does_not_fall) {
  Doll s;
  s.run(60);
  CHECK(s.t[1].position.y == 2.f); CHECK(!s.doll.Active());
}

TEST(newtoon_ragdoll_falls_in_one_piece_and_rests) {
  Doll s;
  CHECK(s.doll.Enable(s.w, s.r, s.c));
  CHECK(!s.doll.Enable(s.w, s.r, s.c));                      // ligar duas vezes nao duplica as juntas
  CHECK(s.doll.Joints().size() == 6u);
  s.r[1].AddImpulse({40.f, 0.f, 60.f});
  float gap = 0.f, knee = 0.f;
  for (int i = 0; i < 900; ++i) {
    s.run(1);
    for (JointId id : s.doll.Joints()) {
      const Joint& j = *s.w.GetJoint(id);
      const Vec3 a = s.t[j.bodyA].position + s.t[j.bodyA].rotation.Rotate(j.anchorPointA);
      const Vec3 b = s.t[j.bodyB].position + s.t[j.bodyB].rotation.Rotate(j.anchorPointB);
      gap = std::max(gap, (a - b).Magnitude());
    }
    knee = std::min(knee, s.w.GetJointState(s.doll.Joints()[5]).angle);
  }
  CHECK(gap < 0.03f);
  CHECK(knee > -0.15f);                                      // o joelho nao dobra para tras
  CHECK(s.t[1].position.y < 0.6f);                           // caiu
  for (Entity e = 1; e <= 7; ++e) { CHECK(s.t[e].position.y > -0.02f); CHECK(s.r[e].isSleeping); }
}

TEST(newtoon_ragdoll_sets_mass_and_inertia_of_each_part) {
  Doll s;
  CHECK(s.doll.Enable(s.w, s.r, s.c));
  for (const RagdollPart& p : s.doll.parts) {
    Rigidbody expected; SetMassFromShape(expected, s.c[p.body], p.mass);
    CHECK(s.r[p.body].mass == p.mass);
    CHECK(s.r[p.body].IsDynamic());
    CHECK((s.r[p.body].inverseInertiaLocal - expected.inverseInertiaLocal).Magnitude() == 0.f);
  }
}

TEST(newtoon_ragdoll_disable_gives_the_body_back_to_the_animation) {
  Doll s;
  const std::vector<Rigidbody> before = s.r;
  CHECK(s.doll.Enable(s.w, s.r, s.c));
  s.run(30);
  s.doll.Disable(s.w, s.r);
  CHECK(!s.doll.Active());
  for (Entity e = 1; e <= 7; ++e) {
    CHECK(s.r[e].isKinematic); CHECK(s.r[e].mass == before[e].mass); CHECK(s.r[e].inverseMass == before[e].inverseMass);
    CHECK(s.r[e].velocity.Magnitude() == 0.f);
  }
  const Vec3 p = s.t[1].position;
  s.run(60);
  CHECK((s.t[1].position - p).Magnitude() == 0.f);           // parado onde a fisica deixou
  CHECK(s.w.stats.joints == 0);
  CHECK(s.doll.Enable(s.w, s.r, s.c));                       // e pode soltar de novo
  s.run(30);
  CHECK(s.t[1].position.y < p.y);
}

TEST(newtoon_ragdoll_refuses_missing_parts_without_changing_anything) {
  Doll s;
  s.doll.parts[3].body = 99;
  CHECK(!s.doll.Enable(s.w, s.r, s.c));
  s.doll.parts[3].body = 4;
  s.doll.parts[2].parent = s.doll.parts[2].body;             // parte presa nela mesma
  s.doll.Build(s.t);
  CHECK(!s.doll.Enable(s.w, s.r, s.c));
  CHECK(s.r[1].isKinematic);
  s.run(1);
  CHECK(s.w.stats.joints == 0);
}

namespace {
// Lanca uma caixa de 5 kg em +X contra o peito e devolve se o boneco pediu para soltar.
bool struckBy(float speed, float minImpulse, RagdollStrike& hit) {
  Doll s;
  const Entity box = s.add({-3.f, 2.f, 0}, {0.1f, 0.1f, 0.1f}, 5.f, false);
  s.r[box].useGravity = false; s.r[box].linearDamping = 0.f; s.r[box].velocity = {speed, 0, 0};
  s.doll.wake.onHit = true; s.doll.wake.minImpulse = minImpulse;
  for (int i = 0; i < 120; ++i) {
    s.run(1);
    if (s.doll.Struck(s.w.GetCollisionEvents(), s.r, hit)) return true;
    s.w.ClearEvents();
  }
  return false;
}
}  // namespace

TEST(newtoon_ragdoll_wakes_only_with_a_strong_enough_hit) {
  RagdollStrike hit;
  CHECK(!struckBy(4.f, 50.f, hit));                          // 20 kg*m/s
  CHECK(struckBy(12.f, 50.f, hit));                          // 60 kg*m/s
  CHECK(std::fabs(hit.impulse.x - 60.f) < 9.f);   // empurra no sentido do golpe
}

// Dois corpos animados nao tem impulso no solver: conta o peso do boneco (61 kg) vezes a velocidade.
TEST(newtoon_ragdoll_wakes_when_an_animated_car_hits_it) {
  for (const float speed : {0.5f, 8.f}) {
    Doll s;
    const Entity car = s.add({-3.f, 1.f, 0}, {1.f, 0.8f, 1.f}, 1.f, true);
    s.doll.wake.onHit = true; s.doll.wake.minImpulse = 200.f;
    RagdollStrike hit;
    bool struck = false;
    for (int i = 1; i <= 300 && !struck; ++i) {
      s.w.MoveKinematic(s.t, s.r, car, {std::min(-3.f + speed * static_cast<float>(i) / 60.f, 0.f), 1.f, 0}, {}, 1.f / 60.f);
      s.run(1);
      struck = s.doll.Struck(s.w.GetCollisionEvents(), s.r, hit);
      s.w.ClearEvents();
    }
    CHECK(struck == (speed > 1.f));
    if (struck) CHECK(hit.impulse.x > 400.f);
  }
}

// O personagem anda com uma capsula dinamica; as partes ficam dentro dela com o colisor desligado.
TEST(newtoon_ragdoll_mover_reports_falls_only_when_asked) {
  for (const bool scenery : {false, true}) {
    Doll s;
    for (const RagdollPart& p : s.doll.parts) s.c[p.body].enabled = false;
    const Entity capsule = s.add({0, 8.f, 0}, {0.4f, 0.9f, 0.4f}, 70.f, false);
    s.doll.wake.onHit = true; s.doll.wake.onScenery = scenery; s.doll.wake.minImpulse = 300.f; s.doll.wake.mover = capsule;
    RagdollStrike hit;
    bool struck = false;
    for (int i = 0; i < 180 && !struck; ++i) {
      s.run(1);
      struck = s.doll.Struck(s.w.GetCollisionEvents(), s.r, hit);
      s.w.ClearEvents();
    }
    CHECK(struck == scenery);
    if (struck) { CHECK(hit.body == capsule); CHECK(hit.impulse.y > 300.f); }
  }
}

// O impulso do golpe chega inteiro ao boneco, sem atirar longe a parte leve que o recebeu.
TEST(newtoon_ragdoll_push_shares_the_hit) {
  Doll s;
  const Entity arm = s.doll.parts.back().body;
  CHECK(s.doll.Enable(s.w, s.r, s.c));
  s.doll.Push(s.r, {arm, {0, 0, 600.f}, {}});
  float sum = 0.f, fastest = 0.f;
  for (const RagdollPart& p : s.doll.parts) { sum += p.mass * s.r[p.body].velocity.z; fastest = std::max(fastest, s.r[p.body].velocity.z); }
  CHECK(std::fabs(sum - 600.f) < 0.5f);
  CHECK(fastest == s.r[arm].velocity.z);
  CHECK(fastest <= 3.01f * 600.f / s.doll.TotalMass());
  const std::vector<Rigidbody> before = s.r;
  s.doll.Push(s.r, {arm, {0, 600.f, 0}, {}, true});            // queda no chao: as partes batem sozinhas
  CHECK(s.r[arm].velocity.y == before[arm].velocity.y);
}

namespace {
// Boneco em pe no chao, atingido por um corpo solto que anda em -Z. Devolve o quanto a parte mais distante se afastou.
struct Crash {
  Doll s;
  Entity other = kNoEntity;
  float spread = 0.f, lowest = 9.f, rest = 9.f, fastest = 0.f;
  bool struck = false;
  Crash(float mass, float speed, bool carShape) {
    for (size_t i = 1; i < s.t.size(); ++i) s.t[i].position.y -= 0.745f;
    for (RagdollPart& p : s.doll.parts) p.anchor.y -= 0.745f;
    s.doll.Build(s.t);
    s.doll.wake.onHit = true;
    s.c[0].extents = {400.f, 0.5f, 400.f};
    other = carShape ? s.add({0, 0.9f, 4.f}, {0.9f, 0.45f, 2.f}, mass, false) : s.add({0, 1.2f, 4.f}, {0.4f, 0.4f, 0.4f}, mass, false);
    s.r[other].velocity = {0, 0, -speed}; s.r[other].linearDamping = 0.f; s.r[other].useGravity = false;
    for (int i = 0; i < 300; ++i) {
      s.w.ClearEvents();
      s.run(1);
      RagdollStrike hit;
      if (!struck && s.doll.Struck(s.w.GetCollisionEvents(), s.r, hit) && s.doll.Enable(s.w, s.r, s.c)) {
        s.doll.Push(s.r, hit);
        struck = true;
      }
      for (const RagdollPart& p : s.doll.parts) {
        const Vec3 at = s.t[p.body].position;
        spread = std::max(spread, (at - s.t[1].position).Magnitude());
        lowest = std::min(lowest, at.y);
        fastest = std::max(fastest, s.r[p.body].velocity.Magnitude());
      }
    }
    for (const RagdollPart& p : s.doll.parts) rest = std::min(rest, s.t[p.body].position.y);
  }
};
}  // namespace

// Atropelado: o boneco e jogado na velocidade do carro, inteiro e sobre o chao. Antes as juntas iam ao infinito.
TEST(newtoon_ragdoll_survives_a_heavy_crash) {
  for (const float speed : {5.f, 15.f, 28.f, 45.f}) {
    for (const bool car : {true, false}) {
      const Crash c(1300.f, speed, car);
      CHECK(c.struck);
      CHECK(c.spread < 1.6f);
      CHECK(c.lowest > -0.25f);                                // prensado por 1,3 t um braco afunda por um instante
      CHECK(c.rest > 0.04f);
      CHECK(c.fastest < speed * 3.f + 6.f);
    }
  }
}

// O carro bateu no boneco animado como numa parede: ao soltar, cada um fica com a sua parte do choque.
TEST(newtoon_ragdoll_push_gives_the_car_its_speed_back) {
  Doll s;
  const Entity car = s.add({0, 2.f, 5.f}, {0.9f, 0.5f, 2.f}, 1300.f, false);
  CHECK(s.doll.Enable(s.w, s.r, s.c));
  RagdollStrike hit;
  hit.body = s.doll.parts[0].body; hit.impulse = {0, 0, -13000.f}; hit.striker = car;   // 1300 kg a 10 m/s, parado no choque
  s.doll.Push(s.r, hit);
  float sum = 1300.f * s.r[car].velocity.z;
  for (const RagdollPart& p : s.doll.parts) sum += p.mass * s.r[p.body].velocity.z;
  CHECK(std::fabs(sum + 13000.f) < 5.f);                       // nada se perde
  CHECK(std::fabs(s.r[car].velocity.z + 9.55f) < 0.05f);       // o carro quase nao sente
}

TEST(newtoon_ragdoll_human_limits_know_each_part) {
  Doll s;
  std::vector<Vec3> centers;
  for (const RagdollPart& p : s.doll.parts) centers.push_back(s.t[p.body].position);
  ApplyHumanLimits(s.doll.parts, centers, {0, 0, -1});
  const auto& p = s.doll.parts;
  CHECK(p[1].swingLimit < p[2].swingLimit && p[1].upperAngle > p[4].upperAngle);   // cabeca abre pouco e gira bem
  CHECK(p[2].swingLimit > p[4].swingLimit);                                        // ombro abre mais que quadril
  CHECK(p[6].joint == JointType::Hinge && p[6].upperAngle > 2.f && p[6].lowerAngle > -0.1f);
  s.doll.Build(s.t);
  CHECK(s.doll.Enable(s.w, s.r, s.c));
  const JointId knee = s.doll.Joints().back();
  // Para tras o joelho dobra; para a frente ele trava.
  float back = 0.f, front = 0.f;
  for (int i = 0; i < 30; ++i) { s.r[7].AddImpulse({0, 0, 3.f}); s.run(1); back = std::max(back, s.w.GetJointState(knee).angle); }
  for (int i = 0; i < 60; ++i) { s.r[7].AddImpulse({0, 0, -3.f}); s.run(1); front = std::min(front, s.w.GetJointState(knee).angle); }
  CHECK(back > 0.4f);
  CHECK(front > -0.35f);
}
