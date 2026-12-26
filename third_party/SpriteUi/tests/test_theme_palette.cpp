// Paletas, fade suave, contraste WCAG AA e escala composta (ThemePalette.hpp, UIScale.hpp).
#include "SpriteUi/Core/ThemePalette.hpp"
#include "SpriteUi/Text/UIScale.hpp"

#include <cmath>
#include <cstdio>
#include <limits>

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
    } while (false)

void TestPresetsContrastAndThemeColors() {
    for (const Palette& preset : kPresetPalettes) {
        const ThemeColors colors = ThemeColors::From(preset);
        CHECK(ContrastRatio(colors.text, colors.panel) >= 4.5f);
        CHECK(ContrastRatio(colors.toggleOnText, colors.toggleOn) >= 4.5f);
    }

    const ThemeTokens linear = ToLinearPremultiplied(kPresetPalettes[0]);
    CHECK(linear.surface0.w == 1.0f);
    CHECK(linear.surface0.x < kPresetPalettes[0].panel.x); // linear < sRGB para valores em (0, 1)
}

void TestCustomPaletteAndSignature() {
    CustomPalette custom = MakeDefaultCustomPalette();
    const std::uint64_t sig0 = PaletteSignature(ToPalette(custom));
    custom.base[3] = {0.95f, 0.45f, 0.15f, 1.0f};
    DeriveCustomTokens(custom);
    const std::uint64_t sig1 = PaletteSignature(ToPalette(custom));
    CHECK(sig0 != sig1);
}

void TestPaletteFadeConverges() {
    PaletteFadeState fade;
    fade.duration = 0.2f;
    SetPaletteTarget(fade, kPresetPalettes[0]);
    CHECK(fade.t == 1.0f);

    SetPaletteTarget(fade, kPresetPalettes[2]);
    CHECK(fade.t == 0.0f);
    CHECK(TickPaletteFade(fade, 0.1f));
    const Palette mid = SamplePaletteFade(fade);
    CHECK(mid.panel.x > kPresetPalettes[0].panel.x && mid.panel.x < kPresetPalettes[2].panel.x);

    CHECK(!TickPaletteFade(fade, 0.2f));
    CHECK(fade.t == 1.0f);
    CHECK(SamePalette(SamplePaletteFade(fade), kPresetPalettes[2]));
}

void TestComposedScaleAndTypography() {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(std::fabs(Text::ComposedUIScale(1.25f, 1.2f) - 1.5f) < 1e-4f);
    CHECK(Text::ComposedUIScale(nan, -2.0f) == 1.0f);
    CHECK(Text::ComposedUIScale(10.0f, 2.0f) == Text::kMaxUIScale);

    const Text::UITypographyMetrics scaled = Text::ScaleTypography(1.5f);
    CHECK(std::fabs(scaled.barHeight - 48.0f) < 1e-4f);
    CHECK(std::fabs(scaled.body - 18.0f) < 1e-4f);
}

} // namespace

int main() {
    TestPresetsContrastAndThemeColors();
    TestCustomPaletteAndSignature();
    TestPaletteFadeConverges();
    TestComposedScaleAndTypography();

    std::printf("ThemePalette: %d checks, %d failed\n", run, failed);
    return failed == 0 ? 0 : 1;
}
