#pragma once

// Shader Graph: grafo de nos (estilo Blender/Unity) que descreve um material. Esta parte e pura (sem SDL, sem ECS):
// modelo do grafo, validacao, avaliacao CPU (usada no preview) e geracao de codigo HLSL e GLSL.
//
// Modelo: todo valor e um vec3 (escalares usam so o x, como nos nodes de cor). O no de saida (Output) recebe as
// entradas do material: albedo, emissao, rugosidade, metalico e opacidade. Cada entrada nao ligada usa um padrao.
// Ordem: o codigo gerado segue a ordem topologica (dependencias antes do uso), sem ciclos.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "tool/core/json.hpp"   // salvar/carregar o grafo no projeto

namespace editor::shader_graph {

using V3 = std::array<float, 3>;

// Operacoes de no. A aridade (numero de entradas) fica em arity().
enum class Op : int {
  Constant = 0,   // valor fixo (value)
  Uv = 1,         // coordenadas UV (x, y), z = 0
  Time = 2,       // tempo em segundos (uniforme do material)
  Multiply = 3,   // a * b
  Add = 4,        // a + b
  Mix = 5,        // mistura a -> b pelo x de t (in[2])
  Sine = 6,       // seno de cada componente
  Clamp = 7,      // limita a entre param[0] e param[1]
  Output = 8,     // saida do material (5 entradas, ver kOutAlbedo...)
  ParticleColor = 9,   // cor da particula (RGB, 0..1); so tem valor no grafo de particula
  ParticleTemp = 10,   // "temp" da particula (0..1, a vida/temperatura que o emissor guarda); so no grafo de particula
  Ssp = 11,            // Subsurface Prismatic (curva de 3 tons: sombra, neutro, highlight, wrap, forca)
  Rci = 12,            // Receive Color Influence (tint local leve de objetos iluminados proximos)
};

// Entradas da saida (indice em in[]).
inline constexpr int kOutAlbedo = 0, kOutEmissive = 1, kOutRoughness = 2, kOutMetallic = 3, kOutOpacity = 4;
// Padroes quando a entrada da saida nao esta ligada.
inline constexpr V3 kDefAlbedo{0.8f, 0.8f, 0.8f}, kDefEmissive{0.f, 0.f, 0.f};
inline constexpr float kDefRoughness = 0.5f, kDefMetallic = 0.f, kDefOpacity = 1.f;

struct Node {
  Op op = Op::Constant;
  V3 value{1.f, 1.f, 1.f};      // Constant: a cor/valor
  float param[2] = {0.f, 1.f};  // Clamp: minimo e maximo
  int in[5] = {-1, -1, -1, -1, -1};   // ids de outros nos (indice no grafo); -1 = nao ligado
  std::string name;             // rotulo mostrado na janela
  float x = 40.f, y = 40.f;     // posicao do no no canvas da janela (so layout; nao muda o resultado)
  V3 sssShadow{0.25f, 0.18f, 0.35f};
  V3 sssNeutral{0.7f, 0.6f, 0.55f};
  V3 sssHighlight{1.f, 0.95f, 0.8f};
  bool expanded = false;        // SSP: alterna entre quadrado compacto e painel expandido com todos os controles
};

struct Graph {
  std::vector<Node> nodes;
  // Adiciona um no e devolve o seu id (indice).
  int add(Op op, const std::string& name) { Node n; n.op = op; n.name = name; nodes.push_back(n); return static_cast<int>(nodes.size()) - 1; }
  // Id do no de saida, ou -1 se o grafo nao tem saida.
  int outputId() const {
    for (std::size_t i = 0; i < nodes.size(); ++i) if (nodes[i].op == Op::Output) return static_cast<int>(i);
    return -1;
  }
  // Remove o no `i`: as ligacoes que apontavam para ele ficam soltas (-1) e as que apontavam para nos depois dele
  // descem um indice, para os ids continuarem validos.
  void removeNode(int i) {
    if (i < 0 || i >= static_cast<int>(nodes.size())) return;
    nodes.erase(nodes.begin() + i);
    for (Node& n : nodes)
      for (int& src : n.in) {
        if (src == i) src = -1;
        else if (src > i) --src;
      }
  }
};

// Numero de entradas que cada no le.
inline int arity(Op op) {
  switch (op) {
    case Op::Constant: case Op::Uv: case Op::Time: case Op::ParticleColor: case Op::ParticleTemp: return 0;
    case Op::Sine: case Op::Clamp: case Op::Ssp: case Op::Rci: return 1;
    case Op::Multiply: case Op::Add: return 2;
    case Op::Mix: return 3;
    case Op::Output: return 5;
  }
  return 0;
}

inline const char* opName(Op op) {
  switch (op) {
    case Op::Constant: return "Color";
    case Op::Uv: return "UV";
    case Op::Time: return "Time";
    case Op::Multiply: return "Multiply";
    case Op::Add: return "Add";
    case Op::Mix: return "Mix";
    case Op::Sine: return "Sine";
    case Op::Clamp: return "Clamp";
    case Op::Output: return "Material Output";
    case Op::ParticleColor: return "Particle Color";
    case Op::ParticleTemp: return "Particle Temp";
    case Op::Ssp: return "Subsurface (SSP)";
    case Op::Rci: return "RCI (Color Influence)";
  }
  return "?";
}

// Confere o grafo: precisa de exatamente uma saida, nao pode ter ciclo e as entradas obrigatorias de cada no devem estar ligadas
// (as entradas da saida sao opcionais: quando nao ligadas valem o padrao). Devolve true se estiver valido; os erros vao para `errors`.
inline bool validate(const Graph& g, std::vector<std::string>& errors) {
  errors.clear();
  int outputs = 0;
  for (const Node& n : g.nodes) if (n.op == Op::Output) ++outputs;
  if (outputs != 1) errors.push_back("the graph needs exactly one Material Output (found " + std::to_string(outputs) + ")");
  const int count = static_cast<int>(g.nodes.size());
  for (int i = 0; i < count; ++i) {
    const Node& n = g.nodes[static_cast<std::size_t>(i)];
    const int need = arity(n.op);
    for (int k = 0; k < 5; ++k) {
      const int src = n.in[k];
      if (src == -1) continue;
      if (src < 0 || src >= count) { errors.push_back("node " + std::to_string(i) + " links to a missing node"); break; }
      if (src == i) { errors.push_back("node " + std::to_string(i) + " links to itself"); break; }
    }
    if (n.op != Op::Output) {
      for (int k = 0; k < need; ++k) if (n.in[k] == -1) { errors.push_back("'" + (n.name.empty() ? std::string(opName(n.op)) : n.name) + "' is missing an input"); break; }
    }
  }
  // Ciclo: busca em profundidade com marcacao (0 = novo, 1 = em visita, 2 = pronto).
  std::vector<int> mark(static_cast<std::size_t>(count), 0);
  bool cycle = false;
  auto visit = [&](auto&& self, int i) -> void {
    if (cycle || i < 0 || i >= count) return;
    if (mark[static_cast<std::size_t>(i)] == 1) { cycle = true; return; }
    if (mark[static_cast<std::size_t>(i)] == 2) return;
    mark[static_cast<std::size_t>(i)] = 1;
    const Node& n = g.nodes[static_cast<std::size_t>(i)];
    for (int k = 0; k < 5; ++k) if (n.in[k] >= 0) self(self, n.in[k]);
    mark[static_cast<std::size_t>(i)] = 2;
  };
  const int out = g.outputId();
  if (out >= 0) visit(visit, out);
  if (cycle) errors.push_back("the graph has a loop (a node depends on itself)");
  return errors.empty();
}

// Ordem de execucao: so os nos que a saida usa, dependencias antes de quem as usa. Nao inclui a propria saida.
inline std::vector<int> topoOrder(const Graph& g) {
  std::vector<int> order;
  const int count = static_cast<int>(g.nodes.size());
  std::vector<int> mark(static_cast<std::size_t>(count), 0);
  auto visit = [&](auto&& self, int i) -> void {
    if (i < 0 || i >= count || mark[static_cast<std::size_t>(i)] != 0) return;
    mark[static_cast<std::size_t>(i)] = 1;
    const Node& n = g.nodes[static_cast<std::size_t>(i)];
    for (int k = 0; k < 5; ++k) if (n.in[k] >= 0) self(self, n.in[k]);
    if (n.op != Op::Output) order.push_back(i);
  };
  const int out = g.outputId();
  if (out >= 0) visit(visit, out);
  return order;
}

// Resultado da saida do material.
struct Result {
  V3 albedo = kDefAlbedo;
  V3 emissive = kDefEmissive;
  float roughness = kDefRoughness, metallic = kDefMetallic, opacity = kDefOpacity;
};

// Entradas que o grafo recebe em tempo de execucao: a posicao no material (uv), o tempo e, nas particulas, a cor e o temp.
struct Context {
  float u = 0.f, v = 0.f, time = 0.f;
  V3 particleColor{0.f, 0.f, 0.f};
  float particleTemp = 0.f;
};

// Avalia o grafo com um contexto. Usado no preview e na particula por quad: mesmas regras que o codigo gerado.
// Se o grafo for invalido, devolve os padroes do material (nao trava a janela).
inline Result evaluate(const Graph& g, const Context& cx) {
  Result r;
  std::vector<std::string> errors;
  if (!validate(g, errors)) return r;
  std::vector<V3> val(g.nodes.size(), V3{0.f, 0.f, 0.f});
  for (int i : topoOrder(g)) {
    const Node& n = g.nodes[static_cast<std::size_t>(i)];
    auto in = [&](int k) { return val[static_cast<std::size_t>(n.in[k])]; };
    V3 o{0.f, 0.f, 0.f};
    switch (n.op) {
      case Op::Constant: o = n.value; break;
      case Op::Uv: o = {cx.u, cx.v, 0.f}; break;
      case Op::Time: o = {cx.time, cx.time, cx.time}; break;
      case Op::ParticleColor: o = cx.particleColor; break;
      case Op::ParticleTemp: o = {cx.particleTemp, cx.particleTemp, cx.particleTemp}; break;
      case Op::Multiply: { const V3 a = in(0), b = in(1); for (int c = 0; c < 3; ++c) o[c] = a[c] * b[c]; break; }
      case Op::Add: { const V3 a = in(0), b = in(1); for (int c = 0; c < 3; ++c) o[c] = a[c] + b[c]; break; }
      case Op::Mix: { const V3 a = in(0), b = in(1), t = in(2); for (int c = 0; c < 3; ++c) o[c] = a[c] + (b[c] - a[c]) * t[0]; break; }
      case Op::Sine: { const V3 a = in(0); for (int c = 0; c < 3; ++c) o[c] = std::sin(a[c]); break; }
      case Op::Clamp: { const V3 a = in(0); for (int c = 0; c < 3; ++c) o[c] = std::clamp(a[c], n.param[0], n.param[1]); break; }
      case Op::Ssp: {
        const V3 a = in(0);
        const float wrap = std::clamp(n.param[0], 0.f, 1.f);
        const float strength = std::clamp(n.param[1], 0.f, 1.f);
        const float t = std::clamp((cx.u + wrap) / (1.f + wrap), 0.f, 1.f);
        V3 tone{};
        for (int c = 0; c < 3; ++c) {
          tone[c] = t < 0.5f ? (n.sssShadow[c] + (n.sssNeutral[c] - n.sssShadow[c]) * (t * 2.f))
                             : (n.sssNeutral[c] + (n.sssHighlight[c] - n.sssNeutral[c]) * ((t - 0.5f) * 2.f));
          o[c] = a[c] * (1.f - strength + strength * tone[c]);
        }
        break;
      }
      case Op::Rci: {
        const V3 a = in(0);
        const float st = std::clamp(n.param[0], 0.f, 1.f);
        for (int c = 0; c < 3; ++c) o[c] = a[c] + n.value[c] * st * 0.35f;
        break;
      }
      case Op::Output: break;
    }
    val[static_cast<std::size_t>(i)] = o;
  }
  const int out = g.outputId();
  if (out < 0) return r;
  const Node& on = g.nodes[static_cast<std::size_t>(out)];
  auto port = [&](int k, V3 def) { return on.in[k] >= 0 ? val[static_cast<std::size_t>(on.in[k])] : def; };
  r.albedo = port(kOutAlbedo, kDefAlbedo);
  r.emissive = port(kOutEmissive, kDefEmissive);
  r.roughness = port(kOutRoughness, V3{kDefRoughness, 0.f, 0.f})[0];
  r.metallic = port(kOutMetallic, V3{kDefMetallic, 0.f, 0.f})[0];
  r.opacity = port(kOutOpacity, V3{kDefOpacity, 0.f, 0.f})[0];
  return r;
}

// Numero em formato de codigo (ponto decimal, sem notacao de locale).
inline std::string num(float f) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.6f", static_cast<double>(f));
  return buf;
}

