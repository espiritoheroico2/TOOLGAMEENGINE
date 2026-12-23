// Autoteste do editor: monta o projeto temporario, roda as partes em ordem e conta o resultado.
#include "selftest_context.hpp"
#include <algorithm>
#include <iterator>
#include <string_view>

namespace editor {

std::function<void(Editor&, const SelfTestCheck&)>& selfTestExtra() {
  static std::function<void(Editor&, const SelfTestCheck&)> f;
  return f;
}

// Filtro por substring (sem diferenciar maiusculas/minusculas) usado por --selftest-filter.
static bool matchesSelfTestFilter(const char* what, std::string_view filter) {
  if (filter.empty()) return true;
  if (!what) return false;
  const std::string_view hay(what);
  if (filter.size() > hay.size()) return false;
  auto lower = [](unsigned char c) -> unsigned char {
    return (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c + ('a' - 'A')) : c;
  };
  for (std::size_t i = 0; i + filter.size() <= hay.size(); ++i) {
    bool eq = true;
    for (std::size_t j = 0; j < filter.size(); ++j) {
      if (lower(static_cast<unsigned char>(hay[i + j])) != lower(static_cast<unsigned char>(filter[j]))) {
        eq = false;
        break;
      }
    }
    if (eq) return true;
  }
  return false;
}

int runSelfTest(const std::string& samplesDir, const std::string& filter, const std::string& suite) {
  static constexpr struct { const char* name; void (*run)(SelfTestContext&); } kSuites[] = {
    {"project", selfTestProject}, {"play", selfTestPlay}, {"world", selfTestWorld}, {"render", selfTestRender},
    {"light", selfTestLight}, {"rt", selfTestRt}, {"content", selfTestContent}};
  if (!suite.empty() && std::none_of(std::begin(kSuites), std::end(kSuites), [&](const auto& s) { return suite == s.name; })) {
    std::printf("editor selftest: suite \"%s\" nao existe. Suites:", suite.c_str());
    for (const auto& s : kSuites) std::printf(" %s", s.name);
    std::printf("\n");
    return 2;
  }
  int fails = 0, checks = 0, skipped = 0;
  auto check = [&](bool ok, const char* what) {
    if (!matchesSelfTestFilter(what, filter)) { ++skipped; return; }
    ++checks;
    if (!ok) { ++fails; std::printf("  FAIL: %s\n", what); } else std::printf("  ok:   %s\n", what);
    std::fflush(stdout);
  };
  tool::Logger::get().setSink([](tool::LogLevel, std::string_view) {});

  if (suite.empty() || suite == "project") { // janela de inicio: criar e abrir projeto (nome, autor, pasta)
    const fs::path base = fs::temp_directory_path() / "toolengine_selftest_newproj";
    std::error_code e2; fs::remove_all(base, e2);
    std::string err;
    const fs::path root = createProjectFolder("Teste", "Joao Vitor", base, err);
    check(!root.empty() && fs::exists(root / "project.json") && fs::is_directory(root / "Assets" / "Scripts") && fs::is_directory(root / "Scenes"),
          "new project: folder, project.json, Assets/Scripts and Scenes are created");
    check(!root.empty() && fs::is_directory(root / "Scripts"), "new project: the game's Scripts folder (EntityManagerScript.js) is created");
    ProjectSettings ps; Project pr; pr.root = root;
    check(ps.load(pr) && ps.projectName == "Teste" && ps.author == "Joao Vitor", "new project: name and author are saved in project.json");
    check(createProjectFolder("Teste", "x", base, err).empty() && !err.empty(), "new project: a folder that already has files is refused");
    check(createProjectFolder("../fora", "x", base, err).empty(), "new project: a name with '..' is refused");
    check(openProjectFolder(base / "nao-existe", err).empty(), "open project: a missing folder is refused");
    fs::remove_all(base, e2);
  }

  Editor ed;
  const fs::path tmp = fs::temp_directory_path() / ("toolengine_selftest" + suite);   // uma pasta por parte: podem rodar juntas
  std::error_code ec; fs::remove_all(tmp, ec);
  ed.project.root = tmp; ed.project.ensure();
  SelfTestContext t{ed, tmp, samplesDir, check};
  for (const auto& s : kSuites) if (suite.empty() || suite == s.name) s.run(t);

  fs::remove_all(tmp, ec);
  tool::Logger::get().setSink(nullptr);
  if (checks == 0) { std::printf("editor selftest: nenhuma verificacao rodou\n"); return 2; }
  if (filter.empty()) {
    std::printf("editor selftest%s%s: %d checks, %d failed\n", suite.empty() ? "" : " ", suite.c_str(), checks, fails);
  } else {
    std::printf("editor selftest: %d checks, %d failed (%d skipped by filter \"%s\")\n",
                checks, fails, skipped, filter.c_str());
  }
  return fails ? 1 : 0;
}

} // namespace editor
