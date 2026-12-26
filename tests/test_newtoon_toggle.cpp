// Corpo desligado e religado com o mundo andando, foco de colisao com varias cameras e colisor com medida invalida.
#include "test.hpp"
#include "tool/physics/newtoon.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using namespace Newtoon;

namespace {
struct Scene {
  PhysicsWorld w;
  std::vector<Transform> t;
  std::vector<Rigidbody> r;
  std::vector<Collider> c;
  Entity box(Vec3 p, float mass, Vec3 ext = {0.5f, 0.5f, 0.5f}) {
    Transform tr; tr.position = p;
    Collider co; co.extents = ext;
    Rigidbody rb; SetMassFromShape(rb, co, mass);
    t.push_back(tr); r.push_back(rb); c.push_back(co);
    return static_cast<Entity>(t.size() - 1);
  }
  void run(int frames) { for (int i = 0; i < frames; ++i) w.Simulate(t, r, c, 1.f / 60.f); }
};
}  // namespace

TEST(newtoon_disabled_body_lets_go_and_comes_back) {
  Scene s;
  const Entity base = s.box({0, -1.f, 0}, 0.f, {3.f, 0.5f, 3.f});
  const Entity top = s.box({0, 0.f, 0}, 1.f);
  s.run(240);
  CHECK(s.r[top].isSleeping);
  std::vector<Entity> woken;
  s.w.SetBodyEnabled(s.r, s.c, base, false, &woken);
  CHECK(woken.size() == 1 && woken[0] == top);
  CHECK(!s.w.Raycast({5.f, -1.f, 0.f}, {-1.f, 0.f, 0.f}, 10.f).hit);
  s.run(60);
  CHECK(s.t[top].position.y < -2.f);                       // sem a base, a caixa cai

  s.w.SetBodyEnabled(s.r, s.c, base, true);
  const Entity other = s.box({0, 3.f, 0}, 1.f);            // corpo novo com o mundo andando
  s.run(240);
  CHECK(std::fabs(s.t[other].position.y) < 0.05f);         // a base voltou no mesmo lugar e segura
}

TEST(newtoon_disabled_dynamic_body_keeps_mass_and_joint) {
  Scene s;
  const Entity a = s.box({0, 0.f, 0}, 0.f, {0.1f, 0.1f, 0.1f});
  const Entity b = s.box({0, -2.f, 0}, 3.f);
  CHECK(s.w.AddJoint(MakeJoint(JointType::BallAndSocket, a, b, {0, 0, 0}, {0, 0, 1}, s.t)) != kNoJoint);
  s.run(10);
  const float inverseMass = s.r[b].inverseMass;
  s.w.SetBodyEnabled(s.r, s.c, b, false);
  const float y = s.t[b].position.y;
  s.run(60);
  CHECK(s.t[b].position.y == y);                           // desligado nao cai
  s.w.SetBodyEnabled(s.r, s.c, b, true);
  s.run(120);
  CHECK(s.r[b].inverseMass == inverseMass);
  CHECK(std::fabs(s.t[b].position.y + 2.f) < 0.05f);       // a junta continua segurando
  s.w.SetBodyEnabled(s.r, s.c, a, false);                  // some a ancora: quem pende dela cai
  s.run(60);
  CHECK(s.t[b].position.y < -4.f);
}

TEST(newtoon_invalid_collider_is_reported) {
  Scene s;
  s.box({0, 0.f, 0}, 1.f);
  s.run(1);
  CHECK(s.w.LastError().empty());
  s.box({3.f, 0.f, 0}, 1.f, {std::numeric_limits<float>::quiet_NaN(), 0.5f, 0.5f});
  s.run(1);
  CHECK(!HasFiniteSize(s.c[1]) && HasFiniteSize(s.c[0]));
  CHECK(!s.w.LastError().empty());
}

TEST(newtoon_collision_focus_uses_the_nearest_camera) {
  Scene s;
  std::vector<Vec3> pts;
  for (int i = 0; i < 60; ++i) {
    const float u = -1.f + 2.f * (static_cast<float>(i) + 0.5f) / 60.f, a = 2.399963f * static_cast<float>(i), k = std::sqrt(1.f - u * u);
    pts.push_back({0.5f * k * std::cos(a), 0.5f * u, 0.5f * k * std::sin(a)});
  }
  auto lods = GlobalHullCache().GetLods(&s, pts.size(), s.w.collisionLod, [&] { return pts; });
  CHECK(lods && lods->Max());
  s.box({200.f, 0, 0}, 0.f);
  s.c[0].type = ShapeType::CustomConvex; s.c[0].hull = lods->Max(); s.c[0].hullLods = lods.get();
  const Vec3 far1{0, 0, 0}, near1{198.f, 0, 0};
  s.w.setCollisionFocus(far1);
  s.w.Rebuild(s.t, s.r, s.c);
  const size_t coarse = s.w.ActiveHullPoints(0);
  const Vec3 both[2] = {far1, near1};
  s.w.setCollisionFocus(both, 2);
  s.w.Rebuild(s.t, s.r, s.c);
  CHECK(s.w.ActiveHullPoints(0) > coarse);
}
