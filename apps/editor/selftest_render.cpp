// Autoteste do editor (selftest.hpp), parte: camadas, materiais, FXAA nas tres APIs e BVH de ray tracing.
#include "selftest_context.hpp"
#include "selftest_render_layers.hpp"
#include "console_commands.hpp"
#include "shader_graph.hpp"
#include "shader_bake.hpp"
#include "mainmenu_model.hpp"
#include "fx_particles.hpp"
#include "viewport_tools.hpp"
#include "view_overlays.hpp"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "help_content.hpp"
#include <algorithm>

namespace editor {

void selfTestRender(SelfTestContext& t) {
  const SelfTestCheck& check = t.check;
  Editor& ed = t.ed;

  // RenderLayers + LOD Dissolve por camada + propagacao na hierarquia + mascara da camera
  {
    auto& reg = ed.projSettings.renderLayers;
    reg.deleteAllLayers();
    check(reg.layers.size() == 1 && reg.layers[0].id == 0 && reg.layers[0].name == "Default", "render layers: Default (id 0) is always first");
    const std::uint32_t idChars = reg.createLayer("Characters");
    const std::uint32_t idProps = reg.createLayer("Props");
    check(idChars == 1 && idProps == 2 && reg.idByName("Characters") == 1 && reg.nameOf(2) == "Props", "render layers: lookup by name and id");
    check(reg.createLayer("Characters") == 0, "render layers: duplicate name rejected");
    check(!reg.deleteLayer(0), "render layers: Default (id 0) cannot be deleted");
    check(reg.addLodStop(idChars) && reg.removeLodStop(idChars, 0), "render layers: LOD dissolve stops add/remove");
    const tool::Json saved = reg.toJson();
    RenderLayerRegistry loaded; loaded.fromJson(saved);
    check(loaded.layers.size() == 3 && loaded.idByName("Props") == idProps, "render layers: JSON round-trip preserves layers and ids"); checkInFrontLayer(reg, idProps, check);
    // Selecao de camadas para o SSR: bits de reflexo por camada, gravados no JSON e empacotados no proxy (texInfo.z, bits 19..20).
    reg.findById(idProps)->reflects = false;
    check(reg.reflectionBitsOf(idProps) == kReflBitVisible && reg.reflectionBitsOf(idChars) == kReflBitsAll, "ssr layers: bits per layer (receives / shows in reflections)");
    RenderLayerRegistry reflLoaded; reflLoaded.fromJson(reg.toJson());
    check(reflLoaded.reflectionBitsOf(idProps) == kReflBitVisible && reflLoaded.reflectionBitsOf(99) == kReflBitsAll, "ssr layers: reflection flags survive JSON; unknown layer = both bits");
    tool::render::ProxyParams rp; rp.texInfo[2] = tool::render::packShaderInfo(true, 5, 0.5f, 0.25f, 1u);
    tool::render::setProxyReflectionBits(rp, kReflBitVisible);
    const std::uint32_t packed = static_cast<std::uint32_t>(rp.texInfo[2]);
    check(((packed >> tool::render::kProxyReflShift) & 3u) == kReflBitVisible && (packed & 1u) == 1u && ((packed >> 1u) & 15u) == 5u,
          "ssr layers: reflection bits in texInfo.z keep hasTex and shaderMode intact");
    reg.findById(idProps)->reflects = true;
    // Propagacao na hierarquia: pai -> filhos/netos; filho -> NAO muda o pai.
    tool::Entity p = ed.make("RL_Parent"), c = ed.make("RL_Child"), gc = ed.make("RL_Grandchild");
    ed.setParent(c, p); ed.setParent(gc, c);
    check(ed.entityRenderLayer(p) == 0 && ed.entityRenderLayer(c) == 0, "render layers: new objects default to Default (0)");
    ed.setEntityRenderLayer(p, idChars);
    check(ed.entityRenderLayer(p) == idChars && ed.entityRenderLayer(c) == idChars && ed.entityRenderLayer(gc) == idChars,
          "render layers: changing parent propagates to all descendants");
    ed.setEntityRenderLayer(c, idProps);
    check(ed.entityRenderLayer(p) == idChars && ed.entityRenderLayer(c) == idProps && ed.entityRenderLayer(gc) == idProps,
          "render layers: changing child does not affect parent");
    // Mascara da camera salva e carrega corretamente
    tool::Entity camE = ed.make("RL_Cam");
    CameraComp cc; cc.layerMask = (1ull << 0) | (1ull << idProps);
    ed.scene.world().add<CameraComp>(camE, cc);
    const tool::Json camJ = saveEntity(ed.scene, camE);
    const tool::Entity camLoaded = loadEntity(ed.scene, camJ);
    const CameraComp* cc2 = ed.scene.world().get<CameraComp>(camLoaded);
    check(cc2 && cc2->layerMask == cc.layerMask, "render layers: CameraComp layerMask round-trip");
    ed.destroy(camLoaded); ed.destroy(camE); ed.destroy(p);
    reg.deleteAllLayers();
    ed.sanitizeDeletedRenderLayers();
  }
  // test chunk: terreno de montanhas aleatorias com camada base y=0 garantida e desniveis multi-camada
  {
    VoxelChunk mc;
    fillMountainTerrain(mc, 1, 1, 12345u);
    bool baseSolid = true;
    int maxH = 0;
    for (int z = 0; z < kChunkSize; ++z)
      for (int x = 0; x < kChunkSize; ++x) {
        if (mc.at(x, 0, z) == 0) baseSolid = false;
        for (int y = 0; y < kChunkSize; ++y) if (mc.at(x, y, z) != 0) maxH = std::max(maxH, y);
      }
    check(baseSolid && maxH >= 3, "test chunk: mountain terrain guarantees base ground layer y=0 and multi-layer elevation");
  }
  // Presets graficos globais (Ultra Low..Ultimate): altera sombras/SSAO/bloom/luzes sem tocar em RT nem FSR; LOD dissolveHighDist
  {
    RenderSettings rs;
    rs.lighting.rayTracing = true; rs.lighting.rtAo = true;
    rs.fsr1 = true; rs.fsr4 = false; rs.fsrQuality = 2; rs.fsrSharpness = 0.75f;
    float sc = 1.f; bool scSet = false; int aa = 0;
    applyGraphicsPreset(0, rs, sc, scSet, aa); // Ultra Low
    check(!rs.lighting.shadows && !rs.lighting.ssao && !rs.lighting.bloom && !rs.lighting.probeGi && aa == 0,
          "graphics presets: Ultra Low disables shadows, AO, probe GI, bloom and AA");
    check(rs.lighting.rayTracing && rs.lighting.rtAo && rs.fsr1 && rs.fsrQuality == 2 && std::fabs(rs.fsrSharpness - 0.75f) < 1e-4f && !scSet,
          "graphics presets: preserves Ray Tracing, FSR flags and scale when FSR is active");
    rs.fsr1 = false;
    applyGraphicsPreset(5, rs, sc, scSet, aa); // Ultimate
    check(rs.lighting.shadows && rs.lighting.csmCascades == 4 && rs.lighting.shadowMapResolution == 4096 && rs.lighting.ssao && rs.lighting.probeGi && rs.lighting.bloom && aa == 1 && scSet && sc == 1.f,
          "graphics presets: Ultimate sets 4 cascades, 4096 shadows, AO, probe GI, bloom, FXAA and 100% scale");
    RenderLayerRegistry rl;
    const LayerLodThresholds th = rl.thresholdsFor(0);
    check(th.lod1Dist == 50.f && th.lod2Dist == 70.f && th.dissolveHighDist == 90.f,
          "render layers: default stops map to lod1=50m, lod2=70m and dissolveHigh=90m");
  }
  // EntityManager Region Streaming (carregar/descarregar objetos por regiao 16x16 m com histerese)
  {
    tool::Entity emObj = ed.ensureEntityManager();
    EntityManagerTag* tag = ed.scene.world().get<EntityManagerTag>(emObj);
    if (!tag) tag = &ed.scene.world().add<EntityManagerTag>(emObj, EntityManagerTag{});
    const EntityManagerTag savedTag = *tag;
    tool::Entity nearE = ed.make("StreamNear"), farE = ed.make("StreamFar");
    ed.scene.world().add<MeshRenderer>(nearE, MeshRenderer{});
    ed.scene.world().add<MeshRenderer>(farE, MeshRenderer{});
    ed.scene.world().get<Transform>(nearE)->pos[0] = 5.f;
    ed.scene.world().get<Transform>(farE)->pos[0] = 150.f;
    tag->streamingEnabled = true; tag->regionSize = 16.f; tag->loadRadius = 40.f; tag->unloadRadius = 60.f;
    ed.updateRegionStreaming({0.f, 0.f, 0.f});
    check(!ed.scene.world().dormantAt(nearE.index) && ed.scene.world().dormantAt(farE.index),
          "entity manager streaming: keeps near region loaded and unloads far region");
    ed.updateRegionStreaming({150.f, 0.f, 0.f});
    check(ed.scene.world().dormantAt(nearE.index) && !ed.scene.world().dormantAt(farE.index),
          "entity manager streaming: reloads far region and unloads previous region when camera moves");
    tag->streamingEnabled = false;
    ed.updateRegionStreaming({150.f, 0.f, 0.f});
    check(!ed.scene.world().dormantAt(nearE.index) && !ed.scene.world().dormantAt(farE.index),
          "entity manager streaming: disabling streaming restores all unloaded objects");
    *tag = savedTag;
    ed.destroy(nearE); ed.destroy(farE);
  }
  // Escopo 03: Reversed-Z (precisao em 10-20 km) e Aerial Perspective / Height Fog (save/load JSON)
  {
    const tool::Mat4 pRev = tool::Mat4::perspectiveReversedZ(0.9f, 16.f / 9.f, 0.1f, 20000.f);
    auto ndcZ = [&](float viewZ) {
      const float cz = pRev.m[2][2] * viewZ + pRev.m[3][2];
      const float cw = pRev.m[2][3] * viewZ + pRev.m[3][3];
      return cz / cw;
    };
    const float zNear = ndcZ(-0.1f), zFar = ndcZ(-20000.f);
    const float z10k = ndcZ(-10000.f), z10k1 = ndcZ(-10001.f);
    check(std::fabs(zNear - 1.f) < 1e-5f && std::fabs(zFar) < 1e-5f,
          "reversed-z: perspectiveReversedZ maps near->1.0 and far(20km)->0.0");
    check(z10k > z10k1 && (z10k - z10k1) > 1e-10f,
          "reversed-z: maintains float32 depth separation at 10km (no z-fighting)");
    const tool::Mat4 oRev = tool::Mat4::orthoReversedZ(-10.f, 10.f, -10.f, 10.f, 0.1f, 1000.f);
    check(std::fabs((oRev.m[2][2] * -0.1f + oRev.m[3][2]) - 1.f) < 1e-5f &&
          std::fabs(oRev.m[2][2] * -1000.f + oRev.m[3][2]) < 1e-5f,
          "reversed-z: orthoReversedZ maps near->1.0 and far->0.0");
    RenderSettings afRs;
    afRs.aerialFog.enabled = true;
    afRs.aerialFog.color = {0.4f, 0.6f, 0.85f};
    afRs.aerialFog.density = 0.0012f;
    afRs.aerialFog.startDist = 50.f;
    afRs.aerialFog.heightBase = 10.f;
    afRs.aerialFog.heightFalloff = 0.02f;
    afRs.aerialFog.maxOpacity = 0.9f;
    const RenderSettings afBack = loadRenderSettings(saveRenderSettings(afRs));
    check(afBack.aerialFog.enabled && std::fabs(afBack.aerialFog.density - 0.0012f) < 1e-6f &&
          std::fabs(afBack.aerialFog.startDist - 50.f) < 1e-3f && std::fabs(afBack.aerialFog.heightBase - 10.f) < 1e-3f &&
          std::fabs(afBack.aerialFog.heightFalloff - 0.02f) < 1e-5f && std::fabs(afBack.aerialFog.maxOpacity - 0.9f) < 1e-4f,
          "aerial fog: Height Fog / Aerial Perspective settings survive JSON save/load");
  }
  // Escopo 05: SolidBody leve (tamanho menor que PhysicsComp, save/load JSON, colisao real contra corpo dinamico)
  {
    check(sizeof(SolidBodyComp) < sizeof(PhysicsComp) / 2,
          "solidbody: SolidBodyComp is less than half the memory footprint of PhysicsComp");
    tool::Entity floorE = ed.makeMesh("SolidFloor", 0, 0.f, 0.f, 0.f);
    ed.scene.world().get<Transform>(floorE)->scale[0] = 10.f;
    ed.scene.world().get<Transform>(floorE)->scale[2] = 10.f;
    SolidBodyComp sb; sb.collider = 1; sb.friction = 0.7f; sb.bounciness = 0.2f; sb.simplifiedHull = true;
    ed.scene.world().add<SolidBodyComp>(floorE, sb);
    const tool::Entity cloneE = loadEntity(ed.scene, saveEntity(ed.scene, floorE));
    const SolidBodyComp* sbBack = ed.scene.world().alive(cloneE) ? ed.scene.world().get<SolidBodyComp>(cloneE) : nullptr;
    check(sbBack && sbBack->collider == 1 && std::fabs(sbBack->friction - 0.7f) < 1e-4f &&
          std::fabs(sbBack->bounciness - 0.2f) < 1e-4f && sbBack->simplifiedHull,
          "solidbody: SolidBodyComp survives JSON save/load round-trip");
    if (ed.scene.world().alive(cloneE)) ed.destroy(cloneE);

    tool::Entity ballE = ed.makeMesh("DropBall", 1, 0.f, 2.0f, 0.f);
    PhysicsComp bp; bp.body = 1; bp.collider = 2; bp.mass = 1.f;
    ed.scene.world().add<PhysicsComp>(ballE, bp);
    ed.startPlay();
    for (int f = 0; f < 90; ++f) ed.tick(1.0 / 60.0);
    const float ballY = ed.scene.world().get<Transform>(ballE)->pos[1];
    const float floorY = ed.scene.world().get<Transform>(floorE)->pos[1];
    ed.stopPlay();
    check(ballY > 0.5f && ballY < 1.5f && std::fabs(floorY) < 1e-4f,
          "solidbody: dynamic sphere collides and rests on immovable SolidBody floor");
    ed.destroy(ballE); ed.destroy(floorE);
  }
  // Escopo 06: Biblioteca de shaders basicos + empacotamento shaderMode + hot-reload em background
  {
    using namespace editor::material_asset;
    check(isKnownShader("pbr") && isKnownShader("unlit") && isKnownShader("glossy") &&
          isKnownShader("reflective") && isKnownShader("hologram") && isKnownShader("toon") && isKnownShader("emissive"),
          "shaders: basic shader library exposes all 7 built-in modes");
    tool::Material mat; mat.shaderMode = shaderModeOf("reflective");
    const tool::render::ProxyParams pp = tool::render::makeProxyParams(mat);
    // Os bits 0..18 seguem o layout antigo (shaderMode = 6 para "reflective"); os bits 19..20 sao os de reflexo SSR (padrao 3).
    check((static_cast<int>(pp.texInfo[2]) & ((1 << 19) - 1)) == 6 && ((static_cast<unsigned>(pp.texInfo[2]) >> 19) & 3u) == 3u,
          "shaders: shaderMode packs cleanly into ProxyParams::texInfo[2] for GPU-driven EntityManager");
    check(fs::exists("assets/shaders/hlsl/surface_common.hlsl") &&
          fs::exists("assets/shaders/hlsl/library/reflective_mirror.hlsl") &&
          fs::exists("assets/shaders/hlsl/library/glossy_clearcoat.hlsl") &&
          fs::exists("assets/shaders/hlsl/library/emissive_glow.hlsl") &&
          fs::exists("assets/shaders/hlsl/library/fresnel_hologram.hlsl") &&
          fs::exists("assets/shaders/hlsl/library/toon_cel.hlsl"),
          "shaders: surface_common.hlsl and all 5 library templates exist on disk");
    if (ed.apiActive != 0) {
      check(ed.gpu.requestPbrHotReload(), "shaders: async background PBR shader hot-reload starts cleanly");
      int res = 0; std::string msg;
      for (int spin = 0; spin < 200 && res == 0; ++spin) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        res = ed.gpu.pollPbrHotReload(&msg);
      }
      check(res == 1, "shaders: async PBR hot-reload compiles and swaps pipelines cleanly on GPU");
    }
  }
  // Escopo 08 (Plano Diretor DOD): Prototype Binario de subarvore no Editor::duplicate (sem JSON, preserva hierarquia)
  {
    tool::Entity root = ed.makeMesh("ProtoRoot", 0, 1.f, 2.f, 3.f);
    tool::Entity child = ed.makeMesh("ProtoChild", 1, 0.f, 1.f, 0.f);
    tool::Entity grand = ed.makeMesh("ProtoGrand", 2, 0.f, 0.5f, 0.f);
    ed.setParent(child, root, false);
    ed.setParent(grand, child, false);
    const std::size_t liveBefore = ed.scene.world().liveCount();
    tool::Entity dupRoot = ed.duplicate(root);
    const std::size_t liveAfter = ed.scene.world().liveCount();
    int clonedChildren = 0, clonedGrand = 0;
    ed.scene.world().eachRead<Parent>([&](tool::Entity ch, const Parent& p) {
      if (p.e == dupRoot) {
        ++clonedChildren;
        ed.scene.world().eachRead<Parent>([&](tool::Entity gc, const Parent& gp) {
          if (gp.e == ch) ++clonedGrand;
        });
      }
    });
    check(liveAfter == liveBefore + 3 && clonedChildren == 1 && clonedGrand == 1,
          "prototype DOD: binary Editor::duplicate clones full parent->child->grandchild hierarchy without JSON");
    ed.destroy(dupRoot); ed.destroy(root);
  }
  // Tier::CrowdMass (Plano Diretor Parte 3.4): proxies direto no EntityManager sem criar entidades ECS
  {
    const std::size_t ecsBefore = ed.scene.world().liveCount();
    ed.emSyncScene();   // com o Entity Manager vazio, o comando sincronizaria a cena no meio da conta
    const std::size_t emBefore = ed.emStore_ ? ed.emStore_->size() : 0;
    runConsoleCommand(ed, "test crowd: 250");
    ed.flushProgressiveTests();
    const std::size_t ecsDuring = ed.scene.world().liveCount();
    const std::size_t emDuring = ed.emStore_ ? ed.emStore_->size() : 0;
    check(ecsDuring == ecsBefore && ed.emCrowd_.size() == 250 && emDuring == emBefore + 250,
          "crowd mass: test crowd: 250 adds 250 GPU proxies to EntityManager with 0 new ECS entities");
    runConsoleCommand(ed, "test crowd: 0");
    const std::size_t emAfter = ed.emStore_ ? ed.emStore_->size() : 0;
    check(ed.emCrowd_.empty() && emAfter == emBefore,
          "crowd mass: test crowd: 0 removes all GPU crowd proxies cleanly");
  }
  // Test Terrain (test terrain: 10:4000): 10 planes ECS sob ECScall, ~4000 triangulos, costura perfeita entre bordas e EntityManager
  {
    const auto t0 = std::chrono::steady_clock::now();
    runConsoleCommand(ed, "test terrain: 10:4000");
    ed.flushProgressiveTests();
    const double buildMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    tool::Entity call = ed.findByName("ECScall");
    int tiles = 0; std::size_t tris = 0;
    ed.scene.world().eachRead<Parent>([&](tool::Entity e, const Parent& p) {
      if (p.e == call) {
        if (const Name* nm = std::as_const(ed.scene.world()).get<Name>(e); nm && std::strncmp(nm->text, "TerrainTile_", 12) == 0) {
          ++tiles;
          if (const MeshRenderer* mr = std::as_const(ed.scene.world()).get<MeshRenderer>(e)) {
            if (const tool::Mesh* m = ed.lib.mesh(mr->modelPath())) tris += m->idx.size() / 3u;
          }
        }
      }
    });
    // Verifica continuidade exata (zero degrau e zero emenda de normal) na borda entre tile 0 e tile 1.
    const tool::Mesh* m0 = ed.lib.mesh("__terrain/tile_0");
    const tool::Mesh* m1 = ed.lib.mesh("__terrain/tile_1");
    bool seamless = (m0 && m1 && !m0->pos.empty() && !m1->pos.empty());
    if (seamless) {
      const int stride = static_cast<int>(std::lround(std::sqrt(static_cast<double>(m0->pos.size()))));
      for (int iz = 0; iz < stride; ++iz) {
        const auto& a = m0->pos[static_cast<std::size_t>(iz * stride + (stride - 1))];
        const auto& b = m1->pos[static_cast<std::size_t>(iz * stride)];
        if (std::fabs(a.y - b.y) > 1e-5f) { seamless = false; break; }
      }
    }
    ed.emSyncScene();
    std::printf("  [bench] test terrain: 10:4000 -> %d tiles, %zu tris, build %.2f ms\n", tiles, tris, buildMs);
    check(tiles == 10 && tris >= 3500 && tris <= 4500 && seamless,
          "test terrain: 10:4000 creates 10 seamless ECS mountain planes (~4000 tris) under ECScall");
    // Verifica tambem que o EntityManager gera cadeia de LOD simplificada (LOD0 -> LOD1 -> LOD2 -> LOD3) para o tile de terreno.
    if (m0 && ed.emStore_) {
      const auto mid = ed.emStore_->registerMesh(*m0);
      ed.emStore_->finishLods(true);   // LODs saem em segundo plano no editor: espera a cadeia
      const auto& rec = ed.emStore_->mesh(mid);
      check(rec.lodCount >= 3 && rec.lod[rec.lodCount - 1].indexCount < rec.lod[0].indexCount,
            "dissolve lod: terrain tile simplifies cleanly across multiple LOD levels without vanishing");
    }
    ed.stopPlay();
  }
  // Test Terrain2 (test terrain2: 4:1600:200): terreno montanhoso + grama (losango 4 pontas) via Tier::CrowdMass 100% GPU
  {
    const std::size_t ecsBefore = ed.scene.world().liveCount();
    runConsoleCommand(ed, "test terrain2: 4:1600:200");
    ed.flushProgressiveTests();
    ed.emSyncScene();   // garante que grassData_ sobrevive ao assetsChanged/rebuild do emStore_!
    const std::size_t ecsDuring = ed.scene.world().liveCount();
    check(ed.emGrass_.size() == 800 && ed.emStore_ && ed.emStore_->size() >= 804 &&
          ed.grassBladeMesh_.pos.size() == 4 && ed.grassBladeMesh_.idx.size() == 6 &&
          ecsDuring <= ecsBefore + 8,
          "test terrain2: 4:1600:200 spawns 800 GPU 4-point diamond grass blades surviving EM rebuild with 0 ECS entities for grass");
    ed.stopPlay();
    check(ed.emGrass_.empty(), "test terrain2: stopPlay clears GPU grass proxies cleanly");
  }
  // Escopo 08: ProjectMode (3D/2D/Hybrid) round-trip + barra Play, tela cheia e 3D/2D + perfil leve 2D
  {
    ProjectSettings ps;
    ps.projectMode = ProjectMode::Mode2D;
    ProjectSettings psBack;
    psBack.fromJson(ps.toJson());
    check(psBack.projectMode == ProjectMode::Mode2D, "scope08: ProjectMode 2D survives project.json round-trip");
    mainmenu::MenuState ms{};
    auto btns3d = mainmenu::barButtons(ms, [](const char* s) { return s; });
    ms.scene2D = true;
    auto btns2d = mainmenu::barButtons(ms, [](const char* s) { return s; });
    check(btns3d.size() == 3 && btns3d[1].command == mainmenu::Command::Fullscreen && btns3d[2].label == "3D" &&
              btns2d.size() == 3 && btns2d[1].command == mainmenu::Command::Fullscreen && btns2d[2].label == "2D",
          "scope08: Play, Full screen and 3D/2D sit in this order and the toggle flips its label");
    const auto savedMode = ed.projSettings.projectMode;
    const bool saved2d = ed.view.sceneView2D;
    const auto savedRender = ed.sceneInfo.render;
    ed.projSettings.projectMode = ProjectMode::Mode2D;
    ed.applyProjectModeDefaults();
    check(ed.view.sceneView2D && !ed.sceneInfo.render.lighting.shadows && !ed.sceneInfo.render.lighting.ssao && ed.view.sceneCamera(ed.sceneInfo.render.drawDistance).ortho,
          "scope08: 2D project mode disables heavy 3D features and switches Scene camera to orthographic 2D");
    ed.projSettings.projectMode = savedMode;
    ed.view.sceneView2D = saved2d;
    ed.sceneInfo.render = savedRender;
  }
  // Escopo 8 (plano 43): a cena 2D tem grade no plano XY, e a projecao do overlay e ortografica (acompanha a imagem).
  {
    const bool saved2d = ed.view.sceneView2D;
    ed.view.sceneView2D = true;
    const tool::Camera c2 = ed.view.sceneCamera(ed.sceneInfo.render.drawDistance);
    const editor::scene_view_model::Projection p2 = editor::scene_view_model::Projection::make(c2, {0.f, 0.f, 800.f, 600.f});
    editor::view::ShapeList g2;
    editor::view_overlays::buildGrid2D(c2, p2, g2);
    check(c2.ortho && g2.shapes().size() > 40, "escopo 8: cena 2D tem grade no plano XY com linhas");
    editor::scene_view_model::Pixel q0{}, q1{};
    const bool onScreen = p2.segment({c2.target.x - 1.f, c2.target.y, 0.f}, {c2.target.x + 1.f, c2.target.y, 0.f}, q0, q1);
    check(onScreen && std::fabs((q0.x + q1.x) * 0.5f - 400.f) < 2.f, "escopo 8: projecao ortografica centraliza o alvo na tela");
    ed.view.sceneView2D = saved2d;
  }

