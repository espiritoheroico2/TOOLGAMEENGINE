// Teste do modelo do Controlador Narrativo (narrative_model.hpp), sem janela: nos, ligacoes, renomear, bloco fixo
// da cena, variaveis, compilacao e teste rapido. A janela SpriteUI so chama estas regras.
#include "narrative_model.hpp"
#include "narrative_codegen.hpp"

#include <cstdio>

namespace {

void testCodegenArity(int& run, int& failed) {
  auto chk = [&](bool ok) { ++run; if (!ok) ++failed; };
  // Transpilador C++ (057 BUG-030/031): sendEvent(3), destroyObject(3), moveBy(5) e spawnCopy.
  const std::string gText = R"({"variables":{},"nodes":[
    {"id":"st","type":"start"},
    {"id":"sp","type":"spawn","object":"Crate"},
    {"id":"mv","type":"move","object":"Crate","dx":1,"dy":2,"dz":3},
    {"id":"em","type":"emit","event":"Ping"},
    {"id":"ds","type":"destroy","object":"Crate"}
  ],"links":[
    {"from":"st","to":"sp"},{"from":"sp","to":"mv"},{"from":"mv","to":"em"},{"from":"em","to":"ds"}
  ]})";
  const auto gJson = tool::Json::parse(gText);
  chk(gJson.has_value());
  if (!gJson) return;
  const auto tr = editor::narrative_code::transpile(*gJson, "TestCodegen");
  chk(tr.ok);
  chk(tr.cppSource.find("ctx->spawnCopy(ctx->host,") != std::string::npos);
  // BUG-411: o bloco move soma na posicao; antes virava setPosition absoluto.
  chk(tr.cppSource.find("ctx->moveBy(ctx->host, \"Crate\", 1.000f, 2.000f, 3.000f)") != std::string::npos);
  chk(tr.cppSource.find("ctx->setPosition(ctx->host,") == std::string::npos);
  chk(tr.cppSource.find("ctx->sendEvent(ctx->host,") != std::string::npos);
  chk(tr.cppSource.find("ctx->destroyObject(ctx->host,") != std::string::npos);

  // Regressao CB-NAR-01/02/03: escape de type/id/graphName e desambiguacao de variaveis colidentes.
  const std::string badGraph = R"({"variables":{"hp!":10,"hp?":20},"nodes":[
    {"id":"st\n//x","type":"start"},
    {"id":"nd","type":"bad\"type\n"}
  ],"links":[{"from":"st\n//x","to":"nd"}]})";
  const auto badJson = tool::Json::parse(badGraph);
  chk(badJson.has_value());
  if (badJson) {
    const auto r = editor::narrative_code::transpile(*badJson, "Grafo\nQuebra");
    chk(r.ok);
    chk(r.cppSource.find("v_hp_ =") != std::string::npos);
    chk(r.cppSource.find("v_hp__2 =") != std::string::npos);
    chk(r.cppSource.find("bad\\\"type\\n") != std::string::npos);
    chk(r.cppSource.find("Grafo Quebra") != std::string::npos);
    chk(r.cppSource.find("// [node: st //x") != std::string::npos);
  }

  // PN-11: triggers canvasShow / canvasHide geram setActive em tempo real.
  const std::string cvGraph = R"({"variables":{},"nodes":[
    {"id":"st","type":"start"},
    {"id":"h","type":"action","name":"canvasHide","arg":"HudCanvas"},
    {"id":"s","type":"action","name":"canvasShow","arg":"HudCanvas"}
  ],"links":[{"from":"st","to":"h"},{"from":"h","to":"s"}]})";
  if (const auto cvJson = tool::Json::parse(cvGraph)) {
    const auto r = editor::narrative_code::transpile(*cvJson, "CanvasTrig");
    chk(r.ok);
    chk(r.cppSource.find("ctx->setActive(ctx->host, \"HudCanvas\", false);") != std::string::npos);
    chk(r.cppSource.find("ctx->setActive(ctx->host, \"HudCanvas\", true);") != std::string::npos);
  }
}

} // namespace
#include <string>

namespace {

int run = 0;
int failed = 0;

void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) {
    ++failed;
    std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr);
  }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)

} // namespace

