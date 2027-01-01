#pragma once

// UI-CONTRATO: tela de inicio (criar ou abrir projeto) feita com SpriteUI.
// Estado e acoes: start_screen_model.hpp. Catalogo e regras: ui_contract.hpp (secoes 2, 3 e 4).
// Ligacao com o SDL_Renderer: SpriteUiSdlRenderer (no fim deste arquivo). Fonte: assets/fonts/Xmind-Regular.ttf.
//
// Layout: painel centralizado com titulo e dois cartoes (ABRIR a esquerda, CRIAR a direita), larguras calculadas
// (o Flex da SpriteUI nao reparte duas colunas: o CRIAR vazava do painel); abaixo de ~640 px os cartoes empilham.
// Fundos arredondados sao desenhados em addDecorations (raios aninhados 16/12/8); os nos so dao layout e clique.
// Campos usam TextEditState (start_screen_model.hpp): caret, selecao e texto sao desenhados aqui.
#include "i18n.hpp"
#include "sui_panel.hpp"        // sui::PaletteColor
#include "spriteui_host.hpp"
#include "start_screen_model.hpp"
#include "theme_colors.hpp"     // cores da paleta em uso

#include "SpriteUi/Input/InputRouter.hpp"
#include "SpriteUi/Layout/LayoutBridge.hpp"
#include "SpriteUi/Layout/LayoutTree.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/Primitives.hpp"
#include "SpriteUi/Rendering/SpriteInstanceGPU.hpp"
#include "SpriteUi/Text/TextLayout.hpp"
#include "SpriteUi/Text/TruetypeAtlas.hpp"
#include "text_atlas_set.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_dialog.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>

namespace editor::start {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace ST = ToolEngine::SpriteUi::Text;

// Medidas e cores do painel. Cores em sRGB reto; convertidas para a forma que a SpriteUI usa (linear premultiplicada).
struct Theme {
  static constexpr float kPanelWidth = 880.f;
  static constexpr float kPadding = 24.f;
  static constexpr float kFieldHeight = 36.f;    // tudo na grade de 4 px
  static constexpr float kLabelHeight = 28.f;    // texto do rotulo encostado embaixo: fica perto do proprio campo
  static constexpr float kButtonHeight = 36.f;
  static constexpr float kBrowseWidth = 96.f;
  static constexpr float kFontSize = 15.f;
  static constexpr float kTitleSize = 20.f;
  static constexpr float kFieldInset = 12.f;
  static constexpr float kPanelRadius = 16.f;   // raios aninhados: painel 16 > cartao 12 > controle 8
  static constexpr float kCardRadius = 12.f;
  static constexpr float kControlRadius = 8.f;
};

inline SU::Vec4 Srgb(float r, float g, float b, float a = 1.f) {
  return SR::SrgbStraightToLinearPremultiplied({r, g, b, a});
}

// Cores da tela inicial, derivadas da paleta em uso (theme_colors.hpp) para trocar de tema junto com o editor.
// A tela e desenhada antes de qualquer janela, entao le a paleta ativa a cada quadro.
struct Colors {
  SU::Vec4 background, panel, card, field, fieldFocus, button, buttonHover, buttonDisabled;
  SU::Vec4 primary, primaryHover, segOn, segOnHover;   // acento so nos primarios (doc 11 sec. 7); segmentado usa degrau neutro
  SU::Vec4 text, textDim, selection, caret, divider, border, error;
  Colors() {
    const editor::theme_colors::Colors t = editor::theme_colors::Active();
    background = sui::PaletteColor(t.panel);
    panel = sui::PaletteColor(t.surface);
    card = sui::PaletteColor(palette::mixRgb(t.surface, t.panel, 0.5f));   // cartao um degrau abaixo do painel
    field = sui::PaletteColor(t.field);
    fieldFocus = sui::PaletteColor(t.fieldFocus);
    button = sui::PaletteColor(t.btn);
    buttonHover = sui::PaletteColor(palette::mixRgb(t.btn, t.text, 0.10f));
    primary = sui::PaletteColor(t.btnOn);
    primaryHover = sui::PaletteColor(palette::mixRgb(t.btnOn, t.text, 0.10f));
    segOn = sui::PaletteColor(t.toggleOn);
    segOnHover = sui::PaletteColor(palette::mixRgb(t.toggleOn, t.text, 0.10f));
    buttonDisabled = sui::PaletteColor(t.btn);
    text = sui::PaletteColor(t.text);
    textDim = sui::PaletteColor(t.textDim);
    selection = sui::PaletteColor(t.selection);
    caret = sui::PaletteColor(t.caret);
    divider = sui::PaletteColor(palette::mixRgb(t.panel, t.border, 0.5f));
    border = sui::PaletteColor(t.border);
    error = sui::PaletteColor(t.error);
  }
};

// Ponteiro e teclado do quadro, ja lidos do SDL pelo host.
struct FrameInput {
  float pointerX = 0.f, pointerY = 0.f;
  bool pointerDown = false;
  bool pointerPressed = false;
  bool pointerReleased = false;
  bool windowFocused = true;
  std::uint64_t frameId = 0;
};

// Texto ja medido. Guarda a camada de layout para posicionar caret e selecao.
struct Shaped {
  std::string utf8;
  std::vector<ST::GlyphInstance> glyphs;
  ST::TextLayoutResult layout;
  std::uint32_t slice = 1u;   // textureSlice do atlas deste tamanho
};

// Pasta escolhida no dialogo nativo chega de outra thread (mesmo problema de project_dialog.hpp).
struct BrowseSlot {
  std::mutex mu;
  std::string path;
  bool ready = false;
};

inline void SDLCALL onFolderPicked(void* userdata, const char* const* files, int) {
  auto* slot = static_cast<BrowseSlot*>(userdata);
  std::lock_guard<std::mutex> lock(slot->mu);
  if (files && files[0]) {
    slot->path = files[0];
    slot->ready = true;
  }
}

class View {
 public:
  View(Model& model, const sui::TextAtlasSet& text) : model_{model}, text_{text} {
    buildTree();
  }

