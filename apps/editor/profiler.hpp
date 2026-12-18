// ToolEngine Editor - coleta de dados do Profiler (tempo por zona, historico de quadros, contadores, memoria).
//
// Como usar no codigo:   { editor::ZoneTimer z(prof, editor::Zone::SceneRender); ...trabalho...; }
// O custo de medir e 2 leituras do relogio por zona (~50 ns): pode ficar sempre ligado.
// Estatisticas calculadas a cada quadro sobre a janela dos ultimos kHistory quadros (sem alocar memoria).
#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>

#include <cstdlib>
#include <string>

#include "spike_log.hpp"
#include "sysmon.hpp"

#if defined(_WIN32)
#ifndef PSAPI_VERSION
#define PSAPI_VERSION 2   // GetProcessMemoryInfo vem do kernel32 (nenhuma biblioteca extra para linkar)
#endif
#include <windows.h>
#include <psapi.h>
#endif

namespace editor {

enum class Zone : int {
  Events,
  Update,
  Hierarchy,
  SceneRender,
  ScenePrepare,
  CpuRender,
  GpuRender,
  GpuReadback,
  GameRender,
  PostFx,
  Sky,
  Ui,
  Present,
  Physics,
  // Subzonas (ficam no fim para nao mudar os numeros z0..z13 do CSV do bench). Cada uma esta DENTRO de outra zona:
  // nao some com a zona mae.
  ScenePrepLights,     // dentro de ScenePrepare: luzes, Light Prism e assinaturas das sombras
  ScenePrepOcclusion,  // dentro de ScenePrepare: rasterizacao do buffer de oclusao (CPU)
  DrawList,            // dentro de GpuRender ou CpuRender: material, LOD, culling por objeto e lista de desenho
  // Fases da fisica Newtoon (world.stats, soma dos passos do quadro): cada uma esta DENTRO de Physics.
  PhysicsIntegrate, PhysicsPrepare, PhysicsBroadphase, PhysicsNarrowphase, PhysicsSolver, PhysicsCCD, PhysicsFinish,
  RtBvh,               // dentro de GpuRender: montar/ajustar a BVH do Light Prism e enviar para a GPU
  LoopGap,             // nivel 1: topo do laco antes de beginFrame + fim do quadro (perf warnings, limite de fps), sem a espera ociosa
  AiTick,              // subzona: ticks da IA (World Builder) + TransformSync dentro de Editor::tick (doc 81)
  // Q-244: subzonas dentro de Update (mantidas no fim para preservar indices z0..z26 existentes).
  UpdateAudio,         // dentro de Update: atualizacao do audio / listeners
  UpdateJobs,          // dentro de Update: despacho e espera do pool de jobs
  UpdateComponents,    // dentro de Update: scripts, particulas e ferramentas por componente
  UpdateScene,         // dentro de Update: manutencao da cena, relogio, coleta do pool e imports
  Count
};
// Tempo do quadro fora de qualquer zona de nivel 1 (Events, Update, Hierarchy, SceneRender, GameRender, Ui, Present): e onde o
// travamento de 1,3 s do spikes.log se escondia (zonas somavam ~110 ms). `waitMs` (espera ociosa) tambem nao conta como trabalho.
// shortcut: as subzonas (PostFx, Sky, Physics...) ficam fora da soma por estarem dentro de uma zona de nivel 1; se alguma
// passar a rodar fora delas, o excesso aparece como "untracked" (aviso certo, so mais barulhento).
inline float untrackedMs(float frameMs, float waitMs, const float* zoneCur) {
  float tracked = 0.f;
  for (Zone z : {Zone::Events, Zone::Update, Zone::Hierarchy, Zone::SceneRender, Zone::GameRender, Zone::Ui, Zone::Present, Zone::LoopGap})
    tracked += zoneCur[static_cast<size_t>(z)];
  return spike_log::untracked(frameMs, waitMs, tracked);
}
inline const char* zoneName(Zone z) {
  static const char* n[] = {"Events + input", "Update (audio, pool)", "Panels (hierarchy, inspector...)", "Scene view render",
                            "Scene preparation (culling, shadows)", "CPU rasterization", "GPU render/submit", "GPU readback",
                            "Game view render", "Post-processing (FXAA, sharpen)", "Skybox (images)", "UI draw",
                            "Present (GPU / VSync)", "Physics simulation",
                            "  Scene prep > lights, shadow signature", "  Scene prep > occlusion buffer",
                            "  Render > culling + draw list",
                            "  Physics > integrate", "  Physics > prepare", "  Physics > broadphase", "  Physics > narrowphase",
                            "  Physics > solver", "  Physics > CCD", "  Physics > finish",
                            "  Render > ray tracing BVH",
                            "Loop gap (poll, perf warnings, pacing)",
                            "  Play > AI tick (+ transform sync)",
                            "  Update > audio",
                            "  Update > jobs",
                            "  Update > components",
                            "  Update > scene"};
  static_assert(sizeof(n) / sizeof(n[0]) == static_cast<size_t>(Zone::Count), "um nome por zona");
  return n[static_cast<int>(z)];
}

// Memoria residente do processo em MB (0 se a plataforma nao for suportada).
inline double processMemoryMB() {
#if defined(_WIN32)
  PROCESS_MEMORY_COUNTERS pmc{};
  if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc)) return static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
  return 0.0;
