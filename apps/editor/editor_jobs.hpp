// Tipos de jobs progressivos, Entity Manager, FX, Narrative, Audio e GI extraidos de editor_state.hpp (Plano 29, E-E3).
#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

#include "tool/particles/ribbon.hpp"

namespace editor {

// Particulas (biblioteca tool::particles, componente ParticleFxComp): sistema CPU por entidade + quads do ultimo quadro.
struct FxRuntime {
  std::unique_ptr<tool::particles::ParticleSystem> sys;
  // Fluido (ParticleFxComp::fluid): simulacao SPH da entidade; quando existe, substitui o sistema de efeito.
  std::unique_ptr<fluid::Sim> fluidSim;
  tool::particles_ecs::EmitterHandle ecsHandle{};   // handle no ParticleWorld quando ParticleFxComp::useEcs = true
  tool::particles::RibbonTrail ribbon;               // rastro em fita (MeshKind::Ribbon): substitui o sistema de efeito
  bool usingEcs = false;
  bool frozen = false;                       // Pause do Inspector: as particulas param no ar (desligar por script nao congela)
  tool::u32 cap = 0;                         // capacidade do pool com que o sistema foi criado
  uint32_t gen = 0;                          // geracao da entidade dona deste slot
  uint32_t touched = 0;                      // ultimo fxFrame em que a entidade existia (limpeza)
  bool effectSynced = false;                 // evita copiar std::vector<Module/Burst> todo quadro quando nada mudou
  tool::Mat4 lastWm{};
  tool::particles::QuadBatch batch;          // quads do ultimo desenho (billboards da camera da vista)
  std::vector<tool::particles::QuadInstance> sorted;   // copia ordenada de tras para frente (alfa)
  tool::particles::QuadSortScratch scratch;
};

// Narrative Controller em execucao (so durante o Play)
struct NarrRun { tool::narr::Program prog; std::unique_ptr<tool::narr::Runtime> rt; };

// Sondas de reflexo (plano 43, escopo 2): uma entrada por LightProbeComp, com o atlas RGBA8 (3 x 2 faces) e o progresso.
struct ProbeBake { tool::Entity e{}; tool::u32 nextFace = 0; bool complete = false; std::vector<tool::u8> atlas; LightPrism::Ibl::Sh9 sh{}; };

struct PlayingSource { tool::Entity e; tool::VoiceId voice; };

// Por entidade (indexado por e.index): proxy, assinatura do MeshRenderer, geracao e destino (0 = nada, 1 = proxy do EM, 2 = lista da CPU, 3 = inativo).
struct EmEntry { tool::render::ProxyHandle h = tool::kNullHandle; std::uint64_t sigMr = 0; std::uint32_t gen = ~0u, seen = 0, cand = 0; std::uint8_t state = 0, casts = 0, sel = 0, candMr = 0; };   // cand = carimbo de "ja candidato" (sincronizacao incremental)

struct EmStaticBatch { std::unique_ptr<tool::Mesh> mesh; tool::render::EmMeshId meshId = tool::render::kEmNone; tool::render::ProxyHandle h = tool::kNullHandle; };

// Por entidade VoxelChunk: ate kBlockTypes-1 proxies no EntityManager (um por tipo de bloco nao vazio).
struct EmChunkEntry {
  tool::render::ProxyHandle h[kBlockTypes] = {};
  std::uint64_t sig = 0;
  std::uint32_t gen = ~0u, seen = 0, layer = 0;
  tool::render::Mat34 world{};
  bool hasWorld = false;
};

struct GrassBladeInstance { float x, y, z, yaw, scale, r, g, b; };

struct TerrainJob {
  bool active = false;
  int cols = 0, rows = 0, sub = 1;
  std::size_t total = 0, next = 0, perFrame = 1;
  std::size_t actualTris = 0, actualVerts = 0, grassSpawned = 0;
  long long grassPerTile = 0;
  float tileSize = 24.f, gridOriginX = 0.f, gridOriginZ = 0.f;
  std::uint32_t seed = 0, grassSeed = 0;
  double startedAt = 0.0;
  tool::render::EmMeshId grassMeshId = tool::render::kEmNone;
  tool::render::EmMaterialId grassMatId = tool::render::kEmNone;
};

struct CloudsJob {
  bool active = false;
  long long total = 0, spawned = 0, perFrame = 1;
  std::size_t totalBudget = 0;
  float skySpan = 60.f;
  std::uint32_t seed = 0;
  double startedAt = 0.0;
  tool::particles::Effect baseFx{};
};

struct ChunkJob {
  bool active = false;
  long long targetBlocks = 0, spawnedBlocks = 0;
  int maxChunks = 256, maxCy = 0, chunksCreated = 0, maxPeakSeen = 0;
  std::size_t nextCoord = 0, perFrame = 4;
  std::vector<std::pair<int, int>> coords;
  MountainParams mp{};
  double startedAt = 0.0;
};

struct CrowdJob {
  bool active = false;
  std::size_t total = 0, spawned = 0, perFrame = 2048;
  float span = 30.f;
  std::uint32_t seed = 0x51C0FFEEu;
  double startedAt = 0.0;
  tool::render::EmMeshId meshId = tool::render::kEmNone;
  tool::render::EmMaterialId matId = tool::render::kEmNone;
};

struct EmSyncWork { std::uint32_t idx = 0; std::uint8_t kind = 0; tool::render::Mat34 m{}; };

struct EmGridKeyHash {
  std::size_t operator()(const std::array<int, 3>& k) const noexcept {
    std::uint64_t h = static_cast<std::uint32_t>(k[0]);
    h = (h * 0x9E3779B97F4A7C15ull) ^ static_cast<std::uint32_t>(k[1]);
    h = (h * 0x9E3779B97F4A7C15ull) ^ static_cast<std::uint32_t>(k[2]);
    return static_cast<std::size_t>(h ^ (h >> 29));
  }
};

struct EmSyncScratch {
  std::vector<EmSyncWork> work;
  std::unordered_map<std::array<int, 3>, const VoxelChunk*, EmGridKeyHash> grid;
};

struct EmSyncStats {
  std::uint64_t syncs = 0, added = 0, removed = 0, moved = 0, refreshed = 0;
  std::uint64_t mrDirtySyncs = 0, cleanSyncs = 0;
  double cleanScanMs = 0.0, cleanApplyMs = 0.0;
  double lastMs = 0.0, totalMs = 0.0, scanMs = 0.0, applyMs = 0.0;
  std::uint64_t incSyncs = 0, fullSyncs = 0, candidates = 0;
};

// GI por sondas (gi_sync.cpp).
struct GiState {
  std::unordered_map<std::uint64_t, tool::Vec3> texMean;
  std::chrono::steady_clock::time_point seen[2]{};   // ultima vez que cada vista foi desenhada
  tool::Vec3 ddgiFocus{};
  bool ddgiFocusSet = false;
};

} // namespace editor
