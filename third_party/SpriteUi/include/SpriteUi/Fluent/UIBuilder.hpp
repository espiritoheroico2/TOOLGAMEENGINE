#pragma once

#include "SpriteUi/Core/Handle.hpp"
#include "SpriteUi/Core/Math.hpp"
#include "SpriteUi/Core/ThemeTokens.hpp"
#include "SpriteUi/Input/InputRouter.hpp"
#include "SpriteUi/Layout/GridLayout.hpp"
#include "SpriteUi/Layout/Layout.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/Primitives.hpp"
#include "SpriteUi/Rendering/RenderFlags.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace ToolEngine::SpriteUi::Fluent {

// Frame-reusable fluent UI builder. Internal vectors retain capacity across frames
// to avoid per-frame heap churn.
class UIBuilder {
public:
    class NodeProxy;

    NodeProxy Panel(UIHandle handle) {
        return AddNode(Node::Kind::Panel, handle, {});
    }

    NodeProxy Row(UIHandle handle) {
        NodeProxy proxy = AddNode(Node::Kind::Row, handle, {});
        nodes_[proxy.index_].direction = LayoutDirection::Row;
        return proxy;
    }

    NodeProxy Column(UIHandle handle) {
        NodeProxy proxy = AddNode(Node::Kind::Column, handle, {});
        nodes_[proxy.index_].direction = LayoutDirection::Column;
        return proxy;
    }

    NodeProxy Grid(UIHandle handle) {
        return AddNode(Node::Kind::Grid, handle, {});
    }

    NodeProxy Text(UIHandle handle, std::string_view text) {
        return AddNode(Node::Kind::Text, handle, text);
    }

    NodeProxy Button(UIHandle handle, std::string_view label) {
        NodeProxy proxy = AddNode(Node::Kind::Button, handle, label);
        Node& n = nodes_[proxy.index_];
        n.hasSurface = true;
        n.surfaceColor = ThemeTokens::Dark().surface2;
        return proxy;
    }

    void Reset() noexcept {
        nodes_.clear();
        gridCols_.clear();
        gridRows_.clear();
        parentStack_.clear();
        gridScratch_.clear();
        fallbackRows_.clear();
        rectScratch_.clear();
        firstRoot_ = kInvalid;
        lastRoot_ = kInvalid;
    }

    void Build(
        Rect frameRect,
        std::vector<Rendering::UIRenderItem>& outItems,
        std::vector<Input::HitTarget>& outTargets)
    {
        outItems.clear();
        outTargets.clear();
        if (firstRoot_ == kInvalid) {
            Reset();
            return;
        }

        const Rect safeFrame{
            {IsFinite(frameRect.position.x) ? frameRect.position.x : 0.0f,
             IsFinite(frameRect.position.y) ? frameRect.position.y : 0.0f},
            {IsFinite(frameRect.size.x) ? std::max(0.0f, frameRect.size.x) : 0.0f,
             IsFinite(frameRect.size.y) ? std::max(0.0f, frameRect.size.y) : 0.0f}
        };

        std::size_t rootCount = 0;
        for (std::size_t r = firstRoot_; r != kInvalid; r = nodes_[r].nextSibling) {
            ++rootCount;
        }

        std::uint64_t paintOrder = 0;
        if (rootCount == 1) {
            EmitNode(firstRoot_, safeFrame, paintOrder, safeFrame, false, outItems, outTargets);
        } else {
            const float sliceH = safeFrame.size.y / static_cast<float>(rootCount);
            float y = safeFrame.position.y;
            for (std::size_t r = firstRoot_; r != kInvalid; r = nodes_[r].nextSibling) {
                const Rect rootRect{{safeFrame.position.x, y}, {safeFrame.size.x, sliceH}};
                EmitNode(r, rootRect, paintOrder, safeFrame, false, outItems, outTargets);
                y += sliceH;
            }
        }

        Reset();
    }

    class NodeProxy {
    public:
        NodeProxy& surface(Vec4 colorPremultipliedLinear) noexcept {
            Node& n = builder_->nodes_[index_];
            n.hasSurface = true;
            n.surfaceColor = colorPremultipliedLinear;
            return *this;
        }

        NodeProxy& radius(float cornerRadius) noexcept {
            builder_->nodes_[index_].cornerRadius = cornerRadius;
            return *this;
        }

        NodeProxy& padding(float allPadding) noexcept {
            builder_->nodes_[index_].padding = allPadding;
            return *this;
        }

        NodeProxy& border(float width, Vec4 colorPremultipliedLinear) noexcept {
            Node& n = builder_->nodes_[index_];
            n.borderWidth = width;
            n.borderColor = colorPremultipliedLinear;
            return *this;
        }

