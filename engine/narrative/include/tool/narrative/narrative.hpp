// ToolEngine - Controlador Narrativo (plugin de scripts visuais por nos).
//   grafo (.json, formato nativo)  --compile-->  Program (IR compacto)  --run-->  NarrativeRuntime
// O editor visual (painel Narrative) edita o mesmo .json. O jogo exportado so carrega o Program.
// Gatilhos: evento nomeado ou variavel observada (com histerese). Modos: OneShot, Session, Reactivable.
#pragma once
#include "tool/core/json.hpp"
#include "tool/debug/debug.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace tool::narr {

// Como um gatilho se comporta depois de disparar: uma vez, uma vez por sessao ou reativavel.
enum class Mode : u8 { OneShot, Session, Reactivable };
// Operador de comparacao usado em gatilhos por variavel e em nos de condicao.
enum class Cmp : u8 { Eq, Ne, Lt, Le, Gt, Ge };

namespace code { // codigos de diagnostico do compilador
inline constexpr const char* kBadGraph = "TOOL-E200";
inline constexpr const char* kUnknownVar = "TOOL-E201";
inline constexpr const char* kUnknownNode = "TOOL-E202";
inline constexpr const char* kFlowCycle = "TOOL-E203";
inline constexpr const char* kCallDepth = "TOOL-E204";
inline constexpr const char* kBadSave = "TOOL-E205";
inline constexpr const char* kUnreachable = "TOOL-W201";
} // namespace code

// ---- IR ----------------------------------------------------------------------------------
// Opcodes da IR (atribuicao, emit, acao, salto, chamada, espera, save e load).
enum class Op : u8 { SetVar, AddVar, Emit, Action, JumpIfNot, Call, Ret, Delay, SavePoint, LoadPoint };
// Uma instrucao da IR: opcode, dois operandos inteiros (a, b) e um valor real (v).
struct Instr { Op op; i32 a = 0; i32 b = 0; double v = 0; };

// Operacoes da pilha de condicoes (push de variavel ou constante, comparacao, and, or, not).
enum class ExprOp : u8 { PushVar, PushConst, Cmp, And, Or, Not };
// Instrucao da pilha de condicoes.
struct ExprInstr { ExprOp op; i32 a = 0; double v = 0; };

// Ponto de entrada de um grafo: gatilho (evento ou variavel), modo, grupo e pc onde o fluxo comeca.
struct Entry {
  bool onVar = false;
  std::string event;            // gatilho por evento
  std::string object;           // bloco "collision": de quem e a batida (vazio = qualquer objeto)
  bool contact = false;         // "enter:X" / "exit:X" num bloco "collision": so a fisica dispara
  i32 var = -1; Cmp cmp = Cmp::Lt; double threshold = 0, hysteresis = 0; // gatilho por variavel
  double timerSec = 0;          // periodo em segundos para no "timer" (0 = nao periodico)
  Mode mode = Mode::OneShot;
  i32 group = 0;                // exclusao mutua por tick (0 = nenhum)
  i32 pc = -1;                  // onde comeca o fluxo (-1 = sem acoes)
  std::string id;               // id do no (para o save)
};

// Grafo compilado: variaveis, strings, codigo da IR, condicoes e gatilhos. E o que o jogo exportado carrega.
struct Program {
  std::vector<std::string> varNames;
  std::vector<double> varInit;
  std::vector<std::string> strings; // eventos / nomes de acao / argumentos
  std::vector<Instr> code;
  std::vector<std::vector<ExprInstr>> exprs;
  std::vector<Entry> entries;
  std::vector<std::string> warnings;
};

// ---- Compilador (grafo -> Program) -------------------------------------------------------------
inline void readEvent(const tool::Json& n, const std::string& type, Entry& e) {
  e.event = n["event"].asString();
  if (type != "collision") return;
  e.object = n["object"].asString();
  e.contact = e.event.rfind("enter:", 0) == 0 || e.event.rfind("exit:", 0) == 0;
}

