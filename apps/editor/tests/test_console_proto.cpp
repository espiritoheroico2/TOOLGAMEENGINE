// Testes sem janela: protocolo do canal externo do Console (console_proto.hpp): leitura do pedido JSON,
// token certo/errado, limite de tentativas, tamanho de linha, escape e agregacao da auditoria.
#include "console_proto.hpp"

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
  namespace cp = editor::console_proto;

  {  // pedido valido
    const cp::Request r = cp::parseRequest("{\"id\":42,\"token\":\"abc\",\"cmd\":\"camera.orbit quadros=300\"}");
    Check(r.error.empty() && r.id && *r.id == 42 && r.token == "abc" && r.cmd == "camera.orbit quadros=300", "pedido valido");
  }
  {  // ordem das chaves, espacos, escapes e unicode
    const cp::Request r = cp::parseRequest("  { \"cmd\" : \"echo \\\"oi\\\" \\\\ \\n\\u0041\" , \"token\":\"t\", \"id\": -7 }  ");
    Check(r.error.empty() && r.id && *r.id == -7 && r.cmd == "echo \"oi\" \\ \nA", "chaves em outra ordem, escapes e \\u0041");
  }
  {  // id int64 grande
    const cp::Request r = cp::parseRequest("{\"id\":9223372036854775807,\"token\":\"t\",\"cmd\":\"x\"}");
    Check(r.error.empty() && r.id && *r.id == 9223372036854775807LL, "id int64 maximo");
  }
  {  // id invalido: texto, decimal, ausente, estouro
    Check(!cp::parseRequest("{\"id\":\"1\",\"token\":\"t\",\"cmd\":\"x\"}").error.empty(), "id string recusado");
    Check(!cp::parseRequest("{\"id\":1.5,\"token\":\"t\",\"cmd\":\"x\"}").error.empty(), "id decimal recusado");
    Check(!cp::parseRequest("{\"token\":\"t\",\"cmd\":\"x\"}").error.empty(), "id ausente recusado");
    Check(!cp::parseRequest("{\"id\":9223372036854775808,\"token\":\"t\",\"cmd\":\"x\"}").error.empty(), "id acima de int64 recusado");
  }
  {  // estrutura invalida
    Check(!cp::parseRequest("nao e json").error.empty(), "texto solto recusado");
    Check(!cp::parseRequest("{\"id\":1,\"token\":\"t\"}").error.empty(), "sem cmd recusado");
    Check(!cp::parseRequest("{\"id\":1,\"token\":\"t\",\"cmd\":5}").error.empty(), "cmd nao-string recusado");
    Check(!cp::parseRequest("{\"id\":1,\"token\":\"t\",\"cmd\":\"x\"} lixo").error.empty(), "lixo depois do objeto recusado");
    Check(!cp::parseRequest("{\"id\":1,\"token\":\"t\",\"cmd\":\"abc").error.empty(), "string sem fechar recusada");
    Check(!cp::parseRequest("").error.empty(), "linha vazia recusada");
  }
  {  // chaves desconhecidas sao ignoradas (inclusive aninhadas)
    const cp::Request r = cp::parseRequest("{\"x\":{\"a\":[1,2,{\"b\":\"}\"}]},\"id\":3,\"token\":\"t\",\"cmd\":\"echo\",\"y\":null,\"z\":true}");
    Check(r.error.empty() && r.id && *r.id == 3 && r.cmd == "echo", "chaves extras ignoradas");
  }

  {  // token em tempo constante: so igualdade exata
    Check(cp::tokenEquals("abc", "abc") && !cp::tokenEquals("abc", "abd") && !cp::tokenEquals("abc", "ab") && !cp::tokenEquals("", "x"),
          "tokenEquals");
  }

  {  // sessao: token certo enfileira
    cp::Session s("segredo");
    const cp::Decision d = s.onLine("{\"id\":1,\"token\":\"segredo\",\"cmd\":\"profiler.stats\"}");
    Check(d.kind == cp::Decision::Enqueue && d.id && *d.id == 1 && d.cmd == "profiler.stats", "token certo -> Enqueue");
  }
  {  // token errado: resposta denied com id, auditoria "denied", sem enfileirar
    cp::Session s("segredo");
    const cp::Decision d = s.onLine("{\"id\":9,\"token\":\"errado\",\"cmd\":\"play\"}");
    Check(d.kind == cp::Decision::Reply && d.auditCode == "denied" && d.reply ==
              "{\"id\":9,\"ok\":false,\"code\":\"denied\",\"error\":\"token invalido\"}",
          "token errado -> resposta denied exata");
    Check(d.countAsDenied, "token errado conta como recusa na auditoria");
  }
  {  // 5 tentativas erradas por conexao: na quinta responde e fecha; a certa depois nao salva
    cp::Session s("segredo");
    cp::Decision d;
    for (int i = 1; i <= 4; ++i) {
      d = s.onLine("{\"id\":1,\"token\":\"x\",\"cmd\":\"play\"}");
      Check(d.kind == cp::Decision::Reply, "tentativa errada antes do limite so responde");
    }
    d = s.onLine("{\"id\":1,\"token\":\"x\",\"cmd\":\"play\"}");
    Check(d.kind == cp::Decision::ReplyAndClose && Contains(d.reply, "denied"), "5a tentativa errada responde e desconecta");
    Check(s.closed(), "sessao marcada como fechada");
  }
  {  // acerto no meio nao zera o contador (anti-forca-bruta e por conexao)
    cp::Session s("segredo");
    for (int i = 0; i < 3; ++i) (void)s.onLine("{\"id\":1,\"token\":\"x\",\"cmd\":\"play\"}");
    const cp::Decision ok = s.onLine("{\"id\":2,\"token\":\"segredo\",\"cmd\":\"play\"}");
    Check(ok.kind == cp::Decision::Enqueue, "token certo ainda funciona antes do limite");
    (void)s.onLine("{\"id\":3,\"token\":\"x\",\"cmd\":\"play\"}");
    const cp::Decision last = s.onLine("{\"id\":4,\"token\":\"x\",\"cmd\":\"play\"}");
    Check(last.kind == cp::Decision::ReplyAndClose, "contador nao zera com acerto: 5 erros no total desconectam");
  }
  {  // sem id inteiro -> parse, id:null; token nao e nem checado
    cp::Session s("segredo");
    const cp::Decision d = s.onLine("{\"token\":\"segredo\",\"cmd\":\"play\"}");
    Check(d.kind == cp::Decision::Reply && d.auditCode == "parse" && d.reply.rfind("{\"id\":null,\"ok\":false,\"code\":\"parse\"", 0) == 0,
          "pedido sem id inteiro -> code parse com id null");
  }
  {  // linha longa demais fecha a conexao
    cp::Session s("segredo");
    const std::string big(5000, 'a');
    const cp::Decision d = s.onLine(big);
    Check(d.kind == cp::Decision::ReplyAndClose && d.auditCode == "parse", "linha > 4096 bytes: parse e desconecta");
    cp::Session s2("segredo");
    const std::string cmd(4000, 'a');
    const cp::Decision d2 = s2.onLine("{\"id\":1,\"token\":\"segredo\",\"cmd\":\"" + cmd + "\"}");
    Check(d2.kind == cp::Decision::Enqueue, "linha de ate 4096 bytes passa");
  }
  {  // comando vazio e recusado como parse
    cp::Session s("t");
    Check(s.onLine("{\"id\":1,\"token\":\"t\",\"cmd\":\"\"}").auditCode == "parse", "cmd vazio -> parse");
  }
  {  // pedido tool + args (inclusive multilinha > 4 KB e aspas/barras)
    std::string bigNew;
    for (int i = 0; i < 600; ++i) bigNew += "int x = 1; // linha \\\"teste\\\" \\\\ ok\\n";
    const std::string line = "{\"id\":10,\"token\":\"segredo\",\"tool\":\"project_edit_file\",\"args\":{\"path\":\"Assets/Scripts/P.tool.cpp\",\"oldText\":\"a\",\"newText\":\"" + bigNew + "\"}}";
    Check(line.size() > cp::kMaxLineBytes && line.size() < cp::kMaxFrameBytes, "payload tool > 4 KB e < 512 KB");
    const cp::Request r = cp::parseRequest(line);
    Check(r.error.empty() && r.id && *r.id == 10 && r.tool == "project_edit_file" && Contains(r.argsJson, "\"path\":\"Assets/Scripts/P.tool.cpp\""),
          "parseRequest le tool e args bruto");
    cp::Session s("segredo");
    const cp::Decision d = s.onLine(line);
    Check(d.kind == cp::Decision::Enqueue && d.tool == "project_edit_file" && Contains(d.argsJson, "Assets/Scripts/P.tool.cpp"),
          "Session autenticado enfileira tool > 4 KB");
    cp::Session sBad("segredo");
    const std::string badLine = "{\"id\":11,\"token\":\"errado\",\"tool\":\"project_edit_file\",\"args\":{\"path\":\"a\",\"oldText\":\"b\",\"newText\":\"" + bigNew + "\"}}";
    const cp::Decision dBad = sBad.onLine(badLine);
    Check(dBad.kind == cp::Decision::ReplyAndClose && dBad.auditCode == "denied",
          "Session nao autenticado com frame > 4 KB recusa e fecha");
  }
  {  // tool sem args, tool + cmd juntos, args nao-objeto, cmd > 4096 autenticado, frame > 512 KB
    const cp::Request noArgs = cp::parseRequest("{\"id\":12,\"token\":\"t\",\"tool\":\"project_list_files\"}");
    Check(noArgs.error.empty() && noArgs.tool == "project_list_files" && noArgs.argsJson == "{}", "tool sem args assume {}");
    Check(!cp::parseRequest("{\"id\":13,\"token\":\"t\",\"cmd\":\"help\",\"tool\":\"project_list_files\"}").error.empty(),
          "cmd e tool juntos recusado");
    Check(!cp::parseRequest("{\"id\":14,\"token\":\"t\",\"tool\":\"project_list_files\",\"args\":[1,2]}").error.empty(),
          "args array recusado");
    cp::Session s("segredo");
    const std::string bigCmd = "{\"id\":15,\"token\":\"segredo\",\"cmd\":\"" + std::string(4200, 'a') + "\"}";
    Check(s.onLine(bigCmd).kind == cp::Decision::ReplyAndClose, "cmd autenticado > 4096 bytes continua recusado");
    cp::Session s2("segredo");
    const std::string overFrame(cp::kMaxFrameBytes + 16, 'a');
    Check(s2.onLine(overFrame).kind == cp::Decision::ReplyAndClose, "frame > 512 KB recusado e fecha");
  }

  {  // auditoria: escape e formato de uma linha
    const std::string line = cp::formatAuditLine("2026-12-06 10:00:00", "canal#3", "echo \"a\"\nrm\t-rf \x01", "ok");
    Check(line.find('\n') == std::string::npos && line.find('\r') == std::string::npos && line.find('\x01') == std::string::npos,
          "auditoria: sem quebra de linha nem controle cru");
    Check(Contains(line, "2026-12-06 10:00:00") && Contains(line, "canal#3") && Contains(line, "ok") &&
              Contains(line, "echo \\\"a\\\"\\nrm\\t-rf \\u0001"),
          "auditoria: data/hora, origem, code e comando escapado");
  }
  {  // agregacao das recusas: a primeira sai logo, depois 1 linha a cada 10 s com a contagem
    cp::DeniedAggregator a;
    auto first = a.poll(100.0);
    Check(!first, "sem recusas nada a emitir");
    a.add();
    first = a.poll(100.0);
    Check(first && *first == 1, "primeira recusa sai na hora com contagem 1");
    for (int i = 0; i < 50; ++i) a.add();
    Check(!a.poll(105.0), "dentro de 10 s nada sai");
    const auto agg = a.poll(110.5);
    Check(agg && *agg == 50, "apos 10 s sai uma linha com a contagem agregada (50)");
    Check(!a.poll(125.0), "contagem zerada depois de emitir");
    a.add();
    Check(!a.poll(115.0 + 1.0) , "nova recusa dentro da janela espera");
    const auto again = a.poll(121.0);
    Check(again && *again == 1, "e sai quando a janela de 10 s passa");
  }

  std::printf("%s\n", gFailures == 0 ? "ConsoleProto OK" : "ConsoleProto FALHOU");
  return gFailures == 0 ? 0 : 1;
}
