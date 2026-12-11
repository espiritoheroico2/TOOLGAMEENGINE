// Testes headless do World Builder (plano 80, T4; regras R01, R10-R17, R85, R100).
// So std: sem GPU, sem ECS, sem janela. Cobre T1 (tipos, PCG32, validate) e T2 (Bezier, fita, intersecao).
#include "world_builder_bezier.hpp"
#include "world_builder_gen.hpp"
#include "world_builder_types.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {

int gFailures = 0;  // Quantidade de verificacoes que falharam.

// Imprime ok/FALHOU e conta as falhas (mesmo estilo dos outros testes do editor).
void Check(bool ok, const std::string& what) {
  if (!ok) ++gFailures;
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what.c_str());
}

using namespace editor::wb;

// Ordem fixa dos triangulos: cross.y de (b-a)x(c-a) no plano XZ, mesma convencao de Mesh::plane.
float CrossY(const WbMesh& m, size_t tri) {
  const uint32_t i0 = m.idx[tri * 3], i1 = m.idx[tri * 3 + 1], i2 = m.idx[tri * 3 + 2];
  const float* a = &m.pos[i0 * 3];
  const float* b = &m.pos[i1 * 3];
  const float* c = &m.pos[i2 * 3];
  const float ux = b[0] - a[0], uz = b[2] - a[2], vx = c[0] - a[0], vz = c[2] - a[2];
  return uz * vx - ux * vz;
}

// Reta de comprimento D no eixo X (P1 e P2 colineares).
Cubic Straight(double D) {
  Cubic c;
  for (int i = 0; i < 4; ++i) { c.p[i][0] = D * i / 3.0; c.p[i][1] = 0; }
  return c;
}

// Curva em S suave, para LUT e tAt.
Cubic SCurve() {
  Cubic c;
  const double pts[4][2] = {{0, 0}, {40, 0}, {60, 40}, {100, 40}};
  for (int i = 0; i < 4; ++i) { c.p[i][0] = pts[i][0]; c.p[i][1] = pts[i][1]; }
  return c;
}

void TestPcg32() {
  // R01: vetor oficial do pcg32-demo (O'Neill), seed 42, stream 54. Conferido de memoria, sem acesso a fonte oficial.
  Pcg32 ref(42, 54);
  const uint32_t want[3] = {0xa15c02b7u, 0x7b47f409u, 0xba1d3330u};
  for (int i = 0; i < 3; ++i) {
    const uint32_t got = ref.next();
    Check(got == want[i], "R01 PCG32 vetor oficial (42,54) valor " + std::to_string(i));
  }
  // Mesma seed e stream: mesmos 16 primeiros valores.
  Pcg32 a(42, 54), b(42, 54);
  bool same = true;
  for (int i = 0; i < 16; ++i) same = same && a.next() == b.next();
  Check(same, "R01 PCG32 determinismo: 16 valores iguais para mesma seed e stream");
  // Seed ou stream diferentes devem divergir logo no inicio.
  Pcg32 c(43, 54), d(42, 55), e(42, 54);
  const uint32_t e0 = e.next();
  Check(c.next() != e0, "R01 PCG32 seed diferente muda a saida");
  Check(d.next() != e0, "R01 PCG32 stream diferente muda a saida");
  // u01 em [0,1) e uniform dentro da faixa.
  Pcg32 r(7, 1);
  bool inRange = true, uniRange = true;
  for (int i = 0; i < 100000; ++i) {
    const float u = r.u01();
    inRange = inRange && u >= 0.0f && u < 1.0f;
    const float x = r.uniform(-3.0f, 5.0f);
    uniRange = uniRange && x >= -3.0f && x < 5.0f;
  }
  Check(inRange, "PCG32 u01 sempre em [0,1)");
  Check(uniRange, "PCG32 uniform(a,b) sempre em [a,b)");
}