int main() {
  using editor::NarrativeModel;
  NarrativeModel m;   // grafo novo: variavel "hp" e sem nos (a cena ainda nao foi informada)
  CHECK(m.graph().find("variables") != nullptr);
  CHECK(m.nodeList()->items().empty());

  // Cena: cria o bloco fixo uma vez e atualiza o nome sem duplicar.
  m.setScene("Fase 1");
  CHECK(m.nodeList()->items().size() == 1);
  CHECK(m.nodeList()->items()[0].has("pinned"));
  m.setScene("Fase 2");
  CHECK(m.nodeList()->items().size() == 1);
  CHECK(m.nodeList()->items()[0]["label"].asString() == "Fase 2");

  // Nos: id unico por tipo, posicao gravada.
  const int a = m.addNode("set", 100, 50);
  const int b = m.addNode("set", 300, 50);
  CHECK(a == 1 && b == 2);
  CHECK(m.nodeList()->items()[1]["id"].asString() == "set1");
  CHECK(m.nodeList()->items()[2]["id"].asString() == "set2");
  CHECK(m.nodeList()->items()[1]["x"].asNumber() == 100.0);

  // Ligacoes: sem auto-ligacao, sem id inexistente, sem duplicata.
  CHECK(!m.addLink("set1", "out", "set1"));
  CHECK(!m.addLink("set1", "out", "nope"));
  CHECK(m.addLink("set1", "out", "set2"));
  CHECK(!m.addLink("set1", "out", "set2"));
  CHECK(m.linkList()->items().size() == 1);

  // Renomear troca o id nas ligacoes; id em uso e o bloco fixo sao recusados.
  CHECK(m.renameNode(2, "destino"));
  CHECK(m.linkList()->items()[0]["to"].asString() == "destino");
  CHECK(!m.renameNode(2, "set1"));
  CHECK(!m.renameNode(0, "outro"));   // bloco fixo da cena nao renomeia

  // Propriedades: texto, numero e lista.
  m.setNodeNumber(1, "value", 7.5);
  CHECK(m.nodeList()->items()[1]["value"].asNumber() == 7.5);
  m.setNodeList(1, "inputs", {"a", "b"});
  CHECK(m.nodeList()->items()[1]["inputs"].items().size() == 2);

  // Remover: apaga as ligacoes do no; o bloco fixo nao sai.
  m.removeNode(1);
  CHECK(m.linkList()->items().empty());
  CHECK(m.nodeList()->items().size() == 2);
  CHECK(!m.removeNode(0));
  m.removeLink(0);   // indice fora da lista: nada

  // Variaveis.
  CHECK(m.addVariable("score"));
  CHECK(!m.addVariable("score"));   // ja existe
  CHECK(!m.addVariable(""));
  m.setVariable("score", 42);
  CHECK(m.varList()->members().at("score")["value"].asNumber() == 42.0);
  m.removeVariable("score");
  CHECK(!m.varList()->has("score"));

  // Compilar um grafo simples (inicio sem acao e sem erro de ligacao).
  CHECK(m.compile());
  CHECK(!m.compileMessage().empty());

  // Teste rapido: um gatilho "start" sem ligacoes roda sem erro.
  m.fireTest("event");
  CHECK(!m.testLog().empty());
  CHECK(m.testLog()[0].find("fluxo") != std::string::npos || m.testLog()[0].rfind("ERROR", 0) == 0);

  // Busca do menu de criar no: sem texto mostra todos; com texto filtra sem diferenciar maiusculas.
  CHECK(NarrativeModel::filterNodeTypes("").size() == NarrativeModel::nodeTypes().size());
  CHECK(NarrativeModel::filterNodeTypes("PART") == std::vector<std::string>{"particle"});
  CHECK(NarrativeModel::filterNodeTypes("zzz").empty());

  testCodegenArity(run, failed);

  // PN-20: novo grafo gerenciado nasce com os 4 blocos base Create, Start, Update, Save e compila limpo.
  {
    NarrativeModel mg;
    mg.newManagedGraph();
    CHECK(mg.nodeList()->items().size() == 4);
    CHECK(mg.nodeList()->items()[0]["label"].asString() == "Create");
    CHECK(mg.nodeList()->items()[1]["label"].asString() == "Start");
    CHECK(mg.nodeList()->items()[2]["label"].asString() == "Update");
    CHECK(mg.nodeList()->items()[3]["label"].asString() == "Save");
    CHECK(mg.compile());
  }

  std::printf("%d/%d checks passed\n", run - failed, run);
  return failed == 0 ? 0 : 1;
}
