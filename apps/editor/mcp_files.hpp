// ToolEngine Editor - motor puro de arquivos do projeto para o agente MCP (sem SDL, sem Editor).
//
// Confinamento na raiz do projeto, allowlist de extensoes, bloqueio de binarios e nomes reservados,
// gravacao atomica, lixeira em .tool_trash/ e pilha de desfazer (FileUndoStack).
#pragma once

#include "console_cmd.hpp"
#include "project_paths.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace editor::mcp_files {

namespace fs = std::filesystem;

// Mesmo teto de script.hpp (kMaxScriptBytes = 256 KB), sem puxar project.hpp/SDL.
inline constexpr std::size_t kMaxFileBytes = 256u << 10;
inline constexpr std::size_t kBinaryProbeBytes = 4096;
inline constexpr std::size_t kMaxUndoSteps = 50;
inline constexpr std::size_t kMaxUndoBytes = 8u << 20;

struct ListEntry {
  std::string rel;
  bool isDir = false;
  std::uint64_t bytes = 0;
  std::string ext;
};

struct FileResult {
  bool ok = true;
  std::string code = "ok";   // ok, denied, exists, not_found, too_large, ambiguous, no_match, binary, invalid_arg, io_error
  std::string message;
  std::string path;
  std::string from;
  std::string to;
  std::string trashPath;
  std::string content;
  std::size_t bytes = 0;
  std::size_t totalLines = 0;
  std::size_t startLine = 0;
  std::size_t endLine = 0;
  std::size_t replacements = 0;
  bool created = false;
  std::string dir;
  std::vector<ListEntry> entries;
  std::string dataJson = "null";
};

