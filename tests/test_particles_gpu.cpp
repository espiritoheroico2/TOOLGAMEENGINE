// Testes do backend GPU de particulas (compute pelo RHI/Diligent, Vulkan offscreen).
// Cada teste roda a mesma cena na CPU e na GPU e compara o estado passo a passo.
// Exige um adaptador Vulkan com compute; sem ele, os testes falham com mensagem (nao ha passo silencioso).
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "test.hpp"
#include "tool/particles_ecs/gpu_backend.hpp"
#include "tool/particles_ecs/world.hpp"
#include "tool/rhi/diligent_device.hpp"

using namespace tool::particles_ecs;

namespace {

constexpr f32 kDt = 1.0f / 60.0f;

// Cena com todos os modulos suportados na GPU: gravidade, arrasto, tamanho e cor por vida, e rastro.
EmitterDesc fullDesc() {
  EmitterDesc d;
  d.origin = Vec3{1.0f, 2.0f, -1.0f};
  d.spawn.rate = 0.0f;
  d.spawn.maxParticles = 50000;
  d.spawn.shape = EmitShape::Sphere;
  d.spawn.radius = 0.5f;
  d.spawn.lifeMin = 0.1f;   // vida curta e variada: ha mortes e compactacao em varios passos
  d.spawn.lifeMax = 0.8f;
  d.spawn.speedMin = 0.5f;
  d.spawn.speedMax = 3.0f;
  d.spawn.coneDeg = 120.0f;
  d.spawn.sizeMin = 0.2f;
  d.spawn.sizeMax = 0.6f;
  d.spawn.color = packRgba8(200, 120, 40, 255);
  d.spawn.seed = 17;
  ModuleDesc g;
  g.kind = ModuleKind::Gravity;
  g.gravity = Vec3{0.0f, -9.8f, 0.0f};
  d.modules.push_back(g);
  ModuleDesc dr;
  dr.kind = ModuleKind::Drag;
  dr.drag = 0.6f;
  d.modules.push_back(dr);
  ModuleDesc sz;
  sz.kind = ModuleKind::SizeOverLife;
  sz.sizeStart = 1.0f;
  sz.sizeEnd = 0.2f;
  d.modules.push_back(sz);
  ModuleDesc co;
  co.kind = ModuleKind::ColorOverLife;
  co.colorStart = packRgba8(255, 255, 255, 255);
  co.colorEnd = packRgba8(255, 0, 0, 0);
  d.modules.push_back(co);
  ModuleDesc st;
  st.kind = ModuleKind::Stretch;
  st.stretchFactor = 0.3f;
  d.modules.push_back(st);
  return d;
}

// Dispositivo Vulkan offscreen (sem janela). Nulo se o adaptador nao existir.
std::unique_ptr<tool::rhi::IDevice> makeDevice(std::string& err) {
  tool::rhi::DeviceInfo info;
  info.width = 64;
  info.height = 64;
  info.backend = tool::rhi::Backend::Vulkan;
  return tool::rhi::createDiligentDevice(info, &err);
}

bool near(f32 a, f32 b, f32 tol) { return std::fabs(a - b) <= tol; }

// Compara as linhas vivas de dois pools: posicoes, velocidades, idades e tamanhos com tolerancia; cor com +-1 por canal.
// Devolve o numero de linhas diferentes (0 = iguais).
u32 comparePools(const ParticlePool& a, const ParticlePool& b, f32 tol) {
  u32 bad = 0;
  if (a.alive() != b.alive()) return 0xFFFFFFFFu;
  for (u32 i = 0; i < a.alive(); ++i) {
    const bool same = near(a.px[i], b.px[i], tol) && near(a.py[i], b.py[i], tol) && near(a.pz[i], b.pz[i], tol) &&
                      near(a.vx[i], b.vx[i], tol) && near(a.vy[i], b.vy[i], tol) && near(a.vz[i], b.vz[i], tol) &&
                      near(a.age[i], b.age[i], tol) && near(a.life[i], b.life[i], tol) && near(a.size0[i], b.size0[i], tol) &&
                      near(a.size[i], b.size[i], tol) && near(a.stretch[i], b.stretch[i], tol);
    bool colorOk = true;
    for (u32 c = 0; c < 4; ++c) {
      const int da = static_cast<int>(channel(a.color[i], c)) - static_cast<int>(channel(b.color[i], c));
      if (da > 1 || da < -1) colorOk = false;
    }
    if (!same || !colorOk) ++bad;
  }
  return bad;
}

}  // namespace

// (1) GPU e CPU dao o mesmo estado depois de 30 passos, com rajadas no meio (a segunda testa o upload do nascimento).
TEST(particles_gpu_matches_cpu_over_steps) {
  std::string err;
  auto dev = makeDevice(err);
  CHECK(dev != nullptr);
  if (!dev) {
    std::printf("    sem dispositivo GPU: %s\n", err.c_str());
    return;
  }
  CHECK(dev->supportsCompute());
  GpuBackend gpu(*dev);
  CHECK(gpu.ready());

  ParticleWorld cpuWorld(50000);
  ParticleWorld gpuWorld(50000, &gpu);
  const EmitterHandle hc = cpuWorld.create(fullDesc());
  const EmitterHandle hg = gpuWorld.create(fullDesc());
  CHECK(cpuWorld.valid(hc) && gpuWorld.valid(hg));
  cpuWorld.burst(hc, 20000);
  gpuWorld.burst(hg, 20000);
  for (int s = 0; s < 30; ++s) {
    if (s == 15) {
      cpuWorld.burst(hc, 5000);
      gpuWorld.burst(hg, 5000);
    }
    cpuWorld.step(kDt);
    gpuWorld.step(kDt);
  }

  EmitterComponent* ge = gpuWorld.get(hg);
  const EmitterComponent* ce = cpuWorld.get(hc);
  CHECK(ge != nullptr && ce != nullptr);
  if (!ge || !ce) return;
  CHECK(gpu.download(*ge));   // le o estado da GPU para o pool da CPU (so para comparar)
  CHECK(ge->pool.alive() > 0);
  CHECK(ge->pool.alive() == ce->pool.alive());
  CHECK(ge->killed == ce->killed);
  CHECK(ge->killed > 0);      // o cenario de fato mata particulas
  CHECK(comparePools(ce->pool, ge->pool, 1e-3f) == 0);
}

