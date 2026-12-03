#pragma once

// Janela Mesh Editor (plano 43, escopo 3, fatias 1 e 2). Moldura SpriteUI, barra com os modos Vertice, Aresta e Face, e
// uma celula com a imagem da malha isolada. O painel nao guarda a camera nem a malha: a orbita, o zoom, o modo e a
// selecao saem em Requests e o Editor atualiza no quadro seguinte. O host projeta os elementos (Values::px) e o painel
// desenha os marcadores e escolhe o elemento clicado (pick pela distancia na tela). As operacoes entram nas proximas fatias.
//
// Como funciona:
//   prepare:     monta a moldura e devolve a area do corpo (abaixo da barra).
//   handleEvent: guarda cliques, arraste (botao direito ou do meio = orbita) e roda do mouse para o proximo draw.
//   draw:        desenha a moldura, a barra, a imagem (Conter) e devolve os pedidos do quadro.

#include "panel_frame.hpp"
#include "window_palette.hpp"
#include "theme_colors.hpp"
#include "i18n.hpp"
#include "scene_view_model.hpp"
#include "tool_icons.hpp"
#include "toolbar_row.hpp"
#include "spriteui_host.hpp"
#include "sui_panel.hpp"
#include "view_painter.hpp"
#include "view_shapes.hpp"
#include "window_frame.hpp"

#include "SpriteUi/Elements/Image.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace editor::mesh_editor_panel {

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
// Slot da imagem da malha no SpriteUI: 0 = Scene e 1..2 = Game (ver game_view_panel.hpp).
inline constexpr std::uint32_t kMeshSlot = 3;
// Modos de selecao da malha: 0 = vertice, 1 = aresta, 2 = face.
inline constexpr int kModeCount = 3;
// Distancia maxima (pixels) entre o clique e um elemento para ele ser escolhido.
inline constexpr float kPickRadius = 8.f;

// Dados do quadro que o host passa ao painel (nada e guardado entre quadros).
struct Values {
  bool shown = false;
  bool hasMesh = false;                    // ha uma imagem valida da malha
  int mode = 0;                            // 0 = vertice, 1 = aresta, 2 = face
  sui::ViewImage image;                    // textura da malha isolada
  float texW = 1.f, texH = 1.f;
  std::string message;                     // sem malha: aviso no centro
  std::string note;                        // aviso no canto inferior do corpo (ex.: overlay desligado em malha grande)
  // Overlay, paralelo: px[i] e o vertice, o centro da face ou a ponta A da aresta (pxB[i] = ponta B, so no modo aresta);
  // ids[i] e o indice do elemento na malha; sel[i] = 1 quando ele esta selecionado. Pontos fora da janela nao entram.
  std::vector<vm::Pixel> px, pxB;
  std::vector<std::uint32_t> ids;
  std::vector<std::uint8_t> sel;
  // Botoes de operacao: habilitados pelo host (extrudar exige face selecionada; desfazer/refazer exigem historico).
  bool canExtrude = false, canUndo = false, canRedo = false;
};

// Operacoes da barra (Requests::action). Extrudir, desfazer, refazer e salvar.
inline constexpr int kActExtrude = 0, kActUndo = 1, kActRedo = 2, kActSave = 3;

// Pedidos que o painel devolve ao host: troca de modo, orbita (pixels), zoom (passos da roda), moldura (X e ?) e pick.
struct Requests {
  int setMode = -1;                        // -1 = nada
  float orbitX = 0.f, orbitY = 0.f;        // arraste com o botao direito ou do meio
  float zoom = 0.f;                        // passos da roda do mouse
  bool close = false, help = false;
  bool select = false;                     // clique na malha: escolhe selectIndex (-1 = clique no vazio)
  int selectIndex = -1;                    // id do elemento (Values::ids) sob o clique
  bool selectAdd = false;                  // Ctrl ou Shift: alterna o elemento em vez de substituir a selecao
  int action = -1;                         // kActExtrude..kActSave: botao da barra clicado neste quadro (-1 = nenhum)
};

