#pragma once
// Espera ociosa, roteamento de eventos SDL/teclado/paineis e atualizacao pos-eventos.

namespace editor::main_rt {

inline void waitForNextFrame(MainRuntime& rt, bool& idled) {
  auto& ed = rt.ed;
  if (rt.cfg.headless) return;
  const auto secNow = [] { return static_cast<double>(SDL_GetTicksNS()) * 1e-9; };
  for (;;) {
    SDL_PumpEvents();
    if (ed.lib.pollTextures()) ed.requestViews();
    const double nowS = secNow();
    PollSig sig;
    sig.console = ed.consoleSerial;
    sig.assetsRev = editor::assetsRevision();
    sig.loads = ed.sceneLoads;
    sig.entities = ed.scene.world().liveCount();
    sig.errors = static_cast<int>(tool::debug().count(tool::Severity::Error));
    sig.warnings = static_cast<int>(tool::debug().count(tool::Severity::Warning));
    { std::lock_guard lk(editor::importMutex()); sig.imports = !editor::importQueue().empty(); }
    sig.status = ed.statusLine;
    if (!(sig == rt.lastPollSig)) { rt.lastPollSig = sig; ed.requestFrame(); }
    editor::frame_pacing::Inputs in;
    in.eventArrived = SDL_HasEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    in.playing = ed.playing;
    in.anyViewBusy = !ed.viewsIdle();
    in.frameRequested = ed.frameRequested.load(std::memory_order_relaxed);
    in.alwaysRender = gameOnly(rt) || rt.cfg.scriptPlayer != nullptr || rt.frame < 30 || ed.view.freeFly ||
                      ed.apiPending >= 0 || editor::consoleBusy(ed) || !rt.splash.done();
    in.nowSec = nowS;
    double deadline = editor::frame_pacing::kNoDeadline;
    if (rt.trailingAt > 0.0) deadline = std::min(deadline, rt.trailingAt);
    if (rt.settingsSaveAt > 0.0) deadline = std::min(deadline, rt.settingsSaveAt);
    if (rt.panels.prof && ((dockShown(editor::dock_host::Kind::Profiler, ed.showProfiler) && !ed.prof.paused) || rt.panels.prof->exporting()))
      deadline = std::min(deadline, rt.lastDrawSec + 0.25);
    if (gPointerGuard.leftHeld) deadline = std::min(deadline, rt.lastDrawSec + 0.05);
    if (ed.lib.pendingTextures() > 0) deadline = std::min(deadline, nowS + 0.016);
    in.deadlineSec = deadline;
    const editor::frame_pacing::Decision d = rt.pacer.decide(in);
    if (d.render) {
      ed.frameRequested.store(false, std::memory_order_relaxed);
      rt.lastDrawSec = nowS;
      if (rt.trailingAt > 0.0 && nowS >= rt.trailingAt) rt.trailingAt = -1.0;
      break;
    }
    idled = true;
    const auto waitStart = editor::FrameProfiler::Clock::now();
    SDL_Event waited;
    if (SDL_WaitEventTimeout(&waited, std::max(1, static_cast<int>(std::ceil(d.waitMs))))) SDL_PushEvent(&waited);
    ed.prof.addIdleWait(std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - waitStart).count());
  }
}

