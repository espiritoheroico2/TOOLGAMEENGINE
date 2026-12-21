// Barra de ferramentas (Toolbar.hpp): orientacao horizontal e vertical, selecao exclusiva,
// itens desabilitados, hit-test, interacao de ponteiro e geracao de UIRenderItem. Sem janela.
#include "SpriteUi/Widgets/Toolbar.hpp"

#include <cmath>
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
    } while (0)

bool Near(float a, float b, float eps = 1.0e-3f) {
    return std::fabs(a - b) <= eps;
}

std::vector<ToolbarItem> MakeSampleItems() {
    return {
        {"pencil", "Pencil", "B", std::nullopt, 0, false, false},
        {"eraser", "Eraser", "E", std::nullopt, 0, false, false},
        {"fill", "Fill", "G", std::nullopt, 1, false, false},
        {"locked", "Locked", "X", std::nullopt, 1, true, false},
    };
}

void TestHorizontalAndVerticalLayout() {
    ToolbarControl toolbar;
    toolbar.SetItems(MakeSampleItems());

    ToolbarStyle style;
    style.padding = 4.0f;
    style.gap = 4.0f;
    style.itemWidth = 32.0f;
    style.itemHeight = 32.0f;
    style.separatorThickness = 2.0f;

    toolbar.orientation = ToolbarOrientation::Horizontal;
    const ToolbarLayout horiz = LayoutToolbar(Rect{{10.0f, 20.0f}, {300.0f, 40.0f}}, toolbar, style);
    CHECK(horiz.itemRects.size() == 4);
    CHECK(horiz.separatorRects.size() == 1); // separador entre grupo 0 e grupo 1
    CHECK(Near(horiz.itemRects[0].position.x, 14.0f));
    CHECK(horiz.itemRects[1].position.x > horiz.itemRects[0].Max().x);
    CHECK(horiz.separatorRects[0].position.x > horiz.itemRects[1].Max().x);
    CHECK(horiz.itemRects[2].position.x > horiz.separatorRects[0].Max().x);

    toolbar.orientation = ToolbarOrientation::Vertical;
    const ToolbarLayout vert = LayoutToolbar(Rect{{10.0f, 20.0f}, {40.0f, 300.0f}}, toolbar, style);
    CHECK(vert.itemRects.size() == 4);
    CHECK(vert.separatorRects.size() == 1);
    CHECK(Near(vert.itemRects[0].position.y, 24.0f));
    CHECK(vert.itemRects[1].position.y > vert.itemRects[0].Max().y);
    CHECK(vert.separatorRects[0].position.y > vert.itemRects[1].Max().y);
    CHECK(vert.itemRects[2].position.y > vert.separatorRects[0].Max().y);
}

void TestExclusiveSelectionAndDisabledItems() {
    ToolbarControl toolbar;
    toolbar.SetItems(MakeSampleItems());

    std::size_t callbackCount = 0;
    std::string lastId;
    toolbar.onSelect = [&](std::size_t, const ToolbarItem& item) {
        ++callbackCount;
        lastId = item.id;
    };

    CHECK(toolbar.ActiveIndex() == NoControlIndex);
    CHECK(toolbar.Select(0));
    CHECK(toolbar.ActiveIndex() == 0);
    CHECK(toolbar.ActiveItem() != nullptr && toolbar.ActiveItem()->id == "pencil");
    CHECK(callbackCount == 1 && lastId == "pencil");

    // Selecionar o mesmo item nao dispara mudanca.
    CHECK(!toolbar.Select(0));
    CHECK(callbackCount == 1);

    // Selecao por ID e exclusiva.
    CHECK(toolbar.SelectById("fill"));
    CHECK(toolbar.ActiveIndex() == 2);
    CHECK(!toolbar.IsActive(0));
    CHECK(toolbar.IsActive(2));
    CHECK(callbackCount == 2 && lastId == "fill");

    // Item desabilitado e indice invalido sao ignorados.
    CHECK(!toolbar.Select(3));
    CHECK(!toolbar.Select(99));
    CHECK(toolbar.ActiveIndex() == 2);

    // Desabilitar o item ativo limpa a selecao.
    CHECK(toolbar.SetItemDisabled(2, true));
    CHECK(toolbar.ActiveIndex() == NoControlIndex);
    CHECK(toolbar.ItemState(2) == ControlState::Disabled);
}

