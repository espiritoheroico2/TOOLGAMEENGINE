// Testes da biblioteca de particulas ECS (engine/particles_ecs): emissao, vida, reuso da pool, budget,
// leitura de dados, registros de material/malha/shader e o teste de tempo de 1 milhao de particulas.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "test.hpp"
#include "tool/particles_ecs/material.hpp"
#include "tool/particles_ecs/mesh.hpp"
#include "tool/particles_ecs/world.hpp"

using namespace tool::particles_ecs;

namespace {

// Orcamento de um passo de simulacao de 1 milhao de particulas vivas: um quadro de 60 Hz (16,7 ms).
// Enforcado so em Release (NDEBUG); em Debug o tempo e so impresso.
constexpr double kMillionStepBudgetMs = 1000.0 / 60.0;

// Descricao basica: emissor de pontos, vida longa, sem movimento, sem modulos. Cada teste ajusta o que precisa.
EmitterDesc basicDesc(u32 capacity, f32 rate = 0.0f, f32 life = 100.0f) {
  EmitterDesc d;
  d.spawn.rate = rate;
  d.spawn.maxParticles = capacity;
  d.spawn.lifeMin = d.spawn.lifeMax = life;
  d.spawn.speedMin = d.spawn.speedMax = 0.0f;
  d.spawn.sizeMin = d.spawn.sizeMax = 1.0f;
  d.spawn.seed = 42;
  return d;
}

// Verdadeiro se a e b diferem no maximo por eps.
bool near(double a, double b, double eps) { return std::fabs(a - b) <= eps; }

double ms(std::chrono::steady_clock::time_point a, std::chrono::steady_clock::time_point b) {
  return std::chrono::duration<double, std::milli>(b - a).count();
}

}  // namespace

// (1) Emissao continua: 1000 particulas por segundo, 60 passos de 1/60 s = 1 s -> 1000 criadas (tolerancia de 1 por arredondamento).
TEST(particles_ecs_emission_rate_count) {
  ParticleWorld world(100000);
  EmitterHandle h = world.create(basicDesc(100000, 1000.0f));
  CHECK(world.valid(h));
  for (int i = 0; i < 60; ++i) world.step(1.0f / 60.0f);
  const EmitterComponent* e = world.get(h);
  CHECK(e != nullptr);
  CHECK(e != nullptr && near(static_cast<double>(e->spawned), 1000.0, 1.0));
  CHECK(e != nullptr && e->dropped == 0);
}

// (2) Rajada maior que a capacidade do emissor: so o que cabe nasce, o resto conta como descartado.
TEST(particles_ecs_burst_respects_pool_cap) {
  ParticleWorld world(1000);
  EmitterHandle h = world.create(basicDesc(100));
  world.burst(h, 500);
  world.step(0.016f);
  const EmitterComponent* e = world.get(h);
  CHECK(e != nullptr);
  CHECK(e != nullptr && e->pool.alive() == 100);
  CHECK(e != nullptr && e->spawned == 100);
  CHECK(e != nullptr && e->dropped == 400);
}

// (3) Vida: uma particula com vida 0,5 s vive ate o passo em que a idade chega a 0,5 e some.
TEST(particles_ecs_lifetime_kills_rows) {
  ParticleWorld world(1000);
  EmitterHandle h = world.create(basicDesc(100, 0.0f, 0.5f));
  world.burst(h, 50);
  world.step(0.25f);
  const EmitterComponent* e = world.get(h);
  CHECK(e != nullptr && e->pool.alive() == 50);   // idade 0,25: todas vivas
  world.step(0.25f);                              // idade 0,5: todas mortas
  CHECK(e != nullptr && e->pool.alive() == 0);
  CHECK(e != nullptr && e->killed == 50);
}