void TestValidate() {
  Check(validate(Config{}).empty(), "validate: Config padrao e valida");
  for (Preset p : {Preset::Small, Preset::Medium, Preset::Stress})
    Check(validate(presetConfig(p)).empty(), std::string("validate: preset valido ") + presetName(p));

  Config c;
  c.blocksX = 0;  Check(validateCode(c) == Err::Blocks, "validate: blocksX 0 recusado");
  c = Config{}; c.blocksZ = 33; Check(validateCode(c) == Err::Blocks, "validate: blocksZ 33 recusado");
  c = Config{}; c.jitter = 0.2f; Check(validateCode(c) == Err::Jitter, "validate: jitter 0.2 recusado");
  c = Config{}; c.jitter = NAN;  Check(validateCode(c) == Err::Jitter, "validate: jitter NaN recusado");
  c = Config{}; c.npcs = -1;     Check(validateCode(c) == Err::Npcs, "validate: npcs negativo recusado");
  c = Config{}; c.cars = kCarsMax + 1; Check(validateCode(c) == Err::Cars, "validate: cars acima do maximo recusado");
  c = Config{}; c.flyers = kFlyersMax + 1; Check(validateCode(c) == Err::Flyers, "validate: flyers acima do maximo recusado");
  c = Config{}; c.laneW = NAN;   Check(validateCode(c) == Err::Geometry, "validate: laneW NaN recusado");
  c = Config{}; c.planeSize = INFINITY; Check(validateCode(c) == Err::Geometry, "validate: planeSize infinito recusado");
  c = Config{}; c.baseMax = c.baseMin - 1.0f; Check(validateCode(c) == Err::Geometry, "validate: baseMax < baseMin recusado");
  c = Config{}; c.hardCap = c.softCap - 1; Check(validateCode(c) == Err::Caps, "validate: hardCap < softCap recusado");
  c = Config{}; c.preset = static_cast<Preset>(9); Check(validateCode(c) == Err::BadPreset, "validate: preset invalido recusado");
  Check(!validate(c).empty(), "validate: erro devolve mensagem nao vazia");

  int x = 0, z = 0;
  Check(parseBlocks("4x6", x, z) && x == 4 && z == 6, "parseBlocks: 4x6 aceito");
  Check(!parseBlocks("0x3", x, z) && !parseBlocks("33x1", x, z) && !parseBlocks("abc", x, z), "parseBlocks: 0x3, 33x1 e abc recusados");
}

void TestLut() {
  // R11/R85: N >= 32, s estritamente crescente, reta com comprimento = distancia.
  const double D = 100.0;
  ArcLut L;
  Check(buildLut(Straight(D), 0.05, 32, 1024, L).empty(), "R11 buildLut aceita reta");
  Check(L.t.size() >= 33 && L.t.size() == L.s.size(), "R11 LUT tem N >= 32 subdivisoes");
  Check(std::fabs(L.length() - D) <= 1e-4, "R11 reta: comprimento = distancia (1e-4)");

  ArcLut S;
  Check(buildLut(SCurve(), 0.05, 32, 1024, S).empty(), "R85 buildLut aceita curva em S");
  bool inc = true;
  for (size_t i = 1; i < S.s.size(); ++i) inc = inc && S.s[i] > S.s[i - 1];
  Check(inc && S.s.size() >= 33, "R11 s estritamente crescente e N >= 32 na curva");
  Check(S.length() > 100.0, "R11 curva em S e mais longa que a corda");
  bool mono = true;
  double prev = -1;
  for (int i = 0; i <= 200; ++i) {
    const double t = S.tAt(S.length() * i / 200.0);
    mono = mono && t >= prev;
    prev = t;
  }
  Check(mono && S.tAt(0) == 0.0 && std::fabs(S.tAt(S.length()) - 1.0) < 1e-12, "R11 tAt monotona de 0 a 1");

  // Entradas ruins falham alto, sem lancar.
  Cubic bad = Straight(10.0);
  bad.p[1][0] = NAN;
  Check(!buildLut(bad, 0.05, 32, 1024, L).empty(), "buildLut recusa ponto NaN");
  Cubic zero;  // P0 == P3 == origem: curva degenerada
  Check(!buildLut(zero, 0.05, 32, 1024, L).empty(), "buildLut recusa curva degenerada");
}

