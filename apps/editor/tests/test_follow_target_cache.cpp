// Unit tests for FollowTargetNameCache (follow_target_cache.hpp): O(1) name resolution,
// epoch invalidation on rename/destroy/dormant, and reuse across moving frames.
#include "follow_target_cache.hpp"

#include <cstdio>
#include <string>

namespace {

struct TestName {
  char text[40] = "Object";
};

struct TestTransform {
  float x = 0.f, y = 0.f, z = 0.f;
};

int gRun = 0, gFailed = 0;
void Check(bool ok, const char* expr, int line) {
  ++gRun;
  if (!ok) {
    ++gFailed;
    std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr);
  }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)

TestName makeName(const char* s) {
  TestName n{};
  std::snprintf(n.text, sizeof(n.text), "%s", s);
  return n;
}

}  // namespace

int main() {
  using Cache = editor::FollowTargetNameCache<TestName>;

  // 1) Basic resolution, self-exclusion, and duplicate-name fallback.
  {
    tool::World w;
    const tool::Entity player = w.create();
    w.add<TestName>(player, makeName("Player"));
    w.add<TestTransform>(player, TestTransform{1.f, 2.f, 3.f});

    const tool::Entity agent = w.create();
    w.add<TestName>(agent, makeName("Follower"));

    const tool::Entity solo = w.create();
    w.add<TestName>(solo, makeName("Solo"));

    const tool::Entity dupA = w.create();
    w.add<TestName>(dupA, makeName("Twin"));
    const tool::Entity dupB = w.create();
    w.add<TestName>(dupB, makeName("Twin"));

    Cache cache;
    CHECK(cache.resolve(w, agent, "Player") == player);
    CHECK(cache.rebuildCount() == 1);
    CHECK(cache.resolve(w, agent, "Missing").isNull());
    CHECK(cache.resolve(w, solo, "Solo").isNull());  // never resolves to self
    CHECK(cache.resolve(w, dupA, "Twin") == dupB);   // skips self, picks other entity with same name
    CHECK(cache.resolve(w, dupB, "Twin") == dupA);
    CHECK(cache.rebuildCount() == 1);
  }

  // 2) Invalidation on rename (epochOf<TestName>() change).
  {
    tool::World w;
    const tool::Entity tgt = w.create();
    w.add<TestName>(tgt, makeName("Alpha"));
    const tool::Entity agent = w.create();
    w.add<TestName>(agent, makeName("Agent"));

    Cache cache;
    CHECK(cache.resolve(w, agent, "Alpha") == tgt);
    CHECK(cache.rebuildCount() == 1);

    // Rename via mutable get<TestName>(): bumps epochOf<TestName>().
    TestName* tn = w.get<TestName>(tgt);
    CHECK(tn != nullptr);
    std::snprintf(tn->text, sizeof(tn->text), "Beta");

    CHECK(cache.resolve(w, agent, "Alpha").isNull());
    CHECK(cache.rebuildCount() == 2);
    CHECK(cache.resolve(w, agent, "Beta") == tgt);
    CHECK(cache.rebuildCount() == 2);
  }

  // 3) Invalidation on destroy and dormancy (structuralEpoch() change).
  {
    tool::World w;
    const tool::Entity tgt = w.create();
    w.add<TestName>(tgt, makeName("Target"));
    const tool::Entity agent = w.create();
    w.add<TestName>(agent, makeName("Agent"));

    Cache cache;
    CHECK(cache.resolve(w, agent, "Target") == tgt);
    CHECK(cache.rebuildCount() == 1);

    w.setDormant(tgt, true);
    CHECK(cache.resolve(w, agent, "Target").isNull());
    CHECK(cache.rebuildCount() == 2);

    w.setDormant(tgt, false);
    CHECK(cache.resolve(w, agent, "Target") == tgt);
    CHECK(cache.rebuildCount() == 3);

    w.destroy(tgt);
    const tool::Entity resolved = cache.resolve(w, agent, "Target");
    CHECK(resolved.isNull());
    CHECK(!w.alive(resolved));
    CHECK(cache.rebuildCount() == 4);
  }

  // 4) Multiple agents resolving across many frames while Transforms mutate: only 1 build (O(1) per lookup).
  {
    tool::World w;
    constexpr int kEntities = 1000;
    constexpr int kAgents = 200;
    std::vector<tool::Entity> targets;
    targets.reserve(kEntities);
    for (int i = 0; i < kEntities; ++i) {
      const tool::Entity e = w.create();
      char buf[40];
      std::snprintf(buf, sizeof(buf), "Obj_%d", i);
      w.add<TestName>(e, makeName(buf));
      w.add<TestTransform>(e, TestTransform{static_cast<float>(i), 0.f, 0.f});
      targets.push_back(e);
    }

    std::vector<tool::Entity> agents;
    agents.reserve(kAgents);
    for (int a = 0; a < kAgents; ++a) {
      const tool::Entity ag = w.create();
      char buf[40];
      std::snprintf(buf, sizeof(buf), "Agent_%d", a);
      w.add<TestName>(ag, makeName(buf));
      agents.push_back(ag);
    }

    Cache cache;
    for (int frame = 0; frame < 50; ++frame) {
      for (int i = 0; i < kEntities; ++i) {
        if (auto* tr = w.get<TestTransform>(targets[static_cast<std::size_t>(i)])) {
          tr->x += 0.1f;
        }
      }
      for (int a = 0; a < kAgents; ++a) {
        const int targetIdx = (a * 7) % kEntities;
        char want[40];
        std::snprintf(want, sizeof(want), "Obj_%d", targetIdx);
        const tool::Entity got = cache.resolve(w, agents[static_cast<std::size_t>(a)], want);
        CHECK(got == targets[static_cast<std::size_t>(targetIdx)]);
        CHECK(w.alive(got));
      }
    }
    CHECK(cache.rebuildCount() == 1);
  }

  std::printf("follow target cache: %d/%d checks passed\n", gRun - gFailed, gRun);
  return gFailed == 0 ? 0 : 1;
}
