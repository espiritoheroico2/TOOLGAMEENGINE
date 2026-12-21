// assert precisa valer tambem no build Release (ctest roda Release).
#undef NDEBUG
// Testes unitarios do Dropdown comum (SpriteUI): altura maxima de 12 linhas, busca quando > 12 itens,
// barra de rolagem (roda e arraste) e teclado. Sem janela SDL.
#include "SpriteUi/Elements/Dropdown.hpp"

#include <cassert>
#include <string>
#include <vector>

namespace {

using namespace ToolEngine::SpriteUi;
using namespace ToolEngine::SpriteUi::Elements;

void SetupDropdown(Dropdown& dd, std::size_t count) {
  dd.handle = UIHandle{1, 1};
  dd.border = {{20.f, 20.f}, {200.f, 28.f}};
  dd.rowHeight = 24.f;
  dd.states.focused = true;
  for (std::size_t i = 0; i < count; ++i) {
    dd.control.options.push_back("Item " + std::to_string(i));
  }
}

void testSmallListNoSearch() {
  Dropdown dd;
  SetupDropdown(dd, 8);
  const Rect win{{0.f, 0.f}, {800.f, 600.f}};
  const auto ev = dd.KeyPressed(DropdownKey::Down, win);
  assert(ev.opened);
  assert(!dd.HasSearchBar());
  assert(!dd.HasScrollbar());
  assert(dd.Popup().size.y == 8.f * 24.f);
}

void testLargeListSearchMaxHeightAndScroll() {
  Dropdown dd;
  SetupDropdown(dd, 20);
  DropdownStyle style;
  const Rect win{{0.f, 0.f}, {800.f, 600.f}};
  const auto ev = dd.KeyPressed(DropdownKey::Down, win);
  assert(ev.opened);
  assert(dd.HasSearchBar());
  assert(dd.HasScrollbar());
  // Altura maxima: faixa de busca + 12 linhas.
  assert(dd.Popup().size.y == dd.SearchAreaHeight() + 12.f * dd.rowHeight);

  const Rect sr = DropdownSearchRect(dd, style);
  assert(sr.size.x > 0.f && sr.size.y > 0.f);

  // Roda do mouse rola e prende nos limites.
  dd.ScrollPopup(96.f);
  assert(dd.popupScrollY == 96.f);
  dd.ScrollPopup(99999.f);
  assert(dd.popupScrollY == 8.f * dd.rowHeight);
  dd.ScrollPopup(-99999.f);
  assert(dd.popupScrollY == 0.f);

  // Arraste do polegar da barra de rolagem.
  const Rect thumb = DropdownScrollbarThumbRect(dd, style);
  assert(thumb.size.y > 0.f);
  assert(dd.PopupPointerDown({thumb.position.x + 1.f, thumb.position.y + 1.f}, style));
  assert(dd.ScrollbarDragging());
  assert(dd.PopupPointerMove({thumb.position.x + 1.f, thumb.position.y + 60.f}, style));
  assert(dd.popupScrollY > 0.f);
  assert(dd.PopupPointerUp());
  assert(!dd.ScrollbarDragging());

  // Busca filtra sem fechar; busca sem resultado mantem o popup aberto com a caixa de busca.
  dd.TypeSearch("19");
  dd.Layout(win);
  assert(dd.VisibleCount() == 1);
  assert(dd.VisibleToOriginal(0) == 19);
  assert(!dd.HasScrollbar());

  dd.TypeSearch("zzz");
  dd.Layout(win);
  assert(dd.VisibleCount() == 0);
  assert(dd.Popup().size.y >= dd.SearchAreaHeight());

  dd.BackspaceSearch();
  dd.BackspaceSearch();
  dd.BackspaceSearch();
  dd.Layout(win);
  assert(dd.VisibleCount() == 1);

  const auto items = BuildDropdownPopupItems(dd, style, 0u, 0.9f, 1);
  assert(!items.empty());

  const auto confirm = dd.KeyPressed(DropdownKey::Enter, win);
  assert(confirm.closed);
  assert(confirm.valueChanged);
  assert(dd.control.selectedIndex == 19);
}

}  // namespace

int main() {
  testSmallListNoSearch();
  testLargeListSearchMaxHeightAndScroll();
  return 0;
}