  // Calcula o quadro: layout, roteamento, texto, caret e selecao. Retorna o pacote pronto para desenhar.
  // `actions` recebe o que foi clicado neste quadro (ver Action).
  enum class Action { None, BrowseLocation, BrowseOpen, Create, Open, OpenLast, OpenRecent };
  [[nodiscard]] std::size_t recentClicked() const { return recentClicked_; }   // vale com Action::OpenRecent
  [[nodiscard]] SU::UIHandle recentHandle(std::size_t i) const { return i < kRecentRows ? recentRows_[i] : SU::UIHandle{}; }

  SR::FramePacket Frame(float windowWidth, float windowHeight, const FrameInput& in, std::vector<Action>& actions) {
    actions.clear();
    if (windowWidth <= 0.f || windowHeight <= 0.f) return {};

    // 1. Medidas: a altura do painel depende do conteudo; primeiro layout mede, o segundo centraliza.
    // O no raiz ocupa o viewport inteiro: o viewport tem que ter o tamanho do painel, senao o painel fica alto.
    const float panelWidth = std::min(Theme::kPanelWidth, windowWidth - 32.f);
    applyLayout(panelWidth);
    const SU::Vec2 panelSize{panelWidth, panelHeight()};
    tree_.Layout({{0.f, 0.f}, {panelSize.x, panelSize.y}});
    const float x = std::floor((windowWidth - panelSize.x) * 0.5f);
    const float y = std::max(0.f, std::floor((windowHeight - panelSize.y) * 0.5f));
    tree_.Layout({{x, y}, {panelSize.x, panelSize.y}});

    // 2. Texto medido para cada campo (com o layout de caret) e para os rotulos.
    for (std::size_t i = 0; i < kFieldCount; ++i) {
      fieldText_[i] = shape(model_.field(static_cast<Field>(i)).Text(), Theme::kFontSize);
      followCaret(i);
    }

    // 3. Cena da SpriteUI (fundos, botoes e campos com visual) e roteamento.
    auto scene = bridge_.Extract(tree_);
    SU::Input::UIInputSnapshot input;
    input.pointerPositionLogical = {in.pointerX, in.pointerY};
    input.pointerDeltaLogical = {in.pointerX - lastX_, in.pointerY - lastY_};
    input.primaryDown = in.pointerDown;
    input.primaryPressed = in.pointerPressed;
    input.primaryReleased = in.pointerReleased;
    input.windowFocused = in.windowFocused;
    input.frameId = in.frameId;
    lastX_ = in.pointerX;
    lastY_ = in.pointerY;

    const auto events = router_.Process(input, scene.hitTargets);
    for (const auto& event : events) {
      if (event.type != SU::Input::UIEventType::Click) continue;
      handleClick(event, actions);
    }
    hovered_ = router_.GetState().hoveredEntity;

    // 4. Visuais dos nos (fundo do painel, campos, botoes) com o estado de foco e hover.
    applyVisuals();
    for (auto& item : scene.renderItems) {
      if (const auto* visual = bridge_.GetVisual(item.handle)) {
        item.tintPremultipliedLinear = visual->tintPremultipliedLinear;
        item.zOrder = visual->zOrder;
      }
    }

    // 5. Itens que a SpriteUI nao cria sozinha: texto, selecao, caret, divisores e borda do logo.
    if (!scene.clipHierarchy.valid) return {};
    std::vector<SR::UIRenderItem> extra;
    // Recortes extras (um por campo) entram no fim da lista de recortes: o texto de cada campo nao sai da caixa.
    std::vector<SR::ClipRectGPU> clips = scene.clipHierarchy.effectiveRects;
    addDecorations(extra, clips);
    scene.renderItems.insert(scene.renderItems.end(), extra.begin(), extra.end());
    return extractor_.Build(in.frameId, scene.renderItems, nullptr, clips);
  }

  // Centro e tamanho de um botao em coordenadas da janela (para teste).
  [[nodiscard]] bool rectOf(SU::UIHandle handle, SU::Rect& out) const {
    const auto* el = tree_.Get(handle);
    if (!el) return false;
    out = el->node.rect;
    return true;
  }
  [[nodiscard]] SU::UIHandle fieldHandle(Field f) const { return fields_[static_cast<std::size_t>(f)]; }
  [[nodiscard]] SU::UIHandle browseHandle(Field f = Field::Location) const { return browse_[f == Field::OpenPath ? 1 : 0]; }
  [[nodiscard]] SU::UIHandle createHandle() const { return create_; }
  [[nodiscard]] SU::UIHandle openHandle() const { return open_; }
  [[nodiscard]] SU::UIHandle openLastHandle() const { return openLast_; }

