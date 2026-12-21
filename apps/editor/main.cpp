// UI-CONTRATO: a interface do editor e toda SpriteUI. Regras e mapa em ui_contract.hpp.
// Janelas: Hierarchy, Inspector, Scene, Game, Assets, Scenes, Console, Profiler, Narrative Controller, Settings,
// Coding, Input Map, Export game e Help. Quem faz o quadro: o laco SDL deste arquivo (eventos, dock_host, paineis).
// O estado esta em editor_state.hpp; Assets/Scenes em assets_panel.hpp; componentes em components.hpp.
// Uso: tool_editor [--frames N] [--api vulkan|opengl|d3d12|d3d11] [--bench-frames N] [--bench-warmup N] [--bench-dt S] [--no-occlusion] [--lang pt-BR] [--tab N] [--play] [--screenshot-tab ...]
//   (N > 0 roda sem interacao e sai; usado nos testes automaticos)
#include "dev_flags.hpp"
#include "bench_report.hpp"
#include "assets_panel.hpp"
#include "project_watch.hpp"
#include "drag_ref.hpp"
#include <cctype>
#include "editor_state.hpp"
#include "export_panel.hpp"
#include "mcp_bridge.hpp"
#include "mcp_panel.hpp"
#include "frame_pacing.hpp"
#include "input_map_panel.hpp"
#include "node_panel.hpp"
#include "frame_input.hpp"
#include "extra_ui.hpp"
#include "fx.hpp"
#include "fx_particles.hpp"   // particulas v2 (biblioteca tool::particles)
#include "i18n.hpp"
#include "profiler_model.hpp"
#include "project_start.hpp"
#include "selftest.hpp"
#include "viewport_tools.hpp"
#include "script_window.hpp"
editor::script_window::Panel* gScriptPanel = nullptr;   // janela de script (SpriteUI); dono: main
#include "mainmenu_model.hpp"
#include "mainmenu_panel.hpp"
#include "spriteui_diagnostics.hpp"
#include "start_screen_spriteui.hpp"
#include "profiler_panel.hpp"
#include "statusbar_panel.hpp"
#include "help_panel.hpp"
#include "test_map_panel.hpp"
#include "console_model.hpp"
#include "console_panel.hpp"
#include "bench_cli.hpp"
#include "confirm_modal.hpp"
editor::modal::ConfirmModal* gModal = nullptr;   // popup modal reutilizavel (confirmar exclusao, nova cena, fechar engine)
#include "hierarchy_panel.hpp"
#include "canvas_elems_model.hpp"
#include "inspector_panel.hpp"
#include "coding_panel.hpp"
#include "scenes_panel.hpp"
#include "scenes_ops.hpp"
#include "narrative_panel.hpp"
#include "shader_graph_panel.hpp"
#include "fluid_panel.hpp"
#include "sss_curve_panel.hpp"
#include "editor_info_panel.hpp"
#include "assets_sprite_panel.hpp"
#include "material_preview.hpp"
#include "settings_changes.hpp"
#include "settings_panel.hpp"
#include "sui_palette.hpp"
#include "load_spinner.hpp"
#include "ui_anim_color.hpp"   // transicoes de hover/selecao/aba e troca de tema suave (OKLab)
#include "panel_router.hpp"
#include "os_perf.hpp"
#include "press_owner.hpp"
#include "scene_view_panel.hpp"
#include "ui_gpu_backend.hpp"   // UI desenhada pelo Diligent (opt-in: TOOL_UI_GPU=1 / --ui-gpu)
#include "view_painter.hpp"
#include "canvas_division.hpp"
#include "canvas_regions.hpp"
#include "game_view_panel.hpp"
#include "animator_graph_panel.hpp"
#include "mesh_editor_panel.hpp"
#include "mesh_edit.hpp"
#include "mesh_visibility.hpp"
#include "sprite_editor_panel.hpp"
#include "dock_host.hpp"
#include "input_script.hpp"
#include "view_overlays.hpp"
#include "settings_model.hpp"
#include "ui_style.hpp"
#include "pointer_guard.hpp"
#include "config_preset.hpp"     // presets de configuracao (Settings, topo) e config por cena
#include "tooltip.hpp"           // balao de ajuda (Settings e Scenes)
#include "usability_hints.hpp"   // ConfirmArm: confirmacao em dois cliques do Delete
#include <mutex>

// Estado do botao esquerdo visto pelo editor (pointer_guard.hpp): detecta soltura perdida.
static editor::pointer_guard::State gPointerGuard;


#include <SDL3/SDL.h>

#include <algorithm>
#include <functional>
#include <unordered_map>
#include <chrono>
#include <cmath>
#include <memory>
#include <exception>
#include <new>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "editor_persistence.hpp"
#include "editor_workspace_panels.hpp"
#include "editor_menu_controller.hpp"
editor::dock_host::Host* gDock = nullptr;   // dono: main (unique_ptr); docking das janelas SpriteUI
#include "editor_view_panels.hpp"
#include "editor_settings_controller.hpp"

namespace {
// Renderer SDL da interface (SpriteUI). E independente da API da Cena e do Jogo (Diligent).
// No Windows, Direct3D vem antes de OpenGL para evitar que o contexto OpenGL oculto da cena
// substitua o contexto usado pelo SDL_Renderer da interface. Vulkan fica de fora porque a cena ja o usa.
// avoidGl: modo UI no Diligent. A janela principal vai receber a swapchain do Diligent (e, no OpenGL, o contexto dele): o SDL nao
// pode te-la preparado para OpenGL (o formato de pixel so se define uma vez por janela), entao os drivers GL ficam de fora.
SDL_Renderer* createEditorRenderer(SDL_Window* window, bool forceSoftware, bool avoidGl = false) {
  if (!window) return nullptr;
  // TOOL_UI_DRIVER tem prioridade ate sobre o modo headless (--frames usa software): serve para capturar a interface com o
  // driver real do SDL e compara-la com a UI desenhada pelo Diligent.
  if (forceSoftware && editor::devFlags().uiDriver.empty()) return SDL_CreateRenderer(window, "software");
#if defined(_WIN32)
  static constexpr const char* kPreferred[] = {"direct3d11", "direct3d12", "opengl", "opengles2"};
#else
  static constexpr const char* kPreferred[] = {"opengl", "metal", "opengles2", "direct3d11", "direct3d12"};
#endif
  auto accept = [&](const char* driver) -> SDL_Renderer* {
    if (avoidGl && std::strncmp(driver, "opengl", 6) == 0) return nullptr;   // opengl e opengles2
    SDL_Renderer* renderer = SDL_CreateRenderer(window, driver);
    if (renderer) tool::logInfo(std::string("Interface SpriteUI: driver de render ") + SDL_GetRendererName(renderer));
    return renderer;
  };
  // TOOL_UI_DRIVER=<driver do SDL> (direct3d11, direct3d12, vulkan, opengl...): testa a interface em outro driver
  // (medicao da disputa entre a API da interface e a da cena, docs/planos/38). Se falhar, segue a lista normal.
  if (!editor::devFlags().uiDriver.empty()) {
    if (SDL_Renderer* renderer = accept(editor::devFlags().uiDriver.c_str())) return renderer;
  }
  for (const char* driver : kPreferred) {
    if (SDL_Renderer* renderer = accept(driver)) return renderer;
  }
  for (int i = 0; i < SDL_GetNumRenderDrivers(); ++i) {
    const char* driver = SDL_GetRenderDriver(i);
    if (!driver || std::strcmp(driver, "vulkan") == 0 || std::strcmp(driver, "software") == 0) continue;
    if (avoidGl && std::strncmp(driver, "opengl", 6) == 0) continue;
    if (SDL_Renderer* renderer = accept(driver)) return renderer;
  }
  tool::logWarn("Interface SpriteUI: nenhum driver de GPU abriu; usando software (CPU)");
  return SDL_CreateRenderer(window, "software");
}

} // namespace

// Sem isto, qualquer excecao nao tratada (ex.: falta de memoria com muitas esferas) fecha o editor sem aviso.
// O relatorio vai para stderr e para crash_report.txt, na pasta de trabalho.
static int runEditorMain(int argc, char** argv);

static const auto gProcT0 = std::chrono::steady_clock::now();   // Q-197: relogio da abertura (ms desde o inicio do processo)
static long long procMs() { return static_cast<long long>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - gProcT0).count()); }

int main(int argc, char** argv) {
#if defined(_WIN32)
  // --mcp: ponte MCP por stdio para um editor ja aberto (--console-server). Sai antes de SDL/janela/GPU.
  if (hasFlag(argc, argv, "--mcp")) {
    const char* proj = argValue(argc, argv, "--project");
    return editor::mcp_bridge::run(proj ? proj : "");
  }
#endif
  try {
    return runEditorMain(argc, argv);
  } catch (const std::bad_alloc&) {
    std::fprintf(stderr, "ToolEditor: memoria insuficiente (bad_alloc). Veja crash_report.txt.\n");
    if (FILE* f = std::fopen("crash_report.txt", "w")) { std::fprintf(f, "Memoria insuficiente (std::bad_alloc). Reduza o teste ECS ou feche outros programas.\n"); std::fclose(f); }
  } catch (const std::exception& e) {
    std::fprintf(stderr, "ToolEditor: erro nao tratado: %s. Veja crash_report.txt.\n", e.what());
    if (FILE* f = std::fopen("crash_report.txt", "w")) { std::fprintf(f, "Erro nao tratado: %s\n", e.what()); std::fclose(f); }
  } catch (...) {
    std::fprintf(stderr, "ToolEditor: erro nao tratado desconhecido. Veja crash_report.txt.\n");
  }
  tool::Logger::get().dropSink();   // o sink aponta para o Editor ja destruido
  tool::Logger::get().stopAsync();  // nenhuma linha de log se perde no erro fatal
  return 1;
}