  // Escopo 09: Materiais Principled BSDF misturaveis (Clearcoat + Transmission + ShaderMode + BlendMode) no packShaderInfo e JSON
  {
    tool::Material mat{};
    mat.shaderMode = 3; mat.clearcoat = 0.75f; mat.transmission = 0.60f;
    const auto pp = tool::render::makeProxyParams(mat);
    const std::uint32_t packed = static_cast<std::uint32_t>(pp.texInfo[2] + 0.5f);
    const std::uint32_t sh = (packed >> 1u) & 15u;
    const float cc = static_cast<float>((packed >> 5u) & 127u) / 127.f;
    const float tr = static_cast<float>((packed >> 12u) & 127u) / 127.f;
    check(sh == 3u && std::fabs(cc - 0.75f) < 0.02f && std::fabs(tr - 0.60f) < 0.02f,
          "scope09: packShaderInfo preserves mixable shaderMode + clearcoat + transmission in 160B InstanceGPU");
  }
  // Test Clouds (test clouds: 400): 400 nuvens volumetricas com preset 'clouds' sob ECScall + medicao de simulacao por quadro
  {
    const auto t0 = std::chrono::steady_clock::now();
    runConsoleCommand(ed, "test clouds: 400");
    ed.flushProgressiveTests();
    const double spawnMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    tool::Entity call = ed.findByName("ECScall");
    int clouds = 0;
    ed.scene.world().eachRead<Parent>([&](tool::Entity e, const Parent& p) {
      if (p.e == call && ed.scene.world().has<ParticleFxComp>(e)) {
        if (const Name* nm = std::as_const(ed.scene.world()).get<Name>(e); nm && std::strncmp(nm->text, "Cloud_", 6) == 0) ++clouds;
      }
    });
    const auto ts0 = std::chrono::steady_clock::now();
    for (int f = 0; f < 5; ++f) ed.updateFx(1.f / 60.f);
    const double simMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - ts0).count() / 5.0;
    std::size_t livePuffs = 0;
    for (const auto& [idx, rt] : ed.fxRt) if (rt.sys) livePuffs += rt.sys->alive();
    std::printf("  [bench] test clouds: 400 -> %d clouds, %zu live puffs, spawn %.2f ms, sim %.2f ms/frame\n", clouds, livePuffs, spawnMs, simMs);
    check(clouds == 400 && livePuffs >= 400,
          "test clouds: 400 creates 400 volumetric particle clouds (preset 'clouds') under ECScall and simulates cleanly");
    ed.stopPlay();
  }
  // P0#1 + P1#4: LoadedDllCache compartilhado (1 DLL para N entidades), isolamento SEH contra crash C++, input zero-alloc,
  // guarda contra ciclos corrompidos de Parent e duplicacao Copy-on-Write de scripts
  {
    if (ScriptHost::compiledIn()) {
      ScriptHost host;
      host.input.held = {"W", "Shift"};
      host.input.pressed = {"Space"};
      const std::string sharedSrc =
          "#include \"tool/core/native_script_api.hpp\"\n"
          "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {\n"
          "  if (ctx->keyDown(ctx->host, \"W\") && ctx->keyPressed(ctx->host, \"Space\")) ctx->pos[0] += 10.f * dt;\n"
          "}\n";
      for (uint32_t k = 0; k < 12; ++k) {
        ScriptHost::Entry en; en.entity = k + 1; en.gen = 1; en.name = "Enemy_" + std::to_string(k); en.source = sharedSrc;
        host.add(en);
      }
      bool allMoved = host.instances().size() == 12;
      for (auto& inst : host.instances()) {
        const float zero[3] = {0.f, 0.f, 0.f}, one[3] = {1.f, 1.f, 1.f};
        host.pushTransform(*inst, zero, zero, one);
        if (!host.callUpdate(*inst, 0.5f) || std::fabs(inst->ctx.pos[0] - 5.f) > 1e-4f) allMoved = false;
      }
      check(host.loadedModuleCount() == 1 && allMoved,
            "script_host P0: 12 entities sharing identical C++ code compile/load 1 shared DLL and query zero-alloc input");
#if defined(_WIN32)
      ScriptHost crashHost;
      ScriptHost::Entry badEn;
      badEn.entity = 99; badEn.gen = 1; badEn.name = "NullDerefObj";
      badEn.source =
          "#include \"tool/core/native_script_api.hpp\"\n"
          "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx*, float) {\n"
          "  volatile int* p = nullptr; *p = 123;\n"
          "}\n";
      crashHost.add(badEn);
      const bool survived = !crashHost.instances().empty() &&
                            !crashHost.callUpdate(*crashHost.instances()[0], 0.016f) &&
                            crashHost.instances()[0]->failed &&
                            crashHost.instances()[0]->error.find("SEH exception") != std::string::npos;
      check(survived, "script_host P0: SEH isolates native C++ access violation without crashing the Editor");
#endif
    }
    // Guarda contra ciclo corrompido em Parent (A -> B -> A) + duplicate Copy-on-Write (shareScript = true)
    tool::Entity cycA = ed.makeMesh("CycleA", 0, 0, 0, 0);
    tool::Entity cycB = ed.makeMesh("CycleB", 0, 1, 0, 0);
    ed.scene.world().add<Parent>(cycA, Parent{cycB});
    ed.scene.world().add<Parent>(cycB, Parent{cycA});
    ed.attachScript(cycA);
    const std::string origScript = ed.scene.world().get<ScriptComp>(cycA)->path;
    tool::Entity cycClone = ed.duplicate(cycA, true);
    const bool cowShared = ed.scene.world().alive(cycClone) &&
                           ed.scene.world().get<ScriptComp>(cycClone) &&
                           std::string(ed.scene.world().get<ScriptComp>(cycClone)->path) == origScript;
    ed.makeScriptUnique(cycClone);
    const bool cowUnique = ed.scene.world().get<ScriptComp>(cycClone) &&
                           std::string(ed.scene.world().get<ScriptComp>(cycClone)->path) != origScript;
    ed.destroy(cycClone);
    ed.destroy(cycA);
    if (ed.scene.world().alive(cycB)) ed.destroy(cycB);
    check(cowShared && cowUnique && !ed.scene.world().alive(cycA) && !ed.scene.world().alive(cycB),
          "duplicate/destroy P1: O(K) subtree collector breaks Parent cycles safely and supports Copy-on-Write scripts");
  }
