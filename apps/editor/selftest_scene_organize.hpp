// Autoteste: Canvas na janela Scene, "Canvas Group" e "Organize objects".
#pragma once

#include "editor_state.hpp"

#include <cstring>
#include <string>

namespace editor {

template <class Check>
inline void runSceneOrganizeChecks(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  clearScene(ed.scene, true);
  tool::World& w = ed.scene.world();
  const tool::Entity a = ed.makeCanvas();
  check(!w.alive(ed.parentOf(a)), "canvas group: a single canvas stays loose");
  const tool::Entity b = ed.makeCanvas();
  const tool::Entity group = ed.parentOf(a);
  check(w.alive(group) && ed.parentOf(b) == group && !w.has<CanvasComp>(group), "canvas group: two canvases share one group");
  check(ed.parentOf(ed.makeCanvas()) == group, "canvas group: the third canvas joins the same group");

  CanvasSceneView view;
  check(view.shows(w, a, {}) && view.shows(w, b, {}), "scene canvas: nothing selected shows all");
  check(view.shows(w, a, a) && !view.shows(w, b, a), "scene canvas: a selected canvas hides the others");
  view.hideAll = true;
  check(!view.shows(w, a, {}) && view.shows(w, a, a), "scene canvas: hide all keeps only the selected one");

  const tool::Entity box = ed.makeMesh("OrgBox", 0, 0.f, 0.f, 0.f), child = ed.makeMesh("OrgChild", 0, 1.f, 0.f, 0.f);
  const tool::Entity mine = ed.makeMesh("OrgMine", 0, 2.f, 0.f, 0.f), smoke = ed.make("OrgSmoke");
  ed.setParent(child, box, true);
  w.add<ParticleFxComp>(smoke);
  std::string err;
  const std::uint32_t own = scene_layers::create(w, ed.ensureEntityManager(), "OrgOwn", err);
  scene_layers::put(w, mine, own);
  check(ed.organizeObjects(err) > 0 && err.empty(), "organize: objects receive layers");
  const auto in = [&](tool::Entity e, const char* name) {
    std::uint32_t id = 0;
    return scene_layers::resolve(w, name, id) && scene_layers::layerOf(w, e) == id;
  };
  check(in(box, "Environment") && in(child, "Environment"), "organize: the children follow the parent");
  check(in(smoke, "Efx") && in(a, "Hud") && in(group, "Hud"), "organize: particles and canvases go to their layers");
  check(scene_layers::layerOf(w, mine) == own, "organize: a layer chosen by the user is kept");
  check(ed.organizeObjects(err) == 0, "organize: running it again changes nothing");
  ed.restoreState(before);
}

}  // namespace editor
