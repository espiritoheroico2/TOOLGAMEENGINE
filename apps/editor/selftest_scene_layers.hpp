// Autoteste das camadas da cena no editor de verdade: comandos, arquivo da cena, duplicar, objeto novo na aba aberta e o
// arraste para a aba da Hierarchy com desfazer.
#pragma once

#include "editor_state.hpp"
#include "hierarchy_panel.hpp"
#include "selftest_mcp_cmds.hpp"   // McpRun

// Ponto de entrada da janela (editor_workspace_hierarchy.cpp).
void applyHierarchyRequests(editor::Editor& ed, const editor::hierarchy_panel::Requests& reqs);

namespace editor {

template <class Check>
inline void runSceneLayerChecks(Editor& ed, Check&& check) {
  namespace hp = hierarchy_panel;
  namespace sl = scene_layers;
  tool::World& w = ed.scene.world();
  const UndoState before = ed.captureState();
  McpRun run{consoleHostOf(ed), {}, {}, {}};
  const auto layer = [&](const char* name) { return sl::layerOf(w, ed.findByName(name)); };

  check(before.data.find("sceneLayer") == std::string::npos, "old_scene_has_no_layers: a scene without layers is saved as before");
  check(run("layer.create LkHud") && run("layer.create LkFx") && run("obj.create LkCar") && run("obj.create LkDoor empty 0 0 0 LkCar"), "scene layers: create layers and objects");
  std::uint32_t hud = 0, fx = 0;
  check(sl::resolve(w, "LkHud", hud) && sl::resolve(w, "LkFx", fx), "scene layers: the new layers are found by name");
  check(!run("layer.create LkHud") && run.code == "bad_arg" && !run("obj.set_scene_layer LkCar nope") && !run("layer.delete Default"),
        "set_scene_layer_refuses_bad_input: repeated name, unknown layer and Default are refused");

  const tool::Entity car = ed.findByName("LkCar");
  ed.undoReset();
  hp::Requests drop;
  drop.emplace_back(hp::Act::SetLayer, hierarchy_model::MakeId(car.index, car.generation), hud);
  applyHierarchyRequests(ed, drop);
  const bool moved = layer("LkCar") == hud && layer("LkDoor") == hud;
  check(moved && ed.undo() && layer("LkCar") == 0 && layer("LkDoor") == 0 && ed.redo() && layer("LkDoor") == hud,
        "drop_on_layer_tab_moves_children_and_undoes: one step moves the object and its children");

  check(run("obj.create LkKnob empty 0 0 0 LkCar") && layer("LkKnob") == hud, "scene layers: a new child is born in the parent's layer");
  hp::Requests open;
  open.emplace_back(hp::Act::ShowLayer, hierarchy_model::NoId, fx);
  applyHierarchyRequests(ed, open);
  check(run("obj.create LkSpark") && layer("LkSpark") == fx && run("obj.duplicate LkCar LkCar2") && layer("LkCar2") == hud,
        "scene layers: a new object is born in the open tab and a copy keeps its layer");

  SceneFile out = ed.sceneInfo, in;
  out.name = "LkLayers";
  tool::Scene other;
  check(saveSceneFile(ed.project, ed.scene, out) && loadSceneFile(ed.project, other, "LkLayers", in) && sl::find(other.world(), hud) &&
            sl::find(other.world(), hud)->name == "LkHud",
        "scene_layers_round_trip: the scene file keeps the layers");
  std::error_code ec;
  fs::remove(ed.project.scenePath("LkLayers"), ec);

  check(run("layer.delete LkHud") && layer("LkCar") == 0 && ed.undo() && layer("LkCar") == hud,
        "delete_layer_returns_objects_to_default: and undo brings the layer back");
  ed.restoreState(before);
  ed.undoReset();
}

}  // namespace editor
