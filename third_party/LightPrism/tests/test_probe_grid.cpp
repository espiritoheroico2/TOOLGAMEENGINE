// Testes do modo progressivo da ProbeGrid (GI sem RT de GPU): energia, salas, cor rebatida, luzes, convergencia, rolagem e pacote da GPU.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "LightPrism/Rt/ProbeGrid.hpp"

using namespace LightPrism;
using namespace LightPrism::Rt;

static int g_failures = 0;
#define CHECK(cond)                                                                                   \
    do {                                                                                              \
        if (!(cond)) { std::printf("FALHOU %s:%d  %s\n", __FILE__, __LINE__, #cond); ++g_failures; } \
    } while (0)

namespace {

struct World {
    std::vector<Triangle> tris;
    std::vector<Vec3> alb, emi;
    std::vector<ProbeLight> lights;
    Bvh bvh;
    ProbeEnvironment env;

    void Quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 albedo, Vec3 emissive = {}) {
        tris.push_back({a, b, c}); tris.push_back({a, c, d});
        for (int i = 0; i < 2; ++i) { alb.push_back(albedo); emi.push_back(emissive); }
    }
    // Caixa fechada com faces para fora.
    void Box(Vec3 l, Vec3 h, Vec3 al, Vec3 em = {}) {
        Quad({l.x, h.y, l.z}, {l.x, h.y, h.z}, {h.x, h.y, h.z}, {h.x, h.y, l.z}, al, em);
        Quad({l.x, l.y, l.z}, {h.x, l.y, l.z}, {h.x, l.y, h.z}, {l.x, l.y, h.z}, al, em);
        Quad({l.x, l.y, h.z}, {h.x, l.y, h.z}, {h.x, h.y, h.z}, {l.x, h.y, h.z}, al, em);
        Quad({l.x, l.y, l.z}, {l.x, h.y, l.z}, {h.x, h.y, l.z}, {h.x, l.y, l.z}, al, em);
        Quad({h.x, l.y, l.z}, {h.x, h.y, l.z}, {h.x, h.y, h.z}, {h.x, l.y, h.z}, al, em);
        Quad({l.x, l.y, l.z}, {l.x, l.y, h.z}, {l.x, h.y, h.z}, {l.x, h.y, l.z}, al, em);
    }
    // Sala 8 x 4 x 8 com paredes de 0,2 m; `window` abre um vao de 2 x 2 m na parede x = -4; `left` pinta essa parede.
    void Room(bool window, Vec3 left = {0.7f, 0.7f, 0.7f}) {
        const Vec3 w{0.7f, 0.7f, 0.7f};
        Box({-4.2f, -0.2f, -4.2f}, {4.2f, 0, 4.2f}, w); Box({-4.2f, 4, -4.2f}, {4.2f, 4.2f, 4.2f}, w);
        Box({-4.2f, 0, -4.2f}, {4.2f, 4, -4}, w); Box({-4.2f, 0, 4}, {4.2f, 4, 4.2f}, w); Box({4, 0, -4}, {4.2f, 4, 4}, w);
        if (!window) { Box({-4.2f, 0, -4}, {-4, 4, 4}, left); return; }
        Box({-4.2f, 0, -4}, {-4, 4, -1}, left); Box({-4.2f, 0, 1}, {-4, 4, 4}, left);
        Box({-4.2f, 0, -1}, {-4, 1, 1}, left); Box({-4.2f, 3, -1}, {-4, 4, 1}, left);
    }
    void Finish(Vec3 sky) {
        if (!tris.empty()) bvh.Build(tris);
        env.triangles = &tris;
        env.albedo = [this](uint32_t t) { return alb[t]; };
        env.emissive = [this](uint32_t t) { return emi[t]; };
        env.lights = &lights;
        env.sky = [sky](const Vec3&) { return sky; };
    }
};

ProbeGridDesc Desc() {
    ProbeGridDesc d; d.origin = {-7, -3, -7}; d.spacing = 2; d.nx = 8; d.ny = 6; d.nz = 8; d.maxSamples = 48; d.classify = true; d.TightVisibility();
    return d;
}
float Lum(const Vec3& v) { return 0.2126f * v.x + 0.7152f * v.y + 0.0722f * v.z; }
// Le a grade como o shader: recuo na direcao de uma camera no meio da sala.
Vec3 Seen(const ProbeGrid& g, Vec3 p, Vec3 n, Vec3 eye = {0, 1.6f, 0}) {
    const Vec3 v = eye - p; const float l = Length(v);
    return g.Irradiance(p, n, true, v * (std::min(g.Desc().viewBias, 0.5f * l) / l));
}
void Converge(ProbeGrid& g, const World& w) { for (int i = 0; i < 100 && !g.IsConverged(); ++i) g.Update(w.bvh, w.env); CHECK(g.IsConverged()); }

float Half(uint32_t h) {
    const uint32_t e = (h >> 10) & 31u, m = h & 1023u;
    const float v = e == 0 ? std::ldexp(float(m), -24) : std::ldexp(float(m + 1024u), int(e) - 25);
    return (h & 0x8000u) ? -v : v;
}

void TestOpenSky() {   // sem geometria o resultado e o ambiente de hoje: ligar a GI ao ar livre nao muda a imagem
    World w; w.Finish({0.2f, 0.3f, 0.5f});
    ProbeGrid g; g.Init(Desc()); g.Update(w.bvh, w.env);
    for (Vec3 n : {Vec3{0, 1, 0}, Vec3{1, 0, 0}, Vec3{0, -1, 0}}) {
        const Vec3 e = g.Irradiance({0.3f, 0.9f, -0.4f}, n);
        CHECK(std::fabs(e.x - 0.2f) < 2e-3f && std::fabs(e.y - 0.3f) < 3e-3f && std::fabs(e.z - 0.5f) < 5e-3f);
    }
}

void TestRooms() {
    World shut; shut.Room(false); shut.Finish({1, 1, 1});
    ProbeGrid a; a.Init(Desc()); Converge(a, shut);
    const float dark = Lum(Seen(a, {0, 0.05f, 0}, {0, 1, 0}));
    float edge = 0; int n = 0;                 // piso e parede inteiros, com os cantos
    for (float x = -3.95f; x < 4; x += 0.3f) for (float z = -3.95f; z < 4; z += 0.3f, ++n) edge += Lum(Seen(a, {x, 0.02f, z}, {0, 1, 0})) + Lum(Seen(a, {3.98f, z * 0.5f + 2, x}, {-1, 0, 0}));
    edge /= float(2 * n);
    World open; open.Room(true); open.Finish({1, 1, 1});
    ProbeGrid b; b.Init(Desc()); Converge(b, open);
    const float nearW = Lum(Seen(b, {-2.8f, 0.05f, 0}, {0, 1, 0})), farW = Lum(Seen(b, {3.5f, 0.05f, 3.5f}, {0, 1, 0}));
    const float outside = Lum(Seen(b, {-6.5f, 2, 0}, {-1, 0, 0}, {-10, 2, 0}));
    std::printf("  sala: fechada %.4f (media com cantos %.4f) | com janela: perto %.4f, longe %.4f | fora %.3f | sondas desligadas %u\n", dark, edge, nearW, farW, outside, b.DeadCount());
    CHECK(dark < 0.003f && edge < 0.005f);                       // ceu claro la fora nao vaza para a sala fechada
    CHECK(nearW > 0.05f && nearW > 1.5f * farW && farW > 0.005f);
    CHECK(outside > 0.8f);
}

// Sala fechada com ceu claro fora, para varias posicoes da grade: piso, parede e teto inteiros, com os cantos. A grade alinhada as paredes
// (sondas em cima das superficies) e a sonda que nasce dentro de um caixote encostado no canto ja vazaram luz de fora.
void TestAnyAlignment() {
    for (Vec3 o : {Vec3{-8, -4, -8}, Vec3{-7.2f, -3.4f, -7.2f}, Vec3{-7.5f, -3.5f, -7.5f}, Vec3{-6.6f, -2.8f, -6.6f}, Vec3{-7.9f, -3.9f, -7.9f}}) {
        World w; w.Room(false); w.Box({2.2f, 0, -3.8f}, {3.4f, 1.2f, -2.6f}, {0.5f, 0.5f, 0.5f}); w.Finish({1, 1, 1});
        ProbeGridDesc d = Desc(); d.origin = o; d.nx = d.nz = 9; d.ny = 7;
        ProbeGrid g; g.Init(d); Converge(g, w);
        float sum = 0, worst = 0; int n = 0, bad = 0;
        auto add = [&](Vec3 p, Vec3 nn) {
            const Vec3 eye{0, 1.6f, 0};   // so o que a camera ve: o recuo na direcao dela nao vale para pontos escondidos atras do caixote
            Ray r; r.origin = p + nn * 0.01f; r.dir = Normalize(eye - r.origin); r.tMax = Length(eye - r.origin);
            if (w.bvh.Occluded(r)) return;
            const float l = Lum(Seen(g, p, nn)); sum += l; worst = std::max(worst, l); ++n; if (l > 0.1f) ++bad; };
        for (float a = -3.95f; a < 4; a += 0.2f) for (float b = -3.95f; b < 4; b += 0.2f) {
            if (!(a > 2.1f && a < 3.5f && b > -3.9f && b < -2.5f)) add({a, 0, b}, {0, 1, 0});
            add({a, 4, b}, {0, -1, 0}); add({4, b * 0.5f + 2, a}, {-1, 0, 0}); add({a, b * 0.5f + 2, -4}, {0, 0, 1});
        }
        std::printf("  sala fechada, grade em (%.1f %.1f %.1f): media %.4f, pior ponto %.3f, acima de 0,1: %d de %d\n", o.x, o.y, o.z, sum / float(n), worst, bad, n);
        CHECK(sum / float(n) < 0.003f && bad * 200 < n);
    }
}

void TestColorBleed() {
    World w; w.Room(true, {0.8f, 0.05f, 0.05f}); w.Finish({0, 0, 0});
    w.lights.push_back({{0, 2, 0}, 12, {20, 20, 20}, 0, {0, -1, 0}, 0});
    ProbeGrid g; g.Init(Desc()); Converge(g, w);
    const Vec3 nearRed = Seen(g, {-3.5f, 0.05f, -2.5f}, {0, 1, 0}), away = Seen(g, {3.5f, 0.05f, -2.5f}, {0, 1, 0});
    std::printf("  parede vermelha: perto R/G %.2f | longe R/G %.2f\n", nearRed.x / nearRed.y, away.x / away.y);
    CHECK(nearRed.x > 1.25f * nearRed.y && nearRed.x / nearRed.y > away.x / away.y);
}

void TestLightsAndEmissive() {
    auto run = [](bool panel, bool light, bool wall, bool spotAway) {
        World w; w.Room(false);
        if (panel) w.Box({3.7f, 1, -1}, {3.8f, 3, 1}, {0, 0, 0}, {8, 8, 8});
        if (light) w.lights.push_back({{3, 2, 0}, 12, {20, 20, 20}, spotAway ? 10.f : 0.f, {1, 0, 0}, spotAway ? -9.f : 0.f});
        if (wall) w.Box({0.9f, 0, -4}, {1.1f, 4, 4}, {0.7f, 0.7f, 0.7f});   // divide a sala em duas
        w.Finish({0, 0, 0});
        ProbeGrid g; g.Init(Desc()); Converge(g, w);
        return Lum(Seen(g, {-2, 0.05f, 0}, {0, 1, 0}));
    };
    const float p = run(true, false, false, false), pw = run(true, false, true, false), l = run(false, true, false, false), lw = run(false, true, true, false), sp = run(false, true, false, true);
    std::printf("  painel emissivo %.4f, atras da divisoria %.4f | luz %.4f, atras da divisoria %.4f | spot virado para a parede %.4f\n", p, pw, l, lw, sp);
    CHECK(p > 0.05f && pw < 0.1f * p);
    CHECK(l > 0.05f && lw < 0.1f * l);
    CHECK(sp < l);
}

void TestStaticCostsNothing() {
    World w; w.Room(true); w.Finish({1, 1, 1});
    ProbeGrid g; g.Init(Desc()); Converge(g, w);
    const uint64_t rays = g.Stats().raysCast;
    const Vec3 before = g.Irradiance({0, 1, 0}, {0, 1, 0}), out{-6.5f, 2, 0}, outN{-1, 0, 0};   // fora o ceu domina; dentro um passo de 64 raios e quase so ruido
    const float beforeOut = Lum(g.Irradiance(out, outN));
    CHECK(g.Update(w.bvh, w.env) == 0 && g.Stats().raysCast == rays);
    const Vec3 after = g.Irradiance({0, 1, 0}, {0, 1, 0});
    CHECK(before.x == after.x && before.y == after.y && before.z == after.z);
    // A luz mudou: anda para o valor novo sem pular, e volta a parar.
    w.Finish({2, 2, 2}); g.Touch(4);
    CHECK(!g.IsConverged());
    g.Update(w.bvh, w.env);
    const float step = Lum(g.Irradiance(out, outN)) / beforeOut;
    Converge(g, w);
    const float full = Lum(g.Irradiance({0, 1, 0}, {0, 1, 0})) / Lum(before);
    std::printf("  ceu 2x: depois de 1 passo %.2fx, no fim %.2fx\n", step, full);
    CHECK(step > 1.02f && step < 1.6f && full > 1.8f && full < 2.1f);
}

void TestRecenter() {
    World w; w.Room(true); w.Finish({1, 1, 1});
    ProbeGrid g; g.Init(Desc()); Converge(g, w);
    const Vec3 p{0.5f, 1.2f, 0.3f}, n{0, 1, 0}, before = g.Irradiance(p, n);
    const Vec3 o = g.Desc().origin;
    g.Recenter(o + Vec3{2, 0, -4});
    const Vec3 after = g.Irradiance(p, n);
    CHECK(std::fabs(before.x - after.x) < 1e-5f && g.InvalidCount() == 6u * (8 * 8 - 7 * 6));
    CHECK(g.Update(w.bvh, w.env, g.InvalidCount()) > 0 && g.InvalidCount() < 20);   // as novas passam na frente (algumas so se deslocam)
}

void TestInsideGeometry() {
    World w; w.Box({-3, -1, -3}, {3, 3, 3}, {0.5f, 0.5f, 0.5f}); w.Box({-30, -1.2f, -30}, {30, -1, 30}, {0.5f, 0.5f, 0.5f}); w.Finish({1, 1, 1});
    ProbeGrid g; g.Init(Desc()); Converge(g, w);
    const float top = Lum(g.Irradiance({0, 3.02f, 0}, {0, 1, 0}));
    ProbeGridDesc nd = Desc(); nd.classify = false;
    ProbeGrid h; h.Init(nd); Converge(h, w);
    const float topNo = Lum(h.Irradiance({0, 3.02f, 0}, {0, 1, 0}));
    std::printf("  topo de um bloco macico: %.3f com classificacao, %.3f sem (%u sondas desligadas)\n", top, topNo, g.DeadCount());
    CHECK(g.DeadCount() > 0 && h.DeadCount() == 0);
    CHECK(top > 0.9f && top < 1.05f && top >= topNo - 1e-3f);
}

void TestPack() {
    World w; w.Room(true, {0.8f, 0.1f, 0.1f}); w.Finish({0.6f, 0.7f, 1});
    ProbeGrid g; g.Init(Desc()); Converge(g, w);
    std::vector<uint32_t> buf; g.PackGpu(buf);
    CHECK(buf.size() == size_t(g.Count()) * kProbeGpuUints);
    uint32_t live = 0, dead = 0; double worst = 0;
    for (uint32_t i = 0; i < g.Count(); ++i) {
        const uint32_t* d = &buf[size_t(i) * kProbeGpuUints];
        if (d[0] & kProbeFlagDead) { ++dead; continue; }
        CHECK(d[0] & kProbeFlagValid);
        ++live;
        Ibl::Sh9 sh; float f[28];
        for (int k = 0; k < 14; ++k) { f[k * 2] = Half(d[2 + k] & 0xFFFFu); f[k * 2 + 1] = Half(d[2 + k] >> 16); }
        CHECK(f[27] == 1.0f);
        for (int k = 0; k < 9; ++k) {
            const float invW = (k == 0) ? 1.0f : (k <= 3 ? (1.0f / 0.90f) : (1.0f / 0.62f));
            sh.c[k] = {f[k * 3] * invW, f[k * 3 + 1] * invW, f[k * 3 + 2] * invW};
        }
        const Vec3 off{Half(d[0] >> 16), Half(d[1] & 0xFFFFu), Half(d[1] >> 16)};
        CHECK(Length(off) <= 0.45f * 2 + 1e-2f);
        // Em cima da propria sonda nao deslocada (descontado o recuo da superficie) o trilinear da peso so a ela.
        if (Length(off) < 1e-6f) worst = std::max(worst, double(std::fabs(Lum(Ibl::EvalSh(sh, {0, 1, 0})) - Lum(g.Irradiance(g.Position(i) - Vec3{0, g.Desc().surfaceBias, 0}, {0, 1, 0}, false)))));
    }
    std::printf("  pacote da GPU: %u sondas vivas, %u desligadas, maior diferenca %.5f\n", live, dead, worst);
    CHECK(live > 50 && dead == g.DeadCount() && worst < 2e-3);
}

// Sala com janela em varios alinhamentos: cantos internos nao podem escurecer perto de zero nem dar degrau na mesma parede.
void TestWindowCorners() {
    World w; w.Room(true); w.Finish({1, 1, 1});
    float worstRatio = 1.0f, worstStep = 1.0f;
    for (Vec3 o : {Vec3{-8, -4, -8}, Vec3{-7.2f, -3.4f, -7.2f}, Vec3{-7.5f, -3.5f, -7.5f}, Vec3{-6.6f, -2.8f, -6.6f}, Vec3{-7.9f, -3.9f, -7.9f}}) {
        ProbeGridDesc d = Desc(); d.origin = o; d.nx = d.nz = 9; d.ny = 7;
        ProbeGrid g; g.Init(d); Converge(g, w);
        for (float sz : {-1.0f, 1.0f}) {
            auto checkLine = [&](Vec3 refP, Vec3 n, const std::vector<Vec3>& pts) {
                const float ref = Lum(Seen(g, refP, n));
                CHECK(ref > 0.005f);
                float prev = ref;
                for (Vec3 p : pts) {
                    const float l = Lum(Seen(g, p, n));
                    worstRatio = std::min(worstRatio, l / std::max(ref, 1e-6f));
                    worstStep = std::max(worstStep, std::max(prev, l) / std::max(std::min(prev, l), 1e-6f));
                    CHECK(l >= 0.35f * ref);
                    CHECK(std::max(prev, l) <= 2.2f * std::max(std::min(prev, l), 1e-6f));
                    prev = l;
                }
            };
            checkLine({3.65f, 0.0f, 3.65f * sz}, {0, 1, 0},
                      {{3.75f, 0.0f, 3.75f * sz}, {3.85f, 0.0f, 3.85f * sz}, {3.92f, 0.0f, 3.92f * sz}, {3.97f, 0.0f, 3.97f * sz}, {3.995f, 0.0f, 3.995f * sz}});
            checkLine({4.0f, 0.35f, 3.65f * sz}, {-1, 0, 0},
                      {{4.0f, 0.25f, 3.75f * sz}, {4.0f, 0.15f, 3.85f * sz}, {4.0f, 0.08f, 3.92f * sz}, {4.0f, 0.03f, 3.97f * sz}, {4.0f, 0.01f, 3.99f * sz}});
            checkLine({3.65f, 0.35f, 4.0f * sz}, {0, 0, -sz},
                      {{3.75f, 0.25f, 4.0f * sz}, {3.85f, 0.15f, 4.0f * sz}, {3.92f, 0.08f, 4.0f * sz}, {3.97f, 0.03f, 4.0f * sz}, {3.99f, 0.01f, 4.0f * sz}});
            const float ref0 = Lum(Seen(g, {3.65f, 0.0f, 3.65f * sz}, {0, 1, 0}));
            const float noCam = Lum(g.Irradiance({3.995f, 0.0f, 3.995f * sz}, {0, 1, 0}));
            worstRatio = std::min(worstRatio, noCam / std::max(ref0, 1e-6f));
            CHECK(noCam >= 0.35f * ref0);
        }
    }
    std::printf("  cantos com janela: menor razao %.2f, maior degrau %.2fx\n", worstRatio, worstStep);

    // Cena real: sala 8x4x10 com janela deslocada, caixa colada na unica sonda interna do canto (4, 0, -5) e grade deslocada.
    World w2;
    const Vec3 wall{0.7f, 0.7f, 0.7f};
    w2.Box({-4.2f, -0.2f, -5.2f}, {4.2f, 0, 5.2f}, wall); w2.Box({-4.2f, 4, -5.2f}, {4.2f, 4.2f, 5.2f}, wall);
    w2.Box({-4.2f, 0, -5.2f}, {4.2f, 4, -5}, wall); w2.Box({-4.2f, 0, 5}, {4.2f, 4, 5.2f}, wall); w2.Box({4, 0, -5}, {4.2f, 4, 5}, wall);
    w2.Box({-4.2f, 0, -5}, {-4, 4, -2.4f}, wall); w2.Box({-4.2f, 0, -0.8f}, {-4, 4, 5}, wall);
    w2.Box({-4.2f, 0, -2.4f}, {-4, 1.2f, -0.8f}, wall); w2.Box({-4.2f, 3.0f, -2.4f}, {-4, 4, -0.8f}, wall);
    w2.Box({1.6f, 0, -3.8f}, {2.8f, 1.2f, -2.6f}, wall);
    w2.Finish({0.22f, 0.25f, 0.32f});
    w2.env.sunToLight = Normalize(Vec3{-0.83f, 0.53f, -0.15f}); w2.env.sunIrradiance = {4.0f, 3.6f, 2.8f};   // sol forte la fora: vazamento aparece
    ProbeGridDesc d2 = Desc();
    d2.origin = {-7.2f, -3.4f, -7.2f};
    ProbeGrid g2; g2.Init(d2); Converge(g2, w2);

    float minR = 1e9f, maxR = 0.0f, maxS = 1.0f;
    Vec3 minP{}, maxP{}, stepP{};
    const float d12 = 1.2f * 0.70710678f;
    auto checkPatch = [&](Vec3 eye, Vec3 refP, Vec3 n, Vec3 base, Vec3 du, Vec3 dv) {
        const float ref = Lum(Seen(g2, refP, n, eye));
        CHECK(ref > 0.005f);
        float lum[21][21]{};
        for (int i = 0; i <= 20; ++i) {
            for (int j = 0; j <= 20; ++j) {
                const Vec3 p = base + du * (0.02f + 0.05f * float(i)) + dv * (0.02f + 0.05f * float(j));   // fora da aresta exata, comum a tres paredes
                const float l = Lum(Seen(g2, p, n, eye));
                lum[i][j] = l;
                const float r = l / std::max(ref, 1e-6f);
                if (r < minR) { minR = r; minP = p; }
                if (r > maxR) { maxR = r; maxP = p; }
                CHECK(l >= 0.35f * ref && l <= 2.5f * ref);
                if (i > 0) {
                    const float s = std::max(l, lum[i - 1][j]) / std::max(std::min(l, lum[i - 1][j]), 1e-6f);
                    if (s > maxS) { maxS = s; stepP = p; }
                    CHECK(s <= 1.25f);
                }
                if (j > 0) {
                    const float s = std::max(l, lum[i][j - 1]) / std::max(std::min(l, lum[i][j - 1]), 1e-6f);
                    if (s > maxS) { maxS = s; stepP = p; }
                    CHECK(s <= 1.25f);
                }
            }
        }
    };
    for (const Vec3 eye : {Vec3{0, 1.6f, 0}, Vec3{1.9f, 1.7f, 4.6f}, Vec3{-3, 1.7f, 4}}) {   // o recuo na direcao da camera muda quem enxerga o canto
        checkPatch(eye, {4.0f - d12, 0.0f, -5.0f + d12}, {0, 1, 0}, {4.0f, 0.0f, -5.0f}, {-1, 0, 0}, {0, 0, 1});
        checkPatch(eye, {4.0f - d12, d12, -5.0f}, {0, 0, 1}, {4.0f, 0.0f, -5.0f}, {-1, 0, 0}, {0, 1, 0});
        checkPatch(eye, {4.0f, d12, -5.0f + d12}, {-1, 0, 0}, {4.0f, 0.0f, -5.0f}, {0, 1, 0}, {0, 0, 1});
    }
    std::printf("  canto com caixa: min %.2f em (%.2f %.2f %.2f), max %.2fx em (%.2f %.2f %.2f), degrau %.2fx em (%.2f %.2f %.2f)\n",
                minR, minP.x, minP.y, minP.z, maxR, maxP.x, maxP.y, maxP.z, maxS, stepP.x, stepP.y, stepP.z);
}

// Palavra k do pacote da sonda i, como float (SH em meia precisao a partir de [2]).
float ShWord(const std::vector<uint32_t>& b, uint32_t i, int k) {
    const uint32_t w = b[size_t(i) * kProbeGpuUints + 2 + size_t(k / 2)];
    return Half((k & 1) ? (w >> 16) : (w & 0xFFFFu));
}
bool IsDead(const std::vector<uint32_t>& b, uint32_t i) { return (b[size_t(i) * kProbeGpuUints] & kProbeFlagDead) != 0; }

// Histerese temporal da publicacao: alpha pelo tempo, primeira vez direto, depois anda uma fracao do caminho e para.
void TestSmooth() {
    const float a = ProbeGrid::SmoothAlpha(0.4f, 0.18f);
    CHECK(a > 0.85f && a < 0.93f && ProbeGrid::SmoothAlpha(0.0f, 0.18f) == 0.0f && ProbeGrid::SmoothAlpha(100.0f, 0.18f) > 0.999f);
    CHECK(std::fabs((1.0f - ProbeGrid::SmoothAlpha(0.1f, 0.18f)) * (1.0f - ProbeGrid::SmoothAlpha(0.1f, 0.18f)) - (1.0f - ProbeGrid::SmoothAlpha(0.2f, 0.18f))) < 1e-5f);   // taxa de publicacao nao muda a curva

    World w; w.Room(true); w.Finish({1, 1, 1});
    ProbeGrid g; g.Init(Desc()); Converge(g, w);
    std::vector<uint32_t> before, mid, target;
    CHECK(g.PackGpuSmooth(before, 0.5f));    // primeira vez com dt padrao: birthWeight inicia suave (< 1)
    for (int k = 0; k < 20 && g.PackGpuSmooth(before, 0.5f); ++k) {}
    CHECK(!g.PackGpuSmooth(before, 0.5f));   // birthWeight convergiu para 1
    g.PackGpu(target);
    for (uint32_t i = 0; i < g.Count(); ++i) if (!IsDead(target, i)) CHECK(ShWord(before, i, 0) == ShWord(target, i, 0));
    w.Finish({3, 3, 3}); g.Touch(0); Converge(g, w);
    g.PackGpu(target);
    CHECK(g.PackGpuSmooth(mid, 0.5f));   // ainda anda
    int moved = 0;
    for (uint32_t i = 0; i < g.Count(); ++i) {
        if (IsDead(target, i)) continue;
        const float va = ShWord(before, i, 0), vc = ShWord(target, i, 0), vb = ShWord(mid, i, 0);
        CHECK(std::fabs(vb - 0.5f * (va + vc)) <= 0.01f * (1.0f + std::fabs(vc)));
        if (std::fabs(vc - va) > 0.1f) ++moved;
    }
    CHECK(moved > 10);
    for (int k = 0; k < 40 && g.PackGpuSmooth(mid, 0.5f); ++k) {}
    CHECK(!g.PackGpuSmooth(mid, 0.5f));
}

// Rolagem de 1 celula: sondas que ficam levam o valor mostrado junto; a borda nova nasce com o da vizinha.
void TestScrollKeepsValues() {
    World w; w.Room(true); w.Finish({1, 1, 1});
    ProbeGrid g; g.Init(Desc()); Converge(g, w);
    std::vector<uint32_t> a, b;
    g.PackGpuSmooth(a, 1.0f);
    const Vec3 o = g.Desc().origin;
    g.Recenter(o + Vec3{2, 0, 0});   // spacing 2 = 1 celula em x
    g.PackGpuSmooth(b, 1.0f);
    const uint32_t nx = g.Desc().nx, ny = g.Desc().ny, nz = g.Desc().nz;
    int kept = 0, seeded = 0;
    for (uint32_t z = 0; z < nz; ++z) for (uint32_t y = 0; y < ny; ++y) for (uint32_t x = 0; x < nx; ++x) {
        const uint32_t dst = x + nx * (y + ny * z);
        const uint32_t src = std::min(x + 1, nx - 1) + nx * (y + ny * z);
        if (IsDead(a, src)) continue;
        for (int k = 0; k < 27; k += 5) CHECK(ShWord(b, dst, k) == ShWord(a, src, k));
        if (x + 1 < nx) ++kept; else { ++seeded; CHECK(b[size_t(dst) * kProbeGpuUints] & kProbeFlagValid); CHECK(Half(b[size_t(dst) * kProbeGpuUints + 15] >> 16) == 0.0f); }   // borda nova ja aparece, sem buraco e birthWeight = 0
    }
    CHECK(kept > 100 && seeded > 10);
}

// Superficie de um lado so: sonda atras do plano e desligada, e a que se afasta da parede anda so para a frente, nunca atravessa.
void TestOneSidedNeverCrossed() {
    World w;
    w.Quad({-30, 0.9f, -30}, {-30, 0.9f, 30}, {30, 0.9f, 30}, {30, 0.9f, -30}, {0.5f, 0.5f, 0.5f});   // normal +y
    w.Finish({1, 1, 1});
    ProbeGrid g; g.Init(Desc()); Converge(g, w);   // sondas em y = -3, -1, 1, 3...
    std::vector<uint32_t> buf; g.PackGpu(buf);
    int relocatedUp = 0, alive = 0;
    for (uint32_t i = 0; i < g.Count(); ++i) {
        const float y0 = g.Position(i).y, offY = Half(buf[size_t(i) * kProbeGpuUints + 1] & 0xFFFFu);
        if (y0 < 0.9f) { CHECK(IsDead(buf, i)); continue; }   // atras do plano: peso zero, nao empurrada para a frente
        CHECK(!IsDead(buf, i));
        CHECK(y0 + offY > 0.9f);   // nunca cruza
        ++alive;
        if (offY > 0.2f) ++relocatedUp;
    }
    CHECK(alive > 0 && relocatedUp > 0);
    // Ponto na frente do plano: nenhuma sonda de tras entra na conta.
    CHECK(Lum(g.Irradiance({0, 0.95f, 0}, {0, 1, 0})) > 0.5f);
}

// Sonda atras do plano da superficie (ponto, normal) pesa zero; na frente, um.
void TestPlaneWeight() {
    const Vec3 p{0, 0, 0}, n{0, 1, 0};
    CHECK(ProbeGrid::PlaneWeight({0, -1, 0}, p, n, 2.0f) == 0.0f);
    CHECK(ProbeGrid::PlaneWeight({3, -0.3f, 1}, p, n, 2.0f) == 0.0f);
    CHECK(ProbeGrid::PlaneWeight({0, 1, 0}, p, n, 2.0f) == 1.0f);
    CHECK(std::fabs(ProbeGrid::PlaneWeight({0, 0, 0}, p, n, 2.0f) - 0.5f) < 1e-6f);
}

}  // namespace

int main() {
    TestOpenSky(); TestRooms(); TestAnyAlignment(); TestColorBleed(); TestLightsAndEmissive(); TestStaticCostsNothing(); TestRecenter(); TestInsideGeometry(); TestPack(); TestWindowCorners();
    TestSmooth(); TestScrollKeepsValues(); TestOneSidedNeverCrossed(); TestPlaneWeight();
    std::printf(g_failures ? "Testes da grade de sondas: %d falha(s).\n" : "Testes da grade de sondas: todos passaram.\n", g_failures);
    return g_failures ? 1 : 0;
}
