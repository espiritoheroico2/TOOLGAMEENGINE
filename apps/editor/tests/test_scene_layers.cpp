// Camadas da cena (scene_layers.hpp) e o filtro da Hierarchy por aba. Sem janela e sem Editor. ctest: Editor.SceneLayers.
#include "hierarchy_model.hpp"
#include "hierarchy_panel.hpp"
#include "layer_spotlight.hpp"
#include "scene_layers.hpp"
#include "view_shapes.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace {

namespace sl = editor::scene_layers;
namespace hm = editor::hierarchy_model;
using editor::SceneLayerComp;
using editor::SceneLayers;
using tool::Json;

int failed = 0;

void Check(bool ok, const char* expr, int line) {
  if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr); }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)

std::string saved(tool::World& w, tool::Entity e) {
  Json j = Json::object();
  j.set("name", "x");
  sl::save(w, e, j);
  return j.dump();
}

bool warned(const char* code, std::size_t from) {
  const auto h = tool::debug().history();
  for (std::size_t i = from; i < h.size(); ++i) if (h[i].code == code) return true;
  return false;
}

void scene_layers_round_trip() {
  tool::Scene a, b;
  tool::World& w = a.world();
  const tool::Entity holder = w.create(), obj = w.create();
  std::string err;
  const auto env = sl::create(w, holder, "Environment", err);
  const auto hud = sl::create(w, holder, "Hud", err);
  CHECK(env != 0 && hud != 0 && env != hud);
  CHECK(sl::assign(w, obj, hud, err));
  Json jh = Json::object(), jo = Json::object();
  sl::save(w, holder, jh);
  sl::save(w, obj, jo);
  tool::World& v = b.world();
  const tool::Entity h2 = v.create(), o2 = v.create();
  sl::load(v, h2, *Json::parse(jh.dump()));
  sl::load(v, o2, *Json::parse(jo.dump()));
  sl::sanitize(v);
  CHECK(sl::find(v, env) && sl::find(v, env)->name == "Environment");
  CHECK(sl::layerOf(v, o2) == hud);
  CHECK(saved(v, h2) == saved(w, holder) && saved(v, o2) == saved(w, obj));
  // O id nao se repete: apagar a ultima e criar outra nao reaproveita o numero.
  CHECK(sl::remove(v, hud, err));
  CHECK(sl::create(v, h2, "Efx", err) > hud);
}

void old_scene_has_no_layers() {
  tool::Scene s;
  tool::World& w = s.world();
  const tool::Entity e = w.create();
  CHECK(saved(w, e) == "{\"name\":\"x\"}");
  sl::load(w, e, *Json::parse("{\"name\":\"x\"}"));
  CHECK(!w.has<SceneLayers>(e) && !w.has<SceneLayerComp>(e));
  // Criar e apagar a unica camada volta a gravar como antes.
  std::string err;
  const auto id = sl::create(w, e, "A", err);
  CHECK(sl::assign(w, e, id, err) && sl::remove(w, id, err));
  CHECK(saved(w, e) == "{\"name\":\"x\"}");
  // Id desconhecido no arquivo vira Default, com aviso, sem recusar a cena.
  const std::size_t h0 = tool::debug().history().size();
  sl::load(w, e, *Json::parse("{\"sceneLayer\":9}"));
  sl::sanitize(w);
  CHECK(sl::layerOf(w, e) == 0 && !w.has<SceneLayerComp>(e) && warned("TOOL-W172", h0));
}

void delete_layer_returns_objects_to_default() {
  tool::Scene s;
  tool::World& w = s.world();
  const tool::Entity holder = w.create(), a = w.create(), b = w.create();
  std::string err;
  const auto x = sl::create(w, holder, "X", err), y = sl::create(w, holder, "Y", err);
  CHECK(sl::assign(w, a, x, err) && sl::assign(w, b, y, err));
  sl::setActive(w, x);
  CHECK(sl::remove(w, x, err));
  CHECK(sl::layerOf(w, a) == 0 && !w.has<SceneLayerComp>(a) && sl::layerOf(w, b) == y && !sl::find(w, x));
  const tool::Entity born = w.create();
  sl::born(w, born);
  CHECK(sl::layerOf(w, born) == 0);   // a aba apagada nao recebe objeto novo
  sl::setActive(w, y);
  sl::born(w, born);
  CHECK(sl::layerOf(w, born) == y);
}

