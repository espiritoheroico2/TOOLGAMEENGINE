#pragma once

// Sistema de paletas em sRGB reto para SpriteUI: presets, paleta customizada (5 bases -> 8 tokens),
// transicao suave (fade com EaseOutCubic) e derivacao semantica com contraste WCAG AA (>= 4.5:1).
//
// Espaco de cor:
//  - Palette e ThemeColors operam em sRGB reto (RGBA [0, 1]), compativel com ColorContrast.hpp.
//  - Use ToLinearPremultiplied(palette) para converter para ThemeTokens (linear pre-multiplicado).

#include "SpriteUi/Core/ColorContrast.hpp"
#include "SpriteUi/Core/Math.hpp"
#include "SpriteUi/Core/ThemeTokens.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace ToolEngine::SpriteUi {

// Paleta base em sRGB reto (sem pre-multiplicar alfa).
struct Palette {
    const char* name = "Dark blue";
    Vec4 panel{};
    Vec4 surface{};
    Vec4 text{};
    Vec4 textDim{};
    Vec4 accent{};
    Vec4 scroll{};
    Vec4 border{};
    Vec4 error{};
};

inline constexpr std::size_t kPresetPaletteCount = 4;

inline constexpr std::array<Palette, kPresetPaletteCount> kPresetPalettes{{
    {"Dark blue",
     {0.075f, 0.088f, 0.118f, 1.0f}, {0.118f, 0.136f, 0.178f, 1.0f},
     {0.935f, 0.948f, 0.972f, 1.0f}, {0.615f, 0.660f, 0.745f, 1.0f},
     {0.220f, 0.560f, 0.980f, 1.0f}, {0.360f, 0.420f, 0.540f, 1.0f},
     {0.200f, 0.235f, 0.305f, 1.0f}, {0.960f, 0.360f, 0.360f, 1.0f}},
    {"Graphite",
     {0.085f, 0.090f, 0.102f, 1.0f}, {0.132f, 0.140f, 0.158f, 1.0f},
     {0.935f, 0.940f, 0.952f, 1.0f}, {0.605f, 0.620f, 0.655f, 1.0f},
     {0.235f, 0.565f, 0.985f, 1.0f}, {0.380f, 0.405f, 0.460f, 1.0f},
     {0.220f, 0.232f, 0.260f, 1.0f}, {0.960f, 0.360f, 0.360f, 1.0f}},
    {"Light",
     {0.945f, 0.950f, 0.962f, 1.0f}, {0.992f, 0.994f, 0.998f, 1.0f},
     {0.095f, 0.105f, 0.125f, 1.0f}, {0.360f, 0.385f, 0.435f, 1.0f},
     {0.140f, 0.460f, 0.920f, 1.0f}, {0.580f, 0.610f, 0.670f, 1.0f},
     {0.800f, 0.815f, 0.845f, 1.0f}, {0.820f, 0.180f, 0.180f, 1.0f}},
    {"Night",
     {0.042f, 0.046f, 0.058f, 1.0f}, {0.082f, 0.090f, 0.110f, 1.0f},
     {0.915f, 0.925f, 0.945f, 1.0f}, {0.580f, 0.605f, 0.665f, 1.0f},
     {0.310f, 0.570f, 1.000f, 1.0f}, {0.320f, 0.355f, 0.430f, 1.0f},
     {0.165f, 0.180f, 0.215f, 1.0f}, {0.960f, 0.380f, 0.380f, 1.0f}},
}};

inline constexpr std::size_t kCustomPaletteBaseCount = 5;
inline constexpr std::size_t kCustomPaletteTokenCount = 8;

struct CustomPalette {
    Vec4 base[kCustomPaletteBaseCount]{};   // panel, surface, text, accent, border
    Vec4 token[kCustomPaletteTokenCount]{}; // panel, surface, text, textDim, accent, scroll, border, error
};

