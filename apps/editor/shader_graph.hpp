#pragma once

// Shader Graph: grafo de nos (estilo Blender/Unity) que descreve um material. Esta parte e pura (sem SDL, sem ECS):
// modelo do grafo, validacao, avaliacao CPU (usada no preview) e geracao de codigo HLSL e GLSL.
//
// Tipos: cada no tem um tipo de valor (float, vec2, vec3 ou vec4). A ligacao converte sozinha: escalar vira vetor
// (splat), vetor maior vira menor (corta), vetor menor vira maior (completa com 0, e w = 1). Pinos "Any" (Multiply,
// Add, Mix...) seguem o maior tipo ligado nas entradas (sem ligacao nenhuma: vec3).
// Entrada solta usa o valor inline do no (Node::inl), ou a UV da malha / a normal da malha quando o pino pede isso.
// O no de saida (Output) recebe: albedo, emissao, rugosidade, metalico, opacidade e normal (mundo).
// Textura: o no guarda o caminho do asset (ou "@nome" de um parametro de textura). O codigo gerado recebe ate kMaxTex
// texturas (gTex0.., gSmp0..) e kMaxParam vec4 de parametros (gParam[]); a ordem vem de textureSlots()/paramBlock().
// Ordem: o codigo gerado segue a ordem topologica (dependencias antes do uso), sem ciclos.

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>

#include "tool/debug/debug.hpp"
#include "tool/core/json.hpp"   // salvar/carregar o grafo no projeto

