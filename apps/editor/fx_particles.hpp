// fx_particles.hpp - Particulas v2 no editor: componente ParticleFxComp (biblioteca engine/particles), arquivos de efeito
// em <projeto>/Effects/*.json, presets (fumaca, fogo, fluido), simulacao por quadro e entrega dos quads ao GpuRenderer.
// E o unico sistema de particulas do editor (o ParticleComp antigo foi removido; cenas antigas sao convertidas ao abrir).
#pragma once
#include "tool/particles_ecs/bridge.hpp"
#include "editor_state.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>

namespace editor {

namespace fxlib {

// Arquivo de efeito: relativo ao projeto, dentro dele e terminando em .json (entrada nao confiavel: vem do Inspector/cena).
inline std::filesystem::path effectPath(const Editor& ed, const std::string& rel) {
  if (rel.size() < 6 || rel.compare(rel.size() - 5, 5, ".json") != 0) return {};
  return projpath::resolveInside(ed.project.root, rel);
}

// Grava Effects/<nome>.json dos presets que ainda nao existem (nunca sobrescreve o que o usuario editou).
inline void ensurePresetFiles(const Editor& ed) {
  std::error_code ec;
  const std::filesystem::path dir = ed.project.root / "Effects";
  std::filesystem::create_directories(dir, ec);
  for (const char* name : tool::particles::kPresetNames) {
    const std::filesystem::path p = dir / (std::string(name) + ".json");
    if (std::filesystem::exists(p, ec)) continue;
    if (const char* txt = tool::particles::presetJson(name)) { std::ofstream f(p, std::ios::binary); f << txt; }
  }
}

// Carrega um efeito de Effects/<arquivo>.json no componente. Efeito invalido (JSON ruim, modulo/formato desconhecido,
// valor fora da faixa) e REJEITADO com aviso: o componente fica como estava e devolve false.
inline bool loadFile(Editor& ed, ParticleFxComp& pc, const std::string& rel) {
  const std::filesystem::path p = effectPath(ed, rel);
  if (p.empty()) { tool::logWarn("Particulas: caminho de efeito invalido: '" + rel + "' (use Effects/<nome>.json dentro do projeto)."); return false; }
  // Efeito acima de 4 MB e recusado antes de ser lido (limite de seguranca).
  std::error_code ec;
  const auto sz = std::filesystem::file_size(p, ec);
  if (ec) { tool::logWarn("Particulas: nao achei o efeito '" + rel + "'."); return false; }
  if (sz > (4u << 20)) { tool::logWarn("Particulas: efeito '" + rel + "' maior que 4 MB; mantido o efeito atual."); return false; }
  std::ifstream f(p, std::ios::binary);
  if (!f) { tool::logWarn("Particulas: nao achei o efeito '" + rel + "'."); return false; }
  std::stringstream ss; ss << f.rdbuf();
  auto fx = tool::particles::effectFromText(ss.str());
  if (!fx) { tool::logWarn("Particulas: efeito '" + rel + "' invalido (JSON, formato, modulo ou valor desconhecido); mantido o efeito atual."); return false; }
  pc.fx = std::move(*fx);
  pc.ui.synced = false;   // o Inspector relê cores e taxa da turbulencia
  ser::copyStr(pc.file, sizeof pc.file, rel);
  return true;
}

// Salva o efeito do componente em Effects/<arquivo>.json (cria a pasta). false se o caminho for invalido ou a escrita falhar.
inline bool saveFile(Editor& ed, const ParticleFxComp& pc, const std::string& rel) {
  const std::filesystem::path p = effectPath(ed, rel);
  if (p.empty()) { tool::logWarn("Particulas: caminho de efeito invalido: '" + rel + "'."); return false; }
  std::error_code ec;
  std::filesystem::create_directories(p.parent_path(), ec);
  std::ofstream f(p, std::ios::binary);
  if (!f) { tool::logWarn("Particulas: nao foi possivel gravar '" + rel + "'."); return false; }
  f << tool::particles::effectToJson(pc.fx).dump();
  return static_cast<bool>(f);
}

// Aplica um preset embutido (0 fumaca, 1 fogo, 2 fluido) e garante o arquivo correspondente em Effects/.
inline bool applyPreset(Editor& ed, ParticleFxComp& pc, int index) {
  if (index < 0 || index >= tool::particles::kPresetCount) return false;
  const char* name = tool::particles::kPresetNames[index];
  auto fx = tool::particles::effectFromText(tool::particles::presetJson(name));
  if (!fx) return false;   // nao acontece: os presets sao testados
  pc.fx = std::move(*fx);
  pc.ui.synced = false;
  ser::copyStr(pc.file, sizeof pc.file, std::string("Effects/") + name + ".json");
  ensurePresetFiles(ed);
  return true;
}

// Cria o objeto "Particle" (menu + Create da Hierarchy): objeto comum com Transform e ParticleFxComp, ja com o preset
// (0 fumaca, 1 fogo, 2 fluido). Devolve a entidade.
inline tool::Entity makeParticleObject(Editor& ed, int preset) {
  const tool::Entity e = ed.make("Particle");
  ParticleFxComp& pf = ed.scene.world().add<ParticleFxComp>(e);
  applyPreset(ed, pf, preset);
  return e;
}

// Buffer auxiliar por entidade para sub-emissores (depth <= 2) e residuos persistentes (mantem ponteiros validos ate GpuRenderer::end()).
struct FxAuxBuffers {
  uint32_t gen = 0;
  tool::particles::QuadBatch childBatch[2];
  std::vector<tool::particles::QuadInstance> childSorted[2];
  std::vector<tool::particles::QuadInstance> residueQuads;
  std::vector<tool::particles::QuadInstance> residueSorted;
};

inline std::unordered_map<uint32_t, FxAuxBuffers>& fxAuxMap() {
  static std::unordered_map<uint32_t, FxAuxBuffers> map;
  return map;
}

// Coleta todos os quads combinados (billboards pai + sub-emissores depth <= 2 + residuos em superficie) em `out`.
inline void collectCombinedQuads(const tool::particles::ParticleSystem& sys, const tool::particles::QuadView& view,
                                 std::vector<tool::particles::QuadInstance>& out) {
  out.clear();
  tool::particles::QuadBatch tmp;
  std::vector<tool::particles::QuadInstance> res;
  const tool::particles::ParticleSystem* cur = &sys;
  for (int d = 0; d <= static_cast<int>(tool::particles::ParticleSystem::kMaxSubDepth) && cur != nullptr; ++d) {
    if (cur->alive() > 0) {
      tool::particles::buildQuads(*cur, view, tmp, false);
      out.insert(out.end(), tmp.quads.begin(), tmp.quads.end());
    }
    if (cur->residueCount() > 0) {
      tool::particles::buildResidueQuads(*cur, res);
      out.insert(out.end(), res.begin(), res.end());
    }
    cur = cur->child();
  }
}

inline void collectCombinedQuads(const tool::particles::ParticleSystem& sys, const tool::Camera& cam, bool mode2D,
                                 float z2d, std::vector<tool::particles::QuadInstance>& out) {
  const tool::Vec3 fwd = tool::normalize(cam.target - cam.eye);
  const tool::Vec3 right = tool::normalize(tool::cross(fwd, cam.up));
  const tool::Vec3 upv = tool::cross(right, fwd);
  const tool::f32 R[3] = {right.x, right.y, right.z}, U[3] = {upv.x, upv.y, upv.z}, F[3] = {fwd.x, fwd.y, fwd.z};
  const tool::particles::QuadView view = mode2D ? tool::particles::QuadView::plane2D(z2d)
                                                : tool::particles::QuadView::billboard(R, U, F);
  collectCombinedQuads(sys, view, out);
}

// Quads do fluido: cada particula viva vira um quad (billboard) no proprio ponto. Cor pela velocidade (azul parado,
// branco rapido) e alfa que some nos ultimos 0.25 s de vida. Tamanho = meio raio do kernel, para as particulas se tocarem.
// O Light Prism desenha esses quads pelo mesmo caminho das outras particulas.
inline void buildFluidQuads(const fluid::Sim& s, std::vector<tool::particles::QuadInstance>& out) {
  out.clear();
  out.reserve(s.alive());
  const float size = std::max(s.cfg.h * 0.5f, 1e-3f);
  auto byte = [](float f) { return static_cast<tool::u32>(std::clamp(f, 0.f, 1.f) * 255.f + 0.5f); };
  for (const fluid::Particle& q : s.ps) {
    if (q.life <= 0.f) continue;
    const float speed = std::sqrt(fluid::dot(q.v, q.v));
    const float t = std::clamp(speed / 6.f, 0.f, 1.f);          // 6 m/s ou mais = branco
    const float a = std::clamp(q.life / 0.25f, 0.f, 1.f) * 0.9f;   // some no fim da vida
    tool::particles::QuadInstance qi{};
    qi.cx = q.p.x; qi.cy = q.p.y; qi.cz = q.p.z;
    qi.size = size;
    qi.rot = 0.f;
    qi.color = byte(0.25f + 0.75f * t) | (byte(0.55f + 0.45f * t) << 8) | (byte(1.f) << 16) | (byte(a) << 24);
    qi.material = 0;
    qi.temp = t;
    out.push_back(qi);
  }
}

} // namespace fxlib

} // namespace editor