inline Uint64 beginMainFrame(MainRuntime& rt, bool idled,
                             editor::FrameProfiler::Clock::time_point gapTopT0, float gapTopW0) {
  auto& ed = rt.ed;
  const Uint64 frameStart = SDL_GetTicksNS();
  rt.frameClock.begin(frameStart, idled);
  if (idled) rt.fpsLimiter.reset();
  ed.applyPendingApi();
  if (ed.fpsDirty && rt.renderer) { SDL_SetRenderVSync(rt.renderer, ed.vsync && !rt.cfg.headless ? 1 : 0); ed.fpsDirty = false; }
  if (ed.gpuDev) ed.gpuDev->setPresentVsync(ed.vsync && !rt.cfg.headless);
  tool::debug().beginFrame();
  ed.prof.spikeDetail = [](bool frameDone) -> std::string {
    if (!frameDone) return tool::passCpuLog().topFrame(20);
    tool::passCpuLog().clearFrame();
    return {};
  };
  drainMainLog(rt);
  ed.prof.add(editor::Zone::LoopGap, std::max(0.f, std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - gapTopT0).count() - (ed.prof.waitMs - gapTopW0)));
  ed.prof.beginFrame();
  if (ed.drsOn && !ed.prof.paused && ed.prof.last.views > 0) {
    constexpr int kH = editor::FrameProfiler::kHistory;
    const size_t pi = static_cast<size_t>((ed.prof.head + kH - 1) % kH);
    float drsMs = ed.prof.workMs[pi] + ed.prof.zoneMs[static_cast<size_t>(editor::Zone::Present)][pi];
    if (ed.gpuDev && ed.gpuDev->gpuTimersEnabled()) {
      float g = 0.f;
      for (const auto& z : ed.gpuDev->gpuZones()) g += static_cast<float>(z.second);
      if (g > 0.f) drsMs = g;
    }
    ed.drs.update(drsMs);
  }
  tool::passCpuLog().setPerFrame(ed.prof.spikeThresholdMs > 0.f);
  return frameStart;
}

inline void pumpPointerGuardAndScript(MainRuntime& rt) {
  if (rt.cfg.scriptPlayer) {
    static auto lastStart = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(now - lastStart).count();
    lastStart = now;
    std::fprintf(stderr, "script: quadro %d %.1f ms\n", rt.frame, ms);
    rt.cfg.scriptPlayer->pump(rt.frame, SDL_GetWindowID(rt.window));
  }
  SDL_PumpEvents();
  float mx = 0.f, my = 0.f;
  const bool sdlLeft = (SDL_GetMouseState(&mx, &my) & SDL_BUTTON_LMASK) != 0;
  const bool upQueued = SDL_HasEvent(SDL_EVENT_MOUSE_BUTTON_UP);
  if (editor::pointer_guard::releaseMissed(gPointerGuard, sdlLeft, rt.cfg.scriptPlayer != nullptr, upQueued)) {
    SDL_Event up{};
    up.type = SDL_EVENT_MOUSE_BUTTON_UP;
    up.button.windowID = SDL_GetWindowID(rt.window);
    up.button.button = SDL_BUTTON_LEFT;
    up.button.down = false;
    up.button.clicks = 1;
    up.button.x = mx;
    up.button.y = my;
    SDL_PushEvent(&up);
    editor::pointer_guard::observeLeft(gPointerGuard, false);
  }
}

inline void handleDragRefAndLeftGuard(MainRuntime& rt, const SDL_Event& e) {
  auto& ed = rt.ed;
  auto& p = rt.panels;
  if (e.type == SDL_EVENT_MOUSE_MOTION) {
    editor::dragref::motion(e.motion.x, e.motion.y);
    if (editor::dragref::active()) ed.requestFrame();
  } else if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) {
    editor::dragref::clear();
  } else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT) {
    const auto& dr = editor::dragref::st();
    if (dr.active && p.inspector && dockShown(editor::dock_host::Kind::Inspector, ed.showInspector) &&
        p.inspector->tryDrop(e.button.x, e.button.y, dr.type, dr.data)) {
      gInspDirty = true;
      ed.requestFrame();
    }
    editor::dragref::clear();
  }
  if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) editor::pointer_guard::observeLeft(gPointerGuard, true);
  if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT) editor::pointer_guard::observeLeft(gPointerGuard, false);
}

inline void hoverOffOtherPanels(MainRuntime& rt, const SDL_Event& e, const SDL_Event& offEvt, ToolEngine::SpriteUi::UIHandle owner) {
  if (e.type != SDL_EVENT_MOUSE_MOTION) return;
  namespace pr2 = editor::panel_router;
  auto& p = rt.panels;
  if (owner != pr2::kHierarchyHandle && p.hierarchy) (void)p.hierarchy->handleEvent(offEvt);
  if (owner != pr2::kInspectorHandle && p.inspector) (void)p.inspector->handleEvent(offEvt);
  if (owner != pr2::kSettingsHandle && p.settings) (void)p.settings->handleEvent(offEvt);
  if (owner != pr2::kScenesHandle && p.scenes) (void)p.scenes->handleEvent(offEvt, true);
  if (owner != pr2::kAssetsHandle && p.assets) (void)p.assets->handleEvent(offEvt, true);
  if (owner != pr2::kCodingHandle && p.coding) (void)p.coding->handleEvent(offEvt);
  if (p.console) (void)p.console->handleEvent(offEvt, true);
  if (p.prof) (void)p.prof->handleEvent(offEvt, true);
}

