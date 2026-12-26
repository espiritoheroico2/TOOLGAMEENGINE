// Newtoon: eixos travados (posicao e rotacao, no mundo), no 3D e no 2D.
#include "test.hpp"
#include "tool/physics/newtoon.hpp"
#include "tool/physics/newtoon_2d.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace Newtoon;

namespace {

struct Scene {
  std::vector<Transform> t;
  std::vector<Rigidbody> r;
  std::vector<Collider> c;
  PhysicsWorld w;

  Entity add(Vec3 p, Vec3 ext, float mass, uint8_t locks = 0) {
    Transform tr; tr.position = p;
    Collider co; co.type = ShapeType::Box; co.extents = ext; co.radius = ext.x;
    Rigidbody rb; SetMassFromShape(rb, co, mass); rb.lockedAxes = locks;
    t.push_back(tr); r.push_back(rb); c.push_back(co);
    return static_cast<Entity>(t.size() - 1);
  }
  void run(int steps) { for (int i = 0; i < steps; ++i) w.Simulate(t, r, c, 1.f / 60.f); }
};

float axis(const Vec3& v, int k) { return k == 0 ? v.x : k == 1 ? v.y : v.z; }

// Haste inclinada no ar, atingida fora do centro por outra caixa. Devolve o maior giro visto em cada eixo do mundo.
Vec3 hitOffCenter(uint8_t locks) {
  Scene s;
  const Entity a = s.add({0, 0, 0}, {0.3f, 0.9f, 0.2f}, 2.f, locks);
  const Entity b = s.add({0.25f, 0.7f, -2.f}, {0.2f, 0.2f, 0.2f}, 3.f);
  s.t[a].rotation = Quat{0.19f, 0.12f, 0.25f, 0.94f};
  s.t[a].rotation = s.t[a].rotation.Normalized();
  s.r[a].useGravity = s.r[b].useGravity = false;
  const Vec3 target = s.t[a].rotation.Rotate({0.2f, 0.7f, 0.f});
  s.t[b].position = {target.x, target.y, target.z - 1.f};
  s.r[b].velocity = {0.5f, -0.5f, 8.f};
  Vec3 most;
  for (int f = 0; f < 240; ++f) {
    s.run(1);
    const Vec3 v = s.r[a].angularVelocity;
    most = {std::max(most.x, std::fabs(v.x)), std::max(most.y, std::fabs(v.y)), std::max(most.z, std::fabs(v.z))};
  }
  return most;
}

}  // namespace

TEST(frozen_axis_never_rotates) {
  for (int k = 0; k < 3; ++k) CHECK(axis(hitOffCenter(static_cast<uint8_t>(kLockRotationX << k)), k) == 0.f);
  const Vec3 all = hitOffCenter(kLockRotation);
  CHECK(all.x == 0.f && all.y == 0.f && all.z == 0.f);
}

TEST(free_axes_still_rotate) {
  for (int k = 0; k < 3; ++k) {
    const Vec3 v = hitOffCenter(static_cast<uint8_t>(kLockRotationX << k));
    for (int o = 0; o < 3; ++o) if (o != k) CHECK(axis(v, o) > 0.05f);
  }
}

// Com um so eixo livre, o giro tem de sair da inercia do corpo em torno DAQUELE eixo: I = n . (I_mundo n).
// Zerar linha e coluna da inversa daria mais giro do que isso, ou seja, energia inventada.
TEST(one_free_axis_uses_the_true_inertia) {
  Scene s;
  const Entity a = s.add({0, 0, 0}, {0.1f, 1.f, 0.4f}, 2.f, kLockRotationX | kLockRotationZ);
  s.t[a].rotation = Quat{0.35f, 0.1f, 0.3f, 0.88f};
  s.t[a].rotation = s.t[a].rotation.Normalized();
  s.r[a].useGravity = false;
  s.r[a].angularDamping = 0.f;
  const Vec3 n = s.t[a].rotation.ToMat3().Transposed() * Vec3{0.f, 1.f, 0.f}, inv = s.r[a].inverseInertiaLocal;
  const float inertia = n.x * n.x / inv.x + n.y * n.y / inv.y + n.z * n.z / inv.z;
  s.r[a].AddTorque({0.f, 3.f, 0.f});
  s.run(1);
  CHECK(std::fabs(s.r[a].angularVelocity.y - 3.f / inertia / 60.f) < 1e-4f);
}

