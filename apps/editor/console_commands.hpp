// ToolEngine Editor - comandos do Console interativo ligados ao Editor (docs/planos/61_CONSOLE_INTERATIVO.md, etapas B-D).
//
// Incluido por ecs_test.hpp, DEPOIS da definicao de Editor. ConsoleHost junta: o registro de comandos, o executor
// (fila com limite por quadro e adiamento por origem), os trabalhos em andamento (orbit, perf.bench, export), a auditoria
// e o servidor do canal externo. Tudo roda na thread principal; a thread do pipe so enfileira eventos.
//
// Camera (decisao documentada): DURANTE O PLAY, camera.move/camera.orbit/perf.bench orbit=1 movem a camera que a vista
// Game desenha: a primeira de Editor::principalCameras() (entidade com CameraComp + tag Principal; a vista Game usa
// cameraFor(e), isto e, o Transform dela). Fora do Play movem a camera da Scene (orbital/livre). O Transform original da
// camera e restaurado ao parar o Play quando o Play nao tirou snapshot (com snapshot o proprio Stop restaura).
#pragma once

#include "console_cmd.hpp"
#include "console_exec.hpp"
#include "console_features.hpp"
#include "console_proto.hpp"
#include "console_scene_cmds.hpp"
#include "console_server.hpp"
#include "console_settings.hpp"
#include "mcp_files.hpp"
#include "perf_stats.hpp"
#include "rt_dump.hpp"
#include "script_check.hpp"
#include "world_builder_cmds.hpp"   // wb.* (plano 80); depende de Editor completo, como o resto deste arquivo
#include "tool/core/log.hpp"
#include "tool/core/parallel.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace editor {

inline bool runLegacyConsoleCommand(Editor& ed, const std::string& raw);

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

