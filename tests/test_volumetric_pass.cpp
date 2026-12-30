// Luz volumetrica (volumetric_pass.hpp): o que sobe no cbuffer e os tres desenhos. Sem GPU.
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <thread>

#include "recording_device.hpp"
#include "test.hpp"
#include "tool/render/lighting.hpp"
#include "tool/render/volumetric_pass.hpp"

using namespace tool;
using namespace tool::render;
using tool::testing::PassRig;

namespace {

struct VolRig : PassRig {
  VolumetricPass pass;
  LightFrame light;
  Mat4 view, proj;
  void init() { pass.init(dev, "hlsl", vs, rhi::Format::RGBA8, make()); }
  bool update(u32 csmCount = 0, u32 pointCount = 0) {
    return pass.update(dev, {light, view, proj, Vec3{}, Vec3{0.f, 1.f, 0.f}, 9, 7, csmCount, pointCount});
  }
  // Como o renderer: toda vaga sem mapa recebe a textura branca, e os dois cbuffers de sombra existem sempre.
  VolumetricPass::Images images(u32 w = 8, u32 h = 8) {
    const rhi::TextureId white = tex(rhi::Format::RGBA8, 1, 1);
    return {tex(rhi::Format::RGBA16F, w, h), tex(rhi::Format::RGBA8, w, h), {white, white, white, white}, {white, white, white, white}};
  }
  VolumetricPass::Shadows shadows() {
    return {dev.createBuffer({16, rhi::BufferUsage::Uniform, true}, nullptr), dev.createBuffer({16, rhi::BufferUsage::Uniform, true}, nullptr)};
  }
  template <class T> T at(size_t byte) const {
    T v{};
    std::memcpy(&v, dev.uploads.back().bytes.data() + byte, sizeof v);
    return v;
  }
};

// Posicoes no VolCB (volumetric.hlsl).
constexpr size_t kCamW = 12, kSunToW = 96 + 12, kLocal0Shadow = 144 + 64;

}  // namespace

TEST(volumetric_pass_update_is_off_without_any_beam) {
  VolRig r; r.init();
  CHECK(r.pass.ready());
  CHECK(!r.update() && r.dev.uploads.empty());
  // Sem feixe o relogio nao anda: a primeira fase depois dele ainda e zero.
  std::this_thread::sleep_for(std::chrono::milliseconds(5));
  r.light.volSunOn = true;
  CHECK(r.update() && r.dev.uploads.size() == 1 && r.dev.uploads[0].bytes.size() == 800);
  CHECK(r.at<f32>(kCamW) == 0.f);
}

TEST(volumetric_pass_runs_march_blur_apply) {
  VolRig r; r.init();
  r.light.volSunOn = true;
  CHECK(r.update());
  const VolumetricPass::Images im = r.images(9, 7);
  const rhi::TextureId out = r.pass.run(r.dev, im, r.shadows(), r.tri, 9, 7);
  CHECK(r.dev.passes.size() == 3 && !out.isNull() && out != im.source);
  if (r.dev.passes.size() == 3) {
    const auto& p = r.dev.passes;
    CHECK(r.dev.desc(p[0].target).width == 5 && r.dev.desc(p[0].target).height == 4);
    CHECK(r.dev.desc(p[1].target).width == 5 && r.dev.desc(p[1].target).height == 4);
    CHECK(p[2].target == out && r.dev.desc(out).width == 9 && r.dev.desc(out).height == 7);
    CHECK(p[0].draws[0].pipeline == "volmarch" && p[1].draws[0].pipeline == "volblur" && p[2].draws[0].pipeline == "volapply");
    CHECK((p[0].clear == std::array<f32, 4>{0.f, 0.f, 0.f, 0.f}) && (p[1].clear == p[0].clear));
    CHECK((p[2].clear == std::array<f32, 4>{0.f, 0.f, 0.f, 1.f}));
    CHECK(p[0].draws[0].tex[0] == im.gbuf && p[1].draws[0].tex[0] == p[0].target);
    CHECK(p[2].draws[0].tex[0] == im.gbuf && p[2].draws[0].tex[1] == im.source && p[2].draws[0].tex[2] == p[1].target);
  }
  CHECK(r.draws() == 0);
  CHECK(r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0);
}

TEST(volumetric_pass_binds_shadow_maps_in_order) {
  VolRig r; r.init();
  r.light.volSunOn = true;
  CHECK(r.update());
  VolumetricPass::Images im = r.images();
  for (u32 k = 0; k < 4; ++k) { im.csm[k] = r.tex(rhi::Format::R32F); im.point[k] = r.tex(rhi::Format::R32F); }
  const VolumetricPass::Shadows sh = r.shadows();
  r.pass.run(r.dev, im, sh, r.tri, 8, 8);
  CHECK(!r.dev.passes.empty() && !r.dev.passes[0].draws.empty());
  if (!r.dev.passes.empty() && !r.dev.passes[0].draws.empty()) {
    const auto& d = r.dev.passes[0].draws[0];
    for (u32 k = 0; k < 4; ++k) CHECK(d.tex[1 + k] == im.csm[k] && d.tex[5 + k] == im.point[k]);
    CHECK(d.uniform[0] == r.dev.uploads.back().buffer && d.uniform[1] == sh.csm && d.uniform[2] == sh.point);
  }
  CHECK(r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0);
}

