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

// Maior rolagem possivel: o conteudo (so as opcoes visiveis) que nao cabe na area de lista. Zero quando tudo cabe.
float MaxPopupScroll(const Dropdown& dropdown) noexcept {
    const float content = static_cast<float>(dropdown.VisibleCount()) * dropdown.rowHeight;
    const float listH = DropdownListRect(dropdown).size.y;
    return std::max(0.0f, content - listH);
}

// Linha VISIVEL sob o ponto (indice dentro da lista filtrada), dentro da area de opcoes; NoControlIndex fora dela.
std::size_t RowAtPoint(const Dropdown& dropdown, Vec2 point) noexcept {
    const Rect list = DropdownListRect(dropdown);
    if (!IsFinite(point) || dropdown.rowHeight <= 0.0f || list.size.y <= 0.0f) return NoControlIndex;
    const bool inside = point.x >= list.position.x && point.x <= list.position.x + list.size.x &&
                        point.y >= list.position.y && point.y <= list.position.y + list.size.y;
    if (!inside) return NoControlIndex;
    // Ignora cliques na faixa da barra de rolagem quando visivel, para nao fechar nem selecionar por engano.
    constexpr DropdownStyle kDefaultStyle{};
    const float scrollReserve = kDefaultStyle.scrollbarWidth + 2.0f * kDefaultStyle.scrollbarInset;
    if (dropdown.HasScrollbar() && point.x >= list.position.x + list.size.x - scrollReserve) return NoControlIndex;
    const float row = (point.y - list.position.y + dropdown.popupScrollY) / dropdown.rowHeight;
    if (row < 0.0f || row >= static_cast<float>(dropdown.VisibleCount())) return NoControlIndex;
    return static_cast<std::size_t>(row);
}

bool RectContains(const Rect& r, Vec2 p) noexcept {
    return r.size.x > 0.0f && r.size.y > 0.0f && p.x >= r.position.x && p.x < r.position.x + r.size.x &&
           p.y >= r.position.y && p.y < r.position.y + r.size.y;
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
        ResetScrollDrag();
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
    ResetScrollDrag();
    return events;
}

DropdownEvents Dropdown::CloseOutside() noexcept {
    DropdownEvents events;
    events.closed = control.Close();
    popup_ = {};
    searchQuery.clear();
    ResetScrollDrag();
    return events;
}

bool Dropdown::PointInPopup(Vec2 point) const noexcept {
    return control.open && IsFinite(point) && popup_.Contains(point);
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
            ResetScrollDrag();
        } else {
            OpenAt(window);
            events.opened = control.open;
        }
        break;
    case DropdownKey::Escape:
        events.closed = control.Close();
        popup_ = {};
        searchQuery.clear();
        ResetScrollDrag();
        break;
    }
    return events;
}

void Dropdown::ScrollPopup(float deltaY) noexcept {
    if (!control.open) return;
    popupScrollY = std::clamp(popupScrollY + deltaY, 0.0f, MaxPopupScroll(*this));
}

std::size_t Dropdown::HoverAt(Vec2 point) noexcept {
    if (!control.open) return NoControlIndex;
    const std::size_t row = RowAtPoint(*this, point);
    if (row == NoControlIndex) return NoControlIndex;
    const std::size_t orig = VisibleToOriginal(row);
    control.highlightedIndex = orig;
    return orig;
}

bool Dropdown::HasScrollbar() const noexcept {
    if (!control.open || rowHeight <= 0.0f) return false;
    const float listH = DropdownListRect(*this).size.y;
    return listH > 0.0f && static_cast<float>(VisibleCount()) * rowHeight > listH + 0.5f;
}

bool Dropdown::PopupPointerDown(Vec2 point, const DropdownStyle& style) noexcept {
    if (!HasScrollbar()) return false;
    const Rect track = DropdownScrollbarTrackRect(*this, style);
    if (!RectContains(track, point)) return false;
    const Rect thumb = DropdownScrollbarThumbRect(*this, style);
    if (RectContains(thumb, point)) {
        scrollGrab_ = point.y - thumb.position.y;
    } else {
        const float page = DropdownListRect(*this).size.y * 0.9f;
        if (point.y < thumb.position.y) popupScrollY -= page;
        else if (point.y >= thumb.position.y + thumb.size.y) popupScrollY += page;
        popupScrollY = std::clamp(popupScrollY, 0.0f, MaxPopupScroll(*this));
        scrollGrab_ = thumb.size.y * 0.5f;
    }
    scrollDragging_ = true;
    scrollHover_ = true;
    return true;
}

