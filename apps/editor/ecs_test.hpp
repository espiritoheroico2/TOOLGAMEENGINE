// ecs_test.hpp - Teste de eficiencia do ECS pelo Console: "test ECS: N".
//
// O comando cria (ou reaproveita) o objeto "ECScall" e arma o SpawnerComp dele. Durante o Play, o sistema cria as
// esferas aos poucos (perFrame por quadro, ~4 s no total), no ceu, como FILHAS do ECScall. Cada esfera tem
// Transform, MeshRenderer, PhysicsComp (Newtoon, colisor de esfera) e Parent. O Stop desfaz tudo (snapshot).
// Use "test ECS: 100000" para mais; o limite e 1.000.000 de esferas (a memoria cresce ~1 KB por esfera).
#pragma once

#include "dev_flags.hpp"
#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>

namespace editor {

namespace ecs_detail {
inline uint32_t lcg(uint32_t& s) { s = s * 1664525u + 1013904223u; return s; }
inline float frand(uint32_t& s) { return static_cast<float>(lcg(s) >> 8) * (1.f / 16777216.f); }   // [0,1)
inline double nowSec() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// Ruido continuo 2D deterministico (C2 quintico) em coordenadas mundiais (wx, wz) para terrenos sem emendas entre planes.
inline float hash2D(int x, int z, std::uint32_t seed) {
  std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(z) * 668265263u + seed * 1442695041u + 1013904223u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return static_cast<float>((h ^ (h >> 16)) & 0x00FFFFFFu) * (1.f / 16777216.f);
}
inline float valueNoise2D(float x, float z, std::uint32_t seed) {
  const int ix = static_cast<int>(std::floor(x)), iz = static_cast<int>(std::floor(z));
  const float fx = x - static_cast<float>(ix), fz = z - static_cast<float>(iz);
  const float ux = fx * fx * fx * (fx * (fx * 6.f - 15.f) + 10.f);
  const float uz = fz * fz * fz * (fz * (fz * 6.f - 15.f) + 10.f);
  const float a = hash2D(ix, iz, seed), b = hash2D(ix + 1, iz, seed);
  const float c = hash2D(ix, iz + 1, seed), d = hash2D(ix + 1, iz + 1, seed);
  return (a + (b - a) * ux) + ((c + (d - c) * ux) - (a + (b - a) * ux)) * uz;
}
inline float smoothstep01(float e0, float e1, float x) {
  const float t = std::clamp((x - e0) / (e1 - e0), 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}
inline float terrainHeight(float wx, float wz, std::uint32_t seed) {
  // Cordilheira alpina esculpida (estilo Gaea/UE5): picos piramidais largos (Voronoi) + contrafortes erodidos + vales glaciais (-6m a +88m).
  const float ox = static_cast<float>(seed & 1023u) * 2.13f;
  const float oz = static_cast<float>((seed >> 10) & 1023u) * 2.47f;
  const float x0 = wx + ox, z0 = wz + oz;
  // Domain warp organico para que os vales e cristas curvem naturalmente.
  const float wx1 = (valueNoise2D(x0 * 0.009f + 11.3f, z0 * 0.009f - 7.1f, seed ^ 0xA5A5A5A5u) - 0.5f) * 20.f;
  const float wz1 = (valueNoise2D(x0 * 0.009f - 19.7f, z0 * 0.009f + 23.9f, seed ^ 0x5A5A5A5Au) - 0.5f) * 20.f;
  const float px = x0 + wx1, pz = z0 + wz1;

  // 1) Macicos piramidais largos por celula (cada celula de 76m forma um pico ou vale amplo, nunca paredes finas de labirinto).
  const float invCell = 1.f / 76.f;
  const float gx = px * invCell, gz = pz * invCell;
  const int ix = static_cast<int>(std::floor(gx)), iz = static_cast<int>(std::floor(gz));
  float peakField = 0.f;
  for (int dz = -1; dz <= 1; ++dz) {
    for (int dx = -1; dx <= 1; ++dx) {
      const int cx = ix + dx, cz = iz + dz;
      const float jx = static_cast<float>(cx) + 0.18f + hash2D(cx, cz, seed ^ 0x13579BDFu) * 0.64f;
      const float jz = static_cast<float>(cz) + 0.18f + hash2D(cx, cz, seed ^ 0x2468ACE1u) * 0.64f;
      const float d = std::sqrt((gx - jx) * (gx - jx) + (gz - jz) * (gz - jz));
      const float h = 0.35f + hash2D(cx, cz, seed ^ 0x7F4A7C15u) * 0.65f;
      const float cone = std::max(0.f, 1.f - d * 0.92f);
      // Encosta concava-piramidal (base larga que afina em cume dramatico, sem parecer morro redondo).
      const float m = std::pow(cone, 1.35f) * h;
      if (m > peakField) peakField = m;
    }
  }

  // 2) Contrafortes e cristas secundarias ponderados pela altitude do macico (erosao alpina real).
  const float n0 = valueNoise2D(px * 0.016f + 3.1f,  pz * 0.016f - 4.7f,  seed ^ 0x9E3779B9u);
  const float n1 = valueNoise2D(px * 0.038f - 14.2f, pz * 0.038f + 9.8f,  seed ^ 0x85EBCA6Bu);
  const float n2 = valueNoise2D(px * 0.088f + 27.6f, pz * 0.088f - 18.4f, seed ^ 0xC2B2AE35u);
  const float spur0 = 1.f - std::fabs(n0 * 2.f - 1.f);
  const float spur1 = 1.f - std::fabs(n1 * 2.f - 1.f);
  const float spurs = (spur0 * spur0 * 0.65f + spur1 * spur1 * 0.35f);

  const float valley = (n0 * 0.65f + n1 * 0.35f) * 7.f - 5.5f;
  const float mountain = peakField * (56.f + spurs * 32.f);
  const float crag = (n2 - 0.5f) * 6.5f * smoothstep01(0.18f, 0.75f, peakField);
  return valley + mountain + crag;
}
// Malha simples de grama: losango esticado de 4 pontas (4 vertices, 2 triangulos), ancorado em y = 0.
inline tool::Mesh buildGrassBladeMesh() {
  tool::Mesh m;
  m.pos = {
    { 0.00f, 0.00f, 0.00f},   // ponta inferior (fincada no chao)
    {-0.16f, 0.38f, 0.00f},   // ponta esquerda
    { 0.16f, 0.38f, 0.00f},   // ponta direita
    { 0.00f, 1.18f, 0.00f}    // ponta superior esticada (visivel saindo do chao)
  };
  const tool::Vec3 n = tool::normalize({0.f, 0.55f, 0.83f});
  m.normal = {n, n, n, n};
  m.uv = {0.5f, 0.0f, 0.0f, 0.35f, 1.0f, 0.35f, 0.5f, 1.0f};
  m.idx = {0, 1, 2, 2, 1, 3};
  return m;
}
inline tool::Vec3 terrainNormal(float wx, float wz, std::uint32_t seed) {
  constexpr float eps = 0.25f;
  const float hL = terrainHeight(wx - eps, wz, seed), hR = terrainHeight(wx + eps, wz, seed);
  const float hD = terrainHeight(wx, wz - eps, seed), hU = terrainHeight(wx, wz + eps, seed);
  return tool::normalize({hL - hR, 2.f * eps, hD - hU});
}
inline tool::Mesh buildTerrainTileMesh(float originX, float originZ, float tileSize, int sub, std::uint32_t seed) {
  tool::Mesh m;
  const int stride = sub + 1;
  const std::size_t vcount = static_cast<std::size_t>(stride) * static_cast<std::size_t>(stride);
  const std::size_t icount = static_cast<std::size_t>(sub) * static_cast<std::size_t>(sub) * 6u;
  m.pos.resize(vcount);
  m.normal.resize(vcount);
  m.uv.resize(vcount * 2u);
  m.idx.resize(icount);
  const float inv = 1.f / static_cast<float>(sub);
  for (int iz = 0; iz <= sub; ++iz) {
    const float vz = static_cast<float>(iz) * inv;
    const float lz = vz * tileSize;
    const float wz = originZ + lz;
    for (int ix = 0; ix <= sub; ++ix) {
      const float vx = static_cast<float>(ix) * inv;
      const float lx = vx * tileSize;
      const float wx = originX + lx;
      const std::size_t k = static_cast<std::size_t>(iz * stride + ix);
      m.pos[k] = {lx, terrainHeight(wx, wz, seed), lz};
      m.normal[k] = terrainNormal(wx, wz, seed);
      m.uv[k * 2u] = vx * 4.f;
      m.uv[k * 2u + 1u] = vz * 4.f;
    }
  }
  std::size_t wIdx = 0;
  for (int iz = 0; iz < sub; ++iz) {
    for (int ix = 0; ix < sub; ++ix) {
      const tool::u32 v00 = static_cast<tool::u32>(iz * stride + ix);
      const tool::u32 v10 = v00 + 1u;
      const tool::u32 v01 = v00 + static_cast<tool::u32>(stride);
      const tool::u32 v11 = v01 + 1u;
      m.idx[wIdx++] = v00; m.idx[wIdx++] = v01; m.idx[wIdx++] = v10;
      m.idx[wIdx++] = v10; m.idx[wIdx++] = v01; m.idx[wIdx++] = v11;
    }
  }
  return m;
}
} // namespace ecs_detail

inline bool Editor::pushRuntimeBody(tool::Entity e) {
  auto& w = scene.world();
  const PhysicsComp* p = w.get<PhysicsComp>(e); const SolidBodyComp* sb = w.get<SolidBodyComp>(e); const Transform* t = w.get<Transform>(e);
  if ((!p && !sb) || !t || w.has<Inactive>(e) || !sceneInfo.physics.enabled) return false;
  const tool::Mat4 wm = worldMat(e);
  Newtoon::Transform nt; nt.position = {wm.m[3][0], wm.m[3][1], wm.m[3][2]}; nt.rotation = eulerToQuat(t->rot);
  Newtoon::Collider c = colliderFor(e); c.isTrigger = p ? p->trigger : sb->trigger;
  c.materialId = 0;   // material padrao (o teste nao precisa de material por objeto)
  Newtoon::Rigidbody r;
  if (p) {
    if (p->body == 1) Newtoon::SetMassFromShape(r, c, p->mass); else { r.inverseMass = 0.f; r.inverseInertiaLocal = {0, 0, 0}; r.isKinematic = (p->body == 2); }
    r.useGravity = p->useGravity; r.gravityScale = p->gravityScale; r.linearDamping = p->linearDamping; r.angularDamping = p->angularDamping;
    r.freezeRotation = p->freezeRotation; r.useCCD = p->ccd; r.overrideGravity = p->overrideGravity; r.gravity = {p->gravity[0], p->gravity[1], p->gravity[2]};
  } else {
    r.inverseMass = 0.f; r.inverseInertiaLocal = {0, 0, 0}; r.useGravity = false;
  }
  play.registerBodyHandle(e, static_cast<uint32_t>(play.ents.size()));
  play.ents.push_back(e); play.tf.push_back(nt); play.rb.push_back(r); play.col.push_back(c);
  play.dead.push_back(0); play.culled.push_back(0); play.wasSleeping.push_back(0);
  return true;
}

// Leva um ponto do mundo para coordenadas locais de um pai com matriz afim `pm` (coluna-maior: pm.m[coluna][linha]).
// local = A^-1 * (mundo - t), onde A e a parte 3x3 e t a translacao. Devolve a escala de volume do pai (cbrt |det A|),
// para a escala da filha acompanhar o pai. Pai degenerado (det ~ 0): devolve o deslocamento sem rotacao e escala 1.
inline float worldToParentLocal(const tool::Mat4& pm, const float world[3], float out[3]) {
  const float a00 = pm.m[0][0], a01 = pm.m[1][0], a02 = pm.m[2][0];   // linha 0 de A
  const float a10 = pm.m[0][1], a11 = pm.m[1][1], a12 = pm.m[2][1];   // linha 1
  const float a20 = pm.m[0][2], a21 = pm.m[1][2], a22 = pm.m[2][2];   // linha 2
  const float d[3] = {world[0] - pm.m[3][0], world[1] - pm.m[3][1], world[2] - pm.m[3][2]};
  // Cofatores (C_ij); inversa = adj / det, com adj[i][j] = C_ji.
  const float C00 = a11 * a22 - a12 * a21, C01 = a12 * a20 - a10 * a22, C02 = a10 * a21 - a11 * a20;
  const float C10 = a02 * a21 - a01 * a22, C11 = a00 * a22 - a02 * a20, C12 = a01 * a20 - a00 * a21;
  const float C20 = a01 * a12 - a02 * a11, C21 = a02 * a10 - a00 * a12, C22 = a00 * a11 - a01 * a10;
  const float det = a00 * C00 + a01 * C01 + a02 * C02;
  if (std::fabs(det) < 1e-12f) {
    out[0] = d[0]; out[1] = d[1]; out[2] = d[2];
    return 1.f;
  }
  const float inv = 1.f / det;
  out[0] = inv * (C00 * d[0] + C10 * d[1] + C20 * d[2]);
  out[1] = inv * (C01 * d[0] + C11 * d[1] + C21 * d[2]);
  out[2] = inv * (C02 * d[0] + C12 * d[1] + C22 * d[2]);
  return std::cbrt(std::fabs(det));
}

inline void Editor::tickSpawners(float) {
  tickProgressiveTests();
  if (!playing) return;
  auto& w = scene.world();
  std::vector<tool::Entity> spawners;
  w.each<SpawnerComp>([&](tool::Entity e, SpawnerComp& sp) { if (sp.armed) spawners.push_back(e); });
  for (tool::Entity e : spawners) {
    SpawnerComp* sp = w.get<SpawnerComp>(e);
    if (!sp || !sp->armed) continue;
    if (sp->startedAt < 0) { sp->startedAt = ecs_detail::nowSec(); tool::logInfo("ECS test: creating " + std::to_string(sp->total) + " spheres, " + std::to_string(sp->perFrame) + " per frame"); }
    const long long n = std::min<long long>(sp->perFrame, sp->total - sp->spawned);
    const tool::Mat4 pm = worldMat(e);
    bool any = false;
    try {
    for (long long i = 0; i < n; ++i) {
      const tool::Entity s = w.create();
      Name nm; std::snprintf(nm.text, sizeof nm.text, "sphere"); w.add<Name>(s, nm);
      Transform tr;
      const float x = (ecs_detail::frand(sp->seed) - 0.5f) * sp->area, z = (ecs_detail::frand(sp->seed) - 0.5f) * sp->area;
      const float y = sp->height + ecs_detail::frand(sp->seed) * 4.f;   // cada esfera nasce em uma altura um pouco diferente
      const float sc = 0.3f + ecs_detail::frand(sp->seed) * 0.3f;
      // Posicao desejada no mundo -> local do ECScall. Antes so se subtraia a translacao: com o ECScall girado ou
      // escalado, a esfera nascia fora da area dele (por isso "as vezes"). Agora usa a inversa da matriz do pai.
      const float worldP[3] = {x, y, z};
      float localP[3];
      const float parentScale = worldToParentLocal(pm, worldP, localP);
      tr.pos[0] = localP[0]; tr.pos[1] = localP[1]; tr.pos[2] = localP[2];
      const float localSc = sc / parentScale;   // a escala do pai entra na escala da esfera
      tr.scale[0] = tr.scale[1] = tr.scale[2] = localSc;
      w.add<Transform>(s, tr);
      MeshRenderer mr; mr.shape = 1;
      // As esferas projetam sombra (como em qualquer objeto da cena): o teste mede o custo real, com sombras ligadas.
      // Para medir sem sombras, desmarque "Cast shadows" no MeshRenderer ou use a cena de --instances.
      // TOOL_MOVER_NOSHADOW (so medicao A/B do --gpu-motion): as esferas nao projetam sombra, nos dois caminhos, porque a cena
      // persistente ainda nao entra no passe de sombras. Sem a variavel nada muda.
      mr.castShadow = !devFlags().moverNoShadow;
      mr.color[0] = 0.3f + ecs_detail::frand(sp->seed) * 0.7f; mr.color[1] = 0.3f + ecs_detail::frand(sp->seed) * 0.7f; mr.color[2] = 0.3f + ecs_detail::frand(sp->seed) * 0.7f;
      mr.roughness = 0.4f;
      w.add<MeshRenderer>(s, mr);
      w.add<Parent>(s, Parent{e});
      if (sp->physics) {
        // "test ecsf": corpo Newtoon (esfera) que cai e colide.
        PhysicsComp ph; ph.collider = 2; ph.mass = 1.f;
        w.add<PhysicsComp>(s, ph);
        any = pushRuntimeBody(s) || any;
      } else {
        // "test ecs": sem fisica. A instancia oscila em torno do ponto de nascimento (MoverComp, tickMovers).
        MoverComp mv;
        mv.base[0] = tr.pos[0]; mv.base[1] = tr.pos[1]; mv.base[2] = tr.pos[2];
        mv.amp = 2.f + ecs_detail::frand(sp->seed) * 6.f;
        mv.freq = 0.2f + ecs_detail::frand(sp->seed) * 0.6f;
        mv.phase = ecs_detail::frand(sp->seed) * 6.2831853f;
        // --gpu-motion: o tempo do mover e (T - T_nascimento); guarda -T_nascimento em `t` (o compute soma o T uniforme). No caminho
        // de sempre `t` comeca em 0 e tickMovers o acumula, o que da o mesmo tempo relativo.
        if (gpuMotion) mv.t = -static_cast<float>(gpuMotionTime_);
        w.add<MoverComp>(s, mv);
      }
    }
    } catch (const std::bad_alloc&) {
      // Memoria acabou: para o teste aqui, mantendo o editor aberto (o Stop desfaz as esferas).
      sp->armed = false; sp->logged = true;
      tool::logWarn("ECS test: out of memory after " + std::to_string(sp->spawned) + " spheres. Stopped the test; press Stop to clear them.");
      continue;
    }
    if (any) play.built = true;   // Simulate prepara a BVH no proximo passo; nao reconstruir uma vez extra por quadro
    sp->spawned += n;
    if (sp->spawned >= sp->total && !sp->logged) {
      sp->logged = true; sp->armed = false;
      const double sec = ecs_detail::nowSec() - sp->startedAt;
      tool::logInfo("ECS test: " + std::to_string(sp->spawned) + " spheres in " + std::to_string(static_cast<int>(sec * 1000.0)) + " ms. Bodies: " +
                    std::to_string(play.ents.size()) + ". Watch the frame time in the Profiler.");
    }
  }
}

// Movimento do "test ecs" (sem fisica): avanca o tempo de cada MoverComp e recoloca o Transform sobre o caminho.
// Roda so no Play (o Stop restaura a cena e os componentes somem junto com as instancias).
inline void Editor::tickMovers(float dt) {
  if (!playing) return;
  // --gpu-motion com a cena persistente valendo: a posicao de cada mover e calculada no compute (motion_cull.hlsl) a partir do
  // tempo uniforme; a CPU so avanca esse tempo (O(1), nenhum acesso por objeto). Fora disso o caminho de sempre abaixo.
  if (gpuMotion) {
    gpuMotionTime_ += static_cast<double>(dt);
    if (gpuMotionLive_) return;
  }
  scene.world().parallelEach<MoverComp, Transform>([dt](tool::Entity, MoverComp& m, Transform& tr) {
    m.t += dt;
    const float a = m.t * m.freq + m.phase;   // fase do caminho
    tr.pos[0] = m.base[0] + m.amp * std::sin(a);
    tr.pos[1] = m.base[1] + 0.5f * m.amp * std::sin(2.f * a);
    tr.pos[2] = m.base[2] + m.amp * std::cos(a);
  }, 1024);
}

inline void Editor::startEcsTest(long long n, bool physics) {
  // Medido em 2026-11-18: ~7 KB de memoria por esfera (50 mil esferas = ~370 MB). Avisa antes de comecar.
  const double estimateMB = static_cast<double>(n) * 7.0 / 1024.0;
  if (estimateMB > 1024.0) tool::logWarn("test ECS: " + std::to_string(n) + " spheres need about " + std::to_string(static_cast<int>(estimateMB)) + " MB of RAM. If the editor closes, use a smaller N.");
  auto& w = scene.world();
  tool::Entity call = findByName("ECScall");
  if (!w.alive(call)) call = make("ECScall");
  if (w.has<SpawnerComp>(call)) w.remove<SpawnerComp>(call);
  SpawnerComp sp;
  sp.total = n;
  sp.physics = physics;
  sp.perFrame = static_cast<int>(std::max<long long>(1, (n + 239) / 240));   // ~4 s no total, a 60 fps
  sp.armed = true;
  sp.seed = 2463534242u ^ static_cast<uint32_t>(n);
  w.add<SpawnerComp>(call, sp);
  if (!playing) {
    startPlay();   // o teste roda no Play; o Stop desfaz as esferas
  } else {
    tool::logInfo("ECS test armed while playing.");
  }
  play.ents.reserve(play.ents.size() + static_cast<size_t>(n));
  play.tf.reserve(play.tf.size() + static_cast<size_t>(n));
  play.rb.reserve(play.rb.size() + static_cast<size_t>(n));
  play.col.reserve(play.col.size() + static_cast<size_t>(n));
  play.dead.reserve(play.dead.size() + static_cast<size_t>(n));
  play.culled.reserve(play.culled.size() + static_cast<size_t>(n));
  play.indexOf.reserve(play.indexOf.size() + static_cast<size_t>(n));
}

// --instances N (benchmark de render, sem fisica): N entidades planas (sem Parent) com Name, Transform e MeshRenderer,
// numa grade com jitter (~4 m), centrada na origem, com semente fixa. `shape`: 0 = cubo, 1 = esfera. Cria tudo de uma vez
// e devolve quantas foram criadas (menos que N se faltar memoria).
inline long long createInstanceScene(Editor& ed, long long n, int shape) {
  // ~0,7 KB por entidade (o MeshRenderer carrega dois caminhos de 160 bytes). Avisa antes de comecar.
  const double estimateMB = static_cast<double>(n) * 0.7 / 1024.0;
  if (estimateMB > 1024.0) tool::logWarn("--instances: " + std::to_string(n) + " entities need about " + std::to_string(static_cast<int>(estimateMB)) + " MB of RAM. If the editor closes, use a smaller N.");
  auto& w = ed.scene.world();
  const long long side = static_cast<long long>(std::ceil(std::sqrt(static_cast<double>(n))));
  const float spacing = 4.f, half = static_cast<float>(side - 1) * 0.5f;
  uint32_t seed = 2463534242u ^ static_cast<uint32_t>(n);
  long long made = 0;
  const double t0 = ecs_detail::nowSec();
  try {
    for (long long i = 0; i < n; ++i) {
      const tool::Entity e = w.create();
      Name nm; std::snprintf(nm.text, sizeof nm.text, "inst"); w.add<Name>(e, nm);
      Transform tr;
      const float sc = 0.5f + ecs_detail::frand(seed);   // 0,5 a 1,5
      const float jx = (ecs_detail::frand(seed) - 0.5f) * 2.f, jz = (ecs_detail::frand(seed) - 0.5f) * 2.f;
      tr.pos[0] = (static_cast<float>(i % side) - half) * spacing + jx;
      tr.pos[1] = 0.5f * sc;   // apoiado no chao (malha de 1 m centrada)
      tr.pos[2] = (static_cast<float>(i / side) - half) * spacing + jz;
      tr.rot[1] = ecs_detail::frand(seed) * 360.f;   // yaw em graus
      tr.scale[0] = tr.scale[1] = tr.scale[2] = sc;
      w.add<Transform>(e, tr);
      MeshRenderer mr; mr.shape = shape; mr.castShadow = false;
      mr.color[0] = 0.3f + ecs_detail::frand(seed) * 0.7f; mr.color[1] = 0.3f + ecs_detail::frand(seed) * 0.7f; mr.color[2] = 0.3f + ecs_detail::frand(seed) * 0.7f;
      mr.roughness = 0.5f;
      w.add<MeshRenderer>(e, mr);
      ++made;
    }
  } catch (const std::bad_alloc&) {
    tool::logWarn("--instances: out of memory after " + std::to_string(made) + " of " + std::to_string(n) + " entities.");
  }
  const double ms = (ecs_detail::nowSec() - t0) * 1000.0;
  tool::logInfo("--instances: " + std::to_string(made) + " entities (" + (shape == 1 ? "spheres" : "cubes") + ", grid " + std::to_string(side) + "x" + std::to_string(side) + ") created in " + std::to_string(static_cast<int>(ms)) + " ms.");
  std::printf("ECS bench: created %lld instances in %.0f ms\n", made, ms);
  return made;
}

// Camera fixa do benchmark de render. `k` escala a distancia com o lado da grade (1 = grade de ~100 mil, lado ~316).
// Com `orbit`, o olho gira em torno do centro 0,5 grau por QUADRO (reproduzivel, nao depende do relogio).
inline tool::Camera benchCamera(float k, int frameIndex, bool orbit) {
  tool::Camera c;
  const float ang = orbit ? static_cast<float>(frameIndex) * 0.5f * 3.14159265f / 180.f : 0.f;
  const float r = 120.f * k, h = 60.f * k;
  c.eye = {std::sin(ang) * r, h, -std::cos(ang) * r};
  c.target = {0.f, 0.f, 0.f};
  c.up = {0.f, 1.f, 0.f};
  c.nearZ = std::max(0.1f, 0.1f * k);
  c.farZ = std::max(100.f, 6.f * r);
  return c;
}

inline void Editor::cancelProgressiveTests() {
  terrainJob_.active = false;
  cloudsJob_.active = false;
  chunkJob_.active = false;
  crowdJob_.active = false;
}

inline void Editor::clearGrassTest() {
  if (emStore_ && !emGrass_.empty() && emGrassStoreUid_ == emStore_->uid()) {
    for (const auto h : emGrass_) emStore_->remove(h);
  }
  emGrass_.clear();
  grassData_.clear();
  emGrassStoreUid_ = 0;
}

// Sincroniza grassData_ -> emStore_ (Tier::CrowdMass 100% GPU). Sobrevive a rebuilds do emStore_ (assetsChanged / troca de API).
inline void Editor::syncGrassToEm() {
  if (grassData_.empty() || !emStore_) return;
  if (emGrassStoreUid_ != emStore_->uid()) {
    emGrass_.clear();
    emGrassStoreUid_ = emStore_->uid();
  }
  if (emGrass_.size() >= grassData_.size()) return;
  if (grassBladeMesh_.pos.empty()) grassBladeMesh_ = ecs_detail::buildGrassBladeMesh();
  tool::render::EmMaterialKey gk{};
  gk.doubleSided = true;
  const tool::render::EmMeshId mid = emStore_->registerMesh(grassBladeMesh_);
  const tool::render::EmMaterialId matId = emStore_->registerMaterial(gk);
  if (mid == tool::render::kEmNone) return;
  const std::size_t startIdx = emGrass_.size();
  emStore_->reserve(emStore_->size() + (grassData_.size() - startIdx));
  emGrass_.reserve(grassData_.size());
  tool::Material gmat{}; gmat.roughness = 0.82f; gmat.metallic = 0.f; gmat.doubleSided = true;
  for (std::size_t i = startIdx; i < grassData_.size(); ++i) {
    const GrassBladeInstance& g = grassData_[i];
    const float cy = std::cos(g.yaw), sy = std::sin(g.yaw);
    tool::render::EntityManager::ProxyDesc pd;
    pd.mesh = mid; pd.material = matId;
    pd.world = tool::Mat4::identity();
    pd.world.m[0][0] =  cy * g.scale; pd.world.m[0][2] = -sy * g.scale;
    pd.world.m[1][1] =  g.scale;
    pd.world.m[2][0] =  sy * g.scale; pd.world.m[2][2] =  cy * g.scale;
    pd.world.m[3][0] =  g.x; pd.world.m[3][1] = g.y; pd.world.m[3][2] = g.z;
    gmat.albedo = {g.r, g.g, g.b};
    pd.params = tool::render::makeProxyParams(gmat);
    pd.flags = tool::render::kProxyVisible | tool::render::kProxyStatic;
    pd.owner = 0x6AA5000000000000ull | static_cast<std::uint64_t>(i);
    const auto h = emStore_->add(pd);
    if (emStore_->alive(h)) emGrass_.push_back(h);
  }
}

inline void Editor::startChunkTest(long long n) {
  n = std::clamp<long long>(n, 1, 1000000);
  if (!playing) startPlay();   // Stop restaura a cena automaticamente, igual test ecs / test ecsf

  static std::uint32_t runCounter = 0;
  const std::uint64_t ticks = static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
  const std::uint32_t seed = static_cast<std::uint32_t>(ticks ^ (ticks >> 32)) ^ (++runCounter * 2654435761u) ^ static_cast<std::uint32_t>(n * 2246822519u);
  const float estRadius = std::clamp(std::sqrt(static_cast<float>(n) / 5.f) * 0.65f, 12.f, 240.f);
  const int maxH = std::clamp(static_cast<int>(estRadius * 0.45f), 8, 28);

  chunkJob_ = ChunkJob{};
  chunkJob_.active = true;
  chunkJob_.targetBlocks = n;
  chunkJob_.maxChunks = 256;
  chunkJob_.maxCy = (maxH >= kChunkSize) ? 1 : 0;
  chunkJob_.mp = makeRandomMountainParams(seed, estRadius, maxH);
  chunkJob_.startedAt = ecs_detail::nowSec();
  chunkJob_.coords.reserve(625);
  chunkJob_.coords.push_back({0, 0});
  for (int r = 1; r <= 12; ++r) {
    for (int cx = -r; cx <= r; ++cx) { chunkJob_.coords.push_back({cx, -r}); chunkJob_.coords.push_back({cx, r}); }
    for (int cz = -r + 1; cz <= r - 1; ++cz) { chunkJob_.coords.push_back({-r, cz}); chunkJob_.coords.push_back({r, cz}); }
  }
  chunkJob_.perFrame = 4;
  tool::logInfo("test chunk: generating up to " + std::to_string(n) + " blocks progressively (" +
                std::to_string(chunkJob_.perFrame) + " columns/frame)...");
}

// Tier::CrowdMass (Plano Diretor Parte 3.4): registra N proxies direto no EntityManager GPU-Driven,
// com 0 entidades ECS, 0 loop de CPU por quadro e 100% culling/LOD na GPU (EmCullCS + MultiDrawIndirect).
inline void Editor::clearCrowdTest() {
  crowdJob_.active = false;
  if (emStore_ && !emCrowd_.empty()) {
    for (const auto h : emCrowd_) emStore_->remove(h);
  }
  emCrowd_.clear();
}

inline void Editor::startCrowdTest(long long n) {
  clearCrowdTest();
  if (n <= 0) { tool::logInfo("test crowd: cleared."); return; }
  if (!emStore_) emSyncScene();
  if (!emStore_) emStore_ = std::make_unique<tool::render::EntityManager>();
  const std::size_t count = static_cast<std::size_t>(n);
  emStore_->reserve(emStore_->size() + count);
  emCrowd_.reserve(count);

  crowdJob_ = CrowdJob{};
  crowdJob_.active = true;
  crowdJob_.total = count;
  crowdJob_.spawned = 0;
  crowdJob_.perFrame = std::max<std::size_t>(2048, (count + 44u) / 45u);
  crowdJob_.span = std::max(30.f, std::sqrt(static_cast<float>(n)) * 1.15f);
  crowdJob_.seed = 0x51C0FFEEu;
  crowdJob_.startedAt = ecs_detail::nowSec();
  crowdJob_.meshId = emStore_->registerMesh(sphere);
  crowdJob_.matId = emStore_->registerMaterial(tool::render::EmMaterialKey{});
  tool::logInfo("test crowd: spawning " + std::to_string(count) + " Tier::CrowdMass GPU proxies progressively (" +
                std::to_string(crowdJob_.perFrame) + "/frame)...");
}

// test terrain: <planes>:<triangles> e test terrain2: <planes>:<triangles>:<grassPerTile>
// Gera N planes ECS filhos de ECScall progressivamente (sem travar o editor), com montanhas naturais largas sem emendas
// e (em terrain2) grama em losango de 4 pontas via Tier::CrowdMass 100% GPU no EntityManager.
inline void Editor::startTerrain2Test(long long planes, long long totalTris, long long grassPerTile) {
  planes = std::clamp<long long>(planes, 1, 4096);
  totalTris = std::clamp<long long>(totalTris, 2, 4000000);
  grassPerTile = std::clamp<long long>(grassPerTile, 0, 100000);
  if (grassPerTile > 0 && planes * grassPerTile > 1000000) {
    grassPerTile = std::max<long long>(1, 1000000 / planes);
    tool::logWarn("test terrain2: total grass capped at 1,000,000 (" + std::to_string(grassPerTile) + " per tile).");
  }
  if (!scene.world().alive(findByName("ECScall"))) make("ECScall");
  if (!playing) startPlay();
  auto& w = scene.world();
  tool::Entity call = findByName("ECScall");
  if (!w.alive(call)) call = make("ECScall");
  if (auto* ct = w.get<Transform>(call)) { ct->pos[0] = ct->pos[1] = ct->pos[2] = 0.f; }

  // Limpa tiles antigos e grama anterior antes de iniciar a geracao progressiva.
  terrainJob_.active = false;
  clearGrassTest();
  std::vector<tool::Entity> oldTiles;
  w.eachRead<Name>([&](tool::Entity e, const Name& nm) {
    if (std::strncmp(nm.text, "TerrainTile_", 12) == 0) oldTiles.push_back(e);
  });
  for (tool::Entity e : oldTiles) if (w.alive(e)) destroy(e);

  static std::uint32_t terrainRunSeq = 0u;
  const std::uint32_t seed = static_cast<std::uint32_t>(
      std::chrono::steady_clock::now().time_since_epoch().count() & 0xFFFFFFFFull) ^ (++terrainRunSeq * 2654435761u);

  // Para terrenos grandes (>16 planes), agrupa blocos 4x4 em setores unicos: corta draw calls em ~16x (ex.: 1000 planes -> ~64 setores)
  // mantendo a mesma area total, mesma contagem de triangulos e mesma quantidade total de grama!
  const int pack = (planes > 16) ? 4 : 1;
  const long long rawCols = std::max<long long>(1, static_cast<long long>(std::ceil(std::sqrt(static_cast<double>(planes)))));
  const long long rawRows = (planes + rawCols - 1) / rawCols;
  const int cols = std::max(1, static_cast<int>((rawCols + pack - 1) / pack));
  const int rows = std::max(1, static_cast<int>((rawRows + pack - 1) / pack));
  const std::size_t sectorCount = (pack == 1) ? static_cast<std::size_t>(planes)
                                              : static_cast<std::size_t>(cols) * static_cast<std::size_t>(rows);
  const double trisPerSector = std::max(2.0, static_cast<double>(totalTris) / static_cast<double>(sectorCount));
  const int sub = std::clamp(static_cast<int>(std::llround(std::sqrt(trisPerSector * 0.5))), 1, 128);
  const float tileSize = 24.f * static_cast<float>(pack);
  const long long totalGrassWanted = grassPerTile * planes;
  const long long grassPerSector = (grassPerTile > 0) ? std::max<long long>(1, totalGrassWanted / static_cast<long long>(sectorCount)) : 0;

  terrainJob_ = TerrainJob{};
  terrainJob_.active = true;
  terrainJob_.cols = cols;
  terrainJob_.rows = rows;
  terrainJob_.sub = sub;
  terrainJob_.total = sectorCount;
  terrainJob_.next = 0;
  terrainJob_.perFrame = std::clamp<std::size_t>((sectorCount + 59u) / 60u, 1u, 3u);   // suave sem stutter (~2ms/quadro)
  terrainJob_.grassPerTile = grassPerSector;
  terrainJob_.tileSize = tileSize;
  terrainJob_.gridOriginX = -0.5f * static_cast<float>(cols) * tileSize;
  terrainJob_.gridOriginZ = -0.5f * static_cast<float>(rows) * tileSize;
  terrainJob_.seed = seed;
  terrainJob_.grassSeed = seed ^ 0x6AA55123u;
  terrainJob_.startedAt = ecs_detail::nowSec();

  if (grassPerSector > 0) {
    if (grassBladeMesh_.pos.empty()) grassBladeMesh_ = ecs_detail::buildGrassBladeMesh();
    grassData_.reserve(static_cast<std::size_t>(sectorCount) * static_cast<std::size_t>(grassPerSector));
  }
  tool::logInfo(std::string(grassPerSector > 0 ? "test terrain2: " : "test terrain: ") + std::to_string(sectorCount) +
                " batched mountain sectors (from " + std::to_string(planes) + " planes, " +
                std::to_string(sub) + "x" + std::to_string(sub) + " grid/sector" +
                (grassPerSector > 0 ? (", " + std::to_string(grassPerSector * static_cast<long long>(sectorCount)) + " GPU grass total") : "") +
                ") spawning smoothly...");
}

inline void Editor::startTerrainTest(long long planes, long long totalTris) {
  startTerrain2Test(planes, totalTris, 0);
}

// test clouds: <N> — gera N nuvens volumetricas no ceu progressivamente usando o preset "clouds", filhas de ECScall.
inline void Editor::startCloudsTest(long long count) {
  count = std::clamp<long long>(count, 1, 5000);
  if (!scene.world().alive(findByName("ECScall"))) make("ECScall");
  if (!playing) startPlay();
  auto& w = scene.world();
  if (!w.alive(findByName("ECScall"))) make("ECScall");

  cloudsJob_.active = false;
  std::vector<tool::Entity> oldClouds;
  w.eachRead<Name>([&](tool::Entity e, const Name& nm) {
    if (std::strncmp(nm.text, "Cloud_", 6) == 0) oldClouds.push_back(e);
  });
  for (tool::Entity e : oldClouds) if (w.alive(e)) destroy(e);

  const auto baseOpt = tool::particles::effectFromText(tool::particles::kPresetClouds);
  if (!baseOpt) { tool::logWarn("test clouds: preset 'clouds' unavailable."); return; }

  static std::uint32_t cloudRunSeq = 0u;
  cloudsJob_ = CloudsJob{};
  cloudsJob_.active = true;
  cloudsJob_.total = count;
  cloudsJob_.spawned = 0;
  cloudsJob_.perFrame = std::max<long long>(1, (count + 44) / 45);
  cloudsJob_.skySpan = std::max(55.f, std::sqrt(static_cast<float>(count)) * 5.5f);
  cloudsJob_.seed = 0xC10D5001u ^ (++cloudRunSeq * 2654435761u);
  cloudsJob_.startedAt = ecs_detail::nowSec();
  cloudsJob_.baseFx = *baseOpt;
  tool::logInfo("test clouds: spawning " + std::to_string(count) + " volumetric clouds progressively (" +
                std::to_string(cloudsJob_.perFrame) + "/frame)...");
}

// Avanca todos os testes progressivos ativos (1 fatia por quadro para manter o editor fluido).
inline void Editor::tickProgressiveTests() {
  // 1) test crowd (Tier::CrowdMass — roda mesmo fora do Play)
  if (crowdJob_.active) {
    if (!emStore_) { crowdJob_.active = false; }
    else {
      const std::size_t batch = std::min(crowdJob_.perFrame, crowdJob_.total - crowdJob_.spawned);
      tool::Material mat{}; mat.roughness = 0.45f; mat.metallic = 0.05f;
      try {
        for (std::size_t i = 0; i < batch; ++i) {
          const std::size_t idx = crowdJob_.spawned + i;
          tool::render::EntityManager::ProxyDesc pd;
          pd.mesh = crowdJob_.meshId; pd.material = crowdJob_.matId;
          const float x = (ecs_detail::frand(crowdJob_.seed) - 0.5f) * crowdJob_.span;
          const float y = 1.f + ecs_detail::frand(crowdJob_.seed) * 18.f;
          const float z = (ecs_detail::frand(crowdJob_.seed) - 0.5f) * crowdJob_.span;
          const float sc = 0.28f + ecs_detail::frand(crowdJob_.seed) * 0.32f;
          pd.world = tool::Mat4::identity();
          pd.world.m[0][0] = pd.world.m[1][1] = pd.world.m[2][2] = sc;
          pd.world.m[3][0] = x; pd.world.m[3][1] = y; pd.world.m[3][2] = z;
          mat.albedo = {0.25f + ecs_detail::frand(crowdJob_.seed) * 0.75f,
                        0.25f + ecs_detail::frand(crowdJob_.seed) * 0.75f,
                        0.25f + ecs_detail::frand(crowdJob_.seed) * 0.75f};
          pd.params = tool::render::makeProxyParams(mat);
          pd.flags = tool::render::kProxyVisible | tool::render::kProxyStatic;
          pd.owner = 0xC00D000000000000ull | static_cast<std::uint64_t>(idx);
          const auto h = emStore_->add(pd);
          if (emStore_->alive(h)) emCrowd_.push_back(h);
        }
        crowdJob_.spawned += batch;
      } catch (const std::bad_alloc&) {
        crowdJob_.active = false;
        tool::logWarn("test crowd: out of memory after " + std::to_string(emCrowd_.size()) + " GPU proxies.");
      }
      if (crowdJob_.active && crowdJob_.spawned >= crowdJob_.total) {
        crowdJob_.active = false;
        const double ms = (ecs_detail::nowSec() - crowdJob_.startedAt) * 1000.0;
        tool::logInfo("test crowd: " + std::to_string(emCrowd_.size()) +
                      " Tier::CrowdMass proxies directly in EntityManager (0 ECS entities, 0 CPU/frame) in " +
                      std::to_string(static_cast<int>(ms)) + " ms. Use 'test crowd: 0' to clear.");
      }
    }
  }

  if (!playing) return;
  auto& w = scene.world();

  // 2) test terrain / test terrain2 (setores paralelos + grama 4 pontas 100% GPU, com orcamento de tempo <= 2.5 ms/quadro)
  if (terrainJob_.active) {
    const double frameT0 = ecs_detail::nowSec();
    tool::Entity call = findByName("ECScall");
    if (!w.alive(call)) call = make("ECScall");
    const std::size_t maxBatch = std::min(terrainJob_.perFrame, terrainJob_.total - terrainJob_.next);
    std::size_t built = 0;
    while (built < maxBatch) {
      const std::size_t k = terrainJob_.next + built;
      const int gx = static_cast<int>(k) % terrainJob_.cols;
      const int gz = static_cast<int>(k) / terrainJob_.cols;
      const float ox = terrainJob_.gridOriginX + static_cast<float>(gx) * terrainJob_.tileSize;
      const float oz = terrainJob_.gridOriginZ + static_cast<float>(gz) * terrainJob_.tileSize;
      tool::Mesh mesh = ecs_detail::buildTerrainTileMesh(ox, oz, terrainJob_.tileSize, terrainJob_.sub, terrainJob_.seed);
      terrainJob_.actualTris += mesh.idx.size() / 3u;
      terrainJob_.actualVerts += mesh.pos.size();
      const std::string key = "__terrain/tile_" + std::to_string(k);
      lib.registerProceduralMesh(key, std::move(mesh), {0.28f, 0.36f, 0.24f});

      const tool::Entity tile = w.create();
      Name nm; std::snprintf(nm.text, sizeof nm.text, "TerrainTile_%zu", k);
      w.add<Name>(tile, nm);
      Transform tr; tr.pos[0] = ox; tr.pos[1] = 0.f; tr.pos[2] = oz;
      w.add<Transform>(tile, tr);
      MeshRenderer mr;
      mr.shape = 3; mr.node = -1;
      mr.setModelPath(key);
      mr.color[0] = 0.28f; mr.color[1] = 0.36f; mr.color[2] = 0.24f;
      mr.roughness = 0.88f; mr.metallic = 0.f; mr.castShadow = true;
      w.add<MeshRenderer>(tile, mr);
      setParent(tile, call, false);

      // Grama (test terrain2): losango de 4 pontas persistido em grassData_ -> syncGrassToEm() (100% GPU, sobrevive a rebuilds do EM).
      if (terrainJob_.grassPerTile > 0) {
        try {
          for (long long gi = 0; gi < terrainJob_.grassPerTile; ++gi) {
            const float wx = ox + ecs_detail::frand(terrainJob_.grassSeed) * terrainJob_.tileSize;
            const float wz = oz + ecs_detail::frand(terrainJob_.grassSeed) * terrainJob_.tileSize;
            const float wy = ecs_detail::terrainHeight(wx, wz, terrainJob_.seed) - 0.04f;
            const float yawRad = ecs_detail::frand(terrainJob_.grassSeed) * 6.2831853f;
            const float sc = 0.80f + ecs_detail::frand(terrainJob_.grassSeed) * 0.85f;
            const float tint = ecs_detail::frand(terrainJob_.grassSeed);
            const float altBlend = std::clamp((wy - 22.f) * 0.018f, 0.f, 0.40f);
            grassData_.push_back({wx, wy, wz, yawRad, sc,
                                  0.20f + tint * 0.16f + altBlend * 0.22f,
                                  0.56f + tint * 0.26f - altBlend * 0.10f,
                                  0.12f + tint * 0.08f});
            ++terrainJob_.grassSpawned;
          }
        } catch (const std::bad_alloc&) {
          tool::logWarn("test terrain2: out of memory after " + std::to_string(terrainJob_.grassSpawned) + " grass blades.");
          terrainJob_.grassPerTile = 0;
        }
      }
      ++built;
      if (ecs_detail::nowSec() - frameT0 >= 0.0025) break;   // cede o quadro se passar de 2.5 ms (zero stutter)
    }
    syncGrassToEm();
    terrainJob_.next += built;
    if (terrainJob_.next >= terrainJob_.total) {
      terrainJob_.active = false;
      const double ms = (ecs_detail::nowSec() - terrainJob_.startedAt) * 1000.0;
      tool::logInfo(std::string(terrainJob_.grassSpawned > 0 ? "test terrain2: " : "test terrain: ") +
                    std::to_string(terrainJob_.total) + " seamless ECS planes (" +
                    std::to_string(terrainJob_.sub) + "x" + std::to_string(terrainJob_.sub) + " grid/tile, " +
                    std::to_string(terrainJob_.actualTris) + " triangles, " + std::to_string(terrainJob_.actualVerts) +
                    " verts" + (terrainJob_.grassSpawned > 0 ? (", " + std::to_string(terrainJob_.grassSpawned) + " GPU grass blades") : "") +
                    ", seed=" + std::to_string(terrainJob_.seed) + ") under ECScall in " +
                    std::to_string(static_cast<int>(ms)) + " ms.");
    }
  }

  // 3) test clouds
  if (cloudsJob_.active) {
    tool::Entity call = findByName("ECScall");
    if (!w.alive(call)) call = make("ECScall");
    const long long batch = std::min(cloudsJob_.perFrame, cloudsJob_.total - cloudsJob_.spawned);
    for (long long j = 0; j < batch; ++j) {
      const long long i = cloudsJob_.spawned + j;
      const tool::Entity ce = w.create();
      Name nm; std::snprintf(nm.text, sizeof nm.text, "Cloud_%lld", i);
      w.add<Name>(ce, nm);
      Transform tr;
      tr.pos[0] = (ecs_detail::frand(cloudsJob_.seed) - 0.5f) * cloudsJob_.skySpan;
      tr.pos[1] = 14.f + ecs_detail::frand(cloudsJob_.seed) * 18.f;
      tr.pos[2] = (ecs_detail::frand(cloudsJob_.seed) - 0.5f) * cloudsJob_.skySpan;
      w.add<Transform>(ce, tr);
      const float scale = 1.4f + ecs_detail::frand(cloudsJob_.seed) * 2.2f;
      ParticleFxComp pc;
      pc.fx = cloudsJob_.baseFx;
      pc.fx.emitter.seed = static_cast<tool::u32>(100 + i * 17);
      pc.fx.emitter.boxHalf[0] *= scale;
      pc.fx.emitter.boxHalf[1] *= (0.8f + scale * 0.35f);
      pc.fx.emitter.boxHalf[2] *= scale;
      pc.fx.init.sizeMin *= scale;
      pc.fx.init.sizeMax *= scale;
      pc.maxParticles = std::clamp(static_cast<int>(std::lround(6.f + scale * 3.f)), 6, 16);
      pc.playing = true;
      pc.cmd = 4;
      ser::copyStr(pc.file, sizeof pc.file, "Effects/clouds.json");
      cloudsJob_.totalBudget += static_cast<std::size_t>(pc.maxParticles);
      w.add<ParticleFxComp>(ce, pc);
      setParent(ce, call, false);
    }
    cloudsJob_.spawned += batch;
    if (cloudsJob_.spawned >= cloudsJob_.total) {
      cloudsJob_.active = false;
      const double ms = (ecs_detail::nowSec() - cloudsJob_.startedAt) * 1000.0;
      tool::logInfo("test clouds: " + std::to_string(cloudsJob_.total) + " volumetric particle clouds under ECScall (preset 'clouds', budget " +
                    std::to_string(cloudsJob_.totalBudget) + " puffs, sky span " + std::to_string(static_cast<int>(cloudsJob_.skySpan)) +
                    "m) in " + std::to_string(static_cast<int>(ms)) + " ms.");
    }
  }

  // 4) test chunk
  if (chunkJob_.active) {
    const std::size_t endIdx = std::min(chunkJob_.coords.size(), chunkJob_.nextCoord + chunkJob_.perFrame);
    bool addedAny = false;
    try {
      for (; chunkJob_.nextCoord < endIdx && chunkJob_.spawnedBlocks < chunkJob_.targetBlocks && chunkJob_.chunksCreated < chunkJob_.maxChunks; ++chunkJob_.nextCoord) {
        const int cx = chunkJob_.coords[chunkJob_.nextCoord].first;
        const int cz = chunkJob_.coords[chunkJob_.nextCoord].second;
        for (int cy = 0; cy <= chunkJob_.maxCy && chunkJob_.chunksCreated < chunkJob_.maxChunks; ++cy) {
          VoxelChunk vc;
          const unsigned solid = fillMountainTerrain(vc, cx, cy, cz, chunkJob_.mp, &chunkJob_.maxPeakSeen);
          if (solid == 0) continue;
          const tool::Entity e = make("Chunk");
          const float span = vc.cell * kChunkSize;
          Transform* t = w.get<Transform>(e);
          t->pos[0] = static_cast<float>(cx) * span;
          t->pos[1] = static_cast<float>(cy) * span;
          t->pos[2] = static_cast<float>(cz) * span;
          w.add<VoxelChunk>(e, vc);
          if (sceneInfo.physics.enabled) pushVoxelChunkPhysics(e, vc, *t);
          chunkJob_.spawnedBlocks += solid;
          ++chunkJob_.chunksCreated;
          addedAny = true;
        }
      }
    } catch (const std::bad_alloc&) {
      chunkJob_.active = false;
      tool::logWarn("test chunk: out of memory after " + std::to_string(chunkJob_.chunksCreated) + " chunks.");
    }
    if (addedAny) {
      play.dead.resize(play.ents.size(), 0);
      play.culled.resize(play.ents.size(), 0);
      play.wasSleeping.resize(play.ents.size(), 0);
      if (sceneInfo.physics.enabled && !play.ents.empty()) { play.world.Rebuild(play.tf, play.rb, play.col); play.built = true; }
    }
    if (chunkJob_.active && (chunkJob_.nextCoord >= chunkJob_.coords.size() || chunkJob_.spawnedBlocks >= chunkJob_.targetBlocks || chunkJob_.chunksCreated >= chunkJob_.maxChunks)) {
      chunkJob_.active = false;
      const double ms = (ecs_detail::nowSec() - chunkJob_.startedAt) * 1000.0;
      tool::logInfo("test chunk: " + std::to_string(chunkJob_.chunksCreated) + " VoxelChunks (" + std::to_string(chunkJob_.spawnedBlocks) +
                    " blocks, Greedy Meshing + EntityManager GPU/LOD + merged static physics, max peak " +
                    std::to_string(chunkJob_.maxPeakSeen) + "m) around (0,0,0) in " + std::to_string(static_cast<int>(ms)) + " ms.");
    }
  }
}

inline void Editor::flushProgressiveTests() {
  int guard = 0;
  while ((terrainJob_.active || cloudsJob_.active || chunkJob_.active || crowdJob_.active) && guard++ < 4096) {
    tickProgressiveTests();
  }
}

// Comandos digitados no Console. Mantenha simples: cada comando e uma linha.
inline void runConsoleCommand(Editor& ed, const std::string& raw) {
  std::string c;
  for (char ch : raw) c.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
  while (!c.empty() && std::isspace(static_cast<unsigned char>(c.back()))) c.pop_back();
  size_t lead = 0; while (lead < c.size() && std::isspace(static_cast<unsigned char>(c[lead]))) ++lead;
  c = c.substr(lead);
  if (c.empty()) return;
  tool::logInfo("> " + raw);
  if (c == "help") {
    tool::logInfo("test ecs: N         -> N instancias SEM fisica, oscilando pelo espaco (filhas de ECScall; padrao 10000, maximo 1000000)");
    tool::logInfo("test ecsf: N        -> N esferas COM fisica, caindo e colidindo (filhas de ECScall; padrao 10000, maximo 1000000)");
    tool::logInfo("test chunk: N       -> N blocos ECS estaticos com fisica e montanhas aleatorias ao redor de (0,0,0) (padrao 2000, maximo 1000000)");
    tool::logInfo("test terrain: N:T   -> N planes ECS conectados sem emendas sob ECScall divididos em ~T triangulos com montanhas naturais (ex: test terrain: 16:16000)");
    tool::logInfo("test terrain2:N:T:G -> mesmo terreno + G gramas (losango 4 pontas) por tile via Tier::CrowdMass 100% GPU (ex: test terrain2: 16:16000:500)");
    tool::logInfo("test clouds: N      -> N nuvens volumetricas no ceu usando particulas (preset 'clouds') sob ECScall (ex: test clouds: 400)");
    tool::logInfo("test crowd: N       -> N proxies Tier::CrowdMass 100% GPU no EntityManager (0 entidades ECS, 0 CPU/quadro; 0 = limpar; maximo 1000000)");
    tool::logInfo("preset: N           -> troca o preset grafico da cena (0 Ultra Low, 1 Low, 2 Standard, 3 High, 4 Ultra, 5 Ultimate)");
    tool::logInfo("clear               -> limpa o Console");
    tool::logInfo("scripts             -> verifica os scripts de todos os objetos da cena (erros e avisos com linha)");
    return;
  }
  if (c == "clear") { ed.console.clear(); ++ed.consoleSerial; return; }
  if (c == "scripts") { ed.checkAllScripts(); return; }
  // "preset: N": troca o preset grafico da cena aberta (0 Ultra Low .. 5 Ultimate), igual ao menu Preset. Serve para testes visuais.
  if (c.rfind("preset", 0) == 0) {
    size_t i = 6;
    while (i < c.size() && (std::isspace(static_cast<unsigned char>(c[i])) || c[i] == ':' || c[i] == '=')) ++i;
    if (i >= c.size() || !std::isdigit(static_cast<unsigned char>(c[i]))) {
      tool::logWarn("preset: use a number from 0 to " + std::to_string(::editor::kGraphicsPresetCount - 1) + " (0 Ultra Low, 1 Low, 2 Standard, 3 High, 4 Ultra, 5 Ultimate)");
      return;
    }
    long long n = 0;
    for (; i < c.size() && std::isdigit(static_cast<unsigned char>(c[i])); ++i) n = std::min<long long>(n * 10 + (c[i] - '0'), 1000);
    if (n >= ::editor::kGraphicsPresetCount) {
      tool::logWarn("preset: " + std::to_string(n) + " does not exist; the range is 0 to " + std::to_string(::editor::kGraphicsPresetCount - 1) + ".");
      return;
    }
    ed.graphicsPreset = static_cast<int>(n);
    ::editor::applyGraphicsPreset(ed.graphicsPreset, ed.sceneInfo.render, ed.renderScale, ed.renderScaleSet, ed.aaMode);
    ed.settingsDirty = true;
    ed.requestFrame();
    static const char* const kNames[] = {"Ultra Low", "Low", "Standard", "High", "Ultra", "Ultimate"};
    tool::logInfo("preset: " + std::to_string(n) + " (" + kNames[n] + ")");
    return;
  }
  if (c.rfind("test terrain2", 0) == 0) {
    size_t i = 13;
    auto skipSep = [&]() { while (i < c.size() && (std::isspace(static_cast<unsigned char>(c[i])) || c[i] == ':' || c[i] == ',' || c[i] == 'x')) ++i; };
    auto readNum = [&](long long defVal) -> long long {
      skipSep();
      if (i >= c.size() || !std::isdigit(static_cast<unsigned char>(c[i]))) return defVal;
      long long v = 0;
      for (; i < c.size() && std::isdigit(static_cast<unsigned char>(c[i])); ++i) v = std::min<long long>(v * 10 + (c[i] - '0'), 10000000);
      return v;
    };
    const long long planes = readNum(16);
    const long long tris = readNum(16000);
    const long long grass = readNum(500);
    ed.startTerrain2Test(planes, tris, grass);
    return;
  }
  if (c.rfind("test terrain", 0) == 0) {
    size_t i = 12;
    auto skipSep = [&]() { while (i < c.size() && (std::isspace(static_cast<unsigned char>(c[i])) || c[i] == ':' || c[i] == ',' || c[i] == 'x')) ++i; };
    auto readNum = [&](long long defVal) -> long long {
      skipSep();
      if (i >= c.size() || !std::isdigit(static_cast<unsigned char>(c[i]))) return defVal;
      long long v = 0;
      for (; i < c.size() && std::isdigit(static_cast<unsigned char>(c[i])); ++i) v = std::min<long long>(v * 10 + (c[i] - '0'), 10000000);
      return v;
    };
    const long long planes = readNum(16);
    const long long tris = readNum(4000);
    ed.startTerrainTest(planes, tris);
    return;
  }
  if (c.rfind("test clouds", 0) == 0) {
    size_t i = 11;
    while (i < c.size() && (std::isspace(static_cast<unsigned char>(c[i])) || c[i] == ':')) ++i;
    long long n = 400;
    if (i < c.size()) {
      if (!std::isdigit(static_cast<unsigned char>(c[i]))) { tool::logWarn("test clouds: use a number, e.g. 'test clouds: 400'"); return; }
      n = 0; for (; i < c.size() && std::isdigit(static_cast<unsigned char>(c[i])); ++i) n = std::min<long long>(n * 10 + (c[i] - '0'), 20000);
    }
    if (n < 1) n = 1;
    if (n > 5000) { tool::logWarn("test clouds: maximum is 5000; using 5000."); n = 5000; }
    ed.startCloudsTest(n);
    return;
  }
  if (c.rfind("test crowd", 0) == 0) {
    size_t i = 10;
    while (i < c.size() && (std::isspace(static_cast<unsigned char>(c[i])) || c[i] == ':')) ++i;
    long long n = 100000;
    if (i < c.size()) {
      if (!std::isdigit(static_cast<unsigned char>(c[i]))) { tool::logWarn("test crowd: use a number, e.g. 'test crowd: 100000' or 'test crowd: 0'"); return; }
      n = 0; for (; i < c.size() && std::isdigit(static_cast<unsigned char>(c[i])); ++i) n = std::min<long long>(n * 10 + (c[i] - '0'), 2000000);
    }
    if (n > 1000000) { tool::logWarn("test crowd: maximum is 1000000; using 1000000."); n = 1000000; }
    ed.startCrowdTest(n);
    return;
  }
  if (c.rfind("test chunk", 0) == 0) {
    size_t i = 10;
    while (i < c.size() && (std::isspace(static_cast<unsigned char>(c[i])) || c[i] == ':')) ++i;
    long long n = 2000;
    if (i < c.size()) {
      if (!std::isdigit(static_cast<unsigned char>(c[i]))) { tool::logWarn("test chunk: use a number, e.g. 'test chunk: 2000'"); return; }
      n = 0; for (; i < c.size() && std::isdigit(static_cast<unsigned char>(c[i])); ++i) n = std::min<long long>(n * 10 + (c[i] - '0'), 2000000);
    }
    if (n < 1) n = 1;
    if (n > 1000000) { tool::logWarn("test chunk: maximum is 1000000; using 1000000."); n = 1000000; }
    ed.startChunkTest(n);
    return;
  }
  // "test ecsf: N" = com fisica (esferas caindo); "test ecs: N" = sem fisica (instancias movendo no espaco).
  const bool withPhysics = c.rfind("test ecsf", 0) == 0;
  if (withPhysics || c.rfind("test ecs", 0) == 0) {
    size_t i = withPhysics ? 9 : 8;
    const std::string label = withPhysics ? "test ecsf" : "test ecs";
    while (i < c.size() && (std::isspace(static_cast<unsigned char>(c[i])) || c[i] == ':')) ++i;
    long long n = 10000;
    if (i < c.size()) {
      if (!std::isdigit(static_cast<unsigned char>(c[i]))) { tool::logWarn(label + ": use a number, e.g. '" + label + ": 10000'"); return; }
      n = 0; for (; i < c.size() && std::isdigit(static_cast<unsigned char>(c[i])); ++i) n = std::min<long long>(n * 10 + (c[i] - '0'), 2000000);
    }
    if (n < 1) n = 1;
    if (n > 1000000) { tool::logWarn(label + ": maximum is 1000000; using 1000000."); n = 1000000; }
    ed.startEcsTest(n, withPhysics);
    return;
  }
  tool::logWarn("Unknown command: '" + raw + "'. Type 'help'.");
}

} // namespace editor
