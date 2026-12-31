// Barra de camadas da Hierarchy: abas deitadas a esquerda da lista (dados em scene_layers.hpp). A aba so filtra a lista,
// pela mesma regra da busca; a Scene e o jogo continuam mostrando tudo. O que mexe na cena sai em Requests.
#include "hierarchy_panel.hpp"

#include "tooltip.hpp"

namespace editor::hierarchy_panel {

namespace hf = editor::hierarchy_filter;

std::size_t HierarchyPanel::hiddenCount() const {
    if (tab_ == kAllTab) return 0;
    return static_cast<std::size_t>(std::count_if(objectLayers_.begin(), objectLayers_.end(), [&](std::uint32_t l) { return l != tab_; }));
}

void HierarchyPanel::syncLayers(Source& src) {
    if (src.pins) { tab_ = kAllTab; tabScroll_ = 0.f; }   // cena recem-aberta: os ids sao de outra cena
    if (!src.unchanged) {
        layers_ = std::move(src.layers);
        objectLayers_.clear();
        for (const hm::Item& item : src.items) if (!hm::IsElemId(item.id)) objectLayers_.push_back(item.layer);
    }
    const auto exists = [&](std::uint64_t id) {
        return std::any_of(layers_.begin(), layers_.end(), [&](const editor::SceneLayer& l) { return l.id == id; });
    };
    if (!barVisible() || (tab_ != kAllTab && tab_ != 0 && !exists(tab_))) tab_ = kAllTab;
    if (renaming_ && renameLayer_ && !exists(renameId_)) stopRename();
    // Objeto novo nasce na aba aberta (em "All", em Default). Pede de novo ate a cena saber (desfazer e Stop voltam a "All").
    if (!layers_.empty() && src.activeLayer != tab_) pending_.push_back(Action{Act::ShowLayer, hm::NoId, tab_});
    (void)applyFilter();
}

bool HierarchyPanel::applyFilter() {
    hf::Filter filter = hf::Parse(search_.text());
    filter.layer = tab_;
    return model_.SetFilter(std::move(filter));
}

std::vector<HierarchyPanel::Tab> HierarchyPanel::tabs() const {
    std::vector<Tab> list;
    if (!barVisible()) return list;
    float y = Metrics::kHeadH + 2.f - tabScroll_;
    const auto add = [&](std::uint32_t id, std::string label, float h) {
        list.push_back({id, std::move(label), y, h});
        y += h + 2.f;
    };
    const auto named = [&](std::uint32_t id, const std::string& label) {
        add(id, label, tabLength(tabText_.layout(label, Metrics::kSmallFont).size.x));
    };
    named(kAllTab, T("All"));
    named(0u, "Default");
    for (const editor::SceneLayer& l : layers_) named(l.id, l.name);
    add(kPlusTab, "+", Metrics::kBarW);
    return list;
}

const HierarchyPanel::Tab* HierarchyPanel::tabAt(const std::vector<Tab>& list, float lx, float ly) const {
    if (lx < 0.f || lx >= barW() || ly < Metrics::kHeadH) return nullptr;
    for (const Tab& t : list) if (ly >= t.y && ly < t.y + t.h) return &t;
    return nullptr;
}

void HierarchyPanel::selectTab(std::uint32_t id) {
    tab_ = id;
    scrollY_ = 0.f;
    (void)applyFilter();
    if (lastScenePick_ == hm::NoId) return;
    (void)model_.SelectAndReveal(lastScenePick_);
    ensureSelectedVisible();
}

void HierarchyPanel::stepTab(int delta) {
    const std::vector<Tab> list = tabs();
    if (list.size() < 2) return;
    const int last = static_cast<int>(list.size()) - 2;   // o "+" nao e aba
    int at = 0;
    for (int i = 0; i <= last; ++i) if (list[static_cast<std::size_t>(i)].id == tab_) at = i;
    const Tab& next = list[static_cast<std::size_t>(std::clamp(at + delta, 0, last))];
    selectTab(next.id);
    if (next.y < Metrics::kHeadH) scrollTabs(next.y - Metrics::kHeadH);
    else if (next.y + next.h > rect_.h) scrollTabs(next.y + next.h - rect_.h);
}

void HierarchyPanel::scrollTabs(float dy) {
    const std::vector<Tab> list = tabs();
    if (list.empty()) return;
    const float total = list.back().y + list.back().h + 2.f - (Metrics::kHeadH - tabScroll_);
    tabScroll_ = std::clamp(tabScroll_ + dy, 0.f, std::max(0.f, total - (rect_.h - Metrics::kHeadH)));
}

bool HierarchyPanel::barDown(float lx, float ly) {
    barFocused_ = false;
    if (lx >= barW() || ly < Metrics::kHeadH) return false;
    barFocused_ = true;
    const std::vector<Tab> list = tabs();
    const Tab* tab = tabAt(list, lx, ly);
    if (!tab) return true;
    if (tab->id != kPlusTab) {
        selectTab(tab->id);
    } else if (!layers_.empty()) {
        pending_.push_back(Action{Act::AddLayer});
    } else {   // primeira camada da cena: o conjunto pronto ou uma vazia
        contextItems_ = {{"Add Environment, Characters, Efx, Hud", kCtxLayerSet}, {"Add empty layer", kCtxLayerEmpty}};
        contextTarget_ = hm::NoId;
        contextX_ = lx;
        contextY_ = ly;
        hoverContextItem_ = -1;
        contextOpen_ = true;
    }
    return true;
}

bool HierarchyPanel::barRightDown(float lx, float ly) {
    if (lx >= barW() || ly < Metrics::kHeadH) return false;
    const std::vector<Tab> list = tabs();
    const Tab* tab = tabAt(list, lx, ly);
    contextItems_.clear();
    if (tab && tab->id != 0 && tab->id != kAllTab && tab->id != kPlusTab) {
        menuLayer_ = tab->id;
        contextItems_ = {{"Rename layer", kCtxLayerRename}, {"Delete layer", kCtxLayerDelete}};
    }
    addBarMenuItem();
    contextTarget_ = hm::NoId;
    contextX_ = lx;
    contextY_ = ly;
    hoverContextItem_ = -1;
    contextOpen_ = true;
    return true;
}

void HierarchyPanel::addBarMenuItem() {
    contextItems_.push_back({"Organize objects", kCtxOrganize});
    contextItems_.push_back({barVisible() ? "Hide layers bar" : "Show layers bar", kCtxBar});
}

bool HierarchyPanel::applyLayerMenu(int cmd) {
    switch (cmd) {
        case kCtxBar:
            barChoice_ = !barVisible();
            if (!barVisible()) tab_ = kAllTab;
            (void)applyFilter();
            clampScroll();
            return true;
        case kCtxOrganize: pending_.push_back(Action{Act::Organize}); return true;
        case kCtxLayerSet: pending_.push_back(Action{Act::AddLayer, hm::NoId, hm::NoId, 1}); return true;
        case kCtxLayerEmpty: pending_.push_back(Action{Act::AddLayer}); return true;
        case kCtxLayerRename: beginLayerRename(menuLayer_); return true;
        case kCtxLayerDelete: pending_.push_back(Action{Act::DeleteLayer, menuLayer_}); return true;
        default: return false;
    }
}

void HierarchyPanel::beginLayerRename(std::uint32_t id) {
    const auto it = std::find_if(layers_.begin(), layers_.end(), [&](const editor::SceneLayer& l) { return l.id == id; });
    if (it == layers_.end()) return;
    stopSearch();
    renaming_ = renameLayer_ = true;
    renameDragging_ = false;
    renameId_ = id;
    rename_.setText(it->name);
    if (window_) SDL_StartTextInput(window_);
}

void HierarchyPanel::appendBar(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint, SU::UIHandle owner) {
    bar_back_.appendItems(out, rect_.x, rect_.y, 0.f, rect_.y, rect_.y + rect_.h, owner, 0u, paint);
    appendTabText(out, paint, owner);
}

namespace {

bool isUserLayerTab(std::uint32_t id) {
    return id != kAllTab && id != 0u && id != kPlusTab;
}

SU::Vec4 layerTabBg(std::uint32_t id, bool selected, bool drop, const Colors& colors) {
    if (drop) return colors.dropOn;
    if (isUserLayerTab(id)) return sui::PaletteColor(editor::palette::layerTabColor(id, selected, editor::palette::active()));
    return selected ? colors.rowSel : colors.btn;
}

}  // namespace

void HierarchyPanel::buildBar() {
    tabText_.setFontScale(editor::ui_style::textScale());
    bar_back_.clear();
    if (footerH() > 0.f) {
        const std::string note = std::to_string(hiddenCount()) + " " + T("hidden in other layers");
        toolbar_.addText(barW() + Metrics::kPad, rect_.h - Metrics::kFooterH + 2.f, note, Metrics::kSmallFont, theme_.textDim,
                         rect_.w - barW() - 2.f * Metrics::kPad);
    }
    if (!barVisible()) return;
    bar_back_.addSolid(0.f, Metrics::kHeadH, Metrics::kBarW, rect_.h - Metrics::kHeadH, colors_.field, 0.15f);
    const hm::Item* picked = model_.Find(lastScenePick_);
    const std::vector<Tab> list = tabs();
    for (std::size_t i = 0; i < list.size(); ++i) {
        const Tab& t = list[i];
        const bool drop = drag_.Phase() == Dd::DragPhase::Dragging && drag_.HoveredTarget() && drag_.HoveredTarget()->index == kTabHandle + i;
        bar_back_.addSolid(2.f, t.y, Metrics::kBarW - 4.f, t.h, layerTabBg(t.id, t.id == tab_, drop, colors_), 0.2f, 4.f);
        // Selecionado na Scene numa camada que a aba esconde: a aba dele fica sublinhada.
        if (picked && tab_ != kAllTab && t.id == picked->layer && t.id != tab_)
            bar_back_.addSolid(Metrics::kBarW - 4.f, t.y + 4.f, 2.f, t.h - 8.f, colors_.toggleOn, 0.22f);
        const float top = std::max(t.y, Metrics::kHeadH), bottom = std::min(t.y + t.h, rect_.h);
        if (bottom > top && t.id != kPlusTab) editor::tooltip::overflow().add(rect_.x, rect_.y + top, Metrics::kBarW, bottom - top, t.label);
    }
}

void HierarchyPanel::appendTabText(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint, SU::UIHandle owner) {
    const editor::palette::Palette pal = editor::palette::active();
    const bool customPal = editor::palette::activeIndex() == editor::palette::kCustomIndex;
    for (const Tab& t : tabs()) {
        tabText_.clear();
        const float room = t.h - 6.f, width = tabText_.fitted(t.label, Metrics::kSmallFont, room).width;
        const float cx = Metrics::kBarW * 0.5f, cy = t.y + t.h * 0.5f;
        const SU::Vec4 fg = (customPal && isUserLayerTab(t.id))
                                ? sui::PaletteColor(editor::palette::textOn(editor::palette::layerTabColor(t.id, t.id == tab_, pal)))
                                : theme_.text;
        tabText_.addText(cx - width * 0.5f, cy - tabText_.lineHeight(Metrics::kSmallFont) * 0.5f, t.label, Metrics::kSmallFont, fg, room);
        const std::size_t from = out.size();
        tabText_.appendItems(out, rect_.x, rect_.y, 0.f, -1e9f, 1e9f, owner, 3u, paint);
        rotateTabText(out, from, {std::round(rect_.x + cx), std::round(rect_.y + cy)});
    }
}

void HierarchyPanel::tabTargets(std::vector<Dd::DropTarget>& out) const {
    const std::vector<Tab> list = tabs();
    for (std::size_t i = 0; i < list.size(); ++i) {
        const Tab& t = list[i];
        if (t.id == kAllTab || t.id == kPlusTab || t.y + t.h <= Metrics::kHeadH) continue;
        out.push_back({sui::handleFor(kTabHandle + static_cast<std::uint32_t>(i)), {{-barW(), t.y}, {barW(), t.h}}, "hier-entity"});
    }
}

}  // namespace editor::hierarchy_panel
