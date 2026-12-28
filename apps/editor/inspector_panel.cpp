// Inspector: quadro (prepare/draw), dicas, ponteiro, teclas, campo em edicao e popups.
#include "inspector_panel.hpp"
#include "elm_theme.hpp"
#include "text_edit_keys.hpp"
#include "usability_hints.hpp"

namespace editor::inspector_panel {

InspectorPanel::InspectorPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : canvas_{text}, overlay_{text}, sdl_{sdl}, chrome_{text, sdl} {
    overlay_.setTextZ(Metrics::kZPopupText);
    chrome_.setBodyFill(false);   // o corpo e desenhado pelo painel, sem fundo da moldura
}

float InspectorPanel::prepare(const Context& ctx, const Hooks& hooks, float width) {
    ctx_ = ctx;             // copia: os ponteiros dentro dele valem neste quadro, e o painel os usa em draw e eventos
    hooks_ = hooks;
    canvas_.setFontScale(editor::ui_style::textScale());
    overlay_.setFontScale(editor::ui_style::textScale());
    width_ = std::max(140.f, width);
    controls_.clear();
    dropZones_.clear();
    tips_.clear();             // dicas do quadro (refeitas junto com os controles)
    detail::KeyOf().clear();   // anotacoes texto traduzido -> chave: valem so para este quadro
    tipKey_ = nullptr;
    clampScroll();   // limite calculado no quadro anterior (o corpo visivel e o conteudo ja medido)
    frames_.clear();
    canvas_.clear();
    overlay_.clear();
    // Q-209: rotulo medido primeiro (form_row.hpp); o controle para de crescer em kControlMax.
    innerX_ = Metrics::kPad + Metrics::kIndent;
    const editor::form_row::Split sp = editor::form_row::split(width_ - Metrics::kPad - innerX_, labels_.widest(), 8.f, Metrics::kLabelMin, Metrics::kControlMax);
    labelW_ = sp.labelW;
    ctrlX_ = innerX_ + labelW_;
    ctrlW_ = std::max(60.f, sp.controlW);
    struct LabelFrameEnd {   // todo retorno de prepare fecha a medida dos rotulos do quadro
        InspectorPanel& self;
        ~LabelFrameEnd() { self.labelsChanged_ = self.labels_.endFrame(); }
    } labelFrameEnd{*this};
    keySeq_ = 1;
    disabled_ = ctx.locked || ctx.lockedByParent;
    y_ = Metrics::kPad - scrollY_;   // a rolagem sobe o conteudo; o recorte do corpo esconde o que sai
    if (!ctx.hasObject) {
        if (ctx.materialAsset) {
            materialAssetSection();
            contentH_ = y_ + scrollY_ + Metrics::kPad;
            addScrollbar();
            return y_ + Metrics::kPad;
        }
        closePopups();
        // Estado vazio com orientacao (antes: "no object selected", sem dizer como selecionar).
        y_ += canvas_.addParagraph(Metrics::kPad, y_, T(editor::usability::InspectorEmptyText()), Metrics::kFont, theme_.textDim,
                                   width_ - 2.f * Metrics::kPad) + Metrics::kPad;
        contentH_ = y_ + scrollY_;
        addScrollbar();
        return y_ + Metrics::kPad;
    }
    const unsigned id = ((ctx.entityGeneration << 20) ^ ctx.entityIndex) ^ (static_cast<unsigned>(ctx.uiIndex + 1) * 0x9E3779B1u);
    if (id != lastObject_) {   // outro objeto: fecha listas e campo em edicao
        lastObject_ = id;
        closePopups();
        endEdit();
        tagMsg_.clear();
        renaming_ = -1;
    }
    if (ctx.uiElem) {   // elemento de UI selecionado: so as propriedades dele
        uiElemSection();
        contentH_ = y_ + scrollY_ + Metrics::kPad;
        addScrollbar();
        return y_ + Metrics::kPad;
    }
    header();
    if (ctx.transform) transform();
    if (ctx.mesh) mesh();
    if (ctx.light) light();
    if (ctx.lightProbe) lightProbeSection();
    if (ctx.lightWindow) lightWindowSection();
    if (ctx.sprite) spriteSection();
    if (ctx.global) global();
    if (ctx.camera) camera();
    if (ctx.audio) audio();
    if (ctx.projectile) projectileSection();
    if (ctx.effectBox) effectBoxSection();
    if (ctx.narrativeMgr) narrativeManagerSection();
    if (ctx.animator) animatorSection();
    if (ctx.rig) rigSection();
    if (ctx.emTag) entityManagerSection();
    if (ctx.physics) physics();
    if (ctx.solidBody) solidBodySection();
    if (ctx.joint) jointSection();
    if (ctx.vehicle) vehicleSection();
    vehicleTuningSections();
    if (ctx.wheel) wheelSection();
    if (ctx.ragdoll) ragdollSection();
    if (ctx.rigid2d) rigidBody2dSection();
    if (ctx.tools) tools();
    if (ctx.voxel) voxel();
    if (ctx.cv) canvasSection();
    if (ctx.particlesFx) particlesFx();
    resources();
    script();
    tags();
    contentH_ = y_ + scrollY_ + Metrics::kPad;   // altura do conteudo sem a rolagem, com a folga de baixo
    addScrollbar();
    return y_ + Metrics::kPad;
}

void InspectorPanel::scrollBy(float dy) {
    scrollY_ += dy;
    clampScroll();
}

void InspectorPanel::addScrollbar() {
    const float top = visible_.y - origin_.y;
    bar_.layout({width_ - ui_scrollbar::kWidth - ui_scrollbar::kInset, top, ui_scrollbar::kWidth, visible_.h}, contentH_, visible_.h);
    for (const ui_scrollbar::Quad& q : bar_.quads(palette::active(), scrollY_)) {
        if (q.rect.w > 0.f && q.rect.h > 0.f) canvas_.addSolid(q.rect.x, q.rect.y, q.rect.w, q.rect.h, sui::PaletteColor(q.color), Metrics::kZField);
    }
}

void InspectorPanel::refreshColors() {
  const editor::theme_colors::Colors t = editor::theme_colors::Active();
  headerColor_ = sui::PaletteColor(t.headerActive);
  headingColor_ = sui::PaletteColor(t.heading);
  fieldColor_ = sui::PaletteColor(t.field);
  fieldFocusColor_ = sui::PaletteColor(t.fieldFocus);
  fieldDisabled_ = sui::PaletteColor(palette::mixRgb(t.panel, t.field, 0.5f));
  selectionColor_ = sui::PaletteColor(t.selection);
  swatchBorder_ = sui::PaletteColor(t.border);
  // Todos os estilos de elemento vem do mesmo lugar que o Settings (elm_theme.hpp): iguais em qualquer painel e tema
  editor::elm_theme::apply(dropdownStyle_, t);
  editor::elm_theme::apply(buttonStyle_, t);
  editor::elm_theme::apply(sliderStyle_, t);
  editor::elm_theme::apply(checkStyle_, t);
  editor::elm_theme::apply(frameStyle_, t);
  frameStyle_.cornerRadius = std::max(6.f, editor::ui_style::buttonRadius());
}

bool InspectorPanel::draw(SDL_Renderer* renderer, sui::Box origin, sui::Box visible, bool shown) {
  theme_ = sui::Theme{};   // cores da paleta em uso (Configuracoes > Appearance)
  refreshColors();
    window_ = sui::UiWindowOf(renderer);
    origin_ = origin;
    visible_ = visible;
    shown_ = shown && visible.w > 0.f && visible.h > 0.f;   // sem objeto, o proprio bloco mostra o aviso
    if (!shown_) { closePopups(); return true; }
    // Permite que listas suspensas (+ Add Resource, materiais, etc.) se estendam alem da borda inferior
    // do Inspector sem serem cortadas pela janela Settings embaixo.
    const SU::Rect window = dropWindow();
    for (Control& c : controls_) {
        if (c.kind == Kind::Drop) drops_[c.key].Layout(window);
    }
    std::vector<SR::ClipRectGPU> clips{
        {visible_.x, visible_.y, visible_.x + visible_.w, visible_.y + visible_.h},
        {0.f, 0.f, 8192.f, 8192.f}   // clip 1: viewport inteiro para popups e listas suspensas
    };
    const SU::UIHandle owner = sui::handleFor(0);
    std::vector<SR::UIRenderItem> items;
    std::uint64_t paint = 1;

    for (const SU::Rect& f : frames_) {
        Elm::Panel frame;
        frame.border = f;
        append(items, paint, Elm::BuildPanelItems(frame, frameStyle_, Metrics::kZFrame, paint));
    }
    canvas_.appendItems(items, origin_.x, origin_.y, 0.f, visible_.y, visible_.y + visible_.h, owner, 0u, paint);
    for (const Control& c : controls_) appendControl(items, paint, c, clips);

    packet_ = extractor_.Build(++frameId_, items, nullptr, clips);
    if (!SR::IsFramePacketValid(packet_)) return true;
    return sdl_.draw(renderer, packet_);
}

bool InspectorPanel::drawPopups(SDL_Renderer* renderer) {
    if (!shown_ || !hasOpenPopup()) return true;
    const std::vector<SR::ClipRectGPU> clips{{0.f, 0.f, 8192.f, 8192.f}};
    const SU::UIHandle owner = sui::handleFor(0);
    std::vector<SR::UIRenderItem> items;
    std::uint64_t paint = 1;
    overlay_.clear();   // as linhas de texto das listas abertas entram so neste desenho
    for (const Control& c : controls_) {
        if (c.kind == Kind::Drop && drops_[c.key].control.open) {
            append(items, paint, Elm::BuildDropdownPopupItems(drops_[c.key], dropdownStyle_, 1u, Metrics::kZPopup, paint));
            dropdownRowTexts(drops_[c.key]);
        }
    }
    if (popup_.isOpen()) appendPopup(items, paint);
    // Clip 0: a unica faixa desta lista (clips acima). O indice 1 nao existe aqui e fazia o texto das opcoes sumir.
    overlay_.appendItems(items, origin_.x, origin_.y, 0.f, -1e6f, 1e6f, owner, 0u, paint);
    packet_ = extractor_.Build(++frameId_, items, nullptr, clips);
    if (!SR::IsFramePacketValid(packet_)) return true;
    return sdl_.draw(renderer, packet_);
}

void InspectorPanel::registerTips(editor::tooltip::Tooltip& tip) const {
    if (!shown_) return;
    if (popup_.isOpen()) { tip.suppress(); return; }
    for (const auto& [k, dd] : drops_) {
        if (dd.control.open) { tip.suppress(); return; }
    }
    const float vx0 = visible_.x, vy0 = visible_.y, vx1 = visible_.x + visible_.w, vy1 = visible_.y + visible_.h;
    for (const TipRect& t : tips_) {
        const float x0 = std::max(t.box.position.x + origin_.x, vx0);
        const float y0 = std::max(t.box.position.y + origin_.y, vy0);
        const float x1 = std::min(t.box.position.x + t.box.size.x + origin_.x, vx1);
        const float y1 = std::min(t.box.position.y + t.box.size.y + origin_.y, vy1);
        if (x1 > x0 && y1 > y0) tip.target(x0, y0, x1 - x0, y1 - y0, t.text.c_str());
    }
}

bool InspectorPanel::wantsTextCursor(float x, float y) const {
    if (!shown_ || !sui::Box{visible_.x, visible_.y, visible_.w, visible_.h}.contains(x, y)) return false;
    const SU::Vec2 p{x - origin_.x, y - origin_.y};
    if (popup_.overHex(p)) return true;
    for (const Control& c : controls_) {
        if (!c.disabled && (c.kind == Kind::Num || c.kind == Kind::Text) && contains(c.box, p)) return true;
    }
    return false;
}

bool InspectorPanel::handleEvent(const SDL_Event& e) {
    // Popup que fez flip para cima sobre a barra de titulo tem prioridade sobre a moldura.
    if (!(shown_ && hasOpenPopup()) && chrome_.handleEvent(e)) return true;
    if (!shown_) return false;
    // Barra de rolagem: o arraste do polegar segue com o mouse fora do corpo.
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT &&
        bar_.pointerDown(e.button.x - origin_.x, e.button.y - origin_.y, scrollY_)) {
        clampScroll();
        return true;
    }
    if (e.type == SDL_EVENT_MOUSE_MOTION) {
        // Q-208: com lista/seletor aberto o fundo nao tem hover (so o popup reage ao mouse).
        hoverLocal_ = hasOpenPopup() ? SU::Vec2{-1e6f, -1e6f} : SU::Vec2{e.motion.x - origin_.x, e.motion.y - origin_.y};
        if (bar_.pointerMove(e.motion.x - origin_.x, e.motion.y - origin_.y, scrollY_)) clampScroll();
        if (bar_.dragging()) return true;
    }
    if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT && bar_.pointerUp()) return true;
    switch (e.type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (e.button.button != SDL_BUTTON_LEFT) return false;
            window_ = SDL_GetWindowFromID(e.button.windowID);
            return pointer(Elm::PointerPhase::Down, e.button.x, e.button.y, e.button.windowID);
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (e.button.button != SDL_BUTTON_LEFT) return false;
            return pointer(Elm::PointerPhase::Up, e.button.x, e.button.y, e.button.windowID);
        case SDL_EVENT_MOUSE_WHEEL: {
            if (Elm::Dropdown* dd = openDropdown()) {
                const SU::Vec2 p{e.wheel.mouse_x - origin_.x, e.wheel.mouse_y - origin_.y};
                if (contains(dd->Popup(), p)) {
                    dd->ScrollPopup(-e.wheel.y * dd->rowHeight * 2.f);
                    return true;
                }
            }
            if (!sui::Box{visible_.x, visible_.y, visible_.w, visible_.h}.contains(e.wheel.mouse_x, e.wheel.mouse_y)) return false;
            scrollBy(-e.wheel.y * kWheelStep);
            return true;
        }
        case SDL_EVENT_MOUSE_MOTION:
            if (!captured_ && !openDropdown()) return false;
            return pointer(Elm::PointerPhase::Move, e.motion.x, e.motion.y, e.motion.windowID);
        case SDL_EVENT_TEXT_INPUT:
            if (popup_.editingHex()) return popup_.text(e.text.text, SDL_GetWindowFromID(e.text.windowID));
            if (Elm::Dropdown* dd = openDropdown()) {   // combo aberto: digitar filtra a lista (busca)
                if (e.text.text) dd->TypeSearch(e.text.text);
                return true;
            }
            if (field_kind_ == FieldKind::None) return false;
            if (e.text.text) {
                field_.Edit().InsertText(e.text.text);
                commitField();
            }
            return true;
        case SDL_EVENT_KEY_DOWN:
            window_ = SDL_GetWindowFromID(e.key.windowID);
            if (popup_.editingHex()) return popup_.keyDown(e.key.key, static_cast<SDL_Keymod>(e.key.mod), window_);
            if (dropdownKey(e.key.key)) return true;
            if (field_kind_ == FieldKind::None) return false;
            keyInField(e.key.key, static_cast<SDL_Keymod>(e.key.mod), e.key.windowID);
            return true;
        default:
            return false;
    }
}

