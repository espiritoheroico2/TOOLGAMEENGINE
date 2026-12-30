// Vigia da pasta do projeto (project_watch.hpp): abrir e trocar de projeto avisam Opened (e nele que os scripts da
// cena compilam); mudanca no disco avisa Changed. Sem janela. Roda como Editor.ProjectWatch.
#include "project_watch.hpp"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <thread>

using editor::WatchEvent;

static int g_fail = 0;
static void check(bool ok, const char* what) {
  if (!ok) { std::printf("FALHOU: %s\n", what); ++g_fail; }
}

int main() {
  namespace fs = std::filesystem;
  const fs::path base = fs::temp_directory_path() / "tool_project_watch_test";
  fs::remove_all(base);
  fs::create_directories(base / "a");
  fs::create_directories(base / "b");
  {
    editor::ProjectWatch watch;
    check(watch.poll(base / "a") == WatchEvent::Opened, "first poll reports the opened project");
    check(watch.poll(base / "a") == WatchEvent::None, "same project, nothing changed");
#ifdef _WIN32
    std::ofstream(base / "a" / "new.txt") << "x";
    WatchEvent ev = WatchEvent::None;
    for (int i = 0; i < 200 && ev == WatchEvent::None; ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      ev = watch.poll(base / "a");
    }
    check(ev == WatchEvent::Changed, "a new file is a change, not an opening");
#endif
    check(watch.poll(base / "b") == WatchEvent::Opened, "switching project reports the new one");
  }   // o vigia solta a pasta antes de apagar
  fs::remove_all(base);
  if (g_fail == 0) std::printf("OK: project_watch\n");
  return g_fail == 0 ? 0 : 1;
}
