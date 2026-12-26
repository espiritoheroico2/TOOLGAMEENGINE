// Cena em JSON: malha, luz, camera e efeitos de imagem. Um par salvar/abrir por grupo, chamado por saveEntity/loadEntity.
// So components.hpp inclui este arquivo, depois de declarar os tipos (por isso ele nao inclui components.hpp).
#pragma once

namespace editor::scene_io {

inline void saveMesh(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* mr = w.get<MeshRenderer>(e); mr && !w.has<SpriteRenderer>(e)) {   // sprite: o MeshRenderer e derivado, nao salvo
    Json o = Json::object(); o.set("shape", mr->shape); o.set("color", ser::vec(mr->color, 3)); o.set("roughness", static_cast<double>(mr->roughness));
    o.set("metallic", static_cast<double>(mr->metallic)); o.set("model", std::string(mr->modelPath())); o.set("texture", std::string(mr->texturePath()));
    o.set("castShadow", mr->castShadow); o.set("receiveShadow", mr->receiveShadow); o.set("node", mr->node);
    o.set("emissive", ser::vec(mr->emissive, 4)); o.set("emissiveIntensity", static_cast<double>(mr->emissiveIntensity)); o.set("emissionOn", mr->emissionOn); o.set("opacity", static_cast<double>(mr->opacity));
    o.set("fogOn", mr->fogOn); o.set("fogColor", ser::vec(mr->fogColor, 4)); o.set("fogStart", static_cast<double>(mr->fogStart)); o.set("fogEnd", static_cast<double>(mr->fogEnd)); o.set("fogAmount", static_cast<double>(mr->fogAmount));
    if (mr->materialId != 0) o.set("material", std::string(mr->materialName()));   // so quando ha material (cenas sem material ficam iguais)
    // Campos avancados: so gravados quando diferem do padrao (cenas antigas ficam identicas).
    if (mr->normalMapId != 0) o.set("normalMap", std::string(mr->normalMapPath()));
    if (mr->normalStrength != 1.f) o.set("normalStrength", static_cast<double>(mr->normalStrength));
    if (mr->uvTiling[0] != 1.f || mr->uvTiling[1] != 1.f) o.set("uvTiling", ser::vec(mr->uvTiling, 2));
    if (mr->uvOffset[0] != 0.f || mr->uvOffset[1] != 0.f) o.set("uvOffset", ser::vec(mr->uvOffset, 2));
    if (mr->alphaCutoff != 0.f) o.set("alphaCutoff", static_cast<double>(mr->alphaCutoff));
    if (mr->doubleSided) o.set("doubleSided", true);
    if (mr->shaderMode != 0) o.set("shaderMode", static_cast<int>(mr->shaderMode));
    if (mr->blendMode != 0) o.set("blendMode", static_cast<int>(mr->blendMode));
    if (mr->clearcoat > 0.f) o.set("clearcoat", static_cast<double>(mr->clearcoat));
    if (mr->transmission > 0.f) o.set("transmission", static_cast<double>(mr->transmission));
    if (mr->sspEnabled) o.set("sspEnabled", true);
    j.set("mesh", o);
  }
}
inline void loadMesh(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("mesh")) {
    MeshRenderer m; const auto& o = j["mesh"]; m.shape = static_cast<int>(o["shape"].asNumber(0)); ser::readVec(o["color"], m.color, 3);
    m.roughness = ser::clampNum(o, "roughness", 0.5f, 0.f, 1.f); m.metallic = ser::clampNum(o, "metallic", 0.f, 0.f, 1.f); m.setModelPath(o["model"].asString()); m.setTexturePath(o["texture"].asString());
    m.castShadow = ser::flag(o, "castShadow", true); m.receiveShadow = ser::flag(o, "receiveShadow", true);
    m.node = static_cast<int>(o["node"].asNumber(-1));
    ser::readVec(o["emissive"], m.emissive, 4); m.emissiveIntensity = ser::clampNum(o, "emissiveIntensity", 0.f, 0.f, 1e6f);
    m.opacity = ser::clampNum(o, "opacity", 1.f, 0.f, 1.f);
    m.emissionOn = o.has("emissionOn") ? ser::flag(o, "emissionOn", false) : m.emissiveIntensity > 0.f;
    m.fogOn = ser::flag(o, "fogOn", false); ser::readVec(o["fogColor"], m.fogColor, 4);
    m.fogStart = ser::num(o, "fogStart", 5.f); m.fogEnd = ser::num(o, "fogEnd", 50.f);
    m.fogAmount = ser::clampNum(o, "fogAmount", 1.f, 0.f, 1.f);
    m.setMaterialName(o["material"].asString());   // ausente = vazio
    m.setNormalMapPath(o["normalMap"].asString());
    m.normalStrength = ser::clampNum(o, "normalStrength", 1.f, 0.f, 2.f);
    ser::readVec(o["uvTiling"], m.uvTiling, 2); ser::readVec(o["uvOffset"], m.uvOffset, 2);
    for (float& t : m.uvTiling) if (!(t > 0.f)) t = 1.f;   // tiling precisa ser > 0
    m.alphaCutoff = ser::clampNum(o, "alphaCutoff", 0.f, 0.f, 1.f);
    m.doubleSided = ser::flag(o, "doubleSided", false);
    m.shaderMode = static_cast<std::uint8_t>(std::clamp(static_cast<int>(ser::num(o, "shaderMode", 0.f)), 0, 6));
    m.blendMode = static_cast<std::uint8_t>(std::clamp(static_cast<int>(ser::num(o, "blendMode", 0.f)), 0, 3));
    m.clearcoat = ser::clampNum(o, "clearcoat", 0.f, 0.f, 1.f);
    m.transmission = ser::clampNum(o, "transmission", 0.f, 0.f, 1.f);
    m.sspEnabled = ser::flag(o, "sspEnabled", false);
    if (m.shape < 0 || m.shape > 9) m.shape = 0;
    w.add<MeshRenderer>(e, m);
  }
}