bool InspectorPanel::tryDrop(float x, float y, const std::string& type, const std::string& data) {
    if (!shown_ || !sui::Box{visible_.x, visible_.y, visible_.w, visible_.h}.contains(x, y)) return false;
    const float lx = x - origin_.x, ly = y - origin_.y;
    for (auto it = dropZones_.rbegin(); it != dropZones_.rend(); ++it) {
        if (lx < it->box.position.x || ly < it->box.position.y || lx >= it->box.position.x + it->box.size.x ||
            ly >= it->box.position.y + it->box.size.y) continue;
        if ((" " + it->types + " ").find(" " + type + " ") == std::string::npos) continue;
        it->apply(data);
        return true;
    }
    return false;
}

void InspectorPanel::dropZone(const SU::Rect& box, const char* types, std::function<void(const std::string&)> apply) {
    dropZones_.push_back({box, types, std::move(apply)});
    if (!dragref::active() || !dragref::accepts(types)) return;
    const float x = box.position.x, y = box.position.y, w = box.size.x, h = box.size.y, t = 2.f, z = Metrics::kZControl + 0.05f;
    canvas_.addSolid(x - t, y - t, w + 2 * t, t, theme_.accent, z);
    canvas_.addSolid(x - t, y + h, w + 2 * t, t, theme_.accent, z);
    canvas_.addSolid(x - t, y, t, h, theme_.accent, z);
    canvas_.addSolid(x + w, y, t, h, theme_.accent, z);
}

