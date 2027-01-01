// Corpo cinematico (movido pelo jogo): contato com o cenario fixo e movimento so de rotacao.
#include "test.hpp"
#include "tool/physics/newtoon.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace Newtoon;

namespace {
Entity addBody(std::vector<Transform>& t, std::vector<Rigidbody>& r, std::vector<Collider>& c, Vec3 p, Vec3 ext, float mass, bool kinematic) {
  Transform tr; tr.position = p;
  Collider co; co.extents = ext;
  Rigidbody rb; rb.isKinematic = kinematic; SetMassFromShape(rb, co, mass);
  t.push_back(tr); r.push_back(rb); c.push_back(co);
  return static_cast<Entity>(t.size() - 1);
}
}  // namespace

// Antes: contato sem nenhum lado dinamico virava um indice negativo no solver e derrubava o programa.
TEST(newtoon_kinematic_sliding_on_static_floor_is_safe) {
  std::vector<Transform> t; std::vector<Rigidbody> r; std::vector<Collider> c;
  PhysicsWorld w;
  const Entity floor = addBody(t, r, c, {0, -0.5f, 0}, {40, 0.5f, 40}, 0.f, false);
  const Entity wall = addBody(t, r, c, {-12, 0.5f, 0}, {0.5f, 0.5f, 6}, 1.f, true);
  const Entity box = addBody(t, r, c, {-9, 0.5f, 0}, {0.5f, 0.5f, 0.5f}, 1.f, false);
  bool touched = false;
  for (int i = 0; i < 120; ++i) {
    r[wall].velocity = {4.f, 0.f, 0.f};
    w.Simulate(t, r, c, 1.f / 60.f);
    const auto& events = w.GetCollisionEvents();
    for (size_t k = 0; k < events.size(); ++k) touched |= std::min(events[k].entityA, events[k].entityB) == floor && std::max(events[k].entityA, events[k].entityB) == wall;
  }
  CHECK(touched);                                          // o par continua sendo avisado ao jogo
  CHECK(std::fabs(t[wall].position.x + 4.f) < 0.05f);      // 2 s a 4 m/s
  CHECK(t[box].position.x > t[wall].position.x + 0.9f);    // e empurra o corpo dinamico
}

// Antes: so a velocidade linear contava como movimento e um ventilador ou porta giratoria nao saia do lugar.
TEST(newtoon_kinematic_spin_only_turns_the_body) {
  std::vector<Transform> t; std::vector<Rigidbody> r; std::vector<Collider> c;
  PhysicsWorld w;
  const Entity fan = addBody(t, r, c, {0, 0, 0}, {2, 0.1f, 0.1f}, 1.f, true);
  r[fan].angularVelocity = {0, 1.57079633f, 0};
  for (int i = 0; i < 60; ++i) w.Simulate(t, r, c, 1.f / 60.f);
  CHECK(std::fabs(t[fan].rotation.Rotate({1, 0, 0}).z + 1.f) < 0.01f);
}

// MoveKinematic chega na pose pedida com qualquer taxa de quadros, e a velocidade existe durante o passo.
TEST(newtoon_move_kinematic_follows_the_animation) {
  for (const float fps : {24.f, 60.f, 144.f}) {
    std::vector<Transform> t; std::vector<Rigidbody> r; std::vector<Collider> c;
    PhysicsWorld w;
    const Entity arm = addBody(t, r, c, {0, 1, 0}, {0.1f, 0.5f, 0.1f}, 1.f, true);
    float worst = 0.f, turn = 0.f;
    for (int i = 1; i <= static_cast<int>(2.f * fps); ++i) {
      const float s = static_cast<float>(i) / fps;
      const Vec3 want{std::sin(s * 3.f), 1.f, s};
      const Quat face = Quat::FromAxisAngle({0, 0, 1}, 1.2f * std::sin(s * 4.f));
      w.MoveKinematic(t, r, arm, want, face, 1.f / fps);
      w.Simulate(t, r, c, 1.f / fps);
      if (w.stats.steps == 0) continue;
      worst = std::max(worst, (t[arm].position - want).Magnitude());
      turn = std::max(turn, 1.f - std::fabs(t[arm].rotation.x * face.x + t[arm].rotation.y * face.y + t[arm].rotation.z * face.z + t[arm].rotation.w * face.w));
    }
    CHECK(worst < 1e-3f);
    CHECK(turn < 1e-5f);
  }
}

