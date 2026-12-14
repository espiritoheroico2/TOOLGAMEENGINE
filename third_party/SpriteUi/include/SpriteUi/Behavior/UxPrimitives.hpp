#pragma once

#include "SpriteUi/Core/Handle.hpp"
#include "SpriteUi/Core/Math.hpp"
#include "SpriteUi/Input/SpatialNavigation.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace ToolEngine::SpriteUi::Behavior {

// Modal focus scope stack. Cycles Tab/Shift+Tab within the active scope and restores prior focus on pop.
class FocusTrap {
public:
    void PushScope(std::vector<UIHandle> focusables, UIHandle previousFocus = InvalidUIHandle) {
        std::erase_if(focusables, [](UIHandle h) noexcept { return !h.IsValid(); });
        scopes_.push_back(Scope{std::move(focusables), previousFocus});
    }

    UIHandle PopScope() noexcept {
        if (scopes_.empty()) return InvalidUIHandle;
        const UIHandle previous = scopes_.back().previousFocus;
        scopes_.pop_back();
        return previous;
    }

    [[nodiscard]] UIHandle Next(UIHandle current, bool shiftTab = false) const noexcept {
        if (scopes_.empty()) return InvalidUIHandle;
        const auto& focusables = scopes_.back().focusables;
        if (focusables.empty()) return InvalidUIHandle;

        for (std::size_t i = 0; i < focusables.size(); ++i) {
            if (focusables[i] == current) {
                if (!shiftTab) {
                    return focusables[(i + 1) % focusables.size()];
                }
                return focusables[(i == 0) ? (focusables.size() - 1) : (i - 1)];
            }
        }
        return shiftTab ? focusables.back() : focusables.front();
    }

    [[nodiscard]] bool IsActive() const noexcept {
        return !scopes_.empty();
    }

private:
    struct Scope {
        std::vector<UIHandle> focusables;
        UIHandle previousFocus = InvalidUIHandle;
    };

    std::vector<Scope> scopes_;
};

struct RovingItem {
    UIHandle handle{};
    bool enabled = true;
};

// Tracks an active index across an item list, wrapping over disabled entries.
class RovingTabIndex {
public:
    static constexpr std::size_t NoIndex = std::numeric_limits<std::size_t>::max();

    [[nodiscard]] std::size_t Active() const noexcept { return active_; }
    void SetActive(std::size_t index) noexcept { active_ = index; }
    void Reset() noexcept { active_ = 0; }

    std::size_t MoveNext(std::span<const RovingItem> items) noexcept {
        return Step(items.size(), [&](std::size_t i) noexcept { return items[i].enabled; }, 1);
    }
    std::size_t MovePrev(std::span<const RovingItem> items) noexcept {
        return Step(items.size(), [&](std::size_t i) noexcept { return items[i].enabled; }, -1);
    }
    std::size_t MoveHome(std::span<const RovingItem> items) noexcept {
        return Edge(items.size(), [&](std::size_t i) noexcept { return items[i].enabled; }, true);
    }
    std::size_t MoveEnd(std::span<const RovingItem> items) noexcept {
        return Edge(items.size(), [&](std::size_t i) noexcept { return items[i].enabled; }, false);
    }

    std::size_t MoveNext(std::span<const Input::UIFocusCandidate> items) noexcept {
        return Step(items.size(), [&](std::size_t i) noexcept {
            return items[i].enabled && items[i].focusable && items[i].visible;
        }, 1);
    }
    std::size_t MovePrev(std::span<const Input::UIFocusCandidate> items) noexcept {
        return Step(items.size(), [&](std::size_t i) noexcept {
            return items[i].enabled && items[i].focusable && items[i].visible;
        }, -1);
    }
    std::size_t MoveHome(std::span<const Input::UIFocusCandidate> items) noexcept {
        return Edge(items.size(), [&](std::size_t i) noexcept {
            return items[i].enabled && items[i].focusable && items[i].visible;
        }, true);
    }
    std::size_t MoveEnd(std::span<const Input::UIFocusCandidate> items) noexcept {
        return Edge(items.size(), [&](std::size_t i) noexcept {
            return items[i].enabled && items[i].focusable && items[i].visible;
        }, false);
    }

