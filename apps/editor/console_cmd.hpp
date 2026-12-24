// ToolEngine Editor - parser de linha de comando e registro de comandos do console.
//
// Header-only, apenas biblioteca padrao (sem SDL, sem editor). Usado pelo painel Console e
// pelos testes headless (Etapa A). Servira de base para leitura (B), controle (C) e canal externo (D).
#pragma once

#include <cmath>
#include <cstddef>
#include <cctype>
#include <cstdlib>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json_text.hpp"

namespace editor::console_cmd {

// Mesma funcao do json_text.hpp: uma fonte so para o console e o MCP.
using ::editor::json_text::jsonEscape;

// Numeros e booleanos em texto JSON (NaN vira 0); fonte unica para console e Cena.
inline std::string jn(double v, int dec = 3) {
  if (!std::isfinite(v)) v = 0.0;
  char buf[48];
  std::snprintf(buf, sizeof buf, "%.*f", dec, v);
  return buf;
}

inline const char* jb(bool v) { return v ? "true" : "false"; }

inline std::string q(std::string_view s) { return "\"" + jsonEscape(s) + "\""; }

// Nivel de permissao do comando: Danger exige confirmacao (Etapa D/6); Read e Edit livres no painel.
enum class Perm : std::uint8_t { Read, Edit, Danger };

struct Arg {
  std::string name;
  bool required = false;
  std::string help;
};

struct Parsed {
  std::string name;                         // normalizado em minusculas
  std::vector<std::string> pos;             // argumentos posicionais
  std::map<std::string, std::string> named; // chave em minusculas, valor como digitado
  std::string error;                        // vazio = ok
};

struct Result {
  bool ok = true;
  std::string code = "ok";          // "ok", "parse", "unknown", "missing_arg", "denied", "error", "bad_arg"
  std::string command;              // nome normalizado do comando executado, vazio se nao identificado
  std::string text;                 // mensagem para humano (painel Console)
  std::string json;                 // {"ok":true,"code":"ok","data":...} ou {"ok":false,"code":"...","error":"..."}
  std::string dataJson = "null";    // valor de "data" (JSON ja valido); usado por responseJson sem mexer em `json`
  std::uint32_t deferFrames = 0;    // resposta final sai apenas apos N quadros (o executor segura a origem)
  std::string deferKey;             // nao vazio: a resposta pode ser concluida/cancelada pelo executor via essa chave;
                                    // com deferFrames == 0 ela so sai quando o dono da chave concluir o trabalho
};

namespace detail {

inline constexpr std::size_t kMaxLineBytes = 4096;

inline bool isWhitespace(char c) {
  return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

inline char toLowerAsciiChar(char c) {
  return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

inline std::string toLowerAscii(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) out.push_back(toLowerAsciiChar(c));
  return out;
}

inline bool isValidArgName(std::string_view s) {
  if (s.empty()) return false;
  if (s[0] < 'a' || s[0] > 'z') return false;
  for (std::size_t i = 1; i < s.size(); ++i) {
    const char c = s[i];
    const bool valid = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                       c == '_' || c == '.' || c == '-';
    if (!valid) return false;
  }
  return true;
}

inline const char* permName(Perm p) {
  switch (p) {
    case Perm::Read: return "read";
    case Perm::Edit: return "edit";
    case Perm::Danger: return "danger";
  }
  return "read";
}

}  // namespace detail

inline Result okText(std::string text, std::string dataJson = "null") {
  Result r;
  r.ok = true;
  r.code = "ok";
  r.text = std::move(text);
  if (dataJson.empty()) dataJson = "null";
  r.dataJson = dataJson;
  const std::string_view data = dataJson;
  r.json.reserve(28 + data.size());
  r.json = "{\"ok\":true,\"code\":\"ok\",\"data\":";
  r.json.append(data);
  r.json.push_back('}');
  return r;
}

inline Result fail(std::string code, std::string error) {
  Result r;
  r.ok = false;
  r.code = code.empty() ? std::string("error") : std::move(code);
  r.json = "{\"ok\":false,\"code\":\"" + jsonEscape(r.code) +
           "\",\"error\":\"" + jsonEscape(error) + "\"}";
  r.text = std::move(error);
  return r;
}

inline Result fail(std::string error) {
  return fail("error", std::move(error));
}

// Resposta de UMA linha para o canal externo, montada a partir dos campos do Result (nunca mexe em Result.json).
// id: inteiro de 64 bits do pedido; sem id (pedido invalido) sai "id":null.
inline std::string responseJson(const Result& r, std::optional<std::int64_t> id) {
  std::string out = "{\"id\":";
  out += id ? std::to_string(*id) : std::string("null");
  if (r.ok) {
    out += ",\"ok\":true,\"code\":\"" + jsonEscape(r.code.empty() ? std::string("ok") : r.code) + "\",\"data\":";
    out += r.dataJson.empty() ? std::string("null") : r.dataJson;
    out += "}";
  } else {
    out += ",\"ok\":false,\"code\":\"" + jsonEscape(r.code.empty() ? std::string("error") : r.code) +
           "\",\"error\":\"" + jsonEscape(r.text) + "\"}";
  }
  return out;
}

inline Parsed parse(std::string_view line) {
  Parsed out;
  if (line.size() > detail::kMaxLineBytes) {
    out.error = "linha longa demais";
    return out;
  }

  std::size_t i = 0;
  const std::size_t n = line.size();
  while (i < n && detail::isWhitespace(line[i])) ++i;
  if (i == n) {
    out.error = "linha vazia";
    return out;
  }
  if (line[i] == '#') {
    return out;   // comentario: name vazio e error vazio
  }

  bool firstToken = true;
  while (i < n) {
    while (i < n && detail::isWhitespace(line[i])) ++i;
    if (i == n) break;

    std::string value;
    bool inQuotes = false;
    bool hasUnquotedEq = false;
    std::size_t eqPos = 0;
    bool keyHadQuotes = false;

    while (i < n) {
      const char ch = line[i];
      if (inQuotes) {
        if (ch == '\\') {
          if (i + 1 < n && (line[i + 1] == '"' || line[i + 1] == '\\')) {
            value.push_back(line[i + 1]);
            i += 2;
            continue;
          }
          value.push_back(ch);
          ++i;
          continue;
        }
        if (ch == '"') {
          inQuotes = false;
          ++i;
          continue;
        }
        value.push_back(ch);
        ++i;
      } else {
        if (detail::isWhitespace(ch)) {
          break;
        }
        if (ch == '"') {
          inQuotes = true;
          if (!hasUnquotedEq) keyHadQuotes = true;
          ++i;
          continue;
        }
        if (ch == '=' && !hasUnquotedEq) {
          hasUnquotedEq = true;
          eqPos = value.size();
        }
        value.push_back(ch);
        ++i;
      }
    }

    if (inQuotes) {
      out.error = "aspas sem fechar";
      return out;
    }

    if (firstToken) {
      firstToken = false;
      if (value.empty()) {
        out.error = "linha vazia";
        return out;
      }
      out.name = detail::toLowerAscii(value);
      continue;
    }

    bool isNamed = false;
    if (hasUnquotedEq && !keyHadQuotes && eqPos > 0) {
      std::string key = detail::toLowerAscii(std::string_view(value).substr(0, eqPos));
      if (detail::isValidArgName(key)) {
        isNamed = true;
        if (out.named.find(key) != out.named.end()) {
          out.error = "argumento repetido: " + key;
          return out;
        }
        out.named.emplace(std::move(key), value.substr(eqPos + 1));
      }
    }

    if (!isNamed) {
      out.pos.push_back(std::move(value));
    }
  }

  return out;
}

struct Command {
  std::string name;
  std::string group;   // "console", "scene", "obj", "camera", "settings", "profiler", "play"
  std::string help;
  Perm perm = Perm::Read;
  std::vector<Arg> args;
  std::function<Result(const Parsed&)> run;
  // Opcional: motivo pelo qual ESTE pedido precisa de confirmacao, mesmo com perm menor (vazio = nao precisa).
  std::function<std::string(const Parsed&)> confirmWhy = {};
};

// Numero de um argumento. A engine guarda float: valor finito em double que nao cabe em float viraria infinito.
inline bool parseNum(std::string_view s, double& out) {
  std::size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  const std::string t(s.substr(a, b - a));
  if (t.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end == t.c_str() || *end != '\0' || !std::isfinite(static_cast<float>(v))) return false;
  out = v;
  return true;
}

// Resolve argumento conforme a regra 4: nome=valor preenche primeiro; depois posicionais
// preenchem, na ordem de cmd.args, os que faltam.
inline const std::string* argValue(const Command& cmd, const Parsed& parsed, std::string_view argName) {
  const std::string targetKey = detail::toLowerAscii(argName);
  std::size_t posIdx = 0;
  for (const Arg& a : cmd.args) {
    const std::string argKey = detail::toLowerAscii(a.name);
    const auto it = parsed.named.find(argKey);
    const std::string* val = nullptr;
    if (it != parsed.named.end()) {
      val = &it->second;
    } else if (posIdx < parsed.pos.size()) {
      val = &parsed.pos[posIdx++];
    }
    if (argKey == targetKey) {
      return val;
    }
  }
  return nullptr;
}

class Registry {
 public:
  bool add(Command c) {
    c.name = detail::toLowerAscii(c.name);
    if (c.name.empty()) return false;
    return cmds_.emplace(c.name, std::move(c)).second;
  }

