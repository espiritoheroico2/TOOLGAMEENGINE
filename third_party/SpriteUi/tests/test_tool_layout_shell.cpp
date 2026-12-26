// Casca 4-zonas (ToolLayoutShell.hpp) e linha de botoes com medicao injetada (ToolbarRowLayout).
#include "SpriteUi/Widgets/ToolLayoutShell.hpp"
#include "SpriteUi/Widgets/Toolbar.hpp"

#include <cstdio>

namespace {

using namespace ToolEngine::SpriteUi;
using namespace ToolEngine::SpriteUi::Widgets;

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

void TestProtectsViewportOnTinyWindow() {
    const ShellLayout normal = ComputeShellLayout({{0.0f, 0.0f}, {1000.0f, 700.0f}}, true);
    CHECK(normal.showLeft && normal.showRight && normal.showBottom && normal.bottomOpen);
    CHECK(normal.viewport.size.x >= 140.0f && normal.viewport.size.y >= 96.0f);

    // Janela estreita (320px): Right encolhe para proteger Viewport; em 280px Right some.
    const ShellLayout narrow = ComputeShellLayout({{0.0f, 0.0f}, {320.0f, 200.0f}}, true);
    CHECK(narrow.showRight && narrow.right.size.x < 228.0f);
    CHECK(narrow.viewport.size.x >= 140.0f && narrow.viewport.size.y >= 96.0f);

    const ShellLayout tiny = ComputeShellLayout({{0.0f, 0.0f}, {280.0f, 200.0f}}, true);
    CHECK(!tiny.showRight);
    CHECK(tiny.viewport.size.x >= 140.0f);
    CHECK(tiny.viewport.size.y >= 96.0f);
}

void TestFitRailBarShrinksButtons() {
    const RailBarMetrics fit = FitRailBar(10, 2, 220.0f);
    CHECK(fit.buttonSize < 28.0f && fit.buttonSize >= fit.minButtonSize);
}

void TestToolbarRowLayoutWithInjectedMeasure() {
    ToolbarRowLayout row({10.0f, 20.0f}, {}, [](std::string_view text, float fontSize) {
        return static_cast<float>(text.size()) * fontSize * 0.5f;
    });
    const ToolbarRowPlacement b1 = row.NextButton("Pivot", true);
    const Rect sep = row.NextSeparator();
    const ToolbarRowPlacement b2 = row.NextButton("Crop", false);

    CHECK(b1.buttonRect.position.x == 10.0f);
    CHECK(b1.iconRect.size.x > 0.0f);
    CHECK(sep.position.x > b1.buttonRect.position.x + b1.buttonRect.size.x);
    CHECK(b2.buttonRect.position.x > sep.position.x);
    CHECK(b2.iconRect.size.x == 0.0f);
}

} // namespace

int main() {
    TestProtectsViewportOnTinyWindow();
    TestFitRailBarShrinksButtons();
    TestToolbarRowLayoutWithInjectedMeasure();

    std::printf("ToolLayoutShell: %d checks, %d failed\n", run, failed);
    return failed == 0 ? 0 : 1;
}
