#pragma once

// Fluid mechanics: sistema de emissores e fluido por particulas (estilo Niagara, mas em C++ puro).
// Parte pura (sem SDL, sem ECS): emissores, particulas, grade espacial e um passo SPH (Smoothed Particle Hydrodynamics).
//
// Modelo: cada emissor cria particulas em taxa constante (rate por segundo) com vida, velocidade inicial e espalhamento.
// Todas as particulas de todos os emissores entram numa mesma simulacao de fluido: densidade e pressao (kernel poly6 e spiky),
// viscosidade, gravidade e colisao com uma caixa (chao e paredes). A simulacao e deterministica (mesma entrada, mesmo resultado).
//
// Limites desta versao: o passo e O(n) com grade espacial, mas sem paralelismo; o desenho usa as particulas como quads
// (o Light Prism desenha) e o acoplamento com a fisica do Newtoon ainda nao existe.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace editor::fluid {

struct Vec3 {
  float x = 0.f, y = 0.f, z = 0.f;
};
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// Emissor: cria particulas na posicao `pos`, espalhadas dentro de um cone (spread, em graus) com velocidade `speed`.
struct Emitter {
  Vec3 pos{};
  float rate = 50.f;       // particulas por segundo
  float life = 2.f;        // vida em segundos
  float speed = 2.f;       // velocidade inicial (m/s)
  float spread = 20.f;     // espalhamento do cone (graus, 0 = so para cima)
  bool on = true;          // emissor ligado
  float accum = 0.f;       // acumulador de frações de particula entre quadros (interno)
};

struct Particle {
  Vec3 p{}, v{};
  float life = 0.f;        // tempo restante (s); <= 0 = morta
  float density = 0.f, pressure = 0.f;   // calculados no passo SPH
};

// Parametros do fluido (SPH). h = raio do kernel; restDensity = densidade de repouso; stiffness = rigidez da pressao.
struct Settings {
  float h = 0.25f;
  float mass = 1.f;
  float restDensity = 1.f;
  float stiffness = 30.f;
  float viscosity = 0.05f;
  Vec3 gravity{0.f, -9.8f, 0.f};
  Vec3 boxMin{-2.f, 0.f, -2.f}, boxMax{2.f, 4.f, 2.f};   // caixa de colisao (chao em boxMin.y)
  float bounce = 0.3f;     // quanto a velocidade volta ao bater na caixa (0..1)
  std::size_t capacity = 4000;
};

class Sim {
 public:
  Settings cfg;
  std::vector<Emitter> emitters;
  std::vector<Particle> ps;

  // Quantas particulas vivas existem.
  std::size_t alive() const { return static_cast<std::size_t>(std::count_if(ps.begin(), ps.end(), [](const Particle& q) { return q.life > 0.f; })); }

  // Um passo de tempo: emite, calcula densidade e pressao, aplica forcas, move e trata a colisao. dt <= 0 nao faz nada.
  void step(float dt) {
    if (!(dt > 0.f) || !std::isfinite(dt)) return;
    spawn(dt);
    const std::size_t n = ps.size();
    if (n == 0) return;
    // Grade espacial: a celula tem tamanho h, entao so os vizinhos de 27 celulas podem estar dentro do raio.
    const float h = std::max(cfg.h, 1e-4f);
    std::unordered_map<std::uint64_t, std::vector<std::size_t>> grid;
    grid.reserve(n);
    auto cellOf = [&](Vec3 p) {
      const auto cx = static_cast<std::int32_t>(std::floor(p.x / h)), cy = static_cast<std::int32_t>(std::floor(p.y / h)), cz = static_cast<std::int32_t>(std::floor(p.z / h));
      return key(cx, cy, cz);
    };
    for (std::size_t i = 0; i < n; ++i) if (ps[i].life > 0.f) grid[cellOf(ps[i].p)].push_back(i);
    // Densidade e pressao.
    const float h2 = h * h;
    const float poly6 = 315.f / (64.f * 3.14159265f * std::pow(h, 9.f));
    for (std::size_t i = 0; i < n; ++i) {
      if (ps[i].life <= 0.f) continue;
      float rho = 0.f;
      forNeighbours(i, h, grid, [&](std::size_t j, float r2) {
        const float d = h2 - r2;
        rho += cfg.mass * poly6 * d * d * d;
        (void)j;
      });
      ps[i].density = rho;
      ps[i].pressure = std::max(0.f, cfg.stiffness * (rho - cfg.restDensity));   // so pressao positiva (fluido nao puxa)
    }
    // Forcas: pressao (gradiente spiky) e viscosidade. Acelera a velocidade; a gravidade entra junto.
    const float spiky = -45.f / (3.14159265f * std::pow(h, 6.f));
    const float visc = 45.f / (3.14159265f * std::pow(h, 6.f));
    std::vector<Vec3> acc(n);
    for (std::size_t i = 0; i < n; ++i) {
      if (ps[i].life <= 0.f) continue;
      Vec3 f{};
      forNeighbours(i, h, grid, [&](std::size_t j, float r2) {
        if (j == i || ps[j].density <= 1e-9f) return;
        const float r = std::sqrt(r2);
        const Vec3 dir = r > 1e-6f ? (ps[i].p - ps[j].p) * (1.f / r) : Vec3{0.f, 1.f, 0.f};   // sem posicao igual: empurra para cima
        const float pr = (h - r) * (h - r);
        const float pTerm = (ps[i].pressure + ps[j].pressure) / (2.f * ps[j].density);
        f = f + dir * (cfg.mass * pTerm * spiky * pr);
        f = f + (ps[j].v - ps[i].v) * (cfg.viscosity * cfg.mass / ps[j].density * visc * (h - r));
      });
      const float invRho = ps[i].density > 1e-9f ? 1.f / ps[i].density : 0.f;
      acc[i] = cfg.gravity + f * invRho;
    }
    // Integracao semi-implicita e colisao com a caixa.
    for (std::size_t i = 0; i < n; ++i) {
      Particle& q = ps[i];
      if (q.life <= 0.f) continue;
      q.v = q.v + acc[i] * dt;
      q.p = q.p + q.v * dt;
      collide(q);
      q.life -= dt;
    }
  }

