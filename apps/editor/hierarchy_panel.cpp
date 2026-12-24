// Implementacao de hierarchy_panel.hpp (plano 12, etapa 4).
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
}

HierarchyPanel::HierarchyPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl)
    : toolbar_{text}, list_{text}, overlay_{text}, subOverlay_{text}, chrome_{text}, sdl_{sdl} {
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
            if (!renaming_) return false;
            rename_.insert(e.text.text);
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
    if (!src.unchanged) model_.Sync(std::move(src.items));   // cena igual: a arvore atual continua valendo
    syncSelection(src.selected);
    clampScroll();
    out.insert(out.end(), pending_.begin(), pending_.end());
    pending_.clear();

    buildToolbar();
    buildList();
    buildOverlay();

    const SU::Rect frameRect = frame_.rect();
    const std::vector<SR::ClipRectGPU> clips{{rect_.x, rect_.y, rect_.x + rect_.w, rect_.y + rect_.h},
                                             {rect_.x, rect_.y + Metrics::kHeadH, rect_.x + rect_.w, rect_.y + rect_.h},
                                             {frameRect.position.x, frameRect.position.y, frameRect.position.x + frameRect.size.x,
                                              frameRect.position.y + frameRect.size.y}};
    const sui::Box list = listBox();
    const SU::UIHandle owner = sui::handleFor(0);
    std::vector<SR::UIRenderItem> items;
    std::uint64_t paint = 1;
    appendFrame(items, paint, owner);
    sui::Canvas::appendBody(items, rect_.x, rect_.y, rect_.w, rect_.h, theme_.panel, 0.f, owner, 0u, paint);
    toolbar_.appendItems(items, rect_.x, rect_.y, 0.f, rect_.y, rect_.y + rect_.h, owner, 0u, paint);
    list_.appendItems(items, rect_.x, rect_.y, 0.f, list.y + rect_.y, list.y + rect_.y + list.h, owner, 1u, paint);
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
    const float lx = x - rect_.x;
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
    // Sempre abre para a direita do item que o chamou (abrir para a esquerda causava sobreposicao com o menu pai).
    const float x = parent.x + parent.w;
    return {x, std::clamp(rowY, 0.f, std::max(0.f, rect_.h - h)), w, h};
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
    if (menuOpen_ && window_ && !renaming_) SDL_StopTextInput(window_);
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
    } else if (!model_.Find(scenePick)) {
        lastScenePick_ = scenePick;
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
        focused_ = false;
        if (renaming_) commitRename();
        closeMenus();
        return false;
    }
    focused_ = true;
    if (renaming_ && !renameField().contains(x - rect_.x, y - rect_.y)) commitRename();
    if (bar_.pointerDown(x - rect_.x, y - rect_.y, scrollY_)) {   // barra de rolagem unica: polegar arrasta, trilho pagina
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
    const float lx = x - rect_.x;
    const float expanderX = static_cast<float>(model_.DepthOfRow(row)) * Metrics::kIndent + Metrics::kPad;
    if (model_.RowHasChildren(row) && lx >= expanderX && lx < expanderX + Metrics::kExpander) {
        applyOutcome(model_.Toggle(id));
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
    (void)drag_.PointerDown(sui::handleFor(static_cast<std::uint32_t>(row + 1)), SU::Vec2{x - rect_.x, y - rect_.y},
                            Dd::DragPayload{"hier-entity", std::to_string(id)});
    if (const hm::Item* it = model_.Find(id)) dragref::press("hier-entity", it->label, x, y);   // campos de referencia do Inspector
    return true;
}

bool HierarchyPanel::onRightDown(float x, float y) {
    if (!contains(x, y)) {
        focused_ = false;
        if (renaming_) commitRename();
        closeMenus();
        return false;
    }
    focused_ = true;
    closeMenus();
    if (renaming_ && !renameField().contains(x - rect_.x, y - rect_.y)) commitRename();
    const std::size_t row = rowAt(x, y);
    if (row == npos) return true;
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
    if (hm::IsElemId(contextTarget_)) {
        contextItems_ = {{"Rename", kCtxRename}, {"Duplicate", kCtxDuplicate}, {"Move up", kCtxMoveUp},
                         {"Move down", kCtxMoveDown}, {"Delete", kCtxDelete}};
        return;
    }
    contextItems_ = {{"Focus", kCtxFocus}, {"Edit individual", kCtxEditIndividual}, {"Rename", kCtxRename}, {"Duplicate", kCtxDuplicate},
                     {"Delete", kCtxDelete}, {"Hide / Show", kCtxHide}, {"Lock / Unlock", kCtxLock}};
    const hm::Item* item = model_.Find(contextTarget_);
    if (item && item->kind == hm::Kind::Canvas) contextItems_.push_back({"Add element", kCtxAddElem});
}

void HierarchyPanel::applyContextAction(int cmd) {
    if (contextTarget_ == hm::NoId) return;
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
    if (bar_.pointerMove(x - rect_.x, y - rect_.y, scrollY_)) clampScroll();
    if (bar_.dragging()) return true;   // o arraste segue com o mouse fora da lista
    if (renameDragging_ && renaming_) {
        moveRenameCaret(x, y);
        return true;
    }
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
    if (dragging) (void)drag_.PointerMove(SU::Vec2{x - rect_.x, y - rect_.y}, buildTargets());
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
    if (renameDragging_) {
        renameDragging_ = false;
        return true;
    }
    if (drag_.Phase() == Dd::DragPhase::Idle) return contains(x, y) || inAnyMenu(x, y);
    const auto result = drag_.PointerUp(SU::Vec2{x - rect_.x, y - rect_.y}, buildTargets());
    if (result) dropOn(*result);
    return true;
}

void HierarchyPanel::dropOn(const Dd::DropResult& result) {
    const hm::Id child = std::stoull(result.payload.data);
    if (result.target.index == 0) {
        pending_.push_back(Action{Act::Detach, child});
        return;
    }
    const hm::Id parent = model_.IdOfRow(result.target.index - 1);
    if (model_.CanReparent(child, parent)) pending_.push_back(Action{Act::Reparent, child, parent});
}

std::vector<Dd::DropTarget> HierarchyPanel::buildTargets() const {
    std::vector<Dd::DropTarget> targets;
    const sui::Box list = listBox();
    targets.push_back({sui::handleFor(0), {{0.f, Metrics::kHeadH}, {list.w, list.h}}, "hier-entity"});
    const auto range = visibleRange();
    for (std::size_t row = range.first; row < range.first + range.count; ++row) {
        targets.push_back({sui::handleFor(static_cast<std::uint32_t>(row + 1)), {{0.f, rowTop(row)}, {list.w, rowH()}}, "hier-entity"});
    }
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
    if (!focused_) return false;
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
            return true;
        default: return false;
    }
}

