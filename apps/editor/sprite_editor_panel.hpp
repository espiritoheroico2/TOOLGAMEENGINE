#pragma once

// Janela Sprite Editor (plano 43, escopo 7, fatia 1). Moldura SpriteUI, barra com os botoes Pivo, Colunas (-/+) e
// Linhas (-/+), e a imagem do sprite em Conter com a grade da folha. Clicar numa celula escolhe o frame; com o modo
// Pivo ligado, o clique na celula escolhe o pivo dela. O painel nao guarda o sprite: as mudancas saem em Requests e o
// Editor aplica no SpriteRenderer (e refaz o MeshRenderer derivado) no quadro seguinte.
//
// Como funciona:
//   prepare:     monta a moldura e devolve a area do corpo (abaixo da barra).
//   handleEvent: guarda cliques na barra e no corpo para o proximo draw.
//   draw:        desenha a moldura, a barra, a imagem com a grade e devolve os pedidos do quadro.

#include "window_palette.hpp"
#include "theme_colors.hpp"
#include "i18n.hpp"
#include "scene_view_model.hpp"
#include "spriteui_host.hpp"
#include "sui_panel.hpp"
#include "sprite_slicing.hpp"
#include "view_painter.hpp"
#include "view_shapes.hpp"
#include "window_frame.hpp"

#include "SpriteUi/Elements/Image.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace editor::sprite_editor_panel {

namespace view = editor::view;
namespace vm = editor::scene_view_model;
namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace Elm = ToolEngine::SpriteUi::Elements;

inline constexpr float kToolbarH = 30.f;
inline constexpr float kPad = sui::kPanelPadding;
inline constexpr float kFont = 12.f;
inline constexpr float kBtnH = 22.f;
inline constexpr float kTitleFont = 12.f;
// Slot da imagem do sprite no SpriteUI (0 = Scene, 1..2 = Game, 3 = Mesh Editor).
inline constexpr std::uint32_t kSpriteSlot = 4;

// Botoes da barra. Cada clique vira uma acao no Requests.
enum class Action : std::uint8_t { None, TogglePivot, ToggleAlpha, ColsMinus, ColsPlus, RowsMinus, RowsPlus };

// Dados do quadro que o host passa ao painel (nada e guardado entre quadros).
struct Values {
  bool shown = false;
  bool hasSprite = false;                  // ha uma imagem valida
  SDL_Texture* image = nullptr;            // imagem da folha (cache de imagens do projeto)
  float texW = 1.f, texH = 1.f;            // tamanho da imagem em pixels
  int cols = 1, rows = 1, frame = 0;       // grade e celula escolhida
  float pivotX = 0.5f, pivotY = 0.5f;      // pivo dentro da celula (0..1)
  bool pivotMode = false;                  // o botao Pivo esta ligado
  bool alphaMode = false;                  // o botao Alfa esta ligado: mostra as regioes em vez da grade
  const std::vector<sprite_slicing::Rect>* regions = nullptr;  // regioes opacas da imagem (so no modo Alfa)
  int frameRegion = -1;                    // regiao que e o frame atual do sprite (-1 = nenhuma)
  std::string message;                     // sem sprite: aviso no centro
};

// Pedidos ao host: botao da barra, celula escolhida (frame) ou pivo novo (dentro da celula), e o X da moldura.
struct Requests {
  Action action = Action::None;
  int pickFrame = -1;                      // celula clicada (fora do modo Pivo)
  int pickRegion = -1;                     // regiao clicada (no modo Alfa)
  bool setPivot = false;                   // clique no modo Pivo: pivo novo em pivotX/pivotY
  float pivotX = 0.5f, pivotY = 0.5f;
  bool close = false, help = false;
};

class SpriteEditorPanel {
public:
  SpriteEditorPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : painter_{text}, sdl_{sdl} {}
  SpriteEditorPanel(const SpriteEditorPanel&) = delete;
  SpriteEditorPanel& operator=(const SpriteEditorPanel&) = delete;