inline bool trackMainPointer(const SDL_Event& e, bool uiOwns) {
  const int btn = (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) ? e.button.button : 0;
  const editor::press_owner::Phase ph = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? editor::press_owner::Phase::Down
                                      : e.type == SDL_EVENT_MOUSE_BUTTON_UP ? editor::press_owner::Phase::Up
                                      : e.type == SDL_EVENT_MOUSE_WHEEL ? editor::press_owner::Phase::Wheel
                                                                        : editor::press_owner::Phase::Move;
  return gPressOwner.lowerMaySee(ph, btn, uiOwns);
}

inline bool handleModalMenuAndPopupEvents(MainRuntime& rt, const SDL_Event& e, const SDL_Event& offEvt,
                                          bool pointerEvt, bool inspPopupOpen, bool setPopupOpen) {
  auto& p = rt.panels;
  auto& ed = rt.ed;
  if (gModal && gModal->isOpen() && gModal->handleEvent(e, rt.window)) {
    if (e.type == SDL_EVENT_MOUSE_WHEEL) editor::frameInput().wheel -= e.wheel.y;
    if (isPointerEvent(e)) (void)trackMainPointer(e, true);
    hoverOffOtherPanels(rt, e, offEvt, editor::panel_router::kModalHandle);
    ed.requestFrame();
    return true;
  }
  const bool altForFly = (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) &&
                         (e.key.key == SDLK_LALT || e.key.key == SDLK_RALT) &&
                         gScenePanel && gScenePanel->hovered() && p.menu && !p.menu->popupOpen();
  if (!altForFly && p.menu && p.menu->handleEvent(e)) {
    if (e.type == SDL_EVENT_MOUSE_WHEEL) editor::frameInput().wheel -= e.wheel.y;
    if (isPointerEvent(e)) (void)trackMainPointer(e, true);
    hoverOffOtherPanels(rt, e, offEvt, editor::panel_router::kMenuBarHandle);
    ed.requestFrame();
    return true;
  }
  const bool hierMenuOpen = p.hierarchy && p.hierarchy->hasOpenMenu() && dockShown(editor::dock_host::Kind::Hierarchy, ed.showHierarchy);
  if (hierMenuOpen || (pointerEvt && (inspPopupOpen || setPopupOpen))) {
    namespace pr2 = editor::panel_router;
    const auto owner = hierMenuOpen ? pr2::kHierarchyHandle : inspPopupOpen ? pr2::kInspectorHandle : pr2::kSettingsHandle;
    const bool used = hierMenuOpen ? p.hierarchy->handleEvent(e) : inspPopupOpen ? p.inspector->handleEvent(e) : p.settings->handleEvent(e);
    if (owner == pr2::kInspectorHandle) gInspDirty = true;
    if (pointerEvt || used) {
      if (e.type == SDL_EVENT_MOUSE_WHEEL) editor::frameInput().wheel -= e.wheel.y;
      if (pointerEvt) (void)trackMainPointer(e, true);
      hoverOffOtherPanels(rt, e, offEvt, owner);
      ed.requestFrame();
      return true;
    }
  }
  return false;
}

inline void handleMcpPanelAction(MainRuntime& rt, editor::mcp_panel::Action mcpAction) {
  auto& ed = rt.ed;
  auto& p = rt.panels;
  if (mcpAction == editor::mcp_panel::Action::ToggleServer) {
    editor::ConsoleHost& ch = editor::consoleHostOf(ed);
    if (ch.serverRunning()) {
      ch.stopServer();
      p.mcp->setServerError({});
      tool::logInfo("Console server stopped");
    } else {
      std::string err;
      if (ch.startServer(err)) {
        p.mcp->setServerError({});
        tool::logInfo("Console server: " + ch.pipeName() + " (session-<pid>.json under LOCALAPPDATA/ToolEngine/console)");
      } else {
        p.mcp->setServerError(err);
        tool::logError("Console server failed: " + err);
      }
    }
  } else if (mcpAction == editor::mcp_panel::Action::ToggleAutoStart) {
    ed.autoStartConsoleServer = !ed.autoStartConsoleServer;
    ed.settingsDirty = true;
  } else if (mcpAction == editor::mcp_panel::Action::ToggleReadOnly) {
    ed.mcpReadOnly = !ed.mcpReadOnly;
    tool::logInfo(std::string("MCP read-only mode: ") + (ed.mcpReadOnly ? "ON" : "OFF"));
  }
}

