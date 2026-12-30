#pragma once
// Preparacao de layout, renderizacao 3D/SpriteUI em duas passadas, present, benchmark e shutdown.
#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

namespace editor::main_rt {

struct HighResWaitTimer {
#ifdef _WIN32
  HANDLE h = nullptr;
  HighResWaitTimer() noexcept {
    h = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
  }
  ~HighResWaitTimer() {
    if (h) { CloseHandle(h); h = nullptr; }
  }
  HighResWaitTimer(const HighResWaitTimer&) = delete;
  HighResWaitTimer& operator=(const HighResWaitTimer&) = delete;
  bool sleepNs(Uint64 ns) const noexcept {
    if (!h || ns < 100000ull) return false;
    const Uint64 ticks100ns = ns / 100ull;
    if (ticks100ns == 0 || ticks100ns > static_cast<Uint64>(std::numeric_limits<LONGLONG>::max())) return false;
    LARGE_INTEGER due{};
    due.QuadPart = -static_cast<LONGLONG>(ticks100ns);
    if (!SetWaitableTimer(h, &due, 0, nullptr, nullptr, FALSE)) return false;
    return WaitForSingleObject(h, INFINITE) == WAIT_OBJECT_0;
  }
#else
  bool sleepNs(Uint64) const noexcept { return false; }
#endif
};

inline void prepareDockAndInspectorLayout(MainRuntime& rt, bool mouseHeld) {
  auto& ed = rt.ed;
  auto& p = rt.panels;
  const float barH = editor::ui_style::barHeight();
  const float menuH = p.menuSpriteOn ? barH : 0.f;
  const float statusH = p.statusSpriteOn ? barH : 0.f;
  if (gDock) {
    int dockW = 0, dockH = 0;
    SDL_GetWindowSize(rt.window, &dockW, &dockH);
    if (ed.resetLayout) gDock->resetDefault();
    if (gDockSaveRequested) {
      gDockSaveRequested = false;
      tool::logInfo(gDock->save(kDockLayoutFile) ? std::string("Layout das janelas salvo") : std::string("Nao foi possivel salvar o layout"));
    }
    if (!editor::helpState().pending.empty()) gDock->show(editor::dock_host::idOf(editor::dock_host::Kind::Help));
    editor::window_frame::setFloatArea({0.f, menuH, static_cast<float>(dockW), static_cast<float>(dockH) - menuH - statusH});
    {
      tool::CpuPassScope dockCpu(ed.gpuDev.get(), "ui:DockLayout");
      gDock->beginFrame({{0.f, menuH}, {static_cast<float>(dockW), static_cast<float>(dockH) - menuH - statusH}}, dockW, dockH);
      gInspectorBody = framedBody(p.inspector ? &p.inspector->chrome() : nullptr, dockShown(editor::dock_host::Kind::Inspector, ed.showInspector), dockW, dockH, 340.f, 520.f);
      gSettingsBody = framedBody(p.settings ? &p.settings->chrome() : nullptr, dockShown(editor::dock_host::Kind::Settings, ed.showSettings), dockW, dockH, 460.f, 480.f);
      gCodingBody = framedBody(p.coding ? &p.coding->chrome() : nullptr, dockShown(editor::dock_host::Kind::Coding, ed.showCoding), dockW, dockH, 640.f, 420.f);
    }
    gInspectorOrigin = gInspectorBody;
    gInspectorVisible = gInspectorBody;
    gInspectorFrame = gInspectorBody.h > 0.f;
    if (p.inspector && gInspectorFrame) {
      auto hooks = inspectorHooks(ed);
      hooks.editAnimGraph = [&ed] {
        if (const auto* an = ed.scene.world().get<ed_::AnimatorComp>(ed.selected)) { ed.animEditRequest = an->graph; ed.requestFrame(); }
      };
      hooks.editLocalSss = [&ed, &p] {
        if (!p.sss || !ed.scene.world().alive(ed.selected)) return;
        auto* sl = ed.scene.world().get<ed_::SssLocalComp>(ed.selected);
        if (!sl) {
          ed_::SssLocalComp init;
          init.curve = ed.sssCurve; init.curve.mode = 2; init.curve.enabled = true;
          ed.scene.world().add<ed_::SssLocalComp>(ed.selected, init);
          sl = ed.scene.world().get<ed_::SssLocalComp>(ed.selected);
        } else { sl->curve.mode = 2; sl->curve.enabled = true; }
        const auto* nm = ed.scene.world().get<ed_::Name>(ed.selected);
        p.sssLocalTarget = ed.selected;
        p.sss->editLocal(&sl->curve, (nm && nm->text[0] != '\0') ? std::string(nm->text) : std::string("Object"));
        ed.showSssCurve = true;
        ed.requestFrame();
      };
      static editor::inspector_cache::RebuildGate inspGate;
      static double lastPlayInspBuild = -1e9;
      static tool::Entity lastPlayInspEnt{};
      const bool cacheable = !editor::devFlags().inspectorCacheOff && ed.scene.world().alive(ed.selected) && !ed.isEntityManager(ed.selected);
      const std::uint64_t sig = cacheable ? inspectorSignature(ed, gInspectorBody.w, p.inspector->scrollY()) : 0ull;
      const bool force = gInspDirty || p.inspector->popupOpen() || p.inspector->labelsChanged() ||
                         gPanelRouter.pressOwner(editor::panel_router::kMousePointer) == editor::panel_router::kInspectorHandle;
      const double nowSec = static_cast<double>(SDL_GetTicksNS()) * 1e-9;
      const bool playThrottleOk = (!ed.playing && !mouseHeld) || force || ed.selected != lastPlayInspEnt || (nowSec - lastPlayInspBuild >= 0.10);
      if (!cacheable || (inspGate.needsRebuild(sig, force) && playThrottleOk)) {
        tool::CpuPassScope prepCpu(ed.gpuDev.get(), "ui:InspPrepare");
        p.inspector->prepare(inspectorContext(ed), std::move(hooks), gInspectorBody.w);
        if (cacheable) inspGate.built(inspectorSignature(ed, gInspectorBody.w, p.inspector->scrollY()));
        else inspGate.invalidate();
        lastPlayInspBuild = nowSec;
        lastPlayInspEnt = ed.selected;
      }
      gInspDirty = false;
    }
    gSettingsRect = gSettingsBody;
    gSettingsFrame = gSettingsBody.h > 0.f;
  }
  ed.resetLayout = false;
}

inline void render3dViewsAndWarmup(MainRuntime& rt, int gameViews) {
  auto& ed = rt.ed;
  const bool sceneVis = dockShown(editor::dock_host::Kind::Scene, ed.showScene);
  const bool gameVis = dockShown(editor::dock_host::Kind::Game, ed.showGame);
  const bool meshVis = dockShown(editor::dock_host::Kind::MeshEditor, ed.showEditMesh);
  static unsigned warmScene = ~0u;
  static int warmApi = -1, warmWait = 0, warmLeft = 0;
  if (warmScene != ed.sceneLoads || warmApi != ed.apiActive) { warmScene = ed.sceneLoads; warmApi = ed.apiActive; warmWait = 6; warmLeft = 3; }
  bool warmGame = false;
  if (gameVis || ed.playing || ed.apiActive == 0 || !ed.showGame || !gDock || rt.bench.active || rt.cfg.headless) {
    warmLeft = gameVis ? 0 : warmLeft;
  } else if (warmLeft > 0) {
    ed.requestFrame();
    if (warmWait > 0) --warmWait;
    else { --warmLeft; warmGame = true; }
  }
  ed.active3dViews = (sceneVis ? 1 : 0) + (gameVis || warmGame ? gameViews : 0) + (meshVis ? 1 : 0);
  ed.viewPolicyViews = (sceneVis ? 1 : 0) + (gameVis ? gameViews : 0);
  const bool benchNeedPixels = rt.bench.active && (editor::devFlags().benchImgHash || !editor::devFlags().benchImgDump.empty());
  ed.needViewPixels = benchNeedPixels;
  ed.skipGpuReadback = rt.bench.active && !benchNeedPixels;
  if (sceneVis) drawSceneWindow(ed, rt.renderer);
  if (gameVis) drawGameWindow(ed, rt.renderer, false);
  else if (warmGame && gGamePanel) {
    gGamePanel->setDock(gDock->model().contentRect(editor::dock_host::idOf(editor::dock_host::Kind::Game)));
    drawGameWindow(ed, rt.renderer, false);
    gGameFrame = false;
  }
  if (meshVis) drawMeshWindow(ed, rt.renderer);
  if (dockShown(editor::dock_host::Kind::SpriteEditor, ed.showSpriteEditor)) drawSpriteWindow(ed, rt.renderer);
}

inline void renderHeadlessBenchViews(MainRuntime& rt) {
  auto& ed = rt.ed;
  const auto& bo = rt.cfg.bo;
  if (!rt.bench.active || bo.benchRenderW <= 0) return;
  const int benchFrameIdx = rt.bench.renderFrame++;
  if (editor::devFlags().benchMoveOne) {
    static tool::Entity mover{};
    if (!ed.scene.world().alive(mover))
      ed.scene.world().eachRead<ed_::MeshRenderer, ed_::Transform>([&](tool::Entity e, const ed_::MeshRenderer&, const ed_::Transform&) { if (!ed.scene.world().alive(mover)) mover = e; });
    if (ed_::Transform* mt = ed.scene.world().get<ed_::Transform>(mover)) mt->pos[1] = 0.5f * static_cast<float>(benchFrameIdx % 7);
  }
  tool::Camera bc{};
  tool::PostFx benchFx = ed.sceneInfo.render.post;
  std::uint64_t benchLayerMask = ~0ull;
  if (bo.benchScene) {
    const auto pcams = ed.principalCameras();
    if (!pcams.empty()) {
      bc = ed.cameraFor(pcams[0]);
      if (const auto* cc = ed.scene.world().get<ed_::CameraComp>(pcams[0])) {
        benchLayerMask = cc->layerMask;
        benchFx = tool::combinePostFx(ed.sceneInfo.render.post, cc->post);
      }
    } else bc = ed.view.sceneCamera(ed.sceneInfo.render.drawDistance);
    if (bo.benchOrbit) {
      const float dx = bc.eye.x - bc.target.x, dz = bc.eye.z - bc.target.z;
      const float ang = static_cast<float>(benchFrameIdx) * 0.5f * 3.14159265f / 180.f;
      const float c = std::cos(ang), s = std::sin(ang);
      bc.eye.x = bc.target.x + dx * c - dz * s;
      bc.eye.z = bc.target.z + dx * s + dz * c;
    }
  } else bc = editor::benchCamera(rt.bench.camK, benchFrameIdx, bo.benchOrbit);
  int bw = bo.benchRenderW, bh = bo.benchRenderH;
  if (bo.benchResizeN > 0) { const int k = (rt.bench.renderFrame - 1) % bo.benchResizeN; bw = std::max(32, bo.benchRenderW - k * 3); bh = std::max(18, bo.benchRenderH - k * 2); }
  const float benchScale = ed.renderScaleNow();
  const bool benchFsr = ed.fsr1Usable() && benchScale < 1.f;
  const int brw = benchFsr ? std::max(64, static_cast<int>(static_cast<float>(bw) * benchScale)) : bw;
  const int brh = benchFsr ? std::max(36, static_cast<int>(static_cast<float>(bh) * benchScale)) : bh;
  ed.fsrOutW = benchFsr ? bw : 0; ed.fsrOutH = benchFsr ? bh : 0;
  const tool::u8* gameImg = ed.renderView(bc, brw, brh, editor::Zone::GameRender, &benchFx, 0, benchLayerMask);
  ed.fsrOutW = ed.fsrOutH = 0;
  if (editor::devFlags().benchSync && ed.apiActive != 0) ed.gpu.benchSync();
  const bool imgHash = editor::devFlags().benchImgHash, sceneToo = editor::devFlags().benchSceneView;
  const std::string imgDumpPrefix = editor::devFlags().benchImgDump;
  const char* imgDump = imgDumpPrefix.empty() ? nullptr : imgDumpPrefix.c_str();
  auto dumpPpm = [&](const std::string& path, const tool::u8* img) {
    if (FILE* f = std::fopen(path.c_str(), "wb")) {
      std::fprintf(f, "P6\n%d %d\n255\n", bw, bh);
      for (int y = 0; y < bh; ++y) for (int x = 0; x < bw; ++x) std::fwrite(img + (static_cast<std::size_t>(y) * bw + x) * 4, 1, 3, f);
      std::fclose(f);
    }
  };
  const bool lastMeasured = rt.bench.armed && rt.bench.ms.size() + 1 == static_cast<std::size_t>(bo.benchFrames);
  const bool prevMeasured = rt.bench.armed && rt.bench.ms.size() + 2 == static_cast<std::size_t>(bo.benchFrames);
  if (imgDump && prevMeasured && gameImg) dumpPpm(std::string(imgDump) + "_gameprev.ppm", gameImg);
  if (imgDump && lastMeasured && gameImg) dumpPpm(std::string(imgDump) + "_game.ppm", gameImg);
  if (imgHash || imgDump) {
    auto fnv = [](std::uint64_t h, const tool::u8* ptr, std::size_t n) { for (std::size_t k = 0; k < n; ++k) { h ^= ptr[k]; h *= 1099511628211ull; } return h; };
    if (gameImg && rt.bench.armed) rt.bench.imgHashGame = fnv(rt.bench.imgHashGame, gameImg, static_cast<std::size_t>(bw) * static_cast<std::size_t>(bh) * 4);
    if (sceneToo) {
      tool::Camera sc = bc; sc.eye = {sc.eye.x * 0.7f + 5.f, sc.eye.y * 0.9f, sc.eye.z * 0.7f}; sc.farZ = bc.farZ;
      const tool::u8* sceneImg = ed.renderView(sc, bw, bh, editor::Zone::SceneRender, nullptr);
      if (imgDump && prevMeasured && sceneImg) dumpPpm(std::string(imgDump) + "_sceneprev.ppm", sceneImg);
      if (imgDump && lastMeasured && sceneImg) dumpPpm(std::string(imgDump) + "_scene.ppm", sceneImg);
      if (sceneImg && rt.bench.armed) rt.bench.imgHashScene = fnv(rt.bench.imgHashScene, sceneImg, static_cast<std::size_t>(bw) * static_cast<std::size_t>(bh) * 4);
    }
  }
}

inline void drawPassCorePanels(MainRuntime& rt, int pass, double nowSec) {
  using DK = editor::dock_host::Kind;
  auto& ed = rt.ed;
  auto& p = rt.panels;
  const bool floatPass = pass == 1;
  auto onPass = [&](DK k) { return !editor::gameFullscreen().on() && (gDock && gDock->floating(editor::dock_host::idOf(k))) == floatPass; };
  { tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:views");
    drawViewPanelsPass(ed, rt.renderer, gameOnly(rt) ? !floatPass : onPass(DK::Game), !gameOnly(rt) && onPass(DK::Scene)); }
  drawMeshPass(ed, rt.renderer, onPass(DK::MeshEditor));
  drawSpritePass(ed, rt.renderer, onPass(DK::SpriteEditor));
  if (p.prof && onPass(DK::Profiler)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Profiler");
    if (p.prof->consumeExportRequest()) p.prof->beginExport(nowSec);
    const bool profVis = dockShown(DK::Profiler, ed.showProfiler);
    if (profVis || p.prof->exporting()) {
      if (p.prof->due(nowSec)) p.prof->refresh(nowSec, ed.prof, fillProfilerExtras(ed));
      p.prof->tickExport(nowSec);
    }
    if (profVis && !p.prof->draw(rt.renderer, rt.window)) { tool::logError(std::string("Profiler SpriteUI render failed: ") + SDL_GetError()); ed.showProfiler = false; }
    if (p.prof->consumeClose()) ed.showProfiler = false;
    if (p.prof->consumeHelp()) editor::openHelp("profiler");
  }
  if (p.hierarchy && onPass(DK::Hierarchy)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Hierarchy");
    const bool shown = dockShown(DK::Hierarchy, ed.showHierarchy);
    editor::hierarchy_panel::Requests requests;
    editor::hierarchy_panel::Source source = shown ? hierarchySource(ed) : editor::hierarchy_panel::Source{};
    if (!p.hierarchy->draw(rt.renderer, rt.window, shown, std::move(source), requests)) {
      tool::logError(std::string("Hierarchy SpriteUI render failed: ") + SDL_GetError());
      p.hierarchy.reset();
    }
    if (p.hierarchy && p.hierarchy->consumeClose()) ed.showHierarchy = false;
    if (p.hierarchy && p.hierarchy->consumeHelp()) editor::openHelp("hierarchy");
    applyHierarchyRequests(ed, requests);
  }
  {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "cpu:hotreload");
    std::string cppMsg;
    const int cr = ed.scriptHost.pollBackgroundBuild(&cppMsg);
    if (cr == 1) { ed.statusLine = cppMsg; tool::logInfo(cppMsg); if (ed.playing) ed.startScripts(); }
    else if (cr < 0) { ed.statusLine = cppMsg; tool::logError(cppMsg); }
    if (ed.apiActive != 0) {
      std::string shMsg;
      const int sr = ed.gpu.pollPbrHotReload(&shMsg);
      if (sr == 1) { ed.statusLine = shMsg; tool::logInfo(shMsg); }
      else if (sr < 0) { ed.statusLine = shMsg; tool::logError(shMsg); }
    }
  }
  if (p.coding && onPass(DK::Coding)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Coding");
    if (dockShown(DK::Coding, ed.showCoding)) {
      if (!p.coding->chrome().draw(rt.renderer, T("Coding"))) tool::logError(std::string("Coding frame render failed: ") + SDL_GetError());
      if (p.coding->chrome().consumeClose()) ed.showCoding = false;
      if (p.coding->chrome().consumeHelp()) editor::openHelp("script");
      if (!p.coding->drawBody(rt.renderer, gCodingBody, ed.project.root)) tool::logError(std::string("Coding render failed: ") + SDL_GetError());
    } else if (p.coding->chrome().visible()) p.coding->chrome().hide();
  }
}