        NodeProxy& overflow(OverflowMode mode) noexcept {
            builder_->nodes_[index_].overflow = mode;
            return *this;
        }

        NodeProxy& hitSlop(float slop) noexcept {
            builder_->nodes_[index_].hitSlop = slop;
            return *this;
        }

        NodeProxy& pointerEvents(PointerEventsMode mode) noexcept {
            builder_->nodes_[index_].pointerEvents = mode;
            return *this;
        }

        NodeProxy& size(float width, float height) noexcept {
            builder_->nodes_[index_].explicitSize = {width, height};
            return *this;
        }

        NodeProxy& layout(LayoutDirection direction, float gap = 0.0f) noexcept {
            Node& n = builder_->nodes_[index_];
            n.direction = direction;
            n.gap = gap;
            return *this;
        }

        NodeProxy& grid(
            std::span<const GridTrack> columns,
            std::span<const GridTrack> rows,
            float columnGap = 0.0f,
            float rowGap = 0.0f)
        {
            Node& n = builder_->nodes_[index_];
            n.gridColOffset = builder_->gridCols_.size();
            n.gridColCount = columns.size();
            builder_->gridCols_.insert(builder_->gridCols_.end(), columns.begin(), columns.end());

            n.gridRowOffset = builder_->gridRows_.size();
            n.gridRowCount = rows.size();
            builder_->gridRows_.insert(builder_->gridRows_.end(), rows.begin(), rows.end());

            n.columnGap = columnGap;
            n.rowGap = rowGap;
            return *this;
        }

        NodeProxy& layer(std::int32_t layerIndex) noexcept {
            builder_->nodes_[index_].layer = layerIndex;
            return *this;
        }

        NodeProxy& zOrder(float z) noexcept {
            builder_->nodes_[index_].zOrder = z;
            return *this;
        }

        template <typename Fn>
        NodeProxy& children(Fn&& fn) {
            struct ScopeGuard {
                std::vector<std::size_t>& stack;
                ~ScopeGuard() { stack.pop_back(); }
            };
            builder_->parentStack_.push_back(index_);
            ScopeGuard guard{builder_->parentStack_};
            fn();
            return *this;
        }

    private:
        friend class UIBuilder;
        NodeProxy(UIBuilder* builder, std::size_t index) noexcept
            : builder_{builder}, index_{index} {}

        UIBuilder* builder_ = nullptr;
        std::size_t index_ = 0;
    };

private:
    static constexpr std::size_t kInvalid = std::numeric_limits<std::size_t>::max();

    struct Node {
        enum class Kind : std::uint8_t {
            Panel,
            Row,
            Column,
            Grid,
            Text,
            Button
        };

        Kind kind = Kind::Panel;
        UIHandle handle{};
        UIHandle parentHandle{};
        std::size_t firstChild = kInvalid;
        std::size_t lastChild = kInvalid;
        std::size_t nextSibling = kInvalid;
        std::size_t childCount = 0;

        std::string_view text;
        Vec4 surfaceColor{0.0f, 0.0f, 0.0f, 0.0f};
        bool hasSurface = false;
        float cornerRadius = 0.0f;
        float padding = 0.0f;
        float borderWidth = 0.0f;
        Vec4 borderColor{0.0f, 0.0f, 0.0f, 0.0f};
        OverflowMode overflow = OverflowMode::Visible;
        PointerEventsMode pointerEvents = PointerEventsMode::Auto;
        float hitSlop = 0.0f;
        LayoutDirection direction = LayoutDirection::Column;
        float gap = 0.0f;
        Vec2 explicitSize{-1.0f, -1.0f};
        std::int32_t layer = 0;
        float zOrder = 0.0f;

        std::size_t gridColOffset = 0;
        std::size_t gridColCount = 0;
        std::size_t gridRowOffset = 0;
        std::size_t gridRowCount = 0;
        float columnGap = 0.0f;
        float rowGap = 0.0f;
    };

    NodeProxy AddNode(Node::Kind kind, UIHandle handle, std::string_view text) {
        const std::size_t idx = nodes_.size();
        Node node{};
        node.kind = kind;
        node.handle = handle;
        node.text = text;

        if (!parentStack_.empty()) {
            const std::size_t parentIdx = parentStack_.back();
            Node& parent = nodes_[parentIdx];
            node.parentHandle = parent.handle;
            if (parent.firstChild == kInvalid) {
                parent.firstChild = idx;
            } else {
                nodes_[parent.lastChild].nextSibling = idx;
            }
            parent.lastChild = idx;
            ++parent.childCount;
        } else {
            if (firstRoot_ == kInvalid) {
                firstRoot_ = idx;
            } else {
                nodes_[lastRoot_].nextSibling = idx;
            }
            lastRoot_ = idx;
        }

        nodes_.push_back(node);
        return NodeProxy{this, idx};
    }

