// Testes do nucleo CPU de particulas (pool, emissor, modulos, determinismo, paralelismo).
#include <cmath>
#include <limits>
#include <cstring>
#include <string>
#include <vector>

#include "test.hpp"
#include "tool/particles/ribbon.hpp"
#include "tool/particles/fluid_mechanics.hpp"
#include "tool/particles/legacy.hpp"
#include "tool/particles/presets.hpp"
#include "tool/particles/quads.hpp"
#include "tool/particles/system.hpp"

using namespace tool::particles;
using tool::f32;
using tool::u32;

namespace {
// Efeito simples: sem velocidade, vida longa, so a taxa/rajadas pedidas.
Effect baseEffect(f32 rate, f32 life = 100.0f) {
  Effect fx;
  fx.emitter.rate = rate;
  fx.emitter.seed = 42;
  fx.init.lifeMin = fx.init.lifeMax = life;
  fx.init.speedMin = fx.init.speedMax = 0;
  return fx;
}
// Coleta todas as posicoes (x,y,z) das particulas vivas, na ordem dos chunks.
std::vector<f32> positions(const ParticleSystem& s) {
  std::vector<f32> v;
  for (u32 c = 0; c < s.pool().chunkCount(); ++c) {
    const Chunk& ch = s.pool().chunk(c);
    for (u32 i = 0; i < ch.count; ++i) { v.push_back(ch.px[i]); v.push_back(ch.py[i]); v.push_back(ch.pz[i]); }
  }
  return v;
}
}  // namespace

// (a) Alocar e liberar sem vazamento; os slots liberados sao reaproveitados (nenhum chunk novo).
TEST(particles_pool_alloc_free_reuse) {
  ParticlePool pool(3 * kChunkSize);
  std::vector<Span> sp;
  CHECK(pool.acquire(2 * kChunkSize + 10, sp) == 2 * kChunkSize + 10);
  CHECK(pool.alive() == 2 * kChunkSize + 10);
  CHECK(pool.chunkCount() == 3);
  // Libera 100 particulas do chunk 0 (estava cheio) e do chunk 1.
  for (int k = 0; k < 100; ++k) pool.kill(0, 0);
  CHECK(pool.alive() == 2 * kChunkSize + 10 - 100);
  CHECK(pool.chunk(0).count == kChunkSize - 100);
  // Pedir 100 de novo reaproveita o chunk 0, sem criar chunks.
  CHECK(pool.acquire(100, sp) == 100);
  CHECK(sp.size() == 1 && sp[0].chunk == 0);
  CHECK(pool.chunkCount() == 3);
  // Liberar tudo zera o contador (sem vazamento).
  pool.clear();
  CHECK(pool.alive() == 0);
  CHECK(pool.acquire(3 * kChunkSize, sp) == 3 * kChunkSize);
  CHECK(pool.chunkCount() == 3);
}

// (b) Mesma semente = mesma sequencia; semente diferente = sequencia diferente.
TEST(particles_determinism_by_seed) {
  Effect fx = baseEffect(5000);
  fx.emitter.shape = EmitShape::Sphere;
  fx.init.speedMin = 1; fx.init.speedMax = 3; fx.init.coneDeg = 40;
  ParticleSystem a(fx, 100000), b(fx, 100000);
  Effect fx2 = fx; fx2.emitter.seed = 43;
  ParticleSystem c(fx2, 100000);
  for (int i = 0; i < 20; ++i) { a.update(1.0f / 60, false); b.update(1.0f / 60, false); c.update(1.0f / 60, false); }
  CHECK(a.alive() > 0 && a.alive() == b.alive());
  CHECK(positions(a) == positions(b));
  CHECK(positions(a) != positions(c));
}

// (c) A gravidade integra a velocidade: v = g*t (tolerancia numerica).
TEST(particles_gravity_integrates_velocity) {
  Effect fx = baseEffect(0);
  fx.emitter.bursts.push_back({0.0f, 1});
  Module g; g.kind = ModuleKind::Gravity; g.g[0] = 0; g.g[1] = -10; g.g[2] = 0;
  fx.modules.push_back(g);
  ParticleSystem s(fx, 1000);
  const f32 dt = 0.01f;
  for (int i = 0; i < 100; ++i) s.update(dt, false);   // 1 segundo
  CHECK(s.alive() == 1);
  const Chunk& ch = s.pool().chunk(0);
  CHECK(std::fabs(ch.vy[0] - (-10.0f)) < 0.01f);
  // Euler semi-implicito: y = -10 * dt^2 * n(n+1)/2 ~ -5.05
  CHECK(std::fabs(ch.py[0] - (-5.05f)) < 0.05f);
}

// (d) Emissao continua: a taxa esperada em N segundos (tolerancia de 1 particula).
TEST(particles_continuous_rate) {
  ParticleSystem s(baseEffect(1000.5f), 100000);
  const f32 dt = 1.0f / 60;
  for (int i = 0; i < 120; ++i) s.update(dt, false);   // 2 s
  const double expected = 1000.5 * 120 * static_cast<double>(dt);
  CHECK(std::fabs(static_cast<double>(s.stats().spawned) - expected) <= 1.0);
  CHECK(s.alive() == s.stats().spawned);
}

// (e) Rajada: quantidade exata, uma unica vez no instante certo.
TEST(particles_burst_exact) {
  Effect fx = baseEffect(0);
  fx.emitter.bursts.push_back({0.5f, 777});
  fx.emitter.bursts.push_back({0.0f, 23});
  ParticleSystem s(fx, 10000);
  s.update(0.1f, false);
  CHECK(s.alive() == 23);          // so a rajada de tempo 0
  for (int i = 0; i < 20; ++i) s.update(0.1f, false);
  CHECK(s.alive() == 23 + 777);    // a segunda disparou uma vez so
  CHECK(s.stats().dropped == 0);
}

// (f) Pool cheio nao estoura: descarta e conta.
TEST(particles_pool_full_drops) {
  Effect fx = baseEffect(0);
  fx.emitter.bursts.push_back({0.0f, 3 * kChunkSize});
  ParticleSystem s(fx, 2 * kChunkSize);
  s.update(0.01f, false);
  CHECK(s.alive() == 2 * kChunkSize);
  CHECK(s.stats().spawned == 2 * kChunkSize);
  CHECK(s.stats().dropped == kChunkSize);
  s.burst(5);
  s.update(0.01f, false);          // continua cheio: tudo descartado, sem excecao
  CHECK(s.stats().dropped == kChunkSize + 5);
}

// (g) Update paralelo = update serial (mesmas posicoes com a mesma semente), com mortes e modulos.
TEST(particles_parallel_equals_serial) {
  Effect fx = baseEffect(200000);
  fx.emitter.shape = EmitShape::Sphere;
  fx.init.lifeMin = 0.2f; fx.init.lifeMax = 0.6f;
  fx.init.speedMin = 1; fx.init.speedMax = 5; fx.init.coneDeg = 60;
  Module g; g.kind = ModuleKind::Gravity; fx.modules.push_back(g);
  Module d; d.kind = ModuleKind::Drag; d.drag = 0.7f; fx.modules.push_back(d);
  Module co; co.kind = ModuleKind::ColorOverLife; co.c0 = 0xFFFFFFFFu; co.c1 = 0x00000000u; fx.modules.push_back(co);
  Module sz; sz.kind = ModuleKind::SizeOverLife; sz.s0 = 1; sz.s1 = 0; fx.modules.push_back(sz);
  ParticleSystem ser(fx, 400000), par(fx, 400000);
  for (int i = 0; i < 30; ++i) { ser.update(1.0f / 60, false); par.update(1.0f / 60, true); }
  CHECK(ser.alive() > 10000);
  CHECK(ser.alive() == par.alive());
  CHECK(positions(ser) == positions(par));
  // Particulas morrem e o pool nao vaza: vivas < total emitido.
  CHECK(ser.alive() < ser.stats().spawned);
}

// Efeito carregado de JSON gera o que o JSON descreve.
TEST(particles_effect_from_json) {
  auto fx = effectFromText(R"({"name":"t","emitter":{"rate":10,"seed":3,"bursts":[{"time":0,"count":5}]},
    "init":{"life":[1,2],"speed":4,"size":[0.5,1],"color":[1,0,0,1]},
    "modules":[{"type":"gravity","value":[0,-1,0]},{"type":"drag","value":0.3},{"type":"sizeOverLife","from":1,"to":0}]})");
  CHECK(fx.has_value());
  CHECK(fx->emitter.rate == 10 && fx->emitter.bursts.size() == 1 && fx->modules.size() == 3);
  CHECK(fx->init.speedMin == 4 && fx->init.lifeMax == 2);
  CHECK(fx->init.color == 0xFF0000FFu);
  CHECK(!effectFromText(R"({"modules":[{"type":"nao_existe"}]})").has_value());
}

