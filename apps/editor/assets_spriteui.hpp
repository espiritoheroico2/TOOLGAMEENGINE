#pragma once

#include "drag_ref.hpp"
#include "ui_scrollbar.hpp"
#include "file_panel_colors.hpp"
#include "ui_style.hpp"

// Janela "Assets" feita com SpriteUI. Estado e regras: assets_model.hpp.
// Esta view so desenha e reporta cliques, digitacao e rolagem. Quem lista a pasta, cria, renomeia, apaga, importa,
// abre e salva e o host (assets_sprite_panel.hpp e main.cpp, via Action). Moldura: grip, "?" (abre a Help na secao
// Assets), titulo em negrito, minimizar e X.
//
// Limites desta primeira versao: o editor de texto so digita no fim do arquivo (sem mover o caret); os menus de
// contexto sao botoes na barra de acoes.
#include "window_palette.hpp"
#include "assets_model.hpp"
#include "i18n.hpp"
#include "spriteui_host.hpp"
#include "window_frame.hpp"

#include "SpriteUi/Input/InputRouter.hpp"
#include "SpriteUi/Layout/LayoutBridge.hpp"
#include "SpriteUi/Layout/LayoutTree.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/RenderFlags.hpp"
#include "SpriteUi/Rendering/SpriteInstanceGPU.hpp"
#include "SpriteUi/Widgets/DockInteraction.hpp"
#include "SpriteUi/Text/TextLayout.hpp"
#include "SpriteUi/Text/TruetypeAtlas.hpp"
#include "SpriteUi/Widgets/WindowFrame.hpp"
#include "SpriteUi/Widgets/WindowFramePaint.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <cstdio>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace editor::assetsui {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace ST = ToolEngine::SpriteUi::Text;
namespace SW = ToolEngine::SpriteUi::Widgets;
namespace AM = editor::assets_model;

// Medidas. A altura do painel e fixa: o layout nao mede o conteudo.
// Medidas fixas da janela Assets (margens, alturas, tamanhos de icone e de fonte, em pixels).
struct Theme {
  static constexpr float kPanelWidth = 760.f;
  static constexpr float kPadding = 16.f;
  static constexpr float kGap = 8.f;               // Q-198: grade de 4 px
  static constexpr float kRowHeight = editor::ui_type::kBarH;   // barras de botoes (migalhas, ferramentas, acoes)
  static constexpr float kFieldHeight = editor::ui_type::kBarH; // filtro e campo de nome
  static constexpr float kStatusHeight = 20.f;
  static constexpr float kButtonWidth = 140.f;     // botoes da barra de acoes (5 cabem em 728 px)
  static constexpr float kToolWidth = 118.f;
  static constexpr float kViewIconWidth = 30.f;    // botoes quadrados de lista e icones (so desenho)
  static constexpr float kUpWidth = 40.f;
  static constexpr float kCrumbWidth = 150.f;
  static constexpr std::size_t kMaxCrumbs = 4;     // migalhas visiveis (as ultimas do caminho)
  static constexpr float kListRowHeight = editor::ui_type::kRow;   // mesma linha da Hierarchy e do Scenes
  static constexpr float kIconRowHeight = 96.f;
  static constexpr float kGridHeight = static_cast<float>(AM::kIconRows) * kIconRowHeight;   // 384
  static constexpr float kIconSize = 56.f;
  static constexpr float kTextLineHeight = 20.f;
  static constexpr int kTextLines = static_cast<int>(kGridHeight / kTextLineHeight);
  static constexpr float kFontSize = 12.f;
  static constexpr float kLabelSize = 12.f;
  static constexpr float kTitleSize = editor::ui_type::kTitle;   // titulo da moldura: mesmo tamanho das outras janelas
  static constexpr float kFieldInset = 8.f;
  static constexpr float kGripWidth = 14.f;   // mesmo valor de UIWindowComponent::gripWidth
  static constexpr float kHelpSize = 18.f;    // diametro do "?"
  static constexpr float kHelpGap = 4.f;      // entre grip, "?" e titulo
  // Barras: crumbs, ferramentas e acoes (3 linhas de botoes); filtro e nome (2 campos); grade; status.
  static constexpr float kPanelHeight = 2.f * kPadding + 3.f * kRowHeight + 2.f * kFieldHeight + kGridHeight +
                                        kStatusHeight + 6.f * kGap;
  static constexpr double kDoubleClickSeconds = 0.4;
};

