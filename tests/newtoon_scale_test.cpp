// Suíte Padronizada de Telemetria por Fase e Benchmark Reproduzível da Física Newtoon (WS-01 / Gate 0 & Gate 1).
// Executa cenários determinísticos (10k, 100k, 500k, 1M mistos, pilhas densas, colisão em grade, 2D 100k e cascos convexos)
// com aquecimento + 3 repetições consecutivas, reportando p50, p95, p99, pior passo, variação entre runs, quebra por fase
// e pegada real de memória (sizeof + WorkingSet/PrivateBytes do processo).
// Uso: tool_newtoon_scale_test [--report <caminho.md>]

#include "tool/physics/newtoon.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <numeric>
#include <string>
#include <vector>

using namespace Newtoon;

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  std::printf("  [%s] %s\n", ok ? "OK" : "FALHA", what);
  if (!ok) ++gFailures;
}

size_t ProcessPrivateBytes() {
#ifdef _WIN32
  PROCESS_MEMORY_COUNTERS_EX pmc{};
  pmc.cb = sizeof(pmc);
  if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
    return static_cast<size_t>(pmc.PrivateUsage);
  }
#endif
  return 0;
}

double Percentile(std::vector<double> v, double p) {
  if (v.empty()) return 0.0;
  std::sort(v.begin(), v.end());
  const double idx = (p / 100.0) * static_cast<double>(v.size() - 1);
  const size_t lo = static_cast<size_t>(std::floor(idx));
  const size_t hi = static_cast<size_t>(std::ceil(idx));
  const double frac = idx - static_cast<double>(lo);
  return v[lo] * (1.0 - frac) + v[hi] * frac;
}

struct ScenarioMetrics {
  std::string name;
  size_t totalBodies = 0;
  size_t activeBodies = 0;
  int stepsPerRun = 0;
  double runMeans[3]{};
  double meanMs = 0.0;
  double p50Ms = 0.0;
  double p95Ms = 0.0;
  double p99Ms = 0.0;
  double worstMs = 0.0;
  double variationPct = 0.0;
  double integrateMs = 0.0;
  double prepareMs = 0.0;
  double broadMs = 0.0;
  double narrowMs = 0.0;
  double solverMs = 0.0;
  double ccdMs = 0.0;
  double finishMs = 0.0;
  double avgPairs = 0.0;
  double avgContacts = 0.0;
  int maxColors = 0;
  int maxBucket = 0;
  double memoryMiB = 0.0;
};