struct FramedToolState {
  bool helpHandled = false, inputHandled = false;
  editor::testmap::Action testMapAction = editor::testmap::Action::None;
  editor::exportui::Action exportAction = editor::exportui::Action::None;
  editor::nodeui::Result nodeResult{};
  editor::mcp_panel::Action mcpAction = editor::mcp_panel::Action::None;
};

template <typename GateFn>
inline FramedToolState handleFramedToolEvents(MainRuntime& rt, const SDL_Event& e, bool dockHandled, GateFn&& gateSimple) {
  using DockKind = editor::dock_host::Kind;
  auto& p = rt.panels;
  auto& ed = rt.ed;
  FramedToolState st;
  const auto framedGate = [&](DockKind k, auto&& fn) { return !dockHandled && gateSimple(editor::dock_host::idOf(k), fn); };
  st.helpHandled = p.help && framedGate(DockKind::Help, [&](const SDL_Event& ev) { return p.help->handleEvent(ev, rt.window, editor::helpState().open); });
  if (p.testMap) (void)framedGate(DockKind::TestMap, [&](const SDL_Event& ev) {
    const auto a = p.testMap->handleEvent(ev, editor::testMapState().open, editor::testMapState().side);
    if (&ev == &e) st.testMapAction = a;
    return a != editor::testmap::Action::None;
  });
  if (st.testMapAction == editor::testmap::Action::Generate) p.testMapGenerate = true;
  st.inputHandled = p.inputMap && framedGate(DockKind::InputMap, [&](const SDL_Event& ev) { return p.inputMap->handleEvent(ev, ed); });
  if (p.exportUi) (void)framedGate(DockKind::Export, [&](const SDL_Event& ev) {
    const auto a = p.exportUi->handleEvent(ev, ed.showExport, ed.projSettings.exportPreset.platform);
    if (&ev == &e) st.exportAction = a;
    return a != editor::exportui::Action::None;
  });
  if (st.exportAction == editor::exportui::Action::Platform) ed.projSettings.save(ed.project);
  if (st.exportAction == editor::exportui::Action::Export) p.exportRequested = true;
  if (p.node) (void)framedGate(DockKind::Node, [&](const SDL_Event& ev) {
    const auto r = p.node->handleEvent(ev, ed.showNode);
    if (&ev == &e) st.nodeResult = r;
    return r.kind != editor::nodeui::Result::Kind::None;
  });
  if (st.nodeResult.kind == editor::nodeui::Result::Kind::Select) { ed.selected = hierarchyEntity(st.nodeResult.key); ed.selectedUiElem = ed_::UiElemSel{}; }
  if (st.nodeResult.kind == editor::nodeui::Result::Kind::Exit) ed.isolatedRoot = tool::Entity{};
  if (st.nodeResult.kind != editor::nodeui::Result::Kind::None) ed.requestFrame();
  if (p.mcp) (void)framedGate(DockKind::McpServer, [&](const SDL_Event& ev) {
    const auto a = p.mcp->handleEvent(ev, ed.showMcpServer);
    if (&ev == &e) st.mcpAction = a;
    return a != editor::mcp_panel::Action::None;
  });
  handleMcpPanelAction(rt, st.mcpAction);
  if (st.helpHandled || st.inputHandled || st.testMapAction != editor::testmap::Action::None ||
      st.exportAction != editor::exportui::Action::None || st.mcpAction != editor::mcp_panel::Action::None) ed.requestFrame();
  return st;
}

