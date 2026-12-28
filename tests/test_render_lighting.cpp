#include "tool/render/shadow_atlas_adapter.hpp"
#include "test.hpp"
#include "tool/render/lighting.hpp"
#include "tool/render/occlusion.hpp"
#include "LightPrism/Rt/Bvh.hpp"
#include "LightPrism/Rt/ProbeGrid.hpp"
#include "LightPrism/Rt/Restir.hpp"
#include "LightPrism/Rt/RtEffects.hpp"
#include "LightPrism/Reference/Tonemap.hpp"
#include "LightPrism/Shadow/CascadeCache.hpp"
#include "LightPrism/Shadow/ShadowAtlas.hpp"
#include "tool/render/postfx.hpp"
#include "tool/render/bloom.hpp"
#include "tool/render/mipmap.hpp"
#include "tool/render/soft_renderer.hpp"
#include "tool/render/gpu_renderer.hpp"
#include "tool/render/upscale.hpp"
#include "tool/rhi/null_device.hpp"

using namespace tool;
using namespace tool::rhi;

namespace {
struct Quiet { Quiet() { Logger::get().setSink([](LogLevel, std::string_view) {}); debug().reset(); } ~Quiet() { Logger::get().setSink(nullptr); } };
void lightFrame(LightRig& rig, const std::vector<Light>& ls, Vec3 amb, const Camera& cam, u32 w, u32 h) {
  const Mat4 v = Mat4::lookAt(cam.eye, cam.target, cam.up), p = cam.projection(static_cast<f32>(w), static_cast<f32>(h));
  rig.build(ls, amb, cam.eye, v, p.m[0][0], p.m[1][1], cam.nearZ, cam.farZ);
}
}

TEST(rhi_null_sampler_and_mips) {
  Quiet q;
  auto dev = createNullDevice();
  auto smp = dev->createSampler({FilterMode::Anisotropic, AddressMode::Wrap, AddressMode::Wrap, 8});
  CHECK(!smp.isNull());
  const std::uint8_t m0[16] = {}, m1[4] = {};
  const void* subs[2] = {m0, m1};
  auto tex = dev->createTextureMips({2, 2, 2, Format::RGBA8, false}, subs);
  CHECK(!tex.isNull());
  auto rt = dev->createTexture({4, 4, 1, Format::RGBA8, true}, nullptr);
  ShaderDesc sd; sd.bytecode = {1, 2, 3};
  auto vs = dev->createShader(sd), ps = dev->createShader(sd);
  PipelineDesc pd; pd.vs = vs; pd.ps = ps; pd.textureNames = {"AlbedoMap"};
  auto pipe = dev->createPipeline(pd);
  auto cl = dev->beginCommands();
  cl->begin(rt, kNullHandle, 0, 0, 0, 1);
  cl->setPipeline(pipe);
  cl->setTextureSampler(0, tex, smp);
  cl->end();
  dev->submit(*cl);
  dev->destroy(smp);
  dev->destroy(tex);
  CHECK(debug().count(Severity::Error) == 0);
}

TEST(restir_reservoir_layout_and_weighted_merge) {
  static_assert(sizeof(LightPrism::RtReservoir) == 32, "RtReservoir must be 32 bytes");
  static_assert(alignof(LightPrism::RtReservoir) == 16, "RtReservoir must be 16-byte aligned");
  CHECK(sizeof(LightPrism::RtReservoir) == 32);

  // Constant estimator check: two reservoirs sampling f(x)=C with pdf=1 must preserve unbiased W=1 after merge.
  LightPrism::RtReservoir r1, r2;
  const LightPrism::Vec3 radA{2.0f, 4.0f, 1.0f};
  const LightPrism::Vec3 radB{2.0f, 4.0f, 1.0f};
  const float pA = LightPrism::RestirTargetPdf(radA);
  const float pB = LightPrism::RestirTargetPdf(radB);
  CHECK(r1.Update({1.0f, 2.0f, 3.0f}, radA, pA, 0.25f, {0.0f, 1.0f, 0.0f}));
  r1.Finalize(pA);
  CHECK(r2.Update({-2.0f, 1.0f, 4.0f}, radB, pB, 0.75f, {0.0f, 0.0f, 1.0f}));
  r2.Finalize(pB);
  CHECK(r1.M == 1 && r2.M == 1);
  CHECK(std::fabs(r1.weight - 1.0f) < 1e-4f && std::fabs(r2.weight - 1.0f) < 1e-4f);

  LightPrism::RtReservoir merged;
  CHECK(LightPrism::Merge(merged, r1, pA, 0.1f));
  LightPrism::Merge(merged, r2, pB, 0.9f);
  LightPrism::Finalize(merged, LightPrism::RestirTargetPdf(merged.Radiance()));
  CHECK(merged.M == 2);
  CHECK(std::fabs(merged.weight - 1.0f) < 1e-2f);

  // Weighted merge favors high-weight candidate and respects firefly clamp & solid-angle Jacobian.
  LightPrism::RtReservoir lo, hi;
  lo.Update({1.0f, 0.0f, 0.0f}, {0.1f, 0.1f, 0.1f}, 0.1f, 0.0f);
  lo.Finalize(0.1f);
  hi.Update({2.0f, 0.0f, 0.0f}, {10.0f, 10.0f, 10.0f}, 10.0f, 0.0f);
  hi.Finalize(10.0f);
  LightPrism::RtReservoir out;
  LightPrism::Merge(out, lo, 0.1f, 0.0f);
  CHECK(LightPrism::Merge(out, hi, 10.0f, 0.5f)); // 10 / 10.1 > 0.5 -> selects hi
  CHECK(std::fabs(out.hitPos.x - 2.0f) < 1e-4f && out.M == 2);

  const LightPrism::Vec3 clamped = LightPrism::ClampRestirRadiance({100.0f, 50.0f, 25.0f}, 10.0f);
  CHECK(std::fabs(LightPrism::RestirTargetPdf(clamped) - 10.0f) < 1e-3f);
  const float jacSame = LightPrism::ComputeSolidAngleJacobian({0, 0, 0}, {0, 0, 0}, {0, 0, -5}, {0, 0, 1});
  CHECK(std::fabs(jacSame - 1.0f) < 1e-4f);
}

