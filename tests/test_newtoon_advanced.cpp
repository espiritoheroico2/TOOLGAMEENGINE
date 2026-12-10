// Recursos avancados do Newtoon: matematica SIMD, pool de threads (tool::parallelFor), warm starting, ilhas,
// interpolacao de render, XPBD, BVH4 com Morton e Wide-SIMD/Soft Step.
#include "test.hpp"
#include "tool/core/parallel.hpp"
#include "tool/physics/newtoon.hpp"
#include "tool/physics/newtoon_modules.hpp"
#include <cmath>
#include <cstdio>
#include <vector>

using namespace Newtoon;

namespace {
// Adaptador do Check original para o framework de testes da engine.
void Check(bool ok, const char* what) {
  if (!ok) { std::printf("    FALHA: %s\n", what); ++::tt::failures(); }
}
} // namespace

TEST(newtoon_advanced_features) {
  // 1) Matematica SIMD + Interpolacao
  {
    const Vec3 a{1.f, 2.f, 3.f}, b{4.f, 6.f, 8.f};
    const Vec3 c = a + b;
    const Vec3 d = b - a;
    const Vec3 x = Cross(Vec3{1.f, 0.f, 0.f}, Vec3{0.f, 1.f, 0.f});
    const Vec3 l = Lerp(a, b, 0.5f);
    Check(std::fabs(c.x - 5.f) < 1e-5f && std::fabs(c.y - 8.f) < 1e-5f && std::fabs(c.z - 11.f) < 1e-5f, "Vec3 soma SIMD");
    Check(std::fabs(d.x - 3.f) < 1e-5f && std::fabs(d.y - 4.f) < 1e-5f && std::fabs(d.z - 5.f) < 1e-5f, "Vec3 subtracao SIMD");
    Check(std::fabs(x.z - 1.f) < 1e-5f && std::fabs(x.x) < 1e-5f && std::fabs(x.y) < 1e-5f, "Vec3 Cross SIMD");
    Check(std::fabs(l.x - 2.5f) < 1e-5f && std::fabs(l.y - 4.f) < 1e-5f && std::fabs(l.z - 5.5f) < 1e-5f, "Vec3 Lerp");

    const Quat q0 = Quat::FromAxisAngle({0.f, 1.f, 0.f}, 0.f);
    const Quat q1 = Quat::FromAxisAngle({0.f, 1.f, 0.f}, 1.5707963f);
    const Quat qm = Quat::Slerp(q0, q1, 0.5f);
    const Vec3 rot = qm.Rotate({1.f, 0.f, 0.f});
    Check(std::fabs(rot.x - rot.z * -1.f) < 1e-3f && std::fabs(rot.Magnitude() - 1.f) < 1e-4f, "Quat Slerp 45 deg");
  }

  // 2) Pool de threads persistente
  {
    std::vector<int> buf(10000, 0);
    JobSystem::Get().ParallelFor(buf.size(), 256, [&](size_t b, size_t e) {
      for (size_t i = b; i < e; ++i) buf[i] = static_cast<int>(i + 1);
    });
    bool allOk = true;
    for (size_t i = 0; i < buf.size(); ++i) {
      if (buf[i] != static_cast<int>(i + 1)) { allOk = false; break; }
    }
    Check(allOk, "Pool persistente preencheu todos os 10000 itens");
  }

  // 3) Stacking (Warm Starting + Simulation Islands + Render Interpolation)
  {
    std::vector<Transform> tf(5);
    std::vector<Rigidbody> rb(5);
    std::vector<Collider> col(5);

    // Chao
    tf[0].position = {0.f, -0.5f, 0.f};
    col[0].type = ShapeType::Box;
    col[0].extents = {50.f, 0.5f, 50.f};
    rb[0].SetMass(0.f);

    // Pilha de 4 caixas
    for (int i = 1; i <= 4; ++i) {
      tf[i].position = {0.f, 0.5f + (i - 1) * 1.02f, 0.f};
      col[i].type = ShapeType::Box;
      col[i].extents = {0.5f, 0.5f, 0.5f};
      SetMassFromShape(rb[i], col[i], 1.f);
    }

    PhysicsWorld world;
    int warmSeen = 0, maxIslands = 0;
    for (int f = 0; f < 300; ++f) {
      world.Simulate(tf, rb, col, 1.f / 60.f);
      warmSeen += world.stats.warmStartedContacts;
      if (world.stats.islands > maxIslands) maxIslands = world.stats.islands;
    }
    Check(warmSeen > 0, "Warm starting reaproveitou contatos na pilha");
    Check(maxIslands >= 1, "Simulation islands contabilizadas");
    Check(world.stats.awake == 0, "Ilha inteira dormiu apos estabilizar");
    Check(tf[4].position.y > 2.5f && tf[4].position.y < 4.5f, "Caixa do topo manteve pilha estavel");

    // Testa interpolacao com dt parcial (< fixedDt)
    world.Simulate(tf, rb, col, 0.008f);
    std::vector<Transform> interp;
    world.GetInterpolatedTransforms(tf, interp);
    Check(interp.size() == tf.size() && std::isfinite(interp[1].position.y), "Render interpolation valida");
  }

  // 4) XPBD Cloth & Hair com substeps e colisao com esfera
  {
    std::vector<XPBDParticle> pts(6);
    std::vector<XPBDDistanceConstraint> dists;
    std::vector<XPBDBendingConstraint> bends;
    for (size_t i = 0; i < pts.size(); ++i) {
      pts[i].position = {static_cast<float>(i) * 0.2f, 2.f, 0.f};
      pts[i].inverseMass = (i == 0) ? 0.f : 1.f; // raiz fixa
      if (i > 0) dists.push_back({static_cast<Entity>(i - 1), static_cast<Entity>(i), 0.2f, 0.f, 0.f});
      if (i > 1) bends.push_back({static_cast<Entity>(i - 2), static_cast<Entity>(i - 1), static_cast<Entity>(i), 0.4f, 0.01f, 0.f});
    }
    std::vector<XPBDSphereCollider> spheres = {{{0.5f, 1.5f, 0.f}, 0.45f}};
    XPBDClothAndHairSolver xpbd;
    xpbd.substeps = 4;
    xpbd.groundY = 0.f;

    for (int f = 0; f < 120; ++f) {
      xpbd.Step(pts, dists, bends, spheres, {1.5f, 0.f, 0.f}, 1.f / 60.f);
    }

    const float tipDist = (pts.back().position - pts.front().position).Magnitude();
    const float sphereDist = (pts[2].position - spheres[0].center).Magnitude();
    Check(std::fabs(pts[0].position.y - 2.f) < 1e-6f, "XPBD raiz do fio permanece fixa");
    Check(std::isfinite(tipDist) && tipDist <= 1.1f, "XPBD preservou comprimento sem esticar demais");
    Check(sphereDist >= spheres[0].radius - 1e-3f, "XPBD respeitou colisao com esfera");
  }

  // 5) BVH4 com Morton Codes + RayQuery 4-way SIMD
  {
    std::vector<AABB> boxes(20);
    std::vector<char> valid(20, 1);
    for (size_t i = 0; i < 20; ++i) {
      const float x = static_cast<float>(i) * 2.f;
      boxes[i] = {{x - 0.5f, -0.5f, -0.5f}, {x + 0.5f, 0.5f, 0.5f}};
    }
    BVH4 bvh4;
    bvh4.Build(boxes, valid);
    int hits = 0;
    bvh4.Query({{3.8f, -0.2f, -0.2f}, {4.2f, 0.2f, 0.2f}}, [&](Entity e) {
      if (e == 2) ++hits;
    });
    Check(hits == 1, "BVH4 Query SIMD encontrou a caixa esperada");
    Entity rayEnt = kNoEntity;
    float maxT = 10.f;
    bvh4.RayQuery({10.f, 5.f, 0.f}, {0.f, -1.f, 0.f}, maxT, [&](Entity e, float&) { rayEnt = e; });
    Check(rayEnt == 5, "BVH4 RayQuery SIMD acertou a caixa esperada");
    Check(bvh4.Refit(boxes, valid), "BVH4 Refit manteve consistencia");
  }

  // 6) Wide-SIMD (multiplos contatos paralelos) + Soft Step com razao de massa 1000:1
  {
    std::vector<Transform> tf(11);
    std::vector<Rigidbody> rb(11);
    std::vector<Collider> col(11);

    // Chao
    tf[0].position = {0.f, -0.5f, 0.f};
    col[0].type = ShapeType::Box;
    col[0].extents = {100.f, 0.5f, 100.f};
    rb[0].SetMass(0.f);

    // 8 caixas independentes caindo no chao (ativa o caminho Wide-SIMD 4x no solver colorido)
    for (int i = 1; i <= 8; ++i) {
      tf[i].position = {static_cast<float>(i) * 4.f, 1.5f, 0.f};
      col[i].type = ShapeType::Box;
      col[i].extents = {0.5f, 0.5f, 0.5f};
      SetMassFromShape(rb[i], col[i], 1.f);
    }

    // Pilha de razao 50:1 (50 kg sobre 1 kg) com Soft Step
    tf[9].position = {-10.f, 0.5f, 0.f};
    col[9].type = ShapeType::Box;
    col[9].extents = {0.5f, 0.5f, 0.5f};
    SetMassFromShape(rb[9], col[9], 1.f);

    tf[10].position = {-10.f, 1.52f, 0.f};
    col[10].type = ShapeType::Box;
    col[10].extents = {0.5f, 0.5f, 0.5f};
    SetMassFromShape(rb[10], col[10], 50.f);

    PhysicsWorld world;
    world.enableSoftConstraints = true;
    world.solverIterations = 20;
    for (int f = 0; f < 240; ++f) {
      world.Simulate(tf, rb, col, 1.f / 60.f);
    }
    Check(std::isfinite(tf[9].position.y) && tf[9].position.y > 0.2f, "Soft Step estabilizou caixa de 1 kg sob 50 kg");
    Check(std::isfinite(tf[10].position.y) && tf[10].position.y > 1.0f && tf[10].position.y < 2.0f, "Soft Step manteve caixa de 50 kg sem explodir");
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Otimizacoes de CPU da fisica (plano 43): refit parcial da BVH4, Prepare incremental, politica do passo fixo.
namespace {
uint32_t gLcg = 12345u;
float Rnd() { gLcg = gLcg * 1664525u + 1013904223u; return static_cast<float>(gLcg >> 8) * (1.f / 16777216.f); }
bool SameNode(const BVH4Node& a, const BVH4Node& b) {
  for (int k = 0; k < 4; ++k) {
    if (a.child[k] != b.child[k]) return false;
    if (a.child[k] == BVH4Node::kEmpty) continue;
    if (a.minX[k] != b.minX[k] || a.minY[k] != b.minY[k] || a.minZ[k] != b.minZ[k] ||
        a.maxX[k] != b.maxX[k] || a.maxY[k] != b.maxY[k] || a.maxZ[k] != b.maxZ[k]) return false;
  }
  return true;
}
// Mundo pequeno: corpos dinamicos/estaticos informados e atalho para simular quadros de 1/60 s.
struct Mini {
  std::vector<Transform> t; std::vector<Rigidbody> r; std::vector<Collider> c; PhysicsWorld w;
  size_t add(Vec3 p, ShapeType s, Vec3 ext, float mass, float rad = 0.5f) {
    Transform tr; tr.position = p; Collider co; co.type = s; co.extents = ext; co.radius = rad; Rigidbody rb; SetMassFromShape(rb, co, mass);
    t.push_back(tr); c.push_back(co); r.push_back(rb); return t.size() - 1;
  }
  void run(int frames) { for (int i = 0; i < frames; ++i) w.Simulate(t, r, c, 1.f / 60.f); }
};
} // namespace

// O refit parcial (so as folhas mudadas + ancestrais) tem que produzir EXATAMENTE a mesma arvore do refit completo.
TEST(newtoon_bvh4_partial_refit_equals_full_refit) {
  const size_t n = 700;
  std::vector<AABB> boxes(n); std::vector<char> valid(n, 1);
  for (size_t i = 0; i < n; ++i) { const Vec3 c{Rnd() * 100.f, Rnd() * 30.f, Rnd() * 100.f}; const float h = 0.2f + Rnd(); boxes[i] = {c - Vec3{h, h, h}, c + Vec3{h, h, h}}; }
  BVH4 full, part;
  full.Build(boxes, valid); part.Build(boxes, valid);
  for (int round = 0; round < 5; ++round) {
    std::vector<Entity> changed;
    for (size_t i = 0; i < n; ++i) if (Rnd() < (round == 4 ? 0.9f : 0.05f)) {
      const Vec3 d{(Rnd() - 0.5f) * 8.f, (Rnd() - 0.5f) * 8.f, (Rnd() - 0.5f) * 8.f};
      boxes[i].min += d; boxes[i].max += d; changed.push_back(static_cast<Entity>(i));
    }
    CHECK(full.Refit(boxes, valid));
    CHECK(part.RefitPartial(boxes, valid, changed));
    bool same = full.nodes.size() == part.nodes.size();
    for (size_t k = 0; same && k < full.nodes.size(); ++k) same = SameNode(full.nodes[k], part.nodes[k]);
    CHECK(same);
  }
  // As consultas devolvem os mesmos corpos que a forca bruta.
  for (int q = 0; q < 40; ++q) {
    const Vec3 c{Rnd() * 100.f, Rnd() * 30.f, Rnd() * 100.f}; const AABB qb{c - Vec3{4.f, 4.f, 4.f}, c + Vec3{4.f, 4.f, 4.f}};
    std::vector<Entity> got, want;
    part.Query(qb, [&](Entity e) { got.push_back(e); });
    for (size_t i = 0; i < n; ++i) if (Overlaps(boxes[i], qb)) want.push_back(static_cast<Entity>(i));
    std::sort(got.begin(), got.end());
    CHECK(got == want);
  }
  // Caixa invalida na lista de mudados: recusa (o chamador reconstroi).
  boxes[3].min.x = std::nanf("");
  CHECK(!part.RefitPartial(boxes, valid, std::vector<Entity>{3}));
}

// Corpos dormindo/estaticos nao sao recalculados a cada passo, mas a BVH continua correta: o raycast pela BVH bate com a
// referencia por forca bruta, e um corpo dormindo ainda e acordado por um corpo que cai nele.
TEST(newtoon_incremental_prepare_keeps_bvh_consistent) {
  Mini s; s.add({0, -0.5f, 0}, ShapeType::Box, {30, 0.5f, 30}, 0.f);
  for (int i = 0; i < 60; ++i) s.add({(Rnd() - 0.5f) * 20.f, 0.5f + Rnd() * 6.f, (Rnd() - 0.5f) * 20.f}, i % 2 ? ShapeType::Sphere : ShapeType::Box, {0.4f, 0.4f, 0.4f}, 0.4f);
  s.run(600);   // a maioria dorme
  int sleeping = 0; for (auto& r : s.r) if (r.isSleeping) ++sleeping;
  CHECK(sleeping > 20);
  RaycastFilter f;
  for (int q = 0; q < 60; ++q) {
    const Vec3 o{(Rnd() - 0.5f) * 24.f, 8.f, (Rnd() - 0.5f) * 24.f};
    const RaycastHit a = s.w.Raycast(o, {0, -1, 0}, 40.f, f), b = s.w.RaycastBruteForce(o, {0, -1, 0}, 40.f, f);
    CHECK(a.hit == b.hit && (!a.hit || (a.entity == b.entity && std::fabs(a.distance - b.distance) < 1e-4f)));
  }
  // Uma esfera pesada cai sobre um corpo dormindo: ele precisa acordar (o par tem que ser achado mesmo sem recalculo).
  size_t sleeper = 0; for (size_t i = 1; i < s.r.size(); ++i) if (s.r[i].isSleeping) { sleeper = i; break; }
  CHECK(sleeper != 0);
  const Vec3 sp = s.t[sleeper].position;
  s.add({sp.x, sp.y + 3.f, sp.z}, ShapeType::Sphere, {}, 20.f, 0.5f);
  bool woke = false;
  for (int i = 0; i < 90 && !woke; ++i) { s.run(1); woke = !s.r[sleeper].isSleeping; }
  CHECK(woke);
}

// Um corpo estatico teletransportado por fora (sem acordar ninguem) e visto em ate 32 passos; um cinematico movido por
// fora e visto no passo seguinte.
TEST(newtoon_external_moves_are_picked_up_by_incremental_prepare) {
  {
    Mini s; s.w.enableExternalVerifyProbe = true;
    const size_t plat = s.add({0, -20, 0}, ShapeType::Box, {5, 0.5f, 5}, 0.f);   // plataforma estatica longe
    const size_t ball = s.add({0, 6, 0}, ShapeType::Sphere, {}, 1.f, 0.5f);
    s.run(2);
    s.t[plat].position = {0, 0, 0};   // teletransporte sem notificacao (exercita sonda de integridade)
    s.run(180);
    CHECK(s.t[ball].position.y > -0.5f && s.t[ball].position.y < 1.5f);   // pousou na plataforma em vez de cair para sempre
  }
  {
    Mini s; const size_t k = s.add({0, -30, 0}, ShapeType::Box, {5, 0.5f, 5}, 0.f); s.r[k].isKinematic = true; s.r[k].inverseMass = 0.f;
    const size_t ball = s.add({0, 4, 0}, ShapeType::Sphere, {}, 1.f, 0.5f);
    s.run(2);
    s.t[k].position = {0, 2.5f, 0};   // sobe de uma vez, na frente da bola
    float minY = 100.f; for (int i = 0; i < 90; ++i) { s.run(1); minY = std::min(minY, s.t[ball].position.y); }
    CHECK(minY > 2.4f);               // a bola nao atravessou o cinematico
  }
}

// emitStayEvents = false: so Enter/Exit; o padrao (true) continua gerando Stay.
TEST(newtoon_stay_events_can_be_disabled) {
  for (int mode = 0; mode < 2; ++mode) {
    Mini s; s.add({0, -0.5f, 0}, ShapeType::Box, {10, 0.5f, 10}, 0.f); s.add({0, 0.52f, 0}, ShapeType::Box, {0.5f, 0.5f, 0.5f}, 1.f);
    s.w.emitStayEvents = (mode == 0);
    int enter = 0, stay = 0;
    for (int i = 0; i < 30; ++i) { s.run(1); for (auto& e : s.w.GetCollisionEvents()) { if (e.type == CollisionType::Enter) ++enter; if (e.type == CollisionType::Stay) ++stay; } s.w.ClearEvents(); }
    CHECK(enter >= 1);
    CHECK(mode == 0 ? stay > 0 : stay == 0);
  }
}

// Politica do passo fixo: orcamento de tempo e passo adaptativo para mundos lentos.
TEST(newtoon_step_budget_and_adaptive_step) {
  {
    Mini s; s.add({0, 10, 0}, ShapeType::Sphere, {}, 1.f);
    s.w.stepBudgetMs = 1e-6f;   // estoura depois do primeiro passo
    s.w.Simulate(s.t, s.r, s.c, 4.f / 60.f + 1e-4f);   // pede 4 passos
    CHECK(s.w.stats.steps == 1 && s.w.stats.hitStepLimit);
    s.w.Simulate(s.t, s.r, s.c, 1.f / 60.f + 1e-4f);   // sem passos sobrando: o orcamento nao interfere
    CHECK(s.w.stats.steps == 1 && !s.w.stats.hitStepLimit);
  }
  {
    // Mundo pesado (orcamento estoura no 1o passo): o tempo simulado acompanha o relogio com passo maior, em vez de
    // descartar o atraso e deixar o jogo em camera lenta. Desligado, volta ao corte antigo.
    for (int keep = 0; keep < 2; ++keep) {
      Mini s; s.add({0, 10, 0}, ShapeType::Sphere, {}, 1.f);
      s.w.keepRealTime = (keep == 1);
      s.w.stepBudgetMs = 1e-6f;
      s.w.Simulate(s.t, s.r, s.c, 1.f / 60.f + 1e-4f);   // mede o custo de um passo
      s.w.Simulate(s.t, s.r, s.c, 3.f / 60.f + 1e-4f);   // pede 3 passos; cabe 1
      CHECK(s.w.stats.steps == 1);
      if (keep) CHECK(std::abs(s.w.stats.simulatedSec - 3.f / 60.f) < 1e-4f && !s.w.stats.hitStepLimit);
      else CHECK(std::abs(s.w.stats.simulatedSec - 1.f / 60.f) < 1e-4f && s.w.stats.hitStepLimit);
    }
  }
  {
    // Corpo lento no vazio (sem gravidade, 0,1 m/s): com o adaptativo ligado o numero de passos cai quase pela metade.
    auto runCase = [&](bool adaptive, int& totalSteps, float& x) {
      Mini s; const size_t b = s.add({0, 0, 0}, ShapeType::Sphere, {}, 1.f);
      s.r[b].useGravity = false; s.r[b].velocity = {0.1f, 0, 0}; s.r[b].linearDamping = 0.f;
      s.w.enableAdaptiveStep = adaptive; s.w.slowHoldSteps = 5;
      totalSteps = 0;
      for (int i = 0; i < 240; ++i) { s.w.Simulate(s.t, s.r, s.c, 1.f / 60.f); totalSteps += s.w.stats.steps; CHECK(s.w.Alpha() >= 0.f && s.w.Alpha() <= 1.f); }
      x = s.t[b].position.x;
    };
    int stepsOff = 0, stepsOn = 0; float xOff = 0, xOn = 0;
    runCase(false, stepsOff, xOff); runCase(true, stepsOn, xOn);
    CHECK(stepsOff == 240);
    CHECK(stepsOn < 150 && stepsOn > 100);                     // ~5 + 235/2
    CHECK(std::fabs(xOn - xOff) < 0.02f && std::fabs(xOff - 0.4f) < 0.02f);   // 240 quadros = 4 s a 0,1 m/s
    // Um corpo rapido volta ao passo normal logo.
    Mini s; const size_t b = s.add({0, 0, 0}, ShapeType::Sphere, {}, 1.f);
    s.r[b].useGravity = false; s.r[b].velocity = {0.1f, 0, 0}; s.r[b].linearDamping = 0.f;
    s.w.enableAdaptiveStep = true; s.w.slowHoldSteps = 5;
    for (int i = 0; i < 60; ++i) s.w.Simulate(s.t, s.r, s.c, 1.f / 60.f);
    CHECK(s.w.stats.slowStepping || s.w.stats.steps == 0);
    s.r[b].velocity = {20.f, 0, 0};
    int steps = 0; for (int i = 0; i < 10; ++i) { s.w.Simulate(s.t, s.r, s.c, 1.f / 60.f); steps += s.w.stats.steps; }
    CHECK(steps >= 9 && !s.w.stats.slowStepping);
  }
}

// Interpolacao: corpo parado devolve a propria pose; corpo em movimento fica entre o estado anterior e o atual.
TEST(newtoon_interpolation_with_incremental_previous_state) {
  Mini s; s.add({0, -0.5f, 0}, ShapeType::Box, {10, 0.5f, 10}, 0.f);
  const size_t b = s.add({0, 5, 0}, ShapeType::Sphere, {}, 1.f);
  s.w.Simulate(s.t, s.r, s.c, 1.f / 60.f * 1.5f);   // 1 passo e meio passo de sobra
  std::vector<Transform> out; s.w.GetInterpolatedTransforms(s.t, out);
  CHECK(out.size() == s.t.size());
  CHECK(out[0].position.y == s.t[0].position.y);                               // estatico: igual
  CHECK(out[b].position.y > s.t[b].position.y && out[b].position.y < 5.f);     // entre o estado anterior (y=5) e o atual
}

// WS-02: Compactacao de memoria (SoA/AoSoA), contratos explicitos de tamanho/dt, sanitizacao NaN/Inf e Collider::enabled.
TEST(newtoon_ws02_compaction_contracts_and_sanitization) {
  CHECK(sizeof(Vec3) == 12);
  CHECK(sizeof(SymMat3) == 24);
  CHECK(sizeof(AABB) == 24);
  CHECK(sizeof(Transform) == 40);
  CHECK(sizeof(Rigidbody) <= 128);
  CHECK(sizeof(Collider) <= 96);

  // 1) Contrato explicito de tamanhos divergentes e dt invalido
  {
    std::vector<Transform> tf(3);
    std::vector<Rigidbody> rb(2);
    std::vector<Collider> col(3);
    PhysicsWorld w;
    CHECK(!w.Simulate(tf, rb, col, 1.f / 60.f));
    CHECK(w.stats.contractError && !w.LastError().empty());
    CHECK(!w.Rebuild(tf, rb, col));
    CHECK(w.stats.contractError);

    rb.resize(3);
    CHECK(!w.Simulate(tf, rb, col, std::nanf("")));
    CHECK(w.stats.contractError);
    CHECK(!w.Simulate(tf, rb, col, -0.1f));
    CHECK(w.stats.contractError);
    CHECK(w.Simulate(tf, rb, col, 1.f / 60.f));
    CHECK(!w.stats.contractError);
  }

  // 2) Sanitizacao de NaN/Inf sem contaminar corpos vizinhos nem a BVH4
  {
    Mini s;
    s.add({0, -0.5f, 0}, ShapeType::Box, {20, 0.5f, 20}, 0.f);
    const size_t okBody = s.add({-2, 2, 0}, ShapeType::Box, {0.5f, 0.5f, 0.5f}, 1.f);
    const size_t badBody = s.add({2, 2, 0}, ShapeType::Sphere, {}, 1.f, 0.5f);
    s.r[badBody].velocity = {std::nanf(""), std::numeric_limits<float>::infinity(), 0.f};
    s.r[badBody].forceAccumulator = {0.f, std::nanf(""), 0.f};
    CHECK(s.w.Simulate(s.t, s.r, s.c, 1.f / 60.f));
    CHECK(s.w.stats.sanitizedBodies >= 1);
    CHECK(s.t[badBody].position.IsFinite() && s.r[badBody].velocity.IsFinite());
    CHECK(s.t[okBody].position.IsFinite());
  }

  // 3) Desativacao limpa via Collider::enabled = false (sem teletransportar para 1e7f)
  {
    Mini s;
    s.add({0, -0.5f, 0}, ShapeType::Box, {20, 0.5f, 20}, 0.f);
    const size_t blocker = s.add({0, 2.f, 0}, ShapeType::Box, {2.f, 0.5f, 2.f}, 0.f);
    const size_t ball = s.add({0, 5.f, 0}, ShapeType::Sphere, {}, 1.f, 0.4f);
    s.w.Rebuild(s.t, s.r, s.c);
    CHECK(s.w.Raycast({0, 10.f, 0}, {0, -1.f, 0}, 20.f).entity == ball);
    CHECK(s.w.Raycast({0, 3.5f, 0}, {0, -1.f, 0}, 20.f).entity == blocker);

    // Desabilita o obstaculo no meio da simulacao: a bola deve atravessar ate o chao e o raycast nao deve ve-lo
    s.c[blocker].enabled = false;
    s.w.NotifyBodyChanged(static_cast<Entity>(blocker));
    s.run(90);
    CHECK(s.t[ball].position.y < 1.2f && s.t[ball].position.y > 0.2f);
    CHECK(s.w.Raycast({0, 3.5f, 0}, {0, -1.f, 0}, 20.f).entity != blocker);
  }

  // 4) PhysicsBodyHandle igualdade e validade
  {
    PhysicsBodyHandle h0{}, h1{4, 1}, h2{4, 2};
    CHECK(!h0.IsValid() && h1.IsValid());
    CHECK(h1 != h2);
  }
}

TEST(newtoon_ws03_activity_registry_and_ring_events) {
  // 1) Registro explicito O(A+K+D) com enableExternalVerifyProbe = false: teleporte notificado e visto imediatamente
  {
    Mini s;
    s.w.enableExternalVerifyProbe = false;
    const size_t plat = s.add({0, -20, 0}, ShapeType::Box, {5, 0.5f, 5}, 0.f);
    const size_t ball = s.add({0, 3, 0}, ShapeType::Sphere, {}, 1.f, 0.5f);
    s.w.Rebuild(s.t, s.r, s.c);
    CHECK(s.w.ActivityRegistry().awakeBodies.size() == 1);

    s.t[plat].position = {0, 0, 0};
    s.w.NotifyBodyDirty(static_cast<Entity>(plat));
    s.run(180);
    CHECK(s.t[ball].position.y > 0.4f && s.t[ball].position.y < 1.5f);
    CHECK(s.r[ball].isSleeping);

    // Proximo passo compacta awakeBodies -> 0 e entra em idle O(1)
    s.run(2);
    CHECK(s.w.ActivityRegistry().awakeBodies.empty());
    CHECK(s.w.stats.idleSteps >= 1);

    // Acorda explicitamente via NotifyBodyAwake e aplica impulso
    s.r[ball].AddImpulse({0.f, 6.f, 0.f});
    s.w.NotifyBodyAwake(static_cast<Entity>(ball));
    s.run(10);
    CHECK(s.t[ball].position.y > 1.2f);
  }

  // 2) EventRingBuffer: politica de overflow drop-oldest sem realocacao/memmove
  {
    Mini s;
    s.w.enableExternalVerifyProbe = false;
    s.w.SetEventCapacity(4);
    s.add({0, -0.5f, 0}, ShapeType::Box, {20, 0.5f, 20}, 0.f);
    for (int i = 0; i < 8; ++i) {
      s.add({static_cast<float>(i) * 2.f, 0.6f, 0.f}, ShapeType::Sphere, {}, 1.f, 0.5f);
    }
    s.run(30);
    CHECK(s.w.GetCollisionEvents().size() <= 4);
    CHECK(s.w.GetCollisionEvents().dropped() > 0);
    s.w.ClearEvents();
    CHECK(s.w.GetCollisionEvents().empty());
  }
}

TEST(newtoon_ws04_partitioned_bvh_and_topological_refit) {
  // 1) RefitPartial topologico + garantia de profundidade da pilha BVH4
  {
    constexpr size_t N = 500;
    std::vector<AABB> boxes(N);
    std::vector<char> valid(N, 1);
    for (size_t i = 0; i < N; ++i) {
      const Vec3 c{static_cast<float>(i % 25) * 2.f, 0.f, static_cast<float>(i / 25) * 2.f};
      boxes[i] = {c - Vec3{0.4f, 0.4f, 0.4f}, c + Vec3{0.4f, 0.4f, 0.4f}};
    }
    BVH4 bvhTopo, bvhFull;
    bvhTopo.Build(boxes, valid);
    bvhFull.Build(boxes, valid);
    CHECK(bvhTopo.MaxDepth() >= 1 && 3 * bvhTopo.MaxDepth() + 1 <= BVH4::kStack);

    std::vector<Entity> moved{0, 17, 123, 499};
    for (Entity e : moved) {
      boxes[e].min += Vec3{0.25f, 1.5f, -0.3f};
      boxes[e].max += Vec3{0.25f, 1.5f, -0.3f};
    }
    CHECK(bvhTopo.RefitPartial(boxes, valid, moved));
    CHECK(bvhFull.Refit(boxes, valid));
    CHECK(bvhTopo.nodes.size() == bvhFull.nodes.size());
    for (size_t i = 0; i < bvhTopo.nodes.size(); ++i) {
      for (int k = 0; k < 4; ++k) {
        CHECK(std::fabs(bvhTopo.nodes[i].minX[k] - bvhFull.nodes[i].minX[k]) < 1e-6f);
        CHECK(std::fabs(bvhTopo.nodes[i].maxY[k] - bvhFull.nodes[i].maxY[k]) < 1e-6f);
      }
    }
  }

  // 2) Arvores particionadas (Static + Dynamic + Kinematic) + mudanca de mobilidade em runtime
  {
    Mini s;
    s.add({0, -0.5f, 0}, ShapeType::Box, {30, 0.5f, 30}, 0.f);                     // static
    const size_t dyn = s.add({0, 2.f, 0}, ShapeType::Sphere, {}, 1.f, 0.5f);      // dynamic
    const size_t kin = s.add({4, 1.f, 0}, ShapeType::Box, {0.5f, 0.5f, 0.5f}, 0.f);
    s.r[kin].isKinematic = true;
    const size_t flip = s.add({-4, 3.f, 0}, ShapeType::Box, {0.5f, 0.5f, 0.5f}, 0.f); // nasce static
    s.w.Rebuild(s.t, s.r, s.c);

    // Raycast encontra todas as 3 arvores exatamente igual a forca bruta
    RaycastFilter f;
    for (float x : {0.f, 4.f, -4.f}) {
      const RaycastHit a = s.w.Raycast({x, 10.f, 0.f}, {0, -1, 0}, 20.f, f);
      const RaycastHit b = s.w.RaycastBruteForce({x, 10.f, 0.f}, {0, -1, 0}, 20.f, f);
      CHECK(a.hit && b.hit && a.entity == b.entity && std::fabs(a.distance - b.distance) < 1e-4f);
    }

    // Promove `flip` de static para dynamic em runtime e verifica queda ate o chao
    SetMassFromShape(s.r[flip], s.c[flip], 1.f);
    s.r[flip].WakeUp();
    s.w.NotifyBodyChanged(static_cast<Entity>(flip));
    s.run(120);
    CHECK(s.t[flip].position.y < 1.0f && s.t[flip].position.y > 0.3f);
    CHECK(s.t[dyn].position.y < 1.0f && s.t[dyn].position.y > 0.3f);
  }
}

TEST(newtoon_ws05_islands_simlod_and_mt_determinism) {
  // 1) Ilhas independentes nao sao fundidas pelo chao estatico
  {
    Mini s;
    s.add({0, -0.5f, 0}, ShapeType::Box, {100, 0.5f, 100}, 0.f);
    for (int col = 0; col < 10; ++col) {
      s.add({static_cast<float>(col) * 4.f, 0.49f, 0.f}, ShapeType::Box, {0.5f, 0.5f, 0.5f}, 1.f);
      s.add({static_cast<float>(col) * 4.f, 1.48f, 0.f}, ShapeType::Box, {0.5f, 0.5f, 0.5f}, 1.f);
    }
    s.run(5);
    CHECK(s.w.SolverIslands().size() == 10);
  }

  // 2) Simulation LOD: preserva velocidade em Dormant e retoma sem salto ao reentrar em Full
  {
    Mini s;
    s.w.gravity = {0.f, 0.f, 0.f};
    s.w.simLod.enabled = true;
    s.w.simLod.focus = {0.f, 0.f, 0.f};
    s.w.simLod.fullRadius = 10.f;
    s.w.simLod.reducedRadius = 20.f;
    s.w.simLod.proxyRadius = 30.f;
    const size_t nearB = s.add({2.f, 0.f, 0.f}, ShapeType::Sphere, {}, 1.f, 0.5f);
    const size_t dormB = s.add({100.f, 0.f, 0.f}, ShapeType::Sphere, {}, 1.f, 0.5f);
    s.r[nearB].linearDamping = 0.f; s.r[nearB].velocity = {2.f, 0.f, 0.f};
    s.r[dormB].linearDamping = 0.f; s.r[dormB].velocity = {3.f, 0.f, 0.f};
    s.w.Rebuild(s.t, s.r, s.c);

    s.run(30);
    CHECK(s.t[nearB].position.x > 2.5f);
    CHECK(std::fabs(s.t[dormB].position.x - 100.f) < 1e-5f);
    CHECK(std::fabs(s.r[dormB].velocity.x - 3.f) < 1e-5f);  // velocidade preservada em Dormant

    // Move foco para perto de dormB: deve retomar o movimento com a velocidade preservada
    s.w.simLod.focus = {100.f, 0.f, 0.f};
    s.run(30);
    CHECK(s.t[dormB].position.x > 101.0f);
  }

  // 3) Determinismo multi-thread com 1, 2, 4 e 8 workers (secao 7.1)
  {
    struct PoolGuard {
      ~PoolGuard() { tool::ParallelPool::get().setMaxActiveThreads(0); }
    } guard;

    auto runWithThreads = [](size_t maxT) {
      tool::ParallelPool::get().setMaxActiveThreads(maxT);
      Mini s;
      s.add({0, -0.5f, 0}, ShapeType::Box, {50, 0.5f, 50}, 0.f);
      for (int i = 0; i < 32; ++i) {
        s.add({static_cast<float>(i % 8) * 1.6f, 0.6f + static_cast<float>(i / 8) * 1.05f, 0.f},
              ShapeType::Box, {0.5f, 0.5f, 0.5f}, 1.f);
      }
      s.run(60);
      return s.t;
    };

    const auto ref = runWithThreads(1);
    for (size_t tCount : {size_t{2}, size_t{4}, size_t{8}}) {
      const auto cur = runWithThreads(tCount);
      CHECK(cur.size() == ref.size());
      for (size_t i = 0; i < ref.size(); ++i) {
        CHECK((cur[i].position - ref[i].position).SqrMagnitude() < 1e-8f);
      }
    }
  }
}
