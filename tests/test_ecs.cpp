#include "test.hpp"
#include <atomic>
#include <stdexcept>
#include "tool/ecs/world.hpp"

using namespace tool;

struct Pos { float x = 0, y = 0; };
struct Vel { float x = 0, y = 0; };

TEST(ecs_add_get_remove) {
  World w;
  Entity e = w.create();
  w.add<Pos>(e, 1.f, 2.f);
  CHECK(w.has<Pos>(e));
  CHECK(w.get<Pos>(e)->y == 2.f);
  w.remove<Pos>(e);
  CHECK(!w.has<Pos>(e));
}

// Reservar para N e criar N nao pode mover as tabelas (spawn em lote realocava as geracoes e o rastreador).
TEST(ecs_handle_reserve_covers_growth) {
  HandleAllocator ids;
  ids.reserve(1000);
  const size_t room = ids.reserved();
  CHECK(room >= 1000);
  for (int i = 0; i < 1000; ++i) (void)ids.create();
  CHECK(ids.reserved() == room);
}

TEST(ecs_each_joins_components) {
  World w;
  Entity a = w.create(), b = w.create(), c = w.create();
  w.add<Pos>(a, 0.f, 0.f); w.add<Vel>(a, 1.f, 1.f);
  w.add<Pos>(b, 5.f, 5.f);
  w.add<Vel>(c, 9.f, 9.f);
  int n = 0;
  w.each<Pos, Vel>([&](Entity, Pos& p, Vel& v) { p.x += v.x; ++n; });
  CHECK(n == 1);
  CHECK(w.get<Pos>(a)->x == 1.f);
  CHECK(w.get<Pos>(b)->x == 5.f);
}

TEST(ecs_destroy_removes_components_and_stale_handle) {
  World w;
  Entity e = w.create();
  w.add<Pos>(e);
  CHECK(w.destroy(e));
  CHECK(!w.alive(e));
  CHECK(w.get<Pos>(e) == nullptr);
  Entity e2 = w.create();
  CHECK(!w.has<Pos>(e2)); // slot reaproveitado vem limpo
  int n = 0;
  w.each<Pos>([&](Entity, Pos&) { ++n; });
  CHECK(n == 0);
}

TEST(ecs_remove_last_component_keeps_reuse_safe) {
  World w;
  struct StringValue { std::string text; };
  Entity a = w.create();
  w.add<StringValue>(a, "first");
  w.remove<StringValue>(a);
  Entity b = w.create();
  w.add<StringValue>(b, "second");
  CHECK(w.get<StringValue>(b) != nullptr);
  CHECK(w.get<StringValue>(b)->text == "second");
}

TEST(ecs_swap_remove_keeps_others) {
  World w;
  Entity a = w.create(), b = w.create(), c = w.create();
  w.add<Pos>(a, 1.f); w.add<Pos>(b, 2.f); w.add<Pos>(c, 3.f);
  w.destroy(a);
  CHECK(w.get<Pos>(b)->x == 2.f);
  CHECK(w.get<Pos>(c)->x == 3.f);
}

TEST(ecs_swap_remove_when_last_entity_index_matches_dense_position) {
  World w;
  const Entity first = w.create();
  const Entity last = w.create();
  const Entity middle = w.create();
  w.add<Pos>(first, 1.f);
  w.add<Pos>(middle, 3.f);
  w.add<Pos>(last, 2.f);

  CHECK(w.destroy(middle));
  float sum = 0.f;
  int count = 0;
  w.forEachDense<Pos>([&](Entity, Pos& p) { sum += p.x; ++count; });
  CHECK(count == 2);
  CHECK(sum == 3.f);
  CHECK(w.has<Pos>(last));
  CHECK(w.get<Pos>(last)->x == 2.f);
}

TEST(ecs_tags_and_query) {
  World w;
  TagRegistry t;
  TagId en = t.intern("enemy"), boss = t.intern("boss");
  Entity a = w.create(), b = w.create();
  w.addTag(a, en); w.addTag(a, boss); w.addTag(b, en);
  TagMask q; q.set(en); q.set(boss);
  int n = 0;
  w.eachTagged(q, [&](Entity e) { CHECK(e == a); ++n; });
  CHECK(n == 1);
}

TEST(ecs_dormant_hidden_from_queries) {
  World w;
  Entity a = w.create();
  w.add<Pos>(a);
  w.setDormant(a, true);
  int n = 0;
  w.each<Pos>([&](Entity, Pos&) { ++n; });
  CHECK(n == 0);
}