    std::size_t MoveNext(std::span<const bool> enabledFlags) noexcept {
        return Step(enabledFlags.size(), [&](std::size_t i) noexcept { return enabledFlags[i]; }, 1);
    }
    std::size_t MovePrev(std::span<const bool> enabledFlags) noexcept {
        return Step(enabledFlags.size(), [&](std::size_t i) noexcept { return enabledFlags[i]; }, -1);
    }
    std::size_t MoveHome(std::span<const bool> enabledFlags) noexcept {
        return Edge(enabledFlags.size(), [&](std::size_t i) noexcept { return enabledFlags[i]; }, true);
    }
    std::size_t MoveEnd(std::span<const bool> enabledFlags) noexcept {
        return Edge(enabledFlags.size(), [&](std::size_t i) noexcept { return enabledFlags[i]; }, false);
    }

    std::size_t MoveNext(const std::vector<bool>& enabledFlags) noexcept {
        return Step(enabledFlags.size(), [&](std::size_t i) noexcept { return enabledFlags[i]; }, 1);
    }
    std::size_t MovePrev(const std::vector<bool>& enabledFlags) noexcept {
        return Step(enabledFlags.size(), [&](std::size_t i) noexcept { return enabledFlags[i]; }, -1);
    }
    std::size_t MoveHome(const std::vector<bool>& enabledFlags) noexcept {
        return Edge(enabledFlags.size(), [&](std::size_t i) noexcept { return enabledFlags[i]; }, true);
    }
    std::size_t MoveEnd(const std::vector<bool>& enabledFlags) noexcept {
        return Edge(enabledFlags.size(), [&](std::size_t i) noexcept { return enabledFlags[i]; }, false);
    }

private:
    template <typename Pred>
    std::size_t Step(std::size_t count, Pred&& isEnabled, int dir) noexcept {
        if (count == 0) {
            active_ = NoIndex;
            return active_;
        }
        const std::size_t start = (active_ < count) ? active_ : (dir > 0 ? count - 1 : 0);
        for (std::size_t offset = 1; offset <= count; ++offset) {
            const std::size_t idx = (dir > 0)
                ? (start + offset) % count
                : (start + count - (offset % count)) % count;
            if (isEnabled(idx)) {
                active_ = idx;
                return active_;
            }
        }
        active_ = NoIndex;
        return active_;
    }

    template <typename Pred>
    std::size_t Edge(std::size_t count, Pred&& isEnabled, bool fromFront) noexcept {
        if (count == 0) {
            active_ = NoIndex;
            return active_;
        }
        for (std::size_t offset = 0; offset < count; ++offset) {
            const std::size_t idx = fromFront ? offset : (count - 1 - offset);
            if (isEnabled(idx)) {
                active_ = idx;
                return active_;
            }
        }
        active_ = NoIndex;
        return active_;
    }

    std::size_t active_ = 0;
};

// Keeps parent menu items hovered while moving diagonally toward an open submenu.
struct SafeTriangle {
    Rect itemRect{};
    Rect submenuRect{};
    Vec2 pointerStart{};
    Vec2 pointerNow{};

