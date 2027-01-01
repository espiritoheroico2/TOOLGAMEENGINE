// Helpers de cena, chunks, slots multimaterial, SSS, scripts, tags e cameras extraidos de editor_state.hpp (Processo 058).
#include "editor_state.hpp"
#include "scene_flow.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace editor {

bool Editor::hiddenByIsolation(tool::Entity e) {
  if (!scene.world().alive(isolatedRoot)) return false;
  return !node_model::InSubtree(isolatedRoot, e, [&](tool::Entity c) {
    std::optional<tool::Entity> r;
    const tool::Entity p = parentOf(c);
    if (scene.world().alive(p)) r = p;
    return r;
  });
}

void Editor::evictChunkCache() {
  const std::size_t n = chunkcache::evictionCount(chunkCache_.size(), std::max<std::size_t>(chunkCacheMax, 1));
  if (n == 0) return;
  std::vector<std::pair<std::uint64_t, std::uint64_t>> entries;
  entries.reserve(chunkCache_.size());
  for (const auto& [key, entry] : chunkCache_) entries.push_back({key, entry.lastUsed});
  for (std::uint64_t key : chunkcache::leastRecent(std::move(entries), n)) {
    if (emStore_) {
      auto it = chunkCache_.find(key);
      if (it != chunkCache_.end() && it->second.mesh)
        for (const auto& m : it->second.mesh->byType) emStore_->forgetMeshSource(m);
    }
    chunkCache_.erase(key);
  }
}

tool::Entity Editor::makeVoxel(const char* name, int cx, int cz, bool terrain) {
  tool::Entity e = make(name);
  VoxelChunk vc; if (terrain) fillTerrain(vc, cx, cz);
  const float span = vc.cell * kChunkSize;
  Transform* t = scene.world().get<Transform>(e);
  t->pos[0] = static_cast<float>(cx) * span;
  t->pos[2] = static_cast<float>(cz) * span;
  scene.world().add<VoxelChunk>(e, vc);
  return e;
}

int Editor::generateChunkMap(int side) {
  side = std::clamp(side, 1, 256);
  std::vector<tool::Entity> old;
  scene.world().eachAlive([&](tool::Entity e) { if (scene.world().has<VoxelChunk>(e)) old.push_back(e); });   // inclui os dormentes
  for (tool::Entity e : old) { scriptHost.remove(e.index, e.generation); scene.world().destroy(e); }
  selected = {};
  const int half = side / 2;
  for (int z = 0; z < side; ++z)
    for (int x = 0; x < side; ++x) makeVoxel("Chunk", x - half, z - half, true);
  return side * side;
}

const std::vector<mesh_slots::SlotPart>& Editor::slotPartsOf(tool::Entity e, const tool::Mesh& base, const MeshSlotsComp& ms) {
  SlotCacheEntry& en = slotCache_[e.index];
  if (en.src != &base || en.srcRevision != base.revision || en.slots != ms.materials.size() || en.faces != ms.faceSlot) {
    en.src = &base; en.srcRevision = base.revision; en.slots = ms.materials.size(); en.faces = ms.faceSlot;
    en.parts = mesh_slots::split(base, ms.faceSlot, ms.materials.size(), slotRevision_);
    slotRevision_ += static_cast<std::uint32_t>(ms.materials.size()) + 1u;
  }
  return en.parts;
}

std::uint64_t Editor::sssCurveHash() const {
  std::uint64_t h = sssCurve.enabled ? 0xA0761D6478BD642Full : 0x517CC1B727220A95ull;
  auto mixF = [&](float f) {
    std::uint32_t u = 0;
    std::memcpy(&u, &f, sizeof u);
    h = (h ^ u) * 0x9E3779B97F4A7C15ull;
  };
  mixF(sssCurve.shadow.x); mixF(sssCurve.shadow.y); mixF(sssCurve.shadow.z);
  mixF(sssCurve.neutral.x); mixF(sssCurve.neutral.y); mixF(sssCurve.neutral.z);
  mixF(sssCurve.highlight.x); mixF(sssCurve.highlight.y); mixF(sssCurve.highlight.z);
  mixF(sssCurve.wrap); mixF(sssCurve.strength);
  return h;
}

