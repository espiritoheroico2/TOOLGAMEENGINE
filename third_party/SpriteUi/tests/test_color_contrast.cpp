// Contraste WCAG 2.x (Core/ColorContrast.hpp): razoes conhecidas, simetria e EnsureContrast. Sem janela.
#include "SpriteUi/Core/ColorContrast.hpp"

#include <cmath>
#include <cstdio>

namespace {

using namespace ToolEngine::SpriteUi;

int run = 0;
int failed = 0;

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        ++run;                                                                                               \
        if (!(expr)) {                                                                                       \
            ++failed;                                                                                        \
            std::fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, #expr);                           \
        }                                                                                                    \
    } while (0)

bool Near(float a, float b) {
    return std::fabs(a - b) <= 0.006f;
}

constexpr Vec4 Gray(int v) {
    return {static_cast<float>(v) / 255.0f, static_cast<float>(v) / 255.0f, static_cast<float>(v) / 255.0f, 1.0f};
}

void TestKnownRatios() {
    const Vec4 black = Gray(0);
    const Vec4 white = Gray(255);
    CHECK(Near(ContrastRatio(black, white), 21.00f));
    CHECK(Near(ContrastRatio(white, white), 1.00f));
    CHECK(Near(ContrastRatio(Gray(0x77), white), 4.48f));
    CHECK(Near(ContrastRatio(Gray(0x76), white), 4.54f));
    CHECK(Near(ContrastRatio(Vec4{1.0f, 0.0f, 0.0f, 1.0f}, white), 4.00f));
    CHECK(Near(ContrastRatio(Vec4{0.0f, 0.0f, 1.0f, 1.0f}, white), 8.59f));
    CHECK(Near(RelativeLuminance(white), 1.0f));
    CHECK(ContrastRatio(black, white) == ContrastRatio(white, black));
}

void TestEnsureContrast() {
    const Vec4 bg = Gray(255);
    const Vec4 toward = Gray(0);
    const Vec4 already = Gray(0x20);
    const Vec4 same = EnsureContrast(already, bg, toward, 4.5f);
    CHECK(same.x == already.x && same.y == already.y && same.z == already.z && same.w == already.w);
    const Vec4 fixed = EnsureContrast(Gray(0xC0), bg, toward, 4.5f);
    CHECK(ContrastRatio(fixed, bg) >= 4.5f);
    CHECK(fixed.w == 1.0f);
    // Sem como chegar (alvo igual ao fundo): para depois de 12 passos em vez de girar para sempre.
    const Vec4 stuck = EnsureContrast(Gray(0xC0), bg, bg, 4.5f);
    CHECK(ContrastRatio(stuck, bg) < 4.5f);
}

} // namespace

int main() {
    TestKnownRatios();
    TestEnsureContrast();
    std::printf("color_contrast: %d checks, %d failed\n", run, failed);
    return failed == 0 ? 0 : 1;
}
