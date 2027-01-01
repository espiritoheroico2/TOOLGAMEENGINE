// Inspector: linhas e controles basicos (rotulo, secao, deslizante, numero, combo, cor, texto, recurso).
#include "button_canvas.hpp"
#include "inspector_panel.hpp"
#include "inspector_tips.hpp"
#include "ui_anim_color.hpp"

namespace editor::inspector_panel {

void InspectorPanel::tipAt(const SU::Rect& box, const char* shown) {
    const char* id = tipKey_ ? tipKey_ : EnglishKey(shown);
    tipKey_ = nullptr;   // o id explicito vale so para o proximo controle
    const char* english = editor::inspector_tips::Lookup(id);
    if (!english) return;
    tips_.push_back({box, editor::T(english)});
}

InspectorPanel::Control& InspectorPanel::add(Kind kind, const SU::Rect& box, std::uint32_t key) {
    Control c;
    c.kind = kind;
    c.key = key;
    c.box = box;
    c.disabled = disabled_;
    controls_.push_back(std::move(c));
    return controls_.back();
}

void InspectorPanel::rowLabel(float x, float y, const std::string& text, SU::Vec4 color) {
    if (text.empty()) return;
    labels_.note(canvas_.layout(text, Metrics::kFont).size.x);
    const float sy = origin_.y + y;
    const bool onScreen = sy >= visible_.y && sy + Metrics::kRowH <= visible_.y + visible_.h;
    if (onScreen) canvas_.addTextTip(x, y, text, Metrics::kFont, color, labelW_ - 6.f, origin_.x, origin_.y);
    else canvas_.addText(x, y, text, Metrics::kFont, color, labelW_ - 6.f);
}

void InspectorPanel::collapseChevron(float cx, float cy, bool isOpen, SU::Vec4 col, float z) {
    constexpr float a = 3.5f;
    if (isOpen) {
        canvas_.addLine(cx - a, cy - a * 0.5f, cx, cy + a * 0.5f, 1.5f, col, z);
        canvas_.addLine(cx, cy + a * 0.5f, cx + a, cy - a * 0.5f, 1.5f, col, z);
    } else {
        canvas_.addLine(cx - a * 0.5f, cy - a, cx + a * 0.5f, cy, 1.5f, col, z);
        canvas_.addLine(cx + a * 0.5f, cy, cx - a * 0.5f, cy + a, 1.5f, col, z);
    }
}

void InspectorPanel::drawAccordionBar(float x, float y, float w, float h, const char* title, bool isOpen) {
    const bool hotNow = hoverLocal_.x >= x && hoverLocal_.x < x + w && hoverLocal_.y >= y && hoverLocal_.y < y + h;
    // Id em coordenadas do conteudo (soma a rolagem): o hover nao reinicia ao rolar.
    const float k = editor::uianim::level(editor::uianim::keyXY(editor::uianim::kInspHeader, x, y + scrollY_), hotNow);
    const float radius = std::max(6.f, editor::ui_style::buttonRadius());
    const SU::Vec4 hair = sui::PaletteColor(editor::theme_colors::Active().hairline);
    canvas_.addSolid(x, y, w, h, editor::uianim::mix(headerColor_, sui::PaletteColor(editor::theme_colors::Active().btnHover), k), Metrics::kZFill, radius);
    canvas_.addSolid(x + radius, y + h - 1.f, w - 2.f * radius, 1.f, hair, Metrics::kZFill + 0.01f);
    const float fontSz = editor::ui_type::kTitle;
    canvas_.addText(x + 12.f, y + (h - fontSz) * 0.5f - 1.f, title, fontSz, theme_.text, w - 44.f);
    collapseChevron(x + w - 16.f, y + h * 0.5f, isOpen, editor::uianim::mix(theme_.textDim, theme_.text, k), Metrics::kZFill + 0.03f);
}

bool InspectorPanel::beginSection(im::Section s, const char* title) {
    const float top = y_;
    const float w = width_ - 2.f * Metrics::kPad;
    const bool isOpen = expanders_.IsOpen(s);
    tipAt(rect(Metrics::kPad, y_, w, Metrics::kHeadH), title);   // dica do cabecalho da secao
    Control& c = add(Kind::Header, rect(Metrics::kPad, y_, w, Metrics::kHeadH), nextKey());
    c.section = s;
    c.disabled = false;   // abrir e fechar vale mesmo com o objeto travado
    c.onClick = [this, s] { expanders_.Toggle(s); };
    drawAccordionBar(Metrics::kPad, y_, w, Metrics::kHeadH, title, isOpen);
    y_ += Metrics::kHeadH;
    if (!isOpen) {
        y_ += Metrics::kGap;
        return false;
    }
    y_ += Metrics::kGap;
    groupTop_ = top;
    return true;
}

void InspectorPanel::endSection() {
    frames_.push_back(rect(Metrics::kPad, groupTop_, width_ - 2.f * Metrics::kPad, y_ - groupTop_ + Metrics::kGap * 0.5f));
    y_ += Metrics::kGap * 2.f;
}

void InspectorPanel::drawFieldBox(float x, float y, float w, float h, bool disabled, bool hot) {
    const float r = std::max(3.f, editor::ui_style::buttonRadius());
    // Contorno do campo em fade; id por posicao no conteudo (soma a rolagem) para nao reiniciar ao rolar.
    const float k = editor::uianim::level(editor::uianim::keyXY(editor::uianim::kInspField, x, y + scrollY_), !disabled && hot);
    const SU::Vec4 rim = editor::uianim::mix(theme_.divider, theme_.accent, k);
    canvas_.addSolid(x - 1.f, y - 1.f, w + 2.f, h + 2.f, rim, Metrics::kZField - 0.01f, r + 1.f);
    canvas_.addSolid(x, y, w, h, disabled ? fieldDisabled_ : fieldColor_, Metrics::kZField, r);
}

void InspectorPanel::sliderVal(const char* text, float val, im::Range range, std::function<void(float)> set, bool enabled, im::Range typed) {
    label(y_, text);
    tipRow(text);   // dica da linha
    const float sw = ctrlW_ - Metrics::kValueW;
    Control& c = add(Kind::Slider, rect(ctrlX_, y_, sw, Metrics::kRowH), nextKey());
    c.disabled = disabled_ || !enabled;
    c.value = val;
    c.range = range;
    c.setF = set;
    const float vx = ctrlX_ + sw + 4.f;
    const float vw = Metrics::kValueW - 4.f;
    Control& v = add(Kind::Num, rect(vx, y_, vw, Metrics::kRowH), nextKey());
    v.disabled = c.disabled;
    v.sliderValue = true;
    v.value = val;
    v.decimals = 2;
    v.range = typed.max > typed.min ? typed : range;
    v.text = im::FormatNumber(val, 2);
    v.setF = std::move(set);
    if (!editing(v.key)) {
        const bool hot = !v.disabled && hoverLocal_.x >= vx && hoverLocal_.x < vx + vw && hoverLocal_.y >= y_ && hoverLocal_.y < y_ + Metrics::kRowH;
        drawFieldBox(vx, y_, vw, Metrics::kRowH, v.disabled, hot);
        canvas_.addText(vx + 5.f, y_ + 5.f, v.text, Metrics::kFont, v.disabled ? theme_.textDim : theme_.text, vw - 10.f);
        dragOutline(v.key, vx, y_, vw, Metrics::kRowH);
    }
    nextRow();
}

void InspectorPanel::slider(const char* text, float* target, im::Range range, bool enabled, im::Range typed, std::function<void()> onChange) {
    sliderVal(text, *target, range, [target, onChange = std::move(onChange)](float v) {
        *target = v;
        if (onChange) onChange();
    }, enabled, typed);
}

void InspectorPanel::numberCell(float x, float w, char axis, float* target, int decimals, im::Range range, std::function<void()> changed, bool locked) {
    const float bx = x + (axis != 0 ? Metrics::kAxisW : 0.f);
    if (axis != 0) {
        const char letter[2] = {axis, 0};
        // Badge colorido estilo Unreal/Unity (Vermelho X, Verde Y, Azul Z) com letra branca.
        canvas_.addSolid(x, y_, Metrics::kAxisW, Metrics::kRowH, axisColor(axis), Metrics::kZField);
        canvas_.addText(x + 5.f, y_ + 5.f, letter, Metrics::kFont, sui::Srgb(1.f, 1.f, 1.f), Metrics::kAxisW - 4.f);
    }
    Control& c = add(Kind::Num, rect(bx, y_, w - (bx - x), Metrics::kRowH), nextKey());
    c.disabled = c.disabled || locked;   // eixo travado: cinza e sem edicao
    c.value = *target;
    c.decimals = decimals;
    c.range = range;
    c.text = im::FormatNumber(*target, decimals);
    c.setF = [target, changed](float v) {
        *target = v;
        if (changed) changed();   // quem depende do valor (ex.: tamanho do bloco) reage aqui
    };
    if (!editing(c.key)) {
        const float cw = w - (bx - x);
        const bool hot = !c.disabled && hoverLocal_.x >= bx && hoverLocal_.x < bx + cw && hoverLocal_.y >= y_ && hoverLocal_.y < y_ + Metrics::kRowH;
        drawFieldBox(bx, y_, cw, Metrics::kRowH, c.disabled, hot);
        canvas_.addText(bx + 6.f, y_ + 5.f, c.text, Metrics::kFont, c.disabled ? theme_.textDim : theme_.text, cw - 10.f);
    }
    dragOutline(c.key, bx, y_, w - (bx - x), Metrics::kRowH);
}

void InspectorPanel::vecRow(const char* text, float* v, int decimals, im::Range range, int lockMask) {
    label(y_, text);
    tipRow(text);   // dica da linha
    const float cell = (ctrlW_ - 2.f * Metrics::kGap) / 3.f;
    static const char axes[3] = {'X', 'Y', 'Z'};
    for (int i = 0; i < 3; ++i) {
        numberCell(ctrlX_ + static_cast<float>(i) * (cell + Metrics::kGap), cell, axes[i], &v[i], decimals, range, {}, (lockMask >> i) & 1);
    }
    nextRow();
}

void InspectorPanel::timeRow(const char* text, float* hours, float maxHours) {
    label(y_, text);
    tipRow(text);   // dica da linha
    Control& c = add(Kind::Text, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
    c.text = im::TimeText(*hours);
    c.setText = [hours, maxHours](const std::string& s) {
        float out = 0.f;
        if (im::ParseTime(s, maxHours, out)) *hours = out;
    };
    if (!editing(c.key)) {
        const bool hot = hoverLocal_.x >= ctrlX_ && hoverLocal_.x < ctrlX_ + ctrlW_ && hoverLocal_.y >= y_ && hoverLocal_.y < y_ + Metrics::kRowH;
        drawFieldBox(ctrlX_, y_, ctrlW_, Metrics::kRowH, false, hot);
        canvas_.addText(ctrlX_ + 6.f, y_ + 5.f, c.text, Metrics::kFont, theme_.text, ctrlW_ - 10.f);
    }
    nextRow();
}

void InspectorPanel::numberRow(const char* text, float* target, int decimals, im::Range range, std::function<void()> changed) {
    label(y_, text);
    tipRow(text);   // dica da linha
    numberCell(ctrlX_, ctrlW_, 0, target, decimals, range, std::move(changed));
    nextRow();
}

void InspectorPanel::check(const char* text, bool value, std::function<void(bool)> set, bool enabled) {
    tipRow(text);   // dica da linha
    Control& c = add(Kind::Check, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
    c.disabled = disabled_ || !enabled;
    c.checked = value;
    c.setB = std::move(set);
    canvas_.addText(ctrlX_ + Metrics::kCheckBox + Metrics::kCheckGap, y_ + 5.f, text, Metrics::kFont, theme_.text,
                    ctrlW_ - Metrics::kCheckBox - Metrics::kCheckGap);
    nextRow();
}

void InspectorPanel::lockRow(const char* text, std::uint8_t* locks, std::uint8_t shown) {
    label(y_, text);
    tipRow(text);   // dica da linha
    const float step = ctrlW_ / 3.f;
    float x = ctrlX_;
    for (int i = 0; i < 6; ++i) {
        const auto bit = static_cast<std::uint8_t>(1u << i);
        if (!(shown & bit)) continue;
        const char axis = static_cast<char>('X' + i % 3);
        Control& c = add(Kind::Check, rect(x, y_, step, Metrics::kRowH), nextKey());
        c.disabled = disabled_;
        c.checked = (*locks & bit) != 0;
        c.setB = [locks, bit](bool on) { *locks = static_cast<std::uint8_t>(on ? *locks | bit : *locks & ~bit); };
        canvas_.addText(x + Metrics::kCheckBox + Metrics::kCheckGap, y_ + 5.f, std::string(1, axis), Metrics::kFont, axisColor(axis),
                        step - Metrics::kCheckBox - Metrics::kCheckGap);
        x += step;
    }
    nextRow();
}

void InspectorPanel::drop(const char* text, std::vector<std::string> options, std::size_t index, std::function<void(std::size_t)> set, bool enabled) {
    label(y_, text);
    tipRow(text);   // dica da linha
    Control& c = add(Kind::Drop, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
    c.disabled = disabled_ || !enabled;
    c.options = std::move(options);
    c.index = index;
    c.setIndex = std::move(set);
    // Com a lista aberta e busca digitada, o botao mostra a busca ("> texto"); senao, o valor escolhido.
    auto it = drops_.find(c.key);
    if (it != drops_.end() && it->second.control.open && !it->second.searchQuery.empty()) {
        canvas_.addText(ctrlX_ + 8.f, y_ + 5.f, "> " + it->second.searchQuery, Metrics::kFont, theme_.text, ctrlW_ - 24.f);
    } else if (index < c.options.size()) {   // texto do valor escolhido: entra no canvas do quadro (antes do desenho)
        canvas_.addText(ctrlX_ + 8.f, y_ + 5.f, c.options[index], Metrics::kFont, theme_.text, ctrlW_ - 24.f);
    }
    nextRow();
}

void InspectorPanel::swatch(const char* text, float* rgb, bool enabled, float* alpha) {
    label(y_, text);
    tipRow(text);   // dica da linha
    Control& c = add(Kind::Swatch, rect(ctrlX_, y_, Metrics::kSwatchW, Metrics::kRowH), nextKey());
    c.disabled = disabled_ || !enabled;
    c.rgb = rgb;
    c.onClick = [this, rgb, alpha, key = c.key] { openPicker(key, rgb, alpha); };
    canvas_.addSolid(ctrlX_, y_, Metrics::kSwatchW, Metrics::kRowH, swatchBorder_, Metrics::kZFill);
    canvas_.addSolid(ctrlX_ + 1.f, y_ + 1.f, Metrics::kSwatchW - 2.f, Metrics::kRowH - 2.f, sui::Srgb(rgb[0], rgb[1], rgb[2]), Metrics::kZFill + 0.01f);
    canvas_.addText(ctrlX_ + Metrics::kSwatchW + 6.f, y_ + 5.f, im::HexText(rgb), Metrics::kSmallFont + 1.f, theme_.textDim, 80.f);
    nextRow();
}

void InspectorPanel::textRowVal(const char* text, const char* cur, std::function<void(const std::string&)> set, bool enabled) {
    label(y_, text);
    tipRow(text);   // dica da linha
    Control& c = add(Kind::Text, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
    c.disabled = disabled_ || !enabled;
    c.text = cur ? cur : "";
    c.setText = std::move(set);
    if (!editing(c.key)) {
        canvas_.addSolid(ctrlX_, y_, ctrlW_, Metrics::kRowH, c.disabled ? fieldDisabled_ : fieldColor_, Metrics::kZField);
        canvas_.addText(ctrlX_ + 6.f, y_ + 5.f, c.text, Metrics::kFont, c.disabled ? theme_.textDim : theme_.text, ctrlW_ - 10.f);
    }
    nextRow();
}

void InspectorPanel::button(float x, const char* text, std::function<void()> onClick, float w, std::optional<tool_icons::Icon> icon) {
    tipAt(rect(x, y_, w, Metrics::kRowH), text);   // dica do botao
    Control& c = add(Kind::Button, rect(x, y_, w, Metrics::kRowH), nextKey());
    c.onClick = std::move(onClick);
    button_canvas::content(canvas_, {x, y_, w, Metrics::kRowH}, text, theme_.text, {.font = Metrics::kFont, .icon = icon});   // rotulo: canvas do quadro
}

void InspectorPanel::buttonRow(float x, const std::vector<RowButton>& items) {
    namespace Wd = ToolEngine::SpriteUi::Widgets;
    Wd::ButtonRowMetrics m;
    m.height = Metrics::kRowH;
    m.fontSize = Metrics::kFont;
    m.lineGap = Metrics::kGap;
    m.iconSize = 14.f;
    m.wrap = true;
    std::vector<Wd::ButtonSpec> specs(items.size());
    for (std::size_t i = 0; i < items.size(); ++i) {
        specs[i].label = items[i].text;
        if (items[i].icon) specs[i].icon = static_cast<int>(*items[i].icon);
    }
    const auto measure = [this](std::string_view t, float size) { return canvas_.layout(std::string(t), size).size.x; };
    const float top = y_;
    const auto places = Wd::LayoutButtonRow({{x, top}, {width_ - Metrics::kPad - x, Metrics::kRowH}}, specs, m, measure);
    for (std::size_t i = 0; i < places.size(); ++i) {
        y_ = places[i].box.position.y;
        if (items[i].tipKey) tipKey_ = items[i].tipKey;
        button(places[i].box.position.x, items[i].text, items[i].onClick, places[i].box.size.x, items[i].icon);
    }
    if (!items.empty()) nextRow();
}

void InspectorPanel::groupTitle(const char* text) {
    canvas_.addText(innerX_, y_ + 2.f, text, Metrics::kFont, headingColor_, width_ - innerX_ - Metrics::kPad);
    const float w = canvas_.layout(text, Metrics::kFont).size.x + 8.f, end = width_ - Metrics::kPad;
    if (innerX_ + w < end) canvas_.addLine(innerX_ + w, y_ + 9.f, end, y_ + 9.f, 1.f, theme_.divider);
    y_ += Metrics::kRowH;
}

void InspectorPanel::assetRowStr(const char* text, editor::AssetKind kind, const char* cur, std::function<void(const std::string&)> set) {
    std::vector<std::string> options{T("(none)")};
    std::size_t selected = 0;
    for (const std::string& rel : hooks_.assets(kind)) {
        if (rel == cur) selected = options.size();
        options.push_back(rel);
    }
    if (cur[0] && selected == 0) {
        options.push_back(cur);
        selected = options.size() - 1;
    }
    const std::vector<std::string> list = options;
    const auto choose = [this, kind, set = std::move(set)](const std::string& chosen) {
        set(chosen);
        if (hooks_.assetChosen) hooks_.assetChosen(kind, chosen);
    };
    dropZone(rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), editor::assetDragType(kind), choose);   // arquivo solto da janela Assets
    drop(text, std::move(options), selected, [choose, list](std::size_t i) { choose(i == 0 || i >= list.size() ? std::string() : list[i]); });
}

void InspectorPanel::assetRow(const char* text, editor::AssetKind kind, char* buf, std::size_t cap) {
    assetRowStr(text, kind, buf, [buf, cap](const std::string& s) { std::snprintf(buf, cap, "%s", s.c_str()); });
}

SU::Vec4 InspectorPanel::axisColor(char axis) const {
    if (axis == 'X') return sui::Srgb(0.95f, 0.38f, 0.38f);
    if (axis == 'Y') return sui::Srgb(0.50f, 0.85f, 0.45f);
    return sui::Srgb(0.42f, 0.62f, 1.f);
}

void InspectorPanel::dragOutline(std::uint32_t key, float x, float y, float w, float h) {
    if (!drag_.Dragging() || drag_.Key() != key) return;
    const SU::Vec4 white = sui::Srgb(1.f, 1.f, 1.f, 1.f);
    const float z = Metrics::kZField + 0.01f, t = 1.5f;
    canvas_.addSolid(x, y, w, t, white, z);
    canvas_.addSolid(x, y + h - t, w, t, white, z);
    canvas_.addSolid(x, y, t, h, white, z);
    canvas_.addSolid(x + w - t, y, t, h, white, z);
}

std::vector<std::string> InspectorPanel::tr(std::initializer_list<const char*> keys) {
    std::vector<std::string> out;
    for (const char* k : keys) out.emplace_back(T(k));
    return out;
}

}  // namespace editor::inspector_panel