  // Eventos do SDL. A moldura (X, "?", grip) e tratada aqui; botoes e cliques no corpo viram pedidos do proximo draw.
  bool handleEvent(const SDL_Event& e) {
    switch (e.type) {
      case SDL_EVENT_MOUSE_MOTION:
        mouse_ = {e.motion.x, e.motion.y};
        break;
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button == SDL_BUTTON_LEFT) {
          if (frameDown(e.button.x, e.button.y)) return true;
          pressedAction_ = actionAt(e.button.x, e.button.y);
          if (pressedAction_ != Action::None) return true;
          leftInBody_ = body_.contains(e.button.x, e.button.y);
          pressAt_ = {e.button.x, e.button.y};
        }
        break;
      case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.button == SDL_BUTTON_LEFT && pressedAction_ != Action::None) {
          if (actionAt(e.button.x, e.button.y) == pressedAction_) pendingAction_ = pressedAction_;
          pressedAction_ = Action::None;
          return true;
        }
        if (e.button.button == SDL_BUTTON_LEFT && leftInBody_) {
          leftInBody_ = false;
          const float dx = e.button.x - pressAt_.x, dy = e.button.y - pressAt_.y;
          if (dx * dx + dy * dy <= 16.f) { pendingClick_ = true; clickAt_ = {e.button.x, e.button.y}; }
        }
        break;
      default: break;
    }
    return false;
  }

  // Visivel no ultimo quadro desenhado (o roteamento de eventos so manda o mouse para janelas abertas).
  [[nodiscard]] bool visible() const { return visible_; }

  // Area dada pelo dock (folha, sem a faixa de abas). nullopt: a janela flutua na posicao em que estava.
  void setDock(std::optional<ToolEngine::SpriteUi::Rect> dock) { dock_ = dock; }
  [[nodiscard]] bool docked() const { return frame_.docked(); }
  [[nodiscard]] ToolEngine::SpriteUi::Rect frameRect() const { return frame_.rect(); }
  [[nodiscard]] ToolEngine::SpriteUi::Rect gripRect() const { return frame_.gripRect(); }
  window_frame::Frame* frameState() { return &frame_; }
  [[nodiscard]] window_frame::Frame& frame() { return frame_; }
  [[nodiscard]] const window_frame::Frame& frame() const { return frame_; }
  // Sai do dock na posicao `at` (flutuante). A janela segue o ponteiro depois disso.
  void floatAt(ToolEngine::SpriteUi::Vec2 at) {
    dock_.reset();
    frame_.undock(at);
  }

  // Monta a moldura na janela (winW x winH) e devolve o corpo da imagem (abaixo da barra). Minimizada, o corpo some.
  sui::Box prepare(float winW, float winH) {
    frame_.placeIn(winW, winH, dock_, std::max(320.f, winW * 0.6f), std::max(240.f, winH * 0.6f));
    const ToolEngine::SpriteUi::Rect c = frame_.content();
    rect_ = frame_.minimized() ? sui::Box{} : sui::Box{c.position.x, c.position.y, c.size.x, c.size.y};
    body_ = sui::Box{rect_.x, rect_.y + kToolbarH, rect_.w, std::max(0.f, rect_.h - kToolbarH)};
    return body_;
  }

  // Desenha a moldura, a barra, a imagem com a grade e o marcador do pivo. Os pedidos do quadro saem em `out`.
  bool draw(SDL_Renderer* renderer, const Values& v, Requests& out) {
    refreshPalette();
    out.close = closeRequested_;
    out.help = helpRequested_;
    closeRequested_ = helpRequested_ = false;
    visible_ = v.shown;
    if (!visible_) {
      pendingAction_ = pressedAction_ = Action::None;
      pendingClick_ = leftInBody_ = false;
      frame_.reset();
      return true;
    }
    out.action = pendingAction_;
    pendingAction_ = Action::None;
    if (pendingClick_) {   // o clique usa a imagem deste quadro (o host so aplica o pedido depois)
      pendingClick_ = false;
      resolveClick(v, out);
    }

    const sui::Box rect = rect_;
    const bool framed = frame_.placed();
    const sui::Box bar{rect.x, rect.y, rect.w, kToolbarH};
    std::vector<SR::ClipRectGPU> clips{{rect.x, rect.y, rect.x + rect.w, rect.y + rect.h}, {body_.x, body_.y, body_.x + body_.w, body_.y + body_.h}};
    if (framed) {   // o clip 0 cobre a moldura inteira: o cabecalho tambem aparece
      const ToolEngine::SpriteUi::Rect f = frame_.rect();
      clips[0] = {f.position.x, f.position.y, f.position.x + f.size.x, f.position.y + f.size.y};
    }
    view::PaintList list;
    list.owner = sui::handleFor(0);
    if (framed) {
      ToolEngine::SpriteUi::Widgets::WindowFrameState st;
      st.active = true;
      st.dragging = frame_.dragging();
      st.docked = frame_.docked();
      frameColors_ = editor::window_palette::Standard();
      auto frameItems = ToolEngine::SpriteUi::Widgets::BuildWindowFrameItems(list.owner, frame_.rect(), frame_.metrics(), st, frameColors_, -2.f, list.paint);
      list.paint += frameItems.size() + 1;
      list.items.insert(list.items.end(), frameItems.begin(), frameItems.end());
    }
    list.items.push_back(sui::Canvas::solidItem(rect.x, rect.y, rect.w, rect.h, view::premultiplied(kPanelFill), 0.f, list.owner, 0u, list.paint++));
    if (v.hasSprite && v.image && body_.w >= 1.f && body_.h >= 1.f) {
      sdl_.setView(kSpriteSlot, v.image);
      appendImage(v, list);
    }
    view::ShapeList chrome;
    buildToolbar(v, bar, chrome);
    if (v.hasSprite) {
      if (v.alphaMode && v.regions) buildRegions(v, chrome);
      else buildGrid(v, chrome);
    }
    if (!v.hasSprite && !v.message.empty()) {
      chrome.text({body_.x + body_.w * 0.5f, body_.y + body_.h * 0.5f - 8.f}, v.message, kFont, kTextDim, true, body_.w - 24.f);
    }
    if (framed) buildHeader(chrome);
    painter_.append(chrome, 0u, list);
    return view::drawPaintList(renderer, sdl_, extractor_, packet_, frameId_, clips, list);
  }

  // Caixa da imagem na janela (Conter, centralizada no corpo) para um tamanho de textura. Usada no desenho e no clique.
  [[nodiscard]] static sui::Box imageBox(const sui::Box& body, float texW, float texH) {
    const float s = std::min(body.w / std::max(1.f, texW), body.h / std::max(1.f, texH));
    const float w = texW * s, h = texH * s;
    return {body.x + (body.w - w) * 0.5f, body.y + (body.h - h) * 0.5f, w, h};
  }

