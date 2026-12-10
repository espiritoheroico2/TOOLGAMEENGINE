#pragma once

// Janela Sprite Editor com layout 4-zonas e registro unico de ferramentas por dados (plano 53, secoes 0, 2 e 4).
//
// Layout obrigatorio (secao 0):
//   - Topo: Arquivo (Save PNG, Export JSON), Undo/Redo (Ctrl+Z / Ctrl+Y), Snap de pixel.
//   - Esquerda: Ferramentas de manipulacao (icone + tooltip com atalho).
//   - Centro: Viewport limpa (folha, grade/recortes, pivo, preview do colisor 2D e avisos no canto).
//   - Direita: Abas de configuracao (Slice, Pivot, Collider, Layers, Warnings) com ui_scrollbar.hpp.
//   - Inferior (recolhivel): Pintura (Pencil, Brush quadrado/redondo, Eraser, Fill com tolerancia, Eyedropper)
//     e Seletor de Cor RGBA com canal Alfa.
//
// O painel nao guarda o sprite: recebe `Values` e devolve `Requests` para o host (main.cpp / Editor).

#include "panel_frame.hpp"
#include "window_palette.hpp"
#include "theme_colors.hpp"
#include "i18n.hpp"
#include "scene_view_model.hpp"
#include "spriteui_host.hpp"
#include "sui_panel.hpp"
#include "sprite_slicing.hpp"
#include "sprite_paint.hpp"
#include "tool_editor_shell.hpp"
#include "tool_icons.hpp"
#include "toolbar_row.hpp"
#include "ui_scrollbar.hpp"
#include "ui_style.hpp"
#include "view_painter.hpp"
#include "view_shapes.hpp"
#include "window_frame.hpp"
#include "window_help_icon.hpp"

#include "SpriteUi/Elements/Image.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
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

inline constexpr float kPad = sui::kPanelPadding;
inline constexpr float kFont = 12.f;
inline constexpr float kSmallFont = 11.f;
inline constexpr float kBtnH = 22.f;
inline constexpr float kTitleFont = 12.f;
// Slot da imagem do sprite no SpriteUI (0 = Scene, 1..2 = Game, 3 = Mesh Editor).
inline constexpr std::uint32_t kSpriteSlot = 4;

// Acoes do Sprite Editor. Cada ferramenta do registro unico aponta para um destes IDs.
enum class Action : std::uint8_t {
  None = 0,
  // Topo (Arquivo + Historico + Snap)
  PaintSave,
  ExportJson,
  Undo,
  Redo,
  ToggleSnapPixel,
  // Esquerda (Manipulacao)
  ModeSelect,
  TogglePivot,
  ToggleAlpha,
  DuplicateSlice,
  SelectAllSlices,
  CropToSlice,
  ResizeHalf,
  ResizeDouble,
  // Direita (Configuracao — Slice / Pivot / Collider / Layers)
  ColsMinus, ColsPlus,
  RowsMinus, RowsPlus,
  BatchRename,
  PivotCopyAll,
  TogglePivotUnits,
  ColliderNone, ColliderBox, ColliderCircle,
  ColliderOffXMinus, ColliderOffXPlus,
  ColliderOffYMinus, ColliderOffYPlus,
  LayerAdd, LayerRemove, LayerMergeDown, LayerFlatten,
  LayerOpMinus, LayerOpPlus,
  // Inferior (Pintura + Cor com Alfa)
  TogglePaint,
  PaintPencil,
  PaintBrush,
  PaintEraser,
  PaintFill,
  PaintEyedropper,
  ToggleBrushShape,
  BrushSizeMinus, BrushSizePlus,
  FillTolMinus, FillTolPlus,
};

// Registro unico de ferramentas do Sprite Editor (plano 53, secao 4 item 2).
// Painel superior, barra lateral esquerda, painel inferior, tooltips e atalhos leem esta lista.
inline const std::vector<tool_shell::ToolSpec>& toolRegistry() {
  using Z = tool_shell::Zone;
  using K = tool_shell::ToolKind;
  auto I = [](tool_icons::Icon ic) { return static_cast<std::uint8_t>(ic); };
  static const std::vector<tool_shell::ToolSpec> kTools = {
    // Topo: arquivo, desfazer/refazer, snap global
    {static_cast<int>(Action::PaintSave),       Z::Top,    "File",  "Save PNG",   I(tool_icons::Icon::Save),       "Ctrl+S", K::File, true},
    {static_cast<int>(Action::ExportJson),      Z::Top,    "File",  "Export",     I(tool_icons::Icon::Export),     "Ctrl+E", K::File, true},
    {static_cast<int>(Action::Undo),            Z::Top,    "Hist",  "Undo",       I(tool_icons::Icon::Undo),       "Ctrl+Z", K::Gizmo, true},
    {static_cast<int>(Action::Redo),            Z::Top,    "Hist",  "Redo",       I(tool_icons::Icon::Redo),       "Ctrl+Y", K::Gizmo, true},
    {static_cast<int>(Action::ToggleSnapPixel), Z::Top,    "Gizmo", "Snap",       I(tool_icons::Icon::Snap),       "G",      K::Gizmo, true},
    // Esquerda: manipulacao (selecao, fatiamento, pivo, duplicar, recorte)
    {static_cast<int>(Action::ModeSelect),      Z::Left,   "Sel",   "Select",     I(tool_icons::Icon::Select),     "V",       K::Manipulation, true},
    {static_cast<int>(Action::SelectAllSlices), Z::Left,   "Sel",   "Select All", I(tool_icons::Icon::SelectAll),  "Ctrl+A",  K::Manipulation, true},
    {static_cast<int>(Action::ToggleAlpha),     Z::Left,   "Slice", "Alpha",      I(tool_icons::Icon::Alpha),      "A",       K::Manipulation, true},
    {static_cast<int>(Action::DuplicateSlice),  Z::Left,   "Slice", "Duplicate",  I(tool_icons::Icon::Duplicate),  "Shift+D", K::Manipulation, true},
    {static_cast<int>(Action::TogglePivot),     Z::Left,   "Pivot", "Pivot",      I(tool_icons::Icon::Pivot),      "P",       K::Manipulation, true},
    {static_cast<int>(Action::CropToSlice),     Z::Left,   "Edit",  "Crop",       I(tool_icons::Icon::Crop),       "C",       K::Manipulation, true},
    // Inferior (recolhivel): pintura e cor
    {static_cast<int>(Action::PaintPencil),     Z::Bottom, "Paint", "Pencil",     I(tool_icons::Icon::Pencil),     "N",       K::Paint, true},
    {static_cast<int>(Action::PaintBrush),      Z::Bottom, "Paint", "Brush",      I(tool_icons::Icon::Paint),      "B",       K::Paint, true},
    {static_cast<int>(Action::PaintEraser),     Z::Bottom, "Paint", "Eraser",     I(tool_icons::Icon::Eraser),     "E",       K::Paint, true},
    {static_cast<int>(Action::PaintFill),       Z::Bottom, "Paint", "Fill",       I(tool_icons::Icon::Fill),       "F",       K::Paint, true},
    {static_cast<int>(Action::PaintEyedropper), Z::Bottom, "Paint", "Eyedropper", I(tool_icons::Icon::Eyedropper), "I",       K::Paint, true},
  };
  return kTools;
}