  const Command* find(std::string_view name) const {
    const auto it = cmds_.find(detail::toLowerAscii(name));
    return it == cmds_.end() ? nullptr : &it->second;
  }

  // Por que o pedido so pode rodar com confirmacao; vazio = pode rodar direto. Unica regra: quem executa e quem pergunta usam esta.
  static std::string confirmReason(const Command& c, const Parsed& p) {
    if (c.confirmWhy) if (std::string why = c.confirmWhy(p); !why.empty()) return why;
    return c.perm != Perm::Danger ? std::string() : c.help.empty() ? c.name : c.help;
  }

  std::vector<const Command*> list() const {
    std::vector<const Command*> out;
    out.reserve(cmds_.size());
    for (const auto& kv : cmds_) {
      out.push_back(&kv.second);
    }
    return out;
  }

  Result execute(std::string_view line, Perm maxPerm = Perm::Edit) const {
    const Parsed p = parse(line);
    if (!p.error.empty()) {
      Result r = fail("parse", p.error);
      r.command = p.name;
      return r;
    }
    if (p.name.empty()) {
      return okText("");   // comentario
    }

    const Command* cmd = find(p.name);
    if (!cmd) {
      Result r = fail("unknown", "comando desconhecido: " + p.name);
      r.command = p.name;
      return r;
    }

    if (static_cast<std::uint8_t>(cmd->perm) > static_cast<std::uint8_t>(maxPerm)) {
      Result r = fail("denied", "permissao negada: " + cmd->name);
      r.command = cmd->name;
      return r;
    }

    if (maxPerm < Perm::Danger) {
      if (const std::string why = confirmReason(*cmd, p); !why.empty()) {
        Result r = fail("denied", "precisa de confirmacao: " + cmd->name + " (" + why + ")");
        r.command = cmd->name;
        return r;
      }
    }

    // nome=valor que o comando nao declara: quase sempre erro de digitacao; ignorar faria a IA achar que o valor valeu.
    for (const auto& kv : p.named) {
      bool declared = false;
      for (const Arg& a : cmd->args) declared = declared || detail::toLowerAscii(a.name) == kv.first;
      if (!declared) {
        Result r = fail("bad_arg", "argumento desconhecido: " + kv.first);
        r.command = cmd->name;
        return r;
      }
    }

    for (const Arg& a : cmd->args) {
      if (a.required && argValue(*cmd, p, a.name) == nullptr) {
        Result r = fail("missing_arg", "falta argumento: " + a.name);
        r.command = cmd->name;
        return r;
      }
    }

    if (!cmd->run) {
      Result r = fail("error", "erro: comando sem executor");
      r.command = cmd->name;
      return r;
    }

    try {
      Result r = cmd->run(p);
      if (r.command.empty()) r.command = cmd->name;
      if (r.code.empty()) r.code = r.ok ? "ok" : "error";
      return r;
    } catch (const std::exception& e) {
      Result r = fail("error", std::string("erro: ") + e.what());
      r.command = cmd->name;
      return r;
    } catch (...) {
      Result r = fail("error", "erro: excecao desconhecida");
      r.command = cmd->name;
      return r;
    }
  }

