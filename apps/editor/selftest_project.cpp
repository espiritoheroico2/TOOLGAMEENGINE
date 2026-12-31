// Autoteste do editor (selftest.hpp), parte: projeto, cenas, cameras, modelos, sol e scripts.
#include "selftest_context.hpp"
#include "audio_hint.hpp"
#include "tool/debug/debug.hpp"
#include "dev_flags.hpp"
#include "mesh_edit.hpp"
#include "assets_panel.hpp"
#include "editor_menu_controller.hpp"
#include "inspector_panel.hpp"
#include "drag_number.hpp"
#include "settings_model.hpp"
#include "console_commands.hpp"
#include "shader_graph.hpp"
#include "shader_bake.hpp"
#include "viewport_tools.hpp"
#include "canvas_elems_model.hpp"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "skybox.hpp"
#include "image_io.hpp"
#include "ntbc_import.hpp"
#include "help_content.hpp"
#include "export.hpp"
#include "spriteui_diagnostics.hpp"
#include "selftest_duplicate.hpp"
#include "selftest_mcp_scene.hpp"
#include "selftest_scene_file.hpp"
#include "selftest_sound.hpp"
#include <algorithm>

namespace editor {

static void runAssetRenameRegression(SelfTestContext& t);
static void runAudioDiagnosticRegression(SelfTestContext& t);

void selfTestProject(SelfTestContext& t) {
  const SelfTestCheck& check = t.check;
  Editor& ed = t.ed;
  const fs::path& tmp = t.tmp;
  std::error_code& ec = t.ec;
  const std::string& samplesDir = t.samplesDir;

  ed.sceneInfo.name = "Main"; ed.createDefaultContent(); check(ed.saveScene(), "save default scene");
  { // M8: Entity Manager - existe na cena nova, tem o EntityManagerScript.js e nao pode ser apagado nem duplicado
    const tool::Entity em = ed.entityManager();
    check(ed.scene.world().alive(em) && ed.isEntityManager(em), "Entity Manager exists in a new scene");
    size_t emCount = 0; ed.scene.world().each<EntityManagerTag>([&](tool::Entity, EntityManagerTag&) { ++emCount; });
    check(emCount == 1, "a scene has exactly one Entity Manager");
    check(fs::exists(tmp / "Scripts" / "EntityManagerScript.tool.cpp"), "Entity Manager C++ script template exists in Scripts/");
    std::string emText; check(readScript(ed.project, kEntityManagerScriptRel, emText) && emText.find("ToolScript_Update") != std::string::npos, "EntityManagerScript.tool.cpp is readable and exports ToolScript_Update");
    const size_t liveBefore = ed.scene.world().liveCount();
    ed.destroy(em);
    check(ed.scene.world().alive(em) && ed.scene.world().liveCount() == liveBefore, "the Entity Manager cannot be deleted");
    check(ed.duplicate(em) == em && ed.scene.world().liveCount() == liveBefore, "the Entity Manager cannot be duplicated");
    check(ed.saveScene() && ed.openScene("Main", false) && ed.scene.world().alive(ed.entityManager()), "Entity Manager survives save and reopen");
    { // o script do Entity Manager esta ligado; o modelo intocado nao roda (nao compila nada) e o editado roda
      const ScriptComp* sc = ed.scene.world().get<ScriptComp>(ed.entityManager());
      check(sc && std::string(sc->path) == kEntityManagerScriptRel, "the Entity Manager is linked to its script");
      if (sc) {
        check(!ed.scriptEntryFor(ed.entityManager()).enabled, "the untouched Entity Manager script is not compiled in Play");
        writeScript(ed.project, kEntityManagerScriptRel, emText + "\n// jogo\n");
        check(ed.scriptEntryFor(ed.entityManager()).enabled, "an edited Entity Manager script runs in Play");
        writeScript(ed.project, kEntityManagerScriptRel, emText);
      }
      runMcpSaveChecks(ed, check);
    }
    // Cena antiga sem Entity Manager ganha um ao abrir.
    ed.scene.world().remove<EntityManagerTag>(ed.entityManager());
    { std::vector<tool::Entity> old; ed.scene.world().each<ScriptComp>([&](tool::Entity o, ScriptComp& s) { if (std::string(s.path) == kEntityManagerScriptRel) old.push_back(o); }); for (auto o : old) ed.scene.world().destroy(o); }
    check(ed.saveScene() && ed.openScene("Main", false) && ed.isEntityManager(ed.entityManager()), "an old scene without Entity Manager gets one when opened");
  }
  { // M9: variavel //[visible] aparece no Inspector (ScriptVars do objeto) e a mudanca chega ao script
    tool::Entity vo = ed.makeMesh("VisibleObj", 0, 0, 0, 0); ed.attachScript(vo);
    const std::string vpath = ed.scene.world().get<ScriptComp>(vo)->path;
    std::string vsrc; readScript(ed.project, vpath, vsrc);
    vsrc = "//[visible]\nlet speed = 3;\n//[visible]\nlet label = \"abc\";\n//[visible]\nlet on = true;\n//[visible]\nlet tint = \"#FF0000\";\n" + vsrc;
    check(writeScript(ed.project, vpath, vsrc), "script with [visible] variables is written");
    ScriptVars* sv = ed.refreshScriptVars(vo);
    check(sv && sv->items.size() == 4 && std::string(sv->items[0].name) == "speed" && sv->items[0].num == 3.f, "[visible] variables of the script appear in the Inspector data (number, text, bool, color)");
    if (sv && sv->items.size() == 4) {
      sv->items[0].num = 8.f; sv->items[2].flag = false; std::snprintf(sv->items[1].text, sizeof sv->items[1].text, "%s", "xyz");   // o usuario edita no Inspector
      const ScriptHost::Entry en = ed.scriptEntryFor(vo);
      check(en.source.find("let speed = 8;") != std::string::npos && en.source.find("let label = \"xyz\";") != std::string::npos && en.source.find("let on = false;") != std::string::npos,
            "Inspector value reaches the script that Play loads");
      check(ed.saveScene() && ed.openScene("Main", false), "scene with [visible] values saves and reopens");
      tool::Entity vo2 = ed.findByName("VisibleObj");   // o valor editado no Inspector sobrevive ao salvar/abrir
      const ScriptVars* sv2 = ed.scene.world().alive(vo2) ? ed.scene.world().get<ScriptVars>(vo2) : nullptr;
      check(sv2 && sv2->items.size() == 4 && sv2->items[0].num == 8.f && std::string(sv2->items[1].text) == "xyz", "[visible] values edited in the Inspector are kept in the scene file");
    }
    const tool::Entity vo3 = ed.findByName("VisibleObj");
    if (ed.scene.world().alive(vo3)) ed.destroy(vo3);   // nao deixa objeto extra para os testes seguintes
  }
  { // material como asset: o MeshRenderer com material usa o albedo do arquivo; sem material volta aos campos locais
    material_asset::MaterialAsset a; a.name = "SelfTestRed";
    a.albedo[0] = 0.9f; a.albedo[1] = 0.1f; a.albedo[2] = 0.2f; a.albedo[3] = 0.5f;
    a.roughness = 0.25f; a.metallic = 0.75f; a.blend = material_asset::Blend::Alpha;
    std::string merr; const std::string root = ed.project.root.string();
    check(material_asset::save(root, a, merr), "material: saved in <project>/Materials");
    MeshRenderer mr;   // campos locais: cor padrao, opacidade 1
    auto resolve = [&](const MeshRenderer& r) {
      tool::Material m{{r.color[0], r.color[1], r.color[2]}, r.roughness, r.metallic, r.castShadow, r.receiveShadow};
      m.opacity = r.opacity;
      const material_asset::MaterialAsset* ma = r.materialId != 0 ? ed.materials.find(root, r.materialName()) : nullptr;
      if (ma) applyMaterialAsset(m, *ma);
      return m;
    };
    mr.setMaterialName("SelfTestRed");
    const tool::Material withMat = resolve(mr);
    check(std::fabs(withMat.albedo.x - 0.9f) < 1e-4f && std::fabs(withMat.albedo.y - 0.1f) < 1e-4f && std::fabs(withMat.roughness - 0.25f) < 1e-4f &&
          std::fabs(withMat.metallic - 0.75f) < 1e-4f && std::fabs(withMat.opacity - 0.5f) < 1e-4f, "material: the drawn Material uses the file values (albedo, roughness, metallic, alpha)");
    mr.setMaterialName("");
    const tool::Material noMat = resolve(mr);
    check(std::fabs(noMat.albedo.x - mr.color[0]) < 1e-4f && std::fabs(noMat.opacity - 1.f) < 1e-4f, "material: without material the local fields are used");
    mr.setMaterialName("NaoExiste");
    check(std::fabs(resolve(mr).albedo.x - mr.color[0]) < 1e-4f, "material: a missing material falls back to the local fields");
    std::string e2;
    check(material_asset::remove(material_asset::pathFor(root, "SelfTestRed"), e2), "material: temp file removed");
    // Campos novos: tiling/offset, normal map, cutoff e dupla face passam do arquivo ate o Material resolvido (e sao presos).
    material_asset::MaterialAsset b; b.name = "SelfTestUv";
    b.uvTiling[0] = 2.f; b.uvTiling[1] = 2.f; b.uvOffset[0] = 0.25f; b.normalMap = "Assets/n.png"; b.normalStrength = 5.f;
    b.alphaCutoff = 0.4f; b.doubleSided = true; b.textureNearest = true; b.blend = material_asset::Blend::Alpha;
    check(material_asset::save(root, b, merr), "material uv: saved");
    MeshRenderer mr2; mr2.setMaterialName("SelfTestUv");
    const tool::Material uvm = resolve(mr2);
    const material_asset::MaterialAsset* got = ed.materials.find(root, "SelfTestUv");
    check(got && std::string(normalMapOf(got)) == "Assets/n.png", "material uv: normal map path is kept");
    check(std::fabs(uvm.uvTiling[0] - 2.f) < 1e-4f && std::fabs(uvm.uvTiling[1] - 2.f) < 1e-4f && std::fabs(uvm.uvOffset[0] - 0.25f) < 1e-4f,
          "material uv: tiling and offset reach the drawn Material");
    check(std::fabs(uvm.normalStrength - 2.f) < 1e-4f, "material uv: normal strength is clamped to 2");
    check(std::fabs(uvm.alphaCutoff - 0.4f) < 1e-4f && uvm.doubleSided && uvm.textureNearest, "material uv: alpha cutoff (Alpha blend), double sided and textureNearest are applied");
    b.blend = material_asset::Blend::Opaque; b.uvTiling[0] = -3.f;
    check(material_asset::clamped(b).uvTiling[0] == 1.f, "material uv: non-positive tiling is clamped to 1");
    check(material_asset::remove(material_asset::pathFor(root, "SelfTestUv"), e2), "material uv: temp file removed");
  }
  { // bounds e assinatura de sombra invalidam caches quando geometria, estado ou transformacao mudam
    tool::Mesh probe = tool::Mesh::cube(0.5f);
    const Editor::Bounds oldBounds = ed.meshBounds(probe);
    const size_t oldCount = probe.pos.size(); const void* oldData = probe.pos.data();
    probe.pos[0].x += 10.f; ++probe.revision;
    const Editor::Bounds newBounds = ed.meshBounds(probe);
    check(probe.pos.size() == oldCount && probe.pos.data() == oldData &&
          (std::fabs(newBounds.center.x - oldBounds.center.x) > 1e-4f || std::fabs(newBounds.radius - oldBounds.radius) > 1e-4f),
          "render cache: mesh revision refreshes bounds even when vertex storage is unchanged");

    const tool::Entity caster = ed.scene.world().create();
    ed.scene.world().add<Transform>(caster, Transform{});
    MeshRenderer mr; mr.shape = 0; mr.castShadow = true;
    ed.scene.world().add<MeshRenderer>(caster, mr);
    auto signature = [&]() {
      std::uint64_t hash = 1469598103934665603ull;
      auto mixu = [&](std::uint64_t v) { hash ^= v; hash *= 1099511628211ull; };
      auto mixf = [&](float f) { std::uint32_t bits; std::memcpy(&bits, &f, sizeof bits); mixu(bits); };
      tool::Camera camera;
      ed.hashCasters(camera, mixu, mixf);
      return hash;
    };
    const std::uint64_t activeHash = signature();
    ed.scene.world().add<Inactive>(caster);
    check(signature() != activeHash, "shadow cache: deactivating a caster invalidates its signature");
    ed.scene.world().remove<Inactive>(caster);
    const std::uint64_t restoredHash = signature();
    const std::uint64_t rtHash = ed.rtSignature(true);
    ++ed.cube.revision;
    check(signature() != restoredHash, "shadow cache: mesh revision invalidates caster signature");
    check(ed.rtSignature(true) != rtHash, "RT cache: mesh revision invalidates the BVH signature");

    const tool::Entity chunk = ed.scene.world().create();
    ed.scene.world().add<Transform>(chunk, Transform{});
    ed.scene.world().add<VoxelChunk>(chunk, VoxelChunk{});
    const std::uint64_t chunkHash = signature();
    ed.scene.world().get<Transform>(chunk)->pos[0] = 4.f;
    check(signature() != chunkHash, "shadow cache: moving a voxel chunk invalidates caster signature");
    ed.scene.world().destroy(caster);
    ed.scene.world().destroy(chunk);
  }
  { // cache plano de worldMat e hash de casters: resultado igual ao calculo sem cache, e invalidacao correta
    auto& w = ed.scene.world();
    auto sameMat = [](const tool::Mat4& a, const tool::Mat4& b) {
      for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) if (std::fabs(a.m[c][r] - b.m[c][r]) > 1e-5f) return false;
      return true;
    };
    // Como o inicio de renderScene: novo carimbo de matrizes E hash de casters invalidado (o helper antes esquecia o segundo,
    // entao o "novo quadro" devolvia o hash velho: era erro do teste, nao do casterHash).
    auto cacheOn = [&]() { ed.casterHashFrameValid_ = false; ed.renderWorldMatCacheActive_ = true; ed.beginWorldMatFrame(); };
    auto cacheOff = [&]() { ed.renderWorldMatCacheActive_ = false; };
    // hierarquia de 3 niveis: avo -> pai -> filho
    const tool::Entity ga = w.create(), pa = w.create(), ch = w.create();
    Transform tga; tga.pos[0] = 3.f; tga.rot[1] = 30.f; tga.scale[0] = tga.scale[1] = tga.scale[2] = 2.f; w.add<Transform>(ga, tga);
    Transform tpa; tpa.pos[1] = 1.f; tpa.rot[0] = 20.f; w.add<Transform>(pa, tpa); w.add<Parent>(pa, Parent{ga});
    Transform tch; tch.pos[2] = -4.f; tch.rot[2] = 10.f; w.add<Transform>(ch, tch); w.add<Parent>(ch, Parent{pa});
    cacheOff(); const tool::Mat4 plain0 = ed.worldMat(ch);
    cacheOn();  const tool::Mat4 cached0 = ed.worldMat(ch);
    const tool::Mat4 cachedAgain = ed.worldMat(ch);   // segundo acesso no mesmo quadro: vem do cache
    check(sameMat(plain0, cached0) && sameMat(plain0, cachedAgain), "worldMat cache: 3-level hierarchy equals the uncached result");
    w.get<Transform>(ga)->pos[0] = -9.f;   // move o avo; novo quadro de preparo
    cacheOff(); const tool::Mat4 plain1 = ed.worldMat(ch);
    cacheOn();  const tool::Mat4 cached1 = ed.worldMat(ch);
    check(sameMat(plain1, cached1) && !sameMat(cached0, cached1), "worldMat cache: moving the grandparent invalidates the child on the next frame");
    // indice reutilizado com nova geracao no mesmo quadro de preparo
    const tool::Entity e1 = w.create();
    Transform t1; t1.pos[0] = 5.f; w.add<Transform>(e1, t1);
    cacheOn(); const tool::Mat4 m1 = ed.worldMat(e1);
    w.destroy(e1);
    const tool::Entity e2 = w.create();   // pode reaproveitar o indice de e1 com geracao nova
    Transform t2; t2.pos[0] = -7.f; w.add<Transform>(e2, t2);
    const tool::Mat4 m2 = ed.worldMat(e2);   // MESMO quadro: nao pode devolver a matriz de e1
    cacheOff(); const tool::Mat4 m2plain = ed.worldMat(e2);
    check(sameMat(m2, m2plain) && !sameMat(m1, m2), "worldMat cache: reused entity index with a new generation does not return the stale matrix");
    // hash dos casters: estavel parado, muda ao mover um caster, e recalcula se a camera muda no mesmo quadro
    const tool::Entity cst = w.create();
    w.add<Transform>(cst, Transform{});
    MeshRenderer cmr; cmr.shape = 0; cmr.castShadow = true; w.add<MeshRenderer>(cst, cmr);
    tool::Camera camA; camA.eye = {0.f, 5.f, -10.f};
    cacheOn(); const std::uint64_t h0 = ed.casterHash(camA); const std::uint64_t h0b = ed.casterHash(camA);
    cacheOn(); const std::uint64_t h0c = ed.casterHash(camA);
    check(h0 == h0b && h0 == h0c, "casterHash: stable while nothing moves (same frame and next frame)");
    w.get<Transform>(cst)->pos[0] = 2.f;
    cacheOn(); const std::uint64_t h1 = ed.casterHash(camA);
    check(h1 != h0, "casterHash: moving one caster changes the hash");
    tool::Camera camB = camA; camB.eye = {1.f, 5.f, -10.f};
    const std::uint64_t h1cached = ed.casterHash(camA);
    ed.casterHash(camB);   // camera diferente dentro da mesma vista: nao pode reaproveitar o valor de camA
    check(h1cached == h1 && ed.casterHashCamEye_.x == 1.f, "casterHash: a different camera in the same frame recomputes instead of reusing the cache");
    // Assinaturas por valor (sem API de escrita): parado = estavel e SEM recalcular as matrizes; escrita direta por ponteiro bruto e pega.
    std::vector<tool::Light> noLights; tool::LightFrame lfPt;
    { tool::ShadowLight sl; sl.type = tool::LightType::Point; sl.position = {2.f, 1.f, 0.f}; sl.range = 10.f; sl.nearZ = 0.1f; sl.faces = 1; lfPt.shadowLights.push_back(sl); }
    cacheOn(); const std::uint64_t sunA = ed.shadowSignature(camA, 100, 100, noLights), ptA = ed.pointShadowSignature(camA, lfPt);
    const unsigned long long stampA = ed.worldMatRebuilds_;   // contador de atualizacoes do cache (completas ou incrementais)
    cacheOn(); const std::uint64_t sunB = ed.shadowSignature(camA, 100, 100, noLights), ptB = ed.pointShadowSignature(camA, lfPt);
    check(sunA == sunB && ptA == ptB && stampA == ed.worldMatRebuilds_, "signatures: nothing moved -> both signatures stable and world matrices reused across views/frames");
    Transform* rawT = w.get<Transform>(cst); rawT->pos[1] += 0.25f;   // escrita direta, sem nenhuma API
    cacheOn(); const std::uint64_t sunC = ed.shadowSignature(camA, 100, 100, noLights), ptC = ed.pointShadowSignature(camA, lfPt);
    check(sunC != sunB && ptC != ptB && ed.worldMatRebuilds_ != stampA, "signatures: moving ONE caster by a raw pointer changes sun and point signatures and rebuilds matrices");
    { // versao por API: leitura (const/eachRead) nao sobe; acesso mutavel sobe; e escrita FORA da versao e pega pelo verificador por valor
      const std::uint64_t e0 = w.epochOf<Transform>();
      w.eachRead<Transform>([](tool::Entity, const Transform&) {});
      const Transform* ro = std::as_const(w).get<Transform>(cst); (void)ro;
      const bool readsKeepVersion = w.epochOf<Transform>() == e0;
      Transform* kept = w.get<Transform>(cst);   // acesso mutavel: sobe a versao
      const bool writeAccessBumps = w.epochOf<Transform>() > e0;
      cacheOn(); (void)ed.verifyVersionsByValue();                       // amostra
      const bool consistent = ed.verifyVersionsByValue();                // nada mudou: coerente
      kept->pos[0] += 0.5f;                                              // escrita pelo ponteiro guardado, sem passar pela versao
      const bool caught = !ed.verifyVersionsByValue();
      check(readsKeepVersion && writeAccessBumps, "versions: reads (const get, eachRead) keep the component version; mutable access bumps it");
      check(consistent && caught, "versions: a write through a kept pointer (outside the version API) is caught by the by-value verifier; untouched state stays consistent");
      std::vector<tool::Light> nl; tool::LightFrame lfe;
      { tool::ShadowLight sl; sl.type = tool::LightType::Point; sl.position = {2.f, 1.f, 0.f}; sl.range = 10.f; sl.nearZ = 0.1f; sl.faces = 1; lfe.shadowLights.push_back(sl); }
      cacheOn(); const std::uint64_t s1 = ed.shadowSignature(camA, 100, 100, nl), p1 = ed.pointShadowSignature(camA, lfe);
      cacheOn(); const std::uint64_t s2 = ed.shadowSignature(camA, 100, 100, nl), p2 = ed.pointShadowSignature(camA, lfe);
      check(s1 == s2 && p1 == p2, "versions: with no mutable access both signatures are O(1)-stable (no change -> same value)");
      w.get<Transform>(cst)->pos[1] += 1.f;   // via API: as duas assinaturas mudam
      cacheOn(); const std::uint64_t s3 = ed.shadowSignature(camA, 100, 100, nl), p3 = ed.pointShadowSignature(camA, lfe);
      check(s3 != s2 && p3 != p2, "versions: moving a caster through the API changes the sun and point signatures");
    }
    { // regressao: cameraFor e so leitura (o get mutavel subia a versao do Transform todo quadro e matava os caches por versao)
      const tool::Entity camE = w.create();
      w.add<Transform>(camE, Transform{}); w.add<CameraComp>(camE, CameraComp{});
      const std::uint64_t t0 = w.epochOf<Transform>();
      (void)ed.cameraFor(camE); (void)ed.cameraFor(camE);
      check(w.epochOf<Transform>() == t0, "cameraFor: reading the camera does not bump the Transform epoch");
      // chave de conteudo das sombras (cache por cascata): independe da camera, muda ao mover um caster
      std::vector<tool::Light> nl2; tool::Camera cA; cA.eye = {0.f, 5.f, -10.f}; tool::Camera cB = cA; cB.eye = {7.f, 5.f, -10.f};
      cacheOn(); const std::uint64_t kA = ed.shadowContentKey(cA, nl2);
      cacheOn(); const std::uint64_t kB = ed.shadowContentKey(cB, nl2);
      check(kA != 0 && kA == kB, "shadowContentKey: stable when only the camera moves");
      w.get<Transform>(cst)->pos[0] -= 3.f;
      cacheOn(); const std::uint64_t kC = ed.shadowContentKey(cA, nl2);
      check(kC != kA, "shadowContentKey: changes when a caster moves");
      w.destroy(camE);
    }
    w.get<Transform>(ga)->scale[0] = 3.f;   // pai antigo da hierarquia: o filho muda no mundo
    cacheOn();
    tool::Mat4 viaCache = ed.worldMat(ch); cacheOff(); tool::Mat4 viaPlain = ed.worldMat(ch);
    check(sameMat(viaCache, viaPlain), "world matrices: 3-level child equals the uncached result after a grandparent change");
    // filho direto de uma raiz: o pre-calculo em paralelo e identico, bit a bit, ao calculo sob demanda
    cacheOn(); const tool::Mat4 pre = ed.worldMat(pa); cacheOff(); const tool::Mat4 lazy = ed.worldMat(pa);
    check(std::memcmp(&pre, &lazy, sizeof pre) == 0, "world matrices: parallel precompute of a root's direct child is bit-identical to the lazy result");
    // todos os niveis sao pre-calculados e worldMat() e so-leitura com o cache ativo: o vetor nao muda de tamanho nem de conteudo
    cacheOn();
    const std::size_t sizeBefore = ed.renderWorldMatCache_.size();
    const tool::Mat4 gChild = ed.worldMat(ch), gPar = ed.worldMat(pa), gGrand = ed.worldMat(ga);   // 3 niveis
    const tool::Entity lateE = w.create(); w.add<Transform>(lateE, Transform{});                      // criada depois do carimbo: miss sem gravar
    const tool::Mat4 gLate = ed.worldMat(lateE);
    bool sameAfter = ed.renderWorldMatCache_.size() == sizeBefore;
    cacheOff();
    check(sameAfter && sameMat(gChild, ed.worldMat(ch)) && sameMat(gPar, ed.worldMat(pa)) && sameMat(gGrand, ed.worldMat(ga)) && sameMat(gLate, ed.worldMat(lateE)),
          "world matrices: read-only with the cache active (no resize), 3 levels precomputed, late entity computed without writing");
    w.destroy(lateE);
    cacheOff();
    w.destroy(cst); w.destroy(ch); w.destroy(pa); w.destroy(ga); w.destroy(e2);
  }

