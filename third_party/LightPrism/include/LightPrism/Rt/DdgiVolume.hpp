#pragma once
// GPU DDGI 2.0 (LP-GI 2.0): volume state, toroidal scrolling, dispatch scheduling,
// and bit-exact HLSL constant buffer & octahedral/atlas reference math.
#include <algorithm>
#include <cstdint>
#include <deque>
#include <vector>

#include "LightPrism/Math.hpp"

namespace LightPrism::Rt {

inline constexpr uint32_t kDdgiIrrInterior  = 8u;
inline constexpr uint32_t kDdgiIrrBorder    = 1u;
inline constexpr uint32_t kDdgiIrrTile      = kDdgiIrrInterior + 2u * kDdgiIrrBorder; // 10

inline constexpr uint32_t kDdgiDistInterior = 16u;
inline constexpr uint32_t kDdgiDistBorder   = 1u;
inline constexpr uint32_t kDdgiDistTile     = kDdgiDistInterior + 2u * kDdgiDistBorder; // 18

inline constexpr uint32_t kDdgiFlagValid     = 1u;
inline constexpr uint32_t kDdgiFlagDead      = 2u;
inline constexpr uint32_t kDdgiFlagRelocated = 4u;

struct DdgiOctCoord {
    float u = 0.0f;
    float v = 0.0f;
};

struct DdgiTexelCoord {
    int x = 0;
    int y = 0;
};

struct DdgiVolumeDesc {
    uint32_t nx = 16u;
    uint32_t ny = 8u;
    uint32_t nz = 16u;
    float spacing = 1.5f;
    uint32_t raysPerProbe = 64u;
    float hysteresis = 0.97f;
    float normalBias = 0.25f;
    float viewBias = 0.8f;
    float visSharpness = 50.0f;
    float maxDistance = 0.0f; // 0 -> default 2.5f * spacing
    float multiBounce = 0.85f;
    bool classify = true;
    bool relocate = true;
    float irradianceGamma = 5.0f;

    uint32_t Count() const noexcept { return nx * ny * nz; }
    float EffectiveMaxDistance() const noexcept { return maxDistance > 0.0f ? maxDistance : 2.5f * spacing; }
};

// Matches HLSL cbuffer DdgiCB (12 x float4 = 192 bytes) bit-for-bit.
struct alignas(16) DdgiConstants {
    float    origin[3] = {0.0f, 0.0f, 0.0f}; float spacing = 1.5f;
    uint32_t dim[3] = {16u, 8u, 16u};        uint32_t raysPerProbe = 64u;
    int32_t  scroll[3] = {0, 0, 0};          float maxDistance = 3.75f;
    float    normalBias = 0.25f; float viewBias = 0.8f; float hysteresis = 0.97f; float visSharpness = 50.0f;
    uint32_t frame = 0u; uint32_t probeOffset = 0u; uint32_t probeCount = 0u; uint32_t flags = 0u;
    float    sunToLight[3] = {0.0f, 1.0f, 0.0f}; float hasSun = 0.0f;
    float    sunIrradiance[3] = {0.0f, 0.0f, 0.0f}; float multiBounce = 0.85f;
    float    skyZenith[3] = {0.0f, 0.0f, 0.0f};  uint32_t numPointLights = 0u;
    float    skyHorizon[3] = {0.0f, 0.0f, 0.0f}; uint32_t numSpotLights = 0u;
    float    skyGround[3] = {0.0f, 0.0f, 0.0f};  uint32_t tlasNodeCount = 0u;
    float    irrAtlasInvSize[2] = {0.0f, 0.0f};  float distAtlasInvSize[2] = {0.0f, 0.0f};
    float    irradianceGamma = 5.0f; float pad0 = 0.0f; float pad1 = 0.0f; uint32_t totalProbes = 0u;
};
static_assert(sizeof(DdgiConstants) == 192, "DdgiConstants must match HLSL cbuffer DdgiCB (192 bytes)");

// Reference math helpers (shared with CPU tests and HLSL parity).
uint32_t DdgiPackCoord(uint32_t gx, uint32_t gy, uint32_t gz) noexcept;
void     DdgiUnpackCoord(uint32_t packed, uint32_t& gx, uint32_t& gy, uint32_t& gz) noexcept;
DdgiOctCoord   DdgiOctEncode(Vec3 n) noexcept;
Vec3           DdgiOctDecode(float u, float v) noexcept;
DdgiTexelCoord DdgiBorderSourceTexel(int localX, int localY, int interiorSize) noexcept;

class DdgiVolumeState {
public:
    void Init(const DdgiVolumeDesc& d, const Vec3& focusPos);
    void Recenter(const Vec3& focusPos);
    uint32_t BuildDispatchList(uint32_t budget,
                               std::vector<uint32_t>& outPackedCoords,
                               std::vector<uint32_t>& outToroidalIndices);