TEST(ecs_nested_each_is_safe) {
  // each dentro de each: a reserva de indices de cada nivel nao pode se sobrepor (sem ponteiro pendurado)
  World w;
  for (int k = 0; k < 20; ++k) { Entity e = w.create(); w.add<Pos>(e, float(k), 0.f); w.add<Vel>(e, 1.f, 0.f); }
  int pairs = 0;
  w.each<Pos, Vel>([&](Entity, Pos&, Vel&) {
    w.each<Pos, Vel>([&](Entity, Pos&, Vel&) { ++pairs; });
  });
  CHECK(pairs == 20 * 20);
}

TEST(ecs_for_each_dense_visits_every_component) {
  World w;
  Entity a = w.create(), b = w.create(), c = w.create();
  w.add<Pos>(a, 1.f, 0.f); w.add<Pos>(b, 2.f, 0.f); w.add<Pos>(c, 3.f, 0.f);
  w.setDormant(b, true);
  float sum = 0; int n = 0;
  w.forEachDense<Pos>([&](Entity, Pos& p) { sum += p.x; ++n; });
  CHECK(n == 2);           // b esta dormente e fica de fora
  CHECK(sum == 4.f);       // 1 + 3
  w.forEachDense<Vel>([&](Entity, Vel&) { CHECK(false); }); // sem Vel: nada a visitar
}

TEST(ecs_parallel_each_matches_each) {
  World w;
  const int N = 5000;
  for (int k = 0; k < N; ++k) {
    Entity e = w.create();
    w.add<Pos>(e, float(k), 0.f);
    if (k % 3 != 0) w.add<Vel>(e, 1.f, 2.f);
  }
  // referencia serial
  int serialN = 0; double serialSum = 0;
  w.each<Pos, Vel>([&](Entity, Pos& p, Vel& v) { p.y += v.y; ++serialN; serialSum += p.x; });
  // paralelo: cada entidade escreve so no proprio Pos; contagem por atomico
  std::atomic<int> parN{0};
  w.parallelEach<Pos, Vel>([&](Entity, Pos& p, Vel& v) { p.y += v.y; parN.fetch_add(1); });
  CHECK(serialN == parN.load());
  CHECK(serialN == N - (N + 2) / 3);
  CHECK(w.count<Pos>() == static_cast<size_t>(N));
  CHECK(w.count<Vel>() == static_cast<size_t>(N - (N + 2) / 3));
}

// F-07: storageCount inclui dormentes; activeCount e count (alias) nao.
TEST(ecs_counts_distinguish_dormant_and_active) {
  World w;
  Entity a = w.create(), b = w.create(), c = w.create(), gone = w.create();
  w.add<Pos>(a); w.add<Pos>(b); w.add<Pos>(c); w.add<Pos>(gone);
  w.setDormant(b, true);
  w.destroy(gone);                                 // destruido: componente removido
  CHECK(w.storageCount<Pos>() == 3);               // a, b (dormente) e c
  CHECK(w.activeCount<Pos>() == 2);                // a e c
  CHECK(w.count<Pos>() == w.activeCount<Pos>());   // alias
  CHECK(w.activeCount<Vel>() == 0 && w.storageCount<Vel>() == 0);  // tipo sem storage
}

TEST(ecs_simulating_flag_default_and_toggle) {
  World w;
  Entity e = w.create();
  CHECK(w.isSimulating(e));       // padrao: simula
  w.setSimulating(e, false);
  CHECK(!w.isSimulating(e));
  w.setSimulating(e, true);
  CHECK(w.isSimulating(e));
  w.destroy(e);
  Entity f = w.create();
  CHECK(w.isSimulating(f));       // indice reaproveitado volta ao padrao
}

// F-02: add() recusa handle invalido (default, destruido, obsoleto apos reuso do indice).
TEST(ecs_add_rejects_invalid_handles) {
  World w;
  bool threw = false;
  try { w.add<Pos>(Entity{}, 1.f, 2.f); } catch (const std::invalid_argument&) { threw = true; }
  CHECK(threw);                                   // handle default

  Entity a = w.create();
  w.destroy(a);
  threw = false;
  try { w.add<Pos>(a, 1.f, 2.f); } catch (const std::invalid_argument&) { threw = true; }
  CHECK(threw);                                   // destruido
  CHECK(w.tryAdd<Pos>(a, 1.f, 2.f) == nullptr);

  Entity b = w.create();                          // reaproveita o indice de a com nova geracao
  CHECK(b.index == a.index && b.generation != a.generation);
  threw = false;
  try { w.add<Pos>(a, 9.f, 9.f); } catch (const std::invalid_argument&) { threw = true; }
  CHECK(threw);                                   // obsoleto apos reuso
  CHECK(!w.has<Pos>(b));                          // a entidade atual nao foi contaminada
  CHECK(w.tryAdd<Pos>(a, 9.f) == nullptr);
  CHECK(!w.has<Pos>(b));

  Pos* p = w.tryAdd<Pos>(b, 3.f, 4.f);            // handle valido: funciona e devolve o componente
  CHECK(p != nullptr && p->x == 3.f && p->y == 4.f);
  CHECK(w.add<Vel>(b, 1.f, 1.f).x == 1.f);        // add valido continua sem lancar
}