TEST(volumetric_pass_stops_the_sun_at_the_last_cascade) {
  VolRig r; r.init();
  r.light.volSunOn = true;
  r.light.volSun.distance = 60.f;
  r.light.csm.gpu.cascades[0].splitFar = 10.f;
  CHECK(r.update(1) && r.at<f32>(kSunToW) == 10.f);
  CHECK(r.update(0) && r.at<f32>(kSunToW) == 60.f);
}

TEST(volumetric_pass_ignores_a_local_shadow_slot_without_map) {
  VolRig r; r.init();
  VolumetricLocal l; l.shadowSlot = 2;
  r.light.volLocals = {l};
  CHECK(r.update(0, 1) && r.at<u32>(kLocal0Shadow) == 0 && r.at<u32>(kLocal0Shadow + 4) == 0);
  CHECK(r.update(0, 3) && r.at<u32>(kLocal0Shadow) == 2 && r.at<u32>(kLocal0Shadow + 4) == 1);
}

TEST(volumetric_pass_declares_three_live_passes) {
  RenderGraph g;
  const VolumetricPass::Bits b{1, 2, 4, 8, 16};
  VolumetricPass::declare(g, b);
  const auto p = g.compile(b.gbuf | b.source, b.out);
  CHECK(g.size() == 3 && p.ok() && p.runs(0) && p.runs(1) && p.runs(2));
}

TEST(volumetric_pass_release_frees_everything_and_restarts_the_phase) {
  VolRig r;
  r.light.volSunOn = true;
  const VolumetricPass::Images im = r.images();
  const VolumetricPass::Shadows sh = r.shadows();
  const size_t before = r.dev.liveResources();
  r.init(); r.init();   // repetir init nao vaza
  r.update();
  std::this_thread::sleep_for(std::chrono::milliseconds(5));
  r.update();
  CHECK(r.at<f32>(kCamW) > 0.f);
  r.pass.run(r.dev, im, sh, r.tri, 8, 8);
  r.pass.release(r.dev); r.pass.release(r.dev);
  CHECK(!r.pass.ready() && r.dev.liveResources() == before);
  r.init();
  CHECK(r.update() && r.at<f32>(kCamW) == 0.f);
  r.pass.release(r.dev);
  r.dev.failTextures = true;
  r.init(); r.update();
  const size_t passes = r.dev.passes.size();
  CHECK(r.pass.run(r.dev, im, sh, r.tri, 8, 8).isNull() && r.dev.passes.size() == passes);
  CHECK(r.dev.formatMismatches() == 0 && r.dev.storageUploadsInPass() == 0);
}

TEST(volumetric_fixed_dt_env_is_read_once) {
  const double before = detail::resolveFixedDtSeconds(-1.0);
#ifdef _WIN32
  _putenv_s("TOOL_FIXED_DT", "0.125");
  const double after = detail::resolveFixedDtSeconds(-1.0);
  _putenv_s("TOOL_FIXED_DT", "");
#else
  setenv("TOOL_FIXED_DT", "0.125", 1);
  const double after = detail::resolveFixedDtSeconds(-1.0);
  unsetenv("TOOL_FIXED_DT");
#endif
  CHECK(after == before);
  CHECK(detail::resolveFixedDtSeconds(0.25) == 0.25);
}

namespace {
// Restaura o passo fixo anterior ao sair, mesmo se um CHECK falhar.
struct FixedDtScope {
  double prev;
  explicit FixedDtScope(double dt) : prev(detail::volumetricFixedDtOverride(dt)) {}
  ~FixedDtScope() { detail::volumetricFixedDtOverride(prev); }
};
// Soma dt de n quadros com uma pausa real entre eles: so passo fixo deixa a soma igual.
double clockPhase(int frames) {
  std::chrono::steady_clock::time_point last{};
  double phase = 0.0;
  for (int i = 0; i < frames; ++i) {
    phase += detail::stepVolumetricClock(last);
    std::this_thread::sleep_for(std::chrono::milliseconds(3));
  }
  return phase;
}
}  // namespace

TEST(volumetric_clock_fixed_dt_gives_same_phase) {
  FixedDtScope fixed(1.0 / 60.0);
  const double a = clockPhase(6);
  const double b = clockPhase(6);
  CHECK(a == b);
  CHECK(std::fabs(a - 5.0 / 60.0) < 1e-12);   // 1o quadro fase 0; os 5 seguintes avancam o passo fixo
}
