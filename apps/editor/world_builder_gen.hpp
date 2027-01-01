#pragma once
// World Builder (wb.*): gerador puro Config -> Plan (plano 80, T3; secoes 4.1, 4.2, 4.6).
// Sem ECS, sem estado global, nunca lanca: erro vai em Plan.error (R98). Mesmo seed+config = mesmo Plan (R01).
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "world_builder_bezier.hpp"
#include "world_builder_types.hpp"

namespace editor::wb {

inline constexpr float kRoadY = 0.01f;     // R03: asfalto acima do Plane (0,00)
inline constexpr float kGroundY = -0.05f;  // chao unico do corredor (Q3)

// Paletas fixas: sem sorteio de cor fora do Pcg32 do bloco.
inline constexpr float kBldColors[6][3] = { {0.55f, 0.57f, 0.60f}, {0.42f, 0.45f, 0.50f}, {0.65f, 0.60f, 0.52f},
                                            {0.35f, 0.38f, 0.42f}, {0.60f, 0.52f, 0.48f}, {0.48f, 0.55f, 0.52f} };
// Indices 0..3: props do anel (sorteio % 4). 3 = verde (arvore). 4 = faixa de vaga, so no estacionamento.
inline constexpr float kPropColors[5][3] = { {0.70f, 0.30f, 0.20f}, {0.25f, 0.45f, 0.65f},
                                             {0.75f, 0.70f, 0.25f}, {0.30f, 0.55f, 0.35f}, {0.85f, 0.85f, 0.80f} };
inline constexpr int kTreeCol = 3, kStallCol = 4;
inline constexpr float kPlaneColor[3] = { 0.30f, 0.32f, 0.30f };
inline constexpr float kParkColor[3] = { 0.20f, 0.42f, 0.20f };     // grama da area verde
inline constexpr float kParkingColor[3] = { 0.10f, 0.10f, 0.11f };  // asfalto escuro do estacionamento
inline constexpr float kAsphaltColor[3] = { 0.12f, 0.12f, 0.13f };
inline constexpr float kGroundColor[3] = { 0.18f, 0.19f, 0.18f };

// Acrescenta um no com nome printf (cabe em char[40], R77); devolve o indice. Nao guardar referencia ao no.
template <class... A>
inline int32_t addNode(Plan& p, int32_t parent, NodeKind kind, const char* fmt, A... a) {
    p.nodes.emplace_back();
    PlanNode& n = p.nodes.back();
    n.parent = parent;
    n.kind = kind;
    if constexpr (sizeof...(a) == 0) std::snprintf(n.name, sizeof n.name, "%s", fmt);   // sem argumentos, fmt e so o nome
    else std::snprintf(n.name, sizeof n.name, fmt, a...);
    return int32_t(p.nodes.size() - 1);
}

// R21: count <= batchMax -> filhos direto em `parent`; senao cria <prefix>_Batch_NN sob `parent` a cada
// batchMax filhos. emit(paiDoFilho, n) cria o filho n. Um nivel basta (generate checa count <= batchMax^2).
template <class F>
inline void addBatched(Plan& p, int32_t parent, const char* prefix, int count, int batchMax, F&& emit) {
    int32_t cur = parent;
    for (int n = 0; n < count; ++n) {
        if (count > batchMax && n % batchMax == 0)
            cur = addNode(p, parent, NodeKind::Group, "%s_Batch_%02d", prefix, n / batchMax);
        emit(cur, n);
    }
}

inline void setTrs(PlanNode& n, float px, float py, float pz, float sx, float sy, float sz, const float c[3]) {
    n.pos = { px, py, pz };
    n.scale = { sx, sy, sz };
    n.color[0] = c[0]; n.color[1] = c[1]; n.color[2] = c[2];
}

// FNV-1a 64 sobre os bytes (vale so dentro do mesmo binario, plano 3.4).
inline void fnv(uint64_t& h, const void* d, size_t n) {
    const unsigned char* b = static_cast<const unsigned char*>(d);
    for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ULL; }
}