// ---- Mudancas por entidade (World::changeMark / changedSince / entitiesChangedSince) ------------------------------------------
namespace {
// Coleta os indices vistos por changedSince<T>; devolve false se o World disse "nao enumeravel".
template <class T> bool collectChanged(World& w, u64 since, std::vector<u32>& out) {
  out.clear();
  const bool ok = w.changedSince<T>(since, [&](u32 i) { out.push_back(i); });
  std::sort(out.begin(), out.end());
  return ok;
}
}  // namespace

TEST(ecs_change_tracking_visits_only_mutated_entities) {
  World w;
  std::vector<Entity> es;
  for (int i = 0; i < 100; ++i) { es.push_back(w.create()); w.add<Pos>(es.back(), float(i), 0.f); }
  u64 cursor = w.changeMark();                                 // tudo ate aqui ja foi "visto"
  std::vector<u32> got;
  CHECK(collectChanged<Pos>(w, cursor, got) && got.empty());   // nada mudou
  w.get<Pos>(es[7])->x = 1.f;                                  // get mutavel conta
  w.getByIndex<Pos>(es[42].index)->y = 2.f;                    // getByIndex mutavel conta
  (void)std::as_const(w).get<Pos>(es[50]);                     // leitura const NAO conta
  CHECK(collectChanged<Pos>(w, cursor, got));
  CHECK(got.size() == 2 && got[0] == es[7].index && got[1] == es[42].index);
  const u64 next = w.changeMark();
  CHECK(collectChanged<Pos>(w, next, got) && got.empty());     // o cursor novo ja inclui as duas
  w.get<Pos>(es[7])->x = 3.f; w.get<Pos>(es[7])->x = 4.f;      // repetida: uma entrada so
  CHECK(collectChanged<Pos>(w, next, got) && got.size() == 1 && got[0] == es[7].index);
  CHECK(collectChanged<Pos>(w, cursor, got) && got.size() == 2);   // o cursor antigo ainda ve as duas (consumidores independentes)
}

TEST(ecs_change_tracking_add_remove_destroy_and_entity_events) {
  World w;
  const Entity a = w.create();
  u64 c = w.changeMark();
  std::vector<u32> got;
  w.add<Pos>(a, 1.f, 1.f);
  CHECK(collectChanged<Pos>(w, c, got) && got.size() == 1 && got[0] == a.index);   // add
  c = w.changeMark();
  w.remove<Pos>(a);
  CHECK(collectChanged<Pos>(w, c, got) && got.size() == 1 && got[0] == a.index);   // remove (consumidor confere has)
  w.add<Pos>(a, 1.f, 1.f); w.add<Vel>(a, 0.f, 0.f);
  c = w.changeMark();
  std::vector<u32> ents;
  CHECK(w.entitiesChangedSince(c, [&](u32 i) { ents.push_back(i); }) && ents.empty());
  w.destroy(a);                                                // destroy: remove de todos os componentes + evento de entidade
  CHECK(collectChanged<Pos>(w, c, got) && got.size() == 1);
  CHECK(collectChanged<Vel>(w, c, got) && got.size() == 1);
  CHECK(w.entitiesChangedSince(c, [&](u32 i) { ents.push_back(i); }) && ents.size() == 1 && ents[0] == a.index);
  c = w.changeMark(); ents.clear();
  const Entity b = w.create();                                 // create (reaproveita o indice)
  CHECK(w.entitiesChangedSince(c, [&](u32 i) { ents.push_back(i); }) && ents.size() == 1 && ents[0] == b.index);
  c = w.changeMark(); ents.clear();
  w.setDormant(b, true);                                       // dormencia
  CHECK(w.entitiesChangedSince(c, [&](u32 i) { ents.push_back(i); }) && ents.size() == 1);
}

