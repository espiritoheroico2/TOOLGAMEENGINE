// ToolEngine Editor - helpers puros (parsing/JSON/log) e auditoria em disco do Console interativo.
#pragma once

#include "console_cmd.hpp"
#include "console_proto.hpp"
#include "script_check_jobs.hpp"
#include "tool/core/log.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace editor {

namespace console_detail {

inline std::string trimCopy(std::string_view s) {
  std::size_t a = 0;
  while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  std::size_t b = s.size();
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return std::string(s.substr(a, b - a));
}

inline bool parseInt(std::string_view s, long long& out) {
  const std::string t = trimCopy(s);
  if (t.empty()) return false;
  char* end = nullptr;
  const long long v = std::strtoll(t.c_str(), &end, 10);
  if (end == t.c_str() || *end != '\0') return false;
  out = v;
  return true;
}

using console_cmd::parseNum;
using console_cmd::jb;
using console_cmd::jn;
using console_cmd::q;

// Resolve argumento pela ordem declarada (nome=valor primeiro, posicionais preenchem o resto), como console_cmd::argValue.
inline const std::string* arg(const console_cmd::Parsed& p, std::initializer_list<const char*> order, const char* target) {
  std::size_t posIdx = 0;
  for (const char* name : order) {
    const auto it = p.named.find(name);
    const std::string* val = nullptr;
    if (it != p.named.end()) val = &it->second;
    else if (posIdx < p.pos.size()) val = &p.pos[posIdx++];
    if (std::string(name) == target) return val;
  }
  return nullptr;
}

inline std::string trimName(const char* n) {
  std::string s(n);
  return trimCopy(s);
}

inline bool isLegacyCommand(std::string_view raw) {
  std::string low;
  for (char c : trimCopy(raw)) low.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  if (low == "scripts") return true;
  if (low.rfind("test ", 0) == 0 || low.rfind("test:", 0) == 0) return true;
  if (low.rfind("preset", 0) == 0) {
    if (low.size() == 6) return true;
    const char next = low[6];
    return next == ':' || next == '=' || std::isspace(static_cast<unsigned char>(next));
  }
  return false;
}

// Loga o texto de um resultado (Info se ok, Error se falhou), uma linha do log por linha de texto.
inline void logResult(const console_cmd::Result& r) {
  if (r.text.empty()) return;
  std::size_t start = 0;
  while (start <= r.text.size()) {
    const std::size_t nl = r.text.find('\n', start);
    const std::string line = r.text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
    if (!line.empty()) {
      if (r.ok) tool::logInfo(line);
      else tool::logError(line);
    }
    if (nl == std::string::npos) break;
    start = nl + 1;
  }
}

// Helpers JSON leves reusando console_proto::detail para parsear args de chamadas MCP "tool".
inline std::optional<std::string_view> jsonField(std::string_view obj, std::string_view key) {
  console_proto::detail::Cursor c{obj, 0};
  c.ws();
  if (c.eof() || c.s[c.i] != '{') return std::nullopt;
  ++c.i;
  c.ws();
  if (!c.eof() && c.s[c.i] == '}') return std::nullopt;
  while (true) {
    std::string k;
    c.ws();
    if (!console_proto::detail::readString(c, k)) return std::nullopt;
    c.ws();
    if (c.eof() || c.s[c.i++] != ':') return std::nullopt;
    c.ws();
    const std::size_t b = c.i;
    if (!console_proto::detail::skipValue(c)) return std::nullopt;
    if (k == key) return obj.substr(b, c.i - b);
    c.ws();
    if (c.eof() || c.s[c.i++] != ',') return std::nullopt;
  }
}

inline std::optional<std::string> jsonStr(std::string_view obj, std::string_view key) {
  const auto raw = jsonField(obj, key);
  if (!raw) return std::nullopt;
  console_proto::detail::Cursor c{*raw, 0};
  std::string out;
  if (!console_proto::detail::readString(c, out)) return std::nullopt;
  return out;
}

inline bool jsonBool(std::string_view obj, std::string_view key, bool defVal) {
  const auto raw = jsonField(obj, key);
  if (!raw) return defVal;
  if (*raw == "true") return true;
  if (*raw == "false") return false;
  return defVal;
}

inline std::optional<std::size_t> jsonSizeT(std::string_view obj, std::string_view key) {
  const auto raw = jsonField(obj, key);
  if (!raw) return std::nullopt;
  console_proto::detail::Cursor c{*raw, 0};
  std::int64_t v = 0;
  if (!console_proto::detail::readInt64(c, v) || v < 0) return std::nullopt;
  return static_cast<std::size_t>(v);
}

inline bool isScriptCheckTarget(std::string_view relPath) {
  std::string low;
  low.reserve(relPath.size());
  for (char ch : relPath) low.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
  auto endsWith = [&](std::string_view suf) {
    return low.size() >= suf.size() && low.compare(low.size() - suf.size(), suf.size(), suf) == 0;
  };
  return endsWith(".tool.cpp") || endsWith(".tool.js");
}

inline std::string issuesToJson(const std::vector<ScriptIssue>& issues) {
  std::string out = "[";
  for (std::size_t i = 0; i < issues.size(); ++i) {
    if (i > 0) out.push_back(',');
    const ScriptIssue& is = issues[i];
    const char* sev = is.sev == tool::Severity::Error ? "error"
                    : is.sev == tool::Severity::Warning ? "warning" : "info";
    out += "{\"line\":" + std::to_string(is.line) +
           ",\"col\":" + std::to_string(is.col) +
           ",\"severity\":" + q(sev) +
           ",\"code\":" + q(is.code) +
           ",\"message\":" + q(is.msg) + "}";
  }
  out.push_back(']');
  return out;
}

inline std::string injectJsonFields(std::string_view objJson, std::string_view extraFields) {
  if (extraFields.empty()) return std::string(objJson);
  const std::size_t close = objJson.rfind('}');
  if (close == std::string_view::npos) return std::string(objJson);
  std::string base = trimCopy(objJson.substr(0, close));
  if (base == "{") return "{" + std::string(extraFields) + "}";
  return base + "," + std::string(extraFields) + "}";
}

}  // namespace console_detail

// Arquivo console_audit.log: uma linha por pedido (aceito ou recusado). Nao ha comando para desliga-lo.
class ConsoleAudit {
 public:
  void open(const std::filesystem::path& dir) {
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    path_ = dir / "console_audit.log";
  }
  [[nodiscard]] const std::filesystem::path& path() const { return path_; }

  void write(std::string_view origin, std::string_view command, std::string_view code) {
    if (path_.empty()) return;
    std::ofstream f(path_, std::ios::binary | std::ios::app);
    if (f) f << console_proto::formatAuditLine(nowText(), origin, command, code) << "\n";
  }

 private:
  static std::string nowText() {
    const std::time_t t = std::time(nullptr);
    std::tm lt{};
#if defined(_WIN32)
    localtime_s(&lt, &t);
#else
    localtime_r(&t, &lt);
#endif
    char buf[32];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d %02d:%02d:%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec);
    return buf;
  }
  std::filesystem::path path_;
};

}  // namespace editor
