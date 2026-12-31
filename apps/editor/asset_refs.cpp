// Renomear e duplicar arquivos do projeto sem soltar quem aponta para eles (regras em asset_refs.hpp).
#include "asset_refs.hpp"

#include "assets_panel.hpp"
#include "material_asset.hpp"
#include "scene_components.hpp"

namespace editor::asset_refs {
namespace {

struct Change {
  std::string from, to, matFrom, matTo;
  // Troca no texto; o JSON so e lido quando o nome do material aparece nele.
  bool apply(std::string& text) const {
    bool changed = renameInText(text, from, to);
    if (matFrom.empty() || matTo.empty() || text.find(tool::Json(matFrom).dump()) == std::string::npos) return changed;
    auto j = tool::Json::parse(text, tool::Json::Limits{64, kMaxSceneBytes});
    if (j && renameMaterial(*j, matFrom, matTo)) { text = j->dump(); changed = true; }
    return changed;
  }
};

// O objeto passa pela gravacao e pela leitura da cena, e so os componentes que mudaram voltam para ele.
void applyToEntity(Editor& ed, tool::Entity e, const Change& c) {
  const tool::Json before = saveEntity(ed.scene, e);
  std::string text = before.dump();
  if (!c.apply(text)) return;
  const auto after = tool::Json::parse(text, tool::Json::Limits{64, kMaxSceneBytes});
  if (!after) return;
  auto& w = ed.scene.world();
  const tool::Entity tmp = loadEntity(ed.scene, *after);
  forEachSceneComponent([&](const auto& comp) {
    using T = typename std::decay_t<decltype(comp)>::Type;
    if (!before.has(comp.key) || before[comp.key].dump() == (*after)[comp.key].dump()) return;
    if (const T* p = std::as_const(w).get<T>(tmp)) w.add<T>(e, T(*p));
  });
  w.destroy(tmp);
  if (w.has<SpriteRenderer>(e)) syncSpriteMesh(w, e);
}

void applyToOpenScene(Editor& ed, const Change& c) {
  std::vector<tool::Entity> all;
  auto& w = ed.scene.world();
  w.eachAlive([&](tool::Entity e) { if (!w.has<WbTransient>(e)) all.push_back(e); });   // a cidade gerada nao usa arquivos; inclui dormentes
  for (const tool::Entity e : all) applyToEntity(ed, e, c);
  auto fix = [&](std::string& s) { renamePath(s, c.from, c.to); };
  for (auto& a : ed.sceneInfo.assets) fix(a);
  fix(ed.sceneInfo.narrative); fix(ed.sceneInfo.script); fix(ed.sceneInfo.presetPath);
  for (auto& face : ed.sceneInfo.sky.face) { std::string s = face; fix(s); ser::copyStr(face, sizeof face, s); }
  fix(ed.spriteFreeFile); fix(ed.spriteFreeImage);
  sprite_paint::renamePath(ed.spritePaint, ed.spritePaintShelf, c.from, c.to);   // a pintura nao salva acompanha o nome novo
  ed.undoStack.rewrite([&](std::string& data) { c.apply(data); });               // desfazer nao pode trazer o caminho antigo
}

// Arquivos de dados do projeto: .json e os formatos proprios (.toolsprite, .toolanim, .toolrig). Codigo do usuario fica.
bool isData(const fs::path& p) {
  const std::string ext = lowerExt(p);
  return ext == ".json" || ext.rfind(".tool", 0) == 0;
}

int applyToDisk(Editor& ed, const Change& c) {
  int failed = 0;
  auto one = [&](const fs::path& p) {
    std::string text;
    if (!readTextFile(p, text, kMaxSceneBytes) || !c.apply(text)) return;
    if (writeTextFile(p, text)) return;
    ++failed;
    tool::logError("Rename: could not update the references in " + p.string());
  };
  std::error_code ec;
  const fs::path open = ed.project.scenePath(ed.sceneInfo.name);   // a cena aberta e gravada por quem chamou
  for (const char* dir : {"Assets", "Materials", "Scenes", "Effects", "Scripts", "Narrative", "Configs", "Prefabs"})
    for (auto it = fs::recursive_directory_iterator(ed.project.root / dir, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
      if (isData(it->path()) && it->path() != open && it->is_regular_file(ec)) one(it->path());
  one(ed.project.root / "project.json");
  return failed;
}

// O nome gravado dentro do material e da cena e o do arquivo.
void renameInside(const fs::path& file, const std::string& rel) {
  std::string text;
  const std::string mat = materialOf(rel);
  if (mat.empty() || !readTextFile(file, text)) return;
  if (auto j = tool::Json::parse(text); j && j->isObject()) {
    j->set("name", mat);
    if (!writeTextFile(file, j->dump())) tool::logError("Could not write the material name in " + file.string());
  }
}

// Mantem o material aberto no Inspector alinhado quando ele ou uma textura dele muda de nome.
void syncSelectedMaterial(Editor& ed, const Change& c) {
  if (ed.selectedMaterialPath.empty()) return;
  renamePath(ed.selectedMaterialPath, c.from, c.to);
  renamePath(ed.selectedMaterialLoadedPath, c.from, c.to);
  if (!c.matFrom.empty() && !c.matTo.empty() && ed.selectedMaterialAsset.name == c.matFrom)
    ed.selectedMaterialAsset.name = c.matTo;
  renamePath(ed.selectedMaterialAsset.texture, c.from, c.to);
  renamePath(ed.selectedMaterialAsset.normalMap, c.from, c.to);
  renamePath(ed.selectedMaterialAsset.shaderGraph, c.from, c.to);
}

}  // namespace

int renameEverywhere(Editor& ed, const std::string& from, const std::string& to) {
  const Change c{from, to, materialOf(from), materialOf(to)};
  applyToOpenScene(ed, c);
  syncSelectedMaterial(ed, c);
  renameInside(ed.project.resolve(to), to);
  const int failed = applyToDisk(ed, c);
  ed.lib.clear();
  ed.sprites.clear();
  ed.materials.invalidate();
  return failed;
}

std::string duplicate(Editor& ed, const std::string& rel, std::string& outRel) {
  const fs::path src = ed.project.resolve(rel);
  std::error_code ec;
  if (src.empty() || !fs::exists(src, ec)) return T("Item not found.");
  const bool folder = fs::is_directory(src, ec);
  const std::u8string name8 = src.filename().u8string();
  const std::string name(name8.begin(), name8.end());
  fs::path dst;
  for (int n = 1; n < 1000; ++n) {
    const std::string next = copyName(name, n, folder);
    dst = src.parent_path() / fs::path(std::u8string(next.begin(), next.end()));
    if (!fs::exists(dst, ec)) break;
  }
  if (folder) fs::copy(src, dst, fs::copy_options::recursive, ec);
  else fs::copy_file(src, dst, ec);
  if (ec) return std::string(T("Copy failed: ")) + ec.message();
  fs::path cuts = src, cutsNew = dst;   // recortes antigos da imagem moram ao lado dela
  cuts += ".sprite.json"; cutsNew += ".sprite.json";
  if (!folder && fs::exists(cuts, ec)) fs::copy_file(cuts, cutsNew, ec);
  if (ec) return std::string(T("Copy failed: ")) + ec.message();
  outRel = ed.project.relative(dst);
  renameInside(dst, outRel);
  touchAssets();
  return {};
}

}  // namespace editor::asset_refs
