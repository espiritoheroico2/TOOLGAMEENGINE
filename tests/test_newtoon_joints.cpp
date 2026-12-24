// Juntas da Newtoon: fixa, dobradica e bola, dentro do solver do PhysicsWorld.
#include "test.hpp"
#include "tool/core/parallel.hpp"
#include "tool/physics/newtoon.hpp"

#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

using namespace Newtoon;

namespace {

constexpr float kPi = 3.14159265f;

struct Scene {
  std::vector<Transform> t;
  std::vector<Rigidbody> r;
  std::vector<Collider> c;
  PhysicsWorld w;

  Entity add(Vec3 p, Vec3 ext, float mass, ShapeType s = ShapeType::Box) {
    Transform tr; tr.position = p;
    Collider co; co.type = s; co.extents = ext; co.radius = ext.x;
    Rigidbody rb; SetMassFromShape(rb, co, mass);
    t.push_back(tr); r.push_back(rb); c.push_back(co);
    return static_cast<Entity>(t.size() - 1);
  }
  Joint joint(JointType type, Entity a, Entity b, Vec3 anchor, Vec3 axis = {0, 0, 1}) const { return MakeJoint(type, a, b, anchor, axis, t); }
  void run(int steps) { for (int i = 0; i < steps; ++i) w.Simulate(t, r, c, 1.f / 60.f); }
  Vec3 point(Entity e, Vec3 local) const { return t[e].position + t[e].rotation.Rotate(local); }
  // Distancia entre os dois lados da ancora, no mundo.
  float gap(JointId id) const {
    const Joint& j = *w.GetJoint(id);
    const Vec3 a = j.bodyA == kNoEntity ? j.anchorPointA : point(j.bodyA, j.anchorPointA);
    const Vec3 b = j.bodyB == kNoEntity ? j.anchorPointB : point(j.bodyB, j.anchorPointB);
    return (a - b).Magnitude();
  }
  float energy(Entity e) const {
    const Vec3 w2 = t[e].rotation.ToMat3().Transposed() * r[e].angularVelocity, i = r[e].inverseInertiaLocal;
    return 0.5f * r[e].mass * r[e].velocity.SqrMagnitude() + 9.81f * r[e].mass * t[e].position.y +
           0.5f * (w2.x * w2.x / i.x + w2.y * w2.y / i.y + w2.z * w2.z / i.z);
  }
};

}  // namespace

TEST(newtoon_joint_ball_pendulum_keeps_length_and_energy) {
  Scene s;
  const Entity b = s.add({1.f, 5.f, 0.f}, {0.1f, 0.1f, 0.1f}, 1.f);
  s.r[b].linearDamping = s.r[b].angularDamping = 0.f;
  const JointId id = s.w.AddJoint(s.joint(JointType::BallAndSocket, kNoEntity, b, {0.f, 5.f, 0.f}));
  CHECK(id != kNoJoint);
  const float e0 = s.energy(b);
  float worst = 0.f, lowest = 5.f, maxE = e0;
  for (int i = 0; i < 600; ++i) {
    s.run(1);
    worst = std::max(worst, s.gap(id));
    lowest = std::min(lowest, s.t[b].position.y);
    maxE = std::max(maxE, s.energy(b));
  }
  CHECK(worst < 0.02f);
  CHECK(lowest < 4.02f);                       // passou por baixo do pino
  CHECK(maxE < e0 + 0.05f * 9.81f);            // nao ganha energia (5% da queda)
  CHECK(s.energy(b) > e0 - 0.35f * 9.81f);     // nem para sozinho
}

TEST(newtoon_joint_fixed_holds_a_cantilever) {
  Scene s;
  Entity prev = kNoEntity;
  std::vector<JointId> ids;
  for (int i = 0; i < 4; ++i) {
    const Entity e = s.add({0.5f + static_cast<float>(i), 5.f, 0.f}, {0.5f, 0.1f, 0.1f}, 1.f);
    ids.push_back(s.w.AddJoint(s.joint(JointType::Fixed, prev, e, {static_cast<float>(i), 5.f, 0.f})));
    prev = e;
  }
  s.run(300);
  for (JointId id : ids) CHECK(s.gap(id) < 0.01f);
  CHECK(s.point(prev, {0.5f, 0, 0}).y > 4.6f);   // a ponta de 4 m cede menos de 10%
}