namespace editor::shader_graph {

using V3 = std::array<float, 3>;
using V4 = std::array<float, 4>;

inline constexpr int kMaxIn = 6;       // maximo de entradas de um no (a saida usa as 6)
inline constexpr int kMaxTex = 4;      // texturas por grafo (gTex0..3)
inline constexpr int kMaxParam = 16;   // parametros vec4 no bloco gParam[]

// Tipo do valor: o numero de componentes. Any so existe em pinos (segue as ligacoes).
enum class Ty : int { Any = 0, Float = 1, V2 = 2, V3 = 3, V4 = 4 };
inline int comps(Ty t) { return static_cast<int>(t); }

// Operacoes de no. Os numeros vao no arquivo: so acrescentar no fim.
enum class Op : int {
  Constant = 0,   // cor fixa (value, vec3)
  Uv = 1,         // coordenadas UV da malha (vec2)
  Time = 2,       // tempo em segundos (uniforme do material)
  Multiply = 3,   // a * b
  Add = 4,        // a + b
  Mix = 5,        // mistura a -> b por t (float)
  Sine = 6,       // seno de cada componente
  Clamp = 7,      // limita a entre param[0] e param[1]
  Output = 8,     // saida do material (6 entradas, ver kOutAlbedo...)
  ParticleColor = 9,   // cor da particula (RGB, 0..1); so tem valor no grafo de particula
  ParticleTemp = 10,   // "temp" da particula (0..1); so no grafo de particula
  Ssp = 11,            // Subsurface Prismatic (curva de 3 tons: sombra, neutro, highlight, wrap, forca)
  Value = 12,          // numero fixo: float/vec2/vec3/vec4 (vtype, vec)
  TextureSample = 13,  // amostra uma textura: RGB, R, G, B, A
  NormalMap = 14,      // textura de normal -> normal no mundo (usa a TBN da malha)
  Parameter = 15,      // le um parametro do grafo pelo nome (pname)
  Noise = 16,          // ruido de valor (mode 0) ou de gradiente (mode 1)
  Voronoi = 17,        // distancia ao ponto mais proximo e id da celula
  Checker = 18,        // xadrez 0/1
  Gradient = 19,       // gradiente linear (mode 0) ou radial (mode 1)
  Panner = 20,         // UV + velocidade * tempo
  Rotator = 21,        // UV girada em torno de um centro por velocidade * tempo
  Flow = 22,           // UV deslocada por um vetor * velocidade * tempo (+ mapa de fluxo opcional)
};
inline constexpr int kOpCount = static_cast<int>(Op::Flow) + 1;

// Entradas da saida (indice em in[]).
inline constexpr int kOutAlbedo = 0, kOutEmissive = 1, kOutRoughness = 2, kOutMetallic = 3, kOutOpacity = 4, kOutNormal = 5;
// Padroes quando a entrada da saida nao esta ligada.
inline constexpr V3 kDefAlbedo{0.8f, 0.8f, 0.8f}, kDefEmissive{0.f, 0.f, 0.f};
inline constexpr float kDefRoughness = 0.5f, kDefMetallic = 0.f, kDefOpacity = 1.f;

// O que vale numa entrada solta: o valor inline do no, a UV da malha, ou a normal da malha (N da TBN).
enum class Fb : int { Inline = 0, Uv = 1, Normal = 2 };

struct PinSpec {
  const char* name = "";
  Ty ty = Ty::Float;
  V4 def{0.f, 0.f, 0.f, 0.f};
  Fb fb = Fb::Inline;
};
struct PinList {
  int n = 0;
  PinSpec p[kMaxIn];
};

inline V4 F4(float a, float b = 0.f, float c = 0.f, float d = 0.f) { return V4{a, b, c, d}; }
inline PinSpec P(const char* name, Ty ty, V4 def, Fb fb = Fb::Inline) { PinSpec s; s.name = name; s.ty = ty; s.def = def; s.fb = fb; return s; }
inline PinList mkPins(std::initializer_list<PinSpec> l) { PinList r; for (const PinSpec& s : l) if (r.n < kMaxIn) r.p[r.n++] = s; return r; }

// Entradas de cada no (nome, tipo, padrao inline). A ordem e a de Node::in[].
inline const PinList& pins(Op op) {
  static const PinList kNone = mkPins({});
  static const PinList kMul = mkPins({P("A", Ty::Any, F4(1.f)), P("B", Ty::Any, F4(1.f))});
  static const PinList kAdd = mkPins({P("A", Ty::Any, F4(0.f)), P("B", Ty::Any, F4(0.f))});
  static const PinList kMix = mkPins({P("A", Ty::Any, F4(0.f)), P("B", Ty::Any, F4(1.f)), P("T", Ty::Float, F4(0.5f))});
  static const PinList kOne = mkPins({P("A", Ty::Any, F4(0.f))});
  static const PinList kSsp = mkPins({P("A", Ty::V3, F4(0.8f, 0.8f, 0.8f))});
  static const PinList kOut = mkPins({P("Albedo", Ty::V3, F4(kDefAlbedo[0], kDefAlbedo[1], kDefAlbedo[2])),
                                      P("Emissive", Ty::V3, F4(kDefEmissive[0], kDefEmissive[1], kDefEmissive[2])),
                                      P("Roughness", Ty::Float, F4(kDefRoughness)), P("Metallic", Ty::Float, F4(kDefMetallic)),
                                      P("Opacity", Ty::Float, F4(kDefOpacity)), P("Normal", Ty::V3, F4(0.f, 0.f, 1.f), Fb::Normal)});
  static const PinList kTex = mkPins({P("UV", Ty::V2, F4(0.f), Fb::Uv), P("Tiling", Ty::V2, F4(1.f, 1.f)), P("Offset", Ty::V2, F4(0.f))});
  static const PinList kNrm = mkPins({P("UV", Ty::V2, F4(0.f), Fb::Uv), P("Strength", Ty::Float, F4(1.f)),
                                      P("Tiling", Ty::V2, F4(1.f, 1.f)), P("Offset", Ty::V2, F4(0.f))});
  static const PinList kNoise = mkPins({P("UV", Ty::V2, F4(0.f), Fb::Uv), P("Scale", Ty::Float, F4(5.f)), P("Offset", Ty::V2, F4(0.f))});
  static const PinList kChk = mkPins({P("UV", Ty::V2, F4(0.f), Fb::Uv), P("Scale", Ty::Float, F4(8.f)), P("Offset", Ty::V2, F4(0.f))});
  static const PinList kGrad = mkPins({P("UV", Ty::V2, F4(0.f), Fb::Uv), P("Scale", Ty::Float, F4(1.f)), P("Offset", Ty::V2, F4(0.f))});
  static const PinList kPan = mkPins({P("UV", Ty::V2, F4(0.f), Fb::Uv), P("Speed", Ty::V2, F4(0.1f, 0.f))});
  static const PinList kRot = mkPins({P("UV", Ty::V2, F4(0.f), Fb::Uv), P("Center", Ty::V2, F4(0.5f, 0.5f)), P("Speed", Ty::Float, F4(1.f))});
  static const PinList kFlow = mkPins({P("UV", Ty::V2, F4(0.f), Fb::Uv), P("Vector", Ty::V2, F4(0.1f, 0.1f)), P("Speed", Ty::Float, F4(1.f))});
  switch (op) {
    case Op::Multiply: return kMul;
    case Op::Add: return kAdd;
    case Op::Mix: return kMix;
    case Op::Sine: case Op::Clamp: return kOne;
    case Op::Ssp: return kSsp;
    case Op::Output: return kOut;
    case Op::TextureSample: return kTex;
    case Op::NormalMap: return kNrm;
    case Op::Noise: case Op::Voronoi: return kNoise;
    case Op::Checker: return kChk;
    case Op::Gradient: return kGrad;
    case Op::Panner: return kPan;
    case Op::Rotator: return kRot;
    case Op::Flow: return kFlow;
    default: return kNone;
  }
}

// Saidas de cada no: `swz` e o recorte do valor do no ("" = tudo). TextureSample guarda um vec4 e oferece RGB, R, G, B, A.
struct OutSpec { const char* name = ""; const char* swz = ""; };
struct OutList { int n = 1; OutSpec o[5]; };
inline const OutList& outs(Op op) {
  static const OutList kOne = [] { OutList l; l.n = 1; l.o[0] = {"", ""}; return l; }();
  static const OutList kNone = [] { OutList l; l.n = 0; return l; }();
  static const OutList kTexOut = [] {
    OutList l; l.n = 5;
    l.o[0] = {"RGB", "rgb"}; l.o[1] = {"R", "r"}; l.o[2] = {"G", "g"}; l.o[3] = {"B", "b"}; l.o[4] = {"A", "a"};
    return l;
  }();
  static const OutList kVor = [] { OutList l; l.n = 2; l.o[0] = {"Distance", "x"}; l.o[1] = {"Cell", "y"}; return l; }();
  switch (op) {
    case Op::Output: return kNone;
    case Op::TextureSample: return kTexOut;
    case Op::Voronoi: return kVor;
    default: return kOne;
  }
}
inline Ty outTy(Ty varType, const char* swz) { return swz[0] ? static_cast<Ty>(static_cast<int>(std::strlen(swz))) : varType; }

// Parametros do grafo (editaveis por material). Texture guarda o caminho em `tex`.
enum class PKind : int { Float = 0, Vec2 = 1, Vec3 = 2, Color = 3, Vec4 = 4, Texture = 5 };
inline Ty paramTy(PKind k) {
  switch (k) {
    case PKind::Float: case PKind::Texture: return Ty::Float;
    case PKind::Vec2: return Ty::V2;
    case PKind::Vec3: case PKind::Color: return Ty::V3;
    case PKind::Vec4: return Ty::V4;
  }
  return Ty::Float;
}
inline const char* paramKindName(PKind k) {
  switch (k) {
    case PKind::Float: return "Float";
    case PKind::Vec2: return "Vec2";
    case PKind::Vec3: return "Vec3";
    case PKind::Color: return "Color";
    case PKind::Vec4: return "Vec4";
    case PKind::Texture: return "Texture";
  }
  return "?";
}
struct Param {
  std::string name;
  PKind kind = PKind::Float;
  V4 value{0.f, 0.f, 0.f, 0.f};
  std::string tex;   // so Texture: caminho do asset
};

struct Node {
  Op op = Op::Constant;
  V3 value{1.f, 1.f, 1.f};      // Constant: a cor
  float param[2] = {0.f, 1.f};  // Clamp: minimo e maximo
  int in[kMaxIn] = {-1, -1, -1, -1, -1, -1};   // ids de outros nos (indice no grafo); -1 = nao ligado
  int inPin[kMaxIn] = {0, 0, 0, 0, 0, 0};      // qual saida do no de origem (TextureSample e Voronoi tem varias)
  V4 inl[kMaxIn] = {};                         // valor inline de cada entrada solta (padrao vem de pins())
  std::string name;             // rotulo mostrado na janela
  bool hasPos = true;           // false: o arquivo nao trazia x/y (o auto-layout decide o lugar)
  float x = 40.f, y = 40.f;     // posicao do no no canvas da janela (so layout; nao muda o resultado)
  V3 sssShadow{0.25f, 0.18f, 0.35f};
  V3 sssNeutral{0.7f, 0.6f, 0.55f};
  V3 sssHighlight{1.f, 0.95f, 0.8f};
  bool expanded = false;        // SSP: alterna entre quadrado compacto e painel expandido com todos os controles
  std::string tex;              // TextureSample/NormalMap/Flow: caminho do asset ou "@nome" de um parametro de textura
  std::string pname;            // Parameter: nome do parametro
  Ty vtype = Ty::Float;         // Value: tipo do numero
  V4 vec{0.f, 0.f, 0.f, 0.f};   // Value: o numero
  int mode = 0;                 // Noise: 0 valor, 1 gradiente; Gradient: 0 linear, 1 radial
};

struct Graph {
  std::vector<Node> nodes;
  std::vector<Param> params;
  // Adiciona um no e devolve o seu id (indice). Os valores inline comecam no padrao de cada pino.
  int add(Op op, const std::string& name) {
    Node n; n.op = op; n.name = name;
    const PinList& pl = pins(op);
    for (int k = 0; k < pl.n; ++k) n.inl[k] = pl.p[k].def;
    nodes.push_back(n);
    return static_cast<int>(nodes.size()) - 1;
  }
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
  // Indice do parametro com esse nome, ou -1.
  int findParam(const std::string& name) const {
    for (std::size_t i = 0; i < params.size(); ++i) if (params[i].name == name) return static_cast<int>(i);
    return -1;
  }
  // Cria o parametro, ou reaproveita o que ja tem esse nome (sem duplicata). Devolve o indice.
  int addParam(const std::string& name, PKind kind) {
    const int old = findParam(name);
    if (old >= 0) return old;
    Param p; p.name = name; p.kind = kind;
    if (kind == PKind::Color) p.value = F4(1.f, 1.f, 1.f, 1.f);
    params.push_back(p);
    return static_cast<int>(params.size()) - 1;
  }
  // Remove o parametro; os nos Parameter que o liam ficam com nome sem par (o validate avisa).
  void removeParam(int i) { if (i >= 0 && i < static_cast<int>(params.size())) params.erase(params.begin() + i); }
};

// Numero de entradas que cada no le.
inline int arity(Op op) { return pins(op).n; }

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
    case Op::Value: return "Value";
    case Op::TextureSample: return "Texture Sample";
    case Op::NormalMap: return "Normal Map";
    case Op::Parameter: return "Parameter";
    case Op::Noise: return "Noise";
    case Op::Voronoi: return "Voronoi";
    case Op::Checker: return "Checker";
    case Op::Gradient: return "Gradient";
    case Op::Panner: return "Panner";
    case Op::Rotator: return "Rotator";
    case Op::Flow: return "Flow / Motion Vector";
  }
  return "?";
}