bool Editor::fillLocalSss(tool::Entity e, const MeshRenderer& mr, tool::Material::LocalSss& out) const {
  out = tool::Material::LocalSss{};
  if (!mr.sspEnabled) return false;
  const SssLocalComp* sl = std::as_const(scene.world()).get<SssLocalComp>(e);
  const int slMode = sl ? ((sl->curve.mode != 0) ? std::clamp(sl->curve.mode, 0, 2) : (sl->curve.enabled ? 2 : 0)) : 0;
  if (sl && slMode != 0) {
    out.enabled = true;
    out.mode = slMode;
    out.preset = std::clamp(sl->curve.preset, 0, 4);
    out.scatterColor = {sl->curve.scatterColor[0], sl->curve.scatterColor[1], sl->curve.scatterColor[2]};
    out.radius = sl->curve.radius;
    out.transmission = sl->curve.transmission;
    out.thickness = sl->curve.thickness;
    out.distortion = sl->curve.distortion;
    out.power = sl->curve.power;
    out.shadow = {sl->curve.shadow.x, sl->curve.shadow.y, sl->curve.shadow.z};
    out.neutral = {sl->curve.neutral.x, sl->curve.neutral.y, sl->curve.neutral.z};
    out.highlight = {sl->curve.highlight.x, sl->curve.highlight.y, sl->curve.highlight.z};
    out.wrap = sl->curve.wrap;
    out.strength = sl->curve.strength;
    return true;
  }
  if (!sssCurve.enabled || sssCurve.strength <= 0.001f) {
    out.enabled = true;
    out.mode = 2;
    out.shadow = {sssCurve.shadow.x, sssCurve.shadow.y, sssCurve.shadow.z};
    out.neutral = {sssCurve.neutral.x, sssCurve.neutral.y, sssCurve.neutral.z};
    out.highlight = {sssCurve.highlight.x, sssCurve.highlight.y, sssCurve.highlight.z};
    out.wrap = sssCurve.wrap;
    out.strength = (sssCurve.strength > 0.001f) ? sssCurve.strength : 1.f;
    return true;
  }
  return false;
}

void Editor::applyLocalSssToMaterial(tool::Entity e, const MeshRenderer& mr, tool::Material& m) const {
  if (fillLocalSss(e, mr, m.localSss)) {
    m.localSss.profileIdx = (e.index < sssSlotByEntity_.size()) ? sssSlotByEntity_[e.index] : 0u;
  } else {
    m.localSss = tool::Material::LocalSss{};
  }
}

std::uint32_t Editor::entityRenderLayer(tool::Entity e) const {
  const auto& cw = std::as_const(scene.world());
  if (!cw.alive(e)) return kDefaultRenderLayerId;
  const RenderLayerComp* rl = cw.get<RenderLayerComp>(e);
  const std::uint32_t id = rl ? rl->layerId : kDefaultRenderLayerId;
  return projSettings.renderLayers.findById(id) ? id : kDefaultRenderLayerId;
}

ScriptVars* Editor::refreshScriptVars(tool::Entity e) {
  tool::World& w = scene.world();
  const ScriptComp* sc = w.get<ScriptComp>(e);
  if (!sc || !sc->path[0]) return w.get<ScriptVars>(e);
  const std::string path = sc->path;
  const std::uint64_t key = (static_cast<std::uint64_t>(e.generation) << 32) | e.index;
  ScriptVarsStamp& st = scriptVarsStamp_[key];
  const double nowSec = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  if (st.path == path && st.valid && !scriptStatGate_.due(key, nowSec, 0.5)) return w.get<ScriptVars>(e);
  std::error_code ec;
  const fs::path p = project.resolve(sc->path);
  const auto mt = p.empty() ? fs::file_time_type{} : fs::last_write_time(p, ec);
  if (st.path == path && st.valid && st.time == mt && !ec) return w.get<ScriptVars>(e);
  std::string text;
  if (!readScript(project, path, text)) return w.get<ScriptVars>(e);
  st.path = path; st.time = mt; st.valid = !ec;
  const std::vector<VisibleDecl> decls = parseVisibleVars(text);
  ScriptVars* sv = w.get<ScriptVars>(e);
  if (decls.empty()) { if (sv) w.remove<ScriptVars>(e); return nullptr; }
  if (!sv) { w.add<ScriptVars>(e, ScriptVars{}); sv = w.get<ScriptVars>(e); }
  syncScriptVars(*sv, decls);
  return sv;
}

