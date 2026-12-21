#pragma once
// Estilos dos elementos SpriteUI (botao, slider, caixa, lista, radio, abas, moldura) vindos da paleta em uso.
// Um lugar so: Settings e Inspector chamam isto a cada quadro, entao o mesmo controle fica igual nos dois e em
// todos os temas. Os padroes da biblioteca sao azul fixo; sem isto cada painel herdava o azul cheio.
// Regra Q-198: neutro por padrao; o destaque so marca selecao (aba ativa, foco).
#include "SpriteUi/Elements/Button.hpp"
#include "SpriteUi/Elements/Checkbox.hpp"
#include "SpriteUi/Elements/Dropdown.hpp"
#include "SpriteUi/Elements/Panel.hpp"
#include "SpriteUi/Elements/RadioButton.hpp"
#include "SpriteUi/Elements/Slider.hpp"
#include "SpriteUi/Elements/TabBar.hpp"
#include "sui_panel.hpp"
#include "theme_colors.hpp"

namespace editor::elm_theme {

namespace Elm = ToolEngine::SpriteUi::Elements;

// Cor de "ligado" calma: degrau de superficie puxado um pouco para o destaque (preenchimento de slider, caixa marcada, radio).
[[nodiscard]] inline ToolEngine::SpriteUi::Vec4 onFill(const theme_colors::Colors& t) {
  return sui::PaletteColor(palette::mixRgb(t.toggleOn, t.accent, 0.45f));
}

inline void apply(Elm::ButtonStyle& s, const theme_colors::Colors& t) {
  s.background = sui::PaletteColor(t.btn);
  s.disabledBackground = sui::PaletteColor(palette::mixRgb(t.panel, t.field, 0.5f));
  s.focusRing = sui::PaletteColor(t.accent);
}
inline void apply(Elm::SliderStyle& s, const theme_colors::Colors& t) {
  s.track = sui::PaletteColor(t.field);
  s.filled = onFill(t);
  s.thumb = sui::PaletteColor(t.text);
  s.disabled = sui::PaletteColor(palette::mixRgb(t.panel, t.field, 0.5f));
  s.focusRing = sui::PaletteColor(t.accent);
}
inline void apply(Elm::CheckboxStyle& s, const theme_colors::Colors& t) {
  s.boxBackground = sui::PaletteColor(t.btn);
  s.checkedBackground = onFill(t);
  s.disabledBackground = sui::PaletteColor(palette::mixRgb(t.panel, t.field, 0.5f));
  s.mark = sui::PaletteColor(t.text);
  s.focusRing = sui::PaletteColor(t.accent);
}
inline void apply(Elm::RadioStyle& s, const theme_colors::Colors& t) {
  s.circleBackground = sui::PaletteColor(t.btn);
  s.disabledBackground = sui::PaletteColor(palette::mixRgb(t.panel, t.field, 0.5f));
  s.dotColor = sui::PaletteColor(t.toggleOnText);
  s.focusRing = sui::PaletteColor(t.accent);
}
inline void apply(Elm::TabBarStyle& s, const theme_colors::Colors& t) {
  s.strip = sui::PaletteColor(t.panel);
  s.tab = sui::PaletteColor(t.panel);
  s.activeTab = sui::PaletteColor(t.toggleOn);
  s.activeMark = sui::PaletteColor(t.toggleOnText);
  s.focusRing = sui::PaletteColor(t.accent);
}
inline void apply(Elm::DropdownStyle& s, const theme_colors::Colors& t) {
  s.cornerRadius = 6.0f;
  s.popup = sui::PaletteColor(t.panel);
  s.popup.w = 1.f;   // o popup e opaco
  s.popupBorder = sui::PaletteColor(t.hairline);
  s.button = sui::PaletteColor(t.btn);
  s.disabledButton = sui::PaletteColor(palette::mixRgb(t.panel, t.field, 0.5f));
  s.selectedRow = sui::PaletteColor(t.selection);
  s.highlight = sui::PaletteColor(t.btnHover);
  s.chevron = sui::PaletteColor(t.textDim);
  s.focusRing = sui::PaletteColor(t.accent);
  s.searchBackground = sui::PaletteColor(t.field);
  s.searchBorder = sui::PaletteColor(t.hairline);
  s.separator = sui::PaletteColor(t.hairline);
  s.scrollTrack = sui::PaletteColor(theme_colors::WithAlpha(t.surface, 0.6f));
  s.scrollThumb = sui::PaletteColor(theme_colors::WithAlpha(t.scroll, 0.55f));
  s.scrollThumbHover = sui::PaletteColor(palette::mixRgb(t.scroll, t.text, 0.25f));
}
inline void apply(Elm::PanelStyle& s, const theme_colors::Colors& t) {
  s.background = sui::PaletteColor(palette::mixRgb(t.panel, t.surface, 0.55f));
  s.border = sui::PaletteColor(t.hairline);
}

}  // namespace editor::elm_theme
