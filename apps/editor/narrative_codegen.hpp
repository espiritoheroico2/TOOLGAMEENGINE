#pragma once

// ============================================================================
// Narrative Code (apps/editor/narrative_codegen.hpp)
// Transpilador inteligente e auditavel: converte blocos do Narrative Controller
// (.narrative.json) em codigo C++20 nativo (.tool.cpp) pronto para o ScriptHost.
//
// HIERARQUIA INATA DE FUNCIONAMENTO (6 Fases Deterministicas):
//   FASE 1 — DECLARACOES & ESTADO (struct NarrativeState: variaveis, timers, travas)
//   FASE 2 — CRIACAO & INICIALIZACAO (ToolScript_Start: start, create, spawn)
//   FASE 3 — ENTRADAS & GATILHOS (ToolScript_Update topo: input, onvar, timer)
//   FASE 4 — LOOPS & ATUALIZACAO (ToolScript_Update corpo: update, loop, delay, move, ui, camera, particle, material)
//   FASE 5 — EVENTOS & CALLBACKS (ToolScript_OnEvent: trigger, collision, damage, dialogue, quest, emit, save/load)
//   FASE 6 — LIMPEZA & ENCERRAMENTO (ToolScript_Cleanup: cleanup, destroy)
//
// [AI-PARAM] Sem dependencias de SDL/SpriteUI: 100% testavel em unit tests e selftest.
// ============================================================================

#include "tool/core/json.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace editor::narrative_code {

struct LineRange {
  int startLine = 0;
  int endLine = 0;
};

struct TranspileResult {
  bool ok = false;
  std::string cppSource;
  std::unordered_map<std::string, LineRange> nodeLines; // rastreabilidade bidirecional no <-> linha C++
  std::vector<std::string> warnings;
  std::vector<std::string> errors;
  int nodeCount = 0;
  int linkCount = 0;
  int phasesPopulated = 0;
};

// Sanitiza qualquer texto para um identificador C++ valido e legivel.
inline std::string sanitizeIdent(const std::string& raw, const std::string& fallback = "v") {
  std::string out;
  out.reserve(raw.size() + 2);
  for (char c : raw) {
    if (std::isalnum(static_cast<unsigned char>(c)) || c == '_') out.push_back(c);
    else out.push_back('_');
  }
  if (out.empty()) out = fallback;
  if (std::isdigit(static_cast<unsigned char>(out[0]))) out.insert(out.begin(), '_');
  return out;
}

inline std::string escapeCppString(const std::string& s) {
  std::string out;
  out.reserve(s.size() + 4);
  for (char c : s) {
    if (c == '\\') out += "\\\\";
    else if (c == '"') out += "\\\"";
    else if (c == '\n') out += "\\n";
    else if (c == '\r') continue;
    else out.push_back(c);
  }
  return out;
}

inline std::string fmtFloat(double v) {
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(3) << v << "f";
  return oss.str();
}

// Prioridade inata de execucao (menor = executa primeiro dentro da sua fase).
inline int nodePriority(const std::string& type) {
  if (type == "start") return 10;
  if (type == "create" || type == "spawn") return 15;
  if (type == "input") return 20;
  if (type == "onvar" || type == "timer") return 25;
  if (type == "update") return 30;
  if (type == "loop" || type == "delay") return 35;
  if (type == "trigger" || type == "collision") return 40;
  if (type == "branch" || type == "compare" || type == "and" || type == "or" || type == "not") return 45;
  if (type == "set" || type == "add" || type == "damage") return 50;
  if (type == "move" || type == "material" || type == "particle" || type == "audio" || type == "camera" || type == "ui") return 55;
  if (type == "dialogue" || type == "quest" || type == "emit" || type == "action") return 60;
  if (type == "savepoint" || type == "loadpoint") return 65;
  if (type == "destroy" || type == "cleanup") return 90;
  return 70;
}

