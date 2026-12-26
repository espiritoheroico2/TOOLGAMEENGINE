// Layout do Sprite Editor (plano 001 do Painter): desenha o painel de verdade num SDL_Surface, sem janela, e
// confere as formas e as caixas clicaveis. Contraste no mouse em cima, barra de cima, lista da direita, faixa de
// pincel e textos traduzidos.
#include "test_summary.hpp"
#include "sprite_editor_panel.hpp"
#include "theme.hpp"

#include "SpriteUi/Core/ColorContrast.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

namespace {

namespace P = editor::sprite_editor_panel;
namespace ss = editor::sprite_slicing;
namespace sa = editor::sprite_anim;
namespace pl = editor::palette;
namespace ev = editor::view;

int gFailures = 0;
void Check(bool ok, const std::string& what) {
  if (!ok) { ++gFailures; std::printf("FALHOU: %s\n", what.c_str()); }
}

// Folha 8x4 com duas animacoes; `slices` muda a quantidade de recortes.
struct Fixture {
  editor::sui::TextAtlasSet atlas;
  SDL_Surface* surface = nullptr;
  SDL_Renderer* renderer = nullptr;
  editor::sui::SpriteUiSdlRenderer sdl;
  ss::SpriteSheetDoc doc;
  std::vector<editor::sprite_paint::Layer> layers;
  std::vector<ss::SliceWarning> warnings;

  explicit Fixture(int cols = 8, int rows = 4) {
    Check(atlas.load(EDITOR_FONT_PATH, 1.f), "fonte do editor carregada");
    surface = SDL_CreateSurface(1920, 1080, SDL_PIXELFORMAT_RGBA32);
    renderer = SDL_CreateSoftwareRenderer(surface);
    sdl.setTextSet(&atlas);
    doc.texW = cols * 32;
    doc.texH = rows * 32;
    doc.setFromRects(ss::sliceByGridCount(doc.texW, doc.texH, cols, rows), "sprite");
    sa::Clip idle; idle.name = "idle"; for (int i = 0; i < 4; ++i) sa::addFrame(idle, i);
    sa::Clip walk; walk.name = "walk"; for (int i = 8; i < 16; ++i) sa::addFrame(walk, i);
    doc.clips = {idle, walk};
    warnings.push_back({ss::SliceWarning::Kind::Overlap, 1, 2});
    warnings.push_back({ss::SliceWarning::Kind::Empty, 3, -1});
  }
  ~Fixture() {
    sdl.destroy();
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
  }