inline void savePartMaterials(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* po = w.get<PartOverrides>(e)) {
    Json arr = Json::array();
    for (const PartOverride& it : po->items) {
      Json o = Json::object(); o.set("part", it.part); o.set("color", ser::vec(it.color, 3));
      o.set("roughness", static_cast<double>(it.roughness)); o.set("metallic", static_cast<double>(it.metallic));
      o.set("texture", std::string(it.texture)); arr.push(o);
    }
    j.set("partMaterials", arr);
  }
}
inline void loadPartMaterials(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("partMaterials")) {
    PartOverrides po;
    for (const auto& o : j["partMaterials"].items()) {
      PartOverride it; it.part = static_cast<int>(o["part"].asNumber(0));
      ser::readVec(o["color"], it.color, 3); it.roughness = ser::clampNum(o, "roughness", 0.5f, 0.f, 1.f); it.metallic = ser::clampNum(o, "metallic", 0.f, 0.f, 1.f);
      ser::copyStr(it.texture, sizeof it.texture, o["texture"].asString());
      po.items.push_back(it);
    }
    w.add<PartOverrides>(e, po);
  }
}

inline void saveMeshSlots(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* ms = w.get<MeshSlotsComp>(e)) {   // multimaterial: nomes dos slots + slot de cada face
    Json o = Json::object(); Json names = Json::array(); Json faces = Json::array();
    for (const std::string& n : ms->materials) names.push(n);
    for (std::uint16_t f : ms->faceSlot) faces.push(static_cast<int>(f));
    o.set("materials", names); o.set("faces", faces);
    j.set("meshSlots", o);
  }
}
inline void loadMeshSlots(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("meshSlots")) {   // cenas antigas nao tem a chave: nada e criado
    const auto& o = j["meshSlots"];
    MeshSlotsComp ms;
    ms.materials.clear();
    for (const auto& n : o["materials"].items()) ms.materials.push_back(n.asString());
    if (ms.materials.empty()) ms.materials.push_back(std::string());
    for (const auto& f : o["faces"].items()) {
      const double v = f.asNumber(0.0);
      ms.faceSlot.push_back(static_cast<std::uint16_t>(v < 0.0 ? 0.0 : (v > 65535.0 ? 0.0 : v)));
    }
    w.add<MeshSlotsComp>(e, ms);
  }
}