#elif defined(__linux__)
  long total = 0, resident = 0;
  if (FILE* f = std::fopen("/proc/self/statm", "r")) { if (std::fscanf(f, "%ld %ld", &total, &resident) != 2) resident = 0; std::fclose(f); }
  return static_cast<double>(resident) * 4096.0 / (1024.0 * 1024.0);
#else
  return 0.0;
#endif
}

// Pico de memoria PRIVADA do processo em MB (commit: PeakPagefileUsage no Windows; VmPeak/VmHWM no Linux). Melhor que o working set,
// que conta paginas compartilhadas/de driver. 0 se nao suportado.
inline double processPrivatePeakMB() {
#if defined(_WIN32)
  PROCESS_MEMORY_COUNTERS_EX pmc{};
  if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof pmc)) return static_cast<double>(pmc.PeakPagefileUsage) / (1024.0 * 1024.0);
  return 0.0;
#elif defined(__linux__)
  long kb = 0; char line[256];
  if (FILE* f = std::fopen("/proc/self/status", "r")) { while (std::fgets(line, sizeof line, f)) if (std::sscanf(line, "VmHWM: %ld kB", &kb) == 1) break; std::fclose(f); }
  return static_cast<double>(kb) / 1024.0;
#else
  return 0.0;
#endif
}

struct FrameCounters {            // zerados a cada quadro
  unsigned views = 0;             // quantas imagens 3D foram renderizadas (Scene + Game, 1 ou 2 cameras)
  unsigned long long pixels = 0;  // pixels renderizados
  unsigned long long tris = 0;    // triangulos enviados ao renderizador
  unsigned long long shadowTris = 0;
  unsigned draws = 0;             // objetos desenhados
  unsigned culled = 0;            // objetos pulados pelo frustum culling (CPU) ou pela oclusao em software
  unsigned culledOcc = 0;         // desses, os pulados pela oclusao em software (culled - culledOcc = frustum)
  unsigned shadowCasters = 0, shadowReused = 0; // shadowReused: quantas vistas reaproveitaram o shadow map (sleeper)
};

struct FrameProfiler {
  static constexpr int kHistory = 240;
  using Clock = std::chrono::steady_clock;

  std::array<float, kHistory> frameMs{};                                         // tempo total do quadro (inclui esperas de VSync)
  std::array<float, 60> liveFrameMs_{};
  int liveHead_ = 0, liveFilled_ = 0;
  std::array<float, kHistory> activeMs{};                                        // frameMs sem o sono ocioso (base do jitter exibido)
  std::array<float, kHistory> workMs{};                                          // so trabalho da CPU: zonas menos Present (VSync) e menos a espera ociosa
  std::array<float, kHistory> untrackedHist{};                                   // tempo do quadro fora de qualquer zona (ver untrackedMs)
  std::array<std::array<float, kHistory>, static_cast<size_t>(Zone::Count)> zoneMs{};
  int head = 0, filled = 0;                                                      // anel circular
  float cur[static_cast<size_t>(Zone::Count)] = {};                              // zonas do quadro em andamento
  float waitMs = 0;                                                               // espera total (ociosa + limite de FPS), fora das zonas de trabalho
  float idleWaitMs = 0;                                                           // parte de waitMs que foi sono ocioso do Pacer (excluida do historico de frameMs)
  FrameCounters counters, last;                                                  // `last` = quadro anterior (para mostrar)
  double memoryMB = 0, peakMemoryMB = 0;
  SysMonitor sys;                                                                // CPU, nucleos, RAM, VRAM e cache (amostra a cada 0,5 s)
  bool paused = false;                                                           // congela o grafico para inspecionar
  Clock::time_point frameStart = Clock::now();

