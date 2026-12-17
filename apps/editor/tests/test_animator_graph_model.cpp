// Testes sem janela do modelo do editor de nos do Animator Graph (animator_graph_model.hpp). Roda no ctest como Editor.AnimGraphModel.
#include "animator_graph_model.hpp"
#include "test_summary.hpp"

#include <cstdio>

namespace {
int gChecks = 0, gFailures = 0;
void Check(bool ok, const char* what) {
  ++gChecks;
  if (!ok) { ++gFailures; std::printf("FALHOU: %s\n", what); }
}
}  // namespace

int main() {
  using namespace editor::animgraph;
  namespace ta = tool::anim;

  {  // adicionar estados/parametro/transicao com condicao
    Model m = newModel();
    const int a = addState(m, {10.f, 20.f}, "Idle");
    const int b = addState(m, {300.f, 20.f}, "Idle");   // nome repetido vira unico
    Check(a == 0 && b == 1 && m.g.states[1].name != "Idle", "estados: nome unico");
    Check(m.g.entry == 0, "estados: o primeiro vira entry");
    const int p = addParam(m, ta::ParamType::Bool, "Run");
    Check(p == 0 && addParam(m, ta::ParamType::Float, "Run") == 1 && m.g.params[1].name != "Run", "param: nome unico");
    const int t = addTransition(m, 0, 1);
    Check(t == 0 && m.sel.kind == SelKind::Transition, "transicao criada e selecionada");
    Check(addTransition(m, 0, 7) == -1 && addTransition(m, -2, 0) == -1, "transicao: indice invalido recusado");
    Check(addTransition(m, -1, 0) == 1 && m.g.transitions[1].from == -1, "transicao a partir de Any State");
    Check(addCond(m, t) && m.g.transitions[0].conds[0].op == ta::CondOp::If, "condicao: operador padrao do tipo Bool");
    Check(setParamType(m, 0, ta::ParamType::Float) && m.g.transitions[0].conds[0].op == ta::CondOp::Greater, "tipo novo reajusta operador");
    cycleCondOp(m, 0, 0);
    Check(m.g.transitions[0].conds[0].op == ta::CondOp::Less, "cicla operador");
    Check(!renameParam(m, 0, m.g.params[1].name) && !renameParam(m, 0, ""), "renomear: duplicado e vazio recusados");
    cycleClip(m, 0, 1);
    Check(m.g.states[0].clip == -1, "cycleClip sem clipes fica em -1");
  }

  {  // remover estado/parametro reindexa
    Model m = newModel();
    addState(m, {0, 0}, "A"); addState(m, {200, 0}, "B"); addState(m, {400, 0}, "C");
    addParam(m, ta::ParamType::Trigger, "go");
    addParam(m, ta::ParamType::Bool, "alive");
    addTransition(m, 0, 1); addTransition(m, 1, 2); addTransition(m, 2, 0);
    addCond(m, 1);
    setCondParam(m, 1, 0, 1);
    setEntry(m, 2);
    Check(removeState(m, 1), "remove estado");
    Check(m.g.states.size() == 2 && m.pos.size() == 2 && m.g.transitions.size() == 1, "remove estado: some com as transicoes dele");
    Check(m.g.transitions[0].from == 1 && m.g.transitions[0].to == 0 && m.g.entry == 1, "remove estado: reindexa transicao e entry");
    m.g.transitions[0].conds.push_back({1, ta::CondOp::If, 0});
    Check(removeParam(m, 0) && m.g.transitions[0].conds[0].param == 0, "remove param: indice da condicao desce");
    Check(removeParam(m, 0) && m.g.transitions[0].conds.empty(), "remove param: condicao que o usava some");
    Check(removeTransition(m, 0) && m.g.transitions.empty() && !removeTransition(m, 0), "remove transicao");
  }

  {  // round-trip Graph <-> modelo (posicoes) e salvar -> carregar
    Model m = newModel();
    addState(m, {10.f, 20.f}, "Idle"); addState(m, {300.f, 80.f}, "Walk");
    m.g.clips.push_back({"idle", 1.f, true, {}});
    cycleClip(m, 1, 1);
    m.g.states[1].speed = 2.f;
    addParam(m, ta::ParamType::Float, "speed");
    addTransition(m, 0, 1);
    addCond(m, 0);
    m.g.transitions[0].conds[0].value = 0.5f;
    m.g.transitions[0].duration = 0.25f;
    m.g.transitions[0].hasExitTime = true;
    m.g.transitions[0].exitTime = 0.75f;
    addTransition(m, -1, 0);
    m.entryPos = {-300.f, 5.f}; m.anyPos = {-310.f, 150.f};
    const std::string text = toText(m);

    const auto back = fromText(text);
    Check(back.has_value(), "round-trip: carrega");
    if (back) {
      Check(ta::toText(back->g) == ta::toText(m.g), "round-trip: grafo identico");
      Check(back->pos.size() == 2 && back->pos[0].x == 10.f && back->pos[1].x == 300.f && back->pos[1].y == 80.f, "round-trip: posicoes dos estados");
      Check(back->entryPos.x == -300.f && back->anyPos.y == 150.f, "round-trip: Entry e Any");
      Check(back->g.transitions[0].exitTime == 0.75f && back->g.transitions[0].conds[0].value == 0.5f, "round-trip: transicao e condicao");
    }
    Check(ta::fromText(text).has_value(), "o runtime le o arquivo salvo (chave editor ignorada)");
    Check(!fromText("{nao e json").has_value() && !fromText("{\"version\":99}").has_value(), "arquivo invalido recusado");
  }

  {  // .toolanim sem a chave "editor": todos recebem posicao, sem sobrepor
    Model m = newModel();
    addState(m, {}, "A"); addState(m, {}, "B"); addState(m, {}, "C");
    addTransition(m, 0, 1); addTransition(m, 1, 2);
    const auto back = fromText(ta::toText(m.g));
    Check(back.has_value(), "sem editor: carrega");
    if (back) {
      bool overlap = false;
      for (size_t i = 0; i < back->pos.size(); ++i)
        for (size_t k = i + 1; k < back->pos.size(); ++k)
          if (std::abs(back->pos[i].x - back->pos[k].x) < kNodeW && std::abs(back->pos[i].y - back->pos[k].y) < kNodeH) overlap = true;
      Check(!overlap, "sem editor: auto-layout sem sobreposicao");
    }
  }

  {  // selecao por aresta
    Check(distToSegment(5, 3, 0, 0, 10, 0) == 3.f && distToSegment(-4, 3, 0, 0, 10, 0) == 5.f, "distancia ao segmento");
  }

  std::printf("%d checks, %d failed\n", gChecks, gFailures);
  return editor::tests::finish(gFailures);
}