// Gera o corpo do shader para uma linguagem. `hlsl` escolhe os tipos e as funcoes (float3/lerp x vec3/mix).
// Devolve "" se o grafo for invalido (use validate() para ver os motivos).
inline std::string generate(const Graph& g, bool hlsl) {
  std::vector<std::string> errors;
  if (!validate(g, errors)) return std::string();
  const std::string V = hlsl ? "float3" : "vec3";
  const std::string LERP = hlsl ? "lerp" : "mix";
  auto ref = [](int i) { return "n" + std::to_string(i); };
  std::string s;
  s += hlsl ? "// Gerado pelo Shader Graph (HLSL). Nao editar a mao: altere o grafo e gere de novo.\n"
            : "// Gerado pelo Shader Graph (GLSL). Nao editar a mao: altere o grafo e gere de novo.\n";
  // Parametros: uv e tempo (material e particula), cor e temp da particula (zero no material).
  if (hlsl) s += "void ShaderGraphMain(float2 uv, float time, float3 particleColor, float particleTemp, out float3 albedo, out float3 emissive, out float roughness, out float metallic, out float opacity) {\n";
  else s += "void shaderGraphMain(vec2 uv, float time, vec3 particleColor, float particleTemp, out vec3 albedo, out vec3 emissive, out float roughness, out float metallic, out float opacity) {\n";
  for (int i : topoOrder(g)) {
    const Node& n = g.nodes[static_cast<std::size_t>(i)];
    const std::string id = ref(i);
    const std::string a = n.in[0] >= 0 ? ref(n.in[0]) : "";
    const std::string b = n.in[1] >= 0 ? ref(n.in[1]) : "";
    const std::string c = n.in[2] >= 0 ? ref(n.in[2]) : "";
    s += "  " + V + " " + id + " = ";
    switch (n.op) {
      case Op::Constant: s += V + "(" + num(n.value[0]) + ", " + num(n.value[1]) + ", " + num(n.value[2]) + ")"; break;
      case Op::Uv: s += V + "(uv, 0.0)"; break;
      case Op::Time: s += V + "(time, time, time)"; break;
      case Op::ParticleColor: s += "particleColor"; break;
      case Op::ParticleTemp: s += V + "(particleTemp, particleTemp, particleTemp)"; break;
      case Op::Multiply: s += a + " * " + b; break;
      case Op::Add: s += a + " + " + b; break;
      case Op::Mix: s += LERP + "(" + a + ", " + b + ", " + c + ".x)"; break;
      case Op::Sine: s += "sin(" + a + ")"; break;
      case Op::Clamp: s += "clamp(" + a + ", " + V + "(" + num(n.param[0]) + "), " + V + "(" + num(n.param[1]) + "))"; break;
      case Op::Ssp: {
        const std::string t = "clamp((uv.x + " + num(std::clamp(n.param[0], 0.f, 1.f)) + ") / " + num(1.f + std::clamp(n.param[0], 0.f, 1.f)) + ", 0.0, 1.0)";
        const std::string sh = V + "(" + num(n.sssShadow[0]) + ", " + num(n.sssShadow[1]) + ", " + num(n.sssShadow[2]) + ")";
        const std::string ne = V + "(" + num(n.sssNeutral[0]) + ", " + num(n.sssNeutral[1]) + ", " + num(n.sssNeutral[2]) + ")";
        const std::string hi = V + "(" + num(n.sssHighlight[0]) + ", " + num(n.sssHighlight[1]) + ", " + num(n.sssHighlight[2]) + ")";
        const std::string tone = "(" + t + " < 0.5 ? " + LERP + "(" + sh + ", " + ne + ", " + t + " * 2.0) : " + LERP + "(" + ne + ", " + hi + ", (" + t + " - 0.5) * 2.0))";
        s += LERP + "(" + a + ", " + a + " * " + tone + ", " + num(std::clamp(n.param[1], 0.f, 1.f)) + ")";
        break;
      }
      case Op::Rci: {
        const std::string tint = V + "(" + num(n.value[0]) + ", " + num(n.value[1]) + ", " + num(n.value[2]) + ")";
        s += a + " + " + tint + " * " + num(std::clamp(n.param[0], 0.f, 1.f) * 0.35f);
        break;
      }
      case Op::Output: break;
    }
    s += ";\n";
  }
  // Saida: entrada ligada usa o no; senao o padrao do material.
  const Node& on = g.nodes[static_cast<std::size_t>(g.outputId())];
  auto vec = [&](int k, V3 def) { return on.in[k] >= 0 ? ref(on.in[k]) : V + "(" + num(def[0]) + ", " + num(def[1]) + ", " + num(def[2]) + ")"; };
  auto scal = [&](int k, float def) { return on.in[k] >= 0 ? ref(on.in[k]) + ".x" : num(def); };
  s += "  albedo = " + vec(kOutAlbedo, kDefAlbedo) + ";\n";
  s += "  emissive = " + vec(kOutEmissive, kDefEmissive) + ";\n";
  s += "  roughness = " + scal(kOutRoughness, kDefRoughness) + ";\n";
  s += "  metallic = " + scal(kOutMetallic, kDefMetallic) + ";\n";
  s += "  opacity = " + scal(kOutOpacity, kDefOpacity) + ";\n";
  s += "}\n";
  return s;
}

