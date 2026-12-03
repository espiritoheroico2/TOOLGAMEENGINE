// ToolEngine - Particulas ECS: backend da CPU (kernels de nascimento e de simulacao).
// Os laços percorrem os vetores SoA direto, em blocos de linhas distribuidos com tool::parallelFor.
// Nada aqui aloca por particula. O sorteio de cada particula vem so do indice global dela (ver ISimBackend::spawn),
// entao o resultado e o mesmo com 1 ou com 20 threads.
#include "tool/particles_ecs/backend.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>

#include "tool/core/parallel.hpp"
#include "tool/particles_ecs/fields.hpp"

namespace tool::particles_ecs {

namespace {

// Linhas por bloco: grande o bastante para o custo de agendar valer a pena, pequeno o bastante para balancear as threads.
constexpr size_t kGrain = 8192;
constexpr f32 kPi = 3.14159265358979f;

// Mistura de 64 bits (splitmix64): a mesma entrada sempre da a mesma saida, sem estado.
inline u64 mix64(u64 z) {
  z += 0x9E3779B97F4A7C15ull;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}

// Numero em [0, 1) do canal k de um hash h (24 bits, suficiente para a faixa de f32).
inline f32 unitAt(u64 h, u32 k) {
  return static_cast<f32>((mix64(h + static_cast<u64>(k) * 0x632BE59BD9B4E019ull) >> 40) * (1.0 / 16777216.0));
}

// Direcao uniforme dentro de um cone em torno de +Y. cosCone = cos(abertura); -1 cobre a esfera inteira.
// O cosseno e sorteado uniforme entre cosCone e 1 (e isso da distribuicao uniforme sobre a area do cone).
inline void coneDirection(f32 u1, f32 u2, f32 cosCone, f32& dx, f32& dy, f32& dz) {
  const f32 c = cosCone + (1.0f - cosCone) * u1;
  const f32 s = std::sqrt(std::max(0.0f, 1.0f - c * c));
  const f32 phi = 2.0f * kPi * u2;
  dx = s * std::cos(phi);
  dy = c;
  dz = s * std::sin(phi);
}

// Integra as linhas [b, end) do emissor e devolve quantas chegaram ao fim da vida neste bloco.
// Ordem: 1) forcas (gravidade e arrasto) sobre a velocidade; 2) posicao e idade; 3) curvas de vida.
u32 integrateRows(const std::vector<ModuleDesc>& mods, ParticlePool& p, size_t b, size_t end, f32 dt) {
  f32* vx = p.vx.data();
  f32* vy = p.vy.data();
  f32* vz = p.vz.data();
  f32* px = p.px.data();
  f32* py = p.py.data();
  f32* pz = p.pz.data();
  f32* age = p.age.data();
  const f32* life = p.life.data();
  const f32* size0 = p.size0.data();
  f32* size = p.size.data();
  u32* color = p.color.data();

  // 1) Forcas: cada modulo de gravidade soma aceleracao; cada modulo de arrasto reduz a velocidade.
  for (const ModuleDesc& m : mods) {
    if (m.kind == ModuleKind::Gravity) {
      const f32 gx = m.gravity.x * dt, gy = m.gravity.y * dt, gz = m.gravity.z * dt;
      for (size_t i = b; i < end; ++i) {
        vx[i] += gx;
        vy[i] += gy;
        vz[i] += gz;
      }
    } else if (m.kind == ModuleKind::Drag) {
      const f32 keep = clamp01(1.0f - m.drag * dt);   // fracao da velocidade que sobra neste passo
      for (size_t i = b; i < end; ++i) {
        vx[i] *= keep;
        vy[i] *= keep;
        vz[i] *= keep;
      }
    }
  }

  // 2) Posicao e idade: integracao de Euler explicita (simples e barata; o passo fixo do chamador mantem a estabilidade).
  for (size_t i = b; i < end; ++i) {
    px[i] += vx[i] * dt;
    py[i] += vy[i] * dt;
    pz[i] += vz[i] * dt;
    age[i] += dt;
  }

  // 3) Curvas de vida: t = idade / vida (cortado em 0..1). Tamanho escala o tamanho do nascimento; cor interpola.
  for (const ModuleDesc& m : mods) {
    if (m.kind == ModuleKind::SizeOverLife) {
      for (size_t i = b; i < end; ++i) {
        const f32 t = life[i] > 0.0f ? clamp01(age[i] / life[i]) : 1.0f;
        size[i] = size0[i] * (m.sizeStart + (m.sizeEnd - m.sizeStart) * t);
      }
    } else if (m.kind == ModuleKind::ColorOverLife) {
      for (size_t i = b; i < end; ++i) {
        const f32 t = life[i] > 0.0f ? clamp01(age[i] / life[i]) : 1.0f;
        color[i] = lerpRgba8(m.colorStart, m.colorEnd, t);
      }
    }
  }

  // 4) Mortas neste bloco (a remocao de fato e feita depois, em ParticlePool::compactDead).
  u32 dead = 0;
  for (size_t i = b; i < end; ++i) dead += (age[i] >= life[i]) ? 1u : 0u;
  return dead;
}

}  // namespace

// Cria `count` particulas no fim da pool. Cada uma sorteia tudo a partir do seu indice global.
void CpuBackend::spawn(EmitterComponent& e, u32 count) {
  if (count == 0) return;
  const EmitterDesc& d = e.desc;
  const SpawnDesc& s = d.spawn;
  ParticlePool& p = e.pool;
  const u32 first = p.append(count);   // reserva as linhas; o trabalho abaixo preenche [first, first + count)

  const u64 base = e.spawnedTotal;      // indice global da primeira particula deste lote
  const u64 seed = s.seed;
  const f32 coneDeg = std::clamp(s.coneDeg, 0.0f, 180.0f);
  const f32 cosCone = std::cos(coneDeg * kPi / 180.0f);
  const f32 lifeSpan = s.lifeMax - s.lifeMin;
  const f32 speedSpan = s.speedMax - s.speedMin;
  const f32 sizeSpan = s.sizeMax - s.sizeMin;

  f32* px = p.px.data();
  f32* py = p.py.data();
  f32* pz = p.pz.data();
  f32* vx = p.vx.data();
  f32* vy = p.vy.data();
  f32* vz = p.vz.data();
  f32* age = p.age.data();
  f32* life = p.life.data();
  f32* size0 = p.size0.data();
  f32* size = p.size.data();
  f32* stretch = p.stretch.data();
  u32* color = p.color.data();

  tool::parallelFor(count, kGrain, [&](size_t b, size_t end) {
    for (size_t i = b; i < end; ++i) {
      const u32 row = first + static_cast<u32>(i);
      // Hash da particula: depende so da semente do emissor e do indice global (nao da thread nem da linha).
      const u64 h = mix64(seed ^ mix64(base + static_cast<u64>(i)));

      // Posicao: origem + deslocamento da forma. Cada canal usa um sorteio proprio (k = 0..5).
      f32 x = d.origin.x, y = d.origin.y, z = d.origin.z;
      if (s.shape == EmitShape::Sphere) {
        f32 dx, dy, dz;
        coneDirection(unitAt(h, 0), unitAt(h, 1), -1.0f, dx, dy, dz);   // direcao uniforme na esfera
        const f32 r = s.radius * std::cbrt(unitAt(h, 2));                 // raiz cubica: uniforme no volume
        x += dx * r;
        y += dy * r;
        z += dz * r;
      } else if (s.shape == EmitShape::Box) {
        x += (2.0f * unitAt(h, 3) - 1.0f) * s.boxHalf.x;
        y += (2.0f * unitAt(h, 4) - 1.0f) * s.boxHalf.y;
        z += (2.0f * unitAt(h, 5) - 1.0f) * s.boxHalf.z;
      }

      // Velocidade: direcao sorteada no cone (canais 6 e 7) e modulo entre speedMin e speedMax (canal 8).
      f32 dx, dy, dz;
      coneDirection(unitAt(h, 6), unitAt(h, 7), cosCone, dx, dy, dz);
      const f32 speed = s.speedMin + speedSpan * unitAt(h, 8);

      px[row] = x;
      py[row] = y;
      pz[row] = z;
      vx[row] = dx * speed;
      vy[row] = dy * speed;
      vz[row] = dz * speed;
      age[row] = 0.0f;
      life[row] = s.lifeMin + lifeSpan * unitAt(h, 9);
      const f32 sz = s.sizeMin + sizeSpan * unitAt(h, 10);
      size0[row] = sz;
      size[row] = sz;
      stretch[row] = 0.0f;   // linha reaproveitada: o rastro comeca zerado
      color[row] = s.color;
    }
  });
}

// Avanca o emissor: integra em blocos paralelos, conta as mortas e compacta (serial) so se houver mortas.
void CpuBackend::simulate(EmitterComponent& e, f32 dt) {
  ParticlePool& p = e.pool;
  const u32 n = p.alive();
  if (n == 0 || !(dt > 0.0f)) return;

  const std::vector<ModuleDesc>& mods = e.desc.modules;

  // Campos que mudam a velocidade (fluido e ruido) rodam antes da integracao; sao serias sobre a pool.
  for (const ModuleDesc& m : mods) {
    if (m.kind == ModuleKind::Fluid) fields::fluidStep(p, m, dt);
    else if (m.kind == ModuleKind::Noise) fields::noiseStep(p, m, dt);
  }

  std::atomic<u32> dead{0};
  tool::parallelFor(n, kGrain, [&](size_t b, size_t end) {
    const u32 d = integrateRows(mods, p, b, end, dt);
    if (d > 0) dead.fetch_add(d, std::memory_order_relaxed);
  });

  // Rastro das faiscas usa a velocidade ja integrada deste passo.
  for (const ModuleDesc& m : mods) {
    if (m.kind == ModuleKind::Stretch) fields::stretchStep(p, m.stretchFactor);
  }

  // Sem nenhuma morta, a compactacao (que e serial) nao roda: o caso comum com vida longa custa so a integracao.
  if (dead.load(std::memory_order_relaxed) > 0) e.killed += p.compactDead();
}

// Instancia unica (sem estado interno, entao e segura para todos os mundos).
CpuBackend& cpuBackend() {
  static CpuBackend instance;
  return instance;
}

} // namespace tool::particles_ecs
