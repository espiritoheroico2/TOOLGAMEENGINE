// ToolEngine Editor - protocolo do canal externo do Console (parte pura, sem Windows, sem Editor).
//
// Pedido (uma linha JSON):
//   - comando texto (ate 4096 bytes): {"id":1,"token":"...","cmd":"camera.orbit quadros=300"}
//   - chamada de ferramenta (ate 512 KB): {"id":1,"token":"...","tool":"project_edit_file","args":{...}}
// Resposta (uma linha JSON, console_cmd::responseJson): {"id":1,"ok":true,"code":"ok","data":...}
//                                                      {"id":1,"ok":false,"code":"denied","error":"token invalido"}
// `id` e inteiro de 64 bits; sem id inteiro o pedido vira code "parse" (resposta com "id":null).
// Session decide o que fazer com cada linha: enfileirar, so responder, ou responder e desconectar
// (5 tokens errados por conexao, linha longa demais). Testes: tests/test_console_proto.cpp.
#pragma once

#include "console_cmd.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace editor::console_proto {

inline constexpr std::size_t kMaxLineBytes = 4096;
inline constexpr std::size_t kMaxCmdBytes = kMaxLineBytes;
inline constexpr std::size_t kMaxFrameBytes = 512u * 1024u;
inline constexpr int kMaxBadTokens = 5;
inline constexpr double kDeniedWindowSec = 10.0;

struct Request {
  std::optional<std::int64_t> id;
  std::string token;
  std::string cmd;
  std::string tool;      // ferramenta MCP estruturada (alternativa a cmd)
  std::string argsJson;  // objeto JSON bruto de "args"
  std::string error;     // vazio = pedido bem formado
};

namespace detail {

struct Cursor {
  std::string_view s;
  std::size_t i = 0;
  void ws() { while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) ++i; }
  bool eof() const { return i >= s.size(); }
};

inline int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