// Arestas unicas (a < b) de uma lista de triangulos: uma aresta compartilhada por dois triangulos aparece uma vez.
inline std::vector<std::pair<std::uint32_t, std::uint32_t>> uniqueEdges(const std::vector<std::uint32_t>& idx) {
  std::vector<std::uint64_t> keys;
  keys.reserve(idx.size());
  for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
    for (std::size_t k = 0; k < 3; ++k) {
      const std::uint32_t a = idx[t + k], b = idx[t + (k + 1) % 3];
      if (a == b) continue;   // triangulo degenerado
      keys.push_back(a < b ? (std::uint64_t{a} << 32) | b : (std::uint64_t{b} << 32) | a);
    }
  std::sort(keys.begin(), keys.end());
  keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
  std::vector<std::pair<std::uint32_t, std::uint32_t>> out;
  out.reserve(keys.size());
  for (const std::uint64_t key : keys) out.push_back({static_cast<std::uint32_t>(key >> 32), static_cast<std::uint32_t>(key & 0xffffffffu)});
  return out;
}

// Distancia de um ponto ao segmento ab, em pixels.
inline float segmentDistance(vm::Pixel p, vm::Pixel a, vm::Pixel b) {
  const float vx = b.x - a.x, vy = b.y - a.y, len2 = vx * vx + vy * vy;
  const float t = len2 > 0.f ? std::clamp(((p.x - a.x) * vx + (p.y - a.y) * vy) / len2, 0.f, 1.f) : 0.f;
  const float dx = a.x + vx * t - p.x, dy = a.y + vy * t - p.y;
  return std::sqrt(dx * dx + dy * dy);
}

// Indice (em Values::px) do elemento mais proximo do clique, ou -1 se nenhum estiver a menos de kPickRadius.
// Em modo aresta a distancia e medida ate o segmento; nos outros modos, ate o ponto.
inline int nearestIndex(const Values& v, vm::Pixel p) {
  const bool segments = v.pxB.size() == v.px.size();
  int best = -1;
  float bestD = kPickRadius;
  for (std::size_t i = 0; i < v.px.size(); ++i) {
    const float d = segments ? segmentDistance(p, v.px[i], v.pxB[i]) : std::hypot(p.x - v.px[i].x, p.y - v.px[i].y);
    if (d <= bestD) { bestD = d; best = static_cast<int>(i); }
  }
  return best;
}

class MeshEditorPanel {
public:
  MeshEditorPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : painter_{text}, sdl_{sdl} {}
  MeshEditorPanel(const MeshEditorPanel&) = delete;
  MeshEditorPanel& operator=(const MeshEditorPanel&) = delete;

  // Eventos do SDL. A moldura (X, "?", grip) e tratada aqui; orbita, zoom e modo viram pedidos do proximo draw.
  // Devolve true quando o evento foi da moldura ou de um botao da barra.
  bool handleEvent(const SDL_Event& e) {
    switch (e.type) {
      case SDL_EVENT_MOUSE_MOTION:
        mouse_ = {e.motion.x, e.motion.y};
        if (orbiting_) { pendingOrbitX_ += e.motion.xrel; pendingOrbitY_ += e.motion.yrel; }
        break;
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button == SDL_BUTTON_LEFT) {
          if (frameDown(e.button.x, e.button.y)) return true;
          pressedMode_ = modeAt(e.button.x, e.button.y);
          if (pressedMode_ >= 0) return true;
          pressedAction_ = actionAt(e.button.x, e.button.y);
          if (pressedAction_ >= 0) return true;
          // Clique na area da malha: vira pick se o ponteiro nao andar (ver SDL_EVENT_MOUSE_BUTTON_UP).
          leftInBody_ = body_.contains(e.button.x, e.button.y);
          pressAt_ = {e.button.x, e.button.y};
        } else if (e.button.button == SDL_BUTTON_RIGHT || e.button.button == SDL_BUTTON_MIDDLE) {
          if (body_.contains(e.button.x, e.button.y)) { orbiting_ = true; return true; }
        }
        break;
      case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.button == SDL_BUTTON_LEFT && pressedMode_ >= 0) {
          if (modeAt(e.button.x, e.button.y) == pressedMode_) pendingMode_ = pressedMode_;
          pressedMode_ = -1;
          return true;
        }
        if (e.button.button == SDL_BUTTON_LEFT && pressedAction_ >= 0) {
          if (actionAt(e.button.x, e.button.y) == pressedAction_) pendingAction_ = pressedAction_;
          pressedAction_ = -1;
          return true;
        }
        if (e.button.button == SDL_BUTTON_LEFT && leftInBody_) {
          leftInBody_ = false;
          const float dx = e.button.x - pressAt_.x, dy = e.button.y - pressAt_.y;
          if (dx * dx + dy * dy <= 16.f) {   // ate 4 pixels de tolerancia: e clique, nao arraste
            pendingPick_ = true;
            pickAt_ = {e.button.x, e.button.y};
            pickAdd_ = (SDL_GetModState() & (SDL_KMOD_CTRL | SDL_KMOD_SHIFT)) != 0;
          }
        }
        if (e.button.button == SDL_BUTTON_RIGHT || e.button.button == SDL_BUTTON_MIDDLE) orbiting_ = false;
        break;
      case SDL_EVENT_MOUSE_WHEEL:
        if (body_.contains(mouse_.x, mouse_.y)) { pendingZoom_ += e.wheel.y; return true; }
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

