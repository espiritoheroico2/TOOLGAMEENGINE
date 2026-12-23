// Quem faz a sombra do sol no quadro: cascatas da Light Prism ou raios. Funcao pura, testada sem GPU.
// Com raios, as cascatas so sao desenhadas se alguem ainda precisar delas: pagar pelas duas era desperdicio, e no modo
// Light Prism (BVH) a sombra contava duas vezes.
#pragma once
#include "tool/core/types.hpp"

namespace tool::render {

enum class SunShadowSource : u8 {
  Cascades,    // mapa de sombra
  RayMap,      // visibilidade por pixel, lida na iluminacao (DXR / RayQuery)
  RayScreen,   // passe de tela da Light Prism escurece depois; a iluminacao sai sem sombra do sol
};

struct SunShadowInput {
  bool rayMap = false, rayScreen = false;   // o passe de raios roda mesmo neste quadro
  bool sunBeams = false;                    // o feixe de luz marcha fora das superficies: o mapa por pixel nao serve
  bool mirrors = false;                     // o espelho ve a cena de outra camera
};

struct SunShadowPlan {
  SunShadowSource source = SunShadowSource::Cascades;
  bool cascades = true;   // desenhar os mapas de cascata
  // Valor de sunRt no shader (engine_sun_shadow.hlsli): 0 = cascatas, 1 = mapa por raio, 2 = sem sombra aqui.
  f32 shaderMode() const { return static_cast<f32>(source); }
};

constexpr SunShadowPlan planSunShadow(const SunShadowInput& in) {
  const SunShadowSource source = in.rayMap ? SunShadowSource::RayMap : in.rayScreen ? SunShadowSource::RayScreen : SunShadowSource::Cascades;
  return {source, source == SunShadowSource::Cascades || in.sunBeams || in.mirrors};
}

}  // namespace tool::render