// ---------------------------------------------------------------------------------------------------------------
// Biblioteca v2: formas volumetricas, turbulencia, empuxo, quads de render, JSON com shader.
// ---------------------------------------------------------------------------------------------------------------
namespace {
// Efeito com uma rajada unica de n particulas no tempo 0, vida longa e velocidade 0.
Effect burstEffect(u32 n, EmitShape shape) {
  Effect fx = baseEffect(0);
  fx.emitter.bursts.push_back({0.0f, n});
  fx.emitter.shape = shape;
  return fx;
}
}  // namespace

// (a) Caixa: todas as posicoes iniciais dentro do volume (e o volume e realmente preenchido nos 3 eixos).
TEST(particles_shape_box_inside) {
  Effect fx = burstEffect(5000, EmitShape::Box);
  fx.emitter.boxHalf[0] = 1; fx.emitter.boxHalf[1] = 2; fx.emitter.boxHalf[2] = 3;
  ParticleSystem s(fx, 10000);
  s.setOrigin(10, 20, 30);
  s.update(0.1f, false);
  CHECK(s.alive() == 5000);
  float mn[3] = {1e9f, 1e9f, 1e9f}, mx[3] = {-1e9f, -1e9f, -1e9f};
  for (u32 c = 0; c < s.pool().chunkCount(); ++c) {
    const Chunk& ch = s.pool().chunk(c);
    for (u32 i = 0; i < ch.count; ++i) {
      const f32 p[3] = {ch.px[i] - 10, ch.py[i] - 20, ch.pz[i] - 30};
      for (int k = 0; k < 3; ++k) { mn[k] = std::fmin(mn[k], p[k]); mx[k] = std::fmax(mx[k], p[k]); }
    }
  }
  CHECK(mn[0] >= -1.0001f && mx[0] <= 1.0001f && mn[1] >= -2.0001f && mx[1] <= 2.0001f && mn[2] >= -3.0001f && mx[2] <= 3.0001f);
  CHECK(mx[0] > 0.9f && mn[1] < -1.8f && mx[2] > 2.7f);
}

// (b) Esfera: dentro do raio.
TEST(particles_shape_sphere_inside) {
  Effect fx = burstEffect(5000, EmitShape::Sphere);
  fx.emitter.radius = 2;
  ParticleSystem s(fx, 10000);
  s.update(0.1f, false);
  f32 maxd = 0;
  for (u32 c = 0; c < s.pool().chunkCount(); ++c) {
    const Chunk& ch = s.pool().chunk(c);
    for (u32 i = 0; i < ch.count; ++i)
      maxd = std::fmax(maxd, std::sqrt(ch.px[i] * ch.px[i] + ch.py[i] * ch.py[i] + ch.pz[i] * ch.pz[i]));
  }
  CHECK(s.alive() == 5000 && maxd <= 2.0f + 1e-4f && maxd > 1.8f);
}

// (c) Cone: o angulo maximo da velocidade em relacao ao eixo e respeitado.
TEST(particles_shape_cone_angle) {
  Effect fx = burstEffect(5000, EmitShape::Cone);
  fx.emitter.radius = 0.5f;
  fx.init.dir[0] = 1; fx.init.dir[1] = 2; fx.init.dir[2] = 2;
  fx.init.coneDeg = 25; fx.init.speedMin = 1; fx.init.speedMax = 2;
  ParticleSystem s(fx, 10000);
  s.update(0.1f, false);
  const f32 cosMax = std::cos(25.0f * 0.017453292f);
  f32 minCos = 1;
  for (u32 c = 0; c < s.pool().chunkCount(); ++c) {
    const Chunk& ch = s.pool().chunk(c);
    for (u32 i = 0; i < ch.count; ++i) {
      const f32 v = std::sqrt(ch.vx[i] * ch.vx[i] + ch.vy[i] * ch.vy[i] + ch.vz[i] * ch.vz[i]);
      const f32 d = (ch.vx[i] * 1 + ch.vy[i] * 2 + ch.vz[i] * 2) / (3.0f * v);
      minCos = std::fmin(minCos, d);
    }
  }
  CHECK(s.alive() == 5000 && minCos >= cosMax - 1e-3f && minCos < cosMax + 0.02f);   // respeita e usa quase todo o angulo
}

// Formas disco/linha e velocidade radial.
TEST(particles_shape_disc_line_radial) {
  Effect d = burstEffect(2000, EmitShape::Disc);
  d.emitter.radius = 3; d.init.dir[0] = 0; d.init.dir[1] = 1; d.init.dir[2] = 0;
  ParticleSystem sd(d, 4000);
  sd.update(0.1f, false);
  const Chunk& cd = sd.pool().chunk(0);
  for (u32 i = 0; i < cd.count; ++i) {
    CHECK(std::fabs(cd.py[i]) < 1e-4f);
    CHECK(cd.px[i] * cd.px[i] + cd.pz[i] * cd.pz[i] <= 9.0f + 1e-3f);
  }
  Effect l = burstEffect(2000, EmitShape::Line);
  l.emitter.radius = 2;
  ParticleSystem sl(l, 4000);
  sl.update(0.1f, false);
  const Chunk& cl = sl.pool().chunk(0);
  for (u32 i = 0; i < cl.count; ++i) {
    const f32 len = std::sqrt(cl.px[i] * cl.px[i] + cl.py[i] * cl.py[i] + cl.pz[i] * cl.pz[i]);
    CHECK(len <= 2.0f + 1e-4f);
  }
  Effect r = burstEffect(2000, EmitShape::Sphere);
  r.emitter.radius = 1; r.init.velMode = VelMode::Radial; r.init.speedMin = r.init.speedMax = 2;
  ParticleSystem sr(r, 4000);
  sr.update(0.0001f, false);
  const Chunk& cr = sr.pool().chunk(0);
  for (u32 i = 0; i < cr.count; ++i) {
    const f32 p = std::sqrt(cr.px[i] * cr.px[i] + cr.py[i] * cr.py[i] + cr.pz[i] * cr.pz[i]);
    const f32 dot = cr.vx[i] * cr.px[i] + cr.vy[i] * cr.py[i] + cr.vz[i] * cr.pz[i];
    CHECK(dot > 0 && std::fabs(dot / p - 2.0f) < 1e-2f);   // velocidade paralela a posicao, modulo 2
  }
}

// (d) Turbulencia deterministica: mesma semente = mesmas posicoes; semente diferente ou sem turbulencia = diferente.
TEST(particles_turbulence_deterministic) {
  auto make = [](u32 noiseSeed, bool turb) {
    Effect fx = burstEffect(3000, EmitShape::Sphere);
    fx.emitter.radius = 2;
    if (turb) {
      Module m; m.kind = ModuleKind::Turbulence; m.amp = 3; m.freq = 0.7f; m.noiseSeed = noiseSeed;
      fx.modules.push_back(m);
    }
    return fx;
  };
  ParticleSystem a(make(5, true), 10000), b(make(5, true), 10000), c(make(6, true), 10000), n(make(5, false), 10000);
  for (int i = 0; i < 30; ++i) { a.update(1.0f / 60, false); b.update(1.0f / 60, true); c.update(1.0f / 60, false); n.update(1.0f / 60, false); }
  CHECK(positions(a) == positions(b));   // serial = paralelo = repetivel
  CHECK(positions(a) != positions(c));
  CHECK(positions(a) != positions(n));
  // O ruido e limitado e tem media proxima de zero.
  f32 mn = 1e9f, mx = -1e9f; double sum = 0; int cnt = 0;
  for (int i = 0; i < 4000; ++i) {
    const f32 v = gradNoise3(0.37f * static_cast<f32>(i), 0.11f * static_cast<f32>(i), 0.23f * static_cast<f32>(i), 9);
    mn = std::fmin(mn, v); mx = std::fmax(mx, v); sum += v; ++cnt;
  }
  CHECK(mn >= -1.5f && mx <= 1.5f && mx > 0.2f && mn < -0.2f && std::fabs(sum / cnt) < 0.1);
}

// (e) Empuxo: a particula quente sobe; resfriamento reduz a subida.
TEST(particles_buoyancy_rises) {
  auto make = [](f32 cooling) {
    Effect fx = burstEffect(1, EmitShape::Point);
    Module b; b.kind = ModuleKind::Buoyancy; b.amp = 4; b.cooling = cooling; fx.modules.push_back(b);
    return fx;
  };
  ParticleSystem hot(make(0), 10), cool(make(3), 10);
  for (int i = 0; i < 100; ++i) { hot.update(0.01f, false); cool.update(0.01f, false); }
  const Chunk& h = hot.pool().chunk(0);
  const Chunk& c = cool.pool().chunk(0);
  CHECK(h.vy[0] > 3.5f && h.py[0] > 1.5f);       // ~ v = 4, y ~ 2
  CHECK(c.py[0] > 0 && c.py[0] < h.py[0]);       // resfriou: subiu menos
  CHECK(c.temp[0] < 0.1f);
}

