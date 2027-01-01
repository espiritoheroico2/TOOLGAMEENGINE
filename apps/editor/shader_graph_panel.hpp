#pragma once
// Janela do Shader Nodes em SpriteUI (estilo Blender/Unity): monta um material ligando nos e mostra uma previa animada.
// Dados e regras: shader_graph.hpp. A janela so le e altera o grafo recebido por referencia.
//
// Layout do corpo (coordenadas locais):
//   - barra: New, Open, Save, HLSL, GLSL, campo do arquivo e status;
//   - esquerda: busca, lista de nos por categoria (com rolagem), parametros do grafo e a previa (esfera avaliada pelo grafo);
//   - centro: canvas dos nos (arrastar pelo titulo, ligar saida -> entrada, pan arrastando o fundo, clique direito = menu);
//     cada entrada solta mostra um campo de valor (numero, ou amostra de cor com o seletor);
//   - direita: propriedades do no (ou do parametro) selecionado e erros de validacao.
//
// Mouse: a captura (pointer_capture.hpp) decide o arraste. Clique direito numa entrada ligada a desliga.
// Teclado: digitacao so quando um campo esta focado; Delete apaga o no selecionado (a saida nao); Esc cancela.
// Exportar gera <nome>.hlsl e <nome>.glsl na mesma pasta do arquivo .shadernodes.json (ou .shadergraph.json).
// Zoom abaixo de ~70%: os rotulos dos pinos e os campos somem e o balao de dica mostra o rotulo ao passar o mouse.

#include "button_canvas.hpp"
#include "color_popup.hpp"
#include "elm_theme.hpp"
#include "framed_window.hpp"
#include "i18n.hpp"
#include "image_io.hpp"
#include "node_layout.hpp"
#include "overflow_tips.hpp"
#include "panel_common.hpp"
#include "pointer_capture.hpp"
#include "shader_graph.hpp"
#include "sui_panel.hpp"
#include "spriteui_host.hpp"
#include "text_atlas_set.hpp"
#include "theme_colors.hpp"
#include "ui_style.hpp"

#include "SpriteUi/Elements/Dropdown.hpp"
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
#include <unordered_map>
#include <vector>

namespace editor {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace Elm = ToolEngine::SpriteUi::Elements;
namespace sg = shader_graph;

class ShaderGraphPanel {
public:
  ShaderGraphPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl, sg::Graph& graph)
      : chrome_{text, sdl}, canvas_{text}, graphCanvas_{text}, overlay_{text}, listCanvas_{text}, sdl_{sdl}, graph_{graph} {}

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

  // Chamado apos gravar o grafo em disco (usado para invalidar o cache de bake nos materiais).
  std::function<void(const std::string& relPath)> onSaved;

  // Abre um arquivo de grafo pelo caminho relativo ao projeto (ex.: botao no Inspector do material).
  void openFile(const std::string& relPath) {
    if (relPath.empty()) return;
    path_ = relPath;
    openFile();
  }

  // Eventos do SDL. True quando a janela usou o evento.
  bool handleEvent(const SDL_Event& e);

  // Desliga o foco de texto SDL quando o painel perde foco, oculta ou minimiza.
  void stopTextInput() {
    if (window_ && textInputOn_) {
      SDL_StopTextInput(window_);
      textInputOn_ = false;
    }
  }

  // Clique em outra janela (ou fora daqui): solta o teclado e aplica o campo em edicao.
  void releaseKeyboard() {
    commitFocus();
    popup_.close(window_);
    popupPressed_ = false;
    (void)nodeMenu_.CloseOutside();
    stopTextInput();
    keyboardOwned_ = false;
  }

  // Desenha a janela. Fica escondida (sem moldura) quando `visible` e falso.
  bool draw(SDL_Renderer* renderer, float winW, float winH, bool visible) {
    if (!visible) {
      commitFocus();
      popup_.close(window_);
      (void)nodeMenu_.CloseOutside();
      stopTextInput();   // evita foco de texto do SDL preso ao ocultar o painel
      chrome_.hide();
      return true;
    }
    const sui::Box body = chrome_.prepare(winW, winH, kWindowW, kWindowH);
    if (body.w <= 0.f || body.h <= 0.f) {
      popup_.close(window_);
      (void)nodeMenu_.CloseOutside();
      stopTextInput();
      return true;   // minimizada
    }
    body_ = body;
    window_ = sui::UiWindowOf(renderer);
    const bool wantText = focus_ != Focus::None || popup_.editingHex() || nodeMenu_.control.open;
    if (window_ && wantText != textInputOn_) {
      if (wantText) SDL_StartTextInput(window_);
      else SDL_StopTextInput(window_);
      textInputOn_ = wantText;
    }
    if (!chrome_.draw(renderer, editor::T("Shader Nodes"))) return false;

    theme_ = sui::Theme{};
    editor::elm_theme::apply(dropdownStyle_, editor::theme_colors::Active());
    dropdownStyle_.cornerRadius = editor::ui_style::buttonRadius();
    hits_.clear();
    canvas_.clear();
    graphCanvas_.clear();
    listCanvas_.clear();
    overlay_.clear();
    const float scale = editor::ui_style::textScale();
    canvas_.setFontScale(scale);
    graphCanvas_.setFontScale(scale);
    listCanvas_.setFontScale(scale);
    overlay_.setFontScale(scale);
    overlay_.setTextZ(0.97f);
    layout(body);

    const SU::UIHandle owner = sui::handleFor(0);
    std::vector<SR::UIRenderItem> items;
    std::uint64_t paint = 1;
    const float bottom = body.y + body.h, top = body.y;
    sui::Canvas::appendBody(items, body.x, body.y, body.w, body.h, theme_.panel, 0.f, owner, kBodyClip, paint);
    canvas_.appendItems(items, body.x, body.y, 0.f, top, bottom, owner, kBodyClip, paint);
    listCanvas_.appendItems(items, body.x, body.y, 0.f, top, bottom, owner, kListClip, paint);
    graphCanvas_.appendItems(items, body.x, body.y, 0.f, top, bottom, owner, kGraphClip, paint);
    popup_.setLook(popupLook());
    popup_.append(items, paint, owner, SU::Vec2{body.x, body.y}, kBodyClip, SU::Rect{{body.x, body.y}, {body.w, body.h}});
    if (nodeMenu_.control.open) {
      nodeMenu_.Layout(menuWindow());
      drawMenuTexts();
      std::vector<SR::UIRenderItem> built = Elm::BuildDropdownPopupItems(nodeMenu_, dropdownStyle_, kBodyClip, 0.95f, paint);
      for (SR::UIRenderItem& item : built) {
        item.handle = owner;
        item.clipIndex = kBodyClip;
        item.layout.resolvedPosition.x += body.x;
        item.layout.resolvedPosition.y += body.y;
      }
      paint += built.size() + 1;
      items.insert(items.end(), built.begin(), built.end());
    }
    overlay_.appendItems(items, body.x, body.y, 0.f, top, bottom, owner, kBodyClip, paint);

    packet_ = extractor_.Build(++frameId_, items, nullptr, clipsFor(body));
    if (!SR::IsFramePacketValid(packet_)) return true;
    return sdl_.draw(renderer, packet_);
  }

private:
  enum class Focus : std::uint8_t { None, Path, Search, Num, Text };
  enum class Hit : std::uint8_t { Button, Field, Swatch, Grip, Node, InPort, OutPort, Canvas };
  enum class Drag : std::uint8_t { None, Node, Link, Pan, Scrub };