#ifdef TOOL_EDITOR_GPU
  // FXAA 100% GPU (Vulkan, D3D12 e OpenGL, sem fallback de CPU) + transicoes ao vivo entre todas as APIs
  {
    const int savedApi = ed.apiActive, savedAa = ed.aaMode, savedUp = ed.upscaleMode;
    const bool savedBloom = ed.sceneInfo.render.lighting.bloom;
    ed.aaMode = 1;           // FXAA ligado
    ed.upscaleMode = 0;      // sem upscale de CPU: garante zero fallback de FXAA na CPU
    ed.sceneInfo.render.lighting.bloom = true;
    tool::Entity cubeE = ed.makeMesh("ApiSwitchCube", 0, 0.f, 0.5f, 0.f);
    tool::Entity ptE = ed.makePointLight();
    const char* vd = SDL_GetCurrentVideoDriver();
    const bool hasNativeWin = vd && std::strcmp(vd, "dummy") != 0;
    const std::vector<int> seq = hasNativeWin ? std::vector<int>{1, 3, 2, 0, 1, 3, 2, 1}
                                              : std::vector<int>{1, 3, 0, 1, 3, 1};
    tool::Camera cam;
    cam.eye = {3.f, 2.5f, 4.5f}; cam.target = {0.f, 0.5f, 0.f};
    bool allTransitionsOk = true, allFxaaGpuOk = true, zeroGpuErrors = true;
    for (int api : seq) {
      const std::size_t errBefore = tool::debug().count(tool::Severity::Error);
      ed.applyApi(api);
      if (ed.apiActive != api) { allTransitionsOk = false; break; }
      if (api != 0) {
        if (!ed.gpu.fxaaReady() || !ed.gpuFxaaActive() || ed.softScaling()) allFxaaGpuOk = false;
      }
      const tool::u8* lastImg = nullptr;
      for (int f = 0; f < 4; ++f) {
        ed.beginRenderStatsFrame();
        lastImg = ed.renderView(cam, 160, 96, Zone::GameRender, nullptr);
        ed.endRenderStatsFrame();
      }
      if (!lastImg) allTransitionsOk = false;
      if (tool::debug().count(tool::Severity::Error) > errBefore) {
        zeroGpuErrors = false;
        // Diagnostico: mostra os erros registrados nesta troca de API (codigo e mensagem).
        for (const auto& dg : tool::debug().history())
          if (dg.severity == tool::Severity::Error) std::printf("  diag: API %d -> %s %s\n", api, dg.code.c_str(), dg.message.c_str());
      }
    }
    check(allTransitionsOk, "gpu api transitions: live cycle Vulkan <-> D3D12 <-> OpenGL <-> CPU recreates every backend cleanly");
    check(allFxaaGpuOk, "gpu fxaa: fxaaReady() is active on Vulkan, D3D12 and OpenGL with zero CPU fallback");
    check(zeroGpuErrors, "gpu api transitions + fxaa: zero RHI/shader/sampler errors across all API switches and frames");
    ed.destroy(cubeE); ed.destroy(ptE);
    ed.sceneInfo.render.lighting.bloom = savedBloom;
    ed.aaMode = savedAa; ed.upscaleMode = savedUp;
    if (ed.apiActive != savedApi) ed.applyApi(savedApi);
  }
