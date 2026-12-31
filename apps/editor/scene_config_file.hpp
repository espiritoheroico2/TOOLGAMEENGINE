// Config da cena (render + fisica): o arquivo escolhido na janela Scenes, ou o padrao do jogo (Configs/default.json).
// Vale ao abrir a cena no editor e ao trocar de cena no Play. Arquivo inexistente = a cena segue com os proprios valores.
#pragma once
#include "config_preset.hpp"
#include "project.hpp"

namespace editor {

inline void applySceneConfigFile(const Project& project, SceneFile& info) {
  const std::string file = config_preset::resolveForScene(project.root.string(), info.presetPath);
  std::string text;
  if (!readTextFile(file, text, 1u << 20)) return;
  const auto j = tool::Json::parse(text);
  if (!j || !j->isObject()) { tool::logWarn("Scene config ignored: config file is not valid JSON"); return; }
  if (info.presetPath.empty() && !j->has("render") && !j->has("physics")) return;
  std::string err;
  if (!config_preset::load(file, info, err)) tool::logWarn("Scene config ignored: " + err);
}

}  // namespace editor
