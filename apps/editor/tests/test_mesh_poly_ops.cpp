// Processo 001 (Mesh Editor), Parte A: operadores de topologia sobre PolyMesh e regressao de P7 (triangulate).
#include "test_summary.hpp"
#include "mesh_poly_ops.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

int gFailures = 0;
// Falha com nome da malha e da operacao, para o log dizer o que quebrou.
void Report(bool ok, const char* shape, const char* what) {
  if (!ok) { ++gFailures; std::printf("FALHOU: %s / %s\n", shape, what); }
}

namespace mp = editor::mesh_poly;
namespace me = editor::mesh_edit;

// Area com sinal (2x) de um triangulo no plano XY; positiva = mesma orientacao do poligono anti-horario.
float triArea2(const mp::Vec3& a, const mp::Vec3& b, const mp::Vec3& c) {
  return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

// Triangulacao valida: n-2 triangulos, todos com a orientacao do poligono, soma igual a area do poligono.
void checkTriangulation(const std::vector<mp::Vec3>& pts, const char* what) {
  float polyArea2 = 0.f;
  for (std::size_t i = 0; i < pts.size(); ++i) {
    const auto& p = pts[i];
    const auto& q = pts[(i + 1) % pts.size()];
    polyArea2 += p.x * q.y - q.x * p.y;
  }
  std::vector<std::array<int, 3>> tris;
  mp::detail::triangulate(pts, {0.f, 0.f, 1.f}, tris);
  Report(tris.size() == pts.size() - 2, "poligono", what);
  float sum = 0.f;
  bool allPositive = true;
  for (const auto& t : tris) {
    const float a2 = triArea2(pts[static_cast<std::size_t>(t[0])], pts[static_cast<std::size_t>(t[1])], pts[static_cast<std::size_t>(t[2])]);
    if (a2 <= 1e-6f) allPositive = false;
    sum += a2;
  }
  Report(allPositive, "poligono", what);
  Report(std::fabs(sum - polyArea2) < 1e-4f, "poligono", what);
}

// P7: a orelha so olhava vertices; uma aresta que cruza a diagonal (fora de qualquer vertice) passava e sobrava
// triangulo com orientacao invertida. Poligonos simples, anti-horario (conferidos fora do teste).
void testTriangulateNineGonEdgeCrossesDiagonal() {
  checkTriangulation({{-1.f, -3.f, 0.f}, {0.f, -3.f, 0.f}, {3.f, -3.f, 0.f}, {3.f, -1.f, 0.f}, {3.f, 0.f, 0.f},
                      {2.f, 1.f, 0.f}, {0.f, 1.f, 0.f}, {-1.f, 2.f, 0.f}, {-3.f, 2.f, 0.f}},
                     "P7: nonagono com aresta cruzando a diagonal da orelha");
}

// P7: mesmo defeito em outro desenho (23% dos poligonos simples aleatorios falhavam antes da correcao).
void testTriangulateNineGonSecondShape() {
  checkTriangulation({{0.f, -3.f, 0.f}, {3.f, -3.f, 0.f}, {3.f, 2.f, 0.f}, {2.f, 3.f, 0.f}, {1.f, 3.f, 0.f},
                      {0.f, 1.f, 0.f}, {0.f, 2.f, 0.f}, {-1.f, 2.f, 0.f}, {-3.f, 0.f, 0.f}},
                     "P7: segundo nonagono com diagonal cruzada");
}

// Ida e volta do editor (criterio 3): PolyMesh -> toObj (com faceTris) -> fromObj -> fromMesh com os grupos do arquivo.
bool reopenClosed(const mp::PolyMesh& p) {
  const std::string obj = me::toObj(p.toMesh(), p.faceTris());
  tool::Mesh re;
  if (!me::fromObj(obj, re)) return false;
  const auto groups = me::objFaceTris(obj);
  return mp::fromMesh(re, nullptr, &groups).isClosedManifold();
}

struct Shape { const char* name; mp::PolyMesh poly; };

std::vector<Shape> shapes() {
  return {{"cubo", mp::fromMesh(tool::Mesh::cube())},
          {"esfera", mp::fromMesh(tool::Mesh::sphere(0.5f, 12, 6))},
          {"cilindro", mp::fromMesh(tool::Mesh::cylinder(0.5f, 1.f, 12))}};
}

std::vector<std::uint8_t> onlyFace(std::size_t faces, std::size_t fi) {
  std::vector<std::uint8_t> s(faces, 0);
  s[fi] = 1;
  return s;
}

// Criterios 1 e 3: cada operacao, sobre cada malha pronta, deixa a malha fechada e salvavel.
void testEachOpKeepsClosedAndReopens() {
  for (const auto& s : shapes()) {
    const mp::PolyMesh& base = s.poly;
    Report(base.isClosedManifold() && reopenClosed(base), s.name, "base fechada e salvavel");
    const auto one = onlyFace(base.f.size(), 0);
    const std::vector<std::uint8_t> all(base.f.size(), 1);
    {
      mp::PolyMesh p = base;
      Report(mp::subdivideFaces(p, one, nullptr) && p.isClosedManifold() && reopenClosed(p), s.name, "subdividir uma face");
    }
    {
      mp::PolyMesh p = base;
      Report(mp::subdivideFaces(p, all, nullptr) && p.isClosedManifold() && reopenClosed(p), s.name, "subdividir todas");
    }
    {
      mp::PolyMesh p = base;
      std::vector<std::uint8_t> vm(p.v.size(), 0);
      const auto e = base.edges().front();
      vm[e.first] = vm[e.second] = 1;
      Report(mp::mergeVerts(p, vm) == 1 && p.isClosedManifold() && reopenClosed(p), s.name, "juntar 2 vertices de uma aresta");
    }
    for (int axis = 0; axis < 3; ++axis) {
      mp::PolyMesh p = base;
      Report(mp::mirror(p, axis) && p.isClosedManifold() && reopenClosed(p), s.name, "espelhar");
    }
  }
}

// Criterio 2: apagar uma face e fillHoles volta a fechar; em malha fechada devolve 0 e o hash nao muda.
void testFillHolesClosesDeletedFace() {
  for (const auto& s : shapes()) {
    mp::PolyMesh p = s.poly;
    Report(mp::deleteFaces(p, onlyFace(p.f.size(), 0)) == 1 && !p.isClosedManifold(), s.name, "apagar uma face deixa aberta");
    Report(mp::fillHoles(p) == 1 && p.isClosedManifold() && reopenClosed(p), s.name, "fillHoles fecha o buraco");
    mp::PolyMesh q = s.poly;
    const std::uint64_t h = q.hash();
    Report(mp::fillHoles(q) == 0 && q.hash() == h, s.name, "malha fechada: 0 e hash igual");
  }
}

// Criterio 4: UV continua e as faces novas ficam dentro do retangulo de UV da face de origem.
void testSubdivideKeepsUvInsideSourceFace() {
  const mp::PolyMesh base = mp::fromMesh(tool::Mesh::cube());
  Report(base.hasUv, "cubo", "UV presente na malha base");
  float u0 = 1e30f, u1 = -1e30f, w0 = 1e30f, w1 = -1e30f;
  for (const auto& l : base.f[0].loops) {
    u0 = std::fmin(u0, l.u); u1 = std::fmax(u1, l.u);
    w0 = std::fmin(w0, l.w); w1 = std::fmax(w1, l.w);
  }
  mp::PolyMesh p = base;
  const std::size_t made = base.f[0].loops.size();   // quad: vira n quads em torno do centro
  Report(mp::subdivideFaces(p, onlyFace(p.f.size(), 0), nullptr) && p.hasUv, "cubo", "subdividir mantem UV");
  Report(p.f.size() == base.f.size() - 1 + made, "cubo", "subdividir uma face de quad gera 4 quads");
  bool inside = true;
  for (std::size_t fi = p.f.size() - made; fi < p.f.size(); ++fi)
    for (const auto& l : p.f[fi].loops)
      if (l.u < u0 - 1e-5f || l.u > u1 + 1e-5f || l.w < w0 - 1e-5f || l.w > w1 + 1e-5f) inside = false;
  Report(inside, "cubo", "UV das faces novas dentro da face de origem");
}

// Vizinha nao selecionada ganha o ponto medio na propria borda (sem isso a malha abre).
void testUnselectedNeighborGetsEdgePoint() {
  mp::PolyMesh p = mp::fromMesh(tool::Mesh::cube());
  Report(mp::subdivideFaces(p, onlyFace(p.f.size(), 0), nullptr), "cubo", "subdividir uma face");
  std::size_t fivers = 0;
  for (const auto& fc : p.f) if (fc.loops.size() == 5) ++fivers;
  Report(fivers == 4, "cubo", "4 vizinhas viram pentagonos");
}

// Criterio 5: o material da face de origem passa para as faces criadas.
void testSubdivideKeepsSlot() {
  mp::PolyMesh p = mp::fromMesh(tool::Mesh::cube());
  p.f[0].slot = 7;
  const std::size_t made = p.f[0].loops.size();
  Report(mp::subdivideFaces(p, onlyFace(p.f.size(), 0), nullptr), "cubo", "subdividir com slot");
  bool slotOk = true;
  for (std::size_t fi = p.f.size() - made; fi < p.f.size(); ++fi) if (p.f[fi].slot != 7) slotOk = false;
  Report(slotOk, "cubo", "faces novas herdam o slot");
}

// Lacuna da sentenca 001: UV e material tambem valem para espelhar e juntar.
void testMirrorAndMergeKeepUvAndSlot() {
  mp::PolyMesh base = mp::fromMesh(tool::Mesh::cube());
  for (std::size_t fi = 0; fi < base.f.size(); ++fi) base.f[fi].slot = static_cast<std::uint16_t>(fi);
  // Todo canto novo fica dentro do retangulo de UV da face que tem o mesmo slot.
  auto insideSource = [&](const mp::PolyMesh& p) {
    for (const auto& fc : p.f) {
      if (fc.slot >= base.f.size()) return false;
      float u0 = 1e30f, u1 = -1e30f, w0 = 1e30f, w1 = -1e30f;
      for (const auto& l : base.f[fc.slot].loops) { u0 = std::fmin(u0, l.u); u1 = std::fmax(u1, l.u); w0 = std::fmin(w0, l.w); w1 = std::fmax(w1, l.w); }
      for (const auto& l : fc.loops) if (l.u < u0 - 1e-5f || l.u > u1 + 1e-5f || l.w < w0 - 1e-5f || l.w > w1 + 1e-5f) return false;
    }
    return p.hasUv;
  };
  // Direcao da normal da face de origem: o material tem de continuar no mesmo lado do cubo.
  auto sameSide = [&](const mp::PolyMesh& p, int flipAxis) {
    for (std::size_t fi = 0; fi < p.f.size(); ++fi) {
      const auto a = p.faceNormal(fi), b = base.faceNormal(p.f[fi].slot);
      for (int k = 0; k < 3; ++k)
        if (k != flipAxis && a.x * b.x + a.y * b.y + a.z * b.z <= 0.f && std::fabs(mp::detail::comp(b, k)) > 1e-6f) return false;
    }
    return true;
  };
  for (int axis = 0; axis < 3; ++axis) {
    mp::PolyMesh p = base;
    Report(mp::mirror(p, axis) && insideSource(p), "cubo", "espelhar mantem UV e slot da face de origem");
    Report(sameSide(p, axis), "cubo", "espelhar mantem o material no lado certo");
  }
  mp::PolyMesh m = base;
  std::vector<std::uint8_t> vm(m.v.size(), 0);
  const auto e = m.edges().front();
  vm[e.first] = vm[e.second] = 1;
  Report(mp::mergeVerts(m, vm) == 1 && m.f.size() == base.f.size() && insideSource(m), "cubo", "juntar mantem UV e slot de cada face");
}

// Salvar e reabrir devolve as mesmas faces, inclusive as de 5+ cantos (antes 9 faces voltavam como 17).
void testObjKeepsNgons() {
  for (auto& [name, base] : shapes()) {
    mp::PolyMesh p = base;
    std::vector<std::uint8_t> s(p.f.size(), 0), out;
    s[0] = 1;
    mp::subdivideFaces(p, s, &out);
    const std::string obj = me::toObj(p.toMesh(), p.faceTris());
    tool::Mesh re;
    const bool read = me::fromObj(obj, re);
    const auto groups = me::objFaceTris(obj);
    const mp::PolyMesh back = mp::fromMesh(re, nullptr, &groups);
    bool same = read && groups == p.faceTris() && back.f.size() == p.f.size();
    for (std::size_t fi = 0; same && fi < p.f.size(); ++fi) same = back.f[fi].loops.size() == p.f[fi].loops.size();
    Report(same && back.isClosedManifold(), name, "salvar e reabrir mantem as faces de 5 ou mais cantos");
  }
  // Dois triangulos coplanares de materiais diferentes nao viram um quad; os do mesmo material viram.
  const tool::Mesh cube = tool::Mesh::cube();
  std::vector<std::uint16_t> slots(cube.idx.size() / 3, 0);
  slots[0] = 1;
  Report(mp::fromMesh(cube, nullptr, nullptr, &slots).f.size() == 7, "cubo", "material separa so o par de triangulos diferente");
  // O material tem de sair gravado na face, com e sem grupos.
  slots.assign(slots.size(), 0);
  slots[2] = slots[3] = 1;
  const std::vector<std::uint32_t> pairs(slots.size() / 2, 2u);
  for (const auto* groups : {static_cast<const std::vector<std::uint32_t>*>(nullptr), &pairs}) {
    std::vector<int> triFace;
    const mp::PolyMesh p = mp::fromMesh(cube, &triFace, groups, &slots);
    bool same = p.f.size() == 6;
    for (std::size_t t = 0; same && t < slots.size(); ++t) same = p.f[static_cast<std::size_t>(triFace[t])].slot == slots[t];
    Report(same, "cubo", groups ? "fromMesh grava o material na face (com grupos)" : "fromMesh grava o material na face");
  }
}

// Triangulo vira 4 triangulos; a area total continua a mesma e as faces novas ficam selecionadas.
void testSubdivideTriangleMakesFourSelected() {
  mp::PolyMesh t;
  t.v = {{0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}};
  t.f.push_back(mp::Face{{{0, 0.f, 0.f}, {1, 1.f, 0.f}, {2, 0.f, 1.f}}, 0});
  std::vector<std::uint8_t> outSel;
  Report(mp::subdivideFaces(t, {1}, &outSel), "triangulo", "subdividir");
  Report(t.f.size() == 4, "triangulo", "4 triangulos");
  Report(outSel == std::vector<std::uint8_t>{1, 1, 1, 1}, "triangulo", "novas faces selecionadas");
  float area = 0.f;
  for (std::size_t fi = 0; fi < t.f.size(); ++fi) area += 0.5f * me::vecLen(t.faceNormal(fi));
  Report(std::fabs(area - 0.5f) < 1e-5f, "triangulo", "area total preservada");
}

// Criterio 6: vazio, mascara curta ou selecao vazia devolvem falso/0 sem mexer na malha.
void testEmptyAndShortInputsDoNothing() {
  mp::PolyMesh e;
  const std::vector<std::uint8_t> none;
  Report(!mp::subdivideFaces(e, none, nullptr) && e.f.empty(), "vazia", "subdividir");
  Report(!mp::mirror(e, 0) && e.v.empty(), "vazia", "espelhar");
  Report(mp::fillHoles(e) == 0 && mp::mergeVerts(e, none) == 0, "vazia", "fillHoles e mergeVerts");
  Report(mp::deleteVerts(e, none) == 0 && mp::deleteFaces(e, none) == 0 && mp::deleteEdges(e, {}) == 0, "vazia", "delete");

  mp::PolyMesh c = mp::fromMesh(tool::Mesh::cube());
  const std::uint64_t h = c.hash();
  Report(!mp::subdivideFaces(c, none, nullptr) && c.hash() == h, "cubo", "selecao vazia nao muda");
  Report(!mp::mirror(c, 3) && c.hash() == h, "cubo", "eixo invalido nao muda");
  std::vector<std::uint8_t> oneVert(c.v.size(), 0);
  oneVert[0] = 1;
  Report(mp::mergeVerts(c, oneVert) == 0 && c.hash() == h, "cubo", "1 vertice marcado nao muda");
  const std::vector<std::uint8_t> shortMask(2, 1);
  Report(mp::mergeVerts(c, shortMask) <= 1, "cubo", "mascara curta nao acessa fora do limite");
}

// Espelhar uma face contida no plano x=0 faz ela sumir; sem lado positivo nada muda e devolve falso.
void testMirrorDropsFaceOnPlane() {
  mp::PolyMesh pl;
  pl.v = {{0.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 1.f, 1.f}, {0.f, 0.f, 1.f}};
  pl.f.push_back(mp::Face{{{0, 0.f, 0.f}, {1, 0.f, 0.f}, {2, 0.f, 0.f}, {3, 0.f, 0.f}}, 0});
  const std::uint64_t h = pl.hash();
  Report(!mp::mirror(pl, 0) && pl.f.size() == 1 && pl.hash() == h, "plano", "face no plano some e nada muda");
}

// Apagar: uma aresta encosta em 2 faces; um vertice de cubo encosta em 3.
void testDeleteByEdgeAndVertex() {
  const mp::PolyMesh base = mp::fromMesh(tool::Mesh::cube());
  mp::PolyMesh a = base;
  Report(mp::deleteEdges(a, {base.edges().front()}) == 2, "cubo", "apagar aresta remove 2 faces");
  mp::PolyMesh v = base;
  std::vector<std::uint8_t> vm(v.v.size(), 0);
  vm[0] = 1;
  Report(mp::deleteVerts(v, vm) == 3, "cubo", "apagar vertice remove 3 faces");
}

// Altura minima de um triangulo = 2 x area / maior lado.
float triHeight(const mp::Vec3& a, const mp::Vec3& b, const mp::Vec3& c) {
  auto len = [](const mp::Vec3& p, const mp::Vec3& q) { return std::sqrt((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y)); };
  const float longest = std::max({len(a, b), len(b, c), len(c, a)});
  return longest > 0.f ? std::fabs(triArea2(a, b, c)) / longest : 0.f;
}

// P7 (caso do coordenador): m quase sobre a aresta a-b. Com m 1e-7 para fora, a orelha em c (b,c,a) era aceita
// e sobrava (a,m,b) sem altura. Vale para m fora, exatamente sobre e dentro: nenhum triangulo abaixo de 1e-4 de altura.
void testTriangulateNearCollinearMidpointNoSliver() {
  for (const float yOff : {-1e-7f, 0.f, 1e-7f}) {
    const std::vector<mp::Vec3> pts = {{0.5f, 1.f, 0.f}, {0.f, 0.f, 0.f}, {0.5f, yOff, 0.f}, {1.f, 0.f, 0.f}};
    std::vector<std::array<int, 3>> tris;
    mp::detail::triangulate(pts, {0.f, 0.f, 1.f}, tris);
    Report(tris.size() == 2, "quase alinhado", "dois triangulos");
    float minH = 1e30f;
    for (const auto& t : tris)
      minH = std::min(minH, triHeight(pts[static_cast<std::size_t>(t[0])], pts[static_cast<std::size_t>(t[1])], pts[static_cast<std::size_t>(t[2])]));
    Report(minH >= 1e-4f, "quase alinhado", "altura minima >= 1e-4 (sem fresta)");
  }
}

}  // namespace

int main() {
  testTriangulateNineGonEdgeCrossesDiagonal();
  testTriangulateNineGonSecondShape();
  testTriangulateNearCollinearMidpointNoSliver();
  testEachOpKeepsClosedAndReopens();
  testFillHolesClosesDeletedFace();
  testSubdivideKeepsUvInsideSourceFace();
  testUnselectedNeighborGetsEdgePoint();
  testSubdivideKeepsSlot();
  testMirrorAndMergeKeepUvAndSlot();
  testObjKeepsNgons();
  testSubdivideTriangleMakesFourSelected();
  testEmptyAndShortInputsDoNothing();
  testMirrorDropsFaceOnPlane();
  testDeleteByEdgeAndVertex();
  return editor::tests::finish(gFailures);
}