template <typename GateFn, typename GateSimpleFn>
inline void handleWorkspaceAndNodePanels(MainRuntime& rt, const SDL_Event& e, bool dockHandled, bool shortcutKey,
                                         GateFn&& gate, GateSimpleFn&& gateSimple,
                                         bool& newPanelHandled, bool& narHandled, bool& uiConsumedClick,
                                         bool& setHandled, bool& scrHandled, bool& eiHandled) {
  namespace pr = editor::panel_router;
  using DK = editor::dock_host::Kind;
  auto& p = rt.panels;
  auto& ed = rt.ed;
  const bool profHandled = !dockHandled && p.prof && gateSimple(editor::dock_host::idOf(DK::Profiler), [&](const SDL_Event& ev) { return p.prof->handleEvent(ev, dockShown(DK::Profiler, ed.showProfiler)); });
  const bool consoleHandled = !dockHandled && p.console && gateSimple(editor::dock_host::idOf(DK::Console), [&](const SDL_Event& ev) { return p.console->handleEvent(ev, dockShown(DK::Console, ed.showConsole)); });
  const bool hierHandled = !dockHandled && p.hierarchy && dockShown(DK::Hierarchy, ed.showHierarchy) && gateSimple(pr::kHierarchyHandle, [&](const SDL_Event& ev) { return p.hierarchy->handleEvent(ev); });
  eiHandled = !dockHandled && p.editorInfo && ed.showEditorInfo && p.editorInfo->handleEvent(e, true);
  if (!dockHandled && p.narrative && dockShown(DK::Narrative, ed.showNarrative))
    narHandled = gate(pr::kNarrativeHandle, [&](const SDL_Event& ev) { return !shortcutKey && p.narrative->handleEvent(ev); }, [&] { p.narrative->releaseKeyboard(); });
  if (!dockHandled && p.shaderGraph && dockShown(DK::ShaderGraph, ed.showShaderGraph))
    if (gate(pr::kShaderGraphHandle, [&](const SDL_Event& ev) { return !shortcutKey && p.shaderGraph->handleEvent(ev); }, [&] { p.shaderGraph->releaseKeyboard(); })) newPanelHandled = true;
  if (!dockHandled && !newPanelHandled && p.fluid && dockShown(DK::Fluid, ed.showFluid))
    if (gate(pr::kFluidHandle, [&](const SDL_Event& ev) { return !shortcutKey && p.fluid->handleEvent(ev); }, [&] { p.fluid->releaseKeyboard(); })) newPanelHandled = true;
  if (!dockHandled && !newPanelHandled && p.sss && dockShown(DK::SssCurve, ed.showSssCurve)) {
    if (p.sss->isLocal() && ed.scene.world().alive(p.sssLocalTarget))
      if (auto* sl = ed.scene.world().get<ed_::SssLocalComp>(p.sssLocalTarget)) p.sss->rebindLocal(&sl->curve);
    if (gate(pr::kSssCurveHandle, [&](const SDL_Event& ev) { return !shortcutKey && p.sss->handleEvent(ev); }, [&] { p.sss->releaseKeyboard(); })) { newPanelHandled = true; ed.requestFrame(); }
  }
  if (!dockHandled && !newPanelHandled && p.animGraph && dockShown(DK::AnimGraph, ed.showAnimGraph))
    if (gate(pr::kAnimGraphHandle, [&](const SDL_Event& ev) { return !shortcutKey && p.animGraph->handleEvent(ev); }, [&] { p.animGraph->releaseKeyboard(); })) newPanelHandled = true;
  if (newPanelHandled) ed.requestFrame();
  const bool inspHandled = !dockHandled && !hierHandled && !newPanelHandled && p.inspector && dockShown(DK::Inspector, ed.showInspector) && gateSimple(pr::kInspectorHandle, [&](const SDL_Event& ev) { return p.inspector->handleEvent(ev); });
  if (inspHandled) gInspDirty = true;
  if (inspHandled && !ed.selectedMaterialPath.empty() && !ed.scene.world().alive(ed.selected) &&
      (e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_KEY_DOWN)) {
    std::string err;
    if (editor::material_asset::save(ed.project.root.string(), ed.selectedMaterialAsset, err)) ed.materials.poll(ed.project.root.string());
  }
  setHandled = !dockHandled && !hierHandled && !newPanelHandled && !inspHandled && p.settings && dockShown(DK::Settings, ed.showSettings) && gateSimple(pr::kSettingsHandle, [&](const SDL_Event& ev) { return !shortcutKey && p.settings->handleEvent(ev); });
  scrHandled = !dockHandled && !hierHandled && !newPanelHandled && gScriptPanel && gScriptPanel->handleEvent(e, ed);
  const bool codHandled = !dockHandled && !hierHandled && !newPanelHandled && p.coding && dockShown(DK::Coding, ed.showCoding) && gateSimple(pr::kCodingHandle, [&](const SDL_Event& ev) { return p.coding->handleEvent(ev); });
  const bool scnHandled = !dockHandled && !hierHandled && !newPanelHandled && p.scenes && gateSimple(pr::kScenesHandle, [&](const SDL_Event& ev) { return p.scenes->handleEvent(ev, dockShown(DK::Scenes, ed.showScenes)); });
  const bool asstHandled = !dockHandled && !hierHandled && !newPanelHandled && p.assets && gateSimple(pr::kAssetsHandle, [&](const SDL_Event& ev) { return p.assets->handleEvent(ev, dockShown(DK::Assets, ed.showAssets)); });
  uiConsumedClick = hierHandled || inspHandled || setHandled || scrHandled || codHandled || scnHandled || asstHandled || consoleHandled || profHandled;
}

