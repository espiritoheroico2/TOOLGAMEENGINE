#pragma once

#include "SpriteUi/Core/Handle.hpp"
#include "SpriteUi/Core/Transform2D.hpp"
#include "SpriteUi/Rendering/SpriteInstanceGPU.hpp"
#include "SpriteUi/Rendering/UIPrimitiveGPU.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace ToolEngine::SpriteUi::Rendering {

inline constexpr std::uint32_t WhiteTextureSlice = 0;

struct UIRenderItem {
    UIHandle handle{};
    UILayoutRect layout{};
    UIRectTransform transform{};

    float uvRect[4]{0.0f, 0.0f, 1.0f, 1.0f};
    Vec4 tintPremultipliedLinear{1.0f, 1.0f, 1.0f, 1.0f};
    // Scalar opacity; extraction clamps finite values to [0, 1].
    float opacity = 1.0f;

    std::uint32_t textureSlice = WhiteTextureSlice;
    std::uint32_t materialIndex = 0;
    std::uint32_t clipIndex = NoClipIndex;
    std::uint32_t flags = 0;

    // Corner radius in logical pixels, used when flags has FlagRoundedPanel. Packed into the
    // reserved slot SpriteInstanceGPU::transformRow1[3]. Negative values are treated as 0.
    float cornerRadius = 0.0f;
    // Per-corner radii (TL, TR, BR, BL) + border/gradient for the Uber-SDF pipeline.
    float cornerRadii[4]{0.0f, 0.0f, 0.0f, 0.0f};
    float borderWidth = 0.0f;
    Vec4 borderColor{0.0f, 0.0f, 0.0f, 0.0f};
    Vec4 fillColor1{0.0f, 0.0f, 0.0f, 0.0f};

    std::int32_t layer = 0;
    float zOrder = 0.0f;
    std::uint64_t paintOrder = 0;
    bool visible = true;
};

struct ClipRectGPU {
    float minX = 0.0f;
    float minY = 0.0f;
    float maxX = 0.0f;
    float maxY = 0.0f;
};

struct ClipNode {
    ClipRectGPU rect{};
    std::uint32_t parentIndex = NoClipIndex;
    bool enabled = true;
};

struct ClipHierarchyResult {
    std::vector<ClipRectGPU> effectiveRects;
    std::vector<std::uint32_t> nodeClipIndices;
    bool valid = true;
};

// Nodes must be supplied in parent-before-child order. Each enabled node
// intersects its own rectangle with its parent's effective clip.
[[nodiscard]] ClipHierarchyResult BuildClipHierarchy(std::span<const ClipNode> nodes);

struct DrawBatch {
    std::uint32_t firstInstance = 0;
    std::uint32_t instanceCount = 0;
    std::uint32_t textureSlice = WhiteTextureSlice;
    std::uint32_t materialIndex = 0;
    std::uint32_t clipIndex = NoClipIndex;
    std::uint32_t flags = 0;
};

struct FramePacket {
    std::uint64_t frameId = 0;
    std::vector<SpriteInstanceGPU> instances;
    std::vector<DrawBatch> batches;
    std::vector<ClipRectGPU> clipRects;
    std::vector<UIPrimitiveGPU> uberPrimitives;
    // clipVolumes[0] e o neutro; clipVolumes[i + 1] corresponde a clipRects[i].
    std::vector<ClipVolumeGPU> clipVolumes;
};

struct ExtractionStats {
    std::uint32_t submittedItems = 0;
    std::uint32_t skippedInvisible = 0;
    std::uint32_t skippedInvalid = 0;
    std::uint32_t batchCount = 0;
};

// Caller-owned temporary storage for BuildInto. Keeping this alongside a reusable
// FramePacket avoids allocating the ordering list on every frame.
struct RenderExtractionScratch {
    std::vector<const UIRenderItem*> ordered;
};

enum class ExtractionTarget : std::uint8_t {
    LegacyInstances,
    UberPrimitives,
    Both,
};

[[nodiscard]] bool IsFramePacketValid(const FramePacket& packet) noexcept;

class RenderExtractor {
public:
    // Writes into packet, retaining capacities between frames. scratch must not
    // be shared by concurrent calls.
    void BuildInto(
        FramePacket& packet,
        std::uint64_t frameId,
        const std::vector<UIRenderItem>& items,
        ExtractionStats* stats = nullptr,
        std::span<const ClipRectGPU> clipRects = {},
        RenderExtractionScratch* scratch = nullptr,
        ExtractionTarget target = ExtractionTarget::Both) const;

    // Mesma coisa para um trecho de itens (sem copiar para um vetor). Os itens devem viver ate o fim da chamada.
    void BuildInto(
        FramePacket& packet,
        std::uint64_t frameId,
        std::span<const UIRenderItem> items,
        ExtractionStats* stats = nullptr,
        std::span<const ClipRectGPU> clipRects = {},
        RenderExtractionScratch* scratch = nullptr,
        ExtractionTarget target = ExtractionTarget::Both) const;

    [[nodiscard]] FramePacket Build(
        std::uint64_t frameId,
        const std::vector<UIRenderItem>& items,
        ExtractionStats* stats = nullptr,
        std::span<const ClipRectGPU> clipRects = {},
        ExtractionTarget target = ExtractionTarget::Both) const;
};

} // namespace ToolEngine::SpriteUi::Rendering
