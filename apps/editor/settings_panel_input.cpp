// Configuracoes: ponteiro, teclas de combo, roda, rolagem e desenho dos controles e listas.
#include "settings_panel.hpp"

namespace editor::settings_panel {

void SettingsPanel::blurOutside(const SU::Vec2& p) {
    const FormSlot* s = focusedSlot();
    if (s && !contains(s->box, p)) commitText();
}

bool SettingsPanel::textKey(SDL_Keycode key) {
    FormSlot* s = focusedSlot();
    if (!s) return false;
    switch (key) {
        case SDLK_RETURN:
        case SDLK_KP_ENTER: commitText(); break;
        case SDLK_ESCAPE:   // desfaz a edicao: volta ao ultimo valor recebido
            s->edit = W::TextEditState(s->known);
            dropFocus();
            break;
        case SDLK_BACKSPACE: (void)s->edit.Backspace(); break;
        case SDLK_DELETE: (void)s->edit.Delete(); break;
        case SDLK_LEFT: s->edit.MoveLeft(); break;
        case SDLK_RIGHT: s->edit.MoveRight(); break;
        case SDLK_HOME: s->edit.MoveHome(); break;
        case SDLK_END: s->edit.MoveEnd(); break;
        default: break;
    }
    return true;
}

bool SettingsPanel::graphicsDropdownOpen() const {
    for (const Elm::Dropdown* dd : allDropdowns()) {
        if (dd->control.open) return true;
    }
    return false;
}

bool SettingsPanel::dropdownKey(SDL_Keycode key) {
    Elm::Dropdown* active = nullptr;
    // Captura antes de KeyPressed fechar o combo com Enter.
    FormSlot* const activeForm = openFormDropdown();
    auto emitChoice = [&](const Elm::Dropdown& dd) {
        for (const DropdownSlot& slot : dropdownSlots()) {
            if (slot.dd == &dd) {
                pending_.push_back({slot.field, static_cast<int>(dd.control.selectedIndex), 0.f, false});
                return;
            }
        }
        if (activeForm && &activeForm->dropdown == &dd) {
            pending_.push_back(formChange(activeForm->id, 0.f, false, static_cast<int>(dd.control.selectedIndex), ""));
        }
    };
    active = openDropdown();
    if (!active) return false;
    active->states.focused = true;
    if (key == SDLK_BACKSPACE) { active->BackspaceSearch(); return true; }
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
    const Elm::DropdownEvents ev = active->KeyPressed(dk, popupWindowRect());
    if (ev.valueChanged) emitChoice(*active);
    if (ev.closed) syncTextInput(false);
    return true;
}

Elm::Dropdown* SettingsPanel::openDropdown() {
    for (Elm::Dropdown* dd : allDropdownsMutable()) {
        if (dd->control.open) return dd;
    }
    if (FormSlot* s = openFormDropdown()) return &s->dropdown;
    return nullptr;
}

SettingsPanel::FormSlot* SettingsPanel::openFormDropdown() {
    for (std::size_t i = 0; i < sm::kTabCount; ++i) {
        if (!open_[i]) continue;
        for (auto& s : formPool_[i]) {
            if (s->kind == settings_form::RowKind::Dropdown && s->dropdown.control.open) return s.get();
        }
    }
    return nullptr;
}

bool SettingsPanel::formDropdownPointer(FormSlot& s, Elm::PointerPhase phase, const SU::Vec2& p) {
    const Elm::DropdownEvents ev = dropdownEvents(s.dropdown, phase, p);
    if (ev.opened) {
        closeOthers(&s.dropdown);
        syncTextInput(true);   // ativa SDL_EVENT_TEXT_INPUT para a busca digitada no combo
    } else if (ev.closed) {
        syncTextInput(false);
    }
    if (ev.valueChanged) {
        pending_.push_back(formChange(s.id, 0.f, false, static_cast<int>(s.dropdown.control.selectedIndex), ""));
    }
    return ev.opened || ev.closed || ev.valueChanged;
}

bool SettingsPanel::formPointer(Elm::PointerPhase phase, const SU::Vec2& p) {
    if (graphicsDropdownOpen()) return false;   // a lista da aba Graficos cobre o resto (contentPointer)
    if (FormSlot* open = openFormDropdown()) {  // lista aberta de combo de linha: so ela recebe o ponteiro
        formDropdownPointer(*open, phase, p);
        return true;
    }
    bool used = false;
    for (std::size_t i = 0; i < sm::kTabCount; ++i) {
        if (!open_[i]) continue;
        for (std::size_t k = 0; k < formPool_[i].size(); ++k) {
            used = formSlotPointer(i, k, *formPool_[i][k], phase, p) || used;
        }
    }
    return used;
}

bool SettingsPanel::formSlotPointer(std::size_t i, std::size_t k, FormSlot& s, Elm::PointerPhase phase, const SU::Vec2& p) {
    using settings_form::RowKind;
    switch (s.kind) {
        case RowKind::Slider:
            return sliderPointer(i, k, s, phase, p);
        case RowKind::Check: {
            const Elm::CheckboxEvents ev = s.check.OnPointer(event(phase, p, s.check.border));
            if (ev.valueChanged) pending_.push_back(formChange(s.id, 0.f, s.check.checked, 0, ""));
            return ev.pressStarted || ev.valueChanged || ev.pressEnded || ev.clicked;
        }
        case RowKind::Dropdown:
            return formDropdownPointer(s, phase, p);
        case RowKind::Radio: {
            const Elm::RadioEvents ev = s.radio.OnPointer(event(phase, p, s.radio.border));
            if (ev.valueChanged) pending_.push_back(formChange(s.id, 0.f, false, static_cast<int>(s.radio.selectedId), ""));
            return ev.pressStarted || ev.valueChanged || ev.pressEnded || ev.clicked;
        }
        case RowKind::Button: {
            const Elm::ButtonEvents ev = s.button.OnPointer(event(phase, p, s.button.border));
            if (ev.clicked) pending_.push_back(formChange(s.id, 0.f, false, 0, ""));
            return ev.pressStarted || ev.pressEnded || ev.clicked;
        }
        case RowKind::Text:
            if (phase == Elm::PointerPhase::Down && contains(s.box, p)) {
                focusText(i, k, s);
                return true;
            }
            return false;
        case RowKind::Heading:
        case RowKind::Note:
        case RowKind::Gap:
            return false;
    }
    return false;
}

void SettingsPanel::appendForm(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint) {
    using settings_form::RowKind;
    constexpr float z = Metrics::kControlZ;
    for (std::size_t i = 0; i < sm::kTabCount; ++i) {
        if (!open_[i]) continue;
        for (auto& sp : formPool_[i]) {
            FormSlot& s = *sp;
            switch (s.kind) {
                case RowKind::Slider:
                    if (s.hidden) break;
                    append(items, paint, Elm::BuildSliderItems(s.slider, sliderStyle_, z, paint), kContentClip);
                    break;
                case RowKind::Check:   // toggle: ja desenhado no canvas (drawToggle), nada a acrescentar aqui
                    break;
                case RowKind::Dropdown: {
                    Elm::DropdownStyle style = dropdownStyle_;
                    if (contains(s.dropdown.border, hover_) && !s.dropdown.control.disabled) style.button = sui::PaletteColor(editor::theme_colors::Active().btnHover);
                    append(items, paint, Elm::BuildDropdownButtonItems(s.dropdown, style, z, paint), kContentClip);
                    break;
                }
                case RowKind::Radio:
                    append(items, paint, Elm::BuildRadioGroupItems(s.radio, radioStyle_, z, paint), kContentClip);
                    break;
                case RowKind::Button: {
                    Elm::ButtonStyle style = buttonStyle_;
                    const bool hot = !s.button.states.disabled && contains(s.button.border, hover_);
                    style.background = hot ? sui::PaletteColor(editor::theme_colors::Active().btnHover) : btnColor_;
                    append(items, paint, Elm::BuildButtonBackground(s.button, style, z, paint), kContentClip);
                    break;
                }
                default:
                    break;
            }
        }
    }
}

void SettingsPanel::appendControls(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, bool graphics) {
    constexpr float z = Metrics::kControlZ;
    if (graphics) append(items, paint, Elm::BuildRadioGroupItems(apis_, radioStyle_, z, paint), kContentClip);
    for (const Elm::Dropdown* dd : allDropdowns()) {
        if (isGraphicsDropdown(dd) != graphics) continue;
        // Hover: degrau de superficie, igual ao dos botoes (o destaque do tema fica para a selecao).
        Elm::DropdownStyle style = dropdownStyle_;
        if (dd->border.Contains(hover_) && !dd->control.disabled) style.button = sui::PaletteColor(editor::theme_colors::Active().btnHover);
        append(items, paint, Elm::BuildDropdownButtonItems(*dd, style, z, paint), kContentClip);
    }
    if (graphics) append(items, paint, Elm::BuildSliderItems(scale_, sliderStyle_, z, paint), kContentClip);
}

void SettingsPanel::appendPopups(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, std::uint32_t clip) {
    for (const Elm::Dropdown* dd : allDropdowns()) {
        if (dd->control.open) {
            append(items, paint, Elm::BuildDropdownPopupItems(*dd, dropdownStyle_, clip, Metrics::kPopupZ, paint), clip);
        }
    }
    forEachFormSlot([&](FormSlot& s) {
        if (s.kind == settings_form::RowKind::Dropdown && s.dropdown.control.open) {
            append(items, paint, Elm::BuildDropdownPopupItems(s.dropdown, dropdownStyle_, clip, Metrics::kPopupZ, paint),
                   clip);
        }
    });
}

void SettingsPanel::append(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint, std::vector<SR::UIRenderItem> built, std::uint32_t clip) const {
    for (SR::UIRenderItem& item : built) {
        item.handle = sui::handleFor(0);
        item.clipIndex = clip;
        item.layout.resolvedPosition.x += rect_.x;
        item.layout.resolvedPosition.y += rect_.y;
    }
    paint += built.size() + 1;
    items.insert(items.end(), built.begin(), built.end());
}

bool SettingsPanel::pointer(Elm::PointerPhase phase, float x, float y) {
    if (phase == Elm::PointerPhase::Move) hover_ = {x - rect_.x, y - rect_.y};   // hover: cabecalhos, combos, opcoes
    if (handleNumDrag(phase, x - rect_.x)) return true;
    if (!inside(x, y) && !pointInOpenPopup(x, y)) {
        if (phase == Elm::PointerPhase::Down) {
            closeAllDropdowns();
            commitText();
        }
        return false;
    }
    const SU::Vec2 p{x - rect_.x, y - rect_.y};
    if (phase == Elm::PointerPhase::Down) blurOutside(p);   // clique fora do campo de texto confirma o texto
    if (colorPopup_.isOpen()) {   // seletor de cor aberto: a caixa dele recebe o ponteiro primeiro
        if (colorPopup_.contains(p) || colorPopup_.dragging()) {   // arrasto em curso segue mesmo fora da caixa
            colorPopup_.pointer(phase, p, window_);
            return true;
        }
        if (phase == Elm::PointerPhase::Down) colorPopup_.close(window_);
    }
    if (phase == Elm::PointerPhase::Down && palette_ == static_cast<int>(editor::palette::kCustomIndex) && contains(customSwatch_, p)) {
        openCustomPicker();
        return true;
    }
    if (phase == Elm::PointerPhase::Down && colorGroupPointer(p)) return true;   // amostra de cor das linhas (Sol, Ceu...)
    if (!pointInOpenPopup(x, y)) {
        if (phase == Elm::PointerPhase::Up && sectionPointer(p)) return true;
        if (phase == Elm::PointerPhase::Up && paletteRowPointer(p)) return true;
        if (appearanceSliderPointer(phase, p)) return true;
        if (phase == Elm::PointerPhase::Down && scrollbarPointer(p)) return true;
    }
    if (formPointer(phase, p)) return true;
    if (!open_[kGraphicsTab] && !open_[kQualityTab]) return true;
    if (open_[kGraphicsTab] && phase == Elm::PointerPhase::Down && stepperClick(p)) return true;
    contentPointer(phase, p);
    return true;
}

void SettingsPanel::releasePointer(float x, float y) {
    const SU::Vec2 p{x - rect_.x, y - rect_.y};
    if (handleNumDrag(Elm::PointerPhase::Up, p.x)) return;
    if (colorPopup_.isOpen()) colorPopup_.pointer(Elm::PointerPhase::Up, p, window_);
    if (appearanceSliderPointer(Elm::PointerPhase::Up, p)) return;
    if (formPointer(Elm::PointerPhase::Up, p)) return;
    if (open_[kGraphicsTab] || open_[kQualityTab]) contentPointer(Elm::PointerPhase::Up, p);
}

bool SettingsPanel::sectionPointer(const SU::Vec2& p) {
    for (std::size_t i = 0; i < sm::kTabCount; ++i) {
        if (headers_[i].contains(p.x, p.y)) {
            open_[i] = !open_[i];
            if (!open_[i]) closeAllDropdowns();   // lista aberta nao sobrevive ao recolher
            return true;
        }
    }
    return false;
}

bool SettingsPanel::paletteRowPointer(const SU::Vec2& p) {
    for (std::size_t k = 0; k <= editor::palette::kCustomIndex; ++k) {
        if (paletteRows_[k].contains(p.x, p.y)) {
            pending_.push_back({sc::Field::Palette, static_cast<int>(k), 0.f, false});
            return true;
        }
    }
    return customPointer(p);
}

bool SettingsPanel::customPointer(const SU::Vec2& p) {
    for (std::size_t b = 0; b < editor::palette::kBaseCount; ++b) {
        if (baseBtns_[b].contains(p.x, p.y)) { colorSlot_ = static_cast<int>(b); return true; }
    }
    const int tokens = static_cast<int>(editor::palette::kTokenCount);
    if (tokenPrev_.contains(p.x, p.y)) { colorSlot_ = 5 + (colorSlot_ >= 5 ? (colorSlot_ - 5 + tokens - 1) % tokens : tokens - 1); return true; }
    if (tokenNext_.contains(p.x, p.y)) { colorSlot_ = 5 + (colorSlot_ >= 5 ? (colorSlot_ - 5 + 1) % tokens : 0); return true; }
    for (std::size_t k = 0; k < themeRows_.size(); ++k) {
        if (themeRows_[k].contains(p.x, p.y)) {
            pending_.push_back({sc::Field::ThemeFile, static_cast<int>(k), 0.f, false});
            return true;
        }
    }
    return false;
}

bool SettingsPanel::stripPointer(Elm::PointerPhase phase, const SU::Vec2& p) {
    if (phase == Elm::PointerPhase::Up && p.x < Metrics::kStripArrowW) {
        tabs_.scrollX -= 3.f * (tabs_.tabWidth + tabs_.tabGap);
        clampStrip();
        return true;
    }
    if (phase == Elm::PointerPhase::Up && p.x >= rect_.w - Metrics::kStripArrowW) {
        tabs_.scrollX += 3.f * (tabs_.tabWidth + tabs_.tabGap);
        clampStrip();
        return true;
    }
    const Elm::TabEvents ev = tabs_.OnPointer(event(phase, p, tabs_.border));
    if (ev.changed) pending_.push_back({sc::Field::Tab, static_cast<int>(tabs_.control.activeIndex), 0.f, false});
    return true;
}

bool SettingsPanel::wheel(float x, float y, float dy) {
    if (Elm::Dropdown* dd = openDropdown()) {
        const SU::Vec2 p{x - rect_.x, y - rect_.y};
        if (contains(dd->Popup(), p)) {
            dd->ScrollPopup(-dy * dd->rowHeight * 2.f);
            return true;
        }
    }
    if (!inside(x, y)) return false;
    const float delta = -dy * Metrics::kWheelStep;
    if (y - rect_.y < Metrics::kStripH) {
        tabs_.scrollX += delta;
        clampStrip();
        return true;
    }
    scroll_.scrollOffset.y += delta;
    scroll_.ClampScroll();
    return true;
}

bool SettingsPanel::scrollbarPointer(const SU::Vec2& p) {
    if (!sbar_.pointerDown(p.x, p.y, scroll_.scrollOffset.y)) return false;
    scroll_.ClampScroll();
    return true;
}

bool SettingsPanel::dragScrollbar(float x, float y) {
    if (sbar_.pointerMove(x - rect_.x, y - rect_.y, scroll_.scrollOffset.y)) scroll_.ClampScroll();
    return true;
}

void SettingsPanel::contentPointer(Elm::PointerPhase phase, const SU::Vec2& p) {
    // Combo aberto: a lista cobre os controles de baixo, entao so ele recebe o ponteiro.
    for (const DropdownSlot& slot : dropdownSlots()) {
        if (!slot.dd->control.open) continue;
        applyDropdown(*slot.dd, phase, p, slot.field);
        return;
    }
    if (open_[kGraphicsTab]) {   // categoria Graphics and API
        const Elm::RadioEvents radio = apis_.OnPointer(event(phase, p, apis_.border));
        if (radio.valueChanged) pending_.push_back({sc::Field::Api, sb::ReadApiRadio(apis_), 0.f, false});
        applyDropdown(resolution_, phase, p, sc::Field::ResMode);
        if (scaleEnabled_) {   // com o FSR ligado a escala e do FSR: o slider nao recebe o ponteiro
            if (phase == Elm::PointerPhase::Down && contains(scaleBox_, p)) {
                commitText();
                numDrag_.Press(1u, p.x, scale_.Value());
                dragSection_ = kScaleSection;
                dragIndex_ = 0;
                return;
            }
            const Elm::SliderEvents slide = scale_.OnPointer(event(phase, p, scale_.border));
            if (slide.valueChanged) pending_.push_back({sc::Field::RenderScale, 0, scale_.Value(), false});
        }
        applyDropdown(upscale_, phase, p, sc::Field::Upscale);
    }
    if (open_[kQualityTab]) {   // categoria Quality
        applyDropdown(aa_, phase, p, sc::Field::Aa);
        applyDropdown(textureFilter_, phase, p, sc::Field::TextureFilter);
        applyCheck(vsync_, phase, p, sc::Field::Vsync);
        applyDropdown(fps_, phase, p, sc::Field::Fps);
        applyCheck(pixel_, phase, p, sc::Field::PixelFilter);
    }
}

Elm::DropdownEvents SettingsPanel::dropdownEvents(Elm::Dropdown& dd, Elm::PointerPhase phase, const SU::Vec2& p) {
    if (dd.control.open) {
        if (dd.ScrollbarDragging()) {
            if (phase == Elm::PointerPhase::Move) (void)dd.PopupPointerMove(p, dropdownStyle_);
            else if (phase == Elm::PointerPhase::Up) (void)dd.PopupPointerUp();
            return {};
        }
    }
    const bool onList = dd.control.open && contains(dd.Popup(), p);
    Elm::DropdownEvents ev;
    if (onList) {
        if (phase == Elm::PointerPhase::Down && dd.PopupPointerDown(p, dropdownStyle_)) return ev;
        if (phase == Elm::PointerPhase::Move) {
            (void)dd.PopupPointerMove(p, dropdownStyle_);
            if (!dd.ScrollbarDragging()) (void)dd.HoverAt(p);
            return ev;
        }
        if (phase == Elm::PointerPhase::Up) ev = dd.ChooseAt(p, popupWindowRect());
    } else if (dd.control.open && phase == Elm::PointerPhase::Down && !contains(dd.border, p)) {
        ev = dd.CloseOutside();
    } else {
        ev = dd.OnPointer(event(phase, p, dd.border), popupWindowRect());
    }
    return ev;
}

void SettingsPanel::applyDropdown(Elm::Dropdown& dd, Elm::PointerPhase phase, const SU::Vec2& p, sc::Field field) {
    const Elm::DropdownEvents ev = dropdownEvents(dd, phase, p);
    if (ev.opened) {
        closeOthers(&dd);
        syncTextInput(true);   // ativa SDL_EVENT_TEXT_INPUT para a busca digitada no combo
    } else if (ev.closed) {
        syncTextInput(false);
    }
    if (ev.valueChanged) pending_.push_back({field, static_cast<int>(dd.control.selectedIndex), 0.f, false});
}

void SettingsPanel::applyCheck(Elm::Checkbox& cb, Elm::PointerPhase phase, const SU::Vec2& p, sc::Field field) {
    const Elm::CheckboxEvents ev = cb.OnPointer(event(phase, p, cb.border));
    if (ev.valueChanged) pending_.push_back({field, 0, 0.f, cb.checked});
}

bool SettingsPanel::contains(const SU::Rect& box, const SU::Vec2& p) {
    return p.x >= box.position.x && p.x < box.position.x + box.size.x && p.y >= box.position.y &&
           p.y < box.position.y + box.size.y;
}

bool SettingsPanel::stepperClick(const SU::Vec2& p) {
    for (Stepper& s : steps_) {
        if (sui::Box{s.minus.x, s.minus.y, s.minus.w, s.minus.h}.contains(p.x, p.y)) return step(s, -Metrics::kCustomStep);
        if (sui::Box{s.plus.x, s.plus.y, s.plus.w, s.plus.h}.contains(p.x, p.y)) return step(s, Metrics::kCustomStep);
    }
    return false;
}

bool SettingsPanel::step(const Stepper& s, int delta) {
    const int next = std::clamp(s.value + delta, s.minValue, s.maxValue);
    if (next != s.value) pending_.push_back({s.field, next, 0.f, false});
    return true;
}

void SettingsPanel::syncTextInput(bool start) {
    if (!window_) return;
    if (start) {
        SDL_StartTextInput(window_);
        textInputOn_ = true;
    } else if (textInputOn_ && !focusedSlot() && !colorPopup_.editingHex() && !openDropdown()) {
        SDL_StopTextInput(window_);
        textInputOn_ = false;
    }
}

void SettingsPanel::closeOthers(const Elm::Dropdown* keep) {
    for (const DropdownSlot& slot : dropdownSlots()) {
        if (slot.dd != keep) (void)slot.dd->CloseOutside();   // limpa popup, busca e arraste de scroll
    }
    forEachFormSlot([&](FormSlot& s) {
        if (s.kind == settings_form::RowKind::Dropdown && &s.dropdown != keep) {
            (void)s.dropdown.CloseOutside();
        }
    });
    if (!keep) syncTextInput(false);
}

std::array<SettingsPanel::DropdownSlot, 5> SettingsPanel::dropdownSlots() {
    return {{{&resolution_, sc::Field::ResMode},
             {&upscale_, sc::Field::Upscale},
             {&aa_, sc::Field::Aa},
             {&textureFilter_, sc::Field::TextureFilter},
             {&fps_, sc::Field::Fps}}};
}

}  // namespace editor::settings_panel
