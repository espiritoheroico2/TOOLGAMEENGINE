// Testes da biblioteca de particulas ECS (engine/particles_ecs): emissao, vida, reuso da pool, budget,
// leitura de dados, registros de material/malha/shader e o teste de tempo de 1 milhao de particulas.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <cstdio>
#include <cstring>
#include <vector>

#include "test.hpp"
#include "tool/particles_ecs/material.hpp"
#include "tool/particles_ecs/mesh.hpp"
#include "tool/particles_ecs/mesh_pose.hpp"
#include "tool/core/log.hpp"
#include "tool/core/parallel.hpp"
#include "tool/particles_ecs/fields.hpp"
#include "tool/particles_ecs/bridge.hpp"
#include "tool/particles_ecs/json_io.hpp"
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

// (13) JSON: ida e volta de EmitterDesc e Material gera o mesmo texto; semente grande e id kNone preservados;
// texto invalido e recusado.
TEST(particles_ecs_json_round_trip) {
  EmitterDesc d = basicDesc(512, 30.0f, 2.0f);
  d.spawn.shape = EmitShape::Sphere;
  d.spawn.radius = 1.5f;
  d.spawn.seed = 18446744073709551557ull;   // acima de 2^53: exige texto no JSON
  d.spawn.color = packRgba8(10, 20, 30, 40);
  ModuleDesc g;
  g.kind = ModuleKind::Gravity;
  d.modules.push_back(g);
  ModuleDesc c;
  c.kind = ModuleKind::ColorOverLife;
  c.colorStart = packRgba8(255, 0, 0, 255);
  c.colorEnd = packRgba8(0, 0, 255, 0);
  d.modules.push_back(c);
  d.mesh = 1;
  d.material = kNone;
  const std::string text = json_io::toJson(d).dump();
  const auto back = json_io::emitterFromText(text);
  CHECK(back.has_value());
  CHECK(back.has_value() && json_io::toJson(*back).dump() == text);
  CHECK(back.has_value() && back->spawn.seed == d.spawn.seed);
  CHECK(back.has_value() && back->material == kNone);
  CHECK(!json_io::emitterFromText("{ nao e json"));

  Material m;
  m.name = "smoke";
  m.textureSlot = 3;
  m.shader = "particle_unlit";
  const auto mb = json_io::materialFromText(json_io::toJson(m).dump());
  CHECK(mb.has_value() && mb->name == "smoke" && mb->textureSlot == 3 && mb->shader == "particle_unlit");
}

// (14) JSON: campo ausente usa o padrao da struct; modulo de tipo desconhecido cai em gravidade, nao recusa o arquivo.
TEST(particles_ecs_json_defaults_and_unknown_kind) {
  const auto d = json_io::emitterFromText(R"({"spawn":{"rate":5},"modules":[{"kind":"nope"},{"kind":"drag","drag":0.5}]})");
  CHECK(d.has_value());
  CHECK(d.has_value() && d->spawn.rate == 5.0f);
  CHECK(d.has_value() && d->spawn.maxParticles == SpawnDesc{}.maxParticles);
  CHECK(d.has_value() && d->modules.size() == 2);
  CHECK(d.has_value() && d->modules.size() == 2 && d->modules[0].kind == ModuleKind::Gravity);
  CHECK(d.has_value() && d->modules.size() == 2 && d->modules[1].kind == ModuleKind::Drag && d->modules[1].drag == 0.5f);
}