// Mistura linear em sRGB reto com t clampado em [0, 1].
[[nodiscard]] inline Vec4 MixSrgbStraight(Vec4 a, Vec4 b, float t) noexcept {
    if (!IsFinite(a) || !IsFinite(b) || !IsFinite(t)) return {};
    const float k = std::clamp(t, 0.0f, 1.0f);
    return {
        a.x + (b.x - a.x) * k,
        a.y + (b.y - a.y) * k,
        a.z + (b.z - a.z) * k,
        a.w + (b.w - a.w) * k,
    };
}

[[nodiscard]] inline Vec4 WithAlpha(Vec4 color, float alpha) noexcept {
    color.w = alpha;
    return color;
}

[[nodiscard]] inline float SrgbChannelToLinear(float c) noexcept {
    if (!IsFinite(c)) return 0.0f;
    const float clamped = std::clamp(c, 0.0f, 1.0f);
    return clamped <= 0.04045f ? clamped / 12.92f : std::pow((clamped + 0.055f) / 1.055f, 2.4f);
}

[[nodiscard]] inline Vec4 SrgbStraightToLinearPremultiplied(Vec4 srgb) noexcept {
    if (!IsFinite(srgb)) return {};
    const float a = std::clamp(srgb.w, 0.0f, 1.0f);
    return {
        SrgbChannelToLinear(srgb.x) * a,
        SrgbChannelToLinear(srgb.y) * a,
        SrgbChannelToLinear(srgb.z) * a,
        a,
    };
}

[[nodiscard]] inline ThemeTokens ToLinearPremultiplied(const Palette& p) noexcept {
    ThemeTokens tokens = ThemeTokens::Dark();
    tokens.surface0 = SrgbStraightToLinearPremultiplied(p.panel);
    tokens.surface1 = SrgbStraightToLinearPremultiplied(p.surface);
    tokens.surface2 = SrgbStraightToLinearPremultiplied(MixSrgbStraight(p.surface, p.text, 0.08f));
    tokens.surface3 = SrgbStraightToLinearPremultiplied(MixSrgbStraight(p.surface, p.text, 0.16f));
    tokens.textPrimary = SrgbStraightToLinearPremultiplied(p.text);
    tokens.textSecondary = SrgbStraightToLinearPremultiplied(p.textDim);
    tokens.textMuted = SrgbStraightToLinearPremultiplied(MixSrgbStraight(p.panel, p.textDim, 0.55f));
    tokens.accent = SrgbStraightToLinearPremultiplied(p.accent);
    tokens.danger = SrgbStraightToLinearPremultiplied(p.error);
    tokens.hairline = SrgbStraightToLinearPremultiplied(MixSrgbStraight(p.panel, p.text, 0.14f));
    return tokens;
}

// Escolhe texto escuro ou claro em sRGB reto para manter legibilidade sobre `bg`.
[[nodiscard]] inline Vec4 ContrastTextOn(Vec4 bg) noexcept {
    return RelativeLuminance(bg) > 0.35f
        ? Vec4{0.04f, 0.05f, 0.07f, 1.0f}
        : Vec4{0.97f, 0.98f, 1.00f, 1.0f};
}

inline void DeriveCustomTokens(CustomPalette& custom) noexcept {
    const Vec4 bg = custom.base[0];
    custom.token[0] = bg;
    custom.token[1] = custom.base[1];
    custom.token[2] = custom.base[2];
    custom.token[3] = WithAlpha(MixSrgbStraight(bg, custom.base[2], 0.5f), 1.0f);
    custom.token[4] = custom.base[3];
    custom.token[5] = custom.base[3];
    custom.token[6] = custom.base[4];
    custom.token[7] = kPresetPalettes[0].error;
}

[[nodiscard]] inline CustomPalette MakeDefaultCustomPalette() noexcept {
    const Palette& p = kPresetPalettes[0];
    CustomPalette out{};
    out.base[0] = p.panel;
    out.base[1] = p.surface;
    out.base[2] = p.text;
    out.base[3] = p.accent;
    out.base[4] = p.border;
    out.token[0] = p.panel;
    out.token[1] = p.surface;
    out.token[2] = p.text;
    out.token[3] = p.textDim;
    out.token[4] = p.accent;
    out.token[5] = p.scroll;
    out.token[6] = p.border;
    out.token[7] = p.error;
    return out;
}

