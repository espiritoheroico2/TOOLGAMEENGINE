#pragma once
// Iluminacao global sem ray tracing de GPU: a grade de sondas da Light Prism (Rt/ProbeGrid) calculada numa thread propria.
// A thread principal so entrega uma copia leve da cena (submit) e recebe o buffer pronto (tryTake); ela nunca transforma
// triangulos, nunca monta BVH e nunca espera. Quando a grade converge a thread dorme: cena parada custa zero de CPU.
// Sem RHI aqui: o GpuRenderer sobe o buffer e o gi_probes.hlsl le. Plano: docs/planos/68_GI_SONDAS_E_GTAO.md.
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#include "LightPrism/Rt/Bvh.hpp"
#include "LightPrism/Rt/ProbeGrid.hpp"

#if defined(_WIN32)
extern "C" __declspec(dllimport) void* __stdcall GetCurrentThread(void);
extern "C" __declspec(dllimport) int __stdcall SetThreadPriority(void*, int);
#endif

namespace tool {

// Copia imutavel da geometria de uma malha, compartilhada entre as fotos da cena.
struct GiMesh {
  std::vector<LightPrism::Vec3> pos;
  std::vector<std::uint32_t> idx;
  LightPrism::Rt::Aabb box;   // caixa local
  void computeBox() { box = {}; for (const auto& p : pos) box.Grow(p); }
};

struct GiInstance {
  std::shared_ptr<const GiMesh> mesh;
  std::array<float, 12> mat{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};   // 3 linhas de 4: p' = M * (p, 1)
  LightPrism::Vec3 albedo{0.8f, 0.8f, 0.8f};
  LightPrism::Vec3 emissive{0.f, 0.f, 0.f};
};

struct GiLightState {
  std::vector<LightPrism::Rt::ProbeLight> lights;
  LightPrism::Vec3 sky{0.f, 0.f, 0.f};             // ambiente uniforme da cena (radiancia)
  LightPrism::Vec3 sunToLight{0.f, 1.f, 0.f};
  LightPrism::Vec3 sunIrradiance{0.f, 0.f, 0.f};   // cor x intensidade, a mesma da luz direta (o /pi fica na ProbeGrid)
};

// Mudou de forma visivel? Menos de 2% de cor, 1 cm ou meio grau nao valem refazer a grade.
inline bool giLightChanged(const GiLightState& a, const GiLightState& b) {
  auto color = [](const LightPrism::Vec3& x, const LightPrism::Vec3& y) {
    const float m = std::max({x.x, x.y, x.z, y.x, y.y, y.z});
    return std::max({std::fabs(x.x - y.x), std::fabs(x.y - y.y), std::fabs(x.z - y.z)}) > 0.02f * m;
  };
  auto dir = [](const LightPrism::Vec3& x, const LightPrism::Vec3& y) { return LightPrism::Length(x - y) > 0.009f; };
  if (a.lights.size() != b.lights.size() || color(a.sky, b.sky) || color(a.sunIrradiance, b.sunIrradiance) || dir(a.sunToLight, b.sunToLight)) return true;
  for (std::size_t i = 0; i < a.lights.size(); ++i) {
    const auto &p = a.lights[i], &q = b.lights[i];
    if (LightPrism::Length(p.position - q.position) > 0.01f || std::fabs(p.radius - q.radius) > 0.02f * p.radius || color(p.colorIntensity, q.colorIntensity) ||
        dir(p.direction, q.direction) || std::fabs(p.spotScale - q.spotScale) > 0.02f * p.spotScale || std::fabs(p.spotOffset - q.spotOffset) > 0.02f * std::fabs(p.spotOffset) + 1e-3f) return true;
  }
  return false;
}

// Decide se um objeto esta parado o bastante para entrar na grade. Novo: entra na hora. Moveu: sai e espera `need` checagens iguais para
// voltar; cada vez que volta a se mover a espera dobra (ate `maxNeed`), e zera depois de um bom tempo parado.
class RestTracker {
public:
  bool step(std::uint64_t hash, int maxNeed) {
    if (!known_) { known_ = true; hash_ = hash; still_ = need_ = 0; return true; }
    if (hash != hash_) {
      if (resting()) need_ = need_ == 0 ? 2 : need_ * 2;
      hash_ = hash; still_ = 0;
    } else if (still_ < 1000) ++still_;
    need_ = std::min(need_, maxNeed);
    if (still_ > 4 * maxNeed) need_ = 0;
    return resting();
  }
  bool resting() const { return still_ >= need_; }
private:
  std::uint64_t hash_ = 0;
  int still_ = 0, need_ = 0;
  bool known_ = false;
};

struct GiPublished {
  std::vector<std::uint32_t> packed;   // LightPrism::Rt::kProbeGpuUints por sonda (ProbeGrid::PackGpu)
  LightPrism::Vec3 origin{0.f, 0.f, 0.f};
  float spacing = 2.f;
  std::uint32_t nx = 0, ny = 0, nz = 0;
  std::uint64_t generation = 0;
  std::uint64_t request = 0;   // ultimo pedido (geometria, luz ou camera) que esta grade ja levou em conta
  std::uint32_t triangles = 0, dead = 0;
  bool truncated = false;   // a cena passou do teto de triangulos: os objetos mais distantes ficaram fora
  bool converged = false;
};

struct GiProbesDesc {
  std::uint32_t nx = 16, ny = 8, nz = 16;
  float spacing = 2.f;
  std::uint32_t raysPerProbe = 64, maxSamples = 48;
  std::uint32_t maxTriangles = 400000;
  std::uint32_t budgetPerStep = 32;
  float smoothTau = 0.18f;
  bool operator==(const GiProbesDesc&) const = default;
};

// Hash de um objeto da cena das sondas: forma (ponteiro da malha), lugar, cor e emissao. Igual = a grade nao precisa saber da diferenca.
inline std::uint64_t giInstanceKey(const GiInstance& g) {
  std::uint64_t h = reinterpret_cast<std::uintptr_t>(g.mesh.get()) * 0x9E3779B97F4A7C15ull;
  auto mix = [&](float f) { std::uint32_t w; std::memcpy(&w, &f, 4); h = (h ^ w) * 1099511628211ull; };
  for (float f : g.mat) mix(f);
  mix(g.albedo.x); mix(g.albedo.y); mix(g.albedo.z); mix(g.emissive.x); mix(g.emissive.y); mix(g.emissive.z);
  return h;
}

// Caixa no mundo de um objeto (8 cantos da caixa local).
inline LightPrism::Rt::Aabb giWorldBox(const GiInstance& i) {
  LightPrism::Rt::Aabb b;
  const auto& l = i.mesh->box;
  const auto& m = i.mat;
  for (int k = 0; k < 8; ++k) {
    const LightPrism::Vec3 p{(k & 1) ? l.hi.x : l.lo.x, (k & 2) ? l.hi.y : l.lo.y, (k & 4) ? l.hi.z : l.lo.z};
    b.Grow(LightPrism::Vec3{m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7], m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]});
  }
  return b;
}

