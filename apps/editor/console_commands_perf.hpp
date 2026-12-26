// ToolEngine Editor - tipos e formatadores puros de telemetria/benchmark do ConsoleHost.
#pragma once

#include "console_commands_helpers.hpp"
#include "perf_stats.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace editor::console_perf {

// Contadores do RT de dois niveis e do caminho plano (fallback TOOL_RT_FLAT), em delta (snapshot) ou acumulados (profiler.stats).
struct RtCnt {
  std::uint32_t blas = 0, tlasB = 0, tlasR = 0, bvhB = 0, bvhR = 0;
  std::uint32_t tlasSah = 0, tlasStruct = 0;   // motivo do rebuild de TLAS (auditoria P0)
  std::uint32_t structCollects = 0, structReason = 255;   // coletas estruturais completas e a ultima chave que as disparou (diagnostico do stutter)
  std::size_t inst = 0;
  bool valid = false, twoLevel = false, flat = false;
};

struct BenchTel {
  std::uint64_t gpuDraws = 0, sceneObjectsDrawn = 0;
  double ramMB = 0, vramMB = 0;
  bool vramOk = false;
  std::size_t warnings = 0, errors = 0;
};

struct Snap {
  std::size_t frames = 0;
  double presFlushMs = 0, presSwapMs = 0, presWaitMs = 0, gpuIdleMs = 0, presFinishMs = 0, presZoneMs = 0;
  double fps = 0, avgMs = 0, p99Ms = 0, workMs = 0, gpuMs = 0, gpuFrameMs = 0, draws = 0, objs = 0, culled = 0, culledOcc = 0, vramMB = 0;
  bool gpuOk = false, vramOk = false;
  std::size_t rtTris = 0;
  std::string extraJson, extraText;   // RT de dois niveis, CSM e fisica (benchExtra)
  std::vector<perf_stats::ZoneStat> cpuTop;
  std::vector<std::pair<std::string, double>> gpuTop;
};

// Fragmento JSON sem chaves, comeca com virgula.
inline std::string rtFrag(const RtCnt& c) {
  return ",\"blasBuilds\":" + std::to_string(c.blas) + ",\"tlasBuilds\":" + std::to_string(c.tlasB) + ",\"tlasRefits\":" + std::to_string(c.tlasR) +
         ",\"bvhBuilds\":" + std::to_string(c.bvhB) + ",\"bvhRefits\":" + std::to_string(c.bvhR) + ",\"rtInst\":" + std::to_string(c.inst) +
         ",\"tlasBuildSah\":" + std::to_string(c.tlasSah) + ",\"tlasBuildStruct\":" + std::to_string(c.tlasStruct) +
         ",\"rtStructCollects\":" + std::to_string(c.structCollects) + ",\"rtStructReason\":" + std::to_string(c.structReason) +
         ",\"rt2Valid\":" + (c.valid ? "true" : "false") + ",\"rtTwoLevel\":" + (c.twoLevel ? "true" : "false") + ",\"rtFlat\":" + (c.flat ? "true" : "false");
}

inline std::string csmFrag(double r, double u, double d) {
  return ",\"csmRendered\":" + console_detail::jn(r, 2) + ",\"csmReused\":" + console_detail::jn(u, 2) + ",\"csmDeferred\":" + console_detail::jn(d, 2);
}

// Fisica em Play: passos por quadro, esticamento medio do passo, tempo simulado / tempo real (1.0 = tempo real, <1 = camera lenta), quadros no limite de passos.
inline std::string physFrag(bool playing, double steps, double stretch, double simRatio, double limit) {
  if (!playing) return ",\"physSteps\":null,\"physStretch\":null,\"physSimRatio\":null,\"physLimit\":null";
  return ",\"physSteps\":" + console_detail::jn(steps, 2) + ",\"physStretch\":" + console_detail::jn(stretch, 2) + ",\"physSimRatio\":" + console_detail::jn(simRatio, 3) + ",\"physLimit\":" + console_detail::jn(limit, 0);
}

