// Autoteste do editor (selftest.hpp), parte: sombras, sondas, luz volumetrica, vetores de movimento e FSR.
#include "selftest_context.hpp"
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
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "help_content.hpp"
#include "selftest_p1.hpp"
#include "selftest_gi_measure.hpp"
#include "selftest_mcp_scene.hpp"
#include "tool/render/motion_vectors.hpp"
#include <algorithm>

namespace editor {

void selfTestLight(SelfTestContext& t) {
  const SelfTestCheck& check = t.check;
  Editor& ed = t.ed;
  const fs::path& tmp = t.tmp;
  std::error_code& ec = t.ec;

  // ============================================================================
  // PROTOCOLO AUTOMATIZADO 1 â€” Idle, PointLight Shadow Seam & LightProbe
  // ============================================================================
  {
    // 1A. LightProbeComp + ProjectSettings::enableNarrative round-trip
    tool::Entity lp = ed.make("Light Probe Test");
    ed.scene.world().add<LightProbeComp>(lp, LightProbeComp{20.f, 1.5f, 128, true, false});
    const auto* lpc = ed.scene.world().get<LightProbeComp>(lp);
    check(lpc && lpc->radius == 20.f && lpc->resolution == 128,
          "protocolo 1: LightProbeComp attaches cleanly with radius/resolution");
    ed.destroy(lp);

    // 1A-3. Espelho planar (docs/planos/54): plano a partir da matriz, camera espelhada, lado da frente e raio do reflexo.
    {
      namespace mir = tool::render::mirror;
      tool::Mat4 world;                             // identidade, deslocada para x = 2: o plano passa por (2,0,0), normal +Y
      world.m[3][0] = 2.f;
      const mir::Plane pl = mir::planeOf(world);
      check(pl.point.x == 2.f && pl.normal.y == 1.f, "mirror: plane takes the object origin and its local Y as normal");
      const tool::Vec3 rp = mir::reflectPoint({3.f, 4.f, 5.f}, pl);   // plano y = 0: a reflexao troca o sinal de y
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
      // Verifica que espelho na cena NAO desliga o EntityManager na vista principal e que ParticleFxComp::useEcs simula/renderiza/serializa.
      {
        tool::Entity me = ed.makeMesh("MirrorFloorTest", 2, 0.f, 0.f, 0.f);
        ed.scene.world().add<PlanarMirrorComp>(me, PlanarMirrorComp{});
        tool::Entity boxOnFloor = ed.makeMesh("BoxOnMirrorTest", 0, 0.f, 0.f, 0.f);
        tool::Entity ecsFx = ed.make("EcsParticleTest");
        ParticleFxComp pfc{};
        pfc.useEcs = true;
        pfc.maxParticles = 256;
        pfc.fx.emitter.rate = 600.f;
        ed.scene.world().add<ParticleFxComp>(ecsFx, pfc);
        for (int s = 0; s < 4; ++s) ed.updateFx(1.f / 60.f);
        const auto fit = ed.fxRt.find(ecsFx.index);
        check(fit != ed.fxRt.end() && fit->second.usingEcs && ed.fxRuntimeAlive(fit->second) > 0,
              "particles_ecs: ParticleFxComp with useEcs=true spawns and simulates in Editor::fxEcsWorld");
        const tool::Json fxJson = saveEntity(ed.scene, ecsFx);
        const tool::Entity ecsFxLoaded = loadEntity(ed.scene, fxJson);
        const auto* loadedComp = ed.scene.world().get<ParticleFxComp>(ecsFxLoaded);
        check(loadedComp && loadedComp->useEcs, "particles_ecs: useEcs round-trips through entity JSON");
        tool::Camera mcamTest; mcamTest.eye = {0.f, 2.5f, 6.f}; mcamTest.target = {0.f, 0.5f, 0.f};
        ed.beginRenderStatsFrame();
        ed.renderView(mcamTest, 160, 96, false, Zone::GameRender, nullptr);
        ed.endRenderStatsFrame();
        if (ed.apiActive != 0 && ed.emWantedByUser() && ed.gpu.entityManagerSupported()) {
          check(ed.emLive_, "mirror: EntityManager stays active even when PlanarMirrorComp exists in scene");
        }
        ed.destroy(ecsFxLoaded);
        ed.destroy(ecsFx);
        ed.destroy(boxOnFloor);
        ed.destroy(me);
        ed.updateFx(1.f / 60.f);
      }
    }

    // 1A-2. Indirect Light Probe: radius e intensity sobrevivem a salvar e carregar a cena.
    {
      tool::Entity bp = ed.make("Indirect Light Probe Test");
      LightProbeComp bpc{};
      bpc.radius = 7.f; bpc.intensity = 2.5f; bpc.insideExposure = 1.5f; bpc.occlusionFade = 0.8f; bpc.shape = 1; bpc.boxHalf[0] = 4.f; bpc.boxHalf[2] = 9.f;
      ed.scene.world().add<LightProbeComp>(bp, bpc);
      tool::Entity bq = loadEntity(ed.scene, saveEntity(ed.scene, bp));
      const auto* q = ed.scene.world().get<LightProbeComp>(bq);
      check(q && q->radius == 7.f && q->intensity == 2.5f && q->insideExposure == 1.5f && q->occlusionFade == 0.8f && q->shape == 1 && q->boxHalf[2] == 9.f,
            "protocolo 1: Indirect Light Probe radius, intensity, inside exposure and occlusion fade survive save/load");
      ed.destroy(bq);
      ed.destroy(bp);
      // Forma da sonda: esfera de raio 2 e caixa de meias-medidas (4, 1, 3) - sinal certo dentro, na borda e fora.
      LightProbeComp sph; sph.shape = 0; sph.radius = 2.f;
      LightProbeComp box; box.shape = 1; box.boxHalf[0] = 4.f; box.boxHalf[1] = 1.f; box.boxHalf[2] = 3.f;
      const float in1[3] = {1.f, 0.f, 0.f}, edge[3] = {2.f, 0.f, 0.f}, out1[3] = {5.f, 0.f, 0.f}, corner[3] = {4.f, 1.f, 3.f}, bedge[3] = {4.f, 0.f, 0.f};
      check(probeSignedDistance(sph, in1) < 0.f && std::abs(probeSignedDistance(sph, edge)) < 1e-5f && probeSignedDistance(sph, out1) > 0.f,
            "light probe: sphere signed distance is negative inside, zero on the edge, positive outside");
      check(probeSignedDistance(box, in1) < 0.f && std::abs(probeSignedDistance(box, bedge)) < 1e-5f && probeSignedDistance(box, out1) > 0.f &&
            std::abs(probeSignedDistance(box, corner)) < 1e-5f,
            "light probe: box signed distance is negative inside, zero on the faces and corners, positive outside");
    }

    // 1B. Captura de sonda: uma face por quadro; em 10 quadros a sonda fica completa e o atlas recebe pixels (o pulso extra cobre
    // uma entrada antiga de sonda apagada, que so consome um passo).
    {
      tool::Entity pe = ed.make("Probe Capture Test");
      ed.scene.world().add<LightProbeComp>(pe, LightProbeComp{20.f, 1.f, 64, true, false});
      tool::Camera pc; pc.eye = {0.f, 1.f, 6.f}; pc.target = {0.f, 1.f, 0.f};
      for (int f = 0; f < 10; ++f) { ed.beginRenderStatsFrame(); ed.renderView(pc, 160, 96, false, Zone::GameRender, nullptr); ed.endRenderStatsFrame(); }
      bool complete = false, hasPixels = false;
      for (const auto& b : ed.probeBakes_) if (b.e == pe) { complete = b.complete; for (tool::u8 v : b.atlas) if (v) { hasPixels = true; break; } }
      check(complete, "probe capture: one face per frame completes all 6 faces of the probe atlas");
      check(hasPixels, "probe capture: the baked atlas holds rendered pixels");
      ed.destroy(pe);
    }

    // 1C. Sprite (escopo 6): SpriteRenderer desenha pelo MeshRenderer derivado (shape 10, quad no plano XY); o espelho vira
    // UV negativa, o pivo muda o quad, e o objeto volta igual pelo JSON (o MeshRenderer derivado nao e salvo).
    {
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
      // Folha 4 x 2 na celula 5 (coluna 1, linha 1), com espelho em X ligado: a UV cobre u 0.25..0.5 invertido e v 0.5..1.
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
      // Frame por alfa (A3): o retangulo (0.5, 0) a (1, 0.5) vale direto na UV; espelhado em X, o inicio vai para a borda direita.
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
      const tool::Json jsAlpha = saveEntity(ed.scene, sp);
      const tool::Entity backAlpha = loadEntity(ed.scene, jsAlpha);
      const SpriteRenderer* ba = sw.get<SpriteRenderer>(backAlpha);
      check(ba && ba->useUvRect && std::fabs(ba->uvRect[0] - 0.5f) < 1e-6f && std::fabs(ba->uvRect[3] - 0.5f) < 1e-6f,
            "escopo 7: o frame por alfa sobrevive ao JSON");
      ed.destroy(backAlpha);
      ed.destroy(back);
      ed.destroy(sp);
    }

    ProjectSettings ps;
    ps.projectName = "NarrativeOpt"; ps.enableNarrative = false;
    Project p; p.root = tmp / "proto1_proj";
    std::error_code pec; fs::create_directories(p.root, pec);
    ps.save(p);
    ProjectSettings ps2; ps2.load(p);
    check(!ps2.enableNarrative, "protocolo 1: ProjectSettings::enableNarrative=false survives project.json round-trip");

    // 1B. Verifica matematica do fix de costura do PointShadow (bias antes da escolha de face -> |nx|,|ny| <= 1)
    const tool::Vec3 lightPos{0.f, 2.5f, 0.f};
    const tool::Vec3 groundPt{2.495f, 0.f, 0.f}; // bem na borda |x - Lx| == Ly onde o quadrado branco aparecia!
    const tool::Vec3 normal{0.f, 1.f, 0.f};
    const float dist0 = tool::length(groundPt - lightPos);
    const tool::Vec3 pb = groundPt + normal * (0.01f + 4.25f * dist0 / 512.f * std::sqrt(1.f - (2.5f / dist0) * (2.5f / dist0)));   // faceVisibility com mapa de 512
    const tool::Vec3 d = pb - lightPos;
    const float ax = std::fabs(d.x), ay = std::fabs(d.y), az = std::fabs(d.z);
    // Com bias ANTES da face: ax (2.495) > ay (2.482), entao escolhe face +X (0) em vez de -Y (3) -> zero costura!
    check(ax >= ay && ax >= az, "protocolo 1: PointShadow bias-before-face eliminates white square seam on ground");
  }

  // ============================================================================
  // PROTOCOLO AUTOMATIZADO 2 â€” Estresse GPU-Driven (Terrain2 + Crowd) & Orcamento
  // ============================================================================
  {
    const auto t0 = std::chrono::steady_clock::now();
    runConsoleCommand(ed, "test crowd: 500");
    ed.flushProgressiveTests();
    const double crowdMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    check(crowdMs < 250.0, "protocolo 2: GPU crowd 500 spawn + sync completes within latency budget (<250ms)");
    runConsoleCommand(ed, "test crowd: 0");
    ed.flushProgressiveTests();
  }

  // ============================================================================
  // PROTOCOLO AUTOMATIZADO 3 â€” Narrative Code: 30 Fluxos Reais -> C++20 (6 Fases)
  // ============================================================================
  {
    const fs::path flowsDir = fs::path("assets") / "samples" / "narrative_flows";
    int totalFlows = 0, okFlows = 0;
    const auto t0 = std::chrono::steady_clock::now();
    if (fs::is_directory(flowsDir, ec)) {
      for (const auto& entry : fs::directory_iterator(flowsDir, ec)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".json") continue;
        ++totalFlows;
        std::ifstream f(entry.path(), std::ios::binary);
        std::stringstream ss; ss << f.rdbuf();
        auto parsed = tool::Json::parse(ss.str());
        if (!parsed) continue;
        const auto tr = editor::narrative_code::transpile(*parsed, entry.path().stem().string());
        const bool hasPhases = tr.ok &&
            tr.cppSource.find("FASE 1") != std::string::npos &&
            tr.cppSource.find("ToolScript_Start") != std::string::npos &&
            tr.cppSource.find("ToolScript_Update") != std::string::npos &&
            tr.cppSource.find("ToolScript_OnEvent") != std::string::npos &&
            tr.cppSource.find("ToolScript_Cleanup") != std::string::npos &&
            !tr.nodeLines.empty();
        if (hasPhases) ++okFlows;
      }
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  [protocolo 3] Narrative Code: %d/%d flows transpiled to 6-phase C++ in %.2f ms\n", okFlows, totalFlows, ms);
    check(totalFlows == 30 && okFlows == 30 && ms < 250.0,
          "protocolo 3: Narrative Code transpiles all 30 real-world JSON flows into valid 6-phase C++20 (<250ms)");
  }

  runP3aChecks(ed, check);   // P3a: caixa de selecao e gizmo do Mesh Editor (selftest_p3a.hpp)
  runMeshEditorChecks(ed, check);   // operacoes do Mesh Editor de ponta a ponta (selftest_mesh.hpp)
  runP1Checks(ed, check);   // P1: aberracao cromatica, granulado, filtro de cor, P&B e mira (CPU e GPU)
  runGiMeasureChecks(ed, check);   // Lote 2b: so mede (numeros no log), sem limiar ate o lote 3
  runMcpSceneChecks(ed, check);   // Plano 11 (MCP): criar, mover, duplicar, reparentar, undo e redo pelo console
  { // Escopo 19D: selecao de face inteira e contorno da area selecionada no Mesh Editor
    const tool::Mesh cube = tool::Mesh::cube(1.f);
    std::vector<int> triFace;
    const auto poly = editor::mesh_poly::fromMesh(cube, &triFace);
    std::vector<std::uint8_t> one(poly.f.size(), 0);
    one[0] = 1;
    const auto fmask = editor::mesh_poly::trisFromFaceSel(one, triFace);
    check(std::count(fmask.begin(), fmask.end(), std::uint8_t{1}) == 2, "mesh editor: one cube face covers its two triangles");
    const auto bEdges = editor::mesh_edit::selectionBoundaryEdges(cube, fmask);
    check(bEdges.size() == 4, "mesh editor: selectionBoundaryEdges returns 4 perimeter edges for a selected quad face");
  }
  { // SSP: Shader Graph node (evaluate + HLSL/GLSL + JSON) + MeshRenderer round-trip + packShaderInfo bit 21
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
    const auto res = editor::shader_graph::evaluate(sg, {0.5f, 0.5f, 0.f});
    check(res.albedo[0] > 0.f, "shader graph: SSP node evaluates non-zero color");
    const std::string hlsl = editor::shader_graph::generate(sg, true);
    const std::string glsl = editor::shader_graph::generate(sg, false);
    check(hlsl.find("lerp(") != std::string::npos, "shader graph: SSP HLSL codegen succeeds");
    check(glsl.find("mix(") != std::string::npos, "shader graph: SSP GLSL codegen succeeds");
    const auto sg2 = editor::shader_graph::fromJson(editor::shader_graph::toJson(sg));
    check(sg2.nodes.size() == sg.nodes.size() &&
          sg2.nodes[static_cast<std::size_t>(sspId)].op == editor::shader_graph::Op::Ssp,
          "shader graph: SSP JSON round-trip");

    const tool::Entity e1 = ed.make("ssp_test", true);
    MeshRenderer mr1;
    mr1.sspEnabled = true;
    ed.scene.world().add<MeshRenderer>(e1, mr1);
    SssLocalComp sl1;
    sl1.curve.enabled = true;
    sl1.curve.wrap = 0.72f;
    ed.scene.world().add<SssLocalComp>(e1, sl1);
    const tool::Entity e2 = loadEntity(ed.scene, saveEntity(ed.scene, e1));
    const auto* mr2 = ed.scene.world().get<MeshRenderer>(e2);
    const auto* sl2 = ed.scene.world().get<SssLocalComp>(e2);
    check(mr2 && mr2->sspEnabled, "MeshRenderer: sspEnabled JSON round-trip");
    check(sl2 && sl2->curve.enabled && std::abs(sl2->curve.wrap - 0.72f) < 1e-3f,
          "SssLocalComp: local SSP curve JSON round-trip");
    check(settings_model::kTabCount == 15 && settings_model::kTabRaytracing == 2 &&
              settings_model::kTabLight == 3 && settings_model::kTabShadows == 4 &&
              std::strcmp(settings_model::kTabNames[settings_model::kTabRaytracing], "Raytracing") == 0,
          "settings_model: 15 Settings categories, Raytracing right after Quality, then Light and Shadows");
    const float packed = tool::render::packShaderInfo(false, 0, 0.f, 0.f, 3u, true);
    const std::uint32_t bits = static_cast<std::uint32_t>(packed + 0.5f);
    check((bits & (1u << 21)) != 0u, "packShaderInfo: sspEnabled sets bit 21");
  }
  { // Ray Tracing: Light Prism RtLocalVisibility + LightingSettings RT options JSON round-trip
    std::vector<LightPrism::Rt::Triangle> tris;
    tris.push_back({{-1.f, 1.f, -1.f}, {1.f, 1.f, -1.f}, {1.f, 1.f, 1.f}});
    tris.push_back({{-1.f, 1.f, -1.f}, {1.f, 1.f, 1.f}, {-1.f, 1.f, 1.f}});
    LightPrism::Rt::Bvh bvh;
    bvh.Build(tris);
    const float blocked = LightPrism::Rt::RtLocalVisibility(bvh, {0.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 2.f, 0.f}, 5.f);
    const float clear = LightPrism::Rt::RtLocalVisibility(bvh, {0.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {3.f, 2.f, 0.f}, 10.f);
    check(blocked < 0.5f && clear > 0.5f, "LightPrism RT: RtLocalVisibility detects blocked vs clear local light");
    tool::LightingSettings ls;
    ls.rtBackend = 2; ls.rtLocalShadows = true; ls.rtShadowSoftness = 0.06f; ls.rtShadowSamples = 4;
    ls.rtLayerMask = (1ull << 0) | (1ull << 3);
    const auto ls2 = loadLightingSettings(saveLightingSettings(ls));
    check(ls2.rtBackend == 2 && ls2.rtLocalShadows && std::abs(ls2.rtShadowSoftness - 0.06f) < 1e-3f &&
              ls2.rtShadowSamples == 4 && ls2.rtLayerMask == ((1ull << 0) | (1ull << 3)),
          "LightingSettings: rtBackend, rtLocalShadows, rtShadowSoftness, rtShadowSamples and rtLayerMask JSON round-trip");
    {   // Presets de ray tracing (Settings > Raytracing): cada preset se reconhece depois de aplicado; Custom nao muda nada.
      bool recognized = true;
      for (int p = 0; p < ::editor::kRtPresetCustom; ++p) {
        tool::LightingSettings applied;
        ::editor::applyRaytracingPreset(p, applied);
        if (::editor::matchRaytracingPreset(applied) != p) recognized = false;
      }
      check(recognized, "RT presets: each preset is recognized after it is applied");
      tool::LightingSettings off, ultra;
      ::editor::applyRaytracingPreset(0, off);
      ::editor::applyRaytracingPreset(4, ultra);
      check(!off.rayTracing && ultra.rayTracing && ultra.rtReflections && ultra.rtShadowSamples == 8,
            "RT presets: Ultra Low turns ray tracing off; Ultra enables reflections and 8 shadow samples");
      tool::LightingSettings edited = ultra;
      edited.rtAoRadius = 0.7f;
      check(::editor::matchRaytracingPreset(edited) == ::editor::kRtPresetCustom, "RT presets: changing one value shows Custom");
      tool::LightingSettings custom = ultra;
      ::editor::applyRaytracingPreset(::editor::kRtPresetCustom, custom);
      check(custom.rtShadowSamples == 8 && custom.rtReflections, "RT presets: applying Custom keeps the current values");
    }
    {   // Luz volumetrica: JSON, projeto antigo com Tyndall e escolha global / propria.
      tool::LightingSettings tl;
      check(!tl.volumetric, "Volumetric: off by default");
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
      const auto* rl = ed.scene.world().get<LightComp>(lr);
      const auto* rw = ed.scene.world().get<LightWindowComp>(lr);
      check(rl && rl->light.volMode == tool::VolumetricMode::Custom && std::abs(rl->light.vol.distance - 4.f) < 1e-5f && std::abs(rl->light.vol.anisotropy + 0.2f) < 1e-5f &&
            std::abs(rl->light.volTint.y - 0.5f) < 1e-5f && std::abs(rl->light.outerAngle - 0.5f) < 1e-5f, "Volumetric: per-light beam and cone survive save/load");
      check(rw && std::abs(rw->width - 2.f) < 1e-5f && std::abs(rw->vol.distance - 7.f) < 1e-5f, "Volumetric: light window survives save/load");
      ed.scene.world().destroy(le); ed.scene.world().destroy(lr);
    }
    // Luz volumetrica na GPU: parede (plano x = 0) com uma fresta. A luz vem de x < 0, a camera olha ao longo da parede e o sol
    // esta fora da tela. Ar na frente da fresta claro; ar atras da parede macica igual ao da imagem sem o efeito.
    for (auto bk : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) {
      const std::string tag = bk == tool::rhi::Backend::D3D12 ? "D3D12" : "Vulkan";
      constexpr tool::u32 N = 128;
      tool::rhi::DeviceInfo di; di.backend = bk; di.width = N; di.height = N;
      auto dev = tool::rhi::createDiligentDevice(di);
      if (!dev) { std::printf("  skip: volumetrica (%s sem dispositivo)\n", tag.c_str()); continue; }
      tool::GpuRenderer gr;
      if (!gr.init(*dev, tool::rhi::createLightPrismDevice(*dev), "assets/shaders", N, N)) { std::printf("  skip: volumetrica (%s init)\n", tag.c_str()); continue; }
      const tool::Mesh cube = tool::Mesh::cube();
      tool::Camera cam; cam.eye = {3.f, 6.f, 9.f}; cam.target = {3.f, 3.5f, 0.f};   // fora do feixe: o raio ate "atras da parede" nao cruza a fresta
      const tool::Mat4 vm = tool::Mat4::lookAt(cam.eye, cam.target, cam.up);
      const tool::Mat4 pm = cam.projection(static_cast<float>(N), static_cast<float>(N), false);
      const tool::Mat4 vpm = pm * vm;
      std::vector<tool::u8> px; tool::u32 rw = 0, rh = 0;
      auto frame = [&](const tool::LightingSettings& ls, const std::vector<tool::Light>& lv, const std::vector<tool::LightWindow>& wins = {}) {
        tool::LightRig rig; rig.configure(ls); rig.setLightWindows(wins);
        (void)rig.build(lv, {0.01f, 0.01f, 0.01f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
        gr.begin(cam, {0.02f, 0.02f, 0.02f});
        gr.setLighting(rig, vm, pm, false);
        tool::Material m; m.castShadow = true;
        // Parede de 0,2 m com fresta entre y = 1,6 e y = 2,4 (centro y = 2), comprida em z para a luz nao dar a volta.
        gr.draw(cube, tool::Mat4::translation({0.f, -1.2f, 0.f}) * tool::Mat4::scale({0.2f, 5.6f, 200.f}), m);
        gr.draw(cube, tool::Mat4::translation({0.f, 5.2f, 0.f}) * tool::Mat4::scale({0.2f, 5.6f, 200.f}), m);
        gr.end();
        px.clear();
        return gr.readback(px, rw, rh);
      };
      // Brilho medio (R) de 5x5 pixels em volta do ponto `p` do mundo.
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
      if (!frame(off, {sun})) { std::printf("  skip: volumetrica (%s readback)\n", tag.c_str()); continue; }
      const float base = at(inBeam), baseA = at(shadeA), baseB = at(shadeB);
      check(!gr.volumetricActive(), ("Volumetric (" + tag + "): off = the pass does not run").c_str());
      frame(on, {sun});
      const float sIn = at(inBeam), sA = at(shadeA), sB = at(shadeB);
      std::printf("  volumetrica %s: sol fresta %.1f (base %.1f), atras da parede %.1f/%.1f (base %.1f/%.1f)\n", tag.c_str(), sIn, base, sA, sB, baseA, baseB);
      check(gr.volumetricActive() && sIn > base + 15.f, ("Volumetric (" + tag + "): sun off screen lights the air in front of the gap").c_str());
      check(std::abs(sA - baseA) <= 2.f && std::abs(sB - baseB) <= 2.f, ("Volumetric (" + tag + "): air behind the solid wall stays dark").c_str());

      // Com RT ligado (sombra do sol e locais por raio, GI por raio) o feixe tem que continuar: o usuario relatou que some.
      if (dev->supportsRayTracing()) {
        tool::LightingSettings onRt = on; onRt.rayTracing = true; onRt.rtShadows = true; onRt.rtLocalShadows = true;
        tool::LightingSettings offRt = off; offRt.rayTracing = true; offRt.rtShadows = true; offRt.rtLocalShadows = true;
        frame(offRt, {sun}); frame(offRt, {sun});   // 2 quadros: TLAS e pipelines de RT prontos
        const float rtBase = at(inBeam);
        const auto casc = [&] { const auto& st = gr.renderStats().shadowCache; return std::pair{st.csmCascadesSkipped, st.csmCascadesRendered}; };
        const auto rayOnly = casc();
        check(!gr.sunShadowPlan().cascades && rayOnly.first > 0 && rayOnly.second == 0, ("Volumetric (" + tag + "): ray-traced sun shadow turns the cascades off").c_str());
        frame(onRt, {sun}); frame(onRt, {sun});
        const float rtIn = at(inBeam), rtA = at(shadeA);
        check(gr.sunShadowPlan().cascades && casc().first == 0, ("Volumetric (" + tag + "): the sun beam keeps the cascades on").c_str());
        const bool sunRt = gr.sunShadowActive();   // prova que a sombra do sol saiu mesmo do raio (DXR) neste quadro
        std::printf("  volumetrica %s com RT: sol por raio %d, fresta %.1f (base RT %.1f, sem RT %.1f), atras da parede %.1f (base %.1f)\n", tag.c_str(), sunRt ? 1 : 0, rtIn, rtBase, sIn, rtA, baseA);
        check(sunRt, ("Volumetric (" + tag + "): the RT case really uses the ray-traced sun shadow").c_str());
        check(gr.volumetricActive() && rtIn > rtBase + 15.f, ("Volumetric (" + tag + "): sun beam still shows with ray-traced shadows on").c_str());
        check(std::abs(rtA - baseA) <= 2.f, ("Volumetric (" + tag + "): with RT the air behind the solid wall stays dark").c_str());
      }

      // Distancia do rastro do sol: com rastro de 1,5 m sobra so o ar perto da camera.
      tool::LightingSettings shortTrail = on; shortTrail.vol.distance = 1.5f;
      frame(shortTrail, {sun});
      check(at(inBeam) < sIn * 0.7f, ("Volumetric (" + tag + "): a shorter sun distance weakens the beam").c_str());

      // Modo por luz: Off ignora o global; Custom funciona com o global desligado.
      tool::Light sunOff = sun; sunOff.volMode = tool::VolumetricMode::Off;
      frame(on, {sunOff});
      check(!gr.volumetricActive() && std::abs(at(inBeam) - base) <= 1.f, ("Volumetric (" + tag + "): a light set to Off has no beam").c_str());
      tool::Light sunOwn = sun; sunOwn.volMode = tool::VolumetricMode::Custom; sunOwn.vol = on.vol;
      frame(off, {sunOwn});
      check(at(inBeam) > base + 15.f, ("Volumetric (" + tag + "): Custom works with the global effect off").c_str());

      // Spot e ponto do outro lado da parede: so a fresta deixa passar. Atras da camera o passe nao roda.
      for (auto type : {tool::LightType::Spot, tool::LightType::Point}) {
        const char* nm = type == tool::LightType::Spot ? "spot" : "point";
        tool::Light l; l.type = type; l.position = {-3.f, 2.f, 0.f}; l.direction = {1.f, 0.f, 0.f}; l.range = 12.f; l.intensity = 60.f; l.innerAngle = 0.6f; l.outerAngle = 0.8f; l.castShadow = true;
        tool::Light dark = l; dark.volMode = tool::VolumetricMode::Off;
        const tool::Vec3 p0{2.f, 2.f, 0.f}, p1{2.f, 5.f, 0.f};
        frame(on, {dark}); const float b0 = at(p0), b1 = at(p1);
        frame(on, {l}); const float l0 = at(p0), l1 = at(p1);
        std::printf("  volumetrica %s: %s fresta %.1f (base %.1f), atras da parede %.1f (base %.1f)\n", tag.c_str(), nm, l0, b0, l1, b1);
        check(l0 > b0 + 10.f, ("Volumetric (" + tag + "): " + nm + " beam comes through the gap").c_str());
        check(std::abs(l1 - b1) <= 2.f, ("Volumetric (" + tag + "): " + nm + " beam does not cross the wall").c_str());
        l.position = {3.f, 2.f, 30.f};
        frame(on, {l});
        check(!gr.volumetricActive(), ("Volumetric (" + tag + "): " + nm + " behind the camera does not run the pass").c_str());
      }

      // Janela de luz na fresta, com o global desligado: feixe de 3 m, depois nada.
      tool::LightWindow win; win.center = {0.f, 2.f, 0.f}; win.axisX = {0.f, 0.f, 1.f}; win.axisY = {0.f, 1.f, 0.f}; win.halfX = 3.f; win.halfY = 0.4f;
      win.params = {3.f, 0.2f, 0.f, 3.f};
      frame(off, {sun}); const float w0 = at({1.f, 2.f, 0.f}), e0 = at({4.5f, 2.f, 0.f});
      frame(off, {sun}, {win}); const float w1 = at({1.f, 2.f, 0.f}), e1 = at({4.5f, 2.f, 0.f});
      std::printf("  volumetrica %s: janela a 1 m %.1f (base %.1f), a 4,5 m %.1f (base %.1f)\n", tag.c_str(), w1, w0, e1, e0);
      check(w1 > w0 + 10.f, ("Volumetric (" + tag + "): light window makes a beam with the global effect off").c_str());
      check(std::abs(e1 - e0) <= 2.f, ("Volumetric (" + tag + "): the window beam ends at its length").c_str());
    }
    {   // Cache de sombra CSM por cascata: parado reaproveita tudo; camera andando refaz so o que mudou; casters novos refazem tudo.
      constexpr tool::u32 N = 128;
      tool::rhi::DeviceInfo di; di.backend = tool::rhi::Backend::D3D12; di.width = N; di.height = N;
      auto dev = tool::rhi::createDiligentDevice(di);
      tool::GpuRenderer gr;
      if (!dev || !gr.init(*dev, tool::rhi::createLightPrismDevice(*dev), "assets/shaders", N, N)) std::printf("  skip: cache CSM por cascata (sem dispositivo)\n");
      else {
        const tool::Mesh cube = tool::Mesh::cube();
        tool::Light sun; sun.type = tool::LightType::Directional; sun.direction = {0.3f, -1.f, 0.2f}; sun.intensity = 3.f; sun.castShadow = true;
        tool::LightingSettings ls;
        // Um quadro: devolve os contadores. cam/key/view escolhidos pelo teste.
        auto frame = [&](tool::Camera cam, std::uint64_t key, int view) {
          const tool::Mat4 vm = tool::Mat4::lookAt(cam.eye, cam.target, cam.up);
          const tool::Mat4 pm = cam.projection(static_cast<float>(N), static_cast<float>(N), false);
          tool::LightRig rig; rig.configure(ls);
          (void)rig.build({sun}, {0.01f, 0.01f, 0.01f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
          gr.begin(cam, {0.02f, 0.02f, 0.02f});
          gr.setLighting(rig, vm, pm, true, key, view);
          tool::Material m; m.castShadow = true;
          gr.draw(cube, tool::Mat4::translation({0.f, 0.f, 0.f}), m);
          gr.end();
          return gr.renderStats().shadowCache;
        };
        tool::Camera c0; c0.eye = {3.f, 6.f, 9.f}; c0.target = {0.f, 0.f, 0.f};
        const auto f1 = frame(c0, 7, 0);
        const auto f2 = frame(c0, 7, 0);
        check(f1.csmCascadesRendered > 0 && f1.csmCascadesReused == 0, "CSM cache: first frame renders every cascade");
        check(f2.csmCascadesRendered == 0 && f2.csmCascadesReused == f1.csmCascadesRendered && gr.shadowPassSkipped(), "CSM cache: static camera reuses every cascade");
        tool::Camera c1 = c0; c1.eye.z += 40.f; c1.target.z += 40.f;   // salto grande: as matrizes mudam
        const auto f3 = frame(c1, 7, 0);
        check(f3.csmCascadesRendered >= 1 && f3.csmCascadesRendered + f3.csmCascadesReused + f3.csmCascadesDeferred == f1.csmCascadesRendered,
              "CSM cache: moving camera accounts for every cascade (rendered + reused + deferred)");
        const auto f4 = frame(c1, 8, 0);
        check(f4.csmCascadesRendered == f1.csmCascadesRendered && f4.csmCascadesDeferred == 0, "CSM cache: a changed caster key renders every cascade, no deferral");
        // duas vistas alternando (Scene/Game): nunca adia, pois os alvos de sombra sao compartilhados
        const auto a = frame(c0, 8, 1); const auto b = frame(c1, 8, 0); const auto c = frame(c0, 8, 1);
        check(a.csmCascadesDeferred + b.csmCascadesDeferred + c.csmCascadesDeferred == 0, "CSM cache: no deferral when two views alternate");
      }
    }
    {   // GI por sondas: JSON e projeto antigo.
      tool::LightingSettings gl;
      gl.probeGi = true; gl.probeGiMinAmbient = 0.35f; gl.probeGiIntensity = 1.5f; gl.probeGiSpacing = 1.25f;
      const auto g2 = loadLightingSettings(saveLightingSettings(gl));
      check(g2.probeGi && std::abs(g2.probeGiMinAmbient - 0.35f) < 1e-5f && std::abs(g2.probeGiIntensity - 1.5f) < 1e-5f && std::abs(g2.probeGiSpacing - 1.25f) < 1e-5f, "Probe GI: settings survive the JSON round-trip");
      check(!loadLightingSettings(tool::Json::object()).probeGi, "Probe GI: a project saved before the effect keeps its look (off)");
    }
    // GI por sondas e GTAO na GPU. Cenas de caixas: a mesma lista vai para o desenho e para a thread das sondas.
    for (auto bk : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) {
      const std::string tag = bk == tool::rhi::Backend::D3D12 ? "D3D12" : "Vulkan";
      constexpr tool::u32 N = 128;
      tool::rhi::DeviceInfo di; di.backend = bk; di.width = N; di.height = N;
      auto dev = tool::rhi::createDiligentDevice(di);
      if (!dev) { std::printf("  skip: GI/GTAO (%s sem dispositivo)\n", tag.c_str()); continue; }
      tool::GpuRenderer gr;
      if (!gr.init(*dev, tool::rhi::createLightPrismDevice(*dev), "assets/shaders", N, N)) { std::printf("  skip: GI/GTAO (%s init)\n", tag.c_str()); continue; }
      check(gr.probeGiAvailable(), ("Probe GI (" + tag + "): pipelines compile").c_str());
      const tool::Mesh cube = tool::Mesh::cube();
      auto giCube = std::make_shared<tool::GiMesh>();
      for (const tool::Vec3& p : cube.pos) giCube->pos.push_back({p.x, p.y, p.z});
      giCube->idx = cube.idx; giCube->computeBox();
      struct Box { tool::Vec3 c, s, color; };
      const tool::Vec3 white{0.8f, 0.8f, 0.8f}, red{0.8f, 0.05f, 0.05f}, amb{0.4f, 0.4f, 0.4f};
      std::vector<tool::u8> px; tool::u32 rw = 0, rh = 0;
      tool::Camera cam; tool::Mat4 vpm;
      auto frame = [&](const std::vector<Box>& boxes, const tool::LightingSettings& ls, const std::vector<tool::Light>& lv, bool gi, float minAmbient = 0.f) {
        const tool::Mat4 vm = tool::Mat4::lookAt(cam.eye, cam.target, cam.up);
        const tool::Mat4 pm = cam.projection(static_cast<float>(N), static_cast<float>(N), false);
        vpm = pm * vm;
        if (gi) {
          tool::GiProbesDesc d; d.nx = d.nz = 10; d.ny = 6; d.spacing = 1.f;
          tool::GiProbes probes; probes.start(d);
          tool::GiLightState gl; gl.sky = {amb.x, amb.y, amb.z};
          for (const tool::Light& l : lv) if (l.type == tool::LightType::Directional) {
            const tool::Vec3 to = tool::normalize(l.direction) * -1.f;
            gl.sunToLight = {to.x, to.y, to.z}; gl.sunIrradiance = LightPrism::Vec3{l.color.x, l.color.y, l.color.z} * l.intensity;
          }
          std::vector<tool::GiInstance> inst;
          for (const Box& b : boxes) {
            tool::GiInstance i; i.mesh = giCube; i.mat = {b.s.x, 0, 0, b.c.x, 0, b.s.y, 0, b.c.y, 0, 0, b.s.z, b.c.z};
            i.albedo = {b.color.x, b.color.y, b.color.z}; inst.push_back(i);
          }
          probes.setView({0.f, 1.5f, 0.f}); probes.submitLight(std::move(gl)); probes.submitGeometry(std::move(inst));
          tool::GiPublished pub;
          for (int i = 0; i < 20000 && !probes.settled(); ++i) { probes.tryTake(pub); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
          check(probes.settled(), ("Probe GI (" + tag + "): the grid converges").c_str());
          gr.setProbeGi(true, 1.f, &pub, minAmbient);
        } else gr.setProbeGi(false, 1.f, nullptr);
        tool::LightRig rig; rig.configure(ls);
        (void)rig.build(lv, amb, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
        gr.begin(cam, {0.02f, 0.02f, 0.02f});
        gr.setLighting(rig, vm, pm, false);
        for (const Box& b : boxes) {
          tool::Material m; m.castShadow = true; m.albedo = b.color; m.roughness = 1.f;
          gr.draw(cube, tool::Mat4::translation(b.c) * tool::Mat4::scale(b.s), m);
        }
        gr.end();
        px.clear();
        return gr.readback(px, rw, rh);
      };
      // Media de 5x5 pixels do canal `ch` em volta do ponto do mundo.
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

      // Sala fechada: sem GI o ambiente ilumina tudo por igual; com GI a luz do ceu nao entra.
      const std::vector<Box> room = {floorB, {{0.f, 3.25f, 0.f}, {6.f, 0.5f, 6.f}, white}, {{-2.75f, 1.5f, 0.f}, {0.5f, 3.f, 6.f}, white}, {{2.75f, 1.5f, 0.f}, {0.5f, 3.f, 6.f}, white},
                                     {{0.f, 1.5f, -2.75f}, {6.f, 3.f, 0.5f}, white}, {{0.f, 1.5f, 2.75f}, {6.f, 3.f, 0.5f}, white}};
      cam.eye = {0.f, 1.6f, 2.2f}; cam.target = {0.f, 1.2f, -2.5f};
      const tool::Vec3 wall{0.f, 1.5f, -2.5f}, ground{0.f, 0.f, -1.5f};
      if (!frame(room, base, {}, false)) { std::printf("  skip: GI/GTAO (%s readback)\n", tag.c_str()); continue; }
      const float r0 = at(wall), r1 = at(ground);
      check(!gr.probeGiActive(), ("Probe GI (" + tag + "): off = the pass does not run").c_str());
      frame(room, base, {}, true);
      const float g0 = at(wall), g1 = at(ground);
      std::printf("  GI %s: sala fechada parede %.1f -> %.1f, chao %.1f -> %.1f\n", tag.c_str(), r0, g0, r1, g1);
      check(gr.probeGiActive() && r0 > 60.f && g0 < r0 * 0.4f && g1 < r1 * 0.4f, ("Probe GI (" + tag + "): sky light does not enter a closed room").c_str());
      frame(room, base, {}, true, 0.5f);
      const float gm = at(wall);
      std::printf("  GI %s: sala fechada com luz minima 0,5: %.1f\n", tag.c_str(), gm);
      check(gm > g0 + 10.f && gm < r0, ("Probe GI (" + tag + "): minimum ambient light keeps a closed room visible").c_str());
      tool::LightingSettings rt = base; rt.rayTracing = true; rt.rtGi = true;
      frame(room, rt, {}, false); const bool rtAlone = gr.rtGiActive();
      frame(room, rt, {}, true);
      std::printf("  GI %s: GI por raio sem sondas %d, com sondas %d\n", tag.c_str(), rtAlone ? 1 : 0, gr.rtGiActive() ? 1 : 0);
      check(gr.probeGiActive() && !gr.rtGiActive(), ("Probe GI (" + tag + "): ray-traced GI is not added on top of the probes").c_str());

      // Campo aberto: ligar o efeito nao muda a claridade.
      cam.eye = {0.f, 2.f, 4.f}; cam.target = {0.f, 0.f, 0.f};
      frame({floorB}, base, {}, false); const float o0 = at({0.f, 0.f, 0.f});
      frame({floorB}, base, {}, true);  const float o1 = at({0.f, 0.f, 0.f});
      std::printf("  GI %s: campo aberto %.1f -> %.1f\n", tag.c_str(), o0, o1);
      check(std::abs(o1 - o0) <= 6.f, ("Probe GI (" + tag + "): open ground keeps its brightness").c_str());

      // Parede vermelha ao sol: o chao branco perto dela fica avermelhado; sem GI ele e neutro.
      tool::Light sun; sun.type = tool::LightType::Directional; sun.direction = {-1.f, -0.6f, 0.f}; sun.intensity = 3.f; sun.castShadow = true;
      const std::vector<Box> redWall = {floorB, {{-2.25f, 2.f, 0.f}, {0.5f, 4.f, 8.f}, red}};
      const tool::Vec3 nearWall{-1.6f, 0.f, 0.f};
      frame(redWall, base, {sun}, false); const float n0 = at(nearWall, 0) - at(nearWall, 1);
      frame(redWall, base, {sun}, true);  const float n1 = at(nearWall, 0) - at(nearWall, 1);
      std::printf("  GI %s: vermelho a mais no chao perto da parede %.1f -> %.1f\n", tag.c_str(), n0, n1);
      check(std::abs(n0) <= 2.f && n1 > 5.f, ("Probe GI (" + tag + "): a sunlit red wall tints the floor").c_str());

      // O caminho em uso (DDGI na GPU) passa pelas mesmas cenas. Sem BVH da Light Prism: com raios por hardware ela nao e exigida.
      if (gr.ddgi().hardwareReady()) {
        auto ddgi = [&](const std::vector<Box>& boxes, const std::vector<tool::Light>& lv) {
          tool::GpuRenderer::Ddgi2Settings s;
          s.enabled = true; s.dualCascade = false; s.minAmbient = 0.f; s.spacingNear = 1.f; s.hysteresis = 0.8f;
          s.budget = 512; s.frameRays = tool::render::kDdgiMaxFrameRays;
          s.skyZenith = s.skyHorizon = s.skyGround = amb;
          s.focusPos = {0.f, 1.5f, 0.f}; s.hasFocusPos = true;
          for (const tool::Light& l : lv) { s.sunToLight = tool::normalize(l.direction) * -1.f; s.sunIrradiance = l.color * l.intensity; s.hasSun = true; }
          for (int i = 0; i < 80; ++i) { gr.setDdgi2Params(s); frame(boxes, base, lv, false); }
        };
        cam.eye = {0.f, 1.6f, 2.2f}; cam.target = {0.f, 1.2f, -2.5f};
        ddgi(room, {});
        const float d0 = at(wall), d1 = at(ground);
        std::printf("  DDGI %s: sala fechada parede %.1f -> %.1f, chao %.1f -> %.1f\n", tag.c_str(), r0, d0, r1, d1);
        check(gr.ddgi2Active() && !gr.ddgi2NeedsBvh(), ("DDGI (" + tag + "): hardware rays run without the software BVH").c_str());
        check(d0 < r0 * 0.4f && d1 < r1 * 0.4f, ("DDGI (" + tag + "): sky light does not enter a closed room").c_str());
        cam.eye = {0.f, 2.f, 4.f}; cam.target = {0.f, 0.f, 0.f};
        ddgi(redWall, {sun});
        const float d2 = at(nearWall, 0) - at(nearWall, 1);
        std::printf("  DDGI %s: vermelho a mais no chao perto da parede %.1f -> %.1f\n", tag.c_str(), n0, d2);
        check(d2 > 5.f, ("DDGI (" + tag + "): a sunlit red wall tints the floor").c_str());
        gr.setDdgi2Params({});
      }

      // GTAO: canto entre chao e parede escurece, chao aberto nao muda.
      tool::LightingSettings ao = base; ao.ssao = true;
      const std::vector<Box> corner = {floorB, {{0.f, 1.5f, -2.f}, {12.f, 3.f, 0.5f}, white}};
      const tool::Vec3 edge{0.f, 0.f, -1.65f}, open{0.f, 0.f, 1.5f};
      frame(corner, base, {}, false); const float p0 = at(open);
      frame(corner, ao, {}, false);   const float p1 = at(open);
      cam.eye = {0.f, 1.2f, -0.4f}; cam.target = edge;   // de perto: 5x5 pixels cobrem poucos centimetros do canto
      frame(corner, base, {}, false); const float c0 = at(edge);
      frame(corner, ao, {}, false);   const float c1 = at(edge);
      const std::vector<tool::u8> gtaoPx1 = px;
      std::printf("  GTAO %s: canto %.1f -> %.1f, chao aberto %.1f -> %.1f\n", tag.c_str(), c0, c1, p0, p1);
      check(gr.gtaoActive() && c1 < c0 * 0.9f, ("GTAO (" + tag + "): the corner darkens").c_str());
      check(std::abs(p1 - p0) <= 3.f, ("GTAO (" + tag + "): open floor is not occluded").c_str());

      // Q-186: o opaco reaproveita o depth do prepasso (AO ligado). Caixa vermelha na frente de uma verde maior: a frente nao
      // vaza o verde de tras e o verde aparece ao redor; a imagem com AO desligado (sem prepasso) tem as mesmas cores.
      {
        const Box front{{0.f, 1.f, 2.f}, {1.f, 1.f, 1.f}, red}, back{{0.f, 1.f, -1.f}, {3.f, 3.f, 3.f}, {0.05f, 0.8f, 0.05f}};
        const auto camKeep = cam;   // o SSAO abaixo mede o canto com a camera de perto do GTAO
        cam.eye = {0.f, 1.f, 6.f}; cam.target = {0.f, 1.f, 0.f};
        const tool::Vec3 onFront{0.f, 1.f, 2.5f}, onBack{1.2f, 1.f, 0.5f};
        frame({back, front}, ao, {}, false);
        const float fr = at(onFront, 0), fg = at(onFront, 1), br = at(onBack, 0), bg = at(onBack, 1);
        frame({back, front}, base, {}, false);
        const float fr0 = at(onFront, 0), bg0 = at(onBack, 1);
        std::printf("  Prepass depth %s: frente R %.1f G %.1f, fundo R %.1f G %.1f (sem AO: %.1f, %.1f)\n", tag.c_str(), fr, fg, br, bg, fr0, bg0);
        check(fr > fg * 4.f && bg > br * 4.f && std::abs(fr - fr0) <= 12.f && std::abs(bg - bg0) <= 12.f,
              ("Prepass depth (" + tag + "): opaque pass keeps the front object in front with AO on").c_str());
        cam = camKeep;
      }

      // SSAO escolhido: gtaoActive() falso, canto escurece em relacao a AO desligada, e voltar para GTAO devolve a mesma imagem.
      tool::LightingSettings ssaoCfg = ao; ssaoCfg.aoMethod = 1;
      frame(corner, ssaoCfg, {}, false); const float cSsao = at(edge);
      std::printf("  SSAO %s: canto %.1f -> %.1f\n", tag.c_str(), c0, cSsao);
      check(!gr.gtaoActive() && cSsao < c0 * 0.95f, ("SSAO (" + tag + "): active without GTAO and the corner darkens").c_str());
      frame(corner, ao, {}, false);
      double aoDiffSum = 0.0; std::size_t aoDiffCnt = 0;
      for (std::size_t i = 0; i + 3 < px.size() && i + 3 < gtaoPx1.size(); i += 4)
        for (int ch = 0; ch < 3; ++ch) { aoDiffSum += std::abs(int(px[i + ch]) - int(gtaoPx1[i + ch])); ++aoDiffCnt; }
      const double aoMeanDiff = aoDiffCnt ? aoDiffSum / static_cast<double>(aoDiffCnt) : 255.0;
      check(gr.gtaoActive() && px.size() == gtaoPx1.size() && aoMeanDiff <= 1.0, ("GTAO (" + tag + "): switching back from SSAO restores the same image").c_str());
    }
    // Vetores de movimento (docs/planos/motion_vectors.md, passos 2 a 5): EM, historia por vista e o passe de velocidade na GPU.
    {
      using namespace tool::render;
      auto same34 = [](const Mat34& a, const Mat34& b) { return a == b; };
      // Entity Manager (CPU): matriz anterior quadro a quadro, teleporte, remove por swap e liga/desliga.
      EntityManager em;
      const EmMeshId mid = em.registerMesh(ed.cube);
      const EmMaterialId matId = em.registerMaterial(EmMaterialKey{});
      EntityManager::ProxyDesc pd; pd.mesh = mid; pd.material = matId; pd.world = tool::Mat4::identity();
      const ProxyHandle h1 = em.add(pd);
      em.setWorld(h1, tool::Mat4::translation({1.f, 0.f, 0.f}));   // com o rastreio desligado nada e guardado
      check(!em.motionTracking() && !em.movedThisFrame(0) && same34(em.prevWorldAt(0), em.worldAt(0)), "movimento EM: rastreio desligado por padrao (sem memoria extra, anterior = atual)");
      em.setMotionTracking(true);
      em.advanceMotion();
      const Mat34 w0 = em.worldAt(0);
      em.setWorld(h1, tool::Mat4::translation({2.f, 0.f, 0.f}));
      const Mat34 w1 = em.worldAt(0);
      check(em.movedThisFrame(0) && same34(em.prevWorldAt(0), w0) && !(w1 == w0), "movimento EM: ao mover, a matriz anterior e a de antes e o objeto conta como em movimento");
      em.setWorld(h1, tool::Mat4::translation({3.f, 0.f, 0.f}));
      check(same34(em.prevWorldAt(0), w0), "movimento EM: duas mudancas no mesmo quadro mantem o anterior do inicio do quadro");
      em.advanceMotion();
      check(!em.movedThisFrame(0) && same34(em.prevWorldAt(0), em.worldAt(0)) && em.movedList().empty(), "movimento EM: no quadro seguinte sem mover, anterior = atual (velocidade de objeto zero)");
      em.advanceMotion();
      em.setWorld34(h1, toMat34(tool::Mat4::translation({500.f, 0.f, 0.f})), true);
      check(!em.movedThisFrame(0) && same34(em.prevWorldAt(0), em.worldAt(0)), "movimento EM: teleporte nao e movimento (anterior = atual)");
      const ProxyHandle h2 = em.add(pd);
      check(!em.movedThisFrame(1) && same34(em.prevWorldAt(1), em.worldAt(1)), "movimento EM: objeto novo comeca parado (anterior = atual)");
      em.advanceMotion();
      const Mat34 b0 = em.worldAt(1);
      em.setWorld(h2, tool::Mat4::translation({0.f, 5.f, 0.f}));
      em.remove(h1);   // h2 vem do fim para o indice 0 e leva a memoria de movimento junto
      check(em.size() == 1 && em.movedThisFrame(0) && same34(em.prevWorldAt(0), b0) && !em.movedList().empty(), "movimento EM: remove por swap preserva a matriz anterior do proxy que mudou de indice");
      em.setMotionTracking(false);
      check(!em.motionTracking() && !em.movedThisFrame(0), "movimento EM: desligar o rastreio libera a memoria e zera o estado");

      // GPU: velocidade da camera, historia por vista e passe dos objetos. Cena: chao grande (legado) ou 1 cubo pelo EM.
      for (auto bk : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) {
        const char* tag = bk == tool::rhi::Backend::D3D12 ? "D3D12" : "Vulkan";
        tool::rhi::DeviceInfo di; di.backend = bk; di.width = 64; di.height = 64;
        auto dev = tool::rhi::createDiligentDevice(di);
        if (!dev) { std::printf("  skip: vetores de movimento (%s sem dispositivo)\n", tag); continue; }
        tool::GpuRenderer gr;
        if (!gr.init(*dev, tool::rhi::createLightPrismDevice(*dev), "assets/shaders", 64, 64)) { std::printf("  skip: vetores de movimento (%s init)\n", tag); continue; }
        const std::string T = std::string(" (") + tag + ")";
        tool::Material floorMat; floorMat.albedo = {0.7f, 0.7f, 0.7f};
        tool::LightingSettings ls; tool::LightRig rig; rig.configure(ls);
        std::vector<tool::Light> lv; tool::Light sun; sun.type = tool::LightType::Directional; sun.direction = {0.3f, -1.f, 0.2f}; sun.intensity = 2.f; lv.push_back(sun);
        auto camOf = [](tool::Vec3 eye, tool::Vec3 tgt) { tool::Camera c; c.eye = eye; c.target = tgt; return c; };
        // Um quadro de `vi`; floor = chao legado. Devolve a velocidade lida da GPU (vazia se o passe nao rodou).
        auto frame = [&](int vi, const tool::Camera& c, bool floor, std::vector<float>& vel) {
          const tool::Mat4 vm = tool::Mat4::lookAt(c.eye, c.target, c.up), pm = c.projection(64.f, 64.f, false);
          (void)rig.build(lv, {0.3f, 0.4f, 0.5f}, c.eye, vm, pm.m[0][0], pm.m[1][1], c.nearZ, c.farZ);
          gr.setMotionView(vi);
          gr.begin(c, {0.02f, 0.025f, 0.035f});
          gr.setLighting(rig, vm, pm, false);
          if (floor) gr.draw(ed.plane, tool::Mat4::scale({60.f, 1.f, 60.f}), floorMat);
          gr.end();
          vel.clear();
          tool::u32 w = 0, h = 0;
          if (gr.motionPassRan() && !gr.motionTexture().isNull()) (void)dev->readTextureRg16f(gr.motionTexture(), vel, w, h);
        };
        auto maxAbs = [](const std::vector<float>& v) { float m = 0.f; for (float f : v) m = std::max(m, std::fabs(f)); return m; };
        std::vector<float> vel;
        const tool::Camera camA = camOf({0.f, 2.f, 5.f}, {0.f, 0.5f, 0.f});
        // (1) flag desligado: nada criado, nenhum passe.
        frame(0, camA, true, vel);
        check(gr.motionTexture().isNull() && !gr.motionPassRan() && vel.empty(), ("movimento GPU: flag desligado nao cria alvo nem roda passe" + T).c_str());
        gr.setMotionVectorsWanted(true);
        // (2) camera e cena paradas.
        frame(0, camA, true, vel);
        check(gr.motionPassRan() && vel.size() == 64u * 64u * 2u, ("movimento GPU: flag ligado cria o alvo RG16F e roda o passe" + T).c_str());
        frame(0, camA, true, vel);
        check(vel.size() == 64u * 64u * 2u && maxAbs(vel) < 1e-3f, ("movimento GPU: camera e cena paradas dao velocidade zero" + T).c_str());
        // (3) camera anda 0.5 m para a direita (olho e alvo juntos: sem giro). Pixel do chao comparado com a matematica em C++.
        const tool::Camera camB = camOf({0.5f, 2.f, 5.f}, {0.5f, 0.5f, 0.f});
        frame(0, camB, true, vel);
        {
          const tool::Mat4 vA = tool::Mat4::lookAt(camA.eye, camA.target, camA.up), vB = tool::Mat4::lookAt(camB.eye, camB.target, camB.up);
          const tool::Mat4 pm = camB.projection(64.f, 64.f, false);
          const tool::Mat4 vpA = pm * vA, vpB = pm * vB;
          const int px = 40, py = 56;
          const float ndcX = (px + 0.5f) / 64.f * 2.f - 1.f, ndcY = 1.f - (py + 0.5f) / 64.f * 2.f;
          const tool::Vec4 dv = rigidInverse(vB).mul({ndcX / pm.m[0][0], ndcY / pm.m[1][1], -1.f, 0.f});   // direcao do raio no mundo
          const float t = -camB.eye.y / dv.y;
          const tool::Vec3 wp{camB.eye.x + dv.x * t, 0.f, camB.eye.z + dv.z * t};   // ponto do chao no pixel
          const MotionUv want = ndcToUv(cameraMotionNdc(vpA, vpB, wp));
          const float gx = vel.size() == 64u * 64u * 2u ? vel[(py * 64 + px) * 2] : 0.f, gy = vel.size() == 64u * 64u * 2u ? vel[(py * 64 + px) * 2 + 1] : 0.f;
          check(gx > 0.005f, ("movimento GPU: camera para a direita da velocidade x positiva (anterior - atual)" + T).c_str());
          check(std::fabs(gx - want.x) < 2.5e-3f && std::fabs(gy - want.y) < 2.5e-3f, ("movimento GPU: velocidade de camera bate com a matematica em C++ (valor e eixo y)" + T).c_str());
          // Espelho em C++ do shader (reconstrucao pela distancia de view) tambem bate com a matematica direta.
          const tool::Vec4 vw = vB.mul({wp.x, wp.y, wp.z, 1.f});
          const MotionUv mir = cameraMotionFromDepth(vpA, rigidInverse(vB), pm.m[0][0], pm.m[1][1], ndcX, ndcY, -vw.z);
          check(std::fabs(mir.x - want.x) < 1e-4f && std::fabs(mir.y - want.y) < 1e-4f, "movimento: espelho do shader (distancia de view -> mundo -> anterior) bate com a reprojecao direta");
        }
        // (4) historia por vista: Scene (0) e Game (1) tem cameras diferentes e nao se misturam.
        const tool::Camera camG = camOf({3.f, 2.f, 5.f}, {3.f, 0.5f, 0.f});
        gr.resetMotionHistory();
        frame(0, camA, true, vel); frame(1, camG, true, vel);
        frame(0, camA, true, vel);
        const float sceneStill = maxAbs(vel);
        frame(1, camG, true, vel);
        const float gameStill = maxAbs(vel);
        check(sceneStill < 1e-3f && gameStill < 1e-3f, ("movimento GPU: Scene e Game guardam historias separadas (cada uma parada da velocidade zero)" + T).c_str());
        // Reset: depois de resetMotionHistory o quadro seguinte e zero mesmo com a camera em outro lugar.
        frame(0, camA, true, vel); gr.resetMotionHistory(); frame(0, camB, true, vel);
        check(maxAbs(vel) < 1e-3f, ("movimento GPU: reset da historia zera a velocidade no quadro seguinte" + T).c_str());
        // Salto grande de camera (corte): sem velocidade lixo.
        frame(0, camA, true, vel); frame(0, camOf({100.f, 2.f, 5.f}, {100.f, 0.5f, 0.f}), true, vel);
        check(maxAbs(vel) < 1e-3f, ("movimento GPU: salto grande de camera reseta a historia" + T).c_str());
        // Tamanho do alvo muda: historia da vista zera (sem velocidade lixo no primeiro quadro novo).
        frame(0, camA, true, vel);
        gr.resize(48, 48);
        frame(0, camB, true, vel);   // viewport muda, camera tambem: o primeiro quadro do tamanho novo nao tem anterior
        check(vel.size() == 48u * 48u * 2u && maxAbs(vel) < 1e-3f, ("movimento GPU: mudanca de tamanho do alvo reseta a historia" + T).c_str());
        gr.resize(64, 64);
        // (5) Objetos do EM: cubo parado = zero; cubo que se move = velocidade so nele, sentido certo.
        EntityManager gem;
        const EmMeshId gm = gem.registerMesh(ed.cube);
        EntityManager::ProxyDesc gd; gd.mesh = gm; gd.material = gem.registerMaterial(EmMaterialKey{}); gd.world = tool::Mat4::translation({0.f, 1.f, 0.f});
        const ProxyHandle gh = gem.add(gd);
        gr.setEntityManager(&gem);
        gr.resetMotionHistory();
        frame(0, camA, false, vel);                        // liga o rastreio (o primeiro quadro nao tem anterior)
        gem.advanceMotion(); frame(0, camA, false, vel);
        const bool emUsed = gr.entityManagerUsedLastFrame();
        check(!emUsed || (gr.motionObjectsDrawn() == 0u && maxAbs(vel) < 1e-3f), ("movimento GPU: cubo do EM parado nao gera velocidade" + T).c_str());
        if (emUsed) {
          gem.advanceMotion();
          const tool::Mat4 wA = tool::Mat4::translation({0.f, 1.f, 0.f}), wB = tool::Mat4::translation({0.3f, 1.f, 0.f});
          gem.setWorld(gh, wB);
          frame(0, camA, false, vel);
          int nz = 0; double sx = 0.0;
          for (size_t i = 0; i + 1 < vel.size(); i += 2) if (std::fabs(vel[i]) > 1e-3f || std::fabs(vel[i + 1]) > 1e-3f) { ++nz; sx += vel[i]; }
          const tool::Mat4 vmA = tool::Mat4::lookAt(camA.eye, camA.target, camA.up), pmA = camA.projection(64.f, 64.f, false);
          const MotionUv want = objectMotionUv(pmA * vmA, wA, pmA * vmA, wB, {0.f, 0.f, 0.f});
          check(gr.motionObjectsDrawn() == 1u, ("movimento GPU: o objeto que moveu entra no passe de velocidade" + T).c_str());
          check(nz > 0 && nz < 64 * 64 / 2 && sx / std::max(nz, 1) < -1e-3 && std::fabs(sx / std::max(nz, 1) - want.x) < 0.4 * std::fabs(want.x),
                ("movimento GPU: so os pixels do cubo tem velocidade, no sentido e valor da matematica (objeto vai para a direita = x negativo)" + T).c_str());
          gem.advanceMotion();
          frame(0, camA, false, vel);
          check(gr.motionObjectsDrawn() == 0u && maxAbs(vel) < 1e-3f, ("movimento GPU: cubo que parou volta a velocidade zero no quadro seguinte" + T).c_str());
        }
        gr.setEntityManager(nullptr);
        // (6) Ceu (sem geometria): giro puro da camera da a velocidade analitica da direcao no infinito; andar sem girar da zero.
        {
          const tool::Camera camH = camOf({0.f, 2.f, 5.f}, {0.f, 2.f, 0.f});                       // horizontal, olha para -Z
          const float ang = 10.f * 3.14159265f / 180.f;
          const tool::Camera camY = camOf({0.f, 2.f, 5.f}, {5.f * std::sin(ang), 2.f, 5.f - 5.f * std::cos(ang)});   // mesmo olho, girou 10 graus
          const tool::Camera camW = camOf({3.f, 2.f, 8.f}, {3.f, 2.f, 3.f});                       // so andou
          const tool::Mat4 pm = camH.projection(64.f, 64.f, false);
          gr.resetMotionHistory();
          frame(0, camH, false, vel); frame(0, camY, false, vel);
          const int px = 32, py = 32;
          const float ndcX = (px + 0.5f) / 64.f * 2.f - 1.f;
          const float want = 0.5f * (pm.m[0][0] * std::tan(std::atan(ndcX / pm.m[0][0]) + ang) - ndcX);   // uv.x = (prevNdc - curNdc) / 2
          const float gx = vel.size() == 64u * 64u * 2u ? vel[(py * 64 + px) * 2] : 0.f;
          check(gx > 0.05f && std::fabs(gx - want) < 2.5e-3f, ("movimento GPU: ceu com giro puro da a velocidade analitica da direcao no infinito" + T).c_str());
          frame(0, camH, false, vel); frame(0, camW, false, vel);
          check(vel.size() == 64u * 64u * 2u && maxAbs(vel) < 1e-3f, ("movimento GPU: ceu com a camera so andando fica sem velocidade" + T).c_str());
        }
        // (7) Objeto da lista da CPU (fora do EM: selecionado, translucido, emissivo, partes): ganha velocidade de objeto pela chave.
        {
          const tool::Mat4 wA = tool::Mat4::translation({0.f, 1.f, 0.f}), wB = tool::Mat4::translation({0.3f, 1.f, 0.f});
          tool::Material boxMat; boxMat.albedo = {0.9f, 0.2f, 0.2f};
          auto frameC = [&](const tool::Mat4& w, tool::u64 key) {
            const tool::Mat4 vm = tool::Mat4::lookAt(camA.eye, camA.target, camA.up), pm = camA.projection(64.f, 64.f, false);
            (void)rig.build(lv, {0.3f, 0.4f, 0.5f}, camA.eye, vm, pm.m[0][0], pm.m[1][1], camA.nearZ, camA.farZ);
            gr.setMotionView(0);
            gr.begin(camA, {0.02f, 0.025f, 0.035f});
            gr.setLighting(rig, vm, pm, false);
            gr.draw(ed.plane, tool::Mat4::scale({60.f, 1.f, 60.f}), floorMat);
            gr.setMotionKey(key); gr.draw(ed.cube, w, boxMat); gr.setMotionKey(0);
            gr.end();
            vel.clear();
            tool::u32 ww = 0, hh = 0;
            if (gr.motionPassRan() && !gr.motionTexture().isNull()) (void)dev->readTextureRg16f(gr.motionTexture(), vel, ww, hh);
          };
          gr.setMotionVectorsWanted(true);
          gr.resetMotionHistory();
          frameC(wA, 5); frameC(wA, 5);
          check(gr.motionObjectsDrawn() == 0u && maxAbs(vel) < 1e-3f && gr.motionCpuTracked() == 1u, ("movimento GPU: objeto da CPU parado nao gera velocidade" + T).c_str());
          frameC(wB, 5);
          int nz = 0; double sx = 0.0;
          for (size_t i = 0; i + 1 < vel.size(); i += 2) if (std::fabs(vel[i]) > 1e-3f || std::fabs(vel[i + 1]) > 1e-3f) { ++nz; sx += vel[i]; }
          const tool::Mat4 vmA = tool::Mat4::lookAt(camA.eye, camA.target, camA.up), pmA = camA.projection(64.f, 64.f, false);
          const MotionUv want = objectMotionUv(pmA * vmA, wA, pmA * vmA, wB, {0.f, 0.f, 0.f});
          check(gr.motionObjectsDrawn() == 1u && nz > 0 && nz < 64 * 64 / 2 && sx / std::max(nz, 1) < -1e-3 && std::fabs(sx / std::max(nz, 1) - want.x) < 0.4 * std::fabs(want.x),
                ("movimento GPU: objeto da CPU que moveu tem velocidade de objeto so nos pixels dele" + T).c_str());
          frameC(wB, 5);
          check(gr.motionObjectsDrawn() == 0u && maxAbs(vel) < 1e-3f, ("movimento GPU: objeto da CPU que parou volta a zero" + T).c_str());
          // Teleporte: o salto vira zero de velocidade (sem rastro longo), e o quadro seguinte ja volta ao normal.
          gr.resetMotionObjects();
          frameC(wA, 5);
          check(gr.motionObjectsDrawn() == 0u && maxAbs(vel) < 1e-3f, ("movimento GPU: teleporte do objeto da CPU da velocidade zero" + T).c_str());
          frameC(wB, 5);
          check(gr.motionObjectsDrawn() == 1u, ("movimento GPU: depois do teleporte o movimento normal volta" + T).c_str());
          // Sem chave (draw comum) nada e rastreado; com o rastreio desligado nenhuma memoria e guardada.
          frameC(wA, 0); frameC(wB, 0);
          check(gr.motionObjectsDrawn() == 0u && gr.motionCpuTracked() == 0u, ("movimento GPU: draw sem chave nao e rastreado" + T).c_str());
          gr.setMotionVectorsWanted(false);
          frameC(wA, 5); frameC(wB, 5);
          check(gr.motionTexture().isNull() && gr.motionCpuTracked() == 0u && gr.motionObjectsDrawn() == 0u, ("movimento GPU: rastreio desligado nao guarda matrizes nem roda passe" + T).c_str());
        }
        gr.shutdown();
      }
    }
    // FSR 4 (docs/planos/motion_vectors.md, passo 6b): jitter Halton, velocidade sem jitter, reset em corte e (se houver) o upscaler FFX real.
    {
      using namespace tool::render;
      // Matematica pura: Halton com valores conhecidos, fases e conversao para NDC.
      check(halton(1, 2) == 0.5f && halton(2, 2) == 0.25f && halton(3, 2) == 0.75f && halton(4, 2) == 0.125f, "FSR 4 jitter: Halton base 2 (0.5, 0.25, 0.75, 0.125)");
      check(std::fabs(halton(1, 3) - 1.f / 3.f) < 1e-6f && std::fabs(halton(2, 3) - 2.f / 3.f) < 1e-6f && std::fabs(halton(3, 3) - 1.f / 9.f) < 1e-6f, "FSR 4 jitter: Halton base 3 (1/3, 2/3, 1/9)");
      check(fsrJitterPhaseCount(1000, 2000) == 32 && fsrJitterPhaseCount(1000, 1000) == 8 && fsrJitterPhaseCount(1280, 1920) == 18, "FSR 4 jitter: fases = 8 * razao^2 (2x -> 32, 1x -> 8, 1.5x -> 18)");
      {
        float x0, y0, x1, y1, nx, ny;
        fsrJitterPixels(0, 8, x0, y0); fsrJitterPixels(1, 8, x1, y1);
        check(std::fabs(x0) < 1e-6f && std::fabs(y0 + 1.f / 6.f) < 1e-6f && std::fabs(x1 + 0.25f) < 1e-6f && std::fabs(y1 - 1.f / 6.f) < 1e-6f, "FSR 4 jitter: fase 0 e 1 = Halton(2,3) menos 0.5");
        fsrJitterPixels(8, 8, x1, y1);
        check(x1 == x0 && y1 == y0, "FSR 4 jitter: a sequencia da a volta depois de phaseCount fases");
        jitterPixelsToNdc(0.25f, 0.5f, 100, 50, nx, ny);
        check(std::fabs(nx - 0.005f) < 1e-7f && std::fabs(ny + 0.02f) < 1e-7f, "FSR 4 jitter: pixels -> NDC (x = 2j/w, y = -2j/h)");
        tool::Camera jc; jc.jitterX = 0.1f; jc.jitterY = -0.2f;
        const tool::Vec3 pc = jc.projection(64.f, 64.f, true).transformPoint({0.f, 0.f, -5.f});
        const tool::Vec3 p0 = tool::Camera{}.projection(64.f, 64.f, true).transformPoint({0.f, 0.f, -5.f});
        check(std::fabs(pc.x - 0.1f) < 1e-5f && std::fabs(pc.y + 0.2f) < 1e-5f && std::fabs(p0.x) < 1e-6f && std::fabs(p0.y) < 1e-6f, "FSR 4 jitter: a projecao desloca o centro da imagem em NDC (zero sem jitter)");
      }
      for (auto bk : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) {
        const char* tag = bk == tool::rhi::Backend::D3D12 ? "D3D12" : "Vulkan";
        const std::string T = std::string(" (") + tag + ")";
        tool::rhi::DeviceInfo di; di.backend = bk; di.width = 64; di.height = 64;
        auto dev = tool::rhi::createDiligentDevice(di);
        if (!dev) { std::printf("  skip: FSR 4 (%s sem dispositivo)\n", tag); continue; }
        tool::GpuRenderer gr;
        if (!gr.init(*dev, tool::rhi::createLightPrismDevice(*dev), "assets/shaders", 64, 64)) { std::printf("  skip: FSR 4 (%s init)\n", tag); continue; }
        tool::Material floorMat; floorMat.albedo = {0.7f, 0.7f, 0.7f};
        tool::LightingSettings ls; tool::LightRig rig; rig.configure(ls);
        std::vector<tool::Light> lv; tool::Light sun; sun.type = tool::LightType::Directional; sun.direction = {0.3f, -1.f, 0.2f}; sun.intensity = 2.f; lv.push_back(sun);
        auto camOf = [](tool::Vec3 eye, tool::Vec3 tgt) { tool::Camera c; c.eye = eye; c.target = tgt; return c; };
        // Backend de mentira: guarda cada despacho e responde `reply`. Nao toca no FFX (testa o encanamento do renderer).
        std::vector<tool::GpuRenderer::Fsr4Frame> got; bool reply = true;
        tool::GpuRenderer::Fsr4Backend stub; stub.dispatch = [&](const tool::GpuRenderer::Fsr4Frame& f) { got.push_back(f); return reply; };
        gr.setFsr4Backend(stub);
        const tool::u32 outW = 128;
        auto frame = [&](const tool::Camera& c, bool fsr4, std::vector<float>* vel = nullptr) {
          const tool::Mat4 vm = tool::Mat4::lookAt(c.eye, c.target, c.up), pm = c.projection(64.f, 64.f, false);
          (void)rig.build(lv, {0.3f, 0.4f, 0.5f}, c.eye, vm, pm.m[0][0], pm.m[1][1], c.nearZ, c.farZ);
          gr.setFsr1(true, 0.2f, outW, outW);
          gr.setFsr4Wanted(fsr4);
          gr.setMotionView(0);
          gr.begin(c, {0.02f, 0.025f, 0.035f});
          gr.setLighting(rig, vm, pm, false);
          gr.draw(ed.plane, tool::Mat4::scale({60.f, 1.f, 60.f}), floorMat);
          gr.end();
          if (vel) { vel->clear(); tool::u32 w = 0, h = 0; if (gr.motionPassRan() && !gr.motionTexture().isNull()) (void)dev->readTextureRg16f(gr.motionTexture(), *vel, w, h); }
        };
        auto maxAbs = [](const std::vector<float>& v) { float m = 0.f; for (float f : v) m = std::max(m, std::fabs(f)); return m; };
        const tool::Camera camA = camOf({0.f, 2.f, 5.f}, {0.f, 0.5f, 0.f});
        // (1) sem FSR 4: nenhum jitter, nenhum despacho, nenhuma velocidade extra.
        float jx = 1.f, jy = 1.f;
        frame(camA, false); frame(camA, false);
        gr.cameraJitterNdc(jx, jy);
        check(jx == 0.f && jy == 0.f && !gr.fsr4Jittering() && got.empty() && !gr.fsr4Active() && gr.motionTexture().isNull(), ("FSR 4: sem FSR 4 o jitter e zero, nada e despachado e nao ha velocidade" + T).c_str());
        // (2) com FSR 4 e camera parada: jitter de Halton fase a fase, velocidade sem jitter, reset so no primeiro quadro.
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
        {   // com a camera andando 0.5 m o chao se move, e o valor continua o da matematica sem jitter
          const tool::Camera camB = camOf({0.5f, 2.f, 5.f}, {0.5f, 0.5f, 0.f});
          frame(camB, true, &vel);
          const tool::Mat4 vA = tool::Mat4::lookAt(camA.eye, camA.target, camA.up), vB = tool::Mat4::lookAt(camB.eye, camB.target, camB.up);
          const tool::Mat4 pm = camB.projection(64.f, 64.f, false);
          const int px = 40, py = 56;
          const float ndcX = (px + 0.5f) / 64.f * 2.f - 1.f, ndcY = 1.f - (py + 0.5f) / 64.f * 2.f;
          const tool::Vec4 dv = rigidInverse(vB).mul({ndcX / pm.m[0][0], ndcY / pm.m[1][1], -1.f, 0.f});
          const float t = -camB.eye.y / dv.y;
          const tool::Vec3 wp{camB.eye.x + dv.x * t, 0.f, camB.eye.z + dv.z * t};
          const MotionUv want = ndcToUv(cameraMotionNdc(pm * vA, pm * vB, wp));
          const bool ok = vel.size() == 64u * 64u * 2u;
          const float gx = ok ? vel[(py * 64 + px) * 2] : 0.f, gy = ok ? vel[(py * 64 + px) * 2 + 1] : 0.f;
          // O pixel sorteado fica a ~0.1 px do ponto da matematica por causa do jitter; a tolerancia cobre isso (o erro do jitter seria ~0.004 em UV).
          check(ok && std::fabs(gx - want.x) < 3e-3f && std::fabs(gy - want.y) < 3e-3f && gx > 0.005f, ("FSR 4: com camera andando a velocidade bate com a matematica sem jitter" + T).c_str());
        }
        // (3) reset: corte de camera, resetMotionHistory e mudanca de tamanho.
        got.clear();
        frame(camA, true); frame(camA, true);
        frame(camOf({100.f, 2.f, 5.f}, {100.f, 0.5f, 0.f}), true);
        frame(camOf({100.f, 2.f, 5.f}, {100.f, 0.5f, 0.f}), true);
        gr.resetMotionHistory(); frame(camA, true);
        frame(camA, true);
        check(got.size() == 6u && !got[1].reset && got[2].reset && !got[3].reset && got[4].reset && !got[5].reset, ("FSR 4: reset em corte de camera e em resetMotionHistory, e so neles" + T).c_str());
        got.clear();
        gr.resize(48, 48); frame(camA, true); frame(camA, true);
        gr.resize(64, 64);
        check(got.size() == 2u && got[0].reset && got[0].renderW == 48u && !got[1].reset, ("FSR 4: mudanca de tamanho de render reseta" + T).c_str());
        // (4) falha do despacho: cai no FSR 1 no mesmo quadro e para de tentar (sem jitter depois).
        got.clear(); reply = false;
        frame(camA, true);
        check(got.size() == 1u && !gr.fsr4Active() && gr.fsr1Active(), ("FSR 4: despacho que falha cai no FSR 1 no mesmo quadro" + T).c_str());
        frame(camA, true); gr.cameraJitterNdc(jx, jy);
        check(got.size() == 1u && !gr.fsr4Jittering() && jx == 0.f && jy == 0.f, ("FSR 4: depois da falha nao ha mais jitter nem despacho" + T).c_str());
        gr.setFsr4Backend(tool::GpuRenderer::Fsr4Backend{});
        frame(camA, true);
        check(!gr.fsr4Jittering() && !gr.fsr4Active() && gr.fsr1Active(), ("FSR 4: sem backend (ex.: D3D12) o FSR 1 segue como antes e sem jitter" + T).c_str());
        // (5) FFX de verdade (so Vulkan, GPU com FSR 4): upscale 64 -> 128 vs FSR 1, tamanho e sem NaN (pixel preto onde o FSR 1 tem luz).
        if (bk != tool::rhi::Backend::Vulkan) {
          std::printf("  skip: FSR 4 real (%s: o upscaler FFX so tem backend Vulkan; D3D12 usa FSR 1)\n", tag);
        } else {
          FsrSupport fs; fs.probe(*dev);
          check(!tool::fidelityfx::hasContext(), "FSR 4: a consulta nao cria o contexto (custa cerca de 1 GB)");
          if (!fs.fsr4Ready()) {
            std::printf("  skip: FSR 4 real (%s)\n", fs.status().c_str());
          } else {
            gr.setFsr4Backend(fs.backend(*dev));
            frame(camA, false);
            std::vector<tool::u8> ref; tool::u32 rw = 0, rh = 0;
            const bool rr = gr.readback(ref, rw, rh) && rw == outW && rh == outW;
            for (int i = 0; i < 6; ++i) frame(camOf({0.05f * static_cast<float>(i), 2.f, 5.f}, {0.05f * static_cast<float>(i), 0.5f, 0.f}), true);
            std::vector<tool::u8> up; tool::u32 uw = 0, uh = 0;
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
              std::printf("  FSR 4 real: brilho FSR4/FSR1 = %.3f, pixels pretos onde o FSR 1 tem luz: %zu de %zu\n", sr ? static_cast<double>(su) / static_cast<double>(sr) : 0.0, blackBad, lit);
              check(lit > 1000u && blackBad * 100u <= lit && alphaBad == 0u, "FSR 4 real (Vulkan): sem NaN (nenhum pixel preto onde ha luz) e alfa 255");
              check(sr > 0 && static_cast<double>(su) > 0.6 * static_cast<double>(sr) && static_cast<double>(su) < 1.6 * static_cast<double>(sr), "FSR 4 real (Vulkan): brilho medio parecido com o do FSR 1 (espaco de cor correto)");
            }
            fs.want(false);
            check(!tool::fidelityfx::hasContext() && fs.fsr4Ready(), "FSR 4: desligar devolve a memoria e mantem o suporte");
            fs.release();
          }
        }
        gr.shutdown();
      }
    }
  }
}

} // namespace editor