TEST(shadow_atlas_allocates_more_than_four_lights_without_overlap) {
  LightPrism::ShadowAtlas atlas(2048u, 128u);
  std::vector<LightPrism::ShadowLightRequest> reqs;
  // 8 simultaneous local shadow lights spanning close/high-priority to far/low-priority
  for (uint32_t i = 0; i < 8; ++i) {
    reqs.push_back({100u + i, 2.0f + float(i) * 5.0f, i < 2 ? 2.0f : 1.0f, 0u});
  }
  atlas.AllocateFrame(reqs);
  CHECK(atlas.Tiles().size() == 8);
  CHECK(atlas.DroppedCount() == 0);

  // Verify every tile is within [0, 2048], power of 2, and has zero overlap with any other tile.
  const auto& tiles = atlas.Tiles();
  for (size_t i = 0; i < tiles.size(); ++i) {
    const auto& a = tiles[i];
    CHECK(a.valid && a.size >= 128u && (a.size & (a.size - 1u)) == 0u);
    CHECK(a.x + a.size <= 2048u && a.y + a.size <= 2048u);
    for (size_t j = i + 1; j < tiles.size(); ++j) {
      const auto& b = tiles[j];
      const bool disjoint = (a.x + a.size <= b.x) || (b.x + b.size <= a.x) ||
                            (a.y + a.size <= b.y) || (b.y + b.size <= a.y);
      CHECK(disjoint);
    }
  }
  const auto* hero = atlas.FindTile(100u);
  const auto* farL = atlas.FindTile(107u);
  CHECK(hero != nullptr && farL != nullptr && hero->size > farL->size);

  // Stress: 10 very close lights demanding 1024x1024 scale down gracefully so >4 lights still fit with zero overlap.
  std::vector<LightPrism::ShadowLightRequest> crowded;
  for (uint32_t i = 0; i < 10; ++i) crowded.push_back({i + 1u, 1.0f, 10.0f - float(i), 0u});
  atlas.AllocateFrame(crowded);
  CHECK(atlas.Tiles().size() == 10 && atlas.DroppedCount() == 0);
  for (size_t i = 0; i < atlas.Tiles().size(); ++i) {
    for (size_t j = i + 1; j < atlas.Tiles().size(); ++j) {
      const auto& a = atlas.Tiles()[i];
      const auto& b = atlas.Tiles()[j];
      const bool disjoint = (a.x + a.size <= b.x) || (b.x + b.size <= a.x) ||
                            (a.y + a.size <= b.y) || (b.y + b.size <= a.y);
      CHECK(disjoint);
    }
  }
}

TEST(cascade_cache_skips_static_distant_cascades_and_invalidates_on_change) {
  LightPrism::CsmConfig cfg;
  cfg.cascadeCount = 3;
  cfg.shadowMapSize = 1024;
  cfg.shadowDistance = 250.0f;
  cfg.snapToTexels = true;

  auto csmAt = [&](LightPrism::Vec3 eye) {
    LightPrism::CsmCameraInput cam;
    cam.view = LightPrism::LookAtRH(eye, eye + LightPrism::Vec3{0.0f, -0.2f, -1.0f}, {0.0f, 1.0f, 0.0f});
    cam.proj00 = 1.0f;
    cam.proj11 = 1.0f;
    cam.zNear = 0.1f;
    cam.zFar = 250.0f;
    return LightPrism::ComputeCsm(cfg, cam, LightPrism::Normalize({0.3f, -1.0f, 0.2f})).gpu;
  };

  LightPrism::CascadeCache cache;
  const LightPrism::CsmGPU g0 = csmAt({0.0f, 2.0f, 5.0f});
  // First frame renders all 3 cascades.
  CHECK(cache.Update(g0, false) == 0x7u);
  // Static camera + static geometry skips all cascades.
  CHECK(cache.Update(g0, false) == 0u);

  // Small camera step shifts near cascade across texels while distant cascade stays texel-snapped (skipped).
  const LightPrism::CsmGPU gSmallStep = csmAt({0.15f, 2.0f, 5.0f});
  const uint32_t stepMask = cache.Update(gSmallStep, false);
  CHECK((stepMask & 0x1u) != 0u);   // cascade 0 updated
  CHECK((stepMask & 0x4u) == 0u);   // distant cascade 2 skipped

  // Dynamic casters trigger periodic refresh up to maxStride; Invalidate() forces full re-render.
  uint32_t dynHits2 = 0;
  for (int f = 0; f < 4; ++f) {
    if ((cache.Update(gSmallStep, true, 4) & 0x4u) != 0u) ++dynHits2;
  }
  CHECK(dynHits2 == 1);
  cache.Invalidate();
  CHECK(cache.Update(gSmallStep, false) == 0x7u);
}