namespace detail {

inline std::string toLowerAscii(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

inline std::string normalizeSlashes(std::string s) {
  for (char& c : s) {
    if (c == '\\') c = '/';
  }
  return s;
}

inline FileResult fail(std::string code, std::string msg, std::string path = {}) {
  FileResult r;
  r.ok = false;
  r.code = std::move(code);
  r.message = std::move(msg);
  r.path = std::move(path);
  return r;
}

inline bool isReservedWinName(std::string_view segment) {
  if (segment.empty()) return false;
  // Windows ignora a extensao em nomes de dispositivo (ex.: CON.txt ainda e reservado).
  const std::size_t dot = segment.find('.');
  const std::string stem = toLowerAscii(dot == std::string_view::npos ? segment : segment.substr(0, dot));
  if (stem == "con" || stem == "prn" || stem == "aux" || stem == "nul") return true;
  if (stem.size() == 4 && (stem.compare(0, 3, "com") == 0 || stem.compare(0, 3, "lpt") == 0)) {
    return stem[3] >= '1' && stem[3] <= '9';
  }
  return false;
}

inline bool hasBadSegmentChars(std::string_view segment) {
  if (segment.empty()) return false;
  if (segment.back() == ' ' || segment.back() == '.') {
    if (segment != "." && segment != "..") return true;
  }
  for (char ch : segment) {
    const unsigned char uc = static_cast<unsigned char>(ch);
    if (uc < 0x20) return true;
    switch (ch) {
      case '<':
      case '>':
      case ':':
      case '"':
      case '|':
      case '?':
      case '*':
        return true;
      default:
        break;
    }
  }
  return false;
}

inline bool isReparsePoint(const fs::path& p) {
#ifdef _WIN32
  const DWORD attrs = GetFileAttributesW(p.c_str());
  if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
    return true;
  }
#endif
  std::error_code ec;
  const fs::file_status st = fs::symlink_status(p, ec);
  return !ec && fs::is_symlink(st);
}

inline std::string lowerExt(const fs::path& p) {
  return toLowerAscii(p.extension().string());
}

inline bool isAllowedExt(const fs::path& p) {
  const std::string ext = lowerExt(p);
  static constexpr const char* kAllow[] = {
      ".cpp", ".cc", ".hpp", ".h", ".inl", ".js",
      ".hlsl", ".glsl", ".vert", ".frag", ".comp",
      ".json", ".txt", ".md", ".csv", ".ini", ".cfg"
  };
  for (const char* a : kAllow) {
    if (ext == a) return true;
  }
  return false;
}

inline bool hasNullInProbe(std::string_view data) {
  const std::size_t n = std::min(data.size(), kBinaryProbeBytes);
  return data.substr(0, n).find('\0') != std::string_view::npos;
}

inline bool readFileExact(const fs::path& abs, std::string& out, std::string& errCode, std::string& errMsg) {
  std::error_code ec;
  if (!fs::exists(abs, ec) || ec) {
    errCode = "not_found";
    errMsg = "arquivo nao encontrado";
    return false;
  }
  if (!fs::is_regular_file(abs, ec) || ec) {
    errCode = "denied";
    errMsg = "caminho nao e um arquivo regular";
    return false;
  }
  const std::uintmax_t sz = fs::file_size(abs, ec);
  if (ec) {
    errCode = "io_error";
    errMsg = "falha ao consultar tamanho do arquivo";
    return false;
  }
  if (sz > kMaxFileBytes) {
    errCode = "too_large";
    errMsg = "arquivo excede o limite de 256 KB";
    return false;
  }
  std::ifstream in(abs, std::ios::binary);
  if (!in) {
    errCode = "io_error";
    errMsg = "falha ao abrir arquivo para leitura";
    return false;
  }
  out.resize(static_cast<std::size_t>(sz));
  if (sz > 0 && !in.read(out.data(), static_cast<std::streamsize>(sz))) {
    errCode = "io_error";
    errMsg = "falha ao ler conteudo do arquivo";
    return false;
  }
  if (hasNullInProbe(out)) {
    out.clear();
    errCode = "binary";
    errMsg = "arquivo binario nao e permitido";
    return false;
  }
  return true;
}

inline bool atomicWriteFile(const fs::path& abs, std::string_view content, std::string& errMsg) {
  static std::atomic<std::uint64_t> sSeq{0};
  const std::uint64_t seq = sSeq.fetch_add(1, std::memory_order_relaxed);
  const fs::path tmp = abs.parent_path() / (abs.filename().string() + ".tmp." + std::to_string(seq));
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) {
      errMsg = "falha ao criar arquivo temporario";
      return false;
    }
    if (!content.empty()) {
      out.write(content.data(), static_cast<std::streamsize>(content.size()));
    }
    out.flush();
    if (!out) {
      out.close();
      std::error_code rmEc;
      fs::remove(tmp, rmEc);
      errMsg = "falha ao gravar arquivo temporario";
      return false;
    }
  }
  std::error_code ec;
  fs::rename(tmp, abs, ec);
  if (ec) {
    std::error_code rmEc;
    fs::remove(tmp, rmEc);
    errMsg = "falha ao substituir arquivo de destino";
    return false;
  }
  return true;
}