private:
  // Cores da paleta em uso (theme_colors.hpp), refeitas no inicio de draw(): trocar o tema repinta a janela.
  void refreshPalette() {
    const editor::theme_colors::Colors t = editor::theme_colors::Active();
    auto c = [](const editor::palette::Rgb& x) { return view::rgbaF(x.r, x.g, x.b, x.a); };
    kPanelFill = c(editor::theme_colors::WithAlpha(t.panel, 250.f / 255.f));
    kButtonFill = c(t.btn);
    kButtonOn = c(t.btnOn);
    kText = c(t.text);
    kTextDim = c(t.textDim);
    kAccent = c(t.accent);
  }

  // Imagem da folha no corpo: Conter (letterbox) pelo elemento Image da biblioteca.
  void appendImage(const Values& v, view::PaintList& list) const {
    Elm::ImageSource src;
    src.textureSlice = sui::kViewSliceBase + kSpriteSlot;
    src.textureSize = {v.texW, v.texH};
    src.loaded = static_cast<bool>(v.image);
    src.fit = Elm::ImageFit::Contain;
    const SU::Rect content{{body_.x, body_.y}, {body_.w, body_.h}};
    const std::vector<SR::UIRenderItem> built =
        Elm::BuildImageSourceItems(list.owner, content, src, {1.f, 1.f, 1.f, 1.f}, Elm::ImageStyle{}, 1u, 0.f, list.paint);
    list.paint += built.size() + 1;
    list.items.insert(list.items.end(), built.begin(), built.end());
  }

  // Grade da folha (linhas das celulas), a celula escolhida em destaque e o marcador do pivo dentro dela.
  void buildGrid(const Values& v, view::ShapeList& out) const {
    const sui::Box img = imageBox(body_, v.texW, v.texH);
    const float cw = img.w / static_cast<float>(v.cols), ch = img.h / static_cast<float>(v.rows);
    for (int c = 0; c <= v.cols; ++c) out.line({img.x + cw * c, img.y}, {img.x + cw * c, img.y + img.h}, 1.f, kGrid);
    for (int r = 0; r <= v.rows; ++r) out.line({img.x, img.y + ch * r}, {img.x + img.w, img.y + ch * r}, 1.f, kGrid);
    const int fc = v.frame % v.cols, fr = v.frame / v.cols;
    const float x0 = img.x + cw * fc, y0 = img.y + ch * fr;
    out.rectFilled({x0, y0}, {x0 + cw, y0 + ch}, kFrame);
    const float px = x0 + cw * v.pivotX, py = y0 + ch * v.pivotY;
    out.circleFilled({px, py}, 4.f, v.pivotMode ? kPivotOn : kPivot);
    out.circle({px, py}, 6.f, kPivotRing, 1.f);
  }

  // Regioes opacas (fatiamento por alfa): cada caixa em contorno, a que e o frame atual preenchida.
  void buildRegions(const Values& v, view::ShapeList& out) const {
    const sui::Box img = imageBox(body_, v.texW, v.texH);
    const float sx = img.w / std::max(1.f, v.texW), sy = img.h / std::max(1.f, v.texH);
    for (std::size_t i = 0; i < v.regions->size(); ++i) {
      const sprite_slicing::Rect& r = (*v.regions)[i];
      const editor::scene_view_model::Pixel a{img.x + r.x * sx, img.y + r.y * sy}, b{a.x + r.w * sx, a.y + r.h * sy};
      if (static_cast<int>(i) == v.frameRegion) out.rectFilled(a, b, kFrame);
      out.line(a, {b.x, a.y}, 1.f, kGrid);
      out.line({b.x, a.y}, b, 1.f, kGrid);
      out.line(b, {a.x, b.y}, 1.f, kGrid);
      out.line({a.x, b.y}, a, 1.f, kGrid);
    }
  }

  // Clique no modo Alfa: escolhe a regiao que contem o ponto (a primeira, se houver mais de uma).
  void resolveRegionClick(const Values& v, const sui::Box& img, Requests& out) {
    const float px = (clickAt_.x - img.x) / img.w * v.texW, py = (clickAt_.y - img.y) / img.h * v.texH;
    for (std::size_t i = 0; i < v.regions->size(); ++i) {
      const sprite_slicing::Rect& r = (*v.regions)[i];
      if (px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h) { out.pickRegion = static_cast<int>(i); return; }
    }
  }

  // Clique no corpo: com o modo Pivo, o clique vira pivo dentro da celula escolhida; sem ele, escolhe a celula (frame).
  void resolveClick(const Values& v, Requests& out) {
    if (!v.hasSprite) return;
    const sui::Box img = imageBox(body_, v.texW, v.texH);
    const float x = clickAt_.x, y = clickAt_.y;
    if (x < img.x || x > img.x + img.w || y < img.y || y > img.y + img.h) return;   // fora da imagem
    if (v.alphaMode && v.regions) { resolveRegionClick(v, img, out); return; }
    const float u = (x - img.x) / img.w * static_cast<float>(v.cols), t = (y - img.y) / img.h * static_cast<float>(v.rows);
    const int col = std::clamp(static_cast<int>(u), 0, v.cols - 1), row = std::clamp(static_cast<int>(t), 0, v.rows - 1);
    if (v.pivotMode) {
      out.setPivot = true;
      out.pivotX = std::clamp(u - static_cast<float>(col), 0.f, 1.f);
      out.pivotY = std::clamp(t - static_cast<float>(row), 0.f, 1.f);
      // O pivo e relativo a celula ATUAL: o clique fora dela so move o pivo se estiver nela.
      if (col != v.frame % v.cols || row != v.frame / v.cols) out.setPivot = false;
    } else {
      out.pickFrame = row * v.cols + col;
    }
  }

  // Clique na moldura: X e "?" viram pedidos do proximo draw; o grip inicia o arraste. True: foi da moldura.
  bool frameDown(float x, float y) {
    const window_frame::Event ev = frame_.buttonAt({x, y});
    if (ev == window_frame::Event::Close) closeRequested_ = true;
    if (ev == window_frame::Event::Help) helpRequested_ = true;
    return ev != window_frame::Event::None;
  }

  // Botao da barra sob o ponto (ou None). Usa as caixas do ultimo draw.
  [[nodiscard]] Action actionAt(float x, float y) const {
    for (const Button& b : buttons_)
      if (b.box.contains(x, y)) return b.action;
    return Action::None;
  }

  // Titulo em negrito (duas passadas), circulo do "?" e grip (2 colunas x 3 pontos).
  void buildHeader(view::ShapeList& out) {
    const ToolEngine::SpriteUi::Rect head = frame_.header();
    const ToolEngine::SpriteUi::Rect grip = frame_.gripRect();
    const ToolEngine::SpriteUi::Rect help = frame_.helpRect();
    const editor::scene_view_model::Pixel hc{help.position.x + help.size.x * 0.5f, help.position.y + help.size.y * 0.5f};
    out.circleFilled(hc, help.size.x * 0.5f, kAccent);
    out.text({hc.x, hc.y - kFont * 0.62f}, "?", kFont, kText, true);
    const float tx = frame_.titleTextX();
    const float ty = head.position.y + (head.size.y - kTitleFont) * 0.5f;
    out.text({tx, ty}, editor::T("Sprite Editor"), kTitleFont, kText);
    out.text({tx + 0.7f, ty}, editor::T("Sprite Editor"), kTitleFont, kText);
    const float cx = grip.position.x + grip.size.x * 0.5f, cy = grip.position.y + grip.size.y * 0.5f;
    for (int c = 0; c < 2; ++c) {
      for (int r = 0; r < 3; ++r) {
        const editor::scene_view_model::Pixel a{cx - 3.f + 4.f * static_cast<float>(c), cy - 4.f + 4.f * static_cast<float>(r)};
        out.rectFilled(a, {a.x + 2.f, a.y + 2.f}, kTextDim);
      }
    }
  }

  // Barra: Pivo (liga/desliga o modo), Colunas -/+ e Linhas -/+, com o tamanho da grade no meio.
  void buildToolbar(const Values& v, const sui::Box& bar, view::ShapeList& out) {
    buttons_.clear();
    float x = bar.x + kPad;
    const float y = bar.y + (bar.h - kBtnH) * 0.5f;
    auto button = [&](const char* label, Action a, bool on) {
      const std::string text = editor::T(label);
      const float w = painter_.measure(text, kFont) + 18.f;
      const sui::Box b{x, y, w, kBtnH};
      out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, on ? kButtonOn : kButtonFill, 4.f);
      out.text({b.x + b.w * 0.5f, b.y + (b.h - kFont) * 0.5f}, text, kFont, kText, true);
      buttons_.push_back({b, a});
      x += w + 4.f;
    };
    button("Pivot", Action::TogglePivot, v.pivotMode);
    button("Alpha", Action::ToggleAlpha, v.alphaMode);
    button("Cols -", Action::ColsMinus, false);
    button("Cols +", Action::ColsPlus, false);
    button("Rows -", Action::RowsMinus, false);
    button("Rows +", Action::RowsPlus, false);
    const std::string grid = std::to_string(v.cols) + " x " + std::to_string(v.rows) + "  #" + std::to_string(v.frame);
    out.text({x + 6.f, y + (kBtnH - kFont) * 0.5f}, grid, kFont, kTextDim);
  }

  // Botao da barra e a acao dele.
  struct Button {
    sui::Box box;
    Action action = Action::None;
  };

  // Cores (atualizadas por refreshPalette). Marcadores da grade e do pivo sao fixos (destacam nos dois temas).
  inline static view::Color kPanelFill = view::Rgba(14, 19, 28, 250);
  inline static view::Color kButtonFill = view::Rgba(33, 41, 54);
  inline static view::Color kButtonOn = view::Rgba(51, 92, 133);
  inline static view::Color kText = view::Rgba(233, 234, 238);
  inline static view::Color kTextDim = view::Rgba(143, 144, 153);
  inline static view::Color kAccent = view::Rgba(64, 102, 178);
  inline static view::Color kGrid = view::Rgba(120, 200, 255, 170);
  inline static view::Color kFrame = view::Rgba(255, 200, 40, 60);
  inline static view::Color kPivot = view::Rgba(255, 90, 90, 255);
  inline static view::Color kPivotOn = view::Rgba(255, 220, 60, 255);
  inline static view::Color kPivotRing = view::Rgba(20, 20, 20, 220);

  sui::Box rect_{};
  sui::Box body_{};
  bool visible_ = false;
  window_frame::Frame frame_;
  ToolEngine::SpriteUi::Widgets::WindowFrameColors frameColors_{};
  std::optional<ToolEngine::SpriteUi::Rect> dock_;
  bool closeRequested_ = false;
  bool helpRequested_ = false;
  Action pendingAction_ = Action::None;
  Action pressedAction_ = Action::None;
  bool leftInBody_ = false;        // o botao esquerdo foi pressionado sobre a imagem (candidato a clique)
  bool pendingClick_ = false;      // clique confirmado: o proximo draw resolve a celula ou o pivo
  vm::Pixel pressAt_{};
  vm::Pixel clickAt_{};
  vm::Pixel mouse_{};
  std::vector<Button> buttons_;

  view::ShapePainter painter_;
  sui::SpriteUiSdlRenderer& sdl_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;
};

} // namespace editor::sprite_editor_panel