inline std::string benchJson(const perf_stats::Summary& s, const std::vector<perf_stats::ZoneStat>& top, bool gpuOn, double gpuMs, std::size_t sceneDrawn, std::size_t gameDrawn, const std::string& passes, std::uint32_t bvhBuilds, std::uint32_t bvhRefits, std::uint32_t uploadsSkipped, const BenchTel& tel, const std::string& extra = std::string()) {
  std::string j = "{\"frames\":" + std::to_string(s.frames) + ",\"fps\":" + console_detail::jn(s.fps, 2) +
                  ",\"avgMs\":" + console_detail::jn(s.avgMs) + ",\"minMs\":" + console_detail::jn(s.minMs) + ",\"p50Ms\":" + console_detail::jn(s.p50Ms) + ",\"p95Ms\":" + console_detail::jn(s.p95Ms) +
                  ",\"p99Ms\":" + console_detail::jn(s.p99Ms) + ",\"maxMs\":" + console_detail::jn(s.maxMs) + ",\"stddevMs\":" + console_detail::jn(s.stddevMs) +
                  ",\"over25\":" + std::to_string(s.over25) + ",\"over33\":" + std::to_string(s.over33) +
                  ",\"cpuWorkAvgMs\":" + console_detail::jn(s.workAvgMs) + ",\"cpuWorkMaxMs\":" + console_detail::jn(s.workMaxMs) +
                  ",\"waitAvgMs\":" + console_detail::jn(s.waitAvgMs) + ",\"presentAvgMs\":" + console_detail::jn(s.presentAvgMs) +
                  ",\"gpuMs\":" + (gpuOn ? console_detail::jn(gpuMs) : std::string("null")) +
                  ",\"gpuDraws\":" + std::to_string(tel.gpuDraws) + ",\"sceneObjectsDrawn\":" + std::to_string(tel.sceneObjectsDrawn) +
                  ",\"ramMB\":" + console_detail::jn(tel.ramMB, 1) + ",\"vramMB\":" + (tel.vramOk ? console_detail::jn(tel.vramMB, 1) : std::string("null")) +
                  ",\"warnings\":" + std::to_string(tel.warnings) + ",\"errors\":" + std::to_string(tel.errors) +
                  ",\"sceneDrawnFrames\":" + std::to_string(sceneDrawn) + ",\"gameDrawnFrames\":" + std::to_string(gameDrawn) +
                  ",\"rtBvhBuilds\":" + std::to_string(bvhBuilds) + ",\"rtBvhRefits\":" + std::to_string(bvhRefits) + ",\"viewUploadsSkipped\":" + std::to_string(uploadsSkipped) + extra + ",\"topZones\":[";
  for (std::size_t i = 0; i < top.size(); ++i)
    j += std::string(i ? "," : "") + "{\"name\":" + console_detail::q(top[i].name) + ",\"avgMs\":" + console_detail::jn(top[i].avgMs) + ",\"maxMs\":" + console_detail::jn(top[i].maxMs) + "}";
  return j + "],\"passes\":" + passes + "}";
}

inline std::string benchText(const perf_stats::Summary& s, std::size_t sceneDrawn, std::size_t gameDrawn, const BenchTel& tel) {
  char vram[32];
  if (tel.vramOk) std::snprintf(vram, sizeof vram, "%.0f MB", tel.vramMB);
  else std::snprintf(vram, sizeof vram, "N/A");
  char b[512];
  std::snprintf(b, sizeof b,
                "bench: %zu quadros, %.1f fps, avg %.2f ms, min %.2f, p50 %.2f, p95 %.2f, p99 %.2f, max %.2f, desvio %.2f, >25ms %zu, >33ms %zu, cpu work %.2f ms, gpu draws %llu, objs %llu, RAM %.0f MB, VRAM %s, warnings %zu, errors %zu, vistas desenhadas: Scene %zu, Game %zu",
                s.frames, s.fps, s.avgMs, s.minMs, s.p50Ms, s.p95Ms, s.p99Ms, s.maxMs, s.stddevMs, s.over25, s.over33, s.workAvgMs,
                static_cast<unsigned long long>(tel.gpuDraws), static_cast<unsigned long long>(tel.sceneObjectsDrawn),
                tel.ramMB, vram, tel.warnings, tel.errors, sceneDrawn, gameDrawn);
  return b;
}