using Colors = editor::file_panel_colors::Colors;
inline Colors PaletteColors() { return editor::file_panel_colors::FromPalette(); }

// Cor sRGB comum -> linear pre-multiplicado do renderizador SpriteUI.
inline SU::Vec4 Srgb(float r, float g, float b, float a = 1.f) {
  return SR::SrgbStraightToLinearPremultiplied({r, g, b, a});
}


// Entrada do quadro (ponteiro, foco e relogio), ja lida do SDL pelo host.
// Entrada do quadro (ponteiro, duplo clique e foco da janela), ja lida do SDL pelo host.
struct FrameInput {
  float pointerX = 0.f, pointerY = 0.f;
  bool pointerDown = false;
  bool pointerPressed = false;
  bool pointerReleased = false;
  bool rightPressed = false;
  bool windowFocused = true;
  double timeSeconds = 0.0;   // relogio para o duplo clique
  std::uint64_t frameId = 0;
};

// Texto ja medido, com o layout para caret.
// Texto ja medido (glifos e layout) com a fatia do atlas do tamanho usado.
struct Shaped {
  std::string utf8;
  ST::TextLayoutResult layout;
  std::uint32_t slice = 1u;   // slice do atlas do tamanho (TextAtlasSet)
};

// Janela Assets (SpriteUI): navegador de pastas com migalhas, filtro, lista/grade de icones, criar/renomear/apagar, importar e editor de texto simples. So desenha e reporta Actions; o estado fica no AM::State.
class View {
 public:
  // O que o host deve fazer depois do quadro (subir pasta, importar, abrir, instanciar, apagar, salvar texto...).
  enum class Action {
    None, Up, Crumb, Import, Open, Activate, Instantiate, Assign, Confirm, Delete, Duplicate, CopyPath, SaveText, CloseText, Help, Close, NewMaterial
  };

  View(AM::State& state, const sui::TextAtlasSet& text) : state_{state}, text_{text} { buildTree(); }

  // Provedor de miniatura (opcional): dado o item, devolve true e preenche o retangulo UV (u, v, w, h) dentro do
  // atlas kMaterialSlice. Usado para os materiais (.json em Materials/); false = icone generico do tipo.
  using ThumbProvider = std::function<bool(const AM::Item&, float uv[4])>;
  void setThumbProvider(ThumbProvider p) { thumb_ = std::move(p); }

  // Calcula um quadro e devolve o pacote para desenhar. `actions` recebe o que foi pedido neste quadro.
  SR::FramePacket Frame(float windowWidth, float windowHeight, const FrameInput& in, std::vector<Action>& actions);

  // Digitacao e tecla Enter / Backspace (o host repassa o que o SDL mandou).
  void TypeText(const std::string& utf8) {
    AM::Type(state_, utf8);
    if (state_.textOpen) follow_ = true;
  }
  // Apaga o ultimo caractere (UTF-8) do campo focado (filtro, nome ou texto aberto).
  void Backspace() {
    AM::Backspace(state_);
    if (state_.textOpen) follow_ = true;
  }
  // Enter: confirma criar/renomear/apagar ou, no texto aberto, quebra a linha.
  void EnterKey();
  // Roda do mouse: move a lista (linhas) ou o texto (linhas).
  void Scroll(int rows) { state_.scroll -= rows; }

  // Resultado do ultimo clique: valido quando a acao correspondente (Activate, Crumb) aparece no quadro.
  [[nodiscard]] std::size_t pickedItem() const { return pickedItem_; }          // indice em State::items
  [[nodiscard]] std::size_t activatedItem() const { return activatedItem_; }    // duplo clique
  [[nodiscard]] const std::string& pickedCrumb() const { return pickedCrumb_; } // pasta da migalha clicada
  [[nodiscard]] static constexpr std::size_t none() { return kNone; }

