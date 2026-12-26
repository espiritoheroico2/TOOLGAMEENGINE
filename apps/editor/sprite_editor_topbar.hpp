#pragma once

// Bordas do Sprite Editor que nao dependem do painel: a barra de cima (que encurta em vez de se sobrepor) e a regra
// de quando a faixa de pincel abre. A conta de quem encurta e de quem some e do LayoutToolbar da SpriteUI.

#include "i18n.hpp"
#include "sui_panel.hpp"
#include "tool_editor_shell.hpp"
#include "tool_icons.hpp"
#include "ui_style.hpp"
#include "view_painter.hpp"
#include "view_shapes.hpp"

#include "SpriteUi/Widgets/Toolbar.hpp"

#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace editor::sprite_editor_topbar {

namespace SW = ToolEngine::SpriteUi::Widgets;

// A faixa de pincel e cor segue a pintura: abre ao entrar e recolhe ao sair. Sem mudanca de modo, fica como o
// usuario deixou no cabecalho.
[[nodiscard]] inline bool bottomAfterPaint(bool open, bool wasPainting, bool painting) {
  return wasPainting == painting ? open : painting;
}

inline constexpr float kHeight = 22.f;
inline constexpr float kFontSize = 12.f;
inline constexpr float kCompactW = 26.f;            // botao so com o icone (a dica tem o nome)
inline constexpr std::uint8_t kViewPriority = 200;  // zoom e vista saem por ultimo
inline constexpr const char* kStatusWidest = "99x99 #999 3200%";   // largura fixa: o zoom nao empurra os botoes

// Um lugar da barra: ferramenta (icone + nome), botao de vista (largura fixa) ou status (so texto).
struct Entry {
  int id = 0;                                      // Action do painel; negativo = ver abaixo
  const tool_shell::ToolSpec* tool = nullptr;      // ferramenta do registro
  const char* label = "";                          // chave de traducao dos botoes de vista e texto de -/+
  float width = 0.f;                               // largura fixa (0 = medir o nome da ferramenta)
  std::uint8_t priority = kViewPriority;
  bool trailing = false;                           // encosta no canto direito
};
inline constexpr int kZoomOut = -1, kZoomIn = -2, kStatus = -3;

struct Placed {
  sui::Box box{};            // vazia = sem espaco para este
  bool iconOnly = false;
};

// Quanto menor, antes encurta: o que se usa menos perde o nome primeiro.
[[nodiscard]] inline std::uint8_t toolPriority(const char* label) {
  static constexpr std::pair<const char*, std::uint8_t> kOrder[] = {
      {"Snap", 10}, {"Redo", 11}, {"Undo", 12}, {"Save sprite", 13}, {"Save image", 14}, {"Import image", 15}};
  for (const auto& [name, priority] : kOrder)
    if (std::strcmp(name, label) == 0) return priority;
  return 16;
}

class TopBar {
public:
  // Posicoes dos itens dentro de `area`, alinhadas com `entries`. Os nomes so sao medidos de novo se o idioma mudar.
  [[nodiscard]] std::vector<Placed> layout(const sui::Box& area, const std::vector<Entry>& entries,
                                           const view::ShapePainter& painter) {
    if (lang_ != editor::I18n::get().code() || control_.Items().size() != entries.size()) rebuild(entries, painter);
    SW::ToolbarStyle style;
    style.padding = 0.f;
    style.gap = 4.f;
    style.separatorThickness = 12.f;   // com os dois vaos, 20 px entre grupos (como na barra antiga)
    style.itemHeight = kHeight;
    style.overflow = SW::ToolbarOverflow::Fit;
    const SW::ToolbarLayout lay = SW::LayoutToolbar({{area.x, area.y}, {area.w, area.h}}, control_, style);
    separators_ = lay.separatorRects;
    std::vector<Placed> out(entries.size());
    for (std::size_t i = 0; i < out.size(); ++i) {
      const auto& r = lay.itemRects[i];
      out[i] = {{r.position.x, r.position.y, r.size.x, r.size.y}, lay.forms[i] == SW::ToolbarItemForm::Compact};
    }
    return out;
  }

  // Linhas entre os grupos, como ficaram no ultimo layout().
  void drawSeparators(view::ShapeList& out, view::Color color) const {
    for (const auto& s : separators_) {
      const float x = s.position.x + s.size.x * 0.5f;
      out.line({x, s.position.y + 2.f}, {x, s.position.y + s.size.y - 2.f}, 1.f, color);
    }
  }

private:
  void rebuild(const std::vector<Entry>& entries, const view::ShapePainter& painter) {
    std::vector<SW::ToolbarItem> items(entries.size());
    std::uint32_t group = 0;
    const char* prev = "";
    for (std::size_t i = 0; i < entries.size(); ++i) {
      const Entry& e = entries[i];
      SW::ToolbarItem& item = items[i];
      const char* name = e.tool ? e.tool->group : prev;   // status fica no grupo do anterior
      if (std::strcmp(name, prev) != 0) ++group;
      prev = name;
      item.group = e.trailing ? group + 1 : group;
      item.priority = e.priority;
      item.trailing = e.trailing;
      item.extent = e.width > 0.f ? e.width : kHeight + 14.f + painter.measure(editor::T(e.label), kFontSize);
      item.compactExtent = e.tool ? kCompactW : 0.f;
    }
    control_.SetItems(std::move(items));
    lang_ = editor::I18n::get().code();
  }

  SW::ToolbarControl control_;
  std::vector<ToolEngine::SpriteUi::Rect> separators_;
  std::string lang_ = "?";
};

// Botao de ferramenta: icone e, se couber, o nome.
inline void drawTool(view::ShapeList& out, const Placed& p, const tool_shell::ToolSpec& spec, view::Color fill, view::Color ink) {
  const sui::Box& b = p.box;
  out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, fill, ui_style::buttonRadius());
  const float iconX = p.iconOnly ? b.x + (b.w - (kHeight - 2.f)) * 0.5f : b.x + 2.f;
  tool_icons::drawIcon(out, static_cast<tool_icons::Icon>(spec.icon), {iconX, b.y + 1.f, kHeight - 2.f, kHeight - 2.f}, ink);
  if (!p.iconOnly) out.text({b.x + kHeight + 2.f, b.y + (b.h - kFontSize) * 0.5f}, editor::T(spec.label), kFontSize, ink);
}

} // namespace editor::sprite_editor_topbar
