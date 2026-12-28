// ToolEngine Editor - EXPORTAR o jogo para uma pasta pronta para rodar (Windows x64 e Linux x64).
//
// O que sai na pasta <Produto>-win64 (ou -linux64):
//   <Produto>.exe (ou <Produto>)   copia do proprio editor; com --player abre o jogo sem a interface de edicao
//   *.dll                          bibliotecas que estiverem ao lado do editor (SDL3 etc.)
//   assets/                        shaders, idiomas e temas que a engine carrega do disco
//   Data/Project/                  cenas, objetos, scripts e mapa de botoes em texto (JSON): pode ser editado
//   Data/Scripts/                  os scripts da cena ja compilados: o jogo roda em PC sem Visual Studio
//   export.json                    dados do "Editor info" + tamanho do pacote (e o marcador desta pasta)
//   Play.bat / play.sh             atalho para abrir o jogo
//
// SEGURANCA: a pasta de saida so e apagada se tiver export.json (nao apaga pastas do usuario por engano).
#pragma once
#include "project.hpp"
#include "project_settings.hpp"
#include "script_compiler.hpp"

#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <fstream>
#include <string>
#include <vector>
#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

namespace editor {
namespace xp {

struct Result { bool ok = false; fs::path folder; std::string err; uintmax_t bytes = 0; size_t files = 0, compressed = 0; };

struct ExportProgress {
  std::atomic<bool> cancel{false};
  std::atomic<std::size_t> done{0};
  std::atomic<std::size_t> total{0};
};

inline char translitLatin1(unsigned char b) {
  if (b >= 0xC0 && b <= 0xC5) return 'A';
  if (b == 0xC7) return 'C';
  if (b >= 0xC8 && b <= 0xCB) return 'E';
  if (b >= 0xCC && b <= 0xCF) return 'I';
  if (b == 0xD1) return 'N';
  if (b >= 0xD2 && b <= 0xD6) return 'O';
  if (b >= 0xD9 && b <= 0xDC) return 'U';
  if (b >= 0xE0 && b <= 0xE5) return 'a';
  if (b == 0xE7) return 'c';
  if (b >= 0xE8 && b <= 0xEB) return 'e';
  if (b >= 0xEC && b <= 0xEF) return 'i';
  if (b == 0xF1) return 'n';
  if (b >= 0xF2 && b <= 0xF6) return 'o';
  if (b >= 0xF9 && b <= 0xFC) return 'u';
  return 0;
}

// Nome seguro para arquivo e pasta: letras (com transliteracao de acentos UTF-8 comuns), numeros, espaco, "-" e "_".
inline std::string baseName(const std::string& product) {
  std::string out;
  for (size_t i = 0; i < product.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(product[i]);
    if ((c < 128 && std::isalnum(c)) || c == '-' || c == '_' || c == ' ') out += static_cast<char>(c);
    else if (c == 0xC3 && i + 1 < product.size()) {
      const char t = translitLatin1(static_cast<unsigned char>(product[++i] + 0x40));
      if (t) out += t;
    }
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  if (out.size() > 40) out.resize(40);
  return out.empty() ? std::string("Game") : out;
}

inline bool skipEntry(const fs::path& p) {
  const std::string n = p.filename().string();
  return n.empty() || n[0] == '.' || (n.size() > 4 && n.substr(n.size() - 4) == ".bak");
}

// Copia uma arvore inteira. Conta bytes e arquivos. Ignora entradas ocultas e *.bak.
inline bool copyTree(const fs::path& from, const fs::path& to, std::string& err, uintmax_t& bytes, size_t& files,
                     ExportProgress* prog = nullptr) {
  std::error_code ec;
  if (!fs::exists(from, ec)) return true; // pasta ausente = nada a copiar
  fs::create_directories(to, ec);
  for (fs::recursive_directory_iterator it(from, ec), end; !ec && it != end; it.increment(ec)) {
    if (prog && prog->cancel.load(std::memory_order_relaxed)) { err = "Export cancelled."; return false; }
    if (skipEntry(it->path())) { if (it->is_directory(ec)) it.disable_recursion_pending(); continue; }
    const fs::path dst = to / fs::relative(it->path(), from, ec);
    if (it->is_directory(ec)) { fs::create_directories(dst, ec); continue; }
    if (!it->is_regular_file(ec)) continue;
    if (prog) prog->total.fetch_add(1, std::memory_order_relaxed);
    fs::copy_file(it->path(), dst, fs::copy_options::overwrite_existing, ec);
    if (ec) { err = "Could not copy " + it->path().filename().string(); return false; }
    bytes += fs::file_size(dst, ec); ++files;
    if (prog) prog->done.fetch_add(1, std::memory_order_relaxed);
  }
  if (ec) { err = "Could not read " + from.filename().string(); return false; }
  return true;
}

inline std::string resolvedExeBaseName(const ProjectSettings& s) {
  const std::string raw = s.exportPreset.exeName[0] != '\0' ? std::string(s.exportPreset.exeName) : s.projectName;
  return baseName(raw);
}

inline bool isSafeRelIconPath(const std::string& p) {
  if (p.empty() || p.size() > 160) return false;
  if (p[0] == '/' || p[0] == '\\' || p.find(':') != std::string::npos) return false;
  const fs::path rel = fs::path(p).lexically_normal();
  if (rel.is_absolute()) return false;
  for (const auto& part : rel) {
    if (part == "..") return false;
  }
  return true;
}

#if defined(_WIN32)
inline bool embedWindowsIco(const fs::path& exePath, const fs::path& icoPath) {
  std::ifstream in(icoPath, std::ios::binary);
  if (!in) return false;
  const std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  if (data.size() < 6) return false;
  const std::uint16_t type = static_cast<std::uint16_t>(data[2] | (data[3] << 8));
  const std::uint16_t count = static_cast<std::uint16_t>(data[4] | (data[5] << 8));
  if (type != 1 || count == 0 || data.size() < 6u + static_cast<std::size_t>(count) * 16u) return false;
  HANDLE hRes = BeginUpdateResourceW(exePath.wstring().c_str(), FALSE);
  if (!hRes) return false;
  std::vector<std::uint8_t> grp(6u + static_cast<std::size_t>(count) * 14u, 0u);
  std::memcpy(grp.data(), data.data(), 6);
  bool ok = true;
  for (std::uint16_t i = 0; i < count && ok; ++i) {
    const std::size_t srcOff = 6u + static_cast<std::size_t>(i) * 16u;
    const std::size_t dstOff = 6u + static_cast<std::size_t>(i) * 14u;
    std::memcpy(grp.data() + dstOff, data.data() + srcOff, 12);
    const std::uint16_t iconId = static_cast<std::uint16_t>(i + 1u);
    grp[dstOff + 12] = static_cast<std::uint8_t>(iconId & 0xFFu);
    grp[dstOff + 13] = static_cast<std::uint8_t>((iconId >> 8) & 0xFFu);
    std::uint32_t bytesInRes = 0, imgOff = 0;
    std::memcpy(&bytesInRes, data.data() + srcOff + 8, 4);
    std::memcpy(&imgOff, data.data() + srcOff + 12, 4);
    if (static_cast<std::uint64_t>(imgOff) + bytesInRes > data.size() || bytesInRes == 0) { ok = false; break; }
    ok = UpdateResourceW(hRes, MAKEINTRESOURCEW(3), MAKEINTRESOURCEW(iconId), 0,
                         const_cast<std::uint8_t*>(data.data() + imgOff), bytesInRes) != FALSE;
  }
  if (ok) {
    ok = UpdateResourceW(hRes, MAKEINTRESOURCEW(14), MAKEINTRESOURCEW(1), 0,
                         grp.data(), static_cast<DWORD>(grp.size())) != FALSE;
  }
  return EndUpdateResourceW(hRes, ok ? FALSE : TRUE) != FALSE && ok;
}
#endif

inline void applyExportIcon(const Project& proj, const ProjectSettings& s, const fs::path& folder,
                            const fs::path& outExe, bool win) {
  const std::string rel(s.exportPreset.iconPath);
  if (rel.empty()) return;
  if (!isSafeRelIconPath(rel)) {
    tool::logWarn("TOOL-W080: Application icon path must stay inside the project folder.");
    return;
  }
  std::error_code ec;
  const fs::path src = proj.root / rel;
  if (!fs::is_regular_file(src, ec)) {
    tool::logWarn("TOOL-W080: Application icon file not found: " + rel);
    return;
  }
  std::string ext = src.extension().string();
  for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  fs::copy_file(src, folder / ("app_icon" + ext), fs::copy_options::overwrite_existing, ec);
  if (ec) tool::logWarn("TOOL-W080: Could not copy application icon to export folder.");
#if defined(_WIN32)
  if (win && ext == ".ico" && !embedWindowsIco(outExe, src)) {
    tool::logWarn("TOOL-W080: Could not embed .ico into exported executable; icon copied next to binary.");
  }
#else
  (void)outExe;
  (void)win;
#endif
}

inline bool writeExportLaunchersAndManifest(const ProjectSettings& s, int platform, const fs::path& folder,
                                            const std::string& exeName, bool win, Result& r) {
  std::error_code ec;
  if (win) {
    if (!writeTextFile(folder / "Play.bat", "@echo off\r\ncd /d \"%~dp0\"\r\nstart \"\" \"" + exeName + "\" --player\r\n")) {
      r.err = "Could not write Play.bat."; return false;
    }
  } else {
    if (!writeTextFile(folder / "play.sh", "#!/bin/sh\ncd \"$(dirname \"$0\")\" || exit 1\nexec \"./" + exeName + "\" --player\n")) {
      r.err = "Could not write play.sh."; return false;
    }
    fs::permissions(folder / "play.sh", fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec | fs::perms::others_read | fs::perms::others_exec, ec);
  }
  const std::time_t now = std::time(nullptr);
  std::tm tmNow{};
#if defined(_WIN32)
  localtime_s(&tmNow, &now);
#else
  localtime_r(&now, &tmNow);
#endif
  char stamp[32]; std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M", &tmNow);
  tool::Json j = tool::Json::object();
  j.set("product", s.projectName); j.set("creator", s.author); j.set("studio", s.info.studio);
  j.set("country", s.info.country); j.set("city", s.info.city); j.set("version", s.info.version);
  j.set("description", s.info.description); j.set("copyright", s.copyrightText(tmNow.tm_year + 1900));
  j.set("website", s.info.website); j.set("platform", std::string(kExportPlatforms[static_cast<size_t>(platform)]));
  j.set("executable", exeName); j.set("exportedAt", std::string(stamp));
  j.set("files", static_cast<double>(r.files)); j.set("bytes", static_cast<double>(r.bytes));
  if (!writeTextFile(folder / "export.json", j.dump())) { r.err = "Could not write export.json."; return false; }
  return true;
}

// Exporta. `editorDir` = pasta onde estao o executavel do editor, assets/ e as DLLs. `outRoot` = pasta de saida.
// `scripts` = textos dos scripts das cenas (sceneScriptSources). Nao toca no editor: roda em outra thread (ExportJob).
// Falha (sem criar nada) se as informacoes do "Editor info" estiverem incompletas ou a plataforma nao existir aqui.
inline Result exportGame(const Project& proj, const ProjectSettings& s, int platform, const fs::path& editorDir,
                         const std::string& editorExe, const fs::path& outRoot, const std::vector<std::string>& scripts = {},
                         ExportProgress* prog = nullptr) {
  Result r;
  if (platform < 0 || platform >= static_cast<int>(kExportPlatforms.size()) || !platformAvailable(platform)) { r.err = "This platform is not available in this build."; return r; }
  if (const auto miss = s.missingInfo(); !miss.empty()) {
    r.err = "Fill in the Editor info first:";
    for (auto& m : miss) r.err += " " + m + ";";
    return r;
  }
  const bool win = platform == 0;
  const std::string base = resolvedExeBaseName(s);
  const std::string suffix = win ? "-win64" : "-linux64";
  const fs::path folder = outRoot / (base + suffix);
  r.folder = folder;
  std::error_code ec;
  if (fs::exists(folder, ec)) {
    if (!fs::exists(folder / "export.json", ec)) { r.err = "The output folder exists and is not an export: " + folder.string(); return r; }
    fs::remove_all(folder, ec);
    if (ec) { r.err = "Could not replace the previous export."; return r; }
  }
  fs::create_directories(folder, ec);
  if (ec) { r.err = "Could not create the output folder."; return r; }

  const fs::path src = editorDir / editorExe;
  if (!fs::exists(src, ec)) { r.err = "Editor executable not found: " + src.string(); return r; }
  const std::string exeName = win ? base + ".exe" : base;
  const fs::path outExe = folder / exeName;
  fs::copy_file(src, outExe, fs::copy_options::overwrite_existing, ec);
  if (ec) { r.err = "Could not copy the executable."; return r; }
  if (!win) fs::permissions(outExe, fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec | fs::perms::others_read | fs::perms::others_exec, ec);
  if (win) { // DLLs ao lado do editor (SDL3 e o que mais o build tiver copiado)
    for (fs::directory_iterator it(editorDir, ec), end; !ec && it != end; it.increment(ec)) {
      if (it->is_regular_file(ec) && it->path().extension() == ".dll") {
        fs::copy_file(it->path(), folder / it->path().filename(), fs::copy_options::overwrite_existing, ec);
        if (ec) { r.err = "Could not copy DLL " + it->path().filename().string() + "."; return r; }
      }
    }
    if (ec) { r.err = "Could not enumerate DLLs in editor directory."; return r; }
  }
  if (!copyTree(editorDir / "assets", folder / "assets", r.err, r.bytes, r.files, prog)) return r;
  if (!copyTree(proj.root, folder / "Data" / "Project", r.err, r.bytes, r.files, prog)) return r;
  if (prog && prog->cancel.load(std::memory_order_relaxed)) { r.err = "Export cancelled."; return r; }
  if (win && !native_script_detail::packScripts(scripts, folder / "Data" / "Scripts", r.err)) return r;
  {
    ProjectSettings out = s;
    Project packed; packed.root = folder / "Data" / "Project";
    out.textureMode = !s.exportPreset.compressAssets ? texture_cache::Mode::Off
                    : s.textureMode == texture_cache::Mode::Off ? texture_cache::Mode::Quality : s.textureMode;
    bool ok = true;
    if (out.textureMode != texture_cache::Mode::Off) r.compressed = texture_cache::package(proj.root, packed.root, out.textureMode, ok);
    if (!ok || !out.save(packed)) { r.err = "Could not write the compressed textures."; return r; }
  }
  applyExportIcon(proj, s, folder, outExe, win);
  if (!writeExportLaunchersAndManifest(s, platform, folder, exeName, win, r)) return r;
  r.ok = true;
  return r;
}

} // namespace xp
} // namespace editor
