// Testes sem janela: fila e executor do console (console_exec.hpp): limites por quadro, adiamento por origem,
// cancelamento por chave, descarte ao desconectar e teto da fila.
#include "console_exec.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace {
int gFailures = 0;
void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}

namespace cc = editor::console_cmd;
namespace ce = editor::console_exec;

struct Out {
  std::uint64_t origin;
  std::int64_t id;
  std::string code;
  std::string text;
};

struct Rig {
  cc::Registry reg;
  std::vector<Out> out;
  double fakeMs = 0.0;
  double stepMs = 0.0;   // quanto o relogio falso avanca a cada leitura
  ce::Executor ex;

  static ce::Options opts(Rig* r, std::size_t perFrame, double budget) {
    ce::Options o;
    o.maxPerFrame = perFrame;
    o.budgetMs = budget;
    o.nowMs = [r]() { const double t = r->fakeMs; r->fakeMs += r->stepMs; return t; };
    return o;
  }

  explicit Rig(std::size_t perFrame = 16, double budget = 1000.0)
      : ex(reg, [this](const ce::Request& rq, cc::Result&& res) {
             out.push_back({rq.origin, rq.id.value_or(-1), res.code, res.text});
           }, opts(this, perFrame, budget)) {
    reg.add(cc::Command{"echo", "t", "", cc::Perm::Read, {}, [](const cc::Parsed& p) {
      return cc::okText(p.pos.empty() ? "" : p.pos[0]);
    }});
    reg.add(cc::Command{"edit", "t", "", cc::Perm::Edit, {}, [](const cc::Parsed&) { return cc::okText("edited"); }});
    reg.add(cc::Command{"danger", "t", "", cc::Perm::Danger, {}, [](const cc::Parsed&) { return cc::okText("boom"); }});
    reg.add(cc::Command{"wait", "t", "", cc::Perm::Edit, {}, [](const cc::Parsed& p) {
      cc::Result r = cc::okText("waited");
      r.deferFrames = static_cast<std::uint32_t>(std::stoi(p.pos.at(0)));
      return r;
    }});
    reg.add(cc::Command{"orbit", "t", "", cc::Perm::Edit, {}, [](const cc::Parsed& p) {
      cc::Result r = cc::okText("orbited");
      r.deferFrames = static_cast<std::uint32_t>(std::stoi(p.pos.at(0)));
      r.deferKey = "orbit";
      return r;
    }});
    reg.add(cc::Command{"job", "t", "", cc::Perm::Edit, {}, [](const cc::Parsed&) {
      cc::Result r = cc::okText("started");
      r.deferKey = "job";   // sem deferFrames: so sai quando o dono concluir
      return r;
    }});
  }

  void addCancelCommand() {
    reg.add(cc::Command{"cancelorbit", "t", "", cc::Perm::Edit, {}, [this](const cc::Parsed&) {
      ex.resolveKey("orbit", cc::fail("cancelled", "orbit cancelado"));   // dentro de runFrame, de outra origem
      return cc::okText("cancelei");
    }});
  }

  void submit(std::uint64_t origin, std::int64_t id, const std::string& line, cc::Perm perm = cc::Perm::Edit) {
    ce::Request rq;
    rq.origin = origin;
    rq.id = id;
    rq.line = line;
    rq.maxPerm = perm;
    (void)ex.submit(std::move(rq));
  }
};
}  // namespace