void HierarchyPanel::beginRename(hm::Id id) {
    const hm::Item* item = model_.Find(id);
    if (!item) return;
    renaming_ = true;
    renameDragging_ = false;
    renameId_ = id;
    rename_.setText(hm::IsElemId(id) ? item->editText : item->label);
    if (window_) SDL_StartTextInput(window_);
}

void HierarchyPanel::stopRename() {
    renaming_ = false;
    renameDragging_ = false;
    rename_.clear();
    if (window_) SDL_StopTextInput(window_);
}

void HierarchyPanel::renameKey(SDL_Keycode key, SDL_Keymod mod) {
    const bool extend = (mod & SDL_KMOD_SHIFT) != 0;
    if ((mod & SDL_KMOD_CTRL) != 0) {
        switch (key) {
            case SDLK_A: rename_.selectAll(); return;
            case SDLK_C:
                if (rename_.hasSelection()) SDL_SetClipboardText(rename_.selectedText().c_str());
                return;
            case SDLK_X:
                if (rename_.hasSelection()) {
                    SDL_SetClipboardText(rename_.selectedText().c_str());
                    rename_.eraseSelection();
                }
                return;
            case SDLK_V: {
                char* text = SDL_GetClipboardText();
                if (!text) break;
                const std::string pasted(text);
                SDL_free(text);
                rename_.insert(pasted.substr(0, pasted.find_first_of("\r\n")));
                return;
            }
            default: break;
        }
    }
    switch (key) {
        case SDLK_RETURN:
        case SDLK_KP_ENTER: commitRename(); break;
        case SDLK_ESCAPE: stopRename(); break;
        case SDLK_BACKSPACE: rename_.backspace(); break;
        case SDLK_DELETE: rename_.del(); break;
        case SDLK_LEFT: rename_.left(extend); break;
        case SDLK_RIGHT: rename_.right(extend); break;
        case SDLK_HOME: rename_.home(extend); break;
        case SDLK_END: rename_.end(extend); break;
        default: break;
    }
}

