#pragma once
// Espera ociosa, roteamento de eventos SDL/teclado/paineis e atualizacao pos-eventos.
#include "gamepad_start_policy.hpp"
#include "mouse_lock.hpp"
#if defined(__ANDROID__)
#include "tool/rhi/present_rebind.hpp"
#endif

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
                      ed.apiPending >= 0 || editor::consoleBusy(ed);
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
  editor::ZoneTimer pumpZone(rt.ed.prof, editor::Zone::Events);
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

struct WorkspacePanelResult {
  bool newPanelHandled = false;
  bool narHandled = false;
  bool uiConsumedClick = false;
  bool setHandled = false;
  bool scrHandled = false;
  bool eiHandled = false;
};

template <typename Panel, typename GateFn>
inline bool gateNodePanel(bool enabled, ToolEngine::SpriteUi::UIHandle h, bool shortcutKey, Panel* panel, GateFn&& gate) {
  if (!enabled || !panel) return false;
  return gate(h, [&](const SDL_Event& ev) { return !shortcutKey && panel->handleEvent(ev); },
              [&] { panel->releaseKeyboard(); });
}

inline void rebindSssLocalCurve(editor::Editor& ed, editor::SssCurvePanel& sss, tool::Entity target) {
  if (sss.isLocal() && ed.scene.world().alive(target))
    if (auto* sl = ed.scene.world().get<ed_::SssLocalComp>(target)) sss.rebindLocal(&sl->curve);
}

// Roteia eventos para os paineis de grafo (Narrative, ShaderGraph, Fluid, SSS, AnimGraph) com exclusividade de clique.
template <typename GateFn>
inline bool handleNodeGraphPanels(MainRuntime& rt, bool dockHandled, bool shortcutKey, GateFn&& gate, bool& narHandled) {
  namespace pr = editor::panel_router;
  using DK = editor::dock_host::Kind;
  auto& p = rt.panels;
  auto& ed = rt.ed;
  narHandled = gateNodePanel(!dockHandled && dockShown(DK::Narrative, ed.showNarrative), pr::kNarrativeHandle, shortcutKey, p.narrative.get(), gate);
  bool newPanelHandled = gateNodePanel(!dockHandled && dockShown(DK::ShaderGraph, ed.showShaderGraph), pr::kShaderGraphHandle, shortcutKey, p.shaderGraph.get(), gate);
  if (!newPanelHandled)
    newPanelHandled = gateNodePanel(!dockHandled && dockShown(DK::Fluid, ed.showFluid), pr::kFluidHandle, shortcutKey, p.fluid.get(), gate);
  if (!dockHandled && !newPanelHandled && p.sss && dockShown(DK::SssCurve, ed.showSssCurve)) {
    rebindSssLocalCurve(ed, *p.sss, p.sssLocalTarget);
    if (gateNodePanel(true, pr::kSssCurveHandle, shortcutKey, p.sss.get(), gate)) { newPanelHandled = true; ed.requestFrame(); }
  }
  if (!newPanelHandled)
    newPanelHandled = gateNodePanel(!dockHandled && dockShown(DK::AnimGraph, ed.showAnimGraph), pr::kAnimGraphHandle, shortcutKey, p.animGraph.get(), gate);
  if (newPanelHandled) ed.requestFrame();
  return newPanelHandled;
}

// Roteia o Inspector e salva o material editado em disco quando nao ha entidade selecionada.
template <typename GateSimpleFn>
inline bool handleInspectorAndMaterialSave(MainRuntime& rt, const SDL_Event& e, bool active, GateSimpleFn&& gateSimple) {
  auto& p = rt.panels;
  auto& ed = rt.ed;
  if (!active || !p.inspector) return false;
  const bool inspHandled = gateSimple(editor::panel_router::kInspectorHandle, [&](const SDL_Event& ev) { return p.inspector->handleEvent(ev); });
  if (!inspHandled) return false;
  gInspDirty = true;
  if (!ed.selectedMaterialPath.empty() && !ed.scene.world().alive(ed.selected) &&
      (e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_KEY_DOWN)) {
    std::string err;
    if (editor::material_asset::save(ed.project.root.string(), ed.selectedMaterialAsset, err)) ed.materials.poll(ed.project.root.string());
  }
  return true;
}