inline bool resolveConfined(const fs::path& root, const std::string& rel, fs::path& outAbs,
                            std::string& outNormRel, bool requireAllowlistExt,
                            std::string& errCode, std::string& errMsg) {
  if (rel.empty()) {
    errCode = "denied";
    errMsg = "caminho vazio";
    return false;
  }
  const fs::path resolved = projpath::resolveInside(root, rel);
  if (resolved.empty()) {
    errCode = "denied";
    errMsg = "caminho fora da raiz do projeto";
    return false;
  }
  const fs::path lex = projpath::lexicalRelative(rel);
  if (lex.empty()) {
    errCode = "denied";
    errMsg = "caminho relativo invalido";
    return false;
  }

  // Bloqueia .git, .tool_trash, nomes reservados e reparse points/junctions em cada segmento.
  std::error_code ec;
  const fs::path canonRoot = fs::weakly_canonical(root, ec);
  if (ec || canonRoot.empty()) {
    errCode = "denied";
    errMsg = "raiz do projeto invalida";
    return false;
  }
  fs::path cur = canonRoot;
  bool first = true;
  for (const auto& part : lex) {
    const std::string s = part.string();
    if (s == ".") continue;
    const std::string low = toLowerAscii(s);
    if (low == ".git" || (first && low == ".tool_trash")) {
      errCode = "denied";
      errMsg = "pasta protegida nao pode ser acessada";
      return false;
    }
    first = false;
    if (hasBadSegmentChars(s) || isReservedWinName(s)) {
      errCode = "denied";
      errMsg = "nome de arquivo reservado ou invalido";
      return false;
    }
    cur /= part;
    if (isReparsePoint(cur)) {
      errCode = "denied";
      errMsg = "reparse point ou junction nao e permitido";
      return false;
    }
  }

  if (requireAllowlistExt && !isAllowedExt(lex)) {
    errCode = "denied";
    errMsg = "extensao de arquivo nao permitida";
    return false;
  }

  outAbs = resolved;
  outNormRel = normalizeSlashes(lex.generic_string());
  return true;
}

inline bool detectCrlf(std::string_view text) {
  std::size_t crlf = 0;
  std::size_t lfOnly = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '\n') {
      if (i > 0 && text[i - 1] == '\r') ++crlf;
      else ++lfOnly;
    }
  }
  return crlf > 0 && crlf >= lfOnly;
}

inline std::string normalizeLineEndings(std::string_view text, bool useCrlf) {
  std::string out;
  out.reserve(text.size() + 16);
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '\r') {
      if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
      if (useCrlf) out += "\r\n";
      else out.push_back('\n');
    } else if (text[i] == '\n') {
      if (useCrlf) out += "\r\n";
      else out.push_back('\n');
    } else {
      out.push_back(text[i]);
    }
  }
  return out;
}

inline std::string timestampNow() {
  const std::time_t t = std::time(nullptr);
  std::tm tm{};
#ifdef _WIN32
  localtime_s(&tm, &t);
#else
  localtime_r(&t, &tm);
#endif
  char buf[32]{};
  std::snprintf(buf, sizeof(buf), "%04d%02d%02d_%02d%02d%02d",
                tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                tm.tm_hour, tm.tm_min, tm.tm_sec);
  return buf;
}

inline bool isIgnoredDirName(std::string_view name) {
  const std::string low = toLowerAscii(name);
  return low == ".git" || low == ".tool_trash" || low == ".cache" || low == "build";
}

}  // namespace detail

struct FileUndoEntry {
  enum class Op : std::uint8_t { Create, Edit, Rename, Trash };
  Op op = Op::Edit;
  std::string relPath;
  std::string fromRel;     // Rename: origem original
  std::string trashRel;    // Trash: caminho relativo dentro de .tool_trash
  std::string oldContent;  // Edit (ou Create com overwrite)
  bool existedBefore = false;

  std::size_t byteCost() const {
    return relPath.size() + fromRel.size() + trashRel.size() + oldContent.size();
  }
};

class FileUndoStack {
 public:
  void push(FileUndoEntry entry) {
    const std::size_t cost = entry.byteCost();
    if (cost > kMaxUndoBytes) return;
    while (!entries_.empty() &&
           (entries_.size() >= kMaxUndoSteps || totalBytes_ + cost > kMaxUndoBytes)) {
      totalBytes_ -= entries_.front().byteCost();
      entries_.pop_front();
    }
    totalBytes_ += cost;
    entries_.push_back(std::move(entry));
  }

  void clear() {
    entries_.clear();
    totalBytes_ = 0;
  }

  std::size_t size() const { return entries_.size(); }
  std::size_t totalBytes() const { return totalBytes_; }