inline bool parseNum(std::string_view s, double& out) {
  const std::string t = trimCopy(s);
  if (t.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end == t.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  out = v;
  return true;
}

inline std::string jn(double v, int dec = 3) {
  if (!std::isfinite(v)) v = 0.0;
  char buf[48];
  std::snprintf(buf, sizeof buf, "%.*f", dec, v);
  return buf;
}

inline const char* jb(bool v) { return v ? "true" : "false"; }

inline std::string q(std::string_view s) { return "\"" + console_cmd::jsonEscape(s) + "\""; }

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
  if (r.ok) {
    if (r.text.empty()) return;
  }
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

class ConsoleHost {
 public:
  using Result = console_cmd::Result;
  using Perm = console_cmd::Perm;

  explicit ConsoleHost(Editor& ed) : ed_(ed), exec_(reg_, [this](const console_exec::Request& rq, Result&& res) { deliver(rq, std::move(res)); }, makeOptions()) {
    audit_.open(console_server::defaultSessionDir());
    registerCommands();
  }
  ~ConsoleHost() { stopServer(); }
  ConsoleHost(const ConsoleHost&) = delete;
  ConsoleHost& operator=(const ConsoleHost&) = delete;

  // ---- ganchos do painel Profiler (preenchidos pelo main.cpp, que e dono do painel)
  std::function<bool()> beginProfilerExport;          // inicia a exportacao do botao Exportar; false se nao ha painel
  std::function<bool()> profilerExporting;
  std::function<std::string()> profilerExportStatus;
  // ---- ganchos das vistas (o dock e do main.cpp). game=false: Scene; game=true: Game
  std::function<bool(bool game)> viewVisible;         // a vista esta mesmo na tela (aberta e aba ativa, ou flutuante)
  std::function<bool()> showBothViews;                // Scene e Game lado a lado no dock; false sem dock
  std::function<bool(bool game)> showView;            // abre a vista e ativa a aba dela; false sem dock
  // ---- confirmacao interativa para Perm::Danger / sobrescrita / lixeira via canal externo (main.cpp -> ConfirmModal)
  std::function<void(const std::string& title, const std::string& message,
                     std::function<void()> onConfirm, std::function<void()> onCancel)> requestConfirm;

  // ---- entrada
  // Painel Console: ecoa "> linha" e enfileira (origem 0). Comandos legados (test ..., preset: N, scripts) rodam na hora.
  void submitPanel(const std::string& raw) {
    const std::string line = console_detail::trimCopy(raw);
    if (line.empty()) return;
    tool::logInfo("> " + line);
    if (console_detail::isLegacyCommand(line) && runLegacyConsoleCommand(ed_, line)) {
      audit_.write("painel", line, "ok");
      return;
    }
    console_exec::Request rq;
    rq.origin = 0;
    rq.line = line;
    rq.maxPerm = Perm::Edit;
    if (!exec_.submit(std::move(rq))) {
      tool::logError("fila do console cheia (64 pedidos); tente de novo");
      audit_.write("painel", line, "busy");
    }
    ed_.requestFrame();
  }

  // Executa na hora, fora da fila (selftest e legado). Nao audita.
  Result runNow(const std::string& line, Perm maxPerm = Perm::Edit) { return reg_.execute(line, maxPerm); }

  // ---- canal externo
  bool startServer(std::string& err) {
    return server_.start(console_server::defaultSessionDir(), ed_.project.root.string(), err);
  }
  void stopServer() { server_.stop(); }
  [[nodiscard]] bool serverRunning() const { return server_.running(); }
  [[nodiscard]] const std::string& pipeName() const { return server_.pipeName(); }
  [[nodiscard]] const std::filesystem::path& auditPath() const { return audit_.path(); }

  // ---- roteiro de linha de comando (--console-script <arquivo>): um comando por linha (wait N segura a fila), saida no stdout.
  // Usa a mesma fila/executor do painel (origem propria); linhas vazias e # sao ignoradas.
  bool startScript(const std::string& path, std::string& err) {
    std::ifstream f(path);
    if (!f) { err = "nao abriu " + path; return false; }
    scriptLines_.clear();
    for (std::string l; std::getline(f, l);) {
      l = console_detail::trimCopy(l);
      if (!l.empty() && l[0] != '#') scriptLines_.push_back(l);
    }
    scriptIdx_ = 0;
    scriptActive_ = true;
    return true;
  }
  [[nodiscard]] bool scriptDone() const { return scriptActive_ && scriptIdx_ >= scriptLines_.size() && !busy(); }

  // ---- loop principal (uma vez por quadro, depois do ed.prof.beginFrame)
  void tick() {
    // Orbit e bench precisam de imagem nova a cada quadro: sem isto a Scene/Game reaproveitam a textura (viewsIdle) e nada e medido.
    if (orbit_.active || bench_.active || sweep_.active || soak_.active || rtDump_.active) ed_.idleFrames = 0;
    stepScript();
    stepOrbit();
    stepBench();
    stepSweep();
    stepSoak();
    stepExport();
    stepRtDump();
    restoreCameraIfStopped();
    serverEvents();
    stepConfirms();
    exec_.beginFrame();
    exec_.runFrame();
    if (busy()) ed_.requestFrame();
  }

  [[nodiscard]] bool busy() const {
    return exec_.busy() || orbit_.active || bench_.active || sweep_.active || soak_.active || exportActive_ || rtDump_.active ||
           !pendingConfirms_.empty();
  }

  console_cmd::Registry& registry() { return reg_; }
  // Textos das ultimas respostas entregues (ate 64) e quantas ja saíram; usados pelo selftest.
  [[nodiscard]] std::size_t deliveredCount() const { return deliveredCount_; }
  [[nodiscard]] bool deliveredText(const std::string& exact) const {
    for (const std::string& t : deliveredTexts_) if (t == exact) return true;
    return false;
  }
  [[nodiscard]] bool deliveredStartsWith(const std::string& prefix) const {
    for (const std::string& t : deliveredTexts_) if (t.rfind(prefix, 0) == 0) return true;
    return false;
  }

 private:
  // ---------------------------------------------------------------- infraestrutura
  console_exec::Options makeOptions() {
    console_exec::Options o;
    o.onRun = [this](const console_exec::Request& rq, const Result& res) { audit_.write(originName(rq.origin), rq.line, res.code); };
    return o;
  }

  static std::string originName(std::uint64_t origin) { return origin == 0 ? "painel" : "canal#" + std::to_string(origin); }

  void deliver(const console_exec::Request& rq, Result&& res) {
    ++deliveredCount_;
    deliveredTexts_.push_back(res.text);   // para os testes (o log do Console pode nao estar ligado no selftest)
    if (deliveredTexts_.size() > 64) deliveredTexts_.erase(deliveredTexts_.begin());
    if (rq.origin == kScriptOrigin) {   // roteiro: "> comando" e a resposta no stdout
      std::printf("> %s\n%s%s\n", rq.line.c_str(), res.ok ? "" : "ERRO: ", res.text.c_str());
      if (res.ok && res.dataJson != "null") std::printf("#json %s\n", res.dataJson.c_str());   // para tools/perf_roteiro.py
      std::fflush(stdout);
    } else if (rq.origin == 0) {
      console_detail::logResult(res);
      if (res.ok && res.command == "help" && rq.line.size() <= 4 && !res.text.empty()) {
        tool::logInfo("legado: test ecs: N | test ecsf: N | test chunk: N | test terrain: N:T | test clouds: N | test crowd: N | preset: N | scripts");
      }
    } else {
      echoMcp(rq.line, res.ok, res.text);
      server_.respond(rq.origin, console_cmd::responseJson(res, rq.id));
    }
    ed_.requestFrame();
  }

  static double monoSec() {
    return static_cast<double>(std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count()) / 1000.0;
  }

  static void echoMcp(std::string_view summary, bool ok, std::string_view errMsg = {}) {
    std::string s(summary.size() > 140 ? summary.substr(0, 140) : summary);
    if (summary.size() > 140) s += "...";
    if (ok) tool::logInfo("[MCP] " + s);
    else tool::logWarn("[MCP] " + s + " -> " + std::string(errMsg));
  }

  static std::string buildToolSummary(const std::string& tool, const std::string& argsJson, std::size_t bytes = 0) {
    std::string s = tool;
    if (const auto p = console_detail::jsonStr(argsJson, "path")) s += " path=" + console_detail::q(*p);
    if (const auto f = console_detail::jsonStr(argsJson, "from")) s += " from=" + console_detail::q(*f);
    if (const auto t = console_detail::jsonStr(argsJson, "to")) s += " to=" + console_detail::q(*t);
    if (const auto d = console_detail::jsonStr(argsJson, "dir")) s += " dir=" + console_detail::q(*d);
    if (bytes > 0) s += " bytes=" + std::to_string(bytes);
    return s;
  }

  Result executeTool(const std::string& tool, const std::string& argsJson, Perm maxPerm, std::string& outSummary) {
    using namespace console_cmd;
    using namespace console_detail;
    outSummary = buildToolSummary(tool, argsJson);
    if (ed_.project.root.empty()) return fail("no_project", "nenhum projeto aberto");

    Perm needPerm = Perm::Read;
    bool overwrite = false;
    if (tool == "project_list_files" || tool == "project_read_file") {
      needPerm = Perm::Read;
    } else if (tool == "project_create_file") {
      overwrite = jsonBool(argsJson, "overwrite", false);
      needPerm = overwrite ? Perm::Danger : Perm::Edit;
    } else if (tool == "project_edit_file" || tool == "project_rename_file") {
      needPerm = Perm::Edit;
    } else if (tool == "project_trash_file") {
      needPerm = Perm::Danger;
    } else {
      return fail("unknown", "ferramenta desconhecida: " + tool);
    }

    if (static_cast<std::uint8_t>(needPerm) > static_cast<std::uint8_t>(maxPerm)) {
      return fail("denied", ed_.mcpReadOnly ? "editor em modo somente leitura (MCP)" : ("permissao negada: " + tool));
    }

    mcp_files::FileResult fr;
    std::string extraJson;
    if (tool == "project_list_files") {
      const std::string dir = jsonStr(argsJson, "dir").value_or("");
      const std::string ext = jsonStr(argsJson, "ext").value_or("");
      const bool rec = jsonBool(argsJson, "recursive", true);
      const std::size_t maxN = jsonSizeT(argsJson, "max").value_or(200);
      fr = mcp_files::listFiles(ed_.project.root, dir, ext, rec, maxN);
    } else if (tool == "project_read_file") {
      const auto p = jsonStr(argsJson, "path");
      if (!p || p->empty()) return fail("missing_arg", "falta argumento: path");
      fr = mcp_files::readFile(ed_.project.root, *p, jsonSizeT(argsJson, "startLine"), jsonSizeT(argsJson, "endLine"));
      outSummary = buildToolSummary(tool, argsJson, fr.bytes);
    } else if (tool == "project_create_file") {
      const auto p = jsonStr(argsJson, "path");
      const auto content = jsonStr(argsJson, "content");
      if (!p || p->empty()) return fail("missing_arg", "falta argumento: path");
      if (!content) return fail("missing_arg", "falta argumento: content");
      const bool check = jsonBool(argsJson, "check", true);
      fr = mcp_files::createFile(ed_.project.root, *p, *content, overwrite, &fileUndo_);
      outSummary = buildToolSummary(tool, argsJson, fr.bytes);
      if (fr.ok) {
        editor::touchAssets();
        std::string codingStatus = "not_open";
        if (ed_.onMcpFileChanged) codingStatus = ed_.onMcpFileChanged(ed_.project.root / fr.path, "create");
        extraJson = "\"codingStatus\":" + q(codingStatus);
        if (check && isScriptCheckTarget(fr.path)) {
          const auto issues = checkScriptSource(*content, fr.path);
          extraJson += ",\"issues\":" + issuesToJson(issues);
        }
      }
    } else if (tool == "project_edit_file") {
      const auto p = jsonStr(argsJson, "path");
      const auto oldText = jsonStr(argsJson, "oldText");
      const auto newText = jsonStr(argsJson, "newText");
      if (!p || p->empty()) return fail("missing_arg", "falta argumento: path");
      if (!oldText) return fail("missing_arg", "falta argumento: oldText");
      if (!newText) return fail("missing_arg", "falta argumento: newText");
      const bool replaceAll = jsonBool(argsJson, "replaceAll", false);
      const bool check = jsonBool(argsJson, "check", true);
      fr = mcp_files::editFilePatch(ed_.project.root, *p, *oldText, *newText, replaceAll, &fileUndo_);
      outSummary = buildToolSummary(tool, argsJson, fr.bytes);
      if (fr.ok) {
        editor::touchAssets();
        std::string codingStatus = "not_open";
        if (ed_.onMcpFileChanged) codingStatus = ed_.onMcpFileChanged(ed_.project.root / fr.path, "edit");
        extraJson = "\"codingStatus\":" + q(codingStatus);
        if (check && isScriptCheckTarget(fr.path)) {
          const mcp_files::FileResult rd = mcp_files::readFile(ed_.project.root, fr.path);
          const auto issues = rd.ok ? checkScriptSource(rd.content, fr.path) : std::vector<ScriptIssue>{};
          extraJson += ",\"issues\":" + issuesToJson(issues);
        }
      }
    } else if (tool == "project_rename_file") {
      const auto from = jsonStr(argsJson, "from");
      const auto to = jsonStr(argsJson, "to");
      if (!from || from->empty()) return fail("missing_arg", "falta argumento: from");
      if (!to || to->empty()) return fail("missing_arg", "falta argumento: to");
      fr = mcp_files::renameFile(ed_.project.root, *from, *to, &fileUndo_);
      if (fr.ok) {
        editor::touchAssets();
        std::string codingStatus = "not_open";
        if (ed_.onMcpFileChanged) codingStatus = ed_.onMcpFileChanged(ed_.project.root / fr.to, "rename");
        extraJson = "\"codingStatus\":" + q(codingStatus);
      }
    } else if (tool == "project_trash_file") {
      const auto p = jsonStr(argsJson, "path");
      if (!p || p->empty()) return fail("missing_arg", "falta argumento: path");
      fr = mcp_files::trashFile(ed_.project.root, *p, &fileUndo_);
      if (fr.ok) {
        editor::touchAssets();
        std::string codingStatus = "not_open";
        if (ed_.onMcpFileChanged) codingStatus = ed_.onMcpFileChanged(ed_.project.root / fr.path, "trash");
        extraJson = "\"codingStatus\":" + q(codingStatus);
      }
    }

    if (!fr.ok) return fail(fr.code, fr.message);
    return okText(outSummary, injectJsonFields(fr.dataJson, extraJson));
  }

  void enqueueConfirm(std::uint64_t origin, std::int64_t reqId, std::string cmd, std::string tool,
                      std::string argsJson, std::string summary, std::string title, std::string message) {
    PendingConfirm pc;
    pc.id = nextConfirmId_++;
    pc.origin = origin;
    pc.reqId = reqId;
    pc.cmd = std::move(cmd);
    pc.tool = std::move(tool);
    pc.argsJson = std::move(argsJson);
    pc.summary = std::move(summary);
    pc.title = std::move(title);
    pc.message = std::move(message);
    pc.deferKey = "confirm#" + std::to_string(pc.id);
    pc.deadlineSec = monoSec() + 60.0;
    pendingConfirms_.push_back(std::move(pc));
    ed_.requestFrame();
  }

  void resolveConfirm(std::uint64_t cid, bool accepted) {
    auto it = std::find_if(pendingConfirms_.begin(), pendingConfirms_.end(),
                           [cid](const PendingConfirm& p) { return p.id == cid; });
    if (it == pendingConfirms_.end()) return;
    PendingConfirm pc = std::move(*it);
    pendingConfirms_.erase(it);
    if (!accepted) {
      const Result r = console_cmd::fail("rejected", "acao rejeitada pelo usuario");
      audit_.write(originName(pc.origin), pc.summary, "rejected");
      echoMcp(pc.summary, false, r.text);
      server_.respond(pc.origin, console_cmd::responseJson(r, pc.reqId));
      ed_.requestFrame();
      return;
    }
    if (!pc.tool.empty()) {
      std::string summary;
      Result res = executeTool(pc.tool, pc.argsJson, Perm::Danger, summary);
      audit_.write(originName(pc.origin), summary, res.code);
      echoMcp(summary, res.ok, res.text);
      server_.respond(pc.origin, console_cmd::responseJson(res, pc.reqId));
    } else {
      Result res = reg_.execute(pc.cmd, Perm::Danger);
      audit_.write(originName(pc.origin), pc.cmd, res.code);
      echoMcp(pc.cmd, res.ok, res.text);
      server_.respond(pc.origin, console_cmd::responseJson(res, pc.reqId));
    }
    ed_.requestFrame();
  }

  void stepConfirms() {
    const double now = monoSec();
    while (!pendingConfirms_.empty() && now >= pendingConfirms_.front().deadlineSec) {
      PendingConfirm pc = std::move(pendingConfirms_.front());
      pendingConfirms_.pop_front();
      const Result r = console_cmd::fail("rejected", "confirmacao expirada (timeout 60 s)");
      audit_.write(originName(pc.origin), pc.summary, "rejected");
      echoMcp(pc.summary, false, r.text);
      server_.respond(pc.origin, console_cmd::responseJson(r, pc.reqId));
    }
    if (pendingConfirms_.empty() || pendingConfirms_.front().shown) return;
    if (!requestConfirm) {
      while (!pendingConfirms_.empty()) {
        PendingConfirm pc = std::move(pendingConfirms_.front());
        pendingConfirms_.pop_front();
        const Result r = console_cmd::fail("denied", "confirmacao interativa indisponivel");
        audit_.write(originName(pc.origin), pc.summary, "denied");
        echoMcp(pc.summary, false, r.text);
        server_.respond(pc.origin, console_cmd::responseJson(r, pc.reqId));
      }
      return;
    }
    PendingConfirm& pc = pendingConfirms_.front();
    pc.shown = true;
    const std::uint64_t cid = pc.id;
    requestConfirm(pc.title, pc.message,
                   [this, cid]() { resolveConfirm(cid, true); },
                   [this, cid]() { resolveConfirm(cid, false); });
  }

  void serverEvents() {
    if (!server_.running()) return;
    const double now = monoSec();
    for (console_server::Event& e : server_.drain()) {
      switch (e.kind) {
        case console_server::Event::Request: {
          const Perm maxPerm = ed_.mcpReadOnly ? Perm::Read : Perm::Edit;
          if (!e.tool.empty()) {
            const bool isTrash = (e.tool == "project_trash_file");
            const bool isOverwrite = (e.tool == "project_create_file" &&
                                      console_detail::jsonBool(e.argsJson, "overwrite", false));
            if ((isTrash || isOverwrite) && !ed_.mcpReadOnly) {
              const std::string summary = buildToolSummary(e.tool, e.argsJson);
              const std::string targetPath = console_detail::jsonStr(e.argsJson, "path").value_or("");
              const std::string title = isTrash ? "Confirmar envio para lixeira (MCP)" : "Confirmar sobrescrita de arquivo (MCP)";
              const std::string msg = isTrash
                  ? ("Agente MCP pediu para mover '" + targetPath + "' para .tool_trash/. Permitir?")
                  : ("Agente MCP pediu para sobrescrever '" + targetPath + "'. Permitir?");
              enqueueConfirm(e.conn, e.id, {}, e.tool, e.argsJson, summary, title, msg);
              break;
            }
            std::string summary;
            Result res = executeTool(e.tool, e.argsJson, maxPerm, summary);
            audit_.write(originName(e.conn), summary, res.code);
            echoMcp(summary, res.ok, res.text);
            server_.respond(e.conn, console_cmd::responseJson(res, e.id));
            ed_.requestFrame();
            break;
          }

          if (!ed_.mcpReadOnly) {
            const auto parsed = console_cmd::parse(e.cmd);
            const auto* cmdDef = parsed.error.empty() && !parsed.name.empty() ? reg_.find(parsed.name) : nullptr;
            if (cmdDef && cmdDef->perm == Perm::Danger) {
              enqueueConfirm(e.conn, e.id, e.cmd, {}, {}, e.cmd,
                             "Confirmar acao destrutiva (MCP)",
                             "Agente MCP pediu para executar: " + e.cmd);
              break;
            }
          }

          console_exec::Request rq;
          rq.origin = e.conn;
          rq.id = e.id;
          rq.line = e.cmd;
          rq.maxPerm = maxPerm;
          if (!exec_.submit(std::move(rq))) {
            audit_.write(originName(e.conn), e.cmd, "busy");
            server_.respond(e.conn, console_cmd::responseJson(console_cmd::fail("busy", "fila cheia"), e.id));
          }
          break;
        }
        case console_server::Event::Disconnect:
          exec_.dropOrigin(e.conn);   // resposta pendente e descartada; camera/estado nao voltam
          pendingConfirms_.erase(
              std::remove_if(pendingConfirms_.begin(), pendingConfirms_.end(),
                             [&](const PendingConfirm& p) { return p.origin == e.conn; }),
              pendingConfirms_.end());
          break;
        case console_server::Event::Audit:
          if (e.denied) denied_.add();
          else audit_.write(originName(e.conn), e.cmd, e.code);
          break;
      }
    }
    if (const auto n = denied_.poll(now)) {
      audit_.write("canal", "(" + std::to_string(*n) + " pedido(s) com token invalido desde a ultima linha)", "denied");
      tool::logWarn("canal externo: " + std::to_string(*n) + " pedido(s) com token invalido recusado(s)");
    }
  }

  // ---------------------------------------------------------------- camera
  struct Vec3d { double x = 0, y = 0, z = 0; };

  tool::Entity gameCamera() {
    const auto cams = ed_.principalCameras();
    return cams.empty() ? tool::Entity{} : cams[0];
  }

  // Guarda o Transform original da camera do Game na 1a vez que o console a move durante este Play.
  void rememberCamera(tool::Entity e) {
    if (saved_.valid) return;
    if (const auto* t = ed_.scene.world().get<Transform>(e)) {
      saved_.valid = true;
      saved_.e = e;
      saved_.tf = *t;
      saved_.hadSnapshot = ed_.play.hasSnapshot;
    }
  }

  void restoreCameraIfStopped() {
    if (!saved_.valid || ed_.playing) return;
    if (!saved_.hadSnapshot && ed_.scene.world().alive(saved_.e)) {
      if (auto* t = ed_.scene.world().get<Transform>(saved_.e)) *t = saved_.tf;
    }
    saved_ = {};
  }

  Vec3d currentEye() {
    if (ed_.playing) {
      const tool::Entity e = gameCamera();
      if (ed_.scene.world().alive(e)) {
        const tool::Vec3 p = ed_.worldPos(e);
        return {p.x, p.y, p.z};
      }
    }
    const tool::Camera c = ed_.sceneCamera();
    return {c.eye.x, c.eye.y, c.eye.z};
  }

  // Centro da caixa que envolve a origem de todos os MeshRenderer ativos (0,0,0 se nao houver nenhum).
  Vec3d sceneCenter(bool& found) {
    Vec3d lo{1e30, 1e30, 1e30}, hi{-1e30, -1e30, -1e30};
    found = false;
    auto& w = ed_.scene.world();
    w.eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer&, const Transform&) {
      if (w.has<Inactive>(e)) return;
      const tool::Vec3 p = ed_.worldPos(e);
      lo = {std::min<double>(lo.x, p.x), std::min<double>(lo.y, p.y), std::min<double>(lo.z, p.z)};
      hi = {std::max<double>(hi.x, p.x), std::max<double>(hi.y, p.y), std::max<double>(hi.z, p.z)};
      found = true;
    });
    if (!found) return {};
    return {(lo.x + hi.x) * 0.5, (lo.y + hi.y) * 0.5, (lo.z + hi.z) * 0.5};
  }

  // Posiciona a camera do Game (Play) olhando para (lx,ly,lz) se look for true, ou com yaw/pitch em graus.
  bool setGameCamera(tool::Entity e, double x, double y, double z, double yawDeg, double pitchDeg) {
    auto* t = ed_.scene.world().get<Transform>(e);
    if (!t) return false;
    rememberCamera(e);
    t->pos[0] = static_cast<float>(x); t->pos[1] = static_cast<float>(y); t->pos[2] = static_cast<float>(z);
    t->rot[0] = static_cast<float>(pitchDeg); t->rot[1] = static_cast<float>(yawDeg);
    ed_.requestFrame();
    return true;
  }

  static void lookAtAngles(const Vec3d& from, const Vec3d& to, double& yawDeg, double& pitchDeg) {
    double dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
    const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (len < 1e-9) { yawDeg = 0; pitchDeg = 0; return; }
    dx /= len; dy /= len; dz /= len;
    const double rad2deg = 57.29577951308232;
    yawDeg = std::atan2(-dx, -dz) * rad2deg;
    pitchDeg = std::asin(std::clamp(dy, -1.0, 1.0)) * rad2deg;
  }

  // ---------------------------------------------------------------- orbit
  struct Orbit {
    bool active = false;
    bool play = false;           // true: camera do Game (Transform); false: camera da Scene
    tool::Entity cam{};
    std::uint32_t remaining = 0;
    double stepRad = 0;
    double angle = 0;            // azimute atual (Play)
    Vec3d center;
    double radius = 0, height = 0;   // Play: raio 3D e altura absoluta
  };

  bool beginOrbit(double grausPorQuadro, std::uint32_t quadros, const double* raio, const double* altura, std::string& note) {
    bool found = false;
    const Vec3d c = sceneCenter(found);
    if (!found) note = " (sem MeshRenderer ativo: centro em 0,0,0)";
    const Vec3d eye = currentEye();
    const double dx = eye.x - c.x, dy = eye.y - c.y, dz = eye.z - c.z;
    Orbit o;
    o.center = c;
    o.stepRad = grausPorQuadro * 0.017453292519943295;
    o.remaining = quadros;
    o.radius = raio ? *raio : std::max(0.5, std::sqrt(dx * dx + dy * dy + dz * dz));
    o.height = altura ? *altura : eye.y;
    o.play = ed_.playing;
    if (o.play) {
      o.cam = gameCamera();
      if (!ed_.scene.world().alive(o.cam)) return false;
      o.angle = std::atan2(dx, dz);
    } else {
      ed_.freeFly = false;
      o.angle = ed_.yaw;
    }
    o.active = true;
    orbit_ = o;
    return true;
  }

  void applyOrbitPose() {
    const double dy = orbit_.height - orbit_.center.y;
    if (orbit_.play) {
      const double rh = std::sqrt(std::max(orbit_.radius * orbit_.radius - dy * dy, 1e-6));
      const Vec3d pos{orbit_.center.x + rh * std::sin(orbit_.angle), orbit_.height, orbit_.center.z + rh * std::cos(orbit_.angle)};
      double yaw = 0, pitch = 0;
      lookAtAngles(pos, orbit_.center, yaw, pitch);
      setGameCamera(orbit_.cam, pos.x, pos.y, pos.z, yaw, pitch);
    } else {
      ed_.target = {static_cast<float>(orbit_.center.x), static_cast<float>(orbit_.center.y), static_cast<float>(orbit_.center.z)};
      ed_.dist = std::clamp(static_cast<float>(orbit_.radius), 0.5f, 5000.f);
      ed_.pitch = std::asin(std::clamp(static_cast<float>(dy / std::max(orbit_.radius, 1e-6)), -0.99f, 0.99f));
      ed_.yaw = static_cast<float>(orbit_.angle);
      ed_.requestFrame();
    }
  }

  void stepOrbit() {
    if (!orbit_.active) return;
    if (orbit_.play && (!ed_.playing || !ed_.scene.world().alive(orbit_.cam))) {   // Play parou ou a camera sumiu
      orbit_.active = false;
      exec_.resolveKey("orbit", console_cmd::fail("cancelled", "orbit interrompido: o Play parou"));
      return;
    }
    orbit_.angle += orbit_.stepRad;
    applyOrbitPose();
    if (--orbit_.remaining == 0) orbit_.active = false;
  }

  void cancelOrbit(const char* why) {
    orbit_.active = false;
    exec_.resolveKey("orbit", console_cmd::fail("cancelled", std::string("orbit cancelado: ") + why));
  }

  // ---------------------------------------------------------------- perf.bench
  struct Bench {
    bool active = false;
    std::uint32_t frames = 0;
    bool orbit = false;
    double graus = 1.0;
    std::vector<perf_stats::FrameSample> samples;
    std::vector<perf_stats::ZoneSeries> zones;
    double presFinish = 0, presZone = 0;   // FinishFrame e zona Present do profiler (soma)
    double gpuIdle = 0;   // soma da ociosidade da GPU entre quadros
    double presFlush = 0, presSwap = 0, presWait = 0;   // Present por partes (flush, swapchain, espera de fence), soma dos quadros
    double gpuSum = 0, gpuFrameSum = 0;   // soma das zonas e GPU do quadro inteiro (gpuFrameMs)
    std::size_t gpuN = 0;
    std::map<std::string, double> gpuPass;   // zona de GPU -> soma em ms (so com TOOL_GPU_TIMERS=1)
    bool gpuTimers = false;
    std::uint64_t lastIdx = 0;
    bool compare = false;
    int phase = 0;               // compare: 0 = como esta, 1 = so vista Game
    bool savedShowScene = true, savedSceneVisible = true;
    std::size_t sceneDrawn = 0, gameDrawn = 0;   // quadros em que cada vista foi desenhada: sem isso a medicao pode ser da vista errada
    std::string firstJson, firstText;
    bool move = false;                           // move=<objeto>: vai e volta em X a cada quadro (so em Play: o Stop desfaz)
    tool::Entity moveEntity{};
    float moveBaseX = 0.f;
    std::uint32_t skipped0 = 0;                  // envios de vista evitados no inicio da medicao
    std::uint32_t builds0 = 0, refits0 = 0;      // contadores da BVH de RT no inicio da medicao
    bool snapshot = false;                       // perf.snapshot/perf.sweep: resultado vai para sweep_ (nao resolve a chave "bench")
    double objsSum = 0, culledSum = 0, culledOccSum = 0, drawsSum = 0;   // somas por quadro (objetos, culling CPU, draw calls)
    std::uint32_t blas0 = 0, tlasB0 = 0, tlasR0 = 0;                    // contadores da BVH de dois niveis no inicio da medicao
    double csmR = 0, csmU = 0, csmD = 0;                                 // cascatas CSM redesenhadas/reusadas/adiadas, soma por quadro
    double physSteps = 0, physStretch = 0, physSim = 0, physReal = 0;    // fisica em Play: passos, esticamento, tempo simulado e real (s)
    std::size_t physFrames = 0, physLimit = 0;                           // quadros em Play medidos / quadros que bateram no limite de passos
  };

  // Contadores do RT de dois niveis e do caminho plano (fallback TOOL_RT_FLAT), em delta (snapshot) ou acumulados (profiler.stats).
  struct RtCnt {
    std::uint32_t blas = 0, tlasB = 0, tlasR = 0, bvhB = 0, bvhR = 0;
    std::uint32_t tlasSah = 0, tlasStruct = 0;   // motivo do rebuild de TLAS (auditoria P0)
    std::uint32_t structCollects = 0, structReason = 255;   // coletas estruturais completas e a ultima chave que as disparou (diagnostico do stutter)
    std::size_t inst = 0;
    bool valid = false, twoLevel = false, flat = false;
  };
  RtCnt rtNow() const {
    RtCnt c;
    c.blas = ed_.blasBuilds; c.tlasB = ed_.tlasBuilds; c.tlasR = ed_.tlasRefits; c.bvhB = ed_.rtBvhBuilds; c.bvhR = ed_.rtBvhRefits;
    c.tlasSah = ed_.tlasBuildSah; c.tlasStruct = ed_.tlasBuildStruct;
    c.structCollects = ed_.rtStructCollects_; c.structReason = ed_.rtStructReasonLast_;
    c.inst = ed_.rt2Inst_.size(); c.valid = ed_.rt2Valid_; c.twoLevel = ed_.gpu.lightPrismTwoLevel(); c.flat = ed_.rtFlat_;
    return c;
  }
  static std::string rtFrag(const RtCnt& c) {   // fragmento JSON sem chaves, comeca com virgula
    return ",\"blasBuilds\":" + std::to_string(c.blas) + ",\"tlasBuilds\":" + std::to_string(c.tlasB) + ",\"tlasRefits\":" + std::to_string(c.tlasR) +
           ",\"bvhBuilds\":" + std::to_string(c.bvhB) + ",\"bvhRefits\":" + std::to_string(c.bvhR) + ",\"rtInst\":" + std::to_string(c.inst) +
           ",\"tlasBuildSah\":" + std::to_string(c.tlasSah) + ",\"tlasBuildStruct\":" + std::to_string(c.tlasStruct) +
           ",\"rtStructCollects\":" + std::to_string(c.structCollects) + ",\"rtStructReason\":" + std::to_string(c.structReason) +
           ",\"rt2Valid\":" + (c.valid ? "true" : "false") + ",\"rtTwoLevel\":" + (c.twoLevel ? "true" : "false") + ",\"rtFlat\":" + (c.flat ? "true" : "false");
  }
  static std::string csmFrag(double r, double u, double d) {
    return ",\"csmRendered\":" + console_detail::jn(r, 2) + ",\"csmReused\":" + console_detail::jn(u, 2) + ",\"csmDeferred\":" + console_detail::jn(d, 2);
  }
  // Fisica em Play: passos por quadro, esticamento medio do passo, tempo simulado / tempo real (1.0 = tempo real, <1 = camera lenta), quadros no limite de passos.
  static std::string physFrag(bool playing, double steps, double stretch, double simRatio, double limit) {
    if (!playing) return ",\"physSteps\":null,\"physStretch\":null,\"physSimRatio\":null,\"physLimit\":null";
    return ",\"physSteps\":" + console_detail::jn(steps, 2) + ",\"physStretch\":" + console_detail::jn(stretch, 2) + ",\"physSimRatio\":" + console_detail::jn(simRatio, 3) + ",\"physLimit\":" + console_detail::jn(limit, 0);
  }
  // Fragmento JSON (comeca com virgula) e linha de texto da janela medida: RT de dois niveis (delta), CSM por quadro e fisica.
  std::pair<std::string, std::string> benchExtra() const {
    RtCnt c = rtNow();
    c.blas -= bench_.blas0; c.tlasB -= bench_.tlasB0; c.tlasR -= bench_.tlasR0; c.bvhB -= bench_.builds0; c.bvhR -= bench_.refits0;
    const double fr = std::max<double>(1.0, static_cast<double>(bench_.samples.size()));
    const double pf = std::max<double>(1.0, static_cast<double>(bench_.physFrames));
    const bool pl = bench_.physFrames > 0;
    const double ratio = bench_.physReal > 0 ? bench_.physSim / bench_.physReal : 0.0;
    std::string j = rtFrag(c) + csmFrag(bench_.csmR / fr, bench_.csmU / fr, bench_.csmD / fr) + physFrag(pl, bench_.physSteps / pf, bench_.physStretch / pf, ratio, static_cast<double>(bench_.physLimit));
    char b[320];
    std::snprintf(b, sizeof b, "RT %s (%s): inst %zu, BLAS +%u, TLAS +%u build/+%u refit, BVH plana +%u build/+%u refit; CSM/quadro: %.2f render, %.2f reuso, %.2f adiado",
                  c.flat ? "plano" : "2 niveis", c.twoLevel ? "GPU 2 niveis" : "GPU plano", c.inst, c.blas, c.tlasB, c.tlasR, c.bvhB, c.bvhR,
                  bench_.csmR / fr, bench_.csmU / fr, bench_.csmD / fr);
    std::string t = b;
    if (pl) {
      std::snprintf(b, sizeof b, "\nfisica: %.2f passos/quadro, esticamento x%.2f, tempo simulado/real %.3f, %zu quadros no limite de passos", bench_.physSteps / pf, bench_.physStretch / pf, ratio, bench_.physLimit);
      t += b;
    }
    return {j, t};
  }

  struct BenchTel {
    std::uint64_t gpuDraws = 0, sceneObjectsDrawn = 0;
    double ramMB = 0, vramMB = 0;
    bool vramOk = false;
    std::size_t warnings = 0, errors = 0;
  };

  static std::string benchJson(const perf_stats::Summary& s, const std::vector<perf_stats::ZoneStat>& top, bool gpuOn, double gpuMs, std::size_t sceneDrawn, std::size_t gameDrawn, const std::string& passes, std::uint32_t bvhBuilds, std::uint32_t bvhRefits, std::uint32_t uploadsSkipped, const BenchTel& tel, const std::string& extra = std::string()) {
    std::string j = "{\"frames\":" + std::to_string(s.frames) + ",\"fps\":" + console_detail::jn(s.fps, 2) +
                    ",\"avgMs\":" + console_detail::jn(s.avgMs) + ",\"minMs\":" + console_detail::jn(s.minMs) + ",\"p50Ms\":" + console_detail::jn(s.p50Ms) + ",\"p95Ms\":" + console_detail::jn(s.p95Ms) +
                    ",\"p99Ms\":" + console_detail::jn(s.p99Ms) + ",\"maxMs\":" + console_detail::jn(s.maxMs) + ",\"stddevMs\":" + console_detail::jn(s.stddevMs) +
                    ",\"over25\":" + std::to_string(s.over25) + ",\"over33\":" + std::to_string(s.over33) +
                    ",\"cpuWorkAvgMs\":" + console_detail::jn(s.workAvgMs) + ",\"cpuWorkMaxMs\":" + console_detail::jn(s.workMaxMs) +
                    ",\"waitAvgMs\":" + console_detail::jn(s.waitAvgMs) + ",\"presentAvgMs\":" + console_detail::jn(s.presentAvgMs) +
                    ",\"gpuMs\":" + (gpuOn ? console_detail::jn(gpuMs) : std::string("null")) +
                    ",\"gpuDraws\":" + std::to_string(tel.gpuDraws) + ",\"sceneObjectsDrawn\":" + std::to_string(tel.sceneObjectsDrawn) +
                    ",\"ramMB\":" + console_detail::jn(tel.ramMB, 1) + ",\"vramMB\":" + (tel.vramOk ? console_detail::jn(tel.vramMB, 1) : std::string("null")) +
                    ",\"warnings\":" + std::to_string(tel.warnings) + ",\"errors\":" + std::to_string(tel.errors) +
                    ",\"sceneDrawnFrames\":" + std::to_string(sceneDrawn) + ",\"gameDrawnFrames\":" + std::to_string(gameDrawn) +
                    ",\"rtBvhBuilds\":" + std::to_string(bvhBuilds) + ",\"rtBvhRefits\":" + std::to_string(bvhRefits) + ",\"viewUploadsSkipped\":" + std::to_string(uploadsSkipped) + extra + ",\"topZones\":[";
    for (std::size_t i = 0; i < top.size(); ++i)
      j += std::string(i ? "," : "") + "{\"name\":" + console_detail::q(top[i].name) + ",\"avgMs\":" + console_detail::jn(top[i].avgMs) + ",\"maxMs\":" + console_detail::jn(top[i].maxMs) + "}";
    return j + "],\"passes\":" + passes + "}";
  }

  // Media por quadro de cada passe: CPU (gravar e enviar) e GPU. Vazio sem TOOL_GPU_TIMERS=1.
  std::string passesJson() const {
    if (!bench_.gpuTimers || bench_.samples.empty()) return "[]";
    const double n = static_cast<double>(bench_.samples.size());
    struct Pass { double cpu = 0, cpuMax = 0, gpu = 0; };
    std::map<std::string, Pass> all;
    for (const auto& e : tool::passCpuLog().entries) { all[e.name].cpu = e.sum / n; all[e.name].cpuMax = e.max; }
    for (const auto& e : bench_.gpuPass) all[e.first].gpu = e.second / n;
    std::string j = "[";
    for (const auto& e : all)
      j += std::string(j.size() > 1 ? "," : "") + "{\"name\":" + console_detail::q(e.first) + ",\"cpuMs\":" + console_detail::jn(e.second.cpu) + ",\"cpuMaxMs\":" + console_detail::jn(e.second.cpuMax) + ",\"gpuMs\":" + console_detail::jn(e.second.gpu) + "}";
    return j + "]";
  }

  static std::string benchText(const perf_stats::Summary& s, std::size_t sceneDrawn, std::size_t gameDrawn, const BenchTel& tel) {
    char vram[32];
    if (tel.vramOk) std::snprintf(vram, sizeof vram, "%.0f MB", tel.vramMB);
    else std::snprintf(vram, sizeof vram, "N/A");
    char b[512];
    std::snprintf(b, sizeof b,
                  "bench: %zu quadros, %.1f fps, avg %.2f ms, min %.2f, p50 %.2f, p95 %.2f, p99 %.2f, max %.2f, desvio %.2f, >25ms %zu, >33ms %zu, cpu work %.2f ms, gpu draws %llu, objs %llu, RAM %.0f MB, VRAM %s, warnings %zu, errors %zu, vistas desenhadas: Scene %zu, Game %zu",
                  s.frames, s.fps, s.avgMs, s.minMs, s.p50Ms, s.p95Ms, s.p99Ms, s.maxMs, s.stddevMs, s.over25, s.over33, s.workAvgMs,
                  static_cast<unsigned long long>(tel.gpuDraws), static_cast<unsigned long long>(tel.sceneObjectsDrawn),
                  tel.ramMB, vram, tel.warnings, tel.errors, sceneDrawn, gameDrawn);
    return b;
  }

  void resetProfiler() {
    FrameProfiler& p = ed_.prof;
    p.head = 0;
    p.filled = 0;
    p.frameMs.fill(0.f);
    p.workMs.fill(0.f);
    for (auto& z : p.zoneMs) z.fill(0.f);
  }

  void startBenchRun() {
    bench_.active = true;
    bench_.samples.clear();
    bench_.samples.reserve(bench_.frames);
    bench_.zones.assign(static_cast<std::size_t>(Zone::Count), {});
    for (std::size_t z = 0; z < bench_.zones.size(); ++z) bench_.zones[z].name = console_detail::trimName(zoneName(static_cast<Zone>(z)));
    bench_.gpuSum = 0;
    bench_.gpuFrameSum = 0;
    bench_.presFlush = bench_.presSwap = bench_.presWait = bench_.gpuIdle = bench_.presFinish = 0;
    bench_.gpuN = 0;
    bench_.gpuPass.clear();
    tool::passCpuLog().clear();
    bench_.sceneDrawn = bench_.gameDrawn = 0;
    bench_.builds0 = ed_.rtBvhBuilds; bench_.refits0 = ed_.rtBvhRefits; bench_.skipped0 = ed_.viewUploadsSkipped;
    bench_.blas0 = ed_.blasBuilds; bench_.tlasB0 = ed_.tlasBuilds; bench_.tlasR0 = ed_.tlasRefits;
    bench_.gpuTimers = ed_.gpuDev && ed_.gpuDev->gpuTimersEnabled();
    resetProfiler();
    bench_.lastIdx = ed_.prof.frameIndex;
    if (bench_.orbit) {
      std::string note;
      if (orbit_.active) orbit_.active = false;
      beginOrbit(bench_.graus, bench_.frames, nullptr, nullptr, note);
    }
    ed_.requestFrame();
  }

  void stepBench() {
    if (!bench_.active) return;
    FrameProfiler& p = ed_.prof;
    if (p.frameIndex == bench_.lastIdx) return;   // nenhum quadro novo
    bench_.lastIdx = p.frameIndex;
    const int i = (p.head + FrameProfiler::kHistory - 1) % FrameProfiler::kHistory;
    perf_stats::FrameSample s;
    s.frameMs = p.frameMs[static_cast<std::size_t>(i)];
    s.workMs = p.workMs[static_cast<std::size_t>(i)];
    s.presentMs = p.zoneMs[static_cast<std::size_t>(Zone::Present)][static_cast<std::size_t>(i)];
    s.waitMs = std::max(0.f, s.frameMs - s.workMs - s.presentMs);
    bench_.samples.push_back(s);
    for (std::size_t z = 0; z < bench_.zones.size(); ++z) bench_.zones[z].ms.push_back(p.zoneMs[z][static_cast<std::size_t>(i)]);
    if (p.zoneMs[static_cast<std::size_t>(Zone::SceneRender)][static_cast<std::size_t>(i)] > 0.f) ++bench_.sceneDrawn;
    if (p.zoneMs[static_cast<std::size_t>(Zone::GameRender)][static_cast<std::size_t>(i)] > 0.f) ++bench_.gameDrawn;
    bench_.objsSum += p.last.draws; bench_.culledSum += p.last.culled; bench_.culledOccSum += p.last.culledOcc;
    bench_.drawsSum += static_cast<double>(ed_.renderFrameStats.backendTotal().backendDrawCalls);
    { const auto sc = ed_.renderFrameStats.shadowCacheTotal();   // por quadro: renderFrameStats zera a cada quadro
      bench_.csmR += static_cast<double>(sc.csmCascadesRendered); bench_.csmU += static_cast<double>(sc.csmCascadesReused); bench_.csmD += static_cast<double>(sc.csmCascadesDeferred); }
    if (ed_.playing) {   // stats da fisica sao do ultimo Simulate: so valem em Play
      const auto& ps = ed_.play.world.stats;
      ++bench_.physFrames; bench_.physSteps += ps.steps; bench_.physStretch += ps.stepStretch; bench_.physSim += ps.simulatedSec;
      bench_.physReal += static_cast<double>(s.frameMs) * 1e-3;
      if (ps.hitStepLimit) ++bench_.physLimit;
    }
    if (ed_.gpuDev) { const auto pt = ed_.gpuDev->presentTimes(); bench_.presFlush += pt.flush; bench_.presSwap += pt.swap; bench_.presWait += pt.gpuWait; bench_.presFinish += pt.finish; bench_.gpuIdle += ed_.gpuDev->gpuIdleMs(); }
    if (bench_.gpuTimers && ed_.gpuDev) {
      double sum = 0;
      for (const auto& z : ed_.gpuDev->gpuZones()) { if (z.first != "rt_accum") sum += z.second; bench_.gpuPass[z.first] += z.second; }   // shortcut: rt_accum fica dentro de rt_lightprism/rt_screen (nao soma em dobro); zona aninhada nova entra aqui
      bench_.gpuSum += sum;
      bench_.gpuFrameSum += ed_.gpuDev->gpuFrameMs();
      ++bench_.gpuN;
    }
    if (bench_.move && ed_.playing && ed_.scene.world().alive(bench_.moveEntity))
      if (Transform* t = ed_.scene.world().get<Transform>(bench_.moveEntity))
        t->pos[0] = bench_.moveBaseX + 0.5f * std::sin(0.1f * static_cast<float>(bench_.samples.size()));
    ed_.requestFrame();
    if (bench_.samples.size() < bench_.frames) return;
    finishBenchRun();
  }

  void finishBenchRun() {
    bench_.active = false;
    if (orbit_.active && bench_.orbit) orbit_.active = false;
    const perf_stats::Summary s = perf_stats::summarize(bench_.samples);
    // Present (VSync) nao entra no ranking: e espera, nao trabalho.
    std::vector<perf_stats::ZoneSeries> ranked;
    for (std::size_t z = 0; z < bench_.zones.size(); ++z)
      if (static_cast<Zone>(z) != Zone::Present) ranked.push_back(bench_.zones[z]);
    const auto top = perf_stats::topZones(ranked, 8);
    if (bench_.snapshot) { finishSnapshot(s, top); return; }
    BenchTel tel;
    tel.gpuDraws = ed_.renderFrameStats.backendTotal().backendDrawCalls;
    tel.sceneObjectsDrawn = ed_.prof.last.draws;
    tel.ramMB = processMemoryMB();
    ed_.prof.sys.wait();
    const auto& sysSnap = ed_.prof.sys.get();
    tel.vramOk = sysSnap.vramOk;
    tel.vramMB = sysSnap.vramUsedMB;
    tel.warnings = tool::debug().count(tool::Severity::Warning);
    tel.errors = tool::debug().count(tool::Severity::Error);
    const std::string j = benchJson(s, top, bench_.gpuTimers && bench_.gpuN > 0, bench_.gpuN ? bench_.gpuSum / static_cast<double>(bench_.gpuN) : 0.0, bench_.sceneDrawn, bench_.gameDrawn, passesJson(), ed_.rtBvhBuilds - bench_.builds0, ed_.rtBvhRefits - bench_.refits0, ed_.viewUploadsSkipped - bench_.skipped0, tel, benchExtra().first);
    const std::string t = benchText(s, bench_.sceneDrawn, bench_.gameDrawn, tel) + "\n" + benchExtra().second;
    if (bench_.compare && bench_.phase == 0) {
      bench_.firstJson = j;
      bench_.firstText = t;
      bench_.phase = 1;
      bench_.savedSceneVisible = !viewVisible || viewVisible(false);
      bench_.savedShowScene = ed_.showScene;
      if (showView) showView(true);   // fechar a Scene nao basta: a Game pode estar numa aba inativa
      // Na mesma folha do dock, ativar a Game ja esconde a Scene; so fecha (muda o layout) se as duas aparecem lado a lado.
      if (!viewVisible || viewVisible(false)) ed_.showScene = false;
      startBenchRun();
      return;
    }
    if (bench_.compare) {
      ed_.showScene = bench_.savedShowScene;
      if (bench_.savedSceneVisible && showView) showView(false);
      const std::string json = "{\"asIs\":" + bench_.firstJson + ",\"gameOnly\":" + j + "}";
      const std::string text = "compare (cena como esta)\n" + bench_.firstText + "\ncompare (so vista Game)\n" + t;
      bench_.compare = false;
      exec_.resolveKey("bench", console_cmd::okText(text, json));
    } else {
      exec_.resolveKey("bench", console_cmd::okText(t, j));
    }
  }

  // ---------------------------------------------------------------- rt.dump (Q-199)
  // Uma captura por quadro: stepRtDump consome a do quadro anterior e arma a do proximo (o GpuRenderer so muda o passe de RT armado).
  struct RtDumpJob {
    bool active = false;
    std::string dir;
    unsigned frames = 256, taken = 0, wait = 0;   // taken: capturas feitas (0 = a ruidosa; 1..frames = a referencia)
    std::vector<float> noisy, sum;
  };
  RtDumpJob rtDump_;

  void rtDumpFinish(const console_cmd::Result& r) {
    rtDump_ = RtDumpJob{};
    ed_.gpu.rtDump() = tool::GpuRenderer::RtDumpCap{};   // solta os vetores grandes e desarma
    exec_.resolveKey("rtdump", r);
  }

  void stepRtDump() {
    if (!rtDump_.active) return;
    auto& j = rtDump_;
    auto& c = ed_.gpu.rtDump();
    if (c.fail) { rtDumpFinish(console_cmd::fail("error", "rt.dump: leitura da GPU falhou (backend sem readBuffer/readTexture?)")); return; }
    if (c.ready) {
      c.ready = false; j.wait = 0;
      if (j.taken == 0) { j.noisy = c.giao; j.sum.assign(c.giao.size(), 0.f); }
      else {
        if (c.giao.size() != j.sum.size()) { rtDumpFinish(console_cmd::fail("error", "rt.dump: a resolucao do RT mudou durante a captura")); return; }
        for (size_t i = 0; i < j.sum.size(); ++i) j.sum[i] += c.giao[i];
      }
      if (++j.taken > j.frames) {
        for (float& v : j.sum) v /= static_cast<float>(j.frames);
        const std::string err = rt_dump::write(j.dir, c, j.noisy, j.sum, j.frames, ed_.sceneInfo.name);
        if (!err.empty()) { rtDumpFinish(console_cmd::fail("error", "rt.dump: " + err)); return; }
        const std::string msg = "rt.dump: " + std::to_string(c.w) + "x" + std::to_string(c.h) + " " + (c.lp ? "lightprism" : "dxr") + ", ref " + std::to_string(j.frames) + " quadros em " + j.dir;
        rtDumpFinish(console_cmd::okText(msg, "{\"dir\":" + console_detail::q(j.dir) + ",\"width\":" + std::to_string(c.w) + ",\"height\":" + std::to_string(c.h) + ",\"frames\":" + std::to_string(j.frames) + "}"));
        return;
      }
    } else if (c.armed) {
      if (++j.wait > 120) { rtDumpFinish(console_cmd::fail("no_rt", "rt.dump: nenhum passe de RT com GI/AO rodou (ligue feature rt.gi ou rt.ao e rtBackend 1 ou 2)")); return; }
      return;
    }
    // Arma a proxima: a ruidosa usa uma semente fora da faixa da referencia (1..frames), para nao se repetir nela.
    c.armed = true; c.ready = false; c.wantAux = j.taken == 0;
    c.seed = j.taken == 0 ? 100001u : j.taken;
  }

  // ---------------------------------------------------------------- profiler.export (mesmo arquivo do botao Exportar)
  void stepExport() {
    if (!exportActive_) return;
    const bool still = profilerExporting && profilerExporting();
    const double waited = std::chrono::duration<double>(std::chrono::steady_clock::now() - exportStart_).count();
    if (still && waited < 30.0) { ed_.requestFrame(); return; }
    exportActive_ = false;
    const std::string st = profilerExportStatus ? profilerExportStatus() : std::string();
    if (still) { exec_.resolveKey("export", console_cmd::fail("error", "profiler.export: tempo esgotado")); return; }
    if (st.rfind("Saved: ", 0) == 0) {
      std::string md = st.substr(7), csv;
      const std::size_t andPos = md.find(" and ");
      if (andPos != std::string::npos) { csv = md.substr(andPos + 5); md = md.substr(0, andPos); }
      exec_.resolveKey("export", console_cmd::okText("profiler.export: " + md, "{\"md\":" + console_detail::q(md) + ",\"csv\":" + console_detail::q(csv) + "}"));
    } else {
      exec_.resolveKey("export", console_cmd::fail("error", st.empty() ? "profiler.export: sem resultado" : st));
    }
  }

  // ---------------------------------------------------------------- perf.snapshot / perf.sweep (mesma medicao do perf.bench, sem orbit)
  struct Snap {
    std::size_t frames = 0;
    double presFlushMs = 0, presSwapMs = 0, presWaitMs = 0, gpuIdleMs = 0, presFinishMs = 0, presZoneMs = 0;
    double fps = 0, avgMs = 0, p99Ms = 0, workMs = 0, gpuMs = 0, gpuFrameMs = 0, draws = 0, objs = 0, culled = 0, culledOcc = 0, vramMB = 0;
    bool gpuOk = false, vramOk = false;
    std::size_t rtTris = 0;
    std::string extraJson, extraText;   // RT de dois niveis, CSM e fisica (benchExtra)
    std::vector<perf_stats::ZoneStat> cpuTop;
    std::vector<std::pair<std::string, double>> gpuTop;
  };
  struct Sweep {
    bool active = false, single = false, json = false;
    std::vector<std::string> steps;   // "" = baseline minimal; "=" = so medir (perf.snapshot)
    std::size_t idx = 0;
    int phase = 0;                    // 0 aplica o passo, 1 aquecimento, 2 medindo
    long long frames = 120, warm = 30, warmLeft = 0;
    std::uint64_t lastIdx = 0;
    RenderSettings saved;             // copia inteira: restaurar e uma atribuicao
    bool savedSss = false, savedSky = false, savedDirty = false;
    std::vector<Snap> results;
  };
  static constexpr std::uint64_t kScriptOrigin = 1ull << 40;

  console_features::Ctx featCtx() {
    return {&ed_.sceneInfo.render, &ed_.sceneInfo.sky.enabled, &ed_.sssCurve.enabled, &ed_.fpsMode, &ed_.vsync, &ed_.renderScale, &ed_.renderScaleSet};
  }
  void featApplied() { ed_.settingsDirty = true; ed_.fpsDirty = true; ed_.requestViews(); ed_.requestFrame(); }

  void beginTimers() {   // timers de GPU so durante a medicao; o estado anterior volta no fim
    if (ed_.gpuDev && ed_.gpuDev->gpuTimersSupported() && !ed_.gpuDev->gpuTimersEnabled()) { ed_.gpuDev->setGpuTimers(true); timersTemp_ = true; }
  }
  void endTimers() {
    if (timersTemp_ && ed_.gpuDev) ed_.gpuDev->setGpuTimers(false);
    timersTemp_ = false;
  }

  Snap makeSnap(const perf_stats::Summary& s, std::vector<perf_stats::ZoneStat> top) {
    Snap n;
    const double fr = std::max<double>(1.0, static_cast<double>(s.frames));
    n.frames = s.frames; n.fps = s.fps; n.avgMs = s.avgMs; n.p99Ms = s.p99Ms; n.workMs = s.workAvgMs;
    n.draws = bench_.drawsSum / fr; n.objs = bench_.objsSum / fr; n.culled = bench_.culledSum / fr; n.culledOcc = bench_.culledOccSum / fr;
    n.cpuTop = std::move(top);
    n.presFlushMs = bench_.presFlush / fr; n.presSwapMs = bench_.presSwap / fr; n.presWaitMs = bench_.presWait / fr; n.gpuIdleMs = bench_.gpuIdle / fr; n.presFinishMs = bench_.presFinish / fr; n.presZoneMs = s.presentAvgMs;
    if (bench_.gpuTimers && bench_.gpuN > 0) {
      n.gpuOk = true;
      n.gpuMs = bench_.gpuSum / static_cast<double>(bench_.gpuN);
      n.gpuFrameMs = bench_.gpuFrameSum / static_cast<double>(bench_.gpuN);
      for (const auto& e : bench_.gpuPass) n.gpuTop.emplace_back(e.first, e.second / static_cast<double>(bench_.gpuN));
      std::sort(n.gpuTop.begin(), n.gpuTop.end(), [](const auto& a, const auto& b) { return a.second != b.second ? a.second > b.second : a.first < b.first; });
      if (n.gpuTop.size() > 12) n.gpuTop.resize(12);
    }
    n.rtTris = ed_.rtBuiltTris_;
    { auto ex = benchExtra(); n.extraJson = std::move(ex.first); n.extraText = std::move(ex.second); }
    ed_.prof.sys.wait();
    n.vramOk = ed_.prof.sys.get().vramOk;
    n.vramMB = ed_.prof.sys.get().vramUsedMB;
    return n;
  }

  static std::string snapText(const Snap& n) {
    char b[400];
    std::snprintf(b, sizeof b, "snapshot: %zu quadros, %.1f fps, avg %.2f ms, p99 %.2f ms, cpu work %.2f ms, gpu %s\ndraw calls %.0f, objetos desenhados %.0f, culled CPU %.0f (frustum %.0f, oclusao %.0f), RT BVH tris %zu, VRAM ",
                  n.frames, n.fps, n.avgMs, n.p99Ms, n.workMs, n.gpuOk ? (console_detail::jn(n.gpuMs, 2) + " ms").c_str() : "n/a", n.draws, n.objs, n.culled, n.culled - n.culledOcc, n.culledOcc, n.rtTris);
    std::string t = b;
    t += n.vramOk ? console_detail::jn(n.vramMB, 0) + " MB" : std::string("N/A");
    if (n.gpuOk && n.gpuFrameMs > 0) { std::snprintf(b, sizeof b, "\ngpu quadro inteiro %.2f ms, soma das zonas %.2f ms, cobertura %.1f%%", n.gpuFrameMs, n.gpuMs, 100.0 * n.gpuMs / n.gpuFrameMs); t += b; }
    std::snprintf(b, sizeof b, "\npresent: flush %.2f ms, swap %.2f ms, espera de fence %.2f ms, fim de quadro %.2f ms, resto da zona Present (fora do RHI) %.2f ms, GPU ociosa entre quadros %.2f ms", n.presFlushMs, n.presSwapMs, n.presWaitMs, n.presFinishMs, n.presZoneMs - n.presFlushMs - n.presSwapMs - n.presWaitMs - n.presFinishMs, n.gpuIdleMs); t += b;
    t += "\ncpu top:";
    for (const auto& z : n.cpuTop) t += " " + z.name + "=" + console_detail::jn(z.avgMs, 2);
    t += "\ngpu top:";
    if (!n.gpuOk) t += " indisponivel (backend sem timestamps)";
    for (const auto& z : n.gpuTop) t += " " + z.first + "=" + console_detail::jn(z.second, 2);
    t += "\n" + n.extraText;
    return t;
  }

  static std::string snapJson(const Snap& n) {
    std::string j = "{\"frames\":" + std::to_string(n.frames) + ",\"fps\":" + console_detail::jn(n.fps, 2) + ",\"avgMs\":" + console_detail::jn(n.avgMs) + ",\"p99Ms\":" + console_detail::jn(n.p99Ms) + ",\"cpuWorkMs\":" + console_detail::jn(n.workMs) +
                    ",\"gpuMs\":" + (n.gpuOk ? console_detail::jn(n.gpuMs) : std::string("null")) + ",\"gpuFrameMs\":" + (n.gpuOk ? console_detail::jn(n.gpuFrameMs) : std::string("null")) + ",\"gpuCoverage\":" + (n.gpuOk && n.gpuFrameMs > 0 ? console_detail::jn(n.gpuMs / n.gpuFrameMs) : std::string("null")) + ",\"presentFlushMs\":" + console_detail::jn(n.presFlushMs) + ",\"presentSwapMs\":" + console_detail::jn(n.presSwapMs) + ",\"presentFenceMs\":" + console_detail::jn(n.presWaitMs) + ",\"presentFinishMs\":" + console_detail::jn(n.presFinishMs) + ",\"presentZoneMs\":" + console_detail::jn(n.presZoneMs) + ",\"gpuIdleMs\":" + console_detail::jn(n.gpuIdleMs) + ",\"drawCalls\":" + console_detail::jn(n.draws, 1) + ",\"objectsDrawn\":" + console_detail::jn(n.objs, 1) + ",\"culledCpu\":" + console_detail::jn(n.culled, 1) +
                    ",\"culledFrustum\":" + console_detail::jn(n.culled - n.culledOcc, 1) + ",\"culledOcclusion\":" + console_detail::jn(n.culledOcc, 1) + ",\"rtBvhTris\":" + std::to_string(n.rtTris) + n.extraJson +
                    ",\"vramMB\":" + (n.vramOk ? console_detail::jn(n.vramMB, 1) : std::string("null")) + ",\"cpuTop\":[";
    for (std::size_t i = 0; i < n.cpuTop.size(); ++i) j += std::string(i ? "," : "") + "{\"name\":" + console_detail::q(n.cpuTop[i].name) + ",\"avgMs\":" + console_detail::jn(n.cpuTop[i].avgMs) + "}";
    j += "],\"gpuTop\":[";
    for (std::size_t i = 0; i < n.gpuTop.size(); ++i) j += std::string(i ? "," : "") + "{\"name\":" + console_detail::q(n.gpuTop[i].first) + ",\"avgMs\":" + console_detail::jn(n.gpuTop[i].second) + "}";
    return j + "]}";
  }

  // Fim da janela medida de um passo: guarda o resultado e segue para o proximo (ou fecha o roteiro).
  void finishSnapshot(const perf_stats::Summary& s, std::vector<perf_stats::ZoneStat> top) {
    bench_.active = false;
    bench_.snapshot = false;
    sweep_.results.push_back(makeSnap(s, std::move(top)));
    ++sweep_.idx;
    sweep_.phase = 0;
    if (sweep_.idx >= sweep_.steps.size()) finishSweep(console_cmd::Result{});
  }

  // Restaura tudo (uma atribuicao do RenderSettings) e responde. `err` com ok=false aborta com o erro.
  void finishSweep(const console_cmd::Result& err) {
    ed_.sceneInfo.render = sweep_.saved;
    ed_.sceneInfo.sky.enabled = sweep_.savedSky;
    ed_.sssCurve.enabled = sweep_.savedSss;
    ed_.settingsDirty = sweep_.savedDirty;   // em memoria: nada e gravado, e a cena nao fica marcada como alterada por causa do sweep
    ed_.requestViews();
    endTimers();
    sweep_.active = false;
    bench_.active = false;
    bench_.snapshot = false;
    if (!err.ok) { exec_.resolveKey("bench", err); return; }
    const auto& R = sweep_.results;
    if (sweep_.single) {
      const std::string t = snapText(R[0]);
      exec_.resolveKey("bench", console_cmd::okText(t, snapJson(R[0])));
      return;
    }
    std::string t = "perf.sweep: " + std::to_string(sweep_.frames) + " quadros por passo, aquecimento " + std::to_string(sweep_.warm) + "\nfeature             avg ms  delta ms   p99 ms   gpu ms\n";
    std::string j = "{\"frames\":" + std::to_string(sweep_.frames) + ",\"warmup\":" + std::to_string(sweep_.warm) + ",\"steps\":[";
    for (std::size_t i = 0; i < R.size(); ++i) {
      const std::string name = sweep_.steps[i].empty() ? std::string("baseline(minimal)") : "+" + sweep_.steps[i];
      const double delta = R[i].avgMs - R[0].avgMs;
      char b[160];
      std::snprintf(b, sizeof b, "%-18s %8.2f %9.2f %8.2f %8s\n", name.c_str(), R[i].avgMs, delta, R[i].p99Ms, R[i].gpuOk ? console_detail::jn(R[i].gpuMs, 2).c_str() : "n/a");
      t += b;
      j += std::string(i ? "," : "") + "{\"feature\":" + console_detail::q(sweep_.steps[i].empty() ? "baseline" : sweep_.steps[i]) + ",\"avgMs\":" + console_detail::jn(R[i].avgMs) + ",\"deltaMs\":" + console_detail::jn(delta) + ",\"p99Ms\":" + console_detail::jn(R[i].p99Ms) +
           ",\"fps\":" + console_detail::jn(R[i].fps, 2) + ",\"gpuMs\":" + (R[i].gpuOk ? console_detail::jn(R[i].gpuMs) : std::string("null")) + "}";
    }
    j += "]}";
    exec_.resolveKey("bench", console_cmd::okText(sweep_.json ? j : t.substr(0, t.size() - 1), j));
  }

  void stepSweep() {
    if (!sweep_.active || bench_.active) return;
    if (sweep_.phase == 0) {
      if (!sweep_.single) {
        auto c = featCtx();
        const std::string e = console_features::applySweepStep(c, sweep_.steps[sweep_.idx]);
        if (!e.empty()) { finishSweep(console_cmd::fail("error", "perf.sweep: " + e)); return; }
        ed_.requestViews();
      }
      sweep_.warmLeft = sweep_.warm;
      sweep_.lastIdx = ed_.prof.frameIndex;
      sweep_.phase = 1;
    }
    if (ed_.prof.frameIndex != sweep_.lastIdx) { sweep_.lastIdx = ed_.prof.frameIndex; if (sweep_.warmLeft > 0) --sweep_.warmLeft; }
    ed_.requestFrame();
    if (sweep_.warmLeft > 0) return;
    const long long f = sweep_.frames;
    bench_ = Bench{};
    bench_.frames = static_cast<std::uint32_t>(f);
    bench_.snapshot = true;
    sweep_.phase = 2;
    startBenchRun();
  }

  bool beginSweep(const std::vector<std::string>& steps, bool single, const console_features::SnapArgs& a) {
    sweep_ = Sweep{};
    sweep_.steps = steps;
    sweep_.single = single;
    sweep_.json = a.json;
    sweep_.frames = a.frames;
    sweep_.warm = a.warmup >= 0 ? a.warmup : (single ? 3 : 30);   // snapshot: so deixa os timers de GPU comecarem; sweep: deixa o efeito novo iniciar (BVH, sondas)
    sweep_.saved = ed_.sceneInfo.render;
    sweep_.savedSss = ed_.sssCurve.enabled;
    sweep_.savedSky = ed_.sceneInfo.sky.enabled;
    sweep_.savedDirty = ed_.settingsDirty;
    sweep_.active = true;
    beginTimers();
    ed_.requestFrame();
    return true;
  }

  // ---------------------------------------------------------------- perf.soak (Q-157): corrida longa com a camera orbitando
  struct Soak {
    bool active = false;
    double seconds = 60, graus = 0.5;
    std::chrono::steady_clock::time_point t0, lastMem;
    std::uint64_t lastIdx = 0;
    std::size_t frames = 0, over25 = 0, over167 = 0;
    double sumMs = 0, worstMs = 0, worstAt = 0, worstZoneMs = 0, ram0 = 0, ramPeak = 0, vram0 = 0;
    std::uint64_t worstFrame = 0;
    std::string worstZone;
    std::vector<unsigned> min25, min167;   // quedas por minuto de relogio
  };

  double soakElapsed() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - soak_.t0).count(); }

  void stepSoak() {
    if (!soak_.active) return;
    FrameProfiler& p = ed_.prof;
    ed_.requestFrame();
    if (p.frameIndex != soak_.lastIdx) {
      soak_.lastIdx = p.frameIndex;
      const std::size_t i = static_cast<std::size_t>((p.head + FrameProfiler::kHistory - 1) % FrameProfiler::kHistory);
      const double ms = p.frameMs[i];
      const double el = soakElapsed();
      const std::size_t m = static_cast<std::size_t>(el / 60.0);
      if (soak_.min25.size() <= m) { soak_.min25.resize(m + 1, 0); soak_.min167.resize(m + 1, 0); }
      ++soak_.frames;
      soak_.sumMs += ms;
      if (ms > 25.0) { ++soak_.over25; ++soak_.min25[m]; }
      if (ms > 16.7) { ++soak_.over167; ++soak_.min167[m]; }
      if (ms > soak_.worstMs) {   // pior quadro: guarda a zona de CPU mais cara desse quadro (Present e espera, fica fora)
        soak_.worstMs = ms; soak_.worstFrame = p.frameIndex; soak_.worstAt = el; soak_.worstZone.clear(); soak_.worstZoneMs = 0;
        for (std::size_t z = 0; z < static_cast<std::size_t>(Zone::Count); ++z) {
          if (static_cast<Zone>(z) == Zone::Present) continue;
          const double v = p.zoneMs[z][i];
          if (v > soak_.worstZoneMs) { soak_.worstZoneMs = v; soak_.worstZone = console_detail::trimName(zoneName(static_cast<Zone>(z))); }
        }
      }
    }
    if (std::chrono::duration<double>(std::chrono::steady_clock::now() - soak_.lastMem).count() >= 1.0) {
      soak_.lastMem = std::chrono::steady_clock::now();
      soak_.ramPeak = std::max(soak_.ramPeak, processMemoryMB());
    }
    if (soakElapsed() >= soak_.seconds) finishSoak();
  }

  void finishSoak() {
    soak_.active = false;
    orbit_.active = false;
    const double ram1 = processMemoryMB();
    soak_.ramPeak = std::max(soak_.ramPeak, ram1);
    ed_.prof.sys.wait();
    const bool vOk = ed_.prof.sys.get().vramOk;
    const double vram1 = ed_.prof.sys.get().vramUsedMB;
    const double el = std::max(1e-3, soakElapsed()), mins = el / 60.0;
    const double avg = soak_.frames ? soak_.sumMs / static_cast<double>(soak_.frames) : 0.0;
    char b[900];
    std::snprintf(b, sizeof b,
                  "perf.soak: %.0f s, %zu quadros, avg %.2f ms (%.1f fps)\nquedas por minuto: >25 ms %.2f/min (%zu no total), >16.7 ms %.2f/min (%zu no total)\n"
                  "pior quadro: %.2f ms (quadro %llu, em t=%.1f s), zona mais cara dele: %s %.2f ms\nmemoria: RAM %.0f -> %.0f MB (%+.0f, pico %.0f), VRAM %s",
                  el, soak_.frames, avg, avg > 0 ? 1000.0 / avg : 0.0, static_cast<double>(soak_.over25) / mins, soak_.over25, static_cast<double>(soak_.over167) / mins, soak_.over167,
                  soak_.worstMs, static_cast<unsigned long long>(soak_.worstFrame), soak_.worstAt, soak_.worstZone.empty() ? "n/a" : soak_.worstZone.c_str(), soak_.worstZoneMs,
                  soak_.ram0, ram1, ram1 - soak_.ram0, soak_.ramPeak, vOk ? (console_detail::jn(soak_.vram0, 0) + " -> " + console_detail::jn(vram1, 0) + " MB (" + console_detail::jn(vram1 - soak_.vram0, 0) + ")").c_str() : "N/A");
    std::string j = "{\"seconds\":" + console_detail::jn(el, 1) + ",\"frames\":" + std::to_string(soak_.frames) + ",\"avgMs\":" + console_detail::jn(avg) +
                    ",\"over25\":" + std::to_string(soak_.over25) + ",\"over167\":" + std::to_string(soak_.over167) +
                    ",\"over25PerMin\":" + console_detail::jn(static_cast<double>(soak_.over25) / mins, 3) + ",\"over167PerMin\":" + console_detail::jn(static_cast<double>(soak_.over167) / mins, 3) +
                    ",\"worstMs\":" + console_detail::jn(soak_.worstMs) + ",\"worstFrame\":" + std::to_string(soak_.worstFrame) + ",\"worstAtSec\":" + console_detail::jn(soak_.worstAt, 1) +
                    ",\"worstZone\":" + console_detail::q(soak_.worstZone) + ",\"worstZoneMs\":" + console_detail::jn(soak_.worstZoneMs) +
                    ",\"ramStartMB\":" + console_detail::jn(soak_.ram0, 1) + ",\"ramEndMB\":" + console_detail::jn(ram1, 1) + ",\"ramPeakMB\":" + console_detail::jn(soak_.ramPeak, 1) +
                    ",\"vramStartMB\":" + (vOk ? console_detail::jn(soak_.vram0, 1) : std::string("null")) + ",\"vramEndMB\":" + (vOk ? console_detail::jn(vram1, 1) : std::string("null")) + ",\"perMinute\":[";
    for (std::size_t m = 0; m < soak_.min25.size(); ++m) j += std::string(m ? "," : "") + "{\"over25\":" + std::to_string(soak_.min25[m]) + ",\"over167\":" + std::to_string(soak_.min167[m]) + "}";
    exec_.resolveKey("bench", console_cmd::okText(b, j + "]}"));
  }

  // ---------------------------------------------------------------- roteiro
  void stepScript() {
    if (!scriptActive_) return;
    while (scriptIdx_ < scriptLines_.size() && exec_.queued() < 32) {
      console_exec::Request rq;
      rq.origin = kScriptOrigin;
      rq.line = scriptLines_[scriptIdx_++];
      rq.maxPerm = Perm::Edit;
      exec_.submit(std::move(rq));
    }
  }

  // ---------------------------------------------------------------- registro dos comandos
  void registerCommands();

  struct PendingConfirm {
    std::uint64_t id = 0;
    std::uint64_t origin = 0;
    std::int64_t reqId = 0;
    std::string cmd;
    std::string tool;
    std::string argsJson;
    std::string summary;
    std::string title;
    std::string message;
    std::string deferKey;
    double deadlineSec = 0.0;
    bool shown = false;
  };

  Editor& ed_;
  console_cmd::Registry reg_;
  console_exec::Executor exec_;
  console_server::ConsoleServer server_;
  ConsoleAudit audit_;
  console_proto::DeniedAggregator denied_;
  mcp_files::FileUndoStack fileUndo_;
  std::deque<PendingConfirm> pendingConfirms_;
  std::uint64_t nextConfirmId_ = 1;
  Orbit orbit_;
  Bench bench_;
  Sweep sweep_;
  Soak soak_;
  bool timersTemp_ = false;
  std::vector<std::string> scriptLines_;
  std::size_t scriptIdx_ = 0;
  bool scriptActive_ = false;
  bool exportActive_ = false;
  std::size_t deliveredCount_ = 0;
  std::vector<std::string> deliveredTexts_;
  std::chrono::steady_clock::time_point exportStart_;
  struct SavedCam { bool valid = false; tool::Entity e{}; Transform tf{}; bool hadSnapshot = false; } saved_;
};