// Caixa que cobre o que mudou entre duas cenas (objetos que existem so numa delas). false = nada mudou ou nao ha cena anterior.
inline bool giChangedBounds(const std::vector<GiInstance>& a, const std::vector<GiInstance>& b, LightPrism::Rt::Aabb& out) {
  if (a.empty()) return false;
  auto keys = [](const std::vector<GiInstance>& v) {
    std::vector<std::pair<std::uint64_t, std::uint32_t>> k;
    k.reserve(v.size());
    for (std::uint32_t i = 0; i < v.size(); ++i) if (v[i].mesh && !v[i].mesh->pos.empty()) k.push_back({giInstanceKey(v[i]), i});
    std::sort(k.begin(), k.end());
    return k;
  };
  const auto ka = keys(a), kb = keys(b);
  out = {};
  bool any = false;
  std::size_t x = 0, y = 0;
  auto take = [&](const GiInstance& g) { const auto bx = giWorldBox(g); out.Grow(bx.lo); out.Grow(bx.hi); any = true; };
  while (x < ka.size() || y < kb.size()) {
    if (y >= kb.size() || (x < ka.size() && ka[x].first < kb[y].first)) take(a[ka[x++].second]);
    else if (x >= ka.size() || kb[y].first < ka[x].first) take(b[kb[y++].second]);
    else { ++x; ++y; }
  }
  return any;
}

// Um passo de rolagem: anda no maximo 1 celula por eixo em direcao ao alvo (valores da celula ficam, so a borda nova e calculada).
// Salto longo (teleporte, primeira grade): vai direto, andar celula a celula so atrasaria.
inline LightPrism::Vec3 giStepOrigin(const LightPrism::Vec3& cur, const LightPrism::Vec3& target, float spacing, int jumpCells = 4) {
  const int kx = static_cast<int>(std::lround((target.x - cur.x) / spacing)), ky = static_cast<int>(std::lround((target.y - cur.y) / spacing)),
            kz = static_cast<int>(std::lround((target.z - cur.z) / spacing));
  if (std::max({std::abs(kx), std::abs(ky), std::abs(kz)}) > jumpCells) return target;
  return cur + LightPrism::Vec3{static_cast<float>(std::clamp(kx, -1, 1)), static_cast<float>(std::clamp(ky, -1, 1)), static_cast<float>(std::clamp(kz, -1, 1))} * spacing;
}

