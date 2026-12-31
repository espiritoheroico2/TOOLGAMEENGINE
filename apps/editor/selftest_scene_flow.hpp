// Autoteste da troca de cenas no Play (plano 019): por nome e por id, mini cena, falha, Stop em cada momento e Ctrl+S.
#pragma once
#include "editor_state.hpp"
#include "scene_flow.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

namespace editor {
namespace scene_flow_test {

struct Fixture {
  Editor& ed;
  std::string before = ed.sceneInfo.name;

  explicit Fixture(Editor& e) : ed(e) {
    write("FlowA", "OnlyInA", "");
    write("FlowB", "OnlyInB", R"({"version":1,"variables":{"coins":{"type":"number","value":5},"fresh":{"type":"number","value":7},"saved":{"type":"number","value":0}},
      "nodes":[{"id":"s","type":"start"},{"id":"t","type":"trigger","event":"Save"},{"id":"w","type":"set","var":"saved","value":1}],"links":[{"from":"t","to":"w"}]})");
    write("FlowMini", "OnlyInMini", "");
    writeTextFile(ed.project.scenePath("FlowBroken"), "{ this is not json");
    ed.refreshScenes();
    ed.openScene("FlowA");
  }
  ~Fixture() {
    if (ed.playing) ed.stopPlay();
    ed.openScene(before);
    std::error_code ec;
    for (const char* n : {"FlowA", "FlowB", "FlowMini", "FlowBroken"}) fs::remove(ed.project.scenePath(n), ec);
    ed.refreshScenes();
  }

  void write(const std::string& name, const char* object, const std::string& graph) {
    tool::Scene scene;
    const tool::Entity e = scene.world().create();
    Name n;
    std::snprintf(n.text, sizeof n.text, "%s", object);
    scene.world().add<Name>(e, n);
    scene.world().add<Transform>(e, Transform{});
    SceneFile info;
    info.name = name;
    if (!graph.empty()) {
      info.narrative = "Assets/" + name + ".graph.json";
      writeTextFile(ed.project.resolve(info.narrative), graph);
    }
    saveSceneFile(ed.project, scene, info);
  }