  // Registro de quadros lentos (TOOL_SPIKE_LOG=1 ou =<ms>): cada quadro acima do limite vira uma linha em spikes.log, na pasta
  // atual do editor (a do ToolEditor.exe, para onde ele troca ao abrir), com o tempo de cada zona naquele quadro. Desligado sem a variavel (custo zero).
  float spikeThresholdMs = spike_log::thresholdFromEnv(std::getenv("TOOL_SPIKE_LOG"));
  spike_log::Writer spikeWriter{"spikes.log"};
  std::uint64_t frameIndex = 0;
  std::string (*spikeDetail)(bool frameDone) = nullptr;   // trechos do quadro (main.cpp liga em passCpuLog); true = descarta e comeca outro quadro
  float sysMs = 0.f;                                        // custo de SysMonitor::update neste quadro (fica fora das zonas)

  void logSpike(float ms) {
    const float work = std::max(0.f, ms - waitMs - cur[static_cast<size_t>(Zone::Present)]);
    spike_log::ZoneTime zones[static_cast<size_t>(Zone::Count)];
    for (size_t z = 0; z < static_cast<size_t>(Zone::Count); ++z) zones[z] = {zoneName(static_cast<Zone>(z)), cur[z]};
    const std::string line = spike_log::formatLine(frameIndex, ms, work, waitMs, zones, static_cast<size_t>(Zone::Count));
    const std::string detail = spikeDetail ? spikeDetail(false) : std::string();
    char tail[160];
    std::snprintf(tail, sizeof tail, " | untracked %.1f | sys %.1f (sample %.1f) | views %u draws %u | ", static_cast<double>(untrackedMs(ms, waitMs, cur)), static_cast<double>(sysMs), sys.get().sampleMs, counters.views, counters.draws);
    spikeWriter.add(line + tail + detail);
  }

  void beginFrame() {
    const auto now = Clock::now();
    const float ms = std::chrono::duration<float, std::milli>(now - frameStart).count();
    frameStart = now;
    ++frameIndex;
    // frameIndex 1 = da criacao do editor ate o 1o quadro (abertura do projeto), nao um quadro: fora do spikes.log.
    if (frameIndex > 1 && spikeThresholdMs > 0.f && ms - waitMs >= spikeThresholdMs) logSpike(ms);   // a espera ociosa ou do limite de FPS nao e lentidao
    if (spikeDetail) (void)spikeDetail(true);
    const float curFrameMs = std::max(0.f, ms - idleWaitMs);
    liveFrameMs_[static_cast<size_t>(liveHead_)] = curFrameMs;
    liveHead_ = (liveHead_ + 1) % 60;
    liveFilled_ = std::min(liveFilled_ + 1, 60);
    if (!paused) {
      const float active = std::max(0.f, ms - waitMs);
      frameMs[static_cast<size_t>(head)] = curFrameMs;   // sono ocioso do Pacer nao entra no grafico de frametime / p99 / 1% low
      for (size_t z = 0; z < static_cast<size_t>(Zone::Count); ++z) {
        zoneMs[z][static_cast<size_t>(head)] = cur[z];
      }
      activeMs[static_cast<size_t>(head)] = active;
      workMs[static_cast<size_t>(head)] = std::max(0.f, active - cur[static_cast<size_t>(Zone::Present)]);
      untrackedHist[static_cast<size_t>(head)] = untrackedMs(ms, waitMs, cur);
      head = (head + 1) % kHistory; filled = std::min(filled + 1, kHistory);
    }
    waitMs = 0;
    idleWaitMs = 0;
    std::memset(cur, 0, sizeof cur);
    last = counters; counters = FrameCounters{};
    const auto sysStart = Clock::now();
    sys.update(std::chrono::duration<double>(now.time_since_epoch()).count());
    sysMs = std::chrono::duration<float, std::milli>(Clock::now() - sysStart).count();
    const double procMB = sys.get().processMemMB;   // coletado em outra thread pelo SysMonitor (sem syscall no fio principal)
    if (procMB > 0.0) {
      memoryMB = procMB;
      peakMemoryMB = std::max(peakMemoryMB, memoryMB);
    }
  }
  void add(Zone z, float ms) { cur[static_cast<int>(z)] += ms; }
  void addWait(float ms) { waitMs += std::max(0.f, ms); }
  void addIdleWait(float ms) { const float w = std::max(0.f, ms); waitMs += w; idleWaitMs += w; }

