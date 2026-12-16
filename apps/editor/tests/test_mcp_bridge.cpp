// Testes sem janela e sem pipe: ponte MCP (mcp_bridge.hpp) - handshake, tools/list, tools/call -> comando do console,
// leitura da resposta do console e erros JSON-RPC.
#include "mcp_bridge.hpp"

#include <cstdio>
#include <string>

namespace {
int gFailures = 0;
void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}
bool Contains(const std::string& s, const std::string& sub) { return s.find(sub) != std::string::npos; }
}  // namespace

int main() {
  namespace mb = editor::mcp_bridge;
  std::string lastCmd;
  std::string fakeReply = "{\"id\":1,\"ok\":true,\"code\":\"ok\",\"data\":\"3 comandos\"}";
  bool editorUp = true;
  const mb::Backend be = [&](const std::string& cmd, std::string& reply) {
    lastCmd = cmd;
    reply = editorUp ? fakeReply : std::string(mb::kNoEditorMsg);
    return editorUp;
  };

  {  // handshake
    const std::string r = mb::handleLine("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-03-26\",\"capabilities\":{}}}", be);
    Check(Contains(r, "\"id\":1") && Contains(r, "\"name\":\"ToolEngine\"") && Contains(r, "\"tools\":{}") && Contains(r, "2025-03-26"), "initialize: serverInfo, tools e versao ecoada");
    Check(mb::handleLine("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}", be).empty(), "notificacao nao responde");
  }
  {  // tools/list
    const std::string r = mb::handleLine("{\"jsonrpc\":\"2.0\",\"id\":\"a\",\"method\":\"tools/list\"}", be);
    Check(Contains(r, "\"id\":\"a\"") && Contains(r, "run_console_command") && Contains(r, "list_console_commands") && Contains(r, "inputSchema"), "tools/list: duas ferramentas e id string ecoado");
  }
  {  // tools/call -> comando
    const std::string r = mb::handleLine("{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/call\",\"params\":{\"name\":\"run_console_command\",\"arguments\":{\"cmd\":\"camera.orbit quadros=300\"}}}", be);
    Check(lastCmd == "camera.orbit quadros=300" && Contains(r, "3 comandos") && Contains(r, "\"isError\":false"), "run_console_command repassa o cmd e devolve data");
    mb::handleLine("{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"list_console_commands\"}}", be);
    Check(lastCmd == "help", "list_console_commands vira help");
  }
  {  // erro do console e editor ausente
    fakeReply = "{\"id\":4,\"ok\":false,\"code\":\"denied\",\"error\":\"token invalido\"}";
    const std::string r = mb::handleLine("{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"run_console_command\",\"arguments\":{\"cmd\":\"x\"}}}", be);
    Check(Contains(r, "[denied] token invalido") && Contains(r, "\"isError\":true"), "erro do console vira isError");
    editorUp = false;
    const std::string r2 = mb::handleLine("{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/call\",\"params\":{\"name\":\"run_console_command\",\"arguments\":{\"cmd\":\"x\"}}}", be);
    Check(Contains(r2, "editor nao esta rodando") && Contains(r2, "\"isError\":true") && Contains(r2, "\"result\""), "sem editor: erro de ferramenta claro");
  }
  {  // erros JSON-RPC
    Check(Contains(mb::handleLine("nao e json", be), "-32700"), "JSON invalido -32700");
    Check(Contains(mb::handleLine("{\"id\":6,\"method\":\"foo\"}", be), "-32601"), "metodo desconhecido -32601");
    Check(Contains(mb::handleLine("{\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"nada\"}}", be), "-32602"), "ferramenta desconhecida -32602");
    Check(Contains(mb::handleLine("{\"id\":8,\"method\":\"tools/call\",\"params\":{\"name\":\"run_console_command\",\"arguments\":{}}}", be), "-32602"), "cmd ausente -32602");
  }
  {  // pedido do console, resposta e sessao
    const std::string req = mb::buildRequest(9, "tok", "echo \"oi\"");
    const auto parsed = editor::console_proto::parseRequest(req);
    Check(parsed.error.empty() && parsed.id && *parsed.id == 9 && parsed.token == "tok" && parsed.cmd == "echo \"oi\"", "buildRequest e aceito por console_proto");
    Check(mb::buildRequest(1, "t", std::string(5000, 'a')).empty(), "pedido acima de 4096 bytes recusado");
    const mb::Reply ok = mb::parseReply("{\"id\":1,\"ok\":true,\"code\":\"ok\",\"data\":{\"n\":2}}");
    Check(ok.ok && ok.text == "{\"n\":2}", "data objeto volta como JSON");
    const auto s = mb::parseSession("{\"pid\":12,\"pipe\":\"\\\\\\\\.\\\\pipe\\\\toolengine-12\",\"token\":\"abc\",\"project\":\"C:\\\\p\"}");
    Check(s && s->pipe == "\\\\.\\pipe\\toolengine-12" && s->token == "abc" && s->project == "C:\\p", "parseSession le pipe/token/project");
  }

  std::printf("%s\n", gFailures == 0 ? "todos os testes passaram" : "HA FALHAS");
  return gFailures == 0 ? 0 : 1;
}