  // Estado para testes e para o host.
  [[nodiscard]] SU::Rect frameRect() const { return frame_.rect(); }
  [[nodiscard]] SU::Vec2 windowPos() const { return frame_.position(); }
  // Area dada pelo dock (folha, sem a faixa de abas). nullopt: a janela flutua.
  void setDock(std::optional<SU::Rect> dock) { dock_ = dock; }
  [[nodiscard]] bool docked() const { return frame_.docked(); }
  [[nodiscard]] SU::Rect gripRect() const { return frame_.gripRect(); }
  // Redimensionar pela borda e arrastar pelo grip sao do host do dock (unico dono do ponteiro): ele usa esta moldura.
  window_frame::Frame* frameState() { return &frame_; }
  // Sai do dock na posicao `at`: a janela segue flutuante a partir dali.
  void floatAt(SU::Vec2 at) {
    dock_.reset();
    frame_.undock(at);
  }
  [[nodiscard]] bool dragging() const { return frame_.dragging(); }
  [[nodiscard]] bool minimized() const { return frame_.minimized(); }
  [[nodiscard]] const std::vector<std::size_t>& visible() const { return visible_; }
  [[nodiscard]] SU::UIHandle cellHandle(int row, int col) const { return cell_[row][col]; }
  [[nodiscard]] SU::UIHandle openHandle() const { return open_; }
  [[nodiscard]] SU::UIHandle addHandle() const { return add_; }
  [[nodiscard]] SU::UIHandle assignHandle() const { return assign_; }
  [[nodiscard]] SU::UIHandle renameHandle() const { return rename_; }
  [[nodiscard]] SU::UIHandle deleteHandle() const { return delete_; }
  [[nodiscard]] SU::UIHandle importHandle() const { return import_; }
  [[nodiscard]] SU::UIHandle newFolderHandle() const { return newFolder_; }
  [[nodiscard]] SU::UIHandle newFileHandle() const { return newFile_; }
  [[nodiscard]] SU::UIHandle listHandle() const { return list_; }
  [[nodiscard]] SU::UIHandle iconsHandle() const { return icons_; }
  [[nodiscard]] SU::UIHandle upHandle() const { return up_; }
  [[nodiscard]] SU::UIHandle crumbHandle(std::size_t i) const { return crumb_[i]; }
  [[nodiscard]] SU::UIHandle filterHandle() const { return filter_; }
  [[nodiscard]] SU::UIHandle nameHandle() const { return nameField_; }
  [[nodiscard]] SU::UIHandle confirmHandle() const { return confirm_; }
  [[nodiscard]] SU::UIHandle cancelHandle() const { return cancel_; }
  [[nodiscard]] SU::Rect helpRect() const { return helpRectNow(); }
  // Payload de arraste do item sob o ponto (quadro anterior): tipo "asset-*" e caminho; tipo vazio = nao arrastavel.
  [[nodiscard]] std::pair<std::string, std::string> dragPayloadAt(float x, float y) const;

  [[nodiscard]] SU::Rect rectOf(SU::UIHandle handle) const { return nodeRect(handle); }

  // Dica de um controle: retangulo em coordenadas de tela e texto ja traduzido.
  struct Tip {
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
    std::string text;
  };
  // Dicas do ultimo quadro, na ordem de registro (o host usa a ultima que contem o mouse: a mais "por cima").
  [[nodiscard]] const std::vector<Tip>& tips() const { return tips_; }
  void setViewportSize(float w, float h) { if (w > 0.f && h > 0.f) { winW_ = w; winH_ = h; } }
  [[nodiscard]] bool contextMenuOpen() const { return ctxOpen_; }
  [[nodiscard]] SU::Rect popupBox() const { return ctxOpen_ ? contextMenuRect() : SU::Rect{}; }

 private:
  static constexpr std::size_t kNone = static_cast<std::size_t>(-1);
  static constexpr int kMaxRows = AM::kListRows;   // linhas montadas (a grade usa as 4 primeiras)
  static constexpr int kMaxCols = AM::kIconCols;

  // Ponto dentro do retangulo (borda direita/inferior exclusiva).
  static bool inside(SU::Rect r, SU::Vec2 p) {
    return p.x >= r.position.x && p.x < r.position.x + r.size.x && p.y >= r.position.y &&
           p.y < r.position.y + r.size.y;
  }


  // "?" logo depois do grip; o titulo comeca depois dele.
  SU::Rect helpRectNow() const { return frame_.helpRect(); }

  // Botoes da moldura: X fecha, "?" pede a Help, minimizar recolhe (a propria moldura). Arraste e redimensionamento
  // nao passam por aqui: o host do dock decide o gesto e move a moldura.
  void handleFrameInput(const FrameInput& in, std::vector<Action>& actions);

