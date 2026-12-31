// Autoteste dos comandos que montam um jogo pelo MCP: script, Console, propriedades, tag, pausa e captura.
#pragma once

#include "console_commands.hpp"
#include "selftest_dormant.hpp"
#include "selftest_hier_fast.hpp"
#include "editor_state.hpp"
#include "tool/core/json.hpp"

#include <chrono>
#include <cmath>
#include <string>
#include <thread>

namespace editor {

// Roda um comando e guarda a resposta; data e o campo "data" ja lido.
struct McpRun {
  ConsoleHost& host;
  tool::Json data;
  std::string code, text;
  bool operator()(const std::string& cmd, console_cmd::Perm perm = console_cmd::Perm::Edit) {
    const console_cmd::Result r = host.runNow(cmd, perm);
    code = r.code;
    text = r.text;
    const auto j = tool::Json::parse(r.json);
    data = j ? (*j)["data"] : tool::Json{};
    return r.ok && j.has_value();
  }
};

template <class Check>
inline void runMcpPropChecks(Editor& ed, McpRun& run, Check&& check) {
  auto& w = ed.scene.world();
  const tool::Entity e = ed.findByName("CmdBox");
  const std::size_t live = w.liveCount();
  check(run("prop.set CmdBox mesh.color [0.25,0.5,1]") && w.get<MeshRenderer>(e)->color[0] == 0.25f && w.get<MeshRenderer>(e)->color[2] == 1.f, "MCP prop: set changes a color");
  check(run("prop.set CmdBox mesh.opacity 5") && run.data["value"].asNumber() == 1.0 && run.data["adjusted"].asBool() && w.get<MeshRenderer>(e)->opacity == 1.f, "MCP prop: a value past the limit is adjusted and said");
  check(run("prop.set CmdBox MeshRenderer.doubleSided true") && w.get<MeshRenderer>(e)->doubleSided, "MCP prop: a field the scene omits by default can be set");
  check(run("prop.set CmdBox mesh.doubleSided false") && !w.get<MeshRenderer>(e)->doubleSided, "MCP prop: and set back to the default");
  const auto refused = [&](const char* cmd, const char* code) { return !run(cmd) && run.code == code; };
  check(refused("prop.set CmdBox mesh.color [1,0]", "bad_arg") && refused("prop.set CmdBox mesh.color red", "bad_arg") && refused("prop.set CmdBox mesh.metallic 1e39", "bad_arg") &&
        refused("prop.set CmdBox mesh.nope 1", "bad_arg") && refused("prop.set CmdBox mesh.a.b 1", "bad_arg") && refused("prop.set CmdBox light.intensity 1", "not_found") &&
        refused("prop.set CmdBox script.path x", "bad_arg") && w.get<MeshRenderer>(e)->color[1] == 0.5f, "MCP prop: wrong shape, unknown field and missing component are refused");
  check(w.liveCount() == live, "MCP prop: no temporary object is left in the scene");
  check(run("prop.get CmdBox mesh.color", console_cmd::Perm::Read) && run.data["value"].items().size() == 3 && run.data["value"].items()[1].asNumber() == 0.5, "MCP prop: get returns the value");
  check(run("comp.add CmdBox Light") && run("prop.set CmdBox light.vol.density 0.125") && run("prop.get CmdBox light.vol.density") && run.data["value"].asNumber() == 0.125, "MCP prop: nested field");
  const auto becomes = [&](const char* cmd, double v) { return run(cmd) && run.data["value"].asNumber(-1.0) == v && run.data["adjusted"].asBool(); };
  check(becomes("prop.set CmdBox mesh.roughness 9", 1.0) && becomes("prop.set CmdBox mesh.metallic -1", 0.0) && becomes("prop.set CmdBox light.intensity -5", 0.0) &&
        run("comp.add CmdBox Camera") && becomes("prop.set CmdBox camera.fov 500", 179.0) && run("comp.remove CmdBox Camera"), "MCP prop: values with no meaning are adjusted when read");
  check(run("prop.set CmdBox mesh.color [0,0,0]") && run("undo.run") && w.get<MeshRenderer>(ed.findByName("CmdBox"))->color[1] == 0.5f, "MCP prop: undo brings the value back");
  check(run("tag.add CmdBox moeda") && run.data["tags"].items().size() == 1 && run("tag.remove CmdBox moeda") && run.data["tags"].items().empty() && !run("tag.remove CmdBox zzz"), "MCP tag: add and remove");
}

// Objetos dormentes (streaming por regiao) valem para apagar, ocultar, camadas e arquivo de script.
template <class Check>
inline void runMcpDormantEditChecks(Editor& ed, McpRun& run, Check&& check) {
  auto& w = ed.scene.world();
  const tool::Entity dad = ed.make("DormPai"), kid = ed.make("DormFilho");
  w.get<Transform>(dad)->pos[0] = 5.f;
  ed.setParent(kid, dad, false);
  w.setDormant(kid, true);
  ed.setHiddenTree(dad, true);
  check(w.has<Inactive>(kid), "dormant: hiding the parent hides the dormant child");
  ed.setHiddenTree(dad, false);
  check(run("obj.delete DormPai 0", console_cmd::Perm::Danger) && !w.alive(dad) && w.alive(kid), "dormant: deleting only the parent keeps the dormant child");
  check(w.alive(kid) && !w.has<Parent>(kid) && w.get<Transform>(kid)->pos[0] == 5.f, "dormant: the kept child is loose and stays in place");

  const tool::Entity a = ed.make("DormScript"), b = ed.make("DormScriptB");
  ed.attachScript(a);
  const std::string path = w.has<ScriptComp>(a) ? w.get<ScriptComp>(a)->path : "";
  if (w.has<ScriptComp>(a)) w.add<ScriptComp>(b, ScriptComp(*w.get<ScriptComp>(a)));
  w.setDormant(b, true);
  ed.releaseScript(a);
  check(!path.empty() && fs::exists(ed.project.resolve(path)), "dormant: a script used by a dormant object is not deleted");
  w.destroy(b);
  ed.releaseScript(a);   // agora sem outro usuario: o modelo intocado sai do disco
  check(!path.empty() && !fs::exists(ed.project.resolve(path)), "dormant: without users the untouched script is deleted");
  w.destroy(a);

  std::string err;
  w.setDormant(kid, false);   // acordado para poder guardar a lista de camadas
  const std::uint32_t id = scene_layers::create(w, kid, "DormCamada", err);
  const tool::Entity inLayer = ed.make("DormNaCamada");
  scene_layers::put(w, inLayer, id);
  w.setDormant(inLayer, true);
  check(id != 0 && scene_layers::remove(w, id, err) && !w.has<SceneLayerComp>(inLayer), "dormant: deleting a layer frees the dormant object");
}

template <class Check>
inline void runMcpCommandChecks(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  clearScene(ed.scene, true);
  ed.undoReset();
  auto& w = ed.scene.world();
  ConsoleHost& host = consoleHostOf(ed);
  McpRun run{host, {}, {}, {}};
  (void)ed.makeMesh("CmdBox", 0, 0, 0, 0);
  runMcpPropChecks(ed, run, check);
  runMcpDormantEditChecks(ed, run, check);
  runDormantSceneChecks(ed, check);
  runHierFastChecks(ed, check);
  clearScene(ed.scene, true);
  (void)ed.makeMesh("CmdBox", 0, 0, 0, 0);
  const auto box = [&] { return ed.findByName("CmdBox"); };

  // Ligar, conferir e corrigir
  check(run("script.attach CmdBox") && run.data["created"].asBool() && w.has<ScriptComp>(box()), "MCP script: attach creates a script");
  const std::string path = w.get<ScriptComp>(box())->path;
  const std::string head = "#include \"tool/core/script.hpp\"\n//[visible]\nfloat speed = 2.0f;\n//[visible]\nconst char* tint = \"#FF0000\";\n";
  const std::string body = "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->pos[1] = speed; }\n"
                           "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char*) { ctx->pos[0] = 7.0f; }\n";
  const auto checkScript = [&](const std::string& code, const char* answer) {   // a resposta sai depois, por tick()
    writeScript(ed.project, path, code);
    host.submitPanel("script.check CmdBox");
    const auto t0 = std::chrono::steady_clock::now();
    do { host.tick(); std::this_thread::sleep_for(std::chrono::milliseconds(5)); } while (host.busy() && std::chrono::steady_clock::now() - t0 < std::chrono::seconds(60));
    return host.deliveredText("script.check " + path + answer);
  };
  check(checkScript(head + "int broken = ;\n" + body, ": com erro"), "MCP script: check reports a compile error");
  check(checkScript(head + body, ": ok"), "MCP script: check passes after the fix");
  check(run("script.attach CmdBox " + path), "MCP script: attaching the same script again asks nothing");
  check(!run("script.attach CmdBox") && run.code == "denied" && path == w.get<ScriptComp>(box())->path, "MCP script: replacing a script needs confirmation");
  check(!run("script.attach CmdBox Assets/../project.json", console_cmd::Perm::Danger) && !run("script.attach CmdBox Assets/Scripts/Nope.tool.cpp", console_cmd::Perm::Danger) && path == w.get<ScriptComp>(box())->path,
        "MCP script: a path that is not a script is refused");

  // Variaveis
  check(run("script.vars.get CmdBox", console_cmd::Perm::Read) && run.data["vars"].items().size() == 2 && run.data["vars"].items()[0]["value"].asNumber() == 2.0, "MCP script: vars are listed");
  check(run("script.vars.set CmdBox speed 9") && run("script.vars.set CmdBox tint #00FF00") && run.data["value"].asString() == "#00FF00", "MCP script: vars change");
  check(!run("script.vars.set CmdBox speed abc") && !run("script.vars.set CmdBox tint verde") && !run("script.vars.set CmdBox nope 1"), "MCP script: wrong value and unknown var are refused");
  check(run("script.set_enabled CmdBox 0") && !w.get<ScriptComp>(box())->enabled && run("script.set_enabled CmdBox 1"), "MCP script: enable and disable");
  check(run("script.list", console_cmd::Perm::Read) && run.data["attached"].items().size() == 1 && !run.data["files"].items().empty(), "MCP script: list");

  // Play
  check(!run("script.send_event CmdBox hit") && !run("play.pause"), "MCP play: event and pause only during Play");
  const auto pos = [&](int i) { return w.get<Transform>(box())->pos[i]; };
  check(run("play") && (ed.tick(1.0 / 60.0), pos(1) == 9.f), "MCP script: Play uses the changed variable");
  check(run("script.send_event CmdBox hit") && (ed.tick(1.0 / 60.0), pos(0) == 7.f), "MCP script: the event reaches the script");
  check(!run("prop.set CmdBox mesh.metallic 1") && !run("script.detach CmdBox"), "MCP play: edits that Stop would lose are refused");
  check(run("play.pause") && ed.paused && run("play.pause 0") && !ed.paused, "MCP play: pause and continue");
  check(run("stop") && pos(0) == 0.f, "MCP play: Stop restores the object");
  // scene.info no Play nao captura o mundo: o pool (apagado pelo jogo) fica como esta e a cena nao aparece suja.
  ed.undoReset();
  check(run("play"), "MCP scene: Play for the scene.info check");
  tool::Blueprint poolBp;
  poolBp.with<Name>(Name{"PoolNoPlay"});
  ed.scene.deleteAndReuse(ed.scene.spawn(poolBp), 0.0);   // o jogo apagou um objeto: fica no pool
  const std::size_t pooled = ed.scene.dormantCount();
  check(run("scene.info", console_cmd::Perm::Read) && !run.data["dirty"].asBool() && ed.scene.dormantCount() == pooled && pooled >= 1,
        "MCP scene: scene.info during Play keeps the pool and is not dirty");
  check(run("stop") && !ed.playing, "MCP scene: Stop after the scene.info check");
  check(run("script.detach CmdBox") && !w.has<ScriptComp>(box()) && !w.has<ScriptVars>(box()) && fs::exists(ed.project.resolve(path)), "MCP script: detach keeps the file");
  std::error_code ec;
  fs::remove(ed.project.resolve(path), ec);

  // Console e canal
  ed.console.emplace_back(tool::LogLevel::Info, "linha comum");
  ed.console.emplace_back(tool::LogLevel::Warn, "aviso \"A\"");
  ed.console.emplace_back(tool::LogLevel::Error, "erro B");
  check(run("console.tail 2 warn", console_cmd::Perm::Read) && run.data["entries"].items().size() == 2 && run.data["entries"].items()[0]["msg"].asString() == "aviso \"A\"" &&
        run.data["entries"].items()[1]["level"].asString() == "error", "MCP console: tail returns warnings and errors in order");
  check(!run("console.tail 0") && !run("console.tail 5 alto"), "MCP console: wrong arguments are refused");
  check(run("mcp.status", console_cmd::Perm::Read) && run.data["running"].isBool() && !run.data.has("token"), "MCP status: state without the token");
  check(!run("view.screenshot ../fora") && run.code == "bad_arg" && !run("view.screenshot a/b"), "MCP screenshot: a name with a folder is refused");
  ed.restoreState(before);
}

}  // namespace editor