  P::Values values() const {
    P::Values v;
    v.shown = v.hasSprite = true;
    v.texW = static_cast<float>(doc.texW);
    v.texH = static_cast<float>(doc.texH);
    v.cols = 8;
    v.rows = 4;
    v.sheet = &doc;
    v.clips = &doc.clips;
    v.clip = 1;
    v.clipFrame = 1;
    v.previewFrame = 0;
    v.layers = &layers;
    v.warnings = &warnings;
    v.canUndo = v.canRedo = true;
    return v;
  }
};

// Um quadro como o host faz: prepara (tela w x h) e desenha.
void Frame(Fixture& f, P::SpriteEditorPanel& panel, const P::Values& v, float w = 1280.f, float h = 720.f) {
  panel.prepare(w, h);
  P::Requests req;
  panel.draw(f.renderer, v, req);
}

void Move(P::SpriteEditorPanel& panel, float x, float y) {
  SDL_Event e{};
  e.type = SDL_EVENT_MOUSE_MOTION;
  e.motion.x = x;
  e.motion.y = y;
  panel.handleEvent(e);
}

void Click(P::SpriteEditorPanel& panel, float x, float y) {
  Move(panel, x, y);
  SDL_Event e{};
  e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  e.button.button = SDL_BUTTON_LEFT;
  e.button.x = x;
  e.button.y = y;
  panel.handleEvent(e);
  e.type = SDL_EVENT_MOUSE_BUTTON_UP;
  panel.handleEvent(e);
}

std::optional<editor::sui::Box> BoxOf(const P::SpriteEditorPanel& panel, P::Action a, float minX = 0.f) {
  for (const auto& [action, box] : panel.buttonBoxes())
    if (action == a && box.x >= minX) return box;
  return std::nullopt;
}

// Os 4 presets e os 6 temas de theme.hpp, aplicados como paleta em uso.
constexpr int kPalettes = 10;
void UsePalette(int i) {
  if (i < static_cast<int>(pl::kPresets.size())) { pl::activeIndex() = i; return; }
  const auto themes = editor::builtinThemes();
  const auto& t = themes[static_cast<std::size_t>(i) - pl::kPresets.size()];
  const editor::Rgba b[5] = {t.base.bg, t.base.surface, t.base.text, t.base.accent, t.base.border};
  for (int k = 0; k < 5; ++k) pl::custom().base[k] = {b[k].x, b[k].y, b[k].z};
  pl::deriveTokens(pl::custom());
  pl::activeIndex() = pl::kCustomIndex;
}

ToolEngine::SpriteUi::Vec4 Unpack(ev::Color c) {
  return {static_cast<float>(c & 255) / 255.f, static_cast<float>((c >> 8) & 255) / 255.f,
          static_cast<float>((c >> 16) & 255) / 255.f, static_cast<float>(c >> 24) / 255.f};
}

// Fundo (retangulo do tamanho do botao) e, se houver, a cor do texto dentro dele.
std::pair<ev::Color, std::optional<ev::Color>> Paint(const P::SpriteEditorPanel& panel, const editor::sui::Box& b) {
  ev::Color bg = 0;
  std::optional<ev::Color> ink;
  for (const ev::Shape& s : panel.shapes().shapes()) {
    if (s.kind == ev::ShapeKind::RoundRect && s.a.x == b.x && s.a.y == b.y && s.b.x == b.x + b.w) bg = s.color;
    if (s.kind == ev::ShapeKind::Text && s.a.x > b.x && s.a.x < b.x + b.w && s.a.y >= b.y && s.a.y < b.y + b.h) ink = s.color;
  }
  return {bg, ink};
}

void sprite_hover_text_contrast() {
  Fixture f;
  Check(editor::builtinThemes().size() + pl::kPresets.size() == kPalettes, "sprite_hover_text_contrast: 10 paletas");
  for (int i = 0; i < kPalettes; ++i) {
    UsePalette(i);
    P::SpriteEditorPanel panel(f.atlas, f.sdl);
    const P::Values v = f.values();
    Move(panel, -100.f, -100.f);
    Frame(f, panel, v);
    const std::string n = "sprite_hover_text_contrast, paleta " + std::to_string(i) + ": ";
    const float rightX = panel.layout().right.x;
    const auto text = BoxOf(panel, P::Action::ImportImage, rightX);
    const auto icon = BoxOf(panel, P::Action::SelectAllSlices);
    Check(text && icon, n + "botoes encontrados");
    if (!text || !icon) continue;
    const ev::Color rest = Paint(panel, *text).first;
    Move(panel, text->x + 3.f, text->y + 3.f);
    Frame(f, panel, v);
    const auto [bg, ink] = Paint(panel, *text);
    Check(bg != rest, n + "o mouse em cima muda o fundo");
    Check(ink && ToolEngine::SpriteUi::ContrastRatio(Unpack(*ink), Unpack(bg)) >= 4.5f, n + "texto do botao >= 4,5:1");
    Move(panel, icon->x + 3.f, icon->y + 3.f);
    Frame(f, panel, v);
    const ev::Color leftBg = Paint(panel, *icon).first;
    const auto colors = editor::theme_colors::From(pl::active());
    const ToolEngine::SpriteUi::Vec4 textColor{colors.text.r, colors.text.g, colors.text.b, 1.f};
    Check(ToolEngine::SpriteUi::ContrastRatio(textColor, Unpack(leftBg)) >= 4.5f, n + "icone da barra esquerda >= 4,5:1");
  }
  pl::activeIndex() = 0;
}

// Aba da direita: clica no titulo dela.
void PickTab(P::SpriteEditorPanel& panel, int tab) {
  const auto r = panel.layout().right;
  Click(panel, r.x + 4.f + static_cast<float>(tab) * ((r.w - 8.f) / 6.f) + 3.f, r.y + 8.f);
}

// Assinatura das formas do painel direito (lugar, tamanho e texto; as cores ficam de fora para o tema poder mudar).
unsigned long long RightSignature(const P::SpriteEditorPanel& panel) {
  unsigned long long h = 1469598103934665603ull;
  auto mix = [&h](long long v) { h ^= static_cast<unsigned long long>(v); h *= 1099511628211ull; };
  auto q = [&mix](float v) { mix(std::llround(v * 10.f)); };
  const auto r = panel.layout().right;
  for (const ev::Shape& s : panel.shapes().shapes()) {
    if (s.a.x < r.x || s.a.y < r.y || s.a.y >= r.y + r.h) continue;
    mix(static_cast<int>(s.kind));
    q(s.a.x); q(s.a.y); q(s.b.x); q(s.b.y); q(s.r); q(s.radius); q(s.thickness);
    for (const char c : s.text) mix(c);
  }
  return h;
}

// As seis abas desenham exatamente o que desenhavam quando moravam numa funcao so (valores gravados antes de mover).
// Se uma aba mudar de proposito, grave o numero novo e diga o motivo aqui.
void sprite_right_tabs_draw_the_same() {
  Fixture f(2, 2);
  f.doc.slices[0].pivots = {{"hand", 0.25f, 0.5f, false}, {"feet", 0.5f, 1.f, true}};
  f.layers.resize(2);
  f.layers[1].name = "ink";
  P::SpriteEditorPanel panel(f.atlas, f.sdl);
  P::Values v = f.values();
  v.activePivot = 0;
  Frame(f, panel, v, 1920.f, 1080.f);
  const auto header = panel.layout().bottomHeader;   // faixa aberta, como quando os valores foram gravados
  Click(panel, header.x + header.w * 0.5f, header.y + header.h * 0.5f);
  Frame(f, panel, v, 1920.f, 1080.f);
  static constexpr unsigned long long kGold[6] = {
      8201535685775882670ull, 615339898789874749ull, 3151748803418132175ull,
      17885894859582713408ull, 3339856463474763438ull, 5885057213104749682ull};
  for (int tab = 0; tab < 6; ++tab) {
    PickTab(panel, tab);
    Move(panel, -100.f, -100.f);
    Frame(f, panel, v, 1920.f, 1080.f);
    Frame(f, panel, v, 1920.f, 1080.f);
    const unsigned long long sig = RightSignature(panel);
    std::printf("aba %d: %lluull\n", tab, sig);
    Check(sig == kGold[tab], "sprite_right_tabs_draw_the_same, aba " + std::to_string(tab));
  }
}

void Wheel(P::SpriteEditorPanel& panel, float lines) {
  const auto r = panel.layout().right;
  Move(panel, r.x + r.w * 0.5f, r.y + r.h * 0.5f);
  SDL_Event e{};
  e.type = SDL_EVENT_MOUSE_WHEEL;
  e.wheel.y = -lines;
  panel.handleEvent(e);
  Move(panel, -100.f, -100.f);
}

// Nenhuma linha da lista da direita passa do topo (abas) nem do pe (cabecalho de baixo) da vista, em nenhuma aba
// e em qualquer rolagem; o que se clica tambem fica dentro.
void sprite_right_list_stays_inside_panel() {
  Fixture f;
  f.doc.slices[0].pivots.assign(12, {"p", 0.5f, 0.5f, false});
  f.layers.resize(12);
  for (int i = 0; i < 16; ++i) f.doc.clips.push_back(f.doc.clips[0]);
  for (int i = 0; i < 20; ++i) f.warnings.push_back({ss::SliceWarning::Kind::Empty, i, -1});
  P::SpriteEditorPanel panel(f.atlas, f.sdl);
  P::Values v = f.values();
  for (const float h : {600.f, 720.f}) {
    const float w = h > 700.f ? 1280.f : 800.f;
    for (int tab = 0; tab < 6; ++tab) {
      Frame(f, panel, v, w, h);
      PickTab(panel, tab);
      for (int step = 0; step < 24; ++step) {
        Frame(f, panel, v, w, h);
        const auto r = panel.layout().right;
        const float top = r.y + 32.f, bottom = r.y + r.h - 6.f;
        bool inside = true;
        for (const ev::Shape& s : panel.shapes().shapes()) {
          if (s.kind != ev::ShapeKind::RoundRect && s.kind != ev::ShapeKind::Text) continue;
          if (s.a.x < r.x || s.a.y < r.y || s.a.y >= r.y + r.h) continue;
          if (s.a.y == r.y + 4.f || s.a.y == r.y + 4.f + (22.f - P::kSmallFont) * 0.5f) continue;   // faixa das abas
          const float end = s.kind == ev::ShapeKind::Text ? s.a.y + s.size : s.b.y;
          if (s.a.y < top - 0.01f || end > bottom + 0.01f) inside = false;
        }
        for (const auto& [a, b] : panel.buttonBoxes())
          if (b.x >= r.x && b.y >= r.y && b.y < r.y + r.h && (b.y < top || b.y + b.h > bottom + 0.01f)) inside = false;
        Check(inside, "sprite_right_list_stays_inside_panel, aba " + std::to_string(tab) + " passo " + std::to_string(step) + " altura " + std::to_string(static_cast<int>(h)));
        if (!inside) break;
        Wheel(panel, 0.5f);
      }
    }
  }
}

bool BottomOpen(Fixture& f, P::SpriteEditorPanel& panel, const P::Values& v) {
  Frame(f, panel, v);
  return panel.layout().bottomOpen;
}

void ClickHeader(P::SpriteEditorPanel& panel) {
  const auto h = panel.layout().bottomHeader;
  Click(panel, h.x + h.w * 0.5f, h.y + h.h * 0.5f);
}

void sprite_bottom_closed_outside_paint() {
  Fixture f;
  P::SpriteEditorPanel panel(f.atlas, f.sdl);
  Check(!BottomOpen(f, panel, f.values()), "sprite_bottom_closed_outside_paint: nasce recolhida");
  const float h = panel.prepare(1280.f, 720.f).h;
  Check(std::fabs(h - 300.f) < 0.5f, "sprite_bottom_closed_outside_paint: folha com 300 px em 1280x720, veio " + std::to_string(h));
}

void sprite_bottom_opens_on_paint() {
  Fixture f;
  P::SpriteEditorPanel panel(f.atlas, f.sdl);
  P::Values v = f.values();
  Frame(f, panel, v);
  v.paintMode = true;
  Check(BottomOpen(f, panel, v), "sprite_bottom_opens_on_paint: abre no mesmo quadro");
  v.paintMode = false;
  Check(!BottomOpen(f, panel, v), "sprite_bottom_opens_on_paint: recolhe ao sair da pintura");
}

void sprite_bottom_tool_switch_keeps_state() {
  Fixture f;
  P::SpriteEditorPanel panel(f.atlas, f.sdl);
  P::Values v = f.values();
  v.paintMode = true;
  Check(BottomOpen(f, panel, v), "sprite_bottom_tool_switch_keeps_state: aberta ao pintar");
  ClickHeader(panel);
  Check(!BottomOpen(f, panel, v), "sprite_bottom_tool_switch_keeps_state: fechada pelo cabecalho");
  v.paintTool = 3;
  Check(!BottomOpen(f, panel, v), "sprite_bottom_tool_switch_keeps_state: trocar de ferramenta nao reabre");
  v.shown = false;   // fechar e reabrir a janela nao conta como entrar na pintura
  Frame(f, panel, v);
  v.shown = true;
  Check(!BottomOpen(f, panel, v), "sprite_bottom_tool_switch_keeps_state: reabrir a janela nao reabre a faixa");
}

void sprite_bottom_header_click_holds_until_mode_changes() {
  Fixture f;
  P::SpriteEditorPanel panel(f.atlas, f.sdl);
  P::Values v = f.values();
  Frame(f, panel, v);
  ClickHeader(panel);
  Check(BottomOpen(f, panel, v) && BottomOpen(f, panel, v), "sprite_bottom_header_click_holds: aberta fora da pintura e fica");
  v.paintMode = true;
  Check(BottomOpen(f, panel, v), "sprite_bottom_header_click_holds: continua aberta ao pintar");
  ClickHeader(panel);
  Check(!BottomOpen(f, panel, v) && !BottomOpen(f, panel, v), "sprite_bottom_header_click_holds: fechada pintando e fica");
  v.paintMode = false;
  Check(!BottomOpen(f, panel, v), "sprite_bottom_header_click_holds: sair da pintura mantem recolhida");
  v.paintMode = true;
  Check(BottomOpen(f, panel, v), "sprite_bottom_header_click_holds: nova entrada abre");
}

constexpr const char* kLangs[3] = {"en", "pt-BR", "es"};
constexpr float kScreens[3][2] = {{800.f, 600.f}, {1280.f, 720.f}, {1920.f, 1080.f}};   // janelas de 520, 832 e 1248 px

void UseLang(const char* code) {
  editor::I18n::get().scan(EDITOR_LANG_DIR);
  Check(editor::I18n::get().select(code), std::string("idioma carregado: ") + code);
}

struct Span { float x0, x1; };

bool Cross(const editor::sui::Box& a, const editor::sui::Box& b) {
  return a.x < b.x + b.w - 0.01f && b.x < a.x + a.w - 0.01f && a.y < b.y + b.h - 0.01f && b.y < a.y + a.h - 0.01f;
}

// Barra de cima: nenhum botao sobre outro, todos dentro dela, e nenhum texto atravessando a borda de um botao.
void sprite_topbar_never_overlaps() {
  Fixture f;
  const ev::ShapePainter painter{f.atlas};
  for (const char* lang : kLangs) {
    UseLang(lang);
    for (const auto& screen : kScreens) {
      P::SpriteEditorPanel panel(f.atlas, f.sdl);
      const P::Values v = f.values();
      Frame(f, panel, v, screen[0], screen[1]);
      const auto top = panel.layout().top;
      const std::string n = std::string("sprite_topbar_never_overlaps, ") + lang + " " + std::to_string(static_cast<int>(top.w)) + ": ";
      std::vector<editor::sui::Box> boxes;
      for (const auto& [a, b] : panel.buttonBoxes())
        if (b.w > 0.f && b.y < top.y + top.h && b.y >= top.y) boxes.push_back(b);
      bool apart = true, inside = true, texts = true;
      for (std::size_t i = 0; i < boxes.size(); ++i) {
        if (boxes[i].x < top.x || boxes[i].x + boxes[i].w > top.x + top.w + 0.01f) inside = false;
        for (std::size_t j = i + 1; j < boxes.size(); ++j)
          if (Cross(boxes[i], boxes[j])) apart = false;
      }
      for (const ev::Shape& s : panel.shapes().shapes()) {
        if (s.kind != ev::ShapeKind::Text || s.a.y < top.y || s.a.y >= top.y + top.h) continue;
        const float w = painter.measure(s.text, s.size);
        const float x = s.centered ? s.a.x - w * 0.5f : s.a.x;
        if (x + w > top.x + top.w) texts = false;
        for (const auto& b : boxes) {
          const bool within = x >= b.x - 0.5f && x + w <= b.x + b.w + 0.5f;
          if (!within && x < b.x + b.w - 0.5f && b.x < x + w - 0.5f) texts = false;
        }
      }
      Check(apart, n + "botoes sem sobreposicao");
      Check(inside, n + "botoes dentro da barra");
      Check(texts, n + "texto nao atravessa botao");
    }
  }
  UseLang("en");
}

// Ajustar a vista, o zoom e as ferramentas de arquivo continuam na barra em qualquer largura e idioma.
void sprite_topbar_keeps_fit() {
  Fixture f;
  for (const char* lang : kLangs) {
    UseLang(lang);
    for (const auto& screen : kScreens) {
      P::SpriteEditorPanel panel(f.atlas, f.sdl);
      const P::Values v = f.values();
      Frame(f, panel, v, screen[0], screen[1]);
      const std::string n = std::string("sprite_topbar_keeps_fit, ") + lang + " " + std::to_string(static_cast<int>(screen[0])) + ": ";
      for (const P::Action a : {P::Action::FitView, P::Action::ToggleDivs, P::Action::ToggleSheetBg, P::Action::ImportImage,
                                P::Action::PaintSave, P::Action::ExportJson, P::Action::Undo, P::Action::Redo,
                                P::Action::ToggleSnapPixel})
        Check(BoxOf(panel, a).has_value(), n + "botao " + std::to_string(static_cast<int>(a)));
      int zoom = 0;
      for (const auto& [a, b] : panel.buttonBoxes()) zoom += (a == P::Action::None && b.w > 0.f) ? 1 : 0;
      Check(zoom == 2, n + "- e +");
    }
  }
  UseLang("en");
}

// Todas as frases fixas da janela (e as que o painel junta com numeros).
constexpr const char* kKeys[] = {
    "Import image", "Save image", "Save sprite", "Snap", "Select", "Select All", "Crop", "Pencil", "Eraser", "Fill",
    "Eyedropper", "Rectangle", "Slice", "Col", "Lay", "Anim", "Warn", "Use asset", "New W", "New H", "New image", "Cols",
    "Apply", "Resize 0.5x", "Resize 2x", "Slices", "Pivot 9-Pos", "Mode: Pixels", "Mode: 0..1", "Copy Pivot to All",
    "Named points", "+Add", "Main", "Del", "Only the main pivot (Add creates points)", "Circle", "+New", "Merge",
    "No clips. +New, then pick slices in the strip.", "Play: Once", "Play: Ping-pong", "Play: Loop", "slice",
    "Pick a frame in the strip", "Time", "auto", "No warnings", "warning(s)", "Overlap", "Empty slice",
    "Brush & Color (RGBA)", "Brush & Color (click to expand)", "Round", "Sz", "Tol", "Solid", "Onion", "+Frame", "Dup",
    "No clip: Anim tab > +New", "Enter = ok, Esc = cancel", "warn", "Light bg", "Dark bg", "Undo", "Redo", "Alpha",
    "Duplicate", "Pivot", "Brush", "Line", "Import...", "Rows", "Rename", "All", "Name", "Off", "Box", "Offset X",
    "Offset Y", "Flat", "Opacity", "Speed", "Frame", "Square", "Edge", "Play", "Pause", "Divs", "Fit"};

// O texto saiu em ingles: e a chave (ou a chave seguida de ":") e o idioma tem outra palavra para ela.
bool LeftInEnglish(const std::string& text) {
  for (const char* key : kKeys) {
    const std::string k = key;
    if (text != k && text.rfind(k + ":", 0) != 0) continue;
    const std::string* t = editor::I18n::get().find(k);
    if (t && *t != k) return true;
  }
  return false;
}

// Um quadro: nada em ingles, rotulo cabe no botao, texto de linha nao entra num botao, caixas dentro da janela.
void CheckLabels(const P::SpriteEditorPanel& panel, const ev::ShapePainter& painter, const std::string& n) {
  const auto& z = panel.layout();
  const auto boxes = panel.buttonBoxes();
  std::string english, cut, over;
  for (const ev::Shape& s : panel.shapes().shapes()) {
    if (s.kind != ev::ShapeKind::Text) continue;
    if (LeftInEnglish(s.text)) english = s.text;
    float w = painter.measure(s.text, s.size);
    if (s.r > 0.f) w = std::min(w, s.r);
    for (const auto& [a, b] : boxes) {
      if (b.w <= 0.f || s.a.y < b.y - 0.01f || s.a.y >= b.y + b.h) continue;
      const bool own = s.centered && std::fabs(s.a.x - (b.x + b.w * 0.5f)) < 0.01f;
      if (own) { if (painter.measure(s.text, s.size) > b.w - 4.f) cut = s.text; }
      else if (!s.centered && s.a.x < b.x && s.a.x + w > b.x + 0.5f && s.a.y >= z.top.y + z.top.h) over = s.text;
    }
    if (s.centered && s.a.y == z.right.y + 4.f + (22.f - P::kSmallFont) * 0.5f && w > (z.right.w - 8.f) / 6.f - 2.f) cut = s.text;
  }
  Check(english.empty(), n + "ficou em ingles: " + english);
  Check(cut.empty(), n + "nao cabe: " + cut);
  Check(over.empty(), n + "texto entra no botao: " + over);
  const float right = z.content.x + z.content.w + 0.01f;
  bool inside = true;
  for (const auto& [a, b] : boxes)
    if (b.w > 0.f && (b.x < z.content.x - 0.01f || b.x + b.w > right)) inside = false;
  Check(inside, n + "botoes dentro da janela");
}

void sprite_labels_are_translated() {
  Fixture f;
  const ev::ShapePainter painter{f.atlas};
  for (const char* lang : {"pt-BR", "es"}) {
    UseLang(lang);
    for (const char* key : kKeys)
      Check(editor::I18n::get().find(key) != nullptr, std::string("sprite_labels_are_translated, ") + lang + " sem chave: " + key);
    for (const auto& screen : kScreens) {
      for (int tab = 0; tab < 6; ++tab) {
        P::SpriteEditorPanel panel(f.atlas, f.sdl);
        P::Values v = f.values();
        v.paintMode = true;
        v.brushSize = 64;
        v.fillTolerance = 255;
        v.brushRound = tab % 2 != 0;
        v.shapeFill = v.previewPlaying = tab % 2 != 0;
        Frame(f, panel, v, screen[0], screen[1]);
        PickTab(panel, tab);
        Frame(f, panel, v, screen[0], screen[1]);
        CheckLabels(panel, painter, std::string("sprite_labels_are_translated, ") + lang + " " +
                                        std::to_string(static_cast<int>(screen[0])) + " aba " + std::to_string(tab) + ": ");
      }
    }
  }
  UseLang("en");
}

}  // namespace

int main() {
  pl::fade().enabled = false;
  sprite_hover_text_contrast();
  sprite_right_tabs_draw_the_same();
  sprite_right_list_stays_inside_panel();
  sprite_bottom_closed_outside_paint();
  sprite_bottom_opens_on_paint();
  sprite_bottom_tool_switch_keeps_state();
  sprite_bottom_header_click_holds_until_mode_changes();
  sprite_topbar_never_overlaps();
  sprite_topbar_keeps_fit();
  sprite_labels_are_translated();
  return editor::tests::finish(gFailures);
}
