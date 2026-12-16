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

// Linha de pedido do console: {"id":N,"token":"...","cmd":"..."}. Vazia se passar do limite do protocolo.
inline std::string buildRequest(std::int64_t id, const std::string& token, const std::string& cmd) {
  std::string line = "{\"id\":" + std::to_string(id) + ",\"token\":\"" + console_cmd::jsonEscape(token) +
                     "\",\"cmd\":\"" + console_cmd::jsonEscape(cmd) + "\"}";
  return line.size() > console_proto::kMaxLineBytes ? std::string() : line;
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
  std::string cmd;   // comando do console
  std::string err;
};

// tools/call -> linha de comando do console.
inline ToolCall mapToolCall(const std::string& name, std::string_view params) {
  ToolCall t;
  if (name == "list_console_commands") { t.ok = true; t.cmd = "help"; return t; }
  if (name == "run_console_command") {
    const auto args = field(params, "arguments");
    const auto cmd = args ? strOf(field(*args, "cmd")) : std::nullopt;
    if (!cmd || cmd->empty()) { t.err = "argumento 'cmd' (string) obrigatorio"; return t; }
    t.ok = true;
    t.cmd = *cmd;
    return t;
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
         "\"inputSchema\":{\"type\":\"object\",\"properties\":{}}}]}";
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
};

inline std::optional<SessionInfo> parseSession(std::string_view json) {
  SessionInfo s;
  s.pipe = strOf(field(json, "pipe")).value_or("");
  s.token = strOf(field(json, "token")).value_or("");
  s.project = strOf(field(json, "project")).value_or("");
  if (s.pipe.empty() || s.token.empty()) return std::nullopt;
  return s;
}

#if defined(_WIN32)

inline std::string lower(std::string s) {
  for (char& ch : s) { if (ch == '/') ch = '\\'; ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch))); }
  return s;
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
    if (!s) continue;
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
// shortcut: leitura bloqueante sem timeout; se o editor travar, a ponte espera. Upgrade: overlapped + prazo.
inline bool pipeRoundTrip(const SessionInfo& s, const std::string& request, std::string& reply) {
  const std::wstring name(s.pipe.begin(), s.pipe.end());   // nome do pipe e ASCII
  HANDLE h = INVALID_HANDLE_VALUE;
  for (int tries = 0; tries < 2; ++tries) {
    h = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h != INVALID_HANDLE_VALUE || GetLastError() != ERROR_PIPE_BUSY) break;
    WaitNamedPipeW(name.c_str(), 2000);   // outro cliente em atendimento
  }
  if (h == INVALID_HANDLE_VALUE) return false;
  const std::string out = request + "\n";
  DWORD n = 0;
  bool ok = WriteFile(h, out.data(), static_cast<DWORD>(out.size()), &n, nullptr) != 0;
  reply.clear();
  while (ok) {
    char buf[4096];
    if (!ReadFile(h, buf, sizeof buf, &n, nullptr) || n == 0) { ok = false; break; }
    reply.append(buf, n);
    const auto nl = reply.find('\n');
    if (nl != std::string::npos) { reply.resize(nl); break; }
  }
  CloseHandle(h);
  if (!reply.empty() && reply.back() == '\r') reply.pop_back();
  return ok && !reply.empty();
}

// Laco da ponte. Retorna o codigo de saida do processo.
inline int run(const std::string& project) {
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);   // sem '\r\n': uma linha = uma mensagem
  std::int64_t nextId = 1;
  const Backend be = [&](const std::string& cmd, std::string& reply) {
    for (const SessionInfo& s : findSessions(project)) {   // sessao velha (editor fechado sem limpar) cai para a proxima
      const std::string req = buildRequest(nextId++, s.token, cmd);
      if (req.empty()) { reply = "comando longo demais (limite " + std::to_string(console_proto::kMaxLineBytes) + " bytes)"; return false; }
      if (pipeRoundTrip(s, req, reply)) return true;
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
