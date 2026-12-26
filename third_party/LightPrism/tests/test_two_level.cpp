// BVH de dois niveis (BLAS por malha + TLAS por instancia): a travessia tem que bater com a BVH achatada dos mesmos triangulos
// ja em espaco de mundo (translacao, rotacao, escala nao uniforme, espelho), mover uma instancia nao reconstroi BLAS,
// e refazer uma malha reconstroi so a BLAS dela.
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

#include "LightPrism/Rt/TwoLevel.hpp"

using namespace LightPrism;
using namespace LightPrism::Rt;

static int g_failures = 0;
#define CHECK(cond)                                                                                   \
    do {                                                                                              \
        if (!(cond)) { std::printf("FALHOU %s:%d  %s\n", __FILE__, __LINE__, #cond); ++g_failures; } \
    } while (0)

static std::vector<Triangle> MakeCube(int n) {   // cubo [-1,1]^3, 12*n*n triangulos, enrolamento para fora
    std::vector<Triangle> out;
    for (int face = 0; face < 6; ++face) {
        const int axis = face / 2;
        const float s = (face % 2) ? 1.0f : -1.0f;
        const int a1 = (axis + 1) % 3, a2 = (axis + 2) % 3;
        auto P = [&](int i, int j) {
            float c[3];
            c[axis] = s; c[a1] = -1.0f + 2.0f * float(i) / float(n); c[a2] = -1.0f + 2.0f * float(j) / float(n);
            return Vec3{c[0], c[1], c[2]};
        };
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                out.push_back({P(i, j), P(i + 1, j), P(i + 1, j + 1)});
                out.push_back({P(i, j), P(i + 1, j + 1), P(i, j + 1)});
            }
    }
    return out;
}

static std::vector<Triangle> MakeTetra() {
    const Vec3 a{0, 0, 0}, b{1, 0, 0}, c{0, 1, 0}, d{0, 0, 1};
    return {{a, c, b}, {a, b, d}, {a, d, c}, {b, c, d}};
}

// o2w de 12 floats a partir de escala, rotacao em Y (radianos) e translacao: M = T * R * S.
static void MakeM(float sx, float sy, float sz, float ry, Vec3 t, float m[12]) {
    const float c = std::cos(ry), s = std::sin(ry);
    const float R[9] = {c, 0, s, 0, 1, 0, -s, 0, c};
    const float S[3] = {sx, sy, sz};
    for (int r = 0; r < 3; ++r) {
        for (int k = 0; k < 3; ++k) m[r * 4 + k] = R[r * 3 + k] * S[k];
    }
    m[3] = t.x; m[7] = t.y; m[11] = t.z;
}

static Vec3 XfPoint(const float m[12], const Vec3& p) {
    return {m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7], m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]};
}

struct Scene {
    BlasArena arena;
    Tlas tlas;
    std::vector<uint32_t> blasOf;         // por instancia (ordem de criacao)
    std::vector<std::vector<float>> o2w;  // por instancia
    std::vector<TlInst> gpu;              // ordem das folhas
    std::vector<Triangle> worldTris;      // referencia achatada
    std::vector<uint32_t> triInst;        // triangulo de referencia -> instancia

    TlInst Make(size_t i, uint32_t flags = 0) {
        TlInst t{};
        bool mirrored = false;
        const bool ok = TlInvertAffine(o2w[i].data(), t.w2o, mirrored);
        CHECK(ok);
        t.flags = flags | (mirrored ? kTlMirror : 0u);
        const BlasArena::Entry& e = arena.Get(blasOf[i]);
        t.blasNode = e.nodeOff; t.triOffset = e.triOff;
        return t;
    }
    std::vector<TlInst> inst;  // criacao
    void Pack() {
        gpu.resize(inst.size());
        const auto& order = tlas.Order();
        for (size_t p = 0; p < order.size(); ++p) gpu[p] = inst[order[p]];
    }
    void BuildTlas() {
        std::vector<Aabb> boxes(inst.size());
        for (size_t i = 0; i < inst.size(); ++i) boxes[i] = TlWorldBox(o2w[i].data(), arena.Get(blasOf[i]).bounds);
        tlas.Build(boxes);
        Pack();
    }
    TlView View() const {
        TlView v;
        v.blasNodes = arena.Nodes().data(); v.blasVerts4 = arena.Verts4().data();
        v.tlasNodes = tlas.Nodes().data(); v.tlasNodeCount = tlas.Nodes().size(); v.inst = gpu.data();
        return v;
    }
    // Referencia: todos os triangulos transformados para o mundo, numa BVH unica.
    void BuildFlat(const std::vector<std::vector<Triangle>>& meshes, const std::vector<uint32_t>& meshOf) {
        worldTris.clear(); triInst.clear();
        for (size_t i = 0; i < inst.size(); ++i)
            for (const Triangle& t : meshes[meshOf[i]]) {
                worldTris.push_back({XfPoint(o2w[i].data(), t.v0), XfPoint(o2w[i].data(), t.v1), XfPoint(o2w[i].data(), t.v2)});
                triInst.push_back(static_cast<uint32_t>(i));
            }
    }
};

