// Tabela de normais por triangulo do ray tracing por hardware (auditoria externa, processo 121).
#include <cmath>
#include <vector>

#include "test.hpp"
#include "tool/render/rt_triangle_normals.hpp"

using namespace tool;
using tool::render::RtTriangleNormals;

TEST(rt_triangle_normal_survives_packing_in_every_octant) {
  for (int sx : {-1, 1}) for (int sy : {-1, 1}) for (int sz : {-1, 1}) {
    const Vec3 want = normalize(Vec3{0.3f * sx, 0.5f * sy, 0.8f * sz});
    const Vec3 side = normalize(cross(want, Vec3{1.f, 0.f, 0.f}));
    const Vec3 got = RtTriangleNormals::unpack(RtTriangleNormals::pack({}, side, cross(want, side)));
    CHECK(dot(got, want) > 0.99999f);
  }
  // Os eixos caem nas dobras do octaedro.
  CHECK(RtTriangleNormals::unpack(RtTriangleNormals::pack({}, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f})).z > 0.9999f);
  CHECK(RtTriangleNormals::unpack(RtTriangleNormals::pack({}, {0.f, 1.f, 0.f}, {1.f, 0.f, 0.f})).z < -0.9999f);
}

TEST(rt_triangle_normals_mark_bad_triangles) {
  const std::vector<Vec3> pos{{0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}};
  const std::vector<u32> idx{0, 1, 2, 0, 1, 1, 0, 1, 9};
  std::vector<u32> out;
  RtTriangleNormals::append(out, pos, idx);
  CHECK(out.size() == 3u);
  if (out.size() != 3u) return;
  CHECK(out[0] != RtTriangleNormals::kDegenerate);
  CHECK(out[1] == RtTriangleNormals::kDegenerate);   // sem area
  CHECK(out[2] == RtTriangleNormals::kDegenerate);   // indice fora da malha
}

TEST(rt_triangle_normals_store_each_mesh_once) {
  RtTriangleNormals t;
  int fills = 0;
  const auto mesh = [&](u32 n) { return [&fills, n](std::vector<u32>& o) { ++fills; o.insert(o.end(), n, 7u); }; };
  CHECK(t.offsetOf(1, mesh(4)) == 0u);
  CHECK(t.offsetOf(2, mesh(3)) == 4u);
  CHECK(t.offsetOf(1, mesh(4)) == 0u && fills == 2);
  CHECK(t.offsetOf(3, mesh(0)) == RtTriangleNormals::kNoOffset);
  CHECK(t.firstDirty() == 0u);
  t.markUploaded();
  CHECK(t.offsetOf(4, mesh(2)) == 7u);
  CHECK(t.firstDirty() == 7u && t.data().size() == 9u);   // so o trecho novo sobe
}

TEST(rt_triangle_normals_ask_for_reset_when_leftovers_pile_up) {
  RtTriangleNormals t;
  const auto big = [](std::vector<u32>& o) { o.insert(o.end(), 600000u, 7u); };
  (void)t.offsetOf(1, big);
  t.settle();
  CHECK(!t.wantsReset());
  for (u64 k = 2; k <= 4; ++k) (void)t.offsetOf(k, big);
  t.settle();
  CHECK(t.wantsReset());
  t.reset();
  CHECK(!t.wantsReset() && t.data().empty() && t.offsetOf(1, big) == 0u);
}