    static Rect IntersectRect(Rect a, Rect b) noexcept {
        const float minX = std::max(a.position.x, b.position.x);
        const float minY = std::max(a.position.y, b.position.y);
        const float maxX = std::min(a.position.x + a.size.x, b.position.x + b.size.x);
        const float maxY = std::min(a.position.y + a.size.y, b.position.y + b.size.y);
        return {{minX, minY}, {std::max(0.0f, maxX - minX), std::max(0.0f, maxY - minY)}};
    }

    void EmitNode(
        std::size_t idx,
        Rect rect,
        std::uint64_t& paintOrder,
        Rect clipRect,
        bool clipEnabled,
        std::vector<Rendering::UIRenderItem>& outItems,
        std::vector<Input::HitTarget>& outTargets)
    {
        const Node& n = nodes_[idx];

        if (n.handle.IsValid() && (n.hasSurface || n.borderWidth > 0.0f)) {
            Rendering::UIRenderItem item = Rendering::MakeSolidRect(
                n.handle, rect, n.surfaceColor, Rendering::NoClipIndex, n.zOrder, paintOrder++);
            item.layer = n.layer;
            if (IsFinite(n.cornerRadius) && n.cornerRadius > 0.0f) {
                const float maxR = 0.5f * std::min(rect.size.x, rect.size.y);
                const float clampedR = std::clamp(n.cornerRadius, 0.0f, maxR);
                if (clampedR > 0.0f) {
                    item.cornerRadius = clampedR;
                    item.flags |= Rendering::FlagRoundedPanel;
                }
            }
            if (IsFinite(n.borderWidth) && n.borderWidth > 0.0f) {
                item.borderWidth = n.borderWidth;
                item.borderColor = n.borderColor;
            }
            outItems.push_back(item);
        }

        if (n.handle.IsValid() &&
            (n.kind == Node::Kind::Button || n.hasSurface || n.hitSlop > 0.0f ||
             n.pointerEvents != PointerEventsMode::Auto)) {
            const float slop = (IsFinite(n.hitSlop) && n.hitSlop > 0.0f) ? n.hitSlop : 0.0f;
            const Vec2 hitPos{rect.position.x - slop, rect.position.y - slop};
            const Vec2 hitSize{
                std::max(0.0f, rect.size.x + 2.0f * slop),
                std::max(0.0f, rect.size.y + 2.0f * slop)
            };

            Input::HitTarget target{};
            target.handle = n.handle;
            target.parent = n.parentHandle;
            target.localToScreen = Affine2D{1.0f, 0.0f, hitPos.x, 0.0f, 1.0f, hitPos.y};
            target.localSize = hitSize;
            target.clipRectLogical = clipRect;
            target.clipEnabled = clipEnabled;
            target.layer = n.layer;
            target.zOrder = n.zOrder;
            target.paintOrder = paintOrder;
            target.visible = true;
            target.enabled = true;
            target.focusable = (n.kind == Node::Kind::Button);
            target.cornerRadius = n.cornerRadius;
            target.pointerEventsNone =
                (n.pointerEvents == PointerEventsMode::None ||
                 n.pointerEvents == PointerEventsMode::ChildrenOnly);
            target.stopsPropagation = (n.pointerEvents == PointerEventsMode::SelfOnly);
            outTargets.push_back(target);
        }

        if (n.childCount == 0) return;

        const bool clipsSelf =
            n.overflow == OverflowMode::Hidden ||
            n.overflow == OverflowMode::Clip ||
            n.overflow == OverflowMode::Scroll ||
            n.overflow == OverflowMode::Auto;
        const bool childClipEnabled = clipEnabled || clipsSelf;
        const Rect childClip = clipsSelf
            ? (clipEnabled ? IntersectRect(clipRect, rect) : rect)
            : clipRect;

        const float pad = (IsFinite(n.padding) && n.padding > 0.0f) ? n.padding : 0.0f;
        const Rect content{
            {rect.position.x + pad, rect.position.y + pad},
            {std::max(0.0f, rect.size.x - 2.0f * pad), std::max(0.0f, rect.size.y - 2.0f * pad)}
        };

        if (n.kind == Node::Kind::Grid) {
            const GridTrack defaultCol = GridTrack::Fr(1.0f);
            std::span<const GridTrack> cols = n.gridColCount > 0
                ? std::span<const GridTrack>(gridCols_.data() + n.gridColOffset, n.gridColCount)
                : std::span<const GridTrack>(&defaultCol, 1);

            std::span<const GridTrack> rows;
            const std::size_t rowFallbackBase = fallbackRows_.size();
            if (n.gridRowCount > 0) {
                rows = std::span<const GridTrack>(gridRows_.data() + n.gridRowOffset, n.gridRowCount);
            } else {
                const std::size_t autoRows = (n.childCount + cols.size() - 1) / cols.size();
                fallbackRows_.resize(rowFallbackBase + autoRows, GridTrack::Fr(1.0f));
                rows = std::span<const GridTrack>(fallbackRows_.data() + rowFallbackBase, autoRows);
            }

            gridScratch_.clear();
            gridScratch_.reserve(n.childCount);
            for (std::size_t c = n.firstChild; c != kInvalid; c = nodes_[c].nextSibling) {
                const Node& child = nodes_[c];
                GridChild gc{};
                gc.desiredSize = {
                    (IsFinite(child.explicitSize.x) && child.explicitSize.x >= 0.0f) ? child.explicitSize.x : 0.0f,
                    (IsFinite(child.explicitSize.y) && child.explicitSize.y >= 0.0f) ? child.explicitSize.y : 0.0f
                };
                gc.hitSlop = child.hitSlop;
                gridScratch_.push_back(gc);
            }
            ComputeGridLayout(content, cols, rows, n.columnGap, n.rowGap, gridScratch_);
            fallbackRows_.resize(rowFallbackBase);

            // Copy computed rects before recursing in case a child is itself a Grid.
            const std::size_t rectBase = rectScratch_.size();
            rectScratch_.reserve(rectBase + gridScratch_.size());
            for (const GridChild& gc : gridScratch_) {
                rectScratch_.push_back(gc.rect);
            }

            std::size_t i = 0;
            for (std::size_t c = n.firstChild; c != kInvalid; c = nodes_[c].nextSibling, ++i) {
                EmitNode(c, rectScratch_[rectBase + i], paintOrder, childClip, childClipEnabled, outItems, outTargets);
            }
            rectScratch_.resize(rectBase);
            return;
        }

        const bool isRow = (n.direction == LayoutDirection::Row);
        const float gap = (IsFinite(n.gap) && n.gap > 0.0f) ? n.gap : 0.0f;
        const float totalGap = n.childCount > 1 ? gap * static_cast<float>(n.childCount - 1) : 0.0f;
        const float mainAvail = std::max(0.0f, (isRow ? content.size.x : content.size.y) - totalGap);
        const float crossAvail = isRow ? content.size.y : content.size.x;

        float fixedMain = 0.0f;
        std::size_t flexCount = 0;
        for (std::size_t c = n.firstChild; c != kInvalid; c = nodes_[c].nextSibling) {
            const float expMain = isRow ? nodes_[c].explicitSize.x : nodes_[c].explicitSize.y;
            if (IsFinite(expMain) && expMain >= 0.0f) {
                fixedMain += expMain;
            } else {
                ++flexCount;
            }
        }
        const float flexMain = flexCount > 0
            ? std::max(0.0f, mainAvail - fixedMain) / static_cast<float>(flexCount)
            : 0.0f;

        float cursor = isRow ? content.position.x : content.position.y;
        for (std::size_t c = n.firstChild; c != kInvalid; c = nodes_[c].nextSibling) {
            const Node& child = nodes_[c];
            const float expMain = isRow ? child.explicitSize.x : child.explicitSize.y;
            const float expCross = isRow ? child.explicitSize.y : child.explicitSize.x;
            const float mainSize = (IsFinite(expMain) && expMain >= 0.0f) ? expMain : flexMain;
            const float crossSize = (IsFinite(expCross) && expCross >= 0.0f) ? expCross : crossAvail;

            const Rect childRect = isRow
                ? Rect{{cursor, content.position.y}, {mainSize, crossSize}}
                : Rect{{content.position.x, cursor}, {crossSize, mainSize}};
            EmitNode(c, childRect, paintOrder, childClip, childClipEnabled, outItems, outTargets);
            cursor += mainSize + gap;
        }
    }

    std::vector<Node> nodes_;
    std::vector<GridTrack> gridCols_;
    std::vector<GridTrack> gridRows_;
    std::vector<std::size_t> parentStack_;
    std::vector<GridChild> gridScratch_;
    std::vector<GridTrack> fallbackRows_;
    std::vector<Rect> rectScratch_;
    std::size_t firstRoot_ = kInvalid;
    std::size_t lastRoot_ = kInvalid;
};

} // namespace ToolEngine::SpriteUi::Fluent
