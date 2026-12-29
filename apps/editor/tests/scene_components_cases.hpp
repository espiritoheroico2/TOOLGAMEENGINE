// Casos da lista unica de componentes (scene_components.hpp). `clone` e parametro para provar os casos contra outra copia.
#pragma once

#include "scene_components.hpp"

#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <set>
#include <string>

namespace scene_components_cases {

using namespace editor;

// Valores que fazem o arquivo gravar a chave: varios componentes so gravam quando saem do padrao.
inline void fillSample(tool::World& w, tool::Entity e) {
  forEachSceneComponent([&](const auto& c) {
    using T = typename std::decay_t<decltype(c)>::Type;
    if (!w.has<T>(e)) w.add<T>(e, T{});
  });
  std::snprintf(w.get<Name>(e)->text, sizeof(Name::text), "%s", "Sample");
  w.get<RenderLayerComp>(e)->layerId = 3;
  w.get<SceneLayerComp>(e)->id = 2;
  w.get<PartOverrides>(e)->items.push_back({});
  w.get<ScriptVars>(e)->items.push_back({});
  w.get<CameraComp>(e)->soundEar = true;
  auto* s = w.get<SpriteRenderer>(e);
  s->setTexturePath("Assets/hero.png");
  s->sliceCols = 4; s->sliceIndex = 2; s->pivot[1] = 0.f; s->animTime = 0.7f;
  std::snprintf(s->animClip, sizeof s->animClip, "%s", "run");
}

inline std::set<std::string> savedKeys(tool::Scene& sc, tool::Entity e) {
  std::set<std::string> keys;
  const tool::Json j = saveEntity(sc, e);
  for (const auto& m : j.members()) keys.insert(m.first);
  return keys;
}

template <class Check> void everyComponentIsClassified(Check&& check) {
  tool::Scene sc;
  tool::World& w = sc.world();
  const tool::Entity e = w.create(), mesh = w.create();
  fillSample(w, e);
  w.add<MeshRenderer>(mesh, MeshRenderer{});   // num sprite a malha e derivada e nao vai para o arquivo
  std::set<std::string> saved = savedKeys(sc, e);
  saved.merge(savedKeys(sc, mesh));
  std::set<std::string> listed{"tags", "entityManagerCfg"};   // etiquetas sao do mundo; o ajuste e do Entity Manager
  forEachSceneComponent([&](const auto& c) {
    listed.insert(c.key);
    const std::string key = c.key;
    // O pai e gravado por saveAllEntities; a lista de camadas so existe com camadas criadas.
    if (key != "parent" && key != "sceneLayers") check(saved.count(key) != 0, ("the sample writes the key: " + key).c_str());
  });
  for (const std::string& k : saved) check(listed.count(k) != 0, ("every_component_is_classified: " + k).c_str());
}

template <class Clone, class Check> void duplicateKeepsEverySavedComponent(Clone&& clone, Check&& check) {
  tool::Scene sc;
  tool::World& w = sc.world();
  const tool::Entity e = w.create();
  fillSample(w, e);
  const tool::TagId coin = sc.tag("coin"), main = sc.tag("Principal");
  w.addTag(e, coin); w.addTag(e, main);
  tool::TagMask skip;
  skip.set(main);
  const tool::Entity c = clone(w, e, skip);
  forEachSceneComponent([&](const auto& k) {
    using T = typename std::decay_t<decltype(k)>::Type;
    check(w.has<T>(c) == k.copied, (std::string("duplicate_keeps_every_saved_component: ") + k.key).c_str());
  });
  check(w.tagMask(c).test(coin), "a copy keeps the tags");
  check(!w.tagMask(c).test(main), "duplicate_camera_is_not_principal: the tag stays with the original");
  check(!w.get<CameraComp>(c)->soundEar && w.get<CameraComp>(e)->soundEar, "duplicate_camera_is_not_principal: one sound ear");
  const auto* s = w.get<SpriteRenderer>(c);
  check(s && s->sliceCols == 4 && s->sliceIndex == 2 && s->pivot[1] == 0.f && std::string(s->animClip) == "run" && s->animTime == 0.f,
        "duplicate_sprite_stays_sprite: sheet, slice, pivot and clip");
  // O que o arquivo grava dos dois e igual, fora o que a copia muda de proposito.
  for (const tool::Entity x : {e, c}) {
    w.get<CameraComp>(x)->soundEar = false;
    w.remove<EntityManagerTag>(x); w.remove<NarrativeManagerComp>(x); w.remove<SceneLayers>(x); w.removeTag(x, main);
  }
  check(saveEntity(sc, e).dump() == saveEntity(sc, c).dump(), "the copy saves the same text as the original");
}

// Todo campo que so vai para o arquivo fora do padrao, para a referencia cobrir cada chave opcional.
inline void fillOptional(tool::World& w, tool::Entity e, tool::Entity m) {
  const auto set = [](float* d, std::initializer_list<float> v) { for (float f : v) *d++ = f; };
  const auto str = [](auto& d, const char* v) { std::snprintf(d, sizeof d, "%s", v); };

  auto& s = *w.get<SpriteRenderer>(e);
  set(s.color, {0.1f, 0.2f, 0.3f, 0.4f}); s.flipX = s.flipY = true; s.order = 5; s.sliceRows = 3; s.useUvRect = true; set(s.uvRect, {0.1f, 0.2f, 0.5f, 0.6f});
  s.animPlayOnStart = false; s.animSpeed = 2.f; s.setSpriteFile("Assets/hero.sprite"); s.framePivot = s.frameCollider = true;

  auto& mr = w.add<MeshRenderer>(m, MeshRenderer{});
  mr.shape = 3; set(mr.color, {0.1f, 0.2f, 0.3f}); mr.roughness = 0.25f; mr.metallic = 0.75f; mr.setModelPath("Assets/a.glb"); mr.setTexturePath("Assets/a.png");
  mr.castShadow = mr.receiveShadow = false; mr.node = 2; set(mr.emissive, {0.4f, 0.5f, 0.6f, 0.7f}); mr.emissiveIntensity = 3.f; mr.emissionOn = true; mr.opacity = 0.5f;
  mr.fogOn = true; set(mr.fogColor, {0.1f, 0.3f, 0.5f, 0.9f}); mr.fogStart = 2.f; mr.fogEnd = 9.f; mr.fogAmount = 0.5f; mr.setMaterialName("gold");
  mr.setNormalMapPath("Assets/n.png"); mr.normalStrength = 1.5f; set(mr.uvTiling, {2.f, 3.f}); set(mr.uvOffset, {0.25f, 0.5f}); mr.alphaCutoff = 0.25f;
  mr.doubleSided = true; mr.shaderMode = 2; mr.blendMode = 1; mr.clearcoat = 0.5f; mr.transmission = 0.25f; mr.sspEnabled = true;

  auto& part = w.get<PartOverrides>(e)->items[0];
  part.part = 2; set(part.color, {0.2f, 0.4f, 0.6f}); part.roughness = 0.1f; part.metallic = 0.9f; str(part.texture, "Assets/p.png");
  auto& ms = *w.get<MeshSlotsComp>(e); ms.materials = {"", "gold"}; ms.faceSlot = {0, 1, 1};
  auto& fix = *w.get<MeshImportFix>(e); set(fix.pivot, {1.f, 2.f, 3.f}); set(fix.rot, {10.f, 20.f, 30.f}); set(fix.flip, {-1.f, 1.f, -1.f});

  auto& lc = *w.get<LightComp>(e); tool::Light& l = lc.light;
  l.type = tool::LightType::Spot; l.color = {0.1f, 0.2f, 0.3f}; l.intensity = 4.f; l.range = 12.f; l.direction = {1.f, 0.f, 0.f}; l.castShadow = true;
  l.innerAngle = 0.2f; l.outerAngle = 0.9f; l.volMode = static_cast<tool::VolumetricMode>(2); l.vol = {0.7f, 0.2f, 0.4f, 9.f}; l.volTint = {0.5f, 0.6f, 0.7f};
  lc.syncRot = true; str(lc.target, "Alvo"); lc.colorAlpha = 0.5f;
  auto& g = *w.get<GlobalLight>(e);
  set(g.color, {0.9f, 0.8f, 0.7f, 0.6f}); g.intensity = 3.f; g.azimuth = 90.f; g.elevation = 20.f; set(g.ambient, {0.1f, 0.2f, 0.3f}); g.dynamic = true;
  g.dayHours = 12.f; g.secondsPerHour = 30.f; g.skyKeys = {SkyKey{6.f, {0.5f, 0.4f, 0.3f, 0.2f}}}; g.castShadow = false;
  g.volMode = static_cast<tool::VolumetricMode>(2); g.vol = {0.6f, 0.2f, 0.2f, 8.f}; g.volTint = {0.4f, 0.5f, 0.6f};
  auto& c = *w.get<CameraComp>(e);
  c.fovDeg = 70.f; c.nearZ = 0.5f; c.farZ = 900.f; c.ortho2D = true; c.orthoSize = 7.f; c.earVolume = 0.5f; c.layerMask = 0x0000000500000003ull;
  auto& sl = w.get<SssLocalComp>(e)->curve;
  sl.enabled = true; sl.mode = 1; sl.preset = 3; set(sl.scatterColor, {0.2f, 0.3f, 0.4f}); sl.radius = 0.02f; sl.transmission = 0.5f; sl.thickness = 0.75f;
  sl.distortion = 0.5f; sl.power = 6.f; sl.shadow = {0.1f, 0.2f, 0.3f}; sl.neutral = {0.4f, 0.5f, 0.6f}; sl.highlight = {0.7f, 0.8f, 0.9f}; sl.wrap = 0.5f; sl.strength = 0.75f;

  auto& p = *w.get<PhysicsComp>(e);
  p.body = 2; p.collider = 1; p.mass = 3.f; p.friction = 0.75f; p.bounciness = 0.25f; p.linearDamping = 0.5f; p.angularDamping = 0.25f; p.gravityScale = 2.f;
  p.useGravity = false; p.lockedAxes = 5; p.ccd = p.trigger = p.overrideGravity = p.showCollider = p.simplifiedHull = true; set(p.gravity, {1.f, -2.f, 3.f});
  auto& sb = *w.get<SolidBodyComp>(e); sb.collider = 2; sb.friction = 0.25f; sb.bounciness = 0.5f; sb.trigger = sb.showCollider = sb.simplifiedHull = true;
  auto& rb = *w.get<RigidBody2DComp>(e);
  rb.shape = 1; set(rb.halfExtents, {1.f, 2.f}); rb.radius = 0.75f; rb.mass = 4.f; rb.gravityScale = 0.5f; rb.linearDamping = 0.25f; rb.lockedAxes = 1; rb.sensor = true;

  auto& tl = *w.get<ToolsComp>(e); tl.count = 2;
  ToolItem& t = tl.items[1]; t.kind = 2; t.enabled = false; str(t.action, "pular"); str(t.target, "Alvo"); t.a = 1.f; t.b = 2.f; t.c = 3.f; t.d = 4.f; t.player = 3; t.mode = 2;
  auto& lp = *w.get<LightProbeComp>(e);
  lp.radius = 9.f; lp.intensity = 2.f; lp.resolution = 128; lp.autoBake = false; lp.realtime = true; lp.transition = 4.f; lp.occlusion = false;
  lp.occlusionFade = 1.5f; lp.bloom = true; lp.insideExposure = -1.f; lp.shape = 1; set(lp.boxHalf, {2.f, 3.f, 4.f});
  auto& lw = *w.get<LightWindowComp>(e); lw.width = 2.f; lw.height = 3.f; lw.vol = {0.4f, 0.2f, 0.1f, 5.f}; lw.tint = {0.2f, 0.4f, 0.6f};
  auto& pm = *w.get<PlanarMirrorComp>(e); pm.strength = 0.5f; pm.resScale = 0.75f; pm.cullRadius = 10.f; pm.maxDist = 50.f;
  auto& sc = *w.get<ScriptComp>(e); str(sc.path, "Scripts/a.tool.js"); sc.enabled = false;
  auto& a = *w.get<AudioSource>(e); str(a.clip, "Assets/a.wav"); a.volume = 2.f; a.loop = a.playOnStart = a.spatial = false; a.minDistance = 2.f; a.maxDistance = 20.f;
  auto& an = *w.get<AnimatorComp>(e); str(an.graph, "Assets/a.toolanim"); an.speed = 2.f; an.enabled = false; an.params = {AnimParam{"run", 1.5f}};
  auto& rg = *w.get<RigComp>(e); str(rg.rig, "Assets/a.toolrig"); rg.enabled = false;
  auto& em = *w.get<EntityManagerTag>(e);
  em.gpuDriven = false; em.minPixels = 2.f; em.lodPixels1 = 30.f; em.lodPixels2 = 10.f; em.streamingEnabled = true; em.regionSize = 32.f; em.loadRadius = 100.f; em.unloadRadius = 200.f;
  auto& v = w.get<ScriptVars>(e)->items[0];
  str(v.name, "speed"); v.type = 3; v.num = 2.5f; v.flag = true; set(v.rgb, {0.1f, 0.2f, 0.3f}); str(v.text, "oi"); str(v.def, "3");
  auto& vc = *w.get<VoxelChunk>(e); vc.cell = 2.f; vc.blocks[0] = 1; vc.blocks[1] = 1; vc.blocks[100] = 3; set(vc.palette[1], {0.1f, 0.2f, 0.3f, 0.4f});
  auto& fx = *w.get<ParticleFxComp>(e);
  str(fx.file, "Effects/a.json"); fx.playing = false; fx.mode2D = true; fx.auto2D = false; fx.useEcs = true; fx.maxParticles = 123; fx.useShaderGraph = true; fx.fluid = true;
  fx.emitLight = true; set(fx.lightColor, {0.2f, 0.4f, 0.6f}); fx.lightIntensity = 5.f; fx.lightRange = 6.f; fx.lightNoise = 0.5f; fx.lightNoiseSpeed = 3.f; fx.lightJitter = 0.25f; fx.lightCastShadow = true;
  w.get<SceneLayers>(e)->items = {{2, "fundo"}};
  w.get<SceneLayers>(e)->nextId = 3;
}

// Cena antiga, escrita a mao: caminhos que so a leitura tem (particulas v1, SSS sem "mode", paleta RGB, camera sem mascara).
inline const char* kLegacyScene =
    R"([{"name":"old","particles":{"emitting":false,"loop":false,"max":50,"rate":10,"lifetime":2,"speed":4,"spread":30,"size":0.5,"sizeEnd":0.25,)"
    R"("gravityScale":0.5,"bounce":0.5,"floorY":-2,"color":[1,0,0],"colorEnd":[0,0,1],"alpha":0.5,"worldSpace":false,"color2":[0,1,0],"form":1,"area":1,)"
    R"("areaSize":[1,2,3],"fadeOpacity":false,"fadeDelay":1,"route":true,"routePts":[[0,0,0],[1,1,1]],"tornado":true,"tornadoSpeed":2,"tornadoRadius":1,"tornadoHeight":3},)"
    R"("sssLocal":{"enabled":true},"camera":{},"mesh":{"emissiveIntensity":2,"uvTiling":[0,-1],"shape":99},"voxels":{"palette":[0,0,0,1,0,0,0,1,0,0,0,1,1,1,0,1,0,1,1,1,0,0.5,0.5,0.5],"rle":[1,4096]}}])";

// Duas linhas: a cena com tudo e a cena antiga convertida.
inline std::string sceneText() {
  tool::Scene sc, old;
  tool::World& w = sc.world();
  const tool::Entity parent = w.create(), e = w.create(), mesh = w.create();
  w.add<Name>(parent, Name{"Pai"});
  w.add<Name>(mesh, Name{"Malha"});
  fillSample(w, e);
  fillOptional(w, e, mesh);
  w.add<Parent>(e, Parent{parent});
  w.addTag(e, sc.tag("coin")); w.addTag(e, sc.tag("Principal"));
  (void)loadAllEntities(old, tool::Json::parse(kLegacyScene).value());
  return saveAllEntities(sc).dump() + "\n" + saveAllEntities(old).dump() + "\n";
}

// `__FILE__` acha a referencia rodando da raiz ou pelo ctest.
inline std::string referencePath() {
  const std::string here = __FILE__;
  return here.substr(0, here.find_last_of("/\\") + 1) + "data/scene_file_reference.txt";
}

template <class Check> void sceneFileIsIdentical(Check&& check) {
  std::ifstream in(referencePath(), std::ios::binary);
  std::string ref{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  std::erase(ref, '\r');   // o git pode trocar o fim de linha; o dump nao tem '\r'
  check(!ref.empty(), "scene_file_is_identical: the reference file opens");
  const std::string now = sceneText();
  check(now == ref, "scene_file_is_identical: saving gives the same bytes");
  std::string again;
  for (std::size_t a = 0, b; (b = ref.find('\n', a)) != std::string::npos; a = b + 1) {
    tool::Scene sc;
    const auto j = tool::Json::parse(ref.substr(a, b - a));
    if (j) (void)loadAllEntities(sc, *j);
    again += saveAllEntities(sc).dump() + "\n";
  }
  check(again == ref, "scene_file_is_identical: open and save gives the same bytes");
}

}  // namespace scene_components_cases
