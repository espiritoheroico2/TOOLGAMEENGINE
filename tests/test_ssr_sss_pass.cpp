// Passes de SSR e SSS separavel, conferidos num dispositivo que grava os comandos.
#include <cstring>

#include "test.hpp"
#include "recording_device.hpp"
#include "tool/render/ssr_pass.hpp"
#include "tool/render/sss_pass.hpp"

using namespace tool;
using tool::testing::PassRig;

namespace {

constexpr rhi::Format kColor = rhi::Format::RGBA8;
constexpr rhi::Format kHdr = rhi::Format::RGBA16F;
const std::array<f32, 4> kZero{0.f, 0.f, 0.f, 0.f};

u32 u32At(const std::vector<u8>& b, size_t off) { u32 v = 0; if (off + 4 <= b.size()) std::memcpy(&v, b.data() + off, 4); return v; }
f32 f32At(const std::vector<u8>& b, size_t off) { f32 v = 0; if (off + 4 <= b.size()) std::memcpy(&v, b.data() + off, 4); return v; }
bool clean(const PassRig& r) { return r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0; }

struct SsrRig : PassRig {
  render::SsrPass pass;
  rhi::TextureId gbuf, source, out;
  SsrRig() {
    pass.init(dev, "ssr", vs, kColor, make());
    gbuf = tex(kHdr, 9, 7); source = tex(kColor, 9, 7); out = tex(kColor, 9, 7);
  }
  bool run() { return pass.run(dev, gbuf, source, out, tri, 9, 7, stats); }
};

struct SssRig : PassRig {
  render::SssPass pass;
  render::SssPass::Images img;
  rhi::BufferId vb, ib, identity;
  SssRig() {
    pass.init(dev, "sss", kColor, true, make());
    img = {tex(kHdr, 8, 4), tex(rhi::Format::D32F, 8, 4), tex(kColor, 8, 4), tex(kHdr, 8, 4), tex(kHdr, 8, 4)};
    vb = dev.createBuffer({96, rhi::BufferUsage::Vertex, false}, nullptr);
    ib = dev.createBuffer({12, rhi::BufferUsage::Index, false}, nullptr);
    identity = dev.createBuffer({64, rhi::BufferUsage::Vertex, false}, nullptr);
  }
  render::SssPass::Mask mask(bool doubleSided) const { return {vb, ib, 6, Mat4{}, {1.f, -1.f, 0.5f}, -2.f, doubleSided}; }
  static render::SssPass::View view(bool ortho) { return {Mat4{}, 2.f, 2.f, ortho, 8, 4}; }
  bool run(std::span<const render::SssPass::Mask> m, bool ortho = false) { return pass.run(dev, m, img, view(ortho), identity, tri); }
};

}  // namespace

TEST(ssr_pass_traces_at_half_and_composites_into_out) {
  SsrRig r;
  CHECK(r.pass.ready());
  CHECK(r.run());
  CHECK(r.dev.passes.size() == 2);
  if (r.dev.passes.size() == 2 && r.dev.passes[0].draws.size() == 1 && r.dev.passes[1].draws.size() == 1) {
    const auto& a = r.dev.passes[0]; const auto& b = r.dev.passes[1];
    const rhi::TextureDesc& half = r.dev.desc(a.target);
    CHECK(half.width == 4 && half.height == 3 && half.format == kHdr);
    CHECK(a.draws[0].pipeline == "ssr" && b.draws[0].pipeline == "ssr_comp");
    CHECK(a.draws[0].tex[0] == r.gbuf && a.draws[0].tex[1] == r.source);
    CHECK(b.target == r.out && b.draws[0].tex[2] == a.target);
    CHECK(a.clear == kZero && b.clear == kZero && !a.keep && !b.keep);
    CHECK(!a.draws[0].uniform[0].isNull() && a.draws[0].uniform[0] == b.draws[0].uniform[0]);
  }
  CHECK(r.stats.passes[static_cast<size_t>(render::RenderPassId::Ssr)].drawCalls == 2 && r.draws() == 2);
  CHECK(clean(r));
}

