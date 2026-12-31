// Autotestes da matriz local guardada (processo 114, parte A). Mexe na cena: quem chama restaura.
#pragma once

#include "editor_state.hpp"
#include "object_factory.hpp"

#include <cmath>
#include <string>
#include <vector>

namespace editor {
namespace hier_fast_test {

// Compara todo objeto com a conta sem cache. Tolerancia relativa: a ordem do produto muda o ultimo bit.
inline bool allMatch(Editor& ed) {
  ed.renderWorldMatCacheActive_ = true;
  ed.beginWorldMatFrame();
  bool ok = true;
  ed.scene.world().eachAlive([&](tool::Entity e) {
    if (!ed.scene.world().has<Transform>(e)) return;
    const tool::Mat4 fast = ed.worldMat(e), plain = ed.worldMatWalk(e);
    for (int c = 0; c < 4; ++c)
      for (int r = 0; r < 4; ++r) ok = ok && std::fabs(fast.m[c][r] - plain.m[c][r]) <= 1e-4f * (1.f + std::fabs(plain.m[c][r]));
  });
  ed.renderWorldMatCacheActive_ = false;
  return ok;
}

// Braco com 6 niveis e escala desigual; o ultimo e o relogio.
inline std::vector<tool::Entity> makeArm(Editor& ed) {
  auto& w = ed.scene.world();
  std::vector<tool::Entity> arm;
  for (int i = 0; i < 6; ++i) {
    const tool::Entity e = ed.make(("Arm" + std::to_string(i)).c_str());
    Transform t;
    t.pos[0] = 0.4f * static_cast<float>(i); t.pos[1] = 0.1f; t.rot[1] = 17.f * static_cast<float>(i); t.rot[2] = 9.f;
    t.scale[0] = 1.1f; t.scale[2] = 0.9f;
    *w.get<Transform>(e) = t;
    if (i > 0) w.add<Parent>(e, Parent{arm.back()});
    arm.push_back(e);
  }
  return arm;
}

template <class Check>
inline void runEditChecks(Editor& ed, std::vector<tool::Entity>& arm, Check&& check) {
  auto& w = ed.scene.world();
  w.get<Transform>(arm[5])->rot[0] = 40.f;
  check(allMatch(ed), "hier fast: editing the child itself updates its matrix");
  w.get<Transform>(arm[2])->rot[0] = 33.f; w.get<Transform>(arm[4])->pos[2] = -2.f; w.get<Transform>(arm[0])->pos[0] = 8.f;
  check(allMatch(ed), "hier fast: parent, child and grandchild changed in the same frame");
  w.get<Parent>(arm[5])->e = arm[1];
  check(allMatch(ed), "hier fast: changing the parent");
  w.setDormant(arm[3], true);
  w.get<Transform>(arm[3])->pos[1] = 5.f; w.get<Transform>(arm[0])->rot[1] = 71.f;
  check(allMatch(ed), "hier fast: a dormant object in the middle of the chain");
  w.setDormant(arm[3], false);
  check(allMatch(ed), "hier fast: waking it up again");
  w.destroy(arm[5]);
  const tool::Entity again = ed.make("ArmAgain");
  w.get<Transform>(again)->pos[0] = -3.f; w.add<Parent>(again, Parent{arm[4]});
  check(allMatch(ed), "hier fast: a reused index does not inherit the old local matrix");
  arm[5] = again;
  w.destroy(arm[2]);
  check(allMatch(ed), "hier fast: destroying a parent turns its children into roots");
}

template <class Check>
inline void runUndoChecks(Editor& ed, Check&& check) {
  clearScene(ed.scene, true);
  const std::vector<tool::Entity> arm = makeArm(ed);
  ed.undoReset();
  (void)allMatch(ed);
  const UndoState start = ed.captureState();
  ed.scene.world().get<Transform>(arm[4])->rot[0] = 66.f;
  (void)allMatch(ed);
  const UndoState moved = ed.captureState();
  ed.restoreState(start);
  check(allMatch(ed), "hier fast: matrices are right after undo");
  ed.restoreState(moved);
  check(allMatch(ed), "hier fast: matrices are right after redo");
}

}  // namespace hier_fast_test

template <class Check>
inline void runHierFastChecks(Editor& ed, Check&& check) {
  using namespace hier_fast_test;
  const bool before = ed.wmLocal_.enabled;
  ed.wmLocal_.clear();
  ed.wmLocal_.enabled = true;
  clearScene(ed.scene, true);
  std::vector<tool::Entity> arm = makeArm(ed);
  check(allMatch(ed), "hier fast: first frame equals the plain result");
  auto& w = ed.scene.world();
  w.get<Transform>(arm[0])->pos[0] = 1.f;
  check(allMatch(ed), "hier fast: moving the root moves the whole arm");
  const unsigned long long built = ed.wmLocal_.computed;
  w.get<Transform>(arm[0])->pos[0] = 2.f;
  check(allMatch(ed) && ed.wmLocal_.computed == built, "hier fast: moving the root again builds no local matrix");
  runEditChecks(ed, arm, check);
  runUndoChecks(ed, check);
  ed.wmLocal_.enabled = false;
  ed.wmLocal_.clear();
  ed.scene.world().get<Transform>(ed.findByName("Arm0"))->pos[0] = 12.f;
  check(allMatch(ed), "hier fast: turned off, the result is the same");
  ed.wmLocal_.enabled = before;
}

}  // namespace editor