void TestRibbon() {
  const double D = 100.0;
  const float halfW = 4.0f, roadW = 8.0f;
  ArcLut L;
  buildLut(Straight(D), 0.05, 32, 1024, L);

  // R10/R17: sem corte (trim 0) a fita tem comprimento D.
  WbMesh m;
  ArmEnds s, e;
  Check(extrudeRibbon(Straight(D), L, halfW, 0.0f, 0.0f, roadW, m, s, e).empty(), "R10 extrudeRibbon aceita reta");
  float xmin = 1e30f, xmax = -1e30f;
  for (size_t i = 0; i < m.pos.size(); i += 3) { xmin = std::fmin(xmin, m.pos[i]); xmax = std::fmax(xmax, m.pos[i]); }
  Check(std::fabs(double(xmax - xmin) - D) <= 1e-4, "R10 fita reta de comprimento D mede D (1e-4)");

  // R10: largura 2*halfW em todo anel (VR - VL = 8) e R.y == 0 (todo vertice na mesma altura).
  bool width = true, flat = true;
  for (size_t v = 0; v + 1 < m.pos.size() / 3; v += 2) {
    const float dx = m.pos[(v + 1) * 3] - m.pos[v * 3], dz = m.pos[(v + 1) * 3 + 2] - m.pos[v * 3 + 2];
    width = width && std::fabs(std::sqrt(dx * dx + dz * dz) - 8.0f) <= 1e-3f;
    flat = flat && m.pos[v * 3 + 1] == m.pos[(v + 1) * 3 + 1];
  }
  Check(width, "R10 todo anel tem |VR-VL| = 8 (1e-3)");
  Check(flat, "R14 R.y == 0: vertices esquerdo e direito na mesma altura");

  // R17: winding (cross.y > 0 em todo triangulo) e u = 0 (esquerdo) / 1 (direito).
  bool wind = !m.idx.empty() && m.idx.size() % 3 == 0;
  for (size_t t = 0; t < m.idx.size() / 3; ++t) wind = wind && CrossY(m, t) > 0.0f;
  Check(wind, "R17 todo triangulo da fita tem cross.y > 0");
  bool uOk = true;
  for (size_t v = 0; v < m.uv.size() / 2; ++v) uOk = uOk && m.uv[v * 2] == float(v & 1);
  Check(uOk, "R17 vertices esquerdos com u=0 e direitos com u=1");
  bool nrm = true;
  for (size_t v = 0; v < m.normal.size(); v += 3) nrm = nrm && m.normal[v] == 0 && m.normal[v + 1] == 1 && m.normal[v + 2] == 0;
  Check(nrm, "R17 normais +Y");

  // Com trim, o comprimento cai 2*trim.
  WbMesh m2;
  ArmEnds s2, e2;
  Check(extrudeRibbon(Straight(D), L, halfW, 0.0f, 4.0f, roadW, m2, s2, e2).empty(), "extrudeRibbon aceita trim 4");
  Check(std::fabs(double(e2.a.x - s2.a.x) - (D - 8.0)) <= 1e-4, "fita com trim 4 mede D-8 (1e-4)");
  // Os extremos devolvidos sao copia exata dos vertices da malha (base da costura R15).
  Check(std::memcmp(&s2.a, &m2.pos[0], sizeof(V3)) == 0 && std::memcmp(&s2.b, &m2.pos[3], sizeof(V3)) == 0,
        "R15 extremo inicial copiado bit a bit da malha");

  // Curta demais falha alto.
  WbMesh m3;
  ArmEnds s3, e3;
  Check(!extrudeRibbon(Straight(D), L, halfW, 0.0f, 60.0f, roadW, m3, s3, e3).empty() && m3.pos.empty(),
        "extrudeRibbon recusa trim >= metade do comprimento sem deixar malha");
}

// Bracos manuais com floats nao triviais: se a intersecao recalculasse, a copia bit a bit falharia.
void MakeArms(V3 c, float trim, float halfW, ArmEnds out[4]) {
  for (int d = 0; d < 4; ++d) {
    const float rx = -kDirZ[d], rz = kDirX[d];
    const float j = 0.0137f * float(d + 1);
    out[d].a = {c.x + trim * kDirX[d] - halfW * rx + j, c.y, c.z + trim * kDirZ[d] - halfW * rz - j};
    out[d].b = {c.x + trim * kDirX[d] + halfW * rx - j, c.y, c.z + trim * kDirZ[d] + halfW * rz + j};
  }
}

bool HasVertex(const WbMesh& m, const V3& v) {
  for (size_t i = 0; i + 2 < m.pos.size(); i += 3)
    if (std::memcmp(&m.pos[i], &v.x, 4) == 0 && std::memcmp(&m.pos[i + 1], &v.y, 4) == 0 && std::memcmp(&m.pos[i + 2], &v.z, 4) == 0) return true;
  return false;
}

void TestIntersection() {
  const V3 c{10.3f, 0.0f, -5.7f};
  const float trim = 4.0f, halfW = 4.0f, roadW = 8.0f;
  ArmEnds arms[4];
  MakeArms(c, trim, halfW, arms);
  const ArmEnds* ptr[4] = {&arms[0], &arms[1], &arms[2], &arms[3]};

  // R15: os 8 vertices dos bracos aparecem bit a bit na malha.
  WbMesh m;
  Check(buildIntersection(c, ptr, trim, halfW, roadW, m).empty(), "R15 buildIntersection aceita 4 bracos");
  bool all = true;
  for (int d = 0; d < 4; ++d) all = all && HasVertex(m, arms[d].a) && HasVertex(m, arms[d].b);
  Check(all, "R15 8 vertices dos bracos presentes bit a bit");

  bool wind = !m.idx.empty() && m.idx.size() % 3 == 0;
  float area = 0;
  for (size_t t = 0; t < m.idx.size() / 3; ++t) {
    const float cy = CrossY(m, t);
    wind = wind && cy >= -1e-4f;
    area += cy * 0.5f;
  }
  Check(wind, "R17 triangulos da intersecao com cross.y >= 0");
  Check(area > 0.0f, "R17 area total do leque > 0");
  bool uv = true;
  for (size_t i = 0; i < m.uv.size(); ++i) uv = uv && std::isfinite(m.uv[i]);
  Check(uv && m.uv.size() / 2 == m.pos.size() / 3 && m.normal.size() == m.pos.size(), "R17 uv e normais finitos e do tamanho certo");

  // Poligono do plano 4.5: centro + 8 vertices, 8 triangulos.
  Check(m.pos.size() / 3 == 9 && m.idx.size() == 24, "4.5 1 centro + 8 vertices e 8 triangulos");
  Check(m.pos[0] == c.x && m.pos[2] == c.z, "4.5 vertice 0 e o centro");

  // Bracos virtuais (nullptr) tambem geram malha valida.
  const ArmEnds* none[4] = {nullptr, nullptr, nullptr, nullptr};
  WbMesh v;
  Check(buildIntersection(c, none, trim, halfW, roadW, v).empty() && v.idx.size() == 24, "4.5 4 bracos virtuais geram o poligono");

  // Entrada ruim falha alto.
  WbMesh bad;
  Check(!buildIntersection({NAN, 0, 0}, ptr, trim, halfW, roadW, bad).empty(), "buildIntersection recusa centro NaN");
}