void Editor::createDefaultContent2D() {
  makeCamera(true);   // camera Principal (criada antes do perfil, que a deixa ortografica)
  applyScene2DProfile();
  for (const auto& sp : defaults2d::initialSprites()) {
    const tool::Entity e = makeSprite(sp.name.c_str(), sp.x, sp.y, 0.f);
    scene.world().get<Transform>(e)->scale[0] = sp.sx;
    scene.world().get<Transform>(e)->scale[1] = sp.sy;
    if (auto* sr = scene.world().get<SpriteRenderer>(e)) {
      for (int i = 0; i < 4; ++i) sr->color[i] = sp.color[i];
      syncSpriteMesh(scene.world(), e);
    }
    if (sp.name == "Floor") { RigidBody2DComp gb; gb.mass = 0.f; scene.world().add<RigidBody2DComp>(e, gb); }
    if (sp.name == "Player") { RigidBody2DComp pb; pb.mass = 1.f; scene.world().add<RigidBody2DComp>(e, pb); }
  }
  selected = {};
  ensureEntityManager();
}

void Editor::applyScene2DProfile() {
  view.sceneView2D = true;
  sceneInfo.render.lighting.shadows = false;
  sceneInfo.render.lighting.ssao = false;
  sceneInfo.render.occlusionCull = false;
  sceneInfo.render.occlusionMode = "off";
  sceneInfo.render.lighting.bloom = false;
  sceneInfo.render.aerialFog.enabled = false;
  sceneInfo.sky.enabled = false;
  scene.world().each<CameraComp>([](tool::Entity, CameraComp& c) { c.ortho2D = true; });
}

void Editor::setSceneType2D(bool on) {
  sceneInfo.twoD = on;
  if (on) applyScene2DProfile();
  else view.sceneView2D = false;
  statusLine = on ? "Scene type: 2D (saved with the scene)" : "Scene type: 3D (saved with the scene)";
}

void Editor::createDefaultContent() {
  if (sceneInfo.twoD) { createDefaultContent2D(); return; }
  sceneInfo.sky.enabled = true;
  tool::Entity g = makeMesh("Ground", 2, 0, 0, 0);
  scene.world().get<Transform>(g)->scale[0] = scene.world().get<Transform>(g)->scale[2] = 14.f;
  { PhysicsComp pc; pc.body = 0; scene.world().add<PhysicsComp>(g, pc); }
  auto* gm = scene.world().get<MeshRenderer>(g); gm->color[0] = gm->color[1] = gm->color[2] = 0.55f;
  makeGlobalLight();
  makeCamera(true);
  { tool::Entity cubeE = makeMesh("Cube", 0, 0, 0.5f, 0); scene.world().add<PhysicsComp>(cubeE, PhysicsComp{}); }
  {
    tool::Entity fx = make("Particles"); scene.world().get<Transform>(fx)->pos[0] = 3.f; scene.world().get<Transform>(fx)->pos[1] = 0.2f;
    ParticleFxComp& pf = scene.world().add<ParticleFxComp>(fx);
    if (auto fire = tool::particles::effectFromText(tool::particles::kPresetFire)) pf.fx = std::move(*fire);
    ser::copyStr(pf.file, sizeof pf.file, "Effects/fire.json");
  }
  {
    tool::Entity ui = make("UI"); CanvasComp u = FullCanvas();
    UiElem& t = u.items[u.count++]; ser::copyStr(t.text, sizeof t.text, "Score: {score}"); t.x = 0.03f; t.y = 0.03f; t.fontScale = 1.4f;
    UiElem& b = u.items[u.count++]; b.kind = 3; b.x = 0.03f; b.y = 0.1f; b.w = 0.25f; b.h = 0.03f; ser::copyStr(b.action, sizeof b.action, "score"); b.maxValue = 10.f; b.color[0] = 0.9f; b.color[1] = 0.2f; b.color[2] = 0.2f;
    UiElem& k = u.items[u.count++]; k.kind = 2; k.x = 0.03f; k.y = 0.16f; k.w = 0.16f; k.h = 0.06f; ser::copyStr(k.text, sizeof k.text, "Add score"); ser::copyStr(k.action, sizeof k.action, "add_score"); k.color[0] = 0.9f; k.color[1] = 0.8f; k.color[2] = 0.3f;
    stampNew(t, u); stampNew(b, u); stampNew(k, u);
    scene.world().add<CanvasComp>(ui, u);
  }
  ensureEntityManager();
  selected = {};
}

