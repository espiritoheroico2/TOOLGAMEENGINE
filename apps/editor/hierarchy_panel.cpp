// Implementacao de hierarchy_panel.hpp (plano 12, etapa 4).
#include "button_canvas.hpp"
#include "hierarchy_panel.hpp"

#include "ui_anim_color.hpp"
#include "usability_hints.hpp"
#include "window_help_icon.hpp"
#include "elm_theme.hpp"

#include <cmath>

namespace editor::hierarchy_panel {

Colors::Colors() {
    const editor::theme_colors::Colors t = editor::theme_colors::Active();
    rowSel = sui::PaletteColor(t.rowSel);
    rowHover = sui::PaletteColor(t.rowHover);
    btn = sui::PaletteColor(t.btn);
    toggleOn = sui::PaletteColor(t.text);
    toggleOff = sui::PaletteColor(t.border);
    scroll = sui::PaletteColor(t.scroll);
    menu = sui::PaletteColor(t.surface);
    field = sui::PaletteColor(t.field);
    caret = sui::PaletteColor(t.caret);
    accent = sui::PaletteColor(editor::palette::active().accent);
    pinned = sui::PaletteColor(editor::theme_colors::EnsureContrast({1.f, 0.80f, 0.16f, 1.f}, t.panel, t.text, 4.5f));   // tema claro: escurece
}

HierarchyPanel::HierarchyPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl)
    : toolbar_{text}, list_{text}, overlay_{text}, subOverlay_{text}, chrome_{text}, bar_back_{text}, tabText_{text}, sdl_{sdl} {
    // Menus (+ Create e o do botao direito) ficam acima do texto da lista. Sem isso, o texto das linhas
    // aparecia por cima do menu e as duas listas se misturavam.
    overlay_.setTextZ(Metrics::kMenuTextZ);
    subOverlay_.setTextZ(Metrics::kSubTextZ);
    // Moldura: mesmo visual do Console e do Profiler.
}

bool HierarchyPanel::handleEvent(const SDL_Event& e) {
    if (!visible_) return false;
    // Moldura primeiro: X fecha, so o grip arrasta. Soltar o botao encerra o arraste.
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) {
        const wf::Event ev = frame_.buttonAt({e.button.x, e.button.y});
        if (ev == wf::Event::Close) { closeMenus(); closeRequested_ = true; }
        if (ev == wf::Event::Help) helpRequested_ = true;
        if (ev != wf::Event::None) return true;
    }
    switch (e.type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (e.button.button == SDL_BUTTON_LEFT) return onDown(e.button.x, e.button.y, e.button.timestamp / 1000000u);
            if (e.button.button == SDL_BUTTON_RIGHT) return onRightDown(e.button.x, e.button.y);
            return contains(e.button.x, e.button.y);
        case SDL_EVENT_MOUSE_MOTION:
            return onMotion(e.motion.x, e.motion.y);
        case SDL_EVENT_MOUSE_BUTTON_UP:
            return onUp(e.button.x, e.button.y);
        case SDL_EVENT_MOUSE_WHEEL:
            if (menuOpen_ && menuBox().contains(e.wheel.mouse_x - rect_.x, e.wheel.mouse_y - rect_.y)) {
                createDropdown_.ScrollPopup(-e.wheel.y * Metrics::kRowH * 2.f);
                return true;
            }
            if (!contains(e.wheel.mouse_x, e.wheel.mouse_y)) return false;
            if (e.wheel.mouse_x - rect_.x < barW()) { scrollTabs(-e.wheel.y * Metrics::kBarW); return true; }
            scrollBy(-e.wheel.y * rowH() * Metrics::kWheelRows);
            return true;
        case SDL_EVENT_KEY_DOWN:
            return onKey(e.key.key, static_cast<SDL_Keymod>(e.key.mod));
        case SDL_EVENT_TEXT_INPUT:
            if (menuOpen_) {
                if (e.text.text) {
                    createDropdown_.TypeSearch(e.text.text);
                    createDropdown_.Layout(menuWindowRect());
                }
                return true;
            }
            if (renaming_) { rename_.insert(e.text.text); return true; }
            if (!searching_) return false;
            search_.insert(e.text.text);
            searchChanged();
            return true;
        default:
            return false;
    }
}

bool HierarchyPanel::draw(SDL_Renderer* renderer, SDL_Window* window, bool visible, Source src, Requests& out) {
  theme_ = sui::Theme{};   // cores da paleta em uso (Configuracoes > Appearance)
  colors_ = Colors{};
    const float textScale = editor::ui_style::textScale();
    toolbar_.setFontScale(textScale);
    list_.setFontScale(textScale);
    overlay_.setFontScale(textScale);
    subOverlay_.setFontScale(textScale);
    chrome_.setFontScale(textScale);
    visible_ = visible;
    window_ = window;
    menuItems_.clear();   // o menu deste quadro e refeito abaixo (drawMenus o desenha depois de todas as janelas)
    if (!visible) { closeMenus(); return true; }
    int winW = 0, winH = 0;
    SDL_GetWindowSize(window, &winW, &winH);
    if (winW <= 0 || winH <= 0) return true;
    winW_ = winW;
    winH_ = winH;
    // Primeira posicao: a esquerda, na parte de baixo, com a altura da lista (cabe ~10 linhas).
    frame_.placeIn(static_cast<float>(winW), static_cast<float>(winH), dock_, kFrameW, kFrameH, 16.f);
    const SU::Rect content = frame_.content();
    rect_ = sui::Box{content.position.x, content.position.y, content.size.x, content.size.y};
    if (!iconsTried_) {
        iconsTried_ = true;
        loadIcons(renderer);
    }
    if (src.pins) model_.LoadPins(*src.pins);
    syncLayers(src);
    if (!src.unchanged) model_.Sync(std::move(src.items), src.playing);   // cena igual: a arvore atual continua valendo
    syncSelection(src.selected);
    pinHiding_ = model_.PinHiding(lastScenePick_);
    if (model_.Pins().TakeDirty()) {
        pending_.emplace_back(Act::SavePins);
        pending_.back().pins = model_.Pins().Paths();
    }
    clampScroll();
    out.insert(out.end(), pending_.begin(), pending_.end());
    pending_.clear();

    buildToolbar();
    buildSearch();
    buildList();
    buildBar();
    buildOverlay();

    const SU::Rect frameRect = frame_.rect();
    const std::vector<SR::ClipRectGPU> clips = clipRects(frameRect);
    const sui::Box list = listBox();
    const SU::UIHandle owner = sui::handleFor(0);
    std::vector<SR::UIRenderItem> items;
    std::uint64_t paint = 1;
    appendFrame(items, paint, owner);
    sui::Canvas::appendBody(items, rect_.x, rect_.y, rect_.w, rect_.h, theme_.panel, 0.f, owner, 0u, paint);
    toolbar_.appendItems(items, rect_.x, rect_.y, 0.f, rect_.y, rect_.y + rect_.h, owner, 0u, paint);
    list_.appendItems(items, rect_.x + barW(), rect_.y, 0.f, list.y + rect_.y, list.y + rect_.y + list.h, owner, 1u, paint);
    appendBar(items, paint, owner);
    appendIcons(items, paint);
    // Menu (overlay): sai deste pacote e vai para menuItems_, desenhado por drawMenus por ultimo no quadro.
    // Sem isso, janelas desenhadas depois (ex.: Scene) cobriam o menu Create e os submenus.
    if (menuOpen_) {
        auto ddItems = ToolEngine::SpriteUi::Elements::BuildDropdownPopupItems(createDropdown_, dropdownStyle_, 0u, Metrics::kMenuZ, paint);
        for (SR::UIRenderItem& it : ddItems) {
            it.handle = owner;
            it.clipIndex = 0u;
            it.layout.resolvedPosition.x += rect_.x;
            it.layout.resolvedPosition.y += rect_.y;
        }
        paint += ddItems.size() + 1;
        menuItems_.insert(menuItems_.end(), ddItems.begin(), ddItems.end());
    }
    overlay_.appendItems(menuItems_, rect_.x, rect_.y, 0.f, -1e6f, 1e6f, owner, 0u, paint);
    subOverlay_.appendItems(menuItems_, rect_.x, rect_.y, 0.f, -1e6f, 1e6f, owner, 0u, paint);

    packet_ = extractor_.Build(++frameId_, items, nullptr, clips);
    if (!SR::IsFramePacketValid(packet_)) return true;
    return sdl_.draw(renderer, packet_);
}