  // ---------- Dicas (tooltips) ----------
  // Registra uma dica para o retangulo `r` pelo id da tabela assets_tips (traduzida pelo pacote de idioma).
  void addTip(const SU::Rect& r, const char* id);

  // Id da dica de um item da grade conforme o tipo (material = .json dentro de Materials/).
  static const char* itemTipId(const AM::Item& it);

  // Monta as dicas do quadro para todos os controles. Ordem: do fundo para o topo (o ultimo que contem o mouse vence).
  void collectTips();

  // ---------- Listas e rolagem (antes do layout) ----------
  void prepareLists();

  // Item visivel na celula (linha, coluna) da grade, ou kNone. Com o texto aberto, nenhuma celula age.
  std::size_t cellVisible(int row, int col) const;

  // Item selecionado da lista visivel, ou nullptr.
  const AM::Item* selectedItem() const;

  // Cores do tema para a moldura, o conteudo e os botoes. Chamada na montagem e em cada desenho: a paleta
  // escolhida em Configuracoes > Appearance vale no quadro seguinte.
  void applyPalette() {
    frameColors_ = editor::window_palette::Standard();
    panelColor_ = frameColors_.body;
    colors_ = PaletteColors();
  }

  // ---------- Arvore de layout ----------
  void buildTree();

  // Deixa o elemento sem clique e sem cor (so ocupa espaco no layout; o desenho e feito a mao).
  void makePassive(SU::UIHandle h);

  // Filhos de altura fixa nao encolhem (shrink = 0): sem isso o flex os reduz a zero dentro da coluna.
  static SU::FlexItem labelStyle(float height);
  // Botao com largura fixa e altura padrao.
  static SU::FlexItem buttonStyle(float width);
  // Campo de altura dada que ocupa toda a largura.
  static SU::FlexItem fieldStyle(float height);
  // Campo de altura padrao com largura fixa.
  static SU::FlexItem fieldWidthStyle(float width);
  // Area da lista/grade: ocupa a largura e a altura fixa da grade.
  static SU::FlexItem gridStyle();
  // Linha de altura fixa que ocupa toda a largura.
  static SU::FlexItem rowStyle(float height);
  // Celula: fracao da linha; com `hidden`, some (largura zero).
  static SU::FlexItem cellStyle(float fraction, bool hidden);

  // Lista (1 coluna de linhas de altura fixa) ou grade de icones (linhas altas com 6 celulas).
  void applyGridStyles();

  // Ajusta a largura do painel (a altura e fixa, ver Theme::kPanelHeight).
  void setPanelWidth(float width);

  // ---------- Texto ----------
  Shaped shape(const std::string& utf8, float size) const;

  // Texto cortado com "..." para caber em maxW.
  Shaped fitShape(const std::string& utf8, float size, float maxW) const;

  // ---------- Visuais, clique e foco ----------
  // Botao: cor normal, de hover ou apagada; so clica quando habilitado (interactable).
  void paintButton(SU::UIHandle h, bool enabled, SU::Vec4 base);

  // Botao habilitado neste quadro? (calculado em applyVisuals)
  bool isEnabled(SU::UIHandle h) const;

  // Habilita/desabilita botoes conforme selecao, modo e texto aberto, e pinta cada elemento.
  void applyVisuals();

  // Clique em um elemento: migalha, botao de acao, celula da grade (selecionar/duplo clique), foco dos campos etc.; vira Action para o host.
  void handleClick(const SU::Input::UIEvent& event, std::vector<Action>& actions);

  // Confirmar: apagar vai ao host; criar ou renomear so se o nome passa nas regras.
  void tryConfirm(std::vector<Action>& actions);

  // Retangulo calculado de um no do layout (vazio se nao existe).
  SU::Rect nodeRect(SU::UIHandle handle) const {
    const auto* el = tree_.Get(handle);
    return el ? el->node.rect : SU::Rect{};
  }

  // Moldura da SpriteUI (corpo, aba, minimizar e X), grip, "?" e titulo. Por tras dos elementos (zOrder -2).
  void addFrame(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint);

  // Conteudo: migalhas, barras, grade (icones ou lista ou texto aberto), campo de nome e status.
  // Barra de rolagem unica do editor, na direita da grade; as unidades sao linhas (a roda tambem rola em linhas).
  void addScrollbar(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint);

