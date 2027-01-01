// ToolEngine Editor - modelo do Canvas (UI do jogo): tipos de elemento, CanvasComp e JSON do Canvas.
// Tirado de components.hpp (plano 21, passo 1.13): so mover, sem mudar comportamento.
#pragma once
#include "canvas_hud_json.hpp"
#include "canvas_text_place.hpp"
#include "canvas_division.hpp"
#include "canvas_regions.hpp"
#include "free_values.hpp"
#include "scene_json.hpp"          // ser:: (leitura e gravacao do JSON)
#include "tool/canvas/canvas_layout.hpp"
#include "tool/core/json.hpp"
#include "tool/scene/scene.hpp"
#include "ui_element_scale.hpp"
#include "ui_ids.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace editor {

// Tipos de elemento de UI do jogo.
// Os quatro primeiros valores sao os antigos (arquivos salvos dependem deles): nao reordenar.
// Image = imagem do projeto; Window = painel com faixa de titulo; Menu = botoes em coluna; List = linhas de texto;
// Inventory = grade de slots (rows x cols); ListContainer = regiao com rolagem (linhas cortadas pela caixa).
// Reticle = lista de miras; Stick, DPad e TouchButton = controles de toque (canvas_hud.hpp).
enum class UiKind : int { Text = 0, Panel, Button, Bar, Image, Window, Menu, List, Inventory, ListContainer, Reticle, Stick, DPad, TouchButton, Count };
// Maximo de textos (itens de Menu/List/ListContainer, rotulos de slots do Inventory) por elemento.
constexpr int kMaxUiEntries = 12;
// Tamanho de cada texto de entrada, com o zero final.
constexpr int kUiEntryLen = 32;
// Elemento de UI dentro de um canvas: posicao e tamanho em fracao do canvas, cor, texto e acao do botao.
struct UiElem {
  char id[32] = "";   // id unico do elemento no jogo inteiro, gerado na criacao (ver ui_ids.hpp): "e" + base36
  char parentId[32] = "";   // id da Window pai no mesmo Canvas (vazio = raiz do Canvas)
  int region = 0;     // regiao do canvas onde o elemento esta (calculada pelo editor, ver canvas_regions.hpp)
  int z = 0;          // ordem Z: o de valor maior fica por cima dos outros
  int kind = 0; char text[64] = "Text"; float x = 0.05f, y = 0.05f, w = 0.2f, h = 0.08f; float color[4] = {1.f, 1.f, 1.f, 1.f};
  char action[40] = "";
  float maxValue = 100.f;
  float fontScale = 1.f;
  float scale = 1.f;          // escala do elemento a partir do centro (animacao de crescer e diminuir); 1 = normal
  float radius = 0.f; // raio do canto em pixels de projeto (0 = quadrado); limitado a metade do menor lado ao desenhar
  char name[64] = "";         // nome do elemento (so para a Hierarchy e o Inspector)
  char image[96] = "";        // imagem PNG/JPEG do projeto (caminho relativo); vazio = sem imagem. Image e Button usam
  bool shadow = false;        // sombra projetada (texto e elementos); desligada por padrao
  float shadowX = 2.f, shadowY = 2.f;   // deslocamento da sombra, em pixels de projeto
  float shadowBlur = 0.f;     // suavizacao da sombra em pixels de projeto (0 = borda dura); vira camadas com alfa decrescente
  float shadowColor[4] = {0.f, 0.f, 0.f, 0.6f};   // cor RGBA 0..1 da sombra
  float wrapWidth = 0.f;      // Text: largura de quebra de linha em pixels de projeto (0 = sem quebra)
  int alignX = 0, alignY = 0; // Text, Panel e Button: onde o texto fica na caixa (0 = esquerda/topo, 1 = meio, 2 = direita/base)
  float padding = 0.f;        // margem interna do texto, em pixels de projeto
  int rows = 3, cols = 4;     // Inventory: linhas e colunas de slots
  int entryCount = 0;         // quantidade de textos validos em entries (Menu, List, ListContainer, rotulos do Inventory)
  char entries[kMaxUiEntries][kUiEntryLen] = {};   // textos das entradas (um por botao, linha ou slot)
  bool preserveAspect = false;   // Image e Inventory: imagem encaixada mantendo a proporcao (sem esticar); padrao: estica
  char slotBackImage[96] = "";   // Inventory: imagem de fundo de cada slot (caminho do projeto); vazio = quadrado de sempre
  char slotFrontImage[96] = "";  // Inventory: imagem da frente de cada slot, sobre o fundo e abaixo do rotulo
  int anchor9 = 0;               // PN-10: indice 0..8 (TopLeft..BottomRight)
  bool useAnchor9 = false;       // PN-10: false = comportamento legado; true = resolveAnchoredRect
  char animName[32] = "";        // PN-17: animacao SpriteUI opcional (Fade, ScalePulse, Shake, Rotate, Slide)
  int skin = 0;                  // estilo pronto da SpriteUI: 0 = classico, n = ControlSkin n - 1
  ToolEngine::SpriteUi::Elements::ReticleSet reticle;   // Reticle: as miras e a ativa
  float reticleLast[3] = {};     // so no Play: camera do quadro anterior, para medir a velocidade
  bool reticleSeen = false, reticleAim = false;
};
// Maximo de elementos de UI por canvas.
constexpr int kMaxUi = 200;
// Painel e botao sempre tiveram o texto no centro; o elemento Text nascia no canto.
inline bool textCentered(int kind) { return kind == static_cast<int>(UiKind::Panel) || kind == static_cast<int>(UiKind::Button); }
// Poe o tamanho padrao (fracao do canvas), o raio e as entradas de exemplo de um tipo de elemento novo. Nao mexe em
// posicao, cor, id nem z.
inline void initUiKind(UiElem& e, int kind) {
  e.kind = kind;
  auto entry = [&e](const char* t) {
    if (e.entryCount < kMaxUiEntries) std::snprintf(e.entries[e.entryCount++], kUiEntryLen, "%s", t);
  };
  e.entryCount = 0;
  e.alignX = textCentered(kind) ? 1 : 0; e.alignY = 1; e.padding = 0.f;   // texto novo nasce no meio da altura
  switch (static_cast<UiKind>(kind)) {
    case UiKind::Image: e.w = 0.12f; e.h = 0.2f; e.text[0] = 0; break;
    case UiKind::Window: e.w = 0.3f; e.h = 0.4f; e.radius = 4.f; std::snprintf(e.text, sizeof e.text, "%s", "Window"); break;
    case UiKind::Menu: e.w = 0.18f; e.h = 0.3f; e.radius = 6.f; e.text[0] = 0; entry("Start"); entry("Options"); entry("Quit"); break;
    case UiKind::List: e.w = 0.2f; e.h = 0.3f; e.text[0] = 0; entry("Item 1"); entry("Item 2"); entry("Item 3"); break;
    case UiKind::Inventory: e.w = 0.25f; e.h = 0.25f; e.radius = 3.f; e.rows = 3; e.cols = 4; e.text[0] = 0; break;
    case UiKind::ListContainer: e.w = 0.25f; e.h = 0.35f; e.radius = 4.f; e.text[0] = 0;
      for (int i = 1; i <= 8; ++i) { char b[kUiEntryLen]; std::snprintf(b, sizeof b, "Row %d", i); entry(b); } break;
    case UiKind::Reticle: e.w = 0.06f; e.h = 0.1f; e.text[0] = 0; e.maxValue = 6.f;
      if (e.reticle.items.empty()) (void)e.reticle.Add(ToolEngine::SpriteUi::Elements::MakeReticle(ToolEngine::SpriteUi::Elements::ReticlePattern::Cross, "Cross"));
      break;
    case UiKind::Stick: e.w = 0.16f; e.h = 0.28f; e.text[0] = 0; std::snprintf(e.action, sizeof e.action, "%s", "move"); break;
    case UiKind::DPad: e.w = 0.15f; e.h = 0.27f; e.text[0] = 0; std::snprintf(e.action, sizeof e.action, "%s", "move"); break;
    case UiKind::TouchButton: e.w = 0.08f; e.h = 0.14f; std::snprintf(e.text, sizeof e.text, "%s", "A"); std::snprintf(e.action, sizeof e.action, "%s", "jump"); break;
    default: break;
  }
}

