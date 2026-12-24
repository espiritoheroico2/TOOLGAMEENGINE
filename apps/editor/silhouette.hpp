#pragma once

// Contorno do objeto selecionado na tela. Os triangulos (em pixels da vista) pintam uma mascara de meia resolucao; a
// borda da mascara vira linhas (marching squares) e as linhas quase retas sao unidas (Douglas-Peucker).
// Sem Editor e sem SDL: quem chama projeta os triangulos e desenha os segmentos. Teste: tests/test_silhouette.cpp.
//
// shortcut: a mascara nao conhece a profundidade da cena, entao o contorno aparece atraves das paredes;
// upgrade = comparar com a profundidade da GPU quando houver um passe de contorno no renderizador.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace editor::silhouette {

struct P { float x = 0.f, y = 0.f; };
struct Line { P a, b; };

inline constexpr float kCell = 2.f;        // pixels da vista por celula da mascara
inline constexpr float kTolerance = 0.75f; // erro aceito ao unir linhas (celulas)

// Mascara da vista. Uma borda de uma celula em volta fica sempre vazia, para todo contorno fechar.
class Mask {
 public:
  Mask(float viewW, float viewH)
      : w_(std::max(1, static_cast<int>(std::ceil(viewW / kCell))) + 2), h_(std::max(1, static_cast<int>(std::ceil(viewH / kCell))) + 2),
        cell_(static_cast<std::size_t>(w_) * static_cast<std::size_t>(h_), 0) {}

  [[nodiscard]] int width() const { return w_; }
  [[nodiscard]] int height() const { return h_; }
  [[nodiscard]] bool at(int x, int y) const { return cell_[index(x, y)] != 0; }
  // Celula da borda da vista: o objeto continua fora da tela, ali nao ha contorno de verdade.
  [[nodiscard]] bool edgeOfView(int x, int y) const { return x <= 0 || y <= 0 || x >= w_ - 1 || y >= h_ - 1; }

  // Pinta um triangulo (pixels da vista). Triangulo fino demais para cobrir um centro ainda marca as suas arestas.
  void triangle(P a, P b, P c) {
    a = toCell(a); b = toCell(b); c = toCell(c);
    const float minY = std::min({a.y, b.y, c.y}), maxY = std::max({a.y, b.y, c.y});
    const float minX = std::min({a.x, b.x, c.x}), maxX = std::max({a.x, b.x, c.x});
    if (!(maxX >= 1.f && maxY >= 1.f && minX <= static_cast<float>(w_ - 1) && minY <= static_cast<float>(h_ - 1))) return;   // tambem recusa NaN
    const int y0 = clampRow(std::floor(minY)), y1 = clampRow(std::floor(maxY));
    for (int y = y0; y <= y1; ++y) {
      const float cy = static_cast<float>(y) + 0.5f;
      float lo = 1e30f, hi = -1e30f;
      cross(a, b, cy, lo, hi); cross(b, c, cy, lo, hi); cross(c, a, cy, lo, hi);
      if (lo > hi) continue;
      const int x0 = static_cast<int>(std::clamp(std::ceil(lo - 0.5f), 1.f, static_cast<float>(w_ - 1)));
      const int x1 = static_cast<int>(std::clamp(std::floor(hi - 0.5f), 0.f, static_cast<float>(w_ - 2)));
      for (int x = x0; x <= x1; ++x) cell_[index(x, y)] = 1;
    }
    if (maxX - minX < 1.5f || maxY - minY < 1.5f) { thin(a, b); thin(b, c); thin(c, a); }
  }

 private:
  [[nodiscard]] std::size_t index(int x, int y) const { return static_cast<std::size_t>(y) * static_cast<std::size_t>(w_) + static_cast<std::size_t>(x); }
  [[nodiscard]] static P toCell(P p) { return {p.x / kCell + 1.f, p.y / kCell + 1.f}; }
  [[nodiscard]] int clampRow(float y) const { return static_cast<int>(std::clamp(y, 1.f, static_cast<float>(h_ - 2))); }

  static void cross(P a, P b, float y, float& lo, float& hi) {
    if ((a.y <= y) == (b.y <= y)) return;
    const float x = a.x + (b.x - a.x) * ((y - a.y) / (b.y - a.y));
    lo = std::min(lo, x);
    hi = std::max(hi, x);
  }

  void thin(P a, P b) {
    const float len = std::max(std::fabs(b.x - a.x), std::fabs(b.y - a.y));
    const int n = static_cast<int>(std::min(len, static_cast<float>(w_ + h_))) + 1;
    for (int i = 0; i <= n; ++i) {
      const float t = static_cast<float>(i) / static_cast<float>(n);
      const float x = a.x + (b.x - a.x) * t, y = a.y + (b.y - a.y) * t;
      if (x >= 1.f && y >= 1.f && x < static_cast<float>(w_ - 1) && y < static_cast<float>(h_ - 1)) cell_[index(static_cast<int>(x), static_cast<int>(y))] = 1;
    }
  }

  int w_, h_;
  std::vector<std::uint8_t> cell_;
};