TEST(ecs_change_tracking_bulk_access_reports_not_enumerable) {
  World w;
  for (int i = 0; i < 10; ++i) { Entity e = w.create(); w.add<Pos>(e, 0.f, 0.f); w.add<Vel>(e, 0.f, 0.f); }
  const u64 c = w.changeMark();
  std::vector<u32> got;
  w.each<Pos>([](Entity, Pos& p) { p.x += 1.f; });             // mutavel sobre poucas entidades: marca so as visitadas
  CHECK(collectChanged<Pos>(w, c, got) && got.size() == 10);
  w.each<Vel, Pos>([](Entity, Vel&, Pos&) {});               // so os visitados contam, e Vel tambem foi tocado
  CHECK(collectChanged<Vel>(w, c, got) && got.size() == 10);
  const u64 cBig = w.changeMark();
  for (int i = 0; i < 3000; ++i) { Entity e = w.create(); w.add<Vel>(e, 0.f, 0.f); }   // acima do limite de each por entidade
  const u64 cBig2 = w.changeMark();
  w.each<Vel>([](Entity, Vel&) {});                            // mutavel sobre MUITAS entidades: escrita em massa
  CHECK(!collectChanged<Vel>(w, cBig2, got));                  // consumidor tem que varrer tudo
  (void)cBig;
  w.changeMark();
  w.each<Pos>([](Entity, Pos&) {});
  w.each<Pos, Vel>([](Entity, Pos&, Vel&) {});
  const u64 cP = w.changeMark();
  CHECK(collectChanged<Pos>(w, cP, got) && got.empty());
  w.eachRead<Vel>([](Entity, const Vel&) {});                  // leitura em massa nao conta
  CHECK(collectChanged<Vel>(w, cP, got) && got.empty());
  const u64 c2 = w.changeMark();
  CHECK(collectChanged<Pos>(w, c2, got) && got.empty());      // apos o novo carimbo, volta a enumerar
  w.forEachDense<Vel>([](Entity, Vel&) {});
  w.parallelEachDense<Pos>([](Entity, Pos&) {});
  CHECK(!collectChanged<Vel>(w, c2, got) && !collectChanged<Pos>(w, c2, got));
}

TEST(ecs_change_tracking_window_rotation_and_lost_cursor) {
  World w;
  std::vector<Entity> es;
  for (int i = 0; i < 20000; ++i) { es.push_back(w.create()); w.add<Pos>(es.back(), 0.f, 0.f); }
  const u64 stale = w.changeMark();
  std::vector<u32> got;
  // Cursor que acompanha o ritmo: marcas a cada "quadro", poucas entidades por quadro, muitas janelas giradas: sempre enumera, sem perder nada.
  u64 cursor = stale;
  std::size_t seen = 0;
  for (int frame = 0; frame < 200; ++frame) {
    const u64 mark = w.changeMark();
    const bool ok = collectChanged<Pos>(w, cursor, got);
    CHECK(ok);
    seen += got.size();
    cursor = mark;
    w.get<Pos>(es[static_cast<std::size_t>(frame) * 7])->x += 1.f;   // 1 entidade por quadro, sempre diferente
  }
  CHECK(seen == 199);                                          // cada mudanca vista exatamente uma vez
  // Cursor parado muito tempo: a janela dele foi descartada, o World avisa (varredura completa) em vez de perder mudancas.
  CHECK(!collectChanged<Pos>(w, stale, got));
  // Muitas entidades distintas num quadro so (acima do limite da janela): tambem avisa, nunca devolve lista incompleta.
  const u64 c = w.changeMark();
  for (auto& e : es) w.get<Pos>(e)->y = 1.f;
  const bool ok = collectChanged<Pos>(w, c, got);
  CHECK(!ok || got.size() == es.size());
}

TEST(ecs_change_tracking_parallel_marks_are_complete) {
  World w;
  std::vector<Entity> es;
  for (int i = 0; i < 3000; ++i) { es.push_back(w.create()); w.add<Pos>(es.back(), 0.f, 0.f); }
  const u64 c = w.changeMark();
  tool::parallelFor(es.size(), 64, [&](std::size_t b, std::size_t e) { for (std::size_t k = b; k < e; ++k) if (k % 3 == 0) w.get<Pos>(es[k])->x = 1.f; });
  std::vector<u32> got;
  const bool ok = collectChanged<Pos>(w, c, got);
  CHECK(!ok || got.size() == 1000);                            // ou enumera tudo (sem duplicata) ou pede varredura completa
}

TEST(ecs_recreated_objects_keep_their_order) {
  World w;
  std::vector<Entity> es;
  for (int i = 0; i < 6; ++i) es.push_back(w.create());
  w.destroy(es[1]);                                       // buraco antigo no meio
  for (int i : {0, 2, 3, 4, 5}) w.destroy(es[static_cast<size_t>(i)]);
  w.reuseInOrder();
  for (u32 i = 0; i < 7; ++i) CHECK(w.create().index == i);
}

