#pragma once

// Controlador da barra de menus principal e troca de projeto (SRP + DIP).
#include "assets_panel.hpp"
#include "editor_state.hpp"
#include "help_state.hpp"
#include "i18n.hpp"
#include "game_fullscreen.hpp"
#include "mainmenu_model.hpp"
#include "project_settings.hpp"
#include "scene_flow.hpp"

#include <SDL3/SDL.h>

#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <system_error>

namespace editor {

inline void openSettings(Editor& ed, int tab) { ed.showSettings = true; ed.settingsTab = tab; ed.focusSettings = 3; }

// Estado da barra de menus principal SpriteUI. Cada marca le um flag do Editor.
inline editor::mainmenu::MenuState menuStateOf(Editor& ed) {
  editor::mainmenu::MenuState s;
  s.playing = ed.playing;
  s.paused = ed.paused;
  s.fullscreenArmed = gameFullscreen().armed() || gameFullscreen().on();
  s.scene2D = ed.view.sceneView2D;
  s.canUndo = ed.undoStack.canUndo();
  s.canRedo = ed.undoStack.canRedo();
  s.hierarchy = ed.showHierarchy;
  s.inspector = ed.showInspector;
  s.console = ed.showConsole;
  s.profiler = ed.showProfiler;
  s.editMesh = ed.showEditMesh;
  s.spriteEditor = ed.showSpriteEditor;
  s.paintMesh = ed.showPaintMesh;
  s.scene = ed.showScene;
  s.game = ed.showGame;
  s.assets = ed.showAssets;
  s.scenes = ed.showScenes;
  s.coding = ed.showCoding;
  s.settings = ed.showSettings;
  s.narrative = ed.showNarrative;
  s.shaderGraph = ed.showShaderGraph;
  s.fluid = ed.showFluid;
  s.sssCurve = ed.showSssCurve;
  s.inputMap = ed.showInputMap;
  s.mcpServer = ed.showMcpServer;
  s.node = ed.showNode;
  s.spriteUiDiagnostics = ed.showSpriteUiDiagnostics;
  s.help = editor::helpState().open;
  s.lockInterface = ed.lockInterface;
  s.dockWithShift = ed.dockWithShift;
  s.logKeys = ed.logKeys;
  s.language = editor::I18n::get().code();
  return s;
}

// Janelas e opcoes que a barra liga e desliga. false se o pedido nao for uma delas.
inline bool toggleFromMenu(Editor& ed, editor::mainmenu::Command c) {
  using C = editor::mainmenu::Command;
  bool* flag = nullptr;
  switch (c) {
    case C::ToggleHierarchy: flag = &ed.showHierarchy; break;
    case C::ToggleInspector: flag = &ed.showInspector; break;
    case C::ToggleConsole: flag = &ed.showConsole; break;
    case C::ToggleProfiler: flag = &ed.showProfiler; break;
    case C::ToggleEditMesh: flag = &ed.showEditMesh; break;
    case C::ToggleSpriteEditor: flag = &ed.showSpriteEditor; break;
    case C::TogglePaintMesh: flag = &ed.showPaintMesh; break;
    case C::ToggleScene: flag = &ed.showScene; break;
    case C::ToggleGame: flag = &ed.showGame; break;
    case C::ToggleAssets: flag = &ed.showAssets; break;
    case C::ToggleScenes: flag = &ed.showScenes; break;
    case C::ToggleCoding: flag = &ed.showCoding; break;
    case C::ToggleSettings: flag = &ed.showSettings; break;
    case C::ToggleNarrative: flag = &ed.showNarrative; break;
    case C::ToggleShaderGraph: flag = &ed.showShaderGraph; break;
    case C::ToggleFluid: flag = &ed.showFluid; break;
    case C::ToggleSssCurve: flag = &ed.showSssCurve; break;
    case C::ToggleInputMap: flag = &ed.showInputMap; break;
    case C::ToggleMcpServer: flag = &ed.showMcpServer; break;
    case C::ToggleNode: flag = &ed.showNode; ed.isolatedRoot = tool::Entity{}; break;   // Window > Node abre/fecha sem isolamento
    case C::ToggleSpriteUiDiagnostics: flag = &ed.showSpriteUiDiagnostics; break;
    case C::ToggleHelp: flag = &editor::helpState().open; break;
    case C::ToggleLockInterface: flag = &ed.lockInterface; break;
    case C::ToggleDockWithShift: flag = &ed.dockWithShift; break;
    case C::ToggleLogKeys: flag = &ed.logKeys; break;
    default: return false;
  }
  *flag = !*flag;
  return true;
}

// Troca o projeto aberto pelo diretorio escolhido em File > Open project...
inline std::mutex gOpenProjectMutex;
inline std::string gPendingOpenProject;

inline void switchProject(Editor& ed, const std::string& folder) {
  if (folder.empty()) return;
  std::error_code ec;
  if (!std::filesystem::is_directory(folder, ec)) {
    ed.statusLine = "Invalid project folder: " + folder;
    return;
  }
  if (ed.playing) ed.stopPlay();
  if (!ed.sceneInfo.name.empty() && !ed.saveScene()) return;   // nao gravou: o projeto atual continua aberto
  ed.projSettings.save(ed.project);
  ed.project.root = std::filesystem::path(folder);
  // Os caminhos sao relativos: pintura do projeto antigo cairia numa imagem de mesmo nome do novo.
  ed.spritePaint = {};
  ed.spritePaintShelf = {};
  ed.spriteFreeImage.clear();
  ed.spriteFreeFile.clear();
  ed.sprites.clear();
  ed.project.ensure();
  ed.projSettings.load(ed.project);
  ed.showNarrative = ed.projSettings.enableNarrative;
  ed.lib.clear();
  ed.emReset();
  ed.refreshScenes();
  ed.openFirstScene({});   // sem salvar: a cena em memoria ainda e a do projeto antigo e iria parar dentro do novo
  ed.applyProjectModeDefaults();
  editor::touchAssets();
  ed.statusLine = "Project opened: " + ed.project.root.filename().string();
  ed.requestFrame();
}

// Janela de confirmacao do host: titulo, mensagem, confirmar, cancelar, acao, perigoso. Vazia = sem janela (headless).
using ConfirmFn = std::function<void(std::string, std::string, std::string, std::string, std::function<void()>, bool)>;

// Sair do editor (menu e X da janela): pergunta e cita as imagens com pintura nao salva.
inline void requestQuit(Editor& ed, bool& quit, const ConfirmFn& openConfirm) {
  if (!openConfirm) { quit = true; return; }
  const std::string lost = sprite_paint::unsavedNames(ed.spritePaint, ed.spritePaintShelf);
  openConfirm(T("Close ToolEngine?"), lost.empty() ? T("Do you want to leave the editor?") : T("Unsaved painting will be lost: ") + lost,
              T("Exit"), T("Cancel"), [&ed, &quit] { quit = true; ed.requestFrame(); }, true);
  ed.requestFrame();
}

// Troca para a pasta escolhida em Open project; com pintura nao salva, pergunta antes.
inline void openPendingProject(Editor& ed, const ConfirmFn& openConfirm) {
  std::string folder;
  { std::lock_guard<std::mutex> lk(gOpenProjectMutex); folder.swap(gPendingOpenProject); }
  if (folder.empty()) return;
  const std::string lost = sprite_paint::unsavedNames(ed.spritePaint, ed.spritePaintShelf);
  if (lost.empty() || !openConfirm) {
    if (!lost.empty()) tool::logWarn("Troca de projeto descartou pintura nao salva: " + lost);
    switchProject(ed, folder);
    return;
  }
  openConfirm(T("Switch project?"), T("Unsaved painting will be lost: ") + lost, T("Switch"), T("Cancel"),
              [&ed, folder] { switchProject(ed, folder); }, true);
  ed.requestFrame();
}

// Hooks para desacoplar o controlador de menu dos paineis/modais do host (DIP).
struct MenuActionHooks {
  std::function<void(SDL_Window*, std::string, std::string, std::string, std::string, std::string,
                     std::function<void(const std::string&)>)> openPrompt;
  ConfirmFn openConfirm;
  std::function<void()> beginNewScene;
  std::function<void()> requestSaveLayout;
};

// Executa o pedido de um item ou botao da barra de menus.
inline void applyMenuRequest(Editor& ed, bool& quit, SDL_Window* win, bool allowModal,
                             const editor::mainmenu::Request& req, const MenuActionHooks& hooks = {}) {
  using C = editor::mainmenu::Command;
  if (toggleFromMenu(ed, req.command)) return;
  switch (req.command) {
    case C::NewScene:
      if (allowModal && hooks.openPrompt) {
        hooks.openPrompt(win, T("New scene name"), T("Type the name of the new scene:"), T("NewScene"), T("Create"), T("Cancel"),
          [&ed](const std::string& rawName) {
            std::string name = rawName;
            while (!name.empty() && (name.front() == ' ' || name.front() == '\t')) name.erase(name.begin());
            while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) name.pop_back();
            if (name.empty()) { ed.statusLine = "The scene name is empty."; return; }
            if (ed.newScene(name, ed.projSettings.projectMode == editor::ProjectMode::Mode2D)) {   // projeto 2D: cena nova ja nasce 2D
              ed.refreshScenes();
              ed.statusLine = "Scene created: " + name;
            }
            ed.requestFrame();
          });
      } else {
        ed.showScenes = true;
        if (hooks.beginNewScene) hooks.beginNewScene();
      }
      break;
    case C::SaveScene: ed.saveScene(); break;
    case C::SaveProject: {
      const bool sceneOk = ed.saveScene();
      ed.projSettings.save(ed.project);
      ed.settingsDirty = true;
      if (sceneOk) {
        ed.statusLine = "Project saved.";
        tool::logInfo("Projeto salvo em " + ed.project.root.string());
      }
      break;
    }
    case C::OpenProject:
      SDL_ShowOpenFolderDialog([](void*, const char* const* folders, int) {
        if (folders && folders[0] && folders[0][0]) {
          std::lock_guard<std::mutex> lk(gOpenProjectMutex);
          gPendingOpenProject = folders[0];
        }
      }, nullptr, win, ed.project.root.string().c_str(), false);
      break;
    case C::ImportAsset: SDL_ShowOpenFileDialog([](void*, const char* const* files, int) { if (files) for (; *files; ++files) editor::queueImport(*files); }, nullptr, nullptr, nullptr, 0, nullptr, true); break;
    case C::NewNarrative: ed.narrative.newGraph(); break;
    case C::SaveNarrative: ed.narrative.save(); break;
    case C::Settings: openSettings(ed, req.tab); break;
    case C::EditorInfo: ed.showEditorInfo = true; break;
    case C::ExportGame: ed.showExport = true; break;
    case C::CloseProject: {
      // Fecha o projeto e volta a escolha de projeto (mesmo dialogo do Open project). Para o Play antes; salvar fica a cargo do usuario.
      if (ed.playing) ed.stopPlay();
      const std::string cur = ed.project.root.string();
      auto pick = [win, cur] {
        SDL_ShowOpenFolderDialog([](void*, const char* const* folders, int) {
          if (folders && folders[0] && folders[0][0]) { std::lock_guard<std::mutex> lk(gOpenProjectMutex); gPendingOpenProject = folders[0]; }
        }, nullptr, win, cur.c_str(), false);
      };
      if (allowModal && hooks.openConfirm)
        hooks.openConfirm(T("Close the project?"), T("Choose another project? Save first if you want to keep the changes."), T("Choose"), T("Cancel"), pick, false);
      else pick();
      break;
    }
    case C::Quit:
      requestQuit(ed, quit, allowModal ? hooks.openConfirm : ConfirmFn{});
      break;
    case C::Undo: ed.undo(); break;
    case C::Redo: ed.redo(); break;
    case C::ResetLayout: ed.resetLayout = true; break;
    case C::SaveLayout: if (hooks.requestSaveLayout) hooks.requestSaveLayout(); break;
    case C::Play: ed.startPlay(); break;
    case C::Stop: ed.stopPlay(); break;
    case C::Pause: ed.paused = !ed.paused; break;
    case C::Fullscreen: gameFullscreen().toggle(); ed.requestFrame(); break;
    case C::ToggleScene2D: if (scene_flow::home(ed)) ed.stopPlay(); ed.setSceneType2D(!ed.view.sceneView2D); ed.saveScene(); ed.requestFrame(); break;   // o botao 2D/3D troca o TIPO da cena e grava no arquivo
    default: break;
  }
}

} // namespace editor
