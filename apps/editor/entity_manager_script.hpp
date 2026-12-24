// Ligacao do Entity Manager com o script dele (Scripts/EntityManagerScript.tool.cpp).
#pragma once
#include "components.hpp"
#include "script.hpp"
#include "tool/core/log.hpp"

#include <cstdio>
#include <string>
#include <utility>

namespace editor {

// Garante o arquivo e a ligacao. O caminho .js antigo e trocado pelo C++; outro script escolhido pelo usuario fica.
inline void linkEntityManagerScript(const Project& proj, tool::World& w, tool::Entity em) {
  if (!ensureEntityManagerScript(proj)) {
    if (!proj.root.empty()) tool::logWarn("Could not create " + std::string(kEntityManagerScriptRel) + " for the Entity Manager.");
    return;
  }
  const ScriptComp* cur = std::as_const(w).get<ScriptComp>(em);
  const std::string path = cur ? std::string(cur->path) : std::string();
  const bool legacy = path.size() >= 3 && path.compare(path.size() - 3, 3, ".js") == 0;
  if (!path.empty() && !legacy) return;
  if (!cur) w.add<ScriptComp>(em, ScriptComp{});
  ScriptComp* sc = w.get<ScriptComp>(em);
  std::snprintf(sc->path, sizeof sc->path, "%s", kEntityManagerScriptRel);
}

}  // namespace editor