inline std::string snapText(const Snap& n) {
  char b[400];
  std::snprintf(b, sizeof b, "snapshot: %zu quadros, %.1f fps, avg %.2f ms, p99 %.2f ms, cpu work %.2f ms, gpu %s\ndraw calls %.0f, objetos desenhados %.0f, culled CPU %.0f (frustum %.0f, oclusao %.0f), RT BVH tris %zu, VRAM ",
                n.frames, n.fps, n.avgMs, n.p99Ms, n.workMs, n.gpuOk ? (console_detail::jn(n.gpuMs, 2) + " ms").c_str() : "n/a", n.draws, n.objs, n.culled, n.culled - n.culledOcc, n.culledOcc, n.rtTris);
  std::string t = b;
  t += n.vramOk ? console_detail::jn(n.vramMB, 0) + " MB" : std::string("N/A");
  if (n.gpuOk && n.gpuFrameMs > 0) { std::snprintf(b, sizeof b, "\ngpu quadro inteiro %.2f ms, soma das zonas %.2f ms, cobertura %.1f%%", n.gpuFrameMs, n.gpuMs, 100.0 * n.gpuMs / n.gpuFrameMs); t += b; }
  std::snprintf(b, sizeof b, "\npresent: flush %.2f ms, swap %.2f ms, espera de fence %.2f ms, fim de quadro %.2f ms, resto da zona Present (fora do RHI) %.2f ms, GPU ociosa entre quadros %.2f ms", n.presFlushMs, n.presSwapMs, n.presWaitMs, n.presFinishMs, n.presZoneMs - n.presFlushMs - n.presSwapMs - n.presWaitMs - n.presFinishMs, n.gpuIdleMs); t += b;
  t += "\ncpu top:";
  for (const auto& z : n.cpuTop) t += " " + z.name + "=" + console_detail::jn(z.avgMs, 2);
  t += "\ngpu top:";
  if (!n.gpuOk) t += " indisponivel (backend sem timestamps)";
  for (const auto& z : n.gpuTop) t += " " + z.first + "=" + console_detail::jn(z.second, 2);
  t += "\n" + n.extraText;
  return t;
}

inline std::string snapJson(const Snap& n) {
  std::string j = "{\"frames\":" + std::to_string(n.frames) + ",\"fps\":" + console_detail::jn(n.fps, 2) + ",\"avgMs\":" + console_detail::jn(n.avgMs) + ",\"p99Ms\":" + console_detail::jn(n.p99Ms) + ",\"cpuWorkMs\":" + console_detail::jn(n.workMs) +
                  ",\"gpuMs\":" + (n.gpuOk ? console_detail::jn(n.gpuMs) : std::string("null")) + ",\"gpuFrameMs\":" + (n.gpuOk ? console_detail::jn(n.gpuFrameMs) : std::string("null")) + ",\"gpuCoverage\":" + (n.gpuOk && n.gpuFrameMs > 0 ? console_detail::jn(n.gpuMs / n.gpuFrameMs) : std::string("null")) + ",\"presentFlushMs\":" + console_detail::jn(n.presFlushMs) + ",\"presentSwapMs\":" + console_detail::jn(n.presSwapMs) + ",\"presentFenceMs\":" + console_detail::jn(n.presWaitMs) + ",\"presentFinishMs\":" + console_detail::jn(n.presFinishMs) + ",\"presentZoneMs\":" + console_detail::jn(n.presZoneMs) + ",\"gpuIdleMs\":" + console_detail::jn(n.gpuIdleMs) + ",\"drawCalls\":" + console_detail::jn(n.draws, 1) + ",\"objectsDrawn\":" + console_detail::jn(n.objs, 1) + ",\"culledCpu\":" + console_detail::jn(n.culled, 1) +
                  ",\"culledFrustum\":" + console_detail::jn(n.culled - n.culledOcc, 1) + ",\"culledOcclusion\":" + console_detail::jn(n.culledOcc, 1) + ",\"rtBvhTris\":" + std::to_string(n.rtTris) + n.extraJson +
                  ",\"vramMB\":" + (n.vramOk ? console_detail::jn(n.vramMB, 1) : std::string("null")) + ",\"cpuTop\":[";
  for (std::size_t i = 0; i < n.cpuTop.size(); ++i) j += std::string(i ? "," : "") + "{\"name\":" + console_detail::q(n.cpuTop[i].name) + ",\"avgMs\":" + console_detail::jn(n.cpuTop[i].avgMs) + "}";
  j += "],\"gpuTop\":[";
  for (std::size_t i = 0; i < n.gpuTop.size(); ++i) j += std::string(i ? "," : "") + "{\"name\":" + console_detail::q(n.gpuTop[i].first) + ",\"avgMs\":" + console_detail::jn(n.gpuTop[i].second) + "}";
  return j + "]}";
}

}  // namespace editor::console_perf