 private:
  // ---------- Arvore de layout ----------
  void buildTree() {
    hasLast_ = !model_.lastProject().empty();   // antes do painel: a altura depende dele
    SU::FlexItem panel;
    panel.width = {SU::SizeMode::Fixed, Theme::kPanelWidth};
    // Altura fixa calculada (panelHeight): Auto nao mede o conteudo aqui. applyLayout() reajusta a cada quadro.
    panel.height = {SU::SizeMode::Fixed, panelHeight()};
    panel.direction = SU::LayoutDirection::Column;
    panel.alignItems = SU::AlignItems::Stretch;
    panel.padding = {Theme::kPadding, Theme::kPadding, Theme::kPadding, Theme::kPadding};
    panel.gap = kSectionGap;
    panelHandle_ = tree_.Create({}, panel);

    // Titulo do app: largura toda.
    title_ = tree_.Create(panelHandle_, labelStyle(kTitleHeight));

    // Corpo: cartao ABRIR | divisor | cartao CRIAR (direcao e tamanhos definidos em applyLayout).
    body_ = tree_.Create(panelHandle_, row(SU::Length{SU::SizeMode::Percent, 1.f}, createCardHeight(), kColGap));

    // Cartao ABRIR (esquerda).
    openCard_ = tree_.Create(body_, cardStyle(kOpenGap));
    sectionOpen_ = tree_.Create(openCard_, labelStyle(24.f));
    if (hasLast_) openLast_ = tree_.Create(openCard_, bigButtonStyle());
    recentCount_ = std::min(model_.recent().size(), kRecentRows);
    for (std::size_t i = 0; i < recentCount_; ++i) recentRows_[i] = tree_.Create(openCard_, recentRowStyle());
    openLabel_ = tree_.Create(openCard_, labelStyle(Theme::kLabelHeight));
    makePathRow(openCard_, Field::OpenPath, 1);
    open_ = tree_.Create(openCard_, fullButtonStyle());

    divider_ = tree_.Create(body_, dividerStyle());

    // Cartao CRIAR (direita).
    createCard_ = tree_.Create(body_, cardStyle(kCreateGap));
    sectionNew_ = tree_.Create(createCard_, labelStyle(24.f));
    labels_[0] = tree_.Create(createCard_, labelStyle(Theme::kLabelHeight));
    fields_[0] = tree_.Create(createCard_, fieldStyle());
    labels_[1] = tree_.Create(createCard_, labelStyle(Theme::kLabelHeight));
    fields_[1] = tree_.Create(createCard_, fieldStyle());
    labels_[2] = tree_.Create(createCard_, labelStyle(Theme::kLabelHeight));
    makePathRow(createCard_, Field::Location, 0);
    hint_ = tree_.Create(createCard_, labelStyle(kHintHeight));
    // Segmentado: 3D / 2D / Hybrid (exclusivos) + Narrative (liga/desliga); o grupo ganha um fundo unico em addDecorations.
    modeRow_ = tree_.Create(createCard_, row(SU::Length{SU::SizeMode::Percent, 1.f}, Theme::kButtonHeight, 4.f));
    modeBtns_[0] = tree_.Create(modeRow_, segStyle());
    modeBtns_[1] = tree_.Create(modeRow_, segStyle());
    modeBtns_[2] = tree_.Create(modeRow_, segStyle());
    narrativeBtn_ = tree_.Create(modeRow_, segStyle());
    tree_.Create(createCard_, labelStyle(kSpacer));   // respiro: o botao primario fica separado das opcoes
    create_ = tree_.Create(createCard_, fullButtonStyle());

    error_ = tree_.Create(panelHandle_, labelStyle(kErrorHeight));

    // Painel e cartoes nao sao alvo de clique; o fundo deles (arredondado) sai em addDecorations.
    SU::ElementVisual still;
    still.tintPremultipliedLinear = kClear;
    still.interactable = false;
    bridge_.SetVisual(panelHandle_, still);
    bridge_.SetVisual(openCard_, still);
    bridge_.SetVisual(createCard_, still);
  }

  // Cartao: coluna com recuo de 16 px. A largura e a altura entram em applyLayout.
  static SU::FlexItem cardStyle(float gap) {
    SU::FlexItem s;
    s.shrink = 0.f;
    s.direction = SU::LayoutDirection::Column;
    s.alignItems = SU::AlignItems::Stretch;
    s.padding = {kCardPad, kCardPad, kCardPad, kCardPad};
    s.gap = gap;
    return s;
  }
  static SU::FlexItem fullButtonStyle() {
    SU::FlexItem s = buttonStyle(0.f);
    s.width = {SU::SizeMode::Percent, 1.f};
    return s;
  }
  static SU::FlexItem recentRowStyle() {
    SU::FlexItem s = fullButtonStyle();
    s.height = {SU::SizeMode::Fixed, kRecentRowHeight};
    return s;
  }
  static SU::FlexItem bigButtonStyle() {
    SU::FlexItem s = fullButtonStyle();
    s.height = {SU::SizeMode::Fixed, kBigButtonHeight};
    return s;
  }

  // Linha "campo + Browse": UM widget para criar e abrir. O chamador pode acrescentar mais botoes na linha devolvida.
  SU::UIHandle makePathRow(SU::UIHandle parent, Field f, int slot) {
    const auto r = tree_.Create(parent, row(SU::Length{SU::SizeMode::Percent, 1.f}, Theme::kFieldHeight, kGap));
    SU::FlexItem fs;
    fs.width = {SU::SizeMode::Flex, 1.f};
    fs.grow = 1.f;
    fs.height = {SU::SizeMode::Fixed, Theme::kFieldHeight};
    fields_[static_cast<std::size_t>(f)] = tree_.Create(r, fs);
    browse_[slot] = tree_.Create(r, buttonStyle(Theme::kBrowseWidth));
    return r;
  }
  static SU::FlexItem segStyle() {
    SU::FlexItem s;
    s.width = {SU::SizeMode::Flex, 1.f};
    s.grow = 1.f;
    s.height = {SU::SizeMode::Fixed, Theme::kButtonHeight};
    s.shrink = 0.f;
    return s;
  }
  static SU::FlexItem flexLabelStyle(float height) {
    SU::FlexItem s;
    s.width = {SU::SizeMode::Flex, 1.f};
    s.grow = 1.f;
    s.height = {SU::SizeMode::Fixed, height};
    return s;
  }

  // Tudo na grade de 4/8 px.
  static constexpr float kGap = 8.f;            // entre campo e Browse
  static constexpr float kSectionGap = 20.f;    // entre titulo, corpo e erro
  static constexpr float kColGap = 12.f;        // cartao | divisor (invisivel) | cartao = 25 px entre cartoes
  static constexpr float kCardPad = 20.f;
  static constexpr float kCreateGap = 4.f;
  static constexpr float kOpenGap = 8.f;
  static constexpr float kTitleHeight = 32.f;
  static constexpr float kErrorHeight = 20.f;
  static constexpr float kHintHeight = 20.f;
  static constexpr float kSpacer = 8.f;
  static constexpr float kBigButtonHeight = 72.f;   // cartao "continuar": nome do projeto + caminho
  static constexpr float kRecentRowHeight = 28.f;   // projetos recentes: nome a esquerda, caminho apagado a direita
  static constexpr std::size_t kRecentRows = 4;
  static constexpr float kStackBelow = 640.f;   // painel mais estreito que isso empilha as colunas
  static constexpr float kRail = 3.f;           // assinatura: filete de acento do cartao "continuar"
  static inline const SU::Vec4 kClear{0.f, 0.f, 0.f, 0.f};   // no so de layout/clique: o fundo e desenhado a parte

