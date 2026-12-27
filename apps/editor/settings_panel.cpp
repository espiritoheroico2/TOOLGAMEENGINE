// Configuracoes: construcao, eventos (entrada), desenho, layout das secoes fixas e sincronizacao dos elementos.
#include "settings_panel.hpp"
#include "elm_theme.hpp"
#include "ui_anim_color.hpp"

namespace editor::settings_panel {

SettingsPanel::SettingsPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl)
    : strip_{text}, canvas_{text}, overlay_{text}, sdl_{sdl}, chrome_{text, sdl} {
    overlay_.setTextZ(Metrics::kPopupTextZ);
    for (FormSlot& s : fixed_) s.kind = settings_form::RowKind::Slider;
    fixed_[kFixedButtonRadius].field = sc::Field::ButtonRadius;
    fixed_[kFixedWindowRadius].field = sc::Field::WindowRadius;
    fixed_[kFixedTextScale].field = sc::Field::TextScale;
    colorPopup_.onChange([this](const float rgb[3]) {
        if (colorPopup_.key() == kFormColorKey) formColorPicked();
        else customPicked(rgb);
    });
}

bool SettingsPanel::overlayOpen() const {
    if (colorPopup_.isOpen() || graphicsDropdownOpen()) return true;
    for (const auto& pool : formPool_)
        for (const auto& s : pool)
            if (s->kind == settings_form::RowKind::Dropdown && s->dropdown.control.open) return true;
    return false;
}

sui::Box SettingsPanel::popupBox() const {
    if (!visible_) return {};
    if (colorPopup_.isOpen()) {
        const SU::Rect& b = colorPopup_.box();
        return {rect_.x + b.position.x, rect_.y + b.position.y, b.size.x, b.size.y};
    }
    for (const Elm::Dropdown* dd : allDropdowns()) {
        if (dd->control.open) {
            const SU::Rect b = dd->Popup();
            return {rect_.x + b.position.x, rect_.y + b.position.y, b.size.x, b.size.y};
        }
    }
    for (const auto& pool : formPool_)
        for (const auto& s : pool)
            if (s->kind == settings_form::RowKind::Dropdown && s->dropdown.control.open) {
                const SU::Rect b = s->dropdown.Popup();
                return {rect_.x + b.position.x, rect_.y + b.position.y, b.size.x, b.size.y};
            }
    return {};
}

bool SettingsPanel::pointInOpenPopup(float x, float y) const {
    if (!visible_) return false;
    const SU::Vec2 p{x - rect_.x, y - rect_.y};
    if (colorPopup_.isOpen() && (colorPopup_.contains(p) || colorPopup_.dragging())) return true;
    for (const Elm::Dropdown* dd : allDropdowns()) {
        if (dd->control.open && contains(dd->Popup(), p)) return true;
    }
    for (const auto& pool : formPool_)
        for (const auto& s : pool)
            if (s->kind == settings_form::RowKind::Dropdown && s->dropdown.control.open && contains(s->dropdown.Popup(), p))
                return true;
    return false;
}

bool SettingsPanel::handleEvent(const SDL_Event& e) {
    // Popup que fez flip para cima sobre a barra de titulo tem prioridade sobre a moldura.
    if (!(visible_ && overlayOpen()) && chrome_.handleEvent(e)) return true;
    if (!visible_) return false;
    switch (e.type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (e.button.button != SDL_BUTTON_LEFT) return inside(e.button.x, e.button.y);
            window_ = SDL_GetWindowFromID(e.button.windowID);   // janela do clique: liga e desliga o texto do SDL
            if (!pointer(Elm::PointerPhase::Down, e.button.x, e.button.y)) return false;
            capture_.down();   // so um clique dentro do painel abre a captura
            return true;
        case SDL_EVENT_TEXT_INPUT:
            if (colorPopup_.editingHex()) return colorPopup_.text(e.text.text, window_);
            if (Elm::Dropdown* dd = openDropdown()) {   // combo aberto: digitar filtra a lista (busca)
                if (e.text.text) dd->TypeSearch(e.text.text);
                return true;
            }
            if (FormSlot* s = focusedSlot()) {
                if (e.text.text) s->edit.InsertText(e.text.text);
                return true;
            }
            return false;
        case SDL_EVENT_KEY_DOWN:
            if (colorPopup_.editingHex()) return colorPopup_.keyDown(e.key.key, static_cast<SDL_Keymod>(e.key.mod), window_);
            if (dropdownKey(e.key.key)) return true;
            return textKey(e.key.key);
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (sbar_.pointerUp()) {   // soltou o polegar da barra de rolagem
                (void)capture_.up();
                return true;
            }
            if (e.button.button != SDL_BUTTON_LEFT) return inside(e.button.x, e.button.y);
            // Up dentro do painel segue o caminho normal (cabecalhos, paletas, controles) mesmo com a captura aberta:
            // a captura so muda o caso de soltar fora. Soltar fora solta os controles sem disparar cliques.
            {
                const bool onPopup = pointInOpenPopup(e.button.x, e.button.y);
                const bool hadCapture = capture_.up();
                if (hadCapture && !inside(e.button.x, e.button.y) && !onPopup) {
                    releasePointer(e.button.x, e.button.y);
                    return true;
                }
                // Up sem Down anterior dentro do painel (soltura duplicada ou sintetica da guarda do botao) nao e
                // clique: sem isto o cabecalho de secao abria e fechava na mesma soltura ("o + nao expande").
                if (!hadCapture) return inside(e.button.x, e.button.y) || onPopup;
            }
            return pointer(Elm::PointerPhase::Up, e.button.x, e.button.y);
        case SDL_EVENT_MOUSE_MOTION:
            if (sbar_.dragging()) {
                if ((e.motion.state & SDL_BUTTON_LMASK) == 0) {   // soltura perdida: encerra o arraste
                    (void)sbar_.pointerUp();
                    capture_.reset();
                    return true;
                }
                return dragScrollbar(e.motion.x, e.motion.y);
            }
            (void)sbar_.pointerMove(e.motion.x - rect_.x, e.motion.y - rect_.y, scroll_.scrollOffset.y);   // so hover
            // Sem o botao esquerdo, nao existe arrasto: se a captura estava aberta, solta os controles.
            if (capture_.move((e.motion.state & SDL_BUTTON_LMASK) != 0)) {
                releasePointer(e.motion.x, e.motion.y);
                return true;
            }
            return pointer(Elm::PointerPhase::Move, e.motion.x, e.motion.y);
        case SDL_EVENT_MOUSE_WHEEL:
            return wheel(e.wheel.mouse_x, e.wheel.mouse_y, e.wheel.y);
        default:
            return false;
    }
}