void set_scene_layer_refuses_bad_input() {
  tool::Scene s;
  tool::World& w = s.world();
  const tool::Entity holder = w.create(), obj = w.create();
  std::string err;
  const std::size_t h0 = tool::debug().history().size();
  CHECK(sl::create(w, holder, "", err) == 0 && sl::create(w, holder, "   ", err) == 0);
  CHECK(sl::create(w, holder, std::string(33, 'a'), err) == 0);
  CHECK(sl::create(w, holder, "Default", err) == 0 && sl::create(w, holder, "all", err) == 0);
  const auto hud = sl::create(w, holder, "Hud", err);
  CHECK(hud != 0 && sl::create(w, holder, "hud", err) == 0 && !err.empty());
  CHECK(!sl::assign(w, obj, 99, err) && !sl::rename(w, 99, "Z", err) && !sl::remove(w, 99, err) && !sl::remove(w, 0, err));
  CHECK(!sl::rename(w, hud, "", err) && sl::rename(w, hud, "HUD", err));   // trocar so a caixa do proprio nome vale
  std::string accents;
  for (int i = 0; i < 32; ++i) accents += "\xC3\xA7";   // 32 letras, 64 bytes
  CHECK(sl::create(w, holder, accents, err) != 0);
  for (int i = 2; i < 64; ++i) CHECK(sl::create(w, holder, "L" + std::to_string(i), err) != 0);
  CHECK(sl::create(w, holder, "sixty-five", err) == 0);
  CHECK(warned("TOOL-E015", h0));
  std::uint32_t id = 7;
  CHECK(sl::resolve(w, "default", id) && id == 0 && sl::resolve(w, "HUD", id) && id == hud);
  CHECK(sl::resolve(w, std::to_string(hud), id) && id == hud && !sl::resolve(w, "nope", id));
}

hm::Item row(hm::Id id, hm::Id parent, const char* label, std::uint32_t layer) {
  hm::Item it;
  it.id = id;
  it.parent = parent;
  it.label = label;
  it.layer = layer;
  return it;
}

std::vector<std::string> names(const hm::HierarchyModel& m) {
  std::vector<std::string> out;
  for (std::size_t r = 0; r < m.RowCount(); ++r) out.push_back(m.Find(m.IdOfRow(r))->label);
  return out;
}

void layer_filter_keeps_parent_as_path() {
  hm::HierarchyModel m;
  m.Sync({row(1, 0, "Player", 1), row(2, 1, "Hat", 2), row(3, 0, "Tree", 0), row(4, 1, "Gun", 1)});
  editor::hierarchy_filter::Filter f;
  f.layer = 2;
  CHECK(m.SetFilter(f));
  CHECK((names(m) == std::vector<std::string>{"Player", "Hat"}));
  CHECK(m.OnlyPath(*m.Find(1)) && !m.OnlyPath(*m.Find(2)));
  CHECK(m.Filtering() && !m.Searching());
  // Aba nao e busca: a arvore continua podendo recolher.
  (void)m.Toggle(1);
  CHECK((names(m) == std::vector<std::string>{"Player"}));
  f.layer = 0;   // Default e uma aba como as outras
  CHECK(m.SetFilter(f) && (names(m) == std::vector<std::string>{"Tree"}));
  f.layer = editor::hierarchy_filter::kAllLayers;
  CHECK(m.SetFilter(f) && !m.Filtering() && m.RowCount() == 2);   // Player continua recolhido
}

void layer_and_search_together() {
  hm::HierarchyModel m;
  m.Sync({row(1, 0, "Coin A", 1), row(2, 0, "Coin B", 2), row(3, 0, "Rock", 2)});
  auto f = editor::hierarchy_filter::Parse("coin");
  f.layer = 2;
  CHECK(m.SetFilter(f) && (names(m) == std::vector<std::string>{"Coin B"}) && m.Searching());
}

