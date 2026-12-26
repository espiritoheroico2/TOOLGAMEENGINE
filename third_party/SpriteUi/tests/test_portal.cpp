// Portais (Portal.hpp): abrir, fechar, reabrir, ordem das camadas e posicao do popover. Sem janela.
#include "SpriteUi/Widgets/Portal.hpp"

#include <cstdio>
#include <limits>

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

PortalEntry Entry(std::uint32_t index, std::int32_t layer) {
    PortalEntry entry;
    entry.handle = UIHandle{index, 1};
    entry.layer = layer;
    return entry;
}

bool Same(Rect a, float x, float y, float w, float h) {
    return a.position.x == x && a.position.y == y && a.size.x == w && a.size.y == h;
}

void TestOpenCloseAndMissing() {
    PortalManager portals;
    CHECK(portals.Topmost() == nullptr);
    portals.Close(UIHandle{7, 1});                 // fechar o que nunca abriu nao faz nada
    portals.Open(Entry(1, 1000));
    portals.Close(UIHandle{2, 1});
    CHECK(portals.Entries().size() == 1);
    portals.Close(UIHandle{1, 2});                 // mesma posicao, geracao antiga: nao e o mesmo elemento
    CHECK(portals.Entries().size() == 1);
    portals.Close(UIHandle{1, 1});
    CHECK(portals.Entries().empty() && portals.Topmost() == nullptr);
}

void TestLayerOrder() {
    PortalManager portals;
    portals.Open(Entry(1, 2000));
    portals.Open(Entry(2, 1000));
    CHECK(portals.Topmost()->handle.index == 1);   // camada maior vence, mesmo aberta antes
    portals.Open(Entry(3, 2000));
    CHECK(portals.Topmost()->handle.index == 3);   // empate de camada: vence a ultima aberta
    portals.Close(UIHandle{3, 1});
    CHECK(portals.Topmost()->handle.index == 1);
}

void TestReopenReplacesAndMovesToTop() {
    PortalManager portals;
    portals.Open(Entry(1, 1000));
    portals.Open(Entry(2, 1000));
    PortalEntry again = Entry(1, 1000);
    again.size = {50.0f, 60.0f};
    again.open = false;                            // Open sempre abre
    portals.Open(again);
    CHECK(portals.Entries().size() == 2);
    CHECK(portals.Topmost()->handle.index == 1 && portals.Topmost()->size.x == 50.0f && portals.Topmost()->open);
}

void TestPopoverPlacement() {
    const Rect view{{0.0f, 0.0f}, {200.0f, 100.0f}};
    CHECK(Same(ComputeSmartPopoverRect({{10, 10}, {40, 20}}, {60, 30}, view), 10, 30, 60, 30));     // abaixo
    CHECK(Same(ComputeSmartPopoverRect({{10, 70}, {40, 20}}, {60, 30}, view), 10, 40, 60, 30));     // sem espaco: acima
    CHECK(Same(ComputeSmartPopoverRect({{150, 10}, {40, 20}}, {60, 30}, view), 130, 30, 60, 30));   // encosta na direita
    CHECK(Same(ComputeSmartPopoverRect({{-50, 10}, {40, 20}}, {60, 30}, view), 4, 30, 60, 30));     // fora da tela: margem
    CHECK(Same(ComputeSmartPopoverRect({{std::numeric_limits<float>::quiet_NaN(), 0}, {1, 1}}, {1, 1}, view), 0, 0, 0, 0));
}

void TestSubmenuPlacement() {
    const Rect view{{0.0f, 0.0f}, {200.0f, 100.0f}};
    CHECK(Same(ComputeSubmenuRect({{20, 10}, {80, 20}}, {60, 30}, view), 100, 10, 60, 30));    // direita normal
    CHECK(Same(ComputeSubmenuRect({{110, 10}, {80, 20}}, {60, 30}, view), 50, 10, 60, 30));    // estoura direita: vira esquerda
    CHECK(Same(ComputeSubmenuRect({{20, 80}, {80, 20}}, {60, 40}, view), 100, 56, 60, 40));    // clamp vertical com margem 4
    CHECK(Same(ComputeSubmenuRect({{20, -10}, {80, 20}}, {60, 40}, view), 100, 4, 60, 40));    // clamp topo com margem 4
    CHECK(Same(ComputeSubmenuRect({{std::numeric_limits<float>::quiet_NaN(), 0}, {1, 1}}, {1, 1}, view), 0, 0, 0, 0));
}

} // namespace

int main() {
    TestOpenCloseAndMissing();
    TestLayerOrder();
    TestReopenReplacesAndMovesToTop();
    TestPopoverPlacement();
    TestSubmenuPlacement();
    std::printf("portal: %d checks, %d failed\n", run, failed);
    return failed == 0 ? 0 : 1;
}
