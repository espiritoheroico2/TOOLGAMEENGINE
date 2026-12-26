#pragma once

// Orquestracao das janelas de visualizacao e edicao grafica em SpriteUI:
//   - Dock host helpers (`dockShown`, `addDockWindow`, `beginViewsFrame`)
//   - Scene View (`scene_view_panel`, picking, gizmos, overlays, navegacao)
//   - Game View (`game_view_panel`, multi-camera / split, player mode)
//   - Mesh Editor (`mesh_editor_panel`, overlay, gizmo, slots, operacoes)
//   - Sprite Editor (`sprite_editor_panel`, slicing alfa, pintura, clipes/animacao)
//   - Passada unificada (`drawViewPanelsPass`) e encaminhamento de eventos (`forwardViewEvent`)
//
// Aqui so o que o main.cpp usa. A implementacao esta em editor_view_panels.cpp (passada, Game e estado),
// editor_view_scene.cpp, editor_view_mesh.cpp e editor_view_sprite.cpp.

#include "dock_host.hpp"
#include "editor_state.hpp"
#include "game_view_panel.hpp"
#include "mesh_editor_panel.hpp"
#include "scene_view_panel.hpp"
#include "sprite_editor_panel.hpp"
#include <SDL3/SDL.h>

#include <functional>
#include <optional>
#include <string>
#include <utility>

extern editor::dock_host::Host* gDock;   // definido no main.cpp

extern editor::scene_view_panel::ScenePanel* gScenePanel;   // dono: main (unique_ptr)
extern editor::game_view_panel::GamePanel* gGamePanel;
extern editor::mesh_editor_panel::MeshEditorPanel* gMeshPanel;   // dono: main (unique_ptr); Mesh Editor (escopo 3)
extern editor::sprite_editor_panel::SpriteEditorPanel* gSpritePanel;   // dono: main (unique_ptr); Sprite Editor (escopo 7)
extern bool gGameFrame;

// --- Dock host e ciclo de quadro das vistas -----------------------------------------------------------------

// Janela visivel: o host decide (aberta e aba ativa, ou flutuante). Sem host, vale a flag do Editor.
inline bool dockShown(editor::dock_host::Kind k, bool open) {
  return gDock ? gDock->visible(editor::dock_host::idOf(k), open) : open;
}

// Registra uma janela no host. `get` devolve o objeto com frameRect/gripRect/setDock/floatAt, ou nullptr.
template <class GetFn>
void addDockWindow(editor::dock_host::Host& host, editor::dock_host::Kind k, std::function<std::string()> title,
                   std::function<bool&()> flag, GetFn get) {
  editor::dock_host::Window w;
  w.id = editor::dock_host::idOf(k);
  w.title = std::move(title);
  w.open = [flag] { return flag(); };
  w.close = [flag] { flag() = false; };
  w.frame = [get]() -> std::optional<ToolEngine::SpriteUi::Rect> {
    auto* p = get();
    if (!p) return std::nullopt;
    return p->frameRect();
  };
  w.grip = [get]() { auto* p = get(); return p ? p->gripRect() : ToolEngine::SpriteUi::Rect{}; };
  w.setDock = [get](std::optional<ToolEngine::SpriteUi::Rect> d) { if (auto* p = get()) p->setDock(d); };
  w.floatAt = [get](ToolEngine::SpriteUi::Vec2 at) { if (auto* p = get()) p->floatAt(at); };
  // Janelas com moldura propria expoem frameState(); as demais (Scenes, Assets) nao redimensionam pela borda.
  w.frameState = [get]() -> editor::window_frame::Frame* {
    auto* p = get();
    if constexpr (requires { p->frameState(); }) {
      return p ? p->frameState() : nullptr;
    } else {
      return nullptr;
    }
  };
  host.add(std::move(w));
}

void beginViewsFrame();

// Na build SpriteUI, a janela so existe com o painel (a fonte carregou). Sem fonte, nada e desenhado.
void drawSceneWindow(editor::Editor& ed, SDL_Renderer* sdl);
void drawGameWindow(editor::Editor& ed, SDL_Renderer* sdl, bool player);
void drawMeshWindow(editor::Editor& ed, SDL_Renderer* sdl);
// Desenha o Mesh Editor na passada do dock em que ele esta (acoplado ou flutuante); fora dela, nao toca no painel.
void drawMeshPass(editor::Editor& ed, SDL_Renderer* sdl, bool onThisPass);
void drawSpriteWindow(editor::Editor& ed, SDL_Renderer* sdl);
// Desenha o Sprite Editor na passada do dock em que ele esta; fora dela, nao toca no painel.
void drawSpritePass(editor::Editor& ed, SDL_Renderer* sdl, bool onThisPass);
// Depois do RenderDrawData: os paineis desenham por cima e devolvem os pedidos do quadro. Sem quadro (janela
// fechada), o painel recebe Values vazio e so solta o estado.
// Desenha Scene e/ou Game somente na passada correta (pass 0 = acoplada no dock, pass 1 = flutuante por cima de tudo).
void drawViewPanelsPass(editor::Editor& ed, SDL_Renderer* sdl, bool drawGame, bool drawScene);
// Dedos na tela, so para o jogo. Devolve true se o evento era de dedo.
bool forwardTouch(editor::Editor& ed, const SDL_Event& e, SDL_Window* window, bool gameShown);
// Eventos: Scene e Jogo recebem o evento; devolve true se algum deles o tratou.
bool forwardViewEvent(const SDL_Event& e, bool sceneShown, bool gameShown);
