#pragma once
// Referência CPU de tone mapping + conversão sRGB. Espelha shaders/Common/Tonemap.hlsli.
// A exposição já vem aplicada nas intensidades (preExposure), não é reaplicada aqui.
#include <algorithm>
#include <cmath>

#include "LightPrism/Math.hpp"

namespace LightPrism {

enum class TonemapMode { ACESFilm = 0, AgX = 1, KhronosPBRNeutral = 2 };

namespace Reference {

// ACES Film (aproximação de Narkowicz). Entrada linear HDR, saída linear [0,1].
inline float ACESFilm(float x) {
    const float a = 2.51f, b = 0.03f, c = 2.43f, d = 0.59f, e = 0.14f;
    return Saturate((x * (a * x + b)) / (x * (c * x + d) + e));
}

// AgX (Troy Sobotka / Benjamin Wrensch). Entrada linear HDR, saída linear [0,1].
inline Vec3 AgX(const Vec3& hdr) {
    Vec3 val{std::max(hdr.x, 0.0f), std::max(hdr.y, 0.0f), std::max(hdr.z, 0.0f)};
    const Vec3 r0{0.842479062253094f, 0.0784335999999992f, 0.0792237451477643f};
    const Vec3 r1{0.0423282422610123f, 0.878468636469772f, 0.0791661274605434f};
    const Vec3 r2{0.0423756549057051f, 0.0784336f, 0.879142973793104f};
    val = {Dot(r0, val), Dot(r1, val), Dot(r2, val)};

    constexpr float minEv = -12.47393f;
    constexpr float maxEv = 4.026069f;
    auto shape = [&](float c) {
        c = std::log2(std::max(c, 1e-10f));
        c = Saturate((c - minEv) / (maxEv - minEv));
        const float c2 = c * c;
        const float c4 = c2 * c2;
        return 15.5f * c4 * c2 - 40.14f * c4 * c + 31.96f * c4 - 6.868f * c2 * c + 0.4298f * c2 + 0.1191f * c - 0.00232f;
    };
    val = {shape(val.x), shape(val.y), shape(val.z)};

    const Vec3 inv0{1.19687900512017f, -0.0980208811401368f, -0.0990297440797205f};
    const Vec3 inv1{-0.0528968517574562f, 1.15190312990417f, -0.0989611768448433f};
    const Vec3 inv2{-0.0529716355144438f, -0.0980434501171241f, 1.15107367264116f};
    val = {Dot(inv0, val), Dot(inv1, val), Dot(inv2, val)};

    auto eotf = [](float c) {
        c = Saturate(c);
        return c <= 0.0f ? 0.0f : std::pow(c, 2.2f);
    };
    return {eotf(val.x), eotf(val.y), eotf(val.z)};
}

// Khronos PBR Neutral. Preserva fidelidade cromática em albedo [0, 0.8] e comprime altas luzes suavemente.
inline Vec3 KhronosPBRNeutral(const Vec3& hdr) {
    constexpr float startCompression = 0.8f - 0.04f;
    constexpr float desaturation = 0.15f;

    Vec3 c{std::max(hdr.x, 0.0f), std::max(hdr.y, 0.0f), std::max(hdr.z, 0.0f)};
    const float x = std::min(c.x, std::min(c.y, c.z));
    const float offset = x < 0.08f ? x - 6.25f * x * x : 0.04f;
    c.x -= offset;
    c.y -= offset;
    c.z -= offset;

    const float peak = std::max(c.x, std::max(c.y, c.z));
    if (peak < startCompression) return c;

    constexpr float d = 1.0f - startCompression;
    const float newPeak = 1.0f - d * d / (peak + d - startCompression);
    c = c * (newPeak / peak);

    const float g = 1.0f - 1.0f / (desaturation * (peak - newPeak) + 1.0f);
    return Lerp(c, Vec3{newPeak, newPeak, newPeak}, g);
}

// Conversão exata linear -> sRGB (não usa o pow(1/2.2) aproximado).
inline float LinearToSRGB(float x) {
    x = Saturate(x);
    return x <= 0.0031308f ? 12.92f * x : 1.055f * std::pow(x, 1.0f / 2.4f) - 0.055f;
}

inline Vec3 TonemapToSRGB(const Vec3& hdr) {
    return {LinearToSRGB(ACESFilm(hdr.x)), LinearToSRGB(ACESFilm(hdr.y)), LinearToSRGB(ACESFilm(hdr.z))};
}

inline Vec3 TonemapToSRGB(const Vec3& hdr, TonemapMode mode) {
    Vec3 mapped;
    switch (mode) {
    case TonemapMode::AgX:
        mapped = AgX(hdr);
        break;
    case TonemapMode::KhronosPBRNeutral:
        mapped = KhronosPBRNeutral(hdr);
        break;
    case TonemapMode::ACESFilm:
    default:
        mapped = {ACESFilm(hdr.x), ACESFilm(hdr.y), ACESFilm(hdr.z)};
        break;
    }
    return {LinearToSRGB(mapped.x), LinearToSRGB(mapped.y), LinearToSRGB(mapped.z)};
}

} // namespace Reference
} // namespace LightPrism
