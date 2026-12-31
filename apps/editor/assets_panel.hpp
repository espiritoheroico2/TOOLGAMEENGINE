// Estado e pedidos do host da janela Assets: importacao, renomear, apagar, cenas e fila de importacao.
// O desenho e a janela SpriteUI: assets_spriteui.hpp. Regras puras: assets_model.hpp. Eventos: assets_sprite_panel.hpp.
#pragma once
#include "asset_refs.hpp"
#include "editor_state.hpp"
#include "extra_ui.hpp"
#include "i18n.hpp"
#include "script_complete.hpp"


#include <chrono>
#include <mutex>
#include <thread>

namespace editor {

using editor::F;
using editor::T;
using editor::W;

// Arquivos pedidos para importar (botao Import / arrastar e soltar). O dialogo do SDL responde em outra thread.
inline std::mutex& importMutex() { static std::mutex m; return m; }
inline std::vector<fs::path>& importQueue() { static std::vector<fs::path> q; return q; }
inline void queueImport(const fs::path& path) { std::lock_guard lk(importMutex()); importQueue().push_back(path); }
// Para o que vem do SDL (soltar na janela, dialogo de arquivos): char* em UTF-8, que fs::path leria como ANSI no Windows.
inline void queueImport(const char* utf8) {
  const std::string_view s(utf8);
  queueImport(fs::path(std::u8string(s.begin(), s.end())));
}

struct AssetsUi {
  std::string folder = "Assets";   // pasta atual, relativa ao projeto
  std::string selected;            // caminho relativo do item selecionado (a janela Assets em SpriteUI escreve aqui)
};
inline AssetsUi& ui() { static AssetsUi u; return u; }

// assetsRevision() e touchAssets() vivem em editor_state.hpp (incluido acima) para evitar ciclo com console_commands.hpp.

inline const char* kindLabel(AssetKind k) {
  switch (k) {
    case AssetKind::Folder: return "Folder"; case AssetKind::Model: return "Model"; case AssetKind::Audio: return "Audio";
    case AssetKind::Scene: return "Scene"; case AssetKind::Image: return "Image"; case AssetKind::Sprite: return "Sprite"; case AssetKind::Text: return "Text"; default: return "File";
  }
}

inline bool insideDir(const fs::path& p, const fs::path& dir) {
  std::error_code ec;
  const fs::path rel = fs::weakly_canonical(p, ec).lexically_relative(fs::weakly_canonical(dir, ec));
  return !rel.empty() && rel != "." && *rel.begin() != "..";
}

inline bool insideAssets(const Editor& ed, const fs::path& p) {
  return insideDir(p, ed.project.assetsDir()) || insideDir(p, ed.project.root / "Materials");
}

// Renomeia um arquivo/pasta dentro de Project/Assets e corrige todas as referencias. Retorna "" se deu certo, senao o erro.
inline std::string renameAsset(Editor& ed, const std::string& relOld, const std::string& newName) {
  if (!safeName(newName)) return "Invalid name";
  const fs::path oldp = ed.project.resolve(relOld);
  if (oldp.empty() || !insideAssets(ed, oldp)) return "Path outside the Assets folder";
  const fs::path newp = oldp.parent_path() / newName;
  if (oldp == newp) return "";
  std::error_code ec;
  if (fs::exists(newp, ec)) return "A file with that name already exists";
  fs::rename(oldp, newp, ec);
  if (ec) return "Rename failed: " + ec.message();
  // Os recortes e animacoes da imagem moram em <imagem>.sprite.json: vao junto, senao a imagem renomeada os perde.
  fs::path cuts = oldp, cutsNew = newp;
  cuts += ".sprite.json"; cutsNew += ".sprite.json";
  if (fs::exists(cuts, ec) && !fs::exists(cutsNew, ec)) {
    fs::rename(cuts, cutsNew, ec);
    if (ec) tool::logError("Rename: the slices file stayed with the old name: " + cuts.string());
  }
  touchAssets();
  const std::string nr = ed.project.relative(newp);
  const int failed = asset_refs::renameEverywhere(ed, relOld, nr);
  ed.saveScene();
  ed.statusLine = "Renamed to: " + nr + (failed ? " (" + std::to_string(failed) + " file(s) still use the old name, see the Console)" : "");
  return "";
}

// Apaga um arquivo/pasta de Project/Assets ou Project/Materials (nunca a pasta raiz). Retorna "" se deu certo, senao o erro.
inline std::string deleteAsset(Editor& ed, const std::string& rel) {
  const fs::path p = ed.project.resolve(rel);
  if (p.empty() || !insideAssets(ed, p) || rel == "Assets" || rel == "Materials") return "Path outside the Assets/Materials folder";
  std::error_code ec;
  const bool wasDir = fs::is_directory(p, ec);
  // Solta antes o que a propria engine guarda do arquivo. So o arquivo apagado (evita recarregar todos os assets/texturas da GPU).
  if (wasDir) ed.lib.clear();
  else ed.lib.invalidate(rel);
  // O Windows nao apaga arquivo somente-leitura: tira o atributo antes.
  std::error_code pec;
  if (wasDir) {
    for (auto it = fs::recursive_directory_iterator(p, pec); !pec && it != fs::recursive_directory_iterator(); it.increment(pec))
      fs::permissions(it->path(), fs::perms::owner_write, fs::perm_options::add, pec);
  }
  fs::permissions(p, fs::perms::owner_write, fs::perm_options::add, pec);
  ec.clear();
  fs::remove_all(p, ec);
  touchAssets();
  if (ec) return "Delete failed: '" + rel + "' is in use by another program or protected (" + ec.message() + "). Try again.";
  ed.statusLine = "Deleted: " + rel;
  return "";
}

inline void instantiateAsset(Editor& ed, const std::string& rel, bool atTarget = true) {
  const AssetKind k = kindOf(rel, false);
  tool::Entity e;
  if (k == AssetKind::Model) e = ed.makeModel(rel);
  else if (k == AssetKind::Audio) { e = ed.makeAudio(rel); ed.assignAsset(rel); }
  else if (k == AssetKind::Sprite) { e = ed.makeSprite(fs::path(rel).stem().string().c_str(), 0.f, 0.f, 0.f); ed.selected = e; ed.setSpriteFile(rel); }
  else return;
  if (atTarget) if (auto* t = ed.scene.world().get<Transform>(e)) { t->pos[0] = ed.view.target.x; t->pos[1] = ed.view.target.y - 0.5f; t->pos[2] = ed.view.target.z; }
  ed.selected = e;
}

inline void processImports(Editor& ed) {
  std::vector<fs::path> q;
  { std::lock_guard lk(importMutex()); q.swap(importQueue()); }
  if (!q.empty()) touchAssets();
  for (auto& src : q) {
    // O projeto guarda caminhos em ANSI: nome que nao cabe nele nao poderia ser aberto depois.
    try { (void)src.string(); } catch (const std::exception&) {
      ed.statusLine = "Import failed: the file path has characters this system cannot use. Rename it and try again."; tool::logError(ed.statusLine); continue;
    }
    std::string err;
    const fs::path dst = ed.project.importFile(src, ed.project.root / ui().folder, &err);
    if (dst.empty()) { ed.statusLine = "Import failed: " + err; tool::logError(ed.statusLine); continue; }
    const std::string rel = ed.project.relative(dst);
    ed.statusLine = "Imported: " + rel; tool::logInfo(ed.statusLine);
    const AssetKind k = kindOf(dst, false);
    if (k == AssetKind::Model || k == AssetKind::Audio) ed.assignAsset(rel);
    if (k == AssetKind::Image && ed.spriteAssignImport) { ed.spriteAssignImport = false; ed.assignSpriteImage(rel); }   // Sprite Editor: Import / arquivo solto
    ui().selected = rel;
  }
}


} // namespace editor