void InspectorPanel::appendControl(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, const Control& c, std::vector<SR::ClipRectGPU>& clips) {
    switch (c.kind) {
        case Kind::Header:
        case Kind::Swatch:
        case Kind::Num:
            if (c.kind == Kind::Num && editing(c.key)) appendField(items, paint, c.box, clips);
            break;
        case Kind::Slider: {
            Elm::Slider& s = sliders_[c.key];
            s.border = c.box;
            s.states.disabled = c.disabled;
            ib::SyncSlider(s, c.range, c.value);
            append(items, paint, Elm::BuildSliderItems(s, sliderStyle_, Metrics::kZControl, paint));
            break;
        }
        case Kind::Check: {
            Elm::Checkbox& cb = checks_[c.key];
            cb.border = c.box;
            cb.states.disabled = c.disabled;
            ib::SyncCheckbox(cb, c.checked);
            append(items, paint, Elm::BuildCheckboxItems(cb, checkStyle_, Metrics::kZControl, paint));
            break;
        }
        case Kind::Drop: {
            Elm::Dropdown& dd = drops_[c.key];
            dd.border = c.box;
            dd.states.disabled = c.disabled;
            dd.control.disabled = c.disabled;
            ib::SyncDropdown(dd, c.options, c.index);
            append(items, paint, Elm::BuildDropdownButtonItems(dd, dropdownStyle_, Metrics::kZControl, paint));
            break;
        }
        case Kind::Text:
            if (editing(c.key)) appendField(items, paint, c.box, clips);
            break;
        case Kind::Button: {
            Elm::Button& b = buttons_[c.key];
            b.border = c.box;
            b.states.disabled = c.disabled;
            b.cornerRadius = editor::ui_style::buttonRadius();
            if (!c.flat) append(items, paint, Elm::BuildButtonBackground(b, buttonStyle_, Metrics::kZControl, paint));
            break;
        }
        case Kind::Cell:   // celula da grade do voxel: a cor ja foi para o canvas; so recebe clique
            break;
    }
}

