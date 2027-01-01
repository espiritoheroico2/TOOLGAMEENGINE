#pragma once
// Janela do editor de nos do Animator Graph (.toolanim) em SpriteUI. Dados e regras: animator_graph_model.hpp.
// Layout do corpo: esquerda = parametros; centro = grafo (caixas arrastaveis, arestas = transicoes, roda = zoom,
// arrastar o fundo = pan); direita = propriedades da selecao (estado, transicao com condicoes, Entry, Any State).
// Criar transicao: selecione a origem, "New transition" e clique no destino (Entry: "Link to state" define o estado inicial).
// O painel nao toca em disco: open() recebe o texto e consumeSave() entrega o texto a gravar (o main grava e invalida o cache).
// shortcut: lista de parametros/condicoes sem rolagem (cabem ~14 linhas), edicao de clipes e blend tree ficam fora; subir se pedirem.

#include "button_canvas.hpp"
#include "animator_graph_model.hpp"
#include "framed_window.hpp"
#include "i18n.hpp"
#include "panel_common.hpp"
#include "pointer_capture.hpp"
#include "spriteui_host.hpp"
#include "sui_panel.hpp"
#include "text_atlas_set.hpp"
#include "ui_style.hpp"

#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/RenderFlags.hpp"
#include "SpriteUi/Rendering/SpriteInstanceGPU.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

namespace editor {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace ag = editor::animgraph;
namespace ta = tool::anim;

class AnimatorGraphPanel {
public:
  AnimatorGraphPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl)
      : chrome_{text, sdl}, canvas_{text}, graphCanvas_{text}, sdl_{sdl} {}

  framed::Chrome& chrome() { return chrome_; }

  // Abre um .toolanim. `exists` falso (ou texto vazio) = grafo novo; texto invalido = erro na tela, sem editar (nao sobrescreve).
  void open(const std::string& rel, const std::string& text, bool exists) {
    commitFocus();
    rel_ = rel;
    error_.clear();
    status_.clear();
    linkFrom_ = kNoLink;
    if (!exists || text.empty()) {
      model_ = ag::newModel();
    } else if (auto m = ag::fromText(text)) {
      model_ = std::move(*m);
    } else {
      model_.reset();
      error_ = editor::T("Not a valid .toolanim file (it will not be overwritten).");
    }
    fitPending_ = true;
  }

  // True uma vez depois de "Save": devolve o caminho e o texto a gravar.
  bool consumeSave(std::string& rel, std::string& text) {
    if (!saveRequested_ || !model_) return false;
    saveRequested_ = false;
    rel = rel_;
    text = ag::toText(*model_);
    return true;
  }
  void setStatus(std::string s) { status_ = std::move(s); }