class Compiler {
public:
  // Retorna false e preenche `error` se o grafo for invalido. Nunca lanca.
  // Limpa o estado interno no inicio para suportar multiplas chamadas no mesmo Compiler.
  bool compile(const Json& g, Program& out, std::string& error) {
    out = {}; g_ = &g; p_ = &out; err_ = &error; error.clear();
    nodes_.clear(); out_.clear(); varIdx_.clear(); pcOf_.clear(); stack_.clear();
    if (!g.isObject() || !g["nodes"].isArray()) return fail(code::kBadGraph, "grafo sem lista de nos");
    for (auto& [name, v] : g["variables"].members()) {
      varIdx_[name] = static_cast<i32>(p_->varNames.size());
      p_->varNames.push_back(name);
      p_->varInit.push_back(v["value"].isBool() ? (v["value"].asBool() ? 1.0 : 0.0) : v["value"].asNumber());
    }
    for (auto& n : g["nodes"].items()) {
      const std::string id = n["id"].asString();
      if (id.empty() || nodes_.count(id)) return fail(code::kBadGraph, "no sem id ou id duplicado: '" + id + "'");
      nodes_[id] = &n;
    }
    for (auto& l : g["links"].items()) {
      if (!nodes_.count(l["from"].asString()) || !nodes_.count(l["to"].asString()))
        return fail(code::kUnknownNode, "link para no inexistente: " + l["from"].asString() + " -> " + l["to"].asString());
      out_[l["from"].asString() + "|" + l["port"].asString()].push_back(l["to"].asString());
    }
    std::set<std::string> reached;
    for (auto& n : g["nodes"].items()) {
      const std::string type = n["type"].asString();
      if (!isEntry(type)) continue;
      Entry e;
      e.id = n["id"].asString();
      const std::string m = n["mode"].asString();
      const bool defReact = (type == "update" || type == "input" || type == "collision" || type == "timer");
      e.mode = m == "reactivable" ? Mode::Reactivable : m == "session" ? Mode::Session : m == "oneshot" ? Mode::OneShot : (defReact ? Mode::Reactivable : Mode::OneShot);
      if (type == "update") e.mode = Mode::Reactivable; // roda todo quadro
      e.group = static_cast<i32>(n["group"].asNumber());
      if (type == "trigger" || type == "collision") readEvent(n, type, e);
      else if (type == "input") { const std::string k = n["key"].asString(); e.event = "Input:" + (k.empty() ? std::string("E") : k); }
      else if (type == "timer") { e.timerSec = n["seconds"].asNumber() > 0 ? n["seconds"].asNumber() : 1.0; if (e.timerSec < 0.05) e.timerSec = 0.05; e.event = "Timer:" + e.id; }
      else if (type == "cleanup") e.event = "Cleanup";
      else if (type == "start") e.event = "Start";                                   // ao iniciar o jogo (Play)
      else if (type == "update") e.event = "Update";                                  // todo quadro
      else if (type == "create") e.event = n["object"].asString().empty() ? "Create" : "Create:" + n["object"].asString(); // quando um objeto (com esse nome) e criado
      else {
        e.onVar = true;
        if (!lookupVar(n["var"].asString(), e.var)) return false;
        if (!parseCmp(n["op"].asString(), e.cmp)) return fail(code::kBadGraph, "operador invalido em " + e.id);
        e.threshold = n["value"].asNumber(); e.hysteresis = n["hysteresis"].asNumber();
      }
      stack_.clear();
      e.pc = children(e.id, "", reached);
      if (!err_->empty()) return false;
      p_->entries.push_back(e);
    }
    for (auto& n : g["nodes"].items())
      if (!isEntry(n["type"].asString()) && !isCondition(n["type"].asString()) &&
          !reached.count(n["id"].asString()))
        p_->warnings.push_back(std::string(code::kUnreachable) + " no inalcancavel: " + n["id"].asString());
    return true;
  }

private:
  // Grava o erro (codigo + mensagem) em *err_ e devolve false.
  bool fail(const char* c, const std::string& m) { *err_ = std::string(c) + " " + m; return false; }
  // Verdade se o tipo do no e um gatilho de entrada no grafo.
  static bool isEntry(const std::string& t) {
    return t == "trigger" || t == "onvar" || t == "start" || t == "update" || t == "create" ||
           t == "input" || t == "collision" || t == "timer" || t == "cleanup";
  }
  // Verdade se o tipo do no e um no de condicao (compare, and, or, not).
  static bool isCondition(const std::string& t) { return t == "compare" || t == "and" || t == "or" || t == "not"; }
  // Resolve o nome de variavel para indice; falha se nao foi declarada.
  bool lookupVar(const std::string& n, i32& idx) {
    auto it = varIdx_.find(n);
    if (it == varIdx_.end()) { fail(code::kUnknownVar, "variavel nao declarada: '" + n + "'"); return false; }
    idx = it->second; return true;
  }
  // Converte o texto do operador (==, !=, <, ...) em Cmp; false se invalido.
  static bool parseCmp(const std::string& s, Cmp& c) {
    if (s == "==") c = Cmp::Eq; else if (s == "!=") c = Cmp::Ne; else if (s == "<") c = Cmp::Lt;
    else if (s == "<=") c = Cmp::Le; else if (s == ">") c = Cmp::Gt; else if (s == ">=") c = Cmp::Ge; else return false;
    return true;
  }
  // Indice da string na tabela do programa (adiciona se for nova).
  i32 str(const std::string& s) {
    for (size_t i = 0; i < p_->strings.size(); ++i) if (p_->strings[i] == s) return static_cast<i32>(i);
    p_->strings.push_back(s); return static_cast<i32>(p_->strings.size() - 1);
  }