[[nodiscard]] inline Palette ToPalette(const CustomPalette& custom, const char* name = "Custom") noexcept {
    return Palette{
        name,
        custom.token[0], custom.token[1], custom.token[2], custom.token[3],
        custom.token[4], custom.token[5], custom.token[6], custom.token[7],
    };
}

using PaletteMixFn = Vec4 (*)(Vec4, Vec4, float);

struct PaletteFadeState {
    Palette from{};
    Palette to{};
    float t = 1.0f;
    float duration = 0.2f;
    bool enabled = true;
    bool initialized = false;
};

[[nodiscard]] inline bool SameVec4(Vec4 a, Vec4 b) noexcept {
    return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
}

[[nodiscard]] inline bool SamePalette(const Palette& a, const Palette& b) noexcept {
    return SameVec4(a.panel, b.panel) && SameVec4(a.surface, b.surface) &&
           SameVec4(a.text, b.text) && SameVec4(a.textDim, b.textDim) &&
           SameVec4(a.accent, b.accent) && SameVec4(a.scroll, b.scroll) &&
           SameVec4(a.border, b.border) && SameVec4(a.error, b.error);
}

[[nodiscard]] inline Palette BlendPalette(
    const Palette& a,
    const Palette& b,
    float t,
    PaletteMixFn mixFn = nullptr) noexcept
{
    const PaletteMixFn mix = mixFn ? mixFn : &MixSrgbStraight;
    return Palette{
        b.name,
        mix(a.panel, b.panel, t),
        mix(a.surface, b.surface, t),
        mix(a.text, b.text, t),
        mix(a.textDim, b.textDim, t),
        mix(a.accent, b.accent, t),
        mix(a.scroll, b.scroll, t),
        mix(a.border, b.border, t),
        mix(a.error, b.error, t),
    };
}

[[nodiscard]] inline Palette SamplePaletteFade(
    const PaletteFadeState& state,
    PaletteMixFn mixFn = nullptr) noexcept
{
    if (state.t >= 1.0f) return state.to;
    const float inv = 1.0f - std::clamp(state.t, 0.0f, 1.0f);
    const float eased = 1.0f - inv * inv * inv; // EaseOutCubic
    return BlendPalette(state.from, state.to, eased, mixFn);
}

inline void SetPaletteTarget(
    PaletteFadeState& state,
    const Palette& target,
    PaletteMixFn mixFn = nullptr) noexcept
{
    if (!state.initialized) {
        state.from = state.to = target;
        state.t = 1.0f;
        state.initialized = true;
        return;
    }
    if (SamePalette(target, state.to)) return;
    state.from = SamplePaletteFade(state, mixFn);
    state.to = target;
    state.t = state.enabled ? 0.0f : 1.0f;
}

// Avanca o fade por `dtSeconds`. Retorna true enquanto a transicao ainda esta ativa.
inline bool TickPaletteFade(PaletteFadeState& state, float dtSeconds) noexcept {
    if (!state.initialized || state.t >= 1.0f) return false;
    if (!IsFinite(dtSeconds) || dtSeconds <= 0.0f) return true;
    const float dur = (IsFinite(state.duration) && state.duration > 0.0f) ? state.duration : 0.001f;
    state.t = std::min(1.0f, state.t + dtSeconds / dur);
    return state.t < 1.0f;
}

// Papeis semanticos derivados da paleta em sRGB reto.
struct ThemeColors {
    Vec4 panel, surface, text, textDim, accent, border, error;
    Vec4 scroll;
    Vec4 btn, btnHover, btnPressed, btnOn;
    Vec4 field, fieldFocus, selection, caret;
    Vec4 rowHover, rowSel;
    Vec4 heading;
    Vec4 headerActive, headerInactive, headerDragging, borderDragging;
    Vec4 hairline;
    Vec4 toggleOn, toggleOnText;
    Vec4 keycapBg, keycapText;
    Vec4 helpBubble;
    Vec4 good, warn, bad;