  // Cartao CRIAR: titulo 24, rotulo+campo x3 (o 3o campo e a linha da pasta), dica, segmentado, respiro e botao:
  // 11 filhos, 10 espacos de kCreateGap, recuo kCardPad em cima e embaixo.
  static constexpr float createCardHeight() {
    return 2.f * kCardPad + 24.f + 3.f * (Theme::kLabelHeight + Theme::kFieldHeight) + kHintHeight + Theme::kButtonHeight +
           kSpacer + Theme::kButtonHeight + 10.f * kCreateGap;
  }
  // Cartao ABRIR: titulo 24, [cartao continuar], rotulo, linha do caminho, botao Open folder.
  float openCardHeight() const {
    const float items = 24.f + Theme::kLabelHeight + Theme::kFieldHeight + Theme::kButtonHeight + (hasLast_ ? kBigButtonHeight : 0.f);
    const float rows = static_cast<float>(recentCount_) * (kRecentRowHeight + kOpenGap);
    return 2.f * kCardPad + items + rows + static_cast<float>(hasLast_ ? 4 : 3) * kOpenGap;
  }
  // Altura do corpo: lado a lado = o maior cartao; empilhado = os dois + divisor (1 px) e 2 espacos.
  float bodyHeight() const {
    if (!stacked_) return std::max(createCardHeight(), openCardHeight());
    return openCardHeight() + createCardHeight() + 1.f + 2.f * kColGap;
  }

  // Altura total: padding, titulo, corpo, erro e 2 espacos entre os 3 filhos.
  float panelHeight() const {
    return 2.f * Theme::kPadding + kTitleHeight + bodyHeight() + kErrorHeight + 2.f * kSectionGap;
  }

  // Filhos de altura fixa nao encolhem (shrink = 0): sem isso o flex os reduz a zero dentro de colunas.
  static SU::FlexItem labelStyle(float height) {
    SU::FlexItem s;
    s.width = {SU::SizeMode::Percent, 1.f};
    s.height = {SU::SizeMode::Fixed, height};
    s.shrink = 0.f;
    return s;
  }
  static SU::FlexItem fieldStyle() {
    SU::FlexItem s;
    s.width = {SU::SizeMode::Percent, 1.f};
    s.height = {SU::SizeMode::Fixed, Theme::kFieldHeight};
    s.shrink = 0.f;
    return s;
  }
  static SU::FlexItem buttonStyle(float width) {
    SU::FlexItem s;
    s.width = {SU::SizeMode::Fixed, width};
    s.height = {SU::SizeMode::Fixed, Theme::kButtonHeight};
    s.shrink = 0.f;
    return s;
  }
  static SU::FlexItem row(SU::Length width, float height, float gap) {
    SU::FlexItem s;
    s.width = width;
    s.height = {SU::SizeMode::Fixed, height};
    s.shrink = 0.f;
    s.direction = SU::LayoutDirection::Row;
    s.alignItems = SU::AlignItems::Stretch;
    s.gap = gap;
    return s;
  }
  static SU::FlexItem dividerStyle() {
    SU::FlexItem s;
    s.width = {SU::SizeMode::Percent, 1.f};
    s.height = {SU::SizeMode::Fixed, 1.f};
    s.shrink = 0.f;
    return s;
  }

  template <typename Fn>
  void restyle(SU::UIHandle handle, Fn fn) {
    auto* el = tree_.Get(handle);
    if (!el) return;
    SU::FlexItem style = el->node.style;
    fn(style);
    tree_.SetStyle(handle, style);
  }

  // Largura do painel e modo (lado a lado ou empilhado); altura e tamanhos dos cartoes seguem o modo.
  void applyLayout(float width) {
    stacked_ = width < kStackBelow;
    const float createH = createCardHeight();
    const float openH = openCardHeight();
    const float sideH = std::max(createH, openH);
    restyle(panelHandle_, [&](SU::FlexItem& s) {
      s.width.value = width;
      s.height.value = panelHeight();
    });
    restyle(body_, [&](SU::FlexItem& s) {
      s.direction = stacked_ ? SU::LayoutDirection::Column : SU::LayoutDirection::Row;
      s.height.value = bodyHeight();
    });
    // Lado a lado: largura fixa calculada (metade do espaco util menos divisor e espacos), igual para os dois.
    const float colW = std::floor((width - 2.f * Theme::kPadding - 2.f * kColGap - 1.f) * 0.5f);
    auto card = [&](SU::UIHandle h, float stackedH) {
      restyle(h, [&](SU::FlexItem& s) {
        s.grow = 0.f;
        if (stacked_) {
          s.width = {SU::SizeMode::Percent, 1.f};
          s.height = {SU::SizeMode::Fixed, stackedH};
        } else {
          s.width = {SU::SizeMode::Fixed, colW};
          s.height = {SU::SizeMode::Fixed, sideH};   // colunas de mesma altura
        }
      });
    };
    card(openCard_, openH);
    card(createCard_, createH);
    // Dentro do cartao tambem nada de Flex: campo de caminho = sobra ao lado do Browse; segmentos = quartos iguais.
    const float inner = (stacked_ ? width - 2.f * Theme::kPadding : colW) - 2.f * kCardPad;
    for (const Field f : {Field::Location, Field::OpenPath})
      restyle(fields_[static_cast<std::size_t>(f)], [&](SU::FlexItem& s) { s.width = {SU::SizeMode::Fixed, inner - kGap - Theme::kBrowseWidth}; s.grow = 0.f; });
    const float segW = std::floor((inner - 3.f * 4.f) / 4.f);
    for (const SU::UIHandle h : {modeBtns_[0], modeBtns_[1], modeBtns_[2], narrativeBtn_})
      restyle(h, [&](SU::FlexItem& s) { s.width = {SU::SizeMode::Fixed, segW}; s.grow = 0.f; });
    restyle(divider_, [&](SU::FlexItem& s) {
      s.width = stacked_ ? SU::Length{SU::SizeMode::Percent, 1.f} : SU::Length{SU::SizeMode::Fixed, 1.f};
      s.height = {SU::SizeMode::Fixed, stacked_ ? 1.f : sideH};
    });
  }

  SU::Vec2 panelSizeOf() const {
    const auto* el = tree_.Get(panelHandle_);
    return el ? el->node.rect.size : SU::Vec2{};
  }