// Troca o tipo de um elemento que ja existe. Uma reticula sem miras nao teria o que mostrar: recebe a primeira.
inline void changeUiKind(UiElem& e, int kind) {
  e.kind = kind;
  if (kind == static_cast<int>(UiKind::Reticle) && e.reticle.items.empty()) initUiKind(e, kind);
}

// Canvas: a UI de jogo. Fica sobre a camera escolhida (camera vazia = todas as Principais), com ancora e tamanho
// (engine/canvas), e os elementos (texto, painel, botao, barra) em fracoes do proprio canvas. O cache guarda o
// retangulo do quadro atual e so e refeito quando o layout ou a area da camera mudam.
inline constexpr tool::canvas::Screen kDesignRef{1920.f, 1080.f};   // referencia dos layouts (pixels de projeto)
// Canvas de UI do jogo: layout/estilo/cache, camera alvo, cores, pontos e linhas de divisao, regioes e ate kMaxUi elementos.
struct CanvasComp {
  tool::canvas::Layout layout;
  tool::canvas::Style style;
  tool::canvas::Cache cache;
  char camera[40] = "";
  bool visible = true;        // "Visível no jogo": desenha na Game, para a camera escolhida
  bool showInScene = true;    // "Mostrar na Scene": previa (caixa e elementos) sobre a cena do editor
  float safeMargin = 0.f;     // PN-04: margem das bordas da viewport em pixels logicos (0..128)
  bool showAnchors = false;   // PN-10: toggle de debug visual das 9 ancoras (invisivel por padrao)
  bool isConfigCanvas = false; // PN-16: Configuration Canvas automatico de opcoes do jogo
  float bg[4] = {0.f, 0.f, 0.f, 0.f};       // fundo RGBA 0..1 (alfa 0 = transparente)
  float edge[4] = {1.f, 1.f, 1.f, 1.f};    // cor da borda RGBA 0..1
  std::vector<canvas_division::Point> divisions;   // pontos de divisao (cruzes), em fracao do canvas
  std::vector<canvas_division::Line> divisionLines;   // linhas entre pontos de divisao
  canvas_regions::Regions regions;   // regioes cortadas pelas linhas, com numero (ver canvas_regions.hpp)
  int count = 0;
  std::vector<UiElem> items = std::vector<UiElem>(static_cast<std::size_t>(kMaxUi));   // tamanho fixo: o endereco de um elemento nao muda ao criar outro
};

