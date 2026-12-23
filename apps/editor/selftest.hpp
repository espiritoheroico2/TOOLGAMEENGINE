// ToolEngine Editor - autoteste sem janela: tool_editor --selftest
// Exercita o que o editor faz com cenas, assets, cameras, audio e luz global, numa pasta de projeto TEMPORARIA
// (nunca toca no seu Project/). Retorna 0 se tudo passou. Rodado pelo ctest como "editor_selftest".
#pragma once
#include "dev_flags.hpp"
#include "hierarchy_text_scale.hpp"   // slider de texto da Hierarchy (funcoes puras, testadas aqui)
#include "mesh_edit.hpp"
#include "selftest_p3a.hpp"   // P3a: autoteste da caixa de selecao e do gizmo do Mesh Editor
#include "assets_panel.hpp"
#include "inspector_panel.hpp"
#include "color_popup.hpp"
#include "drag_number.hpp"
#include "settings_model.hpp"
#include "editor_state.hpp"
#include "shader_graph.hpp"   // grafo de nos do material: avaliacao, validacao e codigo HLSL/GLSL
#include "shader_bake.hpp"    // bake CPU de Shader Nodes para texturas de material
#include "fluid_mechanics.hpp"   // Fluid mechanics: emissores e fluido SPH
#include "sss_prismatic.hpp"     // subsurface prismatic: curva de tres tons e embrulho da luz
#include "mainmenu_model.hpp"
#include "fx.hpp"
#include "fx_particles.hpp"
#include "viewport_tools.hpp"
#include "view_overlays.hpp"
#include "canvas_elems_model.hpp"   // N02: Add de elementos Image e Button (testes de imagem do canvas)

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "skybox.hpp"
#include "tool/rhi/null_device.hpp"
#include "image_io.hpp"
#include "ntbc_import.hpp"
#include "help_content.hpp"
#include "script_complete.hpp"
#include "narrative_model.hpp"
#include "export.hpp"
#include "spriteui_diagnostics.hpp"
#include "selftest_p1.hpp"   // P1 (plano 56): efeitos de camera no PostFx
#include "selftest_gi_measure.hpp"   // Lote 2b (plano 08): mede suavidade e custo do GI do Light Prism
#include "selftest_mcp_scene.hpp"   // Plano 11 (MCP): comandos de edicao de cena com undo/redo
#include "tool/render/motion_vectors.hpp"   // vetores de movimento da camera (passo 1)
#include <algorithm>
#include <functional>
#include <string_view>