// (2) Modulo nao suportado na GPU (fluido): o backend recua para a CPU e o resultado fica identico bit a bit.
TEST(particles_gpu_falls_back_to_cpu_exactly) {
  std::string err;
  auto dev = makeDevice(err);
  CHECK(dev != nullptr);
  if (!dev) return;
  GpuBackend gpu(*dev);
  CHECK(gpu.ready());

  EmitterDesc d = fullDesc();
  ModuleDesc fl;
  fl.kind = ModuleKind::Fluid;
  fl.fluidRadius = 1.0f;
  fl.stiffness = 5.0f;
  d.modules.push_back(fl);
  d.spawn.maxParticles = 2000;
  ParticleWorld cpuWorld(2000);
  ParticleWorld gpuWorld(2000, &gpu);
  const EmitterHandle hc = cpuWorld.create(d);
  const EmitterHandle hg = gpuWorld.create(d);
  cpuWorld.burst(hc, 500);
  gpuWorld.burst(hg, 500);
  for (int s = 0; s < 3; ++s) {
    cpuWorld.step(kDt);
    gpuWorld.step(kDt);
  }
  EmitterComponent* ge = gpuWorld.get(hg);
  const EmitterComponent* ce = cpuWorld.get(hc);
  CHECK(ge != nullptr && ce != nullptr);
  if (!ge || !ce) return;
  CHECK(gpu.download(*ge));
  CHECK(ge->pool.alive() == ce->pool.alive());
  CHECK(ge->pool.alive() > 0);
  CHECK(std::memcmp(ce->pool.px.data(), ge->pool.px.data(), ce->pool.alive() * sizeof(f32)) == 0);
  CHECK(std::memcmp(ce->pool.vy.data(), ge->pool.vy.data(), ce->pool.alive() * sizeof(f32)) == 0);
}

// (3) collectDraws sincroniza automaticamente da GPU, destroy+create nao sofre ABA e blockScan cobre > 256 grupos (> 65536 particulas).
TEST(particles_gpu_collect_draws_destroy_reuse_and_multiblock_scan) {
  std::string err;
  auto dev = makeDevice(err);
  CHECK(dev != nullptr);
  if (!dev) return;
  GpuBackend gpu(*dev);
  CHECK(gpu.ready());

  ParticleWorld cpuWorld(100000);
  ParticleWorld gpuWorld(100000, &gpu);

  // Primeiro emissor pequeno: destroi e recria um emissor maior (70.000 > 65.536 = 256 grupos de scan).
  EmitterDesc small = fullDesc();
  small.spawn.maxParticles = 256;
  const EmitterHandle hOld = gpuWorld.create(small);
  gpuWorld.burst(hOld, 200);
  gpuWorld.step(kDt);
  gpuWorld.destroy(hOld);

  EmitterDesc big = fullDesc();
  big.spawn.maxParticles = 80000;
  const EmitterHandle hc = cpuWorld.create(big);
  const EmitterHandle hg = gpuWorld.create(big);
  CHECK(cpuWorld.valid(hc) && gpuWorld.valid(hg));
  cpuWorld.burst(hc, 70000);
  gpuWorld.burst(hg, 70000);

  // Passos iniciais (< lifeMin = 0.1s -> caminho rapido sem readback) + passos com mortes (> 0.1s -> blockScan multi-chunk).
  for (int s = 0; s < 12; ++s) {
    cpuWorld.step(kDt);
    gpuWorld.step(kDt);
  }

  // Sem chamar gpu.download() manualmente: collectDraws deve sincronizar e devolver posicoes/contagem identicas a CPU!
  u32 gpuDrawCount = 0, cpuDrawCount = 0;
  f32 gpuPx0 = 0.0f, cpuPx0 = 0.0f, gpuPyLast = 0.0f, cpuPyLast = 0.0f;
  cpuWorld.collectDraws([&](const DrawBatch& b) {
    cpuDrawCount = b.count;
    if (b.count > 0) { cpuPx0 = b.px[0]; cpuPyLast = b.py[b.count - 1]; }
  });
  gpuWorld.collectDraws([&](const DrawBatch& b) {
    gpuDrawCount = b.count;
    if (b.count > 0) { gpuPx0 = b.px[0]; gpuPyLast = b.py[b.count - 1]; }
  });
  CHECK(gpuDrawCount > 0 && gpuDrawCount < 70000);   // houve mortes e compactacao acima de 256 grupos
  CHECK(gpuDrawCount == cpuDrawCount);
  CHECK(near(gpuPx0, cpuPx0, 1e-3f) && near(gpuPyLast, cpuPyLast, 1e-3f));
}