TEST(old_freeze_rotation_equals_the_three_axes) {
  Scene s;
  s.add({0, 0, 0}, {0.3f, 0.9f, 0.2f}, 2.f);
  s.r[0].freezeRotation = true;
  CHECK(s.r[0].RotationLocked(0) && s.r[0].RotationLocked(1) && s.r[0].RotationLocked(2));
}

TEST(frozen_position_holds_under_impulse) {
  for (int k = 0; k < 3; ++k) {
    Scene s;
    const Entity a = s.add({1, 2, 3}, {0.4f, 0.4f, 0.4f}, 1.f, static_cast<uint8_t>(kLockPositionX << k));
    const Entity b = s.add({-1.f, 2.1f, 3.f}, {0.3f, 0.3f, 0.3f}, 4.f);
    s.r[a].AddImpulse({3.f, 3.f, 3.f});
    s.r[b].velocity = {9.f, 0.f, 0.f};
    const float before = axis(s.t[a].position, k);
    s.run(120);
    CHECK(axis(s.t[a].position, k) == before);
    CHECK(std::fabs(axis(s.t[a].position, (k + 1) % 3) - axis(Vec3{1, 2, 3}, (k + 1) % 3)) > 0.5f);
  }
}

TEST(frozen_position_holds_with_ccd_and_far_lod) {
  Scene s;
  const Entity a = s.add({0, 5, 0}, {0.1f, 0.1f, 0.1f}, 1.f, kLockPositionZ);
  s.add({4.f, 5.f, 0.5f}, {0.05f, 3.f, 3.f}, 0.f);
  s.r[a].useCCD = true;
  s.r[a].velocity = {90.f, 0.f, 40.f};
  s.run(30);
  CHECK(s.t[a].position.z == 0.f);
  CHECK(s.t[a].position.x < 4.f);
}

TEST(frozen_axes_survive_joints) {
  Scene s;
  const Entity b = s.add({1.f, 5.f, 0.f}, {0.2f, 0.1f, 0.3f}, 1.f, kLockPositionZ | kLockRotationX);
  s.w.AddJoint(MakeJoint(JointType::BallAndSocket, kNoEntity, b, {0.f, 5.f, 0.f}, {0, 0, 1}, s.t));
  s.r[b].velocity = {0.f, 0.f, 4.f};
  float worst = 0.f, spin = 0.f, low = 5.f;
  for (int i = 0; i < 300; ++i) {
    s.run(1);
    worst = std::max(worst, std::fabs(s.t[b].position.z));
    spin = std::max(spin, std::fabs(s.r[b].angularVelocity.x));
    low = std::min(low, s.t[b].position.y);
  }
  CHECK(worst == 0.f && spin == 0.f);
  CHECK(low < 4.2f && std::isfinite(low));
}

TEST(newtoon_2d_frozen_axes_hold_under_impulse) {
  for (const uint8_t lock : {kLockPositionX, kLockPositionY, kLockRotationZ}) {
    std::vector<Transform2D> tf(2);
    std::vector<Rigidbody2D> rb(2);
    std::vector<Collider2D> col(2);
    col[0].halfExtents = {0.4f, 0.4f};
    col[1].halfExtents = {0.3f, 0.3f};
    tf[1].position = {-1.5f, 0.3f};
    for (int i = 0; i < 2; ++i) { SetMassFromShape2D(rb[i], col[i], 1.f); rb[i].useGravity = false; }
    rb[0].lockedAxes = lock;
    rb[0].velocity = {0.2f, 0.4f};
    rb[1].velocity = {8.f, -0.5f};
    PhysicsWorld2D w;
    for (int f = 0; f < 120; ++f) w.Simulate(tf, rb, col, 1.f / 60.f);
    CHECK((tf[0].position.x == 0.f) == (lock == kLockPositionX));
    CHECK((tf[0].position.y == 0.f) == (lock == kLockPositionY));
    CHECK((tf[0].rotation == 0.f) == (lock == kLockRotationZ));
  }
}