// (f) Quads 3D: um por particula viva, tamanho e cor corretos, billboard paralelo a camera.
TEST(particles_quads_billboard) {
  Effect fx = burstEffect(300, EmitShape::Box);
  fx.init.sizeMin = fx.init.sizeMax = 0.5f;
  fx.init.color = packColor(1, 0, 0, 1);
  fx.init.rotMinDeg = fx.init.rotMaxDeg = 30;
  fx.shader = ShaderKind::Bloom; fx.emissive = 2.0f; fx.material = 7;
  ParticleSystem s(fx, 1000);
  s.update(0.1f, false);
  const f32 right[3] = {0, 0, 1}, up[3] = {0, 1, 0}, fwd[3] = {-1, 0, 0};
  QuadBatch b;
  s.pool().chunk(0).alpha[0] = 0.5f;
  buildQuads(s, QuadView::billboard(right, up, fwd), b, false);
  CHECK(b.quads.size() == s.alive() && b.quads.size() == 300);
  CHECK(b.shader == ShaderKind::Bloom && b.emissive == 2.0f);
  CHECK(b.chunkOffset.size() == s.pool().chunkCount() + 1 && b.chunkOffset.back() == 300);
  bool ok = true;
  for (size_t i = 0; i < b.quads.size(); ++i) {
    const QuadInstance& q = b.quads[i];
    ok = ok && q.size == 0.5f && (q.material & 3u) == 0u && ((q.material >> 28) & 7u) == 7u && (q.color & 0x00FFFFFFu) == 0x0000FFu;
    ok = ok && std::fabs(q.rot - 30.0f * 0.017453292f) < 1e-5f;
    f32 cn[4][3];
    quadCorners(b.view, q, cn);
    const f32 cd = q.cx * fwd[0] + q.cy * fwd[1] + q.cz * fwd[2];
    for (int k = 0; k < 4; ++k)
      ok = ok && std::fabs(cn[k][0] * fwd[0] + cn[k][1] * fwd[1] + cn[k][2] * fwd[2] - cd) < 1e-4f;   // plano de frente para a camera
    const f32 ex = cn[1][0] - cn[0][0], ey = cn[1][1] - cn[0][1], ez = cn[1][2] - cn[0][2];
    ok = ok && std::fabs(std::sqrt(ex * ex + ey * ey + ez * ez) - 0.5f) < 1e-4f;
  }
  CHECK(ok);
  CHECK((b.quads[0].color >> 24) == 128);   // alfa 0.5 do campo de alfa multiplicado
  CHECK((b.quads[1].color >> 24) == 255);
  // Paralelo = serial.
  QuadBatch p;
  buildQuads(s, QuadView::billboard(right, up, fwd), p, true);
  CHECK(p.quads.size() == b.quads.size() && std::memcmp(p.quads.data(), b.quads.data(), b.quads.size() * sizeof(QuadInstance)) == 0);
}

// (g) Variante 2D: quads no plano (z = planeZ), eixos fixos, sem camera.
TEST(particles_quads_2d_plane) {
  Effect fx = burstEffect(100, EmitShape::Sphere);
  fx.init.sizeMin = fx.init.sizeMax = 1.0f;
  ParticleSystem s(fx, 1000);
  s.setOrigin(0, 0, 5);
  s.update(0.1f, false);
  QuadBatch b;
  buildQuads(s, QuadView::plane2D(0.25f), b, false);
  CHECK(b.quads.size() == 100);
  bool ok = true;
  for (const QuadInstance& q : b.quads) {
    ok = ok && q.cz == 0.25f;
    f32 cn[4][3];
    quadCorners(b.view, q, cn);
    for (int k = 0; k < 4; ++k) ok = ok && cn[k][2] == 0.25f;
    ok = ok && std::fabs(cn[1][0] - cn[0][0] - 1.0f) < 1e-5f && std::fabs(cn[2][1] - cn[1][1] - 1.0f) < 1e-5f;   // quad 1x1 alinhado aos eixos
  }
  CHECK(ok);
}

// (h) JSON com formas, turbulencia, empuxo e shader; valores invalidos sao rejeitados.
TEST(particles_json_v2) {
  auto fx = effectFromText(R"({"name":"fumaca","shader":"bloom","emissive":2.5,"material":3,
    "emitter":{"shape":"box","box":[1,2,3],"rate":10},
    "init":{"velocity":"radial","temperature":0.8,"rotation":[0,90],"direction":[0,1,0],"coneAngle":20},
    "modules":[{"type":"turbulence","amplitude":2,"frequency":0.4,"scroll":0.1,"seed":9},
               {"type":"buoyancy","value":3,"cooling":0.5},{"type":"alphaOverLife","from":1,"to":0}]})");
  CHECK(fx.has_value());
  CHECK(fx->shader == ShaderKind::Bloom && fx->emissive == 2.5f && fx->material == 3);
  CHECK(fx->emitter.shape == EmitShape::Box && fx->emitter.boxHalf[1] == 2 && fx->emitter.boxHalf[2] == 3);
  CHECK(fx->init.velMode == VelMode::Radial && fx->init.temp0 == 0.8f && fx->init.rotMaxDeg == 90);
  CHECK(fx->modules.size() == 3 && fx->modules[0].kind == ModuleKind::Turbulence && fx->modules[0].noiseSeed == 9);
  CHECK(fx->modules[1].kind == ModuleKind::Buoyancy && fx->modules[1].cooling == 0.5f);
  CHECK(fx->modules[2].kind == ModuleKind::AlphaOverLife);
  for (const char* sh : {"alpha", "additive", "bloom"})
    CHECK(effectFromText(std::string("{\"shader\":\"") + sh + "\"}").has_value());
  for (const char* sp : {"point", "sphere", "box", "cone", "disc", "line"})
    CHECK(effectFromText(std::string("{\"emitter\":{\"shape\":\"") + sp + "\"}}").has_value());
  CHECK(!effectFromText(R"({"shader":"xyz"})").has_value());
  CHECK(!effectFromText(R"({"emitter":{"shape":"cubo"}})").has_value());
  CHECK(!effectFromText(R"({"emissive":-1})").has_value());
  CHECK(!effectFromText(R"({"emitter":{"box":[-1,1,1]}})").has_value());
  CHECK(!effectFromText(R"({"init":{"velocity":"torto"}})").has_value());
  CHECK(!effectFromText(R"({"modules":[{"type":"turbulence","frequency":0}]})").has_value());
  CHECK(!effectFromText(R"({"modules":[{"type":"buoyancy","cooling":-2}]})").has_value());
}

// ---- P-B: presets, ida e volta do JSON, taxa de amostragem da turbulencia, soft particles e ordenacao de quads ----
TEST(particles_presets_load_and_roundtrip) {
  {
    // Regressao CB-PAR-01: NaN em age ou life deve ser removido por compactDead() (sem slot zumbi).
    Chunk ch;
    ch.count = 3;
    ch.age[0] = std::numeric_limits<f32>::quiet_NaN(); ch.life[0] = 1.0f;
    ch.age[1] = 0.2f; ch.life[1] = 1.0f;
    ch.age[2] = 0.1f; ch.life[2] = std::numeric_limits<f32>::quiet_NaN();
    const u32 removed = ch.compactDead();
    CHECK(removed == 2 && ch.count == 1 && ch.age[0] == 0.2f);
  }
  for (const char* name : kPresetNames) {
    auto fx = effectFromText(presetJson(name));
    CHECK(fx.has_value());
    // ida e volta: serializa e le de novo, o texto serializado precisa ser identico
    const std::string a = effectToJson(*fx).dump();
    auto again = effectFromText(a);
    CHECK(again.has_value());
    CHECK(effectToJson(*again).dump() == a);
  }
  CHECK(presetJson("nao_existe") == nullptr);
  auto smoke = effectFromText(kPresetSmoke);
  CHECK(smoke->shader == ShaderKind::Alpha && smoke->soft > 0 && smoke->emitter.shape == EmitShape::Box);
  auto fire = effectFromText(kPresetFire);
  CHECK(fire->shader == ShaderKind::Bloom && fire->emissive > 0);
}

TEST(particles_soft_and_every_json) {
  auto fx = effectFromText(R"({"soft":0.5,"modules":[{"type":"turbulence","every":4}]})");
  CHECK(fx.has_value() && fx->soft == 0.5f && fx->modules[0].every == 4);
  auto def = effectFromText(R"({"modules":[{"type":"turbulence"}]})");
  CHECK(def.has_value() && def->modules[0].every == 1);   // padrao: todo quadro
  CHECK(!effectFromText(R"({"soft":-1})").has_value());
  CHECK(!effectFromText(R"({"soft":1000})").has_value());
  CHECK(!effectFromText(R"({"modules":[{"type":"turbulence","every":0}]})").has_value());
  CHECK(!effectFromText(R"({"modules":[{"type":"turbulence","every":100}]})").has_value());
}