Config Cfg(Preset p, uint32_t seed, float jitter = 0.0f) {
  Config c = presetConfig(p);
  c.seed = seed;
  c.jitter = jitter;
  return c;
}

bool StartsWith(const char* s, const char* pre) { return std::strncmp(s, pre, std::strlen(pre)) == 0; }

void TestHashAndClearance() {
  // R01: mesma seed = mesmo hash; seed 43 muda.
  const Plan a = generate(Cfg(Preset::Small, 42)), b = generate(Cfg(Preset::Small, 42)), c = generate(Cfg(Preset::Small, 43));
  Check(a.error.empty() && a.hash == b.hash && a.hash == planHash(a), "R01 planHash igual em duas geracoes (small, seed 42)");
  Check(c.error.empty() && c.hash != a.hash, "R01 seed 43 gera hash diferente");

  // R02: vertices do eixo da rua (media VL/VR, pontos exatos de B(t)) a >= Wc/2 de todo Plane; Plane com lado exato L.
  bool clear = true, exactL = true;
  double minD = 1e30;
  for (Preset pr : {Preset::Small, Preset::Medium})
    for (float j : {0.0f, 0.15f})
      for (uint32_t seed = 1; seed <= 5; ++seed) {
        const Config cfg = Cfg(pr, seed, j);
        const Plan p = generate(cfg);
        if (!p.error.empty()) { clear = false; continue; }
        const size_t nSeg = p.meshes.size() - size_t(cfg.blocksX + 1) * size_t(cfg.blocksZ + 1);
        const double L = cfg.planeSize, wc = cfg.corridorW();
        for (const PlanNode& n : p.nodes) {
          if (n.kind != NodeKind::Plane) continue;
          exactL = exactL && n.scale.x == cfg.planeSize && n.scale.z == cfg.planeSize;
          for (size_t s = 0; s < nSeg; ++s) {
            const WbMesh& m = p.meshes[s];
            for (size_t r = 0; r + 1 < m.pos.size() / 3; r += 2) {
              const double cx = (m.pos[r * 3] + m.pos[r * 3 + 3]) * 0.5, cz = (m.pos[r * 3 + 2] + m.pos[r * 3 + 5]) * 0.5;
              const double dx = std::fmax(std::fabs(cx - n.pos.x) - L / 2, 0.0), dz = std::fmax(std::fabs(cz - n.pos.z) - L / 2, 0.0);
              minD = std::fmin(minD, std::hypot(dx, dz) - wc / 2);
            }
          }
        }
      }
  Check(clear && minD >= -1e-3, "R02 rua a >= Wc/2 de todo Plane (small/medium, jitter 0 e 0.15, seeds 1..5)");
  Check(exactL, "R02 todo Plane tem lado exatamente L");
}

struct Box { float cx, cz, hx, hz; };
Box ToBox(const PlanNode& n) { return {n.pos.x, n.pos.z, n.scale.x * 0.5f, n.scale.z * 0.5f}; }
// Folga entre duas AABBs: maior separacao em X ou Z (negativa = sobrepoe).
float Gap(const Box& a, const Box& b) {
  return std::fmax(std::fabs(a.cx - b.cx) - a.hx - b.hx, std::fabs(a.cz - b.cz) - a.hz - b.hz);
}