bool Dropdown::PopupPointerMove(Vec2 point, const DropdownStyle& style) noexcept {
    const Rect track = DropdownScrollbarTrackRect(*this, style);
    scrollHover_ = HasScrollbar() && RectContains(track, point);
    if (!scrollDragging_) return false;
    const Rect thumb = DropdownScrollbarThumbRect(*this, style);
    const float room = track.size.y - thumb.size.y;
    if (room <= 0.0f) {
        popupScrollY = 0.0f;
        return false;
    }
    const float t = std::clamp((point.y - scrollGrab_ - track.position.y) / room, 0.0f, 1.0f);
    const float next = t * MaxPopupScroll(*this);
    const bool moved = next != popupScrollY;
    popupScrollY = next;
    return moved;
}

bool Dropdown::PopupPointerUp() noexcept {
    const bool was = scrollDragging_;
    scrollDragging_ = false;
    return was;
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
    const float listH = DropdownListRect(*this).size.y;
    const float top = static_cast<float>(pos) * rowHeight;
    const float bottom = top + rowHeight;
    if (top < popupScrollY) popupScrollY = top;
    if (bottom > popupScrollY + listH) popupScrollY = bottom - listH;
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
    const bool hasSearch = dropdown.HasSearchBar();
    if (count == 0 && !hasSearch) return {};
    const Rect button = dropdown.border;
    const std::size_t shownRows = dropdown.maxVisibleRows > 0 ? std::min(count, dropdown.maxVisibleRows) : count;
    // Mantem espaco de 1 linha quando a busca zera as opcoes, para o campo de busca nao sumir.
    const float listNatural = (count == 0 && hasSearch) ? dropdown.rowHeight
                                                        : static_cast<float>(shownRows) * dropdown.rowHeight;
    const float natural = dropdown.SearchAreaHeight() + listNatural;
    const float below = window.position.y + window.size.y - (button.position.y + button.size.y);
    const float above = button.position.y - window.position.y;
    // Abre abaixo se a lista inteira cabe ali; senao acima se couber; senao no lado com mais espaco.
    const bool opensBelow = natural <= below || (natural > above && below >= above);
    const float room = opensBelow ? below : above;
    const float height = std::max(0.0f, std::min(natural, room));
    const float top = opensBelow ? button.position.y + button.size.y : button.position.y - height;

    const float popupW = std::min(window.size.x, std::max(button.size.x, dropdown.minPopupWidth));
    const float maxLeft = window.position.x + std::max(0.0f, window.size.x - popupW);
    const float left = std::clamp(button.position.x, window.position.x, maxLeft);
    return {{left, top}, {popupW, height}};
}

Rect DropdownSearchRect(const Dropdown& dropdown, const DropdownStyle& style) noexcept {
    if (!dropdown.control.open || !dropdown.HasSearchBar()) return {};
    const Rect popup = dropdown.Popup();
    const float sh = dropdown.SearchAreaHeight();
    if (popup.size.y < sh || popup.size.x <= 8.0f) return {};
    const float pad = std::max(4.0f, style.popupBorderWidth + 3.0f);
    return {{popup.position.x + pad, popup.position.y + 4.0f},
            {std::max(0.0f, popup.size.x - 2.0f * pad), std::max(0.0f, sh - 8.0f)}};
}

Rect DropdownListRect(const Dropdown& dropdown) noexcept {
    const Rect popup = dropdown.Popup();
    const float sh = dropdown.SearchAreaHeight();
    return {{popup.position.x, popup.position.y + sh},
            {popup.size.x, std::max(0.0f, popup.size.y - sh)}};
}

Rect DropdownScrollbarTrackRect(const Dropdown& dropdown, const DropdownStyle& style) noexcept {
    if (!dropdown.HasScrollbar()) return {};
    const Rect list = DropdownListRect(dropdown);
    const float inset = style.scrollbarInset;
    const float trackH = std::max(0.0f, list.size.y - 2.0f * inset);
    const float trackX = list.position.x + list.size.x - style.scrollbarWidth - inset;
    return {{trackX, list.position.y + inset}, {style.scrollbarWidth, trackH}};
}

