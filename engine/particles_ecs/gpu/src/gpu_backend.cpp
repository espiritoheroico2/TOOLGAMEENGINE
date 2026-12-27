// ToolEngine - Particulas ECS (fase 2): backend GPU por compute (ver gpu_backend.hpp para o modelo).
// Os kernels sao HLSL em texto; a ordem das operacoes espelha cpu_backend.cpp, para o resultado bater com a CPU.
// Cada conjunto de atributos e UM buffer de uint: o atributo a ocupa [a*cap, (a+1)*cap). Floats sao guardados
// com asuint/asfloat. Isso mantem cada kernel com poucos buffers (o RHI usa storage dinamico, limite de 8 por estagio).
#include "tool/particles_ecs/gpu_backend.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace tool::particles_ecs {

namespace {

// Atributos da pool, na ordem usada pelo buffer do conjunto: 0..10 = f32, 11 = cor u32.
constexpr u32 kAttrCount = 12;
// Linhas por grupo do scan e threads por grupo dos kernels de linha.
constexpr u32 kScanGroup = 256;
constexpr u32 kLineGroup = 64;

// Parametros escalares do passo (ParF e ParU). Os indices precisam bater com os kernels abaixo.
enum ParF : u32 { kDt = 0, kGx = 1, kGy = 2, kGz = 3, kKeep = 4, kSizeStart = 5, kSizeEnd = 6, kStretchF = 7, kParFCount = 8 };
enum ParU : u32 { kN = 0, kFlags = 1, kColStart = 2, kColEnd = 3, kCap = 4, kParUCount = 5 };
// Bits de kFlags.
constexpr u32 kHasGravity = 1u, kHasDrag = 2u, kDragFirst = 4u, kHasSize = 8u, kHasColor = 16u, kHasStretch = 32u;

// Cabecalho comum: parametros escalares lidos como SRV (StructuredBuffer) para garantir barreiras automaticas no RHI.
const char* const kParams = R"(
StructuredBuffer<float> ParF;
StructuredBuffer<uint> ParU;
)";

// Integracao: mesma ordem da CPU (forcas na ordem da lista, posicao, idade, curvas de vida, rastro).
// Atributos: 0 Px, 1 Py, 2 Pz, 3 Vx, 4 Vy, 5 Vz, 6 Age, 7 Life, 8 Size0, 9 Size, 10 Stretch, 11 Color.
std::string integrateSource() {
  return std::string("RWStructuredBuffer<uint> Attr;\n") + kParams + R"(
float LdF(uint a, uint cap, uint i) { return asfloat(Attr[a * cap + i]); }
void StF(uint a, uint cap, uint i, float v) { Attr[a * cap + i] = asuint(v); }
[numthreads(64, 1, 1)]
void main(uint3 id : SV_DispatchThreadID) {
  uint i = id.x;
  if (i >= ParU[0]) return;
  uint fl = ParU[1];
  uint cap = ParU[4];
  float dt = ParF[0];
  float vx = LdF(3, cap, i), vy = LdF(4, cap, i), vz = LdF(5, cap, i);
  if ((fl & 4u) != 0u) {
    if ((fl & 2u) != 0u) { vx *= ParF[4]; vy *= ParF[4]; vz *= ParF[4]; }
    if ((fl & 1u) != 0u) { vx += ParF[1]; vy += ParF[2]; vz += ParF[3]; }
  } else {
    if ((fl & 1u) != 0u) { vx += ParF[1]; vy += ParF[2]; vz += ParF[3]; }
    if ((fl & 2u) != 0u) { vx *= ParF[4]; vy *= ParF[4]; vz *= ParF[4]; }
  }
  StF(3, cap, i, vx); StF(4, cap, i, vy); StF(5, cap, i, vz);
  StF(0, cap, i, LdF(0, cap, i) + vx * dt);
  StF(1, cap, i, LdF(1, cap, i) + vy * dt);
  StF(2, cap, i, LdF(2, cap, i) + vz * dt);
  float age = LdF(6, cap, i) + dt;
  StF(6, cap, i, age);
  float life = LdF(7, cap, i);
  float t = life > 0.0f ? clamp(age / life, 0.0f, 1.0f) : 1.0f;
  if ((fl & 8u) != 0u) {
    float s = ParF[5], e = ParF[6];
    StF(9, cap, i, LdF(8, cap, i) * (s + (e - s) * t));
  }
  if ((fl & 16u) != 0u) {
    uint a = ParU[2], b = ParU[3];
    uint oc = 0u;
    float k = clamp(t, 0.0f, 1.0f);
    [unroll] for (uint c = 0u; c < 4u; ++c) {
      float ca = (float)((a >> (8u * c)) & 255u);
      float cb = (float)((b >> (8u * c)) & 255u);
      uint v = (uint)(ca + (cb - ca) * k + 0.5f) & 255u;
      oc |= v << (8u * c);
    }
    Attr[11u * cap + i] = oc;
  }
  if ((fl & 32u) != 0u) {
    StF(10, cap, i, ParF[7] * sqrt(vx * vx + vy * vy + vz * vz));
  }
}
)";
}

