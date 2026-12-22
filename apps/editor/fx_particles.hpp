// fx_particles.hpp - Particulas v2 no editor: componente ParticleFxComp (biblioteca engine/particles), arquivos de efeito
// em <projeto>/Effects/*.json, presets (fumaca, fogo, fluido), simulacao por quadro e entrega dos quads ao GpuRenderer.
// E o unico sistema de particulas do editor (o ParticleComp antigo foi removido; cenas antigas sao convertidas ao abrir).
#pragma once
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

// Avanca todos os sistemas de particulas v2 e ECS (useEcs) da cena. Cria o sistema na primeira vez (ou quando a capacidade/modo muda),
// aplica o efeito atual do componente (edicao ao vivo no Inspector) e processa Play/Pause/Stop/Burst.
inline void Editor::updateFx(float dt) {
  tool::World& w = scene.world();
  const tool::World& cw = std::as_const(w);
  if (cw.storageCount<ParticleFxComp>() == 0) {
    if (!fxRt.empty()) {
      if (fxEcsWorld) {
        for (auto& [k, rt] : fxRt) if (rt.usingEcs) fxEcsWorld->destroy(rt.ecsHandle);
      }
      fxRt.clear();
    }
    return;
  }
  dt = std::clamp(dt, 0.f, 0.1f);
  ++fxFrame;
  const bool cacheWasActive = renderWorldMatCacheActive_;
  renderWorldMatCacheActive_ = true;
  beginWorldMatFrame();
  struct RestoreWm { bool& flag; bool was; ~RestoreWm() { flag = was; } } restoreWm{renderWorldMatCacheActive_, cacheWasActive};

  bool anyEcsPlaying = false;
  fxUpdateBatch_.clear();
  // Cena 2D (tipo da cena ou camera Principal ortografica 2D): particulas em modo automatico seguem (Q-207b).
  bool scene2D = sceneInfo.twoD;
  for (const tool::Entity c : principalCameras()) if (const auto* cc = cw.get<CameraComp>(c)) scene2D = scene2D || cc->ortho2D;
  w.eachRead<ParticleFxComp>([&](tool::Entity e, const ParticleFxComp& cpc) {
    if (const bool want = defaults2d::particleMode2D(cpc.auto2D, cpc.mode2D, scene2D); want != cpc.mode2D)
      if (ParticleFxComp* pm = w.get<ParticleFxComp>(e)) pm->mode2D = want;   // so escreve quando muda (escrever marca a cena)
    FxRuntime& rt = fxRt[e.index];
    if (rt.gen != e.generation) {
      if (rt.usingEcs && fxEcsWorld) fxEcsWorld->destroy(rt.ecsHandle);
      rt = FxRuntime{};
      rt.gen = e.generation;
    }
    rt.touched = fxFrame;
    const bool needMut = !cpc.ui.synced || cpc.cmd != 0 || e == selected;
    const ParticleFxComp* pRead = &cpc;
    if (needMut) {
      if (ParticleFxComp* pc = w.get<ParticleFxComp>(e)) {
        if (!pc->ui.synced) { fxPull(*pc); rt.effectSynced = false; }
        else if (e == selected) { fxPush(*pc); rt.effectSynced = false; }
        pRead = pc;
      }
    }
    const tool::u32 rawCap = static_cast<tool::u32>(std::clamp(pRead->maxParticles, 1, 1000000));
    const tool::u32 fxCap = static_cast<tool::u32>(std::clamp<tool::u32>(pRead->fx.maxParticles, 1u, 1000000u));
    const tool::u32 cap = std::min(rawCap, fxCap);
    const bool inactive = cw.has<Inactive>(e);

    // Fluido: a simulacao SPH substitui o efeito desta entidade. Play/Pause/Stop valem para o fluido tambem.
    if (pRead->fluid) {
      if (rt.usingEcs && fxEcsWorld) fxEcsWorld->destroy(rt.ecsHandle);
      rt.ecsHandle = {};
      rt.usingEcs = false;
      rt.sys.reset();
      rt.effectSynced = false;
      if (needMut) {
        if (ParticleFxComp* pc = w.get<ParticleFxComp>(e)) {
          if (pc->cmd == 1) pc->playing = true;
          else if (pc->cmd == 2) pc->playing = false;
          else if (pc->cmd == 3) { pc->playing = false; if (rt.fluidSim) rt.fluidSim->ps.clear(); }
          pc->cmd = 0;   // Burst (4) nao se aplica ao fluido: o pedido e consumido sem efeito
          pRead = pc;
        }
      }
      if (!rt.fluidSim) {
        rt.fluidSim = std::make_unique<fluid::Sim>();
        rt.fluidSim->emitters.emplace_back();
      }
      fluid::Sim& fs = *rt.fluidSim;
      fs.cfg.capacity = cap;
      const tool::Mat4 wmF = worldMat(e);
      fs.emitters.front().pos = {wmF.m[3][0], wmF.m[3][1], wmF.m[3][2]};
      fs.emitters.front().on = pRead->playing && !inactive;
      if (fs.emitters.front().on) {
        fs.step(dt);
        fxAnimating = true;
      }
      return;
    }
    if (rt.fluidSim) rt.fluidSim.reset();   // saiu do modo fluido: volta ao efeito normal

    if (pRead->useEcs) {
      fxEcsSyncBackend();
      if (!rt.usingEcs || rt.cap != cap || !fxEcsWorld->valid(rt.ecsHandle)) {
        rt.sys.reset();
        if (rt.usingEcs && fxEcsWorld->valid(rt.ecsHandle)) fxEcsWorld->destroy(rt.ecsHandle);
        const tool::Mat4 wm0 = worldMat(e);
        auto desc = tool::particles_ecs::emitterDescFromEffect(pRead->fx, cap, {wm0.m[3][0], wm0.m[3][1], wm0.m[3][2]});
        rt.ecsHandle = fxEcsWorld->create(std::move(desc));
        rt.usingEcs = fxEcsWorld->valid(rt.ecsHandle);
        rt.cap = cap;
        rt.effectSynced = false;
      }
      if (rt.usingEcs) {
        auto* ec = fxEcsWorld->get(rt.ecsHandle);
        if (needMut) {
          if (ParticleFxComp* pc = w.get<ParticleFxComp>(e)) {
            switch (pc->cmd) {
              case 1: pc->playing = true; break;
              case 2: pc->playing = false; break;
              case 3:
                pc->playing = false;
                if (ec) {
                  fxEcsWorld->destroy(rt.ecsHandle);
                  const tool::Mat4 wm0 = worldMat(e);
                  rt.ecsHandle = fxEcsWorld->create(tool::particles_ecs::emitterDescFromEffect(pc->fx, cap, {wm0.m[3][0], wm0.m[3][1], wm0.m[3][2]}));
                  ec = fxEcsWorld->get(rt.ecsHandle);
                }
                break;
              case 4: fxEcsWorld->burst(rt.ecsHandle, std::min<tool::u32>(cap, 500u)); break;
              default: break;
            }
            pc->cmd = 0;
            pRead = pc;
          }
        }
        if (ec) {
          if (inactive) {
            ec->enabled = false;
            return;
          }
          const tool::Mat4 wm = worldMat(e);
          const bool wmChanged = !rt.effectSynced || std::memcmp(&wm, &rt.lastWm, sizeof wm) != 0;
          if (wmChanged) {
            rt.lastWm = wm;
            rt.effectSynced = true;
            ec->desc = tool::particles_ecs::emitterDescFromEffect(pRead->fx, cap, {wm.m[3][0], wm.m[3][1], wm.m[3][2]});
          }
          ec->enabled = pRead->playing;
          if (ec->enabled) anyEcsPlaying = true;
        }
        return;
      }
    } else if (rt.usingEcs) {
      if (fxEcsWorld) fxEcsWorld->destroy(rt.ecsHandle);
      rt.ecsHandle = {};
      rt.usingEcs = false;
      rt.effectSynced = false;
    }

    if (!rt.sys || rt.cap != cap) {
      rt.sys = std::make_unique<tool::particles::ParticleSystem>(pRead->fx, cap);
      rt.sys->setPresetResolver([this](const std::string& name) -> std::optional<tool::particles::Effect> {
        const std::filesystem::path p = fxlib::effectPath(*this, "Effects/" + name + ".json");
        if (!p.empty()) {
          if (auto fx = tool::particles::loadEffectFile(p.string())) return fx;
        }
        if (const char* txt = tool::particles::presetJson(name)) return tool::particles::effectFromText(txt);
        return std::nullopt;
      });
      rt.cap = cap;
      rt.effectSynced = false;
    }
    if (needMut) {
      if (ParticleFxComp* pc = w.get<ParticleFxComp>(e)) {
        switch (pc->cmd) {
          case 1: pc->playing = true; break;
          case 2: pc->playing = false; break;
          case 3: pc->playing = false; rt.sys->reset(); break;
          case 4: rt.sys->burst(std::min<tool::u32>(cap, 500u)); break;
          default: break;
        }
        pc->cmd = 0;
        pRead = pc;
      }
    }
    if (inactive) return;
    const tool::Mat4 wm = worldMat(e);
    const bool wmChanged = !rt.effectSynced || std::memcmp(&wm, &rt.lastWm, sizeof wm) != 0;
    if (wmChanged) {
      rt.lastWm = wm;
      rt.effectSynced = true;
      tool::particles::Effect eff = pRead->fx;
      const tool::Vec4 d4 = wm.mul({eff.init.dir[0], eff.init.dir[1], eff.init.dir[2], 0.f});
      const tool::Vec3 dn = tool::normalize({d4.x, d4.y, d4.z});
      if (tool::length(dn) > 0.5f) { eff.init.dir[0] = dn.x; eff.init.dir[1] = dn.y; eff.init.dir[2] = dn.z; }
      for (tool::particles::Module& m : eff.modules) {
        if (m.kind == tool::particles::ModuleKind::Route) {
          for (tool::u32 k = 0; k < m.routeCount && k < tool::particles::kMaxRoutePoints; ++k) {
            const tool::Vec4 q = wm.mul({m.pts[k][0], m.pts[k][1], m.pts[k][2], 0.f});
            m.pts[k][0] = q.x; m.pts[k][1] = q.y; m.pts[k][2] = q.z;
          }
        } else if (m.kind == tool::particles::ModuleKind::Swirl) {
          const tool::Vec4 q = wm.mul({m.axis[0], m.axis[1], m.axis[2], 0.f});
          const tool::Vec3 an = tool::normalize({q.x, q.y, q.z});
          if (tool::length(an) > 0.5f) { m.axis[0] = an.x; m.axis[1] = an.y; m.axis[2] = an.z; }
        }
      }
      rt.sys->setEffect(eff);
      rt.sys->setOrigin(wm.m[3][0], wm.m[3][1], wm.m[3][2]);
    }
    if (pRead->playing) fxUpdateBatch_.push_back(rt.sys.get());
  });
  if (anyEcsPlaying && fxEcsWorld) {
    fxAnimating = true;
    fxEcsWorld->step(dt);
  }
  if (!fxUpdateBatch_.empty()) {
    fxAnimating = true;
    if (fxUpdateBatch_.size() >= 4) {
      tool::parallelFor(fxUpdateBatch_.size(), 4, [&](std::size_t b, std::size_t e) {
        for (std::size_t i = b; i < e; ++i) fxUpdateBatch_[i]->updateBudgeted(dt, false);
      });
    } else {
      for (auto* sys : fxUpdateBatch_) sys->updateBudgeted(dt, true);
    }
    // Colisoes contra colliders do Newtoon Physics (durante o Play) alimentam notifyCollision() para residuos e sub-emissores.
    if (!play.ents.empty() && play.world.stats.steps > 0) {
      for (tool::particles::ParticleSystem* sys : fxUpdateBatch_) {
        const auto& fx = sys->effect();
        const bool wantColl =
            (fx.persistent.enabled && fx.persistent.trigger == tool::particles::SubTrigger::OnCollision) ||
            (fx.subEmitter.enabled && fx.subEmitter.trigger == tool::particles::SubTrigger::OnCollision);
        if (!wantColl || sys->alive() == 0) continue;
        tool::u32 budget = 64u;
        const tool::u32 nc = sys->pool().chunkCount();
        for (tool::u32 c = 0; c < nc && budget > 0u; ++c) {
          tool::particles::Chunk& ch = sys->pool().chunk(c);
          const tool::u32 stride = ch.count > budget ? (ch.count / budget) : 1u;
          for (tool::u32 i = 0; i < ch.count && budget > 0u; i += stride) {
            const float vx = ch.vx[i], vy = ch.vy[i], vz = ch.vz[i];
            const float sp2 = vx * vx + vy * vy + vz * vz;
            if (sp2 < 0.04f) continue;
            const float sp = std::sqrt(sp2);
            const float stepLen = sp * std::max(dt, 1.0f / 60.0f) + 0.03f;
            const Newtoon::Vec3 orig{ch.px[i] - vx * dt, ch.py[i] - vy * dt, ch.pz[i] - vz * dt};
            const Newtoon::Vec3 dir{vx / sp, vy / sp, vz / sp};
            const Newtoon::RaycastHit hit = play.world.Raycast(orig, dir, stepLen);
            if (hit.hit) {
              sys->notifyCollision({hit.point.x, hit.point.y, hit.point.z}, {vx, vy, vz},
                                   {hit.normal.x, hit.normal.y, hit.normal.z});
              ch.px[i] = hit.point.x + hit.normal.x * 0.01f;
              ch.py[i] = hit.point.y + hit.normal.y * 0.01f;
              ch.pz[i] = hit.point.z + hit.normal.z * 0.01f;
              ch.vx[i] *= 0.35f;
              ch.vy[i] = -vy * 0.2f;
              ch.vz[i] *= 0.35f;
              --budget;
            }
          }
        }
      }
    }
  }
  auto& auxMap = fxlib::fxAuxMap();
  for (auto it = fxRt.begin(); it != fxRt.end();) {
    if (it->second.touched != fxFrame) {
      if (it->second.usingEcs && fxEcsWorld) fxEcsWorld->destroy(it->second.ecsHandle);
      auxMap.erase(it->first);
      it = fxRt.erase(it);
    } else {
      ++it;
    }
  }
}

