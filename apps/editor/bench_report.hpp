// Relatorio do modo --bench (ECS, instancias, voxel, terreno, nuvens, crowd). A coleta quadro a quadro continua em
// main.cpp; aqui ficam os dados da janela medida (BenchRun) e a impressao "ECS bench: ..." que as medicoes leem.
// Separar isto tira ~90 linhas do loop principal e deixa o formato do relatorio num lugar so.
#pragma once

#include "editor_state.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

// Soma das fases de fisica sobre a janela medida (ms e contadores somados nos passos de cada quadro).
struct BenchPhysSum {
  double integrate = 0, prepare = 0, broad = 0, narrow = 0, solver = 0, ccd = 0, finish = 0;
  double steps = 0, awake = 0, pairs = 0, contacts = 0;
  int stepLimitFrames = 0;
};

// Dados coletados pelo loop principal durante a janela medida. main.cpp preenche e chama printBenchReport.
struct BenchRun {
  std::string what;                                 // descricao da cena ("50000 spheres", "3 voxel chunks"...)
  std::vector<double> ms;                           // tempo de cada quadro medido, em ms (ordem de medicao)
  std::array<double, static_cast<size_t>(editor::Zone::Count)> zoneMs{};   // soma por zona de CPU
  std::map<std::string, std::pair<double, int>> gpuZones; // zona de GPU -> (soma em ms, quadros)
  BenchPhysSum phys;                                // soma das fases de fisica
  Newtoon::PhysicsWorld::Stats physStart{}, physEnd{};  // estado da fisica no inicio e no fim da janela
  int spawnFrames = 0;                              // quadros de nascimento (fora da janela)
  Uint64 spawnStartNs = 0, spawnEndNs = 0;          // tempo do nascimento
  int warmup = 0;                                   // quadros de aquecimento descartados
  double dt = 0.0;                                  // passo fixo de jogo (0 = tempo real)
  int frames = 0;                                   // quadros totais do laco
  uint64_t uploadStart = 0;                         // uploads do BatchCB no primeiro quadro medido
  int renderW = 0, renderH = 0;                     // resolucao da vista Game por quadro (0 = render desligado)
  bool orbit = false;                               // camera em orbita (--bench-camera orbit)
  long long fxBench = 0;                            // particulas v2 de --fx-bench (0 = nao usado)
  double minMs = 0, cpuWorkAvgMs = 0, cpuWorkMaxMs = 0;
  std::uint64_t gpuDrawCalls = 0, sceneObjectsDrawn = 0, warnings = 0, errors = 0;
  double ramMB = 0, vramUsedMB = 0, vramBudgetMB = 0;
  bool vramOk = false;
};

