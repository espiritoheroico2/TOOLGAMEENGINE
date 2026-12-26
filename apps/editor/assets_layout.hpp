#pragma once

// Calculo puro da grade e da forma compacta da janela Assets. Sem dependencias de SDL ou SpriteUI.
#include <algorithm>

namespace editor::assets_layout {

inline constexpr float kCompactBelow = 480.f;
inline constexpr int kMaxCols = 12;
inline constexpr int kMaxRows = 24;

struct Metrics {
  bool compact = false;
  int cols = 6;
  int rows = 4;
  float rowHeight = 96.f;
  float iconSize = 56.f;
  float gridHeight = 384.f;
  float buttonWidth = 140.f;
  float toolWidth = 118.f;
  float crumbWidth = 150.f;
  float padding = 16.f;
  float gap = 8.f;
  int textLines = 19;
};

[[nodiscard]] inline Metrics Compute(float contentW, float contentH, bool iconView) noexcept {
  Metrics m;
  m.compact = contentH > 0.f && contentH < kCompactBelow;
  m.padding = m.compact ? 8.f : 16.f;
  m.gap = m.compact ? 6.f : 8.f;

  const float availW = std::max(1.f, contentW - 2.f * m.padding);
  if (iconView) {
    const float targetCellW = m.compact ? 104.f : 112.f;
    m.cols = std::clamp(static_cast<int>((availW - 12.f) / targetCellW), 1, kMaxCols);
    m.rowHeight = m.compact ? 84.f : 96.f;
    m.iconSize = m.compact ? 44.f : 56.f;
  } else {
    m.cols = 1;
    m.rowHeight = 28.f;
    m.iconSize = 16.f;
  }

  // Barras: em modo compacto ha apenas 1 barra no topo (32) + 1 barra no rodape (32); no modo alto, 3 barras + 2 campos + status.
  const float barsH = m.compact
      ? (2.f * m.padding + 2.f * 32.f + 2.f * m.gap)
      : (2.f * m.padding + 3.f * 32.f + 2.f * 32.f + 20.f + 6.f * m.gap);
  m.gridHeight = std::max(m.rowHeight, contentH - barsH);
  m.rows = std::clamp(static_cast<int>(m.gridHeight / m.rowHeight), 1, kMaxRows);
  m.textLines = std::max(1, static_cast<int>(m.gridHeight / 20.f));

  if (m.compact) {
    m.buttonWidth = std::min(110.f, std::max(24.f, (availW - 8.f) / 9.f));
    m.toolWidth = m.buttonWidth;
    m.crumbWidth = std::min(96.f, std::max(32.f, availW * 0.14f));
  } else {
    m.buttonWidth = std::min(140.f, std::max(24.f, availW / 5.f));
    m.toolWidth = std::min(118.f, std::max(24.f, (availW - 60.f) / 4.f));
    m.crumbWidth = std::min(150.f, std::max(24.f, (availW - 40.f) / 4.f));
  }
  return m;
}

}  // namespace editor::assets_layout