// Valor invalido no arquivo usa o padrao, mas avisa: em silencio, o efeito muda e ninguem sabe por que.
TEST(particles_ecs_json_invalid_values_warn) {
  int warns = 0;
  tool::Logger::get().setSink([&warns](tool::LogLevel l, std::string_view m) { if (l == tool::LogLevel::Warn && m.find("TOOL-W161") != m.npos) ++warns; });
  const auto bad = json_io::emitterFromText(
      R"({"spawn":{"seed":"12abc","shape":"nope"},"modules":[{"kind":"nope"},{"kind":"noise","noise_seed":"-5"},{"kind":"noise","noise_seed":"99999999999999999999"}]})");
  const int badWarns = warns;
  warns = 0;
  const auto good = json_io::emitterFromText(R"({"spawn":{"seed":"7","shape":"sphere"},"modules":[{"kind":"gravity"},{"kind":"noise","noise_seed":"9"},{}]})");
  tool::Logger::get().setSink(nullptr);
  CHECK(badWarns == 5);
  CHECK(warns == 0);
  CHECK(bad.has_value() && bad->spawn.seed == SpawnDesc{}.seed);
  CHECK(bad.has_value() && bad->modules.size() == 3 && bad->modules[1].noiseSeed == ModuleDesc{}.noiseSeed && bad->modules[2].noiseSeed == ModuleDesc{}.noiseSeed);
  CHECK(good.has_value() && good->spawn.seed == 7 && good->modules.size() == 3 && good->modules[1].noiseSeed == 9);
}

// (15) Paralelismo: o mesmo cenario com 1 thread e com o padrao da engine gera as mesmas posicoes e as mesmas mortes.
// Usa vida variada, para ter mortes e compactacao no meio do caminho.
TEST(particles_ecs_thread_count_determinism) {
  auto run = [](size_t threads, std::vector<f32>& px, u64& killed) {
    tool::ParallelPool::get().setMaxActiveThreads(threads);
    ParticleWorld world(200000);
    EmitterDesc d = basicDesc(200000, 0.0f, 1.0f);
    d.spawn.lifeMin = 0.05f;
    d.spawn.lifeMax = 0.5f;
    d.spawn.shape = EmitShape::Sphere;
    d.spawn.radius = 3.0f;
    d.spawn.speedMin = 1.0f;
    d.spawn.speedMax = 4.0f;
    d.spawn.seed = 99;
    ModuleDesc g;
    g.kind = ModuleKind::Gravity;
    d.modules.push_back(g);
    EmitterHandle h = world.create(d);
    world.burst(h, 150000);
    for (int i = 0; i < 10; ++i) world.step(1.0f / 60.0f);
    const EmitterComponent* e = world.get(h);
    px.assign(e->pool.px.begin(), e->pool.px.begin() + e->pool.alive());
    killed = e->killed;
  };
  std::vector<f32> serial, parallel;
  u64 killedSerial = 0, killedParallel = 0;
  run(1, serial, killedSerial);
  run(0, parallel, killedParallel);   // 0 = todas as threads
  tool::ParallelPool::get().setMaxActiveThreads(0);
  CHECK(killedSerial > 0);            // o cenario de fato mata particulas
  CHECK(killedSerial == killedParallel);
  CHECK(serial.size() == parallel.size() && std::memcmp(serial.data(), parallel.data(), serial.size() * sizeof(f32)) == 0);
}

// (16) Compactacao: as sobreviventes mantem a ordem relativa e as mortas saem; a contagem bate.
TEST(particles_ecs_compaction_keeps_order) {
  ParticlePool pool(8);
  const u32 first = pool.append(6);
  for (u32 i = 0; i < 6; ++i) {
    pool.px[first + i] = static_cast<f32>(i);
    pool.life[first + i] = 1.0f;
    pool.age[first + i] = (i == 1 || i == 3 || i == 4) ? 2.0f : 0.5f;   // 1, 3 e 4 morrem
  }
  CHECK(pool.compactDead() == 3);
  CHECK(pool.alive() == 3);
  CHECK(pool.px[0] == 0.0f && pool.px[1] == 2.0f && pool.px[2] == 5.0f);
}

// (17) Faiscas: o modulo Stretch grava o rastro = fator * |velocidade|, e o lote de desenho o entrega.
TEST(particles_ecs_stretch_follows_speed) {
  ParticleWorld world(10);
  EmitterDesc d = basicDesc(10);
  d.spawn.speedMin = d.spawn.speedMax = 2.0f;
  d.spawn.coneDeg = 0.0f;   // direcao fixa em +Y
  ModuleDesc s;
  s.kind = ModuleKind::Stretch;
  s.stretchFactor = 0.5f;
  d.modules.push_back(s);
  EmitterHandle h = world.create(d);
  world.burst(h, 1);
  world.step(0.01f);
  const EmitterComponent* e = world.get(h);
  CHECK(e != nullptr && e->pool.alive() == 1);
  CHECK(e != nullptr && near(e->pool.stretch[0], 1.0, 1e-4));
  const f32* seen = nullptr;
  world.collectDraws([&](const DrawBatch& b) { seen = b.stretch; });
  CHECK(seen != nullptr);
}

