// Corpos de fx_particles.hpp: simulacao (updateFx) e entrega dos quads ao GpuRenderer (submitFx).
#include "fx_particles.hpp"

namespace editor {

namespace {

// Limpa todos os emissores em runtime quando nao ha ParticleFxComp na cena.
void clearAllFxRuntime(Editor& ed) {
  if (ed.fxRt.empty()) return;
  if (ed.fxEcsWorld) {
    for (auto& [k, rt] : ed.fxRt) {
      if (rt.usingEcs) ed.fxEcsWorld->destroy(rt.ecsHandle);
    }
  }
  ed.fxRt.clear();
}

// Resolve presets de particulas a partir da pasta Effects/ do projeto ou dos presets embutidos.
std::optional<tool::particles::Effect> resolveFxPreset(const Editor& ed, const std::string& name) {
  const std::filesystem::path p = fxlib::effectPath(ed, "Effects/" + name + ".json");
  if (!p.empty()) {
    if (auto fx = tool::particles::loadEffectFile(p.string())) return fx;
  }
  if (const char* txt = tool::particles::presetJson(name)) return tool::particles::effectFromText(txt);
  return std::nullopt;
}

// Solta o emissor ECS da entidade; quem assume em seguida reaplica o efeito.
void releaseFxEcs(Editor& ed, FxRuntime& rt) {
  if (rt.usingEcs && ed.fxEcsWorld) ed.fxEcsWorld->destroy(rt.ecsHandle);
  rt.ecsHandle = {};
  rt.usingEcs = false;
  rt.effectSynced = false;
}

// Atualiza simulacao de fluido SPH (substitui emissores de particulas na entidade).
void updateFxFluid(Editor& ed, tool::World& w, tool::Entity e, FxRuntime& rt, const ParticleFxComp*& pRead,
                   bool needMut, tool::u32 cap, bool inactive, float dt) {
  releaseFxEcs(ed, rt);
  rt.sys.reset();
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
  const tool::Mat4 wmF = ed.worldMat(e);
  fs.emitters.front().pos = {wmF.m[3][0], wmF.m[3][1], wmF.m[3][2]};
  fs.emitters.front().on = pRead->playing && !inactive;
  if (fs.emitters.front().on) {
    fs.step(dt);
    ed.fxAnimating = true;
  }
}

// Consome comandos de Play/Pause/Stop/Burst para emissor ECS.
void applyFxEcsCmd(Editor& ed, tool::World& w, tool::Entity e, FxRuntime& rt, const ParticleFxComp*& pRead,
                   tool::u32 cap, tool::particles_ecs::EmitterComponent*& ec) {
  ParticleFxComp* pc = w.get<ParticleFxComp>(e);
  if (!pc) return;
  switch (pc->cmd) {
    case 1: pc->playing = true; break;
    case 2: pc->playing = false; break;
    case 3:
      pc->playing = false;
      if (ec) {
        ed.fxEcsWorld->destroy(rt.ecsHandle);
        const tool::Mat4 wm0 = ed.worldMat(e);
        rt.ecsHandle = ed.fxEcsWorld->create(
            tool::particles_ecs::emitterDescFromEffect(pc->fx, cap, {wm0.m[3][0], wm0.m[3][1], wm0.m[3][2]}));
        ec = ed.fxEcsWorld->get(rt.ecsHandle);
      }
      break;
    case 4: ed.fxEcsWorld->burst(rt.ecsHandle, std::min<tool::u32>(cap, 500u)); break;
    case 5:   // o mundo ECS so conhece taxa: as rajadas do efeito saem todas no comeco
      for (const tool::particles::Burst& b : pc->fx.emitter.bursts) ed.fxEcsWorld->burst(rt.ecsHandle, b.count);
      break;
    default: break;
  }
  if (pc->cmd != 0 && pc->cmd != 4) rt.frozen = pc->cmd == 2;
  pc->cmd = 0;
  pRead = pc;
}

bool ecsHasWork(const Editor& ed, const FxRuntime& rt, const tool::particles_ecs::EmitterComponent& ec) {
  return !rt.frozen && (ec.emitting || ec.pendingBurst > 0 || ed.fxRuntimeAlive(rt) > 0);
}

// Atualiza emissor no backend ECS, recriando quando capacidade ou handle mudam.
// Falso = o mundo ECS nao aceitou o emissor (budget cheio): quem chama segue pela CPU.
bool updateFxEcs(Editor& ed, tool::World& w, tool::Entity e, FxRuntime& rt, const ParticleFxComp*& pRead,
                 bool needMut, tool::u32 cap, bool inactive, bool& anyEcsPlaying) {
  ed.fxEcsSyncBackend();
  if (!rt.usingEcs || rt.cap != cap || !ed.fxEcsWorld->valid(rt.ecsHandle)) {
    rt.sys.reset();
    if (rt.usingEcs && ed.fxEcsWorld->valid(rt.ecsHandle)) ed.fxEcsWorld->destroy(rt.ecsHandle);
    const tool::Mat4 wm0 = ed.worldMat(e);
    auto desc = tool::particles_ecs::emitterDescFromEffect(pRead->fx, cap, {wm0.m[3][0], wm0.m[3][1], wm0.m[3][2]});
    rt.ecsHandle = ed.fxEcsWorld->create(std::move(desc));
    rt.usingEcs = ed.fxEcsWorld->valid(rt.ecsHandle);
    rt.cap = cap;
    rt.effectSynced = false;
  }
  if (!rt.usingEcs) return false;
  auto* ec = ed.fxEcsWorld->get(rt.ecsHandle);
  if (needMut) applyFxEcsCmd(ed, w, e, rt, pRead, cap, ec);
  if (!ec) return true;
  if (inactive) {
    ec->enabled = false;
    return true;
  }
  const tool::Mat4 wm = ed.worldMat(e);
  if (!rt.effectSynced || std::memcmp(&wm, &rt.lastWm, sizeof wm) != 0) {
    rt.lastWm = wm;
    rt.effectSynced = true;
    ec->desc = tool::particles_ecs::emitterDescFromEffect(pRead->fx, cap, {wm.m[3][0], wm.m[3][1], wm.m[3][2]});
  }
  ec->emitting = pRead->playing;
  ec->enabled = ecsHasWork(ed, rt, *ec);
  if (ec->enabled) anyEcsPlaying = true;
  return true;
}

// Reaplica efeito e transformacao mundial no ParticleSystem CPU quando a matriz muda.
void syncCpuFxTransform(tool::particles::ParticleSystem& sys, const tool::particles::Effect& srcFx, const tool::Mat4& wm) {
  tool::particles::Effect eff = srcFx;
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
  sys.setEffect(eff);
  sys.setOrigin(wm.m[3][0], wm.m[3][1], wm.m[3][2]);
}

// Consome comandos de Play/Pause/Stop/Burst para emissor CPU.
void applyFxCpuCmd(ParticleFxComp& pc, FxRuntime& rt, tool::u32 cap) {
  switch (pc.cmd) {
    case 1: pc.playing = true; break;
    case 2: pc.playing = false; break;
    case 3: pc.playing = false; rt.sys->reset(); break;
    case 4: rt.sys->burst(std::min<tool::u32>(cap, 500u)); break;
    case 5: if (!pc.fx.emitter.loop) rt.sys->restart(); break;
    default: break;
  }
  if (pc.cmd != 0 && pc.cmd != 4) rt.frozen = pc.cmd == 2;
}

// Atualiza emissor CPU (ParticleSystem) e enfileira para o passo em lote se estiver tocando.
void updateFxCpu(Editor& ed, tool::World& w, tool::Entity e, FxRuntime& rt, const ParticleFxComp*& pRead,
                 bool needMut, tool::u32 cap, bool inactive) {
  if (!rt.sys || rt.cap != cap) {
    rt.sys = std::make_unique<tool::particles::ParticleSystem>(pRead->fx, cap);
    rt.sys->setPresetResolver([&ed](const std::string& name) { return resolveFxPreset(ed, name); });
    rt.cap = cap;
    rt.effectSynced = false;
  }
  if (needMut) {
    if (ParticleFxComp* pc = w.get<ParticleFxComp>(e)) {
      applyFxCpuCmd(*pc, rt, cap);
      pc->cmd = 0;
      pRead = pc;
    }
  }
  if (inactive) return;
  const tool::Mat4 wm = ed.worldMat(e);
  if (!rt.effectSynced || std::memcmp(&wm, &rt.lastWm, sizeof wm) != 0) {
    rt.lastWm = wm;
    rt.effectSynced = true;
    syncCpuFxTransform(*rt.sys, pRead->fx, wm);
  }
  rt.sys->setEmitting(pRead->playing);
  if (!rt.frozen && !rt.sys->idle()) ed.fxUpdateBatch_.push_back(rt.sys.get());
}

// Leva a edicao do Inspector ao componente (ou o inverso, na primeira vez) e devolve de onde ler neste quadro.
const ParticleFxComp* syncFxComponent(Editor& ed, tool::World& w, tool::Entity e, const ParticleFxComp& cpc, FxRuntime& rt) {
  ParticleFxComp* pc = w.get<ParticleFxComp>(e);
  if (!pc) return &cpc;
  if (!pc->ui.synced) { fxPull(*pc); rt.effectSynced = false; }
  else if (e == ed.selected) { fxPush(*pc); rt.effectSynced = false; }
  return pc;
}

// Sincroniza estado de runtime e UI de uma entidade com ParticleFxComp e despacha para fluido/ECS/CPU.
void updateFxEntity(Editor& ed, tool::World& w, const tool::World& cw, tool::Entity e, const ParticleFxComp& cpc,
                    bool scene2D, float dt, bool& anyEcsPlaying) {
  if (const bool want = defaults2d::particleMode2D(cpc.auto2D, cpc.mode2D, scene2D); want != cpc.mode2D)
    if (ParticleFxComp* pm = w.get<ParticleFxComp>(e)) pm->mode2D = want;   // so escreve quando muda (escrever marca a cena)
  FxRuntime& rt = ed.fxRt[e.index];
  if (rt.gen != e.generation) {
    if (rt.usingEcs && ed.fxEcsWorld) ed.fxEcsWorld->destroy(rt.ecsHandle);
    rt = FxRuntime{};
    rt.gen = e.generation;
  }
  rt.touched = ed.fxFrame;
  const bool needMut = !cpc.ui.synced || cpc.cmd != 0 || e == ed.selected;
  const ParticleFxComp* pRead = needMut ? syncFxComponent(ed, w, e, cpc, rt) : &cpc;
  const tool::u32 rawCap = static_cast<tool::u32>(std::clamp(pRead->maxParticles, 1, 1000000));
  const tool::u32 fxCap = static_cast<tool::u32>(std::clamp<tool::u32>(pRead->fx.maxParticles, 1u, 1000000u));
  const tool::u32 cap = std::min(rawCap, fxCap);
  const bool inactive = cw.has<Inactive>(e);

  if (pRead->fluid) { updateFxFluid(ed, w, e, rt, pRead, needMut, cap, inactive, dt); return; }
  if (rt.fluidSim) rt.fluidSim.reset();   // saiu do modo fluido: volta ao efeito normal
  if (pRead->useEcs) {
    if (updateFxEcs(ed, w, e, rt, pRead, needMut, cap, inactive, anyEcsPlaying)) return;
  } else if (rt.usingEcs) {
    releaseFxEcs(ed, rt);
  }
  updateFxCpu(ed, w, e, rt, pRead, needMut, cap, inactive);
}

// Testa colisoes de um ParticleSystem contra o Newtoon Physics com orcamento de raios por quadro.
void stepFxSystemCollisions(tool::particles::ParticleSystem& sys, Newtoon::PhysicsWorld& physWorld, float dt) {
  tool::u32 budget = 64u;
  const tool::u32 nc = sys.pool().chunkCount();
  for (tool::u32 c = 0; c < nc && budget > 0u; ++c) {
    tool::particles::Chunk& ch = sys.pool().chunk(c);
    const tool::u32 stride = ch.count > budget ? (ch.count / budget) : 1u;
    for (tool::u32 i = 0; i < ch.count && budget > 0u; i += stride) {
      const float vx = ch.vx[i], vy = ch.vy[i], vz = ch.vz[i];
      const float sp2 = vx * vx + vy * vy + vz * vz;
      if (sp2 < 0.04f) continue;
      const float sp = std::sqrt(sp2);
      const float stepLen = sp * std::max(dt, 1.0f / 60.0f) + 0.03f;
      const Newtoon::Vec3 orig{ch.px[i] - vx * dt, ch.py[i] - vy * dt, ch.pz[i] - vz * dt};
      const Newtoon::Vec3 dir{vx / sp, vy / sp, vz / sp};
      const Newtoon::RaycastHit hit = physWorld.Raycast(orig, dir, stepLen);
      if (hit.hit) {
        sys.notifyCollision({hit.point.x, hit.point.y, hit.point.z}, {vx, vy, vz},
                            {hit.normal.x, hit.normal.y, hit.normal.z});
        // Liquido: a gota vira a mancha. Sem isto ela quicava e pintava o chao de novo a cada quadro.
        if (sys.effect().persistent.enabled && sys.effect().persistent.kind >= tool::particles::ResidueKind::Blood) ch.age[i] = ch.life[i];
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

// Colisoes contra colliders do Newtoon Physics (durante o Play) alimentam notifyCollision() para residuos e sub-emissores.
void stepFxCollisions(Editor& ed, float dt) {
  if (ed.play.ents.empty() || ed.play.world.stats.steps <= 0) return;
  for (tool::particles::ParticleSystem* sys : ed.fxUpdateBatch_) {
    const auto& fx = sys->effect();
    const bool wantColl =
        (fx.persistent.enabled && fx.persistent.trigger == tool::particles::SubTrigger::OnCollision) ||
        (fx.subEmitter.enabled && fx.subEmitter.trigger == tool::particles::SubTrigger::OnCollision);
    if (!wantColl || sys->alive() == 0) continue;
    stepFxSystemCollisions(*sys, ed.play.world, dt);
  }
}

// Remove runtimes de entidades que sumiram ou perderam ParticleFxComp neste quadro.
void pruneStaleFxRuntime(Editor& ed) {
  auto& auxMap = fxlib::fxAuxMap();
  for (auto it = ed.fxRt.begin(); it != ed.fxRt.end();) {
    if (it->second.touched != ed.fxFrame) {
      if (it->second.usingEcs && ed.fxEcsWorld) ed.fxEcsWorld->destroy(it->second.ecsHandle);
      auxMap.erase(it->first);
      it = ed.fxRt.erase(it);
    } else {
      ++it;
    }
  }
}

} // namespace

// Avanca todos os sistemas de particulas v2 e ECS (useEcs) da cena. Cria o sistema na primeira vez (ou quando a capacidade/modo muda),
// aplica o efeito atual do componente (edicao ao vivo no Inspector) e processa Play/Pause/Stop/Burst.
void Editor::updateFx(float dt) {
  tool::World& w = scene.world();
  const tool::World& cw = std::as_const(w);
  if (cw.storageCount<ParticleFxComp>() == 0) {
    clearAllFxRuntime(*this);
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
    updateFxEntity(*this, w, cw, e, cpc, scene2D, dt, anyEcsPlaying);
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
    stepFxCollisions(*this, dt);
  }
  pruneStaleFxRuntime(*this);
}

// Entrega ao GpuRenderer os quads das particulas v2 desta vista (billboards virados para `cam`; 2D no plano do objeto).
// Alfa: ordena de tras para frente (aproximado, em baldes); aditivo e bloom nao precisam de ordem.
// Shader por particula: o grafo recolore cada quad (o antigo "dot"). A cor do quad entra como ParticleColor, o temp como
// ParticleTemp; a saida dá a cor (albedo) e a opacidade, que multiplica o alfa original. Grafo invalido = nao mexe em nada.
// Limite: e um shader por particula (no vertice do quad), nao por pixel; o por pixel precisa do shader na GPU.
static void applyParticleGraph(std::vector<tool::particles::QuadInstance>& quads, const shader_graph::Graph& g) {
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

namespace {

struct FxDrawJob {
  FxRuntime* rt = nullptr;
  fxlib::FxAuxBuffers* aux = nullptr;
  const ParticleFxComp* pc = nullptr;
  float z2d = 0.f;
  bool mode2D = false;
  tool::particles::MeshKind mesh = tool::particles::MeshKind::Sprite;
};

// Coleta os emissores visiveis, vivos e dentro de cullDistance para esta camera.
void collectFxDrawJobs(Editor& ed, const tool::Camera& cam, std::vector<FxDrawJob>& jobs) {
  jobs.reserve(ed.fxRt.size());
  auto& auxMap = fxlib::fxAuxMap();
  tool::World& w = ed.scene.world();
  const tool::World& cw = std::as_const(w);
  w.eachRead<ParticleFxComp>([&](tool::Entity e, const ParticleFxComp& pc) {
    if (cw.has<Inactive>(e) || ed.hiddenInView(e)) return;
    auto it = ed.fxRt.find(e.index);
    if (it == ed.fxRt.end()) return;
    const bool hasSysContent = it->second.sys && (it->second.sys->totalAlive() > 0 || it->second.sys->totalResidueCount() > 0);
    if (!hasSysContent && ed.fxRuntimeAlive(it->second) == 0) return;
    const tool::Mat4 wm = ed.worldMat(e);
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
}

// Sincroniza buffers GPU dos emissores ECS antes de montar os quads na CPU.
void syncEcsJobsToCpu(Editor& ed, const std::vector<FxDrawJob>& jobs) {
  for (const FxDrawJob& jb : jobs) {
    if (jb.rt->usingEcs && ed.fxEcsWorld) {
      if (auto* ec = ed.fxEcsWorld->get(jb.rt->ecsHandle)) {
#if defined(TOOL_EDITOR_GPU)
        if (ed.fxEcsGpu) ed.fxEcsGpu->syncToCpu(*ec);
#else
        (void)ec;
#endif
      }
    }
  }
}

// Gera e ordena quads de sub-emissores (depth 1 e 2) e residuos persistentes em superficie.
void buildSysSubAndResidueQuads(FxRuntime& rt, fxlib::FxAuxBuffers& aux, const ParticleFxComp& pc,
                                const tool::particles::QuadView& view, const tool::f32 eye[3],
                                const tool::f32 F[3], bool mode2D) {
  const tool::particles::ParticleSystem* ch = rt.sys->child();
  for (int d = 0; d < 2 && ch != nullptr; ++d, ch = ch->child()) {
    if (ch->alive() > 0) {
      tool::particles::buildQuads(*ch, view, aux.childBatch[d], false);
      if (aux.childBatch[d].shader == tool::particles::ShaderKind::Alpha && !mode2D) {
        tool::particles::sortQuadsBackToFront(aux.childBatch[d].quads, eye, F, aux.childSorted[d], rt.scratch);
      }
      if (pc.useShaderGraph) {
        applyParticleGraph(aux.childBatch[d].quads, pc.graph);
        if (!aux.childSorted[d].empty()) applyParticleGraph(aux.childSorted[d], pc.graph);
      }
    }
  }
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
}

// Monta quads (fluido, ECS ou CPU), ordena alfa de tras para frente e aplica grafo de cor.
void buildFxJobQuads(FxDrawJob& jb, tool::particles_ecs::ParticleWorld* fxEcsWorld, const tool::f32 R[3],
                     const tool::f32 U[3], const tool::f32 F[3], const tool::f32 eye[3]) {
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
    buildSysSubAndResidueQuads(rt, aux, *jb.pc, view, eye, F, jb.mode2D);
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
}

// Particulas em malha (cubo ou esfera, so no modo 3D): cada quad vira uma malha opaca.
void submitFxMeshJob(Editor& ed, const FxDrawJob& jb, bool meshInPrepass) {
  constexpr std::size_t kMeshParticleMax = 4096;
  const FxRuntime& rt = *jb.rt;
  const tool::Mesh& shape = jb.mesh == tool::particles::MeshKind::Cube ? ed.cube : ed.sphere;
  tool::Material base;
  base.castShadow = false;   // particulas nao projetam sombra (custo alto e pouco visivel)
  base.skipDepthPrepass = !meshInPrepass;
  if (rt.usingEcs && ed.fxEcsWorld) {
    const auto* ec = ed.fxEcsWorld->get(rt.ecsHandle);
    if (ec && ec->pool.alive() > 0) {
      tool::particles_ecs::DrawBatch db;
      db.count = ec->pool.alive();
      db.px = ec->pool.px.data(); db.py = ec->pool.py.data(); db.pz = ec->pool.pz.data();
      db.size = ec->pool.size.data(); db.stretch = ec->pool.stretch.data(); db.color = ec->pool.color.data();
      const bool bloom = jb.pc->fx.shader == tool::particles::ShaderKind::Bloom;
      ed.gpu.drawParticleEcsMeshes(db, shape, base, jb.pc->fx.lit, bloom, jb.pc->fx.emissive);
      ed.fxQuadsLast += std::min<std::size_t>(db.count, 65536u);
    }
    return;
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
  if (n > 0) ed.gpu.drawMany(shape, worlds.data(), albedo.data(), emissive.data(), n, base);
  ed.fxQuadsLast += n;
}

// Entrega um lote de quads (principal ou sub-emissor) ao GpuRenderer e devolve quantos quads foram enviados.
tool::u32 drawParticleBatch(tool::GpuRenderer& gpu, const tool::particles::QuadBatch& batch,
                            const std::vector<tool::particles::QuadInstance>& sorted, bool mode2D) {
  const auto* list = (batch.shader == tool::particles::ShaderKind::Alpha && !mode2D) ? &sorted : &batch.quads;
  static_assert(sizeof(tool::particles::QuadInstance) == sizeof(tool::ParticleQuadGPU), "layout do quad: biblioteca x renderer");
  if (list->empty()) return 0u;
  tool::ParticleDraw d;
  d.quads = reinterpret_cast<const tool::ParticleQuadGPU*>(list->data());
  d.count = static_cast<tool::u32>(list->size());
  d.shader = batch.shader == tool::particles::ShaderKind::Alpha ? 0u : batch.shader == tool::particles::ShaderKind::Additive ? 1u : 2u;
  d.emissive = batch.emissive;
  d.soft = batch.soft;
  d.is2D = mode2D;
  gpu.drawParticles(d);
  return d.count;
}

// Entrega quads do lote principal, sub-emissores e residuos em superficie para o GpuRenderer.
void submitFxSpriteJob(Editor& ed, const FxDrawJob& jb) {
  const FxRuntime& rt = *jb.rt;
  ed.fxQuadsLast += drawParticleBatch(ed.gpu, rt.batch, rt.sorted, jb.mode2D);
  const fxlib::FxAuxBuffers& aux = *jb.aux;
  for (int dIdx = 0; dIdx < 2; ++dIdx) {
    ed.fxQuadsLast += drawParticleBatch(ed.gpu, aux.childBatch[dIdx], aux.childSorted[dIdx], jb.mode2D);
  }
  if (!aux.residueSorted.empty()) {
    tool::ParticleDraw rd;
    rd.quads = reinterpret_cast<const tool::ParticleQuadGPU*>(aux.residueSorted.data());
    rd.count = static_cast<tool::u32>(aux.residueSorted.size());
    rd.shader = 0u;   // modo 3 tratado dentro de PSAlpha (e PSSurfaceResidue na Fase 2)
    rd.emissive = 0.f;
    rd.soft = 0.f;    // decals de superficie nao sofrem soft-fade contra a propria superficie
    rd.is2D = false;
    ed.gpu.drawParticles(rd);
    ed.fxQuadsLast += rd.count;
  }
}

} // namespace

void Editor::submitFx(const tool::Camera& cam) {
  fxQuadsLast = 0;
  if (!fxRender || fxRt.empty()) return;
  const tool::Vec3 fwd = tool::normalize(cam.target - cam.eye);
  const tool::Vec3 right = tool::normalize(tool::cross(fwd, cam.up));
  const tool::Vec3 upv = tool::cross(right, fwd);
  const tool::f32 R[3] = {right.x, right.y, right.z}, U[3] = {upv.x, upv.y, upv.z}, F[3] = {fwd.x, fwd.y, fwd.z};
  const tool::f32 eye[3] = {cam.eye.x, cam.eye.y, cam.eye.z};
  std::vector<FxDrawJob> jobs;
  collectFxDrawJobs(*this, cam, jobs);
  if (jobs.empty()) return;

  syncEcsJobsToCpu(*this, jobs);
  if (jobs.size() >= 8) {
    tool::parallelFor(jobs.size(), 4, [&](std::size_t b, std::size_t e) {
      for (std::size_t i = b; i < e; ++i) buildFxJobQuads(jobs[i], fxEcsWorld.get(), R, U, F, eye);
    });
  } else {
    for (FxDrawJob& jb : jobs) buildFxJobQuads(jb, fxEcsWorld.get(), R, U, F, eye);
  }
  static const bool meshInPrepass = editor::devFlags().fxMeshPrepass;   // le a flag so em devFlags() (regra do dev_flags.hpp)
  for (const FxDrawJob& jb : jobs) {
    if (jb.mesh != tool::particles::MeshKind::Sprite && !jb.mode2D) {
      submitFxMeshJob(*this, jb, meshInPrepass);
      continue;
    }
    submitFxSpriteJob(*this, jb);
  }
}

} // namespace editor