// Roteia Profiler, Console, Hierarchy e EditorInfo.
template <typename GateSimpleFn>
inline bool handleTopWorkspacePanels(MainRuntime& rt, const SDL_Event& e, bool dockHandled, GateSimpleFn&& gateSimple,
                                     bool& hierHandled, bool& eiHandled) {
  namespace pr = editor::panel_router;
  using DK = editor::dock_host::Kind;
  auto& p = rt.panels;
  auto& ed = rt.ed;
  const bool profHandled = !dockHandled && p.prof && gateSimple(editor::dock_host::idOf(DK::Profiler), [&](const SDL_Event& ev) { return p.prof->handleEvent(ev, dockShown(DK::Profiler, ed.showProfiler)); });
  const bool consoleHandled = !dockHandled && p.console && gateSimple(editor::dock_host::idOf(DK::Console), [&](const SDL_Event& ev) { return p.console->handleEvent(ev, dockShown(DK::Console, ed.showConsole)); });
  hierHandled = !dockHandled && p.hierarchy && dockShown(DK::Hierarchy, ed.showHierarchy) && gateSimple(pr::kHierarchyHandle, [&](const SDL_Event& ev) { return p.hierarchy->handleEvent(ev); });
  eiHandled = !dockHandled && p.editorInfo && ed.showEditorInfo && p.editorInfo->handleEvent(e, true);
  return profHandled || consoleHandled || hierHandled;
}

// Roteia Settings, Script e Coding.
template <typename GateSimpleFn>
inline bool handleDockToolPanels(MainRuntime& rt, const SDL_Event& e, bool subActive, bool inspHandled, bool shortcutKey,
                                 GateSimpleFn&& gateSimple, WorkspacePanelResult& res) {
  namespace pr = editor::panel_router;
  using DK = editor::dock_host::Kind;
  auto& p = rt.panels;
  auto& ed = rt.ed;
  res.setHandled = subActive && !inspHandled && p.settings && dockShown(DK::Settings, ed.showSettings) &&
                   gateSimple(pr::kSettingsHandle, [&](const SDL_Event& ev) { return !shortcutKey && p.settings->handleEvent(ev); });
  res.scrHandled = subActive && gScriptPanel && gScriptPanel->handleEvent(e, ed);
  const bool codHandled = subActive && p.coding && dockShown(DK::Coding, ed.showCoding) &&
                          gateSimple(pr::kCodingHandle, [&](const SDL_Event& ev) { return p.coding->handleEvent(ev); });
  return res.setHandled || res.scrHandled || codHandled;
}

// Roteia Scenes e Assets.
template <typename GateSimpleFn>
inline bool handleContentBrowserPanels(MainRuntime& rt, bool subActive, GateSimpleFn&& gateSimple) {
  namespace pr = editor::panel_router;
  using DK = editor::dock_host::Kind;
  auto& p = rt.panels;
  auto& ed = rt.ed;
  const bool scnHandled = subActive && p.scenes && gateSimple(pr::kScenesHandle, [&](const SDL_Event& ev) { return p.scenes->handleEvent(ev, dockShown(DK::Scenes, ed.showScenes)); });
  const bool asstHandled = subActive && p.assets && gateSimple(pr::kAssetsHandle, [&](const SDL_Event& ev) { return p.assets->handleEvent(ev, dockShown(DK::Assets, ed.showAssets)); });
  return scnHandled || asstHandled;
}

template <typename GateFn, typename GateSimpleFn>
inline WorkspacePanelResult handleWorkspaceAndNodePanels(MainRuntime& rt, const SDL_Event& e, bool dockHandled, bool shortcutKey,
                                                         GateFn&& gate, GateSimpleFn&& gateSimple) {
  WorkspacePanelResult res;
  bool hierHandled = false;
  const bool topConsumed = handleTopWorkspacePanels(rt, e, dockHandled, gateSimple, hierHandled, res.eiHandled);
  res.newPanelHandled = handleNodeGraphPanels(rt, dockHandled, shortcutKey, gate, res.narHandled);
  const bool subActive = !dockHandled && !hierHandled && !res.newPanelHandled;
  const bool inspHandled = handleInspectorAndMaterialSave(
      rt, e, subActive && dockShown(editor::dock_host::Kind::Inspector, rt.ed.showInspector), gateSimple);
  const bool dockConsumed = handleDockToolPanels(rt, e, subActive, inspHandled, shortcutKey, gateSimple, res);
  const bool contentConsumed = handleContentBrowserPanels(rt, subActive, gateSimple);
  res.uiConsumedClick = topConsumed || inspHandled || dockConsumed || contentConsumed;
  return res;
}

