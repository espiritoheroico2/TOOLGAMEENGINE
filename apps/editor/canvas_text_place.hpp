#pragma once

// Onde o texto de um elemento do Canvas fica dentro da caixa dele. Uma conta so para Text, Panel e Button, no jogo e na previa.
#include "view_shapes.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace editor::canvas_text_place {

// Indice = passo do alinhamento: 0 = comeco, 1 = meio, 2 = fim. Os nomes vao para a cena.
inline constexpr const char* kNamesX[] = {"left", "center", "right"};
inline constexpr const char* kNamesY[] = {"top", "middle", "bottom"};
inline constexpr float kMaxPadding = 1000.f;

inline int indexOf(const char* const (&names)[3], const char* name, int fallback) {
  for (int i = 0; i < 3; ++i) if (std::strcmp(names[i], name) == 0) return i;
  return fallback;
}

struct Place {
  view::Pixel at{};          // ponto de ancoragem
  float ax = 0.f, ay = 0.f;  // fracao do texto que fica antes do ponto: 0 = comeco, 0.5 = meio, 1 = fim
  float room = 0.f;          // largura livre entre as margens
};

// `padding` em pixels da tela. Margem maior que a caixa: o texto fica no meio dela.
inline Place placeText(view::Pixel a, view::Pixel b, int alignX, int alignY, float padding) {
  Place p;
  p.ax = 0.5f * static_cast<float>(std::clamp(alignX, 0, 2));
  p.ay = 0.5f * static_cast<float>(std::clamp(alignY, 0, 2));
  const float px = std::min(padding, 0.5f * (b.x - a.x)), py = std::min(padding, 0.5f * (b.y - a.y));
  p.room = b.x - a.x - 2.f * px;
  p.at = {a.x + px + p.room * p.ax, a.y + py + (b.y - a.y - 2.f * py) * p.ay};
  return p;
}

}  // namespace editor::canvas_text_place
