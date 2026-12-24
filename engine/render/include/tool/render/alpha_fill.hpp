// Cor dos pontos invisiveis de uma imagem recortada. Um ponto com alfa 0 nao aparece, mas a cor dele entra na suavizacao e
// nos mips e vira uma linha (branca, em muitas folhas de sprites) em volta do desenho.
#pragma once
#include "tool/core/types.hpp"

#include <vector>

namespace tool::render {

// Espalha a cor do desenho para os pontos invisiveis; o alfa nao muda. So age quando TODOS eles tem a mesma cor (sobra de
// exportacao). Cores variadas podem ser informacao de um material opaco, que ignora o alfa: ficam como estao.
inline bool fillHiddenColor(std::vector<u8>& rgba, u32 w, u32 h) {
  const size_t n = static_cast<size_t>(w) * h;
  if (n == 0 || rgba.size() != n * 4u) return false;
  size_t hidden = 0, first = 0;
  for (size_t i = 0; i < n; ++i) {
    const u8* p = &rgba[i * 4u];
    if (p[3] != 0) continue;
    if (hidden++ == 0) { first = i; continue; }
    const u8* f = &rgba[first * 4u];
    if (p[0] != f[0] || p[1] != f[1] || p[2] != f[2]) return false;
  }
  if (hidden == 0 || hidden == n) return false;
  std::vector<bool> done(n);
  std::vector<u32> front, next;
  for (size_t i = 0; i < n; ++i) if (rgba[i * 4u + 3u] != 0) done[i] = true;
  auto spread = [&](u32 i) {
    const u32 x = i % w, y = i / w;
    auto to = [&](u32 j) {
      if (done[j]) return;
      done[j] = true;
      for (u32 c = 0; c < 3; ++c) rgba[static_cast<size_t>(j) * 4u + c] = rgba[static_cast<size_t>(i) * 4u + c];
      next.push_back(j);
    };
    if (x > 0) to(i - 1);
    if (x + 1 < w) to(i + 1);
    if (y > 0) to(i - w);
    if (y + 1 < h) to(i + w);
  };
  for (size_t i = 0; i < n; ++i) if (rgba[i * 4u + 3u] != 0) spread(static_cast<u32>(i));
  while (!next.empty()) {
    front.swap(next); next.clear();
    for (const u32 i : front) spread(i);
  }
  return true;
}

}  // namespace tool::render
