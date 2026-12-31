// Autoteste das consultas de fisica no Play de verdade: 3D e 2D separados, o proprio objeto ignorado e o desenho de .debug().
#pragma once
#include "editor_state.hpp"
#include "play_queries.hpp"

#include <cmath>
#include <string>

namespace editor {

// Paginas da Ajuda com scripts completos, e os trechos delas que sao um arquivo inteiro.
inline bool helpPageHasScripts(const std::string& id) {
  return id == "script_examples" || id.rfind("tutorial_", 0) == 0 || id.rfind("easy_", 0) == 0;
}
inline bool isFullScript(const std::string& code) {
  return code.find("ToolScript_") != std::string::npos || code.find("core/easy.hpp") != std::string::npos;
}

// BUG-440: desligar um efeito congelava no ar as particulas que ja tinham nascido.
template <class Check>
inline void runParticleSwitchCheck(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  const tool::Entity e = ed.make("SwitchFx");
  ParticleFxComp fx;
  fx.fx = tool::particles::effectFromText(R"({"emitter":{"rate":200},"init":{"life":[0.4,0.4]}})").value_or(tool::particles::Effect{});
  ed.scene.world().add<ParticleFxComp>(e, fx);
  const auto run = [&](int frames) { for (int i = 0; i < frames; ++i) ed.updateFx(1.f / 30.f); };
  const auto alive = [&] { const auto it = ed.fxRt.find(e.index); return it == ed.fxRt.end() ? std::size_t{0} : ed.fxRuntimeAlive(it->second); };
  run(6);
  const std::size_t shown = alive();
  ed.scene.world().get<ParticleFxComp>(e)->emit(false);
  run(20);
  check(shown > 0 && alive() == 0, "particles: switched off, the ones in the air finish instead of freezing");
  ed.restoreState(before);
}

template <class Check>
inline void runPlayQueryChecks(Editor& ed, Check&& check) {
  runParticleSwitchCheck(ed, check);
  const UndoState before = ed.captureState();
  clearScene(ed.scene, true);
  auto& w = ed.scene.world();
  const auto box3D = [&](const char* name, float x) {
    const tool::Entity e = ed.make(name);
    *w.get<Transform>(e) = Transform{};
    w.get<Transform>(e)->pos[0] = x;
    PhysicsComp p;
    p.body = 0;
    w.add<PhysicsComp>(e, p);
  };
  box3D("QSelf", 0.f);
  box3D("QWall", 5.f);
  const tool::Entity flat = ed.makeSprite("QFlat", 0.f, 5.f, 0.f);
  RigidBody2DComp body;
  body.mass = 0.f;
  w.add<RigidBody2DComp>(flat, body);
  ed.startPlay();
  ed.tick(1.0 / 60.0);

  const tool::Entity self = ed.findByName("QSelf");
  ToolCastQuery q{};
  q.space = 3; q.shape = TOOL_CAST_RAY; q.direction[0] = 1.f; q.maxDistance = 20.f;
  ToolCastHit h{};
  check(castPhysics(ed, self, q, h) && std::string(h.name) == "QWall" && std::fabs(h.distance - 4.5f) < 0.02f && h.normal[0] < -0.99f,
        "queries: a 3D ray skips its own object and names the wall");
  q.shape = TOOL_CAST_ROUND; q.size[0] = 0.5f;
  check(castPhysics(ed, self, q, h) && std::fabs(h.distance - 4.f) < 0.02f, "queries: a sphere stops one radius earlier");
  q.shape = TOOL_CAST_BOX; q.size[0] = q.size[1] = q.size[2] = 0.25f;
  check(castPhysics(ed, self, q, h) && std::fabs(h.distance - 4.25f) < 0.02f, "queries: a box stops half a side earlier");
  check(ed.play.castTraces.empty(), "queries: nothing is drawn without debug");
  q.maxDistance = 1.f; q.draw = true;
  check(!castPhysics(ed, self, q, h) && ed.play.castTraces.size() == 1 && !ed.play.castTraces[0].found, "queries: debug keeps the free path to draw");

  q = {};
  q.space = 2; q.origin[1] = 9.f; q.direction[1] = -1.f; q.maxDistance = 20.f;
  check(castPhysics(ed, self, q, h) && std::string(h.name) == "QFlat" && h.normal[1] > 0.99f, "queries: a 2D ray finds the 2D body");
  const float ray = h.distance;
  q.shape = TOOL_CAST_ROUND; q.size[0] = 0.5f;
  check(castPhysics(ed, self, q, h) && std::fabs(ray - h.distance - 0.5f) < 0.02f, "queries: a circle stops one radius earlier");
  q.space = 3;
  check(!castPhysics(ed, self, q, h), "queries: the 3D world does not see the 2D body");
  ed.stopPlay();
  ed.restoreState(before);
}

}  // namespace editor
