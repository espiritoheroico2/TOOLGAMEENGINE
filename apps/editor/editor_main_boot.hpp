#pragma once
// Inicializacao CLI, janela SDL, dispositivo GPU/UI, projeto e cenas de benchmark.

namespace editor::main_rt {

inline bool parseMainCli(int argc, char** argv, MainCliConfig& cfg, int& exitCode) {
  cfg.bo = editor::bench_cli::parse(argc, argv);
  cfg.projectArg = cfg.bo.projectArg;
  cfg.startApi = cfg.bo.startApi;
  if (const char* v = argValue(argc, argv, "--console-script")) cfg.consoleScript = v;
  if (!cfg.consoleScript.empty()) {
    cfg.bo.benchScene = true;
    if (cfg.bo.benchRenderW <= 0) { cfg.bo.benchRenderW = 1280; cfg.bo.benchRenderH = 720; }
  }
  if (const char* v = argValue(argc, argv, "--script")) {
    cfg.scriptPlayer = std::make_unique<editor::input_script::Player>();
    if (!cfg.scriptPlayer->load(v)) { std::fprintf(stderr, "script: nao abriu %s\n", v); exitCode = 2; return false; }
  }
  const auto& bo = cfg.bo;
  cfg.headless = bo.maxFrames > 0 || bo.ecsCount > 0 || bo.voxelCount > 0 || bo.instanceCount > 0 ||
                 bo.terrainPlanes > 0 || bo.cloudsCount > 0 || bo.crowdCount > 0 || bo.benchScene;
  if ((bo.ecsCount > 0 || bo.voxelCount > 0 || bo.mapSide > 0 || bo.instanceCount > 0 ||
       bo.terrainPlanes > 0 || bo.cloudsCount > 0 || bo.crowdCount > 0) && cfg.projectArg.empty()) {
    std::fprintf(stderr, "--ecs/--voxel/--instances/--terrain/--clouds/--crowd precisam de --project <pasta de teste> (nao grava o projeto)\n");
    exitCode = 1;
    return false;
  }
  if (hasFlag(argc, argv, "--test-map")) ed_::openTestMap();
  if (hasFlag(argc, argv, "--play")) cfg.startPlaying = true;
  if (hasFlag(argc, argv, "--selftest")) cfg.selfTest = true;
  if (hasFlag(argc, argv, "--player")) cfg.playerMode = true;
  if (hasFlag(argc, argv, "--edit-script")) cfg.openScriptAtStart = true;
  if (const char* v = argValue(argc, argv, "--lang")) cfg.startLang = v;
  if (const char* v = argValue(argc, argv, "--theme")) cfg.startTheme = v;
  editor::uianim::installPaletteMix();
  if (const char* v = argValue(argc, argv, "--palette")) editor::palette::activeIndex() = static_cast<std::size_t>(std::atoi(v));
  if (const char* v = argValue(argc, argv, "--tab")) cfg.startTab = std::atoi(v);
  if (const char* v = argValue(argc, argv, "--scene")) cfg.startScene = v;
  if (const char* v = argValue(argc, argv, "--select")) cfg.selectName = v;
  if (const char* v = argValue(argc, argv, "--help-topic")) editor::openHelp(v);
  if (hasFlag(argc, argv, "--show-inputmap")) cfg.showInputMapAtStart = true;
  if (hasFlag(argc, argv, "--show-export")) cfg.showExportAtStart = true;
  if (const char* v = argValue(argc, argv, "--narrative")) cfg.narrativeFile = v;
  cfg.noWindow = cfg.selfTest || (bo.maxFrames > 0 && cfg.startApi != 2);
  if (cfg.noWindow && !std::getenv("SDL_VIDEODRIVER")) SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);
  return true;
}

