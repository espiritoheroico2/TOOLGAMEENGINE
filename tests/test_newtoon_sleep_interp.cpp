// Testes de sono, acordar por contato e interpolacao de render do Newtoon (fase 1 do doc 50).
// Cobre o comportamento JA existente no motor e fixa-o com testes:
//  - corpo dormindo nao se move e nao gasta solver;
//  - corpo dormindo acorda ao ser atingido por outro corpo ativo;
//  - a pose interpolada para render fica sobre o segmento entre os dois ultimos estados simulados.
#include "test.hpp"
#include "tool/physics/newtoon.hpp"
#include "tool/physics/newtoon_modules.hpp"

#include <cmath>
#include <vector>

using namespace Newtoon;

namespace {
// Mundo minimo de teste: mesmo padrao de test_physics.cpp (Sim), copiado para manter o arquivo independente.
struct SleepSim {
  std::vector<Transform> t;
  std::vector<Rigidbody> r;
  std::vector<Collider> c;
  PhysicsWorld w;

  // Adiciona um corpo; massa 0 cria um corpo estatico (chao).
  size_t add(Vec3 p, ShapeType s, Vec3 ext, float mass, float rad = 0.5f) {
    Transform tr;
    tr.position = p;
    Collider co;
    co.type = s;
    co.extents = ext;
    co.radius = rad;
    Rigidbody rb;
    SetMassFromShape(rb, co, mass);
    t.push_back(tr);
    c.push_back(co);
    r.push_back(rb);
    return t.size() - 1;
  }
  // Avanca `seconds` com passos fixos de 1/60 s.
  void run(float seconds) {
    for (int i = 0; i < static_cast<int>(seconds * 60); ++i) w.Simulate(t, r, c, 1.f / 60.f);
  }
};

// Distancia euclidiana entre duas posicoes.
float Dist(const Vec3& a, const Vec3& b) {
  const Vec3 d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}
} // namespace

// Um corpo que ja dormiu deve ficar exatamente na mesma pose enquanto nada o tocar.
TEST(newtoon_sleeping_body_does_not_move) {
  SleepSim s;
  s.add({0, -0.5f, 0}, ShapeType::Box, {20, 0.5f, 20}, 0.f);
  const size_t b = s.add({0, 2, 0}, ShapeType::Box, {0.5f, 0.5f, 0.5f}, 1.f);
  s.run(4.f);  // tempo suficiente para cair e dormir (timer de 0,5 s abaixo do limiar)
  CHECK(s.r[b].isSleeping);

  const Vec3 before = s.t[b].position;
  const Quat rotBefore = s.t[b].rotation;
  s.run(2.f);  // 120 passos com o corpo dormindo e sem nenhum outro corpo ativo
  CHECK(s.r[b].isSleeping);
  CHECK(Dist(before, s.t[b].position) < 1e-6f);
  CHECK(std::fabs(s.t[b].rotation.x - rotBefore.x) < 1e-6f && std::fabs(s.t[b].rotation.w - rotBefore.w) < 1e-6f);
}

// Uma esfera caindo sobre uma caixa dormindo deve acordar a caixa no contato e move-la.
TEST(newtoon_sleeping_body_wakes_on_contact) {
  SleepSim s;
  s.add({0, -0.5f, 0}, ShapeType::Box, {20, 0.5f, 20}, 0.f);
  const size_t box = s.add({0, 0.5f, 0}, ShapeType::Box, {0.5f, 0.5f, 0.5f}, 1.f);
  // Forca o sono: deixa a caixa parada no chao ate dormir.
  s.run(4.f);
  CHECK(s.r[box].isSleeping);
  const Vec3 boxBefore = s.t[box].position;

  // Esfera cai de 3 m sobre a caixa (mesma coluna x/z).
  const size_t ball = s.add({0, 4.f, 0}, ShapeType::Sphere, {}, 1.f, 0.4f);
  bool wokeUp = false;
  for (int i = 0; i < 240 && !wokeUp; ++i) {
    s.w.Simulate(s.t, s.r, s.c, 1.f / 60.f);
    if (!s.r[box].isSleeping) wokeUp = true;
  }
  CHECK(wokeUp);
  // Depois do contato a caixa tem de se mover (a esfera empurra a caixa); pose igual a de repouso seria falha.
  float maxDisp = 0.f;
  for (int i = 0; i < 120; ++i) {
    s.w.Simulate(s.t, s.r, s.c, 1.f / 60.f);
    maxDisp = std::fmax(maxDisp, Dist(boxBefore, s.t[box].position));
  }
  CHECK(maxDisp > 1e-3f);
  (void)ball;
}