bool SettingsPanel::draw(SDL_Renderer* renderer, sui::Box rect, bool visible, const Values& v, sc::Requests& out) {
    rect_ = rect;
    visible_ = visible;
    if (!visible) { tips_.clear(); closeAllDropdowns(); return true; }
    out.insert(out.end(), pending_.begin(), pending_.end());
    pending_.clear();
    strip_.clear();
    canvas_.clear();
    overlay_.clear();
    steps_.clear();
    if (v.tab != revealedTab_ && sm::IsTabVisible(v.tab, v.exportPlatform)) {   // abrir uma secao pela janela de Configuracoes a deixa aberta
        revealedTab_ = v.tab;
        open_[static_cast<std::size_t>(v.tab)] = true;
    }
    refreshColors();
    strip_.setFontScale(editor::ui_style::textScale());
    canvas_.setFontScale(editor::ui_style::textScale());
    overlay_.setFontScale(editor::ui_style::textScale());
    strip_.setTextDy(Metrics::kTextDy);
    canvas_.setTextDy(Metrics::kTextDy);
    overlay_.setTextDy(Metrics::kTextDy);
    dropdownStyle_.cornerRadius = Metrics::kRowH * 0.5f;   // campos de selecao sao redondos (pilula), como o resto da UI
    // Mede o conteudo, prende o deslocamento ao tamanho real e refaz o layout uma vez com ele.
    layoutSections(v);
    syncScroll();
    canvas_.clear();
    layoutSections(v);
    labelsChanged_ = labels_.endFrame();   // rotulo novo mais largo: o quadro seguinte usa a largura nova
    syncElements(v);
    layoutDropdowns();
    // Textos dos controles so existem com a secao aberta: recolhida, os rotulos antigos sobrariam por cima.
    if (open_[kGraphicsTab]) {
        dropdownTexts(true);
        radioTexts();
    }
    if (open_[kQualityTab]) dropdownTexts(false);
    drawScrollbar();

    const std::vector<SR::ClipRectGPU> clips{
        {rect_.x, rect_.y, rect_.x + rect_.w, rect_.y + rect_.h},
        {rect_.x, rect_.y + Metrics::kStripH, rect_.x + rect_.w, rect_.y + rect_.h},
        {rect_.x, rect_.y, rect_.x + rect_.w, rect_.y + Metrics::kStripH}};
    const SU::UIHandle owner = sui::handleFor(0);
    std::vector<SR::UIRenderItem> items;
    std::uint64_t paint = 1;
    const float bottom = rect_.y + rect_.h;
    sui::Canvas::appendBody(items, rect_.x, rect_.y, rect_.w, rect_.h, panelColor_, 0.f, owner, kContentClip, paint);
    canvas_.appendItems(items, rect_.x, rect_.y, 0.f, rect_.y + Metrics::kStripH, bottom, owner, kContentClip, paint);
    if (open_[kGraphicsTab]) appendControls(items, paint, true);
    if (open_[kQualityTab]) appendControls(items, paint, false);
    if (open_[kAppearanceTab]) appendAppearance(items, paint);
    appendForm(items, paint);

    packet_ = extractor_.Build(++frameId_, items, nullptr, clips);
    if (!SR::IsFramePacketValid(packet_)) return true;
    return sdl_.draw(renderer, packet_);
}

bool SettingsPanel::drawPopups(SDL_Renderer* renderer) {
    if (!visible_ || !overlayOpen()) return true;
    const std::vector<SR::ClipRectGPU> clips{{0.f, 0.f, 8192.f, 8192.f}};
    const SU::UIHandle owner = sui::handleFor(0);
    std::vector<SR::UIRenderItem> items;
    std::uint64_t paint = 1;
    if (colorPopup_.isOpen()) {
        colorPopup_.setLook(colorLook());
        colorPopup_.append(items, paint, owner, SU::Vec2{rect_.x, rect_.y}, 0u, SU::Rect{{0.f, 0.f}, {8192.f, 8192.f}});
    }
    overlay_.appendItems(items, rect_.x, rect_.y, 0.f, -1e6f, 1e6f, owner, 0u, paint);
    appendPopups(items, paint, 0u);
    packet_ = extractor_.Build(++frameId_, items, nullptr, clips);
    if (!SR::IsFramePacketValid(packet_)) return true;
    return sdl_.draw(renderer, packet_);
}

void SettingsPanel::layoutStrip() {
    tabs_.border = rectOf(Metrics::kStripArrowW, 0.f, stripViewportWidth(), Metrics::kStripH);
    strip_.addSolid(0.f, 0.f, rect_.w, Metrics::kStripH, panelColor_, 0.1f);
    for (std::size_t i = 0; i < tabs_.control.labels.size(); ++i) {
        const SU::Rect r = Elm::TabRect(tabs_, i);
        const float labelW = strip_.layout(tabs_.control.labels[i], Metrics::kFont).size.x;
        strip_.addText(r.position.x + (r.size.x - labelW) * 0.5f, r.position.y + 7.f, tabs_.control.labels[i], Metrics::kFont,
                       theme_.text, r.size.x);
    }
    const bool canScrollLeft = tabs_.scrollX > 0.f;
    const bool canScrollRight = tabs_.scrollX < stripMaxScroll();
    strip_.addSolid(0.f, 0.f, Metrics::kStripArrowW, Metrics::kStripH, btnColor_, 0.3f);
    strip_.addSolid(rect_.w - Metrics::kStripArrowW, 0.f, Metrics::kStripArrowW, Metrics::kStripH, btnColor_, 0.3f);
    strip_.addText(8.f, 7.f, "<", Metrics::kFont, canScrollLeft ? theme_.text : theme_.textDim, 10.f);
    strip_.addText(rect_.w - Metrics::kStripArrowW + 8.f, 7.f, ">", Metrics::kFont,
                   canScrollRight ? theme_.text : theme_.textDim, 10.f);
}

