#pragma once
// Virtual Shadow Atlas tile allocator (2048x2048 default) for local shadow-casting lights.
// Supports >4 simultaneous local lights with distance/priority tile sizing and zero-fragmentation
// power-of-two buddy placement on a virtual tile grid.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace LightPrism {

constexpr uint32_t kDefaultShadowAtlasSize = 2048u;
constexpr uint32_t kMinShadowTileSize = 128u;

struct ShadowLightRequest {
    uint32_t lightId = 0;
    float distance = 0.0f;      // distance from camera (meters)
    float priority = 1.0f;      // relative importance (> 0)
    uint32_t maxTileSize = 0;   // 0 = automatic (up to atlasSize / 2)
};

struct ShadowAtlasTile {
    uint32_t lightId = 0;
    uint32_t x = 0;             // pixel X in [0, atlasSize)
    uint32_t y = 0;             // pixel Y in [0, atlasSize)
    uint32_t size = 0;          // tile width == height (power of two)
    float u0 = 0.0f;            // normalized atlas UV origin X
    float v0 = 0.0f;            // normalized atlas UV origin Y
    float uScale = 0.0f;        // normalized atlas UV width
    float vScale = 0.0f;        // normalized atlas UV height
    bool valid = false;
};

class ShadowAtlas {
public:
    explicit ShadowAtlas(uint32_t atlasSize = kDefaultShadowAtlasSize,
                         uint32_t minTileSize = kMinShadowTileSize)
        : atlasSize_(FloorPow2(atlasSize < 256u ? 256u : atlasSize))
        , minTileSize_(FloorPow2(minTileSize < 32u ? 32u : minTileSize)) {
        if (minTileSize_ > atlasSize_) minTileSize_ = atlasSize_;
        cellsPerAxis_ = atlasSize_ / minTileSize_;
        occupied_.assign(size_t(cellsPerAxis_) * cellsPerAxis_, 0u);
    }

    uint32_t AtlasSize() const { return atlasSize_; }
    uint32_t MinTileSize() const { return minTileSize_; }
    uint32_t DroppedCount() const { return droppedCount_; }
    const std::vector<ShadowAtlasTile>& Tiles() const { return tiles_; }

    float Utilization() const {
        const uint64_t total = uint64_t(atlasSize_) * atlasSize_;
        return total > 0 ? float(double(usedArea_) / double(total)) : 0.0f;
    }

    const ShadowAtlasTile* FindTile(uint32_t lightId) const {
        for (const ShadowAtlasTile& t : tiles_) {
            if (t.valid && t.lightId == lightId) return &t;
        }
        return nullptr;
    }

    void Reset() {
        tiles_.clear();
        std::fill(occupied_.begin(), occupied_.end(), uint8_t(0));
        droppedCount_ = 0;
        usedArea_ = 0;
    }

    uint32_t DesiredTileSize(const ShadowLightRequest& req) const {
        const float dist = (std::isfinite(req.distance) && req.distance > 0.0f) ? req.distance : 0.0f;
        const float prio = (std::isfinite(req.priority) && req.priority > 0.01f) ? req.priority : 0.01f;
        const float effDist = dist / prio;

        uint32_t maxAllowed = atlasSize_ / 2u;
        if (maxAllowed < minTileSize_) maxAllowed = minTileSize_;
        if (req.maxTileSize > 0u) {
            const uint32_t reqCap = FloorPow2(req.maxTileSize);
            if (reqCap < maxAllowed) maxAllowed = reqCap;
        }
        if (maxAllowed < minTileSize_) maxAllowed = minTileSize_;

        uint32_t desired = minTileSize_;
        if (effDist <= 4.0f) desired = 1024u;
        else if (effDist <= 12.0f) desired = 512u;
        else if (effDist <= 28.0f) desired = 256u;
        else desired = 128u;

        if (desired > maxAllowed) desired = maxAllowed;
        if (desired < minTileSize_) desired = minTileSize_;
        return desired;
    }

