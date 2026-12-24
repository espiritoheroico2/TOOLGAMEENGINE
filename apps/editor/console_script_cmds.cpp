// Comandos de script do Console e do MCP: ligar um script a um objeto, conferir, mexer nas variaveis e mandar eventos.
#include "console_commands.hpp"
#include "console_scene_util.hpp"

#include <utility>

namespace editor {
namespace {

using namespace scene_cmds::detail;
using scene_cmds::Arg;
using scene_cmds::Command;
using scene_cmds::Parsed;
using scene_cmds::Perm;
using scene_cmds::Result;
using scene_cmds::fail;
using scene_cmds::okText;

constexpr const char* kInPlay = "pare o Play antes: o que muda no Play se perde no Stop";

// Objeto do argumento "target"; preenche `out` com o motivo quando nao acha.
bool target(Editor& ed, const Parsed& p, tool::Entity& e, Result& out) {
  const std::string* tg = arg(p, {"target"}, "target");
  std::string err;
  if (!tg) { out = fail("missing_arg", "falta argumento: target"); return false; }
  if (!resolveTarget(ed, *tg, e, err)) { out = fail("not_found", err); return false; }
  return true;
}

const char* scriptOf(Editor& ed, tool::Entity e) {
  const ScriptComp* sc = std::as_const(ed.scene.world()).get<ScriptComp>(e);
  return sc ? sc->path : "";
}

Result scriptList(Editor& ed) {
  std::string files, attached;
  std::error_code ec;
  const fs::path dir = ed.project.root / "Assets";
  for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
    if (!it->is_regular_file(ec)) continue;
    const std::string rel = fs::relative(it->path(), ed.project.root, ec).generic_string();
    if (console_detail::isScriptCheckTarget(rel)) files += std::string(files.empty() ? "" : ",") + q(rel);
  }
  std::size_t n = 0;
  const auto& w = std::as_const(ed.scene.world());
  ed.scene.world().eachRead<ScriptComp>([&](tool::Entity e, const ScriptComp& sc) {
    attached += std::string(n++ ? "," : "") + "{\"index\":" + std::to_string(e.index) + ",\"name\":" + q(entityName(w, e)) + ",\"path\":" + q(sc.path) + ",\"enabled\":" + jb(sc.enabled) + "}";
  });
  return okText("script.list: " + std::to_string(n) + " objeto(s) com script", "{\"files\":[" + files + "],\"attached\":[" + attached + "]}");
}

Result scriptAttach(Editor& ed, const Parsed& p, bool& created, std::string& rel) {
  Result bad;
  tool::Entity e{};
  if (ed.playing) return fail("denied", kInPlay);
  if (!target(ed, p, e, bad)) return bad;
  if (ed.isEntityManager(e)) return fail("denied", "o script do Entity Manager e fixo");
  const std::string* path = arg(p, {"target", "path"}, "path");
  created = !path;
  if (path) {
    rel = *path;
    std::error_code ec;
    if (!scriptPathOk(ed.project, rel) || !fs::is_regular_file(ed.project.resolve(rel), ec)) return fail("not_found", "script nao encontrado em Assets/: " + rel);
  } else if (rel = createScriptFile(ed.project, entityName(ed.scene.world(), e)); rel.empty()) {
    return fail("error", "nao foi possivel criar o arquivo do script");
  }
  auto& w = ed.scene.world();
  if (rel != scriptOf(ed, e)) {
    beginSceneEdit(ed);
    ScriptComp sc;
    ser::copyStr(sc.path, sizeof sc.path, rel);
    w.add<ScriptComp>(e, sc);
    w.remove<ScriptVars>(e);   // as variaveis eram do script anterior
    ed.refreshScriptVars(e);
    commitSceneEdit(ed);
  }
  return okText("script.attach: " + rel, "{\"index\":" + std::to_string(e.index) + ",\"path\":" + q(rel) + ",\"created\":" + jb(created) + "}");
}

Result scriptDetach(Editor& ed, const Parsed& p) {
  Result bad;
  tool::Entity e{};
  if (ed.playing) return fail("denied", kInPlay);
  if (!target(ed, p, e, bad)) return bad;
  if (ed.isEntityManager(e)) return fail("denied", "o script do Entity Manager nao pode ser removido");
  auto& w = ed.scene.world();
  const std::string path = scriptOf(ed, e);
  const bool had = w.has<ScriptComp>(e);
  if (had) {
    beginSceneEdit(ed);
    w.remove<ScriptComp>(e);
    w.remove<ScriptVars>(e);
    commitSceneEdit(ed);
  }
  return okText(had ? "script.detach: " + path + " (o arquivo continua no projeto)" : "script.detach: o objeto nao tinha script",
                "{\"index\":" + std::to_string(e.index) + ",\"path\":" + q(path) + ",\"detached\":" + jb(had) + "}");
}

Result scriptEnable(Editor& ed, const Parsed& p) {
  Result bad;
  tool::Entity e{};
  bool on = false;
  const std::string* v = arg(p, {"target", "enabled"}, "enabled");
  if (!v || !parseBool01(*v, on)) return fail("bad_arg", "enabled: 0 ou 1");
  if (ed.playing) return fail("denied", kInPlay);
  if (!target(ed, p, e, bad)) return bad;
  if (!ed.scene.world().has<ScriptComp>(e)) return fail("not_found", "o objeto nao tem script");
  beginSceneEdit(ed);
  ed.scene.world().get<ScriptComp>(e)->enabled = on;
  commitSceneEdit(ed);
  return okText(std::string("script.set_enabled: ") + (on ? "ligado" : "desligado"), "{\"index\":" + std::to_string(e.index) + ",\"enabled\":" + jb(on) + "}");
}

const char* varType(int t) {
  switch (static_cast<ScriptVarType>(t)) {
    case ScriptVarType::Number: return "number";
    case ScriptVarType::Bool: return "bool";
    case ScriptVarType::Color: return "color";
    case ScriptVarType::Ref: return "ref";
    case ScriptVarType::Text: break;
  }
  return "text";
}

// Le o script de novo agora: o Inspector so confere o arquivo a cada meio segundo.
ScriptVars* freshVars(Editor& ed, tool::Entity e) {
  if (ed.playing) return ed.scene.world().get<ScriptVars>(e);
  ed.scriptVarsStamp_.erase((static_cast<std::uint64_t>(e.generation) << 32) | e.index);
  return ed.refreshScriptVars(e);
}

std::string varJson(const ScriptVar& v) {
  return "{\"name\":" + q(v.name) + ",\"type\":\"" + varType(v.type) + "\",\"value\":" + scriptVarLiteral(v) + "}";
}

Result varsGet(Editor& ed, const Parsed& p) {
  Result bad;
  tool::Entity e{};
  if (!target(ed, p, e, bad)) return bad;
  if (!ed.scene.world().has<ScriptComp>(e)) return fail("not_found", "o objeto nao tem script");
  std::string out;
  const ScriptVars* sv = freshVars(ed, e);
  if (sv) for (const ScriptVar& v : sv->items) out += std::string(out.empty() ? "" : ",") + varJson(v);
  return okText("script.vars.get: " + std::to_string(sv ? sv->items.size() : 0) + " variavel(is)", "{\"path\":" + q(scriptOf(ed, e)) + ",\"vars\":[" + out + "]}");
}

bool setVar(ScriptVar& v, const std::string& raw, std::string& err) {
  double n = 0.0;
  switch (static_cast<ScriptVarType>(v.type)) {
    case ScriptVarType::Number:
      if (!parseNum(raw, n)) { err = "valor: esperado numero"; return false; }
      v.num = static_cast<float>(n);
      return true;
    case ScriptVarType::Bool:
      if (!parseBool01(raw, v.flag)) { err = "valor: true ou false"; return false; }
      return true;
    case ScriptVarType::Color:
      if (!script_vars_detail::parseHexColor(raw, v.rgb)) { err = "valor: cor no formato #RRGGBB"; return false; }
      return true;
    case ScriptVarType::Ref:
    case ScriptVarType::Text: break;
  }
  if (raw.size() >= sizeof v.text) { err = "valor: no maximo " + std::to_string(sizeof v.text - 1) + " letras"; return false; }
  std::snprintf(v.text, sizeof v.text, "%s", raw.c_str());
  return true;
}

Result varsSet(Editor& ed, const Parsed& p) {
  Result bad;
  tool::Entity e{};
  const std::string* name = arg(p, {"target", "var", "value"}, "var");
  const std::string* raw = arg(p, {"target", "var", "value"}, "value");
  if (!name || !raw) return fail("missing_arg", "uso: script.vars.set <target> <var> <value>");
  if (ed.playing) return fail("denied", kInPlay);
  if (!target(ed, p, e, bad)) return bad;
  ScriptVars* sv = freshVars(ed, e);
  if (sv) for (ScriptVar& v : sv->items) {
    if (*name != v.name) continue;
    ScriptVar next = v;
    std::string err;
    if (!setVar(next, *raw, err)) return fail("bad_arg", err);
    beginSceneEdit(ed);
    v = next;
    commitSceneEdit(ed);
    return okText("script.vars.set: " + *name, varJson(next));
  }
  return fail("not_found", "variavel nao encontrada: " + *name + " (o script a declara com //[visible] na linha de cima?)");
}

Result sendEventCmd(Editor& ed, const Parsed& p) {
  const std::string* tg = arg(p, {"target", "event"}, "target");
  const std::string* ev = arg(p, {"target", "event"}, "event");
  if (!tg || !ev) return fail("missing_arg", "uso: script.send_event <target> <event>");
  if (ev->empty() || ev->size() > 64) return fail("bad_arg", "event: de 1 a 64 letras");
  if (!ed.playing) return fail("denied", "so durante o Play");
  std::string to = *tg;
  if (to != "*" && to.rfind("tag:", 0) != 0) {
    tool::Entity e{};
    std::string err;
    if (!resolveTarget(ed, to, e, err)) return fail("not_found", err);
    to = entityName(ed.scene.world(), e);
  }
  ed.sendEvent(to, *ev);
  return okText("script.send_event: " + *ev + " -> " + to, "{\"target\":" + q(to) + ",\"event\":" + q(*ev) + "}");
}

}  // namespace