void InspectorPanel::appendField(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, const SU::Rect& box, std::vector<SR::ClipRectGPU>& clips) {
    Edit::TextFieldRenderTarget target;
    target.owner = sui::handleFor(0);
    target.textureSlice = canvas_.sliceFor(Metrics::kFont);
    target.zOrder = Metrics::kZField;
    target.paintOrder = paint;
    Edit::TextFieldStyle style;
    style.background = fieldColor_;
    style.focusBackground = fieldFocusColor_;
    style.text = theme_.text;
    style.selection = selectionColor_;
    style.caret = theme_.text;
    style.paddingX = 6.f;
    style.height = box.size.y;
    style.fontSize = editor::ui_style::uiFont(Metrics::kFont);
    const ST::TextLayoutResult layout = canvas_.layout(field_.Edit().Text(), Metrics::kFont);
    const SU::Rect screen = toScreen(box);   // Build trabalha em coordenadas da tela (e o recorte tambem)
    std::vector<SR::UIRenderItem> built = field_.Build(screen, layout, style, target, clips);
    paint += built.size() + 1;
    items.insert(items.end(), built.begin(), built.end());
}

void InspectorPanel::dropdownRowTexts(const Elm::Dropdown& dd) {
    if (dd.HasSearchBar()) {
        const SU::Rect sr = Elm::DropdownSearchRect(dd, dropdownStyle_);
        if (sr.size.y > 0.f && sr.size.x > 12.f) {
            const bool empty = dd.searchQuery.empty();
            const std::string& label = empty ? std::string(T("Search...")) : dd.searchQuery;
            overlay_.addText(sr.position.x + 6.f, sr.position.y + 3.f, label, Metrics::kFont,
                             empty ? theme_.textDim : theme_.text, sr.size.x - 12.f);
        }
    }
    const SU::Rect list = Elm::DropdownListRect(dd);
    const float scrollReserve = dd.HasScrollbar() ? (dropdownStyle_.scrollbarWidth + dropdownStyle_.scrollbarInset * 2.f) : 0.f;
    const std::size_t n = dd.VisibleCount();
    for (std::size_t i = 0; i < n; ++i) {
        const SU::Rect r = Elm::DropdownRowRect(dd, i);
        // Pula linhas cortadas na borda para o texto nao vazar sobre a busca ou fora do fundo.
        if (r.position.y < list.position.y || r.position.y + r.size.y > list.position.y + list.size.y) continue;
        overlay_.addText(r.position.x + 8.f, r.position.y + 6.f, dd.control.options[dd.VisibleToOriginal(i)],
                         Metrics::kFont, theme_.text, std::max(0.f, r.size.x - 16.f - scrollReserve));
    }
}