float SettingsPanel::stripContentWidth() const {
    const float n = static_cast<float>(tabs_.control.labels.size());
    const float tabsW = n > 0.f ? n * tabs_.tabWidth + (n - 1.f) * tabs_.tabGap : 0.f;
    return 2.f * tabs_.stripPadding + tabsW;
}

void SettingsPanel::clampStrip() {
    const float maxX = stripMaxScroll();
    tabs_.scrollX = std::clamp(tabs_.scrollX, 0.f, maxX);
}

void SettingsPanel::revealActiveTab() {
    const std::size_t i = tabs_.control.activeIndex;
    if (i == npos) return;
    const float stride = tabs_.tabWidth + tabs_.tabGap;
    const float left = tabs_.stripPadding + static_cast<float>(i) * stride;
    const float right = left + tabs_.tabWidth;
    if (left - tabs_.scrollX < tabs_.stripPadding) {
        tabs_.scrollX = left - tabs_.stripPadding;
    } else if (right - tabs_.scrollX > stripViewportWidth() - tabs_.stripPadding) {
        tabs_.scrollX = right - stripViewportWidth() + tabs_.stripPadding;
    }
    clampStrip();
}

void SettingsPanel::syncScroll() {
    const float viewH = rect_.h - Metrics::kStripH;
    scroll_.viewportSize = {rect_.w, viewH};
    scroll_.contentSize = {rect_.w, contentH_};
    scroll_.ClampScroll();
    sbar_.layout({rect_.w - ui_scrollbar::kWidth, Metrics::kStripH, ui_scrollbar::kWidth, viewH}, contentH_, viewH);
}

void SettingsPanel::drawScrollbar() {
    for (const ui_scrollbar::Quad& q : sbar_.quads(palette::active(), scroll_.scrollOffset.y)) {
        if (q.rect.w > 0.f && q.rect.h > 0.f) canvas_.addSolid(q.rect.x, q.rect.y, q.rect.w, q.rect.h, sui::PaletteColor(q.color), 0.25f);
    }
}

void SettingsPanel::layoutSections(const Values& v) {
    palette_ = v.palette;
    // Q-209: rotulo medido primeiro; slider e campos param de crescer (form_row.hpp).
    const editor::form_row::Split sp = editor::form_row::split(rect_.w - 2.f * Metrics::kPad, labels_.widest(), 10.f, Metrics::kLabelMin, Metrics::kControlMax);
    labelW_ = sp.labelW;
    controlW_ = sp.controlW;
    const float contentTop = Metrics::kStripH + Metrics::kPad;
    const float top = contentTop - scroll_.scrollOffset.y;
    const float headerW = rect_.w - 2.f * Metrics::kPad;
    for (auto& row : paletteRows_) row = sui::Box{};   // linhas de tema so existem com a secao aberta
    for (auto& row : themeRows_) row = sui::Box{};
    baseBtns_.fill(sui::Box{});
    colorGroups_.clear();   // refeitos por layoutForm a cada passada
    tokenPrev_ = tokenNext_ = sui::Box{};
    appearanceOpen_ = false;
    tips_.clear();   // as dicas sao refeitas a cada passada do layout
    float y = top;
    for (std::size_t i = 0; i < sm::kTabCount; ++i) {
        if (!sm::IsTabVisible(static_cast<int>(i), v.exportPlatform)) {
            headers_[i] = sui::Box{};
            continue;
        }
        headers_[i] = sui::Box{Metrics::kPad, y, headerW, Metrics::kHeaderH};
        drawHeader(i, y, headerW);
        y += Metrics::kHeaderH + Metrics::kGap;
        if (!open_[i]) continue;
        if (i == kAppearanceTab) {
            // Formulario de presets de configuracao PRIMEIRO (topo da janela), depois temas e estilo.
            y = layoutForm(i, v.form[i], y);
            y = layoutAppearance(v, y);
            y += 2.f * Metrics::kGap;
            continue;
        }
        if (i == static_cast<std::size_t>(kGraphicsTab)) {
            y = layoutGraphicsBody(v, y);   // inclui as linhas do bloco FSR (v.form), logo abaixo da API
            y += 2.f * Metrics::kGap;
            continue;
        }
        if (i == static_cast<std::size_t>(kQualityTab)) {
            y = layoutQualityBody(v, y);   // controles fixos primeiro; depois as linhas (pos-processamento, malhas)
        } else if (v.form[i].empty()) {
            canvas_.addText(Metrics::kPad, y, std::string(T("Not available in this version yet")), Metrics::kFont,
                            theme_.textDim, headerW);
            y += Metrics::kTextH;
        }
        y = layoutForm(i, v.form[i], y);   // linhas genericas da secao, depois do conteudo fixo
        y += 2.f * Metrics::kGap;
    }
    contentH_ = (y - top) + 2.f * Metrics::kPad;
}

void SettingsPanel::drawHeader(std::size_t i, float y, float w) {
    const bool hotNow = headers_[i].contains(hover_.x, hover_.y);
    const float k = editor::uianim::level(editor::uianim::key(editor::uianim::kSetHeader, i), hotNow);   // hover suave (OKLab)
    const bool hot = k > 0.5f;   // o sinal +/- troca no meio da transicao; os fundos acompanham k
    const float r = editor::ui_style::buttonRadius();
    canvas_.addSolid(Metrics::kPad - 1.f, y - 1.f, w + 2.f, Metrics::kHeaderH + 2.f, editor::uianim::mix(theme_.divider, theme_.accent, k), 0.18f, r + 1.f);
    canvas_.addSolid(Metrics::kPad, y, w, Metrics::kHeaderH, editor::uianim::mix(theme_.surface, theme_.accent, k), 0.2f, r);
    canvas_.addText(Metrics::kPad + 10.f, y + 7.f, std::string(T(sm::kTabNames[i])), Metrics::kTitleFont, theme_.text,
                    w - 56.f);
    // Botao redondo de 22 px com o sinal de recolher (-) ou expandir (+): visivel e facil de acertar.
    const float cx = Metrics::kPad + w - 17.f, cy = y + Metrics::kHeaderH * 0.5f;
    canvas_.addSolid(cx - 11.f, cy - 11.f, 22.f, 22.f, editor::uianim::mix(theme_.surface, theme_.text, k), 0.24f, 11.f);
    const SU::Vec4 sign = hot ? theme_.surface : theme_.text;
    canvas_.addSolid(cx - 6.f, cy - 1.5f, 12.f, 3.f, sign, 0.25f);                              // "-"
    if (!open_[i]) canvas_.addSolid(cx - 1.5f, cy - 6.f, 3.f, 12.f, sign, 0.25f);             // "+" quando fechada
}