  // Emite os filhos de (id, porta) como sequencia de Calls num bloco proprio. Retorna o pc (ou -1 se nao ha filhos).
  i32 children(const std::string& id, const std::string& port, std::set<std::string>& reached) {
    auto it = out_.find(id + "|" + port);
    if (it == out_.end() || it->second.empty()) return -1;
    std::vector<i32> targets;
    for (auto& c : it->second) { i32 pc = block(c, reached); if (!err_->empty()) return -1; targets.push_back(pc); }
    const i32 start = static_cast<i32>(p_->code.size());
    for (i32 t : targets) p_->code.push_back({Op::Call, t});
    p_->code.push_back({Op::Ret});
    return start;
  }

  // Compila o no "id" e seus sucessores; devolve o pc do bloco ou -1. O resultado fica em pcOf_.
  i32 block(const std::string& id, std::set<std::string>& reached) {
    if (auto it = pcOf_.find(id); it != pcOf_.end()) return it->second;
    for (auto& s : stack_) if (s == id) { fail(code::kFlowCycle, "ciclo no fluxo passando por '" + id + "'"); return -1; }
    if (stack_.size() > 256) { fail(code::kCallDepth, "grafo profundo demais"); return -1; }
    stack_.push_back(id);
    reached.insert(id);
    const Json& n = *nodes_[id];
    const std::string type = n["type"].asString();
    i32 pc = -1;
    // 1) filhos primeiro (para saber os pcs), depois o corpo deste no
    if (type == "branch") {
      i32 thenPc = children(id, "then", reached), elsePc = children(id, "else", reached);
      if (err_->empty()) {
        i32 expr = condExpr(n["cond"].asString());
        if (err_->empty()) {
          pc = static_cast<i32>(p_->code.size());
          p_->code.push_back({Op::JumpIfNot, expr, pc + 3}); // se falso, pula o "then"
          p_->code.push_back({Op::Call, thenPc});
          p_->code.push_back({Op::Ret});
          p_->code.push_back({Op::Call, elsePc});
          p_->code.push_back({Op::Ret});
        }
      }
    } else {
      i32 next = children(id, "", reached);
      if (err_->empty()) pc = compileNodeBody(n, id, type, next);
    }
    stack_.pop_back();
    pcOf_[id] = pc;
    return pc;
  }

