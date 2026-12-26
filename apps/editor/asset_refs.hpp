// Quem aponta para um arquivo do projeto: troca o caminho antigo pelo novo em qualquer texto JSON, e o nome do material
// nos objetos. Regras puras (sem Editor); quem percorre a cena aberta e o disco e asset_refs.cpp.
#pragma once
#include "tool/core/json.hpp"

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <string>
#include <string_view>

namespace editor {
struct Editor;

namespace asset_refs {

// "Assets/a.png" vira o nome novo; se o renomeado e uma pasta, "Assets/pasta/x" acompanha. True se mudou.
inline bool renamePath(std::string& s, const std::string& from, const std::string& to) {
  if (from.empty() || s.compare(0, from.size(), from) != 0) return false;
  if (s.size() > from.size() && s[from.size()] != '/') return false;
  s.replace(0, from.size(), to);
  return true;
}

// O mesmo em texto JSON: so mexe em valor entre aspas que e o caminho inteiro (ou comeca pela pasta). Nao depende de
// lista de campos: componente novo entra sozinho. O resto do arquivo fica byte a byte igual.
inline bool renameInText(std::string& text, const std::string& from, const std::string& to) {
  if (from.empty()) return false;
  auto quoted = [](const std::string& s) { std::string q = tool::Json(s).dump(); q.pop_back(); return q; };   // sem a aspa final
  const std::string a = quoted(from), b = quoted(to);
  bool changed = false;
  for (std::size_t pos = 0; (pos = text.find(a, pos)) != std::string::npos;) {
    const std::size_t end = pos + a.size();
    if (end < text.size() && (text[end] == '"' || text[end] == '/')) { text.replace(pos, a.size(), b); pos += b.size(); changed = true; }
    else pos = end;
  }
  return changed;
}

// Material e guardado pelo nome, so em mesh.material e meshSlots.materials: um objeto de mesmo nome nao pode mudar.
inline bool renameMaterial(tool::Json& j, const std::string& from, const std::string& to) {
  bool changed = false;
  if (j.isArray()) {
    for (std::size_t i = 0; i < j.items().size(); ++i) changed = renameMaterial(j.at(i), from, to) || changed;
    return changed;
  }
  if (!j.isObject()) return false;
  if (tool::Json* mesh = j.find("mesh"))
    if ((*mesh)["material"].isString() && (*mesh)["material"].asString() == from) { mesh->set("material", to); changed = true; }
  if (tool::Json* slots = j.find("meshSlots"))
    if (tool::Json* names = slots->find("materials"))
      for (std::size_t i = 0; i < names->items().size(); ++i)
        if (names->at(i).isString() && names->at(i).asString() == from) { names->at(i) = tool::Json(to); changed = true; }
  if (tool::Json* list = j.find("entities")) changed = renameMaterial(*list, from, to) || changed;
  return changed;
}

// Nome do material se o caminho e de um ("Materials/Ouro.json" -> "Ouro"); vazio se nao e.
inline std::string materialOf(const std::string& rel) {
  auto endsWith = [&](std::string_view suf) {
    return rel.size() >= suf.size() && rel.compare(rel.size() - suf.size(), suf.size(), suf) == 0;
  };
  if (endsWith(".shadernodes.json") || endsWith(".shadergraph.json")) return {};
  const std::filesystem::path p(reinterpret_cast<const char8_t*>(rel.c_str()));
  if (rel.rfind("Materials/", 0) != 0 || p.extension() != ".json") return {};
  const std::u8string s = p.stem().u8string();
  return std::string(s.begin(), s.end());
}

// Nome da copia: "Hero.tool.cpp" -> "Hero_copy.tool.cpp". A extensao dupla e o que faz o arquivo ser script, cena etc.
inline std::string copyName(const std::string& file, int n, bool folder) {
  static constexpr std::string_view kDouble[] = {
      ".tool.cpp", ".tool.js", ".scene.json", ".narr.json", ".narrative.json",
      ".sprite.json", ".anim.json", ".rig.json", ".canvas.json",
      ".shadernodes.json", ".shadergraph.json"};
  std::size_t cut = folder ? file.size() : file.rfind('.');
  if (cut == std::string::npos || cut == 0) cut = file.size();
  if (!folder)
    for (const std::string_view e : kDouble)
      if (file.size() > e.size() && file.compare(file.size() - e.size(), e.size(), e) == 0) cut = file.size() - e.size();
  return file.substr(0, cut) + (n <= 1 ? "_copy" : "_copy" + std::to_string(n)) + file.substr(cut);
}

// Aplica a troca na cena aberta, no historico de desfazer e nos arquivos do projeto. Devolve quantos arquivos nao gravou.
int renameEverywhere(Editor& ed, const std::string& from, const std::string& to);

// Copia o arquivo ou a pasta ao lado do original, com os recortes da imagem. "" e `outRel` se deu certo, senao o erro.
std::string duplicate(Editor& ed, const std::string& rel, std::string& outRel);

}  // namespace asset_refs
}  // namespace editor
