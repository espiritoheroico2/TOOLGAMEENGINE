#pragma once
// Criacao dos paineis SpriteUI, registro no dock e roteamento de areas no panel_router.

namespace editor::main_rt {

inline void bindConsoleHostCallbacks(int argc, char** argv, MainRuntime& rt) {
  auto& ed = rt.ed;
  auto& p = rt.panels;
  editor::ConsoleHost& ch = editor::consoleHostOf(ed);
  ch.beginProfilerExport = [&p]() {
    if (!p.prof) return false;
    p.prof->beginExport(static_cast<double>(SDL_GetTicksNS()) * 1e-9);
    return true;
  };
  ch.profilerExporting = [&p]() { return p.prof && p.prof->exporting(); };
  ch.profilerExportStatus = [&p]() { return p.prof ? p.prof->exportStatus() : std::string(); };
  ch.viewVisible = [&ed](bool game) {
    return game ? dockShown(editor::dock_host::Kind::Game, ed.showGame) : dockShown(editor::dock_host::Kind::Scene, ed.showScene);
  };
  ch.showBothViews = [&ed] {
    if (!gDock) return false;
    ed.showScene = ed.showGame = true;
    ed.requestFrame();
    return gDock->showSideBySide(editor::dock_host::idOf(editor::dock_host::Kind::Scene), editor::dock_host::idOf(editor::dock_host::Kind::Game));
  };
  ch.showView = [&ed](bool game) {
    if (!gDock) return false;
    (game ? ed.showGame : ed.showScene) = true;
    gDock->show(editor::dock_host::idOf(game ? editor::dock_host::Kind::Game : editor::dock_host::Kind::Scene));
    ed.requestFrame();
    return true;
  };
  if (hasFlag(argc, argv, "--console-readonly")) ed.mcpReadOnly = true;
  if (hasFlag(argc, argv, "--console-server") || (!rt.cfg.headless && ed.autoStartConsoleServer)) {
    std::string serverErr;
    if (ch.startServer(serverErr)) tool::logInfo("Console server: " + ch.pipeName() + " (session-<pid>.json under LOCALAPPDATA/ToolEngine/console)");
    else tool::logError("Console server failed: " + serverErr);
  }
}

inline void createTextCursorIfNeeded(MainRuntime& rt) {
  auto& p = rt.panels;
  if (!rt.uiReady) return;
  p.spriteTextCursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_TEXT);
  if (!p.spriteTextCursor) {
    static const Uint8 iBeamData[32] = {
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00,
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00
    };
    static const Uint8 iBeamMask[32] = {
      0x3C,0x00, 0x7E,0x00, 0xFF,0x00, 0xFF,0x00, 0x7E,0x00, 0x3C,0x00, 0x18,0x00, 0x18,0x00,
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00
    };
    p.spriteTextCursor = SDL_CreateCursor(iBeamData, iBeamMask, 16, 16, 7, 7);
  }
  if (!p.spriteTextCursor) tool::logWarn(std::string("Could not create text cursor: ") + SDL_GetError());
}

