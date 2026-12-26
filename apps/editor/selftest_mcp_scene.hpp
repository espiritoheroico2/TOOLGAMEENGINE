// ToolEngine Editor - autoteste dos comandos de cena/objetos do console MCP (Trilha 1B).
// Exercita: obj.create -> transform.translate -> comp.add -> obj.duplicate -> obj.rename -> obj.reparent -> undo.run -> redo.run.
// Nao salva nenhuma cena em disco (roda na cena em memoria do Editor do selftest).
#pragma once

#include "editor_state.hpp"
#include "console_commands.hpp"   // consoleHostOf
#include "tool/core/json.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

namespace editor {

template <class Check>
inline void runMcpSceneChecks(Editor& ed, Check&& check) {
  auto& host = consoleHostOf(ed);
  auto& w = ed.scene.world();

  auto runOk = [&](const std::string& cmd, console_cmd::Perm perm = console_cmd::Perm::Edit) -> tool::Json {
    const console_cmd::Result r = host.runNow(cmd, perm);
    auto j = tool::Json::parse(r.json);
    const bool valid = r.ok && j.has_value() && j->isObject() && (*j)["ok"].asBool(false) && (*j)["code"].asString() == "ok";
    if (!valid) return tool::Json{};
    return *j;
  };

  auto near3 = [](const tool::Vec3& a, float x, float y, float z) {
    return std::fabs(a.x - x) < 1e-3f && std::fabs(a.y - y) < 1e-3f && std::fabs(a.z - z) < 1e-3f;
  };

  // 1. Criar objeto
  const tool::Json jCreate = runOk("obj.create McpBox empty 1 2 3");
  const tool::Entity box = ed.findByName("McpBox");
  check(jCreate.isObject() && jCreate["data"]["name"].asString() == "McpBox" && w.alive(box),
        "MCP scene: obj.create cria objeto e retorna JSON valido");
  const Transform* tBox = w.get<Transform>(box);
  check(tBox && near3({tBox->pos[0], tBox->pos[1], tBox->pos[2]}, 1.f, 2.f, 3.f),
        "MCP scene: obj.create posiciona em (1, 2, 3)");

  // 2. Mover
  const tool::Json jMove = runOk("transform.translate McpBox 4 -1 2");
  tBox = w.get<Transform>(box);
  check(jMove.isObject() && tBox && near3({tBox->pos[0], tBox->pos[1], tBox->pos[2]}, 5.f, 1.f, 5.f),
        "MCP scene: transform.translate move para (5, 1, 5) com JSON valido");

  // 3. Adicionar MeshRenderer
  const tool::Json jCompAdd = runOk("comp.add McpBox MeshRenderer");
  const tool::Json jCompList = runOk("comp.list McpBox", console_cmd::Perm::Read);
  check(jCompAdd.isObject() && jCompAdd["data"]["added"].asBool(false) && w.has<MeshRenderer>(box) && jCompList.isObject(),
        "MCP scene: comp.add adiciona MeshRenderer e comp.list retorna JSON valido");

  // 4. Duplicar
  const tool::Json jDup = runOk("obj.duplicate McpBox McpBoxCopy");
  const tool::Entity copy = ed.findByName("McpBoxCopy");
  check(jDup.isObject() && w.alive(copy) && copy != box && w.has<MeshRenderer>(copy),
        "MCP scene: obj.duplicate clona objeto com MeshRenderer e retorna JSON valido");

  // 5. Renomear
  const tool::Json jRen = runOk("obj.rename McpBoxCopy McpBoxRenamed");
  const tool::Entity renamed = ed.findByName("McpBoxRenamed");
  check(jRen.isObject() && jRen["data"]["oldName"].asString() == "McpBoxCopy" &&
        jRen["data"]["name"].asString() == "McpBoxRenamed" && w.alive(renamed) && !w.alive(ed.findByName("McpBoxCopy")),
        "MCP scene: obj.rename renomeia objeto e retorna JSON valido");

  // 6. Reparentar mantendo posicao mundial
  const tool::Vec3 worldBefore = ed.worldPos(renamed);
  const tool::Json jPar = runOk("obj.create McpParent empty 10 0 0");
  const tool::Entity parent = ed.findByName("McpParent");
  const tool::Json jRep = runOk("obj.reparent McpBoxRenamed McpParent keepWorld=1");
  const tool::Vec3 worldAfter = ed.worldPos(renamed);
  const Transform* tRen = w.get<Transform>(renamed);
  check(jPar.isObject() && jRep.isObject() && w.alive(parent) && ed.parentOf(renamed) == parent &&
        near3(worldAfter, worldBefore.x, worldBefore.y, worldBefore.z) &&
        tRen && std::fabs(tRen->pos[0] - (worldBefore.x - 10.f)) < 1e-3f,
        "MCP scene: obj.reparent mantem posicao mundial e ajusta local");

  // 7-8. Selecao, Undo, Redo e overflow de Transform
  runMcpSceneUndoAndOverflowChecks(ed, check);

  // Limpeza em memoria (sem tocar em disco) para nao poluir verificacoes seguintes do selftest.
  const tool::Json jDel1 = runOk("obj.delete McpParent children=1", console_cmd::Perm::Danger);
  const tool::Json jDel2 = runOk("obj.delete McpBox children=1", console_cmd::Perm::Danger);
  check(jDel1.isObject() && jDel2.isObject() && !w.alive(ed.findByName("McpParent")) &&
        !w.alive(ed.findByName("McpBoxRenamed")) && !w.alive(ed.findByName("McpBox")),
        "MCP scene: obj.delete remove objetos de teste e retorna JSON valido");
  runMcpCreateDefaultsCheck(ed, check);
}

template <class Check>
inline void runMcpSceneUndoAndOverflowChecks(Editor& ed, Check&& check) {
  auto& host = consoleHostOf(ed);
  auto& w = ed.scene.world();
  auto runOk = [&](const std::string& cmd, console_cmd::Perm perm = console_cmd::Perm::Edit) -> tool::Json {
    const console_cmd::Result r = host.runNow(cmd, perm);
    auto j = tool::Json::parse(r.json);
    return (r.ok && j.has_value() && j->isObject() && (*j)["ok"].asBool(false) && (*j)["code"].asString() == "ok") ? *j : tool::Json{};
  };

  const tool::Json jSel = runOk("select.set McpBoxRenamed");
  const tool::Json jSelGet = runOk("select.get", console_cmd::Perm::Read);
  check(jSel.isObject() && jSelGet.isObject() && jSelGet["data"]["name"].asString() == "McpBoxRenamed",
        "MCP scene: select.set/select.get funcionam com JSON valido");

  const tool::Json jUndoStatus = runOk("undo.status", console_cmd::Perm::Read);
  check(jUndoStatus.isObject() && jUndoStatus["data"]["canUndo"].asBool(false),
        "MCP scene: undo.status indica passos disponiveis");

  const tool::Json jUndo = runOk("undo.run");
  const tool::Entity renamedAfterUndo = ed.findByName("McpBoxRenamed");
  check(jUndo.isObject() && jUndo["data"]["undone"].asNumber(0) == 1.0 &&
        w.alive(renamedAfterUndo) && !w.alive(ed.parentOf(renamedAfterUndo)),
        "MCP scene: undo.run desfaz o reparent via UndoStack do editor");

  const tool::Json jRedo = runOk("redo.run");
  const tool::Entity renamedAfterRedo = ed.findByName("McpBoxRenamed");
  const tool::Entity parentAfterRedo = ed.findByName("McpParent");
  check(jRedo.isObject() && jRedo["data"]["redone"].asNumber(0) == 1.0 &&
        w.alive(renamedAfterRedo) && w.alive(parentAfterRedo) && ed.parentOf(renamedAfterRedo) == parentAfterRedo,
        "MCP scene: redo.run refaz o reparent com JSON valido");

  auto refused = [&](const std::string& cmd, const char* code) {
    const console_cmd::Result r = host.runNow(cmd, console_cmd::Perm::Edit);
    return !r.ok && r.code == code;
  };
  const auto posX = [&] { return w.get<Transform>(ed.findByName("McpBoxRenamed"))->pos[0]; };
  const float x0 = posX();
  check(refused("transform.set_pos McpBoxRenamed 1e39 0 0", "bad_arg") && posX() == x0, "MCP scene: a number too large for the engine is refused");
  check(!runOk("transform.set_pos McpBoxRenamed 3e38 0 0").isNull() && refused("transform.translate McpBoxRenamed 3e38 0 0", "bad_arg") && std::isfinite(posX()),
        "MCP scene: a move that overflows is refused and the position stays finite");
}

// BUG-304: obj.create sem coordenadas mantem a posicao padrao do menu Criar para camera e luz.
template <class Check>
inline void runMcpCreateDefaultsCheck(Editor& ed, Check&& check) {
  auto& host = consoleHostOf(ed);
  auto& w = ed.scene.world();
  auto near3 = [](const float p[3], float x, float y, float z) {
    return std::fabs(p[0] - x) < 1e-3f && std::fabs(p[1] - y) < 1e-3f && std::fabs(p[2] - z) < 1e-3f;
  };
  const console_cmd::Result rCam = host.runNow("obj.create McpDefCam camera", console_cmd::Perm::Edit);
  const console_cmd::Result rLit = host.runNow("obj.create McpDefLight light", console_cmd::Perm::Edit);
  const Transform* tCam = w.get<Transform>(ed.findByName("McpDefCam"));
  const Transform* tLit = w.get<Transform>(ed.findByName("McpDefLight"));
  check(rCam.ok && tCam && near3(tCam->pos, 0.f, 2.5f, 7.f), "BUG-304: obj.create camera without coords uses Create menu position");
  check(rLit.ok && tLit && near3(tLit->pos, 0.f, 2.5f, 0.f), "BUG-304: obj.create light without coords uses Create menu position");
  (void)host.runNow("obj.delete McpDefCam children=1", console_cmd::Perm::Danger);
  (void)host.runNow("obj.delete McpDefLight children=1", console_cmd::Perm::Danger);
}

// Salvar com o nome de outra cena: so com confirmacao; recusado, nada muda no disco nem na cena aberta.
template <class Check>
inline void runMcpSaveChecks(Editor& ed, Check&& check) {
  auto& host = consoleHostOf(ed);
  const std::string open = ed.sceneInfo.name;
  const fs::path other = ed.project.scenePath("McpOther");
  { std::ofstream(other, std::ios::binary) << "outra cena"; }
  const console_cmd::Result no = host.runNow("scene.save McpOther", console_cmd::Perm::Edit);
  std::string kept;
  { std::ifstream in(other, std::ios::binary); std::getline(in, kept); }
  check(!no.ok && no.code == "denied" && kept == "outra cena" && ed.sceneInfo.name == open, "MCP save: another scene is not replaced without confirmation");
  check(host.runNow("scene.save", console_cmd::Perm::Edit).ok, "MCP save: the open scene saves without confirmation");
  check(host.runNow("scene.save McpOther", console_cmd::Perm::Danger).ok && ed.sceneInfo.name == "McpOther", "MCP save: replaces the other scene when confirmed");
  ed.sceneInfo.name = open;
  std::error_code ec;
  fs::remove(other, ec);
}

// Script editado pelo MCP durante o Play: a conferencia nao trava o editor e o codigo novo passa a valer.
template <class Check>
inline void runMcpScriptChecks(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  clearScene(ed.scene, true);
  auto& host = consoleHostOf(ed);
  const tool::Entity e = ed.makeMesh("McpScript", 0, 0, 0, 0);
  ed.attachScript(e);
  const std::string path = ed.scene.world().get<ScriptComp>(e)->path;
  writeScript(ed.project, path,
      "#include \"tool/core/native_script_api.hpp\"\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->pos[1] = 11.0f; }\n");
  auto y = [&] { const Transform* t = ed.scene.world().get<Transform>(ed.findByName("McpScript")); return t ? t->pos[1] : -1.f; };
  auto edit = [&](const char* from, const char* to) {   // devolve o maior tempo que a thread principal ficou parada (s)
    using Clock = std::chrono::steady_clock;
    const auto t0 = Clock::now();
    double worst = 0.0;
    auto last = t0;
    host.submitTool("project_edit_file", "{\"path\":" + console_detail::q(path) + ",\"oldText\":\"" + from + "\",\"newText\":\"" + to + "\"}");
    while (host.busy() && Clock::now() - t0 < std::chrono::seconds(60)) {
      const auto now = Clock::now();
      worst = std::max(worst, std::chrono::duration<double>(now - last).count());
      last = now;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
      host.tick();
    }
    ed.tick(1.0 / 60.0);
    return worst;
  };
  ed.startPlay();
  ed.tick(1.0 / 60.0);
  check(y() == 11.f, "MCP script: the script runs in Play");
  const double stall = edit("11.0f", "22.0f");
  check(stall < 1.0, "MCP script: the editor keeps running while the script is checked");
  check(y() == 22.f, "MCP script: an edit during Play takes effect");
  (void)edit("22.0f;", "33.0f");
  check(y() == 22.f, "MCP script: a script with an error does not replace the one that is running");
  ed.stopPlay();
  ed.restoreState(before);
}

}  // namespace editor