  FileResult undo(const fs::path& root) {
    if (entries_.empty()) {
      return detail::fail("not_found", "pilha de desfazer vazia");
    }
    FileUndoEntry e = std::move(entries_.back());
    totalBytes_ -= e.byteCost();
    entries_.pop_back();

    std::string errCode, errMsg;
    fs::path abs;
    std::string normRel;
    if (!detail::resolveConfined(root, e.relPath, abs, normRel, false, errCode, errMsg)) {
      return detail::fail(errCode, errMsg, e.relPath);
    }

    std::error_code ec;
    switch (e.op) {
      case FileUndoEntry::Op::Create: {
        if (!e.existedBefore) {
          if (fs::exists(abs, ec)) {
            fs::remove(abs, ec);
            if (ec) return detail::fail("io_error", "falha ao remover arquivo criado", normRel);
          }
        } else {
          fs::create_directories(abs.parent_path(), ec);
          if (!detail::atomicWriteFile(abs, e.oldContent, errMsg)) {
            return detail::fail("io_error", errMsg, normRel);
          }
        }
        break;
      }
      case FileUndoEntry::Op::Edit: {
        fs::create_directories(abs.parent_path(), ec);
        if (!detail::atomicWriteFile(abs, e.oldContent, errMsg)) {
          return detail::fail("io_error", errMsg, normRel);
        }
        break;
      }
      case FileUndoEntry::Op::Rename: {
        fs::path fromAbs;
        std::string fromNorm;
        if (!detail::resolveConfined(root, e.fromRel, fromAbs, fromNorm, false, errCode, errMsg)) {
          return detail::fail(errCode, errMsg, e.fromRel);
        }
        if (!fs::exists(abs, ec)) {
          return detail::fail("not_found", "arquivo renomeado nao existe mais", normRel);
        }
        if (fs::exists(fromAbs, ec)) {
          return detail::fail("exists", "destino original ja existe ao desfazer", fromNorm);
        }
        fs::create_directories(fromAbs.parent_path(), ec);
        fs::rename(abs, fromAbs, ec);
        if (ec) return detail::fail("io_error", "falha ao restaurar nome anterior", normRel);
        normRel = fromNorm;
        break;
      }
      case FileUndoEntry::Op::Trash: {
        const fs::path trashAbs = projpath::resolveInside(root, e.trashRel);
        if (trashAbs.empty() || detail::isReparsePoint(trashAbs)) {
          return detail::fail("denied", "caminho de lixeira invalido", e.trashRel);
        }
        if (!fs::exists(trashAbs, ec)) {
          return detail::fail("not_found", "arquivo na lixeira nao encontrado", e.trashRel);
        }
        if (fs::exists(abs, ec)) {
          return detail::fail("exists", "ja existe arquivo no caminho original", normRel);
        }
        fs::create_directories(abs.parent_path(), ec);
        fs::rename(trashAbs, abs, ec);
        if (ec) return detail::fail("io_error", "falha ao restaurar arquivo da lixeira", normRel);
        break;
      }
    }

    FileResult r;
    r.ok = true;
    r.code = "ok";
    r.path = normRel;
    r.message = "desfeito";
    r.dataJson = "{\"reverted\":true,\"path\":\"" + console_cmd::jsonEscape(normRel) + "\"}";
    return r;
  }

 private:
  std::deque<FileUndoEntry> entries_;
  std::size_t totalBytes_ = 0;
};