bool Editor::setScenePreset(const std::string& name, const std::string& rawPath) {
  if (scene_flow::home(*this)) stopPlay();   // outra cena rodando: volta para a editada antes de mexer nos arquivos
  const std::string path = config_preset::toStored(project.root.string(), rawPath);
  if (name == sceneInfo.name) { sceneInfo.presetPath = path; return saveScene(); }
  auto j = readSceneJson(project.scenePath(name), &statusLine);
  if (!j) return false;
  j->set("presetPath", path);
  const bool ok = writeSceneText(project.scenePath(name), j->dump());
  statusLine = ok ? "Scene config set: " + name : "Failed to save scene";
  return ok;
}

std::vector<tool::TagId> Editor::tagIdsFor(const std::string& builtin) {
  std::vector<tool::TagId> ids;
  for (auto& n : projSettings.namesFor(builtin)) {
    const tool::TagId id = scene.tags().find(n);
    if (id != tool::kInvalidIndex) ids.push_back(id);
  }
  return ids;
}

bool Editor::hasTagLinked(tool::Entity e, const std::string& builtin) {
  const tool::TagMask m = scene.world().tagMask(e);
  for (auto id : tagIdsFor(builtin)) if (m.test(id)) return true;
  return false;
}

bool Editor::renameTag(tool::TagId id, const std::string& to) {
  const std::string from(scene.tags().name(id));
  if (from.empty() || ed_isBuiltin(from)) return false;
  if (!scene.tags().rename(id, to)) return false;
  projSettings.renameAlias(from, to);
  const int n = renameTagInSceneFiles(project, sceneInfo.name, from, to);
  projSettings.save(project);
  statusLine = "Tag renamed: " + from + " -> " + to + (n ? " (" + std::to_string(n) + " other scene file(s) updated)" : "");
  return true;
}

std::vector<tool::Entity> Editor::principalCameras() {
  // Jogador 1 = tag Principal; os outros = tag SplitScreen. Cena antiga com varias Principais continua dividindo a tela.
  std::vector<tool::Entity> out, others;
  const auto ids = tagIdsFor("Principal"), splitIds = tagIdsFor("SplitScreen");
  scene.world().eachRead<CameraComp, Transform>([&](tool::Entity e, const CameraComp&, const Transform&) {
    const tool::TagMask m = scene.world().tagMask(e);
    for (auto id : ids) if (m.test(id)) { out.push_back(e); return; }
    for (auto id : splitIds) if (m.test(id)) { others.push_back(e); return; }
  });
  const auto byIndex = [](tool::Entity a, tool::Entity b) { return a.index < b.index; };
  std::sort(out.begin(), out.end(), byIndex);
  std::sort(others.begin(), others.end(), byIndex);
  out.insert(out.end(), others.begin(), others.end());
  return out;
}

void Editor::focusOn(tool::Entity e) {
  auto* t = scene.world().get<Transform>(e); if (!t) return;
  const tool::Mat4 wm = worldMat(e);
  float sz = 0.f;
  for (int c = 0; c < 3; ++c) sz = std::max(sz, std::sqrt(wm.m[c][0] * wm.m[c][0] + wm.m[c][1] * wm.m[c][1] + wm.m[c][2] * wm.m[c][2]));
  const bool big = scene.world().has<MeshRenderer>(e) && scene.world().get<MeshRenderer>(e)->shape == 2;
  const float radius = std::clamp(big ? 3.f : sz * 0.9f, 0.5f, 30.f);
  view.focusOn(worldPos(e), radius);
}

void Editor::setPrincipal(tool::Entity e, bool on) {
  if (on) { scene.world().addTag(e, scene.tag("Principal")); return; }
  for (auto id : tagIdsFor("Principal")) scene.world().removeTag(e, id);
}

void Editor::setSplitScreen(tool::Entity e, bool on) {
  if (on) { scene.world().addTag(e, scene.tag("SplitScreen")); return; }
  for (auto id : tagIdsFor("SplitScreen")) scene.world().removeTag(e, id);
}

void Editor::applyProjectModeDefaults() {
  if (projSettings.projectMode != ProjectMode::Mode2D && !sceneInfo.twoD) return;
  applyScene2DProfile();
}

void Editor::stopRigs() {
  for (auto& in : rigInsts_) if (scene.world().alive(in->e)) scene.world().get<MeshRenderer>(in->e);
  rigInsts_.clear();
}

const tool::Mesh* Editor::skinnedMeshOf(const MeshRenderer& mr) const {
  for (const auto& in : rigInsts_) if (in->mr == &mr) return &in->out;
  return nullptr;
}

bool Editor::isSkinned(tool::Entity e) const {
  for (const auto& in : rigInsts_) if (in->e == e) return true;
  return false;
}

} // namespace editor