// Android: a SDL para o laco enquanto o app esta minimizado; na volta a janela nativa e outra.
inline void rebindAfterForeground([[maybe_unused]] MainRuntime& rt, [[maybe_unused]] const SDL_Event& e) {
#if defined(__ANDROID__)
  if (e.type == SDL_EVENT_DID_ENTER_FOREGROUND && rt.ed.gpuDev && rt.ed.uiGpuActive)
    tool::rhi::rebindPresentWindow(*rt.ed.gpuDev, rt.presentWindow.recreate(editor::presentParent(rt.window)));
#endif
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
  rebindAfterForeground(rt, e);
  if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && e.window.windowID == SDL_GetWindowID(rt.window)))
    editor::requestQuit(ed, rt.quitState.wants, !rt.cfg.headless && rt.cfg.bo.maxFrames <= 0 && !rt.cfg.playerMode ? modalConfirm() : editor::ConfirmFn{});
  if (e.type == SDL_EVENT_DROP_FILE && e.drop.data) {
    if (gSpritePanel && gSpritePanel->containsPoint(e.drop.x, e.drop.y)) ed.spriteAssignImport = true;
    editor::queueImport(e.drop.data);
  }
}

struct PointerEventInfo {
  bool pointerEvt = false;
  float x = 0.f;
  float y = 0.f;
  editor::panel_router::Phase phase = editor::panel_router::Phase::Move;
  editor::panel_router::PointerId id = editor::panel_router::kMousePointer;
  bool released = false;
};

struct PopupArrivalInfo {
  bool inspPopupOpen = false;
  bool setPopupOpen = false;
  bool popupOnArrival = false;
};

struct PanelRouteResult {
  bool handled = false;
  bool keepWake = true;
  bool sceneFrameHandled = false;
};

// Trata toque em tela cheia e entrada direta em Game-only antes do roteamento de paineis.
inline bool handleEarlyEventBypass(MainRuntime& rt, const SDL_Event& e) {
  auto& ed = rt.ed;
  if (editor::fullscreenEscape(e) || forwardTouch(ed, e, rt.window, gameOnly(rt) || dockShown(editor::dock_host::Kind::Game, ed.showGame)))
    return true;
  editor::frameInput().onEvent(e);
  if (editor::mouseLock().takes(e, gGamePanel && gGamePanel->hovered())) return true;
  handleDragRefAndLeftGuard(rt, e);
  if (editor::fullscreenInput(e) && !(gModal && gModal->isOpen())) {
    gGamePanel->handleEvent(e);
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) editor::globalShortcut(ed, e.key, rt.cfg.playerMode, false, rt.quit);
    return true;
  }
  return false;
}

// Extrai posicao, fase e identificador de ponteiro (mouse ou toque) para o roteador de paineis.
inline PointerEventInfo classifyPointerEvent(const SDL_Event& e) {
  PointerEventInfo info;
  info.pointerEvt = isPointerEvent(e);
  if (info.pointerEvt) {
    info.x = pointerX(e);
    info.y = pointerY(e);
  }
  info.phase =
      (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_FINGER_DOWN) ? editor::panel_router::Phase::Down
      : (e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED)
          ? editor::panel_router::Phase::Up
      : e.type == SDL_EVENT_MOUSE_WHEEL ? editor::panel_router::Phase::Wheel
                                        : editor::panel_router::Phase::Move;
  info.id = (e.type >= SDL_EVENT_FINGER_DOWN && e.type <= SDL_EVENT_FINGER_CANCELED)
                ? static_cast<editor::panel_router::PointerId>(e.tfinger.fingerID) + 1u
                : editor::panel_router::kMousePointer;
  // Encerra a captura tanto no soltar do mouse quanto no fim/cancelamento de toque (evita trava no gPanelRouter).
  info.released = e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED;
  return info;
}

// Verifica se algum modal, menu ou popup ja estava aberto antes da entrega do evento.
inline PopupArrivalInfo detectPopupArrival(const MainRuntime& rt, bool pointerEvt) {
  const auto& ed = rt.ed;
  const auto& p = rt.panels;
  PopupArrivalInfo pop;
  pop.inspPopupOpen = p.inspector && dockShown(editor::dock_host::Kind::Inspector, ed.showInspector) && p.inspector->popupOpen();
  pop.setPopupOpen = p.settings && dockShown(editor::dock_host::Kind::Settings, ed.showSettings) && p.settings->overlayOpen();
  pop.popupOnArrival = pointerEvt && ((gModal && gModal->isOpen()) || (p.menu && p.menu->popupOpen()) ||
                                      (p.hierarchy && p.hierarchy->hasOpenMenu()) || pop.inspPopupOpen || pop.setPopupOpen);
  return pop;
}

