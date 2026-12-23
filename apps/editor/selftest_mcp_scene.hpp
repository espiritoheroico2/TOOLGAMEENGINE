// ToolEngine Editor - autoteste dos comandos de cena/objetos do console MCP (Trilha 1B).
// Exercita: obj.create -> transform.translate -> comp.add -> obj.duplicate -> obj.rename -> obj.reparent -> undo.run -> redo.run.
// Nao salva nenhuma cena em disco (roda na cena em memoria do Editor do selftest).
#pragma once

#include "editor_state.hpp"
#include "console_commands.hpp"   // consoleHostOf
#include "tool/core/json.hpp"

#include <cmath>
#include <string>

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

  // 7. Selecao + Undo + Redo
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

  // Limpeza em memoria (sem tocar em disco) para nao poluir verificacoes seguintes do selftest.
  const tool::Json jDel1 = runOk("obj.delete McpParent children=1", console_cmd::Perm::Danger);
  const tool::Json jDel2 = runOk("obj.delete McpBox children=1", console_cmd::Perm::Danger);
  check(jDel1.isObject() && jDel2.isObject() && !w.alive(ed.findByName("McpParent")) &&
        !w.alive(ed.findByName("McpBoxRenamed")) && !w.alive(ed.findByName("McpBox")),
        "MCP scene: obj.delete remove objetos de teste e retorna JSON valido");
}

}  // namespace editor