TEST(probe_grid_recenter_persists_overlapping_irradiance) {
  LightPrism::Rt::ProbeGridDesc d;
  d.origin = {-3.0f, -2.0f, -3.0f};
  d.spacing = 2.0f;
  d.nx = 4; d.ny = 3; d.nz = 4;
  d.raysPerProbe = 32;
  d.maxSamples = 4;

  LightPrism::Rt::Bvh emptyBvh;
  LightPrism::Rt::ProbeEnvironment env;
  env.sky = [](const LightPrism::Vec3&) { return LightPrism::Vec3{0.4f, 0.6f, 0.8f}; };

  LightPrism::Rt::ProbeGrid grid;
  grid.Init(d);
  for (int s = 0; s < 4; ++s) grid.Update(emptyBvh, env);
  CHECK(grid.IsConverged() && grid.InvalidCount() == 0);

  const LightPrism::Vec3 samplePt{0.0f, 0.0f, 0.0f};
  const LightPrism::Vec3 before = grid.Irradiance(samplePt, {0.0f, 1.0f, 0.0f}, false);
  CHECK(before.x > 0.35f && before.y > 0.55f && before.z > 0.75f);

  // Shift by +1 cell along X: 3x3x4 = 36 overlapping probes persist; only 3x4 = 12 border probes invalidate.
  grid.Recenter(d.origin + LightPrism::Vec3{d.spacing, 0.0f, 0.0f});
  CHECK(grid.InvalidCount() == d.ny * d.nz);
  const LightPrism::Vec3 after = grid.Irradiance(samplePt, {0.0f, 1.0f, 0.0f}, false);
  CHECK(std::fabs(after.x - before.x) < 1e-3f &&
        std::fabs(after.y - before.y) < 1e-3f &&
        std::fabs(after.z - before.z) < 1e-3f);

  // Jumping completely outside the previous volume invalidates all probes.
  grid.Recenter(d.origin + LightPrism::Vec3{100.0f, 0.0f, 0.0f});
  CHECK(grid.InvalidCount() == grid.Count());
}

TEST(tonemap_modes_produce_bounded_srgb_output) {
  const LightPrism::Vec3 hdr{4.5f, 1.2f, 0.3f};
  for (auto mode : {LightPrism::TonemapMode::ACESFilm,
                    LightPrism::TonemapMode::AgX,
                    LightPrism::TonemapMode::KhronosPBRNeutral}) {
    const LightPrism::Vec3 out = LightPrism::Reference::TonemapToSRGB(hdr, mode);
    CHECK(out.x >= 0.0f && out.x <= 1.0f);
    CHECK(out.y >= 0.0f && out.y <= 1.0f);
    CHECK(out.z >= 0.0f && out.z <= 1.0f);
    CHECK(out.x > out.y && out.y > out.z);
  }
}

namespace {
float unpackHalfTest(uint16_t h) {
  const uint32_t sign = uint32_t(h & 0x8000u) << 16;
  const uint32_t exp = (h >> 10) & 0x1Fu;
  const uint32_t mant = h & 0x03FFu;
  uint32_t bits = 0;
  if (exp == 0u) {
    if (mant == 0u) bits = sign;
    else {
      uint32_t e = 127u - 15u + 1u;
      uint32_t m = mant;
      while ((m & 0x0400u) == 0u) { m <<= 1; --e; }
      bits = sign | (e << 23) | ((m & 0x03FFu) << 13);
    }
  } else if (exp == 0x1Fu) {
    bits = sign | 0x7F800000u | (mant << 13);
  } else {
    bits = sign | ((exp + (127u - 15u)) << 23) | (mant << 13);
  }
  float out = 0.0f;
  std::memcpy(&out, &bits, sizeof(out));
  return out;
}
}  // namespace