class GiProbes {
public:
  GiProbes() = default;
  // Na saida espera as threads antigas: uma thread solta montando BVH durante o fim do processo pode travar o fechamento.
  ~GiProbes() { stop(); for (std::thread& t : old_) if (t.joinable()) t.join(); }
  GiProbes(const GiProbes&) = delete;
  GiProbes& operator=(const GiProbes&) = delete;

  void start(const GiProbesDesc& d) {
    stop();
    d_ = d;
    viewSet_ = false; settled_ = true;
    job_ = std::make_shared<Job>(d);
    thr_ = std::thread([j = job_] { j->run(); });
  }
  // Nao espera a thread: pede para parar e solta o trabalho. A thread velha termina sozinha (no maximo uma BVH ou uma fatia de sondas) e o
  // resultado dela e descartado, porque a thread principal passa a falar so com o trabalho novo.
  void stop() {
    if (job_) job_->requestStop();
    job_.reset();
    if (thr_.joinable()) old_.push_back(std::move(thr_));   // sem join aqui: so no destrutor
  }
  bool running() const { return job_ != nullptr; }
  const GiProbesDesc& desc() const { return d_; }

  // Geometria nova (objetos, malhas, cores). So a ultima entrega conta; as que a thread nao chegou a ler sao descartadas.
  void submitGeometry(std::vector<GiInstance>&& inst) {
    if (!job_) return;
    { std::lock_guard<std::mutex> lk(job_->in_); job_->geo_ = std::make_unique<std::vector<GiInstance>>(std::move(inst)); ++job_->asked_; }
    settled_ = false;
    job_->cv_.notify_one();
  }
  // Luz nova (sol, ceu, ponto e spot): nao refaz a BVH.
  void submitLight(GiLightState&& l) {
    if (!job_) return;
    { std::lock_guard<std::mutex> lk(job_->in_); job_->light_ = std::make_unique<GiLightState>(std::move(l)); ++job_->asked_; }
    settled_ = false;
    job_->cv_.notify_one();
  }
  // Pode ser chamada todo quadro: so acorda a thread quando a camera passa de 0,75 celula do centro da grade (antes de sair do miolo).
  // A thread rola a grade uma celula por vez ate o alvo.
  void setView(const LightPrism::Vec3& cam) {
    if (!job_) return;
    const LightPrism::Vec3 o = job_->originFor(cam);
    if (viewSet_) {
      const float s = d_.spacing;
      auto need = [&](float ov, float org, std::uint32_t n, float c) {
        const float ctr = org + std::floor(static_cast<float>(n) * 0.5f) * s;   // centro atual da grade neste eixo
        return std::fabs(ov - org) > 0.5f * s && std::fabs(c - ctr) > 0.75f * s;
      };
      if (!need(o.x, origin_.x, d_.nx, cam.x) && !need(o.y, origin_.y, d_.ny, cam.y) && !need(o.z, origin_.z, d_.nz, cam.z)) return;
    }
    viewSet_ = true; origin_ = o;
    { std::lock_guard<std::mutex> lk(job_->in_); job_->newOrigin_ = o; job_->newCam_ = cam; job_->moved_ = true; ++job_->asked_; }
    settled_ = false;
    job_->cv_.notify_one();
  }
  // Nao bloqueia: se a thread estiver publicando agora, fica para o proximo quadro.
  bool tryTake(GiPublished& out) {
    if (!job_) return false;
    std::unique_lock<std::mutex> lk(job_->outMx_, std::try_to_lock);
    if (!lk.owns_lock() || !job_->hasPub_) return false;
    std::swap(out, job_->pub_);
    job_->hasPub_ = false;
    settled_ = out.converged && out.request == job_->asked_;
    return true;
  }
  // true = a ultima grade retirada ja responde a tudo que foi pedido e convergiu: nao ha imagem nova a esperar.
  bool settled() const { return settled_; }

private:
  // Tudo que a thread toca fica aqui, num bloco que a thread segura por shared_ptr: o GiProbes pode soltar um trabalho sem esperar por ele.
  struct Job {
    explicit Job(const GiProbesDesc& d) : d_(d) {}
    const GiProbesDesc d_;
    std::atomic<bool> stop_{false};
    std::mutex in_;
    std::condition_variable cv_;
    std::unique_ptr<std::vector<GiInstance>> geo_;
    std::unique_ptr<GiLightState> light_;
    LightPrism::Vec3 newOrigin_{}, newCam_{};
    bool moved_ = false;
    std::uint64_t asked_ = 0;   // escrito so pela thread principal, com in_ tomado
    std::mutex outMx_;
    GiPublished pub_;
    bool hasPub_ = false;