// (18) Nuvens: ruido determinista em [0,1], sensivel a semente; o modulo Noise muda a velocidade limitada por amp*dt.
TEST(particles_ecs_value_noise_and_noise_module) {
  bool anyDiff = false;
  for (int i = 0; i < 20; ++i) {
    const f32 x = 0.37f * static_cast<f32>(i), y = 1.1f * static_cast<f32>(i), z = -0.6f * static_cast<f32>(i);
    const f32 a = fields::valueNoise3(x, y, z, 3);
    CHECK(a == fields::valueNoise3(x, y, z, 3));   // mesma entrada, mesma saida
    CHECK(a >= 0.0f && a <= 1.0f);
    if (a != fields::valueNoise3(x, y, z, 4)) anyDiff = true;
  }
  CHECK(anyDiff);

  ParticlePool pool(4);
  pool.append(2);
  pool.px[0] = 0.3f; pool.px[1] = 7.1f;
  ModuleDesc off;
  off.kind = ModuleKind::Noise;
  off.amp = 0.0f;
  fields::noiseStep(pool, off, 0.1f);
  CHECK(pool.vx[0] == 0.0f && pool.vy[0] == 0.0f && pool.vz[0] == 0.0f);
  ModuleDesc on;
  on.kind = ModuleKind::Noise;
  on.amp = 5.0f;
  on.freq = 1.0f;
  fields::noiseStep(pool, on, 0.1f);
  const bool moved = pool.vx[0] != 0.0f || pool.vy[0] != 0.0f || pool.vz[0] != 0.0f;
  CHECK(moved);
  CHECK(std::fabs(pool.vx[0]) <= 0.5f + 1e-5f && std::fabs(pool.vy[0]) <= 0.5f + 1e-5f && std::fabs(pool.vz[0]) <= 0.5f + 1e-5f);
}

// (19) Fluido (SPH): duas particulas proximas se afastam (pressao > 0); particulas isoladas nao recebem forca.
TEST(particles_ecs_fluid_repels_and_ignores_isolated) {
  ParticlePool pool(8);
  pool.append(3);
  for (u32 i = 0; i < 3; ++i) { pool.vx[i] = pool.vy[i] = pool.vz[i] = 0.0f; pool.py[i] = pool.pz[i] = 0.0f; }
  pool.px[0] = 0.0f; pool.px[1] = 0.2f; pool.px[2] = 50.0f;   // 0 e 1 proximas; 2 isolada
  ModuleDesc f;
  f.kind = ModuleKind::Fluid;
  f.fluidRadius = 1.0f;
  f.stiffness = 10.0f;
  f.restDensity = 0.0f;
  f.viscosity = 0.0f;
  fields::fluidStep(pool, f, 0.01f);
  CHECK(pool.vx[0] < 0.0f);     // empurrada para longe de 1
  CHECK(pool.vx[1] > 0.0f);     // empurrada para longe de 0
  CHECK(std::fabs(pool.vx[0] + pool.vx[1]) < 1e-4f);   // simetrico
  CHECK(pool.vx[2] == 0.0f && pool.vy[2] == 0.0f && pool.vz[2] == 0.0f);
}