  // Emite as instrucoes de um no nao-branch e encadeia com `next`.
  i32 compileNodeBody(const Json& n, const std::string& id, const std::string& type, i32 next) {
    const i32 pc = static_cast<i32>(p_->code.size());
    if (type == "set" || type == "add") {
      i32 v; if (lookupVar(n["var"].asString(), v)) p_->code.push_back({type == "set" ? Op::SetVar : Op::AddVar, v, 0, n["value"].isBool() ? (n["value"].asBool() ? 1.0 : 0.0) : n["value"].asNumber()});
    } else if (type == "damage") {
      const double amt = n["amount"].asNumber() != 0.0 ? n["amount"].asNumber() : 10.0;
      const std::string vn = n["var"].asString().empty() ? std::string("hp") : n["var"].asString();
      if (auto it = varIdx_.find(vn); it != varIdx_.end()) p_->code.push_back({Op::AddVar, it->second, 0, -amt});
      else p_->code.push_back({Op::Action, str("damage"), str(vn + "|" + std::to_string(amt))});
    } else if (type == "emit") p_->code.push_back({Op::Emit, str(n["event"].asString()), str(n["target"].asString())});
    else if (type == "action") p_->code.push_back({Op::Action, str(n["name"].asString()), str(n["arg"].asString())});
    else if (type == "spawn") p_->code.push_back({Op::Action, str("spawn"), str(n["object"].asString())});
    else if (type == "destroy") p_->code.push_back({Op::Action, str("destroy"), str(n["object"].asString())});
    else if (type == "move") {
      const std::string pos = std::to_string(n["dx"].asNumber()) + "," + std::to_string(n["dy"].asNumber()) + "," + std::to_string(n["dz"].asNumber());
      p_->code.push_back({Op::Action, str("move"), str(n["object"].asString() + "|" + pos)});
    } else if (type == "audio") p_->code.push_back({Op::Action, str("audio"), str(n["clip"].asString())});
    else if (type == "material") p_->code.push_back({Op::Action, str("material"), str(n["object"].asString() + "|" + n["material"].asString())});
    else if (type == "particle") p_->code.push_back({Op::Action, str("particle"), str(n["preset"].asString())});
    else if (type == "ui") p_->code.push_back({Op::Action, str("ui"), str(n["element"].asString() + "|" + n["text"].asString())});
    else if (type == "camera") p_->code.push_back({Op::Action, str("camera"), str(n["target"].asString())});
    else if (type == "dialogue") p_->code.push_back({Op::Action, str("dialogue"), str(n["speaker"].asString() + "|" + n["text"].asString())});
    else if (type == "quest") p_->code.push_back({Op::Action, str("quest"), str(n["quest"].asString() + "|" + n["state"].asString())});
    else if (type == "savepoint" || type == "loadpoint") {
      std::string slot = n["slot"].isNumber() ? ("slot" + std::to_string(static_cast<int>(n["slot"].asNumber()))) : n["slot"].asString();
      if (slot.empty()) slot = "slot1";
      for (char c : slot) if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-')) { fail(code::kBadSave, "nome de slot invalido em " + id); break; }
      p_->code.push_back({type == "savepoint" ? Op::SavePoint : Op::LoadPoint, str(slot)});
    } else if (type == "delay") p_->code.push_back({Op::Delay, 0, 0, n["seconds"].asNumber()});
    else if (type == "loop") {
      int cnt = static_cast<int>(n["count"].asNumber() > 0 ? n["count"].asNumber() : 1);
      if (cnt < 1) cnt = 1;
      if (cnt > 1000) cnt = 1000;
      for (int i = 0; i < cnt; ++i) p_->code.push_back({Op::Call, next});
      p_->code.push_back({Op::Ret});
      return pc;
    } else fail(code::kBadGraph, "tipo de no desconhecido: '" + type + "' (" + id + ")");
    p_->code.push_back({Op::Call, next});
    p_->code.push_back({Op::Ret});
    return pc;
  }

  // Compila a arvore de condicoes em pos-fixa.
  i32 condExpr(const std::string& id) {
    std::vector<ExprInstr> e;
    emitCond(id, e, 0);
    if (!err_->empty()) return -1;
    p_->exprs.push_back(std::move(e));
    return static_cast<i32>(p_->exprs.size() - 1);
  }
  // Emite em pos-fixa a condicao "id" (recursivo, com limite de profundidade).
  void emitCond(const std::string& id, std::vector<ExprInstr>& e, int depth) {
    if (!err_->empty()) return;
    auto it = nodes_.find(id);
    if (it == nodes_.end()) { fail(code::kUnknownNode, "condicao inexistente: '" + id + "'"); return; }
    if (depth > 64) { fail(code::kFlowCycle, "condicoes aninhadas demais / ciclo em '" + id + "'"); return; }
    const Json& n = *it->second;
    const std::string t = n["type"].asString();
    if (t == "compare") {
      i32 v; Cmp c;
      if (!lookupVar(n["var"].asString(), v)) return;
      if (!parseCmp(n["op"].asString(), c)) { fail(code::kBadGraph, "operador invalido em " + id); return; }
      e.push_back({ExprOp::PushVar, v}); e.push_back({ExprOp::PushConst, 0, n["value"].isBool() ? (n["value"].asBool() ? 1.0 : 0.0) : n["value"].asNumber()});
      e.push_back({ExprOp::Cmp, static_cast<i32>(c)});
    } else if (t == "and" || t == "or") {
      const auto& in = n["inputs"].items();
      if (in.empty()) { fail(code::kBadGraph, "'" + id + "' sem entradas"); return; }
      for (size_t i = 0; i < in.size(); ++i) { emitCond(in[i].asString(), e, depth + 1); if (i) e.push_back({t == "and" ? ExprOp::And : ExprOp::Or}); }
    } else if (t == "not") {
      emitCond(n["input"].asString(), e, depth + 1); e.push_back({ExprOp::Not});
    } else fail(code::kBadGraph, "'" + id + "' nao e um no de condicao");
  }

