#pragma once

// Janela Jogo: regras de enquadramento que nao dependem de janela. Encaixa a imagem da camera de jogo na area da
// janela (letterbox: proporcao mantida, barras nas laterais ou em cima e embaixo), divide a area entre duas
// cameras principais e calcula o recorte da textura no modo preencher. A janela SpriteUI (game_view_panel.hpp)
// so desenha. Sem SpriteUI: roda no ctest como Editor.GameViewModel.
//
// Exemplo: a camera do jogo renderiza 16:9 e a janela tem 800 x 800. A imagem fica com 800 x 450, centrada, e
// sobram 175 px de barra preta em cima e 175 px embaixo. Se a janela ficar 1600 x 900, a imagem vira 1600 x 900 e
// as barras vao para as laterais (400 px de cada lado).
//
// Como funciona:
//   letterbox:   maior retangulo com a proporcao da imagem, centrado na area.
//   splitCells:  de uma a quatro cameras, na divisao escolhida na cena (SplitPlan), com folga.
//   fillUv:      recorte centrado da textura para cobrir a area sem distorcer (o que sobra e cortado).

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace editor::game_view_model {

struct Rect {
  float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
};

// Maior retangulo com a proporcao srcW / srcH cabendo em area, centrado. Imagem sem tamanho valido ocupa a area toda.
inline Rect letterbox(Rect area, float srcW, float srcH) {
  if (!(srcW > 0.f) || !(srcH > 0.f) || !(area.w > 0.f) || !(area.h > 0.f)) return area;
  const float k = std::min(area.w / srcW, area.h / srcH);
  const float w = srcW * k, h = srcH * k;
  return {area.x + (area.w - w) * 0.5f, area.y + (area.h - h) * 0.5f, w, h};
}

// Tamanho interno da imagem: o da celula, reduzido por igual ate caber em maxLong x maxShort (em pe ou deitado).
// Prender cada lado sozinho mudava a proporcao e a tela em pe ou ultralarga saia esticada.
inline std::array<int, 2> fitPixels(float w, float h, float maxLong, float maxShort) {
  if (!(w > 0.f) || !(h > 0.f)) return {32, 32};
  const float k = std::min({1.f, maxLong / std::max(w, h), maxShort / std::min(w, h)});
  return {std::max(32, static_cast<int>(w * k + 0.5f)), std::max(32, static_cast<int>(h * k + 0.5f))};
}

// Como a tela se divide, por numero de cameras. Gravado na cena; as opcoes estao em settings_model.hpp, na mesma ordem.
struct SplitPlan {
  bool vertical = true;   // duas: lado a lado, ou em cima e embaixo
  int three = 0;          // 0 duas em cima e uma embaixo, 1 uma em cima e duas embaixo, 2 duas a esquerda e uma em pe a direita, 3 o contrario, 4 colunas
  int four = 0;           // 0 grade 2 x 2, 1 colunas, 2 linhas
};

inline constexpr std::size_t kMaxSplit = 4;

// Celulas das cameras dentro de area, na ordem dos jogadores, com folga `gap` entre elas. Uma camera usa a area toda.
// Cada celula e dada em fracoes da area; so os lados internos cedem metade da folga, entao as bordas de fora ficam no lugar.
inline std::vector<Rect> splitCells(Rect area, std::size_t count, const SplitPlan& plan, float gap) {
  constexpr float h = 0.5f, t = 1.f / 3.f, q = 0.25f;
  static const std::vector<Rect> kThree[] = {
      {{0, 0, h, h}, {h, 0, h, h}, {0, h, 1, h}}, {{0, 0, 1, h}, {0, h, h, h}, {h, h, h, h}}, {{0, 0, h, h}, {0, h, h, h}, {h, 0, h, 1}},
      {{0, 0, h, 1}, {h, 0, h, h}, {h, h, h, h}}, {{0, 0, t, 1}, {t, 0, t, 1}, {2 * t, 0, t, 1}}};
  static const std::vector<Rect> kFour[] = {
      {{0, 0, h, h}, {h, 0, h, h}, {0, h, h, h}, {h, h, h, h}}, {{0, 0, q, 1}, {q, 0, q, 1}, {h, 0, q, 1}, {h + q, 0, q, 1}},
      {{0, 0, 1, q}, {0, q, 1, q}, {0, h, 1, q}, {0, h + q, 1, q}}};
  std::vector<Rect> cells;
  if (count == 0) return cells;
  if (count == 1) return {area};
  if (count == 2) cells = plan.vertical ? std::vector<Rect>{{0, 0, h, 1}, {h, 0, h, 1}} : std::vector<Rect>{{0, 0, 1, h}, {0, h, 1, h}};
  else if (count == 3) cells = kThree[std::clamp(plan.three, 0, 4)];
  else cells = kFour[std::clamp(plan.four, 0, 2)];
  const auto side = [gap](float start, float size, float from, float len) {   // {posicao, tamanho} de um eixo
    const float a = start > 0.001f ? gap * 0.5f : 0.f, b = start + size < 0.999f ? gap * 0.5f : 0.f;
    return std::array<float, 2>{from + start * len + a, std::max(0.f, size * len - a - b)};
  };
  for (Rect& r : cells) {
    const auto x = side(r.x, r.w, area.x, area.w), y = side(r.y, r.h, area.y, area.h);
    r = {x[0], y[0], x[1], y[1]};
  }
  return cells;
}

// Regiao da textura (u, v, largura, altura) que cobre area sem distorcer. O que passa da proporcao e cortado ao centro.
inline std::array<float, 4> fillUv(Rect area, float srcW, float srcH) {
  if (!(srcW > 0.f) || !(srcH > 0.f) || !(area.w > 0.f) || !(area.h > 0.f)) return {0.f, 0.f, 1.f, 1.f};
  const float areaAspect = area.w / area.h, srcAspect = srcW / srcH;
  if (srcAspect > areaAspect) {   // imagem mais larga: corta os lados
    const float w = areaAspect / srcAspect;
    return {(1.f - w) * 0.5f, 0.f, w, 1.f};
  }
  const float h = srcAspect / areaAspect;   // imagem mais alta: corta em cima e embaixo
  return {0.f, (1.f - h) * 0.5f, 1.f, h};
}

}  // namespace editor::game_view_model