// (20) Fluido em coordenadas extremas (> 2^20 e negativas) + NaN: cellKey mascarado em 21 bits nao vaza entre eixos.
TEST(particles_ecs_fluid_extreme_coordinates_and_nan) {
  ParticlePool pool(8);
  pool.append(4);
  for (u32 i = 0; i < 4; ++i) { pool.vx[i] = pool.vy[i] = pool.vz[i] = 0.0f; }
  // 0 e 1 vizinhas muito alem de 2^20 (1.048.576) e negativas em Y; 2 distante; 3 com NaN.
  pool.px[0] = 3.0e6f;        pool.py[0] = -3.0e6f; pool.pz[0] = 2.5e6f;
  pool.px[1] = 3.0e6f + 0.2f; pool.py[1] = -3.0e6f; pool.pz[1] = 2.5e6f;
  pool.px[2] = -4.0e6f;       pool.py[2] = 4.0e6f;  pool.pz[2] = -4.0e6f;
  pool.px[3] = std::numeric_limits<f32>::quiet_NaN(); pool.py[3] = 0.0f; pool.pz[3] = 0.0f;
  ModuleDesc f;
  f.kind = ModuleKind::Fluid;
  f.fluidRadius = 1.0f;
  f.stiffness = 10.0f;
  for (int step = 0; step < 3; ++step) fields::fluidStep(pool, f, 0.01f);
  CHECK(pool.vx[0] < 0.0f && pool.vx[1] > 0.0f);
  CHECK(std::fabs(pool.vx[0] + pool.vx[1]) < 1e-3f);
  CHECK(pool.vx[2] == 0.0f && pool.vy[2] == 0.0f && pool.vz[2] == 0.0f);
}

// (21) Ciclo de vida do backend: destroy, setBackend e ~ParticleWorld notificam release/syncToCpu; uid unico por emissor.
TEST(particles_ecs_backend_release_and_uid) {
  struct SpyBackend final : ISimBackend {
    u32 releases = 0, syncs = 0;
    u64 lastReleasedUid = 0;
    const char* name() const override { return "spy"; }
    void spawn(EmitterComponent& e, u32 count) override { cpuBackend().spawn(e, count); }
    void simulate(EmitterComponent& e, f32 dt) override { cpuBackend().simulate(e, dt); }
    void syncToCpu(EmitterComponent&) override { ++syncs; }
    void release(const EmitterComponent& e) override { ++releases; lastReleasedUid = e.uid; }
  } spy;
  u64 uid1 = 0, uid2 = 0;
  {
    ParticleWorld world(1000, &spy);
    const EmitterHandle h1 = world.create(basicDesc(100));
    uid1 = world.get(h1)->uid;
    world.burst(h1, 5);
    world.step(0.016f);
    world.collectDraws([](const DrawBatch&) {});
    CHECK(spy.syncs == 1);
    world.destroy(h1);
    CHECK(spy.releases == 1 && spy.lastReleasedUid == uid1);
    const EmitterHandle h2 = world.create(basicDesc(200));
    uid2 = world.get(h2)->uid;
    CHECK(uid1 != 0 && uid2 != 0 && uid1 != uid2);
  }
  CHECK(spy.releases == 2 && spy.lastReleasedUid == uid2);   // ~ParticleWorld liberou h2
}

