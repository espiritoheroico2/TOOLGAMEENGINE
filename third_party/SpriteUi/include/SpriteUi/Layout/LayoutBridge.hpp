#pragma once

#include "SpriteUi/Core/DirtyFlags.hpp"
#include "SpriteUi/Core/Handle.hpp"
#include "SpriteUi/Core/Transform2D.hpp"
#include "SpriteUi/Input/InputRouter.hpp"
#include "SpriteUi/Layout/LayoutTree.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/RenderListCache.hpp"

#include <cstdint>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ToolEngine::SpriteUi {

struct ElementVisual {
    Vec4 tintPremultipliedLinear{1.0f, 1.0f, 1.0f, 1.0f};
    float uvRect[4]{0.0f, 0.0f, 1.0f, 1.0f};
    std::uint32_t textureSlice = Rendering::WhiteTextureSlice;
    std::uint32_t materialIndex = 0;
    std::uint32_t flags = 0;
    float cornerRadius = 0.0f;
    std::int32_t layer = 0;     // camada (UILayer): camada alta fica sempre por cima
    float zOrder = 0.0f;
    bool clipOverflow = false;
    bool interactable = true;
    bool focusable = false;
    bool blocksInput = true;
};

struct SceneExtractionResult {
    std::vector<Rendering::UIRenderItem> renderItems;
    std::vector<Input::HitTarget> hitTargets;
    Rendering::ClipHierarchyResult clipHierarchy;
    std::vector<Rendering::ClipVolumeGPU> clipVolumes;
};

// Conecta DirtyFlags por no ao RenderListCache, remarcando apenas segmentos com DirtyDrawData.
inline void SyncDirtyNodesToCache(std::span<const std::pair<std::size_t, UIDirtyState>> nodeStates,
                                  Rendering::RenderListCache& cache) {
    for (const auto& [nodeIndex, dirty] : nodeStates) {
        if (dirty.Has(UIDirtyBits::DrawData) || dirty.Has(UIDirtyBits::Measure) || dirty.Has(UIDirtyBits::Arrange)) {
            cache.MarkDirty(nodeIndex);
        }
    }
}

// Generates render items, hit targets, and hierarchical clip nodes automatically from LayoutTree.
class LayoutSceneBridge {
public:
    void SetVisual(UIHandle handle, const ElementVisual& visual);
    void RemoveVisual(UIHandle handle);
    [[nodiscard]] const ElementVisual* GetVisual(UIHandle handle) const;

    [[nodiscard]] SceneExtractionResult Extract(const LayoutTree& tree) const;

private:
    std::unordered_map<std::uint64_t, ElementVisual> visuals_;
};

} // namespace ToolEngine::SpriteUi