  // ---------- Texto ----------
  Shaped shape(const std::string& utf8, float size) const {
    Shaped s;
    s.utf8 = utf8;
    const ST::TruetypeAtlas& atlas = text_.atlasFor(size);
    s.slice = text_.sliceFor(size);
    s.glyphs = ST::ShapeTruetype(utf8, atlas);
    ST::TextLayoutConfig cfg;
    cfg.fontSize = text_.layoutSize(size);
    cfg.alignment = ST::TextAlignment::Left;
    cfg.wrap = ST::TextWrap::None;
    s.layout = ST::LayoutText(utf8, s.glyphs, atlas.metrics, cfg);
    return s;
  }

  // ---------- Visuais, foco e clique ----------
  // Botoes e campos so recebem clique; a cor (com hover/foco) e desenhada arredondada em addDecorations.
  void applyVisuals() {
    SU::ElementVisual v;
    v.tintPremultipliedLinear = kClear;
    for (const SU::UIHandle h : {browse_[0], browse_[1], modeBtns_[0], modeBtns_[1], modeBtns_[2], narrativeBtn_, create_, open_})
      bridge_.SetVisual(h, v);
    if (hasLast_) bridge_.SetVisual(openLast_, v);
    for (std::size_t i = 0; i < recentCount_; ++i) bridge_.SetVisual(recentRows_[i], v);
    for (std::size_t i = 0; i < kFieldCount; ++i) bridge_.SetVisual(fields_[i], v);
  }

  void handleClick(const SU::Input::UIEvent& event, std::vector<Action>& actions) {
    for (std::size_t i = 0; i < kFieldCount; ++i) {
      if (event.target != fields_[i]) continue;
      const auto field = static_cast<Field>(i);
      model_.Focus(field);
      // event.localPosition vem do canto do campo; o texto comeca apos o recuo e fica centralizado na altura.
      const float lineHeight = fieldText_[i].layout.lineHeight;
      const SU::Rect rect = nodeRect(fields_[i]);
      const float textY = (rect.size.y - lineHeight) * 0.5f;
      const SU::Vec2 local{event.localPosition.x - Theme::kFieldInset + scroll_[i], event.localPosition.y - textY};
      const std::uint32_t offset = ST::FindInsertionOffset(fieldText_[i].layout, local);
      model_.SetCaret(offset, false);
      return;
    }
    if (event.target == browse_[0]) actions.push_back(Action::BrowseLocation);
    else if (event.target == browse_[1]) actions.push_back(Action::BrowseOpen);
    else if (event.target == modeBtns_[0]) model_.SetProjectMode(ProjectMode::Mode3D);
    else if (event.target == modeBtns_[1]) model_.SetProjectMode(ProjectMode::Mode2D);
    else if (event.target == modeBtns_[2]) model_.SetProjectMode(ProjectMode::Hybrid);
    else if (event.target == narrativeBtn_) model_.SetEnableNarrative(!model_.enableNarrative());
    else if (event.target == create_) actions.push_back(Action::Create);
    else if (event.target == open_) actions.push_back(Action::Open);
    else if (hasLast_ && event.target == openLast_) actions.push_back(Action::OpenLast);
    for (std::size_t i = 0; i < recentCount_; ++i)
      if (event.target == recentRows_[i]) { recentClicked_ = i; actions.push_back(Action::OpenRecent); }
  }

  // Rolagem horizontal de um campo: mantem o caret dentro da area util (largura menos o recuo dos dois lados).
  // O texto nao e cortado pelo layout: so o deslocamento muda. Sem foco, o campo mostra o inicio do texto.
  void followCaret(std::size_t i) {
    const SU::Rect r = nodeRect(fields_[i]);
    const float visible = std::max(0.f, r.size.x - 2.f * Theme::kFieldInset);
    const float textWidth = fieldText_[i].layout.size.x;
    const float maxScroll = std::max(0.f, textWidth - visible);
    float& scroll = scroll_[i];
    if (!model_.hasFocus(static_cast<Field>(i))) {
      scroll = std::min(scroll, maxScroll);
      return;
    }
    const float caretX = ST::GetCaretRect(fieldText_[i].layout,
                                          static_cast<std::uint32_t>(model_.field(static_cast<Field>(i)).Caret())).position.x;
    if (caretX - scroll < 0.f) scroll = caretX;
    if (caretX - scroll > visible) scroll = caretX - visible;
    scroll = std::clamp(scroll, 0.f, maxScroll);
  }

  SU::Rect nodeRect(SU::UIHandle handle) const {
    const auto* el = tree_.Get(handle);
    return el ? el->node.rect : SU::Rect{};
  }

  // Itens de desenho extras: texto, selecao, caret, divisores e borda do logo. Usam o no como dono (handle)
  // para o extrator aceitar os itens; zOrder define a ordem sobre os fundos (0) da SpriteUI.
  // Projetos recentes: nome a esquerda, caminho apagado a direita, fundo so com o mouse em cima.
  template <class Rounded, class Text>
  void addRecentRows(Rounded& rounded, Text& text) {
    for (std::size_t i = 0; i < recentCount_; ++i) {
      const SU::Rect r = nodeRect(recentRows_[i]);
      if (hovered_ == recentRows_[i]) rounded(recentRows_[i], r, Theme::kControlRadius, colors_.button, 0.2f);
      const std::string& full = model_.recent()[i];
      const std::string base = std::filesystem::path(full).filename().string();
      const Shaped name = shape(shortPath(base.empty() ? full : base, 28), Theme::kFontSize);
      // O caminho fica com o que sobra ao lado do nome (~7 px por caractere a 13 px).
      const float room = r.size.x - 2.f * kRecentInset - name.layout.size.x - 16.f;
      text(recentRows_[i], name, {r.position.x + kRecentInset, r.position.y + (r.size.y - name.layout.lineHeight) * 0.5f}, colors_.text, 0.9f);
      if (room < 80.f) continue;
      const Shaped where = shape(shortPath(full, static_cast<std::size_t>(room / 7.f)), 13.f);
      text(recentRows_[i], where, {r.position.x + r.size.x - kRecentInset - where.layout.size.x, r.position.y + (r.size.y - where.layout.lineHeight) * 0.5f},
           colors_.textDim, 0.9f);
    }
  }