TEST(lighting_apply_probe_gi_preset_and_defaults) {
  LightingSettings def;
  CHECK(!def.probeGi && def.probeGiSpacing == 2.0f && def.probeGiPreset == 4);
  CHECK(!def.probeGiDebug && def.probeGiDebugMode == 0);
  CHECK(def.probeGiGridPreset == 0 && def.probeGiRaysPerProbe == 64u && def.probeGiBudget == 32u);
  CHECK(std::fabs(def.probeGiVisSharpness - 50.0f) < 1e-5f);
  CHECK(std::fabs(def.probeGiFarSpacing - 4.5f) < 1e-5f);
  CHECK(def.probeGiDualCascade && def.probeGiMultiBounce && std::fabs(def.probeGiContactGi - 0.0f) < 1e-5f);

  LightingSettings s;
  applyProbeGiPreset(0, s);  // Low
  CHECK(s.probeGiPreset == 0 && s.probeGiGridPreset == 0 && std::fabs(s.probeGiSpacing - 2.0f) < 1e-5f);
  CHECK(std::fabs(s.probeGiFarSpacing - 5.0f) < 1e-5f && !s.probeGiDualCascade);
  CHECK(s.probeGiRaysPerProbe == 64u && s.probeGiBudget == 64u && std::fabs(s.probeGiHysteresis - 0.94f) < 1e-5f);
  CHECK(std::fabs(s.probeGiVisSharpness - 40.0f) < 1e-5f && s.probeGiMultiBounce && std::fabs(s.probeGiContactGi - 0.0f) < 1e-5f);

  applyProbeGiPreset(1, s);  // Medium
  CHECK(s.probeGiPreset == 1 && s.probeGiGridPreset == 0 && std::fabs(s.probeGiSpacing - 1.5f) < 1e-5f);
  CHECK(std::fabs(s.probeGiFarSpacing - 4.5f) < 1e-5f && !s.probeGiDualCascade);
  CHECK(s.probeGiRaysPerProbe == 96u && s.probeGiBudget == 96u && std::fabs(s.probeGiHysteresis - 0.95f) < 1e-5f);
  CHECK(std::fabs(s.probeGiVisSharpness - 50.0f) < 1e-5f && s.probeGiMultiBounce && std::fabs(s.probeGiContactGi - 0.0f) < 1e-5f);

  applyProbeGiPreset(2, s);  // High
  CHECK(s.probeGiPreset == 2 && s.probeGiGridPreset == 1 && std::fabs(s.probeGiSpacing - 1.5f) < 1e-5f);
  CHECK(std::fabs(s.probeGiFarSpacing - 4.5f) < 1e-5f && s.probeGiDualCascade);
  CHECK(s.probeGiRaysPerProbe == 96u && s.probeGiBudget == 128u && std::fabs(s.probeGiHysteresis - 0.95f) < 1e-5f);
  CHECK(std::fabs(s.probeGiVisSharpness - 50.0f) < 1e-5f && s.probeGiMultiBounce && std::fabs(s.probeGiContactGi - 0.0f) < 1e-5f);

  applyProbeGiPreset(3, s);  // Ultra
  CHECK(s.probeGiPreset == 3 && s.probeGiGridPreset == 2 && std::fabs(s.probeGiSpacing - 1.25f) < 1e-5f);
  CHECK(std::fabs(s.probeGiFarSpacing - 4.0f) < 1e-5f && s.probeGiDualCascade);
  CHECK(s.probeGiRaysPerProbe == 128u && s.probeGiBudget == 160u && std::fabs(s.probeGiHysteresis - 0.96f) < 1e-5f);
  CHECK(std::fabs(s.probeGiVisSharpness - 55.0f) < 1e-5f && s.probeGiMultiBounce && std::fabs(s.probeGiContactGi - 0.5f) < 1e-5f);

  s.probeGiSpacing = 3.25f;
  applyProbeGiPreset(4, s);  // Custom preserves custom tuning
  CHECK(s.probeGiPreset == 4 && std::fabs(s.probeGiSpacing - 3.25f) < 1e-5f);

  applyProbeGiPreset(-10, s);
  CHECK(s.probeGiPreset == 0);
  applyProbeGiPreset(99, s);
  CHECK(s.probeGiPreset == 4);
}

TEST(probe_grid_recenter_conservative_border_and_birth_weight_ramp) {
  LightPrism::Rt::ProbeGridDesc d;
  d.origin = {-3.0f, -2.0f, -3.0f};
  d.spacing = 2.0f;
  d.nx = 4; d.ny = 3; d.nz = 4;
  d.raysPerProbe = 32;
  d.maxSamples = 4;

  LightPrism::Rt::Bvh emptyBvh;
  LightPrism::Rt::ProbeEnvironment env;
  env.sky = [](const LightPrism::Vec3&) { return LightPrism::Vec3{0.5f, 0.5f, 0.5f}; };

  LightPrism::Rt::ProbeGrid grid;
  grid.Init(d);
  for (int s = 0; s < 4; ++s) grid.Update(emptyBvh, env);
  std::vector<uint32_t> packed;
  for (int k = 0; k < 40; ++k) grid.PackGpuSmooth(packed, 0.35f);

  // Shift by +1 cell along X: x == nx - 1 slice holds newly created border probes.
  grid.Recenter(d.origin + LightPrism::Vec3{d.spacing, 0.0f, 0.0f});
  grid.PackGpuSmooth(packed, 0.25f);

  bool borderVisConservative = true;
  for (uint32_t z = 0; z < d.nz; ++z) {
    for (uint32_t y = 0; y < d.ny; ++y) {
      const uint32_t i = (d.nx - 1u) + d.nx * (y + d.ny * z);
      const uint32_t* p = &packed[size_t(i) * LightPrism::Rt::kProbeGpuUints];
      for (int t = 0; t < 64; ++t) {
        const float m1 = unpackHalfTest(uint16_t(p[16 + t] & 0xFFFFu));
        if (m1 > d.spacing + 1e-3f) borderVisConservative = false;
      }
    }
  }
  CHECK(borderVisConservative);

  // Update border probes so they become valid, then verify birthWeight ramps monotonically without jumping to 1.0 on step 1.
  grid.Update(emptyBvh, env);
  const uint32_t borderProbe = (d.nx - 1u) + d.nx * (1u + d.ny * 1u);
  auto readBirthWeight = [&](const std::vector<uint32_t>& buf) {
    return unpackHalfTest(uint16_t(buf[size_t(borderProbe) * LightPrism::Rt::kProbeGpuUints + 15] >> 16));
  };

  std::vector<uint32_t> stepBuf;
  grid.PackGpuSmooth(stepBuf, 0.25f);
  const float bw0 = readBirthWeight(stepBuf);
  CHECK(bw0 >= 0.0f && bw0 < 0.99f);

  float prev = bw0;
  bool monotonic = true;
  for (int step = 0; step < 30; ++step) {
    grid.PackGpuSmooth(stepBuf, 0.25f);
    const float bw = readBirthWeight(stepBuf);
    if (bw + 1e-5f < prev || bw > 1.01f) monotonic = false;
    prev = bw;
  }
  CHECK(monotonic && prev > bw0 && prev >= 0.95f);
}