// Antes: o jogo escrevia a pose sem velocidade; o elevador saia de baixo da caixa e a zona nao via o personagem.
TEST(newtoon_move_kinematic_lifts_enters_triggers_and_stops) {
  std::vector<Transform> t; std::vector<Rigidbody> r; std::vector<Collider> c;
  PhysicsWorld w;
  const Entity lift = addBody(t, r, c, {0, 0, 0}, {1, 0.1f, 1}, 1.f, true);
  const Entity box = addBody(t, r, c, {0, 0.6f, 0}, {0.5f, 0.5f, 0.5f}, 5.f, false);
  const Entity zone = addBody(t, r, c, {0, 1.5f, 1.2f}, {0.3f, 0.2f, 0.5f}, 0.f, false);
  c[zone].isTrigger = true;
  for (int i = 0; i < 120; ++i) w.Simulate(t, r, c, 1.f / 60.f);
  CHECK(r[box].isSleeping);
  w.ClearEvents();
  bool entered = false;
  for (int i = 1; i <= 120; ++i) {
    w.MoveKinematic(t, r, lift, {0, 1.5f * static_cast<float>(std::min(i, 90)) / 90.f, 0}, {}, 1.f / 60.f);
    w.Simulate(t, r, c, 1.f / 60.f);
    for (const CollisionEvent& e : w.GetCollisionEvents()) entered |= e.trigger && std::min(e.entityA, e.entityB) == lift;
    w.ClearEvents();
  }
  CHECK(entered);
  CHECK(std::fabs(t[box].position.y - 2.1f) < 0.02f);
  CHECK(std::fabs(t[lift].position.y - 1.5f) < 1e-4f);
  CHECK(r[lift].velocity.Magnitude() == 0.f);
}

TEST(newtoon_move_kinematic_teleports_when_the_jump_is_too_fast) {
  std::vector<Transform> t; std::vector<Rigidbody> r; std::vector<Collider> c;
  PhysicsWorld w;
  const Entity hero = addBody(t, r, c, {0, 0, 0}, {0.5f, 0.5f, 0.5f}, 1.f, true);
  const Entity box = addBody(t, r, c, {25, 0, 0}, {0.5f, 0.5f, 0.5f}, 1.f, false);
  r[box].useGravity = false;
  w.Simulate(t, r, c, 1.f / 60.f);
  w.MoveKinematic(t, r, hero, {50, 0, 0}, {}, 1.f / 60.f);
  CHECK(t[hero].position.x == 50.f);
  CHECK(r[hero].velocity.Magnitude() == 0.f);
  for (int i = 0; i < 10; ++i) w.Simulate(t, r, c, 1.f / 60.f);
  CHECK(std::fabs(t[box].position.x - 25.f) < 1e-3f);        // nada no caminho foi empurrado
}

// Partes de um personagem animado: nao custam par entre si nem com o chao, mas raio, corpo solto e trigger acertam.
TEST(newtoon_animated_group_skips_only_the_useless_pairs) {
  std::vector<Transform> t; std::vector<Rigidbody> r; std::vector<Collider> c;
  PhysicsWorld w;
  (void)addBody(t, r, c, {0, -0.5f, 0}, {20, 0.5f, 20}, 0.f, false);              // chao
  const Entity arm = addBody(t, r, c, {0, 0.4f, 0}, {0.5f, 0.5f, 0.5f}, 1.f, true);
  const Entity chest = addBody(t, r, c, {0.6f, 0.4f, 0}, {0.5f, 0.5f, 0.5f}, 1.f, true);
  const Entity other = addBody(t, r, c, {5, 0.4f, 0}, {0.5f, 0.5f, 0.5f}, 1.f, true);
  const auto step = [&] { for (const Entity e : {arm, chest, other}) r[e].velocity = {0.01f, 0, 0}; w.Simulate(t, r, c, 1.f / 60.f); };
  step();
  CHECK(w.stats.pairs >= 4);                                                       // sem grupo: chao x 3 e braco x tronco
  r[arm].animatedGroup = r[chest].animatedGroup = 7;
  r[other].animatedGroup = 8;
  step();
  CHECK(w.stats.pairs == 0);
  CHECK(w.Raycast({0, 5, 0}, {0, -1, 0}, 10.f).entity == arm);
  t[other].position = {-0.7f, 0.4f, 0};                                            // outro personagem encosta: ainda e par
  w.NotifyBodyChanged(other);
  step();
  CHECK(w.stats.pairs >= 1);
  r[arm].animatedHitSpeed = 2.f;
  step();
  CHECK(w.stats.pairs >= 1);                                                       // o outro cai com qualquer toque
  r[other].animatedHitSpeed = 3.f;
  step();
  CHECK(w.stats.pairs == 0);                                                       // devagar demais para derrubar qualquer um
  for (const Entity e : {arm, chest, other}) r[e].velocity = {e == other ? 2.5f : 0.01f, 0, 0};
  w.Simulate(t, r, c, 1.f / 60.f);
  CHECK(w.stats.pairs >= 1);                                                       // golpe de verdade
  const Entity ball = addBody(t, r, c, {0.6f, 1.2f, 0}, {0.4f, 0.4f, 0.4f}, 1.f, false);
  for (int i = 0; i < 60; ++i) step();
  CHECK(t[ball].position.y > 0.8f);                                                // parou em cima do tronco
  const Entity zone = addBody(t, r, c, {0.f, 0.4f, 0}, {1, 1, 1}, 0.f, false);     // zona parada
  c[zone].isTrigger = true;
  bool entered = false;
  for (int i = 0; i < 3; ++i) {
    step();
    const auto& events = w.GetCollisionEvents();
    for (size_t k = 0; k < events.size(); ++k) entered |= events[k].trigger && std::min(events[k].entityA, events[k].entityB) == arm;
  }
  CHECK(entered);                                                                  // trigger continua avisando
}