static int runEditorMain(int argc, char** argv) {
  bool startPlaying = false, selfTest = false, playerMode = false;
  // Opcoes de linha de comando (bench_cli.hpp): leitura pura, sem efeitos colaterais.
  const editor::bench_cli::Options bo = editor::bench_cli::parse(argc, argv);
  int maxFrames = bo.maxFrames;
  long long ecsCount = bo.ecsCount, voxelCount = bo.voxelCount, terrainPlanes = bo.terrainPlanes, terrainTris = bo.terrainTris;
  long long cloudsCount = bo.cloudsCount, crowdCount = bo.crowdCount, instanceCount = bo.instanceCount;
  bool ecsMover = bo.ecsMover, benchNoOcclusion = bo.benchNoOcclusion, benchOrbit = bo.benchOrbit, benchScene = bo.benchScene;
  int forceAa = bo.forceAa, benchFrames = bo.benchFrames, benchWarmup = bo.benchWarmup, instanceShape = bo.instanceShape;
  double benchDt = bo.benchDt;
  int benchRenderW = bo.benchRenderW, benchRenderH = bo.benchRenderH, benchResizeN = bo.benchResizeN;
  int mapSide = bo.mapSide;
  std::string screenshotPath = bo.screenshotPath, projectArg = bo.projectArg;
  int startApi = bo.startApi;   // --api: o editor pode trocar depois (ver applyStartApi)
  // --console-script <arquivo>: roda os comandos do Console (um por linha, "wait N" segura a fila) sem janela de projeto, imprime no
  // stdout e sai. Mede como o --bench-scene (headless, Game renderizada a cada quadro, nada gravado).
  std::string consoleScript;
  if (const char* v_ = argValue(argc, argv, "--console-script")) consoleScript = v_;
  if (!consoleScript.empty()) { benchScene = true; if (benchRenderW <= 0) { benchRenderW = 1280; benchRenderH = 720; } }

  // --script <roteiro>: eventos de mouse por quadro (input_script.hpp). O tempo de cada quadro vai para o stderr.
  std::unique_ptr<editor::input_script::Player> scriptPlayer;
  if (const char* v_ = argValue(argc, argv, "--script")) {
    scriptPlayer = std::make_unique<editor::input_script::Player>();
    if (!scriptPlayer->load(v_)) { std::fprintf(stderr, "script: nao abriu %s\n", v_); return 2; }
  }
  const bool headless = maxFrames > 0 || ecsCount > 0 || voxelCount > 0 || instanceCount > 0 || terrainPlanes > 0 || cloudsCount > 0 || crowdCount > 0 || benchScene;   // sem dialogo de projeto, sem gravar cena/configuracoes
  if ((ecsCount > 0 || voxelCount > 0 || mapSide > 0 || instanceCount > 0 || terrainPlanes > 0 || cloudsCount > 0 || crowdCount > 0) && projectArg.empty()) { std::fprintf(stderr, "--ecs/--voxel/--instances/--terrain/--clouds/--crowd precisam de --project <pasta de teste> (nao grava o projeto)\n"); return 1; }
  if (hasFlag(argc, argv, "--test-map")) ed_::openTestMap();   // --test-map: captura de tela
  if (hasFlag(argc, argv, "--play")) startPlaying = true; if (hasFlag(argc, argv, "--selftest")) selfTest = true; if (hasFlag(argc, argv, "--player")) playerMode = true;   // hasFlag (cli_args.hpp) faz o mesmo laco por argv
  bool openScriptAtStart = false;   // --edit-script: abre a janela de script do objeto selecionado (capturas)
  if (hasFlag(argc, argv, "--edit-script")) openScriptAtStart = true;
  std::string startLang, startTheme, startScene, focusWin, selectName; int startTab = -1; bool showInputMapAtStart = false; bool showExportAtStart = false; std::string narrativeFile;
  if (const char* v_ = argValue(argc, argv, "--lang")) startLang = v_;
  if (const char* v_ = argValue(argc, argv, "--theme")) startTheme = v_;
  editor::uianim::installPaletteMix();   // troca de tema em OKLab
  if (const char* v_ = argValue(argc, argv, "--palette")) editor::palette::activeIndex() = static_cast<std::size_t>(std::atoi(v_));   // captura: paleta de Appearance pelo indice
  if (const char* v_ = argValue(argc, argv, "--tab")) startTab = std::atoi(v_);
  if (const char* v_ = argValue(argc, argv, "--scene")) startScene = v_;
  if (const char* v_ = argValue(argc, argv, "--focus")) focusWin = v_;   // para capturas de tela: traz uma janela (hier, game, assets...) para frente
  if (const char* v_ = argValue(argc, argv, "--select")) selectName = v_; // seleciona um objeto pelo nome
  if (const char* v_ = argValue(argc, argv, "--help-topic")) editor::openHelp(v_); // capturas de tela: abre a janela Help neste topico
  if (const char* v_ = argValue(argc, argv, "--show-inputmap")) showInputMapAtStart = true;
  if (const char* v_ = argValue(argc, argv, "--show-export")) showExportAtStart = true;   // captura: abre Export game
  if (const char* v_ = argValue(argc, argv, "--narrative")) narrativeFile = v_;   // abre um grafo no Narrative Controller (capturas de tela)
  // Sem janela (autoteste ou medicao com quadros fixos): driver de video "dummy", se o usuario nao escolheu outro.
  const bool noWindow = selfTest || (maxFrames > 0 && startApi != 2);
  if (noWindow && !std::getenv("SDL_VIDEODRIVER")) SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);

  // Gamepad (SDL_INIT_GAMEPAD) custa ~300 ms de enumeracao de dispositivos: entra so depois do primeiro quadro (ver o laco).
  // O autoteste nao desenha quadros, entao ele inicia tudo aqui.
  if (!SDL_Init(selfTest ? (SDL_INIT_VIDEO | SDL_INIT_GAMEPAD) : SDL_INIT_VIDEO)) { std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
  editor::enterProjectRoot();
  // Prioridade acima do normal e sem EcoQoS: menos preempcao no meio do quadro. TOOL_OS_PERF=off desliga (ver os_perf.hpp).
  const editor::os_perf::Applied osPerf = selfTest ? editor::os_perf::Applied{} : editor::os_perf::apply(editor::os_perf::optionsFromEnv(std::getenv("TOOL_OS_PERF")));
  editor::os_perf::DynamicTimer1ms fpsTimer1ms;
  if (selfTest) {
    editor::selfTestExtra() = selfTestSettingsLayout;
    const char* filter = argValue(argc, argv, "--selftest-filter");
    const int rc = editor::runSelfTest("assets/samples", filter ? filter : "");
    SDL_Quit(); return rc;
  } // sem janela
  SDL_Window* window = SDL_CreateWindow("ToolEngine Editor", 1600, 900, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
  // UI no Diligent: ativa automaticamente no Windows quando ha GPU ativa (evita custo de software SDL).
  // Use --ui-sdl ou modo CPU para voltar ao renderizador SDL.
#if defined(_WIN32)
  bool uiGpuWanted = !headless && !hasFlag(argc, argv, "--ui-sdl");
#else
  bool uiGpuWanted = false;   // por enquanto so Windows (swapchain pelo HWND)
#endif
  if (editor::devFlags().uiGpu) uiGpuWanted = true;
  if (hasFlag(argc, argv, "--ui-gpu")) uiGpuWanted = true;
  if (uiGpuWanted) {
    const char* vd = SDL_GetCurrentVideoDriver();
    if (!vd || std::strcmp(vd, "dummy") == 0) { std::fprintf(stderr, "--ui-gpu: o driver de video 'dummy' nao tem janela nativa; usando a UI no SDL\n"); uiGpuWanted = false; }
  }
  // mainSdl = SDL_Renderer real da janela principal (nulo enquanto a janela pertence ao Diligent). `renderer` e o ponteiro que os
  // paineis recebem todo quadro: o real, ou um renderizador-fantasma (software, superficie 1x1) no modo UI GPU, para chamadas
  // SDL soltas (ex.: spriteui_diagnostics, que nao desenha no modo GPU) serem inofensivas.
  SDL_Renderer* mainSdl = window ? createEditorRenderer(window, headless && !uiGpuWanted, uiGpuWanted) : nullptr;
  SDL_Renderer* renderer = mainSdl;
  if (!window || !renderer) { std::fprintf(stderr, "window/renderer: %s\n", SDL_GetError()); return 1; }
  SDL_SetRenderVSync(renderer, 0); // o limite so e ativado se o usuario selecionar VSync ou um FPS fixo
  SDL_Surface* dummySurface = uiGpuWanted ? SDL_CreateSurface(1, 1, SDL_PIXELFORMAT_RGBA32) : nullptr;
  SDL_Renderer* dummyRenderer = dummySurface ? SDL_CreateSoftwareRenderer(dummySurface) : nullptr;
  editor::sui::UiMainWindow() = window;
  // Renderizador de UI unico das janelas SpriteUI (a tela de inicio tem o dela). Declarado aqui, antes do dispositivo de GPU,
  // porque o hook de troca de API (abaixo) o liga e desliga do backend.
  editor::sui::SpriteUiSdlRenderer uiRenderer;
  std::unique_ptr<editor::sui::UiGpuBackend> uiGpu;   // backend de UI no Diligent (nulo = UI no SDL)

  Editor ed;
  ed.mainWindow = window;
  ed.uiGpuWanted = uiGpuWanted;
  // Hook do Editor::applyApi para a UI no Diligent: acompanha o ciclo de vida do dispositivo (ver Editor::UiPhase).
  ed.uiHook = [&](Editor::UiPhase phase) -> bool {
    using P = Editor::UiPhase;
    switch (phase) {
      case P::DetachGpu:   // dispositivo vai morrer: libera tudo que o backend criou nele
        ed.sceneTex.destroy(); ed.gameTex[0].destroy(); ed.gameTex[1].destroy(); ed.meshTex.destroy();   // ids dinamicos (o backend ainda existe)
        uiRenderer.detachGpu();
        editor::sui::ActiveUiGpu() = nullptr;
        uiGpu.reset();
        return true;
      case P::ReleaseWindow:   // a janela vai para o Diligent: o SDL_Renderer sai (com as texturas dele)
        ed.sceneTex.destroy(); ed.gameTex[0].destroy(); ed.gameTex[1].destroy(); ed.meshTex.destroy();
        editor::view::ImageCache::get().clear();
        uiRenderer.destroy();
        if (mainSdl) { SDL_DestroyRenderer(mainSdl); mainSdl = nullptr; }
        renderer = dummyRenderer;
        return true;
      case P::GpuReady: {   // dispositivo pronto na janela principal: cria o backend e o liga a ponte da SpriteUI
        auto backend = std::make_unique<editor::sui::UiGpuBackend>(*ed.gpuDev);
        if (!backend->init()) return false;
        { int pw = 0, ph = 0; SDL_GetWindowSizeInPixels(window, &pw, &ph); backend->setInitialSwapchainSize(pw, ph); }   // tamanho da criacao da swapchain
        uiGpu = std::move(backend);
        editor::sui::ActiveUiGpu() = uiGpu.get();
        uiRenderer.attachGpu(uiGpu.get());
        renderer = dummyRenderer;
        return true;
      }
      case P::UseSdl:   // modo CPU ou falha: a janela volta a ter um SDL_Renderer
        if (!mainSdl) {
          mainSdl = createEditorRenderer(window, maxFrames > 0, uiGpuWanted);
          if (mainSdl) SDL_SetRenderVSync(mainSdl, 0);
          ed.fpsDirty = true;   // reaplica o vsync escolhido
        }
        renderer = mainSdl ? mainSdl : dummyRenderer;
        return mainSdl != nullptr;
    }
    return false;
  };
  // --no-gpu-cull: desliga o culling de frustum por compute (so para comparar A/B no bench; o caminho CPU volta a valer).
  if (hasFlag(argc, argv, "--no-gpu-cull")) ed.gpuCullEnabled = false;
  if (hasFlag(argc, argv, "--gpu-cull-drop-cpu-frustum")) ed.gpuCullKeepCpuFrustum = false;
  // --gpu-motion (experimento, docs/planos/31): cena opaca persistente na GPU; movimento dos MoverComp calculado no compute; draw indireto.
  // Exige Vulkan/D3D12. Sem a flag o caminho de sempre. Para comparar imagem/tempo use TOOL_MOVER_NOSHADOW=1 nos dois lados.
  if (hasFlag(argc, argv, "--gpu-motion")) ed.gpuMotion = true;
  editor::I18n::get().scan("assets/lang");
  editor::I18n::get().select(editor::kDefaultLanguage);   // ingles sem configuracao salva
  ed.theme.scan("assets/themes");
  
  std::string lastScene, lastProject; int savedApi = 0;
  if (!headless) savedApi = editor::loadSettings(ed, lastScene, lastProject);
  if (!startLang.empty()) editor::I18n::get().select(startLang);
  if (startTab >= 0) editor::openSettings(ed, startTab);
  if (!startTheme.empty()) {
    const auto& pr = editor::builtinThemes();
    for (size_t i = 0; i < pr.size(); ++i) if (startTheme == pr[i].key) ed.theme.setPreset(i);
    for (auto& f : ed.theme.files) if (startTheme == f.name) ed.theme.load(f.path);
  }
  tool::Logger::get().startAsync();   // Q-218: a thread de render nunca espera o mutex do log nem o I/O do console
  // O sink roda na thread de log: so empilha; ed.console so muda na thread principal (drainLog, no topo do laco).
  struct LogPending { std::mutex mu; std::vector<std::pair<tool::LogLevel, std::string>> v; };
  const auto logPend = std::make_shared<LogPending>();
  const auto drainLog = [&ed, logPend] {
    std::vector<std::pair<tool::LogLevel, std::string>> take;
    { std::lock_guard lk(logPend->mu); take.swap(logPend->v); }
    for (auto& t : take) {
      ed.console.emplace_back(t.first, std::move(t.second));
      if (ed.console.size() > editor::console_model::kMaxEntries) ed.console.pop_front();
      ++ed.consoleSerial;
    }
  };
  tool::Logger::get().setSink([&ed, logPend](tool::LogLevel l, std::string_view m) {
    { std::lock_guard lk(logPend->mu); logPend->v.emplace_back(l, std::string(m)); }
    ed.requestFrame();   // linha nova no Console: o proximo quadro a mostra
    std::fprintf(l >= tool::LogLevel::Warn ? stderr : stdout, "[%s] %.*s\n", tool::toString(l), static_cast<int>(m.size()), m.data());
  });
  tool::logInfo("Editor started. t=" + std::to_string(procMs()) + " ms");
  // Primeira execucao (nada salvo e sem --api): antes o padrao era o renderizador de CPU, e quem instalava a engine num PC
  // forte rodava tudo no processador sem saber (export do "PC do Lucas", 2026-11-28: API Software, 80% do quadro em
  // rasterizacao de CPU). Agora tenta a GPU na ordem Vulkan -> Direct3D 12 -> OpenGL; so cai na CPU se as tres falharem.
  const bool autoApi = startApi < 0 && savedApi < 0;
  if (startApi < 0) startApi = std::max(savedApi, 0);
  // A tela de inicio grava as configuracoes ANTES da API subir (UI no Diligent): com o padrao 0 gravava "CPU" e,
  // se a sessao morresse sem a gravacao da saida, a proxima abria no renderizador de software (quadros de ~1,2 s).
  ed.apiRequested = autoApi ? -1 : startApi;   // -1 = automatico (loadSettings le assim)
  ed.lib.setAsyncTextures(!noWindow);   // janela: texturas em segundo plano; selftest/benchmark headless: sincrono (resultado deterministico)
  auto applyStartApi = [&] {
    if (!autoApi) { ed.applyApi(startApi); return; }
    for (int choice : {1, 3, 2}) {   // 1 = Vulkan, 3 = Direct3D 12, 2 = OpenGL (ver Editor::apiName)
      ed.applyApi(choice);
      if (ed.apiActive != 0) { tool::logInfo(std::string("Graphics API chosen automatically (first run): ") + Editor::apiName(choice)); return; }
    }
    tool::logWarn("No GPU API could start (Vulkan, Direct3D 12, OpenGL): using the CPU renderer.");
  };
  // UI no Diligent: o dispositivo nasce na janela principal, que a tela de inicio ainda usa com o SDL_Renderer; entao ele so e
  // criado depois dela (logo abaixo). No caminho de sempre, a API sobe aqui.
  if ((startApi > 0 || autoApi) && !uiGpuWanted) applyStartApi();
  tool::logInfo("Graphics API: " + ed.apiStatus);
  // Diagnostico do ray tracing por GPU: mostra se o dispositivo em uso reconhece DXR / ray query (so informativo).
  if (ed.gpuDev) tool::logInfo(std::string("GPU ray tracing: ") + (ed.gpuDev->supportsRayTracing() ? "available" : "not available") + " t=" + std::to_string(procMs()) + " ms");

  // projeto: cria Project/Assets e Project/Scenes; abre a ultima cena (ou cria "Main" na primeira vez)
  // Projeto: --project <pasta> abre direto; senao (uso normal) a janela de inicio pede nome, autor e pasta.
  if (playerMode) { // jogo exportado: o executavel fica na pasta do jogo, com Data/Project ao lado
    std::error_code pe;
    const std::filesystem::path base = editor::editorFolder();
    std::filesystem::current_path(base, pe);
    projectArg = (base / "Data" / "Project").string();
    startPlaying = true;
  }
  if (!projectArg.empty()) {
    std::string err;
    std::error_code mk;
    std::filesystem::create_directories(projectArg, mk);   // --project cria a pasta se ela nao existir (uso de linha de comando)
    const std::filesystem::path root = editor::openProjectFolder(projectArg, err);
    if (root.empty()) { std::fprintf(stderr, "--project: %s (%s)\n", err.c_str(), projectArg.c_str()); SDL_Quit(); return 1; }
    ed.project.root = root;
  } else if (!headless) {
    // Tela de inicio (SpriteUI): criar ou abrir o projeto antes do editor.
    editor::sui::TextAtlasSet startText;   // um atlas por tamanho de texto (como o resto da UI)
    startText.load("assets/fonts/Xmind-Regular.ttf", SDL_GetWindowDisplayScale(window));   // sem a pasta, usa a fonte embutida
    bool closed = false;
    bool startDone = false;
    editor::start::Model model(lastProject, editor::defaultProjectsFolder(lastProject));
    startDone = editor::start::RunStartScreen(window, renderer, model, startText, editor::defaultProjectsFolder(lastProject), closed);
    if (!startDone) { // fechou na tela de inicio: nada foi criado
      SDL_DestroyRenderer(mainSdl); SDL_DestroyWindow(window); SDL_Quit();
      return 0;
    }
    ed.project.root = model.result();
    editor::saveSettings(ed); // lembra o projeto para o proximo "Abrir ultimo projeto"
  }
  // Abertura: cada etapa pesada (dispositivo e shaders, cena, FBX) roda na thread principal. Em cada passo: carimbo no log (tempo da
  // etapa anterior), titulo da janela com a etapa e eventos bombeados, para o Windows nao marcar "nao responde".
  const std::string loadTitle = window ? std::string(SDL_GetWindowTitle(window)) : std::string();
  auto loadClock = std::chrono::steady_clock::now();
  // Anel girando no centro enquanto o projeto abre (a abertura e sincrona: cada etapa/asset redesenha, no maximo 30 vezes por segundo).
  // Janela no SDL: SDL_RenderGeometry. Janela do Diligent (o SDL_Renderer nao pode mais desenhar): um quadro so com o anel no backend de UI.
  // shortcut: sem texto nem porcentagem na tela (a etapa vai no titulo; a abertura nao sabe o total), so o anel indeterminado.
  editor::load_spinner::Throttle spinnerThrottle;
  auto drawLoadSpinner = [&] {
    const double now = static_cast<double>(SDL_GetTicksNS()) * 1e-9;
    if ((!mainSdl && !uiGpu) || !spinnerThrottle.due(now)) return;
    const auto& pal = editor::palette::active();
    const editor::load_spinner::Color track{pal.border.r, pal.border.g, pal.border.b, 1.f}, arc{pal.accent.r, pal.accent.g, pal.accent.b, 1.f};
    if (uiGpu && ed.gpuDev) {
      int pw = 0, ph = 0, lw = 0, lh = 0;
      SDL_GetWindowSizeInPixels(window, &pw, &ph);
      SDL_GetWindowSize(window, &lw, &lh);
      if (pw <= 0 || ph <= 0) return;   // minimizada
      const auto v = editor::load_spinner::build(static_cast<float>(lw), static_cast<float>(lh), now, track, arc);
      std::vector<editor::sui::UiVertex> gv;
      gv.reserve(v.size());
      for (const auto& p : v) gv.push_back({p.x, p.y, 0.f, 0.f, p.r, p.g, p.b, p.a});
      ed.gpuDev->beginFrame();
      uiGpu->beginFrame(pw, ph, lw, lh);
      uiGpu->drawGeometry(gv.data(), static_cast<int>(gv.size()), nullptr, 0, 0, true, nullptr);
      uiGpu->flush(pal.panel.r, pal.panel.g, pal.panel.b);
      ed.gpuDev->endFrame();   // Flush + Present
      uiGpu->endFrame();
    } else if (mainSdl) {
      int ow = 0, oh = 0;
      SDL_GetCurrentRenderOutputSize(mainSdl, &ow, &oh);
      const auto v = editor::load_spinner::build(static_cast<float>(ow), static_cast<float>(oh), now, track, arc);
      std::vector<SDL_Vertex> sv;
      sv.reserve(v.size());
      for (const auto& p : v) sv.push_back(SDL_Vertex{{p.x, p.y}, {p.r, p.g, p.b, p.a}, {0.f, 0.f}});
      SDL_SetRenderDrawColor(mainSdl, static_cast<Uint8>(pal.panel.r * 255), static_cast<Uint8>(pal.panel.g * 255), static_cast<Uint8>(pal.panel.b * 255), 255);
      SDL_RenderClear(mainSdl);
      SDL_RenderGeometry(mainSdl, nullptr, sv.data(), static_cast<int>(sv.size()), nullptr, 0);
      SDL_RenderPresent(mainSdl);
    }
  };
  auto loadStep = [&](const char* what) {
    const auto now = std::chrono::steady_clock::now();
    if (what) tool::logInfo(std::string("Startup: ") + what + " (previous step took " + std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(now - loadClock).count())) + " ms, t=" + std::to_string(procMs()) + " ms)");
    loadClock = now;
    if (!window || headless) return;
    SDL_SetWindowTitle(window, what ? (std::string("ToolEngine Editor - loading: ") + what + "...").c_str() : (ed.projSettings.projectName.empty() ? loadTitle : "ToolEngine Editor - " + ed.projSettings.projectName).c_str());
    SDL_PumpEvents();
    // Gira com o relogio, nao com o progresso: tambem enquanto shaders ainda compilam em segundo plano (ex.: o loadStep(nullptr) final).
    if (what || (ed.gpuDev && ed.gpuDev->pendingShaderCompiles() > 0)) drawLoadSpinner();
  };
  ed.loadProgress = [&loadStep](const std::string& what) { loadStep(what.c_str()); };
  if ((startApi > 0 || autoApi) && uiGpuWanted) {   // UI no Diligent: agora a janela pode passar para o dispositivo (ver ed.uiHook)
    loadStep("graphics device and shaders");
    applyStartApi();
    tool::logInfo("Graphics API: " + ed.apiStatus + (ed.uiGpuActive ? " (editor UI drawn by the GPU device)" : ""));
  }
  loadStep("project settings");
  ed.project.ensure();
  ed.projSettings.load(ed.project);
  if (!ed.projSettings.projectName.empty()) SDL_SetWindowTitle(window, ("ToolEngine Editor - " + ed.projSettings.projectName).c_str()); // Project/project.json (ligacoes de tags, preset de exportacao); ausente = padrao
  if (!ed.inputMap.load(ed.project)) ed.inputMap = editor::InputMap::defaults(); // Project/input_map.json; ausente = mapa padrao
  ed.applyInputMap();
  ed.refreshScenes();
  loadStep("scene and models");
  {
    const std::string want = !startScene.empty() ? startScene : lastScene;
    const bool exists = std::find(ed.sceneList.begin(), ed.sceneList.end(), want) != ed.sceneList.end();
    if (!want.empty() && exists && ed.openScene(want, false)) {}
    else if (!ed.sceneList.empty() && ed.openScene(ed.sceneList.front(), false)) {}
    else { ed.sceneInfo.name = "Main"; if (ed.projSettings.projectMode == editor::ProjectMode::Mode2D) ed.sceneInfo.twoD = true; /* Q-207: projeto 2D nasce com cena 2D */ ed.createDefaultContent(); ed.applyProjectModeDefaults(); ed.saveScene(); ed.undoReset(); }
  }
  ed.applyProjectModeDefaults();
  loadStep(nullptr);   // fim da abertura: restaura o titulo
  tool::logInfo("Startup: abertura pronta t=" + std::to_string(procMs()) + " ms");
  ed.loadProgress = nullptr;   // o lambda vive so neste escopo
  // --preset N (so para teste visual): aplica o preset grafico a cena que acabou de abrir. Nao grava nada.
  if (bo.graphicsPreset >= 0) {
    ed.graphicsPreset = std::clamp(bo.graphicsPreset, 0, ::editor::kGraphicsPresetCount - 1);
    ::editor::applyGraphicsPreset(ed.graphicsPreset, ed.sceneInfo.render, ed.renderScale, ed.renderScaleSet, ed.aaMode);
  }
  if (showInputMapAtStart) ed.showInputMap = true;
  if (showExportAtStart) ed.showExport = true;
  if (!narrativeFile.empty()) ed.narrative.open(narrativeFile);
  if (startPlaying) ed.startPlay();
  // --ecs N: benchmark sem vsync. Cria N esferas (como "test ECS: N"), mede o tempo de cada quadro depois do nascimento
  // e imprime media, p50, p95 e maximo. Sai sozinho ao fim de benchFrames quadros medidos.
  if (benchNoOcclusion) ed.sceneInfo.render.occlusionCull = false;   // so nesta execucao (headless nao grava a cena)
  // --occlusion-mode gpu|cpu|off: modo de oclusao so nesta execucao (comparacao A/B; docs/planos/34_OCLUSAO_GPU.md).
  if (const char* v_ = argValue(argc, argv, "--occlusion-mode")) {
    const char* m = v_;
    ed.sceneInfo.render.occlusionMode = (std::strcmp(m, "cpu") == 0 || std::strcmp(m, "off") == 0) ? m : "gpu";
  }
  if (forceAa >= 0) ed.aaMode = forceAa;
  if (ecsCount > 0) ed.startEcsTest(ecsCount, !ecsMover);   // --ecs-mover: sem fisica
  if (terrainPlanes > 0) { ed.startTerrainTest(terrainPlanes, terrainTris); ed.flushProgressiveTests(); }
  if (cloudsCount > 0) { ed.startCloudsTest(cloudsCount); ed.flushProgressiveTests(); }
  if (crowdCount > 0) { ed.startCrowdTest(crowdCount); ed.flushProgressiveTests(); }
  if (mapSide > 0) ed.generateChunkMap(mapSide);
  long long instancesMade = 0;
  if (instanceCount > 0) instancesMade = editor::createInstanceScene(ed, instanceCount, instanceShape);   // tudo antes do laco
  // --fx-bench N: um emissor de particulas v2 (preset de fumaca, N particulas vivas e paradas em numero, vida longa) no centro da cena.
  // --fx-norender: simula mas NAO entrega os quads ao renderer (mede o custo do passe de particulas: compare com e sem).
  long long fxBench = 0;
  if (const char* v_ = argValue(argc, argv, "--fx-bench")) fxBench = std::clamp<long long>(std::atoll(v_), 0, 1000000);
  if (hasFlag(argc, argv, "--fx-norender")) ed.fxRender = false;
  if (fxBench > 0) {
    tool::Entity fe = ed.make("FxBench");
    ed_::ParticleFxComp& pf = ed.scene.world().add<ed_::ParticleFxComp>(fe);
    pf.maxParticles = static_cast<int>(fxBench);
    pf.fx.emitter.rate = 0.f; pf.fx.emitter.bursts.clear(); pf.fx.emitter.bursts.push_back({0.f, static_cast<tool::u32>(fxBench)});
    pf.fx.emitter.boxHalf[0] = 10.f; pf.fx.emitter.boxHalf[1] = 4.f; pf.fx.emitter.boxHalf[2] = 8.f;
    pf.fx.init.lifeMin = pf.fx.init.lifeMax = 100000.f;   // nenhuma morre durante a medicao: N vivas e constante
    pf.fx.init.sizeMin = 0.15f; pf.fx.init.sizeMax = 0.25f;
    // --fx-mesh cube|sphere: mesma cena com malhas em vez de quads (medicao do passe de malhas de particula).
    if (const char* m_ = argValue(argc, argv, "--fx-mesh")) {
      if (std::strcmp(m_, "cube") == 0) pf.fx.mesh = tool::particles::MeshKind::Cube;
      else if (std::strcmp(m_, "sphere") == 0) pf.fx.mesh = tool::particles::MeshKind::Sphere;
    }
    std::fprintf(stdout, "fx bench: %lld particles (smoke preset, alpha shader, turbulence every %u frame, mesh %s)\n", fxBench, 1u,
                 pf.fx.mesh == tool::particles::MeshKind::Cube ? "cube" : pf.fx.mesh == tool::particles::MeshKind::Sphere ? "sphere" : "sprite");
  }
  if (voxelCount > 0) {   // chunks em grade quadrada, todos com terreno
    const long long side = static_cast<long long>(std::ceil(std::sqrt(static_cast<double>(voxelCount))));
    for (long long i = 0; i < voxelCount; ++i) ed.makeVoxel("Chunk", static_cast<int>(i % side), static_cast<int>(i / side), true);
  }
  if (!selectName.empty()) ed.scene.world().eachEntity([&](tool::Entity e) { auto* n = ed.scene.world().get<editor::Name>(e); if (n && selectName == n->text) ed.selected = e; });

  bool gamepadStarted = selfTest;   // o subsistema de gamepad sobe depois do primeiro quadro (ver SDL_Init acima)
  bool quit = false;
  int frame = 0;
  const Uint64 t0 = SDL_GetTicksNS();
  if (!consoleScript.empty()) {
    std::string serr;
    if (!editor::consoleHostOf(ed).startScript(consoleScript, serr)) { std::fprintf(stderr, "--console-script: %s\n", serr.c_str()); return 2; }
  }
  const bool bench = ecsCount > 0 || voxelCount > 0 || instanceCount > 0 || terrainPlanes > 0 || cloudsCount > 0 || crowdCount > 0 || benchScene;
  int benchRenderFrame = 0;   // indice do quadro renderizado (da a posicao da camera em --bench-camera orbit)
  // Escala da distancia da camera: acompanha o lado da grade (1 = ~100 mil instancias); --ecs usa a area das esferas.
  const long long scaleRef = instanceCount > 0 ? instanceCount : crowdCount;
  const float benchCamK = scaleRef > 0 ? std::max(0.1f, std::ceil(std::sqrt(static_cast<float>(scaleRef))) / 316.f) : 0.3f;
  std::vector<double> benchMs;
  double benchMinMs = 1e30, benchCpuWorkSum = 0.0, benchCpuWorkMax = 0.0;
  uint64_t benchUpload0 = 0;   // uploads do BatchCB no primeiro quadro medido
  std::array<double, static_cast<size_t>(editor::Zone::Count)> benchZoneMs{};
  std::map<std::string, std::pair<double, int>> benchGpuZones;   // zona de GPU -> (soma em ms, quadros): so com TOOL_GPU_TIMERS=1
  // Fases do benchmark: nascimento (spawn) -> aquecimento (descartado) -> janela medida (steady state).
  int benchSpawnFrames = 0, benchWarmupLeft = benchWarmup;
  Uint64 benchSpawnStartNs = 0, benchSpawnEndNs = 0;
  // Estado fisico no primeiro e no ultimo quadro medido QUE DEU PASSO (quadro sem passo zera os contadores).
  Newtoon::PhysicsWorld::Stats benchPhysStart{}, benchPhysEnd{};
  bool benchPhysHaveStart = false;
  BenchPhysSum benchPhys;
  // TOOL_BENCH_CSV=<arquivo>: grava cada quadro medido (ms total e de cada zona) para achar a origem dos picos.
  std::FILE* benchCsv = nullptr;
  if (!editor::devFlags().benchCsv.empty()) {
    benchCsv = std::fopen(editor::devFlags().benchCsv.c_str(), "w");
    if (benchCsv) { std::fprintf(benchCsv, "frame,total_ms"); for (int z = 0; z < static_cast<int>(editor::Zone::Count); ++z) std::fprintf(benchCsv, ",z%d", z); std::fprintf(benchCsv, ",phys_steps,phys_awake,phys_pairs,phys_contacts,phys_colors\n"); }
  }
  bool benchArmed = false;
  std::uint64_t benchImgHashGame = 1469598103934665603ull, benchImgHashScene = 1469598103934665603ull;   // TOOL_BENCH_IMGHASH
  editor::SpriteUiDiagnostics spriteUiDiagnostics;
  // Fonte e renderizador unicos das janelas SpriteUI.
  editor::sui::TextAtlasSet uiText;   // atlas de glifos por tamanho (texto nitido em qualquer tamanho)
  // O modo --player tambem carrega a fonte: a janela do jogo desenha o texto da UI com ela (mesma fonte do editor).
  // Em --frames as janelas SpriteUI nao aparecem, salvo com --screenshot (print com as janelas reais).
  const bool fontReady = (!headless || !screenshotPath.empty()) &&
      uiText.load("assets/fonts/Xmind-Regular.ttf", SDL_GetWindowDisplayScale(window));
  uiRenderer.setTextSet(&uiText);
  const bool uiReady = fontReady && !playerMode;
  // Janelas do editor em SpriteUI. Sem a fonte, elas nao aparecem.
  std::unique_ptr<editor::profiler_panel::ProfilerPanel> profPanel;
  if (uiReady) profPanel = std::make_unique<editor::profiler_panel::ProfilerPanel>(uiText, uiRenderer);
  {   // Console interativo: o painel Profiler e dono da exportacao; o canal externo so liga com --console-server
    editor::ConsoleHost& ch = editor::consoleHostOf(ed);
    ch.beginProfilerExport = [&]() { if (!profPanel) return false; profPanel->beginExport(static_cast<double>(SDL_GetTicksNS()) * 1e-9); return true; };
    ch.profilerExporting = [&]() { return profPanel && profPanel->exporting(); };
    ch.profilerExportStatus = [&]() { return profPanel ? profPanel->exportStatus() : std::string(); };
    ch.viewVisible = [&](bool game) {
      return game ? dockShown(editor::dock_host::Kind::Game, ed.showGame) : dockShown(editor::dock_host::Kind::Scene, ed.showScene);
    };
    ch.showBothViews = [&] {
      if (!gDock) return false;
      ed.showScene = ed.showGame = true;
      ed.requestFrame();
      return gDock->showSideBySide(editor::dock_host::idOf(editor::dock_host::Kind::Scene), editor::dock_host::idOf(editor::dock_host::Kind::Game));
    };
    ch.showView = [&](bool game) {
      if (!gDock) return false;
      (game ? ed.showGame : ed.showScene) = true;
      gDock->show(editor::dock_host::idOf(game ? editor::dock_host::Kind::Game : editor::dock_host::Kind::Scene));
      ed.requestFrame();
      return true;
    };
    if (hasFlag(argc, argv, "--console-readonly")) ed.mcpReadOnly = true;
    if (hasFlag(argc, argv, "--console-server") || (!headless && ed.autoStartConsoleServer)) {
      std::string serverErr;
      if (ch.startServer(serverErr)) tool::logInfo("Console server: " + ch.pipeName() + " (session-<pid>.json under LOCALAPPDATA/ToolEngine/console)");
      else tool::logError("Console server failed: " + serverErr);
    }
  }
  std::unique_ptr<editor::statusbar::StatusBarPanel> statusPanel;
  if (uiReady) statusPanel = std::make_unique<editor::statusbar::StatusBarPanel>(uiText, uiRenderer);
  const bool statusSpriteOn = statusPanel != nullptr;
  std::unique_ptr<editor::mainmenu::MainMenuPanel> menuPanel;
  if (uiReady) menuPanel = std::make_unique<editor::mainmenu::MainMenuPanel>(uiText, uiRenderer);
  const bool menuSpriteOn = menuPanel != nullptr;
  std::unique_ptr<editor::modal::ConfirmModal> modalPanel;
  if (uiReady) {
    modalPanel = std::make_unique<editor::modal::ConfirmModal>(uiText, uiRenderer);
    gModal = modalPanel.get();
  }
  bool mcpConfirmActive = false;
  std::function<void()> mcpConfirmCancel;
  if (uiReady) {
    editor::consoleHostOf(ed).requestConfirm = [&](const std::string& title, const std::string& message,
                                                   std::function<void()> onConfirm, std::function<void()> onCancel) {
      if (!gModal || gModal->isOpen()) {
        if (onCancel) onCancel();
        return;
      }
      mcpConfirmActive = true;
      mcpConfirmCancel = std::move(onCancel);
      gModal->openConfirm(title, message, "Permitir", "Recusar",
                          [&mcpConfirmActive, &mcpConfirmCancel, okCb = std::move(onConfirm)]() {
                            mcpConfirmActive = false;
                            mcpConfirmCancel = {};
                            if (okCb) okCb();
                          },
                          true);
      ed.requestFrame();
    };
  }
  std::unique_ptr<editor::help::HelpPanel> helpPanel;
  if (uiReady) helpPanel = std::make_unique<editor::help::HelpPanel>(uiText, uiRenderer);
  std::unique_ptr<editor::testmap::TestMapPanel> testMapPanel;
  if (uiReady) testMapPanel = std::make_unique<editor::testmap::TestMapPanel>(uiText, uiRenderer);
  std::unique_ptr<editor::exportui::Panel> exportPanel;   // Export game em SpriteUI (exportacao em export_panel.hpp)
  if (uiReady) exportPanel = std::make_unique<editor::exportui::Panel>(uiText, uiRenderer);
  std::unique_ptr<editor::inputui::Panel> inputPanel;     // Input Map em SpriteUI (dados em input_map.hpp)
  if (uiReady) inputPanel = std::make_unique<editor::inputui::Panel>(uiText, uiRenderer);
  std::unique_ptr<editor::nodeui::Panel> nodePanel;       // Node em SpriteUI (isolamento: ed.isolatedRoot)
  if (uiReady) nodePanel = std::make_unique<editor::nodeui::Panel>(uiText, uiRenderer);
  std::unique_ptr<editor::mcp_panel::McpPanel> mcpPanel;  // MCP Server em SpriteUI (mcp_panel.hpp)
  if (uiReady) mcpPanel = std::make_unique<editor::mcp_panel::McpPanel>(uiText, uiRenderer);
  bool testMapGenerate = false;   // o botao "Generate map" so marca; o mapa e gerado depois do quadro
  bool exportRequested = false;   // o botao "Export game" so marca; a exportacao roda depois do quadro
  std::unique_ptr<editor::console_panel::ConsolePanel> consolePanel;
  if (uiReady) consolePanel = std::make_unique<editor::console_panel::ConsolePanel>(uiText, uiRenderer);
  SDL_Cursor* spriteTextCursor = uiReady ? SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_TEXT) : nullptr;
  if (uiReady && !spriteTextCursor) {
    static const Uint8 iBeamData[32] = {
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00,
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00,
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00,
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00
    };
    static const Uint8 iBeamMask[32] = {
      0x3C,0x00, 0x7E,0x00, 0xFF,0x00, 0xFF,0x00,
      0x7E,0x00, 0x3C,0x00, 0x18,0x00, 0x18,0x00,
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00,
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00
    };
    spriteTextCursor = SDL_CreateCursor(iBeamData, iBeamMask, 16, 16, 7, 7);
  }
  bool cursorWarningLogged = false;
  if (uiReady && !spriteTextCursor) tool::logWarn(std::string("Could not create text cursor: ") + SDL_GetError());
  std::unique_ptr<editor::hierarchy_panel::HierarchyPanel> hierPanel;
  if (uiReady) hierPanel = std::make_unique<editor::hierarchy_panel::HierarchyPanel>(uiText, uiRenderer);
  if (hierPanel) hierPanel->setTextScale(ed.hierarchyTextScale);   // aplica a escala salva da Hierarchy
  std::unique_ptr<editor::settings_panel::SettingsPanel> settingsPanel;
  if (uiReady) settingsPanel = std::make_unique<editor::settings_panel::SettingsPanel>(uiText, uiRenderer);
  std::unique_ptr<editor::inspector_panel::InspectorPanel> inspPanel;
  if (uiReady) inspPanel = std::make_unique<editor::inspector_panel::InspectorPanel>(uiText, uiRenderer);
  std::unique_ptr<editor::coding::Panel> codingPanel;
  if (uiReady) {
    codingPanel = std::make_unique<editor::coding::Panel>(uiText, uiRenderer);
    codingPanel->onShaderSaved = [&ed](const std::filesystem::path& p) {
      if (ed.apiActive != 0 && ed.gpu.requestPbrHotReload()) {
        ed.statusLine = "Compiling shader in background: " + p.filename().string() + "...";
        tool::logInfo(ed.statusLine);
      }
    };
    codingPanel->onCppScriptSaved = [&ed](const std::filesystem::path& p, const std::string& src) {
      if (ed.scriptHost.requestBackgroundBuild(src, p.filename().string())) {
        ed.statusLine = "Compiling C++ script DLL in background: " + p.filename().string() + "...";
        tool::logInfo(ed.statusLine);
      }
    };
    // Aplica os tamanhos salvos do Coding (0 = padrao do painel) e guarda o valor em uso.
    if (ed.codeFontSize > 0.f) codingPanel->setFontSize(ed.codeFontSize);
    if (ed.listFontSize > 0.f) codingPanel->setListFontSize(ed.listFontSize);
    ed.codeFontSize = codingPanel->fontSize(); ed.listFontSize = codingPanel->listFontSize();
    ed.onMcpFileChanged = [&codingPanel, &ed](const std::filesystem::path& absPath, std::string_view kind) -> std::string {
      if (!codingPanel) return "not_open";
      const auto st = codingPanel->onExternalFileChanged(absPath, kind);
      ed.requestFrame();
      return std::string(editor::coding::Panel::externalStatusName(st));
    };
  }
  std::unique_ptr<editor::script_window::Panel> scriptPanel;
  if (uiReady) scriptPanel = std::make_unique<editor::script_window::Panel>(uiText, uiRenderer);
  gScriptPanel = scriptPanel.get();
  if (openScriptAtStart && gScriptPanel) {   // so para captura: anexa um script ja existente ao objeto (em memoria)
    auto& w = ed.scene.world();
    if (!w.has<editor::ScriptComp>(ed.selected)) { editor::ScriptComp sc; editor::ser::copyStr(sc.path, sizeof sc.path, "Assets/Scripts/Scenes/Main.scene.tool.js"); w.add<editor::ScriptComp>(ed.selected, sc); }
    gScriptPanel->open(ed);
  }
  gInspectorPanel = inspPanel.get();
  std::unique_ptr<editor::scenesui::Panel> scenesPanel;
  if (uiReady) scenesPanel = std::make_unique<editor::scenesui::Panel>(uiText, uiRenderer);
  gScenesPanel = scenesPanel.get();
  std::unique_ptr<TooltipLayer> tipLayer;   // balao de ajuda (Settings e Scenes), desenhado no fim do quadro
  if (uiReady) tipLayer = std::make_unique<TooltipLayer>(uiText, uiRenderer);
  std::unique_ptr<editor::NarrativePanel> narrativePanel;   // Narrative Controller em SpriteUI (dados: ed.narrative)
  if (uiReady) narrativePanel = std::make_unique<editor::NarrativePanel>(uiText, uiRenderer, ed.narrative);
  // Janelas novas em SpriteUI: Shader Graph (grafo inicial cinza -> saida), Fluid Mechanics (simulacao) e Subsurface Prismatic (curvas).
  ed.shaderGraph = editor::ShaderGraphPanel::defaultGraph();
  std::unique_ptr<editor::ShaderGraphPanel> shaderGraphPanel;
  std::unique_ptr<editor::FluidPanel> fluidPanel;
  std::unique_ptr<editor::SssCurvePanel> sssPanel;
  std::unique_ptr<editor::AnimatorGraphPanel> animGraphPanel;   // editor de nos do .toolanim (aberto pelo Inspector)
  tool::Entity sssLocalTarget{};
  if (uiReady) {
    shaderGraphPanel = std::make_unique<editor::ShaderGraphPanel>(uiText, uiRenderer, ed.shaderGraph);
    shaderGraphPanel->onSaved = [&ed](const std::string& relPath) {
      const std::filesystem::path p = ed.project.resolve(relPath);
      if (!p.empty()) {
        ed.shaderBakeCache.invalidate(p.string(), [&ed](tool::u64 id) {
          if (ed.apiActive != 0) ed.gpu.forgetTexture(id);
        });
      }
      ed.requestViews();
    };
    fluidPanel = std::make_unique<editor::FluidPanel>(uiText, uiRenderer, ed.fluidSim);
    sssPanel = std::make_unique<editor::SssCurvePanel>(uiText, uiRenderer, ed.sssCurve);
    animGraphPanel = std::make_unique<editor::AnimatorGraphPanel>(uiText, uiRenderer);
  }
  std::unique_ptr<editor::infoui::Panel> editorInfoPanel;   // Editor info em SpriteUI (rascunho em editor_info_model.hpp)
  if (uiReady) editorInfoPanel = std::make_unique<editor::infoui::Panel>(uiText, uiRenderer);
  bool editorInfoWasOpen = false;
  std::unique_ptr<editor::assetsui::Panel> assetsPanel;   // Assets em SpriteUI
  if (uiReady) assetsPanel = std::make_unique<editor::assetsui::Panel>(uiText, uiRenderer);
  std::unique_ptr<editor::scene_view_panel::ScenePanel> scenePanel;
  std::unique_ptr<editor::game_view_panel::GamePanel> gamePanel;
  if (uiReady) scenePanel = std::make_unique<editor::scene_view_panel::ScenePanel>(uiText, uiRenderer);
  if (fontReady) gamePanel = std::make_unique<editor::game_view_panel::GamePanel>(uiText, uiRenderer);
  gScenePanel = scenePanel.get();
  gGamePanel = gamePanel.get();
  std::unique_ptr<editor::mesh_editor_panel::MeshEditorPanel> meshPanel;
  if (fontReady) meshPanel = std::make_unique<editor::mesh_editor_panel::MeshEditorPanel>(uiText, uiRenderer);
  gMeshPanel = meshPanel.get();
  std::unique_ptr<editor::sprite_editor_panel::SpriteEditorPanel> spritePanel;
  if (fontReady) spritePanel = std::make_unique<editor::sprite_editor_panel::SpriteEditorPanel>(uiText, uiRenderer);
  gSpritePanel = spritePanel.get();
  std::unique_ptr<editor::dock_host::Host> dockOwner;   // antes do laço: destruido antes dos paineis
  if (uiReady) {   // docking: as janelas SpriteUI acopláveis; o host decide area, aba e encaixe
    using editor::dock_host::Kind;
    dockOwner = std::make_unique<editor::dock_host::Host>(uiText, uiRenderer);
    gDock = dockOwner.get();
    addDockWindow(*dockOwner, Kind::Hierarchy, [] { return std::string(T("Hierarchy")); }, [&ed]() -> bool& { return ed.showHierarchy; }, [&] { return hierPanel.get(); });
    addDockWindow(*dockOwner, Kind::Scene, [] { return std::string(T("Scene")); }, [&ed]() -> bool& { return ed.showScene; }, [&] { return scenePanel.get(); });
    addDockWindow(*dockOwner, Kind::Game, [] { return std::string(T("Game")); }, [&ed]() -> bool& { return ed.showGame; }, [&] { return gamePanel.get(); });
    addDockWindow(*dockOwner, Kind::MeshEditor, [] { return std::string(T("Mesh Editor")); }, [&ed]() -> bool& { return ed.showEditMesh; }, [&] { return meshPanel.get(); });
    addDockWindow(*dockOwner, Kind::SpriteEditor, [] { return std::string(T("Sprite Editor")); }, [&ed]() -> bool& { return ed.showSpriteEditor; }, [&] { return spritePanel.get(); });
    addDockWindow(*dockOwner, Kind::Scenes, [] { return std::string(T("Scenes")); }, [&ed]() -> bool& { return ed.showScenes; }, [&] { return scenesPanel ? &scenesPanel->view() : nullptr; });
    addDockWindow(*dockOwner, Kind::Assets, [] { return std::string(T("Assets")); }, [&ed]() -> bool& { return ed.showAssets; }, [&] { return assetsPanel ? &assetsPanel->view() : nullptr; });
    addDockWindow(*dockOwner, Kind::Console, [] { return std::string(T("Console")); }, [&ed]() -> bool& { return ed.showConsole; }, [&] { return consolePanel.get(); });
    addDockWindow(*dockOwner, Kind::Profiler, [] { return std::string(T("Profiler")); }, [&ed]() -> bool& { return ed.showProfiler; }, [&] { return profPanel.get(); });
    addDockWindow(*dockOwner, Kind::Inspector, [] { return std::string(T("Inspector")); }, [&ed]() -> bool& { return ed.showInspector; }, [&] { return inspPanel ? &inspPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Settings, [] { return std::string(T("Settings")); }, [&ed]() -> bool& { return ed.showSettings; }, [&] { return settingsPanel ? &settingsPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Coding, [] { return std::string(T("Coding")); }, [&ed]() -> bool& { return ed.showCoding; }, [&] { return codingPanel ? &codingPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Narrative, [] { return std::string(T("Narrative Controller")); }, [&ed]() -> bool& { return ed.showNarrative; }, [&] { return narrativePanel ? &narrativePanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::ShaderGraph, [] { return std::string(T("Shader Nodes")); }, [&ed]() -> bool& { return ed.showShaderGraph; }, [&] { return shaderGraphPanel ? &shaderGraphPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Fluid, [] { return std::string(T("Fluid Mechanics")); }, [&ed]() -> bool& { return ed.showFluid; }, [&] { return fluidPanel ? &fluidPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::SssCurve, [] { return std::string(T("Subsurface Prismatic")); }, [&ed]() -> bool& { return ed.showSssCurve; }, [&] { return sssPanel ? &sssPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::AnimGraph, [] { return std::string(T("Animator Graph")); }, [&ed]() -> bool& { return ed.showAnimGraph; }, [&] { return animGraphPanel ? &animGraphPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::InputMap, [] { return std::string(T("Input Map")); }, [&ed]() -> bool& { return ed.showInputMap; }, [&] { return inputPanel ? &inputPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Export, [] { return std::string(T("Export game")); }, [&ed]() -> bool& { return ed.showExport; }, [&] { return exportPanel ? &exportPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Help, [] { return std::string(T("Help")); }, []() -> bool& { return editor::helpState().open; }, [&] { return helpPanel ? &helpPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::TestMap, [] { return std::string(T("Test map of chunks")); }, []() -> bool& { return editor::testMapState().open; }, [&] { return testMapPanel ? &testMapPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Node, [] { return std::string(T("Node")); }, [&ed]() -> bool& { return ed.showNode; }, [&] { return nodePanel ? &nodePanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::McpServer, [] { return std::string(T("MCP Server")); }, [&ed]() -> bool& { return ed.showMcpServer; }, [&] { return mcpPanel ? &mcpPanel->chrome() : nullptr; });
    dockOwner->load(kDockLayoutFile);   // organizacao salva na sessao anterior (se houver e for valida)
  }
  // Ritmo dos quadros (frame_pacing.hpp): ocioso e sem nada pedindo, o laco dorme em vez de refazer a interface a cada ~16 ms.
  editor::frame_pacing::Pacer pacer(2, 100.0);   // acorda a cada 100 ms para reconferir as fontes que nao geram evento
  editor::frame_pacing::FrameClock frameClock;   // dt do jogo, das particulas e da interface
  editor::frame_pacing::Limiter fpsLimiter;      // prazos do limite de 30/60/120 FPS
  double lastDrawSec = 0.0;      // inicio do ultimo quadro desenhado
  double trailingAt = -1.0;      // quadro extra ~450 ms depois da ultima atividade (prazos de 0,4 s: checagem de scripts)
  double settingsSaveAt = 0.0;   // debounce de 0,5 s para gravar editor_settings.json sem travar sliders
  struct PollSig {               // fontes de mudanca sem evento SDL: qualquer diferenca pede um quadro
    std::uint64_t console = 0, assetsRev = 0; unsigned loads = 0; std::size_t entities = 0; int errors = 0, warnings = 0; bool imports = false; std::string status;
    bool operator==(const PollSig&) const = default;
  } lastPollSig;
  while (!quit) {
    const auto gapTopT0 = editor::FrameProfiler::Clock::now(); const float gapTopW0 = ed.prof.waitMs;   // zona LoopGap: topo do laco ate beginFrame
    bool idled = false;   // dormiu sem desenhar antes deste quadro
    if (!headless) {   // espera ANTES de iniciar o quadro: iteracao pulada nao entra no historico do Profiler (so soma a espera)
      const auto secNow = [] { return static_cast<double>(SDL_GetTicksNS()) * 1e-9; };
      for (;;) {
        SDL_PumpEvents();
        if (ed.lib.pollTextures()) ed.requestViews();
        const double nowS = secNow();
        PollSig sig;
        sig.console = ed.consoleSerial; sig.assetsRev = editor::assetsRevision(); sig.loads = ed.sceneLoads;
        sig.entities = ed.scene.world().liveCount();
        sig.errors = static_cast<int>(tool::debug().count(tool::Severity::Error)); sig.warnings = static_cast<int>(tool::debug().count(tool::Severity::Warning));
        { std::lock_guard lk(editor::importMutex()); sig.imports = !editor::importQueue().empty(); }   // dialogo de arquivos responde em outra thread
        sig.status = ed.statusLine;
        if (!(sig == lastPollSig)) { lastPollSig = sig; ed.requestFrame(); }
        editor::frame_pacing::Inputs in;
        in.eventArrived = SDL_HasEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        in.playing = ed.playing;
        in.anyViewBusy = !ed.viewsIdle();
        in.frameRequested = ed.frameRequested.load(std::memory_order_relaxed);
        // Sempre desenha: jogo exportado, roteiro de teste, primeiros quadros, navegacao livre, troca de API e fila do console.
        in.alwaysRender = playerMode || scriptPlayer != nullptr || frame < 30 || ed.freeFly || ed.apiPending >= 0 ||
                          editor::consoleBusy(ed);
        in.nowSec = nowS;
        double deadline = editor::frame_pacing::kNoDeadline;
        if (trailingAt > 0.0) deadline = std::min(deadline, trailingAt);
        if (settingsSaveAt > 0.0) deadline = std::min(deadline, settingsSaveAt);
        // Profiler visivel e rodando (ou exportando): graficos ao vivo, 4 Hz (o painel limita o refresh a 4 Hz).
        if (profPanel && ((dockShown(editor::dock_host::Kind::Profiler, ed.showProfiler) && !ed.prof.paused) || profPanel->exporting()))
          deadline = std::min(deadline, lastDrawSec + 0.25);   // Q-220: 4 Hz, igual ao refresh do painel
        // Botao esquerdo preso: a guarda do botao precisa conferir o SDL (soltura perdida) sem esperar um evento.
        if (gPointerGuard.leftHeld) deadline = std::min(deadline, lastDrawSec + 0.05);
        // Decodificacao de texturas em segundo plano: acorda em <= 16 ms para integrar e redesenhar assim que terminar.
        if (ed.lib.pendingTextures() > 0) deadline = std::min(deadline, nowS + 0.016);
        in.deadlineSec = deadline;
        const editor::frame_pacing::Decision d = pacer.decide(in);
        if (d.render) {
          ed.frameRequested.store(false, std::memory_order_relaxed);
          lastDrawSec = nowS;
          if (trailingAt > 0.0 && nowS >= trailingAt) trailingAt = -1.0;
          break;
        }
        idled = true;
        const auto waitStart = editor::FrameProfiler::Clock::now();
        SDL_Event waited;
        if (SDL_WaitEventTimeout(&waited, std::max(1, static_cast<int>(std::ceil(d.waitMs))))) SDL_PushEvent(&waited);   // o evento volta para a fila
        ed.prof.addIdleWait(std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - waitStart).count());
      }
    }
    const Uint64 frameStart = SDL_GetTicksNS();
    frameClock.begin(frameStart, idled);
    if (idled) fpsLimiter.reset();
    ed.applyPendingApi();   // troca de API pedida no quadro anterior (com o aviso ja desenhado)
    if (ed.fpsDirty && renderer) { SDL_SetRenderVSync(renderer, ed.vsync && !headless ? 1 : 0); ed.fpsDirty = false; }
    if (ed.gpuDev) ed.gpuDev->setPresentVsync(ed.vsync && !headless);
    tool::debug().beginFrame();
    ed.prof.spikeDetail = [](bool frameDone) -> std::string {   // spikes.log: qual painel ou etapa pesou naquele quadro
      if (!frameDone) return tool::passCpuLog().topFrame(20);
      tool::passCpuLog().frame.clear();
      return {};
    };
    drainLog();
    ed.prof.add(editor::Zone::LoopGap, std::max(0.f, std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - gapTopT0).count() - (ed.prof.waitMs - gapTopW0)));
    ed.prof.beginFrame();
    if (ed.drsOn && !ed.prof.paused && ed.prof.last.views > 0) {   // DRS (Q-013): so quadros que desenharam vista; GPU por passe se houver, senao o quadro sem a espera ociosa
      constexpr int kH = editor::FrameProfiler::kHistory;
      const size_t pi = static_cast<size_t>((ed.prof.head + kH - 1) % kH);
      float drsMs = ed.prof.workMs[pi] + ed.prof.zoneMs[static_cast<size_t>(editor::Zone::Present)][pi];
      if (ed.gpuDev && ed.gpuDev->gpuTimersEnabled()) { float g = 0.f; for (const auto& z : ed.gpuDev->gpuZones()) g += static_cast<float>(z.second); if (g > 0.f) drsMs = g; }
      ed.drs.update(drsMs);
    }
    tool::passCpuLog().perFrame = ed.prof.spikeThresholdMs > 0.f;
    // Areas dos paineis SpriteUI para o roteador: vem do quadro anterior (o layout so muda ao redimensionar).
    gPanelRouter.beginFrame();
    if (tipLayer) {   // tooltip do Settings: tempo parado do mouse; botao apertado ou menu aberto escondem o balao
      float tmx = 0.f, tmy = 0.f;
      const bool down = (SDL_GetMouseState(&tmx, &tmy) & SDL_BUTTON_LMASK) != 0;
      static Uint64 lastTipNs = SDL_GetTicksNS();
      const Uint64 nowNs = SDL_GetTicksNS();
      const float tdt = std::min(0.25f, static_cast<float>(nowNs - lastTipNs) * 1e-9f);   // salto grande (idle) vale no maximo 0,25 s
      lastTipNs = nowNs;
      tipLayer->tip.beginFrame(tmx, tmy, tdt);
      if (down || (menuPanel && menuPanel->popupOpen())) tipLayer->tip.suppress();
      // Q-198: sobre um rotulo cortado o balao precisa de quadros ate o atraso passar (sem eventos o editor nao redesenha).
      if (editor::tooltip::overflow().hovering(tmx, tmy) && tipLayer->tip.stillSeconds() < editor::tooltip::kDelay) ed.requestFrame();
    }
    namespace pr = editor::panel_router;
    if (menuPanel) {
      int screenW = 0, screenH = 0;
      SDL_GetWindowSize(window, &screenW, &screenH);
      gPanelRouter.add(pr::kMenuBarHandle, {0.f, 0.f, static_cast<float>(screenW), editor::ui_style::barHeight()}, ToolEngine::SpriteUi::UILayer::Docked);
      if (menuPanel->popupOpen()) {
        // Lista aberta: fundo de captura (cliques fora dela nao chegam as janelas de tras) e a propria lista por cima.
        gPanelRouter.add(pr::kMenuBarHandle, {0.f, 0.f, static_cast<float>(screenW), static_cast<float>(screenH)}, ToolEngine::SpriteUi::UILayer::Popup);
        const editor::sui::Box pb = menuPanel->popupBox();
        gPanelRouter.add(pr::kMenuBarHandle, {pb.x, pb.y, pb.w, pb.h}, ToolEngine::SpriteUi::UILayer::Popup);
      }
    }
    // Q-208: camada e z de cada janela do dock (solta fica acima das acopladas; entre soltas, a tocada por ultimo).
    using DK = editor::dock_host::Kind;
    const auto layerOf = [&](DK k) { return gDock && gDock->floating(editor::dock_host::idOf(k)) ? ToolEngine::SpriteUi::UILayer::Floating : ToolEngine::SpriteUi::UILayer::Docked; };
    const auto zOf = [&](DK k) { return gDock ? gDock->zRank(editor::dock_host::idOf(k)) : 0.f; };
    const auto addDock = [&](editor::panel_router::Area a, DK k, ToolEngine::SpriteUi::UIHandle h) { gPanelRouter.add(h, a, layerOf(k), zOf(k)); };
    const auto dockFrame = [&](DK k) -> editor::panel_router::Area {
      const auto f = gDock ? gDock->frameOf(editor::dock_host::idOf(k)) : std::nullopt;
      return f ? editor::panel_router::Area{f->position.x, f->position.y, f->size.x, f->size.y} : editor::panel_router::Area{};
    };
    if (hierPanel && dockShown(editor::dock_host::Kind::Hierarchy, ed.showHierarchy)) {
      const auto hr = hierPanel->frameRect();
      addDock({hr.position.x, hr.position.y, hr.size.x, hr.size.y}, DK::Hierarchy, pr::kHierarchyHandle);
      if (hierPanel->hasOpenMenu()) {
        int hsw = 0, hsh = 0;
        SDL_GetWindowSize(window, &hsw, &hsh);
        gPanelRouter.add(pr::kHierarchyHandle, {0.f, 0.f, static_cast<float>(hsw), static_cast<float>(hsh)}, ToolEngine::SpriteUi::UILayer::Popup);
      }
    }
    if (settingsPanel && ed.showSettings && gSettingsFrame)
      addDock({gSettingsRect.x, gSettingsRect.y, gSettingsRect.w, gSettingsRect.h}, DK::Settings, pr::kSettingsHandle);
    if (assetsPanel && ed.showAssets) {   // Assets: idem; cobre o ponteiro por cima dos outros paineis
      const auto ar = assetsPanel->rect();
      addDock({ar.position.x, ar.position.y, ar.size.x, ar.size.y}, DK::Assets, pr::kAssetsHandle);
    }
    if (scenesPanel && ed.showScenes) {   // Scenes: a janela SpriteUI cobre o ponteiro por cima dos outros paineis
      const auto sr = scenesPanel->rect();
      addDock({sr.position.x, sr.position.y, sr.size.x, sr.size.y}, DK::Scenes, pr::kScenesHandle);
    }
    if (codingPanel && ed.showCoding && gCodingBody.h > 0.f) {   // Coding: corpo SpriteUI cobre o ponteiro por cima dos outros paineis
      addDock({gCodingBody.x, gCodingBody.y, gCodingBody.w, gCodingBody.h}, DK::Coding, pr::kCodingHandle);
    }
    if (narrativePanel && ed.showNarrative && narrativePanel->chrome().visible() && !narrativePanel->chrome().minimized()) {   // Narrative: moldura SpriteUI
      const auto nr = narrativePanel->chrome().frameRect();
      addDock({nr.position.x, nr.position.y, nr.size.x, nr.size.y}, DK::Narrative, pr::kNarrativeHandle);
    }
    // Janelas novas: moldura no roteador (um clique dentro dela nao chega as janelas de baixo).
    if (shaderGraphPanel && ed.showShaderGraph && shaderGraphPanel->chrome().visible() && !shaderGraphPanel->chrome().minimized()) {
      const auto r = shaderGraphPanel->chrome().frameRect();
      addDock({r.position.x, r.position.y, r.size.x, r.size.y}, DK::ShaderGraph, pr::kShaderGraphHandle);
    }
    if (fluidPanel && ed.showFluid && fluidPanel->chrome().visible() && !fluidPanel->chrome().minimized()) {
      const auto r = fluidPanel->chrome().frameRect();
      addDock({r.position.x, r.position.y, r.size.x, r.size.y}, DK::Fluid, pr::kFluidHandle);
    }
    if (sssPanel && ed.showSssCurve && sssPanel->chrome().visible() && !sssPanel->chrome().minimized()) {
      const auto r = sssPanel->chrome().frameRect();
      addDock({r.position.x, r.position.y, r.size.x, r.size.y}, DK::SssCurve, pr::kSssCurveHandle);
    }
    if (animGraphPanel && ed.showAnimGraph && animGraphPanel->chrome().visible() && !animGraphPanel->chrome().minimized()) {
      const auto r = animGraphPanel->chrome().frameRect();
      addDock({r.position.x, r.position.y, r.size.x, r.size.y}, DK::AnimGraph, pr::kAnimGraphHandle);
    }
    // Inspector, Console e Profiler tambem entram no roteador (antes recebiam tudo sem perguntar).
    // Mesh Editor e Sprite Editor (Q-216): tambem entram no roteador, como os outros paineis.
    if (meshPanel && dockShown(DK::MeshEditor, ed.showEditMesh)) addDock(dockFrame(DK::MeshEditor), DK::MeshEditor, editor::dock_host::idOf(DK::MeshEditor));
    if (spritePanel && dockShown(DK::SpriteEditor, ed.showSpriteEditor)) addDock(dockFrame(DK::SpriteEditor), DK::SpriteEditor, editor::dock_host::idOf(DK::SpriteEditor));
    if (inspPanel) addDock(dockFrame(DK::Inspector), DK::Inspector, pr::kInspectorHandle);
    if (consolePanel) addDock(dockFrame(DK::Console), DK::Console, editor::dock_host::idOf(DK::Console));
    if (profPanel) addDock(dockFrame(DK::Profiler), DK::Profiler, editor::dock_host::idOf(DK::Profiler));
    {   // Popups: o dono captura a tela inteira (clique fora fecha e nao chega a ninguem); modal vence qualquer popup.
      int pw = 0, ph = 0;
      SDL_GetWindowSize(window, &pw, &ph);
      const editor::panel_router::Area screen{0.f, 0.f, static_cast<float>(pw), static_cast<float>(ph)};
      if (inspPanel && inspPanel->popupOpen()) gPanelRouter.add(pr::kInspectorHandle, screen, ToolEngine::SpriteUi::UILayer::Popup);
      if (settingsPanel && settingsPanel->overlayOpen()) gPanelRouter.add(pr::kSettingsHandle, screen, ToolEngine::SpriteUi::UILayer::Popup);
      if (gModal && gModal->isOpen()) gPanelRouter.addModal(pr::kModalHandle, screen);
    }
    // Input Map, Export, Help e Test map: moldura padrao; cada uma cobre o ponteiro com o proprio id do dock.
    auto routeFramed = [&](editor::framed::Chrome* c, editor::dock_host::Kind k, bool open) {
      if (!c || !open || !c->visible() || c->minimized()) return;
      const auto fr = c->frameRect();
      gPanelRouter.add(editor::dock_host::idOf(k), {fr.position.x, fr.position.y, fr.size.x, fr.size.y}, ToolEngine::SpriteUi::UILayer::Docked);
    };
    routeFramed(inputPanel ? &inputPanel->chrome() : nullptr, editor::dock_host::Kind::InputMap, ed.showInputMap);
    routeFramed(exportPanel ? &exportPanel->chrome() : nullptr, editor::dock_host::Kind::Export, ed.showExport);
    routeFramed(testMapPanel ? &testMapPanel->chrome() : nullptr, editor::dock_host::Kind::TestMap, editor::testMapState().open);
    routeFramed(nodePanel ? &nodePanel->chrome() : nullptr, editor::dock_host::Kind::Node, ed.showNode);
    routeFramed(mcpPanel ? &mcpPanel->chrome() : nullptr, editor::dock_host::Kind::McpServer, ed.showMcpServer);
    routeFramed(helpPanel ? &helpPanel->chrome() : nullptr, editor::dock_host::Kind::Help, editor::helpState().open);
    if (scriptPlayer) {
      static auto lastStart = std::chrono::steady_clock::now();
      const auto now = std::chrono::steady_clock::now();
      const double ms = std::chrono::duration<double, std::milli>(now - lastStart).count();
      lastStart = now;
      std::fprintf(stderr, "script: quadro %d %.1f ms\n", frame, ms);
      scriptPlayer->pump(frame, SDL_GetWindowID(window));
    }
    SDL_Event e;
    editor::ZoneTimer zone(ed.prof, editor::Zone::Events);
    int nEvents = 0;
    spriteUiDiagnostics.beginFrame();
    // Guarda do botao: se o editor ainda ve o botao esquerdo preso mas o SDL diz que ele foi solto (o BUTTON_UP se
    // perdeu), empurra a soltura sintetica para a fila. Assim nenhum arraste continua depois de soltar o mouse.
    SDL_PumpEvents();
    {
      float mx = 0.f, my = 0.f;
      const bool sdlLeft = (SDL_GetMouseState(&mx, &my) & SDL_BUTTON_LMASK) != 0;
      // Soltura real ainda na fila (SDL_PumpEvents ja atualizou o estado, o laco abaixo ainda nao leu o evento): nao sintetiza.
      const bool upQueued = SDL_HasEvent(SDL_EVENT_MOUSE_BUTTON_UP);
      if (editor::pointer_guard::releaseMissed(gPointerGuard, sdlLeft, scriptPlayer != nullptr, upQueued)) {
        SDL_Event up{};
        up.type = SDL_EVENT_MOUSE_BUTTON_UP;
        up.button.windowID = SDL_GetWindowID(window);
        up.button.button = SDL_BUTTON_LEFT;
        up.button.down = false;
        up.button.clicks = 1;
        up.button.x = mx;
        up.button.y = my;
        SDL_PushEvent(&up);
        editor::pointer_guard::observeLeft(gPointerGuard, false);
      }
    }
    while (SDL_PollEvent(&e)) {
      trailingAt = static_cast<double>(SDL_GetTicksNS()) * 1e-9 + 0.45;   // quadro extra depois da ultima atividade (prazos de 0,4 s)
      editor::frameInput().onEvent(e);   // entrada do quadro (SDL), para a Scene e o Game
      // Arraste de referencia (Assets/Hierarchy -> campo do Inspector): acompanha o ponteiro e, ao soltar, entrega ao campo.
      if (e.type == SDL_EVENT_MOUSE_MOTION) { editor::dragref::motion(e.motion.x, e.motion.y); if (editor::dragref::active()) ed.requestFrame(); }
      else if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) editor::dragref::clear();
      else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT) {
        const auto& dr = editor::dragref::st();
        if (dr.active && inspPanel && dockShown(editor::dock_host::Kind::Inspector, ed.showInspector) &&
            inspPanel->tryDrop(e.button.x, e.button.y, dr.type, dr.data)) { gInspDirty = true; ed.requestFrame(); }
        editor::dragref::clear();
      }
      if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) editor::pointer_guard::observeLeft(gPointerGuard, true);
      if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT) editor::pointer_guard::observeLeft(gPointerGuard, false);
      // Movimento do mouse sem botao (so passar por cima) nao conta como atividade: senao a cena nunca fica ociosa
      // e cada pixel de mouse refaz as duas vistas por 3 quadros. A interface continua redesenhando a cada quadro.
      // Q-206: clique/roda tomado so por um painel de interface nao acorda as vistas 3D (so mudanca de cena acorda:
      // undoTick/restoreState e troca de selecao chamam requestViews). O contador entra no destrutor, entao os
      // caminhos com `continue` (modal, menu, popups) e os eventos de teclado continuam acordando como antes.
      const bool hoverOnly = e.type == SDL_EVENT_MOUSE_MOTION && e.motion.state == 0 && !ed.freeFly;
      struct WakeOnExit {
        int& n;
        bool pending;
        ~WakeOnExit() { if (pending) ++n; }
      } wake{nEvents, !hoverOnly};
      const bool clickOrWheel = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_MOUSE_WHEEL;
      // Dono do clique: popup aberto (menu, lista, contexto, seletor de cor, modal) quando o ponteiro chega. O clique
      // que so fecha o popup tambem e dele; a Scene/Game so ve o gesto se nenhuma camada de cima o tomou.
      const bool inspPopupOpen = inspPanel && dockShown(editor::dock_host::Kind::Inspector, ed.showInspector) && inspPanel->popupOpen();
      const bool setPopupOpen = settingsPanel && dockShown(editor::dock_host::Kind::Settings, ed.showSettings) && settingsPanel->overlayOpen();
      // Q-208: entrega unica. Cada painel so recebe ponteiro se o roteador manda (camada, popup, dono do clique);
      // o que nao recebe movimento ganha um ponto fora da tela para apagar o hover.
      const bool pointerEvt = isPointerEvent(e);
      const float ptrX = pointerEvt ? pointerX(e) : 0.f;
      const float ptrY = pointerEvt ? pointerY(e) : 0.f;
      const editor::panel_router::Phase ptrPhase = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? editor::panel_router::Phase::Down
                                                 : e.type == SDL_EVENT_MOUSE_BUTTON_UP ? editor::panel_router::Phase::Up
                                                 : e.type == SDL_EVENT_MOUSE_WHEEL ? editor::panel_router::Phase::Wheel
                                                                                   : editor::panel_router::Phase::Move;
      // Id do ponteiro do evento: mouse = 0, dedo SDL = fingerID + 1 (Q-215 constroi a entrega multitouch em cima disso).
      const editor::panel_router::PointerId ptrId = (e.type >= SDL_EVENT_FINGER_DOWN && e.type <= SDL_EVENT_FINGER_CANCELED) ? static_cast<editor::panel_router::PointerId>(e.tfinger.fingerID) + 1u : editor::panel_router::kMousePointer;
      struct PressEnd { bool up; editor::panel_router::PointerId id; ~PressEnd() { if (up) gPanelRouter.endPress(id); } } pressEnd{e.type == SDL_EVENT_MOUSE_BUTTON_UP, ptrId};
      SDL_Event offEvt = e;   // movimento fora da tela: apaga o hover do painel sem clicar em nada
      if (offEvt.type == SDL_EVENT_MOUSE_MOTION) { offEvt.motion.x = offEvt.motion.y = -1.0e6f; }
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
      // Popup aberto: so o dono recebe; os outros painéis perdem o hover (ponto fora da tela).
      const auto hoverOffOthers = [&](ToolEngine::SpriteUi::UIHandle owner) {
        if (e.type != SDL_EVENT_MOUSE_MOTION) return;
        namespace pr2 = editor::panel_router;
        using DKi = editor::dock_host::Kind;
        if (owner != pr2::kHierarchyHandle && hierPanel) (void)hierPanel->handleEvent(offEvt);
        if (owner != pr2::kInspectorHandle && inspPanel) (void)inspPanel->handleEvent(offEvt);
        if (owner != pr2::kSettingsHandle && settingsPanel) (void)settingsPanel->handleEvent(offEvt);
        if (owner != pr2::kScenesHandle && scenesPanel) (void)scenesPanel->handleEvent(offEvt, true);
        if (owner != pr2::kAssetsHandle && assetsPanel) (void)assetsPanel->handleEvent(offEvt, true);
        if (owner != pr2::kCodingHandle && codingPanel) (void)codingPanel->handleEvent(offEvt);
        if (consolePanel) (void)consolePanel->handleEvent(offEvt, true);
        if (profPanel) (void)profPanel->handleEvent(offEvt, true);
        (void)sizeof(DKi);
      };
      const bool popupOnArrival = pointerEvt &&
          ((gModal && gModal->isOpen()) || (menuPanel && menuPanel->popupOpen()) ||
           (hierPanel && hierPanel->hasOpenMenu()) || inspPopupOpen || setPopupOpen);
      const auto trackPointer = [&](bool uiOwns) {   // true: a vista pode receber este evento de ponteiro
        const int btn = (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) ? e.button.button : 0;
        const editor::press_owner::Phase ph = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? editor::press_owner::Phase::Down
                                            : e.type == SDL_EVENT_MOUSE_BUTTON_UP ? editor::press_owner::Phase::Up
                                            : e.type == SDL_EVENT_MOUSE_WHEEL ? editor::press_owner::Phase::Wheel
                                                                              : editor::press_owner::Phase::Move;
        return gPressOwner.lowerMaySee(ph, btn, uiOwns);
      };
      // Popup modal (confirmar exclusao, nova cena, fechar engine) consome TUDO antes do menu/dock/paineis.
      if (gModal && gModal->isOpen() && gModal->handleEvent(e, window)) {
        if (e.type == SDL_EVENT_MOUSE_WHEEL) editor::frameInput().wheel -= e.wheel.y;
        if (isPointerEvent(e)) (void)trackPointer(true);
        hoverOffOthers(editor::panel_router::kModalHandle);
        ed.requestFrame();
        continue;
      }
      // Alt sobre a vista Scene e navegacao livre (fly), nao abre a barra de menus: nao entrega o Alt ao menu quando a vista esta sob o
      // ponteiro e nenhum menu suspenso esta aberto (com menu aberto, o Alt ainda o fecha). Evita o rastro de abrir um menu ao entrar no fly.
      const bool altForFly = (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) && (e.key.key == SDLK_LALT || e.key.key == SDLK_RALT)
                             && gScenePanel && gScenePanel->hovered() && menuPanel && !menuPanel->popupOpen();
      // Menu principal PRIMEIRO: qualquer clique/roda/tecla consumido pela barra ou por um menu suspenso aberto
      // (File, Edit, Window, Interface, Options) para aqui imediatamente — nunca vaza para o dock ou janelas abaixo.
      if (!altForFly && menuPanel && menuPanel->handleEvent(e)) {
        if (e.type == SDL_EVENT_MOUSE_WHEEL) editor::frameInput().wheel -= e.wheel.y;
        if (isPointerEvent(e)) (void)trackPointer(true);
        hoverOffOthers(editor::panel_router::kMenuBarHandle);
        ed.requestFrame();
        continue;
      }
      // Popup aberto (menu Create/contexto da Hierarchy, lista ou seletor de cor do Inspector/Settings): o dono captura o
      // ponteiro. Clique fora fecha o popup E e consumido: nao chega ao painel, a aba do dock nem a vista de baixo.
      {
        const bool hierMenuOpen = hierPanel && hierPanel->hasOpenMenu() && dockShown(editor::dock_host::Kind::Hierarchy, ed.showHierarchy);
        if (hierMenuOpen || (pointerEvt && (inspPopupOpen || setPopupOpen))) {
          namespace pr2 = editor::panel_router;
          const auto owner = hierMenuOpen ? pr2::kHierarchyHandle : inspPopupOpen ? pr2::kInspectorHandle : pr2::kSettingsHandle;
          const bool used = hierMenuOpen ? hierPanel->handleEvent(e) : inspPopupOpen ? inspPanel->handleEvent(e) : settingsPanel->handleEvent(e);
          if (owner == pr2::kInspectorHandle) gInspDirty = true;
          if (pointerEvt || used) {
            if (e.type == SDL_EVENT_MOUSE_WHEEL) editor::frameInput().wheel -= e.wheel.y;
            if (pointerEvt) (void)trackPointer(true);
            hoverOffOthers(owner);
            ed.requestFrame();
            continue;
          }
        }
      }
      // Docking em seguida: aba ou grip consumidos aqui nao chegam as janelas (o arraste e do host).
      const bool dockHandled = !playerMode && gDock && gDock->onEvent(e);
      [[maybe_unused]] const bool spriteUiHandled =
          spriteUiDiagnostics.handleEvent(e, ed.showSpriteUiDiagnostics);
      [[maybe_unused]] const bool profHandled = !dockHandled && profPanel && gateSimple(editor::dock_host::idOf(editor::dock_host::Kind::Profiler), [&](const SDL_Event& ev) { return profPanel->handleEvent(ev, dockShown(editor::dock_host::Kind::Profiler, ed.showProfiler)); });
      // Help, Test map, Input Map e Export: moldura padrao no dock. Q-208: mesma entrega unica dos outros paineis.
      using DockKind = editor::dock_host::Kind;
      const auto framedGate = [&](DockKind k, auto&& fn) { return !dockHandled && gateSimple(editor::dock_host::idOf(k), fn); };
      const bool helpHandled = helpPanel && framedGate(DockKind::Help, [&](const SDL_Event& ev) { return helpPanel->handleEvent(ev, window, editor::helpState().open); });   // janela Help SpriteUI
      editor::testmap::Action testMapAction = editor::testmap::Action::None;
      if (testMapPanel) (void)framedGate(DockKind::TestMap, [&](const SDL_Event& ev) {
        const auto a = testMapPanel->handleEvent(ev, editor::testMapState().open, editor::testMapState().side);
        if (&ev == &e) testMapAction = a;
        return a != editor::testmap::Action::None;
      });
      if (testMapAction == editor::testmap::Action::Generate) testMapGenerate = true;
      const bool inputHandled = inputPanel && framedGate(DockKind::InputMap, [&](const SDL_Event& ev) { return inputPanel->handleEvent(ev, ed); });   // Input Map (SpriteUI)
      editor::exportui::Action exportAction = editor::exportui::Action::None;
      if (exportPanel) (void)framedGate(DockKind::Export, [&](const SDL_Event& ev) {
        const auto a = exportPanel->handleEvent(ev, ed.showExport, ed.projSettings.exportPreset.platform);
        if (&ev == &e) exportAction = a;
        return a != editor::exportui::Action::None;
      });
      if (exportAction == editor::exportui::Action::Platform) ed.projSettings.save(ed.project);   // a escolha de plataforma vai para o projeto
      if (exportAction == editor::exportui::Action::Export) exportRequested = true;
      // Node: selecionar uma linha seleciona o objeto; "Exit isolation" limpa o isolamento.
      editor::nodeui::Result nodeResult{};
      if (nodePanel) (void)framedGate(DockKind::Node, [&](const SDL_Event& ev) {
        const auto r = nodePanel->handleEvent(ev, ed.showNode);
        if (&ev == &e) nodeResult = r;
        return r.kind != editor::nodeui::Result::Kind::None;
      });
      if (nodeResult.kind == editor::nodeui::Result::Kind::Select) { ed.selected = hierarchyEntity(nodeResult.key); ed.selectedUiElem = ed_::UiElemSel{}; }
      if (nodeResult.kind == editor::nodeui::Result::Kind::Exit) ed.isolatedRoot = tool::Entity{};
      if (nodeResult.kind != editor::nodeui::Result::Kind::None) ed.requestFrame();
      editor::mcp_panel::Action mcpAction = editor::mcp_panel::Action::None;
      if (mcpPanel) (void)framedGate(DockKind::McpServer, [&](const SDL_Event& ev) {
        const auto a = mcpPanel->handleEvent(ev, ed.showMcpServer);
        if (&ev == &e) mcpAction = a;
        return a != editor::mcp_panel::Action::None;
      });
      if (mcpAction == editor::mcp_panel::Action::ToggleServer) {
        editor::ConsoleHost& ch = editor::consoleHostOf(ed);
        if (ch.serverRunning()) {
          ch.stopServer();
          mcpPanel->setServerError({});
          tool::logInfo("Console server stopped");
        } else {
          std::string err;
          if (ch.startServer(err)) {
            mcpPanel->setServerError({});
            tool::logInfo("Console server: " + ch.pipeName() + " (session-<pid>.json under LOCALAPPDATA/ToolEngine/console)");
          } else {
            mcpPanel->setServerError(err);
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
      if (helpHandled || inputHandled || testMapAction != editor::testmap::Action::None || exportAction != editor::exportui::Action::None || mcpAction != editor::mcp_panel::Action::None) ed.requestFrame();
      [[maybe_unused]] const bool consoleHandled = !dockHandled && consolePanel && gateSimple(editor::dock_host::idOf(editor::dock_host::Kind::Console), [&](const SDL_Event& ev) { return consolePanel->handleEvent(ev, dockShown(editor::dock_host::Kind::Console, ed.showConsole)); });
      [[maybe_unused]] const bool hierHandled = !dockHandled && hierPanel && dockShown(editor::dock_host::Kind::Hierarchy, ed.showHierarchy) && gateSimple(editor::panel_router::kHierarchyHandle, [&](const SDL_Event& ev) { return hierPanel->handleEvent(ev); });
      // Teclas com Ctrl, Alt ou Gui (atalhos) nunca vao ao campo de texto da janela: o painel consome toda tecla com o
      // campo em foco, e o atalho precisa chegar aos outros paineis. Texto digitado (TEXT_INPUT) passa
      // sempre: sem campo em foco, o painel devolve false e o evento segue.
      const bool shortcutKey = e.type == SDL_EVENT_KEY_DOWN && (e.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) != 0;
      // Editor info (janela flutuante): recebe teclado e ponteiro enquanto esta aberta e ativa o campo clicado.
      [[maybe_unused]] const bool eiHandled = !dockHandled && editorInfoPanel && ed.showEditorInfo && editorInfoPanel->handleEvent(e, true);
      // Narrative vem antes dos outros: um clique em outra janela solta o teclado dele (releaseKeyboard).
      bool narHandled = false;
      if (!dockHandled && narrativePanel && dockShown(editor::dock_host::Kind::Narrative, ed.showNarrative)) {
        narHandled = gate(pr::kNarrativeHandle, [&](const SDL_Event& ev) { return !shortcutKey && narrativePanel->handleEvent(ev); }, [&] { narrativePanel->releaseKeyboard(); });
      }
      // Janelas novas: o clique fora da moldura solta o teclado; dentro, a janela recebe e consome o evento sem vazar para tras.
      bool newPanelHandled = false;
      if (!dockHandled && shaderGraphPanel && dockShown(editor::dock_host::Kind::ShaderGraph, ed.showShaderGraph)) {
        if (gate(pr::kShaderGraphHandle, [&](const SDL_Event& ev) { return !shortcutKey && shaderGraphPanel->handleEvent(ev); }, [&] { shaderGraphPanel->releaseKeyboard(); })) newPanelHandled = true;
      }
      if (!dockHandled && !newPanelHandled && fluidPanel && dockShown(editor::dock_host::Kind::Fluid, ed.showFluid)) {
        if (gate(pr::kFluidHandle, [&](const SDL_Event& ev) { return !shortcutKey && fluidPanel->handleEvent(ev); }, [&] { fluidPanel->releaseKeyboard(); })) newPanelHandled = true;
      }
      if (!dockHandled && !newPanelHandled && sssPanel && dockShown(editor::dock_host::Kind::SssCurve, ed.showSssCurve)) {
        if (sssPanel->isLocal() && ed.scene.world().alive(sssLocalTarget)) {
          if (auto* sl = ed.scene.world().get<ed_::SssLocalComp>(sssLocalTarget)) sssPanel->rebindLocal(&sl->curve);
        }
        if (gate(pr::kSssCurveHandle, [&](const SDL_Event& ev) { return !shortcutKey && sssPanel->handleEvent(ev); }, [&] { sssPanel->releaseKeyboard(); })) { newPanelHandled = true; ed.requestFrame(); }
      }
      if (!dockHandled && !newPanelHandled && animGraphPanel && dockShown(editor::dock_host::Kind::AnimGraph, ed.showAnimGraph)) {
        if (gate(pr::kAnimGraphHandle, [&](const SDL_Event& ev) { return !shortcutKey && animGraphPanel->handleEvent(ev); }, [&] { animGraphPanel->releaseKeyboard(); })) newPanelHandled = true;
      }
      if (newPanelHandled) ed.requestFrame();
      const bool inspHandled = !dockHandled && !hierHandled && !newPanelHandled && inspPanel && dockShown(editor::dock_host::Kind::Inspector, ed.showInspector) && gateSimple(editor::panel_router::kInspectorHandle, [&](const SDL_Event& ev) { return inspPanel->handleEvent(ev); });
      if (inspHandled) gInspDirty = true;   // clique/tecla/roda no Inspector: valor pode ter mudado por ponteiro (sem epoca)
      if (inspHandled && !ed.selectedMaterialPath.empty() && !ed.scene.world().alive(ed.selected) &&
          (e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_KEY_DOWN)) {
        std::string err;
        if (editor::material_asset::save(ed.project.root.string(), ed.selectedMaterialAsset, err)) {
          ed.materials.poll(ed.project.root.string());
        }
      }
      [[maybe_unused]] const bool setHandled = !dockHandled && !hierHandled && !newPanelHandled && !inspHandled && settingsPanel && dockShown(editor::dock_host::Kind::Settings, ed.showSettings) && gateSimple(editor::panel_router::kSettingsHandle, [&](const SDL_Event& ev) { return !shortcutKey && settingsPanel->handleEvent(ev); });
      [[maybe_unused]] const bool scrHandled = !dockHandled && !hierHandled && !newPanelHandled && gScriptPanel && gScriptPanel->handleEvent(e, ed);
      [[maybe_unused]] const bool codHandled = !dockHandled && !hierHandled && !newPanelHandled && codingPanel && dockShown(editor::dock_host::Kind::Coding, ed.showCoding) && gateSimple(editor::panel_router::kCodingHandle, [&](const SDL_Event& ev) { return codingPanel->handleEvent(ev); });
      [[maybe_unused]] const bool scnHandled = !dockHandled && !hierHandled && !newPanelHandled && scenesPanel && gateSimple(editor::panel_router::kScenesHandle, [&](const SDL_Event& ev) { return scenesPanel->handleEvent(ev, dockShown(editor::dock_host::Kind::Scenes, ed.showScenes)); });
      [[maybe_unused]] const bool asstHandled = !dockHandled && !hierHandled && !newPanelHandled && assetsPanel && gateSimple(editor::panel_router::kAssetsHandle, [&](const SDL_Event& ev) { return assetsPanel->handleEvent(ev, dockShown(editor::dock_host::Kind::Assets, ed.showAssets)); });
      const bool uiConsumedClick = hierHandled || inspHandled || setHandled || scrHandled || codHandled || scnHandled || asstHandled || consoleHandled || profHandled;
      if (e.type == SDL_EVENT_MOUSE_WHEEL && (dockHandled || newPanelHandled || narHandled || uiConsumedClick || helpHandled || inputHandled || eiHandled || mcpAction != editor::mcp_panel::Action::None)) {
        editor::frameInput().wheel -= e.wheel.y;
      }
      // Regra unica: o clique e de quem o tomou (aba, grip, janela, lista, menu) do pressionar ao soltar; a vista de baixo nao o ve.
      const bool uiOwnsPointer = dockHandled || newPanelHandled || uiConsumedClick || narHandled || helpHandled || inputHandled || eiHandled ||
                                 testMapAction != editor::testmap::Action::None || exportAction != editor::exportui::Action::None ||
                                 nodeResult.kind != editor::nodeui::Result::Kind::None || mcpAction != editor::mcp_panel::Action::None || popupOnArrival;
      const bool viewMaySee = pointerEvt ? trackPointer(uiOwnsPointer) : (!dockHandled && !newPanelHandled && !uiConsumedClick);
      // Q-206: o dono do clique (press owner) decide: pressionar/soltar/rolar que e da UI nao acorda as vistas.
      // Settings, Script e janelas novas (shader graph, fluido, sss) continuam acordando: mexem em dados que a vista mostra.
      if (clickOrWheel && !viewMaySee && !popupOnArrival && !setHandled && !scrHandled && !newPanelHandled) wake.pending = false;
      [[maybe_unused]] const bool sceneFrameHandled = viewMaySee && forwardViewEvent(e, dockShown(editor::dock_host::Kind::Scene, ed.showScene), dockShown(editor::dock_host::Kind::Game, ed.showGame));   // Scene e Jogo veem o evento; a moldura da Scene consome o clique

      if (ed.logKeys && (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP))
        tool::logInfo(std::string("[keys] ") + (e.type == SDL_EVENT_KEY_DOWN ? "down " : "up ") + SDL_GetKeyName(e.key.key) + (e.key.repeat ? " (repeat)" : "") + (SDL_TextInputActive(window) ? " [text field]" : ""));
      // Atalhos globais: so quando nenhum campo de texto esta digitando.
      if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && !SDL_TextInputActive(window)) {
        const bool ctrl = (e.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0, shift = (e.key.mod & SDL_KMOD_SHIFT) != 0;
        if (playerMode && e.key.key == SDLK_ESCAPE) quit = true;   // jogo exportado: Esc fecha
        if (!playerMode && ctrl && e.key.key == SDLK_S) ed.saveScene();
        if (ctrl && !shift && e.key.key == SDLK_Z) ed.undo();
        if (ctrl && (e.key.key == SDLK_Y || (shift && e.key.key == SDLK_Z))) ed.redo();
        if (e.key.key == SDLK_F1) editor::openHelp("start");   // ajuda geral (o topico por janela vem do "?" de cada moldura)
      }
      if (ed.logKeys && e.type == SDL_EVENT_TEXT_INPUT) tool::logInfo(std::string("[keys] text '") + (e.text.text ? e.text.text : "") + "'");
      if (e.type == SDL_EVENT_MOUSE_MOTION && ed.freeFly) { ed.mouseDX += e.motion.xrel; ed.mouseDY += e.motion.yrel; } // navegacao livre: mouse capturado
      if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED) editor::touchAssets();   // voltou de outro app: reconfere as listas (rede de seguranca do vigia)
      if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && e.window.windowID == SDL_GetWindowID(window))) {
        if (!headless && maxFrames <= 0 && !playerMode && gModal) {
          gModal->openConfirm("Fechar a ToolEngine?", "Deseja realmente sair do editor?", "Sair", "Cancelar",
                              [&quit] { quit = true; }, true);
          ed.requestFrame();
        } else {
          quit = true;
        }
      }
      if (e.type == SDL_EVENT_DROP_FILE && e.drop.data) {   // arrastar arquivos do sistema para a janela
        if (gSpritePanel && gSpritePanel->containsPoint(e.drop.x, e.drop.y)) ed.spriteAssignImport = true;   // solto no Sprite Editor: vira a imagem do sprite
        editor::queueImport(e.drop.data);
      }
    }
    {   // troca de selecao (Hierarchy, Scene, console) pede o contorno: acorda as vistas
      static tool::Entity lastSel{};
      if (!(lastSel == ed.selected)) { lastSel = ed.selected; ++nEvents; }
    }
    ed.idleFrames = nEvents > 0 ? 0 : ed.idleFrames + 1;
    zone.restart(editor::Zone::Update);
    ed.time = static_cast<double>(frameStart - t0) * 1e-9;   // inicio do quadro, em ns: em ms inteiros a animacao oscilava ate 1 ms por quadro
    ed.scene.setClock(ed.time);
    ed.scene.collectPool(ed.time);
    ed.uiTyping = SDL_TextInputActive(window);
    if (!ed.playing) ed.tickProgressiveTests();
    if (mcpConfirmActive && (!gModal || !gModal->isOpen())) {
      mcpConfirmActive = false;
      auto cancelCb = std::move(mcpConfirmCancel);
      mcpConfirmCancel = {};
      if (cancelCb) cancelCb();
    }
    { tool::CpuPassScope cs(ed.gpuDev.get(), "upd:console"); editor::consoleTick(ed); }   // fila do console: orbit, bench, export, canal externo e comandos do painel
    if (!consoleScript.empty() && editor::consoleScriptDone(ed)) quit = true;   // --console-script: acabou o roteiro
    { tool::CpuPassScope cs(ed.gpuDev.get(), "upd:play tick"); ed.tick(benchDt > 0.0 ? benchDt : frameClock.dt()); }
    zone.restart(editor::Zone::Present);
    ed.beginRenderStatsFrame();   // gpuDev->beginFrame() espera frameFence_ (gpuWait): mede em Present, fora do trabalho de CPU
    zone.restart(editor::Zone::Update);
    if (!ed.paused) {
      tool::CpuPassScope cs(ed.gpuDev.get(), "upd:particles"); 
      ed.updateFx(static_cast<float>(benchDt > 0.0 ? benchDt : frameClock.dt()));   // particulas v2 (no bench, passo fixo = reproduzivel)
    }
    { tool::CpuPassScope cs(ed.gpuDev.get(), "upd:imports"); editor::processImports(ed); tickNtbc(ed); }
    {   // arquivo criado/apagado/renomeado no projeto (fora do editor tambem): as listas de assets/cenas se refazem
      static editor::ProjectWatch projectWatch;
      if (projectWatch.poll(ed.project.root)) { editor::touchAssets(); ed.requestFrame(); }
    }
    {
      std::string nextProj;
      { std::lock_guard<std::mutex> lk(editor::gOpenProjectMutex); if (!editor::gPendingOpenProject.empty()) nextProj.swap(editor::gPendingOpenProject); }
      if (!nextProj.empty()) editor::switchProject(ed, nextProj);
    }
    { // navegacao livre (Alt): o mouse fica preso na janela (modo relativo) e a UI ignora o mouse ate sair
      if (ed.flyChanged) {
        ed.flyChanged = false; ed.mouseDX = ed.mouseDY = 0.f;
        SDL_SetWindowRelativeMouseMode(window, ed.freeFly);
      }
    }
    zone.stop();
    const auto panelsStart = editor::FrameProfiler::Clock::now();

    editor::FrameInput& frameIn = editor::frameInput();
    frameIn.refresh();
    frameIn.typing = SDL_TextInputActive(window);
    frameIn.dt = std::min(0.1f, static_cast<float>(frameClock.dt()));
    if (headless) editor::uianim::setEnabled(false);   // capturas e testes: valores instantaneos e reproduziveis
    editor::uianim::anim().beginFrame(frameIn.dt);
    if (frame < 3) editor::palette::fade().init = false;   // paleta lida das configuracoes na partida: sem fade inicial
    const bool themeFading = editor::palette::tickFade(frameIn.dt);
    const bool mouseHeld = frameIn.held[0];
    const bool deleteHeld = SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_DELETE] != 0;
    ed.undoTick(mouseHeld || deleteHeld || ed.freeFly); // fim de interacao = novo passo do historico
    ed.emDeferStaticBatch = !ed.playing && mouseHeld;
    if (ed.lib.pollTextures()) ed.requestViews();
    beginViewsFrame();
    const int gameViews = static_cast<int>(std::clamp<std::size_t>(ed.principalCameras().size(), 1, 2));   // Game dividido: uma vista por camera
    ed.active3dViews = playerMode ? gameViews : -1;
    if (playerMode) {
      drawGameWindow(ed, renderer, true);
    } else {
      const float barH = editor::ui_style::barHeight();   // barras de menu e de status (SpriteUI)
      const float menuH = menuSpriteOn ? barH : 0.f;
      const float statusH = statusSpriteOn ? barH : 0.f;
      if (gDock) {   // area do dock: entre a barra de menu e a de status
        int dockW = 0, dockH = 0;
        SDL_GetWindowSize(window, &dockW, &dockH);
        if (ed.resetLayout) gDock->resetDefault();   // Janela > Restaurar layout
        if (gDockSaveRequested) {
          gDockSaveRequested = false;
          tool::logInfo(gDock->save(kDockLayoutFile) ? std::string("Layout das janelas salvo") : std::string("Nao foi possivel salvar o layout"));
        }
        editor::window_frame::setFloatArea({0.f, menuH, static_cast<float>(dockW), static_cast<float>(dockH) - menuH - statusH});   // janela solta: dentro do dock
        gDock->beginFrame({{0.f, menuH}, {static_cast<float>(dockW), static_cast<float>(dockH) - menuH - statusH}}, dockW, dockH);
        gInspectorBody = framedBody(inspPanel ? &inspPanel->chrome() : nullptr, dockShown(editor::dock_host::Kind::Inspector, ed.showInspector), dockW, dockH, 340.f, 520.f);
        gSettingsBody = framedBody(settingsPanel ? &settingsPanel->chrome() : nullptr, dockShown(editor::dock_host::Kind::Settings, ed.showSettings), dockW, dockH, 460.f, 480.f);
        gCodingBody = framedBody(codingPanel ? &codingPanel->chrome() : nullptr, dockShown(editor::dock_host::Kind::Coding, ed.showCoding), dockW, dockH, 640.f, 420.f);
        // Geometria dos corpos SpriteUI (Inspector e Settings): corpo vazio (h <= 0) = janela escondida ou minimizada.
        gInspectorOrigin = gInspectorBody;
        gInspectorVisible = gInspectorBody;
        gInspectorFrame = gInspectorBody.h > 0.f;
        if (inspPanel && gInspectorFrame) {
          auto hooks = inspectorHooks(ed);
          hooks.editAnimGraph = [&] {
            if (const auto* an = ed.scene.world().get<ed_::AnimatorComp>(ed.selected)) { ed.animEditRequest = an->graph; ed.requestFrame(); }
          };
          hooks.editLocalSss = [&] {
            if (!sssPanel || !ed.scene.world().alive(ed.selected)) return;
            auto* sl = ed.scene.world().get<ed_::SssLocalComp>(ed.selected);
            if (!sl) {
              ed_::SssLocalComp init;
              init.curve = ed.sssCurve;
              init.curve.mode = 2;
              init.curve.enabled = true;
              ed.scene.world().add<ed_::SssLocalComp>(ed.selected, init);
              sl = ed.scene.world().get<ed_::SssLocalComp>(ed.selected);
            } else {
              sl->curve.mode = 2;
              sl->curve.enabled = true;
            }
            const auto* nm = ed.scene.world().get<ed_::Name>(ed.selected);
            sssLocalTarget = ed.selected;
            sssPanel->editLocal(&sl->curve, (nm && nm->text[0] != '\0') ? std::string(nm->text) : std::string("Object"));
            ed.showSssCurve = true;
            ed.requestFrame();
          };
          // Q-210a: contexto + controles so quando a assinatura muda ou um evento mexeu no Inspector. TOOL_INSPECTOR_CACHE=0 desliga.
          static editor::inspector_cache::RebuildGate inspGate;
          static double lastPlayInspBuild = -1e9;
          static tool::Entity lastPlayInspEnt{};
          static const bool cacheOn = [] { const char* v = std::getenv("TOOL_INSPECTOR_CACHE"); return !(v && v[0] == '0'); }();
          const bool cacheable = cacheOn && ed.scene.world().alive(ed.selected) && !ed.isEntityManager(ed.selected);
          const std::uint64_t sig = cacheable ? inspectorSignature(ed, gInspectorBody.w, inspPanel->scrollY()) : 0ull;
          const bool force = gInspDirty || inspPanel->popupOpen() || inspPanel->labelsChanged() || gPanelRouter.pressOwner(editor::panel_router::kMousePointer) == editor::panel_router::kInspectorHandle;
          const double nowSec = static_cast<double>(SDL_GetTicksNS()) * 1e-9;
          const bool playThrottleOk = (!ed.playing && !mouseHeld) || force || ed.selected != lastPlayInspEnt || (nowSec - lastPlayInspBuild >= 0.10);
          if (!cacheable || (inspGate.needsRebuild(sig, force) && playThrottleOk)) {
            tool::CpuPassScope prepCpu(ed.gpuDev.get(), "ui:InspPrepare");
            inspPanel->prepare(inspectorContext(ed), std::move(hooks), gInspectorBody.w);   // monta os controles do quadro
            // Assinatura depois de montar: o proprio contexto sobe as epocas (get mutavel), e e isso que vira a referencia.
            if (cacheable) inspGate.built(inspectorSignature(ed, gInspectorBody.w, inspPanel->scrollY()));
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
      // Visibilidade fixada uma vez: a contagem decide o zero-copy e tem de bater com o que e desenhado logo abaixo.
      const bool sceneVis = dockShown(editor::dock_host::Kind::Scene, ed.showScene);
      const bool gameVis = dockShown(editor::dock_host::Kind::Game, ed.showGame);
      const bool meshVis = dockShown(editor::dock_host::Kind::MeshEditor, ed.showEditMesh);
      // Aquecimento da Game: com ela escondida atras de outra aba, desenha alguns quadros dela logo depois de abrir a cena. Os alvos, as
      // malhas da grade e o primeiro uso de cada pipeline no driver (~180 ms somados) saem do caminho antes do Play.
      static unsigned warmScene = ~0u;
      static int warmApi = -1, warmWait = 0, warmLeft = 0;
      if (warmScene != ed.sceneLoads || warmApi != ed.apiActive) { warmScene = ed.sceneLoads; warmApi = ed.apiActive; warmWait = 6; warmLeft = 3; }   // Q-164: cedo, antes do 1o uso real (era 20)
      bool warmGame = false;
      if (gameVis || ed.playing || ed.apiActive == 0 || !ed.showGame || !gDock || bench || headless) warmLeft = gameVis ? 0 : warmLeft;
      else if (warmLeft > 0) {
        ed.requestFrame();   // ocioso, o laco dormiria antes de terminar
        if (warmWait > 0) --warmWait;
        else { --warmLeft; warmGame = true; }
      }
      // Com a Game aquecendo, a contagem inclui as vistas dela: cada vista fica com a propria copia e a Scene nao perde a imagem.
      ed.active3dViews = (sceneVis ? 1 : 0) + (gameVis || warmGame ? gameViews : 0) + (meshVis ? 1 : 0);
      // Politica de resolucao so conta Scene+Game visiveis (o aquecimento nao entra: nao muda o tamanho da Scene).
      ed.viewPolicyViews = (sceneVis ? 1 : 0) + (gameVis ? gameViews : 0);
      const bool benchNeedPixels = bench && (editor::devFlags().benchImgHash || !editor::devFlags().benchImgDump.empty());
      ed.needViewPixels = benchNeedPixels;
      ed.skipGpuReadback = bench && !benchNeedPixels;
      if (sceneVis) drawSceneWindow(ed, renderer);
      if (gameVis) drawGameWindow(ed, renderer, false);
      else if (warmGame && gGamePanel) {
        gGamePanel->setDock(gDock->model().contentRect(editor::dock_host::idOf(editor::dock_host::Kind::Game)));   // mesmo tamanho de quando a aba abrir
        drawGameWindow(ed, renderer, false);
        gGameFrame = false;   // so a imagem 3D: o painel segue escondido
      }
      if (meshVis) drawMeshWindow(ed, renderer);
      if (dockShown(editor::dock_host::Kind::SpriteEditor, ed.showSpriteEditor)) drawSpriteWindow(ed, renderer);
    }
    if (bench && benchRenderW > 0) {   // sem paineis ninguem pede a imagem: o benchmark renderiza uma vista Game por quadro
      const int benchFrameIdx = benchRenderFrame++;
      if (editor::devFlags().benchMoveOne) {   // um objeto anda a cada quadro: a cena muda, o resto fica parado
        static tool::Entity mover{};
        if (!ed.scene.world().alive(mover)) ed.scene.world().eachRead<ed_::MeshRenderer, ed_::Transform>([&](tool::Entity e, const ed_::MeshRenderer&, const ed_::Transform&) { if (!ed.scene.world().alive(mover)) mover = e; });
        if (ed_::Transform* mt = ed.scene.world().get<ed_::Transform>(mover)) mt->pos[1] = 0.5f * static_cast<float>(benchFrameIdx % 7);
      }
      tool::Camera bc{};
      tool::PostFx benchFx = ed.sceneInfo.render.post;
      std::uint64_t benchLayerMask = ~0ull;
      if (benchScene) {
        const auto pcams = ed.principalCameras();
        if (!pcams.empty()) {
          bc = ed.cameraFor(pcams[0]);
          if (const auto* cc = ed.scene.world().get<ed_::CameraComp>(pcams[0])) {
            benchLayerMask = cc->layerMask;
            benchFx = tool::combinePostFx(ed.sceneInfo.render.post, cc->post);
          }
        } else {
          bc = ed.sceneCamera();
        }
        if (benchOrbit) {
          const float dx = bc.eye.x - bc.target.x;
          const float dz = bc.eye.z - bc.target.z;
          const float ang = static_cast<float>(benchFrameIdx) * 0.5f * 3.14159265f / 180.f;
          const float c = std::cos(ang), s = std::sin(ang);
          bc.eye.x = bc.target.x + dx * c - dz * s;
          bc.eye.z = bc.target.z + dx * s + dz * c;
        }
      } else {
        bc = editor::benchCamera(benchCamK, benchFrameIdx, benchOrbit);
      }
      int bw = benchRenderW, bh = benchRenderH;
      if (benchResizeN > 0) { const int k = (benchRenderFrame - 1) % benchResizeN; bw = std::max(32, benchRenderW - k * 3); bh = std::max(18, benchRenderH - k * 2); }
      // FSR no benchmark: sem paineis o renderView recebia o tamanho final e nunca ampliava (a escala de render e o FSR eram ignorados).
      // Com FSR ligado renderiza na escala efetiva e amplia para bw x bh, como as vistas Scene/Game fazem.
      const float benchScale = ed.renderScaleNow();
      const bool benchFsr = ed.fsr1Usable() && benchScale < 1.f;
      const int brw = benchFsr ? std::max(64, static_cast<int>(static_cast<float>(bw) * benchScale)) : bw, brh = benchFsr ? std::max(36, static_cast<int>(static_cast<float>(bh) * benchScale)) : bh;
      ed.fsrOutW = benchFsr ? bw : 0; ed.fsrOutH = benchFsr ? bh : 0;
      const tool::u8* gameImg = ed.renderView(bc, brw, brh, false, editor::Zone::GameRender, &benchFx, 0, benchLayerMask);
      ed.fsrOutW = ed.fsrOutH = 0;
      // TOOL_BENCH_SYNC=1: espera a GPU acabar o quadro (leitura sincrona de um buffer pequeno) para o tempo incluir a GPU, nao so a CPU.
      const bool benchSyncGpu = editor::devFlags().benchSync;
      if (benchSyncGpu && ed.apiActive != 0) ed.gpu.benchSync();
      // TOOL_BENCH_IMGHASH=1: hash FNV-1a de cada imagem (Game e, com TOOL_BENCH_SCENEVIEW=1, tambem Scene com camera diferente)
      // acumulado nos quadros medidos, para provar "mesma imagem" entre variantes. Fora da medicao de tempo normal.
      const bool imgHash = editor::devFlags().benchImgHash, sceneToo = editor::devFlags().benchSceneView;
      // (a ordem importa: imgDump e dumpPpm vem logo abaixo, antes do uso)
      // TOOL_BENCH_IMGDUMP=<prefixo>: grava o ULTIMO quadro medido (Game e Scene) em <prefixo>_game.ppm / _scene.ppm para comparar pixels (cmp).
      const std::string imgDumpPrefix = editor::devFlags().benchImgDump;   // vazio = sem gravacao
      const char* imgDump = imgDumpPrefix.empty() ? nullptr : imgDumpPrefix.c_str();
      auto dumpPpm = [&](const std::string& path, const tool::u8* img) {
        if (FILE* f = std::fopen(path.c_str(), "wb")) {
          std::fprintf(f, "P6\n%d %d\n255\n", bw, bh);
          for (int y = 0; y < bh; ++y) for (int x = 0; x < bw; ++x) std::fwrite(img + (static_cast<std::size_t>(y) * bw + x) * 4, 1, 3, f);
          std::fclose(f);
        }
      };
      const bool lastMeasured = benchArmed && benchMs.size() + 1 == static_cast<std::size_t>(benchFrames);
      const bool prevMeasured = benchArmed && benchMs.size() + 2 == static_cast<std::size_t>(benchFrames);   // penultimo quadro (diagnostico)
      if (imgDump && prevMeasured && gameImg) dumpPpm(std::string(imgDump) + "_gameprev.ppm", gameImg);
      if (imgDump && lastMeasured && gameImg) dumpPpm(std::string(imgDump) + "_game.ppm", gameImg);
      if (imgHash || imgDump) {
        auto fnv = [](std::uint64_t h, const tool::u8* p, std::size_t n) { for (std::size_t k = 0; k < n; ++k) { h ^= p[k]; h *= 1099511628211ull; } return h; };
        if (gameImg && benchArmed) benchImgHashGame = fnv(benchImgHashGame, gameImg, static_cast<std::size_t>(bw) * static_cast<std::size_t>(bh) * 4);
        if (sceneToo) {
          tool::Camera sc = bc; sc.eye = {sc.eye.x * 0.7f + 5.f, sc.eye.y * 0.9f, sc.eye.z * 0.7f}; sc.farZ = bc.farZ;
          const tool::u8* sceneImg = ed.renderView(sc, bw, bh, false, editor::Zone::SceneRender, nullptr);
          if (imgDump && prevMeasured && sceneImg) dumpPpm(std::string(imgDump) + "_sceneprev.ppm", sceneImg);
          if (imgDump && lastMeasured && sceneImg) dumpPpm(std::string(imgDump) + "_scene.ppm", sceneImg);
          if (sceneImg && benchArmed) benchImgHashScene = fnv(benchImgHashScene, sceneImg, static_cast<std::size_t>(bw) * static_cast<std::size_t>(bh) * 4);
        }
      }
    }
    { // "Panels" = tempo dos paineis SEM as renderizacoes 3D (essas ja foram contadas nas suas proprias zonas)
      const float total = std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - panelsStart).count();
      const float inner = ed.prof.cur[static_cast<int>(editor::Zone::SceneRender)] + ed.prof.cur[static_cast<int>(editor::Zone::GameRender)] + ed.prof.cur[static_cast<int>(editor::Zone::PostFx)] + ed.prof.cur[static_cast<int>(editor::Zone::Sky)];
      ed.prof.add(editor::Zone::Hierarchy, std::max(0.f, total - inner));
    }
    if (themeFading || editor::palette::fade().t < 1.f) ed.requestFrame();   // anima so enquanto algo se move; assentou = volta a dormir
    zone.restart(editor::Zone::Ui);
    // Slider de texto da Hierarchy mudou: guarda a escala no Editor e marca para gravar ao soltar o mouse.
    if (hierPanel && hierPanel->textScale() != ed.hierarchyTextScale) { ed.hierarchyTextScale = hierPanel->textScale(); ed.settingsDirty = true; }
    if (codingPanel) {   // tamanhos do Coding (slider da lista e do codigo): mesma regra
      if (codingPanel->fontSize() != ed.codeFontSize) { ed.codeFontSize = codingPanel->fontSize(); ed.settingsDirty = true; }
      if (codingPanel->listFontSize() != ed.listFontSize) { ed.listFontSize = codingPanel->listFontSize(); ed.settingsDirty = true; }
    }
    const double nowSec = static_cast<double>(SDL_GetTicksNS()) * 1e-9;
    const bool settingsNeedSave = ed.themeDirty || ed.langDirty || ed.settingsDirty;
    if (!headless && !playerMode && settingsNeedSave) {
      if (mouseHeld || settingsSaveAt <= 0.0) settingsSaveAt = nowSec + 0.5;
      if (!mouseHeld && nowSec >= settingsSaveAt) {
        editor::saveSettings(ed);
        ed.themeDirty = ed.langDirty = ed.settingsDirty = false;
        settingsSaveAt = 0.0;
      }
    } else {
      settingsSaveAt = 0.0;
    }

    if (uiGpu) {   // UI no Diligent: comeca a gravar o quadro (o fundo e limpo no flush, junto com o desenho)
      int pw = 0, ph = 0, lw = 0, lh = 0;
      SDL_GetWindowSizeInPixels(window, &pw, &ph);
      SDL_GetWindowSize(window, &lw, &lh);
      uiGpu->beginFrame(pw, ph, lw, lh);
    } else {
      const auto bg = editor::palette::active().panel; SDL_SetRenderDrawColor(renderer, static_cast<Uint8>(bg.r * 255), static_cast<Uint8>(bg.g * 255), static_cast<Uint8>(bg.b * 255), 255);
      SDL_RenderClear(renderer);
    }
    // Duas passadas com Z-order estrito:
    //   Pass 0: janelas acopladas (docked) + barras de abas do dock (overlayDockedTabs).
    //   Pass 1: janelas flutuantes (SEMPRE acima de todas as janelas e abas acopladas).
    //   Por ultimo (fora do loop): barra de status, barra de menus + dropdowns, guias de arraste e tooltips.
    for (int pass = 0; pass < 2; ++pass) {
    const bool floatPass = pass == 1;
    auto onPass = [&](editor::dock_host::Kind k) { return (gDock && gDock->floating(editor::dock_host::idOf(k))) == floatPass; };
    { tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:views");   // tempo de CPU por painel: aparece em "passes" do perf.bench
    drawViewPanelsPass(ed, renderer, playerMode ? !floatPass : onPass(editor::dock_host::Kind::Game),
                       !playerMode && onPass(editor::dock_host::Kind::Scene)); }
    drawMeshPass(ed, renderer, onPass(editor::dock_host::Kind::MeshEditor));
    drawSpritePass(ed, renderer, onPass(editor::dock_host::Kind::SpriteEditor));
    if (profPanel && onPass(editor::dock_host::Kind::Profiler)) {   // Profiler: moldura SpriteUI com o botao Exportar
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Profiler");
      if (profPanel->consumeExportRequest()) profPanel->beginExport(nowSec);
      const bool profilerVisible = dockShown(editor::dock_host::Kind::Profiler, ed.showProfiler);
      if (profilerVisible || profPanel->exporting()) {
        if (profPanel->due(nowSec)) profPanel->refresh(nowSec, ed.prof, fillProfilerExtras(ed));   // so 4 vezes por segundo
        profPanel->tickExport(nowSec);
      }
      if (profilerVisible && !profPanel->draw(renderer, window)) {
        tool::logError(std::string("Profiler SpriteUI render failed: ") + SDL_GetError());
        ed.showProfiler = false;
      }
      if (profPanel->consumeClose()) ed.showProfiler = false;   // X da moldura
      if (profPanel->consumeHelp()) editor::openHelp("profiler");   // ? da moldura
    }
    if (hierPanel && onPass(editor::dock_host::Kind::Hierarchy)) {   // Hierarchy: janela SpriteUI com moldura propria
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Hierarchy");
      const bool shown = dockShown(editor::dock_host::Kind::Hierarchy, ed.showHierarchy);
      editor::hierarchy_panel::Requests requests;
      editor::hierarchy_panel::Source source = shown ? hierarchySource(ed) : editor::hierarchy_panel::Source{};
      if (!hierPanel->draw(renderer, window, shown, std::move(source), requests)) {   // move: a lista pode ter milhares de linhas
        tool::logError(std::string("Hierarchy SpriteUI render failed: ") + SDL_GetError());
        hierPanel.reset();
      }
      if (hierPanel && hierPanel->consumeClose()) ed.showHierarchy = false;   // X da moldura
      if (hierPanel && hierPanel->consumeHelp()) editor::openHelp("hierarchy");   // ? da moldura
      applyHierarchyRequests(ed, requests);
    }
    {
      std::string cppMsg;
      const int cr = ed.scriptHost.pollBackgroundBuild(&cppMsg);
      if (cr == 1) {
        ed.statusLine = cppMsg; tool::logInfo(cppMsg);
        if (ed.playing) ed.startScripts();   // hot-reload imediato durante o Play!
      } else if (cr < 0) {
        ed.statusLine = cppMsg; tool::logError(cppMsg);
      }
    }
    if (ed.apiActive != 0) {
      std::string shMsg;
      const int sr = ed.gpu.pollPbrHotReload(&shMsg);
      if (sr == 1) { ed.statusLine = shMsg; tool::logInfo(shMsg); }
      else if (sr < 0) { ed.statusLine = shMsg; tool::logError(shMsg); }
    }
    if (codingPanel && onPass(editor::dock_host::Kind::Coding)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Coding");
      const bool codingVisible = dockShown(editor::dock_host::Kind::Coding, ed.showCoding);
      if (codingVisible) {
        if (!codingPanel->chrome().draw(renderer, T("Coding"))) tool::logError(std::string("Coding frame render failed: ") + SDL_GetError());
        if (codingPanel->chrome().consumeClose()) ed.showCoding = false;
        if (codingPanel->chrome().consumeHelp()) editor::openHelp("script");
        if (!codingPanel->drawBody(renderer, gCodingBody, ed.project.root)) {
          tool::logError(std::string("Coding render failed: ") + SDL_GetError());
        }
      } else if (codingPanel->chrome().visible()) {
        codingPanel->chrome().hide();
      }
    }
    if (assetsPanel && onPass(editor::dock_host::Kind::Assets) && dockShown(editor::dock_host::Kind::Assets, ed.showAssets)) {   // Assets: janela SpriteUI flutuante (lista, grade, acoes e texto)
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Assets");
      syncAssetsPanel(ed, *assetsPanel);
      {   // Miniaturas de material: orcamento por quadro e provedor que o painel consulta ao desenhar cada item
        auto& thumbs = materialThumbs();
        thumbs.beginFrame(static_cast<double>(SDL_GetTicks()) / 1000.0);
        const std::string projDir = ed.project.root.string();
        assetsPanel->view().setThumbProvider([&](const editor::assets_model::Item& it, float uv[4]) {
          if (it.kind == editor::AssetKind::Image) {   // Q-210c: imagem do disco, mesmo atlas e mesmo LRU
            const int islot = thumbs.getImage((ed.project.root / it.rel).string(), [&](int s, const std::uint8_t* px) {
              uiRenderer.uploadMaterialThumb(renderer, s, px);
            });
            if (islot < 0) return false;   // na fila do orcamento ou nao decodifica: icone generico (placeholder)
            editor::material_preview::slotUv(islot, uv);
            return true;
          }
          if (it.kind != editor::AssetKind::Text || it.rel.rfind("Materials/", 0) != 0) return false;   // so .json de Materials/
          const int slot = thumbs.get((ed.project.root / it.rel).string(), projDir, [&](int s, const std::uint8_t* px) {
            uiRenderer.uploadMaterialThumb(renderer, s, px);
          });
          if (slot < 0) return false;   // ainda nao gerada (orcamento do quadro) ou arquivo invalido: icone generico
          editor::material_preview::slotUv(slot, uv);
          return true;
        });
      }
      std::vector<editor::assetsui::View::Action> assetsActs;
      int winW = 0, winH = 0;
      SDL_GetWindowSize(window, &winW, &winH);
      if (!assetsPanel->draw(renderer, static_cast<float>(winW), static_cast<float>(winH), assetsActs)) {
        tool::logError(std::string("Assets SpriteUI render failed: ") + SDL_GetError());
        assetsPanel.reset();
        ed.showAssets = false;
      } else {
        applyAssetsActions(ed, *assetsPanel, assetsActs);
        if (materialThumbs().imagesPending()) ed.requestFrame();   // miniaturas de imagem na fila: continua no quadro seguinte
        if (!assetsActs.empty()) ed.requestFrame();   // garante repintura imediata ao clicar em Voltar / abrir pasta
        if (assetsPanel && tipLayer) {
          // Dicas do Assets: mesmo Tooltip global; so recebe o balao quem esta sob o ponteiro e nao coberto por outra janela.
          float amx = 0.f, amy = 0.f;
          SDL_GetMouseState(&amx, &amy);
          if (gPanelRouter.mayReceive(editor::panel_router::kAssetsHandle, amx, amy))
            for (const auto& t : assetsPanel->view().tips()) tipLayer->tip.target(t.x, t.y, t.w, t.h, t.text.c_str());
          // Idle rendering: enquanto o balao nao apareceu, pede quadros para contar o tempo parado.
          const auto ar = assetsPanel->rect();
          if (tipLayer->tip.stillSeconds() < editor::tooltip::kDelay && amx >= ar.position.x && amy >= ar.position.y &&
              amx < ar.position.x + ar.size.x && amy < ar.position.y + ar.size.y) ed.requestFrame();
        }
      }
    }
    if (scenesPanel && onPass(editor::dock_host::Kind::Scenes) && dockShown(editor::dock_host::Kind::Scenes, ed.showScenes)) {   // Scenes: janela SpriteUI flutuante
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Scenes");
      syncScenesPanel(ed, *scenesPanel);
      std::vector<editor::scenesui::View::Action> scenesActs;
      int winW = 0, winH = 0;
      SDL_GetWindowSize(window, &winW, &winH);
      if (!scenesPanel->draw(renderer, static_cast<float>(winW), static_cast<float>(winH), scenesActs)) {
        tool::logError(std::string("Scenes SpriteUI render failed: ") + SDL_GetError());
        scenesPanel.reset();
        gScenesPanel = nullptr;
        ed.showScenes = false;
      } else {
        applyScenesActions(ed, *scenesPanel, scenesActs);
        if (scenesPanel->needsFrame() || !scenesActs.empty()) ed.requestFrame();   // clique muda o modelo apos o desenho: mostra o resultado
      }
    }
    if (narrativePanel && onPass(editor::dock_host::Kind::Narrative)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Narrative");
      const bool shown = dockShown(editor::dock_host::Kind::Narrative, ed.showNarrative);
      if (shown) {
        int nw = 0, nh = 0;
        SDL_GetWindowSize(window, &nw, &nh);
        if (!narrativePanel->draw(renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Narrative render failed: ") + SDL_GetError());
        if (narrativePanel->chrome().consumeClose()) ed.showNarrative = false;
        if (narrativePanel->chrome().consumeHelp()) editor::openHelp("narrative");
      } else if (narrativePanel->chrome().visible()) {
        narrativePanel->chrome().hide();
      }
    }
    if (animGraphPanel && onPass(editor::dock_host::Kind::AnimGraph)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:AnimGraph");
      if (!ed.animEditRequest.empty()) {   // pedido do Inspector: le o .toolanim (ausente = grafo novo) e abre a janela
        std::string text;
        const bool exists = editor::readTextFile(ed.project.resolve(ed.animEditRequest), text);
        animGraphPanel->open(ed.animEditRequest, text, exists);
        ed.animEditRequest.clear();
        ed.showAnimGraph = true;
      }
      std::string saveRel, saveText;
      if (animGraphPanel->consumeSave(saveRel, saveText)) {
        const bool ok = editor::writeTextFile(ed.project.resolve(saveRel), saveText);
        if (ok) ed.dropAnimGraph(saveRel);   // o cache e o Play recarregam o arquivo novo
        animGraphPanel->setStatus(ok ? std::string(T("Saved ")) + saveRel : std::string(T("Could not write ")) + saveRel);
      }
      const bool shown = dockShown(editor::dock_host::Kind::AnimGraph, ed.showAnimGraph);
      if (shown) {
        int nw = 0, nh = 0;
        SDL_GetWindowSize(window, &nw, &nh);
        if (!animGraphPanel->draw(renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Animator Graph render failed: ") + SDL_GetError());
        if (animGraphPanel->chrome().consumeClose()) ed.showAnimGraph = false;
      } else if (animGraphPanel->chrome().visible()) {
        animGraphPanel->chrome().hide();
      }
    }
    if (shaderGraphPanel && onPass(editor::dock_host::Kind::ShaderGraph)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:ShaderGraph");
      if (!ed.shaderGraphEditRequest.empty()) {
        shaderGraphPanel->setBaseDir(ed.project.root.string());
        shaderGraphPanel->openFile(ed.shaderGraphEditRequest);
        ed.shaderGraphEditRequest.clear();
        ed.showShaderGraph = true;
        if (gDock) gDock->show(editor::dock_host::idOf(editor::dock_host::Kind::ShaderGraph));
      }
      const bool shown = dockShown(editor::dock_host::Kind::ShaderGraph, ed.showShaderGraph);
      if (shown) {
        int nw = 0, nh = 0;
        SDL_GetWindowSize(window, &nw, &nh);
        shaderGraphPanel->setBaseDir(ed.project.root.string());
        if (!shaderGraphPanel->draw(renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Shader Nodes render failed: ") + SDL_GetError());
        if (shaderGraphPanel->chrome().consumeClose()) ed.showShaderGraph = false;
        if (shaderGraphPanel->chrome().consumeHelp()) editor::openHelp("shadergraph");
      } else if (shaderGraphPanel->chrome().visible()) {
        shaderGraphPanel->releaseKeyboard();
        shaderGraphPanel->chrome().hide();
      }
    }
    if (fluidPanel && onPass(editor::dock_host::Kind::Fluid)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Fluid");
      const bool shown = dockShown(editor::dock_host::Kind::Fluid, ed.showFluid);
      static Uint64 fluidLast = SDL_GetTicksNS();
      const Uint64 fluidNow = SDL_GetTicksNS();
      if (shown) {
        fluidPanel->tick(static_cast<float>(std::min<double>(0.05, static_cast<double>(fluidNow - fluidLast) * 1e-9)));
        if (fluidPanel->running()) ed.requestFrame();
        int nw = 0, nh = 0;
        SDL_GetWindowSize(window, &nw, &nh);
        if (!fluidPanel->draw(renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Fluid render failed: ") + SDL_GetError());
        if (fluidPanel->chrome().consumeClose()) ed.showFluid = false;
        if (fluidPanel->chrome().consumeHelp()) editor::openHelp("fluid");
      } else if (fluidPanel->chrome().visible()) {
        fluidPanel->chrome().hide();
      }
      fluidLast = fluidNow;
    }
    if (sssPanel && onPass(editor::dock_host::Kind::SssCurve)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:SssCurve");
      if (sssPanel->isLocal() && !ed.scene.world().alive(sssLocalTarget)) {
        sssPanel->editWorld();
        sssLocalTarget = tool::Entity{};
      }
      const bool shown = dockShown(editor::dock_host::Kind::SssCurve, ed.showSssCurve);
      if (shown) {
        int nw = 0, nh = 0;
        SDL_GetWindowSize(window, &nw, &nh);
        if (!sssPanel->draw(renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Subsurface render failed: ") + SDL_GetError());
        if (sssPanel->chrome().consumeClose()) ed.showSssCurve = false;
        if (sssPanel->chrome().consumeHelp()) editor::openHelp("sss");
      } else if (sssPanel->chrome().visible()) {
        sssPanel->chrome().hide();
      }
    }
    if (helpPanel && onPass(editor::dock_host::Kind::Help)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Help");
      editor::HelpState& help = editor::helpState();
      if (!help.pending.empty()) {
        helpPanel->openTopic(help.pending);
        help.pending.clear();
      }
      const bool shown = dockShown(editor::dock_host::Kind::Help, help.open);
      if (shown) {
        if (!helpPanel->draw(renderer, window, true, editor::helpLanguage())) {
          tool::logError(std::string("Help SpriteUI render failed: ") + SDL_GetError());
          helpPanel.reset();
        } else {
          if (helpPanel->chrome().consumeClose()) help.open = false;
          if (helpPanel->chrome().consumeHelp()) helpPanel->openTopic("start");   // a propria Help: o "?" volta ao topico geral
        }
      } else if (helpPanel->chrome().visible()) {
        helpPanel->chrome().hide();
      }
    }
    if (testMapPanel && onPass(editor::dock_host::Kind::TestMap)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:TestMap");
      editor::TestMapState& testMap = editor::testMapState();
      const bool shown = dockShown(editor::dock_host::Kind::TestMap, testMap.open);
      if (shown) {
        if (!testMapPanel->draw(renderer, window, true, testMap.side, editor::I18n::get().code())) {
          tool::logError(std::string("Test map SpriteUI render failed: ") + SDL_GetError());
          testMapPanel.reset();
        } else {
          if (testMapPanel->chrome().consumeClose()) testMap.open = false;
          if (testMapPanel->chrome().consumeHelp()) editor::openHelp("start");
        }
      } else if (testMapPanel->chrome().visible()) {
        testMapPanel->chrome().hide();
      }
      if (testMapGenerate) {
        testMapGenerate = false;
        const int made = ed.generateChunkMap(testMap.side);
        tool::logInfo("Test map: " + std::to_string(made) + " chunks");
      }
    }
    if (editorInfoPanel && floatPass) {   // Editor info (SpriteUI): abre com o que esta salvo; Save e Close viram acoes do host
      if (ed.showEditorInfo && !editorInfoWasOpen) editorInfoPanel->open(ed.projSettings);
      editorInfoWasOpen = ed.showEditorInfo;
      if (ed.showEditorInfo) {
        std::vector<editor::infoui::View::Action> eiActs;
        int ew = 0, eh = 0;
        SDL_GetWindowSize(window, &ew, &eh);
        if (!editorInfoPanel->draw(renderer, static_cast<float>(ew), static_cast<float>(eh), eiActs)) tool::logError(std::string("Editor info SpriteUI render failed: ") + SDL_GetError());
        else applyEditorInfoActions(ed, *editorInfoPanel, eiActs);
      }
    }
    if (settingsPanel && onPass(editor::dock_host::Kind::Settings)) {   // moldura do Settings (SpriteUI)
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Settings");
      if (!settingsPanel->chrome().draw(renderer, T("Settings"))) tool::logError(std::string("Settings frame render failed: ") + SDL_GetError());
      if (settingsPanel->chrome().consumeClose()) ed.showSettings = false;
      if (settingsPanel->chrome().consumeHelp()) editor::openHelp("settings");
    }
    if (settingsPanel && onPass(editor::dock_host::Kind::Settings)) {   // Configuracoes: faixa de abas e conteudo da janela
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Settings");
      const bool shown = ed.showSettings && gSettingsFrame;
      editor::settings_changes::Requests requests;
      if (shown) applyPendingConfigPick(ed);   // arquivo escolhido em [Edit config] (dialogo em outra thread)
      const editor::settings_panel::Values values = shown ? settingsValues(ed, settingsPanel.get()) : editor::settings_panel::Values{};
      if (!settingsPanel->draw(renderer, gSettingsRect, shown, values, requests)) {
        tool::logError(std::string("Settings SpriteUI render failed: ") + SDL_GetError());
        settingsPanel.reset();
      } else if (settingsPanel->needsFrame()) {
        ed.requestFrame();   // Q-209: a largura dos rotulos mudou; mais um quadro assenta o layout
      }
      if (settingsPanel && tipLayer) {
        // Dicas do Settings: so recebe o balao quem esta sob o ponteiro e nao coberto por outra janela.
        float mx = 0.f, my = 0.f;
        SDL_GetMouseState(&mx, &my);
        if (shown) {
          if (settingsPanel->overlayOpen()) tipLayer->tip.suppress();
          if (gPanelRouter.mayReceive(editor::panel_router::kSettingsHandle, mx, my))
            for (const auto& t : settingsPanel->tips()) tipLayer->tip.target(t.x, t.y, t.w, t.h, t.text.c_str());
          // Idle rendering: sem eventos nao ha quadro novo; enquanto o balao ainda nao apareceu, pede quadros.
          if (tipLayer->tip.stillSeconds() < editor::tooltip::kDelay && settingsPanel->containsPoint(mx, my)) ed.requestFrame();
        }
      }
      SettingsEditorTarget target{ed};
      editor::settings_changes::ApplyChanges(target, requests);
    }
    // Inspector por cima das Configuracoes (ordem de desenho: quem desenha por ultimo fica na frente).
    if (inspPanel && onPass(editor::dock_host::Kind::Inspector)) {   // moldura do Inspector (SpriteUI): titulo, X, "?" e grip
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Inspector");
      if (!inspPanel->chrome().draw(renderer, T("Inspector"))) tool::logError(std::string("Inspector frame render failed: ") + SDL_GetError());
      if (inspPanel->chrome().consumeClose()) ed.showInspector = false;
      if (inspPanel->chrome().consumeHelp()) editor::openHelp("objects");
    }
    if (inspPanel && onPass(editor::dock_host::Kind::Inspector)) {   // Inspector: componentes do objeto, no bloco SpriteUI deste quadro
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Inspector");
      const bool shown = ed.showInspector && gInspectorFrame;
      if (!inspPanel->draw(renderer, gInspectorOrigin, gInspectorVisible, shown)) {
        tool::logError(std::string("Inspector SpriteUI render failed: ") + SDL_GetError());
        inspPanel.reset();
        gInspectorPanel = nullptr;
      } else if (tipLayer && shown) {
        // Dicas do Inspector: mesmo Tooltip do Settings (beginFrame no inicio do quadro, desenho no fim).
        // So recebe o balao quem esta sob o ponteiro e nao coberto por menu/Settings/Scenes; lista de escolha ou
        // seletor de cor abertos suprimem o balao (registerTips cuida disso).
        float imx = 0.f, imy = 0.f;
        SDL_GetMouseState(&imx, &imy);
        if (!gPanelRouter.coveredBySui(imx, imy)) inspPanel->registerTips(tipLayer->tip);
        // Idle rendering: sem eventos nao ha quadro novo; enquanto o balao nao apareceu, pede quadros.
        if (tipLayer->tip.stillSeconds() < editor::tooltip::kDelay &&
            imx >= gInspectorVisible.x && imy >= gInspectorVisible.y && imx < gInspectorVisible.x + gInspectorVisible.w &&
            imy < gInspectorVisible.y + gInspectorVisible.h) ed.requestFrame();
      }
    }
    if (consolePanel && onPass(editor::dock_host::Kind::Console)) {
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Console");
      const editor::console_panel::Source source{ed.console, ed.consoleSerial, tool::debug().count(tool::Severity::Error),
                                                 tool::debug().count(tool::Severity::Warning)};
      editor::console_panel::Requests requests;
      if (!consolePanel->draw(renderer, window, dockShown(editor::dock_host::Kind::Console, ed.showConsole), source, requests)) {
        tool::logError(std::string("Console SpriteUI render failed: ") + SDL_GetError());
        ed.showConsole = false;
      }
      if (requests.close) ed.showConsole = false;   // X da moldura SpriteUI
      if (!requests.help.empty()) editor::openHelp(requests.help);   // ? da moldura SpriteUI
      applyConsoleRequests(ed, requests);
    }
    if (inputPanel && onPass(editor::dock_host::Kind::InputMap)) {   // Input Map na moldura padrao
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:InputMap");
      if (!inputPanel->draw(renderer, window, ed, dockShown(editor::dock_host::Kind::InputMap, ed.showInputMap))) {
        tool::logError(std::string("Input map SpriteUI render failed: ") + SDL_GetError());
        inputPanel.reset();
      } else {
        if (inputPanel->chrome().consumeClose()) ed.showInputMap = false;
        if (inputPanel->chrome().consumeHelp()) editor::openHelp("inputmap");
      }
    }
    if (nodePanel && onPass(editor::dock_host::Kind::Node)) {   // Node na moldura padrao: fechar a janela encerra o isolamento
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Node");
      if (!ed.showNode) ed.isolatedRoot = tool::Entity{};
      if (!ed.scene.world().alive(ed.isolatedRoot)) ed.isolatedRoot = tool::Entity{};   // objeto apagado: sem isolamento
      if (!nodePanel->draw(renderer, window, dockShown(editor::dock_host::Kind::Node, ed.showNode), nodeSource(ed))) {
        tool::logError(std::string("Node SpriteUI render failed: ") + SDL_GetError());
        nodePanel.reset();
      } else {
        if (nodePanel->chrome().consumeClose()) { ed.showNode = false; ed.isolatedRoot = tool::Entity{}; }
        if (nodePanel->chrome().consumeHelp()) editor::openHelp("node");
      }
    }
    if (exportPanel && onPass(editor::dock_host::Kind::Export)) {   // Export game na moldura padrao: plataforma indisponivel volta para a primeira disponivel
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Export");
      auto& ex = ed.projSettings.exportPreset;
      if (!editor::platformAvailable(ex.platform)) {
        for (int i = 0; i < static_cast<int>(editor::kExportPlatforms.size()); ++i) if (editor::platformAvailable(i)) { ex.platform = i; break; }
      }
      if (!exportPanel->draw(renderer, window, dockShown(editor::dock_host::Kind::Export, ed.showExport), ex.platform, ed.projSettings.missingInfo(), editor::I18n::get().code())) {
        tool::logError(std::string("Export SpriteUI render failed: ") + SDL_GetError());
        exportPanel.reset();
      } else {
        if (exportRequested) exportPanel->setResult(editor::exportui::runExport(ed));
        if (exportPanel->chrome().consumeClose()) ed.showExport = false;
        if (exportPanel->chrome().consumeHelp()) editor::openHelp("export");
      }
    }
    if (mcpPanel && onPass(editor::dock_host::Kind::McpServer)) {   // MCP Server na moldura padrao
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:McpServer");
      editor::ConsoleHost& ch = editor::consoleHostOf(ed);
      editor::mcp_panel::State st;
      st.serverRunning = ch.serverRunning();
      st.pipeName = ch.serverRunning() ? ch.pipeName() : std::string();
      st.autoStart = ed.autoStartConsoleServer;
      st.readOnly = ed.mcpReadOnly;
      st.projectPath = ed.project.root.string();
      st.exePath = editor::mcp_panel::defaultExePath();
      st.language = editor::I18n::get().code();
      if (!mcpPanel->draw(renderer, window, dockShown(editor::dock_host::Kind::McpServer, ed.showMcpServer), st)) {
        tool::logError(std::string("MCP Server SpriteUI render failed: ") + SDL_GetError());
        mcpPanel.reset();
      } else {
        if (mcpPanel->chrome().consumeClose()) ed.showMcpServer = false;
        if (mcpPanel->chrome().consumeHelp()) editor::openHelp("start");
      }
    }
    // Fim da passada 0 (docked): desenha as faixas de abas acopladas ANTES das janelas flutuantes (pass 1).
    if (!floatPass && gDock && !playerMode) { tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:dock tabs"); gDock->overlayDockedTabs(renderer); }
    }
    exportRequested = false;
    if (gScriptPanel && !gScriptPanel->render(renderer, window, ed, SDL_GetTicks() / 1000.0)) tool::logError(std::string("Script render failed: ") + SDL_GetError());   // janela flutuante: por cima das docadas
    if (statusPanel) {   // barra de status na base
      int viewportW = 0, viewportH = 0;
      SDL_GetWindowSize(window, &viewportW, &viewportH);
      if (!statusPanel->draw(renderer, statusBarInfo(ed), [](const char* s) { return T(s); }, nowSec, static_cast<float>(viewportW), static_cast<float>(viewportH), editor::ui_style::barHeight())) {
        tool::logError(std::string("Status bar SpriteUI render failed: ") + SDL_GetError());
        statusPanel.reset();
      }
    }
    if (menuPanel) {   // barra de menus + menus suspensos: SEMPRE por cima de todas as janelas (acopladas e flutuantes)
      std::vector<editor::mainmenu::Request> menuRequests;
      menuPanel->setState(editor::menuStateOf(ed), [](const char* text) { return T(text); });
      if (!menuPanel->draw(renderer, window, editor::ui_style::barHeight(), menuRequests)) {
        tool::logError(std::string("Menu bar SpriteUI render failed: ") + SDL_GetError());
        menuPanel.reset();
      }
      if (!menuRequests.empty()) {
        editor::MenuActionHooks menuHooks;
        if (gModal) {
          menuHooks.openPrompt = [](SDL_Window* w, std::string title, std::string msg, std::string def,
                                    std::string ok, std::string cancel, std::function<void(const std::string&)> onOk) {
            if (gModal) gModal->openPrompt(w, std::move(title), std::move(msg), std::move(def), std::move(ok), std::move(cancel), std::move(onOk));
          };
          menuHooks.openConfirm = [](std::string title, std::string msg, std::string ok, std::string cancel,
                                     std::function<void()> onOk, bool danger) {
            if (gModal) gModal->openConfirm(std::move(title), std::move(msg), std::move(ok), std::move(cancel), std::move(onOk), danger);
          };
        }
        menuHooks.beginNewScene = [] { if (gScenesPanel) gScenesPanel->beginNew(); };
        menuHooks.requestSaveLayout = [] { gDockSaveRequested = true; };
        for (const editor::mainmenu::Request& request : menuRequests)
          editor::applyMenuRequest(ed, quit, window, !headless && maxFrames <= 0 && !playerMode, request, menuHooks);
      }
    }
    if (!headless && !playerMode && ed.showSpriteUiDiagnostics) {
      const auto stats = ed.prof.stats();
      if (!spriteUiDiagnostics.draw(
              renderer, window, ed.showSpriteUiDiagnostics, stats.fps,
              ed.prof.cur[static_cast<int>(editor::Zone::SceneRender)],
              ed.prof.cur[static_cast<int>(editor::Zone::PostFx)])) {
        tool::logError(std::string("SpriteUI diagnostics render failed: ") + SDL_GetError());
        ed.showSpriteUiDiagnostics = false;
      }
    }
    float mouseX = 0.f, mouseY = 0.f;
    SDL_GetMouseState(&mouseX, &mouseY);
    const bool textFieldHovered = SDL_GetMouseFocus() == window && (
        (hierPanel && ed.showHierarchy && hierPanel->wantsTextCursor(mouseX, mouseY)) ||
        (consolePanel && ed.showConsole && consolePanel->wantsTextCursor(mouseX, mouseY)) ||
        (inspPanel && ed.showInspector && gInspectorFrame && inspPanel->wantsTextCursor(mouseX, mouseY)) ||
        (codingPanel && ed.showCoding && codingPanel->wantsTextCursor(mouseX, mouseY)) ||
        (helpPanel && editor::helpState().open && helpPanel->wantsTextCursor(mouseX, mouseY)));
    if (textFieldHovered && spriteTextCursor) {
      if (SDL_GetCursor() != spriteTextCursor && !SDL_SetCursor(spriteTextCursor) && !cursorWarningLogged) {
        tool::logWarn(std::string("Could not activate text cursor: ") + SDL_GetError());
        cursorWarningLogged = true;
      }
    } else {
      SDL_Cursor* defaultCursor = SDL_GetDefaultCursor();
      if (SDL_GetCursor() != defaultCursor && !SDL_SetCursor(defaultCursor) && !cursorWarningLogged) {
        tool::logWarn(std::string("Could not restore default cursor: ") + SDL_GetError());
        cursorWarningLogged = true;
      }
    }
    if (tipLayer) {   // baloes de ajuda (Settings e Scenes) por cima de tudo
      int tw = 0, th = 0;
      SDL_GetWindowSize(window, &tw, &th);
      editor::tooltip::Tooltip* sceneTip = (scenesPanel && ed.showScenes) ? &scenesPanel->view().tooltip() : nullptr;   // so com a Scenes aberta (alvo antigo nao reaparece)
      if (!tipLayer->draw(renderer, static_cast<float>(tw), static_cast<float>(th), sceneTip)) tool::logError(std::string("Tooltip render failed: ") + SDL_GetError());
    }
    if (gDock && !playerMode) gDock->overlayDrag(renderer);   // guias de encaixe/arraste e destaque de bordas: por cima de tudo
    if (hierPanel && !playerMode) {   // menu Create do Hierarchy e submenus: acima de todas as janelas (nao cortados pela Scene)
      if (!hierPanel->drawMenus(renderer)) tool::logError(std::string("Hierarchy menu render failed: ") + SDL_GetError());
    }
    if (inspPanel && !playerMode) {   // listas suspensas e seletor de cor do Inspector: acima de todas as janelas
      if (!inspPanel->drawPopups(renderer)) tool::logError(std::string("Inspector popup render failed: ") + SDL_GetError());
    }
    if (gModal && gModal->isOpen()) {   // popup modal de confirmacao / nova cena: camada mais alta do editor
      int mw = 0, mh = 0;
      SDL_GetWindowSize(window, &mw, &mh);
      (void)gModal->draw(renderer, static_cast<float>(mw), static_cast<float>(mh));
    }
    if (editor::uianim::anim().busy()) ed.requestFrame();   // anima so enquanto algo se move (avaliado apos toda a UI + popups/menus desenharem)
    const bool wantShot = !screenshotPath.empty() && maxFrames > 0 && frame + 1 >= maxFrames;
    if (uiGpu) {   // UI no Diligent: um unico envio com a UI inteira; depois o Present da swapchain (dentro do endFrame do dispositivo)
      const auto bg = editor::palette::active().panel;
      const float cr = static_cast<float>(static_cast<Uint8>(bg.r * 255)) / 255.f, cg = static_cast<float>(static_cast<Uint8>(bg.g * 255)) / 255.f,
                  cb = static_cast<float>(static_cast<Uint8>(bg.b * 255)) / 255.f;
      { tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:flush (total)"); uiGpu->flush(cr, cg, cb); }
      if (wantShot) {   // captura: repete o quadro num alvo fora da tela, le de volta e grava o mesmo PPM do caminho SDL
        std::vector<tool::u8> px; tool::u32 sw = 0, sh = 0;
        if (uiGpu->captureOffscreen(cr, cg, cb, px, sw, sh)) {
          if (FILE* f = std::fopen(screenshotPath.c_str(), "wb")) {
            std::fprintf(f, "P6\n%u %u\n255\n", sw, sh);
            std::vector<unsigned char> row(static_cast<std::size_t>(sw) * 3);
            for (tool::u32 y = 0; y < sh; ++y) {
              for (tool::u32 x = 0; x < sw; ++x) for (int c = 0; c < 3; ++c) row[static_cast<std::size_t>(x) * 3 + static_cast<std::size_t>(c)] = px[(static_cast<std::size_t>(y) * sw + x) * 4 + static_cast<std::size_t>(c)];
              std::fwrite(row.data(), 1, row.size(), f);
            }
            std::fclose(f);
          }
        }
      }
      zone.restart(editor::Zone::Present);
      ed.endRenderStatsFrame();   // Flush + Present da swapchain do dispositivo
      uiGpu->endFrame();
      if (tool::passCpuLog().perFrame && ed.gpuDev) {   // spikes.log: em que parte do Present o quadro esperou
        const auto pt = ed.gpuDev->presentTimes();
        tool::passCpuLog().add("present:flush", pt.flush);
        tool::passCpuLog().add("present:swap", pt.swap);
        tool::passCpuLog().add("present:gpu wait", pt.gpuWait);
        if (ed.gpuDev->gpuTimersEnabled()) {   // ~2 quadros de atraso
          double sum = 0;
          for (const auto& z : ed.gpuDev->gpuZones()) { sum += z.second; tool::passCpuLog().frame.push_back({"gpu:" + z.first, z.second}); }
          tool::passCpuLog().frame.push_back({"gpu:passes", sum});
        }
      }
    } else {
      if (wantShot) {
        if (SDL_Surface* shot = SDL_RenderReadPixels(renderer, nullptr)) {
          if (SDL_Surface* rgb = SDL_ConvertSurface(shot, SDL_PIXELFORMAT_RGB24)) {
            if (FILE* f = std::fopen(screenshotPath.c_str(), "wb")) {
              std::fprintf(f, "P6\n%d %d\n255\n", rgb->w, rgb->h);
              const auto* base = static_cast<const unsigned char*>(rgb->pixels);
              for (int y = 0; y < rgb->h; ++y)
                std::fwrite(base + static_cast<std::size_t>(y) * static_cast<std::size_t>(rgb->pitch), 1,
                            static_cast<std::size_t>(rgb->w) * 3, f);
              std::fclose(f);
            }
            SDL_DestroySurface(rgb);
          }
          SDL_DestroySurface(shot);
        }
      }
      zone.restart(editor::Zone::Present);
      ed.endRenderStatsFrame();   // Flush + espera da GPU pertencem ao Present/GPU Wait, nao ao UI draw
      SDL_RenderPresent(renderer);
    }
    editor::frameInput().endFrame();   // bordas do quadro (pressed, clicked, roda) valem so aqui
    zone.stop();
    const auto gapEndT0 = editor::FrameProfiler::Clock::now(); const float gapEndW0 = ed.prof.waitMs;   // zona LoopGap: fim do quadro (avisos, limite de fps)
    tool::debug().endFrame();
    { static editor::PerfWarnings perfWarn; static unsigned seenLoads = 0;
      if (ed.sceneLoads != seenLoads) { seenLoads = ed.sceneLoads; perfWarn.quietFor(240); } // cena nova: compila shaders e cria pipelines
      tool::CpuPassScope cs(ed.gpuDev.get(), "perf warnings"); perfWarn.check(ed.prof); }   // avisos de recurso no Console (a cada 30 quadros)
    const bool wantTimer1ms = !osPerf.timer1ms && ed.fpsMode >= 1 && ed.fpsMode <= 3 && !headless;
    fpsTimer1ms.set(wantTimer1ms);
    static bool prevOverranCap = false;
    if (ed.fpsMode >= 1 && ed.fpsMode <= 3 && !headless) { // limite manual de FPS (30/60/120): espera o que sobrar do quadro
      static const Uint64 target[4] = {0, 1000000000ull / 30, 1000000000ull / 60, 1000000000ull / 120};
      const Uint64 capNs = target[ed.fpsMode];
      const Uint64 nowBeforeWait = SDL_GetTicksNS();
      const Uint64 activeNs = nowBeforeWait >= frameStart ? (nowBeforeWait - frameStart) : 0ull;
      if (activeNs > capNs) {
        prevOverranCap = true;
        fpsLimiter.reset();
      } else if (prevOverranCap) {
        // Quadro logo apos um overrun de GPU: pula o sono deste quadro para nao oscilar 8.33/26 ms no proximo Present/WaitForFrame.
        prevOverranCap = false;
        fpsLimiter.reset();
      } else {
        // Espera de precisao: com timeBeginPeriod(1) ativo, SDL_DelayNS acorda com ~1 ms em vez de ~15,6 ms; completa girando ate o prazo.
        const Uint64 deadlineNs = fpsLimiter.next(frameStart, nowBeforeWait, capNs);
        if (nowBeforeWait < deadlineNs) {
          const auto waitStart = editor::FrameProfiler::Clock::now();
          const bool has1msTimer = osPerf.timer1ms || fpsTimer1ms.active();
          const Uint64 coarseMargin = has1msTimer ? 2000000ull : 16000000ull;   // 2 ms com timer de 1 ms; sem ele, evita overshoot de 15,6 ms
          const Uint64 now0 = SDL_GetTicksNS();
          if (deadlineNs > now0 && deadlineNs - now0 > coarseMargin) SDL_DelayNS(deadlineNs - now0 - coarseMargin);
          while (SDL_GetTicksNS() < deadlineNs) { /* gira ate o prazo (poucos microssegundos) */ }
          ed.prof.addWait(std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - waitStart).count());
        }
      }
    } else {
      prevOverranCap = false;
      fpsLimiter.reset();
    }
    ed.prof.add(editor::Zone::LoopGap, std::max(0.f, std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - gapEndT0).count() - (ed.prof.waitMs - gapEndW0)));
    if (!gamepadStarted) { gamepadStarted = true; if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) tool::logWarn(std::string("SDL gamepad: ") + SDL_GetError()); }
    { // Q-197: tempo de parede dos 60 primeiros quadros depois da abertura (mostra o trabalho de GPU/CPU que cai nos primeiros quadros)
      static std::string firstFrames; static const auto tOpen = std::chrono::steady_clock::now();
      if (frame < 60) firstFrames += (frame ? " " : "") + std::to_string(static_cast<int>((SDL_GetTicksNS() - frameStart) / 1000000ull));
      if (frame == 59 || (maxFrames > 0 && frame + 1 >= maxFrames && frame < 59)) tool::logInfo("Startup: ms dos primeiros " + std::to_string(frame + 1) + " quadros: " + firstFrames + " (desde o laco: " + std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tOpen).count())) + " ms)");
    }
    ++frame; if (maxFrames > 0 && frame >= maxFrames) quit = true;
    if (bench && consoleScript.empty()) {   // com --console-script quem mede sao os comandos perf.*
      bool armed = false;
      ed.scene.world().each<editor::SpawnerComp>([&](tool::Entity, editor::SpawnerComp& s) { if (s.armed) armed = true; });
      if (armed) benchArmed = true;
      if ((voxelCount > 0 || terrainPlanes > 0 || cloudsCount > 0) && frame == 10) benchArmed = true;   // cenas diretas: mede a partir do 10o quadro
      if (instanceCount > 0 || crowdCount > 0) benchArmed = true;               // instancias/crowd criadas antes do laco: o aquecimento comeca ja
      if (benchScene && frame == 1) benchArmed = true;                          // --bench-scene: a cena ja esta montada, o aquecimento comeca no 1o quadro
      if (armed) {   // nascimento em andamento: conta quadros e tempo (fora da janela medida)
        if (benchSpawnFrames == 0) benchSpawnStartNs = frameStart;
        ++benchSpawnFrames; benchSpawnEndNs = SDL_GetTicksNS();
      }
      if (benchArmed && !armed && benchWarmupLeft > 0) --benchWarmupLeft;   // aquecimento: descartado
      else if (benchArmed && !armed) {   // nascimento e aquecimento terminaram: mede os proximos quadros (steady state)
        const auto& ps = ed.play.world.stats;
        if (benchMs.empty()) benchUpload0 = ed.gpu.batchCbUploads();
        if (ps.steps > 0) { if (!benchPhysHaveStart) { benchPhysStart = ps; benchPhysHaveStart = true; } benchPhysEnd = ps; }
        const double frameMs = static_cast<double>(SDL_GetTicksNS() - frameStart) / 1e6;
        const double cpuWorkMs = std::max(0.0, frameMs - static_cast<double>(ed.prof.waitMs) - static_cast<double>(ed.prof.cur[static_cast<int>(editor::Zone::Present)]));
        benchMs.push_back(frameMs);
        benchMinMs = std::min(benchMinMs, frameMs);
        benchCpuWorkSum += cpuWorkMs;
        benchCpuWorkMax = std::max(benchCpuWorkMax, cpuWorkMs);
        for (size_t z = 0; z < benchZoneMs.size(); ++z) benchZoneMs[z] += ed.prof.cur[z];
        if (ed.gpuDev && ed.gpuDev->gpuTimersEnabled()) {   // zonas de GPU (TOOL_GPU_TIMERS=1): ultimo valor resolvido (~2 quadros de atraso)
          for (const auto& z : ed.gpuDev->gpuZones()) { auto& acc = benchGpuZones[z.first]; acc.first += z.second; ++acc.second; }
        }
        benchPhys.integrate += ps.integrateMs; benchPhys.prepare += ps.prepareMs; benchPhys.broad += ps.broadphaseMs;
        benchPhys.narrow += ps.narrowphaseMs; benchPhys.solver += ps.solverMs; benchPhys.ccd += ps.ccdMs; benchPhys.finish += ps.finishMs;
        benchPhys.steps += ps.steps; benchPhys.awake += ps.awake; benchPhys.pairs += ps.pairs; benchPhys.contacts += ps.contacts;
        if (ps.hitStepLimit) ++benchPhys.stepLimitFrames;
        if (benchCsv) {
          std::fprintf(benchCsv, "%zu,%.3f", benchMs.size(), benchMs.back());
          for (size_t z = 0; z < benchZoneMs.size(); ++z) std::fprintf(benchCsv, ",%.3f", ed.prof.cur[z]);
          std::fprintf(benchCsv, ",%d,%d,%d,%d,%d\n", ps.steps, ps.awake, ps.pairs, ps.contacts, ps.colorsUsed);
        }
        if (benchMs.size() >= static_cast<size_t>(benchFrames)) {
          if (benchCsv) { std::fclose(benchCsv); benchCsv = nullptr; }
          BenchRun run;   // dados da janela medida; o relatorio e impresso em bench_report.hpp
          run.what = benchScene ? ("scene '" + ed.sceneInfo.name + "'")
                   : ecsCount > 0 ? std::to_string(ecsCount) + " spheres"
                   : instanceCount > 0 ? std::to_string(instancesMade) + " instances"
                   : crowdCount > 0 ? std::to_string(crowdCount) + " crowd proxies"
                   : terrainPlanes > 0 ? (std::to_string(terrainPlanes) + " terrain tiles (" + std::to_string(terrainTris) + " tris)")
                   : cloudsCount > 0 ? (std::to_string(cloudsCount) + " volumetric clouds")
                   : std::to_string(voxelCount) + " voxel chunks";
          run.ms = benchMs;
          run.zoneMs = benchZoneMs;
          run.gpuZones = benchGpuZones;
          run.phys = benchPhys;
          run.physStart = benchPhysStart;
          run.physEnd = benchPhysEnd;   // ultimo estado com passos dentro da janela medida
          run.spawnFrames = benchSpawnFrames; run.spawnStartNs = benchSpawnStartNs; run.spawnEndNs = benchSpawnEndNs;
          run.warmup = benchWarmup; run.dt = benchDt; run.frames = frame; run.uploadStart = benchUpload0;
          run.renderW = benchRenderW; run.renderH = benchRenderH; run.orbit = benchOrbit; run.fxBench = fxBench;
          run.minMs = benchMs.empty() ? 0.0 : benchMinMs;
          run.cpuWorkAvgMs = benchMs.empty() ? 0.0 : benchCpuWorkSum / static_cast<double>(benchMs.size());
          run.cpuWorkMaxMs = benchCpuWorkMax;
          run.gpuDrawCalls = ed.renderFrameStats.backendTotal().backendDrawCalls;
          run.sceneObjectsDrawn = ed.prof.counters.draws;
          run.ramMB = editor::processMemoryMB();
          ed.prof.sys.wait();
          const auto& sysSnap = ed.prof.sys.get();
          run.vramOk = sysSnap.vramOk;
          run.vramUsedMB = sysSnap.vramUsedMB;
          run.vramBudgetMB = sysSnap.vramBudgetMB;
          run.warnings = tool::debug().count(tool::Severity::Warning);
          run.errors = tool::debug().count(tool::Severity::Error);
          printBenchReport(run, ed);
          quit = true;
        }
      }
    }
  }
  tool::logInfo("Startup: laco terminou t=" + std::to_string(procMs()) + " ms");
  if (!headless && !playerMode) { ed.saveScene(); editor::saveSettings(ed); ed.themeDirty = ed.langDirty = ed.settingsDirty = false; } // ao sair, grava a cena e as configuracoes (nunca no jogo exportado)
  ed.stopPlay();
  tool::Logger::get().stopAsync();   // entrega o que falta ao console antes de soltar o sink
  drainLog();
  tool::Logger::get().setSink(nullptr);
  ed.sceneTex.destroy(); ed.gameTex[0].destroy(); ed.gameTex[1].destroy(); ed.meshTex.destroy();
  ed.shutdownGpu();
  SDL_SetCursor(SDL_GetDefaultCursor());
  fpsTimer1ms.set(false);
  editor::os_perf::release(osPerf);
  if (ed.consoleHost) ed.consoleHost->stopServer();   // fecha o pipe e apaga o arquivo de sessao
  profPanel.reset();
  menuPanel.reset();
  statusPanel.reset();
  helpPanel.reset();
  testMapPanel.reset();
  if (spriteTextCursor) SDL_DestroyCursor(spriteTextCursor);
  uiRenderer.destroy();   // a textura do atlas e destruida antes do renderer SDL
  editor::view::ImageCache::get().clear();
  if (mainSdl) SDL_DestroyRenderer(mainSdl);
  if (dummyRenderer) SDL_DestroyRenderer(dummyRenderer);
  if (dummySurface) SDL_DestroySurface(dummySurface);
  SDL_DestroyWindow(window); SDL_Quit();
  std::printf("editor exited after %d frames (t=%lld ms)\n", frame, procMs());
  {
    const auto calls = editor::sui::SpriteUiDrawCalls();
    std::printf("SpriteUI: %llu SDL_RenderGeometry no total, %.1f por quadro\n", static_cast<unsigned long long>(calls),
                frame > 0 ? static_cast<double>(calls) / frame : 0.0);
  }
  return 0;
}
