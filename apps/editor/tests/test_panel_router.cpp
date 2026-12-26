// Roteamento de paineis: menu aberto bloqueia o Settings; fora das areas registradas, nada muda.
#include "panel_router.hpp"

#include <cstdio>

namespace {

int run = 0;
int failed = 0;

void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) {
    ++failed;
    std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr);
  }
}
#define CHECK(x) Check((x), #x, __LINE__)

using namespace editor::panel_router;
namespace SU = ToolEngine::SpriteUi;

}  // namespace

int main() {
  // Barra do menu no topo, Settings abaixo, popup do menu aberto sobre o Settings.
  {
    PanelRouter r;
    r.beginFrame();
    r.add(kMenuBarHandle, {0.f, 0.f, 800.f, 24.f}, SU::UILayer::Docked);
    r.add(kSettingsHandle, {0.f, 24.f, 800.f, 300.f}, SU::UILayer::Docked);
    CHECK(r.mayReceive(kSettingsHandle, 100.f, 100.f));
    CHECK(r.mayReceive(kMenuBarHandle, 10.f, 10.f));
    CHECK(!r.mayReceive(kSettingsHandle, 10.f, 10.f));          // barra do menu cobre o ponto
    CHECK(r.coveredBySui(10.f, 10.f));

    // Popup aberto: um fundo na camada Popup cobre tudo, e o menu fica acima do fundo.
    r.beginFrame();
    r.add(kMenuBarHandle, {0.f, 0.f, 800.f, 24.f}, SU::UILayer::Docked);
    r.add(kSettingsHandle, {0.f, 24.f, 800.f, 300.f}, SU::UILayer::Docked);
    r.add(kMenuBarHandle, {0.f, 0.f, 800.f, 600.f}, SU::UILayer::Popup);       // fundo de captura
    r.add(kMenuBarHandle, {0.f, 24.f, 200.f, 150.f}, SU::UILayer::Popup);      // lista do menu
    CHECK(!r.mayReceive(kSettingsHandle, 500.f, 100.f));       // clique fora do menu nao chega ao Settings
    CHECK(r.mayReceive(kMenuBarHandle, 100.f, 100.f));         // dentro da lista: o menu recebe
    CHECK(r.mayReceive(kMenuBarHandle, 500.f, 100.f));         // fundo: o menu recebe para fechar-se
  }

  // Fora de qualquer area registrada: ninguem bloqueia (os paineis decidem).
  {
    PanelRouter r;
    r.beginFrame();
    r.add(kSettingsHandle, {0.f, 24.f, 800.f, 300.f}, SU::UILayer::Docked);
    CHECK(!r.coveredBySui(10.f, 500.f));
    CHECK(r.mayReceive(kSettingsHandle, 10.f, 500.f));
  }

  // Area vazia nao e registrada.
  {
    PanelRouter r;
    r.beginFrame();
    r.add(kSettingsHandle, {0.f, 0.f, 0.f, 10.f}, SU::UILayer::Docked);
    CHECK(!r.coveredBySui(5.f, 5.f));
  }

  // Q-208: camadas docked < floating < popup < modal; modal por cima de tudo.
  {
    PanelRouter r;
    r.beginFrame();
    r.add(kHierarchyHandle, {0.f, 0.f, 300.f, 600.f}, SU::UILayer::Docked);
    r.add(kInspectorHandle, {300.f, 0.f, 300.f, 600.f}, SU::UILayer::Docked);
    r.add(kScenesHandle, {100.f, 100.f, 400.f, 200.f}, SU::UILayer::Floating);   // janela solta sobre os dois
    CHECK(r.route(kScenesHandle, Phase::Down, 150.f, 150.f) == Route::Deliver);
    CHECK(r.route(kHierarchyHandle, Phase::Down, 150.f, 150.f) == Route::Skip);   // clique nao vaza para baixo
    CHECK(r.route(kHierarchyHandle, Phase::Move, 150.f, 150.f) == Route::HoverOff);   // hover some sob a janela solta
    CHECK(r.route(kHierarchyHandle, Phase::Down, 50.f, 50.f) == Route::Deliver);   // fora da janela solta: normal
    r.addPopup(kInspectorHandle, {0.f, 0.f, 800.f, 600.f}, {350.f, 50.f, 100.f, 80.f});
    CHECK(r.popupOpen());
    CHECK(r.captureOwner() == kInspectorHandle);
    CHECK(r.route(kScenesHandle, Phase::Down, 150.f, 150.f) == Route::Skip);   // popup captura a tela inteira
    CHECK(r.route(kScenesHandle, Phase::Move, 150.f, 150.f) == Route::HoverOff);
    CHECK(r.route(kInspectorHandle, Phase::Down, 150.f, 150.f) == Route::Deliver);   // clique fora: o dono fecha
    CHECK(r.consumesOutsidePopup(kInspectorHandle, 150.f, 150.f));                   // e ninguem mais o recebe
    CHECK(!r.consumesOutsidePopup(kInspectorHandle, 360.f, 60.f));                   // dentro da lista: normal
    r.addModal(kSettingsHandle, {0.f, 0.f, 800.f, 600.f});
    CHECK(r.captureOwner() == kSettingsHandle);                  // modal vence o popup
    CHECK(r.route(kInspectorHandle, Phase::Down, 360.f, 60.f) == Route::Skip);
    CHECK(r.route(kSettingsHandle, Phase::Down, 360.f, 60.f) == Route::Deliver);

    // Settings com dropdown aberto sobre o Inspector: clique na lista vai ao Settings e nao vaza para o Inspector.
    r.beginFrame();
    r.add(kSettingsHandle, {0.f, 0.f, 300.f, 400.f}, SU::UILayer::Docked);
    r.add(kInspectorHandle, {300.f, 0.f, 400.f, 600.f}, SU::UILayer::Docked);
    r.addPopup(kSettingsHandle, {0.f, 0.f, 800.f, 600.f}, {220.f, 350.f, 200.f, 120.f});
    CHECK(r.route(kSettingsHandle, Phase::Down, 350.f, 400.f) == Route::Deliver);
    CHECK(r.route(kInspectorHandle, Phase::Down, 350.f, 400.f) == Route::Skip);
    CHECK(!r.consumesOutsidePopup(kSettingsHandle, 350.f, 400.f));   // dentro da lista do popup
    CHECK(r.consumesOutsidePopup(kSettingsHandle, 550.f, 100.f));    // fora da lista do popup
  }

  // Q-208: dono do clique recebe mover/soltar mesmo fora da area; os outros nao (hover some).
  {
    PanelRouter r;
    r.beginFrame();
    r.add(kHierarchyHandle, {0.f, 0.f, 300.f, 600.f}, SU::UILayer::Docked);
    r.add(kInspectorHandle, {300.f, 0.f, 300.f, 600.f}, SU::UILayer::Docked);
    CHECK(!r.pressOwner().IsValid());
    r.beginPress(kInspectorHandle);
    CHECK(r.route(kInspectorHandle, Phase::Move, 100.f, 100.f) == Route::Deliver);   // arraste de slider sai do painel
    CHECK(r.route(kInspectorHandle, Phase::Up, 100.f, 100.f) == Route::Deliver);
    CHECK(r.route(kHierarchyHandle, Phase::Move, 100.f, 100.f) == Route::HoverOff);
    CHECK(r.route(kHierarchyHandle, Phase::Up, 100.f, 100.f) == Route::Skip);
    r.endPress();
    CHECK(r.route(kHierarchyHandle, Phase::Move, 100.f, 100.f) == Route::Deliver);
  }

  // Q-208: sem nada registrado no ponto, o painel decide (como antes).
  {
    PanelRouter r;
    r.beginFrame();
    CHECK(r.route(kHierarchyHandle, Phase::Down, 5.f, 5.f) == Route::Deliver);
    CHECK(!r.popupOpen());
  }

  // Q-208/Q-215: dois ponteiros ao mesmo tempo. O dedo 1 segura um clique no painel A (Inspector) enquanto o dedo 2
  // se move sobre o painel B (Hierarchy): cada ponteiro tem o proprio dono e o hover de B nao some por causa do dedo 1.
  {
    PanelRouter r;
    r.beginFrame();
    r.add(kHierarchyHandle, {0.f, 0.f, 300.f, 600.f}, SU::UILayer::Docked);
    r.add(kInspectorHandle, {300.f, 0.f, 300.f, 600.f}, SU::UILayer::Docked);
    const PointerId finger1 = 1, finger2 = 2;
    r.beginPress(kInspectorHandle, finger1);
    CHECK(r.pressOwner(finger1) == kInspectorHandle);
    CHECK(!r.pressOwner(finger2).IsValid() && !r.pressOwner(kMousePointer).IsValid());
    // dedo 1 arrasta para cima do painel B: ainda e do A
    CHECK(r.route(kInspectorHandle, Phase::Move, 100.f, 100.f, finger1) == Route::Deliver);
    CHECK(r.route(kHierarchyHandle, Phase::Move, 100.f, 100.f, finger1) == Route::HoverOff);
    // dedo 2 se move sobre B: B recebe, A nao
    CHECK(r.route(kHierarchyHandle, Phase::Move, 100.f, 100.f, finger2) == Route::Deliver);
    CHECK(r.route(kInspectorHandle, Phase::Move, 100.f, 100.f, finger2) == Route::HoverOff);
    // dedo 2 toca B e segura: dois donos ao mesmo tempo
    r.beginPress(kHierarchyHandle, finger2);
    CHECK(r.pressOwner(finger1) == kInspectorHandle && r.pressOwner(finger2) == kHierarchyHandle);
    // soltar o dedo 1 nao solta o 2
    r.endPress(finger1);
    CHECK(!r.pressOwner(finger1).IsValid() && r.pressOwner(finger2) == kHierarchyHandle);
    CHECK(r.route(kHierarchyHandle, Phase::Up, 500.f, 500.f, finger2) == Route::Deliver);
    // o mouse (id 0) segue a regra de camadas, sem dono
    CHECK(r.route(kInspectorHandle, Phase::Down, 400.f, 100.f, kMousePointer) == Route::Deliver);
    r.endPress(finger2);
    CHECK(r.route(kInspectorHandle, Phase::Move, 100.f, 100.f, finger2) == Route::HoverOff);
  }

  // Processo 037: menu de contexto do Assets como Popup e janelas com moldura em Floating/zRank.
  {
    PanelRouter r;
    r.beginFrame();
    r.add(kAssetsHandle, {0.f, 500.f, 800.f, 220.f}, SU::UILayer::Docked, 0.f);
    r.add(kInspectorHandle, {500.f, 0.f, 300.f, 500.f}, SU::UILayer::Docked, 0.f);
    r.addPopup(kAssetsHandle, {0.f, 0.f, 800.f, 720.f}, {520.f, 430.f, 152.f, 128.f});
    CHECK(r.captureOwner() == kAssetsHandle);
    CHECK(r.route(kAssetsHandle, Phase::Down, 540.f, 450.f) == Route::Deliver);
    CHECK(r.route(kInspectorHandle, Phase::Down, 540.f, 450.f) == Route::Skip);
    CHECK(!r.consumesOutsidePopup(kAssetsHandle, 540.f, 450.f));
    CHECK(r.consumesOutsidePopup(kAssetsHandle, 100.f, 100.f));

    r.beginFrame();
    const SU::UIHandle framedDock{9001, 1};
    const SU::UIHandle framedFloat{9002, 1};
    r.add(framedDock, {100.f, 100.f, 300.f, 300.f}, SU::UILayer::Docked, 0.f);
    r.add(framedFloat, {150.f, 150.f, 300.f, 300.f}, SU::UILayer::Floating, 5.f);
    CHECK(r.route(framedFloat, Phase::Down, 200.f, 200.f) == Route::Deliver);
    CHECK(r.route(framedDock, Phase::Down, 200.f, 200.f) == Route::Skip);
  }

  std::printf("panel router: %d/%d checks passed\n", run - failed, run);
  return failed == 0 ? 0 : 1;
}