  void addDecorations(std::vector<SR::UIRenderItem>& out, std::vector<SR::ClipRectGPU>& clips) {
    std::uint64_t paint = 1000;
    std::uint32_t clipNow = SR::NoClipIndex;   // recorte do campo sendo desenhado (NoClipIndex fora dos campos)
    auto solid = [&](SU::UIHandle owner, SU::Rect r, SU::Vec4 color, float z) {
      SR::UIRenderItem item;
      item.handle = owner;
      item.layout.resolvedPosition = r.position;
      item.layout.resolvedSize = r.size;
      item.tintPremultipliedLinear = color;
      item.textureSlice = SR::WhiteTextureSlice;
      item.clipIndex = clipNow;
      item.zOrder = z;
      item.paintOrder = paint++;
      out.push_back(item);
    };
    auto text = [&](SU::UIHandle owner, const Shaped& shaped, SU::Vec2 origin, SU::Vec4 color, float z) {
      if (shaped.utf8.empty()) return;
      SU::UILayoutRect box;
      box.resolvedPosition = origin;
      box.resolvedSize = {shaped.layout.size.x, shaped.layout.size.y};
      auto items = ST::GenerateTextRenderItems(shaped.layout, box, color, shaped.slice, clipNow, z,
                                              paint, owner, /*renderFlags=*/0u);
      paint += items.size() + 1;
      out.insert(out.end(), items.begin(), items.end());
    };

    // Retangulo arredondado; com `edge` vira contorno fino (1 px) por fora do preenchimento.
    auto rounded = [&](SU::UIHandle owner, SU::Rect r, float radius, SU::Vec4 fill, float z, const SU::Vec4* edge = nullptr) {
      if (edge) {
        if (auto it = SR::MakeRoundedRect(owner, r, radius, *edge, SR::NoClipIndex, z, paint++)) out.push_back(*it);
        r = {{r.position.x + 1.f, r.position.y + 1.f}, {r.size.x - 2.f, r.size.y - 2.f}};
        radius = std::max(0.f, radius - 1.f);
      }
      if (auto it = SR::MakeRoundedRect(owner, r, radius, fill, SR::NoClipIndex, z + 0.01f, paint++)) out.push_back(*it);
    };
    // Botao neutro/primario com hover: um degrau de superficie, sem brilho.
    auto button = [&](SU::UIHandle h, SU::Vec4 base, SU::Vec4 hover) {
      if (h.IsValid()) rounded(h, nodeRect(h), Theme::kControlRadius, hovered_ == h ? hover : base, 0.2f);
    };

    // Painel e cartoes (raios aninhados: 16 por fora, 12 nos cartoes com recuo de 24).
    rounded(panelHandle_, nodeRect(panelHandle_), Theme::kPanelRadius, colors_.panel, 0.02f, &colors_.border);
    rounded(openCard_, nodeRect(openCard_), Theme::kCardRadius, colors_.card, 0.06f, &colors_.divider);
    rounded(createCard_, nodeRect(createCard_), Theme::kCardRadius, colors_.card, 0.06f, &colors_.divider);

    // Campos: fundo do campo com contorno; no foco o contorno vira o acento.
    for (std::size_t i = 0; i < kFieldCount; ++i) {
      if (!fields_[i].IsValid()) continue;
      const bool focus = model_.hasFocus(static_cast<Field>(i));
      rounded(fields_[i], nodeRect(fields_[i]), Theme::kControlRadius, focus ? colors_.fieldFocus : colors_.field, 0.2f,
              focus ? &colors_.primary : &colors_.divider);
    }
    for (int i = 0; i < 2; ++i) button(browse_[i], colors_.button, colors_.buttonHover);
    button(open_, colors_.button, colors_.buttonHover);              // neutro: o unico primario da tela e Create
    button(create_, colors_.primary, colors_.primaryHover);
    // Segmentado: trilho unico atras, segmento ligado em degrau acima.
    rounded(modeRow_, nodeRect(modeRow_), Theme::kControlRadius, colors_.field, 0.15f);
    for (int mi = 0; mi < 3; ++mi)
      if (static_cast<int>(model_.projectMode()) == mi || hovered_ == modeBtns_[mi])
        button(modeBtns_[mi], colors_.segOn, colors_.buttonHover);
    if (model_.enableNarrative() || hovered_ == narrativeBtn_) button(narrativeBtn_, colors_.segOn, colors_.buttonHover);
    if (hasLast_) {   // momento da tela: o projeto em que se estava, com o filete de acento (assinatura)
      const SU::Rect lr = nodeRect(openLast_);
      rounded(openLast_, lr, Theme::kControlRadius + 2.f, hovered_ == openLast_ ? colors_.buttonHover : colors_.button, 0.2f);
      solid(openLast_, {{lr.position.x, lr.position.y + 12.f}, {kRail, lr.size.y - 24.f}}, colors_.primary, 0.3f);
    }

    // Titulos e rotulos. Rotulo encostado embaixo da propria caixa: fica junto do campo que nomeia.
    auto label = [&](SU::UIHandle h, const char* key) {
      const Shaped s = shape(T(key), 13.f);
      const SU::Rect r = nodeRect(h);
      text(h, s, {r.position.x, r.position.y + r.size.y - s.layout.lineHeight - 4.f}, colors_.textDim, 0.9f);
    };
    text(title_, shape(T("ToolEngine"), Theme::kTitleSize), nodeRect(title_).position, colors_.text, 0.9f);
    text(sectionNew_, shape(T("New project"), 17.f), nodeRect(sectionNew_).position, colors_.text, 0.9f);
    text(sectionOpen_, shape(T("Open a project"), 17.f), nodeRect(sectionOpen_).position, colors_.text, 0.9f);
    label(labels_[0], "Project name");
    label(labels_[1], "Author");
    label(labels_[2], "Save in folder");
    label(openLabel_, "Project folder");
    text(hint_, shape(T("A folder with the project name is created here"), 13.f), {nodeRect(hint_).position.x, nodeRect(hint_).position.y + 4.f},
         colors_.textDim, 0.9f);

    // Campos: selecao, caret e texto. O texto fica dentro da caixa, com recuo horizontal e centralizado na altura.
    for (std::size_t i = 0; i < kFieldCount; ++i) {
      const auto field = static_cast<Field>(i);
      const SU::UIHandle handle = fields_[i];
      if (!handle.IsValid()) continue;
      const SU::Rect r = nodeRect(handle);
      const Shaped& s = fieldText_[i];
      const float textY = r.position.y + (r.size.y - s.layout.lineHeight) * 0.5f;
      const SU::Vec2 origin{r.position.x + Theme::kFieldInset - scroll_[i], textY};
      clips.push_back({r.position.x, r.position.y, r.position.x + r.size.x, r.position.y + r.size.y});
      clipNow = static_cast<std::uint32_t>(clips.size() - 1);
      if (model_.hasFocus(field) && model_.field(field).HasSelection()) {
        const auto [begin, end] = model_.field(field).SelectionRange();
        const SU::Rect a = ST::GetCaretRect(s.layout, static_cast<std::uint32_t>(begin));
        const SU::Rect c = ST::GetCaretRect(s.layout, static_cast<std::uint32_t>(end));
        solid(handle, {{origin.x + a.position.x, origin.y}, {c.position.x - a.position.x, s.layout.lineHeight}},
              colors_.selection, 0.5f);
      }
      if (model_.hasFocus(field)) {
        const SU::Rect caret = ST::GetCaretRect(s.layout, static_cast<std::uint32_t>(model_.field(field).Caret()));
        solid(handle, {{origin.x + caret.position.x, origin.y}, {1.5f, s.layout.lineHeight}}, colors_.caret, 0.6f);
      }
      text(handle, s, origin, colors_.text, 0.9f);
      clipNow = SR::NoClipIndex;
    }

    // Botoes: texto centralizado. Segmento ligado em texto cheio, desligado em texto apagado.
    for (int i = 0; i < 2; ++i) centerText(browse_[i], shape(T("Browse..."), Theme::kFontSize), colors_.text, 0.9f, text);
    const char* modeNames[3] = {"3D", "2D", "Hybrid"};
    for (int i = 0; i < 3; ++i) {
      const bool on = static_cast<int>(model_.projectMode()) == i;
      centerText(modeBtns_[i], shape(T(modeNames[i]), Theme::kFontSize), on ? colors_.text : colors_.textDim, 0.9f, text);
    }
    centerText(narrativeBtn_, shape(T("Narrative"), Theme::kFontSize), model_.enableNarrative() ? colors_.text : colors_.textDim, 0.9f, text);
    centerText(create_, shape(T("Create project"), Theme::kFontSize), colors_.text, 0.9f, text);
    centerText(open_, shape(T("Open folder"), Theme::kFontSize), colors_.text, 0.9f, text);
    if (hasLast_) {
      // Cartao continuar: rotulo pequeno, nome da pasta do projeto em destaque e o caminho (encurtado no meio,
      // ~7 px por caractere a 13 px), centrados na altura.
      const SU::Rect lr = nodeRect(openLast_);
      const std::string name = std::filesystem::path(model_.lastProject()).filename().string();
      const Shaped kicker = shape(T("Continue where you left off"), 13.f);
      const Shaped head = shape(name.empty() ? model_.lastProject() : name, 17.f);
      const Shaped path = shape(shortPath(model_.lastProject(), static_cast<std::size_t>(std::max(16.f, (lr.size.x - 40.f) / 7.f))), 13.f);
      const float h = kicker.layout.lineHeight + head.layout.lineHeight + path.layout.lineHeight;
      const float x = lr.position.x + 20.f, y0 = lr.position.y + (lr.size.y - h) * 0.5f;
      text(openLast_, kicker, {x, y0}, colors_.textDim, 0.9f);
      text(openLast_, head, {x, y0 + kicker.layout.lineHeight}, colors_.text, 0.9f);
      text(openLast_, path, {x, y0 + kicker.layout.lineHeight + head.layout.lineHeight}, colors_.textDim, 0.9f);
    }
    addRecentRows(rounded, text);
    if (!model_.error().empty()) {
      text(error_, shape(T(model_.error().c_str()), Theme::kFontSize), nodeRect(error_).position, colors_.error, 0.9f);
    }
  }

