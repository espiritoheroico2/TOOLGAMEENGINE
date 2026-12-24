// ToolEngine Editor - ponte MCP (ToolEditor.exe --mcp): fala MCP/JSON-RPC por linhas no stdio e repassa cada
// tools/call ao editor ja aberto pelo pipe nomeado do Console (console_server.hpp), com o token da sessao.
//
// Por que stdio + pipe e nao TCP/HTTP: o canal do Console recusa rede de proposito (DACL por usuario + token).
// A ponte e so um cliente desse canal: nao abre janela, nao toca no Editor, stdout so tem protocolo (log vai ao stderr).
// A parte pura (JSON-RPC, mapeamento tools/call -> comando do console, leitura da resposta) nao usa Windows e tem
// teste: tests/test_mcp_bridge.cpp. O cliente do pipe e a descoberta de sessao ficam em #if _WIN32 no fim.
#pragma once

#include "console_cmd.hpp"
#include "console_proto.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#endif

namespace editor::mcp_bridge {

namespace detail = console_proto::detail;

// Envia um comando ao editor e devolve a linha de resposta do console. false = sem editor (reply = motivo).
using Backend = std::function<bool(const std::string& cmd, std::string& reply)>;

inline constexpr const char* kNoEditorMsg =
    "editor nao esta rodando, ou o MCP esta desligado: abra o ToolEditor com --console-server";

inline constexpr const char* kBusyMsg =
    "editor ocupado: ele esta atendendo outro cliente do MCP ou do Console. Este pedido nao foi executado; tente de novo";

// Valor bruto (texto JSON) da chave `key` de um objeto JSON; nullopt se nao for objeto ou nao houver a chave.
inline std::optional<std::string_view> field(std::string_view obj, std::string_view key) {
  detail::Cursor c{obj, 0};
  c.ws();
  if (c.eof() || c.s[c.i] != '{') return std::nullopt;
  ++c.i;
  c.ws();
  if (!c.eof() && c.s[c.i] == '}') return std::nullopt;
  while (true) {
    std::string k;
    c.ws();
    if (!detail::readString(c, k)) return std::nullopt;
    c.ws();
    if (c.eof() || c.s[c.i++] != ':') return std::nullopt;
    c.ws();
    const std::size_t b = c.i;
    if (!detail::skipValue(c)) return std::nullopt;
    if (k == key) return obj.substr(b, c.i - b);
    c.ws();
    if (c.eof() || c.s[c.i++] != ',') return std::nullopt;
  }
}

// Texto de um valor JSON que seja string (com escapes resolvidos).
inline std::optional<std::string> strOf(std::optional<std::string_view> raw) {
  if (!raw) return std::nullopt;
  detail::Cursor c{*raw, 0};
  std::string out;
  if (!detail::readString(c, out)) return std::nullopt;
  return out;
}

// Linha de pedido do console: {"id":N,"token":"...","cmd":"..."}. Vazia se passar do limite de cmd (4096 B).
inline std::string buildRequest(std::int64_t id, const std::string& token, const std::string& cmd) {
  std::string line = "{\"id\":" + std::to_string(id) + ",\"token\":\"" + console_cmd::jsonEscape(token) +
                     "\",\"cmd\":\"" + console_cmd::jsonEscape(cmd) + "\"}";
  return line.size() > console_proto::kMaxCmdBytes ? std::string() : line;
}

// Linha de pedido de ferramenta MCP: {"id":N,"token":"...","tool":"...","args":{...}}. Limite de 512 KB.
inline std::string buildToolRequest(std::int64_t id, const std::string& token, const std::string& tool,
                                    std::string_view argsJson) {
  const std::string_view args = argsJson.empty() ? std::string_view("{}") : argsJson;
  std::string line = "{\"id\":" + std::to_string(id) + ",\"token\":\"" + console_cmd::jsonEscape(token) +
                     "\",\"tool\":\"" + console_cmd::jsonEscape(tool) + "\",\"args\":" + std::string(args) + "}";
  return line.size() > console_proto::kMaxFrameBytes ? std::string() : line;
}

struct Reply {
  bool ok = false;
  std::string text;   // data (ok) ou "[code] erro"
};

// Resposta do console (console_cmd::responseJson) -> texto para o MCP.
inline Reply parseReply(std::string_view line) {
  Reply r;
  const auto okv = field(line, "ok");
  if (!okv) { r.text = "resposta invalida do editor"; return r; }
  r.ok = *okv == "true";
  if (r.ok) {
    const auto data = field(line, "data");
    if (!data || *data == "null") r.text = "ok";
    else if (const auto s = strOf(data)) r.text = *s;
    else r.text = std::string(*data);
  } else {
    const auto code = strOf(field(line, "code")).value_or("error");
    r.text = "[" + code + "] " + strOf(field(line, "error")).value_or("falhou");
  }
  return r;
}

struct ToolCall {
  bool ok = false;
  std::string cmd;       // comando do console ou frame {"tool":...,"args":...} para o backend
  std::string tool;      // preenchido quando e chamada estruturada de ferramenta
  std::string argsJson;  // objeto JSON bruto de "arguments"
  std::string err;
};

// tools/call -> linha de comando do console ou chamada estruturada de ferramenta.
inline ToolCall mapToolCall(const std::string& name, std::string_view params) {
  ToolCall t;
  if (name == "list_console_commands") { t.ok = true; t.cmd = "help"; return t; }
  const auto args = field(params, "arguments");
  if (name == "run_console_command") {
    const auto cmd = args ? strOf(field(*args, "cmd")) : std::nullopt;
    if (!cmd || cmd->empty()) { t.err = "argumento 'cmd' (string) obrigatorio"; return t; }
    t.ok = true;
    t.cmd = *cmd;
    return t;
  }

  auto finishTool = [&](std::string_view rawArgs) {
    t.ok = true;
    t.tool = name;
    t.argsJson = std::string(rawArgs);
    t.cmd = "{\"tool\":\"" + console_cmd::jsonEscape(t.tool) + "\",\"args\":" + t.argsJson + "}";
    return t;
  };

  if (name == "project_list_files") {
    if (args && (args->empty() || (*args)[0] != '{')) { t.err = "arguments deve ser objeto JSON"; return t; }
    return finishTool(args ? *args : std::string_view("{}"));
  }
  if (name == "project_read_file" || name == "project_trash_file") {
    const auto p = args ? strOf(field(*args, "path")) : std::nullopt;
    if (!p || p->empty()) { t.err = "argumento 'path' (string) obrigatorio"; return t; }
    return finishTool(*args);
  }
  if (name == "project_create_file") {
    const auto p = args ? strOf(field(*args, "path")) : std::nullopt;
    const auto c = args ? strOf(field(*args, "content")) : std::nullopt;
    if (!p || p->empty()) { t.err = "argumento 'path' (string) obrigatorio"; return t; }
    if (!c) { t.err = "argumento 'content' (string) obrigatorio"; return t; }
    return finishTool(*args);
  }
  if (name == "project_edit_file") {
    const auto p = args ? strOf(field(*args, "path")) : std::nullopt;
    const auto oldT = args ? strOf(field(*args, "oldText")) : std::nullopt;
    const auto newT = args ? strOf(field(*args, "newText")) : std::nullopt;
    if (!p || p->empty()) { t.err = "argumento 'path' (string) obrigatorio"; return t; }
    if (!oldT || oldT->empty()) { t.err = "argumento 'oldText' (string) obrigatorio"; return t; }
    if (!newT) { t.err = "argumento 'newText' (string) obrigatorio"; return t; }
    return finishTool(*args);
  }
  if (name == "project_rename_file") {
    const auto from = args ? strOf(field(*args, "from")) : std::nullopt;
    const auto to = args ? strOf(field(*args, "to")) : std::nullopt;
    if (!from || from->empty()) { t.err = "argumento 'from' (string) obrigatorio"; return t; }
    if (!to || to->empty()) { t.err = "argumento 'to' (string) obrigatorio"; return t; }
    return finishTool(*args);
  }

  t.err = "ferramenta desconhecida: " + name;
  return t;
}

inline std::string rpcResult(std::string_view idRaw, const std::string& result) {
  return "{\"jsonrpc\":\"2.0\",\"id\":" + std::string(idRaw) + ",\"result\":" + result + "}";
}

inline std::string rpcError(std::string_view idRaw, int code, const std::string& msg) {
  return "{\"jsonrpc\":\"2.0\",\"id\":" + std::string(idRaw) + ",\"error\":{\"code\":" + std::to_string(code) +
         ",\"message\":\"" + console_cmd::jsonEscape(msg) + "\"}}";
}

inline std::string toolResult(const std::string& text, bool isError) {
  return "{\"content\":[{\"type\":\"text\",\"text\":\"" + console_cmd::jsonEscape(text) + "\"}],\"isError\":" +
         (isError ? "true" : "false") + "}";
}

inline std::string toolsListJson() {
  return "{\"tools\":["
         "{\"name\":\"run_console_command\",\"description\":\"Executa um comando do console do ToolEngine "
         "(ex.: feature.list, camera.orbit quadros=300). Use list_console_commands para ver os comandos.\","
         "\"inputSchema\":{\"type\":\"object\",\"properties\":{\"cmd\":{\"type\":\"string\","
         "\"description\":\"linha de comando do console\"}},\"required\":[\"cmd\"]}},"
         "{\"name\":\"list_console_commands\",\"description\":\"Lista os comandos disponiveis no console do editor.\","
         "\"inputSchema\":{\"type\":\"object\",\"properties\":{}}},"
         "{\"name\":\"project_list_files\",\"description\":\"Lista arquivos e pastas dentro do projeto atual.\","
         "\"inputSchema\":{\"type\":\"object\",\"properties\":{"
         "\"dir\":{\"type\":\"string\",\"description\":\"subpasta relativa (opcional, padrao raiz)\"},"
         "\"ext\":{\"type\":\"string\",\"description\":\"filtro de extensao (ex.: .cpp, .hlsl)\"},"
         "\"recursive\":{\"type\":\"boolean\",\"description\":\"listar subpastas (padrao true)\"},"
         "\"max\":{\"type\":\"integer\",\"description\":\"maximo de itens 1..1000 (padrao 200)\"}}}},"
         "{\"name\":\"project_read_file\",\"description\":\"Le arquivo de texto/codigo do projeto (ate 256 KB).\","
         "\"inputSchema\":{\"type\":\"object\",\"properties\":{"
         "\"path\":{\"type\":\"string\",\"description\":\"caminho relativo ao projeto\"},"
         "\"startLine\":{\"type\":\"integer\",\"description\":\"linha inicial 1-based (opcional)\"},"
         "\"endLine\":{\"type\":\"integer\",\"description\":\"linha final 1-based (opcional)\"}},"
         "\"required\":[\"path\"]}},"
         "{\"name\":\"project_create_file\",\"description\":\"Cria arquivo de codigo/texto no projeto (valida scripts).\","
         "\"inputSchema\":{\"type\":\"object\",\"properties\":{"
         "\"path\":{\"type\":\"string\",\"description\":\"caminho relativo ao projeto\"},"
         "\"content\":{\"type\":\"string\",\"description\":\"conteudo UTF-8 do arquivo\"},"
         "\"overwrite\":{\"type\":\"boolean\",\"description\":\"sobrescrever se existir (padrao false, pede confirmacao)\"},"
         "\"check\":{\"type\":\"boolean\",\"description\":\"validar script apos criar (padrao true)\"}},"
         "\"required\":[\"path\",\"content\"]}},"
         "{\"name\":\"project_edit_file\",\"description\":\"Substitui trecho exato em arquivo do projeto preservando fim de linha.\","
         "\"inputSchema\":{\"type\":\"object\",\"properties\":{"
         "\"path\":{\"type\":\"string\",\"description\":\"caminho relativo ao projeto\"},"
         "\"oldText\":{\"type\":\"string\",\"description\":\"trecho exato a substituir\"},"
         "\"newText\":{\"type\":\"string\",\"description\":\"novo trecho\"},"
         "\"replaceAll\":{\"type\":\"boolean\",\"description\":\"substituir todas as ocorrencias (padrao false)\"},"
         "\"check\":{\"type\":\"boolean\",\"description\":\"validar script apos editar (padrao true)\"}},"
         "\"required\":[\"path\",\"oldText\",\"newText\"]}},"
         "{\"name\":\"project_rename_file\",\"description\":\"Renomeia ou move arquivo dentro do projeto.\","
         "\"inputSchema\":{\"type\":\"object\",\"properties\":{"
         "\"from\":{\"type\":\"string\",\"description\":\"caminho relativo atual\"},"
         "\"to\":{\"type\":\"string\",\"description\":\"novo caminho relativo\"}},"
         "\"required\":[\"from\",\"to\"]}},"
         "{\"name\":\"project_trash_file\",\"description\":\"Move arquivo do projeto para a lixeira .tool_trash (pede confirmacao).\","
         "\"inputSchema\":{\"type\":\"object\",\"properties\":{"
         "\"path\":{\"type\":\"string\",\"description\":\"caminho relativo ao projeto\"}},"
         "\"required\":[\"path\"]}}"
         "]}";
}

// Uma linha de entrada -> uma linha de saida ("" = nada a responder: notificacao).
inline std::string handleLine(const std::string& line, const Backend& be) {
  std::string_view v = line;
  detail::Cursor c{v, 0};
  c.ws();
  const bool obj = !c.eof() && c.s[c.i] == '{';
  if (!obj || !detail::skipValue(c) || (c.ws(), !c.eof())) return rpcError("null", -32700, "JSON invalido");

  const auto idv = field(v, "id");
  const std::string_view id = idv ? *idv : std::string_view("null");
  const std::string method = strOf(field(v, "method")).value_or("");
  if (!idv) return {};   // notificacao (ex.: notifications/initialized): sem resposta
  if (method.empty()) return rpcError(id, -32600, "falta method");

  const std::string_view params = field(v, "params").value_or(std::string_view("{}"));
  if (method == "initialize") {
    const std::string ver = strOf(field(params, "protocolVersion")).value_or("2024-11-05");
    return rpcResult(id, "{\"protocolVersion\":\"" + console_cmd::jsonEscape(ver) +
                             "\",\"capabilities\":{\"tools\":{}},\"serverInfo\":{\"name\":\"ToolEngine\",\"version\":\"0.1.0\"}}");
  }
  if (method == "ping") return rpcResult(id, "{}");
  if (method == "tools/list") return rpcResult(id, toolsListJson());
  if (method == "tools/call") {
    const ToolCall t = mapToolCall(strOf(field(params, "name")).value_or(""), params);
    if (!t.ok) return rpcError(id, -32602, t.err);
    std::string reply;
    if (!be(t.cmd, reply)) return rpcResult(id, toolResult(reply, true));   // erro de ferramenta, nao do protocolo
    const Reply r = parseReply(reply);
    return rpcResult(id, toolResult(r.text, !r.ok));
  }
  return rpcError(id, -32601, "metodo desconhecido: " + method);
}

// Sessao do editor (session-<pid>.json gravado por ConsoleServer::start).
struct SessionInfo {
  std::string pipe, token, project;
  std::int64_t pid = 0;   // 0 = arquivo sem pid
};

inline std::optional<SessionInfo> parseSession(std::string_view json) {
  SessionInfo s;
  s.pipe = strOf(field(json, "pipe")).value_or("");
  s.token = strOf(field(json, "token")).value_or("");
  s.project = strOf(field(json, "project")).value_or("");
  if (const auto pid = field(json, "pid")) {
    detail::Cursor c{*pid, 0};
    if (!detail::readInt64(c, s.pid)) s.pid = 0;
  }
  if (s.pipe.empty() || s.token.empty()) return std::nullopt;
  return s;
}

#if defined(_WIN32)

inline std::string lower(std::string s) {
  for (char& ch : s) { if (ch == '/') ch = '\\'; ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch))); }
  return s;
}

