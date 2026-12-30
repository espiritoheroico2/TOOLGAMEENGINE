// Moldura estendida (WindowFrame ?, resize, FitTitle) e WindowChromeHost.
#include "SpriteUi/Widgets/WindowChromeHost.hpp"
#include "SpriteUi/Widgets/WindowFrame.hpp"
#include "SpriteUi/Widgets/WindowFramePaint.hpp"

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

void TestHelpButtonAndResizeBand() {
    WindowFrameMetrics m;
    m.showHelpButton = true;
    m.helpButtonSize = 18.0f;
    m.helpGap = 4.0f;
    m.resizeBand = 6.0f;
    const Rect frame{{100.0f, 100.0f}, {300.0f, 200.0f}};

    const Rect help = WindowFrameHelpRect(frame, m, false);
    CHECK(help.size.x == 18.0f && help.size.y == 18.0f);
    CHECK(WindowFramePartAt(frame, m, false, {help.position.x + 2.0f, help.position.y + 2.0f}) ==
          WindowFramePart::Help);

    const Rect title = WindowFrameTitleRect(frame, m, false);
    CHECK(title.position.x > help.position.x + help.size.x);

    CHECK(WindowFrameResizeEdgeAt(frame, m, {101.0f, 150.0f}) == WindowResizeEdge::Left);
    CHECK(WindowFrameResizeEdgeAt(frame, m, {399.0f, 299.0f}) ==
          (WindowResizeEdge::Right | WindowResizeEdge::Bottom));
    CHECK(WindowFrameResizeEdgeAt(frame, m, {250.0f, 200.0f}) == WindowResizeEdge::None);

    const auto items = BuildWindowFrameItems(UIHandle{1, 1}, frame, m, WindowFrameState{}, WindowFrameColors{},
                                             0.0f, 0);
    CHECK(!items.empty());
}

void TestChromeHostDockFloatMinimizeAndResize() {
    WindowFrameMetrics m;
    m.showHelpButton = true;
    WindowChromeHost host(m);
    const Rect viewport{{0.0f, 0.0f}, {1000.0f, 700.0f}};

    host.Place(viewport, std::nullopt, {400.0f, 240.0f}, 50.0f);
    CHECK(host.Placed() && !host.Docked());
    CHECK(host.FrameRect().size.x == 400.0f && host.FrameRect().size.y == 240.0f);

    // Clique no botao de ajuda.
    const Rect help = host.HelpRect();
    CHECK(host.PointerDown({help.position.x + 2.0f, help.position.y + 2.0f}) == WindowChromeEvent::Help);

    // Minimizar recolhe ao cabecalho.
    const Rect minBtn = WindowFrameButtonRect(host.FrameRect(), host.Metrics(), false, WindowFrameButton::Minimize);
    CHECK(host.PointerDown({minBtn.position.x + 2.0f, minBtn.position.y + 2.0f}) == WindowChromeEvent::Minimize);
    CHECK(host.Minimized() && host.FrameRect().size.y == host.Metrics().headerHeight);
    CHECK(host.PointerDown({minBtn.position.x + 2.0f, minBtn.position.y + 2.0f}) == WindowChromeEvent::Minimize);
    CHECK(!host.Minimized() && host.FrameRect().size.y == 240.0f);

    // Resize pela borda direita.
    const Rect f = host.FrameRect();
    CHECK(host.PointerDown({f.position.x + f.size.x - 1.0f, f.position.y + 100.0f}) == WindowChromeEvent::Resize);
    host.PointerMove({f.position.x + f.size.x + 49.0f, f.position.y + 100.0f}, viewport);
    host.PointerUp();
    CHECK(host.FrameRect().size.x == 450.0f);

    // Dock e FitTitle.
    host.Place(viewport, Rect{{10.0f, 20.0f}, {300.0f, 400.0f}}, {400.0f, 240.0f});
    CHECK(host.Docked());
    host.FitTitle(180.0f);
    CHECK(host.Metrics().tabWidth > 180.0f);
}

void TestEditorHelpInsetAndNoDuplicateBubble() {
    WindowFrameMetrics m;
    m.headerHeight = 30.0f;
    m.showHelpButton = true;
    m.helpButtonSize = 22.0f;
    m.helpGap = 4.0f;
    m.helpLeftInset = 18.0f;
    m.paintHelpBubble = false;
    const Rect frame{{100.0f, 100.0f}, {300.0f, 200.0f}};

    // Com paintHelpBubble = false, BuildWindowFrameItems nao pinta o disco do "?".
    WindowFrameMetrics noHelp = m;
    noHelp.showHelpButton = false;
    const auto withHelp = BuildWindowFrameItems(UIHandle{1, 1}, frame, m, WindowFrameState{}, WindowFrameColors{}, 0.0f, 0);
    const auto withoutHelp = BuildWindowFrameItems(UIHandle{1, 1}, frame, noHelp, WindowFrameState{}, WindowFrameColors{}, 0.0f, 0);
    CHECK(withHelp.size() == withoutHelp.size());

    // Clique no centro do disco (inset 18) devolve Help, e o titulo comeca depois dele.
    const Rect help = WindowFrameHelpRect(frame, m, false);
    CHECK(help.position.x == 118.0f && help.size.x == 22.0f);
    CHECK(WindowFramePartAt(frame, m, false, {help.position.x + 11.0f, help.position.y + 11.0f}) == WindowFramePart::Help);
    const Rect title = WindowFrameTitleRect(frame, m, false);
    CHECK(title.position.x == help.position.x + help.size.x + m.helpGap);

    WindowChromeHost host(m);
    host.Place({{0.0f, 0.0f}, {1000.0f, 700.0f}}, std::nullopt, {300.0f, 200.0f}, 100.0f);
    CHECK(host.HelpRect().position.x == host.FrameRect().position.x + 18.0f);
}

} // namespace

int main() {
    TestHelpButtonAndResizeBand();
    TestChromeHostDockFloatMinimizeAndResize();
    TestEditorHelpInsetAndNoDuplicateBubble();

    std::printf("WindowChromeHost: %d checks, %d failed\n", run, failed);
    return failed == 0 ? 0 : 1;
}
