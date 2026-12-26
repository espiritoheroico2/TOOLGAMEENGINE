// assert precisa valer tambem no build Release (ctest roda Release).
#undef NDEBUG
// Regressao do Dropdown SpriteUI: flip para cima perto da borda inferior e clamp dentro da viewport.
#include "SpriteUi/Elements/Dropdown.hpp"

#include <cassert>
#include <string>

namespace {

using namespace ToolEngine::SpriteUi;
using namespace ToolEngine::SpriteUi::Elements;

void SetupDropdown(Dropdown& dd, Rect border, std::size_t count) {
  dd.handle = UIHandle{1, 1};
  dd.border = border;
  dd.rowHeight = 24.f;
  dd.states.focused = true;
  dd.control.options.clear();
  for (std::size_t i = 0; i < count; ++i) {
    dd.control.options.push_back("Option " + std::to_string(i));
  }
}

void testFlipUpNearBottomEdge() {
  Dropdown dd;
  const Rect win{{0.f, 0.f}, {800.f, 300.f}};
  // Botao proximo da borda inferior (y=260, h=28 -> sobram apenas 12 px abaixo): deve virar para cima.
  SetupDropdown(dd, {{100.f, 260.f}, {200.f, 28.f}}, 6);
  const auto ev = dd.KeyPressed(DropdownKey::Down, win);
  assert(ev.opened);
  const Rect pop = dd.Popup();
  assert(pop.position.y >= win.position.y);
  assert(pop.position.y + pop.size.y <= dd.border.position.y + 0.01f);
  assert(pop.size.y == 6.f * 24.f);
}

void testClampInsideViewportAndScrollbarHit() {
  Dropdown dd;
  const Rect win{{0.f, 0.f}, {320.f, 260.f}};
  // Botao perto da borda direita e lista longa (> maxVisibleRows) com barra de rolagem.
  SetupDropdown(dd, {{250.f, 20.f}, {180.f, 28.f}}, 16);
  const auto ev = dd.KeyPressed(DropdownKey::Down, win);
  assert(ev.opened);
  const Rect pop = dd.Popup();
  assert(pop.position.x >= win.position.x);
  assert(pop.position.x + pop.size.x <= win.position.x + win.size.x + 0.01f);
  assert(pop.position.y + pop.size.y <= win.position.y + win.size.y + 0.01f);
  assert(dd.HasScrollbar());

  // Clique na faixa da barra de rolagem nao seleciona nem fecha o dropdown.
  const Rect list = DropdownListRect(dd);
  const DropdownEvents scrollClick = dd.ChooseAt({list.position.x + list.size.x - 4.f, list.position.y + 10.f}, win);
  assert(!scrollClick.closed);
  assert(dd.control.open);

  // Clique fora da scrollbar escolhe a opcao e fecha.
  const DropdownEvents itemClick = dd.ChooseAt({list.position.x + 20.f, list.position.y + 10.f}, win);
  assert(itemClick.closed);
  assert(!dd.control.open);
}

}  // namespace

int main() {
  testFlipUpNearBottomEdge();
  testClampInsideViewportAndScrollbarHit();
  return 0;
}
