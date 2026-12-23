// Configuracoes: linhas genericas de formulario (settings_form.hpp), valores digitados e campo de texto.
#include "settings_panel.hpp"
#include "ui_anim_color.hpp"

namespace editor::settings_panel {

float SettingsPanel::layoutForm(std::size_t i, const settings_form::Rows& rows, float y) {
    syncFormPool(i, rows);
    for (std::size_t k = 0; k < rows.size(); ++k) {
        const std::size_t n = colorGroupSize(rows, k);
        if (n != 0) {
            y = layoutColorGroup(i, k, n, rows, y);
            k += n - 1;
            continue;
        }
        y = layoutFormRow(i, k, rows[k], y);
    }
    return y;
}

std::size_t SettingsPanel::colorGroupSize(const settings_form::Rows& rows, std::size_t k) {
    using settings_form::RowKind;
    auto has = [&](std::size_t j, const char* tag) {
        return j < rows.size() && rows[j].kind == RowKind::Slider && rows[j].label.find(tag) != std::string::npos;
    };
    if (!has(k, " (R)") || !has(k + 1, " (G)") || !has(k + 2, " (B)")) return 0;
    return has(k + 3, " (A)") ? 4 : 3;
}

float SettingsPanel::layoutColorGroup(std::size_t i, std::size_t k, std::size_t n, const settings_form::Rows& rows, float y) {
    ColorGroup g;
    g.section = i;
    g.first = k;
    g.count = n;
    g.enabled = rows[k].enabled;
    for (std::size_t j = 0; j < n; ++j) {
        FormSlot& s = slotFor(i, k + j, settings_form::RowKind::Slider);
        s.hidden = true;
        s.id = rows[k + j].id;
        s.box = SU::Rect{};
        s.slider.border = SU::Rect{};
        g.ids[j] = rows[k + j].id;
        g.rgba[j] = std::clamp(rows[k + j].value, 0.f, 1.f);
    }
    const bool live = colorPopup_.isOpen() && colorPopup_.key() == kFormColorKey && activeGroup_.section == i && activeGroup_.first == k;
    const float* c = live ? formRgba_ : g.rgba;
    std::string label = rows[k].label;
    label.erase(label.find(" (R)"), 4);
    const SU::Vec4 ink = g.enabled ? theme_.text : theme_.textDim;
    g.box = rectOf(Metrics::kPad + labelW_, y, controlW_, Metrics::kRowH);
    rowLabel(y + 5.f, label, ink, 8.f);
    const bool hot = g.enabled && contains(g.box, hover_);
    canvas_.addSolid(g.box.position.x, y, g.box.size.x, g.box.size.y, hot ? theme_.accent : btnColor_, 0.2f, editor::ui_style::buttonRadius());
    canvas_.addSolid(g.box.position.x + 6.f, y + 5.f, 26.f, Metrics::kRowH - 10.f, SU::Vec4{c[0], c[1], c[2], n == 4 ? c[3] : 1.f}, 0.24f);
    std::string text = im::HexText(c);
    if (n == 4) text += "   A " + std::to_string(static_cast<int>(c[3] * 100.f + 0.5f)) + "%";
    canvas_.addText(g.box.position.x + 40.f, y + 5.f, text, Metrics::kFont, ink, g.box.size.x - 46.f);
    colorGroups_.push_back(g);
    tip(Metrics::kPad, y, textWidth(), Metrics::kRowH, rowTip(rows[k]));   // dica do grupo de cor (primeira linha)
    return y + Metrics::kRowH + Metrics::kGap;
}

bool SettingsPanel::colorGroupPointer(const SU::Vec2& p) {
    for (const ColorGroup& g : colorGroups_) {
        if (!g.enabled || !open_[g.section] || !contains(g.box, p)) continue;
        activeGroup_ = g;
        for (int j = 0; j < 4; ++j) formRgba_[j] = g.rgba[j];
        const float total = Metrics::kColorPopupH + color_popup::ColorPopup::kExtraH;
        float y = g.box.position.y + g.box.size.y + 4.f;
        if (y + total > rect_.h) y = std::max(0.f, g.box.position.y - total - 4.f);
        const float x = std::min(g.box.position.x, std::max(0.f, rect_.w - Metrics::kColorPopupW - 2.f));
        colorPopup_.open(kFormColorKey, formRgba_, SU::Rect{{x, y}, {Metrics::kColorPopupW, Metrics::kColorPopupH}},
                         g.count == 4 ? &formRgba_[3] : nullptr);
        return true;
    }
    return false;
}

void SettingsPanel::syncFormPool(std::size_t i, const settings_form::Rows& rows) {
    auto& pool = formPool_[i];
    if (pool.size() == rows.size()) return;
    if (focusSection_ == i) dropFocus();
    pool.clear();
    for (std::size_t k = 0; k < rows.size(); ++k) pool.push_back(std::make_unique<FormSlot>());
}

SettingsPanel::FormSlot& SettingsPanel::slotFor(std::size_t i, std::size_t k, settings_form::RowKind kind) {
    std::unique_ptr<FormSlot>& p = formPool_[i][k];
    if (p->kind != kind) {
        if (isFocused(i, k)) dropFocus();
        p = std::make_unique<FormSlot>();
        p->kind = kind;
    }
    return *p;
}

float SettingsPanel::layoutFormRow(std::size_t i, std::size_t k, const settings_form::Row& row, float y) {
    const float y0 = y;
    const float next = layoutFormRowImpl(i, k, row, y);
    using settings_form::RowKind;
    if (row.kind != RowKind::Heading && row.kind != RowKind::Note && row.kind != RowKind::Gap)
        tip(Metrics::kPad, y0, textWidth(), next - y0 - Metrics::kGap, rowTip(row));
    return next;
}

float SettingsPanel::layoutFormRowImpl(std::size_t i, std::size_t k, const settings_form::Row& row, float y) {
    using settings_form::RowKind;
    FormSlot& s = slotFor(i, k, row.kind);
    s.id = row.id;
    const float x = Metrics::kPad + labelW_;
    const SU::Vec4 ink = row.enabled ? theme_.text : theme_.textDim;
    switch (row.kind) {
        case RowKind::Heading:   // o titulo usa a cor e o tamanho dos titulos (a fonte nao tem negrito)
            canvas_.addText(Metrics::kPad, y + 4.f, row.label, Metrics::kTitleFont, headingColor_, textWidth());
            return y + Metrics::kHeadingH;
        case RowKind::Note: {
            if (!row.label.empty()) y += canvas_.addParagraph(Metrics::kPad, y, row.label, Metrics::kFont, ink, textWidth()) + Metrics::kGap;
            if (!row.note.empty()) y += canvas_.addParagraph(Metrics::kPad, y, row.note, Metrics::kSmallFont, theme_.textDim, textWidth()) + Metrics::kGap;
            return y;
        }
        case RowKind::Gap:
            return y + Metrics::kRowH * 0.5f;
        case RowKind::Button: {
            s.button.states.disabled = !row.enabled;
            const float r = editor::ui_style::buttonRadius();
            s.button.cornerRadius = r;
            s.button.border = rectOf(x, y, controlW_, Metrics::kRowH);
            const float hk = editor::uianim::level(
                editor::uianim::keyXY(editor::uianim::kSetButton, x, y),
                row.enabled && contains(s.button.border, hover_));
            canvas_.addSolid(x - 1.f, y - 1.f, controlW_ + 2.f, Metrics::kRowH + 2.f,
                             editor::uianim::mix(theme_.divider, theme_.accent, hk), 0.18f, r + 1.f);
            const float pad = 8.f;
            const float maxW = std::max(10.f, controlW_ - 2.f * pad);
            const float tw = canvas_.layout(row.label, Metrics::kFont).size.x;
            const float tx = tw <= maxW ? x + (controlW_ - tw) * 0.5f : x + pad;
            canvas_.addText(tx, y + 6.f, row.label, Metrics::kFont, ink, maxW);
            return y + Metrics::kRowH + Metrics::kGap;
        }
        case RowKind::Text: {
            const bool focused = isFocused(i, k);
            s.box = rectOf(x, y, controlW_, Metrics::kRowH);
            // Sem foco, o campo mostra o valor da janela. So recarrega quando ele mudou la (row.text diferente do
            // ultimo recebido), para o texto confirmado nao voltar ao valor antigo enquanto o pedido ainda vai.
            if (!focused && row.text != s.known) s.edit = W::TextEditState(row.text);
            s.known = row.text;
            const std::string& shown = s.edit.Text();
            rowLabel(y + 6.f, row.label, ink, 6.f);
            const float r = std::max(3.f, editor::ui_style::buttonRadius());
            canvas_.addSolid(s.box.position.x - 1.f, s.box.position.y - 1.f, s.box.size.x + 2.f, s.box.size.y + 2.f,
                             focused ? theme_.accent : theme_.divider, 0.19f, r + 1.f);
            canvas_.addSolid(s.box.position.x, s.box.position.y, s.box.size.x, s.box.size.y, focused ? theme_.surface : btnColor_,
                             0.2f, r);
            canvas_.addText(s.box.position.x + 8.f, y + 6.f, shown, Metrics::kFont, ink, s.box.size.x - 16.f);
            if (focused) {   // caret no fim do texto ate o caret (medido com a fonte do canvas)
                const float cx = s.box.position.x + 8.f + canvas_.layout(shown.substr(0, s.edit.Caret()), Metrics::kFont).size.x;
                canvas_.addSolid(cx, y + 4.f, 1.5f, Metrics::kRowH - 8.f, theme_.text, 0.25f);
            }
            return y + Metrics::kRowH + Metrics::kGap;
        }
        case RowKind::Slider: {
            const bool asInt = row.isInt;
            s.hidden = false;
            s.slider.range = Elm::SliderRange{row.lo, row.hi, asInt ? 1.f : 0.f, asInt};
            s.slider.SetValue(settings_form::ClampSliderValue(row.value, row.lo, row.hi, asInt));
            s.slider.states.disabled = !row.enabled;
            s.slider.border = rectOf(x, y, controlW_ - Metrics::kValueW, Metrics::kRowH);
            rowLabel(y + 5.f, row.label, ink, 8.f);
            s.lo = row.lo;
            s.hi = row.hi;
            s.step = asInt ? 1.f : 0.f;
            s.isInt = asInt;
            const std::string shown = row.note.empty() ? Elm::SliderValueText(s.slider) : row.note;
            layoutValueBox(s, i, k, y, shown);
            return y + Metrics::kRowH + Metrics::kGap;
        }
        case RowKind::Check: {
            s.check.checked = row.on;
            s.check.states.disabled = !row.enabled;
            s.box = rectOf(Metrics::kPad, y, textWidth(), Metrics::kRowH);
            s.check.border = rectOf(x, y, controlW_, Metrics::kRowH);
            // Toggle (mesmo desenho dos controles fixos): o hover realca o contorno do trilho, sem pintar a linha.
            rowLabel(y + 6.f, row.label, ink, 6.f);
            drawToggle(x, y, row.on, row.enabled, contains(s.box, hover_));
            return y + Metrics::kRowH + Metrics::kGap;
        }
        case RowKind::Dropdown: {
            sb::SyncDropdown(s.dropdown, row.options, row.index);
            s.dropdown.control.disabled = !row.enabled;
            s.dropdown.states.disabled = !row.enabled;
            s.dropdown.border = rectOf(x, y, controlW_, Metrics::kRowH);
            const bool hot = row.enabled && (s.dropdown.control.open || contains(s.dropdown.border, hover_));
            const float r = std::max(3.f, editor::ui_style::buttonRadius());
            canvas_.addSolid(x - 1.f, y - 1.f, controlW_ + 2.f, Metrics::kRowH + 2.f,
                             hot ? theme_.accent : theme_.divider, 0.19f, r + 1.f);
            rowLabel(y + 6.f, row.label, ink, 6.f);
            dropdownValue(s.dropdown);
            return y + Metrics::kRowH + Metrics::kGap;
        }
        case RowKind::Radio: {
            Elm::RadioGroup& g = s.radio;
            g.rowHeight = Metrics::kRadioRowH;
            g.states.disabled = !row.enabled;
            g.options.clear();
            for (std::size_t j = 0; j < row.options.size(); ++j) {
                (void)g.AddOption(static_cast<Elm::RadioOptionId>(j), row.options[j]);
            }
            const bool asked = row.index >= 0 && row.index < static_cast<int>(row.options.size());
            g.selectedId = asked ? static_cast<Elm::RadioOptionId>(row.index) : Elm::NoRadioOption;
            const float h = static_cast<float>(row.options.size()) * Metrics::kRadioRowH;
            g.border = rectOf(x, y, controlW_, h);
            rowLabel(y + 2.f, row.label, ink, 6.f);
            for (std::size_t j = 0; j < g.options.size(); ++j) {
                const SU::Rect r = Elm::RadioLabelRect(g, radioStyle_, j);
                canvas_.addText(r.position.x, r.position.y + 2.f, g.options[j].label, Metrics::kFont, ink, r.size.x);
            }
            return y + h + Metrics::kGap;
        }
    }
    return y;
}

SettingsPanel::FormSlot* SettingsPanel::slotAt(std::size_t sec, std::size_t idx) {
    if (sec == kFixedSection) return idx < kFixedCount ? &fixed_[idx] : nullptr;
    if (sec >= sm::kTabCount || idx >= formPool_[sec].size()) return nullptr;
    return formPool_[sec][idx].get();
}

void SettingsPanel::commitSliderEdit(FormSlot& s) {
    if (s.typedHi > s.typedLo) {   // tamanho de fonte: o numero digitado vale alem da faixa do slider (prendido por seguranca)
        float typedFree = 0.f;
        if (slider_edit::ParseTypedNumber(s.edit.Text(), typedFree)) {
            typedFree = std::clamp(typedFree, s.typedLo, s.typedHi);
            if (std::fabs(typedFree - s.modelValue) > 1e-4f) {
                s.slider.SetValue(std::clamp(typedFree, s.lo, s.hi));
                pending_.push_back(sc::Change{s.field, s.index, typedFree, false});
            }
        }
        return;
    }
    const float typed = slider_edit::CommitSliderText(s.edit.Text(), s.slider.Value(), s.lo, s.hi, s.step, s.isInt);
    if (s.slider.SetValue(typed)) sliderChanged(s);
}

void SettingsPanel::customPicked(const float rgb[3]) {
    const int slot = std::clamp(colorSlot_, 0, 12);
    for (int ch = 0; ch < 3; ++ch) pending_.push_back(sc::Change{sc::Field::CustomColor, slot * 3 + ch, rgb[ch], false});
}

void SettingsPanel::openCustomPicker() {
    for (std::size_t ch = 0; ch < 3; ++ch) customRgb_[ch] = customModel_[ch];
    float y = customSwatch_.position.y + customSwatch_.size.y + 4.f;
    const float total = Metrics::kColorPopupH + color_popup::ColorPopup::kExtraH;
    if (y + total > rect_.h) y = std::max(0.f, customSwatch_.position.y - total - 4.f);
    const float x = std::min(customSwatch_.position.x, std::max(0.f, rect_.w - Metrics::kColorPopupW - 2.f));
    colorPopup_.open(0u, customRgb_, SU::Rect{{x, y}, {Metrics::kColorPopupW, Metrics::kColorPopupH}});
}

color_popup::Look SettingsPanel::colorLook() const {
    color_popup::Look look;
    look.frame.cornerRadius = editor::ui_style::windowRadius();
    look.frame.background = panelColor_;
    look.frame.border = theme_.divider;
    look.field = btnColor_;
    look.fieldFocus = theme_.surface;
    look.text = theme_.text;
    look.selection = theme_.accent;
    look.font = Metrics::kFont;
    look.fieldFont = editor::ui_style::uiFont(Metrics::kFont);
    look.zPanel = Metrics::kPopupZ;
    return look;
}

void SettingsPanel::sliderChanged(FormSlot& s) {
    const float value = s.slider.Value();
    if (s.field == sc::Field::Form) {
        pending_.push_back(formChange(s.id, value, false, 0, ""));
        return;
    }
    pending_.push_back(sc::Change{s.field, s.index, value, false});
}

void SettingsPanel::focusSlider(std::size_t i, std::size_t k, FormSlot& s) {
    if (isFocused(i, k)) return;
    commitText();
    s.known = Elm::SliderValueText(s.slider);
    if (s.typedHi > s.typedLo) {   // livre: o texto de partida e o valor real do modelo, mesmo alem do fim do slider
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.2f", static_cast<double>(s.modelValue));
        s.known = buf;
    }
    s.edit = W::TextEditState(s.known);
    focusText(i, k, s);
}

bool SettingsPanel::sliderPointer(std::size_t i, std::size_t k, FormSlot& s, Elm::PointerPhase phase, const SU::Vec2& p) {
    if (s.hidden) return false;   // slider de grupo de cor: quem responde e o seletor
    if (phase == Elm::PointerPhase::Down && !s.slider.states.disabled && contains(s.box, p)) {
        if (isFocused(i, k)) return true;
        commitText();
        const float cur = s.typedHi > s.typedLo ? s.modelValue : s.slider.Value();
        numDrag_.Press(1u, p.x, cur);
        dragSection_ = i;
        dragIndex_ = k;
        return true;
    }
    const Elm::SliderEvents ev = s.slider.OnPointer(event(phase, p, s.slider.border));
    if (ev.valueChanged) sliderChanged(s);
    return ev.pressStarted || ev.valueChanged || ev.pressEnded;
}

bool SettingsPanel::handleNumDrag(Elm::PointerPhase phase, float localX) {
    if (!numDrag_.Pending()) return false;
    if (phase == Elm::PointerPhase::Move) {
        const SDL_Keymod mod = SDL_GetModState();
        const bool sh = (mod & SDL_KMOD_SHIFT) != 0, ct = (mod & SDL_KMOD_CTRL) != 0;
        if (dragSection_ == kScaleSection) {
            float nv = 0.f;
            if (numDrag_.Move(localX, sh, ct, 2, scale_.range.minimum, scale_.range.maximum, nv)) {
                if (scale_.SetValue(nv)) pending_.push_back({sc::Field::RenderScale, 0, scale_.Value(), false});
            }
            return true;
        }
        FormSlot* s = slotAt(dragSection_, dragIndex_);
        if (!s) { numDrag_.Cancel(); dragSection_ = dragIndex_ = npos; return false; }
        const float lo = s->typedHi > s->typedLo ? s->typedLo : s->lo;
        const float hi = s->typedHi > s->typedLo ? s->typedHi : s->hi;
        const int dec = s->isInt ? 0 : (s->step >= 0.1f ? 1 : 2);
        float nv = 0.f;
        if (numDrag_.Move(localX, sh, ct, dec, lo, hi, nv)) {
            if (s->isInt) nv = std::round(nv);
            else if (s->step > 0.f) nv = std::clamp(std::round(nv / s->step) * s->step, lo, hi);
            if (s->typedHi > s->typedLo) {
                s->modelValue = nv;
                s->slider.SetValue(std::clamp(nv, s->lo, s->hi));
                pending_.push_back(sc::Change{s->field, s->index, nv, false});
            } else if (s->slider.SetValue(nv)) {
                sliderChanged(*s);
            }
        }
        return true;
    }
    if (phase == Elm::PointerPhase::Up) {
        const bool wasClick = numDrag_.Release();
        const std::size_t ds = dragSection_, di = dragIndex_;
        dragSection_ = dragIndex_ = npos;
        if (wasClick && ds != kScaleSection) {
            if (FormSlot* s = slotAt(ds, di)) focusSlider(ds, di, *s);
        }
        return true;
    }
    return false;
}

void SettingsPanel::focusText(std::size_t i, std::size_t k, FormSlot& s) {
    if (isFocused(i, k)) return;
    commitText();   // outro campo com foco: confirma antes de trocar
    focusSection_ = i;
    focusIndex_ = k;
    s.edit.MoveEnd();
    if (window_) {
        SDL_StartTextInput(window_);
        textInputOn_ = true;
    }
}

void SettingsPanel::dropFocus() {
    if (focusSection_ == npos) return;
    focusSection_ = npos;
    focusIndex_ = npos;
    if (window_ && textInputOn_ && !colorPopup_.editingHex() && !openDropdown()) {
        SDL_StopTextInput(window_);
        textInputOn_ = false;
    }
}

void SettingsPanel::commitText() {
    FormSlot* s = focusedSlot();
    if (!s) return;
    if (s->kind == settings_form::RowKind::Slider) {
        commitSliderEdit(*s);
    } else if (s->edit.Text() != s->known) {
        pending_.push_back(formChange(s->id, 0.f, false, 0, std::string(s->edit.Text())));
    }
    dropFocus();
}

}  // namespace editor::settings_panel
