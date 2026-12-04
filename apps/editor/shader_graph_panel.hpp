#pragma once
// Janela do Shader Graph em SpriteUI (estilo Blender/Unity): monta um material ligando nos e mostra uma previa animada.
// Dados e regras: shader_graph.hpp. A janela so le e altera o grafo recebido por referencia.
//
// Layout do corpo (coordenadas locais):
//   - barra: New, Open, Save, HLSL, GLSL, campo do arquivo e status;
//   - esquerda: lista de nos para adicionar e a previa (grade 8x8 que muda com o tempo, avaliada pelo proprio grafo);
//   - centro: canvas dos nos (arrastar pelo titulo, ligar saida -> entrada, pan arrastando o fundo, clique direito = menu);
//   - direita: propriedades do no selecionado (nome, cor/valor, limites) e erros de validacao.
//
// Mouse: a captura (pointer_capture.hpp) decide o arraste. Clique direito numa entrada ligada a desliga.
// Teclado: digitacao so quando um campo esta focado; Delete apaga o no selecionado (a saida nao); Esc cancela.
// Exportar gera <nome>.hlsl e <nome>.glsl na mesma pasta do arquivo .shadergraph.json (funcoes de sombreamento).

#include "framed_window.hpp"
#include "i18n.hpp"
#include "panel_common.hpp"
#include "pointer_capture.hpp"
#include "shader_graph.hpp"
#include "sui_panel.hpp"
#include "spriteui_host.hpp"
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
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace editor {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace sg = shader_graph;

class ShaderGraphPanel {
public:
  ShaderGraphPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl, sg::Graph& graph)
      : chrome_{text, sdl}, canvas_{text}, graphCanvas_{text}, sdl_{sdl}, graph_{graph} {}

  // Grafo inicial de um material novo: uma cor cinza ligada a saida (albedo).
  static sg::Graph defaultGraph() {
    sg::Graph g;
    const int c = g.add(sg::Op::Constant, "Color");
    const int o = g.add(sg::Op::Output, "Material Output");
    g.nodes[static_cast<std::size_t>(c)].x = 40.f;
    g.nodes[static_cast<std::size_t>(c)].y = 80.f;
    g.nodes[static_cast<std::size_t>(o)].x = 300.f;
    g.nodes[static_cast<std::size_t>(o)].y = 80.f;
    g.nodes[static_cast<std::size_t>(o)].in[sg::kOutAlbedo] = c;
    return g;
  }

  // Moldura (titulo, "?", minimizar, X, grip e acoplamento ao dock). O host usa para o dock e para o foco.
  framed::Chrome& chrome() { return chrome_; }

  // Pasta do projeto: o caminho do campo e relativo a ela (Materials/... fica dentro do projeto).
  void setBaseDir(const std::string& dir) { baseDir_ = dir; }

  // Eventos do SDL. True quando a janela usou o evento.
  bool handleEvent(const SDL_Event& e) {
    if (chrome_.handleEvent(e)) return true;
    if (!chrome_.visible()) return false;
    switch (e.type) {
      case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (e.button.button != SDL_BUTTON_LEFT && e.button.button != SDL_BUTTON_RIGHT && e.button.button != SDL_BUTTON_MIDDLE) return false;
        const sui::Box body = body_;
        // body_ esta em coordenadas de tela; validar o clique na tela antes de converter para local.
        if (!body.contains(e.button.x, e.button.y)) {
          releaseKeyboard();
          return false;
        }
        const float x = e.button.x - body.x, y = e.button.y - body.y;
        keyboardOwned_ = true;
        if (e.button.button == SDL_BUTTON_MIDDLE) {
          if (graphBox_.contains(x, y)) {
            drag_ = Drag::Pan;
            grabX_ = x;
            grabY_ = y;
            midPan_ = true;
            return true;
          }
          return false;
        }
        if (e.button.button == SDL_BUTTON_RIGHT) {
          rightClick(x, y);
          return true;
        }
        pointerDown(x, y);
        capture_.down();
        return true;
      }
      case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (e.button.button == SDL_BUTTON_MIDDLE && midPan_) {
          midPan_ = false;
          drag_ = Drag::None;
          return true;
        }
        if (e.button.button != SDL_BUTTON_LEFT) return false;
        if (!capture_.up()) return false;
        pointerUp(e.button.x - body_.x, e.button.y - body_.y);
        return true;
      }
      case SDL_EVENT_MOUSE_MOTION: {
        const float x = e.motion.x - body_.x, y = e.motion.y - body_.y;
        lastX_ = x;
        lastY_ = y;
        if (midPan_) {
          if ((e.motion.state & SDL_BUTTON_MMASK) == 0) { midPan_ = false; drag_ = Drag::None; return true; }
          pointerMove(x, y);
          return true;
        }
        if (capture_.move((e.motion.state & SDL_BUTTON_LMASK) != 0)) {   // botao solto sem Up: solta o arraste
          pointerUp(x, y);
          return true;
        }
        if (!capture_.active()) return false;
        pointerMove(x, y);
        return true;
      }
      case SDL_EVENT_MOUSE_WHEEL: {
        const float mx = e.wheel.mouse_x - body_.x, my = e.wheel.mouse_y - body_.y;
        if (graphBox_.contains(mx, my)) {
          applyZoom(e.wheel.y > 0.f ? 1.15f : (1.f / 1.15f));
          return true;
        }
        return false;
      }
      case SDL_EVENT_TEXT_INPUT:
        if (!keyboardOwned_ || focus_ == Focus::None || !e.text.text) return false;
        buffer_ += e.text.text;
        return true;
      case SDL_EVENT_KEY_DOWN:
        return keyboardOwned_ && keyDown(e.key.key);
      default:
        return false;
    }
  }

  // Clique em outra janela (ou fora daqui): solta o teclado e aplica o campo em edicao.
  void releaseKeyboard() {
    commitFocus();
    menu_ = false;
    keyboardOwned_ = false;
  }

  // Desenha a janela. Fica escondida (sem moldura) quando `visible` e falso.
  bool draw(SDL_Renderer* renderer, float winW, float winH, bool visible) {
    if (!visible) {
      chrome_.hide();
      return true;
    }
    const sui::Box body = chrome_.prepare(winW, winH, kWindowW, kWindowH);
    if (body.w <= 0.f || body.h <= 0.f) return true;   // minimizada
    body_ = body;
    if (SDL_Window* win = sui::UiWindowOf(renderer); win && (focus_ != Focus::None) != textInputOn_) {
      if (focus_ != Focus::None) SDL_StartTextInput(win);
      else SDL_StopTextInput(win);
      textInputOn_ = focus_ != Focus::None;
    }
    if (!chrome_.draw(renderer, editor::T("Shader Graph"))) return false;

    theme_ = sui::Theme{};
    hits_.clear();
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
    items.push_back(sui::Canvas::solidItem(body.x, body.y, body.w, body.h, theme_.panel, 0.f, owner, kBodyClip, paint++));
    canvas_.appendItems(items, body.x, body.y, 0.f, top, bottom, owner, kBodyClip, paint);
    graphCanvas_.appendItems(items, body.x, body.y, 0.f, top, bottom, owner, kGraphClip, paint);

    packet_ = extractor_.Build(++frameId_, items, nullptr, clipsFor(body));
    if (!SR::IsFramePacketValid(packet_)) return true;
    return sdl_.draw(renderer, packet_);
  }

