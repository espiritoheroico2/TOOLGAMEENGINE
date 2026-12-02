#include "test.hpp"
#include "tool/render/probe_atlas.hpp"

#include <cmath>
#include <cstdlib>

using namespace tool;
using namespace tool::render;

// A face de cada direcao e o texel do atlas devem bater com a projecao real da camera daquela face: se o calculo
// do shader (pbr.hlsl) usa a mesma base, a reflexo cai no pixel certo.
TEST(probe_atlas_texel_matches_face_camera_projection) {
  const u32 S = 64;
  const Vec3 eye{2.f, -1.f, 3.f};
  std::srand(7);
  int checked = 0;
  for (int n = 0; n < 2000; ++n) {
    Vec3 d{static_cast<f32>(std::rand() % 2001 - 1000), static_cast<f32>(std::rand() % 2001 - 1000), static_cast<f32>(std::rand() % 2001 - 1000)};
    if (length(d) < 1e-3f) continue;
    d = normalize(d);
    const u32 f = probe::faceOf(d);
    const Camera cam = probe::faceCamera(eye, f, 0.05f, 100.f);
    const Mat4 vp = cam.projection(1.f, 1.f, false) * Mat4::lookAt(cam.eye, cam.target, cam.up);
    const Vec4 clip = vp.mul({eye.x + d.x, eye.y + d.y, eye.z + d.z, 1.f});
    if (clip.w <= 1e-4f) continue;
    const f32 nx = clip.x / clip.w, ny = clip.y / clip.w;
    if (std::fabs(nx) > 1.f || std::fabs(ny) > 1.f) continue;   // fora da face (nao deveria ocorrer para a face escolhida)
    u32 px = 0, py = 0;
    probe::atlasTexel(d, S, px, py);
    const f32 ex = static_cast<f32>((f % probe::kCols) * S) + (0.5f + 0.5f * nx) * static_cast<f32>(S);
    const f32 ey = static_cast<f32>((f / probe::kCols) * S) + (0.5f - 0.5f * ny) * static_cast<f32>(S);
    CHECK(std::fabs(static_cast<f32>(px) - ex) <= 1.f);
    CHECK(std::fabs(static_cast<f32>(py) - ey) <= 1.f);
    ++checked;
  }
  CHECK(checked > 1500);   // quase todas as direcoes caem dentro da face escolhida
}

TEST(probe_atlas_major_axis_selects_expected_face) {
  CHECK(probe::faceOf({1.f, 0.1f, 0.1f}) == 0);    // +X
  CHECK(probe::faceOf({-1.f, 0.f, 0.f}) == 1);     // -X
  CHECK(probe::faceOf({0.f, 1.f, 0.f}) == 2);      // +Y
  CHECK(probe::faceOf({0.f, -1.f, 0.f}) == 3);     // -Y
  CHECK(probe::faceOf({0.f, 0.f, 1.f}) == 4);      // +Z
  CHECK(probe::faceOf({0.f, 0.f, -1.f}) == 5);     // -Z
}

TEST(probe_atlas_faces_fill_the_atlas_grid) {
  // Cada face ocupa a sua celula 3 x 2: o centro de cada face cai dentro da celula dela.
  const u32 S = 32;
  for (u32 f = 0; f < probe::kFaces; ++f) {
    u32 px = 0, py = 0;
    probe::atlasTexel(probe::faceBasis(f).forward, S, px, py);
    CHECK(px / S == f % probe::kCols);
    CHECK(py / S == f / probe::kCols);
  }
}
