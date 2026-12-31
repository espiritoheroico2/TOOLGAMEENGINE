// Compilar scripts: juntos, o mesmo so uma vez, erro com a linha certa, e as DLLs do jogo exportado sem compilador.
#include "../script_compiler.hpp"

#include <chrono>
#include <cstdio>

namespace nsd = editor::native_script_detail;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { ++fails; std::printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)

static std::string script(int n, const std::string& extra = {}) {
  static const std::string run = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());   // nunca no cache
  return "#include \"tool/core/script.hpp\"\n// " + run + "\nstatic const int n = " + std::to_string(n) + ";\n" + extra +
         "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) { ctx->pos[0] += dt * n; }\n";
}

int main() {
  namespace fs = std::filesystem;
  using clock = std::chrono::steady_clock;
  std::error_code ec;
  const auto secs = [](clock::time_point t) { return std::chrono::duration<double>(clock::now() - t).count(); };
  fs::path dll, again;
  int line = 0;
  std::string err;

  auto t = clock::now();
  CHECK(nsd::compileCppToDll(script(0), dll, line, err));
  if (!err.empty()) std::printf("%s\n", err.c_str());
  std::printf("primeiro script (com o ambiente): %.2f s\n", secs(t));

  std::vector<std::string> seven;
  for (int i = 1; i <= 7; ++i) seven.push_back(script(i));
  seven.push_back(script(1));   // repetido: a mesma DLL
  t = clock::now();
  nsd::compileMany(seven);
  std::printf("7 scripts novos: %.2f s\n", secs(t));
  t = clock::now();
  for (const std::string& s : seven) CHECK(nsd::compileCppToDll(s, dll, line, err));
  CHECK(secs(t) < 0.5);   // todos ja estavam prontos
  CHECK(!fs::exists(fs::path(dll).replace_extension(".cpp"), ec) && !fs::exists(fs::path(dll).replace_extension(".tmp.obj"), ec));   // sem sobras

  CHECK(!nsd::compileCppToDll(script(8, "int x = nao_existe;\n"), dll, line, err));
  CHECK(line == 4 && err.find("nao_existe") != std::string::npos);

  const fs::path game = fs::temp_directory_path() / "tool_script_compiler_test";
  fs::remove_all(game, ec);
  CHECK(nsd::packScripts({seven[0], seven[1]}, game, err));
  CHECK(!nsd::packScripts({script(9, "erro\n")}, game, err) && err.find("does not compile") != std::string::npos);
  nsd::shippedScripts() = game;
  CHECK(nsd::compileCppToDll(seven[0], again, line, err) && again.parent_path() == game);
  nsd::shippedScripts().clear();
  fs::remove_all(game, ec);

  // Cabecalho novo dentro de tool/core muda a chave do cache: sem isto o script rodava com a DLL velha.
  const fs::path inc = fs::temp_directory_path() / "tool_script_headers_test";
  fs::remove_all(inc, ec);
  fs::create_directories(inc / "tool" / "core" / "easy", ec);
  std::ofstream(inc / "tool" / "core" / "script.hpp") << "a";
  const std::string one = nsd::scriptHeadersText(inc);
  std::ofstream(inc / "tool" / "core" / "easy" / "time.hpp") << "b";
  const std::string two = nsd::scriptHeadersText(inc);
  CHECK(!one.empty() && one != two && two == nsd::scriptHeadersText(inc));
  fs::remove_all(inc, ec);

  std::printf("%s (%d falha(s))\n", fails ? "FALHOU" : "TODOS OS TESTES PASSARAM", fails);
  return fails ? 1 : 0;
}