// Marca as vivas: age < life (NaN retorna false e e descartado, igual a CPU).
const char* const kFlagsSource = R"(
StructuredBuffer<uint> Attr;
StructuredBuffer<uint> ParU;
RWStructuredBuffer<uint> Keep;
[numthreads(64, 1, 1)]
void main(uint3 id : SV_DispatchThreadID) {
  uint i = id.x;
  if (i >= ParU[0]) return;
  uint cap = ParU[4];
  float age = asfloat(Attr[6u * cap + i]);
  float life = asfloat(Attr[7u * cap + i]);
  Keep[i] = (age < life) ? 1u : 0u;
}
)";

// Scan exclusivo dentro de cada grupo de 256 (Hillis-Steele) e soma de cada grupo (BlockSum).
const char* const kScanSource = R"(
StructuredBuffer<uint> Keep;
StructuredBuffer<uint> ParU;
RWStructuredBuffer<uint> Off;
RWStructuredBuffer<uint> BlockSum;
groupshared uint sh[256];
[numthreads(256, 1, 1)]
void main(uint3 gid : SV_GroupID, uint3 tid : SV_GroupThreadID) {
  uint i = gid.x * 256u + tid.x;
  uint n = ParU[0];
  uint x = (i < n) ? Keep[i] : 0u;
  sh[tid.x] = x;
  GroupMemoryBarrierWithGroupSync();
  [unroll] for (uint off = 1u; off < 256u; off <<= 1u) {
    uint t = (tid.x >= off) ? sh[tid.x - off] : 0u;
    GroupMemoryBarrierWithGroupSync();
    sh[tid.x] += t;
    GroupMemoryBarrierWithGroupSync();
  }
  uint incl = sh[tid.x];
  if (i < n) Off[i] = incl - x;
  if (tid.x == 255u) BlockSum[gid.x] = incl;
}
)";

// Scan hierarquico de BlockSum -> BlockOff + Sync[0] (total de vivas) 100% na GPU, sem stall no meio do passo.
const char* const kBlockScanSource = R"(
StructuredBuffer<uint> BlockSum;
StructuredBuffer<uint> ParU;
RWStructuredBuffer<uint> BlockOff;
RWStructuredBuffer<uint> Sync;
groupshared uint sh[256];
[numthreads(256, 1, 1)]
void main(uint3 tid : SV_GroupThreadID) {
  uint numGroups = (ParU[0] + 255u) >> 8;
  uint carry = 0u;
  for (uint base = 0u; base < numGroups; base += 256u) {
    uint idx = base + tid.x;
    uint x = (idx < numGroups) ? BlockSum[idx] : 0u;
    sh[tid.x] = x;
    GroupMemoryBarrierWithGroupSync();
    [unroll] for (uint off = 1u; off < 256u; off <<= 1u) {
      uint t = (tid.x >= off) ? sh[tid.x - off] : 0u;
      GroupMemoryBarrierWithGroupSync();
      sh[tid.x] += t;
      GroupMemoryBarrierWithGroupSync();
    }
    if (idx < numGroups) BlockOff[idx] = carry + sh[tid.x] - x;
    carry += sh[255];
    GroupMemoryBarrierWithGroupSync();
  }
  if (tid.x == 0u) Sync[0] = carry;
}
)";