void InspectorPanel::append(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, std::vector<SR::UIRenderItem> built) const {
    for (SR::UIRenderItem& item : built) {
        item.handle = sui::handleFor(0);
        item.clipIndex = 0u;
        item.layout.resolvedPosition.x += origin_.x;
        item.layout.resolvedPosition.y += origin_.y;
    }
    paint += built.size() + 1;
    items.insert(items.end(), built.begin(), built.end());
}

void InspectorPanel::openPicker(std::uint32_t key, float* rgb, float* alpha) {
    closePopups();
    // Fica abaixo da amostra, sem sair da largura do bloco.
    const SU::Rect sw = swatchBox(key);
    const float x = std::min(sw.position.x, std::max(0.f, width_ - Metrics::kPopupW - 2.f));
    popup_.open(key, rgb, rect(x, sw.position.y + sw.size.y + 4.f, Metrics::kPopupW, Metrics::kPopupH), alpha);
}

SU::Rect InspectorPanel::swatchBox(std::uint32_t key) const {
    for (const Control& c : controls_) {
        if (c.key == key) return c.box;
    }
    return rect(ctrlX_, Metrics::kPad, Metrics::kSwatchW, Metrics::kRowH);
}

void InspectorPanel::syncTextInput(bool start) {
    if (!window_) return;
    if (start) {
        SDL_StartTextInput(window_);
        textInputOn_ = true;
    } else if (textInputOn_ && field_kind_ == FieldKind::None && !popup_.editingHex() && !openDropdown()) {
        SDL_StopTextInput(window_);
        textInputOn_ = false;
    }
}

void InspectorPanel::closePopups() {
    popup_.close(window_);
    for (auto& [k, dd] : drops_) (void)dd.CloseOutside();   // limpa popup, busca e arraste de scroll
    syncTextInput(false);
}

color_popup::Look InspectorPanel::popupLook() const {
    color_popup::Look look;
    look.frame = frameStyle_;
    look.field = fieldColor_;
    look.fieldFocus = fieldFocusColor_;
    look.text = theme_.text;
    look.selection = selectionColor_;
    look.font = Metrics::kFont;
    look.fieldFont = editor::ui_style::uiFont(Metrics::kFont);
    look.zPanel = Metrics::kZPopup;
    return look;
}

void InspectorPanel::appendPopup(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint) {
    popup_.setLook(popupLook());
    popup_.append(items, paint, sui::handleFor(0), SU::Vec2{origin_.x, origin_.y}, 0u,
                  rect(visible_.x, visible_.y, visible_.w, visible_.h));
}

bool InspectorPanel::hasOpenPopup() const {
    if (popup_.isOpen()) return true;
    for (const auto& [k, dd] : drops_) if (dd.control.open) return true;
    return false;
}

