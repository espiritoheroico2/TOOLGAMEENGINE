// ecs_test.hpp - Teste de eficiencia do ECS pelo Console: "test ECS: N".
//
// O comando cria (ou reaproveita) o objeto "ECScall" e arma o SpawnerComp dele. Durante o Play, o sistema cria as
// esferas aos poucos (perFrame por quadro, ~4 s no total), no ceu, como FILHAS do ECScall. Cada esfera tem
// Transform, MeshRenderer, PhysicsComp (Newtoon, colisor de esfera) e Parent. O Stop desfaz tudo (snapshot).
// Use "test ECS: 100000" para mais; o limite e 1.000.000 de esferas (a memoria cresce ~1 KB por esfera).
#pragma once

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
inline float terrainHeight(float wx, float wz, std::uint32_t seed) {
  // 4 oitavas fBM + picos alpinos altos (ridged) + vales profundos (-8m a +68m), padrao aleatorio por seed.
  const float ox = static_cast<float>(seed & 1023u) * 1.37f;
  const float oz = static_cast<float>((seed >> 10) & 1023u) * 1.73f;
  const float n0 = valueNoise2D((wx + ox) * 0.015f, (wz + oz) * 0.015f, seed);
  const float n1 = valueNoise2D((wx + ox) * 0.036f + 17.3f, (wz + oz) * 0.036f - 9.1f, seed ^ 0x9E3779B9u);
  const float n2 = valueNoise2D((wx + ox) * 0.082f - 5.7f,  (wz + oz) * 0.082f + 23.4f, seed ^ 0x85EBCA6Bu);
  const float n3 = valueNoise2D((wx + ox) * 0.19f  + 31.2f, (wz + oz) * 0.19f  + 11.8f, seed ^ 0xC2B2AE35u);
  const float ridge0 = 1.f - std::fabs(n0 * 2.f - 1.f);
  const float ridge1 = 1.f - std::fabs(n1 * 2.f - 1.f);
  const float hills = (n0 * 0.50f + n1 * 0.28f + n2 * 0.14f + n3 * 0.08f) * 26.f - 8.f;
  return hills + ridge0 * ridge0 * 40.f + ridge1 * ridge1 * 14.f;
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

inline void Editor::tickSpawners(float) {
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
      // posicao no mundo -> local do ECScall (o ECScall nao gira; a escala dele e 1 por padrao)
      tr.pos[0] = x - pm.m[3][0]; tr.pos[1] = y - pm.m[3][1]; tr.pos[2] = z - pm.m[3][2];
      tr.scale[0] = tr.scale[1] = tr.scale[2] = sc;
      w.add<Transform>(s, tr);
      MeshRenderer mr; mr.shape = 1;
      // As esferas projetam sombra (como em qualquer objeto da cena): o teste mede o custo real, com sombras ligadas.
      // Para medir sem sombras, desmarque "Cast shadows" no MeshRenderer ou use a cena de --instances.
      // TOOL_MOVER_NOSHADOW=1 (so medicao A/B do --gpu-motion): as esferas nao projetam sombra, nos dois caminhos, porque a cena persistente
      // ainda nao entra no passe de sombras. Sem a variavel nada muda.
      static const bool noShadow = std::getenv("TOOL_MOVER_NOSHADOW") != nullptr;
      mr.castShadow = !noShadow;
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

inline void Editor::startChunkTest(long long n) {
  n = std::clamp<long long>(n, 1, 1000000);
  auto& w = scene.world();
  const double t0 = ecs_detail::nowSec();
  if (!playing) {
    startPlay();   // Stop restaura a cena automaticamente, igual test ecs / test ecsf
  }

  // Semente realmente aleatoria a cada execucao (relogio de alta resolucao + contador).
  static std::uint32_t runCounter = 0;
  const std::uint64_t ticks = static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
  const std::uint32_t seed = static_cast<std::uint32_t>(ticks ^ (ticks >> 32)) ^ (++runCounter * 2654435761u) ^ static_cast<std::uint32_t>(n * 2246822519u);
  // Estima o raio da area em blocos a partir de N blocos solidos (~5 blocos por coluna em media).
  const float estRadius = std::clamp(std::sqrt(static_cast<float>(n) / 5.f) * 0.65f, 12.f, 240.f);
  const int maxH = std::clamp(static_cast<int>(estRadius * 0.45f), 8, 28);
  const MountainParams mp = makeRandomMountainParams(seed, estRadius, maxH);

  // Gera VoxelChunks reais (16x16x16 com Greedy Meshing + EntityManager GPU-driven + LOD0/1/2 + colunas estaticas).
  // Muito mais leve em RAM e draw calls do que 1 entidade/rigidbody por bloco.
  long long spawnedBlocks = 0;
  int chunksCreated = 0;
  int maxPeakSeen = 0;
  const int maxChunkRing = 12;
  const int maxChunks = 256;
  const int maxCy = (maxH >= kChunkSize) ? 1 : 0;

  auto spawnChunkCol = [&](int cx, int cz) {
    if (spawnedBlocks >= n || chunksCreated >= maxChunks) return;
    for (int cy = 0; cy <= maxCy && chunksCreated < maxChunks; ++cy) {
      VoxelChunk vc;
      const unsigned solid = fillMountainTerrain(vc, cx, cy, cz, mp, &maxPeakSeen);
      if (solid == 0) continue;
      const tool::Entity e = make("Chunk");
      const float span = vc.cell * kChunkSize;
      Transform* t = w.get<Transform>(e);
      t->pos[0] = static_cast<float>(cx) * span;
      t->pos[1] = static_cast<float>(cy) * span;
      t->pos[2] = static_cast<float>(cz) * span;
      w.add<VoxelChunk>(e, vc);
      if (sceneInfo.physics.enabled) pushVoxelChunkPhysics(e, vc, *t);
      spawnedBlocks += solid;
      ++chunksCreated;
    }
  };

  try {
    // Expande em aneis quadrados de chunks a partir de (0, 0) para o terreno nascer centrado na origem.
    spawnChunkCol(0, 0);
    for (int r = 1; r <= maxChunkRing && spawnedBlocks < n && chunksCreated < maxChunks; ++r) {
      for (int cx = -r; cx <= r && spawnedBlocks < n && chunksCreated < maxChunks; ++cx) { spawnChunkCol(cx, -r); spawnChunkCol(cx, r); }
      for (int cz = -r + 1; cz <= r - 1 && spawnedBlocks < n && chunksCreated < maxChunks; ++cz) { spawnChunkCol(-r, cz); spawnChunkCol(r, cz); }
    }
  } catch (const std::bad_alloc&) {
    tool::logWarn("test chunk: out of memory after " + std::to_string(chunksCreated) + " chunks (" + std::to_string(spawnedBlocks) + " blocks).");
  }

  play.dead.resize(play.ents.size(), 0);
  play.culled.resize(play.ents.size(), 0);
  play.wasSleeping.resize(play.ents.size(), 0);
  if (sceneInfo.physics.enabled && !play.ents.empty()) {
    play.world.Rebuild(play.tf, play.rb, play.col);
    play.built = true;
  }
  const double ms = (ecs_detail::nowSec() - t0) * 1000.0;
  tool::logInfo("test chunk: " + std::to_string(chunksCreated) + " VoxelChunks (" + std::to_string(spawnedBlocks) +
                " blocks, Greedy Meshing + EntityManager GPU/LOD + merged static physics, max peak " +
                std::to_string(maxPeakSeen) + "m) around (0,0,0) in " + std::to_string(static_cast<int>(ms)) + " ms.");
}

// Tier::CrowdMass (Plano Diretor Parte 3.4): registra N proxies direto no EntityManager GPU-Driven,
// com 0 entidades ECS, 0 loop de CPU por quadro e 100% culling/LOD na GPU (EmCullCS + MultiDrawIndirect).
inline void Editor::clearCrowdTest() {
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
  const double t0 = ecs_detail::nowSec();
  const tool::render::EmMeshId mid = emStore_->registerMesh(sphere);
  const tool::render::EmMaterialId matId = emStore_->registerMaterial(tool::render::EmMaterialKey{});
  const std::size_t count = static_cast<std::size_t>(n);
  emStore_->reserve(emStore_->size() + count);
  emCrowd_.reserve(count);

  const float span = std::max(30.f, std::sqrt(static_cast<float>(n)) * 1.15f);
  std::uint32_t seed = 0x51C0FFEEu;
  tool::Material mat{};
  mat.roughness = 0.45f;
  mat.metallic = 0.05f;
  try {
    for (std::size_t i = 0; i < count; ++i) {
      tool::render::EntityManager::ProxyDesc pd;
      pd.mesh = mid;
      pd.material = matId;
      const float x = (ecs_detail::frand(seed) - 0.5f) * span;
      const float y = 1.f + ecs_detail::frand(seed) * 18.f;
      const float z = (ecs_detail::frand(seed) - 0.5f) * span;
      const float sc = 0.28f + ecs_detail::frand(seed) * 0.32f;
      pd.world = tool::Mat4::identity();
      pd.world.m[0][0] = pd.world.m[1][1] = pd.world.m[2][2] = sc;
      pd.world.m[3][0] = x; pd.world.m[3][1] = y; pd.world.m[3][2] = z;
      mat.albedo = {0.25f + ecs_detail::frand(seed) * 0.75f,
                    0.25f + ecs_detail::frand(seed) * 0.75f,
                    0.25f + ecs_detail::frand(seed) * 0.75f};
      pd.params = tool::render::makeProxyParams(mat);
      pd.flags = tool::render::kProxyVisible | tool::render::kProxyStatic;
      pd.owner = 0xC00D000000000000ull | static_cast<std::uint64_t>(i);
      const auto h = emStore_->add(pd);
      if (emStore_->alive(h)) emCrowd_.push_back(h);
    }
  } catch (const std::bad_alloc&) {
    tool::logWarn("test crowd: out of memory after " + std::to_string(emCrowd_.size()) + " GPU proxies.");
  }
  const double ms = (ecs_detail::nowSec() - t0) * 1000.0;
  tool::logInfo("test crowd: " + std::to_string(emCrowd_.size()) +
                " Tier::CrowdMass proxies directly in EntityManager (0 ECS entities, 0 CPU/frame) in " +
                std::to_string(static_cast<int>(ms)) + " ms. Use 'test crowd: 0' to clear.");
}

// test terrain: <planes>:<triangles> — gera N planes ECS filhos de ECScall subdivididos para totalizar ~T triangulos,
// com relevo continuo de montanhas/vales sem emendas (mesmo heightfield mundial nas bordas) e envio automatico ao EntityManager.
inline void Editor::startTerrainTest(long long planes, long long totalTris) {
  planes = std::clamp<long long>(planes, 1, 4096);
  totalTris = std::clamp<long long>(totalTris, 2, 4000000);
  // Garante ECScall antes e depois de startPlay() para que TODOS os tiles fiquem sempre filhos dele.
  if (!scene.world().alive(findByName("ECScall"))) make("ECScall");
  if (!playing) startPlay();
  auto& w = scene.world();
  const double t0 = ecs_detail::nowSec();
  tool::Entity call = findByName("ECScall");
  if (!w.alive(call)) call = make("ECScall");
  if (auto* ct = w.get<Transform>(call)) { ct->pos[0] = ct->pos[1] = ct->pos[2] = 0.f; }

  // Limpa TODOS os tiles antigos de terreno na cena (inclusive eventuais orfaos) antes de gerar os novos.
  std::vector<tool::Entity> oldTiles;
  w.eachRead<Name>([&](tool::Entity e, const Name& nm) {
    if (std::strncmp(nm.text, "TerrainTile_", 12) == 0) oldTiles.push_back(e);
  });
  for (tool::Entity e : oldTiles) if (w.alive(e)) destroy(e);

  static std::uint32_t terrainRunSeq = 0u;
  const std::uint32_t seed = static_cast<std::uint32_t>(
      std::chrono::steady_clock::now().time_since_epoch().count() & 0xFFFFFFFFull) ^ (++terrainRunSeq * 2654435761u);

  const int cols = std::max(1, static_cast<int>(std::ceil(std::sqrt(static_cast<double>(planes)))));
  const int rows = static_cast<int>((planes + cols - 1) / cols);
  const double trisPerPlane = std::max(2.0, static_cast<double>(totalTris) / static_cast<double>(planes));
  const int sub = std::clamp(static_cast<int>(std::llround(std::sqrt(trisPerPlane * 0.5))), 1, 256);
  const float tileSize = 24.f;
  const float gridOriginX = -0.5f * static_cast<float>(cols) * tileSize;
  const float gridOriginZ = -0.5f * static_cast<float>(rows) * tileSize;

  // Gera as malhas dos planes em paralelo (todas as threads da CPU).
  const std::size_t nPlanes = static_cast<std::size_t>(planes);
  std::vector<tool::Mesh> meshes(nPlanes);
  tool::parallelFor(nPlanes, 1, [&](std::size_t begin, std::size_t end) {
    for (std::size_t k = begin; k < end; ++k) {
      const int gx = static_cast<int>(k) % cols;
      const int gz = static_cast<int>(k) / cols;
      const float ox = gridOriginX + static_cast<float>(gx) * tileSize;
      const float oz = gridOriginZ + static_cast<float>(gz) * tileSize;
      meshes[k] = ecs_detail::buildTerrainTileMesh(ox, oz, tileSize, sub, seed);
    }
  });

  std::size_t actualTris = 0, actualVerts = 0;
  for (std::size_t k = 0; k < nPlanes; ++k) {
    const int gx = static_cast<int>(k) % cols;
    const int gz = static_cast<int>(k) / cols;
    const float ox = gridOriginX + static_cast<float>(gx) * tileSize;
    const float oz = gridOriginZ + static_cast<float>(gz) * tileSize;
    actualTris += meshes[k].idx.size() / 3u;
    actualVerts += meshes[k].pos.size();
    const std::string key = "__terrain/tile_" + std::to_string(k);
    lib.registerProceduralMesh(key, std::move(meshes[k]), {0.36f, 0.52f, 0.30f});

    const tool::Entity tile = w.create();
    Name nm; std::snprintf(nm.text, sizeof nm.text, "TerrainTile_%zu", k);
    w.add<Name>(tile, nm);
    Transform tr; tr.pos[0] = ox; tr.pos[1] = 0.f; tr.pos[2] = oz;
    w.add<Transform>(tile, tr);
    MeshRenderer mr;
    mr.shape = 3;
    mr.node = -1;
    mr.setModelPath(key);
    mr.color[0] = 0.36f; mr.color[1] = 0.52f; mr.color[2] = 0.30f;
    mr.roughness = 0.84f; mr.metallic = 0.f;
    mr.castShadow = true;
    w.add<MeshRenderer>(tile, mr);
    setParent(tile, call, false);
  }
  const double ms = (ecs_detail::nowSec() - t0) * 1000.0;
  tool::logInfo("test terrain: " + std::to_string(nPlanes) + " seamless ECS planes (" +
                std::to_string(sub) + "x" + std::to_string(sub) + " grid/tile, " +
                std::to_string(actualTris) + " triangles, " + std::to_string(actualVerts) +
                " verts, random alpine seed=" + std::to_string(seed) + ") under ECScall in " +
                std::to_string(static_cast<int>(ms)) + " ms.");
}

// test clouds: <N> — gera N nuvens volumetricas no ceu usando o preset de particulas "clouds", filhas de ECScall.
inline void Editor::startCloudsTest(long long count) {
  count = std::clamp<long long>(count, 1, 5000);
  if (!scene.world().alive(findByName("ECScall"))) make("ECScall");
  if (!playing) startPlay();
  auto& w = scene.world();
  const double t0 = ecs_detail::nowSec();
  tool::Entity call = findByName("ECScall");
  if (!w.alive(call)) call = make("ECScall");

  // Limpa TODAS as nuvens antigas na cena antes de gerar as novas.
  std::vector<tool::Entity> oldClouds;
  w.eachRead<Name>([&](tool::Entity e, const Name& nm) {
    if (std::strncmp(nm.text, "Cloud_", 6) == 0) oldClouds.push_back(e);
  });
  for (tool::Entity e : oldClouds) if (w.alive(e)) destroy(e);

  const auto baseOpt = tool::particles::effectFromText(tool::particles::kPresetClouds);
  if (!baseOpt) { tool::logWarn("test clouds: preset 'clouds' unavailable."); return; }
  const tool::particles::Effect baseFx = *baseOpt;
  // Nuvens mais proximas (altitude 14..32m, cobertura densa) e maiores (escala 1.4x..3.6x).
  const float skySpan = std::max(55.f, std::sqrt(static_cast<float>(count)) * 5.5f);
  static std::uint32_t cloudRunSeq = 0u;
  std::uint32_t seed = 0xC10D5001u ^ (++cloudRunSeq * 2654435761u);
  std::size_t totalBudget = 0;

  for (long long i = 0; i < count; ++i) {
    const tool::Entity ce = w.create();
    Name nm; std::snprintf(nm.text, sizeof nm.text, "Cloud_%lld", i);
    w.add<Name>(ce, nm);
    Transform tr;
    tr.pos[0] = (ecs_detail::frand(seed) - 0.5f) * skySpan;
    tr.pos[1] = 14.f + ecs_detail::frand(seed) * 18.f;
    tr.pos[2] = (ecs_detail::frand(seed) - 0.5f) * skySpan;
    w.add<Transform>(ce, tr);

    const float scale = 1.4f + ecs_detail::frand(seed) * 2.2f;
    ParticleFxComp pc;
    pc.fx = baseFx;
    pc.fx.emitter.seed = static_cast<tool::u32>(100 + i * 17);
    pc.fx.emitter.boxHalf[0] *= scale;
    pc.fx.emitter.boxHalf[1] *= (0.8f + scale * 0.35f);
    pc.fx.emitter.boxHalf[2] *= scale;
    pc.fx.init.sizeMin *= scale;
    pc.fx.init.sizeMax *= scale;
    pc.maxParticles = std::clamp(static_cast<int>(std::lround(6.f + scale * 3.f)), 6, 16);
    pc.playing = true;
    pc.cmd = 4;   // burst inicial: nuvens ja aparecem cheias no ceu no primeiro quadro
    ser::copyStr(pc.file, sizeof pc.file, "Effects/clouds.json");
    totalBudget += static_cast<std::size_t>(pc.maxParticles);
    w.add<ParticleFxComp>(ce, pc);
    setParent(ce, call, false);
  }
  const double ms = (ecs_detail::nowSec() - t0) * 1000.0;
  tool::logInfo("test clouds: " + std::to_string(count) + " volumetric particle clouds under ECScall (preset 'clouds', budget " +
                std::to_string(totalBudget) + " puffs, sky span " + std::to_string(static_cast<int>(skySpan)) +
                "m) in " + std::to_string(static_cast<int>(ms)) + " ms.");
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
    tool::logInfo("test terrain: N:T   -> N planes ECS conectados sem emendas sob ECScall divididos em ~T triangulos com montanhas (ex: test terrain: 10:4000)");
    tool::logInfo("test clouds: N      -> N nuvens volumetricas no ceu usando particulas (preset 'clouds') sob ECScall (ex: test clouds: 400)");
    tool::logInfo("test crowd: N       -> N proxies Tier::CrowdMass 100% GPU no EntityManager (0 entidades ECS, 0 CPU/quadro; 0 = limpar; maximo 1000000)");
    tool::logInfo("clear               -> limpa o Console");
    tool::logInfo("scripts             -> verifica os scripts de todos os objetos da cena (erros e avisos com linha)");
    return;
  }
  if (c == "clear") { ed.console.clear(); ++ed.consoleSerial; return; }
  if (c == "scripts") { ed.checkAllScripts(); return; }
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
