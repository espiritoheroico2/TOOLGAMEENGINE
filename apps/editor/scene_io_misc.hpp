// Cena em JSON: tools, script, audio, animacao, marcas, voxels e particulas. Um par salvar/abrir por grupo, chamado por saveEntity/loadEntity.
// So components.hpp inclui este arquivo, depois de declarar os tipos (por isso ele nao inclui components.hpp).
#pragma once

namespace editor::scene_io {

inline void saveTools(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* tl = w.get<ToolsComp>(e)) {
    Json arr = Json::array();
    for (int i = 0; i < tl->count && i < kMaxTools; ++i) {
      const ToolItem& t = tl->items[i]; Json o = Json::object();
      o.set("kind", t.kind); o.set("enabled", t.enabled); o.set("action", std::string(t.action)); o.set("target", std::string(t.target));
      o.set("a", static_cast<double>(t.a)); o.set("b", static_cast<double>(t.b)); o.set("c", static_cast<double>(t.c)); o.set("d", static_cast<double>(t.d)); o.set("player", t.player); o.set("mode", t.mode); arr.push(o);
    }
    j.set("tools", arr);
  }
}
inline void loadTools(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("tools")) {
    ToolsComp tl;
    for (auto& o : j["tools"].items()) {
      if (tl.count >= kMaxTools || !o.isObject()) break;
      const int kind = static_cast<int>(o["kind"].asNumber(0));
      if (kind < 0 || kind >= static_cast<int>(ToolKind::Count)) continue;   // ferramenta removida (ex.: Script library)
      ToolItem& t = tl.items[tl.count++];
      t.kind = kind; t.enabled = ser::flag(o, "enabled", true);
      ser::copyStr(t.action, sizeof t.action, o["action"].asString()); ser::copyStr(t.target, sizeof t.target, o["target"].asString());
      t.a = ser::clampNum(o, "a", 0.f, -1e6f, 1e6f); t.b = ser::clampNum(o, "b", 0.f, -1e6f, 1e6f); t.c = ser::clampNum(o, "c", 0.f, -1e6f, 1e6f); t.d = ser::clampNum(o, "d", 0.f, -1e6f, 1e6f);
      t.player = std::clamp(static_cast<int>(o["player"].asNumber(1)), 1, 8); t.mode = std::clamp(static_cast<int>(o["mode"].asNumber(0)), 0, 4);
    }
    w.add<ToolsComp>(e, tl);
  }
}

inline void saveScript(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* sc2 = w.get<ScriptComp>(e)) { Json o = Json::object(); o.set("path", std::string(sc2->path)); o.set("enabled", sc2->enabled); j.set("script", o); }
}
inline void loadScript(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("script")) { ScriptComp sc2; const auto& o = j["script"]; ser::copyStr(sc2.path, sizeof sc2.path, o["path"].asString()); sc2.enabled = ser::flag(o, "enabled", true); w.add<ScriptComp>(e, sc2); }
}

inline void saveAudio(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* a = w.get<AudioSource>(e)) {
    Json o = Json::object(); o.set("clip", std::string(a->clip)); o.set("volume", static_cast<double>(a->volume)); o.set("loop", a->loop); o.set("playOnStart", a->playOnStart);
    o.set("spatial", a->spatial); o.set("minDistance", static_cast<double>(a->minDistance)); o.set("maxDistance", static_cast<double>(a->maxDistance)); j.set("audio", o);
  }
}
inline void loadAudio(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("audio")) {
    AudioSource a; const auto& o = j["audio"]; ser::copyStr(a.clip, sizeof a.clip, o["clip"].asString()); a.volume = ser::clampNum(o, "volume", 1.f, 0.f, 100.f);
    a.loop = ser::flag(o, "loop", true); a.playOnStart = ser::flag(o, "playOnStart", true); a.spatial = ser::flag(o, "spatial", true);
    a.minDistance = ser::clampNum(o, "minDistance", 1.f, 0.f, 1e6f); a.maxDistance = ser::clampNum(o, "maxDistance", 30.f, a.minDistance, 1e6f); w.add<AudioSource>(e, a);
  }
}