// Editor fechado a forca deixa o arquivo da sessao para tras; sem este filtro cada pedido tentaria todos eles.
inline bool processAlive(std::int64_t pid) {
  const HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(pid));
  if (!h) return GetLastError() == ERROR_ACCESS_DENIED;
  const bool alive = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
  CloseHandle(h);
  return alive;
}

// Sessoes do mais recente ao mais antigo; com `project`, so as que casam (contem uma a outra, sem diferenciar caixa).
inline std::vector<SessionInfo> findSessions(const std::string& project) {
  namespace fs = std::filesystem;
  std::vector<std::pair<fs::file_time_type, SessionInfo>> found;
  std::error_code ec;
  const char* base = std::getenv("LOCALAPPDATA");
  if (!base || !*base) return {};
  for (const auto& e : fs::directory_iterator(fs::path(base) / "ToolEngine" / "console", ec)) {
    const std::string n = e.path().filename().string();
    if (n.rfind("session-", 0) != 0 || e.path().extension() != ".json") continue;
    std::ifstream f(e.path(), std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    auto s = parseSession(ss.str());
    if (!s || (s->pid > 0 && !processAlive(s->pid))) continue;
    if (!project.empty()) {
      const std::string a = lower(s->project), b = lower(project);
      if (a.find(b) == std::string::npos && b.find(a) == std::string::npos) continue;
    }
    found.emplace_back(e.last_write_time(ec), std::move(*s));
  }
  std::sort(found.begin(), found.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
  std::vector<SessionInfo> out;
  for (auto& p : found) out.push_back(std::move(p.second));
  return out;
}

// Uma conexao por chamada: o servidor desconecta clientes ociosos (60 s) e atende um por vez.
// Prazo total por pedido (perf.soak acima de 10 min: so pelo Console do editor). Passou dele, o editor esta preso (laco em script, caixa
// do Windows): a ponte responde com erro em vez de travar o cliente junto. O pedido pode ter sido executado: nao repetir.
inline constexpr DWORD kReplyTimeoutMs = 11u * 60u * 1000u;
inline constexpr DWORD kBusyWaitMs = 10u * 1000u;   // quanto esperar a vez quando outro cliente esta em atendimento
enum class PipeResult { Ok, NoEditor, TimedOut, Busy };

// Conecta ao editor, esperando a vez. `h` so vale com Ok.
inline PipeResult openPipe(const std::string& pipe, HANDLE& h, DWORD waitMs) {
  const std::wstring name(pipe.begin(), pipe.end());   // nome do pipe e ASCII
  const ULONGLONG deadline = GetTickCount64() + waitMs;
  for (int missing = 0;;) {
    h = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
    if (h != INVALID_HANDLE_VALUE) return PipeResult::Ok;
    const DWORD err = GetLastError();
    // Entre um cliente e outro o servidor fecha o pipe e cria o proximo: por um instante o nome nao existe.
    if (err != ERROR_PIPE_BUSY && (err != ERROR_FILE_NOT_FOUND || ++missing > 5)) return PipeResult::NoEditor;
    const ULONGLONG now = GetTickCount64();
    if (now >= deadline) return err == ERROR_PIPE_BUSY ? PipeResult::Busy : PipeResult::NoEditor;
    if (err == ERROR_PIPE_BUSY) WaitNamedPipeW(name.c_str(), static_cast<DWORD>(deadline - now));
    else Sleep(20);
  }
}

inline PipeResult pipeRoundTrip(const SessionInfo& s, const std::string& request, std::string& reply, DWORD timeoutMs = kReplyTimeoutMs) {
  HANDLE h = INVALID_HANDLE_VALUE;
  if (const PipeResult opened = openPipe(s.pipe, h, (std::min)(timeoutMs, kBusyWaitMs)); opened != PipeResult::Ok) return opened;
  OVERLAPPED ov{};
  ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  const ULONGLONG deadline = GetTickCount64() + timeoutMs;
  // Uma operacao dentro do que resta do prazo. No fim do prazo cancela e espera o cancelamento: `ov` e o buffer sao da pilha.
  auto io = [&](auto start, DWORD& n) {
    ResetEvent(ov.hEvent);
    if (!start(&ov) && GetLastError() != ERROR_IO_PENDING) return PipeResult::NoEditor;
    const ULONGLONG now = GetTickCount64();
    const bool late = WaitForSingleObject(ov.hEvent, now < deadline ? static_cast<DWORD>(deadline - now) : 0) == WAIT_TIMEOUT;
    if (late) CancelIoEx(h, &ov);
    if (GetOverlappedResult(h, &ov, &n, TRUE)) return PipeResult::Ok;   // pode ter terminado junto com o cancelamento
    return late ? PipeResult::TimedOut : PipeResult::NoEditor;
  };
  const std::string out = request + "\n";
  DWORD n = 0;
  PipeResult r = io([&](OVERLAPPED* o) { return WriteFile(h, out.data(), static_cast<DWORD>(out.size()), nullptr, o); }, n);
  reply.clear();
  while (r == PipeResult::Ok) {
    char buf[4096];
    r = io([&](OVERLAPPED* o) { return ReadFile(h, buf, sizeof buf, nullptr, o); }, n);
    if (r == PipeResult::Ok && n == 0) r = PipeResult::NoEditor;
    if (r != PipeResult::Ok) break;
    reply.append(buf, n);
    const auto nl = reply.find('\n');
    if (nl != std::string::npos) { reply.resize(nl); break; }
  }
  CloseHandle(ov.hEvent);
  CloseHandle(h);
  if (!reply.empty() && reply.back() == '\r') reply.pop_back();
  return r == PipeResult::Ok && reply.empty() ? PipeResult::NoEditor : r;
}

// Laco da ponte. Retorna o codigo de saida do processo.
inline int run(const std::string& project) {
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);   // sem '\r\n': uma linha = uma mensagem
  std::int64_t nextId = 1;
  const Backend be = [&](const std::string& cmd, std::string& reply) {
    const bool isTool = cmd.rfind("{\"tool\":", 0) == 0;
    for (const SessionInfo& s : findSessions(project)) {   // sessao velha (editor fechado sem limpar) cai para a proxima
      std::string req;
      if (isTool) {
        req = "{\"id\":" + std::to_string(nextId++) + ",\"token\":\"" + console_cmd::jsonEscape(s.token) +
              "\"," + cmd.substr(1);
        if (req.size() > console_proto::kMaxFrameBytes) req.clear();
      } else {
        req = buildRequest(nextId++, s.token, cmd);
      }
      if (req.empty()) {
        const std::size_t lim = isTool ? console_proto::kMaxFrameBytes : console_proto::kMaxCmdBytes;
        reply = "pedido longo demais (limite " + std::to_string(lim) + " bytes)";
        return false;
      }
      const PipeResult r = pipeRoundTrip(s, req, reply);
      if (r == PipeResult::Ok) return true;
      if (r == PipeResult::Busy) { reply = kBusyMsg; return false; }
      if (r == PipeResult::TimedOut) {
        reply = "o editor nao respondeu no prazo; o comando pode ter sido executado. Veja a janela do editor antes de repetir";
        return false;
      }
    }
    reply = kNoEditorMsg;
    return false;
  };
  std::string line;
  while (std::getline(std::cin, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty()) continue;
    const std::string out = handleLine(line, be);
    if (!out.empty()) { std::cout << out << '\n'; std::cout.flush(); }
  }
  return 0;
}

#endif

}  // namespace editor::mcp_bridge