// Canvas que cobre a camera inteira e acompanha a tela: o padrao de um canvas novo e de uma UI migrada.
inline CanvasComp FullCanvas() {
  CanvasComp c;
  c.layout.anchorX = 0.f;
  c.layout.anchorY = 0.f;
  c.layout.width = kDesignRef.w;
  c.layout.height = kDesignRef.h;
  c.layout.resize = tool::canvas::Resize::Scale;
  return c;
}

// Elementos da UI <-> JSON. Um so formato para o Canvas e para a migracao de cenas antigas (bloco "ui").
inline tool::Json itemsJson(const CanvasComp& c) {
  tool::Json arr = tool::Json::array();
  for (int i = 0; i < c.count && i < kMaxUi; ++i) {
    const UiElem& it = c.items[i];
    tool::Json q = tool::Json::object();
    q.set("kind", it.kind); q.set("text", std::string(it.text)); q.set("action", std::string(it.action));
    q.set("id", std::string(it.id)); q.set("region", static_cast<double>(it.region)); q.set("z", static_cast<double>(it.z));
    if (it.parentId[0] != 0) q.set("parentId", std::string(it.parentId));
    q.set("rect", ser::vec(&it.x, 4)); q.set("color", ser::vec(it.color, 4));
    q.set("max", static_cast<double>(it.maxValue)); q.set("font", static_cast<double>(it.fontScale)); q.set("scale", static_cast<double>(it.scale));
    q.set("radius", static_cast<double>(it.radius));
    q.set("name", std::string(it.name)); q.set("image", std::string(it.image));
    q.set("preserveAspect", it.preserveAspect);
    q.set("slotBackImage", std::string(it.slotBackImage)); q.set("slotFrontImage", std::string(it.slotFrontImage));
    tool::Json sh = tool::Json::object();
    sh.set("on", it.shadow); sh.set("x", static_cast<double>(it.shadowX)); sh.set("y", static_cast<double>(it.shadowY));
    sh.set("blur", static_cast<double>(it.shadowBlur)); sh.set("color", ser::vec(it.shadowColor, 4));
    q.set("shadow", sh);
    q.set("wrap", static_cast<double>(it.wrapWidth));
    q.set("alignX", std::string(canvas_text_place::kNamesX[std::clamp(it.alignX, 0, 2)]));
    q.set("alignY", std::string(canvas_text_place::kNamesY[std::clamp(it.alignY, 0, 2)]));
    q.set("padding", static_cast<double>(it.padding));
    if (it.useAnchor9) { q.set("useAnchor9", true); q.set("anchor9", static_cast<double>(std::clamp(it.anchor9, 0, 8))); }
    if (it.animName[0] != 0) q.set("animName", std::string(it.animName));
    q.set("rows", static_cast<double>(it.rows)); q.set("cols", static_cast<double>(it.cols));
    tool::Json ents = tool::Json::array();
    for (int e = 0; e < it.entryCount && e < kMaxUiEntries; ++e) ents.push(std::string(it.entries[e]));
    q.set("entries", ents);
    if (it.skin > 0) q.set("skin", static_cast<double>(it.skin));
    if (it.kind == static_cast<int>(UiKind::Reticle)) q.set("reticle", canvas_hud_json::write(it.reticle));
    arr.push(q);
  }
  return arr;
}
// Pontos de divisao do canvas -> JSON.
inline tool::Json divisionsJson(const CanvasComp& c) {
  tool::Json arr = tool::Json::array();
  for (const canvas_division::Point& p : c.divisions) {
    tool::Json q = tool::Json::object();
    q.set("x", static_cast<double>(p.x)); q.set("y", static_cast<double>(p.y)); q.set("name", p.name);
    arr.push(q);
  }
  return arr;
}
// Linhas entre pontos de divisao -> JSON.
inline tool::Json divisionLinesJson(const CanvasComp& c) {
  tool::Json arr = tool::Json::array();
  for (const canvas_division::Line& l : c.divisionLines) {
    tool::Json q = tool::Json::object();
    q.set("a", static_cast<double>(l.a)); q.set("b", static_cast<double>(l.b)); q.set("dotted", l.dotted);
    arr.push(q);
  }
  return arr;
}
// JSON -> linhas (maximo 128); ignora indices invalidos e linhas de um ponto nele mesmo.
inline void readDivisionLines(const tool::Json& arr, CanvasComp& c) {
  const auto& it = arr.items();
  for (size_t i = 0; i < it.size() && c.divisionLines.size() < 128; ++i) {
    canvas_division::Line l;
    l.a = static_cast<size_t>(std::max(0.0, it[i]["a"].asNumber(0.0)));
    l.b = static_cast<size_t>(std::max(0.0, it[i]["b"].asNumber(0.0)));
    l.dotted = it[i]["dotted"].asBool(false);
    if (l.a < c.divisions.size() && l.b < c.divisions.size() && l.a != l.b) c.divisionLines.push_back(l);
  }
}
// JSON -> pontos de divisao (maximo 64), posicoes presas em [0, 1].
inline void readDivisions(const tool::Json& arr, CanvasComp& c) {
  const auto& it = arr.items();
  for (size_t i = 0; i < it.size() && c.divisions.size() < 64; ++i) {
    canvas_division::Point p;
    p.x = canvas_division::clamp01(static_cast<float>(it[i]["x"].asNumber(0.5)));
    p.y = canvas_division::clamp01(static_cast<float>(it[i]["y"].asNumber(0.5)));
    p.name = it[i]["name"].asString();
    c.divisions.push_back(p);
  }
}
// JSON -> elementos de UI (ate kMaxUi); gera id novo se faltar e limita posicao, tamanho e fonte.
inline void readItems(const tool::Json& arr, CanvasComp& c) {
  for (const auto& q : arr.items()) {
    if (c.count >= kMaxUi || !q.isObject()) break;
    UiElem& it = c.items[c.count++];
    it.kind = std::clamp(static_cast<int>(q["kind"].asNumber(0)), 0, static_cast<int>(UiKind::Count) - 1);
    ser::copyStr(it.text, sizeof it.text, q["text"].asString()); ser::copyStr(it.action, sizeof it.action, q["action"].asString());
    ser::copyStr(it.id, sizeof it.id, q["id"].asString());
    ser::copyStr(it.parentId, sizeof it.parentId, q["parentId"].asString());
    if (ui_ids::parse(it.id) == 0) ser::copyStr(it.id, sizeof it.id, ui_ids::next());   // sem id valido: gera um novo
    else ui_ids::observe(it.id);                                                       // novos ids nao repetem este
    it.z = static_cast<int>(q["z"].asNumber(static_cast<double>(c.count - 1)));
    float r[4] = {it.x, it.y, it.w, it.h}; ser::readVec(q["rect"], r, 4);
    it.x = std::clamp(r[0], -2.f, 3.f); it.y = std::clamp(r[1], -2.f, 3.f); it.w = std::clamp(r[2], 0.f, 4.f); it.h = std::clamp(r[3], 0.f, 4.f);
    ser::readVec(q["color"], it.color, 4); it.maxValue = ser::clampNum(q, "max", 100.f, 0.0001f, 1e9f); it.fontScale = editor::free_values::ClampCanvasFontScale(ser::num(q, "font", 1.f));
    it.scale = editor::ui_element_scale::clampScale(static_cast<float>(q["scale"].asNumber(1.0)));   // cena antiga: 1
    // Arquivo antigo sem o campo: mantem o visual de antes (Panel 4 px, Button 6 px, demais 0).
    const float legacy = it.kind == static_cast<int>(UiKind::Panel) ? 4.f : it.kind == static_cast<int>(UiKind::Button) ? 6.f : 0.f;
    it.radius = ser::clampNum(q, "radius", legacy, 0.f, 1e4f);
    // Campos novos: arquivo antigo sem eles fica sem imagem, sem sombra, sem quebra (mesmo visual de antes).
    ser::copyStr(it.image, sizeof it.image, q["image"].asString());
    it.preserveAspect = ser::flag(q, "preserveAspect", false);   // arquivo antigo: estica como antes
    ser::copyStr(it.slotBackImage, sizeof it.slotBackImage, q["slotBackImage"].asString());
    ser::copyStr(it.slotFrontImage, sizeof it.slotFrontImage, q["slotFrontImage"].asString());
    ser::copyStr(it.name, sizeof it.name, q["name"].asString());   // arquivo antigo sem nome: fica ""
    const tool::Json& sh = q["shadow"];
    it.shadow = ser::flag(sh, "on", false);
    it.shadowX = ser::clampNum(sh, "x", 2.f, -200.f, 200.f); it.shadowY = ser::clampNum(sh, "y", 2.f, -200.f, 200.f);
    it.shadowBlur = ser::clampNum(sh, "blur", 0.f, 0.f, 100.f);
    ser::readVec(sh["color"], it.shadowColor, 4); for (float& ch : it.shadowColor) ch = std::clamp(ch, 0.f, 1.f);
    it.wrapWidth = ser::clampNum(q, "wrap", 0.f, 0.f, 1e5f);
    const int was = textCentered(it.kind) ? 1 : 0;   // cena antiga sem os campos: o texto fica onde estava
    it.alignX = canvas_text_place::indexOf(canvas_text_place::kNamesX, q["alignX"].asString().c_str(), was);
    it.alignY = canvas_text_place::indexOf(canvas_text_place::kNamesY, q["alignY"].asString().c_str(), was);
    it.padding = ser::clampNum(q, "padding", 0.f, 0.f, canvas_text_place::kMaxPadding);
    it.useAnchor9 = ser::flag(q, "useAnchor9", false);
    it.anchor9 = std::clamp(static_cast<int>(ser::num(q, "anchor9", 0.f)), 0, 8);
    ser::copyStr(it.animName, sizeof it.animName, q["animName"].asString());
    it.rows = std::clamp(static_cast<int>(ser::num(q, "rows", 3.f)), 1, 16); it.cols = std::clamp(static_cast<int>(ser::num(q, "cols", 4.f)), 1, 16);
    it.skin = std::clamp(static_cast<int>(ser::num(q, "skin", 0.f)), 0, canvas_hud_json::kSkins);
    if (q.has("reticle")) canvas_hud_json::read(q["reticle"], it.reticle);
    it.entryCount = 0;
    for (const auto& en : q["entries"].items()) {
      if (it.entryCount >= kMaxUiEntries) break;
      ser::copyStr(it.entries[it.entryCount++], kUiEntryLen, en.asString());
    }
  }
}

