// ToolEngine Editor - raio envolvente no mundo para culling e CSM de chunks voxel (BUG-068).
#pragma once
#include "tool/math/math.hpp"

#include <algorithm>
#include <cmath>

namespace editor {

// Escala o raio da diagonal do chunk pelo maior eixo da matriz de mundo wm.
inline float chunkWorldBoundingRadius(float cell, int chunkSize, const tool::Mat4& wm) {
  const float half = cell * static_cast<float>(chunkSize) * 0.5f;
  const float sc = std::max({std::hypot(wm.m[0][0], wm.m[0][1], wm.m[0][2]),
                             std::hypot(wm.m[1][0], wm.m[1][1], wm.m[1][2]),
                             std::hypot(wm.m[2][0], wm.m[2][1], wm.m[2][2])});
  return half * 1.73205081f * sc;
}

}  // namespace editor