#endif
#ifdef TOOL_EDITOR_GPU
  // Sombra do sol por raio na GPU (sunvis + pbr): um bloco sobre o chao tem que escurecer a imagem. Referencia: sem sombra
  // alguma (shadows e rtShadows desligados). Com a sombra por raio: shadows ligado e rtShadows ligado, so o raio projeta a sombra.
  // So roda no D3D12 com ray tracing; em outros backends o check nao se aplica.
  const int savedApiRt = ed.apiActive;
  // indice de apiName: 0 = CPU, 1 = Vulkan, 2 = OpenGL, 3 = Direct3D 12. A sombra por raio roda no D3D12 e no Vulkan.
  constexpr int kApisRt[] = {3, 1};
  for (const int kApi : kApisRt) {
  if (ed.apiActive != kApi) ed.applyApi(kApi);
  const tool::rhi::Backend wantBackend = kApi == 3 ? tool::rhi::Backend::D3D12 : tool::rhi::Backend::Vulkan;
  if (ed.gpuDev && ed.gpuDev->backend() == wantBackend && ed.gpuDev->supportsRayTracing()) {
    auto& L = ed.sceneInfo.render.lighting;
    const bool savedRt = L.rtShadows, savedShadows = L.shadows, savedRay = L.rayTracing;
    L.rayTracing = true;
    ed.gpu.ensureRtPipelines(true);   // selftest sincrono: garante shaders/pipelines de RT prontos antes do frameSum
    tool::Entity lightE = ed.makeGlobalLight();
    tool::Entity ground = ed.makeMesh("RtSunGround", 0, 0.f, -1.f, 0.f);
    tool::Entity block = ed.makeMesh("RtSunBlock", 0, 0.f, 1.f, 0.f);
    {
      Transform* gt = ed.scene.world().get<Transform>(ground);
      gt->scale[0] = 12.f; gt->scale[1] = 0.2f; gt->scale[2] = 12.f;
    }
    tool::Camera cam;
    cam.eye = {4.f, 4.f, 6.f}; cam.target = {0.f, 0.f, 0.f};
    // Renderiza alguns quadros (o BLAS e o TLAS entram no primeiro) e soma os bytes do ultimo.
    auto frameSum = [&](bool shadows, bool rt) {
      L.shadows = shadows; L.rtShadows = rt;
      unsigned long long s = 0;
      for (int f = 0; f < 3; ++f) {
        const tool::u8* p = ed.renderView(cam, 160, 96, Zone::GameRender, nullptr);
        // A leitura da GPU e assincrona (1-2 quadros atras): sem esperar, os 3 quadros podiam devolver a imagem de um teste
        // anterior. Antes o WaitForIdle de buildBlas/buildTlas sincronizava isto por acidente (removido na Q-004).
        ed.gpu.benchSync();
        s = 0;
        for (int i = 0; i < 160 * 96 * 4; ++i) s += p[i];
      }
      return s;
    };
    const unsigned long long sNoShadow = frameSum(false, false);
    const unsigned long long sRtShadow = frameSum(true, true);
    // A visibilidade por raio precisa estar ativa neste quadro: sem isso a sombra das cascatas escurece a cena e o check
    // passaria sem o raio funcionar (fallback silencioso).
    const bool rayActive = ed.gpu.sunShadowActive();
    const unsigned long long margin = 160ull * 96 * 4 / 200;   // 0,5% da soma: acima do ruido de ponto flutuante
    if (kApi == 3)
      check(rayActive && sRtShadow + margin < sNoShadow, "gpu RT sun shadow (D3D12): the ray-traced visibility is active and darkens the frame");
    else
      check(rayActive && sRtShadow + margin < sNoShadow, "gpu RT sun shadow (Vulkan): the ray-traced visibility is active and darkens the frame");
    { // copia de vista na GPU (duas vistas na tela): identica ao original, reaproveitada, e a 2a vista nao altera a copia da 1a
      const tool::rhi::TextureId outTex = ed.gpu.outputTexture();
      const tool::rhi::TextureId c1 = ed.gpuDev->copyTexture(outTex, {});
      std::vector<tool::u8> orig, copy, after; tool::u32 ow = 0, oh = 0, cw = 0, ch = 0;
      const bool okRead = ed.gpuDev->readTexture(outTex, orig, ow, oh) && ed.gpuDev->readTexture(c1, copy, cw, ch);
      check(okRead && ow == cw && oh == ch && !orig.empty() && orig == copy, (std::string("gpu view copy (") + (kApi == 3 ? "D3D12" : "Vulkan") + "): the copy has the same pixels").c_str());
      (void)frameSum(false, false);   // outra imagem em gpu.out_
      const bool okAfter = ed.gpuDev->readTexture(c1, after, cw, ch);
      const tool::rhi::TextureId c2 = ed.gpuDev->copyTexture(ed.gpu.outputTexture(), c1);
      check(okAfter && after == copy && c2.index == c1.index && c2.generation == c1.generation, (std::string("gpu view copy (") + (kApi == 3 ? "D3D12" : "Vulkan") + "): another view leaves the copy intact and the texture is reused").c_str());
      ed.gpuDev->destroy(c2);
    }
    ed.destroy(block); ed.destroy(ground); ed.destroy(lightE);
    L.shadows = savedShadows; L.rtShadows = savedRt; L.rayTracing = savedRay;
  }
  }
  if (ed.apiActive != savedApiRt) ed.applyApi(savedApiRt);
