#pragma once

// Fatiamento por alfa do Sprite Editor (plano 43, escopo 7, A3). Funcao pura, sem SDL: acha as regioes opacas da imagem
// (pixels com alfa acima do limite, conectados pelos 4 vizinhos) e devolve a caixa de cada uma. Assim a folha pode ter
// frames irregulares, sem grade. Entrada: RGBA8 linha a linha de cima para baixo (como tool::Texture::rgba).
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <vector>

namespace editor::sprite_slicing {

struct Rect {
  int x = 0, y = 0, w = 0, h = 0;   // canto superior esquerdo e tamanho em pixels
};

// Regioes opacas conectadas. Descarta regioes com menos de minArea pixels (ruido). Retorna as caixas ordenadas por
// linha (y) e depois por coluna (x) do canto superior esquerdo. Tamanho invalido do buffer: lista vazia.
inline std::vector<Rect> alphaSlices(const std::vector<std::uint8_t>& rgba, int w, int h, std::uint8_t threshold, int minArea) {
  std::vector<Rect> out;
  if (w <= 0 || h <= 0) return out;
  const std::size_t count = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
  if (rgba.size() != count * 4) return out;
  std::vector<std::uint8_t> seen(count, 0);
  std::vector<std::size_t> stack;
  for (int y0 = 0; y0 < h; ++y0) {
    for (int x0 = 0; x0 < w; ++x0) {
      const std::size_t start = static_cast<std::size_t>(y0) * w + x0;
      if (seen[start] || rgba[start * 4 + 3] <= threshold) continue;
      // Flood fill iterativo (pilha), sem recursao: imagens grandes nao estouram a pilha de execucao.
      int minX = x0, maxX = x0, minY = y0, maxY = y0, area = 0;
      stack.clear();
      stack.push_back(start);
      seen[start] = 1;
      while (!stack.empty()) {
        const std::size_t p = stack.back();
        stack.pop_back();
        ++area;
        const int px = static_cast<int>(p % static_cast<std::size_t>(w));
        const int py = static_cast<int>(p / static_cast<std::size_t>(w));
        minX = std::min(minX, px); maxX = std::max(maxX, px);
        minY = std::min(minY, py); maxY = std::max(maxY, py);
        const int nx[4] = {px - 1, px + 1, px, px};
        const int ny[4] = {py, py, py - 1, py + 1};
        for (int k = 0; k < 4; ++k) {
          if (nx[k] < 0 || nx[k] >= w || ny[k] < 0 || ny[k] >= h) continue;
          const std::size_t q = static_cast<std::size_t>(ny[k]) * w + nx[k];
          if (seen[q] || rgba[q * 4 + 3] <= threshold) continue;
          seen[q] = 1;
          stack.push_back(q);
        }
      }
      if (area >= minArea) out.push_back({minX, minY, maxX - minX + 1, maxY - minY + 1});
    }
  }
  std::sort(out.begin(), out.end(), [](const Rect& a, const Rect& b) {
    return a.y != b.y ? a.y < b.y : a.x < b.x;
  });
  return out;
}

}  // namespace editor::sprite_slicing
