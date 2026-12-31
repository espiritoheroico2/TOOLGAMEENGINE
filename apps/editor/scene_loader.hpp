// Carga de uma cena fora da thread principal. A thread so mexe no que e dela: nunca no Editor, na AssetLib nem na cena viva.
#pragma once
#include "play_snapshot.hpp"
#include "project.hpp"

#include <future>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace editor::scene_flow {

struct LoadedScene {
  SceneFile info;
  PlayWorldSnapshot objects;
  std::map<std::string, std::vector<int>> modelNodes;   // nos usados de cada modelo: so as texturas deles importam
  std::vector<std::pair<std::string, tool::assets::ImportResult>> models;
  std::vector<std::pair<std::string, tool::AudioClipPtr>> sounds;
  std::string error;                                    // vazio = carregou
};

class SceneLoader {
public:
  // `known`: arquivos que a biblioteca ja tem. Copias de tudo: o projeto pode mudar enquanto a thread trabalha.
  void start(const Project& project, const std::string& name, std::set<std::string> known);
  void adopt(LoadedScene ready) { scene_ = std::move(ready); stage_ = Stage::Assets; }   // cena que ja esta na memoria

  // Uma vez por quadro, na thread principal: guarda um arquivo por vez na biblioteca e espera as texturas.
  void poll(AssetLib& lib);
  bool ready() const { return stage_ == Stage::Ready; }
  bool failed() const { return stage_ == Stage::Failed; }
  float progress() const;
  LoadedScene& scene() { return scene_; }
  // Stop no meio da carga: o resultado e descartado quando a thread acabar, sem fazer ninguem esperar.
  void abandon();

private:
  enum class Stage { Reading, Assets, Textures, Ready, Failed };
  Stage stage_ = Stage::Reading;
  std::future<LoadedScene> future_;
  LoadedScene scene_;
  std::size_t total_ = 0;
};

// Os textos de script de uma cena, como o Play os compila (com as variaveis //[visible] aplicadas).
std::vector<std::string> sceneScriptTexts(const Project& project, tool::Scene& scene);

}  // namespace editor::scene_flow
