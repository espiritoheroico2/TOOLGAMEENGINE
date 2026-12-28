#pragma once
// Estado compartilhado do laco principal do editor (extraido de main.cpp).

namespace editor::main_rt {

struct LogPending {
  std::mutex mu;
  std::vector<std::pair<tool::LogLevel, std::string>> v;
};

struct PollSig {
  std::uint64_t console = 0, assetsRev = 0;
  unsigned loads = 0;
  std::size_t entities = 0;
  int errors = 0, warnings = 0;
  bool imports = false;
  std::string status;
  bool operator==(const PollSig&) const = default;
};

struct MainCliConfig {
  editor::bench_cli::Options bo{};
  bool startPlaying = false, selfTest = false, playerMode = false;
  bool headless = false, noWindow = false, openScriptAtStart = false;
  bool showInputMapAtStart = false, showExportAtStart = false;
  std::string consoleScript, projectArg, startLang, startTheme, startScene, selectName, narrativeFile;
  int startTab = -1, startApi = -1;
  long long fxBench = 0;
  std::unique_ptr<editor::input_script::Player> scriptPlayer;
};

struct MainBenchState {
  bool active = false;
  int renderFrame = 0;
  long long scaleRef = 0, instancesMade = 0;
  float camK = 0.3f;
  std::vector<double> ms;
  double minMs = 1e30, cpuWorkSum = 0.0, cpuWorkMax = 0.0;
  uint64_t upload0 = 0;
  std::array<double, static_cast<size_t>(editor::Zone::Count)> zoneMs{};
  std::map<std::string, std::pair<double, int>> gpuZones;
  int spawnFrames = 0, warmupLeft = 0;
  Uint64 spawnStartNs = 0, spawnEndNs = 0;
  Newtoon::PhysicsWorld::Stats physStart{}, physEnd{};
  bool physHaveStart = false;
  BenchPhysSum phys{};
  std::FILE* csv = nullptr;
  bool armed = false;
  std::uint64_t imgHashGame = 1469598103934665603ull;
  std::uint64_t imgHashScene = 1469598103934665603ull;
};

struct MainPanelSet {
  std::unique_ptr<editor::profiler_panel::ProfilerPanel> prof;
  std::unique_ptr<editor::statusbar::StatusBarPanel> status;
  std::unique_ptr<editor::mainmenu::MainMenuPanel> menu;
  std::unique_ptr<editor::modal::ConfirmModal> modal;
  std::unique_ptr<editor::help::HelpPanel> help;
  std::unique_ptr<editor::testmap::TestMapPanel> testMap;
  std::unique_ptr<editor::exportui::Panel> exportUi;
  std::unique_ptr<editor::inputui::Panel> inputMap;
  std::unique_ptr<editor::nodeui::Panel> node;
  std::unique_ptr<editor::mcp_panel::McpPanel> mcp;
  std::unique_ptr<editor::console_panel::ConsolePanel> console;
  std::unique_ptr<editor::hierarchy_panel::HierarchyPanel> hierarchy;
  std::unique_ptr<editor::settings_panel::SettingsPanel> settings;
  std::unique_ptr<editor::inspector_panel::InspectorPanel> inspector;
  std::unique_ptr<editor::coding::Panel> coding;
  std::unique_ptr<editor::script_window::Panel> script;
  std::unique_ptr<editor::scenesui::Panel> scenes;
  std::unique_ptr<TooltipLayer> tipLayer;
  std::unique_ptr<editor::NarrativePanel> narrative;
  std::unique_ptr<editor::ShaderGraphPanel> shaderGraph;
  std::unique_ptr<editor::FluidPanel> fluid;
  std::unique_ptr<editor::SssCurvePanel> sss;
  std::unique_ptr<editor::AnimatorGraphPanel> animGraph;
  std::unique_ptr<editor::infoui::Panel> editorInfo;
  std::unique_ptr<editor::assetsui::Panel> assets;
  std::unique_ptr<editor::scene_view_panel::ScenePanel> sceneView;
  std::unique_ptr<editor::game_view_panel::GamePanel> gameView;
  std::unique_ptr<editor::mesh_editor_panel::MeshEditorPanel> meshEditor;
  std::unique_ptr<editor::sprite_editor_panel::SpriteEditorPanel> spriteEditor;
  std::unique_ptr<editor::dock_host::Host> dockOwner;   // destruido antes dos paineis

  bool statusSpriteOn = false, menuSpriteOn = false;
  bool testMapGenerate = false, exportRequested = false;
  bool mcpConfirmActive = false, editorInfoWasOpen = false, cursorWarningLogged = false;
  std::function<void()> mcpConfirmCancel;
  SDL_Cursor* spriteTextCursor = nullptr;
  tool::Entity sssLocalTarget{};
};

struct MainRuntime {
  MainCliConfig cfg;
  SDL_Window* window = nullptr;
  SDL_Renderer* mainSdl = nullptr;
  SDL_Renderer* renderer = nullptr;
  SDL_Surface* dummySurface = nullptr;
  SDL_Renderer* dummyRenderer = nullptr;
  bool uiGpuWanted = false;
  editor::os_perf::Applied osPerf{};
  editor::os_perf::DynamicTimer1ms fpsTimer1ms;

  // Ordem de declaracao preserva a ordem de destruicao (dock/paineis -> ed -> presentWindow -> uiGpu/uiRenderer).
  editor::sui::TextAtlasSet uiText;
  editor::sui::SpriteUiSdlRenderer uiRenderer;
  std::unique_ptr<editor::sui::UiGpuBackend> uiGpu;
  editor::PresentWindow presentWindow;
  Editor ed;
  bool fontReady = false, uiReady = false;
  MainPanelSet panels;
  MainBenchState bench;
  editor::SpriteUiDiagnostics spriteUiDiagnostics;

  editor::frame_pacing::Pacer pacer{2, 100.0};
  editor::frame_pacing::FrameClock frameClock;
  editor::frame_pacing::Limiter fpsLimiter;
  double lastDrawSec = 0.0, trailingAt = -1.0, settingsSaveAt = 0.0;
  PollSig lastPollSig{};
  bool gamepadStarted = false, quit = false;
  editor::SplashState splash;
  editor::splash_ui::Overlay splashOverlay;
  editor::QuitState quitState{};
  int frame = 0;
  Uint64 t0 = 0;
  std::shared_ptr<LogPending> logPend;
};

inline bool gameOnly(const MainRuntime& rt) {
  return rt.cfg.playerMode || editor::gameFullscreen().on();
}

inline void drainMainLog(MainRuntime& rt) {
  if (!rt.logPend) return;
  std::vector<std::pair<tool::LogLevel, std::string>> take;
  {
    std::lock_guard lk(rt.logPend->mu);
    take.swap(rt.logPend->v);
  }
  for (auto& t : take) {
    rt.ed.console.emplace_back(t.first, std::move(t.second));
    if (rt.ed.console.size() > editor::console_model::kMaxEntries) rt.ed.console.pop_front();
    ++rt.ed.consoleSerial;
  }
}

}   // namespace editor::main_rt
