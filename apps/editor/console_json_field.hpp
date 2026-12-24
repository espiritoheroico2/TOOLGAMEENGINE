// Le e troca um campo dentro de um JSON pelo caminho ("mesh.color", "uvTiling.0") e confere o formato do valor.
// Usado por prop.set (objetos) e mat.set (materiais): os dois tem o JSON gravado em disco como unica tabela de campos.
#pragma once

#include "console_scene_util.hpp"
#include "tool/core/json.hpp"

#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace editor::scene_cmds::detail {

using tool::Json;

inline std::vector<std::string> split(const std::string& path) {
  std::vector<std::string> out(1);
  for (const char c : path) { if (c == '.') out.emplace_back(); else out.back() += c; }
  return out;
}

inline bool arrayIndex(const Json& j, const std::string& seg, std::size_t& i) {
  long long v = -1;
  if (!parseInt(seg, v) || v < 0 || static_cast<std::size_t>(v) >= j.items().size()) return false;
  i = static_cast<std::size_t>(v);
  return true;
}

inline const Json* find(const Json& j, const std::vector<std::string>& segs) {
  const Json* at = &j;
  for (const std::string& s : segs) {
    std::size_t i = 0;
    if (at->isArray() && arrayIndex(*at, s, i)) at = &at->items()[i];
    else if (at->has(s)) at = &(*at)[s];
    else return nullptr;
  }
  return at;
}

// Copia de `j` com o valor trocado. nullopt: o caminho passa por algo que nao existe (o ultimo nome pode ser novo).
inline std::optional<Json> withValue(const Json& j, const std::vector<std::string>& segs, std::size_t k, const Json& value) {
  if (k == segs.size()) return value;
  Json out = j;
  if (std::size_t i = 0; j.isArray() && arrayIndex(j, segs[k], i)) {
    auto sub = withValue(j.items()[i], segs, k + 1, value);
    if (!sub) return std::nullopt;
    out.at(i) = std::move(*sub);
    return out;
  }
  if (!j.isObject() || (!j.has(segs[k]) && k + 1 != segs.size())) return std::nullopt;
  auto sub = withValue(j[segs[k]], segs, k + 1, value);
  if (!sub) return std::nullopt;
  out.set(segs[k], std::move(*sub));
  return out;
}

inline const char* typeName(const Json& j) {
  return j.isNumber() ? "numero" : j.isBool() ? "true ou false" : j.isString() ? "texto" : j.isArray() ? "lista" : j.isObject() ? "objeto" : "nulo";
}

// Mesmo formato do valor atual: sem isto, uma cor com 2 numeros ou um texto no lugar de um numero viraria valor padrao calado.
inline std::string shapeError(const Json& want, const Json& now) {
  if (std::string_view(typeName(want)) != typeName(now)) return std::string("valor: esperado ") + typeName(now);
  if (want.isNumber() && !std::isfinite(static_cast<float>(want.asNumber()))) return "valor: numero grande demais";
  if (want.isArray() && !now.items().empty()) {
    if (!now.items()[0].isObject() && want.items().size() != now.items().size()) return "valor: esperada lista com " + std::to_string(now.items().size()) + " itens";
    for (const Json& it : want.items()) {
      if (std::string_view(typeName(it)) != typeName(now.items()[0])) return std::string("valor: a lista so aceita ") + typeName(now.items()[0]);
      if (it.isNumber() && !std::isfinite(static_cast<float>(it.asNumber()))) return "valor: numero grande demais";
    }
  }
  return {};
}

inline bool sameValue(const Json& a, const Json& b) {
  if (a.isNumber() && b.isNumber()) return static_cast<float>(a.asNumber()) == static_cast<float>(b.asNumber());
  if (a.isArray() && b.isArray() && a.items().size() == b.items().size()) {
    for (std::size_t i = 0; i < a.items().size(); ++i) if (!sameValue(a.items()[i], b.items()[i])) return false;
    return true;
  }
  if (a.isObject() && b.isObject()) {   // campos que o editor completa sozinho nao contam
    for (const auto& [k, v] : a.members()) if (!b.has(k) || !sameValue(v, b[k])) return false;
    return true;
  }
  return a.dump() == b.dump();
}

// O valor digitado: texto quando o campo e texto; senao JSON (numero, true/false, lista); o que nao for JSON e texto.
inline Json readValue(const std::string& raw, const Json* now) {
  if (now && now->isString()) return Json(raw);
  auto j = Json::parse(raw);
  return j ? std::move(*j) : Json(raw);
}

}  // namespace editor::scene_cmds::detail
