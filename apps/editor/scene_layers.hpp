#pragma once

// Camadas da cena: abas da Hierarchy para separar os objetos. Unico dono dos dados. Sao opcionais, tudo continua na
// mesma cena e nao tem relacao com as RenderLayers (essas decidem o que cada camera desenha).
//
// A lista (SceneLayers) mora num objeto da cena, o Entity Manager: assim salvar, desfazer, Stop e recuperacao ja a
// levam junto. O objeto guarda so o numero (SceneLayerComp). Default e o id 0 e nao e gravado; cena sem camadas sai
// no arquivo igual a antes.

#include "tool/core/json.hpp"
#include "tool/debug/debug.hpp"
#include "tool/scene/scene.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace editor {

struct SceneLayer {
  std::uint32_t id = 0;
  std::string name;
};
struct SceneLayers {
  std::vector<SceneLayer> items;
  std::uint32_t nextId = 1;   // nunca repete um numero na cena
  std::uint32_t active = 0xFFFFFFFFu;   // aba aberta na Hierarchy (kAll = "All"): objeto novo nasce nela. Nao vai para o arquivo.
};
struct SceneLayerComp {
  std::uint32_t id = 0;
};

namespace scene_layers {

inline constexpr std::uint32_t kAll = 0xFFFFFFFFu;   // aba "All": nao e camada
inline constexpr std::size_t kMaxLayers = 64;
inline constexpr std::size_t kMaxName = 32;   // letras, nao bytes

inline void refuse(std::string& err, std::string why) {
  err = std::move(why);
  tool::debug().report("TOOL-E015", tool::Severity::Warning, "Scene layers: " + err);
}

inline std::string trimmed(const std::string& s) {
  const std::size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}
inline std::string lowered(std::string s) {
  for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
  return s;
}

// Objeto que guarda a lista (invalido = a cena nao tem camadas).
inline tool::Entity holder(const tool::World& w) {
  tool::Entity out{};
  w.eachRead<SceneLayers>([&](tool::Entity e, const SceneLayers&) { if (!w.alive(out)) out = e; });
  return out;
}
inline const SceneLayers* table(const tool::World& w) {
  const tool::Entity h = holder(w);
  return w.alive(h) ? w.get<SceneLayers>(h) : nullptr;
}
inline const SceneLayer* find(const tool::World& w, std::uint32_t id) {
  if (const SceneLayers* t = table(w))
    for (const SceneLayer& l : t->items) if (l.id == id) return &l;
  return nullptr;
}
inline std::uint32_t layerOf(const tool::World& w, tool::Entity e) {
  const SceneLayerComp* c = w.alive(e) ? w.get<SceneLayerComp>(e) : nullptr;
  return c && find(w, c->id) ? c->id : 0u;
}

// "Default", nome (sem diferenciar maiusculas) ou numero -> id. false: nao existe.
inline bool resolve(const tool::World& w, const std::string& text, std::uint32_t& id) {
  const std::string key = lowered(trimmed(text));
  if (key == "default" || key == "0") { id = 0; return true; }
  const SceneLayers* t = table(w);
  if (!t || key.empty()) return false;
  for (const SceneLayer& l : t->items) if (lowered(l.name) == key) { id = l.id; return true; }
  for (const SceneLayer& l : t->items) if (std::to_string(l.id) == key) { id = l.id; return true; }
  return false;
}

// Motivo para recusar o nome ("" = pode). self = camada que esta sendo renomeada (0 = nova).
inline std::string nameError(const tool::World& w, const std::string& name, std::uint32_t self) {
  const std::size_t letters = static_cast<std::size_t>(std::count_if(name.begin(), name.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
  if (name.empty()) return "a layer needs a name";
  if (letters > kMaxName) return "a layer name has at most 32 characters";
  const std::string low = lowered(name);
  bool taken = low == "default" || low == "all";   // abas fixas
  if (const SceneLayers* t = table(w))
    for (const SceneLayer& l : t->items) taken = taken || (l.id != self && lowered(l.name) == low);
  return taken ? "there is already a layer called " + name : std::string();
}

// Cria a camada; devolve o id (0 = recusada, motivo em err). fallback recebe a lista se a cena ainda nao tem uma.
inline std::uint32_t create(tool::World& w, tool::Entity fallback, const std::string& raw, std::string& err) {
  const std::string name = trimmed(raw);
  tool::Entity h = holder(w);
  if (std::string why = nameError(w, name, 0); !why.empty()) { refuse(err, std::move(why)); return 0; }
  if (const SceneLayers* t = table(w); t && t->items.size() >= kMaxLayers) { refuse(err, "a scene has at most 64 layers"); return 0; }
  if (!w.alive(h)) h = fallback;
  if (!w.alive(h)) { refuse(err, "no object to keep the layer list"); return 0; }
  if (!w.has<SceneLayers>(h)) w.add<SceneLayers>(h, SceneLayers{});
  SceneLayers& t = *w.get<SceneLayers>(h);
  const std::uint32_t id = t.nextId++;
  t.items.push_back({id, name});
  return id;
}

inline bool rename(tool::World& w, std::uint32_t id, const std::string& raw, std::string& err) {
  const std::string name = trimmed(raw);
  if (!find(w, id)) { refuse(err, "no such layer"); return false; }
  if (std::string why = nameError(w, name, id); !why.empty()) { refuse(err, std::move(why)); return false; }
  for (SceneLayer& l : w.get<SceneLayers>(holder(w))->items) if (l.id == id) l.name = name;
  return true;
}

// Apaga a camada; os objetos dela voltam para Default.
inline bool remove(tool::World& w, std::uint32_t id, std::string& err) {
  if (!find(w, id)) { refuse(err, id == 0 ? "Default cannot be deleted" : "no such layer"); return false; }
  std::vector<tool::Entity> in;
  w.eachAlive([&](tool::Entity e) { if (layerOf(w, e) == id) in.push_back(e); });   // inclui os dormentes
  for (const tool::Entity e : in) w.remove<SceneLayerComp>(e);
  SceneLayers& t = *w.get<SceneLayers>(holder(w));
  std::erase_if(t.items, [&](const SceneLayer& l) { return l.id == id; });
  if (t.active == id) t.active = kAll;
  return true;
}

inline void put(tool::World& w, tool::Entity e, std::uint32_t id) {
  if (id == 0) { if (w.has<SceneLayerComp>(e)) w.remove<SceneLayerComp>(e); }
  else if (w.has<SceneLayerComp>(e)) w.get<SceneLayerComp>(e)->id = id;
  else w.add<SceneLayerComp>(e, SceneLayerComp{id});
}
inline bool assign(tool::World& w, tool::Entity e, std::uint32_t id, std::string& err) {
  if (!w.alive(e)) { refuse(err, "no such object"); return false; }
  if (id != 0 && !find(w, id)) { refuse(err, "no such layer"); return false; }
  put(w, e, id);
  return true;
}

// Aba aberta: so escreve quando muda, para nao marcar a cena como alterada a cada quadro.
inline void setActive(tool::World& w, std::uint32_t id) {
  const SceneLayers* t = table(w);
  if (t && t->active != id) w.get<SceneLayers>(holder(w))->active = id;
}
// Objeto recem-criado entra na aba aberta (Editor::make).
inline void born(tool::World& w, tool::Entity e) {
  if (const SceneLayers* t = table(w); t && t->active != kAll) put(w, e, t->active);
}

inline void save(const tool::World& w, tool::Entity e, tool::Json& j) {
  if (const SceneLayerComp* c = w.get<SceneLayerComp>(e); c && c->id != 0) j.set("sceneLayer", static_cast<double>(c->id));
  const SceneLayers* t = w.get<SceneLayers>(e);
  if (!t || t->items.empty()) return;
  tool::Json list = tool::Json::array(), o = tool::Json::object();
  for (const SceneLayer& l : t->items) {
    tool::Json item = tool::Json::object();
    item.set("id", static_cast<double>(l.id));
    item.set("name", l.name);
    list.push(std::move(item));
  }
  o.set("next", static_cast<double>(t->nextId));
  o.set("list", std::move(list));
  j.set("sceneLayers", std::move(o));
}

// Numero de arquivo -> id (0 = invalido).
inline std::uint32_t idFrom(const tool::Json& v) {
  const double d = v.asNumber(0.0);
  return d >= 1.0 && d <= 2147483647.0 ? static_cast<std::uint32_t>(d) : 0u;
}

// Le o que save gravou. Ids de objeto sem camada sao resolvidos depois, em sanitize (a lista pode vir mais adiante).
inline void load(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("sceneLayer")) if (const std::uint32_t id = idFrom(j["sceneLayer"])) w.add<SceneLayerComp>(e, SceneLayerComp{id});
  if (!j.has("sceneLayers")) return;
  const tool::Json& o = j["sceneLayers"];
  SceneLayers t;
  t.nextId = std::max(1u, idFrom(o["next"]));
  std::size_t dropped = 0;
  for (const tool::Json& item : o["list"].items()) {
    const std::uint32_t id = idFrom(item["id"]);
    const std::string name = trimmed(item["name"].asString());
    const bool repeated = std::any_of(t.items.begin(), t.items.end(), [&](const SceneLayer& l) { return l.id == id; });
    if (id == 0 || name.empty() || repeated || t.items.size() >= kMaxLayers) { ++dropped; continue; }
    t.items.push_back({id, name});
    t.nextId = std::max(t.nextId, id + 1);
  }
  if (dropped) tool::debug().report("TOOL-W172", tool::Severity::Warning, "Scene layers: " + std::to_string(dropped) + " invalid layer(s) in the file were ignored");
  w.add<SceneLayers>(e, std::move(t));
}

// Depois de carregar: objeto numa camada que nao existe volta para Default, com aviso.
inline void sanitize(tool::World& w) {
  std::vector<tool::Entity> lost;
  w.eachAlive([&](tool::Entity e) {
    const SceneLayerComp* c = std::as_const(w).get<SceneLayerComp>(e);
    if (c && !find(w, c->id)) lost.push_back(e);
  });
  for (const tool::Entity e : lost) w.remove<SceneLayerComp>(e);
  if (!lost.empty()) tool::debug().report("TOOL-W172", tool::Severity::Warning, "Scene layers: " + std::to_string(lost.size()) + " object(s) pointed to a layer that does not exist and went to Default");
}

}  // namespace scene_layers
}  // namespace editor