// (4) Reuso da pool: depois que as linhas morrem, novas emissoes reaproveitam a mesma memoria (capacidade nao cresce).
TEST(particles_ecs_pool_reuse_no_growth) {
  ParticleWorld world(1000);
  EmitterHandle h = world.create(basicDesc(64, 0.0f, 0.1f));
  world.burst(h, 64);
  world.step(0.2f);                               // todas morrem (vida 0,1 < 0,2)
  const EmitterComponent* e = world.get(h);
  CHECK(e != nullptr && e->pool.alive() == 0);
  const size_t rowsBefore = e != nullptr ? e->pool.px.size() : 0;
  world.burst(h, 64);                             // segunda leva: deve caber nas mesmas 64 linhas
  world.step(0.01f);
  CHECK(e != nullptr && e->pool.alive() == 64);
  CHECK(e != nullptr && e->spawned == 128);
  CHECK(e != nullptr && e->dropped == 0);
  CHECK(e != nullptr && e->pool.capacity() == 64);
  CHECK(e != nullptr && e->pool.px.size() == rowsBefore);   // nenhum vetor cresceu
}

// (5) Budget do mundo: a soma das capacidades nao passa do budget; destruir libera a reserva; handle antigo deixa de valer.
TEST(particles_ecs_world_budget_and_handles) {
  ParticleWorld world(100);
  EmitterHandle a = world.create(basicDesc(80));
  EmitterHandle b = world.create(basicDesc(40));   // 80 + 40 > 100: recusado
  EmitterHandle c = world.create(basicDesc(20));   // 80 + 20 = 100: aceito
  CHECK(world.valid(a));
  CHECK(!world.valid(b));
  CHECK(world.valid(c));
  CHECK(world.reservedCapacity() == 100);
  world.destroy(a);
  CHECK(!world.valid(a));                          // handle obsoleto
  CHECK(world.reservedCapacity() == 20);
  EmitterHandle d = world.create(basicDesc(40));   // cabe agora (20 + 40 = 60)
  CHECK(world.valid(d));
  CHECK(!world.valid(a));                          // o slot foi reaproveitado, mas a geracao antiga nao vale
  CHECK(world.stats().emitters == 2);
}

// (6) Gravidade e integracao: velocidade 0, gravidade -10 em Y, passo 0,1 s -> vy = -1 e y cai 0,1 (de 5 para 4,9).
TEST(particles_ecs_gravity_integration) {
  ParticleWorld world(100);
  EmitterDesc d = basicDesc(10);
  d.origin = Vec3{0.0f, 5.0f, 0.0f};
  ModuleDesc g;
  g.kind = ModuleKind::Gravity;
  g.gravity = Vec3{0.0f, -10.0f, 0.0f};
  d.modules.push_back(g);
  EmitterHandle h = world.create(d);
  world.burst(h, 1);
  world.step(0.1f);
  const EmitterComponent* e = world.get(h);
  CHECK(e != nullptr && e->pool.alive() == 1);
  CHECK(e != nullptr && near(e->pool.vy[0], -1.0, 1e-4));
  CHECK(e != nullptr && near(e->pool.py[0], 4.9, 1e-4));
}

// (7) Curvas de vida: tamanho cai de 1 a 0 e cor vai de branco a preto transparente; em t = 0,5 (idade 0,5 de vida 1) o meio-termo.
TEST(particles_ecs_size_color_over_life) {
  ParticleWorld world(100);
  EmitterDesc d = basicDesc(10, 0.0f, 1.0f);
  d.spawn.sizeMin = d.spawn.sizeMax = 2.0f;
  d.spawn.color = packRgba8(255, 255, 255, 255);
  ModuleDesc s;
  s.kind = ModuleKind::SizeOverLife;
  s.sizeStart = 1.0f;
  s.sizeEnd = 0.0f;
  d.modules.push_back(s);
  ModuleDesc c;
  c.kind = ModuleKind::ColorOverLife;
  c.colorStart = packRgba8(255, 255, 255, 255);
  c.colorEnd = packRgba8(0, 0, 0, 0);
  d.modules.push_back(c);
  EmitterHandle h = world.create(d);
  world.burst(h, 1);
  world.step(0.5f);
  const EmitterComponent* e = world.get(h);
  CHECK(e != nullptr && e->pool.alive() == 1);
  // Tamanho do nascimento 2 * lerp(1, 0, 0,5) = 1.
  CHECK(e != nullptr && near(e->pool.size[0], 1.0, 1e-4));
  // Cor: lerp(255, 0, 0,5) = 128 em cada canal (com arredondamento); o tamanho do nascimento continua em size0.
  CHECK(e != nullptr && near(static_cast<double>(channel(e->pool.color[0], 0)), 128.0, 1.0));
  CHECK(e != nullptr && near(static_cast<double>(channel(e->pool.color[0], 3)), 128.0, 1.0));
  CHECK(e != nullptr && near(e->pool.size0[0], 2.0, 1e-6));
}