TEST(probe_grid_sh9_windowing_suppresses_ringing) {
  LightPrism::Rt::ProbeGridDesc d;
  d.origin = {-2.0f, -2.0f, -2.0f};
  d.spacing = 2.0f;
  d.nx = 3; d.ny = 3; d.nz = 3;
  d.raysPerProbe = 128;
  d.maxSamples = 8;

  LightPrism::Rt::Bvh emptyBvh;
  LightPrism::Rt::ProbeEnvironment env;
  env.sky = [](const LightPrism::Vec3& dir) {
    return dir.y > 0.7f ? LightPrism::Vec3{40.0f, 40.0f, 40.0f} : LightPrism::Vec3{0.0f, 0.0f, 0.0f};
  };

  LightPrism::Rt::ProbeGrid grid;
  grid.Init(d);
  for (int s = 0; s < 8; ++s) grid.Update(emptyBvh, env);

  const LightPrism::Vec3 center = d.origin + LightPrism::Vec3{d.spacing, d.spacing, d.spacing};
  const LightPrism::Vec3 upIrr = grid.Irradiance(center, {0.0f, 1.0f, 0.0f}, false);
  const LightPrism::Vec3 downIrr = grid.Irradiance(center, {0.0f, -1.0f, 0.0f}, false);
  CHECK(std::isfinite(upIrr.x) && upIrr.x > 1.0f);
  CHECK(downIrr.x >= 0.0f && downIrr.x < upIrr.x * 0.25f);

  // Evaluate raw unclamped SH9 at oblique backward direction (cos(theta) = -0.5) to ensure windowing prevents severe negative Gibbs ringing.
  std::vector<uint32_t> packed;
  grid.PackGpu(packed);
  const uint32_t ci = 1u + d.nx * (1u + d.ny * 1u);
  const uint32_t* p = &packed[size_t(ci) * LightPrism::Rt::kProbeGpuUints];
  auto h2f = [&](uint32_t word, int hi) { return unpackHalfTest(uint16_t(hi ? (word >> 16) : (word & 0xFFFFu))); };
  const float c0 = h2f(p[2], 0);
  const float c1 = h2f(p[3], 1);
  const float c2 = h2f(p[5], 0);
  const float c3 = h2f(p[6], 1);
  const float c4 = h2f(p[8], 0);
  const float c5 = h2f(p[9], 1);
  const float c6 = h2f(p[11], 0);
  const float c7 = h2f(p[12], 1);
  const float c8 = h2f(p[14], 0);

  const LightPrism::Vec3 n{0.0f, -0.5f, 0.8660254f};
  const float rawEval =
      c0 * 0.282095f +
      c1 * (0.488603f * n.y) + c2 * (0.488603f * n.z) + c3 * (0.488603f * n.x) +
      c4 * (1.092548f * n.x * n.y) + c5 * (1.092548f * n.y * n.z) +
      c6 * (0.315392f * (3.0f * n.z * n.z - 1.0f)) +
      c7 * (1.092548f * n.x * n.z) + c8 * (0.546274f * (n.x * n.x - n.y * n.y));
  const float dcTerm = c0 * 0.282095f;
  CHECK(dcTerm > 0.0f && rawEval >= -0.05f * dcTerm);
}