// Compactacao: copia as vivas do conjunto de origem (SAttr) para o de destino (DAttr), na mesma ordem.
const char* const kScatterSource = R"(
StructuredBuffer<uint> SAttr;
StructuredBuffer<uint> Keep;
StructuredBuffer<uint> Off;
StructuredBuffer<uint> BlockOff;
StructuredBuffer<uint> ParU;
RWStructuredBuffer<uint> DAttr;
[numthreads(64, 1, 1)]
void main(uint3 id : SV_DispatchThreadID) {
  uint i = id.x;
  if (i >= ParU[0]) return;
  if (Keep[i] == 0u) return;
  uint cap = ParU[4];
  uint d = BlockOff[i >> 8] + Off[i];
  for (uint a = 0u; a < 12u; ++a) DAttr[a * cap + d] = SAttr[a * cap + i];
}
)";

// Buffer RW de `count` elementos de 4 bytes.
tool::rhi::BufferId makeBuffer(tool::rhi::IDevice& dev, size_t count) {
  return dev.createBuffer({std::max<size_t>(1, count) * 4, tool::rhi::BufferUsage::StorageRW, false, 4}, nullptr);
}

// Pipeline de compute a partir de HLSL; `ro` = setStorage (SRV) e `rw` = setStorageRW (UAV).
tool::rhi::PipelineId makePso(tool::rhi::IDevice& dev, const char* name, const std::string& src,
                              std::vector<std::string> ro, std::vector<std::string> rw) {
  tool::rhi::ShaderDesc sd;
  sd.lang = tool::rhi::ShaderLang::HLSL;
  sd.stage = tool::rhi::ShaderStage::Compute;
  sd.entry = "main";
  sd.name = name;
  sd.source = src;
  const tool::rhi::ShaderId cs = dev.createShader(sd);
  if (cs.isNull()) return {};
  tool::rhi::PipelineDesc pd;
  pd.cs = cs;
  pd.name = name;
  pd.storageNames = std::move(ro);
  pd.storageRWNames = std::move(rw);
  const tool::rhi::PipelineId pso = dev.createPipeline(pd);
  dev.destroy(cs);
  return pso;
}

// Ponteiro para o vetor de um atributo da pool (para upload).
const void* attrData(const ParticlePool& p, u32 a) {
  switch (a) {
    case 0: return p.px.data();
    case 1: return p.py.data();
    case 2: return p.pz.data();
    case 3: return p.vx.data();
    case 4: return p.vy.data();
    case 5: return p.vz.data();
    case 6: return p.age.data();
    case 7: return p.life.data();
    case 8: return p.size0.data();
    case 9: return p.size.data();
    case 10: return p.stretch.data();
    default: return p.color.data();
  }
}

// Ponteiro para o vetor de um atributo da pool (para download).
void* attrDataMut(ParticlePool& p, u32 a) {
  return const_cast<void*>(attrData(p, a));
}

// Reexamina faixa de idade maxima e vida minima de uma pool na CPU (quando populada fora da GPU).
void scanAgeLifeBounds(const ParticlePool& p, u32 n, f32& maxAge, f32& minLife) {
  if (n == 0) {
    maxAge = 0.0f;
    minLife = 1.0e30f;
    return;
  }
  maxAge = 0.0f;
  minLife = 1.0e30f;
  for (u32 i = 0; i < n; ++i) {
    const f32 a = p.age[i], l = p.life[i];
    if (!std::isfinite(a) || !std::isfinite(l) || l <= 0.0f) {
      minLife = 0.0f;
      return;
    }
    if (a > maxAge) maxAge = a;
    if (l < minLife) minLife = l;
  }
}

}  // namespace

// Pipelines do backend: um por kernel.
struct GpuBackend::Kernels {
  tool::rhi::PipelineId integrate, flags, scan, blockScan, scatter;
  bool ok = false;
};