TEST(particles_turbulence_every_default_is_unchanged) {
  // every = 1 (padrao) tem de dar o MESMO resultado que antes da existencia do parametro (todo quadro).
  Effect fx = baseEffect(2000.0f, 10.0f);
  fx.init.speedMin = fx.init.speedMax = 1.0f;
  fx.init.coneDeg = 180;
  Module t; t.kind = ModuleKind::Turbulence; t.amp = 2.0f; t.freq = 0.5f;
  fx.modules.push_back(t);
  Effect fx1 = fx; fx1.modules[0].every = 1;
  ParticleSystem a(fx, 5000), b(fx1, 5000);
  for (int i = 0; i < 30; ++i) { a.update(1.0f / 30.0f, false); b.update(1.0f / 30.0f, false); }
  CHECK(positions(a) == positions(b));
  Effect fx4 = fx; fx4.modules[0].every = 4;
  ParticleSystem c(fx4, 5000);
  for (int i = 0; i < 30; ++i) c.update(1.0f / 30.0f, false);
  CHECK(positions(a) != positions(c));
  CHECK(a.alive() == c.alive());
}

TEST(particles_sort_quads_back_to_front) {
  std::vector<QuadInstance> in(5), out;
  const f32 zs[5] = {-3.f, -10.f, -1.f, -7.f, -5.f};
  for (int i = 0; i < 5; ++i) { in[static_cast<size_t>(i)] = {}; in[static_cast<size_t>(i)].cz = zs[i]; }
  const f32 eye[3] = {0, 0, 0}, fwd[3] = {0, 0, -1};
  QuadSortScratch sc;
  sortQuadsBackToFront(in, eye, fwd, out, sc);
  CHECK(out.size() == 5);
  for (size_t i = 1; i < out.size(); ++i) CHECK(out[i - 1].cz <= out[i].cz);   // do mais longe (-10) ao mais perto (-1)
  std::vector<QuadInstance> none, o2;
  sortQuadsBackToFront(none, eye, fwd, o2, sc);
  CHECK(o2.empty());
}

// ===== Migracao do sistema antigo (F5): chao com rebote, trajetoria, redemoinho, cor em 4 paradas, atraso de opacidade =====

// (F5) Chao: a particula que cai passa do chao, volta para ele e devolve parte da velocidade vertical.
TEST(particles_floor_bounce) {
  Effect fx = baseEffect(0.0f, 100.0f);
  fx.emitter.bursts.push_back({0.0f, 1});
  fx.emitter.shape = EmitShape::Point;
  Module g; g.kind = ModuleKind::Gravity; fx.modules.push_back(g);
  Module fl; fl.kind = ModuleKind::Floor; fl.floorY = -2.0f; fl.bounce = 0.5f; fl.friction = 1.0f; fx.modules.push_back(fl);
  ParticleSystem s(fx, 16);
  f32 minY = 0, maxVyAfter = 0;
  bool bounced = false;
  for (int i = 0; i < 200; ++i) {
    s.update(1.0f / 60.0f, false);
    const Chunk& ch = s.pool().chunk(0);
    minY = std::min(minY, ch.py[0]);
    if (ch.vy[0] > 0.1f) { bounced = true; maxVyAfter = std::max(maxVyAfter, ch.vy[0]); }
  }
  CHECK(minY >= -2.0f - 1e-4f);   // nunca atravessa o chao
  CHECK(bounced && maxVyAfter > 1.0f);   // quicou: velocidade vertical positiva depois do impacto
  // Sem rebote (bounce 0) a particula fica parada no chao.
  fx.modules[1].bounce = 0.0f;
  ParticleSystem t(fx, 16);
  for (int i = 0; i < 300; ++i) t.update(1.0f / 60.0f, false);
  CHECK(std::fabs(t.pool().chunk(0).py[0] - (-2.0f)) < 0.2f);
}

// (F5) Trajetoria: a particula percorre a curva (relativa a origem) durante a vida e termina no ultimo ponto.
TEST(particles_route_follows_curve) {
  Effect fx = baseEffect(0.0f, 2.0f);
  fx.emitter.bursts.push_back({0.0f, 1});
  Module r; r.kind = ModuleKind::Route; r.routeCount = 3;
  const f32 P[3][3] = {{0, 0, 0}, {2, 0, 0}, {2, 4, 0}};
  for (int i = 0; i < 3; ++i) for (int k = 0; k < 3; ++k) r.pts[i][k] = P[i][k];
  r.follow = false;
  fx.modules.push_back(r);
  ParticleSystem s(fx, 16);
  s.setOrigin(10.0f, 5.0f, 0.0f);
  const f32 dt = 1.0f / 100.0f;
  for (int i = 0; i < 100; ++i) s.update(dt, false);   // t = 0,5 da vida: no ponto do meio (2, 0, 0) da curva
  CHECK(s.alive() == 1);
  const Chunk& ch = s.pool().chunk(0);
  CHECK(std::fabs(ch.px[0] - 12.0f) < 0.05f && std::fabs(ch.py[0] - 5.0f) < 0.05f);
  for (int i = 0; i < 90; ++i) s.update(dt, false);   // quase no fim da vida: perto de (2, 4, 0) + origem
  CHECK(s.alive() == 1);
  CHECK(std::fabs(ch.px[0] - 12.0f) < 0.3f && ch.py[0] > 8.0f);
}

// (F5) Trajetoria com "acompanhar": mexer o emissor leva as particulas vivas junto; sem acompanhar elas ficam no mundo.
TEST(particles_route_follow_moves_with_emitter) {
  Effect fx = baseEffect(0.0f, 100.0f);
  fx.emitter.bursts.push_back({0.0f, 1});
  Module r; r.kind = ModuleKind::Route; r.routeCount = 1; r.follow = true; fx.modules.push_back(r);
  ParticleSystem a(fx, 16);
  a.setOrigin(0, 0, 0); a.update(0.01f, false);
  a.setOrigin(5, 0, 0); a.update(0.01f, false);
  CHECK(std::fabs(a.pool().chunk(0).px[0] - 5.0f) < 0.01f);
  fx.modules[0].follow = false;
  ParticleSystem b(fx, 16);
  b.setOrigin(0, 0, 0); b.update(0.01f, false);
  b.setOrigin(5, 0, 0); b.update(0.01f, false);
  CHECK(std::fabs(b.pool().chunk(0).px[0]) < 0.01f);
}

// (F5) Redemoinho: gira em torno do eixo (distancia horizontal ~ raio) e sobe ate a altura no fim da vida.
TEST(particles_swirl_rises_and_spins) {
  Effect fx = baseEffect(0.0f, 2.0f);
  fx.emitter.bursts.push_back({0.0f, 1});
  Module sw; sw.kind = ModuleKind::Swirl; sw.swirlTurns = 1.0f; sw.swirlRadius = 1.0f; sw.swirlHeight = 4.0f; sw.follow = false;
  fx.modules.push_back(sw);
  ParticleSystem s(fx, 16);
  const f32 dt = 1.0f / 100.0f;
  for (int i = 0; i < 100; ++i) s.update(dt, false);   // metade da vida
  const Chunk& ch = s.pool().chunk(0);
  CHECK(s.alive() == 1);
  CHECK(std::fabs(ch.py[0] - 2.0f) < 0.05f);                                  // 4 m * 0,5
  const f32 horiz = std::sqrt(ch.px[0] * ch.px[0] + ch.pz[0] * ch.pz[0]);
  CHECK(std::fabs(horiz - 1.0f * (0.3f + 0.7f * 0.5f)) < 0.05f);             // raio base * (0,3 + 0,7 t)
}

// (F5) Cor em 4 paradas: 1/3 da vida cai na segunda parada; JSON guarda e le as paradas; 2 paradas continua igual.
TEST(particles_color_four_stops_and_json) {
  Effect fx = baseEffect(0.0f, 3.0f);
  fx.emitter.bursts.push_back({0.0f, 1});
  Module c; c.kind = ModuleKind::ColorOverLife; c.stops = 4;
  c.c0 = packColor(1, 0, 0, 1); c.c2 = packColor(0, 1, 0, 1); c.c3 = packColor(0, 0, 1, 1); c.c1 = packColor(1, 1, 1, 1);
  fx.modules.push_back(c);
  ParticleSystem s(fx, 16);
  for (int i = 0; i < 100; ++i) s.update(0.01f, false);   // t = 1/3 da vida
  const u32 col = s.pool().chunk(0).color[0];
  CHECK(((col >> 8) & 0xFFu) > 235u && (col & 0xFFu) < 25u);   // verde, nao mais vermelho
  const auto back = effectFromText(effectToJson(fx).dump());
  CHECK(back.has_value() && back->modules.size() == 1 && back->modules[0].stops == 4 && back->modules[0].c2 == c.c2 && back->modules[0].c3 == c.c3);
  Effect two = baseEffect(0.0f); Module d; d.kind = ModuleKind::ColorOverLife; two.modules.push_back(d);
  const auto b2 = effectFromText(effectToJson(two).dump());
  CHECK(b2.has_value() && b2->modules[0].stops == 2);
}

