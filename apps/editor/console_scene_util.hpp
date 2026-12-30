// Ajudantes dos comandos do Console que mexem na cena: ler argumentos, achar o objeto e registrar o desfazer.
#pragma once

#include "console_cmd.hpp"
#include "editor_state.hpp"

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <string_view>

namespace editor::scene_cmds {

using console_cmd::Arg;
using console_cmd::Command;
using console_cmd::Parsed;
using console_cmd::Perm;
using console_cmd::Result;
using console_cmd::fail;
using console_cmd::jsonEscape;
using console_cmd::okText;

namespace detail {

inline std::string trim(std::string_view s) {
  std::size_t a = 0;
  while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  std::size_t b = s.size();
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return std::string(s.substr(a, b - a));
}

inline std::string lower(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  return out;
}

inline bool parseInt(std::string_view s, long long& out) {
  const std::string t = trim(s);
  if (t.empty()) return false;
  char* end = nullptr;
  const long long v = std::strtoll(t.c_str(), &end, 10);
  if (end == t.c_str() || *end != '\0') return false;
  out = v;
  return true;
}

using console_cmd::parseNum;

// Um Transform com infinito ou NaN se perde ao salvar a cena: o comando recusa em vez de gravar.
inline bool finite3(const float v[3]) { return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]); }

inline bool parseBool01(std::string_view s, bool& out) {
  const std::string t = lower(trim(s));
  if (t == "1" || t == "true" || t == "on") { out = true; return true; }
  if (t == "0" || t == "false" || t == "off") { out = false; return true; }
  return false;
}

using console_cmd::jb;
using console_cmd::jn;
using console_cmd::q;

inline std::string v3Json(const float v[3]) {
  return "[" + jn(v[0]) + "," + jn(v[1]) + "," + jn(v[2]) + "]";
}

inline const std::string* arg(const Parsed& p, std::initializer_list<const char*> order, const char* target) {
  std::size_t posIdx = 0;
  for (const char* name : order) {
    const auto it = p.named.find(name);
    const std::string* val = nullptr;
    if (it != p.named.end()) val = &it->second;
    else if (posIdx < p.pos.size()) val = &p.pos[posIdx++];
    if (std::string_view(name) == target) return val;
  }
  return nullptr;
}

// Resolve objeto por nome exato ou por indice ("12" ou "#12"); nome tem prioridade se existir.
inline bool resolveTarget(Editor& ed, std::string_view raw, tool::Entity& out, std::string& err) {
  const std::string key = trim(raw);
  if (key.empty()) { err = "alvo vazio"; return false; }
  auto& w = ed.scene.world();
  bool found = false;
  w.eachRead<Name>([&](tool::Entity e, const Name& nm) {
    if (!found && key == nm.text) { out = e; found = true; }
  });
  if (found) return true;

  std::string_view num = key;
  if (!num.empty() && num[0] == '#') num.remove_prefix(1);
  long long idx = -1;
  if (parseInt(num, idx) && idx >= 0 && idx <= 0xFFFFFFFFll) {
    const auto u = static_cast<std::uint32_t>(idx);
    if (w.aliveIndex(u)) {
      const tool::Entity cand{u, w.generationAt(u)};
      if (w.alive(cand)) { out = cand; return true; }
    }
  }
  err = "objeto nao encontrado: " + key;
  return false;
}

inline std::string entityName(const tool::World& w, tool::Entity e) {
  if (!w.alive(e)) return {};
  const Name* nm = w.get<Name>(e);
  return nm ? std::string(nm->text) : std::string();
}

// Garante estado base no UndoStack caso a sessao ainda nao tenha chamado undoReset (ex.: testes headless).
inline void beginSceneEdit(Editor& ed) {
  if (!ed.playing && ed.undoStack.current().data.empty()) ed.undoReset();
}

// Registra a edicao no mesmo caminho de Ctrl+Z e pede redesenho das vistas.
inline void commitSceneEdit(Editor& ed) {
  if (!ed.playing) ed.undoStack.commit(ed.captureState());
  ed.requestViews();
}

inline bool sceneDirty(Editor& ed) {
  if (ed.settingsDirty) return true;
  if (ed.playing) return ed.undoStack.canUndo();   // no Play nao captura: captureState mexe no mundo vivo (flushPool)
  if (ed.undoStack.current().data.empty()) return false;
  return ed.undoStack.canUndo() || ed.undoStack.current().data != ed.captureState().data;
}

}  // namespace detail

}  // namespace editor::scene_cmds