inline void saveMeshFix(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* fx = w.get<MeshImportFix>(e)) {   // ajuste de pivo/eixos do objeto (so existe quando ativado)
    Json o = Json::object(); o.set("pivot", ser::vec(fx->pivot, 3)); o.set("rot", ser::vec(fx->rot, 3)); o.set("flip", ser::vec(fx->flip, 3));
    j.set("meshFix", o);
  }
}
inline void loadMeshFix(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("meshFix")) {   // cenas antigas nao tem a chave: nada e criado
    const auto& o = j["meshFix"];
    MeshImportFix fx;
    ser::readVec(o["pivot"], fx.pivot, 3); ser::readVec(o["rot"], fx.rot, 3); ser::readVec(o["flip"], fx.flip, 3);
    for (float& f : fx.flip) f = (f < 0.f) ? -1.f : 1.f;   // espelho so vale -1 ou 1 (evita escala acidental)
    w.add<MeshImportFix>(e, fx);
  }
}

inline void saveLight(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* lc = w.get<LightComp>(e)) {
    Json o = Json::object(); const tool::Light& l = lc->light;
    o.set("type", static_cast<int>(l.type)); o.set("color", ser::vec(&l.color.x, 3)); o.set("intensity", static_cast<double>(l.intensity)); o.set("range", static_cast<double>(l.range));
    o.set("direction", ser::vec(&l.direction.x, 3)); o.set("castShadow", l.castShadow); o.set("syncRot", lc->syncRot); o.set("target", std::string(lc->target)); o.set("colorAlpha", static_cast<double>(lc->colorAlpha));
    o.set("innerAngle", static_cast<double>(l.innerAngle)); o.set("outerAngle", static_cast<double>(l.outerAngle));
    o.set("volMode", static_cast<int>(l.volMode)); o.set("vol", ser::volumetric(l.vol)); o.set("volTint", ser::vec(&l.volTint.x, 3)); j.set("light", o);
  }
}
inline void loadLight(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("light")) {
    tool::Light l; const auto& o = j["light"]; const int ty = static_cast<int>(o["type"].asNumber(1)); l.type = static_cast<tool::LightType>(ty < 0 || ty > 2 ? 1 : ty);
    ser::readVec(o["color"], &l.color.x, 3); l.intensity = ser::clampNum(o, "intensity", 1.f, 0.f, 1e6f); l.range = ser::clampNum(o, "range", 10.f, 0.01f, 1e6f); ser::readVec(o["direction"], &l.direction.x, 3); l.castShadow = ser::flag(o, "castShadow", false);
    l.outerAngle = ser::clampNum(o, "outerAngle", l.outerAngle, 0.02f, 1.5f); l.innerAngle = ser::clampNum(o, "innerAngle", l.innerAngle, 0.f, l.outerAngle);
    l.volMode = ser::volumetricMode(o); l.vol = ser::readVolumetric(o["vol"], l.vol); if (o.has("volTint")) ser::readVec(o["volTint"], &l.volTint.x, 3);
    LightComp lcomp{l}; lcomp.syncRot = ser::flag(o, "syncRot", false); lcomp.colorAlpha = ser::clampNum(o, "colorAlpha", 1.f, 0.f, 1.f); ser::copyStr(lcomp.target, sizeof lcomp.target, o["target"].asString());
    w.add<LightComp>(e, lcomp);
  }
}

