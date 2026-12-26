// ShapeList, ShapeDrawBuilder (fontScale) e TextLayoutCache (invalidacao e LRU).
#include "SpriteUi/Rendering/ShapeDrawBuilder.hpp"
#include "SpriteUi/Rendering/ShapeList.hpp"
#include "SpriteUi/Text/TextLayoutCache.hpp"

#include <cmath>
#include <cstdio>

namespace {

using namespace ToolEngine::SpriteUi;
using namespace ToolEngine::SpriteUi::Rendering;
using namespace ToolEngine::SpriteUi::Text;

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

void TestShapeListFitAspectAndFadeFrom() {
    const Rect fit = FitAspectRect({{0.0f, 0.0f}, {100.0f, 100.0f}}, {200.0f, 100.0f});
    CHECK(std::fabs(fit.position.x - 0.0f) < 1e-4f);
    CHECK(std::fabs(fit.position.y - 25.0f) < 1e-4f);
    CHECK(std::fabs(fit.size.x - 100.0f) < 1e-4f);
    CHECK(std::fabs(fit.size.y - 50.0f) < 1e-4f);

    ShapeList list;
    list.Line({0.0f, 0.0f}, {20.0f, 0.0f}, 2.0f, PackRgba(255, 0, 0, 200));
    const std::size_t mark = list.Size();
    list.RectFilled({10.0f, 10.0f}, {50.0f, 50.0f}, PackRgba(0, 255, 0, 200), 4.0f);
    list.FadeFrom(mark, 0.5f);

    CHECK((list.Shapes()[0].color >> 24) == 200);
    CHECK((list.Shapes()[1].color >> 24) == 100);
}

void TestShapeDrawBuilderAppliesFontScaleAndClips() {
    ShapeList list;
    list.PushClip({10.0f, 10.0f}, {100.0f, 100.0f});
    list.Panel({10.0f, 10.0f}, {90.0f, 60.0f}, 4.0f, PackRgba(20, 20, 30), PackRgba(60, 60, 80));
    list.CircleFilled({40.0f, 40.0f}, 8.0f, PackRgba(255, 255, 255));
    list.Text({20.0f, 20.0f}, "HP", 12.0f, PackRgba(255, 255, 255));
    list.PopClip();

    ShapeBuildOptions opts;
    opts.owner = UIHandle{1, 1};
    opts.fontScale = 1.5f;
    ShapeBuildOutput out;
    BuildShapeDrawOutput(list, opts, out);

    CHECK(out.clipRects.size() == 1);
    CHECK(!out.items.empty());
    CHECK(out.triBatches.size() == 1 && !out.triBatches[0].indices.empty());
    CHECK(out.textCommands.size() == 1);
    CHECK(std::fabs(out.textCommands[0].scaledFontSize - 18.0f) < 1e-4f);
    CHECK(out.textCommands[0].clipIndex == 0);
}

void TestTextLayoutCacheInvalidatesAndEvicts() {
    TextLayoutCache cache(2);
    cache.SetContext(1.0f, 1);

    int builds = 0;
    auto make = [&]() {
        ++builds;
        TextLayoutResult r;
        r.size = {12.0f, 12.0f};
        return r;
    };

    TextLayoutConfig cfg;
    cfg.fontSize = 12.0f;
    const TextLayoutKey keyA = MakeTextLayoutKey("A", cfg, 1);
    const TextLayoutKey keyB = MakeTextLayoutKey("B", cfg, 1);
    const TextLayoutKey keyC = MakeTextLayoutKey("C", cfg, 1);

    (void)cache.GetOrLayout(keyA, make);
    (void)cache.GetOrLayout(keyA, make);
    CHECK(builds == 1 && cache.Stats().hits == 1 && cache.Stats().misses == 1);

    (void)cache.GetOrLayout(keyB, make);
    (void)cache.GetOrLayout(keyC, make); // evicts A
    CHECK(cache.Size() == 2 && cache.Stats().evictions == 1);

    cache.SetContext(1.25f, 1); // escala mudou: invalida tudo
    CHECK(cache.Size() == 0 && cache.Stats().invalidations == 1);
}

} // namespace

int main() {
    TestShapeListFitAspectAndFadeFrom();
    TestShapeDrawBuilderAppliesFontScaleAndClips();
    TestTextLayoutCacheInvalidatesAndEvicts();

    std::printf("ShapeDrawAndCache: %d checks, %d failed\n", run, failed);
    return failed == 0 ? 0 : 1;
}
