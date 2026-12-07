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
  bool operator==(const GiProbesDesc&) const = default;
};

class GiProbes {
public:
  GiProbes() = default;
  ~GiProbes() { stop(); }
  GiProbes(const GiProbes&) = delete;
  GiProbes& operator=(const GiProbes&) = delete;

  void start(const GiProbesDesc& d) {
    stop();
    d_ = d;
    stop_ = false; geo_.reset(); light_.reset(); moved_ = false; hasPub_ = false; viewSet_ = false;
    asked_ = 0; settled_ = true;
    worker_ = std::thread([this] { run(); });
  }
  // Espera a thread sair. Pior caso: o tempo de montar uma BVH que ja tinha comecado.
  void stop() {
    { std::lock_guard<std::mutex> lk(in_); stop_ = true; }
    cv_.notify_all();
    if (worker_.joinable()) worker_.join();
  }
  bool running() const { return worker_.joinable(); }
  const GiProbesDesc& desc() const { return d_; }

  // Geometria nova (objetos, malhas, cores). So a ultima entrega conta; as que a thread nao chegou a ler sao descartadas.
  void submitGeometry(std::vector<GiInstance>&& inst) {
    { std::lock_guard<std::mutex> lk(in_); geo_ = std::make_unique<std::vector<GiInstance>>(std::move(inst)); ++asked_; }
    settled_ = false;
    cv_.notify_one();
  }
  // Luz nova (sol, ceu, ponto e spot): nao refaz a BVH.
  void submitLight(GiLightState&& l) {
    { std::lock_guard<std::mutex> lk(in_); light_ = std::make_unique<GiLightState>(std::move(l)); ++asked_; }
    settled_ = false;
    cv_.notify_one();
  }
  // Pode ser chamada todo quadro: so acorda a thread quando a camera se afasta mais de uma celula do centro da grade.
  void setView(const LightPrism::Vec3& cam) {
    const LightPrism::Vec3 o = originFor(cam);
    const float lim = d_.spacing * 1.5f;
    if (viewSet_ && std::fabs(o.x - origin_.x) < lim && std::fabs(o.y - origin_.y) < lim && std::fabs(o.z - origin_.z) < lim) return;
    viewSet_ = true; origin_ = o;
    { std::lock_guard<std::mutex> lk(in_); newOrigin_ = o; newCam_ = cam; moved_ = true; ++asked_; }
    settled_ = false;
    cv_.notify_one();
  }
  // Nao bloqueia: se a thread estiver publicando agora, fica para o proximo quadro.
  bool tryTake(GiPublished& out) {
    std::unique_lock<std::mutex> lk(outMx_, std::try_to_lock);
    if (!lk.owns_lock() || !hasPub_) return false;
    std::swap(out, pub_);
    hasPub_ = false;
    settled_ = out.converged && out.request == asked_;
    return true;
  }
  // true = a ultima grade retirada ja responde a tudo que foi pedido e convergiu: nao ha imagem nova a esperar.
  bool settled() const { return settled_; }

private:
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
    LightPrism::Rt::Aabb b;
    const auto& l = i.mesh->box;
    for (int k = 0; k < 8; ++k) b.Grow(xform(i.mat, {(k & 1) ? l.hi.x : l.lo.x, (k & 2) ? l.hi.y : l.lo.y, (k & 4) ? l.hi.z : l.lo.z}));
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
      g.maxSamples = d_.maxSamples; g.classify = true; g.TightVisibility(); grid.Init(g); }
    Bvh bvh;
    std::vector<Triangle> tris;
    std::vector<std::uint32_t> triInst;
    std::vector<GiInstance> inst;
    GiLightState light;
    LightPrism::Vec3 cam{};
    bool haveGeo = false, haveLight = false, first = true, truncated = false, dirty = false;
    std::uint64_t gen = 0, request = 0;
    Clock::time_point lastPub{};

    ProbeEnvironment env;
    env.triangles = &tris;
    env.albedo = [&](std::uint32_t t) { return inst[triInst[t]].albedo; };
    env.emissive = [&](std::uint32_t t) { return inst[triInst[t]].emissive; };
    env.sky = [&](const LightPrism::Vec3&) { return light.sky; };

    for (;;) {
      std::unique_ptr<std::vector<GiInstance>> geo;
      std::unique_ptr<GiLightState> nl;
      bool moved = false; LightPrism::Vec3 origin{};
      {
        std::unique_lock<std::mutex> lk(in_);
        cv_.wait(lk, [&] { return stop_ || geo_ || light_ || moved_ || (haveGeo && haveLight && (dirty || !grid.IsConverged())); });
        if (stop_) return;
        geo = std::move(geo_); nl = std::move(light_); request = asked_;
        if (moved_) { moved = true; origin = newOrigin_; cam = newCam_; moved_ = false; }
      }
      if (moved) { grid.Recenter(origin); dirty = true; }
      if (nl) {
        light = std::move(*nl); haveLight = true;
        env.lights = &light.lights; env.sunToLight = light.sunToLight; env.sunIrradiance = light.sunIrradiance;
      }
      if (geo) {
        inst = std::move(*geo); haveGeo = true;
        if (!buildScene(inst, cam, tris, triInst, truncated)) return;
        if (tris.empty()) bvh = Bvh{}; else bvh.Build(tris, BvhBuild::BinnedSah);
      }
      if (geo || nl) { grid.Touch(4); dirty = true; }
      if (!haveGeo || !haveLight) continue;

      grid.Update(bvh, env, 32);   // fatia pequena: pedido novo ou parada sao vistos em poucos ms
      dirty = true;
      const bool done = grid.IsConverged();
      if (first && grid.InvalidCount() != 0) continue;   // a primeira imagem ja sai com a grade inteira
      const auto now = Clock::now();
      if (!first && !done && now - lastPub < std::chrono::milliseconds(100)) continue;
      GiPublished p;
      grid.PackGpu(p.packed);
      p.origin = grid.Desc().origin; p.spacing = d_.spacing; p.nx = d_.nx; p.ny = d_.ny; p.nz = d_.nz;
      p.generation = ++gen; p.request = request; p.truncated = truncated; p.converged = done;
      p.triangles = static_cast<std::uint32_t>(tris.size()); p.dead = grid.DeadCount();
      { std::lock_guard<std::mutex> lk(outMx_); std::swap(pub_, p); hasPub_ = true; }
      lastPub = now; first = false; dirty = false;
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

  GiProbesDesc d_;
  std::thread worker_;
  std::atomic<bool> stop_{false};
  // Entrada (thread principal -> sondas)
  std::mutex in_;
  std::condition_variable cv_;
  std::unique_ptr<std::vector<GiInstance>> geo_;
  std::unique_ptr<GiLightState> light_;
  LightPrism::Vec3 newOrigin_{}, newCam_{};
  bool moved_ = false;
  std::uint64_t asked_ = 0;   // escrito so pela thread principal, com in_ tomado
  // So a thread principal usa: centro pedido por ultimo
  LightPrism::Vec3 origin_{};
  bool viewSet_ = false, settled_ = true;
  // Saida (sondas -> thread principal)
  std::mutex outMx_;
  GiPublished pub_;
  bool hasPub_ = false;
};

}  // namespace tool