void TestHitTestAndPointerInteraction() {
    ToolbarControl toolbar;
    toolbar.SetItems(MakeSampleItems());
    const ToolbarLayout layout = LayoutToolbar(Rect{{0.0f, 0.0f}, {260.0f, 44.0f}}, toolbar);

    const Vec2 center0{layout.itemRects[0].position.x + 10.0f, layout.itemRects[0].position.y + 10.0f};
    const Vec2 center1{layout.itemRects[1].position.x + 10.0f, layout.itemRects[1].position.y + 10.0f};
    const Vec2 center3{layout.itemRects[3].position.x + 10.0f, layout.itemRects[3].position.y + 10.0f};
    CHECK(toolbar.HitTest(center0, layout) == 0);
    CHECK(toolbar.HitTest(center3, layout) == 3);
    CHECK(toolbar.HitTest({-5.0f, -5.0f}, layout) == NoControlIndex);
    CHECK(toolbar.HitTest({NAN, 10.0f}, layout) == NoControlIndex);

    // Hover -> Down -> Up seleciona item 1.
    (void)toolbar.OnPointer({Elements::PointerPhase::Move, center1, 0, true}, layout);
    CHECK(toolbar.HoveredIndex() == 1);
    CHECK(toolbar.ItemState(1) == ControlState::Hover);

    auto res = toolbar.OnPointer({Elements::PointerPhase::Down, center1, 0, true}, layout);
    CHECK(res.consumed);
    CHECK(toolbar.PressedIndex() == 1);
    CHECK(toolbar.ItemState(1) == ControlState::Pressed);

    res = toolbar.OnPointer({Elements::PointerPhase::Up, center1, 0, true}, layout);
    CHECK(res.consumed && res.selectionChanged && res.clickedIndex == 1);
    CHECK(toolbar.ActiveIndex() == 1);
    CHECK(toolbar.PressedIndex() == NoControlIndex);

    // Soltar fora do item pressionado nao seleciona.
    (void)toolbar.OnPointer({Elements::PointerPhase::Down, center0, 0, true}, layout);
    res = toolbar.OnPointer({Elements::PointerPhase::Up, {500.0f, 500.0f}, 0, false}, layout);
    CHECK(res.consumed && !res.selectionChanged);
    CHECK(toolbar.ActiveIndex() == 1);

    // Clique em item desabilitado e ignorado.
    res = toolbar.OnPointer({Elements::PointerPhase::Down, center3, 0, true}, layout);
    CHECK(!res.consumed);
    res = toolbar.OnPointer({Elements::PointerPhase::Up, center3, 0, true}, layout);
    CHECK(!res.selectionChanged);
    CHECK(toolbar.ActiveIndex() == 1);

    // Toolbar desabilitada ignora tudo.
    toolbar.disabled = true;
    res = toolbar.OnPointer({Elements::PointerPhase::Down, center0, 0, true}, layout);
    CHECK(!res.consumed);
}

void TestBuildToolbarItems() {
    ToolbarControl toolbar;
    auto items = MakeSampleItems();
    Rendering::UIIcon icon;
    icon.sourceSize = {16.0f, 16.0f};
    items[0].icon = icon;
    toolbar.SetItems(std::move(items));
    (void)toolbar.Select(0);

    const ToolbarLayout layout = LayoutToolbar(Rect{{0.0f, 0.0f}, {260.0f, 44.0f}}, toolbar);
    const UIHandle owner{1, 1};
    const auto first = BuildToolbarItems(toolbar, layout, owner, ToolbarStyle{}, 0.0f, 0);
    const auto second = BuildToolbarItems(toolbar, layout, owner, ToolbarStyle{}, 0.0f, 0);
    CHECK(!first.empty());
    CHECK(first.size() == second.size());

    bool anyNonFinite = false;
    bool hasIconItem = false;
    for (const auto& item : first) {
        if (!IsFinite(item.layout.resolvedPosition) || !IsFinite(item.layout.resolvedSize)) anyNonFinite = true;
        if (item.flags == 0 && item.layout.resolvedSize.x < 30.0f && item.layout.resolvedSize.y < 30.0f) {
            hasIconItem = true;
        }
    }
    CHECK(!anyNonFinite);
    CHECK(hasIconItem);
}

} // namespace

int main() {
    TestHorizontalAndVerticalLayout();
    TestExclusiveSelectionAndDisabledItems();
    TestHitTestAndPointerInteraction();
    TestBuildToolbarItems();

    std::printf("toolbar: %d checks, %d failed\n", run, failed);
    return failed == 0 ? 0 : 1;
}
