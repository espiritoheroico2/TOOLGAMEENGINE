// FXAA (fxaa_pass.hpp) e pos-processamento (postfx_pass.hpp). Sem GPU: o dispositivo so grava.
#include <array>
#include <cmath>
#include <cstring>

#include "recording_device.hpp"
#include "test.hpp"
#include "tool/render/fxaa_pass.hpp"
#include "tool/render/postfx.hpp"
#include "tool/render/postfx_pass.hpp"

using namespace tool;
using namespace tool::render;
using tool::testing::PassRig;

namespace {
constexpr rhi::Format kColor = rhi::Format::RGBA8;
const std::array<f32, 4> kBlackOpaque{0.f, 0.f, 0.f, 1.f};

template <class Pass> void initPass(Pass& pass, PassRig& r) { pass.init(r.dev, "hlsl", r.vs, kColor, r.make()); }

std::array<f32, 48> uploaded(const PassRig& r) {
  std::array<f32, 48> v{};
  if (r.dev.uploads.size() == 1 && r.dev.uploads[0].bytes.size() == sizeof v) std::memcpy(v.data(), r.dev.uploads[0].bytes.data(), sizeof v);
  return v;
}

std::array<f32, 48> runPostFxAndRead(const PostFx& fx) {
  PassRig r; PostFxPass pass; initPass(pass, r);
  pass.run(r.dev, r.tex(kColor), r.tri, 8, 4, fx);
  CHECK(r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0);
  return uploaded(r);
}
}  // namespace

TEST(fxaa_pass_draws_once_into_its_own_target) {
  PassRig r; FxaaPass pass; initPass(pass, r);
  CHECK(pass.ready());
  const rhi::TextureId src = r.tex(kColor);
  const rhi::TextureId out = pass.run(r.dev, src, r.tri, 8, 4);
  CHECK(!out.isNull() && out.index != src.index);
  CHECK(r.dev.passes.size() == 1 && r.dev.passes[0].draws.size() == 1);
  if (r.dev.passes.size() == 1 && r.dev.passes[0].draws.size() == 1) {
    const auto& d = r.dev.passes[0].draws[0];
    CHECK(d.pipeline == "fxaa" && d.indexCount == 3 && d.tex[0].index == src.index && !d.uniform[0].isNull());
    CHECK(r.dev.passes[0].target.index == out.index && r.dev.passes[0].clear == kBlackOpaque);
    CHECK(r.dev.desc(out).width == 8 && r.dev.desc(out).height == 4 && r.dev.desc(out).format == kColor);
  }
  const std::array<f32, 4> size{8.f, 4.f, 0.125f, 0.25f};
  CHECK(r.dev.uploads.size() == 1 && r.dev.uploads[0].bytes.size() == sizeof size);
  if (r.dev.uploads.size() == 1 && r.dev.uploads[0].bytes.size() == sizeof size)
    CHECK(std::memcmp(r.dev.uploads[0].bytes.data(), size.data(), sizeof size) == 0);
  CHECK(r.draws() == 0);
  CHECK(r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0);
}

TEST(fxaa_pass_reuses_the_target_of_each_size) {
  PassRig r; FxaaPass pass; initPass(pass, r);
  const rhi::TextureId src = r.tex(kColor);
  const rhi::TextureId a = pass.run(r.dev, src, r.tri, 8, 8), b = pass.run(r.dev, src, r.tri, 16, 16);
  const size_t live = r.dev.liveResources();
  const rhi::TextureId c = pass.run(r.dev, src, r.tri, 8, 8);
  CHECK(!a.isNull() && a.index == c.index && a.index != b.index && r.dev.liveResources() == live);
  CHECK(r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0);
}

TEST(fxaa_pass_returns_null_without_a_target) {
  PassRig r; FxaaPass pass; initPass(pass, r);
  const rhi::TextureId src = r.tex(kColor);
  CHECK(pass.run(r.dev, src, r.tri, 0, 8).isNull() && pass.run(r.dev, src, r.tri, 8, 0).isNull());
  CHECK(pass.run(r.dev, kNullHandle, r.tri, 8, 8).isNull());
  r.dev.failTextures = true;
  CHECK(pass.run(r.dev, src, r.tri, 8, 8).isNull());
  CHECK(r.dev.passes.empty() && r.dev.uploads.empty());
  CHECK(r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0);
}

TEST(fxaa_pass_release_frees_everything) {
  PassRig r; FxaaPass pass;
  const rhi::TextureId src = r.tex(kColor);
  const size_t before = r.dev.liveResources();
  for (int again = 0; again < 2; ++again) {
    initPass(pass, r);
    CHECK(!pass.run(r.dev, src, r.tri, 8, 8).isNull());
    pass.release(r.dev);
    pass.release(r.dev);
    CHECK(!pass.ready() && r.dev.liveResources() == before);
  }
  CHECK(pass.run(r.dev, src, r.tri, 8, 8).isNull());
  CHECK(r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0);
}

TEST(postfx_pass_draws_once_into_its_own_target) {
  PassRig r; PostFxPass pass; initPass(pass, r);
  CHECK(pass.ready());
  const rhi::TextureId src = r.tex(kColor);
  const rhi::TextureId out = pass.run(r.dev, src, r.tri, 8, 4, PostFx{});
  CHECK(!out.isNull() && out.index != src.index);
  CHECK(r.dev.passes.size() == 1 && r.dev.passes[0].draws.size() == 1);
  if (r.dev.passes.size() == 1 && r.dev.passes[0].draws.size() == 1) {
    const auto& d = r.dev.passes[0].draws[0];
    CHECK(d.pipeline == "postfx" && d.indexCount == 3 && d.tex[0].index == src.index && !d.uniform[0].isNull());
    CHECK(r.dev.passes[0].clear == kBlackOpaque);
  }
  CHECK(r.draws() == 0);
  CHECK(r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0);
}