  const Json* g_ = nullptr; Program* p_ = nullptr; std::string* err_ = nullptr;
  std::unordered_map<std::string, i32> varIdx_;
  std::unordered_map<std::string, const Json*> nodes_;
  std::unordered_map<std::string, std::vector<std::string>> out_;
  std::unordered_map<std::string, i32> pcOf_;
  std::vector<std::string> stack_;
};

// Tabela global persistente entre trocas de cena (limpa apenas em Stop / New Game).
class NarrativeGlobals {
public:
  static double getGlobal(const std::string& name, double fallback = 0.0) {
    const auto& m = store();
    const auto it = m.find(name);
    return it != m.end() ? it->second : fallback;
  }
  static void setGlobal(const std::string& name, double val) {
    if (!name.empty() && std::isfinite(val)) store()[name] = val;
  }
  static bool hasGlobal(const std::string& name) { return store().find(name) != store().end(); }
  static void clearGlobals() { store().clear(); }

private:
  static std::map<std::string, double>& store() {
    static std::map<std::string, double> s;
    return s;
  }
};

// ---- Runtime ----------------------------------------------------------------------------------
// Executor do programa: guarda variaveis, fluxos em andamento e gatilhos ja disparados.
class Runtime {
public:
  using ActionFn = std::function<void(const std::string& name, const std::string& arg)>;
  using EmitFn = std::function<void(const std::string& event, const std::string& target)>;   // target vazio ou "*" = todos
  using SaveFn = std::function<void(const std::string& slot)>;   // SavePoint: quem hospeda grava o slot (o runtime so guarda nomes validos)

  // Cria a execucao do programa p. p precisa ficar vivo enquanto o runtime existir.
  explicit Runtime(const Program& p) : p_(p), vars_(p.varInit), armed_(p.entries.size(), true), timerAcc_(p.entries.size(), 0.0) {}

  // Define quem executa as acoes (Action) do grafo.
  void setActionHandler(ActionFn f) { action_ = std::move(f); }
  // Define quem recebe os eventos emitidos (Emit).
  void setEmitHandler(EmitFn f) { emit_ = std::move(f); }
  // Define quem grava um slot de save (SavePoint).
  void setSaveHandler(SaveFn f) { saveFn_ = std::move(f); }
  // LoadPoint nao troca o estado no meio da execucao (seguranca): marca o slot e o hospedeiro carrega depois do update.
  std::string takePendingLoad() { std::string s; s.swap(pendingLoad_); return s; }
  // Nomes das variaveis, na ordem dos indices.
  const std::vector<std::string>& varNames() const { return p_.varNames; }
  // Valor da variavel de indice i.
  double varAt(size_t i) const { return vars_[i]; }

  // Nova sessao: libera os gatilhos de modo Session.
  void newSession() { for (size_t i = 0; i < p_.entries.size(); ++i) if (p_.entries[i].mode == Mode::Session) fired_.erase(p_.entries[i].id); }
  // Inicio de quadro: limpa os grupos de exclusao mutua ocupados.
  void beginTick() { busy_.clear(); }

  // Valor da variavel pelo nome (0 se nao existir).
  double var(const std::string& n) const { for (size_t i = 0; i < p_.varNames.size(); ++i) if (p_.varNames[i] == n) return vars_[i]; return 0; }
  double getGlobal(const std::string& n, double fallback = 0.0) const { return NarrativeGlobals::getGlobal(n, fallback); }
  void setGlobal(const std::string& n, double v) { NarrativeGlobals::setGlobal(n, v); }
  static void clearGlobals() { NarrativeGlobals::clearGlobals(); }