// Dados do quadro que o host passa ao painel (nada e guardado entre quadros).
struct Values {
  bool shown = false;
  bool hasSprite = false;
  SDL_Texture* image = nullptr;
  float texW = 1.f, texH = 1.f;
  int cols = 1, rows = 1, frame = 0;
  float pivotX = 0.5f, pivotY = 0.5f;
  bool pivotMode = false;
  bool alphaMode = false;
  bool snapPixel = true;
  bool pivotInPixels = false;
  const std::vector<sprite_slicing::Rect>* regions = nullptr;
  const sprite_slicing::SpriteSheetDoc* sheet = nullptr;
  const std::vector<sprite_slicing::SliceWarning>* warnings = nullptr;
  int frameRegion = -1;
  std::string message;
  // Pintura, cor com alfa e camadas
  bool paintMode = false;
  int paintTool = 0;
  bool brushRound = false;
  int brushSize = 1;
  int fillTolerance = 0;
  std::uint8_t paintColor[4] = {255, 255, 255, 255};
  const std::vector<sprite_paint::Layer>* layers = nullptr;
  int activeLayer = 0;
  bool canUndo = false;
  bool canRedo = false;
};

// Pedidos ao host no fim do quadro.
struct Requests {
  Action action = Action::None;
  int pickFrame = -1;
  int pickRegion = -1;
  int pickSlice = -1;
  bool pickMultiCtrl = false;
  bool pickMultiShift = false;
  bool setPivot = false;
  float pivotX = 0.5f, pivotY = 0.5f;
  int pivotPreset = -1;             // 0..8 (grade 3x3)
  int selectLayer = -1;
  int toggleLayerVis = -1;
  bool setColor = false;
  std::uint8_t color[4] = {255, 255, 255, 255};
  bool close = false, help = false;
  bool paintBegin = false, paintEnd = false;
  std::vector<std::pair<int, int>> paintPts;
};

class SpriteEditorPanel {
public:
  SpriteEditorPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : painter_{text}, sdl_{sdl} {}
  SpriteEditorPanel(const SpriteEditorPanel&) = delete;
  SpriteEditorPanel& operator=(const SpriteEditorPanel&) = delete;

  // Converte tecla SDL em nome compativel com `tool_shell::matchToolShortcut`.
  static std::string sdlKeyName(SDL_Keycode key) {
    if (key >= SDLK_A && key <= SDLK_Z) return std::string(1, static_cast<char>('A' + (key - SDLK_A)));
    if (key >= SDLK_0 && key <= SDLK_9) return std::string(1, static_cast<char>('0' + (key - SDLK_0)));
    if (key == SDLK_DELETE) return "Del";
    return {};
  }