private:
  enum class Focus : std::uint8_t { None, Path, Name, Num };
  enum class Hit : std::uint8_t { Button, Field, Grip, Node, InPort, OutPort, Canvas, MenuItem };
  enum class Drag : std::uint8_t { None, Node, Link, Pan, Scrub };

  struct HitItem {
    sui::Box box;
    Hit kind = Hit::Canvas;
    std::string key;          // botao, campo ou tipo de no do menu
    int index = -1;           // no (ou ligacao: no de destino)
    int port = -1;            // entrada (0..4), -1 quando nao e entrada
  };

  struct LinkCurve {
    int target = -1, port = -1;
    std::vector<SU::Vec2> pts;
  };

  static constexpr float kWindowW = 900.f, kWindowH = 580.f;
  static constexpr float kToolbarH = 40.f, kLeftW = 190.f, kRightW = 260.f;
  static constexpr float kNodeW = 150.f, kTitleH = 22.f, kRowH = 16.f, kPort = 9.f, kGripW = 18.f;
  static constexpr float kFontSize = 12.f, kLabelSize = 13.f;
  static constexpr float kGridStep = 24.f, kLinkW = 2.f, kLinkHit = 7.f;
  static constexpr int kPreview = 8;   // grade da previa: kPreview x kPreview amostras
  static constexpr std::size_t kBodyClip = 0, kGraphClip = 1;

  // Quantas entradas cada no mostra (a saida tem as cinco; o resto segue sg::arity).
  static int inputCount(sg::Op op) { return op == sg::Op::Output ? 5 : sg::arity(op); }
  static bool hasOutput(sg::Op op) { return op != sg::Op::Output; }

  // Rotulos das entradas da saida (na mesma ordem dos kOut...).
  static const char* outputInputName(int k) {
    static const char* names[] = {"Albedo", "Emissive", "Roughness", "Metallic", "Opacity"};
    return names[k];
  }

  // Lista de nos que o menu e a lista da esquerda oferecem (sem a saida: ela e unica e ja existe).
  static const std::vector<sg::Op>& addable() {
    static const std::vector<sg::Op> ops{sg::Op::Constant, sg::Op::Uv, sg::Op::Time, sg::Op::Multiply, sg::Op::Add,
                                         sg::Op::Mix, sg::Op::Sine, sg::Op::Clamp, sg::Op::ParticleColor, sg::Op::ParticleTemp,
                                         sg::Op::Ssp, sg::Op::Rci};
    return ops;
  }

  // Layout do corpo: desenha controles nos canvas e registra os alvos de clique.
  void layout(const sui::Box& body) {
    const float pad = 8.f;
    const float W = body.w, H = body.h;
    const SU::Vec4 text = theme_.text, dim = theme_.textDim;

    // Faixa superior da barra de ferramentas + divisoria horizontal.
    const float topBarH = kToolbarH + 14.f;
    canvas_.addSolid(0.f, 0.f, W, topBarH, theme_.surface, 0.05f, 0.f);
    canvas_.addLine(0.f, topBarH, W, topBarH, 1.f, theme_.divider, 0.15f);
    canvas_.addLine(kLeftW - 1.f, topBarH, kLeftW - 1.f, H, 1.f, theme_.divider, 0.15f);
    canvas_.addLine(W - kRightW, topBarH, W - kRightW, H, 1.f, theme_.divider, 0.15f);

    // Barra.
    const char* buttons[] = {"New", "Open", "Save", "HLSL", "GLSL"};
    const char* keys[] = {"new", "open", "save", "hlsl", "glsl"};
    float bx = pad;
    for (std::size_t i = 0; i < 5; ++i) {
      const float bw = 58.f;
      button(bx, pad, bw, 24.f, editor::T(buttons[i]), keys[i]);
      bx += bw + 5.f;
    }
    fieldRow(bx + 6.f, pad, std::max(80.f, W - bx - 14.f - 170.f), 24.f, "", focus_ == Focus::Path ? buffer_ : path_, Focus::Path, "path");
    canvas_.addText(W - 166.f, pad + 5.f, status_, kFontSize, dim, 158.f);
    canvas_.addText(pad, pad + 28.f, compileText(), kFontSize, errors_.empty() ? theme_.accent : theme_.error, W - 2 * pad);

    // Esquerda: lista de nos e previa.
    const float leftX = pad, topY = topBarH + 8.f;
    canvas_.addText(leftX, topY, editor::T("Add node"), kLabelSize, text, kLeftW - pad);
    float y = topY + 22.f;
    for (std::size_t i = 0; i < addable().size(); ++i) {
      const sg::Op op = addable()[i];
      button(leftX, y, kLeftW - 2 * pad, 21.f, sg::opName(op), "add:" + std::to_string(static_cast<int>(op)));
      y += 24.f;
    }
    y += 10.f;
    canvas_.addLine(leftX, y - 4.f, kLeftW - pad, y - 4.f, 1.f, theme_.divider, 0.15f);
    canvas_.addText(leftX, y + 2.f, editor::T("Preview"), kLabelSize, text, kLeftW - pad);
    y += 22.f;
    drawPreview(leftX, y, std::min(kLeftW - 2 * pad, std::max(48.f, H - y - pad)));

    // Direita: propriedades do no selecionado e erros.
    const float rx = W - kRightW + pad;
    const float rw = kRightW - 2 * pad;
    canvas_.addText(rx, topY, editor::T("Properties"), kLabelSize, text, rw);
    float py = topY + 24.f;
    if (selectedValid()) {
      const sg::Node& nd = graph_.nodes[static_cast<std::size_t>(selected_)];
      canvas_.addText(rx, py, sg::opName(nd.op), kFontSize, theme_.accent, rw);
      py += 20.f;
      py = field(rx, py, rw, "name", editor::T("name"), nd.name, Focus::Name, "name");
      if (nd.op == sg::Op::Constant || nd.op == sg::Op::Rci) {
        if (nd.op == sg::Op::Rci) py = field(rx, py, rw, "min", editor::T("strength (0..1)"), panel_common::numberText(nd.param[0]), Focus::Num, "min");
        const char* chan[] = {"r", "g", "b"};
        const char* labels[] = {"R", "G", "B"};
        for (std::size_t c = 0; c < 3; ++c) py = field(rx, py, rw, chan[c], labels[c], panel_common::numberText(nd.value[c]), Focus::Num, chan[c]);
        const SU::Vec4 swatch = sui::Srgb(std::clamp(nd.value[0], 0.f, 1.f), std::clamp(nd.value[1], 0.f, 1.f), std::clamp(nd.value[2], 0.f, 1.f), 1.f);
        canvas_.addSolid(rx - 1.f, py - 1.f, rw + 2.f, 22.f, theme_.divider, 0.28f, 5.f);
        canvas_.addSolid(rx, py, rw, 20.f, swatch, 0.3f, 4.f);
        py += 28.f;
      } else if (nd.op == sg::Op::Clamp) {
        py = field(rx, py, rw, "min", "min", panel_common::numberText(nd.param[0]), Focus::Num, "min");
        py = field(rx, py, rw, "max", "max", panel_common::numberText(nd.param[1]), Focus::Num, "max");
      } else if (nd.op == sg::Op::Ssp) {
        py = field(rx, py, rw, "min", editor::T("wrap (0..1)"), panel_common::numberText(nd.param[0]), Focus::Num, "min");
        py = field(rx, py, rw, "max", editor::T("strength (0..1)"), panel_common::numberText(nd.param[1]), Focus::Num, "max");
        const char* sspKeys[9] = {"sr", "sg", "sb", "nr", "ng", "nb", "hr", "hg", "hb"};
        const char* lbls[9] = {"Shadow R", "Shadow G", "Shadow B", "Neutral R", "Neutral G", "Neutral B", "Highlight R", "Highlight G", "Highlight B"};
        for (int k = 0; k < 9; ++k) {
          const float val = k < 3 ? nd.sssShadow[k] : (k < 6 ? nd.sssNeutral[k - 3] : nd.sssHighlight[k - 6]);
          py = field(rx, py, rw, sspKeys[k], lbls[k], panel_common::numberText(val), Focus::Num, sspKeys[k]);
        }
      }
      if (nd.op != sg::Op::Output) {
        button(rx, py + 4.f, rw, 24.f, editor::T("Delete node"), "delete", false, true);
        py += 36.f;
      }
    } else {
      canvas_.addText(rx, py, editor::T("select a node"), kFontSize, dim, rw);
      py += 20.f;
    }
    py += 10.f;
    canvas_.addLine(rx, py - 4.f, rx + rw, py - 4.f, 1.f, theme_.divider, 0.15f);
    canvas_.addText(rx, py + 2.f, editor::T("Errors"), kLabelSize, text, rw);
    py += 24.f;
    if (errors_.empty()) canvas_.addText(rx, py, editor::T("none"), kFontSize, dim, rw);
    for (std::size_t i = 0; i < errors_.size() && i < 6; ++i) {
      canvas_.addParagraph(rx, py, errors_[i], kFontSize, theme_.error, rw);
      py += 30.f;
    }

    // Canvas dos nos (centro) com moldura limpa.
    graphBox_ = {kLeftW + 4.f, topBarH + 4.f, std::max(10.f, W - kLeftW - kRightW - 8.f), std::max(10.f, H - topBarH - 8.f)};
    canvas_.addSolid(graphBox_.x - 1.f, graphBox_.y - 1.f, graphBox_.w + 2.f, graphBox_.h + 2.f, theme_.divider, 0.08f, 4.f);
    graphCanvas_.addSolid(graphBox_.x, graphBox_.y, graphBox_.w, graphBox_.h, theme_.surface, 0.1f, 3.f);
    drawGrid();
    hits_.push_back({graphBox_, Hit::Canvas, "", -1, -1});
    drawLinks();
    drawNodes();
    drawLinkPreview();
    if (menu_) drawMenu();
    // Botoes de zoom (- / +) no canto superior direito da area de nodes (sempre acima do grid).
    {
      const float zx = graphBox_.x + graphBox_.w - 98.f, zy = graphBox_.y + 8.f;
      graphButton(zx, zy, 24.f, 22.f, "-", "zoom_out");
      const std::string pct = std::to_string(static_cast<int>(std::round(zoom_ * 100.f))) + "%";
      graphCanvas_.setTextZ(0.76f);
      graphCanvas_.addText(zx + 27.f, zy + 4.f, pct, kFontSize, theme_.textDim, 38.f);
      graphButton(zx + 66.f, zy, 24.f, 22.f, "+", "zoom_in");
    }
  }

  void graphButton(float x, float y, float w, float h, const std::string& label, const std::string& key) {
    const bool hot = mouseIn({x, y, w, h});
    graphCanvas_.addSolid(x - 1.f, y - 1.f, w + 2.f, h + 2.f, hot ? theme_.accent : theme_.divider, 0.74f, 5.f);
    graphCanvas_.addSolid(x, y, w, h, hot ? theme_.accent : theme_.panel, 0.75f, 4.f);
    graphCanvas_.setTextZ(0.76f);
    graphCanvas_.addText(x + 8.f, y + 3.f, label, kFontSize, theme_.text, w - 8.f);
    hits_.push_back({{x, y, w, h}, Hit::Button, key, -1, -1});
  }

  std::string compileText() const {
    if (errors_.empty()) return editor::T("Graph ok: ready to export");
    return editor::T("Graph has errors: export blocked");
  }

  // Grade 8x8 que avalia o grafo em cada amostra (uv) com o tempo atual: mostra a cor do material animada.
  void drawPreview(float x, float y, float size) {
    const float cell = size / static_cast<float>(kPreview);
    const float t = static_cast<float>(SDL_GetTicks()) * 0.001f;
    for (int j = 0; j < kPreview; ++j) {
      for (int i = 0; i < kPreview; ++i) {
        sg::Context cx;
        cx.u = (static_cast<float>(i) + 0.5f) / static_cast<float>(kPreview);
        cx.v = (static_cast<float>(j) + 0.5f) / static_cast<float>(kPreview);
        cx.time = t;
        const sg::Result r = sg::evaluate(graph_, cx);
        const SU::Vec4 c = sui::Srgb(std::clamp(r.albedo[0] + r.emissive[0], 0.f, 1.f),
                                     std::clamp(r.albedo[1] + r.emissive[1], 0.f, 1.f),
                                     std::clamp(r.albedo[2] + r.emissive[2], 0.f, 1.f), 1.f);
        canvas_.addSolid(x + static_cast<float>(i) * cell, y + static_cast<float>(j) * cell, cell + 0.4f, cell + 0.4f, c, 0.3f, 0.f);
      }
    }
    canvas_.addSolid(x - 1.f, y - 1.f, size + 2.f, size + 2.f, theme_.divider, 0.2f, 3.f);   // moldura da previa (atras)
  }

  // Botao com borda, hover e estado ativo/perigo; registra o alvo.
  void button(float x, float y, float w, float h, const std::string& label, const std::string& key, bool active = false, bool danger = false) {
    const bool hot = mouseIn({x, y, w, h});
    const SU::Vec4 border = (hot || active) ? (danger ? theme_.error : theme_.accent) : theme_.divider;
    const SU::Vec4 fill = (hot || active) ? (danger ? theme_.error : theme_.accent) : theme_.panel;
    canvas_.addSolid(x - 1.f, y - 1.f, w + 2.f, h + 2.f, border, 0.28f, 5.f);
    canvas_.addSolid(x, y, w, h, fill, 0.3f, 4.f);
    canvas_.addText(x + 7.f, y + (h - 14.f) * 0.5f, label, kFontSize, theme_.text, w - 14.f);
    hits_.push_back({{x, y, w, h}, Hit::Button, key, -1, -1});
  }

  // Campo de texto (ou numero): caixa + valor com cursor quando focado. Devolve a linha de baixo.
  float field(float x, float y, float w, const std::string& /*id*/, const std::string& label, const std::string& value, Focus f, const std::string& key) {
    canvas_.addText(x, y, label, kFontSize, theme_.textDim, w);
    const float fy = y + 14.f;
    fieldRow(x, fy, w, 22.f, "", isFocused(f, key) ? buffer_ : value, f, key);
    return fy + 30.f;
  }
  void fieldRow(float x, float y, float w, float h, const std::string& label, const std::string& value, Focus f, const std::string& key) {
    if (!label.empty()) canvas_.addText(x, y - 14.f, label, kFontSize, theme_.textDim, w);
    const bool focused = isFocused(f, key);
    canvas_.addSolid(x - 1.f, y - 1.f, w + 2.f, h + 2.f, focused ? theme_.accent : theme_.divider, 0.28f, 5.f);
    canvas_.addSolid(x, y, w, h, theme_.panel, 0.3f, 4.f);
    std::string shown = value;
    if (focused) shown += "|";
    canvas_.addText(x + 6.f, y + (h - 14.f) * 0.5f, shown, kFontSize, theme_.text, w - 12.f);
    hits_.push_back({{x, y, w, h}, Hit::Field, key, -1, -1});
  }
  bool isFocused(Focus f, const std::string& key) const { return focus_ == f && (f == Focus::Path || key == focusKey_); }

  // Grade de fundo: linhas finas deslocadas pelo pan e escaladas pelo zoom.
  void drawGrid() {
    const SU::Vec4 c = theme_.divider;
    const SU::Vec4 line{c.x * 0.45f, c.y * 0.45f, c.z * 0.45f, c.w * 0.45f};
    const float step = std::max(8.f, kGridStep * zoom_);
    const float x0 = graphBox_.x, y0 = graphBox_.y, x1 = x0 + graphBox_.w, y1 = y0 + graphBox_.h;
    const float ox = std::fmod(pan_.x, step), oy = std::fmod(pan_.y, step);
    for (float x = x0 + (ox < 0.f ? ox + step : ox); x < x1; x += step) graphCanvas_.addLine(x, y0, x, y1, 1.f, line, 0.12f);
    for (float y = y0 + (oy < 0.f ? oy + step : oy); y < y1; y += step) graphCanvas_.addLine(x0, y, x1, y, 1.f, line, 0.12f);
  }

  // Caixa de um no na tela (pan + zoom aplicados). O node SSP alterna entre quadrado compacto e expandido.
  sui::Box nodeBox(const sg::Node& nd) const {
    if (nd.op == sg::Op::Ssp) {
      const float w = nd.expanded ? 220.f : 150.f;
      const float h = nd.expanded ? 196.f : 118.f;
      return {graphBox_.x + pan_.x + nd.x * zoom_, graphBox_.y + pan_.y + nd.y * zoom_, w * zoom_, h * zoom_};
    }
    const int rows = std::max(1, inputCount(nd.op));
    const float h = kTitleH + 10.f + static_cast<float>(rows) * kRowH;
    return {graphBox_.x + pan_.x + nd.x * zoom_, graphBox_.y + pan_.y + nd.y * zoom_, kNodeW * zoom_, h * zoom_};
  }
  // Ponto de conexao de uma entrada (borda esquerda) ou da saida (borda direita).
  SU::Vec2 inPortCenter(const sui::Box& b, int k) const { return {b.x, b.y + (kTitleH + 12.f + static_cast<float>(k) * kRowH) * zoom_}; }
  SU::Vec2 outPortCenter(const sui::Box& b) const { return {b.x + b.w, b.y + (kTitleH + 12.f) * zoom_}; }
  SU::Vec2 graphPoint(float x, float y) const { return {(x - graphBox_.x - pan_.x) / zoom_, (y - graphBox_.y - pan_.y) / zoom_}; }

  void applyZoom(float factor) {
    const float next = std::clamp(zoom_ * factor, 0.35f, 2.5f);
    if (std::abs(next - zoom_) < 1e-4f) return;
    const float cx = graphBox_.w * 0.5f, cy = graphBox_.h * 0.5f;
    const float ratio = next / zoom_;
    pan_.x = cx - (cx - pan_.x) * ratio;
    pan_.y = cy - (cy - pan_.y) * ratio;
    zoom_ = next;
  }

  void portSquare(SU::Vec2 c, SU::Vec4 color, float z) { graphCanvas_.addSolid(c.x - kPort * 0.5f, c.y - kPort * 0.5f, kPort, kPort, color, z, kPort * 0.5f); }

  // Cabo em curva cubica da saida `a` ate a entrada `b`. Devolve os pontos (para o clique direito).
  std::vector<SU::Vec2> drawCurve(SU::Vec2 a, SU::Vec2 b, SU::Vec4 color, float z) {
    const float d = std::max(40.f, std::abs(b.x - a.x) * 0.5f);
    const SU::Vec2 c1{a.x + d, a.y}, c2{b.x - d, b.y};
    constexpr int kSteps = 24;
    std::vector<SU::Vec2> pts;
    pts.reserve(kSteps + 1);
    for (int s = 0; s <= kSteps; ++s) {
      const float t = static_cast<float>(s) / static_cast<float>(kSteps), mt = 1.f - t;
      const float w0 = mt * mt * mt, w1 = 3.f * mt * mt * t, w2 = 3.f * mt * t * t, w3 = t * t * t;
      pts.push_back(SU::Vec2{w0 * a.x + w1 * c1.x + w2 * c2.x + w3 * b.x, w0 * a.y + w1 * c1.y + w2 * c2.y + w3 * b.y});
    }
    for (std::size_t s = 1; s < pts.size(); ++s) graphCanvas_.addLine(pts[s - 1].x, pts[s - 1].y, pts[s].x, pts[s].y, kLinkW, color, z);
    return pts;
  }

  // Ligacoes: cada entrada ligada desenha um cabo da saida de origem ate a entrada.
  void drawLinks() {
    curves_.clear();
    for (std::size_t i = 0; i < graph_.nodes.size(); ++i) {
      const sg::Node& dst = graph_.nodes[i];
      for (int k = 0; k < inputCount(dst.op); ++k) {
        const int src = dst.in[k];
        if (src < 0 || src >= static_cast<int>(graph_.nodes.size())) continue;
        const sui::Box bs = nodeBox(graph_.nodes[static_cast<std::size_t>(src)]);
        const sui::Box bd = nodeBox(dst);
        const SU::Vec4 color = k == sg::kOutEmissive && dst.op == sg::Op::Output ? theme_.accent : theme_.textDim;
        curves_.push_back({static_cast<int>(i), k, drawCurve(outPortCenter(bs), inPortCenter(bd, k), color, 0.15f)});
      }
    }
  }
  void drawLinkPreview() {
    if (drag_ != Drag::Link || linkFrom_ < 0) return;
    drawCurve(outPortCenter(nodeBox(graph_.nodes[static_cast<std::size_t>(linkFrom_)])), cursor_, theme_.accent, 0.15f);
  }

  // Nos: caixa, titulo com alca, detalhe (valor ou faixa) e portas.
  void drawNodes() {
    for (std::size_t i = 0; i < graph_.nodes.size(); ++i) {
      const sg::Node& nd = graph_.nodes[i];
      const sui::Box b = nodeBox(nd);
      const bool selected = static_cast<int>(i) == selected_;
      const float z = 0.2f + 0.002f * static_cast<float>(i % 200);
      const float titleH = kTitleH * zoom_;
      graphCanvas_.addSolid(b.x - 1.f, b.y - 1.f, b.w + 2.f, b.h + 2.f, selected ? theme_.accent : theme_.divider, z, 6.f);
      graphCanvas_.addSolid(b.x, b.y, b.w, b.h, theme_.panel, z + 0.001f, 6.f);
      graphCanvas_.addSolid(b.x, b.y, b.w, titleH, nd.op == sg::Op::Output ? theme_.accent : theme_.surface, z + 0.001f, 6.f);
      for (int r = 0; r < 3; ++r)   // alca: seis pontinhos
        for (int c = 0; c < 2; ++c) graphCanvas_.addSolid(b.x + 6.f * zoom_ + static_cast<float>(c) * 4.f * zoom_, b.y + 6.f * zoom_ + static_cast<float>(r) * 4.f * zoom_, 2.f * zoom_, 2.f * zoom_, theme_.textDim, z + 0.0015f, 0.f);
      graphCanvas_.setTextZ(z + 0.0015f);
      const std::string title = nd.op == sg::Op::Output ? std::string("Output") : (nd.name.empty() ? sg::opName(nd.op) : nd.name);
      graphCanvas_.addText(b.x + kGripW * zoom_, b.y + 4.f * zoom_, title, std::max(8.f, kFontSize * zoom_), theme_.text, std::max(10.f, b.w - (kGripW + 6.f) * zoom_));
      graphCanvas_.setTextZ(z + 0.0015f);
      if (nd.op == sg::Op::Constant || nd.op == sg::Op::Rci)
        graphCanvas_.addSolid(b.x + 6.f * zoom_, b.y + titleH + 4.f * zoom_, std::max(4.f, b.w - 12.f * zoom_), 10.f * zoom_,
                              sui::Srgb(std::clamp(nd.value[0], 0.f, 1.f), std::clamp(nd.value[1], 0.f, 1.f), std::clamp(nd.value[2], 0.f, 1.f), 1.f),
                              z + 0.0015f, 3.f);
      if (nd.op == sg::Op::Clamp) graphCanvas_.addText(b.x + 6.f * zoom_, b.y + titleH + 4.f * zoom_, panel_common::numberText(nd.param[0]) + " .. " + panel_common::numberText(nd.param[1]), std::max(8.f, kFontSize * zoom_), theme_.textDim, std::max(10.f, b.w - 12.f * zoom_));
      if (nd.op == sg::Op::Ssp) {
        // Botao de expandir/recolher (+/-) no canto direito da barra de titulo do node SSP.
        const float ebW = 18.f * zoom_, ebH = std::max(12.f, titleH - 4.f * zoom_);
        const sui::Box eb{b.x + b.w - ebW - 3.f * zoom_, b.y + 2.f * zoom_, ebW, ebH};
        graphCanvas_.addSolid(eb.x, eb.y, eb.w, eb.h, mouseIn(eb) ? theme_.accent : theme_.panel, z + 0.002f, 3.f);
        graphCanvas_.setTextZ(z + 0.0025f);
        graphCanvas_.addText(eb.x + 5.f * zoom_, eb.y + 1.f * zoom_, nd.expanded ? "-" : "+", std::max(8.f, kFontSize * zoom_), theme_.text, eb.w);
        hits_.push_back({eb, Hit::Button, "expand:" + std::to_string(i), -1, -1});

        // Mini grafico da curva de 3 tons + faixa de cores dentro do node.
        const float gx = b.x + 8.f * zoom_, gy = b.y + titleH + 6.f * zoom_;
        const float gw = std::max(20.f, b.w - 16.f * zoom_), gh = nd.expanded ? (78.f * zoom_) : (44.f * zoom_);
        graphCanvas_.addSolid(gx, gy, gw, gh, theme_.surface, z + 0.0014f, 3.f);
        auto lum3 = [](const sg::V3& c) { return std::clamp(0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2], 0.f, 1.f); };
        auto tone3 = [&](float t) -> sg::V3 {
          sg::V3 out{};
          for (int c = 0; c < 3; ++c)
            out[c] = t < 0.5f ? (nd.sssShadow[c] + (nd.sssNeutral[c] - nd.sssShadow[c]) * (t * 2.f))
                              : (nd.sssNeutral[c] + (nd.sssHighlight[c] - nd.sssNeutral[c]) * ((t - 0.5f) * 2.f));
          return out;
        };
        SU::Vec2 prev{};
        constexpr int kSteps = 16;
        for (int s = 0; s <= kSteps; ++s) {
          const float t = static_cast<float>(s) / static_cast<float>(kSteps);
          const SU::Vec2 pt{gx + 4.f + t * (gw - 8.f), gy + gh - 4.f - lum3(tone3(t)) * (gh - 8.f)};
          if (s > 0) graphCanvas_.addLine(prev.x, prev.y, pt.x, pt.y, 1.5f, theme_.accent, z + 0.002f);
          prev = pt;
        }
        // Faixa de cores + 3 swatches (Sombra, Neutro, Highlight).
        const float sy = gy + gh + 4.f * zoom_, sh = 10.f * zoom_;
        const float cw = gw / 12.f;
        for (int s = 0; s < 12; ++s) {
          const sg::V3 c = tone3((static_cast<float>(s) + 0.5f) / 12.f);
          graphCanvas_.addSolid(gx + static_cast<float>(s) * cw, sy, cw + 0.5f, sh, sui::Srgb(std::clamp(c[0], 0.f, 1.f), std::clamp(c[1], 0.f, 1.f), std::clamp(c[2], 0.f, 1.f), 1.f), z + 0.0016f, 0.f);
        }
        if (nd.expanded) {
          const float ty = sy + sh + 6.f * zoom_;
          const float sw = (gw - 8.f * zoom_) / 3.f;
          const sg::V3 cols[3] = {nd.sssShadow, nd.sssNeutral, nd.sssHighlight};
          for (int k = 0; k < 3; ++k) {
            graphCanvas_.addSolid(gx + static_cast<float>(k) * (sw + 4.f * zoom_), ty, sw, 14.f * zoom_,
                                  sui::Srgb(std::clamp(cols[k][0], 0.f, 1.f), std::clamp(cols[k][1], 0.f, 1.f), std::clamp(cols[k][2], 0.f, 1.f), 1.f),
                                  z + 0.0016f, 3.f);
          }
          graphCanvas_.setTextZ(z + 0.002f);
          graphCanvas_.addText(gx, ty + 18.f * zoom_,
                               "Wrap: " + panel_common::numberText(nd.param[0]) + "  Str: " + panel_common::numberText(nd.param[1]),
                               std::max(8.f, kFontSize * zoom_), theme_.textDim, gw);
          graphCanvas_.addText(gx, ty + 34.f * zoom_, editor::T("Edit colors in Properties ->"), std::max(8.f, (kFontSize - 1.f) * zoom_), theme_.textDim, gw);
        }
      }

      hits_.push_back({b, Hit::Node, "", static_cast<int>(i), -1});
      // Toda a barra de titulo arrasta o no (padrao Blender/Unity).
      hits_.push_back({{b.x, b.y, b.w, titleH}, Hit::Grip, "", static_cast<int>(i), -1});

      // Entradas (quadradinho cinza; ligada = destaque) com o nome do campo.
      const int inputs = inputCount(nd.op);
      for (int k = 0; k < inputs; ++k) {
        const SU::Vec2 c = inPortCenter(b, k);
        const bool linked = nd.in[k] >= 0;
        portSquare(c, linked ? theme_.accent : theme_.textDim, z + 0.002f);
        const std::string label = nd.op == sg::Op::Output ? outputInputName(k) : (sg::arity(nd.op) > 1 ? std::string(1, static_cast<char>('A' + k)) : std::string());
        if (!label.empty()) graphCanvas_.addText(c.x + 8.f, c.y - 6.f, label, kFontSize, theme_.textDim, kNodeW - 20.f);
        hits_.push_back({{c.x - kPort, c.y - kPort, kPort * 2.f, kPort * 2.f}, Hit::InPort, "", static_cast<int>(i), k});
      }
      if (hasOutput(nd.op)) {
        const SU::Vec2 o = outPortCenter(b);
        portSquare(o, theme_.accent, z + 0.002f);
        hits_.push_back({{o.x - kPort, o.y - kPort, kPort * 2.f, kPort * 2.f}, Hit::OutPort, "", static_cast<int>(i), -1});
      }
      graphCanvas_.setTextZ(0.9f);
    }
  }

  // Menu de criar no (clique direito no fundo do canvas).
  void drawMenu() {
    const float mw = 170.f, rowH = 20.f, headH = 8.f;
    const auto& ops = addable();
    const sui::Box m{menuAt_.x, menuAt_.y, mw, headH + rowH * static_cast<float>(ops.size()) + 8.f};
    graphCanvas_.addSolid(m.x - 1.f, m.y - 1.f, m.w + 2.f, m.h + 2.f, theme_.divider, 0.59f, 5.f);
    graphCanvas_.addSolid(m.x, m.y, m.w, m.h, theme_.surface, 0.6f, 4.f);
    for (std::size_t i = 0; i < ops.size(); ++i) {
      const sui::Box row{m.x + 2.f, m.y + headH + rowH * static_cast<float>(i), mw - 4.f, rowH};
      if (mouseIn(row)) graphCanvas_.addSolid(row.x, row.y, row.w, row.h, theme_.accent, 0.62f, 3.f);
      graphCanvas_.addText(row.x + 6.f, row.y + 4.f, sg::opName(ops[i]), kFontSize, theme_.text, mw - 12.f);
      hits_.push_back({row, Hit::MenuItem, std::to_string(static_cast<int>(ops[i])), -1, -1});
    }
    hits_.push_back({m, Hit::Canvas, "menu", -1, -1});   // dentro do menu nao clica no canvas
  }

  // ---- Eventos -----------------------------------------------------------------------------------------
  void pointerDown(float x, float y) {
    if (menu_) {
      for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (it->kind == Hit::MenuItem && it->box.contains(x, y)) {
          addNode(static_cast<sg::Op>(std::atoi(it->key.c_str())), graphPoint(menuAt_.x, menuAt_.y));
          break;
        }
      }
      menu_ = false;
      return;
    }
    const HitItem* hit = topHit(x, y, {Hit::Button, Hit::Field, Hit::InPort, Hit::OutPort, Hit::Grip, Hit::Node, Hit::Canvas});
    if (!hit) {
      commitFocus();
      return;
    }
    switch (hit->kind) {
      case Hit::Button: {
        commitFocus();
        buttonAction(hit->key);
        break;
      }
      case Hit::Field:
        commitFocus();
        if (isNumKey(hit->key) && selectedValid()) {
          // Campos numericos: arrastar altera o valor; clique simples abre edicao de texto ao soltar.
          drag_ = Drag::Scrub;
          scrubKey_ = hit->key;
          scrubStartX_ = x;
          scrubStartVal_ = readNum(graph_.nodes[static_cast<std::size_t>(selected_)], hit->key);
          scrubMoved_ = false;
        } else {
          beginField(hit->key);
        }
        break;
      case Hit::InPort:   // entrada ligada: o clique solta a ligacao (o arraste recria a outra)
        commitFocus();
        graph_.nodes[static_cast<std::size_t>(hit->index)].in[hit->port] = -1;
        break;
      case Hit::OutPort:
        commitFocus();
        selected_ = hit->index;
        drag_ = Drag::Link;
        linkFrom_ = hit->index;
        cursor_ = {x, y};
        break;
      case Hit::Grip:
        commitFocus();
        selected_ = hit->index;
        drag_ = Drag::Node;
        dragIdx_ = hit->index;
        grabX_ = x;
        grabY_ = y;
        break;
      case Hit::Node:
        commitFocus();
        selected_ = hit->index;
        break;
      case Hit::Canvas:
        commitFocus();
        selected_ = -1;
        drag_ = Drag::Pan;
        grabX_ = x;
        grabY_ = y;
        break;
      default:
        break;
    }
    revalidate();
  }

  void pointerMove(float x, float y) {
    if (drag_ == Drag::Node && dragIdx_ < graph_.nodes.size()) {
      sg::Node& nd = graph_.nodes[dragIdx_];
      nd.x += (x - grabX_) / zoom_;
      nd.y += (y - grabY_) / zoom_;
      grabX_ = x;
      grabY_ = y;
    } else if (drag_ == Drag::Pan) {
      pan_.x += x - grabX_;
      pan_.y += y - grabY_;
      grabX_ = x;
      grabY_ = y;
    } else if (drag_ == Drag::Link) {
      cursor_ = {x, y};
    } else if (drag_ == Drag::Scrub && selectedValid()) {
      const float dx = x - scrubStartX_;
      if (!scrubMoved_ && std::abs(dx) >= 3.f) scrubMoved_ = true;
      if (scrubMoved_) {
        const bool fine = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
        const bool isColor = scrubKey_ == "r" || scrubKey_ == "g" || scrubKey_ == "b";
        const float step = (isColor ? 0.005f : 0.01f) * (fine ? 0.1f : 1.f);
        writeNum(graph_.nodes[static_cast<std::size_t>(selected_)], scrubKey_, scrubStartVal_ + dx * step);
        revalidate();
      }
    }
  }

  void pointerUp(float x, float y) {
    if (drag_ == Drag::Scrub) {
      const bool clickOnly = !scrubMoved_;
      const std::string key = scrubKey_;
      drag_ = Drag::None;
      scrubKey_.clear();
      scrubMoved_ = false;
      if (clickOnly) beginField(key);
      return;
    }
    if (drag_ == Drag::Link && linkFrom_ >= 0) {
      for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (it->kind == Hit::InPort && it->box.contains(x, y) && it->index != linkFrom_) {
          graph_.nodes[static_cast<std::size_t>(it->index)].in[it->port] = linkFrom_;
          break;
        }
      }
    }
    drag_ = Drag::None;
    linkFrom_ = -1;
    revalidate();
  }

  // Clique direito: perto de um cabo o apaga; no no seleciona; no fundo abre o menu de criar no.
  void rightClick(float x, float y) {
    commitFocus();
    for (const LinkCurve& c : curves_) {
      if (nearPolyline(c.pts, x, y, kLinkHit)) {
        graph_.nodes[static_cast<std::size_t>(c.target)].in[c.port] = -1;
        revalidate();
        return;
      }
    }
    const HitItem* hit = topHit(x, y, {Hit::Node, Hit::Canvas});
    if (!hit) return;
    if (hit->kind == Hit::Node) {
      selected_ = hit->index;
    } else if (hit->kind == Hit::Canvas) {
      menu_ = true;
      menuAt_ = {x, y};
    }
  }

  bool keyDown(SDL_Keycode key) {
    if (focus_ != Focus::None) {
      if (key == SDLK_BACKSPACE) {
        panel_common::popUtf8(buffer_);
        return true;
      }
      if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        commitFocus();
        return true;
      }
      if (key == SDLK_ESCAPE) {
        focus_ = Focus::None;
        buffer_.clear();
        return true;
      }
      return true;   // com campo em edicao, a janela consome as teclas
    }
    if (key == SDLK_ESCAPE) {
      menu_ = false;
      drag_ = Drag::None;
      return true;
    }
    if (key == SDLK_DELETE && selectedValid() && graph_.nodes[static_cast<std::size_t>(selected_)].op != sg::Op::Output) {
      deleteSelected();
      return true;
    }
    return false;
  }

  void buttonAction(const std::string& key) {
    if (key == "new") {
      graph_ = defaultGraph();
      selected_ = -1;
      status_ = editor::T("new graph");
    } else if (key == "open") openFile();
    else if (key == "save") saveFile();
    else if (key == "hlsl") exportCode(true);
    else if (key == "glsl") exportCode(false);
    else if (key == "delete") deleteSelected();
    else if (key == "zoom_in") applyZoom(1.2f);
    else if (key == "zoom_out") applyZoom(1.f / 1.2f);
    else if (key.rfind("expand:", 0) == 0) {
      const std::size_t idx = static_cast<std::size_t>(std::atoi(key.c_str() + 7));
      if (idx < graph_.nodes.size()) graph_.nodes[idx].expanded = !graph_.nodes[idx].expanded;
    }
    else if (key.rfind("add:", 0) == 0) {
      const sg::Op op = static_cast<sg::Op>(std::atoi(key.c_str() + 4));
      addNode(op, graphPoint(graphCanvasCenterX(), graphCanvasCenterY()));
    }
    revalidate();
  }

  void beginField(const std::string& key) {
    if (key == "path") {
      focus_ = Focus::Path;
      buffer_ = path_;
      return;
    }
    if (!selectedValid()) return;
    const sg::Node& nd = graph_.nodes[static_cast<std::size_t>(selected_)];
    focus_ = key == "name" ? Focus::Name : Focus::Num;
    focusKey_ = key;
    buffer_ = key == "name" ? nd.name : numberOf(nd, key);
  }

  static bool isNumKey(const std::string& key) {
    return key == "r" || key == "g" || key == "b" || key == "min" || key == "max" ||
           key == "sr" || key == "sg" || key == "sb" || key == "nr" || key == "ng" || key == "nb" ||
           key == "hr" || key == "hg" || key == "hb";
  }
  static float readNum(const sg::Node& nd, const std::string& key) {
    if (key == "r") return nd.value[0];
    if (key == "g") return nd.value[1];
    if (key == "b") return nd.value[2];
    if (key == "min") return nd.param[0];
    if (key == "max") return nd.param[1];
    if (key == "sr") return nd.sssShadow[0];
    if (key == "sg") return nd.sssShadow[1];
    if (key == "sb") return nd.sssShadow[2];
    if (key == "nr") return nd.sssNeutral[0];
    if (key == "ng") return nd.sssNeutral[1];
    if (key == "nb") return nd.sssNeutral[2];
    if (key == "hr") return nd.sssHighlight[0];
    if (key == "hg") return nd.sssHighlight[1];
    return nd.sssHighlight[2];
  }
  static void writeNum(sg::Node& nd, const std::string& key, float v) {
    if (key == "r") nd.value[0] = std::clamp(v, 0.f, 1.f);
    else if (key == "g") nd.value[1] = std::clamp(v, 0.f, 1.f);
    else if (key == "b") nd.value[2] = std::clamp(v, 0.f, 1.f);
    else if (key == "min") nd.param[0] = (nd.op == sg::Op::Ssp || nd.op == sg::Op::Rci) ? std::clamp(v, 0.f, 1.f) : v;
    else if (key == "max") nd.param[1] = (nd.op == sg::Op::Ssp) ? std::clamp(v, 0.f, 1.f) : v;
    else if (key == "sr") nd.sssShadow[0] = std::clamp(v, 0.f, 1.f);
    else if (key == "sg") nd.sssShadow[1] = std::clamp(v, 0.f, 1.f);
    else if (key == "sb") nd.sssShadow[2] = std::clamp(v, 0.f, 1.f);
    else if (key == "nr") nd.sssNeutral[0] = std::clamp(v, 0.f, 1.f);
    else if (key == "ng") nd.sssNeutral[1] = std::clamp(v, 0.f, 1.f);
    else if (key == "nb") nd.sssNeutral[2] = std::clamp(v, 0.f, 1.f);
    else if (key == "hr") nd.sssHighlight[0] = std::clamp(v, 0.f, 1.f);
    else if (key == "hg") nd.sssHighlight[1] = std::clamp(v, 0.f, 1.f);
    else if (key == "hb") nd.sssHighlight[2] = std::clamp(v, 0.f, 1.f);
  }
  static float parseNumber(std::string s) {
    for (char& ch : s) if (ch == ',') ch = '.';
    return static_cast<float>(std::strtod(s.c_str(), nullptr));
  }

  std::string numberOf(const sg::Node& nd, const std::string& key) const {
    return panel_common::numberText(readNum(nd, key));
  }

  // Aplica o texto digitado no campo focado e sai do foco.
  void commitFocus() {
    if (focus_ == Focus::None) return;
    if (focus_ == Focus::Path) path_ = buffer_;
    else if (selectedValid()) {
      sg::Node& nd = graph_.nodes[static_cast<std::size_t>(selected_)];
      if (focus_ == Focus::Name) nd.name = buffer_;
      else writeNum(nd, focusKey_, parseNumber(buffer_));
    }
    focus_ = Focus::None;
    focusKey_.clear();
    buffer_.clear();
    revalidate();
  }

  // ---- Operacoes do grafo ------------------------------------------------------------------------------
  void addNode(sg::Op op, SU::Vec2 at) {
    const int id = graph_.add(op, sg::opName(op));
    sg::Node& nd = graph_.nodes[static_cast<std::size_t>(id)];
    nd.x = at.x;
    nd.y = at.y;
    if (op == sg::Op::Ssp) { nd.param[0] = 0.3f; nd.param[1] = 1.f; }
    if (op == sg::Op::Rci) { nd.value = {0.25f, 0.12f, 0.10f}; nd.param[0] = 0.5f; }
    selected_ = id;
    revalidate();
  }

  void deleteSelected() {
    if (!selectedValid()) return;
    graph_.removeNode(selected_);
    selected_ = -1;
    revalidate();
  }

  void revalidate() { sg::validate(graph_, errors_); }

  bool selectedValid() const { return selected_ >= 0 && selected_ < static_cast<int>(graph_.nodes.size()); }

  // Abre um arquivo .shadergraph.json (caminho do campo). Erro aparece no status.
  void openFile() {
    std::ifstream f(resolved(path_), std::ios::binary);
    if (!f) {
      status_ = editor::T("file not found");
      return;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    if (auto json = tool::Json::parse(ss.str())) {
      graph_ = sg::fromJson(*json);
      selected_ = -1;
      status_ = editor::T("opened");
    } else {
      status_ = editor::T("invalid file");
    }
  }

  void saveFile() {
    std::error_code ec;
    const std::filesystem::path p = resolved(path_);
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
    std::ofstream f(resolved(path_), std::ios::binary | std::ios::trunc);
    if (!f) {
      status_ = editor::T("could not write");
      return;
    }
    f << sg::toJson(graph_).dump();
    status_ = editor::T("saved");
  }

  // Gera o codigo HLSL ou GLSL ao lado do arquivo (mesmo nome, sem .shadergraph.json). Grafo com erro nao exporta.
  void exportCode(bool hlsl) {
    revalidate();
    if (!errors_.empty()) {
      status_ = editor::T("fix the errors first");
      return;
    }
    std::filesystem::path p = resolved(path_);
    std::string stem = p.filename().string();
    for (const char* suffix : {".shadergraph.json", ".json"}) {
      const std::string s = suffix;
      if (stem.size() > s.size() && stem.compare(stem.size() - s.size(), s.size(), s) == 0) {
        stem.erase(stem.size() - s.size());
        break;
      }
    }
    std::filesystem::path out = p.parent_path() / (stem + (hlsl ? ".hlsl" : ".glsl"));
    std::error_code ec;
    if (!out.parent_path().empty()) std::filesystem::create_directories(out.parent_path(), ec);
    std::ofstream f(out, std::ios::binary | std::ios::trunc);
    if (!f) {
      status_ = editor::T("could not write");
      return;
    }
    f << sg::generate(graph_, hlsl);
    status_ = out.string();
  }

  // Centro visivel do canvas, em coordenadas da tela (onde um no novo da lista aparece).
  float graphCanvasCenterX() const { return graphBox_.x + graphBox_.w * 0.5f; }
  float graphCanvasCenterY() const { return graphBox_.y + graphBox_.h * 0.5f; }

  // Distancia do ponto ate a poligonal do cabo.
  static bool nearPolyline(const std::vector<SU::Vec2>& pts, float x, float y, float tol) {
    for (std::size_t s = 1; s < pts.size(); ++s) {
      const SU::Vec2 a = pts[s - 1], b = pts[s];
      const float dx = b.x - a.x, dy = b.y - a.y;
      const float len2 = dx * dx + dy * dy;
      const float t = len2 > 0.f ? std::clamp(((x - a.x) * dx + (y - a.y) * dy) / len2, 0.f, 1.f) : 0.f;
      const float px = a.x + t * dx - x, py = a.y + t * dy - y;
      if (px * px + py * py <= tol * tol) return true;
    }
    return false;
  }

  // Alvo de cima que contem o ponto, entre os tipos pedidos (o primeiro tipo da lista vence).
  const HitItem* topHit(float x, float y, std::initializer_list<Hit> kinds) const {
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
      if (!it->box.contains(x, y)) continue;
      for (Hit k : kinds)
        if (it->kind == k) return &*it;
    }
    return nullptr;
  }
  bool mouseIn(const sui::Box& b) const { return b.contains(lastX_, lastY_); }

  std::vector<SR::ClipRectGPU> clipsFor(const sui::Box& body) const {
    return {{body.x, body.y, body.x + body.w, body.y + body.h},
            {graphBox_.x + body.x, graphBox_.y + body.y, graphBox_.x + body.x + graphBox_.w, graphBox_.y + body.y + graphBox_.h}};
  }

  framed::Chrome chrome_;
  sui::Canvas canvas_;        // painel (esquerda, direita, barra): recorte do corpo
  sui::Canvas graphCanvas_;   // canvas dos nos: recorte da area do grafo
  sui::Theme theme_{};
  sui::SpriteUiSdlRenderer& sdl_;
  sg::Graph& graph_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;

  sui::Box body_{};
  sui::Box graphBox_{};
  SU::Vec2 pan_{0.f, 0.f};
  float zoom_ = 1.f;
  bool midPan_ = false;
  std::vector<HitItem> hits_;
  std::vector<LinkCurve> curves_;   // cabos do quadro (clique direito)
  std::vector<std::string> errors_;  // erros de validacao do grafo (atualizados a cada mudanca)

  Drag drag_ = Drag::None;
  pointer_capture::PointerCapture capture_;
  std::string scrubKey_;
  float scrubStartX_ = 0.f, scrubStartVal_ = 0.f;
  bool scrubMoved_ = false;
  int selected_ = -1;
  std::size_t dragIdx_ = 0;
  int linkFrom_ = -1;
  SU::Vec2 cursor_{0.f, 0.f}, menuAt_{0.f, 0.f};
  float grabX_ = 0.f, grabY_ = 0.f, lastX_ = -1.f, lastY_ = -1.f;
  bool menu_ = false;
  bool textInputOn_ = false;
  bool keyboardOwned_ = false;

  Focus focus_ = Focus::None;
  std::string focusKey_, buffer_;
  std::string path_ = "Materials/shader_graph.shadergraph.json";   // arquivo do grafo (relativo a pasta do projeto)
  std::string baseDir_;   // pasta do projeto (vazia = pasta atual)
  std::string status_;

  // Caminho real do arquivo: pasta do projeto + caminho do campo.
  std::filesystem::path resolved(const std::string& rel) const {
    const std::filesystem::path p(rel);
    return baseDir_.empty() || p.is_absolute() ? p : std::filesystem::path(baseDir_) / p;
  }
};

}  // namespace editor