template <typename Fn, typename BlockedFn>
inline bool gatePanelEvent(const SDL_Event& e, const SDL_Event& offEvt, const PointerEventInfo& ptr,
                           ToolEngine::SpriteUi::UIHandle h, Fn&& fn, BlockedFn&& onBlocked) {
  if (!ptr.pointerEvt) return fn(e);
  const editor::panel_router::Route r = gPanelRouter.route(h, ptr.phase, ptr.x, ptr.y, ptr.id);
  if (r == editor::panel_router::Route::Deliver) {
    const bool used = fn(e);
    if (used && ptr.phase == editor::panel_router::Phase::Down) gPanelRouter.beginPress(h, ptr.id);
    return used;
  }
  onBlocked();
  if (r == editor::panel_router::Route::HoverOff) (void)fn(offEvt);
  return false;
}

// Decide se a viewport pode receber o evento e se cliques sem efeito devem suprimir o wake.
inline bool resolveViewDelivery(const SDL_Event& e, bool pointerEvt, bool uiOwnsPointer, bool dockHandled,
                                bool popupOnArrival, const WorkspacePanelResult& ws, bool& keepWake) {
  const bool viewMaySee = pointerEvt ? trackMainPointer(e, uiOwnsPointer)
                                     : (!dockHandled && !ws.newPanelHandled && !ws.uiConsumedClick);
  const bool clickOrWheel = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP ||
                            e.type == SDL_EVENT_MOUSE_WHEEL;
  if (clickOrWheel && !viewMaySee && !popupOnArrival && !ws.setHandled && !ws.scrHandled && !ws.newPanelHandled)
    keepWake = false;
  return viewMaySee;
}

// Algum painel usou o evento? O primeiro valor tambem desconta a rodinha; o segundo so tira o ponteiro da vista.
struct UiClaim {
  bool consumed = false;
  bool ownsPointer = false;
};

inline UiClaim claimOf(const FramedToolState& ft, const WorkspacePanelResult& ws, bool dockHandled, bool popupOnArrival) {
  UiClaim c;
  c.consumed = dockHandled || ws.newPanelHandled || ws.uiConsumedClick || ws.narHandled || ft.helpHandled || ft.inputHandled ||
               ws.eiHandled || ft.mcpAction != editor::mcp_panel::Action::None;
  c.ownsPointer = c.consumed || ft.testMapAction != editor::testmap::Action::None ||
                  ft.exportAction != editor::exportui::Action::None ||
                  ft.nodeResult.kind != editor::nodeui::Result::Kind::None || popupOnArrival;
  return c;
}

// Roteia o evento pelos paineis modais, dock, ferramentas emolduradas, workspace e viewports Scene/Game.
inline PanelRouteResult routePanelAndViewEvents(MainRuntime& rt, const SDL_Event& e, const PointerEventInfo& ptr) {
  auto& ed = rt.ed;
  const PopupArrivalInfo pop = detectPopupArrival(rt, ptr.pointerEvt);
  SDL_Event offEvt = e;
  if (offEvt.type == SDL_EVENT_MOUSE_MOTION) offEvt.motion.x = offEvt.motion.y = -1.0e6f;
  const auto gate = [&](ToolEngine::SpriteUi::UIHandle h, auto&& fn, auto&& onBlocked) {
    return gatePanelEvent(e, offEvt, ptr, h, fn, onBlocked);
  };
  const auto gateSimple = [&](ToolEngine::SpriteUi::UIHandle h, auto&& fn) { return gate(h, fn, [] {}); };
  if (handleModalMenuAndPopupEvents(rt, e, offEvt, ptr.pointerEvt, pop.inspPopupOpen, pop.setPopupOpen))
    return {true, true, false};
  const bool dockHandled = !gameOnly(rt) && gDock && gDock->onEvent(e);
  [[maybe_unused]] const bool spriteUiHandled = rt.spriteUiDiagnostics.handleEvent(e, ed.showSpriteUiDiagnostics);
  const FramedToolState ft = handleFramedToolEvents(rt, e, dockHandled, gateSimple);
  const bool shortcutKey = e.type == SDL_EVENT_KEY_DOWN && (e.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) != 0;
  const WorkspacePanelResult ws = handleWorkspaceAndNodePanels(rt, e, dockHandled, shortcutKey, gate, gateSimple);
  const UiClaim claim = claimOf(ft, ws, dockHandled, pop.popupOnArrival);
  if (e.type == SDL_EVENT_MOUSE_WHEEL && claim.consumed) editor::frameInput().wheel -= e.wheel.y;
  PanelRouteResult res;
  const bool viewMaySee = resolveViewDelivery(e, ptr.pointerEvt, claim.ownsPointer, dockHandled, pop.popupOnArrival, ws, res.keepWake);
  res.sceneFrameHandled = viewMaySee && forwardViewEvent(e, dockShown(editor::dock_host::Kind::Scene, ed.showScene),
                                                         dockShown(editor::dock_host::Kind::Game, ed.showGame));
  return res;
}

