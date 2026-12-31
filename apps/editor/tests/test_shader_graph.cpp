// Shader Graph (shader_graph.hpp): tipos, valores inline, nos novos (textura, normal, ruido, movimento), parametros,
// codigo HLSL/GLSL e avaliador CPU do preview. Sem janela e sem GPU.
#include "shader_graph.hpp"
#include "tool/core/log.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

namespace {
int run = 0, failed = 0;
void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr); }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)

namespace sg = editor::shader_graph;
using sg::Op;

bool has(const std::string& s, const std::string& what) { return s.find(what) != std::string::npos; }
bool approx(float a, float b, float eps = 1e-4f) { return std::abs(a - b) <= eps; }

// Grafo com um no ligado ao albedo da saida (o no ja vem com os valores padrao dos pinos).
sg::Graph oneNode(Op op, int* nodeId = nullptr) {
  sg::Graph g;
  const int n = g.add(op, sg::opName(op));
  const int o = g.add(Op::Output, "Material Output");
  g.nodes[static_cast<std::size_t>(o)].in[sg::kOutAlbedo] = n;
  if (nodeId) *nodeId = n;
  return g;
}
sg::Node& node(sg::Graph& g, int i) { return g.nodes[static_cast<std::size_t>(i)]; }
}  // namespace