inline void drawPassAssetsAndScenes(MainRuntime& rt, int pass) {
  using DK = editor::dock_host::Kind;
  auto& ed = rt.ed;
  auto& p = rt.panels;
  const bool floatPass = pass == 1;
  auto onPass = [&](DK k) { return !editor::gameFullscreen().on() && (gDock && gDock->floating(editor::dock_host::idOf(k))) == floatPass; };
  if (p.assets && onPass(DK::Assets) && dockShown(DK::Assets, ed.showAssets)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Assets");
    syncAssetsPanel(ed, *p.assets);
    auto& thumbs = materialThumbs();
    thumbs.beginFrame(static_cast<double>(SDL_GetTicks()) / 1000.0);
    const std::string projDir = ed.project.root.string();
    p.assets->view().setThumbProvider([&](const editor::assets_model::Item& it, float uv[4]) {
      if (it.kind == editor::AssetKind::Image) {
        const int islot = thumbs.getImage((ed.project.root / it.rel).string(), [&](int s, const std::uint8_t* px) { rt.uiRenderer.uploadMaterialThumb(rt.renderer, s, px); });
        if (islot < 0) return false;
        editor::material_preview::slotUv(islot, uv);
        return true;
      }
      if (it.kind != editor::AssetKind::Text || it.rel.rfind("Materials/", 0) != 0 || editor::material_asset::isShaderGraphFile(it.rel)) return false;
      const int slot = thumbs.get((ed.project.root / it.rel).string(), projDir, [&](int s, const std::uint8_t* px) { rt.uiRenderer.uploadMaterialThumb(rt.renderer, s, px); });
      if (slot < 0) return false;
      editor::material_preview::slotUv(slot, uv);
      return true;
    });
    std::vector<editor::assetsui::View::Action> assetsActs;
    int winW = 0, winH = 0;
    SDL_GetWindowSize(rt.window, &winW, &winH);
    if (!p.assets->draw(rt.renderer, static_cast<float>(winW), static_cast<float>(winH), assetsActs)) {
      tool::logError(std::string("Assets SpriteUI render failed: ") + SDL_GetError());
      p.assets.reset();
      ed.showAssets = false;
    } else {
      applyAssetsActions(ed, *p.assets, assetsActs);
      if (materialThumbs().imagesPending()) ed.requestFrame();
      if (!assetsActs.empty()) ed.requestFrame();
      if (p.assets && p.tipLayer) {
        float amx = 0.f, amy = 0.f;
        SDL_GetMouseState(&amx, &amy);
        if (gPanelRouter.mayReceive(editor::panel_router::kAssetsHandle, amx, amy))
          for (const auto& t : p.assets->view().tips()) p.tipLayer->tip.target(t.x, t.y, t.w, t.h, t.text.c_str());
        const auto ar = p.assets->rect();
        if (p.tipLayer->tip.stillSeconds() < editor::tooltip::kDelay && amx >= ar.position.x && amy >= ar.position.y &&
            amx < ar.position.x + ar.size.x && amy < ar.position.y + ar.size.y) ed.requestFrame();
      }
    }
  }
  if (p.scenes && onPass(DK::Scenes) && dockShown(DK::Scenes, ed.showScenes)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Scenes");
    syncScenesPanel(ed, *p.scenes);
    std::vector<editor::scenesui::View::Action> scenesActs;
    int winW = 0, winH = 0;
    SDL_GetWindowSize(rt.window, &winW, &winH);
    if (!p.scenes->draw(rt.renderer, static_cast<float>(winW), static_cast<float>(winH), scenesActs)) {
      tool::logError(std::string("Scenes SpriteUI render failed: ") + SDL_GetError());
      p.scenes.reset(); gScenesPanel = nullptr; ed.showScenes = false;
    } else {
      applyScenesActions(ed, *p.scenes, scenesActs);
      if (p.scenes->needsFrame() || !scenesActs.empty()) ed.requestFrame();
    }
  }
}

