// ToolEngine - Adapter fino do LightPrism::ShadowAtlas (A5, opt-in atras de useShadowAtlas = false).
#pragma once
#include "LightPrism/Shadow/ShadowAtlas.hpp"
#include "tool/core/types.hpp"
#include "tool/math/math.hpp"

#include <cmath>
#include <vector>

namespace tool::render {

struct ShadowAtlasRect {
  u32 lightId = 0;
  f32 u0 = 0.f, v0 = 0.f, uScale = 0.f, vScale = 0.f;
  u32 size = 0;
  bool valid = false;
};

struct ShadowAtlasInput {
  u32 lightId = 0;
  Vec3 position{};
  f32 priority = 1.f;
  u32 maxTileSize = 0;
};

class ShadowAtlasAdapter {
public:
  explicit ShadowAtlasAdapter(u32 atlasSize = LightPrism::kDefaultShadowAtlasSize,
                              u32 minTileSize = LightPrism::kMinShadowTileSize)
      : atlas_(atlasSize, minTileSize) {}

  bool allocate(bool enabled, const Vec3& camPos, const std::vector<ShadowAtlasInput>& lights,
                std::vector<ShadowAtlasRect>& outRects) {
    outRects.clear();
    if (!enabled || lights.empty()) return false;
    reqs_.clear();
    reqs_.reserve(lights.size());
    for (const ShadowAtlasInput& l : lights) {
      const Vec3 d = l.position - camPos;
      const f32 dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
      reqs_.push_back({l.lightId, dist, l.priority, l.maxTileSize});
    }
    atlas_.AllocateFrame(reqs_);
    outRects.reserve(atlas_.Tiles().size());
    for (const LightPrism::ShadowAtlasTile& t : atlas_.Tiles()) {
      if (t.valid) outRects.push_back({t.lightId, t.u0, t.v0, t.uScale, t.vScale, t.size, true});
    }
    return !outRects.empty();
  }

  u32 droppedCount() const noexcept { return atlas_.DroppedCount(); }
  f32 utilization() const noexcept { return atlas_.Utilization(); }

private:
  LightPrism::ShadowAtlas atlas_;
  std::vector<LightPrism::ShadowLightRequest> reqs_;
};

} // namespace tool::render
