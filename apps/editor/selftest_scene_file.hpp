// Autoteste de salvar, abrir e desfazer: nenhum caminho pode perder o trabalho (processo 008). Usa projetos temporarios proprios.
#pragma once

#include "console_scene_util.hpp"
#include "editor_menu_controller.hpp"
#include "editor_quit.hpp"
#include "editor_shortcuts.hpp"
#include "editor_state.hpp"
#include "theme.hpp"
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

// Limite de tamanho e caminhos longos: o que foi gravado tem de voltar igual.
template <class Check>
inline void runSceneRoundTripChecks(Editor& ed, const fs::path& tmp, Check&& check) {
  const fs::path big = tmp / "Grande.scene.json";
  tool::Json j = tool::Json::object();
  j.set("notes", std::string(17u << 20, 'x'));
  const auto back = writeSceneText(big, j.dump()) ? readSceneJson(big) : std::nullopt;
  check(back && (*back)["notes"].asString().size() == (17u << 20), "scene file: a scene above 16 MB opens again");
  check(!writeSceneText(big, std::string(2048, 'y'), 1024) && readSceneJson(big), "scene file: a scene above the limit is refused and the old file stays");
  std::error_code ec;
  fs::remove(big, ec);

  const std::string longPath = "Assets/Narrative/" + std::string(170, 'n') + ".narr.json";
  SceneFile out = ed.sceneInfo, in;
  out.name = "Longa"; out.narrative = longPath; out.script = "Assets/Scripts/Curto.tool.cpp";
  tool::Scene other;
  check(saveSceneFile(ed.project, other, out) && loadSceneFile(ed.project, other, "Longa", in) && in.narrative == longPath && in.script == out.script,
        "scene file: a long Narrative path survives the round trip");
  fs::remove(ed.project.scenePath("Longa"), ec);
}

// Cena com objetos demais recusa ao abrir e ao salvar; Desfazer e Stop nunca apagam a cena (plano 22, etapa 2).
template <class Check>
inline void runSceneLimitChecks(Editor& ed, Check&& check) {
  std::error_code ec;
  const auto count = [](tool::Scene& s) { std::size_t n = 0; s.world().eachEntity([&](tool::Entity) { ++n; }); return n; };
  SceneFile out = ed.sceneInfo, in;
  out.name = "Limite";
  tool::Scene many, open;
  for (int i = 0; i < 11; ++i) many.world().add<Name>(many.world().create(), Name{});
  open.world().add<Name>(open.world().create(), Name{});
  check(saveSceneFile(ed.project, many, out), "scene limit: the test scene is saved");
  std::string err;
  check(!loadSceneFile(ed.project, open, "Limite", in, &err, 10) && count(open) == 1 && err.find("11 objects") != std::string::npos,
        "scene_over_limit_is_refused_and_keeps_open_scene");
  check(!saveSceneFile(ed.project, open, out, 0) && loadSceneFile(ed.project, open, "Limite", in, nullptr, 11) && count(open) == 11,
        "save_over_limit_keeps_file and scene_at_limit_opens_complete");
  check(!writeSceneEntities(ed.project, out, "[]", 11, 10) && loadSceneFile(ed.project, open, "Limite", in) && count(open) == 11,
        "save_over_limit_keeps_file: the copy taken before Play follows the same limit");
  fs::remove(ed.project.scenePath("Limite"), ec);

  const UndoState before = ed.captureState();
  const std::size_t live = ed.scene.world().liveCount();
  check(!ed.restoreState(UndoState{"[{", -1}) && ed.scene.world().liveCount() == live, "undo_with_broken_snapshot_keeps_scene");
  UndoState large = before;
  large.data.insert(1, std::string(17u << 20, ' '));   // mais de 16 MB: o limite padrao do leitor de JSON
  check(ed.restoreState(large) && ed.scene.world().liveCount() == live, "undo and Stop bring back a scene above 16 MB");
  ed.restoreState(before);
  ed.undoReset();
}

// Tecla usada pelo Sprite Editor ou Mesh Editor nao pode agir tambem na cena.
template <class Check>
inline void runShortcutChecks(Editor& ed, Check&& check) {
  scene_cmds::detail::beginSceneEdit(ed);
  const tool::Entity e = ed.make("AtalhoTeste", true);
  scene_cmds::detail::commitSceneEdit(ed);
  bool quit = false;
  SDL_KeyboardEvent k{};
  k.key = SDLK_Z; k.mod = SDL_KMOD_LCTRL;
  globalShortcut(ed, k, false, true, quit);
  check(ed.scene.world().alive(e), "shortcut: Ctrl+Z used by an editor window keeps the scene");
  globalShortcut(ed, k, false, false, quit);
  check(ed.findByName("AtalhoTeste") == tool::Entity{} && !quit, "shortcut: Ctrl+Z outside those windows undoes the scene");
}

// Sair: gravou, fecha; nao gravou, o editor continua aberto e pergunta.
template <class Check>
inline void runQuitChecks(Editor& ed, Check&& check) {
  std::error_code ec;
  const std::string keep = ed.sceneInfo.name;
  std::function<void()> yes;
  int asked = 0;
  const ConfirmFn ask = [&](std::string, std::string, std::string, std::string, std::function<void()> ok, bool) { ++asked; yes = std::move(ok); };
  QuitState q;
  bool quit = false;
  fs::create_directories(ed.project.scenePath("PresaSair"), ec);
  ed.sceneInfo.name = "PresaSair";
  requestQuit(ed, q.wants, ask);
  check(asked == 1 && !q.wants, "quit: asks first");
  yes();
  stepQuit(ed, q, quit, true, ask);
  check(!quit && asked == 2 && !q.settled, "quit: a failed save keeps the editor open and asks again");
  yes();
  stepQuit(ed, q, quit, true, ask);
  check(quit && q.settled && !q.failed, "quit: leaving without saving is the user's choice");
  QuitState automatic;
  finishQuit(ed, automatic, true);
  check(automatic.failed, "quit: an automatic exit reports the failed save");
  fs::remove_all(ed.project.scenePath("PresaSair"), ec);
  ed.sceneInfo.name = keep;
  QuitState good;
  quit = false; good.wants = true;
  stepQuit(ed, good, quit, true, ask);
  check(quit && good.settled && asked == 2, "quit: a good save closes without a second question");
}