    void requestStop() { { std::lock_guard<std::mutex> lk(in_); stop_ = true; } cv_.notify_all(); }

    LightPrism::Vec3 originFor(const LightPrism::Vec3& c) const {
      auto axis = [&](float v, std::uint32_t n) { return (std::floor(v / d_.spacing + 0.5f) - std::floor(static_cast<float>(n) * 0.5f)) * d_.spacing; };
      // Fora dos multiplos redondos: piso, paredes e teto costumam estar em metros inteiros, e sonda em cima de superficie enxerga mal.
      const LightPrism::Vec3 shift{0.4f * d_.spacing, 0.3f * d_.spacing, 0.4f * d_.spacing};
      return LightPrism::Vec3{axis(c.x - shift.x, d_.nx), axis(c.y - shift.y, d_.ny), axis(c.z - shift.z, d_.nz)} + shift;
    }
    static LightPrism::Vec3 xform(const std::array<float, 12>& m, const LightPrism::Vec3& p) {
      return {m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7], m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]};
    }
    static float distanceTo(const GiInstance& i, const LightPrism::Vec3& c) {   // da camera ate a caixa do objeto (0 = dentro)
      const LightPrism::Rt::Aabb b = giWorldBox(i);
      const float dx = std::max({b.lo.x - c.x, 0.f, c.x - b.hi.x}), dy = std::max({b.lo.y - c.y, 0.f, c.y - b.hi.y}), dz = std::max({b.lo.z - c.z, 0.f, c.z - b.hi.z});
      return dx * dx + dy * dy + dz * dz;
    }

    void run() {
      using namespace LightPrism::Rt;
      using Clock = std::chrono::steady_clock;
#if defined(_WIN32)
      SetThreadPriority(GetCurrentThread(), -1);   // abaixo do normal: nunca disputa com o quadro
#endif
      ProbeGrid grid;
      { ProbeGridDesc g; g.nx = d_.nx; g.ny = d_.ny; g.nz = d_.nz; g.spacing = d_.spacing; g.raysPerProbe = d_.raysPerProbe;
        g.maxSamples = d_.maxSamples; g.classify = true; g.invalidateRadius = 4.f * d_.spacing; g.TightVisibility(); grid.Init(g); }
      Bvh bvh;
      std::vector<Triangle> tris;
      std::vector<std::uint32_t> triInst;
      std::vector<GiInstance> inst;
      GiLightState light;
      LightPrism::Vec3 cam{}, target{};
      bool haveGeo = false, haveLight = false, first = true, truncated = false, dirty = false, scrolling = false, smoothing = false;
      std::uint64_t gen = 0, request = 0;
      Clock::time_point lastPub{};
      const std::uint32_t keep = std::max(1u, d_.maxSamples / 2u);   // mudanca sem relacao com a sonda: so volta ao meio da media, sem reabrir tudo

      ProbeEnvironment env;
      env.triangles = &tris;
      env.albedo = [&](std::uint32_t t) { return inst[triInst[t]].albedo; };
      env.emissive = [&](std::uint32_t t) { return inst[triInst[t]].emissive; };
      env.sky = [&](const LightPrism::Vec3&) { return light.sky; };

      for (;;) {
        std::unique_ptr<std::vector<GiInstance>> geo;
        std::unique_ptr<GiLightState> nl;
        {
          std::unique_lock<std::mutex> lk(in_);
          cv_.wait(lk, [&] { return stop_ || geo_ || light_ || moved_ || scrolling || smoothing || (haveGeo && haveLight && (dirty || !grid.IsConverged())); });
          if (stop_) return;
          geo = std::move(geo_); nl = std::move(light_); request = asked_;
          if (moved_) { target = newOrigin_; cam = newCam_; moved_ = false; scrolling = true; }
        }
        if (scrolling) {
          const LightPrism::Vec3 cur = grid.Desc().origin;
          const LightPrism::Vec3 next = giStepOrigin(cur, target, d_.spacing);
          grid.Recenter(next);
          const LightPrism::Vec3 now = grid.Desc().origin;
          scrolling = std::fabs(target.x - now.x) > 0.5f * d_.spacing || std::fabs(target.y - now.y) > 0.5f * d_.spacing || std::fabs(target.z - now.z) > 0.5f * d_.spacing;
          dirty = true;
        }
        if (nl) {
          light = std::move(*nl); haveLight = true;
          env.lights = &light.lights; env.sunToLight = light.sunToLight; env.sunIrradiance = light.sunIrradiance;
          grid.Touch(keep); dirty = true;
        }
        if (geo) {
          LightPrism::Rt::Aabb changed;
          const bool region = giChangedBounds(inst, *geo, changed);
          inst = std::move(*geo); haveGeo = true;
          if (!buildScene(inst, cam, tris, triInst, truncated)) return;
          if (tris.empty()) bvh = Bvh{}; else bvh.Build(tris, BvhBuild::BinnedSah);
          grid.Touch(keep);
          if (region) grid.InvalidateRegion(changed);   // so as sondas perto do que mudou; o valor mostrado segue ate a nova chegar
          dirty = true;
        }
        if (!haveGeo || !haveLight) continue;

        if (!grid.IsConverged()) {
          grid.Update(bvh, env, d_.budgetPerStep);   // fatia pequena: pedido novo ou parada sao vistos em poucos ms
          dirty = true;
        }
        const bool done = grid.IsConverged() && !scrolling;
        if (first && grid.InvalidCount() != 0) continue;   // a primeira imagem ja sai com a grade inteira
        if (!first && !done) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        const auto now = Clock::now();
        if (!first && (!done || smoothing) && now - lastPub < std::chrono::milliseconds(20)) {
          if (done) std::this_thread::sleep_for(std::chrono::milliseconds(8));   // so falta a suavizacao: nao gira em vazio
          continue;
        }
        GiPublished p;
        const float dt = first ? 1.f : std::chrono::duration<float>(now - lastPub).count();
        smoothing = grid.PackGpuSmooth(p.packed, ProbeGrid::SmoothAlpha(dt, d_.smoothTau), dt);   // histerese temporal: ~90% em 0,4 s, sem salto
        p.origin = grid.Desc().origin; p.spacing = d_.spacing; p.nx = d_.nx; p.ny = d_.ny; p.nz = d_.nz;
        p.generation = ++gen; p.request = request; p.truncated = truncated; p.converged = done && !smoothing;
        p.triangles = static_cast<std::uint32_t>(tris.size()); p.dead = grid.DeadCount();
        { std::lock_guard<std::mutex> lk(outMx_); std::swap(pub_, p); hasPub_ = true; }
        lastPub = now; first = false; dirty = smoothing || scrolling;
      }
    }

    // Triangulos no mundo, dos objetos mais proximos para os mais distantes ate o teto. false = pediram para parar.
    bool buildScene(const std::vector<GiInstance>& inst, const LightPrism::Vec3& cam, std::vector<LightPrism::Rt::Triangle>& tris,
                    std::vector<std::uint32_t>& triInst, bool& truncated) {
      tris.clear(); triInst.clear(); truncated = false;
      std::vector<std::pair<float, std::uint32_t>> order;
      order.reserve(inst.size());
      for (std::uint32_t i = 0; i < inst.size(); ++i) if (inst[i].mesh && inst[i].mesh->idx.size() >= 3) order.push_back({distanceTo(inst[i], cam), i});
      std::sort(order.begin(), order.end());
      for (const auto& o : order) {
        if (stop_) return false;
        const GiInstance& in = inst[o.second];
        const auto& m = in.mat;
        const auto& ix = in.mesh->idx;
        if (tris.size() + ix.size() / 3 > d_.maxTriangles) { truncated = true; continue; }
        // Escala negativa inverte o sentido das faces; a grade usa esse sentido para achar sondas dentro de objetos.
        const float det = m[0] * (m[5] * m[10] - m[6] * m[9]) - m[1] * (m[4] * m[10] - m[6] * m[8]) + m[2] * (m[4] * m[9] - m[5] * m[8]);
        for (std::size_t t = 0; t + 2 < ix.size(); t += 3) {
          LightPrism::Rt::Triangle w{xform(m, in.mesh->pos[ix[t]]), xform(m, in.mesh->pos[ix[t + 1]]), xform(m, in.mesh->pos[ix[t + 2]])};
          if (det < 0.f) std::swap(w.v1, w.v2);
          tris.push_back(w); triInst.push_back(o.second);
        }
      }
      return true;
    }
  };

  GiProbesDesc d_;
  std::shared_ptr<Job> job_;
  std::thread thr_;
  std::vector<std::thread> old_;   // threads de trabalhos descartados (terminam sozinhas)
  // So a thread principal usa: centro pedido por ultimo
  LightPrism::Vec3 origin_{};
  bool viewSet_ = false, settled_ = true;
};

}  // namespace tool