  // Gera os itens de desenho do conteudo: botoes, filtro, grade de itens, campo de nome e status.
  void addContent(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint);

  // Desenha o conteudo da grade: texto aberto, ou itens (icones ou lista), ou "pasta vazia".
  // Desenha a area principal: texto aberto (com linhas e cursor), mensagem de vazio ou os itens em lista/grade de icones.
  template <typename SolidFn, typename TextFn, typename ThumbFn>
  void drawGrid(SolidFn& solid, TextFn& text, ThumbFn& thumb) {
    const SU::Rect grid = nodeRect(grid_);
    if (state_.textOpen) {
      // Linhas do texto a partir da rolagem; caret no fim.
      std::vector<std::string> lines;
      std::size_t start = 0;
      for (;;) {
        const std::size_t nl = state_.text.find('\n', start);
        lines.push_back(state_.text.substr(start, nl == std::string::npos ? std::string::npos : nl - start));
        if (nl == std::string::npos) break;
        start = nl + 1;
      }
      const std::size_t first = static_cast<std::size_t>(std::max(0, state_.scroll));
      for (std::size_t i = 0; i < static_cast<std::size_t>(Theme::kTextLines) && first + i < lines.size(); ++i) {
        const Shaped s = fitShape(lines[first + i], Theme::kFontSize, grid.size.x - 2.f * Theme::kFieldInset);
        const float y = grid.position.y + 4.f + static_cast<float>(i) * Theme::kTextLineHeight;
        text(grid_, s, {grid.position.x + Theme::kFieldInset, y}, colors_.text, 0.5f);
        if (first + i + 1 == lines.size()) {   // caret logo depois da ultima linha (o texto so cresce no fim)
          const float cx = grid.position.x + Theme::kFieldInset + s.layout.size.x + 1.f;
          solid(grid_, {{cx, y}, {1.5f, Theme::kTextLineHeight - 4.f}}, colors_.caret, 0.6f);
        }
      }
      return;
    }

    if (visible_.empty() && state_.filter.empty()) {
      const Shaped s = shape(T("This folder is empty."), Theme::kLabelSize);
      text(grid_, s, {grid.position.x + Theme::kFieldInset, grid.position.y + 4.f}, colors_.textDim, 0.5f);
      return;
    }
    if (visible_.empty()) {
      const Shaped s = shape(T("No items match the filter."), Theme::kLabelSize);
      text(grid_, s, {grid.position.x + Theme::kFieldInset, grid.position.y + 4.f}, colors_.textDim, 0.5f);
      return;
    }

    for (int r = 0; r < kMaxRows; ++r) {
      for (int c = 0; c < kMaxCols; ++c) {
        const std::size_t v = cellVisible(r, c);
        if (v == kNone) continue;
        const AM::Item& it = state_.items[visible_[v]];
        const SU::UIHandle cell = cell_[r][c];
        const SU::Rect cr = nodeRect(cell);
        if (state_.iconView) {
          // Icone centralizado; nome embaixo, cortado.
          const float ix = cr.position.x + (cr.size.x - Theme::kIconSize) * 0.5f;
          const float iy = cr.position.y + 6.f;
          drawItemIcon(solid, text, thumb, cell, {{ix, iy}, {Theme::kIconSize, Theme::kIconSize}}, it, true);
          const Shaped name = fitShape(it.name, Theme::kLabelSize, cr.size.x - 8.f);
          text(cell, name, {cr.position.x + (cr.size.x - name.layout.size.x) * 0.5f, iy + Theme::kIconSize + 4.f},
               colors_.text, 0.5f);
        } else {
          // Lista: icone pequeno, nome, tipo e tamanho alinhados.
          drawItemIcon(solid, text, thumb, cell, {{cr.position.x + 8.f, cr.position.y + 5.f}, {16.f, 16.f}}, it, false);
          const Shaped name = fitShape(it.name, Theme::kLabelSize + 1.f, cr.size.x * 0.55f - 40.f);
          const float cy = cr.position.y + (cr.size.y - name.layout.lineHeight) * 0.5f;
          text(cell, name, {cr.position.x + 32.f, cy}, colors_.text, 0.5f);
          const Shaped kind = shape(T(kindLabel(it.kind)), Theme::kLabelSize);
          text(cell, kind, {cr.position.x + cr.size.x * 0.6f, cy}, colors_.textDim, 0.5f);
          if (!it.dir) {
            char buf[32];
            std::snprintf(buf, sizeof buf, "%.1f KB", static_cast<double>(it.size) / 1024.0);
            const Shaped size = shape(buf, Theme::kLabelSize);
            text(cell, size, {cr.position.x + cr.size.x * 0.85f, cy}, colors_.textDim, 0.5f);
          }
        }
      }
    }
  }

