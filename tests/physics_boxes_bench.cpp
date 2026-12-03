// Benchmark de N caixas caindo sobre o chao (fase 0 do doc 50).
// Mede o tempo de PhysicsWorld::Simulate por passo fixo (1/60 s), corpos acordados no fim e um hash do
// estado final (para checar determinismo entre execucoes). Use em build Release.
// Uso: tool_physics_boxes_bench [N] [passos]   (padrao: N=1000, 600 passos)
#include "tool/physics/newtoon.hpp"
#include "tool/physics/newtoon_modules.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace Newtoon;

int main(int argc, char** argv) {
  const size_t n = argc > 1 ? static_cast<size_t>(std::atol(argv[1])) : 1000u;
  const int steps = argc > 2 ? std::atoi(argv[2]) : 600;

  std::vector<Transform> t;
  std::vector<Rigidbody> r;
  std::vector<Collider> c;
  PhysicsWorld w;
  // Terceiro argumento: iteracoes do solver (padrao 10). Usado para medir o efeito de reduzir iteracoes (doc 51, 9.2).
  if (argc > 3) w.solverIterations = std::atoi(argv[3]);

  // Chao estatico grande.
  {
    Transform tr;
    tr.position = {0.f, -0.5f, 0.f};
    Collider co;
    co.type = ShapeType::Box;
    co.extents = {400.f, 0.5f, 400.f};
    Rigidbody rb;
    SetMassFromShape(rb, co, 0.f);
    t.push_back(tr);
    c.push_back(co);
    r.push_back(rb);
  }
  // Caixas em grade de 20 colunas, espacadas 1,1 m, comecando a 2 m de altura (caem e empilham).
  for (size_t i = 0; i < n; ++i) {
    Transform tr;
    const float col = static_cast<float>(i % 20u);
    const float row = static_cast<float>(i / 20u);
    tr.position = {col * 1.1f - 10.f, 2.f + row * 1.1f, 0.f};
    Collider co;
    co.type = ShapeType::Box;
    co.extents = {0.5f, 0.5f, 0.5f};
    Rigidbody rb;
    SetMassFromShape(rb, co, 1.f);
    t.push_back(tr);
    c.push_back(co);
    r.push_back(rb);
  }

  // Aquecimento: 30 passos fora da medicao.
  for (int i = 0; i < 30; ++i) w.Simulate(t, r, c, 1.f / 60.f);

  std::vector<double> ms;
  ms.reserve(static_cast<size_t>(steps));
  // Soma por fase (ms) das estatisticas internas do PhysicsWorld, para ver onde o tempo vai.
  double sumIntegrate = 0, sumBroad = 0, sumNarrow = 0, sumSolver = 0, sumCcd = 0, sumFinish = 0;
  double sumBuild = 0, sumPre = 0, sumWarm = 0, sumIter = 0, sumPost = 0;
  double sumSetup = 0, sumSmall = 0, sumHBatch = 0, sumAoSoA = 0, sumFlush = 0, sumColor = 0;
  for (int i = 0; i < steps; ++i) {
    const auto t0 = std::chrono::steady_clock::now();
    w.Simulate(t, r, c, 1.f / 60.f);
    const auto t1 = std::chrono::steady_clock::now();
    ms.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
    sumIntegrate += w.stats.integrateMs; sumBroad += w.stats.broadphaseMs; sumNarrow += w.stats.narrowphaseMs;
    sumSolver += w.stats.solverMs; sumCcd += w.stats.ccdMs; sumFinish += w.stats.finishMs;
    sumBuild += w.stats.solverBuildMs; sumPre += w.stats.solverPreMs; sumWarm += w.stats.solverWarmMs;
    sumIter += w.stats.solverIterMs; sumPost += w.stats.solverPostMs;
    sumSetup += w.stats.hybridSetupMs; sumSmall += w.stats.hybridSmallMs; sumHBatch += w.stats.hybridBatchMs;
    sumAoSoA += w.stats.hybridAoSoAMs; sumFlush += w.stats.hybridFlushMs; sumColor += w.stats.hybridColorMs;
  }

  // Estatisticas de tempo: media, p95 e pior passo.
  double sum = 0.0;
  for (double v : ms) sum += v;
  std::vector<double> sorted = ms;
  std::sort(sorted.begin(), sorted.end());
  const double mean = sum / static_cast<double>(ms.size());
  const double p95 = sorted[static_cast<size_t>(0.95 * (sorted.size() - 1))];
  const double worst = sorted.back();

  // Hash do estado final (posicoes arredondadas a 1e-4 m) para comparar execucoes.
  uint64_t hash = 1469598103934665603ull;
  for (size_t i = 0; i < t.size(); ++i) {
    const int64_t q[3] = {static_cast<int64_t>(std::llround(t[i].position.x * 1e4f)),
                          static_cast<int64_t>(std::llround(t[i].position.y * 1e4f)),
                          static_cast<int64_t>(std::llround(t[i].position.z * 1e4f))};
    for (int64_t v : q) {
      hash ^= static_cast<uint64_t>(v);
      hash *= 1099511628211ull;
    }
  }

  std::printf("N=%zu caixas, %d passos, Release\n", n, steps);
  std::printf("Simulate: media %.3f ms | p95 %.3f ms | pior %.3f ms\n", mean, p95, worst);
  const double denom = static_cast<double>(steps);
  std::printf("Fases (media/passo, ms): integra %.3f | broad %.3f | narrow %.3f | solver %.3f | ccd %.3f | fim %.3f\n", sumIntegrate / denom, sumBroad / denom, sumNarrow / denom, sumSolver / denom, sumCcd / denom, sumFinish / denom);
  std::printf("Sub-fases do solver (media/passo, ms): build %.3f | pre %.3f | warm %.3f | iter %.3f | pos-pass %.3f\n",
              sumBuild / denom, sumPre / denom, sumWarm / denom, sumIter / denom, sumPost / denom);
  std::printf("Overhead do hibrido (media/passo, ms): setup %.3f | ilhas pequenas %.3f | batches+cor %.3f | iteracoes AoSoA %.3f | flush %.3f\n",
              sumSetup / denom, sumSmall / denom, sumHBatch / denom, sumAoSoA / denom, sumFlush / denom);
  std::printf("  dentro de batches+cor: coloracao %.3f ms/passo\n", sumColor / denom);
  std::printf("Corpos acordados no fim: %d de %zu | pares ultimo passo: %d | contatos: %d\n", w.stats.awake, n,
              w.stats.pairs, w.stats.contacts);
  std::printf("Hash do estado final: %016llx\n", static_cast<unsigned long long>(hash));
  return 0;
}
