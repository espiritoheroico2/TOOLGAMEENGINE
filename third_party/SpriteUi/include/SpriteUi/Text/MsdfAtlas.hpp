#pragma once

#include "SpriteUi/Core/Handle.hpp"
#include "SpriteUi/Core/Math.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/RenderFlags.hpp"

#include <algorithm>
#include <cstdint>

namespace ToolEngine::SpriteUi::Text {

struct MsdfAtlasDesc {
    std::uint32_t textureSlice = 0;
    float atlasWidth = 512.0f;
    float atlasHeight = 512.0f;
    float pxRange = 4.0f;
    float baseEmSize = 32.0f;
};

struct MsdfGlyphMetrics {
    float advancePx = 0.0f;
    float planeMinX = 0.0f, planeMinY = 0.0f, planeMaxX = 0.0f, planeMaxY = 0.0f;
    float uvRect[4]{0.0f, 0.0f, 0.0f, 0.0f};
};

[[nodiscard]] inline float ComputeScreenPxRange(
    const MsdfAtlasDesc& atlas,
    float fontSizePx,
    float dpiScale = 1.0f) noexcept
{
    if (!IsFinite(atlas.pxRange) || !IsFinite(atlas.baseEmSize) ||
        !IsFinite(fontSizePx) || !IsFinite(dpiScale) ||
        atlas.pxRange <= 0.0f || atlas.baseEmSize <= 0.0f ||
        fontSizePx <= 0.0f || dpiScale <= 0.0f) {
        return 1.0f;
    }
    return std::max(atlas.pxRange * (fontSizePx * dpiScale) / atlas.baseEmSize, 1.0f);
}

// Mirrors the light optical weight boost for small font sizes (< ~11 px) in spriteui_uber.hlsl.
[[nodiscard]] inline float ComputeOpticalWeightBias(float screenPxRange) noexcept {
    if (!IsFinite(screenPxRange) || screenPxRange >= 2.2f) return 0.0f;
    return 0.06f * Clamp01((2.2f - screenPxRange) / 1.2f);
}

[[nodiscard]] inline Rendering::UIRenderItem MakeMsdfGlyphItem(
    UIHandle owner,
    Vec2 origin,
    const MsdfGlyphMetrics& glyph,
    float scale,
    const MsdfAtlasDesc& atlas,
    Vec4 tintPremulLinear,
    std::uint32_t clipIndex = Rendering::NoClipIndex,
    float zOrder = 0.0f,
    std::uint64_t paintOrder = 0) noexcept
{
    Rendering::UIRenderItem item{};
    item.handle = owner;
    item.tintPremultipliedLinear = tintPremulLinear;
    item.textureSlice = atlas.textureSlice;
    item.clipIndex = clipIndex;
    item.zOrder = zOrder;
    item.paintOrder = paintOrder;
    item.flags = Rendering::FlagMsdfText;

    const bool validGeom = IsFinite(origin) && IsFinite(scale) && scale > 0.0f &&
                           IsFinite(glyph.planeMinX) && IsFinite(glyph.planeMinY) &&
                           IsFinite(glyph.planeMaxX) && IsFinite(glyph.planeMaxY) &&
                           IsFinite(glyph.uvRect[0]) && IsFinite(glyph.uvRect[1]) &&
                           IsFinite(glyph.uvRect[2]) && IsFinite(glyph.uvRect[3]);
    if (!validGeom) {
        item.visible = false;
        item.layout.visible = false;
        return item;
    }

    const float w = (glyph.planeMaxX - glyph.planeMinX) * scale;
    const float h = (glyph.planeMaxY - glyph.planeMinY) * scale;
    if (w <= 0.0f || h <= 0.0f) {
        item.visible = false;
        item.layout.visible = false;
        return item;
    }

    item.layout.resolvedPosition = {
        origin.x + glyph.planeMinX * scale,
        origin.y + glyph.planeMinY * scale
    };
    item.layout.resolvedSize = {w, h};
    item.layout.visible = true;
    item.layout.dirty = false;
    for (int i = 0; i < 4; ++i) {
        item.uvRect[i] = glyph.uvRect[i];
    }
    item.visible = true;
    return item;
}

} // namespace ToolEngine::SpriteUi::Text