inline void handlePostViewAndGlobalEvents(MainRuntime& rt, const SDL_Event& e, bool sceneFrameHandled) {
  auto& ed = rt.ed;
  if (ed.logKeys && (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP))
    tool::logInfo(std::string("[keys] ") + (e.type == SDL_EVENT_KEY_DOWN ? "down " : "up ") + SDL_GetKeyName(e.key.key) + (e.key.repeat ? " (repeat)" : "") + (SDL_TextInputActive(rt.window) ? " [text field]" : ""));
  if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && !SDL_TextInputActive(rt.window))
    editor::globalShortcut(ed, e.key, rt.cfg.playerMode, sceneFrameHandled, rt.quit);
  if (ed.logKeys && e.type == SDL_EVENT_TEXT_INPUT) tool::logInfo(std::string("[keys] text '") + (e.text.text ? e.text.text : "") + "'");
  if (e.type == SDL_EVENT_MOUSE_MOTION && ed.view.freeFly) { ed.view.mouseDX += e.motion.xrel; ed.view.mouseDY += e.motion.yrel; }
  if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED) editor::touchAssets();
  if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && e.window.windowID == SDL_GetWindowID(rt.window)))
    editor::requestQuit(ed, rt.quitState.wants, !rt.cfg.headless && rt.cfg.bo.maxFrames <= 0 && !rt.cfg.playerMode ? modalConfirm() : editor::ConfirmFn{});
  if (e.type == SDL_EVENT_DROP_FILE && e.drop.data) {
    if (gSpritePanel && gSpritePanel->containsPoint(e.drop.x, e.drop.y)) ed.spriteAssignImport = true;
    editor::queueImport(e.drop.data);
  }
}

