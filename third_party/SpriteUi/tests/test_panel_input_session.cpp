// Sessao de roteamento de paineis (PanelInputSession.hpp): camadas, popups, modais e multi-toque.
#include "SpriteUi/Input/PanelInputSession.hpp"

#include <cstdio>
#include <limits>

namespace {

using namespace ToolEngine::SpriteUi;
using namespace ToolEngine::SpriteUi::Input;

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

constexpr UIHandle kPanelA{1, 1};
constexpr UIHandle kPanelB{2, 1};
constexpr UIHandle kPopup{3, 1};
constexpr UIHandle kModal{4, 1};

void TestOverlapAndUncoveredAreas() {
    PanelInputSession session;
    session.BeginFrame();
    session.Add(kPanelA, {{0.0f, 0.0f}, {200.0f, 200.0f}}, UILayer::Docked);
    session.Add(kPanelB, {{100.0f, 50.0f}, {150.0f, 150.0f}}, UILayer::Floating);

    CHECK(session.MayReceive(kPanelA, {20.0f, 20.0f}));
    CHECK(!session.MayReceive(kPanelB, {20.0f, 20.0f}));
    CHECK(session.MayReceive(kPanelB, {150.0f, 100.0f}));
    CHECK(!session.MayReceive(kPanelA, {150.0f, 100.0f}));

    // Ponto fora de qualquer painel registrado fica livre para os paineis decidirem.
    CHECK(!session.CoveredByAny({400.0f, 400.0f}));
    CHECK(session.MayReceive(kPanelA, {400.0f, 400.0f}));
    CHECK(session.CoveredByAny({150.0f, 100.0f}));
}

void TestModalBlocksPopupAndHoverOff() {
    PanelInputSession session;
    session.BeginFrame();
    session.Add(kPanelA, {{0.0f, 0.0f}, {800.0f, 600.0f}}, UILayer::Docked);
    session.AddPopup(kPopup, {{0.0f, 0.0f}, {800.0f, 600.0f}}, {{100.0f, 100.0f}, {160.0f, 120.0f}});

    CHECK(session.PopupOpen());
    CHECK(session.CaptureOwner() == kPopup);
    CHECK(!session.ConsumesOutsidePopup(kPopup, {120.0f, 120.0f})); // dentro da lista
    CHECK(session.ConsumesOutsidePopup(kPopup, {20.0f, 20.0f}));    // no fundo de captura
    CHECK(session.Route(kPanelA, PanelPointerPhase::Move, {20.0f, 20.0f}) == PanelRouteDecision::HoverOff);
    CHECK(session.Route(kPanelA, PanelPointerPhase::Down, {20.0f, 20.0f}) == PanelRouteDecision::Skip);

    // Modal registrado depois (ou com zOrder maior) assume a captura acima do popup.
    session.AddModal(kModal, {{0.0f, 0.0f}, {800.0f, 600.0f}});
    CHECK(session.CaptureOwner() == kModal);
    CHECK(!session.ConsumesOutsidePopup(kPopup, {20.0f, 20.0f}));
    CHECK(session.Route(kPopup, PanelPointerPhase::Move, {120.0f, 120.0f}) == PanelRouteDecision::HoverOff);
    CHECK(session.Route(kModal, PanelPointerPhase::Down, {120.0f, 120.0f}) == PanelRouteDecision::Deliver);
}

void TestMultiPointerCaptureIsolation() {
    PanelInputSession session;
    session.BeginFrame();
    session.Add(kPanelA, {{0.0f, 0.0f}, {200.0f, 200.0f}}, UILayer::Docked);
    session.Add(kPanelB, {{200.0f, 0.0f}, {200.0f, 200.0f}}, UILayer::Docked);

    constexpr PointerId kFinger1 = 101;
    constexpr PointerId kFinger2 = 202;
    session.BeginPress(kPanelA, kFinger1);
    session.BeginPress(kPanelB, kFinger2);

    // Dedo 1 arrastou sobre o painel B, mas continua preso ao painel A.
    CHECK(session.Route(kPanelA, PanelPointerPhase::Move, {250.0f, 50.0f}, kFinger1) == PanelRouteDecision::Deliver);
    CHECK(session.Route(kPanelB, PanelPointerPhase::Move, {250.0f, 50.0f}, kFinger1) == PanelRouteDecision::HoverOff);
    // Dedo 2 continua preso ao painel B mesmo sobre o painel A.
    CHECK(session.Route(kPanelB, PanelPointerPhase::Up, {50.0f, 50.0f}, kFinger2) == PanelRouteDecision::Deliver);

    session.EndPress(kFinger1);
    CHECK(!session.PressOwner(kFinger1).IsValid());
    CHECK(session.PressOwner(kFinger2) == kPanelB);
    session.EndPress(kFinger2);
}

void TestInvalidGeometryIsIgnored() {
    PanelInputSession session;
    session.BeginFrame();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    session.Add(UIHandle{}, {{0.0f, 0.0f}, {100.0f, 100.0f}}, UILayer::Docked);
    session.Add(kPanelA, {{0.0f, 0.0f}, {0.0f, 100.0f}}, UILayer::Docked);
    session.Add(kPanelA, {{nan, 0.0f}, {100.0f, 100.0f}}, UILayer::Docked);
    CHECK(!session.CoveredByAny({10.0f, 10.0f}));
    CHECK(!session.PopupOpen());
}

} // namespace

int main() {
    TestOverlapAndUncoveredAreas();
    TestModalBlocksPopupAndHoverOff();
    TestMultiPointerCaptureIsolation();
    TestInvalidGeometryIsIgnored();

    std::printf("PanelInputSession: %d checks, %d failed\n", run, failed);
    return failed == 0 ? 0 : 1;
}
