// ToolEngine - sintaxe facil: troca de cenas. Entra por tool/core/easy.hpp.
#pragma once
#include "tool/core/easy/base.hpp"

namespace tool {
struct Fade {   // sem nada = sem fade
  float r = 0.0f, g = 0.0f, b = 0.0f, seconds = 0.0f;
  constexpr Fade lasting(float s) const { return Fade{r, g, b, s}; }
};
inline constexpr Fade Black{0.0f, 0.0f, 0.0f, 0.4f};
inline constexpr Fade White{1.0f, 1.0f, 1.0f, 0.4f};

struct SceneOptions {   // a ordem dos campos vale: C++ exige escrever nesta ordem
  const char* miniScene = nullptr;   // cena pequena jogada enquanto carrega
  const char* image = nullptr;       // ou uma imagem parada
  const char* music = nullptr;       // toca durante a espera
  Fade fade{};                       // opcional: Black, White, Black.lasting(1)
  float leaveTime = 0.0f;            // tempo para a SUA animacao de saida (evento "scene_leaving")
  float minTime = 0.0f;              // espera minima na imagem ou mini cena
};
namespace detail {
inline bool sceneCall(int change, const char* scene, int id, const SceneOptions& o) {
  if (!v13()) return false;
  ToolSceneRequest r = {change, scene, id, o.miniScene, o.image, o.music, {o.fade.r, o.fade.g, o.fade.b, o.fade.seconds}, o.leaveTime, o.minTime};
  return now->sceneRequest(now->host, &r);
}
}  // namespace detail
inline bool loadScene(const char* name, const SceneOptions& o = {}) { return detail::sceneCall(0, name, -1, o); }
inline bool loadScene(int id, const SceneOptions& o = {}) { return detail::sceneCall(0, nullptr, id, o); }
inline bool changeSceneOnLoad(const char* name, const SceneOptions& o = {}) { return detail::sceneCall(1, name, -1, o); }
inline bool changeSceneOnLoad(int id, const SceneOptions& o = {}) { return detail::sceneCall(1, nullptr, id, o); }
inline bool changeSceneOnLoad() { return detail::sceneCall(1, nullptr, -1, SceneOptions{}); }   // a que ja foi pedida
inline float sceneProgress() { return detail::v13() ? detail::now->sceneProgress(detail::now->host) : -1.0f; }
inline bool sceneReady() { return sceneProgress() >= 1.0f; }
}  // namespace tool