inline void saveAnimator(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* an = w.get<AnimatorComp>(e)) {
    Json o = Json::object(); o.set("graph", std::string(an->graph)); o.set("speed", static_cast<double>(an->speed)); o.set("enabled", an->enabled);
    Json arr = Json::array();
    for (const AnimParam& p : an->params) { Json po = Json::object(); po.set("name", std::string(p.name)); po.set("value", static_cast<double>(p.value)); arr.push(po); }
    o.set("params", arr); j.set("animator", o);
  }
}
inline void loadAnimator(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("animator") && j["animator"].isObject()) {   // entrada nao confiavel: limita parametros e prende a velocidade
    AnimatorComp an; const auto& o = j["animator"];
    ser::copyStr(an.graph, sizeof an.graph, o["graph"].asString()); an.speed = std::clamp(ser::num(o, "speed", 1.f), -100.f, 100.f); an.enabled = ser::flag(o, "enabled", true);
    if (o.has("params")) for (auto& po : o["params"].items()) {
      if (an.params.size() >= static_cast<size_t>(kMaxAnimParams) || !po.isObject()) break;
      AnimParam p; ser::copyStr(p.name, sizeof p.name, po["name"].asString()); p.value = std::clamp(ser::num(po, "value", 0.f), -1e9f, 1e9f);
      if (p.name[0]) an.params.push_back(p);
    }
    w.add<AnimatorComp>(e, an);
  }
}

inline void saveRig(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* rg = w.get<RigComp>(e)) { Json o = Json::object(); o.set("rig", std::string(rg->rig)); o.set("enabled", rg->enabled); j.set("rigComp", o); }
}
inline void loadRig(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("rigComp") && j["rigComp"].isObject()) { RigComp rg; const auto& o = j["rigComp"]; ser::copyStr(rg.rig, sizeof rg.rig, o["rig"].asString()); rg.enabled = ser::flag(o, "enabled", true); w.add<RigComp>(e, rg); }
}

inline void saveFlags(tool::World& w, tool::Entity e, tool::Json& j) {
  if (const Inactive* off = std::as_const(w).get<Inactive>(e)) {
    j.set("inactive", true);
    const Parent* up = std::as_const(w).get<Parent>(e);
    if (off->self && up && w.has<Inactive>(up->e)) j.set("inactiveSelf", true);   // so aqui o arquivo nao diz sozinho
  }
  if (w.has<Locked>(e)) j.set("locked", true);
}
inline void loadFlags(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j["inactive"].isBool() && j["inactive"].asBool()) w.add<Inactive>(e, Inactive{ser::flag(j, "inactiveSelf", false)});
  if (j["locked"].isBool() && j["locked"].asBool()) w.add<Locked>(e, Locked{});
}

inline void saveNarrativeManager(tool::World& w, tool::Entity e, tool::Json& j) {
  if (const auto* nm = std::as_const(w).get<NarrativeManagerComp>(e)) {
    tool::Json o = tool::Json::object();
    o.set("graphPath", std::string(nm->graphPath));
    o.set("persistGlobals", nm->persistGlobals);
    j.set("narrativeManager", o);
  }
}

inline void loadNarrativeManager(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (!j.has("narrativeManager") || !j["narrativeManager"].isObject()) return;
  const auto& o = j["narrativeManager"];
  NarrativeManagerComp nm;
  ser::copyStr(nm.graphPath, sizeof nm.graphPath, o["graphPath"].asString());
  nm.persistGlobals = ser::flag(o, "persistGlobals", true);
  w.add<NarrativeManagerComp>(e, nm);
}

