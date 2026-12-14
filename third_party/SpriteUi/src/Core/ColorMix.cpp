#include "SpriteUi/Core/ColorMix.hpp"

#include <algorithm>
#include <cmath>

namespace ToolEngine::SpriteUi {

namespace {

struct Lab {
    float l, a, b;
};

// Matrizes de Bjorn Ottosson (linear sRGB <-> OKLab).
Lab ToOklab(float r, float g, float b) noexcept {
    const float l = std::cbrt(0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b);
    const float m = std::cbrt(0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b);
    const float s = std::cbrt(0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);
    return {0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s,
            1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s,
            0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s};
}

Vec4 FromOklab(Lab lab, float alpha) noexcept {
    const float l = lab.l + 0.3963377774f * lab.a + 0.2158037573f * lab.b;
    const float m = lab.l - 0.1055613458f * lab.a - 0.0638541728f * lab.b;
    const float s = lab.l - 0.0894841775f * lab.a - 1.2914855480f * lab.b;
    const float l3 = l * l * l;
    const float m3 = m * m * m;
    const float s3 = s * s * s;
    // Clamp: a mistura pode sair levemente do gamut sRGB.
    return {Clamp01(4.0767416621f * l3 - 3.3077115913f * m3 + 0.2309699292f * s3),
            Clamp01(-1.2684380046f * l3 + 2.6097574011f * m3 - 0.3413193965f * s3),
            Clamp01(-0.0041960863f * l3 - 0.7034186147f * m3 + 1.7076147010f * s3), alpha};
}

bool UnpremultiplyClamped(Vec4 linearPremultiplied, float& outR, float& outG, float& outB, float& outAlpha) noexcept {
    if (!IsFinite(linearPremultiplied)) return false;
    outAlpha = Clamp01(linearPremultiplied.w);
    if (outAlpha <= 0.0f) return false;
    const float inv = 1.0f / outAlpha;
    outR = Clamp01(linearPremultiplied.x * inv);
    outG = Clamp01(linearPremultiplied.y * inv);
    outB = Clamp01(linearPremultiplied.z * inv);
    return true;
}

} // namespace

Vec4 MixOklabStraight(Vec4 a, Vec4 b, float t) noexcept {
    if (!IsFinite(a) || !IsFinite(b) || !IsFinite(t)) return {};
    t = Clamp01(t);
    a.w = Clamp01(a.w);
    b.w = Clamp01(b.w);
    const float alpha = a.w + (b.w - a.w) * t;
    if (a.w <= 0.0f && b.w <= 0.0f) return {};

    const Lab la = ToOklab(a.x, a.y, a.z);
    const Lab lb = ToOklab(b.x, b.y, b.z);
    // Lado transparente nao tem cor propria: usa a do outro e so o alfa interpola.
    const Lab from = a.w <= 0.0f ? lb : la;
    const Lab to = b.w <= 0.0f ? la : lb;
    return FromOklab({from.l + (to.l - from.l) * t, from.a + (to.a - from.a) * t,
                      from.b + (to.b - from.b) * t},
                     alpha);
}

Vec4 MixOklabPremultiplied(Vec4 a, Vec4 b, float t) noexcept {
    if (!IsFinite(a) || !IsFinite(b) || !IsFinite(t)) return {};
    // Desfaz a premultiplicacao (alfa 0 vira cor 0); a divisao fica protegida pelo teste de alfa.
    const auto straight = [](Vec4 c) noexcept {
        if (c.w <= 0.0f) return Vec4{0.0f, 0.0f, 0.0f, 0.0f};
        const float inv = 1.0f / c.w;
        return Vec4{c.x * inv, c.y * inv, c.z * inv, c.w};
    };
    const Vec4 m = MixOklabStraight(straight(a), straight(b), t);
    return {m.x * m.w, m.y * m.w, m.z * m.w, m.w};
}

Vec4 AdjustLightnessOklch(Vec4 linearPremultiplied, float deltaL) noexcept {
    if (!IsFinite(deltaL)) return {};
    float r = 0.0f, g = 0.0f, b = 0.0f, alpha = 0.0f;
    if (!UnpremultiplyClamped(linearPremultiplied, r, g, b, alpha)) return {};

    Lab lab = ToOklab(r, g, b);
    lab.l = Clamp01(lab.l + deltaL);
    if (lab.l <= 0.0f || lab.l >= 1.0f) {
        lab.a = 0.0f;
        lab.b = 0.0f;
    }
    const Vec4 straight = FromOklab(lab, alpha);
    return {straight.x * alpha, straight.y * alpha, straight.z * alpha, alpha};
}

Vec4 DeriveHoverColor(Vec4 linearPremultiplied, float amount) noexcept {
    if (!IsFinite(amount)) return {};
    float r = 0.0f, g = 0.0f, b = 0.0f, alpha = 0.0f;
    if (!UnpremultiplyClamped(linearPremultiplied, r, g, b, alpha)) return {};
    const Lab lab = ToOklab(r, g, b);
    const float delta = (lab.l > 0.85f) ? -amount : amount;
    return AdjustLightnessOklch(linearPremultiplied, delta);
}

Vec4 DerivePressedColor(Vec4 linearPremultiplied, float amount) noexcept {
    if (!IsFinite(amount)) return {};
    float r = 0.0f, g = 0.0f, b = 0.0f, alpha = 0.0f;
    if (!UnpremultiplyClamped(linearPremultiplied, r, g, b, alpha)) return {};
    const Lab lab = ToOklab(r, g, b);
    const float delta = (lab.l < 0.15f) ? amount : -amount;
    return AdjustLightnessOklch(linearPremultiplied, delta);
}

} // namespace ToolEngine::SpriteUi
