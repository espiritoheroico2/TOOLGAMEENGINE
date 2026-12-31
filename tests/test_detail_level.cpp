// Nivel de detalhe por distancia (processo 124).
#include "test.hpp"
#include "tool/scene/detail_level.hpp"

#include <cmath>
#include <limits>

using namespace tool::scene;

TEST(detail_level_follows_the_distance) {
  const DetailLevelComp c;
  CHECK(detailLevelFor(c, 0.f, DetailLevel::Near) == DetailLevel::Near);
  CHECK(detailLevelFor(c, 25.f, DetailLevel::Near) == DetailLevel::Medium);
  CHECK(detailLevelFor(c, 60.f, DetailLevel::Near) == DetailLevel::Far);
}

TEST(detail_level_does_not_flicker_at_the_border) {
  const DetailLevelComp c;
  CHECK(detailLevelFor(c, 58.f, DetailLevel::Far) == DetailLevel::Far);
  CHECK(detailLevelFor(c, 58.f, DetailLevel::Medium) == DetailLevel::Medium);
  CHECK(detailLevelFor(c, 53.f, DetailLevel::Far) == DetailLevel::Medium);
  CHECK(detailLevelFor(c, 24.f, DetailLevel::Medium) == DetailLevel::Medium);
  CHECK(detailLevelFor(c, 22.f, DetailLevel::Medium) == DetailLevel::Near);
}

TEST(detail_level_bad_values_keep_everything_on) {
  DetailLevelComp c;
  CHECK(detailLevelFor(c, std::numeric_limits<float>::quiet_NaN(), DetailLevel::Far) == DetailLevel::Near);
  c.farDistance = 10.f;                                      // menor que o Medium: vale o maior dos dois
  CHECK(detailLevelFor(c, 20.f, DetailLevel::Near) == DetailLevel::Near);
  CHECK(detailLevelFor(c, 25.f, DetailLevel::Near) == DetailLevel::Far);
  c.enabled = false;
  CHECK(detailLevelFor(c, 500.f, DetailLevel::Far) == DetailLevel::Near);
  c.scriptFar = 0;
  CHECK(scriptEvery(c, DetailLevel::Far) == 1);
}

TEST(detail_script_turns_are_shared_between_frames) {
  int most = 0;
  for (std::uint64_t frame = 0; frame < 6; ++frame) {
    int now = 0;
    for (std::uint32_t i = 0; i < 600; ++i) now += scriptTurn(frame, i, 6) ? 1 : 0;
    most = now > most ? now : most;
  }
  CHECK(most == 100);                                        // 600 objetos, um sexto por quadro
}