// Compara 4000 raios: acerto, t, instancia, triangulo (em mundo), "por tras" e oclusao.
static void Compare(const Scene& sc, const char* name) {
    Bvh flat;
    flat.Build(sc.worldTris);
    const TlView v = sc.View();
    std::mt19937 rng(99);
    std::uniform_real_distribution<float> U(-1.0f, 1.0f);
    uint32_t bad = 0, badOcc = 0, badBack = 0, hits = 0;
    for (uint32_t k = 0; k < 4000; ++k) {
        Ray r;
        r.origin = Vec3{U(rng) * 12.0f, U(rng) * 6.0f, U(rng) * 12.0f};
        r.dir = Vec3{U(rng) * 8.0f, U(rng) * 2.0f, U(rng) * 8.0f} - r.origin;
        r.tMin = 1e-3f;
        if (k % 4 == 0) r.tMax = 2.0f + 6.0f * std::fabs(U(rng));
        Hit a; TlHit b;
        const bool ha = flat.Intersect(r, a), hb = IntersectTwoLevel(v, r, b);
        if (ha != hb) { ++bad; continue; }
        if (OccludedTwoLevel(v, r) != flat.Occluded(r)) ++badOcc;
        if (!ha) continue;
        ++hits;
        // Mesma distancia (empate entre triangulos coplanares pode trocar o id, por isso a conferencia e geometrica).
        if (std::fabs(a.t - b.t) > 1e-3f * (1.0f + a.t)) { ++bad; continue; }
        // O ponto de acerto tem que estar no plano do triangulo achatado que a BVH de referencia acertou.
        const Vec3 hp = r.origin + r.dir * b.t;
        const Triangle& ft = sc.worldTris[a.tri];
        const Vec3 n = Cross(ft.v1 - ft.v0, ft.v2 - ft.v0);
        const float dist = std::fabs(Dot(hp - ft.v0, Normalize(n)));
        if (dist > 1e-2f) ++bad;
        const bool backRef = Dot(r.dir, n) > 0.0f;
        if (TlBackFacing(v, b, r.dir) != backRef) ++badBack;
    }
    std::printf("[%s] hits=%u  falhas=%u occ=%u back=%u\n", name, hits, bad, badOcc, badBack);
    CHECK(hits > 100);
    CHECK(bad == 0);
    CHECK(badOcc == 0);
    CHECK(badBack == 0);
}