  bool handleEvent(const SDL_Event& e) {
    if (chrome_.handleEvent(e)) return true;
    if (!chrome_.visible()) return false;
    switch (e.type) {
      case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (e.button.button != SDL_BUTTON_LEFT) return false;
        if (!body_.contains(e.button.x, e.button.y)) { releaseKeyboard(); return false; }
        keyboardOwned_ = true;
        lastX_ = e.button.x - body_.x; lastY_ = e.button.y - body_.y;
        pointerDown(lastX_, lastY_);
        capture_.down();
        return true;
      }
      case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (e.button.button != SDL_BUTTON_LEFT) return false;
        if (!capture_.up()) return false;
        dragNode_ = -1; panning_ = false;
        return true;
      }
      case SDL_EVENT_MOUSE_MOTION: {
        const float x = e.motion.x - body_.x, y = e.motion.y - body_.y;
        const float dx = x - lastX_, dy = y - lastY_;
        lastX_ = x; lastY_ = y;
        if (capture_.move((e.motion.state & SDL_BUTTON_LMASK) != 0)) { dragNode_ = -1; panning_ = false; return true; }
        if (!capture_.active()) return false;
        if (dragNode_ != kNoDrag && model_) {
          const ag::P w = toWorld(x, y);
          setNodePos(dragNode_, {w.x - dragOff_.x, w.y - dragOff_.y});
          return true;
        }
        if (panning_) { pan_.x += dx; pan_.y += dy; return true; }
        return false;
      }
      case SDL_EVENT_MOUSE_WHEEL: {
        if (!graphBox_.contains(lastX_, lastY_)) return false;
        const ag::P before = toWorld(lastX_, lastY_);
        zoom_ = std::clamp(zoom_ * (e.wheel.y > 0 ? 1.1f : 1.f / 1.1f), 0.3f, 2.f);
        pan_.x = lastX_ - graphBox_.x - before.x * zoom_;   // mantem o ponto sob o cursor parado
        pan_.y = lastY_ - graphBox_.y - before.y * zoom_;
        return true;
      }
      case SDL_EVENT_TEXT_INPUT:
        if (!keyboardOwned_ || focus_.empty() || !e.text.text) return false;
        buffer_ += e.text.text;
        return true;
      case SDL_EVENT_KEY_DOWN:
        return keyboardOwned_ && keyDown(e.key.key);
      default:
        return false;
    }
  }

  void releaseKeyboard() { commitFocus(); keyboardOwned_ = false; }

  bool draw(SDL_Renderer* renderer, float winW, float winH, bool visible) {
    if (!visible) { chrome_.hide(); return true; }
    const sui::Box body = chrome_.prepare(winW, winH, kWindowW, kWindowH);
    if (body.w <= 0.f || body.h <= 0.f) return true;
    body_ = body;
    if (SDL_Window* win = sui::UiWindowOf(renderer); win && (!focus_.empty()) != textInputOn_) {
      if (!focus_.empty()) SDL_StartTextInput(win);
      else SDL_StopTextInput(win);
      textInputOn_ = !focus_.empty();
    }
    if (!chrome_.draw(renderer, editor::T("Animator Graph"))) return false;

    theme_ = sui::Theme{};
    hits_.clear();
    segs_.clear();
    canvas_.clear();
    graphCanvas_.clear();
    const float scale = editor::ui_style::textScale();
    canvas_.setFontScale(scale);
    graphCanvas_.setFontScale(scale);
    layout(body);

    const SU::UIHandle owner = sui::handleFor(0);
    std::vector<SR::UIRenderItem> items;
    std::uint64_t paint = 1;
    const float bottom = body.y + body.h, top = body.y;
    sui::Canvas::appendBody(items, body.x, body.y, body.w, body.h, theme_.panel, 0.f, owner, kBodyClip, paint);
    canvas_.appendItems(items, body.x, body.y, 0.f, top, bottom, owner, kBodyClip, paint);
    graphCanvas_.appendItems(items, body.x, body.y, 0.f, top, bottom, owner, kGraphClip, paint);
    packet_ = extractor_.Build(++frameId_, items, nullptr, clipsFor(body));
    if (!SR::IsFramePacketValid(packet_)) return true;
    return sdl_.draw(renderer, packet_);
  }

