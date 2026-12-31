// Consultas com volume da Newtoon: SphereCast e BoxCast em 3D, CircleCast e BoxCast em 2D.
#include "test.hpp"
#include "tool/physics/newtoon.hpp"

#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

using namespace Newtoon;

namespace {

bool Near(float a, float b, float tol = 2e-3f) { return std::fabs(a - b) <= tol; }
bool Near(const Vec3& a, const Vec3& b, float tol = 2e-3f) { return (a - b).Magnitude() <= tol; }
bool Near(const Vec2& a, const Vec2& b, float tol = 2e-3f) { return (a - b).Magnitude() <= tol; }

struct Scene3D {
  std::vector<Transform> tf;
  std::vector<Rigidbody> rb;
  std::vector<Collider> col;
  PhysicsWorld world;
  Collider& Add(ShapeType type, Vec3 at, Quat rot = {}) {
    tf.emplace_back();
    tf.back().position = at;
    tf.back().rotation = rot;
    rb.emplace_back();
    rb.back().SetMass(0.f);
    col.emplace_back();
    col.back().type = type;
    return col.back();
  }
  void Build() { world.Rebuild(tf, rb, col); }
};

struct Scene2D {
  std::vector<Transform2D> tf;
  std::vector<Rigidbody2D> rb;
  std::vector<Collider2D> col;
  PhysicsWorld2D world;
  Collider2D& Add(ShapeType2D type, Vec2 at, float rot = 0.f) {
    tf.emplace_back();
    tf.back().position = at;
    tf.back().rotation = rot;
    rb.emplace_back();
    rb.back().SetMass(0.f);
    col.emplace_back();
    col.back().type = type;
    return col.back();
  }
  void Build() { world.Rebuild(tf, rb, col); }
};

const Quat kIdentity{};
constexpr float kPi = 3.14159265f;

}  // namespace

TEST(newtoon_sphere_cast_exact) {
  Scene3D s;
  s.Add(ShapeType::Sphere, {0.f, 0.f, 0.f}).radius = 1.f;
  s.Add(ShapeType::Box, {10.f, 0.f, 0.f}).extents = {1.f, 1.f, 1.f};
  Collider& cyl = s.Add(ShapeType::Cylinder, {20.f, 0.f, 0.f});
  cyl.radius = 1.f;
  cyl.halfHeight = 2.f;
  s.Build();
  RaycastHit h = s.world.SphereCast({-5.f, 0.f, 0.f}, 0.5f, {2.f, 0.f, 0.f}, 50.f);
  CHECK(h.hit && h.entity == 0 && Near(h.distance, 3.5f) && Near(h.point, {-1.f, 0.f, 0.f}) && Near(h.normal, {-1.f, 0.f, 0.f}));
  h = s.world.SphereCast({10.f, 5.f, 0.f}, 0.5f, {0.f, -1.f, 0.f}, 50.f);
  CHECK(h.hit && h.entity == 1 && Near(h.distance, 3.5f) && Near(h.normal, {0.f, 1.f, 0.f}) && Near(h.point.y, 1.f));
  // Quina da caixa: a esfera de raio 0,5 desce com o centro 0,3 para fora da lateral.
  h = s.world.SphereCast({11.3f, 5.f, 0.f}, 0.5f, {0.f, -1.f, 0.f}, 50.f);
  CHECK(h.hit && Near(h.distance, 5.f - 1.f - 0.4f) && Near(h.normal, {0.6f, 0.8f, 0.f}) && Near(h.point, {11.f, 1.f, 0.f}));
  h = s.world.SphereCast({20.f, 0.3f, 8.f}, 0.5f, {0.f, 0.f, -1.f}, 50.f);
  CHECK(h.hit && h.entity == 2 && Near(h.distance, 6.5f) && Near(h.normal, {0.f, 0.f, 1.f}));
  CHECK(!s.world.SphereCast({-5.f, 1.6f, 0.f}, 0.5f, {1.f, 0.f, 0.f}, 4.9f).hit);
  CHECK(!s.world.SphereCast({-5.f, 0.f, 0.f}, 0.5f, {1.f, 0.f, 0.f}, 3.4f).hit);
  CHECK(!s.world.SphereCast({-5.f, 0.f, 0.f}, 0.5f, {-1.f, 0.f, 0.f}, 50.f).hit);
}