// Categorias do menu "Add node": 0 Input, 1 Math, 2 Texture, 3 Noise, 4 Motion, 5 Output.
inline constexpr int kCategoryCount = 6;
inline const char* categoryName(int c) {
  static const char* names[kCategoryCount] = {"Input", "Math", "Texture", "Noise", "Motion", "Output"};
  return c >= 0 && c < kCategoryCount ? names[c] : "?";
}
inline int category(Op op) {
  switch (op) {
    case Op::Constant: case Op::Value: case Op::Uv: case Op::Time: case Op::ParticleColor: case Op::ParticleTemp: case Op::Parameter: return 0;
    case Op::Multiply: case Op::Add: case Op::Mix: case Op::Sine: case Op::Clamp: case Op::Ssp: return 1;
    case Op::TextureSample: case Op::NormalMap: return 2;
    case Op::Noise: case Op::Voronoi: case Op::Checker: case Op::Gradient: return 3;
    case Op::Panner: case Op::Rotator: case Op::Flow: return 4;
    case Op::Output: return 5;
  }
  return 0;
}
// Todos os nos do menu, ja agrupados por categoria (a ordem de cada grupo e a de exibicao).
inline const std::vector<Op>& addableOps() {
  static const std::vector<Op> ops{Op::Constant, Op::Value, Op::Uv, Op::Time, Op::Parameter, Op::ParticleColor, Op::ParticleTemp,
                                   Op::Multiply, Op::Add, Op::Mix, Op::Sine, Op::Clamp, Op::Ssp,
                                   Op::TextureSample, Op::NormalMap,
                                   Op::Noise, Op::Voronoi, Op::Checker, Op::Gradient,
                                   Op::Panner, Op::Rotator, Op::Flow,
                                   Op::Output};
  return ops;
}
// Busca da lista de nos: texto vazio casa tudo; senao basta o texto aparecer (sem maiusculas) no nome do no ou da categoria.
inline bool matchesSearch(Op op, const std::string& query) {
  if (query.empty()) return true;
  auto low = [](std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
  const std::string q = low(query);
  return low(opName(op)).find(q) != std::string::npos || low(categoryName(category(op))).find(q) != std::string::npos;
}

// Texturas que o grafo usa (so de nos que a saida alcanca). A chave e o texto do no ("@param" ou caminho); duas
// ocorrencias da mesma chave dividem o slot. Cabem kMaxTex.
struct TexSlot { std::string key, path; };

inline bool usesTexture(Op op) { return op == Op::TextureSample || op == Op::NormalMap || op == Op::Flow; }

// Caminho real da textura de um no: "@nome" pergunta ao parametro; senao e o proprio texto.
inline std::string texPath(const Graph& g, const Node& n) {
  if (!n.tex.empty() && n.tex[0] == '@') {
    const int p = g.findParam(n.tex.substr(1));
    return (p >= 0 && g.params[static_cast<std::size_t>(p)].kind == PKind::Texture) ? g.params[static_cast<std::size_t>(p)].tex : std::string();
  }
  return n.tex;
}

inline std::vector<int> topoOrder(const Graph& g);
inline std::vector<TexSlot> textureSlots(const Graph& g, const std::vector<int>& order);

// Confere o grafo: precisa de exatamente uma saida, nao pode ter ciclo, ligacoes validas, parametros existentes e dentro dos limites.
// Entrada solta nao e erro: vale o valor inline. Devolve true se estiver valido; os erros vao para `errors`.
inline bool validate(const Graph& g, std::vector<std::string>& errors) {
  errors.clear();
  int outputs = 0;
  for (const Node& n : g.nodes) if (n.op == Op::Output) ++outputs;
  if (outputs != 1) errors.push_back("the graph needs exactly one Material Output (found " + std::to_string(outputs) + ")");
  const int count = static_cast<int>(g.nodes.size());
  for (int i = 0; i < count; ++i) {
    const Node& n = g.nodes[static_cast<std::size_t>(i)];
    for (int k = 0; k < kMaxIn; ++k) {
      const int src = n.in[k];
      if (src == -1) continue;
      if (src < 0 || src >= count) { errors.push_back("node " + std::to_string(i) + " links to a missing node"); break; }
      if (src == i) { errors.push_back("node " + std::to_string(i) + " links to itself"); break; }
      const Node& sn = g.nodes[static_cast<std::size_t>(src)];
      if (outs(sn.op).n == 0) { errors.push_back("node " + std::to_string(i) + " reads from an Output node"); break; }
      if (n.inPin[k] < 0 || n.inPin[k] >= outs(sn.op).n) { errors.push_back("node " + std::to_string(i) + " links to a missing pin"); break; }
    }
    if (n.op == Op::Parameter) {
      const int p = g.findParam(n.pname);
      if (p < 0) errors.push_back("parameter '" + n.pname + "' does not exist");
      else if (g.params[static_cast<std::size_t>(p)].kind == PKind::Texture) errors.push_back("parameter '" + n.pname + "' is a texture: use @" + n.pname + " in a texture node");
    }
    if (usesTexture(n.op) && !n.tex.empty() && n.tex[0] == '@' && texPath(g, n).empty() && g.findParam(n.tex.substr(1)) < 0)
      errors.push_back("texture parameter '" + n.tex.substr(1) + "' does not exist");
  }
  for (std::size_t a = 0; a < g.params.size(); ++a)
    for (std::size_t b = a + 1; b < g.params.size(); ++b)
      if (g.params[a].name == g.params[b].name) { errors.push_back("duplicate parameter '" + g.params[a].name + "'"); break; }
  int plain = 0;
  for (const Param& p : g.params) if (p.kind != PKind::Texture) ++plain;
  if (plain > kMaxParam) errors.push_back("too many parameters (max " + std::to_string(kMaxParam) + ")");
  if (static_cast<int>(textureSlots(g, topoOrder(g)).size()) > kMaxTex) errors.push_back("too many textures (max " + std::to_string(kMaxTex) + ")");
  // Ciclo: busca em profundidade com marcacao (0 = novo, 1 = em visita, 2 = pronto).
  std::vector<int> mark(static_cast<std::size_t>(count), 0);
  bool cycle = false;
  auto visit = [&](auto&& self, int i) -> void {
    if (cycle || i < 0 || i >= count) return;
    if (mark[static_cast<std::size_t>(i)] == 1) { cycle = true; return; }
    if (mark[static_cast<std::size_t>(i)] == 2) return;
    mark[static_cast<std::size_t>(i)] = 1;
    const Node& n = g.nodes[static_cast<std::size_t>(i)];
    for (int k = 0; k < kMaxIn; ++k) if (n.in[k] >= 0) self(self, n.in[k]);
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
    for (int k = 0; k < kMaxIn; ++k) if (n.in[k] >= 0) self(self, n.in[k]);
    if (n.op != Op::Output) order.push_back(i);
  };
  const int out = g.outputId();
  if (out >= 0) visit(visit, out);
  return order;
}

// Slots de textura do grafo (ver TexSlot). `order` vem de topoOrder().
inline std::vector<TexSlot> textureSlots(const Graph& g, const std::vector<int>& order) {
  std::vector<TexSlot> slots;
  for (int i : order) {
    const Node& n = g.nodes[static_cast<std::size_t>(i)];
    if (!usesTexture(n.op) || n.tex.empty()) continue;
    bool have = false;
    for (const TexSlot& s : slots) have = have || s.key == n.tex;
    if (!have) slots.push_back({n.tex, texPath(g, n)});
  }
  return slots;
}
inline std::vector<TexSlot> textureSlots(const Graph& g) { return textureSlots(g, topoOrder(g)); }
inline int slotOf(const std::vector<TexSlot>& slots, const std::string& key) {
  for (std::size_t i = 0; i < slots.size(); ++i) if (slots[i].key == key) return static_cast<int>(i);
  return -1;
}

// Posicao do parametro dentro de gParam[] (so os que nao sao textura), ou -1.
inline int paramSlot(const Graph& g, const std::string& name) {
  int slot = 0;
  for (const Param& p : g.params) {
    if (p.kind == PKind::Texture) continue;
    if (p.name == name) return slot;
    ++slot;
  }
  return -1;
}
// Bloco gParam[] pronto para enviar a GPU (um vec4 por parametro que nao e textura, na ordem de paramSlot).
inline std::vector<V4> paramBlock(const Graph& g) {
  std::vector<V4> block;
  for (const Param& p : g.params) if (p.kind != PKind::Texture) block.push_back(p.value);
  return block;
}
// Muda o valor de um parametro pelo nome (o Inspector do material usa isto). False se nao existe.
inline bool setParamValue(Graph& g, const std::string& name, const V4& v) {
  const int i = g.findParam(name);
  if (i < 0) return false;
  g.params[static_cast<std::size_t>(i)].value = v;
  return true;
}

// ---- Valores tipados (CPU) -------------------------------------------------------------------------------------
struct Val {
  Ty t = Ty::Float;
  V4 v{0.f, 0.f, 0.f, 0.f};
};
inline Val mkVal(Ty t, float a = 0.f, float b = 0.f, float c = 0.f, float d = 0.f) { Val r; r.t = t; r.v = V4{a, b, c, d}; return r; }

// Conversao implicita: escalar -> splat; vetor maior -> corta; vetor menor -> completa com 0 (w = 1). Mesma regra do codigo gerado.
inline Val convVal(const Val& a, Ty to) {
  if (a.t == to || to == Ty::Any) return a;
  Val r; r.t = to;
  if (a.t == Ty::Float) { for (int i = 0; i < comps(to); ++i) r.v[static_cast<std::size_t>(i)] = a.v[0]; return r; }
  if (to == Ty::Float) { r.v[0] = a.v[0]; return r; }
  for (int i = 0; i < comps(to); ++i) r.v[static_cast<std::size_t>(i)] = i < comps(a.t) ? a.v[static_cast<std::size_t>(i)] : (i == 3 ? 1.f : 0.f);
  return r;
}
inline int swzIdx(char c) {
  switch (c) { case 'x': case 'r': return 0; case 'y': case 'g': return 1; case 'z': case 'b': return 2; default: return 3; }
}
inline Val applySwz(const Val& v, const char* swz) {
  if (!swz[0]) return v;
  Val r; r.t = static_cast<Ty>(static_cast<int>(std::strlen(swz)));
  for (int i = 0; i < comps(r.t); ++i) r.v[static_cast<std::size_t>(i)] = v.v[static_cast<std::size_t>(swzIdx(swz[i]))];
  return r;
}

// ---- Tipos resolvidos ------------------------------------------------------------------------------------------
// Tipo da saida (ja recortada) ligada na entrada k do no n. So chamar com a ligacao valida.
inline Ty srcPinTy(const Graph& g, const std::vector<Ty>& vt, const Node& n, int k) {
  const int src = n.in[k];
  const Node& s = g.nodes[static_cast<std::size_t>(src)];
  const OutList& ol = outs(s.op);
  const int pin = std::clamp(n.inPin[k], 0, std::max(0, ol.n - 1));
  return outTy(vt[static_cast<std::size_t>(src)], ol.o[pin].swz);
}
// Tipo da operacao dos nos com pinos Any: o maior tipo ligado (nenhum ligado: vec3).
inline Ty opType(const Graph& g, const std::vector<Ty>& vt, const Node& n) {
  int m = 0;
  const PinList& pl = pins(n.op);
  for (int k = 0; k < pl.n; ++k)
    if (pl.p[k].ty == Ty::Any && n.in[k] >= 0) m = std::max(m, comps(srcPinTy(g, vt, n, k)));
  return m ? static_cast<Ty>(m) : Ty::V3;
}
// Tipo do valor que o no guarda (a variavel gerada).
inline Ty varType(const Graph& g, const std::vector<Ty>& vt, const Node& n) {
  switch (n.op) {
    case Op::Constant: case Op::ParticleColor: case Op::Ssp: case Op::NormalMap: return Ty::V3;
    case Op::Uv: case Op::Voronoi: case Op::Panner: case Op::Rotator: case Op::Flow: return Ty::V2;
    case Op::Time: case Op::ParticleTemp: case Op::Noise: case Op::Checker: case Op::Gradient: return Ty::Float;
    case Op::Value: return n.vtype == Ty::Any ? Ty::Float : n.vtype;
    case Op::TextureSample: return Ty::V4;
    case Op::Parameter: { const int p = g.findParam(n.pname); return p >= 0 ? paramTy(g.params[static_cast<std::size_t>(p)].kind) : Ty::Float; }
    case Op::Multiply: case Op::Add: case Op::Mix: case Op::Sine: case Op::Clamp: return opType(g, vt, n);
    case Op::Output: return Ty::V3;
  }
  return Ty::V3;
}

// Plano de execucao: validacao + ordem + tipos. Calculado uma vez por grafo (o preview avalia muitos pixels com ele).
struct Plan {
  bool ok = false;
  std::vector<std::string> errors;
  std::vector<int> order;
  std::vector<Ty> varTy;
};
inline Plan makePlan(const Graph& g) {
  Plan p;
  p.ok = validate(g, p.errors);
  if (!p.ok) return p;
  p.order = topoOrder(g);
  p.varTy.assign(g.nodes.size(), Ty::V3);
  for (int i : p.order) p.varTy[static_cast<std::size_t>(i)] = varType(g, p.varTy, g.nodes[static_cast<std::size_t>(i)]);
  return p;
}

// Resultado da saida do material.
struct Result {
  V3 albedo = kDefAlbedo;
  V3 emissive = kDefEmissive;
  float roughness = kDefRoughness, metallic = kDefMetallic, opacity = kDefOpacity;
  V3 normal{0.f, 0.f, 1.f};   // normal no mundo (sem ligacao: o N da TBN do contexto)
};

// Entradas que o grafo recebe em tempo de execucao: a posicao no material (uv), o tempo e, nas particulas, a cor e o temp.
// Os campos novos ficam no fim para nao quebrar quem inicializa na ordem antiga.
struct Context {
  float u = 0.f, v = 0.f, time = 0.f;
  V3 particleColor{0.f, 0.f, 0.f};
  float particleTemp = 0.f;
  std::array<V3, 3> tbn{{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}}};   // linhas T, B, N (padrao: identidade)
  std::function<V4(const std::string& path, float u, float v)> sample;          // textura na CPU; vazio = branco
};