// A pose de render (GetInterpolatedTransforms) deve ficar sobre o segmento entre o estado anterior e o atual.
TEST(newtoon_interpolation_stays_between_two_simulated_states) {
  SleepSim s;
  // Esfera livre (sem chao) para ter movimento suave e constante.
  const size_t b = s.add({0, 10.f, 0}, ShapeType::Sphere, {}, 1.f, 0.5f);
  s.w.enableInterpolation = true;

  // Passo inteiro: o estado A (antes) vira o "previo" e B (depois) o "atual".
  s.w.Simulate(s.t, s.r, s.c, 1.f / 60.f);
  s.w.Simulate(s.t, s.r, s.c, 1.f / 60.f);
  const Vec3 curr = s.t[b].position;

  // Meio passo: nenhum passo fixo roda, alpha vira 0,5 e a interpolacao usa os dois ultimos estados.
  s.w.Simulate(s.t, s.r, s.c, 0.5f / 60.f);
  CHECK(std::fabs(s.w.Alpha() - 0.5f) < 1e-3f);

  std::vector<Transform> out;
  s.w.GetInterpolatedTransforms(s.t, out);
  const Vec3 p = out[b].position;

  // Estado anterior = curr - v*dt; a interpolacao deve estar entre ele e o atual, em cada eixo.
  const Vec3 prev = curr - s.r[b].velocity * (1.f / 60.f);
  for (int axis = 0; axis < 3; ++axis) {
    const float pa = axis == 0 ? prev.x : axis == 1 ? prev.y : prev.z;
    const float ca = axis == 0 ? curr.x : axis == 1 ? curr.y : curr.z;
    const float oa = axis == 0 ? p.x : axis == 1 ? p.y : p.z;
    const float lo = std::fmin(pa, ca) - 1e-4f;
    const float hi = std::fmax(pa, ca) + 1e-4f;
    CHECK(oa >= lo && oa <= hi);
  }
  // Com alpha 0,5 a pose deve ser o ponto medio (tolerancia pequena pela aproximacao do estado anterior).
  CHECK(Dist(p, (prev + curr) * 0.5f) < 2e-3f);
  // Alpha fora de [0,1] nunca deve ser reportado.
  CHECK(s.w.Alpha() >= 0.f && s.w.Alpha() <= 1.f);
}

// Corpo livre (sem gravidade e sem contato) a 0,06 m/s, acima do limiar de sono: continua se movendo, nao dorme,
// e o deslocamento segue v*t (tol. 2 cm). Linha de base da fase de repouso (doc 51).
TEST(newtoon_free_creeping_body_keeps_moving) {
  SleepSim s;
  const size_t b = s.add({0, 5.f, 0}, ShapeType::Sphere, {}, 1.f, 0.5f);
  s.r[b].useGravity = false;
  s.r[b].linearDamping = 0.f;
  s.r[b].velocity = {0.06f, 0.f, 0.f};
  const Vec3 start = s.t[b].position;
  s.run(3.f);
  CHECK(!s.r[b].isSleeping);
  const float dx = s.t[b].position.x - start.x;
  CHECK(std::fabs(dx - 0.06f * 3.f) < 0.02f);
}

// Escopo B (doc 51): caixa em repouso passa por "repouso" (acordada, timer de sono correndo) antes de dormir.
TEST(newtoon_resting_state_is_reported_before_sleep) {
  SleepSim s;
  s.add({0, -0.5f, 0}, ShapeType::Box, {20, 0.5f, 20}, 0.f);
  const size_t b = s.add({0, 2.f, 0}, ShapeType::Box, {0.5f, 0.5f, 0.5f}, 1.f);
  // Ate ~1,2 s: caixa ja quase parada e com timer correndo, mas ainda nao dorme (timer de sono e 0,5 s).
  bool sawResting = false;
  for (int i = 0; i < 72; ++i) {
    s.w.Simulate(s.t, s.r, s.c, 1.f / 60.f);
    if (!s.r[b].isSleeping && s.w.stats.restingBodies == 1) sawResting = true;
  }
  CHECK(sawResting);
  s.run(3.f);
  CHECK(s.r[b].isSleeping);
  CHECK(s.w.stats.restingBodies == 0);
}