  // Variavel observavel: re-avalia gatilhos por variavel (com histerese).
  void setVar(const std::string& n, double v) {
    for (size_t i = 0; i < p_.varNames.size(); ++i) if (p_.varNames[i] == n) { vars_[i] = v; observe(static_cast<i32>(i)); return; }
    debug().report(code::kUnknownVar, Severity::Warning, "setVar em variavel inexistente: " + n);
  }

  // Dispara um evento de jogo. Retorna quantos fluxos iniciaram.
  int fire(const std::string& event) {
    int started = 0;
    for (size_t i = 0; i < p_.entries.size(); ++i) {
      const Entry& e = p_.entries[i];
      if (e.onVar || e.contact || e.event != event) continue;
      if (tryStart(i)) ++started;
    }
    return started;
  }

  // Batida da fisica: "enter:<outro>" ou "exit:<outro>" no objeto `self`.
  int fireContact(const std::string& event, const std::string& self) {
    int started = 0;
    for (size_t i = 0; i < p_.entries.size(); ++i) {
      const Entry& e = p_.entries[i];
      if (e.contact && e.event == event && (e.object.empty() || e.object == self) && tryStart(i)) ++started;
    }
    return started;
  }
  bool wantsContacts() const { return std::any_of(p_.entries.begin(), p_.entries.end(), [](const Entry& e) { return e.contact; }); }

  // Avanca tempo: retoma fluxos em espera.
  // run() pode empilhar fluxos novos em threads_ (push_back), entao nao guarda referencia para o item: roda uma copia
  // e devolve pelo indice (falha 2 do doc 01).
  void update(double dt) {
    for (size_t i = 0; i < p_.entries.size(); ++i) {
      if (p_.entries[i].timerSec <= 0) continue;
      timerAcc_[i] += dt;
      if (timerAcc_[i] >= p_.entries[i].timerSec) {
        timerAcc_[i] -= p_.entries[i].timerSec;
        tryStart(i);
      }
    }
    for (size_t i = 0; i < threads_.size();) {
      if (threads_[i].wait > 0) {
        threads_[i].wait -= dt;
        if (threads_[i].wait > 0) { ++i; continue; }
        threads_[i].wait = 0;
      }
      Thread t = threads_[i];
      run(t);
      threads_[i] = t;
      if (threads_[i].done) threads_.erase(threads_.begin() + static_cast<std::ptrdiff_t>(i)); else ++i;
    }
  }
  // Quantos fluxos estao em execucao (ativos ou em espera).
  size_t runningFlows() const { return threads_.size(); }

  // ---- save nativo (.json) ----
  // Serializa o estado (variaveis, gatilhos disparados e desarmados, fluxos) em JSON.
  Json save() const {
    Json j = Json::object();
    j.set("version", 1);
    Json vs = Json::object();
    for (size_t i = 0; i < vars_.size(); ++i) vs.set(p_.varNames[i], vars_[i]);
    j.set("vars", vs);
    Json f = Json::array();
    for (auto& id : fired_) f.push(id);
    j.set("fired", f);
    Json a = Json::array();
    for (size_t i = 0; i < armed_.size(); ++i) if (!armed_[i]) a.push(p_.entries[i].id);
    j.set("disarmed", a);
    Json ts = Json::array();
    for (auto& t : threads_) {
      Json o = Json::object(); o.set("pc", t.pc); o.set("wait", t.wait);
      Json st = Json::array(); for (i32 r : t.stack) st.push(r);
      o.set("stack", st); ts.push(o);
    }
    j.set("flows", ts);
    return j;
  }
  // Valida tudo antes de aplicar (fail-closed): save corrompido nao altera o estado.
  bool load(const Json& j) {
    if (!j.isObject() || j["version"].asNumber() != 1) return badSave("versao de save invalida");
    std::vector<double> nv = vars_;
    for (auto& [k, v] : j["vars"].members()) {
      bool ok = false;
      for (size_t i = 0; i < p_.varNames.size(); ++i) if (p_.varNames[i] == k && v.isNumber()) { nv[i] = v.asNumber(); ok = true; }
      if (!ok) return badSave("variavel desconhecida no save: " + k);
    }
    std::set<std::string> nf;
    for (auto& v : j["fired"].items()) nf.insert(v.asString());
    std::vector<bool> na(p_.entries.size(), true);
    for (auto& v : j["disarmed"].items())
      for (size_t i = 0; i < p_.entries.size(); ++i) if (p_.entries[i].id == v.asString()) na[i] = false;
    std::vector<Thread> nt;
    for (auto& o : j["flows"].items()) {
      Thread t; t.pc = static_cast<i32>(o["pc"].asNumber()); t.wait = o["wait"].asNumber();
      if (t.pc < 0 || t.pc >= static_cast<i32>(p_.code.size())) return badSave("pc fora do programa");
      for (auto& r : o["stack"].items()) {
        const i32 pc = static_cast<i32>(r.asNumber());
        if (pc < 0 || pc >= static_cast<i32>(p_.code.size())) return badSave("retorno fora do programa");
        t.stack.push_back(pc);
      }
      if (t.stack.size() > kMaxCall) return badSave("pilha grande demais");
      nt.push_back(std::move(t));
    }
    vars_ = nv; fired_ = nf; armed_ = na; threads_ = nt;
    return true;
  }