inline FileResult listFiles(const fs::path& root, const std::string& dir = "",
                            const std::string& extFilter = "", bool recursive = true,
                            std::size_t maxEntries = 200) {
  std::string errCode, errMsg;
  fs::path startAbs = root;
  std::string normDir;
  if (!dir.empty() && dir != ".") {
    if (!detail::resolveConfined(root, dir, startAbs, normDir, false, errCode, errMsg)) {
      return detail::fail(errCode, errMsg, dir);
    }
  } else {
    if (detail::isReparsePoint(root)) {
      return detail::fail("denied", "raiz do projeto e reparse point");
    }
  }

  std::error_code ec;
  if (!fs::exists(startAbs, ec) || !fs::is_directory(startAbs, ec)) {
    return detail::fail("not_found", "diretorio nao encontrado", normDir);
  }

  maxEntries = std::clamp<std::size_t>(maxEntries, 1, 1000);
  std::string extWanted = detail::toLowerAscii(extFilter);
  if (!extWanted.empty() && extWanted[0] != '.') extWanted.insert(extWanted.begin(), '.');

  std::vector<ListEntry> entries;
  auto pushEntry = [&](const fs::directory_entry& de) {
    if (entries.size() >= maxEntries) return;
    if (detail::isReparsePoint(de.path())) return;
    const std::string fname = de.path().filename().string();
    if (detail::isIgnoredDirName(fname)) return;

    std::error_code itemEc;
    const bool isDir = de.is_directory(itemEc);
    if (itemEc) return;
    const std::string ext = isDir ? std::string() : detail::lowerExt(de.path());
    if (!extWanted.empty() && (isDir || ext != extWanted)) return;

    const fs::path rel = fs::relative(de.path(), root, itemEc);
    if (itemEc) return;

    ListEntry e;
    e.rel = detail::normalizeSlashes(rel.generic_string());
    e.isDir = isDir;
    e.ext = ext;
    if (!isDir) {
      const std::uintmax_t sz = de.file_size(itemEc);
      e.bytes = itemEc ? 0 : static_cast<std::uint64_t>(sz);
    }
    entries.push_back(std::move(e));
  };

  if (recursive) {
    fs::recursive_directory_iterator it(startAbs, fs::directory_options::skip_permission_denied, ec);
    for (fs::recursive_directory_iterator end; it != end && entries.size() < maxEntries; it.increment(ec)) {
      if (ec) { ec.clear(); continue; }
      const std::string fname = it->path().filename().string();
      if (detail::isReparsePoint(it->path()) || detail::isIgnoredDirName(fname)) {
        if (it->is_directory(ec)) it.disable_recursion_pending();
        continue;
      }
      pushEntry(*it);
    }
  } else {
    fs::directory_iterator it(startAbs, fs::directory_options::skip_permission_denied, ec);
    for (fs::directory_iterator end; it != end && entries.size() < maxEntries; it.increment(ec)) {
      if (ec) { ec.clear(); continue; }
      pushEntry(*it);
    }
  }

  std::sort(entries.begin(), entries.end(), [](const ListEntry& a, const ListEntry& b) {
    return a.rel < b.rel;
  });

  FileResult r;
  r.ok = true;
  r.code = "ok";
  r.dir = normDir;
  r.entries = std::move(entries);

  std::string j = "{\"dir\":\"" + console_cmd::jsonEscape(r.dir) + "\",\"entries\":[";
  for (std::size_t i = 0; i < r.entries.size(); ++i) {
    if (i > 0) j += ',';
    const auto& e = r.entries[i];
    j += "{\"rel\":\"" + console_cmd::jsonEscape(e.rel) + "\""
         ",\"isDir\":" + (e.isDir ? "true" : "false") +
         ",\"bytes\":" + std::to_string(e.bytes) +
         ",\"ext\":\"" + console_cmd::jsonEscape(e.ext) + "\"}";
  }
  j += "]}";
  r.dataJson = std::move(j);
  return r;
}

