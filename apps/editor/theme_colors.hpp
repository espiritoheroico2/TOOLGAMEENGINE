#pragma once

// Cores derivadas da paleta em uso (Configuracoes > Appearance) para janelas e barras. Um lugar so: o painel
// refaz as suas cores a partir daqui a cada quadro, entao trocar o tema repinta tudo (antes cada painel tinha
// cores fixas e so as molduras mudavam). Da SpriteUI so o cabecalho ColorContrast.hpp, para o teste rodar sem janela.
#include "sui_palette.hpp"

#include "SpriteUi/Core/ColorContrast.hpp"

#include <algorithm>
#include <cmath>

namespace editor::theme_colors {

using palette::Rgb;

// Cores derivadas da paleta para janelas e barras (um campo por uso: botoes, campos, linhas, cabecalho da moldura...).
struct Colors {
  Rgb panel, surface, text, textDim, accent, border, error;
  Rgb scroll;                                     // polegar da barra (alfa 0.75)
  Rgb btn, btnHover, btnPressed, btnOn;           // botoes
  Rgb field, fieldFocus, selection, caret;        // campos de texto
  Rgb rowHover, rowSel;                           // linhas de listas
  Rgb heading;                                    // titulos de secao
  Rgb headerActive, headerInactive, headerDragging, borderDragging;   // cabecalho e borda da moldura
  // Q-198: papeis de acabamento. Todos derivados dos tokens; o destaque (accent) fica para o raro.
  Rgb hairline;                       // contorno e divisor calmos: texto a ~14% sobre o painel
  Rgb toggleOn;                       // fundo de botao ligado: um degrau de superficie, sem preencher com o destaque
  Rgb toggleOnText;                   // texto de botao ligado: destaque puxado para o texto (contraste em tema claro e escuro)
  Rgb keycapBg, keycapText;           // tecla de atalho (W, E, R, Q): fundo quase do painel, texto apagado
  Rgb helpBubble;                     // circulo do "?": neutro; o destaque so com o mouse em cima
  Rgb good, warn, bad;                // semaforo do status (bolinha de FPS): bom, atencao, ruim
};

// Copia da cor com o alfa trocado.
inline Rgb WithAlpha(Rgb c, float a) {
  c.a = a;
  return c;
}

// Contraste WCAG: a conta mora na SpriteUI (ColorContrast.hpp); aqui so a troca de tipo.
inline ToolEngine::SpriteUi::Vec4 ToVec4(const Rgb& c) { return {c.r, c.g, c.b, c.a}; }
inline float Luminance(const Rgb& c) { return ToolEngine::SpriteUi::RelativeLuminance(ToVec4(c)); }
inline float Contrast(const Rgb& a, const Rgb& b) { return ToolEngine::SpriteUi::ContrastRatio(ToVec4(a), ToVec4(b)); }

// Puxa `fg` para `toward` (em passos) ate o contraste com `bg` chegar a `minRatio`; sem ajuste se ja cumpre.
inline Rgb EnsureContrast(const Rgb& fg, const Rgb& bg, const Rgb& toward, float minRatio) {
  const ToolEngine::SpriteUi::Vec4 v = ToolEngine::SpriteUi::EnsureContrast(ToVec4(fg), ToVec4(bg), ToVec4(toward), minRatio);
  return Rgb{v.x, v.y, v.z, v.w};
}

// Deriva todas as cores da paleta `p` via SpriteUi::ThemeColors::From (WCAG AA >= 4.5:1 em toggleOnText).
inline Colors From(const palette::Palette& p) {
  const ToolEngine::SpriteUi::ThemeColors src =
      ToolEngine::SpriteUi::ThemeColors::From(palette::toSuiPalette(p));
  auto cv = [](const ToolEngine::SpriteUi::Vec4& v) { return palette::fromSuiVec4(v); };
  Colors c{};
  c.panel = cv(src.panel);
  c.surface = cv(src.surface);
  c.text = cv(src.text);
  c.textDim = cv(src.textDim);
  c.accent = cv(src.accent);
  c.border = cv(src.border);
  c.error = cv(src.error);
  c.scroll = cv(src.scroll);
  c.btn = cv(src.btn);
  c.btnHover = cv(src.btnHover);
  c.btnPressed = cv(src.btnPressed);
  c.btnOn = cv(src.btnOn);
  c.field = cv(src.field);
  c.fieldFocus = cv(src.fieldFocus);
  c.selection = cv(src.selection);
  c.caret = cv(src.caret);
  c.rowHover = cv(src.rowHover);
  c.rowSel = cv(src.rowSel);
  c.heading = cv(src.heading);
  c.headerActive = cv(src.headerActive);
  c.headerInactive = cv(src.headerInactive);
  c.headerDragging = cv(src.headerDragging);
  c.borderDragging = cv(src.borderDragging);
  c.hairline = cv(src.hairline);
  c.toggleOn = cv(src.toggleOn);
  c.toggleOnText = cv(src.toggleOnText);
  c.keycapBg = cv(src.keycapBg);
  c.keycapText = cv(src.keycapText);
  c.helpBubble = cv(src.helpBubble);
  c.good = cv(src.good);
  c.warn = cv(src.warn);
  c.bad = cv(src.bad);
  return c;
}

// Assinatura da paleta delegada ao nativo SpriteUi::PaletteSignature.
inline unsigned long long Signature(const palette::Palette& p) {
  return static_cast<unsigned long long>(
      ToolEngine::SpriteUi::PaletteSignature(palette::toSuiPalette(p)));
}
inline unsigned long long Signature() { return Signature(palette::active()); }

// Da paleta em uso agora.
inline Colors Active() { return From(palette::active()); }

}  // namespace editor::theme_colors