  bool has(const char* object) { return ed.scene.world().alive(ed.findByName(object)); }
  bool running(const std::string& name, const char* object) { return ed.sceneInfo.name == name && has(object); }
  // Quadros de jogo ate acontecer, com limite: a carga e em outra thread.
  template <class Done>
  bool until(Done done) {
    for (int i = 0; i < 1500; ++i) {
      if (done()) return true;
      ed.tick(1.0 / 60.0);
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
  }
  bool ask(bool change, const std::string& name, const std::string& options = {}) {
    return scene_flow::request(ed, scene_flow::parseRequest(name + options, change));
  }
  std::string text(const std::string& name) {
    std::string out;
    readTextFile(ed.project.scenePath(name), out);
    return out;
  }
};

template <class Check>
void runChangeChecks(Fixture& f, Check&& check) {
  Editor& ed = f.ed;
  ed.startPlay();
  check(scene_flow::progress(ed) < 0.f, "scenes: nothing asked, progress is -1");
  check(!f.ask(true, ""), "scenes: changing without a scene asked before is refused");
  check(f.ask(false, "FlowB") && f.until([&] { return scene_flow::progress(ed) >= 1.f; }) && f.running("FlowA", "OnlyInA"),
        "scenes: loadScene prepares and stays in the current scene");
  ed.vars["coins"] = 42.f;
  check(f.ask(true, "") && f.until([&] { return f.running("FlowB", "OnlyInB"); }) && !f.has("OnlyInA"), "scenes: changeSceneOnLoad enters the scene already asked");
  check(ed.vars["coins"] == 42.f && ed.vars["fresh"] == 7.f, "scenes: a game variable survives the change and beats the initial value of the graph");
  check(!scene_flow::covering(ed), "scenes: without options there is no fade");

  scene_flow::Request byId;
  byId.change = true;
  byId.id = static_cast<int>(std::find(ed.sceneList.begin(), ed.sceneList.end(), "FlowMini") - ed.sceneList.begin());
  check(scene_flow::request(ed, byId) && f.until([&] { return f.running("FlowMini", "OnlyInMini"); }), "scenes: a scene can be asked by its id");
  byId.id = 9999;
  check(!scene_flow::request(ed, byId), "scenes: an id out of range is refused");
  check(f.ask(true, "FlowA") && f.until([&] { return f.running("FlowA", "OnlyInA"); }), "scenes: the edited scene comes back from the snapshot");
  ed.stopPlay();
  check(f.running("FlowA", "OnlyInA") && !scene_flow::home(ed), "scenes: Stop returns to the edited scene");
}

template <class Check>
void runWaitChecks(Fixture& f, Check&& check) {
  Editor& ed = f.ed;
  ed.startPlay();
  f.ask(false, "FlowB", "|miniScene=FlowMini|fade=black|seconds=0.1");
  check(f.until([&] { return scene_flow::covering(ed); }) && f.running("FlowA", "OnlyInA"), "scenes: the fade covers before the swap");
  check(f.until([&] { return f.running("FlowMini", "OnlyInMini") && !scene_flow::covering(ed); }), "scenes: the mini scene plays during the load");
  for (int i = 0; i < 30; ++i) ed.tick(1.0 / 60.0);
  check(f.running("FlowMini", "OnlyInMini"), "scenes: the mini scene stays until the game asks to leave");
  f.ask(true, "");
  check(f.until([&] { return scene_flow::covering(ed); }) && f.running("FlowMini", "OnlyInMini"), "scenes: leaving the mini scene keeps the fade of the first request");
  check(f.until([&] { return f.running("FlowB", "OnlyInB"); }), "scenes: the mini scene hands over to the target");
  f.ask(true, "FlowMini", "|leaveTime=0.3");
  f.until([&] { return scene_flow::covering(ed); });
  for (int i = 0; i < 10; ++i) { f.ask(true, "FlowMini"); ed.tick(1.0 / 60.0); }
  check(f.running("FlowB", "OnlyInB"), "scenes: leaveTime keeps the old scene for its own animation");
  check(f.until([&] { return f.running("FlowMini", "OnlyInMini"); }), "scenes: then the scene changes");
  for (int i = 0; i < 60; ++i) { ed.tick(1.0 / 60.0); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
  check(!scene_flow::covering(ed) && ed.play.flow && scene_flow::progress(ed) < 0.f, "scenes: asking every frame does not load the scene again");
  ed.stopPlay();
}

template <class Check>
void runFailureChecks(Fixture& f, Check&& check) {
  Editor& ed = f.ed;
  ed.startPlay();
  check(!f.ask(true, "FlowNowhere") && tool::debug().hasCode("TOOL-S014"), "scenes: a missing scene is refused with TOOL-S014");
  f.ask(true, "FlowBroken");
  f.until([&] { return scene_flow::progress(ed) < 0.f; });
  for (int i = 0; i < 5; ++i) ed.tick(1.0 / 60.0);
  check(f.running("FlowA", "OnlyInA") && ed.playing, "scenes: a broken scene leaves the current one running");
  check(f.ask(true, "FlowB") && f.until([&] { return f.running("FlowB", "OnlyInB"); }), "scenes: after a failure another scene still loads");
  ed.stopPlay();
  bool same = true;
  for (int i = 0; i < 20; ++i) {   // Stop com a carga no comeco, no meio e no fim
    ed.startPlay();
    f.ask(true, "FlowB", i % 2 ? "|fade=white|seconds=0.05" : "");
    for (int k = 0; k < i; ++k) { ed.tick(1.0 / 60.0); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
    ed.stopPlay();
    same &= f.running("FlowA", "OnlyInA") && !f.has("OnlyInB");
  }
  check(same, "scenes: Stop at any moment of a load returns to the edited scene");
}

template <class Check>
void runSaveChecks(Fixture& f, Check&& check) {
  Editor& ed = f.ed;
  ed.make("NotSavedYet");
  const std::string graphB = "Assets/FlowB.graph.json";
  std::string graphBefore, graphAfter;
  readTextFile(ed.project.resolve(graphB), graphBefore);
  const std::string fileB = f.text("FlowB"), openGraph = ed.narrative.path();
  ed.startPlay();
  f.ask(true, "FlowB");
  f.until([&] { return f.running("FlowB", "OnlyInB"); });
  check(ed.saveScene(), "scenes: saving works while another scene runs");
  readTextFile(ed.project.resolve(graphB), graphAfter);
  check(f.text("FlowB") == fileB && graphAfter == graphBefore, "scenes: saving does not touch the scene that is running");
  const std::string fileA = f.text("FlowA");
  check(fileA.find("NotSavedYet") != std::string::npos && fileA.find("OnlyInB") == std::string::npos, "scenes: saving writes the edited scene");
  check(ed.narrative.path() == openGraph, "scenes: the narrative open in the editor is not replaced");
  check(ed.vars["saved"] == 0.f, "scenes: saving does not fire Save in the running scene");
  ed.stopPlay();
  check(ed.sceneInfo.name == "FlowA" && f.has("NotSavedYet"), "scenes: the edited scene keeps what was not saved before Play");
}

}  // namespace scene_flow_test

// Limites que avisam em vez de sumir com o dado (BUG-423) e texto cortado sem partir acento.
template <class Check>
inline void sceneTextLimitChecks(Editor& ed, Check&& check) {
  clearScene(ed.scene, true);
  const tool::Entity hud = ed.make("LimitHud");
  CanvasComp canvas;
  canvas.count = 1;
  std::snprintf(canvas.items[0].name, sizeof canvas.items[0].name, "%s", "Label");
  ed.scene.world().add<CanvasComp>(hud, canvas);
  std::string longText(sizeof canvas.items[0].text - 2, 'a');
  longText += "\xC3\xA9";   // "e" com acento: dois bytes, e so cabe um
  check(scene_flow::setCanvasText(ed, "LimitHud", "Label", longText) &&
            std::string(ed.scene.world().get<CanvasComp>(hud)->items[0].text) == longText.substr(0, longText.size() - 2),
        "scenes: a long Canvas text is never cut in the middle of a letter");
  std::size_t before = tool::debug().history().size();
  const auto saw = [&before](const char* code) {
    const auto history = tool::debug().history();
    bool found = false;
    for (std::size_t k = before; k < history.size(); ++k) found = found || history[k].code == code;
    before = history.size();
    return found;
  };
  ed.scriptHost.forgetWarnings();
  scene_flow::setCanvasText(ed, "LimitHud", "Label", longText);
  check(saw("TOOL-S016"), "scenes: a Canvas text that does not fit warns (S016)");
  ed.scriptHost.cmds.push_back({ScriptHost::CmdKind::SetParticlesPlaying, "LimitHud", "", true});
  ed.scriptHost.cmds.push_back({ScriptHost::CmdKind::SetColor, "LimitHud", "", true});
  ed.applyScriptCmds();
  check(saw("TOOL-S011"), "scripts: particles and color on an object without them warn (S011)");
  ed.sendEvent("LimitHud", std::string(65, 'x'));
  const bool warned = saw("TOOL-S015");
  check(warned, "events: a name longer than 64 characters warns (S015) instead of vanishing");
}

template <class Check>
inline void runSceneFlowChecks(Editor& ed, Check&& check) {
  scene_flow_test::Fixture f(ed);
  scene_flow_test::runChangeChecks(f, check);
  scene_flow_test::runWaitChecks(f, check);
  scene_flow_test::runFailureChecks(f, check);
  scene_flow_test::runSaveChecks(f, check);
  sceneTextLimitChecks(ed, check);
}

}  // namespace editor
