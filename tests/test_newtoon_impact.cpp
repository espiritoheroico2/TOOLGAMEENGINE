// Pancadas da Newtoon: o evento Enter traz o impulso de verdade, em qualquer velocidade.
#include "test.hpp"
#include "tool/physics/newtoon.hpp"

#include <cmath>
#include <vector>

using namespace Newtoon;

namespace {

// Bola que voa em +X contra um muro de 2 m. Devolve o impulso do primeiro contato (-1 = nenhum evento).
struct Shot {
  std::vector<Transform> t{2};
  std::vector<Rigidbody> r{2};
  std::vector<Collider> c{2};
  PhysicsWorld w;

  Shot(float mass, float speed, bool kinematicWall) {
    w.gravity = {};
    c[0].extents = {1.f, 1.f, 1.f};
    SetMassFromShape(r[0], c[0], 0.f);
    r[0].isKinematic = kinematicWall;
    c[1].type = ShapeType::Sphere;
    c[1].radius = 0.2f;
    t[1].position = {-2.37f, 0.f, 0.f};
    SetMassFromShape(r[1], c[1], mass);
    r[1].velocity = {speed, 0.f, 0.f};
    r[1].linearDamping = 0.f;
    r[1].useCCD = true;
  }
  float fire() {
    float hit = -1.f;
    for (int i = 0; i < 150; ++i) {
      w.Simulate(t, r, c, 1.f / 60.f);
      for (const CollisionEvent& e : w.GetCollisionEvents())
        if (e.type == CollisionType::Enter && hit < 0.f) hit = e.impactForce;
      w.ClearEvents();
    }
    return hit;
  }
};

}  // namespace

// Antes: com CCD a bola parava encostada no muro, com a velocidade antiga, sem contato e sem evento.
TEST(newtoon_impact_reports_the_momentum_at_any_speed) {
  for (const bool soft : {false, true})
    for (const bool kinematic : {false, true})
      for (const float speed : {1.f, 3.f, 7.f, 15.f, 40.f, 200.f}) {
        Shot s(5.f, speed, kinematic);
        s.w.enableSoftConstraints = soft;
        const float hit = s.fire(), expected = 5.f * speed;
        CHECK(std::fabs(hit - expected) < 0.1f * expected);
        CHECK(s.t[1].position.x < -1.f);          // nao atravessou
      }
}

TEST(newtoon_impact_fast_ball_bounces) {
  Shot s(5.f, 40.f, false);
  PhysicsMaterial rubber;
  rubber.bounciness = 0.8f;
  s.w.materials.push_back(rubber);
  s.c[0].materialId = s.c[1].materialId = static_cast<uint16_t>(s.w.materials.size() - 1);
  s.fire();
  CHECK(s.r[1].velocity.x < -25.f);
  CHECK(s.t[1].position.x < -10.f);
}