// Buffers de um emissor: dois conjuntos (A/B), cada um com os 12 atributos num buffer, auxiliares e parametros.
struct GpuBackend::State {
  u32 cap = 0;          // capacidade da pool (cada atributo ocupa cap posicoes no buffer do conjunto)
  u32 alive = 0;        // linhas vivas (espelha o pool da CPU)
  u32 cur = 0;          // conjunto atual (0 = A, 1 = B)
  bool cpuDirty = false; // estado na GPU avancou desde o ultimo download para a CPU
  f32 maxAge = 0.0f;    // limite superior da idade das particulas vivas (evita compactacao/readback antes da 1a morte)
  f32 minLife = 1.0e30f; // menor vida atribuida as particulas vivas
  std::array<tool::rhi::BufferId, 2> set;   // set[c]: kAttrCount * cap uint
  tool::rhi::BufferId keep, off, blockSum, blockOff, parF, parU, sync;
  // Contagem viva ainda nao lida (preenchida por simulate, consumida por resolvePending). null = nada pendente.
  EmitterComponent* pendingEm = nullptr;
  u32 pendingN = 0;     // vivas antes do passo (limite superior da leitura)
  f32 pendingDt = 0.0f; // passo de tempo do envelhecimento
};

GpuBackend::GpuBackend(tool::rhi::IDevice& dev) : dev_(dev), k_(std::make_unique<Kernels>()) {
  if (!dev_.supportsCompute()) return;
  k_->integrate = makePso(dev_, "particles_integrate", integrateSource(), {"ParF", "ParU"}, {"Attr"});
  k_->flags = makePso(dev_, "particles_flags", kFlagsSource, {"Attr", "ParU"}, {"Keep"});
  k_->scan = makePso(dev_, "particles_scan", kScanSource, {"Keep", "ParU"}, {"Off", "BlockSum"});
  k_->blockScan = makePso(dev_, "particles_block_scan", kBlockScanSource, {"BlockSum", "ParU"}, {"BlockOff", "Sync"});
  k_->scatter = makePso(dev_, "particles_scatter", kScatterSource, {"SAttr", "Keep", "Off", "BlockOff", "ParU"}, {"DAttr"});
  k_->ok = !k_->integrate.isNull() && !k_->flags.isNull() && !k_->scan.isNull() && !k_->blockScan.isNull() && !k_->scatter.isNull();
}

GpuBackend::~GpuBackend() {
  for (auto& kv : states_) {
    State& s = *kv.second;
    for (auto h : s.set) dev_.destroy(h);
    for (auto h : {s.keep, s.off, s.blockSum, s.blockOff, s.parF, s.parU, s.sync}) dev_.destroy(h);
  }
  states_.clear();
  if (k_) {
    for (auto p : {k_->integrate, k_->flags, k_->scan, k_->blockScan, k_->scatter}) {
      if (!p.isNull()) dev_.destroy(p);
    }
  }
}

bool GpuBackend::ready() const {
  return k_ && k_->ok && dev_.supportsCompute();
}

// Cria o estado do emissor na primeira vez (chaveado por e.uid, imune a reuso de endereco ABA).
GpuBackend::State& GpuBackend::stateFor(EmitterComponent& e) {
  auto it = states_.find(e.uid);
  if (it != states_.end()) {
    if (it->second->cap == e.pool.capacity()) return *it->second;
    release(e);
  }
  auto st = std::make_unique<State>();
  State& s = *st;
  s.cap = std::max<u32>(1u, e.pool.capacity());
  for (auto& conj : s.set) conj = makeBuffer(dev_, static_cast<size_t>(kAttrCount) * s.cap);
  const size_t groups = (static_cast<size_t>(s.cap) + kScanGroup - 1) / kScanGroup;
  s.keep = makeBuffer(dev_, s.cap);
  s.off = makeBuffer(dev_, s.cap);
  s.blockSum = makeBuffer(dev_, groups);
  s.blockOff = makeBuffer(dev_, groups);
  s.parF = dev_.createBuffer({kParFCount * 4, tool::rhi::BufferUsage::StorageRW, false, 4}, nullptr);
  s.parU = dev_.createBuffer({kParUCount * 4, tool::rhi::BufferUsage::StorageRW, false, 4}, nullptr);
  s.sync = makeBuffer(dev_, 1);
  s.alive = 0;
  auto& ref = *states_.emplace(e.uid, std::move(st)).first->second;
  if (e.pool.alive() > 0) {
    upload(ref, e, 0, e.pool.alive());
    scanAgeLifeBounds(e.pool, e.pool.alive(), ref.maxAge, ref.minLife);
  }
  ref.alive = e.pool.alive();
  ref.cpuDirty = false;
  return ref;
}

