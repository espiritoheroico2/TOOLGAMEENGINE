#pragma once

// Lista imediata de formas (ShapeList) agnostica de plataforma: linha, retangulo arredondado,
// painel, circulo, anel, triangulo, texto, imagem e pilha de recorte (PushClip/PopClip).
// Cores em RGBA8 empacotado (byte baixo = vermelho).

#include "SpriteUi/Core/Math.hpp"
#include "SpriteUi/Core/ThemePalette.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ToolEngine::SpriteUi::Rendering {

using ShapeColor = std::uint32_t;

[[nodiscard]] constexpr ShapeColor PackRgba(
    std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255) noexcept {
    return static_cast<ShapeColor>(r) |
           (static_cast<ShapeColor>(g) << 8) |
           (static_cast<ShapeColor>(b) << 16) |
           (static_cast<ShapeColor>(a) << 24);
}

[[nodiscard]] inline ShapeColor PackRgbaF(float r, float g, float b, float a = 1.0f) noexcept {
    auto quantize = [](float v) noexcept -> std::uint8_t {
        const float safe = IsFinite(v) ? std::clamp(v, 0.0f, 1.0f) : 0.0f;
        return static_cast<std::uint8_t>(safe * 255.0f + 0.5f);
    };
    return PackRgba(quantize(r), quantize(g), quantize(b), quantize(a));
}

[[nodiscard]] inline Vec4 UnpackRgbaToLinearPremultiplied(ShapeColor c) noexcept {
    const float r = static_cast<float>(c & 0xFFu) / 255.0f;
    const float g = static_cast<float>((c >> 8) & 0xFFu) / 255.0f;
    const float b = static_cast<float>((c >> 16) & 0xFFu) / 255.0f;
    const float a = static_cast<float>((c >> 24) & 0xFFu) / 255.0f;
    return SrgbStraightToLinearPremultiplied({r, g, b, a});
}

// Encaixa `imageSize` dentro de `bounds` preservando a proporcao (letterbox centrado).
[[nodiscard]] inline Rect FitAspectRect(Rect bounds, Vec2 imageSize) noexcept {
    if (!IsFinite(bounds.position) || !IsFinite(bounds.size) || !IsFinite(imageSize) ||
        bounds.size.x <= 0.0f || bounds.size.y <= 0.0f ||
        imageSize.x <= 0.0f || imageSize.y <= 0.0f) {
        return bounds;
    }
    const float s = std::min(bounds.size.x / imageSize.x, bounds.size.y / imageSize.y);
    const float w = imageSize.x * s;
    const float h = imageSize.y * s;
    return {{bounds.position.x + (bounds.size.x - w) * 0.5f,
             bounds.position.y + (bounds.size.y - h) * 0.5f},
            {w, h}};
}

enum class ShapeKind : std::uint8_t {
    Line,
    RoundRect,
    RoundRectTop,
    CircleFilled,
    Ring,
    Triangle,
    Text,
    Panel,
    Image,
    PushClip,
    PopClip
};

struct Shape {
    ShapeKind kind = ShapeKind::Line;
    Vec2 a{};
    Vec2 b{};
    Vec2 c{};
    float r = 0.0f;
    float thickness = 1.0f;
    float radius = 0.0f;
    float size = 14.0f;
    bool centered = false;
    ShapeColor color = 0;
    std::string text;
    ShapeColor edge = 0;
    bool middle = false;
    float wrap = 0.0f;
    float alignX = 0.0f;
    float alignY = 0.0f;
    bool fit = false;
};

