// Campo de busca da Hierarchy (regras em hierarchy_filter.hpp) e os avisos da linha sob o mouse.
#include "hierarchy_panel.hpp"

#include "tooltip.hpp"
#include "tool/core/log.hpp"

namespace editor::hierarchy_panel {

namespace hf = editor::hierarchy_filter;

void HierarchyPanel::buildSearch() {
    const sui::Box box = searchBox();
    if (box.w <= 0.f) return;
    toolbar_.addSolid(box.x, box.y, box.w, box.h, colors_.field, 0.2f, 4.f);
    const float font = Metrics::kToolbarBtnFont;
    const sui::Box text = searchTextBox();
    const sui::Box inner{text.x + 6.f, text.y, text.w - 12.f, text.h};
    const float textY = box.y + (box.h - toolbar_.lineHeight(font)) * 0.5f;
    if (search_.empty() && !searching_) toolbar_.addText(inner.x, textY, T("Search, or type help"), font, theme_.textDim, inner.w);
    else drawEdit(toolbar_, inner, search_, font, searching_);
    if (search_.empty()) return;
    const sui::Box x = searchClearBox();
    toolbar_.addText(x.x + (x.w - toolbar_.layout("x", font).size.x) * 0.5f, textY, "x", font, theme_.text, x.w);
}

bool HierarchyPanel::searchDown(float lx, float ly) {
    if (!searchBox().contains(lx, ly)) return false;
    if (searchClearBox().contains(lx, ly)) {
        clearSearch();
        stopSearch();
        return true;
    }
    if (!searching_ && window_) SDL_StartTextInput(window_);
    searching_ = true;
    searchDragging_ = false;
    searchCaretTo(lx);
    searchDragging_ = true;
    return true;
}

void HierarchyPanel::searchCaretTo(float lx) {
    const ST::TextLayoutResult layout = toolbar_.layout(search_.text(), Metrics::kToolbarBtnFont);
    search_.moveCaretTo(ST::FindInsertionOffset(layout, {std::max(0.f, lx - searchTextBox().x - 6.f), 1.f}), searchDragging_);
}

void HierarchyPanel::searchKey(SDL_Keycode key, SDL_Keymod mod) {
    switch (key) {
        case SDLK_ESCAPE:   // o primeiro Esc limpa; o segundo sai do campo
            if (search_.empty()) stopSearch();
            else clearSearch();
            return;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
        case SDLK_DOWN:   // do campo para a lista
            stopSearch();
            if (model_.Selected() == hm::NoId) (void)navigate(Dd::TreeKey::Down);
            return;
        default: break;
    }
    const std::string before = search_.text();
    editKey(search_, key, mod);
    if (search_.text() != before) searchChanged();
}

void HierarchyPanel::stopSearch() {
    if (!searching_) return;
    searching_ = searchDragging_ = false;
    if (window_) SDL_StopTextInput(window_);
}

void HierarchyPanel::clearSearch() {
    search_.clear();
    searchChanged();
}

void HierarchyPanel::searchChanged() {
    const bool help = hf::IsHelp(search_.text());
    if (help && !helpShown_) {
        for (const char* line : hf::kHelpLines) tool::logInfo(T(line));
    }
    helpShown_ = help;
    const bool wasFiltering = model_.Filtering();
    if (!model_.SetFilter(hf::Parse(search_.text()))) return;
    scrollY_ = 0.f;
    if (!wasFiltering || model_.Filtering()) return;
    // Limpou: a arvore volta como estava, com o objeto selecionado a vista.
    (void)model_.SelectAndReveal(lastScenePick_);
    ensureSelectedVisible();
}

void HierarchyPanel::addRowTips(std::size_t row, const hm::Item& item, float lockX, float y) const {
    auto& tips = editor::tooltip::overflow();
    const bool pinned = model_.Pinned(item.id);
    if (pinned || model_.RowHasChildren(row)) {
        const char* text = item.id == pinHiding_ ? "The selected object is inside. Click the icon to release it."
                           : pinned              ? "Pinned: stays collapsed. Click the icon to release it."
                                                 : "Click the icon to keep this object collapsed.";
        tips.add(rect_.x + iconXOfRow(row) - 2.f, rect_.y + y, Metrics::kIcon + 4.f, rowH(), T(text));
    }
    if (item.lockedByParent) tips.add(rect_.x + lockX, rect_.y + y, Metrics::kToggle, rowH(), T("Locked by the parent object"));
}

}  // namespace editor::hierarchy_panel