sui::Box InspectorPanel::popupBox() const {
    if (!shown_) return {};
    if (popup_.isOpen()) {
        const SU::Rect& b = popup_.box();
        return {origin_.x + b.position.x, origin_.y + b.position.y, b.size.x, b.size.y};
    }
    for (const auto& [k, dd] : drops_) {
        if (dd.control.open) {
            const SU::Rect b = dd.Popup();
            return {origin_.x + b.position.x, origin_.y + b.position.y, b.size.x, b.size.y};
        }
    }
    return {};
}

Elm::Dropdown* InspectorPanel::openDropdown() {
    for (auto& [k, dd] : drops_) if (dd.control.open) return &dd;
    return nullptr;
}

bool InspectorPanel::pointer(Elm::PointerPhase phase, float x, float y, SDL_WindowID windowId) {
    SDL_Window* window = SDL_GetWindowFromID(windowId);
    const SU::Vec2 p{x - origin_.x, y - origin_.y};
    bool inWindow = sui::Box{visible_.x, visible_.y, visible_.w, visible_.h}.contains(x, y);
    // Se uma lista suspensa ou seletor de cor estiver aberto e se estender alem do Inspector (ex.: sobre o Settings),
    // permite clicar nos itens do popup normalmente.
    if (!inWindow && hasOpenPopup()) {
        if (popup_.isOpen() && popup_.contains(p)) inWindow = true;
        for (const auto& [k, dd] : drops_) {
            if (!inWindow && dd.control.open && contains(dd.Popup(), p)) { inWindow = true; break; }
        }
    }
    if (phase == Elm::PointerPhase::Down) {
        if (!inWindow) {   // clique fora do bloco: fecha listas e o campo em edicao
            closePopups();
            endEdit(window);
            return false;
        }
        captured_ = true;
    } else if (phase == Elm::PointerPhase::Up) {
        const bool wasCaptured = captured_;
        captured_ = false;
        if (!wasCaptured) return false;
    }
    return routePointer(phase, p, window);
}

bool InspectorPanel::routePointer(Elm::PointerPhase phase, SU::Vec2 p, SDL_Window* window) {
    // Clique fora do campo em edicao (que nao seja o HEX, tratado no seletor) encerra a edicao.
    if (phase == Elm::PointerPhase::Down && field_kind_ != FieldKind::None && !contains(field_box_, p)) {
        endEdit(window);
    }
    // Lista aberta de escolha: so ela recebe o ponteiro.
    for (Control& c : controls_) {
        if (c.kind != Kind::Drop || !drops_[c.key].control.open) continue;
        applyDrop(c, phase, p);
        return true;
    }
    if (field_kind_ != FieldKind::None && field_.DraggingSelection()) {
        if (phase == Elm::PointerPhase::Move) {
            const ST::TextLayoutResult lay = canvas_.layout(field_.Edit().Text(), Metrics::kFont);
            field_.PointerMove(SU::Vec2{p.x - field_box_.position.x, p.y - field_box_.position.y},
                              SU::Vec2{field_box_.size.x, field_box_.size.y}, lay, fieldStyle(field_box_));
            return true;
        }
        if (phase == Elm::PointerPhase::Up) {
            field_.PointerUp();
            return true;
        }
    }
    // Arraste de um campo numerico (ou clique pendente que ainda pode virar edicao de texto).
    if (drag_.Pending()) {
        if (phase == Elm::PointerPhase::Move) {
            const SDL_Keymod mod = SDL_GetModState();
            for (Control& c : controls_) {
                if (c.key != drag_.Key()) continue;
                float out = c.value;
                if (drag_.Move(p.x, (mod & SDL_KMOD_SHIFT) != 0, (mod & SDL_KMOD_CTRL) != 0, c.decimals, c.range.min, c.range.max, out) &&
                    c.setF) {
                    c.setF(out);
                    c.value = out;
                }
                break;
            }
            return true;
        }
        if (phase == Elm::PointerPhase::Up) {
            const std::uint32_t key = drag_.Key();
            if (drag_.Release()) {   // clique comum: abre o campo como texto com o caret onde clicou
                for (Control& c : controls_) {
                    if (c.key != key) continue;
                    startEdit(c, window);
                    const ST::TextLayoutResult lay = canvas_.layout(field_.Edit().Text(), Metrics::kFont);
                    field_.PointerDown(SU::Vec2{dragPress_.x - c.box.position.x, dragPress_.y - c.box.position.y}, c.box.size, lay, fieldStyle(c.box));
                    field_.PointerUp();
                    break;
                }
            }
            return true;
        }
    }
    // Seletor de cor aberto: arrastes na area e nos campos.
    if (popup_.isOpen()) {
        if (popup_.contains(p) || popup_.dragging()) {   // arrasto em curso segue mesmo fora da caixa
            popup_.pointer(phase, p, window);
            return true;
        }
        if (phase == Elm::PointerPhase::Down) closePopups();
    }
    // Clique fora do campo de valor de um deslizante: confirma o digitado e solta o campo antes do clique.
    if (phase == Elm::PointerPhase::Down && field_slider_ && !contains(field_box_, p)) {
        commitSliderField();
        endEdit(window);
    }
    bool any = false;
    for (Control& c : controls_) {
        if (c.disabled && c.kind != Kind::Header) continue;
        switch (c.kind) {
            case Kind::Header:
            case Kind::Swatch:
            case Kind::Button:
            case Kind::Cell:
                if (buttonClick(c, phase, p)) any = true;
                break;
            case Kind::Slider: {
                Elm::Slider& s = sliders_[c.key];
                const Elm::SliderEvents ev = s.OnPointer(event(phase, p, c.box));
                if (ev.valueChanged) {
                    float out = c.value;
                    if (im::AcceptInRange(s.Value(), c.range, out) && c.setF) c.setF(out);
                }
                if (ev.pressStarted || ev.valueChanged || ev.pressEnded) any = true;
                break;
            }
            case Kind::Check: {
                Elm::Checkbox& cb = checks_[c.key];
                const Elm::CheckboxEvents ev = cb.OnPointer(event(phase, p, c.box));
                if (ev.valueChanged && c.setB) c.setB(cb.checked);
                if (ev.pressStarted || ev.clicked) any = true;
                break;
            }
            case Kind::Drop:
                if (contains(c.box, p) || phase == Elm::PointerPhase::Up) {
                    applyDrop(c, phase, p);
                    any = true;
                }
                break;
            case Kind::Num:
            case Kind::Text:
                // Campo numerico fora de edicao: aperta e arrasta muda o valor; clique sem arraste abre o texto (ao soltar).
                if (c.kind == Kind::Num && phase == Elm::PointerPhase::Down && contains(c.box, p) && !editing(c.key)) {
                    drag_.Press(c.key, p.x, c.value);
                    dragPress_ = p;
                    any = true;
                    break;
                }
                if (phase == Elm::PointerPhase::Down && contains(c.box, p)) {
                    if (!editing(c.key)) startEdit(c, window);   // clicar de novo no campo so move o caret
                    const ST::TextLayoutResult lay = canvas_.layout(field_.Edit().Text(), Metrics::kFont);
                    field_.PointerDown(SU::Vec2{p.x - c.box.position.x, p.y - c.box.position.y}, c.box.size, lay, fieldStyle(c.box));
                    any = true;
                }
                break;
        }
    }
    if (phase == Elm::PointerPhase::Down && !any) endEdit(window);
    return any;
}