Rect DropdownScrollbarThumbRect(const Dropdown& dropdown, const DropdownStyle& style) noexcept {
    const Rect track = DropdownScrollbarTrackRect(dropdown, style);
    if (track.size.y <= 0.0f) return {};
    const Rect list = DropdownListRect(dropdown);
    const float content = static_cast<float>(dropdown.VisibleCount()) * dropdown.rowHeight;
    const float thumbH = std::min(track.size.y, std::max(24.0f, track.size.y * (list.size.y / content)));
    const float maxScroll = std::max(0.0f, content - list.size.y);
    const float t = maxScroll > 0.0f ? std::clamp(dropdown.popupScrollY / maxScroll, 0.0f, 1.0f) : 0.0f;
    const float thumbY = track.position.y + (track.size.y - thumbH) * t;
    return {{track.position.x + 1.0f, thumbY + 1.0f},
            {std::max(0.0f, track.size.x - 2.0f), std::max(0.0f, thumbH - 2.0f)}};
}

Rect DropdownRowRect(const Dropdown& dropdown, std::size_t index) noexcept {
    const Rect list = DropdownListRect(dropdown);
    const float top = list.position.y + static_cast<float>(index) * dropdown.rowHeight - dropdown.popupScrollY;
    return {{list.position.x, top}, {list.size.x, dropdown.rowHeight}};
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

    // Campo de busca no topo do popup quando ha mais itens que searchThreshold.
    if (dropdown.HasSearchBar()) {
        const Rect sr = DropdownSearchRect(dropdown, style);
        if (sr.size.y > 0.0f && sr.size.x > 0.0f) {
            const float srRadius = std::min(4.0f, sr.size.y * 0.25f);
            AppendBox(dropdown.handle, sr, srRadius, 1.0f, style.searchBackground, style.searchBorder, clipIndex,
                      zOrder, paint, out);
            const float sepY = popup.position.y + dropdown.SearchAreaHeight() - 1.0f;
            AppendFill(dropdown.handle,
                       {{popup.position.x + style.popupBorderWidth, sepY},
                        {std::max(0.0f, popup.size.x - 2.0f * style.popupBorderWidth), 1.0f}},
                       0.0f, style.separator, clipIndex, zOrder, paint, out);
        }
    }

    const Rect list = DropdownListRect(dropdown);
    const float rowHeight = dropdown.rowHeight;
    const float rowRadius = std::max(0.0f, style.cornerRadius - style.popupBorderWidth);
    const bool hasScroll = dropdown.HasScrollbar();
    const float scrollReserve = hasScroll ? (style.scrollbarWidth + style.scrollbarInset * 2.0f) : 0.0f;
    const auto first = static_cast<std::size_t>(std::max(0.0f, std::floor(dropdown.popupScrollY / rowHeight)));
    const auto bottomRow = std::ceil((dropdown.popupScrollY + list.size.y) / rowHeight);
    const std::size_t visibleEnd = bottomRow > 0.0f ? static_cast<std::size_t>(bottomRow) : std::size_t{0};
    const std::vector<std::size_t> vis = dropdown.VisibleIndices();   // indices originais na ordem visivel (filtro)
    const std::size_t end = std::min(vis.size(), visibleEnd);
    for (std::size_t i = first; i < end; ++i) {
        Rect row = RowInsideBorder(DropdownRowRect(dropdown, i), list, style.popupBorderWidth);
        if (hasScroll) row.size.x = std::max(0.0f, row.size.x - scrollReserve);
        if (row.size.y <= 0.0f || row.size.x <= 0.0f) continue;
        const std::size_t orig = vis[i];   // destaque e escolhida sao indices originais
        if (orig == dropdown.control.highlightedIndex) {
            AppendFill(dropdown.handle, row, rowRadius, style.highlight, clipIndex, zOrder, paint, out);
        } else if (orig == dropdown.control.selectedIndex) {
            AppendFill(dropdown.handle, row, rowRadius, style.selectedRow, clipIndex, zOrder, paint, out);
        }
    }

    // Barra de rolagem no padrao do editor (trilho + polegar arredondado, arrastavel pelo chamador).
    if (hasScroll) {
        const Rect track = DropdownScrollbarTrackRect(dropdown, style);
        const Rect thumb = DropdownScrollbarThumbRect(dropdown, style);
        const Vec4 thumbColor = (dropdown.ScrollbarDragging() || dropdown.ScrollbarHovered())
                                    ? style.scrollThumbHover
                                    : style.scrollThumb;
        AppendFill(dropdown.handle, track, 0.0f, style.scrollTrack, clipIndex, zOrder, paint, out);
        AppendFill(dropdown.handle, thumb, thumb.size.x * 0.5f, thumbColor, clipIndex, zOrder, paint, out);
    }
    return out;
}

} // namespace ToolEngine::SpriteUi::Elements