inline void dispatchEditorEvent(MainRuntime& rt, const SDL_Event& e, int& nEvents) {
  auto& ed = rt.ed;
  auto& p = rt.panels;
  rt.trailingAt = static_cast<double>(SDL_GetTicksNS()) * 1e-9 + 0.45;
  if (!rt.splash.done() && (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_KEY_DOWN)) { rt.splash.skip(); ed.requestFrame(); return; }
  if (editor::fullscreenEscape(e) || forwardTouch(ed, e, rt.window, gameOnly(rt) || dockShown(editor::dock_host::Kind::Game, ed.showGame))) return;
  editor::frameInput().onEvent(e);
  handleDragRefAndLeftGuard(rt, e);
  if (editor::fullscreenInput(e) && !(gModal && gModal->isOpen())) {
    gGamePanel->handleEvent(e);
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) editor::globalShortcut(ed, e.key, rt.cfg.playerMode, false, rt.quit);
    return;
  }
  const bool hoverOnly = e.type == SDL_EVENT_MOUSE_MOTION && e.motion.state == 0 && !ed.view.freeFly;
  struct WakeOnExit { int& n; bool pending; ~WakeOnExit() { if (pending) ++n; } } wake{nEvents, !hoverOnly};
  const bool clickOrWheel = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_MOUSE_WHEEL;
  const bool inspPopupOpen = p.inspector && dockShown(editor::dock_host::Kind::Inspector, ed.showInspector) && p.inspector->popupOpen();
  const bool setPopupOpen = p.settings && dockShown(editor::dock_host::Kind::Settings, ed.showSettings) && p.settings->overlayOpen();
  const bool pointerEvt = isPointerEvent(e);
  const float ptrX = pointerEvt ? pointerX(e) : 0.f, ptrY = pointerEvt ? pointerY(e) : 0.f;
  const editor::panel_router::Phase ptrPhase =
      (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_FINGER_DOWN) ? editor::panel_router::Phase::Down
      : (e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED)
          ? editor::panel_router::Phase::Up
      : e.type == SDL_EVENT_MOUSE_WHEEL ? editor::panel_router::Phase::Wheel
                                        : editor::panel_router::Phase::Move;
  const editor::panel_router::PointerId ptrId = (e.type >= SDL_EVENT_FINGER_DOWN && e.type <= SDL_EVENT_FINGER_CANCELED)
                                                    ? static_cast<editor::panel_router::PointerId>(e.tfinger.fingerID) + 1u
                                                    : editor::panel_router::kMousePointer;
  // Encerra a captura tanto no soltar do mouse quanto no fim/cancelamento de toque (evita trava no gPanelRouter).
  const bool ptrReleased = e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED;
  struct PressEnd { bool up; editor::panel_router::PointerId id; ~PressEnd() { if (up) gPanelRouter.endPress(id); } } pressEnd{ptrReleased, ptrId};
  SDL_Event offEvt = e;
  if (offEvt.type == SDL_EVENT_MOUSE_MOTION) offEvt.motion.x = offEvt.motion.y = -1.0e6f;
  const auto gate = [&](ToolEngine::SpriteUi::UIHandle h, auto&& fn, auto&& onBlocked) -> bool {
    if (!pointerEvt) return fn(e);
    const editor::panel_router::Route r = gPanelRouter.route(h, ptrPhase, ptrX, ptrY, ptrId);
    if (r == editor::panel_router::Route::Deliver) {
      const bool used = fn(e);
      if (used && ptrPhase == editor::panel_router::Phase::Down) gPanelRouter.beginPress(h, ptrId);
      return used;
    }
    onBlocked();
    if (r == editor::panel_router::Route::HoverOff) (void)fn(offEvt);
    return false;
  };
  const auto gateSimple = [&](ToolEngine::SpriteUi::UIHandle h, auto&& fn) { return gate(h, fn, [] {}); };
  const bool popupOnArrival = pointerEvt && ((gModal && gModal->isOpen()) || (p.menu && p.menu->popupOpen()) ||
                                             (p.hierarchy && p.hierarchy->hasOpenMenu()) || inspPopupOpen || setPopupOpen);
  if (handleModalMenuAndPopupEvents(rt, e, offEvt, pointerEvt, inspPopupOpen, setPopupOpen)) return;
  const bool dockHandled = !gameOnly(rt) && gDock && gDock->onEvent(e);
  [[maybe_unused]] const bool spriteUiHandled = rt.spriteUiDiagnostics.handleEvent(e, ed.showSpriteUiDiagnostics);
  const FramedToolState ft = handleFramedToolEvents(rt, e, dockHandled, gateSimple);
  const bool shortcutKey = e.type == SDL_EVENT_KEY_DOWN && (e.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) != 0;
  bool newPanelHandled = false, narHandled = false, uiConsumedClick = false, setHandled = false, scrHandled = false, eiHandled = false;
  handleWorkspaceAndNodePanels(rt, e, dockHandled, shortcutKey, gate, gateSimple, newPanelHandled, narHandled, uiConsumedClick, setHandled, scrHandled, eiHandled);
  if (e.type == SDL_EVENT_MOUSE_WHEEL && (dockHandled || newPanelHandled || narHandled || uiConsumedClick || ft.helpHandled || ft.inputHandled || eiHandled || ft.mcpAction != editor::mcp_panel::Action::None))
    editor::frameInput().wheel -= e.wheel.y;
  const bool uiOwnsPointer = dockHandled || newPanelHandled || uiConsumedClick || narHandled || ft.helpHandled || ft.inputHandled || eiHandled ||
                             ft.testMapAction != editor::testmap::Action::None || ft.exportAction != editor::exportui::Action::None ||
                             ft.nodeResult.kind != editor::nodeui::Result::Kind::None || ft.mcpAction != editor::mcp_panel::Action::None || popupOnArrival;
  const bool viewMaySee = pointerEvt ? trackMainPointer(e, uiOwnsPointer) : (!dockHandled && !newPanelHandled && !uiConsumedClick);
  if (clickOrWheel && !viewMaySee && !popupOnArrival && !setHandled && !scrHandled && !newPanelHandled) wake.pending = false;
  const bool sceneFrameHandled = viewMaySee && forwardViewEvent(e, dockShown(editor::dock_host::Kind::Scene, ed.showScene), dockShown(editor::dock_host::Kind::Game, ed.showGame));
  handlePostViewAndGlobalEvents(rt, e, sceneFrameHandled);
}

