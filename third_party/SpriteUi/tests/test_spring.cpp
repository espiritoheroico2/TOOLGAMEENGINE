// Mola criticamente amortecida (Animation/Spring.hpp): converge sem overshoot, sobrevive a dt grande e NaN.
#include "SpriteUi/Animation/Spring.hpp"
#include "TestHarness.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace {

using namespace ToolEngine::SpriteUi::Animation;
using SpriteUiTests::Near;

void TestConvergesWithoutOvershootWhenCritical() {
    SpringState s;
    float peak = 0.0f;
    for (int i = 0; i < 600; ++i) {
        CHECK(s.Step(1.0f, 1.0f / 60.0f));
        peak = std::max(peak, s.value);
    }
    CHECK(Near(s.value, 1.0f, 1.0e-3f));
    CHECK(Near(s.velocity, 0.0f, 1.0e-2f));
    CHECK(peak <= 1.0f + 1.0e-3f);
}

void TestUnderdampedOvershoots() {
    SpringState s;
    SpringParams p;
    p.dampingRatio = 0.2f;
    float peak = 0.0f;
    for (int i = 0; i < 120; ++i) {
        CHECK(s.Step(1.0f, 1.0f / 60.0f, p));
        peak = std::max(peak, s.value);
    }
    CHECK(peak > 1.05f);
}

void TestHugeDtDoesNotDiverge() {
    SpringState s;
    SpringParams stiff;
    stiff.frequency = 200.0f;
    stiff.dampingRatio = 0.3f;
    for (int i = 0; i < 20; ++i) {
        CHECK(s.Step(1.0f, 1.0f, stiff)); // Engasgo de 1 s.
        CHECK(std::isfinite(s.value) && std::isfinite(s.velocity));
        CHECK(std::abs(s.value) < 10.0f);
    }
}

void TestNonFiniteIsRejectedAndStateKept() {
    SpringState s;
    s.value = 0.5f;
    s.velocity = 2.0f;
    const float nan = std::nanf("");
    CHECK(!s.Step(nan, 0.016f));
    CHECK(!s.Step(1.0f, nan));
    CHECK(!s.Step(1.0f, std::numeric_limits<float>::infinity()));
    SpringParams bad;
    bad.frequency = nan;
    CHECK(!s.Step(1.0f, 0.016f, bad));
    CHECK(Near(s.value, 0.5f) && Near(s.velocity, 2.0f));
    // Estado ja corrompido e limpo em vez de propagar NaN.
    SpringState broken;
    broken.value = nan;
    CHECK(!broken.Step(1.0f, 0.016f));
    CHECK(broken.value == 0.0f && broken.velocity == 0.0f);
}

void TestZeroOrNegativeDtIsNoOp() {
    SpringState s;
    s.value = 0.25f;
    CHECK(s.Step(1.0f, 0.0f));
    CHECK(s.Step(1.0f, -1.0f));
    CHECK(Near(s.value, 0.25f) && s.velocity == 0.0f);
}

void TestFrameRateIndependence() {
    SpringState a, b;
    for (int i = 0; i < 60; ++i) CHECK(a.Step(1.0f, 1.0f / 60.0f));
    for (int i = 0; i < 30; ++i) CHECK(b.Step(1.0f, 1.0f / 30.0f));
    CHECK(Near(a.value, b.value, 2.0e-2f));
}

} // namespace

int main() {
    TestConvergesWithoutOvershootWhenCritical();
    TestUnderdampedOvershoots();
    TestHugeDtDoesNotDiverge();
    TestNonFiniteIsRejectedAndStateKept();
    TestZeroOrNegativeDtIsNoOp();
    TestFrameRateIndependence();
    if (SpriteUiTests::failures != 0) {
        std::fprintf(stderr, "spring: %d failure(s) in %d checks.\n", SpriteUiTests::failures,
                     SpriteUiTests::testsRun);
        return 1;
    }
    std::printf("spring: %d/%d checks passed\n", SpriteUiTests::testsRun, SpriteUiTests::testsRun);
    return 0;
}