TEST(newtoon_joint_hinge_only_turns_on_its_axis) {
  Scene s;
  const Entity door = s.add({0.5f, 1.f, 0.f}, {0.5f, 1.f, 0.05f}, 10.f);
  const JointId id = s.w.AddJoint(s.joint(JointType::Hinge, kNoEntity, door, {0.f, 1.f, 0.f}, {0, 1, 0}));
  s.r[door].AddImpulse({0.f, 0.f, 20.f});
  float swing = 0.f;
  for (int i = 0; i < 240; ++i) {
    s.run(1);
    CHECK(s.t[door].rotation.Rotate({0, 1, 0}).y > 0.9995f);   // menos de 2 graus de inclinacao
    CHECK(std::fabs(s.t[door].position.y - 1.f) < 0.01f);
    swing = std::max(swing, std::fabs(s.w.GetJointState(id).angle));
  }
  CHECK(swing > 1.f);
  CHECK(s.gap(id) < 0.01f);
}

TEST(newtoon_joint_hinge_limit_stops_the_swing) {
  Scene s;
  const Entity arm = s.add({0.5f, 5.f, 0.f}, {0.5f, 0.05f, 0.05f}, 2.f);
  Joint j = s.joint(JointType::Hinge, kNoEntity, arm, {0.f, 5.f, 0.f}, {0, 0, 1});
  j.enableLimit = true; j.lowerAngle = -0.5f; j.upperAngle = 0.25f;
  const JointId id = s.w.AddJoint(j);
  float lo = 0.f;
  for (int i = 0; i < 240; ++i) { s.run(1); lo = std::min(lo, s.w.GetJointState(id).angle); }
  CHECK(lo > -0.56f);
  CHECK(std::fabs(s.w.GetJointState(id).angle + 0.5f) < 0.03f);   // descansa no limite de baixo
  s.r[arm].gravity = {0.f, 9.81f, 0.f}; s.r[arm].overrideGravity = true; s.r[arm].WakeUp(); s.w.NotifyBodyAwake(arm);
  s.run(240);
  CHECK(std::fabs(s.w.GetJointState(id).angle - 0.25f) < 0.03f);
}

TEST(newtoon_joint_hinge_motor_reaches_speed_and_respects_torque) {
  Scene s;
  s.w.gravity = {};
  const Entity fan = s.add({0, 0, 0}, {1.f, 0.05f, 0.05f}, 3.f), weak = s.add({0, 5, 0}, {1.f, 0.05f, 0.05f}, 3.f);
  Joint j = s.joint(JointType::Hinge, kNoEntity, fan, {0, 0, 0}, {0, 0, 1});
  j.enableMotor = true; j.motorSpeed = 4.f; j.maxMotorTorque = 100.f;
  s.w.AddJoint(j);
  Joint k = s.joint(JointType::Hinge, kNoEntity, weak, {0, 5, 0}, {0, 0, 1});
  k.enableMotor = true; k.motorSpeed = 4.f; k.maxMotorTorque = 0.1f;
  s.r[weak].angularDamping = 0.f;
  s.w.AddJoint(k);
  s.run(60);
  CHECK(std::fabs(s.r[fan].angularVelocity.z - 4.f) < 0.05f);
  const float expected = 0.1f * s.r[weak].inverseInertiaLocal.z;   // 1 s de torque constante
  CHECK(std::fabs(s.r[weak].angularVelocity.z - expected) < 0.05f * expected);
}