inline void appendUtf8(std::string& out, unsigned cp) {
  if (cp < 0x80) out.push_back(static_cast<char>(cp));
  else if (cp < 0x800) { out.push_back(static_cast<char>(0xC0 | (cp >> 6))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
  else { out.push_back(static_cast<char>(0xE0 | (cp >> 12))); out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
}

// Le uma string JSON (cursor em '"'). false se invalida.
inline bool readString(Cursor& c, std::string& out) {
  if (c.eof() || c.s[c.i] != '"') return false;
  ++c.i;
  out.clear();
  while (!c.eof()) {
    const char ch = c.s[c.i++];
    if (ch == '"') return true;
    if (ch != '\\') { out.push_back(ch); continue; }
    if (c.eof()) return false;
    const char e = c.s[c.i++];
    switch (e) {
      case '"': out.push_back('"'); break;
      case '\\': out.push_back('\\'); break;
      case '/': out.push_back('/'); break;
      case 'b': out.push_back('\b'); break;
      case 'f': out.push_back('\f'); break;
      case 'n': out.push_back('\n'); break;
      case 'r': out.push_back('\r'); break;
      case 't': out.push_back('\t'); break;
      case 'u': {
        if (c.i + 4 > c.s.size()) return false;
        unsigned cp = 0;
        for (int k = 0; k < 4; ++k) {
          const int h = hexVal(c.s[c.i++]);
          if (h < 0) return false;
          cp = cp * 16 + static_cast<unsigned>(h);
        }
        appendUtf8(out, cp);
        break;
      }
      default: return false;
    }
  }
  return false;   // sem aspas de fechamento
}

// Pula qualquer valor JSON (cursor no primeiro caractere do valor). false se invalido.
inline bool skipValue(Cursor& c, int depth = 0) {
  if (depth > 32) return false;
  c.ws();
  if (c.eof()) return false;
  const char ch = c.s[c.i];
  if (ch == '"') { std::string tmp; return readString(c, tmp); }
  if (ch == '{' || ch == '[') {
    const char close = ch == '{' ? '}' : ']';
    ++c.i;
    c.ws();
    if (!c.eof() && c.s[c.i] == close) { ++c.i; return true; }
    while (true) {
      if (ch == '{') {
        std::string key;
        c.ws();
        if (!readString(c, key)) return false;
        c.ws();
        if (c.eof() || c.s[c.i++] != ':') return false;
      }
      if (!skipValue(c, depth + 1)) return false;
      c.ws();
      if (c.eof()) return false;
      const char sep = c.s[c.i++];
      if (sep == close) return true;
      if (sep != ',') return false;
    }
  }
  // numero ou literal (true/false/null)
  const std::size_t start = c.i;
  while (!c.eof()) {
    const char x = c.s[c.i];
    if (x == ',' || x == '}' || x == ']' || x == ' ' || x == '\t' || x == '\r' || x == '\n') break;
    ++c.i;
  }
  return c.i > start;
}

// Inteiro de 64 bits estrito: -?digitos, sem fracao nem expoente, sem estouro.
inline bool readInt64(Cursor& c, std::int64_t& out) {
  const std::size_t start = c.i;
  bool neg = false;
  if (!c.eof() && c.s[c.i] == '-') { neg = true; ++c.i; }
  const std::size_t digits = c.i;
  unsigned long long v = 0;
  const unsigned long long limit = neg ? 9223372036854775808ULL : 9223372036854775807ULL;
  while (!c.eof() && c.s[c.i] >= '0' && c.s[c.i] <= '9') {
    const unsigned d = static_cast<unsigned>(c.s[c.i] - '0');
    if (v > (limit - d) / 10) { c.i = start; return false; }
    v = v * 10 + d;
    ++c.i;
  }
  if (c.i == digits) { c.i = start; return false; }
  if (!c.eof() && (c.s[c.i] == '.' || c.s[c.i] == 'e' || c.s[c.i] == 'E')) { c.i = start; return false; }
  out = neg ? static_cast<std::int64_t>(0 - v) : static_cast<std::int64_t>(v);
  return true;
}

}  // namespace detail

inline Request parseRequest(std::string_view line) {
  Request r;
  detail::Cursor c{line, 0};
  c.ws();
  if (c.eof() || c.s[c.i] != '{') { r.error = "pedido nao e um objeto JSON"; return r; }
  ++c.i;
  bool haveCmd = false;
  bool haveTool = false;
  bool haveArgs = false;
  c.ws();
  if (!c.eof() && c.s[c.i] == '}') { ++c.i; }
  else {
    while (true) {
      std::string key;
      c.ws();
      if (!detail::readString(c, key)) { r.error = "chave invalida"; return r; }
      c.ws();
      if (c.eof() || c.s[c.i++] != ':') { r.error = "falta ':'"; return r; }
      c.ws();
      if (key == "id") {
        std::int64_t v = 0;
        if (!detail::readInt64(c, v)) { r.id.reset(); r.error = "id deve ser inteiro"; return r; }
        r.id = v;
      } else if (key == "token") {
        if (!detail::readString(c, r.token)) { r.error = "token deve ser string"; return r; }
      } else if (key == "cmd") {
        if (!detail::readString(c, r.cmd)) { r.error = "cmd deve ser string"; return r; }
        haveCmd = true;
      } else if (key == "tool") {
        if (!detail::readString(c, r.tool)) { r.error = "tool deve ser string"; return r; }
        haveTool = true;
      } else if (key == "args") {
        if (c.eof() || c.s[c.i] != '{') { r.error = "args deve ser objeto JSON"; return r; }
        const std::size_t argsStart = c.i;
        if (!detail::skipValue(c)) { r.error = "args JSON invalido"; return r; }
        r.argsJson = std::string(c.s.substr(argsStart, c.i - argsStart));
        haveArgs = true;
      } else if (!detail::skipValue(c)) {
        r.error = "JSON invalido";
        return r;
      }
      c.ws();
      if (c.eof()) { r.error = "JSON incompleto"; return r; }
      const char sep = c.s[c.i++];
      if (sep == '}') break;
      if (sep != ',') { r.error = "JSON invalido"; return r; }
    }
  }
  c.ws();
  if (!c.eof()) { r.error = "texto depois do objeto"; return r; }
  if (!r.id) { r.error = "falta id inteiro"; return r; }
  if (!haveCmd && !haveTool) { r.error = "falta cmd ou tool"; return r; }
  if (haveCmd && haveTool) { r.error = "cmd e tool sao mutuamente exclusivos"; return r; }
  if (haveTool && !haveArgs) r.argsJson = "{}";
  return r;
}

// Comparacao sem saida antecipada (o tempo nao depende de onde os textos diferem).
inline bool tokenEquals(std::string_view a, std::string_view b) {
  unsigned diff = a.size() == b.size() ? 0u : 1u;
  const std::size_t n = a.size() < b.size() ? a.size() : b.size();
  for (std::size_t i = 0; i < n; ++i) diff |= static_cast<unsigned>(static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i]));
  return diff == 0u && !a.empty();
}

