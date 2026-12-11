// ToolEngine IA - grade espacial densa (nao hash), reconstruida 1x por tick em dois passes O(N + celulas).
#pragma once
#include "tool/core/types.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace tool::ai {

struct SpatialGrid {
  float minX = 0, minZ = 0, cell = 4.0f, inv = 0.25f;
  i32 nx = 1, nz = 1;
  std::vector<u32> cellStart, cursor, cellItems, cellOf;

  // Caixa da cidade (ja com a folga). Fora da caixa o ponto cai na celula da borda.
  void init(float x0, float z0, float x1, float z1, float cellSize, u32 maxItems = 0) {
    cell = std::max(cellSize, 0.5f);
    minX = x0;
    minZ = z0;
    for (;;) {
      nx = std::max(1, static_cast<i32>(std::ceil((x1 - x0) / cell)));
      nz = std::max(1, static_cast<i32>(std::ceil((z1 - z0) / cell)));
      if (static_cast<u64>(nx) * static_cast<u64>(nz) <= 4000000ull) break;
      cell *= 2.0f;                                   // caixa absurda: celulas maiores em vez de memoria absurda
    }
    inv = 1.0f / cell;
    const size_t nc = static_cast<size_t>(nx) * static_cast<size_t>(nz);
    cellStart.assign(nc + 1, 0);
    cursor.assign(nc, 0);
    cellItems.reserve(maxItems);
    cellOf.reserve(maxItems);
  }

  i32 cellX(float x) const { return clampCell((x - minX) * inv, nx); }
  i32 cellZ(float z) const { return clampCell((z - minZ) * inv, nz); }

  // Itens = 0..n-1 na ordem dada; dentro da celula a ordem e sempre crescente (determinismo).
  void build(u32 n, const float* x, const float* z) {
    std::fill(cellStart.begin(), cellStart.end(), 0u);
    if (cellOf.size() < n) cellOf.resize(n);
    if (cellItems.size() < n) cellItems.resize(n);
    for (u32 i = 0; i < n; ++i) {
      const u32 c = static_cast<u32>(cellZ(z[i])) * static_cast<u32>(nx) + static_cast<u32>(cellX(x[i]));
      cellOf[i] = c;
      ++cellStart[c + 1];
    }
    for (size_t c = 0; c + 1 < cellStart.size(); ++c) cellStart[c + 1] += cellStart[c];
    std::copy(cellStart.begin(), cellStart.end() - 1, cursor.begin());
    for (u32 i = 0; i < n; ++i) cellItems[cursor[cellOf[i]]++] = i;
  }

  // 3x3 celulas em ordem fixa (z, depois x), itens crescentes dentro de cada celula.
  template <class F> void forNeighbors(float x, float z, F&& fn) const {
    const i32 cx = cellX(x), cz = cellZ(z);
    for (i32 iz = std::max(cz - 1, 0); iz <= std::min(cz + 1, nz - 1); ++iz)
      for (i32 ix = std::max(cx - 1, 0); ix <= std::min(cx + 1, nx - 1); ++ix) {
        const size_t c = static_cast<size_t>(iz) * static_cast<size_t>(nx) + static_cast<size_t>(ix);
        for (u32 k = cellStart[c]; k < cellStart[c + 1]; ++k) fn(cellItems[k]);
      }
  }

private:
  static i32 clampCell(float f, i32 n) {
    if (!(f > 0.0f)) return 0;                        // tambem pega NaN
    const float hi = static_cast<float>(n - 1);
    return f >= hi ? n - 1 : static_cast<i32>(f);
  }
};

} // namespace tool::ai