float SettingsPanel::layoutGraphicsBody(const Values& v, float y) {
    text(Metrics::kPad, y, v.apiStatus, Metrics::kFont, textWidth());
    y += Metrics::kTextH + 6.f;
    y = layoutApis(v, y);
    y = layoutForm(static_cast<std::size_t>(kGraphicsTab), v.form[kGraphicsTab], y);   // bloco "Upscaling FSR"
    y = layoutQuality(v, y);
    return y;
}

float SettingsPanel::layoutAppearance(const Values& v, float y) {
    canvas_.addText(Metrics::kPad, y, std::string(T("Theme")), Metrics::kFont, theme_.textDim, textWidth());
    y += Metrics::kTextH + 6.f;
    const auto& presets = editor::palette::kPresets;
    for (std::size_t k = 0; k <= editor::palette::kCustomIndex; ++k) {   // as prontas e, por ultimo, Custom
        paletteRows_[k] = sui::Box{Metrics::kPad, y, textWidth(), Metrics::kRowH};
        const bool selected = static_cast<int>(k) == v.palette;
        canvas_.addSolid(paletteRows_[k].x, y, paletteRows_[k].w, Metrics::kRowH,
                         selected ? theme_.accent : theme_.surface, 0.2f, editor::ui_style::buttonRadius());
        const std::string name = k < editor::palette::kCount ? std::string(std::strcmp(presets[k].name, "Light") == 0 ? T("Light theme") : T(presets[k].name)) : std::string(T("Custom"));
        canvas_.addText(Metrics::kPad + 10.f, y + 5.f, name, Metrics::kFont, theme_.text, textWidth() - 20.f);
        tip(Metrics::kPad, y, textWidth(), Metrics::kRowH,
            k < editor::palette::kCount ? "Applies this color theme to the whole editor."
                                        : "Your own color theme. Edit the colors below.");
        y += Metrics::kRowH + Metrics::kGap;
    }
    y += Metrics::kGap;
    appearanceOpen_ = true;
    if (v.palette == static_cast<int>(editor::palette::kCustomIndex)) y = layoutCustom(v, y);
    if (!v.themeFiles.empty()) {   // arquivos de tema (assets/themes): clique aplica
        canvas_.addText(Metrics::kPad, y, std::string(T("User themes")), Metrics::kFont, theme_.textDim, textWidth());
        y += Metrics::kTextH + 6.f;
        themeRows_.assign(v.themeFiles.size(), sui::Box{});
        for (std::size_t k = 0; k < v.themeFiles.size(); ++k) {
            themeRows_[k] = sui::Box{Metrics::kPad, y, textWidth(), Metrics::kRowH};
            canvas_.addSolid(themeRows_[k].x, y, themeRows_[k].w, Metrics::kRowH, theme_.surface, 0.2f, editor::ui_style::buttonRadius());
            canvas_.addText(Metrics::kPad + 10.f, y + 5.f, v.themeFiles[k], Metrics::kFont, theme_.text, textWidth() - 20.f);
            tip(Metrics::kPad, y, textWidth(), Metrics::kRowH, "Applies this theme file from the themes folder.");
            y += Metrics::kRowH + Metrics::kGap;
        }
        y += Metrics::kGap;
    }
    y = styleRow(kFixedButtonRadius, v.buttonRadius, "Button corner radius", y, 0.f, sm::kButtonRadiusMax, 1.f, true,
                 std::to_string(static_cast<int>(v.buttonRadius + 0.5f)) + " px");
    y = styleRow(kFixedWindowRadius, v.windowRadius, "Window corner radius", y, 0.f, sm::kWindowRadiusMax, 1.f, true,
                 std::to_string(static_cast<int>(v.windowRadius + 0.5f)) + " px");
    y = styleRow(kFixedTextScale, v.textScale, "Interface text size", y, sm::kTextScaleMin, sm::kTextScaleMax, 0.05f, false,
                 std::to_string(static_cast<int>(v.textScale * 100.f + 0.5f)) + "%", editor::free_values::kTextScaleTypedMin,
                 editor::free_values::kTextScaleTypedMax);
    return y;
}

