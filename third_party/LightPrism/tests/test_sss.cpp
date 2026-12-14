#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "LightPrism/Math.hpp"

using namespace LightPrism;

static int g_failures = 0;
#define CHECK(cond)                                                                                   \
    do {                                                                                              \
        if (!(cond)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++g_failures; }    \
    } while (0)

namespace {

// Must stay binary-identical to SssProfileGPU in shaders/Common/SssBurley.hlsli (80 bytes).
struct alignas(16) SssProfileGPU {
    float p0[4] = {0.0f, 0.012f, 0.35f, 0.5f};
    float p1[4] = {1.0f, 0.35f, 0.20f, 0.25f};
    float p2[4] = {0.25f, 0.18f, 0.35f, 4.0f};
    float p3[4] = {0.7f, 0.6f, 0.55f, 1.0f};
    float p4[4] = {1.0f, 0.95f, 0.8f, 0.0f};
};

// CPU mirror of SssBurley.hlsli functions for verification.
Vec3 LpBurleyShapeParam(const Vec3& A) {
    auto s = [](float c) {
        const float a = std::clamp(c, 0.0f, 1.0f);
        const float t = a - 0.8f;
        return std::max(1.9f - a + 3.5f * t * t, 0.25f);
    };
    return {s(A.x), s(A.y), s(A.z)};
}

Vec3 LpBurleyDiffusion(float r, const Vec3& d) {
    const float rSafe = std::max(std::fabs(r), 1e-4f);
    auto eval = [&](float dc) {
        const float dSafe = std::max(dc, 1e-4f);
        return (std::exp(-rSafe / dSafe) + std::exp(-rSafe / (3.0f * dSafe))) /
               (8.0f * kPi * dSafe * rSafe);
    };
    return {eval(d.x), eval(d.y), eval(d.z)};
}

Vec3 LpBurleySeparableTapWeight(float offsetMeters, const Vec3& d, float centerR) {
    const float r = std::max(std::fabs(offsetMeters), std::max(centerR, 1e-4f));
    return LpBurleyDiffusion(r, d);
}

Vec3 LpThinSubsurfaceTransmission(const Vec3& N, const Vec3& L, const Vec3& V,
                                  const Vec3& lightColor, const Vec3& albedo,
                                  const Vec3& scatterColor, float thickness,
                                  float distortion, float power, float transmission) {
    const Vec3 hRaw = L + N * distortion;
    const float hLenSq = Dot(hRaw, hRaw);
    const Vec3 H = (hLenSq > 1e-8f) ? (hRaw * (1.0f / std::sqrt(hLenSq))) : L;
    const float vDotH = std::pow(Saturate(Dot(V, -H)), std::max(power, 0.5f));
    const float scale = vDotH * std::max(transmission, 0.0f) * std::exp(-std::max(thickness, 0.0f));
    return lightColor * albedo * scatterColor * scale;
}

void TestProfileLayout() {
    CHECK(sizeof(SssProfileGPU) == 80);
    CHECK(alignof(SssProfileGPU) == 16);
    CHECK(offsetof(SssProfileGPU, p0) == 0);
    CHECK(offsetof(SssProfileGPU, p1) == 16);
    CHECK(offsetof(SssProfileGPU, p2) == 32);
    CHECK(offsetof(SssProfileGPU, p3) == 48);
    CHECK(offsetof(SssProfileGPU, p4) == 64);
}

void TestBurleyNormalizationAndSkinOrdering() {
    const Vec3 skinScatter{1.0f, 0.35f, 0.20f};
    const float radiusM = 0.012f;
    const Vec3 shape = LpBurleyShapeParam(skinScatter);
    const Vec3 d{
        radiusM * skinScatter.x / shape.x,
        radiusM * skinScatter.y / shape.y,
        radiusM * skinScatter.z / shape.z
    };

    constexpr int kHalf = 4;
    constexpr int kTaps = 2 * kHalf + 1;
    const float stepM = radiusM / 3.0f;
    const float centerR = 0.35f * stepM;

    std::array<Vec3, kTaps> raw{};
    Vec3 sum{0.0f, 0.0f, 0.0f};
    for (int k = -kHalf; k <= kHalf; ++k) {
        const Vec3 w = LpBurleySeparableTapWeight(static_cast<float>(k) * stepM, d, centerR);
        CHECK(std::isfinite(w.x) && std::isfinite(w.y) && std::isfinite(w.z));
        CHECK(w.x >= 0.0f && w.y >= 0.0f && w.z >= 0.0f);
        raw[static_cast<std::size_t>(k + kHalf)] = w;
        sum = sum + w;
    }

    std::array<Vec3, kTaps> norm{};
    Vec3 normSum{0.0f, 0.0f, 0.0f};
    for (int i = 0; i < kTaps; ++i) {
        norm[static_cast<std::size_t>(i)] = {
            raw[static_cast<std::size_t>(i)].x / sum.x,
            raw[static_cast<std::size_t>(i)].y / sum.y,
            raw[static_cast<std::size_t>(i)].z / sum.z
        };
        normSum = normSum + norm[static_cast<std::size_t>(i)];
    }

    CHECK(std::fabs(normSum.x - 1.0f) < 1e-5f);
    CHECK(std::fabs(normSum.y - 1.0f) < 1e-5f);
    CHECK(std::fabs(normSum.z - 1.0f) < 1e-5f);

    // For Skin preset (R=1.0, G=0.35, B=0.20), non-center taps (r > 0) must decay more slowly in R > G > B.
    for (int k = 1; k <= kHalf; ++k) {
        const Vec3& wPos = norm[static_cast<std::size_t>(kHalf + k)];
        const Vec3& wNeg = norm[static_cast<std::size_t>(kHalf - k)];
        CHECK(wPos.x > wPos.y && wPos.y > wPos.z);
        CHECK(std::fabs(wPos.x - wNeg.x) < 1e-6f);
        CHECK(std::fabs(wPos.y - wNeg.y) < 1e-6f);
        CHECK(std::fabs(wPos.z - wNeg.z) < 1e-6f);
    }
}

void TestThinSubsurfaceTransmission() {
    const Vec3 N = Normalize({0.0f, 0.0f, 1.0f});
    const Vec3 L = Normalize({0.2f, 0.3f, -1.0f});
    const float distortion = 0.3f;
    const Vec3 H = Normalize(L + N * distortion);
    const Vec3 Vpeak = -H;
    const Vec3 Voff = Normalize(Vpeak + Vec3{0.5f, 0.2f, 0.0f});
    const Vec3 Vfront = H;
    const Vec3 lightCol{3.0f, 2.8f, 2.5f};
    const Vec3 albedo{0.9f, 0.75f, 0.7f};
    const Vec3 scatter{1.0f, 0.35f, 0.20f};

    // Non-negative and peaks at V == -normalize(L + N * distortion).
    const Vec3 peak = LpThinSubsurfaceTransmission(N, L, Vpeak, lightCol, albedo, scatter, 0.5f, distortion, 4.0f, 0.5f);
    const Vec3 off = LpThinSubsurfaceTransmission(N, L, Voff, lightCol, albedo, scatter, 0.5f, distortion, 4.0f, 0.5f);
    const Vec3 front = LpThinSubsurfaceTransmission(N, L, Vfront, lightCol, albedo, scatter, 0.5f, distortion, 4.0f, 0.5f);
    CHECK(peak.x >= 0.0f && peak.y >= 0.0f && peak.z >= 0.0f);
    CHECK(off.x >= 0.0f && off.y >= 0.0f && off.z >= 0.0f);
    CHECK(front.x >= 0.0f && front.y >= 0.0f && front.z >= 0.0f);
    CHECK(peak.x > off.x && peak.y > off.y && peak.z > off.z);
    CHECK(off.x > front.x && front.y == 0.0f && front.z == 0.0f);

    // Monotonically increases with transmission.
    float prevT = -1.0f;
    for (float tr : {0.0f, 0.25f, 0.5f, 1.0f, 1.75f}) {
        const Vec3 c = LpThinSubsurfaceTransmission(N, L, Vpeak, lightCol, albedo, scatter, 0.5f, distortion, 4.0f, tr);
        CHECK(c.x >= 0.0f && c.x > prevT);
        prevT = c.x;
    }

    // Decays monotonically with thickness.
    float prevThick = 1e9f;
    for (float th : {0.05f, 0.25f, 0.5f, 1.5f, 4.0f}) {
        const Vec3 c = LpThinSubsurfaceTransmission(N, L, Vpeak, lightCol, albedo, scatter, th, distortion, 4.0f, 0.5f);
        CHECK(c.x >= 0.0f && c.x < prevThick);
        prevThick = c.x;
    }

    // Zero-length guard when L == -N and distortion == 1.0 produces finite result.
    const Vec3 deg = LpThinSubsurfaceTransmission({0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f, 1.0f},
                                                  lightCol, albedo, scatter, 0.5f, 1.0f, 4.0f, 0.5f);
    CHECK(std::isfinite(deg.x) && std::isfinite(deg.y) && std::isfinite(deg.z));
}

} // namespace

int main() {
    TestProfileLayout();
    TestBurleyNormalizationAndSkinOrdering();
    TestThinSubsurfaceTransmission();
    if (g_failures == 0) {
        std::printf("ALL lp_sss_tests PASSED\n");
        return 0;
    }
    std::printf("FAILED: %d check(s)\n", g_failures);
    return 1;
}
