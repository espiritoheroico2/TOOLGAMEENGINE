#pragma once
// Auto-layout em camadas dos grafos de nos (Narrative e Shader Graph). Puro: sem SDL nem JSON.
// Regra: no com posicao valida e sem sobreposicao nunca se mexe; os demais vao para colunas por profundidade
// de ligacao (quem alimenta fica a esquerda), em linhas livres.
#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>
#include <vector>

namespace editor::node_layout {

struct Rect { float x = 0.f, y = 0.f, w = 0.f, h = 0.f; };
struct Item { Rect r; bool placed = false; };   // placed: o no ja tinha posicao gravada
struct Edge { int from = 0, to = 0; };          // `from` alimenta `to`
struct Fit { float zoom = 1.f, panX = 0.f, panY = 0.f; };

inline bool intersects(const Rect& a, const Rect& b, float gap) {
  return a.x < b.x + b.w + gap && b.x < a.x + a.w + gap && a.y < b.y + b.h + gap && b.y < a.y + a.h + gap;
}

// Indices que precisam de lugar novo: sem posicao, ou sobrepostos a um no anterior que ficou.
inline std::vector<int> misplaced(const std::vector<Item>& v) {
  std::vector<int> bad;
  std::vector<int> kept;
  for (int i = 0; i < static_cast<int>(v.size()); ++i) {
    bool ok = v[static_cast<std::size_t>(i)].placed;
    for (int k : kept) if (ok && intersects(v[static_cast<std::size_t>(i)].r, v[static_cast<std::size_t>(k)].r, 0.f)) ok = false;
    (ok ? kept : bad).push_back(i);
  }
  return bad;
}
inline bool needsLayout(const std::vector<Item>& v) { return !misplaced(v).empty(); }

inline void autoLayout(std::vector<Item>& v, const std::vector<Edge>& edges, float gap = 24.f, float originX = 40.f, float originY = 40.f) {
  const std::vector<int> bad = misplaced(v);
  if (bad.empty()) return;
  const int n = static_cast<int>(v.size());
  // Profundidade = caminho mais longo ate o no; n passadas bastam e cortam ciclos.
  std::vector<int> depth(static_cast<std::size_t>(n), 0);
  for (int pass = 0; pass < n; ++pass) {
    bool changed = false;
    for (const Edge& e : edges) {
      if (e.from < 0 || e.to < 0 || e.from >= n || e.to >= n || e.from == e.to) continue;
      if (depth[static_cast<std::size_t>(e.to)] < depth[static_cast<std::size_t>(e.from)] + 1 && depth[static_cast<std::size_t>(e.from)] < n) {
        depth[static_cast<std::size_t>(e.to)] = depth[static_cast<std::size_t>(e.from)] + 1;
        changed = true;
      }
    }
    if (!changed) break;
  }
  float maxW = 1.f;
  for (const Item& it : v) maxW = std::max(maxW, it.r.w);
  std::vector<bool> isBad(static_cast<std::size_t>(n), false);
  for (int i : bad) isBad[static_cast<std::size_t>(i)] = true;
  std::vector<int> order = bad;
  std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return depth[static_cast<std::size_t>(a)] < depth[static_cast<std::size_t>(b)]; });
  std::vector<int> done;   // quem ja esta fixo (mantidos + ja colocados)
  for (int i = 0; i < n; ++i) if (!isBad[static_cast<std::size_t>(i)]) done.push_back(i);
  for (int i : order) {
    Item& it = v[static_cast<std::size_t>(i)];
    it.r.x = originX + static_cast<float>(depth[static_cast<std::size_t>(i)]) * (maxW + gap * 2.f);
    it.r.y = originY;
    for (bool moved = true; moved;) {   // desce ate o proximo vao livre
      moved = false;
      for (int k : done) {
        const Rect& o = v[static_cast<std::size_t>(k)].r;
        if (intersects(it.r, o, gap)) { it.r.y = o.y + o.h + gap; moved = true; }
      }
    }
    it.placed = true;
    done.push_back(i);
  }
}

// Lugar livre de w x h o mais perto do centro (cx, cy): procura em aneis de passo (tamanho + folga).
inline Rect freeSpot(const std::vector<Item>& v, float w, float h, float cx, float cy, float gap = 24.f) {
  const float sx = w + gap, sy = h + gap;
  auto freeAt = [&](Rect r) { for (const Item& o : v) if (intersects(r, o.r, gap * 0.5f)) return false; return true; };
  Rect best{cx - w * 0.5f, cy - h * 0.5f, w, h};
  if (freeAt(best)) return best;
  for (int ring = 1; ring < 64; ++ring) {
    bool found = false;
    float bestD = 0.f;
    for (int dy = -ring; dy <= ring; ++dy)
      for (int dx = -ring; dx <= ring; ++dx) {
        if (std::max(std::abs(dx), std::abs(dy)) != ring) continue;
        Rect r{cx - w * 0.5f + static_cast<float>(dx) * sx, cy - h * 0.5f + static_cast<float>(dy) * sy, w, h};
        const float d = static_cast<float>(dx * dx) * sx * sx + static_cast<float>(dy * dy) * sy * sy;
        if (freeAt(r) && (!found || d < bestD)) { found = true; bestD = d; best = r; }
      }
    if (found) return best;
  }
  return best;   // shortcut: 64 aneis (grafo absurdo), cai no centro; subir se precisar
}

// Zoom e pan (pixels da vista, origem no canto da vista) para todos os nos caberem com margem. Sem nos: padrao.
inline Fit fitView(const std::vector<Item>& v, float viewW, float viewH, float margin, float minZoom, float maxZoom) {
  Fit f;
  if (v.empty() || viewW <= 0.f || viewH <= 0.f) return f;
  float x0 = v[0].r.x, y0 = v[0].r.y, x1 = x0, y1 = y0;
  for (const Item& it : v) {
    x0 = std::min(x0, it.r.x); y0 = std::min(y0, it.r.y);
    x1 = std::max(x1, it.r.x + it.r.w); y1 = std::max(y1, it.r.y + it.r.h);
  }
  const float bw = std::max(1.f, x1 - x0), bh = std::max(1.f, y1 - y0);
  f.zoom = std::clamp(std::min((viewW - 2.f * margin) / bw, (viewH - 2.f * margin) / bh), minZoom, maxZoom);
  f.panX = (viewW - bw * f.zoom) * 0.5f - x0 * f.zoom;
  f.panY = (viewH - bh * f.zoom) * 0.5f - y0 * f.zoom;
  return f;
}

} // namespace editor::node_layout