inline void saveGlobalLight(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* g = w.get<GlobalLight>(e)) {
    Json o = Json::object(); o.set("color", ser::vec(g->color, 4)); o.set("intensity", static_cast<double>(g->intensity)); o.set("azimuth", static_cast<double>(g->azimuth));
    o.set("elevation", static_cast<double>(g->elevation)); o.set("ambient", ser::vec(g->ambient, 3)); o.set("dynamic", g->dynamic); o.set("dayHours", static_cast<double>(g->dayHours)); o.set("secondsPerHour", static_cast<double>(g->secondsPerHour));
    Json keys = Json::array();   // pontos de cor do ciclo: {hour, color[3]}
    for (const SkyKey& k : g->skyKeys) { Json kk = Json::object(); kk.set("hour", static_cast<double>(k.hour)); kk.set("color", ser::vec(k.color, 4)); keys.push(kk); }
    o.set("skyKeys", keys);
    o.set("volMode", static_cast<int>(g->volMode)); o.set("vol", ser::volumetric(g->vol)); o.set("volTint", ser::vec(&g->volTint.x, 3));
    o.set("castShadow", g->castShadow); j.set("globalLight", o);
  }
}
inline void loadGlobalLight(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("globalLight")) {
    GlobalLight g; const auto& o = j["globalLight"]; ser::readRgba(o["color"], g.color); g.intensity = ser::clampNum(o, "intensity", g.intensity, 0.f, 1e6f);
    g.azimuth = ser::num(o, "azimuth", g.azimuth); g.elevation = ser::num(o, "elevation", g.elevation); ser::readVec(o["ambient"], g.ambient, 3);
    g.dynamic = ser::flag(o, "dynamic", false);
    g.dayHours = ser::clampNum(o, "dayHours", 24.f, 0.5f, 240.f);
    g.secondsPerHour = ser::clampNum(o, "secondsPerHour", 60.f, 0.1f, 3600.f);
    if (o.has("skyKeys")) for (const auto& it : o["skyKeys"].items()) {   // cores do ciclo; pontos sem cor valida ficam de fora
      SkyKey k; k.hour = ser::clampNum(it, "hour", 12.f, 0.f, 240.f); ser::readRgba(it["color"], k.color);   // dados antigos sem alfa: alfa 1
      g.skyKeys.push_back(k);
    }
    g.volMode = ser::volumetricMode(o); g.vol = ser::readVolumetric(o["vol"], g.vol); if (o.has("volTint")) ser::readVec(o["volTint"], &g.volTint.x, 3);
    g.castShadow = ser::flag(o, "castShadow", true); w.add<GlobalLight>(e, g);
  }
}

inline void saveCamera(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* c = w.get<CameraComp>(e)) {
    Json o = Json::object(); o.set("fov", static_cast<double>(c->fovDeg)); o.set("near", static_cast<double>(c->nearZ)); o.set("far", static_cast<double>(c->farZ));
    o.set("ortho2D", c->ortho2D); o.set("orthoSize", static_cast<double>(c->orthoSize));
    o.set("soundEar", c->soundEar); o.set("earVolume", static_cast<double>(c->earVolume));
    o.set("layerMaskLo", static_cast<double>(static_cast<std::uint32_t>(c->layerMask & 0xffffffffull)));
    o.set("layerMaskHi", static_cast<double>(static_cast<std::uint32_t>(c->layerMask >> 32)));
    o.set("post", ser::postFx(c->post)); j.set("camera", o);
  }
}
inline void loadCamera(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("camera")) {
    CameraComp c; const auto& o = j["camera"]; c.fovDeg = ser::clampNum(o, "fov", c.fovDeg, 1.f, 179.f); c.nearZ = ser::clampNum(o, "near", c.nearZ, 0.001f, 1e5f); c.farZ = ser::clampNum(o, "far", c.farZ, c.nearZ * 1.01f, 1e7f);
    c.ortho2D = ser::flag(o, "ortho2D", false); c.orthoSize = ser::num(o, "orthoSize", c.orthoSize);
    c.soundEar = ser::flag(o, "soundEar", false); c.earVolume = ser::num(o, "earVolume", 1.f);
    if (o.has("layerMaskLo") || o.has("layerMaskHi")) {
      const std::uint64_t lo = static_cast<std::uint32_t>(o["layerMaskLo"].asNumber(0xffffffffu));
      const std::uint64_t hi = static_cast<std::uint32_t>(o["layerMaskHi"].asNumber(0xffffffffu));
      c.layerMask = lo | (hi << 32);
    }
    if (o.has("post")) c.post = ser::readPostFx(o["post"]);
    w.add<CameraComp>(e, c);
  }
}

inline void saveRenderLayer(tool::World& w, tool::Entity e, tool::Json& j) {
  if (auto* rl = w.get<RenderLayerComp>(e); rl && rl->layerId != 0) j.set("renderLayer", static_cast<double>(rl->layerId));
}
inline void loadRenderLayer(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("renderLayer") && j["renderLayer"].isNumber()) {
    const int lid = std::clamp(static_cast<int>(j["renderLayer"].asNumber(0)), 0, 63);
    w.add<RenderLayerComp>(e, RenderLayerComp{static_cast<std::uint32_t>(lid)});
  }
}