void HierarchyPanel::moveRenameCaret(float x, float y) {
    const sui::Box field = renameField();
    const ST::TextLayoutResult layout = list_.layout(rename_.text(), listFont());
    const std::size_t caret = ST::FindInsertionOffset(layout, {std::max(0.f, x - rect_.x - field.x),
                                                              std::max(0.f, y - rect_.y - field.y)});
    rename_.moveCaretTo(caret, renameDragging_);
}

sui::Box HierarchyPanel::renameField() const {
    const std::size_t row = findRow(renameId_);
    if (row == npos) return {};
    const float x = static_cast<float>(model_.DepthOfRow(row)) * Metrics::kIndent + Metrics::kPad + labelOffset();
    return {x, rowTop(row) + 2.f, listBox().w - x - Metrics::kToggle * 2.f - Metrics::kPad * 2.f, rowH() - 4.f};
}

void HierarchyPanel::loadIcons(SDL_Renderer* renderer) {
    tool::Texture eye;
    tool::Texture lock;
    if (!loadImageFile(kEyePath, eye, nullptr) || !loadImageFile(kLockPath, lock, nullptr)) return;
    if (!eye.hasRgba() || !lock.hasRgba() || !squareMultiple(eye) || !squareMultiple(lock)) return;   // packCell indexa rgba
    std::vector<std::uint8_t> atlas(static_cast<std::size_t>(kAtlasW) * kIconCell * 4, 0);
    packDot(atlas);
    packSquare(atlas);
    packTriangle(atlas);
    packRing(atlas);
    packCell(eye, kEyeCell, atlas);
    packCell(lock, kLockCell, atlas);
    iconsReady_ = sdl_.uploadIcons(renderer, kAtlasW, kIconCell, atlas.data());
}

void HierarchyPanel::packSquare(std::vector<std::uint8_t>& atlas) {
    const float half = kIconCell * 0.5f, side = half - 2.f, radius = 4.f;
    for (int y = 0; y < kIconCell; ++y) {
        for (int x = 0; x < kIconCell; ++x) {
            const float dx = std::fabs(x + 0.5f - half) - side + radius, dy = std::fabs(y + 0.5f - half) - side + radius;
            const float outside = std::hypot(std::max(dx, 0.f), std::max(dy, 0.f)) + std::min(std::max(dx, dy), 0.f) - radius;
            const float cover = std::clamp(0.5f - outside, 0.f, 1.f);
            std::uint8_t* px = &atlas[(static_cast<std::size_t>(y) * kAtlasW + (kSquareCell * kIconCell) + x) * 4];
            px[0] = px[1] = px[2] = 255;
            px[3] = static_cast<std::uint8_t>(cover * 255.f + 0.5f);
        }
    }
}

void HierarchyPanel::packTriangle(std::vector<std::uint8_t>& atlas) {
    const float apexX = kIconCell * 0.5f, apexY = 3.f, baseY = kIconCell - 4.f, halfBase = kIconCell * 0.4f;
    for (int y = 0; y < kIconCell; ++y) {
        for (int x = 0; x < kIconCell; ++x) {
            const float py = y + 0.5f, px0 = x + 0.5f;
            float cover = 0.f;
            if (py >= apexY && py <= baseY) {
                const float t = (py - apexY) / (baseY - apexY);       // 0 na ponta, 1 na base
                const float half = halfBase * t;
                cover = std::clamp(std::min(px0 - (apexX - half), (apexX + half) - px0) + 0.5f, 0.f, 1.f);
            }
            std::uint8_t* p = &atlas[(static_cast<std::size_t>(y) * kAtlasW + (kTriangleCell * kIconCell) + x) * 4];
            p[0] = p[1] = p[2] = 255;
            p[3] = static_cast<std::uint8_t>(cover * 255.f + 0.5f);
        }
    }
}

void HierarchyPanel::packRing(std::vector<std::uint8_t>& atlas) {
    const float half = kIconCell * 0.5f, radius = half - 2.f, width = 2.2f;
    for (int y = 0; y < kIconCell; ++y) {
        for (int x = 0; x < kIconCell; ++x) {
            const float d = std::hypot(x + 0.5f - half, y + 0.5f - half);
            const float cover = std::clamp(width * 0.5f - std::fabs(d - radius) + 0.5f, 0.f, 1.f);
            std::uint8_t* p = &atlas[(static_cast<std::size_t>(y) * kAtlasW + (kRingCell * kIconCell) + x) * 4];
            p[0] = p[1] = p[2] = 255;
            p[3] = static_cast<std::uint8_t>(cover * 255.f + 0.5f);
        }
    }
}