  bool handleEvent(const SDL_Event& e) {
    switch (e.type) {
      case SDL_EVENT_KEY_DOWN:
        // Atalhos lidos da tabela unica (so quando o ponteiro esta sobre a janela).
        if (visible_ && rect_.contains(mouse_.x, mouse_.y)) {
          const std::string kn = sdlKeyName(e.key.key);
          const bool ctrl = (e.key.mod & SDL_KMOD_CTRL) != 0;
          const bool shift = (e.key.mod & SDL_KMOD_SHIFT) != 0;
          const bool alt = (e.key.mod & SDL_KMOD_ALT) != 0;
          const auto& reg = toolRegistry();
          const int hit = tool_shell::matchToolShortcut(reg.data(), reg.size(), kn, ctrl, shift, alt);
          if (hit > 0) {
            pendingAction_ = static_cast<Action>(hit);
            return true;
          }
        }
        break;
      case SDL_EVENT_MOUSE_MOTION:
        mouse_ = {e.motion.x, e.motion.y};
        if (rightScrollBar_.pointerMove(mouse_.x, mouse_.y, rightScroll_)) return true;
        if (dragChannel_ >= 0) {
          updateChannelDrag(mouse_.x);
          return true;
        }
        if (strokeDown_) strokeScreen_.push_back(mouse_);
        break;
      case SDL_EVENT_MOUSE_WHEEL:
        if (visible_ && layout_.right.contains(mouse_.x, mouse_.y)) {
          rightScroll_ = ui_scrollbar::clampScroll(rightScroll_ - e.wheel.y * 28.f, rightContentH_, rightViewH_);
          return true;
        }
        if (visible_ && body_.contains(mouse_.x, mouse_.y)) {
          zoom_ = std::clamp(zoom_ * (e.wheel.y > 0.f ? 1.15f : (1.f / 1.15f)), 0.25f, 8.f);
          return true;
        }
        break;
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button == SDL_BUTTON_LEFT) {
          if (frameDown(e.button.x, e.button.y)) return true;
          if (zoomInBox_.contains(e.button.x, e.button.y)) { zoom_ = std::clamp(zoom_ * 1.25f, 0.25f, 8.f); return true; }
          if (zoomOutBox_.contains(e.button.x, e.button.y)) { zoom_ = std::clamp(zoom_ / 1.25f, 0.25f, 8.f); return true; }
          if (rightScrollBar_.pointerDown(e.button.x, e.button.y, rightScroll_)) return true;
          // Clique no cabecalho do painel inferior recolhe/expande a faixa de pintura e cor.
          if (layout_.bottomHeader.contains(e.button.x, e.button.y)) {
            bottomOpen_ = !bottomOpen_;
            pendingAction_ = Action::TogglePaint;
            return true;
          }
          // Clique nas barras de canal RGBA (seletor de cor com alfa).
          for (int c = 0; c < 4; ++c) {
            if (channelBoxes_[c].contains(e.button.x, e.button.y)) {
              dragChannel_ = c;
              updateChannelDrag(e.button.x);
              return true;
            }
          }
          // Swatches rapidos de cor.
          for (const auto& sw : swatches_) {
            if (sw.box.contains(e.button.x, e.button.y)) {
              pendingColor_ = sw.rgba;
              return true;
            }
          }
          // Abas do painel direito.
          for (const auto& tb : tabButtons_) {
            if (tb.box.contains(e.button.x, e.button.y)) {
              rightTab_ = tb.tab;
              rightScroll_ = 0.f;
              return true;
            }
          }
          // Matriz 3x3 de pivo.
          for (const auto& pb : pivotButtons_) {
            if (pb.box.contains(e.button.x, e.button.y)) {
              pendingPivotPreset_ = pb.preset;
              return true;
            }
          }
          // Lista de camadas (selecao / visibilidade).
          for (const auto& lb : layerButtons_) {
            if (lb.visBox.contains(e.button.x, e.button.y)) {
              pendingToggleLayerVis_ = lb.index;
              return true;
            }
            if (lb.rowBox.contains(e.button.x, e.button.y)) {
              pendingSelectLayer_ = lb.index;
              return true;
            }
          }
          // Lista de recortes na aba Slice.
          for (const auto& sb : sliceRowButtons_) {
            if (sb.box.contains(e.button.x, e.button.y)) {
              pendingPickSlice_ = sb.index;
              const SDL_Keymod mod = SDL_GetModState();
              pendingPickCtrl_ = (mod & SDL_KMOD_CTRL) != 0;
              pendingPickShift_ = (mod & SDL_KMOD_SHIFT) != 0;
              return true;
            }
          }
          pressedAction_ = actionAt(e.button.x, e.button.y);
          if (pressedAction_ != Action::None) return true;
          if (paintMode_ && body_.contains(e.button.x, e.button.y)) {
            strokeDown_ = true;
            strokeBeginPending_ = true;
            strokeScreen_.push_back({e.button.x, e.button.y});
            return true;
          }
          leftInBody_ = body_.contains(e.button.x, e.button.y);
          pressAt_ = {e.button.x, e.button.y};
        }
        break;
      case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.button == SDL_BUTTON_LEFT) {
          rightScrollBar_.pointerUp();
          if (dragChannel_ >= 0) { dragChannel_ = -1; return true; }
          if (strokeDown_) {
            strokeDown_ = false;
            strokeEndPending_ = true;
            return true;
          }
          if (pressedAction_ != Action::None) {
            if (actionAt(e.button.x, e.button.y) == pressedAction_) pendingAction_ = pressedAction_;
            pressedAction_ = Action::None;
            return true;
          }
          if (leftInBody_) {
            leftInBody_ = false;
            const float dx = e.button.x - pressAt_.x, dy = e.button.y - pressAt_.y;
            if (dx * dx + dy * dy <= 16.f) {
              pendingClick_ = true;
              clickAt_ = {e.button.x, e.button.y};
              const SDL_Keymod mod = SDL_GetModState();
              pendingPickCtrl_ = (mod & SDL_KMOD_CTRL) != 0;
              pendingPickShift_ = (mod & SDL_KMOD_SHIFT) != 0;
            }
          }
        }
        break;
      default: break;
    }
    return false;
  }

  [[nodiscard]] bool visible() const { return visible_; }
  void setDock(std::optional<ToolEngine::SpriteUi::Rect> dock) { dock_ = dock; }
  [[nodiscard]] bool docked() const { return frame_.docked(); }
  [[nodiscard]] ToolEngine::SpriteUi::Rect frameRect() const { return frame_.rect(); }
  [[nodiscard]] ToolEngine::SpriteUi::Rect gripRect() const { return frame_.gripRect(); }
  window_frame::Frame* frameState() { return &frame_; }
  [[nodiscard]] window_frame::Frame& frame() { return frame_; }
  [[nodiscard]] const window_frame::Frame& frame() const { return frame_; }
  void floatAt(ToolEngine::SpriteUi::Vec2 at) { dock_.reset(); frame_.undock(at); }

  // Calcula a moldura e o layout 4-zonas; devolve a caixa central da viewport.
  sui::Box prepare(float winW, float winH) {
    frame_.placeIn(winW, winH, dock_, std::max(460.f, winW * 0.65f), std::max(340.f, winH * 0.65f));
    const ToolEngine::SpriteUi::Rect c = frame_.content();
    rect_ = frame_.minimized() ? sui::Box{} : sui::Box{c.position.x, c.position.y, c.size.x, c.size.y};
    layout_ = tool_shell::computeLayout({rect_.x, rect_.y, rect_.w, rect_.h}, bottomOpen_);
    body_ = {layout_.viewport.x, layout_.viewport.y, layout_.viewport.w, layout_.viewport.h};
    return body_;
  }

  bool draw(SDL_Renderer* renderer, const Values& v, Requests& out) {
    pf_.colors.refresh();
    out.close = closeRequested_;
    out.help = helpRequested_;
    closeRequested_ = helpRequested_ = false;
    visible_ = v.shown;
    if (v.paintMode && !bottomOpen_) bottomOpen_ = true;
    paintMode_ = v.paintMode && v.hasSprite;
    std::copy_n(v.paintColor, 4, lastColor_.begin());

    if (!visible_) {
      pendingAction_ = pressedAction_ = Action::None;
      pendingClick_ = leftInBody_ = false;
      strokeDown_ = strokeBeginPending_ = strokeEndPending_ = false;
      strokeScreen_.clear();
      dragChannel_ = -1;
      frame_.reset();
      return true;
    }

    out.action = pendingAction_;
    pendingAction_ = Action::None;
    out.pivotPreset = std::exchange(pendingPivotPreset_, -1);
    out.selectLayer = std::exchange(pendingSelectLayer_, -1);
    out.toggleLayerVis = std::exchange(pendingToggleLayerVis_, -1);
    out.pickSlice = std::exchange(pendingPickSlice_, -1);
    out.pickMultiCtrl = pendingPickCtrl_;
    out.pickMultiShift = pendingPickShift_;
    if (pendingColor_) {
      out.setColor = true;
      for (int c = 0; c < 4; ++c) out.color[c] = (*pendingColor_)[c];
      pendingColor_.reset();
    }
    out.paintBegin = std::exchange(strokeBeginPending_, false);
    out.paintEnd = std::exchange(strokeEndPending_, false);
    if (!strokeScreen_.empty()) {
      const sui::Box img = imageBox(body_, v.texW, v.texH, zoom_);
      for (const vm::Pixel& p : strokeScreen_) {
        const float u = (p.x - img.x) / std::max(1.f, img.w) * v.texW;
        const float t = (p.y - img.y) / std::max(1.f, img.h) * v.texH;
        out.paintPts.push_back({static_cast<int>(std::floor(u)), static_cast<int>(std::floor(t))});
      }
      strokeScreen_.clear();
    }
    if (pendingClick_) {
      pendingClick_ = false;
      resolveClick(v, out);
    }

    const sui::Box rect = rect_;
    const bool framed = frame_.placed();
    const ToolEngine::SpriteUi::Rect fr = frame_.rect();
    pf_.begin(rect, body_, framed ? &fr : nullptr, sui::handleFor(0));
    auto& clips = pf_.clips;
    auto& list = pf_.list;
    view::ShapeList& chrome = pf_.chrome;
    if (framed) {
      ToolEngine::SpriteUi::Widgets::WindowFrameState st;
      st.active = true;
      st.dragging = frame_.dragging();
      st.docked = frame_.docked();
      auto frameItems = ToolEngine::SpriteUi::Widgets::BuildWindowFrameItems(
          list.owner, frame_.rect(), frame_.metrics(), st, pf_.colors.frame, -2.f, list.paint);
      list.paint += frameItems.size() + 1;
      list.items.insert(list.items.end(), frameItems.begin(), frameItems.end());
    }
    list.items.push_back(sui::Canvas::solidItem(rect.x, rect.y, rect.w, rect.h,
                                                view::premultiplied(pf_.colors.panel), 0.f, list.owner, 0u, list.paint++));
    // Fundo mais escuro na viewport central para destacar a folha de sprites e separar as 4 zonas (secao 6.5).
    if (body_.w > 0.f && body_.h > 0.f) {
      list.items.push_back(sui::Canvas::solidItem(body_.x, body_.y, body_.w, body_.h,
                                                  view::premultiplied(pf_.colors.viewportBg), 0.f, list.owner, 0u, list.paint++));
    }
    if (v.hasSprite && v.image && body_.w >= 1.f && body_.h >= 1.f) {
      sdl_.setView(kSpriteSlot, v.image);
      appendImage(v, list);
    }

    buttons_.clear();
    tabButtons_.clear();
    pivotButtons_.clear();
    layerButtons_.clear();
    sliceRowButtons_.clear();
    swatches_.clear();
    for (auto& cb : channelBoxes_) cb = {};
    hoverTooltip_.clear();

    // Constroi as 4 zonas a partir do layout calculado e do registro unico.
    buildTopBar(v, chrome);
    if (layout_.showLeft) buildLeftBar(v, chrome);
    if (layout_.showRight) buildRightPanel(v, chrome);
    if (layout_.showBottom) buildBottomPanel(v, chrome);

    // Viewport central: grade ou recortes + pivo + colisor + badge de avisos no canto.
    if (v.hasSprite) {
      if (v.alphaMode && v.regions) buildRegions(v, chrome);
      else buildGridAndDoc(v, chrome);
      buildViewportCornerStats(v, chrome);
    } else if (!v.message.empty()) {
      chrome.text({body_.x + body_.w * 0.5f, body_.y + body_.h * 0.5f - 8.f},
                  v.message, kFont, pf_.colors.textDim, true, std::max(40.f, body_.w - 24.f));
    }

    if (!hoverTooltip_.empty()) drawTooltip(chrome);
    if (framed) buildHeader(chrome);
    painter_.append(chrome, 0u, list);
    return view::drawPaintList(renderer, sdl_, extractor_, packet_, frameId_, clips, list);
  }

  [[nodiscard]] static sui::Box imageBox(const sui::Box& body, float texW, float texH, float zoom = 1.f) {
    const float s = std::min(body.w / std::max(1.f, texW), body.h / std::max(1.f, texH)) * std::clamp(zoom, 0.25f, 8.f);
    const float w = texW * s, h = texH * s;
    return {body.x + (body.w - w) * 0.5f, body.y + (body.h - h) * 0.5f, w, h};
  }