// Envia as linhas [first, first + count) de cada atributo para o conjunto atual (cada atributo no seu bloco).
void GpuBackend::upload(State& s, const EmitterComponent& e, u32 first, u32 count) {
  if (count == 0) return;
  for (u32 a = 0; a < kAttrCount; ++a) {
    const char* base = static_cast<const char*>(attrData(e.pool, a));
    const size_t offWords = static_cast<size_t>(a) * s.cap + first;   // posicao do atributo a dentro do buffer
    dev_.updateBufferRange(s.set[s.cur], offWords * 4, base + static_cast<size_t>(first) * 4, static_cast<size_t>(count) * 4);
  }
}

// Nascimento: a CPU sorteia as linhas novas (mesmo hash, mesmo resultado) e so essas linhas sobem para a GPU.
void GpuBackend::spawn(EmitterComponent& e, u32 count) {
  if (count == 0 || !ready()) {
    cpuBackend().spawn(e, count);
    return;
  }
  State& s = stateFor(e);
  if (s.alive == 0) {
    s.maxAge = 0.0f;
    s.minLife = 1.0e30f;
  }
  const u32 first = e.pool.alive();
  cpuBackend().spawn(e, count);
  const u32 spawned = e.pool.alive() > first ? (e.pool.alive() - first) : 0u;
  if (spawned > 0u) upload(s, e, first, spawned);
  s.alive = e.pool.alive();
  const f32 lmin = std::min(e.desc.spawn.lifeMin, e.desc.spawn.lifeMax);
  if (!(lmin > 0.0f) || !std::isfinite(lmin)) s.minLife = 0.0f;
  else s.minLife = std::min(s.minLife, lmin);
}

