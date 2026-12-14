#pragma once

#include "SpriteUi/Rendering/UIPrimitiveGPU.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <span>
#include <vector>

namespace ToolEngine::SpriteUi::Rendering {

struct DirtyByteRange {
    std::size_t elementOffset = 0;
    std::size_t elementCount = 0;
    std::size_t byteOffset = 0;
    std::size_t byteSize = 0;
};

// Diffs UIPrimitiveGPU spans frame-to-frame against a capacity-retaining CPU mirror
// so static frames emit zero dirty ranges and partial edits coalesce into contiguous uploads.
class RetainedPrimitiveTracker {
public:
    const std::vector<DirtyByteRange>& Update(std::span<const UIPrimitiveGPU> current) {
        dirtyRanges_.clear();
        totalDirtyBytes_ = 0;

        const std::size_t oldCount = mirror_.size();
        const std::size_t newCount = current.size();
        const std::size_t overlap = std::min(oldCount, newCount);

        std::size_t runStart = 0;
        bool inRun = false;

        for (std::size_t i = 0; i < overlap; ++i) {
            if (std::memcmp(&mirror_[i], &current[i], sizeof(UIPrimitiveGPU)) != 0) {
                mirror_[i] = current[i];
                if (!inRun) {
                    runStart = i;
                    inRun = true;
                }
            } else if (inRun) {
                PushRange(runStart, i - runStart);
                inRun = false;
            }
        }

        if (newCount > oldCount) {
            if (!inRun) {
                runStart = oldCount;
                inRun = true;
            }
            mirror_.insert(mirror_.end(),
                           current.begin() + static_cast<std::ptrdiff_t>(oldCount),
                           current.end());
            PushRange(runStart, newCount - runStart);
        } else {
            if (inRun) {
                PushRange(runStart, overlap - runStart);
            }
            mirror_.resize(newCount);
        }

        return dirtyRanges_;
    }

    [[nodiscard]] const std::vector<DirtyByteRange>& DirtyRanges() const noexcept { return dirtyRanges_; }
    [[nodiscard]] std::size_t TotalDirtyBytes() const noexcept { return totalDirtyBytes_; }
    [[nodiscard]] std::size_t TotalResidentBytes() const noexcept {
        return mirror_.size() * sizeof(UIPrimitiveGPU);
    }
    [[nodiscard]] std::size_t ResidentCount() const noexcept { return mirror_.size(); }
    [[nodiscard]] std::span<const UIPrimitiveGPU> Mirror() const noexcept { return mirror_; }

    void Reserve(std::size_t elementCapacity) {
        mirror_.reserve(elementCapacity);
    }

    void Reset() noexcept {
        mirror_.clear();
        dirtyRanges_.clear();
        totalDirtyBytes_ = 0;
    }

private:
    void PushRange(std::size_t elementOffset, std::size_t elementCount) {
        if (elementCount == 0) return;
        const std::size_t byteOffset = elementOffset * sizeof(UIPrimitiveGPU);
        const std::size_t byteSize = elementCount * sizeof(UIPrimitiveGPU);
        dirtyRanges_.push_back(DirtyByteRange{elementOffset, elementCount, byteOffset, byteSize});
        totalDirtyBytes_ += byteSize;
    }

    std::vector<UIPrimitiveGPU> mirror_;
    std::vector<DirtyByteRange> dirtyRanges_;
    std::size_t totalDirtyBytes_ = 0;
};

} // namespace ToolEngine::SpriteUi::Rendering