float SettingsPanel::layoutCustom(const Values& v, float y) {
    canvas_.addText(Metrics::kPad, y, std::string(T("Base colors")), Metrics::kFont, theme_.textDim, textWidth());
    y += Metrics::kTextH + 6.f;
    const float bw = textWidth() / static_cast<float>(editor::palette::kBaseCount);
    for (std::size_t b = 0; b < editor::palette::kBaseCount; ++b) {
        baseBtns_[b] = sui::Box{Metrics::kPad + bw * static_cast<float>(b), y, bw - 4.f, Metrics::kRowH};
        const bool sel = colorSlot_ == static_cast<int>(b);
        canvas_.addSolid(baseBtns_[b].x, y, baseBtns_[b].w, Metrics::kRowH, sel ? theme_.accent : theme_.surface, 0.2f,
                         editor::ui_style::buttonRadius());
        canvas_.addText(baseBtns_[b].x + 4.f, y + 5.f, std::string(T(editor::palette::kBaseNames[b])), Metrics::kSmallFont,
                        theme_.text, bw - 12.f);
        tip(baseBtns_[b].x, y, baseBtns_[b].w, Metrics::kRowH, "Selects this base color of the custom theme to edit.");
    }
    y += Metrics::kRowH + Metrics::kGap;
    canvas_.addText(Metrics::kPad, y, std::string(T("Advanced colors")), Metrics::kFont, theme_.textDim, textWidth());
    y += Metrics::kTextH + 6.f;
    tokenPrev_ = sui::Box{Metrics::kPad, y, Metrics::kRowH, Metrics::kRowH};
    tokenNext_ = sui::Box{Metrics::kPad + textWidth() - Metrics::kRowH, y, Metrics::kRowH, Metrics::kRowH};
    canvas_.addSolid(tokenPrev_.x, y, tokenPrev_.w, tokenPrev_.h, theme_.surface, 0.2f, editor::ui_style::buttonRadius());
    canvas_.addSolid(tokenNext_.x, y, tokenNext_.w, tokenNext_.h, theme_.surface, 0.2f, editor::ui_style::buttonRadius());
    canvas_.addText(tokenPrev_.x + 9.f, y + 5.f, std::string("<"), Metrics::kFont, theme_.text, 20.f);
    canvas_.addText(tokenNext_.x + 9.f, y + 5.f, std::string(">"), Metrics::kFont, theme_.text, 20.f);
    canvas_.addText(tokenPrev_.x + Metrics::kRowH + 6.f, y + 5.f,
                    std::string(T(editor::palette::kTokenNames[colorSlot_ >= 5 ? colorSlot_ - 5 : 0])), Metrics::kFont,
                    theme_.text, textWidth() - 2.f * Metrics::kRowH - 12.f);
    tip(Metrics::kPad, y, textWidth(), Metrics::kRowH, "Use the arrows to choose which detailed color of the custom theme to edit.");
    y += Metrics::kRowH + Metrics::kGap;
    // Cor da paleta escolhida: a amostra abre o seletor (o mesmo popup do Inspector). Sem o seletor aberto, a linha
    // mostra o valor do modelo; com ele aberto, mostra a cor que esta sendo editada.
    const int slot = std::clamp(colorSlot_, 0, 12);
    for (std::size_t ch = 0; ch < 3; ++ch) customModel_[ch] = v.customColor[static_cast<std::size_t>(slot) * 3 + ch];
    const float* shown = colorPopup_.isOpen() ? customRgb_ : customModel_;
    customSwatch_ = SU::Rect{{Metrics::kPad, y}, {textWidth(), Metrics::kRowH}};
    canvas_.addSolid(customSwatch_.position.x, y, customSwatch_.size.x, customSwatch_.size.y, btnColor_, 0.2f,
                     editor::ui_style::buttonRadius());
    canvas_.addSolid(customSwatch_.position.x + 6.f, y + 6.f, 26.f, customSwatch_.size.y - 12.f,
                     SU::Vec4{shown[0], shown[1], shown[2], 1.f}, 0.24f);
    canvas_.addText(customSwatch_.position.x + 40.f, y + 5.f, std::string(T("Color")) + "   " + im::HexText(shown), Metrics::kFont,
                    theme_.text, customSwatch_.size.x - 46.f);
    tip(Metrics::kPad, y, textWidth(), Metrics::kRowH, "Click to open the color picker for the selected color.");
    y += Metrics::kRowH + Metrics::kGap;
    return y + Metrics::kGap;
}

void SettingsPanel::drawValueBox(const std::string& shown, float y) {
    const float vx = Metrics::kPad + labelW_ + controlW_ - Metrics::kValueW + 4.f;
    const float vw = Metrics::kValueW - 4.f;
    const SU::Rect box = rectOf(vx, y, vw, Metrics::kRowH);
    canvas_.addSolid(box.position.x, box.position.y, box.size.x, box.size.y, btnColor_, 0.2f,
                     editor::ui_style::buttonRadius());
    canvas_.addText(box.position.x + 6.f, y + 5.f, shown, Metrics::kFont, theme_.textDim, vw - 8.f);
}

float SettingsPanel::styleRow(std::size_t k, float value, const char* label, float y, float lo, float hi, float step, bool integer,
               const std::string& shown, float typedLo, float typedHi) {
    FormSlot& s = fixed_[k];
    rowLabel(y + 5.f, std::string(T(label)), theme_.text, 8.f);
    s.slider.range = Elm::SliderRange{lo, hi, step, integer};
    s.slider.SetValue(value);
    s.slider.border = rectOf(Metrics::kPad + labelW_, y, controlW_ - Metrics::kValueW, Metrics::kRowH);
    s.lo = lo;
    s.hi = hi;
    s.step = step;
    s.isInt = integer;
    s.typedLo = typedLo;   // numero digitado: faixa propria (maior que a do slider) quando typedHi > typedLo
    s.typedHi = typedHi;
    s.modelValue = value;
    layoutValueBox(s, kFixedSection, k, y, shown);
    // Dica do slider fixo: texto do raio dos botoes, das janelas ou da escala do texto.
    tip(Metrics::kPad, y, textWidth(), Metrics::kRowH,
        k == kFixedButtonRadius   ? "How rounded the corners of buttons and fields are."
        : k == kFixedWindowRadius ? "How rounded the corners of windows are."
                                  : "Scales all the text of the editor interface.");
    return y + Metrics::kRowH + Metrics::kGap;
}

void SettingsPanel::layoutValueBox(FormSlot& s, std::size_t section, std::size_t k, float y, const std::string& shown) {
    const bool focused = isFocused(section, k);
    const float vx = Metrics::kPad + labelW_ + controlW_ - Metrics::kValueW + 4.f;
    const float vw = Metrics::kValueW - 4.f;
    const SU::Rect box = rectOf(vx, y, vw, Metrics::kRowH);
    s.box = box;
    s.shown = shown;
    const float r = std::max(3.f, editor::ui_style::buttonRadius());
    canvas_.addSolid(box.position.x - 1.f, box.position.y - 1.f, box.size.x + 2.f, box.size.y + 2.f,
                     focused ? theme_.accent : theme_.divider, 0.19f, r + 1.f);
    canvas_.addSolid(box.position.x, box.position.y, box.size.x, box.size.y, focused ? theme_.surface : btnColor_, 0.2f, r);
    if (!focused) {
        canvas_.addText(box.position.x + 6.f, y + 5.f, shown, Metrics::kFont, theme_.textDim, vw - 8.f);
        return;
    }
    const std::string& typed = s.edit.Text();
    canvas_.addText(box.position.x + 6.f, y + 5.f, typed, Metrics::kFont, theme_.text, vw - 8.f);
    const float cx = box.position.x + 6.f + canvas_.layout(typed.substr(0, s.edit.Caret()), Metrics::kFont).size.x;
    canvas_.addSolid(cx, y + 4.f, 1.5f, Metrics::kRowH - 8.f, theme_.text, 0.25f);
}