inline void createCoreSpritePanels(MainRuntime& rt) {
  auto& p = rt.panels;
  auto& ed = rt.ed;
  if (!rt.uiReady) return;
  p.status = std::make_unique<editor::statusbar::StatusBarPanel>(rt.uiText, rt.uiRenderer);
  p.statusSpriteOn = p.status != nullptr;
  p.menu = std::make_unique<editor::mainmenu::MainMenuPanel>(rt.uiText, rt.uiRenderer);
  p.menuSpriteOn = p.menu != nullptr;
  p.modal = std::make_unique<editor::modal::ConfirmModal>(rt.uiText, rt.uiRenderer);
  gModal = p.modal.get();
  editor::consoleHostOf(ed).requestConfirm = [&p, &ed](const std::string& title, const std::string& message,
                                                       std::function<void()> onConfirm, std::function<void()> onCancel) {
    if (!gModal || gModal->isOpen()) { if (onCancel) onCancel(); return; }
    p.mcpConfirmActive = true;
    p.mcpConfirmCancel = std::move(onCancel);
    gModal->openConfirm(editor::translateMessage(title), editor::translateMessage(message), T("Allow"), T("Refuse"),
                        [&p, okCb = std::move(onConfirm)]() {
                          p.mcpConfirmActive = false;
                          p.mcpConfirmCancel = {};
                          if (okCb) okCb();
                        }, true);
    ed.requestFrame();
  };
  p.help = std::make_unique<editor::help::HelpPanel>(rt.uiText, rt.uiRenderer);
  p.testMap = std::make_unique<editor::testmap::TestMapPanel>(rt.uiText, rt.uiRenderer);
  p.exportUi = std::make_unique<editor::exportui::Panel>(rt.uiText, rt.uiRenderer);
  p.inputMap = std::make_unique<editor::inputui::Panel>(rt.uiText, rt.uiRenderer);
  p.node = std::make_unique<editor::nodeui::Panel>(rt.uiText, rt.uiRenderer);
  p.mcp = std::make_unique<editor::mcp_panel::McpPanel>(rt.uiText, rt.uiRenderer);
  p.console = std::make_unique<editor::console_panel::ConsolePanel>(rt.uiText, rt.uiRenderer);
  p.hierarchy = std::make_unique<editor::hierarchy_panel::HierarchyPanel>(rt.uiText, rt.uiRenderer);
  if (p.hierarchy) p.hierarchy->setTextScale(ed.hierarchyTextScale);
  p.settings = std::make_unique<editor::settings_panel::SettingsPanel>(rt.uiText, rt.uiRenderer);
  p.inspector = std::make_unique<editor::inspector_panel::InspectorPanel>(rt.uiText, rt.uiRenderer);
  gInspectorPanel = p.inspector.get();
  p.scenes = std::make_unique<editor::scenesui::Panel>(rt.uiText, rt.uiRenderer);
  gScenesPanel = p.scenes.get();
  p.tipLayer = std::make_unique<TooltipLayer>(rt.uiText, rt.uiRenderer);
}

