// Plano dos passes de tela (screen_plan.hpp): ordem, entrada, saida e alvos usados, sem GPU.
#include "test.hpp"
#include "tool/render/screen_plan.hpp"

using namespace tool;
using namespace tool::render;
using K = ScreenPassKind;
using I = ScreenImage;

static bool isPass(const ScreenPass& p, K kind, I in, I out, u32 effects) {
  return p.kind == kind && p.in == in && p.out == out && p.effects == effects;
}

TEST(screen_plan_hybrid_runs_light_prism_before_reflections) {
  const u32 all = kRtRefl | kRtGi | kRtAo | kRtLocalShadows;
  const ScreenPlan p = planScreenPasses({true, true, false, all, false, true});
  CHECK(p.count == 2);
  CHECK(isPass(p.pass[0], K::LightPrism, I::Color, I::Full, kRtGi | kRtAo | kRtLocalShadows));
  CHECK(isPass(p.pass[1], K::Dxr, I::Full, I::Ssr, kRtRefl));
  const ScreenPlan one = planScreenPasses({true, true, false, all, false, false});   // sem intermediario: so o reflexo
  CHECK(one.count == 1 && isPass(one.pass[0], K::Dxr, I::Color, I::Ssr, kRtRefl));
}

TEST(screen_plan_chains_ssr_after_ray_tracing) {
  const ScreenPlan p = planScreenPasses({true, false, true, kRtGi | kRtSun, true, true});
  CHECK(p.count == 2 && isPass(p.pass[0], K::LightPrism, I::Color, I::Full, kRtGi | kRtSun) && isPass(p.pass[1], K::Ssr, I::Full, I::Ssr, 0u));
  const ScreenPlan h = planScreenPasses({true, true, false, kRtAo, true, true});
  CHECK(h.count == 2 && isPass(h.pass[0], K::LightPrism, I::Color, I::Full, kRtAo) && isPass(h.pass[1], K::Ssr, I::Full, I::Ssr, 0u));
}

TEST(screen_plan_uses_only_the_images_it_needs) {
  const ScreenPlan none = planScreenPasses({});
  CHECK(none.count == 0 && !none.uses(I::Ssr) && !none.uses(I::Full));
  const ScreenPlan ssr = planScreenPasses({false, false, false, 0u, true, true});
  CHECK(ssr.count == 1 && ssr.uses(I::Ssr) && !ssr.uses(I::Full));
  const ScreenPlan rt = planScreenPasses({true, false, false, kRtRefl, false, true});
  CHECK(rt.count == 1 && rt.uses(I::Ssr) && !rt.uses(I::Full));   // um passe so: o intermediario nem e criado
}
