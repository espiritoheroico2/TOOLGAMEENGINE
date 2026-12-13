// ToolEngine - Simulation LOD tiers por distancia (60 Hz / 15 Hz / 2 Hz).
#pragma once
#include <cstdint>

namespace tool::scene {

enum class SimLodTier : std::uint8_t { Near60Hz = 0, Mid15Hz = 1, Far2Hz = 2 };

constexpr SimLodTier classifySimLod(float distSq, float nearDist = 30.f, float midDist = 150.f) noexcept {
  const float nearSq = nearDist > 0.f ? nearDist * nearDist : 0.f;
  const float midSq = midDist > 0.f ? midDist * midDist : 0.f;
  if (distSq <= nearSq) return SimLodTier::Near60Hz;
  if (distSq <= midSq) return SimLodTier::Mid15Hz;
  return SimLodTier::Far2Hz;
}

constexpr bool shouldTickSimLod(SimLodTier tier, std::uint64_t frame, std::uint32_t entityIdx) noexcept {
  const std::uint64_t phase = frame + static_cast<std::uint64_t>(entityIdx);
  switch (tier) {
    case SimLodTier::Near60Hz: return true;
    case SimLodTier::Mid15Hz:  return (phase & 3ull) == 0ull;
    case SimLodTier::Far2Hz:   return (phase % 30ull) == 0ull;
  }
  return true;
}

}  // namespace tool::scene
