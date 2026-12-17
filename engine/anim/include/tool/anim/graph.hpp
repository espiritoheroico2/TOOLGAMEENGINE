// Dados do Animator Graph (.toolanim): estados, transicoes, parametros, blend trees e clipes. Sem logica de runtime.
#pragma once
#include "tool/anim/clip.hpp"

#include <string>
#include <utility>
#include <vector>

namespace tool::anim {

enum class ParamType : unsigned char { Float, Int, Bool, Trigger };
struct Param { std::string name; ParamType type = ParamType::Float; float def = 0; };

enum class CondOp : unsigned char { Greater, Less, Equal, NotEqual, If, IfNot };
struct Cond { int param = 0; CondOp op = CondOp::If; float value = 0; };

struct Transition {
  int from = -1;            // -1 = Any State
  int to = 0;
  float duration = 0;       // blend em segundos; 0 = troca seca
  bool hasExitTime = false;
  float exitTime = 1;       // tempo normalizado do estado de origem (1 = fim do clipe)
  std::vector<Cond> conds;  // todas precisam valer (E)
};

// 1D: x e o limiar e o parametro e px. 2D: (x,y) e o ponto e os parametros sao px,py.
struct BlendEntry { int clip = 0; float x = 0, y = 0; };
struct BlendTree { bool is2D = false; int px = -1, py = -1; std::vector<BlendEntry> entries; };

struct State { std::string name; int clip = -1; int tree = -1; float speed = 1; };  // tree >= 0 tem prioridade sobre clip

struct Graph {
  int version = 1;
  int entry = 0;
  std::vector<std::string> props;
  std::vector<Param> params;
  std::vector<Clip> clips;
  std::vector<BlendTree> trees;
  std::vector<State> states;
  std::vector<Transition> transitions;

  int findProp(const std::string& n) const {
    for (size_t i = 0; i < props.size(); ++i) if (props[i] == n) return static_cast<int>(i);
    return -1;
  }
  int propIndex(const std::string& n) {  // cria se nao existir
    int i = findProp(n);
    if (i >= 0) return i;
    props.push_back(n);
    return static_cast<int>(props.size()) - 1;
  }
  int findParam(const std::string& n) const {
    for (size_t i = 0; i < params.size(); ++i) if (params[i].name == n) return static_cast<int>(i);
    return -1;
  }
};

// Componente da entidade: so dados. A exposicao no Inspector e o editor de nodes ficam para a Onda 6b.
struct Animator {
  std::string graph;                                   // caminho do .toolanim
  std::vector<std::pair<std::string, float>> params;   // valores iniciais sobrepostos aos defaults do grafo
  float speed = 1;
  bool enabled = true;
};

}  // namespace tool::anim