// ---- Ruido (as mesmas contas dos helpers HLSL/GLSL abaixo) ------------------------------------------------------
namespace noise {
inline float fract1(float x) { return x - std::floor(x); }
inline float hash(float x, float y) { return fract1(std::sin(x * 127.1f + y * 311.7f) * 43758.5453f); }
inline float smooth(float f) { return f * f * (3.f - 2.f * f); }
inline float lerp1(float a, float b, float t) { return a + (b - a) * t; }
inline float value(float px, float py) {
  const float ix = std::floor(px), iy = std::floor(py), fx = px - ix, fy = py - iy, ux = smooth(fx), uy = smooth(fy);
  return lerp1(lerp1(hash(ix, iy), hash(ix + 1.f, iy), ux), lerp1(hash(ix, iy + 1.f), hash(ix + 1.f, iy + 1.f), ux), uy);
}
inline float grad(float ix, float iy, float fx, float fy) {
  const float gx = hash(ix, iy) * 2.f - 1.f, gy = hash(ix + 19.19f, iy + 7.77f) * 2.f - 1.f;
  return gx * fx + gy * fy;
}
inline float gradient(float px, float py) {
  const float ix = std::floor(px), iy = std::floor(py), fx = px - ix, fy = py - iy, ux = smooth(fx), uy = smooth(fy);
  const float a = grad(ix, iy, fx, fy), b = grad(ix + 1.f, iy, fx - 1.f, fy), c = grad(ix, iy + 1.f, fx, fy - 1.f), d = grad(ix + 1.f, iy + 1.f, fx - 1.f, fy - 1.f);
  return std::clamp(0.5f + 0.7f * lerp1(lerp1(a, b, ux), lerp1(c, d, ux), uy), 0.f, 1.f);
}
// {distancia, id da celula}
inline std::array<float, 2> voronoi(float px, float py) {
  const float ix = std::floor(px), iy = std::floor(py), fx = px - ix, fy = py - iy;
  float md = 8.f, id = 0.f;
  for (int y = -1; y <= 1; ++y)
    for (int x = -1; x <= 1; ++x) {
      const float gx = static_cast<float>(x), gy = static_cast<float>(y);
      const float ox = hash(ix + gx, iy + gy), oy = hash(ix + gx + 19.19f, iy + gy + 7.77f);
      const float dx = gx + ox - fx, dy = gy + oy - fy, dd = dx * dx + dy * dy;
      if (dd < md) { md = dd; id = hash(ix + gx + 3.1f, iy + gy + 4.7f); }
    }
  return {std::sqrt(md), id};
}
inline float checker(float px, float py) { return fract1((std::floor(px) + std::floor(py)) * 0.5f) * 2.f; }
}  // namespace noise

