// Autoteste do editor (selftest.hpp), parte: World Builder, NTBC e Sprite.
#include "selftest_context.hpp"
#include "inspector_panel.hpp"
#include "console_commands.hpp"
#include "shader_graph.hpp"
#include "shader_bake.hpp"
#include "fluid_mechanics.hpp"
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "tool/rhi/null_device.hpp"
#include "ntbc_import.hpp"
#include "help_content.hpp"
#include "export.hpp"
#include "selftest_p1.hpp"
#include "selftest_sprite_document.hpp"
#include "asset_refs.hpp"
#include "editor_workspace_panels.hpp"

namespace editor {

namespace {

// Regressao Processo 034: .shadernodes.json/.shadergraph.json em Materials/ nao pode colidir com MaterialAsset.
void runShaderGraphMaterialChecks(SelfTestContext& t) {
  const SelfTestCheck& check = t.check;
  const fs::path& tmp = t.tmp;
  const fs::path matDir = tmp / "Materials";
  std::error_code ec;
  fs::create_directories(matDir, ec);
  const std::string sgRel = "Materials/porta.shadernodes.json";
  const fs::path sgFile = tmp / sgRel;
  {
    std::ofstream f(sgFile, std::ios::binary | std::ios::trunc);
    f << "{\"nodes\":[],\"links\":[]}";
  }
  material_asset::MaterialAsset madeira;
  madeira.name = "madeira";
  std::string err;
  check(material_asset::save(tmp.string(), madeira, err), "sg-mat: save material real em Materials/");
  const std::vector<std::string> names = material_asset::listNames(tmp.string());
  const bool hasMadeira = std::find(names.begin(), names.end(), "madeira") != names.end();
  const bool hasSg = std::find(names.begin(), names.end(), "porta.shadernodes") != names.end() ||
                     std::find(names.begin(), names.end(), "porta") != names.end();
  check(hasMadeira && !hasSg, "sg-mat: listNames ignora .shadernodes.json em Materials/");
  material_asset::MaterialAsset dummy;
  check(!material_asset::load(sgFile.string(), dummy, err), "sg-mat: load rejeita .shadernodes.json");
  check(!material_asset::remove(sgFile.string(), err), "sg-mat: remove rejeita .shadernodes.json");
  check(dragref::materialNameOf(sgRel).empty(), "sg-mat: dragref::materialNameOf vazio para .shadernodes.json");
  check(asset_refs::materialOf(sgRel).empty(), "sg-mat: asset_refs::materialOf vazio para .shadernodes.json");
  check(asset_refs::copyName("Materials/foo.shadergraph.json", 1, false) == "Materials/foo_copy.shadergraph.json",
        "sg-mat: copyName preserva sufixo duplo .shadergraph.json");
  const std::string stem = material_asset::shaderGraphStem(sgRel);
  check(stem == "porta", "sg-mat: shaderGraphStem extrai 'porta' sem '.shadernodes'");
  // Cria Materials/porta.json com roughness=0.25 e garante que vincular o grafo preserva roughness e nao apaga o grafo.
  material_asset::MaterialAsset porta;
  porta.name = stem;
  porta.roughness = 0.25f;
  check(material_asset::save(tmp.string(), porta, err), "sg-mat: save Materials/porta.json inicial");
  material_asset::MaterialAsset reloaded;
  check(material_asset::load((matDir / "porta.json").string(), reloaded, err), "sg-mat: load Materials/porta.json");
  reloaded.shaderGraph = sgRel;
  check(material_asset::save(tmp.string(), reloaded, err), "sg-mat: save Materials/porta.json com shaderGraph");
  material_asset::MaterialAsset finalMat;
  check(material_asset::load((matDir / "porta.json").string(), finalMat, err) &&
        std::fabs(finalMat.roughness - 0.25f) < 0.001f && finalMat.shaderGraph == sgRel,
        "sg-mat: vincular shaderGraph preserva roughness existente");
  std::ifstream sgCheck(sgFile, std::ios::binary);
  std::string sgBody((std::istreambuf_iterator<char>(sgCheck)), std::istreambuf_iterator<char>());
  check(sgBody.find("\"nodes\"") != std::string::npos, "sg-mat: arquivo .shadernodes.json intacto apos salvar material");
}

// Regressao Processo 038 (Bug A): arrastar .shadernodes.json para slot multimaterial cria/atualiza Materials/<stem>.json e atribui ao slot.
void runShaderGraphSlotChecks(SelfTestContext& t) {
  const SelfTestCheck& check = t.check;
  Editor& ed = t.ed;
  ed.project.ensure();
  const fs::path matDir = ed.project.root / "Materials";
  std::error_code ec;
  fs::create_directories(matDir, ec);
  const std::string sgRel = "Materials/slot_fx.shadernodes.json";
  const fs::path sgFile = ed.project.root / sgRel;
  { std::ofstream f(sgFile, std::ios::binary | std::ios::trunc); f << "{\"nodes\":[],\"links\":[]}"; }
  material_asset::MaterialAsset initMat;
  initMat.name = "slot_fx";
  initMat.roughness = 0.25f;
  std::string err;
  check(material_asset::save(ed.project.root.string(), initMat, err), "sg-slot: salva Materials/slot_fx.json inicial");
  const tool::Entity prevSel = ed.selected;
  const tool::Entity e = ed.makeMesh("SlotSgTest", 0, 0.f, 0.f, 0.f);
  { MeshSlotsComp ms; ms.materials = {"", ""}; ed.scene.world().add<MeshSlotsComp>(e, ms); }
  ed.selected = e;
  auto hooks = inspectorHooks(ed);
  check(bool(hooks.assignShaderGraphToSlot), "sg-slot: hook assignShaderGraphToSlot conectado");
  if (hooks.assignShaderGraphToSlot) hooks.assignShaderGraphToSlot(1, sgRel);
  const auto* ms = ed.scene.world().get<MeshSlotsComp>(e);
  const auto* mr = ed.scene.world().get<MeshRenderer>(e);
  check(ms && ms->materials.size() == 2 && ms->materials[1] == "slot_fx" && ms->materials[0].empty() && mr && mr->materialName()[0] == '\0',
        "sg-slot: atribui material ao slot 1 sem alterar slot 0 ou material principal");
  material_asset::MaterialAsset reloaded;
  check(material_asset::load((matDir / "slot_fx.json").string(), reloaded, err) &&
        reloaded.shaderGraph == sgRel && std::fabs(reloaded.roughness - 0.25f) < 0.001f,
        "sg-slot: vincula shaderGraph preservando roughness existente");
  std::string sgBody;
  { std::ifstream f(sgFile, std::ios::binary); sgBody.assign((std::istreambuf_iterator<char>(f)), {}); }
  check(sgBody.find("\"nodes\"") != std::string::npos, "sg-slot: .shadernodes.json nao e sobrescrito");
  ed.selected = prevSel;
  ed.scene.world().destroy(e);
  fs::remove(sgFile, ec);
  fs::remove(matDir / "slot_fx.json", ec);
  ed.materials.invalidate();
}

}  // namespace

void selfTestContent(SelfTestContext& t) {
  const SelfTestCheck& check = t.check;
  Editor& ed = t.ed;
  const fs::path& tmp = t.tmp;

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

  { // compressao de texturas no project.json: padrao, ida e volta e projeto antigo com o bloco do NTBC
    using TexMode = editor::texture_cache::Mode;
    Project np; np.root = tmp / "texmode_proj";
    std::error_code nec; fs::create_directories(np.root, nec);
    ProjectSettings a, b, c;
    check(a.textureMode == TexMode::Quality, "Textures: the default compression is Quality (BC7)");
    a.textureMode = TexMode::Memory;
    check(a.save(np) && b.load(np) && b.textureMode == TexMode::Memory, "Textures: the mode survives the project.json round-trip");
    tool::Json old = tool::Json::object(); old.set("ntbc", tool::Json::object());
    c.fromJson(old);
    check(c.textureMode == TexMode::Quality, "Textures: an old project.json with the NTBC block loads the default");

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
      // Entre Image e Flip X: Sprite file, Create sprite file, Red, Green, Blue e Alpha.
      const float flipXY = imageY + 7.f * (inspector_panel::Metrics::kRowH + inspector_panel::Metrics::kGap);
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
    const tool::u8* swPix = ed.renderView(scam, 64, 64, Zone::GameRender, nullptr);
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
    const tool::u8* skyPix = ed.renderView(scam, 64, 64, Zone::GameRender, nullptr);
    check(skyPix && nearRgb(pxAt(skyPix, 32, 32), 220, 40, 30) && !nearRgb(pxAt(skyPix, 4, 4), 220, 40, 30),
          "sprite software: the sky is painted behind the sprite, not over it");
    ed.sceneInfo.sky.enabled = false;
    // Na GPU quem confere e o gpu_test (material_texture_checks.hpp), nas tres APIs: aqui a API ativa e sempre a de software.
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
  runSpriteDocumentChecks(ed, check);
  runShaderGraphMaterialChecks(t);
  runShaderGraphSlotChecks(t);
}

} // namespace editor