static void TestParity() {
    const std::vector<std::vector<Triangle>> meshes = {MakeCube(2), MakeTetra()};
    Scene sc;
    const uint32_t blasA = sc.arena.Add(meshes[0]), blasB = sc.arena.Add(meshes[1]);
    CHECK(blasA != BlasArena::kNone && blasB != BlasArena::kNone && sc.arena.Builds() == 2);
    std::vector<uint32_t> meshOf;
    auto add = [&](uint32_t mesh, float sx, float sy, float sz, float ry, Vec3 t) {
        std::vector<float> m(12);
        MakeM(sx, sy, sz, ry, t, m.data());
        sc.o2w.push_back(m);
        sc.blasOf.push_back(mesh == 0 ? blasA : blasB);
        meshOf.push_back(mesh);
    };
    add(0, 1, 1, 1, 0.0f, {0, 0, 0});            // translacao (identidade + origem)
    add(0, 1, 1, 1, 0.6f, {5, 1, 0});            // rotacao
    add(0, 2.0f, 0.5f, 1.2f, 0.3f, {-5, 0, 4});  // escala nao uniforme
    add(0, -1, 1, 1, 0.0f, {0, 0, -6});          // espelhado (det < 0)
    add(1, 2, 2, -2, 1.0f, {6, 0, 6});           // tetraedro espelhado em Z e rotacionado
    add(1, 1, 3, 1, 0.0f, {-6, -1, -5});         // tetraedro esticado
    for (size_t i = 0; i < sc.o2w.size(); ++i) sc.inst.push_back(sc.Make(i));
    sc.BuildTlas();
    CHECK(sc.inst[3].flags & kTlMirror);
    CHECK(sc.inst[4].flags & kTlMirror);
    CHECK(!(sc.inst[1].flags & kTlMirror));
    sc.BuildFlat(meshes, meshOf);
    Compare(sc, "paridade TLAS+BLAS x BVH achatada");

    // Mover uma instancia: so o registro e o TLAS mudam; nenhuma BLAS e construida.
    const uint64_t builds = sc.arena.Builds(), gen = sc.arena.Gen();
    MakeM(1, 1, 1, 0.9f, {-2, 3, 2}, sc.o2w[1].data());
    sc.inst[1] = sc.Make(1);
    const Aabb nb = TlWorldBox(sc.o2w[1].data(), sc.arena.Get(sc.blasOf[1]).bounds);
    sc.tlas.SetBox(1, nb);
    (void)sc.tlas.Refit();
    sc.Pack();
    CHECK(sc.arena.Builds() == builds && sc.arena.Gen() == gen);
    sc.BuildFlat(meshes, meshOf);
    Compare(sc, "depois de mover uma instancia (Refit do TLAS)");
}

static void TestRevisionAndCompaction() {
    const std::vector<std::vector<Triangle>> meshes = {MakeCube(1), MakeCube(3), MakeTetra()};
    Scene sc;
    uint32_t id[3];
    for (int m = 0; m < 3; ++m) id[m] = sc.arena.Add(meshes[m]);
    const BlasArena::Entry e1 = sc.arena.Get(id[1]), e2 = sc.arena.Get(id[2]);
    // Malha 0 "editada": remove e refaz. As outras BLAS continuam onde estavam (nada e recopiado) e so 1 build novo acontece.
    const uint64_t b0 = sc.arena.Builds();
    sc.arena.Remove(id[0]);
    const uint32_t nid = sc.arena.Add(MakeCube(2));
    CHECK(sc.arena.Builds() == b0 + 1);
    CHECK(sc.arena.Get(id[1]).nodeOff == e1.nodeOff && sc.arena.Get(id[1]).triOff == e1.triOff);
    CHECK(sc.arena.Get(id[2]).nodeOff == e2.nodeOff && sc.arena.Get(id[2]).triOff == e2.triOff);
    CHECK(nid != BlasArena::kNone && sc.arena.Get(nid).triOff >= e2.triOff + e2.triCount);   // anexada no fim: so o trecho novo sobe
    CHECK(sc.arena.DirtyTriFrom() == 0u);   // arena nova: tudo sujo ate o primeiro ClearDirty
    sc.arena.ClearDirty();
    const uint32_t nid2 = sc.arena.Add(MakeTetra());
    CHECK(sc.arena.DirtyTriFrom() == sc.arena.Get(nid2).triOff && sc.arena.DirtyNodeFrom() == sc.arena.Get(nid2).nodeOff);
    // Compactar: as BLAS vivas continuam acertaveis (ids estaveis, deslocamentos novos).
    sc.arena.Remove(id[1]);
    sc.arena.Compact();
    CHECK(sc.arena.DirtyTriFrom() == 0u && sc.arena.Valid(id[2]) && !sc.arena.Valid(id[1]));
    std::vector<uint32_t> meshOf;
    auto place = [&](uint32_t blas, uint32_t meshIdx, float sx, float sy, float sz, float ry, Vec3 t) {
        std::vector<float> m(12);
        MakeM(sx, sy, sz, ry, t, m.data());
        sc.o2w.push_back(std::move(m));
        sc.blasOf.push_back(blas);
        meshOf.push_back(meshIdx);
    };
    place(id[2], 0, 1.5f, 1.5f, 1.5f, 0.0f, {0, 0, 0});
    place(nid,   1, 1.0f, 1.0f, 1.0f, 0.3f, {4, 0, 2});
    place(nid,   1, 1.2f, 1.0f, 1.2f, 0.7f, {-4, 0, -2});
    place(nid2,  0, 2.0f, 1.5f, 2.0f, 0.5f, {3, 0, -4});
    place(nid2,  0, 1.5f, 2.0f, 1.5f, 1.1f, {-3, 0, 4});
    place(nid,   1, 1.0f, 1.5f, 1.0f, 0.0f, {0, 1, 5});
    for (size_t i = 0; i < sc.o2w.size(); ++i) sc.inst.push_back(sc.Make(i));
    sc.BuildTlas();
    sc.BuildFlat({MakeTetra(), MakeCube(2)}, meshOf);
    Compare(sc, "depois de compactar a arena");
}