// Recortes: 0 janela, 1 lista (acima do rodape), 2 moldura, 3 abas de camada.
std::vector<SR::ClipRectGPU> HierarchyPanel::clipRects(const SU::Rect& frame) const {
    const float top = rect_.y + Metrics::kHeadH;
    return {{rect_.x, rect_.y, rect_.x + rect_.w, rect_.y + rect_.h},
            {rect_.x, top, rect_.x + rect_.w, top + listBox().h},
            {frame.position.x, frame.position.y, frame.position.x + frame.size.x, frame.position.y + frame.size.y},
            {rect_.x, top, rect_.x + barW(), rect_.y + rect_.h}};
}

bool HierarchyPanel::drawMenus(SDL_Renderer* renderer) {
    if (!visible_ || menuItems_.empty()) return true;
    const std::vector<SR::ClipRectGPU> clips{{0.f, 0.f, 8192.f, 8192.f}};   // clip 0: a janela inteira, o menu pode sair do painel
    packet_ = extractor_.Build(++frameId_, menuItems_, nullptr, clips);
    menuItems_.clear();
    if (!SR::IsFramePacketValid(packet_)) return true;
    return sdl_.draw(renderer, packet_);
}

bool HierarchyPanel::inAnyMenu(float x, float y) const {
    if (!visible_) return false;
    const float lx = x - rect_.x, ly = y - rect_.y;
    return (subOpen_ != 0 && subMenuBox().contains(lx, ly)) ||
           (contextOpen_ && contextMenuBox().contains(lx, ly)) ||
           (menuOpen_ && menuBox().contains(lx, ly));
}

void HierarchyPanel::setScaleFromX(float x) {
    const sui::Box sb = scaleBox();
    if (sb.w <= 0.f) return;
    const float trackX = sb.x + scaleLabelW(sb), trackW = sb.w - scaleLabelW(sb);
    textScale_ = hierarchy_text_scale::scaleFromSlider((x - rect_.x - trackX) / trackW);
    clampScroll();
}

std::size_t HierarchyPanel::rowAt(float x, float y) const {
    const float lx = x - rect_.x - barW();
    const float ly = y - rect_.y;
    if (!listBox().contains(lx, ly)) return npos;
    const std::size_t row = static_cast<std::size_t>((ly - Metrics::kHeadH + scrollY_) / rowH());
    return row < model_.RowCount() ? row : npos;
}

Button HierarchyPanel::buttonAt(float x, float y) const {
    if (!contains(x, y)) return Button::None;
    const float lx = x - rect_.x;
    const float ly = y - rect_.y;
    for (const auto& [box, which] : buttons_) if (box.contains(lx, ly)) return which;
    return Button::None;
}

int HierarchyPanel::contextItemAt(float x, float y) const {
    if (!contextOpen_) return -1;
    const sui::Box menu = contextMenuBox();
    const float lx = x - rect_.x;
    const float ly = y - rect_.y;
    if (!menu.contains(lx, ly)) return -1;
    const int index = static_cast<int>((ly - menu.y) / Metrics::kRowH);
    return index < static_cast<int>(contextItems_.size()) ? index : -1;
}

int HierarchyPanel::subItemAt(float x, float y) const {
    if (subOpen_ == 0) return -1;
    const sui::Box sub = subMenuBox();
    const float lx = x - rect_.x;
    const float ly = y - rect_.y;
    if (!sub.contains(lx, ly)) return -1;
    const int index = static_cast<int>((ly - sub.y) / Metrics::kRowH);
    return index < hm::kElemKindCount ? index : -1;
}

sui::Box HierarchyPanel::subMenuBox() const {
    const float h = Metrics::kRowH * static_cast<float>(hm::kElemKindCount);
    const float w = Metrics::kSubMenuW;
    sui::Box parent;
    float rowY = 0.f;
    if (subOpen_ == 2) {
        parent = menuBox();
        rowY = parent.y;
        const auto vis = createDropdown_.VisibleIndices();
        for (std::size_t i = 0; i < vis.size(); ++i) {
            if (vis[i] == static_cast<std::size_t>(kCreateCount)) {
                rowY = ToolEngine::SpriteUi::Elements::DropdownRowRect(createDropdown_, i).position.y;
                break;
            }
        }
    } else {
        parent = contextMenuBox();
        int at = 0;
        for (std::size_t i = 0; i < contextItems_.size(); ++i) if (contextItems_[i].cmd == kCtxAddElem) at = static_cast<int>(i);
        rowY = parent.y + Metrics::kRowH * static_cast<float>(at);
    }
    // Abre a direita do item na viewport SDL; se nao couber, vira a esquerda via ComputeSubmenuRect.
    const SU::Rect r = ToolEngine::SpriteUi::Widgets::ComputeSubmenuRect(
        {{parent.x, rowY}, {parent.w, Metrics::kRowH}}, {w, h}, menuWindowRect(), 0.f);
    return {r.position.x, r.position.y, r.size.x, r.size.y};
}

void HierarchyPanel::syncCreateDropdown() {
    createDropdown_.control.options.clear();
    createDropdown_.control.options.reserve(static_cast<std::size_t>(kMenuRows));
    for (int i = 0; i < kCreateCount; ++i) {
        createDropdown_.control.options.emplace_back(T(editor::kCreateRegistry[i].label));
    }
    createDropdown_.control.options.emplace_back(std::string(T("Canvas element")) + "  >");
    createDropdown_.rowHeight = Metrics::kRowH;
    createDropdown_.maxVisibleRows = 12;
    createDropdown_.searchThreshold = 12;
    createDropdown_.minPopupWidth = std::min(Metrics::kMenuW, std::max(160.f, rect_.w - Metrics::kPad));
    const float btnH = Metrics::kToolbarBtnH;
    const float btnY = (Metrics::kToolbarH - btnH) * 0.5f;
    const float btnW = !buttons_.empty() ? buttons_[0].first.w : 80.f;
    createDropdown_.border = {{createX_, btnY}, {btnW, btnH}};
}

void HierarchyPanel::closeMenus() {
    if (menuOpen_ && window_ && !renaming_ && !searching_) SDL_StopTextInput(window_);
    (void)createDropdown_.CloseOutside();
    menuOpen_ = false;
    contextOpen_ = false;
    subOpen_ = 0;
    hoverSub_ = -1;
}