  // Icone de um item: miniatura do material se o provedor tem uma; senao o icone generico do tipo.
  template <typename SolidFn, typename TextFn, typename ThumbFn>
  void drawItemIcon(SolidFn& solid, TextFn& text, ThumbFn& thumb, SU::UIHandle owner, SU::Rect r, const AM::Item& it, bool withTag) {
    float uv[4];
    if (!it.dir && thumb_ && thumb_(it, uv)) {
      thumb(owner, r, uv, 0.45f);
      return;
    }
    // Icone proprio por tipo (nota musical p/ som, figura correndo p/ animacao): so na grade (icone grande),
    // na lista de 16px fica o bloco simples como antes. Animacao vem da extensao porque o AssetKind nao a distingue.
    if (!it.dir && r.size.x >= 40.f) {
      if (it.kind == AssetKind::Audio) { drawAudioIcon(solid, owner, r); return; }
      if (it.kind == AssetKind::Sprite || isAnimExt(it.rel)) { drawAnimIcon(solid, owner, r); return; }
    }
    drawIcon(solid, text, owner, r, it.kind, it.dir, withTag);
  }

  // .toolanim pela extensao (o AssetKind cai em Text/generico, por isso detectamos pelo nome).
  static bool isAnimExt(const std::string& rel) {
    return rel.size() > 9 && rel.compare(rel.size() - 9, 9, ".toolanim") == 0;
  }

  // Nota musical (colcheia) feita so de retangulos: cabeca, haste e bandeira. Cor = verde do audio.
  template <typename SolidFn>
  void drawAudioIcon(SolidFn& solid, SU::UIHandle owner, SU::Rect r) {
    solid(owner, r, Srgb(0.431f, 0.784f, 0.510f), 0.45f);
    const float x = r.position.x, y = r.position.y, w = r.size.x, h = r.size.y;
    solid(owner, {{x + 0.30f * w, y + 0.58f * h}, {0.22f * w, 0.20f * h}}, colors_.ink, 0.46f);  // cabeca
    solid(owner, {{x + 0.48f * w, y + 0.26f * h}, {0.06f * w, 0.44f * h}}, colors_.ink, 0.46f);  // haste
    solid(owner, {{x + 0.48f * w, y + 0.26f * h}, {0.20f * w, 0.08f * h}}, colors_.ink, 0.46f);  // bandeira
  }

  // Figura correndo (boneco) so de retangulos: cabeca, tronco, pernas abertas e braco. Cor = laranja da animacao.
  template <typename SolidFn>
  void drawAnimIcon(SolidFn& solid, SU::UIHandle owner, SU::Rect r) {
    solid(owner, r, Srgb(0.902f, 0.584f, 0.235f), 0.45f);
    const float x = r.position.x, y = r.position.y, w = r.size.x, h = r.size.y;
    solid(owner, {{x + 0.42f * w, y + 0.12f * h}, {0.16f * w, 0.15f * h}}, colors_.ink, 0.46f);  // cabeca
    solid(owner, {{x + 0.45f * w, y + 0.27f * h}, {0.10f * w, 0.28f * h}}, colors_.ink, 0.46f);  // tronco
    solid(owner, {{x + 0.30f * w, y + 0.52f * h}, {0.17f * w, 0.07f * h}}, colors_.ink, 0.46f);  // perna de tras (recuada)
    solid(owner, {{x + 0.53f * w, y + 0.52f * h}, {0.07f * w, 0.28f * h}}, colors_.ink, 0.46f);  // perna da frente
    solid(owner, {{x + 0.55f * w, y + 0.30f * h}, {0.16f * w, 0.06f * h}}, colors_.ink, 0.46f);  // braco adiantado
  }