TEST(postfx_pass_uploads_every_value) {
  PostFx fx;
  fx.exposure = 1.f;
  auto v = runPostFxAndRead(fx);
  CHECK(v[0] == 8.f && v[1] == 4.f && v[2] == 0.125f && v[3] == 0.25f);
  CHECK(v[4] == 2.f && v[7] == 0.f);

  // Todos os campos ligados, cada um com um valor diferente: pega posicao trocada.
  fx.contrast = 1.1f; fx.saturation = 0.5f; fx.tint[0] = 0.1f; fx.tint[1] = 0.2f; fx.tint[2] = 0.3f; fx.tintStrength = 0.4f;
  fx.vignette = 0.6f; fx.vignetteSize = 0.5f; fx.sharpen = 0.7f; fx.chromatic = 0.5f; fx.chromaticOffset = 6.f;
  fx.grain = 0.8f; fx.grainSize = 3; fx.grainSeed = 42; fx.filterColor[0] = 0.9f; fx.filterColor[1] = 0.8f; fx.filterColor[2] = 0.7f;
  fx.filterStrength = 0.35f; fx.bw = 0.45f; fx.crossStyle = 2; fx.crossSize = 9.f; fx.crossThickness = 4.f; fx.crossGap = 5.f;
  fx.crossColor[0] = 0.15f; fx.crossColor[1] = 0.25f; fx.crossColor[2] = 0.55f; fx.crossAlpha = 0.65f;
  fx.grade.lift[0] = 0.01f; fx.grade.lift[1] = 0.02f; fx.grade.lift[2] = 0.03f; fx.grade.gamma[0] = 0.5f; fx.grade.gamma[1] = 2.f; fx.grade.gamma[2] = 0.25f;
  fx.grade.gain[0] = 1.5f; fx.grade.gain[1] = 1.25f; fx.grade.gain[2] = 0.75f;
  v = runPostFxAndRead(fx);
  const std::array<f32, 48> want{8.f, 4.f, 0.125f, 0.25f,      2.f, 1.1f, 0.5f, 0.4f,         0.1f, 0.2f, 0.3f, 0.6f,
                                 0.25f, 1.f / 1.2f, 0.7f * 0.8f, 0.f,  3.f, 0.8f, 3.f, 42.f,  0.9f, 0.8f, 0.7f, 0.35f,
                                 0.45f, 2.f, 9.f, 4.f,          5.f, 0.65f, 0.f, 0.f,         0.15f, 0.25f, 0.55f, 0.f,
                                 0.01f, 0.02f, 0.03f, 1.f,      1.5f, 1.25f, 0.75f, 0.f,     2.f, 0.5f, 4.f, 0.f};
  CHECK(v == want);
}

TEST(postfx_pass_sends_the_neutral_value_of_what_is_off) {
  PostFx fx;
  fx.saturation = 1.0005f; fx.tintStrength = 0.0005f; fx.vignette = 0.0005f; fx.sharpen = 0.0005f; fx.chromatic = 0.5f; fx.chromaticOffset = 0.f;
  fx.grain = 0.0005f; fx.filterStrength = 0.0005f; fx.bw = 0.0005f; fx.crossStyle = 1; fx.crossAlpha = 0.f;
  const auto v = runPostFxAndRead(fx);
  CHECK(v[6] == 1.f && v[7] == 0.f && v[11] == 0.f && v[14] == 0.f && v[16] == 0.f && v[17] == 0.f);
  CHECK(v[23] == 0.f && v[24] == 0.f && v[25] == 0.f && v[29] == 0.f);
}

TEST(postfx_pass_clamps_out_of_range_settings) {
  PostFx fx;
  fx.grain = 5.f; fx.grainSize = 99; fx.bw = -1.f; fx.crossThickness = std::nanf("");
  const auto v = runPostFxAndRead(fx);
  const PostFx c = fx.clamped();
  CHECK(v[17] == c.grain && v[18] == static_cast<f32>(c.grainSize) && v[24] == 0.f && v[27] == c.crossThickness);
}

TEST(postfx_pass_returns_null_without_a_target) {
  PassRig r; PostFxPass pass; initPass(pass, r);
  const rhi::TextureId src = r.tex(kColor);
  CHECK(pass.run(r.dev, src, r.tri, 0, 8, PostFx{}).isNull() && pass.run(r.dev, src, r.tri, 8, 0, PostFx{}).isNull());
  CHECK(pass.run(r.dev, kNullHandle, r.tri, 8, 8, PostFx{}).isNull());
  r.dev.failTextures = true;
  CHECK(pass.run(r.dev, src, r.tri, 8, 8, PostFx{}).isNull());
  CHECK(r.dev.passes.empty() && r.dev.uploads.empty());
  CHECK(r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0);
}

TEST(postfx_pass_release_frees_everything) {
  PassRig r; PostFxPass pass;
  const rhi::TextureId src = r.tex(kColor);
  const size_t before = r.dev.liveResources();
  for (int again = 0; again < 2; ++again) {
    initPass(pass, r);
    CHECK(!pass.run(r.dev, src, r.tri, 8, 8, PostFx{}).isNull());
    pass.release(r.dev);
    pass.release(r.dev);
    CHECK(!pass.ready() && r.dev.liveResources() == before);
  }
  CHECK(r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0);
}

TEST(post_passes_declare_their_images) {
  RenderGraph g;
  FxaaPass::declare(g, 1, 2);
  PostFxPass::declare(g, 2, 4);
  const auto plan = g.compile(1, 4);
  CHECK(plan.ok() && plan.runs(0) && plan.runs(1) && plan.first[1] == 0 && plan.last[1] == 1);
}