bool InspectorPanel::buttonClick(Control& c, Elm::PointerPhase phase, SU::Vec2 p) {
    Elm::Button& b = buttons_[c.key];
    const Elm::ButtonEvents ev = b.OnPointer(event(phase, p, c.box));
    if (ev.clicked && c.onClick) c.onClick();
    return ev.pressStarted || ev.clicked;
}

bool InspectorPanel::dropdownKey(SDL_Keycode key) {
    for (Control& c : controls_) {
        if (c.kind != Kind::Drop) continue;
        Elm::Dropdown& dd = drops_[c.key];
        if (!dd.control.open) continue;
        dd.states.focused = true;
        if (key == SDLK_BACKSPACE) { dd.BackspaceSearch(); return true; }
        Elm::DropdownKey dk{};
        bool mapped = true;
        switch (key) {
            case SDLK_UP: dk = Elm::DropdownKey::Up; break;
            case SDLK_DOWN: dk = Elm::DropdownKey::Down; break;
            case SDLK_RETURN:
            case SDLK_KP_ENTER: dk = Elm::DropdownKey::Enter; break;
            case SDLK_ESCAPE: dk = Elm::DropdownKey::Escape; break;
            default: mapped = false; break;
        }
        if (!mapped) return false;
        const Elm::DropdownEvents ev = dd.KeyPressed(dk, dropWindow());
        if (ev.valueChanged && c.setIndex) c.setIndex(dd.control.selectedIndex);
        if (ev.closed) syncTextInput(false);
        return true;
    }
    return false;
}

void InspectorPanel::applyDrop(Control& c, Elm::PointerPhase phase, SU::Vec2 p) {
    Elm::Dropdown& dd = drops_[c.key];
    const SU::Rect window = dropWindow();   // mesma janela do Layout: a lista clicada e a lista desenhada tem que ser a mesma
    if (dd.control.open && dd.ScrollbarDragging()) {
        if (phase == Elm::PointerPhase::Move) (void)dd.PopupPointerMove(p, dropdownStyle_);
        else if (phase == Elm::PointerPhase::Up) (void)dd.PopupPointerUp();
        return;
    }
    const bool onList = dd.control.open && contains(dd.Popup(), p);
    Elm::DropdownEvents ev;
    if (onList) {
        if (phase == Elm::PointerPhase::Down && dd.PopupPointerDown(p, dropdownStyle_)) return;
        if (phase == Elm::PointerPhase::Move) {
            (void)dd.PopupPointerMove(p, dropdownStyle_);
            if (!dd.ScrollbarDragging()) (void)dd.HoverAt(p);
            return;
        }
        if (phase == Elm::PointerPhase::Up) ev = dd.ChooseAt(p, window);
    } else if (dd.control.open && phase == Elm::PointerPhase::Down && !contains(dd.border, p)) {
        ev = dd.CloseOutside();
    } else {
        ev = dd.OnPointer(event(phase, p, dd.border), window);
    }
    if (ev.opened) {
        for (auto& [k, other] : drops_) {
            if (&other != &dd) (void)other.CloseOutside();   // limpa popup, busca e arraste de scroll
        }
        syncTextInput(true);   // ativa SDL_EVENT_TEXT_INPUT para a busca digitada no combo
    } else if (ev.closed) {
        syncTextInput(false);
    }
    if (ev.valueChanged && c.setIndex) c.setIndex(dd.control.selectedIndex);
}