// Avalia o grafo com um plano ja pronto. Plano invalido: devolve os padroes do material (nao trava a janela).
inline Result evaluate(const Graph& g, const Plan& pl, const Context& cx) {
  Result r;
  r.normal = cx.tbn[2];
  if (!pl.ok) return r;
  std::vector<Val> val(g.nodes.size());
  // Valor de uma entrada convertido para `want`: ligada = a saida do outro no; solta = UV/normal da malha ou o valor inline.
  auto inV = [&](const Node& n, int k, Ty want) -> Val {
    const PinSpec& ps = pins(n.op).p[k];
    if (n.in[k] >= 0) {
      const Node& s = g.nodes[static_cast<std::size_t>(n.in[k])];
      const OutList& ol = outs(s.op);
      const int pin = std::clamp(n.inPin[k], 0, std::max(0, ol.n - 1));
      return convVal(applySwz(val[static_cast<std::size_t>(n.in[k])], ol.o[pin].swz), want);
    }
    if (ps.fb == Fb::Uv) return convVal(mkVal(Ty::V2, cx.u, cx.v), want);
    if (ps.fb == Fb::Normal) return convVal(mkVal(Ty::V3, cx.tbn[2][0], cx.tbn[2][1], cx.tbn[2][2]), want);
    if (ps.ty == Ty::Any || ps.ty == Ty::Float) return convVal(mkVal(Ty::Float, n.inl[k][0]), want);
    Val v; v.t = ps.ty; v.v = n.inl[k];
    return convVal(v, want);
  };
  auto sampleAt = [&](const Node& n, float u, float v, const V4& dflt) -> V4 {
    const std::string path = texPath(g, n);
    if (path.empty() || !cx.sample) return dflt;
    return cx.sample(path, u, v);
  };
  for (int i : pl.order) {
    const Node& n = g.nodes[static_cast<std::size_t>(i)];
    const Ty vt = pl.varTy[static_cast<std::size_t>(i)];
    Val o; o.t = vt;
    switch (n.op) {
      case Op::Constant: o = mkVal(Ty::V3, n.value[0], n.value[1], n.value[2]); break;
      case Op::Uv: o = mkVal(Ty::V2, cx.u, cx.v); break;
      case Op::Time: o = mkVal(Ty::Float, cx.time); break;
      case Op::ParticleColor: o = mkVal(Ty::V3, cx.particleColor[0], cx.particleColor[1], cx.particleColor[2]); break;
      case Op::ParticleTemp: o = mkVal(Ty::Float, cx.particleTemp); break;
      case Op::Value: o.v = n.vec; break;
      case Op::Parameter: {
        const int p = g.findParam(n.pname);
        if (p >= 0) o.v = g.params[static_cast<std::size_t>(p)].value;
        break;
      }
      case Op::Multiply: { const Val a = inV(n, 0, vt), b = inV(n, 1, vt); for (std::size_t c = 0; c < 4; ++c) o.v[c] = a.v[c] * b.v[c]; break; }
      case Op::Add: { const Val a = inV(n, 0, vt), b = inV(n, 1, vt); for (std::size_t c = 0; c < 4; ++c) o.v[c] = a.v[c] + b.v[c]; break; }
      case Op::Mix: { const Val a = inV(n, 0, vt), b = inV(n, 1, vt), t = inV(n, 2, Ty::Float); for (std::size_t c = 0; c < 4; ++c) o.v[c] = a.v[c] + (b.v[c] - a.v[c]) * t.v[0]; break; }
      case Op::Sine: { const Val a = inV(n, 0, vt); for (std::size_t c = 0; c < 4; ++c) o.v[c] = std::sin(a.v[c]); break; }
      case Op::Clamp: {
        const Val a = inV(n, 0, vt);
        const float lo = std::min(n.param[0], n.param[1]), hi = std::max(n.param[0], n.param[1]);
        for (std::size_t c = 0; c < 4; ++c) o.v[c] = std::clamp(a.v[c], lo, hi);
        break;
      }
      case Op::Ssp: {
        const Val a = inV(n, 0, Ty::V3);
        const float wrap = std::clamp(n.param[0], 0.f, 1.f);
        const float strength = std::clamp(n.param[1], 0.f, 1.f);
        const float t = std::clamp((cx.u + wrap) / (1.f + wrap), 0.f, 1.f);
        for (std::size_t c = 0; c < 3; ++c) {
          const float tone = t < 0.5f ? (n.sssShadow[c] + (n.sssNeutral[c] - n.sssShadow[c]) * (t * 2.f))
                                      : (n.sssNeutral[c] + (n.sssHighlight[c] - n.sssNeutral[c]) * ((t - 0.5f) * 2.f));
          o.v[c] = a.v[c] * (1.f - strength + strength * tone);
        }
        break;
      }
      case Op::TextureSample: {
        const Val uv = inV(n, 0, Ty::V2), ti = inV(n, 1, Ty::V2), of = inV(n, 2, Ty::V2);
        o.v = sampleAt(n, uv.v[0] * ti.v[0] + of.v[0], uv.v[1] * ti.v[1] + of.v[1], V4{1.f, 1.f, 1.f, 1.f});
        break;
      }
      case Op::NormalMap: {
        const Val uv = inV(n, 0, Ty::V2), st = inV(n, 1, Ty::Float), ti = inV(n, 2, Ty::V2), of = inV(n, 3, Ty::V2);
        const V4 s = sampleAt(n, uv.v[0] * ti.v[0] + of.v[0], uv.v[1] * ti.v[1] + of.v[1], V4{0.5f, 0.5f, 1.f, 1.f});
        const float tx = (s[0] * 2.f - 1.f) * st.v[0], ty = (s[1] * 2.f - 1.f) * st.v[0], tz = s[2] * 2.f - 1.f;
        float w[3];
        for (std::size_t c = 0; c < 3; ++c) w[c] = tx * cx.tbn[0][c] + ty * cx.tbn[1][c] + tz * cx.tbn[2][c];
        const float len = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
        if (len > 1e-8f) o = mkVal(Ty::V3, w[0] / len, w[1] / len, w[2] / len);
        else o = mkVal(Ty::V3, cx.tbn[2][0], cx.tbn[2][1], cx.tbn[2][2]);
        break;
      }
      case Op::Noise: case Op::Voronoi: case Op::Checker: {
        const Val uv = inV(n, 0, Ty::V2), sc = inV(n, 1, Ty::Float), of = inV(n, 2, Ty::V2);
        const float px = uv.v[0] * sc.v[0] + of.v[0], py = uv.v[1] * sc.v[0] + of.v[1];
        if (n.op == Op::Noise) o = mkVal(Ty::Float, n.mode == 1 ? noise::gradient(px, py) : noise::value(px, py));
        else if (n.op == Op::Voronoi) { const auto vr = noise::voronoi(px, py); o = mkVal(Ty::V2, vr[0], vr[1]); }
        else o = mkVal(Ty::Float, noise::checker(px, py));
        break;
      }
      case Op::Gradient: {
        const Val uv = inV(n, 0, Ty::V2), sc = inV(n, 1, Ty::Float), of = inV(n, 2, Ty::V2);
        float f;
        if (n.mode == 1) {
          const float px = (uv.v[0] - 0.5f) * sc.v[0] + of.v[0], py = (uv.v[1] - 0.5f) * sc.v[0] + of.v[1];
          f = std::clamp(1.f - std::sqrt(px * px + py * py) * 2.f, 0.f, 1.f);
        } else {
          f = std::clamp(uv.v[0] * sc.v[0] + of.v[0], 0.f, 1.f);
        }
        o = mkVal(Ty::Float, f);
        break;
      }
      case Op::Panner: {
        const Val uv = inV(n, 0, Ty::V2), sp = inV(n, 1, Ty::V2);
        o = mkVal(Ty::V2, uv.v[0] + sp.v[0] * cx.time, uv.v[1] + sp.v[1] * cx.time);
        break;
      }
      case Op::Rotator: {
        const Val uv = inV(n, 0, Ty::V2), ce = inV(n, 1, Ty::V2), sp = inV(n, 2, Ty::Float);
        const float a = sp.v[0] * cx.time, s = std::sin(a), co = std::cos(a);
        const float dx = uv.v[0] - ce.v[0], dy = uv.v[1] - ce.v[1];
        o = mkVal(Ty::V2, dx * co - dy * s + ce.v[0], dx * s + dy * co + ce.v[1]);
        break;
      }
      case Op::Flow: {
        const Val uv = inV(n, 0, Ty::V2), ve = inV(n, 1, Ty::V2), sp = inV(n, 2, Ty::Float);
        float vx = ve.v[0], vy = ve.v[1];
        if (!n.tex.empty()) {
          const V4 fm = sampleAt(n, uv.v[0], uv.v[1], V4{0.5f, 0.5f, 0.5f, 1.f});
          vx += fm[0] * 2.f - 1.f;
          vy += fm[1] * 2.f - 1.f;
        }
        const float k = sp.v[0] * cx.time;
        o = mkVal(Ty::V2, uv.v[0] + vx * k, uv.v[1] + vy * k);
        break;
      }
      case Op::Output: break;
    }
    val[static_cast<std::size_t>(i)] = o;
  }
  const int out = g.outputId();
  if (out < 0) return r;
  const Node& on = g.nodes[static_cast<std::size_t>(out)];
  const Val alb = inV(on, kOutAlbedo, Ty::V3), emi = inV(on, kOutEmissive, Ty::V3), nrm = inV(on, kOutNormal, Ty::V3);
  for (std::size_t c = 0; c < 3; ++c) { r.albedo[c] = alb.v[c]; r.emissive[c] = emi.v[c]; r.normal[c] = nrm.v[c]; }
  const float nl = std::sqrt(r.normal[0] * r.normal[0] + r.normal[1] * r.normal[1] + r.normal[2] * r.normal[2]);
  if (nl > 1e-8f) for (float& c : r.normal) c /= nl;
  r.roughness = inV(on, kOutRoughness, Ty::Float).v[0];
  r.metallic = inV(on, kOutMetallic, Ty::Float).v[0];
  r.opacity = inV(on, kOutOpacity, Ty::Float).v[0];
  return r;
}
// Avalia o grafo com um contexto. Usado no preview e na particula por quad: mesmas regras que o codigo gerado.
inline Result evaluate(const Graph& g, const Context& cx) { return evaluate(g, makePlan(g), cx); }

