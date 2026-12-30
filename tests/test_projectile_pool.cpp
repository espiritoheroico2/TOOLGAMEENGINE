#include "test.hpp"
#include "tool/scene/projectile_pool.hpp"

#include <cmath>

TEST(projectile_reuses_slots_without_alloc) {
  tool::scene::ProjectilePool pool(16, false);
  const std::size_t cap0 = pool.capacity();
  const float origin[3]{0.f, 0.f, 0.f};
  const float dir[3]{0.f, 0.f, 1.f};

  for (int i = 0; i < 10; ++i) {
    const auto h = pool.fire(origin, dir, 10.f, 0.5f, 0.2f);
    CHECK(h.valid());
  }
  CHECK(pool.activeCount() == 10);
  pool.step(0.6f, [](std::uint32_t, const float[3]) { return false; });
  CHECK(pool.activeCount() == 0);

  for (int i = 0; i < 10; ++i) {
    const auto h = pool.fire(origin, dir, 10.f, 0.5f, 0.2f);
    CHECK(h.valid());
  }
  CHECK(pool.reusedCount() == 10);
  CHECK(pool.capacity() == cap0);
}

TEST(projectile_respects_max_capacity) {
  tool::scene::ProjectilePool strictPool(4, false);
  const float origin[3]{0.f, 0.f, 0.f};
  const float dir[3]{1.f, 0.f, 0.f};
  for (int i = 0; i < 4; ++i) CHECK(strictPool.spawn(origin, dir, 5.f, 2.f).valid());
  CHECK(!strictPool.spawn(origin, dir, 5.f, 2.f).valid());
  CHECK(strictPool.activeCount() == 4);

  tool::scene::ProjectilePool recyclePool(4, true);
  for (int i = 0; i < 4; ++i) CHECK(recyclePool.spawn(origin, dir, 5.f, 2.f).valid());
  const auto fifth = recyclePool.spawn(origin, dir, 5.f, 2.f);
  CHECK(fifth.valid() && fifth.index == 0);
  CHECK(recyclePool.activeCount() == 4);
}

TEST(projectile_hit_recycles_immediately) {
  tool::scene::ProjectilePool pool(8, false);
  const float origin[3]{0.f, 0.f, 0.f};
  const float dir[3]{0.f, 1.f, 0.f};
  CHECK(pool.fire(origin, dir, 10.f, 5.f).valid());
  CHECK(pool.activeCount() == 1);

  pool.step(0.1f, [](std::uint32_t, const float pos[3]) { return pos[1] >= 0.5f; });
  CHECK(pool.activeCount() == 0);
  CHECK(pool.fire(origin, dir, 10.f, 5.f).valid());
  CHECK(pool.reusedCount() == 1);
}

TEST(projectile_old_handle_dies_on_recycle_and_clear) {
  tool::scene::ProjectilePool pool(2, true);
  const float origin[3]{0.f, 0.f, 0.f};
  const float dir[3]{0.f, 0.f, 1.f};
  const auto first = pool.spawn(origin, dir, 5.f, 2.f);
  CHECK(pool.spawn(origin, dir, 5.f, 2.f).valid());
  const auto recycled = pool.spawn(origin, dir, 5.f, 2.f);   // pool cheio: reaproveita um slot ativo
  CHECK(recycled.index == first.index && recycled.generation != first.generation);
  CHECK(pool.slots()[first.index].generation != first.generation);
  pool.clear();
  const auto after = pool.spawn(origin, dir, 5.f, 2.f);
  CHECK(after.index == first.index);
  CHECK(after.generation != first.generation && after.generation != recycled.generation);
}