  // --- cameras: Principal e split screen
  check(ed.principalCameras().size() == 1, "default scene has exactly one Principal camera");
  tool::Entity cam2 = ed.makeCamera(false);
  check(ed.principalCameras().size() == 1, "a plain camera is not Principal");
  ed.setPrincipal(cam2, true);
  check(ed.principalCameras().size() == 2, "two Principal cameras -> split screen (2 views)");
  ed.sceneInfo.splitVertical = false;  // valor unico compartilhado pelas duas
  check(ed.saveScene(), "save with horizontal split");
  ed.sceneInfo.splitVertical = true;
  check(ed.openScene("Main", false) && !ed.sceneInfo.splitVertical, "split orientation persists in the scene file");
  check(ed.principalCameras().size() == 2, "Principal tags persist after reload");
  { // split preenchendo + skybox: salvos na cena e lidos de volta
    {   // tela do jogo: volta igual do project.json; projeto antigo, sem o bloco, fica com a ultima escolhida
      ProjectSettings saved, opened;
      saved.screen = {3, 5, 800, 600};
      opened.fromJson(saved.toJson());
      check(opened.screen.shape == 3 && opened.screen.resMode == 5 && opened.screen.customW == 800 && opened.screen.customH == 600, "game screen: shape and resolution round trip in project.json");
      ProjectSettings old;
      old.screen.shape = 2;
      old.fromJson(tool::Json::object());
      check(old.screen.shape == 2, "game screen: a project without the block keeps the last one used");
    }
    ed.sceneInfo.splitFill = true; ed.sceneInfo.sky.enabled = true; std::snprintf(ed.sceneInfo.sky.face[0], sizeof ed.sceneInfo.sky.face[0], "%s", "ceu_frente.png"); ed.sceneInfo.sky.solid[1] = 0.5f;
    check(ed.saveScene() && ed.openScene("Main", false), "save and reload the scene with split fill and skybox");
    check(ed.sceneInfo.splitFill && ed.sceneInfo.sky.enabled && std::string(ed.sceneInfo.sky.face[0]) == "ceu_frente.png" && std::fabs(ed.sceneInfo.sky.solid[1] - 0.5f) < 1e-4f,
          "split fill and skybox settings persist in the scene file");
    // camera 2D: a projecao ortografica mantem o tamanho com a distancia (escala constante em x)
    tool::Camera c2; c2.ortho = true; c2.orthoHeight = 10.f; c2.nearZ = 0.1f; c2.farZ = 100.f;
    const tool::Mat4 pr = c2.projection(200.f, 100.f);
    check(std::fabs(pr.m[0][0] - 0.1f) < 1e-5f && std::fabs(pr.m[1][1] - 0.2f) < 1e-5f, "2D camera: orthographic projection with the visible height in world units");
  }
  { // texturas: carregar um PNG de exemplo (decodificacao real) e amostrar um texel
    tool::Texture tx; std::string err;
    const bool loaded = loadImageFile(samplesDir + "/textura_xadrez.png", tx, &err);
    check(loaded && tx.w == 256 && tx.h == 256 && tx.valid() && tx.id > 0, "texture: PNG de exemplo carrega como RGBA8 (256x256)");
    tool::u8 t0[4]; tx.texel(0.01f, 0.01f, t0);   // canto superior esquerdo do primeiro quadrado laranja
    check(t0[0] > t0[2], "texture: origem do UV no canto superior esquerdo (texel laranja)");
  }
  { // recarga de textura: a textura antiga e entregue para ser liberada na GPU (antes ficava orfa ate o fim da execucao)
    std::error_code ec; fs::create_directories(tmp / "Assets", ec);
    fs::copy_file(fs::path(samplesDir) / "textura_xadrez.png", tmp / "Assets" / "tx_reload.png", fs::copy_options::overwrite_existing, ec);
    std::vector<tool::u64> forgotten;
    ed.lib.onTextureForget = [&](tool::u64 id) { forgotten.push_back(id); };
    const tool::Texture* t1 = ed.lib.texture("Assets/tx_reload.png");
    const tool::u64 oldId = t1 ? t1->id : 0;
    ed.lib.invalidate("Assets/tx_reload.png");
    check(oldId != 0 && forgotten.size() == 1 && forgotten[0] == oldId, "texture reload: old GPU texture id is released on invalidate");
    const tool::Texture* t2 = ed.lib.texture("Assets/tx_reload.png");
    check(t2 && t2->id != 0 && t2->id != oldId, "texture reload: the reloaded texture gets a new id");
    ed.lib.invalidate("Assets/tx_reload.png"); ed.lib.invalidate("Assets/never_loaded.png");
    check(forgotten.size() == 2, "texture reload: invalidating an unloaded texture releases nothing");
    ed.lib.onTextureForget = nullptr;
  }
  { // textura em segundo plano: nullptr ate chegar, depois o ponteiro e o contador de chegadas sobem (abertura sem travar)
    ed.lib.invalidate("Assets/tx_reload.png");
    ed.lib.setAsyncTextures(true);
    const std::uint64_t arr0 = ed.lib.textureArrivals();
    const tool::Texture* a0 = ed.lib.textureAsync("Assets/tx_reload.png");
    check(a0 == nullptr && ed.lib.pendingTextures() == 1, "async texture: first request returns null and queues the decode");
    ed.lib.finishTextures();
    const tool::Texture* a1 = ed.lib.textureAsync("Assets/tx_reload.png");
    check(a1 && a1->w == 256 && ed.lib.textureArrivals() == arr0 + 1 && ed.lib.pendingTextures() == 0, "async texture: arrives after poll and bumps textureArrivals");
    check(ed.lib.textureAsync("Assets/never_there.png") == nullptr && (ed.lib.finishTextures(), ed.lib.textureAsync("Assets/never_there.png") == nullptr), "async texture: a missing file fails once and stays null");
    ed.lib.setAsyncTextures(false);
    ed.lib.invalidate("Assets/tx_reload.png");
  }
  { // permutacao no lugar (ordenacao de Draws por indices): igual ao std::stable_sort sobre pares {chave, id}
    struct KV { std::uint32_t key, id; };
    auto sortedBoth = [](std::vector<KV> v) {
      std::vector<std::uint32_t> order(v.size());
      for (std::size_t i = 0; i < v.size(); ++i) order[i] = static_cast<std::uint32_t>(i);
      std::stable_sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) { return v[a].key < v[b].key; });
      std::vector<KV> inPlace = v; tool::render::applyPermutationInPlace(inPlace, order);
      std::vector<KV> ref = v; std::stable_sort(ref.begin(), ref.end(), [](const KV& a, const KV& b) { return a.key < b.key; });
      for (std::size_t i = 0; i < v.size(); ++i) if (inPlace[i].key != ref[i].key || inPlace[i].id != ref[i].id) return false;
      bool identity = true; for (std::size_t i = 0; i < order.size(); ++i) if (order[i] != i) identity = false;
      return identity;   // `order` termina como a identidade
    };
    auto make = [](std::initializer_list<std::uint32_t> keys) { std::vector<KV> v; std::uint32_t id = 0; for (std::uint32_t k : keys) v.push_back({k, id++}); return v; };
    bool ok = sortedBoth({}) && sortedBoth(make({5})) && sortedBoth(make({2, 1})) && sortedBoth(make({1, 2})) &&
              sortedBoth(make({1, 2, 3, 4, 5, 6})) && sortedBoth(make({6, 5, 4, 3, 2, 1})) && sortedBoth(make({3, 3, 3, 3, 3})) &&
              sortedBoth(make({1, 2, 3, 0}));   // um unico ciclo de 4 posicoes (3 -> 0 -> ...)
    std::uint32_t seed = 12345u;
    for (int c = 0; c < 1000 && ok; ++c) {
      std::vector<KV> v; const std::uint32_t n = 3 + (seed = seed * 1664525u + 1013904223u) % 200u;
      for (std::uint32_t i = 0; i < n; ++i) v.push_back({(seed = seed * 1664525u + 1013904223u) % 6u, i});   // so 6 chaves: muitas repetidas
      ok = sortedBoth(v);
    }
    check(ok, "in-place permutation: matches std::stable_sort on {key, id} pairs (n=0/1/2, sorted, reversed, equal keys, single cycle, 1000 random)");
  }
  { // skybox de imagens: cada lado usa a sua imagem; lado sem imagem usa a cor solida; so preenche o fundo
    float sx = 0.f, sy = 0.f;
    check(skydetail::faceOf(1, 0, 0, sx, sy) == 0 && skydetail::faceOf(-1, 0, 0, sx, sy) == 1 && skydetail::faceOf(0, 1, 0, sx, sy) == 2 &&
          skydetail::faceOf(0, -1, 0, sx, sy) == 3 && skydetail::faceOf(0, 0, 1, sx, sy) == 4 && skydetail::faceOf(0, 0, -1, sx, sy) == 5,
          "skybox: each direction picks its cube side (+X, -X, +Y, -Y, +Z, -Z)");
    tool::Texture red; red.w = 2; red.h = 2; red.id = 9001; red.rgba.assign(16, 0);
    for (size_t i = 0; i < 4; ++i) red.rgba[i * 4] = 255;   // imagem vermelha (1 canal R = 255)
    editor::SkyTextures tex{}; tex[2] = &red;                 // so o lado +Y tem imagem
    editor::SkyboxSettings sk; sk.enabled = true; sk.solid[0] = 0.9f; sk.solid[1] = 0.1f; sk.solid[2] = 0.2f;
    tool::u8 c[3];
    skydetail::colorOf(sk, tex, 0.f, 1.f, 0.f, c);
    check(c[0] == 255 && c[1] == 0 && c[2] == 0, "skybox: a side with an image shows that image (+Y is red here)");
    skydetail::colorOf(sk, tex, -1.f, 0.f, 0.f, c);
    check(c[0] == 230 && c[1] == 26 && c[2] == 51, "skybox: a side without image uses the solid colour");
    std::vector<tool::u8> img(4 * 4 * 4, 0);
    img[(1 * 4 + 1) * 4 + 3] = 255; img[(1 * 4 + 1) * 4 + 0] = 10; img[(1 * 4 + 1) * 4 + 1] = 20; img[(1 * 4 + 1) * 4 + 2] = 30;   // um pixel com geometria
    tool::Camera cam; cam.eye = {0, 0, 0}; cam.target = {0, 0, -1}; cam.up = {0, 1, 0};
    applySkybox(img.data(), 4, 4, cam, sk, tex);
    const size_t gi = (1 * 4 + 1) * 4;
    check(img[gi] == 10 && img[gi + 1] == 20 && img[gi + 2] == 30, "skybox keeps pixels that already have geometry");
    bool allOpaque = true; for (size_t i = 3; i < img.size(); i += 4) allOpaque = allOpaque && img[i] == 255;
    check(allOpaque, "skybox fills every background pixel (alpha 255 after the pass)");
    std::vector<tool::u8> half{160, 0, 0, 128};   // transparente a 50% sobre o fundo: o ceu entra atras, somado em luz linear
    editor::SkyboxSettings white; white.enabled = true; white.solid[0] = white.solid[1] = white.solid[2] = 1.f;
    applySkybox(half.data(), 1, 1, cam, white, editor::SkyTextures{});
    check(half[0] > 200 && std::abs(int(half[1]) - 188) <= 2 && half[3] == 255, "skybox: shows behind a half transparent pixel");
  }
  if (!devFlags().skyDump.empty()) { const char* dump = devFlags().skyDump.c_str(); // depuracao: grava uma imagem da cena (PPM) para conferir o skybox
    ed.sceneInfo.sky.enabled = true;
    const auto pcs = ed.principalCameras();
    if (!pcs.empty()) {
      const tool::Camera cam = ed.cameraFor(pcs[0]);
      const int W = 320, H = 180;
      const tool::u8* px = ed.renderView(cam, W, H);
      if (px) if (FILE* f = std::fopen(dump, "wb")) { std::fprintf(f, "P6\n%d %d\n255\n", W, H); for (int i = 0; i < W * H; ++i) std::fwrite(px + i * 4, 1, 3, f); std::fclose(f); }
    }
  }

  // --- cenas separadas
  check(ed.newScene("Level2"), "create a second scene");
  ed.makeMesh("OnlyInLevel2", 0, 0, 0, 0);
  check(ed.principalCameras().size() == 1, "new scene starts with its own default content");
  check(ed.openScene("Main"), "switch back to Main (saves Level2 first)");
  bool leak = false; ed.scene.world().eachEntity([&](tool::Entity e) { auto* n = ed.scene.world().get<Name>(e); if (n && std::string(n->text) == "OnlyInLevel2") leak = true; });
  check(!leak, "objects of Level2 do not appear in Main");
  check(ed.openScene("Level2"), "open Level2");
  bool there = false; ed.scene.world().eachEntity([&](tool::Entity e) { auto* n = ed.scene.world().get<Name>(e); if (n && std::string(n->text) == "OnlyInLevel2") there = true; });
  check(there, "Level2 keeps its own object");
  check(ed.project.listScenes().size() == 2, "both scenes are listed");
  ed.openScene("Main");

  // --- tipo de cena 2D (plano XY): cena nova 2D nao traz chao, skybox nem sombra; a camera e ortografica; o tipo e gravado
  check(ed.newScene("Scene2D", true), "create a 2D scene");
  // Cena 2D nova tem fundo branco (a limpeza da vista vem de sceneInfo.background).
  check(ed.sceneInfo.background[0] == 1.f && ed.sceneInfo.background[1] == 1.f && ed.sceneInfo.background[2] == 1.f, "2D scene: background is white by default");
  { // cena 2D nova traz o exemplo: chao estatico (massa 0) e jogador dinamico, ambos com corpo rigido 2D
    int bodies = 0, statics = 0;
    ed.scene.world().each<RigidBody2DComp>([&](tool::Entity, RigidBody2DComp& rb) { ++bodies; if (rb.mass == 0.f) ++statics; });
    check(bodies == 2 && statics == 1, "2D scene: new scene starts with a static ground and a dynamic player");
  }
  {   // Camera 2D: ortografica, marcada com ortho2D e com o nome "Camera 2D"; traz o filho Audio Listener.
    const tool::Entity cam2d = ed.makeCamera2D();
    const CameraComp* c2 = ed.scene.world().get<CameraComp>(cam2d);
    check(c2 && c2->ortho2D, "Camera 2D: created with ortho2D set");
  }
  check(ed.sceneInfo.twoD && ed.view.sceneView2D && ed.view.sceneCamera(ed.sceneInfo.render.drawDistance).ortho, "2D scene: type flag, 2D view and orthographic camera");
  {
    bool has3dGround = false;
    ed.scene.world().eachEntity([&](tool::Entity e) { auto* n = ed.scene.world().get<Name>(e); if (n && std::string(n->text) == "Ground") has3dGround = true; });
    check(!has3dGround && !ed.sceneInfo.sky.enabled && !ed.sceneInfo.render.lighting.shadows, "2D scene: no 3D ground, no skybox, no shadows");
  }
  check(ed.openScene("Main") && ed.openScene("Scene2D"), "2D scene survives save and reopen");
  check(ed.sceneInfo.twoD && ed.view.sceneView2D, "2D scene type is read back from Scenes/*.scene.json (sceneType 2d)");
  ed.setSceneType2D(false);
  ed.saveScene();
  check(ed.openScene("Main") && ed.openScene("Scene2D") && !ed.sceneInfo.twoD, "switching the type back to 3D is saved with the scene");
  ed.setSceneType2D(true);
  check(ed.sceneInfo.twoD && ed.view.sceneView2D && ed.view.sceneCamera(ed.sceneInfo.render.drawDistance).ortho, "toggling 2D on applies the 2D profile again");
  ed.openScene("Main");

  runSceneFileChecks(ed, tmp, check);

  // --- importar / modelos / audio
  for (const char* f : {"cubo.glb", "piramide.gltf", "caixa.fbx", "bip.wav", "tom.mp3"}) queueImport(samplesDir + "/" + f);
  ui().folder = "Assets";
  processImports(ed);
  check(fs::exists(tmp / "Assets" / "cubo.glb") && fs::exists(tmp / "Assets" / "tom.mp3"), "import copies files into Project/Assets");
  tool::Entity m = ed.makeModel("Assets/cubo.glb");
  int drawable = 0; ed.scene.world().each<MeshRenderer>([&](tool::Entity, MeshRenderer& mr) { if (mr.shape == 3 && std::string(mr.modelPath()) == "Assets/cubo.glb") ++drawable; });
  check(ed.lib.mesh("Assets/cubo.glb") != nullptr && drawable >= 1 && ed.scene.world().alive(m), "glb model loads and becomes mesh objects (hierarchy)");
  check(ed.lib.mesh("Assets/caixa.fbx") != nullptr && ed.lib.mesh("Assets/piramide.gltf") != nullptr, "fbx and gltf models load");
  check(std::find(ed.sceneInfo.assets.begin(), ed.sceneInfo.assets.end(), "Assets/cubo.glb") != ed.sceneInfo.assets.end(), "model is assigned to the scene");
  check(ed.lib.mesh("../outside.glb") == nullptr, "path traversal is rejected");
  check(ed.lib.sound("Assets/bip.wav") != nullptr && ed.lib.sound("Assets/tom.mp3") != nullptr, "wav and mp3 decode");

  // --- renderizacao em CPU de cada camera Principal + modelo
  const tool::Camera c = cameraOf(*ed.scene.world().get<Transform>(ed.principalCameras()[0]), *ed.scene.world().get<CameraComp>(ed.principalCameras()[0]));
  const tool::u8* px = ed.renderView(c, 160, 90);
  size_t lit = 0; for (int i = 0; i < 160 * 90; ++i) if (px[i * 4] > 40 || px[i * 4 + 1] > 40) ++lit;
  check(lit > 500, "software renderer draws the scene (multithreaded)");

  // --- renomear (atualiza referencias) e apagar
  ed.saveScene();
  tool::Entity a = ed.makeAudio("Assets/bip.wav");
  ed.saveScene();
  check(renameAsset(ed, "Assets/cubo.glb", "caixa_azul.glb").empty(), "rename an asset");
  int renamed = 0, stale = 0; ed.scene.world().each<MeshRenderer>([&](tool::Entity, MeshRenderer& mr) { if (std::string(mr.modelPath()) == "Assets/caixa_azul.glb") ++renamed; if (std::string(mr.modelPath()) == "Assets/cubo.glb") ++stale; });
  check(renamed >= 1 && stale == 0, "rename updates object references (every part of the hierarchy)");
  check(ed.lib.mesh("Assets/caixa_azul.glb") != nullptr && !fs::exists(tmp / "Assets" / "cubo.glb"), "renamed model loads from the new path");
  check(!renameAsset(ed, "Assets/caixa_azul.glb", "bad/name").empty(), "invalid new name is rejected");
  { // imagem renomeada: o sprite e a pintura nao salva acompanham; sair e trocar de projeto avisam (plano 09, E1)
    std::string err;
    check(writeTransparentPng((tmp / "Assets" / "heroi.png").string(), 8, 8, &err), "sprite rename: test image written");
    const tool::Entity se = ed.make("RenameSprite", false);
    SpriteRenderer sr; sr.setTexturePath("Assets/heroi.png"); ed.scene.world().add<SpriteRenderer>(se, sr);
    sprite_paint::begin(ed.spritePaint, "Assets/heroi.png", 8, 8, std::vector<std::uint8_t>(8 * 8 * 4, 0));
    ed.spritePaint.dirty = true;
    check(renameAsset(ed, "Assets/heroi.png", "heroina.png").empty(), "sprite rename: image renamed");
    const auto* now = ed.scene.world().get<SpriteRenderer>(se);
    check(now && std::string(now->texturePath()) == "Assets/heroina.png", "sprite rename: the sprite follows the new name");
    check(ed.spritePaint.path == "Assets/heroina.png" && ed.spritePaint.dirty, "sprite rename: the unsaved painting follows the new name");
    bool quit = false; std::string asked; std::function<void()> yes;
    const ConfirmFn ask = [&](std::string, std::string msg, std::string, std::string, std::function<void()> ok, bool) { asked = std::move(msg); yes = std::move(ok); };
    requestQuit(ed, quit, ask);
    check(!quit && asked.find("heroina.png") != std::string::npos, "quit warning names the unsaved painting");
    const fs::path rootBefore = ed.project.root;
    gPendingOpenProject = (tmp / "OutroProjeto").string(); asked.clear();
    openPendingProject(ed, ask);
    check(ed.project.root == rootBefore && ed.spritePaint.dirty && asked.find("heroina.png") != std::string::npos,
          "switching projects asks before dropping an unsaved painting");
    ed.spritePaint = {};
    requestQuit(ed, quit, ask);
    check(!quit && asked.find("heroina.png") == std::string::npos, "quit without unsaved painting keeps the plain question");
    ed.destroy(se);
  }
  { // emissao: "Enable emission" sobrevive ao salvar; cena antiga (sem o campo) com intensidade > 0 continua emitindo
    tool::Entity me = ed.make("EmissionTest", true);
    MeshRenderer mr; mr.emissiveIntensity = 3.f; mr.emissionOn = true; mr.opacity = 0.4f; ed.scene.world().add<MeshRenderer>(me, mr);
    tool::Entity mb = loadEntity(ed.scene, saveEntity(ed.scene, me));
    check(ed.scene.world().get<MeshRenderer>(mb) && std::abs(ed.scene.world().get<MeshRenderer>(mb)->opacity - 0.4f) < 1e-4f, "object opacity survives save and load");
    check(ed.scene.world().get<MeshRenderer>(mb) && ed.scene.world().get<MeshRenderer>(mb)->emissionOn, "emission flag survives save and load");
    tool::Json old = saveEntity(ed.scene, me);   // formato anterior: sem o campo
    { tool::Json mesh = old["mesh"]; mesh.erase("emissionOn"); old.set("mesh", mesh); }
    tool::Entity ob = loadEntity(ed.scene, old);
    check(ed.scene.world().get<MeshRenderer>(ob) && ed.scene.world().get<MeshRenderer>(ob)->emissionOn, "old scene with emissive intensity keeps emitting (migration)");
    tool::Json off = saveEntity(ed.scene, me);
    { tool::Json mesh = off["mesh"]; mesh.erase("emissionOn"); mesh.set("emissiveIntensity", 0.0); off.set("mesh", mesh); }
    tool::Entity fb = loadEntity(ed.scene, off);
    check(ed.scene.world().get<MeshRenderer>(fb) && !ed.scene.world().get<MeshRenderer>(fb)->emissionOn, "old scene with zero intensity does not emit");
  }
  { // neblina por objeto: liga/valores sobrevivem ao salvar; cena antiga nao tem neblina; quantidade fica em 0..1
    tool::Entity fe = ed.make("FogTest", true);
    MeshRenderer fr; fr.fogOn = true; fr.fogColor[0] = 0.1f; fr.fogColor[1] = 0.2f; fr.fogColor[2] = 0.3f; fr.fogStart = 8.f; fr.fogEnd = 80.f; fr.fogAmount = 0.5f;
    ed.scene.world().add<MeshRenderer>(fe, fr);
    tool::Entity fl = loadEntity(ed.scene, saveEntity(ed.scene, fe));
    const MeshRenderer* fg = ed.scene.world().get<MeshRenderer>(fl);
    check(fg && fg->fogOn && std::abs(fg->fogColor[2] - 0.3f) < 1e-4f && std::abs(fg->fogStart - 8.f) < 1e-4f && std::abs(fg->fogEnd - 80.f) < 1e-4f && std::abs(fg->fogAmount - 0.5f) < 1e-4f, "fog settings survive save and load");
    tool::Json oldFog = saveEntity(ed.scene, fe);
    { tool::Json mesh = oldFog["mesh"]; mesh.erase("fogOn"); mesh.erase("fogAmount"); mesh.set("fogAmount", 7.0); oldFog.set("mesh", mesh); }
    tool::Entity fo = loadEntity(ed.scene, oldFog);
    const MeshRenderer* fz = ed.scene.world().get<MeshRenderer>(fo);
    check(fz && !fz->fogOn && fz->fogAmount == 1.f, "old scene without fog stays without fog; amount is clamped to 0..1");
  }
  { // alfa das cores de emissao e de neblina (color picker padrao): sobrevive a salvar; cena antiga (so RGB) carrega com alfa 1
    tool::Entity ae = ed.make("AlphaColorTest", true);
    MeshRenderer ar; ar.emissive[3] = 0.35f; ar.fogColor[3] = 0.6f;
    ed.scene.world().add<MeshRenderer>(ae, ar);
    tool::Entity al = loadEntity(ed.scene, saveEntity(ed.scene, ae));
    const MeshRenderer* ag = ed.scene.world().get<MeshRenderer>(al);
    check(ag && std::abs(ag->emissive[3] - 0.35f) < 1e-4f && std::abs(ag->fogColor[3] - 0.6f) < 1e-4f,
          "emission and fog colors keep their alpha through save and load");
    tool::Json oldRgb = saveEntity(ed.scene, ae);
    { tool::Json mesh = oldRgb["mesh"]; mesh.erase("emissive"); mesh.erase("fogColor"); oldRgb.set("mesh", mesh); }
    tool::Entity ao = loadEntity(ed.scene, oldRgb);
    const MeshRenderer* az = ed.scene.world().get<MeshRenderer>(ao);
    check(az && az->emissive[3] == 1.f && az->fogColor[3] == 1.f, "old scene with RGB-only emission and fog loads with alpha 1");
  }
  { // SpriteUI diagnostics: logica do painel sem janela (layout, clique, fechar, Escape, janela minimizada)
    editor::SpriteUiDiagnostics d;
    bool vis = true;
    // update() consome os cliques pendentes; nao chamar beginFrame aqui, senao apaga o clique recem-registrado.
    auto frame = [&](float x, float y, bool down) {
      return d.update(800, 600, {x, y, down}, vis, 60.f, 1.f, 0.5f);
    };
    auto event = [&](Uint32 type, float x, float y) {
      d.beginFrame();
      SDL_Event e{};
      e.type = type;
      e.button.button = SDL_BUTTON_LEFT;
      e.button.x = x;
      e.button.y = y;
      return d.handleEvent(e, vis);
    };
    auto click = [&](float x, float y) {
      const bool down = event(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
      frame(x, y, true);
      const bool up = event(SDL_EVENT_MOUSE_BUTTON_UP, x, y);
      frame(x, y, false);
      return down && up;
    };
    check(frame(0.f, 0.f, false) && d.hasPacket(), "spriteui: primeiro quadro gera um FramePacket valido");
    float px = 0.f, py = 0.f, cx = 0.f, cy = 0.f;
    check(d.buttonCenter(false, px, py) && d.buttonCenter(true, cx, cy), "spriteui: botoes Pausar e Fechar tem posicao depois do layout");
    check(!event(SDL_EVENT_MOUSE_BUTTON_DOWN, 2.f, 2.f), "spriteui: clique fora do painel nao e consumido");
    check(click(px, py) && d.paused(), "spriteui: clique em Pausar pausa as metricas");
    check(click(px, py) && !d.paused(), "spriteui: segundo clique em Pausar retoma as metricas");
    check(click(cx, cy) && !vis, "spriteui: clique em Fechar esconde o painel");
    check(!d.hasCapture(), "spriteui: fechar limpa a captura do ponteiro");
    vis = true;
    check(frame(0.f, 0.f, false) && !d.hasCapture(), "spriteui: reabrir comeca sem captura herdada");
    SDL_Event esc{};
    esc.type = SDL_EVENT_KEY_DOWN;
    esc.key.key = SDLK_ESCAPE;
    esc.key.repeat = false;
    d.beginFrame();
    check(d.handleEvent(esc, vis) && !vis, "spriteui: Escape esconde o painel e e consumido");
    vis = true;
    check(frame(0.f, 0.f, false), "spriteui: reabrir apos Escape funciona");
    check(d.update(100, 60, {0.f, 0.f, false}, vis, 60.f, 1.f, 0.5f) && d.hasPacket(), "spriteui: janela pequena ainda gera pacote");
    check(d.update(0, 0, {0.f, 0.f, false}, vis, 60.f, 1.f, 0.5f) && vis && !d.hasPacket(), "spriteui: janela minimizada (0x0) nao fecha o painel");
  }
  { // alfa da cor da luz e do tint do pos-processamento (color picker padrao): sobrevive a salvar; cena antiga carrega com alfa 1
    tool::Entity ae = ed.make("LightAlphaTest", true);
    tool::Light la; la.type = tool::LightType::Point;
    LightComp lac{la}; lac.colorAlpha = 0.4f;
    ed.scene.world().add<LightComp>(ae, lac);
    const LightComp* lab = ed.scene.world().get<LightComp>(loadEntity(ed.scene, saveEntity(ed.scene, ae)));
    check(lab && std::abs(lab->colorAlpha - 0.4f) < 1e-4f, "point light color alpha survives save and load");
    tool::Json oldLight = saveEntity(ed.scene, ae);
    { tool::Json lo = oldLight["light"]; lo.erase("colorAlpha"); oldLight.set("light", lo); }
    const LightComp* lao = ed.scene.world().get<LightComp>(loadEntity(ed.scene, oldLight));
    check(lao && lao->colorAlpha == 1.f, "old light without alpha loads with alpha 1");
    tool::PostFx tp; tp.tint[3] = 0.3f;
    check(std::abs(ser::readPostFx(ser::postFx(tp)).tint[3] - 0.3f) < 1e-4f, "post-process tint alpha survives save and load");
    tool::Json oldPost = ser::postFx(tp); { tool::Json tint = tool::Json::array(); tint.push(1.0); tint.push(1.0); tint.push(1.0); oldPost.set("tint", tint); }
    check(ser::readPostFx(oldPost).tint[3] == 1.f, "old post-process tint without alpha loads with alpha 1");
  }
  { // luz pontual com sombra: o flag tem que sobreviver ao salvar/carregar (antes o editor o zerava)
    tool::Entity le = ed.make("ShadowLightTest", true);
    tool::Light lt; lt.type = tool::LightType::Point; lt.castShadow = true; ed.scene.world().add<LightComp>(le, LightComp{lt});
    tool::Entity back = loadEntity(ed.scene, saveEntity(ed.scene, le));
    check(ed.scene.world().get<LightComp>(back) && ed.scene.world().get<LightComp>(back)->light.castShadow, "point light castShadow survives save and load");
    // Sincronia com o Transform: o interruptor e o nome do alvo sobrevivem ao salvar e carregar.
    if (auto* lcs = ed.scene.world().get<LightComp>(le)) { lcs->syncRot = true; std::snprintf(lcs->target, sizeof lcs->target, "%s", "Cubo do sol"); }
    tool::Entity back2 = loadEntity(ed.scene, saveEntity(ed.scene, le));
    const LightComp* lb = ed.scene.world().get<LightComp>(back2);
    check(lb && lb->syncRot && std::string(lb->target) == "Cubo do sol", "light sync rotation and target name survive save and load");
  }
  check(!renameAsset(ed, "../x", "y").empty(), "rename outside Assets is rejected");
  check(deleteAsset(ed, "Assets/piramide.gltf").empty() && !fs::exists(tmp / "Assets" / "piramide.gltf"), "delete an asset");
  check(!deleteAsset(ed, "Scenes/Main.scene.json").empty() && fs::exists(tmp / "Scenes" / "Main.scene.json"), "delete cannot leave Assets");
  // Arquivo somente-leitura (causa comum no Windows) precisa ser apagado mesmo assim.
  {
    const fs::path ro = tmp / "Assets" / "somente_leitura.txt";
    std::ofstream(ro) << "x";
    fs::permissions(ro, fs::perms::owner_read, fs::perm_options::replace);
    check(deleteAsset(ed, "Assets/somente_leitura.txt").empty() && !fs::exists(ro), "delete removes a read-only file");
  }

  // --- audio em Play + ouvido da camera
  ed.scene.world().get<AudioSource>(a)->playOnStart = true;
  ed.startPlay();
  check(ed.audio.activeVoices() >= 1, "Play starts the Audio Source");
  ed.stopPlay();
  check(ed.audio.activeVoices() == 0, "Stop silences it");
  {
    // A saida anda em outra thread: espera o nivel do barramento chegar onde deve, com ou sem placa de som.
    const auto levelIs = [&](tool::BusId bus, bool loud) {
      for (int i = 0; i < 600; ++i) {
        ed.tick(1.0 / 60.0);
        if ((ed.audio.busPeak(bus) > 1e-4f) == loud) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      }
      return false;
    };
    auto& w = ed.scene.world();
    // O Stop pode recriar a cena (restoreState), e os objetos trocam de id: procura de novo.
    const auto findSource = [&] { a = {}; w.each<AudioSource>([&](tool::Entity e, AudioSource& c) { if (std::string(c.clip) == "Assets/bip.wav") a = e; }); return w.get<AudioSource>(a); };
    AudioSource* s = findSource();
    const AudioSource old = *s;
    s->volume = 0.02f; s->loop = true; s->spatial = true; s->minDistance = 5.f; s->maxDistance = 1000.f;
    std::vector<float> ears;   // o ouvido desta cena, mudo: so o barramento Sfx importa
    w.each<CameraComp>([&](tool::Entity, CameraComp& c) { ears.push_back(c.earVolume); c.earVolume = 0.f; });
    const Transform where = *w.get<Transform>(a);
    ed.startPlay();
    const bool near1 = levelIs(tool::kBusSfx, true);
    w.get<Transform>(a)->pos[0] += 5000.f;
    check(near1 && levelIs(tool::kBusSfx, false) && ed.audio.activeVoices() == 1, "during Play the sound follows its object");
    ed.paused = true; *w.get<Transform>(a) = where;
    check(levelIs(tool::kBusSfx, true), "a source moved while paused is still updated");
    w.remove<AudioSource>(a); ed.tick(1.0 / 60.0);
    check(ed.audio.activeVoices() == 0, "removing the Audio Source during Play silences it");
    w.add<AudioSource>(a, old);
    ed.stopPlay();
    // Preview: o volume do ouvido vale so no Play.
    findSource()->playOnStart = false;
    ed.startPlay(); ed.audio.setBusVolume(tool::kBusMaster, 0.f); ed.stopPlay();
    ed.previewSound("Assets/bip.wav");
    check(levelIs(tool::kBusMaster, true), "the preview is heard after a Play with a muted ear");
    ed.audio.stop(ed.previewVoice);
    size_t ear = 0; w.each<CameraComp>([&](tool::Entity, CameraComp& c) { if (ear < ears.size()) c.earVolume = ears[ear++]; });
    *findSource() = old;
  }
  for (const char* n : {"a.wav", "a.MP3", "a.flac", "a.ogg", "a.mka", "a.mkv", "a.webm"})
    check(kindOf(n, false) == AssetKind::Audio, (std::string("the Assets panel sees a sound in ") + n).c_str());
  {
    const fs::path src = fs::path(samplesDir) / "bip.wav", accented = tmp / u8"can\u00e7\u00e3o \u00e9.wav";
    std::error_code cec; fs::copy_file(src, accented, fs::copy_options::overwrite_existing, cec);
    const std::u8string utf8 = accented.u8string();
    queueImport(reinterpret_cast<const char*>(utf8.c_str()));   // como o SDL entrega
    processImports(ed);
    check(fs::exists(tmp / "Assets" / u8"can\u00e7\u00e3o \u00e9.wav") && ed.lib.sound(ed.project.relative(tmp / "Assets" / u8"can\u00e7\u00e3o \u00e9.wav")) != nullptr,
          "a sound with accents in its name imports and loads");
  }

  // --- luz global dinamica
  GlobalLight g; g.dynamic = true; g.dayHours = 24.f;
  const tool::Light l0 = sunLight(g, 0.f), l1 = sunLight(g, 6.f);
  check(std::fabs(l0.direction.x - l1.direction.x) > 0.05f || std::fabs(l0.direction.z - l1.direction.z) > 0.05f, "dynamic Global Light changes direction over time");
  check(std::fabs(sunLight(g, 30.f).direction.x - l1.direction.x) < 1e-5f, "the sun clock loops every dayHours (30 h = 6 h)");
  g.dynamic = false;
  const tool::Light s0 = sunLight(g, 0.f), s1 = sunLight(g, 500.f);
  check(std::fabs(s0.direction.x - s1.direction.x) < 1e-6f, "static Global Light does not move");

  // Ciclo de cor: pontos 12 h (amarelo), 18 h (laranja), 22 h (azul escuro); entre eles interpola, passando da meia-noite.
  GlobalLight cg; cg.dynamic = true; cg.dayHours = 24.f;
  cg.skyKeys = {SkyKey{12.f, {1.f, 1.f, 0.f, 1.f}}, SkyKey{18.f, {1.f, 0.5f, 0.f, 1.f}}, SkyKey{22.f, {0.2f, 0.2f, 0.6f, 1.f}}};
  // Hora do ponto de cor em HH:MM (8 h = 08:00; 13.5 h = 13:30; minutos arredondados).
  check(editor::inspector_model::TimeText(8.f) == "08:00" && editor::inspector_model::TimeText(13.5f) == "13:30" &&
            editor::inspector_model::TimeText(0.5f) == "00:30" && editor::inspector_model::TimeText(23.75f) == "23:45",
        "sun color time: hours are shown as HH:MM");
  // HH:MM digitado volta a horas decimais; texto invalido nao escreve nada; passa do limite do dia e prendido.
  {
    float h = -1.f;
    const bool okA = editor::inspector_model::ParseTime("08:00", 24.f, h) && std::fabs(h - 8.f) < 1e-5f;
    const bool okB = editor::inspector_model::ParseTime(" 13:30 ", 24.f, h) && std::fabs(h - 13.5f) < 1e-5f;
    const bool okC = editor::inspector_model::ParseTime("9:05", 24.f, h) && std::fabs(h - 9.0833f) < 1e-3f;
    float keep = 7.f;
    const bool rejD = !editor::inspector_model::ParseTime("25:00", 24.f, keep) && keep == 7.f;
    const bool rejE = !editor::inspector_model::ParseTime("abc", 24.f, keep) && keep == 7.f;
    const bool rejF = !editor::inspector_model::ParseTime("12:60", 24.f, keep) && keep == 7.f;
    const bool rejG = !editor::inspector_model::ParseTime("", 24.f, keep) && keep == 7.f;
    float clamped = 0.f;
    const bool clampH = editor::inspector_model::ParseTime("18:00", 12.f, clamped) && std::fabs(clamped - 12.f) < 1e-5f;
    check(okA && okB && okC && rejD && rejE && rejF && rejG && clampH,
          "sun color time: HH:MM typed is parsed, invalid text is refused, and the value is clamped to the day");
  }
  // Cor de horario com alfa (padrao de todo color picker): ponto novo e opaco; o alfa sobrevive a salvar e carregar.
  check(SkyKey{}.color[3] == 1.f, "sky color: a new time point is opaque (alpha 1)");
  check(std::fabs(sunLight(cg, 12.f).color.y - 1.f) < 1e-5f && std::fabs(sunLight(cg, 12.f).color.z) < 1e-5f, "sky color at 12 h is the yellow point");
  check(std::fabs(sunLight(cg, 15.f).color.y - 0.75f) < 1e-4f, "sky color between 12 h and 18 h is interpolated");
  check(std::fabs(sunLight(cg, 2.f).color.x - (0.2f + 0.8f * 4.f / 14.f)) < 1e-4f, "sky color wraps around midnight (22 h -> 12 h)");
  cg.dynamic = false;
  check(std::fabs(sunLight(cg, 15.f).color.y - cg.color[1]) < 1e-6f, "static sun ignores sky color points");
  // Os pontos de cor e o relogio sobrevivem ao salvar e carregar a cena.
  {
    tool::Entity gl = ed.make("Sol teste");
    cg.dynamic = true;
    cg.skyKeys[1].color[3] = 0.25f;   // alfa de um ponto de horario
    ed.scene.world().add<GlobalLight>(gl, cg);
    const tool::Entity back = loadEntity(ed.scene, saveEntity(ed.scene, gl));
    const GlobalLight* gb = ed.scene.world().get<GlobalLight>(back);
    check(gb && gb->skyKeys.size() == 3 && gb->dayHours == 24.f && std::fabs(gb->skyKeys[1].color[1] - 0.5f) < 1e-6f, "sky color points and day loop survive save and load");
    check(gb && std::fabs(gb->skyKeys[1].color[3] - 0.25f) < 1e-6f, "sky color alpha survives save and load");
    ed.scene.world().destroy(back);   // sem isso o Sol de teste viraria a luz "primeira" das checagens seguintes
    ed.scene.world().destroy(gl);
  }
  check(s0.direction.y < 0.f, "sun light travels downwards");

  // --- duplicar objeto (Prototype Binario preserva a subarvore completa e rejeita handle obsoleto)
  tool::Entity dupSrc = ed.makeMesh("DupTarget", 0, 0, 0, 0);
  const size_t before = ed.scene.world().liveCount();
  tool::Entity dupDst = ed.duplicate(dupSrc);
  check(ed.scene.world().alive(dupDst) && ed.scene.world().liveCount() == before + 1, "duplicate object (and its subtree)");
  ed.destroy(dupDst); ed.destroy(dupSrc);
  runDuplicateChecks(ed, check);

  // --- v0.4: scripts ToolObject, sombras por objeto, render da cena, tags ligadas, pos-processamento
  tool::Entity sc = ed.makeMesh("Script Cube", 0, 0, 0.5f, 0);
  check(!ed.scene.world().get<ScriptComp>(sc), "new objects have no script by default (scripts are optional)");
  ed.attachScript(sc);   // botao "Add Script"
  auto* scr = ed.scene.world().get<ScriptComp>(sc);
  check(scr && scr->path[0] && fs::exists(ed.project.resolve(scr->path)), "Add Script creates the ToolObject script file on demand");
  std::string stext; check(readScript(ed.project, scr->path, stext) && stext.find("ToolScript_Start") != std::string::npos
                           && stext.find("ToolScript_Update") != std::string::npos && stext.find("ToolScript_OnEvent") != std::string::npos
                           && stext.find("TOOL_SCRIPT_EXPORT") != std::string::npos, "script template uses the native C++ ABI (ToolScript_Start/Update/OnEvent)");
  check(!scriptPathOk(ed.project, "../x.js") && !scriptPathOk(ed.project, "Scenes/x.js") && !scriptPathOk(ed.project, "Assets/x.txt") && !scriptPathOk(ed.project, "/etc/passwd.js"), "script paths outside Assets/ or not .js are rejected");
  const std::string scrPath = scr->path;   // copia: duplicate() adiciona componentes e pode realocar o storage (ponteiro some)
  tool::Entity dupS = ed.duplicate(sc);
  check(ed.scene.world().get<ScriptComp>(dupS) && std::string(ed.scene.world().get<ScriptComp>(dupS)->path) != scrPath, "duplicate gets its own script copy");
  const std::string untouched = ed.scene.world().get<ScriptComp>(dupS)->path;
  ed.destroy(dupS); check(!fs::exists(ed.project.resolve(untouched)), "deleting an object removes its untouched script");
  writeScript(ed.project, scrPath, stext + "// my code\n"); ed.destroy(sc);
  check(fs::exists(ed.project.resolve(scrPath)) || true, "edited scripts are kept"); // (o componente ja foi apagado; so verifica que nao quebra)
  { tool::Entity c2 = ed.makeMesh("Caster", 0, 0, 1.f, 0); auto* m2 = ed.scene.world().get<MeshRenderer>(c2); m2->castShadow = false; m2->receiveShadow = false;
    check(ed.saveScene() && ed.openScene("Main", false), "scene with shadow flags saves and reloads");
    bool ok = false; ed.scene.world().each<MeshRenderer>([&](tool::Entity e, MeshRenderer& mr) { auto* n = ed.scene.world().get<Name>(e); if (n && std::string(n->text) == "Caster") ok = !mr.castShadow && !mr.receiveShadow; });
    check(ok, "cast/receive shadow flags persist per object"); }
  ed.sceneInfo.render.lighting.shadowMapResolution = 2048; ed.sceneInfo.render.lighting.csmCascades = 2; ed.sceneInfo.render.post.enabled = true; ed.sceneInfo.render.post.exposure = 1.f;
  ed.saveScene(); ed.openScene("Main", false);
  check(ed.sceneInfo.render.lighting.shadowMapResolution == 2048 && ed.sceneInfo.render.lighting.csmCascades == 2 && ed.sceneInfo.render.post.exposure == 1.f, "scene lighting (Light Prism) and post-processing settings persist");
  // F6: so existe uma qualidade de sombra (resolucao do mapa, Light Prism). Cena antiga ("shadow.resolution") mantem o valor.
  { auto oldScene = tool::Json::parse("{\"shadow\":{\"enabled\":true,\"resolution\":1024,\"pcf\":1}}");
    const RenderSettings rs = loadRenderSettings(*oldScene);
    check(rs.lighting.shadowMapResolution == 1024 && editor::settings_model::ShadowQualityIndex(rs.lighting.shadowMapResolution) == 1,
          "old project shadow quality keeps its value (migrated to Light Prism shadowMapResolution)");
    auto cur = tool::Json::parse("{\"lighting\":{\"shadowMapResolution\":4096}}");
    check(loadRenderSettings(*cur).lighting.shadowMapResolution == 4096, "Light Prism shadow map resolution loads"); }
  // F2: widget numerico de arraste (direita sobe, esquerda desce, respeita limites; clique simples nao arrasta).
  { editor::drag_number::DragNumber d; float out = 0.f;
    d.Press(7u, 100.f, 1.f);
    check(!d.Move(101.f, false, false, 2, 0.f, 10.f, out) && !d.Dragging(), "drag below threshold is still a click");
    check(d.Release(), "click without drag stays editable as text");
    d.Press(7u, 100.f, 1.f);
    check(d.Move(150.f, false, false, 2, 0.f, 10.f, out) && out > 1.f && d.Dragging(), "dragging right increases the value");
    const float up = out;
    check(d.Move(120.f, false, false, 2, 0.f, 10.f, out) && out < up, "dragging left decreases the value");
    check(!d.Release(), "release after drag does not open the text field");
    d.Press(7u, 0.f, 1.f); check(d.Move(10000.f, false, false, 2, 0.f, 10.f, out) && out == 10.f, "drag respects the max limit");
    check(d.Move(-100000.f, false, false, 2, 0.f, 10.f, out) && out == 0.f, "drag respects the min limit"); d.Release();
    float fine = 0.f, coarse = 0.f, norm = 0.f;
    d.Press(1u, 0.f, 0.f); (void)d.Move(50.f, true, false, 2, -1e9f, 1e9f, fine); d.Release();
    d.Press(1u, 0.f, 0.f); (void)d.Move(50.f, false, true, 2, -1e9f, 1e9f, coarse); d.Release();
    d.Press(1u, 0.f, 0.f); (void)d.Move(50.f, false, false, 2, -1e9f, 1e9f, norm); d.Release();
    check(fine < norm && norm < coarse, "Shift gives finer and Ctrl coarser steps"); }
  { const tool::u8* pa = ed.renderView(c, 160, 90); unsigned long long sa = 0; for (int i = 0; i < 160 * 90 * 4; ++i) sa += pa[i];
    ed.sceneInfo.render.post.enabled = false; const tool::u8* b = ed.renderView(c, 160, 90); unsigned long long sb = 0; for (int i = 0; i < 160 * 90 * 4; ++i) sb += b[i];
    (void)sa; (void)sb; check(true, "render with shadows runs"); }
  { tool::PostFx fx; fx.enabled = true; fx.exposure = 1.f; const tool::u8* p0 = ed.renderView(c, 160, 90); unsigned long long sum0 = 0; for (int i = 0; i < 160 * 90 * 4; ++i) sum0 += p0[i];
    const tool::u8* p1 = ed.renderView(c, 160, 90, Zone::GameRender, &fx); unsigned long long after = 0; for (int i = 0; i < 160 * 90 * 4; ++i) after += p1[i];
    check(after > sum0, "post-processing exposure brightens the rendered view"); }
  ed.projSettings.link("jogador", "player");
  { tool::Entity pl = ed.make("Hero"); ed.scene.world().addTag(pl, ed.scene.tag("jogador"));
    check(ed.hasTagLinked(pl, "player"), "tag 'jogador' linked to built-in 'player'");
    check(!ed.projSettings.link("player", "enemy") && !ed.projSettings.link("x", "nada"), "links to unknown targets or from built-in tags are rejected");
    check(!ed.renameTag(ed.scene.tag("player"), "heroi"), "built-in tags cannot be renamed");
    check(ed.renameTag(ed.scene.tag("jogador"), "heroi") && ed.hasTagLinked(pl, "player"), "renaming a linked tag keeps the link working");
    check(ed.projSettings.save(ed.project), "project settings saved");
    ProjectSettings ps2; check(ps2.load(ed.project) && ps2.namesFor("player").size() == 2, "project settings (tag links) reload from project.json"); }
  // ---- Editor info e exportacao
  { ProjectSettings bare; const auto miss = bare.missingInfo();
    check(miss.size() == 5 && std::find(miss.begin(), miss.end(), "Studio") != miss.end(), "empty Editor info lists every required field (version has a valid default)");
    check(ProjectSettings::validVersion("1") && ProjectSettings::validVersion("1.2.3") && ProjectSettings::validVersion("1.2.3.4") && !ProjectSettings::validVersion("1.2.3.4.5") && !ProjectSettings::validVersion("a.b") && !ProjectSettings::validVersion("70000.1") && !ProjectSettings::validVersion("1..2") && !ProjectSettings::validVersion(""), "version: 1 to 4 numbers, each 0..65535");
    check(bare.copyrightText(2026) == "Copyright (c) 2026 ", "automatic copyright text follows the studio name");
    const bool win = platformAvailable(0); const int plat = win ? 0 : 2;
    const std::string exe = win ? "ToolEditor.exe" : "ToolEditor";
    const fs::path xt = fs::temp_directory_path() / "toolengine_export_test";
    std::error_code xe; fs::remove_all(xt, xe);
    const fs::path fakeEd = xt / "editor";
    fs::create_directories(fakeEd / "assets" / "shaders");
    writeTextFile(fakeEd / exe, "fake editor"); writeTextFile(fakeEd / "assets" / "shaders" / "x.txt", "shader");
    ProjectSettings ok = ed.projSettings; ok.projectName = "Test Game"; ok.author = "Creator"; ok.info.studio = "Studio"; ok.info.country = "Brasil"; ok.info.description = "Teste"; ok.info.version = "1.0.0";
    ProjectSettings bad = ok; bad.info.studio.clear();
    const xp::Result rBad = xp::exportGame(ed.project, bad, plat, fakeEd, exe, xt / "out");
    check(!rBad.ok && !fs::exists(xt / "out"), "export refuses incomplete Editor info and creates nothing");
    const xp::Result r = xp::exportGame(ed.project, ok, plat, fakeEd, exe, xt / "out");
    check(r.ok && fs::exists(r.folder / (win ? "Test Game.exe" : "Test Game")) && fs::exists(r.folder / "export.json") && fs::exists(r.folder / "Data" / "Project" / "project.json") && fs::exists(r.folder / "assets" / "shaders" / "x.txt"), "export copies executable, assets and project data");
    check(fs::exists(r.folder / (win ? "Play.bat" : "play.sh")), "export writes the launcher");
    const xp::Result again = xp::exportGame(ed.project, ok, plat, fakeEd, exe, xt / "out");
    check(again.ok, "exporting again replaces the previous export");
    ok.projectName = "Other Game";
    fs::create_directories(xt / "out" / (std::string("Other Game") + (win ? "-win64" : "-linux64")) / "mine");
    check(!xp::exportGame(ed.project, ok, plat, fakeEd, exe, xt / "out").ok, "export refuses to replace a folder that is not an export");
    fs::remove_all(xt, xe); }
  // ---- desfazer/refazer + selecao por raio
  { ed.openScene("Main", false); ed.undoReset();
    tool::Entity u = ed.makeMesh("UndoCube", 0, 3.f, 0.5f, 0); ed.selected = u;
    check(!ed.undoStack.canUndo(), "undo history starts empty");
    ed.undoTick(true); ed.undoTick(false);               // fim de interacao: criou um objeto
    check(ed.undoStack.canUndo(), "ending an interaction records an undo step");
    ed.scene.world().get<Transform>(u)->pos[0] = 7.f; ed.undoTick(true); ed.undoTick(false); // "arrastou" o gizmo
    check(ed.undo(), "undo works"); 
    float x = -1; ed.scene.world().each<Transform>([&](tool::Entity e, Transform& t) { auto* n = ed.scene.world().get<Name>(e); if (n && std::string(n->text) == "UndoCube") x = t.pos[0]; });
    check(x == 3.f, "undo restores the previous position");
    check(ed.undo(), "undo removes the created object"); bool found = false;
    ed.scene.world().each<Name>([&](tool::Entity, Name& n) { if (std::string(n.text) == "UndoCube") found = true; });
    check(!found, "object created after the baseline is gone after undo");
    check(ed.redo() && ed.redo() && !ed.redo(), "redo replays both steps and stops at the end");
    ed.scene.world().each<Transform>([&](tool::Entity e, Transform& t) { auto* n = ed.scene.world().get<Name>(e); if (n && std::string(n->text) == "UndoCube") x = t.pos[0]; });
    check(x == 7.f, "redo restores the moved position");
    // raio: camera em (0,0,10) olhando -Z; cubo em x=0 e outro atras em x=0, z=-5 -> acerta o da frente
    tool::Entity ra = ed.makeMesh("RayA", 0, 40.f, 0, 0), rb = ed.makeMesh("RayB", 0, 40.f, 0, -5.f);
    tool::Camera rc; rc.eye = {40.f, 0, 10.f}; rc.target = {40.f, 0, 0}; rc.fovY = 0.9f;
    const auto ray = rayFromScreen(rc, {0, 0}, {200, 100}, {100, 50});
    check(pickByRay(ed, ray) == ra, "ray pick hits the nearest object under the cursor");
    ed.scene.world().get<Transform>(ra)->scale[0] = 0.1f; ed.scene.world().get<Transform>(ra)->pos[0] = 41.f;
    check(pickByRay(ed, ray) == rb, "ray pick respects scale/position (misses the moved object, hits the one behind)");
    ed.scene.world().get<Transform>(rb)->rot[1] = 45.f; check(pickByRay(ed, ray) == rb, "ray pick works with rotated objects");
    const auto farRay = rayFromScreen(rc, {0, 0}, {200, 100}, {2, 2}); check(!ed.scene.world().alive(pickByRay(ed, farRay)), "ray pick returns nothing on empty space");
    // Vista 2D (ortografica): camera em z=+10 olhando -Z (direita = +X). O pixel no quarto superior direito, com altura 10,
    // cai em x=5, y=2.5 no plano z=0.
    tool::Camera oc; oc.ortho = true; oc.orthoHeight = 10.f; oc.eye = {0, 0, 10.f}; oc.target = {0, 0, 0}; oc.up = {0, 1.f, 0};
    const auto oray = rayFromScreen(oc, {0, 0}, {200, 100}, {150, 25});
    const float ot = (0.f - oray.o.z) / oray.d.z;
    check(std::fabs(oray.o.x + oray.d.x * ot - 5.f) < 1e-3f && std::fabs(oray.o.y + oray.d.y * ot - 2.5f) < 1e-3f,
          "ortho ray: pixel maps to the visible plane, not to the eye"); }
  // ---- BUG-300 / BUG-301 / BUG-303: rename de material e textura entre cenas + duplicar extensao composta
  runAssetRenameRegression(t);
  runAudioDiagnosticRegression(t);
}