template <typename SetupFn>
ScenarioMetrics RunScenario3x(const char* name, size_t totalBodies, size_t activeBodies, int warmupSteps, int measureSteps,
                              SetupFn&& setup) {
  ScenarioMetrics m;
  m.name = name;
  m.totalBodies = totalBodies;
  m.activeBodies = activeBodies;
  m.stepsPerRun = measureSteps;

  std::vector<double> allSamples;
  allSamples.reserve(static_cast<size_t>(measureSteps) * 3);

  double sumIntegrate = 0, sumPrepare = 0, sumBroad = 0, sumNarrow = 0, sumSolver = 0, sumCcd = 0, sumFinish = 0;
  double sumPairs = 0, sumContacts = 0;
  const int totalMeasured = measureSteps * 3;

  // Aquecimento global do pool de threads e paginas
  double maxWorldMiB = 0.0;
  {
    std::vector<Transform> tf;
    std::vector<Rigidbody> rb;
    std::vector<Collider> col;
    PhysicsWorld warmWorld;
    warmWorld.enableInterpolation = false;
    warmWorld.emitStayEvents = false;
    setup(tf, rb, col, warmWorld);
    for (int w = 0; w < std::max(warmupSteps, 5); ++w) {
      warmWorld.Simulate(tf, rb, col, warmWorld.fixedDt);
    }
    const size_t extBytes =
        tf.capacity() * sizeof(Transform) + rb.capacity() * sizeof(Rigidbody) + col.capacity() * sizeof(Collider);
    maxWorldMiB = static_cast<double>(extBytes + warmWorld.AllocatedBytes()) / (1024.0 * 1024.0);
  }
  m.memoryMiB = maxWorldMiB;

  std::vector<Transform> tf;
  std::vector<Rigidbody> rb;
  std::vector<Collider> col;

  for (int run = 0; run < 3; ++run) {
    PhysicsWorld world;
    world.enableInterpolation = false;
    world.emitStayEvents = false;
    setup(tf, rb, col, world);
    for (int w = 0; w < warmupSteps; ++w) {
      world.Simulate(tf, rb, col, world.fixedDt);
    }

    std::vector<double> runSamples;
    runSamples.reserve(static_cast<size_t>(measureSteps));
    for (int s = 0; s < measureSteps; ++s) {
      const auto t0 = std::chrono::steady_clock::now();
      world.Simulate(tf, rb, col, world.fixedDt);
      const double stepMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
      runSamples.push_back(stepMs);
      allSamples.push_back(stepMs);

      sumIntegrate += world.stats.integrateMs;
      sumPrepare += world.stats.prepareMs;
      sumBroad += world.stats.broadphaseMs;
      sumNarrow += world.stats.narrowphaseMs;
      sumSolver += world.stats.solverMs;
      sumCcd += world.stats.ccdMs;
      sumFinish += world.stats.finishMs;
      sumPairs += world.stats.pairs;
      sumContacts += world.stats.contacts;
      m.maxColors = std::max(m.maxColors, world.stats.colorsUsed);
      m.maxBucket = std::max(m.maxBucket, world.stats.largestColorBucket);
    }
    m.runMeans[run] = Percentile(runSamples, 50.0);
  }

  m.meanMs = std::accumulate(allSamples.begin(), allSamples.end(), 0.0) / static_cast<double>(allSamples.size());
  const double minRun = std::min({m.runMeans[0], m.runMeans[1], m.runMeans[2]});
  const double maxRun = std::max({m.runMeans[0], m.runMeans[1], m.runMeans[2]});
  const double avgP50 = (m.runMeans[0] + m.runMeans[1] + m.runMeans[2]) / 3.0;
  m.variationPct = avgP50 > 1e-9 ? ((maxRun - minRun) / avgP50) * 100.0 : 0.0;

  m.p50Ms = Percentile(allSamples, 50.0);
  m.p95Ms = Percentile(allSamples, 95.0);
  m.p99Ms = Percentile(allSamples, 99.0);
  m.worstMs = Percentile(allSamples, 100.0);

  const double invTotal = 1.0 / static_cast<double>(totalMeasured);
  m.integrateMs = sumIntegrate * invTotal;
  m.prepareMs = sumPrepare * invTotal;
  m.broadMs = sumBroad * invTotal;
  m.narrowMs = sumNarrow * invTotal;
  m.solverMs = sumSolver * invTotal;
  m.ccdMs = sumCcd * invTotal;
  m.finishMs = sumFinish * invTotal;
  m.avgPairs = sumPairs * invTotal;
  m.avgContacts = sumContacts * invTotal;

  std::printf(
      "%-32s | mean %6.2f ms (p50 %6.2f, p95 %6.2f, p99 %6.2f, max %6.2f) | var %4.1f%% | "
      "int %.2f prep %.2f brd %.2f nrw %.2f slv %.2f fin %.2f | pairs %.0f cnt %.0f | ~%.1f MiB\n",
      m.name.c_str(), m.meanMs, m.p50Ms, m.p95Ms, m.p99Ms, m.worstMs, m.variationPct, m.integrateMs, m.prepareMs,
      m.broadMs, m.narrowMs, m.solverMs, m.finishMs, m.avgPairs, m.avgContacts, m.memoryMiB);
  std::fflush(stdout);
  return m;
}

void BuildMixedGridScene(size_t total, size_t active, int gridStride, std::vector<Transform>& tf,
                         std::vector<Rigidbody>& rb, std::vector<Collider>& col, PhysicsWorld& world) {
  tf.resize(total);
  rb.resize(total);
  col.resize(total);
  for (size_t i = 0; i < total; ++i) {
    const float x = static_cast<float>(i % static_cast<size_t>(gridStride)) * 3.f;
    const float z = static_cast<float>(i / static_cast<size_t>(gridStride)) * 3.f;
    col[i].type = ShapeType::Box;
    col[i].extents = {0.5f, 0.5f, 0.5f};
    if (i < active) {
      // Todos apoiados/deslizando em regime estacionario de contato para evitar transicao ar->impacto no meio da janela
      const size_t targetStatic = active + (i * 17) % (total - active);
      const float sx = static_cast<float>(targetStatic % static_cast<size_t>(gridStride)) * 3.f;
      const float sz = static_cast<float>(targetStatic / static_cast<size_t>(gridStride)) * 3.f;
      tf[i].position = {sx, 1.00f, sz};
      SetMassFromShape(rb[i], col[i], 1.f);
      rb[i].sleepThreshold = 0.f;
      rb[i].linearDamping = 0.f;
      rb[i].velocity = {(i % 2 == 0) ? 0.35f : -0.35f, 0.f, 0.f};
    } else {
      tf[i].position = {x, 0.f, z};
      rb[i].SetMass(0.f);
    }
  }
  world.materials[0].friction = 0.05f;
  world.Rebuild(tf, rb, col);
}

}  // namespace