private:
  enum class Hit : std::uint8_t { Button, Field };
  struct HitItem { sui::Box box; Hit kind = Hit::Button; std::string key; };
  struct Seg { float ax, ay, bx, by; int trans; };

  static constexpr float kWindowW = 1000.f, kWindowH = 620.f;
  static constexpr float kToolbarH = 40.f, kLeftW = 220.f, kRightW = 270.f, kFooterH = 26.f;
  static constexpr float kFont = 12.f, kLabel = 13.f;
  static constexpr std::size_t kBodyClip = 0, kGraphClip = 1;
  static constexpr int kNoLink = -99, kNoDrag = -99;   // dragNode_/linkFrom_: -2 = Entry, -1 = Any State, >= 0 estado

  ag::Model& M() { return *model_; }

  // ---- coordenadas do grafo (mundo <-> local do corpo) ----
  ag::P toWorld(float x, float y) const { return {(x - graphBox_.x - pan_.x) / zoom_, (y - graphBox_.y - pan_.y) / zoom_}; }
  ag::P toLocal(ag::P w) const { return {graphBox_.x + pan_.x + w.x * zoom_, graphBox_.y + pan_.y + w.y * zoom_}; }
  ag::P nodePos(int id) { return id == -2 ? M().entryPos : id == -1 ? M().anyPos : M().pos[static_cast<size_t>(id)]; }
  void setNodePos(int id, ag::P p) {
    if (id == -2) M().entryPos = p;
    else if (id == -1) M().anyPos = p;
    else M().pos[static_cast<size_t>(id)] = p;
  }
  ag::P nodeCenter(int id) { const ag::P p = toLocal(nodePos(id)); return {p.x + ag::kNodeW * zoom_ * 0.5f, p.y + ag::kNodeH * zoom_ * 0.5f}; }

  // Ponto onde a reta centro->alvo sai da caixa de `id` (a seta nao entra na caixa).
  ag::P edgePoint(int id, ag::P towards) {
    const ag::P c = nodeCenter(id);
    const float dx = towards.x - c.x, dy = towards.y - c.y;
    const float hw = ag::kNodeW * zoom_ * 0.5f, hh = ag::kNodeH * zoom_ * 0.5f;
    const float s = std::min(std::abs(dx) > 1e-4f ? hw / std::abs(dx) : 1e9f, std::abs(dy) > 1e-4f ? hh / std::abs(dy) : 1e9f);
    return {c.x + dx * std::min(1.f, s), c.y + dy * std::min(1.f, s)};
  }

  // Id do no sob o ponto (local do corpo), do mais acima para o mais abaixo; kNoDrag se nenhum.
  int nodeAt(float x, float y) {
    auto in = [&](int id) {
      const ag::P p = toLocal(nodePos(id));
      return x >= p.x && y >= p.y && x < p.x + ag::kNodeW * zoom_ && y < p.y + ag::kNodeH * zoom_;
    };
    for (int i = static_cast<int>(M().g.states.size()) - 1; i >= 0; --i) if (in(i)) return i;
    if (in(-1)) return -1;
    if (in(-2)) return -2;
    return kNoDrag;
  }

  // ---- desenho ----
  void layout(const sui::Box& body) {
    const float pad = 8.f, W = body.w, H = body.h, bodyBottom = H - kFooterH;
    const float topBarH = kToolbarH;
    canvas_.addSolid(0.f, 0.f, W, topBarH, theme_.surface, 0.05f, 0.f);
    canvas_.addLine(0.f, topBarH, W, topBarH, 1.f, theme_.divider, 0.15f);
    canvas_.addLine(kLeftW - 1.f, topBarH, kLeftW - 1.f, bodyBottom, 1.f, theme_.divider, 0.15f);
    canvas_.addLine(W - kRightW, topBarH, W - kRightW, bodyBottom, 1.f, theme_.divider, 0.15f);
    canvas_.addSolid(0.f, bodyBottom, W, kFooterH, theme_.surface, 0.2f, 0.f);
    canvas_.addLine(0.f, bodyBottom, W, bodyBottom, 1.f, theme_.divider, 0.25f);

    graphBox_ = {kLeftW, topBarH + 1.f, std::max(10.f, W - kLeftW - kRightW), std::max(10.f, bodyBottom - topBarH - 1.f)};
    if (!model_) {
      canvas_.addParagraph(kLeftW + 20.f, topBarH + 20.f, error_.empty() ? editor::T("No graph open.") : error_, kLabel, theme_.error, graphBox_.w - 40.f);
      canvas_.addText(pad, bodyBottom + 6.f, rel_, kFont, theme_.textDim, W - 2.f * pad);
      return;
    }
    button(pad, 8.f, 70.f, 24.f, editor::T("Save"), "save");
    button(pad + 76.f, 8.f, 90.f, 24.f, editor::T("+ State"), "addstate");
    button(pad + 172.f, 8.f, 60.f, 24.f, editor::T("Fit"), "fit");
    canvas_.addText(pad + 244.f, 14.f, rel_, kFont, theme_.textDim, W - pad - 244.f - 8.f);

    if (fitPending_ && graphBox_.w > 20.f) { fitPending_ = false; fit(); }
    drawGraph();
    drawParams(pad, topBarH + 8.f);
    drawInspector(W - kRightW + pad, topBarH + 8.f, kRightW - 2.f * pad);

    std::string msg = status_;
    if (linkFrom_ != kNoLink) msg = editor::T("Click the destination state (click empty space to cancel).");
    else if (msg.empty()) msg = editor::T("Drag nodes to move, wheel to zoom, drag the background to pan, Delete removes the selection.");
    canvas_.addText(pad, bodyBottom + 6.f, msg, kFont, linkFrom_ != kNoLink ? theme_.accent : theme_.textDim, W - 2.f * pad);
  }

  void fit() {
    std::vector<bool> placed(M().pos.size() + 2, true);
    const auto f = node_layout::fitView(ag::layoutItems(M(), placed), graphBox_.w, graphBox_.h, 40.f, 0.3f, 1.2f);
    zoom_ = f.zoom; pan_ = {f.panX, f.panY};
  }

  void button(float x, float y, float w, float h, const std::string& label, const std::string& key, bool active = false) {
    const bool hot = sui::Box{x, y, w, h}.contains(lastX_, lastY_);
    button_canvas::Options look;
    if (key == "save") look.icon = tool_icons::Icon::Save;
    if (key == "fit") look.icon = tool_icons::Icon::Fit;
    button_canvas::draw(canvas_, {x, y, w, h}, label, {active ? theme_.accent : theme_.panel, (hot || active) ? theme_.accent : theme_.divider, theme_.text}, look);
    hits_.push_back({{x, y, w, h}, Hit::Button, key});
  }

  void field(float x, float y, float w, const std::string& key) {
    const bool focused = focus_ == key;
    canvas_.addSolid(x - 1.f, y - 1.f, w + 2.f, 22.f, focused ? theme_.accent : theme_.divider, 0.28f, 5.f);
    canvas_.addSolid(x, y, w, 20.f, theme_.panel, 0.3f, 4.f);
    canvas_.addText(x + 5.f, y + 3.f, focused ? buffer_ + "|" : fieldText(key), kFont, theme_.text, w - 10.f);
    hits_.push_back({{x, y, w, 20.f}, Hit::Field, key});
  }

  static std::string typeName(ta::ParamType t) {
    switch (t) { case ta::ParamType::Float: return "float"; case ta::ParamType::Int: return "int"; case ta::ParamType::Bool: return "bool"; default: return "trigger"; }
  }
  static std::string opName(ta::CondOp o) {
    switch (o) { case ta::CondOp::Greater: return ">"; case ta::CondOp::Less: return "<"; case ta::CondOp::Equal: return "=="; case ta::CondOp::NotEqual: return "!="; case ta::CondOp::If: return "true"; default: return "false"; }
  }
  std::string stateName(int i) { return i == -1 ? editor::T("Any State") : (ag::validState(M(), i) ? M().g.states[static_cast<size_t>(i)].name : "?"); }

  void drawParams(float x, float y) {
    const float w = kLeftW - 16.f;
    canvas_.addText(x, y, editor::T("Parameters"), kLabel, theme_.text, w);
    y += 24.f;
    for (int i = 0; i < static_cast<int>(M().g.params.size()); ++i) {
      const std::string k = ":" + std::to_string(i);
      field(x, y, 78.f, "pname" + k);
      button(x + 82.f, y, 52.f, 20.f, typeName(M().g.params[static_cast<size_t>(i)].type), "ptype" + k);
      field(x + 138.f, y, 38.f, "pdef" + k);
      button(x + 180.f, y, 22.f, 20.f, "x", "pdel" + k);
      y += 26.f;
    }
    button(x, y + 2.f, 90.f, 22.f, editor::T("+ Param"), "addparam");
  }

  void drawGraph() {
    // Arestas primeiro (ficam sob as caixas): transicao selecionada em destaque.
    const auto& tr = M().g.transitions;
    for (int t = 0; t < static_cast<int>(tr.size()); ++t) {
      const int from = tr[static_cast<size_t>(t)].from, to = tr[static_cast<size_t>(t)].to;
      const bool sel = M().sel.kind == ag::SelKind::Transition && M().sel.idx == t;
      const SU::Vec4 col = sel ? theme_.accent : theme_.textDim;
      const float th = sel ? 3.f : 1.5f;
      if (from == to) {   // laco acima da caixa
        const ag::P c = nodeCenter(to);
        const float hh = ag::kNodeH * zoom_ * 0.5f, o = 22.f * zoom_;
        const float xs[4] = {c.x - o, c.x - o, c.x + o, c.x + o}, ys[4] = {c.y - hh, c.y - hh - 20.f * zoom_, c.y - hh - 20.f * zoom_, c.y - hh};
        for (int s = 0; s < 3; ++s) edge(xs[s], ys[s], xs[s + 1], ys[s + 1], t, col, th);
        arrow(xs[3], ys[3], xs[2], ys[2], col, th);
        continue;
      }
      const ag::P ca = nodeCenter(from), cb = nodeCenter(to);
      float nx = -(cb.y - ca.y), ny = cb.x - ca.x;
      const float nl = std::max(1e-3f, std::hypot(nx, ny));
      const float off = 7.f;   // desloca de lado: A->B e B->A nao se sobrepoem
      nx = nx / nl * off; ny = ny / nl * off;
      const ag::P a = edgePoint(from, {cb.x + nx, cb.y + ny}), b = edgePoint(to, {ca.x + nx, ca.y + ny});
      edge(a.x + nx, a.y + ny, b.x + nx, b.y + ny, t, col, th);
      arrow(a.x + nx, a.y + ny, b.x + nx, b.y + ny, col, th);
    }
    if (linkFrom_ != kNoLink) {   // pre-visualizacao da transicao em criacao
      const ag::P c = nodeCenter(linkFrom_);
      graphCanvas_.addLine(c.x, c.y, lastX_, lastY_, 2.f, theme_.accent, 0.13f);
    }
    // Caixas.
    const int n = static_cast<int>(M().g.states.size());
    for (int id = -2; id < n; ++id) {
      const ag::P p = toLocal(nodePos(id));
      const float w = ag::kNodeW * zoom_, h = ag::kNodeH * zoom_;
      const bool sel = (id == -2 && M().sel.kind == ag::SelKind::Entry) || (id == -1 && M().sel.kind == ag::SelKind::Any) ||
                       (id >= 0 && M().sel.kind == ag::SelKind::State && M().sel.idx == id);
      const bool isEntryState = id >= 0 && id == M().g.entry;
      const SU::Vec4 border = sel ? theme_.accent : (id < 0 ? theme_.textDim : theme_.divider);
      const SU::Vec4 fill = id == -2 ? theme_.accent : theme_.surface;
      graphCanvas_.addSolid(p.x - (sel ? 2.f : 1.f), p.y - (sel ? 2.f : 1.f), w + (sel ? 4.f : 2.f), h + (sel ? 4.f : 2.f), border, 0.2f, 8.f * zoom_);
      graphCanvas_.addSolid(p.x, p.y, w, h, fill, 0.22f, 7.f * zoom_);
      if (isEntryState) graphCanvas_.addSolid(p.x, p.y, 5.f * zoom_, h, theme_.accent, 0.24f, 3.f);   // faixa = estado inicial
      const float fs = std::clamp(kFont * zoom_, 8.f, 20.f);
      const std::string title = id == -2 ? editor::T("Entry") : id == -1 ? editor::T("Any State") : M().g.states[static_cast<size_t>(id)].name;
      graphCanvas_.addText(p.x + 10.f * zoom_, p.y + 6.f * zoom_, title, fs, theme_.text, w - 16.f * zoom_);
      if (id >= 0) graphCanvas_.addText(p.x + 10.f * zoom_, p.y + 24.f * zoom_, clipLabel(id), fs * 0.9f, theme_.textDim, w - 16.f * zoom_);
      else if (id == -2 && ag::validState(M(), M().g.entry)) graphCanvas_.addText(p.x + 10.f * zoom_, p.y + 24.f * zoom_, "-> " + stateName(M().g.entry), fs * 0.9f, theme_.text, w - 16.f * zoom_);
    }
  }
  std::string clipLabel(int i) {
    const ta::State& s = M().g.states[static_cast<size_t>(i)];
    if (s.tree >= 0) return editor::T("blend tree");
    return s.clip >= 0 && s.clip < static_cast<int>(M().g.clips.size()) ? M().g.clips[static_cast<size_t>(s.clip)].name : editor::T("(no clip)");
  }
  void edge(float ax, float ay, float bx, float by, int trans, SU::Vec4 col, float th) {
    graphCanvas_.addLine(ax, ay, bx, by, th, col, 0.12f);
    segs_.push_back({ax, ay, bx, by, trans});
  }
  void arrow(float ax, float ay, float bx, float by, SU::Vec4 col, float th) {
    const float ang = std::atan2(by - ay, bx - ax), len = 10.f;
    for (float d : {2.6f, -2.6f}) graphCanvas_.addLine(bx, by, bx + len * std::cos(ang + d), by + len * std::sin(ang + d), th, col, 0.12f);
  }

  void drawInspector(float x, float y, float w) {
    const ag::Sel s = M().sel;
    auto row = [&](const std::string& label, const std::string& key, float fw = 90.f) {
      canvas_.addText(x, y + 3.f, label, kFont, theme_.textDim, w - fw - 8.f);
      field(x + w - fw, y, fw, key);
      y += 28.f;
    };
    if (s.kind == ag::SelKind::State && ag::validState(M(), s.idx)) {
      canvas_.addText(x, y, editor::T("State"), kLabel, theme_.text, w);
      y += 26.f;
      row(editor::T("Name"), "sname");
      canvas_.addText(x, y + 3.f, editor::T("Clip"), kFont, theme_.textDim, 40.f);
      button(x + w - 170.f, y, 22.f, 20.f, "<", "clip-");
      canvas_.addText(x + w - 144.f, y + 3.f, clipLabel(s.idx), kFont, theme_.text, 116.f);
      button(x + w - 24.f, y, 22.f, 20.f, ">", "clip+");
      y += 28.f;
      row(editor::T("Speed"), "sspeed", 60.f);
      if (M().g.entry != s.idx) { button(x, y, w, 22.f, editor::T("Set as entry state"), "sentry"); y += 28.f; }
      button(x, y, w, 22.f, editor::T("New transition"), "slink", linkFrom_ == s.idx); y += 28.f;
      button(x, y, w, 22.f, editor::T("Delete state"), "sdel");
    } else if (s.kind == ag::SelKind::Entry) {
      canvas_.addText(x, y, editor::T("Entry"), kLabel, theme_.text, w);
      canvas_.addParagraph(x, y + 24.f, editor::T("The state the graph starts in."), kFont, theme_.textDim, w);
      button(x, y + 60.f, w, 22.f, editor::T("Link to state"), "elink", linkFrom_ == -2);
    } else if (s.kind == ag::SelKind::Any) {
      canvas_.addText(x, y, editor::T("Any State"), kLabel, theme_.text, w);
      canvas_.addParagraph(x, y + 24.f, editor::T("Transitions from here can fire from every state."), kFont, theme_.textDim, w);
      button(x, y + 60.f, w, 22.f, editor::T("New transition"), "alink", linkFrom_ == -1);
    } else if (s.kind == ag::SelKind::Transition && s.idx >= 0 && s.idx < static_cast<int>(M().g.transitions.size())) {
      const ta::Transition& t = M().g.transitions[static_cast<size_t>(s.idx)];
      canvas_.addText(x, y, editor::T("Transition"), kLabel, theme_.text, w);
      canvas_.addText(x, y + 22.f, stateName(t.from) + "  ->  " + stateName(t.to), kFont, theme_.accent, w);
      y += 48.f;
      row(editor::T("Blend duration (s)"), "tdur", 60.f);
      canvas_.addText(x, y + 3.f, editor::T("Exit time"), kFont, theme_.textDim, 60.f);
      button(x + w - 130.f, y, 64.f, 20.f, t.hasExitTime ? editor::T("On") : editor::T("Off"), "texitt", t.hasExitTime);
      if (t.hasExitTime) field(x + w - 60.f, y, 60.f, "texit");
      y += 30.f;
      canvas_.addText(x, y, editor::T("Conditions (all must hold)"), kFont, theme_.text, w);
      y += 22.f;
      for (int c = 0; c < static_cast<int>(t.conds.size()); ++c) {
        const ta::Cond& cd = t.conds[static_cast<size_t>(c)];
        const std::string k = ":" + std::to_string(c);
        button(x, y, 100.f, 20.f, M().g.params[static_cast<size_t>(cd.param)].name, "cparam" + k);
        button(x + 104.f, y, 40.f, 20.f, opName(cd.op), "cop" + k);
        if (ag::opNeedsValue(cd.op)) field(x + 148.f, y, 48.f, "cval" + k);
        button(x + w - 22.f, y, 22.f, 20.f, "x", "cdel" + k);
        y += 26.f;
      }
      if (M().g.params.empty()) canvas_.addText(x, y, editor::T("Add a parameter first."), kFont, theme_.textDim, w);
      else button(x, y, 110.f, 22.f, editor::T("+ Condition"), "caddc");
      y += 34.f;
      button(x, y, w, 22.f, editor::T("Delete transition"), "tdel");
    } else {
      canvas_.addParagraph(x, y, editor::T("Select a state, a transition or Entry / Any State to edit it."), kFont, theme_.textDim, w);
    }
  }

  // ---- campos de texto ----
  // Chaves: sname, sspeed, tdur, texit, pname:i, pdef:i, cval:c.
  static int keyIdx(const std::string& k) { const auto p = k.find(':'); return p == std::string::npos ? -1 : std::atoi(k.c_str() + p + 1); }
  static std::string keyBase(const std::string& k) { return k.substr(0, k.find(':')); }

  ta::State* selState() { return M().sel.kind == ag::SelKind::State && ag::validState(M(), M().sel.idx) ? &M().g.states[static_cast<size_t>(M().sel.idx)] : nullptr; }
  ta::Transition* selTrans() { return M().sel.kind == ag::SelKind::Transition && M().sel.idx >= 0 && M().sel.idx < static_cast<int>(M().g.transitions.size()) ? &M().g.transitions[static_cast<size_t>(M().sel.idx)] : nullptr; }

  std::string fieldText(const std::string& key) {
    const std::string b = keyBase(key);
    const int i = keyIdx(key);
    if (b == "sname") return selState() ? selState()->name : "";
    if (b == "sspeed") return selState() ? panel_common::numberText(selState()->speed) : "";
    if (b == "tdur") return selTrans() ? panel_common::numberText(selTrans()->duration) : "";
    if (b == "texit") return selTrans() ? panel_common::numberText(selTrans()->exitTime) : "";
    if (b == "pname" && i >= 0 && i < static_cast<int>(M().g.params.size())) return M().g.params[static_cast<size_t>(i)].name;
    if (b == "pdef" && i >= 0 && i < static_cast<int>(M().g.params.size())) return panel_common::numberText(M().g.params[static_cast<size_t>(i)].def);
    if (b == "cval" && selTrans() && i >= 0 && i < static_cast<int>(selTrans()->conds.size())) return panel_common::numberText(selTrans()->conds[static_cast<size_t>(i)].value);
    return "";
  }

  void commitFocus() {
    if (focus_.empty()) return;
    const std::string key = focus_, text = buffer_;
    focus_.clear(); buffer_.clear();
    if (!model_) return;
    std::string s = text;
    for (char& ch : s) if (ch == ',') ch = '.';
    const float v = static_cast<float>(std::strtod(s.c_str(), nullptr));
    const std::string b = keyBase(key);
    const int i = keyIdx(key);
    if (b == "sname") { if (auto* st = selState(); st && !text.empty()) st->name = text; }
    else if (b == "sspeed") { if (auto* st = selState()) st->speed = std::clamp(v, -100.f, 100.f); }
    else if (b == "tdur") { if (auto* t = selTrans()) t->duration = std::clamp(v, 0.f, 60.f); }
    else if (b == "texit") { if (auto* t = selTrans()) t->exitTime = std::clamp(v, 0.f, 100.f); }
    else if (b == "pname") { if (!ag::renameParam(M(), i, text)) status_ = editor::T("Parameter names must be unique and not empty."); }
    else if (b == "pdef") { if (i >= 0 && i < static_cast<int>(M().g.params.size())) M().g.params[static_cast<size_t>(i)].def = v; }
    else if (b == "cval") { if (auto* t = selTrans(); t && i >= 0 && i < static_cast<int>(t->conds.size())) t->conds[static_cast<size_t>(i)].value = v; }
  }

  // ---- eventos ----
  const HitItem* topHit(float x, float y) const {
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) if (it->box.contains(x, y)) return &*it;
    return nullptr;
  }

  void pointerDown(float x, float y) {
    const HitItem* hit = model_ ? topHit(x, y) : nullptr;
    commitFocus();
    if (!model_) return;
    status_.clear();
    if (hit) {
      if (hit->kind == Hit::Field) { focus_ = hit->key; buffer_ = fieldText(hit->key); }
      else onButton(hit->key);
      return;
    }
    if (!graphBox_.contains(x, y)) return;
    const int id = nodeAt(x, y);
    if (linkFrom_ != kNoLink) {   // segundo clique de "New transition" / "Link to state"
      if (id >= 0) {
        if (linkFrom_ == -2) ag::setEntry(M(), id);
        else ag::addTransition(M(), linkFrom_, id);
      }
      linkFrom_ = kNoLink;
      return;
    }
    if (id != kNoDrag) {
      M().sel = id == -2 ? ag::Sel{ag::SelKind::Entry, 0} : id == -1 ? ag::Sel{ag::SelKind::Any, 0} : ag::Sel{ag::SelKind::State, id};
      dragNode_ = id;
      const ag::P w = toWorld(x, y), p = nodePos(id);
      dragOff_ = {w.x - p.x, w.y - p.y};
      return;
    }
    for (const Seg& s : segs_)   // aresta (6 px de tolerancia)
      if (ag::distToSegment(x, y, s.ax, s.ay, s.bx, s.by) <= 6.f) { M().sel = {ag::SelKind::Transition, s.trans}; return; }
    M().sel = {};
    panning_ = true;
  }

  void onButton(const std::string& key) {
    const std::string b = keyBase(key);
    const int i = keyIdx(key);
    if (b == "save") { saveRequested_ = true; return; }
    if (b == "fit") { fit(); return; }
    if (b == "addstate") {
      std::vector<bool> placed(M().pos.size() + 2, true);
      const ag::P c = toWorld(graphBox_.x + graphBox_.w * 0.5f, graphBox_.y + graphBox_.h * 0.5f);
      const auto r = node_layout::freeSpot(ag::layoutItems(M(), placed), ag::kNodeW, ag::kNodeH, c.x, c.y);
      ag::addState(M(), {r.x, r.y});
    } else if (b == "addparam") ag::addParam(M());
    else if (b == "ptype" && i >= 0 && i < static_cast<int>(M().g.params.size())) {
      const auto t = M().g.params[static_cast<size_t>(i)].type;
      ag::setParamType(M(), i, static_cast<ta::ParamType>((static_cast<int>(t) + 1) % 4));
    } else if (b == "pdel") ag::removeParam(M(), i);
    else if (b == "clip-") ag::cycleClip(M(), M().sel.idx, -1);
    else if (b == "clip+") ag::cycleClip(M(), M().sel.idx, 1);
    else if (b == "sentry") ag::setEntry(M(), M().sel.idx);
    else if (b == "slink") linkFrom_ = M().sel.idx;
    else if (b == "elink") linkFrom_ = -2;
    else if (b == "alink") linkFrom_ = -1;
    else if (b == "sdel") ag::removeState(M(), M().sel.idx);
    else if (b == "texitt") { if (auto* t = selTrans()) t->hasExitTime = !t->hasExitTime; }
    else if (b == "caddc") ag::addCond(M(), M().sel.idx);
    else if (b == "cparam") {
      if (auto* t = selTrans(); t && i >= 0 && i < static_cast<int>(t->conds.size()) && !M().g.params.empty())
        ag::setCondParam(M(), M().sel.idx, i, (t->conds[static_cast<size_t>(i)].param + 1) % static_cast<int>(M().g.params.size()));
    } else if (b == "cop") { if (auto* t = selTrans(); t && i >= 0 && i < static_cast<int>(t->conds.size())) ag::cycleCondOp(M(), M().sel.idx, i); }
    else if (b == "cdel") ag::removeCond(M(), M().sel.idx, i);
    else if (b == "tdel") ag::removeTransition(M(), M().sel.idx);
  }

  bool keyDown(SDL_Keycode key) {
    if (!focus_.empty()) {
      if (key == SDLK_BACKSPACE) panel_common::popUtf8(buffer_);
      else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) commitFocus();
      else if (key == SDLK_ESCAPE) { focus_.clear(); buffer_.clear(); }
      return true;
    }
    if (!model_) return false;
    if (key == SDLK_ESCAPE && linkFrom_ != kNoLink) { linkFrom_ = kNoLink; return true; }
    if (key == SDLK_DELETE) {
      if (M().sel.kind == ag::SelKind::State) ag::removeState(M(), M().sel.idx);
      else if (M().sel.kind == ag::SelKind::Transition) ag::removeTransition(M(), M().sel.idx);
      else return false;
      return true;
    }
    return false;
  }

  std::vector<SR::ClipRectGPU> clipsFor(const sui::Box& body) const {
    return {{body.x, body.y, body.x + body.w, body.y + body.h},
            {graphBox_.x + body.x, graphBox_.y + body.y, graphBox_.x + body.x + graphBox_.w, graphBox_.y + body.y + graphBox_.h}};
  }

  framed::Chrome chrome_;
  sui::Canvas canvas_;        // barra, listas e propriedades: recorte do corpo
  sui::Canvas graphCanvas_;   // caixas e arestas: recorte da area do grafo
  sui::Theme theme_{};
  sui::SpriteUiSdlRenderer& sdl_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;

  std::optional<ag::Model> model_;
  std::string rel_, error_, status_;
  sui::Box body_{}, graphBox_{};
  std::vector<HitItem> hits_;
  std::vector<Seg> segs_;
  pointer_capture::PointerCapture capture_;
  float zoom_ = 1.f;
  ag::P pan_{};
  ag::P dragOff_{};
  int dragNode_ = kNoDrag, linkFrom_ = kNoLink;
  bool panning_ = false, fitPending_ = false, saveRequested_ = false;
  float lastX_ = -1.f, lastY_ = -1.f;
  bool textInputOn_ = false, keyboardOwned_ = false;
  std::string focus_, buffer_;
};

}  // namespace editor