struct Decision {
  enum Kind { Enqueue, Reply, ReplyAndClose };
  Kind kind = Reply;
  std::string reply;               // linha de resposta (Reply/ReplyAndClose)
  std::optional<std::int64_t> id;
  std::string cmd;                 // so em Enqueue (pedido "cmd")
  std::string tool;                // so em Enqueue (pedido "tool")
  std::string argsJson;            // so em Enqueue (objeto JSON de "args")
  std::string auditCode;           // code para a auditoria de recusas ("parse", "denied"); vazio em Enqueue
  bool countAsDenied = false;      // entra no agregador de recusas repetidas
};

// Estado de uma conexao: decide o destino de cada linha recebida.
class Session {
 public:
  explicit Session(std::string token) : token_(std::move(token)) {}

  Decision onLine(std::string_view line) {
    Decision d;
    if (line.size() > kMaxFrameBytes) {
      d.kind = Decision::ReplyAndClose;
      d.auditCode = "parse";
      d.reply = console_cmd::responseJson(console_cmd::fail("parse", "linha longa demais"), std::nullopt);
      closed_ = true;
      return d;
    }
    Request rq = parseRequest(line);
    if (!rq.error.empty()) {
      d.auditCode = "parse";
      d.id = rq.id;
      d.reply = console_cmd::responseJson(console_cmd::fail("parse", rq.error), rq.id);
      if (line.size() > kMaxCmdBytes) { d.kind = Decision::ReplyAndClose; closed_ = true; }
      return d;
    }
    d.id = rq.id;
    if (!tokenEquals(rq.token, token_)) {
      ++bad_;
      d.auditCode = "denied";
      d.countAsDenied = true;
      d.reply = console_cmd::responseJson(console_cmd::fail("denied", "token invalido"), rq.id);
      // Desconecta tambem se cliente nao autenticado tentar mandar frame > 4 KB.
      if (bad_ >= kMaxBadTokens || line.size() > kMaxCmdBytes) { d.kind = Decision::ReplyAndClose; closed_ = true; }
      return d;
    }
    if (!rq.tool.empty()) {
      d.kind = Decision::Enqueue;
      d.tool = std::move(rq.tool);
      d.argsJson = rq.argsJson.empty() ? std::string("{}") : std::move(rq.argsJson);
      return d;
    }
    if (line.size() > kMaxCmdBytes) {
      d.kind = Decision::ReplyAndClose;
      d.auditCode = "parse";
      d.reply = console_cmd::responseJson(console_cmd::fail("parse", "comando longo demais"), rq.id);
      closed_ = true;
      return d;
    }
    if (rq.cmd.empty()) {
      d.auditCode = "parse";
      d.reply = console_cmd::responseJson(console_cmd::fail("parse", "comando vazio"), rq.id);
      return d;
    }
    d.kind = Decision::Enqueue;
    d.cmd = std::move(rq.cmd);
    return d;
  }

  [[nodiscard]] bool closed() const { return closed_; }
  [[nodiscard]] int badAttempts() const { return bad_; }

 private:
  std::string token_;
  int bad_ = 0;
  bool closed_ = false;
};

// Uma linha da auditoria: "<data hora>\t<origem>\t<code>\t<comando escapado>". O comando passa por jsonEscape
// (sem quebra de linha nem controle cru), entao uma linha do arquivo e sempre um pedido.
inline std::string formatAuditLine(std::string_view timeText, std::string_view origin, std::string_view command, std::string_view code) {
  std::string out;
  out.reserve(timeText.size() + origin.size() + command.size() + code.size() + 8);
  out.append(timeText).push_back('\t');
  out.append(console_cmd::jsonEscape(origin)).push_back('\t');
  out.append(console_cmd::jsonEscape(code)).push_back('\t');
  out.append(console_cmd::jsonEscape(command));
  return out;
}

// Recusas repetidas (token errado): a primeira sai logo; depois, no maximo uma linha a cada 10 s com a contagem.
class DeniedAggregator {
 public:
  void add() { ++count_; }
  std::optional<std::size_t> poll(double nowSec) {
    if (count_ == 0) return std::nullopt;
    if (haveEmitted_ && nowSec - lastEmit_ < kDeniedWindowSec) return std::nullopt;
    const std::size_t n = count_;
    count_ = 0;
    lastEmit_ = nowSec;
    haveEmitted_ = true;
    return n;
  }

 private:
  std::size_t count_ = 0;
  double lastEmit_ = 0.0;
  bool haveEmitted_ = false;
};

}  // namespace editor::console_proto