  // Icone do tipo: pasta (aba + corpo) ou bloco colorido com a sigla do tipo (3D, SND, SCN, IMG, TXT).
  // Desenha o icone de um item: pasta amarela ou ficha do tipo de arquivo (com a etiqueta do tipo se withTag).
  template <typename SolidFn, typename TextFn>
  void drawIcon(SolidFn& solid, TextFn& text, SU::UIHandle owner, SU::Rect r, AssetKind kind, bool dir, bool withTag) {
    if (dir || kind == AssetKind::Folder) {
      const SU::Vec4 fill = Srgb(0.871f, 0.667f, 0.235f);
      solid(owner, {r.position, {r.size.x * 0.4f, r.size.y * 0.22f}}, fill, 0.45f);
      solid(owner, {{r.position.x, r.position.y + r.size.y * 0.18f}, {r.size.x, r.size.y * 0.82f}}, fill, 0.45f);
      return;
    }
    SU::Vec4 fill = Srgb(0.430f, 0.430f, 0.470f);
    const char* tag = "";
    switch (kind) {
      case AssetKind::Model: fill = Srgb(0.353f, 0.588f, 0.902f); tag = "3D"; break;
      case AssetKind::Audio: fill = Srgb(0.431f, 0.784f, 0.510f); tag = "SND"; break;
      case AssetKind::Scene: fill = Srgb(0.745f, 0.431f, 0.863f); tag = "SCN"; break;
      case AssetKind::Image: fill = Srgb(0.902f, 0.471f, 0.471f); tag = "IMG"; break;
      case AssetKind::Text: fill = Srgb(0.667f, 0.667f, 0.706f); tag = "TXT"; break;
      default: break;
    }
    solid(owner, r, fill, 0.45f);
    if (withTag && tag[0] != '\0') {
      const Shaped s = shape(tag, Theme::kLabelSize);
      text(owner, s, {r.position.x + (r.size.x - s.layout.size.x) * 0.5f, r.position.y + (r.size.y - s.layout.lineHeight) * 0.5f},
           colors_.ink, 0.46f);
    }
  }

  // Etiqueta curta do tipo de asset (mostrada no icone e na coluna de tipo).
  static const char* kindLabel(AssetKind k);

  AM::State& state_;
  const sui::TextAtlasSet& text_;
  ThumbProvider thumb_;   // miniaturas de material (opcional; ver setThumbProvider)
  Colors colors_;
  SU::Vec4 panelColor_{};

  SU::LayoutTree tree_;
  SU::LayoutSceneBridge bridge_;
  SU::Input::UIEventRouter router_;
  SR::RenderExtractor extractor_;

  SU::UIHandle panelHandle_{}, up_{}, crumb_[Theme::kMaxCrumbs]{}, import_{}, newFolder_{}, newFile_{}, newMaterial_{}, list_{}, icons_{};
  ui_scrollbar::Scrollbar bar_;
  SU::UIHandle filter_{}, grid_{}, row_[kMaxRows]{}, cell_[kMaxRows][kMaxCols]{};
  SU::UIHandle open_{}, add_{}, assign_{}, rename_{}, delete_{}, nameField_{}, confirm_{}, cancel_{}, status_{};
  SU::UIHandle hovered_{}, lastCell_{};
  std::vector<std::size_t> visible_;
  std::vector<AM::Crumb> crumbs_;
  std::size_t crumbFirst_ = 0;
  std::vector<std::pair<SU::UIHandle, bool>> enabled_;
  std::vector<Tip> tips_;   // dicas do quadro atual (ver collectTips)
  std::size_t pickedItem_ = kNone;
  std::size_t activatedItem_ = kNone;
  std::string pickedCrumb_;
  bool pendingConfirm_ = false;
  bool follow_ = false;
  double now_ = 0.0;
  double lastClickTime_ = -1e9;
  float lastX_ = 0.f, lastY_ = 0.f;

  // Menu de contexto (botao direito em um arquivo/pasta): Open, Rename, Duplicate, Copy path, Delete.
  SU::Rect contextMenuRect() const;
  void addContextMenu(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint, float mx, float my);

  // Moldura: cores (SpriteUI, definidas em buildTree) e geometria padrao (window_frame::Frame).
  bool ctxOpen_ = false;
  SU::Vec2 ctxPos_{};
  float winW_ = 1280.f, winH_ = 720.f;
  SW::WindowFrameColors frameColors_{};
  window_frame::Frame frame_;
  std::optional<SU::Rect> dock_;
};

}  // namespace editor::assetsui