inline void saveEffectBox(tool::World& w, tool::Entity e, tool::Json& j) {
  if (const auto* b = std::as_const(w).get<tool::scene::EffectBoxComp>(e)) {
    tool::Json o = tool::Json::object();
    o.set("shape", static_cast<int>(b->shape));
    o.set("halfExtents", ser::vec(b->halfExtents, 3));
    o.set("radius", static_cast<double>(b->radius));
    o.set("blendDistance", static_cast<double>(b->blendDistance));
    o.set("priority", b->priority);
    o.set("enabled", b->enabled);
    o.set("overridePostFx", b->overridePostFx);
    o.set("exposure", static_cast<double>(b->exposure));
    o.set("saturation", static_cast<double>(b->saturation));
    o.set("overrideFog", b->overrideFog);
    o.set("fogColor", ser::vec(b->fogColor, 3));
    o.set("fogDensity", static_cast<double>(b->fogDensity));
    o.set("overrideReverb", b->overrideReverb);
    o.set("reverbWet", static_cast<double>(b->reverbWet));
    o.set("reverbRoomSize", static_cast<double>(b->reverbRoomSize));
    o.set("overrideParticles", b->overrideParticles);
    o.set("particleRateScale", static_cast<double>(b->particleRateScale));
    j.set("effectBox", o);
  }
}

inline void loadEffectBox(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (!j.has("effectBox") || !j["effectBox"].isObject()) return;
  const auto& o = j["effectBox"];
  tool::scene::EffectBoxComp b;
  b.shape = static_cast<tool::scene::EffectBoxComp::Shape>(std::clamp(static_cast<int>(ser::num(o, "shape", 0.f)), 0, 2));
  ser::readVec(o["halfExtents"], b.halfExtents, 3);
  b.radius = ser::clampNum(o, "radius", 5.f, 0.f, 10000.f);
  b.blendDistance = ser::clampNum(o, "blendDistance", 1.5f, 0.f, 1000.f);
  b.priority = std::clamp(static_cast<int>(ser::num(o, "priority", 0.f)), -1000, 1000);
  b.enabled = ser::flag(o, "enabled", true);
  b.overridePostFx = ser::flag(o, "overridePostFx", false);
  b.exposure = ser::clampNum(o, "exposure", 1.f, 0.05f, 10.f);
  b.saturation = ser::clampNum(o, "saturation", 1.f, 0.f, 3.f);
  b.overrideFog = ser::flag(o, "overrideFog", false);
  ser::readVec(o["fogColor"], b.fogColor, 3);   // cena antiga sem a chave fica na cor padrao
  for (float& c : b.fogColor) c = std::clamp(c, 0.f, 1.f);
  b.fogDensity = ser::clampNum(o, "fogDensity", 0.02f, 0.f, 1.f);
  b.overrideReverb = ser::flag(o, "overrideReverb", false);
  b.reverbWet = ser::clampNum(o, "reverbWet", 0.35f, 0.f, 1.f);
  b.reverbRoomSize = ser::clampNum(o, "reverbRoomSize", 1.5f, 0.1f, 10.f);
  b.overrideParticles = ser::flag(o, "overrideParticles", false);
  b.particleRateScale = ser::clampNum(o, "particleRateScale", 1.f, 0.f, 10.f);
  w.add<tool::scene::EffectBoxComp>(e, b);
}

inline void saveProjectile(tool::World& w, tool::Entity e, tool::Json& j) {
  if (const auto* pr = std::as_const(w).get<tool::scene::ProjectileComp>(e)) {
    tool::Json o = tool::Json::object();
    o.set("speed", static_cast<double>(pr->speed));
    o.set("maxLife", static_cast<double>(pr->maxLife));
    o.set("maxDistance", static_cast<double>(pr->maxDistance));
    tool::Json dir = tool::Json::array();
    for (const float v : pr->direction) dir.push(static_cast<double>(v));
    o.set("direction", dir);
    o.set("launchOnCreate", pr->launchOnCreate);
    o.set("destroyOnCollide", pr->destroyOnCollide);
    if (pr->hitEvent[0]) o.set("hitEvent", std::string(pr->hitEvent));
    o.set("radius", static_cast<double>(pr->radius));
    o.set("maxCapacity", static_cast<double>(pr->maxCapacity));
    o.set("recycleOldest", pr->recycleOldest);
    j.set("projectile", o);
  }
}