// (F5) Atraso de opacidade: o alfa fica cheio ate o atraso e so depois cai; JSON ida e volta dos modulos novos.
TEST(particles_alpha_delay_and_new_modules_json) {
  Effect fx = baseEffect(0.0f, 4.0f);
  fx.emitter.bursts.push_back({0.0f, 1});
  Module a; a.kind = ModuleKind::AlphaOverLife; a.a0 = 1.0f; a.a1 = 0.0f; a.delay = 0.5f; fx.modules.push_back(a);
  ParticleSystem s(fx, 16);
  for (int i = 0; i < 150; ++i) s.update(0.01f, false);   // t = 0,375: dentro do atraso
  CHECK(std::fabs(s.pool().chunk(0).alpha[0] - 1.0f) < 1e-4f);
  for (int i = 0; i < 150; ++i) s.update(0.01f, false);   // t = 0,75: ja caindo
  CHECK(s.pool().chunk(0).alpha[0] < 0.9f && s.pool().chunk(0).alpha[0] > 0.1f);
  // Ida e volta de piso, trajetoria, redemoinho e forma.
  Effect all = baseEffect(10.0f);
  all.form = 3;
  Module fl; fl.kind = ModuleKind::Floor; fl.floorY = -3.0f; fl.bounce = 0.4f; fl.friction = 0.8f; all.modules.push_back(fl);
  Module rt; rt.kind = ModuleKind::Route; rt.routeCount = 2; rt.pts[1][0] = 7.0f; rt.follow = false; all.modules.push_back(rt);
  Module sw; sw.kind = ModuleKind::Swirl; sw.swirlTurns = 2.5f; sw.swirlRadius = 0.9f; sw.swirlHeight = 3.0f; all.modules.push_back(sw);
  all.modules.push_back(a);
  const auto rd = effectFromText(effectToJson(all).dump());
  CHECK(rd.has_value() && rd->form == 3 && rd->modules.size() == 4);
  CHECK(rd->modules[0].floorY == -3.0f && std::fabs(rd->modules[0].bounce - 0.4f) < 1e-5f && std::fabs(rd->modules[0].friction - 0.8f) < 1e-5f);
  CHECK(rd->modules[1].routeCount == 2 && rd->modules[1].pts[1][0] == 7.0f && !rd->modules[1].follow);
  CHECK(rd->modules[2].swirlTurns == 2.5f && rd->modules[2].swirlHeight == 3.0f && rd->modules[2].follow);
  CHECK(std::fabs(rd->modules[3].delay - 0.5f) < 1e-5f);
  // Valores invalidos sao recusados.
  CHECK(!effectFromText(R"({"modules":[{"type":"floor","bounce":2}]})").has_value());
  CHECK(!effectFromText(R"({"modules":[{"type":"route","points":[[0,0,0],[0,0,0],[0,0,0],[0,0,0],[0,0,0],[0,0,0],[0,0,0],[0,0,0],[0,0,0]]}]})").has_value());
  CHECK(!effectFromText(R"({"form":9})").has_value());
}

// (F5) Maximo vivo: o pool arredonda para chunks de 4096, mas o sistema respeita o maximo pedido.
TEST(particles_max_alive_limit) {
  Effect fx = baseEffect(5000.0f, 100.0f);
  ParticleSystem s(fx, 50);
  for (int i = 0; i < 10; ++i) s.update(0.1f, false);
  CHECK(s.alive() == 50);
  CHECK(s.stats().dropped > 0);
}

// (F5) Conversao do emissor antigo: taxa, maximo, cores, forma, area, rota, redemoinho e rebote sobrevivem.
TEST(particles_legacy_conversion) {
  const f32 grav[3] = {0, -9.8f, 0};
  LegacyEmitter o;
  o.rate = 77.0f; o.maxParticles = 321; o.lifetime = 2.0f; o.speed = 4.0f; o.spread = 33.0f; o.size = 0.5f; o.sizeEnd = 0.1f;
  o.gravityScale = -0.5f; o.bounce = 0.6f; o.floorY = 1.5f; o.form = 4; o.area = 1;
  o.areaSize[0] = 2.0f; o.areaSize[1] = 0.4f; o.areaSize[2] = 3.0f; o.alpha = 0.5f; o.fadeDelay = 1.0f; o.emitting = false;
  for (int k = 0; k < 3; ++k) { o.color[k] = 0.1f; o.color2[k] = 0.4f; o.color3[k] = 0.7f; o.colorEnd[k] = 1.0f; }
  const LegacyConversion c = effectFromLegacy(o, grav);
  CHECK(c.maxParticles == 321 && !c.playing);
  CHECK(c.fx.emitter.rate == 77.0f && c.fx.form == 4);
  CHECK(c.fx.emitter.shape == EmitShape::Box && std::fabs(c.fx.emitter.boxHalf[0] - 1.0f) < 1e-5f && std::fabs(c.fx.emitter.boxHalf[2] - 1.5f) < 1e-5f);
  CHECK(std::fabs(c.fx.init.speedMin - 3.0f) < 1e-5f && std::fabs(c.fx.init.speedMax - 5.0f) < 1e-5f && c.fx.init.coneDeg == 33.0f);
  const Module *grv = nullptr, *flr = nullptr, *col = nullptr, *sz = nullptr, *alp = nullptr;
  for (const Module& m : c.fx.modules) {
    if (m.kind == ModuleKind::Gravity) grv = &m;
    if (m.kind == ModuleKind::Floor) flr = &m;
    if (m.kind == ModuleKind::ColorOverLife) col = &m;
    if (m.kind == ModuleKind::SizeOverLife) sz = &m;
    if (m.kind == ModuleKind::AlphaOverLife) alp = &m;
  }
  CHECK(grv && std::fabs(grv->g[1] - 4.9f) < 1e-4f);
  CHECK(flr && flr->floorY == 1.5f && std::fabs(flr->bounce - 0.6f) < 1e-5f);
  CHECK(col && col->stops == 4 && sz && sz->s0 == 0.5f && sz->s1 == 0.1f);
  CHECK(alp && std::fabs(alp->delay - 0.5f) < 1e-5f);   // 1 s de atraso numa vida de 2 s
  // O efeito convertido sobrevive ao JSON.
  CHECK(effectFromText(effectToJson(c.fx).dump()).has_value());
  // Esfera, trajetoria e redemoinho.
  LegacyEmitter r; r.area = 2; r.areaSize[0] = 4.0f; r.route = true; r.routeCount = 3; r.routePts[2][0] = 9.0f;
  const LegacyConversion cr = effectFromLegacy(r, grav);
  CHECK(cr.fx.emitter.shape == EmitShape::Sphere && std::fabs(cr.fx.emitter.radius - 2.0f) < 1e-5f);
  const Module* rt = nullptr; bool hasGrav = false;
  for (const Module& m : cr.fx.modules) { if (m.kind == ModuleKind::Route) rt = &m; if (m.kind == ModuleKind::Gravity) hasGrav = true; }
  CHECK(rt && rt->routeCount == 3 && rt->pts[2][0] == 9.0f && !hasGrav && cr.fx.init.speedMax == 0.0f);
  LegacyEmitter t; t.tornado = true; t.tornadoSpeed = 2.0f; t.tornadoRadius = 1.2f; t.tornadoHeight = 5.0f;
  const LegacyConversion ct = effectFromLegacy(t, grav);
  const Module* sw = nullptr;
  for (const Module& m : ct.fx.modules) if (m.kind == ModuleKind::Swirl) sw = &m;
  CHECK(sw && sw->swirlTurns == 2.0f && sw->swirlRadius == 1.2f && sw->swirlHeight == 5.0f);
  // Rota e tornado juntos: a rota vence (como no sistema antigo).
  t.route = true; t.routeCount = 2;
  const LegacyConversion both = effectFromLegacy(t, grav);
  bool hasSwirl = false, hasRoute = false;
  for (const Module& m : both.fx.modules) { if (m.kind == ModuleKind::Swirl) hasSwirl = true; if (m.kind == ModuleKind::Route) hasRoute = true; }
  CHECK(hasRoute && !hasSwirl);
}