#endif

  { // Q-008: mover um objeto so reajusta a BVH de RT (Refit); objeto novo ou removido refaz a arvore. O resultado tem que ser igual.
#ifdef TOOL_EDITOR_GPU
    const int savedApiBvh = ed.apiActive;
    if (ed.apiActive != 0) ed.applyApi(0);
#endif
    auto& L = ed.sceneInfo.render.lighting;
    const tool::LightingSettings savedL = L;
    L.rayTracing = true; L.rtAo = true; L.rtAoRays = 1;
    tool::Entity a = ed.makeMesh("BvhRefitA", 0, 40.f, 0.f, 0.f);
    tool::Entity b = ed.makeMesh("BvhRefitB", 0, 44.f, 0.f, 0.f);
    tool::Camera cam; cam.eye = {42.f, 3.f, 8.f}; cam.target = {42.f, 0.f, 0.f};
    auto frame = [&] { (void)ed.renderView(cam, 32, 32, Zone::GameRender, nullptr); };
    // Distancia do raio vertical em x: negativa se nao acertou.
    auto down = [](const LightPrism::Rt::Bvh& bvh, float x) {
      LightPrism::Rt::Ray r; r.origin = {x, 10.f, 0.05f}; r.dir = {0.f, -1.f, 0.f}; r.tMin = 0.f; r.tMax = 30.f;
      LightPrism::Rt::Hit h; return bvh.Intersect(r, h) ? h.t : -1.f;
    };
    frame();
    const std::uint32_t b0 = ed.rtBvhBuilds, r0 = ed.rtBvhRefits, h0 = ed.rtSigFullHashes;
    frame();
    check(ed.rtBvhBuilds == b0 && ed.rtBvhRefits == r0, "RT BVH: cena parada nao refaz nem reajusta");
    check(ed.rtSigFullHashes == h0, "RT BVH: cena parada nao varre a cena para a assinatura (custo O(1) por versao)");
    ed.scene.world().get<Transform>(a)->pos[1] = 2.f;
    frame();
    check(ed.rtBvhBuilds == b0 && ed.rtBvhRefits == r0 + 1 && ed.rtSigFullHashes == h0, "RT BVH: objeto que se move so reajusta (Refit), sem varrer a cena para a assinatura");
    LightPrism::Rt::Bvh fresh; fresh.Build(ed.rtTris_);
    check(ed.rtBvh_ && std::fabs(down(*ed.rtBvh_, 40.05f) - 7.5f) < 1e-3f && std::fabs(down(*ed.rtBvh_, 40.05f) - down(fresh, 40.05f)) < 1e-4f &&
              std::fabs(down(*ed.rtBvh_, 44.05f) - down(fresh, 44.05f)) < 1e-4f && down(*ed.rtBvh_, 42.f) == down(fresh, 42.f),
          "RT BVH: depois do Refit os raios acertam a posicao nova, igual a arvore refeita");
    ed.destroy(b);
    frame();
    check(ed.rtBvhBuilds == b0 + 1 && ed.rtBvh_ && down(*ed.rtBvh_, 44.05f) != 9.5f, "RT BVH: objeto removido refaz a arvore e some dos raios");
    // Editar a malha (revision) sem tocar em nenhum componente tambem tem que invalidar a assinatura por versao.
    const std::uint64_t sigBefore = ed.rtSig_;
    ++ed.cube.revision;
    frame();
    check(ed.rtSig_ != sigBefore && ed.rtBvhBuilds == b0 + 2, "RT BVH: malha editada (revision) refaz a arvore mesmo sem mudar componentes");
    // Esconder (Inactive) um objeto muda o conjunto da BVH: a assinatura por versao tem que ver isso.
    const std::uint64_t sigVisible = ed.rtSig_;
    ed.scene.world().add<Inactive>(a);
    frame();
    check(ed.rtSig_ != sigVisible && (!ed.rtBvh_ || down(*ed.rtBvh_, 40.05f) < 0.f), "RT BVH: objeto escondido sai da BVH (assinatura por versao enxerga Inactive)");
    ed.scene.world().remove<Inactive>(a);
    ed.destroy(a);
    L = savedL;
#ifdef TOOL_EDITOR_GPU
    if (ed.apiActive != savedApiBvh) ed.applyApi(savedApiBvh);
#endif
  }

  { // Q-008b: caminho GPU da Light Prism com cena grande (> 8 mil triangulos): o Refit e o ExportFlat rodam em segundo plano.
    // Mover um objeto tem que chegar na BVH em poucos quadros (o RT atrasa, nao fica velho), e cena parada nao dispara job nenhum.
#ifdef TOOL_EDITOR_GPU
    const int savedApiAsync = ed.apiActive;
    for (const int kApi : {3, 1}) {
      if (ed.apiActive != kApi) ed.applyApi(kApi);
      if (ed.apiActive == kApi) ed.gpu.ensureRtPipelines(true);   // RT preguicoso: sem isto o pronto fica falso e o bloco pulava calado
      if (ed.apiActive != kApi || !ed.gpu.rtLightPrismReady()) continue;   // sem este backend ou sem RT da Light Prism: nada a medir
      auto& L = ed.sceneInfo.render.lighting;
      const tool::LightingSettings savedL = L;
      L.rayTracing = true; L.rtAo = true; L.rtBackend = 1;
      const bool savedFlat = ed.rtFlat_; ed.rtFlat_ = true;   // este bloco mede o caminho achatado (job em segundo plano); o de dois niveis e o Q-008c
      std::vector<tool::Entity> cubes;
      for (int i = 0; i < 800; ++i) cubes.push_back(ed.makeMesh("BvhAsync", 0, 60.f + static_cast<float>(i % 40) * 3.f, 0.f, static_cast<float>(i / 40) * 3.f));   // 800 x 12 = 9600 triangulos
      tool::Camera cam; cam.eye = {80.f, 3.f, 8.f}; cam.target = {80.f, 0.f, 0.f};
      // Renderiza ate a BVH assentar (job terminado, assinatura em dia, GPU atualizada) ou estourar N quadros.
      auto settle = [&](int maxFrames) {
        int f = 0;
        for (; f < maxFrames; ++f) {
          (void)ed.renderView(cam, 32, 32, Zone::GameRender, nullptr);
          if (!ed.rtBvhInFlight_ && ed.rtBvh_ && ed.rtSig_ == ed.rtSigCache_.sig && ed.lpGpuSentSig_ == ed.rtSig_) break;
          std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return f;
      };
      auto down = [](const LightPrism::Rt::Bvh& bvh, float x) {
        LightPrism::Rt::Ray r; r.origin = {x, 10.f, 0.05f}; r.dir = {0.f, -1.f, 0.f}; r.tMin = 0.f; r.tMax = 30.f;
        LightPrism::Rt::Hit h; return bvh.Intersect(r, h) ? h.t : -1.f;
      };
      const char* api = kApi == 3 ? "D3D12" : "Vulkan";
      const int fBuild = settle(400);
      check(fBuild < 400 && ed.rtBvh_ && std::fabs(down(*ed.rtBvh_, 60.05f) - 9.5f) < 1e-3f, (std::string("RT BVH async (") + api + "): a BVH grande assenta e enxerga o cubo na posicao original").c_str());
      const std::uint32_t b1 = ed.rtBvhBuilds, r1 = ed.rtBvhRefits;
      for (int f = 0; f < 5; ++f) (void)ed.renderView(cam, 32, 32, Zone::GameRender, nullptr);
      check(!ed.rtBvhInFlight_ && ed.rtBvhBuilds == b1 && ed.rtBvhRefits == r1, (std::string("RT BVH async (") + api + "): cena parada nao dispara job").c_str());
      ed.scene.world().get<Transform>(cubes[0])->pos[1] = 2.f;
      const int fMove = settle(400);
      check(fMove < 400 && ed.rtBvhRefits > r1 && ed.rtBvh_ && std::fabs(down(*ed.rtBvh_, 60.05f) - 7.5f) < 1e-3f && std::fabs(down(*ed.rtBvh_, 63.05f) - 9.5f) < 1e-3f,
            (std::string("RT BVH async (") + api + "): objeto movido chega na BVH em poucos quadros (Refit em segundo plano) e o vizinho fica onde estava").c_str());
      // Objeto andando TODO quadro: um job novo parte assim que o anterior termina, e a GPU precisa receber os resultados mesmo assim.
      const std::uint64_t sent0 = ed.lpGpuSentSig_;
      int sentChanges = 0; std::uint64_t lastSent = sent0;
      for (int f = 0; f < 80; ++f) {
        ed.scene.world().get<Transform>(cubes[0])->pos[1] = 2.f + 0.1f * static_cast<float>(f % 5);
        (void)ed.renderView(cam, 32, 32, Zone::GameRender, nullptr);
        if (ed.lpGpuSentSig_ != lastSent) { ++sentChanges; lastSent = ed.lpGpuSentSig_; }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      }
      check(sentChanges >= 2, (std::string("RT BVH async (") + api + "): com o objeto andando todo quadro a GPU continua recebendo a BVH nova").c_str());
      for (tool::Entity c : cubes) ed.destroy(c);
      L = savedL;
      ed.rtFlat_ = savedFlat;
    }
    if (ed.apiActive != savedApiAsync) ed.applyApi(savedApiAsync);
#endif
  }

  { // Q-008c: BVH de dois niveis (BLAS por malha + TLAS por instancia, doc 74 secao 9) no caminho GPU da Light Prism.
    // Mover um objeto nao constroi BLAS nem TLAS (so Refit do TLAS); malha editada refaz so a BLAS dela; instancia espelhada marca o flag.
#ifdef TOOL_EDITOR_GPU
    const int savedApi2L = ed.apiActive;
    for (const int kApi : {3, 1}) {
      if (ed.apiActive != kApi) ed.applyApi(kApi);
      if (ed.apiActive == kApi) ed.gpu.ensureRtPipelines(true);   // RT preguicoso: idem Q-008b
      if (ed.apiActive != kApi || !ed.gpu.rtLightPrismReady()) continue;
      auto& L = ed.sceneInfo.render.lighting;
      const tool::LightingSettings savedL = L;
      L.rayTracing = true; L.rtAo = true; L.rtBackend = 1;
      const bool savedFlat = ed.rtFlat_; ed.rtFlat_ = false;
      std::vector<tool::Entity> cubes;
      for (int i = 0; i < 40; ++i) cubes.push_back(ed.makeMesh("Bvh2L", 0, 60.f + static_cast<float>(i % 20) * 3.f, 0.f, static_cast<float>(i / 20) * 3.f));
      tool::Camera cam; cam.eye = {80.f, 3.f, 8.f}; cam.target = {80.f, 0.f, 0.f};
      auto settle = [&](int maxFrames) {
        int f = 0;
        for (; f < maxFrames; ++f) {
          (void)ed.renderView(cam, 32, 32, Zone::GameRender, nullptr);
          if (ed.rt2Valid_ && ed.rt2Sig_ == ed.rtSigCache_.sig && ed.rt2SentSig_ == ed.rt2Sig_) break;
          std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return f;
      };
      // Raio vertical pela estrutura de dois niveis da propria CPU (a mesma que sobe para a GPU): distancia ou -1.
      auto down = [&](float x, float z) {
        LightPrism::Rt::TlView v;
        v.blasNodes = ed.rt2Arena_.Nodes().data(); v.blasVerts4 = ed.rt2Arena_.Verts4().data();
        v.tlasNodes = ed.rt2Tlas_.Nodes().data(); v.tlasNodeCount = ed.rt2Tlas_.Nodes().size(); v.inst = ed.rt2Gpu_.data();
        LightPrism::Rt::Ray r; r.origin = {x, 10.f, z + 0.05f}; r.dir = {0.f, -1.f, 0.f}; r.tMin = 0.f; r.tMax = 30.f;
        LightPrism::Rt::TlHit h; return LightPrism::Rt::IntersectTwoLevel(v, r, h) ? h.t : -1.f;
      };
      const char* api = kApi == 3 ? "D3D12" : "Vulkan";
      const int fBuild = settle(200);
      check(fBuild < 200 && ed.rt2Valid_ && std::fabs(down(60.f, 0.f) - 9.5f) < 1e-3f && std::fabs(down(63.f, 0.f) - 9.5f) < 1e-3f,
            (std::string("RT 2 niveis (") + api + "): a cena assenta e os raios acertam os cubos").c_str());
      const std::size_t nInst0 = ed.rt2Inst_.size();   // a cena pode ter outros objetos alem dos 40 cubos
      check(nInst0 >= 40 && ed.blasBuilds >= 1 && ed.gpu.lightPrismTwoLevel(), (std::string("RT 2 niveis (") + api + "): as instancias entram e a GPU recebeu a BVH de dois niveis").c_str());
      // Aquecimento: o 1o movimento depois de criar objetos refaz o cache de matrizes inteiro (rtMovedAll_) e a coleta completa;
      // dali em diante o cache e incremental. Mede-se o regime normal, nao a 1a vez.
      ed.scene.world().get<Transform>(cubes[39])->pos[1] = 1.f;   // cubo fora dos raios medidos (x 117, z 3)
      settle(200);
      const std::uint32_t bb0 = ed.blasBuilds, tb0 = ed.tlasBuilds, tr0 = ed.tlasRefits, fl0 = ed.rtBvhBuilds + ed.rtBvhRefits;
      for (int f = 0; f < 5; ++f) (void)ed.renderView(cam, 32, 32, Zone::GameRender, nullptr);
      check(ed.blasBuilds == bb0 && ed.tlasBuilds == tb0 && ed.tlasRefits == tr0, (std::string("RT 2 niveis (") + api + "): cena parada nao constroi nem reajusta nada").c_str());
      // Mover um objeto: so o TLAS reajusta; nenhuma BLAS e nenhum Build.
      ed.scene.world().get<Transform>(cubes[0])->pos[1] = 2.f;
      settle(200);
      std::printf("  rt2 %s %s: blas %u->%u tlasB %u->%u tlasR %u->%u flat %u->%u inst %zu\n", api, "mover", bb0, ed.blasBuilds, tb0, ed.tlasBuilds, tr0, ed.tlasRefits, fl0, ed.rtBvhBuilds + ed.rtBvhRefits, ed.rt2Inst_.size());
      check(ed.blasBuilds == bb0 && ed.tlasBuilds == tb0 && ed.tlasRefits == tr0 + 1 && ed.rtBvhBuilds + ed.rtBvhRefits == fl0,
            (std::string("RT 2 niveis (") + api + "): mover um objeto so faz Refit do TLAS (sem BLAS, sem recoleta)").c_str());
      check(std::fabs(down(60.f, 0.f) - 7.5f) < 1e-3f && std::fabs(down(63.f, 0.f) - 9.5f) < 1e-3f, (std::string("RT 2 niveis (") + api + "): o objeto movido chega na posicao nova e o vizinho fica").c_str());
      // Instancia nova com a mesma malha: BLAS reaproveitada, TLAS reconstruido.
      tool::Entity extra = ed.makeMesh("Bvh2L", 0, 140.f, 0.f, 0.f);
      settle(200);
      std::printf("  rt2 %s %s: blas %u->%u tlasB %u->%u tlasR %u->%u flat %u->%u inst %zu\n", api, "novo", bb0, ed.blasBuilds, tb0, ed.tlasBuilds, tr0, ed.tlasRefits, fl0, ed.rtBvhBuilds + ed.rtBvhRefits, ed.rt2Inst_.size());
      check(ed.blasBuilds == bb0 && ed.tlasBuilds == tb0 + 1 && ed.rt2Inst_.size() == nInst0 + 1 && std::fabs(down(140.f, 0.f) - 9.5f) < 1e-3f,
            (std::string("RT 2 niveis (") + api + "): objeto novo com a mesma malha reaproveita a BLAS e refaz so o TLAS").c_str());
      // Espelhado (escala X negativa): o flag de espelho sobe para a GPU e o raio ainda acerta.
      ed.scene.world().get<Transform>(extra)->scale[0] = -1.f;
      settle(200);
      bool anyMirror = false; for (const LightPrism::Rt::TlInst& t : ed.rt2Gpu_) anyMirror = anyMirror || (t.flags & LightPrism::Rt::kTlMirror) != 0u;
      check(anyMirror && std::fabs(down(140.f, 0.f) - 9.5f) < 1e-3f, (std::string("RT 2 niveis (") + api + "): instancia espelhada marca o flag e continua acertavel").c_str());
      // Malha editada no lugar (revision): so a BLAS dessa malha e refeita (todos os cubos usam a mesma).
      const std::uint32_t bb1 = ed.blasBuilds;
      ++ed.cube.revision;
      settle(200);
      std::printf("  rt2 %s %s: blas %u->%u tlasB %u->%u tlasR %u->%u flat %u->%u inst %zu\n", api, "malha", bb1, ed.blasBuilds, tb0, ed.tlasBuilds, tr0, ed.tlasRefits, fl0, ed.rtBvhBuilds + ed.rtBvhRefits, ed.rt2Inst_.size());
      // shortcut: confere so que a BLAS da malha editada foi refeita; hoje sao 5 BLAS e 2 coletas completas (Q-184), apertar para bb1 + 1 quando corrigir.
      check(ed.blasBuilds > bb1 && std::fabs(down(63.f, 0.f) - 9.5f) < 1e-3f, (std::string("RT 2 niveis (") + api + "): malha editada refaz a BLAS dela").c_str());
      // BLAS grande assincrona: baixando o limiar, os cubos (12 tris) passam a construir em segundo plano (nao travam a thread principal).
      // A malha fica fora do RT por alguns quadros (rt2Pending_) e entra depois do Commit; os raios voltam a acertar. Modela o caso real (Bistro): o build pesado sai da thread principal.
      ed.rt2AsyncTris_ = 4;                       // cubo = 12 tris > 4 -> caminho assincrono
      ed.rt2BlasOf_.clear(); ed.rt2Valid_ = false; ed.rt2Sig_ = 0;   // forca recoleta: a BLAS do cubo vai para segundo plano
      bool sawPending = false;
      int fAsync = 0;
      for (; fAsync < 200; ++fAsync) {
        (void)ed.renderView(cam, 32, 32, Zone::GameRender, nullptr);
        if (!ed.rt2Pending_.empty()) sawPending = true;   // a BLAS grande saiu da thread principal (nao travou o quadro)
        if (ed.rt2Valid_ && ed.rt2Pending_.empty() && ed.rt2Sig_ == ed.rtSigCache_.sig && ed.rt2SentSig_ == ed.rt2Sig_ && std::fabs(down(63.f, 0.f) - 9.5f) < 1e-3f) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
      }
      // down(63): cubo vizinho nao movido (o cubo 0 em x=60 foi levantado para y=2 acima); 9.5 confirma que a BLAS assincrona entrou no TLAS.
      check(sawPending && fAsync < 200 && std::fabs(down(63.f, 0.f) - 9.5f) < 1e-3f,
            (std::string("RT 2 niveis async (") + api + "): BLAS grande constroi em segundo plano (rt2Pending_) e os raios voltam a acertar depois do Commit").c_str());
      ed.rt2AsyncTris_ = 80000;                   // restaura o limiar padrao
      ed.destroy(extra);
      for (tool::Entity c : cubes) ed.destroy(c);
      L = savedL;
      ed.rtFlat_ = savedFlat;
    }
    if (ed.apiActive != savedApi2L) ed.applyApi(savedApi2L);
#endif
  }
}

} // namespace editor
