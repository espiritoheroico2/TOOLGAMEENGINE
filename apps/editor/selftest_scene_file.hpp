// Autoteste de salvar, abrir e desfazer: nenhum caminho pode perder o trabalho (processo 008). Usa projetos temporarios proprios.
#pragma once

#include "editor_menu_controller.hpp"
#include "editor_state.hpp"
#include "undo.hpp"

#include <string>

namespace editor {

template <class Check>
inline void runUndoLimitChecks(Check&& check) {
  UndoStack u;
  int n = 0;
  const auto state = [&n](std::size_t bytes) { std::string s(bytes, 'a'); s += std::to_string(n++); return UndoState{std::move(s), -1}; };
  u.reset(state(1u << 20));
  for (int i = 0; i < 40; ++i) { u.commit(state(1u << 20)); (void)u.undo(); }
  for (int i = 0; i < 4; ++i) u.commit(state(1u << 20));
  check(u.undoCount() == 4, "undo: edits after many undos keep their steps");
  for (int i = 0; i < 40; ++i) u.commit(state(1u << 20));
  check(u.undoCount() >= 14 && u.undoCount() <= 16, "undo: the 16 MB limit still drops the oldest steps");
  u.reset(state(20u << 20));
  u.commit(state(20u << 20));
  check(u.undoCount() == 1, "undo: a scene larger than the limit still undoes one step");
}

template <class Check>
inline void runSceneFileChecks(Editor& ed, const fs::path& tmp, Check&& check) {
  runUndoLimitChecks(check);
  check(ed.saveScene(), "scene file: save before the checks");
  const fs::path keepRoot = ed.project.root;
  const std::string keepScene = ed.sceneInfo.name;
  const fs::path a = tmp / "cenas_a", b = tmp / "cenas_b";
  const auto text = [](const fs::path& p) { std::string s; return readTextFile(p, s) ? s : std::string("?"); };
  const auto scenes = [](const fs::path& root) { return root / "Scenes"; };
  std::error_code ec;
  fs::create_directories(scenes(a), ec);
  fs::create_directories(scenes(b), ec);

  // Cena pedida ilegivel e nenhuma outra abre: a que esta no disco nao pode ser trocada pela cena padrao.
  ed.project.root = a;
  ed.sceneInfo = SceneFile{};
  writeTextFile(scenes(a) / "Main.scene.json", "{ quebrada");
  ed.refreshScenes();
  check(ed.openFirstScene("Main") && ed.sceneInfo.name == "Main_2" && text(scenes(a) / "Main.scene.json") == "{ quebrada", "scene file: an unreadable Main is kept and a free name is used");
  ed.sceneInfo.name = "Boa";
  check(ed.saveScene(), "scene file: a second scene");
  const std::string good = text(scenes(a) / "Boa.scene.json");
  check(ed.openFirstScene("Main") && ed.sceneInfo.name == "Boa" && text(scenes(a) / "Boa.scene.json") == good, "scene file: with the asked scene broken, the first good one opens unchanged");

  // Salvar no Play grava a cena de antes do Play.
  const tool::Entity box = ed.makeMesh("PlayBox", 0, 0, 5, 0);
  ed.scene.world().add<PhysicsComp>(box, PhysicsComp{});
  check(ed.saveScene(), "scene file: save with a falling box");
  const std::string before = text(scenes(a) / "Boa.scene.json");
  ed.startPlay();
  for (int i = 0; i < 30; ++i) ed.tick(1.0 / 60.0);
  const Transform* moved = ed.scene.world().get<Transform>(ed.findByName("PlayBox"));
  check(moved && moved->pos[1] < 4.9f && ed.saveScene() && text(scenes(a) / "Boa.scene.json") == before, "scene file: saving during Play writes the scene from before Play");
  ed.stopPlay();

  // Nao gravou (o destino e uma pasta): a cena aberta continua aberta, com os objetos.
  fs::create_directories(scenes(a) / "Presa.scene.json", ec);
  ed.sceneInfo.name = "Presa";
  check(!ed.openScene("Boa") && ed.sceneInfo.name == "Presa" && ed.scene.world().alive(ed.findByName("PlayBox")), "scene file: opening another scene stops when the save fails");
  check(!ed.newScene("Outra") && ed.sceneInfo.name == "Presa", "scene file: a new scene stops when the save fails");
  switchProject(ed, b.string());
  check(ed.project.root == a && ed.sceneInfo.name == "Presa", "scene file: opening another project stops when the save fails");
  ed.sceneInfo.name = "Boa";
  fs::remove_all(scenes(a) / "Presa.scene.json", ec);

  // Trocar de projeto: a cena de A nao pode aparecer em B nem substituir a de mesmo nome.
  check(ed.saveScene(), "scene file: project A saved");
  fs::copy_file(scenes(a) / "Main_2.scene.json", scenes(b) / "Alfa.scene.json", ec);
  fs::copy_file(scenes(a) / "Main_2.scene.json", scenes(b) / "Boa.scene.json", ec);
  const std::string other = text(scenes(b) / "Boa.scene.json");
  switchProject(ed, b.string());
  check(ed.project.root == b && ed.sceneInfo.name == "Alfa" && other != "?" && text(scenes(b) / "Boa.scene.json") == other, "scene file: opening another project does not write the old scene into it");

  ed.project.root = keepRoot;
  ed.projSettings.load(ed.project);
  ed.lib.clear();
  ed.refreshScenes();
  check(ed.openScene(keepScene, false), "scene file: back to the test project");
  fs::remove_all(a, ec);
  fs::remove_all(b, ec);
}

}  // namespace editor