inline void createCodingAndToolPanels(MainRuntime& rt) {
  auto& p = rt.panels;
  auto& ed = rt.ed;
  ed.shaderGraph = editor::ShaderGraphPanel::defaultGraph();
  if (rt.uiReady) {
    p.coding = std::make_unique<editor::coding::Panel>(rt.uiText, rt.uiRenderer);
    p.coding->onShaderSaved = [&ed](const std::filesystem::path& path) {
      if (ed.apiActive != 0 && ed.gpu.requestPbrHotReload()) {
        ed.statusLine = "Compiling shader in background: " + path.filename().string() + "...";
        tool::logInfo(ed.statusLine);
      }
    };
    p.coding->onCppScriptSaved = [&ed](const std::filesystem::path& path, const std::string& src) {
      if (ed.scriptHost.requestBackgroundBuild(src, path.filename().string())) {
        ed.statusLine = "Compiling C++ script DLL in background: " + path.filename().string() + "...";
        tool::logInfo(ed.statusLine);
      }
    };
    if (ed.codeFontSize > 0.f) p.coding->setFontSize(ed.codeFontSize);
    if (ed.listFontSize > 0.f) p.coding->setListFontSize(ed.listFontSize);
    ed.codeFontSize = p.coding->fontSize();
    ed.listFontSize = p.coding->listFontSize();
    ed.onMcpFileChanged = [&p, &ed](const std::filesystem::path& absPath, std::string_view kind) -> std::string {
      if (!p.coding) return "not_open";
      const auto st = p.coding->onExternalFileChanged(absPath, kind);
      ed.requestFrame();
      return std::string(editor::coding::Panel::externalStatusName(st));
    };
    p.script = std::make_unique<editor::script_window::Panel>(rt.uiText, rt.uiRenderer);
    gScriptPanel = p.script.get();
    if (rt.cfg.openScriptAtStart && gScriptPanel) {
      auto& w = ed.scene.world();
      if (!w.has<editor::ScriptComp>(ed.selected)) {
        editor::ScriptComp sc;
        editor::ser::copyStr(sc.path, sizeof sc.path, "Assets/Scripts/Scenes/Main.scene.tool.js");
        w.add<editor::ScriptComp>(ed.selected, sc);
      }
      gScriptPanel->open(ed);
    }
    p.narrative = std::make_unique<editor::NarrativePanel>(rt.uiText, rt.uiRenderer, ed.narrative);
    p.shaderGraph = std::make_unique<editor::ShaderGraphPanel>(rt.uiText, rt.uiRenderer, ed.shaderGraph);
    p.shaderGraph->onSaved = [&ed](const std::string& relPath) {
      const std::filesystem::path path = ed.project.resolve(relPath);
      if (!path.empty()) {
        ed.shaderBakeCache.invalidate(path.string(), [&ed](tool::u64 id) { if (ed.apiActive != 0) ed.gpu.forgetTexture(id); });
      }
      ed.requestViews(); editor::touchAssets();
    };
    p.fluid = std::make_unique<editor::FluidPanel>(rt.uiText, rt.uiRenderer, ed.fluidSim);
    p.sss = std::make_unique<editor::SssCurvePanel>(rt.uiText, rt.uiRenderer, ed.sssCurve);
    p.animGraph = std::make_unique<editor::AnimatorGraphPanel>(rt.uiText, rt.uiRenderer);
    p.editorInfo = std::make_unique<editor::infoui::Panel>(rt.uiText, rt.uiRenderer);
    p.assets = std::make_unique<editor::assetsui::Panel>(rt.uiText, rt.uiRenderer);
    p.sceneView = std::make_unique<editor::scene_view_panel::ScenePanel>(rt.uiText, rt.uiRenderer);
    gScenePanel = p.sceneView.get();
  }
  if (rt.fontReady) {
    p.gameView = std::make_unique<editor::game_view_panel::GamePanel>(rt.uiText, rt.uiRenderer);
    p.meshEditor = std::make_unique<editor::mesh_editor_panel::MeshEditorPanel>(rt.uiText, rt.uiRenderer);
    p.spriteEditor = std::make_unique<editor::sprite_editor_panel::SpriteEditorPanel>(rt.uiText, rt.uiRenderer);
    gGamePanel = p.gameView.get();
    gMeshPanel = p.meshEditor.get();
    gSpritePanel = p.spriteEditor.get();
  }
}

