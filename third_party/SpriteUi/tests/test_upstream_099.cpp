// Testes standalone do Processo 099 (7 melhorias upstream em third_party/SpriteUi/).
#include "SpriteUi/Elements/Dropdown.hpp"
#include "SpriteUi/Elements/PointerGuard.hpp"
#include "SpriteUi/Elements/Window.hpp"
#include "SpriteUi/Layout/Layout.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Widgets/DragDrop.hpp"
#include "SpriteUi/Widgets/ScrollBar.hpp"
#include "SpriteUi/Widgets/Tooltip.hpp"

#include <cmath>
#include <cstdio>
#include <limits>

namespace {

using namespace ToolEngine::SpriteUi;
using namespace ToolEngine::SpriteUi::Elements;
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
    } while (0)

bool Near(float a, float b) {
    return std::fabs(a - b) <= 1.0e-4f;
}

void TestDropdownPopupGuard() {
    Dropdown dd;
    dd.border = {{0, 20}, {200, 30}};
    dd.control.options = {"A", "B", "C"};
    const Rect win{{0, 0}, {300, 300}};
    CHECK(!dd.PointInPopup({10, 60}));

    PointerEvent down{PointerPhase::Down, {10, 25}, true, 1};
    PointerEvent up{PointerPhase::Up, {10, 25}, true, 1};
    (void)dd.OnPointer(down, win);
    const DropdownEvents opened = dd.OnPointer(up, win);
    CHECK(opened.opened && dd.control.open);
    CHECK(dd.PointInPopup({10, 60}));
    CHECK(!dd.PointInPopup({250, 250}));
    (void)dd.CloseOutside();
    CHECK(!dd.control.open && !dd.PointInPopup({10, 60}));
}

void TestPointerGuard() {
    PointerGuardState s;
    ObserveLeftButton(s, true);
    CHECK(!ReleaseMissed(s, true, false, false));   // ainda pressionado no host
    CHECK(!ReleaseMissed(s, false, true, false));   // script ativo nao libera
    CHECK(!ReleaseMissed(s, false, false, true));   // BUTTON_UP na fila evita duplicar
    CHECK(s.leftHeld);
    CHECK(ReleaseMissed(s, false, false, false));   // soltura perdida detectada
    CHECK(!s.leftHeld);
    CHECK(!ReleaseMissed(s, false, false, false));  // idempotente
}

void TestDragDropListReorder() {
    ListDragReorderState st;
    BeginListDragReorder(st, 1, {20.0f, 35.0f});
    UpdateListDragReorder(st, {20.0f, 38.0f}, 10.0f, 20.0f, 4);   // < 5 px: nao arrasta
    CHECK(!st.dragging);
    UpdateListDragReorder(st, {20.0f, 65.0f}, 10.0f, 20.0f, 4);   // >= 5 px: arrasta
    CHECK(st.dragging && st.dropIndex == 3);
    CHECK(ComputeListDropIndex(-50.0f, 10.0f, 20.0f, 4) == 0);
    CHECK(ComputeListDropIndex(500.0f, 10.0f, 20.0f, 4) == 4);

    const Rendering::UIRenderItem line = BuildDropIndicatorLine(
        UIHandle{1}, Rect{{0.0f, 10.0f}, {180.0f, 80.0f}}, st.dropIndex, 20.0f, {1, 1, 1, 1});
    CHECK(Near(line.layout.resolvedSize.y, 2.0f));
    CHECK(Near(line.layout.resolvedPosition.y, 69.0f));
    const auto res = FinishListDragReorder(st);
    CHECK(res.has_value() && res->first == 1 && res->second == 3 && !st.armed);
}

void TestComputeScrollBounds() {
    const ScrollBounds fit = ComputeScrollBounds(100.0f, 200.0f, 50.0f);
    CHECK(Near(fit.maxScroll, 0.0f) && Near(fit.clamped, 0.0f) && Near(fit.thumbFrac, 1.0f));

    const ScrollBounds neg = ComputeScrollBounds(400.0f, 100.0f, -20.0f);
    CHECK(Near(neg.maxScroll, 300.0f) && Near(neg.clamped, 0.0f) && Near(neg.thumbFrac, 0.25f) && Near(neg.thumbPos, 0.0f));

    const ScrollBounds over = ComputeScrollBounds(400.0f, 100.0f, 999.0f);
    CHECK(Near(over.clamped, 300.0f) && Near(over.thumbPos, 0.75f));

    const ScrollBounds tiny = ComputeScrollBounds(5000.0f, 50.0f, 0.0f, 0.1f);
    CHECK(Near(tiny.thumbFrac, 0.1f));
}