inline uint64_t planHash(const Plan& p) {
    uint64_t h = 14695981039346656037ULL;
    for (const PlanNode& n : p.nodes) {
        uint8_t k = uint8_t(n.kind);
        fnv(h, &k, 1);
        fnv(h, &n.parent, sizeof n.parent);
        fnv(h, n.name, std::strlen(n.name));
        fnv(h, &n.pos, sizeof n.pos);
        fnv(h, &n.scale, sizeof n.scale);
        fnv(h, n.color, sizeof n.color);
        fnv(h, &n.mesh, sizeof n.mesh);
    }
    for (const WbMesh& m : p.meshes) {
        fnv(h, m.pos.data(), m.pos.size() * sizeof(float));
        fnv(h, m.normal.data(), m.normal.size() * sizeof(float));
        fnv(h, m.uv.data(), m.uv.size() * sizeof(float));
        fnv(h, m.idx.data(), m.idx.size() * sizeof(uint32_t));
    }
    for (const RooftopPad& r : p.pads) fnv(h, &r, sizeof r);
    return h;
}

// LaneGraph do Plan (mesma chamada no gerador, no adaptador e nos testes: mesmas pistas em todo lugar).
// A posicao de cada no e a ponta da cubica que nasce/termina nele; nos = (BX+1)*(BZ+1), todos tem >= 1 segmento.
inline bool buildLaneGraph(const Plan& p, const Config& c, tool::ai::LaneGraph& g) {
    const size_t n = size_t(c.blocksX + 1) * size_t(c.blocksZ + 1);
    std::vector<double> np(n * 2, 0.0);
    for (const tool::ai::SegmentIn& s : p.segments) {
        if (s.nodeA >= n || s.nodeB >= n) return false;
        np[s.nodeA * 2] = s.p[0][0]; np[s.nodeA * 2 + 1] = s.p[0][1];
        np[s.nodeB * 2] = s.p[3][0]; np[s.nodeB * 2 + 1] = s.p[3][1];
    }
    return g.build(p.segments.data(), uint32_t(p.segments.size()), reinterpret_cast<const double (*)[2]>(np.data()),
                   uint32_t(n), c.laneW, c.trim());
}

