#include "test.hpp"
#include "tool/scene/scene.hpp"

using namespace tool;

namespace {
struct Pos { float x = 0; };
struct Hp { int v = 100; };
struct Quiet { Quiet() { Logger::get().setSink([](LogLevel, std::string_view) {}); debug().reset(); } ~Quiet() { Logger::get().setSink(nullptr); } };
Blueprint enemyBp(Scene& s) { Blueprint b; b.tag(s.tag("enemy")).with<Pos>(3.f).with<Hp>(50); return b; }
}

TEST(scene_spawn_and_access) {
  Scene s; auto bp = enemyBp(s);
  auto o = s.spawn(bp);
  CHECK(o.valid() && o.has<Hp>() && o.get<Hp>()->v == 50);
  CHECK(o.component<Hp>() == o.get<Hp>());
  CHECK(o.hasTag(s.tag("enemy")));
}

TEST(scene_object_add_remove_and_module_alias) {
  Quiet q;
  Scene s;
  auto o = s.spawn(Blueprint{}.with<Pos>(1.f));

  Hp* hp = o.add<Hp>(75);
  CHECK(hp != nullptr && hp->v == 75);
  CHECK(o.module<Hp>() == hp);

  CHECK(o.remove<Hp>());
  CHECK(!o.has<Hp>() && o.get<Hp>() == nullptr);
  CHECK(!o.remove<Hp>());

  Hp* stale = o.tryAdd<Hp>(25);
  CHECK(stale != nullptr && o.component<Hp>()->v == 25);
}

TEST(scene_object_view_for_raw_entity) {
  Quiet q;
  Scene s;
  Entity raw = s.world().create();
  s.world().add<Pos>(raw, 4.f);
  ToolObject o = s.object(raw);
  CHECK(o.valid());
  CHECK(o.component<Pos>()->x == 4.f);
  CHECK(!s.object(Entity{}).valid());
}

TEST(scene_delete_and_reuse_reuses_identical) {
  Quiet q; Scene s; auto bp = enemyBp(s);
  auto a = s.spawn(bp);
  a.get<Hp>()->v = 0;
  a.recycle();
  CHECK(!a.valid());              // handle antigo morre
  CHECK(s.dormantCount() == 1);
  auto b = s.spawn(bp);           // identico -> reaproveita
  CHECK(s.stats().reused == 1);
  CHECK(s.dormantCount() == 0);
  CHECK(b.entity().index == a.entity().index);
  CHECK(b.get<Hp>()->v == 50);    // valores de criacao restaurados
  CHECK(!a.valid());              // o antigo continua invalido
  CHECK(s.world().liveCount() == 1);
}

TEST(scene_recycle_compatibility_aliases) {
  Quiet q; Scene s; auto bp = enemyBp(s);
  auto a = s.spawn(bp);
  a.deleteAndReuse();
  CHECK(!a.valid());
  auto b = s.spawn(bp);
  CHECK(b.valid());
  CHECK(s.stats().reused == 1);
}

TEST(scene_different_signature_not_reused) {
  Quiet q; Scene s; auto bp = enemyBp(s);
  Blueprint other; other.with<Pos>(1.f);
  auto a = s.spawn(bp);
  a.DeleteAndReuse();
  auto b = s.spawn(other);
  CHECK(s.stats().reused == 0);
  CHECK(s.dormantCount() == 1);
  CHECK(b.entity().index != a.entity().index);
}

TEST(scene_reuse_strips_extra_components_and_tags) {
  Quiet q; Scene s; auto bp = enemyBp(s);
  struct Extra { int x = 1; };
  auto a = s.spawn(bp);
  s.world().add<Extra>(a.entity());
  a.addTag(s.tag("temp"));
  a.DeleteAndReuse();
  auto b = s.spawn(bp);
  CHECK(!s.world().has<Extra>(b.entity()));
  CHECK(!b.hasTag(s.tag("temp")));
}

TEST(scene_pool_expires_by_idle_time) {
  Quiet q; Scene s; s.setPoolPolicy({10.0, 100, 100});
  auto bp = enemyBp(s);
  s.setClock(0); auto a = s.spawn(bp); a.DeleteAndReuse();
  s.collectPool(5.0);  CHECK(s.dormantCount() == 1);
  s.collectPool(11.0); CHECK(s.dormantCount() == 0);
  CHECK(s.stats().freed == 1);
  CHECK(s.world().liveCount() == 0);   // memoria liberada de fato
}

TEST(scene_pool_limits_and_flush) {
  Quiet q; Scene s; s.setPoolPolicy({1000.0, 2, 3});
  auto bp = enemyBp(s);
  std::vector<ToolObject> v;
  for (int i = 0; i < 6; ++i) v.push_back(s.spawn(bp));
  for (auto& o : v) o.DeleteAndReuse();
  s.collectPool(0);
  CHECK(s.dormantCount() <= 2);
  s.flushPool();
  CHECK(s.dormantCount() == 0);
  CHECK(s.world().liveCount() == 0);
}