 private:
  std::map<std::string, Command> cmds_;
};

namespace detail {

inline std::string commandJson(const Command& c) {
  return std::string("{\"name\":\"") + jsonEscape(c.name) +
         "\",\"group\":\"" + jsonEscape(c.group) +
         "\",\"help\":\"" + jsonEscape(c.help) +
         "\",\"perm\":\"" + permName(c.perm) + "\"}";
}

}  // namespace detail

inline void addBuiltins(Registry& r, std::function<void()> clearLog) {
  r.add(Command{
      "help",
      "console",
      "lista comandos ou mostra ajuda de um comando",
      Perm::Read,
      {Arg{"comando", false, "nome do comando"}},
      [&r](const Parsed& p) -> Result {
        const Command* self = r.find("help");
        const std::string* target = self ? argValue(*self, p, "comando") : nullptr;
        if (target && !target->empty()) {
          const Command* c = r.find(*target);
          if (!c) {
            return fail("unknown", "comando desconhecido: " + detail::toLowerAscii(*target));
          }
          std::string line = c->name;
          for (const Arg& a : c->args) {
            line += a.required ? (" <" + a.name + ">") : (" [" + a.name + "]");
          }
          line += " - " + c->help + " (perm: " + detail::permName(c->perm) + ")";
          const std::string json = "[" + detail::commandJson(*c) + "]";
          return okText(std::move(line), json);
        }

        const std::vector<const Command*> all = r.list();
        std::string text;
        std::string json = "[";
        for (std::size_t idx = 0; idx < all.size(); ++idx) {
          const Command* c = all[idx];
          if (idx > 0) {
            text.push_back('\n');
            json.push_back(',');
          }
          text += c->name + " - " + c->help;
          json += detail::commandJson(*c);
        }
        json.push_back(']');
        return okText(std::move(text), std::move(json));
      },
  });

  r.add(Command{
      "echo",
      "console",
      "repete o texto informado",
      Perm::Read,
      {},
      [](const Parsed& p) -> Result {
        std::string text;
        for (std::size_t idx = 0; idx < p.pos.size(); ++idx) {
          if (idx > 0) text.push_back(' ');
          text += p.pos[idx];
        }
        const std::string data = "\"" + jsonEscape(text) + "\"";
        return okText(std::move(text), data);
      },
  });

  r.add(Command{
      "clear",
      "console",
      "limpa o log do console",
      Perm::Read,
      {},
      [clearLog = std::move(clearLog)](const Parsed&) -> Result {
        if (clearLog) clearLog();
        return okText("");
      },
  });
}

}  // namespace editor::console_cmd