// (N07, passo 1) Malha da particula: sprite por padrao; cube e sphere se pedidos; nome desconhecido e rejeitado;
// ida e volta sem perda. Sprite nao grava a chave, para efeitos antigos continuarem iguais.
TEST(particles_mesh_kind_json) {
  auto plain = effectFromText(R"({"name":"poeira"})");
  CHECK(plain.has_value() && plain->mesh == MeshKind::Sprite);
  auto cube = effectFromText(R"({"name":"detritos","mesh":"cube"})");
  CHECK(cube.has_value() && cube->mesh == MeshKind::Cube);
  auto sph = effectFromText(R"({"name":"bolhas","mesh":"sphere"})");
  CHECK(sph.has_value() && sph->mesh == MeshKind::Sphere);
  CHECK(!effectFromText(R"({"mesh":"torus"})").has_value());   // malha desconhecida: falha fechada
  Effect fx;
  fx.mesh = MeshKind::Sphere;
  const Effect back = *effectFromText(effectToJson(fx).dump());
  CHECK(back.mesh == MeshKind::Sphere);
  const auto spriteJson = effectToJson(Effect{});
  CHECK(!spriteJson.has("mesh"));
}

// (N07, material) Bloco "mat": tint e lit sao lidos, o tint multiplica a cor dos quads (branco nao muda nada), a
// ida e volta preserva os dois, e o padrao nao grava o bloco.
TEST(particles_material_tint_and_lit) {
  auto fx = effectFromText(R"({"mat":{"tint":[1,0.5,0,1],"lit":false}})");
  CHECK(fx.has_value() && !fx->lit && fx->tint != 0xFFFFFFFFu);
  CHECK(!effectFromText(R"({"mat":5})").has_value());   // bloco que nao e objeto: falha fechada
  // Quad com cor branca recebe o tint: R fica 255, G ~127, B 0.
  const u32 white = 0xFFFFFFFFu;
  const u32 mixed = tool::particles::mulRgba(white, fx->tint);
  const u32 g = (mixed >> 8) & 0xffu;
  CHECK((mixed & 0xffu) == 255u && g >= 127u && g <= 129u);   // meio verde: ~128
  CHECK(((mixed >> 16) & 0xffu) == 0u);
  // Branco nao muda a cor.
  CHECK(tool::particles::mulRgba(0x336699FFu, white) == 0x336699FFu);
  // Ida e volta.
  const Effect back = *effectFromText(effectToJson(*fx).dump());
  CHECK(back.tint == fx->tint && !back.lit);
  // Padrao: nao grava o bloco.
  CHECK(!effectToJson(Effect{}).has("mat"));
}

// ---------------------------------------------------------------------------------------------------------------
// Volumetrico, CurlTurbulence, Sub-emissores (maxDepth=2), Residuos persistentes e 6 presets.
// ---------------------------------------------------------------------------------------------------------------

TEST(particles_curl_turbulence_deterministic_and_div_free) {
  auto make = [](u32 seed, bool on) {
    Effect fx = burstEffect(2000, EmitShape::Sphere);
    fx.emitter.radius = 2.0f;
    if (on) {
      Module m;
      m.kind = ModuleKind::CurlTurbulence;
      m.amp = 3.5f;
      m.freq = 0.6f;
      m.scroll = 0.4f;
      m.noiseSeed = seed;
      fx.modules.push_back(m);
    }
    return fx;
  };
  ParticleSystem a(make(7, true), 4000), b(make(7, true), 4000), c(make(8, true), 4000), n(make(7, false), 4000);
  for (int i = 0; i < 20; ++i) {
    a.update(1.0f / 60.0f, false);
    b.update(1.0f / 60.0f, true);
    c.update(1.0f / 60.0f, false);
    n.update(1.0f / 60.0f, false);
  }
  CHECK(positions(a) == positions(b));
  CHECK(positions(a) != positions(c));
  CHECK(positions(a) != positions(n));

  // Divergencia numerica de curlNoise3 deve ser proxima de zero (campo solenoidal).
  const f32 h = 0.02f;
  double maxAbsDiv = 0.0;
  for (int k = 0; k < 25; ++k) {
    const f32 x = 0.37f * static_cast<f32>(k) - 2.1f;
    const f32 y = 0.51f * static_cast<f32>(k) + 0.7f;
    const f32 z = -0.29f * static_cast<f32>(k) + 1.3f;
    f32 xp[3], xm[3], yp[3], ym[3], zp[3], zm[3];
    curlNoise3(x + h, y, z, 11, xp); curlNoise3(x - h, y, z, 11, xm);
    curlNoise3(x, y + h, z, 11, yp); curlNoise3(x, y - h, z, 11, ym);
    curlNoise3(x, y, z + h, 11, zp); curlNoise3(x, y, z - h, 11, zm);
    const double div = ((xp[0] - xm[0]) + (yp[1] - ym[1]) + (zp[2] - zm[2])) / (2.0 * h);
    maxAbsDiv = std::max(maxAbsDiv, std::fabs(div));
  }
  CHECK(maxAbsDiv < 0.05);
}