TEST(soft_renderer_local_sss_isolates_single_object) {
  constexpr u32 W = 160, H = 90;
  Camera cam; cam.eye = {0.f, 0.f, 5.f}; cam.target = {0.f, 0.f, 0.f}; cam.up = {0.f, 1.f, 0.f};
  Light sun; sun.type = LightType::Directional; sun.direction = {-0.4f, -0.5f, -1.f}; sun.intensity = 3.f;
  LightRig rig; lightFrame(rig, {sun}, {0.1f, 0.1f, 0.1f}, cam, W, H);
  const Mesh cubeMesh = Mesh::cube(0.5f);
  const Mat4 leftM = Mat4::translation({-1.5f, 0.f, 0.f});
  const Mat4 rightM = Mat4::translation({1.5f, 0.f, 0.f});
  const Material plainMat{{0.8f, 0.8f, 0.8f}, 0.7f, 0.f, false, false};

  SoftRenderer ref(W, H);
  ref.begin(cam, {0.f, 0.f, 0.f}, 1.f);
  ref.setLighting(rig.frame(), false, false);
  ref.setSssPrismatic(false, {0.2f, 0.1f, 0.9f}, {0.7f, 0.5f, 0.4f}, {1.f, 0.95f, 0.6f}, 0.4f, 1.f);
  ref.draw(cubeMesh, leftM, plainMat);
  ref.draw(cubeMesh, rightM, plainMat);
  const std::vector<u8> refPix(ref.pixels(), ref.pixels() + size_t(W) * H * 4);

  Material localMat = plainMat;
  localMat.sspEnabled = true;
  localMat.localSss.enabled = true;
  localMat.localSss.shadow = {0.2f, 0.1f, 0.9f};
  localMat.localSss.neutral = {0.9f, 0.3f, 0.2f};
  localMat.localSss.highlight = {1.f, 0.95f, 0.5f};
  localMat.localSss.wrap = 0.5f;
  localMat.localSss.strength = 1.f;

  SoftRenderer test(W, H);
  test.begin(cam, {0.f, 0.f, 0.f}, 1.f);
  test.setLighting(rig.frame(), false, false);
  test.setSssPrismatic(false, {0.2f, 0.1f, 0.9f}, {0.7f, 0.5f, 0.4f}, {1.f, 0.95f, 0.6f}, 0.4f, 1.f);
  test.draw(cubeMesh, leftM, plainMat);
  test.draw(cubeMesh, rightM, localMat);
  const std::vector<u8> testPix(test.pixels(), test.pixels() + size_t(W) * H * 4);

  bool leftIdentical = true;
  bool rightChanged = false;
  for (u32 y = 0; y < H; ++y) {
    for (u32 x = 0; x < W; ++x) {
      const size_t idx = (size_t(y) * W + x) * 4;
      const bool diff = testPix[idx + 0] != refPix[idx + 0] || testPix[idx + 1] != refPix[idx + 1] ||
                        testPix[idx + 2] != refPix[idx + 2] || testPix[idx + 3] != refPix[idx + 3];
      if (x < W / 2) {
        if (diff) leftIdentical = false;
      } else {
        if (diff) rightChanged = true;
      }
    }
  }
  CHECK(leftIdentical);
  CHECK(rightChanged);
}

TEST(sss_profile_gpu_packing_and_presets) {
  static_assert(sizeof(SssProfileGPU) == 80, "SssProfileGPU must be 80 bytes");
  CHECK(sizeof(SssProfileGPU) == 80);

  // Exact float32 roundtrip of packShadowAndSss -> unpackReceiveShadow / unpackSssProfile
  const f32 p17 = render::packShadowAndSss(true, 17);
  CHECK(render::unpackReceiveShadow(p17));
  CHECK(render::unpackSssProfile(p17) == 17);

  const f32 p63 = render::packShadowAndSss(false, 63);
  CHECK(!render::unpackReceiveShadow(p63));
  CHECK(render::unpackSssProfile(p63) == 63);

  const f32 p0 = render::packShadowAndSss(true, 0);
  CHECK(p0 == 1.0f);
  CHECK(render::unpackReceiveShadow(p0));
  CHECK(render::unpackSssProfile(p0) == 0);

  // Presets (Skin, Wax, Marble, Foliage) & toGpu()
  Material::LocalSss s;
  s.mode = 1;
  Material::LocalSss::applyPreset(s, 0);
  CHECK(s.preset == 0 && std::abs(s.radius - 0.012f) < 1e-6f && std::abs(s.scatterColor.x - 1.0f) < 1e-6f);
  SssProfileGPU g0 = s.toGpu();
  CHECK(g0.p0[0] == 1.0f && std::abs(g0.p0[1] - 0.012f) < 1e-6f && std::abs(g0.p2[3] - 4.0f) < 1e-6f);

  Material::LocalSss::applyPreset(s, 1);
  CHECK(s.preset == 1 && std::abs(s.radius - 0.035f) < 1e-6f && std::abs(s.transmission - 0.65f) < 1e-6f);

  Material::LocalSss::applyPreset(s, 2);
  CHECK(s.preset == 2 && std::abs(s.thickness - 0.8f) < 1e-6f && std::abs(s.power - 5.0f) < 1e-6f);

  Material::LocalSss::applyPreset(s, 3);
  CHECK(s.preset == 3 && std::abs(s.transmission - 1.10f) < 1e-6f && std::abs(s.distortion - 0.50f) < 1e-6f);

  // Legacy backward compatibility: enabled=true with mode=0 packs effective mode 2 (wrap in p2.w)
  Material::LocalSss legacy;
  legacy.enabled = true;
  legacy.mode = 0;
  legacy.wrap = 0.42f;
  const SssProfileGPU gl = legacy.toGpu();
  CHECK(gl.p0[0] == 2.0f && std::abs(gl.p2[3] - 0.42f) < 1e-6f);
}

TEST(entity_manager_proxy_params_preserves_sss_profile_idx) {
  Material neighborMat;
  neighborMat.receiveShadow = true;
  neighborMat.localSss.profileIdx = 0;

  Material isolatedSssMat;
  isolatedSssMat.receiveShadow = true;
  isolatedSssMat.sspEnabled = true;
  isolatedSssMat.localSss.enabled = true;
  isolatedSssMat.localSss.mode = 1;
  isolatedSssMat.localSss.profileIdx = 17;

  const render::ProxyParams pNeighbor = render::makeProxyParams(neighborMat);
  const render::ProxyParams pIsolated = render::makeProxyParams(isolatedSssMat);

  CHECK(render::unpackReceiveShadow(pNeighbor.receiveShadow));
  CHECK(render::unpackSssProfile(pNeighbor.receiveShadow) == 0);

  CHECK(render::unpackReceiveShadow(pIsolated.receiveShadow));
  CHECK(render::unpackSssProfile(pIsolated.receiveShadow) == 17);

  render::ProxyParams updated = pNeighbor;
  render::setProxySssProfile(updated, false, 42);
  CHECK(!render::unpackReceiveShadow(updated.receiveShadow));
  CHECK(render::unpackSssProfile(updated.receiveShadow) == 42);
}