int HierarchyPanel::toggleAt(float lx) const {
    const float listW = listBox().w;
    const float lockX = listW - Metrics::kToggle - Metrics::kPad;
    const float eyeX = lockX - Metrics::kToggle - Metrics::kToggleGap;
    if (lx >= lockX && lx < lockX + Metrics::kToggle) return 1;
    if (lx >= eyeX && lx < eyeX + Metrics::kToggle) return 0;
    return -1;
}

void HierarchyPanel::syncSelection(hm::Id scenePick) {
    for (const Action& a : pending_) {
        if (a.act == Act::Select) return;
    }
    if (scenePick == lastScenePick_) return;
    (void)model_.SelectAndReveal(scenePick);
    if (scenePick == hm::NoId) {
        lastScenePick_ = scenePick;
    } else if (model_.Selected() == scenePick) {
        ensureSelectedVisible();
        lastScenePick_ = scenePick;
    } else if (!model_.Find(scenePick) || model_.Filtering() || model_.PinHiding(scenePick) != hm::NoId) {
        lastScenePick_ = scenePick;   // sem linha para marcar: nao tenta de novo a cada quadro
    }
}

void HierarchyPanel::ensureSelectedVisible() {
    const hm::Id id = model_.Selected();
    for (std::size_t row = 0; row < model_.RowCount(); ++row) {
        if (model_.IdOfRow(row) != id) continue;
        const float top = static_cast<float>(row) * rowH();
        const float bottom = top + rowH();
        if (top < scrollY_) scrollY_ = top;
        if (bottom > scrollY_ + listBox().h) scrollY_ = bottom - listBox().h;
        clampScroll();
        return;
    }
}

void HierarchyPanel::applyOutcome(const hm::Outcome& out) {
    if (out.selectionChanged) {
        lastScenePick_ = model_.Selected();
        pending_.push_back(Action{Act::Select, model_.Selected()});
    }
    if (out.activate != hm::NoId && !hm::IsElemId(out.activate)) pending_.push_back(Action{Act::Activate, out.activate});
}

bool HierarchyPanel::onDown(float x, float y, std::uint64_t ticks) {
    if (subOpen_ != 0) {   // submenu de tipos: pode sair da moldura do painel
        const int sub = subItemAt(x, y);
        if (sub >= 0) {
            pending_.push_back(Action{Act::AddElem, subOpen_ == 1 ? contextTarget_ : hm::NoId, hm::NoId, sub, {}});
            closeMenus();
            return true;
        }
    }
    if (contextOpen_) {
        const int item = contextItemAt(x, y);
        if (item >= 0 && contextItems_[static_cast<std::size_t>(item)].cmd == kCtxAddElem) {   // abre o submenu e mantem o menu
            subOpen_ = 1;
            return true;
        }
        closeMenus();
        if (item >= 0) {
            applyContextAction(contextItems_[static_cast<std::size_t>(item)].cmd);
            return true;
        }
        if (!contains(x, y)) { focused_ = false; return false; }
        return true;
    }
    if (menuOpen_) {
        const SU::Vec2 lp{x - rect_.x, y - rect_.y};
        if (createDropdown_.PopupPointerDown(lp, dropdownStyle_)) return true;
        const std::size_t over = createDropdown_.HoverAt(lp);
        if (over == static_cast<std::size_t>(kCreateCount)) {   // "Canvas element >": abre o submenu e mantem o menu
            subOpen_ = 2;
            return true;
        }
        const auto ev = createDropdown_.ChooseAt(lp, menuWindowRect());
        // Clique na busca ou area vazia da lista mantem o menu aberto.
        if (!ev.closed && menuBox().contains(lp.x, lp.y)) return true;
        const std::size_t sel = createDropdown_.control.selectedIndex;
        closeMenus();
        if (ev.closed && sel < static_cast<std::size_t>(kCreateCount)) {
            pending_.push_back(Action{Act::Create, hm::NoId, hm::NoId, static_cast<int>(sel), {}});
            return true;
        }
        if (!contains(x, y)) { focused_ = false; return false; }
        return true;
    }
    if (!contains(x, y)) {
        focused_ = barFocused_ = false;
        if (renaming_) commitRename();
        stopSearch();
        closeMenus();
        return false;
    }
    focused_ = true;
    if (renaming_ && !renameField().contains(x - rect_.x - barW(), y - rect_.y)) commitRename();
    if (searchDown(x - rect_.x, y - rect_.y)) return true;
    stopSearch();
    if (barDown(x - rect_.x, y - rect_.y)) return true;
    if (bar_.pointerDown(x - rect_.x - barW(), y - rect_.y, scrollY_)) {   // barra de rolagem unica: polegar arrasta, trilho pagina
        clampScroll();
        return true;
    }
    if (renaming_) {
        moveRenameCaret(x, y);
        renameDragging_ = true;
        return true;
    }
    if (scaleBox().contains(x - rect_.x, y - rect_.y)) {   // slider de texto: o clique ja ajusta, e o arraste segue
        scaleDrag_ = true;
        setScaleFromX(x);
        return true;
    }
    switch (buttonAt(x, y)) {
        case Button::Create:
            syncCreateDropdown();
            createDropdown_.control.selectedIndex = ToolEngine::SpriteUi::Widgets::NoControlIndex;
            createDropdown_.states.focused = true;
            (void)createDropdown_.KeyPressed(ToolEngine::SpriteUi::Elements::DropdownKey::Down, menuWindowRect());
            menuOpen_ = createDropdown_.control.open;
            if (menuOpen_ && window_) SDL_StartTextInput(window_);
            return true;
        case Button::Duplicate:
            if (model_.Selected() != hm::NoId) pending_.push_back(Action{Act::Duplicate, model_.Selected()});
            return true;
        case Button::Delete:
            if (model_.Selected() != hm::NoId) pending_.push_back(Action{Act::Delete, model_.Selected()});
            return true;
        case Button::None: break;
    }
    const std::size_t row = rowAt(x, y);
    if (row == npos) return true;
    const hm::Id id = model_.IdOfRow(row);
    const float lx = x - rect_.x - barW();
    const float expanderX = static_cast<float>(model_.DepthOfRow(row)) * Metrics::kIndent + Metrics::kPad;
    if (model_.RowHasChildren(row) && lx >= expanderX && lx < expanderX + Metrics::kExpander) {
        applyOutcome(model_.Toggle(id));
        return true;
    }
    // Icone: prende (fica recolhido) ou solta. Objeto sem filhos nao tem o que recolher.
    const float iconX = iconXOfRow(row);
    if (lx >= iconX - 2.f && lx < iconX + Metrics::kIcon + 2.f && (model_.RowHasChildren(row) || model_.Pinned(id))) {
        model_.TogglePin(id);
        clampScroll();
        return true;
    }
    const bool isElem = hm::IsElemId(id);   // linha de elemento de UI: sem olho, cadeado, foco nem arraste
    const int toggle = isElem ? -1 : toggleAt(lx);
    if (toggle == 0) { pending_.push_back(Action{Act::ToggleHidden, id}); return true; }
    if (toggle == 1) { pending_.push_back(Action{Act::ToggleLocked, id}); return true; }
    const bool doubleClick = id == lastClickId_ && ticks - lastClickMs_ < Metrics::kDoubleClickMs;
    lastClickId_ = id;
    lastClickMs_ = ticks;
    applyOutcome(model_.Select(id));
    lastScenePick_ = model_.Selected();
    if (isElem) {   // clicar no elemento sempre pede a selecao (mesmo se a linha ja estava marcada no modelo)
        pending_.push_back(Action{Act::Select, id});
        return true;
    }
    if (doubleClick) pending_.push_back(Action{Act::Activate, id});
    (void)drag_.PointerDown(sui::handleFor(static_cast<std::uint32_t>(row + 1)), SU::Vec2{x - rect_.x - barW(), y - rect_.y},
                            Dd::DragPayload{"hier-entity", std::to_string(id)});
    if (const hm::Item* it = model_.Find(id)) dragref::press("hier-entity", it->label, x, y);   // campos de referencia do Inspector
    return true;
}