inline void saveSssLocal(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* sl = w.get<SssLocalComp>(e)) {
    Json o = Json::object();
    auto v3 = [&](const sss::V3& v) { float a[3] = {v.x, v.y, v.z}; return ser::vec(a, 3); };
    const int effMode = (sl->curve.mode != 0) ? std::clamp(sl->curve.mode, 0, 2) : (sl->curve.enabled ? 2 : 0);
    o.set("enabled", sl->curve.enabled);
    o.set("mode", effMode);
    o.set("preset", std::clamp(sl->curve.preset, 0, 4));
    o.set("scatterColor", ser::vec(sl->curve.scatterColor, 3));
    o.set("radius", static_cast<double>(sl->curve.radius));
    o.set("transmission", static_cast<double>(sl->curve.transmission));
    o.set("thickness", static_cast<double>(sl->curve.thickness));
    o.set("distortion", static_cast<double>(sl->curve.distortion));
    o.set("power", static_cast<double>(sl->curve.power));
    o.set("shadow", v3(sl->curve.shadow));
    o.set("neutral", v3(sl->curve.neutral));
    o.set("highlight", v3(sl->curve.highlight));
    o.set("wrap", static_cast<double>(sl->curve.wrap));
    o.set("strength", static_cast<double>(sl->curve.strength));
    j.set("sssLocal", o);
  }
}
inline void loadSssLocal(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("sssLocal") && j["sssLocal"].isObject()) {
    SssLocalComp sl;
    const auto& o = j["sssLocal"];
    sl.curve.enabled = ser::flag(o, "enabled", true);
    if (o.has("mode") && o["mode"].isNumber()) {
      sl.curve.mode = std::clamp(static_cast<int>(o["mode"].asNumber(0)), 0, 2);
      sl.curve.enabled = (sl.curve.mode != 0);
    } else {
      sl.curve.mode = sl.curve.enabled ? 2 : 0;
    }
    sl.curve.preset = std::clamp(static_cast<int>(o["preset"].asNumber(0)), 0, 4);
    if (o.has("scatterColor")) {
      ser::readVec(o["scatterColor"], sl.curve.scatterColor, 3);
      for (float& c : sl.curve.scatterColor) c = std::clamp(c, 0.f, 1.f);
    }
    sl.curve.radius = ser::clampNum(o, "radius", 0.012f, 0.0005f, 1.f);
    sl.curve.transmission = ser::clampNum(o, "transmission", 0.35f, 0.f, 2.f);
    sl.curve.thickness = ser::clampNum(o, "thickness", 0.5f, 0.01f, 5.f);
    sl.curve.distortion = ser::clampNum(o, "distortion", 0.25f, 0.f, 1.f);
    sl.curve.power = ser::clampNum(o, "power", 4.f, 1.f, 16.f);
    auto readV3 = [&](const char* k, sss::V3& dst) {
      float a[3] = {dst.x, dst.y, dst.z};
      ser::readVec(o[k], a, 3);
      dst = {std::clamp(a[0], 0.f, 1.f), std::clamp(a[1], 0.f, 1.f), std::clamp(a[2], 0.f, 1.f)};
    };
    readV3("shadow", sl.curve.shadow);
    readV3("neutral", sl.curve.neutral);
    readV3("highlight", sl.curve.highlight);
    sl.curve.wrap = ser::clampNum(o, "wrap", 0.3f, 0.f, 1.f);
    sl.curve.strength = ser::clampNum(o, "strength", 1.f, 0.f, 1.f);
    w.add<SssLocalComp>(e, sl);
  }
}

