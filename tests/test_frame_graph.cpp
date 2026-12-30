// Fim do quadro no render graph (frame_graph.hpp): toda combinacao de efeitos tem de ser valida. Sem GPU.
#include "test.hpp"
#include "tool/render/frame_graph.hpp"
#include "tool/render/transient_alias.hpp"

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


TEST(transient_alias_no_collision_and_reuses_disjoint) {
  RenderGraph g;
  enum : ImageBit { kIn = 1u << 0, kA = 1u << 1, kB = 1u << 2, kC = 1u << 3, kD = 1u << 4, kOut = 1u << 5 };
  g.add({"p0", kIn, kA});
  g.add({"p1", kIn, kB});       // kA e kB coexistem antes de p2
  g.add({"p2", kA | kB, kC});   // kC nasce depois que kA e kB terminam? Nao: p2 le kA|kB e escreve kC, entao [first,last] de kA=[0,2], kB=[1,2], kC=[2,3] -> kC sobrepoe p2!
  g.add({"p3", kC, kD});        // kD nasce em p3: kA=[0,2], kB=[1,2], kD=[3,4] -> kD e estritamente disjunto de kA e kB!
  g.add({"p4", kD, kOut});
  const RenderGraph::Plan p = g.compile(kIn, kOut);
  CHECK(p.ok());

  std::array<ImageSpec, RenderGraph::kMaxImages> specs{};
  for (u32 i = 0; i <= 5; ++i) specs[i] = {1280, 720, 1};
  specs[3] = {1280, 720, 2};   // kC tem formato diferente

  const AliasPlan a = planTransientAliases(p, specs, kIn | kOut);
  // Nenhuma dupla com intervalos sobrepostos compartilha slot.
  for (u32 i = 0; i <= 5; ++i) {
    for (u32 j = i + 1; j <= 5; ++j) {
      if (a.slotOf[i] == AliasPlan::kNoSlot || a.slotOf[j] == AliasPlan::kNoSlot) continue;
      const bool disjoint = p.last[i] < p.first[j] || p.last[j] < p.first[i];
      if (!disjoint) CHECK(a.slotOf[i] != a.slotOf[j]);
    }
  }
  // kA (bit 1, [0,2]) e kD (bit 4, [3,4]) sao disjuntos e mesmo (w,h,fmt) -> compartilham slot.
  CHECK(a.slotOf[1] != AliasPlan::kNoSlot);
  CHECK(a.slotOf[1] == a.slotOf[4]);
  CHECK(a.slotOf[1] != a.slotOf[2]);   // kA e kB sobrepostos
  CHECK(a.slotOf[3] != a.slotOf[1]);   // kC tem formato diferente
}

TEST(transient_alias_persistent_images_never_share_slots) {
  RenderGraph g;
  enum : ImageBit { kPersist0 = 1u << 0, kPersist1 = 1u << 1, kTmpA = 1u << 2, kTmpB = 1u << 3, kFinal = 1u << 4 };
  g.add({"p0", kPersist0, kTmpA});
  g.add({"p1", kTmpA | kPersist1, kTmpB});
  g.add({"p2", kTmpB, kFinal});
  const RenderGraph::Plan p = g.compile(kPersist0 | kPersist1, kFinal);
  CHECK(p.ok());

  std::array<ImageSpec, RenderGraph::kMaxImages> specs{};
  for (u32 i = 0; i <= 4; ++i) specs[i] = {1920, 1080, 1};
  const u32 persistentMask = kPersist0 | kPersist1 | kFinal;
  const AliasPlan a = planTransientAliases(p, specs, persistentMask);

  for (u32 i = 0; i <= 4; ++i) {
    if ((persistentMask >> i) & 1u) {
      CHECK(a.slotOf[i] != AliasPlan::kNoSlot);
      for (u32 j = 0; j <= 4; ++j) {
        if (i != j) CHECK(a.slotOf[i] != a.slotOf[j]);
      }
    }
  }
}

TEST(transient_alias_plan_frame_reduces_physical_count_35pct) {
  const u32 all = kRtRefl | kRtGi | kRtAo | kRtLocalShadows;
  const ScreenPlan screen = planScreenPasses({true, false, true, all, true, true});
  const FramePlan f = planFrame({screen, true, true, true, true, true, true, true, true, true});
  CHECK(f.plan.ok());

  // Bits de frame_graph.cpp: 0=GBuf, 1=Depth, 2=Color, 8=Glow (persistentes);
  // 3=SssMask, 4=SssTmp, 6=Full, 7=Screen, 11=Vol, 14=Lit, 16=Aa, 17=Final (full-res);
  // 5=ReflHalf, 9=VolHalf, 10=VolBlur, 12=HaloA, 13=HaloB (half-res); 15=Up (upscale).
  const u32 persistentMask = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 8);
  std::array<ImageSpec, RenderGraph::kMaxImages> specs{};
  for (u32 i : {0u, 1u, 2u, 3u, 4u, 6u, 7u, 8u, 11u, 14u, 16u, 17u}) specs[i] = {1920, 1080, 1};
  for (u32 i : {5u, 9u, 10u, 12u, 13u}) specs[i] = {960, 540, 1};
  specs[15] = {2560, 1440, 1};

  const AliasPlan a = planTransientAliases(f.plan, specs, persistentMask);
  u32 activeTransients = 0;
  u32 transientSlotsUsed = 0;
  std::array<bool, RenderGraph::kMaxImages> seenSlot{};
  for (u32 i = 0; i < 18; ++i) {
    if ((persistentMask >> i) & 1u) continue;
    if (f.plan.first[i] == RenderGraph::kNoPass) continue;
    ++activeTransients;
    CHECK(a.slotOf[i] != AliasPlan::kNoSlot);
    if (!seenSlot[a.slotOf[i]]) {
      seenSlot[a.slotOf[i]] = true;
      ++transientSlotsUsed;
    }
  }
  CHECK(activeTransients >= 10u);
  // Reducao >= 35% frente as imagens transientes ativas (transientSlotsUsed <= 0.65 * activeTransients).
  CHECK(transientSlotsUsed * 100u <= activeTransients * 65u);
  // Zero sobreposicao de intervalos em todo slot aliasado.
  for (u32 i = 0; i < 18; ++i) {
    for (u32 j = i + 1; j < 18; ++j) {
      if (a.slotOf[i] == a.slotOf[j] && a.slotOf[i] != AliasPlan::kNoSlot) {
        CHECK(f.plan.last[i] < f.plan.first[j] || f.plan.last[j] < f.plan.first[i]);
      }
    }
  }
}