bool HierarchyPanel::onRightDown(float x, float y) {
    if (!contains(x, y)) {
        focused_ = false;
        if (renaming_) commitRename();
        stopSearch();
        closeMenus();
        return false;
    }
    focused_ = true;
    stopSearch();
    closeMenus();
    if (renaming_ && !renameField().contains(x - rect_.x - barW(), y - rect_.y)) commitRename();
    if (barRightDown(x - rect_.x, y - rect_.y)) return true;
    const std::size_t row = rowAt(x, y);
    if (row == npos) {   // vazio da lista: so o item da barra de camadas
        if (y - rect_.y < Metrics::kHeadH) return true;
        contextTarget_ = hm::NoId;
        contextItems_.clear();
        addBarMenuItem();
        contextX_ = x - rect_.x;
        contextY_ = y - rect_.y;
        hoverContextItem_ = -1;
        contextOpen_ = true;
        return true;
    }
    contextTarget_ = model_.IdOfRow(row);
    contextX_ = x - rect_.x;
    contextY_ = y - rect_.y;
    hoverContextItem_ = -1;
    if (model_.Selected() != contextTarget_) applyOutcome(model_.Select(contextTarget_));
    if (hm::IsElemId(contextTarget_)) pending_.push_back(Action{Act::Select, contextTarget_});
    buildContextItems();
    contextOpen_ = true;
    return true;
}

void HierarchyPanel::buildContextItems() {
    contextItems_.clear();
    const hm::Item* item = model_.Find(contextTarget_);
    if (hm::IsElemId(contextTarget_)) {
        contextItems_ = {{"Rename", kCtxRename}, {"Duplicate", kCtxDuplicate}, {"Move up", kCtxMoveUp},
                         {"Move down", kCtxMoveDown}, {"Delete", kCtxDelete}};
        if (item && item->isWindow) contextItems_.push_back({"Add element", kCtxAddElem});
        return;
    }
    if (item && item->protectedItem) {
        contextItems_ = {{"Focus", kCtxFocus}, {"Edit individual", kCtxEditIndividual}, {"Rename", kCtxRename},
                         {"Hide / Show", kCtxHide}, {"Lock / Unlock", kCtxLock}};
    } else {
        contextItems_ = {{"Focus", kCtxFocus}, {"Edit individual", kCtxEditIndividual}, {"Rename", kCtxRename}, {"Duplicate", kCtxDuplicate},
                         {"Delete", kCtxDelete}, {"Hide / Show", kCtxHide}, {"Lock / Unlock", kCtxLock}};
    }
    if (item && item->kind == hm::Kind::Canvas) contextItems_.push_back({"Add element", kCtxAddElem});
    addBarMenuItem();
}

void HierarchyPanel::applyContextAction(int cmd) {
    if (applyLayerMenu(cmd) || contextTarget_ == hm::NoId) return;
    switch (cmd) {
        case kCtxFocus: pending_.push_back(Action{Act::Activate, contextTarget_}); break;
        case kCtxEditIndividual: pending_.push_back(Action{Act::EditIndividual, contextTarget_}); break;
        case kCtxRename: beginRename(contextTarget_); break;
        case kCtxDuplicate: pending_.push_back(Action{Act::Duplicate, contextTarget_}); break;
        case kCtxDelete: pending_.push_back(Action{Act::Delete, contextTarget_}); break;
        case kCtxHide: pending_.push_back(Action{Act::ToggleHidden, contextTarget_}); break;
        case kCtxLock: pending_.push_back(Action{Act::ToggleLocked, contextTarget_}); break;
        case kCtxMoveUp: pending_.push_back(Action{Act::MoveUp, contextTarget_}); break;
        case kCtxMoveDown: pending_.push_back(Action{Act::MoveDown, contextTarget_}); break;
        default: break;
    }
}

bool HierarchyPanel::onMotion(float x, float y) {
    if (scaleDrag_) { setScaleFromX(x); return true; }   // arraste do slider de texto segue o mouse
    if (bar_.pointerMove(x - rect_.x - barW(), y - rect_.y, scrollY_)) clampScroll();
    if (bar_.dragging()) return true;   // o arraste segue com o mouse fora da lista
    if (renameDragging_ && renaming_) {
        moveRenameCaret(x, y);
        return true;
    }
    if (searchDragging_) { searchCaretTo(x - rect_.x); return true; }
    if (menuOpen_) {
        const SU::Vec2 lp{x - rect_.x, y - rect_.y};
        if (createDropdown_.PopupPointerMove(lp, dropdownStyle_)) return true;
        const std::size_t over = createDropdown_.HoverAt(lp);
        if (over != ToolEngine::SpriteUi::Widgets::NoControlIndex) {
            subOpen_ = over == static_cast<std::size_t>(kCreateCount) ? 2 : (subOpen_ == 2 ? 0 : subOpen_);
        }
    }
    if (subOpen_ != 0) hoverSub_ = subItemAt(x, y);
    const bool dragging = drag_.Phase() != Dd::DragPhase::Idle;
    if (dragging) (void)drag_.PointerMove(SU::Vec2{x - rect_.x - barW(), y - rect_.y}, buildTargets());
    // Q-208: sem hover de linha fora da lista nem sob menu aberto (so o menu reage ao mouse).
    hoverRow_ = contains(x, y) && !(menuOpen_ || contextOpen_ || subOpen_ != 0) ? rowAt(x, y) : npos;
    hoverButton_ = buttonAt(x, y);
    if (contextOpen_) {
        const int over = contextItemAt(x, y);
        if (over >= 0) subOpen_ = contextItems_[static_cast<std::size_t>(over)].cmd == kCtxAddElem ? 1 : (subOpen_ == 1 ? 0 : subOpen_);
        if (over >= 0 || subItemAt(x, y) < 0) hoverContextItem_ = over;
    }
    return dragging || contains(x, y) || inAnyMenu(x, y);
}

bool HierarchyPanel::onUp(float x, float y) {
    if (menuOpen_ && createDropdown_.PopupPointerUp()) return true;
    if (scaleDrag_) { scaleDrag_ = false; return true; }
    if (bar_.pointerUp()) return true;
    if (renameDragging_ || searchDragging_) {
        renameDragging_ = searchDragging_ = false;
        return true;
    }
    if (drag_.Phase() == Dd::DragPhase::Idle) return contains(x, y) || inAnyMenu(x, y);
    const auto result = drag_.PointerUp(SU::Vec2{x - rect_.x - barW(), y - rect_.y}, buildTargets());
    const hm::Id child = result ? hm::ParseId(result->payload.data) : hm::NoId;   // NoId: o que foi arrastado nao e objeto da cena
    if (child != hm::NoId) dropOn(*result, child);
    return true;
}