void TestLayoutAnchor9() {
    const Rect tl = ResolveAnchoredRect(800.0f, 600.0f, 16.0f, Anchor9::TopLeft, 4.0f, 2.0f, 100.0f, 40.0f);
    CHECK(Near(tl.position.x, 20.0f) && Near(tl.position.y, 18.0f));

    const Rect mc = ResolveAnchoredRect(800.0f, 600.0f, 0.0f, Anchor9::MiddleCenter, 0.0f, 0.0f, 100.0f, 40.0f);
    CHECK(Near(mc.position.x, 350.0f) && Near(mc.position.y, 280.0f));

    const Rect br = ResolveAnchoredRect(800.0f, 600.0f, 10.0f, Anchor9::BottomRight, -5.0f, -5.0f, 100.0f, 40.0f);
    CHECK(Near(br.position.x, 685.0f) && Near(br.position.y, 545.0f));

    const Rect bigMargin = ResolveAnchoredRect(200.0f, 100.0f, 150.0f, Anchor9::MiddleCenter, 0.0f, 0.0f, 20.0f, 20.0f);
    CHECK(Near(bigMargin.position.x, 90.0f) && Near(bigMargin.position.y, 40.0f));

    const Rect bad = ResolveAnchoredRect(std::numeric_limits<float>::quiet_NaN(), 100.0f, 0.0f, Anchor9::TopLeft, 0.0f, 0.0f, 10.0f, 10.0f);
    CHECK(Near(bad.size.x, 0.0f) && Near(bad.size.y, 0.0f));
}

void TestTooltipMoveSlopAndSuppress() {
    TooltipControl tt({0.5f, 3.0f, {12.0f, 16.0f}});
    tt.Enter(1, {10.0f, 10.0f}, 0.0f);
    tt.Enter(1, {12.0f, 11.0f}, 0.4f);   // <= 3 px: nao reinicia o atraso
    CHECK(tt.Visible(0.5f));

    tt.Leave();
    tt.Enter(2, {10.0f, 10.0f}, 1.0f);
    tt.Enter(2, {20.0f, 10.0f}, 1.4f);   // > 3 px antes de aparecer: reinicia para 1.4 + 0.5 = 1.9
    CHECK(!tt.Visible(1.6f));
    CHECK(tt.Visible(1.9f));

    tt.Suppress(true);
    CHECK(!tt.HasTarget() && !tt.Visible(2.0f));
    tt.Enter(2, {20.0f, 10.0f}, 2.1f);   // suprimido: nao arma timer
    CHECK(!tt.HasTarget());
    tt.Suppress(false);
    tt.Enter(2, {20.0f, 10.0f}, 2.2f);
    CHECK(tt.HasTarget() && tt.Visible(2.7f));
}

void TestWindowTitleBarInnerRadius() {
    Window w;
    w.handle = UIHandle{7};
    w.border = {{0.0f, 0.0f}, {300.0f, 200.0f}};
    w.titleBarHeight = 28.0f;
    WindowStyle s;
    s.cornerRadius = 8.0f;
    s.borderWidth = 2.0f;
    const auto items = BuildWindowItems(w, s, 0.0f, 1, 0, 0);
    CHECK(items.size() >= 2);
    CHECK(Near(items[1].cornerRadius, 6.0f));

    s.cornerRadius = 1.0f;
    s.borderWidth = 4.0f;
    const auto clamped = BuildWindowItems(w, s, 0.0f, 1, 0, 0);
    CHECK(clamped.size() >= 2 && Near(clamped[1].cornerRadius, 0.0f));
}

void TestSelectiveExtractionTarget() {
    Rendering::UIRenderItem item{};
    item.handle = UIHandle{42, 1};
    item.layout.resolvedPosition = {10.0f, 20.0f};
    item.layout.resolvedSize = {120.0f, 40.0f};
    item.layout.visible = true;
    item.tintPremultipliedLinear = {1.0f, 1.0f, 1.0f, 1.0f};
    item.clipIndex = Rendering::NoClipIndex;
    item.visible = true;

    const std::vector<Rendering::UIRenderItem> items{item};
    const Rendering::RenderExtractor extractor;
    Rendering::FramePacket packet;
    Rendering::ExtractionStats stats{};

    extractor.BuildInto(packet, 1, items, &stats, {}, nullptr, Rendering::ExtractionTarget::Both);
    CHECK(packet.instances.size() == 1 && packet.uberPrimitives.size() == 1);
    CHECK(stats.submittedItems == 1 && Rendering::IsFramePacketValid(packet));

    extractor.BuildInto(packet, 2, items, &stats, {}, nullptr, Rendering::ExtractionTarget::UberPrimitives);
    CHECK(packet.instances.empty() && !packet.uberPrimitives.empty());
    CHECK(packet.uberPrimitives.size() == 1 && stats.submittedItems == 1);
    CHECK(Rendering::IsFramePacketValid(packet));

    extractor.BuildInto(packet, 3, items, &stats, {}, nullptr, Rendering::ExtractionTarget::LegacyInstances);
    CHECK(!packet.instances.empty() && packet.uberPrimitives.empty());
    CHECK(packet.instances.size() == 1 && stats.submittedItems == 1);
    CHECK(Rendering::IsFramePacketValid(packet));
}

} // namespace

int main() {
    TestDropdownPopupGuard();
    TestPointerGuard();
    TestDragDropListReorder();
    TestComputeScrollBounds();
    TestLayoutAnchor9();
    TestTooltipMoveSlopAndSuppress();
    TestWindowTitleBarInnerRadius();
    TestSelectiveExtractionTarget();
    std::printf("SpriteUI Upstream 099 tests: %d checks, %d falhas\n", run, failed);
    return failed ? 1 : 0;
}
