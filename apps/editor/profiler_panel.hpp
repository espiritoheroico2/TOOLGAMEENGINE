#pragma once

// Conteudo do Profiler feito com SpriteUI e hospedado na janela dockavel do editor.
//
// O que aparece vem do modelo (profiler_model.hpp): ele decide as linhas, os numeros, a escala dos graficos e a
// taxa de atualizacao. Este arquivo so faz layout, medida de texto e retangulos.
//
// Como funciona:
//   refresh(): roda o modelo e reconstroi o conteudo em coordenadas locais da lista (retangulos e textos ja
//              medidos). So e chamado quando due() diz que o proximo refresh chegou (4 vezes por segundo).
//   draw():    usa a area da janela hospedeira, aplica a rolagem e desenha com o SpriteUiSdlRenderer.
//              Por quadro nada e medido de novo: so os itens guardados sao deslocados.
//
// Layout: a janela hospedeira fornece titulo, docking, resize e fechamento; o conteudo tem rolagem propria.
// Ligacao com o SDL: spriteui_host.hpp (SpriteUiSdlRenderer, LoadTextAtlas). Fonte: assets/fonts/Xmind-Regular.ttf.
// Padrao de uso da SpriteUI: start_screen_spriteui.hpp (LayoutTree para os nos com clique; addDecorations para texto e retangulos).
//
// A roda sobre o conteudo rola a lista.
#include "window_palette.hpp"
#include "theme_colors.hpp"
#include "i18n.hpp"
#include "profiler.hpp"
#include "profiler_export.hpp"
#include "profiler_model.hpp"
#include "ui_scrollbar.hpp"
#include "spriteui_host.hpp"

#include "SpriteUi/Layout/LayoutBridge.hpp"
#include "SpriteUi/Layout/LayoutTree.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/SpriteInstanceGPU.hpp"
#include "SpriteUi/Text/TextLayout.hpp"
#include "SpriteUi/Text/TruetypeAtlas.hpp"
#include "SpriteUi/Widgets/WindowFrame.hpp"
#include "SpriteUi/Widgets/WindowFramePaint.hpp"
#include "window_frame.hpp"
#include "window_help_icon.hpp"
#include "text_atlas_set.hpp"

#include <optional>
#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace editor::profiler_panel {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace ST = ToolEngine::SpriteUi::Text;
namespace pm = editor::profiler_model;
namespace SW = ToolEngine::SpriteUi::Widgets;
namespace wf = editor::window_frame;

// Medidas fixas da janela (alturas, larguras, fontes e margens, em pixels logicos).
struct Theme {
  static constexpr float kToolbarH = editor::ui_type::kBarH;        // barra do topo: botao Exportar e status
  static constexpr float kBtnH = editor::ui_type::kControlH;
  static constexpr float kBtnPad = 12.f;
  static constexpr float kWidth = 420.f;          // largura inicial recomendada (px)
  static constexpr float kPad = sui::kPanelPadding; // margem lateral do conteudo
  static constexpr float kScrollLane = 12.f;      // reserva a direita da lista para a barra de rolagem
  // Q-198: escala unica do editor (ui_type). A "Prioridade" nao tem mais tamanhos proprios: so o peso muda (negrito).
  static constexpr float kHeadingFont = editor::ui_type::kTitle;
  static constexpr float kFont = editor::ui_type::kBody;
  static constexpr float kSmallFont = editor::ui_type::kCaption;
  static constexpr float kEmphasisFont = editor::ui_type::kTitle;      // Prioridade: valores principais (era 17)
  static constexpr float kEmphasisHeading = editor::ui_type::kTitle;   // Prioridade: titulo da secao (era 19)
  static constexpr float kLabelW = 170.f;         // Bar: largura do rotulo antes da barra
  static constexpr float kBarValueW = 64.f;       // Bar: largura reservada ao valor
  static constexpr float kBarH = 8.f;
  static constexpr float kGraphH = 56.f;
  static constexpr float kGap = 8.f;   // entre blocos (grade de 4)
  static constexpr float kWheelStep = 48.f;       // px por passo da roda do mouse
};

// Cor sRGB comum -> formato linear pre-multiplicado que o renderizador SpriteUI espera.
inline SU::Vec4 Srgb(float r, float g, float b, float a = 1.f) {
  return SR::SrgbStraightToLinearPremultiplied({r, g, b, a});
}

inline SU::Vec4 FromRgb(const editor::palette::Rgb& c) { return Srgb(c.r, c.g, c.b, c.a); }