// Imprime o relatorio completo da janela medida. Formato estavel: as linhas "ECS bench:" sao lidas por scripts de medicao.
inline void printBenchReport(const BenchRun& r, editor::Editor& ed) {
  if (r.ms.empty()) return;
  // Estatisticas da janela: media, percentis, desvio e picos.
  std::vector<double> s = r.ms;
  std::sort(s.begin(), s.end());
  const double nf = static_cast<double>(s.size());
  double sum = 0; for (double v : s) sum += v;
  const double meanMs = sum / nf;
  double varSum = 0;
  const double p50 = s[s.size() / 2];
  size_t spikes2x = 0, over16ms = 0;
  for (double v : s) {
    const double d = v - meanMs;
    varSum += d * d;
    if (v > p50 * 2.0) ++spikes2x;
    if (v > 16.667) ++over16ms;
  }
  const double jitterStdMs = std::sqrt(varSum / nf);
  const double p99 = s[std::min(s.size() - 1, s.size() * 99 / 100)];

  std::printf("ECS bench: %s, %zu bodies, %zu frames\n", r.what.c_str(), ed.play.ents.size(), s.size());
  if (r.renderW > 0) std::printf("ECS bench: render %dx%d (Game view each frame), camera %s, aa %s, api %s\n", r.renderW, r.renderH, r.orbit ? "orbit" : "fixed", ed.aaMode == 1 ? "fxaa" : "off", ed.apiStatus.c_str());
  else std::printf("ECS bench: render off (headless without panels draws nothing; use --bench-render WxH)\n");
  std::printf("ECS bench: spawn %d frames, %.0f ms; warm-up %d frames; occlusion %s; game dt %s\n", r.spawnFrames,
              static_cast<double>(r.spawnEndNs - r.spawnStartNs) / 1e6, r.warmup, ed.occlusionModeUsed,
              r.dt > 0.0 ? (std::to_string(r.dt) + " s fixed").c_str() : "real time");
  std::printf("ECS bench: avg %.2f ms (%.1f fps), p50 %.2f ms, p95 %.2f ms, p99 %.2f ms (1%% low %.1f fps), max %.2f ms\n", meanMs, 1000.0 * nf / sum,
              p50, s[s.size() * 95 / 100], p99, p99 > 0 ? 1000.0 / p99 : 0.0, s.back());
  std::printf("ECS bench: stability: jitter stddev %.2f ms, p99/p50 %.2fx, spikes (>2x p50) %zu, frames >16.67ms %zu/%zu\n",
              jitterStdMs, p50 > 0.0 ? p99 / p50 : 1.0, spikes2x, over16ms, s.size());
  std::printf("ECS bench: zones, avg ms (indented zones are inside the zone above them; do not add them up)\n");
  for (int z = 0; z < static_cast<int>(editor::Zone::Count); ++z) std::printf("ECS bench:   %-40s %7.2f ms\n", editor::zoneName(static_cast<editor::Zone>(z)), r.zoneMs[static_cast<size_t>(z)] / nf);
  // Fisica: fases (ms por quadro, somando os passos) e estado no inicio/fim da janela. Contadores somam os passos do quadro.
  const BenchPhysSum& ph = r.phys;
  std::printf("ECS bench: physics phases, avg ms/frame: integrate %.2f, prepare %.2f, broadphase %.2f, narrowphase %.2f, solver %.2f, ccd %.2f, finish %.2f\n",
              ph.integrate / nf, ph.prepare / nf, ph.broad / nf, ph.narrow / nf, ph.solver / nf, ph.ccd / nf, ph.finish / nf);
  const double ns = ph.steps > 0 ? ph.steps : 1.0;
  const double physMs = ph.integrate + ph.prepare + ph.broad + ph.narrow + ph.solver + ph.ccd + ph.finish;
  std::printf("ECS bench: physics steps: %.0f in %zu frames (%.2f per frame), %.2f ms per step; frames over the step limit %d\n",
              ph.steps, s.size(), ph.steps / nf, physMs / ns, ph.stepLimitFrames);
  std::printf("ECS bench: physics per step, avg: awake %.0f, pairs %.0f, contacts %.0f\n",
              ph.awake / ns, ph.pairs / ns, ph.contacts / ns);
  const auto& pe = r.physEnd;
  const auto& ps0 = r.physStart;
  std::printf("ECS bench: physics start -> end: steps %d -> %d, awake %d -> %d, pairs %d -> %d, contacts %d -> %d, colors %d -> %d, largest bucket %d -> %d\n",
              ps0.steps, pe.steps, ps0.awake, pe.awake, ps0.pairs, pe.pairs, ps0.contacts, pe.contacts,
              ps0.colorsUsed, pe.colorsUsed, ps0.largestColorBucket, pe.largestColorBucket);
  tool::u32 lodv[tool::render::kEmMaxLods] = {}, vis = 0;
  auto& sc = ed.gpu.entityScene();
  const bool haveLod = ed.emStore_ && ed.gpu.entityManagerUsedLastFrame() && sc.culledThisFrame() && sc.readLodCounts(lodv, vis);
  const tool::u32 emProxies = ed.emStore_ ? ed.emStore_->stats().proxies : 0u;
  const tool::u32 gpuCulled = (haveLod && emProxies > vis) ? (emProxies - vis) : 0u;
  if (haveLod)
    std::printf("ECS bench:   last frame: %llu draws, %llu triangles, %llu culled (gpu %u)\n", static_cast<unsigned long long>(ed.prof.last.draws), static_cast<unsigned long long>(ed.prof.last.tris), static_cast<unsigned long long>(ed.prof.last.culled), gpuCulled);
  else
    std::printf("ECS bench:   last frame: %llu draws, %llu triangles, %llu culled\n", static_cast<unsigned long long>(ed.prof.last.draws), static_cast<unsigned long long>(ed.prof.last.tris), static_cast<unsigned long long>(ed.prof.last.culled));
  // Draws por view e por passe no ultimo quadro (mesmo dado do painel Profiler): mostra de onde vem o total de draws.
  for (std::size_t vi = 0; vi < ed.renderFrameStats.views.size(); ++vi) {
    const tool::render::RenderViewStats& v = ed.renderFrameStats.views[vi];
    if (!v.valid) continue;
    std::printf("ECS bench:   view %s: %llu backend draws, %llu pipeline switches, %llu buffer uploads\n",
                tool::render::renderViewName(static_cast<tool::render::RenderViewId>(vi)),
                static_cast<unsigned long long>(v.backendDrawCalls), static_cast<unsigned long long>(v.backendPipelineSwitches),
                static_cast<unsigned long long>(v.backendBufferUploads));
    for (std::size_t p = 0; p < tool::render::kRenderPassCount; ++p) {
      const tool::render::PassStats& ps = v.passes[p];
      if (ps.drawCalls == 0) continue;
      std::printf("ECS bench:     pass %-22s %llu draws, %llu instances\n", tool::render::renderPassName(static_cast<tool::render::RenderPassId>(p)),
                  static_cast<unsigned long long>(ps.drawCalls), static_cast<unsigned long long>(ps.instances));
    }
  }
  if (r.fxBench > 0) { size_t fxAlive = 0; for (auto& [k, rt] : ed.fxRt) fxAlive += ed.fxRuntimeAlive(rt);
    std::printf("ECS bench:   particles v2: %zu alive, %llu quads submitted last view, render %s, pass available %s, drawn on GPU last frame %u\n", fxAlive,
                static_cast<unsigned long long>(ed.fxQuadsLast), ed.fxRender ? "on" : "off", ed.gpu.particlesAvailable() ? "yes" : "no", ed.gpu.particlesDrawn()); }
  // Zonas de tempo de GPU (so com TOOL_GPU_TIMERS=1): media por zona sobre os quadros medidos. Nao imprime nada se desligado.
  if (!r.gpuZones.empty()) {
    std::printf("ECS bench: GPU zones, avg ms (occ_depth + hiz + occlusion = oclusao GPU; cull = frustum)\n");
    for (const auto& z : r.gpuZones) std::printf("ECS bench:   gpu %-14s %7.3f ms\n", z.first.c_str(), z.second.first / std::max(1, z.second.second));
  }
  std::printf("ECS bench:   occlusion mode %s (requested %s, reason %s), GPU occlusion ran last frame: %s\n", ed.occlusionModeUsed, ed.sceneInfo.render.occlusionMode.c_str(), ed.occlusionOffReason(), ed.gpu.gpuOcclusionUsedLastFrame() ? "yes" : "no");
  // Culling GPU: instancias visiveis segundo a GPU (readback sincrono, so aqui) x visiveis pelo frustum da CPU do renderer.
  { tool::u32 gpuVis = 0;
    if (ed.gpu.gpuCullUsedLastFrame() && ed.gpu.readGpuVisibleCount(gpuVis))
      std::printf("ECS bench:   GPU frustum culling: ON, visible on GPU %u, visible by CPU frustum (same list) %u, editor frustum on GPU %s\n", gpuVis, ed.gpu.cpuVisibleOpaque(), ed.gpuFrustumActive ? "yes" : "no");
    else
      std::printf("ECS bench:   GPU frustum culling: OFF (CPU path)\n"); }
  // Memoria ao fim da medicao: working set e memoria PRIVADA (pico do processo), mais o tamanho dos componentes.
  std::printf("ECS bench:   RAM working set %.0f MB, private peak %.0f MB, sizeof(MeshRenderer) %zu B, sizeof(Transform) %zu B\n", editor::processMemoryMB(), editor::processPrivatePeakMB(), sizeof(editor::MeshRenderer), sizeof(editor::Transform));
  // Versao por API: reconstrucoes do cache de matrizes e falhas de cache de worldMat() em toda a execucao (de ~%d quadros) e versoes finais.
  std::printf("ECS bench:   world-matrix cache: %llu updates (%llu incremental, %llu matrices recomputed incrementally), %u misses in %d frames; versions tf %llu par %llu mr %llu struct %llu\n",
              ed.worldMatRebuilds_, ed.worldMatIncremental_, ed.worldMatIncRecomputed_, ed.worldMatMisses_.load(), r.frames, static_cast<unsigned long long>(ed.scene.world().epochOf<editor::Transform>()),
              static_cast<unsigned long long>(ed.scene.world().epochOf<editor::Parent>()), static_cast<unsigned long long>(ed.scene.world().epochOf<editor::MeshRenderer>()),
              static_cast<unsigned long long>(ed.scene.world().structuralEpoch()));
  std::printf("ECS bench:   world-matrix incremental gave up: Transform-bulk %llu, Parent-bulk %llu, entity-bulk %llu, too-many %llu, budget %llu\n", ed.wmFail_[0], ed.wmFail_[1], ed.wmFail_[2], ed.wmFail_[3], ed.wmFail_[4]);
  std::printf("ECS bench:   gpu-motion: requested %s, live %s, persistent objects %u in %u batches, builds %llu (scene writes %llu, %.1f MB last), per-frame CPU->GPU bytes %llu, CPU-drawn list %zu\n",
              ed.gpuMotion ? "yes" : "no", ed.gpuMotionLive_ ? "yes" : "no", ed.gpu.persistentCount(), ed.gpu.persistentBatches(), ed.gpuMotionBuilds_,
              static_cast<unsigned long long>(ed.gpu.persistentBuilds()), static_cast<double>(ed.gpu.persistentBuildBytes()) / (1024.0 * 1024.0),
              static_cast<unsigned long long>(ed.gpu.persistentFrameBytes()), ed.gpuCpuList_.size());
  // Entity Manager (docs/planos/40): estado da sincronizacao CPU (por versao) e o que a GPU recebeu/desenhou no ultimo quadro.
  { const tool::render::EntityManager* emp = ed.emStore_.get();
    const auto& ess = ed.emSync_;
    if (emp) {
      const tool::render::EmStats est = emp->stats();
      std::printf("ECS bench:   entity-manager: requested %s, live %s, proxies %u, groups %u, meshes %u, materials %u, cpu-list %zu, shadow-list %zu\n", ed.emWantedByUser() ? "yes" : "no", ed.emLive_ ? "yes" : "no",
                  est.proxies, est.groups, est.meshes, est.materials, ed.emCpuList_.size(), ed.emShadowList_.size());
      std::printf("ECS bench:   entity-manager: CPU sync %llu runs (added %llu, removed %llu, moved %llu, refreshed %llu), last %.2f ms, total %.1f ms (scan %.1f, apply %.1f, MeshRenderer-hash scans %llu; without hash: %llu syncs, scan %.1f, apply %.1f); incremental syncs %llu (%llu candidates), full syncs %llu; EM rebuilds %llu, dirty full %llu, dirty xform %llu\n",
                  static_cast<unsigned long long>(ess.syncs), static_cast<unsigned long long>(ess.added), static_cast<unsigned long long>(ess.removed), static_cast<unsigned long long>(ess.moved),
                  static_cast<unsigned long long>(ess.refreshed), ess.lastMs, ess.totalMs, ess.scanMs, ess.applyMs, static_cast<unsigned long long>(ess.mrDirtySyncs), static_cast<unsigned long long>(ess.cleanSyncs), ess.cleanScanMs, ess.cleanApplyMs, static_cast<unsigned long long>(ess.incSyncs), static_cast<unsigned long long>(ess.candidates), static_cast<unsigned long long>(ess.fullSyncs), static_cast<unsigned long long>(est.rebuilds), static_cast<unsigned long long>(est.updatesFull), static_cast<unsigned long long>(est.updatesXform));
      std::printf("ECS bench:   entity-manager GPU: last frame upload %llu B (full %u, xform %u, bulk %s), indirect draws %u, drawn instances %u, gpu-culled %u (LOD0 %u, LOD1 %u, LOD2 %u)%s\n",
                  static_cast<unsigned long long>(sc.bytesLast()), sc.fullLast(), sc.xformLast(), sc.bulkLast() ? "yes" : "no", ed.gpu.entityDraws(), vis, gpuCulled, lodv[0], lodv[1], lodv[2], haveLod ? "" : " [not read]");
    } else std::printf("ECS bench:   entity-manager: not created (requested %s)\n", ed.emWantedByUser() ? "yes" : "no");
  }
  { size_t renderables = 0;
    ed.scene.world().each<editor::MeshRenderer, editor::Transform>([&](tool::Entity e, editor::MeshRenderer&, editor::Transform&) { if (!ed.scene.world().has<editor::Inactive>(e)) ++renderables; });
    std::printf("ECS bench:   renderable entities: %zu\n", renderables); }
  // Log para verificacao automatica: uploads do BatchCB por quadro e estado do culling de clusters.
  const double uploadsPerFrame = s.size() > 1 ? static_cast<double>(ed.gpu.batchCbUploads() - r.uploadStart) / static_cast<double>(s.size() - 1) : 0.0;
  std::printf("ECS bench:   BatchCB uploads/frame %.1f (total %llu)\n", uploadsPerFrame, static_cast<unsigned long long>(ed.gpu.batchCbUploads()));
  LightPrism::ClusterStats cs;
  if (ed.gpu.clusters() && ed.gpu.clusters()->ReadbackStats(cs) && cs.valid)
    std::printf("ECS bench:   clusters requested %llu / max %u, overflow %s\n", static_cast<unsigned long long>(cs.requestedIndices), cs.maxIndices, cs.overflow ? "sim" : "nao");
  else
    std::printf("ECS bench:   clusters sem dados (modo CPU imediato ou GPU ainda nao terminou)\n");
  double gpuZoneTotalMs = 0.0;
  for (const auto& z : r.gpuZones) gpuZoneTotalMs += z.second.first / std::max(1, z.second.second);
  char vramBuf[64];
  if (r.vramOk) std::snprintf(vramBuf, sizeof vramBuf, "%.0f / %.0f MB", r.vramUsedMB, r.vramBudgetMB);
  else std::snprintf(vramBuf, sizeof vramBuf, "N/A");
  std::printf("ECS bench: telemetry: fps %.1f, avg/min/p99/max %.2f / %.2f / %.2f / %.2f ms, jitter %.2f ms\n",
              meanMs > 0.0 ? 1000.0 / meanMs : 0.0, meanMs, r.minMs, p99, s.back(), jitterStdMs);
  std::printf("ECS bench: telemetry: cpu work avg/max %.2f / %.2f ms, gpu zone total %.3f ms, gpu draw calls %llu, scene objects drawn %llu\n",
              r.cpuWorkAvgMs, r.cpuWorkMaxMs, gpuZoneTotalMs,
              static_cast<unsigned long long>(r.gpuDrawCalls), static_cast<unsigned long long>(r.sceneObjectsDrawn));
  std::printf("ECS bench: telemetry: RAM %.0f MB, VRAM %s, warnings %llu, errors %llu\n",
              r.ramMB, vramBuf, static_cast<unsigned long long>(r.warnings), static_cast<unsigned long long>(r.errors));
}
