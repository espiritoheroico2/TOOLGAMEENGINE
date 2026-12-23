// Corpos de editor_state.hpp: luzes do quadro e sondas de luz.
#include "editor_state.hpp"
#include "mesh_studio_rig.hpp"

namespace editor {

void Editor::collectLights(std::vector<tool::Light>& lights, tool::Vec3& ambient, int* sunIdx) {
  if (sunIdx) *sunIdx = -1;
  if (meshStudioView) {
    const int k = mesh_studio::fillRig(lights, ambient);
    if (sunIdx) *sunIdx = k;
    return;
  }
  ambient = {0.03f, 0.03f, 0.04f};
  bool haveSun = false;
  scene.world().eachRead<GlobalLight>([&](tool::Entity ge, const GlobalLight& g) {
    if (haveSun || scene.world().has<Inactive>(ge)) return; // so a primeira Global Light vale
    haveSun = true;
    tool::Light l = sunLight(g, sunRuntime); l.castShadow = g.castShadow && sceneInfo.render.lighting.shadows;
    if (sunIdx) *sunIdx = static_cast<int>(lights.size());
    lights.push_back(l); ambient = {g.ambient[0], g.ambient[1], g.ambient[2]};
  });
  scene.world().eachRead<LightComp, Transform>([&](tool::Entity le, const LightComp& lc, const Transform&) { if (scene.world().has<Inactive>(le)) return; tool::Light l = lc.light; l.position = worldPos(le); if (lc.syncRot) l.direction = lightDir(le, lc); lights.push_back(l); }); // castShadow vem do inspector: as N luzes mais proximas recebem sombra (LightRig)
  // Luzes emitidas por sistemas de particulas (ex.: fogo/faiscas) com ruido multi-oitava para movimento organico.
  const double nowSec = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  scene.world().eachRead<ParticleFxComp, Transform>([&](tool::Entity pe, const ParticleFxComp& pf, const Transform&) {
    if (!pf.emitLight || !pf.playing || pf.lightIntensity <= 0.f || scene.world().has<Inactive>(pe)) return;
    const double seed = static_cast<double>(pe.index) * 1.73205 + 0.37;
    const double t = nowSec * static_cast<double>(std::max(0.1f, pf.lightNoiseSpeed)) + seed;
    const float n1 = static_cast<float>(std::sin(t) * 0.55 + std::sin(t * 2.17 + 1.3) * 0.30 + std::sin(t * 4.63 + 2.9) * 0.15);
    const float amp = std::clamp(pf.lightNoise, 0.f, 1.f);
    const float mult = std::max(0.05f, 1.f + n1 * amp);
    const float jit = std::clamp(pf.lightJitter, 0.f, 2.f);
    const float jx = static_cast<float>(std::sin(t * 1.41 + 0.7)) * jit;
    const float jy = static_cast<float>(std::sin(t * 2.09 + 2.1)) * jit * 0.6f;
    const float jz = static_cast<float>(std::cos(t * 1.73 + 1.1)) * jit;
    tool::Vec3 wp = worldPos(pe);
    tool::Light l;
    l.type = tool::LightType::Point;
    // Com sombra, a posicao e o alcance ficam fixos: a sombra e re-renderizada so quando a luz muda de verdade. Jitter e
    // flicker de alcance invalidavam o cache das 6 faces a cada quadro (+draw calls). O flicker de intensidade continua.
    if (pf.lightCastShadow) l.position = wp;
    else l.position = {wp.x + jx, wp.y + jy, wp.z + jz};
    l.color = {pf.lightColor[0], pf.lightColor[1], pf.lightColor[2]};
    l.intensity = pf.lightIntensity * mult;
    l.range = pf.lightCastShadow ? std::max(0.1f, pf.lightRange) : std::max(0.1f, pf.lightRange * (0.9f + 0.1f * mult));
    l.castShadow = pf.lightCastShadow;
    lights.push_back(l);
  });
}

void Editor::captureProbeFace() {
  namespace probe = tool::render::probe;
  if (probeBaking_) return;
  std::size_t idx = probeBakes_.size();
  for (std::size_t i = 0; i < probeBakes_.size(); ++i)
    if (probeBakes_[i].nextFace < probe::kFaces) { idx = i; break; }
  if (idx == probeBakes_.size()) return;
  ProbeBake& pb = probeBakes_[idx];
  if (!scene.world().has<LightProbeComp>(pb.e)) { pb.nextFace = probe::kFaces; return; }   // entidade removida
  const tool::u32 f = pb.nextFace;
  const std::size_t sz = probe::kFaceSize;
  const std::size_t faceBytes = sz * sz * 4;
  const std::size_t rowBytes = sz * probe::kCols * 4;   // uma linha do atlas: 3 faces lado a lado
  // Restaura o estado do editor ao sair: a captura usa todas as camadas e sem grade do jogo.
  struct BakeState {
    bool& baking; bool& grid; bool gridPrev; std::uint64_t& mask; std::uint64_t maskPrev;
    ~BakeState() { baking = false; grid = gridPrev; mask = maskPrev; }
  };
  probeBaking_ = true;
  BakeState st{probeBaking_, showGridGame, showGridGame, renderLayerMask_, renderLayerMask_};
  renderLayerMask_ = ~0ull;
  showGridGame = false;
  const tool::Camera cam = probe::faceCamera(worldPos(pb.e), f, 0.05f, 200.f);
  const int S = static_cast<int>(sz);
  // Abordagem: a face e desenhada pelo renderizador por software (CPU), que devolve os pixels na mesma chamada. Antes a
  // face saia da GPU por leitura (readback), e essa leitura falhava na vista do editor. A API fica desligada so durante esta
  // captura (o RAII restaura no fim), e a CPU nao usa a sonda (probeBaking_), entao a face nao depende de estado da GPU.
  struct ApiOff { int& a; int prev; ~ApiOff() { a = prev; } } apiOff{apiActive, apiActive};
  apiActive = 0;
  const tool::u8* pix = renderScene(cam, S, S, false, 1, 0);
  if (!pix) {
    tool::logWarn("Light Probe: o renderizador por software nao devolveu imagem; sonda desativada");
    pb.nextFace = probe::kFaces;
    return;
  }
  const std::vector<tool::u8> face(pix, pix + faceBytes);
  const std::size_t ox = (f % probe::kCols) * sz * 4, oy = (f / probe::kCols) * sz;
  for (std::size_t y = 0; y < sz; ++y)
    std::copy_n(face.data() + y * sz * 4, sz * 4, pb.atlas.data() + (oy + y) * rowBytes + ox);
  ++pb.nextFace;
  // Atlas pronto: a luz indireta (SH9) e calculada uma vez; o atlas fica so como fonte dessa integracao.
  if (pb.nextFace == probe::kFaces) { pb.complete = true; pb.sh = probe::indirectFromAtlas(pb.atlas.data(), probe::kFaceSize); }
}

bool Editor::probeLineBlocked(tool::Vec3 a, tool::Vec3 b, tool::Entity self) {
  const tool::Vec3 d{b.x - a.x, b.y - a.y, b.z - a.z};
  bool blocked = false;
  scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
    if (blocked || e == self || mr.shape == kSpriteShape) return;
    const tool::Mesh* m = meshOf(mr);
    if (!m || m->pos.empty()) return;
    tool::Vec3 lo{}, hi{};
    auto& cache = probeAabbCache_[m];
    if (cache.revision != m->revision || cache.count != m->pos.size()) {
      lo = hi = m->pos[0];
      for (const tool::Vec3& p : m->pos) {
        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
      }
      cache = {m->revision, m->pos.size(), lo, hi};
    }
    lo = cache.lo; hi = cache.hi;
    // Caixa local -> mundo: os 8 cantos transformados e a caixa que os envolve (conservadora para objetos girados).
    const tool::Mat4 M = worldMat(e);
    tool::Vec3 wlo{1e30f, 1e30f, 1e30f}, whi{-1e30f, -1e30f, -1e30f};
    for (int k = 0; k < 8; ++k) {
      const tool::Vec3 c{(k & 1) ? hi.x : lo.x, (k & 2) ? hi.y : lo.y, (k & 4) ? hi.z : lo.z};
      const tool::Vec3 w = M.transformPoint(c);
      wlo = {std::min(wlo.x, w.x), std::min(wlo.y, w.y), std::min(wlo.z, w.z)};
      whi = {std::max(whi.x, w.x), std::max(whi.y, w.y), std::max(whi.z, w.z)};
    }
    auto inside = [&](tool::Vec3 p) { return p.x >= wlo.x && p.x <= whi.x && p.y >= wlo.y && p.y <= whi.y && p.z >= wlo.z && p.z <= whi.z; };
    if (inside(a) || inside(b)) return;   // a camera ou a sonda dentro da caixa: nao conta como parede
    // Teste segmento x caixa (slabs) para t em (0, 1).
    float t0 = 0.f, t1 = 1.f;
    const float o[3] = {a.x, a.y, a.z}, dd[3] = {d.x, d.y, d.z}, mn[3] = {wlo.x, wlo.y, wlo.z}, mx[3] = {whi.x, whi.y, whi.z};
    for (int k = 0; k < 3; ++k) {
      if (std::fabs(dd[k]) < 1e-9f) { if (o[k] < mn[k] || o[k] > mx[k]) return; continue; }
      float ta = (mn[k] - o[k]) / dd[k], tb = (mx[k] - o[k]) / dd[k];
      if (ta > tb) std::swap(ta, tb);
      t0 = std::max(t0, ta); t1 = std::min(t1, tb);
      if (t0 > t1) return;
    }
    if (t0 > 0.f && t0 < 1.f) blocked = true;
  });
  return blocked;
}

} // namespace editor