TEST(ssr_pass_clamps_steps) {
  SsrRig r;
  Mat4 proj; proj.m[0][0] = 3.f; proj.m[1][1] = 5.f;
  r.pass.update(r.dev, {0, 30.f, 0.5f, 0.8f, 0.6f, 1.f}, proj, 8, 4);
  r.pass.update(r.dev, {999, 30.f, 0.5f, 0.8f, 0.6f, 1.f}, proj, 8, 4);
  CHECK(r.dev.uploads.size() == 2);
  if (r.dev.uploads.size() == 2) {
    const auto& b = r.dev.uploads[0].bytes;
    CHECK(b.size() == 48);
    CHECK(f32At(b, 0) == 3.f && f32At(b, 4) == 5.f && f32At(b, 8) == 0.125f && f32At(b, 12) == 0.25f);
    CHECK(u32At(b, 16) == 8 && u32At(b, 20) == 4 && u32At(b, 24) == 1);
    CHECK(f32At(b, 28) == 30.f && f32At(b, 32) == 0.5f && f32At(b, 36) == 0.8f && f32At(b, 40) == 0.6f && f32At(b, 44) == 1.f);
    CHECK(u32At(r.dev.uploads[1].bytes, 24) == 64);
  }
  CHECK(clean(r));
}

TEST(ssr_pass_returns_false_without_half_target) {
  SsrRig r;
  r.dev.failTextures = true;
  CHECK(!r.run());
  CHECK(r.dev.passes.empty() && r.draws() == 0);
  CHECK(clean(r));
}

TEST(ssr_pass_release_frees_everything) {
  PassRig r;
  const size_t before = r.dev.liveResources();
  const rhi::TextureId t = r.tex(kColor);
  render::SsrPass pass;
  pass.init(r.dev, "ssr", r.vs, kColor, r.make());
  pass.init(r.dev, "ssr", r.vs, kColor, r.make());   // repetir o init nao vaza
  CHECK(pass.run(r.dev, t, t, t, r.tri, 8, 8, r.stats));
  pass.release(r.dev);
  pass.release(r.dev);
  CHECK(!pass.ready());
  CHECK(r.dev.liveResources() == before + 1);   // so a textura do teste
  CHECK(clean(r));
}

TEST(sss_pass_masks_then_blurs_back_into_color) {
  SssRig r;
  CHECK(r.pass.ready());
  const render::SssPass::Mask m[] = {r.mask(false)};
  CHECK(r.run(m));
  CHECK(r.dev.passes.size() == 3);
  if (r.dev.passes.size() == 3 && r.dev.passes[0].draws.size() == 1 && r.dev.passes[1].draws.size() == 1 && r.dev.passes[2].draws.size() == 1) {
    const auto& a = r.dev.passes[0]; const auto& h = r.dev.passes[1]; const auto& v = r.dev.passes[2];
    CHECK(a.target == r.img.mask && a.depth == r.img.depth && a.clearDepth == rhi::kDepthLoad && a.clear == kZero);
    CHECK(h.target == r.img.tmp && h.draws[0].pipeline == "sss_blur_h" && h.clear == kZero);
    CHECK(h.draws[0].tex[0] == r.img.mask && h.draws[0].tex[1] == r.img.gbuf && h.draws[0].tex[2] == r.img.color);
    CHECK(v.target == r.img.color && v.draws[0].pipeline == "sss_blur_v" && v.clear == kZero);
    CHECK(v.draws[0].tex[0] == r.img.mask && v.draws[0].tex[1] == r.img.gbuf && v.draws[0].tex[2] == r.img.tmp);
    CHECK(a.draws[0].uniform[0] == h.draws[0].uniform[0] && a.draws[0].uniform[0] == v.draws[0].uniform[0]);
  }
  // instancias, depois o cbuffer 3 vezes (mascara, H, V), tudo fora de lista
  CHECK(r.dev.uploads.size() == 4);
  if (r.dev.uploads.size() == 4) {
    const auto& inst = r.dev.uploads[0];
    CHECK(inst.storage && inst.bytes.size() == 80);
    CHECK(f32At(inst.bytes, 64) == 1.f && f32At(inst.bytes, 68) == 0.f && f32At(inst.bytes, 72) == 0.5f && f32At(inst.bytes, 76) == 0.f);
    for (size_t i = 1; i < 4; ++i) CHECK(!r.dev.uploads[i].insidePass && r.dev.uploads[i].bytes.size() == 96);
    const auto& cbh = r.dev.uploads[2].bytes; const auto& cbv = r.dev.uploads[3].bytes;
    CHECK(f32At(cbh, 64) == 8.f && f32At(cbh, 68) == 4.f && f32At(cbh, 72) == 4.f && f32At(cbh, 76) == 0.f);   // 0.5 * 4 * proj11
    CHECK(f32At(cbh, 80) == 1.f && f32At(cbh, 84) == 0.f && f32At(cbv, 80) == 0.f && f32At(cbv, 84) == 1.f);
  }
  CHECK(r.draws() == 0);
  CHECK(clean(r));
}