void SettingsPanel::appendAppearance(std::vector<SR::UIRenderItem>& items, std::uint64_t& paint) {
    constexpr float z = Metrics::kControlZ;
    append(items, paint, Elm::BuildSliderItems(fixed_[kFixedButtonRadius].slider, sliderStyle_, z, paint), kContentClip);
    append(items, paint, Elm::BuildSliderItems(fixed_[kFixedWindowRadius].slider, sliderStyle_, z, paint), kContentClip);
    append(items, paint, Elm::BuildSliderItems(fixed_[kFixedTextScale].slider, sliderStyle_, z, paint), kContentClip);
}

bool SettingsPanel::appearanceSliderPointer(Elm::PointerPhase phase, const SU::Vec2& p) {
    if (!appearanceOpen_) return false;
    const std::size_t sliders[] = {kFixedButtonRadius, kFixedWindowRadius, kFixedTextScale};
    for (std::size_t k : sliders) {
        if (sliderPointer(kFixedSection, k, fixed_[k], phase, p)) return true;
    }
    return false;
}

void SettingsPanel::refreshColors() {
    theme_ = sui::Theme{};
    panelColor_ = theme_.panel;
    headingColor_ = theme_.scroll;
    const editor::theme_colors::Colors t = editor::theme_colors::Active();
    btnColor_ = sui::PaletteColor(t.btn);
    // Estilos dos elementos pela paleta (elm_theme.hpp), os mesmos do Inspector; a pilula do dropdown continua daqui
    editor::elm_theme::apply(tabStyle_, t);
    editor::elm_theme::apply(radioStyle_, t);
    editor::elm_theme::apply(dropdownStyle_, t);
    editor::elm_theme::apply(sliderStyle_, t);
    editor::elm_theme::apply(checkStyle_, t);
    editor::elm_theme::apply(buttonStyle_, t);
    dropdownStyle_.cornerRadius = Metrics::kRowH * 0.5f;
}

float SettingsPanel::layoutApis(const Values& v, float y) {
    heading(y, T("Graphics API"));
    y += Metrics::kHeadingH;
    const float radioH = static_cast<float>(builtApis(v)) * Metrics::kRadioRowH;
    apis_.border = rectOf(Metrics::kPad + labelW_, y, controlW_, radioH);
    tip(Metrics::kPad, y, textWidth(), radioH, "Graphics API used to draw the editor and the game. Only the APIs built into this version appear.");
    return y + radioH + 6.f;
}

float SettingsPanel::layoutQuality(const Values& v, float y) {
    heading(y, T("Resolution"));
    y += Metrics::kHeadingH;
    controlRow(resolution_, y, T("Game resolution"), "Size of the image the game renders. 'Match window' follows the window size.");
    y += Metrics::kRowH + Metrics::kGap;
    if (v.screen.resMode == sm::kResolutionCustom) {
        stepper(y, T("Width"), sc::Field::CustomW, v.screen.customW, sm::kCustomWidthMin, sm::kCustomWidthMax);
        y += Metrics::kRowH + Metrics::kGap;
        stepper(y, T("Height"), sc::Field::CustomH, v.screen.customH, sm::kCustomHeightMin, sm::kCustomHeightMax);
        y += Metrics::kRowH + Metrics::kGap;
    }
    scale_.border = rectOf(Metrics::kPad + labelW_, y, controlW_ - Metrics::kValueW, Metrics::kRowH);
    // Com o FSR ligado o slider fica apagado e mostra a escala derivada do modo de qualidade (1 / fator).
    const bool scaleOff = v.scaleLocked || v.screen.resMode != 0;
    const SU::Vec4 scaleInk = scaleOff ? theme_.textDim : theme_.text;
    rowLabel(y + 6.f, std::string(v.scaleLocked ? T("Render scale (set by FSR)") : T("Render scale")), scaleInk, 6.f);
    tip(Metrics::kPad, y, textWidth(), Metrics::kRowH,
        v.scaleLocked ? "While FSR is on, the render scale comes from the FSR quality mode. Turn FSR off to use the slider."
                      : "Multiplies the render resolution. Lower is faster, higher is sharper.");
    scaleBox_ = rectOf(Metrics::kPad + labelW_ + controlW_ - Metrics::kValueW + 4.f, y, Metrics::kValueW - 4.f, Metrics::kRowH);
    drawValueBox(Elm::SliderValueText(scale_), y);
    y += Metrics::kRowH + Metrics::kGap;
    // Descricao longa: quebra em linhas (antes era cortada com "..."); a altura segue o texto.
    y += canvas_.addParagraph(Metrics::kPad, y, T("Below 1.0 renders fewer pixels (faster); above 1.0 renders more pixels (sharper, slower)."),
                              Metrics::kSmallFont, theme_.textDim, textWidth()) + Metrics::kGap;
    controlRow(upscale_, y, T("Upscaling (software)"), "Filter used to enlarge the image when it is drawn bigger than it was rendered.");
    y += Metrics::kRowH + Metrics::kGap;
    if (v.fixedSize) {
        char line[96];
        std::snprintf(line, sizeof line, T("Game renders at %d x %d."), v.fixedW, v.fixedH);
        text(Metrics::kPad, y, line, Metrics::kFont, textWidth());
        y += Metrics::kTextH + 6.f;
    }
    return y;
}