// (22) Ponte Effect -> EmitterDesc -> DrawBatch -> QuadBatch conecta engine/particles e engine/particles_ecs.
TEST(particles_ecs_bridge_effect_and_quads) {
  tool::particles::Effect fx;
  fx.emitter.rate = 0.0f;
  fx.emitter.shape = tool::particles::EmitShape::Sphere;
  fx.emitter.radius = 1.5f;
  fx.init.lifeMin = fx.init.lifeMax = 2.0f;
  fx.init.sizeMin = fx.init.sizeMax = 0.5f;
  fx.form = 5u;   // Streak -> Stretch automatico
  ParticleWorld world(500);
  const EmitterHandle h = world.create(emitterDescFromEffect(fx, 100, {1.0f, 2.0f, 3.0f}));
  world.burst(h, 25);
  world.step(0.016f);
  tool::particles::QuadBatch qb;
  const f32 r[3] = {1, 0, 0}, u[3] = {0, 1, 0}, fw[3] = {0, 0, -1};
  world.collectDraws([&](const DrawBatch& b) {
    buildQuadsFromBatch(b, fx, tool::particles::QuadView::billboard(r, u, fw), qb);
  });
  CHECK(qb.quads.size() == 25);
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

TEST(particles_ecs_json_clamps_and_nonfinite_color) {
  const auto neg = json_io::emitterFromText(R"({"spawn":{"max_particles":-50}})");
  const auto huge = json_io::emitterFromText(R"({"spawn":{"max_particles":999999999}})");
  CHECK(neg.has_value() && neg->spawn.maxParticles == 0u);
  CHECK(huge.has_value() && huge->spawn.maxParticles == 10000000u);
  tool::Json matJ = tool::Json::object();
  tool::Json col = tool::Json::array();
  col.push(tool::Json(0.5));
  col.push(tool::Json(std::numeric_limits<double>::quiet_NaN()));
  col.push(tool::Json(std::numeric_limits<double>::infinity()));
  col.push(tool::Json(1.0));
  matJ.set("color", col);
  const Material m = json_io::materialFromJson(matJ);
  CHECK(m.color[0] == 0.5f && std::isfinite(m.color[1]) && std::isfinite(m.color[2]) && m.color[3] == 1.0f);
}

// Corpo em malha: eixos ortogonais, com o tamanho certo, e -Z na velocidade (inclusive quase na vertical).
TEST(particle_mesh_axes_follow_the_velocity) {
  using namespace tool::particles_ecs;
  const float size[3] = {2.f, 2.f, 2.f}, stretch[3] = {0.f, 1.f, 0.f}, vx[3] = {3.f, 0.f, 0.f}, vy[3] = {0.f, -5.f, 0.f}, vz[3] = {0.f, 0.f, 0.f};
  DrawBatch b; b.count = 3; b.size = size; b.stretch = stretch; b.vx = vx; b.vy = vy; b.vz = vz;
  const auto len = [](const float (&a)[3]) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); };
  const auto dot = [](const float (&a)[3], const float (&c)[3]) { return a[0] * c[0] + a[1] * c[1] + a[2] * c[2]; };
  const MeshAxes side = meshAxes(b, 0, {MeshTurn::Velocity, 0.f});
  CHECK(std::fabs(side.z[0] + 2.f) < 1e-4f && std::fabs(side.y[1] - 2.f) < 1e-4f);
  const MeshAxes down = meshAxes(b, 1, {MeshTurn::Velocity, 0.f});
  CHECK(std::fabs(down.z[1] - 3.f) < 1e-4f);   // o rastro alonga na direcao do movimento
  CHECK(std::fabs(len(down.x) - 2.f) < 1e-4f && std::fabs(len(down.y) - 2.f) < 1e-4f);
  for (const MeshAxes& a : {side, down}) CHECK(std::fabs(dot(a.x, a.y)) + std::fabs(dot(a.y, a.z)) + std::fabs(dot(a.x, a.z)) < 1e-4f);
  const MeshAxes still = meshAxes(b, 2, {MeshTurn::Velocity, 0.f});   // parada: sem rotacao e sem NaN
  CHECK(still.x[0] == 2.f && still.y[1] == 2.f && still.z[2] == 2.f);
}

TEST(particle_mesh_tumble_spins_each_one_on_its_own_axis) {
  using namespace tool::particles_ecs;
  const float size[2] = {1.f, 1.f}, life[2] = {1.5f, 1.7f};
  float age[2] = {0.f, 0.f};
  DrawBatch b; b.count = 2; b.size = size; b.age = age; b.life = life;
  const MeshPose pose{MeshTurn::Tumble, 3.f};
  const MeshAxes a0 = meshAxes(b, 0, pose), b0 = meshAxes(b, 1, pose);
  CHECK(std::fabs(a0.x[0] - b0.x[0]) + std::fabs(a0.x[1] - b0.x[1]) > 1e-3f);
  age[0] = 0.25f;
  const MeshAxes a1 = meshAxes(b, 0, pose);
  CHECK(std::fabs(a0.x[0] - a1.x[0]) + std::fabs(a0.x[1] - a1.x[1]) + std::fabs(a0.y[2] - a1.y[2]) > 1e-3f);
  CHECK(std::fabs(a1.x[0] * a1.x[0] + a1.x[1] * a1.x[1] + a1.x[2] * a1.x[2] - 1.f) < 1e-4f);
  CHECK(std::fabs(a1.x[0] * a1.y[0] + a1.x[1] * a1.y[1] + a1.x[2] * a1.y[2]) < 1e-4f);
}