void HierarchyPanel::packDot(std::vector<std::uint8_t>& atlas) {
    const float half = kIconCell * 0.5f;
    const float radius = half - 1.f;
    for (int y = 0; y < kIconCell; ++y) {
        for (int x = 0; x < kIconCell; ++x) {
            const float d = std::hypot(x + 0.5f - half, y + 0.5f - half);
            const float cover = std::clamp(radius + 0.5f - d, 0.f, 1.f);
            std::uint8_t* px = &atlas[(static_cast<std::size_t>(y) * kAtlasW + x) * 4];
            px[0] = px[1] = px[2] = 255;
            px[3] = static_cast<std::uint8_t>(cover * 255.f + 0.5f);
        }
    }
}

void HierarchyPanel::packCell(const tool::Texture& src, int cell, std::vector<std::uint8_t>& atlas) {
    const int f = static_cast<int>(src.w) / kIconCell;
    const double blocks = static_cast<double>(f) * f;
    for (int y = 0; y < kIconCell; ++y) {
        for (int x = 0; x < kIconCell; ++x) {
            double alpha = 0.0;
            for (int j = 0; j < f; ++j) {
                for (int i = 0; i < f; ++i) {
                    alpha += src.rgba[(static_cast<std::size_t>(y * f + j) * src.w + static_cast<std::size_t>(x * f + i)) * 4 + 3];
                }
            }
            std::uint8_t* px = &atlas[(static_cast<std::size_t>(y) * kAtlasW + cell * kIconCell + x) * 4];
            px[0] = px[1] = px[2] = 255;
            px[3] = static_cast<std::uint8_t>(alpha / blocks + 0.5);
        }
    }
}

void HierarchyPanel::addKindIcon(float x, float y, hm::Kind kind) {
    const SU::Vec4 tint = colors_.kinds[static_cast<std::size_t>(kind)];
    switch (kind) {
        case hm::Kind::Canvas: addIcon(x, y, Metrics::kIcon, kSquareCell, tint); break;
        case hm::Kind::Light: addIcon(x, y, Metrics::kIcon, kTriangleCell, tint); break;
        case hm::Kind::Camera:
            addIcon(x, y, Metrics::kIcon, kDotCell, tint);
            addIcon(x, y, Metrics::kIcon, kRingCell, sui::Srgb(1.f, 1.f, 1.f));
            break;
        default: addIcon(x, y, Metrics::kIcon, kDotCell, tint); break;
    }
}

