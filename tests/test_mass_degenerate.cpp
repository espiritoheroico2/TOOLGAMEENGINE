// Testes sem janela: SetMassFromShape e formas degeneradas ou negativas no Newtoon.
// Nota: Newtoon::ShapeType tem Box, Sphere, Cylinder e CustomConvex (nao ha ShapeType::Capsule).
// O equivalente com raio e altura e ShapeType::Cylinder (usa radius e halfHeight/extents.y).
#include "tool/physics/newtoon.hpp"

#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

namespace {

int gChecks = 0;
int gFailures = 0;

void Check(bool ok, const char* what) {
  ++gChecks;
  std::printf("%s: %s\n", ok ? "ok" : "FALHA", what);
  if (!ok) ++gFailures;
}

bool Finite3(const Newtoon::Vec3& v) {
  return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool PositiveFinite3(const Newtoon::Vec3& v) {
  return Finite3(v) && v.x > 0.f && v.y > 0.f && v.z > 0.f;
}

bool Zero3(const Newtoon::Vec3& v) {
  return v.x == 0.f && v.y == 0.f && v.z == 0.f;
}

}  // namespace

int main() {
  using namespace Newtoon;

  // 1) Caixa com lados zerados (todos 0 e parcialmente 0)
  {
    Rigidbody rb;
    Collider c;
    c.type = ShapeType::Box;
    c.extents = {0.f, 0.f, 0.f};
    SetMassFromShape(rb, c, 2.f);
    Check(std::isfinite(rb.mass) && rb.mass == 2.f, "caixa lado 0 mantem massa finita");
    Check(std::isfinite(rb.inverseMass) && rb.inverseMass > 0.f, "caixa lado 0 tem inverseMass finito e > 0");
    Check(PositiveFinite3(rb.inverseInertiaLocal), "caixa lado 0 tem inercia inversa local finita e > 0");
    Check(rb.IsDynamic() && !rb.IsStatic(), "caixa lado 0 com massa positiva e dinamica");

    Rigidbody rbPart;
    Collider cPart;
    cPart.type = ShapeType::Box;
    cPart.extents = {0.f, 1.f, 2.f};
    SetMassFromShape(rbPart, cPart, 1.f);
    Check(PositiveFinite3(rbPart.inverseInertiaLocal), "caixa com apenas um eixo 0 tem inercia inversa finita");
  }

  // 2) Esfera de raio 0
  {
    Rigidbody rb;
    Collider c;
    c.type = ShapeType::Sphere;
    c.radius = 0.f;
    SetMassFromShape(rb, c, 3.f);
    Check(std::isfinite(rb.mass) && rb.mass == 3.f, "esfera raio 0 mantem massa finita");
    Check(std::isfinite(rb.inverseMass) && rb.inverseMass > 0.f, "esfera raio 0 tem inverseMass finito");
    Check(PositiveFinite3(rb.inverseInertiaLocal), "esfera raio 0 tem inercia inversa finita e > 0");
  }

  // 3) Cilindro (forma com altura e raio no Newtoon) de altura 0 e raio 0
  {
    Rigidbody rb;
    Collider c;
    c.type = ShapeType::Cylinder;
    c.radius = 0.5f;
    c.halfHeight = 0.f;
    SetMassFromShape(rb, c, 2.f);
    Check(std::isfinite(rb.inverseMass) && rb.inverseMass > 0.f, "cilindro halfHeight 0 tem inverseMass finito");
    Check(PositiveFinite3(rb.inverseInertiaLocal), "cilindro halfHeight 0 tem inercia inversa finita e > 0");

    Rigidbody rbExt;
    Collider cExt;
    cExt.type = ShapeType::Cylinder;
    cExt.radius = 0.f;
    cExt.halfHeight = -1.f;  // cai no fallback extents.y
    cExt.extents = {0.f, 0.f, 0.f};
    SetMassFromShape(rbExt, cExt, 2.f);
    Check(PositiveFinite3(rbExt.inverseInertiaLocal), "cilindro fallback extents.y=0 e radius=0 tem inercia finita");
  }

  // 4) Dimensoes/escala negativas nas formas 3D e 2D
  {
    Rigidbody rbBox;
    Collider cBox;
    cBox.type = ShapeType::Box;
    cBox.extents = {-1.f, -2.f, -3.f};
    SetMassFromShape(rbBox, cBox, 1.f);
    Check(PositiveFinite3(rbBox.inverseInertiaLocal), "caixa com extents negativos tem inercia finita e > 0");

    Rigidbody rbSph;
    Collider cSph;
    cSph.type = ShapeType::Sphere;
    cSph.radius = -0.5f;
    SetMassFromShape(rbSph, cSph, 1.f);
    Check(PositiveFinite3(rbSph.inverseInertiaLocal), "esfera com raio negativo tem inercia finita e > 0");

    Rigidbody rbCyl;
    Collider cCyl;
    cCyl.type = ShapeType::Cylinder;
    cCyl.radius = -0.5f;
    cCyl.halfHeight = -1.f;
    cCyl.extents = {-0.5f, -1.f, -0.5f};
    SetMassFromShape(rbCyl, cCyl, 1.f);
    Check(PositiveFinite3(rbCyl.inverseInertiaLocal), "cilindro com raio/altura negativos tem inercia finita e > 0");

    // 2D: SetMassFromShape2D com dimensoes zeradas e negativas
    Rigidbody2D rb2d;
    Collider2D c2d;
    c2d.type = ShapeType2D::Box;
    c2d.halfExtents = {-1.f, 0.f};
    SetMassFromShape2D(rb2d, c2d, 1.f);
    Check(std::isfinite(rb2d.inverseMass) && std::isfinite(rb2d.inverseInertia) && rb2d.inverseInertia > 0.f,
          "SetMassFromShape2D com lados negativos/zero tem inercia finita e > 0");
  }

  // 5) Massa 0 e massa negativa: corpo tratado como estatico e inercia zerada
  {
    for (ShapeType st : {ShapeType::Box, ShapeType::Sphere, ShapeType::Cylinder}) {
      Rigidbody rb;
      Collider c;
      c.type = st;
      c.extents = {1.f, 1.f, 1.f};
      c.radius = 0.5f;
      c.halfHeight = 0.5f;
      SetMassFromShape(rb, c, 0.f);
      Check(rb.IsStatic() && !rb.IsDynamic(), "massa 0 deixa corpo estatico");
      Check(rb.inverseMass == 0.f && Zero3(rb.inverseInertiaLocal), "massa 0 zera inverseMass e inverseInertiaLocal");
    }

    Rigidbody rbNeg;
    Collider cNeg;
    cNeg.type = ShapeType::Box;
    SetMassFromShape(rbNeg, cNeg, -5.f);
    Check(rbNeg.IsStatic() && !rbNeg.IsDynamic(), "massa negativa deixa corpo estatico");
    Check(rbNeg.inverseMass == 0.f && Zero3(rbNeg.inverseInertiaLocal),
          "massa negativa zera inverseMass e inverseInertiaLocal");
  }

  // 6) Simulacao rapida com formas degeneradas, massa 0 e Transform::scale negativa
  {
    std::vector<Transform> tf(3);
    std::vector<Rigidbody> rb(3);
    std::vector<Collider> col(3);

    // 0: chao estatico de massa 0 com caixa degenerada
    col[0].type = ShapeType::Box;
    col[0].extents = {10.f, 0.f, 10.f};
    tf[0].scale = {-1.f, -1.f, -1.f};
    SetMassFromShape(rb[0], col[0], 0.f);

    // 1: esfera de raio 0 dinamica com escala negativa
    tf[1].position = {0.f, 2.f, 0.f};
    tf[1].scale = {-2.f, -2.f, -2.f};
    col[1].type = ShapeType::Sphere;
    col[1].radius = 0.f;
    SetMassFromShape(rb[1], col[1], 1.f);

    // 2: cilindro de altura 0 dinamico
    tf[2].position = {2.f, 2.f, 0.f};
    tf[2].scale = {1.f, -1.f, 1.f};
    col[2].type = ShapeType::Cylinder;
    col[2].radius = 0.f;
    col[2].halfHeight = 0.f;
    SetMassFromShape(rb[2], col[2], 1.f);

    PhysicsWorld world;
    const bool ok = world.Simulate(tf, rb, col, 1.f / 60.f);
    Check(ok, "PhysicsWorld::Simulate aceita corpos degenerados e escala negativa");
    Check(Finite3(tf[0].position) && Zero3(rb[0].velocity), "corpo estatico degenerado nao se move");
    Check(Finite3(tf[1].position) && Finite3(rb[1].velocity), "esfera raio 0 simula com estado finito");
    Check(Finite3(tf[2].position) && Finite3(rb[2].velocity), "cilindro altura/raio 0 simula com estado finito");
  }

  // 7) Entradas nao finitas ou subnormais em SetMassFromShape (expoem falhas de guarda)
  {
    const float qnan = std::numeric_limits<float>::quiet_NaN();
    const float pinf = std::numeric_limits<float>::infinity();

    Rigidbody rbNan;
    Collider cOk;
    cOk.type = ShapeType::Sphere;
    cOk.radius = 0.5f;
    SetMassFromShape(rbNan, cOk, qnan);
    Check(std::isfinite(rbNan.inverseMass) && Finite3(rbNan.inverseInertiaLocal),
          "massa NaN nao gera inverseMass/inercia NaN");

    Rigidbody rbInf;
    SetMassFromShape(rbInf, cOk, pinf);
    Check(std::isfinite(rbInf.mass) && std::isfinite(rbInf.inverseMass) && Finite3(rbInf.inverseInertiaLocal),
          "massa +inf sanitizada para valores finitos");

    Rigidbody rbRadNan;
    Collider cRadNan;
    cRadNan.type = ShapeType::Sphere;
    cRadNan.radius = qnan;
    SetMassFromShape(rbRadNan, cRadNan, 1.f);
    Check(Finite3(rbRadNan.inverseInertiaLocal), "raio NaN nao contamina inverseInertiaLocal");

    // Massa positiva minuscula com raio minimo causa underflow de i -> 0.f e 1/i -> +inf
    Rigidbody rbTiny;
    Collider cZero;
    cZero.type = ShapeType::Sphere;
    cZero.radius = 0.f;
    SetMassFromShape(rbTiny, cZero, 1e-38f);
    Check(Finite3(rbTiny.inverseInertiaLocal), "massa minuscula + raio 0 nao causa divisao por zero (+inf)");
  }

  std::printf("%d/%d check(s) falharam\n", gFailures, gChecks);
  return gFailures == 0 ? 0 : 1;
}