    [[nodiscard]] bool IsInsideTriangle(Vec2 pointer) const noexcept {
        if (!IsFinite(pointerStart) || !IsFinite(pointer) ||
            !IsFinite(itemRect.position) || !IsFinite(itemRect.size) ||
            !IsFinite(submenuRect.position) || !IsFinite(submenuRect.size) ||
            submenuRect.size.x <= 0.0f || submenuRect.size.y <= 0.0f) {
            return false;
        }

        const Vec2 itemMin = itemRect.position;
        const Vec2 itemMax = itemRect.Max();
        const Vec2 subMin = submenuRect.position;
        const Vec2 subMax = submenuRect.Max();

        // Pick the submenu edge with the widest separation from itemRect.
        const float gapRight = subMin.x - itemMax.x;
        const float gapLeft  = itemMin.x - subMax.x;
        const float gapDown  = subMin.y - itemMax.y;
        const float gapUp    = itemMin.y - subMax.y;

        Vec2 c0{};
        Vec2 c1{};
        if (gapRight >= gapLeft && gapRight >= gapDown && gapRight >= gapUp) {
            c0 = {subMin.x, subMin.y};
            c1 = {subMin.x, subMax.y};
        } else if (gapLeft >= gapDown && gapLeft >= gapUp) {
            c0 = {subMax.x, subMin.y};
            c1 = {subMax.x, subMax.y};
        } else if (gapDown >= gapUp) {
            c0 = {subMin.x, subMin.y};
            c1 = {subMax.x, subMin.y};
        } else {
            c0 = {subMin.x, subMax.y};
            c1 = {subMax.x, subMax.y};
        }

        auto cross2d = [](Vec2 o, Vec2 u, Vec2 v) noexcept -> float {
            return (u.x - o.x) * (v.y - o.y) - (u.y - o.y) * (v.x - o.x);
        };

        if (std::abs(cross2d(pointerStart, c0, c1)) <= 1.0e-6f) {
            return false;
        }

        const float d1 = cross2d(pointer, pointerStart, c0);
        const float d2 = cross2d(pointer, c0, c1);
        const float d3 = cross2d(pointer, c1, pointerStart);
        const bool hasNeg = (d1 < 0.0f) || (d2 < 0.0f) || (d3 < 0.0f);
        const bool hasPos = (d1 > 0.0f) || (d2 > 0.0f) || (d3 > 0.0f);
        return !(hasNeg && hasPos);
    }

    [[nodiscard]] bool IsInsideTriangle() const noexcept {
        return IsInsideTriangle(pointerNow);
    }
};

// Drag scrubber with fine/snap modifiers plus an allocation-free math expression parser.
class NumericScrubber {
public:
    void BeginDrag(double initialValue, float startX) noexcept {
        initialValue_ = std::isfinite(initialValue) ? initialValue : 0.0;
        currentValue_ = initialValue_;
        startX_ = std::isfinite(startX) ? startX : 0.0f;
        dragging_ = true;
    }

    double UpdateDrag(
        float curX,
        bool shiftFine = false,
        bool ctrlSnap = false,
        float sensitivity = 0.25f,
        float snapStep = 1.0f) noexcept
    {
        if (!dragging_ || !std::isfinite(curX) || !std::isfinite(sensitivity)) {
            return currentValue_;
        }
        const double scale = shiftFine ? (static_cast<double>(sensitivity) * 0.1)
                                       : static_cast<double>(sensitivity);
        double value = initialValue_ + static_cast<double>(curX - startX_) * scale;
        if (ctrlSnap && std::isfinite(snapStep) && snapStep > 0.0f) {
            const double step = static_cast<double>(snapStep);
            value = std::round(value / step) * step;
        }
        if (std::isfinite(value)) {
            currentValue_ = value;
        }
        return currentValue_;
    }

    void EndDrag() noexcept { dragging_ = false; }
    [[nodiscard]] bool IsDragging() const noexcept { return dragging_; }
    [[nodiscard]] double Value() const noexcept { return currentValue_; }

    [[nodiscard]] static bool EvaluateMathExpression(std::string_view expr, double& outValue) noexcept {
        ExprParser parser{expr};
        double result = 0.0;
        if (!parser.ParseExpr(result, 0)) return false;
        parser.SkipWhitespace();
        if (!parser.AtEnd() || !std::isfinite(result)) return false;
        outValue = result;
        return true;
    }

private:
    struct ExprParser {
        std::string_view src;
        std::size_t pos = 0;

        static constexpr int kMaxDepth = 64;

        [[nodiscard]] bool AtEnd() const noexcept { return pos >= src.size(); }

        void SkipWhitespace() noexcept {
            while (pos < src.size()) {
                const char c = src[pos];
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                    ++pos;
                } else {
                    break;
                }
            }
        }