void HierarchyPanel::dropOn(const Dd::DropResult& result, hm::Id child) {
    if (result.target.index == 0) { pending_.push_back(Action{Act::Detach, child}); return; }
    if (result.target.index >= kTabHandle) {   // soltou numa aba: muda o objeto e os filhos de camada
        const std::vector<Tab> list = tabs();
        const std::size_t tab = result.target.index - kTabHandle;
        if (tab < list.size()) pending_.push_back(Action{Act::SetLayer, child, list[tab].id});
        return;
    }
    if (result.target.index < kZoneBase) return;
    const std::size_t idx = result.target.index - kZoneBase;
    const std::size_t row = idx / 3u;
    const int zone = static_cast<int>(idx % 3u);
    const hm::Id target = model_.IdOfRow(row);
    if (hm::IsElemId(child)) {   // preserva Element -> Window / Element -> Canvas do Processo 044
        if (zone != 1) return;
        const hm::Item* p = model_.Find(target);
        if (p && p->kind == hm::Kind::Canvas && (target & 0x0000FFFFFFFFFFFFull) == (child & 0x0000FFFFFFFFFFFFull)) {
            pending_.push_back(Action{Act::Detach, child});
            return;
        }
        if (model_.CanReparent(child, target)) pending_.push_back(Action{Act::Reparent, child, target});
        return;
    }
    if (zone == 1) {
        if (model_.CanReparent(child, target)) pending_.push_back(Action{Act::Reparent, child, target});
        return;
    }
    if (child == target) return;
    const bool firstChild = zone == 2 && model_.RowHasChildren(row) && model_.RowExpanded(row);
    const hm::Item* ti = model_.Find(target);
    const hm::Id newParent = firstChild ? target : (ti ? ti->parent : hm::NoId);
    if (newParent != hm::NoId && !model_.CanReparent(child, newParent)) return;
    pending_.push_back(Action{Act::Reorder, child, target, firstChild ? 3 : zone});
}

std::vector<Dd::DropTarget> HierarchyPanel::buildTargets() const {
    std::vector<Dd::DropTarget> targets;
    const sui::Box list = listBox();
    targets.push_back({sui::handleFor(0), {{0.f, Metrics::kHeadH}, {list.w, list.h}}, "hier-entity"});
    const auto range = visibleRange();
    for (std::size_t row = range.first; row < range.first + range.count; ++row) {
        const hm::Item* item = model_.Find(model_.IdOfRow(row));
        if (!item) continue;
        const float y = rowTop(row), h = rowH();
        const std::uint32_t base = kZoneBase + static_cast<std::uint32_t>(row) * 3u;
        if (item->kind == hm::Kind::Element) {
            if (item->isWindow) targets.push_back({sui::handleFor(base + 1u), {{0.f, y}, {list.w, h}}, "hier-entity"});
            continue;
        }
        const float top = h * 0.25f, mid = h * 0.50f;
        targets.push_back({sui::handleFor(base + 0u), {{0.f, y}, {list.w, top}}, "hier-entity"});
        targets.push_back({sui::handleFor(base + 1u), {{0.f, y + top}, {list.w, mid}}, "hier-entity"});
        targets.push_back({sui::handleFor(base + 2u), {{0.f, y + top + mid}, {list.w, h - top - mid}}, "hier-entity"});
    }
    tabTargets(targets);
    return targets;
}

bool HierarchyPanel::onKey(SDL_Keycode key, SDL_Keymod mod) {
    if (renaming_) {
        renameKey(key, mod);
        return true;
    }
    if (menuOpen_) {
        using DK = ToolEngine::SpriteUi::Elements::DropdownKey;
        createDropdown_.states.focused = true;
        if (key == SDLK_BACKSPACE) {
            createDropdown_.BackspaceSearch();
            createDropdown_.Layout(menuWindowRect());
            return true;
        }
        if (key == SDLK_UP) { (void)createDropdown_.KeyPressed(DK::Up, menuWindowRect()); return true; }
        if (key == SDLK_DOWN) { (void)createDropdown_.KeyPressed(DK::Down, menuWindowRect()); return true; }
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            const auto ev = createDropdown_.KeyPressed(DK::Enter, menuWindowRect());
            const std::size_t sel = createDropdown_.control.selectedIndex;
            if (sel == static_cast<std::size_t>(kCreateCount)) {
                (void)createDropdown_.KeyPressed(DK::Down, menuWindowRect());
                subOpen_ = 2;
                return true;
            }
            closeMenus();
            if (ev.closed && sel < static_cast<std::size_t>(kCreateCount)) {
                pending_.push_back(Action{Act::Create, hm::NoId, hm::NoId, static_cast<int>(sel), {}});
            }
            return true;
        }
        if (key == SDLK_ESCAPE) { closeMenus(); return true; }
        return true;
    }
    if (searching_) {
        searchKey(key, mod);
        return true;
    }
    if (!focused_) return false;
    if (barFocused_ && (key == SDLK_UP || key == SDLK_DOWN || key == SDLK_LEFT || key == SDLK_RIGHT)) {
        stepTab(key == SDLK_UP || key == SDLK_LEFT ? -1 : 1);
        return true;
    }
    switch (key) {
        case SDLK_UP: return navigate(Dd::TreeKey::Up);
        case SDLK_DOWN: return navigate(Dd::TreeKey::Down);
        case SDLK_LEFT: return navigate(Dd::TreeKey::Left);
        case SDLK_RIGHT: return navigate(Dd::TreeKey::Right);
        case SDLK_RETURN:
        case SDLK_KP_ENTER: return navigate(Dd::TreeKey::Enter);
        case SDLK_F2:
            beginRename(model_.Selected());
            return true;
        case SDLK_DELETE:   // mesmo pedido do botao Delete
            if (model_.Selected() != hm::NoId) pending_.push_back(Action{Act::Delete, model_.Selected()});
            return true;
        case SDLK_ESCAPE:
            if (drag_.Phase() != Dd::DragPhase::Idle) drag_.Cancel();
            closeMenus();
            if (!search_.empty()) clearSearch();
            return true;
        default: return false;
    }
}

void HierarchyPanel::beginRename(hm::Id id) {
    const hm::Item* item = model_.Find(id);
    if (!item) return;
    stopSearch();
    renaming_ = true;
    renameDragging_ = renameLayer_ = false;
    renameId_ = id;
    rename_.setText(hm::IsElemId(id) ? item->editText : item->label);
    if (window_) SDL_StartTextInput(window_);
}

void HierarchyPanel::stopRename() {
    renaming_ = false;
    renameDragging_ = renameLayer_ = false;
    rename_.clear();
    if (window_) SDL_StopTextInput(window_);
}

void HierarchyPanel::renameKey(SDL_Keycode key, SDL_Keymod mod) {
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER) commitRename();
    else if (key == SDLK_ESCAPE) stopRename();
    else editKey(rename_, key, mod);
}