// Falha ao gravar editor_settings.json avisa uma vez com TOOL-W174 e nao esconde falha de cena na saida (BUG-298/BUG-299).
template <class Check>
inline void runSaveSettingsChecks(Editor& ed, const fs::path& tmp, Check&& check) {
  std::error_code ec;
  const fs::path prevCwd = fs::current_path(ec);
  const fs::path dir = tmp / "settings_ro";
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  struct CwdGuard {
    fs::path prev, temp;
    ~CwdGuard() {
      std::error_code e;
      if (!prev.empty()) fs::current_path(prev, e);
      fs::remove_all(temp, e);
    }
  } guard{prevCwd, dir};
  fs::current_path(dir, ec);
  check(saveSettings(ed), "settings: baseline save in temporary folder");   // zera warned antes do bloqueio
  fs::remove(dir / "editor_settings.json", ec);
  fs::create_directories(dir / "editor_settings.json", ec);
  const std::size_t w0 = tool::debug().count(tool::Severity::Warning);
  ed.statusLine.clear();
  check(!saveSettings(ed) && !ed.statusLine.empty() && tool::debug().count(tool::Severity::Warning) == w0 + 1 &&
            !tool::debug().history().empty() && tool::debug().history().back().code == "TOOL-W174",
        "settings: first failed save returns false, sets statusLine and reports TOOL-W174");
  check(!saveSettings(ed) && tool::debug().count(tool::Severity::Warning) == w0 + 1,
        "settings: consecutive failed save does not repeat TOOL-W174");
  fs::remove_all(dir / "editor_settings.json", ec);
  check(saveSettings(ed), "settings: recovery save succeeds and resets warning state");
  fs::remove(dir / "editor_settings.json", ec);
  fs::create_directories(dir / "editor_settings.json", ec);
  const std::string keepScene = ed.sceneInfo.name;
  fs::create_directories(ed.project.scenePath("PresaCfg"), ec);
  ed.sceneInfo.name = "PresaCfg";
  check(!closeSaving(ed) && ed.statusLine.find("PresaCfg") != std::string::npos,
        "quit: failed settings save does not overwrite scene failure statusLine");
  fs::remove_all(ed.project.scenePath("PresaCfg"), ec);
  ed.sceneInfo.name = keepScene;
  fs::remove_all(dir / "editor_settings.json", ec);
  check(saveSettings(ed), "settings: clean warning state after combined quit check");
}

// Theme::save grava via .tmp + rename sem perder arquivo existente; SaveProject preserva erro de cena.
template <class Check>
inline void runThemeAndSaveProjectChecks(Editor& ed, const fs::path& tmp, Check&& check) {
  std::error_code ec;
  const fs::path themePath = tmp / "theme_atomic.json";
  const fs::path themeTmp = fs::path(themePath.string() + ".tmp");
  fs::remove_all(themePath, ec);
  fs::remove_all(themeTmp, ec);
  Theme out;
  out.base.rounding = 7.f;
  check(out.save(themePath.string(), "Atomico"), "theme: save writes valid json");
  fs::create_directories(themeTmp, ec);
  out.base.rounding = 1.f;
  Theme loaded;
  check(!out.save(themePath.string(), "Falha") && loaded.load(themePath.string()) && loaded.base.rounding == 7.f,
        "theme: failed save preserves existing file");
  fs::remove_all(themeTmp, ec);
  fs::remove(themePath, ec);

  const fs::path dirTheme = tmp / "theme_dir.json";
  fs::create_directories(dirTheme, ec);
  check(!out.save(dirTheme.string(), "Dir") && !fs::exists(dirTheme.string() + ".tmp"),
        "theme: failed rename cleans temp file");
  fs::remove_all(dirTheme, ec);

  const std::string keepScene = ed.sceneInfo.name;
  fs::create_directories(ed.project.scenePath("PresaSaveProj"), ec);
  ed.sceneInfo.name = "PresaSaveProj";
  ed.statusLine.clear();
  bool quit = false;
  applyMenuRequest(ed, quit, nullptr, false, editor::mainmenu::Request{editor::mainmenu::Command::SaveProject});
  check(ed.statusLine != "Project saved." && ed.statusLine.find("PresaSaveProj") != std::string::npos,
        "menu SaveProject: keeps error statusLine when saveScene fails");
  fs::remove_all(ed.project.scenePath("PresaSaveProj"), ec);
  ed.sceneInfo.name = keepScene;
}

template <class Check>
inline void runSceneFileChecks(Editor& ed, const fs::path& tmp, Check&& check) {
  runUndoLimitChecks(check);
  check(ed.saveScene(), "scene file: save before the checks");
  runSceneRoundTripChecks(ed, tmp, check);
  runSceneLimitChecks(ed, check);
  runQuitChecks(ed, check);
  runSaveSettingsChecks(ed, tmp, check);
  runThemeAndSaveProjectChecks(ed, tmp, check);
  runShortcutChecks(ed, check);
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
