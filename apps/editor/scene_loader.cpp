// Corpos de scene_loader.hpp.
#include "scene_loader.hpp"

#include "scene_config_file.hpp"
#include "script.hpp"
#include "script_compiler.hpp"
#include "script_host.hpp"
#include "script_vars.hpp"

#include <algorithm>
#include <chrono>

namespace editor::scene_flow {
namespace {

bool isReady(const std::future<LoadedScene>& f) { return f.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }

// Cargas que o Stop largou. O destrutor de um std::future de std::async espera a thread: aqui so saem as que ja acabaram.
std::vector<std::future<LoadedScene>>& abandoned() {
  static std::vector<std::future<LoadedScene>> list;
  return list;
}

void collectModelNodes(tool::Scene& scene, LoadedScene& out) {
  scene.world().eachRead<MeshRenderer>([&](tool::Entity, const MeshRenderer& mr) {
    if (mr.shape == 3 && mr.node >= 0) out.modelNodes[mr.modelPath()].push_back(mr.node);
  });
}

void importAssets(const Project& project, const std::set<std::string>& known, LoadedScene& out) {
  for (const std::string& rel : out.info.assets) {
    if (known.count(rel)) continue;
    const fs::path path = project.resolve(rel);
    if (path.empty()) continue;   // a biblioteca avisa quando alguem pedir o arquivo
    if (tool::assets::isModelExtension(rel) && !out.info.twoD) {
      out.models.emplace_back(rel, tool::assets::modelcache::importModelFileCached(path.string()));
    } else if (tool::isAudioExtension(path.extension().string())) {
      if (tool::AudioClipPtr clip = tool::loadAudioClip(path, nullptr)) out.sounds.emplace_back(rel, std::move(clip));
    }
  }
}

void compileScripts(const Project& project, tool::Scene& scene) {
  if (!ScriptHost::compiledIn()) return;
  for (const std::string& text : sceneScriptTexts(project, scene)) {
    fs::path dll; int line = 0; std::string error;
    native_script_detail::compileCppToDll(text, dll, line, error);   // o erro aparece quando o script for aberto
  }
}

LoadedScene readScene(const Project& project, const std::string& name, const std::set<std::string>& known) {
  LoadedScene out;
  try {
    tool::Scene scene;
    if (!loadSceneFile(project, scene, name, out.info, &out.error)) {
      if (out.error.empty()) out.error = "cannot read the scene";
      return out;
    }
    applySceneConfigFile(project, out.info);
    collectModelNodes(scene, out);
    importAssets(project, known, out);
    compileScripts(project, scene);
    out.objects = capturePlaySnapshot(scene, {});
  } catch (const std::exception& e) {
    out.error = std::string("internal error: ") + e.what();
  }
  return out;
}

}  // namespace

std::vector<std::string> sceneScriptTexts(const Project& project, tool::Scene& scene) {
  std::set<std::string> out;
  scene.world().eachRead<ScriptComp>([&](tool::Entity e, const ScriptComp& sc) {
    std::string text;
    if (!sc.enabled || !readScript(project, sc.path, text) || text == entityManagerTemplate()) return;
    if (const ScriptVars* sv = std::as_const(scene.world()).get<ScriptVars>(e)) text = applyScriptVars(text, *sv);
    out.insert(std::move(text));
  });
  return {out.begin(), out.end()};
}

void SceneLoader::start(const Project& project, const std::string& name, std::set<std::string> known) {
  std::erase_if(abandoned(), isReady);
  stage_ = Stage::Reading;
  future_ = std::async(std::launch::async, [project, name, known = std::move(known)] { return readScene(project, name, known); });
}

void SceneLoader::poll(AssetLib& lib) {
  if (stage_ == Stage::Reading) {
    if (!future_.valid() || !isReady(future_)) return;
    scene_ = future_.get();
    total_ = scene_.models.size() + scene_.sounds.size();
    stage_ = scene_.error.empty() ? Stage::Assets : Stage::Failed;
  }
  if (stage_ == Stage::Assets) {
    for (auto& [rel, clip] : scene_.sounds) lib.adoptSound(rel, clip);
    scene_.sounds.clear();
    if (!scene_.models.empty()) {   // um por quadro: montar as partes de um modelo grande custa tempo
      lib.adoptModel(scene_.models.back().first, std::move(scene_.models.back().second));
      scene_.models.pop_back();
      return;
    }
    stage_ = Stage::Textures;
  }
  if (stage_ == Stage::Textures) {
    const bool done = std::all_of(scene_.modelNodes.begin(), scene_.modelNodes.end(),
                                  [&](const auto& m) { return lib.requestNodeTextures(m.first, m.second); });
    if (done) stage_ = Stage::Ready;
  }
}

float SceneLoader::progress() const {
  switch (stage_) {
    case Stage::Reading: return 0.1f;
    case Stage::Assets: return total_ ? 0.6f + 0.2f * (1.f - static_cast<float>(scene_.models.size()) / static_cast<float>(total_)) : 0.7f;
    case Stage::Textures: return 0.9f;
    case Stage::Ready: return 1.f;
    case Stage::Failed: break;
  }
  return -1.f;
}

void SceneLoader::abandon() {
  if (future_.valid()) abandoned().push_back(std::move(future_));
}

}  // namespace editor::scene_flow