// Entrega ao GpuRenderer os quads das particulas v2 desta vista (billboards virados para `cam`; 2D no plano do objeto).
// Alfa: ordena de tras para frente (aproximado, em baldes); aditivo e bloom nao precisam de ordem.
// Shader por particula: o grafo recolore cada quad (o antigo "dot"). A cor do quad entra como ParticleColor, o temp como
// ParticleTemp; a saida dá a cor (albedo) e a opacidade, que multiplica o alfa original. Grafo invalido = nao mexe em nada.
// Limite: e um shader por particula (no vertice do quad), nao por pixel; o por pixel precisa do shader na GPU.
inline void applyParticleGraph(std::vector<tool::particles::QuadInstance>& quads, const shader_graph::Graph& g) {
  const shader_graph::Plan plan = shader_graph::makePlan(g);   // valida e ordena uma vez para todos os quads
  if (!plan.ok) return;
  auto byte = [](float f) { return static_cast<tool::u32>(std::clamp(f, 0.f, 1.f) * 255.f + 0.5f); };
  for (tool::particles::QuadInstance& q : quads) {
    shader_graph::Context cx;
    cx.particleColor = {static_cast<float>(q.color & 0xffu) / 255.f, static_cast<float>((q.color >> 8) & 0xffu) / 255.f,
                        static_cast<float>((q.color >> 16) & 0xffu) / 255.f};
    cx.particleTemp = q.temp;
    const shader_graph::Result r = shader_graph::evaluate(g, plan, cx);
    const float alpha = static_cast<float>((q.color >> 24) & 0xffu) / 255.f;
    q.color = byte(r.albedo[0]) | (byte(r.albedo[1]) << 8) | (byte(r.albedo[2]) << 16) | (byte(alpha * r.opacity) << 24);
  }
}