private:
  static sui::Box toSui(const tool_shell::Box& b) { return {b.x, b.y, b.w, b.h}; }

  void updateChannelDrag(float mx) {
    if (dragChannel_ < 0 || dragChannel_ > 3) return;
    const sui::Box& b = channelBoxes_[dragChannel_];
    if (b.w <= 1.f) return;
    const float t = std::clamp((mx - b.x) / b.w, 0.f, 1.f);
    std::array<std::uint8_t, 4> next = lastColor_;
    next[static_cast<std::size_t>(dragChannel_)] = static_cast<std::uint8_t>(std::lround(t * 255.f));
    pendingColor_ = next;
  }

  bool isToolActive(const Values& v, Action a) const {
    switch (a) {
      case Action::TogglePivot: return v.pivotMode;
      case Action::ToggleAlpha: return v.alphaMode;
      case Action::ToggleSnapPixel: return v.snapPixel;
      case Action::ModeSelect: return !v.pivotMode && !v.paintMode;
      case Action::PaintPencil: return v.paintMode && v.paintTool == static_cast<int>(sprite_paint::Tool::Pencil);
      case Action::PaintBrush: return v.paintMode && v.paintTool == static_cast<int>(sprite_paint::Tool::Brush);
      case Action::PaintEraser: return v.paintMode && v.paintTool == static_cast<int>(sprite_paint::Tool::Eraser);
      case Action::PaintFill: return v.paintMode && v.paintTool == static_cast<int>(sprite_paint::Tool::Fill);
      case Action::PaintEyedropper: return v.paintMode && v.paintTool == static_cast<int>(sprite_paint::Tool::Eyedropper);
      default: return false;
    }
  }

  bool isToolEnabled(const Values& v, Action a) const {
    if (a == Action::Undo) return v.canUndo;
    if (a == Action::Redo) return v.canRedo;
    if (a == Action::PaintSave || a == Action::ExportJson || a == Action::CropToSlice || a == Action::DuplicateSlice)
      return v.hasSprite;
    return true;
  }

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

  // Barra superior (Arquivo + Undo/Redo + Snap) lida da tabela unica.
  void buildTopBar(const Values& v, view::ShapeList& out) {
    const sui::Box bar = toSui(layout_.top);
    out.line({bar.x, bar.y + bar.h}, {bar.x + bar.w, bar.y + bar.h}, 1.f, pf_.colors.border);
    const float y = bar.y + (bar.h - kBtnH) * 0.5f;
    toolbar_row::ToolbarRow row{out, painter_, bar.x + kPad, y,
                                {pf_.colors.button, pf_.colors.buttonOn, pf_.colors.text, pf_.colors.textDim}};
    const auto& reg = toolRegistry();
    const auto topTools = tool_shell::toolsInZone(reg.data(), reg.size(), tool_shell::Zone::Top);
    const char* prevGroup = nullptr;
    for (const tool_shell::ToolSpec* spec : topTools) {
      if (prevGroup && std::string_view(prevGroup) != spec->group) row.separator();
      prevGroup = spec->group;
      const Action a = static_cast<Action>(spec->id);
      const bool en = spec->implemented && isToolEnabled(v, a);
      const bool on = isToolActive(v, a);
      const sui::Box b = row.iconButton(spec->label, static_cast<tool_icons::Icon>(spec->icon), {.active = on, .dim = !en});
      if (en) buttons_.push_back({b, a});
      if (b.contains(mouse_.x, mouse_.y)) hoverTooltip_ = tool_shell::formatTooltip(editor::T(spec->label), *spec);
    }
    const std::string status = std::to_string(v.cols) + "x" + std::to_string(v.rows) + " #" + std::to_string(v.frame)
                             + " " + std::to_string(static_cast<int>(std::round(zoom_ * 100.f))) + "%";
    if (row.x() + 120.f < bar.x + bar.w) {
      out.text({row.x() + 8.f, y + (kBtnH - kFont) * 0.5f}, status, kFont, pf_.colors.textDim);
    }
    // Botoes de zoom (- / +) no canto direito da barra superior.
    zoomOutBox_ = {bar.x + bar.w - 56.f, y, 24.f, kBtnH};
    zoomInBox_ = {bar.x + bar.w - 28.f, y, 24.f, kBtnH};
    auto drawZoomBtn = [&](const sui::Box& b, const char* lbl) {
      const bool hot = b.contains(mouse_.x, mouse_.y);
      out.rectFilled({b.x - 1.f, b.y - 1.f}, {b.x + b.w + 1.f, b.y + b.h + 1.f}, pf_.colors.border, 5.f);
      out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, hot ? pf_.colors.buttonOn : pf_.colors.button, 4.f);
      out.text({b.x + b.w * 0.5f, b.y + (b.h - kFont) * 0.5f}, lbl, kFont, pf_.colors.text, true);
    };
    drawZoomBtn(zoomOutBox_, "-");
    drawZoomBtn(zoomInBox_, "+");
  }

  // Barra lateral esquerda: apenas ferramentas de manipulacao (botoes 28x28, indicador ativo, hover e tooltip).
  void buildLeftBar(const Values& v, view::ShapeList& out) {
    const sui::Box left = toSui(layout_.left);
    out.line({left.x + left.w, left.y}, {left.x + left.w, left.y + left.h}, 1.f, pf_.colors.border);
    const auto& reg = toolRegistry();
    const auto leftTools = tool_shell::toolsInZone(reg.data(), reg.size(), tool_shell::Zone::Left);
    const float sz = 28.f;
    float y = left.y + 8.f;
    const float x = left.x + (left.w - sz) * 0.5f;
    const char* prevGroup = nullptr;
    for (const tool_shell::ToolSpec* spec : leftTools) {
      if (prevGroup && std::string_view(prevGroup) != spec->group) {
        out.line({left.x + 6.f, y + 2.f}, {left.x + left.w - 6.f, y + 2.f}, 1.f, pf_.colors.border);
        y += 8.f;
      }
      prevGroup = spec->group;
      if (y + sz > left.y + left.h - 4.f) break;
      const Action a = static_cast<Action>(spec->id);
      const bool en = spec->implemented && isToolEnabled(v, a);
      const bool on = isToolActive(v, a);
      const sui::Box b{x, y, sz, sz};
      const bool hov = en && b.contains(mouse_.x, mouse_.y);
      const view::Color bg = on ? pf_.colors.buttonOn : (hov ? pf_.colors.accent : pf_.colors.button);
      const view::Color ink = en ? pf_.colors.text : pf_.colors.textDim;
      out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, bg, ui_style::buttonRadius());
      if (on) {
        out.rectFilled({left.x + 1.f, b.y + 4.f}, {left.x + 4.f, b.y + b.h - 4.f}, pf_.colors.accent, 1.5f);
      }
      tool_icons::drawIcon(out, static_cast<tool_icons::Icon>(spec->icon), b, ink);
      if (en) buttons_.push_back({b, a});
      if (b.contains(mouse_.x, mouse_.y)) hoverTooltip_ = tool_shell::formatTooltip(editor::T(spec->label), *spec);
      y += sz + 5.f;
    }
  }

  // Botao compacto com estado de hover reutilizado no painel direito e inferior.
  sui::Box smallButton(view::ShapeList& out, float x, float y, float w, float h,
                       const std::string& label, Action a, bool active = false, bool enabled = true) {
    const sui::Box b{x, y, w, h};
    const bool hov = enabled && a != Action::None && b.contains(mouse_.x, mouse_.y);
    const view::Color bg = active ? pf_.colors.buttonOn : (hov ? pf_.colors.accent : pf_.colors.button);
    out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, bg, ui_style::buttonRadius());
    out.text({b.x + b.w * 0.5f, b.y + (b.h - kSmallFont) * 0.5f}, label, kSmallFont,
             enabled ? pf_.colors.text : pf_.colors.textDim, true, b.w - 4.f);
    if (enabled && a != Action::None) buttons_.push_back({b, a});
    return b;
  }

  // Painel direito: configuracao em abas (Slice, Pivot, Col, Layers, Warn) + ui_scrollbar.hpp.
  void buildRightPanel(const Values& v, view::ShapeList& out) {
    const sui::Box r = toSui(layout_.right);
    out.line({r.x, r.y}, {r.x, r.y + r.h}, 1.f, pf_.colors.border);

    // Faixa de abas no topo do painel direito.
    static constexpr const char* kTabs[5] = {"Slice", "Pivot", "Col", "Layers", "Warn"};
    const float tabH = 22.f;
    const float tabW = (r.w - 8.f) / 5.f;
    for (int i = 0; i < 5; ++i) {
      const sui::Box tb{r.x + 4.f + i * tabW, r.y + 4.f, tabW - 2.f, tabH};
      out.rectFilled({tb.x, tb.y}, {tb.x + tb.w, tb.y + tb.h},
                     rightTab_ == i ? pf_.colors.buttonOn : pf_.colors.button, ui_style::buttonRadius());
      out.text({tb.x + tb.w * 0.5f, tb.y + (tb.h - kSmallFont) * 0.5f}, kTabs[i], kSmallFont, pf_.colors.text, true);
      tabButtons_.push_back({tb, i});
    }

    const float viewTop = r.y + tabH + 10.f;
    rightViewH_ = std::max(1.f, r.y + r.h - viewTop - 6.f);
    const float contentX = r.x + 6.f;
    const float contentW = std::max(40.f, r.w - 14.f - ui_scrollbar::kWidth);
    float y = viewTop - rightScroll_;
    const float yStart = y;

    auto visibleRow = [&](float ry, float rh) { return ry + rh >= viewTop && ry <= viewTop + rightViewH_; };

    if (rightTab_ == 0) { // --- Aba Slice (Fatiamento + Lista de recortes) ---
      if (visibleRow(y, 20.f)) {
        out.text({contentX, y + 4.f}, "Cols: " + std::to_string(v.cols), kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::ColsMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::ColsPlus);
      }
      y += 24.f;
      if (visibleRow(y, 20.f)) {
        out.text({contentX, y + 4.f}, "Rows: " + std::to_string(v.rows), kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::RowsMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::RowsPlus);
      }
      y += 26.f;
      if (visibleRow(y, 20.f)) {
        smallButton(out, contentX, y, contentW * 0.48f, 20.f, "Rename", Action::BatchRename, false, v.hasSprite);
        smallButton(out, contentX + contentW * 0.52f, y, contentW * 0.48f, 20.f, "All", Action::SelectAllSlices, false, v.hasSprite);
      }
      y += 24.f;
      if (visibleRow(y, 20.f)) {
        smallButton(out, contentX, y, contentW * 0.48f, 20.f, "Resize 0.5x", Action::ResizeHalf, false, v.hasSprite);
        smallButton(out, contentX + contentW * 0.52f, y, contentW * 0.48f, 20.f, "Resize 2x", Action::ResizeDouble, false, v.hasSprite);
      }
      y += 26.f;
      if (v.sheet && !v.sheet->slices.empty()) {
        if (visibleRow(y, 16.f)) out.text({contentX, y}, "Slices (" + std::to_string(v.sheet->slices.size()) + ")", kSmallFont, pf_.colors.textDim);
        y += 18.f;
        for (std::size_t i = 0; i < v.sheet->slices.size(); ++i) {
          if (visibleRow(y, 20.f)) {
            const auto& sl = v.sheet->slices[i];
            const sui::Box sb{contentX, y, contentW, 20.f};
            out.rectFilled({sb.x, sb.y}, {sb.x + sb.w, sb.y + sb.h},
                           sl.selected ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
            out.text({sb.x + 5.f, sb.y + 4.f}, sl.name, kSmallFont, pf_.colors.text, false, sb.w - 10.f);
            sliceRowButtons_.push_back({sb, static_cast<int>(i)});
          }
          y += 22.f;
        }
      }
    } else if (rightTab_ == 1) { // --- Aba Pivot (9 posicoes + Px/Norm + Copiar) ---
      if (visibleRow(y, 16.f)) out.text({contentX, y}, "Pivot 9-Pos", kSmallFont, pf_.colors.textDim);
      y += 18.f;
      const float cell = 24.f;
      const float gx = contentX + (contentW - cell * 3.f - 8.f) * 0.5f;
      static constexpr const char* kP9[9] = {"TL", "T", "TR", "L", "C", "R", "BL", "B", "BR"};
      for (int p = 0; p < 9; ++p) {
        const float px = gx + (p % 3) * (cell + 4.f);
        const float py = y + (p / 3) * (cell + 4.f);
        if (visibleRow(py, cell)) {
          const sui::Box pb{px, py, cell, cell};
          out.rectFilled({pb.x, pb.y}, {pb.x + pb.w, pb.y + pb.h}, pf_.colors.button, 3.f);
          out.text({pb.x + pb.w * 0.5f, pb.y + 6.f}, kP9[p], kSmallFont, pf_.colors.text, true);
          pivotButtons_.push_back({pb, p});
        }
      }
      y += (cell + 4.f) * 3.f + 8.f;
      if (visibleRow(y, 18.f)) {
        char buf[64];
        if (v.pivotInPixels) std::snprintf(buf, sizeof(buf), "Px: %.1f, %.1f", v.pivotX * v.texW / std::max(1, v.cols), v.pivotY * v.texH / std::max(1, v.rows));
        else std::snprintf(buf, sizeof(buf), "Norm: %.2f, %.2f", v.pivotX, v.pivotY);
        out.text({contentX, y}, buf, kSmallFont, pf_.colors.text);
      }
      y += 22.f;
      if (visibleRow(y, 20.f)) smallButton(out, contentX, y, contentW, 20.f, v.pivotInPixels ? "Mode: Pixels" : "Mode: 0..1", Action::TogglePivotUnits);
      y += 24.f;
      if (visibleRow(y, 20.f)) smallButton(out, contentX, y, contentW, 20.f, "Copy Pivot to All", Action::PivotCopyAll, false, v.hasSprite);
      y += 24.f;
    } else if (rightTab_ == 2) { // --- Aba Collider 2D (Caixa / Circulo + Offset) ---
      const auto activeKind = (v.sheet && v.sheet->activeIndex >= 0 && v.sheet->activeIndex < static_cast<int>(v.sheet->slices.size()))
          ? v.sheet->slices[static_cast<std::size_t>(v.sheet->activeIndex)].collider.kind
          : sprite_slicing::ColliderKind::None;
      if (visibleRow(y, 20.f)) {
        const float bw = (contentW - 6.f) / 3.f;
        smallButton(out, contentX, y, bw, 20.f, "Off", Action::ColliderNone, activeKind == sprite_slicing::ColliderKind::None);
        smallButton(out, contentX + bw + 3.f, y, bw, 20.f, "Box", Action::ColliderBox, activeKind == sprite_slicing::ColliderKind::Box);
        smallButton(out, contentX + (bw + 3.f) * 2.f, y, bw, 20.f, "Circle", Action::ColliderCircle, activeKind == sprite_slicing::ColliderKind::Circle);
      }
      y += 26.f;
      if (visibleRow(y, 20.f)) {
        out.text({contentX, y + 4.f}, "Offset X", kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::ColliderOffXMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::ColliderOffXPlus);
      }
      y += 24.f;
      if (visibleRow(y, 20.f)) {
        out.text({contentX, y + 4.f}, "Offset Y", kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::ColliderOffYMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::ColliderOffYPlus);
      }
      y += 26.f;
    } else if (rightTab_ == 3) { // --- Aba Layers (Camadas + Opacidade + Mesclar + Achatar) ---
      if (visibleRow(y, 20.f)) {
        const float bw = (contentW - 6.f) / 3.f;
        smallButton(out, contentX, y, bw, 20.f, "+New", Action::LayerAdd, false, v.hasSprite);
        smallButton(out, contentX + bw + 3.f, y, bw, 20.f, "Merge", Action::LayerMergeDown, false, v.hasSprite);
        smallButton(out, contentX + (bw + 3.f) * 2.f, y, bw, 20.f, "Flat", Action::LayerFlatten, false, v.hasSprite);
      }
      y += 24.f;
      if (visibleRow(y, 20.f)) {
        const int opPct = (v.layers && v.activeLayer >= 0 && v.activeLayer < static_cast<int>(v.layers->size()))
            ? static_cast<int>(std::lround((*v.layers)[static_cast<std::size_t>(v.activeLayer)].opacity * 100.f))
            : 100;
        out.text({contentX, y + 4.f}, "Opacity: " + std::to_string(opPct) + "%", kSmallFont, pf_.colors.text);
        smallButton(out, contentX + contentW - 46.f, y, 20.f, 20.f, "-", Action::LayerOpMinus);
        smallButton(out, contentX + contentW - 22.f, y, 20.f, 20.f, "+", Action::LayerOpPlus);
      }
      y += 26.f;
      if (v.layers) {
        for (int i = static_cast<int>(v.layers->size()) - 1; i >= 0; --i) {
          if (visibleRow(y, 22.f)) {
            const auto& L = (*v.layers)[static_cast<std::size_t>(i)];
            const sui::Box vb{contentX, y, 20.f, 20.f};
            const sui::Box rb{contentX + 24.f, y, std::max(20.f, contentW - 24.f), 20.f};
            out.rectFilled({vb.x, vb.y}, {vb.x + vb.w, vb.y + vb.h}, L.visible ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
            out.text({vb.x + 10.f, vb.y + 4.f}, L.visible ? "V" : "-", kSmallFont, pf_.colors.text, true);
            out.rectFilled({rb.x, rb.y}, {rb.x + rb.w, rb.y + rb.h}, i == v.activeLayer ? pf_.colors.buttonOn : pf_.colors.button, 3.f);
            out.text({rb.x + 5.f, rb.y + 4.f}, L.name, kSmallFont, pf_.colors.text, false, rb.w - 8.f);
            layerButtons_.push_back({vb, rb, i});
          }
          y += 24.f;
        }
      }
    } else { // --- Aba Warn (Avisos de sobreposicao e recorte vazio) ---
      const std::size_t nWarn = v.warnings ? v.warnings->size() : 0;
      if (visibleRow(y, 18.f)) {
        out.text({contentX, y}, nWarn == 0 ? "No warnings" : (std::to_string(nWarn) + " warning(s)"), kSmallFont,
                 nWarn == 0 ? pf_.colors.textDim : view::Rgba(255, 190, 70, 255));
      }
      y += 22.f;
      if (v.warnings) {
        for (const auto& w : *v.warnings) {
          if (visibleRow(y, 18.f)) {
            const std::string msg = w.kind == sprite_slicing::SliceWarning::Kind::Overlap
                ? ("Overlap: #" + std::to_string(w.sliceA) + " & #" + std::to_string(w.sliceB))
                : ("Empty slice #" + std::to_string(w.sliceA));
            out.text({contentX, y}, msg, kSmallFont, view::Rgba(255, 190, 70, 255), false, contentW);
          }
          y += 18.f;
        }
      }
    }

    rightContentH_ = std::max(0.f, y - yStart);
    rightScroll_ = ui_scrollbar::clampScroll(rightScroll_, rightContentH_, rightViewH_);
    rightScrollBar_.layout({r.x + r.w - ui_scrollbar::kWidth - ui_scrollbar::kInset, viewTop, ui_scrollbar::kWidth, rightViewH_},
                           rightContentH_, rightViewH_);
    for (const auto& q : rightScrollBar_.quads(palette::active(), rightScroll_)) {
      if (q.rect.w > 0.f && q.rect.h > 0.f) {
        out.rectFilled({q.rect.x, q.rect.y}, {q.rect.x + q.rect.w, q.rect.y + q.rect.h},
                       view::rgbaF(q.color.r, q.color.g, q.color.b, 0.85f), 3.f);
      }
    }
  }

  // Painel inferior recolhivel: pintura (tabela unica) + seletor de cor RGBA com canal Alfa (#61).
  void buildBottomPanel(const Values& v, view::ShapeList& out) {
    const sui::Box hdr = toSui(layout_.bottomHeader);
    out.line({hdr.x, hdr.y}, {hdr.x + hdr.w, hdr.y}, 1.f, pf_.colors.border);
    out.rectFilled({hdr.x, hdr.y}, {hdr.x + hdr.w, hdr.y + hdr.h}, pf_.colors.button, 0.f);
    tool_icons::drawIcon(out, layout_.bottomOpen ? tool_icons::Icon::ChevronDown : tool_icons::Icon::ChevronUp,
                         {hdr.x + 4.f, hdr.y + 2.f, 18.f, 18.f}, pf_.colors.text);
    out.text({hdr.x + 26.f, hdr.y + (hdr.h - kSmallFont) * 0.5f},
             layout_.bottomOpen ? "Paint & Color (RGBA)" : "Paint & Color (click to expand)",
             kSmallFont, pf_.colors.text);
    if (!layout_.bottomOpen || layout_.bottomBody.empty()) return;

    const sui::Box body = toSui(layout_.bottomBody);
    const auto& reg = toolRegistry();
    const auto paintTools = tool_shell::toolsInZone(reg.data(), reg.size(), tool_shell::Zone::Bottom);
    float x = body.x + kPad;
    const float y0 = body.y + 6.f;
    for (const tool_shell::ToolSpec* spec : paintTools) {
      const Action a = static_cast<Action>(spec->id);
      const bool on = isToolActive(v, a);
      const sui::Box b{x, y0, 26.f, 24.f};
      out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, on ? pf_.colors.buttonOn : pf_.colors.button, ui_style::buttonRadius());
      tool_icons::drawIcon(out, static_cast<tool_icons::Icon>(spec->icon), b, pf_.colors.text);
      buttons_.push_back({b, a});
      if (b.contains(mouse_.x, mouse_.y)) hoverTooltip_ = tool_shell::formatTooltip(editor::T(spec->label), *spec);
      x += 30.f;
    }

    // Controles de forma, tamanho e tolerancia do balde na linha de baixo a esquerda.
    const float y1 = y0 + 28.f;
    float x1 = body.x + kPad;
    smallButton(out, x1, y1, 44.f, 20.f, v.brushRound ? "Round" : "Square", Action::ToggleBrushShape);
    x1 += 48.f;
    out.text({x1, y1 + 4.f}, "Sz:" + std::to_string(v.brushSize), kSmallFont, pf_.colors.textDim);
    x1 += 36.f;
    smallButton(out, x1, y1, 18.f, 20.f, "-", Action::BrushSizeMinus);
    smallButton(out, x1 + 20.f, y1, 18.f, 20.f, "+", Action::BrushSizePlus);
    x1 += 44.f;
    out.text({x1, y1 + 4.f}, "Tol:" + std::to_string(v.fillTolerance), kSmallFont, pf_.colors.textDim);
    x1 += 44.f;
    smallButton(out, x1, y1, 18.f, 20.f, "-", Action::FillTolMinus);
    smallButton(out, x1 + 20.f, y1, 18.f, 20.f, "+", Action::FillTolPlus);

    // Seletor de cor RGBA com canal Alfa (#61) a direita da faixa inferior.
    const float pickerX = std::max(x + 12.f, x1 + 50.f);
    if (pickerX + 140.f <= body.x + body.w) {
      // Amostra da cor atual (com fundo xadrez para evidenciar o canal alfa).
      const sui::Box prev{pickerX, y0, 32.f, 48.f};
      out.rectFilled({prev.x, prev.y}, {prev.x + prev.w, prev.y + prev.h}, view::Rgba(170, 170, 170, 255), 3.f);
      out.rectFilled({prev.x, prev.y}, {prev.x + prev.w * 0.5f, prev.y + prev.h * 0.5f}, view::Rgba(110, 110, 110, 255), 0.f);
      out.rectFilled({prev.x + prev.w * 0.5f, prev.y + prev.h * 0.5f}, {prev.x + prev.w, prev.y + prev.h}, view::Rgba(110, 110, 110, 255), 0.f);
      out.rectFilled({prev.x, prev.y}, {prev.x + prev.w, prev.y + prev.h},
                     view::Rgba(v.paintColor[0], v.paintColor[1], v.paintColor[2], v.paintColor[3]), 3.f);

      static constexpr const char* kChNames[4] = {"R", "G", "B", "A"};
      const view::Color kChCol[4] = {
        view::Rgba(220, 70, 70, 255), view::Rgba(70, 200, 90, 255),
        view::Rgba(70, 140, 235, 255), view::Rgba(220, 220, 220, 255),
      };
      const float sliderX = pickerX + 40.f;
      const float sliderW = std::min(130.f, std::max(50.f, body.x + body.w - sliderX - 42.f));
      for (int c = 0; c < 4; ++c) {
        const float sy = y0 + c * 13.f;
        out.text({sliderX - 12.f, sy}, kChNames[c], kSmallFont, pf_.colors.textDim);
        const sui::Box sb{sliderX, sy + 2.f, sliderW, 9.f};
        channelBoxes_[c] = sb;
        out.rectFilled({sb.x, sb.y}, {sb.x + sb.w, sb.y + sb.h}, pf_.colors.button, 2.f);
        const float fillW = sb.w * (static_cast<float>(v.paintColor[c]) / 255.f);
        if (fillW > 0.5f) out.rectFilled({sb.x, sb.y}, {sb.x + fillW, sb.y + sb.h}, kChCol[c], 2.f);
        out.text({sb.x + sb.w + 4.f, sy}, std::to_string(v.paintColor[c]), kSmallFont, pf_.colors.textDim);
      }

      // Swatches rapidos se sobrar largura.
      const float swX = sliderX + sliderW + 34.f;
      if (swX + 56.f <= body.x + body.w) {
        static constexpr std::array<std::array<std::uint8_t, 4>, 8> kPalette = {{
          {255, 255, 255, 255}, {0, 0, 0, 255}, {230, 60, 60, 255}, {60, 200, 90, 255},
          {65, 140, 240, 255}, {245, 210, 60, 255}, {200, 90, 230, 255}, {255, 255, 255, 128},
        }};
        for (int i = 0; i < 8; ++i) {
          const sui::Box sw{swX + (i % 4) * 14.f, y0 + (i / 4) * 16.f, 12.f, 12.f};
          out.rectFilled({sw.x, sw.y}, {sw.x + sw.w, sw.y + sw.h},
                         view::Rgba(kPalette[i][0], kPalette[i][1], kPalette[i][2], kPalette[i][3]), 2.f);
          swatches_.push_back({sw, kPalette[i]});
        }
      }
    }
  }

  // Grade, recortes do documento, pivo em cruz (#27) e preview de colisor 2D (#38).
  void buildGridAndDoc(const Values& v, view::ShapeList& out) const {
    const sui::Box img = imageBox(body_, v.texW, v.texH, zoom_);
    const float cw = img.w / static_cast<float>(std::max(1, v.cols));
    const float ch = img.h / static_cast<float>(std::max(1, v.rows));
    for (int c = 0; c <= v.cols; ++c) out.line({img.x + cw * c, img.y}, {img.x + cw * c, img.y + img.h}, 1.f, kGrid);
    for (int r = 0; r <= v.rows; ++r) out.line({img.x, img.y + ch * r}, {img.x + img.w, img.y + ch * r}, 1.f, kGrid);
    const int fc = v.frame % std::max(1, v.cols), fr = v.frame / std::max(1, v.cols);
    const float x0 = img.x + cw * fc, y0 = img.y + ch * fr;
    out.rectFilled({x0, y0}, {x0 + cw, y0 + ch}, kFrame);
    // Cruz do pivo (#27)
    const float px = x0 + cw * v.pivotX, py = y0 + ch * v.pivotY;
    const view::Color pc = v.pivotMode ? kPivotOn : kPivot;
    out.line({px - 7.f, py}, {px + 7.f, py}, 1.5f, pc);
    out.line({px, py - 7.f}, {px, py + 7.f}, 1.5f, pc);
    out.circle({px, py}, 5.f, kPivotRing, 1.f);

    // Preview dos recortes e colisores 2D do documento (#38).
    if (v.sheet && !v.sheet->slices.empty()) {
      const float sx = img.w / std::max(1.f, v.texW), sy = img.h / std::max(1.f, v.texH);
      for (const auto& sl : v.sheet->slices) {
        const vm::Pixel a{img.x + sl.rect.x * sx, img.y + sl.rect.y * sy};
        const vm::Pixel b{a.x + sl.rect.w * sx, a.y + sl.rect.h * sy};
        if (sl.selected) out.rectFilled(a, b, view::Rgba(90, 220, 140, 40));
        if (sl.collider.kind == sprite_slicing::ColliderKind::Box) {
          const float cx = (a.x + b.x) * 0.5f + sl.collider.offsetX * sx;
          const float cy = (a.y + b.y) * 0.5f + sl.collider.offsetY * sy;
          const float hw = sl.collider.width * 0.5f * sx, hh = sl.collider.height * 0.5f * sy;
          out.line({cx - hw, cy - hh}, {cx + hw, cy - hh}, 1.5f, kCollider);
          out.line({cx + hw, cy - hh}, {cx + hw, cy + hh}, 1.5f, kCollider);
          out.line({cx + hw, cy + hh}, {cx - hw, cy + hh}, 1.5f, kCollider);
          out.line({cx - hw, cy + hh}, {cx - hw, cy - hh}, 1.5f, kCollider);
        } else if (sl.collider.kind == sprite_slicing::ColliderKind::Circle) {
          const float cx = (a.x + b.x) * 0.5f + sl.collider.offsetX * sx;
          const float cy = (a.y + b.y) * 0.5f + sl.collider.offsetY * sy;
          out.circle({cx, cy}, sl.collider.radius * std::min(sx, sy), kCollider, 1.5f);
        }
      }
    }
  }

  void buildViewportCornerStats(const Values& v, view::ShapeList& out) const {
    const std::size_t nw = v.warnings ? v.warnings->size() : 0;
    std::string info = std::to_string(static_cast<int>(v.texW)) + "x" + std::to_string(static_cast<int>(v.texH)) + " px";
    if (nw > 0) info += "  |  ! " + std::to_string(nw) + " warn";
    const float pw = painter_.measure(info, kSmallFont) + 14.f;
    const float px = body_.x + 8.f, py = body_.y + body_.h - 24.f;
    out.rectFilled({px, py}, {px + pw, py + 18.f}, view::Rgba(18, 20, 26, 205), 4.f);
    out.text({px + 7.f, py + 3.f}, info, kSmallFont,
             nw > 0 ? view::Rgba(255, 196, 72, 255) : pf_.colors.textDim);
  }

  void buildRegions(const Values& v, view::ShapeList& out) const {
    const sui::Box img = imageBox(body_, v.texW, v.texH, zoom_);
    const float sx = img.w / std::max(1.f, v.texW), sy = img.h / std::max(1.f, v.texH);
    for (std::size_t i = 0; i < v.regions->size(); ++i) {
      const sprite_slicing::Rect& r = (*v.regions)[i];
      const vm::Pixel a{img.x + r.x * sx, img.y + r.y * sy}, b{a.x + r.w * sx, a.y + r.h * sy};
      if (static_cast<int>(i) == v.frameRegion) out.rectFilled(a, b, kFrame);
      out.line(a, {b.x, a.y}, 1.f, kGrid);
      out.line({b.x, a.y}, b, 1.f, kGrid);
      out.line(b, {a.x, b.y}, 1.f, kGrid);
      out.line({a.x, b.y}, a, 1.f, kGrid);
    }
  }

  void drawTooltip(view::ShapeList& out) const {
    const float tw = painter_.measure(hoverTooltip_, kSmallFont) + 12.f;
    const float tx = std::clamp(mouse_.x + 12.f, rect_.x + 4.f, std::max(rect_.x + 4.f, rect_.x + rect_.w - tw - 4.f));
    const float ty = std::clamp(mouse_.y - 22.f, rect_.y + 4.f, std::max(rect_.y + 4.f, rect_.y + rect_.h - 22.f));
    out.rectFilled({tx, ty}, {tx + tw, ty + 18.f}, view::Rgba(24, 26, 32, 240), 3.f);
    out.text({tx + 6.f, ty + 3.f}, hoverTooltip_, kSmallFont, view::Rgba(240, 244, 250, 255));
  }

  void resolveRegionClick(const Values& v, const sui::Box& img, Requests& out) {
    const float px = (clickAt_.x - img.x) / img.w * v.texW, py = (clickAt_.y - img.y) / img.h * v.texH;
    for (std::size_t i = 0; i < v.regions->size(); ++i) {
      const sprite_slicing::Rect& r = (*v.regions)[i];
      if (px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h) { out.pickRegion = static_cast<int>(i); return; }
    }
  }

  void resolveClick(const Values& v, Requests& out) {
    if (!v.hasSprite) return;
    const sui::Box img = imageBox(body_, v.texW, v.texH, zoom_);
    const float x = clickAt_.x, y = clickAt_.y;
    if (x < img.x || x > img.x + img.w || y < img.y || y > img.y + img.h) return;
    if (v.alphaMode && v.regions) { resolveRegionClick(v, img, out); return; }
    const float u = (x - img.x) / img.w * static_cast<float>(v.cols);
    const float t = (y - img.y) / img.h * static_cast<float>(v.rows);
    const int col = std::clamp(static_cast<int>(u), 0, v.cols - 1);
    const int row = std::clamp(static_cast<int>(t), 0, v.rows - 1);
    if (v.pivotMode) {
      out.setPivot = true;
      out.pivotX = std::clamp(u - static_cast<float>(col), 0.f, 1.f);
      out.pivotY = std::clamp(t - static_cast<float>(row), 0.f, 1.f);
      if (col != v.frame % v.cols || row != v.frame / v.cols) out.setPivot = false;
    } else {
      out.pickFrame = row * v.cols + col;
    }
  }

  bool frameDown(float x, float y) {
    const window_frame::Event ev = frame_.buttonAt({x, y});
    if (ev == window_frame::Event::Close) closeRequested_ = true;
    if (ev == window_frame::Event::Help) helpRequested_ = true;
    return ev != window_frame::Event::None;
  }

  [[nodiscard]] Action actionAt(float x, float y) const {
    for (const Button& b : buttons_)
      if (b.box.contains(x, y)) return b.action;
    return Action::None;
  }

  void buildHeader(view::ShapeList& out) {
    const ToolEngine::SpriteUi::Rect head = frame_.header();
    const ToolEngine::SpriteUi::Rect grip = frame_.gripRect();
    const ToolEngine::SpriteUi::Rect help = frame_.helpRect();
    const vm::Pixel hc{help.position.x + help.size.x * 0.5f, help.position.y + help.size.y * 0.5f};
    const editor::palette::Rgb hb = editor::window_help_icon::BubbleRgb(help);
    out.circleFilled(hc, help.size.x * 0.5f, view::rgbaF(hb.r, hb.g, hb.b, 1.f));
    out.text({hc.x, hc.y - kFont * 0.62f}, "?", kFont, pf_.colors.text, true);
    const float tx = frame_.titleTextX();
    const float ty = head.position.y + (head.size.y - kTitleFont) * 0.5f;
    out.text({tx, ty}, editor::T("Sprite Editor"), kTitleFont, pf_.colors.text);
    out.text({tx + 0.7f, ty}, editor::T("Sprite Editor"), kTitleFont, pf_.colors.text);
    const float cx = grip.position.x + grip.size.x * 0.5f, cy = grip.position.y + grip.size.y * 0.5f;
    for (int c = 0; c < 2; ++c) {
      for (int r = 0; r < 3; ++r) {
        const vm::Pixel a{cx - 3.f + 4.f * static_cast<float>(c), cy - 4.f + 4.f * static_cast<float>(r)};
        out.rectFilled(a, {a.x + 2.f, a.y + 2.f}, pf_.colors.textDim);
      }
    }
  }

  struct Button { sui::Box box; Action action = Action::None; };
  struct TabButton { sui::Box box; int tab = 0; };
  struct PivotButton { sui::Box box; int preset = 0; };
  struct LayerButton { sui::Box visBox; sui::Box rowBox; int index = 0; };
  struct SliceRowButton { sui::Box box; int index = 0; };
  struct SwatchButton { sui::Box box; std::array<std::uint8_t, 4> rgba{}; };

  inline static view::Color kGrid = view::Rgba(120, 200, 255, 170);
  inline static view::Color kFrame = view::Rgba(255, 200, 40, 60);
  inline static view::Color kPivot = view::Rgba(255, 90, 90, 255);
  inline static view::Color kPivotOn = view::Rgba(255, 220, 60, 255);
  inline static view::Color kPivotRing = view::Rgba(20, 20, 20, 220);
  inline static view::Color kCollider = view::Rgba(80, 240, 140, 230);

  sui::Box rect_{};
  sui::Box body_{};
  tool_shell::ShellLayout layout_{};
  bool bottomOpen_ = false;   // painel inferior recolhivel (plano 53 secao 0 regra 4)
  int rightTab_ = 0;          // 0=Slice, 1=Pivot, 2=Col, 3=Layers, 4=Warn
  float rightScroll_ = 0.f;
  float rightContentH_ = 0.f;
  float rightViewH_ = 1.f;
  ui_scrollbar::Scrollbar rightScrollBar_;

  bool visible_ = false;
  window_frame::Frame frame_;
  panel_frame::PanelFrame pf_;
  std::optional<ToolEngine::SpriteUi::Rect> dock_;
  bool closeRequested_ = false;
  bool helpRequested_ = false;
  Action pendingAction_ = Action::None;
  Action pressedAction_ = Action::None;
  int pendingPivotPreset_ = -1;
  int pendingSelectLayer_ = -1;
  int pendingToggleLayerVis_ = -1;
  int pendingPickSlice_ = -1;
  bool pendingPickCtrl_ = false;
  bool pendingPickShift_ = false;
  std::optional<std::array<std::uint8_t, 4>> pendingColor_;
  std::array<std::uint8_t, 4> lastColor_{255, 255, 255, 255};
  int dragChannel_ = -1;
  std::array<sui::Box, 4> channelBoxes_{};

  bool leftInBody_ = false;
  bool pendingClick_ = false;
  bool paintMode_ = false;
  bool strokeDown_ = false;
  bool strokeBeginPending_ = false;
  bool strokeEndPending_ = false;
  std::vector<vm::Pixel> strokeScreen_;
  vm::Pixel pressAt_{};
  vm::Pixel clickAt_{};
  vm::Pixel mouse_{};
  std::string hoverTooltip_;

  std::vector<Button> buttons_;
  std::vector<TabButton> tabButtons_;
  std::vector<PivotButton> pivotButtons_;
  std::vector<LayerButton> layerButtons_;
  std::vector<SliceRowButton> sliceRowButtons_;
  std::vector<SwatchButton> swatches_;
  sui::Box zoomOutBox_{}, zoomInBox_{};
  float zoom_ = 1.f;

  view::ShapePainter painter_;
  sui::SpriteUiSdlRenderer& sdl_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;
};

} // namespace editor::sprite_editor_panel