void HierarchyPanel::appendIcons(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint) const {
    if (!iconsReady_) return;
    const SU::UIHandle owner = sui::handleFor(0);
    for (const IconDraw& d : icons_) {
        SR::UISprite sprite;
        sprite.atlasId = sui::kIconSlice;
        sprite.uvRect = {static_cast<float>(d.cell * kIconCell) / kAtlasW, 0.f, static_cast<float>(kIconCell) / kAtlasW, 1.f};
        sprite.sizePixels = {d.size, d.size};
        const float cx = rect_.x + d.x + d.size * 0.5f;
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
    chrome_.addText(help.position.x + help.size.x * 0.5f - 4.f,
                    help.position.y + (help.size.y - chrome_.lineHeight(Metrics::kFont)) * 0.5f, std::string("?"), Metrics::kFont,
                    theme_.text, help.size.x);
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
    const editor::usability::HierarchyToolbar state = editor::usability::HierarchyToolbarState(model_.Selected() != hm::NoId);
    float x = addButton(Button::Create, T("+ Create"), createX_, state.create);
    x = addButton(Button::Duplicate, T("Duplicate"), x, state.duplicate);
    (void)addButton(Button::Delete, T("Delete"), x, state.remove);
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
    const float w = toolbar_.layout(label, Metrics::kSmallFont).size.x + 2.f * Metrics::kBtnPad;
    const float h = Metrics::kToolbarBtnH;
    const float y = (Metrics::kToolbarH - h) * 0.5f;
    const float hot = editor::uianim::level(editor::uianim::key(editor::uianim::kHierBtn, static_cast<std::uint64_t>(which)), enabled && hoverButton_ == which);
    toolbar_.addSolid(x, y, w, h, editor::uianim::mix(colors_.btn, colors_.rowHover, hot), 0.2f);
    const float textY = y + (h - toolbar_.lineHeight(Metrics::kToolbarBtnFont)) * 0.5f;
    toolbar_.addText(x + Metrics::kBtnPad, textY, label, Metrics::kToolbarBtnFont, enabled ? theme_.text : theme_.textDim, w - 2.f * Metrics::kBtnPad);
    buttons_.push_back({sui::Box{x, y, w, h}, which});
    return x + w + Metrics::kBtnGap;
}

void HierarchyPanel::buildList() {
    list_.clear();
    icons_.clear();
    const sui::Box list = listBox();
    const auto range = visibleRange();
    for (std::size_t row = range.first; row < range.first + range.count; ++row) addRow(row, list);
    // Cena sem objetos: diz o que fazer em vez de deixar a lista em branco.
    if (const char* hint = editor::usability::HierarchyEmptyHint(model_.RowCount())) {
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
    if (drag_.Phase() == Dd::DragPhase::Dragging && drag_.HoveredTarget() && drag_.HoveredTarget()->index == row + 1) {
        list_.addSolid(0.f, y, list.w, rowH(), colors_.dropOn, 0.16f);
    }
    const float textY = y + (rowH() - list_.lineHeight(listFont())) * 0.5f;
    const float expanderX = rowX + Metrics::kPad;
    if (model_.RowHasChildren(row)) {
        list_.addText(expanderX, textY, model_.RowExpanded(row) ? "-" : "+", listFont(), theme_.text, Metrics::kExpander);
    }
    const float iconX = expanderX + Metrics::kExpander + 4.f;
    const float iconY = y + (rowH() - Metrics::kIcon) * 0.5f;
    addKindIcon(iconX, iconY, item->kind);
    const float labelX = iconX + Metrics::kIcon + 6.f;
    const float lockX = list.w - Metrics::kToggle - Metrics::kPad;
    const bool isElem = item->kind == hm::Kind::Element;   // linha de acesso a elemento de UI: sem olho nem cadeado
    const float labelW = (isElem ? list.w - Metrics::kPad : lockX - Metrics::kToggleGap - Metrics::kToggle - Metrics::kPad) - labelX;
    const bool editing = renaming_ && id == renameId_;
    if (!editing) list_.addTextTip(labelX, textY, item->label, listFont(), item->hidden ? theme_.textDim : theme_.text, labelW, rect_.x, rect_.y);   // cortado: dica com o nome inteiro
    if (editing) addRenameText(labelX, y);
    if (isElem) return;
    const float toggleY = y + (rowH() - Metrics::kToggle) * 0.5f;
    const float eyeX = lockX - Metrics::kToggle - Metrics::kToggleGap;
    addIcon(eyeX, toggleY, Metrics::kToggle, kEyeCell, item->hidden ? colors_.toggleOff : colors_.toggleOn);
    addIcon(lockX, toggleY, Metrics::kToggle, kLockCell, item->locked ? colors_.lockOn : colors_.toggleOff);
}

void HierarchyPanel::addRenameText(float labelX, float y) {
    const sui::Box field = renameField();
    list_.addSolid(field.x, field.y, field.w, field.h, colors_.field, 0.3f);
    const float textY = y + (rowH() - list_.lineHeight(listFont())) * 0.5f;
    const std::string& text = rename_.text();
    const ST::TextLayoutResult layout = list_.layout(text, listFont());
    if (rename_.hasSelection()) {
        const auto [begin, end] = rename_.selectionRange();
        const float firstX = ST::GetCaretRect(layout, static_cast<std::uint32_t>(begin)).position.x;
        const float lastX = ST::GetCaretRect(layout, static_cast<std::uint32_t>(end)).position.x;
        list_.addSolid(labelX + std::min(firstX, lastX), textY, std::abs(lastX - firstX), layout.lineHeight, colors_.rowSel,
                       0.4f);
    }
    list_.addText(labelX, textY, text, listFont(), theme_.text, field.w);
    const float caretX = labelX + ST::GetCaretRect(layout, static_cast<std::uint32_t>(rename_.caret())).position.x;
    list_.addSolid(caretX, y + 4.f, 1.f, rowH() - 8.f, colors_.caret, 0.4f);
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