TEST(particles_sub_emitter_triggers_and_depth_cap) {
  // 1) OnBirth
  {
    Effect fx = baseEffect(0.0f, 5.0f);
    fx.emitter.bursts.push_back({0.0f, 3});
    fx.subEmitter.enabled = true;
    fx.subEmitter.trigger = SubTrigger::OnBirth;
    fx.subEmitter.preset = "smoke";
    fx.subEmitter.count = 4;
    fx.subEmitter.probability = 1.0f;
    ParticleSystem s(fx, 1024);
    s.update(1.0f / 60.0f, false);
    CHECK(s.alive() == 3);
    CHECK(s.birthEvents().size() == 3);
    CHECK(s.child() != nullptr && s.child()->depth() == 1);
    CHECK(s.child()->alive() == 12);
    CHECK(s.totalAlive() == 15);
  }

  // 2) OnDeath + inheritVel
  {
    Effect fx = baseEffect(0.0f, 0.1f);
    fx.emitter.bursts.push_back({0.0f, 2});
    fx.init.dir[0] = 1; fx.init.dir[1] = 0; fx.init.dir[2] = 0;
    fx.init.speedMin = fx.init.speedMax = 10.0f;
    fx.subEmitter.enabled = true;
    fx.subEmitter.trigger = SubTrigger::OnDeath;
    fx.subEmitter.preset = "smoke";
    fx.subEmitter.count = 3;
    fx.subEmitter.inheritVel = 0.5f;
    ParticleSystem s(fx, 1024);
    s.update(0.05f, false);
    CHECK(s.alive() == 2 && s.deathEvents().empty());
    s.update(0.06f, false);   // expira em 0.11s > 0.1s
    CHECK(s.alive() == 0);
    CHECK(s.deathEvents().size() == 2);
    CHECK(s.child() != nullptr && s.child()->alive() == 6);
    CHECK(s.child()->pool().chunk(0).vx[0] > 4.0f);   // herdou ~5 m/s em +X
  }

  // 3) OnCollision (Floor + notifyCollision) + maxDepth = 2 (nao cria depth 3)
  {
    Effect fx = baseEffect(0.0f, 5.0f);
    fx.subEmitter.enabled = true;
    fx.subEmitter.trigger = SubTrigger::OnCollision;
    fx.subEmitter.preset = "smoke";
    fx.subEmitter.count = 2;
    ParticleSystem s(fx, 512);
    s.setPresetResolver([](const std::string& name) -> std::optional<Effect> {
      if (name == "chain") {
        Effect c = baseEffect(0.0f, 5.0f);
        c.subEmitter.enabled = true;
        c.subEmitter.trigger = SubTrigger::OnBirth;
        c.subEmitter.preset = "chain";
        c.subEmitter.count = 2;
        return c;
      }
      return std::nullopt;
    });
    Effect chainFx = baseEffect(0.0f, 5.0f);
    chainFx.subEmitter.enabled = true;
    chainFx.subEmitter.trigger = SubTrigger::OnCollision;
    chainFx.subEmitter.preset = "chain";
    chainFx.subEmitter.count = 2;
    s.setEffect(chainFx);
    s.notifyCollision({1.0f, 0.0f, 2.0f}, {0.0f, -5.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
    s.update(1.0f / 60.0f, false);
    CHECK(s.collisionEvents().size() == 1);
    CHECK(s.child() != nullptr && s.child()->depth() == 1 && s.child()->alive() == 2);
    CHECK(s.child()->child() != nullptr && s.child()->child()->depth() == 2 && s.child()->child()->alive() == 4);
    CHECK(s.child()->child()->child() == nullptr);   // maxDepth = 2 respeitado!

    s.clear();
    CHECK(s.alive() == 0 && s.totalAlive() == 0);
    CHECK(s.birthEvents().empty() && s.deathEvents().empty() && s.collisionEvents().empty());
  }
}

TEST(particles_persistent_residue_spawn_fade_and_budget) {
  Effect fx = baseEffect(0.0f, 5.0f);
  fx.persistent.enabled = true;
  fx.persistent.trigger = SubTrigger::OnCollision;
  fx.persistent.kind = ResidueKind::Blood;
  fx.persistent.persistLifetime = 2.0f;
  fx.persistent.fadeOutDuration = 1.0f;
  fx.persistent.radiusMin = 0.3f;
  fx.persistent.radiusMax = 0.3f;
  fx.persistent.color[0] = 0.4f; fx.persistent.color[1] = 0.02f; fx.persistent.color[2] = 0.02f; fx.persistent.color[3] = 1.0f;
  fx.persistent.wetness = 0.85f;
  fx.persistent.roughness = 0.2f;
  fx.persistent.maxResidueBudget = 4;

  ParticleSystem s(fx, 64);
  for (int i = 0; i < 7; ++i) {
    s.notifyCollision({static_cast<f32>(i), 0.0f, 0.0f}, {0.0f, -3.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
  }
  // Ring buffer limitado ao orcamento 4 (os 3 mais antigos foram descartados, restam x = 3,4,5,6).
  CHECK(s.residueCount() == 4);
  CHECK(std::fabs(s.residueAt(0).pos.x - 3.0f) < 1e-5f);
  CHECK(std::fabs(s.residueAt(3).pos.x - 6.0f) < 1e-5f);

  std::vector<QuadInstance> rq;
  buildResidueQuads(s, rq);
  CHECK(rq.size() == 4);
  CHECK(std::fabs(rq[0].cy - 0.005f) < 1e-5f);   // offset de 0.005m ao longo da normal
  CHECK((rq[0].material & 3u) == 3u);            // shaderMode = 3
  CHECK((rq[0].color >> 24) == 255u);            // alfa cheio antes do fadeOut

  // Avanca 1.5s: metade do fadeOut [1.0, 2.0] -> alfa ~ 128.
  s.update(1.5f, false);
  buildResidueQuads(s, rq);
  CHECK(rq.size() == 4);
  const u32 midA = rq[0].color >> 24;
  CHECK(midA >= 120u && midA <= 135u);

  // Avanca mais 0.6s (total 2.1s >= 2.0s): residuos expiram e sao removidos.
  s.update(0.6f, false);
  CHECK(s.residueCount() == 0);
  buildResidueQuads(s, rq);
  CHECK(rq.empty());

  // Tambem dispara via modulo Floor automatico.
  Module g; g.kind = ModuleKind::Gravity; fx.modules.push_back(g);
  Module fl; fl.kind = ModuleKind::Floor; fl.floorY = 0.0f; fl.bounce = 0.2f; fx.modules.push_back(fl);
  fx.emitter.bursts.push_back({0.0f, 1});
  ParticleSystem sf(fx, 64);
  sf.setOrigin(0.0f, 0.5f, 0.0f);
  for (int i = 0; i < 60; ++i) sf.update(1.0f / 60.0f, false);
  CHECK(sf.residueCount() >= 1);
  sf.reset();
  CHECK(sf.residueCount() == 0);
}

TEST(particles_json_roundtrip_volumetric_sub_persistent_and_presets) {
  Effect fx = baseEffect(50.0f, 2.5f);
  fx.shaderMode = 2;
  fx.velStretch = 0.75f;
  fx.noiseErosion = 0.6f;
  fx.litStrength = 1.25f;
  fx.blackbody = true;
  fx.maxParticles = 4096;
  fx.cullDistance = 85.0f;
  fx.updateRateHz = 30.0f;
  Module curl; curl.kind = ModuleKind::CurlTurbulence; curl.amp = 2.2f; curl.freq = 0.8f; curl.scroll = 0.5f; curl.noiseSeed = 17; curl.every = 2;
  fx.modules.push_back(curl);
  fx.subEmitter.enabled = true;
  fx.subEmitter.trigger = SubTrigger::OnCollision;
  fx.subEmitter.preset = "sparks";
  fx.subEmitter.count = 6;
  fx.subEmitter.probability = 0.75f;
  fx.subEmitter.inheritVel = 0.4f;
  fx.persistent.enabled = true;
  fx.persistent.trigger = SubTrigger::OnCollision;
  fx.persistent.kind = ResidueKind::Scorch;
  fx.persistent.persistLifetime = 22.0f;
  fx.persistent.fadeOutDuration = 5.0f;
  fx.persistent.radiusMin = 0.4f;
  fx.persistent.radiusMax = 0.9f;
  fx.persistent.color[0] = 0.1f; fx.persistent.color[1] = 0.08f; fx.persistent.color[2] = 0.07f; fx.persistent.color[3] = 0.9f;
  fx.persistent.wetness = 0.35f;
  fx.persistent.roughness = 0.7f;
  fx.persistent.maxResidueBudget = 128;

  const std::string dumped = effectToJson(fx).dump();
  auto back = effectFromText(dumped);
  CHECK(back.has_value());
  CHECK(effectToJson(*back).dump() == dumped);
  CHECK(back->shaderMode == 2 && std::fabs(back->velStretch - 0.75f) < 1e-5f);
  CHECK(std::fabs(back->noiseErosion - 0.6f) < 1e-5f && std::fabs(back->litStrength - 1.25f) < 1e-5f && back->blackbody);
  CHECK(back->maxParticles == 4096 && std::fabs(back->cullDistance - 85.0f) < 1e-4f && std::fabs(back->updateRateHz - 30.0f) < 1e-4f);
  CHECK(back->subEmitter.enabled && back->subEmitter.trigger == SubTrigger::OnCollision && back->subEmitter.preset == "sparks" && back->subEmitter.count == 6);
  CHECK(back->persistent.enabled && back->persistent.kind == ResidueKind::Scorch && back->persistent.maxResidueBudget == 128);
  CHECK(back->modules.size() == 1 && back->modules[0].kind == ModuleKind::CurlTurbulence && back->modules[0].every == 2);

  // Todos os 6 presets principais (+ fluid) carregam e fazem ida e volta identica.
  for (const char* name : {"smoke", "fire", "fluid_blood", "sparks", "explosion_soot", "clouds", "fluid"}) {
    const char* txt = presetJson(name);
    CHECK(txt != nullptr);
    auto p = effectFromText(txt);
    CHECK(p.has_value());
    const std::string pDump = effectToJson(*p).dump();
    auto pAgain = effectFromText(pDump);
    CHECK(pAgain.has_value() && effectToJson(*pAgain).dump() == pDump);
  }
  auto blood = effectFromText(presetJson("fluid_blood"));
  CHECK(blood->persistent.enabled && blood->persistent.kind == ResidueKind::Blood && blood->persistent.wetness > 0.8f);
  auto expl = effectFromText(presetJson("explosion_soot"));
  CHECK(expl->subEmitter.enabled && expl->subEmitter.preset == "smoke" && expl->persistent.enabled && expl->persistent.kind == ResidueKind::Soot);

  // Valores invalidos sao recusados (fail-closed).
  CHECK(!effectFromText(R"({"shaderMode":9})").has_value());
  CHECK(!effectFromText(R"({"velStretch":-1})").has_value());
  CHECK(!effectFromText(R"({"subEmitter":{"trigger":"invalid"}})").has_value());
  CHECK(!effectFromText(R"({"persistent":{"kind":"lava"}})").has_value());
  CHECK(!effectFromText(R"({"persistent":{"maxResidueBudget":0}})").has_value());
}

TEST(particles_quad_32_bytes_and_packing) {
  static_assert(sizeof(QuadInstance) == 32, "QuadInstance deve ter exatamente 32 bytes");
  CHECK(sizeof(QuadInstance) == 32);

  Effect fx = baseEffect(0.0f, 5.0f);
  fx.emitter.bursts.push_back({0.0f, 1});
  fx.shader = ShaderKind::Alpha;
  fx.shaderMode = 2;
  fx.velStretch = 0.5f;
  fx.noiseErosion = 0.4f;
  fx.litStrength = 1.0f;
  fx.init.dir[0] = 0; fx.init.dir[1] = 1; fx.init.dir[2] = 0;
  fx.init.speedMin = fx.init.speedMax = 4.0f;
  ParticleSystem s(fx, 16);
  s.update(0.01f, false);
  const f32 R[3] = {1, 0, 0}, U[3] = {0, 1, 0}, F[3] = {0, 0, -1};
  QuadBatch b;
  buildQuads(s, QuadView::billboard(R, U, F), b, false);
  CHECK(b.quads.size() == 1);
  const QuadInstance& q = b.quads[0];
  CHECK((q.material & 3u) == 2u);                   // shaderMode = 2
  CHECK(((q.material >> 10) & 255u) > 0u);          // stretchAspect > 1.0
  CHECK(((q.material >> 27) & 1u) == 1u);           // flag isLiquid ligada (shaderMode=2 + Alpha)
  // Velocidade puramente em +Y (eixo U da camera): rotacao deve alinhar em +pi/2 radianos.
  CHECK(std::fabs(q.rot - 1.5707963f) < 1e-3f);
}

TEST(particles_fluid_mechanics_engine_boundary) {
  tool::fluid::Sim sim;
  sim.emitters.push_back({{0.f, 1.f, 0.f}, 20.f, 1.f, 1.f, 10.f, true, 0.f});
  sim.step(0.1f);
  CHECK(sim.alive() > 0);
  sim.step(0.05f);
  CHECK(sim.alive() > 0);
}

TEST(particles_stop_emitting_lets_the_live_ones_finish) {
  ParticleSystem sys(*effectFromText(R"({"emitter":{"rate":100},"init":{"life":[0.5,0.5]}})"), 1000);
  for (int i = 0; i < 6; ++i) sys.update(1.0f / 30.0f, false);
  const tool::u64 born = sys.stats().spawned;
  CHECK(born > 0 && sys.alive() > 0);
  sys.setEmitting(false);
  CHECK(!sys.idle());
  for (int i = 0; i < 20; ++i) sys.update(1.0f / 30.0f, false);
  CHECK(sys.stats().spawned == born && sys.alive() == 0 && sys.idle());
}

TEST(particles_weapon_presets_fire_once_per_restart) {
  for (const char* name : {"muzzle_flash", "gun_smoke", "bullet_impact", "impact_dust"}) {
    ParticleSystem sys(*effectFromText(presetJson(name)), 1000);
    sys.update(1.0f / 60.0f, false);
    const u32 first = sys.alive();
    CHECK(first > 0);
    for (int i = 0; i < 120; ++i) sys.update(1.0f / 60.0f, false);
    CHECK(sys.alive() == 0 && sys.idle());
    sys.restart();
    sys.update(1.0f / 60.0f, false);
    CHECK(sys.alive() == first);
  }
}

TEST(particles_trail_covers_the_path_whatever_the_speed) {
  ParticleSystem sys(*effectFromText(R"({"emitter":{"rate":0,"perMeter":10},"init":{"life":[5,5],"speed":[0,0]}})"), 1000);
  sys.setOrigin(0, 0, 0);
  sys.update(1.0f / 60.0f, false);
  CHECK(sys.alive() == 0);                       // parado nao deixa rastro
  sys.setOrigin(2, 0, 0);
  sys.update(1.0f / 60.0f, false);
  CHECK(sys.alive() == 20);
  f32 lo = 9, hi = -9;
  for (u32 i = 0; i < 20; ++i) { lo = std::min(lo, sys.pool().chunk(0).px[i]); hi = std::max(hi, sys.pool().chunk(0).px[i]); }
  CHECK(lo > 0.0f && lo < 0.15f && hi > 1.95f && hi < 2.01f);
  sys.setEmitting(false);
  sys.setOrigin(8, 0, 0);
  sys.update(1.0f / 60.0f, false);
  sys.setEmitting(true);
  sys.update(1.0f / 60.0f, false);
  CHECK(sys.alive() == 20);                      // o caminho feito desligado nao aparece
  sys.setOrigin(500, 0, 0);
  sys.update(1.0f / 60.0f, false);
  CHECK(sys.alive() == 20);                      // teleporte nao risca a cena
  const auto back = effectFromText(effectToJson(sys.effect()).dump());
  CHECK(back && back->emitter.perMeter == 10.0f);
}

TEST(particles_blood_spreads_and_dries) {
  Effect fx = *effectFromText(presetJson("blood_hit"));
  ParticleSystem sys(fx, 100);
  sys.setEmitting(false);
  sys.notifyCollision({0, 0, 0}, {0, -3, 0}, {0, 1, 0});
  std::vector<QuadInstance> at0, wet, dry;
  buildResidueQuads(sys, at0);
  sys.update(0.5f, false);
  buildResidueQuads(sys, wet);
  for (int i = 0; i < 30; ++i) sys.update(1.0f, false);
  buildResidueQuads(sys, dry);
  CHECK(at0.size() == 1 && wet.size() == 1 && dry.size() == 1);
  CHECK(wet[0].size > at0[0].size * 1.5f);
  CHECK((dry[0].color & 0xFFu) < (wet[0].color & 0xFFu));
  CHECK(((dry[0].material >> 10) & 0xFFu) < ((wet[0].material >> 10) & 0xFFu));
}

TEST(particle_mesh_body_survives_saving) {
  using namespace tool::particles;
  Effect fx; fx.name = "pedras";
  CHECK(effectToJson(fx).dump().find("mesh") == std::string::npos);   // efeito antigo: arquivo igual
  fx.mesh = MeshKind::Model; fx.meshFile = "Assets/pedra.glb"; fx.meshTurn = MeshTurn::Tumble; fx.meshSpin = 90.f; fx.meshMax = 300;
  const auto back = effectFromJson(effectToJson(fx));
  CHECK(back && back->mesh == MeshKind::Model && back->meshFile == fx.meshFile && back->meshTurn == MeshTurn::Tumble);
  CHECK(back && back->meshSpin == 90.f && back->meshMax == 300u);
  tool::Json bad = effectToJson(fx);
  bad.set("meshTurn", "diagonal");
  CHECK(!effectFromJson(bad));
}

TEST(ribbon_follows_the_object_and_fades_when_it_stops) {
  const Effect fx = *effectFromText(presetJson("trail_muzzle"));
  RibbonTrail r;
  std::vector<QuadInstance> q;
  r.build(fx, q);
  CHECK(q.empty());
  float x = 0.f;
  for (int i = 0; i < 60; ++i) { const float p[3] = {x += 0.05f, 1.f, 0.f}; r.update(fx.ribbon, p, true, 1.f / 60.f); }
  r.build(fx, q);
  CHECK(q.size() > 10 && q.size() == r.count());
  CHECK(q.back().cx == x && q.back().temp == 0.f && q.front().temp == 1.f);   // termina no objeto; so o ultimo no fica solto
  CHECK(q.front().cx < q.back().cx && q.front().cy > 1.05f);                   // o trecho velho ficou para tras e subiu
  CHECK(q.front().size > q.back().size && (q.front().color >> 24) < (q.back().color >> 24));
  for (const QuadInstance& n : q) CHECK((n.material & kRibbonBit) != 0u && (n.material & 3u) == 0u);
  const float end[3] = {x, 1.f, 0.f};
  r.update(fx.ribbon, end, false, 1.f / 60.f);
  CHECK(r.alive());
  for (int i = 0; i < 120; ++i) r.update(fx.ribbon, end, false, 1.f / 60.f);
  CHECK(!r.alive() && r.count() == 0);
}

TEST(ribbon_smokes_standing_still_within_its_limit) {
  RibbonDesc d; d.life = 1.f; d.rise = 0.5f; d.points = 16;
  for (const float dt : {1.f / 30.f, 1.f / 240.f}) {
    RibbonTrail r;
    const float p[3] = {0.f, 0.f, 0.f};
    for (float t = 0.f; t < 3.f; t += dt) { r.update(d, p, true, dt); CHECK(r.count() <= 17); }
    Effect fx; fx.mesh = MeshKind::Ribbon; fx.ribbon = d;
    std::vector<QuadInstance> q;
    r.build(fx, q);
    CHECK(q.size() >= 12 && q.front().cy > 0.4f);
  }
}

TEST(ribbon_does_not_cross_the_map_on_teleport_or_restart) {
  RibbonDesc d; d.life = 2.f;
  RibbonTrail r;
  const float a[3] = {0.f, 0.f, 0.f}, away[3] = {100.f, 0.f, 0.f}, close[3] = {5.f, 0.f, 0.f};
  const auto run = [&](const float* p, bool on) { for (int i = 0; i < 10; ++i) r.update(d, p, on, 1.f / 60.f); };
  run(a, true); run(away, true); run(away, false); run(close, true);
  Effect fx; fx.mesh = MeshKind::Ribbon; fx.ribbon = d;
  std::vector<QuadInstance> q;
  r.build(fx, q);
  for (size_t i = 0; i + 1 < q.size(); ++i) CHECK(q[i].temp == 0.f || std::fabs(q[i].cx - q[i + 1].cx) < 1.f);
  CHECK(q.size() > 4 && q.back().cx == 5.f);
}

TEST(ribbon_survives_saving_and_clamps_bad_values) {
  Effect fx; fx.name = "fita"; fx.mesh = MeshKind::Ribbon;
  fx.ribbon = {2.5f, 0.02f, 0.4f, 0.3f, 0.1f, 64};
  const auto back = effectFromJson(effectToJson(fx));
  CHECK(back && back->mesh == MeshKind::Ribbon && back->ribbon.life == 2.5f && back->ribbon.width == 0.02f);
  CHECK(back && back->ribbon.widthEnd == 0.4f && back->ribbon.rise == 0.3f && back->ribbon.wave == 0.1f && back->ribbon.points == 64);
  const auto bad = effectFromText(R"({"mesh":"ribbon","ribbon":{"life":0,"points":99999}})");
  CHECK(bad && bad->ribbon.life == 0.05f && bad->ribbon.points == kMaxRibbonPoints);
}