namespace detail {

// Pontos medios entre celulas, em meias celulas (inteiros): servem de chave para ligar os pedacos.
struct Key { int x = 0, y = 0; bool operator==(const Key& o) const { return x == o.x && y == o.y; } };
struct Hash { std::size_t operator()(const Key& k) const { return static_cast<std::size_t>(k.x) * 73856093u ^ static_cast<std::size_t>(k.y) * 19349663u; } };

// Remove os pontos que mudam a curva menos que a tolerancia.
inline void simplify(const std::vector<Key>& pts, std::vector<std::size_t>& keep) {
  std::vector<std::uint8_t> on(pts.size(), 0);
  std::vector<std::pair<std::size_t, std::size_t>> todo;
  const std::size_t mid = pts.size() / 2;   // contorno fechado: dois trechos, para a base nunca ter comprimento zero
  on.front() = on.back() = on[mid] = 1;
  todo.push_back({0, mid});
  todo.push_back({mid, pts.size() - 1});
  while (!todo.empty()) {
    const auto [a, b] = todo.back();
    todo.pop_back();
    if (b <= a + 1) continue;
    const float dx = static_cast<float>(pts[b].x - pts[a].x), dy = static_cast<float>(pts[b].y - pts[a].y);
    const float len = std::max(1e-3f, std::hypot(dx, dy));
    float worst = 0.f;
    std::size_t at = a;
    for (std::size_t i = a + 1; i < b; ++i) {
      const float ex = static_cast<float>(pts[i].x - pts[a].x), ey = static_cast<float>(pts[i].y - pts[a].y);
      const float d = dx == 0.f && dy == 0.f ? std::hypot(ex, ey) : std::fabs(ex * dy - ey * dx) / len;
      if (d > worst) { worst = d; at = i; }
    }
    if (worst <= kTolerance * 2.f) continue;   // *2: os pontos estao em meias celulas
    on[at] = 1;
    todo.push_back({a, at});
    todo.push_back({at, b});
  }
  for (std::size_t i = 0; i < pts.size(); ++i) if (on[i]) keep.push_back(i);
}

}  // namespace detail

// Contornos da mascara, em pixels da vista. Trechos na borda da vista nao saem.
inline std::vector<Line> outline(const Mask& m) {
  using detail::Key;
  // Cada quadrado de 4 celulas liga lados com cheio de um lado e vazio do outro; o sentido (cheio a direita) da uma
  // unica saida por ponto, menos nos cantos em X, onde os dois pedacos saem de pontos diferentes.
  std::unordered_map<Key, Key, detail::Hash> next;
  for (int y = 0; y + 1 < m.height(); ++y) {
    for (int x = 0; x + 1 < m.width(); ++x) {
      const bool tl = m.at(x, y), tr = m.at(x + 1, y), bl = m.at(x, y + 1), br = m.at(x + 1, y + 1);
      const int code = (tl ? 1 : 0) | (tr ? 2 : 0) | (br ? 4 : 0) | (bl ? 8 : 0);
      if (code == 0 || code == 15) continue;
      const Key top{2 * x + 1, 2 * y}, right{2 * x + 2, 2 * y + 1}, bottom{2 * x + 1, 2 * y + 2}, left{2 * x, 2 * y + 1};
      switch (code) {
        case 1: next[top] = left; break;
        case 2: next[right] = top; break;
        case 3: next[right] = left; break;
        case 4: next[bottom] = right; break;
        case 5: next[top] = left; next[bottom] = right; break;
        case 6: next[bottom] = top; break;
        case 7: next[bottom] = left; break;
        case 8: next[left] = bottom; break;
        case 9: next[top] = bottom; break;
        case 10: next[right] = top; next[left] = bottom; break;
        case 11: next[right] = bottom; break;
        case 12: next[left] = right; break;
        case 13: next[top] = right; break;
        default: next[left] = top; break;   // 14
      }
    }
  }
  std::vector<Line> out;
  std::vector<Key> ring;
  std::vector<std::size_t> keep;
  // Celula (centro em +0.5, borda vazia de 1) para pixels da vista.
  const auto px = [](Key k) { return P{(static_cast<float>(k.x) * 0.5f - 0.5f) * kCell, (static_cast<float>(k.y) * 0.5f - 0.5f) * kCell}; };
  const float maxX = (static_cast<float>(m.width()) - 2.f) * kCell, maxY = (static_cast<float>(m.height()) - 2.f) * kCell;
  const auto onEdge = [&](P a, P b) {
    const auto close = [](float u, float v) { return std::fabs(u - v) <= kCell; };
    return (close(a.x, 0.f) && close(b.x, 0.f)) || (close(a.y, 0.f) && close(b.y, 0.f)) || (close(a.x, maxX) && close(b.x, maxX)) || (close(a.y, maxY) && close(b.y, maxY));
  };
  while (!next.empty()) {
    ring.clear();
    keep.clear();
    ring.push_back(next.begin()->first);
    for (auto it = next.begin(); it != next.end(); it = next.find(ring.back())) {
      ring.push_back(it->second);
      next.erase(it);
    }
    if (ring.size() < 4) continue;
    detail::simplify(ring, keep);
    for (std::size_t i = 0; i + 1 < keep.size(); ++i) {
      const P a = px(ring[keep[i]]), b = px(ring[keep[i + 1]]);
      if (!onEdge(a, b)) out.push_back({a, b});
    }
  }
  return out;
}

}  // namespace editor::silhouette
