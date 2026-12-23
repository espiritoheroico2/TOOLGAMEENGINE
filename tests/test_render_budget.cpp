// Regras puras do renderizador: fonte da sombra do sol (sun_shadow_plan.hpp) e custo das sondas de GI (ddgi_budget.hpp).
#include "test.hpp"
#include "tool/render/ddgi_budget.hpp"
#include "tool/render/sun_shadow_plan.hpp"

using namespace tool;
using namespace tool::render;
using S = SunShadowSource;

TEST(sun_shadow_rays_turn_the_cascades_off) {
  const SunShadowPlan none = planSunShadow({});
  CHECK(none.source == S::Cascades && none.cascades && none.shaderMode() == 0.f);
  const SunShadowPlan map = planSunShadow({true, false, false, false});
  CHECK(map.source == S::RayMap && !map.cascades && map.shaderMode() == 1.f);
  const SunShadowPlan screen = planSunShadow({false, true, false, false});
  CHECK(screen.source == S::RayScreen && !screen.cascades && screen.shaderMode() == 2.f);
}

TEST(sun_shadow_cascades_stay_for_beams_and_mirrors) {
  const SunShadowPlan beams = planSunShadow({true, false, true, false});
  CHECK(beams.source == S::RayMap && beams.cascades);   // a superficie segue usando os raios
  const SunShadowPlan mirror = planSunShadow({false, true, false, true});
  CHECK(mirror.source == S::RayScreen && mirror.cascades);
}

TEST(ddgi_budget_respects_the_ray_limit) {
  CHECK(ddgiProbesPerFrame(32u, 64u, 8192u, 16u, false) == 32u);     // cabe: vale o pedido
  CHECK(ddgiProbesPerFrame(160u, 128u, 8192u, 16u, false) == 64u);   // Ultra: o teto corta
  CHECK(ddgiProbesPerFrame(160u, 128u, 32768u, 16u, false) == 160u); // teto maior: o pedido passa a valer
  CHECK(ddgiProbesPerFrame(160u, 128u, 1024u, 16u, false) == 16u);   // nunca para de vez
  CHECK(ddgiProbesPerFrame(16u, 64u, ddgiWarmupRays(8192u), 16u, true) == 192u);   // grade nova: usa o teto inteiro
}

TEST(ddgi_grid_dimensions_follow_the_preset) {
  CHECK(ddgiGridDim(0).x == 16u && ddgiGridDim(0).y == 8u && ddgiGridDim(1).x == 24u && ddgiGridDim(2).z == 32u);
  CHECK(ddgiGridDim(9).x == 32u && ddgiGridDim(-1).x == 16u);
}
