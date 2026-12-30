// Snapshot binario de Play/Stop (play_snapshot.hpp): round-trip identico ao JSON e benchmark de 1.000 entidades.
// Sem janela. Roda como Editor.PlaySnapshot.
#include "play_snapshot.hpp"
#include "gamepad_start_policy.hpp"
#include "project.hpp"   // clearScene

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

// Dormente (streaming por regiao) antes do Play volta dormente; quem dorme durante o Play nao sobra nem duplica.
static void testDormant() {
  tool::Scene sc;
  tool::World& w = sc.world();
  const tool::Entity far = w.create();
  w.add<Name>(far, Name{"Far"});
  w.add<Transform>(far, Transform{{7.f, 0.f, 0.f}});
  w.setDormant(far, true);
  w.add<Name>(w.create(), Name{"Near"});

  const PlayWorldSnapshot snap = capturePlaySnapshot(sc, {});
  check(serializePlaySnapshotJson(snap).find("Far") != std::string::npos, "dormant entity is in the saved text");
  w.eachEntity([&](tool::Entity e) { w.setDormant(e, true); });   // o streaming descarregou "Near" durante o Play
  restorePlaySnapshot(sc, snap);

  check(w.liveCount() == 2, "no dormant entity leaks or vanishes on Stop");
  std::size_t awake = 0;
  bool nearAwake = false;
  w.eachEntity([&](tool::Entity e) { ++awake; nearAwake = std::strcmp(w.get<Name>(e)->text, "Near") == 0; });
  check(awake == 1 && nearAwake, "dormant state is restored");
}

// Streaming: a dormente e o filho dela vao para o arquivo com o pai certo; o que esta no pool (apagado pelo jogo) nao entra.
// Antes da correcao, saveAllEntities usava eachEntity: a dormente e o filho sumiam. Pool so prova que o flushPool existe.
static void testSaveKeepsDormantAndSkipsPool() {
  tool::Scene sc;
  tool::World& w = sc.world();
  w.add<Name>(w.create(), Name{"Awake"});
  const tool::Entity dorm = w.create();
  w.add<Name>(dorm, Name{"Dorm"});
  w.setDormant(dorm, true);
  const tool::Entity child = w.create();
  w.add<Name>(child, Name{"DormChild"});
  w.add<Parent>(child, Parent{dorm});
  tool::Blueprint bp;
  bp.with<Name>(Name{"Pooled"});
  sc.deleteAndReuse(sc.spawn(bp), 0.0);   // viva e dormente, mas no pool

  const tool::Json j = saveAllEntities(sc);
  check(j.items().size() == 3, "save writes awake + dormant + child, and not the pooled entity");
  int dormIdx = -1, childParent = -2;
  for (std::size_t i = 0; i < j.items().size(); ++i) {
    const tool::Json& o = j.items()[i];
    if (o["name"].asString() == "Dorm") dormIdx = static_cast<int>(i);
  }
  for (const tool::Json& o : j.items()) {
    if (o["name"].asString() == "DormChild") childParent = static_cast<int>(o["parent"].asNumber(-1));
  }
  check(dormIdx >= 0 && childParent == dormIdx, "dormant child keeps its parent index");
  check(j.dump().find("Pooled") == std::string::npos, "pooled entity is not saved");
}

// Trocar de cena apaga a dormente e o pool (antes ficavam para a cena seguinte).
static void testClearSceneTakesDormantAndPool() {
  tool::Scene sc;
  tool::World& w = sc.world();
  const tool::Entity dorm = w.create();
  w.add<Name>(dorm, Name{"Dorm"});
  w.setDormant(dorm, true);
  w.add<Name>(w.create(), Name{"Awake"});
  tool::Blueprint bp;
  bp.with<Name>(Name{"Pooled"});
  sc.deleteAndReuse(sc.spawn(bp), 0.0);

  clearScene(sc);
  check(w.liveCount() == 0, "clearScene leaves no dormant or pooled entity");
  check(!w.isDormant(w.create()), "a new object after clearScene is awake");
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

// BUG-387: o gamepad sobe so com Play, Input Map ou modo player.
static void testGamepadStartCondition() {
  check(!gamepadStartNeeded(false, false, false), "gamepad fica desligado no editor parado");
  check(gamepadStartNeeded(true, false, false), "gamepad sobe no Play");
  check(gamepadStartNeeded(false, true, false), "gamepad sobe no Input Map");
  check(gamepadStartNeeded(false, false, true), "gamepad sobe no modo player");
  check(gamepadStartNeeded(true, true, true), "gamepad sobe com tudo ligado");
}

int main() {
  testRoundTrip();
  testDormant();
  testSaveKeepsDormantAndSkipsPool();
  testClearSceneTakesDormantAndPool();
  testBenchmark1000();
  testGamepadStartCondition();
  if (g_fail == 0) std::printf("OK: play_snapshot\n");
  return g_fail == 0 ? 0 : 1;
}