  // Media de frametime exibida (barra de status): identica a stats().avg quando ativo, ou anel vivo de 60 quadros quando pausado.
  double displayAvgMs() const {
    if (!paused && filled > 0) {
      double sum = 0.0;
      for (int i = 0; i < filled; ++i) sum += frameMs[static_cast<size_t>(i)];
      return sum / filled;
    }
    if (paused && liveFilled_ > 0) {
      double sum = 0.0;
      for (int i = 0; i < liveFilled_; ++i) sum += liveFrameMs_[static_cast<size_t>(i)];
      return sum / liveFilled_;
    }
    return 0.0;
  }

  // Resumo estatistico dos ultimos `filled` quadros.
  struct Stats { float avg = 0, min = 0, max = 0, p99 = 0, fps = 0, low1 = 0, jitter = 0, workAvg = 0, workJitter = 0, workMax = 0; };
  Stats stats() const {
    Stats s; if (filled == 0) return s;
    double wsum = 0, wvar = 0;
    for (int i = 0; i < filled; ++i) {
      const float w = workMs[static_cast<size_t>(i)];
      wsum += w;
      s.workMax = std::max(s.workMax, w);
    }
    s.workAvg = static_cast<float>(wsum / filled);
    for (int i = 0; i < filled; ++i) { const double d = static_cast<double>(workMs[static_cast<size_t>(i)]) - s.workAvg; wvar += d * d; }
    s.workJitter = static_cast<float>(std::sqrt(wvar / filled));   // oscilacao so do trabalho da CPU (sem VSync)
    std::array<float, kHistory> tmp{}; double sum = 0; s.min = 1e9f;
    for (int i = 0; i < filled; ++i) { const float v = frameMs[static_cast<size_t>(i)]; tmp[static_cast<size_t>(i)] = v; sum += v; s.min = std::min(s.min, v); s.max = std::max(s.max, v); }
    s.avg = static_cast<float>(sum / filled);
    std::sort(tmp.begin(), tmp.begin() + filled);
    s.p99 = tmp[static_cast<size_t>(std::min(filled - 1, static_cast<int>(static_cast<float>(filled) * 0.99f)))];
    s.fps = s.avg > 0 ? 1000.f / s.avg : 0; s.low1 = s.p99 > 0 ? 1000.f / s.p99 : 0;   // "1% low": FPS do percentil 99 dos tempos
    // jitter sem o sono ocioso (Idle rendering/limite de fps inflavam o desvio); mantem Present/VSync
    double asum = 0; for (int i = 0; i < filled; ++i) asum += activeMs[static_cast<size_t>(i)];
    const double aavg = asum / filled;
    double var = 0; for (int i = 0; i < filled; ++i) { const double d = static_cast<double>(activeMs[static_cast<size_t>(i)]) - aavg; var += d * d; }
    s.jitter = static_cast<float>(std::sqrt(var / filled));                              // desvio padrao: quanto o tempo oscila
    return s;
  }
  // Media de uma zona nos ultimos quadros.
  float zoneAvg(Zone z) const {
    if (filled == 0) return 0;
    double sum = 0;
    for (int i = 0; i < filled; ++i) sum += zoneMs[static_cast<size_t>(z)][static_cast<size_t>(i)];
    return static_cast<float>(sum / filled);
  }
  // Copia o historico em ordem cronologica (do mais antigo ao mais novo) para o grafico.
  template <class Arr> void ordered(const Arr& src, float* out) const {
    for (int i = 0; i < kHistory; ++i) out[i] = src[static_cast<size_t>((head + i) % kHistory)];
  }
};

// Mede uma zona enquanto o objeto existir.
struct ZoneTimer {
  FrameProfiler& p;
  Zone z;
  FrameProfiler::Clock::time_point t0 = FrameProfiler::Clock::now();
  bool active = true;
  ZoneTimer(FrameProfiler& prof, Zone zone) : p(prof), z(zone) {}
  ~ZoneTimer() { stop(); }
  void stop() {
    if (!active) return;
    p.add(z, std::chrono::duration<float, std::milli>(FrameProfiler::Clock::now() - t0).count());
    active = false;
  }
  void restart(Zone zone) {
    stop();
    z = zone;
    t0 = FrameProfiler::Clock::now();
    active = true;
  }
  ZoneTimer(const ZoneTimer&) = delete; ZoneTimer& operator=(const ZoneTimer&) = delete;
};

} // namespace editor
