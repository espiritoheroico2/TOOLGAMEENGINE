#include "test.hpp"
#include "tool/core/handle.hpp"
#include "tool/core/parallel.hpp"
#include "tool/core/tags.hpp"
#include <algorithm>

using namespace tool;

TEST(handle_generation_invalidates_old) {
  HandleAllocator a;
  Handle h1 = a.create();
  CHECK(a.alive(h1));
  CHECK(a.destroy(h1));
  CHECK(!a.alive(h1));
  Handle h2 = a.create(); // reusa o slot
  CHECK(h2.index == h1.index);
  CHECK(h2.generation != h1.generation);
  CHECK(!a.alive(h1));
  CHECK(a.alive(h2));
  CHECK(!a.destroy(h1));
}

TEST(handle_renew_keeps_slot_alive) {
  HandleAllocator a;
  Handle h = a.create();
  Handle r = a.renew(h);
  CHECK(!a.alive(h));
  CHECK(a.alive(r));
  CHECK(a.liveCount() == 1);
}

TEST(tags_intern_and_mask) {
  TagRegistry r;
  TagId a = r.intern("enemy"), b = r.intern("boss");
  CHECK(a != b);
  CHECK(r.intern("enemy") == a);
  CHECK(r.name(b) == "boss");
  TagMask m;
  m.set(a);
  m.set(100);
  CHECK(m.test(a) && m.test(100) && !m.test(b));
  TagMask q;
  q.set(100);
  CHECK(m.containsAll(q));
  m.clear(100);
  CHECK(!m.containsAll(q));
}

TEST(tags_limit_128) {
  TagRegistry r;
  for (u32 i = 0; i < kMaxTags; ++i) CHECK(r.intern("t" + std::to_string(i)) == i);
  CHECK(r.intern("extra") == kInvalidIndex);
}

TEST(tag_registry_find_and_rename) {
  TagRegistry t; const TagId a = t.intern("player"), b = t.intern("enemy");
  CHECK(t.find("player") == a && t.find("nada") == kInvalidIndex && t.size() == 2);
  CHECK(t.rename(a, "jogador") && t.name(a) == "jogador" && t.find("jogador") == a && t.find("player") == kInvalidIndex);
  CHECK(!t.rename(a, "enemy") && !t.rename(a, "") && !t.rename(a, std::string(41, 'x')) && !t.rename(99, "x")); // duplicado/vazio/longo/id invalido
  CHECK(t.name(b) == "enemy" && t.intern("jogador") == a);
}

TEST(thread_budget_reads_setting) {
  CHECK(threadBudget(nullptr, 8) == 8 && threadBudget("", 8) == 8 && threadBudget("1", 8) == 1 && threadBudget("3", 8) == 3);
  CHECK(threadBudget("0", 8) == 8 && threadBudget("-1", 8) == 8 && threadBudget("2x", 8) == 8 && threadBudget("99", 8) == 8 && threadBudget("1", 0) == 1);
  CHECK(ParallelPool::get().threads() == std::min(threadBudget(), ParallelPool::kMaxThreads));
}

TEST(frame_deadline_clamps_and_advances) {
  auto nextDeadline = [](u64& prevDeadline, u64 frameStartNs, u64 nowNs, u64 periodNs) -> u64 {
    if (periodNs == 0) { prevDeadline = 0; return nowNs; }
    const u64 base = (prevDeadline != 0 && frameStartNs >= prevDeadline && frameStartNs - prevDeadline < periodNs) ? prevDeadline : frameStartNs;
    prevDeadline = std::max(base + periodNs, nowNs);
    return prevDeadline;
  };
  u64 dl = 0;
  // fpsLimit == 0: sem espera, zera grade
  CHECK(nextDeadline(dl, 1000, 1200, 0) == 1200 && dl == 0);
  // Grade fixa: 16ms por quadro, avanco sem acumular atraso
  const u64 p = 16000000ull;
  CHECK(nextDeadline(dl, 1000, 2000, p) == 1000 + p);
  CHECK(nextDeadline(dl, 1000 + p + 500, 1000 + p + 900, p) == 1000 + 2 * p);
  // waitUs <= 0 (nowNs ja passou do deadline): devolve nowNs e nao dorme
  CHECK(nextDeadline(dl, 1000 + 2 * p, 1000 + 4 * p, p) == 1000 + 4 * p);
}