inline void dispatchEditorEvent(MainRuntime& rt, const SDL_Event& e, int& nEvents) {
  auto& ed = rt.ed;
  rt.trailingAt = static_cast<double>(SDL_GetTicksNS()) * 1e-9 + 0.45;
  if (handleEarlyEventBypass(rt, e)) return;
  const bool hoverOnly = e.type == SDL_EVENT_MOUSE_MOTION && e.motion.state == 0 && !ed.view.freeFly;
  struct WakeOnExit { int& n; bool pending; ~WakeOnExit() { if (pending) ++n; } } wake{nEvents, !hoverOnly};
  const PointerEventInfo ptr = classifyPointerEvent(e);
  struct PressEnd { bool up; editor::panel_router::PointerId id; ~PressEnd() { if (up) gPanelRouter.endPress(id); } } pressEnd{ptr.released, ptr.id};
  const PanelRouteResult route = routePanelAndViewEvents(rt, e, ptr);
  if (!route.keepWake) wake.pending = false;
  if (route.handled) return;
  handlePostViewAndGlobalEvents(rt, e, route.sceneFrameHandled);
}

// Deixa as DLLs dos scripts da cena compilando em segundo plano, para o primeiro Play nao esperar por elas.
inline void buildSceneScripts(editor::Editor& ed) {
  ed.scene.world().eachRead<editor::ScriptComp>([&](tool::Entity, const editor::ScriptComp& sc) {
    if (sc.path[0] == '\0') return;
    std::string src;
    if (!editor::readTextFile(ed.project.resolve(sc.path), src, 1u << 20)) {
      tool::debug().report("TOOL-W208", tool::Severity::Warning, "script nao lido, sem compilacao antecipada: " + std::string(sc.path));
      return;
    }
    // Falso so quer dizer "fila ocupada" ou "ja compilado em cache": nao e erro, nada a avisar.
    ed.scriptHost.requestBackgroundBuild(src, std::filesystem::path(sc.path).filename().string());
  });
}

// Mouse preso: pela camera livre da cena (Alt) ou pelo jogo (tool::lockMouse).
inline void applyMouseMode(MainRuntime& rt) {
  auto& ed = rt.ed;
  const bool lockChanged = editor::mouseLock().update(ed.playing && !ed.paused && ed.scriptHost.isOpen() && ed.scriptHost.mouseWanted);
  if (ed.view.flyChanged || lockChanged) {
    ed.view.flyChanged = false;
    ed.view.mouseDX = ed.view.mouseDY = 0.f;
    if (!SDL_SetWindowRelativeMouseMode(rt.window, ed.view.freeFly || editor::mouseLock().held()) && rt.window)
      ed.scriptHost.warn(nullptr, "TOOL-S019", std::string("lockMouse: o sistema nao prendeu o mouse: ") + SDL_GetError());
  }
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
  // Inicializa gamepad sob demanda (Play, Input Map ou player): evita ~200-300 ms sincronos no 1o quadro da abertura.
  if (!rt.gamepadStarted && editor::gamepadStartNeeded(ed.playing, ed.showInputMap, rt.cfg.playerMode)) {
    tool::CpuPassScope uiCpu(ed.gpuDev.get(), "cpu:initGamepad");
    rt.gamepadStarted = true;
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) tool::logWarn(std::string("SDL gamepad: ") + SDL_GetError());
  }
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
    tool::CpuPassScope cs(ed.gpuDev.get(), "upd:projectWatch");
    static editor::ProjectWatch projectWatch;
    const editor::WatchEvent watch = projectWatch.poll(ed.project.root);
    // Abrir ou trocar de projeto ja recarrega as listas (boot/switchProject): so os scripts faltam.
    if (watch == editor::WatchEvent::Changed) {
      ed.lib.clearFailedTextures();
      editor::touchAssets();
      ed.requestFrame();
    }
    if (watch != editor::WatchEvent::None && !ed.playing) buildSceneScripts(ed);
  }
  editor::openPendingProject(ed, modalConfirm());
  editor::stepQuit(ed, rt.quitState, rt.quit, !rt.cfg.headless && !rt.cfg.playerMode, modalConfirm());
  applyMouseMode(rt);
  zone.stop();
}

}   // namespace editor::main_rt