inline FileResult readFile(const fs::path& root, const std::string& relPath,
                           std::optional<std::size_t> startLine = std::nullopt,
                           std::optional<std::size_t> endLine = std::nullopt) {
  std::string errCode, errMsg, normRel;
  fs::path abs;
  if (!detail::resolveConfined(root, relPath, abs, normRel, true, errCode, errMsg)) {
    return detail::fail(errCode, errMsg, relPath);
  }
  std::string raw;
  if (!detail::readFileExact(abs, raw, errCode, errMsg)) {
    return detail::fail(errCode, errMsg, normRel);
  }

  // Conta linhas totais e fatia se startLine/endLine foram informados.
  std::vector<std::string_view> lines;
  if (!raw.empty()) {
    std::size_t pos = 0;
    while (pos < raw.size()) {
      const std::size_t nl = raw.find('\n', pos);
      if (nl == std::string::npos) {
        lines.push_back(std::string_view(raw).substr(pos));
        break;
      }
      lines.push_back(std::string_view(raw).substr(pos, nl - pos + 1));
      pos = nl + 1;
    }
  }

  const std::size_t total = lines.size();
  const std::size_t sLine = startLine ? std::max<std::size_t>(1, *startLine) : 1;
  const std::size_t eLine = endLine ? std::min<std::size_t>(total, *endLine) : total;

  std::string sliced;
  if (!startLine && !endLine) {
    sliced = std::move(raw);
  } else if (sLine <= eLine && sLine <= total) {
    for (std::size_t i = sLine; i <= eLine; ++i) {
      sliced.append(lines[i - 1]);
    }
  }

  FileResult r;
  r.ok = true;
  r.code = "ok";
  r.path = normRel;
  r.totalLines = total;
  r.startLine = sLine;
  r.endLine = (sLine <= eLine && sLine <= total) ? eLine : 0;
  r.bytes = sliced.size();
  r.content = std::move(sliced);
  r.dataJson = "{\"path\":\"" + console_cmd::jsonEscape(r.path) + "\""
               ",\"totalLines\":" + std::to_string(r.totalLines) +
               ",\"startLine\":" + std::to_string(r.startLine) +
               ",\"endLine\":" + std::to_string(r.endLine) +
               ",\"bytes\":" + std::to_string(r.bytes) +
               ",\"content\":\"" + console_cmd::jsonEscape(r.content) + "\"}";
  return r;
}

inline FileResult createFile(const fs::path& root, const std::string& relPath,
                             const std::string& content, bool overwrite = false,
                             FileUndoStack* undo = nullptr) {
  std::string errCode, errMsg, normRel;
  fs::path abs;
  if (!detail::resolveConfined(root, relPath, abs, normRel, true, errCode, errMsg)) {
    return detail::fail(errCode, errMsg, relPath);
  }
  if (content.size() > kMaxFileBytes) {
    return detail::fail("too_large", "conteudo excede o limite de 256 KB", normRel);
  }
  if (detail::hasNullInProbe(content)) {
    return detail::fail("binary", "conteudo binario nao e permitido", normRel);
  }

  std::error_code ec;
  const bool existed = fs::exists(abs, ec);
  if (existed) {
    if (fs::is_directory(abs, ec)) {
      return detail::fail("denied", "destino e um diretorio", normRel);
    }
    if (!overwrite) {
      return detail::fail("exists", "arquivo ja existe", normRel);
    }
  }

  std::string prevContent;
  if (existed && undo != nullptr) {
    if (!detail::readFileExact(abs, prevContent, errCode, errMsg)) {
      return detail::fail(errCode, errMsg, normRel);
    }
  }

  fs::create_directories(abs.parent_path(), ec);
  if (ec) {
    return detail::fail("io_error", "falha ao criar diretorio pai", normRel);
  }
  if (!detail::atomicWriteFile(abs, content, errMsg)) {
    return detail::fail("io_error", errMsg, normRel);
  }

  if (undo != nullptr) {
    FileUndoEntry ue;
    ue.op = FileUndoEntry::Op::Create;
    ue.relPath = normRel;
    ue.existedBefore = existed;
    ue.oldContent = std::move(prevContent);
    undo->push(std::move(ue));
  }

  FileResult r;
  r.ok = true;
  r.code = "ok";
  r.path = normRel;
  r.bytes = content.size();
  r.created = !existed;
  r.dataJson = "{\"path\":\"" + console_cmd::jsonEscape(r.path) + "\""
               ",\"bytes\":" + std::to_string(r.bytes) +
               ",\"created\":" + (r.created ? "true" : "false") + "}";
  return r;
}

