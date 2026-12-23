// Oclusao ambiente (ao_pass.hpp): o que SSAO e GTAO desenham, sem GPU.
#include <cstring>

#include "recording_device.hpp"
#include "test.hpp"
#include "tool/render/ao_pass.hpp"

using namespace tool;
using namespace tool::render;
using tool::testing::PassRig;
using Method = AoPass::Method;

namespace {

PassStats& stat(PassRig& r, RenderPassId id) { return r.stats.passes[static_cast<std::size_t>(id)]; }

Mat4 testProj() {   // nao simetrica, para a transposicao aparecer
  Mat4 p;
  for (int c = 0; c < 4; ++c) for (int q = 0; q < 4; ++q) p.m[c][q] = static_cast<f32>(1 + c * 4 + q);
  return p;
}

struct AoRig : PassRig {
  AoPass pass;
  AoPass::Images img{tex(rhi::Format::RGBA16F), tex(rhi::Format::R8), tex(rhi::Format::R8)};
  void init() { pass.initSsao(dev, "ssao", vs, make()); pass.initGtao(dev, "gtao", vs, make()); }
  bool run(Method m) { return pass.run(dev, m, img, tri, 8, 8, stats); }
  bool clean() const { return dev.formatMismatches() == 0 && dev.storageUploadsInPass() == 0; }
};

}  // namespace

TEST(ao_pass_ssao_draws_raw_then_blur) {
  AoRig r; r.init();
  CHECK(r.pass.ssaoReady());
  CHECK(r.run(Method::Ssao));
  CHECK(r.dev.passes.size() == 2 && r.dev.passes[0].draws.size() == 1 && r.dev.passes[1].draws.size() == 1);
  if (r.dev.passes.size() != 2 || r.dev.passes[0].draws.empty() || r.dev.passes[1].draws.empty()) return;
  const auto& a = r.dev.passes[0];
  const auto& b = r.dev.passes[1];
  CHECK(a.target == r.img.raw && b.target == r.img.out);
  for (f32 v : a.clear) CHECK(v == 1.f);
  for (f32 v : b.clear) CHECK(v == 1.f);
  CHECK(a.draws[0].pipeline == "ssao" && b.draws[0].pipeline == "ssaoblur");
  CHECK(a.draws[0].tex[0] == r.img.gbuf && a.draws[0].tex[1].isNull());
  CHECK(b.draws[0].tex[0] == r.img.gbuf && b.draws[0].tex[1] == r.img.raw);
  CHECK(!a.draws[0].uniform[0].isNull() && a.draws[0].uniform[0] == b.draws[0].uniform[0]);
  CHECK(stat(r, RenderPassId::Ssao).drawCalls == 1 && stat(r, RenderPassId::SsaoBlur).drawCalls == 1 && r.draws() == 2);
  CHECK(r.clean());
}

TEST(ao_pass_gtao_runs_half_resolution_then_upsamples) {
  AoRig r; r.init();
  CHECK(r.pass.gtaoReady());
  CHECK(r.run(Method::Gtao));
  CHECK(r.dev.passes.size() == 3);
  if (r.dev.passes.size() != 3 || r.dev.passes[0].draws.empty() || r.dev.passes[1].draws.empty() || r.dev.passes[2].draws.empty()) return;
  const auto& a = r.dev.passes[0];
  const auto& b = r.dev.passes[1];
  const auto& c = r.dev.passes[2];
  for (const auto* p : {&a, &b, &c}) {
    CHECK(p->draws.size() == 1);
    for (f32 v : p->clear) CHECK(v == 0.f);
  }
  CHECK(r.dev.desc(a.target).width == 4 && r.dev.desc(a.target).height == 4 && r.dev.desc(a.target).format == rhi::Format::R8);
  CHECK(r.dev.desc(b.target).width == 4 && a.target != b.target && c.target == r.img.out);
  CHECK(a.draws[0].pipeline == "gtao" && b.draws[0].pipeline == "gtaoblur" && c.draws[0].pipeline == "gtaoup");
  CHECK(a.draws[0].tex[0] == r.img.gbuf && a.draws[0].tex[1].isNull());
  CHECK(b.draws[0].tex[0] == r.img.gbuf && b.draws[0].tex[1] == a.target);
  CHECK(c.draws[0].tex[0] == r.img.gbuf && c.draws[0].tex[1] == b.target);
  CHECK(stat(r, RenderPassId::Ssao).drawCalls == 1 && stat(r, RenderPassId::SsaoBlur).drawCalls == 2 && r.draws() == 3);
  const size_t live = r.dev.liveResources();
  CHECK(r.run(Method::Gtao) && r.dev.liveResources() == live);   // alvos de meia resolucao reaproveitados
  CHECK(r.clean());
}

