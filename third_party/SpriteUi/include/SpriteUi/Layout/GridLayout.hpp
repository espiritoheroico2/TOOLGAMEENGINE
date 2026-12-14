#pragma once

#include "SpriteUi/Core/Math.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ToolEngine::SpriteUi {

// 2D CSS-Grid-like track specification.
// Separate `columnGap` and `rowGap` are passed to `ComputeGridLayout` (unlike FlexItem::gap, which is uniform).
struct GridTrack {
    enum class Kind : std::uint8_t {
        Fixed,
        Fr,
        Auto,
        MinMax
    };

    Kind kind = Kind::Fr;
    float minOrFixed = 1.0f;
    float maxOrWeight = 1.0f;

    [[nodiscard]] static constexpr GridTrack Fixed(float px) noexcept {
        return {Kind::Fixed, px, px};
    }

    [[nodiscard]] static constexpr GridTrack Fr(float w = 1.0f) noexcept {
        return {Kind::Fr, 0.0f, w};
    }

    [[nodiscard]] static constexpr GridTrack Auto() noexcept {
        return {Kind::Auto, 0.0f, 0.0f};
    }

    [[nodiscard]] static constexpr GridTrack MinMax(float minPx, float maxPx) noexcept {
        return {Kind::MinMax, minPx, maxPx};
    }
};

struct GridChild {
    Rect rect{};
    Vec2 desiredSize{};
    float hitSlop = 0.0f;
};

namespace detail {

inline void ResolveGridAxis(
    std::span<const GridTrack> tracks,
    std::span<const float> maxDesired,
    float origin,
    float available,
    float gap,
    std::vector<float>& outPositions,
    std::vector<float>& outSizes)
{
    const std::size_t count = tracks.size();
    outPositions.resize(count);
    outSizes.assign(count, 0.0f);
    if (count == 0) return;

    std::vector<float> limits(count, 0.0f);
    float totalFr = 0.0f;
    float used = 0.0f;

    for (std::size_t i = 0; i < count; ++i) {
        const GridTrack& t = tracks[i];
        const float desired = IsFinite(maxDesired[i]) ? std::max(0.0f, maxDesired[i]) : 0.0f;
        switch (t.kind) {
        case GridTrack::Kind::Fixed: {
            const float px = IsFinite(t.minOrFixed) ? std::max(0.0f, t.minOrFixed) : 0.0f;
            outSizes[i] = px;
            limits[i] = px;
            used += px;
            break;
        }
        case GridTrack::Kind::Auto:
            outSizes[i] = desired;
            limits[i] = desired;
            used += desired;
            break;
        case GridTrack::Kind::MinMax: {
            const float lo = IsFinite(t.minOrFixed) ? std::max(0.0f, t.minOrFixed) : 0.0f;
            const float hi = IsFinite(t.maxOrWeight) ? std::max(lo, t.maxOrWeight) : lo;
            outSizes[i] = std::clamp(desired, lo, hi);
            limits[i] = hi;
            used += outSizes[i];
            break;
        }
        case GridTrack::Kind::Fr:
            if (IsFinite(t.maxOrWeight) && t.maxOrWeight > 0.0f) {
                totalFr += t.maxOrWeight;
            }
            break;
        }
    }

    const float totalGap = count > 1 ? gap * static_cast<float>(count - 1) : 0.0f;
    const float usable = std::max(0.0f, available - totalGap);
    float freeSpace = std::max(0.0f, usable - used);

    // Distribute remaining space to MinMax tracks up to their max before expanding Fr tracks.
    while (freeSpace > 1.0e-4f) {
        std::size_t growable = 0;
        for (std::size_t i = 0; i < count; ++i) {
            if (tracks[i].kind == GridTrack::Kind::MinMax && limits[i] - outSizes[i] > 1.0e-4f) {
                ++growable;
            }
        }
        if (growable == 0) break;

        const float share = freeSpace / static_cast<float>(growable);
        float consumed = 0.0f;
        for (std::size_t i = 0; i < count; ++i) {
            if (tracks[i].kind != GridTrack::Kind::MinMax) continue;
            const float headroom = limits[i] - outSizes[i];
            if (headroom <= 1.0e-4f) continue;
            const float add = std::min(share, headroom);
            outSizes[i] += add;
            consumed += add;
        }
        if (consumed <= 0.0f) break;
        freeSpace = std::max(0.0f, freeSpace - consumed);
    }

    if (totalFr > 0.0f && freeSpace > 0.0f) {
        const float invTotalFr = 1.0f / totalFr;
        for (std::size_t i = 0; i < count; ++i) {
            if (tracks[i].kind == GridTrack::Kind::Fr &&
                IsFinite(tracks[i].maxOrWeight) && tracks[i].maxOrWeight > 0.0f) {
                outSizes[i] = freeSpace * (tracks[i].maxOrWeight * invTotalFr);
            }
        }
    }

    float cursor = origin;
    for (std::size_t i = 0; i < count; ++i) {
        outPositions[i] = cursor;
        cursor += outSizes[i] + gap;
    }
}

} // namespace detail

inline void ComputeGridLayout(
    Rect bounds,
    std::span<const GridTrack> columns,
    std::span<const GridTrack> rows,
    float columnGap,
    float rowGap,
    std::vector<GridChild>& items)
{
    const float originX = IsFinite(bounds.position.x) ? bounds.position.x : 0.0f;
    const float originY = IsFinite(bounds.position.y) ? bounds.position.y : 0.0f;
    const float availW = IsFinite(bounds.size.x) ? std::max(0.0f, bounds.size.x) : 0.0f;
    const float availH = IsFinite(bounds.size.y) ? std::max(0.0f, bounds.size.y) : 0.0f;
    const float cGap = IsFinite(columnGap) ? std::max(0.0f, columnGap) : 0.0f;
    const float rGap = IsFinite(rowGap) ? std::max(0.0f, rowGap) : 0.0f;

    if (columns.empty() || rows.empty()) {
        for (GridChild& item : items) {
            item.rect = {{originX, originY}, {0.0f, 0.0f}};
        }
        return;
    }
    if (items.empty()) return;

    const std::size_t numCols = columns.size();
    const std::size_t numRows = rows.size();

    std::vector<float> colDesired(numCols, 0.0f);
    std::vector<float> rowDesired(numRows, 0.0f);

    for (std::size_t i = 0; i < items.size(); ++i) {
        const std::size_t col = i % numCols;
        const std::size_t row = i / numCols;
        if (row >= numRows) break;
        if (IsFinite(items[i].desiredSize.x)) {
            colDesired[col] = std::max(colDesired[col], std::max(0.0f, items[i].desiredSize.x));
        }
        if (IsFinite(items[i].desiredSize.y)) {
            rowDesired[row] = std::max(rowDesired[row], std::max(0.0f, items[i].desiredSize.y));
        }
    }

    std::vector<float> colX;
    std::vector<float> colW;
    std::vector<float> rowY;
    std::vector<float> rowH;
    detail::ResolveGridAxis(columns, colDesired, originX, availW, cGap, colX, colW);
    detail::ResolveGridAxis(rows, rowDesired, originY, availH, rGap, rowY, rowH);

    for (std::size_t i = 0; i < items.size(); ++i) {
        const std::size_t col = i % numCols;
        const std::size_t row = i / numCols;
        if (row >= numRows) {
            items[i].rect = {{originX, originY}, {0.0f, 0.0f}};
            continue;
        }
        items[i].rect = {{colX[col], rowY[row]}, {colW[col], rowH[row]}};
    }
}

} // namespace ToolEngine::SpriteUi