TEST(newtoon_box_cast_exact) {
  Scene3D s;
  s.Add(ShapeType::Box, {0.f, 0.f, 0.f}).extents = {5.f, 1.f, 5.f};
  s.Add(ShapeType::Sphere, {20.f, 0.f, 0.f}).radius = 1.f;
  s.Build();
  const Vec3 half{0.5f, 0.5f, 0.5f}, down{0.f, -1.f, 0.f};
  RaycastHit h = s.world.BoxCast({1.f, 6.f, 1.f}, half, kIdentity, down, 50.f);
  CHECK(h.hit && h.entity == 0 && Near(h.distance, 4.5f) && Near(h.normal, {0.f, 1.f, 0.f}) && Near(h.point.y, 1.f));
  // Virada 45 graus, a caixa encosta a aresta antes: meia diagonal no lugar de meia altura.
  h = s.world.BoxCast({1.f, 6.f, 1.f}, half, Quat::FromAxisAngle({0.f, 0.f, 1.f}, kPi / 4.f), down, 50.f);
  CHECK(h.hit && Near(h.distance, 5.f - std::sqrt(0.5f)) && Near(h.normal, {0.f, 1.f, 0.f}) && Near(h.point, {1.f, 1.f, h.point.z}));
  h = s.world.BoxCast({20.f, 6.f, 0.f}, half, kIdentity, down, 50.f);
  CHECK(h.hit && h.entity == 1 && Near(h.distance, 4.5f) && Near(h.point, {20.f, 1.f, 0.f}));
}

TEST(newtoon_cast_start_inside_filter_and_bad_input) {
  Scene3D s;
  s.Add(ShapeType::Box, {0.f, 0.f, 0.f}).extents = {1.f, 1.f, 1.f};
  Collider& wall = s.Add(ShapeType::Box, {5.f, 0.f, 0.f});
  wall.layer = 3;
  Collider& zone = s.Add(ShapeType::Box, {3.f, 0.f, 0.f});
  zone.isTrigger = true;
  zone.extents = {0.1f, 1.f, 1.f};
  s.Build();
  const Vec3 dir{1.f, 0.f, 0.f};
  RaycastHit h = s.world.SphereCast({0.f, 0.f, 0.f}, 0.25f, dir, 50.f);
  CHECK(h.hit && h.inside && h.entity == 0 && h.distance == 0.f && Near(h.normal, {-1.f, 0.f, 0.f}));
  RaycastFilter f;
  f.ignoreBackface = true;
  h = s.world.SphereCast({0.f, 0.f, 0.f}, 0.25f, dir, 50.f, f);
  CHECK(h.hit && !h.inside && h.entity == 2);
  f.triggers = QueryTriggerInteraction::Ignore;
  h = s.world.SphereCast({0.f, 0.f, 0.f}, 0.25f, dir, 50.f, f);
  CHECK(h.hit && h.entity == 1 && Near(h.distance, 4.25f));
  f.layerMask = ~(1u << 3);
  CHECK(!s.world.SphereCast({0.f, 0.f, 0.f}, 0.25f, dir, 50.f, f).hit);
  // Caixa apoiada anda de lado sem bater no chao em que esta.
  CHECK(!s.world.BoxCast({0.f, 1.5f, 0.f}, {0.5f, 0.5f, 0.5f}, kIdentity, dir, 0.4f).hit);
  const float nan = std::nanf("");
  CHECK(!s.world.SphereCast({nan, 0.f, 0.f}, 0.25f, dir, 50.f).hit);
  CHECK(!s.world.SphereCast({-5.f, 0.f, 0.f}, -1.f, dir, 50.f).hit);
  CHECK(!s.world.SphereCast({-5.f, 0.f, 0.f}, nan, dir, 50.f).hit);
  CHECK(!s.world.BoxCast({-5.f, 0.f, 0.f}, {0.f, 1.f, 1.f}, kIdentity, dir, 50.f).hit);
  CHECK(!s.world.BoxCast({-5.f, 0.f, 0.f}, {1.f, 1.f, 1.f}, kIdentity, {}, 50.f).hit);
}