inline void registerDockWindows(MainRuntime& rt) {
  auto& p = rt.panels;
  auto& ed = rt.ed;
  if (!rt.uiReady) return;
  using editor::dock_host::Kind;
  p.dockOwner = std::make_unique<editor::dock_host::Host>(rt.uiText, rt.uiRenderer);
  gDock = p.dockOwner.get();
  addDockWindow(*p.dockOwner, Kind::Hierarchy, [] { return std::string(T("Hierarchy")); }, [&ed]() -> bool& { return ed.showHierarchy; }, [&] { return p.hierarchy.get(); });
  addDockWindow(*p.dockOwner, Kind::Scene, [] { return std::string(T("Scene")); }, [&ed]() -> bool& { return ed.showScene; }, [&] { return p.sceneView.get(); });
  addDockWindow(*p.dockOwner, Kind::Game, [] { return std::string(T("Game")); }, [&ed]() -> bool& { return ed.showGame; }, [&] { return p.gameView.get(); });
  addDockWindow(*p.dockOwner, Kind::MeshEditor, [] { return std::string(T("Mesh Editor")); }, [&ed]() -> bool& { return ed.showEditMesh; }, [&] { return p.meshEditor.get(); });
  addDockWindow(*p.dockOwner, Kind::SpriteEditor, [] { return std::string(T("Sprite Editor")); }, [&ed]() -> bool& { return ed.showSpriteEditor; }, [&] { return p.spriteEditor.get(); });
  addDockWindow(*p.dockOwner, Kind::Scenes, [] { return std::string(T("Scenes")); }, [&ed]() -> bool& { return ed.showScenes; }, [&] { return p.scenes ? &p.scenes->view() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::Assets, [] { return std::string(T("Assets")); }, [&ed]() -> bool& { return ed.showAssets; }, [&] { return p.assets ? &p.assets->view() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::Console, [] { return std::string(T("Console")); }, [&ed]() -> bool& { return ed.showConsole; }, [&] { return p.console.get(); });
  addDockWindow(*p.dockOwner, Kind::Profiler, [] { return std::string(T("Profiler")); }, [&ed]() -> bool& { return ed.showProfiler; }, [&] { return p.prof.get(); });
  addDockWindow(*p.dockOwner, Kind::Inspector, [] { return std::string(T("Inspector")); }, [&ed]() -> bool& { return ed.showInspector; }, [&] { return p.inspector ? &p.inspector->chrome() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::Settings, [] { return std::string(T("Settings")); }, [&ed]() -> bool& { return ed.showSettings; }, [&] { return p.settings ? &p.settings->chrome() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::Coding, [] { return std::string(T("Coding")); }, [&ed]() -> bool& { return ed.showCoding; }, [&] { return p.coding ? &p.coding->chrome() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::Narrative, [] { return std::string(T("Narrative Controller")); }, [&ed]() -> bool& { return ed.showNarrative; }, [&] { return p.narrative ? &p.narrative->chrome() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::ShaderGraph, [] { return std::string(T("Shader Nodes")); }, [&ed]() -> bool& { return ed.showShaderGraph; }, [&] { return p.shaderGraph ? &p.shaderGraph->chrome() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::Fluid, [] { return std::string(T("Fluid Mechanics")); }, [&ed]() -> bool& { return ed.showFluid; }, [&] { return p.fluid ? &p.fluid->chrome() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::SssCurve, [] { return std::string(T("Subsurface Prismatic")); }, [&ed]() -> bool& { return ed.showSssCurve; }, [&] { return p.sss ? &p.sss->chrome() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::AnimGraph, [] { return std::string(T("Animator Graph")); }, [&ed]() -> bool& { return ed.showAnimGraph; }, [&] { return p.animGraph ? &p.animGraph->chrome() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::InputMap, [] { return std::string(T("Input Map")); }, [&ed]() -> bool& { return ed.showInputMap; }, [&] { return p.inputMap ? &p.inputMap->chrome() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::Export, [] { return std::string(T("Export game")); }, [&ed]() -> bool& { return ed.showExport; }, [&] { return p.exportUi ? &p.exportUi->chrome() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::Help, [] { return std::string(T("Help")); }, []() -> bool& { return editor::helpState().open; }, [&] { return p.help ? &p.help->chrome() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::TestMap, [] { return std::string(T("Test map of chunks")); }, []() -> bool& { return editor::testMapState().open; }, [&] { return p.testMap ? &p.testMap->chrome() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::Node, [] { return std::string(T("Node")); }, [&ed]() -> bool& { return ed.showNode; }, [&] { return p.node ? &p.node->chrome() : nullptr; });
  addDockWindow(*p.dockOwner, Kind::McpServer, [] { return std::string(T("MCP Server")); }, [&ed]() -> bool& { return ed.showMcpServer; }, [&] { return p.mcp ? &p.mcp->chrome() : nullptr; });
  p.dockOwner->load(kDockLayoutFile);
}

inline void createEditorMainPanels(int argc, char** argv, MainRuntime& rt) {
  rt.fontReady = (!rt.cfg.headless || !rt.cfg.bo.screenshotPath.empty()) &&
                 rt.uiText.load("assets/fonts/Xmind-Regular.ttf", SDL_GetWindowDisplayScale(rt.window));
  rt.uiRenderer.setTextSet(&rt.uiText);
  rt.uiReady = rt.fontReady && !rt.cfg.playerMode;
  if (rt.uiReady) rt.panels.prof = std::make_unique<editor::profiler_panel::ProfilerPanel>(rt.uiText, rt.uiRenderer);
  bindConsoleHostCallbacks(argc, argv, rt);
  createCoreSpritePanels(rt);
  createTextCursorIfNeeded(rt);
  createCodingAndToolPanels(rt);
  registerDockWindows(rt);
}

inline void routeDockAndPopupAreas(MainRuntime& rt, int screenW, int screenH) {
  namespace pr = editor::panel_router;
  using DK = editor::dock_host::Kind;
  auto& p = rt.panels;
  auto& ed = rt.ed;
  const auto layerOf = [](DK k) { return gDock && gDock->floating(editor::dock_host::idOf(k)) ? ToolEngine::SpriteUi::UILayer::Floating : ToolEngine::SpriteUi::UILayer::Docked; };
  const auto zOf = [](DK k) { return gDock ? gDock->zRank(editor::dock_host::idOf(k)) : 0.f; };
  const auto addDock = [&](pr::Area a, DK k, ToolEngine::SpriteUi::UIHandle h) { gPanelRouter.add(h, a, layerOf(k), zOf(k)); };
  const auto dockFrame = [](DK k) -> pr::Area {
    const auto f = gDock ? gDock->frameOf(editor::dock_host::idOf(k)) : std::nullopt;
    return f ? pr::Area{f->position.x, f->position.y, f->size.x, f->size.y} : pr::Area{};
  };
  if (p.hierarchy && dockShown(DK::Hierarchy, ed.showHierarchy)) {
    const auto hr = p.hierarchy->frameRect();
    addDock({hr.position.x, hr.position.y, hr.size.x, hr.size.y}, DK::Hierarchy, pr::kHierarchyHandle);
    if (p.hierarchy->hasOpenMenu()) {
      const auto pb = p.hierarchy->popupBox();
      gPanelRouter.addPopup(pr::kHierarchyHandle, {0.f, 0.f, static_cast<float>(screenW), static_cast<float>(screenH)}, {pb.x, pb.y, pb.w, pb.h});
    }
  }
  if (p.settings && ed.showSettings && gSettingsFrame) addDock({gSettingsRect.x, gSettingsRect.y, gSettingsRect.w, gSettingsRect.h}, DK::Settings, pr::kSettingsHandle);
  if (p.assets && ed.showAssets) { const auto ar = p.assets->rect(); addDock({ar.position.x, ar.position.y, ar.size.x, ar.size.y}, DK::Assets, pr::kAssetsHandle); }
  if (p.scenes && ed.showScenes) { const auto sr = p.scenes->rect(); addDock({sr.position.x, sr.position.y, sr.size.x, sr.size.y}, DK::Scenes, pr::kScenesHandle); }
  if (p.coding && ed.showCoding && gCodingBody.h > 0.f) addDock({gCodingBody.x, gCodingBody.y, gCodingBody.w, gCodingBody.h}, DK::Coding, pr::kCodingHandle);
  auto routeChrome = [&](auto* panel, bool open, DK k, ToolEngine::SpriteUi::UIHandle h) {
    if (panel && open && panel->chrome().visible() && !panel->chrome().minimized()) {
      const auto r = panel->chrome().frameRect();
      addDock({r.position.x, r.position.y, r.size.x, r.size.y}, k, h);
    }
  };
  routeChrome(p.narrative.get(), ed.showNarrative, DK::Narrative, pr::kNarrativeHandle);
  routeChrome(p.shaderGraph.get(), ed.showShaderGraph, DK::ShaderGraph, pr::kShaderGraphHandle);
  routeChrome(p.fluid.get(), ed.showFluid, DK::Fluid, pr::kFluidHandle);
  routeChrome(p.sss.get(), ed.showSssCurve, DK::SssCurve, pr::kSssCurveHandle);
  routeChrome(p.animGraph.get(), ed.showAnimGraph, DK::AnimGraph, pr::kAnimGraphHandle);
  if (p.meshEditor && dockShown(DK::MeshEditor, ed.showEditMesh)) addDock(dockFrame(DK::MeshEditor), DK::MeshEditor, editor::dock_host::idOf(DK::MeshEditor));
  if (p.spriteEditor && dockShown(DK::SpriteEditor, ed.showSpriteEditor)) addDock(dockFrame(DK::SpriteEditor), DK::SpriteEditor, editor::dock_host::idOf(DK::SpriteEditor));
  if (p.inspector) addDock(dockFrame(DK::Inspector), DK::Inspector, pr::kInspectorHandle);
  if (p.console) addDock(dockFrame(DK::Console), DK::Console, editor::dock_host::idOf(DK::Console));
  if (p.prof) addDock(dockFrame(DK::Profiler), DK::Profiler, editor::dock_host::idOf(DK::Profiler));
  const pr::Area screen{0.f, 0.f, static_cast<float>(screenW), static_cast<float>(screenH)};
  if (p.inspector && p.inspector->popupOpen()) { const auto pb = p.inspector->popupBox(); gPanelRouter.addPopup(pr::kInspectorHandle, screen, {pb.x, pb.y, pb.w, pb.h}); }
  if (p.settings && p.settings->overlayOpen()) { const auto pb = p.settings->popupBox(); gPanelRouter.addPopup(pr::kSettingsHandle, screen, {pb.x, pb.y, pb.w, pb.h}); }
  if (p.assets && p.assets->popupOpen()) { const auto pb = p.assets->popupBox(); gPanelRouter.addPopup(pr::kAssetsHandle, screen, {pb.position.x, pb.position.y, pb.size.x, pb.size.y}); }
  if (gModal && gModal->isOpen()) gPanelRouter.addModal(pr::kModalHandle, screen);
  routeChrome(p.inputMap.get(), ed.showInputMap, DK::InputMap, editor::dock_host::idOf(DK::InputMap));
  routeChrome(p.exportUi.get(), ed.showExport, DK::Export, editor::dock_host::idOf(DK::Export));
  routeChrome(p.testMap.get(), editor::testMapState().open, DK::TestMap, editor::dock_host::idOf(DK::TestMap));
  routeChrome(p.node.get(), ed.showNode, DK::Node, editor::dock_host::idOf(DK::Node));
  routeChrome(p.mcp.get(), ed.showMcpServer, DK::McpServer, editor::dock_host::idOf(DK::McpServer));
  routeChrome(p.help.get(), editor::helpState().open, DK::Help, editor::dock_host::idOf(DK::Help));
}

inline void routePanelAreasBeginFrame(MainRuntime& rt) {
  editor::ZoneTimer routeZone(rt.ed.prof, editor::Zone::Ui);
  namespace pr = editor::panel_router;
  auto& p = rt.panels;
  auto& ed = rt.ed;
  gPanelRouter.beginFrame();
  if (p.tipLayer) {
    float tmx = 0.f, tmy = 0.f;
    const bool down = (SDL_GetMouseState(&tmx, &tmy) & SDL_BUTTON_LMASK) != 0;
    static Uint64 lastTipNs = SDL_GetTicksNS();
    const Uint64 nowNs = SDL_GetTicksNS();
    const float tdt = std::min(0.25f, static_cast<float>(nowNs - lastTipNs) * 1e-9f);
    lastTipNs = nowNs;
    p.tipLayer->tip.beginFrame(tmx, tmy, tdt);
    if (down || (p.menu && p.menu->popupOpen())) p.tipLayer->tip.suppress();
    if (editor::tooltip::overflow().hovering(tmx, tmy) && p.tipLayer->tip.stillSeconds() < editor::tooltip::kDelay) ed.requestFrame();
  }
  int screenW = 0, screenH = 0;
  SDL_GetWindowSize(rt.window, &screenW, &screenH);
  if (p.menu) {
    gPanelRouter.add(pr::kMenuBarHandle, {0.f, 0.f, static_cast<float>(screenW), editor::ui_style::barHeight()}, ToolEngine::SpriteUi::UILayer::Docked);
    if (p.menu->popupOpen()) {
      gPanelRouter.add(pr::kMenuBarHandle, {0.f, 0.f, static_cast<float>(screenW), static_cast<float>(screenH)}, ToolEngine::SpriteUi::UILayer::Popup);
      const editor::sui::Box pb = p.menu->popupBox();
      gPanelRouter.add(pr::kMenuBarHandle, {pb.x, pb.y, pb.w, pb.h}, ToolEngine::SpriteUi::UILayer::Popup);
    }
  }
  routeDockAndPopupAreas(rt, screenW, screenH);
}

}   // namespace editor::main_rt