// Grafo -> JSON (arquivo do projeto, ex.: Materials/nome.shadergraph.json). Cada no guarda o tipo, o rotulo, o valor,
// os limites do Clamp e as ligacoes (indice do no de origem, ou -1).
inline tool::Json toJson(const Graph& g) {
  tool::Json root = tool::Json::object();
  tool::Json nodes = tool::Json::array();
  for (const Node& n : g.nodes) {
    tool::Json o = tool::Json::object();
    o.set("op", static_cast<int>(n.op));
    o.set("name", n.name);
    tool::Json v = tool::Json::array();
    for (float f : n.value) v.push(static_cast<double>(f));
    o.set("value", v);
    o.set("min", static_cast<double>(n.param[0]));
    o.set("max", static_cast<double>(n.param[1]));
    tool::Json links = tool::Json::array();
    for (int k = 0; k < 5; ++k) links.push(n.in[k]);
    o.set("in", links);
    o.set("x", static_cast<double>(n.x));
    o.set("y", static_cast<double>(n.y));
    if (n.op == Op::Ssp) {
      auto arr3 = [&](const V3& vv) { tool::Json a = tool::Json::array(); for (float f : vv) a.push(static_cast<double>(f)); return a; };
      o.set("sssShadow", arr3(n.sssShadow));
      o.set("sssNeutral", arr3(n.sssNeutral));
      o.set("sssHighlight", arr3(n.sssHighlight));
      o.set("expanded", n.expanded);
    }
    nodes.push(o);
  }
  root.set("version", 1);
  root.set("nodes", nodes);
  return root;
}