inline void saveLightProbe(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* lp = w.get<LightProbeComp>(e)) {
    Json o = Json::object();
    o.set("radius", static_cast<double>(lp->radius)); o.set("intensity", static_cast<double>(lp->intensity)); o.set("resolution", static_cast<double>(lp->resolution));
    o.set("autoBake", lp->autoBake); o.set("realtime", lp->realtime);
    o.set("transition", static_cast<double>(lp->transition)); o.set("occlusion", lp->occlusion);
    o.set("occlusionFade", static_cast<double>(lp->occlusionFade));
    o.set("bloom", lp->bloom); o.set("insideExposure", static_cast<double>(lp->insideExposure));
    o.set("shape", static_cast<double>(lp->shape));
    o.set("boxHalfX", static_cast<double>(lp->boxHalf[0])); o.set("boxHalfY", static_cast<double>(lp->boxHalf[1])); o.set("boxHalfZ", static_cast<double>(lp->boxHalf[2]));
    j.set("lightProbe", o);
  }
}
inline void loadLightProbe(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("lightProbe")) {   // Indirect Light Probe: a configuracao vai para a cena (a luz indireta baked nao; ela e refeita ao abrir)
    const auto& o = j["lightProbe"]; LightProbeComp lp;
    lp.radius = static_cast<float>(o["radius"].asNumber(lp.radius)); lp.intensity = static_cast<float>(o["intensity"].asNumber(lp.intensity));
    lp.resolution = static_cast<int>(o["resolution"].asNumber(lp.resolution));
    lp.autoBake = ser::flag(o, "autoBake", lp.autoBake); lp.realtime = ser::flag(o, "realtime", lp.realtime);
    lp.transition = ser::clampNum(o, "transition", 3.f, 0.f, 50.f);
    lp.occlusion = ser::flag(o, "occlusion", lp.occlusion);
    lp.occlusionFade = ser::clampNum(o, "occlusionFade", 0.5f, 0.f, 5.f);
    lp.bloom = ser::flag(o, "bloom", lp.bloom);
    lp.insideExposure = ser::clampNum(o, "insideExposure", 0.f, -4.f, 4.f);
    lp.shape = static_cast<std::uint8_t>(std::clamp(static_cast<int>(ser::num(o, "shape", 0.f)), 0, 1));
    lp.boxHalf[0] = ser::clampNum(o, "boxHalfX", 15.f, 0.5f, 200.f);
    lp.boxHalf[1] = ser::clampNum(o, "boxHalfY", 15.f, 0.5f, 200.f);
    lp.boxHalf[2] = ser::clampNum(o, "boxHalfZ", 15.f, 0.5f, 200.f);
    w.add<LightProbeComp>(e, lp);
  }
}

inline void saveLightWindow(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* lw = w.get<LightWindowComp>(e)) {
    Json o = Json::object();
    o.set("width", static_cast<double>(lw->width)); o.set("height", static_cast<double>(lw->height));
    o.set("vol", ser::volumetric(lw->vol)); o.set("tint", ser::vec(&lw->tint.x, 3));
    j.set("lightWindow", o);
  }
}
inline void loadLightWindow(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("lightWindow")) {
    const auto& o = j["lightWindow"]; LightWindowComp lw;
    lw.width = ser::clampNum(o, "width", lw.width, 0.01f, 100.f); lw.height = ser::clampNum(o, "height", lw.height, 0.01f, 100.f);
    lw.vol = ser::readVolumetric(o["vol"], lw.vol); if (o.has("tint")) ser::readVec(o["tint"], &lw.tint.x, 3);
    w.add<LightWindowComp>(e, lw);
  }
}

inline void savePlanarMirror(tool::World& w, tool::Entity e, tool::Json& j) {
  using tool::Json;
  if (auto* pm = w.get<PlanarMirrorComp>(e)) {   // espelho planar: configuracao vai para a cena
    Json o = Json::object();
    o.set("strength", static_cast<double>(pm->strength)); o.set("resScale", static_cast<double>(pm->resScale));
    o.set("cullRadius", static_cast<double>(pm->cullRadius)); o.set("maxDist", static_cast<double>(pm->maxDist));
    j.set("planarMirror", o);
  }
}
inline void loadPlanarMirror(tool::World& w, tool::Entity e, const tool::Json& j) {
  if (j.has("planarMirror")) {   // espelho planar: valores limitados a faixas seguras
    const auto& o = j["planarMirror"]; PlanarMirrorComp pm;
    pm.strength = std::clamp(static_cast<float>(o["strength"].asNumber(pm.strength)), 0.f, 1.f);
    pm.resScale = std::clamp(static_cast<float>(o["resScale"].asNumber(pm.resScale)), 0.25f, 1.f);
    pm.cullRadius = std::clamp(static_cast<float>(o["cullRadius"].asNumber(pm.cullRadius)), 0.5f, 1000.f);
    pm.maxDist = std::clamp(static_cast<float>(o["maxDist"].asNumber(pm.maxDist)), 1.f, 5000.f);
    w.add<PlanarMirrorComp>(e, pm);
  }
}

}  // namespace editor::scene_io