inline void stepMainUpdate(MainRuntime& rt, Uint64 frameStart, editor::ZoneTimer& zone, int nEvents) {
  auto& ed = rt.ed;
  auto& p = rt.panels;
  {
    static tool::Entity lastSel{};
    if (!(lastSel == ed.selected)) { lastSel = ed.selected; ++nEvents; }
  }
  ed.idleFrames = nEvents > 0 ? 0 : ed.idleFrames + 1;
  zone.restart(editor::Zone::Update);
  ed.time = static_cast<double>(frameStart - rt.t0) * 1e-9;
  ed.scene.setClock(ed.time);
  ed.scene.collectPool(ed.time);
  ed.uiTyping = SDL_TextInputActive(rt.window);
  if (!ed.playing) ed.tickProgressiveTests();
  if (p.mcpConfirmActive && (!gModal || !gModal->isOpen())) {
    p.mcpConfirmActive = false;
    auto cancelCb = std::move(p.mcpConfirmCancel);
    p.mcpConfirmCancel = {};
    if (cancelCb) cancelCb();
  }
  { tool::CpuPassScope cs(ed.gpuDev.get(), "upd:console"); editor::consoleTick(ed); }
  if (!rt.cfg.consoleScript.empty() && editor::consoleScriptDone(ed)) rt.quit = true;
  { tool::CpuPassScope cs(ed.gpuDev.get(), "upd:play tick"); ed.tick(rt.cfg.bo.benchDt > 0.0 ? rt.cfg.bo.benchDt : rt.frameClock.dt()); }
  zone.restart(editor::Zone::Present);
  ed.beginRenderStatsFrame();
  zone.restart(editor::Zone::Update);
  if (!ed.paused) {
    tool::CpuPassScope cs(ed.gpuDev.get(), "upd:particles");
    ed.updateFx(static_cast<float>(rt.cfg.bo.benchDt > 0.0 ? rt.cfg.bo.benchDt : rt.frameClock.dt()));
  }
  { tool::CpuPassScope cs(ed.gpuDev.get(), "upd:imports"); editor::processImports(ed); syncTextureCompression(ed); }
  {
    static editor::ProjectWatch projectWatch;
    if (projectWatch.poll(ed.project.root)) {
      ed.lib.clearFailedTextures();
      editor::touchAssets();
      if (!ed.playing) {
        ed.scene.world().eachRead<editor::ScriptComp>([&](tool::Entity, const editor::ScriptComp& sc) {
          if (sc.path[0] == '\0') return;
          std::string src;
          if (editor::readTextFile(ed.project.resolve(sc.path), src, 1u << 20))
            (void)ed.scriptHost.requestBackgroundBuild(src, std::filesystem::path(sc.path).filename().string());
        });
      }
      ed.requestFrame();
    }
  }
  editor::openPendingProject(ed, modalConfirm());
  editor::stepQuit(ed, rt.quitState, rt.quit, !rt.cfg.headless && !rt.cfg.playerMode, modalConfirm());
  if (ed.view.flyChanged) {
    ed.view.flyChanged = false;
    ed.view.mouseDX = ed.view.mouseDY = 0.f;
    SDL_SetWindowRelativeMouseMode(rt.window, ed.view.freeFly);
  }
  zone.stop();
}

}   // namespace editor::main_rt