float SettingsPanel::layoutGpu(const Values& v, float y) {
    heading(y, T("Anti-aliasing and filtering"));
    y += Metrics::kHeadingH;
    controlRow(aa_, y, T("Anti-aliasing (FXAA GPU)"), "Smooths jagged edges on the GPU (Vulkan, D3D12, OpenGL).");
    y += Metrics::kRowH + Metrics::kGap;
    controlRow(textureFilter_, y, T("Texture filtering"), "Controls how 3D textures are smoothed when viewed at a distance or steep angles. Nearest keeps sharp pixels; Anisotropic 8x is recommended.");
    y += Metrics::kRowH + Metrics::kGap;
    checkRow(vsync_, y, T("VSync (sync to monitor refresh)"), "Locks presentation to the monitor refresh rate to prevent tearing. Turn off for lowest latency and highest FPS.", v.vsync);
    y += Metrics::kRowH + Metrics::kGap;
    controlRow(fps_, y, T("Frame rate limit"), "Caps maximum frames per second independently of VSync.");
    y += Metrics::kRowH + Metrics::kGap;
    checkRow(pixel_, y, T("Sharp pixels when enlarging (no smoothing)"), "Keeps hard pixel edges when the image is enlarged, good for pixel art.", v.pixelFilter);
    y += Metrics::kRowH + Metrics::kGap;
    // As sombras ficam em Shadows ("Enable shadows light prism"); os presets, mais abaixo (linhas genericas
    // de Quality); o ray tracing (sombras por raio, AO e reflexos) fica na categoria propria "Raytracing".
    y += 4.f;
    for (const std::string* line : {&v.adapter, &v.pixelsLine, &v.gpuErrorLine, &v.gpuStatsLine}) {
        text(Metrics::kPad, y, *line, Metrics::kFont, textWidth());
        y += Metrics::kTextH + 2.f;
    }
    y += canvas_.addParagraph(Metrics::kPad, y, T("Tip: lower render scale and shadow quality first when you need more FPS."),
                              Metrics::kSmallFont, theme_.textDim, textWidth());
    return y + Metrics::kGap;
}

void SettingsPanel::tip(float x, float y, float w, float h, const char* key) {
    if (!key || !*key) return;
    const float top = Metrics::kStripH, bottom = rect_.h;   // area de conteudo (local)
    const float y0 = std::max(y, top), y1 = std::min(y + h, bottom);
    if (y1 <= y0 || w <= 0.f) return;   // opcao rolada para fora da janela
    tips_.push_back({rect_.x + x, rect_.y + y0, w, y1 - y0, std::string(T(key))});
}

void SettingsPanel::controlRow(Elm::Dropdown& dd, float y, const char* label, const char* tipKey) {
    dd.border = rectOf(Metrics::kPad + labelW_, y, controlW_, Metrics::kRowH);
    rowLabel(y + 6.f, label, theme_.text, 6.f);
    tip(Metrics::kPad, y, textWidth(), Metrics::kRowH, tipKey);   // dica sobre a linha inteira
}

void SettingsPanel::drawToggle(float x, float rowY, bool on, bool enabled, bool hot) {
    constexpr float kW = 42.f, kH = 22.f, kKnob = 16.f;
    const float y = rowY + (Metrics::kRowH - kH) * 0.5f;
    // Chaves por posicao: o estado ligado comeca no alvo (nao anima ao abrir a aba); hover e liga/desliga animam.
    const auto pk = [&](std::uint32_t tag) { return editor::uianim::keyXY(tag, x, rowY); };
    const float hk = editor::uianim::level(pk(editor::uianim::kSetToggleHot), hot && enabled);
    const float ok = editor::uianim::level(pk(editor::uianim::kSetToggle), on, true);
    const SU::Vec4 rim = editor::uianim::mix(theme_.divider, theme_.accent, hk);
    const SU::Vec4 fill = !enabled ? theme_.surface : editor::uianim::mix(btnColor_, theme_.accent, ok);
    const SU::Vec4 knob = enabled ? theme_.text : theme_.textDim;
    canvas_.addSolid(x, y, kW, kH, rim, 0.22f, kH * 0.5f);                           // contorno do trilho
    canvas_.addSolid(x + 1.5f, y + 1.5f, kW - 3.f, kH - 3.f, fill, 0.23f, (kH - 3.f) * 0.5f);   // preenchimento
    const float kx = x + 3.f + (kW - kKnob - 6.f) * ok;                              // bolinha desliza: direita = ligado
    canvas_.addSolid(kx, y + (kH - kKnob) * 0.5f, kKnob, kKnob, knob, 0.25f, kKnob * 0.5f);
}

void SettingsPanel::checkRow(Elm::Checkbox& cb, float y, const char* label, const char* tipKey, bool on, bool enabled) {
    cb.border = rectOf(Metrics::kPad + labelW_, y, controlW_, Metrics::kRowH);
    rowLabel(y + 6.f, label, enabled ? theme_.text : theme_.textDim, 6.f);
    drawToggle(Metrics::kPad + labelW_, y, on, enabled, contains(cb.border, hover_));
    tip(Metrics::kPad, y, textWidth(), Metrics::kRowH, tipKey);
}

void SettingsPanel::stepper(float y, const char* label, sc::Field field, int value, int minValue, int maxValue) {
    const float x = Metrics::kPad + labelW_;
    const float plusX = x + controlW_ - Metrics::kStepW;
    const float minusX = plusX - Metrics::kStepW - Metrics::kGap;
    rowLabel(y + 6.f, label, theme_.text, 6.f);
    tip(Metrics::kPad, y, textWidth(), Metrics::kRowH,
        field == sc::Field::CustomW ? "Width of the game image in pixels (custom resolution)."
                                    : "Height of the game image in pixels (custom resolution).");
    text(x, y + 6.f, std::to_string(value), Metrics::kFont, minusX - x - Metrics::kGap);
    steps_.push_back({field, {minusX, y, Metrics::kStepW, Metrics::kRowH}, {plusX, y, Metrics::kStepW, Metrics::kRowH}, value,
                      minValue, maxValue});
    const Stepper& s = steps_.back();
    canvas_.addSolid(s.minus.x, s.minus.y, s.minus.w, s.minus.h, btnColor_, 0.2f, editor::ui_style::buttonRadius());
    canvas_.addSolid(s.plus.x, s.plus.y, s.plus.w, s.plus.h, btnColor_, 0.2f, editor::ui_style::buttonRadius());
    text(s.minus.x + 9.f, s.minus.y + 6.f, "-", Metrics::kFont, 12.f);
    text(s.plus.x + 8.f, s.plus.y + 6.f, "+", Metrics::kFont, 12.f);
}