    [[nodiscard]] static inline ThemeColors From(const Palette& p) noexcept {
        ThemeColors c{};
        c.panel = p.panel;
        c.surface = p.surface;
        c.text = p.text;
        c.textDim = p.textDim;
        c.accent = p.accent;
        c.border = p.border;
        c.error = p.error;
        c.scroll = WithAlpha(p.scroll, 0.68f);
        c.btn = WithAlpha(MixSrgbStraight(p.surface, p.text, 0.06f), 1.0f);
        c.btnHover = WithAlpha(MixSrgbStraight(p.surface, p.text, 0.14f), 1.0f);
        c.btnPressed = WithAlpha(MixSrgbStraight(p.surface, p.panel, 0.55f), 1.0f);
        c.btnOn = WithAlpha(MixSrgbStraight(p.panel, p.accent, 0.78f), 1.0f);
        c.field = WithAlpha(MixSrgbStraight(p.panel, p.surface, 0.42f), 1.0f);
        c.fieldFocus = WithAlpha(MixSrgbStraight(p.surface, p.accent, 0.24f), 1.0f);
        c.selection = WithAlpha(p.accent, 0.42f);
        c.caret = p.text;
        c.rowHover = WithAlpha(MixSrgbStraight(p.panel, p.text, 0.06f), 1.0f);
        c.rowSel = WithAlpha(MixSrgbStraight(p.panel, p.accent, 0.40f), 0.92f);
        c.heading = WithAlpha(MixSrgbStraight(p.text, p.accent, 0.14f), 1.0f);
        c.headerActive = WithAlpha(MixSrgbStraight(p.surface, p.text, 0.04f), 1.0f);
        c.headerInactive = WithAlpha(MixSrgbStraight(p.panel, p.surface, 0.45f), 1.0f);
        c.headerDragging = WithAlpha(MixSrgbStraight(p.surface, p.accent, 0.28f), 1.0f);
        c.borderDragging = p.accent;
        c.hairline = WithAlpha(MixSrgbStraight(p.panel, p.text, 0.14f), 1.0f);

        const Vec4 step = MixSrgbStraight(p.surface, p.text, 0.16f);
        const float l = 0.2126f * step.x + 0.7152f * step.y + 0.0722f * step.z;
        c.toggleOn = WithAlpha(MixSrgbStraight(step, Vec4{l, l, l, 1.0f}, 0.65f), 1.0f);
        c.toggleOnText = EnsureContrast(
            WithAlpha(MixSrgbStraight(p.accent, p.text, 0.30f), 1.0f),
            c.toggleOn, p.text, 4.5f);

        c.keycapBg = WithAlpha(MixSrgbStraight(p.panel, p.text, 0.07f), 1.0f);
        c.keycapText = p.textDim;
        // Garante contraste >= 3:1 do disco "?" sobre o cabecalho ativo (visivel tambem nas abas).
        c.helpBubble = EnsureContrast(
            WithAlpha(MixSrgbStraight(p.panel, p.text, 0.14f), 1.0f),
            c.headerActive, p.text, 3.0f);
        c.good = {0.30f, 0.78f, 0.48f, 1.0f};
        c.warn = {0.95f, 0.70f, 0.30f, 1.0f};
        c.bad = p.error;
        return c;
    }
};

// Hash FNV-1a dos 8 tokens da paleta para invalidacao de cache quando o tema muda.
[[nodiscard]] inline std::uint64_t PaletteSignature(const Palette& p) noexcept {
    const Vec4* all[] = {&p.panel, &p.surface, &p.text, &p.textDim, &p.accent, &p.scroll, &p.border, &p.error};
    std::uint64_t h = 1469598103934665603ull;
    for (const Vec4* c : all) {
        for (float v : {c->x, c->y, c->z}) {
            const float safe = IsFinite(v) ? v : 0.0f;
            h ^= static_cast<std::uint64_t>(safe * 4096.0f + 0.5f);
            h *= 1099511628211ull;
        }
    }
    return h;
}

} // namespace ToolEngine::SpriteUi