inline FileResult editFilePatch(const fs::path& root, const std::string& relPath,
                                const std::string& oldText, const std::string& newText,
                                bool replaceAll = false, FileUndoStack* undo = nullptr) {
  std::string errCode, errMsg, normRel;
  fs::path abs;
  if (!detail::resolveConfined(root, relPath, abs, normRel, true, errCode, errMsg)) {
    return detail::fail(errCode, errMsg, relPath);
  }
  if (oldText.empty()) {
    return detail::fail("invalid_arg", "oldText nao pode ser vazio", normRel);
  }
  if (detail::hasNullInProbe(newText)) {
    return detail::fail("binary", "newText contem dados binarios", normRel);
  }

  std::string current;
  if (!detail::readFileExact(abs, current, errCode, errMsg)) {
    return detail::fail(errCode, errMsg, normRel);
  }

  const bool useCrlf = detail::detectCrlf(current);
  const std::string normOld = detail::normalizeLineEndings(oldText, useCrlf);
  const std::string normNew = detail::normalizeLineEndings(newText, useCrlf);

  std::size_t count = 0;
  std::size_t pos = 0;
  while ((pos = current.find(normOld, pos)) != std::string::npos) {
    ++count;
    pos += normOld.size();
    if (!replaceAll && count > 1) {
      return detail::fail("ambiguous", "oldText ocorre mais de uma vez; especifique mais contexto ou replaceAll", normRel);
    }
  }
  if (count == 0) {
    return detail::fail("no_match", "oldText nao encontrado no arquivo", normRel);
  }

  std::string updated;
  updated.reserve(current.size() + (normNew.size() > normOld.size() ? (normNew.size() - normOld.size()) * count : 0));
  pos = 0;
  std::size_t hit = 0;
  while ((hit = current.find(normOld, pos)) != std::string::npos) {
    updated.append(current, pos, hit - pos);
    updated.append(normNew);
    pos = hit + normOld.size();
    if (!replaceAll) break;
  }
  updated.append(current, pos, current.size() - pos);

  if (updated.size() > kMaxFileBytes) {
    return detail::fail("too_large", "arquivo resultante excede o limite de 256 KB", normRel);
  }
  if (!detail::atomicWriteFile(abs, updated, errMsg)) {
    return detail::fail("io_error", errMsg, normRel);
  }

  if (undo != nullptr) {
    FileUndoEntry ue;
    ue.op = FileUndoEntry::Op::Edit;
    ue.relPath = normRel;
    ue.existedBefore = true;
    ue.oldContent = std::move(current);
    undo->push(std::move(ue));
  }

  FileResult r;
  r.ok = true;
  r.code = "ok";
  r.path = normRel;
  r.replacements = count;
  r.bytes = updated.size();
  r.dataJson = "{\"path\":\"" + console_cmd::jsonEscape(r.path) + "\""
               ",\"replacements\":" + std::to_string(r.replacements) +
               ",\"bytes\":" + std::to_string(r.bytes) + "}";
  return r;
}

inline FileResult renameFile(const fs::path& root, const std::string& fromRel,
                             const std::string& toRel, FileUndoStack* undo = nullptr) {
  std::string errCode, errMsg, normFrom, normTo;
  fs::path fromAbs, toAbs;
  if (!detail::resolveConfined(root, fromRel, fromAbs, normFrom, true, errCode, errMsg)) {
    return detail::fail(errCode, errMsg, fromRel);
  }
  if (!detail::resolveConfined(root, toRel, toAbs, normTo, true, errCode, errMsg)) {
    return detail::fail(errCode, errMsg, toRel);
  }

  std::error_code ec;
  if (!fs::exists(fromAbs, ec) || !fs::is_regular_file(fromAbs, ec)) {
    return detail::fail("not_found", "arquivo de origem nao encontrado", normFrom);
  }
  if (fs::exists(toAbs, ec)) {
    return detail::fail("exists", "arquivo de destino ja existe", normTo);
  }
  fs::create_directories(toAbs.parent_path(), ec);
  if (ec) {
    return detail::fail("io_error", "falha ao criar diretorio de destino", normTo);
  }
  fs::rename(fromAbs, toAbs, ec);
  if (ec) {
    return detail::fail("io_error", "falha ao renomear arquivo", normFrom);
  }

  if (undo != nullptr) {
    FileUndoEntry ue;
    ue.op = FileUndoEntry::Op::Rename;
    ue.relPath = normTo;
    ue.fromRel = normFrom;
    ue.existedBefore = true;
    undo->push(std::move(ue));
  }

  FileResult r;
  r.ok = true;
  r.code = "ok";
  r.from = normFrom;
  r.to = normTo;
  r.path = normTo;
  r.dataJson = "{\"from\":\"" + console_cmd::jsonEscape(r.from) + "\""
               ",\"to\":\"" + console_cmd::jsonEscape(r.to) + "\"}";
  return r;
}