  // Escrita atomica: grava em .tmp e renomeia, entao um crash nunca deixa um save pela metade.
  bool saveToFile(const std::string& path) const {
    const std::string tmp = path + ".tmp";
    { std::ofstream f(tmp, std::ios::binary | std::ios::trunc); if (!f) return false; f << save().dump(); if (!f.good()) return false; }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    return !ec;
  }
  // Le um save do arquivo e aplica com load(). Retorna false se falhar.
  bool loadFromFile(const std::string& path) {
    constexpr std::streamoff kMaxBytes = 16ll << 20;   // save acima de 16 MB e recusado (limite de seguranca)
    std::ifstream f(path, std::ios::binary | std::ios::ate); if (!f) return false;
    const std::streamoff sz = f.tellg();
    if (sz < 0 || sz > kMaxBytes) return false;
    f.seekg(0);
    std::string s(static_cast<size_t>(sz), '\0');
    f.read(s.data(), sz); if (!f) return false;
    auto j = Json::parse(s);
    return j && load(*j);
  }

private:
  static constexpr size_t kMaxCall = 64;
  // Um fluxo em execucao: contador de programa, pilha de retornos, espera restante e se terminou.
  struct Thread { i32 pc = 0; std::vector<i32> stack; double wait = 0; bool done = false; };

  // Registra um save invalido como erro e devolve false.
  bool badSave(const std::string& m) { debug().report(code::kBadSave, Severity::Error, m); return false; }

  // Tenta disparar o gatilho ei respeitando modo, grupo e consumo. Retorna false se estiver bloqueado.
  bool tryStart(size_t ei) {
    const Entry& e = p_.entries[ei];
    if ((e.mode == Mode::OneShot || e.mode == Mode::Session) && fired_.count(e.id)) return false;
    if (e.group != 0 && busy_.count(e.group)) {
      debug().report(diag::kEventConflict, Severity::Warning, "gatilho '" + e.id + "' bloqueado: grupo " + std::to_string(e.group) + " ocupado neste tick");
      return false;
    }
    // consumo atomico ANTES de executar: reentrada nao dispara de novo
    if (e.mode != Mode::Reactivable) fired_.insert(e.id);
    if (e.group != 0) busy_.insert(e.group);
    if (e.pc >= 0) { Thread t; t.pc = e.pc; threads_.push_back(t); run(threads_.back()); if (threads_.back().done) threads_.pop_back(); }
    return true;
  }

  // Aplica o operador c entre a e b.
  static bool cmp(Cmp c, double a, double b) {
    switch (c) { case Cmp::Eq: return a == b; case Cmp::Ne: return a != b; case Cmp::Lt: return a < b;
                 case Cmp::Le: return a <= b; case Cmp::Gt: return a > b; case Cmp::Ge: return a >= b; }
    return false;
  }

  // Re-avalia os gatilhos por variavel ligados a varIdx, com histerese para rearmar.
  void observe(i32 varIdx) {
    for (size_t i = 0; i < p_.entries.size(); ++i) {
      const Entry& e = p_.entries[i];
      if (!e.onVar || e.var != varIdx) continue;
      const double v = vars_[static_cast<size_t>(varIdx)];
      if (armed_[i]) {
        if (cmp(e.cmp, v, e.threshold)) { armed_[i] = false; if (!tryStart(i)) { /* bloqueado: rearma para tentar de novo */ armed_[i] = true; } }
      } else if (e.mode == Mode::Reactivable) {
        bool rearm = false;
        switch (e.cmp) {
        case Cmp::Lt: case Cmp::Le: rearm = v > e.threshold + e.hysteresis; break;
        case Cmp::Gt: case Cmp::Ge: rearm = v < e.threshold - e.hysteresis; break;
        case Cmp::Eq: rearm = v != e.threshold; break;
        case Cmp::Ne: rearm = v == e.threshold; break;
        }
        if (rearm) armed_[i] = true;
      }
    }
  }