// Elemento novo no canvas: id unico da sessao e ordem Z acima de todos os outros elementos do canvas.
inline void stampNew(UiElem& e, const CanvasComp& c) {
  std::snprintf(e.id, sizeof e.id, "%s", ui_ids::next().c_str());
  int top = -1;
  for (int i = 0; i < c.count && i < kMaxUi; ++i) {
    if (&c.items[i] != &e) top = std::max(top, c.items[i].z);
  }
  e.z = top + 1;
}

// Canvas -> JSON: bloco "canvas" do objeto.
inline void saveCanvasJson(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* c = w.get<CanvasComp>(e)) {
    Json o = Json::object(); const auto& L = c->layout; const auto& S = c->style;
    o.set("ax", static_cast<double>(L.anchorX)); o.set("ay", static_cast<double>(L.anchorY));
    o.set("ox", static_cast<double>(L.offsetX)); o.set("oy", static_cast<double>(L.offsetY));
    o.set("w", static_cast<double>(L.width)); o.set("h", static_cast<double>(L.height));
    o.set("resize", std::string(L.resize == tool::canvas::Resize::Scale ? "scale" : "follow"));
    o.set("elem_scale", static_cast<double>(L.scale));   // escala do elemento (animacao de crescer e diminuir)
    o.set("radius", static_cast<double>(S.radius)); o.set("border_width", static_cast<double>(S.borderWidth));
    o.set("bg", ser::vec(c->bg, 4)); o.set("bc", ser::vec(c->edge, 4));
    o.set("camera", std::string(c->camera)); o.set("visible", c->visible); o.set("scene", c->showInScene);
    if (c->safeMargin > 0.f) o.set("safe_margin", static_cast<double>(c->safeMargin));
    if (c->isConfigCanvas) o.set("is_config_canvas", true);
    o.set("items", itemsJson(*c));
    o.set("divisions", divisionsJson(*c));
    o.set("lines", divisionLinesJson(*c));
    {
      tool::Json rg = tool::Json::object();
      rg.set("next", static_cast<double>(c->regions.next));
      tool::Json cells = tool::Json::array();
      for (std::uint16_t v : c->regions.cell) cells.push(static_cast<double>(v));
      rg.set("cells", cells);
      o.set("regions", rg);
    }
    j.set("canvas", o);
  }
}

