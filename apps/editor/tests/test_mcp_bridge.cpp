// Testes sem janela e sem pipe: ponte MCP (mcp_bridge.hpp) - handshake, tools/list, tools/call -> comando do console,
// leitura da resposta do console e erros JSON-RPC.
#include "mcp_bridge.hpp"

#include <cstdio>
#include <string>
#include <thread>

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
    Check(Contains(r, "\"id\":\"a\"") && Contains(r, "run_console_command") && Contains(r, "list_console_commands") &&
              Contains(r, "project_list_files") && Contains(r, "project_read_file") &&
              Contains(r, "project_create_file") && Contains(r, "project_edit_file") &&
              Contains(r, "project_rename_file") && Contains(r, "project_trash_file") && Contains(r, "inputSchema"),
          "tools/list: 8 ferramentas e id string ecoado");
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
  {  // project_edit_file com payload multilinha > 4 KB, aspas e barras; round-trip com console_proto
    editorUp = true;
    fakeReply = "{\"id\":20,\"ok\":true,\"code\":\"ok\",\"data\":{\"path\":\"Assets/Scripts/A.tool.cpp\",\"replacements\":1}}";
    std::string bigNew;
    for (int i = 0; i < 200; ++i) bigNew += "auto s = \\\"oi\\\\n\\\";\\n";
    const std::string call =
        "{\"jsonrpc\":\"2.0\",\"id\":20,\"method\":\"tools/call\",\"params\":{\"name\":\"project_edit_file\","
        "\"arguments\":{\"path\":\"Assets/Scripts/A.tool.cpp\",\"oldText\":\"old\",\"newText\":\"" + bigNew + "\"}}}";
    Check(call.size() > 4096, "chamada project_edit_file > 4 KB");
    const std::string resp = mb::handleLine(call, be);
    Check(Contains(resp, "\"isError\":false") && Contains(resp, "Assets/Scripts/A.tool.cpp"),
          "project_edit_file devolve resultado ok");
    Check(lastCmd.rfind("{\"tool\":\"project_edit_file\",\"args\":", 0) == 0, "frame repassado com tool e args");

    const mb::ToolCall tc = mb::mapToolCall("project_edit_file",
        "{\"name\":\"project_edit_file\",\"arguments\":{\"path\":\"Assets/Scripts/A.tool.cpp\",\"oldText\":\"old\",\"newText\":\"" + bigNew + "\"}}");
    Check(tc.ok && tc.tool == "project_edit_file", "mapToolCall monta tool/args");
    const std::string frame = mb::buildToolRequest(20, "tok", tc.tool, tc.argsJson);
    Check(frame.size() > 4096, "buildToolRequest aceita > 4096 bytes");
    const auto parsed = editor::console_proto::parseRequest(frame);
    Check(parsed.error.empty() && parsed.tool == "project_edit_file" && Contains(parsed.argsJson, "Assets/Scripts/A.tool.cpp"),
          "buildToolRequest e aceito por console_proto::parseRequest");

    // Validacao de argumentos obrigatorios nas ferramentas de arquivo
    Check(Contains(mb::handleLine("{\"id\":21,\"method\":\"tools/call\",\"params\":{\"name\":\"project_read_file\",\"arguments\":{}}}", be), "-32602"),
          "project_read_file sem path -> -32602");
    Check(Contains(mb::handleLine("{\"id\":22,\"method\":\"tools/call\",\"params\":{\"name\":\"project_edit_file\",\"arguments\":{\"path\":\"a\",\"oldText\":\"\"}}}", be), "-32602"),
          "project_edit_file sem newText/oldText vazio -> -32602");
    Check(Contains(mb::handleLine("{\"id\":23,\"method\":\"tools/call\",\"params\":{\"name\":\"project_list_files\"}}", be), "\"isError\":false"),
          "project_list_files sem arguments passa");
  }

#if defined(_WIN32)
  {   // Editor preso: aceita a conexao e nunca responde. A ponte tem de voltar no prazo, e dizer que foi prazo.
    const std::string pipe = "\\\\.\\pipe\\tool_mcp_bridge_test_" + std::to_string(GetCurrentProcessId());
    HANDLE srv = CreateNamedPipeA(pipe.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE, 1, 4096, 4096, 0, nullptr);
    std::string reply;
    const ULONGLONG t0 = GetTickCount64();
    Check(mb::pipeRoundTrip({pipe, "tok", ""}, "{}", reply, 300) == mb::PipeResult::TimedOut, "servidor mudo -> TimedOut");
    Check(GetTickCount64() - t0 < 5000, "servidor mudo nao prende a ponte");
    CloseHandle(srv);
    Check(mb::pipeRoundTrip({pipe, "tok", ""}, "{}", reply, 300) == mb::PipeResult::NoEditor, "sem servidor -> NoEditor");
    {   // Outro cliente em atendimento (instancia unica): ocupado nao e "editor fechado".
      srv = CreateNamedPipeA(pipe.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE, 1, 4096, 4096, 0, nullptr);
      const HANDLE other = CreateFileA(pipe.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
      Check(other != INVALID_HANDLE_VALUE && mb::pipeRoundTrip({pipe, "tok", ""}, "{}", reply, 300) == mb::PipeResult::Busy, "canal ocupado -> Busy");
      CloseHandle(other);
      CloseHandle(srv);
    }
    {   // Troca de cliente: o pipe some por um instante e volta.
      std::thread late([&] { Sleep(40); srv = CreateNamedPipeA(pipe.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE, 1, 4096, 4096, 0, nullptr); });
      Check(mb::pipeRoundTrip({pipe, "tok", ""}, "{}", reply, 400) == mb::PipeResult::TimedOut, "pipe recriado entre clientes -> conecta");
      late.join();
      CloseHandle(srv);
    }
    Check(mb::processAlive(GetCurrentProcessId()) && !mb::processAlive(0x7FFFFFF0), "sessao de processo morto e reconhecida");
    // Servidor que responde: a leitura em duas partes tambem funciona.
    srv = CreateNamedPipeA(pipe.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE, 1, 4096, 4096, 0, nullptr);
    std::thread th([srv] {
      ConnectNamedPipe(srv, nullptr);
      char b[64]; DWORD n = 0;
      ReadFile(srv, b, sizeof b, &n, nullptr);
      WriteFile(srv, "{\"ok\":", 6, &n, nullptr);
      Sleep(50);
      WriteFile(srv, "true}\n", 6, &n, nullptr);
      FlushFileBuffers(srv);
    });
    Check(mb::pipeRoundTrip({pipe, "tok", ""}, "{}", reply, 5000) == mb::PipeResult::Ok && reply == "{\"ok\":true}", "resposta em duas partes");
    th.join();
    CloseHandle(srv);
  }
#endif

  std::printf("%s\n", gFailures == 0 ? "todos os testes passaram" : "HA FALHAS");
  return gFailures == 0 ? 0 : 1;
}
