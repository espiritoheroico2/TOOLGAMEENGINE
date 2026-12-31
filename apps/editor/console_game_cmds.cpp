// Comandos do console para testar o jogo sem teclado e contar o que cada parte tem para fazer (processo 124).
#include "console_commands.hpp"

#include "play_detail.hpp"

#include <SDL3/SDL_keyboard.h>

namespace editor {

using console_cmd::Arg;
using console_cmd::Command;
using console_cmd::Parsed;
using console_cmd::Perm;
using console_cmd::Result;

namespace {

constexpr double kMaxHoldSec = 60.0;

// Numero opcional de um comando: vazio = fica como esta.
bool readNumber(const Parsed& p, std::initializer_list<const char*> names, const char* name, double lo, double hi, double& out) {
  const std::string* s = console_detail::arg(p, names, name);
  if (!s) return true;
  char* end = nullptr;
  const double v = std::strtod(s->c_str(), &end);
  if (s->empty() || *end != '\0' || !(v >= lo && v <= hi)) return false;
  out = v;
  return true;
}

std::string countsJson(Editor& ed) {
  const auto& st = ed.play.world.stats;
  const auto& d = ed.play.detail;
  std::string j = "{";
  const auto add = [&](const char* name, long long v) { j += std::string(j.size() > 1 ? "," : "") + "\"" + name + "\":" + std::to_string(v); };
  add("bodies", st.bodies); add("awake", st.awake); add("contacts", st.contacts); add("joints", st.joints);
  add("physSteps", st.steps); add("ragdolls", static_cast<long long>(ed.play.links.ragdolls.size()));
  add("projectiles", static_cast<long long>(ed.play.projectiles.alive()));
  add("voices", ed.audio.activeVoices());
  add("scripts", static_cast<long long>(ed.scriptHost.instances().size()));
  add("scriptsRun", d.scriptsRun); add("scriptsSkipped", d.scriptsSkipped);
  add("detailNear", d.count[0]); add("detailMedium", d.count[1]); add("detailFar", d.count[2]);
  return j + "}";
}

using console_cmd::fail; using console_cmd::okText;

Result pressKey(Editor& ed, const Parsed& p) {
  const std::initializer_list<const char*> names{"key", "seconds"};
  const std::string* key = console_detail::arg(p, names, "key");
  double sec = 0.1;
  if (!key || key->empty()) return fail("missing_arg", "uso: input.key <tecla> [segundos]");
  if (!readNumber(p, names, "seconds", 0.0, kMaxHoldSec, sec)) return fail("bad_arg", "seconds: numero de 0 a 60");
  if (!ed.playing) return fail("not_playing", "input.key: so com o Play ligado");
  const SDL_Scancode code = SDL_GetScancodeFromName(key->c_str());
  if (code == SDL_SCANCODE_UNKNOWN) return fail("bad_arg", "input.key: tecla desconhecida: " + *key);
  ed.play.test.held.push_back({false, static_cast<int>(code), ed.playSec + sec});
  ed.requestFrame();
  return okText("input.key: " + *key, "{\"key\":" + console_detail::q(*key) + ",\"seconds\":" + console_detail::jn(sec, 2) + "}");
}

Result pressMouse(Editor& ed, const Parsed& p) {
  const std::initializer_list<const char*> names{"button", "seconds", "dx", "dy"};
  double sec = 0.1, dx = 0.0, dy = 0.0;
  if (!readNumber(p, names, "seconds", 0.0, kMaxHoldSec, sec)) return fail("bad_arg", "seconds: numero de 0 a 60");
  if (!readNumber(p, names, "dx", -1e4, 1e4, dx) || !readNumber(p, names, "dy", -1e4, 1e4, dy)) return fail("bad_arg", "dx, dy: numero de -10000 a 10000");
  if (!ed.playing) return fail("not_playing", "input.mouse: so com o Play ligado");
  if (const std::string* b = console_detail::arg(p, names, "button"); b && !b->empty()) {
    const int code = *b == "left" ? 0 : *b == "middle" ? 1 : *b == "right" ? 2 : -1;
    if (code < 0) return fail("bad_arg", "button: left, middle ou right");
    ed.play.test.held.push_back({true, code, ed.playSec + sec});
  }
  ed.play.test.mouseDx += static_cast<float>(dx);
  ed.play.test.mouseDy += static_cast<float>(dy);
  ed.requestFrame();
  return okText("input.mouse: ok", "{\"ok\":true}");
}

}  // namespace

void ConsoleHost::registerGameCommands() {
  using namespace console_cmd;
  reg_.add(Command{"perf.counts", "perf", "quanto trabalho ha neste quadro do Play: corpos, acordados, contatos, juntas, bonecos, tiros, vozes, scripts chamados e pulados, objetos em cada nivel de detalhe",
                   Perm::Read, {}, [this](const Parsed&) -> Result {
    const std::string j = countsJson(ed_);
    return okText(j, j);
  }});

  reg_.add(Command{"input.key", "input", "aperta uma tecla do jogo por alguns segundos (so no Play); solta sozinha", Perm::Edit,
                   {Arg{"key", true, "nome da tecla: W, Space, Left Shift, 1..."}, Arg{"seconds", false, "0..60 (padrao 0.1)"}},
                   [this](const Parsed& p) { return pressKey(ed_, p); }});

  reg_.add(Command{"input.mouse", "input", "aperta um botao do mouse e move a mira no jogo (so no Play)", Perm::Edit,
                   {Arg{"button", false, "left, middle ou right; vazio = so mover"}, Arg{"seconds", false, "0..60 (padrao 0.1)"},
                    Arg{"dx", false, "pixels na horizontal"}, Arg{"dy", false, "pixels na vertical"}},
                   [this](const Parsed& p) { return pressMouse(ed_, p); }});
}

}  // namespace editor