SU::Rect InspectorPanel::dropWindow() const {
    int winW = 0, winH = 0;
    if (window_ && SDL_GetWindowSize(window_, &winW, &winH) && winW > 0 && winH > 0) {
        return SU::Rect{{-origin_.x, -origin_.y}, {static_cast<float>(winW), static_cast<float>(winH)}};
    }
    const float localTop = visible_.y - origin_.y;
    const float h = std::max(720.f, visible_.y + visible_.h - origin_.y);
    return SU::Rect{{0.f, localTop}, {std::max(width_, 1.f), h}};
}

Edit::TextFieldStyle InspectorPanel::fieldStyle(const SU::Rect& box) const {
    Edit::TextFieldStyle style;
    style.background = fieldColor_;
    style.focusBackground = fieldFocusColor_;
    style.text = theme_.text;
    style.selection = selectionColor_;
    style.caret = theme_.text;
    style.paddingX = 6.f;
    style.height = box.size.y;
    style.fontSize = editor::ui_style::uiFont(Metrics::kFont);
    return style;
}

void InspectorPanel::startEdit(Control& c, SDL_Window* window) {
    field_key_ = c.key;
    field_ = Edit::TextField(c.text);
    field_.SetFocus(true);
    field_kind_ = c.kind == Kind::Num ? FieldKind::Number : FieldKind::Text;
    field_slider_ = c.sliderValue;
    edit_value_ = c.value;
    field_box_ = c.box;
    edit_range_ = c.range;
    edit_set_f_ = c.setF;
    edit_set_text_ = c.setText;
    edit_on_enter_ = c.onEnter;
    edit_on_cancel_ = c.onCancel;
    if (window) {
        SDL_StartTextInput(window);
        textInputOn_ = true;
    }
}

void InspectorPanel::endEdit(SDL_Window* window) {
    if (field_kind_ == FieldKind::None) return;
    field_.SetFocus(false);
    field_kind_ = FieldKind::None;
    field_slider_ = false;
    field_key_ = 0;
    edit_set_f_ = nullptr;
    edit_set_text_ = nullptr;
    edit_on_enter_ = nullptr;
    edit_on_cancel_ = nullptr;
    if (window && textInputOn_ && !popup_.editingHex() && !openDropdown()) {
        SDL_StopTextInput(window);
        textInputOn_ = false;
    }
}

void InspectorPanel::commitSliderField() {
    const float out = slider_edit::CommitSliderText(field_.Edit().Text(), edit_value_, edit_range_.min, edit_range_.max,
                                                    0.f, false);
    if (out != edit_value_ && edit_set_f_) edit_set_f_(out);
}

void InspectorPanel::commitField() {
    if (field_slider_) return;   // digitar so muda o texto; o valor entra em commitSliderField
    const std::string text = field_.Edit().Text();
    if (field_kind_ == FieldKind::Number) {
        float out = 0.f;
        if (im::ParseNumberInRange(text, edit_range_, out) && edit_set_f_) edit_set_f_(out);
    } else if (field_kind_ == FieldKind::Text) {
        if (edit_set_text_) edit_set_text_(text);
    }
}

void InspectorPanel::keyInField(SDL_Keycode key, SDL_Keymod mod, SDL_WindowID windowId) {
    SDL_Window* window = SDL_GetWindowFromID(windowId);
    if (key == SDLK_ESCAPE) {
        const std::function<void()> cancel = edit_on_cancel_;
        endEdit(window);
        if (cancel) cancel();
        return;
    }
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        if (field_slider_) commitSliderField();
        const std::function<void()> enter = edit_on_enter_;
        endEdit(window);
        if (enter) enter();
        return;
    }
    if (!text_keys::ApplyEditKey(field_, key, mod)) return;
    commitField();
}

void InspectorPanel::clampScroll() {
    const float maxScroll = std::max(0.f, contentH_ - visible_.h);
    scrollY_ = std::clamp(scrollY_, 0.f, maxScroll);
}

}  // namespace editor::inspector_panel
