// UI-CONTRATO: a interface do editor e toda SpriteUI. Regras e mapa em ui_contract.hpp.
// Janelas: Hierarchy, Inspector, Scene, Game, Assets, Scenes, Console, Profiler, Narrative Controller, Settings,
// Coding, Input Map, Export game e Help. Quem faz o quadro: o laco SDL deste arquivo (eventos, dock_host, paineis).
// O estado esta em editor_state.hpp; Assets/Scenes em assets_panel.hpp; componentes em components.hpp.
// Uso: tool_editor [--frames N] [--api vulkan|opengl|d3d12|d3d11] [--bench-frames N] [--bench-warmup N] [--bench-dt S] [--no-occlusion] [--lang pt-BR] [--tab N] [--play] [--screenshot-tab ...]
//   (N > 0 roda sem interacao e sai; usado nos testes automaticos)
#include "perf_warnings.hpp"
#include "dev_flags.hpp"
#include "bench_report.hpp"
#include "assets_panel.hpp"
#include "project_watch.hpp"
#include "drag_ref.hpp"
#include <cctype>
#include "editor_state.hpp"
#include "console_commands.hpp"   // consoleHostOf; via ecs_test.hpp: createInstanceScene, benchCamera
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
#include "boot_splash.hpp"
#include "device_recovery.hpp"
#include "recent_projects.hpp"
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
#include "present_window.hpp"
#include "script_hang_dialog.hpp"
#include "sdl_ui_renderer.hpp"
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
#include "ui_screenshot.hpp"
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
#include "editor_quit.hpp"
#include "editor_shortcuts.hpp"
editor::dock_host::Host* gDock = nullptr;   // dono: main (unique_ptr); docking das janelas SpriteUI
#include "editor_view_panels.hpp"
#include "editor_settings_controller.hpp"

// Sem isto, qualquer excecao nao tratada (ex.: falta de memoria com muitas esferas) fecha o editor sem aviso.
// O relatorio vai para stderr e para crash_report.txt, na pasta de trabalho.
static int runEditorMain(int argc, char** argv);

static const auto gProcT0 = std::chrono::steady_clock::now();   // Q-197: relogio da abertura (ms desde o inicio do processo)
static long long procMs() { return static_cast<long long>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - gProcT0).count()); }

// Janela de confirmacao do editor; vazia quando nao ha janela (headless e jogo exportado).
static editor::ConfirmFn modalConfirm() {
  if (!gModal) return {};
  return [](std::string title, std::string msg, std::string ok, std::string cancel, std::function<void()> onOk, bool danger) {
    if (gModal) gModal->openConfirm(std::move(title), std::move(msg), std::move(ok), std::move(cancel), std::move(onOk), danger);
  };
}

#include "editor_main_state.hpp"
#include "editor_main_boot.hpp"
#include "editor_main_panels.hpp"
#include "editor_main_events.hpp"
#include "editor_main_frame.hpp"

#if defined(__ANDROID__)
#include <SDL3/SDL_main.h>   // a tela em Java chama SDL_main, nao main
#include "android_log.hpp"
#endif
int main(int argc, char** argv) {
#if defined(__ANDROID__)
  editor::sendStdioToLogcat();
#endif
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
  editor::main_rt::MainRuntime rt;
  int exitCode = 0;
  if (!editor::main_rt::bootEditorMain(argc, argv, rt, exitCode)) return exitCode;
  editor::main_rt::createEditorMainPanels(argc, argv, rt);
  while (!rt.quit) {
    const auto gapTopT0 = editor::FrameProfiler::Clock::now();
    const float gapTopW0 = rt.ed.prof.waitMs;
    bool idled = false;
    editor::main_rt::waitForNextFrame(rt, idled);
    const Uint64 frameStart = editor::main_rt::beginMainFrame(rt, idled, gapTopT0, gapTopW0);
    editor::main_rt::routePanelAreasBeginFrame(rt);
    editor::main_rt::pumpPointerGuardAndScript(rt);
    SDL_Event e;
    editor::ZoneTimer zone(rt.ed.prof, editor::Zone::Events);
    int nEvents = 0;
    rt.spriteUiDiagnostics.beginFrame();
    while (SDL_PollEvent(&e)) editor::main_rt::dispatchEditorEvent(rt, e, nEvents);
    editor::main_rt::stepMainUpdate(rt, frameStart, zone, nEvents);
    editor::main_rt::renderEditorFrame(rt, frameStart, zone);
  }
  return editor::main_rt::shutdownEditorMain(rt);
}
