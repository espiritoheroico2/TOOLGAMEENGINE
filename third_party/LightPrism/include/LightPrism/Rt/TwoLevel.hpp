#pragma once
// BVH de dois niveis (so header): BLAS por malha no espaco do objeto + TLAS sobre as instancias.
// Mover uma instancia mexe so no registro dela e no TLAS (pequeno); a BLAS (triangulos) nao e tocada.
// A travessia abaixo e a mesma logica de assets/shaders/hlsl/rt_lightprism.hlsl (serve de referencia e de teste na CPU).
//
// Convencao: o raio entra no espaco do objeto com a matriz mundo->objeto SEM normalizar a direcao, entao o t do objeto e o
// do mundo (nada a converter na volta). Instancia espelhada (determinante < 0) inverte o teste de face.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "LightPrism/Rt/Bvh.hpp"

namespace LightPrism::Rt {

enum TlFlags : uint32_t { kTlDouble = 1u, kTlMirror = 2u, kTlPerTri = 4u };   // kTlPerTri: caminho plano (material por triangulo)

// Registro de instancia: o mesmo layout do StructuredBuffer `BvhInst` do shader (96 bytes).
struct alignas(16) TlInst {
    float w2o[12];                 // mundo -> objeto, 3 linhas (3x3 | translacao)
    float albedoRough[4];          // rgb = albedo, w = rugosidade
    float emissiveMetal[4];        // rgb = emissao, w = metal
    uint32_t blasNode;             // primeiro no da BLAS no buffer de nos concatenado
    uint32_t triOffset;            // primeiro triangulo da BLAS no buffer de triangulos concatenado
    uint32_t flags;                // TlFlags
    uint32_t pad;
};
static_assert(sizeof(TlInst) == 96, "TlInst deve ter 96 bytes (StructuredBuffer BvhInst)");

// m = objeto -> mundo (3 linhas: 3x3 | translacao). Preenche mundo -> objeto; false se singular (escala 0 ou NaN).
inline bool TlInvertAffine(const float m[12], float out[12], bool& mirrored) {
    const float a = m[0], b = m[1], c = m[2], d = m[4], e = m[5], f = m[6], g = m[8], h = m[9], i = m[10];
    const float c00 = e * i - f * h, c01 = -(d * i - f * g), c02 = d * h - e * g;
    const float det = a * c00 + b * c01 + c * c02;
    if (!(std::fabs(det) > 1e-20f)) return false;
    const float r = 1.0f / det;
    out[0] = c00 * r;              out[1] = -(b * i - c * h) * r; out[2] = (b * f - c * e) * r;
    out[4] = c01 * r;              out[5] = (a * i - c * g) * r;  out[6] = -(a * f - c * d) * r;
    out[8] = c02 * r;              out[9] = -(a * h - b * g) * r; out[10] = (a * e - b * d) * r;
    for (int k = 0; k < 3; ++k) out[k * 4 + 3] = -(out[k * 4 + 0] * m[3] + out[k * 4 + 1] * m[7] + out[k * 4 + 2] * m[11]);
    mirrored = det < 0.0f;
    return true;
}

// Caixa de mundo de uma caixa de objeto transformada por m (objeto -> mundo).
inline Aabb TlWorldBox(const float m[12], const Aabb& ob) {
    const float lo[3] = {ob.lo.x, ob.lo.y, ob.lo.z}, hi[3] = {ob.hi.x, ob.hi.y, ob.hi.z};
    float wl[3], wh[3];
    for (int i = 0; i < 3; ++i) {
        wl[i] = wh[i] = m[i * 4 + 3];
        for (int j = 0; j < 3; ++j) {
            const float x = m[i * 4 + j] * lo[j], y = m[i * 4 + j] * hi[j];
            wl[i] += x < y ? x : y;
            wh[i] += x < y ? y : x;
        }
    }
    Aabb r;
    r.lo = {wl[0], wl[1], wl[2]};
    r.hi = {wh[0], wh[1], wh[2]};
    return r;
}

// Todas as BLAS num par de vetores (nos locais a cada BLAS + triangulos em xyz0, 12 floats por triangulo), prontos para a GPU.
// So cresce no fim: uma BLAS nova sobe so o trecho novo. Remover marca como morta; passa de metade morta, compacta (sobe tudo).
class BlasArena {
public:
    static constexpr uint32_t kNone = 0xFFFFFFFFu;
    struct Entry {
        uint32_t nodeOff = 0, nodeCount = 0, triOff = 0, triCount = 0;
        Aabb bounds;   // caixa da raiz, no espaco do objeto
        bool live = false;
    };