inline void loadProjectile(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (!j.has("projectile") || !j["projectile"].isObject()) return;
  const auto& o = j["projectile"];
  tool::scene::ProjectileComp pr;
  pr.speed = ser::clampNum(o, "speed", 20.f, 0.f, 5000.f);
  pr.maxLife = ser::clampNum(o, "maxLife", 2.f, 0.05f, 300.f);
  pr.radius = ser::clampNum(o, "radius", 0.15f, 0.01f, 50.f);
  pr.maxDistance = ser::clampNum(o, "maxDistance", 500.f, 0.f, 1e6f);
  if (o.has("direction")) ser::readVec(o["direction"], pr.direction, 3);
  pr.launchOnCreate = ser::flag(o, "launchOnCreate", true);
  pr.destroyOnCollide = ser::flag(o, "destroyOnCollide", true);
  if (o.has("hitEvent")) ser::copyStr(pr.hitEvent, sizeof pr.hitEvent, o["hitEvent"].asString());
  pr.maxCapacity = static_cast<std::uint32_t>(std::clamp(static_cast<int>(ser::num(o, "maxCapacity", 256.f)), 1, 16384));
  pr.recycleOldest = ser::flag(o, "recycleOldest", false);
  w.add<tool::scene::ProjectileComp>(e, pr);
}

inline void saveDetailLevel(tool::World& w, tool::Entity e, tool::Json& j) {
  const auto* d = std::as_const(w).get<tool::scene::DetailLevelComp>(e);
  if (!d) return;
  tool::Json o = tool::Json::object();
  o.set("enabled", d->enabled);
  o.set("mediumDistance", static_cast<double>(d->mediumDistance));
  o.set("farDistance", static_cast<double>(d->farDistance));
  o.set("scriptMedium", static_cast<double>(d->scriptMedium));
  o.set("scriptFar", static_cast<double>(d->scriptFar));
  o.set("soundFar", d->soundFar);
  o.set("shadowFar", d->shadowFar);
  o.set("rayTracingFar", d->rayTracingFar);
  o.set("onlyFar", d->onlyFar);
  j.set("detailLevel", o);
}

inline void loadDetailLevel(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (!j.has("detailLevel") || !j["detailLevel"].isObject()) return;
  const auto& o = j["detailLevel"];
  tool::scene::DetailLevelComp d;
  const auto frames = [&](const char* key, int def) {
    return static_cast<int>(ser::clampNum(o, key, static_cast<float>(def), 1.f, static_cast<float>(tool::scene::kMaxScriptEvery)));
  };
  d.enabled = ser::flag(o, "enabled", true);
  d.mediumDistance = ser::clampNum(o, "mediumDistance", d.mediumDistance, 0.f, 1e5f);
  d.farDistance = ser::clampNum(o, "farDistance", d.farDistance, 0.f, 1e5f);
  d.scriptMedium = frames("scriptMedium", d.scriptMedium);
  d.scriptFar = frames("scriptFar", d.scriptFar);
  d.soundFar = ser::flag(o, "soundFar", false);
  d.shadowFar = ser::flag(o, "shadowFar", false);
  d.rayTracingFar = ser::flag(o, "rayTracingFar", false);
  d.onlyFar = ser::flag(o, "onlyFar", false);
  w.add<tool::scene::DetailLevelComp>(e, d);
}

inline void saveEntityManager(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (w.has<EntityManagerTag>(e)) {   // Entity Manager da cena (M8) + ajustes do caminho de GPU
    j.set("entityManager", true);
    if (const EntityManagerTag* emt = std::as_const(w).get<EntityManagerTag>(e)) {
      Json o = Json::object(); o.set("gpu", emt->gpuDriven); o.set("minPixels", static_cast<double>(emt->minPixels));
      o.set("lodPixels1", static_cast<double>(emt->lodPixels1)); o.set("lodPixels2", static_cast<double>(emt->lodPixels2));
      o.set("streaming", emt->streamingEnabled); o.set("regionSize", static_cast<double>(emt->regionSize));
      o.set("loadRadius", static_cast<double>(emt->loadRadius)); o.set("unloadRadius", static_cast<double>(emt->unloadRadius));
      j.set("entityManagerCfg", o);
    }
  }
}
inline void loadEntityManager(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j["entityManager"].isBool() && j["entityManager"].asBool()) {
    EntityManagerTag emt;
    if (j.has("entityManagerCfg") && j["entityManagerCfg"].isObject()) {   // cenas antigas nao tem: ficam os padroes
      const auto& o = j["entityManagerCfg"];
      emt.gpuDriven = ser::flag(o, "gpu", true);
      emt.minPixels = std::clamp(ser::num(o, "minPixels", 0.5f), 0.f, 64.f);
      emt.lodPixels1 = std::clamp(ser::num(o, "lodPixels1", 24.f), 0.f, 4096.f);
      emt.lodPixels2 = std::clamp(ser::num(o, "lodPixels2", 8.f), 0.f, 4096.f);
      emt.streamingEnabled = ser::flag(o, "streaming", false);
      emt.regionSize = std::clamp(ser::num(o, "regionSize", 64.f), 4.f, 256.f);
      emt.loadRadius = std::clamp(ser::num(o, "loadRadius", 400.f), 8.f, 10000.f);
      emt.unloadRadius = std::clamp(ser::num(o, "unloadRadius", 520.f), emt.loadRadius + 4.f, 12000.f);
    }
    w.add<EntityManagerTag>(e, emt);
  }
}