// Esfera quase um ponto tem de concordar com o Raycast exato, em todas as formas, longe da origem inclusive.
TEST(newtoon_cast_matches_raycast) {
  std::mt19937 rng(7);
  std::uniform_real_distribution<float> u(-1.f, 1.f);
  Scene3D s;
  const Vec3 far{800.f, 0.f, -600.f};
  for (int i = 0; i < 60; ++i) {
    const ShapeType type = i % 3 == 0 ? ShapeType::Box : i % 3 == 1 ? ShapeType::Sphere : ShapeType::Cylinder;
    Collider& c = s.Add(type, far + Vec3{u(rng) * 12.f, u(rng) * 12.f, u(rng) * 12.f},
                        Quat::FromAxisAngle({u(rng), u(rng), u(rng) + 1.5f}, u(rng) * 3.f));
    c.extents = {0.8f + 0.5f * u(rng), 0.8f, 1.2f};
    c.radius = 0.9f;
    c.halfHeight = 1.1f;
  }
  s.Build();
  constexpr float r = 0.002f;
  int hits = 0, wrong = 0;
  for (int i = 0; i < 12000; ++i) {
    const Vec3 o = far + Vec3{u(rng), u(rng), u(rng)} * 20.f, d = Normalized(Vec3{u(rng), u(rng), u(rng)});
    RaycastFilter f;
    f.ignoreBackface = true;
    const RaycastHit ray = s.world.Raycast(o, d, 40.f, f), cast = s.world.SphereCast(o, r, d, 40.f, f);
    if (!ray.hit || Dot(ray.normal, d) > -0.3f) continue;       // de raspao, 2 mm de raio ja mudam o acerto
    ++hits;
    if (!cast.hit || cast.distance > ray.distance + 0.01f) { ++wrong; continue; }
    if (cast.entity == ray.entity && std::fabs(cast.distance - ray.distance) > 0.02f && Dot(cast.normal, ray.normal) > 0.99f) ++wrong;
  }
  std::printf("    raio x esfera de 2 mm: %d acertos, %d divergentes\n", hits, wrong);
  CHECK(hits > 500 && wrong == 0);
}

// Um casco com os oito cantos de uma caixa tem de responder igual a propria caixa, com escala e rotacao.
TEST(newtoon_cast_hull_equals_box) {
  std::vector<Vec3> corners;
  for (int i = 0; i < 8; ++i) corners.push_back({(i & 1) ? 0.5f : -0.5f, (i & 2) ? 0.5f : -0.5f, (i & 4) ? 0.5f : -0.5f});
  const ConvexHull hull = BuildSimplifiedHull(corners);
  const Quat turn = Quat::FromAxisAngle({1.f, 2.f, 0.5f}, 0.7f);
  Scene3D boxes, hulls;
  boxes.Add(ShapeType::Box, {}, turn).extents = {1.f, 0.5f, 1.5f};
  Collider& c = hulls.Add(ShapeType::CustomConvex, {}, turn);
  c.hull = &hull;
  c.hullScale = {2.f, 1.f, 3.f};
  boxes.Build();
  hulls.Build();
  std::mt19937 rng(3);
  std::uniform_real_distribution<float> u(-1.f, 1.f);
  int hits = 0, wrong = 0;
  for (int i = 0; i < 2000; ++i) {
    const Vec3 o = Normalized(Vec3{u(rng), u(rng), u(rng)}) * 6.f, d = Normalized(Vec3{u(rng), u(rng), u(rng)} - o);
    const RaycastHit a = boxes.world.SphereCast(o, 0.3f, d, 20.f), b = hulls.world.SphereCast(o, 0.3f, d, 20.f);
    if (a.hit != b.hit || (a.hit && !Near(a.distance, b.distance, 5e-3f))) ++wrong;
    hits += a.hit;
  }
  std::printf("    casco x caixa: %d acertos, %d divergentes\n", hits, wrong);
  CHECK(hits > 500 && wrong == 0);
}

