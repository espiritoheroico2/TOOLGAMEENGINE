// Correcao de cor (color_grade.hpp) aplicada pelo pos-processamento da CPU.
#include "test.hpp"
#include "tool/render/postfx.hpp"

#include <limits>
#include <vector>

using namespace tool;

namespace {
std::vector<u8> ramp() {
  std::vector<u8> px(16 * 16 * 4);
  for (int i = 0; i < 256; ++i) { u8* p = px.data() + i * 4; p[0] = p[1] = p[2] = static_cast<u8>(i); p[3] = 255; }
  return px;
}
std::vector<u8> graded(const ColorGrade& g) {
  PostFx fx; fx.enabled = true; fx.grade = g;
  std::vector<u8> px = ramp(); applyPostFx(px.data(), 16, 16, fx); return px;
}
const u8* at(const std::vector<u8>& px, int level) { return px.data() + level * 4; }
}  // namespace

TEST(color_grade_neutral_keeps_the_image) {
  PostFx fx; fx.enabled = true;
  CHECK(!fx.active());
  CHECK(graded(ColorGrade{}) == ramp());
  fx.sharpen = 0.f; fx.exposure = 0.5f;   // outro efeito ligado: a curva neutra nao pode mexer
  std::vector<u8> a = ramp(); applyPostFx(a.data(), 16, 16, fx);
  CHECK(at(a, 100)[0] == at(a, 100)[1] && at(a, 100)[1] == at(a, 100)[2]);
}

TEST(color_grade_temperature_and_tint_move_the_right_channels) {
  ColorGrade warm; warm.temperature = 1.f;
  const auto w = graded(warm);
  CHECK(at(w, 128)[0] == 160 && at(w, 128)[1] == 128 && at(w, 128)[2] == 96);
  ColorGrade magenta; magenta.greenMagenta = 1.f;
  const auto m = graded(magenta);
  CHECK(at(m, 128)[0] == 128 && at(m, 128)[1] == 96 && at(m, 128)[2] == 128);
}

TEST(color_grade_each_range_acts_where_it_should) {
  ColorGrade lift; lift.lift[2] = 0.2f;
  const auto s = graded(lift);
  CHECK(at(s, 0)[2] == 51 && at(s, 0)[0] == 0 && at(s, 255)[2] == 255);   // sombra sobe, branco fica
  ColorGrade mid; mid.gamma[1] = 2.f;
  const auto g = graded(mid);
  CHECK(at(g, 0)[1] == 0 && at(g, 255)[1] == 255 && at(g, 64)[1] > 120);
  ColorGrade gain; gain.gain[0] = 0.5f;
  const auto h = graded(gain);
  CHECK(at(h, 255)[0] == 128 && at(h, 0)[0] == 0);
}

TEST(color_grade_bad_numbers_become_neutral) {
  ColorGrade g; g.temperature = std::numeric_limits<float>::quiet_NaN(); g.gamma[0] = 0.f; g.gain[1] = std::numeric_limits<float>::infinity();
  const ColorGrade c = g.clamped();
  CHECK(c.temperature == 0.f && c.gamma[0] == 0.2f && c.gain[1] == 1.f);
}

TEST(color_grade_camera_adds_to_the_scene) {
  PostFx scene, cam; scene.enabled = cam.enabled = true;
  scene.grade.temperature = 0.2f; cam.grade.temperature = 0.3f; scene.grade.gain[0] = 2.f; cam.grade.gain[0] = 0.5f;
  const PostFx sum = combinePostFx(scene, cam);
  CHECK(sum.grade.temperature == 0.5f && sum.grade.gain[0] == 1.f);
  cam.additive = false;
  CHECK(combinePostFx(scene, cam).grade.temperature == 0.3f);
}
