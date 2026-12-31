#pragma once
// Autoteste do nivel de detalhe (processo 124): som, script, instancia do Entity Manager e volta ao Near.
#include "editor_state.hpp"
#include "play_detail.hpp"
#include "selftest_physics_ragdoll.hpp"

namespace editor {

inline void checkDetailLevel(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  tool::World& w = ed.scene.world();
  const tool::Entity cam = ed.make("DetailCam");
  w.add<CameraComp>(cam, CameraComp{});
  ed.setPrincipal(cam, true);
  const tool::Entity mob = ed.make("DetailMob");
  const tool::Entity part = ed.make("DetailPart");
  w.add<MeshRenderer>(part, MeshRenderer{});
  w.add<Parent>(part, Parent{mob});
  w.add<tool::scene::DetailLevelComp>(mob, tool::scene::DetailLevelComp{});
  const tool::Entity simple = ed.make("DetailSimple");
  w.add<MeshRenderer>(simple, MeshRenderer{});
  w.add<Parent>(simple, Parent{mob});
  tool::scene::DetailLevelComp only;
  only.onlyFar = true;
  w.add<tool::scene::DetailLevelComp>(simple, only);
  ed.startPlay();
  const auto at = [&](float z) { w.get<Transform>(mob)->pos[2] = z; stepDetail(ed); };

  at(-5.f);
  check(ed.play.detail.off(part) == 0 && ed.play.detail.count[0] == 1, "detail: near object keeps everything on");
  check(ed.play.detail.off(simple) == kDetailNoDraw, "detail: the simple mesh is hidden while the object is near");
  at(-200.f);
  check(ed.play.detail.off(part) == (kDetailNoSound | kDetailNoShadow | kDetailNoRayTracing | kDetailNoDraw), "detail: far parent turns the parts of its children off");
  check((ed.play.detail.off(simple) & kDetailNoDraw) == 0, "detail: far away the simple mesh takes the place of the others");
  float given = 0.f;
  int runs = 0;
  for (int i = 0; i < 12; ++i) {
    stepDetail(ed);
    float dt = 0.01f;
    if (ed.play.detail.scriptTurn(mob, dt)) { given += dt; ++runs; }
  }
  check(runs == 2 && given > 0.05f && given < 0.125f, "detail: far script runs once every six frames and receives the skipped time");
  ed.play.test.on.detail = false;
  stepDetail(ed);
  check(ed.play.detail.off(part) == 0, "detail: turning the feature off brings everything back");
  ed.play.test.on.detail = true;
  at(-200.f);
  at(-5.f);
  check(ed.play.detail.off(part) == 0, "detail: coming back near restores sound, shadow and ray tracing");

  at(-200.f);
  w.remove<tool::scene::DetailLevelComp>(mob);
  stepDetail(ed);
  check(ed.play.detail.off(part) == 0, "detail: removing the component during Play brings everything back");
  w.add<tool::scene::DetailLevelComp>(mob, tool::scene::DetailLevelComp{});
  at(-5.f);
  w.remove<tool::scene::DetailLevelComp>(simple);
  stepDetail(ed);
  check(ed.play.detail.off(simple) == 0, "detail: a mesh that is no longer the simple one shows up again");
  at(-200.f);
  check((ed.play.detail.off(part) & kDetailNoDraw) == 0, "detail: without a simple mesh the parts stay on the screen");

  // Tocar som nao pode marcar os nomes como mudados: o indice de nomes dos scripts seria refeito a cada tiro.
  w.add<AudioSource>(mob, AudioSource{});
  const auto names = std::as_const(w).epochOf<Name>();
  ed.playSource(mob);
  check(std::as_const(w).epochOf<Name>() == names, "playSource: playing a sound does not mark the names as changed");
  // Som curto fora do alcance: nem abre o arquivo (que nao existe) nem avisa.
  AudioSource& distant = *w.get<AudioSource>(mob);
  std::snprintf(distant.clip, sizeof distant.clip, "%s", "Assets/nao_existe.wav");
  distant.spatial = true; distant.loop = false; distant.maxDistance = 10.f;
  const std::size_t warned = tool::debug().count(tool::Severity::Warning);
  ed.playSource(mob);
  check(tool::debug().count(tool::Severity::Warning) == warned && ed.playingSources.empty(), "playSource: a short sound out of reach is skipped without a warning");
  ed.stopPlay();
}

// Chaves do console: congelam a parte, religam, e o Stop devolve tudo.
inline void checkGameSwitches(PhysicsLinkScene s, const SelfTestCheck& check) {
  Editor& ed = s.ed;
  const tool::Entity ball = s.solid("SwitchBall", 1, 0.f, 20.f, 0.f, 0.5f, 0.5f, 0.5f, 1.f);
  const auto y = [&] { return ed.scene.world().get<Transform>(ball)->pos[1]; };
  ed.startPlay();
  s.run(10);
  const float falling = y();
  check(falling < 20.f, "switches: the ball falls");
  ed.play.test.on.physics = false;
  s.run(20);
  check(y() == falling, "switches: physics off freezes the ball");
  ed.play.test.on.physics = true;
  s.run(10);
  check(y() < falling, "switches: physics on lets it fall again");
  ed.play.test.on.physics = false;
  ed.stopPlay();
  ed.startPlay();
  check(ed.play.test.on.physics, "switches: Stop turns every part on again");
  ed.stopPlay();
}

}  // namespace editor
