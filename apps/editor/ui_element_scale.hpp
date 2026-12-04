// ToolEngine Editor - escala do elemento do canvas (animacao de crescer e diminuir).
// Funcoes puras, sem SpriteUI: o desenho (view_overlays.hpp) e o acerto de clique usam a mesma caixa, e o selftest
// valida a faixa e a conta. A escala multiplica o tamanho a partir do centro do elemento; 1 = tamanho normal.
#pragma once
#include <algorithm>
#include <cmath>

namespace editor::ui_element_scale {

inline constexpr float kMin = 0.01f;   // menor escala aceita
inline constexpr float kMax = 100.f;   // maior escala aceita

// Escala valida: NaN, zero, negativo ou fora da faixa. Invalido vira 1 (tamanho normal); o resto e preso em [kMin, kMax].
inline float clampScale(float s) {
  if (!(s > 0.f)) return 1.f;   // pega zero, negativo e NaN
  return std::clamp(s, kMin, kMax);
}

// Caixa (x, y, w, h) em fracao do canvas, multiplicada por s a partir do centro.
struct Box {
  float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
};

inline Box scaledBox(float x, float y, float w, float h, float s) {
  const float k = clampScale(s);
  const float nw = w * k, nh = h * k;
  // O centro fica no mesmo lugar: o canto sobe e desce na mesma medida em que o tamanho muda.
  return {x + (w - nw) * 0.5f, y + (h - nh) * 0.5f, nw, nh};
}

}  // namespace editor::ui_element_scale