// Propriedade do cast: parado em `distance` o volume encosta; um pouco antes, nao encosta em nada.
TEST(newtoon_box_cast_stops_at_contact) {
  std::mt19937 rng(11);
  std::uniform_real_distribution<float> u(-1.f, 1.f);
  Scene3D s;
  for (int i = 0; i < 60; ++i) {
    Collider& c = s.Add(i % 2 ? ShapeType::Box : ShapeType::Cylinder, Vec3{u(rng), u(rng), u(rng)} * 10.f,
                        Quat::FromAxisAngle({u(rng), u(rng), u(rng) + 1.5f}, u(rng) * 3.f));
    c.extents = {0.7f, 1.1f, 0.9f};
    c.radius = 0.8f;
    c.halfHeight = 1.f;
  }
  s.Build();
  const Vec3 half{0.4f, 0.6f, 0.3f};
  int hits = 0, early = 0, late = 0;
  for (int i = 0; i < 3000; ++i) {
    const Vec3 o = Vec3{u(rng), u(rng), u(rng)} * 14.f, d = Normalized(Vec3{u(rng), u(rng), u(rng)});
    const Quat q = Quat::FromAxisAngle({u(rng), u(rng) + 1.5f, u(rng)}, u(rng) * 3.f);
    const RaycastHit h = s.world.BoxCast(o, half, q, d, 30.f);
    if (!h.hit || h.inside || h.distance < 0.02f) continue;
    ++hits;
    // Cresce a caixa 2 mm no ponto de parada: tem de comecar dentro. Encolhida 2 mm e recuada: tem de estar livre.
    const Vec3 at = o + d * h.distance;
    if (!s.world.BoxCast(at, half + Vec3{0.002f, 0.002f, 0.002f}, q, d, 0.01f).hit) ++late;
    if (s.world.BoxCast(o, half - Vec3{0.002f, 0.002f, 0.002f}, q, d, h.distance - 0.01f).hit) ++early;
  }
  std::printf("    box cast: %d acertos, %d adiantados, %d atrasados\n", hits, early, late);
  CHECK(hits > 500 && early == 0 && late == 0);
}

const Vec2 right{1.f, 0.f}, down{0.f, -1.f};

// Circulo de raio 1 na origem (entidade 0) e caixa 2x2 em x = 10 (entidade 1).
void CircleAndBox(Scene2D& s) {
  s.Add(ShapeType2D::Circle, {0.f, 0.f}).radius = 1.f;
  s.Add(ShapeType2D::Box, {10.f, 0.f}).halfExtents = {1.f, 1.f};
  s.Build();
}

TEST(newtoon_2d_circle_cast_exact) {
  Scene2D s;
  CircleAndBox(s);
  RaycastHit2D h = s.world.CircleCast({-5.f, 0.f}, 0.5f, right, 50.f);
  CHECK(h.hit && h.entity == 0 && Near(h.distance, 3.5f) && Near(h.point, {-1.f, 0.f}) && Near(h.normal, {-1.f, 0.f}));
  h = s.world.CircleCast({11.3f, 5.f}, 0.5f, down, 50.f);
  CHECK(h.hit && h.entity == 1 && Near(h.distance, 3.6f) && Near(h.normal, {0.6f, 0.8f}) && Near(h.point, {11.f, 1.f}));
  CHECK(!s.world.CircleCast({-5.f, 0.f}, 0.f, right, 50.f).hit);
}

TEST(newtoon_2d_box_cast_exact) {
  Scene2D s;
  CircleAndBox(s);
  RaycastHit2D h = s.world.BoxCast({10.5f, 5.f}, {1.f, 0.5f}, 0.f, down, 50.f);
  CHECK(h.hit && Near(h.distance, 3.5f) && Near(h.normal, {0.f, 1.f}) && Near(h.point, {10.25f, 1.f}));
  h = s.world.BoxCast({10.f, 5.f}, {0.5f, 0.5f}, kPi / 4.f, down, 50.f);
  CHECK(h.hit && Near(h.distance, 4.f - std::sqrt(0.5f)) && Near(h.point, {10.f, 1.f}));
  h = s.world.BoxCast({0.f, 5.f}, {0.5f, 0.5f}, 0.f, down, 50.f);
  CHECK(h.hit && h.entity == 0 && Near(h.distance, 3.5f) && Near(h.point, {0.f, 1.f}) && Near(h.normal, {0.f, 1.f}));
}