 private:
  // Emite particulas dos emissores ligados (rate por segundo), reusando as posicoes mortas; respeita a capacidade.
  void spawn(float dt) {
    for (Emitter& e : emitters) {
      if (!e.on || e.rate <= 0.f) continue;
      e.accum += e.rate * dt;
      while (e.accum >= 1.f) {
        e.accum -= 1.f;
        Particle* slot = nullptr;
        for (Particle& q : ps) if (q.life <= 0.f) { slot = &q; break; }
        if (!slot) {
          if (ps.size() >= cfg.capacity) break;   // teto: o emissor para quando a pool esta cheia
          ps.emplace_back();
          slot = &ps.back();
        }
        // Direcao deterministica dentro do cone: um angulo por indice (sem sorteio, para o teste ser repetivel).
        const float k = static_cast<float>(ps.size()) * 0.61803f;
        const float ang = (k - std::floor(k)) * 6.2831853f;
        const float t = std::min(e.spread, 89.f) * 3.14159265f / 180.f * (0.5f + 0.5f * std::fabs(std::sin(k * 3.7f)));
        Vec3 dir{std::sin(t) * std::cos(ang), std::cos(t), std::sin(t) * std::sin(ang)};
        slot->p = e.pos;
        slot->v = dir * e.speed;
        slot->life = e.life;
        slot->density = 0.f;
        slot->pressure = 0.f;
      }
    }
  }

  // Empurra a particula para dentro da caixa, invertendo e amortecendo a velocidade do lado batido.
  void collide(Particle& q) const {
    auto clampAxis = [&](float& p, float& v, float lo, float hi) {
      if (p < lo) { p = lo; v = std::fabs(v) * cfg.bounce; }
      if (p > hi) { p = hi; v = -std::fabs(v) * cfg.bounce; }
    };
    clampAxis(q.p.x, q.v.x, cfg.boxMin.x, cfg.boxMax.x);
    clampAxis(q.p.y, q.v.y, cfg.boxMin.y, cfg.boxMax.y);
    clampAxis(q.p.z, q.v.z, cfg.boxMin.z, cfg.boxMax.z);
  }

  static std::uint64_t key(std::int32_t x, std::int32_t y, std::int32_t z) {
    // Chave de celula: 21 bits por eixo (offset para positivo). Colisao de chave e rara e so afeta a precisao, nunca a memoria.
    const auto enc = [](std::int32_t v) { return static_cast<std::uint64_t>(static_cast<std::uint32_t>(v + (1 << 20)) & 0x1FFFFFu); };
    return enc(x) | (enc(y) << 21) | (enc(z) << 42);
  }

  // Chama fn(j, r2) para cada particula viva j (inclusive i) dentro do raio h, olhando as 27 celulas vizinhas.
  template <class F>
  void forNeighbours(std::size_t i, float h, const std::unordered_map<std::uint64_t, std::vector<std::size_t>>& grid, F&& fn) const {
    const Vec3 p = ps[i].p;
    const auto cx = static_cast<std::int32_t>(std::floor(p.x / h)), cy = static_cast<std::int32_t>(std::floor(p.y / h)), cz = static_cast<std::int32_t>(std::floor(p.z / h));
    for (std::int32_t dx = -1; dx <= 1; ++dx)
      for (std::int32_t dy = -1; dy <= 1; ++dy)
        for (std::int32_t dz = -1; dz <= 1; ++dz) {
          auto it = grid.find(key(cx + dx, cy + dy, cz + dz));
          if (it == grid.end()) continue;
          for (std::size_t j : it->second) {
            const Vec3 d = p - ps[j].p;
            const float r2 = dot(d, d);
            if (r2 < h * h) fn(j, r2);
          }
        }
  }
};

}  // namespace editor::fluid