        bool ParseExpr(double& out, int depth) noexcept {
            if (depth > kMaxDepth) return false;
            if (!ParseTerm(out, depth + 1)) return false;
            for (;;) {
                SkipWhitespace();
                if (AtEnd()) break;
                const char op = src[pos];
                if (op != '+' && op != '-') break;
                ++pos;
                double rhs = 0.0;
                if (!ParseTerm(rhs, depth + 1)) return false;
                out = (op == '+') ? (out + rhs) : (out - rhs);
                if (!std::isfinite(out)) return false;
            }
            return true;
        }

        bool ParseTerm(double& out, int depth) noexcept {
            if (depth > kMaxDepth) return false;
            if (!ParseUnary(out, depth + 1)) return false;
            for (;;) {
                SkipWhitespace();
                if (AtEnd()) break;
                const char op = src[pos];
                if (op != '*' && op != '/') break;
                ++pos;
                double rhs = 0.0;
                if (!ParseUnary(rhs, depth + 1)) return false;
                if (op == '*') {
                    out *= rhs;
                } else {
                    if (rhs == 0.0 || !std::isfinite(rhs)) return false;
                    out /= rhs;
                }
                if (!std::isfinite(out)) return false;
            }
            return true;
        }

        bool ParseUnary(double& out, int depth) noexcept {
            if (depth > kMaxDepth) return false;
            SkipWhitespace();
            if (AtEnd()) return false;
            const char c = src[pos];
            if (c == '+' || c == '-') {
                ++pos;
                if (!ParseUnary(out, depth + 1)) return false;
                if (c == '-') {
                    out = -out;
                    if (!std::isfinite(out)) return false;
                }
                return true;
            }
            return ParsePrimary(out, depth + 1);
        }

        bool ParsePrimary(double& out, int depth) noexcept {
            if (depth > kMaxDepth) return false;
            SkipWhitespace();
            if (AtEnd()) return false;
            if (src[pos] == '(') {
                ++pos;
                if (!ParseExpr(out, depth + 1)) return false;
                SkipWhitespace();
                if (AtEnd() || src[pos] != ')') return false;
                ++pos;
                return true;
            }
            return ParseNumber(out);
        }

        bool ParseNumber(double& out) noexcept {
            char buf[256];
            std::size_t len = 0;
            bool hasDigit = false;
            bool hasDot = false;

            while (pos < src.size()) {
                const char c = src[pos];
                if (c >= '0' && c <= '9') {
                    if (len + 1 >= sizeof(buf)) return false;
                    buf[len++] = c;
                    hasDigit = true;
                    ++pos;
                } else if (c == '.' || c == ',') {
                    if (hasDot || len + 1 >= sizeof(buf)) return false;
                    buf[len++] = '.';
                    hasDot = true;
                    ++pos;
                } else {
                    break;
                }
            }

            if (!hasDigit) return false;

            if (pos < src.size() && (src[pos] == 'e' || src[pos] == 'E')) {
                if (len + 1 >= sizeof(buf)) return false;
                buf[len++] = src[pos++];
                if (pos < src.size() && (src[pos] == '+' || src[pos] == '-')) {
                    if (len + 1 >= sizeof(buf)) return false;
                    buf[len++] = src[pos++];
                }
                bool expDigits = false;
                while (pos < src.size() && src[pos] >= '0' && src[pos] <= '9') {
                    if (len + 1 >= sizeof(buf)) return false;
                    buf[len++] = src[pos++];
                    expDigits = true;
                }
                if (!expDigits) return false;
            }

            double val = 0.0;
            const auto [ptr, ec] = std::from_chars(buf, buf + len, val);
            if (ec != std::errc{} || ptr != buf + len || !std::isfinite(val)) {
                return false;
            }
            out = val;
            return true;
        }
    };

    double initialValue_ = 0.0;
    double currentValue_ = 0.0;
    float startX_ = 0.0f;
    bool dragging_ = false;
};

struct CommandEntry {
    std::string id;
    std::string label;
    std::string category;
};

// Fuzzy subsequence scorer and ranked filter for command palettes.
class CommandPalette {
public:
    void Clear() noexcept { entries_.clear(); }
    void AddEntry(CommandEntry entry) { entries_.push_back(std::move(entry)); }
    void SetEntries(std::vector<CommandEntry> entries) { entries_ = std::move(entries); }
    [[nodiscard]] const std::vector<CommandEntry>& Entries() const noexcept { return entries_; }