TEST(newtoon_joint_ball_limits_swing_and_twist) {
  Scene s;
  s.w.gravity = {};
  const Entity b = s.add({0.f, 0.5f, 0.f}, {0.1f, 0.5f, 0.1f}, 1.f);
  Joint j = s.joint(JointType::BallAndSocket, kNoEntity, b, {0, 0, 0}, {0, 1, 0});
  j.enableLimit = true; j.swingLimit = 0.5f; j.lowerAngle = -0.3f; j.upperAngle = 0.3f;
  const JointId id = s.w.AddJoint(j);
  float swing = 0.f, twist = 0.f;
  for (int i = 0; i < 300; ++i) {
    s.r[b].AddTorque({3.f, 0.05f, 2.f});
    s.run(1);
    swing = std::max(swing, std::acos(std::clamp(s.t[b].rotation.Rotate({0, 1, 0}).y, -1.f, 1.f)));
    twist = std::max(twist, std::fabs(s.w.GetJointState(id).angle));
  }
  CHECK(swing > 0.45f); CHECK(swing < 0.56f);
  CHECK(twist > 0.25f); CHECK(twist < 0.36f);
}

TEST(newtoon_joint_chain_does_not_stretch) {
  Scene s;
  Entity prev = kNoEntity;
  std::vector<JointId> ids;
  for (int i = 0; i < 12; ++i) {
    const Entity e = s.add({0.25f + 0.5f * static_cast<float>(i), 10.f, 0.f}, {0.25f, 0.05f, 0.05f}, 1.f);
    ids.push_back(s.w.AddJoint(s.joint(JointType::BallAndSocket, prev, e, {0.5f * static_cast<float>(i), 10.f, 0.f})));
    prev = e;
  }
  float worst = 0.f;
  for (int i = 0; i < 600; ++i) { s.run(1); for (JointId id : ids) worst = std::max(worst, s.gap(id)); }
  CHECK(worst < 0.05f);                                         // elo de 0,5 m, no pior momento do chicote
  CHECK(s.t[prev].position.IsFinite());
  CHECK(s.t[prev].position.y < 6.f);
}

TEST(newtoon_joint_conserves_momentum) {
  Scene s;
  s.w.gravity = {};
  const Entity a = s.add({0, 0, 0}, {0.5f, 0.2f, 0.2f}, 2.f), b = s.add({1, 0, 0}, {0.5f, 0.2f, 0.2f}, 3.f);
  s.r[a].linearDamping = s.r[b].linearDamping = 0.f;
  s.w.AddJoint(s.joint(JointType::BallAndSocket, a, b, {0.5f, 0, 0}));
  s.r[a].velocity = {0.f, 3.f, 0.f}; s.r[b].velocity = {1.f, 0.f, -2.f};
  const Vec3 p0 = s.r[a].velocity * 2.f + s.r[b].velocity * 3.f;
  s.run(300);
  CHECK((s.r[a].velocity * 2.f + s.r[b].velocity * 3.f - p0).Magnitude() < 0.01f);
}

TEST(newtoon_joint_connected_bodies_collide_only_when_asked) {
  for (const bool collide : {false, true}) {
    Scene s;
    s.w.gravity = {};
    const Entity a = s.add({0, 0, 0}, {0.5f, 0.5f, 0.5f}, 1.f), b = s.add({0.8f, 0, 0}, {0.5f, 0.5f, 0.5f}, 1.f);
    Joint j = s.joint(JointType::BallAndSocket, a, b, {0.4f, 0, 0});
    j.collideConnected = collide;
    const JointId id = s.w.AddJoint(j);
    s.run(5);
    CHECK((s.w.stats.contacts > 0) == collide);
    CHECK(s.w.RemoveJoint(id));
    s.run(2);
    CHECK(s.w.stats.contacts > 0);   // sem a junta os corpos voltam a colidir
  }
}

