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

// Deriva todas as cores da paleta `p` misturando painel, superficie, texto e destaque em proporcoes fixas.
inline Colors From(const palette::Palette& p) {
  Colors c{};
  c.panel = p.panel;
  c.surface = p.surface;
  c.text = p.text;
  c.textDim = p.textDim;
  c.accent = p.accent;
  c.border = p.border;
  c.error = p.error;
  c.scroll = WithAlpha(p.scroll, 0.68f);
  c.btn = palette::mixRgb(p.surface, p.text, 0.06f);
  c.btnHover = palette::mixRgb(p.surface, p.text, 0.14f);
  c.btnPressed = palette::mixRgb(p.surface, p.panel, 0.55f);
  c.btnOn = palette::mixRgb(p.panel, p.accent, 0.78f);
  c.field = palette::mixRgb(p.panel, p.surface, 0.42f);
  c.fieldFocus = palette::mixRgb(p.surface, p.accent, 0.24f);
  c.selection = WithAlpha(p.accent, 0.42f);
  c.caret = p.text;
  c.rowHover = palette::mixRgb(p.panel, p.text, 0.06f);
  c.rowSel = WithAlpha(palette::mixRgb(p.panel, p.accent, 0.40f), 0.92f);   // selecao: destaque mais baixo (era 0.52)
  c.heading = palette::mixRgb(p.text, p.accent, 0.14f);   // quase neutro (antes 0.30: destaque demais)
  c.headerActive = palette::mixRgb(p.surface, p.text, 0.04f);
  c.headerInactive = palette::mixRgb(p.panel, p.surface, 0.45f);
  c.headerDragging = palette::mixRgb(p.surface, p.accent, 0.28f);
  c.borderDragging = p.accent;
  c.hairline = palette::mixRgb(p.panel, p.text, 0.14f);   // = texto a ~14% sobre o painel, opaco (a moldura nao mistura com o fundo)
  {   // Ligado: degrau de superficie NEUTRO (sem o tom azul do tema) e texto do destaque com contraste >= 4.5:1.
    const Rgb step = palette::mixRgb(p.surface, p.text, 0.16f);
    const float l = 0.2126f * step.r + 0.7152f * step.g + 0.0722f * step.b;
    c.toggleOn = palette::mixRgb(step, Rgb{l, l, l, 1.f}, 0.65f);
    c.toggleOnText = EnsureContrast(palette::mixRgb(p.accent, p.text, 0.30f), c.toggleOn, p.text, 4.5f);
  }
  c.keycapBg = palette::mixRgb(p.panel, p.text, 0.07f);
  c.keycapText = p.textDim;
  c.helpBubble = palette::mixRgb(p.panel, p.text, 0.14f);
  // Semaforo: verde e ambar sao constantes de significado (como dropOn/lockOn da Hierarchy); o ruim e o erro do tema.
  c.good = Rgb{0.30f, 0.78f, 0.48f, 1.f};
  c.warn = Rgb{0.95f, 0.70f, 0.30f, 1.f};
  c.bad = p.error;
  return c;
}

// Assinatura da paleta: muda quando qualquer token muda. Paineis que guardam o desenho em cache (chave de
// reconstrucao) incluem isto na chave para refazer o desenho quando o tema muda.
inline unsigned long long Signature(const palette::Palette& p) {
  const Rgb* all[] = {&p.panel, &p.surface, &p.text, &p.textDim, &p.accent, &p.scroll, &p.border, &p.error};
  unsigned long long h = 1469598103934665603ull;
  for (const Rgb* c : all) {
    for (float v : {c->r, c->g, c->b}) {
      h ^= static_cast<unsigned long long>(v * 4096.f + 0.5f);
      h *= 1099511628211ull;
    }
  }
  return h;
}
inline unsigned long long Signature() { return Signature(palette::active()); }

// Da paleta em uso agora.
inline Colors Active() { return From(palette::active()); }

}  // namespace editor::theme_colors