  struct HitItem {
    sui::Box box;
    Hit kind = Hit::Canvas;
    std::string key;          // botao, campo ou tipo de no do menu
    int index = -1;           // no (ou ligacao: no de destino)
    int port = -1;            // entrada (0..5) ou, em OutPort, a saida do no; -1 quando nao se aplica
  };

  struct LinkCurve {
    int target = -1, port = -1;
    std::vector<SU::Vec2> pts;
  };

  static constexpr float kWindowW = 900.f, kWindowH = 580.f;
  static constexpr float kToolbarH = 40.f, kLeftW = 210.f, kRightW = 260.f;
  static constexpr float kTitleH = 22.f, kRowH = 18.f, kPort = 9.f, kGripW = 18.f;
  static constexpr float kFontSize = 12.f, kLabelSize = 13.f;
  static constexpr float kGridStep = 24.f, kLinkW = 2.f, kLinkHit = 7.f;
  static constexpr float kLabelMinZoom = 0.7f;   // abaixo disto os rotulos e campos dos pinos somem
  static constexpr int kPreviewN = 28;           // esfera da previa: kPreviewN x kPreviewN amostras
  static constexpr int kParamRows = 4;           // linhas visiveis da lista de parametros
  static constexpr std::size_t kBodyClip = 0, kGraphClip = 1, kListClip = 2;

  // Quantas entradas cada no mostra.
  static int inputCount(sg::Op op) { return sg::arity(op); }
  static int outputCount(sg::Op op) { return sg::outs(op).n; }
  // Nos com varias saidas (Texture Sample, Voronoi) mostram as saidas no topo e as entradas abaixo.
  static int inRowOffset(sg::Op op) { return outputCount(op) > 1 ? outputCount(op) : 0; }
  // Nos com entradas e uma linha de resumo (arquivo da textura, modo do ruido) acima dos pinos.
  static bool hasDetailRow(sg::Op op) {
    return op == sg::Op::TextureSample || op == sg::Op::NormalMap || op == sg::Op::Flow || op == sg::Op::Noise || op == sg::Op::Gradient || op == sg::Op::Clamp;
  }
  static float labelWidth(sg::Op op) { return op == sg::Op::Output ? 64.f : 54.f; }
  static float nodeWidth(const sg::Node& nd) {
    if (nd.op == sg::Op::Ssp) return nd.expanded ? 220.f : 150.f;
    return labelWidth(nd.op) + 100.f;
  }

  // Menu de criar no: a lista (esquerda e clique direito) vem de shader_graph.hpp (agrupada por categoria).
  static const std::vector<sg::Op>& addable() { return sg::addableOps(); }

  struct ListRow {
    bool header = false;
    int cat = 0;
    sg::Op op = sg::Op::Constant;
  };
  // Linhas da lista da esquerda: cabecalho de categoria + nos que passam na busca (categoria sem no some).
  std::vector<ListRow> listRows() const {
    std::vector<ListRow> rows;
    const std::string& q = focus_ == Focus::Search ? buffer_ : search_;
    for (int c = 0; c < sg::kCategoryCount; ++c) {
      std::vector<ListRow> items;
      for (sg::Op op : addable())
        if (sg::category(op) == c && sg::matchesSearch(op, q)) items.push_back({false, c, op});
      if (items.empty()) continue;
      rows.push_back({true, c, sg::Op::Constant});
      rows.insert(rows.end(), items.begin(), items.end());
    }
    return rows;
  }

