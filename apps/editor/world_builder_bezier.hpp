#pragma once
// World Builder (wb.*): cubica de Bezier, LUT de comprimento de arco, fita de asfalto e
// intersecao costurada (plano 80, T2; secoes 4.3-4.5). So std, sem estado global, nunca lanca.
// Retorno std::string: vazio = ok, senao codigo curto ("chord", "short", ...) para Plan.error.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "world_builder_types.hpp"

namespace editor::wb {

struct P2 { double x = 0, z = 0; };

// Plano XZ em double: a LUT e o raio minimo ficam estaveis entre compiladores (R01).
struct Cubic { double p[4][2] = {}; };

inline bool finiteCubic(const Cubic& c) {
    for (const auto& q : c.p) if (!std::isfinite(q[0]) || !std::isfinite(q[1])) return false;
    return true;
}

inline P2 eval(const Cubic& c, double t) {
    double u = 1.0 - t, a = u * u * u, b = 3 * u * u * t, d = 3 * u * t * t, e = t * t * t;
    return { a * c.p[0][0] + b * c.p[1][0] + d * c.p[2][0] + e * c.p[3][0],
             a * c.p[0][1] + b * c.p[1][1] + d * c.p[2][1] + e * c.p[3][1] };
}

inline P2 d1(const Cubic& c, double t) {
    double u = 1.0 - t, a = 3 * u * u, b = 6 * u * t, d = 3 * t * t;
    return { a * (c.p[1][0] - c.p[0][0]) + b * (c.p[2][0] - c.p[1][0]) + d * (c.p[3][0] - c.p[2][0]),
             a * (c.p[1][1] - c.p[0][1]) + b * (c.p[2][1] - c.p[1][1]) + d * (c.p[3][1] - c.p[2][1]) };
}

inline P2 d2(const Cubic& c, double t) {
    double u = 1.0 - t;
    return { 6 * (u * (c.p[2][0] - 2 * c.p[1][0] + c.p[0][0]) + t * (c.p[3][0] - 2 * c.p[2][0] + c.p[1][0])),
             6 * (u * (c.p[2][1] - 2 * c.p[1][1] + c.p[0][1]) + t * (c.p[3][1] - 2 * c.p[2][1] + c.p[1][1])) };
}

// R13: menor raio de curvatura em `samples` pontos uniformes. Reta (k = 0) = infinito.
inline double minRadius(const Cubic& c, int samples = 256) {
    double kmax = 0;
    for (int i = 0; i <= samples; ++i) {
        double t = double(i) / samples;
        P2 a = d1(c, t), b = d2(c, t);
        double den = std::pow(a.x * a.x + a.z * a.z, 1.5);
        if (den < 1e-18) continue;  // tangente nula: ponto de cusp tratado pelo extrusor ("tangent")
        kmax = std::max(kmax, std::fabs(a.x * b.z - a.z * b.x) / den);
    }
    return kmax > 0 ? 1.0 / kmax : INFINITY;
}

// t[n] uniforme, s[n] acumulado (R11, R85). Em buildLut s e estritamente crescente.
struct ArcLut {
    std::vector<double> t, s;
    double length() const { return s.empty() ? 0.0 : s.back(); }
    // Maior n com s[n] <= s, depois interpolacao linear de t no intervalo.
    double tAt(double sv) const {
        if (s.size() < 2) return 0.0;
        sv = std::min(std::max(sv, 0.0), s.back());
        size_t n = size_t(std::upper_bound(s.begin(), s.end(), sv) - s.begin());
        n = n == 0 ? 0 : n - 1;
        if (n + 1 >= s.size()) return t.back();
        double f = (sv - s[n]) / (s[n + 1] - s[n]);
        return t[n] + f * (t[n + 1] - t[n]);
    }
};

inline double distPointSeg(P2 p, P2 a, P2 b) {
    double dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz;
    double f = l2 > 0 ? std::min(std::max(((p.x - a.x) * dx + (p.z - a.z) * dz) / l2, 0.0), 1.0) : 0.0;
    return std::hypot(p.x - (a.x + f * dx), p.z - (a.z + f * dz));
}

// N comeca em minN e dobra ate o erro cordal (ponto medio contra a corda) <= chordTol.
// Passa de maxN: "chord" (falha alto, sem remendo). Capacidade reservada uma vez: sem realocar.
inline std::string buildLut(const Cubic& c, double chordTol, int minN, int maxN, ArcLut& L) {
    if (!finiteCubic(c) || !(chordTol > 0) || minN < 2 || maxN < minN) return "lut_input";
    L.t.clear();
    L.s.clear();
    L.t.reserve(size_t(maxN) + 1);
    L.s.reserve(size_t(maxN) + 1);
    for (int N = minN; N <= maxN; N *= 2) {
        L.t.resize(size_t(N) + 1);
        L.s.resize(size_t(N) + 1);
        L.t[0] = 0;
        L.s[0] = 0;
        P2 prev = eval(c, 0.0);
        double worst = 0;
        bool grows = true;
        for (int n = 1; n <= N; ++n) {
            double t = double(n) / N;
            P2 p = eval(c, t);
            double ds = std::hypot(p.x - prev.x, p.z - prev.z);
            if (!(ds > 0)) grows = false;  // curva degenerada (P0 == P3 etc.)
            L.t[n] = t;
            L.s[n] = L.s[n - 1] + ds;
            worst = std::max(worst, distPointSeg(eval(c, 0.5 * (L.t[n - 1] + t)), prev, p));
            prev = p;
        }
        if (!grows) return "degenerate";
        if (worst <= chordTol) return "";
    }
    return "chord";
}

struct ArmEnds { V3 a, b; };  // a = VL (esquerda), b = VR (direita), floats ja gravados na malha

// Aneis: tAt(trim), cada t[n] com trim < s[n] < L - trim, tAt(L - trim). Chama f(t, s) em ordem.
template <class F>
inline void forRings(const ArcLut& L, double trim, F&& f) {
    double s0 = trim, s1 = L.length() - trim;
    f(L.tAt(s0), s0);
    for (size_t n = 0; n < L.s.size(); ++n)
        if (L.s[n] > s0 && L.s[n] < s1) f(L.t[n], L.s[n]);
    f(L.tAt(s1), s1);
}

// R = normalize(T x U) com U = (0,1,0): R = (-Tz, 0, Tx). Nunca Frenet (R14). false se T ~ 0.
inline bool frameR(const Cubic& c, double t, double& rx, double& rz) {
    P2 d = d1(c, t);
    double l = std::hypot(d.x, d.z);
    if (!(l > 1e-9)) return false;
    rx = -d.z / l;
    rz = d.x / l;
    return true;
}

inline bool okLen(const ArcLut& L, double trim) {
    return L.t.size() >= 3 && L.t.size() == L.s.size() && trim >= 0 && trim == trim &&
           L.length() > 2 * trim + 0.5;  // abaixo disso a fita nao tem corpo
}

// Extrusao sem torcao (4.4): 2 vertices por anel (L = 2m, R = 2m+1), triangulos (L,R,L') e (L',R,R')
// com cross.y > 0 (mesma convencao de Mesh::plane). Acrescenta em `m` (indices com base na malha).
// start/end recebem os 2 vertices extremos copiados da malha (costura R15).
inline std::string extrudeRibbon(const Cubic& c, const ArcLut& L, float halfW, float y, float trim,
                                 float roadW, WbMesh& m, ArmEnds& start, ArmEnds& end) {
    if (!finiteCubic(c) || !(halfW > 0) || !(roadW > 0) || !std::isfinite(y)) return "ribbon_input";
    if (!okLen(L, trim)) return "short";
    size_t maxRings = L.t.size() + 2, p0 = m.pos.size(), n0 = m.normal.size(), u0 = m.uv.size(), i0 = m.idx.size();
    uint32_t base = uint32_t(p0 / 3);
    m.pos.reserve(p0 + maxRings * 6);
    m.normal.reserve(n0 + maxRings * 6);
    m.uv.reserve(u0 + maxRings * 4);
    m.idx.reserve(i0 + maxRings * 6);
    bool ok = true;
    uint32_t rings = 0;
    forRings(L, trim, [&](double t, double s) {
        double rx, rz;
        if (!ok || !frameR(c, t, rx, rz)) { ok = false; return; }
        P2 b = eval(c, t);
        float v = float(s / roadW);
        const float sx[2] = { -halfW, halfW };  // lado esquerdo (u = 0), direito (u = 1)
        for (int k = 0; k < 2; ++k) {
            m.pos.push_back(float(b.x + sx[k] * rx));
            m.pos.push_back(y);
            m.pos.push_back(float(b.z + sx[k] * rz));
            m.normal.insert(m.normal.end(), { 0.f, 1.f, 0.f });
            m.uv.push_back(float(k));
            m.uv.push_back(v);
        }
        if (rings > 0) {
            uint32_t l0 = base + 2 * (rings - 1), l1 = l0 + 2;
            m.idx.insert(m.idx.end(), { l0, l0 + 1, l1, l1, l0 + 1, l1 + 1 });
        }
        ++rings;
    });
    if (!ok || rings < 2) {  // desfaz: nao deixa malha pela metade
        m.pos.resize(p0); m.normal.resize(n0); m.uv.resize(u0); m.idx.resize(i0);
        return "tangent";
    }
    size_t f = p0, l = m.pos.size() - 6;
    start = { { m.pos[f], m.pos[f + 1], m.pos[f + 2] }, { m.pos[f + 3], m.pos[f + 4], m.pos[f + 5] } };
    end = { { m.pos[l], m.pos[l + 1], m.pos[l + 2] }, { m.pos[l + 3], m.pos[l + 4], m.pos[l + 5] } };
    return "";
}

// Faixa de uma mao (4.4 + R10): polilinha paralela a `off` metros do eixo ao longo de R
// (use +laneW/2 e -laneW/2 para as duas direcoes). Escreve xyz em `out`, mesmos aneis da fita.
inline std::string laneCurve(const Cubic& c, const ArcLut& L, float off, float y, float trim,
                             std::vector<float>& out) {
    if (!finiteCubic(c) || !std::isfinite(off) || !std::isfinite(y)) return "lane_input";
    if (!okLen(L, trim)) return "short";
    size_t o0 = out.size();
    out.reserve(o0 + (L.t.size() + 2) * 3);
    bool ok = true;
    forRings(L, trim, [&](double t, double) {
        double rx, rz;
        if (!ok || !frameR(c, t, rx, rz)) { ok = false; return; }
        P2 b = eval(c, t);
        out.push_back(float(b.x + off * rx));
        out.push_back(y);
        out.push_back(float(b.z + off * rz));
    });
    if (!ok) { out.resize(o0); return "tangent"; }
    return "";
}

// Direcoes do braco: +X = 0, +Z = 1, -X = 2, -Z = 3 (4.4).
inline constexpr float kDirX[4] = { 1, 0, -1, 0 };
inline constexpr float kDirZ[4] = { 0, 1, 0, -1 };

// Intersecao costurada (4.5). arms[d] = nullptr -> braco virtual na borda da cidade.
// Perimetro: 8 vertices dos bracos (copia bit a bit, R15) ordenados por theta = atan2(-dz, dx);
// Malha: vertice 0 = centro, leque (0, v_i, v_i+1) ciclico, todo triangulo com cross.y >= 0.
inline std::string buildIntersection(V3 c, const ArmEnds* const arms[4], float trim, float halfW,
                                     float roadW, WbMesh& m) {
    if (!std::isfinite(c.x) || !std::isfinite(c.y) || !std::isfinite(c.z) ||
        !(trim > 0) || !(halfW > 0) || !(roadW > 0))
        return "isect_input";
    struct Pv { float x, z; int dir, side; double th; };
    Pv v[8];
    for (int d = 0; d < 4; ++d) {
        ArmEnds e;
        if (arms[d]) {
            e = *arms[d];
            if (!std::isfinite(e.a.x) || !std::isfinite(e.a.z) || !std::isfinite(e.b.x) || !std::isfinite(e.b.z))
                return "isect_input";
        } else {  // R(d) = d x U = (-dz, 0, dx)
            float rx = -kDirZ[d], rz = kDirX[d];
            e.a = { c.x + trim * kDirX[d] - halfW * rx, c.y, c.z + trim * kDirZ[d] - halfW * rz };
            e.b = { c.x + trim * kDirX[d] + halfW * rx, c.y, c.z + trim * kDirZ[d] + halfW * rz };
        }
        v[2 * d] = { e.a.x, e.a.z, d, 0, 0 };
        v[2 * d + 1] = { e.b.x, e.b.z, d, 1, 0 };
    }
    for (auto& p : v) p.th = std::atan2(-(double(p.z) - c.z), double(p.x) - c.x);
    // Insercao em 8 itens: estavel e deterministica. Empate: (direcao, esquerdo antes de direito).
    for (int i = 1; i < 8; ++i) {
        Pv k = v[i];
        int j = i - 1;
        auto less = [](const Pv& a, const Pv& b) {
            if (a.th != b.th) return a.th < b.th;
            return a.dir != b.dir ? a.dir < b.dir : a.side < b.side;
        };
        while (j >= 0 && less(k, v[j])) { v[j + 1] = v[j]; --j; }
        v[j + 1] = k;
    }
    size_t base = m.pos.size() / 3, nVert = 1 + 8;
    m.pos.reserve(m.pos.size() + nVert * 3);
    m.normal.reserve(m.normal.size() + nVert * 3);
    m.uv.reserve(m.uv.size() + nVert * 2);
    m.idx.reserve(m.idx.size() + (nVert - 1) * 3);
    auto push = [&](float x, float z) {
        m.pos.insert(m.pos.end(), { x, c.y, z });
        m.normal.insert(m.normal.end(), { 0.f, 1.f, 0.f });
        m.uv.push_back((x - c.x) / roadW + 0.5f);
        m.uv.push_back((z - c.z) / roadW + 0.5f);
    };
    push(c.x, c.z);
    for (int i = 0; i < 8; ++i) push(v[i].x, v[i].z);  // sem arcos: leque fixo de 8 vertices (plano 4.5)
    uint32_t b0 = uint32_t(base);
    for (uint32_t i = 0; i < 8; ++i)
        m.idx.insert(m.idx.end(), { b0, b0 + 1 + i, b0 + 1 + (i + 1) % 8 });
    return "";
}

} // namespace editor::wb