// Cores da paleta em uso (theme_colors.hpp), refeitas a cada quadro em draw(). graphB (laranja da CPU) fica fixo:
// e a segunda serie do grafico e precisa contrastar com a primeira em qualquer tema.
struct Colors {
  SU::Vec4 panel, text, textDim, heading, divider, track, barFill, graphBg, graphA, scroll, btn, btnPressed, btnDisabled;
  SU::Vec4 hairline, graphNow;   // Q-198: grade do grafico e a coluna mais recente
  SU::Vec4 graphB = Srgb(0.95f, 0.62f, 0.25f);    // grafico 1: trabalho da CPU
  Colors() {
    const editor::theme_colors::Colors t = editor::theme_colors::Active();
    panel = FromRgb(editor::theme_colors::WithAlpha(t.panel, 0.97f));
    text = FromRgb(t.text);
    textDim = FromRgb(t.textDim);
    heading = FromRgb(t.heading);
    divider = FromRgb(t.hairline);
    hairline = FromRgb(t.hairline);
    track = FromRgb(t.btn);
    barFill = FromRgb(t.accent);
    graphBg = FromRgb(t.field);
    graphA = FromRgb(palette::mixRgb(t.surface, t.accent, 0.80f));   // grafico 0: tempo de quadro (o momento de destaque do Profiler)
    graphNow = FromRgb(palette::mixRgb(t.accent, t.text, 0.35f));    // coluna do quadro mais recente: um passo mais clara
    scroll = FromRgb(t.scroll);
    btn = FromRgb(t.btn);
    btnPressed = FromRgb(t.btnPressed);
    btnDisabled = FromRgb(palette::mixRgb(t.panel, t.surface, 0.5f));
  }
};

// Um retangulo ou um texto ja medido, em coordenadas locais da lista (sem rolagem).
struct Prim {
  enum class Kind : std::uint8_t { Solid, Text };
  Kind kind = Kind::Solid;
  float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
  SU::Vec4 color{};
  float z = 0.f;
  std::uint32_t text = 0;   // Text: indice em texts_
  std::uint32_t slice = 1u; // Text: textureSlice do atlas do tamanho do texto
};

// Janela Profiler: mostra as metricas do modelo (tempo de quadro, CPU/GPU, memoria...) em lista rolavel com barras e graficos, e exporta uma amostra para .md. So reconstroi o conteudo a cada refresh().
class ProfilerPanel {
 public:
  // `sdl` e o renderizador compartilhado das janelas SpriteUI (o atlas ja foi enviado por quem o criou).
  ProfilerPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : text_{text}, sdl_{sdl} {
    buildTree();
    // Moldura: mesmo visual do Console (corpo navy, aba de 30 px).
  }
  ProfilerPanel(const ProfilerPanel&) = delete;
  ProfilerPanel& operator=(const ProfilerPanel&) = delete;

  // true quando o proximo refresh ja deve acontecer (ou nunca aconteceu).
  bool due(double nowSec) const { return model_.due(nowSec); }

  // Roda o modelo e reconstroi o conteudo. Chamar so quando due() for true: entre dois refreshes nada muda.
  void refresh(double nowSec, const editor::FrameProfiler& prof, const pm::Extras& extras) {
    model_.refresh(nowSec, prof, prof.sys.get(), extras, [](const char* s) { return T(s); });
    latestRenderStats_ = extras.renderStats;
    rebuild();
  }

  bool exporting() const { return exporting_; }
  const std::string& exportStatus() const { return exportStatus_; }

  // Inicia a coleta de 5 amostras para o arquivo de exportacao (ignora se ja coletando).
  void beginExport(double nowSec) {
    if (exporting_) return;
    exportSamples_.clear();
    exportStart_ = nowSec;
    exportSchedule_.start(nowSec);
    exporting_ = true;
    exportStatus_ = "Collecting Profiler data (0/5)";
  }

  // Chamada todo quadro: quando a proxima amostra vence, captura; ao completar as 5, grava o arquivo.
  void tickExport(double nowSec) {
    if (!exporting_ || !exportSchedule_.due(nowSec)) return;
    exportSamples_.push_back(profiler_export::Capture(model_, nowSec - exportStart_, latestRenderStats_));
    if (!exportSchedule_.record(nowSec)) {
      exportStatus_ = "Collecting Profiler data (" + std::to_string(exportSchedule_.sampleCount()) + "/5)";
      return;
    }
    saveExport();
  }

  // Moldura (X fecha, grip arrasta), botao Exportar e roda sobre a lista. Devolve true quando consumiu o evento.
  // Area dada pelo dock (folha, sem a faixa de abas). nullopt: a janela flutua na posicao em que estava.
  void setDock(std::optional<SU::Rect> dock) { dock_ = dock; }
  [[nodiscard]] bool docked() const { return frame_.docked(); }
  [[nodiscard]] SU::Rect frameRect() const { return frame_.rect(); }
  [[nodiscard]] SU::Rect gripRect() const { return frame_.gripRect(); }
  // Moldura de posicao e tamanho: o host do dock a usa para redimensionar pelas bordas.
  window_frame::Frame* frameState() { return &frame_; }
  // Tira a janela do dock e a coloca flutuando no ponto dado.
  void floatAt(SU::Vec2 at) {
    dock_.reset();
    frame_.undock(at);
  }