// (8) Determinismo: dois mundos com os mesmos dados dao o mesmo resultado bit a bit (50 mil particulas, varias threads).
TEST(particles_ecs_deterministic_spawn) {
  auto run = [](std::vector<f32>& out) {
    ParticleWorld world(60000);
    EmitterDesc d = basicDesc(60000, 0.0f, 5.0f);
    d.spawn.shape = EmitShape::Sphere;
    d.spawn.radius = 2.0f;
    d.spawn.speedMin = 1.0f;
    d.spawn.speedMax = 3.0f;
    d.spawn.coneDeg = 60.0f;
    d.spawn.seed = 7;
    ModuleDesc g;
    g.kind = ModuleKind::Gravity;
    d.modules.push_back(g);
    EmitterHandle h = world.create(d);
    world.burst(h, 50000);
    for (int i = 0; i < 3; ++i) world.step(1.0f / 60.0f);
    const EmitterComponent* e = world.get(h);
    out.assign(e->pool.px.begin(), e->pool.px.begin() + e->pool.alive());
  };
  std::vector<f32> a, b;
  run(a);
  run(b);
  CHECK(a.size() == 50000);
  CHECK(a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(f32)) == 0);
}

// (9) Teto de nascimento por passo no mundo inteiro: dois emissores pedem 8 cada, o passo so deixa 10.
TEST(particles_ecs_spawn_budget_per_step) {
  ParticleWorld world(1000);
  EmitterHandle a = world.create(basicDesc(100));
  EmitterHandle b = world.create(basicDesc(100));
  world.setSpawnBudgetPerStep(10);
  world.burst(a, 8);
  world.burst(b, 8);
  world.step(0.016f);
  const WorldStats st = world.stats();
  CHECK(st.spawned == 10);
  CHECK(st.dropped == 6);
  CHECK(st.alive == 10);
  // Mesmo que `a` e `b` sejam validos, o budget e so do passo: no passo seguinte nascem mais.
  world.step(0.016f);
  CHECK(world.stats().spawned == 10);   // sem rajada nova, nada nasce
}

// (10) Registros: material por id e nome, gancho de shader por nome, malhas embutidas com contagens certas.
TEST(particles_ecs_registry_material_mesh_shader) {
  MaterialLibrary mats;
  Material smoke;
  smoke.name = "smoke";
  smoke.color[0] = 0.5f;
  smoke.alpha = 0.8f;
  smoke.shader = "particle_unlit";
  const u32 smokeId = mats.add(smoke);
  CHECK(smokeId == 0);
  CHECK(mats.find("smoke") == smokeId);
  CHECK(mats.find("nao_existe") == kNone);
  CHECK(mats.get(smokeId) != nullptr && mats.get(smokeId)->shader == "particle_unlit");
  CHECK(mats.get(99) == nullptr);

  ShaderRegistry shaders;
  auto bind = [](const Material&, void*) {};
  CHECK(shaders.add("particle_unlit", bind));
  CHECK(!shaders.add("", bind));                 // nome vazio recusado
  CHECK(!shaders.add("sem_gancho", nullptr));    // gancho nulo recusado
  CHECK(shaders.find("particle_unlit") == bind);
  CHECK(shaders.find("sem_gancho") == nullptr);

  MeshLibrary meshes;
  const u32 cube = meshes.find("cube");
  CHECK(cube != kNone);
  CHECK(meshes.get(cube) != nullptr && meshes.get(cube)->vertexCount() == 8);
  CHECK(meshes.get(cube) != nullptr && meshes.get(cube)->triangleCount() == 12);
  const u32 sphere = meshes.find("sphere");
  CHECK(meshes.get(sphere) != nullptr && meshes.get(sphere)->triangleCount() == 12 * 8 * 2);
  CHECK(meshes.get(sphere) != nullptr && meshes.get(sphere)->vertexCount() == 13 * 9);
  CHECK(meshes.find("quad") != kNone && meshes.find("nao_existe") == kNone);
}