TEST(newtoon_2d_box_cast_inside_filter_and_bad_input) {
  Scene2D s;
  CircleAndBox(s);
  RaycastHit2D h = s.world.BoxCast({0.2f, 0.f}, {0.5f, 0.5f}, 0.f, right, 50.f);
  CHECK(h.hit && h.inside && h.entity == 0 && h.distance == 0.f);
  RaycastFilter f;
  f.ignoreBackface = true;
  h = s.world.BoxCast({0.2f, 0.f}, {0.5f, 0.5f}, 0.f, right, 50.f, f);
  CHECK(h.hit && h.entity == 1 && Near(h.distance, 8.3f));
  CHECK(!s.world.BoxCast({10.f, 1.5f}, {0.5f, 0.5f}, 0.f, right, 5.f).hit);   // apoiada, anda de lado
  CHECK(!s.world.BoxCast({-5.f, 0.f}, {1.f, -1.f}, 0.f, right, 50.f).hit);
}

// 80 formas espalhadas, sempre as mesmas.
void Scatter(Scene2D& s, std::mt19937& rng) {
  std::uniform_real_distribution<float> u(-1.f, 1.f);
  for (int i = 0; i < 80; ++i) {
    Collider2D& c = s.Add(i % 2 ? ShapeType2D::Box : ShapeType2D::Circle, {u(rng) * 20.f, u(rng) * 20.f}, u(rng) * 3.f);
    c.halfExtents = {0.9f, 0.5f};
    c.radius = 0.7f;
  }
  s.Build();
}

TEST(newtoon_2d_box_cast_stops_at_contact) {
  std::mt19937 rng(5);
  std::uniform_real_distribution<float> u(-1.f, 1.f);
  Scene2D s;
  Scatter(s, rng);
  int boxes = 0, early = 0, late = 0;
  for (int i = 0; i < 6000; ++i) {
    const Vec2 o{u(rng) * 25.f, u(rng) * 25.f}, d = Normalized(Vec2{u(rng), u(rng)});
    const float angle = u(rng) * 3.f;
    const RaycastHit2D box = s.world.BoxCast(o, {0.4f, 0.25f}, angle, d, 40.f);
    if (!box.hit || box.inside || box.distance <= 0.02f) continue;
    ++boxes;
    if (!s.world.BoxCast(o + d * box.distance, {0.402f, 0.252f}, angle, d, 0.01f).hit) ++late;
    if (s.world.BoxCast(o, {0.398f, 0.248f}, angle, d, box.distance - 0.01f).hit) ++early;
  }
  std::printf("    2D: %d caixas (%d adiantadas, %d atrasadas)\n", boxes, early, late);
  CHECK(boxes > 500 && early == 0 && late == 0);
}

TEST(newtoon_2d_circle_cast_matches_raycast) {
  std::mt19937 rng(6);
  std::uniform_real_distribution<float> u(-1.f, 1.f);
  Scene2D s;
  Scatter(s, rng);
  int hits = 0, wrong = 0;
  for (int i = 0; i < 6000; ++i) {
    const Vec2 o{u(rng) * 25.f, u(rng) * 25.f}, d = Normalized(Vec2{u(rng), u(rng)});
    const RaycastHit2D ray = s.world.Raycast(o, d, 40.f), cast = s.world.CircleCast(o, 0.002f, d, 40.f);
    if (!ray.hit || cast.inside || ray.distance < 0.02f || Dot(ray.normal, d) > -0.3f) continue;
    ++hits;
    if (!cast.hit || cast.distance > ray.distance + 0.01f) ++wrong;
  }
  std::printf("    2D: %d raios (%d divergentes)\n", hits, wrong);
  CHECK(hits > 500 && wrong == 0);
}
