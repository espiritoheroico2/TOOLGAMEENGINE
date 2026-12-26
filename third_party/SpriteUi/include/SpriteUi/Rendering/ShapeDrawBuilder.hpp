#pragma once

// Conversor agnostico de ShapeList para DrawList (UIRenderItem), lotes de triangulos genericos
// (ShapeTriBatch) e comandos de texto/imagem, aplicando `fontScale` nos textos. Zero dependencias de SDL3.

#include "SpriteUi/Core/Handle.hpp"
#include "SpriteUi/Core/Math.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/ShapeList.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace ToolEngine::SpriteUi::Rendering {

struct ShapeTriVertex {
    Vec2 position{};
    ShapeColor color = 0;
};

struct ShapeTriBatch {
    std::vector<ShapeTriVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::uint32_t clipIndex = NoClipIndex;
    float zOrder = 0.0f;
    std::uint64_t paintOrder = 0;
};

struct ShapeTextCommand {
    Vec2 position{};
    std::string text;
    float scaledFontSize = 14.0f;
    ShapeColor color = 0;
    bool centered = false;
    bool middle = false;
    float maxWidth = 0.0f;
    float wrap = 0.0f;
    float alignX = 0.0f;
    float alignY = 0.0f;
    std::uint32_t clipIndex = NoClipIndex;
    std::uint64_t paintOrder = 0;
};

struct ShapeImageCommand {
    Rect bounds{};
    std::string path;
    ShapeColor tint = 0xFFFFFFFFu;
    bool fit = false;
    std::uint32_t clipIndex = NoClipIndex;
    std::uint64_t paintOrder = 0;
};

struct ShapeBuildOptions {
    UIHandle owner{};
    float fontScale = 1.0f;
    float zOrder = 0.0f;
    std::uint64_t startPaintOrder = 0;
    Rect rootClip{{0.0f, 0.0f}, {16384.0f, 16384.0f}};
};

struct ShapeBuildOutput {
    std::vector<UIRenderItem> items;
    std::vector<ClipRectGPU> clipRects;
    std::vector<ShapeTriBatch> triBatches;
    std::vector<ShapeTextCommand> textCommands;
    std::vector<ShapeImageCommand> imageCommands;
    std::uint64_t nextPaintOrder = 0;

    void Clear() noexcept {
        items.clear();
        clipRects.clear();
        triBatches.clear();
        textCommands.clear();
        imageCommands.clear();
        nextPaintOrder = 0;
    }
};

// Converte `list` em itens de render, lotes de triangulos e comandos de texto/imagem preservando a ordem.
void BuildShapeDrawOutput(const ShapeList& list, const ShapeBuildOptions& options, ShapeBuildOutput& out);

} // namespace ToolEngine::SpriteUi::Rendering