// Simulacao na GPU. Modulos sem versao GPU (ou repetidos) vao para o recuo na CPU.
void GpuBackend::simulate(EmitterComponent& e, f32 dt) {
  if (!ready()) {
    cpuBackend().simulate(e, dt);
    return;
  }
  State& s = stateFor(e);
  resolvePending(s);   // garante que s.alive esteja atual mesmo que o chamador nao tenha chamado endStep()
  const u32 n = s.alive;
  if (n == 0 || !(dt > 0.0f)) return;

  // Classifica os modulos: no maximo um de cada tipo de campo; fluido e ruido nao tem versao GPU.
  u32 gravityCount = 0, dragCount = 0, sizeCount = 0, colorCount = 0, stretchCount = 0;
  bool unsupported = false;
  u32 gravityIdx = 0, dragIdx = 0;
  for (u32 k = 0; k < e.desc.modules.size(); ++k) {
    const ModuleDesc& m = e.desc.modules[k];
    switch (m.kind) {
      case ModuleKind::Gravity: if (gravityCount++ == 0) gravityIdx = k; break;
      case ModuleKind::Drag: if (dragCount++ == 0) dragIdx = k; break;
      case ModuleKind::SizeOverLife: ++sizeCount; break;
      case ModuleKind::ColorOverLife: ++colorCount; break;
      case ModuleKind::Stretch: ++stretchCount; break;
      default: unsupported = true; break;
    }
  }
  if (gravityCount > 1 || dragCount > 1 || sizeCount > 1 || colorCount > 1 || stretchCount > 1) unsupported = true;
  if (unsupported) {
    simulateOnCpu(s, e, dt);
    return;
  }

  // Parametros: os mesmos valores que a CPU calcula (mesmas expressoes, na mesma precisao).
  f32 parF[kParFCount] = {dt, 0, 0, 0, 1.0f, 0, 0, 0};
  u32 flags = 0;
  if (gravityCount) {
    const Vec3& g = e.desc.modules[gravityIdx].gravity;
    parF[kGx] = g.x * dt;
    parF[kGy] = g.y * dt;
    parF[kGz] = g.z * dt;
    flags |= kHasGravity;
  }
  if (dragCount) {
    parF[kKeep] = clamp01(1.0f - e.desc.modules[dragIdx].drag * dt);
    flags |= kHasDrag;
    if (gravityCount && dragIdx < gravityIdx) flags |= kDragFirst;
  }
  u32 colStart = 0, colEnd = 0;
  for (const ModuleDesc& m : e.desc.modules) {
    if (m.kind == ModuleKind::SizeOverLife) {
      parF[kSizeStart] = m.sizeStart;
      parF[kSizeEnd] = m.sizeEnd;
      flags |= kHasSize;
    } else if (m.kind == ModuleKind::ColorOverLife) {
      colStart = m.colorStart;
      colEnd = m.colorEnd;
      flags |= kHasColor;
    } else if (m.kind == ModuleKind::Stretch) {
      parF[kStretchF] = m.stretchFactor;
      flags |= kHasStretch;
    }
  }
  const u32 parU[kParUCount] = {n, flags, colStart, colEnd, s.cap};
  dev_.updateBuffer(s.parF, parF, sizeof parF);
  dev_.updateBuffer(s.parU, parU, sizeof parU);

  const u32 groups = (n + kScanGroup - 1) / kScanGroup;
  const u32 lineGroups = (n + kLineGroup - 1) / kLineGroup;
  const tool::rhi::BufferId A = s.set[s.cur];
  const tool::rhi::BufferId B = s.set[1 - s.cur];

  // Caminho rapido sem compactacao nem readback: nenhuma particula viva pode atingir sua vida neste passo.
  if (std::isfinite(dt) && s.maxAge + dt * 1.001f + 1.0e-6f < s.minLife) {
    auto cl = dev_.beginCommands();
    cl->setPipeline(k_->integrate);
    cl->setStorage(0, s.parF);
    cl->setStorage(1, s.parU);
    cl->setStorageRW(0, A);
    cl->dispatch(lineGroups, 1, 1);
    dev_.submit(*cl);
    s.maxAge += dt;
    s.cpuDirty = true;
    return;
  }

  // Pipeline unico na GPU (1 command list, 0 stall intermediario): integrate -> flags -> scan -> blockScan -> scatter.
  {
    auto cl = dev_.beginCommands();
    cl->setPipeline(k_->integrate);
    cl->setStorage(0, s.parF);
    cl->setStorage(1, s.parU);
    cl->setStorageRW(0, A);
    cl->dispatch(lineGroups, 1, 1);

    cl->setPipeline(k_->flags);
    cl->setStorage(0, A);
    cl->setStorage(1, s.parU);
    cl->setStorageRW(0, s.keep);
    cl->dispatch(lineGroups, 1, 1);

    cl->setPipeline(k_->scan);
    cl->setStorage(0, s.keep);
    cl->setStorage(1, s.parU);
    cl->setStorageRW(0, s.off);
    cl->setStorageRW(1, s.blockSum);
    cl->dispatch(groups, 1, 1);

    cl->setPipeline(k_->blockScan);
    cl->setStorage(0, s.blockSum);
    cl->setStorage(1, s.parU);
    cl->setStorageRW(0, s.blockOff);
    cl->setStorageRW(1, s.sync);
    cl->dispatch(1, 1, 1);

    cl->setPipeline(k_->scatter);
    cl->setStorage(0, A);
    cl->setStorage(1, s.keep);
    cl->setStorage(2, s.off);
    cl->setStorage(3, s.blockOff);
    cl->setStorage(4, s.parU);
    cl->setStorageRW(0, B);
    cl->dispatch(lineGroups, 1, 1);
    dev_.submit(*cl);
  }

  // A contagem viva (Sync[0], gravada pelo blockScan) so e lida em endStep(), junto com os outros emissores do passo.
  // Assim a GPU recebe todos os comandos antes da unica espera do quadro.
  s.cur = 1 - s.cur;
  s.pendingEm = &e;
  s.pendingN = n;
  s.pendingDt = dt;
  pending_.push_back(e.uid);
}

