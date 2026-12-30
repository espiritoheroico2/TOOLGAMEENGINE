// Snapshot binario de Play/Stop (play_snapshot.hpp): round-trip identico ao JSON e benchmark de 1.000 entidades.
// Sem janela. Roda como Editor.PlaySnapshot.
#include "play_snapshot.hpp"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>

using namespace editor;

static int g_fail = 0;
static void check(bool ok, const char* what) {
  if (!ok) { std::printf("FALHOU: %s\n", what); ++g_fail; }
}

static void populateMixedScene(tool::Scene& sc, tool::Entity& outParent, tool::Entity& outChild, tool::Entity& outTransient) {
  tool::World& w = sc.world();
  outParent = w.create();
  Name np; std::snprintf(np.text, sizeof np.text, "%s", "Player"); w.add<Name>(outParent, np);
  w.addTag(outParent, sc.tag("hero"));
  Transform tp; tp.pos[0] = 3.5f; tp.pos[1] = 1.25f; tp.rot[1] = 45.f;
  w.add<Transform>(outParent, tp);
  MeshRenderer mr; mr.setModelPath("models/hero.gltf"); mr.setMaterialName("materials/hero.mat.json");
  w.add<MeshRenderer>(outParent, mr);
  PhysicsComp ph; ph.mass = 70.f; ph.collider = 1;
  w.add<PhysicsComp>(outParent, ph);
  AudioSource au; std::snprintf(au.clip, sizeof au.clip, "%s", "audio/step.wav"); au.spatial = true;
  w.add<AudioSource>(outParent, au);
  ScriptComp scr; std::snprintf(scr.path, sizeof scr.path, "%s", "scripts/player.cpp");
  w.add<ScriptComp>(outParent, scr);

  outChild = w.create();
  Name nc; std::snprintf(nc.text, sizeof nc.text, "%s", "Weapon"); w.add<Name>(outChild, nc);
  w.add<Transform>(outChild, Transform{{0.5f, 1.f, 0.f}});
  w.add<Parent>(outChild, Parent{outParent});
  tool::scene::ProjectileComp pr; pr.speed = 25.f; pr.maxLife = 4.f;
  w.add<tool::scene::ProjectileComp>(outChild, pr);
  tool::scene::EffectBoxComp eb; eb.halfExtents[0] = 2.f;
  w.add<tool::scene::EffectBoxComp>(outChild, eb);
  NarrativeManagerComp nm; std::snprintf(nm.graphPath, sizeof nm.graphPath, "%s", "narr/intro.json");
  w.add<NarrativeManagerComp>(outChild, nm);

  outTransient = w.create();
  Name nt; std::snprintf(nt.text, sizeof nt.text, "%s", "AgentWB"); w.add<Name>(outTransient, nt);
  w.add<Transform>(outTransient, Transform{{10.f, 0.f, 10.f}});
  w.add<WbTransient>(outTransient);
}

static void testRoundTrip() {
  tool::Scene sc;
  tool::Entity parent{}, child{}, transient{};
  populateMixedScene(sc, parent, child, transient);

  const std::string beforeJson = saveAllEntities(sc).dump();
  const PlayWorldSnapshot snap = capturePlaySnapshot(sc, child);
  check(snap.valid && snap.entitiesCount() == 2, "capture counts only non-transient entities");

  tool::World& w = sc.world();
  if (Transform* t = w.get<Transform>(parent)) t->pos[0] = 999.f;
  w.destroy(child);
  const tool::Entity spawnedPlay = w.create();
  w.add<Name>(spawnedPlay, Name{"SpawnedInPlay"});
  w.add<Transform>(spawnedPlay);
  const tool::Entity transientPlay = w.create();
  w.add<Name>(transientPlay, Name{"TransientInPlay"});
  w.add<WbTransient>(transientPlay);

  const tool::Entity restoredSel = restorePlaySnapshot(sc, snap);
  const std::string afterJson = saveAllEntities(sc).dump();
  check(afterJson == beforeJson, "restored JSON matches pre-Play JSON byte-for-byte");
  check(w.alive(restoredSel) && w.get<Name>(restoredSel) && std::strcmp(w.get<Name>(restoredSel)->text, "Weapon") == 0,
        "selected entity restored accurately");
  check(w.alive(transient) && w.alive(transientPlay), "WbTransient entities survive restore");
  std::size_t nonTransientCount = 0;
  w.eachEntity([&](tool::Entity e) { if (!w.has<WbTransient>(e)) ++nonTransientCount; });
  check(nonTransientCount == 2, "entities spawned during Play are removed on restore");
}

static void testBenchmark1000() {
  tool::Scene sc;
  tool::World& w = sc.world();
  for (int i = 0; i < 1000; ++i) {
    const tool::Entity e = w.create();
    Name n; std::snprintf(n.text, sizeof n.text, "Obj_%d", i); w.add<Name>(e, n);
    Transform t; t.pos[0] = static_cast<float>(i); w.add<Transform>(e, t);
    MeshRenderer mr; mr.setModelPath("models/box.gltf"); w.add<MeshRenderer>(e, mr);
  }

  const auto t0 = std::chrono::steady_clock::now();
  const PlayWorldSnapshot snap = capturePlaySnapshot(sc, {});
  restorePlaySnapshot(sc, snap);
  const auto t1 = std::chrono::steady_clock::now();

  const auto j0 = std::chrono::steady_clock::now();
  const std::string dump = saveAllEntities(sc).dump();
  const auto parsed = tool::Json::parse(dump);
  if (parsed) {
    std::vector<tool::Entity> all;
    w.eachEntity([&](tool::Entity e) { all.push_back(e); });
    for (tool::Entity e : all) w.destroy(e);
    sc.flushPool(); w.reuseInOrder();
    loadAllEntities(sc, *parsed);
  }
  const auto j1 = std::chrono::steady_clock::now();

  const double binMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
  const double jsonMs = std::chrono::duration<double, std::milli>(j1 - j0).count();
  std::printf("benchmark 1000 entidades: binario=%.3f ms, json=%.3f ms\n", binMs, jsonMs);
  check(binMs < jsonMs, "binary PlayWorldSnapshot capture+restore is faster than JSON on 1000 entities");
}

int main() {
  testRoundTrip();
  testBenchmark1000();
  if (g_fail == 0) std::printf("OK: play_snapshot\n");
  return g_fail == 0 ? 0 : 1;
}