inline void ConsoleHost::registerCommands() {
  using namespace console_cmd;
  using namespace console_detail;
  console_cmd::addBuiltins(reg_, [this]() { ed_.console.clear(); ++ed_.consoleSerial; });

  // ------------------------------------------------------------------ Etapa B: leitura
  reg_.add(Command{"scene.list", "scene", "lista as entidades da cena (nome, indice, componentes); max=N limita (padrao 500)", Perm::Read,
                   {Arg{"max", false, "maximo de entidades na resposta (1..100000)"}},
                   [this](const Parsed& p) -> Result {
    long long maxN = 500;
    if (const std::string* m = arg(p, {"max"}, "max")) if (!parseInt(*m, maxN) || maxN < 1 || maxN > 100000) return fail("bad_arg", "max: inteiro de 1 a 100000");
    auto& w = ed_.scene.world();
    std::string data = "[", text;
    std::size_t total = 0, shown = 0;
    w.eachRead<Name>([&](tool::Entity e, const Name& nm) {
      ++total;
      if (static_cast<long long>(shown) >= maxN) return;
      std::string comps = "[";
      std::string ctext;
      auto add = [&](bool has, const char* n) { if (has) { comps += std::string(comps.size() > 1 ? "," : "") + "\"" + n + "\""; ctext += std::string(ctext.empty() ? "" : ",") + n; } };
      add(w.has<MeshRenderer>(e), "MeshRenderer"); add(w.has<SpriteRenderer>(e), "SpriteRenderer"); add(w.has<LightComp>(e), "Light");
      add(w.has<GlobalLight>(e), "GlobalLight"); add(w.has<CameraComp>(e), "Camera"); add(w.has<PhysicsComp>(e), "Physics");
      add(w.has<ScriptComp>(e), "Script"); add(w.has<AudioSource>(e), "Audio"); add(w.has<ParticleFxComp>(e), "Particles");
      add(w.has<Inactive>(e), "Inactive");
      comps += "]";
      data += std::string(shown ? "," : "") + "{\"index\":" + std::to_string(e.index) + ",\"name\":" + q(nm.text) + ",\"components\":" + comps + "}";
      if (shown < 60) text += "#" + std::to_string(e.index) + " " + nm.text + (ctext.empty() ? "" : "  [" + ctext + "]") + "\n";
      ++shown;
    });
    data += "]";
    std::string head = "scene.list: " + std::to_string(total) + " entidades";
    if (shown < total) head += " (resposta com " + std::to_string(shown) + ")";
    if (shown > 60) text += "... (+" + std::to_string(shown - 60) + " no data)";
    return okText(head + "\n" + text, "{\"total\":" + std::to_string(total) + ",\"entities\":" + data + "}");
  }});

  reg_.add(Command{"obj.info", "obj", "transform, componentes e MeshRenderer de um objeto pelo nome", Perm::Read,
                   {Arg{"nome", true, "nome do objeto"}},
                   [this](const Parsed& p) -> Result {
    const std::string* nameArg = arg(p, {"nome"}, "nome");
    if (!nameArg || nameArg->empty()) return fail("missing_arg", "falta argumento: nome");
    auto& w = ed_.scene.world();
    tool::Entity found{};
    bool have = false;
    std::size_t count = 0;
    w.eachRead<Name>([&](tool::Entity e, const Name& nm) {
      if (*nameArg != nm.text) return;
      ++count;
      if (!have) { found = e; have = true; }
    });
    if (!have) return fail("not_found", "objeto nao encontrado: " + *nameArg);
    const Transform t = w.get<Transform>(found) ? *w.get<Transform>(found) : Transform{};
    std::string comps = "[", ctext;
    auto add = [&](bool has, const char* n) { if (has) { comps += std::string(comps.size() > 1 ? "," : "") + "\"" + n + "\""; ctext += std::string(ctext.empty() ? "" : ", ") + n; } };
    add(w.has<MeshRenderer>(found), "MeshRenderer"); add(w.has<SpriteRenderer>(found), "SpriteRenderer"); add(w.has<LightComp>(found), "Light");
    add(w.has<GlobalLight>(found), "GlobalLight"); add(w.has<CameraComp>(found), "Camera"); add(w.has<PhysicsComp>(found), "Physics");
    add(w.has<SolidBodyComp>(found), "SolidBody"); add(w.has<RigidBody2DComp>(found), "RigidBody2D"); add(w.has<ScriptComp>(found), "Script");
    add(w.has<AudioSource>(found), "Audio"); add(w.has<ParticleFxComp>(found), "Particles"); add(w.has<ToolsComp>(found), "Tools");
    add(w.has<Inactive>(found), "Inactive");
    comps += "]";
    auto v3 = [&](const float* a) { return "[" + jn(a[0]) + "," + jn(a[1]) + "," + jn(a[2]) + "]"; };
    std::string mr = "null", mrText;
    if (const MeshRenderer* m = w.get<MeshRenderer>(found)) {
      static const char* const kShapes[] = {"cube", "sphere", "plane"};
      const std::string mesh = m->modelPath()[0] ? std::string(m->modelPath()) : std::string(m->shape >= 0 && m->shape < 3 ? kShapes[m->shape] : "shape#" + std::to_string(m->shape));
      mr = "{\"mesh\":" + q(mesh) + ",\"color\":" + v3(m->color) + "}";
      mrText = " mesh=" + mesh + " cor=(" + jn(m->color[0], 2) + "," + jn(m->color[1], 2) + "," + jn(m->color[2], 2) + ")";
    }
    std::string text = std::string(w.get<Name>(found)->text) + " #" + std::to_string(found.index) + " pos=" + v3(t.pos) + " rot=" + v3(t.rot) + " esc=" + v3(t.scale) +
                       " comps=[" + ctext + "]" + mrText;
    if (count > 1) text += "\naviso: " + std::to_string(count) + " objetos com esse nome; mostrando o primeiro";
    return okText(text, "{\"index\":" + std::to_string(found.index) + ",\"name\":" + q(w.get<Name>(found)->text) + ",\"matches\":" + std::to_string(count) +
                            ",\"pos\":" + v3(t.pos) + ",\"rot\":" + v3(t.rot) + ",\"scale\":" + v3(t.scale) + ",\"components\":" + comps + ",\"meshRenderer\":" + mr + "}");
  }});

  reg_.add(Command{"settings.get", "settings", "le uma configuracao de render da cena pela chave do JSON (sem chave: lista as chaves)", Perm::Read,
                   {Arg{"chave", false, "ex.: rayTracing, rtBackend, fsr1, occlusionMode, shadows"}},
                   [this](const Parsed& p) -> Result {
    const std::string* k = arg(p, {"chave"}, "chave");
    if (!k || k->empty()) return okText(console_settings::keysText(), "{\"keys\":" + console_settings::keysJson() + "}");
    const console_settings::Entry* e = console_settings::find(*k);
    if (!e) return fail("bad_arg", "chave desconhecida: " + *k + " (use settings.get sem argumento para listar)");
    const auto& rs = ed_.sceneInfo.render;
    return okText(e->key + " = " + console_settings::valueText(*e, rs), "{\"key\":" + q(e->key) + ",\"value\":" + console_settings::valueJson(*e, rs) + "}");
  }});

  reg_.add(Command{"profiler.stats", "profiler", "fps, tempos de quadro (avg/p99/max), CPU work e media das zonas do Profiler; mais contadores de RT de dois niveis, CSM e fisica (physSteps, physStretch, physSimRatio) do ultimo quadro", Perm::Read, {},
                   [this](const Parsed&) -> Result {
    const FrameProfiler::Stats st = ed_.prof.stats();
    std::string zones = "{";
    bool first = true;
    for (std::size_t z = 0; z < static_cast<std::size_t>(Zone::Count); ++z) {
      zones += std::string(first ? "" : ",") + q(trimName(zoneName(static_cast<Zone>(z)))) + ":" + jn(ed_.prof.zoneAvg(static_cast<Zone>(z)));
      first = false;
    }
    zones += "}";
    char b[200];
    std::snprintf(b, sizeof b, "fps %.1f, avg %.2f ms, p99 %.2f ms, max %.2f ms, cpu work avg %.2f ms (%d quadros)", st.fps, st.avg, st.p99, st.max, st.workAvg, ed_.prof.filled);
    // RT de dois niveis (acumulado desde o inicio), CSM e fisica do ultimo quadro (mesmas chaves do perf.snapshot).
    const auto sc = ed_.renderFrameStats.shadowCacheTotal();
    const auto& ps = ed_.play.world.stats;
    const std::size_t li = static_cast<std::size_t>((ed_.prof.head + FrameProfiler::kHistory - 1) % FrameProfiler::kHistory);
    const double lastSec = static_cast<double>(ed_.prof.frameMs[li]) * 1e-3;
    const std::string extra = rtFrag(rtNow()) + csmFrag(static_cast<double>(sc.csmCascadesRendered), static_cast<double>(sc.csmCascadesReused), static_cast<double>(sc.csmCascadesDeferred)) +
                              physFrag(ed_.playing, ps.steps, ps.stepStretch, lastSec > 0 ? ps.simulatedSec / lastSec : 0.0, ps.hitStepLimit ? 1.0 : 0.0);
    return okText(b, "{\"frames\":" + std::to_string(ed_.prof.filled) + extra + ",\"playSec\":" + jn(ed_.playSec, 4) + ",\"realSec\":" + jn(static_cast<double>(SDL_GetTicksNS()) * 1e-9, 4) + ",\"fps\":" + jn(st.fps, 2) + ",\"avgMs\":" + jn(st.avg) + ",\"p99Ms\":" + jn(st.p99) +
                         ",\"maxMs\":" + jn(st.max) + ",\"cpuWorkAvgMs\":" + jn(st.workAvg) + ",\"zones\":" + zones + "}");
  }});

  // Mesmo efeito do TOOL_RT_FLAT=1: volta a BVH achatada de antes. Serve para comparar os dois caminhos na mesma sessao.
  reg_.add(Command{"rt.flat", "rt", "on|off: liga a BVH achatada do RT Light Prism (fallback TOOL_RT_FLAT); off = BVH de dois niveis (padrao). Sem argumento: mostra o estado", Perm::Edit,
                   {Arg{"modo", false, "on ou off"}},
                   [this](const Parsed& p) -> Result {
    if (const std::string* m = arg(p, {"modo"}, "modo")) {
      bool b = false;
      if (!console_features::detail::parseBool(*m, b)) return fail("bad_arg", "uso: rt.flat on|off");
      ed_.rtFlat_ = b;
      ed_.requestFrame();   // o proximo quadro troca de caminho e reenvia a BVH
    }
    return okText(std::string("rt.flat = ") + (ed_.rtFlat_ ? "on" : "off"), std::string("{\"rtFlat\":") + (ed_.rtFlat_ ? "true" : "false") + ",\"rtTwoLevel\":" + (ed_.gpu.lightPrismTwoLevel() ? "true" : "false") + "}");
  }});

  // Dataset do denoiser neural (Q-199): camera parada; grava GI/AO de 1 quadro, referencia de N quadros, bilateral atual e GBuf.
  reg_.add(Command{"rt.dump", "rt", "dir [frames=256]: grava um par de treino do denoiser do RT (GI/AO de 1 quadro, referencia de N quadros, bilateral, profundidade, normal, cor) na resolucao do RT; camera parada", Perm::Edit,
                   {Arg{"dir", true, "pasta de saida (criada se faltar)"}, Arg{"frames", false, "quadros da referencia, 1..4096 (padrao 256)"}},
                   [this](const Parsed& p) -> Result {
    const std::string* d = arg(p, {"dir", "frames"}, "dir");
    if (!d || d->empty()) return fail("bad_arg", "uso: rt.dump <pasta> [quadros]");
    long long n = 256;
    if (const std::string* s = arg(p, {"dir", "frames"}, "frames")) if (!parseInt(*s, n) || n < 1 || n > 4096) return fail("bad_arg", "frames: inteiro de 1 a 4096");
    if (rtDump_.active) return fail("busy", "rt.dump ja em andamento");
    rtDump_ = RtDumpJob{};
    rtDump_.active = true; rtDump_.dir = *d; rtDump_.frames = static_cast<unsigned>(n);
    ed_.gpu.rtDump() = tool::GpuRenderer::RtDumpCap{};
    ed_.requestFrame();
    Result r = okText("rt.dump: capturando " + std::to_string(n) + " quadros", "null");
    r.deferKey = "rtdump";
    return r;
  }});

  reg_.add(Command{"sys.info", "sys", "nucleos logicos/fisicos, afinidade, prioridade, threads do job system e API grafica", Perm::Read, {},
                   [this](const Parsed&) -> Result {
    const unsigned logical = std::max(1u, std::thread::hardware_concurrency());
    unsigned physical = 0;
    std::string affinity = "?", priority = "?";
    unsigned affinityCores = 0;
#if defined(_WIN32)
    DWORD len = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &len);
    if (len) {
      std::vector<unsigned char> buf(len);
      if (GetLogicalProcessorInformationEx(RelationProcessorCore, reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.data()), &len)) {
        for (DWORD off = 0; off < len;) {
          const auto* r = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buf.data() + off);
          if (r->Relationship == RelationProcessorCore) ++physical;
          off += r->Size;
          if (r->Size == 0) break;
        }
      }
    }
    DWORD_PTR pm = 0, sm = 0;
    if (GetProcessAffinityMask(GetCurrentProcess(), &pm, &sm)) {
      char b[32];
      std::snprintf(b, sizeof b, "0x%llx", static_cast<unsigned long long>(pm));
      affinity = b;
      for (DWORD_PTR m = pm; m; m &= (m - 1)) ++affinityCores;
    }
    switch (GetPriorityClass(GetCurrentProcess())) {
      case IDLE_PRIORITY_CLASS: priority = "idle"; break;
      case BELOW_NORMAL_PRIORITY_CLASS: priority = "below_normal"; break;
      case NORMAL_PRIORITY_CLASS: priority = "normal"; break;
      case ABOVE_NORMAL_PRIORITY_CLASS: priority = "above_normal"; break;
      case HIGH_PRIORITY_CLASS: priority = "high"; break;
      case REALTIME_PRIORITY_CLASS: priority = "realtime"; break;
      default: break;
    }
#endif
    const std::size_t jobThreads = tool::ParallelPool::get().threads();
    const std::string api = ed_.apiStatus;
    const std::string gpu = ed_.gpuDev ? ed_.gpuDev->deviceName() : std::string("(software renderer)");
    const std::string text = "nucleos logicos " + std::to_string(logical) + ", fisicos " + std::to_string(physical) + ", afinidade " + affinity + " (" + std::to_string(affinityCores) +
                             " nucleos), prioridade " + priority + ", threads do job system " + std::to_string(jobThreads) + ", API " + api + ", GPU " + gpu;
    return okText(text, "{\"logicalCores\":" + std::to_string(logical) + ",\"physicalCores\":" + std::to_string(physical) + ",\"affinityMask\":" + q(affinity) +
                            ",\"affinityCores\":" + std::to_string(affinityCores) + ",\"priority\":" + q(priority) + ",\"jobThreads\":" + std::to_string(jobThreads) +
                            ",\"api\":" + q(api) + ",\"gpu\":" + q(gpu) + "}");
  }});

  // ------------------------------------------------------------------ Etapa C: controle
  reg_.add(Command{"play", "play", "inicia o Play (Editor::startPlay)", Perm::Edit, {}, [this](const Parsed&) -> Result {
    if (ed_.playing) return okText("play: ja esta em Play", "{\"playing\":true}");
    ed_.startPlay();
    ed_.requestFrame();
    return okText("play: iniciado", "{\"playing\":true}");
  }});

  reg_.add(Command{"stop", "play", "para o Play e restaura a cena (Editor::stopPlay)", Perm::Edit, {}, [this](const Parsed&) -> Result {
    cancelOrbit("stop");
    if (!ed_.playing) return okText("stop: nao estava em Play", "{\"playing\":false}");
    ed_.stopPlay();
    restoreCameraIfStopped();
    ed_.requestFrame();
    return okText("stop: parado", "{\"playing\":false}");
  }});

  reg_.add(Command{"camera.move", "camera", "posiciona a camera: x y z [yaw] [pitch] (graus). Em Play: camera do Game; fora: camera da Scene", Perm::Edit,
                   {Arg{"x", true, ""}, Arg{"y", true, ""}, Arg{"z", true, ""}, Arg{"yaw", false, "graus"}, Arg{"pitch", false, "graus"}},
                   [this](const Parsed& p) -> Result {
    double v[3] = {0, 0, 0};
    const char* names[3] = {"x", "y", "z"};
    for (int i = 0; i < 3; ++i) {
      const std::string* s = arg(p, {"x", "y", "z", "yaw", "pitch"}, names[i]);
      if (!s || !parseNum(*s, v[i])) return fail("bad_arg", std::string(names[i]) + ": numero esperado");
    }
    double yaw = 0, pitch = 0;
    bool haveYaw = false, havePitch = false;
    if (const std::string* s = arg(p, {"x", "y", "z", "yaw", "pitch"}, "yaw")) { if (!parseNum(*s, yaw)) return fail("bad_arg", "yaw: numero esperado"); haveYaw = true; }
    if (const std::string* s = arg(p, {"x", "y", "z", "yaw", "pitch"}, "pitch")) { if (!parseNum(*s, pitch)) return fail("bad_arg", "pitch: numero esperado"); havePitch = true; }
    if (std::fabs(pitch) > 89.9) return fail("bad_arg", "pitch: entre -89.9 e 89.9 graus");
    cancelOrbit("camera.move");
    if (ed_.playing) {
      const tool::Entity cam = gameCamera();
      if (!ed_.scene.world().alive(cam)) return fail("no_camera", "nenhuma camera Principal na cena para a vista Game");
      const Transform* t = ed_.scene.world().get<Transform>(cam);
      if (!haveYaw) yaw = t->rot[1];
      if (!havePitch) pitch = t->rot[0];
      setGameCamera(cam, v[0], v[1], v[2], yaw, pitch);
      return okText("camera.move (Game): " + jn(v[0]) + " " + jn(v[1]) + " " + jn(v[2]),
                    "{\"view\":\"game\",\"pos\":[" + jn(v[0]) + "," + jn(v[1]) + "," + jn(v[2]) + "],\"yaw\":" + jn(yaw) + ",\"pitch\":" + jn(pitch) + "}");
    }
    if (!ed_.freeFly) ed_.toggleFreeFly();   // comeca de onde a camera orbital esta
    ed_.flyPos = {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])};
    if (haveYaw) ed_.flyYaw = static_cast<float>(yaw * 0.017453292519943295);
    if (havePitch) ed_.flyPitch = static_cast<float>(pitch * 0.017453292519943295);
    ed_.requestFrame();
    return okText("camera.move (Scene): " + jn(v[0]) + " " + jn(v[1]) + " " + jn(v[2]),
                  "{\"view\":\"scene\",\"pos\":[" + jn(v[0]) + "," + jn(v[1]) + "," + jn(v[2]) + "]}");
  }});

  reg_.add(Command{"camera.orbit", "camera", "gira a camera em volta do centro da cena, um passo por quadro; graus=1 quadros=120 raio altura", Perm::Edit,
                   {Arg{"graus", false, "graus por quadro (padrao 1)"}, Arg{"quadros", false, "1..3600 (padrao 120)"}, Arg{"raio", false, "padrao: distancia atual ao centro"},
                    Arg{"altura", false, "padrao: altura atual"}},
                   [this](const Parsed& p) -> Result {
    double graus = 1.0, raio = 0, altura = 0;
    long long quadros = 120;
    bool haveRaio = false, haveAltura = false;
    if (const std::string* s = arg(p, {"graus", "quadros", "raio", "altura"}, "graus")) if (!parseNum(*s, graus) || std::fabs(graus) > 360.0) return fail("bad_arg", "graus: numero entre -360 e 360");
    if (const std::string* s = arg(p, {"graus", "quadros", "raio", "altura"}, "quadros")) if (!parseInt(*s, quadros) || quadros < 1 || quadros > 3600) return fail("bad_arg", "quadros: inteiro de 1 a 3600");
    if (const std::string* s = arg(p, {"graus", "quadros", "raio", "altura"}, "raio")) { if (!parseNum(*s, raio) || raio <= 0.0 || raio > 100000.0) return fail("bad_arg", "raio: numero maior que 0"); haveRaio = true; }
    if (const std::string* s = arg(p, {"graus", "quadros", "raio", "altura"}, "altura")) { if (!parseNum(*s, altura) || std::fabs(altura) > 1e6) return fail("bad_arg", "altura: numero esperado"); haveAltura = true; }
    cancelOrbit("novo orbit");
    std::string note;
    if (!beginOrbit(graus, static_cast<std::uint32_t>(quadros), haveRaio ? &raio : nullptr, haveAltura ? &altura : nullptr, note))
      return fail("no_camera", "nenhuma camera Principal na cena para a vista Game");
    Result r = okText("camera.orbit: " + std::to_string(quadros) + " quadros, " + jn(graus, 2) + " graus/quadro, " + (orbit_.play ? "camera do Game" : "camera da Scene") + note,
                      "{\"quadros\":" + std::to_string(quadros) + ",\"graus\":" + jn(graus, 3) + ",\"view\":" + q(orbit_.play ? "game" : "scene") + "}");
    r.deferFrames = static_cast<std::uint32_t>(quadros);
    r.deferKey = "orbit";
    return r;
  }});

  reg_.add(Command{"settings.set", "settings", "altera uma configuracao de render da cena (mesma tabela do settings.get; valida tipo e faixa)", Perm::Edit,
                   {Arg{"chave", true, ""}, Arg{"valor", true, ""}},
                   [this](const Parsed& p) -> Result {
    const std::string* k = arg(p, {"chave", "valor"}, "chave");
    const std::string* v = arg(p, {"chave", "valor"}, "valor");
    if (!k || !v) return fail("missing_arg", "uso: settings.set <chave> <valor>");
    const console_settings::Entry* e = console_settings::find(*k);
    if (!e) return fail("bad_arg", "chave desconhecida: " + *k);
    auto& rs = ed_.sceneInfo.render;
    const std::string err = console_settings::set(*e, rs, *v);
    if (!err.empty()) return fail("bad_arg", err);
    ed_.settingsDirty = true;   // mesmo efeito da janela Settings: a cena fica marcada como alterada
    ed_.requestViews();
    return okText(e->key + " = " + console_settings::valueText(*e, rs), "{\"key\":" + q(e->key) + ",\"value\":" + console_settings::valueJson(*e, rs) + "}");
  }});

  reg_.add(Command{"profiler.export", "profiler", "grava o mesmo arquivo do botao Exportar do Profiler (5 amostras, ~5 s) e devolve o caminho", Perm::Edit, {},
                   [this](const Parsed&) -> Result {
    if (exportActive_) return fail("busy", "exportacao ja em andamento");
    if (!beginProfilerExport || !beginProfilerExport()) return fail("unavailable", "painel Profiler indisponivel");
    exportActive_ = true;
    exportStart_ = std::chrono::steady_clock::now();
    ed_.requestFrame();
    Result r = okText("profiler.export: coletando", "null");
    r.deferKey = "export";
    return r;
  }});

  reg_.add(Command{"wait", "console", "segura a fila desta origem por N quadros (1..3600)", Perm::Edit, {Arg{"quadros", true, "1..3600"}},
                   [](const Parsed& p) -> Result {
    long long n = 0;
    const std::string* s = arg(p, {"quadros"}, "quadros");
    if (!s || !parseInt(*s, n) || n < 1 || n > 3600) return fail("bad_arg", "quadros: inteiro de 1 a 3600");
    Result r = okText("wait: " + std::to_string(n) + " quadros", "{\"quadros\":" + std::to_string(n) + "}");
    r.deferFrames = static_cast<std::uint32_t>(n);
    return r;
  }});

  reg_.add(Command{"spikes.on", "profiler", "liga o registro de quadros lentos (spikes.log); ms=limite (padrao 25)", Perm::Edit, {Arg{"ms", false, "limite em ms"}},
                   [this](const Parsed& p) -> Result {
    double ms = spike_log::kDefaultThresholdMs;
    if (const std::string* s = arg(p, {"ms"}, "ms")) if (!parseNum(*s, ms) || ms <= 0.0 || ms > 10000.0) return fail("bad_arg", "ms: numero de 0 a 10000");
    ed_.prof.spikeThresholdMs = static_cast<float>(ms);
    std::error_code ec;
    const std::string path = (std::filesystem::current_path(ec) / "spikes.log").string();
    return okText("spikes.on: limite " + jn(ms, 1) + " ms -> " + path, "{\"thresholdMs\":" + jn(ms, 2) + ",\"path\":" + q(path) + "}");
  }});

  // DRS (Q-013): resolucao dinamica. Segura o tempo de quadro alvo mexendo na escala de render (min 0.5); desligado por padrao.
  reg_.add(Command{"drs.on", "profiler", "liga a resolucao dinamica; ms=tempo de quadro alvo (padrao 16.6). Melhor com TOOL_GPU_TIMERS=1", Perm::Edit, {Arg{"ms", false, "alvo em ms"}},
                   [this](const Parsed& p) -> Result {
    double ms = 16.6;
    if (const std::string* s = arg(p, {"ms"}, "ms")) if (!parseNum(*s, ms) || ms < 4.0 || ms > 100.0) return fail("bad_arg", "ms: numero de 4 a 100");
    ed_.drs.reset(); ed_.drs.setTarget(static_cast<float>(ms));
    ed_.drsOn = true; ed_.settingsDirty = true;
    return okText("drs.on: alvo " + jn(ms, 1) + " ms", "{\"targetMs\":" + jn(ms, 2) + "}");
  }});
  reg_.add(Command{"drs.off", "profiler", "desliga a resolucao dinamica (volta a escala do usuario)", Perm::Edit, {}, [this](const Parsed&) -> Result {
    ed_.drsOn = false; ed_.drs.reset(); ed_.settingsDirty = true;
    return okText("drs.off: desligado", "{}");
  }});

  reg_.add(Command{"spikes.off", "profiler", "desliga o registro de quadros lentos", Perm::Edit, {}, [this](const Parsed&) -> Result {
    ed_.prof.spikeThresholdMs = 0.f;
    ed_.prof.spikeWriter.close();
    std::error_code ec;
    const std::string path = (std::filesystem::current_path(ec) / "spikes.log").string();
    return okText("spikes.off: desligado (" + path + ")", "{\"path\":" + q(path) + "}");
  }});

  // ------------------------------------------------------------------ desempenho para testes automatizados
  reg_.add(Command{"view.show", "view", "ativa a aba da vista Scene ou Game; both = as duas lado a lado; so=1 fecha a outra vista (view.show reabre)", Perm::Edit,
                   {Arg{"vista", true, "scene, game ou both"}, Arg{"so", false, "0/1 (padrao 0)"}},
                   [this](const Parsed& p) -> Result {
    const std::string* v = arg(p, {"vista", "so"}, "vista");
    if (v && *v == "both") {   // duas vistas na tela: o caso em que o zero-copy nao vale
      if (bench_.active) return fail("busy", "bench em andamento");
      if (!showBothViews || !showBothViews()) return fail("error", "sem dock nesta sessao, ou a Scene esta fora dele");
      return okText("view.show: both", "{\"view\":\"both\"}");
    }
    if (!v || (*v != "scene" && *v != "game")) return fail("bad_arg", "vista: scene, game ou both");
    long long only = 0;
    if (const std::string* s = arg(p, {"vista", "so"}, "so")) if (!parseInt(*s, only) || (only != 0 && only != 1)) return fail("bad_arg", "so: 0 ou 1");
    if (bench_.active) return fail("busy", "bench em andamento");
    const bool game = *v == "game";
    if (!showView || !showView(game)) return fail("error", "sem dock nesta sessao");
    if (only == 1) (game ? ed_.showScene : ed_.showGame) = false;
    return okText("view.show: " + *v, "{\"view\":" + q(*v) + "}");
  }});

  auto benchArgs = [this](const Parsed& p, long long& frames, bool& orbit, double& graus) -> std::string {
    frames = 300; orbit = true; graus = 1.0;
    if (const std::string* s = arg(p, {"quadros", "orbit", "graus"}, "quadros")) if (!parseInt(*s, frames) || frames < 10 || frames > 3600) return "quadros: inteiro de 10 a 3600";
    if (const std::string* s = arg(p, {"quadros", "orbit", "graus"}, "orbit")) { long long o = 0; if (!parseInt(*s, o) || (o != 0 && o != 1)) return "orbit: 0 ou 1"; orbit = o == 1; }
    if (const std::string* s = arg(p, {"quadros", "orbit", "graus"}, "graus")) if (!parseNum(*s, graus) || std::fabs(graus) > 360.0) return "graus: numero entre -360 e 360";
    if (ed_.prof.paused) return "o Profiler esta pausado; despause antes";
    if (bench_.active || sweep_.active || soak_.active) return "bench ja em andamento";
    return {};
  };

  reg_.add(Command{"perf.bench", "perf", "mede N quadros (orbitando a camera se orbit=1) e devolve fps, percentis, desvio, quadros lentos, CPU/wait/Present/GPU e as 8 zonas mais caras",
                   Perm::Edit, {Arg{"quadros", false, "10..3600 (padrao 300)"}, Arg{"orbit", false, "0/1 (padrao 1)"}, Arg{"graus", false, "graus por quadro (padrao 1)"}, Arg{"move", false, "nome de um objeto para mover a cada quadro (so em Play)"}},
                   [this, benchArgs](const Parsed& p) -> Result {
    long long frames = 0; bool orbit = true; double graus = 1.0;
    const std::string err = benchArgs(p, frames, orbit, graus);
    if (!err.empty()) return fail(err.rfind("bench ja", 0) == 0 ? "busy" : "bad_arg", err);
    Bench b;
    if (const std::string* mv = arg(p, {"quadros", "orbit", "graus", "move"}, "move")) {
      if (!ed_.playing) return fail("bad_arg", "move: so em Play (fora dele a cena editada seria alterada)");
      ed_.scene.world().eachRead<Name, Transform>([&](tool::Entity e, const Name& nm, const Transform& t) {
        if (!b.move && *mv == nm.text) { b.move = true; b.moveEntity = e; b.moveBaseX = t.pos[0]; }
      });
      if (!b.move) return fail("not_found", "objeto nao encontrado: " + *mv);
    }
    bench_ = std::move(b);
    bench_.frames = static_cast<std::uint32_t>(frames);
    bench_.orbit = orbit;
    bench_.graus = graus;
    startBenchRun();
    Result r = okText("perf.bench: medindo " + std::to_string(frames) + " quadros", "null");
    r.deferKey = "bench";
    return r;
  }});

  reg_.add(Command{"perf.compare", "perf", "roda perf.bench com a cena como esta e depois so com a vista Game (a Scene e desligada durante a 2a medicao)",
                   Perm::Edit, {Arg{"quadros", false, "10..3600 (padrao 300)"}, Arg{"orbit", false, "0/1 (padrao 1)"}, Arg{"graus", false, "graus por quadro (padrao 1)"}},
                   [this, benchArgs](const Parsed& p) -> Result {
    long long frames = 0; bool orbit = true; double graus = 1.0;
    const std::string err = benchArgs(p, frames, orbit, graus);
    if (!err.empty()) return fail(err.rfind("bench ja", 0) == 0 ? "busy" : "bad_arg", err);
    if (!ed_.showGame) return fail("bad_arg", "a vista Game esta fechada; abra-a para comparar");
    bench_ = Bench{};
    bench_.frames = static_cast<std::uint32_t>(frames);
    bench_.orbit = orbit;
    bench_.graus = graus;
    bench_.compare = true;
    startBenchRun();
    Result r = okText("perf.compare: medindo " + std::to_string(frames) + " quadros duas vezes", "null");
    r.deferKey = "bench";
    return r;
  }});

  // ------------------------------------------------------------------ features de render para teste de desempenho (console_features.hpp)
  reg_.add(Command{"feature.list", "feature", "lista cada feature de render com o estado atual (rt, rt.gi, gtao, occlusion, fsr, vsync...)", Perm::Read, {},
                   [this](const Parsed&) -> Result {
    auto c = featCtx();
    return okText(console_features::listText(c), "{\"features\":" + console_features::listJson(c) + "}");
  }});

  // on/off/toggle/set: valida, aplica pela mesma tabela do settings.set e responde com o novo estado.
  auto featReply = [this](const std::string& name) -> Result {
    auto c = featCtx();
    const console_features::Feature* f = console_features::find(name);
    featApplied();
    return okText(f->name + " = " + f->get(c), "{\"feature\":" + q(f->name) + ",\"value\":" + q(f->get(c)) + "}");
  };
  const char* const kOnOff[2] = {"feature.on", "feature.off"};
  for (int i = 0; i < 2; ++i) {
    reg_.add(Command{kOnOff[i], "feature", i == 0 ? "liga uma feature (feature.list mostra os nomes)" : "desliga uma feature (feature.list mostra os nomes)", Perm::Edit,
                     {Arg{"nome", true, "ex.: rt.gi, gtao, bloom"}},
                     [this, featReply, i](const Parsed& p) -> Result {
      const std::string* n = arg(p, {"nome"}, "nome");
      if (!n || n->empty()) return fail("missing_arg", "uso: " + std::string(i == 0 ? "feature.on" : "feature.off") + " <nome>");
      auto c = featCtx();
      const console_features::Feature* f = console_features::find(*n);
      if (f && f->onValue.empty()) return fail("bad_arg", f->name + ": nao liga/desliga; use feature.set " + f->name + " <valor>");
      const std::string err = console_features::set(c, *n, i == 0 ? "on" : "off");
      if (!err.empty()) return fail("bad_arg", err);
      return featReply(*n);
    }});
  }
  reg_.add(Command{"feature.toggle", "feature", "inverte uma feature liga/desliga", Perm::Edit, {Arg{"nome", true, ""}},
                   [this, featReply](const Parsed& p) -> Result {
    const std::string* n = arg(p, {"nome"}, "nome");
    if (!n || n->empty()) return fail("missing_arg", "uso: feature.toggle <nome>");
    auto c = featCtx();
    const std::string err = console_features::toggle(c, *n);
    if (!err.empty()) return fail("bad_arg", err);
    return featReply(*n);
  }});
  reg_.add(Command{"feature.set", "feature", "define o valor de uma feature (on/off, rt.backend auto|lightprism|dxr|hybrid, occlusion gpu|cpu|off, renderScale, fpsLimit...)", Perm::Edit,
                   {Arg{"nome", true, ""}, Arg{"valor", true, ""}},
                   [this, featReply](const Parsed& p) -> Result {
    const std::string* n = arg(p, {"nome", "valor"}, "nome");
    const std::string* v = arg(p, {"nome", "valor"}, "valor");
    if (!n || !v) return fail("missing_arg", "uso: feature.set <nome> <valor>");
    auto c = featCtx();
    const std::string err = console_features::set(c, *n, *v);
    if (!err.empty()) return fail("bad_arg", err);
    return featReply(*n);
  }});

  reg_.add(Command{"preset.perf", "feature", "preset de desempenho: minimal (tudo pesado off), raster (sem RT, sondas + GTAO), rt (RT com sub-efeitos padrao), all (tudo ligado)", Perm::Edit,
                   {Arg{"nome", true, "minimal, raster, rt ou all"}},
                   [this](const Parsed& p) -> Result {
    const std::string* n = arg(p, {"nome"}, "nome");
    if (!n || n->empty()) return fail("missing_arg", "uso: preset.perf <minimal|raster|rt|all>");
    if (sweep_.active) return fail("busy", "perf.sweep em andamento");
    auto c = featCtx();
    const std::string err = console_features::applyPreset(c, *n);
    if (!err.empty()) return fail("bad_arg", err);
    featApplied();
    return okText("preset.perf: " + console_settings::lower(*n) + "\n" + console_features::listText(c), "{\"preset\":" + q(console_settings::lower(*n)) + ",\"features\":" + console_features::listJson(c) + "}");
  }});

  const std::vector<Arg> snapArgs = {Arg{"frames", false, "10..3600 (padrao 120)"}, Arg{"warmup", false, "quadros de aquecimento 0..600"}, Arg{"json", false, "ou --json: resposta em JSON no texto"}};
  auto snapStart = [this](const Parsed& p, bool sweep) -> Result {
    console_features::SnapArgs a;
    const std::string err = console_features::parseSnapArgs(p, a);
    if (!err.empty()) return fail("bad_arg", err);
    if (ed_.prof.paused) return fail("bad_arg", "o Profiler esta pausado; despause antes");
    if (bench_.active || sweep_.active || soak_.active) return fail("busy", "medicao ja em andamento");
    beginSweep(sweep ? console_features::sweepSteps() : std::vector<std::string>{"="}, !sweep, a);
    Result r = okText(std::string(sweep ? "perf.sweep" : "perf.snapshot") + ": medindo " + std::to_string(a.frames) + " quadros" + (sweep ? " por passo" : ""), "null");
    r.deferKey = "bench";
    return r;
  };
  reg_.add(Command{"perf.snapshot", "perf", "media de N quadros com a cena como esta: fps, avg/p99, CPU work, 8 zonas de CPU e de GPU, draw calls, objetos desenhados/culled, tris da BVH de RT, VRAM, RT de dois niveis (blasBuilds/tlasBuilds/tlasRefits/rtInst), CSM por quadro (csmRendered/Reused/Deferred), fisica em Play (physSteps/physStretch/physSimRatio) (--json)",
                   Perm::Edit, snapArgs, [snapStart](const Parsed& p) -> Result { return snapStart(p, false); }});
  reg_.add(Command{"perf.sweep", "perf", "perf.snapshot com cada feature pesada sozinha sobre o minimal (rt.gi, rt.ao, rt.reflections, rt.shadows, gi.probes, gtao, volumetric, shadows, bloom); restaura tudo; tabela de avg/delta/p99",
                   Perm::Edit, snapArgs, [snapStart](const Parsed& p) -> Result { return snapStart(p, true); }});

  reg_.add(Command{"perf.soak", "perf", "corrida longa com a camera orbitando (padrao 60 s, 5..14400): quedas por minuto (>25 ms e >16.7 ms), pior quadro com a zona mais cara, crescimento de RAM/VRAM",
                   Perm::Edit, {Arg{"segundos", false, "5..14400 (padrao 60)"}, Arg{"graus", false, "graus por quadro (padrao 0.5)"}},
                   [this](const Parsed& p) -> Result {
    long long secs = 60;
    double graus = 0.5;
    if (const std::string* s = arg(p, {"segundos", "graus"}, "segundos")) if (!parseInt(*s, secs) || secs < 5 || secs > 14400) return fail("bad_arg", "segundos: inteiro de 5 a 14400");
    if (const std::string* s = arg(p, {"segundos", "graus"}, "graus")) if (!parseNum(*s, graus) || std::fabs(graus) > 360.0) return fail("bad_arg", "graus: numero entre -360 e 360");
    if (bench_.active || sweep_.active || soak_.active) return fail("busy", "medicao ja em andamento");
    if (ed_.prof.paused) return fail("bad_arg", "o Profiler esta pausado; despause antes");
    cancelOrbit("novo soak");
    std::string note;
    if (!beginOrbit(graus, 0xFFFFFFFFu, nullptr, nullptr, note)) return fail("no_camera", "nenhuma camera Principal na cena para a vista Game");
    soak_ = Soak{};
    soak_.seconds = static_cast<double>(secs);
    soak_.graus = graus;
    soak_.t0 = soak_.lastMem = std::chrono::steady_clock::now();
    soak_.lastIdx = ed_.prof.frameIndex;
    soak_.ram0 = soak_.ramPeak = processMemoryMB();
    ed_.prof.sys.wait();
    soak_.vram0 = ed_.prof.sys.get().vramUsedMB;
    soak_.active = true;
    ed_.requestFrame();
    Result r = okText("perf.soak: " + std::to_string(secs) + " s com a camera orbitando" + note, "null");
    r.deferKey = "bench";
    return r;
  }});

  reg_.add(Command{"cull.stats", "perf", "contagens do ultimo quadro por etapa: objetos na cena, culled por frustum/oclusao (CPU), visiveis na GPU, Entity Manager vs lista da CPU, draw calls e instancias", Perm::Read, {},
                   [this](const Parsed&) -> Result {
    std::size_t total = 0;
    auto& w = ed_.scene.world();
    w.eachRead<MeshRenderer>([&](tool::Entity e, const MeshRenderer&) { if (!w.has<Inactive>(e)) ++total; });
    const FrameCounters& fc = ed_.prof.last;
    const auto bt = ed_.renderFrameStats.backendTotal();
    const bool gpuOn = ed_.apiActive != 0;
    const bool gpuCull = gpuOn && ed_.gpu.gpuCullUsedLastFrame();
    const bool gpuOcc = gpuOn && ed_.gpu.gpuOcclusionUsedLastFrame();
    tool::u32 cpuVis = gpuOn ? ed_.gpu.cpuVisibleOpaque() : 0, gpuVis = 0;
    const bool haveGpuVis = gpuCull && ed_.gpu.readGpuVisibleCount(gpuVis);
    tool::u32 lod[8] = {}, emVis = 0;
    const bool emUsed = gpuOn && ed_.gpu.entityManagerUsedLastFrame();
    const bool haveEmVis = emUsed && ed_.gpu.entityScene().culledThisFrame() && ed_.gpu.entityScene().readLodCounts(lod, emVis);
    const tool::u32 emProxies = ed_.emStore_ ? ed_.emStore_->stats().proxies : 0;
    const tool::u32 gpuCulled = (haveEmVis && emProxies > emVis) ? (emProxies - emVis) : 0u;
    char b[1024];
    std::snprintf(b, sizeof b,
                  "cull.stats (ultimo quadro, %u vista(s))\n"
                  "objetos ativos na cena (MeshRenderer): %zu\n"
                  "CPU: desenhados %u, culled %u (frustum %u, oclusao em software %u); modo de oclusao efetivo: %s (motivo: %s)\n"
                  "GPU cull: %s; visiveis so pelo frustum (ref. CPU) %u; visiveis depois de frustum+oclusao %s; oclusao GPU %s\n"
                  "Entity Manager: %s, proxies %u, instancias visiveis %s, gpuCulled %s, draws indiretos %u; lista desenhada pela CPU: %zu\n"
                  "backend: %llu draw calls, %llu triangulos (com draw indireto os draw calls ficam fixos; o que cai e o numero de instancias)",
                  fc.views, total, fc.draws, fc.culled, fc.culled - fc.culledOcc, fc.culledOcc, ed_.occlusionModeUsed, ed_.occlusionOffReason(),
                  gpuCull ? "ativo" : "inativo", cpuVis, haveGpuVis ? std::to_string(gpuVis).c_str() : "n/a", gpuOcc ? "ativa" : "inativa",
                  emUsed ? "em uso" : (ed_.emLive_ ? "vivo" : "inativo"), emProxies, haveEmVis ? std::to_string(emVis).c_str() : "n/a",
                  haveEmVis ? std::to_string(gpuCulled).c_str() : "n/a", gpuOn ? ed_.gpu.entityDraws() : 0u, ed_.emCpuList_.size(),
                  static_cast<unsigned long long>(bt.backendDrawCalls), static_cast<unsigned long long>(bt.backendTriangles));
    const std::string data = "{\"views\":" + std::to_string(fc.views) + ",\"sceneObjects\":" + std::to_string(total) + ",\"cpuDrawn\":" + std::to_string(fc.draws) + ",\"cpuCulled\":" + std::to_string(fc.culled) +
                             ",\"cpuCulledFrustum\":" + std::to_string(fc.culled - fc.culledOcc) + ",\"cpuCulledOcclusion\":" + std::to_string(fc.culledOcc) + ",\"occlusionMode\":" + q(ed_.occlusionModeUsed) +
                             ",\"occlusionOffReason\":" + q(ed_.occlusionOffReason()) +
                             ",\"gpuCull\":" + jb(gpuCull) + ",\"gpuOcclusion\":" + jb(gpuOcc) + ",\"frustumVisible\":" + std::to_string(cpuVis) + ",\"gpuVisible\":" + (haveGpuVis ? std::to_string(gpuVis) : std::string("null")) +
                             ",\"emUsed\":" + jb(emUsed) + ",\"emProxies\":" + std::to_string(emProxies) + ",\"emVisibleInstances\":" + (haveEmVis ? std::to_string(emVis) : std::string("null")) +
                             ",\"gpuCulled\":" + (haveEmVis ? std::to_string(gpuCulled) : std::string("null")) +
                             ",\"emIndirectDraws\":" + std::to_string(gpuOn ? ed_.gpu.entityDraws() : 0u) + ",\"cpuListSize\":" + std::to_string(ed_.emCpuList_.size()) +
                             ",\"drawCalls\":" + std::to_string(bt.backendDrawCalls) + ",\"triangles\":" + std::to_string(bt.backendTriangles) + "}";
    return okText(b, data);
  }});

  // ------------------------------------------------------------------ ECS + Fisica (ecs_test.hpp)
  // Se ja estiver em Play, para primeiro via stopPlay() para restaurar o snapshot anterior (removendo esferas/corpos de
  // execucoes previas) antes de startEcsTest() armar um novo SpawnerComp e iniciar um Play limpo com snapshot garantido.
  reg_.add(Command{"ecs.spawn", "ecs", "cria N esferas de teste do ECS e inicia o Play (stop restaura a cena): count=1..1000000 (padrao 10000) physics=0|1 (padrao 0)",
                   Perm::Edit, {Arg{"count", false, "1..1000000 (padrao 10000)"}, Arg{"physics", false, "0 ou 1 (padrao 0)"}},
                   [this](const Parsed& p) -> Result {
    if (bench_.active || sweep_.active || soak_.active) return fail("busy", "medicao em andamento");
    const std::size_t maxPos = (p.named.count("count") ? 0u : 1u) + (p.named.count("physics") ? 0u : 1u);
    if (p.pos.size() > maxPos) return fail("bad_arg", "argumento sobrando: " + p.pos[maxPos]);
    long long count = 10000;
    long long physics = 0;
    if (const std::string* s = arg(p, {"count", "physics"}, "count")) {
      if (!parseInt(*s, count) || count < 1 || count > 1000000)
        return fail("bad_arg", "count: inteiro de 1 a 1000000");
    }
    if (const std::string* s = arg(p, {"count", "physics"}, "physics")) {
      if (!parseInt(*s, physics) || (physics != 0 && physics != 1))
        return fail("bad_arg", "physics: 0 ou 1");
    }
    if (ed_.playing) {
      cancelOrbit("ecs.spawn");
      ed_.stopPlay();
      restoreCameraIfStopped();
    }
    ed_.startEcsTest(count, physics != 0);
    ed_.requestFrame();
    const bool phys = (physics != 0);
    return okText("ecs.spawn: " + std::to_string(count) + " esferas (" + (phys ? "com fisica" : "sem fisica") + ")",
                  "{\"count\":" + std::to_string(count) + ",\"physics\":" + jb(phys) + "}");
  }});

  reg_.add(Command{"file.undo", "file", "desfaz a ultima alteracao de arquivo feita pelo MCP", Perm::Edit, {},
                   [this](const Parsed&) -> Result {
    if (ed_.project.root.empty()) return fail("no_project", "nenhum projeto aberto");
    if (fileUndo_.size() == 0) return fail("empty", "nenhuma alteracao de arquivo para desfazer");
    const mcp_files::FileResult fr = fileUndo_.undo(ed_.project.root);
    if (!fr.ok) return fail(fr.code, fr.message);
    editor::touchAssets();
    std::string codingStatus = "not_open";
    if (ed_.onMcpFileChanged) codingStatus = ed_.onMcpFileChanged(ed_.project.root / fr.path, "undo");
    const std::string data = "{\"reverted\":true,\"path\":" + q(fr.path) + ",\"codingNotified\":" + q(codingStatus) + "}";
    return okText("file.undo: revertido " + fr.path + " (coding: " + codingStatus + ")", data);
  }});

  scene_cmds::registerSceneCommands(reg_, ed_);
  registerWorldBuilderCommands(reg_, ed_);   // wb.build/rebuild/clear/stats/lock_statics + recusas das fases futuras
}

// ---- acesso global ao host de um Editor
inline ConsoleHost& consoleHostOf(Editor& ed) {
  if (!ed.consoleHost) ed.consoleHost = std::make_shared<ConsoleHost>(ed);
  return *ed.consoleHost;
}
inline bool consoleScriptDone(Editor& ed) { return ed.consoleHost && ed.consoleHost->scriptDone(); }
inline bool consoleBusy(Editor& ed) { return ed.consoleHost && ed.consoleHost->busy(); }
inline void consoleTick(Editor& ed) { if (ed.consoleHost) ed.consoleHost->tick(); }

}  // namespace editor