    // BLAS pronta, ainda fora da arena. Prepare nao toca em estado: pode rodar em varias threads (uma malha por chamada).
    struct Built {
        FlatBvh flat;
        Aabb bounds;
    };
    static Built Prepare(const std::vector<Triangle>& tris, BvhBuild mode = BvhBuild::BinnedSah) {
        Built b;
        if (tris.empty()) return b;
        Bvh bvh;
        bvh.Build(tris, mode);
        b.flat = ExportFlat(bvh);
        b.bounds = bvh.Bounds();
        return b;
    }
    // Anexa uma BLAS preparada. Devolve o id estavel, ou kNone se estava vazia.
    uint32_t Commit(const Built& b) {
        if (b.flat.Empty()) return kNone;
        const size_t nTris = b.flat.verts.size() / 9;
        Entry e;
        e.nodeOff = static_cast<uint32_t>(m_nodes.size());
        e.nodeCount = static_cast<uint32_t>(b.flat.nodes.size());
        e.triOff = static_cast<uint32_t>(m_verts4.size() / 12);
        e.triCount = static_cast<uint32_t>(nTris);
        e.bounds = b.bounds;
        e.live = true;
        m_dirtyNode = std::min(m_dirtyNode, e.nodeOff);
        m_dirtyTri = std::min(m_dirtyTri, e.triOff);
        m_nodes.insert(m_nodes.end(), b.flat.nodes.begin(), b.flat.nodes.end());
        m_verts4.reserve(m_verts4.size() + nTris * 12);
        for (size_t k = 0; k < nTris; ++k)
            for (int v = 0; v < 3; ++v) {
                m_verts4.push_back(b.flat.verts[k * 9 + v * 3 + 0]);
                m_verts4.push_back(b.flat.verts[k * 9 + v * 3 + 1]);
                m_verts4.push_back(b.flat.verts[k * 9 + v * 3 + 2]);
                m_verts4.push_back(0.0f);
            }
        m_entries.push_back(e);
        ++m_gen;
        ++m_builds;
        return static_cast<uint32_t>(m_entries.size() - 1);
    }
    uint32_t Add(const std::vector<Triangle>& tris, BvhBuild mode = BvhBuild::BinnedSah) { return Commit(Prepare(tris, mode)); }

    void Remove(uint32_t id) {
        if (id >= m_entries.size() || !m_entries[id].live) return;
        m_entries[id].live = false;
        m_deadNodes += m_entries[id].nodeCount;
        m_deadTris += m_entries[id].triCount;
        if (m_deadNodes > 4096 && m_deadNodes * 2 > m_nodes.size()) Compact();
    }

    // Copia so as vivas, na ordem dos ids; ids continuam validos, os deslocamentos mudam (quem empacota instancias le de novo).
    void Compact() {
        std::vector<BvhNode> nn;
        std::vector<float> nv;
        nn.reserve(m_nodes.size() - m_deadNodes);
        nv.reserve(m_verts4.size() - static_cast<size_t>(m_deadTris) * 12);
        for (Entry& e : m_entries) {
            if (!e.live) { e.nodeCount = e.triCount = 0; continue; }
            const uint32_t nodeOff = static_cast<uint32_t>(nn.size()), triOff = static_cast<uint32_t>(nv.size() / 12);
            nn.insert(nn.end(), m_nodes.begin() + e.nodeOff, m_nodes.begin() + e.nodeOff + e.nodeCount);
            nv.insert(nv.end(), m_verts4.begin() + static_cast<size_t>(e.triOff) * 12, m_verts4.begin() + static_cast<size_t>(e.triOff + e.triCount) * 12);
            e.nodeOff = nodeOff; e.triOff = triOff;
        }
        m_nodes.swap(nn);
        m_verts4.swap(nv);
        m_deadNodes = m_deadTris = 0;
        m_dirtyNode = m_dirtyTri = 0;
        ++m_gen;
    }