// Transpila um grafo JSON do Narrative Controller em codigo C++20 nativo estruturado em 6 fases.
inline TranspileResult transpile(const tool::Json& graph, const std::string& graphName = "NarrativeGraph") {
  TranspileResult res;
  if (!graph.isObject()) {
    res.errors.push_back("Grafo narrativo invalido (esperado objeto JSON).");
    return res;
  }

  // 1. Coleta variaveis declaradas (com inferencia automatica caso algum no referencie uma nova).
  std::map<std::string, double> vars;
  if (graph["variables"].isObject()) {
    for (const auto& [k, v] : graph["variables"].members()) {
      double init = 0.0;
      if (v.isObject() && v["value"].isNumber()) init = v["value"].asNumber();
      else if (v.isNumber()) init = v.asNumber();
      vars[k] = init;
    }
  }

  // 2. Indexa todos os nos e arestas de saida (respeitando portas "out", "then", "else").
  std::map<std::string, const tool::Json*> nodesById;
  std::vector<const tool::Json*> allNodes;
  if (graph["nodes"].isArray()) {
    for (const auto& n : graph["nodes"].items()) {
      if (!n.isObject()) continue;
      const std::string id = n["id"].asString();
      if (id.empty()) continue;
      nodesById[id] = &n;
      allNodes.push_back(&n);
      // Inferencia automatica de variaveis usadas por nos set/add/onvar/compare.
      const std::string vn = n["var"].asString();
      if (!vn.empty() && vars.find(vn) == vars.end()) vars[vn] = 0.0;
    }
  }
  res.nodeCount = static_cast<int>(allNodes.size());

  struct Edge { std::string to; std::string port; };
  std::unordered_map<std::string, std::vector<Edge>> adj;
  if (graph["links"].isArray()) {
    for (const auto& l : graph["links"].items()) {
      if (!l.isObject()) continue;
      const std::string from = l["from"].asString();
      const std::string to = l["to"].asString();
      const std::string port = l["port"].asString().empty() ? "out" : l["port"].asString();
      if (!from.empty() && !to.empty() && nodesById.count(from) && nodesById.count(to)) {
        adj[from].push_back({to, port});
        ++res.linkCount;
      }
    }
  }

  // Helper para traduzir nos de condicao (compare/and/or/not) em expressao C++ segura.
  std::function<std::string(const std::string&, int)> evalCond = [&](const std::string& cid, int depth) -> std::string {
    if (depth > 16 || !nodesById.count(cid)) return "true";
    const tool::Json& cn = *nodesById[cid];
    const std::string ct = cn["type"].asString();
    if (ct == "compare") {
      const std::string v = sanitizeIdent(cn["var"].asString(), "hp");
      std::string op = cn["op"].asString();
      if (op != "==" && op != "!=" && op != "<" && op != "<=" && op != ">" && op != ">=") op = ">=";
      return "(gState.v_" + v + " " + op + " " + fmtFloat(cn["value"].asNumber()) + ")";
    }
    if (ct == "not") {
      return "(!" + evalCond(cn["input"].asString(), depth + 1) + ")";
    }
    if (ct == "and" || ct == "or") {
      const std::string join = (ct == "and") ? " && " : " || ";
      std::string acc;
      if (cn["inputs"].isArray()) {
        for (const auto& it : cn["inputs"].items()) {
          if (!acc.empty()) acc += join;
          acc += evalCond(it.asString(), depth + 1);
        }
      }
      return acc.empty() ? "true" : ("(" + acc + ")");
    }
    return "true";
  };

  // Classifica nos raiz por fase inata.
  std::vector<const tool::Json*> initRoots, inputRoots, updateRoots, eventRoots, cleanupRoots;
  for (const tool::Json* n : allNodes) {
    const std::string t = (*n)["type"].asString();
    if (t == "start" || t == "create") initRoots.push_back(n);
    else if (t == "input" || t == "onvar" || t == "timer") inputRoots.push_back(n);
    else if (t == "update") updateRoots.push_back(n);
    else if (t == "trigger" || t == "collision") eventRoots.push_back(n);
    else if (t == "cleanup") cleanupRoots.push_back(n);
  }
  auto sortByPrio = [](std::vector<const tool::Json*>& vec) {
    std::sort(vec.begin(), vec.end(), [](const tool::Json* a, const tool::Json* b) {
      const int pa = nodePriority((*a)["type"].asString());
      const int pb = nodePriority((*b)["type"].asString());
      if (pa != pb) return pa < pb;
      return (*a)["id"].asString() < (*b)["id"].asString();
    });
  };
  sortByPrio(initRoots);
  sortByPrio(inputRoots);
  sortByPrio(updateRoots);
  sortByPrio(eventRoots);
  sortByPrio(cleanupRoots);

  // Buffer de linhas com rastreamento de linha atual.
  std::vector<std::string> lines;
  auto emit = [&](const std::string& line) { lines.push_back(line); };

  // Emissor recursivo de cadeia de blocos com protecao anti-ciclo.
  std::function<void(const std::string&, const std::string&, std::set<std::string>&)> emitChain =
      [&](const std::string& id, const std::string& indent, std::set<std::string>& visited) {
    if (!nodesById.count(id)) return;
    if (visited.count(id)) {
      emit(indent + "// [ciclo evitado no bloco: " + id + "]");
      return;
    }
    visited.insert(id);
    const tool::Json& n = *nodesById[id];
    const std::string t = n["type"].asString();
    const int startLine = static_cast<int>(lines.size()) + 1;

    emit(indent + "// [node: " + id + " | type: " + t + "]");
    if (t == "set") {
      const std::string v = sanitizeIdent(n["var"].asString(), "hp");
      emit(indent + "gState.v_" + v + " = " + fmtFloat(n["value"].asNumber()) + ";");
    } else if (t == "add") {
      const std::string v = sanitizeIdent(n["var"].asString(), "hp");
      emit(indent + "gState.v_" + v + " += " + fmtFloat(n["value"].asNumber()) + ";");
    } else if (t == "emit") {
      emit(indent + "if (ctx && ctx->sendEvent) ctx->sendEvent(ctx->host, \"" + escapeCppString(n["event"].asString()) + "\");");
    } else if (t == "action") {
      emit(indent + "if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, \"[Narrative Action] " +
           escapeCppString(n["name"].asString()) + ": " + escapeCppString(n["arg"].asString()) + "\");");
    } else if (t == "create" || t == "spawn") {
      emit(indent + "if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, \"[Spawn] " +
           escapeCppString(n["object"].asString()) + "\");");
    } else if (t == "destroy") {
      emit(indent + "if (ctx && ctx->destroyObject) ctx->destroyObject(ctx->host, \"" +
           escapeCppString(n["object"].asString()) + "\");");
    } else if (t == "move") {
      emit(indent + "if (ctx && ctx->setPosition) ctx->setPosition(ctx->host, " +
           fmtFloat(n["dx"].asNumber()) + ", " + fmtFloat(n["dy"].asNumber()) + ", " + fmtFloat(n["dz"].asNumber()) + ");");
    } else if (t == "audio") {
      emit(indent + "if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, \"[Audio] " + escapeCppString(n["clip"].asString()) + "\");");
    } else if (t == "material") {
      emit(indent + "if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, \"[Material] " +
           escapeCppString(n["object"].asString()) + " -> " + escapeCppString(n["material"].asString()) + "\");");
    } else if (t == "particle") {
      emit(indent + "if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, \"[Particle] " + escapeCppString(n["preset"].asString()) + "\");");
    } else if (t == "ui") {
      emit(indent + "if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, \"[UI] " +
           escapeCppString(n["element"].asString()) + " = " + escapeCppString(n["text"].asString()) + "\");");
    } else if (t == "camera") {
      emit(indent + "if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, \"[Camera] switch -> " + escapeCppString(n["target"].asString()) + "\");");
    } else if (t == "damage") {
      const double dmg = n["amount"].asNumber() != 0.0 ? n["amount"].asNumber() : 10.0;
      const std::string v = sanitizeIdent(n["var"].asString().empty() ? "hp" : n["var"].asString(), "hp");
      emit(indent + "gState.v_" + v + " -= " + fmtFloat(dmg) + ";");
    } else if (t == "dialogue") {
      emit(indent + "if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, \"[" +
           escapeCppString(n["speaker"].asString()) + "] " + escapeCppString(n["text"].asString()) + "\");");
    } else if (t == "quest") {
      emit(indent + "if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, \"[Quest] " +
           escapeCppString(n["quest"].asString()) + " -> " + escapeCppString(n["state"].asString()) + "\");");
    } else if (t == "savepoint") {
      emit(indent + "gState.lastSaveSlot = " + std::to_string(static_cast<int>(n["slot"].asNumber())) + ";");
    } else if (t == "loadpoint") {
      emit(indent + "if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, \"[LoadPoint] slot " +
           std::to_string(static_cast<int>(n["slot"].asNumber())) + "\");");
    } else if (t == "loop") {
      const int count = std::clamp(static_cast<int>(n["count"].asNumber() > 0 ? n["count"].asNumber() : 3), 1, 10000);
      const std::string iterVar = "i_" + sanitizeIdent(id, "loop");
      emit(indent + "for (int " + iterVar + " = 0; " + iterVar + " < " + std::to_string(count) + "; ++" + iterVar + ") {");
      for (const Edge& e : adj[id]) {
        std::set<std::string> subVis = visited;
        emitChain(e.to, indent + "  ", subVis);
      }
      emit(indent + "}");
      res.nodeLines[id] = {startLine, static_cast<int>(lines.size())};
      return;
    } else if (t == "delay") {
      const double secs = std::max(0.0, n["seconds"].asNumber());
      const std::string tVar = "t_" + sanitizeIdent(id, "delay");
      emit(indent + "gState." + tVar + " += dt;");
      emit(indent + "if (gState." + tVar + " >= " + fmtFloat(secs) + ") {");
      emit(indent + "  gState." + tVar + " = 0.0f;");
      for (const Edge& e : adj[id]) {
        std::set<std::string> subVis = visited;
        emitChain(e.to, indent + "  ", subVis);
      }
      emit(indent + "}");
      res.nodeLines[id] = {startLine, static_cast<int>(lines.size())};
      return;
    } else if (t == "branch") {
      const std::string expr = evalCond(n["cond"].asString(), 0);
      emit(indent + "if (" + expr + ") {");
      for (const Edge& e : adj[id]) {
        if (e.port == "then" || e.port == "out") {
          std::set<std::string> subVis = visited;
          emitChain(e.to, indent + "  ", subVis);
        }
      }
      bool hasElse = false;
      for (const Edge& e : adj[id]) if (e.port == "else") { hasElse = true; break; }
      if (hasElse) {
        emit(indent + "} else {");
        for (const Edge& e : adj[id]) {
          if (e.port == "else") {
            std::set<std::string> subVis = visited;
            emitChain(e.to, indent + "  ", subVis);
          }
        }
      }
      emit(indent + "}");
      res.nodeLines[id] = {startLine, static_cast<int>(lines.size())};
      return;
    }

    // Segue as conexoes de saida padrao ("out").
    for (const Edge& e : adj[id]) {
      emitChain(e.to, indent, visited);
    }
    res.nodeLines[id] = {startLine, static_cast<int>(lines.size())};
  };

  // ==========================================================================
  // FASE 1 — DECLARACOES & ESTADO
  // ==========================================================================
  emit("// ============================================================================");
  emit("// Gerado automaticamente pelo Narrative Code — Grafo: " + graphName);
  emit("// Hierarquia inata: 1.State -> 2.Start -> 3.Input/Triggers -> 4.Update -> 5.Events -> 6.Cleanup");
  emit("// ============================================================================");
  emit("#include <tool/core/native_script_api.hpp>");
  emit("#include <cstring>");
  emit("");
  emit("// === FASE 1: DECLARACOES E ESTADO ===");
  emit("struct NarrativeState {");
  for (const auto& [name, val] : vars) {
    emit("  float v_" + sanitizeIdent(name, "var") + " = " + fmtFloat(val) + ";");
  }
  for (const tool::Json* n : allNodes) {
    const std::string t = (*n)["type"].asString();
    const std::string sid = sanitizeIdent((*n)["id"].asString(), "n");
    if (t == "delay" || t == "timer") emit("  float t_" + sid + " = 0.0f;");
    if (t == "onvar" || t == "trigger") emit("  bool latch_" + sid + " = false;");
  }
  emit("  int lastSaveSlot = 0;");
  emit("};");
  emit("static NarrativeState gState;");
  emit("");
  res.phasesPopulated += 1;

  // ==========================================================================
  // FASE 2 — CRIACAO & INICIALIZACAO (ToolScript_Start)
  // ==========================================================================
  emit("// === FASE 2: CRIACAO E INICIALIZACAO ===");
  emit("extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {");
  emit("  gState = NarrativeState{};");
  emit("  const float dt = 0.0f; (void)dt;");
  if (!initRoots.empty()) ++res.phasesPopulated;
  for (const tool::Json* r : initRoots) {
    std::set<std::string> vis;
    emitChain((*r)["id"].asString(), "  ", vis);
  }
  emit("}");
  emit("");

  // ==========================================================================
  // FASE 3 & 4 — ENTRADAS/GATILHOS & LOOPS/UPDATE (ToolScript_Update)
  // ==========================================================================
  emit("// === FASE 3 (ENTRADAS/GATILHOS) & FASE 4 (LOOPS/UPDATE) ===");
  emit("extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {");
  emit("  (void)ctx; (void)dt;");
  if (!inputRoots.empty()) ++res.phasesPopulated;
  for (const tool::Json* r : inputRoots) {
    const std::string id = (*r)["id"].asString();
    const std::string t = (*r)["type"].asString();
    const std::string sid = sanitizeIdent(id, "n");
    if (t == "input") {
      const std::string key = escapeCppString((*r)["key"].asString().empty() ? "E" : (*r)["key"].asString());
      emit("  // [Fase 3 | Input: " + key + "]");
      emit("  if (ctx && ctx->keyPressed && ctx->keyPressed(ctx->host, \"" + key + "\")) {");
      for (const Edge& e : adj[id]) { std::set<std::string> vis{id}; emitChain(e.to, "    ", vis); }
      emit("  }");
    } else if (t == "timer") {
      const double sec = std::max(0.05, (*r)["seconds"].asNumber() > 0 ? (*r)["seconds"].asNumber() : 1.0);
      emit("  // [Fase 3 | Timer: " + fmtFloat(sec) + "]");
      emit("  gState.t_" + sid + " += dt;");
      emit("  if (gState.t_" + sid + " >= " + fmtFloat(sec) + ") {");
      emit("    gState.t_" + sid + " = 0.0f;");
      for (const Edge& e : adj[id]) { std::set<std::string> vis{id}; emitChain(e.to, "    ", vis); }
      emit("  }");
    } else if (t == "onvar") {
      const std::string vn = sanitizeIdent((*r)["var"].asString(), "hp");
      std::string op = (*r)["op"].asString();
      if (op != "==" && op != "!=" && op != "<" && op != "<=" && op != ">" && op != ">=") op = "<=";
      emit("  // [Fase 3 | OnVar: " + vn + " " + op + "]");
      emit("  if (!gState.latch_" + sid + " && gState.v_" + vn + " " + op + " " + fmtFloat((*r)["value"].asNumber()) + ") {");
      emit("    gState.latch_" + sid + " = true;");
      for (const Edge& e : adj[id]) { std::set<std::string> vis{id}; emitChain(e.to, "    ", vis); }
      emit("  }");
    }
  }
  if (!updateRoots.empty()) ++res.phasesPopulated;
  for (const tool::Json* r : updateRoots) {
    const std::string id = (*r)["id"].asString();
    emit("  // [Fase 4 | Update: " + id + "]");
    for (const Edge& e : adj[id]) { std::set<std::string> vis{id}; emitChain(e.to, "  ", vis); }
  }
  emit("}");
  emit("");

  // ==========================================================================
  // FASE 5 — EVENTOS & CALLBACKS (ToolScript_OnEvent)
  // ==========================================================================
  emit("// === FASE 5: EVENTOS E CALLBACKS ===");
  emit("extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* ev) {");
  emit("  if (!ev) return; const float dt = 0.0f; (void)dt;");
  if (!eventRoots.empty()) ++res.phasesPopulated;
  for (const tool::Json* r : eventRoots) {
    const std::string id = (*r)["id"].asString();
    const std::string evName = escapeCppString((*r)["event"].asString().empty() ? (*r)["target"].asString() : (*r)["event"].asString());
    if (evName.empty()) continue;
    emit("  if (std::strcmp(ev, \"" + evName + "\") == 0) {");
    for (const Edge& e : adj[id]) { std::set<std::string> vis{id}; emitChain(e.to, "    ", vis); }
    emit("  }");
  }
  emit("}");
  emit("");

  // ==========================================================================
  // FASE 6 — LIMPEZA & ENCERRAMENTO (ToolScript_Cleanup)
  // ==========================================================================
  emit("// === FASE 6: LIMPEZA E ENCERRAMENTO ===");
  emit("extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Cleanup(ToolScriptCtx* ctx) {");
  emit("  (void)ctx; const float dt = 0.0f; (void)dt;");
  if (!cleanupRoots.empty()) ++res.phasesPopulated;
  for (const tool::Json* r : cleanupRoots) {
    std::set<std::string> vis;
    emitChain((*r)["id"].asString(), "  ", vis);
  }
  emit("}");

  std::ostringstream joined;
  for (const std::string& l : lines) joined << l << "\n";
  res.cppSource = joined.str();
  res.ok = res.errors.empty();
  return res;
}

// Salva o codigo C++ gerado ao lado do grafo (ou em Scripts/Narrative/<nome>.tool.cpp).
inline bool writeGeneratedCpp(const std::filesystem::path& cppPath, const TranspileResult& res) {
  if (!res.ok) return false;
  std::error_code ec;
  std::filesystem::create_directories(cppPath.parent_path(), ec);
  std::ofstream f(cppPath, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  f << res.cppSource;
  return static_cast<bool>(f);
}

}  // namespace editor::narrative_code