class ShapeList {
public:
    void Line(Vec2 a, Vec2 b, float thickness, ShapeColor col) {
        shapes_.push_back(Shape{ShapeKind::Line, a, b, {}, 0.0f, thickness, 0.0f, 0.0f, false, col, {}});
    }
    void RectFilled(Vec2 a, Vec2 b, ShapeColor col, float radius = 0.0f) {
        shapes_.push_back(Shape{ShapeKind::RoundRect, a, b, {}, 0.0f, 0.0f, radius, 0.0f, false, col, {}});
    }
    void RectFilledTop(Vec2 a, Vec2 b, ShapeColor col, float radius = 0.0f) {
        shapes_.push_back(Shape{ShapeKind::RoundRectTop, a, b, {}, 0.0f, 0.0f, radius, 0.0f, false, col, {}});
    }
    void PushClip(Vec2 a, Vec2 b) {
        shapes_.push_back(Shape{ShapeKind::PushClip, a, b, {}});
    }
    void PopClip() {
        shapes_.push_back(Shape{ShapeKind::PopClip, {}, {}, {}});
    }
    void Panel(Vec2 a, Vec2 b, float radius, ShapeColor fill, ShapeColor edge, float thickness = 1.0f) {
        shapes_.push_back(Shape{ShapeKind::Panel, a, b, {}, 0.0f, thickness, radius, 0.0f, false, fill, {}, edge});
    }
    void CircleFilled(Vec2 center, float radius, ShapeColor col) {
        shapes_.push_back(Shape{ShapeKind::CircleFilled, center, {}, {}, radius, 0.0f, 0.0f, 0.0f, false, col, {}});
    }
    void Circle(Vec2 center, float radius, ShapeColor col, float thickness) {
        shapes_.push_back(Shape{ShapeKind::Ring, center, {}, {}, radius, thickness, 0.0f, 0.0f, false, col, {}});
    }
    void TriangleFilled(Vec2 a, Vec2 b, Vec2 c, ShapeColor col) {
        shapes_.push_back(Shape{ShapeKind::Triangle, a, b, c, 0.0f, 0.0f, 0.0f, 0.0f, false, col, {}});
    }
    void Text(Vec2 at, std::string text, float size, ShapeColor col,
              bool centered = false, float maxWidth = 0.0f) {
        shapes_.push_back(Shape{ShapeKind::Text, at, {}, {}, maxWidth, 0.0f, 0.0f, size, centered, col, std::move(text)});
    }
    void TextWrapped(Vec2 at, std::string text, float size, ShapeColor col,
                     float wrap, bool centered = false) {
        shapes_.push_back(Shape{ShapeKind::Text, at, {}, {}, 0.0f, 0.0f, 0.0f, size, centered, col,
                                std::move(text), 0, false, wrap});
    }
    void TextAligned(Vec2 at, std::string text, float size, ShapeColor col,
                     float alignX, float alignY, float maxWidth, float wrap) {
        Shape s{ShapeKind::Text, at, {}, {}, maxWidth, 0.0f, 0.0f, size, false, col,
                std::move(text), 0, false, wrap};
        s.alignX = alignX;
        s.alignY = alignY;
        shapes_.push_back(std::move(s));
    }
    void TextMiddle(Vec2 at, std::string text, float size, ShapeColor col,
                    bool centered = false, float maxWidth = 0.0f) {
        shapes_.push_back(Shape{ShapeKind::Text, at, {}, {}, maxWidth, 0.0f, 0.0f, size, centered, col,
                                std::move(text), 0, true});
    }
    void Image(Vec2 a, Vec2 b, std::string path, ShapeColor tint = 0xFFFFFFFFu, bool fit = false) {
        Shape s{ShapeKind::Image, a, b, {}, 0.0f, 0.0f, 0.0f, 0.0f, false, tint, std::move(path)};
        s.fit = fit;
        shapes_.push_back(std::move(s));
    }

    void Append(const ShapeList& other) {
        shapes_.insert(shapes_.end(), other.shapes_.begin(), other.shapes_.end());
    }
    void FadeFrom(std::size_t first, float factor) noexcept {
        const float k = IsFinite(factor) ? std::clamp(factor, 0.0f, 1.0f) : 0.0f;
        auto dim = [k](ShapeColor c) noexcept -> ShapeColor {
            const auto alpha = static_cast<ShapeColor>(static_cast<float>(c >> 24) * k + 0.5f);
            return (c & 0x00FFFFFFu) | (alpha << 24);
        };
        for (std::size_t i = first; i < shapes_.size(); ++i) {
            shapes_[i].color = dim(shapes_[i].color);
            shapes_[i].edge = dim(shapes_[i].edge);
        }
    }

    [[nodiscard]] const std::vector<Shape>& Shapes() const noexcept { return shapes_; }
    [[nodiscard]] std::size_t Size() const noexcept { return shapes_.size(); }
    [[nodiscard]] bool Empty() const noexcept { return shapes_.empty(); }
    void Clear() noexcept { shapes_.clear(); }

private:
    std::vector<Shape> shapes_;
};

} // namespace ToolEngine::SpriteUi::Rendering