void HierarchyPanel::editKey(cm::LineEdit& field, SDL_Keycode key, SDL_Keymod mod) {
    const bool extend = (mod & SDL_KMOD_SHIFT) != 0;
    if ((mod & SDL_KMOD_CTRL) != 0) {
        switch (key) {
            case SDLK_A: field.selectAll(); return;
            case SDLK_C:
                if (field.hasSelection()) SDL_SetClipboardText(field.selectedText().c_str());
                return;
            case SDLK_X:
                if (field.hasSelection()) {
                    SDL_SetClipboardText(field.selectedText().c_str());
                    field.eraseSelection();
                }
                return;
            case SDLK_V: {
                char* text = SDL_GetClipboardText();
                if (!text) break;
                const std::string pasted(text);
                SDL_free(text);
                field.insert(pasted.substr(0, pasted.find_first_of("\r\n")));
                return;
            }
            default: break;
        }
    }
    switch (key) {
        case SDLK_BACKSPACE: field.backspace(); break;
        case SDLK_DELETE: field.del(); break;
        case SDLK_LEFT: field.left(extend); break;
        case SDLK_RIGHT: field.right(extend); break;
        case SDLK_HOME: field.home(extend); break;
        case SDLK_END: field.end(extend); break;
        default: break;
    }
}

void HierarchyPanel::moveRenameCaret(float x, float y) {
    const sui::Box field = renameField();
    const ST::TextLayoutResult layout = list_.layout(rename_.text(), listFont());
    const std::size_t caret = ST::FindInsertionOffset(layout, {std::max(0.f, x - rect_.x - barW() - field.x),
                                                              std::max(0.f, y - rect_.y - field.y)});
    rename_.moveCaretTo(caret, renameDragging_);
}

sui::Box HierarchyPanel::renameField() const {
    if (renameLayer_) return {4.f, Metrics::kHeadH + 4.f, std::min(150.f, listBox().w - 8.f), editor::ui_type::kControlH};
    const std::size_t row = findRow(renameId_);
    if (row == npos) return {};
    const float x = static_cast<float>(model_.DepthOfRow(row)) * Metrics::kIndent + Metrics::kPad + labelOffset();
    return {x, rowTop(row) + 2.f, listBox().w - x - Metrics::kToggle * 2.f - Metrics::kPad * 2.f, rowH() - 4.f};
}

void HierarchyPanel::addKindIcon(float x, float y, hm::Kind kind, bool pinned, bool dim) {
    const float alpha = dim ? 0.45f : 1.f;
    IconCell cell = kDotCell;
    switch (kind) {
        case hm::Kind::Canvas: cell = kSquareCell; break;
        case hm::Kind::Light: cell = kTriangleCell; break;
        case hm::Kind::Audio: cell = kDiamondCell; break;
        case hm::Kind::Particles: cell = kDotsCell; break;
        default: break;
    }
    if (pinned) addIcon(x - 2.f, y - 2.f, Metrics::kIcon + 4.f, cell, colors_.pinned);   // a mesma forma, maior, por baixo: vira a borda
    addIcon(x, y, Metrics::kIcon, cell, colors_.kinds[static_cast<std::size_t>(kind)] * alpha);
    if (kind == hm::Kind::Camera) addIcon(x, y, Metrics::kIcon, kRingCell, sui::Srgb(1.f, 1.f, 1.f) * alpha);
}

void HierarchyPanel::appendIcons(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint) const {
    if (!iconsReady_) return;
    const SU::UIHandle owner = sui::handleFor(0);
    for (const IconDraw& d : icons_) {
        SR::UISprite sprite;
        sprite.atlasId = sui::kIconSlice;
        sprite.uvRect = {static_cast<float>(d.cell * kIconCell) / kAtlasW, 0.f, static_cast<float>(kIconCell) / kAtlasW, 1.f};
        sprite.sizePixels = {d.size, d.size};
        const float cx = rect_.x + barW() + d.x + d.size * 0.5f;
        const float cy = rect_.y + d.y + d.size * 0.5f;
        const auto item = SR::MakeSpriteItem(owner, sprite, {cx, cy}, 0.f, 1u, 0.3f, paint++);
        if (!item) continue;
        out.push_back(*item);
        out.back().tintPremultipliedLinear = d.tint;
    }
}

void HierarchyPanel::appendFrame(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint, SU::UIHandle owner) {
    SW::WindowFrameState state;
    state.active = true;
    state.dragging = frame_.dragging();
    state.docked = frame_.docked();
    frameColors_ = editor::window_palette::Standard();
    auto frameItems = SW::BuildWindowFrameItems(owner, frame_.rect(), frame_.metrics(), state, frameColors_, -2.f, paint);
    paint += frameItems.size() + 1;
    out.insert(out.end(), frameItems.begin(), frameItems.end());

    // "?" (circulo) logo depois do grip; o nome em negrito (duas passadas, 0,7 px).
    const SU::Rect title = frame_.titleRect();
    const SU::Rect help = frame_.helpRect();
    auto helpItems = window_help_icon::BuildCircleItems(owner, help, window_help_icon::Bubble(help), -1.9f, paint);
    out.insert(out.end(), helpItems.begin(), helpItems.end());
    const float size = editor::ui_type::kTitle;
    const float titleX = frame_.titleTextX();
    const float titleW = title.position.x + title.size.x - titleX;
    const float ty = title.position.y + (title.size.y - chrome_.lineHeight(size)) * 0.5f;
    chrome_.clear();
    const SU::Vec2 qo = window_help_icon::GlyphOrigin(help, chrome_.layout("?", Metrics::kFont));
    chrome_.addText(qo.x, qo.y, std::string("?"), Metrics::kFont, theme_.text, help.size.x);
    chrome_.addText(titleX, ty, std::string(T("Hierarchy")), size, theme_.text, titleW);
    chrome_.addText(titleX + 0.7f, ty, std::string(T("Hierarchy")), size, theme_.text, titleW);
    chrome_.appendItems(out, 0.f, 0.f, 0.f, -1e9f, 1e9f, owner, 2u, paint);

    // Grip: 2 colunas x 3 pontos, no centro do icone.
    const SU::Rect grip = frame_.gripRect();
    const float cx = grip.position.x + grip.size.x * 0.5f, cy = grip.position.y + grip.size.y * 0.5f;
    for (int c = 0; c < 2; ++c) {
        for (int r = 0; r < 3; ++r) {
            out.push_back(sui::Canvas::solidItem(cx - 3.f + 4.f * static_cast<float>(c), cy - 4.f + 4.f * static_cast<float>(r),
                                                 2.f, 2.f, theme_.textDim, 0.95f, owner, 2u, paint++));
        }
    }
}

void HierarchyPanel::buildToolbar() {
    toolbar_.clear();
    buttons_.clear();
    createX_ = Metrics::kPad;
    // Duplicate e Delete so agem com um objeto selecionado: sem ele ficam apagados (antes o clique nao fazia nada, sem aviso).
    const hm::Item* selItem = model_.Find(model_.Selected());
    const bool allowDupDel = selItem != nullptr && !selItem->protectedItem;
    const editor::usability::HierarchyToolbar state = editor::usability::HierarchyToolbarState(model_.Selected() != hm::NoId);
    float x = addButton(Button::Create, T("+ Create"), createX_, state.create);
    x = addButton(Button::Duplicate, T("Duplicate"), x, state.duplicate && allowDupDel);
    (void)addButton(Button::Delete, T("Delete"), x, state.remove && allowDupDel);
    // Slider de texto (a direita da barra): rotulo "Text", trilho e polegar na posicao da escala atual.
    const sui::Box sb = scaleBox();
    if (sb.w <= 0.f) return;
    const float mid = sb.y + sb.h * 0.5f;
    const float labelW = scaleLabelW(sb);
    const float trackX = sb.x + labelW, trackW = sb.w - labelW;
    const float textY = mid - toolbar_.lineHeight(Metrics::kToolbarBtnFont) * 0.5f;
    if (labelW > 0.f) toolbar_.addText(sb.x, textY, T("Text"), Metrics::kToolbarBtnFont, theme_.textDim, labelW - 4.f);
    toolbar_.addSolid(trackX, mid - 1.f, trackW, 2.f, colors_.btn, 0.2f);
    const float knobX = trackX + hierarchy_text_scale::sliderPos(textScale_) * trackW;
    toolbar_.addSolid(knobX - 6.f, mid - 6.f, 12.f, 12.f, colors_.toggleOn, 0.21f, 6.f);   // polegar redondo, nao uma barra
}   // o clique no slider e tratado em onDown (scaleBox), antes dos botoes

