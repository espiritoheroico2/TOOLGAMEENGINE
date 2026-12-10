// Estado e pedidos do host da janela Assets: importacao, renomear, apagar, cenas e fila de importacao.
// O desenho e a janela SpriteUI: assets_spriteui.hpp. Regras puras: assets_model.hpp. Eventos: assets_sprite_panel.hpp.
#pragma once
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
inline std::vector<std::string>& importQueue() { static std::vector<std::string> q; return q; }
inline void queueImport(const std::string& path) { std::lock_guard lk(importMutex()); importQueue().push_back(path); }

struct AssetsUi {
  std::string folder = "Assets";   // pasta atual, relativa ao projeto
  std::string selected;            // caminho relativo do item selecionado (a janela Assets em SpriteUI escreve aqui)
};
inline AssetsUi& ui() { static AssetsUi u; return u; }

// Revisao da pasta Assets: cada operacao de arquivo chama touchAssets(), e os caches recarregam.
inline unsigned& assetsRevision() { static unsigned r = 0; return r; }
inline void touchAssets() { ++assetsRevision(); }

inline const char* kindLabel(AssetKind k) {
  switch (k) {
    case AssetKind::Folder: return "Folder"; case AssetKind::Model: return "Model"; case AssetKind::Audio: return "Audio";
    case AssetKind::Scene: return "Scene"; case AssetKind::Image: return "Image"; case AssetKind::Text: return "Text"; default: return "File";
  }
}

// Troca "antigo" por "novo" (arquivo ou prefixo de pasta) em todo texto de cena guardado em disco e na cena aberta.
inline void updateReferences(Editor& ed, const std::string& oldRel, const std::string& newRel) {
  auto fix = [&](std::string& s) {
    if (s == oldRel) s = newRel;
    else if (s.size() > oldRel.size() && s.compare(0, oldRel.size(), oldRel) == 0 && s[oldRel.size()] == '/') s = newRel + s.substr(oldRel.size());
  };
  ed.scene.world().each<MeshRenderer>([&](tool::Entity, MeshRenderer& m) { std::string s = m.modelPath(); fix(s); m.setModelPath(s); });
  ed.scene.world().each<AudioSource>([&](tool::Entity, AudioSource& a) { std::string s = a.clip; fix(s); ser::copyStr(a.clip, sizeof a.clip, s); });
  for (auto& a : ed.sceneInfo.assets) fix(a);
  // outras cenas (texto): troca "<antigo>" e "<antigo>/..." entre aspas
  for (auto& name : ed.project.listScenes()) {
    if (name == ed.sceneInfo.name) continue;
    const fs::path p = ed.project.scenePath(name); std::string text;
    if (!readTextFile(p, text)) continue;
    auto replaceAll = [&](const std::string& from, const std::string& to) { size_t pos = 0; bool ch = false; while ((pos = text.find(from, pos)) != std::string::npos) { text.replace(pos, from.size(), to); pos += to.size(); ch = true; } return ch; };
    bool changed = replaceAll("\"" + oldRel + "\"", "\"" + newRel + "\"");
    changed = replaceAll("\"" + oldRel + "/", "\"" + newRel + "/") || changed;
    if (changed) writeTextFile(p, text);
  }
  ed.lib.clear();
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
  touchAssets();
  const std::string nr = ed.project.relative(newp);
  updateReferences(ed, relOld, nr);
  ed.saveScene();
  ed.statusLine = "Renamed to " + nr;
  return "";
}

// Apaga um arquivo/pasta de Project/Assets ou Project/Materials (nunca a pasta raiz). Retorna "" se deu certo, senao o erro.
inline std::string deleteAsset(Editor& ed, const std::string& rel) {
  const fs::path p = ed.project.resolve(rel);
  if (p.empty() || !insideAssets(ed, p) || rel == "Assets" || rel == "Materials") return "Path outside the Assets/Materials folder";
  std::error_code ec;
  const bool wasDir = fs::is_directory(p, ec);
  // Windows nao apaga arquivo somente-leitura, e antivirus ou indexador seguram o arquivo por instantes:
  // tira o atributo de leitura e tenta de novo com uma pausa curta antes de desistir.
  for (int tentativa = 0; tentativa < 4 && fs::exists(p, ec); ++tentativa) {
    if (tentativa > 0) std::this_thread::sleep_for(std::chrono::milliseconds(80 * tentativa));
    std::error_code pec;
    if (wasDir) {
      for (auto it = fs::recursive_directory_iterator(p, pec); !pec && it != fs::recursive_directory_iterator(); it.increment(pec))
        fs::permissions(it->path(), fs::perms::owner_write, fs::perm_options::add, pec);
    }
    fs::permissions(p, fs::perms::owner_write, fs::perm_options::add, pec);
    ec.clear();
    fs::remove_all(p, ec);
  }
  touchAssets();
  // Invalida apenas o arquivo apagado (evita travar a engine recarregando todos os assets/texturas da GPU).
  if (wasDir) ed.lib.clear();
  else ed.lib.invalidate(rel);
  if (fs::exists(p, ec)) return "Delete failed: '" + rel + "' is still in use or protected" + (ec ? " (" + ec.message() + ")" : std::string());
  ed.statusLine = "Deleted " + rel;
  return "";
}

inline void instantiateAsset(Editor& ed, const std::string& rel, bool atTarget = true) {
  const AssetKind k = kindOf(rel, false);
  tool::Entity e;
  if (k == AssetKind::Model) e = ed.makeModel(rel);
  else if (k == AssetKind::Audio) { e = ed.makeAudio(rel); ed.assignAsset(rel); }
  else return;
  if (atTarget) if (auto* t = ed.scene.world().get<Transform>(e)) { t->pos[0] = ed.target.x; t->pos[1] = ed.target.y - 0.5f; t->pos[2] = ed.target.z; }
  ed.selected = e;
}

inline void processImports(Editor& ed) {
  std::vector<std::string> q;
  { std::lock_guard lk(importMutex()); q.swap(importQueue()); }
  if (!q.empty()) touchAssets();
  for (auto& src : q) {
    std::string err;
    const fs::path dst = ed.project.importFile(src, ed.project.root / ui().folder, &err);
    if (dst.empty()) { ed.statusLine = "Import failed: " + err; tool::logError(ed.statusLine); continue; }
    const std::string rel = ed.project.relative(dst);
    ed.statusLine = "Imported: " + rel; tool::logInfo(ed.statusLine);
    const AssetKind k = kindOf(dst, false);
    if (k == AssetKind::Model || k == AssetKind::Audio) ed.assignAsset(rel);
    if (k == AssetKind::Image && ed.spriteAssignImport) { ed.spriteAssignImport = false; ed.assignSpriteImage(rel); }   // Sprite Editor: Import / arquivo solto
    // NTBC: com "Compress textures on import" ligado, a imagem entra na fila de compressao em segundo plano (ver ntbc_import.hpp).
    if (k == AssetKind::Image && ed.projSettings.ntbc.compressOnImport && ntbc_import::isCompressibleImage(dst)) ntbc_import::enqueue({dst});
    ui().selected = rel;
  }
}


} // namespace editor
