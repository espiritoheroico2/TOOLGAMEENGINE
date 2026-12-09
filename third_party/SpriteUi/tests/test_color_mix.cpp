// Mistura de cores em OKLab (Core/ColorMix.hpp): extremos, clamp de t, NaN, alfa zero e premultiplicado.
#include "SpriteUi/Core/ColorMix.hpp"
#include "TestHarness.hpp"

#include <cmath>
#include <cstdio>
#include <limits>

namespace {

using namespace ToolEngine::SpriteUi;
using SpriteUiTests::Near;

bool NearVec4(Vec4 a, Vec4 b, float e = 1.0e-4f) {
    return Near(a.x, b.x, e) && Near(a.y, b.y, e) && Near(a.z, b.z, e) && Near(a.w, b.w, e);
}

void TestEndpointsAreExact() {
    const Vec4 a{0.8f, 0.1f, 0.1f, 1.0f};
    const Vec4 b{0.0f, 0.2f, 0.6f, 1.0f};
    CHECK(NearVec4(MixOklabPremultiplied(a, b, 0.0f), a));
    CHECK(NearVec4(MixOklabPremultiplied(a, b, 1.0f), b));
}

void TestTIsClamped() {
    const Vec4 a{0.8f, 0.1f, 0.1f, 1.0f};
    const Vec4 b{0.0f, 0.2f, 0.6f, 1.0f};
    CHECK(NearVec4(MixOklabPremultiplied(a, b, -4.0f), a));
    CHECK(NearVec4(MixOklabPremultiplied(a, b, 9.0f), b));
}

void TestNonFiniteGivesTransparent() {
    const Vec4 ok{0.5f, 0.5f, 0.5f, 1.0f};
    const float nan = std::nanf("");
    const Vec4 bad{nan, 0.0f, 0.0f, 1.0f};
    const Vec4 zero{};
    CHECK(NearVec4(MixOklabPremultiplied(bad, ok, 0.5f), zero));
    CHECK(NearVec4(MixOklabPremultiplied(ok, bad, 0.5f), zero));
    CHECK(NearVec4(MixOklabPremultiplied(ok, ok, nan), zero));
    CHECK(NearVec4(MixOklabPremultiplied(ok, ok, std::numeric_limits<float>::infinity()), zero));
}

void TestGrayMixIsGrayAndMonotonic() {
    const Vec4 black{0.0f, 0.0f, 0.0f, 1.0f};
    const Vec4 white{1.0f, 1.0f, 1.0f, 1.0f};
    const Vec4 mid = MixOklabPremultiplied(black, white, 0.5f);
    CHECK(Near(mid.x, mid.y, 1.0e-4f) && Near(mid.y, mid.z, 1.0e-4f));
    // OKLab e perceptual: o meio e mais escuro que o meio linear 0.5.
    CHECK(mid.x > 0.0f && mid.x < 0.5f);
    CHECK(Near(mid.w, 1.0f));
}

void TestAlphaZeroKeepsOtherColor() {
    const Vec4 clear{};
    const Vec4 red{0.5f, 0.0f, 0.0f, 0.5f}; // Premultiplicado: vermelho 1.0 com alfa 0.5.
    const Vec4 half = MixOklabPremultiplied(clear, red, 0.5f);
    // Sem escurecer o vermelho: rgb/alfa continua vermelho puro, alfa cai pela metade.
    CHECK(Near(half.w, 0.25f));
    CHECK(Near(half.x, 0.25f));
    CHECK(Near(half.y, 0.0f, 1.0e-3f) && Near(half.z, 0.0f, 1.0e-3f));
    CHECK(NearVec4(MixOklabPremultiplied(clear, clear, 0.5f), Vec4{}));
}

void TestResultStaysPremultiplied() {
    const Vec4 a{0.2f, 0.0f, 0.0f, 0.4f};
    const Vec4 b{0.0f, 0.0f, 0.9f, 0.9f};
    for (float t : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        const Vec4 m = MixOklabPremultiplied(a, b, t);
        CHECK(IsFinite(m));
        CHECK(m.w >= 0.0f && m.w <= 1.0f);
        CHECK(m.x >= 0.0f && m.x <= m.w + 1.0e-5f);
        CHECK(m.y >= 0.0f && m.y <= m.w + 1.0e-5f);
        CHECK(m.z >= 0.0f && m.z <= m.w + 1.0e-5f);
    }
}

void TestStraightVariantKeepsRgb() {
    const Vec4 a{1.0f, 0.0f, 0.0f, 0.0f};
    const Vec4 b{1.0f, 0.0f, 0.0f, 1.0f};
    const Vec4 m = MixOklabStraight(a, b, 0.5f);
    CHECK(Near(m.x, 1.0f, 1.0e-3f) && Near(m.w, 0.5f));
}

} // namespace

int main() {
    TestEndpointsAreExact();
    TestTIsClamped();
    TestNonFiniteGivesTransparent();
    TestGrayMixIsGrayAndMonotonic();
    TestAlphaZeroKeepsOtherColor();
    TestResultStaysPremultiplied();
    TestStraightVariantKeepsRgb();
    if (SpriteUiTests::failures != 0) {
        std::fprintf(stderr, "color mix: %d failure(s) in %d checks.\n", SpriteUiTests::failures,
                     SpriteUiTests::testsRun);
        return 1;
    }
    std::printf("color mix: %d/%d checks passed\n", SpriteUiTests::testsRun, SpriteUiTests::testsRun);
    return 0;
}