  // Mouse na moldura, barra de rolagem, botao Exportar e roda sobre a lista. true = consumiu o evento.
  bool handleEvent(const SDL_Event& e, bool visible) {
    if (!visible) return false;
    switch (e.type) {
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button != SDL_BUTTON_LEFT) return false;
        if (frameDown(e.button.x, e.button.y)) return true;
        if (bar_.pointerDown(e.button.x, e.button.y, scroll_)) {
          scroll_ = ui_scrollbar::clampScroll(scroll_, contentH_, viewportH_);
          return true;
        }
        if (!exporting_ && insideRect(exportBox_, e.button.x, e.button.y)) {
          exportPressed_ = true;
          return true;
        }
        return false;
      case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.button == SDL_BUTTON_LEFT && bar_.pointerUp()) return true;
        if (e.button.button == SDL_BUTTON_LEFT && exportPressed_) {
          exportPressed_ = false;
          if (insideRect(exportBox_, e.button.x, e.button.y)) exportRequested_ = true;
        }
        return false;
      case SDL_EVENT_MOUSE_MOTION:
        if (bar_.pointerMove(e.motion.x, e.motion.y, scroll_)) scroll_ = ui_scrollbar::clampScroll(scroll_, contentH_, viewportH_);
        return bar_.dragging();   // o arraste do polegar segue com o mouse fora do painel
      case SDL_EVENT_MOUSE_WHEEL:
        if (!contains(e.wheel.mouse_x, e.wheel.mouse_y)) return false;
        scroll_ = std::clamp(scroll_ - e.wheel.y * Theme::kWheelStep, 0.f, maxScroll_);
        return true;
      default:
        return false;
    }
  }

  // Pedidos da moldura e do botao, lidos e zerados pelo host.
  bool consumeClose() {
    const bool v = closeRequested_;
    closeRequested_ = false;
    return v;
  }
  // "?" da moldura: o host abre a Help na secao do Profiler.
  bool consumeHelp() {
    const bool v = helpRequested_;
    helpRequested_ = false;
    return v;
  }
  // Le e zera o pedido de exportacao (botao Exportar clicado).
  bool consumeExportRequest() {
    const bool v = exportRequested_;
    exportRequested_ = false;
    return v;
  }

  // Desenha a janela: moldura, barra do topo e a lista (rolagem). Retorna false so em falha do SDL.
  bool draw(SDL_Renderer* renderer, SDL_Window* window) {
    if (!renderer || !window) return false;
    if (const unsigned long long sig = editor::theme_colors::Signature(); sig != themeSig_) {   // tema novo: cores e conteudo guardado
      themeSig_ = sig;
      colors_ = Colors{};
      if (contentWidth_ > 0.f) rebuild();
    }
    int winW = 0, winH = 0;
    SDL_GetWindowSize(window, &winW, &winH);
    if (winW <= 0 || winH <= 0) {
      hasPacket_ = false;
      return true;
    }
    // Primeira posicao: canto inferior esquerdo, com a largura de antes (420 px). O Console nasce no centro.
    frame_.placeIn(static_cast<float>(winW), static_cast<float>(winH), dock_, Theme::kWidth, wf::Metrics::kHeight, 16.f);
    const SU::Rect content = frame_.content();
    const SU::Rect area{{content.position.x, content.position.y + Theme::kToolbarH},
                        {content.size.x, std::max(0.f, content.size.y - Theme::kToolbarH)}};
    if (area.size.x <= 0.f || area.size.y <= 0.f) {
      hasPacket_ = false;
      return true;
    }

    const float panelW = area.size.x;
    const float panelH = area.size.y;
    const float panelX = area.position.x;
    const float panelY = area.position.y;
    if (std::abs(panelW - contentWidth_) > 0.5f) {
      contentWidth_ = panelW;
      rebuild();
    }
    viewportH_ = panelH;
    maxScroll_ = std::max(0.f, contentH_ - viewportH_);
    scroll_ = std::clamp(scroll_, 0.f, maxScroll_);
    if (model_.rowCount() > 0 &&
        ((scroll_ < builtWinTop_ + 40.f && builtWinTop_ > 0.f) ||
         (scroll_ + viewportH_ > builtWinBot_ - 40.f && builtWinBot_ < contentH_))) {
      rebuild();
    }
    panelBounds_ = {panelX, panelY, panelW, panelH};
    setSize(panel_, panelW, panelH);
    tree_.Layout({{panelX, panelY}, {panelW, panelH}});

    auto scene = bridge_.Extract(tree_);

    // Conteudo: retangulos e textos guardados, deslocados pela rolagem e recortados na lista.
    hasPacket_ = false;
    if (!scene.clipHierarchy.valid) return true;
    std::vector<SR::ClipRectGPU> clips = scene.clipHierarchy.effectiveRects;
    const SU::Rect list = nodeRect(list_);
    clips.push_back({list.position.x, list.position.y, list.position.x + list.size.x, list.position.y + list.size.y});
    const auto listClip = static_cast<std::uint32_t>(clips.size() - 1);
    std::vector<SR::UIRenderItem> extra;
    appendContent(extra, list, listClip);
    appendFrameDecorations(extra, listClip);
    appendWindow(extra, content);
    scene.renderItems.insert(scene.renderItems.end(), extra.begin(), extra.end());
    packet_ = extractor_.Build(++frameId_, scene.renderItems, nullptr, clips);
    hasPacket_ = SR::IsFramePacketValid(packet_);
    return sdl_.draw(renderer, packet_);
  }

  // Estado para teste.
  [[nodiscard]] float scroll() const { return scroll_; }
  [[nodiscard]] float contentHeight() const { return contentH_; }
  [[nodiscard]] bool hasPacket() const { return hasPacket_; }

 private:
  // ---------- Moldura, barra do topo e botao (por quadro) ----------
  bool frameDown(float x, float y) {
    const wf::Event ev = frame_.buttonAt({x, y});
    if (ev == wf::Event::Close) closeRequested_ = true;
    if (ev == wf::Event::Help) helpRequested_ = true;
    return ev != wf::Event::None;
  }

  // Ponto dentro do retangulo (borda direita/inferior exclusiva).
  static bool insideRect(SU::Rect r, float x, float y) {
    return x >= r.position.x && y >= r.position.y && x < r.position.x + r.size.x && y < r.position.y + r.size.y;
  }

  // Texto de uma linha, centrado em yMid, para a moldura e a barra (fora da lista: nao rola).
  void textItem(std::vector<SR::UIRenderItem>& out, std::uint64_t& paint, float x, float yMid, const std::string& s, float size,
                SU::Vec4 color, float maxW) {
    if (s.empty() || maxW <= 0.f) return;
    const sui::TextAtlasSet::LinePtr line = layoutOf(fit(s, size, maxW), size);
    const ST::TextLayoutResult& lay = *line;
    SU::UILayoutRect box;
    box.resolvedPosition = {x, yMid - lay.lineHeight * 0.5f};
    box.resolvedSize = {lay.size.x, lay.size.y};
    auto items = ST::GenerateTextRenderItems(lay, box, color, text_.sliceFor(size), SR::NoClipIndex, 0.95f, paint, panel_, 0u);
    paint += items.size() + 1;
    out.insert(out.end(), items.begin(), items.end());
  }

  // Moldura SpriteUI (corpo, aba, X), titulo, grip e barra do topo com o botao Exportar e o status.
  void appendWindow(std::vector<SR::UIRenderItem>& out, const SU::Rect& content) {
    std::uint64_t paint = 100000;
    SW::WindowFrameState state;
    state.active = true;
    state.dragging = frame_.dragging();
    state.docked = frame_.docked();
    frameColors_ = editor::window_palette::Standard();
    auto frameItems = SW::BuildWindowFrameItems(panel_, frame_.rect(), frame_.metrics(), state, frameColors_, -2.f, paint);
    paint += frameItems.size() + 1;
    out.insert(out.end(), frameItems.begin(), frameItems.end());

    // "?" (circulo) logo depois do grip; o nome em negrito (duas passadas, 0,7 px), como o Console.
    const SU::Rect title = frame_.titleRect();
    const SU::Rect help = frame_.helpRect();
    auto helpItems = window_help_icon::BuildCircleItems(panel_, help, window_help_icon::Bubble(help), -1.9f, paint);
    out.insert(out.end(), helpItems.begin(), helpItems.end());
    const ST::TextLayoutResult& qLay = *layoutOf("?", Theme::kFont);
    const SU::Vec2 qo = window_help_icon::GlyphOrigin(help, qLay);
    textItem(out, paint, qo.x, qo.y + qLay.lineHeight * 0.5f, "?", Theme::kFont, colors_.text, help.size.x);
    const float titleX = frame_.titleTextX();
    const float titleW = title.position.x + title.size.x - titleX;
    textItem(out, paint, titleX, title.position.y + title.size.y * 0.5f, T("Profiler"), editor::ui_type::kTitle, colors_.text, titleW);
    textItem(out, paint, titleX + 0.7f, title.position.y + title.size.y * 0.5f, T("Profiler"), editor::ui_type::kTitle, colors_.text, titleW);

    // Grip: 2 colunas x 3 pontos, no centro do icone.
    const SU::Rect grip = frame_.gripRect();
    const float cx = grip.position.x + grip.size.x * 0.5f, cy = grip.position.y + grip.size.y * 0.5f;
    for (int c = 0; c < 2; ++c) {
      for (int r = 0; r < 3; ++r) {
        out.push_back(solidItem(cx - 3.f + 4.f * static_cast<float>(c), cy - 4.f + 4.f * static_cast<float>(r), 2.f, 2.f,
                                colors_.textDim, 0.95f, SR::NoClipIndex, paint++));
      }
    }

    // Barra do topo: botao Exportar (apagado enquanto exporta) e o status ao lado.
    const float barY = content.position.y;
    const std::string label = T("Export data");
    const float labelW = layoutOf(label, Theme::kFont)->size.x;
    const float btnW = labelW + 2.f * Theme::kBtnPad;
    exportBox_ = SU::Rect{{content.position.x + Theme::kPad * 0.5f, barY + (Theme::kToolbarH - Theme::kBtnH) * 0.5f},
                          {btnW, Theme::kBtnH}};
    const SU::Vec4 fill = exporting_ ? colors_.btnDisabled : (exportPressed_ ? colors_.btnPressed : colors_.btn);
    out.push_back(solidItem(exportBox_.position.x, exportBox_.position.y, btnW, Theme::kBtnH, fill, 0.2f, SR::NoClipIndex, paint++));
    textItem(out, paint, exportBox_.position.x + Theme::kBtnPad, barY + Theme::kToolbarH * 0.5f, label, Theme::kFont,
             exporting_ ? colors_.textDim : colors_.text, labelW);
    if (!exportStatus_.empty()) {
      const float sx = exportBox_.position.x + btnW + 12.f;
      const float right = content.position.x + content.size.x - Theme::kPad * 0.5f;
      textItem(out, paint, sx, barY + Theme::kToolbarH * 0.5f, exportStatus_, Theme::kFont, colors_.textDim, right - sx);
    }
  }

  // ---------- Arvore de layout: painel e lista ----------
  void buildTree() {
    SU::FlexItem panel;
    panel.width = {SU::SizeMode::Fixed, Theme::kWidth};
    panel.height = {SU::SizeMode::Fixed, 1.f};
    panel.direction = SU::LayoutDirection::Column;
    panel.alignItems = SU::AlignItems::Stretch;
    panel_ = tree_.Create({}, panel);

    SU::FlexItem list;
    list.width = {SU::SizeMode::Percent, 1.f};
    list.height = {SU::SizeMode::Flex, 1.f};
    list.grow = 1.f;
    list.shrink = 0.f;
    list_ = tree_.Create(panel_, list);

    SU::ElementVisual panelVisual;
    panelVisual.tintPremultipliedLinear = colors_.panel;
    panelVisual.interactable = false;
    panelVisual.clipOverflow = true;
    bridge_.SetVisual(panel_, panelVisual);
    builtWidth_ = Theme::kWidth;
  }

  // Define largura e altura (px) de um no da arvore de layout.
  void setSize(SU::UIHandle handle, float width, float height) {
    auto* element = tree_.Get(handle);
    if (!element) return;
    SU::FlexItem style = element->node.style;
    style.width.value = width;
    style.height.value = height;
    tree_.SetStyle(handle, style);
  }

  // Ponto dentro da janela.
  bool contains(float x, float y) const {
    return x >= panelBounds_.x && y >= panelBounds_.y && x < panelBounds_.x + panelBounds_.w && y < panelBounds_.y + panelBounds_.h;
  }

  // Retangulo calculado de um no do layout (vazio se o no nao existe).
  SU::Rect nodeRect(SU::UIHandle handle) const {
    const auto* el = tree_.Get(handle);
    return el ? el->node.rect : SU::Rect{};
  }

  // ---------- Texto: medida e corte (so no refresh) ----------
  // So os numeros que mudaram sao medidos: os rotulos vem do cache do conjunto de atlas.
  sui::TextAtlasSet::LinePtr layoutOf(const std::string& utf8, float size) const { return text_.line(utf8, size); }

  // Corta o texto com "..." para caber em maxW. Estima pela proporcao, entao mede poucas vezes.
  std::string fit(const std::string& s, float size, float maxW) const {
    const float full = layoutOf(s, size)->size.x;
    if (full <= maxW) return s;
    std::size_t cut = static_cast<std::size_t>(std::floor(static_cast<float>(s.size()) * maxW / std::max(1.f, full)));
    cut = std::min(cut, s.size());
    while (cut > 0) {
      while (cut > 0 && cut < s.size() && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) --cut;   // nao corta no meio de um UTF-8
      const std::string cand = s.substr(0, cut) + "...";
      if (layoutOf(cand, size)->size.x <= maxW) return cand;
      --cut;
    }
    return "...";
  }

  // Negrito simulado (nao ha fonte em negrito nos assets): o mesmo texto desenhado de novo, 0,7 px ao lado.
  float addBold(float x, float y, const std::string& s, float size, SU::Vec4 color, float maxW, bool alignRight = false) {
    if (s.empty() || maxW <= 0.f) return 0.f;
    const std::string shown = fit(s, size, maxW);
    sui::TextAtlasSet::LinePtr lay = layoutOf(shown, size);
    const float w = lay->size.x;
    const float px = alignRight ? x - w : x;
    const float h = lay->lineHeight;
    const std::uint32_t textIdx = static_cast<std::uint32_t>(texts_.size());
    const std::uint32_t slice = text_.sliceFor(size);
    texts_.push_back(std::move(lay));
    for (const float dx : {0.f, 0.7f}) {
      Prim p;
      p.kind = Prim::Kind::Text;
      p.x = px + dx;
      p.y = y;
      p.w = w;
      p.h = h;
      p.color = color;
      p.z = 0.9f;
      p.text = textIdx;
      p.slice = slice;
      prims_.push_back(p);
    }
    return w;
  }

  // Texto de largura limitada, medido e guardado. Retorna a largura desenhada (para alinhar o que vem depois).
  float addText(float x, float y, const std::string& s, float size, SU::Vec4 color, float maxW, bool alignRight = false) {
    if (s.empty() || maxW <= 0.f) return 0.f;
    const std::string shown = fit(s, size, maxW);
    sui::TextAtlasSet::LinePtr lay = layoutOf(shown, size);
    const float w = lay->size.x;
    Prim p;
    p.kind = Prim::Kind::Text;
    p.x = alignRight ? x - w : x;
    p.y = y;
    p.w = w;
    p.h = lay->lineHeight;
    p.color = color;
    p.z = 0.9f;
    p.text = static_cast<std::uint32_t>(texts_.size());
    p.slice = text_.sliceFor(size);
    texts_.push_back(std::move(lay));
    prims_.push_back(p);
    return w;
  }

  // Acrescenta um retangulo de cor a lista de primitivas (ignora tamanho vazio).
  void addSolid(float x, float y, float w, float h, SU::Vec4 color, float z) {
    if (w <= 0.f || h <= 0.f) return;
    Prim p;
    p.kind = Prim::Kind::Solid;
    p.x = x;
    p.y = y;
    p.w = w;
    p.h = h;
    p.color = color;
    p.z = z;
    prims_.push_back(p);
  }

  float lineHeight(float size) const { return layoutOf("Ag", size)->lineHeight; }

  // Texto sem espacos nas pontas (vazio se so tinha espacos).
  static std::string trimmed(const char* s) {
    std::string out = s ? s : "";
    const auto first = out.find_first_not_of(' ');
    if (first == std::string::npos) return "";
    const auto last = out.find_last_not_of(' ');
    return out.substr(first, last - first + 1);
  }

  // ---------- Conteudo: uma passada pelas linhas do modelo ----------
  void rebuild() {
    prims_.clear();
    texts_.clear();
    const float x0 = Theme::kPad;
    const float inner = std::max(0.f, contentWidth_ - 2.f * Theme::kPad - Theme::kScrollLane);
    const float x1 = x0 + inner;
    const float lhFont = lineHeight(Theme::kFont);
    const float lhSmall = lineHeight(Theme::kSmallFont);
    const float rowH = lhFont + 4.f;
    const float winTop = std::max(0.f, scroll_ - 160.f);
    const float winBot = scroll_ + std::max(viewportH_, 400.f) + 160.f;
    float y = Theme::kPad * 0.5f;

    for (int i = 0; i < model_.rowCount(); ++i) {
      const pm::Row& r = model_.row(i);
      float rowEnd = y;
      switch (r.kind) {
        case pm::RowKind::Gap:
          rowEnd = y + Theme::kGap;
          break;
        case pm::RowKind::Heading:
          rowEnd = y + Theme::kGap + lineHeight(r.emphasis ? Theme::kEmphasisHeading : Theme::kHeadingFont) + 3.f + 6.f;
          break;
        case pm::RowKind::Text:
        case pm::RowKind::Bar:
          rowEnd = y + rowH;
          break;
        case pm::RowKind::Graph:
          rowEnd = y + lhSmall + 4.f + Theme::kGraphH + 6.f;
          break;
        case pm::RowKind::Cells: {
          const int n = r.cellCount;
          if (n == 1 && r.cells[0].valueWidth == 0) rowEnd = y + rowH;
          else if (n > 0) {
            rowEnd = y + (r.emphasis ? lineHeight(Theme::kFont) : lineHeight(Theme::kSmallFont)) + 1.f +
                     (r.emphasis ? lineHeight(Theme::kEmphasisFont) : lineHeight(Theme::kFont)) + 6.f;
          } else {
            rowEnd = y + rowH;
          }
          break;
        }
      }

      if (rowEnd >= winTop && y <= winBot) {
        switch (r.kind) {
          case pm::RowKind::Gap:
            break;

          case pm::RowKind::Heading: {
            float hy = y + Theme::kGap;
            if (r.emphasis) {
              addBold(x0, hy, r.text, Theme::kEmphasisHeading, colors_.heading, inner);
              hy += lineHeight(Theme::kEmphasisHeading) + 3.f;
            } else {
              addText(x0, hy, r.text, Theme::kHeadingFont, colors_.heading, inner);
              hy += lineHeight(Theme::kHeadingFont) + 3.f;
            }
            addSolid(x0, hy, inner, 1.f, colors_.divider, 0.2f);
            break;
          }

          case pm::RowKind::Text:
            addText(x0, y, r.text, Theme::kFont, colors_.text, inner);
            break;

          case pm::RowKind::Graph: {
            // Legenda a esquerda; "max <valor>" a direita; depois o grafico de colunas (um por quadro).
            const std::string maxText = r.cellCount > 0 ? std::string(r.cells[0].label) + " " + trimmed(r.cells[0].value) : std::string();
            const float maxW = addText(x1, y, maxText, Theme::kSmallFont, colors_.textDim, inner * 0.6f, true);
            addText(x0, y, r.text, Theme::kSmallFont, colors_.textDim, inner - maxW - 10.f);
            const float gy = y + lhSmall + 4.f;
            addSolid(x0, gy, inner, Theme::kGraphH, colors_.graphBg, 0.1f);
            for (int line = 1; line < 4; ++line) {   // grade fina: meio e quartos, em hairline
              const float gridY = gy + Theme::kGraphH * static_cast<float>(line) / 4.f;
              addSolid(x0, gridY, inner, 1.f, colors_.hairline, 0.15f);
            }
            if (r.graph >= 0 && r.graph < pm::kGraphCount) {
              const float* samples = model_.graph(r.graph);
              const float scale = model_.graphScale(r.graph);
              const float colW = inner / static_cast<float>(model_.graphSamples());
              const SU::Vec4 colour = r.graph == 0 ? colors_.graphA : colors_.graphB;
              for (int s = 0; s < model_.graphSamples(); ++s) {
                const float sample = std::isfinite(samples[s]) ? samples[s] : 0.f;
                const float frac = scale > 0.f && std::isfinite(scale) ? std::clamp(sample / scale, 0.f, 1.f) : 0.f;
                const float h = frac * Theme::kGraphH;
                // Colunas com 1 px de respiro (quando ha espaco) e o quadro mais recente em tom mais claro.
                const bool newest = s == model_.graphSamples() - 1;
                const float gap = colW >= 3.f ? 1.f : 0.f;
                if (h >= 0.5f) addSolid(x0 + static_cast<float>(s) * colW, gy + Theme::kGraphH - h, std::max(1.f, colW - gap), h, newest ? colors_.graphNow : colour, 0.2f);
              }
              addSolid(x0, gy + Theme::kGraphH - 1.f, inner, 1.f, colors_.hairline, 0.25f);   // linha de base
            }
            break;
          }

          case pm::RowKind::Bar: {
            // Rotulo, barra e valor na mesma linha. A barra preenche `fraction` (0..1).
            const float ty = y + (rowH - lhFont) * 0.5f;
            const float labelW = std::min(Theme::kLabelW, inner * 0.48f);
            const float valueW = std::min(Theme::kBarValueW, inner * 0.24f);
            addText(x0, ty, r.text, Theme::kFont, colors_.text, labelW);
            const std::string value = r.cellCount > 0 ? trimmed(r.cells[0].value) : std::string();
            addText(x1, ty, value, Theme::kFont, colors_.text, valueW, true);
            const float trackX = x0 + labelW + 8.f;
            const float trackW = inner - labelW - 8.f - valueW - 8.f;
            const float trackY = y + (rowH - Theme::kBarH) * 0.5f;
            addSolid(trackX, trackY, trackW, Theme::kBarH, colors_.track, 0.2f);
            addSolid(trackX, trackY, trackW * std::clamp(r.fraction, 0.f, 1.f), Theme::kBarH, colors_.barFill, 0.3f);
            break;
          }

          case pm::RowKind::Cells: {
            const int n = r.cellCount;
            if (n == 1 && r.cells[0].valueWidth == 0) {
              // Uma linha de texto ("API: Vulkan"): rotulo a esquerda, valor a direita, numa linha.
              const float vw = addText(x1, y, r.cells[0].value, Theme::kFont, colors_.text, inner * 0.6f, true);
              addText(x0, y, r.cells[0].label, Theme::kFont, colors_.textDim, inner - vw - 10.f);
            } else if (n > 0) {
              // Varias celulas: rotulo pequeno em cima, valor embaixo, cada um na sua coluna.
              // Prioridade (r.emphasis): valor maior e em negrito; rotulo um degrau maior.
              const float labelSize = r.emphasis ? Theme::kFont : Theme::kSmallFont;
              const float valueSize = r.emphasis ? Theme::kEmphasisFont : Theme::kFont;
              const float lhLabel = lineHeight(labelSize);
              const float colW = inner / static_cast<float>(n);
              for (int c = 0; c < n; ++c) {
                const float cx = x0 + colW * static_cast<float>(c);
                addText(cx, y, r.cells[c].label, labelSize, colors_.textDim, colW - 6.f);
                if (r.emphasis) addBold(cx, y + lhLabel + 1.f, r.cells[c].value, valueSize, colors_.text, colW - 6.f);
                else addText(cx, y + lhLabel + 1.f, r.cells[c].value, valueSize, colors_.text, colW - 6.f);
              }
            }
            break;
          }
        }
      }
      y = rowEnd;
    }
    contentH_ = y + Theme::kPad * 0.5f;
    builtWidth_ = contentWidth_;
    builtWinTop_ = winTop;
    builtWinBot_ = winBot;
  }

  // ---------- Quadro: retangulos e textos da lista (deslocados pela rolagem) ----------
  void appendContent(std::vector<SR::UIRenderItem>& out, const SU::Rect& list, std::uint32_t clip) {
    const float top = list.position.y;
    const float bottom = list.position.y + list.size.y;
    const float ox = list.position.x;
    const float oy = list.position.y - scroll_;
    std::uint64_t paint = 1000;
    for (const Prim& p : prims_) {
      const float sy = oy + p.y;
      if (sy + p.h < top || sy > bottom) continue;   // fora da janela: nem entra no pacote
      if (p.kind == Prim::Kind::Solid) {
        out.push_back(solidItem(ox + p.x, sy, p.w, p.h, p.color, p.z, clip, paint++));
      } else {
        SU::UILayoutRect box;
        box.resolvedPosition = {ox + p.x, sy};
        box.resolvedSize = {p.w, p.h};
        auto items = ST::GenerateTextRenderItems(*texts_[p.text], box, p.color, p.slice, clip, p.z, paint, list_, 0u);
        paint += items.size() + 1;
        out.insert(out.end(), items.begin(), items.end());
      }
    }
  }

  // Barra de rolagem unica do editor (ui_scrollbar.hpp): sempre no lugar, por quadro.
  void appendFrameDecorations(std::vector<SR::UIRenderItem>& out, std::uint32_t listClip) {
    const SU::Rect list = nodeRect(list_);
    bar_.layout({list.position.x + list.size.x - ui_scrollbar::kWidth - ui_scrollbar::kInset, list.position.y, ui_scrollbar::kWidth, viewportH_},
                contentH_, viewportH_);
    std::uint64_t barPaint = 990;
    for (const ui_scrollbar::Quad& q : bar_.quads(palette::active(), scroll_)) {
      if (q.rect.w <= 0.f || q.rect.h <= 0.f) continue;
      out.push_back(solidItem(q.rect.x, q.rect.y, q.rect.w, q.rect.h, Srgb(q.color.r, q.color.g, q.color.b, q.color.a), 0.4f, listClip, barPaint++));
    }
  }

  // Retangulo de cor solida. O dono (handle) tem que ser um no valido: o extrator recusa item sem dono.
  SR::UIRenderItem solidItem(float x, float y, float w, float h, SU::Vec4 color, float z, std::uint32_t clip, std::uint64_t paint) const {
    SR::UIRenderItem item;
    item.handle = list_;
    item.layout.resolvedPosition = {x, y};
    item.layout.resolvedSize = {w, h};
    item.tintPremultipliedLinear = color;
    item.textureSlice = SR::WhiteTextureSlice;
    item.clipIndex = clip;
    item.zOrder = z;
    item.paintOrder = paint;
    return item;
  }

  const sui::TextAtlasSet& text_;
  Colors colors_;
  unsigned long long themeSig_ = 0;   // assinatura da paleta do ultimo quadro
  pm::ProfilerModel model_;
  sui::SpriteUiSdlRenderer& sdl_;

  SU::LayoutTree tree_;
  SU::LayoutSceneBridge bridge_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  SU::UIHandle panel_{}, list_{};

  std::vector<Prim> prims_;
  std::vector<sui::TextAtlasSet::LinePtr> texts_;

  struct Bounds { float x = 0.f, y = 0.f, w = 0.f, h = 0.f; };
  ui_scrollbar::Scrollbar bar_;
  float contentH_ = 0.f, viewportH_ = 0.f, maxScroll_ = 0.f, scroll_ = 0.f;
  float builtWinTop_ = 0.f, builtWinBot_ = 0.f;
  float contentWidth_ = Theme::kWidth, builtWidth_ = Theme::kWidth;
  Bounds panelBounds_{};
  std::uint64_t frameId_ = 0;
  bool hasPacket_ = false;
  bool exporting_ = false;

  // Moldura e pedidos da janela (X, grip e botao Exportar)
  wf::Frame frame_;
  std::optional<SU::Rect> dock_;
  SW::WindowFrameColors frameColors_{};
  SU::Rect exportBox_{};
  bool closeRequested_ = false;
  bool helpRequested_ = false;
  bool exportRequested_ = false;
  bool exportPressed_ = false;
  double exportStart_ = 0.0;
  profiler_export::CaptureSchedule exportSchedule_;
  std::vector<profiler_export::Snapshot> exportSamples_;
  tool::render::FrameRenderStats latestRenderStats_;
  std::string exportStatus_;

  // Grava as amostras coletadas em ProfilerExport_<data>.md na pasta atual e atualiza o status (ou o erro).
  void saveExport() {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path directory = fs::current_path(ec);
    if (ec) {
      exporting_ = false;
      exportStatus_ = "Profiler export failed: " + ec.message();
      return;
    }

    const auto now = std::chrono::system_clock::now();
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    const std::time_t time = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
#if defined(_WIN32)
    if (localtime_s(&local, &time) != 0) {
#else
    if (!localtime_r(&time, &local)) {
#endif
      exporting_ = false;
      exportStatus_ = "Profiler export failed: could not format the current time";
      return;
    }
    char filename[64];
    std::snprintf(filename, sizeof filename, "ProfilerExport_%04d%02d%02d_%02d%02d%02d_%03lld.md",
                  local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour, local.tm_min, local.tm_sec,
                  static_cast<long long>(millis % 1000));
    const fs::path outputPath = directory / filename;
    std::ofstream file(outputPath, std::ios::binary | std::ios::trunc);
    if (!file) {
      exporting_ = false;
      exportStatus_ = "Profiler export failed: could not open " + outputPath.string();
      return;
    }
    file << profiler_export::ToMarkdown(exportSamples_);
    file.close();
    exporting_ = false;
    if (!file) {
      exportStatus_ = "Profiler export failed while writing " + outputPath.string();
      return;
    }
    fs::path csvPath = outputPath;
    csvPath.replace_extension(".csv");
    std::ofstream csv(csvPath, std::ios::binary | std::ios::trunc);
    if (!csv) {
      exportStatus_ = "Saved Markdown, but CSV export failed: could not open " + csvPath.string();
      return;
    }
    csv << profiler_export::ToCsv(exportSamples_);
    csv.close();
    if (!csv) {
      exportStatus_ = "Saved Markdown, but CSV export failed while writing " + csvPath.string();
      return;
    }
    exportStatus_ = "Saved: " + outputPath.string() + " and " + csvPath.string();
  }
};

}  // namespace editor::profiler_panel
