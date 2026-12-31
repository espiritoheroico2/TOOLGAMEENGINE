// Rastro em fita dentro do editor: segue o objeto, nao cria particulas e some sozinho ao desligar.
#pragma once
#include "editor_state.hpp"
#include "fx_particles.hpp"

namespace editor {

template <class Check>
void selfTestRibbon(Editor& ed, const Check& check) {
  auto& w = ed.scene.world();
  const tool::Entity e = ed.make("RibbonTest");
  ParticleFxComp pc{};
  pc.fx = *tool::particles::effectFromText(tool::particles::presetJson("trail_muzzle"));
  pc.playing = true;
  w.add<ParticleFxComp>(e, pc);
  const auto run = [&](int frames) { for (int i = 0; i < frames; ++i) ed.updateFx(1.f / 60.f); };
  const auto nodes = [&] { const auto it = ed.fxRt.find(e.index); return it == ed.fxRt.end() ? std::size_t{0} : ed.fxRuntimeAlive(it->second); };
  run(30);
  const auto it = ed.fxRt.find(e.index);
  check(nodes() > 3 && it != ed.fxRt.end() && !it->second.sys && !it->second.usingEcs, "ribbon: leaves a trail and creates no particles");
  ed.beginRenderStatsFrame();
  tool::Camera cam; cam.eye = {0.f, 0.f, 2.f}; cam.target = {0.f, 0.f, 0.f};
  ed.renderView(cam, 160, 96, Zone::GameRender, nullptr);
  ed.endRenderStatsFrame();
  check(ed.apiActive == 0 || ed.fxQuadsLast >= 3, "ribbon: the trail is drawn");
  w.get<ParticleFxComp>(e)->playing = false;
  run(6);
  check(nodes() > 0, "ribbon: turning it off lets the smoke fade");
  run(120);
  check(nodes() == 0, "ribbon: the trail ends after its life");
  ed.destroy(e);
}

}  // namespace editor