int main() {
  {  // ordem de execucao e id/origem preservados
    Rig r;
    r.submit(1, 10, "echo a");
    r.submit(1, 11, "echo b");
    r.ex.runFrame();
    Check(r.out.size() == 2 && r.out[0].id == 10 && r.out[0].text == "a" && r.out[1].id == 11 && r.out[1].origin == 1,
          "executa na ordem, devolve id e origem de cada pedido");
  }

  {  // limite de comandos por quadro
    Rig r(16, 1000.0);
    for (int i = 0; i < 20; ++i) r.submit(0, i, "echo x");
    r.ex.runFrame();
    Check(r.out.size() == 16, "no maximo 16 comandos no primeiro quadro");
    r.ex.runFrame();
    Check(r.out.size() == 20, "o resto sai no quadro seguinte");
  }

  {  // limite de tempo por quadro (relogio falso: 1 ms por leitura)
    Rig r(16, 2.0);
    r.stepMs = 1.0;
    for (int i = 0; i < 10; ++i) r.submit(0, i, "echo x");
    r.ex.runFrame();
    Check(r.out.size() >= 1 && r.out.size() <= 3, "o orcamento de tempo interrompe o quadro");
    const std::size_t first = r.out.size();
    r.ex.runFrame();
    Check(r.out.size() > first, "sempre executa pelo menos um comando por quadro (nao trava a fila)");
  }

  {  // wait segura a origem, nao as outras
    Rig r;
    r.submit(1, 1, "wait 3");
    r.submit(1, 2, "echo depois");
    r.submit(2, 3, "echo outro");
    r.ex.runFrame();
    Check(r.out.size() == 1 && r.out[0].origin == 2, "so a origem livre responde no quadro do wait");
    r.ex.beginFrame(); r.ex.runFrame();
    r.ex.beginFrame(); r.ex.runFrame();
    Check(r.out.size() == 1, "origem 1 segue segurada por 3 quadros");
    r.ex.beginFrame(); r.ex.runFrame();
    Check(r.out.size() == 3 && r.out[1].id == 1 && r.out[1].text == "waited" && r.out[2].id == 2,
          "resposta do wait sai no 3o quadro e o proximo comando da origem roda no mesmo quadro");
  }

  {  // cancelamento por chave: a resposta pendente sai com o resultado dado
    Rig r;
    r.submit(1, 5, "orbit 100");
    r.submit(1, 6, "echo x");
    r.ex.runFrame();
    Check(r.out.empty(), "orbit pendente nao responde");
    const bool hit = r.ex.resolveKey("orbit", cc::fail("cancelled", "orbit cancelado"));
    Check(hit && r.out.size() == 1 && r.out[0].id == 5 && r.out[0].code == "cancelled", "resolveKey conclui com code cancelled");
    r.ex.runFrame();
    Check(r.out.size() == 2 && r.out[1].id == 6, "a origem volta a rodar depois do cancelamento");
    Check(!r.ex.resolveKey("orbit", cc::fail("cancelled", "x")), "resolveKey sem pendencia devolve false");
  }

  {  // chave sem quadros: so sai quando o dono concluir
    Rig r;
    r.submit(1, 1, "job");
    r.submit(1, 2, "echo z");
    r.ex.runFrame();
    for (int i = 0; i < 50; ++i) { r.ex.beginFrame(); r.ex.runFrame(); }
    Check(r.out.empty(), "job sem quadros fica pendente indefinidamente");
    r.ex.resolveKey("job", cc::okText("pronto"));
    r.ex.runFrame();
    Check(r.out.size() == 2 && r.out[0].text == "pronto" && r.out[1].text == "z", "concluir a chave libera a origem");
  }

  {  // desconexao: descarta fila e pendencia sem responder, e libera a chave para outro
    Rig r;
    r.submit(7, 1, "orbit 100");
    r.submit(7, 2, "echo x");
    r.ex.runFrame();
    r.ex.dropOrigin(7);
    Check(r.out.empty() && !r.ex.busy(), "dropOrigin descarta tudo da origem sem responder");
    Check(!r.ex.resolveKey("orbit", cc::fail("cancelled", "x")) && r.out.empty(), "resposta de origem descartada nunca e entregue");
  }

  {  // teto da fila
    Rig r;
    bool allOk = true;
    for (int i = 0; i < 64; ++i) {
      ce::Request rq; rq.origin = 1; rq.id = i; rq.line = "echo x";
      allOk = allOk && r.ex.submit(std::move(rq));
    }
    ce::Request extra; extra.origin = 1; extra.id = 99; extra.line = "echo x";
    Check(allOk && !r.ex.submit(std::move(extra)), "aceita 64 pedidos e recusa o 65o (busy)");
    Check(r.ex.queued() == 64, "queued() conta os 64");
  }

  {  // permissao por pedido: canal externo nunca roda Danger
    Rig r;
    r.submit(1, 1, "danger", cc::Perm::Edit);
    r.submit(0, 2, "edit", cc::Perm::Edit);
    r.submit(1, 3, "echo x", cc::Perm::Read);
    r.submit(1, 4, "edit", cc::Perm::Read);
    r.ex.runFrame();
    auto codeOf = [&](std::int64_t id) { for (const auto& o : r.out) if (o.id == id) return o.code; return std::string("?"); };
    Check(r.out.size() == 4 && codeOf(1) == "denied" && codeOf(2) == "ok" && codeOf(3) == "ok" && codeOf(4) == "denied",
          "maxPerm do pedido vale (Danger negado, Edit negado com maxPerm Read)");
  }

  {  // cancelar de dentro de um comando (outra origem) durante runFrame nao quebra a iteracao
    Rig r;
    r.addCancelCommand();
    r.submit(1, 1, "orbit 100");
    r.ex.runFrame();
    r.submit(2, 2, "cancelorbit");
    r.submit(2, 3, "echo depois");
    r.ex.runFrame();
    r.ex.runFrame();
    auto codeOf = [&](std::int64_t id) { for (const auto& o : r.out) if (o.id == id) return o.code; return std::string("?"); };
    Check(codeOf(1) == "cancelled" && codeOf(2) == "ok" && codeOf(3) == "ok" && !r.ex.busy(),
          "resolveKey dentro de um comando cancela o orbit da outra origem e a fila segue");
  }

  {  // observador onRun: chamado para todo comando executado (inclusive o adiado), uma vez, antes da resposta
    Rig r;
    std::vector<std::string> seen;
    ce::Options o;
    o.onRun = [&](const ce::Request& rq, const cc::Result& res) { seen.push_back(rq.line + "=" + res.code); };
    ce::Executor ex(r.reg, [](const ce::Request&, cc::Result&&) {}, o);
    ce::Request a; a.origin = 1; a.line = "wait 5";
    ce::Request b; b.origin = 1; b.line = "echo x";
    ce::Request c; c.origin = 2; c.line = "nao_existe";
    (void)ex.submit(a); (void)ex.submit(b); (void)ex.submit(c);
    ex.runFrame();
    Check(seen.size() == 2 && seen[0] == "wait 5=ok" && seen[1] == "nao_existe=unknown", "onRun ve o comando adiado e o erro, e nao ve o que ainda espera a origem");
  }

  {  // linha de comentario/vazia nao quebra
    Rig r;
    r.submit(1, 1, "# nada");
    r.submit(1, 2, "");
    r.ex.runFrame();
    Check(r.out.size() == 2 && r.out[0].code == "ok" && r.out[1].code == "parse", "comentario ok, linha vazia parse");
  }

  std::printf("%s\n", gFailures == 0 ? "ConsoleExec OK" : "ConsoleExec FALHOU");
  return gFailures == 0 ? 0 : 1;
}