  // Desenha a moldura, a barra e a imagem. Os pedidos do quadro saem em `out`.
  bool draw(SDL_Renderer* renderer, const Values& v, Requests& out) {
    pf_.colors.refresh();
    out.close = closeRequested_;
    out.help = helpRequested_;
    closeRequested_ = helpRequested_ = false;
    visible_ = v.shown;
    if (!visible_) {
      orbiting_ = leftInBody_ = pendingPick_ = false;
      pendingOrbitX_ = pendingOrbitY_ = pendingZoom_ = 0.f;
      pendingMode_ = pressedMode_ = -1;
      pendingAction_ = pressedAction_ = -1;
      frame_.reset();
      return true;
    }
    out.orbitX = pendingOrbitX_; out.orbitY = pendingOrbitY_; out.zoom = pendingZoom_;
    pendingOrbitX_ = pendingOrbitY_ = pendingZoom_ = 0.f;
    out.setMode = pendingMode_;
    pendingMode_ = -1;
    out.action = pendingAction_;
    pendingAction_ = -1;
    if (pendingPick_) {   // o pick usa os pontos deste quadro (o host projetou a malha antes de chamar draw)
      pendingPick_ = false;
      out.select = true;
      out.selectAdd = pickAdd_;
      const int i = nearestIndex(v, pickAt_);
      out.selectIndex = i >= 0 && static_cast<std::size_t>(i) < v.ids.size() ? static_cast<int>(v.ids[static_cast<std::size_t>(i)]) : -1;
    }

    const sui::Box rect = rect_;
    const bool framed = frame_.placed();
    const sui::Box bar{rect.x, rect.y, rect.w, kToolbarH};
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
      auto frameItems = ToolEngine::SpriteUi::Widgets::BuildWindowFrameItems(list.owner, frame_.rect(), frame_.metrics(), st, pf_.colors.frame, -2.f, list.paint);
      list.paint += frameItems.size() + 1;
      list.items.insert(list.items.end(), frameItems.begin(), frameItems.end());
    }
    list.items.push_back(sui::Canvas::solidItem(rect.x, rect.y, rect.w, rect.h, view::premultiplied(pf_.colors.panel), 0.f, list.owner, 0u, list.paint++));
    if (v.hasMesh && v.image && body_.w >= 1.f && body_.h >= 1.f) {
      sdl_.setView(kMeshSlot, v.image);
      appendImage(v, list);
    }
    buildToolbar(v, bar, chrome);
    buildOverlay(v, chrome);
    if (!v.hasMesh && !v.message.empty()) {
      chrome.text({body_.x + body_.w * 0.5f, body_.y + body_.h * 0.5f - 8.f}, v.message, kFont, pf_.colors.textDim, true, body_.w - 24.f);
    }
    if (!v.note.empty()) chrome.text({body_.x + kPad, body_.y + body_.h - kFont - 6.f}, v.note, kFont, pf_.colors.textDim, false, body_.w - 2.f * kPad);
    if (framed) buildHeader(chrome);
    painter_.append(chrome, 0u, list);
    return view::drawPaintList(renderer, sdl_, extractor_, packet_, frameId_, clips, list);
  }

