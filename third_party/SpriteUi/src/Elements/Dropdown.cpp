#include "SpriteUi/Elements/Dropdown.hpp"

#include "SpriteUi/Elements/Paint.hpp"
#include "SpriteUi/Rendering/Primitives.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <utility>

namespace ToolEngine::SpriteUi::Elements {

namespace {

using Widgets::NoControlIndex;

// Maior rolagem possivel: o conteudo (so as opcoes visiveis) que nao cabe na lista. Zero quando tudo cabe.
float MaxPopupScroll(const Dropdown& dropdown) noexcept {
    const float content = static_cast<float>(dropdown.VisibleCount()) * dropdown.rowHeight;
    return std::max(0.0f, content - dropdown.Popup().size.y);
}

// Linha VISIVEL sob o ponto (indice dentro da lista filtrada), dentro da lista aberta; NoControlIndex fora dela.
std::size_t RowAtPoint(const Dropdown& dropdown, Vec2 point) noexcept {
    const Rect popup = dropdown.Popup();
    if (!IsFinite(point) || dropdown.rowHeight <= 0.0f) return NoControlIndex;
    const bool inside = point.x >= popup.position.x && point.x <= popup.position.x + popup.size.x &&
                        point.y >= popup.position.y && point.y <= popup.position.y + popup.size.y;
    if (!inside) return NoControlIndex;
    const float row = (point.y - popup.position.y + dropdown.popupScrollY) / dropdown.rowHeight;
    if (row < 0.0f || row >= static_cast<float>(dropdown.VisibleCount())) return NoControlIndex;
    return static_cast<std::size_t>(row);
}

Vec4 ButtonColor(const Dropdown& dropdown, const DropdownStyle& style) noexcept {
    if (dropdown.states.disabled) return style.disabledButton;
    if (dropdown.control.open || dropdown.states.pressed) return style.selectedRow;
    if (dropdown.states.hovered) return LightenColor(style.button, style.hoverAmount);
    return style.button;
}

// Seta em chevron dentro da faixa da seta: para baixo quando fechada, para cima quando aberta.
void AppendChevron(UIHandle owner, Rect button, const DropdownStyle& style, bool up, float zOrder,
                   std::uint64_t& paint, std::vector<Rendering::UIRenderItem>& out) {
    const float cx = button.position.x + button.size.x - 0.5f * style.arrowAreaWidth;
    const float cy = button.position.y + 0.5f * button.size.y;
    const float hw = style.chevronHalfWidth;
    const float hh = up ? -style.chevronHalfHeight : style.chevronHalfHeight;
    const Vec2 left{cx - hw, cy - hh};
    const Vec2 tip{cx, cy + hh};
    const Vec2 right{cx + hw, cy - hh};
    for (const auto& [from, to] : {std::pair{left, tip}, std::pair{tip, right}}) {
        if (auto segment = Rendering::MakeLine(owner, from, to, style.chevronThickness, style.chevron,
                                               Rendering::NoClipIndex, zOrder, paint++)) {
            out.push_back(*segment);
        }
    }
}

} // namespace

DropdownEvents Dropdown::OnPointer(const PointerEvent& event, Rect window) noexcept {
    const GestureResult gesture = gesture_.Apply(states, event);
    DropdownEvents events;
    if (!gesture.clicked) return events;
    if (control.open) {
        events.closed = control.Close();
        popup_ = {};
        searchQuery.clear();
    } else {
        OpenAt(window);
        events.opened = control.open;
    }
    return events;
}

DropdownEvents Dropdown::ChooseAt(Vec2 point, Rect window) noexcept {
    DropdownEvents events;
    if (states.disabled || !control.open) return events;
    Layout(window);
    const std::size_t row = RowAtPoint(*this, point);   // linha visivel
    if (row == NoControlIndex) return events;
    events.valueChanged = control.Select(VisibleToOriginal(row));   // escolhe o indice original
    events.closed = true;
    popup_ = {};
    searchQuery.clear();
    return events;
}

DropdownEvents Dropdown::CloseOutside() noexcept {
    DropdownEvents events;
    events.closed = control.Close();
    popup_ = {};
    searchQuery.clear();
    return events;
}

DropdownEvents Dropdown::KeyPressed(DropdownKey key, Rect window) noexcept {
    DropdownEvents events;
    if (states.disabled || !states.focused) return events;
    switch (key) {
    case DropdownKey::Down:
        if (control.open) {
            MoveHighlight(+1);
        } else {
            OpenAt(window);
            events.opened = control.open;
        }
        break;
    case DropdownKey::Up:
        if (control.open) {
            MoveHighlight(-1);
        }
        break;
    case DropdownKey::Enter:
        if (control.open) {
            events.valueChanged = control.Confirm();
            events.closed = true;
            popup_ = {};
            searchQuery.clear();
        } else {
            OpenAt(window);
            events.opened = control.open;
        }
        break;
    case DropdownKey::Escape:
        events.closed = control.Close();
        popup_ = {};
        searchQuery.clear();
        break;
    }
    return events;
}

void Dropdown::Layout(Rect window) noexcept {
    popup_ = control.open ? DropdownPopupRect(*this, window) : Rect{};
    popupScrollY = std::clamp(popupScrollY, 0.0f, MaxPopupScroll(*this));
}

void Dropdown::OpenAt(Rect window) noexcept {
    if (!control.Open()) return;
    Layout(window);
    EnsureHighlightVisible();
}

// Rolagem minima para a linha destacada caber na lista. Usa a posicao na lista VISIVEL (conta o filtro).
void Dropdown::EnsureHighlightVisible() noexcept {
    if (!control.open || control.highlightedIndex == NoControlIndex) return;
    const std::vector<std::size_t> vis = VisibleIndices();
    std::size_t pos = 0;
    bool found = false;
    for (std::size_t i = 0; i < vis.size(); ++i) {
        if (vis[i] == control.highlightedIndex) { pos = i; found = true; break; }
    }
    if (!found) return;
    const float top = static_cast<float>(pos) * rowHeight;
    const float bottom = top + rowHeight;
    if (top < popupScrollY) popupScrollY = top;
    if (bottom > popupScrollY + popup_.size.y) popupScrollY = bottom - popup_.size.y;
    popupScrollY = std::clamp(popupScrollY, 0.0f, MaxPopupScroll(*this));
}

// Move o destaque dentro do conjunto visivel (sem volta circular). Fora dele, vai para a 1a visivel.
void Dropdown::MoveHighlight(int dir) noexcept {
    const std::vector<std::size_t> vis = VisibleIndices();
    if (vis.empty()) { control.highlightedIndex = NoControlIndex; return; }
    std::size_t pos = 0;
    bool found = false;
    for (std::size_t i = 0; i < vis.size(); ++i) {
        if (vis[i] == control.highlightedIndex) { pos = i; found = true; break; }
    }
    if (found) {
        if (dir > 0 && pos + 1 < vis.size()) ++pos;
        else if (dir < 0 && pos > 0) --pos;
    }
    control.highlightedIndex = vis[pos];
    EnsureHighlightVisible();
}

// Apos mudar o filtro: destaca a 1a opcao visivel e volta a rolagem ao topo (o Layout do quadro reajusta a altura).
void Dropdown::AfterSearchChanged() noexcept {
    const std::vector<std::size_t> vis = VisibleIndices();
    control.highlightedIndex = vis.empty() ? NoControlIndex : vis.front();
    popupScrollY = 0.0f;
}

void Dropdown::TypeSearch(std::string_view text) noexcept {
    if (!control.open) return;
    searchQuery.append(text);
    AfterSearchChanged();
}

void Dropdown::BackspaceSearch() noexcept {
    if (!control.open || searchQuery.empty()) return;
    searchQuery.pop_back();
    AfterSearchChanged();
}

std::vector<std::size_t> Dropdown::VisibleIndices() const noexcept {
    return DropdownVisibleOptions(control.options, searchQuery);
}

std::size_t Dropdown::VisibleCount() const noexcept { return VisibleIndices().size(); }

std::size_t Dropdown::VisibleToOriginal(std::size_t visibleRow) const noexcept {
    const std::vector<std::size_t> vis = VisibleIndices();
    return visibleRow < vis.size() ? vis[visibleRow] : NoControlIndex;
}

std::vector<std::size_t> DropdownVisibleOptions(const std::vector<std::string>& options, std::string_view query) {
    std::vector<std::size_t> out;
    out.reserve(options.size());
    if (query.empty()) {
        for (std::size_t i = 0; i < options.size(); ++i) out.push_back(i);
        return out;
    }
    const auto lower = [](std::string_view s) {
        std::string r;
        r.reserve(s.size());
        for (char c : s) r.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        return r;
    };
    const std::string q = lower(query);
    for (std::size_t i = 0; i < options.size(); ++i) {
        if (lower(options[i]).find(q) != std::string::npos) out.push_back(i);
    }
    return out;
}

Rect DropdownPopupRect(const Dropdown& dropdown, Rect window) noexcept {
    const std::size_t count = dropdown.VisibleCount();
    if (count == 0) return {};
    const Rect button = dropdown.border;
    const float natural = static_cast<float>(count) * dropdown.rowHeight;
    const float below = window.position.y + window.size.y - (button.position.y + button.size.y);
    const float above = button.position.y - window.position.y;
    // Abre abaixo se a lista inteira cabe ali; senao acima se couber; senao no lado com mais espaco.
    const bool opensBelow = natural <= below || (natural > above && below >= above);
    const float room = opensBelow ? below : above;
    const float height = std::max(0.0f, std::min(natural, room));
    const float top = opensBelow ? button.position.y + button.size.y : button.position.y - height;

    const float maxLeft = window.position.x + std::max(0.0f, window.size.x - button.size.x);
    const float left = std::clamp(button.position.x, window.position.x, maxLeft);
    return {{left, top}, {button.size.x, height}};
}

Rect DropdownRowRect(const Dropdown& dropdown, std::size_t index) noexcept {
    const Rect popup = dropdown.Popup();
    const float top = popup.position.y + static_cast<float>(index) * dropdown.rowHeight - dropdown.popupScrollY;
    return {{popup.position.x, top}, {popup.size.x, dropdown.rowHeight}};
}

Rect DropdownValueRect(const Dropdown& dropdown, const DropdownStyle& style) noexcept {
    const Rect content = dropdown.ContentRect();
    return {content.position, {std::max(0.0f, content.size.x - style.arrowAreaWidth), content.size.y}};
}

std::vector<Rendering::UIRenderItem> BuildDropdownButtonItems(const Dropdown& dropdown, const DropdownStyle& style,
                                                              float zOrder, std::uint64_t paintOrder) {
    std::vector<Rendering::UIRenderItem> out;
    const Rect box = dropdown.border;
    if (!IsFinite(box.position) || !IsFinite(box.size)) return out;

    std::uint64_t paint = paintOrder;
    const Vec4 color = ButtonColor(dropdown, style);
    if (dropdown.states.focused && !dropdown.states.disabled) {
        AppendBox(dropdown.handle, box, style.cornerRadius, style.focusRingWidth, color, style.focusRing,
                  Rendering::NoClipIndex, zOrder, paint, out);
    } else {
        AppendFill(dropdown.handle, box, style.cornerRadius, color, Rendering::NoClipIndex, zOrder, paint, out);
    }
    AppendChevron(dropdown.handle, box, style, dropdown.control.open, zOrder, paint, out);
    return out;
}

std::vector<Rendering::UIRenderItem> BuildDropdownPopupItems(const Dropdown& dropdown, const DropdownStyle& style,
                                                             std::uint32_t clipIndex, float zOrder,
                                                             std::uint64_t paintOrder) {
    std::vector<Rendering::UIRenderItem> out;
    const Rect popup = dropdown.Popup();
    if (!dropdown.control.open || popup.size.y <= 0.0f || !IsFinite(popup.position) || !IsFinite(popup.size)) {
        return out;
    }

    std::uint64_t paint = paintOrder;
    AppendBox(dropdown.handle, popup, style.cornerRadius, style.popupBorderWidth, style.popup, style.popupBorder,
              clipIndex, zOrder, paint, out);
    const float rowHeight = dropdown.rowHeight;
    const float rowRadius = std::max(0.0f, style.cornerRadius - style.popupBorderWidth);
    const auto first = static_cast<std::size_t>(std::max(0.0f, std::floor(dropdown.popupScrollY / rowHeight)));
    const auto bottomRow = std::ceil((dropdown.popupScrollY + popup.size.y) / rowHeight);
    const std::size_t visibleEnd = bottomRow > 0.0f ? static_cast<std::size_t>(bottomRow) : std::size_t{0};
    const std::vector<std::size_t> vis = dropdown.VisibleIndices();   // indices originais na ordem visivel (filtro)
    const std::size_t end = std::min(vis.size(), visibleEnd);
    for (std::size_t i = first; i < end; ++i) {
        const Rect row = RowInsideBorder(DropdownRowRect(dropdown, i), popup, style.popupBorderWidth);
        const std::size_t orig = vis[i];   // destaque e escolhida sao indices originais
        if (orig == dropdown.control.highlightedIndex) {
            AppendFill(dropdown.handle, row, rowRadius, style.highlight, clipIndex, zOrder, paint, out);
        } else if (orig == dropdown.control.selectedIndex) {
            AppendFill(dropdown.handle, row, rowRadius, style.selectedRow, clipIndex, zOrder, paint, out);
        }
    }

    // Barra de rolagem: so quando a lista nao cabe. Reflete a posicao atual (o teclado ja rola; a roda do mouse
    // fica a cargo do chamador). shortcut: indicador visual, sem arrastar o polegar; upgrade: tornar arrastavel.
    const float content = static_cast<float>(vis.size()) * rowHeight;
    if (content > popup.size.y + 0.5f) {
        const float barW = 4.0f;
        const float inset = style.popupBorderWidth + 1.0f;
        const float trackX = popup.position.x + popup.size.x - barW - inset;
        const float trackY = popup.position.y + inset;
        const float trackH = std::max(0.0f, popup.size.y - 2.0f * inset);
        const float thumbH = std::max(16.0f, trackH * (popup.size.y / content));
        const float maxScroll = content - popup.size.y;
        const float t = maxScroll > 0.0f ? std::clamp(dropdown.popupScrollY / maxScroll, 0.0f, 1.0f) : 0.0f;
        const float thumbY = trackY + (trackH - thumbH) * t;
        AppendFill(dropdown.handle, {{trackX, trackY}, {barW, trackH}}, barW * 0.5f, style.selectedRow, clipIndex,
                   zOrder, paint, out);
        AppendFill(dropdown.handle, {{trackX, thumbY}, {barW, thumbH}}, barW * 0.5f, style.chevron, clipIndex,
                   zOrder, paint, out);
    }
    return out;
}

} // namespace ToolEngine::SpriteUi::Elements
