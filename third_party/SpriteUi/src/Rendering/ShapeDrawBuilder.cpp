#include "SpriteUi/Rendering/ShapeDrawBuilder.hpp"

#include "SpriteUi/Elements/Paint.hpp"
#include "SpriteUi/Rendering/Primitives.hpp"

#include <algorithm>
#include <cmath>

namespace ToolEngine::SpriteUi::Rendering {

namespace {

constexpr float kTwoPi = 6.28318530717958647692f;

Rect MakeNormalizedRect(Vec2 a, Vec2 b) noexcept {
    const float x = std::min(a.x, b.x);
    const float y = std::min(a.y, b.y);
    return {{x, y}, {std::max(0.0f, std::max(a.x, b.x) - x), std::max(0.0f, std::max(a.y, b.y) - y)}};
}

ClipRectGPU IntersectClip(const ClipRectGPU& a, const ClipRectGPU& b) noexcept {
    const float minX = std::max(a.minX, b.minX);
    const float minY = std::max(a.minY, b.minY);
    const float maxX = std::max(minX, std::min(a.maxX, b.maxX));
    const float maxY = std::max(minY, std::min(a.maxY, b.maxY));
    return {minX, minY, maxX, maxY};
}

void AppendCircleTriangles(Vec2 center, float radius, ShapeColor color, ShapeTriBatch& batch) {
    if (!IsFinite(center) || !IsFinite(radius) || radius <= 0.0f) return;
    constexpr int kSegments = 24;
    const std::uint32_t base = static_cast<std::uint32_t>(batch.vertices.size());
    batch.vertices.push_back({center, color});
    for (int i = 0; i <= kSegments; ++i) {
        const float angle = (static_cast<float>(i) / static_cast<float>(kSegments)) * kTwoPi;
        batch.vertices.push_back({{center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius}, color});
    }
    for (int i = 0; i < kSegments; ++i) {
        batch.indices.push_back(base);
        batch.indices.push_back(base + 1u + static_cast<std::uint32_t>(i));
        batch.indices.push_back(base + 2u + static_cast<std::uint32_t>(i));
    }
}

void AppendRingTriangles(Vec2 center, float radius, float thickness, ShapeColor color, ShapeTriBatch& batch) {
    if (!IsFinite(center) || !IsFinite(radius) || !IsFinite(thickness) || radius <= 0.0f || thickness <= 0.0f) {
        return;
    }
    constexpr int kSegments = 24;
    const float innerR = std::max(0.0f, radius - thickness * 0.5f);
    const float outerR = radius + thickness * 0.5f;
    const std::uint32_t base = static_cast<std::uint32_t>(batch.vertices.size());
    for (int i = 0; i <= kSegments; ++i) {
        const float angle = (static_cast<float>(i) / static_cast<float>(kSegments)) * kTwoPi;
        const float cs = std::cos(angle);
        const float sn = std::sin(angle);
        batch.vertices.push_back({{center.x + cs * innerR, center.y + sn * innerR}, color});
        batch.vertices.push_back({{center.x + cs * outerR, center.y + sn * outerR}, color});
    }
    for (int i = 0; i < kSegments; ++i) {
        const std::uint32_t i0 = base + static_cast<std::uint32_t>(i * 2);
        batch.indices.push_back(i0);
        batch.indices.push_back(i0 + 1u);
        batch.indices.push_back(i0 + 2u);
        batch.indices.push_back(i0 + 1u);
        batch.indices.push_back(i0 + 3u);
        batch.indices.push_back(i0 + 2u);
    }
}

void EmitShape(const Shape& s, const ShapeBuildOptions& options, float fontScale,
               std::uint32_t clipIndex, std::uint64_t& paint, ShapeBuildOutput& out) {
    if (s.kind == ShapeKind::Line) {
        if (auto item = MakeLine(options.owner, s.a, s.b, s.thickness,
                                 UnpackRgbaToLinearPremultiplied(s.color), clipIndex, options.zOrder, paint++)) {
            out.items.push_back(*item);
        }
        return;
    }
    if (s.kind == ShapeKind::RoundRect || s.kind == ShapeKind::RoundRectTop) {
        const Rect rect = MakeNormalizedRect(s.a, s.b);
        const std::size_t before = out.items.size();
        Elements::AppendFill(options.owner, rect, s.radius, UnpackRgbaToLinearPremultiplied(s.color),
                             clipIndex, options.zOrder, paint, out.items);
        if (s.kind == ShapeKind::RoundRectTop && out.items.size() > before && s.radius > 0.0f) {
            out.items.back().cornerRadii[0] = s.radius;
            out.items.back().cornerRadii[1] = s.radius;
            out.items.back().cornerRadii[2] = 0.0f;
            out.items.back().cornerRadii[3] = 0.0f;
        }
        return;
    }
    if (s.kind == ShapeKind::Panel) {
        Elements::AppendBox(options.owner, MakeNormalizedRect(s.a, s.b), s.radius, s.thickness,
                            UnpackRgbaToLinearPremultiplied(s.color), UnpackRgbaToLinearPremultiplied(s.edge),
                            clipIndex, options.zOrder, paint, out.items);
        return;
    }
    if (s.kind == ShapeKind::CircleFilled || s.kind == ShapeKind::Ring || s.kind == ShapeKind::Triangle) {
        ShapeTriBatch batch;
        batch.clipIndex = clipIndex;
        batch.zOrder = options.zOrder;
        batch.paintOrder = paint++;
        if (s.kind == ShapeKind::CircleFilled) {
            AppendCircleTriangles(s.a, s.r, s.color, batch);
        } else if (s.kind == ShapeKind::Ring) {
            AppendRingTriangles(s.a, s.r, s.thickness, s.color, batch);
        } else {
            batch.vertices = {{s.a, s.color}, {s.b, s.color}, {s.c, s.color}};
            batch.indices = {0, 1, 2};
        }
        if (!batch.indices.empty()) out.triBatches.push_back(std::move(batch));
        return;
    }
    if (s.kind == ShapeKind::Text) {
        const float safeSize = (IsFinite(s.size) && s.size > 0.0f) ? s.size : 14.0f;
        out.textCommands.push_back({s.a, s.text, safeSize * fontScale, s.color, s.centered,
                                    s.middle, s.r, s.wrap, s.alignX, s.alignY, clipIndex, paint++});
        return;
    }
    if (s.kind == ShapeKind::Image) {
        out.imageCommands.push_back({MakeNormalizedRect(s.a, s.b), s.text, s.color, s.fit, clipIndex, paint++});
    }
}

} // namespace

void BuildShapeDrawOutput(const ShapeList& list, const ShapeBuildOptions& options, ShapeBuildOutput& out) {
    out.Clear();
    const float fontScale = (IsFinite(options.fontScale) && options.fontScale > 0.0f) ? options.fontScale : 1.0f;
    std::uint64_t paint = options.startPaintOrder;

    std::vector<std::uint32_t> clipStack;
    const ClipRectGPU rootClip{
        options.rootClip.position.x, options.rootClip.position.y,
        options.rootClip.position.x + options.rootClip.size.x,
        options.rootClip.position.y + options.rootClip.size.y,
    };

    for (const Shape& s : list.Shapes()) {
        if (s.kind == ShapeKind::PushClip) {
            const Rect r = MakeNormalizedRect(s.a, s.b);
            const ClipRectGPU next{r.position.x, r.position.y, r.position.x + r.size.x, r.position.y + r.size.y};
            const ClipRectGPU parent = clipStack.empty() ? rootClip : out.clipRects[clipStack.back()];
            out.clipRects.push_back(IntersectClip(parent, next));
            clipStack.push_back(static_cast<std::uint32_t>(out.clipRects.size() - 1u));
            continue;
        }
        if (s.kind == ShapeKind::PopClip) {
            if (!clipStack.empty()) clipStack.pop_back();
            continue;
        }
        const std::uint32_t clipIndex = clipStack.empty() ? NoClipIndex : clipStack.back();
        EmitShape(s, options, fontScale, clipIndex, paint, out);
    }
    out.nextPaintOrder = paint;
}

} // namespace ToolEngine::SpriteUi::Rendering