int main() {
  // ---- Tipos e conversao implicita ----
  {
    sg::Graph g;
    const int v = g.add(Op::Value, "v");   // float 0.5
    node(g, v).vtype = sg::Ty::Float;
    node(g, v).vec = sg::F4(0.5f);
    const int o = g.add(Op::Output, "out");
    node(g, o).in[sg::kOutAlbedo] = v;      // float -> vec3: splat
    node(g, o).in[sg::kOutRoughness] = v;   // float -> float
    const std::string h = sg::generate(g, true), l = sg::generate(g, false);
    CHECK(has(h, "float n0 = 0.500000;"));
    CHECK(has(h, "albedo = float3(n0);") && has(h, "roughness = n0;"));
    CHECK(has(l, "float n0 = 0.500000;") && has(l, "albedo = vec3(n0);"));
    const sg::Result r = sg::evaluate(g, sg::Context{});
    CHECK(approx(r.albedo[0], 0.5f) && approx(r.albedo[1], 0.5f) && approx(r.albedo[2], 0.5f) && approx(r.roughness, 0.5f));

    // vec3 -> float (corta no x), vec4 -> vec3 (corta w), vec2 -> vec3 (completa com 0)
    sg::Graph t;
    const int c = t.add(Op::Value, "c");
    node(t, c).vtype = sg::Ty::V4;
    node(t, c).vec = sg::F4(0.1f, 0.2f, 0.3f, 0.9f);
    const int to = t.add(Op::Output, "out");
    node(t, to).in[sg::kOutAlbedo] = c;      // vec4 -> vec3
    node(t, to).in[sg::kOutRoughness] = c;   // vec4 -> float
    const std::string th = sg::generate(t, true);
    CHECK(has(th, "float4 n0 = float4(0.100000, 0.200000, 0.300000, 0.900000);"));
    CHECK(has(th, "albedo = (n0).xyz;") && has(th, "roughness = (n0).x;"));
    const sg::Result tr = sg::evaluate(t, sg::Context{});
    CHECK(approx(tr.albedo[2], 0.3f) && approx(tr.roughness, 0.1f));

    sg::Graph u;
    const int uv = u.add(Op::Uv, "uv");
    const int uo = u.add(Op::Output, "out");
    node(u, uo).in[sg::kOutAlbedo] = uv;
    CHECK(has(sg::generate(u, true), "albedo = float3(n0, 0.0);") && has(sg::generate(u, false), "albedo = vec3(n0, 0.0);"));
    const sg::Result ur = sg::evaluate(u, sg::Context{0.25f, 0.75f, 0.f, {0.f, 0.f, 0.f}, 0.f});
    CHECK(approx(ur.albedo[0], 0.25f) && approx(ur.albedo[1], 0.75f) && approx(ur.albedo[2], 0.f));

    // Multiply de float com vec3: o tipo da operacao e o maior (vec3), o escalar vira splat
    sg::Graph m;
    const int f = m.add(Op::Value, "f");
    node(m, f).vec = sg::F4(2.f);
    const int col = m.add(Op::Constant, "col");
    node(m, col).value = {0.5f, 0.25f, 1.f};
    const int mul = m.add(Op::Multiply, "mul");
    node(m, mul).in[0] = f;
    node(m, mul).in[1] = col;
    const int mo = m.add(Op::Output, "out");
    node(m, mo).in[sg::kOutAlbedo] = mul;
    CHECK(has(sg::generate(m, true), "float3 n2 = float3(n0) * n1;"));
    CHECK(has(sg::generate(m, false), "vec3 n2 = vec3(n0) * n1;"));
    const sg::Result mr = sg::evaluate(m, sg::Context{});
    CHECK(approx(mr.albedo[0], 1.f) && approx(mr.albedo[1], 0.5f) && approx(mr.albedo[2], 2.f));
  }

  // ---- Valor inline usado quando a entrada esta solta ----
  {
    sg::Graph g;
    const int mul = g.add(Op::Multiply, "mul");
    node(g, mul).inl[0] = sg::F4(2.f);
    node(g, mul).inl[1] = sg::F4(3.f);
    const int o = g.add(Op::Output, "out");
    node(g, o).in[sg::kOutAlbedo] = mul;
    node(g, o).inl[sg::kOutRoughness] = sg::F4(0.25f);
    std::vector<std::string> errs;
    CHECK(sg::validate(g, errs) && errs.empty());   // entrada solta nao e erro
    const std::string h = sg::generate(g, true);
    CHECK(has(h, "float3 n0 = float3(2.000000) * float3(3.000000);"));
    CHECK(has(h, "roughness = 0.250000;"));
    const sg::Result r = sg::evaluate(g, sg::Context{});
    CHECK(approx(r.albedo[0], 6.f) && approx(r.roughness, 0.25f));
    // Ligar a entrada troca o inline pelo no
    const int c = g.add(Op::Constant, "c");
    node(g, c).value = {1.f, 1.f, 1.f};
    node(g, mul).in[0] = c;
    CHECK(has(sg::generate(g, true), "n0 = n2 * float3(3.000000);") || has(sg::generate(g, true), "= n2 * float3(3.000000);"));
    // Entradas de UV soltas usam a UV da malha; a normal solta usa N da TBN
    sg::Graph uvg = oneNode(Op::Noise);
    CHECK(has(sg::generate(uvg, true), "(uv) * (5.000000) + (float2(0.000000, 0.000000))"));
    CHECK(has(sg::generate(uvg, true), "normal = sgSafeNormalize(tbn[2]);") && has(sg::generate(uvg, false), "normal = sgSafeNormalize(tbn[2]);"));
  }

  // ---- Cada no novo gera codigo valido nas duas linguagens ----
  {
    struct Case { Op op; const char* hlsl; const char* glsl; };
    const Case cases[] = {
        {Op::Noise, "sgValueNoise(", "sgValueNoise("},
        {Op::Voronoi, "sgVoronoi(", "sgVoronoi("},
        {Op::Checker, "sgChecker(", "sgChecker("},
        {Op::Gradient, "clamp(", "clamp("},
        {Op::Panner, "* time", "* time"},
        {Op::Rotator, "sgRotate(", "sgRotate("},
        {Op::Flow, "* time)", "* time)"},
        {Op::Value, "float n0 = ", "float n0 = "},
        {Op::TextureSample, "gTex0.Sample(gSmp0, ", "texture(gTex0, "},
        {Op::NormalMap, "sgSafeNormalize(mul(", "sgSafeNormalize(tbn * "},
    };
    for (const Case& cs : cases) {
      sg::Graph g = oneNode(cs.op);
      if (sg::usesTexture(cs.op)) node(g, 0).tex = "Textures/a.png";
      std::vector<std::string> errs;
      CHECK(sg::validate(g, errs));
      const std::string h = sg::generate(g, true), l = sg::generate(g, false);
      CHECK(has(h, cs.hlsl) && has(l, cs.glsl));
      CHECK(has(h, "void ShaderGraphMain(") && has(l, "void shaderGraphMain("));
      // paridade: o HLSL nao carrega nomes GLSL e o GLSL nao carrega nomes HLSL
      CHECK(!has(l, "float2") && !has(l, "float3") && !has(l, "float4") && !has(l, "frac(") && !has(l, "lerp(") && !has(l, "mul("));
      CHECK(!has(h, "vec2") && !has(h, "vec3") && !has(h, "vec4") && !has(h, "mix(") && !has(h, "texture("));
    }
    // modos do Noise e do Gradient
    sg::Graph gn = oneNode(Op::Noise);
    node(gn, 0).mode = 1;
    CHECK(has(sg::generate(gn, true), "sgGradientNoise(") && has(sg::generate(gn, false), "float sgGradientNoise("));
    CHECK(has(sg::generate(gn, true), "float sgHash(") && has(sg::generate(gn, false), "float sgHash("));
    sg::Graph gg = oneNode(Op::Gradient);
    CHECK(has(sg::generate(gg, true), ".x, 0.0, 1.0)"));
    node(gg, 0).mode = 1;
    CHECK(has(sg::generate(gg, true), "length("));
    // helpers saem uma vez so, e so quando algum no usa
    sg::Graph two = oneNode(Op::Voronoi);
    const int n2 = two.add(Op::Voronoi, "v2");
    node(two, two.outputId()).in[sg::kOutEmissive] = n2;
    const std::string th = sg::generate(two, true);
    const std::size_t first = th.find("float2 sgVoronoi(");
    CHECK(first != std::string::npos && th.find("float2 sgVoronoi(", first + 1) == std::string::npos);
    CHECK(!has(sg::generate(oneNode(Op::Time), true), "sgHash"));
    // Voronoi tem duas saidas: Distance (.x) e Cell (.y)
    sg::Graph vg;
    const int vn = vg.add(Op::Voronoi, "vor");
    const int vo = vg.add(Op::Output, "out");
    node(vg, vo).in[sg::kOutRoughness] = vn;
    node(vg, vo).inPin[sg::kOutRoughness] = 1;
    CHECK(has(sg::generate(vg, true), "roughness = n0.y;"));
    // Textura: as saidas RGB/R/G/B/A recortam o vec4
    sg::Graph tg;
    const int tn = tg.add(Op::TextureSample, "tex");
    node(tg, tn).tex = "Textures/a.png";
    const int to = tg.add(Op::Output, "out");
    node(tg, to).in[sg::kOutAlbedo] = tn;
    node(tg, to).in[sg::kOutOpacity] = tn;
    node(tg, to).inPin[sg::kOutOpacity] = 4;   // A
    const std::string tgh = sg::generate(tg, true);
    CHECK(has(tgh, "albedo = n0.rgb;") && has(tgh, "opacity = n0.a;"));
    // Sem textura no no: valor branco, sem usar slot
    sg::Graph nt = oneNode(Op::TextureSample);
    CHECK(has(sg::generate(nt, true), "float4 n0 = float4(1.0, 1.0, 1.0, 1.0);"));
    // Normal: o pino Normal da saida recebe o NormalMap
    sg::Graph ng;
    const int nm = ng.add(Op::NormalMap, "nm");
    node(ng, nm).tex = "Textures/n.png";
    const int no = ng.add(Op::Output, "out");
    node(ng, no).in[sg::kOutNormal] = nm;
    CHECK(has(sg::generate(ng, true), "normal = sgSafeNormalize(n0);") && has(sg::generate(ng, false), "normal = sgSafeNormalize(n0);"));
    // Flow com mapa de fluxo usa um slot de textura
    sg::Graph fg = oneNode(Op::Flow);
    node(fg, 0).tex = "Textures/flow.png";
    CHECK(has(sg::generate(fg, true), "gTex0.Sample(gSmp0, ") && has(sg::generate(fg, false), "texture(gTex0, "));
  }

  // ---- Assinatura e chamada ----
  {
    const std::string h = sg::mainSignature(true), l = sg::mainSignature(false);
    CHECK(has(h, "float3x3 tbn") && has(h, "float4 gParam[16]") && has(h, "Texture2D gTex3, SamplerState gSmp3") && has(h, "out float3 normal)"));
    CHECK(has(l, "mat3 tbn") && has(l, "vec4 gParam[16]") && has(l, "sampler2D gTex3") && has(l, "out vec3 normal)"));
    CHECK(has(sg::mainCall(true), "gTex3, gSmp3, albedo") && has(sg::mainCall(false), "shaderGraphMain(") && has(sg::mainCall(false), "gTex3, albedo"));
    // a assinatura gerada e a mesma que a funcao exporta para o host
    sg::Graph g = oneNode(Op::Time);
    CHECK(has(sg::generate(g, true), h + " {") && has(sg::generate(g, false), l + " {"));
  }

  // ---- Parametros: nome unico, slots, leitura e texturas por nome ----
  {
    sg::Graph g;
    const int a = g.addParam("tint", sg::PKind::Color);
    const int b = g.addParam("tint", sg::PKind::Float);   // mesmo nome: reaproveita
    CHECK(a == b && g.params.size() == 1 && g.params[0].kind == sg::PKind::Color);
    const int tx = g.addParam("albedoTex", sg::PKind::Texture);
    const int fl = g.addParam("shine", sg::PKind::Float);
    g.params[static_cast<std::size_t>(tx)].tex = "Textures/a.png";
    g.params[static_cast<std::size_t>(fl)].value = sg::F4(0.7f);
    g.params[0].value = sg::F4(0.2f, 0.4f, 0.6f, 1.f);
    CHECK(sg::paramSlot(g, "tint") == 0 && sg::paramSlot(g, "shine") == 1 && sg::paramSlot(g, "albedoTex") == -1);   // textura nao entra no bloco
    CHECK(sg::paramBlock(g).size() == 2 && approx(sg::paramBlock(g)[1][0], 0.7f));
    CHECK(sg::setParamValue(g, "shine", sg::F4(0.9f)) && approx(g.params[static_cast<std::size_t>(fl)].value[0], 0.9f) && !sg::setParamValue(g, "nope", sg::F4(1.f)));

    // dois nos Parameter com o mesmo nome leem o mesmo slot
    const int p1 = g.add(Op::Parameter, "p1"), p2 = g.add(Op::Parameter, "p2");
    node(g, p1).pname = "tint";
    node(g, p2).pname = "shine";
    const int o = g.add(Op::Output, "out");
    node(g, o).in[sg::kOutAlbedo] = p1;
    node(g, o).in[sg::kOutRoughness] = p2;
    const int ts = g.add(Op::TextureSample, "ts");
    node(g, ts).tex = "@albedoTex";
    node(g, o).in[sg::kOutEmissive] = ts;
    std::vector<std::string> errs;
    CHECK(sg::validate(g, errs));
    const std::string h = sg::generate(g, true);
    CHECK(has(h, "float3 n0 = gParam[0].xyz;") && has(h, "float n1 = gParam[1].x;"));
    CHECK(has(h, "gTex0.Sample(gSmp0, "));
    const sg::Result r = sg::evaluate(g, sg::Context{});
    CHECK(approx(r.albedo[1], 0.4f) && approx(r.roughness, 0.9f));
    // textura por nome: o caminho vem do parametro (o preview le a textura por ele)
    std::string asked;
    sg::Context cx;
    cx.sample = [&](const std::string& path, float, float) { asked = path; return sg::V4{0.f, 1.f, 0.f, 1.f}; };
    const sg::Result tr = sg::evaluate(g, cx);
    CHECK(asked == "Textures/a.png" && approx(tr.emissive[1], 1.f));
    auto slots = sg::textureSlots(g);
    CHECK(slots.size() == 1 && slots[0].key == "@albedoTex" && slots[0].path == "Textures/a.png");

    // a mesma textura em dois nos divide o slot
    const int ts2 = g.add(Op::TextureSample, "ts2");
    node(g, ts2).tex = "@albedoTex";
    node(g, o).in[sg::kOutMetallic] = ts2;
    CHECK(sg::textureSlots(g).size() == 1);

    // parametro que sumiu, nome repetido e textura lida como numero sao erros
    sg::Graph bad = g;
    bad.removeParam(0);
    CHECK(!sg::validate(bad, errs) && sg::generate(bad, true).empty());
    sg::Graph dup = g;
    sg::Param extra; extra.name = "shine";
    dup.params.push_back(extra);
    CHECK(!sg::validate(dup, errs));
    sg::Graph texRead = g;
    node(texRead, p1).pname = "albedoTex";
    CHECK(!sg::validate(texRead, errs));

    // JSON: parametros, caminhos, valores inline e ligacao com saida escolhida voltam iguais
    node(g, o).in[sg::kOutOpacity] = ts;
    node(g, o).inPin[sg::kOutOpacity] = 4;
    node(g, o).inl[sg::kOutRoughness] = sg::F4(0.33f);
    const sg::Graph back = sg::fromJson(*tool::Json::parse(sg::toJson(g).dump()));
    CHECK(back.params.size() == g.params.size() && back.params[0].name == "tint" && back.params[1].tex == "Textures/a.png");
    CHECK(back.nodes[static_cast<std::size_t>(o)].inPin[sg::kOutOpacity] == 4);
    CHECK(sg::generate(back, true) == sg::generate(g, true) && sg::generate(back, false) == sg::generate(g, false));
  }

  // ---- Limites de textura ----
  {
    sg::Graph g;
    const int o = g.add(Op::Output, "out");
    for (int i = 0; i < sg::kMaxTex + 1; ++i) {
      const int t = g.add(Op::TextureSample, "t");
      node(g, t).tex = "Textures/" + std::to_string(i) + ".png";
      if (i < 6) node(g, o).in[i] = t;
    }
    std::vector<std::string> errs;
    CHECK(!sg::validate(g, errs));
  }

  // ---- Arquivo antigo (5 entradas, sem inline) carrega com os padroes dos pinos ----
  {
    const char* old = R"({"version":1,"nodes":[
      {"op":3,"name":"m","value":[1,1,1],"min":0,"max":1,"in":[-1,-1,-1,-1,-1],"x":0,"y":0},
      {"op":8,"name":"out","value":[1,1,1],"min":0,"max":1,"in":[0,-1,-1,-1,-1],"x":0,"y":0}]})";
    const sg::Graph g = sg::fromJson(*tool::Json::parse(old));
    std::vector<std::string> errs;
    CHECK(g.nodes.size() == 2 && g.nodes[0].op == Op::Multiply && approx(g.nodes[0].inl[0][0], 1.f) && sg::validate(g, errs));
    CHECK(approx(g.nodes[1].inl[sg::kOutRoughness][0], 0.5f));
  }

  // ---- Avaliador CPU (preview) ----
  {
    // Xadrez: celula (0,0) = 0, celula (1,0) = 1
    sg::Graph g = oneNode(Op::Checker);
    node(g, 0).inl[1] = sg::F4(1.f);   // Scale 1
    CHECK(approx(sg::evaluate(g, sg::Context{0.5f, 0.5f, 0.f, {0.f, 0.f, 0.f}, 0.f}).albedo[0], 0.f));
    CHECK(approx(sg::evaluate(g, sg::Context{1.5f, 0.5f, 0.f, {0.f, 0.f, 0.f}, 0.f}).albedo[0], 1.f));
    // Gradiente linear segue o u; radial vale 1 no centro e 0 longe
    sg::Graph gl = oneNode(Op::Gradient);
    CHECK(approx(sg::evaluate(gl, sg::Context{0.3f, 0.9f, 0.f, {0.f, 0.f, 0.f}, 0.f}).albedo[0], 0.3f));
    node(gl, 0).mode = 1;
    CHECK(approx(sg::evaluate(gl, sg::Context{0.5f, 0.5f, 0.f, {0.f, 0.f, 0.f}, 0.f}).albedo[0], 1.f));
    CHECK(approx(sg::evaluate(gl, sg::Context{1.f, 1.f, 0.f, {0.f, 0.f, 0.f}, 0.f}).albedo[0], 0.f));
    // Ruido: entre 0 e 1 e igual quando repetido (sem estado)
    for (int mode = 0; mode < 2; ++mode) {
      sg::Graph gn = oneNode(Op::Noise);
      node(gn, 0).mode = mode;
      const sg::Context cx{0.37f, 0.81f, 0.f, {0.f, 0.f, 0.f}, 0.f};
      const float a = sg::evaluate(gn, cx).albedo[0], b = sg::evaluate(gn, cx).albedo[0];
      CHECK(a >= 0.f && a <= 1.f && a == b);
    }
    sg::Graph gv = oneNode(Op::Voronoi);
    const float vd = sg::evaluate(gv, sg::Context{0.37f, 0.81f, 0.f, {0.f, 0.f, 0.f}, 0.f}).albedo[0];
    CHECK(vd >= 0.f && vd < 1.6f);
    // Panner: uv + velocidade * tempo (saida vec2 vira vec3 com z = 0)
    sg::Graph gp = oneNode(Op::Panner);
    node(gp, 0).inl[1] = sg::F4(0.5f, 0.25f);
    const sg::Result pr = sg::evaluate(gp, sg::Context{0.1f, 0.2f, 2.f, {0.f, 0.f, 0.f}, 0.f});
    CHECK(approx(pr.albedo[0], 1.1f) && approx(pr.albedo[1], 0.7f) && approx(pr.albedo[2], 0.f));
    // Rotator: um quarto de volta em torno de (0.5, 0.5): (1, 0.5) -> (0.5, 1)
    sg::Graph gr = oneNode(Op::Rotator);
    node(gr, 0).inl[2] = sg::F4(1.5707963f);
    const sg::Result rr = sg::evaluate(gr, sg::Context{1.f, 0.5f, 1.f, {0.f, 0.f, 0.f}, 0.f});
    CHECK(approx(rr.albedo[0], 0.5f, 1e-3f) && approx(rr.albedo[1], 1.f, 1e-3f));
    // Flow sem mapa: uv + vetor * velocidade * tempo; com mapa soma o (rg * 2 - 1) do mapa
    sg::Graph gf = oneNode(Op::Flow);
    const sg::Result fr = sg::evaluate(gf, sg::Context{0.f, 0.f, 2.f, {0.f, 0.f, 0.f}, 0.f});
    CHECK(approx(fr.albedo[0], 0.2f) && approx(fr.albedo[1], 0.2f));
    node(gf, 0).tex = "flow.png";
    sg::Context fc{0.f, 0.f, 1.f, {0.f, 0.f, 0.f}, 0.f};
    fc.sample = [](const std::string&, float, float) { return sg::V4{1.f, 0.5f, 0.5f, 1.f}; };   // rg*2-1 = (1, 0)
    const sg::Result fr2 = sg::evaluate(gf, fc);
    CHECK(approx(fr2.albedo[0], 1.1f) && approx(fr2.albedo[1], 0.1f));
    // Textura: a cor do sampler vira albedo; UV e tiling chegam ao sampler
    sg::Graph gt = oneNode(Op::TextureSample);
    node(gt, 0).tex = "a.png";
    node(gt, 0).inl[1] = sg::F4(2.f, 3.f);   // Tiling
    node(gt, 0).inl[2] = sg::F4(0.5f, 0.f);  // Offset
    float su = 0.f, sv = 0.f;
    sg::Context tc{0.25f, 0.5f, 0.f, {0.f, 0.f, 0.f}, 0.f};
    tc.sample = [&](const std::string&, float u, float v) { su = u; sv = v; return sg::V4{0.2f, 0.4f, 0.6f, 1.f}; };
    const sg::Result trr = sg::evaluate(gt, tc);
    CHECK(approx(trr.albedo[0], 0.2f) && approx(trr.albedo[2], 0.6f) && approx(su, 1.f) && approx(sv, 1.5f));
    // Sem sampler (ou sem caminho): branco
    node(gt, 0).tex.clear();
    CHECK(approx(sg::evaluate(gt, tc).albedo[0], 1.f));
    // NormalMap: normal plana (0.5, 0.5, 1) = N da TBN; texel (1, 0.5, 0.5) com forca 1 aponta para T
    sg::Graph gnm;
    const int nm = gnm.add(Op::NormalMap, "nm");
    node(gnm, nm).tex = "n.png";
    const int no = gnm.add(Op::Output, "out");
    node(gnm, no).in[sg::kOutNormal] = nm;
    sg::Context nc;
    nc.tbn = {{{0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, {1.f, 0.f, 0.f}}};   // T=y, B=z, N=x
    nc.sample = [](const std::string&, float, float) { return sg::V4{0.5f, 0.5f, 1.f, 1.f}; };
    sg::Result nr = sg::evaluate(gnm, nc);
    CHECK(approx(nr.normal[0], 1.f) && approx(nr.normal[1], 0.f) && approx(nr.normal[2], 0.f));
    nc.sample = [](const std::string&, float, float) { return sg::V4{1.f, 0.5f, 0.5f, 1.f}; };
    nr = sg::evaluate(gnm, nc);
    CHECK(approx(nr.normal[1], 1.f) && approx(nr.normal[0], 0.f, 1e-3f));
    // Forca 0 anula o desvio (so sobra o z do texel)
    node(gnm, nm).inl[1] = sg::F4(0.f);
    nc.sample = [](const std::string&, float, float) { return sg::V4{1.f, 0.5f, 1.f, 1.f}; };   // t = (1, 0, 1): a forca 0 deixa so o z
    nr = sg::evaluate(gnm, nc);
    CHECK(approx(nr.normal[0], 1.f, 1e-3f) && approx(nr.normal[1], 0.f, 1e-3f));   // N = x na TBN do teste
    // Normal solta na saida: N da TBN do contexto
    sg::Graph gd;
    gd.add(Op::Output, "out");
    CHECK(approx(sg::evaluate(gd, nc).normal[0], 1.f));
    // Grafo invalido: padroes do material, sem travar
    sg::Graph inv;
    inv.add(Op::Constant, "so uma cor");
    CHECK(approx(sg::evaluate(inv, sg::Context{}).albedo[0], 0.8f));
    // Plano reutilizado da o mesmo resultado que o caminho simples
    const sg::Plan plan = sg::makePlan(gl);
    const sg::Context pcx{0.4f, 0.4f, 0.f, {0.f, 0.f, 0.f}, 0.f};
    CHECK(plan.ok && approx(sg::evaluate(gl, plan, pcx).albedo[0], sg::evaluate(gl, pcx).albedo[0]));
  }

  // ---- Lista de nos: grupos e busca ----
  {
    int lastCat = -1;
    bool grouped = true;
    int perCat[sg::kCategoryCount] = {};
    for (Op op : sg::addableOps()) {
      const int c = sg::category(op);
      grouped = grouped && c >= lastCat;
      lastCat = c;
      ++perCat[c];
    }
    CHECK(grouped);
    for (int c = 0; c < sg::kCategoryCount; ++c) CHECK(perCat[c] > 0);
    CHECK(std::string(sg::categoryName(0)) == "Input" && std::string(sg::categoryName(5)) == "Output");
    CHECK(sg::matchesSearch(Op::TextureSample, "tex") && sg::matchesSearch(Op::TextureSample, "TEXTURE") && !sg::matchesSearch(Op::Add, "tex"));
    CHECK(sg::matchesSearch(Op::Voronoi, "noise") && sg::matchesSearch(Op::Add, ""));   // busca pela categoria tambem
    // todo no do enum esta na lista (menos nada novo escondido)
    CHECK(static_cast<int>(sg::addableOps().size()) == sg::kOpCount);
  }

  // CB-B01 (Clamp com min > max nao gera UB) e CB-B02 (codegen usa sgSafeNormalize).
  {
    sg::Graph g;
    const int c = g.add(Op::Clamp, "clamp");
    node(g, c).inl[0] = sg::F4(0.5f);
    node(g, c).param[0] = 0.8f;   // min > max invertido
    node(g, c).param[1] = 0.2f;
    const int o = g.add(Op::Output, "Material Output");
    node(g, o).in[sg::kOutRoughness] = c;
    const sg::Plan pl = sg::makePlan(g);
    CHECK(pl.ok);
    const sg::Result r = sg::evaluate(g, pl, sg::Context{});
    CHECK(r.roughness >= 0.2f && r.roughness <= 0.8f);
    const std::string hlsl = sg::generate(g, true);
    CHECK(has(hlsl, "sgSafeNormalize"));
  }

  // PN-19: no Time gera gTime em HLSL/GLSL e evaluate(ctx.time = 1.5f) altera a saida.
  {
    const sg::Graph tg = oneNode(Op::Time);
    const std::string th = sg::generate(tg, true), tgl = sg::generate(tg, false);
    CHECK(has(th, "gTime") && has(tgl, "gTime"));
    const sg::Plan tpl = sg::makePlan(tg);
    CHECK(tpl.ok);
    sg::Context c0{}, c1{};
    c0.time = 0.0f;
    c1.time = 1.5f;
    const sg::Result r0 = sg::evaluate(tg, tpl, c0);
    const sg::Result r1 = sg::evaluate(tg, tpl, c1);
    CHECK(approx(r0.albedo[0], 0.0f) && approx(r1.albedo[0], 1.5f));
  }

  // Bloco que esta versao nao conhece (arquivo de versao mais nova): vira cor fixa, mas avisa com codigo e com o nome do bloco.
  {
    std::string log;
    tool::Logger::get().setSink([&](tool::LogLevel, std::string_view msg) { log.append(msg).push_back('\n'); });
    const auto newer = tool::Json::parse(R"({"nodes":[{"op":9999,"name":"BlocoNovo"},{"op":0,"name":"Cor"}]})");
    CHECK(newer.has_value());
    const sg::Graph g = sg::fromJson(*newer);
    CHECK(g.nodes.size() == 2 && g.nodes[0].op == Op::Constant);
    CHECK(has(log, "TOOL-W177") && has(log, "BlocoNovo") && has(log, "9999") && !has(log, "'Cor'"));
    tool::Logger::get().setSink(nullptr);
  }

  std::printf("%d checks, %d failed\n", run, failed);
  return failed == 0 ? 0 : 1;
}