void TestLots() {
  for (Preset pr : {Preset::Small, Preset::Medium}) {
    const Config cfg = Cfg(pr, 42, 0.15f);
    const Plan p = generate(cfg);
    Check(p.error.empty(), "R04 geracao ok para o teste de lotes");
    std::map<int, Box> plane;
    std::map<int, std::vector<Box>> blds, props;
    bool range = true, yOk = true, inside = true, bld1 = true, prop05 = true;
    int bx, bz, m;
    for (const PlanNode& n : p.nodes) {
      if (n.kind == NodeKind::Plane && std::sscanf(n.name, "Ground_Plane_%d_%d", &bx, &bz) == 2) plane[bx * 64 + bz] = ToBox(n);
    }
    for (const PlanNode& n : p.nodes) {
      const bool isB = n.kind == NodeKind::Building && std::sscanf(n.name, "Bld_%d_%d_%d", &bx, &bz, &m) == 3;
      const bool isP = n.kind == NodeKind::Prop && std::sscanf(n.name, "Prop_%d_%d_%d", &bx, &bz, &m) == 3;
      if (!isB && !isP) continue;
      yOk = yOk && std::fabs(n.pos.y - n.scale.y * 0.5f) < 1e-3f;   // R07
      if (isP) { props[bx * 64 + bz].push_back(ToBox(n)); continue; }
      blds[bx * 64 + bz].push_back(ToBox(n));
      range = range && n.scale.x >= cfg.baseMin - 1e-3f && n.scale.x <= cfg.baseMax + 1e-3f &&
              n.scale.z >= cfg.baseMin - 1e-3f && n.scale.z <= cfg.baseMax + 1e-3f &&
              n.scale.y >= std::fmin(cfg.heightMin, kHouseHMin) - 1e-3f && n.scale.y <= cfg.heightMax + 1e-3f;   // R06 (casas: 4..7)
      const Box& pl = plane[bx * 64 + bz], b = ToBox(n);
      const float lim = cfg.planeSize * 0.5f - cfg.setback + 1e-3f;
      inside = inside && std::fabs(b.cx - pl.cx) + b.hx <= lim && std::fabs(b.cz - pl.cz) + b.hz <= lim;   // R05
    }
    for (const auto& kv : blds) {
      const auto& B = kv.second;
      for (size_t i = 0; i < B.size(); ++i)
        for (size_t j = i + 1; j < B.size(); ++j) bld1 = bld1 && Gap(B[i], B[j]) >= cfg.gapBld - 1e-3f;   // R04
      const auto it = props.find(kv.first);
      if (it == props.end()) continue;
      for (const Box& q : it->second) for (const Box& b : B) prop05 = prop05 && Gap(q, b) >= cfg.gapProp - 1e-3f;
    }
    const std::string tag = std::string(" (") + presetName(pr) + ")";
    Check(!blds.empty() && bld1, "R04 predios separados >= 1,0 m" + tag);
    Check(prop05, "R04 props a >= 0,5 m dos predios" + tag);
    Check(inside, "R05 predios dentro do Plane encolhido pelo recuo 1,5" + tag);
    Check(range, "R06 base e altura dentro das faixas (1e-3)" + tag);
    Check(yOk, "R07 pos.y == scale.y/2 (1e-3)" + tag);
  }
}

void TestPads() {
  const Config cfg = Cfg(Preset::Small, 42);
  const Plan p = generate(cfg);
  bool ok = !p.pads.empty();
  for (const RooftopPad& r : p.pads)
    ok = ok && r.center.y >= cfg.padMinH - 1e-3f && r.sizeX >= cfg.padMinSide - 1e-3f && r.sizeZ >= cfg.padMinSide - 1e-3f;
  Check(ok, "R08 pads so em predios com h >= 12 e topo >= 6x6");
  Check(p.pads.size() >= size_t(std::ceil(1.5 * cfg.flyers)), "R09 pads >= 1,5 x flyers (small)");
  Config many = cfg;
  many.flyers = 2000;
  Check(generate(many).error == "rooftops", "R09 flyers=2000 em small falha com rooftops");
}

bool SameColor(const PlanNode& n, const float c[3]) { return n.color[0] == c[0] && n.color[1] == c[1] && n.color[2] == c[2]; }