TEST(sss_pass_uses_pixels_per_unit_in_orthographic_view) {
  SssRig r;
  const render::SssPass::Mask m[] = {r.mask(false)};
  CHECK(r.run(m, true));
  CHECK(r.dev.uploads.size() == 4);
  if (r.dev.uploads.size() == 4) CHECK(f32At(r.dev.uploads[1].bytes, 72) == 2.f && f32At(r.dev.uploads[1].bytes, 76) == 1.f);   // 4 px / altura 2
  CHECK(clean(r));
}

TEST(sss_pass_switches_pipeline_for_double_sided) {
  SssRig r;
  const render::SssPass::Mask m[] = {r.mask(false), r.mask(true)};
  CHECK(r.run(m));
  CHECK(!r.dev.passes.empty() && r.dev.passes[0].draws.size() == 2);
  if (!r.dev.passes.empty() && r.dev.passes[0].draws.size() == 2) {
    const auto& d = r.dev.passes[0].draws;
    CHECK(d[0].pipeline == "sss_mask" && d[1].pipeline == "sss_mask_ds");
    CHECK(d[0].first == 0 && d[1].first == 1 && d[0].instances == 1 && d[1].indexCount == 6);
    CHECK(!d[0].storage.isNull() && d[0].storage == d[1].storage);
    CHECK(!d[1].uniform[0].isNull() && d[0].uniform[0] == d[1].uniform[0]);
  }
  CHECK(clean(r));
}

TEST(sss_pass_draws_nothing_without_masks_or_images) {
  SssRig r;
  const render::SssPass::Mask m[] = {r.mask(false)};
  CHECK(!r.run({}));
  r.img.tmp = kNullHandle;
  CHECK(!r.run(m));
  CHECK(r.dev.passes.empty() && r.dev.uploads.empty());
  CHECK(clean(r));
}

TEST(sss_pass_release_frees_everything) {
  SssRig r;   // ja fez um init: o release abaixo tem de valer tambem depois de repetir
  r.pass.release(r.dev);
  const size_t before = r.dev.liveResources();
  r.pass.init(r.dev, "sss", kColor, false, r.make());
  r.pass.init(r.dev, "sss", kColor, false, r.make());
  const render::SssPass::Mask m[] = {r.mask(true)};
  CHECK(r.run(m));
  r.pass.release(r.dev);
  CHECK(!r.pass.ready());
  CHECK(r.dev.liveResources() == before);
  CHECK(r.run(m) == false);
  r.pass.init(r.dev, "sss", kColor, false, r.make());
  CHECK(r.run(m));   // a capacidade zerou: o buffer de instancias nasce de novo
  CHECK(clean(r));
}

TEST(ssr_pass_declaration_compiles) {
  render::RenderGraph g;
  render::SsrPass::declare(g, {1, 2, 4, 8});
  const auto p = g.compile(1 | 2, 8);
  CHECK(p.ok() && g.size() == 2 && p.alive == 0x3u);
}

TEST(sss_pass_declaration_compiles) {
  render::RenderGraph g;
  render::SssPass::declare(g, {1, 2, 4, 8, 16});
  const auto p = g.compile(1 | 2 | 4, 4);
  CHECK(p.ok() && g.size() == 3 && p.alive == 0x7u);
}
