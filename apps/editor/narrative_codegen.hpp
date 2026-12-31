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

#include "scene_request_text.hpp"
#include "tool/core/json.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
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

inline std::string sanitizeCommentText(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    if (c == '\r' || c == '\n') out.push_back(' ');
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

namespace detail {

struct Edge {
  std::string to;
  std::string port;
};

struct GraphIndex {
  std::map<std::string, double> vars;
  std::map<std::string, const tool::Json*> nodesById;
  std::vector<const tool::Json*> allNodes;
  std::unordered_map<std::string, std::vector<Edge>> adj;
};

// Indexa variaveis, nos e arestas do grafo JSON.
inline GraphIndex indexNarrativeGraph(const tool::Json& graph, TranspileResult& res) {
  GraphIndex idx;
  if (graph["variables"].isObject()) {
    for (const auto& [k, v] : graph["variables"].members()) {
      double init = 0.0;
      if (v.isObject() && v["value"].isNumber()) init = v["value"].asNumber();
      else if (v.isNumber()) init = v.asNumber();
      idx.vars[k] = init;
    }
  }
  if (graph["nodes"].isArray()) {
    for (const auto& n : graph["nodes"].items()) {
      if (!n.isObject()) continue;
      const std::string id = n["id"].asString();
      if (id.empty()) continue;
      idx.nodesById[id] = &n;
      idx.allNodes.push_back(&n);
      const std::string vn = n["var"].asString();
      if (!vn.empty() && idx.vars.find(vn) == idx.vars.end()) idx.vars[vn] = 0.0;
      if (n["type"].asString() == "action" && n["name"].asString() == "getParam") {
        // Declara na NarrativeState a variavel destino do getParam mesmo sem pre-declaracao.
        const std::string arg = n["arg"].asString();
        const size_t b1 = arg.find('|');
        const size_t b2 = (b1 != std::string::npos) ? arg.find('|', b1 + 1) : std::string::npos;
        if (b2 != std::string::npos) {
          const std::string gvn = arg.substr(b2 + 1);
          if (!gvn.empty() && idx.vars.find(gvn) == idx.vars.end()) idx.vars[gvn] = 0.0;
        }
      }
    }
  }
  res.nodeCount = static_cast<int>(idx.allNodes.size());
  if (graph["links"].isArray()) {
    for (const auto& l : graph["links"].items()) {
      if (!l.isObject()) continue;
      const std::string from = l["from"].asString();
      const std::string to = l["to"].asString();
      const std::string port = l["port"].asString().empty() ? "out" : l["port"].asString();
      if (!from.empty() && !to.empty() && idx.nodesById.count(from) && idx.nodesById.count(to)) {
        idx.adj[from].push_back({to, port});
        ++res.linkCount;
      }
    }
  }
  return idx;
}

// Traduz nos de condicao (compare/and/or/not) em expressao booleana C++.
inline std::string evalCondCpp(const GraphIndex& idx, const std::string& cid, int depth) {
  auto it = idx.nodesById.find(cid);
  if (depth > 16 || it == idx.nodesById.end()) return "true";
  const tool::Json& cn = *it->second;
  const std::string ct = cn["type"].asString();
  if (ct == "compare") {
    const std::string v = sanitizeIdent(cn["var"].asString(), "hp");
    std::string op = cn["op"].asString();
    if (op != "==" && op != "!=" && op != "<" && op != "<=" && op != ">" && op != ">=") op = ">=";
    return "(gState.v_" + v + " " + op + " " + fmtFloat(cn["value"].asNumber()) + ")";
  }
  if (ct == "not") return "(!" + evalCondCpp(idx, cn["input"].asString(), depth + 1) + ")";
  if (ct == "and" || ct == "or") {
    const std::string join = (ct == "and") ? " && " : " || ";
    std::string acc;
    if (cn["inputs"].isArray()) {
      for (const auto& item : cn["inputs"].items()) {
        if (!acc.empty()) acc += join;
        acc += evalCondCpp(idx, item.asString(), depth + 1);
      }
    }
    return acc.empty() ? "true" : ("(" + acc + ")");
  }
  return "true";
}

// Devolve expressao C++ para o alvo do no ("object"/"target") ou ctx->selfRef quando vazio.
inline std::string cppTargetOrSelf(const tool::Json& n) {
  const std::string obj = !n["object"].asString().empty() ? n["object"].asString() : n["target"].asString();
  if (obj.empty()) return "(ctx->selfRef ? ctx->selfRef : \"\")";
  return "\"" + escapeCppString(obj) + "\"";
}

inline bool parseNarrativeVec3(const std::string& s, float out[3]) {
  int n = 0;
  if (std::sscanf(s.c_str(), " %f , %f , %f %n", &out[0], &out[1], &out[2], &n) != 3) return false;
  if (n <= 0 || s[static_cast<std::size_t>(n)] != '\0') return false;
  return std::isfinite(out[0]) && std::isfinite(out[1]) && std::isfinite(out[2]);
}

// Emite setPos/setRot/setScale/move/getParam/select com validacao equivalente ao Play.
inline bool emitTransformOrParamAction(const std::string& name, const std::string& arg, const std::string& indent,
                                         std::vector<std::string>& lines, TranspileResult& res) {
  const bool isVec = (name == "setPos" || name == "setRot" || name == "setScale" || name == "move");
  if (name != "select" && !isVec && name != "getParam") return false;
  if (name == "select") {
    lines.push_back(indent + "if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, \"[Narrative Action] select (editor-only): " + escapeCppString(arg) + "\");");
    return true;
  }
  const size_t bar = arg.find('|');
  if (bar == std::string::npos) {
    res.warnings.push_back(name + ": argumento invalido '" + arg + "' (faltando '|')");
    return true;
  }
  const std::string lhs = escapeCppString(arg.substr(0, bar));
  const std::string rest = arg.substr(bar + 1);
  if (isVec) {
    float v[3] = {};
    if (!parseNarrativeVec3(rest, v)) {
      res.warnings.push_back(name + ": vetor invalido '" + rest + "' em '" + arg + "'");
      return true;
    }
    const char* fn = (name == "setPos") ? "setPosition" : (name == "setRot") ? "setRotation" : (name == "setScale") ? "setScale" : "moveBy";
    lines.push_back(indent + "if (ctx && ctx->" + fn + ") ctx->" + fn + "(ctx->host, \"" + lhs + "\", " +
                    fmtFloat(v[0]) + ", " + fmtFloat(v[1]) + ", " + fmtFloat(v[2]) + ");");
    return true;
  }
  const size_t bar2 = rest.find('|');
  if (bar2 == std::string::npos) {
    res.warnings.push_back("getParam: argumento invalido '" + arg + "' (esperado Objeto|param|var)");
    return true;
  }
  const std::string param = rest.substr(0, bar2), varName = rest.substr(bar2 + 1);
  if (param.empty() || varName.empty()) {
    res.warnings.push_back("getParam: parametro ou variavel vazio em '" + arg + "'");
    return true;
  }
  const std::string vIdent = sanitizeIdent(varName, "v");
  lines.push_back(indent + "if (ctx && ctx->getParam && ctx->getParam(ctx->host, \"" + lhs + "\", \"" +
                  escapeCppString(param) + "\", &gState.v_" + vIdent + ")) {");
  lines.push_back(indent + "  if (ctx->varSet) ctx->varSet(ctx->host, \"" + escapeCppString(varName) + "\", gState.v_" + vIdent + ");");
  lines.push_back(indent + "}");
  return true;
}

// Acoes de ligar e desligar por nome de objeto. Vazio = a acao nao e desta familia, ou falta o alvo.
inline std::string onOffCall(const std::string& name, const std::string& target) {
  static constexpr struct { const char* action; const char* fn; const char* on; } kCalls[] = {
      {"ui_show", "setCanvasVisible", "true"}, {"ui_hide", "setCanvasVisible", "false"},
      {"particles_on", "setParticlesPlaying", "true"}, {"particles_off", "setParticlesPlaying", "false"},
      {"sound_play", "setSoundPlaying", "true"}, {"sound_stop", "setSoundPlaying", "false"}};
  for (const auto& c : kCalls)
    if (name == c.action && !target.empty())
      return std::string("if (ctx && ctx->") + c.fn + ") ctx->" + c.fn + "(ctx->host, \"" + escapeCppString(target) + "\", " + c.on + ");";
  return {};
}

// Blocos "scene_load" e "scene_change": o mesmo pedido que o Play faz. Vazio = outra acao.
inline std::string sceneCall(const std::string& name, const std::string& arg) {
  if (name != "scene_load" && name != "scene_change") return {};
  const scene_flow::Request r = scene_flow::parseRequest(arg, name == "scene_change");
  const auto text = [](const std::string& s) { return s.empty() ? std::string("nullptr") : "\"" + escapeCppString(s) + "\""; };
  std::string fade;
  for (const float v : r.fade) fade += (fade.empty() ? "" : ", ") + fmtFloat(v);
  return "if (ctx && ctx->sceneRequest) { const ToolSceneRequest r = {" + std::string(r.change ? "1" : "0") + ", " + text(r.target) + ", -1, " +
         text(r.mini) + ", " + text(r.image) + ", " + text(r.music) + ", {" + fade + "}, " + fmtFloat(r.leaveTime) + ", " + fmtFloat(r.minTime) +
         "}; ctx->sceneRequest(ctx->host, &r); }";
}

// Despacha no "action" para chamadas reais da ABI v11 quando o nome corresponder.
inline void emitCustomActionNode(const tool::Json& n, const std::string& indent, std::vector<std::string>& lines, TranspileResult& res) {
  const std::string name = n["name"].asString();
  const std::string arg = n["arg"].asString();
  const size_t bar = arg.find('|');
  const std::string lhs = escapeCppString(arg.substr(0, bar));
  const std::string rhs = escapeCppString(bar == std::string::npos ? std::string() : arg.substr(bar + 1));
  if (const std::string call = onOffCall(name, arg); !call.empty()) {
    lines.push_back(indent + call);
  } else if (const std::string scene = sceneCall(name, arg); !scene.empty()) {
    lines.push_back(indent + scene);
  } else if (name == "destroy") {
    lines.push_back(indent + "if (ctx && ctx->destroyObject) ctx->destroyObject(ctx->host, \"" + escapeCppString(arg) + "\", 0.0f);");
  } else if (name == "spawn") {
    lines.push_back(indent + "if (ctx && ctx->spawnCopy) ctx->spawnCopy(ctx->host, \"" + escapeCppString(arg) + "\", nullptr, nullptr);");
  } else if (name == "send") {
    lines.push_back(indent + "if (ctx && ctx->sendEvent) ctx->sendEvent(ctx->host, \"" + (lhs.empty() ? "*" : lhs) + "\", \"" + rhs + "\");");
  } else if (name == "setActive") {
    const std::string on = (rhs == "1" || rhs == "true") ? "true" : "false";
    lines.push_back(indent + "if (ctx && ctx->setActive) ctx->setActive(ctx->host, \"" + lhs + "\", " + on + ");");
  } else if (name == "canvasShow" || name == "canvasHide") {   // PN-11: ativa/desativa Canvas em tempo real
    const std::string target = lhs.empty() ? escapeCppString(arg) : lhs;
    const std::string on = (name == "canvasShow") ? "true" : "false";
    lines.push_back(indent + "if (ctx && ctx->setActive) ctx->setActive(ctx->host, \"" + target + "\", " + on + ");");
  } else if (name == "ui_show" || name == "ui_hide") {
    const std::string on = (name == "ui_show") ? "true" : "false";
    lines.push_back(indent + "if (ctx && ctx->setCanvasVisible) ctx->setCanvasVisible(ctx->host, \"" + escapeCppString(arg) + "\", " + on + ");");
  } else if (name == "playSprite") {
    lines.push_back(indent + "if (ctx && ctx->spritePlay) ctx->spritePlay(ctx->host, \"" + lhs + "\", \"" + rhs + "\", false);");
  } else if (emitTransformOrParamAction(name, arg, indent, lines, res)) {
  } else {
    lines.push_back(indent + "if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, \"[Narrative Action] " +
                    escapeCppString(name) + ": " + escapeCppString(arg) + "\");");
  }
}

// Emite o corpo C++ de um no folha/sequencial (sem filhos de controle).
// Blocos que ligam interface, particulas ou som. Vazio = outro bloco, ou falta o alvo.
inline std::string switchNodeCall(const tool::Json& n, const std::string& t) {
  if (t == "audio") return onOffCall("sound_play", n["clip"].asString());
  if (t != "ui" && t != "particle") return {};
  const std::string other = n[t == "ui" ? "element" : "preset"].asString(), own = n["target"].asString();
  return onOffCall(t == "ui" ? "ui_show" : "particles_on", own.empty() ? other : own);
}

inline void emitSimpleActionNode(const tool::Json& n, const std::string& t, const std::string& indent, std::vector<std::string>& lines, TranspileResult& res) {
  auto emit = [&](const std::string& s) { lines.push_back(indent + s); };
  if (t == "set" || t == "add" || t == "damage") {
    const std::string rawVar = (t == "damage" && n["var"].asString().empty()) ? "hp" : n["var"].asString();
    const std::string v = sanitizeIdent(rawVar, "hp");
    const std::string key = escapeCppString(rawVar.empty() ? "hp" : rawVar);
    if (t == "set") emit("gState.v_" + v + " = " + fmtFloat(n["value"].asNumber()) + ";");
    else if (t == "add") emit("gState.v_" + v + " += " + fmtFloat(n["value"].asNumber()) + ";");
    else emit("gState.v_" + v + " -= " + fmtFloat(n["amount"].asNumber() != 0.0 ? n["amount"].asNumber() : 10.0) + ";");
    emit("if (ctx && ctx->varSet) ctx->varSet(ctx->host, \"" + key + "\", gState.v_" + v + ");");
  } else if (t == "emit") {
    const std::string tgt = n["target"].asString().empty() ? "*" : n["target"].asString();
    emit("if (ctx && ctx->sendEvent) ctx->sendEvent(ctx->host, \"" + escapeCppString(tgt) + "\", \"" + escapeCppString(n["event"].asString()) + "\");");
  } else if (t == "action") {
    emitCustomActionNode(n, indent, lines, res);
  } else if (t == "create" || t == "spawn") {
    const std::string obj = escapeCppString(n["object"].asString());
    emit("if (ctx && ctx->spawnCopy) ctx->spawnCopy(ctx->host, \"" + obj + "\", nullptr, nullptr);");
  } else if (t == "destroy") {
    emit("if (ctx && ctx->destroyObject) ctx->destroyObject(ctx->host, \"" + escapeCppString(n["object"].asString()) + "\", " + fmtFloat(std::max(0.0, n["delay"].asNumber())) + ");");
  } else if (t == "move") {
    emit("if (ctx && ctx->moveBy) ctx->moveBy(ctx->host, " + cppTargetOrSelf(n) + ", " +
         fmtFloat(n["dx"].asNumber()) + ", " + fmtFloat(n["dy"].asNumber()) + ", " + fmtFloat(n["dz"].asNumber()) + ");");
  } else if (t == "material") {
    const std::string obj = escapeCppString(n["object"].asString());
    if (!n["prop"].asString().empty()) {
      emit("if (ctx && ctx->setMaterialValue) ctx->setMaterialValue(ctx->host, \"" + obj + "\", \"" + escapeCppString(n["prop"].asString()) + "\", " + fmtFloat(n["value"].asNumber()) + ");");
    } else {
      emit("if (ctx && ctx->sendEvent) ctx->sendEvent(ctx->host, \"" + (obj.empty() ? "*" : obj) + "\", \"Narrative:material:" + escapeCppString(n["material"].asString()) + "\");");
    }
  } else if (t == "savepoint" || t == "loadpoint") {
    const std::string slot = n["slot"].isString() ? n["slot"].asString() : "slot" + std::to_string(static_cast<int>(n["slot"].asNumber()));
    emit("if (ctx && ctx->sendEvent) ctx->sendEvent(ctx->host, \"*\", \"Narrative:" + t + ":" + escapeCppString(slot) + "\");");
    res.warnings.push_back("Bloco '" + n["id"].asString() + "': " + t + " so grava e le o jogo no grafo; no C++ vira apenas o evento 'Narrative:" + t + ":" + slot + "'.");
  } else {
    if (const std::string call = switchNodeCall(n, t); !call.empty()) emit(call);
    // audio, particle, ui, camera, dialogue, quest: registra log e envia evento de integracao para a cena.
    const std::string arg = !n["clip"].asString().empty() ? n["clip"].asString()
                          : !n["preset"].asString().empty() ? n["preset"].asString()
                          : !n["target"].asString().empty() ? n["target"].asString()
                          : !n["element"].asString().empty() ? (n["element"].asString() + "|" + n["text"].asString())
                          : !n["speaker"].asString().empty() ? (n["speaker"].asString() + "|" + n["text"].asString())
                          : (n["quest"].asString() + "|" + n["state"].asString());
    emit("if (ctx && ctx->sendEvent) ctx->sendEvent(ctx->host, \"*\", \"Narrative:" + escapeCppString(t) + ":" + escapeCppString(arg) + "\");");
    emit("if (ctx && ctx->logInfo) ctx->logInfo(ctx->host, \"[" + escapeCppString(t) + "] " + escapeCppString(arg) + "\");");
  }
}

// Emissor recursivo de cadeia de blocos com protecao anti-ciclo.
inline void emitNodeChain(const GraphIndex& idx, const std::string& id, const std::string& indent,
                          std::set<std::string>& visited, std::vector<std::string>& lines, TranspileResult& res) {
  auto itNode = idx.nodesById.find(id);
  if (itNode == idx.nodesById.end()) return;
  if ((*itNode->second)["type"].asString() == "delay") {   // continua em after_<id>; voltar a ele nao e ciclo
    lines.push_back(indent + "gState.wait_" + sanitizeIdent(id, "n") + ".push_back(" + fmtFloat(std::max(0.0, (*itNode->second)["seconds"].asNumber())) + ");");
    return;
  }
  if (visited.count(id)) { lines.push_back(indent + "// [ciclo evitado no bloco: " + id + "]"); return; }
  visited.insert(id);
  const tool::Json& n = *itNode->second;
  const std::string t = n["type"].asString();
  const int startLine = static_cast<int>(lines.size()) + 1;
  lines.push_back(indent + "// [node: " + sanitizeCommentText(id) + " | type: " + sanitizeCommentText(t) + "]");
  auto adjIt = idx.adj.find(id);
  const std::vector<Edge> emptyEdges;
  const std::vector<Edge>& edges = (adjIt != idx.adj.end()) ? adjIt->second : emptyEdges;

  if (t == "loop") {
    const int count = std::clamp(static_cast<int>(n["count"].asNumber() > 0 ? n["count"].asNumber() : 3), 1, 10000);
    const std::string iterVar = "i_" + sanitizeIdent(id, "loop");
    lines.push_back(indent + "for (int " + iterVar + " = 0; " + iterVar + " < " + std::to_string(count) + "; ++" + iterVar + ") {");
    for (const Edge& e : edges) { std::set<std::string> sub = visited; emitNodeChain(idx, e.to, indent + "  ", sub, lines, res); }
    lines.push_back(indent + "}");
  } else if (t == "branch") {
    lines.push_back(indent + "if (" + evalCondCpp(idx, n["cond"].asString(), 0) + ") {");
    for (const Edge& e : edges) if (e.port == "then" || e.port == "out") { std::set<std::string> sub = visited; emitNodeChain(idx, e.to, indent + "  ", sub, lines, res); }
    bool hasElse = std::any_of(edges.begin(), edges.end(), [](const Edge& e) { return e.port == "else"; });
    if (hasElse) {
      lines.push_back(indent + "} else {");
      for (const Edge& e : edges) if (e.port == "else") { std::set<std::string> sub = visited; emitNodeChain(idx, e.to, indent + "  ", sub, lines, res); }
    }
    lines.push_back(indent + "}");
  } else {
    emitSimpleActionNode(n, t, indent, lines, res);
    for (const Edge& e : edges) emitNodeChain(idx, e.to, indent, visited, lines, res);
  }
  res.nodeLines[id] = {startLine, static_cast<int>(lines.size())};
}

// O mesmo criterio do Runtime: gatilho e variavel disparam uma vez, o resto dispara sempre, e "mode" muda isso.
inline bool firesOnce(const tool::Json& n) {
  const std::string mode = n["mode"].asString(), t = n["type"].asString();
  return mode.empty() ? t == "trigger" || t == "onvar" : mode != "reactivable";
}

inline std::string groupField(const tool::Json& n) {   // exclusao por grupo: um disparo por quadro
  const int g = static_cast<int>(n["group"].asNumber());
  return g == 0 ? std::string() : (g < 0 ? "busy_m" : "busy_") + std::to_string(std::abs(g));
}

// Condicao (com " && " no fim) e marcas de um gatilho. O onvar tem o proprio rearme, entao nao usa a trava.
struct Gate { std::string test; std::vector<std::string> marks; };
inline Gate gateOf(const tool::Json& n) {
  Gate g;
  if (n["type"].asString() != "onvar" && firesOnce(n)) {
    const std::string latch = "gState.latch_" + sanitizeIdent(n["id"].asString(), "n");
    g.test += "!" + latch + " && ";
    g.marks.push_back(latch + " = true;");
  }
  if (const std::string busy = groupField(n); !busy.empty()) {
    g.test += "!gState." + busy + " && ";
    g.marks.push_back("gState." + busy + " = true;");
  }
  return g;
}

inline std::string varOp(const tool::Json& n) {
  const std::string op = n["op"].asString();
  return op == "==" || op == "!=" || op == "<" || op == "<=" || op == ">" || op == ">=" ? op : "<=";
}

inline bool isTrigger(const tool::Json& n) {
  const std::string t = n["type"].asString();
  return t == "trigger" || t == "collision" || t == "input" || t == "timer" || t == "onvar";
}

// Uma linha por campo que os gatilhos e esperas precisam guardar entre quadros.
inline void emitNodeState(const GraphIndex& idx, std::vector<std::string>& lines) {
  std::set<std::string> groups;
  for (const tool::Json* n : idx.allNodes) {
    const std::string t = (*n)["type"].asString(), sid = sanitizeIdent((*n)["id"].asString(), "n");
    if (t == "delay") lines.push_back("  std::vector<float> wait_" + sid + ";");
    if (t == "timer") lines.push_back("  float t_" + sid + " = 0.0f;");
    if (t == "onvar") lines.push_back("  bool armed_" + sid + " = true; float prev_" + sid + " = 0.0f;");
    else if (t == "trigger" || t == "collision" || t == "input" || t == "timer") {
      if (firesOnce(*n)) lines.push_back("  bool latch_" + sid + " = false;");
    } else continue;
    if (const std::string g = groupField(*n); !g.empty() && groups.insert(g).second) lines.push_back("  bool " + g + " = false;");
  }
}

// O que vem depois de um "delay" vira funcao: a espera continua nos quadros seguintes, seja qual for o gatilho.
inline void emitDelays(const GraphIndex& idx, std::vector<std::string>& lines, TranspileResult& res) {
  std::vector<std::string> ids;
  for (const tool::Json* n : idx.allNodes) {
    if ((*n)["type"].asString() != "delay") continue;
    const std::string id = (*n)["id"].asString(), sid = sanitizeIdent(id, "n");
    const int start = static_cast<int>(lines.size()) + 1;
    lines.push_back("static void after_" + sid + "(ToolScriptCtx* ctx, float dt) {");
    lines.push_back("  (void)ctx; (void)dt;");
    if (const auto it = idx.adj.find(id); it != idx.adj.end())
      for (const Edge& e : it->second) { std::set<std::string> vis; emitNodeChain(idx, e.to, "  ", vis, lines, res); }
    lines.push_back("}");
    res.nodeLines[id] = {start, static_cast<int>(lines.size())};
    ids.push_back(sid);
  }
  if (ids.empty()) return;
  lines.push_back("static void runWaits(ToolScriptCtx* ctx, float dt) {");
  for (const std::string& sid : ids) {
    const std::string w = "gState.wait_" + sid;
    lines.push_back("  for (size_t i = 0, n = " + w + ".size(); i < n;) {");
    lines.push_back("    if ((" + w + "[i] -= dt) > 0.0f) { ++i; continue; }");
    lines.push_back("    " + w + ".erase(" + w + ".begin() + static_cast<std::ptrdiff_t>(i)); --n;");
    lines.push_back("    after_" + sid + "(ctx, dt);");
    lines.push_back("  }");
  }
  lines.push_back("}");
}

inline bool hasNode(const GraphIndex& idx, const char* type) {
  return std::any_of(idx.allNodes.begin(), idx.allNodes.end(), [&](const tool::Json* n) { return (*n)["type"].asString() == type; });
}

inline void emitPhaseStateAndStart(const GraphIndex& idx, const std::string& graphName,
                                   const std::vector<const tool::Json*>& initRoots,
                                   std::vector<std::string>& lines, TranspileResult& res) {
  lines.push_back("// ============================================================================");
  lines.push_back("// Gerado automaticamente pelo Narrative Code — Grafo: " + sanitizeCommentText(graphName));
  lines.push_back("// Hierarquia inata: 1.State -> 2.Start -> 3.Input/Triggers -> 4.Update -> 5.Events -> 6.Cleanup");
  lines.push_back("// ============================================================================");
  lines.push_back("#include <tool/core/native_script_api.hpp>");
  lines.push_back("#include <cstring>");
  lines.push_back("#include <vector>");
  lines.push_back("");
  lines.push_back("// === FASE 1: DECLARACOES E ESTADO ===");
  lines.push_back("struct NarrativeState {");
  std::set<std::string> usedVars;
  std::vector<std::string> reads;   // outro script ou o Canvas pode ter mudado a variavel desde a ultima chamada
  for (const auto& [name, val] : idx.vars) {
    const std::string base = sanitizeIdent(name, "var");
    std::string uniq = base;
    for (int suf = 2; !usedVars.insert(uniq).second; ++suf) uniq = base + "_" + std::to_string(suf);
    if (uniq != base) res.warnings.push_back("Variavel '" + name + "' renomeada para 'v_" + uniq + "' por colisao apos sanitizacao.");
    lines.push_back("  float v_" + uniq + " = " + fmtFloat(val) + ";");
    reads.push_back("  gState.v_" + uniq + " = ctx->varGet(ctx->host, \"" + escapeCppString(name) + "\", gState.v_" + uniq + ");");
  }
  emitNodeState(idx, lines);
  lines.push_back("};");
  lines.push_back("static NarrativeState gState;");
  lines.push_back("static void readVars(ToolScriptCtx* ctx) {");
  lines.push_back("  if (!ctx || !ctx->varGet) return;");
  lines.insert(lines.end(), reads.begin(), reads.end());
  lines.push_back("}");
  emitDelays(idx, lines, res);
  lines.push_back("");
  res.phasesPopulated += 1;
  lines.push_back("// === FASE 2: CRIACAO E INICIALIZACAO ===");
  lines.push_back("extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {");
  lines.push_back("  gState = NarrativeState{};");
  lines.push_back("  readVars(ctx);");
  for (const tool::Json* n : idx.allNodes)   // o valor com que a cena comeca nao e uma mudanca
    if ((*n)["type"].asString() == "onvar") lines.push_back("  gState.prev_" + sanitizeIdent((*n)["id"].asString(), "n") + " = gState.v_" + sanitizeIdent((*n)["var"].asString(), "hp") + ";");
  lines.push_back("  const float dt = 0.0f; (void)dt;");
  if (!initRoots.empty()) ++res.phasesPopulated;
  for (const tool::Json* r : initRoots) { std::set<std::string> vis; emitNodeChain(idx, (*r)["id"].asString(), "  ", vis, lines, res); }
  lines.push_back("}");
  lines.push_back("");
}

// Como Runtime::observe: so olha quando o valor muda, desarma ao disparar e rearma passando do limite mais a histerese.
inline void emitOnVar(const tool::Json& n, const std::string& sid, const Gate& gate, std::vector<std::string>& lines) {
  const std::string v = "gState.v_" + sanitizeIdent(n["var"].asString(), "hp"), op = varOp(n), armed = "gState.armed_" + sid;
  const double limit = n["value"].asNumber(), hys = n["hysteresis"].asNumber();
  const std::string rearm = op[0] == '<' ? v + " > " + fmtFloat(limit + hys) : op[0] == '>' ? v + " < " + fmtFloat(limit - hys)
                          : v + (op == "==" ? " != " : " == ") + fmtFloat(limit);
  lines.push_back("  const bool changed_" + sid + " = " + v + " != gState.prev_" + sid + ";");
  lines.push_back("  gState.prev_" + sid + " = " + v + ";");
  if (!firesOnce(n)) lines.push_back("  if (changed_" + sid + " && !" + armed + " && " + rearm + ") " + armed + " = true;\n  else");
  lines.push_back("  if (" + gate.test + "changed_" + sid + " && " + armed + " && " + v + " " + op + " " + fmtFloat(limit) + ") {");
  lines.push_back("    " + armed + " = false;");
}

inline void emitPhaseUpdate(const GraphIndex& idx, const std::vector<const tool::Json*>& inputRoots,
                            const std::vector<const tool::Json*>& updateRoots,
                            std::vector<std::string>& lines, TranspileResult& res) {
  lines.push_back("// === FASE 3 (ENTRADAS/GATILHOS) & FASE 4 (LOOPS/UPDATE) ===");
  lines.push_back("extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {");
  lines.push_back("  (void)dt;");
  lines.push_back("  readVars(ctx);");
  if (hasNode(idx, "delay")) lines.push_back("  runWaits(ctx, dt);");
  if (!inputRoots.empty()) ++res.phasesPopulated;
  for (const tool::Json* r : inputRoots) {
    const std::string id = (*r)["id"].asString();
    const std::string t = (*r)["type"].asString();
    const std::string sid = sanitizeIdent(id, "n");
    auto adjIt = idx.adj.find(id);
    if (adjIt == idx.adj.end()) continue;
    const Gate gate = gateOf(*r);
    if (t == "input") {
      const std::string key = escapeCppString((*r)["key"].asString().empty() ? "E" : (*r)["key"].asString());
      lines.push_back("  if (" + gate.test + "ctx && ctx->keyPressed && ctx->keyPressed(ctx->host, \"" + key + "\")) {");
    } else if (t == "timer") {
      const double sec = std::max(0.05, (*r)["seconds"].asNumber() > 0 ? (*r)["seconds"].asNumber() : 1.0);
      lines.push_back("  gState.t_" + sid + " += dt;");
      lines.push_back("  const bool due_" + sid + " = gState.t_" + sid + " >= " + fmtFloat(sec) + ";");
      lines.push_back("  if (due_" + sid + ") gState.t_" + sid + " -= " + fmtFloat(sec) + ";");
      lines.push_back("  if (" + gate.test + "due_" + sid + ") {");
    } else {
      emitOnVar(*r, sid, gate, lines);
    }
    for (const std::string& m : gate.marks) lines.push_back("    " + m);
    for (const Edge& e : adjIt->second) { std::set<std::string> vis{id}; emitNodeChain(idx, e.to, "    ", vis, lines, res); }
    lines.push_back("  }");
  }
  if (!updateRoots.empty()) ++res.phasesPopulated;
  for (const tool::Json* r : updateRoots) {
    const std::string id = (*r)["id"].asString();
    auto adjIt = idx.adj.find(id);
    if (adjIt == idx.adj.end()) continue;
    for (const Edge& e : adjIt->second) { std::set<std::string> vis{id}; emitNodeChain(idx, e.to, "  ", vis, lines, res); }
  }
  std::set<std::string> groups;   // o proximo quadro comeca com os grupos livres
  for (const tool::Json* n : idx.allNodes)
    if (const std::string g = groupField(*n); !g.empty() && isTrigger(*n) && groups.insert(g).second) lines.push_back("  gState." + g + " = false;");
  lines.push_back("}");
  lines.push_back("");
}

inline void emitPhaseEventsAndCleanup(const GraphIndex& idx, const std::vector<const tool::Json*>& eventRoots,
                                      const std::vector<const tool::Json*>& cleanupRoots,
                                      std::vector<std::string>& lines, TranspileResult& res) {
  lines.push_back("// === FASE 5: EVENTOS E CALLBACKS ===");
  lines.push_back("extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* ev) {");
  lines.push_back("  if (!ev) return; const float dt = 0.0f; (void)dt;");
  lines.push_back("  readVars(ctx);");
  if (!eventRoots.empty()) ++res.phasesPopulated;
  for (const tool::Json* r : eventRoots) {
    const std::string id = (*r)["id"].asString();
    const std::string evName = escapeCppString((*r)["event"].asString().empty() ? (*r)["target"].asString() : (*r)["event"].asString());
    auto adjIt = idx.adj.find(id);
    if (evName.empty() || adjIt == idx.adj.end()) continue;
    const Gate gate = gateOf(*r);
    lines.push_back("  if (" + gate.test + "std::strcmp(ev, \"" + evName + "\") == 0) {");
    for (const std::string& m : gate.marks) lines.push_back("    " + m);
    for (const Edge& e : adjIt->second) { std::set<std::string> vis{id}; emitNodeChain(idx, e.to, "    ", vis, lines, res); }
    lines.push_back("  }");
  }
  lines.push_back("}");
  lines.push_back("");
  lines.push_back("// === FASE 6: LIMPEZA E ENCERRAMENTO ===");
  lines.push_back("extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Cleanup(ToolScriptCtx* ctx) {");
  lines.push_back("  const float dt = 0.0f; (void)dt;");
  lines.push_back("  readVars(ctx);");
  if (!cleanupRoots.empty()) ++res.phasesPopulated;
  for (const tool::Json* r : cleanupRoots) { std::set<std::string> vis; emitNodeChain(idx, (*r)["id"].asString(), "  ", vis, lines, res); }
  lines.push_back("}");
}

}  // namespace detail

// Transpila um grafo JSON do Narrative Controller em codigo C++20 nativo estruturado em 6 fases.
inline TranspileResult transpile(const tool::Json& graph, const std::string& graphName = "NarrativeGraph") {
  TranspileResult res;
  if (!graph.isObject()) {
    res.errors.push_back("Grafo narrativo invalido (esperado objeto JSON).");
    return res;
  }
  const detail::GraphIndex idx = detail::indexNarrativeGraph(graph, res);
  std::vector<const tool::Json*> initRoots, inputRoots, updateRoots, eventRoots, cleanupRoots;
  for (const tool::Json* n : idx.allNodes) {
    const std::string t = (*n)["type"].asString();
    if (t == "start") initRoots.push_back(n);
    else if (t == "create") res.warnings.push_back("Bloco '" + (*n)["id"].asString() + "': create so dispara no grafo; o C++ gerado nao recebe a criacao de objetos.");
    else if (t == "input" || t == "onvar" || t == "timer") inputRoots.push_back(n);
    else if (t == "update") updateRoots.push_back(n);
    else if (t == "trigger" || t == "collision") eventRoots.push_back(n);
    else if (t == "cleanup") cleanupRoots.push_back(n);
  }
  auto sortByPrio = [](std::vector<const tool::Json*>& vec) {
    std::sort(vec.begin(), vec.end(), [](const tool::Json* a, const tool::Json* b) {
      const int pa = nodePriority((*a)["type"].asString());
      const int pb = nodePriority((*b)["type"].asString());
      return pa != pb ? pa < pb : (*a)["id"].asString() < (*b)["id"].asString();
    });
  };
  sortByPrio(initRoots); sortByPrio(inputRoots); sortByPrio(updateRoots);
  sortByPrio(eventRoots); sortByPrio(cleanupRoots);

  std::vector<std::string> lines;
  detail::emitPhaseStateAndStart(idx, graphName, initRoots, lines, res);
  detail::emitPhaseUpdate(idx, inputRoots, updateRoots, lines, res);
  detail::emitPhaseEventsAndCleanup(idx, eventRoots, cleanupRoots, lines, res);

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