  template <typename TextFn>
  void centerText(SU::UIHandle handle, const Shaped& s, SU::Vec4 color, float z, TextFn& text) {
    const SU::Rect r = nodeRect(handle);
    const SU::Vec2 origin{r.position.x + (r.size.x - s.layout.size.x) * 0.5f,
                          r.position.y + (r.size.y - s.layout.lineHeight) * 0.5f};
    text(handle, s, origin, color, z);
  }

  Model& model_;
  const sui::TextAtlasSet& text_;
  Colors colors_;

  SU::LayoutTree tree_;
  SU::LayoutSceneBridge bridge_;
  SU::Input::UIEventRouter router_;
  SR::RenderExtractor extractor_;

  SU::UIHandle panelHandle_{}, title_{}, sectionNew_{}, sectionOpen_{}, hint_{}, divider_{};
  SU::UIHandle body_{}, openCard_{}, createCard_{}, openLabel_{}, modeRow_{};
  SU::UIHandle labels_[3]{}, fields_[kFieldCount]{};
  SU::UIHandle browse_[2]{}, modeBtns_[3]{}, narrativeBtn_{}, create_{}, open_{}, openLast_{}, error_{};
  static constexpr float kRecentInset = 12.f;
  SU::UIHandle recentRows_[kRecentRows]{};
  std::size_t recentCount_ = 0, recentClicked_ = 0;
  bool hasLast_ = false;
  bool stacked_ = false;   // true: abrir em cima, criar embaixo (janela estreita)
  SU::UIHandle hovered_{};
  Shaped fieldText_[kFieldCount]{};
  float scroll_[kFieldCount]{};   // deslocamento horizontal de cada campo (px)
  float lastX_ = 0.f, lastY_ = 0.f;
};

using sui::SpriteUiSdlRenderer;

// Executa um clique da tela. `browse` tem de viver mais que o dialogo de pasta.
inline void runAction(View::Action action, const View& view, Model& model, SDL_Window* window, BrowseSlot& browse, const std::string& defaultLocation) {
  switch (action) {
    case View::Action::BrowseLocation:
    case View::Action::BrowseOpen: {
      const Field f = action == View::Action::BrowseOpen ? Field::OpenPath : Field::Location;
      model.RequestBrowse(f);
      const std::string cur = model.field(f).Text();
      SDL_ShowOpenFolderDialog(onFolderPicked, &browse, window, cur.empty() ? nullptr : cur.c_str(), false);
      break;
    }
    case View::Action::Create: model.CreateProject(defaultLocation); break;
    case View::Action::Open: model.OpenPath(); break;
    case View::Action::OpenLast: model.OpenLast(); break;
    case View::Action::OpenRecent: model.OpenRecent(view.recentClicked()); break;
    case View::Action::None: break;
  }
}

// Laco da tela de inicio com SpriteUI. Retorna true quando o projeto foi criado ou aberto (model.done()).
// closed = true quando a janela foi fechada antes disso (nada foi criado).
inline bool RunStartScreen(SDL_Window* window, SDL_Renderer* renderer, Model& model,
                           const sui::TextAtlasSet& text, const std::string& defaultLocation, bool& closed) {
  // Texto digitado chega como SDL_EVENT_TEXT_INPUT so com a entrada de texto ligada.
  // este laco liga aqui e desliga ao sair para o editor decidir depois.
  struct TextInputScope {
    SDL_Window* w;
    explicit TextInputScope(SDL_Window* win) : w{win} { SDL_StartTextInput(w); }
    ~TextInputScope() { SDL_StopTextInput(w); }
  } textInput{window};
  SpriteUiSdlRenderer sdl;
  sdl.setTextSet(&text);   // glifos por tamanho: cada atlas sobe sob demanda
  model.SetDefaultLocation(defaultLocation);
  View view(model, text);
  // static: o callback do dialogo pode chegar depois que esta funcao retornou (janela fechada com o dialogo aberto).
  static BrowseSlot browse;
  FrameInput in;
  std::uint64_t frame = 0;

  while (!model.done() && !closed) {
    in.pointerPressed = false;
    in.pointerReleased = false;
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      // Modificadores do proprio evento (ev.key.mod): SDL_GetModState() le o estado no momento do poll, e
      // um Ctrl+A rapido ja foi solto nessa hora.
      const SDL_Keymod mod = ev.type == SDL_EVENT_KEY_DOWN ? static_cast<SDL_Keymod>(ev.key.mod) : SDL_KMOD_NONE;
      const bool shift = (mod & SDL_KMOD_SHIFT) != 0;
      const bool ctrl = (mod & SDL_KMOD_CTRL) != 0;
      switch (ev.type) {
        case SDL_EVENT_QUIT: closed = true; break;
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
          if (ev.window.windowID == SDL_GetWindowID(window)) closed = true;
          break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED: in.windowFocused = true; break;
        case SDL_EVENT_WINDOW_FOCUS_LOST: in.windowFocused = false; break;
        case SDL_EVENT_MOUSE_MOTION:
          in.pointerX = ev.motion.x;
          in.pointerY = ev.motion.y;
          break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
          if (ev.button.button != SDL_BUTTON_LEFT) break;
          in.pointerX = ev.button.x;
          in.pointerY = ev.button.y;
          in.pointerDown = true;
          in.pointerPressed = true;
          break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
          if (ev.button.button != SDL_BUTTON_LEFT) break;
          in.pointerX = ev.button.x;
          in.pointerY = ev.button.y;
          in.pointerDown = false;
          in.pointerReleased = true;
          break;
        case SDL_EVENT_TEXT_INPUT: model.InsertText(ev.text.text); break;
        case SDL_EVENT_KEY_DOWN: {
          const SDL_Keycode k = ev.key.key;
          if (ctrl && k == SDLK_A) { model.SelectAll(); break; }
          if (ctrl && (k == SDLK_C || k == SDLK_X)) {
            if (k == SDLK_C) model.Copy(); else model.Cut();
            if (!model.clipboardOut().empty()) SDL_SetClipboardText(model.clipboardOut().c_str());
            break;
          }
          if (ctrl && k == SDLK_V) {
            if (char* clip = SDL_GetClipboardText()) { model.Paste(clip); SDL_free(clip); }
            break;
          }
          if (ctrl && k == SDLK_Z) { model.Undo(); break; }
          switch (k) {
            case SDLK_LEFT: model.Press(Key::Left, shift); break;
            case SDLK_RIGHT: model.Press(Key::Right, shift); break;
            case SDLK_HOME: model.Press(Key::Home, shift); break;
            case SDLK_END: model.Press(Key::End, shift); break;
            case SDLK_BACKSPACE: model.Press(Key::Backspace, shift); break;
            case SDLK_DELETE: model.Press(Key::Delete, shift); break;
            case SDLK_RETURN:
            case SDLK_KP_ENTER: model.Press(Key::Enter, shift); break;
            case SDLK_TAB: model.Press(Key::Tab, shift); break;
            case SDLK_ESCAPE: model.Press(Key::Escape, shift); break;
            default: break;
          }
          break;
        }
        default: break;
      }
    }

    {
      std::lock_guard<std::mutex> lock(browse.mu);
      if (browse.ready) {
        model.CompleteBrowse(browse.path);   // vai para o campo que pediu (criar ou abrir)
        browse.ready = false;
      }
    }

    int width = 0, height = 0;
    if (!SDL_GetWindowSize(window, &width, &height)) return false;
    std::vector<View::Action> actions;
    in.frameId = ++frame;
    const SR::FramePacket packet = view.Frame(static_cast<float>(width), static_cast<float>(height), in, actions);

    for (const auto action : actions) {
      runAction(action, view, model, window, browse, defaultLocation);
    }
    if (model.done()) break;

    const auto bg = editor::theme_colors::Active().panel;   // fundo da janela segue o tema (antes: cinza fixo)
    SDL_SetRenderDrawColorFloat(renderer, bg.r, bg.g, bg.b, 1.f);
    SDL_RenderClear(renderer);
    if (!sdl.draw(renderer, packet)) return false;
    SDL_RenderPresent(renderer);
  }
  return model.done();
}

} // namespace editor::start