// Le a contagem pendente de um emissor (uma leitura de 4 bytes) e atualiza o pool, o contador de mortas e os limites de idade.
void GpuBackend::resolvePending(State& s) {
  if (s.pendingEm == nullptr) return;
  EmitterComponent& e = *s.pendingEm;
  const u32 n = s.pendingN;
  const f32 dt = s.pendingDt;
  s.pendingEm = nullptr;

  std::vector<u8> syncRaw;
  dev_.readBuffer(s.sync, syncRaw);
  u32 newAlive = 0;
  if (syncRaw.size() >= sizeof(u32)) std::memcpy(&newAlive, syncRaw.data(), sizeof newAlive);
  newAlive = std::min(newAlive, n);

  s.alive = newAlive;
  e.pool.setAlive(newAlive);
  e.killed += n - newAlive;
  if (newAlive == 0) {
    s.maxAge = 0.0f;
    s.minLife = 1.0e30f;
    s.cpuDirty = false;
  } else {
    s.maxAge += dt;
    s.cpuDirty = true;
  }
}

// Fim do passo do mundo: resolve as contagens pendentes de todos os emissores simulados (uma espera de GPU no quadro).
void GpuBackend::endStep() {
  for (u64 uid : pending_) {
    auto it = states_.find(uid);
    if (it != states_.end()) resolvePending(*it->second);
  }
  pending_.clear();
}

// Recuo: sincroniza da GPU (so se sujo), simula na CPU e sobe de volta o resultado.
void GpuBackend::simulateOnCpu(State& s, EmitterComponent& e, f32 dt) {
  if (s.cpuDirty) download(e);
  cpuBackend().simulate(e, dt);
  s.alive = e.pool.alive();
  scanAgeLifeBounds(e.pool, s.alive, s.maxAge, s.minLife);
  upload(s, e, 0, s.alive);
  s.cpuDirty = false;
}

void GpuBackend::syncToCpu(EmitterComponent& e) {
  auto it = states_.find(e.uid);
  if (it == states_.end()) return;
  resolvePending(*it->second);
  if (it->second->cpuDirty) download(e);
}

// Le as linhas vivas de cada atributo da GPU para o pool da CPU (um so buffer lido por conjunto).
bool GpuBackend::download(EmitterComponent& e) {
  auto it = states_.find(e.uid);
  if (it == states_.end()) return false;
  State& s = *it->second;
  resolvePending(s);   // a contagem tem de estar resolvida antes de copiar as linhas vivas
  e.pool.setAlive(s.alive);
  if (s.alive > 0) {
    std::vector<u8> raw;
    dev_.readBuffer(s.set[s.cur], raw);
    const size_t bytes = static_cast<size_t>(s.alive) * 4;
    for (u32 a = 0; a < kAttrCount; ++a) {
      const size_t off = static_cast<size_t>(a) * s.cap * 4;   // bloco do atributo a dentro do buffer
      if (off + bytes <= raw.size()) std::memcpy(attrDataMut(e.pool, a), raw.data() + off, bytes);
    }
  }
  s.cpuDirty = false;
  return true;
}

// Libera os buffers do emissor e remove o estado.
void GpuBackend::release(const EmitterComponent& e) {
  auto it = states_.find(e.uid);
  if (it == states_.end()) return;
  State& s = *it->second;
  for (auto h : s.set) dev_.destroy(h);
  for (auto h : {s.keep, s.off, s.blockSum, s.blockOff, s.parF, s.parU, s.sync}) dev_.destroy(h);
  states_.erase(it);
}

}  // namespace tool::particles_ecs
