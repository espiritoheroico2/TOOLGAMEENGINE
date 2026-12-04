#pragma once

// Subsurface prismatic: subsurface scattering estilizado feito por cores. Em vez de simular a difusao da luz dentro do
// material, a iluminacao difusa passa por uma curva de tres tons (sombra, neutro e highlight), como as curvas de um editor
// de imagem. Onde a luz e fraca a cor vem da sombra, onde e forte vem do highlight, e a transicao entre elas e a
// "interseccao de cores" que imita o espalhamento. O wrap (embrulho) deixa a luz passar um pouco do terminador, que e o
// que o subsurface faz de verdade. Esta parte e pura: as contas que o Light Prism vai usar.
//
// Desligado por padrao (sem custo quando inativo). O SSS matematico (difusao real) fica para depois.

#include <algorithm>

namespace editor::sss {

struct V3 {
  float x = 0.f, y = 0.f, z = 0.f;
};
inline V3 mix(V3 a, V3 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }
inline V3 mul(V3 a, V3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }

// Curva de tres tons. Os pontos ficam em t = 0 (sombra), t = 0.5 (neutro) e t = 1 (highlight).
struct Curve {
  bool enabled = false;          // ligado nas Configuracoes (efeito global) e no material (curva propria)
  V3 shadow{0.25f, 0.18f, 0.35f};    // cor da sombra (roxo frio, como no subsurface estilizado)
  V3 neutral{0.7f, 0.6f, 0.55f};     // cor do meio-tom
  V3 highlight{1.f, 0.95f, 0.8f};    // cor do highlight (quente)
  float wrap = 0.3f;             // 0 = terminador seco; maior = a luz passa mais alem do terminador (0..1)
  float strength = 1.f;          // 0 = difuso comum, 1 = so a curva de tons (0..1)
};

// Embrulho da luz difusa: N.L de -1..1 vira 0..1 com a faixa de passagem `wrap`. wrap 0 = max(N.L, 0) (faixa 0..1).
inline float wrapDiffuse(float ndotl, float wrap) {
  const float w = std::clamp(wrap, 0.f, 1.f);
  return std::clamp((ndotl + w) / (1.f + w), 0.f, 1.f);
}

// Cor da curva para um valor de luz t (0..1): interpola sombra -> neutro -> highlight.
inline V3 toneAt(const Curve& c, float t) {
  const float u = std::clamp(t, 0.f, 1.f);
  if (u < 0.5f) return mix(c.shadow, c.neutral, u * 2.f);
  return mix(c.neutral, c.highlight, (u - 0.5f) * 2.f);
}

// Cor final de um ponto: albedo x iluminacao. Desligado = difuso comum (albedo x max(N.L, 0)); ligado = albedo x curva de tons,
// misturado pela forca. Quem chama ja tem N.L e o albedo; o Light Prism troca so esta conta quando o efeito esta ligado.
inline V3 shade(const Curve& c, V3 albedo, float ndotl) {
  const float plain = std::max(ndotl, 0.f);
  if (!c.enabled) return {albedo.x * plain, albedo.y * plain, albedo.z * plain};
  const float t = wrapDiffuse(ndotl, c.wrap);
  const V3 tone = toneAt(c, t);
  const float s = std::clamp(c.strength, 0.f, 1.f);
  const V3 lit = mix(V3{plain, plain, plain}, tone, s);   // forca 0 = difuso comum
  return mul(albedo, lit);
}

}  // namespace editor::sss