static void TestInvert() {
    float m[12], w[12];
    MakeM(2.0f, 0.5f, 3.0f, 0.7f, {1, 2, 3}, m);
    bool mirrored = true;
    CHECK(TlInvertAffine(m, w, mirrored) && !mirrored);
    const Vec3 p{0.3f, -1.2f, 2.5f};
    const Vec3 q = XfPoint(w, XfPoint(m, p));
    CHECK(std::fabs(q.x - p.x) < 1e-4f && std::fabs(q.y - p.y) < 1e-4f && std::fabs(q.z - p.z) < 1e-4f);
    MakeM(-2.0f, 1.0f, 1.0f, 0.0f, {0, 0, 0}, m);
    CHECK(TlInvertAffine(m, w, mirrored) && mirrored);
    MakeM(0.0f, 1.0f, 1.0f, 0.0f, {0, 0, 0}, m);
    CHECK(!TlInvertAffine(m, w, mirrored));   // singular: instancia fora
}

// Cadeia degenerada > 128 niveis na BLAS e na TLAS nao pode estourar a pilha fixa de travessia.
static void TestDeepDegenerateStackGuard() {
    constexpr uint32_t kDepth = 140;
    auto makeChain = [](uint32_t depth) {
        std::vector<BvhNode> nodes(depth * 2 + 2);
        for (uint32_t i = 0; i <= depth; ++i) {
            BvhNode& n = nodes[i * 2];
            n.bmin[0] = n.bmin[1] = n.bmin[2] = -1.0f;
            n.bmax[0] = n.bmax[1] = n.bmax[2] = 1.0f;
            if (i < depth) { n.leftOrFirst = (i + 1) * 2; n.count = 0; }
            else { n.leftOrFirst = 0; n.count = 1; }
            BvhNode& sibling = nodes[i * 2 + 1];
            sibling = n;
            sibling.leftOrFirst = 0;
            sibling.count = 1;
        }
        return nodes;
    };
    const std::vector<BvhNode> blas = makeChain(kDepth), tlas = makeChain(kDepth);
    // Triangulo fora do raio para forcar visita completa da cadeia sem early-out.
    const float verts4[12] = {10.f, 0.f, 0.f, 0.f, 11.f, 0.f, 0.f, 0.f, 10.f, 1.f, 0.f, 0.f};
    TlInst inst{};
    inst.w2o[0] = inst.w2o[5] = inst.w2o[10] = 1.0f;
    TlView v;
    v.blasNodes = blas.data();
    v.blasVerts4 = verts4;
    v.tlasNodes = tlas.data();
    v.tlasNodeCount = tlas.size();
    v.inst = &inst;
    const Ray r{{0.0f, 0.0f, -5.0f}, {0.0f, 0.0f, 1.0f}, 1e-4f, 100.0f};
    TlHit hit{};
    CHECK(!IntersectTwoLevel(v, r, hit));
    CHECK(!OccludedTwoLevel(v, r));
}

int main() {
    TestInvert();
    TestParity();
    TestRevisionAndCompaction();
    TestDeepDegenerateStackGuard();
    if (g_failures) { std::printf("%d falha(s)\n", g_failures); return 1; }
    std::printf("OK\n");
    return 0;
}
