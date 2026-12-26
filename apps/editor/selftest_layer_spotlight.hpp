// Autoteste do destaque de camada: a imagem da Scene apaga o que esta fora da aba; a do jogo nunca muda.
#pragma once

#include "editor_state.hpp"

#include <cstring>
#include <string>
#include <vector>

namespace editor {

template <class Check>
inline void runLayerSpotlightChecks(Editor& ed, Check&& check) {
  constexpr int kSide = 64;
  const UndoState before = ed.captureState();
  const auto api = ed.apiActive;
  const bool sky = ed.sceneInfo.sky.enabled;
  ed.apiActive = 0;   // a imagem da CPU volta sempre; o caminho da GPU e conferido na tela
  ed.sceneInfo.sky.enabled = false;
  clearScene(ed.scene, true);
  tool::World& w = ed.scene.world();
  const tool::Entity box = ed.makeMesh("LsBox", 0, 0.f, 0.f, 0.f);
  if (auto* mr = w.get<MeshRenderer>(box)) { mr->color[0] = 1.f; mr->color[1] = 0.f; mr->color[2] = 0.f; }
  const tool::Entity lamp = ed.makePointLight();   // a cena foi limpa: sem luz a caixa sairia preta
  if (auto* l = w.get<LightComp>(lamp)) { l->light.color = {1.f, 1.f, 1.f}; l->light.intensity = 6.f; l->light.castShadow = false; }
  if (auto* t = w.get<Transform>(lamp)) { t->pos[0] = 0.f; t->pos[1] = 0.f; t->pos[2] = 3.f; }
  std::string err;
  const std::uint32_t hud = scene_layers::create(w, ed.ensureEntityManager(), "LsHud", err);
  scene_layers::setActive(w, hud);   // a caixa esta em Default: fica fora da aba

  tool::Camera cam;
  cam.eye = {0.f, 0.f, 3.f};
  cam.target = {0.f, 0.f, 0.f};
  const auto shot = [&](Zone zone, bool scene) {
    const auto view = ed.spotlight.view(w, scene);
    const tool::u8* px = ed.renderView(cam, kSide, kSide, zone, nullptr);
    return px ? std::vector<tool::u8>(px, px + kSide * kSide * 4) : std::vector<tool::u8>{};
  };
  const std::size_t mid = static_cast<std::size_t>(kSide / 2 * kSide + kSide / 2) * 4u;
  ed.spotlight.on = false;
  const std::vector<tool::u8> sceneOff = shot(Zone::SceneRender, true), gameOff = shot(Zone::GameRender, false);
  ed.spotlight.on = true;
  const std::vector<tool::u8> sceneOn = shot(Zone::SceneRender, true), gameOn = shot(Zone::GameRender, false);
  const auto rgb = [&](const std::vector<tool::u8>& p) { return p.empty() ? std::string("none") : std::to_string(p[mid]) + "," + std::to_string(p[mid + 1]) + "," + std::to_string(p[mid + 2]); };
  const std::string seen = " (off " + rgb(sceneOff) + ", on " + rgb(sceneOn) + ")";
  check(!sceneOff.empty() && !sceneOn.empty() && sceneOff[mid] > sceneOff[mid + 1] + 60 && sceneOn[mid + 1] > sceneOff[mid + 1] && sceneOn[mid] < sceneOff[mid],
        ("layer highlight: an object outside the open layer turns grey in the Scene" + seen).c_str());
  check(!gameOff.empty() && gameOn == gameOff, "layer_highlight_never_reaches_game_view: the game image does not change");
  scene_layers::setActive(w, 0);
  check(shot(Zone::SceneRender, true) == sceneOff, "layer highlight: an object of the open layer keeps its look");

  ed.spotlight.on = false;
  ed.apiActive = api;
  ed.sceneInfo.sky.enabled = sky;
  ed.restoreState(before);
  ed.undoReset();
}

}  // namespace editor