// Numero em formato de codigo (ponto decimal, sem notacao de locale).
inline std::string num(float f) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.6f", static_cast<double>(f));
  return buf;
}

// ---- Geracao de codigo -----------------------------------------------------------------------------------------
namespace detail {
inline std::string tyName(Ty t) {
  switch (t) { case Ty::V2: return "float2"; case Ty::V3: return "float3"; case Ty::V4: return "float4"; default: return "float"; }
}
// Literal de um valor do tipo t (float: o numero; vetor: construtor com cada componente).
inline std::string lit(const V4& v, Ty t) {
  if (t == Ty::Float || t == Ty::Any) return num(v[0]);
  std::string s = tyName(t) + "(";
  for (int i = 0; i < comps(t); ++i) s += (i ? ", " : "") + num(v[static_cast<std::size_t>(i)]);
  return s + ")";
}
// Conversao implicita em texto (mesma regra de convVal). Sempre explicita: o HLSL nao alarga vetores sozinho.
inline std::string conv(const std::string& e, Ty from, Ty to) {
  if (from == to || to == Ty::Any) return e;
  if (from == Ty::Float) return tyName(to) + "(" + e + ")";
  if (to == Ty::Float) return "(" + e + ").x";
  if (comps(to) < comps(from)) return "(" + e + ")." + std::string("xyzw").substr(0, static_cast<std::size_t>(comps(to)));
  if (from == Ty::V2) return to == Ty::V3 ? tyName(to) + "(" + e + ", 0.0)" : tyName(to) + "(" + e + ", 0.0, 1.0)";
  return tyName(to) + "(" + e + ", 1.0)";   // vec3 -> vec4
}
inline void replaceAll(std::string& s, const std::string& from, const std::string& to) {
  for (std::size_t p = s.find(from); p != std::string::npos; p = s.find(from, p + to.size())) s.replace(p, from.size(), to);
}
// O codigo e montado em HLSL; para GLSL so os nomes mudam (as partes que diferem de verdade ja saem por linguagem).
inline void toGlsl(std::string& s) {
  replaceAll(s, "float2", "vec2");
  replaceAll(s, "float3", "vec3");
  replaceAll(s, "float4", "vec4");
  replaceAll(s, "frac(", "fract(");
  replaceAll(s, "lerp(", "mix(");
}
// Funcoes auxiliares de ruido/padrao/rotacao (emitidas so quando algum no usa; escritas em HLSL).
inline const char* kHelperHash =
    "float sgHash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }\n"
    "float2 sgHash2(float2 p) { return float2(sgHash(p), sgHash(p + float2(19.19, 7.77))); }\n";
inline const char* kHelperValue =
    "float sgValueNoise(float2 p) {\n"
    "  float2 i = floor(p); float2 f = frac(p); float2 u = f * f * (3.0 - 2.0 * f);\n"
    "  return lerp(lerp(sgHash(i), sgHash(i + float2(1.0, 0.0)), u.x), lerp(sgHash(i + float2(0.0, 1.0)), sgHash(i + float2(1.0, 1.0)), u.x), u.y);\n"
    "}\n";
inline const char* kHelperGradient =
    "float sgGradientNoise(float2 p) {\n"
    "  float2 i = floor(p); float2 f = frac(p); float2 u = f * f * (3.0 - 2.0 * f);\n"
    "  float a = dot(sgHash2(i) * 2.0 - 1.0, f);\n"
    "  float b = dot(sgHash2(i + float2(1.0, 0.0)) * 2.0 - 1.0, f - float2(1.0, 0.0));\n"
    "  float c = dot(sgHash2(i + float2(0.0, 1.0)) * 2.0 - 1.0, f - float2(0.0, 1.0));\n"
    "  float d = dot(sgHash2(i + float2(1.0, 1.0)) * 2.0 - 1.0, f - float2(1.0, 1.0));\n"
    "  return clamp(0.5 + 0.7 * lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y), 0.0, 1.0);\n"
    "}\n";
inline const char* kHelperVoronoi =
    "float2 sgVoronoi(float2 p) {\n"
    "  float2 i = floor(p); float2 f = frac(p); float md = 8.0; float id = 0.0;\n"
    "  for (int y = -1; y <= 1; y++) {\n"
    "    for (int x = -1; x <= 1; x++) {\n"
    "      float2 g = float2(float(x), float(y)); float2 d = g + sgHash2(i + g) - f; float dd = dot(d, d);\n"
    "      if (dd < md) { md = dd; id = sgHash(i + g + float2(3.1, 4.7)); }\n"
    "    }\n"
    "  }\n"
    "  return float2(sqrt(md), id);\n"
    "}\n";
inline const char* kHelperChecker = "float sgChecker(float2 p) { float2 i = floor(p); return frac((i.x + i.y) * 0.5) * 2.0; }\n";
inline const char* kHelperRotate =
    "float2 sgRotate(float2 uv, float2 c, float a) {\n"
    "  float s = sin(a); float co = cos(a); float2 d = uv - c;\n"
    "  return float2(d.x * co - d.y * s, d.x * s + d.y * co) + c;\n"
    "}\n";
}  // namespace detail

// Assinatura de ShaderGraphMain / shaderGraphMain. Textura e sampler entram como parametros (GLSL: sampler2D unico).
// HLSL: tbn tem as linhas T, B, N (usa mul(v, tbn)); GLSL: as colunas sao T, B, N (usa tbn * v). Nos dois, tbn[2] e a normal.
inline std::string mainSignature(bool hlsl) {
  std::string s = hlsl ? "void ShaderGraphMain(float2 uv, float time, float3 particleColor, float particleTemp, float3x3 tbn, float4 gParam["
                       : "void shaderGraphMain(vec2 uv, float time, vec3 particleColor, float particleTemp, mat3 tbn, vec4 gParam[";
  s += std::to_string(kMaxParam) + "]";
  for (int i = 0; i < kMaxTex; ++i) {
    const std::string n = std::to_string(i);
    s += hlsl ? ", Texture2D gTex" + n + ", SamplerState gSmp" + n : ", sampler2D gTex" + n;
  }
  s += hlsl ? ", out float3 albedo, out float3 emissive, out float roughness, out float metallic, out float opacity, out float3 normal)"
            : ", out vec3 albedo, out vec3 emissive, out float roughness, out float metallic, out float opacity, out vec3 normal)";
  return s;
}
// Chamada que o shader do material cola (os nomes sao os das variaveis do host).
inline std::string mainCall(bool hlsl) {
  std::string s = hlsl ? "ShaderGraphMain(uv, time, particleColor, particleTemp, tbn, gParam" : "shaderGraphMain(uv, time, particleColor, particleTemp, tbn, gParam";
  for (int i = 0; i < kMaxTex; ++i) {
    const std::string n = std::to_string(i);
    s += hlsl ? ", gTex" + n + ", gSmp" + n : ", gTex" + n;
  }
  return s + ", albedo, emissive, roughness, metallic, opacity, normal);";
}

