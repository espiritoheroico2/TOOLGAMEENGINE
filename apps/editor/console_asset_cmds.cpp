// Comandos de material (mat.*) e de assets (asset.*). Arquivo: volta com file.undo. Cena: volta com undo.run (Ctrl+Z).
#include "console_asset_cmds.hpp"
#include "assets_panel.hpp"
#include "console_json_field.hpp"
#include "console_scene_util.hpp"
#include "image_io.hpp"
#include "mcp_files.hpp"

#include <algorithm>
#include <cfloat>
#include <utility>

namespace editor::asset_cmds {
namespace {

using namespace scene_cmds::detail;
using scene_cmds::Arg;
using scene_cmds::Command;
using scene_cmds::Parsed;
using scene_cmds::Perm;
using scene_cmds::Result;
using scene_cmds::fail;
using scene_cmds::okText;
using material_asset::MaterialAsset;
using mcp_files::FileUndoStack;

constexpr const char* kInPlay = "pare o Play antes: o que muda no Play se perde no Stop";
constexpr std::size_t kMaxListed = 500;

std::string materialRel(const std::string& name) { return "Materials/" + name + ".json"; }

// O objeto guarda o nome em 63 letras, e o arquivo troca letras invalidas: nome que mudaria no caminho e recusado.
bool materialName(const Parsed& p, std::initializer_list<const char*> order, std::string& name, Result& bad) {
  const std::string* a = arg(p, order, "name");
  if (!a || trim(*a).empty()) { bad = fail("missing_arg", "falta argumento: name"); return false; }
  name = trim(*a);
  if (name.size() <= 63 && name == material_asset::sanitizeName(name)) return true;
  bad = fail("bad_arg", "nome de material invalido (ate 63 letras, sem / \\ : * ? \" < > |): " + name);
  return false;
}

bool readMaterial(Editor& ed, const std::string& name, MaterialAsset& m, Result& bad) {
  std::string err;
  if (material_asset::load(material_asset::pathFor(ed.project.root.string(), name), m, err)) return true;
  bad = fail("not_found", "material nao encontrado: " + name + " (mat.list mostra os que existem)");
  return false;
}

Result fromFile(const mcp_files::FileResult& r) { return r.ok ? okText({}, r.dataJson) : fail(r.code, r.message); }

Result writeMaterial(Editor& ed, FileUndoStack& undo, const MaterialAsset& m, bool overwrite) {
  const std::string rel = materialRel(m.name);
  const Result r = fromFile(mcp_files::createFile(ed.project.root, rel, material_asset::toJson(m), overwrite, &undo));
  if (r.ok) forgetFile(ed, rel);
  return r;
}

// O texto aparece em algum lugar deste JSON? Serve para achar quem usa um arquivo sem repetir a lista de campos.
bool mentions(const Json& j, const std::string& text) {
  if (j.isString()) return j.asString() == text;
  if (j.isArray()) return std::any_of(j.items().begin(), j.items().end(), [&](const Json& i) { return mentions(i, text); });
  if (j.isObject()) return std::any_of(j.members().begin(), j.members().end(), [&](const auto& kv) { return mentions(kv.second, text); });
  return false;
}

// Objetos da cena aberta que usam o arquivo. Material e guardado pelo nome, em mesh.material e nos slots.
std::vector<tool::Entity> usersOf(Editor& ed, const std::string& rel) {
  std::vector<tool::Entity> out, all;
  auto& w = ed.scene.world();
  w.eachAlive([&](tool::Entity e) { all.push_back(e); });   // inclui dormentes: um arquivo em uso nao pode sumir da lista
  const bool mat = rel.rfind("Materials/", 0) == 0;
  const std::string name = mat ? fs::path(rel).stem().string() : std::string();
  for (const tool::Entity e : all) {
    if (mat) {
      const MeshRenderer* mr = std::as_const(w).get<MeshRenderer>(e);
      const MeshSlotsComp* ms = std::as_const(w).get<MeshSlotsComp>(e);
      if ((mr && name == mr->materialName()) || (ms && std::find(ms->materials.begin(), ms->materials.end(), name) != ms->materials.end())) out.push_back(e);
    } else if (mentions(saveEntity(ed.scene, e), rel)) out.push_back(e);
  }
  return out;
}

std::string usersJson(Editor& ed, const std::vector<tool::Entity>& users) {
  std::string out = "[";
  for (std::size_t i = 0; i < users.size() && i < 50; ++i) out += std::string(i ? "," : "") + q(entityName(ed.scene.world(), users[i]));
  return out + "],\"usedByCount\":" + std::to_string(users.size());
}

// ------------------------------------------------------------------ materiais

Result matList(Editor& ed) {
  std::string out;
  const auto names = material_asset::listNames(ed.project.root.string());
  for (const std::string& n : names) out += std::string(out.empty() ? "" : ",") + "{\"name\":" + q(n) + ",\"usedByCount\":" + std::to_string(usersOf(ed, materialRel(n)).size()) + "}";
  return okText("mat.list: " + std::to_string(names.size()) + " material(is)", "{\"materials\":[" + out + "]}");
}

Result matGet(Editor& ed, const Parsed& p) {
  std::string name;
  Result bad;
  MaterialAsset m;
  if (!materialName(p, {"name"}, name, bad) || !readMaterial(ed, name, m, bad)) return bad;
  return okText("mat.get " + name, material_asset::toJson(m));
}

Result matCreate(Editor& ed, FileUndoStack& undo, const Parsed& p) {
  MaterialAsset m;
  Result r;
  if (!materialName(p, {"name"}, m.name, r)) return r;
  if (r = writeMaterial(ed, undo, m, false); !r.ok) return r;
  return okText("mat.create: " + m.name, "{\"name\":" + q(m.name) + ",\"path\":" + q(materialRel(m.name)) + "}");
}

// Texto que so vale se existir: uma textura com o nome errado deixaria o objeto sem imagem, calado.
std::string textFieldError(Editor& ed, const std::string& field, const Json& want, const Json& got) {
  if (!want.isString()) return {};
  if (!sameValue(want, got)) return field + ": valor desconhecido: " + want.asString() + " (blend: opaque, alpha, additive; shader: pbr, unlit, glossy, reflective, hologram, toon, emissive)";
  const std::string& rel = want.asString();
  if (rel.empty() || (field != "texture" && field != "normalMap" && field != "shaderGraph")) return {};
  std::error_code ec;
  const fs::path file = ed.project.resolve(rel);
  if (file.empty() || !fs::is_regular_file(file, ec)) return field + ": arquivo nao encontrado no projeto: " + rel;
  if (field != "shaderGraph" && kindOf(file, false) != AssetKind::Image) return field + ": nao e uma imagem: " + rel;
  return {};
}

Result matSet(Editor& ed, FileUndoStack& undo, const Parsed& p) {
  const auto order = {"name", "field", "value"};
  const std::string* field = arg(p, order, "field");
  const std::string* raw = arg(p, order, "value");
  std::string name, err;
  Result r;
  MaterialAsset m, next;
  if (!materialName(p, order, name, r)) return r;
  if (!field || !raw) return fail("missing_arg", "uso: mat.set <nome> <campo> <valor>; mat.get mostra os campos");
  if (!readMaterial(ed, name, m, r)) return r;
  const Json all = Json::parse(material_asset::toJson(m)).value_or(Json::object());
  const std::vector<std::string> segs = split(*field);
  const Json* now = find(all, segs);
  if (!now || segs[0] == "name") return fail("bad_arg", "campo inexistente ou fixo: " + *field + "; mat.get mostra os campos");
  const Json want = readValue(*raw, now);
  if (err = shapeError(want, *now); !err.empty()) return fail("bad_arg", err);
  if (!material_asset::fromJson(withValue(all, segs, 0, want).value_or(all).dump(), next, err)) return fail("bad_arg", err);
  next.name = name;
  const Json after = Json::parse(material_asset::toJson(next)).value_or(Json::object());
  const Json& got = *find(after, segs);
  if (err = textFieldError(ed, *field, want, got); !err.empty()) return fail("bad_arg", err);
  if (r = writeMaterial(ed, undo, next, true); !r.ok) return r;
  const bool adjusted = !sameValue(want, got);
  return okText("mat.set " + name + " " + *field + " = " + got.dump() + (adjusted ? " (ajustado ao limite)" : ""),
                "{\"name\":" + q(name) + ",\"field\":" + q(*field) + ",\"value\":" + got.dump() + ",\"adjusted\":" + jb(adjusted) + "}");
}

Result matAssign(Editor& ed, const Parsed& p) {
  const auto order = {"target", "name", "slot"};
  const std::string* tg = arg(p, order, "target");
  const std::string* nm = arg(p, order, "name");
  if (!tg || !nm) return fail("missing_arg", "uso: mat.assign <target> <material> [slot]; material vazio (\"\") tira");
  if (ed.playing) return fail("denied", kInPlay);
  tool::Entity e{};
  std::string err, name;
  if (!resolveTarget(ed, *tg, e, err)) return fail("not_found", err);
  auto& w = ed.scene.world();
  if (!std::as_const(w).get<MeshRenderer>(e)) return fail("not_found", "o objeto nao tem MeshRenderer; num modelo, use os objetos filhos");
  Result bad;
  MaterialAsset m;
  if (!trim(*nm).empty() && (!materialName(p, order, name, bad) || !readMaterial(ed, name, m, bad))) return bad;
  long long slot = 0;
  if (const std::string* s = arg(p, order, "slot"); s && !parseInt(*s, slot)) return fail("bad_arg", "slot: numero invalido");
  const MeshSlotsComp* ms = std::as_const(w).get<MeshSlotsComp>(e);
  if (slot < 0 || (slot > 0 && (!ms || static_cast<std::size_t>(slot) >= ms->materials.size()))) return fail("bad_arg", "slot inexistente neste objeto: " + std::to_string(slot));
  beginSceneEdit(ed);
  if (slot == 0) w.get<MeshRenderer>(e)->setMaterialName(name);
  else w.get<MeshSlotsComp>(e)->materials[static_cast<std::size_t>(slot)] = name;
  commitSceneEdit(ed);
  return okText("mat.assign: " + (name.empty() ? std::string("(nenhum)") : name), "{\"index\":" + std::to_string(e.index) + ",\"material\":" + q(name) + ",\"slot\":" + std::to_string(slot) + "}");
}

// ------------------------------------------------------------------ assets

const char* kindId(AssetKind k) {
  switch (k) {
    case AssetKind::Folder: return "folder"; case AssetKind::Model: return "model"; case AssetKind::Audio: return "audio";
    case AssetKind::Scene: return "scene"; case AssetKind::Image: return "image"; case AssetKind::Sprite: return "sprite"; case AssetKind::Text: return "text"; default: return "file";
  }
}

// Arquivo existente de Assets/ ou Materials/. `rel` sai normalizado: e a chave dos caches.
bool assetFile(Editor& ed, const std::string* a, std::string& rel, Result& bad) {
  if (!a || trim(*a).empty()) { bad = fail("missing_arg", "falta argumento: path"); return false; }
  const fs::path file = ed.project.resolve(trim(*a));
  std::error_code ec;
  if (file.empty() || !insideAssets(ed, file)) { bad = fail("denied", "use um caminho dentro de Assets/ ou Materials/: " + *a); return false; }
  if (!fs::is_regular_file(file, ec)) { bad = fail("not_found", "arquivo nao encontrado: " + *a); return false; }
  rel = ed.project.relative(file);
  return true;
}

Result assetList(Editor& ed, const Parsed& p) {
  const std::string* dir = arg(p, {"folder", "kind"}, "folder");
  const std::string* kind = arg(p, {"folder", "kind"}, "kind");
  const std::string rel = dir && !trim(*dir).empty() ? trim(*dir) : "Assets";
  const std::string want = kind ? lower(trim(*kind)) : std::string();
  static constexpr const char* kKinds[] = {"model", "audio", "scene", "image", "text", "file"};
  if (!want.empty() && std::find(std::begin(kKinds), std::end(kKinds), want) == std::end(kKinds)) return fail("bad_arg", "kind: use model, audio, scene, image, text ou file");
  const fs::path root = ed.project.resolve(rel);
  std::error_code ec;
  if (root.empty() || !(insideAssets(ed, root) || fs::equivalent(root, ed.project.assetsDir(), ec) || fs::equivalent(root, ed.project.root / "Materials", ec)))
    return fail("denied", "use Assets, Materials ou uma pasta dentro deles: " + rel);
  if (!fs::is_directory(root, ec)) return fail("not_found", "pasta nao encontrada: " + rel);
  std::vector<std::pair<std::string, std::string>> found;
  std::size_t total = 0;
  for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code fec;
    if (it->is_directory(fec)) { if (it->path().filename().string().rfind('.', 0) == 0) it.disable_recursion_pending(); continue; }   // .cache
    const std::string k = kindId(kindOf(it->path(), false));
    if ((!want.empty() && k != want) || ++total > kMaxListed) continue;
    const std::string path = ed.project.relative(it->path());
    found.emplace_back(path, "{\"path\":" + q(path) + ",\"kind\":" + q(k) + ",\"bytes\":" + std::to_string(it->file_size(fec)) + "}");
  }
  if (ec) return fail("error", "a pasta nao pode ser lida ate o fim: " + ec.message());
  std::sort(found.begin(), found.end());
  std::string out;
  for (const auto& f : found) out += std::string(out.empty() ? "" : ",") + f.second;
  return okText("asset.list: " + std::to_string(total) + " arquivo(s)", "{\"files\":[" + out + "],\"total\":" + std::to_string(total) + ",\"truncated\":" + jb(total > kMaxListed) + "}");
}

// Partes, triangulos e tamanho do modelo: o que se precisa saber para por e escalar.
std::string modelJson(const AssetLib::LoadedModel& lm) {
  std::size_t tris = 0;
  tool::Vec3 lo{FLT_MAX, FLT_MAX, FLT_MAX}, hi{-FLT_MAX, -FLT_MAX, -FLT_MAX};
  for (const auto& part : lm.data.parts) {
    const tool::Mesh& mesh = part.meshRef();
    tris += mesh.idx.size() / 3;
    const std::size_t node = static_cast<std::size_t>(part.node);
    for (tool::Vec3 v : mesh.pos) {
      if (node < lm.worlds.size()) v = lm.worlds[node].transformPoint(v);
      lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
      hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
    }
  }
  const float a[3] = {lo.x, lo.y, lo.z}, b[3] = {hi.x, hi.y, hi.z};
  return ",\"nodes\":" + std::to_string(lm.data.nodes.size()) + ",\"parts\":" + std::to_string(lm.data.parts.size()) + ",\"triangles\":" + std::to_string(tris) +
         ",\"min\":" + v3Json(a) + ",\"max\":" + v3Json(b);
}

Result assetInfo(Editor& ed, const Parsed& p) {
  std::string rel, extra;
  Result bad;
  if (!assetFile(ed, arg(p, {"path"}, "path"), rel, bad)) return bad;
  const fs::path file = ed.project.resolve(rel);
  std::error_code ec;
  const AssetKind k = kindOf(file, false);
  if (k == AssetKind::Model) {
    const auto* lm = ed.lib.model(rel);
    extra = lm ? modelJson(*lm) : ",\"error\":\"o modelo nao abre; console.tail mostra o motivo\"";
  } else if (k == AssetKind::Image) {
    tool::Texture t;
    std::string err;
    extra = loadImageFile(file.string(), t, &err) ? ",\"width\":" + std::to_string(t.w) + ",\"height\":" + std::to_string(t.h) : ",\"error\":" + q(err);
  }
  return okText("asset.info " + rel, "{\"path\":" + q(rel) + ",\"kind\":" + q(kindId(k)) + ",\"bytes\":" + std::to_string(fs::file_size(file, ec)) + extra +
                ",\"usedBy\":" + usersJson(ed, usersOf(ed, rel)) + "}");
}

Result assetSpawn(Editor& ed, const Parsed& p) {
  const auto order = {"path", "x", "y", "z"};
  if (ed.playing) return fail("denied", kInPlay);
  std::string rel;
  Result bad;
  if (!assetFile(ed, arg(p, order, "path"), rel, bad)) return bad;
  if (kindOf(rel, false) != AssetKind::Model) return fail("bad_arg", "nao e um modelo 3D: " + rel);
  float pos[3] = {0.f, 0.f, 0.f};
  const char* axes[3] = {"x", "y", "z"};
  for (int i = 0; i < 3; ++i) {
    double v = 0.0;
    const std::string* s = arg(p, order, axes[i]);
    if (s && !parseNum(*s, v)) return fail("bad_arg", std::string(axes[i]) + ": numero invalido");
    pos[i] = static_cast<float>(v);
  }
  if (!ed.lib.model(rel)) return fail("error", "o modelo nao abre: " + rel + "; console.tail mostra o motivo");   // sem isto nasceria um objeto vazio
  beginSceneEdit(ed);
  const std::size_t before = ed.scene.world().liveCount();
  const tool::Entity e = ed.makeModel(rel);
  if (Transform* t = ed.scene.world().get<Transform>(e)) std::copy(pos, pos + 3, t->pos);
  ed.selected = e;
  commitSceneEdit(ed);
  const std::string name = entityName(ed.scene.world(), e);
  return okText("asset.spawn_model: " + name, "{\"index\":" + std::to_string(e.index) + ",\"name\":" + q(name) + ",\"objects\":" + std::to_string(ed.scene.world().liveCount() - before) + "}");
}

Result assetReload(Editor& ed, const Parsed& p) {
  std::string rel;
  Result bad;
  if (ed.playing) return fail("denied", "pare o Play antes: a fisica usa a malha que seria descartada");
  if (!assetFile(ed, arg(p, {"path"}, "path"), rel, bad)) return bad;
  forgetFile(ed, rel);
  return okText("asset.reload: " + rel, "{\"path\":" + q(rel) + "}");
}

Result trash(Editor& ed, FileUndoStack& undo, const std::string& rel) {
  const auto users = usersOf(ed, rel);
  const mcp_files::FileResult r = mcp_files::trashFile(ed.project.root, rel, &undo, true);
  if (!r.ok) return fail(r.code, r.message);
  forgetFile(ed, rel);
  return okText("na lixeira: " + rel + " (file.undo traz de volta)", "{\"path\":" + q(rel) + ",\"trashPath\":" + q(r.trashPath) + ",\"usedBy\":" + usersJson(ed, users) + "}");
}

std::string trashWhy(Editor& ed, const std::string& rel) {
  const std::size_t n = usersOf(ed, rel).size();
  return "Mover para a lixeira do projeto: " + rel + (n ? " (" + std::to_string(n) + " objeto(s) desta cena usam)" : "");
}

Result matDelete(Editor& ed, FileUndoStack& undo, const Parsed& p) {
  std::string name;
  Result bad;
  MaterialAsset m;
  if (ed.playing) return fail("denied", kInPlay);
  if (!materialName(p, {"name"}, name, bad) || !readMaterial(ed, name, m, bad)) return bad;
  return trash(ed, undo, materialRel(name));
}

Result assetDelete(Editor& ed, FileUndoStack& undo, const Parsed& p) {
  std::string rel;
  Result bad;
  if (ed.playing) return fail("denied", kInPlay);
  if (!assetFile(ed, arg(p, {"path"}, "path"), rel, bad)) return bad;
  return trash(ed, undo, rel);
}

void registerMaterials(console_cmd::Registry& reg, Editor* E, FileUndoStack* U) {
  const Arg name{"name", true, "nome do material"};
  reg.add(Command{"mat.list", "mat", "lista os materiais do projeto e quantos objetos da cena usam cada um", Perm::Read, {}, [E](const Parsed&) { return matList(*E); }});
  reg.add(Command{"mat.get", "mat", "mostra todos os campos de um material: name", Perm::Read, {name}, [E](const Parsed& p) { return matGet(*E, p); }});
  reg.add(Command{"mat.create", "mat", "cria um material com valores padrao em Materials/: name (depois, mat.set e mat.assign)", Perm::Edit, {name},
                  [E, U](const Parsed& p) { return matCreate(*E, *U, p); }});
  reg.add(Command{"mat.set", "mat", "altera um campo do material: name campo valor (ex.: Ouro albedo [1,0.8,0.2,1]); muda em todos os objetos que o usam", Perm::Edit,
                  {name, Arg{"field", true, "campo de mat.get"}, Arg{"value", true, "numero, true/false, texto ou lista sem espacos"}},
                  [E, U](const Parsed& p) { return matSet(*E, *U, p); }});
  reg.add(Command{"mat.assign", "mat", "poe o material num objeto: target name [slot]; name vazio (\"\") tira", Perm::Edit,
                  {Arg{"target", true, "nome ou indice do objeto"}, name, Arg{"slot", false, "0 = objeto inteiro; 1 ou mais = slot de faces"}},
                  [E](const Parsed& p) { return matAssign(*E, p); }});
  reg.add(Command{"mat.delete", "mat", "manda o material para a lixeira do projeto: name", Perm::Danger, {name},
                  [E, U](const Parsed& p) { return matDelete(*E, *U, p); },
                  [E](const Parsed& p) { const std::string* n = arg(p, {"name"}, "name"); return trashWhy(*E, materialRel(n ? trim(*n) : std::string())); }});
}

void registerAssets(console_cmd::Registry& reg, Editor* E, FileUndoStack* U) {
  const Arg path{"path", true, "caminho no projeto (ex.: Assets/casa.glb)"};
  reg.add(Command{"asset.list", "asset", "lista os arquivos do projeto: [folder=Assets] [kind=model|audio|scene|image|text|file]", Perm::Read,
                  {Arg{"folder", false, "Assets, Materials ou subpasta"}, Arg{"kind", false, "tipo"}}, [E](const Parsed& p) { return assetList(*E, p); }});
  reg.add(Command{"asset.info", "asset", "tipo, tamanho e quem usa um arquivo; modelo: partes, triangulos e medidas; imagem: largura e altura", Perm::Read, {path},
                  [E](const Parsed& p) { return assetInfo(*E, p); }});
  reg.add(Command{"asset.spawn_model", "asset", "poe um modelo 3D do projeto na cena: path [x y z]", Perm::Edit,
                  {path, Arg{"x", false, ""}, Arg{"y", false, ""}, Arg{"z", false, ""}}, [E](const Parsed& p) { return assetSpawn(*E, p); }});
  reg.add(Command{"asset.reload", "asset", "le de novo um arquivo que mudou no disco: path", Perm::Edit, {path}, [E](const Parsed& p) { return assetReload(*E, p); }});
  reg.add(Command{"asset.delete", "asset", "manda um arquivo de Assets/ ou Materials/ para a lixeira do projeto: path", Perm::Danger, {path},
                  [E, U](const Parsed& p) { return assetDelete(*E, *U, p); },
                  [E](const Parsed& p) { const std::string* a = arg(p, {"path"}, "path"); return trashWhy(*E, a ? trim(*a) : std::string()); }});
}

}  // namespace

void forgetFile(Editor& ed, const std::string& rel) {
  touchAssets();
  if (rel.rfind("Materials/", 0) == 0) {
    ed.materials.invalidate();
    std::string err;
    if (ed.selectedMaterialPath == rel) {   // aberto no Inspector, que grava a cada clique: a copia velha voltaria para o disco
      if (material_asset::load(ed.project.resolve(rel).string(), ed.selectedMaterialAsset, err)) ed.selectedMaterialLoadedPath = rel;
      else { ed.selectedMaterialPath.clear(); ed.selectedMaterialLoadedPath.clear(); }
    }
  } else if (const AssetKind k = kindOf(rel, false); k == AssetKind::Model || k == AssetKind::Image || k == AssetKind::Audio) {
    ed.lib.invalidate(rel);
  }
  ed.requestViews();
}

void registerCommands(console_cmd::Registry& reg, Editor& ed, FileUndoStack& undo) {
  registerMaterials(reg, &ed, &undo);
  registerAssets(reg, &ed, &undo);
}

}  // namespace editor::asset_cmds