namespace detail {

struct Rect { double x0, z0, x1, z1; };
struct Bld { float cx, cz, w, d, h; int col; };
struct Prop { float cx, cz, w, d, h; int col; };
struct Arm { bool has = false; ArmEnds e{}; };

// Estagio 2 de um bloco: BSP, predios, props. Sorteio fixo: cortes, depois altura/cor por folha, depois props (4.2 item 6).
struct BlockScratch {
    std::vector<Rect> stk, leaves;
    std::vector<Bld> blds;
    std::vector<Prop> props;
};

inline void makeLots(const Config& cfg, const Rect& plane, Pcg32& rng, BlockScratch& s, BlockKind kind) {
    s.stk.clear(); s.leaves.clear(); s.blds.clear(); s.props.clear();
    const float px0 = float(plane.x0), pz0 = float(plane.z0), px1 = float(plane.x1), pz1 = float(plane.z1);
    if (kind == BlockKind::Verde) {  // sem predios: so arvores baixas (caixas verdes) em posicoes livres
        const int n = 6 + int(rng.next() % 5u);
        for (int i = 0; i < n; ++i) {
            float x = rng.uniform(px0 + 3.0f, px1 - 3.0f), z = rng.uniform(pz0 + 3.0f, pz1 - 3.0f);
            float w = rng.uniform(0.8f, 1.5f), d = rng.uniform(0.8f, 1.5f), h = rng.uniform(2.0f, 4.0f);
            s.props.push_back({ x, z, w, d, h, kTreeCol });
        }
        return;
    }
    if (kind == BlockKind::Estacionamento) {  // sem predios: lajes finas em fileira = marcas de vaga
        const int n = 4 + int(rng.next() % 5u);
        const float cx = (px0 + px1) * 0.5f, cz = (pz0 + pz1) * 0.5f, L = cfg.planeSize;
        for (int i = 0; i < n; ++i) {
            float x = cx + L * (-0.3f + 0.6f * float(i) / float(n - 1));
            float z = cz + ((rng.next() & 1u) ? 0.15f * L : -0.15f * L);
            s.props.push_back({ x, z, 2.5f, 5.0f, 0.1f, kStallCol });
        }
        return;
    }
    Config c = cfg;  // casas: mesma BSP, so com faixas de base e altura de casa
    if (kind == BlockKind::Casas) {
        c.baseMin = kHouseBaseMin; c.baseMax = kHouseBaseMax;
        c.heightMin = kHouseHMin; c.heightMax = kHouseHMax;
    }
    const double minLot = double(c.baseMin) + c.gapBld, maxLot = double(c.baseMax) + c.gapBld;
    s.stk.push_back({ plane.x0 + c.setback, plane.z0 + c.setback, plane.x1 - c.setback, plane.z1 - c.setback });
    while (!s.stk.empty()) {
        Rect r = s.stk.back();
        s.stk.pop_back();
        double w = r.x1 - r.x0, d = r.z1 - r.z0;
        bool alongX = w >= d;  // empate: X
        double len = alongX ? w : d, lo = alongX ? r.x0 : r.z0;
        // shortcut: lado < 2*minLot nao parte (config exotica com baseMax < ~2*baseMin), lote pode passar de baseMax.
        if (len <= maxLot || len < 2 * minLot) { s.leaves.push_back(r); continue; }
        double cut = lo + minLot + double(rng.uniform(0.0f, float(len - 2 * minLot)));
        Rect low = r, high = r;
        if (alongX) { low.x1 = cut; high.x0 = cut; } else { low.z1 = cut; high.z0 = cut; }
        s.stk.push_back(high);  // a baixa sai primeiro
        s.stk.push_back(low);
    }
    const double g = c.gapBld * 0.5;
    for (const Rect& l : s.leaves) {
        double fx0 = l.x0 + g, fx1 = l.x1 - g, fz0 = l.z0 + g, fz1 = l.z1 - g;
        double w = fx1 - fx0, d = fz1 - fz0;
        if (w < double(c.baseMin) - 1e-3 || d < double(c.baseMin) - 1e-3) continue;  // R06: sem base valida, sem predio
        if (kind == BlockKind::Casas) {
            if (rng.next() % 3u) continue;               // so 1 lote em 3 vira casa: "poucas casas"
            w = std::fmin(w, double(kHouseBaseMax)); d = std::fmin(d, double(kHouseBaseMax));  // lote-folha pode passar de baseMax
        }
        float h = rng.uniform(c.heightMin, c.heightMax);
        int col = int(rng.next() % 6u);
        s.blds.push_back({ float((fx0 + fx1) * 0.5), float((fz0 + fz1) * 0.5), float(w), float(d), h, col });
    }
    // Props no anel de recuo. So seguro se predio (setback + gapBld/2) fica a >= 1.25 + gapProp da borda.
    if (c.setback + c.gapBld * 0.5 - 1.25f < c.gapProp) return;
    const float L = c.planeSize, step = c.propStep, off = rng.uniform(0.0f, step);
    for (float p = off; p < 4.0f * L; p += step) {
        int side = int(p / L);
        if (side > 3) side = 3;
        float a = p - side * L;
        if (a < 2.5f || a > L - 2.5f) continue;  // exclusao de canto
        float x, z;  // perimetro anti-horario a partir de (x0, z0); 0,75 m para dentro
        switch (side) {
        case 0:  x = px0 + a; z = pz0 + 0.75f; break;
        case 1:  x = px1 - 0.75f; z = pz0 + a; break;
        case 2:  x = px1 - a; z = pz1 - 0.75f; break;
        default: x = px0 + 0.75f; z = pz1 - a; break;
        }
        float w = rng.uniform(0.4f, 1.0f), d = rng.uniform(0.4f, 1.0f), h = rng.uniform(0.5f, 2.5f);
        s.props.push_back({ x, z, w, d, h, int(rng.next() % 4u) });
    }
}

// Cubica do segmento A->B ao longo do eixo `dir`; primeiro h da lista fixa com raio >= Rmin (R12/R13).
inline std::string segmentCubic(const Config& c, V3 a, V3 b, int dir, Cubic& out) {
    double ax = kDirX[dir], az = kDirZ[dir];
    double D = std::hypot(double(b.x) - a.x, double(b.z) - a.z);
    const double hs[4] = { D / 3.0, D / 2.5, D / 2.0, D / 4.0 };
    for (double h : hs) {
        out.p[0][0] = a.x;              out.p[0][1] = a.z;
        out.p[1][0] = a.x + h * ax;     out.p[1][1] = a.z + h * az;
        out.p[2][0] = b.x - h * ax;     out.p[2][1] = b.z - h * az;
        out.p[3][0] = b.x;              out.p[3][1] = b.z;
        if (minRadius(out) >= double(c.rMin())) return "";
    }
    return "rmin";
}

// Estagio 5 (doc 81, 2c): agentes. Roda por ultimo e so acrescenta nos ao fim do Plan, entao uma cidade sem agentes
// fica identica (e com o mesmo hash). Qualquer erro sai daqui e vira Plan.error: a cena nem foi tocada (R98).
inline constexpr float kCarLen = 4.5f, kCarW = 1.5f, kCarH = 2.0f;   // caixa 4,5 x 1,5 x 2; o comprimento fica no eixo z local (yaw 0 = +z)
inline constexpr float kPedR = 0.3f, kPedH = 1.7f, kRingOff = 1.25f;
inline constexpr float kCarColors[4][3] = { {0.75f, 0.15f, 0.15f}, {0.15f, 0.30f, 0.70f}, {0.85f, 0.85f, 0.85f}, {0.15f, 0.15f, 0.17f} };
inline constexpr float kPedColor[3] = { 0.90f, 0.75f, 0.30f };

inline std::string spawnAgents(const Config& c, Plan& p, int32_t root, const std::vector<Rect>& planes) {
    const int64_t bm2 = int64_t(c.batchMax) * c.batchMax;
    if (c.cars > bm2 || c.npcs > bm2) return "batch";
    struct Slot { uint32_t lane; float s; };
    std::vector<Slot> slots;
    tool::ai::LaneGraph g;
    if (c.cars > 0) {
        if (!buildLaneGraph(p, c, g)) return "lanes";
        if (g.sccCount != 1) return "scc";   // R16
        const tool::ai::IdmParams ip;
        const float pitch = ip.len + ip.s0 + 2.0f;   // carro + folga minima + 2 m
        for (uint32_t l = 0; l < g.nRoadLanes; ++l)
            for (uint32_t k = 1; float(k) * pitch <= g.length[l] - 0.5f; ++k) slots.push_back({ l, float(k) * pitch });
        if (size_t(c.cars) > slots.size()) return "cars";   // vagas insuficientes
        Pcg32 rng(c.seed, 3);   // Fisher-Yates parcial: so os `cars` primeiros precisam ser sorteados
        for (size_t i = 0; i < size_t(c.cars); ++i) std::swap(slots[i], slots[i + rng.next() % (slots.size() - i)]);
    }

    // Pedestres: anel a 1,25 m fora do Plane; por lado, n vagas igualmente espacadas com espaco >= 2r + 0,5 (distancia
    // euclidiana, tambem na volta do canto: a primeira vaga de um lado fica exatamente no canto).
    const double side = double(c.planeSize) + 2.0 * kRingOff;
    const uint32_t perSide = uint32_t(side / (2.0 * kPedR + 0.5));
    const double sp = side / perSide;
    std::vector<uint32_t> pick;
    if (c.npcs > 0) {
        const size_t total = planes.size() * perSide * 4;
        if (size_t(c.npcs) > total) return "npcs";
        pick.resize(total);
        for (size_t i = 0; i < total; ++i) pick[i] = uint32_t(i);
        Pcg32 rng(c.seed, 4);
        for (size_t i = 0; i < size_t(c.npcs); ++i) std::swap(pick[i], pick[i + rng.next() % (total - i)]);
        for (const Rect& pl : planes) {   // waypoints = cantos do anel, na ordem dos lados: (x0,z0) (x1,z0) (x1,z1) (x0,z1)
            const float x0 = float(pl.x0 - kRingOff), x1 = float(pl.x1 + kRingOff), z0 = float(pl.z0 - kRingOff), z1 = float(pl.z1 + kRingOff);
            p.paths.push_back({ x0, z0 }); p.paths.push_back({ x1, z0 }); p.paths.push_back({ x1, z1 }); p.paths.push_back({ x0, z1 });
        }
    }

    const int32_t ag = addNode(p, root, NodeKind::Group, "Agents_Group");
    const int32_t cg = addNode(p, ag, NodeKind::Group, "Cars_Group");
    const int32_t ng = addNode(p, ag, NodeKind::Group, "NPCs_Group");
    p.agents.reserve(size_t(c.cars) + size_t(c.npcs));
    addBatched(p, cg, "Cars", c.cars, c.batchMax, [&](int32_t par, int n) {
        const Slot& sl = slots[size_t(n)];
        float x = 0, z = 0, yaw = 0;
        g.poseAt(sl.lane, sl.s, x, z, yaw);
        const int32_t e = addNode(p, par, NodeKind::Car, "Car_%04d", n + 1);
        setTrs(p.nodes[size_t(e)], x, kRoadY + kCarH * 0.5f, z, kCarW, kCarH, kCarLen, kCarColors[n & 3]);
        Pcg32 pr(c.seed, 5000u + uint64_t(n));   // paciencia: um fluxo por carro (D3), independe da ordem de criacao
        p.agents.push_back({ e, AgentKind::Car, sl.lane, sl.s, tool::ai::patienceDraw(pr), 0 });
    });
    addBatched(p, ng, "NPCs", c.npcs, c.batchMax, [&](int32_t par, int n) {
        const uint32_t v = pick[size_t(n)], blk = v / (perSide * 4), j = v % (perSide * 4), sd = j / perSide;
        const double a = double(j % perSide) * sp;
        const Rect& pl = planes[blk];
        const double x0 = pl.x0 - kRingOff, x1 = pl.x1 + kRingOff, z0 = pl.z0 - kRingOff, z1 = pl.z1 + kRingOff;
        double x, z;
        switch (sd) {
        case 0:  x = x0 + a; z = z0; break;
        case 1:  x = x1; z = z0 + a; break;
        case 2:  x = x1 - a; z = z1; break;
        default: x = x0; z = z1 - a; break;
        }
        const int32_t e = addNode(p, par, NodeKind::Npc, "NPC_%04d", n + 1);
        // capsula unitaria tem raio 0,35: escala xz = kPedR / 0,35 (shape 6 do editor)
        setTrs(p.nodes[size_t(e)], float(x), kPedH * 0.5f, float(z), kPedR / 0.35f, kPedH, kPedR / 0.35f, kPedColor);
        p.agents.push_back({ e, AgentKind::Npc, (sd + 1u) & 3u, 0.0f, 0.0f, blk * 4u });
    });
    return "";
}

inline std::string build(const Config& c, Plan& p) {
    std::string err = validate(c);
    if (!err.empty()) return err;
    const int BX = c.blocksX, BZ = c.blocksZ, nBlocks = BX * BZ;
    const int nNodes = (BX + 1) * (BZ + 1), nSeg = BX * (BZ + 1) + (BX + 1) * BZ;
    const int64_t bm2 = int64_t(c.batchMax) * c.batchMax;
    if (nBlocks > bm2 || nSeg > bm2 || nNodes > bm2) return "batch";

    // --- Estagio 1 (4.1): grade com corredor reservado; pitch cresce com o jitter (nunca invade o Plane).
    const double L = c.planeSize, Wc = c.corridorW(), f = c.jitter;
    const double pitch = (L + Wc) / (1.0 - 2.0 * f), j = f * pitch;
    const double ox = -BX * pitch / 2.0, oz = -BZ * pitch / 2.0;
    // static_cast: "nodes(size_t(nNodes))" vira declaracao de funcao (most vexing parse).
    std::vector<V3> nodes(static_cast<size_t>(nNodes));
    {
        Pcg32 jr(c.seed, 1);
        for (int k = 0; k <= BZ; ++k)
            for (int i = 0; i <= BX; ++i) {
                double dx = 0, dz = 0;
                if (f > 0) { dx = jr.uniform(float(-j), float(j)); dz = jr.uniform(float(-j), float(j)); }
                nodes[size_t(k * (BX + 1) + i)] = { float(ox + i * pitch + dx), kRoadY, float(oz + k * pitch + dz) };
            }
    }

    // --- Estagio 3 (4.3-4.5): geometria das ruas antes de emitir nos; qualquer erro sai sem Plan parcial.
    p.meshes.reserve(size_t(nSeg + nNodes));
    p.segments.reserve(size_t(nSeg));
    std::vector<Arm> arms(size_t(nNodes) * 4);
    ArcLut lut;
    auto addSeg = [&](int ia, int ib, int dirA, int dirB) -> std::string {
        Cubic cu;
        std::string e = segmentCubic(c, nodes[size_t(ia)], nodes[size_t(ib)], dirA, cu);
        if (e.empty()) e = buildLut(cu, c.chordTol, c.lutMin, c.lutMax, lut);
        if (!e.empty()) return e;
        p.meshes.emplace_back();
        ArmEnds s0, s1;
        e = extrudeRibbon(cu, lut, c.roadW() * 0.5f, kRoadY, c.trim(), c.roadW(), p.meshes.back(), s0, s1);
        if (!e.empty()) return e;
        arms[size_t(ia) * 4 + size_t(dirA)] = { true, s0 };
        arms[size_t(ib) * 4 + size_t(dirB)] = { true, s1 };
        tool::ai::SegmentIn sg{};   // mesma ordem das malhas: pista 2i = A->B, 2i+1 = B->A
        std::memcpy(sg.p, cu.p, sizeof sg.p);
        sg.nodeA = uint32_t(ia);
        sg.nodeB = uint32_t(ib);
        p.segments.push_back(sg);
        return "";
    };
    auto id = [&](int i, int k) { return k * (BX + 1) + i; };
    for (int k = 0; k <= BZ; ++k)
        for (int i = 0; i < BX; ++i)
            if (!(err = addSeg(id(i, k), id(i + 1, k), 0, 2)).empty()) return err;
    for (int k = 0; k < BZ; ++k)
        for (int i = 0; i <= BX; ++i)
            if (!(err = addSeg(id(i, k), id(i, k + 1), 1, 3)).empty()) return err;
    for (int n = 0; n < nNodes; ++n) {
        const ArmEnds* ap[4];
        for (int d = 0; d < 4; ++d) ap[d] = arms[size_t(n) * 4 + size_t(d)].has ? &arms[size_t(n) * 4 + size_t(d)].e : nullptr;
        p.meshes.emplace_back();
        err = buildIntersection(nodes[size_t(n)], ap, c.trim(), c.roadW() * 0.5f, c.roadW(), p.meshes.back());
        if (!err.empty()) return err;
    }

    // --- Hierarquia (4.6): pai sempre antes do filho (R23); 2 filhos diretos da raiz sem agentes, 3 com Agents_Group (R19).
    p.nodes.reserve(size_t(nBlocks) * 40 + size_t(nSeg + nNodes) + 64);
    p.pads.reserve(size_t(nBlocks) * 16);
    int32_t root = addNode(p, -1, NodeKind::Group, "WorldBuilder_Root");
    int32_t blocksG = addNode(p, root, NodeKind::Group, "City_Blocks_Group");
    detail::BlockScratch sc;
    sc.stk.reserve(64); sc.leaves.reserve(64); sc.blds.reserve(64); sc.props.reserve(32);

    // R09: so predios criam pads. Regra simples: bloco nao-predio so e permitido depois que os pads ja
    // somam o minimo; antes disso vira predio. Blocos saem em ordem fixa, entao segue deterministico, e o
    // resultado nunca fica pior que o de uma cidade so de predios (nao baixa a exigencia).
    const size_t padNeed = size_t(std::ceil(1.5 * c.flyers));
    std::vector<Rect> planeRects;   // Plane de cada quarteirao (indice = n), para o anel de calcada do estagio 5
    planeRects.reserve(size_t(nBlocks));
    addBatched(p, blocksG, "City_Blocks", nBlocks, c.batchMax, [&](int32_t par, int n) {
        const int bx = n % BX, bz = n / BX;
        Pcg32 rng(c.seed, 1000u + uint64_t(n));
        // Tipo e o 1o sorteio do bloco: desloca os demais sorteios (hash muda vs. versao so-predios).
        BlockKind kind = pickBlockKind(rng.next());
        if (kind != BlockKind::Predios && p.pads.size() < padNeed) kind = BlockKind::Predios;
        Rect pl = { ox + bx * pitch + Wc / 2 + j, oz + bz * pitch + Wc / 2 + j,
                    ox + (bx + 1) * pitch - Wc / 2 - j, oz + (bz + 1) * pitch - Wc / 2 - j };
        planeRects.push_back(pl);
        makeLots(c, pl, rng, sc, kind);
        int32_t blk = addNode(p, par, NodeKind::Group, "Block_%02d_%02d", bx, bz);
        int32_t gp = addNode(p, blk, NodeKind::Plane, "Ground_Plane_%02d_%02d", bx, bz);
        setTrs(p.nodes[size_t(gp)], float((pl.x0 + pl.x1) * 0.5), 0.0f, float((pl.z0 + pl.z1) * 0.5),
               c.planeSize, 1.0f, c.planeSize,
               kind == BlockKind::Verde ? kParkColor : kind == BlockKind::Estacionamento ? kParkingColor : kPlaneColor);
        int32_t bg = addNode(p, blk, NodeKind::Group, "Buildings_Group");
        int32_t pg = addNode(p, blk, NodeKind::Group, "Props_Group");
        addBatched(p, bg, "Buildings", int(sc.blds.size()), c.batchMax, [&](int32_t bp, int m) {
            const Bld& b = sc.blds[size_t(m)];
            int32_t e = addNode(p, bp, NodeKind::Building, "Bld_%02d_%02d_%02d", bx, bz, m + 1);
            setTrs(p.nodes[size_t(e)], b.cx, b.h * 0.5f, b.cz, b.w, b.h, b.d, kBldColors[b.col]);  // R07
            // R08: topo plano livre; padMinSide com folga de float.
            if (kind == BlockKind::Predios && b.h >= c.padMinH && std::fmin(b.w, b.d) >= c.padMinSide - 1e-4f)
                p.pads.push_back({ { b.cx, b.h, b.cz }, b.w, b.d });
        });
        addBatched(p, pg, "Props", int(sc.props.size()), c.batchMax, [&](int32_t pp, int m) {
            const Prop& q = sc.props[size_t(m)];
            int32_t e = addNode(p, pp, NodeKind::Prop, "Prop_%02d_%02d_%02d", bx, bz, m + 1);
            setTrs(p.nodes[size_t(e)], q.cx, q.h * 0.5f, q.cz, q.w, q.h, q.d, kPropColors[q.col]);
        });
    });

    // R09: pads >= 1,5 x flyers.
    if (p.pads.size() < padNeed) return "rooftops";

    int32_t roadsG = addNode(p, root, NodeKind::Group, "Roads_Group");
    float mnx = nodes[0].x, mxx = mnx, mnz = nodes[0].z, mxz = mnz;
    for (const V3& v : nodes) { mnx = std::fmin(mnx, v.x); mxx = std::fmax(mxx, v.x); mnz = std::fmin(mnz, v.z); mxz = std::fmax(mxz, v.z); }
    int32_t gr = addNode(p, roadsG, NodeKind::Ground, "City_Ground");
    setTrs(p.nodes[size_t(gr)], (mnx + mxx) * 0.5f, kGroundY, (mnz + mxz) * 0.5f,
           mxx - mnx + 2.0f * float(Wc), 1.0f, mxz - mnz + 2.0f * float(Wc), kGroundColor);  // chao passa da rua externa
    int32_t bezG = addNode(p, roadsG, NodeKind::Group, "Bezier_Segments_Group");
    int32_t isG = addNode(p, roadsG, NodeKind::Group, "Intersections_Group");
    // Malhas em mundo: transform identidade (setTrs ja deixa pos 0, escala 1).
    addBatched(p, bezG, "Road_Bez", nSeg, c.batchMax, [&](int32_t par, int n) {
        int32_t e = addNode(p, par, NodeKind::Road, "Road_Bez_%03d", n + 1);
        setTrs(p.nodes[size_t(e)], 0, 0, 0, 1, 1, 1, kAsphaltColor);
        p.nodes[size_t(e)].mesh = n;
    });
    addBatched(p, isG, "Intersection", nNodes, c.batchMax, [&](int32_t par, int n) {
        int32_t e = addNode(p, par, NodeKind::Intersection, "Intersection_%03d", n + 1);
        setTrs(p.nodes[size_t(e)], 0, 0, 0, 1, 1, 1, kAsphaltColor);
        p.nodes[size_t(e)].mesh = nSeg + n;
    });

    if (c.cars + c.npcs > 0) {   // estagio 5: agentes (so existe Agents_Group se ha agente)
        err = spawnAgents(c, p, root, planeRects);
        if (!err.empty()) return err;
    }

    PlanCounts& k = p.counts;
    for (const PlanNode& n : p.nodes) {
        switch (n.kind) {
        case NodeKind::Group: ++k.groups; break;
        case NodeKind::Ground: case NodeKind::Plane: ++k.planes; break;  // planes inclui City_Ground
        case NodeKind::Building: ++k.buildings; break;
        case NodeKind::Prop: ++k.props; break;
        case NodeKind::Road: ++k.roads; break;
        case NodeKind::Intersection: ++k.intersections; break;
        case NodeKind::Car: ++k.cars; break;
        case NodeKind::Npc: ++k.npcs; break;
        }
    }
    k.total = uint32_t(p.nodes.size());
    return "";
}

} // namespace detail

// Nunca lanca. Em erro devolve Plan so com `error` (cena do chamador fica intacta).
inline Plan generate(const Config& cfg) {
    Plan p;
    try {
        p.error = detail::build(cfg, p);
        if (p.error.empty()) p.hash = planHash(p);
    } catch (...) {
        p.error = "oom";
    }
    if (!p.error.empty()) {
        std::string e = std::move(p.error);
        p = Plan();
        p.error = std::move(e);
    }
    return p;
}

} // namespace editor::wb