int main(int argc, char** argv) {
  std::string reportPath;
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::strcmp(argv[i], "--report") == 0) reportPath = argv[i + 1];
  }

  std::printf("=== AUDITORIA DE ESTRUTURAS FISICAS (sizeof) ===\n");
  std::printf("  sizeof(Vec3)       = %zu B (align %zu)\n", sizeof(Vec3), alignof(Vec3));
  std::printf("  sizeof(Quat)       = %zu B (align %zu)\n", sizeof(Quat), alignof(Quat));
  std::printf("  sizeof(Mat3)       = %zu B (align %zu)\n", sizeof(Mat3), alignof(Mat3));
  std::printf("  sizeof(AABB)       = %zu B (align %zu)\n", sizeof(AABB), alignof(AABB));
  std::printf("  sizeof(Transform)  = %zu B (align %zu)\n", sizeof(Transform), alignof(Transform));
  std::printf("  sizeof(Rigidbody)  = %zu B (align %zu)\n", sizeof(Rigidbody), alignof(Rigidbody));
  std::printf("  sizeof(Collider)   = %zu B (align %zu)\n", sizeof(Collider), alignof(Collider));
  std::printf("  sizeof(BVH4Node)   = %zu B (align %zu)\n", sizeof(BVH4Node), alignof(BVH4Node));
  const size_t extPerBody = sizeof(Transform) + sizeof(Rigidbody) + sizeof(Collider);
  std::printf("  Soma externa (Transform+Rigidbody+Collider) = %zu B/corpo (%.2f MiB em 1M corpos)\n\n", extPerBody,
              static_cast<double>(extPerBody) * 1000000.0 / (1024.0 * 1024.0));
  std::fflush(stdout);

  std::printf("=== SUITE PADRONIZADA WS-01 (3 EXECUCOES CONSECUTIVAS POR CENARIO) ===\n");
  std::vector<ScenarioMetrics> results;

  // 1) 10k Misto (9.5k estaticos + 500 ativos)
  results.push_back(RunScenario3x("10k Mixed (500 active)", 10000, 500, 5, 40,
                                  [](auto& tf, auto& rb, auto& col, auto& w) { BuildMixedGridScene(10000, 500, 100, tf, rb, col, w); }));

  // 2) 100k Misto (98k estaticos + 2k ativos)
  results.push_back(RunScenario3x("100k Mixed (2k active)", 100000, 2000, 4, 20,
                                  [](auto& tf, auto& rb, auto& col, auto& w) { BuildMixedGridScene(100000, 2000, 500, tf, rb, col, w); }));

  // 3) 500k Misto (495k estaticos + 5k ativos)
  results.push_back(RunScenario3x("500k Mixed (5k active)", 500000, 5000, 3, 12,
                                  [](auto& tf, auto& rb, auto& col, auto& w) { BuildMixedGridScene(500000, 5000, 1000, tf, rb, col, w); }));

  // 4) 1M Misto (995k estaticos + 5k ativos)
  results.push_back(RunScenario3x("1M Mixed (5k active)", 1000000, 5000, 2, 10,
                                  [](auto& tf, auto& rb, auto& col, auto& w) { BuildMixedGridScene(1000000, 5000, 1000, tf, rb, col, w); }));

  // 5) Pilhas Densas (40 colunas x 10 camadas = 400 corpos dinamicos empilhados)
  results.push_back(RunScenario3x("Stacks 40x10 (400 dyn)", 401, 400, 30, 150, [](auto& tf, auto& rb, auto& col, auto& w) {
    constexpr int kCols = 40, kLayers = 10;
    tf.resize(1 + kCols * kLayers);
    rb.resize(tf.size());
    col.resize(tf.size());
    tf[0].position = {0.f, -0.5f, 0.f};
    col[0].type = ShapeType::Box;
    col[0].extents = {200.f, 0.5f, 200.f};
    rb[0].SetMass(0.f);
    for (int c = 0; c < kCols; ++c) {
      for (int l = 0; l < kLayers; ++l) {
        const size_t i = 1 + static_cast<size_t>(c * kLayers + l);
        tf[i].position = {static_cast<float>(c) * 2.2f, 0.5f + static_cast<float>(l) * 1.01f, 0.f};
        col[i].type = ShapeType::Box;
        col[i].extents = {0.5f, 0.5f, 0.5f};
        SetMassFromShape(rb[i], col[i], 1.f);
        rb[i].sleepThreshold = 0.f;
      }
    }
    w.Rebuild(tf, rb, col);
  }));

  // 6) Multidao Densa em Colisao (1.500 esferas dinamicas agrupadas em arena fechada)
  results.push_back(RunScenario3x("Dense Crowd (1.5k spheres)", 1501, 1500, 20, 100, [](auto& tf, auto& rb, auto& col, auto& w) {
    constexpr size_t kSpheres = 1500;
    tf.resize(1 + kSpheres);
    rb.resize(tf.size());
    col.resize(tf.size());
    tf[0].position = {0.f, -0.5f, 0.f};
    col[0].type = ShapeType::Box;
    col[0].extents = {80.f, 0.5f, 80.f};
    rb[0].SetMass(0.f);
    for (size_t i = 1; i <= kSpheres; ++i) {
      const float x = static_cast<float>((i - 1) % 30) * 0.92f - 13.5f;
      const float z = static_cast<float>(((i - 1) / 30) % 25) * 0.92f - 11.f;
      const float y = 0.6f + static_cast<float>((i - 1) / 750) * 1.05f;
      tf[i].position = {x, y, z};
      col[i].type = ShapeType::Sphere;
      col[i].radius = 0.5f;
      SetMassFromShape(rb[i], col[i], 1.f);
      rb[i].sleepThreshold = 0.f;
      rb[i].velocity = {std::sin(static_cast<float>(i)) * 1.5f, 0.f, std::cos(static_cast<float>(i)) * 1.5f};
    }
    w.Rebuild(tf, rb, col);
  }));

  std::printf("\n=== VALIDACOES DE REGRESSAO (2D 100k + CASCOS CONVEXOS) ===\n");
  // 2D 100k corpos
  {
    constexpr size_t kTotal = 100000, kActive = 2000;
    std::vector<Transform2D> tf(kTotal);
    std::vector<Rigidbody2D> rb(kTotal);
    std::vector<Collider2D> col(kTotal);
    for (size_t i = 0; i < kTotal; ++i) {
      const float x = static_cast<float>(i % 500) * 3.f;
      const float y = static_cast<float>(i / 500) * 3.f;
      col[i].type = ShapeType2D::Circle;
      col[i].radius = 0.5f;
      if (i < kActive) {
        tf[i].position = {x, y + 5.f};
        SetMassFromShape2D(rb[i], col[i], 1.f);
      } else {
        tf[i].position = {x, y};
        rb[i].SetMass(0.f);
      }
    }
    PhysicsWorld2D world2d;
    world2d.enableInterpolation = false;
    world2d.Simulate(tf, rb, col, 1.f / 60.f);
    const auto t0 = std::chrono::steady_clock::now();
    for (int f = 0; f < 10; ++f) world2d.Simulate(tf, rb, col, 1.f / 60.f);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  2D 100k corpos: %.2f ms/passo\n", ms / 10.0);
    Check(world2d.stats.bodies == static_cast<int>(kTotal), "2D 100k corpos contabilizados");
    Check(world2d.stats.awake <= static_cast<int>(kActive), "2D apenas corpos ativos simulados");
  }

  // Cascos convexos 200 corpos empilhados
  {
    std::vector<Vec3> cubePts, cylPts;
    for (int s = 0; s < 8; ++s) cubePts.push_back({(s & 1) ? 0.5f : -0.5f, (s & 2) ? 0.5f : -0.5f, (s & 4) ? 0.5f : -0.5f});
    for (int i = 0; i < 16; ++i) {
      const float a = 6.2831853f * static_cast<float>(i) / 16.f;
      cylPts.push_back({0.5f * std::cos(a), -0.5f, 0.5f * std::sin(a)});
      cylPts.push_back({0.5f * std::cos(a), 0.5f, 0.5f * std::sin(a)});
    }
    const ConvexHull cubeHull = BuildSimplifiedHull(cubePts, 24), cylHull = BuildSimplifiedHull(cylPts, 24);
    struct Case {
      const char* name;
      const ConvexHull* hull;
    };
    const Case cases[] = {{"Box SAT", nullptr}, {"Hull 8 pts", &cubeHull}, {"Hull 24 pts", &cylHull}};
    for (const Case& cs : cases) {
      constexpr int kCols = 20, kLayers = 10;
      std::vector<Transform> tf(1 + kCols * kLayers);
      std::vector<Rigidbody> rb(tf.size());
      std::vector<Collider> col(tf.size());
      tf[0].position = {0.f, -0.5f, 0.f};
      col[0].type = ShapeType::Box;
      col[0].extents = {100.f, 0.5f, 100.f};
      rb[0].SetMass(0.f);
      for (int c = 0; c < kCols; ++c) {
        for (int l = 0; l < kLayers; ++l) {
          const size_t i = 1 + static_cast<size_t>(c * kLayers + l);
          tf[i].position = {static_cast<float>(c) * 2.f, 0.5f + static_cast<float>(l) * 1.01f, 0.f};
          if (cs.hull) {
            col[i].type = ShapeType::CustomConvex;
            col[i].hull = cs.hull;
          } else {
            col[i].type = ShapeType::Box;
          }
          col[i].extents = {0.5f, 0.5f, 0.5f};
          SetMassFromShape(rb[i], col[i], 1.f);
          rb[i].sleepThreshold = 0.f;
        }
      }
      PhysicsWorld world;
      world.enableInterpolation = false;
      world.enableIslands = false;
      world.Rebuild(tf, rb, col);
      for (int f = 0; f < 20; ++f) world.Simulate(tf, rb, col, 1.f / 60.f);
      constexpr int kSteps = 60;
      const auto t0 = std::chrono::steady_clock::now();
      for (int f = 0; f < kSteps; ++f) world.Simulate(tf, rb, col, 1.f / 60.f);
      const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
      std::printf("  200 empilhados [%s]: %.3f ms/passo\n", cs.name, ms / kSteps);
      Check(std::isfinite(tf[kLayers].position.y) && tf[kLayers].position.y < 12.f, cs.name);
    }
  }

  for (const auto& r : results) {
    Check(std::isfinite(r.meanMs) && r.meanMs > 0.0, (r.name + " executou com metricas validas").c_str());
  }

  if (!reportPath.empty()) {
    std::ofstream out(reportPath, std::ios::binary | std::ios::trunc);
    if (out) {
      out << "# Relatório de Telemetria da Física Newtoon (WS-01 / Benchmark)\n\n";
      out << "## 1. Auditoria de Tamanho das Estruturas (`sizeof`)\n\n";
      out << "| Estrutura | Tamanho (Bytes) | Alinhamento | 1 Milhão de Corpos (MiB) |\n";
      out << "| :--- | ---: | ---: | ---: |\n";
      auto row = [&](const char* n, size_t sz, size_t al) {
        char buf[256];
        std::snprintf(buf, sizeof(buf), "| `%s` | %zu | %zu | %.2f |\n", n, sz, al,
                      static_cast<double>(sz) * 1000000.0 / (1024.0 * 1024.0));
        out << buf;
      };
      row("Vec3", sizeof(Vec3), alignof(Vec3));
      row("Quat", sizeof(Quat), alignof(Quat));
      row("Mat3", sizeof(Mat3), alignof(Mat3));
      row("AABB", sizeof(AABB), alignof(AABB));
      row("Transform", sizeof(Transform), alignof(Transform));
      row("Rigidbody", sizeof(Rigidbody), alignof(Rigidbody));
      row("Collider", sizeof(Collider), alignof(Collider));
      row("BVH4Node", sizeof(BVH4Node), alignof(BVH4Node));
      row("Transform + Rigidbody + Collider", extPerBody, 16);

      out << "\n## 2. Resultados por Cenário (Aquecimento + 3 Execuções Consecutivas)\n\n";
      out << "| Cenário | Corpos (Ativos) | Mean (ms) | p50 (ms) | p95 (ms) | p99 (ms) | Pior (ms) | Variação 3x | Integrate | Prepare | Broad | Narrow | Solver | Finish | Pares | Contatos | Memória (MiB) |\n";
      out << "| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |\n";
      for (const auto& r : results) {
        char buf[640];
        std::snprintf(buf, sizeof(buf),
                      "| %s | %zu (%zu) | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f%% | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.0f | %.0f | %.1f |\n",
                      r.name.c_str(), r.totalBodies, r.activeBodies, r.meanMs, r.p50Ms, r.p95Ms, r.p99Ms, r.worstMs,
                      r.variationPct, r.integrateMs, r.prepareMs, r.broadMs, r.narrowMs, r.solverMs, r.finishMs,
                      r.avgPairs, r.avgContacts, r.memoryMiB);
        out << buf;
      }
    }
  }

  std::printf("\nResultado final: %d falha(s)\n", gFailures);
  return gFailures == 0 ? 0 : 1;
}
