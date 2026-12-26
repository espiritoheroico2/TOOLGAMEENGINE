// Parar um script preso sem derrubar quem o chamou (BUG-018): 100 vezes seguidas, em cada funcao que a engine chama.
#include "../script_host.hpp"

#include <atomic>
#include <cstdio>
#include <memory>

using namespace std::chrono_literals;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { ++fails; std::printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)

namespace {

// `hang` escolhe a funcao que trava; o corpo e o laco. O resto do script so conta.
std::string source(const char* hang, const char* loop) {
  std::string s = "#include \"tool/core/native_script_api.hpp\"\n#include <string>\n#include <vector>\nstatic volatile int spin = 0;\n";
  const char* fns[][2] = {{"Start", "ToolScriptCtx* ctx"}, {"Update", "ToolScriptCtx* ctx, float"}, {"OnEvent", "ToolScriptCtx* ctx, const char*"},
                          {"Cleanup", "ToolScriptCtx* ctx"}};
  for (const auto& f : fns)
    s += std::string("extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_") + f[0] + "(" + f[1] + ") {\n  (void)ctx;\n" +
         (std::string(f[0]) == hang ? loop : "") + "\n}\n";
  return s;
}

const char* kSpin = "  for (;;) ++spin;";
const char* kEngine = "  for (;;) { ctx->pos[0] += ctx->keyDown(ctx->host, \"W\") ? 1.0f : 0.5f; }";
const char* kAlloc = "  for (;;) { std::vector<std::string> v; for (int i = 0; i < 50; ++i) v.push_back(std::string(100, 'a')); spin += (int)v.size(); }";

}  // namespace

int main() {
  std::atomic<int> stopped{0}, refused{0};
  editor::ScriptWatchdog dog(20ms, [&](const editor::ScriptWatchdog::Hang& h) { ++(h.stop() ? stopped : refused); });
  dog.start("", {});

  int want = 0;
  const auto run = [&](const char* fn, const char* loop, int times) {
    editor::ScriptHost host;
    host.watchdog = &dog;
    editor::ScriptHost::Entry a, b, good;
    a.name = "Preso"; a.path = "preso"; a.source = source(fn, loop); a.entity = 1;
    b = a; b.name = "MesmoArquivo"; b.entity = 2;
    good.name = "Bom"; good.path = "bom"; good.source = source("nenhuma", ""); good.entity = 3;
    host.open({a, b, good});
    CHECK(host.instances().size() == 3);
    if (host.instances().size() != 3) return;
    auto& in = *host.instances()[0];
    CHECK(!in.failed);
    if (in.failed) { std::printf("%s\n", in.error.c_str()); return; }
    const std::string f = fn;
    if (f == "Cleanup") { host.callStart(in); ++want; return; }   // o destrutor do host chama o Cleanup
    for (int i = 0; i < times; ++i) {
      for (auto& other : host.instances()) other->failed = false;
      const bool back = f == "Start" ? host.callStart(in) : f == "Update" ? host.callUpdate(in, 0.016f) : host.callEvent(in, "e");
      ++want;
      CHECK(!back && in.failed && host.instances()[1]->failed);   // o outro objeto com o mesmo arquivo tambem para
      CHECK(host.callUpdate(*host.instances()[2], 0.016f));       // o script bom continua
      auto p = std::make_unique<std::string>(1000, 'x');          // o alocador do editor continua inteiro
      CHECK(p->size() == 1000);
    }
  };
  run("Update", kSpin, 40);
  run("Update", kEngine, 30);
  run("Update", kAlloc, 30);
  run("Start", kSpin, 1);
  run("OnEvent", kEngine, 1);
  run("Cleanup", kSpin, 1);

  dog.stop();
  std::printf("paradas %d de %d, recusadas %d\n", stopped.load(), want, refused.load());
  CHECK(stopped == want && refused == 0);
  std::printf("%s (%d falha(s))\n", fails ? "FALHOU" : "TODOS OS TESTES PASSARAM", fails);
  return fails ? 1 : 0;
}