// anyExt: aceita tambem arquivo que nao e texto (modelo, imagem, som). So move, entao nao le o conteudo.
inline FileResult trashFile(const fs::path& root, const std::string& relPath,
                            FileUndoStack* undo = nullptr, bool anyExt = false) {
  std::string errCode, errMsg, normRel;
  fs::path abs;
  if (!detail::resolveConfined(root, relPath, abs, normRel, !anyExt, errCode, errMsg)) {
    return detail::fail(errCode, errMsg, relPath);
  }

  std::error_code ec;
  if (!fs::exists(abs, ec) || !fs::is_regular_file(abs, ec)) {
    return detail::fail("not_found", "arquivo nao encontrado", normRel);
  }

  const fs::path trashDir = root / ".tool_trash";
  if (detail::isReparsePoint(trashDir)) {
    return detail::fail("denied", "pasta .tool_trash e reparse point", normRel);
  }
  fs::create_directories(trashDir, ec);
  if (ec) {
    return detail::fail("io_error", "falha ao criar pasta .tool_trash", normRel);
  }

  const std::string stamp = detail::timestampNow();
  const std::string baseName = abs.filename().string();
  std::string trashName = stamp + "_" + baseName;
  fs::path trashAbs = trashDir / trashName;
  for (int i = 1; fs::exists(trashAbs, ec) && i < 1000; ++i) {
    trashName = stamp + "_" + std::to_string(i) + "_" + baseName;
    trashAbs = trashDir / trashName;
  }
  if (fs::exists(trashAbs, ec)) {
    return detail::fail("io_error", "falha ao gerar nome unico na lixeira", normRel);
  }

  fs::rename(abs, trashAbs, ec);
  if (ec) {
    return detail::fail("io_error", "falha ao mover arquivo para .tool_trash", normRel);
  }

  const std::string trashRel = ".tool_trash/" + trashName;
  if (undo != nullptr) {
    FileUndoEntry ue;
    ue.op = FileUndoEntry::Op::Trash;
    ue.relPath = normRel;
    ue.trashRel = trashRel;
    ue.existedBefore = true;
    undo->push(std::move(ue));
  }

  FileResult r;
  r.ok = true;
  r.code = "ok";
  r.path = normRel;
  r.trashPath = trashRel;
  r.dataJson = "{\"path\":\"" + console_cmd::jsonEscape(r.path) + "\""
               ",\"trashPath\":\"" + console_cmd::jsonEscape(r.trashPath) + "\"}";
  return r;
}

inline std::string resultToJson(const FileResult& r) {
  if (!r.ok) {
    return "{\"ok\":false,\"code\":\"" + console_cmd::jsonEscape(r.code) +
           "\",\"error\":\"" + console_cmd::jsonEscape(r.message) + "\"}";
  }
  return "{\"ok\":true,\"code\":\"" + console_cmd::jsonEscape(r.code) +
         "\",\"data\":" + (r.dataJson.empty() ? "null" : r.dataJson) + "}";
}

}  // namespace editor::mcp_files

namespace mcp_files = editor::mcp_files;
