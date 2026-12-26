// assert precisa valer tambem no build Release (ctest roda Release).
#undef NDEBUG
// Reproduz o combo "Game resolution" de SettingsPanel (7 opcoes) para provar que Down+Up na borda abre a lista.
#include "SpriteUi/Elements/Dropdown.hpp"

#include <cassert>

namespace {

using namespace ToolEngine::SpriteUi;
using namespace ToolEngine::SpriteUi::Elements;

void testResolutionDropdownOpensOnClick() {
    Dropdown dd;
    dd.handle = UIHandle{1, 1};
    dd.border = {{220.0f, 180.0f}, {280.0f, 32.0f}};
    dd.control.options = {
        "Match window size (x render scale)",
        "640 x 360",
        "1280 x 720 (HD)",
        "1920 x 1080 (Full HD)",
        "2560 x 1440 (QHD)",
        "3840 x 2160 (4K)",
        "Custom",
    };
    dd.control.selectedIndex = 0;

    const Rect window{{0.0f, 0.0f}, {640.0f, 480.0f}};
    const Vec2 clickPos{dd.border.position.x + 20.0f, dd.border.position.y + 16.0f};

    const DropdownEvents downEv = dd.OnPointer(PointerEvent{PointerPhase::Down, clickPos, 0u, true}, window);
    assert(!downEv.opened);
    assert(!dd.control.open);

    const DropdownEvents upEv = dd.OnPointer(PointerEvent{PointerPhase::Up, clickPos, 0u, true}, window);
    assert(upEv.opened);
    assert(dd.control.open);
    assert(dd.Popup().size.x > 0.0f);
    assert(dd.Popup().size.y > 0.0f);
}

} // namespace

int main() {
    testResolutionDropdownOpensOnClick();
    return 0;
}
