#pragma once

// Q-217: iluminacao fixa de estudio do Mesh Editor. A vista isolada da malha nao pode usar as luzes, o ceu nem o GI da
// cena (uma luz vermelha ao lado do cubo tingia a imagem do editor). Funcao pura: o Editor chama no lugar de coletar luzes.
#include "tool/render/lighting.hpp"

#include <vector>

namespace editor::mesh_studio {

inline constexpr float kAmbient = 0.25f;   // ambiente cinza neutro

// Enche `lights` com a luz chave (direcional, sem sombra) e um preenchimento fraco do lado oposto; devolve o indice
// da chave (o "sol" do quadro). `lights` deve vir vazio.
inline int fillRig(std::vector<tool::Light>& lights, tool::Vec3& ambient) {
  ambient = {kAmbient, kAmbient, kAmbient};
  tool::Light key;
  key.type = tool::LightType::Directional;
  key.direction = {-0.329f, -0.819f, -0.470f};   // mesma direcao do sol padrao (azimute 35, elevacao 55)
  key.color = {1.f, 1.f, 1.f};
  key.intensity = 1.8f;
  key.castShadow = false;   // sem sombra: a vista nao disputa os mapas de sombra da Scene
  tool::Light fill;
  fill.type = tool::LightType::Directional;
  fill.direction = {0.60f, -0.30f, 0.74f};
  fill.color = {0.80f, 0.90f, 1.f};
  fill.intensity = 0.5f;
  fill.castShadow = false;
  const int keyIdx = static_cast<int>(lights.size());
  lights.push_back(key);
  lights.push_back(fill);
  return keyIdx;
}

}  // namespace editor::mesh_studio