inline void drawPassNodeAndGraphPanels(MainRuntime& rt, int pass) {
  using DK = editor::dock_host::Kind;
  auto& ed = rt.ed;
  auto& p = rt.panels;
  const bool floatPass = pass == 1;
  auto onPass = [&](DK k) { return !editor::gameFullscreen().on() && (gDock && gDock->floating(editor::dock_host::idOf(k))) == floatPass; };
  int nw = 0, nh = 0;
  SDL_GetWindowSize(rt.window, &nw, &nh);
  if (p.narrative && onPass(DK::Narrative)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Narrative");
    if (dockShown(DK::Narrative, ed.showNarrative)) {
      if (!p.narrative->draw(rt.renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Narrative render failed: ") + SDL_GetError());
      if (p.narrative->chrome().consumeClose()) ed.showNarrative = false;
      if (p.narrative->chrome().consumeHelp()) editor::openHelp("narrative");
    } else if (p.narrative->chrome().visible()) p.narrative->chrome().hide();
  }
  if (p.animGraph && onPass(DK::AnimGraph)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:AnimGraph");
    if (!ed.animEditRequest.empty()) {
      std::string text;
      const bool exists = editor::readTextFile(ed.project.resolve(ed.animEditRequest), text);
      p.animGraph->open(ed.animEditRequest, text, exists);
      ed.animEditRequest.clear();
      ed.showAnimGraph = true;
    }
    std::string saveRel, saveText;
    if (p.animGraph->consumeSave(saveRel, saveText)) {
      const bool ok = editor::writeTextFile(ed.project.resolve(saveRel), saveText);
      if (ok) ed.dropAnimGraph(saveRel);
      p.animGraph->setStatus(ok ? std::string(T("Saved ")) + saveRel : std::string(T("Could not write ")) + saveRel);
    }
    if (dockShown(DK::AnimGraph, ed.showAnimGraph)) {
      if (!p.animGraph->draw(rt.renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Animator Graph render failed: ") + SDL_GetError());
      if (p.animGraph->chrome().consumeClose()) ed.showAnimGraph = false;
    } else if (p.animGraph->chrome().visible()) p.animGraph->chrome().hide();
  }
  if (p.shaderGraph && onPass(DK::ShaderGraph)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:ShaderGraph");
    if (!ed.shaderGraphEditRequest.empty()) {
      p.shaderGraph->setBaseDir(ed.project.root.string());
      p.shaderGraph->openFile(ed.shaderGraphEditRequest);
      ed.shaderGraphEditRequest.clear();
      ed.showShaderGraph = true;
      if (gDock) gDock->show(editor::dock_host::idOf(DK::ShaderGraph));
    }
    if (dockShown(DK::ShaderGraph, ed.showShaderGraph)) {
      p.shaderGraph->setBaseDir(ed.project.root.string());
      if (!p.shaderGraph->draw(rt.renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Shader Nodes render failed: ") + SDL_GetError());
      if (p.shaderGraph->chrome().consumeClose()) ed.showShaderGraph = false;
      if (p.shaderGraph->chrome().consumeHelp()) editor::openHelp("shadergraph");
    } else if (p.shaderGraph->chrome().visible()) { p.shaderGraph->releaseKeyboard(); p.shaderGraph->chrome().hide(); }
  }
  if (p.fluid && onPass(DK::Fluid)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Fluid");
    static Uint64 fluidLast = SDL_GetTicksNS();
    const Uint64 fluidNow = SDL_GetTicksNS();
    if (dockShown(DK::Fluid, ed.showFluid)) {
      p.fluid->tick(static_cast<float>(std::min<double>(0.05, static_cast<double>(fluidNow - fluidLast) * 1e-9)));
      if (p.fluid->running()) ed.requestFrame();
      if (!p.fluid->draw(rt.renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Fluid render failed: ") + SDL_GetError());
      if (p.fluid->chrome().consumeClose()) ed.showFluid = false;
      if (p.fluid->chrome().consumeHelp()) editor::openHelp("fluid");
    } else if (p.fluid->chrome().visible()) p.fluid->chrome().hide();
    fluidLast = fluidNow;
  }
  if (p.sss && onPass(DK::SssCurve)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:SssCurve");
    if (p.sss->isLocal() && !ed.scene.world().alive(p.sssLocalTarget)) { p.sss->editWorld(); p.sssLocalTarget = tool::Entity{}; }
    if (dockShown(DK::SssCurve, ed.showSssCurve)) {
      if (!p.sss->draw(rt.renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Subsurface render failed: ") + SDL_GetError());
      if (p.sss->chrome().consumeClose()) ed.showSssCurve = false;
      if (p.sss->chrome().consumeHelp()) editor::openHelp("sss");
    } else if (p.sss->chrome().visible()) p.sss->chrome().hide();
  }
}

inline void drawPassToolsAndInspector(MainRuntime& rt, int pass) {
  using DK = editor::dock_host::Kind;
  auto& ed = rt.ed;
  auto& p = rt.panels;
  const bool floatPass = pass == 1;
  auto onPass = [&](DK k) { return !editor::gameFullscreen().on() && (gDock && gDock->floating(editor::dock_host::idOf(k))) == floatPass; };
  if (p.help && onPass(DK::Help)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Help");
    editor::HelpState& help = editor::helpState();
    if (!help.pending.empty()) { p.help->openTopic(help.pending); help.pending.clear(); }
    if (dockShown(DK::Help, help.open)) {
      if (!p.help->draw(rt.renderer, rt.window, true, editor::helpLanguage())) { tool::logError(std::string("Help SpriteUI render failed: ") + SDL_GetError()); p.help.reset(); }
      else { if (p.help->chrome().consumeClose()) help.open = false; if (p.help->chrome().consumeHelp()) p.help->openTopic("start"); }
    } else if (p.help->chrome().visible()) p.help->chrome().hide();
  }
  if (p.testMap && onPass(DK::TestMap)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:TestMap");
    editor::TestMapState& testMap = editor::testMapState();
    if (dockShown(DK::TestMap, testMap.open)) {
      if (!p.testMap->draw(rt.renderer, rt.window, true, testMap.side, editor::I18n::get().code())) { tool::logError(std::string("Test map SpriteUI render failed: ") + SDL_GetError()); p.testMap.reset(); }
      else { if (p.testMap->chrome().consumeClose()) testMap.open = false; if (p.testMap->chrome().consumeHelp()) editor::openHelp("start"); }
    } else if (p.testMap->chrome().visible()) p.testMap->chrome().hide();
    if (p.testMapGenerate) { p.testMapGenerate = false; tool::logInfo("Test map: " + std::to_string(ed.generateChunkMap(testMap.side)) + " chunks"); }
  }
  if (p.editorInfo && floatPass && !gameOnly(rt)) {
    if (ed.showEditorInfo && !p.editorInfoWasOpen) p.editorInfo->open(ed.projSettings);
    p.editorInfoWasOpen = ed.showEditorInfo;
    if (ed.showEditorInfo) {
      std::vector<editor::infoui::View::Action> eiActs;
      int ew = 0, eh = 0; SDL_GetWindowSize(rt.window, &ew, &eh);
      if (!p.editorInfo->draw(rt.renderer, static_cast<float>(ew), static_cast<float>(eh), eiActs)) tool::logError(std::string("Editor info SpriteUI render failed: ") + SDL_GetError());
      else applyEditorInfoActions(ed, *p.editorInfo, eiActs);
    }
  }
  if (p.settings && onPass(DK::Settings)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Settings");
    if (!p.settings->chrome().draw(rt.renderer, T("Settings"))) tool::logError(std::string("Settings frame render failed: ") + SDL_GetError());
    if (p.settings->chrome().consumeClose()) ed.showSettings = false;
    if (p.settings->chrome().consumeHelp()) editor::openHelp("settings");
    const bool shown = ed.showSettings && gSettingsFrame;
    editor::settings_changes::Requests requests;
    if (shown) applyPendingConfigPick(ed);
    const editor::settings_panel::Values values = shown ? settingsValues(ed, p.settings.get()) : editor::settings_panel::Values{};
    if (!p.settings->draw(rt.renderer, gSettingsRect, shown, values, requests)) { tool::logError(std::string("Settings SpriteUI render failed: ") + SDL_GetError()); p.settings.reset(); }
    else if (p.settings->needsFrame()) ed.requestFrame();
    if (p.settings && p.tipLayer && shown) {
      float mx = 0.f, my = 0.f; SDL_GetMouseState(&mx, &my);
      if (p.settings->overlayOpen()) p.tipLayer->tip.suppress();
      if (gPanelRouter.mayReceive(editor::panel_router::kSettingsHandle, mx, my))
        for (const auto& t : p.settings->tips()) p.tipLayer->tip.target(t.x, t.y, t.w, t.h, t.text.c_str());
      if (p.tipLayer->tip.stillSeconds() < editor::tooltip::kDelay && p.settings->containsPoint(mx, my)) ed.requestFrame();
    }
    SettingsEditorTarget target{ed};
    editor::settings_changes::ApplyChanges(target, requests);
  }
  if (p.inspector && onPass(DK::Inspector)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Inspector");
    if (!p.inspector->chrome().draw(rt.renderer, T("Inspector"))) tool::logError(std::string("Inspector frame render failed: ") + SDL_GetError());
    if (p.inspector->chrome().consumeClose()) ed.showInspector = false;
    if (p.inspector->chrome().consumeHelp()) editor::openHelp("objects");
    const bool shown = ed.showInspector && gInspectorFrame;
    if (!p.inspector->draw(rt.renderer, gInspectorOrigin, gInspectorVisible, shown)) {
      tool::logError(std::string("Inspector SpriteUI render failed: ") + SDL_GetError()); p.inspector.reset(); gInspectorPanel = nullptr;
    } else if (p.tipLayer && shown) {
      float imx = 0.f, imy = 0.f; SDL_GetMouseState(&imx, &imy);
      if (!gPanelRouter.coveredBySui(imx, imy)) p.inspector->registerTips(p.tipLayer->tip);
      if (p.tipLayer->tip.stillSeconds() < editor::tooltip::kDelay &&
          imx >= gInspectorVisible.x && imy >= gInspectorVisible.y && imx < gInspectorVisible.x + gInspectorVisible.w &&
          imy < gInspectorVisible.y + gInspectorVisible.h) ed.requestFrame();
    }
  }
}

inline void drawPassConsoleAndFooterTools(MainRuntime& rt, int pass) {
  using DK = editor::dock_host::Kind;
  auto& ed = rt.ed;
  auto& p = rt.panels;
  const bool floatPass = pass == 1;
  auto onPass = [&](DK k) { return !editor::gameFullscreen().on() && (gDock && gDock->floating(editor::dock_host::idOf(k))) == floatPass; };
  if (p.console && onPass(DK::Console)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Console");
    const editor::console_panel::Source source{ed.console, ed.consoleSerial, tool::debug().count(tool::Severity::Error), tool::debug().count(tool::Severity::Warning)};
    editor::console_panel::Requests requests;
    if (!p.console->draw(rt.renderer, rt.window, dockShown(DK::Console, ed.showConsole), source, requests)) { tool::logError(std::string("Console SpriteUI render failed: ") + SDL_GetError()); ed.showConsole = false; }
    if (requests.close) ed.showConsole = false;
    if (!requests.help.empty()) editor::openHelp(requests.help);
    applyConsoleRequests(ed, requests);
  }
  if (p.inputMap && onPass(DK::InputMap)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:InputMap");
    if (!p.inputMap->draw(rt.renderer, rt.window, ed, dockShown(DK::InputMap, ed.showInputMap))) { tool::logError(std::string("Input map SpriteUI render failed: ") + SDL_GetError()); p.inputMap.reset(); }
    else { if (p.inputMap->chrome().consumeClose()) ed.showInputMap = false; if (p.inputMap->chrome().consumeHelp()) editor::openHelp("inputmap"); }
  }
  if (p.node && onPass(DK::Node)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Node");
    if (!ed.showNode || !ed.scene.world().alive(ed.isolatedRoot)) ed.isolatedRoot = tool::Entity{};
    if (!p.node->draw(rt.renderer, rt.window, dockShown(DK::Node, ed.showNode), nodeSource(ed))) { tool::logError(std::string("Node SpriteUI render failed: ") + SDL_GetError()); p.node.reset(); }
    else { if (p.node->chrome().consumeClose()) { ed.showNode = false; ed.isolatedRoot = tool::Entity{}; } if (p.node->chrome().consumeHelp()) editor::openHelp("node"); }
  }
  if (p.exportUi && onPass(DK::Export)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Export");
    auto& ex = ed.projSettings.exportPreset;
    if (!editor::platformAvailable(ex.platform) && ex.platform != editor::settings_model::kAndroidPlatformIndex)
      for (int i = 0; i < static_cast<int>(editor::kExportPlatforms.size()); ++i) if (editor::platformAvailable(i)) { ex.platform = i; break; }
    p.exportUi->setPreset(&ex);
    if (!p.exportUi->draw(rt.renderer, rt.window, dockShown(DK::Export, ed.showExport), ex.platform, ed.projSettings.missingInfo(), editor::I18n::get().code())) {
      tool::logError(std::string("Export SpriteUI render failed: ") + SDL_GetError()); p.exportUi.reset();
    } else {
      p.exportUi->update(ed, p.exportRequested);
      if (p.exportUi->chrome().consumeClose()) ed.showExport = false;
      if (p.exportUi->chrome().consumeHelp()) editor::openHelp("export");
    }
  }
  if (p.mcp && onPass(DK::McpServer)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:McpServer");
    editor::ConsoleHost& ch = editor::consoleHostOf(ed);
    editor::mcp_panel::State st;
    st.serverRunning = ch.serverRunning(); st.pipeName = ch.serverRunning() ? ch.pipeName() : std::string();
    st.autoStart = ed.autoStartConsoleServer; st.readOnly = ed.mcpReadOnly;
    st.projectPath = ed.project.root.string(); st.exePath = editor::mcp_panel::defaultExePath(); st.language = editor::I18n::get().code();
    if (!p.mcp->draw(rt.renderer, rt.window, dockShown(DK::McpServer, ed.showMcpServer), st)) { tool::logError(std::string("MCP Server SpriteUI render failed: ") + SDL_GetError()); p.mcp.reset(); }
    else { if (p.mcp->chrome().consumeClose()) ed.showMcpServer = false; if (p.mcp->chrome().consumeHelp()) editor::openHelp("start"); }
  }
  if (!floatPass && gDock && !gameOnly(rt)) { tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:dock tabs"); gDock->overlayDockedTabs(rt.renderer); }
}

inline void drawMainOverlaysAndCursor(MainRuntime& rt, double nowSec) {
  auto& ed = rt.ed;
  auto& p = rt.panels;
  if (gScriptPanel && !gameOnly(rt) && !gScriptPanel->render(rt.renderer, rt.window, ed, SDL_GetTicks() / 1000.0))
    tool::logError(std::string("Script render failed: ") + SDL_GetError());
  if (p.status && !gameOnly(rt)) {
    int vw = 0, vh = 0; SDL_GetWindowSize(rt.window, &vw, &vh);
    if (!p.status->draw(rt.renderer, statusBarInfo(ed), [](const char* s) { return T(s); }, nowSec, static_cast<float>(vw), static_cast<float>(vh), editor::ui_style::barHeight())) {
      tool::logError(std::string("Status bar SpriteUI render failed: ") + SDL_GetError()); p.status.reset();
    }
  }
  if (p.menu && !gameOnly(rt)) {
    std::vector<editor::mainmenu::Request> menuRequests;
    p.menu->setState(editor::menuStateOf(ed), [](const char* text) { return T(text); });
    if (!p.menu->draw(rt.renderer, rt.window, editor::ui_style::barHeight(), menuRequests)) {
      tool::logError(std::string("Menu bar SpriteUI render failed: ") + SDL_GetError()); p.menu.reset();
    }
    if (!menuRequests.empty()) {
      editor::MenuActionHooks menuHooks;
      if (gModal) {
        menuHooks.openPrompt = [](SDL_Window* w, std::string title, std::string msg, std::string def,
                                  std::string ok, std::string cancel, std::function<void(const std::string&)> onOk) {
          if (gModal) gModal->openPrompt(w, std::move(title), std::move(msg), std::move(def), std::move(ok), std::move(cancel), std::move(onOk));
        };
        menuHooks.openConfirm = modalConfirm();
      }
      menuHooks.beginNewScene = [] { if (gScenesPanel) gScenesPanel->beginNew(); };
      menuHooks.requestSaveLayout = [] { gDockSaveRequested = true; };
      for (const editor::mainmenu::Request& request : menuRequests)
        editor::applyMenuRequest(ed, rt.quitState.wants, rt.window, !rt.cfg.headless && rt.cfg.bo.maxFrames <= 0 && !rt.cfg.playerMode, request, menuHooks);
    }
  }
  if (!rt.cfg.headless && !gameOnly(rt) && ed.showSpriteUiDiagnostics) {
    const auto stats = ed.prof.stats();
    if (!rt.spriteUiDiagnostics.draw(rt.renderer, rt.window, ed.showSpriteUiDiagnostics, stats.fps,
                                     ed.prof.cur[static_cast<int>(editor::Zone::SceneRender)],
                                     ed.prof.cur[static_cast<int>(editor::Zone::PostFx)])) {
      tool::logError(std::string("SpriteUI diagnostics render failed: ") + SDL_GetError()); ed.showSpriteUiDiagnostics = false;
    }
  }
  float mouseX = 0.f, mouseY = 0.f; SDL_GetMouseState(&mouseX, &mouseY);
  const bool textFieldHovered = !gameOnly(rt) && SDL_GetMouseFocus() == rt.window && (
      (p.hierarchy && ed.showHierarchy && p.hierarchy->wantsTextCursor(mouseX, mouseY)) ||
      (p.console && ed.showConsole && p.console->wantsTextCursor(mouseX, mouseY)) ||
      (p.inspector && ed.showInspector && gInspectorFrame && p.inspector->wantsTextCursor(mouseX, mouseY)) ||
      (p.coding && ed.showCoding && p.coding->wantsTextCursor(mouseX, mouseY)) ||
      (p.help && editor::helpState().open && p.help->wantsTextCursor(mouseX, mouseY)));
  if (textFieldHovered && p.spriteTextCursor) {
    if (SDL_GetCursor() != p.spriteTextCursor && !SDL_SetCursor(p.spriteTextCursor) && !p.cursorWarningLogged) {
      tool::logWarn(std::string("Could not activate text cursor: ") + SDL_GetError()); p.cursorWarningLogged = true;
    }
  } else if (SDL_Cursor* defCur = SDL_GetDefaultCursor(); SDL_GetCursor() != defCur && !SDL_SetCursor(defCur) && !p.cursorWarningLogged) {
    tool::logWarn(std::string("Could not restore default cursor: ") + SDL_GetError()); p.cursorWarningLogged = true;
  }
  {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:overlays");
    if (p.tipLayer && !gameOnly(rt)) {
      int tw = 0, th = 0; SDL_GetWindowSize(rt.window, &tw, &th);
      editor::tooltip::Tooltip* sceneTip = (p.scenes && ed.showScenes) ? &p.scenes->view().tooltip() : nullptr;
      if (!p.tipLayer->draw(rt.renderer, static_cast<float>(tw), static_cast<float>(th), sceneTip)) tool::logError(std::string("Tooltip render failed: ") + SDL_GetError());
    }
    if (gDock && !gameOnly(rt)) gDock->overlayDrag(rt.renderer);
    if (p.hierarchy && !gameOnly(rt) && !p.hierarchy->drawMenus(rt.renderer)) tool::logError(std::string("Hierarchy menu render failed: ") + SDL_GetError());
    if (p.inspector && !gameOnly(rt) && !p.inspector->drawPopups(rt.renderer)) tool::logError(std::string("Inspector popup render failed: ") + SDL_GetError());
    if (p.settings && !gameOnly(rt) && !p.settings->drawPopups(rt.renderer)) tool::logError(std::string("Settings popup render failed: ") + SDL_GetError());
    if (gModal && gModal->isOpen()) {
      int mw = 0, mh = 0; SDL_GetWindowSize(rt.window, &mw, &mh);
      (void)gModal->draw(rt.renderer, static_cast<float>(mw), static_cast<float>(mh));
    }
    if (!rt.splash.done() && !rt.splashOverlay.draw(rt.renderer, rt.window, rt.uiRenderer, rt.uiText, rt.splash))
      tool::logError(std::string("Splash render failed: ") + SDL_GetError());
  }
  if (editor::uianim::anim().busy()) ed.requestFrame();
}

inline void presentMainFrame(MainRuntime& rt, editor::ZoneTimer& zone) {
  auto& ed = rt.ed;
  const bool wantShot = !rt.cfg.bo.screenshotPath.empty() && rt.cfg.bo.maxFrames > 0 && rt.frame + 1 >= rt.cfg.bo.maxFrames;
  if (rt.uiGpu) {
    const auto bg = editor::palette::active().panel;
    const float cr = static_cast<float>(static_cast<Uint8>(bg.r * 255)) / 255.f;
    const float cg = static_cast<float>(static_cast<Uint8>(bg.g * 255)) / 255.f;
    const float cb = static_cast<float>(static_cast<Uint8>(bg.b * 255)) / 255.f;
    { tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:flush (total)"); rt.uiGpu->flush(cr, cg, cb); }
    const auto grab = [&](editor::shot::Pixels& px) { return rt.uiGpu->captureOffscreen(cr, cg, cb, px.rgba, px.w, px.h); };
    if (wantShot) (void)editor::shot::save(rt.cfg.bo.screenshotPath, grab);
    editor::shot::request().serve(grab);
    zone.restart(editor::Zone::Present);
    ed.endRenderStatsFrame();
    { tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:endFrame"); rt.uiGpu->endFrame(); }
    if (tool::passCpuLog().perFrame() && ed.gpuDev) {
      const auto pt = ed.gpuDev->presentTimes();
      tool::passCpuLog().add("present:flush", pt.flush);
      tool::passCpuLog().add("present:swap", pt.swap);
      if (pt.postFlush > 0.0) tool::passCpuLog().add("present:postFlush", pt.postFlush);
      tool::passCpuLog().add("present:gpu wait", pt.gpuWait);
      tool::passCpuLog().add("present:finish", pt.finish);
      if (ed.gpuDev->gpuTimersEnabled()) {
        double sum = 0;
        for (const auto& z : ed.gpuDev->gpuZones()) { sum += z.second; tool::passCpuLog().addFrame("gpu:" + z.first, z.second); }
        tool::passCpuLog().addFrame("gpu:passes", sum);
      }
    }
  } else {
    const auto grab = [&](editor::shot::Pixels& px) { return editor::shot::readRenderer(rt.renderer, px); };
    if (wantShot) (void)editor::shot::save(rt.cfg.bo.screenshotPath, grab);
    editor::shot::request().serve(grab);
    zone.restart(editor::Zone::Present);
    ed.endRenderStatsFrame();
    SDL_RenderPresent(rt.renderer);
  }
  editor::frameInput().endFrame();
  zone.stop();
}

inline void stepFpsLimiterAndStartupLog(MainRuntime& rt, Uint64 frameStart) {
  auto& ed = rt.ed;
  const auto gapEndT0 = editor::FrameProfiler::Clock::now();
  const float gapEndW0 = ed.prof.waitMs;
  tool::debug().endFrame();
  {
    static editor::PerfWarnings perfWarn;
    static unsigned seenLoads = 0;
    if (ed.sceneLoads != seenLoads) { seenLoads = ed.sceneLoads; perfWarn.quietFor(240); }
    tool::CpuPassScope cs(ed.gpuDev.get(), "perf warnings");
    perfWarn.check(ed.prof);
  }
  const bool wantTimer1ms = !rt.osPerf.timer1ms && ed.fpsMode >= 1 && ed.fpsMode <= 3 && !rt.cfg.headless;
  rt.fpsTimer1ms.set(wantTimer1ms);
  static bool prevOverranCap = false;
  if (ed.fpsMode >= 1 && ed.fpsMode <= 3 && !rt.cfg.headless) {
    static const Uint64 target[4] = {0, 1000000000ull / 30, 1000000000ull / 60, 1000000000ull / 120};
    const Uint64 capNs = target[ed.fpsMode], nowBeforeWait = SDL_GetTicksNS();
    if (capNs == 0) { prevOverranCap = false; rt.fpsLimiter.reset(); }
    else {
      const Uint64 activeNs = nowBeforeWait >= frameStart ? (nowBeforeWait - frameStart) : 0ull;
      if (activeNs > capNs) { prevOverranCap = true; rt.fpsLimiter.reset(); }
      else if (prevOverranCap) { prevOverranCap = false; rt.fpsLimiter.reset(); }
      else {
        const Uint64 deadlineNs = rt.fpsLimiter.next(frameStart, nowBeforeWait, capNs);
        if (nowBeforeWait < deadlineNs) {
          const auto waitStart = editor::FrameProfiler::Clock::now();
          static HighResWaitTimer hiTimer;
          const bool has1msTimer = rt.osPerf.timer1ms || rt.fpsTimer1ms.active();
          const Uint64 coarseMargin = hiTimer.h ? 800000ull : (has1msTimer ? 2000000ull : 16000000ull);
          const Uint64 now0 = SDL_GetTicksNS();
          const Uint64 waitNs = (deadlineNs > now0) ? (deadlineNs - now0) : 0ull;
          if (waitNs > coarseMargin) {
            const Uint64 dur = waitNs - coarseMargin;
            if (!hiTimer.sleepNs(dur)) SDL_DelayNS(dur);
          }
          while (SDL_GetTicksNS() < deadlineNs) {
#ifdef _WIN32
            SwitchToThread();
#endif
          }
          ed.prof.addWait(std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - waitStart).count());
        }
      }
    }
  } else { prevOverranCap = false; rt.fpsLimiter.reset(); }
  {
    static std::string firstFrames;
    static const auto tOpen = std::chrono::steady_clock::now();
    if (rt.frame < 60) firstFrames += (rt.frame ? " " : "") + std::to_string(static_cast<int>((SDL_GetTicksNS() - frameStart) / 1000000ull));
    if (rt.frame == 59 || (rt.cfg.bo.maxFrames > 0 && rt.frame + 1 >= rt.cfg.bo.maxFrames && rt.frame < 59))
      tool::logInfo("Startup: ms dos primeiros " + std::to_string(rt.frame + 1) + " quadros: " + firstFrames +
                    " (desde o laco: " + std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tOpen).count())) + " ms)");
  }
  ed.prof.add(editor::Zone::LoopGap, std::max(0.f, std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - gapEndT0).count() - (ed.prof.waitMs - gapEndW0)));
}

inline void stepMainBenchMetrics(MainRuntime& rt, Uint64 frameStart) {
  editor::ZoneTimer benchZone(rt.ed.prof, editor::Zone::LoopGap);
  auto& ed = rt.ed;
  auto& b = rt.bench;
  const auto& bo = rt.cfg.bo;
  ++rt.frame;
  if (bo.maxFrames > 0 && rt.frame >= bo.maxFrames) rt.quit = true;
  if (!b.active || !rt.cfg.consoleScript.empty()) return;
  bool armed = false;
  ed.scene.world().each<editor::SpawnerComp>([&](tool::Entity, editor::SpawnerComp& s) { if (s.armed) armed = true; });
  if (armed) b.armed = true;
  if ((bo.voxelCount > 0 || bo.terrainPlanes > 0 || bo.cloudsCount > 0) && rt.frame == 10) b.armed = true;
  if (bo.instanceCount > 0 || bo.crowdCount > 0) b.armed = true;
  if (bo.benchScene && rt.frame == 1) b.armed = true;
  if (armed) { if (b.spawnFrames == 0) b.spawnStartNs = frameStart; ++b.spawnFrames; b.spawnEndNs = SDL_GetTicksNS(); }
  if (b.armed && !armed && b.warmupLeft > 0) { --b.warmupLeft; return; }
  if (!b.armed || armed) return;
  const auto& ps = ed.play.world.stats;
  if (b.ms.empty()) b.upload0 = ed.gpu.batchCbUploads();
  if (ps.steps > 0) { if (!b.physHaveStart) { b.physStart = ps; b.physHaveStart = true; } b.physEnd = ps; }
  const double frameMs = static_cast<double>(SDL_GetTicksNS() - frameStart) / 1e6;
  const double cpuWorkMs = std::max(0.0, frameMs - static_cast<double>(ed.prof.waitMs) - static_cast<double>(ed.prof.cur[static_cast<int>(editor::Zone::Present)]));
  b.ms.push_back(frameMs); b.minMs = std::min(b.minMs, frameMs); b.cpuWorkSum += cpuWorkMs; b.cpuWorkMax = std::max(b.cpuWorkMax, cpuWorkMs);
  for (size_t z = 0; z < b.zoneMs.size(); ++z) b.zoneMs[z] += ed.prof.cur[z];
  if (ed.gpuDev && ed.gpuDev->gpuTimersEnabled())
    for (const auto& z : ed.gpuDev->gpuZones()) { auto& acc = b.gpuZones[z.first]; acc.first += z.second; ++acc.second; }
  b.phys.integrate += ps.integrateMs; b.phys.prepare += ps.prepareMs; b.phys.broad += ps.broadphaseMs;
  b.phys.narrow += ps.narrowphaseMs; b.phys.solver += ps.solverMs; b.phys.ccd += ps.ccdMs; b.phys.finish += ps.finishMs;
  b.phys.steps += ps.steps; b.phys.awake += ps.awake; b.phys.pairs += ps.pairs; b.phys.contacts += ps.contacts;
  if (ps.hitStepLimit) ++b.phys.stepLimitFrames;
  if (b.csv) {
    std::fprintf(b.csv, "%zu,%.3f", b.ms.size(), b.ms.back());
    for (size_t z = 0; z < b.zoneMs.size(); ++z) std::fprintf(b.csv, ",%.3f", ed.prof.cur[z]);
    std::fprintf(b.csv, ",%d,%d,%d,%d,%d\n", ps.steps, ps.awake, ps.pairs, ps.contacts, ps.colorsUsed);
  }
  if (b.ms.size() < static_cast<size_t>(bo.benchFrames)) return;
  if (b.csv) { std::fclose(b.csv); b.csv = nullptr; }
  BenchRun run;
  run.what = bo.benchScene ? ("scene '" + ed.sceneInfo.name + "'")
           : bo.ecsCount > 0 ? std::to_string(bo.ecsCount) + " spheres"
           : bo.instanceCount > 0 ? std::to_string(b.instancesMade) + " instances"
           : bo.crowdCount > 0 ? std::to_string(bo.crowdCount) + " crowd proxies"
           : bo.terrainPlanes > 0 ? (std::to_string(bo.terrainPlanes) + " terrain tiles (" + std::to_string(bo.terrainTris) + " tris)")
           : bo.cloudsCount > 0 ? (std::to_string(bo.cloudsCount) + " volumetric clouds")
           : std::to_string(bo.voxelCount) + " voxel chunks";
  run.ms = b.ms; run.zoneMs = b.zoneMs; run.gpuZones = b.gpuZones; run.phys = b.phys;
  run.physStart = b.physStart; run.physEnd = b.physEnd;
  run.spawnFrames = b.spawnFrames; run.spawnStartNs = b.spawnStartNs; run.spawnEndNs = b.spawnEndNs;
  run.warmup = bo.benchWarmup; run.dt = bo.benchDt; run.frames = rt.frame; run.uploadStart = b.upload0;
  run.renderW = bo.benchRenderW; run.renderH = bo.benchRenderH; run.orbit = bo.benchOrbit; run.fxBench = rt.cfg.fxBench;
  run.minMs = b.ms.empty() ? 0.0 : b.minMs;
  run.cpuWorkAvgMs = b.ms.empty() ? 0.0 : b.cpuWorkSum / static_cast<double>(b.ms.size());
  run.cpuWorkMaxMs = b.cpuWorkMax;
  run.gpuDrawCalls = ed.renderFrameStats.backendTotal().backendDrawCalls;
  run.sceneObjectsDrawn = ed.prof.counters.draws;
  run.ramMB = editor::processMemoryMB();
  ed.prof.sys.wait();
  const auto& sysSnap = ed.prof.sys.get();
  run.vramOk = sysSnap.vramOk; run.vramUsedMB = sysSnap.vramUsedMB; run.vramBudgetMB = sysSnap.vramBudgetMB;
  run.warnings = tool::debug().count(tool::Severity::Warning); run.errors = tool::debug().count(tool::Severity::Error);
  printBenchReport(run, ed);
  rt.quit = true;
}

inline void renderEditorFrame(MainRuntime& rt, Uint64 frameStart, editor::ZoneTimer& zone) {
  auto& ed = rt.ed;
  auto& p = rt.panels;
  const auto panelsStart = editor::FrameProfiler::Clock::now();
  editor::FrameInput& frameIn = editor::frameInput();
  frameIn.refresh();
  frameIn.typing = SDL_TextInputActive(rt.window);
  frameIn.dt = std::min(0.1f, static_cast<float>(rt.frameClock.dt()));
  rt.splash.advance(frameIn.dt);
  if (!rt.splash.done()) ed.requestFrame();
  if (rt.cfg.headless) editor::uianim::setEnabled(false);
  editor::uianim::anim().beginFrame(frameIn.dt);
  if (rt.frame < 3) editor::palette::fade().init = false;
  const bool themeFading = editor::palette::tickFade(frameIn.dt);
  const bool mouseHeld = frameIn.held[0];
  const bool deleteHeld = SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_DELETE] != 0;
  ed.undoTick(mouseHeld || deleteHeld || ed.view.freeFly);
  ed.emDeferStaticBatch = !ed.playing && mouseHeld;
  if (ed.lib.pollTextures()) ed.requestViews();
  beginViewsFrame();
  const int gameViews = static_cast<int>(std::clamp<std::size_t>(ed.principalCameras().size(), 1, 2));
  editor::stepFullscreen(ed, rt.window);
  ed.active3dViews = gameOnly(rt) ? gameViews : -1;
  if (gameOnly(rt)) drawGameWindow(ed, rt.renderer, true);
  else {
    prepareDockAndInspectorLayout(rt, mouseHeld);
    render3dViewsAndWarmup(rt, gameViews);
  }
  renderHeadlessBenchViews(rt);
  {
    const float total = std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - panelsStart).count();
    const float inner = ed.prof.cur[static_cast<int>(editor::Zone::SceneRender)] + ed.prof.cur[static_cast<int>(editor::Zone::GameRender)] +
                        ed.prof.cur[static_cast<int>(editor::Zone::PostFx)] + ed.prof.cur[static_cast<int>(editor::Zone::Sky)];
    ed.prof.add(editor::Zone::Hierarchy, std::max(0.f, total - inner));
  }
  if (themeFading || editor::palette::fade().t < 1.f) ed.requestFrame();
  zone.restart(editor::Zone::Ui);
  if (p.hierarchy && p.hierarchy->textScale() != ed.hierarchyTextScale) { ed.hierarchyTextScale = p.hierarchy->textScale(); ed.settingsDirty = true; }
  if (p.coding) {
    if (p.coding->fontSize() != ed.codeFontSize) { ed.codeFontSize = p.coding->fontSize(); ed.settingsDirty = true; }
    if (p.coding->listFontSize() != ed.listFontSize) { ed.listFontSize = p.coding->listFontSize(); ed.settingsDirty = true; }
  }
  const double nowSec = static_cast<double>(SDL_GetTicksNS()) * 1e-9;
  if (!rt.cfg.headless && !rt.cfg.playerMode && (ed.themeDirty || ed.langDirty || ed.settingsDirty)) {
    if (mouseHeld || rt.settingsSaveAt <= 0.0) rt.settingsSaveAt = nowSec + 0.5;
    if (!mouseHeld && nowSec >= rt.settingsSaveAt) {
      editor::saveSettings(ed); ed.themeDirty = ed.langDirty = ed.settingsDirty = false; rt.settingsSaveAt = 0.0;
    }
  } else rt.settingsSaveAt = 0.0;

  if (rt.uiGpu) {
    int pw = 0, ph = 0, lw = 0, lh = 0;
    SDL_GetWindowSizeInPixels(rt.window, &pw, &ph); SDL_GetWindowSize(rt.window, &lw, &lh);
    rt.presentWindow.fit();
    { tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:beginFrame"); rt.uiGpu->beginFrame(pw, ph, lw, lh); }
  } else {
    const auto bg = editor::palette::active().panel;
    SDL_SetRenderDrawColor(rt.renderer, static_cast<Uint8>(bg.r * 255), static_cast<Uint8>(bg.g * 255), static_cast<Uint8>(bg.b * 255), 255);
    SDL_RenderClear(rt.renderer);
  }
  for (int pass = 0; pass < 2; ++pass) {
    drawPassCorePanels(rt, pass, nowSec);
    drawPassAssetsAndScenes(rt, pass);
    drawPassNodeAndGraphPanels(rt, pass);
    drawPassToolsAndInspector(rt, pass);
    drawPassConsoleAndFooterTools(rt, pass);
  }
  p.exportRequested = false;
  drawMainOverlaysAndCursor(rt, nowSec);
  presentMainFrame(rt, zone);
  stepFpsLimiterAndStartupLog(rt, frameStart);
  stepMainBenchMetrics(rt, frameStart);
}

inline int shutdownEditorMain(MainRuntime& rt) {
  auto& ed = rt.ed;
  auto& p = rt.panels;
  tool::logInfo("Startup: laco terminou t=" + std::to_string(procMs()) + " ms");
  editor::finishQuit(ed, rt.quitState, !rt.cfg.headless && !rt.cfg.playerMode);
  ed.stopPlay();
  tool::Logger::get().stopAsync();
  drainMainLog(rt);
  tool::Logger::get().setSink(nullptr);
  ed.sceneTex.destroy(); ed.gameTex[0].destroy(); ed.gameTex[1].destroy(); ed.meshTex.destroy();
  ed.shutdownGpu();
  SDL_SetCursor(SDL_GetDefaultCursor());
  rt.fpsTimer1ms.set(false);
  editor::os_perf::release(rt.osPerf);
  if (ed.consoleHost) ed.consoleHost->stopServer();
  p.prof.reset();
  p.menu.reset();
  p.status.reset();
  p.help.reset();
  p.testMap.reset();
  if (p.spriteTextCursor) SDL_DestroyCursor(p.spriteTextCursor);
  rt.uiRenderer.destroy();
  editor::view::ImageCache::get().clear();
  if (rt.mainSdl) SDL_DestroyRenderer(rt.mainSdl);
  if (rt.dummyRenderer) SDL_DestroyRenderer(rt.dummyRenderer);
  if (rt.dummySurface) SDL_DestroySurface(rt.dummySurface);
  rt.presentWindow.destroy();
  SDL_DestroyWindow(rt.window);
  SDL_Quit();
  std::printf("editor exited after %d frames (t=%lld ms)\n", rt.frame, procMs());
  const auto calls = editor::sui::SpriteUiDrawCalls();
  std::printf("SpriteUI: %llu SDL_RenderGeometry no total, %.1f por quadro\n",
              static_cast<unsigned long long>(calls), rt.frame > 0 ? static_cast<double>(calls) / rt.frame : 0.0);
  return rt.quitState.failed ? 1 : 0;
}

}   // namespace editor::main_rt
