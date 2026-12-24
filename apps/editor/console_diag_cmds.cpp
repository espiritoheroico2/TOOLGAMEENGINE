// Comandos para quem opera o editor de fora: ler o Console, saber o estado do canal, pausar o Play e capturar a janela.
#include "console_commands.hpp"
#include "console_scene_util.hpp"
#include "ui_screenshot.hpp"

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

const char* levelName(tool::LogLevel l) {
  switch (l) {
    case tool::LogLevel::Error: return "error";
    case tool::LogLevel::Warn: return "warn";
    case tool::LogLevel::Info: return "info";
    case tool::LogLevel::Trace: break;
  }
  return "trace";
}

Result consoleTail(const Editor& ed, const Parsed& p) {
  long long count = 50;
  if (const std::string* c = arg(p, {"count", "level"}, "count")) if (!parseInt(*c, count) || count < 1 || count > 500) return fail("bad_arg", "count: inteiro de 1 a 500");
  tool::LogLevel least = tool::LogLevel::Trace;
  if (const std::string* l = arg(p, {"count", "level"}, "level")) {
    const std::string v = lower(trim(*l));
    if (v == "info") least = tool::LogLevel::Info;
    else if (v == "warn") least = tool::LogLevel::Warn;
    else if (v == "error") least = tool::LogLevel::Error;
    else if (v != "all") return fail("bad_arg", "level: all, info, warn ou error");
  }
  std::size_t total = 0;
  std::vector<const std::pair<tool::LogLevel, std::string>*> picked;
  for (auto it = ed.console.rbegin(); it != ed.console.rend(); ++it) {
    if (it->first < least) continue;
    ++total;
    if (static_cast<long long>(picked.size()) < count) picked.push_back(&*it);
  }
  std::string out, text;
  for (auto it = picked.rbegin(); it != picked.rend(); ++it) {   // da mais antiga para a mais nova
    out += std::string(out.empty() ? "" : ",") + "{\"level\":\"" + levelName((*it)->first) + "\",\"msg\":" + q((*it)->second) + "}";
  }
  return okText("console.tail: " + std::to_string(picked.size()) + " de " + std::to_string(total), std::string("{\"total\":") + std::to_string(total) + ",\"entries\":[" + out + "]}");
}

Result playPause(Editor& ed, const Parsed& p) {
  bool on = true;
  if (const std::string* v = arg(p, {"paused"}, "paused")) if (!parseBool01(*v, on)) return fail("bad_arg", "paused: 0 ou 1");
  if (!ed.playing) return fail("denied", "so durante o Play");
  ed.paused = on;
  ed.requestFrame();
  return okText(on ? "play.pause: pausado" : "play.pause: continua", std::string("{\"paused\":") + jb(on) + "}");
}

}  // namespace

void ConsoleHost::registerDiagCommands() {
  reg_.add(Command{"console.tail", "console", "ultimas linhas do Console: [count=50] [level=all|info|warn|error] (warn inclui error)", Perm::Read,
                   {Arg{"count", false, "1 a 500"}, Arg{"level", false, "nivel minimo"}}, [this](const Parsed& p) { return consoleTail(ed_, p); }});
  reg_.add(Command{"mcp.status", "console", "estado do canal externo: ligado, somente leitura, confirmacoes esperando", Perm::Read, {}, [this](const Parsed&) {
    return okText(std::string("mcp.status: ") + (server_.running() ? "ligado" : "desligado"),
                  std::string("{\"running\":") + jb(server_.running()) + ",\"readOnly\":" + jb(ed_.mcpReadOnly) + ",\"pipe\":" + q(server_.running() ? server_.pipeName() : std::string()) +
                  ",\"auditLog\":" + q(audit_.path().generic_string()) + ",\"pendingConfirmations\":" + std::to_string(pendingConfirms_.size()) + "}");
  }});
  reg_.add(Command{"play.pause", "play", "pausa ou continua o Play: [paused=1|0]", Perm::Edit, {Arg{"paused", false, "1 pausa, 0 continua"}},
                   [this](const Parsed& p) { return playPause(ed_, p); }});
  reg_.add(Command{"view.screenshot", "view", "grava a janela do editor em Screenshots/<name>.png dentro do projeto (troca a captura de mesmo nome)", Perm::Edit,
                   {Arg{"name", false, "nome sem pasta nem extensao (padrao captura)"}},
                   [this](const Parsed& p) -> Result {
    const std::string* n = arg(p, {"name"}, "name");
    const std::string name = n ? *n : "captura";
    if (!safeName(name)) return fail("bad_arg", "name: so o nome, sem pasta");
    if (ed_.project.root.empty()) return fail("no_project", "nenhum projeto aberto");
    if (!shot::request().path.empty()) return fail("busy", "ja ha uma captura em andamento");
    const std::string rel = "Screenshots/" + name + ".png";
    std::error_code ec;
    fs::create_directories(ed_.project.root / "Screenshots", ec);
    if (ec) return fail("error", "nao foi possivel criar a pasta Screenshots");
    shot::request().path = ed_.project.root / rel;
    shot::request().done = [this, rel](bool ok, tool::u32 w, tool::u32 h) {
      shotDeadline_ = 0.0;
      exec_.resolveKey("shot", ok ? okText("view.screenshot: " + rel, "{\"path\":" + q(rel) + ",\"width\":" + std::to_string(w) + ",\"height\":" + std::to_string(h) + "}")
                                  : fail("error", "a captura falhou: " + rel));
    };
    shotDeadline_ = monoSec() + 10.0;
    ed_.requestViews();
    Result r = okText("view.screenshot: " + rel);
    r.deferKey = "shot";
    return r;
  }});
}

// Sem quadro novo (janela minimizada, sem interface), o pedido nao pode esperar para sempre.
void ConsoleHost::stepShot() {
  if (shotDeadline_ <= 0.0 || monoSec() < shotDeadline_) return;
  shotDeadline_ = 0.0;
  shot::request() = {};
  exec_.resolveKey("shot", console_cmd::fail("error", "a janela nao desenhou em 10 s (minimizada?)"));
}

}  // namespace editor
