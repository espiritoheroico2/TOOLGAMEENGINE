// Autotestes dos scripts C++ nativos no editor. O primeiro grupo saiu de selftest.hpp.
#pragma once
#include "editor_scripts.hpp"
#include "editor_state.hpp"

#include <cmath>
#include <string>

namespace editor {

// Scripts 100% C++ nativos (DLL hot-reload): start/update, Transform direto, evento, erro isolado, Reload, instantiate
template <class Check>
inline void runScriptChecks(Editor& ed, Check&& check) {
  tool::World& w = ed.scene.world();
  const tool::Entity hero = ed.makeMesh("ScrHero", 0, 0, 0, 0);
  const tool::Entity target = ed.makeMesh("ScrTarget", 0, 0, 0, 0);
  const tool::Entity bad = ed.makeMesh("ScrBad", 0, 0, 0, 0);
  ed.attachScript(hero); ed.attachScript(bad);
  const std::string heroPath = w.get<ScriptComp>(hero)->path, badPath = w.get<ScriptComp>(bad)->path;
  writeScript(ed.project, heroPath,
      "#include \"tool/core/native_script_api.hpp\"\n"
      "#include <cstring>\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) { ctx->logInfo(ctx->host, \"start ok\"); }\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->pos[0] += 1.0f; }\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) { if (std::strcmp(name, \"cena3\") == 0) ctx->setPosition(ctx->host, \"ScrTarget\", 4.f, 4.f, 5.f); }\n");
  writeScript(ed.project, badPath, "this is broken C++ syntax {{{;\n");
  ed.startPlay();
  ed.tick(1.0 / 60.0);
  check(std::fabs(w.get<Transform>(hero)->pos[0] - 1.f) < 1e-4f, "native C++ script update moves its object directly");
  check(ed.scriptHost.statusOf(bad.index, bad.generation).rfind("error", 0) == 0, "a C++ script with a compile error stops only itself");
  check(ed.scriptHost.statusOf(hero.index, hero.generation).rfind("running", 0) == 0, "the other native C++ scripts keep running");
  ed.sendEvent("ScrHero", "cena3");
  ed.tick(1.0 / 60.0);
  check(std::fabs(w.get<Transform>(target)->pos[2] - 5.f) < 1e-4f, "ToolScript_OnEvent + setPosition moves another object by name");
  tool::Entity clone = ed.spawnCopy("ScrHero");
  check(w.alive(clone) && ed.scriptHost.statusOf(clone.index, clone.generation) != "not running", "instantiate creates a copy that gets its own C++ script instance");
  check(w.alive(clone) && std::string(w.get<ScriptComp>(clone)->path) == heroPath, "the copy shares the original C++ script file");
  ed.destroy(clone);
  writeScript(ed.project, badPath,
      "#include \"tool/core/native_script_api.hpp\"\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->pos[1] = 2.0f; }\n");
  ed.startScripts();   // hot-reload da DLL
  ed.tick(1.0 / 60.0);
  check(std::fabs(w.get<Transform>(bad)->pos[1] - 2.f) < 1e-4f, "Hot-reload recompiles and reloads the fixed C++ script DLL");
  ed.stopPlay();
  check(!ed.scriptHost.isOpen(), "stopping Play unloads every native C++ script DLL");
  for (const char* n : {"ScrHero", "ScrTarget", "ScrBad"}) ed.destroy(ed.findByName(n));   // o Stop recriou os objetos
}

// O Stop devolve a cena mesmo quando so um script (sem fisica, animacao ou logica pronta) mexeu nela.
template <class Check>
inline void runPlayRestoreChecks(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  clearScene(ed.scene, true);
  ed.selected = {};
  const tool::Entity e = ed.makeMesh("OnlyScript", 0, 0, 0, 0);
  ed.attachScript(e);
  writeScript(ed.project, ed.scene.world().get<ScriptComp>(e)->path,
      "#include \"tool/core/native_script_api.hpp\"\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->pos[0] += 1.0f; }\n");
  auto x = [&] {
    const Transform* t = ed.scene.world().get<Transform>(ed.findByName("OnlyScript"));
    return t ? t->pos[0] : -1.f;
  };
  ed.startPlay();
  ed.tick(1.0 / 60.0);
  check(std::fabs(x() - 1.f) < 1e-4f, "play restore: the script moves its object during Play");
  const auto rescue = tool::Json::parse(sceneFileText(ed.sceneInfo, ed.play.snapshot));
  check(rescue && (*rescue)["entities"].isArray() && (*rescue)["name"].asString() == ed.sceneInfo.name, "play restore: the recovery text is a complete scene file");
  ed.stopPlay();
  check(std::fabs(x()) < 1e-4f, "play restore: Stop undoes what a script changed in a scene without physics");
  ed.restoreState(before);
}

}  // namespace editor