// Gera o corpo do shader para uma linguagem. `hlsl` escolhe os tipos e as funcoes (float3/lerp x vec3/mix).
// Devolve "" se o grafo for invalido (use validate() para ver os motivos).
inline std::string generate(const Graph& g, bool hlsl) {
  const Plan pl = makePlan(g);
  if (!pl.ok) return std::string();
  using namespace detail;
  const std::vector<TexSlot> slots = textureSlots(g, pl.order);
  auto ref = [](int i) { return "n" + std::to_string(i); };
  bool needHash = false, needValue = false, needGrad = false, needVor = false, needChk = false, needRot = false;
  std::string body;

  // Expressao de uma entrada convertida para `want` (ligada = saida do outro no; solta = UV/normal da malha ou valor inline).
  auto inE = [&](const Node& n, int k, Ty want) -> std::string {
    const PinSpec& ps = pins(n.op).p[k];
    if (n.in[k] >= 0) {
      const Node& sn = g.nodes[static_cast<std::size_t>(n.in[k])];
      const OutList& ol = outs(sn.op);
      const int pin = std::clamp(n.inPin[k], 0, std::max(0, ol.n - 1));
      const char* swz = ol.o[pin].swz;
      const std::string e = ref(n.in[k]) + (swz[0] ? std::string(".") + swz : std::string());
      return conv(e, outTy(pl.varTy[static_cast<std::size_t>(n.in[k])], swz), want);
    }
    if (ps.fb == Fb::Uv) return conv("uv", Ty::V2, want);
    if (ps.fb == Fb::Normal) return conv("tbn[2]", Ty::V3, want);
    const Ty it = (ps.ty == Ty::Any) ? Ty::Float : ps.ty;
    return conv(lit(n.inl[k], it), it, want);
  };
  auto sampleE = [&](int slot, const std::string& uvx) {
    const std::string i = std::to_string(slot);
    return hlsl ? "gTex" + i + ".Sample(gSmp" + i + ", " + uvx + ")" : "texture(gTex" + i + ", " + uvx + ")";
  };
  // UV de textura: uv * tiling + offset.
  auto tiledUv = [&](const Node& n, int uvK, int tileK, int offK) {
    return "(" + inE(n, uvK, Ty::V2) + ") * (" + inE(n, tileK, Ty::V2) + ") + (" + inE(n, offK, Ty::V2) + ")";
  };

  for (int i : pl.order) {
    const Node& n = g.nodes[static_cast<std::size_t>(i)];
    const Ty vt = pl.varTy[static_cast<std::size_t>(i)];
    const std::string id = ref(i);
    const std::string decl = "  " + tyName(vt) + " " + id + " = ";
    std::string e;
    switch (n.op) {
      case Op::Constant: e = lit(V4{n.value[0], n.value[1], n.value[2], 0.f}, Ty::V3); break;
      case Op::Uv: e = "uv"; break;
      case Op::Time: e = "time"; break;
      case Op::ParticleColor: e = "particleColor"; break;
      case Op::ParticleTemp: e = "particleTemp"; break;
      case Op::Value: e = lit(n.vec, vt); break;
      case Op::Parameter: {
        const int slot = paramSlot(g, n.pname);
        e = "gParam[" + std::to_string(slot) + "]";
        if (vt != Ty::V4) e += std::string(".") + std::string("xyzw").substr(0, static_cast<std::size_t>(comps(vt)));
        break;
      }
      case Op::Multiply: e = inE(n, 0, vt) + " * " + inE(n, 1, vt); break;
      case Op::Add: e = inE(n, 0, vt) + " + " + inE(n, 1, vt); break;
      case Op::Mix: e = "lerp(" + inE(n, 0, vt) + ", " + inE(n, 1, vt) + ", " + inE(n, 2, Ty::Float) + ")"; break;
      case Op::Sine: e = "sin(" + inE(n, 0, vt) + ")"; break;
      case Op::Clamp: {
        const std::string lo = vt == Ty::Float ? num(n.param[0]) : tyName(vt) + "(" + num(n.param[0]) + ")";
        const std::string hi = vt == Ty::Float ? num(n.param[1]) : tyName(vt) + "(" + num(n.param[1]) + ")";
        e = "clamp(" + inE(n, 0, vt) + ", " + lo + ", " + hi + ")";
        break;
      }
      case Op::Ssp: {
        const std::string a = inE(n, 0, Ty::V3);
        const float wrap = std::clamp(n.param[0], 0.f, 1.f);
        const std::string t = "clamp((uv.x + " + num(wrap) + ") / " + num(1.f + wrap) + ", 0.0, 1.0)";
        const std::string sh = lit(V4{n.sssShadow[0], n.sssShadow[1], n.sssShadow[2], 0.f}, Ty::V3);
        const std::string ne = lit(V4{n.sssNeutral[0], n.sssNeutral[1], n.sssNeutral[2], 0.f}, Ty::V3);
        const std::string hi = lit(V4{n.sssHighlight[0], n.sssHighlight[1], n.sssHighlight[2], 0.f}, Ty::V3);
        const std::string tone = "(" + t + " < 0.5 ? lerp(" + sh + ", " + ne + ", " + t + " * 2.0) : lerp(" + ne + ", " + hi + ", (" + t + " - 0.5) * 2.0))";
        e = "lerp(" + a + ", " + a + " * " + tone + ", " + num(std::clamp(n.param[1], 0.f, 1.f)) + ")";
        break;
      }
      case Op::TextureSample: {
        const int slot = n.tex.empty() ? -1 : slotOf(slots, n.tex);
        e = slot < 0 ? "float4(1.0, 1.0, 1.0, 1.0)" : sampleE(slot, tiledUv(n, 0, 1, 2));
        break;
      }
      case Op::NormalMap: {
        const int slot = n.tex.empty() ? -1 : slotOf(slots, n.tex);
        // Amostra uma vez, desempacota (rgb*2-1), aplica a forca em xy e leva da tangente para o mundo pela TBN.
        body += "  float4 " + id + "_s = " + (slot < 0 ? std::string("float4(0.5, 0.5, 1.0, 1.0)") : sampleE(slot, tiledUv(n, 0, 2, 3))) + ";\n";
        const std::string t = "float3((" + id + "_s.xy * 2.0 - 1.0) * " + inE(n, 1, Ty::Float) + ", " + id + "_s.z * 2.0 - 1.0)";
        e = hlsl ? "sgSafeNormalize(mul(" + t + ", tbn))" : "sgSafeNormalize(tbn * " + t + ")";
        break;
      }
      case Op::Noise: case Op::Voronoi: case Op::Checker: {
        const std::string p = "(" + inE(n, 0, Ty::V2) + ") * (" + inE(n, 1, Ty::Float) + ") + (" + inE(n, 2, Ty::V2) + ")";
        needHash = needHash || n.op != Op::Checker;
        if (n.op == Op::Noise) { (n.mode == 1 ? needGrad : needValue) = true; e = std::string(n.mode == 1 ? "sgGradientNoise(" : "sgValueNoise(") + p + ")"; }
        else if (n.op == Op::Voronoi) { needVor = true; e = "sgVoronoi(" + p + ")"; }
        else { needChk = true; e = "sgChecker(" + p + ")"; }
        break;
      }
      case Op::Gradient: {
        if (n.mode == 1) e = "clamp(1.0 - length((" + inE(n, 0, Ty::V2) + " - float2(0.5, 0.5)) * (" + inE(n, 1, Ty::Float) + ") + (" + inE(n, 2, Ty::V2) + ")) * 2.0, 0.0, 1.0)";
        else e = "clamp(((" + inE(n, 0, Ty::V2) + ") * (" + inE(n, 1, Ty::Float) + ") + (" + inE(n, 2, Ty::V2) + ")).x, 0.0, 1.0)";
        break;
      }
      case Op::Panner: e = "(" + inE(n, 0, Ty::V2) + ") + (" + inE(n, 1, Ty::V2) + ") * time"; break;
      case Op::Rotator: needRot = true; e = "sgRotate(" + inE(n, 0, Ty::V2) + ", " + inE(n, 1, Ty::V2) + ", (" + inE(n, 2, Ty::Float) + ") * time)"; break;
      case Op::Flow: {
        std::string vec = "(" + inE(n, 1, Ty::V2) + ")";
        const int slot = n.tex.empty() ? -1 : slotOf(slots, n.tex);
        if (slot >= 0) vec += " + (" + sampleE(slot, inE(n, 0, Ty::V2)) + ").xy * 2.0 - float2(1.0, 1.0)";
        e = "(" + inE(n, 0, Ty::V2) + ") + (" + vec + ") * ((" + inE(n, 2, Ty::Float) + ") * time)";
        break;
      }
      case Op::Output: break;
    }
    body += decl + e + ";\n";
  }
  // Saida: entrada ligada usa o no; senao o valor inline (ou a normal da malha).
  const Node& on = g.nodes[static_cast<std::size_t>(g.outputId())];
  body += "  albedo = " + inE(on, kOutAlbedo, Ty::V3) + ";\n";
  body += "  emissive = " + inE(on, kOutEmissive, Ty::V3) + ";\n";
  body += "  roughness = " + inE(on, kOutRoughness, Ty::Float) + ";\n";
  body += "  metallic = " + inE(on, kOutMetallic, Ty::Float) + ";\n";
  body += "  opacity = " + inE(on, kOutOpacity, Ty::Float) + ";\n";
  body += "  normal = sgSafeNormalize(" + inE(on, kOutNormal, Ty::V3) + ");\n";
  body += "}\n";

  std::string s;
  s += hlsl ? "// Gerado pelo Shader Nodes (HLSL). Nao editar a mao: altere o grafo e gere de novo.\n"
            : "// Gerado pelo Shader Nodes (GLSL). Nao editar a mao: altere o grafo e gere de novo.\n";
  s += "float3 sgSafeNormalize(float3 v) { float d = dot(v, v); return d > 1e-12 ? normalize(v) : float3(0.0, 0.0, 1.0); }\n";
  if (needHash || needValue || needGrad || needVor) s += kHelperHash;
  if (needValue) s += kHelperValue;
  if (needGrad) s += kHelperGradient;
  if (needVor) s += kHelperVoronoi;
  if (needChk) s += kHelperChecker;
  if (needRot) s += kHelperRotate;
  std::string text = s + "@SIG@ {\n  float gTime = time;\n" + body;
  if (!hlsl) toGlsl(text);
  replaceAll(text, "@SIG@", mainSignature(hlsl));   // a assinatura ja sai na linguagem certa
  return text;
}