int SettingsPanel::builtApis(const Values& v) {
    int n = 0;
    for (bool built : v.apiBuilt) n += built ? 1 : 0;
    return n;
}

void SettingsPanel::rowLabel(float y, const std::string& s, SU::Vec4 color, float gap) {
    if (s.empty()) return;
    labels_.note(canvas_.layout(s, Metrics::kFont).size.x);
    canvas_.addTextTip(Metrics::kPad, y, s, Metrics::kFont, color, labelW_ - gap, rect_.x, rect_.y + Metrics::kTextDy);
}

void SettingsPanel::dropdownTexts(bool graphics) {
    if (graphics) {
        dropdownValue(resolution_);
        dropdownValue(upscale_);
    } else {
        dropdownValue(aa_);
        dropdownValue(textureFilter_);
        dropdownValue(fps_);
    }
}

void SettingsPanel::dropdownValue(const Elm::Dropdown& dd) {
    const SU::Rect rb = dd.border;
    if (dd.control.open && !dd.searchQuery.empty()) {
        const float w = std::max(0.f, rb.size.x - 8.f - dropdownStyle_.arrowAreaWidth - 8.f);
        text(rb.position.x + 8.f, rb.position.y + 6.f, "> " + dd.searchQuery, Metrics::kFont, w);   // "> " marca a busca
        return;
    }
    const std::size_t sel = dd.control.selectedIndex;
    if (sel >= dd.control.options.size()) return;
    const SU::Rect r = dd.border;
    // Q-198: o texto para 8 px antes da faixa da seta (chevron); antes chegava ate ela e cobria o simbolo.
    const float textW = std::max(0.f, r.size.x - 8.f - dropdownStyle_.arrowAreaWidth - 8.f);
    // Opcao longa ("Match window size...") ganha a dica com o texto inteiro, se a caixa esta na area visivel.
    if (r.position.y >= 0.f && r.position.y + r.size.y <= rect_.h)
        canvas_.addTextTip(r.position.x + 8.f, r.position.y + 6.f, dd.control.options[sel], Metrics::kFont, theme_.text, textW, rect_.x, rect_.y + Metrics::kTextDy);
    else
        text(r.position.x + 8.f, r.position.y + 6.f, dd.control.options[sel], Metrics::kFont, textW);
}

void SettingsPanel::radioTexts() {
    for (std::size_t i = 0; i < apis_.options.size(); ++i) {
        const SU::Rect r = Elm::RadioLabelRect(apis_, radioStyle_, i);
        text(r.position.x, r.position.y + 2.f, apis_.options[i].label, Metrics::kFont, r.size.x);
    }
}

void SettingsPanel::dropdownPopupTexts() {
    for (const Elm::Dropdown* dd : allDropdowns()) popupTexts(*dd);
    forEachFormSlot([&](FormSlot& s) {
        if (s.kind == settings_form::RowKind::Dropdown) popupTexts(s.dropdown);
    });
}

void SettingsPanel::popupTexts(const Elm::Dropdown& dd) {
    if (!dd.control.open) return;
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

void SettingsPanel::layoutDropdowns() {
    const SU::Rect win = popupWindowRect();
    for (Elm::Dropdown* dd : allDropdownsMutable()) dd->Layout(win);
    forEachFormSlot([&](FormSlot& s) {
        if (s.kind == settings_form::RowKind::Dropdown) s.dropdown.Layout(win);
    });
    dropdownPopupTexts();
}

void SettingsPanel::syncTabs(const Values& v) {
    sb::SyncTabs(tabs_, v.tab);
    for (std::size_t i = 0; i < tabs_.control.labels.size(); ++i) tabs_.control.labels[i] = T(sm::kTabNames[i]);
    if (v.tab != revealedTab_) {
        revealedTab_ = v.tab;
        revealActiveTab();
    }
    clampStrip();
}

void SettingsPanel::syncElements(const Values& v) {
    sb::SyncApiRadio(apis_, v.apiBuilt, v.api);
    sb::SyncDropdown(resolution_, resolutionOptions(v.screen.shape), v.screen.resMode);
    sb::SyncDropdown(upscale_, {T("Off (SDL linear)"), T("Bilinear"), T("Bicubic (Catmull-Rom)"), T("Lanczos2")}, v.upscale);
    sb::SyncDropdown(aa_, {T("Off"), T("FXAA")}, v.aa);
    sb::SyncDropdown(textureFilter_, {T("Nearest (pixel art)"), T("Bilinear"), T("Trilinear"), T("Anisotropic 2x"), T("Anisotropic 4x"), T("Anisotropic 8x"), T("Anisotropic 16x")}, v.textureFilter);
    sb::SyncCheckbox(vsync_, v.vsync);
    const int fpsDropIdx = (v.fps >= 1 && v.fps <= 3) ? v.fps : 0;
    sb::SyncDropdown(fps_, {T("Unlimited"), T("30 FPS"), T("60 FPS"), T("120 FPS")}, fpsDropIdx);
    sb::SyncRenderScale(scale_, v.renderScale);
    sb::SyncCheckbox(pixel_, v.pixelFilter);
    sb::SyncCheckbox(shadows_, v.shadows);
    scaleEnabled_ = v.screen.resMode == 0 && !v.scaleLocked;   // so vale com a resolucao de janela e sem FSR mandando na escala
    scale_.states.disabled = !scaleEnabled_;
}

std::vector<std::string> SettingsPanel::resolutionOptions(int shape) {
    std::vector<std::string> out{T("Match window size (x render scale)")};
    for (int i = 1; i <= sm::kFixedSizeCount; ++i) {
        int w = 0, h = 0;
        (void)sm::FixedGameSize(i, 0, 0, w, h, shape);
        out.push_back(std::to_string(w) + " x " + std::to_string(h) + sm::kFixedSizeNames[i - 1]);
    }
    out.push_back(T("Custom"));
    return out;
}

}  // namespace editor::settings_panel