void ConsoleHost::registerScriptCommands() {
  const Arg tg{"target", true, "nome ou indice do objeto"};
  reg_.add(Command{"script.list", "script", "scripts do projeto e objetos que usam cada um", Perm::Read, {}, [this](const Parsed&) { return scriptList(ed_); }});
  reg_.add(Command{"script.attach", "script", "liga um script ao objeto: target [path]; sem path, cria um script novo", Perm::Edit,
                   {tg, Arg{"path", false, "Assets/.../Nome.tool.cpp"}},
                   [this](const Parsed& p) {
                     bool created = false;
                     std::string rel;
                     Result r = scriptAttach(ed_, p, created, rel);
                     if (r.ok && created) (void)fileChanged(rel, "create");
                     return r;
                   },
                   [this](const Parsed& p) -> std::string {
                     tool::Entity e{};
                     Result bad;
                     if (!target(ed_, p, e, bad)) return {};
                     const std::string now = scriptOf(ed_, e);
                     const std::string* path = arg(p, {"target", "path"}, "path");
                     return now.empty() || (path && *path == now) ? std::string() : "O objeto ja usa " + now + ". Trocar o script?";
                   }});
  reg_.add(Command{"script.detach", "script", "tira o script do objeto; o arquivo continua no projeto", Perm::Edit, {tg}, [this](const Parsed& p) { return scriptDetach(ed_, p); }});
  reg_.add(Command{"script.set_enabled", "script", "liga ou desliga o script do objeto: target enabled=0|1", Perm::Edit, {tg, Arg{"enabled", true, "0 ou 1"}},
                   [this](const Parsed& p) { return scriptEnable(ed_, p); }});
  reg_.add(Command{"script.check", "script", "compila um script e devolve os erros, sem travar o editor: nome do objeto ou caminho", Perm::Edit,
                   {Arg{"target", true, "objeto com script, ou Assets/.../Nome.tool.cpp"}},
                   [this](const Parsed& p) -> Result {
    std::string rel = *arg(p, {"target"}, "target");
    if (rel.rfind("Assets/", 0) != 0) {
      Result bad;
      tool::Entity e{};
      if (!target(ed_, p, e, bad)) return bad;
      rel = scriptOf(ed_, e);
      if (rel.empty()) return fail("not_found", "o objeto nao tem script");
    }
    std::string source;
    if (!readScript(ed_.project, rel, source)) return fail("not_found", "script nao encontrado em Assets/: " + rel);
    ScriptCheckJob job;
    job.execKey = "script#" + std::to_string(nextCheckId_++);
    job.path = rel;
    job.summary = "script.check " + rel;
    Result r = okText(job.summary);
    r.deferKey = job.execKey;
    scriptJobs_.start(std::move(job), std::move(source));
    return r;
  }});
  reg_.add(Command{"script.vars.get", "script", "variaveis //[visible] do script do objeto e seus valores", Perm::Read, {tg}, [this](const Parsed& p) { return varsGet(ed_, p); }});
  reg_.add(Command{"script.vars.set", "script", "muda uma variavel //[visible]: target var value", Perm::Edit,
                   {tg, Arg{"var", true, "nome da variavel"}, Arg{"value", true, "numero, true/false, texto ou #RRGGBB"}}, [this](const Parsed& p) { return varsSet(ed_, p); }});
  reg_.add(Command{"script.send_event", "script", "manda um evento aos scripts durante o Play: target event; target aceita tag:nome e *", Perm::Edit,
                   {Arg{"target", true, "objeto, tag:nome ou *"}, Arg{"event", true, "nome do evento"}}, [this](const Parsed& p) { return sendEventCmd(ed_, p); }});
}

}  // namespace editor