float HierarchyPanel::addButton(Button which, const char* label, float x, bool enabled) {
    button_canvas::Options look{.z = 0.2f, .font = Metrics::kToolbarBtnFont};
    if (which == Button::Duplicate) look.icon = tool_icons::Icon::Duplicate;
    if (which == Button::Delete) look.icon = tool_icons::Icon::Delete;
    const float w = button_canvas::width(toolbar_, label, Metrics::kToolbarBtnH, look);
    const float h = Metrics::kToolbarBtnH;
    const float y = (Metrics::kToolbarH - h) * 0.5f;
    const float hot = editor::uianim::level(editor::uianim::key(editor::uianim::kHierBtn, static_cast<std::uint64_t>(which)), enabled && hoverButton_ == which);
    button_canvas::draw(toolbar_, {x, y, w, h}, label, {editor::uianim::mix(colors_.btn, colors_.rowHover, hot), {}, enabled ? theme_.text : theme_.textDim}, look);
    buttons_.push_back({sui::Box{x, y, w, h}, which});
    return x + w + Metrics::kBtnGap;
}

void HierarchyPanel::buildList() {
    list_.clear();
    icons_.clear();
    const sui::Box list = listBox();
    const auto range = visibleRange();
    for (std::size_t row = range.first; row < range.first + range.count; ++row) addRow(row, list);
    if (renaming_ && renameLayer_) {   // campo do nome da camada, por cima da lista, ao lado das abas
        const sui::Box field = renameField();
        list_.addSolid(field.x, field.y, field.w, field.h, colors_.field, 0.3f);
        drawEdit(list_, {field.x + 4.f, field.y, field.w - 4.f, field.h}, rename_, listFont(), true);
    }
    // Cena sem objetos: diz o que fazer em vez de deixar a lista em branco.
    const bool emptyTab = tab_ != kAllTab && !model_.Searching() && model_.RowCount() == 0;
    if (const char* hint = emptyTab ? "No objects in this layer. Create one, or drag objects onto its tab."
                                    : editor::usability::HierarchyEmptyHint(model_.RowCount(), model_.Searching())) {
        list_.addParagraph(Metrics::kPad, Metrics::kHeadH + Metrics::kPad, T(hint), Metrics::kFont, theme_.textDim, list.w - 2.f * Metrics::kPad);
    }
    addScrollThumb(list);
}

void HierarchyPanel::addRow(std::size_t row, const sui::Box& list) {
    const float y = rowTop(row);
    const hm::Id id = model_.IdOfRow(row);
    const hm::Item* item = model_.Find(id);
    if (!item) return;
    const bool selected = id == model_.Selected();
    const float rowX = static_cast<float>(model_.DepthOfRow(row)) * Metrics::kIndent;
    // Hover e selecao entram e saem em ~0,1 s (alfa do fundo); o id da linha e o do objeto, nao a posicao.
    const float hov = editor::uianim::level(editor::uianim::key(editor::uianim::kHierRow, id), !selected && row == hoverRow_);
    const float sel = editor::uianim::level(editor::uianim::key(editor::uianim::kHierSel, id), selected);
    const float drawSel = selected ? std::max(sel, 0.72f) : sel;
    if (hov > 0.005f) list_.addSolid(0.f, y, list.w, rowH(), colors_.rowHover * hov, 0.15f);
    if (drawSel > 0.005f) list_.addSolid(0.f, y, list.w, rowH(), colors_.rowSel * drawSel, 0.15f);
    if (id == pinHiding_ && !selected) list_.addSolid(0.f, y, list.w, rowH(), colors_.rowSel * 0.38f, 0.15f);   // o selecionado esta aqui dentro
    if (drag_.Phase() == Dd::DragPhase::Dragging && drag_.HoveredTarget()) {
        const std::uint32_t tidx = drag_.HoveredTarget()->index;
        if (tidx >= kZoneBase && tidx < kTabHandle && ((tidx - kZoneBase) / 3u) == row) {
            const int zone = static_cast<int>((tidx - kZoneBase) % 3u);
            const hm::Id dragged = hm::ParseId(drag_.Payload().data);
            if (zone == 1) {
                list_.addSolid(0.f, y, list.w, rowH(), colors_.dropOn, 0.16f);
            } else if (!hm::IsElemId(dragged)) {
                const bool firstChild = zone == 2 && model_.RowHasChildren(row) && model_.RowExpanded(row);
                const float lineY = zone == 0 ? y : (y + rowH() - 2.f);
                const float indentX = rowX + (firstChild ? Metrics::kIndent : 0.f) + Metrics::kPad;
                list_.addSolid(indentX, lineY, std::max(4.f, list.w - indentX - 4.f), 2.f, colors_.accent, 0.95f);
                list_.addSolid(indentX - 2.f, lineY - 2.f, 6.f, 6.f, colors_.accent, 0.95f, 3.f);
            }
        }
    }
    const float textY = y + (rowH() - list_.lineHeight(listFont())) * 0.5f;
    const float expanderX = rowX + Metrics::kPad;
    const bool pinned = model_.Pinned(id), onlyPath = model_.OnlyPath(*item);
    const bool canToggle = !pinned && !model_.Searching();
    if (model_.RowHasChildren(row)) {
        list_.addText(expanderX, textY, model_.RowExpanded(row) ? "-" : "+", listFont(), canToggle ? theme_.text : theme_.textDim, Metrics::kExpander);
    }
    const float iconX = iconXOfRow(row);
    const float iconY = y + (rowH() - Metrics::kIcon) * 0.5f;
    addKindIcon(iconX, iconY, item->kind, pinned, onlyPath);
    const float labelX = iconX + Metrics::kIcon + 6.f;
    const float lockX = list.w - Metrics::kToggle - Metrics::kPad;
    const bool isElem = item->kind == hm::Kind::Element;   // linha de acesso a elemento de UI: sem olho nem cadeado
    const float labelW = (isElem ? list.w - Metrics::kPad : lockX - Metrics::kToggleGap - Metrics::kToggle - Metrics::kPad) - labelX;
    const bool editing = renaming_ && !renameLayer_ && id == renameId_;
    if (!editing) list_.addTextTip(labelX, textY, item->label, listFont(), pinned ? colors_.pinned : item->hidden || onlyPath ? theme_.textDim : theme_.text, labelW, rect_.x + barW(), rect_.y);   // cortado: dica com o nome inteiro
    if (editing) addRenameText(labelX, y);
    if (isElem) return;
    const float toggleY = y + (rowH() - Metrics::kToggle) * 0.5f;
    const float eyeX = lockX - Metrics::kToggle - Metrics::kToggleGap;
    addIcon(eyeX, toggleY, Metrics::kToggle, kEyeCell, item->hidden ? colors_.toggleOff : colors_.toggleOn);
    addIcon(lockX, toggleY, Metrics::kToggle, kLockCell, item->locked ? colors_.lockOn : item->lockedByParent ? editor::uianim::mix(colors_.toggleOff, colors_.lockOn, 0.45f) : colors_.toggleOff);
    if (row == hoverRow_) addRowTips(row, *item, lockX, y);
}