    [[nodiscard]] static int FuzzyScore(std::string_view query, std::string_view candidate) noexcept {
        if (query.empty()) return 0;
        if (candidate.empty()) return -1;

        auto toLower = [](char c) noexcept -> char {
            return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
        };
        auto isWordSep = [](char c) noexcept -> bool {
            return c == ' ' || c == '_' || c == '-' || c == '.' || c == '/' || c == ':';
        };
        auto isLower = [](char c) noexcept -> bool { return c >= 'a' && c <= 'z'; };
        auto isUpper = [](char c) noexcept -> bool { return c >= 'A' && c <= 'Z'; };

        int score = 0;
        std::size_t qi = 0;
        std::size_t prevMatch = std::numeric_limits<std::size_t>::max();

        for (std::size_t ci = 0; ci < candidate.size() && qi < query.size(); ++ci) {
            if (toLower(candidate[ci]) != toLower(query[qi])) continue;

            int charScore = 10;
            if (prevMatch != std::numeric_limits<std::size_t>::max()) {
                if (ci == prevMatch + 1) {
                    charScore += 15;
                } else {
                    const std::size_t gap = ci - prevMatch - 1;
                    charScore -= static_cast<int>(std::min<std::size_t>(gap, 8));
                }
            } else if (ci == 0) {
                charScore += 5;
            }

            if (ci == 0 || isWordSep(candidate[ci - 1]) ||
                (isLower(candidate[ci - 1]) && isUpper(candidate[ci]))) {
                charScore += 12;
            }
            if (candidate[ci] == query[qi]) {
                charScore += 2;
            }

            score += charScore;
            prevMatch = ci;
            ++qi;
        }

        return (qi == query.size()) ? score : -1;
    }

    [[nodiscard]] std::vector<CommandEntry> Filter(std::string_view query) const {
        struct Ranked {
            int score;
            std::size_t index;
        };

        std::vector<Ranked> matches;
        matches.reserve(entries_.size());
        for (std::size_t i = 0; i < entries_.size(); ++i) {
            const int labelScore = FuzzyScore(query, entries_[i].label);
            const int catScore = FuzzyScore(query, entries_[i].category);
            const int bestScore = std::max(labelScore, (catScore >= 0) ? (catScore / 2) : -1);
            if (bestScore >= 0) {
                matches.push_back({bestScore, i});
            }
        }

        std::stable_sort(matches.begin(), matches.end(), [&](const Ranked& a, const Ranked& b) {
            if (a.score != b.score) return a.score > b.score;
            return entries_[a.index].label.size() < entries_[b.index].label.size();
        });

        std::vector<CommandEntry> out;
        out.reserve(matches.size());
        for (const Ranked& r : matches) {
            out.push_back(entries_[r.index]);
        }
        return out;
    }

private:
    std::vector<CommandEntry> entries_;
};

// Shows focus rings only when the most recent navigation came from keyboard/gamepad input.
class FocusVisualBridge {
public:
    Input::UINavigationRouter router{};
    bool lastInputWasKeyboard = false;

    void NotifyPointerInput() noexcept {
        lastInputWasKeyboard = false;
    }

    void NotifyKeyboardNav() noexcept {
        lastInputWasKeyboard = true;
    }

    void NotifyKeyboardNav(UIHandle focusedTarget) noexcept {
        lastInputWasKeyboard = true;
        router.SetFocused(focusedTarget);
    }

    std::vector<Input::UISemanticEvent> NotifyKeyboardNav(
        Input::UINavigationCommand command,
        std::span<const Input::UIFocusCandidate> candidates)
    {
        if (command != Input::UINavigationCommand::None) {
            lastInputWasKeyboard = true;
        }
        return router.Process(command, candidates);
    }

    [[nodiscard]] bool IsFocusRingVisible(UIHandle h) const noexcept {
        return h.IsValid() && lastInputWasKeyboard && h == router.Focused();
    }
};

} // namespace ToolEngine::SpriteUi::Behavior