// Variedade de quarteiroes: tipo pelo chao (verde/estac.) ou por predio mais baixo que heightMin (casas).
void TestBlockKinds() {
  int parks = 0, parkings = 0, houses = 0;
  bool det = true, noBld = true, houseOk = true, padsOk = true;
  for (Preset pr : {Preset::Small, Preset::Medium})
    for (uint32_t seed = 1; seed <= 5; ++seed) {
      const Config cfg = Cfg(pr, seed);
      const Plan a = generate(cfg), b = generate(cfg);
      det = det && a.error.empty() && a.hash == b.hash && a.nodes.size() == b.nodes.size();
      if (!a.error.empty()) continue;
      for (size_t i = 0; i < a.nodes.size() && i < b.nodes.size(); ++i)
        det = det && SameColor(a.nodes[i], b.nodes[i].color) && std::strcmp(a.nodes[i].name, b.nodes[i].name) == 0;
      padsOk = padsOk && a.pads.size() >= size_t(std::ceil(1.5 * cfg.flyers));
      for (const RooftopPad& r : a.pads) padsOk = padsOk && r.center.y >= cfg.padMinH - 1e-3f;   // nenhum pad de casa
      std::map<int, int> nBld;        // predios por bloco
      std::map<int, bool> isHouse;    // bloco com predio < heightMin
      int bx, bz, m;
      for (const PlanNode& n : a.nodes) {
        if (n.kind != NodeKind::Building || std::sscanf(n.name, "Bld_%d_%d_%d", &bx, &bz, &m) != 3) continue;
        ++nBld[bx * 64 + bz];
        if (n.scale.y < cfg.heightMin - 1e-3f) {
          isHouse[bx * 64 + bz] = true;
          houseOk = houseOk && n.scale.y >= kHouseHMin - 1e-3f && n.scale.y <= kHouseHMax + 1e-3f &&
                    n.scale.x <= kHouseBaseMax + 1e-3f && n.scale.z <= kHouseBaseMax + 1e-3f;
        }
      }
      houses += int(isHouse.size());
      for (const PlanNode& n : a.nodes) {
        if (n.kind != NodeKind::Plane || std::sscanf(n.name, "Ground_Plane_%d_%d", &bx, &bz) != 2) continue;
        const bool pk = SameColor(n, kParkColor), pp = SameColor(n, kParkingColor);
        parks += pk; parkings += pp;
        if (pk || pp) noBld = noBld && nBld.count(bx * 64 + bz) == 0;
      }
    }
  Check(det, "variedade: mesma seed = mesmos tipos de bloco (nomes e cores iguais)");
  Check(parks > 0 && parkings > 0 && houses > 0, "variedade: aparecem area verde, estacionamento e casas (small/medium, seeds 1..5)");
  Check(noBld, "variedade: area verde e estacionamento nao tem predios");
  Check(houseOk, "variedade: casas com altura 4..7 e base <= 9");
  Check(padsOk, "variedade: R09 pads >= 1,5 x flyers e so em topos altos");
}

void TestCubicRules() {
  const Config cfg;
  const V3 a{0, 0, 0}, b{60, 0, 6};
  bool colinear = true, radius = true;
  for (int d = 0; d < 4; ++d) {
    Cubic cu;
    const V3 e = {a.x + 40.0f * kDirX[d], 0, a.z + 40.0f * kDirZ[d]};   // destino sobre o eixo do braco
    radius = radius && detail::segmentCubic(cfg, a, e, d, cu).empty();
    // R12: P1-P0 e P3-P2 colineares ao eixo (produto vetorial exato = 0)
    colinear = colinear && (cu.p[1][0] - cu.p[0][0]) * kDirZ[d] - (cu.p[1][1] - cu.p[0][1]) * kDirX[d] == 0.0 &&
               (cu.p[3][0] - cu.p[2][0]) * kDirZ[d] - (cu.p[3][1] - cu.p[2][1]) * kDirX[d] == 0.0;
  }
  Cubic s;
  radius = radius && detail::segmentCubic(cfg, a, b, 0, s).empty() && minRadius(s) >= double(cfg.rMin());
  Check(colinear, "R12 P1-P0 e P3-P2 colineares ao eixo (exato)");
  Check(radius, "R13 segmento deslocado tem minRadius >= rMin");
  // R13: com jitter 0.15 toda geracao passa (segmentCubic devolve rmin se nenhum h serve).
  bool all = true;
  for (uint32_t seed = 1; seed <= 20; ++seed) all = all && generate(Cfg(Preset::Small, seed, 0.15f)).error.empty();
  Check(all, "R13 jitter 0.15, seeds 1..20 (small): todo segmento com raio >= rMin");
}

// Grupo-pai com `count` filhos em addBatched(256): numero de lotes e tamanho do ultimo.
void BatchCase(int count, int wantBatches) {
  Plan p;
  const int32_t root = addNode(p, -1, NodeKind::Group, "Root");
  addBatched(p, root, "T", count, 256, [&](int32_t par, int n) { addNode(p, par, NodeKind::Prop, "E%d", n); });
  int batches = 0, leaves = 0, lastSize = 0;
  bool small = true;
  for (size_t i = 1; i < p.nodes.size(); ++i) {
    if (p.nodes[i].kind == NodeKind::Prop) { ++leaves; continue; }
    ++batches;
    int kids = 0;
    for (const PlanNode& c : p.nodes) kids += c.parent == int32_t(i);
    small = small && kids <= 256;
    lastSize = kids;
  }
  const int wantLast = wantBatches ? count - 256 * (wantBatches - 1) : 0;
  Check(batches == wantBatches && leaves == count && small && lastSize == wantLast,
        "R21 addBatched com " + std::to_string(count) + " filhos = " + std::to_string(wantBatches) + " lotes");
}

