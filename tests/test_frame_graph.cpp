// Fim do quadro no render graph (frame_graph.hpp): toda combinacao de efeitos tem de ser valida. Sem GPU.
#include "test.hpp"
#include "tool/render/frame_graph.hpp"

using namespace tool;
using namespace tool::render;

TEST(frame_graph_is_valid_for_every_combination_of_effects) {
  const u32 all = kRtRefl | kRtGi | kRtAo | kRtLocalShadows;
  const ScreenPlan screens[3] = {planScreenPasses({}), planScreenPasses({false, false, false, 0u, true, true}),
                                 planScreenPasses({true, false, true, all, true, true})};
  CHECK(screens[0].count == 0 && screens[1].count == 1 && screens[2].count == 2);
  u32 bad = 0;
  for (const ScreenPlan& s : screens) for (u32 m = 0; m < 512; ++m) {
    auto on = [&](u32 bit) { return (m >> bit & 1u) != 0; };
    const FrameInput in{s, on(0), on(1), on(2), on(3), on(4), on(5), on(6), on(7), on(8)};
    const FramePlan p = planFrame(in);
    const bool halo = in.emission && in.bloom;
    const bool ok = p.plan.ok() && p.runs(FramePass::Emission) == halo && p.runs(FramePass::Bloom) == halo &&
                    p.runs(FramePass::ParticleGlow) == (in.particleGlow && halo) && p.runs(FramePass::Sss) == in.sss &&
                    p.runs(FramePass::Screen) == (s.count > 0) && p.runs(FramePass::Particles) == in.particles &&
                    p.runs(FramePass::Volumetric) == in.volumetric && p.runs(FramePass::Upscale) == in.upscale &&
                    p.runs(FramePass::Fxaa) == in.fxaa && p.runs(FramePass::PostFx) == in.postFx;
    bad += !ok;
  }
  CHECK(bad == 0);
}