TEST(soft_renderer_physical_sss_isolates_single_object) {
  constexpr u32 W = 160, H = 90;
  Camera cam; cam.eye = {0.f, 0.f, 5.f}; cam.target = {0.f, 0.f, 0.f}; cam.up = {0.f, 1.f, 0.f};
  Light sun; sun.type = LightType::Directional; sun.direction = {-0.2f, -0.3f, 1.f}; sun.intensity = 3.f; // backlit to exercise thin transmission
  LightRig rig; lightFrame(rig, {sun}, {0.08f, 0.08f, 0.08f}, cam, W, H);
  const Mesh cubeMesh = Mesh::cube(0.5f);
  const Mat4 leftM = Mat4::translation({-1.5f, 0.f, 0.f});
  const Mat4 rightM = Mat4::translation({1.5f, 0.f, 0.f});
  const Material plainMat{{0.8f, 0.8f, 0.8f}, 0.7f, 0.f, false, false};

  SoftRenderer ref(W, H);
  ref.begin(cam, {0.f, 0.f, 0.f}, 1.f);
  ref.setLighting(rig.frame(), false, false);
  ref.draw(cubeMesh, leftM, plainMat);
  ref.draw(cubeMesh, rightM, plainMat);
  const std::vector<u8> refPix(ref.pixels(), ref.pixels() + size_t(W) * H * 4);

  Material physMat = plainMat;
  physMat.sspEnabled = true;
  physMat.localSss.enabled = true;
  physMat.localSss.mode = 1;
  Material::LocalSss::applyPreset(physMat.localSss, 1); // Wax

  SoftRenderer test(W, H);
  test.begin(cam, {0.f, 0.f, 0.f}, 1.f);
  test.setLighting(rig.frame(), false, false);
  test.draw(cubeMesh, leftM, plainMat);
  test.draw(cubeMesh, rightM, physMat);
  const std::vector<u8> testPix(test.pixels(), test.pixels() + size_t(W) * H * 4);

  bool leftIdentical = true;
  bool rightChanged = false;
  for (u32 y = 0; y < H; ++y) {
    for (u32 x = 0; x < W; ++x) {
      const size_t idx = (size_t(y) * W + x) * 4;
      const bool diff = testPix[idx + 0] != refPix[idx + 0] || testPix[idx + 1] != refPix[idx + 1] ||
                        testPix[idx + 2] != refPix[idx + 2] || testPix[idx + 3] != refPix[idx + 3];
      if (x < W / 2) { if (diff) leftIdentical = false; }
      else { if (diff) rightChanged = true; }
    }
  }
  CHECK(leftIdentical);
  CHECK(rightChanged);
}

TEST(lighting_render_path_defaults_and_names) {
  LightingSettings def;
  CHECK(def.renderPath == RenderPath::ForwardPlus);
  CHECK(std::string(renderPathName(RenderPath::Forward)) == "Forward");
  CHECK(std::string(renderPathName(RenderPath::ForwardPlus)) == "Forward+");
  CHECK(std::string(renderPathName(RenderPath::Deferred)) == "Deferred");
  CHECK(std::string(renderPathName(RenderPath::PrismPlus)) == "Prism+");

  def.probeGiFarSpacing = 24.0f;
  CHECK(std::fabs(def.probeGiFarSpacing - 24.0f) < 1e-5f);

  LightRig rig;
  LightingSettings s;
  s.renderPath = RenderPath::PrismPlus;
  rig.configure(s);
  const Mat4 v = Mat4::lookAt({0, 1, 4}, {0, 0, 0}, {0, 1, 0});
  rig.build({}, {}, {0, 1, 4}, v, 1.f, 1.f, 0.1f, 100.f);
  CHECK(rig.frame().renderPath == RenderPath::PrismPlus);
}