TEST(audit_ecs_renew_invalid_handle_no_alloc_and_nested_parallel) {
  World w;
  const u64 ep0 = w.structuralEpoch();
  CHECK(w.renew(kNullHandle).isNull());
  CHECK(w.renew(Entity{0xFFFFFFFEu, 123u}).isNull());   // MEM-01: nao tenta alocar 4 bilhoes de entradas
  CHECK(w.structuralEpoch() == ep0);                    // nao suja structuralEpoch em falha
  // JOB-01: parallelFor aninhado nao trava no mutex (executa serial no worker atual)
  std::atomic<int> sum{0};
  tool::parallelFor(64, 8, [&](std::size_t b, std::size_t e) {
    for (std::size_t i = b; i < e; ++i) {
      tool::parallelFor(16, 4, [&](std::size_t ib, std::size_t ie) { sum.fetch_add(static_cast<int>(ie - ib), std::memory_order_relaxed); });
    }
  });
  CHECK(sum.load() == 64 * 16);
}

TEST(ecs_for_each_dense_bounds_safe_on_destroy) {
  World w;
  for (int i = 0; i < 8; ++i) { const Entity e = w.create(); w.add<Pos>(e, static_cast<f32>(i), 0.f); }
  w.forEachDense<Pos>([&](Entity e, Pos&) { w.destroy(e); });
  CHECK(w.storageCount<Pos>() < 8);
}

TEST(change_tracker_configurable_limit_and_telemetry) {
  World w;
  std::vector<Entity> ents;
  ents.reserve(5000);
  for (int i = 0; i < 5000; ++i) {
    const Entity e = w.create();
    w.add<Pos>(e, 0.f, 0.f);
    ents.push_back(e);
  }
  const u64 m0 = w.changeMark();
  for (Entity e : ents) w.get<Pos>(e)->x = 1.f;
  size_t visited = 0;
  CHECK(!w.changedSince<Pos>(m0, [&](u32) { ++visited; }));
  CHECK(w.saturationCount<Pos>() >= 1u);

  const u64 satBefore = w.saturationCount<Pos>();
  w.setChangeLimit<Pos>(16384u);
  const u64 m1 = w.changeMark();
  for (Entity e : ents) w.get<Pos>(e)->x = 2.f;
  visited = 0;
  CHECK(w.changedSince<Pos>(m1, [&](u32) { ++visited; }));
  CHECK(visited == ents.size());
  CHECK(w.saturationCount<Pos>() == satBefore);
}

TEST(ecs_many_spheres_stress_no_crash) {
  World w;
  std::vector<Entity> ents;
  ents.reserve(2000);
  for (int i = 0; i < 2000; ++i) {
    const Entity e = w.create();
    w.add<Pos>(e, static_cast<f32>(i), static_cast<f32>(i) * 0.5f);
    w.add<Vel>(e, 1.f, -1.f);
    ents.push_back(e);
  }
  int iterCount = 0;
  w.each<Pos, Vel>([&](Entity, Pos& p, const Vel& v) {
    p.x += v.x;
    p.y += v.y;
    ++iterCount;
  });
  CHECK(iterCount == 2000);

  // Remove 50% (indices pares = 1000 entidades) e verifica handles antigos invalidados.
  std::vector<Entity> removed;
  removed.reserve(1000);
  for (size_t i = 0; i < ents.size(); i += 2) {
    removed.push_back(ents[i]);
    CHECK(w.destroy(ents[i]));
    CHECK(!w.alive(ents[i]));
    CHECK(w.get<Pos>(ents[i]) == nullptr);
  }
  for (size_t i = 1; i < ents.size(); i += 2) {
    CHECK(w.alive(ents[i]));
    CHECK(w.get<Pos>(ents[i])->x == static_cast<f32>(i) + 1.f);
  }

  // Recria 1000 entidades reutilizando slots/geracoes sem corromper componentes.
  for (size_t i = 0; i < 1000; ++i) {
    const Entity n = w.create();
    CHECK(w.alive(n));
    CHECK(!w.has<Pos>(n));
    CHECK(!w.has<Vel>(n));
    CHECK(n.generation != removed[i].generation || n.index != removed[i].index);
    w.add<Pos>(n, static_cast<f32>(i) * 2.f, 0.f);
  }
  int posCount = 0;
  w.each<Pos>([&](Entity, Pos&) { ++posCount; });
  CHECK(posCount == 2000);
}
