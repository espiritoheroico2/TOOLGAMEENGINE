// Testes de unidade da geracao de JSON da janela MCP Server (mcp_panel.hpp), sem janela SDL.
// Valida: JSON valido via tool::Json::parse, barras/aspas escapadas, ausencia de token e lista de ferramentas.
#include "mcp_panel.hpp"
#include "tool/core/json.hpp"

#include <cstdio>
#include <string>

namespace {
int gFailures = 0;
void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}
}  // namespace

int main() {
  namespace mp = editor::mcp_panel;

  const std::string exe = R"(C:\Program Files\ToolEngine\ToolEditor.exe)";
  const std::string proj = R"(C:\Users\dev\My "Game"\Project)";
  const std::string jsonText = mp::buildMcpConfigJson(exe, proj);

  Check(jsonText.find("\\\\") != std::string::npos, "barras invertidas escapadas no JSON");
  Check(jsonText.find("token") == std::string::npos, "JSON de configuracao nao contem token");

  const auto parsed = tool::Json::parse(jsonText);
  Check(parsed.has_value(), "JSON valido via tool::Json::parse");
  if (parsed) {
    const auto& srv = (*parsed)["mcpServers"]["toolengine"];
    Check(srv["command"].asString() == exe, "command preserva caminho Windows com barras");
    const auto& args = srv["args"].items();
    Check(args.size() == 3 && args[0].asString() == "--mcp" && args[1].asString() == "--project" &&
              args[2].asString() == proj,
          "args contem --mcp, --project e caminho do projeto");
  }

  const auto& tools = mp::exposedTools();
  Check(tools.size() == 2 && std::string(tools[0].name) == "run_console_command" &&
            std::string(tools[1].name) == "list_console_commands",
        "exposedTools espelha run_console_command e list_console_commands");

  std::printf("%s\n", gFailures == 0 ? "todos os testes passaram" : "HA FALHAS");
  return gFailures == 0 ? 0 : 1;
}