// JSON -> Canvas: le o bloco "canvas" e, em cena antiga, o bloco "ui" (vira um canvas que cobre a camera).
inline void loadCanvasJson(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("ui") && !j.has("canvas")) {   // cena antiga: a UI do jogo vira um canvas que cobre a camera inteira
    CanvasComp c = FullCanvas(); const auto& o = j["ui"];
    ser::copyStr(c.camera, sizeof c.camera, o["camera"].asString()); c.visible = ser::flag(o, "visible", true);
    readItems(o["items"], c);
    w.add<CanvasComp>(e, c);
  }
  if (j.has("canvas")) {
    CanvasComp c; const auto& o = j["canvas"];
    c.layout.anchorX = ser::clampNum(o, "ax", 0.5f, -2.f, 3.f); c.layout.anchorY = ser::clampNum(o, "ay", 0.5f, -2.f, 3.f);
    c.layout.offsetX = ser::clampNum(o, "ox", 0.f, -1e5f, 1e5f); c.layout.offsetY = ser::clampNum(o, "oy", 0.f, -1e5f, 1e5f);
    c.layout.width = ser::clampNum(o, "w", 320.f, 1.f, 1e5f); c.layout.height = ser::clampNum(o, "h", 240.f, 1.f, 1e5f);
    c.layout.resize = o["resize"].asString() == "scale" ? tool::canvas::Resize::Scale : tool::canvas::Resize::Follow;
    c.layout.scale = ser::clampNum(o, "elem_scale", 1.f, 0.01f, 100.f);   // cenas antigas sem o campo ficam em 1
    c.style.radius = ser::clampNum(o, "radius", 0.f, 0.f, 1e4f); c.style.borderWidth = ser::clampNum(o, "border_width", 0.f, 0.f, 1000.f);
    ser::readVec(o["bg"], c.bg, 4); ser::readVec(o["bc"], c.edge, 4);
    ser::copyStr(c.camera, sizeof c.camera, o["camera"].asString()); c.visible = ser::flag(o, "visible", true);
    c.showInScene = ser::flag(o, "scene", true);
    c.safeMargin = ser::clampNum(o, "safe_margin", 0.f, 0.f, 128.f);
    c.isConfigCanvas = ser::flag(o, "is_config_canvas", false);
    readItems(o["items"], c);
    readDivisions(o["divisions"], c);
    readDivisionLines(o["lines"], c);
    {
      const auto& cells = o["regions"]["cells"].items();
      if (cells.size() == c.regions.cell.size()) {
        for (std::size_t i = 0; i < cells.size(); ++i) c.regions.cell[i] = static_cast<std::uint16_t>(std::max(0.0, cells[i].asNumber(0.0)));
        c.regions.next = std::max(1, static_cast<int>(o["regions"]["next"].asNumber(1.0)));
      }
    }
    w.add<CanvasComp>(e, c);
  }
}

} // namespace editor