inline void saveScriptVars(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* sv = w.get<ScriptVars>(e); sv && !sv->items.empty()) {   // variaveis [visible] do script (M9)
    Json arr = Json::array();
    for (const ScriptVar& v : sv->items) {
      Json o = Json::object(); o.set("name", std::string(v.name)); o.set("type", v.type); o.set("def", std::string(v.def));
      o.set("num", static_cast<double>(v.num)); o.set("flag", v.flag); o.set("text", std::string(v.text)); o.set("rgb", ser::vec(v.rgb, 3));
      arr.push(o);
    }
    j.set("scriptVars", arr);
  }
}
inline void loadScriptVars(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("scriptVars")) {   // entrada nao confiavel: limita a quantidade e prende os valores
    ScriptVars sv;
    for (auto& o : j["scriptVars"].items()) {
      if (sv.items.size() >= static_cast<size_t>(kMaxScriptVars) || !o.isObject()) break;
      ScriptVar v;
      ser::copyStr(v.name, sizeof v.name, o["name"].asString()); ser::copyStr(v.def, sizeof v.def, o["def"].asString());
      ser::copyStr(v.text, sizeof v.text, o["text"].asString());
      v.type = std::clamp(static_cast<int>(o["type"].asNumber(0)), 0, 3);
      v.num = std::clamp(ser::num(o, "num", 0.f), -1e9f, 1e9f); v.flag = ser::flag(o, "flag", false);
      ser::readVec(o["rgb"], v.rgb, 3); for (float& c : v.rgb) c = std::clamp(c, 0.f, 1.f);
      if (v.name[0]) sv.items.push_back(v);
    }
    if (!sv.items.empty()) w.add<ScriptVars>(e, sv);
  }
}

inline void saveVoxels(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* vc = w.get<VoxelChunk>(e)) {
    Json o = Json::object(); o.set("cell", static_cast<double>(vc->cell)); o.set("palette", ser::vec(&vc->palette[0][0], kBlockTypes * 4));
    Json rle = Json::array();
    for (int i = 0; i < kChunkBlocks;) { const unsigned char v = vc->blocks[i]; int n = 1; while (i + n < kChunkBlocks && vc->blocks[i + n] == v) ++n; rle.push(static_cast<int>(v)); rle.push(n); i += n; }
    o.set("rle", rle); j.set("voxels", o);
  }
}
inline void loadVoxels(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("voxels")) {
    VoxelChunk vc; const auto& o = j["voxels"]; vc.cell = ser::clampNum(o, "cell", 1.f, 0.01f, 100.f);
    // Paleta: cenas novas gravam RGBA por tipo (kBlockTypes * 4); antigas, so RGB (kBlockTypes * 3). Le por tipo, para
    // que o formato antigo nao desloque as cores; sem alfa gravado, o alfa fica 1.
    {
      const auto& pal = o["palette"].items();
      const std::size_t stride = pal.size() >= static_cast<std::size_t>(kBlockTypes) * 4 ? 4 : 3;
      for (int t = 0; t < kBlockTypes; ++t) {
        for (int c = 0; c < 3; ++c) {
          const std::size_t idx = static_cast<std::size_t>(t) * stride + static_cast<std::size_t>(c);
          if (idx < pal.size()) vc.palette[t][c] = static_cast<float>(pal[idx].asNumber(vc.palette[t][c]));
        }
        if (stride == 4) vc.palette[t][3] = static_cast<float>(pal[static_cast<std::size_t>(t) * 4 + 3].asNumber(1.0));
      }
    }
    int pos = 0; const auto& runs = o["rle"].items();
    for (size_t k = 0; k + 1 < runs.size() && pos < kChunkBlocks; k += 2) {
      const int v = std::clamp(static_cast<int>(runs[k].asNumber(0)), 0, kBlockTypes - 1);
      const int cnt = std::clamp(static_cast<int>(runs[k + 1].asNumber(0)), 0, kChunkBlocks - pos);
      for (int q = 0; q < cnt; ++q) vc.blocks[pos++] = static_cast<unsigned char>(v);
    }
    w.add<VoxelChunk>(e, vc);
  }
}