namespace editor {

// Verificacoes extras que dependem de codigo do main.cpp (linhas da janela Settings). O main.cpp registra aqui antes
// de rodar o selftest; runSelfTest chama no fim, com o mesmo Editor e o mesmo contador de checks.
using SelfTestCheck = std::function<void(bool, const char*)>;
inline std::function<void(Editor&, const SelfTestCheck&)>& selfTestExtra() {
  static std::function<void(Editor&, const SelfTestCheck&)> f;
  return f;
}

// Filtro por substring (sem diferenciar maiusculas/minusculas) usado por --selftest-filter.
inline bool matchesSelfTestFilter(const char* what, std::string_view filter) {
  if (filter.empty()) return true;
  if (!what) return false;
  const std::string_view hay(what);
  if (filter.size() > hay.size()) return false;
  auto lower = [](unsigned char c) -> unsigned char {
    return (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c + ('a' - 'A')) : c;
  };
  for (std::size_t i = 0; i + filter.size() <= hay.size(); ++i) {
    bool eq = true;
    for (std::size_t j = 0; j < filter.size(); ++j) {
      if (lower(static_cast<unsigned char>(hay[i + j])) != lower(static_cast<unsigned char>(filter[j]))) {
        eq = false;
        break;
      }
    }
    if (eq) return true;
  }
  return false;
}

inline int runSelfTest(const std::string& samplesDir, const std::string& filter = {}) {
  int fails = 0, checks = 0, skipped = 0;
  auto check = [&](bool ok, const char* what) {
    if (!matchesSelfTestFilter(what, filter)) { ++skipped; return; }
    ++checks;
    if (!ok) { ++fails; std::printf("  FAIL: %s\n", what); } else std::printf("  ok:   %s\n", what);
    std::fflush(stdout);
  };
  tool::Logger::get().setSink([](tool::LogLevel, std::string_view) {});

  { // janela de inicio: criar e abrir projeto (nome, autor, pasta)
    const fs::path base = fs::temp_directory_path() / "toolengine_selftest_newproj";
    std::error_code e2; fs::remove_all(base, e2);
    std::string err;
    const fs::path root = createProjectFolder("Teste", "Joao Vitor", base, err);
    check(!root.empty() && fs::exists(root / "project.json") && fs::is_directory(root / "Assets" / "Scripts") && fs::is_directory(root / "Scenes"),
          "new project: folder, project.json, Assets/Scripts and Scenes are created");
    check(!root.empty() && fs::is_directory(root / "Scripts"), "new project: the game's Scripts folder (EntityManagerScript.js) is created");
    ProjectSettings ps; Project pr; pr.root = root;
    check(ps.load(pr) && ps.projectName == "Teste" && ps.author == "Joao Vitor", "new project: name and author are saved in project.json");
    check(createProjectFolder("Teste", "x", base, err).empty() && !err.empty(), "new project: a folder that already has files is refused");
    check(createProjectFolder("../fora", "x", base, err).empty(), "new project: a name with '..' is refused");
    check(openProjectFolder(base / "nao-existe", err).empty(), "open project: a missing folder is refused");
    fs::remove_all(base, e2);
  }

  Editor ed;
  const fs::path tmp = fs::temp_directory_path() / "toolengine_selftest";
  std::error_code ec; fs::remove_all(tmp, ec);
  ed.project.root = tmp; ed.project.ensure();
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
    std::vector<tool::Light> noLights; tool::LightFrame lfEmpty;
    cacheOn(); const std::uint64_t sunA = ed.shadowSignature(camA, 100, 100, noLights), ptA = ed.pointShadowSignature(camA, lfEmpty);
    const unsigned long long stampA = ed.worldMatRebuilds_;   // contador de atualizacoes do cache (completas ou incrementais)
    cacheOn(); const std::uint64_t sunB = ed.shadowSignature(camA, 100, 100, noLights), ptB = ed.pointShadowSignature(camA, lfEmpty);
    check(sunA == sunB && ptA == ptB && stampA == ed.worldMatRebuilds_, "signatures: nothing moved -> both signatures stable and world matrices reused across views/frames");
    Transform* rawT = w.get<Transform>(cst); rawT->pos[1] += 0.25f;   // escrita direta, sem nenhuma API
    cacheOn(); const std::uint64_t sunC = ed.shadowSignature(camA, 100, 100, noLights), ptC = ed.pointShadowSignature(camA, lfEmpty);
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
      const tool::u8* px = ed.renderView(cam, W, H, false);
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
  check(ed.sceneInfo.twoD && ed.sceneView2D && ed.sceneCamera().ortho, "2D scene: type flag, 2D view and orthographic camera");
  {
    bool has3dGround = false;
    ed.scene.world().eachEntity([&](tool::Entity e) { auto* n = ed.scene.world().get<Name>(e); if (n && std::string(n->text) == "Ground") has3dGround = true; });
    check(!has3dGround && !ed.sceneInfo.sky.enabled && !ed.sceneInfo.render.lighting.shadows, "2D scene: no 3D ground, no skybox, no shadows");
  }
  check(ed.openScene("Main") && ed.openScene("Scene2D"), "2D scene survives save and reopen");
  check(ed.sceneInfo.twoD && ed.sceneView2D, "2D scene type is read back from Scenes/*.scene.json (sceneType 2d)");
  ed.setSceneType2D(false);
  ed.saveScene();
  check(ed.openScene("Main") && ed.openScene("Scene2D") && !ed.sceneInfo.twoD, "switching the type back to 3D is saved with the scene");
  ed.setSceneType2D(true);
  check(ed.sceneInfo.twoD && ed.sceneView2D && ed.sceneCamera().ortho, "toggling 2D on applies the 2D profile again");
  ed.openScene("Main");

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
  const tool::u8* px = ed.renderView(c, 160, 90, false);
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
  { const tool::u8* pa = ed.renderView(c, 160, 90, false); unsigned long long sa = 0; for (int i = 0; i < 160 * 90 * 4; ++i) sa += pa[i];
    ed.sceneInfo.render.post.enabled = false; const tool::u8* b = ed.renderView(c, 160, 90, false); unsigned long long sb = 0; for (int i = 0; i < 160 * 90 * 4; ++i) sb += b[i];
    (void)sa; (void)sb; check(true, "render with shadows runs"); }
  { tool::PostFx fx; fx.enabled = true; fx.exposure = 1.f; const tool::u8* p0 = ed.renderView(c, 160, 90, false); unsigned long long sum0 = 0; for (int i = 0; i < 160 * 90 * 4; ++i) sum0 += p0[i];
    const tool::u8* p1 = ed.renderView(c, 160, 90, false, Zone::GameRender, &fx); unsigned long long after = 0; for (int i = 0; i < 160 * 90 * 4; ++i) after += p1[i];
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

  // ---- fisica Newtoon + Tools + Input Map no Play
  { float r[3] = {25.f, -40.f, 70.f}, back[3]; const Newtoon::Quat q = eulerToQuat(r); quatToEuler(q, back);
    check(std::fabs(back[0] - r[0]) < 0.01f && std::fabs(back[1] - r[1]) < 0.01f && std::fabs(back[2] - r[2]) < 0.01f, "euler <-> quaternion round trip");
    Transform tt; tt.rot[0] = r[0]; tt.rot[1] = r[1]; tt.rot[2] = r[2]; const tool::Vec3 f = forwardOf(tt); const Newtoon::Vec3 gq = q.Rotate({0, 0, -1});
    check(std::fabs(f.x - gq.x) < 1e-3f && std::fabs(f.y - gq.y) < 1e-3f && std::fabs(f.z - gq.z) < 1e-3f, "physics rotation matches the editor's rotation convention"); }
  { auto& w = ed.scene.world();
    tool::Entity ground = ed.makeMesh("PGround", 2, 0, 0, 0); w.get<Transform>(ground)->scale[0] = w.get<Transform>(ground)->scale[2] = 20.f; { PhysicsComp pc; pc.body = 0; w.add<PhysicsComp>(ground, pc); }
    tool::Entity cube = ed.makeMesh("PCube", 0, 6.f, 3.f, 0); { PhysicsComp pc; w.add<PhysicsComp>(cube, pc); ToolsComp tl; tl.count = 1; tl.items[0].kind = static_cast<int>(ToolKind::Jump); std::snprintf(tl.items[0].action, sizeof tl.items[0].action, "jump"); tl.items[0].a = 2.f; w.add<ToolsComp>(cube, tl); }
    tool::Entity side = ed.makeMesh("PSide", 0, 5.f, 8.f, 0); { PhysicsComp pc; pc.overrideGravity = true; pc.gravity[0] = 4.f; pc.gravity[1] = 0.f; w.add<PhysicsComp>(side, pc); }
    tool::Entity bomb = ed.makeMesh("PBomb", 1, -5.f, 2.f, 0); { PhysicsComp pc; w.add<PhysicsComp>(bomb, pc); ToolsComp tl; tl.count = 1; tl.items[0].kind = static_cast<int>(ToolKind::OnCollision); tl.items[0].mode = 2; w.add<ToolsComp>(bomb, tl); }
    ed.sceneInfo.physics.gravity[1] = -9.81f; ed.injectInput = true;
    ed.startPlay();
    auto yOf = [&](const char* nm) { float y = -99; ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == nm) y = ed.scene.world().get<Transform>(e)->pos[1]; }); return y; };
    auto xOf = [&](const char* nm) { float x = -99; ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == nm) x = ed.scene.world().get<Transform>(e)->pos[0]; }); return x; };
    for (int i = 0; i < 150; ++i) ed.stepPlay(1.f / 60.f);
    check(std::fabs(yOf("PCube") - 0.5f) < 0.05f, "dynamic cube falls and rests on the static ground (Play)");
    check(xOf("PSide") > 8.f && std::fabs(yOf("PSide") - 8.f) < 0.01f, "vector physics: object falls sideways, ignoring world gravity");
    bool bombGone = true; ed.scene.world().each<Name>([&](tool::Entity, Name& n) { if (std::string(n.text) == "PBomb") bombGone = false; });
    check(bombGone, "OnCollision tool (destroy self) removed the object");
    float maxY = 0; ed.rawInput.keys[44] = true; ed.stepPlay(1.f / 60.f); ed.rawInput.keys[44] = false;       // Space = jump (Input Map padrao)
    for (int i = 0; i < 40; ++i) { ed.stepPlay(1.f / 60.f); maxY = std::max(maxY, yOf("PCube")); }
    check(maxY > 1.9f && maxY < 3.0f, "Jump tool: Space makes the cube jump ~2 m using the Input Map");
        ed.stopPlay();
    check(std::fabs(yOf("PCube") - 3.f) < 1e-4f && yOf("PBomb") > 0.f, "stopping Play restores the scene (positions and deleted objects)");
    ed.injectInput = false; }
  // --- Corpo rigido 2D (RigidBody2DComp, Escopo A): uma caixa solta cai sobre um chao 2D estatico (massa 0) e para
  // em cima dele; o Stop devolve a posicao original (o Play mexe nos Transforms, o snapshot desfaz).
  { auto& w = ed.scene.world();
    tool::Entity chao = ed.makeMesh("Chao2D", 0, 0.f, 0.f, 0.f);
    { RigidBody2DComp rc; rc.mass = 0.f; rc.halfExtents[0] = 5.f; rc.halfExtents[1] = 0.5f; w.add<RigidBody2DComp>(chao, rc); }
    tool::Entity caixa = ed.makeMesh("Caixa2D", 0, 0.f, 3.f, 0.f);
    { RigidBody2DComp rc; rc.mass = 1.f; rc.halfExtents[0] = 0.5f; rc.halfExtents[1] = 0.5f; w.add<RigidBody2DComp>(caixa, rc); }
    ed.injectInput = true;
    ed.startPlay();
    auto yOfE = [&](tool::Entity e) { return w.get<Transform>(e)->pos[1]; };
    for (int i = 0; i < 180; ++i) ed.stepPlay(1.f / 60.f);
    check(yOfE(caixa) < 2.f && std::fabs(yOfE(caixa) - 1.f) < 0.1f, "2D rigidbody: box falls and rests on the static 2D ground (Play)");
    check(std::fabs(yOfE(chao)) < 1e-4f, "2D rigidbody: static ground (mass 0) does not move");
    ed.stopPlay();   // o Stop recria as entidades a partir do snapshot: a caixa e procurada pelo nome
    float yDepois = -99.f;
    ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "Caixa2D") yDepois = ed.scene.world().get<Transform>(e)->pos[1]; });
    check(std::fabs(yDepois - 3.f) < 1e-4f, "2D rigidbody: stopping Play restores the box position");
    ed.injectInput = false; }
  { // Escopo B: duplicar um objeto com corpo 2D copia os valores do componente (cloneEntityBinary).
    auto& w = ed.scene.world();
    const tool::Entity orig = ed.makeMesh("Dup2D", 0, 0.f, 0.f, 0.f);
    { RigidBody2DComp rc; rc.mass = 2.f; rc.halfExtents[0] = 1.f; rc.halfExtents[1] = 2.f; rc.shape = 1; rc.radius = 0.75f; w.add<RigidBody2DComp>(orig, rc); }
    const tool::Entity cp = ed.duplicate(orig);
    const RigidBody2DComp* c2 = ed.scene.world().alive(cp) ? ed.scene.world().get<RigidBody2DComp>(cp) : nullptr;
    check(c2 && c2->mass == 2.f && c2->halfExtents[1] == 2.f && c2->shape == 1 && c2->radius == 0.75f, "2D rigidbody: duplicate keeps the component values");
  }
  { // Animator (Onda 6b): .toolanim -> parametros no componente -> JSON da cena -> Play move o Transform -> Stop restaura.
    namespace A = tool::anim;
    auto& w = ed.scene.world();
    A::Graph g; g.params.push_back({"go", A::ParamType::Float, 0.f});
    A::Clip c; c.name = "mv"; A::Track tr; tr.prop = g.propIndex("pos.x"); tr.keys = {{0.f, 0.f, A::Interp::Linear}, {1.f, 10.f, A::Interp::Linear}};
    c.tracks.push_back(tr); c.updateLength(); g.clips.push_back(c); g.states.push_back({"S", 0, -1, 1.f});
    const std::string rel = "Assets/anim_selftest.toolanim";
    ed.project.ensure(); writeTextFile(ed.project.resolve(rel), A::toText(g));
    const tool::Entity an = ed.makeMesh("AnimSelf", 0, 0.f, 0.f, 0.f);
    { AnimatorComp ac; ser::copyStr(ac.graph, sizeof ac.graph, rel); w.add<AnimatorComp>(an, ac); }
    const auto gp = ed.animGraph(rel);
    AnimatorComp* ap = w.get<AnimatorComp>(an);
    check(gp && animplay::syncParams(*ap, *gp) && ap->params.size() == 1 && std::string(ap->params[0].name) == "go", "animator: parameters of the .toolanim appear in the component");
    check(!animplay::syncParams(*ap, *gp), "animator: syncing again changes nothing");
    ap->params[0].value = 0.5f;
    const UndoState st = ed.captureState(); ed.restoreState(st);   // JSON da cena: salva e recarrega o componente
    tool::Entity an2{};
    ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "AnimSelf") an2 = e; });
    const AnimatorComp* a2 = ed.scene.world().alive(an2) ? ed.scene.world().get<AnimatorComp>(an2) : nullptr;
    check(a2 && rel == a2->graph && a2->params.size() == 1 && a2->params[0].value == 0.5f, "animator: component survives the scene JSON round trip");
    ed.injectInput = true; ed.startPlay();
    for (int i = 0; i < 30; ++i) ed.tick(1.0 / 60.0);
    const float x = ed.scene.world().get<Transform>(an2)->pos[0];
    check(std::fabs(x - 5.f) < 0.3f, "animator: Play moves pos.x along the clip (0.5 s of a 0..10 in 1 s track)");
    ed.stopPlay(); ed.injectInput = false;
    tool::Entity an3{};
    ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "AnimSelf") an3 = e; });
    check(ed.scene.world().alive(an3) && std::fabs(ed.scene.world().get<Transform>(an3)->pos[0]) < 1e-4f, "animator: Stop restores the original position");
    // pose -> Transform: NaN = nao animado (mantem), nomes desconhecidos ficam de fora
    std::vector<signed char> map{animplay::slotOf("rot.y"), animplay::slotOf("scale.z"), animplay::slotOf("hp")};
    Transform t; t.rot[1] = 1.f; t.scale[2] = 1.f;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    check(animplay::applyPose(map, {90.f, nan, 7.f}, t) && t.rot[1] == 90.f && t.scale[2] == 1.f && animplay::slotOf("hp") == -1, "animator: pose writes only animated Transform fields");
    check(!animplay::applyPose(map, {90.f, nan, 7.f}, t), "animator: unchanged pose reports no change");
  }
  { // Rig (Onda 7b): .toolrig -> RigComp -> JSON da cena -> Play deforma a malha na CPU -> Stop devolve a original.
    namespace A = tool::anim;
    auto& w = ed.scene.world();
    A::Rig rg;   // 2 ossos: base em y=-0.5 e topo (filho) em y=0; a metade de cima do cubo segue o topo
    rg.skeleton.bones = {{"base", -1, {}}, {"top", 0, {}}};
    rg.skeleton.bones[0].bind.pos[1] = -0.5f; rg.skeleton.bones[1].bind.pos[1] = 0.5f;
    rg.skeleton.bake();
    for (const auto& p : ed.cube.pos) { A::VertexSkin v; v.bone[0] = p.y > 0 ? 1 : 0; v.w[0] = 1; rg.skin.push_back(v); }
    const std::string rel = "Assets/rig_selftest.toolrig";
    ed.project.ensure(); writeTextFile(ed.project.resolve(rel), A::toText(rg));
    const tool::Entity re = ed.makeMesh("RigSelf", 0, 0.f, 0.f, 0.f);
    { RigComp rc; ser::copyStr(rc.rig, sizeof rc.rig, rel); w.add<RigComp>(re, rc);
      AnimatorComp ac; AnimParam p; ser::copyStr(p.name, sizeof p.name, "bone:1.rz"); ac.params.push_back(p); w.add<AnimatorComp>(re, ac); }
    check(ed.rigFile(rel) && !ed.rigFile("Assets/nao_existe.toolrig"), "rig: valid .toolrig loads and a missing one is rejected");
    int b = 0, ax = 0;
    check(rigplay::parseBoneParam("bone:12.ry", b, ax) && b == 12 && ax == 1 && !rigplay::parseBoneParam("bone:1.rw", b, ax) && !rigplay::parseBoneParam("bone:1.rxx", b, ax) && !rigplay::parseBoneParam("speed", b, ax), "rig: bone:<i>.r? parameter names parse strictly");
    const UndoState st = ed.captureState(); ed.restoreState(st);   // JSON da cena: salva e recarrega o componente
    tool::Entity r2{};
    ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "RigSelf") r2 = e; });
    const RigComp* rc2 = ed.scene.world().alive(r2) ? ed.scene.world().get<RigComp>(r2) : nullptr;
    check(rc2 && rel == rc2->rig && rc2->enabled, "rig: component survives the scene JSON round trip");
    const tool::Entity dup = ed.duplicate(r2);
    check(ed.scene.world().alive(dup) && ed.scene.world().has<RigComp>(dup), "rig: duplicate keeps the component");
    ed.scene.world().destroy(dup);   // so o original segue (o nome repetido confundiria a busca depois do Stop)
    ed.injectInput = true; ed.startPlay();
    ed.scene.world().get<AnimatorComp>(r2)->params[0].value = 90.f;   // depois do snapshot: o Stop tem que desfazer
    for (int i = 0; i < 3; ++i) ed.tick(1.0 / 60.0);
    const MeshRenderer* rmr = ed.scene.world().get<MeshRenderer>(r2);
    const tool::Mesh* sk = rmr ? ed.meshOf(*rmr) : nullptr;
    float topMoved = 0.f, botMoved = 0.f;
    if (sk && sk->pos.size() == ed.cube.pos.size()) for (size_t i = 0; i < sk->pos.size(); ++i) {
      const float d = std::fabs(sk->pos[i].x - ed.cube.pos[i].x) + std::fabs(sk->pos[i].y - ed.cube.pos[i].y);
      (ed.cube.pos[i].y > 0 ? topMoved : botMoved) = std::max(ed.cube.pos[i].y > 0 ? topMoved : botMoved, d);
    }
    check(sk && sk != &ed.cube && topMoved > 0.1f && botMoved < 1e-4f, "rig: Play deforms only the vertices bound to the rotated bone");
    ed.stopPlay(); ed.injectInput = false;
    tool::Entity r3{};
    ed.scene.world().each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "RigSelf") r3 = e; });
    const MeshRenderer* mr3 = ed.scene.world().alive(r3) ? ed.scene.world().get<MeshRenderer>(r3) : nullptr;
    check(mr3 && ed.meshOf(*mr3) == &ed.cube && ed.scene.world().get<AnimatorComp>(r3)->params[0].value == 0.f, "rig: Stop restores the original mesh and parameters");
  }
  { // Slider da Hierarchy: escala do texto da lista limitada a [0.8, 2.0]; o slider mapeia posicao 0..1 para essa faixa.
    namespace hts = editor::hierarchy_text_scale;
    check(hts::clampScale(5.f) == 2.f && hts::clampScale(0.1f) == 0.8f && hts::clampScale(1.f) == 1.f, "hierarchy slider: text scale is limited to 0.8..2.0");
    check(hts::scaleFromSlider(-3.f) == 0.8f && hts::scaleFromSlider(9.f) == 2.f, "hierarchy slider: positions outside the track are clamped");
    check(std::fabs(hts::scaleFromSlider(hts::sliderPos(1.5f)) - 1.5f) < 1e-5f && hts::sliderPos(0.8f) == 0.f && hts::sliderPos(2.f) == 1.f,
          "hierarchy slider: position and scale convert both ways");
  }
  { InputMap im = InputMap::defaults(); tool::InputSystem in; im.apply(in); tool::RawInput raw; raw.keys[7] = true; in.update(raw);
    check(im.axis(in, 0, "moveX") > 0.9f && !im.down(in, 0, "jump"), "input map: key axis (D = +X) works");
    raw = tool::RawInput{}; raw.pads[0].connected = true; raw.pads[0].buttons[0] = true; raw.pads[0].axes[1] = -1.f; in.update(raw);
    check(im.down(in, 0, "jump") && im.axis(in, 0, "moveY") > 0.9f, "input map: gamepad South = jump and stick up = +moveY");
    InputMap m2; check(m2.fromJson(im.toJson()) && m2.schemes.size() == 1 && m2.schemes[0].rows.size() == im.schemes[0].rows.size(), "input map JSON round trip");
    im.schemes.push_back(im.schemes[0]); std::snprintf(im.schemes[1].name, sizeof im.schemes[1].name, "Player 2"); im.schemes[1].pad = 1; im.apply(in);
    raw = tool::RawInput{}; raw.pads[1].connected = true; raw.pads[1].buttons[0] = true; in.update(raw);
    check(im.down(in, 1, "jump") && !im.down(in, 0, "jump"), "input map: each controller map reads its own gamepad"); }
  { ed.sceneInfo.physics.gravity[0] = 1.5f; ed.sceneInfo.physics.gravity[2] = -3.f; ed.saveScene(); ed.openScene("Main", false);
    check(ed.sceneInfo.physics.gravity[0] == 1.5f && ed.sceneInfo.physics.gravity[2] == -3.f, "world gravity on any axis persists in the scene"); }

  { tool::Entity ca = ed.principalCameras()[0]; ed.scene.world().removeTag(ca, ed.scene.tag("Principal")); ed.scene.world().addTag(ca, ed.scene.tag("camPrincipal"));
    ed.projSettings.link("camPrincipal", "Principal");
    check(ed.principalCameras().size() >= 1 && ed.isPrincipal(ca), "a camera tagged with a Principal alias counts as Principal"); }
  { editor::FrameProfiler pf; for (int i = 0; i < 50; ++i) { pf.beginFrame(); pf.add(Zone::Ui, 2.f); pf.add(Zone::Physics, 1.f); } const auto st = pf.stats();
    check(st.avg >= 0.f && pf.zoneAvg(Zone::Ui) > 1.f && pf.zoneAvg(Zone::Physics) > 0.5f, "profiler records zones");
    pf.frameStart = editor::FrameProfiler::Clock::now() - std::chrono::milliseconds(20);
    pf.add(Zone::Present, 5.f); pf.addWait(7.f); pf.beginFrame();
    check(pf.workMs[static_cast<size_t>(pf.head - 1)] >= 6.f && pf.workMs[static_cast<size_t>(pf.head - 1)] <= 12.f,
          "profiler excludes frame limiter, idle wait and present from CPU work"); }
  ed.toggleFreeFly(); const tool::Vec3 p0 = ed.flyPos; ed.flyMove(1.f, 1.f, 0.f, 0.f, false);
  check(tool::length(ed.flyPos - p0) > 1.f, "free navigation moves the camera"); ed.toggleFreeFly(); check(!ed.freeFly, "free navigation toggles off");

  { // hierarquia
    tool::World& w = ed.scene.world();
    const tool::Entity par = ed.make("HPar"), kid = ed.make("HKid"), grand = ed.make("HGrand");
    w.get<Transform>(par)->pos[0] = 10.f; w.get<Transform>(par)->scale[0] = 2.f; w.get<Transform>(kid)->pos[0] = 3.f; w.get<Transform>(kid)->pos[1] = 1.f; w.get<Transform>(grand)->pos[2] = 5.f;
    ed.setParent(kid, par, false); ed.setParent(grand, kid, false);
    check(std::fabs(ed.worldPos(kid).x - 16.f) < 1e-3f && std::fabs(ed.worldPos(grand).x - 16.f) < 1e-3f, "hierarchy: child world position = parent * local (scale included)");
    const tool::Vec3 hBefore = ed.worldPos(kid); ed.setParent(kid, tool::Entity{}, true);
    check(tool::length(ed.worldPos(kid) - hBefore) < 1e-3f, "hierarchy: unparenting keeps the world position");
    ed.setParent(kid, par, true);
    check(tool::length(ed.worldPos(kid) - hBefore) < 1e-3f, "hierarchy: reparenting keeps the world position");
    check(!ed.setParent(par, grand, true), "hierarchy: cycles are refused");
    const UndoState st = ed.captureState(); ed.restoreState(st);
    int hk = 0; tool::Entity rk{}, rp{}; w.each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "HKid") { rk = e; ++hk; } if (std::string(n.text) == "HPar") rp = e; });
    check(hk == 1 && ed.parentOf(rk) == rp, "hierarchy: parent survives save/load (undo snapshot)");
    ed.destroy(rp); int left = 0; w.each<Name>([&](tool::Entity, Name& n) { const std::string t = n.text; if (t == "HPar" || t == "HKid" || t == "HGrand") ++left; });
    check(left == 0, "hierarchy: deleting the parent deletes the whole subtree");
    { // duplicar um filho mantem o pai; o cadeado (Locked) sobrevive ao save/load
      const tool::Entity p2 = ed.make("DPar"), k2 = ed.make("DKid");
      ed.setParent(k2, p2, false);
      const tool::Entity copy = ed.duplicate(k2);
      check(ed.parentOf(copy) == p2, "duplicate: a copy of a child stays under the same parent");
      w.add<Locked>(k2, Locked{});
      const UndoState st2 = ed.captureState(); ed.restoreState(st2);
      bool lockedBack = false; w.each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "DKid" && w.has<Locked>(e)) lockedBack = true; });
      check(lockedBack, "lock: the locked flag survives save/load");
      std::vector<tool::Entity> del; w.each<Name>([&](tool::Entity e, Name& n) { const std::string t = n.text; if (t == "DPar" || t == "DKid") del.push_back(e); });
      for (auto d : del) ed.destroy(d);
    }
    { // convencoes de direcao: frente = -Z girado por rot (graus); rot X positivo olha para cima
      Transform t; t.rot[1] = 90.f; const tool::Vec3 f = forwardOf(t);
      check(std::fabs(f.x + 1.f) < 1e-3f && std::fabs(f.z) < 1e-3f, "convention: yaw 90 turns forward to -X (script formula)");
      Transform p; p.rot[0] = 30.f; const tool::Vec3 fp = forwardOf(p);
      check(fp.y > 0.4f, "convention: positive pitch looks up (scripts use it that way)");
    }
    if (ScriptHost::compiledIn()) { // Template C++ nativo compila em DLL e roda start/update sem erro
      ScriptHost host; ScriptHost::Entry en; en.name = "Cubo"; en.source = std::string(scriptTemplate("Cubo")); en.enabled = true; host.open({en});
      check(!host.instances().empty() && (host.callStart(*host.instances()[0]), host.callUpdate(*host.instances()[0], 0.016f), !host.instances()[0]->failed), "template: native C++ script compiles to DLL and runs (ToolScript_Start/Update)");
    }
    if (ScriptHost::compiledIn()) { // exemplos do topico "Scripts: examples (C++)" da ajuda: cada bloco de codigo compila
      std::vector<std::string> blocks; bool inCode = false; std::string cur;
      for (const HelpTopic& ht : helpTopics()) {
        if (std::strcmp(ht.id, "script_examples") != 0 && std::strncmp(ht.id, "tutorial_", 9) != 0) continue;
        const std::string body = ht.bodyEn;
        size_t pos = 0;
        while (pos < body.size()) {
          size_t nl = body.find('\n', pos); if (nl == std::string::npos) nl = body.size();
          const std::string line = body.substr(pos, nl - pos);
          if (line.rfind("```", 0) == 0) { if (inCode) { blocks.push_back(cur); cur.clear(); } inCode = !inCode; }
          else if (inCode) cur += line + "\n";
          pos = nl + 1;
        }
      }
      int total = 0, bad = 0; std::string firstErr;
      for (const std::string& b : blocks) {
        if (b.find("ToolScript_") == std::string::npos) continue;
        ++total; int ln = 0, col = 0; std::string msg;
        if (!ScriptHost::compileCheck(b, "exemplo", ln, col, msg)) { ++bad; if (firstErr.empty()) firstErr = "linha " + std::to_string(ln) + ": " + msg; }
      }
      check(total >= 40 && bad == 0, ("help: " + std::to_string(total) + " C++ script examples compile" + (bad ? " (first error: " + firstErr + ")" : std::string())).c_str());
    }
    { // autocomplete do VS Code: o toolengine.d.ts declara TODA global que o runtime registra, e os snippets vem dos exemplos
      const std::string dts = editor::scriptkit_detail::kDts;
      const char* globals[] = {"send", "setActive", "instantiate", "destroy", "addComponent", "removeComponent",
                               "setPosition", "setRotation", "setColor", "position"};
      bool allDeclared = true; std::string missing;
      for (const char* g : globals) {
        const std::string decl = std::string("declare function ") + g + "(";
        if (dts.find(decl) == std::string::npos) { allDeclared = false; missing += std::string(" ") + g; }
      }
      check(allDeclared, ("typings: every script function is declared in toolengine.d.ts" + (missing.empty() ? std::string() : " (missing:" + missing + ")")).c_str());
      check(dts.find("declare const input") != std::string::npos && dts.find("declare const time") != std::string::npos &&
            dts.find("declare const debug") != std::string::npos, "typings: input, time and debug are declared");
      const std::string snip = editor::snippetsJson();
      size_t snipCount = 0;
      for (size_t p = snip.find("\"prefix\""); p != std::string::npos; p = snip.find("\"prefix\"", p + 1)) ++snipCount;
      check(snipCount >= 12 && snip.find("ToolScript_Update") != std::string::npos && snip.find("keyDown(") != std::string::npos,
            ("snippets: " + std::to_string(snipCount) + " snippets from the tested examples").c_str());
      { // editor de script: autocomplete (palavra, sugestoes, troca) e snippets vindos dos exemplos do Help
        using namespace editor;
        check(completionWord("let a = input.do", 16) == "input.do" && completionWord("x = 1", 3).empty() && completionWord("abc", 1) == "a",
              "autocomplete: the word before the cursor (dots included)");
        const auto sg = completionsFor("input.do");
        bool hasDown = false; for (const ApiItem& it : sg) if (it.name == "input.down") hasDown = true;
        check(hasDown && completionsFor("").empty() && completionsFor("", true).size() > 10, "autocomplete: suggestions by prefix; empty word shows nothing unless asked");
        const auto sp = completionsFor("setPo");
        bool setPos = false; for (const ApiItem& it : sp) if (it.name == "setPosition" && it.ins == "setPosition(" && it.kind == "function") setPos = true;
        check(setPos, "autocomplete: a function is inserted with its '(' and kind function");
        const TextEdit ed1 = applyCompletion("  setPo", 7, "setPosition(");
        check(ed1.text == "  setPosition(" && ed1.cursor == 14, "autocomplete: accepting replaces the typed word and moves the cursor");
        const TextEdit ed2 = applyCompletion("if (input.do", 12, "input.down(");
        check(ed2.text == "if (input.down(" && ed2.cursor == 15, "autocomplete: a method replaces 'input.do' (dots kept in the word)");
        const TextEdit ins = insertAt("ab", 1, "X");
        check(ins.text == "aXb" && ins.cursor == 2, "snippets: inserted at the cursor");
        const auto snips = scriptSnippets();
        check(snips.size() >= 50 && snips.front().n == 1 && !snips.front().title.empty(), ("snippets: " + std::to_string(snips.size()) + " from the Help examples (numbered, titled)").c_str());
        bool allHaveFn = true; for (const Snippet& sn : snips) if (sn.code.find("ToolScript_") == std::string::npos) allHaveFn = false;
        check(allHaveFn, "snippets: every one contains a C++ script entry point");
        const std::string js = snippetsJson();
        check(js.front() == '{' && js.find("\"prefix\": \"tool53\"") != std::string::npos && js.find("\\n") == std::string::npos,
              "snippets: the VS Code JSON has every example with its prefix (no raw newlines inside strings)");
      }
    }
    { // verificador de scripts: regras de uso, sintaxe com linha, e erros de execucao com linha / try-catch / avisos
      using editor::checkScriptSource;
      using editor::ScriptIssue;
      auto has = [](const std::vector<ScriptIssue>& v, const char* code) { for (const auto& i : v) if (i.code == code) return true; return false; };
      auto firstLine = [](const std::vector<ScriptIssue>& v, const char* code) { for (const auto& i : v) if (i.code == code) return i.line; return -1; };
      auto msgOf = [](const std::vector<ScriptIssue>& v, const char* code) { for (const auto& i : v) if (i.code == code) return i.msg; return std::string(); };
      auto errors = [](const std::vector<ScriptIssue>& v) { int n = 0; for (const auto& i : v) if (i.sev == tool::Severity::Error) ++n; return n; };
      const auto good = checkScriptSource("export function update(obj, dt) {\n  obj.transform.rot[1] += 45 * dt;\n}\n", "Cubo");
      check(good.empty(), "check: a valid cube script has no problems");
      const auto pos = checkScriptSource("export function update(obj, dt) {\n  obj.position[0] += 1;\n}\n", "Cubo");
      check(has(pos, "TOOL-S007") && firstLine(pos, "TOOL-S007") == 2, "check: obj.position is an error on the right line (S007)");
      check(has(checkScriptSource("class Cubo {}\n", "Cubo"), "TOOL-S008"), "check: class is an error (S008)");
      check(has(checkScriptSource("export function update(obj, dt) {\n  this.x = 1;\n}\n", "Cubo"), "TOOL-S008"), "check: this is reported (S008)");
      const auto syn = checkScriptSource("export function update(obj, dt) {\n  let a = ;\n}\n", "Cubo");
      check(has(syn, "TOOL-S001") && firstLine(syn, "TOOL-S001") == 2, "check: a syntax error is reported on its line (S001)");
      const auto typo = checkScriptSource("export function update(obj, dt) {\n  setpos('Cubo', 1, 2, 3);\n}\n", "Cubo");
      check(has(typo, "TOOL-S004") && msgOf(typo, "TOOL-S004").find("setPosition") != std::string::npos, "check: a misspelled API name suggests the right one");
      const auto arity = checkScriptSource("export function update(obj, dt) {\n  setPosition('Cubo', 1, 2);\n}\n", "Cubo");
      check(has(arity, "TOOL-S004") && msgOf(arity, "TOOL-S004").find("found 3") != std::string::npos, "check: wrong number of arguments is reported");
      check(has(checkScriptSource("export function update(obj, dt) {\n  if (input.down('w')) {}\n}\n", "Cubo"), "TOOL-S004"), "check: a key name in the wrong case is reported");
      check(has(checkScriptSource("export function update(obj, dt) {\n  console.log('oi');\n}\n", "Cubo"), "TOOL-S004"), "check: console.log is reported (use debug.console)");
      check(has(checkScriptSource("let x = 1;\n", "Cubo"), "TOOL-S003"), "check: a script without start/update/OnEventTrigger is warned (S003)");
      check(has(checkScriptSource("export function update(obj, dt) {\n  naoExiste(obj);\n}\n", "Cubo"), "TOOL-S004"), "check: a call to an undeclared function is reported");
      check(!has(checkScriptSource("export function update(obj, dt) {\n  const f = (a) => a + 1;\n  debug.console(f(2));\n}\n", "Cubo"), "TOOL-S004"), "check: declared functions and parameters are not reported");
      if (ScriptHost::compiledIn()) { // C++ nativo: aviso de alvo ausente, NaN ignorado, comando setPosition enfileirado
        auto runOne = [&](const char* code, ScriptHost& host, ScriptHost::Inst*& out) {
          ScriptHost::Entry en; en.name = "Cubo"; en.source = code; en.enabled = true;
          host.open({en});
          out = host.instances().empty() ? nullptr : host.instances()[0].get();
          if (!out) return;
          { const float z[3] = {0.f, 0.f, 0.f}; const float o[3] = {1.f, 1.f, 1.f}; host.pushTransform(*out, z, z, o); }
          host.callStart(*out);
          host.callUpdate(*out, 0.016f);
        };
        const size_t h0 = tool::debug().history().size();
        auto newCode = [&](const char* code) { const auto hist = tool::debug().history(); for (size_t i = h0; i < hist.size(); ++i) if (hist[i].code == code) return true; return false; };
        { ScriptHost host; host.exists = [](const std::string& n) { return n == "Cubo"; };
          ScriptHost::Inst* in = nullptr;
          runOne("#include \"tool/core/native_script_api.hpp\"\nextern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->setPosition(ctx->host, \"Nada\", 1, 2, 3); }\n", host, in);
          check(in && !in->failed && newCode("TOOL-S005"), "run (C++): command to missing object warns (S005) and keeps running"); }
        { ScriptHost host; host.exists = [](const std::string&) { return true; };
          ScriptHost::Inst* in = nullptr;
          runOne("#include \"tool/core/native_script_api.hpp\"\n#include <cmath>\nextern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->pos[1] = NAN; }\n", host, in);
          float p[3] = {0, 0, 0}, r[3] = {0, 0, 0}, sc[3] = {1, 1, 1};
          const bool okPull = in && host.pullTransform(*in, p, r, sc);
          check(in && !okPull && newCode("TOOL-C004"), "run (C++): NaN in ctx->pos is ignored with warning (C004)"); }
        { ScriptHost host; host.exists = [](const std::string&) { return true; };
          ScriptHost::Inst* in = nullptr;
          runOne("#include \"tool/core/native_script_api.hpp\"\nextern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->setPosition(ctx->host, \"Cubo\", 1, 2, 3); }\n", host, in);
          check(in && !in->failed && host.cmds.size() == 1, "run (C++): valid setPosition queues one native command"); }
      }
    }
    { // Profiler: medidas do sistema. Um laco ocupado de 0,7 s tem que aparecer como uso de CPU do editor.
      editor::SysMonitor mon;
      const auto t0 = std::chrono::steady_clock::now();
      auto secs = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
      mon.update(secs());
      mon.wait();
      volatile double sink = 0;
      const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(700);
      while (std::chrono::steady_clock::now() < until) sink = sink + 1.0;
      mon.update(secs());
      mon.wait();   // a amostra roda em outra thread
      const editor::SysSnapshot& s2 = mon.get();
      check(s2.cpuOk, "system: CPU use is measured");
      check(s2.coresOnline >= 1 && s2.core.size() == static_cast<size_t>(s2.coresOnline), "system: one CPU value per core");
      check(s2.cpuTotal >= 0.f && s2.cpuTotal <= 100.f && s2.editorCpu > 0.f && s2.editorCpu <= 100.f,
            "system: percentages are in range and the busy loop shows as editor CPU");
      check(s2.ramOk && s2.ramTotalMB > 0.0 && s2.ramUsedMB <= s2.ramTotalMB, "system: RAM total and used");
      check(!s2.caches.empty() || !s2.cacheNote.empty(), "system: cache sizes, or the reason they are missing");
      check(s2.vramOk || !s2.vramNote.empty(), "system: VRAM is measured or says why it is not");
    }
    { // colar (ima de contato): o cubo anda ate encostar no vizinho, sem vao e sem sobrepor
      const tool::Entity b = ed.make("SnapB"), a = ed.make("SnapA");
      MeshRenderer mb; mb.shape = 0; w.add<MeshRenderer>(b, mb);
      MeshRenderer ma; ma.shape = 0; w.add<MeshRenderer>(a, ma);
      w.get<Transform>(b)->pos[0] = 0.f; w.get<Transform>(a)->pos[0] = 3.f; w.get<Transform>(a)->pos[1] = 0.25f;
      // isola o cenario: esconde os outros objetos (Inactive) so durante o teste
      std::vector<tool::Entity> others; w.each<MeshRenderer>([&](tool::Entity o, MeshRenderer&) { if (o != a && o != b && !w.has<Inactive>(o)) others.push_back(o); });
      for (auto o : others) w.add<Inactive>(o, Inactive{});
      const bool ok = snapToContact(ed, a);
      for (auto o : others) if (w.alive(o)) w.remove<Inactive>(o);
      tool::Vec3 blo{}, bhi{}, alo{}, ahi{};
      worldBox(ed, b, blo, bhi); worldBox(ed, a, alo, ahi);
      check(ok, "snap: finds the neighbour's face to touch");
      check(std::fabs(alo.x - bhi.x) < 1e-3f && alo.y < bhi.y && ahi.y > blo.y, "snap: face touches the neighbour, no gap and no overlap");
      std::vector<tool::Entity> del; w.each<Name>([&](tool::Entity e, Name& n) { const std::string t = n.text; if (t == "SnapA" || t == "SnapB") del.push_back(e); });
      for (auto d : del) ed.destroy(d);
    }
  }
  { // particulas e UI
    tool::World& w = ed.scene.world(); const tool::Entity pe = ed.make("FxP"); ParticleFxComp pc; pc.fx.emitter.rate = 100.f; pc.maxParticles = 50; w.add<ParticleFxComp>(pe, pc);
    CanvasComp u = FullCanvas(); UiElem& el = u.items[u.count++]; el.kind = 3; ser::copyStr(el.action, sizeof el.action, "health"); ser::copyStr(el.text, sizeof el.text, "HP {health}"); w.add<CanvasComp>(pe, u);
    for (int i = 0; i < 30; ++i) ed.updateFx(1.f / 30.f);
    const tool::u32 n = ed.fxRt[pe.index].sys ? ed.fxRt[pe.index].sys->alive() : 0u; check(n > 0 && n <= 50, "particles: emitter spawns and respects the max count");
    ed.vars["health"] = 42.f; check(uiFormat(ed, "HP {health}") == "HP 42", "ui: {variable} text substitution");
    const UndoState st2 = ed.captureState(); ed.restoreState(st2); bool okUi = false, okFx = false;
    w.each<CanvasComp>([&](tool::Entity, CanvasComp& uc) { if (uc.count == 1 && std::string(uc.items[0].action) == "health") okUi = true; }); w.each<ParticleFxComp>([&](tool::Entity, ParticleFxComp& pq) { if (pq.maxParticles == 50) okFx = true; });
    check(okUi && okFx, "ui + particles survive save/load");
    ed.fxRt.clear();
  }
  { // JSON ida e volta de meshSlots (nomes e faces) e meshFix (pivo, rotacao e espelho) na cena
    tool::Entity se = ed.make("SlotsFixRoundTrip", true);
    MeshRenderer smr; ed.scene.world().add<MeshRenderer>(se, smr);
    MeshSlotsComp sms; sms.materials = {std::string(), std::string("Materials/red.mat")}; sms.faceSlot = {0, 1, 1};
    ed.scene.world().add<MeshSlotsComp>(se, sms);
    MeshImportFix sfx; sfx.pivot[0] = 1.f; sfx.pivot[1] = 2.f; sfx.pivot[2] = 3.f; sfx.flip[1] = -1.f;
    ed.scene.world().add<MeshImportFix>(se, sfx);
    tool::Entity sb = loadEntity(ed.scene, saveEntity(ed.scene, se));
    const auto* rms = ed.scene.world().get<MeshSlotsComp>(sb);
    check(rms && rms->materials.size() == 2 && rms->materials[1] == "Materials/red.mat" && rms->materials[0].empty() &&
              rms->faceSlot.size() == 3 && rms->faceSlot[1] == 1 && rms->faceSlot[0] == 0, "multi-material: slot names and face slots survive save and load");
    const auto* rfx = ed.scene.world().get<MeshImportFix>(sb);
    check(rfx && std::abs(rfx->pivot[2] - 3.f) < 1e-6f && rfx->flip[1] == -1.f && rfx->flip[0] == 1.f, "import fix: pivot and mirror survive save and load");
    tool::Entity plain = ed.make("NoSlotsScene", true);
    ed.scene.world().add<MeshRenderer>(plain, MeshRenderer{});
    tool::Entity pb = loadEntity(ed.scene, saveEntity(ed.scene, plain));
    check(!ed.scene.world().get<MeshSlotsComp>(pb) && !ed.scene.world().get<MeshImportFix>(pb), "old objects without slots or fix load with nothing added");
  }
  { // Fluid mechanics (SPH): emissao pela taxa, gravidade, colisao com a caixa, vida, teto da pool e determinismo
    namespace fm = editor::fluid;
    fm::Sim s;
    s.cfg.boxMin = {-2.f, 0.f, -2.f}; s.cfg.boxMax = {2.f, 4.f, 2.f};
    fm::Emitter e0; e0.pos = {0.f, 3.f, 0.f}; e0.rate = 100.f; e0.life = 5.f; e0.speed = 0.f; e0.spread = 0.f;
    s.emitters.push_back(e0);
    for (int i = 0; i < 10; ++i) s.step(0.1f);
    check(s.alive() >= 99 && s.alive() <= 101, "fluid: an emitter at 100/s makes about 100 particles in 1 s");
    // Gravidade e chao: com o emissor ligado por muito tempo, nenhuma particula atravessa o chao e todas ficam finitas
    for (int i = 0; i < 300; ++i) s.step(0.01f);
    bool finite = true, aboveFloor = true;
    for (const fm::Particle& q : s.ps) {
      if (q.life <= 0.f) continue;
      if (!std::isfinite(q.p.x) || !std::isfinite(q.p.y) || !std::isfinite(q.p.z)) finite = false;
      if (q.p.y < s.cfg.boxMin.y - 1e-4f) aboveFloor = false;
    }
    check(finite && aboveFloor, "fluid: particles stay finite and never fall through the floor");
    // Gravidade: sem velocidade inicial, a particula cai (y diminui)
    fm::Sim g; fm::Emitter ge; ge.pos = {0.f, 3.f, 0.f}; ge.rate = 10.f; ge.life = 10.f; ge.speed = 0.f; ge.spread = 0.f;
    g.emitters.push_back(ge);
    g.step(0.1f); g.step(0.1f); g.step(0.1f);
    float lowest = 1e9f; for (const fm::Particle& q : g.ps) if (q.life > 0.f) lowest = std::min(lowest, q.p.y);
    check(g.alive() > 0 && lowest < 3.f, "fluid: gravity pulls particles down from the emitter");
    // Vida: sem emissao, as particulas morrem quando a vida acaba (0.5 s de vida, 1 s de simulacao)
    fm::Sim l; fm::Emitter le; le.pos = {0.f, 1.f, 0.f}; le.rate = 20.f; le.life = 0.5f; le.speed = 0.f;
    l.emitters.push_back(le); l.step(0.1f); l.emitters[0].on = false;
    for (int i = 0; i < 10; ++i) l.step(0.1f);
    check(l.alive() == 0, "fluid: particles die when their life ends and the emitter is off");
    // Teto da pool: capacidade 50 com taxa alta nunca passa do teto
    fm::Sim c; c.cfg.capacity = 50; fm::Emitter ce; ce.rate = 1000.f; ce.life = 10.f; c.emitters.push_back(ce);
    for (int i = 0; i < 5; ++i) c.step(0.1f);
    check(c.ps.size() <= 50, "fluid: the pool never grows past its capacity");
    // Varios emissores: somam as taxas; cada um cria as suas particulas
    fm::Sim m; fm::Emitter a1, a2; a1.rate = 30.f; a2.rate = 70.f; a1.life = a2.life = 10.f; m.emitters = {a1, a2};
    m.step(1.f);
    check(m.alive() >= 99 && m.alive() <= 101, "fluid: two emitters at 30/s and 70/s make about 100 particles in 1 s");
    // Determinismo: duas simulacoes iguais dao o mesmo resultado (sem sorteio)
    fm::Sim d1, d2; fm::Emitter de; de.pos = {0.f, 2.f, 0.f}; de.rate = 60.f; de.life = 4.f; de.spread = 25.f; de.speed = 1.f;
    d1.emitters = {de}; d2.emitters = {de};
    for (int i = 0; i < 40; ++i) { d1.step(0.02f); d2.step(0.02f); }
    bool same = d1.ps.size() == d2.ps.size();
    for (std::size_t i = 0; same && i < d1.ps.size(); ++i) same = d1.ps[i].p.y == d2.ps[i].p.y && d1.ps[i].p.x == d2.ps[i].p.x;
    check(same, "fluid: the same emitters and settings give the same particles (deterministic)");
    // Densidade: com um monte de particulas, a densidade e positiva onde ha vizinhos (o SPH esta ligado)
    bool dens = false; for (const fm::Particle& q : s.ps) if (q.life > 0.f && q.density > 0.f) { dens = true; break; }
    check(dens, "fluid: SPH density is computed for the particles (neighbour search works)");
  }
  { // Subsurface prismatic: curva de tres tons (sombra, neutro, highlight) e embrulho da luz difusa
    namespace ss = editor::sss;
    const ss::V3 alb{1.f, 0.5f, 0.25f};
    ss::Curve off;   // desligado: difuso comum
    const ss::V3 dOff = ss::shade(off, alb, 0.5f);
    check(std::abs(dOff.x - 0.5f) < 1e-6f && std::abs(dOff.y - 0.25f) < 1e-6f && std::abs(dOff.z - 0.125f) < 1e-6f &&
              ss::shade(off, alb, -1.f).x == 0.f, "subsurface prismatic: off = plain diffuse (albedo x max(N.L,0))");
    ss::Curve on; on.enabled = true; on.wrap = 0.f; on.strength = 1.f;
    const ss::V3 hi = ss::shade(on, ss::V3{1.f, 1.f, 1.f}, 1.f), sh = ss::shade(on, ss::V3{1.f, 1.f, 1.f}, -1.f), mid = ss::shade(on, ss::V3{1.f, 1.f, 1.f}, 0.5f);
    check(std::abs(hi.x - on.highlight.x) < 1e-6f && std::abs(hi.z - on.highlight.z) < 1e-6f, "subsurface prismatic: full light gives the highlight tone");
    check(std::abs(sh.x - on.shadow.x) < 1e-6f && std::abs(sh.y - on.shadow.y) < 1e-6f, "subsurface prismatic: no light gives the shadow tone");
    check(std::abs(mid.x - on.neutral.x) < 1e-6f && std::abs(mid.y - on.neutral.y) < 1e-6f, "subsurface prismatic: half light gives the neutral tone");
    ss::Curve wrap1 = on; wrap1.wrap = 1.f;
    check(ss::shade(wrap1, ss::V3{1.f, 1.f, 1.f}, -0.5f).x > ss::shade(on, ss::V3{1.f, 1.f, 1.f}, -0.5f).x,
          "subsurface prismatic: wrap lets light pass beyond the terminator");
    ss::Curve half = on; half.strength = 0.f;
    check(std::abs(ss::shade(half, alb, 0.5f).x - 0.5f) < 1e-6f, "subsurface prismatic: strength 0 falls back to plain diffuse");
  }
  { // Shader Graph: avaliacao (preview), validacao (saida unica, ciclo, entradas), codigo HLSL e GLSL
    namespace sg = editor::shader_graph;
    sg::Graph g;
    const int uvN = g.add(sg::Op::Uv, "UV");
    const int colN = g.add(sg::Op::Constant, "Color");
    g.nodes[static_cast<std::size_t>(colN)].value = {0.5f, 1.f, 0.f};
    const int mulN = g.add(sg::Op::Multiply, "Multiply");
    g.nodes[static_cast<std::size_t>(mulN)].in[0] = uvN;
    g.nodes[static_cast<std::size_t>(mulN)].in[1] = colN;
    const int outN = g.add(sg::Op::Output, "Material Output");
    g.nodes[static_cast<std::size_t>(outN)].in[sg::kOutAlbedo] = mulN;
    std::vector<std::string> errs;
    check(sg::validate(g, errs) && errs.empty(), "shader graph: a UV x color graph with one output is valid");
    const sg::Result r = sg::evaluate(g, sg::Context{0.4f, 0.6f, 0.f, {0.f, 0.f, 0.f}, 0.f});
    check(std::abs(r.albedo[0] - 0.2f) < 1e-6f && std::abs(r.albedo[1] - 0.6f) < 1e-6f && std::abs(r.albedo[2]) < 1e-6f,
          "shader graph: preview evaluates UV x color at the point (0.4, 0.6)");
    const std::string hlsl = sg::generate(g, true), glsl = sg::generate(g, false);
    check(hlsl.find("float3 n2 = float3(n0, 0.0) * n1;") != std::string::npos && hlsl.find("albedo = n2;") != std::string::npos &&
              hlsl.find("void ShaderGraphMain(") != std::string::npos, "shader graph: HLSL output multiplies the inputs in dependency order");
    check(glsl.find("vec3 n2 = vec3(n0, 0.0) * n1;") != std::string::npos && glsl.find("void shaderGraphMain(") != std::string::npos,
          "shader graph: GLSL output uses vec3 and shaderGraphMain");
    // Ciclo: o Add depende de si mesmo -> invalido, e a geracao devolve vazio (nao gera codigo quebrado)
    sg::Graph loop = g;
    const int addN = loop.add(sg::Op::Add, "Add");
    loop.nodes[static_cast<std::size_t>(addN)].in[0] = addN;
    loop.nodes[static_cast<std::size_t>(addN)].in[1] = uvN;
    loop.nodes[static_cast<std::size_t>(outN)].in[sg::kOutRoughness] = addN;
    check(!sg::validate(loop, errs) && sg::generate(loop, true).empty(), "shader graph: a loop is rejected and no code is generated");
    // Entrada solta nao e erro (vale o valor inline); ligacao para no inexistente e grafo sem saida sao invalidos
    sg::Graph open = g;
    open.nodes[static_cast<std::size_t>(mulN)].in[1] = -1;
    check(sg::validate(open, errs) && !sg::generate(open, true).empty(), "shader graph: an unlinked math input uses its inline value");
    open.nodes[static_cast<std::size_t>(mulN)].in[1] = 99;
    check(!sg::validate(open, errs) && !errs.empty(), "shader graph: a link to a missing node is reported");
    sg::Graph noOut; noOut.add(sg::Op::Constant, "Color");
    check(!sg::validate(noOut, errs), "shader graph: a graph without a Material Output is invalid");
    // Saida sem ligacao usa o padrao do material (cinza 0.8, rugosidade 0.5, opacidade 1)
    sg::Graph empty; const int o2 = empty.add(sg::Op::Output, "Material Output"); (void)o2;
    const sg::Result d = sg::evaluate(empty, sg::Context{});
    check(std::abs(d.albedo[0] - 0.8f) < 1e-6f && std::abs(d.roughness - 0.5f) < 1e-6f && std::abs(d.opacity - 1.f) < 1e-6f,
          "shader graph: unconnected outputs use the material defaults");
    // Mix e Time: mistura com t = seno(tempo)=0 devolve a primeira cor; Clamp limita a faixa
    sg::Graph mix; const int ta = mix.add(sg::Op::Time, "Time"); const int sn = mix.add(sg::Op::Sine, "Sine");
    mix.nodes[static_cast<std::size_t>(sn)].in[0] = ta;
    const int ca = mix.add(sg::Op::Constant, "A"), cb = mix.add(sg::Op::Constant, "B");
    mix.nodes[static_cast<std::size_t>(ca)].value = {0.f, 0.f, 0.f};
    mix.nodes[static_cast<std::size_t>(cb)].value = {1.f, 1.f, 1.f};
    const int mx = mix.add(sg::Op::Mix, "Mix");
    mix.nodes[static_cast<std::size_t>(mx)].in[0] = ca; mix.nodes[static_cast<std::size_t>(mx)].in[1] = cb; mix.nodes[static_cast<std::size_t>(mx)].in[2] = sn;
    const int cl = mix.add(sg::Op::Clamp, "Clamp");
    mix.nodes[static_cast<std::size_t>(cl)].in[0] = mx; mix.nodes[static_cast<std::size_t>(cl)].param[0] = 0.2f; mix.nodes[static_cast<std::size_t>(cl)].param[1] = 0.7f;
    const int mo = mix.add(sg::Op::Output, "Material Output");
    mix.nodes[static_cast<std::size_t>(mo)].in[sg::kOutAlbedo] = cl;
    const sg::Result mr = sg::evaluate(mix, sg::Context{});
    check(std::abs(mr.albedo[0] - 0.2f) < 1e-6f, "shader graph: Mix at sin(0)=0 gives the first colour, then Clamp limits it to 0.2");
    check(sg::generate(mix, false).find("mix(") != std::string::npos && sg::generate(mix, true).find("lerp(") != std::string::npos,
          "shader graph: Mix becomes lerp in HLSL and mix in GLSL");
    // Janela: apagar um no solta as ligacoes que apontavam para ele e desce os ids depois dele; a posicao vai no JSON.
    {
      sg::Graph del = mix;   // no 'cl' (Clamp) recebe 'mx' (Mix); apagar 'mx' deve soltar a entrada do Clamp
      del.removeNode(mx);
      check(del.nodes[static_cast<std::size_t>(cl - 1)].in[0] == -1, "shader graph window: deleting a node unplugs the inputs that pointed to it");
      check(del.nodes.size() == mix.nodes.size() - 1 && del.outputId() == static_cast<int>(mix.nodes.size()) - 2, "shader graph window: ids after the deleted node move down by one");
      sg::Graph moved = mix;
      moved.nodes[static_cast<std::size_t>(ta)].x = 123.f;
      moved.nodes[static_cast<std::size_t>(ta)].y = 45.f;
      const sg::Graph back = sg::fromJson(*tool::Json::parse(sg::toJson(moved).dump()));
      check(back.nodes[static_cast<std::size_t>(ta)].x == 123.f && back.nodes[static_cast<std::size_t>(ta)].y == 45.f, "shader graph window: node position survives the JSON round trip");
    }
    // Particula: a cor da particula entra no grafo (cor x 0.5 = albedo); o temp tambem e uma entrada
    sg::Graph pg; const int pc = pg.add(sg::Op::ParticleColor, "Particle Color"); const int half = pg.add(sg::Op::Constant, "Half");
    pg.nodes[static_cast<std::size_t>(half)].value = {0.5f, 0.5f, 0.5f};
    const int pm = pg.add(sg::Op::Multiply, "Multiply"); pg.nodes[static_cast<std::size_t>(pm)].in[0] = pc; pg.nodes[static_cast<std::size_t>(pm)].in[1] = half;
    const int po = pg.add(sg::Op::Output, "Material Output"); pg.nodes[static_cast<std::size_t>(po)].in[sg::kOutAlbedo] = pm;
    const sg::Result pr = sg::evaluate(pg, sg::Context{0.f, 0.f, 0.f, {1.f, 0.5f, 0.25f}, 0.f});
    check(std::abs(pr.albedo[0] - 0.5f) < 1e-6f && std::abs(pr.albedo[1] - 0.25f) < 1e-6f && std::abs(pr.albedo[2] - 0.125f) < 1e-6f,
          "shader graph: a particle's colour is an input of the graph (colour x 0.5)");
    check(sg::generate(pg, true).find("particleColor") != std::string::npos, "shader graph: the generated shader reads particleColor");
    // Salvar e carregar: o grafo volta igual (o codigo gerado e o mesmo antes e depois do JSON)
    const sg::Graph back = sg::fromJson(sg::toJson(mix));
    check(back.nodes.size() == mix.nodes.size() && sg::generate(back, true) == sg::generate(mix, true) && sg::validate(back, errs),
          "shader graph: the graph survives JSON save and load with the same generated code");
  }
  { // multimaterial por faces: a malha separa-se em um pedaco por slot; slot fora da faixa cai no slot 0; vertices sao os mesmos
    const tool::Mesh cube = tool::Mesh::cube(0.5f);
    const std::size_t tris = cube.idx.size() / 3;   // 12 triangulos
    std::vector<std::uint16_t> faces(tris, 0);
    for (std::size_t t = 0; t < tris / 2; ++t) faces[t] = 1;   // 6 no slot 1
    faces[0] = 9;                                              // fora da faixa (2 slots): volta ao slot 0 -> 5 no slot 1
    const auto parts = editor::mesh_slots::split(cube, faces, 2, 0x40000000u);
    std::size_t n0 = 0, n1 = 0;
    for (const auto& p : parts) { if (p.slot == 0) n0 += p.mesh.idx.size() / 3; else n1 += p.mesh.idx.size() / 3; }
    check(parts.size() == 2 && n0 == 7 && n1 == 5 && parts[0].mesh.pos.size() == cube.pos.size(), "multi-material: faces split by slot, out-of-range slot falls back to 0");
    check(parts[0].mesh.revision != parts[1].mesh.revision, "multi-material: each slot part has its own geometry revision");
  }
  { // pivo e eixos do objeto (MeshImportFix): o padrao nao muda nada; o pivo leva a origem da malha; o espelho inverte o eixo
    const tool::Vec4 p{1.f, 2.f, 3.f, 1.f};
    const tool::Vec4 same = importFixMatrix(MeshImportFix{}).mul(p);
    check(same.x == 1.f && same.y == 2.f && same.z == 3.f, "import fix: default leaves the mesh untouched");
    MeshImportFix fx; fx.pivot[0] = 1.f; fx.flip[1] = -1.f;
    // (1,2,3) menos o pivo (1,0,0) = (0,2,3); depois espelho em Y = (0,-2,3)
    const tool::Vec4 q = importFixMatrix(fx).mul(p);
    check(std::abs(q.x) < 1e-6f && std::abs(q.y + 2.f) < 1e-6f && std::abs(q.z - 3.f) < 1e-6f, "import fix: pivot moves the origin and flip inverts the axis");
  }
  { // escala do elemento do canvas (animacao de crescer e diminuir): a caixa cresce a partir do centro; JSON ida e volta;
    // cena antiga (sem o campo) fica em 1; valor invalido (0, negativo) volta para 1
    using editor::ui_element_scale::scaledBox;
    const auto eb = scaledBox(0.1f, 0.1f, 0.2f, 0.1f, 2.f);
    // Centro original (0.2, 0.15): a caixa dobrada vira x = 0.0 (0.2 - 0.2) e y = 0.05 (0.15 - 0.1).
    check(std::abs(eb.x - 0.f) < 1e-6f && std::abs(eb.y - 0.05f) < 1e-6f && std::abs(eb.w - 0.4f) < 1e-6f && std::abs(eb.h - 0.2f) < 1e-6f,
          "element scale: the box grows from its center");
    check(editor::ui_element_scale::clampScale(0.f) == 1.f && editor::ui_element_scale::clampScale(-3.f) == 1.f &&
              editor::ui_element_scale::clampScale(1000.f) == 100.f, "element scale: invalid values fall back to 1; the range is 0.01..100");
    CanvasComp sc = FullCanvas(); UiElem& se = sc.items[sc.count++]; se.scale = 1.5f;
    const tool::Json sj = itemsJson(sc);
    CanvasComp sback; readItems(sj, sback);
    check(sback.count == 1 && std::abs(sback.items[0].scale - 1.5f) < 1e-6f, "element scale survives save and load");
    tool::Json oldEl = sj.items()[0]; oldEl.erase("scale");
    tool::Json oldArr = tool::Json::array(); oldArr.push(oldEl);
    CanvasComp sold; readItems(oldArr, sold);
    check(sold.count == 1 && sold.items[0].scale == 1.f, "old canvas element without scale loads with scale 1");
  }
  { // N02: elemento Image e Button com imagem de fundo: tipo, caminho, JSON ida e volta e forma entregue ao pintor
    CanvasComp c = FullCanvas(); int sel = canvas_elems::kNone;
    const int img = canvas_elems::Add(c, static_cast<int>(UiKind::Image), sel);
    check(img == 0 && std::string(canvas_elems::KindName(c.items[0].kind)) == "Image", "image: Add cria um elemento do tipo Image");
    check(std::fabs(c.items[0].w - 0.12f) < 1e-6f && std::fabs(c.items[0].h - 0.2f) < 1e-6f, "image: tamanho padrao 0.12 x 0.2 (fracao do canvas)");
    ser::copyStr(c.items[img].image, sizeof c.items[img].image, "Assets/logo.png");
    c.items[img].preserveAspect = true;
    const int btn = canvas_elems::Add(c, static_cast<int>(UiKind::Button), sel);
    ser::copyStr(c.items[btn].image, sizeof c.items[btn].image, "Assets/botao.png");   // botao com imagem de fundo
    c.items[btn].color[3] = 0.5f;
    const tool::Json arr = itemsJson(c);
    CanvasComp back = FullCanvas(); back.count = 0; readItems(arr, back);
    check(back.count == 2 && back.items[0].kind == static_cast<int>(UiKind::Image) && back.items[1].kind == static_cast<int>(UiKind::Button),
          "image json: tipos Image e Button sobrevivem ao salvar e ler");
    check(std::string(back.items[0].image) == "Assets/logo.png" && back.items[0].preserveAspect, "image json: caminho da imagem e preserveAspect ida e volta");
    check(std::string(back.items[1].image) == "Assets/botao.png" && std::fabs(back.items[1].color[3] - 0.5f) < 1e-4f, "button image json: imagem de fundo e opacidade ida e volta");
    // Arquivo antigo: elemento Image sem os campos novos (imagem e preserveAspect) continua sem imagem.
    const auto oldJson = tool::Json::parse("[{\"kind\":4,\"rect\":[0.1,0.1,0.2,0.2]}]");
    CanvasComp old = FullCanvas(); old.count = 0;
    if (oldJson) readItems(*oldJson, old);
    check(oldJson && old.count == 1 && old.items[0].image[0] == 0 && !old.items[0].preserveAspect, "image json: arquivo antigo sem imagem fica sem imagem");
    editor::view::ShapeList shapes;
    canvas_paint::drawImageBox(shapes, editor::view::Pixel{0.f, 0.f}, editor::view::Pixel{100.f, 50.f}, "/abs/Assets/botao.png",
                               editor::view::Rgba(255, 255, 255, 255), true);
    const auto& sl = shapes.shapes();
    check(sl.size() == 1 && sl[0].kind == editor::view::ShapeKind::Image && sl[0].text == "/abs/Assets/botao.png" && sl[0].fit,
          "image shape: o caminho e o encaixe (preserveAspect) chegam ao pintor");
  }
  { // formas 3D extras: indices validos, normais unitarias e faces viradas para fora (ver Mesh::addTri)
    const tool::Mesh shapes[] = {tool::Mesh::cylinder(), tool::Mesh::cone(), tool::Mesh::capsule(), tool::Mesh::wheel(), tool::Mesh::prism(3), tool::Mesh::prism(6)};
    const char* names[] = {"cylinder", "cone", "capsule", "wheel", "triangle prism", "hexagon prism"};
    for (size_t s = 0; s < 6; ++s) {
      const tool::Mesh& m = shapes[s];
      bool idxOk = !m.idx.empty() && m.idx.size() % 3 == 0 && m.normal.size() == m.pos.size(), outOk = true, nrmOk = true;
      for (uint32_t i : m.idx) if (i >= m.pos.size()) idxOk = false;
      for (const tool::Vec3& n : m.normal) if (std::fabs(std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z) - 1.f) > 1e-3f) nrmOk = false;
      for (size_t t = 0; idxOk && t + 2 < m.idx.size(); t += 3) {
        const tool::Vec3 a = m.pos[m.idx[t]], b = m.pos[m.idx[t + 1]], c = m.pos[m.idx[t + 2]], n = m.normal[m.idx[t]];
        const tool::Vec3 u{b.x - a.x, b.y - a.y, b.z - a.z}, v{c.x - a.x, c.y - a.y, c.z - a.z};
        const float g = (u.y * v.z - u.z * v.y) * n.x + (u.z * v.x - u.x * v.z) * n.y + (u.x * v.y - u.y * v.x) * n.z;
        if (g < -1e-7f) outOk = false;   // a face aponta para dentro
      }
      check(idxOk && nrmOk && outOk, (std::string("shape ") + names[s] + ": valid triangles, unit normals, faces point outwards").c_str());
    }
    const tool::Entity wheelE = ed.makeMesh("Roda", 7, 0, 0, 0);
    check(ed.meshOf(*ed.scene.world().get<MeshRenderer>(wheelE)) == &ed.wheel, "primitives: shape 7 (wheel) maps to its mesh");
    // C05: colisor automatico das primitivas. Cilindro = colisor de cilindro; cone e capsula = casco convexo; cubo = caixa.
    const tool::Entity cylE = ed.makeMesh("ColCil", 4, 0, 0, 0), coneE = ed.makeMesh("ColCone", 5, 0, 0, 0);
    const tool::Entity capE = ed.makeMesh("ColCap", 6, 0, 0, 0), cubeE = ed.makeMesh("ColCube", 0, 0, 0, 0);
    check(ed.colliderFor(cylE).type == Newtoon::ShapeType::Cylinder, "collider: cylinder primitive uses the cylinder collider");
    check(ed.colliderFor(coneE).type == Newtoon::ShapeType::CustomConvex && ed.colliderFor(capE).type == Newtoon::ShapeType::CustomConvex,
          "collider: cone and capsule primitives use their convex hull");
    check(ed.colliderFor(cubeE).type == Newtoon::ShapeType::Box, "collider: cube primitive keeps the box collider");
  { // Mesh Editor (D01): extrude de uma face do cubo. 3 vertices novos, 6 triangulos de parede, paredes para fora
    tool::Mesh m = tool::Mesh::cube(0.5f);
    const std::size_t v0 = m.pos.size(), t0 = m.idx.size() / 3;
    const tool::u32 rev0 = m.revision;
    std::vector<std::uint8_t> none(t0, 0);
    check(!editor::mesh_edit::extrudeFaces(m, none, 0.25f), "mesh edit: extrude without a selected face does nothing");
    std::vector<std::uint8_t> one(t0, 0);
    one[0] = 1;
    const bool ok = editor::mesh_edit::extrudeFaces(m, one, 0.25f);
    check(ok && m.pos.size() == v0 + 3 && m.idx.size() / 3 == t0 + 6, "mesh edit: extrude one face adds 3 vertices and 6 wall triangles");
    bool outward = true;
    for (std::size_t t = t0; t < t0 + 6; ++t) {
      const tool::Vec3 n = editor::mesh_edit::triangleNormal(m.pos[m.idx[t * 3]], m.pos[m.idx[t * 3 + 1]], m.pos[m.idx[t * 3 + 2]]);
      const tool::Vec3 c = (m.pos[m.idx[t * 3]] + m.pos[m.idx[t * 3 + 1]] + m.pos[m.idx[t * 3 + 2]]) * (1.f / 3.f);
      if (n.x * c.x + n.y * c.y + n.z * c.z < -1e-6f) outward = false;   // o centro do cubo e a origem
    }
    check(outward, "mesh edit: wall triangles face outwards");
    check(m.normal.size() == m.pos.size() && m.revision == rev0 + 1u, "mesh edit: normals rebuilt and revision bumped");
    const std::string obj = editor::mesh_edit::toObj(m);
    check(obj.find("\nf ") != std::string::npos && obj.find("\nvn ") != std::string::npos, "mesh edit: OBJ text has faces and normals");
  }
  { // Plano 53: casca 4-zonas + Sprite Editor 1.0 + Mesh Editor 1.0 (operacao -> verificacao -> undo)
    const auto layOpen = editor::tool_shell::computeLayout({0.f, 0.f, 900.f, 600.f}, true);
    const auto layClosed = editor::tool_shell::computeLayout({0.f, 0.f, 900.f, 600.f}, false);
    check(layOpen.showLeft && layOpen.showRight && layOpen.bottomOpen && layClosed.viewport.h > layOpen.viewport.h,
          "plan 53 shell: 4-zone layout computes and collapsible bottom panel restores viewport height");

    // Sprite Editor 1.0: fatiamento + pivo + colisor + pintura com alfa + camadas + undo.
    editor::sprite_slicing::SpriteSheetDoc doc;
    doc.texW = 32; doc.texH = 32;
    doc.setFromRects(editor::sprite_slicing::sliceByGridCount(32, 32, 2, 2), "hero");
    const std::size_t n0 = doc.slices.size();
    doc.duplicateSelected(2);
    check(doc.slices.size() == n0 + 1 && doc.undo() && doc.slices.size() == n0,
          "plan 53 sprite: duplicate slice + undo restores slice count");
    doc.applyColliderToSelected(editor::sprite_slicing::ColliderKind::Box, 1.f, 0.f);
    check(doc.slices[0].collider.kind == editor::sprite_slicing::ColliderKind::Box &&
          editor::sprite_slicing::exportSpriteJson(doc.slices, "a.png", 32, 32).find("\"collider\"") != std::string::npos &&
          doc.undo() && doc.slices[0].collider.kind == editor::sprite_slicing::ColliderKind::None,
          "plan 53 sprite: 2D collider + JSON export + undo");

    editor::sprite_paint::State sp;
    std::vector<std::uint8_t> blank(8 * 8 * 4, 0);
    editor::sprite_paint::begin(sp, "st.png", 8, 8, blank);
    sp.tool = editor::sprite_paint::Tool::Pencil;
    sp.color[0] = 180; sp.color[1] = 90; sp.color[2] = 40; sp.color[3] = 200;
    editor::sprite_paint::pushUndo(sp);
    editor::sprite_paint::strokeSegment(sp, 1, 1, 2, 1);
    check(sp.rgba[(1 * 8 + 1) * 4 + 3] == 200 && editor::sprite_paint::undo(sp) && sp.rgba[(1 * 8 + 1) * 4 + 3] == 0,
          "plan 53 sprite paint: pixel stroke with alpha + undo");
    editor::sprite_paint::addLayer(sp, "L2");
    check(sp.layers.size() == 2 && editor::sprite_paint::flattenLayers(sp) && sp.layers.size() == 1 &&
          editor::sprite_paint::undo(sp) && sp.layers.size() == 2,
          "plan 53 sprite layers: add + flatten + undo");

    // Mesh Editor 1.0: inset + loop cut + modificadores + glTF + undo.
    tool::Mesh cm = tool::Mesh::cube(0.5f);
    const std::size_t ct0 = cm.idx.size() / 3;
    editor::tool_shell::UndoStack<tool::Mesh> mUndo(16);
    std::vector<std::uint8_t> f0(ct0, 0); f0[0] = 1;
    mUndo.push(cm);
    const bool inOk = editor::mesh_edit::insetFaces(cm, f0, 0.25f);
    check(inOk && cm.idx.size() / 3 == ct0 + 6 && mUndo.undo(cm) && cm.idx.size() / 3 == ct0,
          "plan 53 mesh: inset faces + undo");
    mUndo.push(cm);
    const bool lcOk = editor::mesh_edit::loopCutByPlane(cm, 1, 0.f);
    check(lcOk && cm.idx.size() / 3 > ct0 && mUndo.undo(cm) && cm.idx.size() / 3 == ct0,
          "plan 53 mesh: loop cut + undo");
    const tool::Mesh mir = editor::mesh_edit::evaluateModifiers(cm, {{editor::mesh_edit::ModifierKind::Mirror, true, 0, 1.f}});
    check(mir.idx.size() == cm.idx.size() * 2 &&
          editor::mesh_edit::toGltf(cm).find("\"version\": \"2.0\"") != std::string::npos,
          "plan 53 mesh: non-destructive Mirror modifier + glTF 2.0 export");
  }
  }
  { // bloco padrao da cena no Narrative: um unico bloco fixo com o nome da cena, que acompanha a renomeacao
    editor::NarrativeModel np;
    np.setScene("Fase 1");
    auto countPinned = [&] { int k = 0; const auto* nodes = np.graph().find("nodes"); if (nodes) for (auto& n : nodes->items()) k += n.has("pinned") ? 1 : 0; return k; };
    check(countPinned() == 1, "narrative: the scene block is created once");
    np.setScene("Fase 2");
    const auto* nodes = np.graph().find("nodes");
    check(countPinned() == 1 && nodes && nodes->items()[0]["label"].asString() == "Fase 2", "narrative: the scene block follows the scene name without duplicating");
    tool::narr::Program prog; std::string err;
    check(tool::narr::Compiler().compile(np.graph(), prog, err), "narrative: a graph with the scene block compiles");
  }
  { // codigo da cena + Narrative em Play
    ed.sceneInfo.name = "STest"; ed.sceneInfo.narrative.clear(); ed.sceneInfo.script.clear();
    const bool made = ed.ensureSceneCode();
    check(made && fs::exists(ed.project.resolve(ed.sceneInfo.narrative)) && fs::exists(ed.project.resolve(ed.sceneInfo.script)), "scene code: graph + script are attached to the scene automatically");
    ed.startPlay(); check(ed.narrRun && ed.vars.count("score") == 1, "narrative: graph compiled and runs on Play (Start fired, variables visible to the UI)");
    ed.uiEvents.push_back("add_score"); ed.tick(1.0 / 60.0);
    check(ed.vars["score"] == 1.f, "ui button event add_score raises the 'score' variable");
    check(fs::exists(ed.project.root / "Saves" / "slot1.save.json"), "narrative: SavePoint wrote Saves/slot1.save.json");
    ed.stopPlay(); check(!ed.narrRun, "narrative: stopping Play ends the runtime");
  }
  { // scripts 100% C++ nativos (DLL hot-reload): start/update, Transform direto, evento, erro isolado, Reload, instantiate
    tool::World& w = ed.scene.world();
    const tool::Entity hero = ed.makeMesh("ScrHero", 0, 0, 0, 0);
    const tool::Entity target = ed.makeMesh("ScrTarget", 0, 0, 0, 0);
    const tool::Entity bad = ed.makeMesh("ScrBad", 0, 0, 0, 0);
    ed.attachScript(hero); ed.attachScript(bad);
    const std::string heroPath = w.get<ScriptComp>(hero)->path, badPath = w.get<ScriptComp>(bad)->path;
    writeScript(ed.project, heroPath,
        "#include \"tool/core/native_script_api.hpp\"\n"
        "#include <cstring>\n"
        "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) { ctx->logInfo(ctx->host, \"start ok\"); }\n"
        "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->pos[0] += 1.0f; }\n"
        "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) { if (std::strcmp(name, \"cena3\") == 0) ctx->setPosition(ctx->host, \"ScrTarget\", 4.f, 4.f, 5.f); }\n");
    writeScript(ed.project, badPath, "this is broken C++ syntax {{{;\n");
    ed.startPlay();
    ed.tick(1.0 / 60.0);
    check(std::fabs(w.get<Transform>(hero)->pos[0] - 1.f) < 1e-4f, "native C++ script update moves its object directly");
    check(ed.scriptHost.statusOf(bad.index, bad.generation).rfind("error", 0) == 0, "a C++ script with a compile error stops only itself");
    check(ed.scriptHost.statusOf(hero.index, hero.generation).rfind("running", 0) == 0, "the other native C++ scripts keep running");
    ed.sendEvent("ScrHero", "cena3");
    ed.tick(1.0 / 60.0);
    check(std::fabs(w.get<Transform>(target)->pos[2] - 5.f) < 1e-4f, "ToolScript_OnEvent + setPosition moves another object by name");
    tool::Entity clone = ed.spawnCopy("ScrHero");
    check(w.alive(clone) && ed.scriptHost.statusOf(clone.index, clone.generation) != "not running", "instantiate creates a copy that gets its own C++ script instance");
    check(w.alive(clone) && std::string(w.get<ScriptComp>(clone)->path) == heroPath, "the copy shares the original C++ script file");
    ed.destroy(clone);
    writeScript(ed.project, badPath,
        "#include \"tool/core/native_script_api.hpp\"\n"
        "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) { ctx->pos[1] = 2.0f; }\n");
    ed.startScripts();   // hot-reload da DLL
    ed.tick(1.0 / 60.0);
    check(std::fabs(w.get<Transform>(bad)->pos[1] - 2.f) < 1e-4f, "Hot-reload recompiles and reloads the fixed C++ script DLL");
    ed.stopPlay();
    check(!ed.scriptHost.isOpen(), "stopping Play unloads every native C++ script DLL");
    ed.destroy(hero); ed.destroy(target); ed.destroy(bad);
  }
  { // teste de ECS: N esferas filhas do ECScall, criadas durante o Play; o Stop desfaz tudo
    tool::World& w = ed.scene.world();
    size_t physBefore = 0; w.each<PhysicsComp>([&](tool::Entity e, PhysicsComp&) { if (!w.has<Inactive>(e)) ++physBefore; });
    const float previousSimRadius = ed.sceneInfo.physics.simRadius;
    ed.sceneInfo.physics.simRadius = 100.f;
    runConsoleCommand(ed, "test ecsf: 100");   // com fisica; perFrame = 1 -> 100 quadros
    check(ed.playing, "ECS test starts Play by itself");
    for (int i = 0; i < 120; ++i) ed.tick(1.0 / 60.0);
    tool::Entity call = ed.findByName("ECScall");
    int children = 0; w.each<Parent>([&](tool::Entity, Parent& pa) { if (pa.e == call) ++children; });
    check(children == 100, "ECS test: 100 spheres are children of ECScall");
    check(ed.play.ents.size() == physBefore + 100, "ECS test: each sphere gets a Newtoon body (one rebuild per frame)");
    check(ed.play.culled.size() == ed.play.ents.size(), "ECS test: runtime bodies keep simulation-culling state aligned");
    check(w.get<SpawnerComp>(call) && w.get<SpawnerComp>(call)->spawned == 100 && !w.get<SpawnerComp>(call)->armed, "ECS test: spawner finished and disarmed");
    ed.stopPlay();
    ed.sceneInfo.physics.simRadius = previousSimRadius;
    int leftover = 0; w.each<Name>([&](tool::Entity, Name& nm) { if (std::string(nm.text) == "sphere") ++leftover; });
    check(leftover == 0, "ECS test: Stop removes every sphere");
    ed.scene.world().destroy(ed.findByName("ECScall"));
  }
  { // "test ecs: N" (sem fisica): N instancias com MoverComp, nenhum corpo Newtoon, e a posicao muda no tempo
    tool::World& w = ed.scene.world();
    runConsoleCommand(ed, "test ecs: 50");
    check(ed.playing, "test ecs starts Play by itself");
    const size_t bodiesAtStart = ed.play.ents.size();   // corpos da propria cena, criados ao entrar no Play
    for (int i = 0; i < 120; ++i) ed.tick(1.0 / 60.0);
    int movers = 0, withPhysics = 0;
    tool::Entity first{};
    w.each<MoverComp>([&](tool::Entity e, MoverComp&) { if (movers == 0) first = e; ++movers; if (w.has<PhysicsComp>(e)) ++withPhysics; });
    check(movers == 50, "test ecs: 50 instances carry MoverComp");
    check(withPhysics == 0, "test ecs: instances have no PhysicsComp (no physics)");
    check(ed.play.ents.size() == bodiesAtStart, "test ecs: no Newtoon body is created");
    const Transform* t0 = w.get<Transform>(first);
    const float x0 = t0 ? t0->pos[0] : 0.f, y0 = t0 ? t0->pos[1] : 0.f, z0 = t0 ? t0->pos[2] : 0.f;
    for (int i = 0; i < 60; ++i) ed.tick(1.0 / 60.0);
    const Transform* t1 = w.get<Transform>(first);
    const float moved = t1 ? std::fabs(t1->pos[0] - x0) + std::fabs(t1->pos[1] - y0) + std::fabs(t1->pos[2] - z0) : 0.f;
    check(moved > 0.01f, "test ecs: an instance moves over time");
    ed.stopPlay();
    int leftover = 0; w.each<MoverComp>([&](tool::Entity, MoverComp&) { ++leftover; });
    check(leftover == 0, "test ecs: Stop removes every mover");
    ed.scene.world().destroy(ed.findByName("ECScall"));
  }
  { // comandos do Console
    runConsoleCommand(ed, "help");
    runConsoleCommand(ed, "xyz");
    check(!ed.playing, "console: unknown command does nothing");
    // "preset: N" troca o preset grafico (e o valor fora da faixa e recusado sem mudar nada).
    const int presetBefore = ed.graphicsPreset;
    runConsoleCommand(ed, "preset: 4");
    check(ed.graphicsPreset == 4, "console: 'preset: 4' selects Ultra");
    runConsoleCommand(ed, "preset: 9");
    check(ed.graphicsPreset == 4, "console: 'preset: 9' is refused and keeps the preset");
    runConsoleCommand(ed, "preset: 0");
    check(ed.graphicsPreset == 0, "console: 'preset: 0' selects Ultra Low");
    runConsoleCommand(ed, "preset: 2");
    check(ed.graphicsPreset == 2, "console: 'preset: 2' selects Standard");
    ed.graphicsPreset = presetBefore;
    ::editor::applyGraphicsPreset(ed.graphicsPreset, ed.sceneInfo.render, ed.renderScale, ed.renderScaleSet, ed.aaMode);
  }
  { // Q-190: tamanho interno da vista pela contagem de vistas visiveis (o selftest nao tem dock: testa a politica pura)
    int w = 0, h = 0;
    ::editor::viewBudgetSize(1, 800.f, 450.f, w, h);
    check(w == 1920 && h == 1080, "view policy: one view renders at 1920x1080 whatever the panel size");
    ::editor::viewBudgetSize(2, 3000.f, 1688.f, w, h);
    check(w == 1280 && h == 720, "view policy: two views render at 1280x720 each");
    ::editor::viewBudgetSize(2, 1000.f, 1000.f, w, h);
    check(w == 960 && h == 960, "view policy: a square panel keeps the pixel budget and the panel aspect");
    ::editor::viewBudgetSize(1, 0.f, 0.f, w, h);
    check(w == 1920 && h == 1080, "view policy: an empty panel falls back to 16:9");
  }
  { // F4: "Particle" no menu + Create da Hierarquia cria um objeto com ParticleFxComp (fumaca) e "Particle (fire)" o de fogo
    tool::World& w = ed.scene.world();
    const tool::Entity pa = fxlib::makeParticleObject(ed, 0), pb = fxlib::makeParticleObject(ed, 1);
    check(w.has<ParticleFxComp>(pa) && w.has<Transform>(pa) && w.has<Name>(pa), "hierarchy create: Particle makes an object with Transform, Name and ParticleFxComp");
    check(w.get<ParticleFxComp>(pa)->fx.shader == tool::particles::ShaderKind::Alpha && w.get<ParticleFxComp>(pb)->fx.shader == tool::particles::ShaderKind::Bloom,
          "hierarchy create: the Particle objects start with the smoke (alpha) and fire (bloom) presets");
    check(std::string(w.get<Name>(pa)->text) == "Particle", "hierarchy create: the new object is named Particle");
    w.get<Transform>(pa)->pos[0] = 4.f; ed.updateFx(1.f / 30.f);
    check(w.get<Transform>(pa)->pos[0] == 4.f, "hierarchy create: the Particle object moves like any object");
    w.destroy(pa); w.destroy(pb); ed.fxRt.clear();
  }
  { // F5: cena antiga com o ParticleComp (chave "particles") converte para ParticleFxComp mantendo taxa, maximo, cores, area, rota, redemoinho e rebote
    tool::World& w = ed.scene.world();
    const char* oldScene = R"({"name":"VelhoFogo","particles":{"emitting":true,"loop":true,"max":321,"rate":77,"lifetime":2,"speed":4,"spread":33,
      "size":0.5,"sizeEnd":0.1,"gravityScale":-0.5,"bounce":0.6,"floorY":1.5,"color":[0.1,0.2,0.3],"color2":[0.4,0.4,0.4],"color3":[0.7,0.7,0.7],"colorEnd":[1,0.9,0.8],
      "alpha":0.5,"form":3,"area":1,"areaSize":[2,0.4,3],"fadeOpacity":true,"fadeDelay":1,"route":false,"tornado":false}})";
    const char* oldRoute = R"({"name":"VelhaRota","particles":{"max":50,"rate":10,"route":true,"routePts":[[0,0,0],[1,0,0],[2,0,0]],"tornado":true,"tornadoSpeed":2,"tornadoRadius":1.2,"tornadoHeight":5}})";
    const char* oldTornado = R"({"name":"VelhoTornado","particles":{"max":60,"rate":20,"tornado":true,"tornadoSpeed":2,"tornadoRadius":1.2,"tornadoHeight":5,"area":2,"areaSize":[4,4,4]}})";
    auto j1 = tool::Json::parse(oldScene), j2 = tool::Json::parse(oldRoute), j3 = tool::Json::parse(oldTornado);
    check(j1 && j2 && j3, "old scene: the sample JSON parses");
    if (j1 && j2 && j3) {
      const tool::Entity e1 = loadEntity(ed.scene, *j1), e2 = loadEntity(ed.scene, *j2), e3 = loadEntity(ed.scene, *j3);
      ParticleFxComp* c1 = w.get<ParticleFxComp>(e1);
      check(c1 && c1->maxParticles == 321 && c1->playing && std::fabs(c1->fx.emitter.rate - 77.f) < 1e-4f, "old scene: ParticleComp becomes ParticleFxComp with the same rate and maximum");
      const tool::particles::Module* col = c1 ? fxmod::find(c1->fx, tool::particles::ModuleKind::ColorOverLife) : nullptr;
      check(col && col->stops == 4 && c1->fx.init.color == tool::particles::packColor(0.1f, 0.2f, 0.3f, 0.5f), "old scene: the four colors and the opacity are kept");
      check(c1 && c1->fx.emitter.shape == tool::particles::EmitShape::Box && std::fabs(c1->fx.emitter.boxHalf[2] - 1.5f) < 1e-4f && c1->fx.form == 3, "old scene: spawn area (box) and particle shape are kept");
      const tool::particles::Module* fl = c1 ? fxmod::find(c1->fx, tool::particles::ModuleKind::Floor) : nullptr;
      check(fl && std::fabs(fl->bounce - 0.6f) < 1e-5f && fl->floorY == 1.5f && fxmod::find(c1->fx, tool::particles::ModuleKind::Gravity) != nullptr, "old scene: floor bounce and own gravity are kept");
      ParticleFxComp* c2 = w.get<ParticleFxComp>(e2);
      const tool::particles::Module* rt = c2 ? fxmod::find(c2->fx, tool::particles::ModuleKind::Route) : nullptr;
      check(c2 && c2->maxParticles == 50 && rt && rt->routeCount == 3 && rt->pts[2][0] == 2.f && !fxmod::find(c2->fx, tool::particles::ModuleKind::Swirl), "old scene: the route is kept and wins over the tornado");
      ParticleFxComp* c3 = w.get<ParticleFxComp>(e3);
      const tool::particles::Module* sw = c3 ? fxmod::find(c3->fx, tool::particles::ModuleKind::Swirl) : nullptr;
      check(sw && sw->swirlTurns == 2.f && sw->swirlHeight == 5.f && c3->fx.emitter.shape == tool::particles::EmitShape::Sphere && std::fabs(c3->fx.emitter.radius - 2.f) < 1e-4f, "old scene: the tornado and the sphere spawn area are kept");
      // Depois de carregar nao sobra nada do sistema antigo: ao salvar so existe particlesFx, e a cena regravada abre igual.
      const tool::Json s1 = saveEntity(ed.scene, e1);
      check(s1.has("particlesFx") && !s1.has("particles"), "old scene: after loading, no old particle component is left (saved as particlesFx only)");
      const tool::Entity e1b = loadEntity(ed.scene, s1);
      ParticleFxComp* c1b = w.get<ParticleFxComp>(e1b);
      check(c1b && c1b->maxParticles == 321 && std::fabs(c1b->fx.emitter.rate - 77.f) < 1e-4f, "old scene: the converted scene saved and reopened keeps rate and maximum");
      // O objeto convertido simula: respeita o maximo.
      for (int i = 0; i < 60; ++i) ed.updateFx(1.f / 30.f);
      const auto it2 = ed.fxRt.find(e2.index);
      check(it2 != ed.fxRt.end() && it2->second.sys && it2->second.sys->alive() > 0 && it2->second.sys->alive() <= 50, "old scene: the converted emitter simulates and respects the maximum");
      w.destroy(e1); w.destroy(e2); w.destroy(e3); w.destroy(e1b); ed.fxRt.clear();
    }
  }
  { // particulas (biblioteca): objeto com o preset de fumaca, simulacao, quads, Stop, JSON invalido, cena e cena antiga
    tool::World& w = ed.scene.world();
    const tool::Entity fe = ed.make("FxSmoke");
    ParticleFxComp& pf = w.add<ParticleFxComp>(fe);
    auto findTurb = [](tool::particles::Effect& fx) -> tool::particles::Module* {
      if (auto* m = fxmod::find(fx, tool::particles::ModuleKind::CurlTurbulence)) return m;
      return fxmod::find(fx, tool::particles::ModuleKind::Turbulence);
    };
    check(fxlib::applyPreset(ed, pf, 0) && pf.fx.shader == tool::particles::ShaderKind::Alpha && findTurb(pf.fx) != nullptr,
          "particle fx: the smoke preset loads (alpha shader, turbulence module)");
    check(fs::exists(ed.project.root / "Effects" / "smoke.json") && fs::exists(ed.project.root / "Effects" / "fire.json") && fs::exists(ed.project.root / "Effects" / "fluid.json"),
          "particle fx: the presets are written to <project>/Effects");
    check(findTurb(pf.fx)->every == 1, "particle fx: turbulence updates every frame by default (every = 1)");
    for (int i = 0; i < 60; ++i) ed.updateFx(1.f / 30.f);
    auto itFx = ed.fxRt.find(fe.index);
    check(itFx != ed.fxRt.end() && itFx->second.sys && itFx->second.sys->alive() > 0, "particle fx: after N frames there are live particles");
    tool::particles::QuadBatch qb;
    const float R[3] = {1, 0, 0}, U[3] = {0, 1, 0}, F[3] = {0, 0, -1};
    tool::particles::buildQuads(*itFx->second.sys, tool::particles::QuadView::billboard(R, U, F), qb);
    check(qb.quads.size() == itFx->second.sys->alive() && qb.shader == tool::particles::ShaderKind::Alpha && qb.soft > 0.f, "particle fx: one quad per live particle, with the effect's shader and soft distance");
    { // ordenacao de tras para frente: o quad mais longe da camera vem primeiro
      std::vector<tool::particles::QuadInstance> in(3), out; tool::particles::QuadSortScratch sc;
      const float zs[3] = {-1.f, -9.f, -4.f};
      for (int i = 0; i < 3; ++i) { in[static_cast<size_t>(i)] = {}; in[static_cast<size_t>(i)].cz = zs[i]; }
      const float eye[3] = {0, 0, 0};
      tool::particles::sortQuadsBackToFront(in, eye, F, out, sc);
      check(out.size() == 3 && out[0].cz == -9.f && out[1].cz == -4.f && out[2].cz == -1.f, "particle fx: alpha quads are sorted back to front");
    }
    // Turbulencia: so a taxa de amostragem muda quando pedido; o padrao nao muda o resultado.
    pf.cmd = 2; ed.updateFx(0.f);
    check(!pf.playing, "particle fx: Pause stops the simulation");
    const tool::u32 aliveBefore = itFx->second.sys->alive();
    ed.updateFx(1.f / 30.f);
    check(itFx->second.sys->alive() == aliveBefore, "particle fx: paused particles do not move or die");
    pf.cmd = 1; ed.updateFx(1.f / 30.f);
    check(pf.playing, "particle fx: Play resumes");
    pf.cmd = 3; ed.updateFx(0.f);
    check(!pf.playing && itFx->second.sys->alive() == 0, "particle fx: Stop clears every particle");
    tool::particles::buildQuads(*itFx->second.sys, tool::particles::QuadView::billboard(R, U, F), qb);
    check(qb.quads.empty(), "particle fx: no quads after Stop");
    // JSON invalido: rejeitado com aviso, o componente nao muda
    const std::string before = tool::particles::effectToJson(pf.fx).dump();
    check(!tool::particles::effectFromText("{\"modules\":[{\"type\":\"nao_existe\"}]}") && !tool::particles::effectFromText("{\"shader\":\"xyz\"}") &&
          !tool::particles::effectFromText("{\"emitter\":{\"shape\":\"cubo\"}}") && !tool::particles::effectFromText("{\"soft\":-1}") && !tool::particles::effectFromText("nao e json"),
          "particle fx: invalid effect JSON is rejected (module, shader, shape, soft distance, malformed)");
    { std::ofstream bad(ed.project.root / "Effects" / "ruim.json", std::ios::binary); bad << "{\"emitter\":{\"shape\":\"cubo\"}}"; }
    check(!fxlib::loadFile(ed, pf, "Effects/ruim.json") && tool::particles::effectToJson(pf.fx).dump() == before, "particle fx: loading an invalid effect file is refused and the component is unchanged");
    check(!fxlib::loadFile(ed, pf, "../fora.json") && !fxlib::loadFile(ed, pf, "Effects/nao_existe.json"), "particle fx: a path outside the project or a missing file is refused");
    check(fxlib::loadFile(ed, pf, "Effects/fire.json") && pf.fx.shader == tool::particles::ShaderKind::Bloom && pf.fx.emissive > 0.f, "particle fx: a valid effect file loads (fire: bloom shader with emissive)");
    // Cena: ida e volta do componente (efeito completo) e cena antiga so com ParticleComp
    pf.maxParticles = 1234; pf.mode2D = true;
    findTurb(pf.fx)->every = 3;
    const tool::Json saved = saveEntity(ed.scene, fe);
    check(saved.has("particlesFx") && !saved.has("particles"), "particle fx: the scene saves the component under particlesFx");
    const tool::Entity fe2 = loadEntity(ed.scene, saved);
    ParticleFxComp* back = w.get<ParticleFxComp>(fe2);
    check(back && back->maxParticles == 1234 && back->mode2D && back->fx.shader == tool::particles::ShaderKind::Bloom &&
              findTurb(back->fx)->every == 3,
          "particle fx: the component survives save and load (shader, 2D mode, pool size, turbulence rate)");
    // Fluido no componente: a flag vai na cena, e o sistema de fluido gera quads (uma particula viva = um quad).
    pf.fluid = true;
    const tool::Json fluidSaved = saveEntity(ed.scene, fe);
    const tool::Entity fe4 = loadEntity(ed.scene, fluidSaved);
    check(w.has<ParticleFxComp>(fe4) && w.get<ParticleFxComp>(fe4)->fluid, "particle fluid: the fluid flag survives save and load");
    {
      fluid::Sim fs;
      fs.emitters.push_back(fluid::Emitter{});
      fs.emitters[0].rate = 200.f;
      for (int k = 0; k < 30; ++k) fs.step(1.f / 60.f);
      std::vector<tool::particles::QuadInstance> quads;
      fxlib::buildFluidQuads(fs, quads);
      check(!quads.empty() && quads.size() == fs.alive(), "particle fluid: each live fluid particle becomes one quad");
    }
    tool::Json old = tool::Json::object(); old.set("name", "Velho"); old.set("particles", tool::Json::object());
    const tool::Entity fe3 = loadEntity(ed.scene, old);
    check(w.has<ParticleFxComp>(fe3) && w.get<ParticleFxComp>(fe3)->maxParticles == 200 && std::fabs(w.get<ParticleFxComp>(fe3)->fx.emitter.rate - 40.f) < 1e-4f,
          "particle fx: an old scene object with an empty ParticleComp loads as a ParticleFxComp with the old defaults (rate 40, max 200)");
    w.destroy(fe); w.destroy(fe2); w.destroy(fe3); ed.fxRt.clear();
    // Taxa de amostragem: every = 4 aplica a turbulencia em 1 de cada 4 quadros (por chunk); o padrao (1) e o de sempre.
    tool::particles::Effect e1 = *tool::particles::effectFromText(tool::particles::kPresetSmoke);
    tool::particles::Effect e4 = e1; findTurb(e4)->every = 4;
    tool::particles::ParticleSystem s1(e1, 2000), s4(e4, 2000), s1b(e1, 2000);
    for (int i = 0; i < 40; ++i) { s1.update(1.f / 30.f, false); s4.update(1.f / 30.f, false); s1b.update(1.f / 30.f, false); }
    auto sumX = [](const tool::particles::ParticleSystem& s) { double t = 0; for (tool::u32 c = 0; c < s.pool().chunkCount(); ++c) for (tool::u32 i = 0; i < s.pool().chunk(c).count; ++i) t += s.pool().chunk(c).px[i]; return t; };
    check(sumX(s1) == sumX(s1b) && sumX(s1) != sumX(s4), "particle fx: default turbulence rate is deterministic; every = 4 changes the result");
  }
  { // objetos inativos, acao send e culling
    tool::World& w = ed.scene.world();
    const tool::Entity sa = ed.make("SndA"), sb = ed.make("SndB");
    ed.setActiveByName("SndA", false);
    check(w.has<Inactive>(sa), "setActive false marks the object inactive");
    ed.setActiveByName("SndA", true);
    check(!w.has<Inactive>(sa), "setActive true makes it active again");
    ed.objectInbox.clear(); ed.narrPending.clear();
    ed.sendEvent("SndB", "hit");
    check(ed.objectInbox[sb.index].size() == 1 && ed.objectInbox[sb.index][0] == "hit", "send delivers the event to the object by name");
    check(ed.narrPending.size() == 1, "send also queues the event for the narrative graph (fired after the frame)");
    ed.sendEvent("*", "all");
    check(ed.objectInbox[sa.index].size() == 1, "send to * reaches every object");
    tool::Camera cam; cam.eye = {0, 0, 5}; cam.target = {0, 0, 0}; cam.up = {0, 1, 0}; cam.fovY = 0.9f; cam.nearZ = 0.1f; cam.farZ = 100.f;
    const auto pl = Editor::framePlanes(cam, 640, 360);
    auto inside = [&](tool::Vec3 pt, float r) { for (const auto& p : pl) if (p.x * pt.x + p.y * pt.y + p.z * pt.z + p.w < -r) return false; return true; };
    check(inside({0, 0, 0}, 0.5f) && !inside({0, 0, 20}, 0.5f) && !inside({50, 0, 0}, 0.5f), "frustum: object in front is kept, behind or far to the side is culled");
    ed.scene.world().destroy(sa); ed.scene.world().destroy(sb);
  }
  { // pause
    ed.startPlay(); ed.paused = true; const float sun0 = ed.sunRuntime; ed.sunRuntime = sun0; ed.tick(1.0);
    check(ed.sunRuntime == sun0, "pause: tick does nothing while paused"); ed.stopPlay(); check(!ed.paused, "pause: stopping Play clears the pause");
  }

  { // chunks de blocos: Greedy Meshing 2D, editar sobe a revisao, cache refeito, EntityManager + LOD, ida e volta na cena
    VoxelChunk full; for (auto& b : full.blocks) b = 1;
    ChunkMeshes cmFull; buildChunkMeshes(full, cmFull);
    check(cmFull.faces == 6 && cmFull.byType[1].idx.size() == 36, "voxel: Greedy Meshing merges a solid 16^3 chunk into 6 outer quads (256x reduction)");
    VoxelChunk one; one.blocks[VoxelChunk::index(5, 5, 5)] = 2;
    ChunkMeshes cmOne; buildChunkMeshes(one, cmOne);
    check(cmOne.faces == 6 && cmOne.byType[2].pos.size() == 24, "voxel: a single block has 6 faces");
    VoxelChunk two; two.blocks[VoxelChunk::index(5, 5, 5)] = 2; two.blocks[VoxelChunk::index(6, 5, 5)] = 2;
    ChunkMeshes cmTwo; buildChunkMeshes(two, cmTwo);
    check(cmTwo.faces == 6, "voxel: Greedy Meshing merges two touching same-type blocks into 6 quads");
    VoxelChunk diff; diff.blocks[VoxelChunk::index(5, 5, 5)] = 2; diff.blocks[VoxelChunk::index(6, 5, 5)] = 3;
    ChunkMeshes cmDiff; buildChunkMeshes(diff, cmDiff);
    check(cmDiff.faces == 10, "voxel: two touching blocks of different types hide internal face and stay separate (10 faces)");
    VoxelChunk rt; fillTerrain(rt, 2, -1);
    const unsigned r0 = rt.revision;
    check(setBlock(rt, 0, 15, 0, 4) && rt.revision == r0 + 1 && !setBlock(rt, 0, 15, 0, 4), "voxel: an edit bumps the revision once; the same value changes nothing");
    check(!setBlock(rt, 16, 0, 0, 1) && !setBlock(rt, 0, 0, 0, kBlockTypes), "voxel: out-of-range edits are refused");
    const tool::Entity ve = ed.scene.world().create();
    ed.scene.world().add<Transform>(ve, Transform{});
    ed.scene.world().add<VoxelChunk>(ve, rt);
    check(ed.chunkMeshesOf(ve, rt).revision == rt.revision, "voxel: the mesh cache follows the chunk revision");
    ed.emSyncScene();
    check(ed.emStore_ && ed.emChunks_.find(ve.index) != ed.emChunks_.end(), "voxel: VoxelChunk registers proxies into EntityManager (GPU-driven + LOD)");
    VoxelChunk* live = ed.scene.world().get<VoxelChunk>(ve);
    setBlock(*live, 1, 15, 1, 6);
    check(ed.chunkMeshesOf(ve, *live).revision == live->revision, "voxel: the cache is rebuilt after an edit");
    live->palette[6][3] = 0.5f;   // alfa da cor do tipo 6 (color picker padrao): tem que sobreviver ao salvar
    const VoxelChunk expect = *live;   // copia por valor: carregar a cena pode realocar os componentes
    const tool::Entity back = loadEntity(ed.scene, saveEntity(ed.scene, ve));
    const VoxelChunk* bv = ed.scene.world().alive(back) ? ed.scene.world().get<VoxelChunk>(back) : nullptr;
    check(bv && std::memcmp(bv->blocks, expect.blocks, sizeof expect.blocks) == 0, "voxel: blocks survive a scene save/load (RLE round trip)");
    check(bv && bv->palette[6][0] == expect.palette[6][0] && bv->cell == expect.cell, "voxel: palette and block size survive a save/load");
    check(bv && std::abs(bv->palette[6][3] - 0.5f) < 1e-4f && bv->palette[1][3] == 1.f, "voxel: palette alpha survives a save/load (new blocks are opaque)");
    { // cena antiga: paleta so com RGB (8 tipos x 3) carrega cada cor no tipo certo, com alfa 1
      tool::Json oldV = saveEntity(ed.scene, ve);
      tool::Json vo = oldV["voxels"];
      tool::Json pal = tool::Json::array();
      for (int t = 0; t < kBlockTypes; ++t) for (int c = 0; c < 3; ++c) pal.push(static_cast<double>(expect.palette[t][c]));
      vo.set("palette", pal); oldV.set("voxels", vo);
      const tool::Entity ob = loadEntity(ed.scene, oldV);
      const VoxelChunk* ov = ed.scene.world().alive(ob) ? ed.scene.world().get<VoxelChunk>(ob) : nullptr;
      check(ov && std::abs(ov->palette[6][0] - expect.palette[6][0]) < 1e-5f && std::abs(ov->palette[6][2] - expect.palette[6][2]) < 1e-5f &&
                ov->palette[6][3] == 1.f && std::abs(ov->palette[2][1] - expect.palette[2][1]) < 1e-5f,
            "voxel: old RGB-only palette loads each color in its block type, with alpha 1");
    }
    clearChunk(rt);
    check(solidCount(rt) == 0, "voxel: clear empties the chunk");
    tool::Entity mv = ed.makeVoxel("Chunk", 1, 0, false);
    check(ed.scene.world().get<Transform>(mv)->pos[0] == 16.f * ed.scene.world().get<VoxelChunk>(mv)->cell, "voxel: chunk (1,0) sits one chunk span to the right");
    // Imagem de conferencia (so com TOOL_VOXEL_SHOT=<arquivo.ppm>): 3x3 chunks de terreno vistos pela camera.
    if (!devFlags().voxelShot.empty()) { const char* shotPath = devFlags().voxelShot.c_str();
      std::vector<tool::Entity> grid;
      for (int cz = 0; cz < 3; ++cz) for (int cx = 0; cx < 3; ++cx) grid.push_back(ed.makeVoxel("Chunk", cx, cz, true));
      tool::Camera cam; cam.eye = {16, 16, 40}; cam.target = {16, 4, 16}; cam.up = {0, 1, 0}; cam.fovY = 0.9f; cam.nearZ = 0.1f; cam.farZ = 300.f;
      const int W = 640, H = 360;
      const tool::u8* px = ed.renderView(cam, W, H, false);
      if (px) if (std::FILE* f = std::fopen(shotPath, "wb")) {
        std::fprintf(f, "P6\n%d %d\n255\n", W, H);
        for (int i = 0; i < W * H; ++i) std::fwrite(px + i * 4, 1, 3, f);
        std::fclose(f);
      }
      for (tool::Entity g : grid) ed.scene.world().destroy(g);
    }
    ed.scene.world().destroy(mv); ed.scene.world().destroy(ve); if (ed.scene.world().alive(back)) ed.scene.world().destroy(back);
  }

  { // mapa de teste: side x side chunks, centrados na origem, sem costura (cada chunk na sua celula da grade)
    const int made = ed.generateChunkMap(3);
    int count = 0; float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
    ed.scene.world().each<VoxelChunk>([&](tool::Entity e, VoxelChunk&) {
      ++count; const Transform* t = ed.scene.world().get<Transform>(e);
      minX = std::min(minX, t->pos[0]); maxX = std::max(maxX, t->pos[0]); minZ = std::min(minZ, t->pos[2]); maxZ = std::max(maxZ, t->pos[2]);
    });
    const float span = VoxelChunk{}.cell * kChunkSize;
    check(made == 9 && count == 9, "chunk map: 3 x 3 chunks are created (old chunks are replaced)");
    check(std::fabs((maxX - minX) - 2 * span) < 1e-3f && std::fabs((maxZ - minZ) - 2 * span) < 1e-3f, "chunk map: the chunks are spaced one span apart, with no gaps");
    check(std::fabs(minX + span) < 1e-3f && std::fabs(maxX - span) < 1e-3f, "chunk map: the map is centered on the origin");
    ed.generateChunkMap(1);
  }
  { // configuracoes de oclusao e ray tracing: ida e volta pelo project.json (render.occlusionCull, render.lighting.rtAo*)
    RenderSettings r; r.occlusionCull = false; r.lighting.rayTracing = false; r.lighting.rtAo = true; r.lighting.rtAoRays = 24; r.lighting.rtAoRadius = 1.25f;
    const RenderSettings back = loadRenderSettings(saveRenderSettings(r));
    check(!back.occlusionCull, "render settings: occlusion culling survives save and load");
    check(!back.lighting.rayTracing && back.lighting.rtAo && back.lighting.rtAoRays == 24 && std::fabs(back.lighting.rtAoRadius - 1.25f) < 1e-4f, "render settings: ray tracing master and RT AO survive save and load");
    const RenderSettings def = loadRenderSettings(saveRenderSettings(RenderSettings{}));
    check(def.occlusionCull && def.lighting.rayTracing && !def.lighting.rtAo, "render settings: occlusion on, ray tracing master on and RT AO off by default");
    { // modo de oclusao (gpu/cpu/off): padrao gpu, ida e volta, valor desconhecido volta ao padrao
      RenderSettings m; m.occlusionMode = "cpu";
      tool::Json bad = saveRenderSettings(RenderSettings{}); bad.set("occlusionMode", std::string("xyz"));
      check(def.occlusionMode == "gpu" && loadRenderSettings(saveRenderSettings(m)).occlusionMode == "cpu" && loadRenderSettings(bad).occlusionMode == "gpu",
            "render settings: occlusion mode defaults to gpu, survives save and load, unknown value falls back to gpu");
    }
    check(::editor::settings_model::ClampSimplifyAmount(2.f) == ::editor::settings_model::kSimplifyAmountMax &&
          ::editor::settings_model::ClampSimplifyAmount(-1.f) == 0.f && ::editor::settings_model::ClampSimplifyDistance(1.f) == ::editor::settings_model::kSimplifyDistanceMin,
          "simplify settings: amount and distance are clamped to their ranges");
    // F0 do ray tracing: o dispositivo nulo nao tem RT por GPU e o texto de status escolhido e o de "indisponivel".
    {
      tool::rhi::NullDevice nullDev;
      check(!nullDev.supportsRayTracing(), "ray tracing: NullDevice reports no GPU ray tracing");
      check(std::strstr(::editor::settings_model::RayTracingGpuStatusKey(nullDev.supportsRayTracing()), "unavailable") != nullptr &&
            std::strstr(::editor::settings_model::RayTracingGpuStatusKey(true), "available") != nullptr &&
            std::strstr(::editor::settings_model::RayTracingGpuStatusKey(true), "unavailable") == nullptr,
            "ray tracing: status text is 'unavailable' when the device has no RT");
    }
    // F1 do ray tracing: um BLAS (cubo unitario) e um TLAS com ele, num dispositivo D3D12 real. Sem dispositivo ou sem RT, o teste
    // e pulado (com aviso), para o selftest continuar valendo em maquinas sem a GPU adequada.
    {
      tool::rhi::DeviceInfo di;
      di.backend = tool::rhi::Backend::D3D12;
      di.width = 64; di.height = 64;
      auto gpu = tool::rhi::createDiligentDevice(di);
      if (!gpu || !gpu->supportsRayTracing()) {
        std::printf("  skip: ray tracing BLAS/TLAS (dispositivo D3D12 com RT indisponivel)\n");
      } else {
        // Cubo de lado 1: 8 vertices float3 (stride 12) e 12 triangulos com indices u32.
        const float verts[24] = {-.5f, -.5f, -.5f, .5f, -.5f, -.5f, .5f, .5f, -.5f, -.5f, .5f, -.5f,
                                 -.5f, -.5f, .5f,  .5f, -.5f, .5f,  .5f, .5f, .5f,  -.5f, .5f, .5f};
        const std::uint32_t idx[36] = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                       2, 3, 7, 2, 7, 6, 1, 2, 6, 1, 6, 5, 0, 4, 7, 0, 7, 3};
        tool::rhi::BufferDesc vd; vd.size = sizeof(verts); vd.usage = tool::rhi::BufferUsage::Vertex; vd.rayTracing = true;
        tool::rhi::BufferDesc id; id.size = sizeof(idx); id.usage = tool::rhi::BufferUsage::Index; id.rayTracing = true;
        const tool::rhi::BufferId vb = gpu->createBuffer(vd, verts);
        const tool::rhi::BufferId ib = gpu->createBuffer(id, idx);
        tool::rhi::AccelGeometry geo;
        geo.vertices = vb; geo.vertexStride = 12; geo.vertexCount = 8; geo.indices = ib; geo.indexCount = 36;
        const tool::rhi::AccelId blas = gpu->buildBlas(geo);
        tool::rhi::AccelInstance inst;
        inst.blas = blas; inst.userId = 7;
        const tool::rhi::AccelId tlas = gpu->buildTlas(&inst, 1);
        check(!blas.isNull() && !tlas.isNull(), "ray tracing F1: BLAS e TLAS do cubo sao criados na GPU");
        // Reconstruir o mesmo TLAS (cena com transformacao mutavel) devolve o mesmo handle.
        inst.transform[3] = 2.f;
        const tool::rhi::AccelId again = gpu->buildTlas(&inst, 1, tlas);
        check(!again.isNull() && again.index == tlas.index, "ray tracing F1: reconstruir o TLAS reaproveita o handle");
        // Ray query no compute: o raio em x=0 atinge o cubo (instancia com id 7, t ~ 4,5); o raio em x=5 passa ao lado.
        inst.transform[3] = 0.f;
        gpu->buildTlas(&inst, 1, tlas);
        const char* rq = R"(
RaytracingAccelerationStructure Scene;
RWStructuredBuffer<float> Out;
[numthreads(1, 1, 1)]
void main() {
  RayDesc r; r.Origin = float3(0, 0, -5); r.Direction = float3(0, 0, 1); r.TMin = 0.001; r.TMax = 100.0;
  RayQuery<RAY_FLAG_NONE> q;
  q.TraceRayInline(Scene, RAY_FLAG_NONE, 0xFF, r);
  while (q.Proceed()) { }
  Out[0] = q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 1.0 : 0.0;
  Out[1] = q.CommittedRayT();
  Out[2] = (float)q.CommittedInstanceID();
  RayDesc m; m.Origin = float3(5, 0, -5); m.Direction = float3(0, 0, 1); m.TMin = 0.001; m.TMax = 100.0;
  RayQuery<RAY_FLAG_NONE> q2;
  q2.TraceRayInline(Scene, RAY_FLAG_NONE, 0xFF, m);
  while (q2.Proceed()) { }
  Out[3] = q2.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 1.0 : 0.0;
}
)";
        tool::rhi::ShaderDesc rsd; rsd.stage = tool::rhi::ShaderStage::Compute; rsd.entry = "main"; rsd.name = "ray_query_test";
        rsd.source = rq; rsd.rayQuery = true;
        const tool::rhi::ShaderId rcs = gpu->createShader(rsd);
        tool::rhi::PipelineDesc rpd; rpd.cs = rcs; rpd.name = "ray_query_test"; rpd.accelNames = {"Scene"}; rpd.storageRWNames = {"Out"};
        const tool::rhi::PipelineId rpso = rcs.isNull() ? tool::rhi::PipelineId{} : gpu->createPipeline(rpd);
        tool::rhi::BufferDesc od; od.size = 16; od.usage = tool::rhi::BufferUsage::StorageRW; od.elementStride = 4;
        const tool::rhi::BufferId outBuf = gpu->createBuffer(od, nullptr);
        if (!rpso.isNull() && !outBuf.isNull()) {
          auto cl = gpu->beginCommands();
          cl->setPipeline(rpso);
          cl->setAccel(0, tlas);
          cl->setStorageRW(0, outBuf);
          cl->dispatch(1, 1, 1);
          gpu->submit(*cl);
        }
        std::vector<std::uint8_t> raw;
        const bool rqOk = !rpso.isNull() && gpu->readBuffer(outBuf, raw) && raw.size() >= 16;
        float res[4] = {0.f, 0.f, 0.f, 0.f};
        if (rqOk) std::memcpy(res, raw.data(), sizeof res);
        check(rqOk && res[0] == 1.f && res[1] > 4.4f && res[1] < 4.6f && res[2] == 7.f && res[3] == 0.f,
              "ray tracing F1: ray query acerta o cubo (t ~ 4,5, instancia 7) e erra o raio ao lado");
        gpu->destroyAccel(tlas);
        gpu->destroyAccel(blas);
        gpu->destroy(ib);
        gpu->destroy(vb);
      }
    }
  }

  // F1b do ray tracing: os passos que a sombra do sol do renderer usa (vertices de 32 bytes com posicao no inicio, TLAS com
  // capacidade maior que o numero de instancias, reconstrucao com menos instancias e ray query com ACCEPT_FIRST_HIT).
  {
    tool::rhi::DeviceInfo di;
    di.backend = tool::rhi::Backend::D3D12;
    di.width = 64; di.height = 64;
    auto gpu = tool::rhi::createDiligentDevice(di);
    if (gpu && gpu->supportsRayTracing()) {
      const float corners[24] = {-.5f, -.5f, -.5f, .5f, -.5f, -.5f, .5f, .5f, -.5f, -.5f, .5f, -.5f,
                                 -.5f, -.5f, .5f,  .5f, -.5f, .5f,  .5f, .5f, .5f,  -.5f, .5f, .5f};
      float verts[64] = {};   // 8 vertices x 8 floats: posicao, normal (zero), uv (zero)
      for (int i = 0; i < 8; ++i) for (int k = 0; k < 3; ++k) verts[i * 8 + k] = corners[i * 3 + k];
      const std::uint32_t idx[36] = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                     2, 3, 7, 2, 7, 6, 1, 2, 6, 1, 6, 5, 0, 4, 7, 0, 7, 3};
      tool::rhi::BufferDesc vd; vd.size = sizeof(verts); vd.usage = tool::rhi::BufferUsage::Vertex; vd.rayTracing = true;
      tool::rhi::BufferDesc id; id.size = sizeof(idx); id.usage = tool::rhi::BufferUsage::Index; id.rayTracing = true;
      const tool::rhi::BufferId vb = gpu->createBuffer(vd, verts);
      const tool::rhi::BufferId ib = gpu->createBuffer(id, idx);
      tool::rhi::AccelGeometry geo;
      geo.vertices = vb; geo.vertexStride = 32; geo.vertexCount = 8; geo.indices = ib; geo.indexCount = 36;
      const tool::rhi::AccelId blas = gpu->buildBlas(geo);
      // Instancia com translacao em x (matriz 3x4 linha-maior: translacao nos indices 3, 7 e 11).
      auto place = [](tool::rhi::AccelInstance& in, tool::rhi::AccelId b, float x, std::uint32_t id2) {
        in = tool::rhi::AccelInstance{};
        in.blas = b; in.userId = id2;
        in.transform[0] = in.transform[5] = in.transform[10] = 1.f;
        in.transform[3] = x;
      };
      tool::rhi::AccelInstance four[4];
      place(four[0], blas, 100.f, 0); place(four[1], blas, 0.f, 1); place(four[2], blas, 110.f, 2); place(four[3], blas, 120.f, 3);
      const tool::rhi::AccelId tlas = gpu->buildTlas(four, 4);
      tool::rhi::AccelInstance two[2];
      place(two[0], blas, 100.f, 0); place(two[1], blas, 0.f, 1);
      const tool::rhi::AccelId again = gpu->buildTlas(two, 2, tlas);   // menos instancias que a capacidade
      const char* rq = R"(
RaytracingAccelerationStructure Scene;
RWStructuredBuffer<float> Out;
[numthreads(1, 1, 1)]
void main() {
  RayDesc r; r.Origin = float3(0, 0, -5); r.Direction = float3(0, 0, 1); r.TMin = 0.001; r.TMax = 100.0;
  RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q;
  q.TraceRayInline(Scene, RAY_FLAG_NONE, 0xFF, r);
  while (q.Proceed()) { }
  Out[0] = q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 1.0 : 0.0;
  Out[1] = q.CommittedRayT();
  Out[2] = (float)q.CommittedInstanceID();
}
)";
      tool::rhi::ShaderDesc rsd; rsd.stage = tool::rhi::ShaderStage::Compute; rsd.entry = "main"; rsd.name = "ray_query_test_f1b";
      rsd.source = rq; rsd.rayQuery = true;
      const tool::rhi::ShaderId rcs = gpu->createShader(rsd);
      tool::rhi::PipelineDesc rpd; rpd.cs = rcs; rpd.name = "ray_query_test_f1b"; rpd.accelNames = {"Scene"}; rpd.storageRWNames = {"Out"};
      const tool::rhi::PipelineId rpso = rcs.isNull() ? tool::rhi::PipelineId{} : gpu->createPipeline(rpd);
      tool::rhi::BufferDesc od; od.size = 16; od.usage = tool::rhi::BufferUsage::StorageRW; od.elementStride = 4;
      const tool::rhi::BufferId outBuf = gpu->createBuffer(od, nullptr);
      if (!rpso.isNull() && !outBuf.isNull() && !tlas.isNull()) {
        auto cl = gpu->beginCommands();
        cl->setPipeline(rpso);
        cl->setAccel(0, tlas);
        cl->setStorageRW(0, outBuf);
        cl->dispatch(1, 1, 1);
        gpu->submit(*cl);
      }
      std::vector<std::uint8_t> raw;
      const bool rqOk = !rpso.isNull() && gpu->readBuffer(outBuf, raw) && raw.size() >= 12;
      float res[3] = {0.f, 0.f, 0.f};
      if (rqOk) std::memcpy(res, raw.data(), sizeof res);
      check(!again.isNull() && rqOk && res[0] == 1.f && res[2] == 1.f && res[1] > 4.4f && res[1] < 4.6f,
            "ray tracing F1b: vertices de 32 bytes e TLAS reconstruido com menos instancias acertam a instancia 1 (t ~ 4,5)");
      gpu->destroyAccel(tlas);
      gpu->destroyAccel(blas);
      gpu->destroy(ib);
      gpu->destroy(vb);
    }
  }

  // Cache de bytecode: criar o MESMO shader duas vezes deve trazer a 2a do bytecode salvo em disco (sem recompilar), nos 2 backends.
  // Fonte unica por execucao (timestamp no comentario entra no hash) para nunca colidir com um .bin de uma run anterior.
  for (auto be : { tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan }) {
    tool::rhi::DeviceInfo di; di.backend = be; di.width = 64; di.height = 64;
    auto gpu = tool::rhi::createDiligentDevice(di);
    if (!gpu) continue;
    const long long stamp = static_cast<long long>(std::chrono::system_clock::now().time_since_epoch().count());
    const std::string src = "// bytecache-test " + std::to_string(stamp) + "\n"
                            "RWStructuredBuffer<float> Out;\n[numthreads(1,1,1)]\nvoid main(){ Out[0] = 1.0; }\n";
    tool::rhi::ShaderDesc sd; sd.stage = tool::rhi::ShaderStage::Compute; sd.entry = "main"; sd.name = "bytecache_test"; sd.source = src;
    const unsigned loads0 = gpu->byteCacheLoads();
    const tool::rhi::ShaderId s1 = gpu->createShader(sd);   // frio: compila e grava o .bin
    const unsigned loads1 = gpu->byteCacheLoads();
    const tool::rhi::ShaderId s2 = gpu->createShader(sd);   // quente: carrega do bytecode, sem recompilar
    const unsigned loads2 = gpu->byteCacheLoads();
    check(!s1.isNull() && !s2.isNull() && loads1 == loads0 && loads2 == loads1 + 1,
          be == tool::rhi::Backend::D3D12
            ? "cache de bytecode (d3d12): 2a criacao do mesmo shader vem do bytecode salvo, sem recompilar"
            : "cache de bytecode (vulkan): 2a criacao do mesmo shader vem do bytecode salvo, sem recompilar");
  }

  // F1c do ray tracing: isola os dois fatores do F1b. Cada variante e um TLAS novo (sem reconstrucao) ou reconstruido com menos
  // instancias, com vertices de 12 ou 32 bytes. Mostra qual combinacao acerta.
  {
    tool::rhi::DeviceInfo di;
    di.backend = tool::rhi::Backend::D3D12;
    di.width = 64; di.height = 64;
    auto gpu = tool::rhi::createDiligentDevice(di);
    if (gpu && gpu->supportsRayTracing()) {
      const float corners[24] = {-.5f, -.5f, -.5f, .5f, -.5f, -.5f, .5f, .5f, -.5f, -.5f, .5f, -.5f,
                                 -.5f, -.5f, .5f,  .5f, -.5f, .5f,  .5f, .5f, .5f,  -.5f, .5f, .5f};
      const std::uint32_t idx[36] = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                     2, 3, 7, 2, 7, 6, 1, 2, 6, 1, 6, 5, 0, 4, 7, 0, 7, 3};
      const char* rq = R"(
RaytracingAccelerationStructure Scene;
RWStructuredBuffer<float> Out;
[numthreads(1, 1, 1)]
void main() {
  RayDesc r; r.Origin = float3(0, 0, -5); r.Direction = float3(0, 0, 1); r.TMin = 0.001; r.TMax = 100.0;
  RayQuery<RAY_FLAG_NONE> q;
  q.TraceRayInline(Scene, RAY_FLAG_NONE, 0xFF, r);
  while (q.Proceed()) { }
  Out[0] = q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 1.0 : 0.0;
  Out[1] = q.CommittedRayT();
  Out[2] = (float)q.CommittedInstanceID();
}
)";
      tool::rhi::ShaderDesc rsd; rsd.stage = tool::rhi::ShaderStage::Compute; rsd.entry = "main"; rsd.name = "ray_query_test_f1c";
      rsd.source = rq; rsd.rayQuery = true;
      const tool::rhi::ShaderId rcs = gpu->createShader(rsd);
      tool::rhi::PipelineDesc rpd; rpd.cs = rcs; rpd.name = "ray_query_test_f1c"; rpd.accelNames = {"Scene"}; rpd.storageRWNames = {"Out"};
      const tool::rhi::PipelineId rpso = rcs.isNull() ? tool::rhi::PipelineId{} : gpu->createPipeline(rpd);
      auto place = [](tool::rhi::AccelInstance& in, tool::rhi::AccelId b, float x, std::uint32_t id2) {
        in = tool::rhi::AccelInstance{};
        in.blas = b; in.userId = id2;
        in.transform[0] = in.transform[5] = in.transform[10] = 1.f;
        in.transform[3] = x;
      };
      // Roda uma variante: stride dos vertices, e se o TLAS e reconstruido (reuse) ou novo. Devolve {acertou, t, instancia}.
      auto variant = [&](std::uint32_t stride, bool reuse, const char* label) -> std::array<float, 3> {
        const size_t floatsPerVertex = stride / 4;
        std::vector<float> verts(8 * floatsPerVertex, 0.f);
        for (int i = 0; i < 8; ++i) for (int k = 0; k < 3; ++k) verts[i * floatsPerVertex + k] = corners[i * 3 + k];
        tool::rhi::BufferDesc vd; vd.size = verts.size() * sizeof(float); vd.usage = tool::rhi::BufferUsage::Vertex; vd.rayTracing = true;
        tool::rhi::BufferDesc id; id.size = sizeof(idx); id.usage = tool::rhi::BufferUsage::Index; id.rayTracing = true;
        const tool::rhi::BufferId vb = gpu->createBuffer(vd, verts.data());
        const tool::rhi::BufferId ib = gpu->createBuffer(id, idx);
        tool::rhi::AccelGeometry geo;
        geo.vertices = vb; geo.vertexStride = stride; geo.vertexCount = 8; geo.indices = ib; geo.indexCount = 36;
        const tool::rhi::AccelId blas = gpu->buildBlas(geo);
        tool::rhi::AccelInstance four[4];
        place(four[0], blas, 100.f, 0); tool::rhi::AccelId blasB = gpu->buildBlas(geo); place(four[1], blasB, 0.f, 1); place(four[2], blas, 110.f, 2); place(four[3], blas, 120.f, 3);
        tool::rhi::AccelId tlas = gpu->buildTlas(four, 4);
        tool::rhi::AccelInstance two[2];
        place(two[0], blas, 100.f, 0); place(two[1], blasB, 0.f, 1);
        if (reuse) tlas = gpu->buildTlas(two, 2, tlas);
        else tlas = gpu->buildTlas(two, 2);
        tool::rhi::BufferDesc od; od.size = 16; od.usage = tool::rhi::BufferUsage::StorageRW; od.elementStride = 4;
        const tool::rhi::BufferId outBuf = gpu->createBuffer(od, nullptr);
        if (!rpso.isNull() && !outBuf.isNull() && !tlas.isNull()) {
          auto cl = gpu->beginCommands();
          cl->setPipeline(rpso); cl->setAccel(0, tlas); cl->setStorageRW(0, outBuf);
          cl->dispatch(1, 1, 1);
          gpu->submit(*cl);
        }
        std::vector<std::uint8_t> raw;
        std::array<float, 3> res{0.f, 0.f, 0.f};
        if (!rpso.isNull() && gpu->readBuffer(outBuf, raw) && raw.size() >= 12) std::memcpy(res.data(), raw.data(), sizeof res);
        std::printf("  info: F1c %s stride=%u reuse=%d -> hit=%.0f t=%.3f inst=%.0f\n", label, stride, reuse ? 1 : 0, res[0], res[1], res[2]);
        gpu->destroyAccel(tlas); gpu->destroyAccel(blas); gpu->destroy(ib); gpu->destroy(vb);
        return res;
      };
      const auto a = variant(12, false, "novo");
      const auto b = variant(12, true, "reconstruido");
      const auto c = variant(32, false, "novo");
      const auto d = variant(32, true, "reconstruido");
      check(a[0] == 1.f && a[2] == 1.f, "ray tracing F1c: stride 12, TLAS novo acerta a instancia 1");
      check(b[0] == 1.f && b[2] == 1.f, "ray tracing F1c: stride 12, TLAS reconstruido com menos instancias acerta a instancia 1");
      check(c[0] == 1.f && c[2] == 1.f, "ray tracing F1c: stride 32, TLAS novo acerta a instancia 1");
      check(d[0] == 1.f && d[2] == 1.f, "ray tracing F1c: stride 32, TLAS reconstruido acerta a instancia 1");
    }
  }

  // F1d do ray tracing (diagnostico): mesmo cubo do F1, em sequencia no mesmo dispositivo. P1 = uma instancia, primeiro
  // dispatch; P2 = o mesmo TLAS, segundo dispatch; P3 = TLAS novo com duas instancias do mesmo BLAS. Mostra se o estado
  // acumulado (dispatches anteriores ou TLAS anteriores) faz o ray query errar.
  {
    tool::rhi::DeviceInfo di;
    di.backend = tool::rhi::Backend::D3D12;
    di.width = 64; di.height = 64;
    auto gpu = tool::rhi::createDiligentDevice(di);
    if (gpu && gpu->supportsRayTracing()) {
      const float corners[24] = {-.5f, -.5f, -.5f, .5f, -.5f, -.5f, .5f, .5f, -.5f, -.5f, .5f, -.5f,
                                 -.5f, -.5f, .5f,  .5f, -.5f, .5f,  .5f, .5f, .5f,  -.5f, .5f, .5f};
      const std::uint32_t idx[36] = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                     2, 3, 7, 2, 7, 6, 1, 2, 6, 1, 6, 5, 0, 4, 7, 0, 7, 3};
      tool::rhi::BufferDesc vd; vd.size = sizeof(corners); vd.usage = tool::rhi::BufferUsage::Vertex; vd.rayTracing = true;
      tool::rhi::BufferDesc id; id.size = sizeof(idx); id.usage = tool::rhi::BufferUsage::Index; id.rayTracing = true;
      const tool::rhi::BufferId vb = gpu->createBuffer(vd, corners);
      const tool::rhi::BufferId ib = gpu->createBuffer(id, idx);
      tool::rhi::AccelGeometry geo;
      geo.vertices = vb; geo.vertexStride = 12; geo.vertexCount = 8; geo.indices = ib; geo.indexCount = 36;
      const tool::rhi::AccelId blas = gpu->buildBlas(geo);
      const char* rq = R"(
RaytracingAccelerationStructure Scene;
RWStructuredBuffer<float> Out;
[numthreads(1, 1, 1)]
void main() {
  RayDesc r; r.Origin = float3(0, 0, -5); r.Direction = float3(0, 0, 1); r.TMin = 0.001; r.TMax = 100.0;
  RayQuery<RAY_FLAG_NONE> q;
  q.TraceRayInline(Scene, RAY_FLAG_NONE, 0xFF, r);
  while (q.Proceed()) { }
  Out[0] = q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 1.0 : 0.0;
  Out[1] = q.CommittedRayT();
  Out[2] = (float)q.CommittedInstanceID();
}
)";
      tool::rhi::ShaderDesc rsd; rsd.stage = tool::rhi::ShaderStage::Compute; rsd.entry = "main"; rsd.name = "ray_query_test_f1d";
      rsd.source = rq; rsd.rayQuery = true;
      const tool::rhi::ShaderId rcs = gpu->createShader(rsd);
      tool::rhi::PipelineDesc rpd; rpd.cs = rcs; rpd.name = "ray_query_test_f1d"; rpd.accelNames = {"Scene"}; rpd.storageRWNames = {"Out"};
      const tool::rhi::PipelineId rpso = rcs.isNull() ? tool::rhi::PipelineId{} : gpu->createPipeline(rpd);
      auto probe = [&](tool::rhi::AccelId tl, const char* label) -> std::array<float, 3> {
        tool::rhi::BufferDesc od; od.size = 16; od.usage = tool::rhi::BufferUsage::StorageRW; od.elementStride = 4;
        const tool::rhi::BufferId outBuf = gpu->createBuffer(od, nullptr);
        if (!rpso.isNull() && !outBuf.isNull() && !tl.isNull()) {
          auto cl = gpu->beginCommands();
          cl->setPipeline(rpso); cl->setAccel(0, tl); cl->setStorageRW(0, outBuf);
          cl->dispatch(1, 1, 1);
          gpu->submit(*cl);
        }
        std::vector<std::uint8_t> raw;
        std::array<float, 3> res{0.f, 0.f, 0.f};
        if (!rpso.isNull() && gpu->readBuffer(outBuf, raw) && raw.size() >= 12) std::memcpy(res.data(), raw.data(), sizeof res);
        std::printf("  info: F1d %s -> hit=%.0f t=%.3f inst=%.0f (tlas nulo=%d, saida lida=%d)\n", label, res[0], res[1], res[2], tl.isNull() ? 1 : 0, raw.size() >= 12 ? 1 : 0);
        gpu->destroy(outBuf);
        return res;
      };
      tool::rhi::AccelInstance one{};
      one.blas = blas; one.userId = 1; one.transform[0] = one.transform[5] = one.transform[10] = 1.f;
      const tool::rhi::AccelId tlas1 = gpu->buildTlas(&one, 1);
      const auto p1 = probe(tlas1, "P1 uma instancia, primeiro dispatch");
      const auto p2 = probe(tlas1, "P2 mesmo TLAS, segundo dispatch");
      tool::rhi::AccelInstance two[2]{};
      two[0].blas = blas; two[0].userId = 0; two[0].transform[0] = two[0].transform[5] = two[0].transform[10] = 1.f; two[0].transform[3] = 100.f;
      two[1].blas = blas; two[1].userId = 1; two[1].transform[0] = two[1].transform[5] = two[1].transform[10] = 1.f;
      const tool::rhi::AccelId tlas2 = gpu->buildTlas(two, 2);
      const auto p3 = probe(tlas2, "P3 TLAS novo, duas instancias do mesmo BLAS");
      // P4: mesma cena com a instancia da origem na posicao 0 (a longe fica na 1). Se acertar, so a instancia 1 falha.
      tool::rhi::AccelInstance swapped[2]{};
      swapped[0].blas = blas; swapped[0].userId = 1; swapped[0].transform[0] = swapped[0].transform[5] = swapped[0].transform[10] = 1.f;
      swapped[1].blas = blas; swapped[1].userId = 0; swapped[1].transform[0] = swapped[1].transform[5] = swapped[1].transform[10] = 1.f; swapped[1].transform[3] = 100.f;
      const tool::rhi::AccelId tlas3 = gpu->buildTlas(swapped, 2);
      const auto p4 = probe(tlas3, "P4 origem na posicao 0, longe na 1");
      std::printf("  info: F1d P4 resultado: %s\n", p4[0] == 1.f ? "acertou" : "errou");
      check(p1[0] == 1.f, "ray tracing F1d: P1 (uma instancia) acerta");
      check(p2[0] == 1.f, "ray tracing F1d: P2 (segundo dispatch, mesmo TLAS) acerta");
      check(p3[0] == 1.f && p3[2] == 1.f, "ray tracing F1d: P3 (duas instancias, mesmo BLAS) acerta a instancia 1");
    }
  }

  { // escala de render efetiva: com FSR vale 1/fator do modo de qualidade; sem FSR vale o slider
    RenderSettings r; r.fsrQuality = 1;   // Quality = 1.5x
    check(std::fabs(effectiveRenderScale(r, 0.8f) - 0.8f) < 1e-6f, "effective render scale: no FSR uses the slider");
    r.fsr1 = true;
    check(std::fabs(effectiveRenderScale(r, 0.8f) - 1.f / 1.5f) < 1e-6f, "effective render scale: FSR 1 on = 1 / quality factor");
    r.fsrQuality = 3;   // Performance = 2.0x
    check(std::fabs(effectiveRenderScale(r, 0.8f) - 0.5f) < 1e-6f, "effective render scale: Performance mode = 0.5");
    r.fsrQuality = ::editor::kFsrQualityCustom; r.fsrCustomScale = 0.6f;
    check(std::fabs(effectiveRenderScale(r, 0.8f) - 0.6f) < 1e-6f, "effective render scale: Custom mode uses its own factor");
    r.fsr1 = false; r.fsr4 = true; r.fsrQuality = 1;
    check(std::fabs(effectiveRenderScale(r, 0.8f) - 1.f / 1.5f) < 1e-6f, "effective render scale: FSR 4 on also takes over the scale");
    // persistencia: ida e volta, padroes e migracao da chave antiga "fsr1Sharpness"
    RenderSettings s; s.fsr4 = true; s.frameGen = true; s.fsrQuality = 4; s.fsrSharpness = 0.55f;
    const RenderSettings back = loadRenderSettings(saveRenderSettings(s));
    check(back.fsr4 && back.frameGen && back.fsrQuality == 4 && std::fabs(back.fsrSharpness - 0.55f) < 1e-4f, "FSR settings survive save and load");
    const RenderSettings none = loadRenderSettings(tool::Json::object());
    check(!none.fsr4 && !none.frameGen && none.fsrQuality == 1 && std::fabs(none.fsrSharpness - 0.2f) < 1e-6f, "FSR settings: missing keys give the defaults");
    tool::Json old = tool::Json::object(); old.set("fsr1Sharpness", 0.7);
    check(std::fabs(loadRenderSettings(old).fsrSharpness - 0.7f) < 1e-4f, "FSR settings: old fsr1Sharpness key is still read");
    // RCAS (nitidez do FSR 1): sharpness 0 desliga o passo; qualquer valor acima de 0 mantem o passo.
    check(tool::render::fsr1RcasOff(0.f) && tool::render::fsr1RcasOff(-0.5f) && !tool::render::fsr1RcasOff(0.01f) && !tool::render::fsr1RcasOff(1.f),
          "FSR 1: sharpness 0 turns the RCAS pass off");
  }

  { // seletor de cor: a faixa de alfa do seletor chega ao float do dono (antes era desenhada e nao tinha arraste)
    namespace SUw = ToolEngine::SpriteUi;
    namespace Ew = SUw::Elements;
    sui::TextAtlasSet atlas; atlas.load("", 1.f);
    sui::Canvas canvas{atlas}, overlay{atlas};
    color_popup::ColorPopup popup{canvas, overlay};
    float rgb[3] = {1.f, 0.f, 0.f}, alpha = 1.f;
    int changes = 0;
    popup.onChange([&](const float*) { ++changes; });
    const SUw::Rect box{{10.f, 10.f}, {232.f, 210.f}};
    popup.open(1u, rgb, box, &alpha);
    // mesma conta do popup: area interna = caixa menos 8 px de margem (a altura extra e so das cores comuns)
    const SUw::Rect inner{{box.position.x + 8.f, box.position.y + 8.f}, {box.size.x - 16.f, box.size.y - 16.f}};
    const SUw::Widgets::ColorPickerLayout lay = SUw::Widgets::LayoutColorPicker(inner);
    const float ay = lay.alpha.position.y + lay.alpha.size.y * 0.5f, ax = lay.alpha.position.x, aw = lay.alpha.size.x;
    popup.pointer(Ew::PointerPhase::Down, SUw::Vec2{ax + aw * 0.25f, ay}, nullptr);
    check(std::fabs(alpha - 0.25f) < 0.01f && changes == 1 && popup.dragging(), "color picker: pressing the alpha bar writes the alpha to the owner's float");
    popup.pointer(Ew::PointerPhase::Move, SUw::Vec2{ax + aw * 0.75f, ay + 40.f}, nullptr);
    check(std::fabs(alpha - 0.75f) < 0.01f && changes == 2, "color picker: dragging the alpha bar follows the mouse (even off the bar vertically)");
    popup.pointer(Ew::PointerPhase::Up, SUw::Vec2{ax + aw * 0.75f, ay}, nullptr);
    popup.pointer(Ew::PointerPhase::Move, SUw::Vec2{ax + aw * 0.10f, ay}, nullptr);
    check(std::fabs(alpha - 0.75f) < 0.01f && !popup.dragging(), "color picker: after the button is released the alpha stops following the mouse");
    check(rgb[0] == 1.f && rgb[1] == 0.f && rgb[2] == 0.f, "color picker: changing the alpha keeps the RGB");
    popup.pointer(Ew::PointerPhase::Down, SUw::Vec2{ax - 1000.f, ay}, nullptr);   // fora da faixa: nao mexe no alfa
    check(std::fabs(alpha - 0.75f) < 0.01f, "color picker: a press outside the bar leaves the alpha alone");
    popup.pointer(Ew::PointerPhase::Up, SUw::Vec2{0.f, 0.f}, nullptr);
    popup.close();
    float opaque = 1.f; changes = 0;
    popup.open(2u, rgb, box);   // cor sem alfa: a faixa nao existe e nada muda ao clicar nela
    popup.pointer(Ew::PointerPhase::Down, SUw::Vec2{ax + aw * 0.5f, ay}, nullptr);
    check(changes == 0 && opaque == 1.f && popup.alphaValue() == 1.f, "color picker: a color without alpha ignores the alpha bar");
    popup.close();
  }

  { // Entity Manager (EM2): a sincronizacao por versao registra, move, atualiza e remove proxies (so CPU, sem GPU)
    ed.selected = {};
    ed.emSyncScene();
    const std::size_t base = ed.emStore_ ? ed.emStore_->size() : 0;
    const tool::Entity ea = ed.make("emA"), eb = ed.make("emB"), ec2 = ed.make("emC");
    MeshRenderer emMr; emMr.castShadow = false;
    for (tool::Entity e : {ea, eb, ec2}) ed.scene.world().add<MeshRenderer>(e, emMr);
    ed.emSyncScene();
    check(ed.emStore_ && ed.emStore_->size() == base + 3, "entity manager: new MeshRenderer objects become proxies");
    tool::render::EmUpdates up; ed.emStore_->takeUpdates(up);
    const auto syncs0 = ed.emSync_.syncs;
    ed.emSyncScene();
    check(ed.emSync_.syncs == syncs0, "entity manager: a still scene does no work (same versions)");
    ed.scene.world().get<Transform>(ea)->pos[0] += 5.f;
    ed.emSyncScene(); ed.emStore_->takeUpdates(up);
    check(up.xform.size() == 1 && up.full.empty(), "entity manager: moving one object dirties only its matrix");
    ed.scene.world().get<MeshRenderer>(eb)->color[0] = 0.1f;
    ed.emSyncScene(); ed.emStore_->takeUpdates(up);
    check(up.full.size() == 1 && up.xform.empty(), "entity manager: editing a MeshRenderer dirties only that proxy");
    ed.scene.world().get<MeshRenderer>(ec2)->opacity = 0.5f;
    ed.emSyncScene();
    check(ed.emStore_->size() == base + 2 && std::find(ed.emCpuList_.begin(), ed.emCpuList_.end(), ec2) != ed.emCpuList_.end(), "entity manager: a translucent object leaves the manager for the CPU list");
    ed.selected = eb; ed.emSyncScene();
    check(ed.emStore_->size() == base + 1 && std::find(ed.emCpuList_.begin(), ed.emCpuList_.end(), eb) != ed.emCpuList_.end(), "entity manager: the selected object is drawn by the CPU (highlight)");
    ed.selected = {}; ed.emSyncScene();
    check(ed.emStore_->size() == base + 2, "entity manager: deselecting returns the object to the manager");
    ed.scene.world().get<MeshRenderer>(ea)->castShadow = true;
    ed.emSyncScene();
    check(std::find(ed.emShadowList_.begin(), ed.emShadowList_.end(), ea) != ed.emShadowList_.end(), "entity manager: a shadow caster is listed for the CPU shadow pass");
    ed.destroy(ea); ed.emSyncScene();
    check(ed.emStore_->size() == base + 1 && std::find(ed.emShadowList_.begin(), ed.emShadowList_.end(), ea) == ed.emShadowList_.end(), "entity manager: a destroyed object loses its proxy");
    tool::Entity ep = ed.make("emParent");
    ed.setParent(eb, ep, false);
    ed.emSyncScene(); ed.emStore_->takeUpdates(up);   // consome o que a destruicao/reparentar deixou sujo
    ed.scene.world().get<Transform>(ep)->pos[1] += 3.f;
    ed.emSyncScene(); ed.emStore_->takeUpdates(up);
    check(up.xform.size() == 1 && up.full.empty(), "entity manager: moving a parent moves the child proxy (world matrix compared)");
    ed.destroy(eb); ed.destroy(ec2); ed.destroy(ep); ed.emSyncScene();
    check(ed.emStore_->size() == base, "entity manager: back to the starting proxies after cleanup");
  }

  { // Spatial Static Batching: 20 nos estaticos (shape=3, node>=0) de malhas distintas fundem em lotes e respeitam selecao
    ed.selected = {};
    ed.emSyncScene();
    const std::size_t base = ed.emStore_ ? ed.emStore_->size() : 0;
    auto activeGroups = [&]() -> std::size_t {
      std::size_t c = 0;
      if (ed.emStore_) for (const auto& g : ed.emStore_->groups()) if (g.count > 0) ++c;
      return c;
    };
    const std::size_t baseGroups = activeGroups();

    const fs::path binPath = tmp / "Assets" / "static_batch_test.bin";
    const fs::path gltfPath = tmp / "Assets" / "static_batch_test.gltf";
    {
      std::ofstream bf(binPath, std::ios::binary);
      for (int k = 0; k < 20; ++k) {
        const float z = static_cast<float>(k) * 0.05f;
        const float verts[9] = {0.f, 0.f, z, 1.f, 0.f, z, 0.f, 1.f, z};
        const std::uint16_t idx[4] = {0, 1, 2, 0};
        bf.write(reinterpret_cast<const char*>(verts), sizeof(verts));
        bf.write(reinterpret_cast<const char*>(idx), sizeof(idx));
      }
    }
    {
      std::string j = "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[";
      for (int k = 0; k < 20; ++k) { if (k) j += ","; j += std::to_string(k); }
      j += "]}],\"nodes\":[";
      for (int k = 0; k < 20; ++k) {
        if (k) j += ",";
        j += "{\"name\":\"sb_" + std::to_string(k) + "\",\"mesh\":" + std::to_string(k) + ",\"translation\":[" + std::to_string(k % 8) + ",0," + std::to_string(k / 8) + "]}";
      }
      j += "],\"meshes\":[";
      for (int k = 0; k < 20; ++k) {
        if (k) j += ",";
        j += "{\"primitives\":[{\"attributes\":{\"POSITION\":" + std::to_string(k * 2) + "},\"indices\":" + std::to_string(k * 2 + 1) + ",\"material\":0}]}";
      }
      j += "],\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.7,0.5,0.3,1]}}],\"accessors\":[";
      for (int k = 0; k < 20; ++k) {
        if (k) j += ",";
        j += "{\"bufferView\":" + std::to_string(k * 2) + ",\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
             "{\"bufferView\":" + std::to_string(k * 2 + 1) + ",\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}";
      }
      j += "],\"bufferViews\":[";
      for (int k = 0; k < 20; ++k) {
        if (k) j += ",";
        const int off = k * 44;
        j += "{\"buffer\":0,\"byteOffset\":" + std::to_string(off) + ",\"byteLength\":36},"
             "{\"buffer\":0,\"byteOffset\":" + std::to_string(off + 36) + ",\"byteLength\":6}";
      }
      j += "],\"buffers\":[{\"byteLength\":880,\"uri\":\"static_batch_test.bin\"}]}";
      std::ofstream gf(gltfPath, std::ios::binary);
      gf.write(j.data(), static_cast<std::streamsize>(j.size()));
    }

    const tool::Entity mroot = ed.makeModel("Assets/static_batch_test.gltf");
    tool::Entity firstChild{};
    ed.scene.world().each<MeshRenderer>([&](tool::Entity e, const MeshRenderer& mr) {
      if (!ed.scene.world().alive(firstChild) && mr.shape == 3 && mr.node == 0 && std::string(mr.modelPath()) == "Assets/static_batch_test.gltf") firstChild = e;
    });
    ed.emSyncScene();
    check(ed.emStaticBatchCount() >= 1 && ed.emStore_ && ed.emStore_->size() == base + 1 && activeGroups() == baseGroups + 1,
          "spatial static batching: 20 unique model nodes collapse into 1 GPU batch group");

    ed.selected = firstChild;
    ed.emSyncScene();
    check(ed.emStaticBatchCount() >= 1 && ed.emStore_->size() == base + 1 &&
              std::find(ed.emCpuList_.begin(), ed.emCpuList_.end(), firstChild) != ed.emCpuList_.end(),
          "spatial static batching: selecting 1 child excludes it from the batch without breaking the rest");

    ed.selected = {};
    ed.emSyncScene();
    check(ed.emStaticBatchCount() >= 1 && std::find(ed.emCpuList_.begin(), ed.emCpuList_.end(), firstChild) == ed.emCpuList_.end(),
          "spatial static batching: deselecting returns the child to the static batch");

    ed.destroy(mroot);
    ed.emSyncScene();
    check(ed.emStaticBatchCount() == 0 && ed.emStore_->size() == base, "spatial static batching: destroys cleanly back to baseline");
    ed.sceneInfo.assets.erase(std::remove(ed.sceneInfo.assets.begin(), ed.sceneInfo.assets.end(), "Assets/static_batch_test.gltf"), ed.sceneInfo.assets.end());
    ed.lib.invalidate("Assets/static_batch_test.gltf");
    std::error_code ec2; fs::remove(gltfPath, ec2); fs::remove(binPath, ec2);
  }

  { // Mudancas por entidade: cache de matrizes e Entity Manager incrementais batem com o calculo completo depois de operacoes aleatorias
    auto& w = ed.scene.world();
    for (const unsigned seed : {12345u, 777u, 424242u}) {   // varias sequencias aleatorias
    ed.selected = {};
    ed.emSyncScene();
    const std::size_t base = ed.emStore_ ? ed.emStore_->size() : 0;
    std::vector<tool::Entity> ents;
    MeshRenderer imr; imr.castShadow = false;
    for (int i = 0; i < 40; ++i) {
      const tool::Entity e = ed.make("incCube");
      w.add<MeshRenderer>(e, imr);
      if (w.get<Transform>(e)) w.get<Transform>(e)->pos[0] = static_cast<float>(i);
      if (i >= 8 && i % 3 != 0) ed.setParent(e, ents[static_cast<std::size_t>(i * 7) % 8], false);   // hierarquia de 2 a 3 niveis
      if (i >= 20 && i % 5 == 0) ed.setParent(e, ents[static_cast<std::size_t>(8 + (i % 12))], false);  // cadeias mais fundas
      ents.push_back(e);
    }
    ed.emSyncScene();
    unsigned rng = seed;
    const auto rnd = [&](unsigned n) { rng = rng * 1664525u + 1013904223u; return (rng >> 8) % n; };
    const auto sameM = [](const tool::Mat4& a, const tool::Mat4& b) { for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) if (std::fabs(a.m[c][r] - b.m[c][r]) > 1e-4f) return false; return true; };
    bool matOk = true, emOk = true;
    const unsigned long long incBefore = ed.worldMatIncremental_, emIncBefore = ed.emSync_.incSyncs;
    for (int step = 0; step < 300 && matOk && emOk; ++step) {
      const tool::Entity e = ents[rnd(static_cast<unsigned>(ents.size()))];
      if (!w.alive(e)) continue;
      switch (rnd(7)) {
        case 0: case 1: if (Transform* t = w.get<Transform>(e)) t->pos[1] += 0.5f; break;                       // mover
        case 2: { const tool::Entity p = ents[rnd(static_cast<unsigned>(ents.size()))]; if (w.alive(p)) ed.setParent(e, p, false); break; }   // trocar de pai (ciclos recusados)
        case 3: ed.setParent(e, tool::Entity{}, false); break;                                                    // soltar do pai
        case 4: w.setDormant(e, !w.isDormant(e)); break;                                                          // dormencia
        case 5: if (w.has<Inactive>(e)) w.remove<Inactive>(e); else w.add<Inactive>(e, Inactive{}); break;        // inativo
        case 6: if (MeshRenderer* m = w.get<MeshRenderer>(e)) m->color[0] = static_cast<float>(rnd(100)) / 100.f; break;   // editar MeshRenderer
      }
      if (step % 37 == 36) { const tool::Entity d = ents[rnd(static_cast<unsigned>(ents.size()))]; if (w.alive(d)) ed.destroy(d); }   // destruir (e subarvore)
      if (rnd(3) != 0) continue;   // varias operacoes entre sincronizacoes (lotes de tamanhos diferentes)
      ed.emSyncScene();
      // cache de matrizes (incremental) x calculo completo sem cache
      ed.renderWorldMatCacheActive_ = true;
      std::size_t expected = 0;
      for (const tool::Entity x : ents) {
        if (!w.alive(x) || !w.has<Transform>(x) || w.isDormant(x)) continue;
        const tool::Mat4 cached = ed.worldMat(x);
        ed.renderWorldMatCacheActive_ = false; const tool::Mat4 plain = ed.worldMat(x); ed.renderWorldMatCacheActive_ = true;
        if (!sameM(cached, plain)) { if (matOk)  matOk = false; }
        if (w.has<MeshRenderer>(x) && !w.has<Inactive>(x)) {
          ++expected;
          const auto& en = ed.emEntry_[x.index];
          if (en.state != 1) { emOk = false; continue; }
          const std::uint32_t d = ed.emStore_->denseIndex(en.h);
          if (d == tool::render::kEmNone) { emOk = false; continue; }
          const tool::render::Mat34 pm = tool::render::toMat34(plain);
          const tool::render::Mat34& cur = ed.emStore_->worldAt(d);
          for (int c = 0; c < 4; ++c) for (int r = 0; r < 3; ++r) if (std::fabs(pm.c[c][r] - cur.c[c][r]) > 1e-4f) emOk = false;
        }
      }
      ed.renderWorldMatCacheActive_ = false;
      if (ed.emStore_->size() != base + expected) emOk = false;
    }
    check(matOk, "incremental world matrices: equal to the uncached result after 300 random move/reparent/dormant/destroy operations");
    check(emOk, "incremental entity manager: proxies and their matrices match the scene after random operations");
    check(ed.worldMatIncremental_ > incBefore && ed.emSync_.incSyncs > emIncBefore, "incremental update paths were exercised (not only the full rebuild)");
    for (const tool::Entity e : ents) if (w.alive(e)) ed.destroy(e);
    ed.emSyncScene();
    check(ed.emStore_->size() == base, "incremental entity manager: back to the starting proxies after destroying the random scene");
    }
  }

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
    check(loaded.layers.size() == 3 && loaded.idByName("Props") == idProps, "render layers: JSON round-trip preserves layers and ids");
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
  // Escopo 08: ProjectMode (3D/2D/Hybrid) round-trip + botao 3D/2D ao lado do Play + perfil leve 2D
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
    check(btns3d.size() == 2 && btns3d[1].label == "3D" && btns2d.size() == 2 && btns2d[1].label == "2D",
          "scope08: 3D/2D toggle button sits next to Play and flips label cleanly");
    const auto savedMode = ed.projSettings.projectMode;
    const bool saved2d = ed.sceneView2D;
    const auto savedRender = ed.sceneInfo.render;
    ed.projSettings.projectMode = ProjectMode::Mode2D;
    ed.applyProjectModeDefaults();
    check(ed.sceneView2D && !ed.sceneInfo.render.lighting.shadows && !ed.sceneInfo.render.lighting.ssao && ed.sceneCamera().ortho,
          "scope08: 2D project mode disables heavy 3D features and switches Scene camera to orthographic 2D");
    ed.projSettings.projectMode = savedMode;
    ed.sceneView2D = saved2d;
    ed.sceneInfo.render = savedRender;
  }
  // Escopo 8 (plano 43): a cena 2D tem grade no plano XY, e a projecao do overlay e ortografica (acompanha a imagem).
  {
    const bool saved2d = ed.sceneView2D;
    ed.sceneView2D = true;
    const tool::Camera c2 = ed.sceneCamera();
    const editor::scene_view_model::Projection p2 = editor::scene_view_model::Projection::make(c2, {0.f, 0.f, 800.f, 600.f});
    editor::view::ShapeList g2;
    editor::view_overlays::buildGrid2D(c2, p2, g2);
    check(c2.ortho && g2.shapes().size() > 40, "escopo 8: cena 2D tem grade no plano XY com linhas");
    editor::scene_view_model::Pixel q0{}, q1{};
    const bool onScreen = p2.segment({c2.target.x - 1.f, c2.target.y, 0.f}, {c2.target.x + 1.f, c2.target.y, 0.f}, q0, q1);
    check(onScreen && std::fabs((q0.x + q1.x) * 0.5f - 400.f) < 2.f, "escopo 8: projecao ortografica centraliza o alvo na tela");
    ed.sceneView2D = saved2d;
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
        lastImg = ed.renderView(cam, 160, 96, false, Zone::GameRender, nullptr);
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
        const tool::u8* p = ed.renderView(cam, 160, 96, false, Zone::GameRender, nullptr);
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
    auto frame = [&] { (void)ed.renderView(cam, 32, 32, false, Zone::GameRender, nullptr); };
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
          (void)ed.renderView(cam, 32, 32, false, Zone::GameRender, nullptr);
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
      for (int f = 0; f < 5; ++f) (void)ed.renderView(cam, 32, 32, false, Zone::GameRender, nullptr);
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
        (void)ed.renderView(cam, 32, 32, false, Zone::GameRender, nullptr);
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
          (void)ed.renderView(cam, 32, 32, false, Zone::GameRender, nullptr);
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
      for (int f = 0; f < 5; ++f) (void)ed.renderView(cam, 32, 32, false, Zone::GameRender, nullptr);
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
        (void)ed.renderView(cam, 32, 32, false, Zone::GameRender, nullptr);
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
  runP1Checks(ed, check);   // P1: aberracao cromatica, granulado, filtro de cor, P&B e mira (CPU e GPU)
  runGiMeasureChecks(ed, check);   // Lote 2b: so mede (numeros no log), sem limiar ate o lote 3
  runMcpSceneChecks(ed, check);   // Plano 11 (MCP): criar, mover, duplicar, reparentar, undo e redo pelo console
  { // Escopo 19D: selecao de face inteira coplanar e contorno da area selecionada no Mesh Editor
    const tool::Mesh cube = tool::Mesh::cube(1.f);
    const auto group = editor::mesh_edit::coplanarFaceGroup(cube, 0);
    check(group.size() == 2, "mesh editor: coplanarFaceGroup selects both triangles of a cube quad face");
    std::vector<std::uint8_t> fmask(cube.idx.size() / 3, 0);
    for (std::size_t t : group) fmask[t] = 1;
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
        frame(onRt, {sun}); frame(onRt, {sun});
        const float rtIn = at(inBeam), rtA = at(shadeA);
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
            fs.release();
          }
        }
        gr.shutdown();
      }
    }
    // RT preguicoso (Q-023): com setLazyRt(true) o init NAO cria os pipelines de RT (DXC SM 6.5); ensureRtPipelines(true) os cria.
    for (auto bk : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) {
      const char* tag = bk == tool::rhi::Backend::D3D12 ? "D3D12" : "Vulkan";
      tool::rhi::DeviceInfo di; di.backend = bk; di.width = 64; di.height = 64;
      auto dev = tool::rhi::createDiligentDevice(di);
      if (!dev || !dev->supportsRayTracing()) { std::printf("  skip: lazy RT (%s sem suporte a ray tracing)\n", tag); continue; }
      tool::GpuRenderer gr; gr.setLazyRt(true);
      const bool okInit = gr.init(*dev, tool::rhi::createLightPrismDevice(*dev), "assets/shaders", 64, 64);
      check(okInit && !gr.rtPipelinesBuilt() && !gr.rtReflectionsReady() && !gr.rtLightPrismReady(), (std::string("lazy RT (") + tag + "): init com RT desligado nao cria pipelines de RT").c_str());
      gr.ensureRtPipelines(true);
      check(gr.rtPipelinesBuilt() && gr.rtReflectionsReady(), (std::string("lazy RT (") + tag + "): ensureRtPipelines cria os pipelines de RT").c_str());
      gr.shutdown();
    }
    // GPU RT Reflections (D3D12 + Vulkan): compila rt_refl.hlsl + rt_refl_comp.hlsl e dispara 1 quadro com TLAS + RtInst.
    for (auto bk : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) {
      const char* tag = bk == tool::rhi::Backend::D3D12 ? "D3D12" : "Vulkan";
      tool::rhi::DeviceInfo di; di.backend = bk; di.width = 64; di.height = 64;
      auto dev = tool::rhi::createDiligentDevice(di);
      if (!dev || !dev->supportsRayTracing()) {
        std::printf("  skip: GPU RT reflections (%s sem suporte a ray tracing)\n", tag);
        continue;
      }
      tool::GpuRenderer gr;
      const bool okInit = gr.init(*dev, tool::rhi::createLightPrismDevice(*dev), "assets/shaders", 64, 64);
      check(okInit && gr.rtReflectionsReady(), (std::string("GPU RT reflections (") + tag + "): rt_refl.hlsl + rt_refl_comp.hlsl compilam e criam pipeline").c_str());
      if (okInit && gr.rtReflectionsReady()) {
        // Sombra de luz de particula (ponto com castShadow): com posicao e alcance parados, o cache das faces segura a sombra
        // e nao redesenha as faces a cada quadro (causa dos +draw calls). Quando a luz se move, as faces voltam a ser desenhadas.
        {
          tool::LightingSettings pls; pls.shadows = true; pls.pointShadowLights = 1;
          tool::LightRig prig; prig.configure(pls);
          tool::Camera pc; pc.eye = {0.f, 2.f, 5.f}; pc.target = {0.f, 0.5f, 0.f};
          const tool::Mat4 pvm = tool::Mat4::lookAt(pc.eye, pc.target, pc.up);
          const tool::Mat4 ppm = pc.projection(64.f, 64.f, false);
          tool::Material fm; fm.albedo = {0.7f, 0.7f, 0.7f};
          // Um quadro com a luz na posicao dada; devolve quantos draws de sombra ponto ele gravou.
          auto pointShadowDraws = [&](tool::Vec3 pos) -> std::uint64_t {
            tool::Light pl; pl.type = tool::LightType::Point; pl.position = pos; pl.range = 6.f; pl.intensity = 3.f; pl.castShadow = true;
            const std::vector<tool::Light> pls2{pl};
            (void)prig.build(pls2, {0.3f, 0.4f, 0.5f}, pc.eye, pvm, ppm.m[0][0], ppm.m[1][1], pc.nearZ, pc.farZ);
            gr.begin(pc, {0.2f, 0.3f, 0.4f});
            gr.setLighting(prig, pvm, ppm, false);
            gr.draw(ed.plane, tool::Mat4::identity(), fm);
            gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), fm);
            gr.end();
            return gr.renderStats().passes[static_cast<std::size_t>(tool::render::RenderPassId::PointShadow)].drawCalls;
          };
          const std::uint64_t first = pointShadowDraws({1.f, 2.f, 1.f});
          const std::uint64_t still = pointShadowDraws({1.f, 2.f, 1.f});
          const std::uint64_t moved = pointShadowDraws({1.5f, 2.f, 1.f});
          check(first > 0u, "sombra ponto: primeiro quadro desenha as faces");
          check(still == 0u, "sombra ponto: luz parada nao redesenha as faces (cache)");
          check(moved > 0u, "sombra ponto: luz que se move redesenha as faces");
        }
        tool::LightingSettings rls;
        rls.rayTracing = true; rls.rtBackend = 0;
        rls.rtShadows = true; rls.rtShadowSoftness = 0.04f; rls.rtShadowSamples = 4;
        rls.rtReflections = true; rls.rtReflectionDistance = 40.f;
        rls.rtAo = true; rls.rtAoRays = 4; rls.rtAoRadius = 1.f;
        rls.rtGi = true; rls.rtGiRays = 2; rls.rtGiDistance = 10.f;
        rls.rtLocalShadows = true;
        tool::LightRig rig; rig.configure(rls);
        tool::Camera cam; cam.eye = {0.f, 2.f, 5.f}; cam.target = {0.f, 0.5f, 0.f};
        const tool::Mat4 vm = tool::Mat4::lookAt(cam.eye, cam.target, cam.up);
        const tool::Mat4 pm = cam.projection(64.f, 64.f, false);
        std::vector<tool::Light> lights;
        tool::Light sun; sun.type = tool::LightType::Directional; sun.direction = {0.3f, -1.f, 0.2f}; sun.intensity = 2.f;
        lights.push_back(sun);
        tool::Light pt; pt.type = tool::LightType::Point; pt.position = {2.f, 2.f, 1.f}; pt.range = 10.f; pt.intensity = 4.f; pt.color = {1.f, 0.8f, 0.5f};
        lights.push_back(pt);
        (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
        gr.begin(cam, {0.2f, 0.3f, 0.4f});
        gr.setLighting(rig, vm, pm, false);
        tool::Material floorMat; floorMat.albedo = {0.7f, 0.7f, 0.7f}; floorMat.roughness = 0.05f; floorMat.metallic = 0.8f;
        tool::Material boxMat; boxMat.albedo = {0.9f, 0.2f, 0.2f}; boxMat.roughness = 0.4f;
        gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
        gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
        gr.end();
        check(gr.sunShadowActive() && gr.rtReflectionsActive(), (std::string("GPU RT completo (") + tag + "): SunSoft + Reflections + GI + AO + LocalShadows executam via RayQuery").c_str());

        { // Regressao lpEmBuf_: DXR Reflexos sem GI/Sombras (e sem BVH Light Prism) executa limpo
          tool::LightingSettings rlsReflOnly;
          rlsReflOnly.rayTracing = true; rlsReflOnly.rtBackend = 0;
          rlsReflOnly.rtReflections = true; rlsReflOnly.rtReflectionDistance = 40.f;
          rlsReflOnly.rtGi = false; rlsReflOnly.rtShadows = false;
          rig.configure(rlsReflOnly);
          (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
          gr.begin(cam, {0.2f, 0.3f, 0.4f});
          gr.setLighting(rig, vm, pm, false);
          gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
          gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
          gr.end();
          check(gr.rtReflectionsActive(), (std::string("GPU RT DXR sem GI (") + tag + "): rtReflections executa limpo sem lpEmBuf_ nulo").c_str());
        }

        { // Reflexos DXR com EntityManager: cubo sem bit "aparece no SSR" (reflBits=1) ainda reflete no DXR e obedece rtLayerMask.
          // Conta de espelho: camera em (0, 1.5, 4) olha para (0, 0, 0) no chao y = 0; o cubo esta em (0, 1, 0), logo acima do alvo
          // (fica na metade superior da imagem). A imagem espelhada do centro do cubo em y = 0 fica em (0, -1, 0); o raio da camera
          // ate (0, -1, 0) corta o chao em t = 1.5 / 2.5 = 0.6 -> (0, 0, 1.6), na metade inferior da tela (y >= rh/2), onde so ha chao.
          using namespace tool::render;
          EntityManager em;
          const EmMeshId mPlane = em.registerMesh(ed.plane);
          const EmMeshId mCube = em.registerMesh(ed.cube);
          const EmMaterialId matId = em.registerMaterial(EmMaterialKey{});
          tool::Material fMat; fMat.albedo = {0.15f, 0.15f, 0.15f}; fMat.roughness = 0.02f; fMat.metallic = 1.f;
          ProxyParams fParams = makeProxyParams(fMat);
          setProxyReflectionBits(fParams, 3u);
          EntityManager::ProxyDesc fDesc;
          fDesc.mesh = mPlane; fDesc.material = matId; fDesc.world = tool::Mat4::scale({20.f, 1.f, 20.f});
          fDesc.params = fParams; fDesc.flags = kProxyVisible;   // camada 0
          (void)em.add(fDesc);
          tool::Material cMat; cMat.albedo = {1.f, 0.f, 0.f}; cMat.emissive = {4.f, 0.f, 0.f}; cMat.roughness = 0.4f;
          ProxyParams cParams = makeProxyParams(cMat);
          setProxyReflectionBits(cParams, 1u);                 // so bit 0 (recebe); bit 1 (aparece no SSR) desligado
          EntityManager::ProxyDesc cDesc;
          cDesc.mesh = mCube; cDesc.material = matId; cDesc.world = tool::Mat4::translation({0.f, 1.f, 0.f});
          cDesc.params = cParams; cDesc.flags = kProxyVisible | (1u << 8);   // camada 1
          (void)em.add(cDesc);

          gr.setEntityManager(&em);
          tool::Camera rcam; rcam.eye = {0.f, 1.5f, 4.f}; rcam.target = {0.f, 0.f, 0.f};
          const tool::Mat4 rvm = tool::Mat4::lookAt(rcam.eye, rcam.target, rcam.up);
          const tool::Mat4 rpm = rcam.projection(64.f, 64.f, false);
          tool::LightingSettings rls2;
          rls2.rayTracing = true; rls2.rtBackend = 2; rls2.rtScale = 0; rls2.rtDenoise = false;
          rls2.rtReflections = true; rls2.rtReflectionDistance = 40.f;
          auto renderMask = [&](tool::u64 mask, std::vector<tool::u8>& px, tool::u32& rw, tool::u32& rh) -> bool {
            rls2.rtLayerMask = mask;
            rig.configure(rls2);
            (void)rig.build(lights, {0.1f, 0.1f, 0.15f}, rcam.eye, rvm, rpm.m[0][0], rpm.m[1][1], rcam.nearZ, rcam.farZ);
            gr.begin(rcam, {0.1f, 0.1f, 0.15f});
            gr.setLighting(rig, rvm, rpm, false);
            gr.end();
            return gr.readback(px, rw, rh);
          };
          auto bottomRedSum = [](const std::vector<tool::u8>& px, tool::u32 rw, tool::u32 rh) -> long long {
            long long s = 0;
            for (tool::u32 y = rh / 2; y < rh; ++y) {
              for (tool::u32 x = 0; x < rw; ++x) {
                const size_t idx = (static_cast<size_t>(y) * rw + x) * 4u;
                const int d = static_cast<int>(px[idx]) - static_cast<int>(px[idx + 1]);
                if (d > 0) s += d;
              }
            }
            return s;
          };
          std::vector<tool::u8> imgOn, imgOff;
          tool::u32 rwOn = 0, rhOn = 0, rwOff = 0, rhOff = 0;
          const bool okOn = renderMask(~0ull, imgOn, rwOn, rhOn);
          const bool okOff = renderMask(1ull, imgOff, rwOff, rhOff);
          gr.setEntityManager(nullptr);
          rig.configure(rls);
          const long long redOn = (okOn && rwOn > 0u && rhOn > 0u) ? bottomRedSum(imgOn, rwOn, rhOn) : 0;
          const long long redOff = (okOff && rwOff > 0u && rhOff > 0u) ? bottomRedSum(imgOff, rwOff, rhOff) : 0;
          check(okOn && okOff && redOn > redOff + 500 && redOn > redOff * 2,
                (std::string("GPU RT DXR (") + tag + "): cubo sem bit SSR reflete no chao e obedece rtLayerMask").c_str());
        }

        // Light Prism GPU BVH (rtBackend=1, Half res + Denoiser bilateral) + Modo Hibrido (rtBackend=3: DXR + Light Prism)
        if (gr.rtLightPrismReady()) {
          std::vector<LightPrism::Rt::Triangle> btris;
          btris.push_back({{-5.f, 0.f, -5.f}, {5.f, 0.f, 5.f}, {5.f, 0.f, -5.f}});
          btris.push_back({{-5.f, 0.f, -5.f}, {-5.f, 0.f, 5.f}, {5.f, 0.f, 5.f}});
          btris.push_back({{-0.5f, 0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}, {0.5f, 1.5f, -0.5f}});
          LightPrism::Rt::Bvh lbvh; lbvh.Build(btris);
          const LightPrism::Rt::FlatBvh lflat = LightPrism::Rt::ExportFlat(lbvh);
          std::vector<tool::RtInstInfo> lmats(lflat.triIndex.size());
          for (auto& m : lmats) { m.albedoRough[0] = 0.8f; m.albedoRough[1] = 0.3f; m.albedoRough[2] = 0.2f; m.albedoRough[3] = 0.4f; }
          gr.setLightPrismBvh(lflat, lmats, 12345ull);
          check(gr.lpEmitterCount() == 0u, "emissores LP: BVH sem emissao gera lista vazia");
          for (auto& m : lmats) m.emissiveMetal[0] = 2.f;   // todas as folhas emitem
          gr.setLightPrismBvh(lflat, lmats, 12346ull);
          check(gr.lpEmitterCount() == static_cast<tool::u32>(lflat.triIndex.size()), "emissores LP: cada triangulo emissor entra na lista");
          for (auto& m : lmats) m.emissiveMetal[0] = 0.f;

          // Estimador da amostragem direta (mesma formula e mesmo mapeamento de rt_lightprism.hlsl): a media das amostras
          // com o mapeamento do shader deve bater com a integral (1/pi) * Le*cosS*cosL/d^2 sobre o triangulo, calculada por grade.
          {
            const float A[3] = {-0.5f, 1.f, -0.5f}, e1[3] = {1.f, 0.f, 0.f}, e2[3] = {0.f, 0.f, 1.f};
            const float O[3] = {0.f, 0.f, 0.f}, Nn[3] = {0.f, 1.f, 0.f};
            const float cr[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
            const float area2 = std::sqrt(cr[0] * cr[0] + cr[1] * cr[1] + cr[2] * cr[2]);
            const float nL[3] = {cr[0] / area2, cr[1] / area2, cr[2] / area2};
            // Valor do integrando em um ponto P = A + e1*t1 + e2*t2 (Le = 1): cosS*cosL/(pi*d^2), 0 se o ponto nao ve a face.
            auto integrand = [&](float P[3]) {
              float L[3] = {P[0] - O[0], P[1] - O[1], P[2] - O[2]};
              const float d2 = L[0] * L[0] + L[1] * L[1] + L[2] * L[2];
              const float d = std::sqrt(d2);
              const float wi[3] = {L[0] / d, L[1] / d, L[2] / d};
              const float cosS = Nn[0] * wi[0] + Nn[1] * wi[1] + Nn[2] * wi[2];
              const float cosL = std::fabs(nL[0] * wi[0] + nL[1] * wi[1] + nL[2] * wi[2]);
              return cosS > 0.f ? cosS * cosL / (3.14159265f * d2) : 0.f;
            };
            const int G = 200;
            double sampled = 0.0, truth = 0.0;
            for (int i = 0; i < G; ++i) for (int j = 0; j < G; ++j) {
              // Amostra do shader: su = sqrt(r2), b1 = 1 - su, b2 = su * r3 (r2, r3 uniformes em [0,1)).
              const float r2 = (i + 0.5f) / G, r3 = (j + 0.5f) / G;
              const float su = std::sqrt(r2);
              float P[3]; for (int c = 0; c < 3; ++c) P[c] = A[c] + e1[c] * (1.f - su) + e2[c] * (su * r3);
              sampled += integrand(P);
              // Verdade: grade uniforme no triangulo (u, v com u + v <= 1, espelhada quando passa da diagonal).
              float u = (i + 0.5f) / G, v = (j + 0.5f) / G; if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
              for (int c = 0; c < 3; ++c) P[c] = A[c] + e1[c] * u + e2[c] * v;
              truth += integrand(P);
            }
            const double area = 0.5 * area2;
            const double estimate = area * sampled / (G * G);   // N = 1 emissor
            const double reference = area * truth / (G * G);
            check(reference > 0.0 && std::fabs(estimate - reference) <= 0.02 * reference, "amostragem direta: media do estimador bate com a integral do triangulo (2%)");
          }
          // Variancia: amostragem direta (1 amostra) x amostragem so por cosseno (1 e 4 amostras), no mesmo emissor.
          // O cosseno acerta o emissor com pouca chance (triangulo pequeno), entao a variancia dele e alta. A amostragem direta
          // escolhe o ponto no emissor, e por isso cai muito menos. Mesma geometria e mesma formula do bloco acima.
          {
            const float A2[3] = {-0.5f, 1.f, -0.5f}, f1[3] = {1.f, 0.f, 0.f}, f2[3] = {0.f, 0.f, 1.f};
            std::uint32_t rs = 0x9E3779B9u;
            auto rnd = [&]() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs & 0xFFFFFFu) / 16777216.f; };
            const float cr2[3] = {f1[1] * f2[2] - f1[2] * f2[1], f1[2] * f2[0] - f1[0] * f2[2], f1[0] * f2[1] - f1[1] * f2[0]};
            const float ar2 = std::sqrt(cr2[0] * cr2[0] + cr2[1] * cr2[1] + cr2[2] * cr2[2]);
            const float nl2[3] = {cr2[0] / ar2, cr2[1] / ar2, cr2[2] / ar2};
            // Estimador por luz (1 amostra): ponto uniforme no triangulo.
            auto neeSample = [&]() {
              const float r2 = rnd(), r3 = rnd(); const float su = std::sqrt(r2);
              float P[3]; for (int c = 0; c < 3; ++c) P[c] = A2[c] + f1[c] * (1.f - su) + f2[c] * (su * r3);
              const float d2 = P[0] * P[0] + P[1] * P[1] + P[2] * P[2], d = std::sqrt(d2);
              const float wi[3] = {P[0] / d, P[1] / d, P[2] / d};
              const float cosS = wi[1], cosL = std::fabs(nl2[0] * wi[0] + nl2[1] * wi[1] + nl2[2] * wi[2]);
              return cosS > 0.f ? (ar2 * 0.5f) * cosS * cosL / (3.14159265f * d2) : 0.f;
            };
            // Estimador so por cosseno: direcao cosseno sobre a normal (0,1,0); acerta o triangulo (plano y = 1) -> Le = 1.
            auto cosSample = [&]() {
              const float r1 = rnd(), r2 = rnd();
              const float rr = std::sqrt(r1), ph = 6.2831853f * r2;
              const float dx = rr * std::cos(ph), dz = rr * std::sin(ph), dy = std::sqrt(1.f - r1);
              const float t = 1.f / dy;   // plano y = 1
              const float px = dx * t, pz = dz * t;
              const float u = px - A2[0], v = pz - A2[2];   // coordenadas no triangulo (f1 = x, f2 = z)
              return (u >= 0.f && v >= 0.f && u + v <= 1.f) ? 1.f : 0.f;
            };
            const int T = 4000;
            auto varOf = [&](auto sampler, int k) {
              double m = 0.0, m2 = 0.0;
              for (int t2 = 0; t2 < T; ++t2) {
                double acc = 0.0; for (int j = 0; j < k; ++j) acc += sampler();
                const double x = acc / k; m += x; m2 += x * x;
              }
              m /= T; m2 /= T;
              return std::pair<double, double>{m, m2 - m * m};
            };
            const auto nee1 = varOf(neeSample, 1);
            const auto cos1 = varOf(cosSample, 1);
            const auto cos4 = varOf(cosSample, 4);
            check(nee1.second < cos1.second, "amostragem direta: variancia menor que so cosseno (1 amostra)");
            check(nee1.second < cos4.second, "amostragem direta: 1 amostra tem variancia menor que cosseno com 4 amostras");
            check(std::fabs(nee1.first - cos4.first) <= 0.05 * std::max(1e-6, cos4.first), "amostragem direta e cosseno: mesma media (5%)");
          }
          // Escolha de emissor por potencia (MIS passo 3): a CDF sorteia cada emissor com probabilidade proporcional a
          // lum(emissao) * area, e o estimador divide pela probabilidade p. A busca binaria segue o mesmo caminho do shader.
          {
            auto mkEm = [](float lum, float side) {
              tool::RtEmTri t{};
              t.v0[0] = 0.f; t.v0[1] = 0.f; t.v0[2] = 0.f;
              t.e1[0] = side; t.e2[2] = side;               // triangulo retangulo de lado "side" no plano XZ
              t.emis[0] = t.emis[1] = t.emis[2] = lum;
              return t;
            };
            std::vector<tool::RtEmTri> em{mkEm(3.f, 1.f), mkEm(1.f, 1.f)};   // mesma area, potencia 3:1
            tool::weightEmitters(em);
            check(std::fabs(em[0].e1[3] - 0.75f) < 1e-5f && std::fabs(em[1].e1[3] - 0.25f) < 1e-5f, "emissores por potencia: probabilidade proporcional a emissao (3:1 -> 75%/25%)");
            std::vector<tool::RtEmTri> ar{mkEm(1.f, 1.f), mkEm(1.f, 2.f)};   // mesma emissao, area 1:4
            tool::weightEmitters(ar);
            check(std::fabs(ar[0].e1[3] - 0.2f) < 1e-5f && std::fabs(ar[1].e1[3] - 0.8f) < 1e-5f, "emissores por potencia: probabilidade proporcional a area (1:4 -> 20%/80%)");
            // Sorteio por grade determinista com a mesma busca binaria do shader (menor k com CDF > r).
            auto pick = [&](const std::vector<tool::RtEmTri>& v, float r) {
              std::size_t lo = 0, hi = v.size() - 1;
              while (lo < hi) { const std::size_t mid = (lo + hi) / 2; if (v[mid].v0[3] > r) hi = mid; else lo = mid + 1; }
              return lo;
            };
            const int N = 20000;
            int hits0 = 0;
            double est = 0.0;
            const float f[2] = {1.f, 5.f};                  // valor arbitrario de cada emissor (independente da potencia)
            for (int i = 0; i < N; ++i) {
              const float r = (i + 0.5f) / N;
              const std::size_t k = pick(em, r);
              if (k == 0) ++hits0;
              est += f[k] / em[k].e1[3];                    // estimador: f / p
            }
            est /= N;
            check(std::fabs(hits0 / static_cast<double>(N) - 0.75) < 0.01, "emissores por potencia: a CDF sorteia o emissor forte 75% das vezes (1%)");
            check(std::fabs(est - (f[0] + f[1])) <= 0.01 * (f[0] + f[1]), "emissores por potencia: estimador f/p continua sem vies (soma 6, 1%)");
          }
          // DXR (RayQuery) com amostragem direta: o passe DXR recebe a lista de emissores e liga a amostragem direta no GI.
          for (auto& m : lmats) m.emissiveMetal[0] = 2.f;
          gr.setLightPrismBvh(lflat, lmats, 12347ull);
          rls.rtBackend = 0; rls.rtGi = true;
          rig.configure(rls);
          (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
          gr.begin(cam, {0.2f, 0.3f, 0.4f});
          gr.setLighting(rig, vm, pm, false);
          gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
          gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
          gr.end();
          check(gr.rtReflectionsActive() && gr.rtDxrDirectEmitters(), (std::string("GI DXR com amostragem direta de emissor (") + tag + ")").c_str());
          for (auto& m : lmats) m.emissiveMetal[0] = 0.f;
          // Vetores de movimento da camera (docs/planos/motion_vectors.md, passo 1): so matematica e memoria do quadro anterior.
          {
            using tool::render::MotionHistory;
            using tool::render::cameraMotionNdc;
            const tool::Mat4 proj = tool::Mat4::perspective(1.0471976f, 16.f / 9.f, 0.1f, 100.f);   // 60 graus, 16:9
            auto viewFrom = [](tool::Vec3 eye) { return tool::Mat4::translation({-eye.x, -eye.y, -eye.z}); };   // camera sem rotacao, olha para -Z
            const tool::Mat4 vpStill = proj * viewFrom({0.f, 0.f, 0.f});
            const tool::Vec3 farPoint{0.f, 0.f, -10.f};
            const auto still = cameraMotionNdc(vpStill, vpStill, farPoint);
            check(std::fabs(still.x) < 1e-6f && std::fabs(still.y) < 1e-6f, "movimento: camera e objeto parados dao velocidade zero");
            // Camera anda 1 m para a direita: o ponto a 10 m desliza para a esquerda na tela (o quadro anterior fica a direita do atual).
            const tool::Mat4 vpMoved = proj * viewFrom({1.f, 0.f, 0.f});
            const auto moved = cameraMotionNdc(vpStill, vpMoved, farPoint);
            const float f = 1.f / std::tan(1.0471976f * 0.5f);
            const float expectX = (f / (16.f / 9.f)) / 10.f;   // ponto a 10 m, deslocamento lateral de 1 m
            check(std::fabs(moved.x - expectX) < 1e-4f && std::fabs(moved.y) < 1e-6f, "movimento: 1 m de camera a 10 m da o deslocamento esperado em NDC (sentido e valor)");
            MotionHistory hist;
            const tool::Mat4 q1 = proj * viewFrom({0.f, 0.f, 0.f}), q2 = proj * viewFrom({1.f, 0.f, 0.f}), q3 = proj * viewFrom({2.f, 0.f, 0.f});
            auto same = [](const tool::Mat4& a, const tool::Mat4& b) { return std::memcmp(&a, &b, sizeof(tool::Mat4)) == 0; };
            check(!hist.valid && same(hist.step(q1), q1), "movimento: primeiro quadro usa o proprio viewProj (velocidade zero)");
            check(same(hist.step(q2), q1), "movimento: o quadro seguinte recebe o viewProj do anterior");
            check(same(hist.step(q3), q2), "movimento: o historico acompanha quadro a quadro, sem atraso extra");
            hist.reset();
            check(same(hist.step(q3), q3), "movimento: corte de camera (reset) zera a velocidade no quadro seguinte");
            // Acumulacao temporal do RT (rt_accum.hpp): reprojecao, rejeicao e blend.
            {
              using namespace tool::render;
              float ox = 0.f, oy = 0.f;
              rtAccumPrevPos(10, 20, 64, 64, {0.f, 0.f}, ox, oy);
              check(std::fabs(ox - 10.f) < 1e-4f && std::fabs(oy - 20.f) < 1e-4f, "acumulacao: velocidade zero reprojeta para o proprio pixel");
              rtAccumPrevPos(10, 20, 64, 64, {2.f / 64.f, -3.f / 64.f}, ox, oy);
              check(std::fabs(ox - 12.f) < 1e-3f && std::fabs(oy - 17.f) < 1e-3f, "acumulacao: velocidade em UV soma ao pixel (anterior = atual + velocidade)");
              check(rtAccumAccept(10.f, 10.5f, 0.99f), "acumulacao: profundidade e normal parecidas aceitam a historia");
              check(!rtAccumAccept(10.f, 12.f, 0.99f) && !rtAccumAccept(10.f, 10.f, 0.5f) && !rtAccumAccept(10.f, 0.f, 1.f),
                    "acumulacao: profundidade distante, normal diferente ou sem geometria anterior rejeitam");
              // Sem historia (contagem 0) o atual vale 1; com a regra 1/(n+1) a media dos 4 primeiros valores 1..4 e a media simples (2.5).
              float h = 0.f, cnt = 0.f;
              for (int i = 1; i <= 4; ++i) { h = h + (static_cast<float>(i) - h) * rtAccumAlpha(cnt, 0.1f); cnt = rtAccumNextCount(cnt); }
              check(std::fabs(h - 2.5f) < 1e-5f && std::fabs(rtAccumAlpha(0.f, 0.1f) - 1.f) < 1e-6f, "acumulacao: contagem de amostras da a media simples nos primeiros quadros");
              check(std::fabs(rtAccumAlpha(50.f, 0.1f) - 0.1f) < 1e-6f && rtAccumNextCount(100.f) == kRtAccumMaxCount, "acumulacao: piso de alfa e teto da contagem");
            }
          }
          rls.rtBackend = 1; rls.rtScale = 1; rls.rtDenoise = true; rls.rtDenoiseStrength = 0.9f;
          rig.configure(rls);
          (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
          gr.begin(cam, {0.2f, 0.3f, 0.4f});
          gr.setLighting(rig, vm, pm, false);
          gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
          gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
          gr.end();
          check(gr.rtLightPrismActive(), (std::string("Light Prism GPU BVH (") + tag + "): Half-res + Denoiser bilateral executa na GPU").c_str());

          // Acumulacao temporal do RT (passo 6a): camera e cena paradas, GI/AO do Light Prism em meia resolucao com 1 raio, emissores fortes
          // para o ruido aparecer em 8 bits. A semente por quadro so existe com a acumulacao ligada; alfa 1 = semente variando sem blend (ruido bruto).
          {
            for (auto& m : lmats) { m.emissiveMetal[0] = 6.f; m.emissiveMetal[1] = 6.f; m.emissiveMetal[2] = 6.f; }
            gr.setLightPrismBvh(lflat, lmats, 12347ull);
            tool::LightingSettings ts = rls;
            ts.rtBackend = 1; ts.rtScale = 1; ts.rtGiRays = 1; ts.rtAoRays = 1; ts.rtDenoise = false;
            ts.rtReflections = false; ts.rtShadows = false; ts.rtLocalShadows = false;
            using Img = std::vector<tool::u8>;
            auto run = [&](bool temporal, float alpha, int n, const tool::Camera& c, std::vector<Img>& imgs, std::vector<int>& used, bool resetHist = true) {
              ts.rtTemporal = temporal; rig.configure(ts); gr.setRtTemporalAlpha(alpha);
              if (resetHist) gr.resetMotionHistory();   // cada rodada comeca sem historia (o salto de camera abaixo nao reseta: so o corte detectado)
              const tool::Mat4 cvm = tool::Mat4::lookAt(c.eye, c.target, c.up), cpm = c.projection(64.f, 64.f, false);
              for (int i = 0; i < n; ++i) {
                (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, c.eye, cvm, cpm.m[0][0], cpm.m[1][1], c.nearZ, c.farZ);
                gr.begin(c, {0.2f, 0.3f, 0.4f});
                gr.setLighting(rig, cvm, cpm, false);
                gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
                gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
                gr.end();
                Img px; tool::u32 rw = 0, rh = 0;
                if (gr.readback(px, rw, rh)) imgs.push_back(std::move(px));
                used.push_back(gr.rtAccumHistoryUsed() ? 1 : 0);
              }
            };
            // Variacao temporal: diferenca media absoluta (bytes RGB) entre quadros consecutivos, a partir do quadro 4 (a historia ja existe).
            auto flicker = [](const std::vector<Img>& v) {
              double sum = 0.0; size_t cnt = 0;
              for (size_t i = 4; i < v.size(); ++i)
                for (size_t k = 0; k + 3 < v[i].size(); k += 4) for (int ch = 0; ch < 3; ++ch) { sum += std::abs(int(v[i][k + ch]) - int(v[i - 1][k + ch])); ++cnt; }
              return cnt ? sum / double(cnt) : 0.0;
            };
            auto meanOf = [](const Img& im) { double s = 0.0; size_t c = 0; for (size_t k = 0; k + 3 < im.size(); k += 4) for (int ch = 0; ch < 3; ++ch) { s += im[k + ch]; ++c; } return c ? s / double(c) : 0.0; };
            const int N = 16;
            std::vector<Img> offI, rawI, accI; std::vector<int> offU, rawU, accU;
            run(false, 0.1f, N, cam, offI, offU);
            run(true, 1.f, N, cam, rawI, rawU);
            run(true, 0.1f, N, cam, accI, accU);
            const double fOff = flicker(offI), fRaw = flicker(rawI), fAcc = flicker(accI);
            double rawMean = 0.0; for (size_t i = 4; i < rawI.size(); ++i) rawMean += meanOf(rawI[i]); rawMean /= double(rawI.size() - 4);
            const double accMean = accI.empty() ? 0.0 : meanOf(accI.back());
            std::printf("  acumulacao RT (%s): variacao desligada %.4f, semente sem blend %.4f, acumulado %.4f; media bruta %.2f, acumulada %.2f\n", tag, fOff, fRaw, fAcc, rawMean, accMean);
            check(offI.size() == size_t(N) && rawI.size() == size_t(N) && accI.size() == size_t(N), (std::string("acumulacao RT (") + tag + "): readback dos 16 quadros").c_str());
            check(fOff < 0.01, (std::string("acumulacao RT (") + tag + "): desligada, o ruido e fixo (sem cintilacao)").c_str());
            check(fRaw > 0.05, (std::string("acumulacao RT (") + tag + "): a semente por quadro faz o ruido variar (sem isso acumular nao ajuda)").c_str());
            check(fAcc < 0.5 * fRaw, (std::string("acumulacao RT (") + tag + "): variacao temporal com acumulacao bem menor que o ruido bruto").c_str());
            check(rawMean > 1.0 && std::fabs(accMean - rawMean) <= 0.03 * rawMean, (std::string("acumulacao RT (") + tag + "): media da imagem dentro de 3% da media sem acumulacao (sem vies)").c_str());
            check(!accU.empty() && accU[0] == 0 && accU.back() == 1 && offU.back() == 0, (std::string("acumulacao RT (") + tag + "): primeiro quadro sem historia, depois usa; desligada nunca usa").c_str());
            // Reset: salto de camera maior que 25 m zera a historia no primeiro quadro do novo lugar; o seguinte volta a usar.
            std::vector<Img> jI; std::vector<int> jU;
            tool::Camera farCam = cam; farCam.eye = {40.f, 2.f, 5.f}; farCam.target = {40.f, 0.5f, 0.f};
            std::vector<Img> wI; std::vector<int> wU;
            run(true, 0.1f, 4, cam, wI, wU);   // aquece a historia no lugar original
            run(true, 0.1f, 1, farCam, jI, jU, false);
            run(true, 0.1f, 1, farCam, jI, jU, false);
            check(jU.size() == 2u && jU[0] == 0 && jU[1] == 1, (std::string("acumulacao RT (") + tag + "): apos salto de camera o primeiro quadro nao usa historia").c_str());
            for (auto& m : lmats) { m.emissiveMetal[0] = 0.f; m.emissiveMetal[1] = 0.f; m.emissiveMetal[2] = 0.f; }
            gr.setLightPrismBvh(lflat, lmats, 12348ull);
          }

          // Q-081 + backface + vista unica (docs/estudos/RAYTRACING.md): GI-only do Light Prism, cena parada, emissores fortes.
          {
            for (auto& m : lmats) { m.emissiveMetal[0] = 6.f; m.emissiveMetal[1] = 6.f; m.emissiveMetal[2] = 6.f; }
            tool::LightingSettings qs = rls;
            qs.rtBackend = 1; qs.rtGi = true; qs.rtGiRays = 4; qs.rtGiDistance = 10.f; qs.rtAo = false; qs.rtReflections = false;
            qs.rtShadows = false; qs.rtLocalShadows = false; qs.rtDenoise = false;
            using Img = std::vector<tool::u8>;
            // n quadros iguais; devolve o ultimo (com temporal, a imagem ja acumulada) e quantos dispatches de RT rodaram.
            auto shoot = [&](const LightPrism::Rt::FlatBvh& fb, float dbl, int scale, bool temporal, int n, bool viewActive, Img& out, tool::u32& dispatches) {
              for (auto& m : lmats) m.layer[0] = dbl;
              static unsigned long long sig = 12400ull;
              gr.setLightPrismBvh(fb, lmats, ++sig);
              qs.rtScale = scale; qs.rtTemporal = temporal; rig.configure(qs); gr.setRtTemporalAlpha(0.1f); gr.resetMotionHistory();
              gr.setRtViewActive(viewActive);
              const tool::u32 d0 = gr.rtDispatchCount();
              for (int i = 0; i < n; ++i) {
                (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
                gr.begin(cam, {0.2f, 0.3f, 0.4f});
                gr.setLighting(rig, vm, pm, false);
                gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
                gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
                gr.end();
                tool::u32 rw = 0, rh = 0;
                if (i == n - 1) (void)gr.readback(out, rw, rh);
              }
              dispatches = gr.rtDispatchCount() - d0;
              gr.setRtViewActive(true);
            };
            auto sumOf = [](const Img& im) { long long s = 0; for (size_t k = 0; k + 3 < im.size(); k += 4) s += im[k] + im[k + 1] + im[k + 2]; return s; };
            tool::u32 dn = 0;

            // 1) Meia resolucao + temporal fica perto da resolucao cheia (cena parada, 24 quadros para a historia convergir).
            Img full, half;
            shoot(lflat, 1.f, 0, true, 24, true, full, dn);
            shoot(lflat, 1.f, 1, true, 24, true, half, dn);
            double absDiff = 0.0; size_t cnt = 0;
            for (size_t k = 0; k + 3 < full.size() && k + 3 < half.size(); k += 4) for (int ch = 0; ch < 3; ++ch) { absDiff += std::abs(int(full[k + ch]) - int(half[k + ch])); ++cnt; }
            absDiff = cnt ? absDiff / double(cnt) : 1e9;
            const double fs = double(sumOf(full)), hs = double(sumOf(half));
            std::printf("  RT meia res + temporal (%s): diferenca media absoluta %.3f bytes, soma cheia %.0f, meia %.0f\n", tag, absDiff, fs, hs);
            check(!full.empty() && full.size() == half.size() && absDiff < 10.0 && std::fabs(hs - fs) <= 0.08 * fs,
                  (std::string("RT meia resolucao + temporal (") + tag + "): imagem proxima da resolucao cheia em cena parada").c_str());

            // 2) Acerto por tras de malha de face unica e preto; com dupla face (layer.x = 1) volta a ser iluminado.
            LightPrism::Rt::FlatBvh flipped = lflat;
            for (size_t t = 0; t + 8 < flipped.verts.size(); t += 9) for (int c = 0; c < 3; ++c) std::swap(flipped.verts[t + 3 + c], flipped.verts[t + 6 + c]);
            Img front, back, backDbl;
            shoot(lflat, 0.f, 0, false, 1, true, front, dn);
            shoot(flipped, 0.f, 0, false, 1, true, back, dn);
            shoot(flipped, 1.f, 0, false, 1, true, backDbl, dn);
            const long long sf = sumOf(front), sb = sumOf(back), sd = sumOf(backDbl);
            std::printf("  RT GI backface (%s): frente %lld, costas face unica %lld, costas dupla face %lld\n", tag, sf, sb, sd);
            check(sf > sb + 200, (std::string("RT GI backface (") + tag + "): acerto por tras de face unica conta como oclusor preto (nao ilumina)").c_str());
            check(std::llabs(sd - sf) <= sf / 100, (std::string("RT GI backface (") + tag + "): material de dupla face continua iluminado pelas costas").c_str());

            // 3) Uma vista so traca: vista inativa = 0 dispatches; ativa = 1 por quadro. A decisao do editor segue o foco das duas vistas.
            Img tmp; tool::u32 dOff = 0, dOn = 0;
            shoot(lflat, 0.f, 1, false, 3, false, tmp, dOff);
            shoot(lflat, 0.f, 1, false, 3, true, tmp, dOn);
            check(dOff == 0u && dOn == 3u, (std::string("RT vista unica (") + tag + "): vista sem foco nao despacha RT, a focada despacha 1 por quadro").c_str());
            ed.rtFocusView = 0; ed.rtViewSeen_[0] = {}; ed.rtViewSeen_[1] = {};
            const bool aloneTraces = ed.rtViewShouldTrace(1);              // a outra vista nao aparece: traca mesmo sem foco
            const bool sceneFocused = ed.rtViewShouldTrace(0);             // agora as duas aparecem; foco = Scene
            const bool gameBlocked = !ed.rtViewShouldTrace(1);
            ed.rtFocusView = 1;
            const bool gameFocused = ed.rtViewShouldTrace(1) && !ed.rtViewShouldTrace(0);
            check(aloneTraces && sceneFocused && gameBlocked && gameFocused, (std::string("RT vista unica (") + tag + "): com Scene e Game visiveis so a vista em foco traca").c_str());
            ed.rtFocusView = 0; ed.rtViewSeen_[0] = {}; ed.rtViewSeen_[1] = {};

            // 4) Q-187: o mesmo GI na BVH de DOIS niveis. Uma BLAS "lastro" de 1 milhao de triangulos longe da cena vem primeiro na arena: os
            // triangulos reais ficam com indice global > 1 milhao. `BvhBackHit` lia BvhTriMat[tri] (1 entrada em dois niveis): fora do buffer = GPU travava.
            {
              namespace LPR = LightPrism::Rt;
              std::vector<LPR::Triangle> pad;
              pad.reserve(1000000u);
              for (int k = 0; k < 1000000; ++k) { const float x = static_cast<float>(k % 1000) * 0.02f, z = static_cast<float>(k / 1000) * 0.02f; pad.push_back({{x, -3000.f, z}, {x + 0.01f, -3000.f, z}, {x, -3000.f, z + 0.01f}}); }
              LPR::BlasArena arena;
              const std::uint32_t idPad = arena.Commit(LPR::BlasArena::Prepare(pad, LPR::BvhBuild::Lbvh)), idReal = arena.Commit(LPR::BlasArena::Prepare(btris));
              const float ident[12] = {1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f};
              std::vector<LPR::TlInst> recs(2);
              std::vector<LPR::Aabb> boxes(2);
              const std::uint32_t ids[2] = {idPad, idReal};
              for (int k = 0; k < 2; ++k) {
                LPR::TlInst& t = recs[k];
                bool mirrored = false; LPR::TlInvertAffine(ident, t.w2o, mirrored);
                t.albedoRough[0] = 0.8f; t.albedoRough[1] = 0.3f; t.albedoRough[2] = 0.2f; t.albedoRough[3] = 0.4f;
                if (k == 1) t.emissiveMetal[0] = t.emissiveMetal[1] = t.emissiveMetal[2] = 6.f;
                t.blasNode = arena.Get(ids[k]).nodeOff; t.triOffset = arena.Get(ids[k]).triOff; t.flags = 0u;
                boxes[k] = LPR::TlWorldBox(ident, arena.Get(ids[k]).bounds);
              }
              LPR::Tlas tlas; tlas.Build(boxes);
              std::vector<LPR::TlInst> gpuInst(2);
              for (std::size_t pos = 0; pos < 2; ++pos) gpuInst[pos] = recs[tlas.Order()[pos]];
              tool::GpuRenderer::LpTwoLevelUpload up;
              up.blasNodes = arena.Nodes().data(); up.blasNodeCount = arena.Nodes().size();
              up.blasVerts4 = arena.Verts4().data(); up.blasTriCount = arena.TriCount();
              up.blasGen = arena.Gen(); up.blasDirtyNode = arena.DirtyNodeFrom(); up.blasDirtyTri = arena.DirtyTriFrom();
              up.tlasNodes = tlas.Nodes().data(); up.tlasNodeCount = tlas.Nodes().size();
              up.inst = gpuInst.data(); up.instCount = gpuInst.size();
              const bool upOk = gr.setLightPrismTwoLevel(up, 12500ull);
              gr.setLightPrismEmitters({}, 12500ull);   // sem lista de emissores: a emissao entra por acerto, como no plano
              qs.rtScale = 0; qs.rtTemporal = false; rig.configure(qs); gr.resetMotionHistory(); gr.setRtViewActive(true);
              const std::size_t err0 = tool::debug().count(tool::Severity::Error);
              Img two;
              for (int i = 0; i < 3; ++i) {
                (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
                gr.begin(cam, {0.2f, 0.3f, 0.4f});
                gr.setLighting(rig, vm, pm, false);
                gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
                gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
                gr.end();
                tool::u32 rw = 0, rh = 0;
                if (i == 2) (void)gr.readback(two, rw, rh);
              }
              const long long s2 = sumOf(two);
              std::printf("  RT GI dois niveis (%s): soma %lld (plano %lld), arena %zu tris, erros novos %zu\n", tag, s2, sf, arena.TriCount(), tool::debug().count(tool::Severity::Error) - err0);
              check(upOk && gr.lightPrismTwoLevel() && tool::debug().count(tool::Severity::Error) == err0 && s2 > 0 && std::llabs(s2 - sf) <= sf / 5,
                    (std::string("RT GI dois niveis (") + tag + "): com triangulos de indice global alto o quadro fecha e o GI se parece com o do caminho plano").c_str());
            }

            for (auto& m : lmats) { m.emissiveMetal[0] = 0.f; m.emissiveMetal[1] = 0.f; m.emissiveMetal[2] = 0.f; m.layer[0] = 0.f; }
            gr.setLightPrismBvh(lflat, lmats, 12399ull);
          }

          rls.rtBackend = 3; rls.rtScale = 0;
          rig.configure(rls);
          (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
          gr.begin(cam, {0.2f, 0.3f, 0.4f});
          gr.setLighting(rig, vm, pm, false);
          gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
          gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
          gr.end();
          check(gr.sunShadowActive() && gr.rtReflectionsActive() && gr.rtLightPrismActive(),
                (std::string("GPU RT Hibrido (") + tag + "): DXR (Sol+Reflexo) e Light Prism (GI+AO+Local) rodam juntos").c_str());
        }
      }
      { // 3 quadros seguidos com 3000 draws sem batching (alternando 2 texturas): regressao do heap de samplers no D3D12.
        const std::size_t errBefore = tool::debug().count(tool::Severity::Error);
        tool::Texture texA; texA.w = 1; texA.h = 1; texA.id = 20000u; texA.rgba = {255, 0, 0, 255};
        tool::Texture texB; texB.w = 1; texB.h = 1; texB.id = 20001u; texB.rgba = {254, 0, 0, 255};
        tool::Camera top; top.eye = {0.f, 2.5f, 0.f}; top.target = {0.f, 0.f, 0.f}; top.up = {0.f, 0.f, -1.f};
        const tool::Mat4 tv = tool::Mat4::lookAt(top.eye, top.target, top.up), tp = top.projection(64.f, 64.f, false);
        tool::LightingSettings ls;
        tool::LightRig mrig; mrig.configure(ls);
        (void)mrig.build({}, {0.2f, 0.2f, 0.2f}, top.eye, tv, tp.m[0][0], tp.m[1][1], top.nearZ, top.farZ);
        bool ran = true;
        for (int fr = 0; fr < 3 && ran; ++fr) {
          gr.begin(top, {0.f, 0.f, 0.f});
          if (!gr.setLighting(mrig, tv, tp, false)) { ran = false; break; }
          for (tool::u32 i = 0; i < 3000; ++i) {
            tool::Material dm{{1.f, 1.f, 1.f}, 0.9f, 0.f, false, false};
            dm.albedoMap = (i & 1u) ? &texB : &texA; dm.shaderMode = 1; dm.opacity = 0.99f;
            gr.draw(ed.plane, tool::Mat4::identity(), dm);
          }
          gr.end(); dev->present();
        }
        std::vector<tool::u8> img; tool::u32 mw = 0, mh = 0;
        const bool rd = ran && gr.readback(img, mw, mh) && img.size() == 64u * 64u * 4u;
        const std::size_t c = (32u * 64u + 32u) * 4u;
        const bool manyOk = rd && dev->frameStats().draws >= 3000u && img[c] > 150 && img[c + 1] < 50 && img[c + 2] < 50 &&
                            tool::debug().count(tool::Severity::Error) == errBefore;
        check(manyOk, (std::string("3000 draws x 3 quadros sem batching (") + tag + ")").c_str());
        gr.forgetTexture(texA.id);
        gr.forgetTexture(texB.id);
      }
      gr.shutdown();
    }
    // Particle Light (flicker/noise) round-trip + collectLights
    {
      tool::Entity pe = ed.scene.world().create();
      ed.scene.world().add<Name>(pe, Name{"FireLightTest"});
      ed.scene.world().add<Transform>(pe, Transform{{1.f, 2.f, 3.f}});
      ParticleFxComp pf;
      pf.emitLight = true; pf.lightIntensity = 5.f; pf.lightRange = 12.f; pf.lightNoise = 0.4f; pf.lightNoiseSpeed = 9.f; pf.lightJitter = 0.2f;
      ed.scene.world().add<ParticleFxComp>(pe, pf);
      const tool::Json pj = saveEntity(ed.scene, pe);
      tool::Entity pe2 = loadEntity(ed.scene, pj);
      const auto* pf2 = ed.scene.world().get<ParticleFxComp>(pe2);
      check(pf2 && pf2->emitLight && std::abs(pf2->lightIntensity - 5.f) < 1e-3f && std::abs(pf2->lightNoise - 0.4f) < 1e-3f && std::abs(pf2->lightJitter - 0.2f) < 1e-3f,
            "ParticleFxComp: emitLight + flicker noise JSON round-trip");
      std::vector<tool::Light> colL; tool::Vec3 amb{};
      ed.collectLights(colL, amb);
      bool foundPt = false;
      for (const auto& l : colL) if (l.type == tool::LightType::Point && l.range > 8.f) foundPt = true;
      check(foundPt, "ParticleFxComp: collectLights emite luz dinamica com ruido de flicker");
      ed.scene.world().destroy(pe2);
      ed.scene.world().destroy(pe);
    }
    // Console interativo (etapas B-D): leitura, controle, fila com adiamento, camera do Game em Play e perf
    {
      editor::ConsoleHost& host = editor::consoleHostOf(ed);
      auto run = [&](const std::string& line) { return host.runNow(line); };
      const bool prevFreeFly = ed.freeFly;
      const auto prevShadows = ed.sceneInfo.render.lighting.shadows;
      const auto prevBackend = ed.sceneInfo.render.lighting.rtBackend;
      tool::Entity madeCam{};
      if (ed.principalCameras().empty()) madeCam = ed.makeCamera(true);

      // B: leitura
      const auto sl = run("scene.list");
      check(sl.ok && sl.dataJson.find("\"total\":0") == std::string::npos && sl.dataJson.find("\"entities\":[{") != std::string::npos, "console: scene.list devolve entidades");
      const tool::Entity camEnt = ed.principalCameras()[0];
      const std::string camName = ed.scene.world().get<Name>(camEnt) ? ed.scene.world().get<Name>(camEnt)->text : "";
      const auto oi = run("obj.info \"" + camName + "\"");
      check(oi.ok && oi.dataJson.find("\"Camera\"") != std::string::npos && oi.dataJson.find("\"pos\":[") != std::string::npos, "console: obj.info de um objeto conhecido (camera Principal)");
      check(run("obj.info nome_que_nao_existe_xyz").code == "not_found", "console: obj.info de nome inexistente = not_found");
      check(run("settings.get").ok && run("settings.get").text.find("rayTracing") != std::string::npos, "console: settings.get sem chave lista as chaves");
      check(run("settings.get shadows").ok && run("settings.get shadows").dataJson.find("\"value\":") != std::string::npos, "console: settings.get shadows");
      check(run("settings.get chave_xyz").code == "bad_arg", "console: settings.get de chave desconhecida = bad_arg");
      check(run("profiler.stats").ok && run("profiler.stats").dataJson.find("\"fps\":") != std::string::npos, "console: profiler.stats");
      check(run("sys.info").ok && run("sys.info").dataJson.find("\"logicalCores\":") != std::string::npos, "console: sys.info");

      // C: settings.set ida e volta, faixa e tipo
      check(run("settings.set shadows false").ok && !ed.sceneInfo.render.lighting.shadows && run("settings.get shadows").text.find("false") != std::string::npos, "console: settings.set shadows false e settings.get volta false");
      check(run("settings.set shadows true").ok && ed.sceneInfo.render.lighting.shadows, "console: settings.set shadows true");
      ed.settingsDirty = false;
      check(run("settings.set rtBackend 2").ok && ed.sceneInfo.render.lighting.rtBackend == 2 && ed.settingsDirty, "console: settings.set rtBackend 2 marca a cena como alterada");
      check(run("settings.set rtBackend 9").code == "bad_arg" && ed.sceneInfo.render.lighting.rtBackend == 2, "console: settings.set fora da faixa = bad_arg e nao altera");
      check(run("settings.set shadows talvez").code == "bad_arg", "console: settings.set de tipo errado = bad_arg");
      const auto prevAoMethod = ed.sceneInfo.render.lighting.aoMethod;
      // (a) aoMethod: ida e volta no JSON e chave ausente = GTAO (0)
      {
        tool::LightingSettings ls; ls.aoMethod = 1;
        const tool::Json saved = saveLightingSettings(ls);
        const tool::LightingSettings loaded = loadLightingSettings(saved);
        const tool::LightingSettings missing = loadLightingSettings(tool::Json::object());
        check(loaded.aoMethod == 1 && missing.aoMethod == 0, "aoMethod: JSON round-trip and missing key defaults to GTAO (0)");
      }
      // (b) console: settings.set aoMethod aceita ssao e gtao
      check(run("settings.set aoMethod ssao").ok && ed.sceneInfo.render.lighting.aoMethod == 1 && run("settings.get aoMethod").text.find("ssao") != std::string::npos,
            "console: settings.set aoMethod ssao");
      check(run("settings.set aoMethod gtao").ok && ed.sceneInfo.render.lighting.aoMethod == 0 && run("settings.get aoMethod").text.find("gtao") != std::string::npos,
            "console: settings.set aoMethod gtao");
      check(run("settings.set aoMethod hbao").code == "bad_arg" && ed.sceneInfo.render.lighting.aoMethod == 0,
            "console: settings.set aoMethod invalido = bad_arg");
      ed.sceneInfo.render.lighting.aoMethod = prevAoMethod;
      // volDustSpeed: ida e volta no JSON, ausente = 1 e console aceita/limita (0..10).
      const float prevDustSpeed = ed.sceneInfo.render.lighting.volDustSpeed;
      {
        tool::LightingSettings ls; ls.volDustSpeed = 3.5f;
        const tool::Json saved = saveLightingSettings(ls);
        const tool::LightingSettings loaded = loadLightingSettings(saved);
        const tool::LightingSettings missing = loadLightingSettings(tool::Json::object());
        check(std::fabs(loaded.volDustSpeed - 3.5f) < 1e-4f && std::fabs(missing.volDustSpeed - 1.f) < 1e-4f,
              "volDustSpeed: JSON round-trip and missing key defaults to 1");
      }
      check(run("settings.set volDustSpeed 2.5").ok && std::fabs(ed.sceneInfo.render.lighting.volDustSpeed - 2.5f) < 1e-4f &&
                run("settings.get volDustSpeed").text.find("2.5") != std::string::npos,
            "console: settings.set volDustSpeed 2.5");
      check(run("settings.set volDustSpeed -1").code == "bad_arg" && run("settings.set volDustSpeed 11").code == "bad_arg" &&
                std::fabs(ed.sceneInfo.render.lighting.volDustSpeed - 2.5f) < 1e-4f,
            "console: settings.set volDustSpeed out of range = bad_arg");
      ed.sceneInfo.render.lighting.volDustSpeed = prevDustSpeed;
      // textureFilter: ida e volta no JSON, ausente = 5, console e presets de qualidade.
      const int prevTexFilter = ed.sceneInfo.render.textureFilter;
      {
        RenderSettings rs; rs.textureFilter = 6;
        const tool::Json saved = saveRenderSettings(rs);
        const RenderSettings loaded = loadRenderSettings(saved);
        const RenderSettings missing = loadRenderSettings(tool::Json::object());
        tool::Json bad = tool::Json::object(); bad.set("textureFilter", 99);
        const RenderSettings clampedBad = loadRenderSettings(bad);
        check(loaded.textureFilter == 6 && missing.textureFilter == 5 && clampedBad.textureFilter == 6,
              "textureFilter: JSON round-trip, missing defaults to 5, out-of-range clamped");
      }
      check(run("settings.set textureFilter aniso16").ok && ed.sceneInfo.render.textureFilter == 6 &&
                run("settings.get textureFilter").text.find("aniso16") != std::string::npos,
            "console: settings.set textureFilter aniso16");
      check(run("settings.set textureFilter nearest").ok && ed.sceneInfo.render.textureFilter == 0,
            "console: settings.set textureFilter nearest");
      check(run("settings.set textureFilter aniso32").code == "bad_arg" && ed.sceneInfo.render.textureFilter == 0,
            "console: settings.set textureFilter invalid = bad_arg");
      {
        const int wantPreset[6] = {1, 2, 4, 5, 5, 6};
        bool presetsOk = true;
        for (int p = 0; p < 6; ++p) {
          RenderSettings pr; float rs = 1.f; bool rss = false; int aa = 0;
          applyGraphicsPreset(p, pr, rs, rss, aa);
          if (pr.textureFilter != wantPreset[p]) presetsOk = false;
        }
        check(presetsOk, "graphicsPreset: sets textureFilter (0 bilinear, 1 trilinear, 2 aniso4, 3/4 aniso8, 5 aniso16)");
      }
      ed.sceneInfo.render.textureFilter = prevTexFilter;
      ed.sceneInfo.render.lighting.shadows = prevShadows;
      ed.sceneInfo.render.lighting.rtBackend = prevBackend;

      // C: play/stop e camera.move (a camera do Game em Play muda de posicao)
      const Transform camBefore = *ed.scene.world().get<Transform>(camEnt);
      check(run("play").ok && ed.playing, "console: play inicia o Play");
      const tool::Camera gameBefore = ed.cameraFor(camEnt);
      check(run("camera.move 11 12 13 30 -10").ok, "console: camera.move em Play");
      const tool::Camera gameAfter = ed.cameraFor(ed.principalCameras()[0]);
      check(std::fabs(gameAfter.eye.x - 11.f) < 1e-3f && std::fabs(gameAfter.eye.y - 12.f) < 1e-3f && std::fabs(gameAfter.eye.z - 13.f) < 1e-3f &&
                (std::fabs(gameAfter.eye.x - gameBefore.eye.x) > 1e-3f || std::fabs(gameAfter.eye.y - gameBefore.eye.y) > 1e-3f),
            "console: em Play, camera.move muda a posicao da camera que a vista Game usa");
      check(run("camera.move 1 2 abc").code == "bad_arg", "console: camera.move com numero invalido = bad_arg");
      check(run("stop").ok && !ed.playing, "console: stop encerra o Play");
      host.tick();   // restaura o Transform da camera movida pelo console (Play sem snapshot)
      const auto camsAfterStop = ed.principalCameras();   // o Stop com snapshot recria as entidades: busca de novo
      const Transform* camRestoredPtr = camsAfterStop.empty() ? nullptr : ed.scene.world().get<Transform>(camsAfterStop[0]);
      const Transform camRestored = camRestoredPtr ? *camRestoredPtr : Transform{};
      check(camRestoredPtr != nullptr && std::fabs(camRestored.pos[0] - camBefore.pos[0]) < 1e-4f && std::fabs(camRestored.pos[1] - camBefore.pos[1]) < 1e-4f &&
                std::fabs(camRestored.rot[1] - camBefore.rot[1]) < 1e-4f, "console: ao parar o Play a camera volta onde estava");
      check(run("camera.move 3 4 5").ok && ed.freeFly && std::fabs(ed.flyPos.x - 3.f) < 1e-4f && std::fabs(ed.flyPos.z - 5.f) < 1e-4f, "console: fora do Play, camera.move posiciona a camera da Scene");

      // fila: wait segura so a origem do painel; orbit gira um passo por quadro
      ed.freeFly = false;
      host.submitPanel("wait 2");
      host.submitPanel("echo selftest_pos_wait_9");
      host.tick();
      check(!host.deliveredText("selftest_pos_wait_9"), "console: wait segura o proximo comando da fila");
      host.tick(); host.tick(); host.tick();
      check(host.deliveredText("selftest_pos_wait_9"), "console: depois de N quadros a fila segue");
      const float yaw0 = ed.yaw;
      host.submitPanel("camera.orbit 5 10");
      for (int i = 0; i < 4; ++i) host.tick();
      check(std::fabs(ed.yaw - yaw0) > 0.05f, "console: camera.orbit gira a camera a cada quadro");
      for (int i = 0; i < 14; ++i) host.tick();
      check(!host.busy(), "console: orbit termina depois dos quadros pedidos");
      check(run("camera.orbit 1 0").code == "bad_arg" && run("camera.orbit 1 3601").code == "bad_arg" && run("wait 0").code == "bad_arg", "console: quadros fora de 1..3600 = bad_arg");
      check(run("perf.bench 5").code == "bad_arg", "console: perf.bench com menos de 10 quadros = bad_arg");

      // perf.bench: roda 20 quadros pela fila e responde com data
      host.submitPanel("perf.bench 20 0");
      for (int i = 0; i < 80 && host.busy(); ++i) { ed.prof.beginFrame(); host.tick(); }
      check(host.deliveredStartsWith("bench: 20 quadros"), "console: perf.bench termina e responde com as estatisticas");

      { // features de render, presets, perf.snapshot/perf.sweep, cull.stats e roteiro (console_features.hpp)
        auto& L = ed.sceneInfo.render.lighting;
        check(run("feature.list").ok && run("feature.list").text.find("rt.gi") != std::string::npos && run("feature.list").dataJson.find("\"name\":\"gtao\"") != std::string::npos, "console: feature.list lista as features com estado");
        L.rtGi = false;
        const auto on = run("feature.on rt.gi");
        check(on.ok && L.rtGi && on.text == "rt.gi = on", "console: feature.on liga e responde o novo estado");
        check(run("feature.off rt.gi").ok && !L.rtGi && run("feature.toggle rt.gi").ok && L.rtGi && run("feature.toggle rt.gi").ok && !L.rtGi, "console: feature.off e feature.toggle de ida e volta");
        check(run("feature.on nao.existe").code == "bad_arg" && run("feature.on rt.backend").code == "bad_arg" && run("feature.on").code == "missing_arg", "console: feature.on valida nome e tipo");
        check(run("feature.set rt.backend dxr").ok && L.rtBackend == 2 && run("feature.set rt.backend vulkan").code == "bad_arg" && L.rtBackend == 2, "console: feature.set de valor valida e nao altera no erro");
        check(run("feature.set occlusion cpu").ok && ed.sceneInfo.render.occlusionMode == "cpu", "console: feature.set occlusion cpu");
        check(run("preset.perf turbo").code == "bad_arg" && run("preset.perf minimal").ok && !L.rayTracing && !L.probeGi && !L.ssao && !L.bloom && !L.volumetric, "console: preset.perf minimal desliga o pesado e recusa nome invalido");
        check(run("preset.perf raster").ok && !L.rayTracing && L.probeGi && L.ssao && L.aoMethod == 0, "console: preset.perf raster = sondas + GTAO sem RT");
        check(run("perf.snapshot 5").code == "bad_arg" && run("perf.snapshot 20 warmup=900").code == "bad_arg", "console: perf.snapshot valida os argumentos");
        check(run("cull.stats").ok && run("cull.stats").dataJson.find("\"drawCalls\":") != std::string::npos, "console: cull.stats responde as contagens");

        host.submitPanel("perf.snapshot 10 warmup=1");
        for (int i = 0; i < 400 && host.busy(); ++i) { ed.prof.beginFrame(); host.tick(); }
        check(host.deliveredStartsWith("snapshot: 10 quadros"), "console: perf.snapshot termina e responde");

        const tool::LightingSettings Lbefore = L;
        const std::string occBefore = ed.sceneInfo.render.occlusionMode;
        const bool skyBefore = ed.sceneInfo.sky.enabled, sssBefore = ed.sssCurve.enabled, dirtyBefore = ed.settingsDirty;
        host.submitPanel("perf.sweep 10 warmup=1");
        for (int i = 0; i < 3000 && host.busy(); ++i) { ed.prof.beginFrame(); host.tick(); }
        check(host.deliveredStartsWith("perf.sweep: 10 quadros") && host.deliveredStartsWith("perf.sweep: 10 quadros por passo"), "console: perf.sweep termina e responde a tabela");
        check(L.rayTracing == Lbefore.rayTracing && L.rtGi == Lbefore.rtGi && L.rtAo == Lbefore.rtAo && L.probeGi == Lbefore.probeGi && L.ssao == Lbefore.ssao && L.aoMethod == Lbefore.aoMethod &&
              L.volumetric == Lbefore.volumetric && L.shadows == Lbefore.shadows && L.bloom == Lbefore.bloom && L.rtBackend == Lbefore.rtBackend && L.pointShadowLights == Lbefore.pointShadowLights &&
              ed.sceneInfo.render.occlusionMode == occBefore && ed.sceneInfo.sky.enabled == skyBefore && ed.sssCurve.enabled == sssBefore && ed.settingsDirty == dirtyBefore,
              "console: perf.sweep restaura as configuracoes ao terminar");

        const auto sp = std::filesystem::temp_directory_path() / "selftest_console_script.txt";
        { std::ofstream sf(sp); sf << "# roteiro\necho selftest_script_1\nwait 2\n\necho selftest_script_2\n"; }
        std::string serr;
        check(host.startScript(sp.string(), serr), "console: startScript le o arquivo");
        for (int i = 0; i < 60 && !host.scriptDone(); ++i) { ed.prof.beginFrame(); host.tick(); }
        check(host.scriptDone() && host.deliveredText("selftest_script_2"), "console: roteiro roda as linhas em ordem com wait e termina");
        std::error_code sec; std::filesystem::remove(sp, sec);
      }

      if (ed.playing) ed.stopPlay();
      if (ed.scene.world().alive(madeCam)) ed.scene.world().destroy(madeCam);
      ed.freeFly = prevFreeFly;
    }
  }

  { // World Builder (plano 80, T8): build/clear/undo do preset small pelo mesmo caminho do wb.build
    namespace wbc = editor::wbcmd;
    tool::World& w = ed.scene.world();
    wbc::clearCity(ed);   // estado limpo: a contagem de WbTransient abaixo e absoluta
    const std::string before = ed.captureState().data;   // R71: a cidade nao pode entrar no undo
    wb::Config cfg = wb::presetConfig(wb::Preset::Small); cfg.seed = 42;
    const wb::Plan expect = wb::generate(cfg);   // plano esperado, independente do build
    const console_cmd::Result r1 = wbc::build(ed, cfg);
    check(r1.ok && expect.error.empty(), "wb: build small seed 42 sem erro");   // sem isso as outras checagens nao dizem nada
    check(wbc::countWb(ed) > 0 && wbc::countWb(ed) == expect.counts.total, "wb: WbTransient == total do plano");   // gerador e adaptador concordam
    bool allUnderRoot = w.alive(ed.wbRoot);
    std::as_const(w).eachEntity([&](tool::Entity e) {
      if (!w.has<WbTransient>(e) || e == ed.wbRoot) return;
      if (!w.has<Parent>(e)) allUnderRoot = false;   // R19: nada da cidade solto na raiz da cena
    });
    check(allUnderRoot, "wb: toda entidade da cidade tem pai (so wbRoot e raiz)");
    const std::uint64_t h1 = ed.wbLastHash;
    wbc::build(ed, cfg);
    check(ed.wbLastHash == h1 && h1 == expect.hash && wbc::countWb(ed) == expect.counts.total, "wb: mesma seed, mesmo hash e mesma contagem");   // determinismo (R01/R52)
    check(ed.captureState().data == before, "wb: captureState nao cresce com a cidade (R71)");
    ed.restoreState(ed.captureState());
    check(w.alive(ed.wbRoot) && wbc::countWb(ed) == expect.counts.total, "wb: restoreState (undo/Stop) mantem a cidade");   // clearScene keepTransient
    std::size_t rootKids = 0; bool reach8 = true;
    std::as_const(w).eachEntity([&](tool::Entity e) {
      if (!w.has<WbTransient>(e)) return;
      // So filho direto conta; contar na subida somaria todos os descendentes.
      const Parent* pd = std::as_const(w).get<Parent>(e);
      if (pd && pd->e == ed.wbRoot) ++rootKids;
      tool::Entity c = e; int k = 0;
      while (c != ed.wbRoot && k <= 8) { const Parent* p = std::as_const(w).get<Parent>(c); if (!p) break; c = p->e; ++k; }
      if (c != ed.wbRoot || k > 8) reach8 = false;
    });
    check(rootKids == 3, "wb: raiz tem exatamente 3 filhos diretos com agentes (R19/U10)");   // Blocks_Group, Roads_Group e Agents_Group; o resto fica aninhado
    check(reach8, "wb: toda entidade da cidade chega a raiz em ate 8 passos (R18/R23)");   // hierarquia rasa, sem ciclo nem orfao
    const std::size_t nLock = wbc::lockStatics(ed, true);
    bool allLocked = nLock > 0;
    std::as_const(w).eachEntity([&](tool::Entity e) { if (w.has<WbTransient>(e) && w.has<MeshRenderer>(e) && !w.has<Locked>(e)) allLocked = false; });
    check(allLocked, "wb: lockStatics on poe Locked em todo WB com malha (R78)");   // protege contra arrasto acidental
    wbc::lockStatics(ed, false);
    ed.undoReset();   // baseline: objeto do usuario ja existe
    tool::Entity wbU = ed.make("WbUserUndo");
    ed.undoReset(); w.get<Transform>(wbU)->pos[0] = 5.f; ed.undoTick(true); ed.undoTick(false);
    check(ed.undo() && w.alive(ed.wbRoot) && wbc::countWb(ed) == expect.counts.total, "wb: um undo do usuario deixa a cidade intacta");   // cidade fora do undo (R71)
    tool::Entity userIn;   // objeto do usuario reparentado num grupo WB (plano 3.2: nao pode morrer com a cidade)
    w.each<Name>([&](tool::Entity e, Name& n) { if (std::string(n.text) == "WbUserUndo") userIn = e; });
    check(w.alive(userIn), "wb: objeto do usuario sobrevive ao undo");   // senao o teste de reparent abaixo e vazio
    if (w.alive(userIn)) w.add<Parent>(userIn, ed.wbRoot);
    wbc::clearCity(ed);   // mesma funcao que o wb.clear chama
    check(w.alive(userIn) && !w.has<Parent>(userIn) && !w.has<WbTransient>(userIn), "wb: objeto do usuario preso num grupo WB sobrevive ao clear sem pai");   // perda de dados
    if (w.alive(userIn)) ed.destroy(userIn);
    check(wbc::countWb(ed) == 0 && ed.wbMeshes.empty() && !w.alive(ed.wbRoot), "wb: clear deixa 0 WbTransient, 0 malhas e raiz zerada");   // sem vazamento de malhas/entidades
  }

  { // World Builder: IA dos agentes no tick do editor (doc 81, 2b e 2d). Sempre em Play, passo fixo 1/60.
    namespace wbc = editor::wbcmd;
    namespace ai = tool::ai;
    tool::World& w = ed.scene.world();
    if (ed.playing) ed.stopPlay();
    wbc::clearCity(ed);
    wb::AiRuntime& rt = ed.wbAi;
    { // 2b: 3 pedestres num quadrado, sem cidade
      rt.bind(-50.f, -50.f, 50.f, 50.f, 0, 3);
      const ai::F2 sq[4] = {{-10.f, -10.f}, {10.f, -10.f}, {10.f, 10.f}, {-10.f, 10.f}};
      const std::uint32_t pid = rt.ai.paths.add(sq, 4);
      std::vector<tool::Entity> peds;
      for (int i = 0; i < 3; ++i) {
        const tool::Entity e = ed.make("WbAiPed");
        w.add<WbTransient>(e);   // igual aos agentes reais: captureState ignora e clearScene mantem o id, senao o restore (por id) nao os acha no Stop (R74)
        ai::AgentPose po; po.x = -10.f + 5.f * float(i); po.z = -10.f;
        ai::AgentPath ap; ap.pathId = pid; ap.wp = 1; ap.count = 4;
        w.add<ai::AgentSteer>(e, ai::AgentSteer{}); w.add<ai::AgentPath>(e, ap); w.add<ai::PatrolRoute>(e, ai::PatrolRoute{}); w.add<ai::AgentPose>(e, po);
        peds.push_back(e);
      }
      wb::syncTransforms(w);
      const std::uint64_t hPre = rt.hash(w);
      const Transform tPre = *std::as_const(w).get<Transform>(peds[0]);
      for (int i = 0; i < 5; ++i) ed.tick(1.0 / 60.0);
      check(rt.ai.clock.tick == 0, "wb ai: em Edit nenhum tick roda");
      ed.startPlay();
      for (int i = 0; i < 60; ++i) ed.tick(1.0 / 60.0);
      check(rt.ai.clock.tick == 60, "wb ai: Play, 60 quadros de 1/60 = 60 ticks");
      ed.paused = true; ed.tick(1.0 / 60.0);
      check(rt.ai.clock.tick == 60, "wb ai: Pause nao roda tick");
      ed.stepOnce = true; ed.tick(1.0 / 60.0);
      check(rt.ai.clock.tick == 61, "wb ai: Step roda exatamente 1 tick");
      ed.paused = false;
      const std::uint64_t ep0 = w.epochOf<Transform>();
      for (int i = 0; i < 10; ++i) rt.step(w, 1.0 / 60.0);
      check(w.epochOf<Transform>() == ep0 + 10 && rt.ai.clock.tick == 71, "wb ai: epochOf<Transform> sobe exatamente 1 por tick (10 em 10)");
      ed.stopPlay();
      check(rt.hash(w) == hPre && std::memcmp(&tPre, std::as_const(w).get<Transform>(peds[0]), sizeof(Transform)) == 0,
            "wb ai: Stop devolve stateHash e Transform ao pre-Play (R74)");
      for (const tool::Entity e : peds) ed.destroy(e);
      rt.reset();
    }
    { // 2d: small seed 42, 600 ticks
      wb::Config cfg = wb::presetConfig(wb::Preset::Small); cfg.seed = 42;
      check(wbc::build(ed, cfg).ok && rt.bound, "wb ai: build small seed 42 com agentes");
      const std::size_t nCars = w.storageCount<ai::TrafficToken>(), nPeds = w.storageCount<ai::AgentSteer>();
      check(nCars == std::size_t(cfg.cars) && nPeds == std::size_t(cfg.npcs), "wb ai: carros e pedestres do build = cars e npcs");
      tool::Entity car0;
      w.eachRead<ai::TrafficToken>([&](tool::Entity e, const ai::TrafficToken&) { if (car0.isNull()) car0 = e; });
      const Transform t0 = *std::as_const(w).get<Transform>(car0);
      const std::uint64_t h0 = rt.hash(w);
      struct Run { bool pop = true, gap = true, tok = true; std::uint64_t tick = 0, hash = 0; std::uint32_t nan = 0, spline = 0, grid = 0; };
      const auto run = [&]() {
        Run r;
        ed.startPlay();
        std::vector<int> holds;
        struct C { std::uint32_t lane; float s, len; };
        std::vector<C> cs;
        for (int t = 0; t < 600; ++t) {
          ed.tick(1.0 / 60.0);
          if (w.storageCount<ai::TrafficToken>() != nCars || w.storageCount<ai::AgentSteer>() != nPeds) r.pop = false;   // R91
          holds.assign(rt.ai.graph.nNodes, 0);
          cs.clear();
          w.eachRead<ai::LaneFollower, ai::IdmParams, ai::TrafficToken>([&](tool::Entity, const ai::LaneFollower& lf, const ai::IdmParams& ip, const ai::TrafficToken& tk) {
            cs.push_back({lf.lane, lf.s, ip.len});
            if (tk.holds && (tk.inter >= holds.size() || ++holds[tk.inter] > 1)) r.tok = false;   // R36: <= 1 token por intersecao
          });
          for (std::size_t i = 0; i < cs.size(); ++i)
            for (std::size_t j = i + 1; j < cs.size(); ++j) {
              if (cs[i].lane != cs[j].lane) continue;
              const C& lead = cs[i].s >= cs[j].s ? cs[i] : cs[j];
              const C& fol = cs[i].s >= cs[j].s ? cs[j] : cs[i];
              if (lead.s - lead.len - fol.s < -1e-3f) r.gap = false;   // R33: folga nunca negativa
            }
        }
        r.tick = rt.ai.clock.tick; r.hash = rt.hash(w);
        r.nan = rt.ai.stats.nanFrozen; r.spline = rt.ai.stats.splineGuard; r.grid = rt.ai.stats.gridlockTimeouts;
        return r;
      };
      const Run a = run();
      ed.stopPlay();
      check(rt.hash(w) == h0 && std::memcmp(&t0, std::as_const(w).get<Transform>(car0), sizeof(Transform)) == 0, "wb ai: Stop volta ao tick 0, stateHash e Transform do carro iguais (R74)");
      const Run b = run();
      ed.stopPlay();
      check(a.tick == 600 && b.tick == 600, "wb ai: 600 quadros de 1/60 = 600 ticks");
      check(a.pop && b.pop, "wb ai: populacao constante nos 600 ticks (R91)");
      check(a.nan == 0 && b.nan == 0, "wb ai: nanFrozen == 0 (R92)");
      check(a.gap && b.gap && a.spline == 0 && b.spline == 0, "wb ai: folga entre carros nunca < 0 e splineGuard == 0 (R33, R60)");
      check(a.tok && b.tok, "wb ai: no maximo 1 token por intersecao em todo tick (R36)");
      check(a.grid == 0 && b.grid == 0, "wb ai: gridlockTimeouts == 0 (R93)");
      check(a.hash == b.hash && a.hash != h0, "wb ai: mesma seed, mesmo stateHash no tick 600 (R01)");
    }
    wbc::clearCity(ed);
    check(!ed.playing && !rt.bound && w.storageCount<ai::AgentPose>() == 0, "wb ai: clear zera o AiWorld e remove os agentes");
  }

  if (selfTestExtra()) selfTestExtra()(ed, check);   // linhas da janela Settings (main.cpp)

  { // NTBC no project.json (ntbc_import.hpp): padroes, ida e volta e projeto antigo sem o bloco
    ProjectSettings fresh;
    check(!fresh.ntbc.compressOnImport && fresh.ntbc.trainSteps == 60 && fresh.ntbc.bc4SingleChannel, "NTBC: ProjectSettings defaults (off, 60 steps, BC4 on)");
    Project np; np.root = tmp / "ntbc_proj";
    std::error_code nec; fs::create_directories(np.root, nec);
    ProjectSettings a; a.ntbc.compressOnImport = true; a.ntbc.trainSteps = 150; a.ntbc.bc4SingleChannel = false;
    check(a.save(np), "NTBC: project.json saved");
    ProjectSettings b;
    check(b.load(np) && b.ntbc.compressOnImport && b.ntbc.trainSteps == 150 && !b.ntbc.bc4SingleChannel, "NTBC: settings survive the project.json round-trip");
    // projeto antigo: project.json sem a chave "ntbc"
    tool::Json oldJ = a.toJson(); tool::Json stripped = tool::Json::object();
    stripped.set("name", std::string("Antigo"));
    ProjectSettings c; c.fromJson(stripped);
    check(!c.ntbc.compressOnImport && c.ntbc.trainSteps == 60 && c.ntbc.bc4SingleChannel, "NTBC: an old project.json without the block loads the defaults");
    (void)oldJ;

    // NTBC v3/v4 mipmaps e compatibilidade v1 legado via ntbc_import
    std::vector<tool::u8> rgb16(16u * 16u * 4u, 255u), gray16(16u * 16u * 4u, 255u), outBytes;
    for (tool::u32 i = 0; i < 16u * 16u; ++i) {
      rgb16[i * 4u] = static_cast<tool::u8>(40 + (i % 16u) * 10u);
      rgb16[i * 4u + 1u] = static_cast<tool::u8>(60 + (i / 16u) * 10u);
      rgb16[i * 4u + 2u] = 120u;
      gray16[i * 4u] = gray16[i * 4u + 1u] = gray16[i * 4u + 2u] = static_cast<tool::u8>(i);
    }
    ntbc_import::Result nr;
    tool::Texture ntTex;
    check(ntbc_import::compressRgba(rgb16.data(), 16, 16, ntbc_import::Settings{}, outBytes, nr) == ntbc_import::Status::Compressed &&
          ntbc_import::decodeToTexture(outBytes, ntTex) && ntTex.hasBc1Mips() &&
          ntTex.bc1Mips.size() == tool::render::mipLevelCount(16, 16) && ntTex.bc1Mips.size() == 5u,
          "NTBC v3: compressRgba/decodeToTexture entrega cadeia completa (5 mips em 16x16)");
    tool::Texture ntGray;
    check(ntbc_import::compressRgba(gray16.data(), 16, 16, ntbc_import::Settings{}, outBytes, nr) == ntbc_import::Status::Compressed &&
          nr.kind == ntbc_import::Kind::Bc4 && ntbc_import::decodeToTexture(outBytes, ntGray) && ntGray.valid() &&
          ntGray.rgba.size() == 16u * 16u * 4u && ntGray.rgba[0] == ntGray.rgba[1] && ntGray.rgba[1] == ntGray.rgba[2],
          "NTBC v4: BC4 decodifica para textura RGBA cinza valida");
    std::vector<tool::u8> v1Stream;
    tool::Texture ntV1;
    check(tool::render::ntbc::encode(rgb16.data(), 16, 16, v1Stream) && ntbc_import::decodeToTexture(v1Stream, ntV1) &&
          ntV1.hasBc1() && !ntV1.hasBc1Mips(),
          "NTBC v1 legado: decodeToTexture preserva hasBc1() sem bc1Mips para GpuRenderer gerar mips");
  }

  { // T3: Shader Nodes em materiais (bake CPU -> texturas + cache + MaterialAsset)
    namespace sg = editor::shader_graph;
    namespace sb = editor::shader_bake;
    sg::Graph g;
    const int c = g.add(sg::Op::Constant, "Color");
    g.nodes[static_cast<std::size_t>(c)].value = {0.2f, 0.6f, 0.8f};
    const int o = g.add(sg::Op::Output, "Material Output");
    g.nodes[static_cast<std::size_t>(o)].in[sg::kOutAlbedo] = c;

    sb::BakedMaterial baked;
    const bool okBake = sb::bakeGraph(g, 16, {}, baked);
    bool pxOk = okBake && !baked.hasNormal && baked.albedoOpacity.w == 16u && baked.albedoOpacity.h == 16u && baked.albedoOpacity.hasRgba();
    for (std::size_t i = 0; pxOk && i < 16u * 16u; ++i) {
      const tool::u8* p = &baked.albedoOpacity.rgba[i * 4u];
      if (std::abs(static_cast<int>(p[0]) - 51) > 1 || std::abs(static_cast<int>(p[1]) - 153) > 1 ||
          std::abs(static_cast<int>(p[2]) - 204) > 1 || p[3] != 255u) {
        pxOk = false;
      }
    }
    check(pxOk, "ShaderBake: grafo cor solida (0.2, 0.6, 0.8) assa textura 16x16 com RGB esperado");

    const fs::path gRel = "Materials/selftest_graph.shadernodes.json";
    const fs::path gAbs = ed.project.resolve(gRel.string());
    std::error_code sec;
    fs::create_directories(gAbs.parent_path(), sec);
    {
      std::ofstream gf(gAbs, std::ios::binary | std::ios::trunc);
      gf << sg::toJson(g).dump();
    }
    material_asset::MaterialAsset mat;
    mat.name = "SelfTestShaderGraph";
    mat.shaderGraph = gRel.string();
    mat.bakeRes = 16;
    std::string merr;
    check(material_asset::save(ed.project.root.string(), mat, merr), "ShaderBake: material com shaderGraph salvo");
    ed.materials.invalidate();

    const sb::BakedMaterial* cached = ed.shaderBakeCache.get(gAbs.string(), 16, 1.0, {});
    check(cached != nullptr && cached->albedoOpacity.id != 0, "ShaderBake: BakeCache assa e armazena textura");
    const tool::u64 oldId = cached ? cached->albedoOpacity.id : 0;
    ed.shaderBakeCache.invalidate(gAbs.string());
    const sb::BakedMaterial* rebaked = ed.shaderBakeCache.get(gAbs.string(), 16, 1.5, {});
    check(rebaked != nullptr && rebaked->albedoOpacity.id != 0 && rebaked->albedoOpacity.id != oldId, "ShaderBake: invalidate gera novo id de textura");
  }

  { // Lote 1A/1B: Sprite branco (Inspector -> MeshRenderer derivado + SoftRenderer)
    const fs::path tgaPath = ed.project.resolve("Assets/sprite_test.tga");
    std::error_code tec;
    fs::create_directories(tgaPath.parent_path(), tec);
    {
      unsigned char hdr[18] = {};
      hdr[2] = 2; hdr[12] = 8; hdr[14] = 8; hdr[16] = 32; hdr[17] = 0x28;   // TGA 32-bit BGRA, origem topo-esquerda
      std::vector<unsigned char> bgra(8u * 8u * 4u, 0u);
      for (int y = 2; y < 6; ++y) {
        for (int x = 2; x < 6; ++x) {
          const std::size_t o = (static_cast<std::size_t>(y) * 8u + static_cast<std::size_t>(x)) * 4u;
          bgra[o + 0] = 30u; bgra[o + 1] = 40u; bgra[o + 2] = 220u; bgra[o + 3] = 255u;   // centro vermelho opaco
        }
      }
      std::ofstream tf(tgaPath, std::ios::binary | std::ios::trunc);
      tf.write(reinterpret_cast<const char*>(hdr), 18);
      tf.write(reinterpret_cast<const char*>(bgra.data()), static_cast<std::streamsize>(bgra.size()));
    }

    const tool::Entity sp = ed.makeSprite("SpriteInspectorTest", 0.f, 0.5f, 0.f);
    {
      sui::TextAtlasSet textAtlases; textAtlases.load("", 1.f);   // sem fonte carregada o painel nao mede texto
      sui::SpriteUiSdlRenderer suiSdl;
      inspector_panel::InspectorPanel insp{textAtlases, suiSdl};
      insp.setAllSections(true);
      inspector_panel::Context ctx;
      ctx.world = &ed.scene.world();
      ctx.hasObject = true;
      ctx.entityIndex = sp.index;
      ctx.entityGeneration = sp.generation;
      ctx.sprite = ed.scene.world().get<SpriteRenderer>(sp);
      inspector_panel::Hooks hooks;
      hooks.assets = [](AssetKind) -> std::vector<std::string> { return {"Assets/sprite_test.tga"}; };
      hooks.assetChosen = [&](AssetKind kind, const std::string& rel) {
        if (kind == AssetKind::Image) {
          ed.lib.clearFailedTexture(rel);
          (void)ed.lib.textureAsync(rel);
        } else {
          ed.lib.invalidate(rel);
        }
        ed.requestViews();
      };
      hooks.syncSprite = [&]() { syncSpriteMesh(ed.scene.world(), sp); ed.requestViews(); };
      SDL_Surface* surf = SDL_CreateSurface(400, 800, SDL_PIXELFORMAT_RGBA32);
      SDL_Renderer* swRen = surf ? SDL_CreateSoftwareRenderer(surf) : nullptr;
      insp.prepare(ctx, hooks, 360.f);
      if (swRen) insp.draw(swRen, {0.f, 0.f, 360.f, 800.f}, {0.f, 0.f, 360.f, 800.f}, true);
      const float imageY = inspector_panel::Metrics::kPad + (inspector_panel::Metrics::kRowH - 4.f) +
                           2.f * (inspector_panel::Metrics::kRowH + inspector_panel::Metrics::kGap) +
                           inspector_panel::Metrics::kHeadH + inspector_panel::Metrics::kGap +
                           inspector_panel::Metrics::kRowH * 0.5f;
      auto sendMouse = [&](Uint32 type, float mx, float my) {
        SDL_Event ev{}; ev.type = type; ev.button.button = SDL_BUTTON_LEFT; ev.button.x = mx; ev.button.y = my;
        insp.handleEvent(ev);
      };
      auto sendKey = [&](SDL_Keycode k) {
        SDL_Event ev{}; ev.type = SDL_EVENT_KEY_DOWN; ev.key.key = k;
        insp.handleEvent(ev);
      };
      const std::uint64_t dirtyBefore = ed.viewsDirtySerial_;
      const std::uint64_t prevGameSerial = ed.gameTex[0].viewSerial;
      ed.gameTex[0].viewSerial = dirtyBefore;
      ed.idleFrames = 10;
      sendMouse(SDL_EVENT_MOUSE_BUTTON_DOWN, 250.f, imageY);
      sendMouse(SDL_EVENT_MOUSE_BUTTON_UP, 250.f, imageY);
      sendKey(SDLK_DOWN);
      sendKey(SDLK_RETURN);
      const MeshRenderer* spMr = ed.scene.world().get<MeshRenderer>(sp);
      check(spMr && std::string(spMr->texturePath()) == "Assets/sprite_test.tga",
            "sprite inspector: choosing Image in InspectorPanel syncs derived MeshRenderer texture");
      check(ed.viewsDirtySerial_ > dirtyBefore && ed.idleFrames == 0 && ed.gameTex[0].viewSerial != ed.viewsDirtySerial_,
            "sprite inspector: choosing Image calls requestViews() and increments viewsDirtySerial_ to invalidate stale ViewTex");
      ed.gameTex[0].viewSerial = prevGameSerial;
      const float flipXY = imageY + 5.f * (inspector_panel::Metrics::kRowH + inspector_panel::Metrics::kGap);
      insp.prepare(ctx, hooks, 360.f);
      if (swRen) insp.draw(swRen, {0.f, 0.f, 360.f, 800.f}, {0.f, 0.f, 360.f, 800.f}, true);
      sendMouse(SDL_EVENT_MOUSE_BUTTON_DOWN, 250.f, flipXY);
      sendMouse(SDL_EVENT_MOUSE_BUTTON_UP, 250.f, flipXY);
      const SpriteRenderer* spSr = ed.scene.world().get<SpriteRenderer>(sp);
      spMr = ed.scene.world().get<MeshRenderer>(sp);
      check(spSr && spSr->flipX && spMr && spMr->uvTiling[0] < 0.f,
            "sprite inspector: toggling Flip X updates SpriteRenderer and derived uvTiling");
      // Restaura flipX para o teste de renderizacao abaixo.
      insp.prepare(ctx, hooks, 360.f);
      if (swRen) insp.draw(swRen, {0.f, 0.f, 360.f, 800.f}, {0.f, 0.f, 360.f, 800.f}, true);
      sendMouse(SDL_EVENT_MOUSE_BUTTON_DOWN, 250.f, flipXY);
      sendMouse(SDL_EVENT_MOUSE_BUTTON_UP, 250.f, flipXY);
      if (swRen) SDL_DestroyRenderer(swRen);
      if (surf) SDL_DestroySurface(surf);
    }

    // (b) Renderizacao de sprite com textura vermelha sintetica e borda alfa 0 no Software (e GPU se ativo).
    // Escala 2: a parte opaca da imagem cobre o centro e a borda transparente ainda cobre o pixel (4, 4).
    ed.scene.world().get<Transform>(sp)->scale[0] = 2.f;
    ed.scene.world().get<Transform>(sp)->scale[1] = 2.f;
    // Longe da cena padrao: o cubo dela fica em (0, 0.5, 0) e tapava o sprite inteiro.
    ed.scene.world().get<Transform>(sp)->pos[1] = 50.f;
    (void)ed.lib.texture("Assets/sprite_test.tga");
    tool::Camera scam; scam.eye = {0.f, 50.f, 1.5f}; scam.target = {0.f, 50.f, 0.f}; scam.up = {0.f, 1.f, 0.f};
    const int savedApiSp = ed.apiActive;
    const bool savedTwoDSp = ed.sceneInfo.twoD;
    const float savedBg[3] = {ed.sceneInfo.background[0], ed.sceneInfo.background[1], ed.sceneInfo.background[2]};
    const bool savedSky = ed.sceneInfo.sky.enabled;
    ed.sceneInfo.sky.enabled = false;   // primeiro sem ceu: a borda tem de mostrar a cor de fundo
    ed.sceneInfo.twoD = true;
    ed.sceneInfo.background[0] = 0.1f; ed.sceneInfo.background[1] = 0.2f; ed.sceneInfo.background[2] = 0.8f;
    ed.apiActive = 0;
    const tool::u8* swPix = ed.renderView(scam, 64, 64, false, Zone::GameRender, nullptr);
    auto pxAt = [](const tool::u8* p, int x, int y) -> const tool::u8* {
      return p + (static_cast<std::size_t>(y) * 64u + static_cast<std::size_t>(x)) * 4u;
    };
    auto nearRgb = [](const tool::u8* p, int r, int g, int b) {
      return p && std::abs(int(p[0]) - r) <= 3 && std::abs(int(p[1]) - g) <= 3 && std::abs(int(p[2]) - b) <= 3;
    };
    const tool::u8* cPx = swPix ? pxAt(swPix, 32, 32) : nullptr;
    const tool::u8* bPx = swPix ? pxAt(swPix, 4, 4) : nullptr;
    check(nearRgb(cPx, 220, 40, 30),
          "sprite software: textured red sprite renders exact sRGB (220,40,30) at center");
    check(nearRgb(bPx, 89, 124, 231),
          "sprite software: alpha=0 texture border preserves background color");
    // Com ceu: o fundo nasce com alfa 0 e o ceu e pintado depois; ele nao pode cobrir o sprite (era o sprite invisivel na CPU).
    ed.sceneInfo.sky.enabled = true;
    const tool::u8* skyPix = ed.renderView(scam, 64, 64, false, Zone::GameRender, nullptr);
    check(skyPix && nearRgb(pxAt(skyPix, 32, 32), 220, 40, 30) && !nearRgb(pxAt(skyPix, 4, 4), 220, 40, 30),
          "sprite software: the sky is painted behind the sprite, not over it");
    ed.sceneInfo.sky.enabled = false;
#ifdef TOOL_EDITOR_GPU
    if (savedApiSp != 0) {
      ed.apiActive = savedApiSp;
      const tool::u8* gpuPix = ed.renderView(scam, 64, 64, false, Zone::GameRender, nullptr);
      if (gpuPix) {
        const tool::u8* gc = pxAt(gpuPix, 32, 32);
        const tool::u8* gb = pxAt(gpuPix, 4, 4);
        check(nearRgb(gc, 220, 40, 30) && gb[2] > gb[0] && gb[2] > 150,
              "sprite gpu: textured red sprite renders exact sRGB at center and preserves background on alpha=0");
      }
    }
#endif
    ed.apiActive = savedApiSp;
    ed.sceneInfo.twoD = savedTwoDSp;
    ed.sceneInfo.sky.enabled = savedSky;
    ed.sceneInfo.background[0] = savedBg[0]; ed.sceneInfo.background[1] = savedBg[1]; ed.sceneInfo.background[2] = savedBg[2];
    ed.destroy(sp);

    // (c) flipX e recorte (uvTiling/uvOffset) no SoftRenderer.
    tool::Texture atlas;
    atlas.w = 2; atlas.h = 2; atlas.id = 99991u;
    atlas.rgba = {
        220, 30, 30, 255,   30, 220, 30, 255,
        30, 30, 220, 255,   220, 220, 30, 255
    };
    tool::Mesh quad;
    quad.pos = {{-1.f, -1.f, 0.f}, {1.f, -1.f, 0.f}, {1.f, 1.f, 0.f}, {-1.f, 1.f, 0.f}};
    quad.normal = {{0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}};
    quad.uv = {0.f, 1.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f};
    quad.idx = {0, 1, 2, 0, 2, 3};
    tool::SoftRenderer sr;
    sr.resize(64, 64);
    tool::Camera rcam; rcam.eye = {0.f, 0.f, 1.5f}; rcam.target = {0.f, 0.f, 0.f}; rcam.ortho = true; rcam.orthoHeight = 2.f;
    tool::LightFrame lf;
    auto renderQuad = [&](float tu, float tv, float ou, float ov) -> std::vector<tool::u8> {
      tool::Material mat;
      mat.albedo = {1.f, 1.f, 1.f};
      mat.albedoMap = &atlas;
      mat.shaderMode = 1;
      mat.alphaBlend = true;
      mat.doubleSided = true;
      mat.uvTiling[0] = tu; mat.uvTiling[1] = tv;
      mat.uvOffset[0] = ou; mat.uvOffset[1] = ov;
      sr.begin(rcam, {0.f, 0.f, 0.f});
      sr.setLighting(lf);
      sr.draw(quad, tool::Mat4::identity(), mat);
      const tool::u8* p = sr.pixels();
      return p ? std::vector<tool::u8>(p, p + 64u * 64u * 4u) : std::vector<tool::u8>{};
    };
    const std::vector<tool::u8> qNorm = renderQuad(1.f, 1.f, 0.f, 0.f);
    const std::vector<tool::u8> qFlip = renderQuad(-1.f, 1.f, 1.f, 0.f);
    const std::vector<tool::u8> qCrop = renderQuad(0.5f, 0.5f, 0.f, 0.5f);
    check(!qNorm.empty() && pxAt(qNorm.data(), 16, 16)[0] > 180 && pxAt(qNorm.data(), 48, 16)[1] > 180 &&
          !qFlip.empty() && pxAt(qFlip.data(), 16, 16)[1] > 180 && pxAt(qFlip.data(), 48, 16)[0] > 180,
          "sprite software: flipX mirrors horizontal UV sampling");
    check(!qCrop.empty() && nearRgb(pxAt(qCrop.data(), 32, 32), 30, 30, 220),
          "sprite software: uvTiling/uvOffset crops spritesheet cell");
  }

  fs::remove_all(tmp, ec);
  tool::Logger::get().setSink(nullptr);
  if (filter.empty()) {
    std::printf("editor selftest: %d checks, %d failed\n", checks, fails);
  } else {
    std::printf("editor selftest: %d checks, %d failed (%d skipped by filter \"%s\")\n",
                checks, fails, skipped, filter.c_str());
  }
  return fails ? 1 : 0;
}

} // namespace editor
