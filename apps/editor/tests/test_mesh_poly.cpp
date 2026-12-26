// Q-223/Q-224: PolyMesh (round trip, extrude, inset, weld, flip, dissolve) e anel de undo por hash. Sem janela.
#include "test_summary.hpp"
#include "mesh_poly.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>

#include <cmath>
#include <cstdio>
#include <set>

namespace {

int gFailures = 0;
void Check(bool ok, const char* what) {
  if (!ok) { ++gFailures; std::printf("FALHOU: %s\n", what); }
}

namespace mp = editor::mesh_poly;
namespace me = editor::mesh_edit;

// Malha fechada e limpa pelo diagnoseMesh (indices soldados: uma posicao = um vertice).
bool cleanClosed(const mp::PolyMesh& p) {
  const auto d = me::diagnoseMesh(p.toMesh(nullptr, true));
  return d.nonManifoldEdges == 0 && d.boundaryEdges == 0 && d.degenerateFaces == 0 && d.looseVertices == 0 && p.isClosedManifold();
}

std::set<std::array<long long, 3>> posSet(const mp::PolyMesh& p) {
  std::set<std::array<long long, 3>> s;
  for (const auto& v : p.v) s.insert(mp::detail::quant(v));
  return s;
}

// Grade n x m no plano XZ (normal +Y), 2 triangulos por celula; altura y = h(x, z); UV = (x, z).
template <typename H>
tool::Mesh gridMesh(int n, int m, H h) {
  tool::Mesh g;
  for (int j = 0; j <= m; ++j)
    for (int i = 0; i <= n; ++i) {
      const float x = static_cast<float>(i), z = static_cast<float>(j);
      g.pos.push_back({x, h(x, z), z});
      g.uv.push_back(x);
      g.uv.push_back(z);
    }
  for (int j = 0; j < m; ++j)
    for (int i = 0; i < n; ++i) {
      const std::uint32_t a = static_cast<std::uint32_t>(j * (n + 1) + i), b = a + 1, c = a + static_cast<std::uint32_t>(n) + 1, d = c + 1;
      for (std::uint32_t k : {a, c, d, a, d, b}) g.idx.push_back(k);
    }
  return g;
}

// PolyMesh so de triangulos (o que o editor mostra antes da conversao).
mp::PolyMesh rawTris(const tool::Mesh& m) {
  const std::vector<std::uint32_t> ones(m.idx.size() / 3, 1u);
  return mp::fromMesh(m, nullptr, &ones);
}

std::size_t countSides(const mp::PolyMesh& p, std::size_t sides) {
  std::size_t n = 0;
  for (const auto& f : p.f) n += f.loops.size() == sides ? 1 : 0;
  return n;
}

float area(const tool::Mesh& m) {
  float a = 0.f;
  for (std::size_t t = 0; t + 2 < m.idx.size(); t += 3) a += 0.5f * me::vecLen(me::triangleNormal(m.pos[m.idx[t]], m.pos[m.idx[t + 1]], m.pos[m.idx[t + 2]]));
  return a;
}

// Dois triangulos com a aresta comum (1,2); o 4o vertice define dobra/concavidade.
mp::PolyMesh pairMesh(tool::Vec3 d) {
  mp::PolyMesh p;
  p.v = {{0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, d};
  mp::Face a, b;
  a.loops = {{0, 0.f, 0.f}, {1, 1.f, 0.f}, {2, 0.f, 1.f}};
  b.loops = {{2, 0.f, 1.f}, {1, 1.f, 0.f}, {3, 1.f, 1.f}};
  p.f = {a, b};
  p.hasUv = true;
  return p;
}

}  // namespace

int main() {
  const tool::Mesh cube = tool::Mesh::cube(0.5f);

  // 1) Round trip do cubo: 24 vertices/12 triangulos -> 8 vertices, 6 quads -> 12 triangulos.
  mp::PolyMesh p = mp::fromMesh(cube);
  Check(p.v.size() == 8 && p.f.size() == 6, "cubo vira 8 vertices e 6 faces");
  bool allQuads = true;
  for (const auto& f : p.f) allQuads = allQuads && f.loops.size() == 4;
  Check(allQuads, "as 6 faces sao quads");
  Check(cleanClosed(p), "cubo poly e fechado e passa diagnoseMesh");
  Check(p.edges().size() == 12, "cubo tem 12 arestas");
  const auto he = p.halfEdges();
  Check(he.he.size() == 24 && he.boundary == 0 && he.nonManifold == 0, "half-edge: 24, todos com par");
  {
    std::vector<int> map;
    const tool::Mesh back = p.toMesh(&map);
    Check(back.idx.size() == 36 && map.size() == 12 && back.pos.size() == 24, "volta chapada: 12 triangulos, 24 vertices, mapa tri->face");
    std::set<std::array<long long, 3>> a, b;
    for (const auto& v : cube.pos) a.insert(mp::detail::quant(v));
    for (const auto& v : back.pos) b.insert(mp::detail::quant(v));
    Check(a == b, "round trip mantem as posicoes dos vertices");
    const mp::PolyMesh again = mp::fromMesh(back);
    Check(again.f.size() == 6 && again.v.size() == 8 && posSet(again) == posSet(p), "fromMesh(toMesh(p)) devolve 6 faces e as mesmas posicoes");
  }
  Check(p.hasUv && !p.smooth, "cubo: UV por loop e normais chapadas");

  // 2) Extrude de uma face: +4 faces, +4 vertices, continua fechado; a face sobe 0.5 ao longo da normal.
  {
    mp::PolyMesh q = p;
    std::vector<std::uint8_t> sel(q.f.size(), 0), out;
    sel[0] = 1;
    const tool::Vec3 n0 = mp::detail::unit(q.faceNormal(0));
    Check(mp::extrudeRegion(q, sel, 0.5f, &out), "extrude aceita a face");
    Check(q.f.size() == 10 && q.v.size() == 12, "extrude: 6+4 faces, 8+4 vertices");
    Check(cleanClosed(q), "extrude mantem a malha fechada (manifold + diagnoseMesh)");
    Check(out.size() == q.f.size() && out[0] == 1 && out[9] == 0, "selecao de saida = face movida");
    const tool::Vec3 n1 = mp::detail::unit(q.faceNormal(0));
    Check(me::vecDot(n0, n1) > 0.999f, "a face extrudada continua apontando para fora");
    float mx = 0.f;
    for (const auto& v : q.v) mx = std::max(mx, std::max(std::fabs(v.x), std::max(std::fabs(v.y), std::fabs(v.z))));
    Check(std::fabs(mx - 1.0f) < 1e-4f, "topo da extrusao a 0.5 + 0.5 = 1.0");
    // Extrude de varias faces vizinhas (regiao): continua fechado.
    mp::PolyMesh r = p;
    std::vector<std::uint8_t> two(r.f.size(), 0);
    two[0] = two[2] = 1;
    mp::extrudeRegion(r, two, 0.2f);
    Check(cleanClosed(r), "extrude de duas faces continua fechado");
    Check(!mp::extrudeRegion(r, std::vector<std::uint8_t>(r.f.size(), 0), 0.2f), "sem selecao: extrude recusa");
  }

  // 3) Inset: mesma contagem do extrude (1 face -> 1 interna + 4 laterais), continua fechado e a face encolhe.
  {
    mp::PolyMesh q = p;
    std::vector<std::uint8_t> sel(q.f.size(), 0);
    sel[0] = 1;
    const float a0 = me::vecLen(q.faceNormal(0));
    Check(mp::insetRegion(q, sel, 0.1f), "inset aceita a face");
    Check(q.f.size() == 10 && q.v.size() == 12, "inset: 6+4 faces");
    Check(cleanClosed(q), "inset mantem a malha fechada");
    Check(me::vecLen(q.faceNormal(0)) < a0, "a face interna ficou menor");
  }

  // 4) Weld: cubo com vertices separados por face (24) -> 8.
  {
    mp::PolyMesh q;
    q.hasUv = false;
    for (const auto& f : p.f) {
      mp::Face nf;
      for (const auto& l : f.loops) { q.v.push_back(p.v[l.v]); nf.loops.push_back({static_cast<std::uint32_t>(q.v.size() - 1), 0.f, 0.f}); }
      q.f.push_back(nf);
    }
    Check(q.v.size() == 24 && !q.isClosedManifold(), "cubo separado: 24 vertices e aberto");
    Check(mp::weldByDistance(q, 1e-4f) == 16, "weld junta 16 vertices");
    Check(q.v.size() == 8 && q.f.size() == 6 && cleanClosed(q), "depois do weld: cubo fechado de 8 vertices");
    Check(posSet(q) == posSet(p), "weld mantem as posicoes");
  }

  // 5) Flip: inverte a normal e continua fechado (aresta usada nas duas direcoes).
  {
    mp::PolyMesh q = p;
    std::vector<std::uint8_t> sel(q.f.size(), 1);
    const tool::Vec3 n0 = q.faceNormal(1);
    Check(mp::flipFaces(q, sel), "flip aceita");
    Check(me::vecDot(n0, q.faceNormal(1)) < 0.f && q.isClosedManifold(), "normal invertida e malha ainda fechada");
    Check(!mp::flipFaces(q, std::vector<std::uint8_t>(q.f.size(), 0)), "flip sem selecao recusa");
  }

  // 6) Dissolve: aresta (6 faces -> 5, hexagono), vertice de canto (-3+1 faces, -1 vertice).
  {
    mp::PolyMesh q = p;
    const auto edges = q.edges();
    Check(mp::dissolveEdges(q, {edges[0]}) == 1 && q.f.size() == 5, "dissolve de aresta junta 2 faces");
    bool hex = false;
    for (const auto& f : q.f) hex = hex || f.loops.size() == 6;
    Check(hex && q.isClosedManifold(), "dissolve de aresta: n-gon de 6 cantos e malha fechada");
    mp::PolyMesh r = p;
    std::vector<std::uint8_t> vm(r.v.size(), 0);
    vm[0] = 1;
    Check(mp::dissolveVerts(r, vm) == 1 && r.f.size() == 4 && r.v.size() == 7, "dissolve de canto: 4 faces e 7 vertices");
    Check(r.isClosedManifold(), "dissolve de vertice mantem a malha fechada");
  }

  // 7) Undo/redo em anel devolve o mesmo hash e respeita o limite.
  {
    mp::PolyRing ring;
    mp::PolyMesh s0 = p, s1 = p, s2;
    std::vector<std::uint8_t> sel(p.f.size(), 0);
    sel[0] = 1;
    mp::extrudeRegion(s1, sel, 0.5f);
    s2 = s1;
    std::vector<std::uint8_t> sel2(s2.f.size(), 0);
    sel2[0] = 1;
    mp::insetRegion(s2, sel2, 0.05f);
    const auto h0 = s0.hash(), h1 = s1.hash(), h2 = s2.hash();
    Check(h0 != h1 && h1 != h2, "snapshots diferentes tem hashes diferentes");
    ring.reset(s0);
    ring.push(s1);
    ring.push(s2);
    Check(ring.cur().hash() == h2 && ring.size() == 3, "anel guarda 3 snapshots");
    ring.undo();
    Check(ring.cur().hash() == h1, "undo 1 = hash do passo 1");
    ring.undo();
    Check(ring.cur().hash() == h0 && !ring.canUndo(), "undo 2 = hash da base");
    ring.redo();
    ring.redo();
    Check(ring.cur().hash() == h2 && !ring.canRedo(), "redo devolve o hash final");
    ring.undo();
    ring.push(s0);   // novo passo apaga o que estava para refazer
    Check(ring.size() == 3 && !ring.canRedo() && ring.cur().hash() == h0, "push apos undo descarta o refazer");
    for (int i = 0; i < 100; ++i) ring.push(s1);
    Check(ring.size() <= mp::PolyRing::kMaxSnaps && ring.cur().hash() == h1, "anel limitado a 64 snapshots");
  }

  // 8) Tris to Quads: grade curva (celulas nao planas) vira so quads, sem mudar a superficie.
  const auto wavy = [](float x, float z) { return 0.25f * std::sin(x * 0.9f) * std::cos(z * 0.7f); };
  {
    const tool::Mesh g = gridMesh(8, 6, wavy);
    mp::PolyMesh q = rawTris(g);
    Check(q.f.size() == 96 && countSides(q, 3) == 96, "groups de 1: fromMesh nao junta nada");
    const std::size_t bound = q.halfEdges().boundary;
    const float a0 = area(q.toMesh());
    Check(mp::trisToQuads(q, {}, 40.f) == 48 && q.f.size() == 48 && countSides(q, 4) == 48, "grade curva vira 48 quads");
    const tool::Mesh back = q.toMesh();
    Check(std::fabs(area(back) - a0) < 1e-3f, "area total preservada (mesma diagonal)");
    Check(q.halfEdges().boundary == bound && q.halfEdges().nonManifold == 0, "bordas preservadas, sem buraco");
    Check(back.idx.size() == g.idx.size() && me::diagnoseMesh(q.toMesh(nullptr, true)).degenerateFaces == 0, "toMesh sem degeneradas");
    bool uvOk = true;
    for (const auto& f : q.f) for (const auto& l : f.loops) uvOk = uvOk && l.u == q.v[l.v].x && l.w == q.v[l.v].z;
    Check(uvOk, "UV de cada canto preservada");
    Check(q.faceNormal(0).y > 0.f, "winding preservado");
    // ordena pelo melhor par: nenhum quad atravessa duas celulas (paralelogramo)
    bool cells = true;
    for (const auto& f : q.f) {
      float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
      for (const auto& l : f.loops) { x0 = std::min(x0, q.v[l.v].x); x1 = std::max(x1, q.v[l.v].x); z0 = std::min(z0, q.v[l.v].z); z1 = std::max(z1, q.v[l.v].z); }
      cells = cells && x1 - x0 == 1.f && z1 - z0 == 1.f;
    }
    Check(cells, "melhor par: cada quad e uma celula da grade");
  }

  // 9) Esfera UV: so sobram triangulos nos polos.
  {
    const tool::Mesh sph = tool::Mesh::sphere(0.5f, 32, 16);
    mp::PolyMesh q = rawTris(sph);
    Check(mp::trisToQuads(q, {}, 40.f) > 0, "esfera junta pares");
    bool polesOnly = true;
    for (const auto& f : q.f) {
      if (f.loops.size() != 3) continue;
      bool pole = false;
      for (const auto& l : f.loops) pole = pole || std::fabs(std::fabs(q.v[l.v].y) - 0.5f) < 1e-3f;
      polesOnly = polesOnly && pole;
    }
    Check(polesOnly && countSides(q, 4) == 32u * 14u && countSides(q, 3) == 64, "esfera: quads, triangulos so nos polos");
    Check(q.isClosedManifold(), "esfera continua fechada");
  }

  // 10) Casos que nao juntam.
  {
    mp::PolyMesh flat = pairMesh({1.f, 1.f, 0.f});
    Check(mp::trisToQuads(flat, {}, 40.f) == 1 && flat.f.size() == 1, "par plano junta");
    mp::PolyMesh fold = pairMesh({1.f, 1.f, 1.5f});
    Check(mp::trisToQuads(fold, {}, 40.f) == 0 && fold.f.size() == 2, "dobra acima do limite nao junta");
    mp::PolyMesh wide = pairMesh({1.f, 1.f, 1.5f});
    Check(mp::trisToQuads(wide, {}, 90.f) == 1, "com limite maior a mesma dobra junta");
    mp::PolyMesh conc = pairMesh({2.f, -0.5f, 0.f});
    Check(mp::trisToQuads(conc, {}, 40.f) == 0, "quad concavo nao junta");
    mp::PolyMesh seam = pairMesh({1.f, 1.f, 0.f});
    seam.f[1].loops[0].u = 0.5f;
    Check(mp::trisToQuads(seam, {}, 40.f) == 0, "costura de UV nao junta");
    mp::PolyMesh mat = pairMesh({1.f, 1.f, 0.f});
    mat.f[1].slot = 1;
    Check(mp::trisToQuads(mat, {}, 40.f) == 0, "materiais diferentes nao juntam");
    mp::PolyMesh nm = pairMesh({1.f, 1.f, 0.f});
    nm.v.push_back({0.5f, 0.5f, 1.f});
    mp::Face extra;
    extra.loops = {{1, 1.f, 0.f}, {2, 0.f, 1.f}, {4, 0.f, 0.f}};
    nm.f.push_back(extra);
    Check(mp::trisToQuads(nm, {}, 40.f) == 0 && nm.f.size() == 3, "aresta nao manifold nao junta nem quebra");
  }

  // 11) Selecao respeitada e numero impar de triangulos.
  {
    mp::PolyMesh q = rawTris(gridMesh(2, 1, [](float, float) { return 0.f; }));
    std::vector<std::uint8_t> sel = {1, 1, 0, 0}, out;
    Check(mp::trisToQuads(q, sel, 40.f, &out) == 1 && q.f.size() == 3, "so junta entre selecionadas");
    Check(out.size() == 3 && out[0] == 1 && out[1] == 0 && out[2] == 0, "selecao de saida = o quad novo");
    mp::PolyMesh one = rawTris(gridMesh(2, 1, [](float, float) { return 0.f; }));
    Check(mp::trisToQuads(one, {1, 0, 0, 0}, 40.f) == 0, "uma face so selecionada: nada");
    mp::PolyMesh odd = rawTris(gridMesh(2, 1, [](float, float) { return 0.f; }));
    odd.f.pop_back();
    Check(mp::trisToQuads(odd, {}, 40.f) == 1 && countSides(odd, 4) == 1 && countSides(odd, 3) == 1, "impar deixa um triangulo");
  }

  // 12) Undo volta igual.
  {
    mp::PolyRing ring;
    ring.reset(rawTris(gridMesh(4, 4, wavy)));
    const auto h0 = ring.cur().hash();
    mp::PolyMesh q = ring.cur();
    mp::trisToQuads(q, {}, 40.f);
    ring.push(q);
    Check(ring.undo() && ring.cur().hash() == h0 && ring.redo() && ring.cur().f.size() == 16, "undo/redo da conversao");
  }

  // 12b) Apply Transform: cada passo sabe a pose do objeto antes e depois, e um passo novo nao herda a do descartado.
  {
    mp::PolyRing ring;
    ring.reset(rawTris(gridMesh(2, 2, wavy)));
    ring.push(ring.cur());
    mp::PolyRing::PoseStep s{true}; s.before = {0, 90, 0, 2, 2, 2};
    ring.setCurPose(s);
    Check(ring.poseStep(-1).has && ring.poseStep(-1).before[1] == 90.f && !ring.poseStep(1).has, "undo de Apply Transform devolve a pose");
    ring.undo();
    Check(ring.poseStep(1).has && ring.poseStep(1).after[3] == 1.f && !ring.poseStep(-1).has, "redo de Apply Transform repete a pose");
    ring.push(ring.cur());
    Check(!ring.poseStep(-1).has, "passo novo nao herda a pose do descartado");
  }

  // 13) Salvar e reabrir: o OBJ guarda os quads e o fromMesh os recupera (inclusive os curvos).
  {
    mp::PolyMesh q = rawTris(gridMesh(4, 3, wavy));
    mp::trisToQuads(q, {}, 40.f);
    const tool::Mesh m = q.toMesh();
    const std::string obj = me::toObj(m, q.faceTris());
    const auto groups = me::objFaceTris(obj);
    Check(groups.size() == 12 && groups == q.faceTris(), "OBJ tem uma linha f por quad");
    tool::Mesh re;
    Check(me::fromObj(obj, re) && re.idx.size() == m.idx.size(), "OBJ com quads e lido (leque)");
    const mp::PolyMesh back = mp::fromMesh(re, nullptr, &groups);
    Check(back.f.size() == 12 && countSides(back, 4) == 12, "reabrir mantem os quads");
    Check(std::fabs(area(back.toMesh()) - area(m)) < 1e-3f, "reabrir mantem a superficie");
    Check(obj.find("\nvt ") != std::string::npos, "OBJ guarda UV");
    // arquivo antigo (so triangulos): sem grupos, vale a heuristica de sempre
    Check(me::objFaceTris(me::toObj(cube)).empty() && mp::fromMesh(cube).f.size() == 6, "OBJ antigo: comportamento igual");
    // grupos velhos (topologia mudou): ignorados, sem quebrar
    const std::vector<std::uint32_t> wrong = {2, 2};
    Check(mp::fromMesh(cube, nullptr, &wrong).f.size() == 6, "grupos que nao casam sao ignorados");
    const std::vector<std::uint32_t> apart = {2, 2, 2, 2, 2, 2};
    tool::Mesh shuffled = cube;
    std::swap_ranges(shuffled.idx.begin() + 3, shuffled.idx.begin() + 6, shuffled.idx.begin() + 6);
    Check(mp::fromMesh(shuffled, nullptr, &apart).f.size() == 6, "par sem aresta comum: cai na heuristica");
    // leitura do arquivo em cache, invalidada pelo conteudo
    const std::filesystem::path f = std::filesystem::temp_directory_path() / "te_polytris_test.obj";
    { std::ofstream(f, std::ios::binary) << obj; }
    Check(mp::objFileFaceTris(f) == groups, "grupos lidos do arquivo");
    { std::ofstream(f, std::ios::binary) << me::toObj(cube); }
    Check(mp::objFileFaceTris(f).empty(), "cache acompanha o arquivo");
    std::filesystem::remove(f);
  }

  // 14) Arestas visiveis do overlay (sem diagonal) e slots por triangulo.
  {
    mp::PolyMesh q = mp::fromMesh(cube);
    std::vector<int> map;
    const tool::Mesh m = q.toMesh(&map, true);
    Check(mp::visibleEdges(m.idx, map).size() == 12, "cubo mostra 12 arestas, sem diagonais");
    Check(mp::visibleEdges(m.idx, {}).size() == 18, "sem mapa de faces mostra os triangulos");
    mp::setFaceSlots(q, map, {0, 0, 1, 1});
    Check(q.f[0].slot == 0 && q.f[1].slot == 1 && q.triSlots().size() == 12 && q.triSlots()[2] == 1, "slots vao e voltam por face");
    mp::PolyMesh d = q;
    mp::dissolveEdges(d, {d.edges()[0]});
    bool kept = false;
    for (const auto& f : d.f) kept = kept || (f.loops.size() == 6 && f.slot == 0) || (f.loops.size() == 6 && f.slot == 1);
    Check(kept, "dissolve mantem o slot de uma das faces");
  }

  // 15) Malha grande: so relata o tempo.
  {
    mp::PolyMesh q = rawTris(gridMesh(320, 320, wavy));
    const auto t0 = std::chrono::steady_clock::now();
    const std::size_t n = mp::trisToQuads(q, {}, 40.f);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("trisToQuads: %zu triangulos em %.1f ms (%zu quads)\n", static_cast<std::size_t>(204800), ms, n);
    Check(n == 102400, "malha grande vira toda quads");
  }

  return editor::tests::finish(gFailures);
}
