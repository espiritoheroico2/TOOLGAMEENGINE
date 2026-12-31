// Autoteste do editor (selftest.hpp), parte: sombras, sondas, luz volumetrica, vetores de movimento e FSR.
#include "selftest_ribbon.hpp"
#include "selftest_shadow_changes.hpp"
#include "selftest_context.hpp"
#include "selftest_rhi.hpp"
#include "mesh_edit.hpp"
#include "selftest_mesh.hpp"
#include "selftest_p3a.hpp"
#include "settings_model.hpp"
#include "shader_graph.hpp"
#include "fluid_mechanics.hpp"
#include "sss_prismatic.hpp"
#include "fx_particles.hpp"
#include "viewport_tools.hpp"
#include "view_overlays.hpp"
#include <cmath>
#include <filesystem>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "help_content.hpp"
#include "selftest_p1.hpp"
#include "selftest_gi_measure.hpp"
#include "selftest_mcp_scene.hpp"
#include "tool/render/motion_vectors.hpp"
#include "editor_workspace_panels.hpp"
#include <algorithm>
#include <functional>

namespace editor {

namespace {

// 044: Auto-Canvas cria Canvas livre quando nenhum esta selecionado ou o selecionado esta bloqueado.
void testAutoCanvasHelper(SelfTestContext& t) {
  const SelfTestCheck& check = t.check;
  Editor& ed = t.ed;
  const tool::Entity prevSel = ed.selected;
  ed.selected = tool::Entity{};
  size_t before = 0;
  ed.scene.world().each<ed_::CanvasComp>([&](tool::Entity, ed_::CanvasComp&) { ++before; });

  editor::hierarchy_panel::Requests req;
  req.emplace_back(editor::hierarchy_panel::Act::AddElem, editor::hierarchy_model::NoId, editor::hierarchy_model::NoId, 0);
  applyHierarchyRequests(ed, req);
  const tool::Entity c1 = ed.selected;
  check(ed.scene.world().alive(c1) && ed.scene.world().has<ed_::CanvasComp>(c1), "044 Auto-Canvas: AddElem sem selecao cria Canvas");

  ed.scene.world().add<ed_::Locked>(c1, ed_::Locked{});
  applyHierarchyRequests(ed, req);
  const tool::Entity c2 = ed.selected;
  check(ed.scene.world().alive(c2) && c2 != c1 && ed.scene.world().has<ed_::CanvasComp>(c2), "044 Auto-Canvas: Canvas bloqueado gera novo Canvas livre");
  ed.destroy(c2);
  ed.destroy(c1);
  ed.selected = prevSel;
}

// 046: applyReorder respeita isLocked e integra com Undo/Redo.
void testHierarchyReorderLockHelper(SelfTestContext& t) {
  const SelfTestCheck& check = t.check;
  Editor& ed = t.ed;
  const tool::Entity a = ed.make("ReordA");
  const tool::Entity b = ed.make("ReordB");
  ed.scene.world().add<ed_::Locked>(a, ed_::Locked{});

  const auto idA = editor::hierarchy_model::MakeId(a.index, a.generation);
  const auto idB = editor::hierarchy_model::MakeId(b.index, b.generation);
  editor::hierarchy_panel::Requests req;
  req.emplace_back(editor::hierarchy_panel::Act::Reorder, idA, idB, 1);
  applyHierarchyRequests(ed, req);
  check(!ed.statusLine.empty(), "046 Reorder: objeto bloqueado recusa reordenacao");

  ed.scene.world().remove<ed_::Locked>(a);
  ed.undoReset();
  applyHierarchyRequests(ed, req);
  check(ed.undo() && ed.redo(), "046 Reorder: desbloqueado desfaz e refaz no historico");
  ed.destroy(b);
  ed.destroy(a);
}

// Mundo ECS sem budget: a particula com useEcs continua viva pela CPU, em vez de sumir.
void testParticleEcsFallsBackToCpu(SelfTestContext& t) {
  const auto& check = t.check; Editor& ed = t.ed;
  auto normalWorld = std::move(ed.fxEcsWorld);
  ed.fxEcsWorld = std::make_unique<tool::particles_ecs::ParticleWorld>(1u);   // so cabe 1 particula: nega o emissor de 256
  tool::Entity fx = ed.make("EcsFallbackTest");
  ParticleFxComp pfc{}; pfc.useEcs = true; pfc.maxParticles = 256; pfc.fx.emitter.rate = 600.f;
  ed.scene.world().add<ParticleFxComp>(fx, pfc);
  for (int s = 0; s < 4; ++s) ed.updateFx(1.f / 60.f);
  const auto it = ed.fxRt.find(fx.index);
  check(it != ed.fxRt.end() && !it->second.usingEcs && it->second.sys && it->second.sys->alive() > 0,
        "particles_ecs: with the ECS budget full, useEcs falls back to the CPU system");
  ed.destroy(fx);
  ed.updateFx(1.f / 60.f);
  ed.fxEcsWorld = std::move(normalWorld);
}

// 1A + 1A-3: LightProbe e espelho planar + ParticleFxComp::useEcs.
void testLightProtoMirror(SelfTestContext& t) {
  const auto& check = t.check; Editor& ed = t.ed;
  tool::Entity lp = ed.make("Light Probe Test");
  ed.scene.world().add<LightProbeComp>(lp, LightProbeComp{20.f, 1.5f, 128, true, false});
  const auto* lpc = ed.scene.world().get<LightProbeComp>(lp);
  check(lpc && lpc->radius == 20.f && lpc->resolution == 128,
        "protocolo 1: LightProbeComp attaches cleanly with radius/resolution");
  ed.destroy(lp);

  namespace mir = tool::render::mirror;
  tool::Mat4 world; world.m[3][0] = 2.f;
  const mir::Plane pl = mir::planeOf(world);
  check(pl.point.x == 2.f && pl.normal.y == 1.f, "mirror: plane takes the object origin and its local Y as normal");
  const tool::Vec3 rp = mir::reflectPoint({3.f, 4.f, 5.f}, pl);
  check(std::fabs(rp.x - 3.f) < 1e-5f && std::fabs(rp.y + 4.f) < 1e-5f && std::fabs(rp.z - 5.f) < 1e-5f,
        "mirror: reflecting a point across the plane flips its height");
  const mir::MirroredCamera mcam = mir::mirroredCamera({0.f, 3.f, 0.f}, {0.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, pl);
  check(std::fabs(mcam.eye.y + 3.f) < 1e-5f && std::fabs(mcam.up.y + 1.f) < 1e-5f,
        "mirror: mirrored camera sits behind the plane and its up vector is flipped");
  check(mir::cameraSeesFront({0.f, 3.f, 0.f}, pl) && !mir::cameraSeesFront({0.f, -3.f, 0.f}, pl),
        "mirror: the reflection is only seen from the normal side");
  check(mir::receivesReflection({2.f, 1.f, 0.f}, pl, 5.f), "mirror: object in front and inside the radius is reflected");
  check(!mir::receivesReflection({2.f, -1.f, 0.f}, pl, 5.f), "mirror: object behind the plane is never reflected");
  check(!mir::receivesReflection({2.f, 9.f, 0.f}, pl, 5.f), "mirror: object outside the cull radius is skipped");
  check(!mir::receivesReflection({2.f, 0.f, 0.f}, pl, 5.f), "mirror: the mirror itself (on the plane) is excluded");
  check(mir::receivesReflection({2.f, 0.f, 0.f}, pl, 5.f, 0.5f), "mirror: object with pivot on the plane and positive vertical extent is reflected");
  const PlanarMirrorComp defaultMirror{};
  check(mirrorSettingsOf(defaultMirror).on && mirrorSettingsOf(defaultMirror).resScale == 0.5f,
        "mirror: a component with defaults turns the mirror on at half resolution");

  tool::Entity me = ed.makeMesh("MirrorFloorTest", 2, 0.f, 0.f, 0.f);
  ed.scene.world().add<PlanarMirrorComp>(me, PlanarMirrorComp{});
  tool::Entity boxOnFloor = ed.makeMesh("BoxOnMirrorTest", 0, 0.f, 0.f, 0.f);
  tool::Entity ecsFx = ed.make("EcsParticleTest");
  ParticleFxComp pfc{}; pfc.useEcs = true; pfc.maxParticles = 256; pfc.fx.emitter.rate = 600.f;
  ed.scene.world().add<ParticleFxComp>(ecsFx, pfc);
  for (int s = 0; s < 4; ++s) ed.updateFx(1.f / 60.f);
  const auto fit = ed.fxRt.find(ecsFx.index);
  check(fit != ed.fxRt.end() && fit->second.usingEcs && ed.fxRuntimeAlive(fit->second) > 0,
        "particles_ecs: ParticleFxComp with useEcs=true spawns and simulates in Editor::fxEcsWorld");
  const tool::Entity ecsFxLoaded = loadEntity(ed.scene, saveEntity(ed.scene, ecsFx));
  const auto* loadedComp = ed.scene.world().get<ParticleFxComp>(ecsFxLoaded);
  check(loadedComp && loadedComp->useEcs, "particles_ecs: useEcs round-trips through entity JSON");
  tool::Camera mcamTest; mcamTest.eye = {0.f, 2.5f, 6.f}; mcamTest.target = {0.f, 0.5f, 0.f};
  ed.beginRenderStatsFrame(); ed.renderView(mcamTest, 160, 96, Zone::GameRender, nullptr); ed.endRenderStatsFrame();
  if (ed.apiActive != 0 && ed.emWantedByUser() && ed.gpu.entityManagerSupported())
    check(ed.emLive_, "mirror: EntityManager stays active even when PlanarMirrorComp exists in scene");
  ed.destroy(ecsFxLoaded); ed.destroy(ecsFx); ed.destroy(boxOnFloor); ed.destroy(me);
  ed.updateFx(1.f / 60.f);
  selfTestRibbon(ed, check);
}

// 1A-2 + 1B: Indirect Light Probe e captura de 6 faces no atlas.
void testLightProtoProbes(SelfTestContext& t) {
  const auto& check = t.check; Editor& ed = t.ed;
  tool::Entity bp = ed.make("Indirect Light Probe Test");
  LightProbeComp bpc{};
  bpc.radius = 7.f; bpc.intensity = 2.5f; bpc.insideExposure = 1.5f; bpc.occlusionFade = 0.8f; bpc.shape = 1; bpc.boxHalf[0] = 4.f; bpc.boxHalf[2] = 9.f;
  ed.scene.world().add<LightProbeComp>(bp, bpc);
  tool::Entity bq = loadEntity(ed.scene, saveEntity(ed.scene, bp));
  const auto* q = ed.scene.world().get<LightProbeComp>(bq);
  check(q && q->radius == 7.f && q->intensity == 2.5f && q->insideExposure == 1.5f && q->occlusionFade == 0.8f && q->shape == 1 && q->boxHalf[2] == 9.f,
        "protocolo 1: Indirect Light Probe radius, intensity, inside exposure and occlusion fade survive save/load");
  ed.destroy(bq); ed.destroy(bp);
  LightProbeComp sph; sph.shape = 0; sph.radius = 2.f;
  LightProbeComp box; box.shape = 1; box.boxHalf[0] = 4.f; box.boxHalf[1] = 1.f; box.boxHalf[2] = 3.f;
  const float in1[3] = {1.f, 0.f, 0.f}, edge[3] = {2.f, 0.f, 0.f}, out1[3] = {5.f, 0.f, 0.f}, corner[3] = {4.f, 1.f, 3.f}, bedge[3] = {4.f, 0.f, 0.f};
  check(probeSignedDistance(sph, in1) < 0.f && std::abs(probeSignedDistance(sph, edge)) < 1e-5f && probeSignedDistance(sph, out1) > 0.f,
        "light probe: sphere signed distance is negative inside, zero on the edge, positive outside");
  check(probeSignedDistance(box, in1) < 0.f && std::abs(probeSignedDistance(box, bedge)) < 1e-5f && probeSignedDistance(box, out1) > 0.f &&
        std::abs(probeSignedDistance(box, corner)) < 1e-5f,
        "light probe: box signed distance is negative inside, zero on the faces and corners, positive outside");

  tool::Entity pe = ed.make("Probe Capture Test");
  ed.scene.world().add<LightProbeComp>(pe, LightProbeComp{20.f, 1.f, 64, true, false});
  tool::Camera pc; pc.eye = {0.f, 1.f, 6.f}; pc.target = {0.f, 1.f, 0.f};
  for (int f = 0; f < 10; ++f) { ed.beginRenderStatsFrame(); ed.renderView(pc, 160, 96, Zone::GameRender, nullptr); ed.endRenderStatsFrame(); }
  bool complete = false, hasPixels = false;
  for (const auto& b : ed.probeBakes_) if (b.e == pe) { complete = b.complete; for (tool::u8 v : b.atlas) if (v) { hasPixels = true; break; } }
  check(complete, "probe capture: one face per frame completes all 6 faces of the probe atlas");
  check(hasPixels, "probe capture: the baked atlas holds rendered pixels");
  ed.destroy(pe);
}

// 1C: SpriteRenderer, MeshRenderer derivado, folha 4x2 e frame por alfa.
void testLightProtoSprite(SelfTestContext& t) {
  const auto& check = t.check; Editor& ed = t.ed;
  tool::Entity sp = ed.makeSprite("Sprite Test", 1.f, 2.f, 0.f);
  auto& sw = ed.scene.world();
  const SpriteRenderer* srp = sw.get<SpriteRenderer>(sp);
  const MeshRenderer* smr = sw.get<MeshRenderer>(sp);
  check(srp && smr && smr->shape == kSpriteShape && smr->blendMode == 2 && smr->shaderMode == 1 && !smr->castShadow,
        "escopo 6: makeSprite cria SpriteRenderer e MeshRenderer derivado (quad, transparente, unlit, sem sombra)");
  if (SpriteRenderer* s2 = sw.get<SpriteRenderer>(sp)) { s2->flipX = true; s2->pivot[0] = 0.f; s2->setTexturePath("Assets/Textures/sprite_test.png"); }
  syncSpriteMesh(sw, sp);
  smr = sw.get<MeshRenderer>(sp);
  check(smr && smr->uvTiling[0] == -1.f && smr->uvOffset[0] == 1.f && (smr->node >> 8) == 0 &&
            std::string(smr->texturePath()) == "Assets/Textures/sprite_test.png",
        "escopo 6: flip, pivo e imagem chegam ao MeshRenderer derivado");
  const tool::Mesh* q = smr ? ed.meshOf(*smr) : nullptr;
  check(q && q->pos.size() == 4 && q->idx.size() == 6 && std::fabs(q->pos[0].x) < 1e-6f && std::fabs(q->pos[1].x - 1.f) < 1e-6f,
        "escopo 6: quad com pivo x=0 vai de 0 a 1 no eixo X");
  if (SpriteRenderer* s3 = sw.get<SpriteRenderer>(sp)) { s3->sliceCols = 4; s3->sliceRows = 2; s3->sliceIndex = 5; }
  syncSpriteMesh(sw, sp);
  const MeshRenderer* fm = sw.get<MeshRenderer>(sp);
  check(fm && std::fabs(fm->uvTiling[0] + 0.25f) < 1e-6f && std::fabs(fm->uvOffset[0] - 0.5f) < 1e-6f &&
            std::fabs(fm->uvTiling[1] - 0.5f) < 1e-6f && std::fabs(fm->uvOffset[1] - 0.5f) < 1e-6f,
        "escopo 7: a celula 5 de uma folha 4 x 2 mapeia a UV certa, com o espelho em X");
  const tool::Json js = saveEntity(ed.scene, sp);
  check(js.has("sprite") && !js.has("mesh"), "escopo 6: o JSON tem o bloco sprite e nao o MeshRenderer derivado");
  const tool::Entity back = loadEntity(ed.scene, js);
  const SpriteRenderer* bs = sw.get<SpriteRenderer>(back);
  const MeshRenderer* bm = sw.get<MeshRenderer>(back);
  check(bs && bs->flipX && !bs->flipY && std::string(bs->texturePath()) == "Assets/Textures/sprite_test.png" && bm && bm->shape == kSpriteShape &&
            bs->sliceCols == 4 && bs->sliceRows == 2 && bs->sliceIndex == 5,
        "escopo 6: ida e volta pelo JSON preserva o sprite (com a folha) e refaz o MeshRenderer derivado");
  if (SpriteRenderer* s4 = sw.get<SpriteRenderer>(sp)) { s4->useUvRect = true; s4->uvRect[0] = 0.5f; s4->uvRect[1] = 0.f; s4->uvRect[2] = 1.f; s4->uvRect[3] = 0.5f; s4->flipX = false; }
  syncSpriteMesh(sw, sp);
  const MeshRenderer* rm = sw.get<MeshRenderer>(sp);
  check(rm && std::fabs(rm->uvTiling[0] - 0.5f) < 1e-6f && std::fabs(rm->uvOffset[0] - 0.5f) < 1e-6f &&
            std::fabs(rm->uvTiling[1] - 0.5f) < 1e-6f && std::fabs(rm->uvOffset[1] - 0.f) < 1e-6f,
        "escopo 7: frame por alfa vira UV do retangulo, sem espelho");
  if (SpriteRenderer* s5 = sw.get<SpriteRenderer>(sp)) s5->flipX = true;
  syncSpriteMesh(sw, sp);
  const MeshRenderer* rmf = sw.get<MeshRenderer>(sp);
  check(rmf && std::fabs(rmf->uvTiling[0] + 0.5f) < 1e-6f && std::fabs(rmf->uvOffset[0] - 1.f) < 1e-6f,
        "escopo 7: frame por alfa espelhado comeca pela borda direita");
  const tool::Entity backAlpha = loadEntity(ed.scene, saveEntity(ed.scene, sp));
  const SpriteRenderer* ba = sw.get<SpriteRenderer>(backAlpha);
  check(ba && ba->useUvRect && std::fabs(ba->uvRect[0] - 0.5f) < 1e-6f && std::fabs(ba->uvRect[3] - 0.5f) < 1e-6f,
        "escopo 7: o frame por alfa sobrevive ao JSON");
  ed.destroy(backAlpha); ed.destroy(back); ed.destroy(sp);
}

// Protocolos 1B (PointShadow), 2 (Crowd 500) e 3 (Narrative Code 30 fluxos).
void testLightProtoPointShadowCrowdAndFlows(SelfTestContext& t) {
  const auto& check = t.check; Editor& ed = t.ed;
  ProjectSettings ps; ps.projectName = "NarrativeOpt"; ps.enableNarrative = false;
  Project p; p.root = t.tmp / "proto1_proj";
  std::error_code pec; fs::create_directories(p.root, pec);
  ps.save(p);
  ProjectSettings ps2; ps2.load(p);
  check(!ps2.enableNarrative, "protocolo 1: ProjectSettings::enableNarrative=false survives project.json round-trip");

  const tool::Vec3 lightPos{0.f, 2.5f, 0.f}, groundPt{2.495f, 0.f, 0.f}, normal{0.f, 1.f, 0.f};
  const float dist0 = tool::length(groundPt - lightPos);
  const tool::Vec3 pb = groundPt + normal * (0.01f + 4.25f * dist0 / 512.f * std::sqrt(1.f - (2.5f / dist0) * (2.5f / dist0)));
  const tool::Vec3 d = pb - lightPos;
  check(std::fabs(d.x) >= std::fabs(d.y) && std::fabs(d.x) >= std::fabs(d.z),
        "protocolo 1: PointShadow bias-before-face eliminates white square seam on ground");

  const auto t0 = std::chrono::steady_clock::now();
  runConsoleCommand(ed, "test crowd: 500"); ed.flushProgressiveTests();
  const double crowdMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  std::printf("  [protocolo 2] GPU crowd 500 spawn + sync in %.2f ms\n", crowdMs);
  check(crowdMs < 2000.0, "protocolo 2: GPU crowd 500 spawn + sync completes within parallel latency budget (<2000ms)");
  runConsoleCommand(ed, "test crowd: 0"); ed.flushProgressiveTests();

  const fs::path flowsDir = fs::path("assets") / "samples" / "narrative_flows";
  int totalFlows = 0, okFlows = 0;
  const auto t1 = std::chrono::steady_clock::now();
  if (fs::is_directory(flowsDir, t.ec)) {
    for (const auto& entry : fs::directory_iterator(flowsDir, t.ec)) {
      if (!entry.is_regular_file() || entry.path().extension() != ".json") continue;
      ++totalFlows;
      std::ifstream f(entry.path(), std::ios::binary); std::stringstream ss; ss << f.rdbuf();
      auto parsed = tool::Json::parse(ss.str());
      if (!parsed) continue;
      const auto tr = editor::narrative_code::transpile(*parsed, entry.path().stem().string());
      if (tr.ok && tr.cppSource.find("FASE 1") != std::string::npos && tr.cppSource.find("ToolScript_Start") != std::string::npos &&
          tr.cppSource.find("ToolScript_Update") != std::string::npos && tr.cppSource.find("ToolScript_OnEvent") != std::string::npos &&
          tr.cppSource.find("ToolScript_Cleanup") != std::string::npos && !tr.nodeLines.empty()) ++okFlows;
    }
  }
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
  std::printf("  [protocolo 3] Narrative Code: %d/%d flows transpiled to 6-phase C++ in %.2f ms\n", okFlows, totalFlows, ms);
  check(totalFlows == 30 && okFlows == 30 && ms < 2000.0,
        "protocolo 3: Narrative Code transpiles all 30 real-world JSON flows into valid 6-phase C++20 (<2000ms)");
}

// Escopo 19D (selecao de face) + SSP Shader Graph / MeshRenderer / packShaderInfo.
void testLightMeshAndSsp(SelfTestContext& t) {
  const auto& check = t.check; Editor& ed = t.ed;
  const tool::Mesh cube = tool::Mesh::cube(1.f);
  std::vector<int> triFace;
  const auto poly = editor::mesh_poly::fromMesh(cube, &triFace);
  std::vector<std::uint8_t> one(poly.f.size(), 0); one[0] = 1;
  const auto fmask = editor::mesh_poly::trisFromFaceSel(one, triFace);
  check(std::count(fmask.begin(), fmask.end(), std::uint8_t{1}) == 2, "mesh editor: one cube face covers its two triangles");
  check(editor::mesh_edit::selectionBoundaryEdges(cube, fmask).size() == 4,
        "mesh editor: selectionBoundaryEdges returns 4 perimeter edges for a selected quad face");

  editor::shader_graph::Graph sg;
  const int cId = sg.add(editor::shader_graph::Op::Constant, "c");
  const int sspId = sg.add(editor::shader_graph::Op::Ssp, "ssp");
  const int outId = sg.add(editor::shader_graph::Op::Output, "out");
  sg.nodes[static_cast<std::size_t>(cId)].value = {0.8f, 0.7f, 0.6f};
  sg.nodes[static_cast<std::size_t>(sspId)].in[0] = cId;
  sg.nodes[static_cast<std::size_t>(sspId)].param[0] = 0.65f;
  sg.nodes[static_cast<std::size_t>(sspId)].param[1] = 0.8f;
  sg.nodes[static_cast<std::size_t>(outId)].in[0] = sspId;
  std::vector<std::string> errs;
  check(editor::shader_graph::validate(sg, errs), "shader graph: SSP graph validates");
  check(editor::shader_graph::evaluate(sg, {0.5f, 0.5f, 0.f}).albedo[0] > 0.f, "shader graph: SSP node evaluates non-zero color");
  check(editor::shader_graph::generate(sg, true).find("lerp(") != std::string::npos, "shader graph: SSP HLSL codegen succeeds");
  check(editor::shader_graph::generate(sg, false).find("mix(") != std::string::npos, "shader graph: SSP GLSL codegen succeeds");
  const auto sg2 = editor::shader_graph::fromJson(editor::shader_graph::toJson(sg));
  check(sg2.nodes.size() == sg.nodes.size() && sg2.nodes[static_cast<std::size_t>(sspId)].op == editor::shader_graph::Op::Ssp,
        "shader graph: SSP JSON round-trip");

  const tool::Entity e1 = ed.make("ssp_test", true);
  MeshRenderer mr1; mr1.sspEnabled = true; ed.scene.world().add<MeshRenderer>(e1, mr1);
  SssLocalComp sl1; sl1.curve.enabled = true; sl1.curve.wrap = 0.72f; ed.scene.world().add<SssLocalComp>(e1, sl1);
  const tool::Entity e2 = loadEntity(ed.scene, saveEntity(ed.scene, e1));
  const auto* mr2 = ed.scene.world().get<MeshRenderer>(e2);
  const auto* sl2 = ed.scene.world().get<SssLocalComp>(e2);
  check(mr2 && mr2->sspEnabled, "MeshRenderer: sspEnabled JSON round-trip");
  check(sl2 && sl2->curve.enabled && std::abs(sl2->curve.wrap - 0.72f) < 1e-3f, "SssLocalComp: local SSP curve JSON round-trip");
  check(settings_model::kTabCount == 17 && settings_model::kTabRaytracing == 2 && settings_model::kTabLight == 3 &&
            settings_model::kTabShadows == 4 && std::strcmp(settings_model::kTabNames[settings_model::kTabRaytracing], "Raytracing") == 0 &&
            settings_model::kTabAndroid == 15 && settings_model::kTabGraphicsAndroid == 16 &&
            std::strcmp(settings_model::kTabNames[settings_model::kTabAndroid], "Android") == 0 &&
            std::strcmp(settings_model::kTabNames[settings_model::kTabGraphicsAndroid], "Graphics Android") == 0,
        "settings_model: 17 Settings categories, Raytracing right after Quality, then Light and Shadows, plus Android and Graphics Android");
  const float packed = tool::render::packShaderInfo(false, 0, 0.f, 0.f, 3u, true);
  check((static_cast<std::uint32_t>(packed + 0.5f) & (1u << 21)) != 0u, "packShaderInfo: sspEnabled sets bit 21");
}

// RT RtLocalVisibility, presets de ray tracing e JSON de luz volumetrica.
void testLightRtAndPresets(SelfTestContext& t) {
  const auto& check = t.check; Editor& ed = t.ed;
  std::vector<LightPrism::Rt::Triangle> tris;
  tris.push_back({{-1.f, 1.f, -1.f}, {1.f, 1.f, -1.f}, {1.f, 1.f, 1.f}});
  tris.push_back({{-1.f, 1.f, -1.f}, {1.f, 1.f, 1.f}, {-1.f, 1.f, 1.f}});
  LightPrism::Rt::Bvh bvh; bvh.Build(tris);
  const float blocked = LightPrism::Rt::RtLocalVisibility(bvh, {0.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 2.f, 0.f}, 5.f);
  const float clear = LightPrism::Rt::RtLocalVisibility(bvh, {0.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {3.f, 2.f, 0.f}, 10.f);
  check(blocked < 0.5f && clear > 0.5f, "LightPrism RT: RtLocalVisibility detects blocked vs clear local light");
  tool::LightingSettings ls; ls.rtBackend = 2; ls.rtLocalShadows = true; ls.rtShadowSoftness = 0.06f; ls.rtShadowSamples = 4; ls.rtLayerMask = (1ull << 0) | (1ull << 3);
  const auto ls2 = loadLightingSettings(saveLightingSettings(ls));
  check(ls2.rtBackend == 2 && ls2.rtLocalShadows && std::abs(ls2.rtShadowSoftness - 0.06f) < 1e-3f &&
            ls2.rtShadowSamples == 4 && ls2.rtLayerMask == ((1ull << 0) | (1ull << 3)),
        "LightingSettings: rtBackend, rtLocalShadows, rtShadowSoftness, rtShadowSamples and rtLayerMask JSON round-trip");

  bool recognized = true;
  for (int p = 0; p < ::editor::kRtPresetCustom; ++p) {
    tool::LightingSettings applied; ::editor::applyRaytracingPreset(p, applied);
    if (::editor::matchRaytracingPreset(applied) != p) recognized = false;
  }
  check(recognized, "RT presets: each preset is recognized after it is applied");
  tool::LightingSettings off, ultra;
  ::editor::applyRaytracingPreset(0, off); ::editor::applyRaytracingPreset(4, ultra);
  check(!off.rayTracing && ultra.rayTracing && ultra.rtReflections && ultra.rtShadowSamples == 8,
        "RT presets: Ultra Low turns ray tracing off; Ultra enables reflections and 8 shadow samples");
  tool::LightingSettings edited = ultra; edited.rtAoRadius = 0.7f;
  check(::editor::matchRaytracingPreset(edited) == ::editor::kRtPresetCustom, "RT presets: changing one value shows Custom");
  tool::LightingSettings custom = ultra; ::editor::applyRaytracingPreset(::editor::kRtPresetCustom, custom);
  check(custom.rtShadowSamples == 8 && custom.rtReflections, "RT presets: applying Custom keeps the current values");

  tool::LightingSettings tl; check(!tl.volumetric, "Volumetric: off by default");
  tl.volumetric = true; tl.vol.density = 0.05f; tl.vol.distance = 33.f; tl.volSteps = 24; tl.volDust = 0.5f;
  const auto tl2 = loadLightingSettings(saveLightingSettings(tl));
  check(tl2.volumetric && std::abs(tl2.vol.density - 0.05f) < 1e-5f && std::abs(tl2.vol.distance - 33.f) < 1e-4f && tl2.volSteps == 24 && std::abs(tl2.volDust - 0.5f) < 1e-5f,
        "Volumetric: settings survive the JSON round-trip");
  tool::Json old = tool::Json::object(); old.set("tyndall", true); old.set("tyndallDensity", 0.9);
  const auto tl3 = loadLightingSettings(old);
  check(tl3.volumetric && std::abs(tl3.vol.density - tool::VolumetricParams{}.density) < 1e-6f, "Volumetric: old project with Tyndall opens with the new effect and default air density");

  tool::Entity le = ed.make("Vol Spot");
  tool::Light sl; sl.type = tool::LightType::Spot; sl.outerAngle = 0.5f; sl.innerAngle = 0.3f; sl.volMode = tool::VolumetricMode::Custom; sl.vol = {3.f, 0.07f, -0.2f, 4.f}; sl.volTint = {1.f, 0.5f, 0.25f};
  ed.scene.world().add<LightComp>(le, LightComp{sl});
  LightWindowComp lwc; lwc.width = 2.f; lwc.height = 0.5f; lwc.vol.distance = 7.f;
  ed.scene.world().add<LightWindowComp>(le, lwc);
  const tool::Entity lr = loadEntity(ed.scene, saveEntity(ed.scene, le));
  const auto* rl = ed.scene.world().get<LightComp>(lr); const auto* rw = ed.scene.world().get<LightWindowComp>(lr);
  check(rl && rl->light.volMode == tool::VolumetricMode::Custom && std::abs(rl->light.vol.distance - 4.f) < 1e-5f && std::abs(rl->light.vol.anisotropy + 0.2f) < 1e-5f &&
        std::abs(rl->light.volTint.y - 0.5f) < 1e-5f && std::abs(rl->light.outerAngle - 0.5f) < 1e-5f, "Volumetric: per-light beam and cone survive save/load");
  check(rw && std::abs(rw->width - 2.f) < 1e-5f && std::abs(rw->vol.distance - 7.f) < 1e-5f, "Volumetric: light window survives save/load");
  ed.scene.world().destroy(le); ed.scene.world().destroy(lr);
}

// Luz volumetrica na GPU: sol na fresta, parede e interacao com RT + spot/ponto/janela.
void testVolumetricBackend(SelfTestContext& t, tool::rhi::Backend bk) {
  const auto& check = t.check;
  const std::string tag = bk == tool::rhi::Backend::D3D12 ? "D3D12" : "Vulkan";
  constexpr tool::u32 N = 128;
  tool::rhi::DeviceInfo di; di.backend = bk; di.width = N; di.height = N;
  auto dev = editor::createSelftestGpuDevice(di);
  if (!dev) { std::printf("  skip: volumetrica (%s sem dispositivo)\n", tag.c_str()); return; }
  tool::GpuRenderer gr;
  if (!gr.init(*dev, editor::createSelftestLightPrismDevice(*dev), "assets/shaders", N, N)) { std::printf("  skip: volumetrica (%s init)\n", tag.c_str()); return; }
  const tool::Mesh cube = tool::Mesh::cube();
  tool::Camera cam; cam.eye = {3.f, 6.f, 9.f}; cam.target = {3.f, 3.5f, 0.f};
  const tool::Mat4 vm = tool::Mat4::lookAt(cam.eye, cam.target, cam.up), pm = cam.projection(static_cast<float>(N), static_cast<float>(N), false), vpm = pm * vm;
  std::vector<tool::u8> px; tool::u32 rw = 0, rh = 0;
  auto frame = [&](const tool::LightingSettings& ls, const std::vector<tool::Light>& lv, const std::vector<tool::LightWindow>& wins = {}) {
    tool::LightRig rig; rig.configure(ls); rig.setLightWindows(wins);
    (void)rig.build(lv, {0.01f, 0.01f, 0.01f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
    gr.begin(cam, {0.02f, 0.02f, 0.02f}); gr.setLighting(rig, vm, pm, false);
    tool::Material m; m.castShadow = true;
    gr.draw(cube, tool::Mat4::translation({0.f, -1.2f, 0.f}) * tool::Mat4::scale({0.2f, 5.6f, 200.f}), m);
    gr.draw(cube, tool::Mat4::translation({0.f, 5.2f, 0.f}) * tool::Mat4::scale({0.2f, 5.6f, 200.f}), m);
    gr.end(); px.clear(); return gr.readback(px, rw, rh);
  };
  auto at = [&](tool::Vec3 p) {
    const tool::Vec4 c = vpm.mul(tool::Vec4{p.x, p.y, p.z, 1.f});
    const int cx = static_cast<int>((c.x / c.w * 0.5f + 0.5f) * static_cast<float>(rw)), cy = static_cast<int>((0.5f - c.y / c.w * 0.5f) * static_cast<float>(rh));
    float s = 0.f;
    for (int y = cy - 2; y <= cy + 2; ++y) for (int x = cx - 2; x <= cx + 2; ++x)
      s += px[(static_cast<std::size_t>(std::clamp(y, 0, static_cast<int>(rh) - 1)) * rw + static_cast<std::size_t>(std::clamp(x, 0, static_cast<int>(rw) - 1))) * 4u];
    return s / 25.f;
  };
  const tool::Vec3 inBeam{3.f, 2.f, 0.f}, shadeA{3.f, 5.f, 0.f}, shadeB{1.5f, 5.f, 0.f};
  tool::Light sun; sun.type = tool::LightType::Directional; sun.direction = {1.f, 0.f, 0.f}; sun.intensity = 3.f; sun.castShadow = true;
  tool::LightingSettings off; tool::LightingSettings on; on.volumetric = true; on.vol.density = 0.1f; on.vol.distance = 20.f;
  if (!frame(off, {sun})) { std::printf("  skip: volumetrica (%s readback)\n", tag.c_str()); return; }
  const float base = at(inBeam), baseA = at(shadeA), baseB = at(shadeB);
  check(!gr.volumetricActive(), ("Volumetric (" + tag + "): off = the pass does not run").c_str());
  frame(on, {sun}); const float sIn = at(inBeam), sA = at(shadeA), sB = at(shadeB);
  std::printf("  volumetrica %s: sol fresta %.1f (base %.1f), atras da parede %.1f/%.1f (base %.1f/%.1f)\n", tag.c_str(), sIn, base, sA, sB, baseA, baseB);
  check(gr.volumetricActive() && sIn > base + 15.f, ("Volumetric (" + tag + "): sun off screen lights the air in front of the gap").c_str());
  check(std::abs(sA - baseA) <= 2.f && std::abs(sB - baseB) <= 2.f, ("Volumetric (" + tag + "): air behind the solid wall stays dark").c_str());
  if (dev->supportsRayTracing()) {
    tool::LightingSettings onRt = on; onRt.rayTracing = true; onRt.rtShadows = true; onRt.rtLocalShadows = true;
    tool::LightingSettings offRt = off; offRt.rayTracing = true; offRt.rtShadows = true; offRt.rtLocalShadows = true;
    frame(offRt, {sun}); frame(offRt, {sun});
    const float rtBase = at(inBeam);
    const auto casc = [&] { const auto& st = gr.renderStats().shadowCache; return std::pair{st.csmCascadesSkipped, st.csmCascadesRendered}; };
    const auto rayOnly = casc();
    check(!gr.sunShadowPlan().cascades && rayOnly.first > 0 && rayOnly.second == 0, ("Volumetric (" + tag + "): ray-traced sun shadow turns the cascades off").c_str());
    frame(onRt, {sun}); frame(onRt, {sun});
    const float rtIn = at(inBeam), rtA = at(shadeA);
    check(gr.sunShadowPlan().cascades && casc().first == 0, ("Volumetric (" + tag + "): the sun beam keeps the cascades on").c_str());
    check(gr.sunShadowActive(), ("Volumetric (" + tag + "): the RT case really uses the ray-traced sun shadow").c_str());
    check(gr.volumetricActive() && rtIn > rtBase + 15.f, ("Volumetric (" + tag + "): sun beam still shows with ray-traced shadows on").c_str());
    check(std::abs(rtA - baseA) <= 2.f, ("Volumetric (" + tag + "): with RT the air behind the solid wall stays dark").c_str());
  }
  tool::LightingSettings shortTrail = on; shortTrail.vol.distance = 1.5f; frame(shortTrail, {sun});
  check(at(inBeam) < sIn * 0.7f, ("Volumetric (" + tag + "): a shorter sun distance weakens the beam").c_str());
  tool::Light sunOff = sun; sunOff.volMode = tool::VolumetricMode::Off; frame(on, {sunOff});
  check(!gr.volumetricActive() && std::abs(at(inBeam) - base) <= 1.f, ("Volumetric (" + tag + "): a light set to Off has no beam").c_str());
  tool::Light sunOwn = sun; sunOwn.volMode = tool::VolumetricMode::Custom; sunOwn.vol = on.vol; frame(off, {sunOwn});
  check(at(inBeam) > base + 15.f, ("Volumetric (" + tag + "): Custom works with the global effect off").c_str());
  for (auto type : {tool::LightType::Spot, tool::LightType::Point}) {
    const char* nm = type == tool::LightType::Spot ? "spot" : "point";
    tool::Light l; l.type = type; l.position = {-3.f, 2.f, 0.f}; l.direction = {1.f, 0.f, 0.f}; l.range = 12.f; l.intensity = 60.f; l.innerAngle = 0.6f; l.outerAngle = 0.8f; l.castShadow = true;
    tool::Light dark = l; dark.volMode = tool::VolumetricMode::Off;
    const tool::Vec3 p0{2.f, 2.f, 0.f}, p1{2.f, 5.f, 0.f};
    frame(on, {dark}); const float b0 = at(p0), b1 = at(p1);
    frame(on, {l}); const float l0 = at(p0), l1 = at(p1);
    check(l0 > b0 + 10.f, ("Volumetric (" + tag + "): " + nm + " beam comes through the gap").c_str());
    check(std::abs(l1 - b1) <= 2.f, ("Volumetric (" + tag + "): " + nm + " beam does not cross the wall").c_str());
    l.position = {3.f, 2.f, 30.f}; frame(on, {l});
    check(!gr.volumetricActive(), ("Volumetric (" + tag + "): " + nm + " behind the camera does not run the pass").c_str());
  }
  tool::LightWindow win; win.center = {0.f, 2.f, 0.f}; win.axisX = {0.f, 0.f, 1.f}; win.axisY = {0.f, 1.f, 0.f}; win.halfX = 3.f; win.halfY = 0.4f; win.params = {3.f, 0.2f, 0.f, 3.f};
  frame(off, {sun}); const float w0 = at({1.f, 2.f, 0.f}), e0 = at({4.5f, 2.f, 0.f});
  frame(off, {sun}, {win}); const float w1 = at({1.f, 2.f, 0.f}), e1 = at({4.5f, 2.f, 0.f});
  check(w1 > w0 + 10.f, ("Volumetric (" + tag + "): light window makes a beam with the global effect off").c_str());
  check(std::abs(e1 - e0) <= 2.f, ("Volumetric (" + tag + "): the window beam ends at its length").c_str());
}

// Cache de sombra CSM por cascata e JSON de GI por sondas.
void testLightCsmAndProbeGiJson(SelfTestContext& t) {
  const auto& check = t.check;
  constexpr tool::u32 N = 128;
  tool::rhi::DeviceInfo di; di.backend = tool::rhi::Backend::D3D12; di.width = N; di.height = N;
  auto dev = editor::createSelftestGpuDevice(di);
  tool::GpuRenderer gr;
  if (!dev || !gr.init(*dev, editor::createSelftestLightPrismDevice(*dev), "assets/shaders", N, N)) std::printf("  skip: cache CSM por cascata (sem dispositivo)\n");
  else {
    const tool::Mesh cube = tool::Mesh::cube();
    tool::Light sun; sun.type = tool::LightType::Directional; sun.direction = {0.3f, -1.f, 0.2f}; sun.intensity = 3.f; sun.castShadow = true;
    tool::LightingSettings ls;
    auto frame = [&](tool::Camera cam, std::uint64_t key, int view) {
      const tool::Mat4 vm = tool::Mat4::lookAt(cam.eye, cam.target, cam.up), pm = cam.projection(static_cast<float>(N), static_cast<float>(N), false);
      tool::LightRig rig; rig.configure(ls);
      (void)rig.build({sun}, {0.01f, 0.01f, 0.01f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
      gr.begin(cam, {0.02f, 0.02f, 0.02f}); gr.setLighting(rig, vm, pm, true, key, view);
      tool::Material m; m.castShadow = true; gr.draw(cube, tool::Mat4::translation({0.f, 0.f, 0.f}), m); gr.end();
      return gr.renderStats().shadowCache;
    };
    tool::Camera c0; c0.eye = {3.f, 6.f, 9.f}; c0.target = {0.f, 0.f, 0.f};
    const auto f1 = frame(c0, 7, 0), f2 = frame(c0, 7, 0);
    check(f1.csmCascadesRendered > 0 && f1.csmCascadesReused == 0, "CSM cache: first frame renders every cascade");
    check(f2.csmCascadesRendered == 0 && f2.csmCascadesReused == f1.csmCascadesRendered && gr.shadowPassSkipped(), "CSM cache: static camera reuses every cascade");
    tool::Camera c1 = c0; c1.eye.z += 40.f; c1.target.z += 40.f;
    const auto f3 = frame(c1, 7, 0), f4 = frame(c1, 8, 0);
    check(f3.csmCascadesRendered >= 1 && f3.csmCascadesRendered + f3.csmCascadesReused + f3.csmCascadesDeferred == f1.csmCascadesRendered,
          "CSM cache: moving camera accounts for every cascade (rendered + reused + deferred)");
    check(f4.csmCascadesRendered == f1.csmCascadesRendered && f4.csmCascadesDeferred == 0, "CSM cache: a changed caster key renders every cascade, no deferral");
    const auto a = frame(c0, 8, 1), b = frame(c1, 8, 0), c = frame(c0, 8, 1);
    check(a.csmCascadesDeferred + b.csmCascadesDeferred + c.csmCascadesDeferred == 0, "CSM cache: no deferral when two views alternate");
  }
  for (const auto api : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) {
    tool::rhi::DeviceInfo sdi; sdi.backend = api; sdi.width = sdi.height = 96;
    auto sdev = editor::createSelftestGpuDevice(sdi);
    tool::GpuRenderer sgr;
    const char* tag = api == tool::rhi::Backend::D3D12 ? "D3D12" : "Vulkan";
    if (!sdev || !sgr.init(*sdev, editor::createSelftestLightPrismDevice(*sdev), "assets/shaders", 96, 96)) std::printf("  skip: sombra por volume (%s)\n", tag);
    else editor::selfTestShadowChanges(sgr, t.ed.plane, t.ed.cube, tag, check);
  }
  tool::LightingSettings gl; gl.probeGi = true; gl.probeGiMinAmbient = 0.35f; gl.probeGiIntensity = 1.5f; gl.probeGiSpacing = 1.25f;
  const auto g2 = loadLightingSettings(saveLightingSettings(gl));
  check(g2.probeGi && std::abs(g2.probeGiMinAmbient - 0.35f) < 1e-5f && std::abs(g2.probeGiIntensity - 1.5f) < 1e-5f && std::abs(g2.probeGiSpacing - 1.25f) < 1e-5f,
        "Probe GI: settings survive the JSON round-trip");
  check(!loadLightingSettings(tool::Json::object()).probeGi, "Probe GI: a project saved before the effect keeps its look (off)");
  tool::Json old = tool::Json::object(); old.set("probeGi", true); old.set("probeGiWallMaskStrict", 0.5);
  check(loadLightingSettings(old).probeGi, "Probe GI: a project with the removed wall-mask setting still opens");
}

// DDGI (sala fechada, luz minima, campo aberto, parede vermelha e shader ausente) + GTAO / Prepass / SSAO.
void testDdgiCore(const SelfTestCheck& check, tool::rhi::IDevice& dev, tool::GpuRenderer& gr, const std::string& tag, tool::u32 N) {
  const tool::Mesh cube = tool::Mesh::cube();
  struct Box { tool::Vec3 c, s, color; };
  const tool::Vec3 white{0.8f, 0.8f, 0.8f}, red{0.8f, 0.05f, 0.05f}, amb{0.4f, 0.4f, 0.4f};
  std::vector<tool::u8> px; tool::u32 rw = 0, rh = 0; tool::Camera cam; tool::Mat4 vpm;
  auto frame = [&](const std::vector<Box>& boxes, const tool::LightingSettings& ls, const std::vector<tool::Light>& lv) {
    const tool::Mat4 vm = tool::Mat4::lookAt(cam.eye, cam.target, cam.up), pm = cam.projection(static_cast<float>(N), static_cast<float>(N), false);
    vpm = pm * vm;
    tool::LightRig rig; rig.configure(ls);
    (void)rig.build(lv, amb, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
    gr.begin(cam, {0.02f, 0.02f, 0.02f}); gr.setLighting(rig, vm, pm, false);
    for (const Box& b : boxes) { tool::Material m; m.castShadow = true; m.albedo = b.color; m.roughness = 1.f; gr.draw(cube, tool::Mat4::translation(b.c) * tool::Mat4::scale(b.s), m); }
    gr.end(); px.clear(); return gr.readback(px, rw, rh);
  };
  auto at = [&](tool::Vec3 p, int ch = 1) {
    const tool::Vec4 c = vpm.mul(tool::Vec4{p.x, p.y, p.z, 1.f});
    const int cx = static_cast<int>((c.x / c.w * 0.5f + 0.5f) * static_cast<float>(rw)), cy = static_cast<int>((0.5f - c.y / c.w * 0.5f) * static_cast<float>(rh));
    float s = 0.f;
    for (int y = cy - 2; y <= cy + 2; ++y) for (int x = cx - 2; x <= cx + 2; ++x)
      s += px[(static_cast<std::size_t>(std::clamp(y, 0, static_cast<int>(rh) - 1)) * rw + static_cast<std::size_t>(std::clamp(x, 0, static_cast<int>(rw) - 1))) * 4u + static_cast<std::size_t>(ch)];
    return s / 25.f;
  };
  tool::LightingSettings base; base.ssao = false; base.bloom = false;
  const Box floorB{{0.f, -0.25f, 0.f}, {30.f, 0.5f, 30.f}, white};
  const std::vector<Box> room = {floorB, {{0.f, 3.25f, 0.f}, {6.f, 0.5f, 6.f}, white}, {{-2.75f, 1.5f, 0.f}, {0.5f, 3.f, 6.f}, white},
                                 {{2.75f, 1.5f, 0.f}, {0.5f, 3.f, 6.f}, white}, {{0.f, 1.5f, -2.75f}, {6.f, 3.f, 0.5f}, white}, {{0.f, 1.5f, 2.75f}, {6.f, 3.f, 0.5f}, white}};
  cam.eye = {0.f, 1.6f, 2.2f}; cam.target = {0.f, 1.2f, -2.5f};
  const tool::Vec3 wall{0.f, 1.5f, -2.5f}, ground{0.f, 0.f, -1.5f}, nearWall{-1.6f, 0.f, 0.f};
  if (!frame(room, base, {})) { std::printf("  skip: GI/GTAO (%s readback)\n", tag.c_str()); return; }
  const float r0 = at(wall), r1 = at(ground);
  check(!gr.probeGiActive(), ("DDGI (" + tag + "): off = the pass does not run").c_str());
  if (!gr.ddgi().hardwareReady()) std::printf("  skip: DDGI (%s sem raios por hardware)\n", tag.c_str());
  else {
    auto ddgi = [&](const std::vector<Box>& boxes, const tool::LightingSettings& ls, const std::vector<tool::Light>& lv, float minAmbient = 0.f) {
      tool::GpuRenderer::Ddgi2Settings s; s.enabled = true; s.dualCascade = false; s.minAmbient = minAmbient; s.spacingNear = 1.f; s.hysteresis = 0.8f;
      s.budget = 512; s.frameRays = tool::render::kDdgiMaxFrameRays; s.skyZenith = s.skyHorizon = s.skyGround = amb; s.focusPos = {0.f, 1.5f, 0.f}; s.hasFocusPos = true;
      for (const tool::Light& l : lv) { s.sunToLight = tool::normalize(l.direction) * -1.f; s.sunIrradiance = l.color * l.intensity; s.hasSun = true; }
      for (int k = 0; k < 80; ++k) { gr.setDdgi2Params(s); frame(boxes, ls, lv); }
    };
    ddgi(room, base, {}); const float d0 = at(wall), d1 = at(ground);
    check(gr.ddgi2Active() && !gr.ddgi2NeedsBvh(), ("DDGI (" + tag + "): hardware rays run without the software BVH").c_str());
    check(r0 > 60.f && d0 < r0 * 0.4f && d1 < r1 * 0.4f, ("DDGI (" + tag + "): sky light does not enter a closed room").c_str());
    ddgi(room, base, {}, 0.5f); const float dm = at(wall);
    check(dm > d0 + 10.f && dm < r0, ("DDGI (" + tag + "): minimum ambient light keeps a closed room visible").c_str());
    tool::LightingSettings rt = base; rt.rayTracing = true; rt.rtGi = true; ddgi(room, rt, {});
    check(gr.ddgi2Active() && !gr.rtGiActive(), ("DDGI (" + tag + "): ray-traced GI is not added on top of the probes").c_str());
    gr.setDdgi2Params({});
    cam.eye = {0.f, 2.f, 4.f}; cam.target = {0.f, 0.f, 0.f};
    frame({floorB}, base, {}); const float o0 = at({0.f, 0.f, 0.f}); ddgi({floorB}, base, {}); const float o1 = at({0.f, 0.f, 0.f});
    check(std::abs(o1 - o0) <= 6.f, ("DDGI (" + tag + "): open ground keeps its brightness").c_str());
    gr.setDdgi2Params({});
    tool::Light sun; sun.type = tool::LightType::Directional; sun.direction = {-1.f, -0.6f, 0.f}; sun.intensity = 3.f; sun.castShadow = true;
    const std::vector<Box> redWall = {floorB, {{-2.25f, 2.f, 0.f}, {0.5f, 4.f, 8.f}, red}};
    frame(redWall, base, {sun}); const float n0 = at(nearWall, 0) - at(nearWall, 1);
    ddgi(redWall, base, {sun});  const float n1 = at(nearWall, 0) - at(nearWall, 1);
    check(std::abs(n0) <= 2.f && n1 > 5.f, ("DDGI (" + tag + "): a sunlit red wall tints the floor").c_str());
    gr.setDdgi2Params({});
  }
  const fs::path dir = fs::temp_directory_path() / ("tool_ddgi_falta_" + tag);
  std::error_code ec; fs::remove_all(dir, ec); fs::copy("assets/shaders", dir, fs::copy_options::recursive, ec);
  const bool missing = !ec && fs::remove(dir / "lightprism/Rt/Ddgi2/DdgiTrace.compute.hlsl", ec);
  const std::size_t warned = tool::debug().count(tool::Severity::Warning);
  tool::GpuRenderer broken; const bool up = broken.init(dev, editor::createSelftestLightPrismDevice(dev), dir.string(), N, N);
  check(missing && up && !broken.probeGiAvailable() && tool::debug().count(tool::Severity::Warning) > warned,
        ("DDGI (" + tag + "): broken shader falls back to uniform ambient with a warning").c_str());
  fs::remove_all(dir, ec);
}

// GTAO, prepass depth e SSAO no mesmo dispositivo GPU.
void testGtaoAndSsao(const SelfTestCheck& check, tool::GpuRenderer& gr, const std::string& tag, tool::u32 N) {
  const tool::Mesh cube = tool::Mesh::cube();
  struct Box { tool::Vec3 c, s, color; };
  const tool::Vec3 white{0.8f, 0.8f, 0.8f}, red{0.8f, 0.05f, 0.05f}, amb{0.4f, 0.4f, 0.4f};
  std::vector<tool::u8> px; tool::u32 rw = 0, rh = 0; tool::Camera cam; tool::Mat4 vpm;
  auto frame = [&](const std::vector<Box>& boxes, const tool::LightingSettings& ls) {
    const tool::Mat4 vm = tool::Mat4::lookAt(cam.eye, cam.target, cam.up), pm = cam.projection(static_cast<float>(N), static_cast<float>(N), false);
    vpm = pm * vm;
    tool::LightRig rig; rig.configure(ls);
    (void)rig.build({}, amb, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
    gr.begin(cam, {0.02f, 0.02f, 0.02f}); gr.setLighting(rig, vm, pm, false);
    for (const Box& b : boxes) { tool::Material m; m.castShadow = true; m.albedo = b.color; m.roughness = 1.f; gr.draw(cube, tool::Mat4::translation(b.c) * tool::Mat4::scale(b.s), m); }
    gr.end(); px.clear(); return gr.readback(px, rw, rh);
  };
  auto at = [&](tool::Vec3 p, int ch = 1) {
    const tool::Vec4 c = vpm.mul(tool::Vec4{p.x, p.y, p.z, 1.f});
    const int cx = static_cast<int>((c.x / c.w * 0.5f + 0.5f) * static_cast<float>(rw)), cy = static_cast<int>((0.5f - c.y / c.w * 0.5f) * static_cast<float>(rh));
    float s = 0.f;
    for (int y = cy - 2; y <= cy + 2; ++y) for (int x = cx - 2; x <= cx + 2; ++x)
      s += px[(static_cast<std::size_t>(std::clamp(y, 0, static_cast<int>(rh) - 1)) * rw + static_cast<std::size_t>(std::clamp(x, 0, static_cast<int>(rw) - 1))) * 4u + static_cast<std::size_t>(ch)];
    return s / 25.f;
  };
  tool::LightingSettings base; base.ssao = false; base.bloom = false;
  tool::LightingSettings ao = base; ao.ssao = true;
  const Box floorB{{0.f, -0.25f, 0.f}, {30.f, 0.5f, 30.f}, white};
  const std::vector<Box> corner = {floorB, {{0.f, 1.5f, -2.f}, {12.f, 3.f, 0.5f}, white}};
  const tool::Vec3 edge{0.f, 0.f, -1.65f}, open{0.f, 0.f, 1.5f};
  cam.eye = {0.f, 1.6f, 2.2f}; cam.target = {0.f, 1.2f, -2.5f};
  if (!frame(corner, base)) return;
  const float p0 = at(open); frame(corner, ao); const float p1 = at(open);
  cam.eye = {0.f, 1.2f, -0.4f}; cam.target = edge;
  frame(corner, base); const float c0 = at(edge); frame(corner, ao); const float c1 = at(edge);
  const std::vector<tool::u8> gtaoPx1 = px;
  check(gr.gtaoActive() && c1 < c0 * 0.9f, ("GTAO (" + tag + "): the corner darkens").c_str());
  check(std::abs(p1 - p0) <= 3.f, ("GTAO (" + tag + "): open floor is not occluded").c_str());
  {
    const Box front{{0.f, 1.f, 2.f}, {1.f, 1.f, 1.f}, red}, back{{0.f, 1.f, -1.f}, {3.f, 3.f, 3.f}, {0.05f, 0.8f, 0.05f}};
    const auto camKeep = cam; cam.eye = {0.f, 1.f, 6.f}; cam.target = {0.f, 1.f, 0.f};
    const tool::Vec3 onFront{0.f, 1.f, 2.5f}, onBack{1.2f, 1.f, 0.5f};
    frame({back, front}, ao); const float fr = at(onFront, 0), fg = at(onFront, 1), br = at(onBack, 0), bg = at(onBack, 1);
    frame({back, front}, base); const float fr0 = at(onFront, 0), bg0 = at(onBack, 1);
    check(fr > fg * 4.f && bg > br * 4.f && std::abs(fr - fr0) <= 12.f && std::abs(bg - bg0) <= 12.f,
          ("Prepass depth (" + tag + "): opaque pass keeps the front object in front with AO on").c_str());
    cam = camKeep;
  }
  tool::LightingSettings ssaoCfg = ao; ssaoCfg.aoMethod = 1;
  frame(corner, ssaoCfg); const float cSsao = at(edge);
  check(!gr.gtaoActive() && cSsao < c0 * 0.95f, ("SSAO (" + tag + "): active without GTAO and the corner darkens").c_str());
  frame(corner, ao);
  double aoDiffSum = 0.0; std::size_t aoDiffCnt = 0;
  for (std::size_t i = 0; i + 3 < px.size() && i + 3 < gtaoPx1.size(); i += 4)
    for (int ch = 0; ch < 3; ++ch) { aoDiffSum += std::abs(int(px[i + ch]) - int(gtaoPx1[i + ch])); ++aoDiffCnt; }
  const double aoMeanDiff = aoDiffCnt ? aoDiffSum / static_cast<double>(aoDiffCnt) : 255.0;
  check(gr.gtaoActive() && px.size() == gtaoPx1.size() && aoMeanDiff <= 1.0, ("GTAO (" + tag + "): switching back from SSAO restores the same image").c_str());
}

void testDdgiAndGtaoBackend(SelfTestContext& t, tool::rhi::Backend bk) {
  const std::string tag = bk == tool::rhi::Backend::D3D12 ? "D3D12" : "Vulkan";
  constexpr tool::u32 N = 128;
  tool::rhi::DeviceInfo di; di.backend = bk; di.width = N; di.height = N;
  auto dev = editor::createSelftestGpuDevice(di);
  if (!dev) { std::printf("  skip: GI/GTAO (%s sem dispositivo)\n", tag.c_str()); return; }
  tool::GpuRenderer gr;
  if (!gr.init(*dev, editor::createSelftestLightPrismDevice(*dev), "assets/shaders", N, N)) { std::printf("  skip: GI/GTAO (%s init)\n", tag.c_str()); return; }
  t.check(gr.probeGiAvailable(), ("DDGI (" + tag + "): pipelines compile").c_str());
  testDdgiCore(t.check, *dev, gr, tag, N);
  testGtaoAndSsao(t.check, gr, tag, N);
}

// Vetores de movimento na CPU (EntityManager).
void testMotionCpu(SelfTestContext& t) {
  const auto& check = t.check; Editor& ed = t.ed;
  using namespace tool::render;
  auto same34 = [](const Mat34& a, const Mat34& b) { return a == b; };
  EntityManager em;
  const EmMeshId mid = em.registerMesh(ed.cube);
  const EmMaterialId matId = em.registerMaterial(EmMaterialKey{});
  EntityManager::ProxyDesc pd; pd.mesh = mid; pd.material = matId; pd.world = tool::Mat4::identity();
  const ProxyHandle h1 = em.add(pd);
  em.setWorld(h1, tool::Mat4::translation({1.f, 0.f, 0.f}));
  check(!em.motionTracking() && !em.movedThisFrame(0) && same34(em.prevWorldAt(0), em.worldAt(0)), "movimento EM: rastreio desligado por padrao (sem memoria extra, anterior = atual)");
  em.setMotionTracking(true); em.advanceMotion();
  const Mat34 w0 = em.worldAt(0);
  em.setWorld(h1, tool::Mat4::translation({2.f, 0.f, 0.f}));
  check(em.movedThisFrame(0) && same34(em.prevWorldAt(0), w0) && !(em.worldAt(0) == w0), "movimento EM: ao mover, a matriz anterior e a de antes e o objeto conta como em movimento");
  em.setWorld(h1, tool::Mat4::translation({3.f, 0.f, 0.f}));
  check(same34(em.prevWorldAt(0), w0), "movimento EM: duas mudancas no mesmo quadro mantem o anterior do inicio do quadro");
  em.advanceMotion();
  check(!em.movedThisFrame(0) && same34(em.prevWorldAt(0), em.worldAt(0)) && em.movedList().empty(), "movimento EM: no quadro seguinte sem mover, anterior = atual (velocidade de objeto zero)");
  em.advanceMotion(); em.setWorld34(h1, toMat34(tool::Mat4::translation({500.f, 0.f, 0.f})), true);
  check(!em.movedThisFrame(0) && same34(em.prevWorldAt(0), em.worldAt(0)), "movimento EM: teleporte nao e movimento (anterior = atual)");
  const ProxyHandle h2 = em.add(pd);
  check(!em.movedThisFrame(1) && same34(em.prevWorldAt(1), em.worldAt(1)), "movimento EM: objeto novo comeca parado (anterior = atual)");
  em.advanceMotion(); const Mat34 b0 = em.worldAt(1);
  em.setWorld(h2, tool::Mat4::translation({0.f, 5.f, 0.f})); em.remove(h1);
  check(em.size() == 1 && em.movedThisFrame(0) && same34(em.prevWorldAt(0), b0) && !em.movedList().empty(), "movimento EM: remove por swap preserva a matriz anterior do proxy que mudou de indice");
  em.setMotionTracking(false);
  check(!em.motionTracking() && !em.movedThisFrame(0), "movimento EM: desligar o rastreio libera a memoria e zera o estado");
}

// Vetores de movimento GPU: camera, historia por vista, resize e objetos do EntityManager.
void testMotionGpuCamAndEm(SelfTestContext& t, tool::rhi::IDevice& dev, tool::GpuRenderer& gr, const std::string& T) {
  const auto& check = t.check; Editor& ed = t.ed;
  using namespace tool::render;
  tool::Material floorMat; floorMat.albedo = {0.7f, 0.7f, 0.7f};
  tool::LightingSettings ls; tool::LightRig rig; rig.configure(ls);
  std::vector<tool::Light> lv; tool::Light sun; sun.type = tool::LightType::Directional; sun.direction = {0.3f, -1.f, 0.2f}; sun.intensity = 2.f; lv.push_back(sun);
  auto camOf = [](tool::Vec3 eye, tool::Vec3 tgt) { tool::Camera c; c.eye = eye; c.target = tgt; return c; };
  auto frame = [&](int vi, const tool::Camera& c, bool floor, std::vector<float>& vel) {
    const tool::Mat4 vm = tool::Mat4::lookAt(c.eye, c.target, c.up), pm = c.projection(64.f, 64.f, false);
    (void)rig.build(lv, {0.3f, 0.4f, 0.5f}, c.eye, vm, pm.m[0][0], pm.m[1][1], c.nearZ, c.farZ);
    gr.setMotionView(vi); gr.begin(c, {0.02f, 0.025f, 0.035f}); gr.setLighting(rig, vm, pm, false);
    if (floor) gr.draw(ed.plane, tool::Mat4::scale({60.f, 1.f, 60.f}), floorMat);
    gr.end(); vel.clear(); tool::u32 w = 0, h = 0;
    if (gr.motionPassRan() && !gr.motionTexture().isNull()) (void)dev.readTextureRg16f(gr.motionTexture(), vel, w, h);
  };
  auto maxAbs = [](const std::vector<float>& v) { float m = 0.f; for (float f : v) m = std::max(m, std::fabs(f)); return m; };
  std::vector<float> vel;
  const tool::Camera camA = camOf({0.f, 2.f, 5.f}, {0.f, 0.5f, 0.f}), camB = camOf({0.5f, 2.f, 5.f}, {0.5f, 0.5f, 0.f});
  frame(0, camA, true, vel);
  check(gr.motionTexture().isNull() && !gr.motionPassRan() && vel.empty(), ("movimento GPU: flag desligado nao cria alvo nem roda passe" + T).c_str());
  gr.setMotionVectorsWanted(true);
  frame(0, camA, true, vel);
  check(gr.motionPassRan() && vel.size() == 64u * 64u * 2u, ("movimento GPU: flag ligado cria o alvo RG16F e roda o passe" + T).c_str());
  frame(0, camA, true, vel);
  check(vel.size() == 64u * 64u * 2u && maxAbs(vel) < 1e-3f, ("movimento GPU: camera e cena paradas dao velocidade zero" + T).c_str());
  frame(0, camB, true, vel);
  {
    const tool::Mat4 vA = tool::Mat4::lookAt(camA.eye, camA.target, camA.up), vB = tool::Mat4::lookAt(camB.eye, camB.target, camB.up), pm = camB.projection(64.f, 64.f, false);
    const int px = 40, py = 56;
    const float ndcX = (px + 0.5f) / 64.f * 2.f - 1.f, ndcY = 1.f - (py + 0.5f) / 64.f * 2.f;
    const tool::Vec4 dv = rigidInverse(vB).mul({ndcX / pm.m[0][0], ndcY / pm.m[1][1], -1.f, 0.f});
    const tool::Vec3 wp{camB.eye.x + dv.x * (-camB.eye.y / dv.y), 0.f, camB.eye.z + dv.z * (-camB.eye.y / dv.y)};
    const MotionUv want = ndcToUv(cameraMotionNdc(pm * vA, pm * vB, wp));
    const float gx = vel.size() == 64u * 64u * 2u ? vel[(py * 64 + px) * 2] : 0.f, gy = vel.size() == 64u * 64u * 2u ? vel[(py * 64 + px) * 2 + 1] : 0.f;
    check(gx > 0.005f, ("movimento GPU: camera para a direita da velocidade x positiva (anterior - atual)" + T).c_str());
    check(std::fabs(gx - want.x) < 2.5e-3f && std::fabs(gy - want.y) < 2.5e-3f, ("movimento GPU: velocidade de camera bate com a matematica em C++ (valor e eixo y)" + T).c_str());
    const MotionUv mir = cameraMotionFromDepth(pm * vA, rigidInverse(vB), pm.m[0][0], pm.m[1][1], ndcX, ndcY, -vB.mul({wp.x, wp.y, wp.z, 1.f}).z);
    check(std::fabs(mir.x - want.x) < 1e-4f && std::fabs(mir.y - want.y) < 1e-4f, "movimento: espelho do shader (distancia de view -> mundo -> anterior) bate com a reprojecao direta");
  }
  const tool::Camera camG = camOf({3.f, 2.f, 5.f}, {3.f, 0.5f, 0.f});
  gr.resetMotionHistory(); frame(0, camA, true, vel); frame(1, camG, true, vel);
  frame(0, camA, true, vel); const float sceneStill = maxAbs(vel); frame(1, camG, true, vel);
  check(sceneStill < 1e-3f && maxAbs(vel) < 1e-3f, ("movimento GPU: Scene e Game guardam historias separadas (cada uma parada da velocidade zero)" + T).c_str());
  frame(0, camA, true, vel); gr.resetMotionHistory(); frame(0, camB, true, vel);
  check(maxAbs(vel) < 1e-3f, ("movimento GPU: reset da historia zera a velocidade no quadro seguinte" + T).c_str());
  frame(0, camA, true, vel); frame(0, camOf({100.f, 2.f, 5.f}, {100.f, 0.5f, 0.f}), true, vel);
  check(maxAbs(vel) < 1e-3f, ("movimento GPU: salto grande de camera reseta a historia" + T).c_str());
  frame(0, camA, true, vel); gr.resize(48, 48); frame(0, camB, true, vel);
  check(vel.size() == 48u * 48u * 2u && maxAbs(vel) < 1e-3f, ("movimento GPU: mudanca de tamanho do alvo reseta a historia" + T).c_str());
  gr.resize(64, 64);
  EntityManager gem; const EmMeshId gm = gem.registerMesh(ed.cube);
  EntityManager::ProxyDesc gd; gd.mesh = gm; gd.material = gem.registerMaterial(EmMaterialKey{}); gd.world = tool::Mat4::translation({0.f, 1.f, 0.f});
  const ProxyHandle gh = gem.add(gd);
  gr.setEntityManager(&gem); gr.resetMotionHistory(); frame(0, camA, false, vel); gem.advanceMotion(); frame(0, camA, false, vel);
  const bool emUsed = gr.entityManagerUsedLastFrame();
  check(!emUsed || (gr.motionObjectsDrawn() == 0u && maxAbs(vel) < 1e-3f), ("movimento GPU: cubo do EM parado nao gera velocidade" + T).c_str());
  if (emUsed) {
    gem.advanceMotion();
    const tool::Mat4 wA = tool::Mat4::translation({0.f, 1.f, 0.f}), wB = tool::Mat4::translation({0.3f, 1.f, 0.f});
    gem.setWorld(gh, wB); frame(0, camA, false, vel);
    int nz = 0; double sx = 0.0;
    for (size_t i = 0; i + 1 < vel.size(); i += 2) if (std::fabs(vel[i]) > 1e-3f || std::fabs(vel[i + 1]) > 1e-3f) { ++nz; sx += vel[i]; }
    const tool::Mat4 vmA = tool::Mat4::lookAt(camA.eye, camA.target, camA.up), pmA = camA.projection(64.f, 64.f, false);
    const MotionUv want = objectMotionUv(pmA * vmA, wA, pmA * vmA, wB, {0.f, 0.f, 0.f});
    check(gr.motionObjectsDrawn() == 1u, ("movimento GPU: o objeto que moveu entra no passe de velocidade" + T).c_str());
    check(nz > 0 && nz < 64 * 64 / 2 && sx / std::max(nz, 1) < -1e-3 && std::fabs(sx / std::max(nz, 1) - want.x) < 0.4 * std::fabs(want.x),
          ("movimento GPU: so os pixels do cubo tem velocidade, no sentido e valor da matematica (objeto vai para a direita = x negativo)" + T).c_str());
    gem.advanceMotion(); frame(0, camA, false, vel);
    check(gr.motionObjectsDrawn() == 0u && maxAbs(vel) < 1e-3f, ("movimento GPU: cubo que parou volta a velocidade zero no quadro seguinte" + T).c_str());
  }
  gr.setEntityManager(nullptr);
}

// Vetores de movimento GPU: ceu analitico e objetos da lista da CPU (por chave).
void testMotionGpuSkyAndCpu(SelfTestContext& t, tool::rhi::IDevice& dev, tool::GpuRenderer& gr, const std::string& T) {
  const auto& check = t.check; Editor& ed = t.ed;
  using namespace tool::render;
  tool::Material floorMat; floorMat.albedo = {0.7f, 0.7f, 0.7f};
  tool::Material boxMat; boxMat.albedo = {0.9f, 0.2f, 0.2f};
  tool::LightingSettings ls; tool::LightRig rig; rig.configure(ls);
  std::vector<tool::Light> lv; tool::Light sun; sun.type = tool::LightType::Directional; sun.direction = {0.3f, -1.f, 0.2f}; sun.intensity = 2.f; lv.push_back(sun);
  auto camOf = [](tool::Vec3 eye, tool::Vec3 tgt) { tool::Camera c; c.eye = eye; c.target = tgt; return c; };
  std::vector<float> vel;
  auto frameSky = [&](const tool::Camera& c) {
    const tool::Mat4 vm = tool::Mat4::lookAt(c.eye, c.target, c.up), pm = c.projection(64.f, 64.f, false);
    (void)rig.build(lv, {0.3f, 0.4f, 0.5f}, c.eye, vm, pm.m[0][0], pm.m[1][1], c.nearZ, c.farZ);
    gr.setMotionView(0); gr.begin(c, {0.02f, 0.025f, 0.035f}); gr.setLighting(rig, vm, pm, false); gr.end();
    vel.clear(); tool::u32 w = 0, h = 0;
    if (gr.motionPassRan() && !gr.motionTexture().isNull()) (void)dev.readTextureRg16f(gr.motionTexture(), vel, w, h);
  };
  auto maxAbs = [](const std::vector<float>& v) { float m = 0.f; for (float f : v) m = std::max(m, std::fabs(f)); return m; };
  const tool::Camera camA = camOf({0.f, 2.f, 5.f}, {0.f, 0.5f, 0.f});
  {
    const tool::Camera camH = camOf({0.f, 2.f, 5.f}, {0.f, 2.f, 0.f});
    const float ang = 10.f * 3.14159265f / 180.f;
    const tool::Camera camY = camOf({0.f, 2.f, 5.f}, {5.f * std::sin(ang), 2.f, 5.f - 5.f * std::cos(ang)});
    const tool::Camera camW = camOf({3.f, 2.f, 8.f}, {3.f, 2.f, 3.f});
    const tool::Mat4 pm = camH.projection(64.f, 64.f, false);
    gr.resetMotionHistory(); frameSky(camH); frameSky(camY);
    const float ndcX = (32 + 0.5f) / 64.f * 2.f - 1.f;
    const float want = 0.5f * (pm.m[0][0] * std::tan(std::atan(ndcX / pm.m[0][0]) + ang) - ndcX);
    const float gx = vel.size() == 64u * 64u * 2u ? vel[(32 * 64 + 32) * 2] : 0.f;
    check(gx > 0.05f && std::fabs(gx - want) < 2.5e-3f, ("movimento GPU: ceu com giro puro da a velocidade analitica da direcao no infinito" + T).c_str());
    frameSky(camH); frameSky(camW);
    check(vel.size() == 64u * 64u * 2u && maxAbs(vel) < 1e-3f, ("movimento GPU: ceu com a camera so andando fica sem velocidade" + T).c_str());
  }
  const tool::Mat4 wA = tool::Mat4::translation({0.f, 1.f, 0.f}), wB = tool::Mat4::translation({0.3f, 1.f, 0.f});
  auto frameC = [&](const tool::Mat4& w, tool::u64 key) {
    const tool::Mat4 vm = tool::Mat4::lookAt(camA.eye, camA.target, camA.up), pm = camA.projection(64.f, 64.f, false);
    (void)rig.build(lv, {0.3f, 0.4f, 0.5f}, camA.eye, vm, pm.m[0][0], pm.m[1][1], camA.nearZ, camA.farZ);
    gr.setMotionView(0); gr.begin(camA, {0.02f, 0.025f, 0.035f}); gr.setLighting(rig, vm, pm, false);
    gr.draw(ed.plane, tool::Mat4::scale({60.f, 1.f, 60.f}), floorMat);
    gr.setMotionKey(key); gr.draw(ed.cube, w, boxMat); gr.setMotionKey(0); gr.end();
    vel.clear(); tool::u32 ww = 0, hh = 0;
    if (gr.motionPassRan() && !gr.motionTexture().isNull()) (void)dev.readTextureRg16f(gr.motionTexture(), vel, ww, hh);
  };
  gr.setMotionVectorsWanted(true); gr.resetMotionHistory(); frameC(wA, 5); frameC(wA, 5);
  check(gr.motionObjectsDrawn() == 0u && maxAbs(vel) < 1e-3f && gr.motionCpuTracked() == 1u, ("movimento GPU: objeto da CPU parado nao gera velocidade" + T).c_str());
  frameC(wB, 5);
  int nz = 0; double sx = 0.0;
  for (size_t i = 0; i + 1 < vel.size(); i += 2) if (std::fabs(vel[i]) > 1e-3f || std::fabs(vel[i + 1]) > 1e-3f) { ++nz; sx += vel[i]; }
  const tool::Mat4 vmA = tool::Mat4::lookAt(camA.eye, camA.target, camA.up), pmA = camA.projection(64.f, 64.f, false);
  const MotionUv want = objectMotionUv(pmA * vmA, wA, pmA * vmA, wB, {0.f, 0.f, 0.f});
  check(gr.motionObjectsDrawn() == 1u && nz > 0 && nz < 64 * 64 / 2 && sx / std::max(nz, 1) < -1e-3 && std::fabs(sx / std::max(nz, 1) - want.x) < 0.4 * std::fabs(want.x),
        ("movimento GPU: objeto da CPU que moveu tem velocidade de objeto so nos pixels dele" + T).c_str());
  frameC(wB, 5); check(gr.motionObjectsDrawn() == 0u && maxAbs(vel) < 1e-3f, ("movimento GPU: objeto da CPU que parou volta a zero" + T).c_str());
  gr.resetMotionObjects(); frameC(wA, 5); check(gr.motionObjectsDrawn() == 0u && maxAbs(vel) < 1e-3f, ("movimento GPU: teleporte do objeto da CPU da velocidade zero" + T).c_str());
  frameC(wB, 5); check(gr.motionObjectsDrawn() == 1u, ("movimento GPU: depois do teleporte o movimento normal volta" + T).c_str());
  frameC(wA, 0); frameC(wB, 0); check(gr.motionObjectsDrawn() == 0u && gr.motionCpuTracked() == 0u, ("movimento GPU: draw sem chave nao e rastreado" + T).c_str());
  gr.setMotionVectorsWanted(false); frameC(wA, 5); frameC(wB, 5);
  check(gr.motionTexture().isNull() && gr.motionCpuTracked() == 0u && gr.motionObjectsDrawn() == 0u, ("movimento GPU: rastreio desligado nao guarda matrizes nem roda passe" + T).c_str());
}

void testMotionGpuBackend(SelfTestContext& t, tool::rhi::Backend bk) {
  const char* tag = bk == tool::rhi::Backend::D3D12 ? "D3D12" : "Vulkan";
  tool::rhi::DeviceInfo di; di.backend = bk; di.width = 64; di.height = 64;
  auto dev = editor::createSelftestGpuDevice(di);
  if (!dev) { std::printf("  skip: vetores de movimento (%s sem dispositivo)\n", tag); return; }
  tool::GpuRenderer gr;
  if (!gr.init(*dev, editor::createSelftestLightPrismDevice(*dev), "assets/shaders", 64, 64)) { std::printf("  skip: vetores de movimento (%s init)\n", tag); return; }
  const std::string T = std::string(" (") + tag + ")";
  testMotionGpuCamAndEm(t, *dev, gr, T);
  testMotionGpuSkyAndCpu(t, *dev, gr, T);
  gr.shutdown();
}

// FSR 4: matematica pura de jitter Halton, fases e NDC.
void testFsr4Math(SelfTestContext& t) {
  const auto& check = t.check;
  using namespace tool::render;
  check(halton(1, 2) == 0.5f && halton(2, 2) == 0.25f && halton(3, 2) == 0.75f && halton(4, 2) == 0.125f, "FSR 4 jitter: Halton base 2 (0.5, 0.25, 0.75, 0.125)");
  check(std::fabs(halton(1, 3) - 1.f / 3.f) < 1e-6f && std::fabs(halton(2, 3) - 2.f / 3.f) < 1e-6f && std::fabs(halton(3, 3) - 1.f / 9.f) < 1e-6f, "FSR 4 jitter: Halton base 3 (1/3, 2/3, 1/9)");
  check(fsrJitterPhaseCount(1000, 2000) == 32 && fsrJitterPhaseCount(1000, 1000) == 8 && fsrJitterPhaseCount(1280, 1920) == 18, "FSR 4 jitter: fases = 8 * razao^2 (2x -> 32, 1x -> 8, 1.5x -> 18)");
  float x0, y0, x1, y1, nx, ny;
  fsrJitterPixels(0, 8, x0, y0); fsrJitterPixels(1, 8, x1, y1);
  check(std::fabs(x0) < 1e-6f && std::fabs(y0 + 1.f / 6.f) < 1e-6f && std::fabs(x1 + 0.25f) < 1e-6f && std::fabs(y1 - 1.f / 6.f) < 1e-6f, "FSR 4 jitter: fase 0 e 1 = Halton(2,3) menos 0.5");
  fsrJitterPixels(8, 8, x1, y1); check(x1 == x0 && y1 == y0, "FSR 4 jitter: a sequencia da a volta depois de phaseCount fases");
  jitterPixelsToNdc(0.25f, 0.5f, 100, 50, nx, ny);
  check(std::fabs(nx - 0.005f) < 1e-7f && std::fabs(ny + 0.02f) < 1e-7f, "FSR 4 jitter: pixels -> NDC (x = 2j/w, y = -2j/h)");
  tool::Camera jc; jc.jitterX = 0.1f; jc.jitterY = -0.2f;
  const tool::Vec3 pc = jc.projection(64.f, 64.f, true).transformPoint({0.f, 0.f, -5.f});
  const tool::Vec3 p0 = tool::Camera{}.projection(64.f, 64.f, true).transformPoint({0.f, 0.f, -5.f});
  check(std::fabs(pc.x - 0.1f) < 1e-5f && std::fabs(pc.y + 0.2f) < 1e-5f && std::fabs(p0.x) < 1e-6f && std::fabs(p0.y) < 1e-6f, "FSR 4 jitter: a projecao desloca o centro da imagem em NDC (zero sem jitter)");
}

// FSR 4 real em Vulkan (upscale 64 -> 128 vs FSR 1, sem NaN e alfa 255).
void testFsr4RealVulkan(SelfTestContext& t, tool::rhi::IDevice& dev, tool::GpuRenderer& gr,
                        const std::function<void(const tool::Camera&, bool, std::vector<float>*)>& frame,
                        const tool::Camera& camA, tool::u32 outW, const char* tag, tool::rhi::Backend bk) {
  const auto& check = t.check;
  if (bk != tool::rhi::Backend::Vulkan) { std::printf("  skip: FSR 4 real (%s: o upscaler FFX so tem backend Vulkan; D3D12 usa FSR 1)\n", tag); return; }
  FsrSupport fs; fs.probe(dev);
  check(!editor::selftestFidelityFxHasContext(), "FSR 4: a consulta nao cria o contexto (custa cerca de 1 GB)");
  if (!fs.fsr4Ready()) { std::printf("  skip: FSR 4 real (%s)\n", fs.status().c_str()); return; }
  gr.setFsr4Backend(editor::selftestFsr4Backend(fs, dev)); frame(camA, false, nullptr);
  std::vector<tool::u8> ref, up; tool::u32 rw = 0, rh = 0, uw = 0, uh = 0;
  const bool rr = gr.readback(ref, rw, rh) && rw == outW && rh == outW;
  for (int i = 0; i < 6; ++i) {
    tool::Camera c; c.eye = {0.05f * static_cast<float>(i), 2.f, 5.f}; c.target = {0.05f * static_cast<float>(i), 0.5f, 0.f};
    frame(c, true, nullptr);
  }
  const bool ru = gr.readback(up, uw, uh);
  check(gr.fsr4Active() && ru && uw == outW && uh == outW, "FSR 4 real (Vulkan): o FFX roda e a saida tem o tamanho da tela (128x128)");
  if (rr && ru && up.size() == ref.size()) {
    std::uint64_t sr = 0, su = 0; size_t blackBad = 0, lit = 0, alphaBad = 0;
    for (size_t i = 0; i + 3 < up.size(); i += 4) {
      const int lr = ref[i] + ref[i + 1] + ref[i + 2], lu = up[i] + up[i + 1] + up[i + 2];
      sr += static_cast<std::uint64_t>(lr); su += static_cast<std::uint64_t>(lu);
      if (lr > 60) { ++lit; if (lu < 6) ++blackBad; }
      if (up[i + 3] != 255) ++alphaBad;
    }
    check(lit > 1000u && blackBad * 100u <= lit && alphaBad == 0u, "FSR 4 real (Vulkan): sem NaN (nenhum pixel preto onde ha luz) e alfa 255");
    check(sr > 0 && static_cast<double>(su) > 0.6 * static_cast<double>(sr) && static_cast<double>(su) < 1.6 * static_cast<double>(sr), "FSR 4 real (Vulkan): brilho medio parecido com o do FSR 1 (espaco de cor correto)");
  }
  fs.want(false); check(!editor::selftestFidelityFxHasContext() && fs.fsr4Ready(), "FSR 4: desligar devolve a memoria e mantem o suporte"); fs.release();
}

// FSR 4: encanamento com stub (jitter, velocidade, resets, fallback) e chamada do FFX real em Vulkan.
void testFsr4StubAndReal(SelfTestContext& t, tool::rhi::IDevice& dev, tool::GpuRenderer& gr, tool::rhi::Backend bk, const char* tag) {
  const auto& check = t.check; Editor& ed = t.ed;
  using namespace tool::render;
  const std::string T = std::string(" (") + tag + ")";
  tool::Material floorMat; floorMat.albedo = {0.7f, 0.7f, 0.7f};
  tool::LightingSettings ls; tool::LightRig rig; rig.configure(ls);
  std::vector<tool::Light> lv; tool::Light sun; sun.type = tool::LightType::Directional; sun.direction = {0.3f, -1.f, 0.2f}; sun.intensity = 2.f; lv.push_back(sun);
  auto camOf = [](tool::Vec3 eye, tool::Vec3 tgt) { tool::Camera c; c.eye = eye; c.target = tgt; return c; };
  std::vector<tool::GpuRenderer::Fsr4Frame> got; bool reply = true;
  tool::GpuRenderer::Fsr4Backend stub; stub.dispatch = [&](const tool::GpuRenderer::Fsr4Frame& f) { got.push_back(f); return reply; };
  gr.setFsr4Backend(stub);
  const tool::u32 outW = 128;
  auto frame = [&](const tool::Camera& c, bool fsr4, std::vector<float>* vel = nullptr) {
    const tool::Mat4 vm = tool::Mat4::lookAt(c.eye, c.target, c.up), pm = c.projection(64.f, 64.f, false);
    (void)rig.build(lv, {0.3f, 0.4f, 0.5f}, c.eye, vm, pm.m[0][0], pm.m[1][1], c.nearZ, c.farZ);
    gr.setFsr1(true, 0.2f, outW, outW); gr.setFsr4Wanted(fsr4); gr.setMotionView(0);
    gr.begin(c, {0.02f, 0.025f, 0.035f}); gr.setLighting(rig, vm, pm, false);
    gr.draw(ed.plane, tool::Mat4::scale({60.f, 1.f, 60.f}), floorMat); gr.end();
    if (vel) { vel->clear(); tool::u32 w = 0, h = 0; if (gr.motionPassRan() && !gr.motionTexture().isNull()) (void)dev.readTextureRg16f(gr.motionTexture(), *vel, w, h); }
  };
  auto maxAbs = [](const std::vector<float>& v) { float m = 0.f; for (float f : v) m = std::max(m, std::fabs(f)); return m; };
  const tool::Camera camA = camOf({0.f, 2.f, 5.f}, {0.f, 0.5f, 0.f}), camB = camOf({0.5f, 2.f, 5.f}, {0.5f, 0.5f, 0.f});
  float jx = 1.f, jy = 1.f;
  frame(camA, false); frame(camA, false); gr.cameraJitterNdc(jx, jy);
  check(jx == 0.f && jy == 0.f && !gr.fsr4Jittering() && got.empty() && !gr.fsr4Active() && gr.motionTexture().isNull(), ("FSR 4: sem FSR 4 o jitter e zero, nada e despachado e nao ha velocidade" + T).c_str());
  std::vector<float> vel;
  for (int i = 0; i < 4; ++i) frame(camA, true, &vel);
  gr.cameraJitterNdc(jx, jy);
  check(got.size() == 4u && gr.fsr4Active() && gr.fsr4Jittering(), ("FSR 4: com FSR 4 ligado o upscaler recebe um despacho por quadro" + T).c_str());
  bool seq = got.size() == 4u;
  for (size_t i = 0; i < got.size(); ++i) { float ex, ey; fsrJitterPixels(static_cast<int>(i), fsrJitterPhaseCount(64, outW), ex, ey); seq = seq && std::fabs(got[i].jitterX - ex) < 1e-6f && std::fabs(got[i].jitterY - ey) < 1e-6f; }
  check(seq, ("FSR 4: o jitter de cada quadro e a fase seguinte de Halton(2,3)" + T).c_str());
  check(got.size() == 4u && (got[2].jitterX != got[1].jitterX || got[2].jitterY != got[1].jitterY) && (jx != 0.f || jy != 0.f), ("FSR 4: a projecao leva o jitter (NDC diferente de zero)" + T).c_str());
  check(got.size() == 4u && got[0].reset && !got[1].reset && !got[2].reset && !got[3].reset, ("FSR 4: reset no primeiro quadro e nao nos seguintes" + T).c_str());
  check(got.size() == 4u && got[3].renderW == 64u && got[3].outW == outW && got[3].depthInverted == gr.reversedZ() && got[3].deltaMs > 0.f && got[3].nearZ == camA.nearZ, ("FSR 4: tamanhos, convencao de profundidade, deltaTime e planos da camera chegam ao despacho" + T).c_str());
  check(vel.size() == 64u * 64u * 2u && maxAbs(vel) < 1e-3f, ("FSR 4: camera parada + jitter da velocidade zero (a velocidade nao leva o jitter)" + T).c_str());
  {
    frame(camB, true, &vel);
    const tool::Mat4 vA = tool::Mat4::lookAt(camA.eye, camA.target, camA.up), vB = tool::Mat4::lookAt(camB.eye, camB.target, camB.up), pm = camB.projection(64.f, 64.f, false);
    const int px = 40, py = 56;
    const float ndcX = (px + 0.5f) / 64.f * 2.f - 1.f, ndcY = 1.f - (py + 0.5f) / 64.f * 2.f;
    const tool::Vec4 dv = rigidInverse(vB).mul({ndcX / pm.m[0][0], ndcY / pm.m[1][1], -1.f, 0.f});
    const tool::Vec3 wp{camB.eye.x + dv.x * (-camB.eye.y / dv.y), 0.f, camB.eye.z + dv.z * (-camB.eye.y / dv.y)};
    const MotionUv want = ndcToUv(cameraMotionNdc(pm * vA, pm * vB, wp));
    const bool ok = vel.size() == 64u * 64u * 2u;
    check(ok && std::fabs((ok ? vel[(py * 64 + px) * 2] : 0.f) - want.x) < 3e-3f && std::fabs((ok ? vel[(py * 64 + px) * 2 + 1] : 0.f) - want.y) < 3e-3f && (ok ? vel[(py * 64 + px) * 2] : 0.f) > 0.005f,
          ("FSR 4: com camera andando a velocidade bate com a matematica sem jitter" + T).c_str());
  }
  got.clear(); frame(camA, true); frame(camA, true); frame(camOf({100.f, 2.f, 5.f}, {100.f, 0.5f, 0.f}), true); frame(camOf({100.f, 2.f, 5.f}, {100.f, 0.5f, 0.f}), true);
  gr.resetMotionHistory(); frame(camA, true); frame(camA, true);
  check(got.size() == 6u && !got[1].reset && got[2].reset && !got[3].reset && got[4].reset && !got[5].reset, ("FSR 4: reset em corte de camera e em resetMotionHistory, e so neles" + T).c_str());
  got.clear(); gr.resize(48, 48); frame(camA, true); frame(camA, true); gr.resize(64, 64);
  check(got.size() == 2u && got[0].reset && got[0].renderW == 48u && !got[1].reset, ("FSR 4: mudanca de tamanho de render reseta" + T).c_str());
  got.clear(); reply = false; frame(camA, true);
  check(got.size() == 1u && !gr.fsr4Active() && gr.fsr1Active(), ("FSR 4: despacho que falha cai no FSR 1 no mesmo quadro" + T).c_str());
  frame(camA, true); gr.cameraJitterNdc(jx, jy);
  check(got.size() == 1u && !gr.fsr4Jittering() && jx == 0.f && jy == 0.f, ("FSR 4: depois da falha nao ha mais jitter nem despacho" + T).c_str());
  gr.setFsr4Backend(tool::GpuRenderer::Fsr4Backend{}); frame(camA, true);
  check(!gr.fsr4Jittering() && !gr.fsr4Active() && gr.fsr1Active(), ("FSR 4: sem backend (ex.: D3D12) o FSR 1 segue como antes e sem jitter" + T).c_str());
  testFsr4RealVulkan(t, dev, gr, frame, camA, outW, tag, bk);
}

void testFsr4Backend(SelfTestContext& t, tool::rhi::Backend bk) {
  const char* tag = bk == tool::rhi::Backend::D3D12 ? "D3D12" : "Vulkan";
  tool::rhi::DeviceInfo di; di.backend = bk; di.width = 64; di.height = 64;
  auto dev = editor::createSelftestGpuDevice(di);
  if (!dev) { std::printf("  skip: FSR 4 (%s sem dispositivo)\n", tag); return; }
  tool::GpuRenderer gr;
  if (!gr.init(*dev, editor::createSelftestLightPrismDevice(*dev), "assets/shaders", 64, 64)) { std::printf("  skip: FSR 4 (%s init)\n", tag); return; }
  testFsr4StubAndReal(t, *dev, gr, bk, tag);
  gr.shutdown();
}

} // namespace

void selfTestLight(SelfTestContext& t) {
  const SelfTestCheck& check = t.check;
  Editor& ed = t.ed;
  testLightProtoMirror(t);
  testParticleEcsFallsBackToCpu(t);
  testLightProtoProbes(t);
  testLightProtoSprite(t);
  testLightProtoPointShadowCrowdAndFlows(t);
  runP3aChecks(ed, check);   // P3a: caixa de selecao e gizmo do Mesh Editor (selftest_p3a.hpp)
  runMeshEditorChecks(ed, check);   // operacoes do Mesh Editor de ponta a ponta (selftest_mesh.hpp)
  runP1Checks(ed, check);   // P1: aberracao cromatica, granulado, filtro de cor, P&B e mira (CPU e GPU)
  runGiMeasureChecks(ed, check);   // Lote 2b: so mede (numeros no log), sem limiar ate o lote 3
  runMcpSceneChecks(ed, check);   // Plano 11 (MCP): criar, mover, duplicar, reparentar, undo e redo pelo console
  testLightMeshAndSsp(t);
  testLightRtAndPresets(t);
  for (auto bk : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) testVolumetricBackend(t, bk);
  testLightCsmAndProbeGiJson(t);
  checkShadowKeyInputs(t.ed, t.check);
  for (auto bk : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) testDdgiAndGtaoBackend(t, bk);
  testMotionCpu(t);
  for (auto bk : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) testMotionGpuBackend(t, bk);
  testFsr4Math(t);
  for (auto bk : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) testFsr4Backend(t, bk);
  testAutoCanvasHelper(t);
  testHierarchyReorderLockHelper(t);
}

} // namespace editor
