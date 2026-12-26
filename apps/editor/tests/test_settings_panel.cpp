// assert precisa valer tambem no build Release (ctest roda Release).
#undef NDEBUG
// Regressao headless do SettingsPanel (window_ == nullptr): fallback de viewport e clique em opcao de dropdown
// fora de rect_ (Down + Up) sem fechar por !inside(x, y).
#include "settings_panel.hpp"

#include <cassert>

namespace {

using SettingsPanel = editor::settings_panel::SettingsPanel;
namespace sc = editor::settings_changes;

SDL_Event mouseBtn(std::uint32_t type, float x, float y) {
  SDL_Event e{};
  e.type = type;
  e.button.button = SDL_BUTTON_LEFT;
  e.button.x = x;
  e.button.y = y;
  return e;
}

}  // namespace

int main() {
  sui::TextAtlasSet text;
  text.load("", 1.f);
  sui::SpriteUiSdlRenderer sdl;
  SettingsPanel panel{text, sdl};

  sc::Values v;
  v.tab = 0;   // Graphics and API (tem combo resolution)
  v.resolution = 0;

  // Painel pequeno: lista do combo se estende alem da borda inferior de rect_.
  const sui::Box rect{40.f, 40.f, 360.f, 180.f};
  sc::Requests out;
  panel.draw(nullptr, rect, true, v, out);

  // Abre o combo de resolucao pelo botao (Down + Up dentro de rect_).
  const auto& dd = panel.resolutionDropdown();
  const float bx = rect.x + dd.border.position.x + 20.f;
  const float by = rect.y + dd.border.position.y + dd.border.size.y * 0.5f;
  assert(panel.handleEvent(mouseBtn(SDL_EVENT_MOUSE_BUTTON_DOWN, bx, by)));
  assert(panel.handleEvent(mouseBtn(SDL_EVENT_MOUSE_BUTTON_UP, bx, by)));
  assert(panel.overlayOpen());
  assert(dd.control.open);

  const sui::Box pop = panel.popupBox();
  assert(pop.w > 0.f && pop.h > 0.f);
  // Escolhe um ponto na ultima linha da lista que caia fora de rect_ (se a lista passar da borda inferior)
  // ou dentro da lista aberta, garantindo que Down + Up seleciona sem fechar por !inside.
  const float optX = pop.x + 20.f;
  const float optY = pop.y + pop.h - 10.f;
  assert(optY > rect.y + rect.h);
  assert(panel.handleEvent(mouseBtn(SDL_EVENT_MOUSE_BUTTON_DOWN, optX, optY)));
  assert(dd.control.open);
  assert(panel.handleEvent(mouseBtn(SDL_EVENT_MOUSE_BUTTON_UP, optX, optY)));
  assert(!dd.control.open);

  panel.draw(nullptr, rect, true, v, out);
  bool changedResolution = false;
  for (const auto& r : out) {
    if (r.field == sc::Field::Resolution) changedResolution = true;
  }
  assert(changedResolution);
  return 0;
}