    void AllocateFrame(const std::vector<ShadowLightRequest>& requests) {
        Reset();
        if (requests.empty()) return;

        struct Candidate {
            uint32_t lightId = 0;
            float score = 0.0f;
            uint32_t tileSize = 0;
        };

        std::vector<Candidate> candidates;
        candidates.reserve(requests.size());
        uint64_t totalArea = 0;
        const uint64_t atlasArea = uint64_t(atlasSize_) * atlasSize_;

        for (const ShadowLightRequest& req : requests) {
            const float dist = (std::isfinite(req.distance) && req.distance > 0.0f) ? req.distance : 0.0f;
            const float prio = (std::isfinite(req.priority) && req.priority > 0.0f) ? req.priority : 0.0f;
            const float score = prio / (1.0f + dist);
            const uint32_t sz = DesiredTileSize(req);
            candidates.push_back({req.lightId, score, sz});
            totalArea += uint64_t(sz) * sz;
        }

        // Rank highest-priority lights first so budget scaling demotes low-priority lights first.
        std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
            if (a.score != b.score) return a.score > b.score;
            return a.lightId < b.lightId;
        });

        // Fit total requested area inside the atlas by stepping down lowest-priority tiles first.
        while (totalArea > atlasArea && !candidates.empty()) {
            bool shrunk = false;
            for (size_t idx = candidates.size(); idx-- > 0;) {
                if (candidates[idx].tileSize > minTileSize_) {
                    const uint64_t oldArea = uint64_t(candidates[idx].tileSize) * candidates[idx].tileSize;
                    candidates[idx].tileSize >>= 1u;
                    const uint64_t newArea = uint64_t(candidates[idx].tileSize) * candidates[idx].tileSize;
                    totalArea -= (oldArea - newArea);
                    shrunk = true;
                    break;
                }
            }
            if (!shrunk) {
                const uint64_t lastArea = uint64_t(candidates.back().tileSize) * candidates.back().tileSize;
                totalArea -= lastArea;
                candidates.pop_back();
                ++droppedCount_;
            }
        }

        // Largest-first buddy placement guarantees zero fragmentation across power-of-two tiles.
        std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
            if (a.tileSize != b.tileSize) return a.tileSize > b.tileSize;
            if (a.score != b.score) return a.score > b.score;
            return a.lightId < b.lightId;
        });

        const float invAtlas = 1.0f / float(atlasSize_);
        for (const Candidate& c : candidates) {
            uint32_t sz = c.tileSize;
            bool placed = false;
            while (sz >= minTileSize_ && !placed) {
                const uint32_t cells = sz / minTileSize_;
                uint32_t cx = 0, cy = 0;
                if (FindFreeAlignedBlock(cells, cx, cy)) {
                    MarkBlock(cx, cy, cells);
                    ShadowAtlasTile tile;
                    tile.lightId = c.lightId;
                    tile.x = cx * minTileSize_;
                    tile.y = cy * minTileSize_;
                    tile.size = sz;
                    tile.u0 = float(tile.x) * invAtlas;
                    tile.v0 = float(tile.y) * invAtlas;
                    tile.uScale = float(sz) * invAtlas;
                    tile.vScale = float(sz) * invAtlas;
                    tile.valid = true;
                    tiles_.push_back(tile);
                    usedArea_ += uint64_t(sz) * sz;
                    placed = true;
                } else {
                    sz >>= 1u;
                }
            }
            if (!placed) ++droppedCount_;
        }
    }

private:
    static uint32_t FloorPow2(uint32_t v) {
        uint32_t p = 1u;
        while ((p << 1u) != 0u && (p << 1u) <= v) p <<= 1u;
        return p;
    }

    bool IsBlockFree(uint32_t cx, uint32_t cy, uint32_t cells) const {
        for (uint32_t y = cy; y < cy + cells; ++y) {
            const size_t row = size_t(y) * cellsPerAxis_;
            for (uint32_t x = cx; x < cx + cells; ++x) {
                if (occupied_[row + x] != 0u) return false;
            }
        }
        return true;
    }

    bool FindFreeAlignedBlock(uint32_t cells, uint32_t& outX, uint32_t& outY) const {
        for (uint32_t cy = 0; cy + cells <= cellsPerAxis_; cy += cells) {
            for (uint32_t cx = 0; cx + cells <= cellsPerAxis_; cx += cells) {
                if (IsBlockFree(cx, cy, cells)) {
                    outX = cx;
                    outY = cy;
                    return true;
                }
            }
        }
        return false;
    }

    void MarkBlock(uint32_t cx, uint32_t cy, uint32_t cells) {
        for (uint32_t y = cy; y < cy + cells; ++y) {
            const size_t row = size_t(y) * cellsPerAxis_;
            for (uint32_t x = cx; x < cx + cells; ++x) {
                occupied_[row + x] = 1u;
            }
        }
    }

    uint32_t atlasSize_ = kDefaultShadowAtlasSize;
    uint32_t minTileSize_ = kMinShadowTileSize;
    uint32_t cellsPerAxis_ = 16u;
    uint32_t droppedCount_ = 0;
    uint64_t usedArea_ = 0;
    std::vector<uint8_t> occupied_;
    std::vector<ShadowAtlasTile> tiles_;
};

} // namespace LightPrism
