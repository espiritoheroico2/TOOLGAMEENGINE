// Autoteste no Play de verdade: comando no proprio objeto com nomes repetidos (flow/002, etapa 1).
#pragma once
#include "editor_scripts.hpp"
#include "editor_state.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace editor {

template <class Check>
inline void runScriptTargetChecks(Editor& ed, Check&& check) {
  const UndoState before = ed.captureState();
  clearScene(ed.scene, true);
  ed.selected = {};
  tool::World& w = ed.scene.world();
  const tool::Entity first = ed.makeMesh("Enemy", 0, 0, 0, 0), second = ed.makeMesh("Enemy", 0, 0, 0, 0);
  for (const tool::Entity e : {first, second}) std::snprintf(w.get<Name>(e)->text, sizeof(Name::text), "%s", "Enemy");
  ed.attachScript(second);
  writeScript(ed.project, w.get<ScriptComp>(second)->path,
      "#include \"tool/core/script.hpp\"\n"
      "#include <cstring>\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* ev) {\n"
      "  tool::Object self(ctx);\n"
      "  if (std::strcmp(ev, \"move\") == 0) self.position(7.0f, 0.0f, 0.0f);\n"
      "  if (std::strcmp(ev, \"die\") == 0) ctx->destroyObject(ctx->host, ctx->name, 0.0f);\n"
      "}\n");
  ed.startPlay();
  ed.tick(1.0 / 60.0);
  for (auto& in : ed.scriptHost.instances()) ed.scriptCall(*in, 1, 0.f, "move");
  ed.applyScriptCmds();
  check(std::fabs(w.get<Transform>(second)->pos[0] - 7.f) < 1e-4f && std::fabs(w.get<Transform>(first)->pos[0]) < 1e-4f,
        "self.position moves itself, not the first object with the same name");
  for (auto& in : ed.scriptHost.instances()) ed.scriptCall(*in, 1, 0.f, "die");
  ed.applyScriptCmds();
  const auto gone = [&](tool::Entity e) { return !w.alive(e) || w.isDormant(e); };
  check(gone(second) && !gone(first), "destroy of itself removes the right object among equal names");
  ed.stopPlay();
  ed.restoreState(before);
}

}  // namespace editor