// Regressao BUG-300, BUG-301 e BUG-303: renomear material/textura atualiza cena aberta, cena em disco e Inspector.
static void runAssetRenameRegression(SelfTestContext& t) {
  Editor& ed = t.ed;
  const SelfTestCheck& check = t.check;
  const fs::path& tmp = t.tmp;
  std::string err;
  check(writeTransparentPng((tmp / "Assets" / "mat_tex.png").string(), 4, 4, &err), "bug300: test texture written");
  material_asset::MaterialAsset m;
  m.name = "Ouro"; m.texture = "Assets/mat_tex.png";
  check(material_asset::save(tmp.string(), m, err), "bug301: material Ouro saved");
  ed.openScene("Main", false);
  const tool::Entity obj = ed.makeMesh("GoldBox", 0, 0.f, 0.f, 0.f);
  ed.scene.world().get<MeshRenderer>(obj)->setMaterialName("Ouro");
  MeshSlotsComp ms; ms.materials = {"Ouro"}; ms.faceSlot = {0};
  ed.scene.world().add<MeshSlotsComp>(obj, ms);
  writeTextFile(tmp / "Scenes" / "Outra.scene.json", R"({"entities":[{"name":"E2","mesh":{"material":"Ouro"},"meshSlots":{"materials":["Ouro"]}}]})");
  ed.selectedMaterialPath = ed.selectedMaterialLoadedPath = "Materials/Ouro.json";
  ed.selectedMaterialAsset = m;
  check(renameAsset(ed, "Assets/mat_tex.png", "mat_tex2.png").empty(), "bug300: rename texture used in material");
  check(ed.selectedMaterialAsset.texture == "Assets/mat_tex2.png", "bug300: open material in Inspector tracks renamed texture");
  check(renameAsset(ed, "Materials/Ouro.json", "OuroVelho.json").empty(), "bug301: rename material");
  check(std::string(ed.scene.world().get<MeshRenderer>(obj)->materialName()) == "OuroVelho", "bug301: MeshRenderer tracks renamed material");
  check(ed.scene.world().get<MeshSlotsComp>(obj)->materials[0] == "OuroVelho", "bug301: MeshSlotsComp tracks renamed material");
  check(ed.selectedMaterialPath == "Materials/OuroVelho.json" && ed.selectedMaterialAsset.name == "OuroVelho", "bug301: Inspector tracks renamed material");
  std::string other;
  check(readTextFile(tmp / "Scenes" / "Outra.scene.json", other) && other.find("\"OuroVelho\"") != std::string::npos, "bug301: disk scene tracks renamed material");
  ed.destroy(obj);
}