TEST(rhi_null_device_mrt_pipeline_and_validation) {
  Quiet q;
  auto dev = createNullDevice();
  float verts[9] = {};
  unsigned idx[3] = {0, 1, 2};
  auto vb = dev->createBuffer({sizeof verts, BufferUsage::Vertex, false}, verts);
  auto ib = dev->createBuffer({sizeof idx, BufferUsage::Index, false}, idx);
  ShaderDesc sd;
  sd.bytecode = {1, 2, 3};
  auto vs = dev->createShader(sd), ps = dev->createShader(sd);

  PipelineDesc pd;
  pd.vs = vs;
  pd.ps = ps;
  pd.colorFormats = {Format::RGBA16F, Format::RGBA8, Format::RGBA16F};
  pd.depth = Format::D32F;
  auto mrtPipe = dev->createPipeline(pd);
  CHECK(!mrtPipe.isNull());

  auto rt0 = dev->createTexture({64, 64, 1, Format::RGBA16F, true}, nullptr);
  auto rt1 = dev->createTexture({64, 64, 1, Format::RGBA8, true}, nullptr);
  auto rt2 = dev->createTexture({64, 64, 1, Format::RGBA16F, true}, nullptr);
  auto depth = dev->createTexture({64, 64, 1, Format::D32F, true}, nullptr);

  const TextureId rts[3] = {rt0, rt1, rt2};
  const f32 clears[3][4] = {{0.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 1.f}};
  auto cl = dev->beginCommands();
  cl->beginMrt(rts, 3, depth, clears, 1.f);
  cl->setPipeline(mrtPipe);
  cl->setVertexBuffer(vb);
  cl->setIndexBuffer(ib);
  cl->drawIndexed(3, 1);
  cl->end();
  dev->submit(*cl);
  dev->present();
  CHECK(debug().count(Severity::Error) == 0);
  CHECK(dev->frameStats().draws == 1 && dev->frameStats().triangles == 1);

  // Invalid target handle inside MRT list is rejected cleanly.
  const TextureId badRts[3] = {rt0, kNullHandle, rt2};
  auto clBadTarget = dev->beginCommands();
  clBadTarget->beginMrt(badRts, 3, depth, nullptr);
  clBadTarget->end();
  CHECK(debug().hasCode("TOOL-E135"));

  // Invalid count (0) and invalid depth handle are rejected cleanly.
  debug().reset();
  auto clBadCount = dev->beginCommands();
  clBadCount->beginMrt(rts, 0, depth, nullptr);
  clBadCount->end();
  CHECK(debug().hasCode("TOOL-E135"));

  debug().reset();
  TextureId staleDepth = depth;
  dev->destroy(depth);
  auto clBadDepth = dev->beginCommands();
  clBadDepth->beginMrt(rts, 3, staleDepth, nullptr);
  clBadDepth->end();
  CHECK(debug().hasCode("TOOL-E135"));
}

TEST(lighting_volumetric_motes_defaults_and_clamping) {
  LightingSettings def;
  CHECK(!def.volMotes);
  CHECK(std::fabs(def.volMotesDensity - 0.55f) < 1e-5f);
  CHECK(std::fabs(def.volMotesSize - 0.035f) < 1e-5f);
  CHECK(std::fabs(def.volMotesSpeed - 0.35f) < 1e-5f);
  CHECK(std::fabs(def.volMotesBrightness - 1.6f) < 1e-5f);

  const Mat4 v = Mat4::lookAt({0, 1, 4}, {0, 0, 0}, {0, 1, 0});
  LightRig rig;

  LightingSettings low;
  low.volMotes = true;
  low.volMotesDensity = -1.f;
  low.volMotesSize = 0.f;
  low.volMotesSpeed = -2.f;
  low.volMotesBrightness = -1.f;
  rig.configure(low);
  rig.build({}, {}, {0, 1, 4}, v, 1.f, 1.f, 0.1f, 100.f);
  CHECK(rig.frame().volMotes);
  CHECK(std::fabs(rig.frame().volMotesDensity - 0.f) < 1e-5f);
  CHECK(std::fabs(rig.frame().volMotesSize - 0.005f) < 1e-5f);
  CHECK(std::fabs(rig.frame().volMotesSpeed - 0.f) < 1e-5f);
  CHECK(std::fabs(rig.frame().volMotesBrightness - 0.f) < 1e-5f);

  LightingSettings high;
  high.volMotes = true;
  high.volMotesDensity = 9.f;
  high.volMotesSize = 2.f;
  high.volMotesSpeed = 9.f;
  high.volMotesBrightness = 99.f;
  rig.configure(high);
  rig.build({}, {}, {0, 1, 4}, v, 1.f, 1.f, 0.1f, 100.f);
  CHECK(rig.frame().volMotes);
  CHECK(std::fabs(rig.frame().volMotesDensity - 2.f) < 1e-5f);
  CHECK(std::fabs(rig.frame().volMotesSize - 0.15f) < 1e-5f);
  CHECK(std::fabs(rig.frame().volMotesSpeed - 3.f) < 1e-5f);
  CHECK(std::fabs(rig.frame().volMotesBrightness - 5.f) < 1e-5f);
}

TEST(shadow_atlas_adapter_allocates_6_lights_without_overlap) {
  tool::render::ShadowAtlasAdapter adapter(1024u, 128u);
  std::vector<tool::render::ShadowAtlasInput> lights;
  for (u32 i = 0; i < 6; ++i)
    lights.push_back({i + 1u, {static_cast<f32>(i * 3u), 2.f, 0.f}, 1.f, 256u});
  std::vector<tool::render::ShadowAtlasRect> rects;
  CHECK(!adapter.allocate(false, {0.f, 0.f, 0.f}, lights, rects) && rects.empty());
  CHECK(adapter.allocate(true, {0.f, 0.f, 0.f}, lights, rects) && rects.size() == 6u);
  for (size_t i = 0; i < rects.size(); ++i) {
    CHECK(rects[i].valid && rects[i].uScale > 0.f && rects[i].vScale > 0.f);
    for (size_t j = i + 1; j < rects.size(); ++j) {
      const bool sep = (rects[i].u0 + rects[i].uScale <= rects[j].u0 + 1e-5f) ||
                       (rects[j].u0 + rects[j].uScale <= rects[i].u0 + 1e-5f) ||
                       (rects[i].v0 + rects[i].vScale <= rects[j].v0 + 1e-5f) ||
                       (rects[j].v0 + rects[j].vScale <= rects[i].v0 + 1e-5f);
      CHECK(sep);
    }
  }
}