inline bool initMainWindowAndRenderer(int argc, char** argv, MainRuntime& rt, int& exitCode) {
  if (!SDL_Init(rt.cfg.selfTest ? (SDL_INIT_VIDEO | SDL_INIT_GAMEPAD) : SDL_INIT_VIDEO)) {
    std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    exitCode = 1;
    return false;
  }
  editor::enterProjectRoot();
  rt.osPerf = rt.cfg.selfTest ? editor::os_perf::Applied{} : editor::os_perf::apply(editor::os_perf::optionsFromEnv(std::getenv("TOOL_OS_PERF")));
  if (rt.cfg.selfTest) {
    editor::selfTestExtra() = selfTestSettingsLayout;
    const char *filter = argValue(argc, argv, "--selftest-filter"), *suite = argValue(argc, argv, "--selftest-suite");
    exitCode = editor::runSelfTest("assets/samples", filter ? filter : "", suite ? suite : "");
    SDL_Quit();
    return false;
  }
  rt.window = SDL_CreateWindow("ToolEngine Editor", 1600, 900, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
#if defined(_WIN32)
  rt.uiGpuWanted = !rt.cfg.headless && !hasFlag(argc, argv, "--ui-sdl");
#else
  rt.uiGpuWanted = false;
#endif
  if (editor::devFlags().uiGpu || hasFlag(argc, argv, "--ui-gpu")) rt.uiGpuWanted = true;
  if (rt.uiGpuWanted) {
    const char* vd = SDL_GetCurrentVideoDriver();
    if (!vd || std::strcmp(vd, "dummy") == 0) {
      std::fprintf(stderr, "--ui-gpu: o driver de video 'dummy' nao tem janela nativa; usando a UI no SDL\n");
      rt.uiGpuWanted = false;
    }
  }
  rt.mainSdl = rt.window ? editor::createEditorRenderer(rt.window, rt.cfg.headless && !rt.uiGpuWanted, rt.uiGpuWanted) : nullptr;
  rt.renderer = rt.mainSdl;
  if (!rt.window || !rt.renderer) { std::fprintf(stderr, "window/renderer: %s\n", SDL_GetError()); exitCode = 1; return false; }
  SDL_SetRenderVSync(rt.renderer, 0);
  rt.dummySurface = rt.uiGpuWanted ? SDL_CreateSurface(1, 1, SDL_PIXELFORMAT_RGBA32) : nullptr;
  rt.dummyRenderer = rt.dummySurface ? SDL_CreateSoftwareRenderer(rt.dummySurface) : nullptr;
  editor::sui::UiMainWindow() = rt.window;
  rt.ed.mainWindow = rt.window;
  if (!rt.cfg.headless && !rt.cfg.playerMode) { rt.ed.scriptWatchdog = editor::makeScriptWatchdog(); rt.ed.scriptHost.warmUp(); }
  rt.ed.uiGpuWanted = rt.uiGpuWanted;
  const char* splashVd = SDL_GetCurrentVideoDriver();
  rt.splash.reset(!rt.cfg.headless && !rt.cfg.selfTest && !rt.cfg.bo.benchScene && (!splashVd || std::strcmp(splashVd, "dummy") != 0));
  return true;
}

inline void installUiGpuHook(MainRuntime& rt) {
  rt.ed.uiHook = [&rt](Editor::UiPhase phase) -> bool {
    using P = Editor::UiPhase;
    auto& ed = rt.ed;
    switch (phase) {
      case P::DetachGpu:
        ed.sceneTex.destroy(); ed.gameTex[0].destroy(); ed.gameTex[1].destroy(); ed.meshTex.destroy();
        rt.uiRenderer.detachGpu();
        editor::sui::ActiveUiGpu() = nullptr;
        rt.uiGpu.reset();
        return true;
      case P::ReleaseWindow:
        ed.sceneTex.destroy(); ed.gameTex[0].destroy(); ed.gameTex[1].destroy(); ed.meshTex.destroy();
        editor::view::ImageCache::get().clear();
        rt.uiRenderer.destroy();
        if (rt.mainSdl) { SDL_DestroyRenderer(rt.mainSdl); rt.mainSdl = nullptr; }
        rt.renderer = rt.dummyRenderer;
        ed.presentHandle = rt.presentWindow.recreate(SDL_GetPointerProperty(SDL_GetWindowProperties(rt.window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
        return true;
      case P::GpuReady: {
        auto backend = std::make_unique<editor::sui::UiGpuBackend>(*ed.gpuDev);
        if (!backend->init()) return false;
        int pw = 0, ph = 0;
        SDL_GetWindowSizeInPixels(rt.window, &pw, &ph);
        backend->setInitialSwapchainSize(pw, ph);
        rt.uiGpu = std::move(backend);
        editor::sui::ActiveUiGpu() = rt.uiGpu.get();
        rt.uiRenderer.attachGpu(rt.uiGpu.get());
        rt.renderer = rt.dummyRenderer;
        return true;
      }
      case P::UseSdl:
        if (!rt.mainSdl) {
          rt.presentWindow.destroy(); ed.presentHandle = nullptr;
          rt.mainSdl = editor::createEditorRenderer(rt.window, rt.cfg.bo.maxFrames > 0, rt.uiGpuWanted);
          if (rt.mainSdl) SDL_SetRenderVSync(rt.mainSdl, 0);
          ed.fpsDirty = true;
        }
        rt.renderer = rt.mainSdl ? rt.mainSdl : rt.dummyRenderer;
        return rt.mainSdl != nullptr;
    }
    return false;
  };
}

inline void applyStartGraphicsApi(MainRuntime& rt, bool autoApi, int startApi) {
  if (!autoApi) { rt.ed.applyApi(startApi); return; }
  for (int choice : {1, 3, 2}) {
    rt.ed.applyApi(choice);
    if (rt.ed.apiActive != 0) {
      tool::logInfo(std::string("Graphics API chosen automatically (first run): ") + Editor::apiName(choice));
      return;
    }
  }
  tool::logWarn("No GPU API could start (Vulkan, Direct3D 12, OpenGL): using the CPU renderer.");
}

inline void initMainSettingsAndLogger(int argc, char** argv, MainRuntime& rt, std::string& lastScene, std::string& lastProject, bool& autoApi) {
  auto& ed = rt.ed;
  if (hasFlag(argc, argv, "--no-gpu-cull")) ed.gpuCullEnabled = false;
  if (hasFlag(argc, argv, "--gpu-cull-drop-cpu-frustum")) ed.gpuCullKeepCpuFrustum = false;
  if (hasFlag(argc, argv, "--gpu-motion")) ed.gpuMotion = true;
  editor::I18n::get().scan("assets/lang");
  editor::I18n::get().select(editor::kDefaultLanguage);
  ed.theme.scan("assets/themes");

  int savedApi = 0;
  if (!rt.cfg.headless) savedApi = editor::loadSettings(ed, lastScene, lastProject);
  if (!rt.cfg.startLang.empty()) editor::I18n::get().select(rt.cfg.startLang);
  if (rt.cfg.startTab >= 0) editor::openSettings(ed, rt.cfg.startTab);
  if (!rt.cfg.startTheme.empty()) {
    const auto& pr = editor::builtinThemes();
    for (size_t i = 0; i < pr.size(); ++i) if (rt.cfg.startTheme == pr[i].key) ed.theme.setPreset(i);
    for (auto& f : ed.theme.files) if (rt.cfg.startTheme == f.name) ed.theme.load(f.path);
  }
  tool::Logger::get().startAsync();
  rt.logPend = std::make_shared<LogPending>();
  auto pend = rt.logPend;
  tool::Logger::get().setSink([&ed, pend](tool::LogLevel l, std::string_view m) {
    { std::lock_guard lk(pend->mu); pend->v.emplace_back(l, std::string(m)); }
    ed.requestFrame();
    std::fprintf(l >= tool::LogLevel::Warn ? stderr : stdout, "[%s] %.*s\n", tool::toString(l), static_cast<int>(m.size()), m.data());
  });
  tool::logInfo("Editor started. t=" + std::to_string(procMs()) + " ms");

  autoApi = rt.cfg.startApi < 0 && savedApi < 0;
  if (rt.cfg.startApi < 0) rt.cfg.startApi = std::max(savedApi, 0);
  ed.apiRequested = autoApi ? -1 : rt.cfg.startApi;
  ed.lib.setAsyncTextures(!rt.cfg.noWindow);
  if ((rt.cfg.startApi > 0 || autoApi) && !rt.uiGpuWanted) {
    applyStartGraphicsApi(rt, autoApi, rt.cfg.startApi);
    if (ed.gpuDev) ed.gpuDev->setPresentVsync(ed.vsync && !rt.cfg.headless);
  }
  tool::logInfo("Graphics API: " + ed.apiStatus);
  if (ed.gpuDev) tool::logInfo(std::string("GPU ray tracing: ") + (ed.gpuDev->supportsRayTracing() ? "available" : "not available") + " t=" + std::to_string(procMs()) + " ms");
}

inline bool openInitialProjectOrStartScreen(MainRuntime& rt, const std::string& lastProject, int& exitCode) {
  auto& ed = rt.ed;
  if (rt.cfg.playerMode) {
    std::error_code pe;
    const std::filesystem::path base = editor::editorFolder();
    std::filesystem::current_path(base, pe);
    rt.cfg.projectArg = (base / "Data" / "Project").string();
    rt.cfg.startPlaying = true;
    editor::native_script_detail::shippedScripts() = base / "Data" / "Scripts";
  }
  if (!rt.cfg.projectArg.empty()) {
    std::string err;
    std::error_code mk;
    std::filesystem::create_directories(rt.cfg.projectArg, mk);
    const std::filesystem::path root = editor::openProjectFolder(rt.cfg.projectArg, err);
    if (root.empty()) { std::fprintf(stderr, "--project: %s (%s)\n", err.c_str(), rt.cfg.projectArg.c_str()); SDL_Quit(); exitCode = 1; return false; }
    ed.project.root = root;
  } else if (!rt.cfg.headless) {
    editor::sui::TextAtlasSet startText;
    startText.load("assets/fonts/Xmind-Regular.ttf", SDL_GetWindowDisplayScale(rt.window));
    bool closed = false;
    editor::start::Model model(lastProject, editor::defaultProjectsFolder(lastProject));
    if (!editor::start::RunStartScreen(rt.window, rt.renderer, model, startText, editor::defaultProjectsFolder(lastProject), closed)) {
      SDL_DestroyRenderer(rt.mainSdl); SDL_DestroyWindow(rt.window); SDL_Quit();
      exitCode = 0;
      return false;
    }
    ed.project.root = model.result();
    editor::saveSettings(ed);
  }
  return true;
}

inline void drawLoadSpinner(MainRuntime& rt, editor::load_spinner::Throttle& throttle) {
  const double now = static_cast<double>(SDL_GetTicksNS()) * 1e-9;
  if ((!rt.mainSdl && !rt.uiGpu) || !throttle.due(now)) return;
  const auto& pal = editor::palette::active();
  const editor::load_spinner::Color track{pal.border.r, pal.border.g, pal.border.b, 1.f}, arc{pal.accent.r, pal.accent.g, pal.accent.b, 1.f};
  if (rt.uiGpu && rt.ed.gpuDev) {
    int pw = 0, ph = 0, lw = 0, lh = 0;
    SDL_GetWindowSizeInPixels(rt.window, &pw, &ph);
    SDL_GetWindowSize(rt.window, &lw, &lh);
    if (pw <= 0 || ph <= 0) return;
    rt.presentWindow.fit();
    const auto v = editor::load_spinner::build(static_cast<float>(lw), static_cast<float>(lh), now, track, arc);
    std::vector<editor::sui::UiVertex> gv;
    gv.reserve(v.size());
    for (const auto& p : v) gv.push_back({p.x, p.y, 0.f, 0.f, p.r, p.g, p.b, p.a});
    rt.ed.gpuDev->beginFrame();
    rt.uiGpu->beginFrame(pw, ph, lw, lh);
    rt.uiGpu->drawGeometry(gv.data(), static_cast<int>(gv.size()), nullptr, 0, 0, true, nullptr);
    rt.uiGpu->flush(pal.panel.r, pal.panel.g, pal.panel.b);
    rt.ed.gpuDev->endFrame();
    rt.uiGpu->endFrame();
  } else if (rt.mainSdl) {
    int ow = 0, oh = 0;
    SDL_GetCurrentRenderOutputSize(rt.mainSdl, &ow, &oh);
    const auto v = editor::load_spinner::build(static_cast<float>(ow), static_cast<float>(oh), now, track, arc);
    std::vector<SDL_Vertex> sv;
    sv.reserve(v.size());
    for (const auto& p : v) sv.push_back(SDL_Vertex{{p.x, p.y}, {p.r, p.g, p.b, p.a}, {0.f, 0.f}});
    SDL_SetRenderDrawColor(rt.mainSdl, static_cast<Uint8>(pal.panel.r * 255), static_cast<Uint8>(pal.panel.g * 255), static_cast<Uint8>(pal.panel.b * 255), 255);
    SDL_RenderClear(rt.mainSdl);
    SDL_RenderGeometry(rt.mainSdl, nullptr, sv.data(), static_cast<int>(sv.size()), nullptr, 0);
    SDL_RenderPresent(rt.mainSdl);
  }
}

inline void loadInitialProjectContent(MainRuntime& rt, const std::string& lastScene, bool autoApi) {
  auto& ed = rt.ed;
  if (!rt.splash.done()) rt.splashOverlay.startPreload();
  const std::string loadTitle = rt.window ? std::string(SDL_GetWindowTitle(rt.window)) : std::string();
  auto loadClock = std::chrono::steady_clock::now();
  editor::load_spinner::Throttle spinnerThrottle;
  auto loadStep = [&](const char* what) {
    const auto now = std::chrono::steady_clock::now();
    if (what) tool::logInfo(std::string("Startup: ") + what + " (previous step took " + std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(now - loadClock).count())) + " ms, t=" + std::to_string(procMs()) + " ms)");
    loadClock = now;
    if (!rt.window || rt.cfg.headless) return;
    SDL_SetWindowTitle(rt.window, what ? (std::string("ToolEngine Editor - loading: ") + what + "...").c_str() : (ed.projSettings.projectName.empty() ? loadTitle : "ToolEngine Editor - " + ed.projSettings.projectName).c_str());
    SDL_PumpEvents();
    if (what || (ed.gpuDev && ed.gpuDev->pendingShaderCompiles() > 0)) drawLoadSpinner(rt, spinnerThrottle);
  };
  ed.loadProgress = [&loadStep](const std::string& what) { loadStep(what.c_str()); };
  if ((rt.cfg.startApi > 0 || autoApi) && rt.uiGpuWanted) {
    loadStep("graphics device and shaders");
    applyStartGraphicsApi(rt, autoApi, rt.cfg.startApi);
    if (ed.gpuDev) ed.gpuDev->setPresentVsync(ed.vsync && !rt.cfg.headless);
    tool::logInfo("Graphics API: " + ed.apiStatus + (ed.uiGpuActive ? " (editor UI drawn by the GPU device)" : ""));
  }
  loadStep("project settings");
  { tool::CpuPassScope cs(ed.gpuDev.get(), "boot:projectSettings"); ed.project.ensure(); ed.projSettings.load(ed.project); syncTextureCompression(ed); }
  if (!ed.projSettings.projectName.empty()) SDL_SetWindowTitle(rt.window, ("ToolEngine Editor - " + ed.projSettings.projectName).c_str());
  if (!ed.inputMap.load(ed.project)) ed.inputMap = editor::InputMap::defaults();
  ed.applyInputMap();
  { tool::CpuPassScope cs(ed.gpuDev.get(), "boot:refreshScenes"); ed.refreshScenes(); }
  loadStep("scene and models");
  std::string bootFirst = !ed.sceneList.empty() ? ed.sceneList.front() : lastScene;
  if (!ed.projSettings.sceneOrder.empty()) {
    const std::string& firstOrd = ed.projSettings.sceneOrder.front();
    if (std::find(ed.sceneList.begin(), ed.sceneList.end(), firstOrd) != ed.sceneList.end()) bootFirst = firstOrd;
    else if (std::find(ed.sceneList.begin(), ed.sceneList.end(), std::string("Main")) != ed.sceneList.end()) bootFirst = "Main";
  }
  {
    tool::CpuPassScope cs(ed.gpuDev.get(), "boot:openFirstScene");
    ed.openFirstScene(!rt.cfg.startScene.empty() ? rt.cfg.startScene : bootFirst);
    ed.applyProjectModeDefaults();
    // Cria os mapas de sombra do sol em paralelo com o resto da abertura (BUG-387). Sem sol na cena eles nunca sao usados.
    std::vector<tool::Light> lights;
    tool::Vec3 ambient{};
    int sun = -1;
    ed.collectLights(lights, ambient, &sun);
    if (sun >= 0 && ed.apiActive != 0 && ed.sceneInfo.render.lighting.shadows && !ed.view.sceneView2D) {
      const tool::u32 shRes = static_cast<tool::u32>(std::clamp(
          static_cast<int>(tool::makeQuality(ed.sceneInfo.render.lighting).shadowMapResolution), 128, 4096));
      ed.gpu.prewarmShadowTargets(shRes);
    }
  }
  loadStep(nullptr);
  tool::logInfo("Startup: abertura pronta t=" + std::to_string(procMs()) + " ms");
  ed.loadProgress = nullptr;
}

inline void setupFxBenchScene(int argc, char** argv, MainRuntime& rt) {
  if (const char* v = argValue(argc, argv, "--fx-bench")) rt.cfg.fxBench = std::clamp<long long>(std::atoll(v), 0, 1000000);
  if (hasFlag(argc, argv, "--fx-norender")) rt.ed.fxRender = false;
  if (rt.cfg.fxBench <= 0) return;
  tool::Entity fe = rt.ed.make("FxBench");
  ed_::ParticleFxComp& pf = rt.ed.scene.world().add<ed_::ParticleFxComp>(fe);
  pf.maxParticles = static_cast<int>(rt.cfg.fxBench);
  pf.fx.emitter.rate = 0.f; pf.fx.emitter.bursts.clear(); pf.fx.emitter.bursts.push_back({0.f, static_cast<tool::u32>(rt.cfg.fxBench)});
  pf.fx.emitter.boxHalf[0] = 10.f; pf.fx.emitter.boxHalf[1] = 4.f; pf.fx.emitter.boxHalf[2] = 8.f;
  pf.fx.init.lifeMin = pf.fx.init.lifeMax = 100000.f;
  pf.fx.init.sizeMin = 0.15f; pf.fx.init.sizeMax = 0.25f;
  if (const char* m = argValue(argc, argv, "--fx-mesh")) {
    if (std::strcmp(m, "cube") == 0) pf.fx.mesh = tool::particles::MeshKind::Cube;
    else if (std::strcmp(m, "sphere") == 0) pf.fx.mesh = tool::particles::MeshKind::Sphere;
  }
  std::fprintf(stdout, "fx bench: %lld particles (smoke preset, alpha shader, turbulence every %u frame, mesh %s)\n", rt.cfg.fxBench, 1u,
               pf.fx.mesh == tool::particles::MeshKind::Cube ? "cube" : pf.fx.mesh == tool::particles::MeshKind::Sphere ? "sphere" : "sprite");
}

inline bool setupCliBenchAndState(int argc, char** argv, MainRuntime& rt, int& exitCode) {
  auto& ed = rt.ed;
  const auto& bo = rt.cfg.bo;
  if (bo.graphicsPreset >= 0) {
    ed.graphicsPreset = std::clamp(bo.graphicsPreset, 0, ::editor::kGraphicsPresetCount - 1);
    ::editor::applyGraphicsPreset(ed.graphicsPreset, ed.sceneInfo.render, ed.renderScale, ed.renderScaleSet, ed.aaMode);
  }
  if (rt.cfg.showInputMapAtStart) ed.showInputMap = true;
  if (rt.cfg.showExportAtStart) ed.showExport = true;
  if (!rt.cfg.narrativeFile.empty()) ed.narrative.open(rt.cfg.narrativeFile);
  if (rt.cfg.startPlaying) ed.startPlay();
  if (bo.benchNoOcclusion) ed.sceneInfo.render.occlusionCull = false;
  if (const char* m = argValue(argc, argv, "--occlusion-mode"))
    ed.sceneInfo.render.occlusionMode = (std::strcmp(m, "cpu") == 0 || std::strcmp(m, "off") == 0) ? m : "gpu";
  if (bo.forceAa >= 0) ed.aaMode = bo.forceAa;
  if (bo.ecsCount > 0) ed.startEcsTest(bo.ecsCount, !bo.ecsMover);
  if (bo.terrainPlanes > 0) { ed.startTerrainTest(bo.terrainPlanes, bo.terrainTris); ed.flushProgressiveTests(); }
  if (bo.cloudsCount > 0) { ed.startCloudsTest(bo.cloudsCount); ed.flushProgressiveTests(); }
  if (bo.crowdCount > 0) { ed.startCrowdTest(bo.crowdCount); ed.flushProgressiveTests(); }
  if (bo.mapSide > 0) ed.generateChunkMap(bo.mapSide);
  if (bo.instanceCount > 0) rt.bench.instancesMade = editor::createInstanceScene(ed, bo.instanceCount, bo.instanceShape);
  setupFxBenchScene(argc, argv, rt);
  if (bo.voxelCount > 0) {
    const long long side = static_cast<long long>(std::ceil(std::sqrt(static_cast<double>(bo.voxelCount))));
    for (long long i = 0; i < bo.voxelCount; ++i) ed.makeVoxel("Chunk", static_cast<int>(i % side), static_cast<int>(i / side), true);
  }
  if (!rt.cfg.selectName.empty()) {
    ed.scene.world().eachEntity([&](tool::Entity e) { auto* n = ed.scene.world().get<editor::Name>(e); if (n && rt.cfg.selectName == n->text) ed.selected = e; });
  }
  rt.gamepadStarted = rt.cfg.selfTest;
  rt.t0 = SDL_GetTicksNS();
  if (!rt.cfg.consoleScript.empty()) {
    std::string serr;
    if (!editor::consoleHostOf(ed).startScript(rt.cfg.consoleScript, serr)) { std::fprintf(stderr, "--console-script: %s\n", serr.c_str()); exitCode = 2; return false; }
  }
  rt.bench.active = bo.ecsCount > 0 || bo.voxelCount > 0 || bo.instanceCount > 0 || bo.terrainPlanes > 0 || bo.cloudsCount > 0 || bo.crowdCount > 0 || bo.benchScene;
  rt.bench.scaleRef = bo.instanceCount > 0 ? bo.instanceCount : bo.crowdCount;
  rt.bench.camK = rt.bench.scaleRef > 0 ? std::max(0.1f, std::ceil(std::sqrt(static_cast<float>(rt.bench.scaleRef))) / 316.f) : 0.3f;
  rt.bench.warmupLeft = bo.benchWarmup;
  if (!editor::devFlags().benchCsv.empty()) {
    rt.bench.csv = std::fopen(editor::devFlags().benchCsv.c_str(), "w");
    if (rt.bench.csv) {
      std::fprintf(rt.bench.csv, "frame,total_ms");
      for (int z = 0; z < static_cast<int>(editor::Zone::Count); ++z) std::fprintf(rt.bench.csv, ",z%d", z);
      std::fprintf(rt.bench.csv, ",phys_steps,phys_awake,phys_pairs,phys_contacts,phys_colors\n");
    }
  }
  return true;
}

inline bool bootEditorMain(int argc, char** argv, MainRuntime& rt, int& exitCode) {
  if (!parseMainCli(argc, argv, rt.cfg, exitCode)) return false;
  if (!initMainWindowAndRenderer(argc, argv, rt, exitCode)) return false;
  installUiGpuHook(rt);
  std::string lastScene, lastProject;
  bool autoApi = false;
  initMainSettingsAndLogger(argc, argv, rt, lastScene, lastProject, autoApi);
  if (!openInitialProjectOrStartScreen(rt, lastProject, exitCode)) return false;
  loadInitialProjectContent(rt, lastScene, autoApi);
  return setupCliBenchAndState(argc, argv, rt, exitCode);
}

}   // namespace editor::main_rt