    void AtlasSizeIrr(uint32_t& w, uint32_t& h) const noexcept;
    void AtlasSizeDist(uint32_t& w, uint32_t& h) const noexcept;
    uint32_t ToroidalIndex(int gx, int gy, int gz) const noexcept;

    DdgiConstants BuildConstants(uint32_t probeOffset = 0u, uint32_t probeCount = 0u) const noexcept;
    void AdvanceFrame() noexcept { ++frame_; }

    const DdgiVolumeDesc& Desc() const noexcept { return desc_; }
    uint32_t Count() const noexcept { return desc_.Count(); }
    Vec3 Origin() const noexcept { return origin_; }
    const int32_t* Scroll() const noexcept { return scroll_; }
    uint32_t Cursor() const noexcept { return cursor_; }
    uint32_t Frame() const noexcept { return frame_; }
    uint32_t DirtyCount() const noexcept { return static_cast<uint32_t>(dirtyQueue_.size()); }
    bool FullResetPending() const noexcept { return fullResetPending_; }
    void ClearFullResetPending() noexcept { fullResetPending_ = false; }
    const std::vector<uint32_t>& RecycledSlots() const noexcept { return recycledSlots_; }
    void ClearRecycledSlots() noexcept {
        recycledSlots_.clear();
        std::fill(recycledSet_.begin(), recycledSet_.end(), 0u);
    }
    Vec3 ProbePosition(uint32_t gx, uint32_t gy, uint32_t gz) const noexcept {
        return origin_ + Vec3{static_cast<float>(gx), static_cast<float>(gy), static_cast<float>(gz)} * desc_.spacing;
    }

    static DdgiOctCoord   OctEncode(Vec3 n) noexcept { return DdgiOctEncode(n); }
    static Vec3           OctDecode(float u, float v) noexcept { return DdgiOctDecode(u, v); }
    static DdgiTexelCoord BorderSourceTexel(int localX, int localY, int interiorSize) noexcept {
        return DdgiBorderSourceTexel(localX, localY, interiorSize);
    }
    static uint32_t PackCoord(uint32_t gx, uint32_t gy, uint32_t gz) noexcept {
        return DdgiPackCoord(gx, gy, gz);
    }

private:
    void EnqueueSliceRange(int dx, int dy, int dz);

    DdgiVolumeDesc desc_{};
    Vec3 origin_{0.0f, 0.0f, 0.0f};
    int32_t originCell_[3] = {0, 0, 0};
    int32_t scroll_[3] = {0, 0, 0};
    uint32_t cursor_ = 0u;
    uint32_t frame_ = 0u;
    std::deque<uint32_t> dirtyQueue_;
    std::vector<uint8_t> dirtySet_;
    std::vector<uint32_t> recycledSlots_;
    std::vector<uint8_t> recycledSet_;
    bool fullResetPending_ = false;
};

} // namespace LightPrism::Rt