inline void loadLegacyParticles(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("particles") && !j.has("particlesFx")) {   // cena antiga (ParticleComp, removido): vira ParticleFxComp equivalente
    tool::particles::LegacyEmitter p; const auto& o = j["particles"]; p.emitting = ser::flag(o, "emitting", true); p.loop = ser::flag(o, "loop", true); p.maxParticles = std::clamp(static_cast<int>(o["max"].asNumber(200)), 1, 5000);
    p.rate = ser::clampNum(o, "rate", 40.f, 0.f, 5000.f); p.lifetime = ser::clampNum(o, "lifetime", 1.5f, 0.05f, 60.f); p.speed = ser::clampNum(o, "speed", 3.f, 0.f, 500.f); p.spread = ser::clampNum(o, "spread", 25.f, 0.f, 180.f);
    p.size = ser::clampNum(o, "size", 0.12f, 0.001f, 50.f); p.sizeEnd = ser::clampNum(o, "sizeEnd", 0.02f, 0.f, 50.f); p.gravityScale = ser::clampNum(o, "gravityScale", 1.f, -10.f, 10.f);
    p.bounce = ser::clampNum(o, "bounce", 0.f, 0.f, 1.f); p.floorY = ser::clampNum(o, "floorY", -1000.f, -1e5f, 1e5f);
    ser::readVec(o["color"], p.color, 3); ser::readVec(o["colorEnd"], p.colorEnd, 3); p.alpha = ser::clampNum(o, "alpha", 0.9f, 0.f, 1.f); p.worldSpace = ser::flag(o, "worldSpace", true);
    for (int c = 0; c < 3; ++c) { p.color2[c] = p.color[c] + (p.colorEnd[c] - p.color[c]) / 3.f; p.color3[c] = p.color[c] + (p.colorEnd[c] - p.color[c]) * 2.f / 3.f; }
    ser::readVec(o["color2"], p.color2, 3); ser::readVec(o["color3"], p.color3, 3);
    p.form = std::clamp(static_cast<int>(o["form"].asNumber(0)), 0, 6); p.area = std::clamp(static_cast<int>(o["area"].asNumber(0)), 0, 2);
    ser::readVec(o["areaSize"], p.areaSize, 3);
    p.fadeOpacity = ser::flag(o, "fadeOpacity", true); p.fadeDelay = ser::clampNum(o, "fadeDelay", 0.f, 0.f, 600.f);
    p.route = ser::flag(o, "route", false); { int k = 0; for (auto& v : o["routePts"].items()) if (k < 8) { ser::readVec(v, p.routePts[k], 3); ++k; } p.routeCount = k; }
    p.tornado = ser::flag(o, "tornado", false); p.tornadoSpeed = ser::clampNum(o, "tornadoSpeed", 1.5f, -20.f, 20.f);
    p.tornadoRadius = ser::clampNum(o, "tornadoRadius", 0.6f, 0.f, 50.f); p.tornadoHeight = ser::clampNum(o, "tornadoHeight", 2.f, -100.f, 100.f);
    const float g0[3] = {0.f, -9.8f, 0.f};   // gravidade padrao do mundo (a da cena nao e conhecida aqui)
    tool::particles::LegacyConversion cv = tool::particles::effectFromLegacy(p, g0);
    ParticleFxComp pf; pf.fx = std::move(cv.fx); pf.playing = cv.playing; pf.maxParticles = cv.maxParticles; pf.file[0] = 0;   // sem arquivo: efeito feito a mao
    w.add<ParticleFxComp>(e, std::move(pf));
    tool::logInfo("Particulas: o objeto '" + j["name"].asString() + "' tinha o sistema antigo (ParticleComp) e foi convertido para ParticleFxComp (taxa " +
                  std::to_string(static_cast<int>(p.rate)) + ", maximo " + std::to_string(cv.maxParticles) + "). Salve a cena para gravar no formato novo.");
  }
}