  // Layout do corpo: desenha controles nos canvas e registra os alvos de clique.
  void layout(const sui::Box& body) {
    const float pad = 8.f;
    const float W = body.w, H = body.h;
    const SU::Vec4 dim = theme_.textDim;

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

    layoutLeft(H, topBarH, pad);
    layoutRight(W, topBarH, pad);

    // Canvas dos nos (centro) com moldura limpa.
    graphBox_ = {kLeftW + 4.f, topBarH + 4.f, std::max(10.f, W - kLeftW - kRightW - 8.f), std::max(10.f, H - topBarH - 8.f)};
    canvas_.addSolid(graphBox_.x - 1.f, graphBox_.y - 1.f, graphBox_.w + 2.f, graphBox_.h + 2.f, theme_.divider, 0.08f, 4.f);
    graphCanvas_.addSolid(graphBox_.x, graphBox_.y, graphBox_.w, graphBox_.h, theme_.surface, 0.1f, 3.f);
    if (fitPending_) { fitPending_ = false; tidyAndFit(); }   // grafo novo/aberto: arruma e enquadra
    drawGrid();
    hits_.push_back({graphBox_, Hit::Canvas, "", -1, -1});
    drawLinks();
    drawNodes();
    drawLinkPreview();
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

  // Esquerda: busca, lista de nos por categoria (rola), parametros e previa.
  void layoutLeft(float H, float topBarH, float pad) {
    const SU::Vec4 text = theme_.text, dim = theme_.textDim;
    const float leftX = pad, topY = topBarH + 8.f, leftW = kLeftW - 2 * pad;
    fieldRow(leftX, topY, leftW, 22.f, "", focus_ == Focus::Search ? buffer_ : search_, Focus::Search, "search");
    if (search_.empty() && focus_ != Focus::Search) canvas_.addText(leftX + 6.f, topY + 4.f, editor::T("Search nodes..."), kFontSize, dim, leftW - 12.f);

    const float listY = topY + 28.f, listH = std::clamp(H * 0.28f, 100.f, 190.f);
    listBox_ = {leftX, listY, leftW, listH};
    canvas_.addSolid(listBox_.x - 1.f, listBox_.y - 1.f, listBox_.w + 2.f, listBox_.h + 2.f, theme_.divider, 0.08f, 4.f);
    canvas_.addSolid(listBox_.x, listBox_.y, listBox_.w, listBox_.h, theme_.surface, 0.1f, 3.f);
    hits_.push_back({listBox_, Hit::Canvas, "list", -1, -1});   // antes dos botoes: o ultimo registrado vence; vazio da lista nao toca o canvas
    const std::vector<ListRow> rows = listRows();
    float contentH = 4.f;
    for (const ListRow& r : rows) contentH += r.header ? 18.f : 23.f;
    const float maxScroll = std::max(0.f, contentH - listH);
    leftScroll_ = std::clamp(leftScroll_, 0.f, maxScroll);
    float ry = listBox_.y + 2.f - leftScroll_;
    listCanvas_.setTextZ(0.9f);
    for (const ListRow& r : rows) {
      const float rh = r.header ? 18.f : 23.f;
      if (ry + rh > listBox_.y && ry < listBox_.y + listBox_.h) {
        if (r.header) listCanvas_.addText(listBox_.x + 6.f, ry + 3.f, editor::T(sg::categoryName(r.cat)), kFontSize - 1.f, theme_.accent, listBox_.w - 12.f);
        else buttonOn(listCanvas_, listBox_.x + 4.f, ry, listBox_.w - 14.f, 21.f, sg::opName(r.op), "add:" + std::to_string(static_cast<int>(r.op)), false, false, &listBox_);
      }
      ry += rh;
    }
    if (rows.empty()) listCanvas_.addText(listBox_.x + 6.f, listBox_.y + 6.f, editor::T("no node matches"), kFontSize, dim, listBox_.w - 12.f);
    if (maxScroll > 0.f) {   // barra de rolagem fina
      const float th = std::max(14.f, listBox_.h * listBox_.h / contentH);
      const float ty = listBox_.y + (listBox_.h - th) * (leftScroll_ / maxScroll);
      listCanvas_.addSolid(listBox_.x + listBox_.w - 6.f, ty, 3.f, th, theme_.textDim, 0.5f, 1.5f);
    }

    // Parametros do grafo.
    float y = listBox_.y + listH + 8.f;
    const float paramHeaderY = y;   // guardar p/ o contador "N total" ficar nesta linha, nao sobre os botoes de tipo
    canvas_.addText(leftX, y, editor::T("Parameters"), kLabelSize, text, leftW);
    y += 20.f;
    const char* kinds[6] = {"F", "V2", "V3", "Col", "V4", "Tex"};
    const float bw = (leftW - 5.f * 3.f) / 6.f;
    for (int i = 0; i < 6; ++i) button(leftX + static_cast<float>(i) * (bw + 3.f), y, bw, 20.f, kinds[i], "padd:" + std::to_string(i));
    y += 24.f;
    const int total = static_cast<int>(graph_.params.size());
    paramScroll_ = std::clamp(paramScroll_, 0, std::max(0, total - kParamRows));
    paramBox_ = {leftX, y, leftW, kParamRows * 19.f};
    for (int r = 0; r < kParamRows; ++r) {
      const int i = paramScroll_ + r;
      if (i >= total) break;
      const sg::Param& p = graph_.params[static_cast<std::size_t>(i)];
      button(leftX, y + static_cast<float>(r) * 19.f, leftW, 18.f, p.name + "  (" + sg::paramKindName(p.kind) + ")", "psel:" + std::to_string(i), i == paramSel_);
    }
    if (total == 0) canvas_.addText(leftX + 2.f, y + 2.f, editor::T("no parameters"), kFontSize, dim, leftW);
    else if (total > kParamRows) canvas_.addText(leftX + leftW - 60.f, paramHeaderY, std::to_string(total) + " total", kFontSize - 1.f, dim, 60.f, false);
    y += paramBox_.h + 8.f;

    // Previa.
    canvas_.addLine(leftX, y - 4.f, kLeftW - pad, y - 4.f, 1.f, theme_.divider, 0.15f);
    canvas_.addText(leftX, y + 2.f, editor::T("Preview"), kLabelSize, text, kLeftW - pad);
    y += 22.f;
    drawPreview(leftX, y, std::min(leftW, std::max(48.f, H - y - pad)));
  }

  // Direita: propriedades do parametro/no selecionado e erros.
  void layoutRight(float W, float topBarH, float pad) {
    const SU::Vec4 text = theme_.text, dim = theme_.textDim;
    const float topY = topBarH + 8.f;
    const float rx = W - kRightW + pad;
    const float rw = kRightW - 2 * pad;
    canvas_.addText(rx, topY, editor::T("Properties"), kLabelSize, text, rw);
    float py = topY + 24.f;
    if (paramValid()) {
      py = paramProperties(rx, py, rw);
    } else if (selectedValid()) {
      py = nodeProperties(rx, py, rw);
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
  }

  float groupTitle(float x, float y, float w, const std::string& label) {
    canvas_.addText(x, y, label, kFontSize, theme_.textDim, w);
    return y + 18.f;
  }

  float paramProperties(float rx, float py, float rw) {
    sg::Param& p = graph_.params[static_cast<std::size_t>(paramSel_)];
    canvas_.addText(rx, py, std::string("Parameter: ") + sg::paramKindName(p.kind), kFontSize, theme_.accent, rw);
    py += 20.f;
    py = field(rx, py, rw, "", editor::T("name"), p.name, Focus::Text, "pname");
    static const char* comp[4] = {"x", "y", "z", "w"};
    switch (p.kind) {
      case sg::PKind::Float: case sg::PKind::Vec2: case sg::PKind::Vec3: case sg::PKind::Vec4: {
        const int n = sg::comps(sg::paramTy(p.kind));
        for (int c = 0; c < n; ++c) py = field(rx, py, rw, "", comp[c], panel_common::numberText(p.value[static_cast<std::size_t>(c)]), Focus::Num, "p" + std::to_string(c));
        break;
      }
      case sg::PKind::Color:
        py = swatchRow(rx, py, rw, p.value, "param", -1);
        break;
      case sg::PKind::Texture:
        py = field(rx, py, rw, "", editor::T("texture path"), p.tex, Focus::Text, "ptex");
        break;
    }
    canvas_.addParagraph(rx, py, editor::T("Texture and node fields read this by name; the material Inspector can override it."), kFontSize - 1.f, theme_.textDim, rw);
    py += 44.f;
    py = groupTitle(rx, py, rw, editor::T("Node"));
    if (p.kind != sg::PKind::Texture) {
      button(rx, py, rw, 24.f, editor::T("Add Parameter node"), "pnode");
      py += 30.f;
    }
    button(rx, py, rw, 24.f, editor::T("Delete parameter"), "pdel", false, true);
    return py + 32.f;
  }

  float nodeProperties(float rx, float py, float rw) {
    const sg::Node& nd = graph_.nodes[static_cast<std::size_t>(selected_)];
    canvas_.addText(rx, py, sg::opName(nd.op), kFontSize, theme_.accent, rw);
    py += 20.f;
    py = field(rx, py, rw, "name", editor::T("name"), nd.name, Focus::Text, "name");
    if (nd.op == sg::Op::Constant) {
      const char* chan[] = {"r", "g", "b"};
      const char* labels[] = {"R", "G", "B"};
      for (std::size_t c = 0; c < 3; ++c) py = field(rx, py, rw, chan[c], labels[c], panel_common::numberText(nd.value[c]), Focus::Num, chan[c]);
      py = swatchRow(rx, py, rw, V4Of(nd.value), "const", selected_);
    } else if (nd.op == sg::Op::Clamp) {
      py = field(rx, py, rw, "min", "min", panel_common::numberText(nd.param[0]), Focus::Num, "min");
      py = field(rx, py, rw, "max", "max", panel_common::numberText(nd.param[1]), Focus::Num, "max");
    } else if (nd.op == sg::Op::Ssp) {
      py = field(rx, py, rw, "min", editor::T("wrap (0..1)"), panel_common::numberText(nd.param[0]), Focus::Num, "min");
      py = field(rx, py, rw, "max", editor::T("strength (0..1)"), panel_common::numberText(nd.param[1]), Focus::Num, "max");
      const char* sspKeys[9] = {"sr", "sg", "sb", "nr", "ng", "nb", "hr", "hg", "hb"};
      const char* lbls[9] = {"Shadow R", "Shadow G", "Shadow B", "Neutral R", "Neutral G", "Neutral B", "Highlight R", "Highlight G", "Highlight B"};
      for (int k = 0; k < 9; ++k) {
        const float val = k < 3 ? nd.sssShadow[static_cast<std::size_t>(k)] : (k < 6 ? nd.sssNeutral[static_cast<std::size_t>(k - 3)] : nd.sssHighlight[static_cast<std::size_t>(k - 6)]);
        py = field(rx, py, rw, sspKeys[k], lbls[k], panel_common::numberText(val), Focus::Num, sspKeys[k]);
      }
    } else if (nd.op == sg::Op::Value) {
      const char* tn[4] = {"Float", "Vec2", "Vec3", "Vec4"};
      const float bw = (rw - 9.f) / 4.f;
      for (int t = 0; t < 4; ++t) button(rx + static_cast<float>(t) * (bw + 3.f), py, bw, 20.f, tn[t], "vt:" + std::to_string(t + 1), sg::comps(nd.vtype) == t + 1);
      py += 28.f;
      static const char* comp[4] = {"x", "y", "z", "w"};
      for (int c = 0; c < sg::comps(nd.vtype); ++c) py = field(rx, py, rw, "", comp[c], panel_common::numberText(nd.vec[static_cast<std::size_t>(c)]), Focus::Num, "v" + std::to_string(c));
    } else if (sg::usesTexture(nd.op)) {
      py = field(rx, py, rw, "", nd.op == sg::Op::Flow ? editor::T("flow map (optional)") : editor::T("texture path or @param"), nd.tex, Focus::Text, "tex");
      canvas_.addParagraph(rx, py, editor::T("Path is relative to the project. @name uses the Texture parameter with that name."), kFontSize - 1.f, theme_.textDim, rw);
      py += 44.f;
    } else if (nd.op == sg::Op::Parameter) {
      canvas_.addText(rx, py, editor::T("parameter"), kFontSize, theme_.textDim, rw);
      py += 18.f;
      bool any = false;
      for (std::size_t i = 0; i < graph_.params.size(); ++i) {
        if (graph_.params[i].kind == sg::PKind::Texture) continue;
        any = true;
        button(rx, py, rw, 20.f, graph_.params[i].name, "pick:" + std::to_string(i), graph_.params[i].name == nd.pname);
        py += 24.f;
      }
      if (!any) { canvas_.addText(rx, py, editor::T("add a parameter on the left"), kFontSize, theme_.textDim, rw); py += 20.f; }
    }
    if (nd.op == sg::Op::Noise) {
      button(rx, py, (rw - 3.f) / 2.f, 20.f, "Value", "mode:0", nd.mode == 0);
      button(rx + (rw + 3.f) / 2.f, py, (rw - 3.f) / 2.f, 20.f, "Gradient", "mode:1", nd.mode == 1);
      py += 28.f;
    } else if (nd.op == sg::Op::Gradient) {
      button(rx, py, (rw - 3.f) / 2.f, 20.f, "Linear", "mode:0", nd.mode == 0);
      button(rx + (rw + 3.f) / 2.f, py, (rw - 3.f) / 2.f, 20.f, "Radial", "mode:1", nd.mode == 1);
      py += 28.f;
    }
    if (nd.op != sg::Op::Output) {
      py = groupTitle(rx, py + 4.f, rw, editor::T("Node"));
      button(rx, py, rw, 24.f, editor::T("Delete node"), "delete", false, true); py += 32.f;
    }
    return py;
  }

  static sg::V4 V4Of(const sg::V3& v) { return sg::V4{v[0], v[1], v[2], 1.f}; }

  // Amostra de cor clicavel (abre o seletor). Devolve a linha de baixo.
  float swatchRow(float x, float y, float w, const sg::V4& c, const std::string& key, int node) {
    const SU::Vec4 col = sui::Srgb(std::clamp(c[0], 0.f, 1.f), std::clamp(c[1], 0.f, 1.f), std::clamp(c[2], 0.f, 1.f), 1.f);
    canvas_.addSolid(x - 1.f, y - 1.f, w + 2.f, 22.f, theme_.divider, 0.28f, 5.f);
    canvas_.addSolid(x, y, w, 20.f, col, 0.3f, 4.f);
    hits_.push_back({{x, y, w, 20.f}, Hit::Swatch, key, node, -1});
    return y + 28.f;
  }

  void graphButton(float x, float y, float w, float h, const std::string& label, const std::string& key) {
    const bool hot = mouseIn({x, y, w, h});
    graphCanvas_.setTextZ(0.76f);
    button_canvas::draw(graphCanvas_, {x, y, w, h}, label, {hot ? theme_.accent : theme_.panel, hot ? theme_.accent : theme_.divider, theme_.text}, {.z = 0.75f});
    hits_.push_back({{x, y, w, h}, Hit::Button, key, -1, -1});
  }

  std::string compileText() const {
    if (errors_.empty()) return editor::T("Graph ok: ready to export");
    return editor::T("Graph has errors: export blocked");
  }

  // ---- Previa ------------------------------------------------------------------------------------------------
  struct TexEntry {
    tool::Texture tex;
    bool ok = false;
  };

  // Textura do projeto decodificada (cache por caminho); falha e lembrada para nao reler o disco a cada quadro.
  const TexEntry& texEntry(const std::string& path) {
    auto it = texCache_.find(path);
    if (it != texCache_.end()) return it->second;
    TexEntry e;
    std::string err;
    e.ok = !path.empty() && loadImageFile(resolved(path).string(), e.tex, &err) && e.tex.valid();
    return texCache_.emplace(path, std::move(e)).first->second;
  }
  // Amostra mais proxima com repeticao (mesma regra de tool::Texture). Arquivo ruim: magenta, para ficar visivel.
  sg::V4 sampleTexture(const std::string& path, float u, float v) {
    const TexEntry& e = texEntry(path);
    if (!e.ok) return sg::V4{1.f, 0.f, 1.f, 1.f};
    std::uint8_t px[4];
    e.tex.texel(u, v, px);   // mesma repeticao de tool::Texture, em qualquer formato
    return sg::V4{px[0] / 255.f, px[1] / 255.f, px[2] / 255.f, px[3] / 255.f};
  }

  void drawPreview(float x, float y, float size);

  // ---- Controles ---------------------------------------------------------------------------------------------
  static sui::Box isect(const sui::Box& a, const sui::Box& b) {
    const float x0 = std::max(a.x, b.x), y0 = std::max(a.y, b.y), x1 = std::min(a.x + a.w, b.x + b.w), y1 = std::min(a.y + a.h, b.y + b.h);
    return {x0, y0, std::max(0.f, x1 - x0), std::max(0.f, y1 - y0)};
  }

  // Botao com borda, hover e estado ativo/perigo; registra o alvo. `clip`: o alvo vale so dentro dessa caixa (lista com rolagem).
  void buttonOn(sui::Canvas& cv, float x, float y, float w, float h, const std::string& label, const std::string& key, bool active = false, bool danger = false,
                const sui::Box* clip = nullptr) {
    const sui::Box full{x, y, w, h};
    const sui::Box hitBox = clip ? isect(full, *clip) : full;
    const bool hot = hitBox.w > 0.f && hitBox.h > 0.f && mouseIn(hitBox);
    const SU::Vec4 border = (hot || active) ? (danger ? theme_.error : theme_.accent) : theme_.divider;
    const SU::Vec4 fill = (hot || active) ? (danger ? theme_.error : theme_.accent) : theme_.panel;
    button_canvas::draw(cv, full, label, {fill, border, theme_.text});
    if (hitBox.w > 0.f && hitBox.h > 0.f) hits_.push_back({hitBox, Hit::Button, key, -1, -1});
  }
  void button(float x, float y, float w, float h, const std::string& label, const std::string& key, bool active = false, bool danger = false) {
    buttonOn(canvas_, x, y, w, h, label, key, active, danger);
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
  bool isFocused(Focus f, const std::string& key) const { return focus_ == f && (f == Focus::Path || f == Focus::Search || key == focusKey_); }

  void drawGrid();

  // Caixa de um no na tela (pan + zoom aplicados). O node SSP alterna entre quadrado compacto e expandido.
  sui::Box nodeBox(const sg::Node& nd) const {
    if (nd.op == sg::Op::Ssp) {
      const float w = nd.expanded ? 220.f : 150.f;
      const float h = nd.expanded ? 196.f : 118.f;
      return {graphBox_.x + pan_.x + nd.x * zoom_, graphBox_.y + pan_.y + nd.y * zoom_, w * zoom_, h * zoom_};
    }
    const int pinRows = std::max({1, inRowOffset(nd.op) + inputCount(nd.op), outputCount(nd.op)});
    const int rows = pinRows + (hasDetailRow(nd.op) ? 1 : 0);
    const float h = kTitleH + 10.f + static_cast<float>(rows) * kRowH;
    return {graphBox_.x + pan_.x + nd.x * zoom_, graphBox_.y + pan_.y + nd.y * zoom_, nodeWidth(nd) * zoom_, h * zoom_};
  }
  // Centro da linha de pinos `row` (0 = primeira abaixo do titulo e da linha de resumo).
  float rowY(const sui::Box& b, const sg::Node& nd, int row) const {
    return b.y + (kTitleH + 12.f + (hasDetailRow(nd.op) ? kRowH : 0.f) + static_cast<float>(row) * kRowH) * zoom_;
  }
  // Ponto de conexao de uma entrada (borda esquerda) ou de uma saida (borda direita).
  SU::Vec2 inPortCenter(const sui::Box& b, const sg::Node& nd, int k) const { return {b.x, rowY(b, nd, inRowOffset(nd.op) + k)}; }
  SU::Vec2 outPortCenter(const sui::Box& b, const sg::Node& nd, int pin) const { return {b.x + b.w, rowY(b, nd, pin)}; }
  SU::Vec2 graphPoint(float x, float y) const { return {(x - graphBox_.x - pan_.x) / zoom_, (y - graphBox_.y - pan_.y) / zoom_}; }

  void applyZoom(float factor);

  void portSquare(SU::Vec2 c, SU::Vec4 color, float z) { graphCanvas_.addSolid(c.x - kPort * 0.5f, c.y - kPort * 0.5f, kPort, kPort, color, z, kPort * 0.5f); }

  std::vector<SU::Vec2> drawCurve(SU::Vec2 a, SU::Vec2 b, SU::Vec4 color, float z);
  void drawLinks();
  void drawLinkPreview();

  static std::string baseName(const std::string& path) {
    const std::size_t p = path.find_last_of("/\\");
    return p == std::string::npos ? path : path.substr(p + 1);
  }

  void inlineNumber(std::size_t i, int k, int c, float x, float y, float w, float h, float z);
  void inlineField(std::size_t i, int k, float x, float y, float w, float h, float z);
  void drawNodeChrome(std::size_t i, const sg::Node& nd, const sui::Box& b, float titleH, float fs, float z);
  void drawNodeSummary(std::size_t i, const sg::Node& nd, const sui::Box& b, float titleH, float fs, float z);
  void drawNodeSsp(std::size_t i, const sg::Node& nd, const sui::Box& b, float titleH, float fs, float z);
  void drawNodePorts(std::size_t i, const sg::Node& nd, const sui::Box& b, bool compact, float fs, float z);
  void drawNodes();
  void pinTip(const std::string& text, float x, float y, float w, float h);
  SU::Rect menuWindow() const { return SU::Rect{{0.f, 0.f}, {body_.w, body_.h}}; }
  void openNodeMenu(float x, float y);
  void drawMenuTexts();

  // ---- Eventos (shader_graph_panel_events.hpp) ---------------------------------------------------------
  bool handleMouseDown(const SDL_MouseButtonEvent& btn);
  bool handleMouseUp(const SDL_MouseButtonEvent& btn);
  bool handleMouseMotion(const SDL_MouseMotionEvent& mot);
  bool handleMouseWheel(const SDL_MouseWheelEvent& wh);
  void pointerDown(float x, float y);
  void pointerMove(float x, float y);
  void pointerUp(float x, float y);
  void rightClick(float x, float y);
  bool keyDown(SDL_Keycode key, SDL_Keymod mod);
  void buttonAction(const std::string& key);

  // ---- Campos de valor -----------------------------------------------------------------------------------
  bool paramValid() const { return paramSel_ >= 0 && paramSel_ < static_cast<int>(graph_.params.size()); }

  // Chaves numericas: cor (r g b), limites (min max), SSP (sr..hb), Value (v0..v3), parametro (p0..p3) e inline (i:pino:comp).
  static bool isNumKey(const std::string& key) {
    if (key.size() == 2 && (key[0] == 'p' || key[0] == 'v') && key[1] >= '0' && key[1] <= '3') return true;
    if (key.rfind("i:", 0) == 0) return true;
    return key == "r" || key == "g" || key == "b" || key == "min" || key == "max" ||
           key == "sr" || key == "sg" || key == "sb" || key == "nr" || key == "ng" || key == "nb" ||
           key == "hr" || key == "hg" || key == "hb";
  }
  // Chaves de cor e do SSP ficam em 0..1.
  static bool isUnitKey(const std::string& key) {
    return key == "r" || key == "g" || key == "b" || key == "sr" || key == "sg" || key == "sb" || key == "nr" || key == "ng" || key == "nb" ||
           key == "hr" || key == "hg" || key == "hb";
  }
  // Ponteiro para o float que a chave edita (nullptr se o alvo nao existe mais).
  float* numPtr(const std::string& key) {
    if (key.size() == 2 && key[0] == 'p' && key[1] >= '0' && key[1] <= '3')
      return paramValid() ? &graph_.params[static_cast<std::size_t>(paramSel_)].value[static_cast<std::size_t>(key[1] - '0')] : nullptr;
    if (!selectedValid()) return nullptr;
    sg::Node& nd = graph_.nodes[static_cast<std::size_t>(selected_)];
    if (key.size() == 2 && key[0] == 'v' && key[1] >= '0' && key[1] <= '3') return &nd.vec[static_cast<std::size_t>(key[1] - '0')];
    if (key.rfind("i:", 0) == 0) {
      const int k = std::atoi(key.c_str() + 2);
      const std::size_t colon = key.find(':', 2);
      const int c = colon == std::string::npos ? 0 : std::atoi(key.c_str() + colon + 1);
      return (k >= 0 && k < sg::kMaxIn && c >= 0 && c < 4) ? &nd.inl[static_cast<std::size_t>(k)][static_cast<std::size_t>(c)] : nullptr;
    }
    if (key == "r") return &nd.value[0];
    if (key == "g") return &nd.value[1];
    if (key == "b") return &nd.value[2];
    if (key == "min") return &nd.param[0];
    if (key == "max") return &nd.param[1];
    if (key == "sr") return &nd.sssShadow[0];
    if (key == "sg") return &nd.sssShadow[1];
    if (key == "sb") return &nd.sssShadow[2];
    if (key == "nr") return &nd.sssNeutral[0];
    if (key == "ng") return &nd.sssNeutral[1];
    if (key == "nb") return &nd.sssNeutral[2];
    if (key == "hr") return &nd.sssHighlight[0];
    if (key == "hg") return &nd.sssHighlight[1];
    if (key == "hb") return &nd.sssHighlight[2];
    return nullptr;
  }
  void writeNum(const std::string& key, float v) {
    float* p = numPtr(key);
    if (!p) return;
    const bool ssp = selectedValid() && graph_.nodes[static_cast<std::size_t>(selected_)].op == sg::Op::Ssp;
    *p = (isUnitKey(key) || ((key == "min" || key == "max") && ssp)) ? std::clamp(v, 0.f, 1.f) : v;
  }
  static float parseNumber(std::string s) {
    for (char& ch : s) if (ch == ',') ch = '.';
    return static_cast<float>(std::strtod(s.c_str(), nullptr));
  }

  // Texto que a chave edita (nullptr: nao existe).
  std::string* textPtr(const std::string& key) {
    if (key == "ptex") return paramValid() ? &graph_.params[static_cast<std::size_t>(paramSel_)].tex : nullptr;
    if (key == "pname") return paramValid() ? &graph_.params[static_cast<std::size_t>(paramSel_)].name : nullptr;
    if (!selectedValid()) return nullptr;
    sg::Node& nd = graph_.nodes[static_cast<std::size_t>(selected_)];
    if (key == "name") return &nd.name;
    if (key == "tex") return &nd.tex;
    return nullptr;
  }

  void beginField(const std::string& key) {
    if (key == "path") {
      focus_ = Focus::Path;
      buffer_ = path_;
      return;
    }
    if (key == "search") {
      focus_ = Focus::Search;
      focusKey_ = key;
      buffer_ = search_;
      return;
    }
    if (isNumKey(key)) {
      if (float* p = numPtr(key)) {
        focus_ = Focus::Num;
        focusKey_ = key;
        buffer_ = panel_common::numberText(*p);
      }
      return;
    }
    if (std::string* t = textPtr(key)) {
      focus_ = Focus::Text;
      focusKey_ = key;
      buffer_ = *t;
    }
  }

  // Aplica o texto digitado no campo focado e sai do foco.
  void commitFocus() {
    if (focus_ == Focus::None) return;
    if (focus_ == Focus::Path) path_ = buffer_;
    else if (focus_ == Focus::Search) { search_ = buffer_; leftScroll_ = 0.f; }
    else if (focus_ == Focus::Num) writeNum(focusKey_, parseNumber(buffer_));
    else if (focus_ == Focus::Text) {
      if (focusKey_ == "pname") renameParam(paramSel_, buffer_);
      else if (std::string* t = textPtr(focusKey_)) *t = buffer_;
    }
    focus_ = Focus::None;
    focusKey_.clear();
    buffer_.clear();
    revalidate();
  }

  // ---- Seletor de cor ------------------------------------------------------------------------------------
  void openPicker(const HitItem& hit) {
    float* rgb = nullptr;
    if (hit.key == "param") { if (paramValid()) rgb = graph_.params[static_cast<std::size_t>(paramSel_)].value.data(); }
    else if (hit.index >= 0 && hit.index < static_cast<int>(graph_.nodes.size())) {
      sg::Node& nd = graph_.nodes[static_cast<std::size_t>(hit.index)];
      if (hit.key == "const") rgb = nd.value.data();
      else if (hit.key.rfind("i:", 0) == 0) {
        const int k = std::atoi(hit.key.c_str() + 2);
        if (k >= 0 && k < sg::kMaxIn) rgb = nd.inl[static_cast<std::size_t>(k)].data();
      }
    }
    if (!rgb) return;
    constexpr float kW = 232.f, kH = 210.f;
    const float total = kH + color_popup::ColorPopup::kExtraH;
    const float px = std::clamp(hit.box.x, 4.f, std::max(4.f, body_.w - kW - 4.f));
    const float py = std::clamp(hit.box.y + hit.box.h + 4.f, 4.f, std::max(4.f, body_.h - total - 4.f));
    popup_.open(1u, rgb, SU::Rect{{px, py}, {kW, kH}});
  }
  color_popup::Look popupLook() const {
    color_popup::Look look;
    look.frame.cornerRadius = editor::ui_style::windowRadius();
    look.frame.background = theme_.panel;
    look.frame.border = theme_.divider;
    look.field = theme_.surface;
    look.fieldFocus = theme_.surface;
    look.text = theme_.text;
    look.selection = theme_.accent;
    look.font = kFontSize;
    look.fieldFont = editor::ui_style::uiFont(kFontSize);
    look.zPanel = 0.95f;
    return look;
  }

  // ---- Operacoes do grafo ------------------------------------------------------------------------------
  // Itens do auto-layout (tamanho em espaco do grafo, tirado do nodeBox sem zoom).
  std::vector<node_layout::Item> layoutItems(std::vector<node_layout::Edge>* edges = nullptr) const {
    std::vector<node_layout::Item> v;
    for (std::size_t i = 0; i < graph_.nodes.size(); ++i) {
      const sg::Node& n = graph_.nodes[i];
      const sui::Box b = nodeBox(n);
      v.push_back({{n.x, n.y, b.w / zoom_, b.h / zoom_}, n.hasPos});
      if (edges)
        for (int src : n.in)
          if (src >= 0 && src < static_cast<int>(graph_.nodes.size())) edges->push_back({src, static_cast<int>(i)});
    }
    return v;
  }

  void tidyAndFit() {
    std::vector<node_layout::Edge> edges;
    auto items = layoutItems(&edges);
    node_layout::autoLayout(items, edges);
    for (std::size_t i = 0; i < items.size(); ++i) {
      graph_.nodes[i].x = items[i].r.x;
      graph_.nodes[i].y = items[i].r.y;
      graph_.nodes[i].hasPos = true;
    }
    const auto f = node_layout::fitView(items, graphBox_.w, graphBox_.h, 24.f, 0.35f, 1.f);
    zoom_ = f.zoom;
    pan_ = {f.panX, f.panY};
  }

  void addNode(sg::Op op, SU::Vec2 at) {
    if (op == sg::Op::Output && graph_.outputId() >= 0) {   // a saida e unica: so seleciona a que ja existe
      selected_ = graph_.outputId();
      paramSel_ = -1;
      status_ = editor::T("the graph already has an Output");
      return;
    }
    const int id = graph_.add(op, sg::opName(op));
    sg::Node& nd = graph_.nodes[static_cast<std::size_t>(id)];
    {   // lugar livre perto do ponto pedido (o no novo ainda nao conta na lista)
      auto items = layoutItems();
      items.pop_back();
      const sui::Box nb = nodeBox(nd);
      const auto r = node_layout::freeSpot(items, nb.w / zoom_, nb.h / zoom_, at.x + nb.w / zoom_ * 0.5f, at.y + nb.h / zoom_ * 0.5f);
      at = {r.x, r.y};
    }
    nd.x = at.x;
    nd.y = at.y;
    if (op == sg::Op::Ssp) { nd.param[0] = 0.3f; nd.param[1] = 1.f; }
    if (op == sg::Op::Value) nd.vec = sg::F4(1.f);
    if (op == sg::Op::Parameter)
      for (const sg::Param& p : graph_.params) if (p.kind != sg::PKind::Texture) { nd.pname = p.name; break; }
    selected_ = id;
    paramSel_ = -1;
    revalidate();
  }

  // Novo parametro com nome livre (o usuario renomeia depois; o nome e a chave: sem duplicata).
  void addParam(sg::PKind kind) {
    static const char* bases[6] = {"float", "vec2", "vec3", "color", "vec4", "texture"};
    const std::string base = bases[std::clamp(static_cast<int>(kind), 0, 5)];
    std::string name = base;
    for (int n = 2; graph_.findParam(name) >= 0; ++n) name = base + "_" + std::to_string(n);
    paramSel_ = graph_.addParam(name, kind);
    selected_ = -1;
    paramScroll_ = std::max(0, static_cast<int>(graph_.params.size()) - kParamRows);
  }

  // Renomeia o parametro e os nos que o liam (nome vazio ou ja usado e recusado).
  void renameParam(int idx, const std::string& name) {
    if (idx < 0 || idx >= static_cast<int>(graph_.params.size())) return;
    const std::string old = graph_.params[static_cast<std::size_t>(idx)].name;
    if (name.empty() || name == old) return;
    if (graph_.findParam(name) >= 0) { status_ = editor::T("name already used"); return; }
    graph_.params[static_cast<std::size_t>(idx)].name = name;
    for (sg::Node& n : graph_.nodes) {
      if (n.op == sg::Op::Parameter && n.pname == old) n.pname = name;
      if (sg::usesTexture(n.op) && n.tex == "@" + old) n.tex = "@" + name;
    }
  }

  void deleteSelected() {
    if (!selectedValid()) return;
    graph_.removeNode(selected_);
    selected_ = -1;
    revalidate();
  }

  void revalidate() { sg::validate(graph_, errors_); }

  bool selectedValid() const { return selected_ >= 0 && selected_ < static_cast<int>(graph_.nodes.size()); }

  // Abre um arquivo .shadernodes.json ou .shadergraph.json (caminho do campo). Erro aparece no status.
  void openFile();
  void saveFile();
  void exportCode(bool hlsl);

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

  // Alvo de cima que contem o ponto, entre os tipos pedidos (o ultimo registrado vence).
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
            {graphBox_.x + body.x, graphBox_.y + body.y, graphBox_.x + body.x + graphBox_.w, graphBox_.y + body.y + graphBox_.h},
            {listBox_.x + body.x, listBox_.y + body.y, listBox_.x + body.x + listBox_.w, listBox_.y + body.y + listBox_.h}};
  }

  framed::Chrome chrome_;
  sui::Canvas canvas_;        // painel (esquerda, direita, barra): recorte do corpo
  sui::Canvas graphCanvas_;   // canvas dos nos: recorte da area do grafo
  sui::Canvas overlay_;       // textos do seletor de cor (por cima de tudo)
  sui::Canvas listCanvas_;    // lista de nos da esquerda: recorte da caixa da lista (rolagem)
  color_popup::ColorPopup popup_{canvas_, overlay_};
  sui::Theme theme_{};
  sui::SpriteUiSdlRenderer& sdl_;
  sg::Graph& graph_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;
  SDL_Window* window_ = nullptr;

  sui::Box body_{};
  sui::Box graphBox_{};
  sui::Box listBox_{};
  sui::Box paramBox_{};
  SU::Vec2 pan_{0.f, 0.f};
  float zoom_ = 1.f;
  float leftScroll_ = 0.f;
  int paramScroll_ = 0;
  bool fitPending_ = true;   // arrumar e enquadrar no proximo desenho
  bool midPan_ = false;
  bool popupPressed_ = false;   // o botao esquerdo foi apertado dentro do seletor de cor
  std::vector<HitItem> hits_;
  std::vector<LinkCurve> curves_;   // cabos do quadro (clique direito)
  std::vector<std::string> errors_;  // erros de validacao do grafo (atualizados a cada mudanca)
  std::unordered_map<std::string, TexEntry> texCache_;   // texturas decodificadas para a previa

  Drag drag_ = Drag::None;
  pointer_capture::PointerCapture capture_;
  std::string scrubKey_;
  float scrubStartX_ = 0.f, scrubStartVal_ = 0.f;
  bool scrubMoved_ = false;
  int selected_ = -1;
  int paramSel_ = -1;
  std::size_t dragIdx_ = 0;
  int linkFrom_ = -1;
  int linkFromPin_ = 0;
  Elm::Dropdown nodeMenu_;
  Elm::DropdownStyle dropdownStyle_;
  std::vector<sg::Op> menuOps_;
  SU::Vec2 cursor_{0.f, 0.f}, menuAt_{0.f, 0.f};
  float grabX_ = 0.f, grabY_ = 0.f, lastX_ = -1.f, lastY_ = -1.f;
  bool textInputOn_ = false;
  bool keyboardOwned_ = false;

  Focus focus_ = Focus::None;
  std::string focusKey_, buffer_, search_;
  // Padrao novo usa .shadernodes.json; .shadergraph.json continua abrindo normalmente.
  std::string path_ = "Materials/shader_nodes.shadernodes.json";   // arquivo do grafo (relativo a pasta do projeto)
  std::string baseDir_;   // pasta do projeto (vazia = pasta atual)
  std::string status_;

  // Caminho real do arquivo: pasta do projeto + caminho do campo.
  std::filesystem::path resolved(const std::string& rel) const {
    const std::filesystem::path p(rel);
    return baseDir_.empty() || p.is_absolute() ? p : std::filesystem::path(baseDir_) / p;
  }
};

}  // namespace editor

#include "shader_graph_panel_nodes.hpp"
#include "shader_graph_panel_events.hpp"
#include "shader_graph_panel_io.hpp"