// F-01: excedente por assinatura libera so o que passa do limite (o resto continua reutilizavel).
TEST(scene_pool_over_signature_frees_only_excess) {
  Quiet q; Scene s; s.setPoolPolicy({1000.0, 4, 100});
  auto bp = enemyBp(s);
  std::vector<ToolObject> v;
  for (int i = 0; i < 5; ++i) v.push_back(s.spawn(bp));   // maxPerSignature + 1
  for (int i = 0; i < 5; ++i) s.recycle(v[i], static_cast<double>(i));
  CHECK(s.dormantCount() == 5);
  s.collectPool(10.0);                                    // nenhum expirou por tempo
  CHECK(s.stats().freed == 1);                            // exatamente 1 liberado
  CHECK(s.dormantCount() == 4);
  CHECK(s.world().liveCount() == 4);
  for (int i = 0; i < 4; ++i) s.spawn(bp);                // os 4 restantes sao reaproveitados
  CHECK(s.stats().reused == 4);
  CHECK(s.dormantCount() == 0);
}

// F-13: destruir pelo wrapper limpa a assinatura; um indice reaproveitado depois nao entra no pool.
TEST(scene_destroy_clears_signature_for_reused_index) {
  Quiet q; Scene s; s.setPoolPolicy({1000.0, 100, 100});
  auto bp = enemyBp(s);
  auto a = s.spawn(bp);
  const u32 idx = a.entity().index;
  a.destroy();
  CHECK(!a.valid());
  CHECK(s.world().liveCount() == 0);
  const Entity raw = s.world().create();          // reaproveita o indice, sem Blueprint
  CHECK(raw.index == idx);
  ToolObject o(&s, raw);
  o.recycle();                                    // sem assinatura obsoleta: apaga, nao pool
  CHECK(s.dormantCount() == 0);
  CHECK(s.world().liveCount() == 0);
}

TEST(scene_delete_reuse_stale_handle_warns) {
  Quiet q; Scene s; auto bp = enemyBp(s);
  auto a = s.spawn(bp);
  a.DeleteAndReuse();
  a.DeleteAndReuse();
  CHECK(debug().hasCode(diag::kStaleHandle));
}

TEST(scene_pool_v2_spawn_batch_and_o1_eviction) {
  Quiet q; Scene s;
  s.setPoolPolicy({10.0, 4, 6});
  auto bp = enemyBp(s);
  CHECK(bp.signatureHash() != 0);
  auto wave = s.spawnBatch(bp, 8, 1.0);
  CHECK(wave.size() == 8);
  CHECK(s.world().liveCount() == 8);
  for (size_t i = 0; i < 6; ++i) s.recycle(wave[i], 1.0 + static_cast<double>(i));
  CHECK(s.dormantCount() == 6);
  s.collectPool(2.0); // maxPerSignature = 4 -> remove 2 mais antigos em O(1)
  CHECK(s.dormantCount() == 4);
  auto reused = s.spawnBatch(bp, 4, 3.0);
  CHECK(reused.size() == 4);
  CHECK(s.dormantCount() == 0);
  CHECK(s.stats().reused == 4);
}

TEST(scene_compiled_prefab_zero_overhead_spawn_and_pool) {
  Quiet q; Scene s;
  s.setPoolPolicy({100.0, 16, 32});
  const TagId t = s.tag("crowd_hero");
  const CompiledPrefab cp = PrefabBuilder{}.tag(t).with<Pos>(Pos{3.f}).with<Hp>(Hp{99}).compile();
  CHECK(cp.archetypeHash != 0 && cp.ops.size() == 2 && !cp.defaultBlob.empty());
  auto batch = s.spawnBatch(cp, 10, 1.0);
  CHECK(batch.size() == 10 && s.world().liveCount() == 10);
  CHECK(batch[0].hasTag(t) && batch[0].get<Pos>()->x == 3.f && batch[0].get<Hp>()->v == 99);
  for (size_t i = 0; i < 5; ++i) s.recycle(batch[i], 2.0);
  CHECK(s.dormantCount() == 5);
  auto again = s.spawnBatch(cp, 5, 3.0);
  CHECK(again.size() == 5 && s.dormantCount() == 0 && s.stats().reused == 5);
  CHECK(again[0].get<Hp>()->v == 99);
}

TEST(scene_dormant_ring_wrap_and_prefab_dedup) {
  Quiet q; Scene s;
  s.setPoolPolicy({100.0, 128, 256});
  const CompiledPrefab single = PrefabBuilder{}.with<Pos>(Pos{7.f}).with<Hp>(Hp{50}).compile();
  const CompiledPrefab dup = PrefabBuilder{}.with<Pos>(Pos{1.f}).with<Hp>(Hp{10}).with<Pos>(Pos{7.f}).with<Hp>(Hp{50}).compile();
  CHECK(dup.ops.size() == 2 && dup.archetypeHash == single.archetypeHash);
  auto batch = s.spawnBatch(dup, 40, 1.0);
  CHECK(batch.size() == 40 && batch[0].get<Pos>()->x == 7.f && batch[0].get<Hp>()->v == 50);
  // Recicla fora de ordem e em multiplas ondas para exercitar wrap-around e insertSorted do DormantRing
  for (size_t i = 0; i < 40; ++i) s.recycle(batch[i], (i % 2 == 0) ? (10.0 + static_cast<double>(i)) : (2.0 + static_cast<double>(i)));
  CHECK(s.dormantCount() == 40);
  s.collectPool(25.0);   // expira apenas os que tem (25 - since) >= 100 -> nenhum ainda
  CHECK(s.dormantCount() == 40);
  s.collectPool(115.0);  // expira os mais antigos ate since <= 15.0
  CHECK(s.dormantCount() < 40 && s.dormantCount() > 0);
  auto wave2 = s.spawnBatch(dup, 50, 116.0);
  CHECK(wave2.size() == 50 && s.dormantCount() == 0);
}