// ---- Arquivo ---------------------------------------------------------------------------------------------------
// Grafo -> JSON (arquivo do projeto, ex.: Materials/nome.shadernodes.json ou .shadergraph.json). Cada no guarda o tipo, o rotulo, o valor,
// os limites do Clamp, as ligacoes (indice do no de origem, ou -1 + qual saida) e o valor inline de cada entrada.
inline tool::Json toJson(const Graph& g) {
  tool::Json root = tool::Json::object();
  tool::Json nodes = tool::Json::array();
  auto arr = [](const float* f, int n) { tool::Json a = tool::Json::array(); for (int i = 0; i < n; ++i) a.push(static_cast<double>(f[i])); return a; };
  for (const Node& n : g.nodes) {
    tool::Json o = tool::Json::object();
    o.set("op", static_cast<int>(n.op));
    o.set("name", n.name);
    o.set("value", arr(n.value.data(), 3));
    o.set("min", static_cast<double>(n.param[0]));
    o.set("max", static_cast<double>(n.param[1]));
    tool::Json links = tool::Json::array(), pinIdx = tool::Json::array(), inl = tool::Json::array();
    for (int k = 0; k < kMaxIn; ++k) {
      links.push(n.in[k]);
      pinIdx.push(n.inPin[k]);
      inl.push(arr(n.inl[k].data(), 4));
    }
    o.set("in", links);
    o.set("pin", pinIdx);
    o.set("inl", inl);
    o.set("x", static_cast<double>(n.x));
    o.set("y", static_cast<double>(n.y));
    if (n.op == Op::Ssp) {
      o.set("sssShadow", arr(n.sssShadow.data(), 3));
      o.set("sssNeutral", arr(n.sssNeutral.data(), 3));
      o.set("sssHighlight", arr(n.sssHighlight.data(), 3));
      o.set("expanded", n.expanded);
    }
    if (usesTexture(n.op)) o.set("tex", n.tex);
    if (n.op == Op::Parameter) o.set("pname", n.pname);
    if (n.op == Op::Value) { o.set("vtype", comps(n.vtype)); o.set("vec", arr(n.vec.data(), 4)); }
    if (n.op == Op::Noise || n.op == Op::Gradient) o.set("mode", n.mode);
    nodes.push(o);
  }
  tool::Json params = tool::Json::array();
  for (const Param& p : g.params) {
    tool::Json o = tool::Json::object();
    o.set("name", p.name);
    o.set("kind", static_cast<int>(p.kind));
    o.set("value", arr(p.value.data(), 4));
    if (p.kind == PKind::Texture) o.set("tex", p.tex);
    params.push(o);
  }
  root.set("version", 2);
  root.set("nodes", nodes);
  root.set("params", params);
  return root;
}

// Tipo do bloco. O que esta versao nao conhece (arquivo mais novo) vira cor fixa, com aviso.
inline Op readOp(const tool::Json& o) {
  const int op = static_cast<int>(o["op"].asNumber(0.0));
  if (op >= 0 && op < kOpCount) return static_cast<Op>(op);
  tool::debug().report("TOOL-W177", tool::Severity::Warning, "Shader Graph: esta versao nao conhece o bloco '" + o["name"].asString() +
                       "' (tipo " + std::to_string(op) + "). Ele virou uma cor fixa, e salvar o grafo perde o bloco original.");
  return Op::Constant;
}

// JSON -> grafo. Valores ausentes ficam nos padroes; ligacoes fora da faixa viram -1 (o validate() acusa o resto).
// Arquivos antigos (5 entradas, sem inline) carregam normalmente: os padroes dos pinos entram no lugar.
inline Graph fromJson(const tool::Json& root) {
  Graph g;
  const std::size_t count = root["nodes"].items().size();
  auto rd = [](const tool::Json& a, float* dst, int n) {
    const auto& it = a.items();
    for (std::size_t c = 0; c < static_cast<std::size_t>(n) && c < it.size(); ++c) dst[c] = static_cast<float>(it[c].asNumber(dst[c]));
  };
  for (std::size_t i = 0; i < count; ++i) {
    const tool::Json& o = root["nodes"].items()[i];
    Node n;
    n.op = readOp(o);
    const PinList& pl = pins(n.op);
    for (int k = 0; k < pl.n; ++k) n.inl[k] = pl.p[k].def;
    n.name = o["name"].asString();
    rd(o["value"], n.value.data(), 3);
    n.param[0] = static_cast<float>(o["min"].asNumber(0.0));
    n.param[1] = static_cast<float>(o["max"].asNumber(1.0));
    n.hasPos = o.has("x") && o.has("y");
    n.x = static_cast<float>(o["x"].asNumber(40.0));
    n.y = static_cast<float>(o["y"].asNumber(40.0));
    if (n.op == Op::Ssp) {
      rd(o["sssShadow"], n.sssShadow.data(), 3);
      rd(o["sssNeutral"], n.sssNeutral.data(), 3);
      rd(o["sssHighlight"], n.sssHighlight.data(), 3);
      n.expanded = o["expanded"].asBool(false);
    }
    n.tex = o["tex"].asString();
    n.pname = o["pname"].asString();
    if (o.has("vtype")) {
      const int vt = static_cast<int>(o["vtype"].asNumber(1.0));
      n.vtype = (vt >= 1 && vt <= 4) ? static_cast<Ty>(vt) : Ty::Float;
    }
    rd(o["vec"], n.vec.data(), 4);
    n.mode = static_cast<int>(o["mode"].asNumber(0.0));
    const auto& links = o["in"].items();
    const auto& pinIdx = o["pin"].items();
    const auto& inl = o["inl"].items();
    for (std::size_t k = 0; k < static_cast<std::size_t>(kMaxIn); ++k) {
      if (k < links.size()) {
        const int src = static_cast<int>(links[k].asNumber(-1.0));
        n.in[k] = (src >= 0 && src < static_cast<int>(count)) ? src : -1;
      }
      if (k < pinIdx.size()) n.inPin[k] = std::max(0, static_cast<int>(pinIdx[k].asNumber(0.0)));
      if (k < inl.size()) rd(inl[k], n.inl[k].data(), 4);
    }
    g.nodes.push_back(n);
  }
  for (const tool::Json& o : root["params"].items()) {
    Param p;
    p.name = o["name"].asString();
    const int kind = static_cast<int>(o["kind"].asNumber(0.0));
    p.kind = (kind >= 0 && kind <= static_cast<int>(PKind::Texture)) ? static_cast<PKind>(kind) : PKind::Float;
    rd(o["value"], p.value.data(), 4);
    p.tex = o["tex"].asString();
    g.params.push_back(p);
  }
  return g;
}

}  // namespace editor::shader_graph
