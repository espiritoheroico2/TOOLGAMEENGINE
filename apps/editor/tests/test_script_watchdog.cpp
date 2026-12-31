// Vigia de script preso: avisa uma vez, com o nome certo e a cena salva; nao avisa script lento que cabe no limite.
#include "../script_watchdog.hpp"

#include <atomic>
#include <cstdio>
#include <iterator>

using namespace std::chrono_literals;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { ++fails; std::printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)

int main() {
  const auto dir = std::filesystem::temp_directory_path() / "tool_script_watchdog_test";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::atomic<int> hangs{0};
  editor::ScriptWatchdog::Hang last;
  editor::ScriptWatchdog w(200ms, [&](const editor::ScriptWatchdog::Hang& h) { last = h; ++hangs; });

  { editor::ScriptWatchdog::Call c(&w, "sem_play"); std::this_thread::sleep_for(300ms); }
  CHECK(hangs == 0);

  w.start("{\"cena\":1}", dir / "sub" / "Main.recovery.json");
  for (int i = 0; i < 20; ++i) { editor::ScriptWatchdog::Call c(&w, "rapido"); std::this_thread::sleep_for(20ms); }   // 400 ms no total, nenhuma presa
  CHECK(hangs == 0);

  { editor::ScriptWatchdog::Call c(&w, "preso.tool.cpp"); std::this_thread::sleep_for(800ms); }
  w.stop();   // junta a thread: `last` pode ser lido
  CHECK(hangs == 1);
  CHECK(last.script == "preso.tool.cpp");
  std::ifstream f(last.saved, std::ios::binary);
  CHECK(std::string(std::istreambuf_iterator<char>(f), {}) == "{\"cena\":1}");
  f.close();

  // Quem escolheu esperar e avisado de novo enquanto a MESMA chamada continuar presa.
  hangs = 0;
  w.start("x", dir / "de_novo.json");
  { editor::ScriptWatchdog::Call c(&w, "preso"); std::this_thread::sleep_for(200ms * (editor::ScriptWatchdog::kRepeat + 3)); }
  w.stop();
  CHECK(hangs == 2);
  hangs = 1;

  // Script que chama outro: a volta do de dentro nao pode tirar a vigia do de fora.
  hangs = 0;
  w.start("x", dir / "aninhado.json");
  {
    editor::ScriptWatchdog::Call outer(&w, "de_fora");
    { editor::ScriptWatchdog::Call inner(&w, "de_dentro"); }
    std::this_thread::sleep_for(600ms);
  }
  w.stop();
  CHECK(hangs == 1);
  CHECK(last.script == "de_fora");
  hangs = 1;

  // Pasta impossivel (o pai e um arquivo): avisa do mesmo jeito, sem dizer que salvou.
  w.start("x", dir / "sub" / "Main.recovery.json" / "nao" / "da.json");
  { editor::ScriptWatchdog::Call c(&w, "b"); std::this_thread::sleep_for(500ms); }
  w.stop();
  CHECK(hangs == 2);
  CHECK(last.saved.empty());

  std::filesystem::remove_all(dir, ec);
  std::printf("%s (%d falha(s))\n", fails ? "FALHOU" : "TODOS OS TESTES PASSARAM", fails);
  return fails ? 1 : 0;
}