void TestHierarchy() {
  const Plan p = generate(Cfg(Preset::Small, 42));
  int rootKids = 0;
  bool order = true, ident = true;
  for (size_t i = 0; i < p.nodes.size(); ++i) {
    const PlanNode& n = p.nodes[i];
    order = order && (i == 0 ? n.parent == -1 : n.parent >= 0 && size_t(n.parent) < i);   // R23
    rootKids += n.parent == 0;
    if (n.kind == NodeKind::Group)
      ident = ident && n.pos.x == 0 && n.pos.y == 0 && n.pos.z == 0 && n.scale.x == 1 && n.scale.y == 1 && n.scale.z == 1;
  }
  Check(order, "R23 pai sempre antes do filho");
  Check(rootKids == 3, "R19/U10 com agentes (small: 60 carros, 250 pedestres) a raiz tem 3 filhos diretos");
  Config noAg = Cfg(Preset::Small, 42);
  noAg.cars = noAg.npcs = 0;
  int rootKids0 = 0;
  for (const PlanNode& n : generate(noAg).nodes) rootKids0 += n.parent == 0;
  Check(rootKids0 == 2, "R19/U10 sem agentes a raiz continua com 2 filhos (sem Agents_Group)");
  Check(ident, "R22 grupos com transform identidade");

  const Plan big = generate(Cfg(Preset::Stress, 42));
  std::vector<int> kids(big.nodes.size(), 0);
  for (const PlanNode& n : big.nodes) if (n.parent >= 0) ++kids[size_t(n.parent)];
  Check(big.error.empty() && *std::max_element(kids.begin(), kids.end()) <= 256, "R21 stress: nenhum no com mais de 256 filhos");

  BatchCase(0, 0); BatchCase(1, 0); BatchCase(256, 0); BatchCase(257, 2); BatchCase(513, 3);

  // R77: prefixos de nome por tipo.
  bool names = true;
  int seen[5] = {};
  for (const PlanNode& n : p.nodes) {
    if (n.kind == NodeKind::Building) { names = names && StartsWith(n.name, "Bld_"); ++seen[0]; }
    if (n.kind == NodeKind::Prop) { names = names && StartsWith(n.name, "Prop_"); ++seen[1]; }
    if (n.kind == NodeKind::Road) { names = names && StartsWith(n.name, "Road_Bez_"); ++seen[2]; }
    if (n.kind == NodeKind::Intersection) { names = names && StartsWith(n.name, "Intersection_"); ++seen[3]; }
    if (StartsWith(n.name, "Block_")) ++seen[4];
  }
  Check(names && seen[0] && seen[1] && seen[2] && seen[3] && seen[4], "R77 prefixos Block_, Bld_, Prop_, Road_Bez_, Intersection_");
}

