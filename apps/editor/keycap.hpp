#pragma once

// Q-198: tecla de atalho (keycap): retangulo arredondado com contorno hairline e texto apagado ("W", "Ctrl", "S").
// E a assinatura visual do editor: todo atalho mostrado na interface usa este desenho. "Ctrl+Shift+S" vira tres
// teclas. As cores vem do tema (theme_colors keycapBg/keycapText/hairline), entao seguem qualquer paleta.
// Duas portas: view::ShapeList (janelas desenhadas por formas, ex.: Scene) e sui::Canvas (janelas de canvas, ex.: menu).
#include "sui_panel.hpp"
#include "theme_colors.hpp"
#include "ui_style.hpp"
#include "view_painter.hpp"
#include "view_shapes.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace editor::keycap {

inline constexpr float kHeight = 16.f;    // altura da tecla (grade: 4 x 4)
inline constexpr float kPadX = 4.f;       // recuo lateral do texto
inline constexpr float kGap = 2.f;        // entre teclas de uma combinacao
inline constexpr float kRadius = 4.f;
inline constexpr float kFont = ui_type::kCaption;

// Divide "Ctrl+Shift+S" em {"Ctrl","Shift","S"}. Um "+" que e a propria tecla ("Ctrl++") fica como "+".
inline std::vector<std::string> split(const std::string& combo) {
  std::vector<std::string> keys;
  std::string cur;
  for (std::size_t i = 0; i < combo.size(); ++i) {
    if (combo[i] == '+' && !cur.empty()) {
      keys.push_back(cur);
      cur.clear();
    } else {
      cur += combo[i];
    }
  }
  if (!cur.empty()) keys.push_back(cur);
  if (keys.empty() && !combo.empty()) keys.push_back(combo);
  return keys;
}

// Largura de uma tecla dado o texto medido: nunca mais estreita que a altura (teclas de uma letra ficam quadradas).
inline float keyWidth(float textW) { return std::max(kHeight, textW + 2.f * kPadX); }

// Largura total da combinacao; measure(texto) mede na fonte kFont.
template <class Measure>
float width(const std::string& combo, Measure&& measure) {
  float w = 0.f;
  const std::vector<std::string> keys = split(combo);
  for (std::size_t i = 0; i < keys.size(); ++i) w += keyWidth(measure(keys[i])) + (i ? kGap : 0.f);
  return w;
}

// Porta 1: formas. (x, cy) = canto esquerdo e centro vertical. Devolve a largura desenhada.
inline float draw(view::ShapeList& out, const view::ShapePainter& painter, float x, float cy, const std::string& combo) {
  const theme_colors::Colors t = theme_colors::Active();
  auto c = [](const palette::Rgb& v) { return view::rgbaF(v.r, v.g, v.b, v.a); };
  const view::Color bg = c(t.keycapBg), edge = c(t.hairline), ink = c(t.keycapText);
  float cursor = x;
  for (const std::string& key : split(combo)) {
    const float w = keyWidth(painter.measure(key, kFont));
    out.panel({cursor, cy - kHeight * 0.5f}, {cursor + w, cy + kHeight * 0.5f}, kRadius, bg, edge);
    out.text({cursor + w * 0.5f, cy - kFont * 0.5f}, key, kFont, ink, true);
    cursor += w + kGap;
  }
  return cursor - kGap - x;
}

// Porta 2: canvas. alignRight: (x) e a borda direita. z: camada dos fundos (o texto usa a do canvas).
inline float draw(sui::Canvas& canvas, float x, float cy, const std::string& combo, bool alignRight = false, float z = 0.5f) {
  const theme_colors::Colors t = theme_colors::Active();
  const ToolEngine::SpriteUi::Vec4 bg = sui::PaletteColor(t.keycapBg), edge = sui::PaletteColor(t.hairline), ink = sui::PaletteColor(t.keycapText);
  const std::vector<std::string> keys = split(combo);
  const float total = width(combo, [&](const std::string& k) { return canvas.layout(k, kFont).size.x; });
  float cursor = alignRight ? x - total : x;
  const float start = cursor;
  for (const std::string& key : keys) {
    const float tw = canvas.layout(key, kFont).size.x;
    const float w = keyWidth(tw);
    const float top = cy - kHeight * 0.5f;
    canvas.addSolid(cursor, top, w, kHeight, edge, z, kRadius);
    canvas.addSolid(cursor + 1.f, top + 1.f, w - 2.f, kHeight - 2.f, bg, z + 0.001f, kRadius - 1.f);
    canvas.addText(cursor + (w - tw) * 0.5f, cy - canvas.lineHeight(kFont) * 0.5f, key, kFont, ink, w);
    cursor += w + kGap;
  }
  return cursor - kGap - start;
}

}  // namespace editor::keycap