// Glifos de uma linha de 60x14 centrada na aba: depois de deitados, todos ficam dentro dos 26 pontos da barra e da altura
// da aba, lidos de baixo para cima. Usa a transformacao de verdade da SpriteUI.
void rotated_text_fits_the_tab() {
  namespace hp = editor::hierarchy_panel;
  namespace SU = ToolEngine::SpriteUi;
  const float h = hp::tabLength(60.f), cx = 13.f, cy = 100.f + h * 0.5f;
  CHECK(h >= 60.f && hp::tabLength(9999.f) == 120.f && hp::tabLength(0.f) == 36.f);
  std::vector<SU::Rendering::UIRenderItem> glyphs(6);
  for (int i = 0; i < 6; ++i) {
    glyphs[static_cast<std::size_t>(i)].layout.resolvedPosition = {cx - 30.f + 10.f * static_cast<float>(i), cy - 7.f};
    glyphs[static_cast<std::size_t>(i)].layout.resolvedSize = {10.f, 14.f};
  }
  hp::rotateTabText(glyphs, 0, {cx, cy});
  float lastY = 1e9f;
  for (const auto& g : glyphs) {
    const auto m = SU::BuildUnitQuadTransform(g.layout, g.transform);
    CHECK(m.has_value());
    if (!m) return;
    for (const float u : {0.f, 1.f})
      for (const float v : {0.f, 1.f}) {
        const float x = m->m00 * u + m->m01 * v + m->tx, y = m->m10 * u + m->m11 * v + m->ty;
        CHECK(x >= -0.01f && x <= 26.01f && y >= 100.f - 0.01f && y <= 100.f + h + 0.01f);
      }
    CHECK(g.layout.resolvedPosition.y < lastY);   // a letra seguinte fica acima
    lastY = g.layout.resolvedPosition.y;
  }
}

// O que esta na aba aberta fica inteiro; o resto apaga. Com "All" ou desligado, nada muda.
void layer_highlight_factor() {
  tool::World w;
  const tool::Entity em = w.create(), a = w.create(), b = w.create();
  std::string err;
  const std::uint32_t hud = sl::create(w, em, "Hud", err);
  CHECK(sl::assign(w, a, hud, err));
  editor::LayerSpotlight s;
  sl::setActive(w, hud);
  CHECK(s.factor(w, a) == 1.f && s.factor(w, b) == 1.f);   // desligado
  s.on = true;
  CHECK(s.factor(w, a) == 1.f && s.factor(w, b) == 0.25f);
  sl::setActive(w, 0);   // aba Default
  CHECK(s.factor(w, a) == 0.25f && s.factor(w, b) == 1.f);
  sl::setActive(w, sl::kAll);
  CHECK(s.factor(w, a) == 1.f && s.factor(w, b) == 1.f);

  sl::setActive(w, hud);
  tool::Material own, dim;
  own.albedo = {1.f, 0.f, 0.f};
  own.opacity = 1.f;
  CHECK(&s.apply(b, own, dim) == &own);   // fora da vista Scene
  {
    const auto view = s.view(w, true);
    CHECK(&s.apply(a, own, dim) == &own);
    const tool::Material& m = s.apply(b, own, dim);
    CHECK(&m == &dim && m.albedo.x < 0.5f && m.albedo.y > 0.2f && m.opacity == 1.f);
    own.alphaBlend = true;
    CHECK(s.apply(b, own, dim).opacity == 0.25f && s.apply(b, own, dim).albedo.x == 1.f);
  }
  CHECK(!s.inView);
  { const auto view = s.view(w, false); CHECK(!s.inView); }   // Scene no modo Game

  editor::view::ShapeList list;
  list.rectFilled({0.f, 0.f}, {1.f, 1.f}, 0xFF102030u);
  list.rectFilled({0.f, 0.f}, {1.f, 1.f}, 0x80102030u);
  list.fadeFrom(1, 0.25f);
  CHECK(list.shapes()[0].color == 0xFF102030u && list.shapes()[1].color == 0x20102030u);
}

}  // namespace

int main() {
  layer_highlight_factor();
  scene_layers_round_trip();
  old_scene_has_no_layers();
  delete_layer_returns_objects_to_default();
  set_scene_layer_refuses_bad_input();
  layer_filter_keeps_parent_as_path();
  layer_and_search_together();
  rotated_text_fits_the_tab();
  std::printf("scene layers: %d failures\n", failed);
  return failed ? 1 : 0;
}