TEST(newtoon_joint_group_sleeps_and_wakes_together) {
  Scene s;
  s.add({0, -0.5f, 0}, {20, 0.5f, 20}, 0.f);
  const Entity a = s.add({0, 0.5f, 0}, {0.5f, 0.5f, 0.5f}, 1.f), b = s.add({1.2f, 0.5f, 0}, {0.5f, 0.5f, 0.5f}, 1.f),
               far = s.add({2.4f, 0.5f, 0}, {0.5f, 0.5f, 0.5f}, 1.f);
  s.w.AddJoint(s.joint(JointType::Hinge, a, b, {0.6f, 0.5f, 0}, {0, 1, 0}));
  Joint j = s.joint(JointType::Hinge, b, far, {1.8f, 0.5f, 0}, {0, 1, 0});
  const JointId id = s.w.AddJoint(j);
  s.run(240);
  CHECK(s.r[a].isSleeping); CHECK(s.r[b].isSleeping); CHECK(s.r[far].isSleeping);
  s.r[a].AddImpulse({0, 0, 3.f}); s.w.NotifyBodyAwake(a);
  s.run(1);
  CHECK(!s.r[b].isSleeping); CHECK(!s.r[far].isSleeping);
  s.run(600);
  CHECK(s.r[a].isSleeping); CHECK(s.r[far].isSleeping);
  j = *s.w.GetJoint(id);
  j.enableMotor = true; j.motorSpeed = 1.f; j.maxMotorTorque = 50.f;
  CHECK(s.w.SetJoint(id, j));                  // ligar o motor acorda o grupo
  s.run(30);
  CHECK(!s.r[far].isSleeping);
  CHECK(std::fabs(s.w.GetJointState(id).angle) > 0.1f);
}

TEST(newtoon_joint_breaks_above_its_force) {
  Scene s;
  const Entity light = s.add({0, 5, 0}, {0.2f, 0.2f, 0.2f}, 1.f), heavy = s.add({3, 5, 0}, {0.2f, 0.2f, 0.2f}, 10.f);
  Joint a = s.joint(JointType::BallAndSocket, kNoEntity, light, {0, 5.2f, 0}), b = s.joint(JointType::BallAndSocket, kNoEntity, heavy, {3, 5.2f, 0});
  a.breakForce = b.breakForce = 50.f;          // 1 kg pesa 9,8 N; 10 kg pesam 98 N
  const JointId ia = s.w.AddJoint(a), ib = s.w.AddJoint(b);
  int broken = 0;
  for (int i = 0; i < 60; ++i) { s.run(1); broken += s.w.stats.brokenJoints; }
  CHECK(broken == 1);
  CHECK(!s.w.GetJointState(ia).broken); CHECK(s.w.GetJointState(ib).broken);
  CHECK(std::fabs(s.w.GetJointState(ia).force - 9.81f) < 0.5f);
  CHECK(s.t[light].position.y > 4.95f); CHECK(s.t[heavy].position.y < 3.f);
}

TEST(newtoon_joint_rejects_bad_data) {
  Scene s;
  const Entity a = s.add({0, 5, 0}, {0.2f, 0.2f, 0.2f}, 1.f), b = s.add({1, 5, 0}, {0.2f, 0.2f, 0.2f}, 1.f);
  const Joint good = s.joint(JointType::Hinge, a, b, {0.5f, 5, 0});
  auto refused = [&](auto edit) { Joint j = good; edit(j); return s.w.AddJoint(j) == kNoJoint && !s.w.LastError().empty(); };
  const float nan = std::numeric_limits<float>::quiet_NaN();
  CHECK(refused([](Joint& j) { j.bodyB = j.bodyA; }));
  CHECK(refused([](Joint& j) { j.bodyA = j.bodyB = kNoEntity; }));
  CHECK(refused([&](Joint& j) { j.anchorPointA.x = nan; }));
  CHECK(refused([](Joint& j) { j.hingeAxis = {}; }));
  CHECK(refused([](Joint& j) { j.enableLimit = true; j.lowerAngle = 1.f; j.upperAngle = -1.f; }));
  CHECK(refused([](Joint& j) { j.enableMotor = true; j.maxMotorTorque = -1.f; }));
  Joint outside = good; outside.bodyB = 999;   // o corpo pode ainda nao existir: a junta espera
  const JointId wait = s.w.AddJoint(outside);
  CHECK(wait != kNoJoint);
  s.run(10);
  CHECK(s.w.stats.joints == 0);
  CHECK(s.w.RemoveJoint(wait));
  CHECK(!s.w.RemoveJoint(wait));               // id antigo nao vale mais
  const JointId fresh = s.w.AddJoint(good);
  CHECK(fresh != wait); CHECK(s.w.GetJoint(wait) == nullptr); CHECK(s.w.GetJoint(fresh) != nullptr);
  s.run(1);
  CHECK(s.w.stats.joints == 1);
  CHECK(s.w.RemoveJointsOf(a) == 1u);
  s.run(1);
  CHECK(s.w.stats.joints == 0);
}