// JSON -> grafo. Valores ausentes ficam nos padroes; ligacoes fora da faixa viram -1 (o validate() acusa o resto).
inline Graph fromJson(const tool::Json& root) {
  Graph g;
  const std::size_t count = root["nodes"].items().size();
  for (std::size_t i = 0; i < count; ++i) {
    const tool::Json& o = root["nodes"].items()[i];
    Node n;
    const int op = static_cast<int>(o["op"].asNumber(0.0));
    n.op = (op < 0 || op > static_cast<int>(Op::Rci)) ? Op::Constant : static_cast<Op>(op);
    n.name = o["name"].asString();
    const auto& vals = o["value"].items();
    for (std::size_t c = 0; c < 3 && c < vals.size(); ++c) n.value[c] = static_cast<float>(vals[c].asNumber(0.0));
    n.param[0] = static_cast<float>(o["min"].asNumber(0.0));
    n.param[1] = static_cast<float>(o["max"].asNumber(1.0));
    n.x = static_cast<float>(o["x"].asNumber(40.0));
    n.y = static_cast<float>(o["y"].asNumber(40.0));
    if (n.op == Op::Ssp) {
      auto rd3 = [&](const char* k, V3& dst) {
        const auto& it = o[k].items();
        for (std::size_t c = 0; c < 3 && c < it.size(); ++c) dst[c] = static_cast<float>(it[c].asNumber(dst[c]));
      };
      rd3("sssShadow", n.sssShadow);
      rd3("sssNeutral", n.sssNeutral);
      rd3("sssHighlight", n.sssHighlight);
      n.expanded = o["expanded"].asBool(false);
    }
    const auto& links = o["in"].items();
    for (std::size_t k = 0; k < 5 && k < links.size(); ++k) {
      const int src = static_cast<int>(links[k].asNumber(-1.0));
      n.in[k] = (src >= 0 && src < static_cast<int>(count)) ? src : -1;
    }
    g.nodes.push_back(n);
  }
  return g;
}

}  // namespace editor::shader_graph