inline void saveParticles(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* p = w.get<ParticleFxComp>(e)) {   // particulas: o efeito vai inteiro na cena (formato da biblioteca)
    Json o = Json::object(); o.set("file", std::string(p->file)); o.set("playing", p->playing); o.set("mode2D", p->mode2D); o.set("auto2D", p->auto2D);
    if (p->useEcs) o.set("ecs", true);
    o.set("max", p->maxParticles); o.set("effect", tool::particles::effectToJson(p->fx));
    if (p->useShaderGraph) { o.set("shaderGraph", true); o.set("graph", shader_graph::toJson(p->graph)); }   // so quando ligado
    if (p->fluid) o.set("fluid", true);   // so quando ligado
    if (p->emitLight) {
      o.set("emitLight", true);
      o.set("lightColor", ser::vec(p->lightColor, 3));
      o.set("lightIntensity", static_cast<double>(p->lightIntensity));
      o.set("lightRange", static_cast<double>(p->lightRange));
      o.set("lightNoise", static_cast<double>(p->lightNoise));
      o.set("lightNoiseSpeed", static_cast<double>(p->lightNoiseSpeed));
      o.set("lightJitter", static_cast<double>(p->lightJitter));
      if (p->lightCastShadow) o.set("lightCastShadow", true);
    }
    j.set("particlesFx", o);
  }
}
inline void loadParticles(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("particlesFx")) {   // particulas v2; efeito invalido na cena: aviso e fica o padrao (fumaca)
    ParticleFxComp p; const auto& o = j["particlesFx"];
    ser::copyStr(p.file, sizeof p.file, o["file"].asString()); p.playing = ser::flag(o, "playing", true); p.mode2D = ser::flag(o, "mode2D", false); p.auto2D = ser::flag(o, "auto2D", !o.has("mode2D") || !p.mode2D);   // arquivo antigo com 2D ligado = escolha explicita
    p.useEcs = ser::flag(o, "ecs", false);
    p.maxParticles = std::clamp(static_cast<int>(o["max"].asNumber(4000)), 1, 1000000);
    if (o.has("effect")) {
      if (auto fx = tool::particles::effectFromJson(o["effect"])) p.fx = std::move(*fx);
      else tool::logWarn("Particulas: efeito invalido na cena (formato/modulo/valor desconhecido); usando o padrao.");
    }
    if (ser::flag(o, "shaderGraph", false) && o.has("graph")) { p.useShaderGraph = true; p.graph = shader_graph::fromJson(o["graph"]); }
    p.fluid = ser::flag(o, "fluid", false);
    p.emitLight = ser::flag(o, "emitLight", false);
    if (o.has("lightColor")) ser::readVec(o["lightColor"], p.lightColor, 3);
    p.lightIntensity = ser::clampNum(o, "lightIntensity", 3.5f, 0.f, 50.f);
    p.lightRange = ser::clampNum(o, "lightRange", 8.f, 0.1f, 200.f);
    p.lightNoise = ser::clampNum(o, "lightNoise", 0.35f, 0.f, 1.f);
    p.lightNoiseSpeed = ser::clampNum(o, "lightNoiseSpeed", 7.f, 0.1f, 40.f);
    p.lightJitter = ser::clampNum(o, "lightJitter", 0.12f, 0.f, 2.f);
    p.lightCastShadow = ser::flag(o, "lightCastShadow", false);
    w.add<ParticleFxComp>(e, std::move(p));
  }
}

}  // namespace editor::scene_io