  // Executa a pilha de condicoes exprIdx. Verdade se o topo final for diferente de zero.
  bool eval(i32 exprIdx) const {
    std::vector<double> st;
    for (const ExprInstr& x : p_.exprs[static_cast<size_t>(exprIdx)]) {
      switch (x.op) {
      case ExprOp::PushVar: st.push_back(vars_[static_cast<size_t>(x.a)]); break;
      case ExprOp::PushConst: st.push_back(x.v); break;
      case ExprOp::Cmp: { double b = st.back(); st.pop_back(); double a = st.back(); st.back() = cmp(static_cast<Cmp>(x.a), a, b) ? 1 : 0; break; }
      case ExprOp::And: { double b = st.back(); st.pop_back(); st.back() = (st.back() != 0 && b != 0) ? 1 : 0; break; }
      case ExprOp::Or: { double b = st.back(); st.pop_back(); st.back() = (st.back() != 0 || b != 0) ? 1 : 0; break; }
      case ExprOp::Not: st.back() = st.back() == 0 ? 1 : 0; break;
      }
    }
    return !st.empty() && st.back() != 0;
  }

  // Executa instrucoes do fluxo t ate ele esperar (Delay), terminar ou estourar o orcamento de 100000 instrucoes.
  // Atenção: veja a nota em update(): t pode ficar invalido se a execucao disparar outro fluxo em observe.
  void run(Thread& t) {
    int budget = 100000; // limite de instrucoes por fatia: nenhum grafo trava o jogo
    while (!t.done && t.wait <= 0) {
      if (--budget < 0) { debug().report(diag::kWatchdog, Severity::Error, "fluxo narrativo excedeu o orcamento de instrucoes"); t.done = true; return; }
      if (t.pc < 0 || t.pc >= static_cast<i32>(p_.code.size())) { t.done = true; return; }
      const Instr& in = p_.code[static_cast<size_t>(t.pc)];
      switch (in.op) {
      case Op::SetVar: vars_[static_cast<size_t>(in.a)] = in.v; observe(in.a); ++t.pc; break;
      case Op::AddVar: vars_[static_cast<size_t>(in.a)] += in.v; observe(in.a); ++t.pc; break;
      case Op::Emit: if (emit_) emit_(p_.strings[static_cast<size_t>(in.a)], p_.strings[static_cast<size_t>(in.b)]); ++t.pc; break;
      case Op::Action: if (action_) action_(p_.strings[static_cast<size_t>(in.a)], p_.strings[static_cast<size_t>(in.b)]); ++t.pc; break;
      case Op::JumpIfNot: t.pc = eval(in.a) ? t.pc + 1 : in.b; break;
      case Op::Delay: t.wait = in.v; ++t.pc; break;
      case Op::SavePoint: ++t.pc; if (saveFn_) saveFn_(p_.strings[static_cast<size_t>(in.a)]); break;
      case Op::LoadPoint: pendingLoad_ = p_.strings[static_cast<size_t>(in.a)]; t.done = true; return;
      case Op::Call:
        if (in.a < 0) { ++t.pc; break; } // sem filhos
        if (t.stack.size() >= kMaxCall) { debug().report(code::kCallDepth, Severity::Error, "pilha do fluxo narrativo estourou"); t.done = true; return; }
        t.stack.push_back(t.pc + 1); t.pc = in.a; break;
      case Op::Ret:
        if (t.stack.empty()) { t.done = true; return; }
        t.pc = t.stack.back(); t.stack.pop_back(); break;
      }
    }
  }

  const Program& p_;
  std::vector<double> vars_;
  std::vector<bool> armed_;
  std::vector<double> timerAcc_;
  std::set<std::string> fired_;
  std::set<i32> busy_;
  std::vector<Thread> threads_;
  ActionFn action_;
  EmitFn emit_;
  SaveFn saveFn_;
  std::string pendingLoad_;
};

} // namespace tool::narr