// Estagio 5 (doc 81, 2c): carros em pistas, pedestres no anel de calcada, SCC unica, determinismo e cidade sem agentes intacta.
void TestAgents() {
  const float kLen = tool::ai::IdmParams{}.len, kS0 = tool::ai::IdmParams{}.s0;
  for (Preset pr : {Preset::Small, Preset::Medium, Preset::Stress})
    for (float jit : {0.0f, 0.15f}) {
      const Config cfg = Cfg(pr, 42, jit);
      const std::string tag = std::string(" (") + presetName(pr) + ", jitter " + (jit > 0 ? "0.15" : "0") + ")";
      const Plan a = generate(cfg), b = generate(cfg);
      Check(a.error.empty(), "2c geracao com agentes ok" + tag);
      if (!a.error.empty()) continue;
      bool same = a.hash == b.hash && a.agents.size() == b.agents.size() && a.nodes.size() == b.nodes.size();
      for (size_t i = 0; same && i < a.agents.size(); ++i)
        same = a.agents[i].node == b.agents[i].node && a.agents[i].lane == b.agents[i].lane && a.agents[i].s == b.agents[i].s &&
               a.agents[i].patience == b.agents[i].patience && a.agents[i].pathId == b.agents[i].pathId;
      Check(same && a.agents.size() == size_t(cfg.cars + cfg.npcs), "2c mesmo Plan para a mesma seed e populacao exata" + tag);

      // R16: uma unica SCC, a partir das cubicas do proprio Plan (nao so a do gerador)
      tool::ai::LaneGraph g;
      const bool built = buildLaneGraph(a, cfg, g);
      Check(built && g.sccCount == 1 && g.nRoadLanes == 2 * a.segments.size() && a.segments.size() == a.meshes.size() - size_t(cfg.blocksX + 1) * size_t(cfg.blocksZ + 1),
            "R16 LaneGraph do Plan tem uma unica SCC e 2 pistas por segmento" + tag);

      // carros: no maximo um por vaga; na mesma pista a folga nunca passa de s0 para baixo; pistas e s validos
      std::map<uint32_t, std::vector<float>> byLane;
      std::vector<const PlanAgent*> peds;
      bool laneOk = true, nameOk = true;
      for (const PlanAgent& ag : a.agents) {
        const PlanNode& n = a.nodes[size_t(ag.node)];
        if (ag.kind == AgentKind::Car) {
          laneOk = laneOk && built && ag.lane < g.nRoadLanes && ag.s >= kLen && ag.s <= g.length[ag.lane] && ag.patience >= 7.5f && ag.patience <= 12.5f;
          nameOk = nameOk && n.kind == NodeKind::Car && StartsWith(n.name, "Car_");
          byLane[ag.lane].push_back(ag.s);
        } else {
          nameOk = nameOk && n.kind == NodeKind::Npc && StartsWith(n.name, "NPC_");
          peds.push_back(&ag);
        }
      }
      bool gapOk = true;
      for (auto& kv : byLane) {
        std::sort(kv.second.begin(), kv.second.end());
        for (size_t i = 1; i < kv.second.size(); ++i) gapOk = gapOk && kv.second[i] - kv.second[i - 1] - kLen >= kS0 - 1e-3f;
      }
      Check(laneOk && nameOk, "2c carros em pistas validas, paciencia em [7,5; 12,5], nomes Car_/NPC_ (R77)" + tag);
      Check(gapOk, "2c nenhum par de carros na mesma pista com folga < s0" + tag);

      // pedestres: anel a 1,25 m fora de algum Plane e distancia entre quaisquer dois >= 2r + 0,5
      std::vector<PlanNode> planes;
      for (const PlanNode& n : a.nodes) if (n.kind == NodeKind::Plane && StartsWith(n.name, "Ground_Plane_")) planes.push_back(n);
      bool ring = true, apart = true;
      for (size_t i = 0; i < peds.size(); ++i) {
        const PlanNode& n = a.nodes[size_t(peds[i]->node)];
        bool onRing = false;
        for (const PlanNode& pl : planes) {
          const float d = std::fmax(std::fabs(n.pos.x - pl.pos.x), std::fabs(n.pos.z - pl.pos.z)) - cfg.planeSize * 0.5f;
          if (std::fabs(d - 1.25f) < 1e-2f) { onRing = true; break; }
        }
        ring = ring && onRing && peds[i]->pathId % 4 == 0 && peds[i]->lane < 4;
        for (size_t k = i + 1; k < peds.size(); ++k) {
          const PlanNode& m = a.nodes[size_t(peds[k]->node)];
          apart = apart && std::hypot(n.pos.x - m.pos.x, n.pos.z - m.pos.z) >= 1.1f - 1e-3f;
        }
      }
      Check(ring && !peds.empty(), "2c pedestres no anel de calcada a 1,25 m do Plane" + tag);
      Check(apart, "2c pedestres sem sobreposicao (distancia >= 2r + 0,5)" + tag);
    }

  // Cidade sem agentes: mesmos nos, sem Agents_Group, e o hash do prefixo da cidade com agentes e identico (planHash nao muda).
  Config c0 = Cfg(Preset::Small, 42);
  c0.cars = c0.npcs = 0;
  const Plan p0 = generate(c0), p1 = generate(Cfg(Preset::Small, 42));
  Plan prefix = p1;
  prefix.nodes.resize(p0.nodes.size());
  prefix.agents.clear();
  Check(p0.error.empty() && p0.agents.empty() && p0.nodes.size() < p1.nodes.size() && p0.hash == planHash(prefix) && p0.hash == planHash(p0),
        "2c planHash de uma cidade sem agentes nao muda (igual ao prefixo da cidade com agentes)");
  bool noGroup = true;
  for (const PlanNode& n : p0.nodes) noGroup = noGroup && std::strcmp(n.name, "Agents_Group") != 0;
  Check(noGroup, "2c sem agentes nao existe Agents_Group");

  // R98: carros demais = erro "cars" e Plan vazio (nada para a cena receber)
  Config many = Cfg(Preset::Small, 42);
  many.cars = kCarsMax;
  const Plan pe = generate(many);
  Check(pe.error == "cars" && pe.nodes.empty() && pe.agents.empty(), "R98 cars alem das vagas: Plan.error = cars e nenhum no");
}

void TestSoftCap() {
  // R99: o corte fica em wbcmd::build (precisa do Editor); aqui provamos que 32x32 passa do soft cap e force vem desligado.
  Config cfg = Cfg(Preset::Small, 42);
  cfg.blocksX = cfg.blocksZ = 32;
  const Plan p = generate(cfg);
  Check(p.error.empty() && p.nodes.size() > cfg.softCap && !cfg.force, "R99 32x32 passa do Soft Cap e exige force=1");
}

}  // namespace

// Roda os testes puros do World Builder (T1-T4). Retorna 1 se algo falhou.
int main() {
  TestPcg32();
  TestValidate();
  TestLut();
  TestRibbon();
  TestIntersection();
  TestHashAndClearance();
  TestLots();
  TestPads();
  TestBlockKinds();
  TestCubicRules();
  TestHierarchy();
  TestAgents();
  TestSoftCap();
  std::printf("%s (%d falhas)\n", gFailures ? "FALHOU" : "TODOS OK", gFailures);
  return gFailures ? 1 : 0;
}