TEST(ao_pass_draws_nothing_when_it_cannot) {
  AoRig r;
  CHECK(!r.pass.ssaoReady() && !r.pass.gtaoReady());
  CHECK(!r.run(Method::Ssao) && !r.run(Method::Gtao));
  r.init();
  r.dev.failTextures = true;
  CHECK(!r.run(Method::Gtao));
  r.img.raw = kNullHandle;
  CHECK(!r.run(Method::Ssao));
  CHECK(r.dev.passes.empty());
  CHECK(r.clean());
}

TEST(ao_pass_update_uploads_the_lightprism_buffers) {
  AoRig r; r.init();
  const Mat4 proj = testProj();
  r.pass.updateSsao(r.dev, {}, proj, 8, 6);
  r.pass.updateGtao(r.dev, {}, proj, 8, 6);
  float t[4][4];
  for (int q = 0; q < 4; ++q) for (int c = 0; c < 4; ++c) t[q][c] = proj.m[c][q];
  const auto s = LightPrism::Ssao::MakeSsaoGPU({}, 8, 6, t);
  const auto g = LightPrism::Gtao::MakeGtaoGPU({}, 8, 6, proj.m[0][0], proj.m[1][1]);
  CHECK(r.dev.uploads.size() == 2);
  if (r.dev.uploads.size() != 2) return;
  CHECK(r.dev.uploads[0].bytes.size() == sizeof s && std::memcmp(r.dev.uploads[0].bytes.data(), &s, sizeof s) == 0);
  CHECK(r.dev.uploads[1].bytes.size() == sizeof g && std::memcmp(r.dev.uploads[1].bytes.data(), &g, sizeof g) == 0);
  CHECK(r.clean());
}

TEST(ao_pass_declares_its_chain_in_the_graph) {
  const AoPass::Bits b{1, 2, 4, 8};
  RenderGraph s; AoPass::declare(s, Method::Ssao, b);
  const auto ps = s.compile(1, 8);
  CHECK(s.size() == 2 && ps.ok() && ps.runs(0) && ps.runs(1) && ps.first[1] == 0 && ps.last[1] == 1);
  CHECK(ps.first[2] == RenderGraph::kNoPass);
  RenderGraph g; AoPass::declare(g, Method::Gtao, b);
  const auto pg = g.compile(1, 8);
  CHECK(g.size() == 3 && pg.ok() && pg.runs(0) && pg.runs(1) && pg.runs(2));
  CHECK(pg.first[1] == 0 && pg.last[1] == 1 && pg.first[2] == 1 && pg.last[2] == 2);
}

TEST(ao_pass_release_frees_everything_and_can_repeat) {
  AoRig r;
  const size_t before = r.dev.liveResources();
  r.init();
  CHECK(r.run(Method::Gtao));
  r.pass.release(r.dev);
  CHECK(r.dev.liveResources() == before && !r.pass.ssaoReady() && !r.pass.gtaoReady());
  r.pass.release(r.dev);
  r.init();
  CHECK(r.pass.ssaoReady() && r.pass.gtaoReady());
  r.pass.release(r.dev);
  CHECK(r.dev.liveResources() == before);
  CHECK(r.clean());
}
