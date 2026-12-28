// ToolEngine - Helpers puros de skins e animacoes glTF (C1 Etapa 1, zero ciclo entre tool::assets e tool::anim).
#pragma once
#include "tool/assets/model.hpp"

#include <algorithm>
#include <cmath>

namespace tool::assets {

// Converte 16 floats column-major do glTF (m[col * 4 + row]) para tool::Mat4.
inline Mat4 gltfMat4ToTool(const f32 m[16]) noexcept {
  Mat4 out = Mat4::identity();
  for (int col = 0; col < 4; ++col)
    for (int row = 0; row < 4; ++row)
      out.m[col][row] = m[col * 4 + row];
  return out;
}

// Renormaliza 4 pesos de influencia de osso (JOINTS_0 / WEIGHTS_0).
inline void normalizeSkinWeights(f32 w[4]) noexcept {
  const f32 sum = w[0] + w[1] + w[2] + w[3];
  if (sum > 1e-8f && std::isfinite(sum)) {
    const f32 inv = 1.f / sum;
    for (int i = 0; i < 4; ++i) w[i] *= inv;
  } else {
    w[0] = 1.f; w[1] = w[2] = w[3] = 0.f;
  }
}

// Valida monotonicidade nao-decrescente de timestamps e contagem esperada de valores por keyframe.
inline bool validateAnimChannel(const ImportedAnimChannel& ch) noexcept {
  const size_t comps = ch.path == ImportedAnimChannel::Path::Rotation ? 4u : 3u;
  const size_t mult = ch.interpolation == ImportedAnimChannel::Interp::CubicSpline ? 3u : 1u;
  if (ch.targetNode < 0 || ch.times.empty()) return false;
  if (ch.values.size() != ch.times.size() * comps * mult) return false;
  for (size_t i = 0; i < ch.times.size(); ++i) {
    if (!std::isfinite(ch.times[i])) return false;
    if (i > 0 && ch.times[i] < ch.times[i - 1]) return false;
  }
  return true;
}

inline f32 computeClipDuration(const ImportedAnimClip& clip) noexcept {
  f32 dur = 0.f;
  for (const auto& ch : clip.channels) {
    if (!ch.times.empty()) dur = std::max(dur, ch.times.back());
  }
  return dur;
}

// Calcula a matriz IBM valida para cada junta; preenche identidade se ausente ou divergente.
inline bool validateSkin(const ImportedSkin& skin, size_t nodeCount) noexcept {
  if (skin.joints.empty() || skin.inverseBindMatrices.size() != skin.joints.size()) return false;
  for (int j : skin.joints) {
    if (j < 0 || static_cast<size_t>(j) >= nodeCount) return false;
  }
  return true;
}

} // namespace tool::assets
