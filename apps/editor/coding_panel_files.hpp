// ToolEngine Editor - varredura e leitura/gravacao de arquivos do painel Coding.
#pragma once

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace editor::coding::files {

namespace fs = std::filesystem;

// Arquivo de codigo listado: caminho relativo ao projeto e caminho absoluto.
struct Entry {
  std::string rel;
  fs::path abs;
};

// Linha exibida na lista de codigos (modo Pastas ou modo Lista plana).
struct ListRow {
  bool isFolder = false;
  bool collapsed = false;
  int depth = 0;
  int fileIndex = -1;     // valido quando !isFolder
  std::string folderKey;  // valido quando isFolder
  std::string label;
};

// Pastas ignoradas ao procurar codigo (ocultas, build, third_party, node_modules...).
inline bool skipDirectory(const std::string& name) {
  static const char* const kSkip[] = {".git", ".vs", ".vscode", "out", "build", "Build", "third_party", "node_modules"};
  if (!name.empty() && name[0] == '.') return true;
  return std::any_of(std::begin(kSkip), std::end(kSkip), [&](const char* s) { return name == s; });
}

// Extensao (ou CMakeLists.txt) que conta como codigo-fonte para a lista.
inline bool isCodeFile(const fs::path& p) {
  if (p.filename() == "CMakeLists.txt") return true;
  static const char* const kExt[] = {".cpp", ".cc", ".cxx", ".c", ".hpp", ".hh", ".hxx", ".h", ".inl", ".cmake",
                                     ".py", ".lua", ".glsl", ".hlsl", ".vert", ".frag", ".comp", ".sh", ".bat",
                                     ".ps1", ".js", ".ts", ".cs"};
  const std::string ext = p.extension().string();
  return std::any_of(std::begin(kExt), std::end(kExt), [&](const char* e) { return ext == e; });
}

// Varre projectRoot e os shaders HLSL da engine, retornando a lista ordenada por caminho relativo.
inline void scanWorkspaceFiles(const fs::path& projectRoot, std::size_t maxFiles, std::vector<Entry>& outFiles) {
  outFiles.clear();
  std::error_code ec;
  if (!projectRoot.empty() && fs::is_directory(projectRoot, ec)) {
    fs::recursive_directory_iterator it(projectRoot, fs::directory_options::skip_permission_denied, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
      const fs::path p = it->path();
      std::error_code e2;
      if (it->is_directory(e2)) {
        if (skipDirectory(p.filename().string())) it.disable_recursion_pending();
        continue;
      }
      if (!it->is_regular_file(e2) || !isCodeFile(p)) continue;
      outFiles.push_back({fs::relative(p, projectRoot, e2).generic_string(), p});
      if (outFiles.size() >= maxFiles) break;
    }
  }
  const fs::path shaderDir = fs::path("assets") / "shaders" / "hlsl";
  if (fs::is_directory(shaderDir, ec)) {
    fs::recursive_directory_iterator sit(shaderDir, fs::directory_options::skip_permission_denied, ec), send;
    for (; !ec && sit != send; sit.increment(ec)) {
      std::error_code e2;
      if (!sit->is_regular_file(e2) || !isCodeFile(sit->path())) continue;
      outFiles.push_back({std::string("[Shaders] ") + fs::relative(sit->path(), shaderDir, e2).generic_string(), sit->path()});
      if (outFiles.size() >= maxFiles) break;
    }
  }
  std::sort(outFiles.begin(), outFiles.end(), [](const Entry& a, const Entry& b) { return a.rel < b.rel; });
}

// Le um arquivo do disco normalizando CRLF -> LF (mantendo outWasCrlf para restaurar no save).
inline bool readNormalizedFile(const fs::path& absPath, std::string& outText, bool& outWasCrlf, bool requireOpen) {
  std::ifstream f(absPath, std::ios::binary);
  if (requireOpen && !f) return false;
  std::stringstream ss;
  ss << f.rdbuf();
  const std::string raw = ss.str();
  outWasCrlf = raw.find("\r\n") != std::string::npos;
  outText.clear();
  outText.reserve(raw.size());
  for (char c : raw) {
    if (c != '\r') outText.push_back(c);
  }
  return true;
}

// Grava o texto no disco restaurando CRLF quando o arquivo original usava CRLF.
inline bool writeCrlfAwareFile(const fs::path& absPath, std::string_view text, bool crlf) {
  std::ofstream f(absPath, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  if (!crlf) {
    f << text;
    return true;
  }
  std::string withCr;
  withCr.reserve(text.size() + text.size() / 16);
  for (char c : text) {
    if (c == '\n') withCr += "\r\n";
    else withCr.push_back(c);
  }
  f << withCr;
  return true;
}

inline bool sameFilePath(const fs::path& a, const fs::path& b) {
  if (a.empty() || b.empty()) return false;
  std::error_code ec;
  if (fs::equivalent(a, b, ec) && !ec) return true;
  std::string sa = a.lexically_normal().generic_string();
  std::string sb = b.lexically_normal().generic_string();
#ifdef _WIN32
  auto lower = [](std::string& s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  };
  lower(sa);
  lower(sb);
#endif
  return sa == sb;
}

}  // namespace editor::coding::files