TEST(newtoon_joint_moves_with_a_kinematic_body) {
  Scene s;
  s.w.gravity = {};
  const Entity k = s.add({0, 0, 0}, {0.2f, 0.2f, 0.2f}, 1.f), b = s.add({1, 0, 0}, {0.2f, 0.2f, 0.2f}, 1.f);
  s.r[k].isKinematic = true; s.r[k].SetMass(1.f);
  const JointId id = s.w.AddJoint(s.joint(JointType::Fixed, k, b, {0.5f, 0, 0}));
  s.run(120);
  CHECK(s.r[b].isSleeping);
  s.r[k].angularVelocity = {0, 0, kPi / 2.f};  // so gira: um quarto de volta em 1 s
  s.w.NotifyBodyKinematic(k);
  s.run(60);
  CHECK(s.gap(id) < 0.03f);
  CHECK(std::fabs(s.t[b].position.y - 1.f) < 0.06f);
}

TEST(newtoon_joint_survives_simulation_lod) {
  Scene s;
  s.w.simLod.enabled = true; s.w.simLod.fullRadius = 3.f; s.w.simLod.reducedRadius = 6.f; s.w.simLod.proxyRadius = 50.f;
  std::vector<JointId> ids;
  for (int c = 0; c < 3; ++c) {                // um perto, um na borda e um na faixa mais distante
    const float x = static_cast<float>(c) * 5.f;
    Entity prev = kNoEntity;
    for (int i = 0; i < 4; ++i) {
      const Entity e = s.add({x + 0.5f + static_cast<float>(i), 0.f, 0.f}, {0.4f, 0.1f, 0.1f}, 1.f);
      ids.push_back(s.w.AddJoint(s.joint(JointType::BallAndSocket, prev, e, {x + static_cast<float>(i), 0.f, 0.f})));
      prev = e;
    }
  }
  float worst = 0.f;
  for (int i = 0; i < 400; ++i) { s.run(1); for (JointId id : ids) worst = std::max(worst, s.gap(id)); }
  CHECK(worst < 0.15f);
}

TEST(newtoon_joints_in_a_pile_are_deterministic_and_hold) {
  auto pile = [](size_t threads, float* worst) {
    tool::ParallelPool::get().setMaxActiveThreads(threads);
    Scene s;
    s.add({0, -0.5f, 0}, {30, 0.5f, 30}, 0.f);
    std::vector<JointId> ids;
    for (int i = 0; i < 80; ++i) {
      const Vec3 p{static_cast<float>(i % 4) * 0.7f, 1.f + static_cast<float>(i / 8) * 0.8f, static_cast<float>(i / 4 % 2) * 0.7f};
      const Entity a = s.add(p, {0.3f, 0.3f, 0.3f}, 1.f), b = s.add(p + Vec3{0.f, 0.35f, 0.3f}, {0.15f, 0.15f, 0.3f}, 0.5f);
      ids.push_back(s.w.AddJoint(s.joint(static_cast<JointType>(i % 3), a, b, p + Vec3{0.f, 0.3f, 0.f}, {1, 0, 0})));
    }
    s.run(240);
    tool::ParallelPool::get().setMaxActiveThreads(0);
    if (worst) for (JointId id : ids) *worst = std::max(*worst, s.gap(id));
    std::vector<float> out;
    for (const Transform& x : s.t) out.insert(out.end(), {x.position.x, x.position.y, x.position.z, x.rotation.x, x.rotation.y, x.rotation.z, x.rotation.w});
    return out;
  };
  float worst = 0.f;
  const auto one = pile(1, &worst), many = pile(0, nullptr);
  CHECK(std::memcmp(one.data(), many.data(), one.size() * sizeof(float)) == 0);
  CHECK(worst < 0.03f);
}