void HierarchyPanel::addRenameText(float labelX, float y) {
    const sui::Box field = renameField();
    list_.addSolid(field.x, field.y, field.w, field.h, colors_.field, 0.3f);
    drawEdit(list_, {labelX, y, field.w, rowH()}, rename_, listFont(), true);
}

void HierarchyPanel::drawEdit(sui::Canvas& canvas, const sui::Box& box, const cm::LineEdit& field, float font, bool caret) {
    const float textY = box.y + (box.h - canvas.lineHeight(font)) * 0.5f;
    const ST::TextLayoutResult layout = canvas.layout(field.text(), font);
    const auto caretX = [&](std::size_t at) { return box.x + ST::GetCaretRect(layout, static_cast<std::uint32_t>(at)).position.x; };
    if (field.hasSelection()) {
        const auto [begin, end] = field.selectionRange();
        const float a = caretX(begin), b = caretX(end);
        canvas.addSolid(std::min(a, b), textY, std::abs(b - a), layout.lineHeight, colors_.rowSel, 0.4f);
    }
    canvas.addText(box.x, textY, field.text(), font, theme_.text, box.w);
    if (caret) canvas.addSolid(caretX(field.caret()), box.y + 4.f, 1.f, box.h - 8.f, colors_.caret, 0.4f);
}

void HierarchyPanel::addScrollThumb(const sui::Box& list) {
    bar_.layout({list.w + 1.f, list.y, ui_scrollbar::kWidth, list.h}, contentH(), list.h);
    for (const ui_scrollbar::Quad& q : bar_.quads(palette::active(), scrollY_)) {
        if (q.rect.w > 0.f && q.rect.h > 0.f) list_.addSolid(q.rect.x, q.rect.y, q.rect.w, q.rect.h, sui::PaletteColor(q.color), 0.5f);
    }
}

void HierarchyPanel::buildOverlay() {
    overlay_.clear();
    editor::elm_theme::apply(dropdownStyle_, editor::theme_colors::Active());
    const SU::Vec4 menuHoverCol = sui::PaletteColor(editor::theme_colors::Active().toggleOn);   // Q-198: hover neutro, sem o destaque
    if (menuOpen_) {
        createDropdown_.Layout(menuWindowRect());
        if (createDropdown_.HasSearchBar()) {
            const SU::Rect sr = ToolEngine::SpriteUi::Elements::DropdownSearchRect(createDropdown_, dropdownStyle_);
            if (sr.size.y > 0.f && sr.size.x > 12.f) {
                const bool empty = createDropdown_.searchQuery.empty();
                const std::string& label = empty ? std::string(T("Search...")) : createDropdown_.searchQuery;
                overlay_.addText(sr.position.x + 6.f, sr.position.y + (sr.size.y - overlay_.lineHeight(Metrics::kFont)) * 0.5f,
                                 label, Metrics::kFont, empty ? theme_.textDim : theme_.text, sr.size.x - 12.f);
            }
        }
        const SU::Rect list = ToolEngine::SpriteUi::Elements::DropdownListRect(createDropdown_);
        const float scrollReserve = createDropdown_.HasScrollbar()
                                        ? (dropdownStyle_.scrollbarWidth + dropdownStyle_.scrollbarInset * 2.f)
                                        : 0.f;
        const auto vis = createDropdown_.VisibleIndices();
        for (std::size_t r = 0; r < vis.size(); ++r) {
            const SU::Rect rr = ToolEngine::SpriteUi::Elements::DropdownRowRect(createDropdown_, r);
            // Pula linhas cortadas na borda para o texto nao vazar sobre a busca ou fora do fundo.
            if (rr.position.y < list.position.y || rr.position.y + rr.size.y > list.position.y + list.size.y) continue;
            const std::size_t orig = vis[r];
            const float textY = rr.position.y + (Metrics::kRowH - overlay_.lineHeight(Metrics::kFont)) * 0.5f;
            const std::string text = orig < static_cast<std::size_t>(kCreateCount)
                                         ? std::string(T(editor::kCreateRegistry[orig].label))
                                         : std::string(T("Canvas element")) + "  >";
            overlay_.addText(rr.position.x + Metrics::kPad, textY, text, Metrics::kFont, theme_.text,
                             std::max(0.f, rr.size.x - 2.f * Metrics::kPad - scrollReserve));
        }
    }
    if (contextOpen_) {
        const sui::Box menu = contextMenuBox();
        overlay_.addSolid(menu.x - 1.f, menu.y - 1.f, menu.w + 2.f, menu.h + 2.f, theme_.divider, Metrics::kMenuZ - 0.002f, 4.f);
        overlay_.addSolid(menu.x, menu.y, menu.w, menu.h, colors_.menu, Metrics::kMenuZ, 3.f);
        for (int i = 0; i < static_cast<int>(contextItems_.size()); ++i) {
            const CtxItem& it = contextItems_[static_cast<std::size_t>(i)];
            const float y = menu.y + static_cast<float>(i) * Metrics::kRowH;
            if (i == hoverContextItem_) {
                overlay_.addSolid(menu.x + 2.f, y + 1.f, menu.w - 4.f, Metrics::kRowH - 2.f, menuHoverCol, Metrics::kMenuHoverZ, 3.f);
            }
            const float textY = y + (Metrics::kRowH - overlay_.lineHeight(Metrics::kFont)) * 0.5f;
            const std::string text = std::string(T(it.label)) + (it.cmd == kCtxAddElem ? "  >" : "");
            overlay_.addText(menu.x + Metrics::kPad, textY, text, Metrics::kFont, theme_.text, menu.w - 2.f * Metrics::kPad);
        }
    }
    subOverlay_.clear();
    if (subOpen_ != 0 && (menuOpen_ || contextOpen_)) {   // submenu com os tipos de elemento de UI (canvas proprio)
        const sui::Box sub = subMenuBox();
        subOverlay_.addSolid(sub.x - 1.f, sub.y - 1.f, sub.w + 2.f, sub.h + 2.f, theme_.divider, Metrics::kSubZ - 0.002f, 4.f);
        subOverlay_.addSolid(sub.x, sub.y, sub.w, sub.h, colors_.menu, Metrics::kSubZ, 3.f);
        for (int i = 0; i < hm::kElemKindCount; ++i) {
            const float y = sub.y + static_cast<float>(i) * Metrics::kRowH;
            if (i == hoverSub_) {
                subOverlay_.addSolid(sub.x + 2.f, y + 1.f, sub.w - 4.f, Metrics::kRowH - 2.f, menuHoverCol, Metrics::kSubHoverZ, 3.f);
            }
            const float textY = y + (Metrics::kRowH - subOverlay_.lineHeight(Metrics::kFont)) * 0.5f;
            subOverlay_.addText(sub.x + Metrics::kPad, textY, T(hm::kElemKindNames[i]), Metrics::kFont, theme_.text,
                                sub.w - 2.f * Metrics::kPad);
        }
    }
}

}  // namespace editor::hierarchy_panel