inline void Editor::submitFx(const tool::Camera& cam) {
  fxQuadsLast = 0;
  if (!fxRender || fxRt.empty()) return;
  tool::World& w = scene.world();
  const tool::World& cw = std::as_const(w);
  const tool::Vec3 fwd = tool::normalize(cam.target - cam.eye);
  const tool::Vec3 right = tool::normalize(tool::cross(fwd, cam.up));
  const tool::Vec3 upv = tool::cross(right, fwd);
  const tool::f32 R[3] = {right.x, right.y, right.z}, U[3] = {upv.x, upv.y, upv.z}, F[3] = {fwd.x, fwd.y, fwd.z};
  const tool::f32 eye[3] = {cam.eye.x, cam.eye.y, cam.eye.z};
  struct FxDrawJob {
    FxRuntime* rt = nullptr;
    fxlib::FxAuxBuffers* aux = nullptr;
    const ParticleFxComp* pc = nullptr;
    float z2d = 0.f;
    bool mode2D = false;
    tool::particles::MeshKind mesh = tool::particles::MeshKind::Sprite;
  };
  std::vector<FxDrawJob> jobs;
  jobs.reserve(fxRt.size());
  auto& auxMap = fxlib::fxAuxMap();
  w.eachRead<ParticleFxComp>([&](tool::Entity e, const ParticleFxComp& pc) {
    if (cw.has<Inactive>(e) || hiddenInView(e)) return;
    auto it = fxRt.find(e.index);
    if (it == fxRt.end()) return;
    const bool hasSysContent = it->second.sys && (it->second.sys->totalAlive() > 0 || it->second.sys->totalResidueCount() > 0);
    if (!hasSysContent && fxRuntimeAlive(it->second) == 0) return;
    const tool::Mat4 wm = worldMat(e);
    if (pc.fx.cullDistance > 0.f) {
      const float dx = wm.m[3][0] - cam.eye.x;
      const float dy = wm.m[3][1] - cam.eye.y;
      const float dz = wm.m[3][2] - cam.eye.z;
      if (dx * dx + dy * dy + dz * dz > pc.fx.cullDistance * pc.fx.cullDistance) return;
    }
    fxlib::FxAuxBuffers& aux = auxMap[e.index];
    if (aux.gen != e.generation) { aux = fxlib::FxAuxBuffers{}; aux.gen = e.generation; }
    jobs.push_back({&it->second, &aux, &pc, pc.mode2D ? wm.m[3][2] : 0.f, pc.mode2D, pc.fx.mesh});
  });
  if (jobs.empty()) return;

  for (FxDrawJob& jb : jobs) {
    if (jb.rt->usingEcs && fxEcsWorld) {
      if (auto* ec = fxEcsWorld->get(jb.rt->ecsHandle)) {
#if defined(TOOL_EDITOR_GPU)
        if (fxEcsGpu) fxEcsGpu->syncToCpu(*ec);
#else
        (void)ec;
#endif
      }
    }
  }

  auto buildOne = [&](FxDrawJob& jb) {
    FxRuntime& rt = *jb.rt;
    fxlib::FxAuxBuffers& aux = *jb.aux;
    aux.childBatch[0].quads.clear();
    aux.childBatch[1].quads.clear();
    aux.childSorted[0].clear();
    aux.childSorted[1].clear();
    aux.residueQuads.clear();
    aux.residueSorted.clear();
    const tool::particles::QuadView view = jb.mode2D ? tool::particles::QuadView::plane2D(jb.z2d)
                                                     : tool::particles::QuadView::billboard(R, U, F);
    if (rt.fluidSim) {
      // Fluido: quads da simulacao; alfa normal (ordenado de tras para frente, como as outras particulas).
      fxlib::buildFluidQuads(*rt.fluidSim, rt.batch.quads);
      rt.batch.chunkOffset.clear();
      rt.batch.shader = tool::particles::ShaderKind::Alpha;
      rt.batch.emissive = 0.f;
      rt.batch.soft = 0.f;
      rt.batch.lit = true;
    } else if (rt.usingEcs && fxEcsWorld) {
      const auto* ec = fxEcsWorld->get(rt.ecsHandle);
      if (!ec || ec->pool.alive() == 0) { rt.batch.quads.clear(); return; }
      if (jb.mesh != tool::particles::MeshKind::Sprite && !jb.mode2D) return;
      tool::particles_ecs::DrawBatch db;
      db.count = ec->pool.alive();
      db.px = ec->pool.px.data(); db.py = ec->pool.py.data(); db.pz = ec->pool.pz.data();
      db.size = ec->pool.size.data(); db.stretch = ec->pool.stretch.data(); db.color = ec->pool.color.data();
      tool::particles_ecs::buildQuadsFromBatch(db, jb.pc->fx, view, rt.batch, false);
    } else if (rt.sys) {
      tool::particles::buildQuads(*rt.sys, view, rt.batch);
      // Sub-emissores (depth 1 e 2)
      const tool::particles::ParticleSystem* ch = rt.sys->child();
      for (int d = 0; d < 2 && ch != nullptr; ++d, ch = ch->child()) {
        if (ch->alive() > 0) {
          tool::particles::buildQuads(*ch, view, aux.childBatch[d], false);
          if (aux.childBatch[d].shader == tool::particles::ShaderKind::Alpha && !jb.mode2D) {
            tool::particles::sortQuadsBackToFront(aux.childBatch[d].quads, eye, F, aux.childSorted[d], rt.scratch);
          }
          if (jb.pc->useShaderGraph) {
            applyParticleGraph(aux.childBatch[d].quads, jb.pc->graph);
            if (!aux.childSorted[d].empty()) applyParticleGraph(aux.childSorted[d], jb.pc->graph);
          }
        }
      }
      // Residuos persistentes em superficie (raiz + sub-emissores depth 1 e 2)
      std::vector<tool::particles::QuadInstance> tmpRes;
      const tool::particles::ParticleSystem* rcur = rt.sys.get();
      for (int d = 0; d <= static_cast<int>(tool::particles::ParticleSystem::kMaxSubDepth) && rcur != nullptr; ++d, rcur = rcur->child()) {
        if (rcur->residueCount() > 0) {
          tool::particles::buildResidueQuads(*rcur, tmpRes);
          aux.residueQuads.insert(aux.residueQuads.end(), tmpRes.begin(), tmpRes.end());
        }
      }
      if (!aux.residueQuads.empty()) {
        tool::particles::sortQuadsBackToFront(aux.residueQuads, eye, F, aux.residueSorted, rt.scratch);
      }
    } else {
      rt.batch.quads.clear();
      return;
    }
    if (rt.batch.shader == tool::particles::ShaderKind::Alpha && !jb.mode2D) {
      tool::particles::sortQuadsBackToFront(rt.batch.quads, eye, F, rt.sorted, rt.scratch);
    }
    // Shader por particula: recolore os quads com o grafo (depois da ordenacao; so muda cor e alfa, nao a posicao).
    if (jb.pc->useShaderGraph) {
      applyParticleGraph(rt.batch.quads, jb.pc->graph);
      if (rt.batch.shader == tool::particles::ShaderKind::Alpha && !jb.mode2D) applyParticleGraph(rt.sorted, jb.pc->graph);
    }
  };
  if (jobs.size() >= 8) {
    tool::parallelFor(jobs.size(), 4, [&](std::size_t b, std::size_t e) {
      for (std::size_t i = b; i < e; ++i) buildOne(jobs[i]);
    });
  } else {
    for (FxDrawJob& jb : jobs) buildOne(jb);
  }
  // Teto de desenhos de malha por efeito e quadro: emissores ECS consomem DrawBatch direto via drawParticleEcsMeshes.
  constexpr std::size_t kMeshParticleMax = 4096;
  static const bool meshInPrepass = editor::devFlags().fxMeshPrepass;   // le a flag so em devFlags() (regra do dev_flags.hpp)
  for (const FxDrawJob& jb : jobs) {
    const FxRuntime& rt = *jb.rt;
    // Particulas em malha (cubo ou esfera, so no modo 3D): cada quad vira uma malha com escala = tamanho e cor = albedo.
    // O alfa da cor nao entra (a malha desenha opaca); o modo 2D continua com sprite.
    if (jb.mesh != tool::particles::MeshKind::Sprite && !jb.mode2D) {
      const tool::Mesh& shape = jb.mesh == tool::particles::MeshKind::Cube ? cube : sphere;
      tool::Material base;
      base.castShadow = false;   // particulas nao projetam sombra (custo alto e pouco visivel)
      base.skipDepthPrepass = !meshInPrepass;
      if (rt.usingEcs && fxEcsWorld) {
        const auto* ec = fxEcsWorld->get(rt.ecsHandle);
        if (ec && ec->pool.alive() > 0) {
          tool::particles_ecs::DrawBatch db;
          db.count = ec->pool.alive();
          db.px = ec->pool.px.data(); db.py = ec->pool.py.data(); db.pz = ec->pool.pz.data();
          db.size = ec->pool.size.data(); db.stretch = ec->pool.stretch.data(); db.color = ec->pool.color.data();
          const bool bloom = jb.pc->fx.shader == tool::particles::ShaderKind::Bloom;
          gpu.drawParticleEcsMeshes(db, shape, base, jb.pc->fx.lit, bloom, jb.pc->fx.emissive);
          fxQuadsLast += std::min<std::size_t>(db.count, 65536u);
        }
        continue;
      }
      const std::size_t n = std::min<std::size_t>(rt.batch.quads.size(), kMeshParticleMax);
      std::vector<tool::Mat4> worlds(n);
      std::vector<tool::Vec3> albedo(n), emissive(n);
      const bool bloom = rt.batch.shader == tool::particles::ShaderKind::Bloom;
      for (std::size_t i = 0; i < n; ++i) {
        const tool::particles::QuadInstance& q = rt.batch.quads[i];
        tool::Mat4& world = worlds[i];   // identidade, depois escala uniforme e translacao (coluna m[3] = posicao)
        world.m[0][0] = world.m[1][1] = world.m[2][2] = q.size;
        world.m[3][0] = q.cx; world.m[3][1] = q.cy; world.m[3][2] = q.cz;
        albedo[i] = {static_cast<tool::f32>(q.color & 0xffu) / 255.f, static_cast<tool::f32>((q.color >> 8) & 0xffu) / 255.f,
                     static_cast<tool::f32>((q.color >> 16) & 0xffu) / 255.f};
        // Material: lit = false faz a malha brilhar com a propria cor; bloom tambem brilha, com o ganho do efeito.
        if (!rt.batch.lit) emissive[i] = albedo[i];
        else if (bloom) emissive[i] = {albedo[i].x * rt.batch.emissive, albedo[i].y * rt.batch.emissive, albedo[i].z * rt.batch.emissive};
        else emissive[i] = {0.f, 0.f, 0.f};
      }
      if (n > 0) gpu.drawMany(shape, worlds.data(), albedo.data(), emissive.data(), n, base);
      fxQuadsLast += n;
      continue;
    }
    const auto* list = (rt.batch.shader == tool::particles::ShaderKind::Alpha && !jb.mode2D) ? &rt.sorted : &rt.batch.quads;
    static_assert(sizeof(tool::particles::QuadInstance) == sizeof(tool::ParticleQuadGPU), "layout do quad: biblioteca x renderer");
    if (!list->empty()) {
      tool::ParticleDraw d;
      d.quads = reinterpret_cast<const tool::ParticleQuadGPU*>(list->data());
      d.count = static_cast<tool::u32>(list->size());
      d.shader = rt.batch.shader == tool::particles::ShaderKind::Alpha ? 0u : rt.batch.shader == tool::particles::ShaderKind::Additive ? 1u : 2u;
      d.emissive = rt.batch.emissive; d.soft = rt.batch.soft; d.is2D = jb.mode2D;
      gpu.drawParticles(d);
      fxQuadsLast += d.count;
    }
    const fxlib::FxAuxBuffers& aux = *jb.aux;
    for (int dIdx = 0; dIdx < 2; ++dIdx) {
      const auto* clist = (aux.childBatch[dIdx].shader == tool::particles::ShaderKind::Alpha && !jb.mode2D)
                              ? &aux.childSorted[dIdx]
                              : &aux.childBatch[dIdx].quads;
      if (clist->empty()) continue;
      tool::ParticleDraw cd;
      cd.quads = reinterpret_cast<const tool::ParticleQuadGPU*>(clist->data());
      cd.count = static_cast<tool::u32>(clist->size());
      cd.shader = aux.childBatch[dIdx].shader == tool::particles::ShaderKind::Alpha ? 0u
                  : aux.childBatch[dIdx].shader == tool::particles::ShaderKind::Additive ? 1u : 2u;
      cd.emissive = aux.childBatch[dIdx].emissive;
      cd.soft = aux.childBatch[dIdx].soft;
      cd.is2D = jb.mode2D;
      gpu.drawParticles(cd);
      fxQuadsLast += cd.count;
    }
    if (!aux.residueSorted.empty()) {
      tool::ParticleDraw rd;
      rd.quads = reinterpret_cast<const tool::ParticleQuadGPU*>(aux.residueSorted.data());
      rd.count = static_cast<tool::u32>(aux.residueSorted.size());
      rd.shader = 0u;   // modo 3 tratado dentro de PSAlpha (e PSSurfaceResidue na Fase 2)
      rd.emissive = 0.f;
      rd.soft = 0.f;    // decals de superficie nao sofrem soft-fade contra a propria superficie
      rd.is2D = false;
      gpu.drawParticles(rd);
      fxQuadsLast += rd.count;
    }
  }
}

} // namespace editor
