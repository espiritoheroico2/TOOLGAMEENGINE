#pragma once
// Dica pura de alcance 3D para AudioSource (BUG-392).
#include "components.hpp"
#include "tool/core/types.hpp"

#include <cmath>
#include <string>

namespace editor {

inline std::string audioHint(const AudioSource& a, tool::Vec3 ouvinte, tool::Vec3 fonte) {
  if (!a.spatial) return {};
  const float dx = fonte.x - ouvinte.x;
  const float dy = fonte.y - ouvinte.y;
  const float dz = fonte.z - ouvinte.z;
  const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
  if (dist > a.maxDistance) {
    return "3D sound is beyond maxDistance (" + std::to_string(static_cast<int>(std::round(dist))) +
           "m > " + std::to_string(static_cast<int>(std::round(a.maxDistance))) +
           "m) from Sound Ear camera; heard as silent";
  }
  return {};
}

} // namespace editor
