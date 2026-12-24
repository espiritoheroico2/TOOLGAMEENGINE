#pragma once

// Autoteste das ferramentas da Hierarchy e da Scene pelos mesmos pedidos que as janelas mandam ao host:
// cadeado herdado, presos gravados por cena e destaque que nao muda a cor do objeto (BUG-016).

#include "editor_state.hpp"
#include "hierarchy_panel.hpp"
#include "hierarchy_pins_file.hpp"
#include "lock_state.hpp"
#include "scene_view_panel.hpp"
#include "selftest_context.hpp"

#include <cstdint>
#include <filesystem>
#include <utility>
#include <vector>

// Pontos de entrada das janelas (editor_workspace_hierarchy.cpp e editor_view_scene.cpp).
void applyHierarchyRequests(editor::Editor& ed, const editor::hierarchy_panel::Requests& reqs);
void applySceneRequests(editor::Editor& ed, const editor::scene_view_panel::Requests& r);

namespace editor {

inline void checkParentLock(Editor& ed, const SelfTestCheck& check) {
  namespace hp = hierarchy_panel;
  tool::World& w = ed.scene.world();
  const auto id = [](tool::Entity e) { return hierarchy_model::MakeId(e.index, e.generation); };
  const auto send = [&](hp::Act act, tool::Entity e, tool::Entity parent = {}) {
    hp::Requests r;
    r.emplace_back(act);
    r.back().id = id(e);
    r.back().parent = id(parent);
    applyHierarchyRequests(ed, r);
  };
  const tool::Entity car = ed.make("LkCar"), door = ed.make("LkDoor"), knob = ed.make("LkKnob"), other = ed.make("LkOther");
  ed.setParent(door, car, false);
  ed.setParent(knob, door, false);
  send(hp::Act::ToggleLocked, car);
  check(w.has<Locked>(car) && !w.has<Locked>(knob) && lockSource(w, knob) == LockSource::Parent, "lock: locking the parent locks the whole subtree without marking the children");

  ed.selected = knob;
  const float x = w.get<Transform>(knob)->pos[0];
  scene_view_panel::Requests move;
  move.pos = std::array<float, 3>{x + 5.f, 0.f, 0.f};
  applySceneRequests(ed, move);
  check(w.get<Transform>(knob)->pos[0] == x, "lock: the Scene gizmo does not move a child of a locked parent");
  send(hp::Act::Delete, knob);
  check(w.alive(knob) && !w.isDormant(knob), "lock: a child of a locked parent is not deleted");
  send(hp::Act::Detach, knob);
  send(hp::Act::Reparent, other, door);
  check(ed.parentOf(knob) == door && !w.alive(ed.parentOf(other)), "lock: nothing leaves or enters a locked parent");

  send(hp::Act::ToggleLocked, car);
  ed.selected = knob;
  applySceneRequests(ed, move);
  check(!isLocked(w, knob) && w.get<Transform>(knob)->pos[0] == x + 5.f, "lock: unlocking the parent gives the children back");
  ed.destroy(car);
  ed.destroy(other);
  ed.selected = {};
}

inline void checkPinsFile(Editor& ed, const SelfTestCheck& check) {
  namespace pins = hierarchy_pins;
  const std::filesystem::path dir = ed.project.root / "SelftestPins";
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  const std::vector<hierarchy_model::PinPath> a{{"0:Rua", "1:Poste"}}, b{{"0:Casa"}};
  check(pins::load(dir, "A").empty() && !std::filesystem::exists(pins::file(dir)), "pins: opening a project creates no file");
  check(pins::save(dir, "A", a) && pins::save(dir, "B", b) && pins::load(dir, "A") == a && pins::load(dir, "B") == b, "pins: each scene keeps its own list");
  check(pins::save(dir, "A", {}) && pins::load(dir, "A").empty() && pins::load(dir, "B") == b, "pins: releasing one scene keeps the other");
  writeTextFile(pins::file(dir), "{ broken");
  std::string text;
  check(!pins::save(dir, "A", a) && readTextFile(pins::file(dir), text) && text == "{ broken", "pins: a file that cannot be read is not overwritten");
  std::filesystem::remove_all(dir, ec);
}

inline void checkSelectionColor(Editor& ed, const SelfTestCheck& check) {
  const tool::Entity e = ed.makeMesh("SelColor", 0, 0, 0, 0);
  tool::Camera cam;
  cam.eye = {0.f, 0.f, 3.f};
  cam.target = {0.f, 0.f, 0.f};
  const int api = std::exchange(ed.apiActive, 0);   // renderizador por software: os pixels saem na mesma chamada
  const auto image = [&](tool::Entity sel) {
    ed.selected = sel;
    const tool::u8* px = ed.renderView(cam, 64, 48);
    return px ? std::vector<tool::u8>(px, px + 64 * 48 * 4) : std::vector<tool::u8>{};
  };
  const auto off = image({}), on = image(e);
  ed.apiActive = api;
  check(!off.empty() && off == on, "selection: selecting an object does not change its color");
  check(styleFrom("", false) == SelectionStyle::None && styleFrom("", true) == SelectionStyle::Outline && styleFrom("box") == SelectionStyle::Box,
        "selection: the old on/off setting becomes a style");
  ed.destroy(e);
  ed.selected = {};
}

inline void runEditorUsabilityChecks(Editor& ed, const SelfTestCheck& check) {
  const tool::Entity before = ed.selected;
  checkParentLock(ed, check);
  checkPinsFile(ed, check);
  checkSelectionColor(ed, check);
  ed.selected = ed.scene.world().alive(before) ? before : tool::Entity{};
}

}  // namespace editor