// (11) Lotes de desenho: um lote por emissor com particulas, com a contagem viva e a malha/material do emissor.
TEST(particles_ecs_draw_batches) {
  ParticleWorld world(1000);
  EmitterDesc d = basicDesc(50);
  d.mesh = 1;
  d.material = 2;
  EmitterHandle h = world.create(d);
  EmitterHandle empty = world.create(basicDesc(50));   // sem particulas: nao gera lote
  (void)empty;
  world.burst(h, 30);
  world.step(0.016f);
  int batches = 0;
  u32 count = 0, mesh = kNone, material = kNone;
  world.collectDraws([&](const DrawBatch& b) {
    ++batches;
    count = b.count;
    mesh = b.mesh;
    material = b.material;
    CHECK(b.px != nullptr && b.color != nullptr && b.size != nullptr);
  });
  CHECK(batches == 1);
  CHECK(count == 30);
  CHECK(mesh == 1);
  CHECK(material == 2);
}

// (12) Milhao de particulas: cria 1.000.000 de uma vez e mede o passo com modulos tipicos (gravidade, arrasto, tamanho e cor).
// Mede o nascimento (primeiro passo) e 20 passos seguidos de simulacao com todas as 1.000.000 vivas.
// O orcamento (kMillionStepBudgetMs) so e enforcado em Release; o tempo medido e sempre impresso.
TEST(particles_ecs_million_step_time_budget) {
  constexpr u32 kMillion = 1000000;
  ParticleWorld world(kMillion);
  EmitterDesc d = basicDesc(kMillion, 0.0f, 1000.0f);   // vida longa: ninguem morre durante o teste
  d.spawn.shape = EmitShape::Box;
  d.spawn.boxHalf = Vec3{5.0f, 0.5f, 5.0f};
  d.spawn.speedMin = 0.5f;
  d.spawn.speedMax = 2.0f;
  d.spawn.coneDeg = 30.0f;
  d.spawn.sizeMin = 0.1f;
  d.spawn.sizeMax = 0.3f;
  ModuleDesc g;
  g.kind = ModuleKind::Gravity;
  g.gravity = Vec3{0.0f, -9.8f, 0.0f};
  d.modules.push_back(g);
  ModuleDesc dr;
  dr.kind = ModuleKind::Drag;
  dr.drag = 0.4f;
  d.modules.push_back(dr);
  ModuleDesc sz;
  sz.kind = ModuleKind::SizeOverLife;
  sz.sizeStart = 1.0f;
  sz.sizeEnd = 0.5f;
  d.modules.push_back(sz);
  ModuleDesc co;
  co.kind = ModuleKind::ColorOverLife;
  co.colorStart = packRgba8(255, 180, 50, 255);
  co.colorEnd = packRgba8(40, 40, 40, 0);
  d.modules.push_back(co);
  EmitterHandle h = world.create(d);
  CHECK(world.valid(h));
  world.burst(h, kMillion);

  const f32 dt = 1.0f / 60.0f;
  const auto t0 = std::chrono::steady_clock::now();
  world.step(dt);   // nascimento de 1 milhao + primeiro passo
  const auto t1 = std::chrono::steady_clock::now();
  const EmitterComponent* e = world.get(h);
  CHECK(e != nullptr && e->pool.alive() == kMillion);
  CHECK(e != nullptr && e->dropped == 0);

  // 20 passos com 1 milhao vivas: guarda mediana, minimo e maximo.
  std::vector<double> times;
  for (int i = 0; i < 20; ++i) {
    const auto a = std::chrono::steady_clock::now();
    world.step(dt);
    times.push_back(ms(a, std::chrono::steady_clock::now()));
  }
  std::sort(times.begin(), times.end());
  const double median = times[times.size() / 2];
  std::printf("    1.000.000 particulas: nascimento + 1o passo %.3f ms | passo estavel mediana %.3f ms (min %.3f, max %.3f) | orcamento %.2f ms | backend %s\n",
              ms(t0, t1), median, times.front(), times.back(), kMillionStepBudgetMs, world.backendName());
#ifdef NDEBUG
  CHECK(median <= kMillionStepBudgetMs);
#else
  std::printf("    (build de debug: orcamento de tempo nao enforcado; medir em Release)\n");
#endif
  CHECK(e != nullptr && e->pool.alive() == kMillion);   // nenhuma particula perdida durante os passos
}