private:
  // Marcadores do overlay: vertices e centros de face como pontos; arestas como linhas. Selecionado = cor de destaque.
  void buildOverlay(const Values& v, view::ShapeList& out) const {
    if (!v.hasMesh) return;
    const bool lines = v.mode == 1 && v.pxB.size() == v.px.size();
    for (std::size_t i = 0; i < v.px.size(); ++i) {
      const bool on = i < v.sel.size() && v.sel[i] != 0;
      if (lines) out.line(v.px[i], v.pxB[i], on ? 2.5f : 1.f, on ? kSelEdge : kEdge);
      else out.circleFilled(v.px[i], on ? 4.f : 2.5f, on ? (v.mode == 2 ? kSelFace : kSelVert) : kDot);
    }
  }

  // Imagem da malha no corpo: Conter (letterbox) pelo elemento Image da biblioteca.
  void appendImage(const Values& v, view::PaintList& list) const {
    Elm::ImageSource src;
    src.textureSlice = sui::kViewSliceBase + kMeshSlot;
    src.textureSize = {v.texW, v.texH};
    src.loaded = static_cast<bool>(v.image);
    src.fit = Elm::ImageFit::Contain;
    const SU::Rect content{{body_.x, body_.y}, {body_.w, body_.h}};
    const std::vector<SR::UIRenderItem> built =
        Elm::BuildImageSourceItems(list.owner, content, src, {1.f, 1.f, 1.f, 1.f}, Elm::ImageStyle{}, 1u, 0.f, list.paint);
    list.paint += built.size() + 1;
    list.items.insert(list.items.end(), built.begin(), built.end());
  }

  // Clique na moldura: X e "?" viram pedidos do proximo draw; o grip inicia o arraste. True: foi da moldura.
  bool frameDown(float x, float y) {
    const window_frame::Event ev = frame_.buttonAt({x, y});
    if (ev == window_frame::Event::Close) closeRequested_ = true;
    if (ev == window_frame::Event::Help) helpRequested_ = true;
    return ev != window_frame::Event::None;
  }

  // Indice do modo sob o ponto (ou -1). Usa as caixas da barra do ultimo draw.
  [[nodiscard]] int modeAt(float x, float y) const {
    for (const ModeButton& b : modes_)
      if (b.box.contains(x, y)) return b.mode;
    return -1;
  }
  // Operacao sob o ponto (ou -1); so botoes habilitados no ultimo draw respondem.
  [[nodiscard]] int actionAt(float x, float y) const {
    for (const ActionButton& b : actions_)
      if (b.enabled && b.box.contains(x, y)) return b.action;
    return -1;
  }

  // Titulo em negrito (duas passadas), circulo do "?" e grip (2 colunas x 3 pontos).
  void buildHeader(view::ShapeList& out) {
    const ToolEngine::SpriteUi::Rect head = frame_.header();
    const ToolEngine::SpriteUi::Rect grip = frame_.gripRect();
    const ToolEngine::SpriteUi::Rect help = frame_.helpRect();
    const editor::scene_view_model::Pixel hc{help.position.x + help.size.x * 0.5f, help.position.y + help.size.y * 0.5f};
    out.circleFilled(hc, help.size.x * 0.5f, pf_.colors.accent);
    out.text({hc.x, hc.y - kFont * 0.62f}, "?", kFont, pf_.colors.text, true);
    const float tx = frame_.titleTextX();
    const float ty = head.position.y + (head.size.y - kTitleFont) * 0.5f;
    out.text({tx, ty}, editor::T("Mesh Editor"), kTitleFont, pf_.colors.text);
    out.text({tx + 0.7f, ty}, editor::T("Mesh Editor"), kTitleFont, pf_.colors.text);
    const float cx = grip.position.x + grip.size.x * 0.5f, cy = grip.position.y + grip.size.y * 0.5f;
    for (int c = 0; c < 2; ++c) {
      for (int r = 0; r < 3; ++r) {
        const editor::scene_view_model::Pixel a{cx - 3.f + 4.f * static_cast<float>(c), cy - 4.f + 4.f * static_cast<float>(r)};
        out.rectFilled(a, {a.x + 2.f, a.y + 2.f}, pf_.colors.textDim);
      }
    }
  }

  // Barra: os tres modos de selecao (icone + texto; o ativo fica destacado) e, depois de um separador, as
  // ferramentas de modelagem do plano 45 que ainda nao estao ligadas. Essas aparecem em cinza e nao respondem ao clique.
  void buildToolbar(const Values& v, const sui::Box& bar, view::ShapeList& out) {
    modes_.clear();
    toolbar_row::ToolbarRow row{out, painter_, bar.x + kPad, bar.y + (bar.h - kBtnH) * 0.5f, {pf_.colors.button, pf_.colors.buttonOn, pf_.colors.text, pf_.colors.textDim}};
    const tool_icons::Icon modeIcons[kModeCount] = {tool_icons::Icon::Vertex, tool_icons::Icon::Edge, tool_icons::Icon::Face};
    const char* labels[kModeCount] = {"Vertex", "Edge", "Face"};
    for (int m = 0; m < kModeCount; ++m) modes_.push_back({row.iconButton(labels[m], modeIcons[m], {.active = v.mode == m}), m});
    // Operacoes (D01): extrudir, desfazer, refazer e salvar. Desabilitado = cinza e nao responde ao clique.
    // Mover e cortar continuam fora da 1.0 (plano 45).
    row.separator();
    actions_.clear();
    const tool_icons::Icon acts[] = {tool_icons::Icon::Extrude, tool_icons::Icon::Undo, tool_icons::Icon::Redo, tool_icons::Icon::Save};
    const char* actLabels[] = {"Extrude", "Undo", "Redo", "Save"};
    const bool enabled[] = {v.canExtrude, v.canUndo, v.canRedo, v.hasMesh};
    const int ids[] = {kActExtrude, kActUndo, kActRedo, kActSave};
    for (int i = 0; i < 4; ++i) {
      const sui::Box box = row.iconButton(actLabels[i], acts[i], {.dim = !enabled[i]});
      actions_.push_back({box, ids[i], enabled[i]});
    }
  }

  // Modo de selecao e caixa na tela (para o clique).
  struct ModeButton {
    sui::Box box;
    int mode = 0;
  };

  // Cores do tema: pf_.colors (panel_frame.hpp), refeitas so quando a paleta muda.
  // Marcadores do overlay (cores fixas: destacam a malha nos dois temas).
  inline static view::Color kDot = view::Rgba(200, 205, 215, 255);
  inline static view::Color kEdge = view::Rgba(170, 200, 235, 200);
  inline static view::Color kSelVert = view::Rgba(255, 200, 40, 255);
  inline static view::Color kSelEdge = view::Rgba(255, 225, 110, 255);
  inline static view::Color kSelFace = view::Rgba(255, 140, 60, 255);

  sui::Box rect_{};
  sui::Box body_{};
  bool visible_ = false;
  window_frame::Frame frame_;
  panel_frame::PanelFrame pf_;   // recortes, lista de pintura, formas e cores (reaproveitados entre quadros)
  std::optional<ToolEngine::SpriteUi::Rect> dock_;
  bool closeRequested_ = false;
  bool helpRequested_ = false;
  bool orbiting_ = false;
  float pendingOrbitX_ = 0.f, pendingOrbitY_ = 0.f, pendingZoom_ = 0.f;
  int pendingMode_ = -1;
  int pressedMode_ = -1;
  int pendingAction_ = -1;
  int pressedAction_ = -1;
  bool leftInBody_ = false;          // o botao esquerdo foi pressionado sobre a malha (candidato a clique)
  bool pendingPick_ = false;         // clique confirmado: o proximo draw escolhe o elemento
  bool pickAdd_ = false;
  vm::Pixel pressAt_{};
  vm::Pixel pickAt_{};
  vm::Pixel mouse_{};
  std::vector<ModeButton> modes_;
  struct ActionButton {
    sui::Box box;
    int action = -1;
    bool enabled = true;
  };
  std::vector<ActionButton> actions_;

  view::ShapePainter painter_;
  sui::SpriteUiSdlRenderer& sdl_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;
};

} // namespace editor::mesh_editor_panel