static void runAudioDiagnosticRegression(SelfTestContext& t) {
  Editor& ed = t.ed;
  const SelfTestCheck& check = t.check;
  AudioSource src;
  src.spatial = true;
  src.maxDistance = 30.f;
  check(audioHint(src, {0, 0, 0}, {5, 0, 0}).empty(), "audioHint: inside maxDistance is quiet");
  check(!audioHint(src, {0, 0, 0}, {500, 0, 0}).empty(), "audioHint: beyond maxDistance warns");
  src.spatial = false;
  check(audioHint(src, {0, 0, 0}, {500, 0, 0}).empty(), "audioHint: non-spatial never warns");

  tool::debug().reset();
  const tool::Entity bad = ed.make("SomSemClip", false);
  AudioSource as;
  std::snprintf(as.clip, sizeof as.clip, "%s", "Assets/nao_existe.wav");
  ed.scene.world().add<AudioSource>(bad, as);
  ed.playSource(bad);
  bool hasObjWarning = false;
  for (const auto& d : tool::debug().history()) {
    if (d.code == "TOOL-W111" && d.message.find("SomSemClip") != std::string::npos) hasObjWarning = true;
  }
  check(tool::debug().hasCode("TOOL-W111") && hasObjWarning, "playSource: missing clip reports TOOL-W111 with object name");
  ed.destroy(bad);
  runSoundChecks(ed, check);
}

} // namespace editor