    void Clear() { *this = BlasArena{}; ++m_gen; }

    const Entry& Get(uint32_t id) const { return m_entries[id]; }
    bool Valid(uint32_t id) const { return id < m_entries.size() && m_entries[id].live; }
    const std::vector<BvhNode>& Nodes() const { return m_nodes; }
    const std::vector<float>& Verts4() const { return m_verts4; }
    size_t TriCount() const { return m_verts4.size() / 12; }   // vivos + mortos (o que ocupa memoria)
    uint64_t Gen() const { return m_gen; }                      // sobe a cada Add/Compact: a GPU so reenvia quando muda
    uint64_t Builds() const { return m_builds; }
    // Primeiro no / triangulo alterado desde ClearDirty (a GPU envia dai ate o fim); >= tamanho = nada novo.
    uint32_t DirtyNodeFrom() const { return m_dirtyNode; }
    uint32_t DirtyTriFrom() const { return m_dirtyTri; }
    void ClearDirty() { m_dirtyNode = m_dirtyTri = 0xFFFFFFFFu; }

private:
    std::vector<BvhNode> m_nodes;
    std::vector<float> m_verts4;
    std::vector<Entry> m_entries;
    uint32_t m_deadNodes = 0, m_deadTris = 0;
    uint32_t m_dirtyNode = 0, m_dirtyTri = 0;   // arena nova: tudo sujo
    uint64_t m_gen = 1, m_builds = 0;
};

// TLAS sobre caixas de mundo. Reusa Bvh: cada instancia vira um "triangulo" degenerado cuja caixa e a da instancia
// (v0 = minimo, v1 = maximo, v2 = centro), entao Build/Refit/LBVH servem sem codigo novo.
class Tlas {
public:
    void Build(const std::vector<Aabb>& boxes, BvhBuild mode = BvhBuild::BinnedSah) {
        m_tris.resize(boxes.size());
        for (size_t i = 0; i < boxes.size(); ++i) SetBox(i, boxes[i]);
        m_order.clear(); m_pos.clear();
        m_bvh = Bvh{};
        if (m_tris.empty()) return;
        m_bvh.Build(m_tris, mode, 2u);
        m_order = m_bvh.LeafOrderIndices();
        m_pos.assign(m_order.size(), 0);
        for (uint32_t k = 0; k < m_order.size(); ++k) m_pos[m_order[k]] = k;
        m_baseSah = m_bvh.SahCost();
    }
    // Reconstroi sobre as caixas atuais (depois de um Refit que degradou a arvore). A ordem das folhas muda.
    void Rebuild(BvhBuild mode = BvhBuild::BinnedSah) {
        std::vector<Aabb> boxes(m_tris.size());
        for (size_t i = 0; i < m_tris.size(); ++i) { boxes[i].lo = m_tris[i].v0; boxes[i].hi = m_tris[i].v1; }
        Build(boxes, mode);
    }
    void SetBox(size_t i, const Aabb& b) { m_tris[i] = {b.lo, b.hi, (b.lo + b.hi) * 0.5f}; }
    // Mesma topologia, caixas novas (depois de SetBox). true = a arvore degradou e o chamador deve reconstruir.
    bool Refit() {
        if (m_bvh.Empty()) return false;
        m_bvh.Refit(m_tris);
        return m_bvh.SahCost() > 1.35f * m_baseSah;
    }
    bool Empty() const { return m_bvh.Empty(); }
    size_t Size() const { return m_tris.size(); }
    const std::vector<BvhNode>& Nodes() const { return m_bvh.Nodes(); }
    // Posicao de folha -> instancia, e o inverso: o buffer de instancias da GPU fica na ordem das folhas.
    const std::vector<uint32_t>& Order() const { return m_order; }
    const std::vector<uint32_t>& PosOf() const { return m_pos; }

private:
    Bvh m_bvh;
    std::vector<Triangle> m_tris;
    std::vector<uint32_t> m_order, m_pos;
    float m_baseSah = 0.0f;
};

// ---------------------------------------------------------------- travessia de referencia (CPU, espelha o shader)
struct TlView {
    const BvhNode* blasNodes = nullptr;
    const float* blasVerts4 = nullptr;     // 12 floats por triangulo
    const BvhNode* tlasNodes = nullptr;
    size_t tlasNodeCount = 0;
    const TlInst* inst = nullptr;          // na ordem das folhas do TLAS
};
struct TlHit {
    float t = 0.0f;
    uint32_t inst = 0;   // indice em TlView::inst
    uint32_t tri = 0;    // triangulo global no buffer concatenado (triOffset + posicao de folha na BLAS)
};

namespace tl_detail {
inline float SlabNear(const BvhNode& n, const Vec3& o, const Vec3& inv, float tMin, float tMax) {
    const float lo[3] = {n.bmin[0], n.bmin[1], n.bmin[2]}, hi[3] = {n.bmax[0], n.bmax[1], n.bmax[2]};
    const float org[3] = {o.x, o.y, o.z}, iv[3] = {inv.x, inv.y, inv.z};
    float t0 = tMin, t1 = tMax;
    for (int a = 0; a < 3; ++a) {
        float ta = (lo[a] - org[a]) * iv[a], tb = (hi[a] - org[a]) * iv[a];
        if (ta > tb) std::swap(ta, tb);
        tb *= 1.0000004f;
        t0 = ta > t0 ? ta : t0;
        t1 = tb < t1 ? tb : t1;
    }
    return t0 <= t1 ? t0 : 1e38f;
}
inline Vec3 InvDir(const Vec3& d) {
    const auto f = [](float v) { return std::fabs(v) > 1e-8f ? 1.0f / v : 1e30f; };
    return {f(d.x), f(d.y), f(d.z)};
}
inline Vec3 XPoint(const TlInst& I, const Vec3& p) {
    return {I.w2o[0] * p.x + I.w2o[1] * p.y + I.w2o[2] * p.z + I.w2o[3], I.w2o[4] * p.x + I.w2o[5] * p.y + I.w2o[6] * p.z + I.w2o[7],
            I.w2o[8] * p.x + I.w2o[9] * p.y + I.w2o[10] * p.z + I.w2o[11]};
}
inline Vec3 XDir(const TlInst& I, const Vec3& d) {
    return {I.w2o[0] * d.x + I.w2o[1] * d.y + I.w2o[2] * d.z, I.w2o[4] * d.x + I.w2o[5] * d.y + I.w2o[6] * d.z, I.w2o[8] * d.x + I.w2o[9] * d.y + I.w2o[10] * d.z};
}
inline Vec3 V4(const float* p) { return {p[0], p[1], p[2]}; }
// Moller-Trumbore com as mesmas tolerancias do shader (BvhTri).
inline bool TriHit(const float* v, const Vec3& o, const Vec3& d, float tMin, float tMax, float& tOut) {
    const Vec3 v0 = V4(v), e1 = V4(v + 4) - v0, e2 = V4(v + 8) - v0;
    const Vec3 p = Cross(d, e2);
    const float det = Dot(e1, p);
    if (std::fabs(det) < 1e-12f) return false;
    const float inv = 1.0f / det;
    const Vec3 s = o - v0;
    const float u = Dot(s, p) * inv;
    if (u < -1e-5f || u > 1.0f + 1e-5f) return false;
    const Vec3 q = Cross(s, e1);
    const float w = Dot(d, q) * inv;
    if (w < -1e-5f || u + w > 1.0f + 1e-5f) return false;
    const float t = Dot(e2, q) * inv;
    if (t < tMin || t > tMax) return false;
    tOut = t;
    return true;
}

// anyHit = true: para no primeiro acerto (sombra/AO). Senao leva tMax ate o mais proximo.
inline bool TraceBlas(const TlView& v, uint32_t ii, const Ray& r, float& tMax, bool anyHit, TlHit& hit) {
    const TlInst& I = v.inst[ii];
    const Vec3 o = XPoint(I, r.origin), d = XDir(I, r.dir), inv = InvDir(d);
    const BvhNode* nodes = v.blasNodes + I.blasNode;
    if (SlabNear(nodes[0], o, inv, r.tMin, tMax) > tMax) return false;
    uint32_t stack[128]; float stackT[128]; uint32_t sp = 0, cur = 0;
    bool found = false;
    for (;;) {
        const BvhNode& n = nodes[cur];
        if (n.count > 0) {
            for (uint32_t i = 0; i < n.count; ++i) {
                const uint32_t tri = I.triOffset + n.leftOrFirst + i;
                float t;
                if (TriHit(v.blasVerts4 + static_cast<size_t>(tri) * 12, o, d, r.tMin, tMax, t)) {
                    tMax = t; found = true; hit = {t, ii, tri};
                    if (anyHit) return true;
                }
            }
        } else {
            const uint32_t c0 = n.leftOrFirst, c1 = c0 + 1;
            const float ta = SlabNear(nodes[c0], o, inv, r.tMin, tMax), tb = SlabNear(nodes[c1], o, inv, r.tMin, tMax);
            const bool ha = ta <= tMax, hb = tb <= tMax;
            if (ha && hb) {
                const bool aFirst = ta <= tb;
                // Guarda defensiva para arvore degenerada externa (pilha fixa de 128).
                if (sp < 128) { stack[sp] = aFirst ? c1 : c0; stackT[sp] = aFirst ? tb : ta; ++sp; }
                cur = aFirst ? c0 : c1;
                continue;
            }
            if (ha || hb) { cur = ha ? c0 : c1; continue; }
        }
        for (;;) {
            if (sp == 0) return found;
            --sp;
            if (stackT[sp] <= tMax) { cur = stack[sp]; break; }
        }
    }
}

inline bool TraceTlas(const TlView& v, const Ray& r, bool anyHit, TlHit& hit) {
    if (v.tlasNodeCount == 0) return false;
    float tMax = r.tMax;
    const Vec3 inv = InvDir(r.dir);
    if (SlabNear(v.tlasNodes[0], r.origin, inv, r.tMin, tMax) > tMax) return false;
    uint32_t stack[128]; float stackT[128]; uint32_t sp = 0, cur = 0;
    bool found = false;
    for (;;) {
        const BvhNode& n = v.tlasNodes[cur];
        if (n.count > 0) {
            for (uint32_t i = 0; i < n.count; ++i)
                if (TraceBlas(v, n.leftOrFirst + i, r, tMax, anyHit, hit)) { found = true; if (anyHit) return true; }
        } else {
            const uint32_t c0 = n.leftOrFirst, c1 = c0 + 1;
            const float ta = SlabNear(v.tlasNodes[c0], r.origin, inv, r.tMin, tMax), tb = SlabNear(v.tlasNodes[c1], r.origin, inv, r.tMin, tMax);
            const bool ha = ta <= tMax, hb = tb <= tMax;
            if (ha && hb) {
                const bool aFirst = ta <= tb;
                // Guarda defensiva para arvore degenerada externa (pilha fixa de 128).
                if (sp < 128) { stack[sp] = aFirst ? c1 : c0; stackT[sp] = aFirst ? tb : ta; ++sp; }
                cur = aFirst ? c0 : c1;
                continue;
            }
            if (ha || hb) { cur = ha ? c0 : c1; continue; }
        }
        for (;;) {
            if (sp == 0) return found;
            --sp;
            if (stackT[sp] <= tMax) { cur = stack[sp]; break; }
        }
    }
}
} // namespace tl_detail

inline bool IntersectTwoLevel(const TlView& v, const Ray& r, TlHit& hit) { return tl_detail::TraceTlas(v, r, false, hit); }
inline bool OccludedTwoLevel(const TlView& v, const Ray& r) { TlHit h; return tl_detail::TraceTlas(v, r, true, h); }

// Acerto por tras de malha de face unica (o GI o trata como oclusor preto): normal do objeto x direcao do raio no objeto,
// com o sinal trocado em instancia espelhada. Dupla face e caminho plano nunca contam como "por tras" aqui.
inline bool TlBackFacing(const TlView& v, const TlHit& h, const Vec3& dir) {
    const TlInst& I = v.inst[h.inst];
    if (I.flags & (kTlDouble | kTlPerTri)) return false;
    const float* p = v.blasVerts4 + static_cast<size_t>(h.tri) * 12;
    const Vec3 n = Cross(tl_detail::V4(p + 4) - tl_detail::V4(p), tl_detail::V4(p + 8) - tl_detail::V4(p));
    float f = Dot(tl_detail::XDir(I, dir), n);
    if (I.flags & kTlMirror) f = -f;
    return f > 0.0f;
}

} // namespace LightPrism::Rt
