#pragma once

// Orquestracao das janelas de visualizacao e edicao grafica em SpriteUI:
//   - Dock host helpers (`dockShown`, `addDockWindow`, `beginViewsFrame`)
//   - Scene View (`scene_view_panel`, picking, gizmos, overlays, navegacao)
//   - Game View (`game_view_panel`, multi-camera / split, player mode)
//   - Mesh Editor (`mesh_editor_panel`, overlay, gizmo, slots, operacoes)
//   - Sprite Editor (`sprite_editor_panel`, slicing alfa, pintura, clipes/animacao)
//   - Passada unificada (`drawViewPanelsPass`) e encaminhamento de eventos (`forwardViewEvent`)
//
// Pre-condicao no host (`main.cpp`): `Editor`, `T`, `F`, `ed_`, `gDock`, `createSpriteImage`
// e `snapToContact` ja estao declarados antes deste include.

#include "canvas_division.hpp"
#include "canvas_regions.hpp"
#include "dock_host.hpp"
#include "editor_state.hpp"
#include "editor_hier.hpp"   // inverseAffine
#include "frame_input.hpp"
#include "game_view_panel.hpp"
#include "i18n.hpp"
#include "mesh_edit.hpp"
#include "mesh_editor_panel.hpp"
#include "mesh_visibility.hpp"
#include "scene_view_panel.hpp"
#include "sprite_editor_panel.hpp"
#include "view_overlays.hpp"
#include "viewport_tools.hpp"
#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// --- Aliases e estado compartilhado das vistas --------------------------------------------------------------

namespace scene_panel = editor::scene_view_panel;
namespace game_panel = editor::game_view_panel;
namespace vm = editor::scene_view_model;
namespace gm = editor::game_view_model;
namespace vo = editor::view_overlays;
using ImageFit = ToolEngine::SpriteUi::Elements::ImageFit;

inline editor::scene_view_panel::ScenePanel* gScenePanel = nullptr;   // dono: main (unique_ptr)
inline editor::game_view_panel::GamePanel* gGamePanel = nullptr;
inline bool gSceneFrame = false;   // a janela Scene foi desenhada neste quadro
inline bool gGameFrame = false;
inline editor::mesh_editor_panel::MeshEditorPanel* gMeshPanel = nullptr;   // dono: main (unique_ptr); Mesh Editor (escopo 3)
inline bool gMeshFrame = false;                                            // a janela Mesh Editor tem Values neste quadro
inline editor::sprite_editor_panel::SpriteEditorPanel* gSpritePanel = nullptr;   // dono: main (unique_ptr); Sprite Editor (escopo 7)
inline bool gSpriteFrame = false;                                          // a janela Sprite Editor tem Values neste quadro
inline editor::sprite_editor_panel::Values gSpriteValues;
inline editor::mesh_editor_panel::Values gMeshValues;

inline editor::sui::Box gSceneRect;   // area da janela (pixels da janela)
inline editor::sui::Box gGameRect;
inline scene_panel::Values gSceneValues;   // montado no quadro, desenhado em drawViewPanels
inline game_panel::Values gGameValues;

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

inline void beginViewsFrame() { gSceneFrame = gGameFrame = gMeshFrame = gSpriteFrame = false; }

// Entidade <-> id de 64 bits (o painel so guarda o id).
inline std::uint64_t packEntity(tool::Entity e) {
  return (static_cast<std::uint64_t>(e.index) << 32) | e.generation;
}

inline tool::Entity unpackEntity(std::uint64_t id) {
  return tool::Entity{static_cast<std::uint32_t>(id >> 32), static_cast<std::uint32_t>(id & 0xffffffffu)};
}

// --- Scene View ---------------------------------------------------------------------------------------------

inline scene_panel::Selection sceneSelection(Editor& ed) {
  scene_panel::Selection s;
  auto& w = ed.scene.world();
  if (!w.alive(ed.selected)) return s;
  const auto* t = w.get<ed_::Transform>(ed.selected);
  if (!t) return s;
  s.present = true;
  s.locked = w.has<ed_::Locked>(ed.selected);
  for (std::size_t i = 0; i < 3; ++i) {
    s.pos[i] = t->pos[i];
    s.rot[i] = t->rot[i];
    s.scale[i] = t->scale[i];
  }
  s.worldPos = ed.worldPos(ed.selected);
  s.world = ed.worldMat(ed.selected);
  const tool::Entity par = ed.parentOf(ed.selected);
  s.hasParent = w.alive(par);
  s.parentInv = s.hasParent ? editor::inverseAffine(ed.worldMat(par)) : tool::Mat4{};
  return s;
}

// Objeto sob o mouse: raio; sem acerto, o centro mais proximo (luzes, cameras, vazios). Mesma regra de antes.
inline tool::Entity pickSceneAt(Editor& ed, const tool::Camera& cam, editor::sui::Box img, vm::Pixel mp) {
  const editor::Px origin{img.x, img.y}, size{img.w, img.h}, at{mp.x, mp.y};
  tool::Entity hit = editor::pickByRay(ed, editor::rayFromScreen(cam, origin, size, at));
  if (ed.scene.world().alive(hit)) return hit;
  const vm::Projection proj = vm::Projection::make(cam, {img.x, img.y, img.w, img.h});
  float best = 28.f;
  ed.scene.world().eachEntity([&](tool::Entity e) {
    const auto* t = ed.scene.world().get<ed_::Transform>(e);
    if (!t) return;
    if (ed.hiddenByIsolation(e)) return;   // Node: fora do isolamento nao disputa o clique
    const auto* m = ed.scene.world().get<ed_::MeshRenderer>(e);
    if (m && m->shape == 2) return;   // o chao nao disputa o clique
    vm::Pixel sp{};
    if (!proj.point({t->pos[0], t->pos[1], t->pos[2]}, sp)) return;
    const float d = std::hypot(sp.x - mp.x, sp.y - mp.y);
    if (d < best) { best = d; hit = e; }
  });
  return hit;
}

// O que tem sob o mouse na Scene (botao direito): id, nome e marcas do objeto.
inline scene_panel::Probe sceneProbe(Editor& ed, const tool::Camera& cam, editor::sui::Box img, vm::Pixel p) {
  scene_panel::Probe r;
  const tool::Entity e = pickSceneAt(ed, cam, img, p);
  auto& w = ed.scene.world();
  if (!w.alive(e)) return r;
  r.found = true;
  r.id = packEntity(e);
  if (const auto* nm = w.get<ed_::Name>(e)) r.name = nm->text;
  r.locked = w.has<ed_::Locked>(e);
  r.hidden = w.has<ed_::Inactive>(e);
  return r;
}

// Regioes do canvas: recalcula a numeracao a partir de pontos e linhas (ver canvas_regions.hpp).
inline void canvas_regions_refresh(ed_::CanvasComp& c) {
  editor::canvas_regions::refresh(c.regions, c.divisions, c.divisionLines);
  // Cada elemento sabe a regiao onde esta (pelo centro): acompanha quando e movido.
  for (int i = 0; i < c.count && i < ed_::kMaxUi; ++i) {
    ed_::UiElem& it = c.items[i];
    it.region = editor::canvas_regions::regionOfBox(c.regions, it.x, it.y, it.w, it.h);
  }
}

// "Editar malha na cena" (definidos junto do Mesh Editor, mais abaixo): a Scene so os chama.
inline void buildSceneMeshValues(Editor& ed, const tool::Camera& cam, editor::sui::Box img, scene_panel::Values& v);
inline void applySceneMeshMode(Editor& ed, int mode);
inline void applyMeshRequests(Editor& ed, const editor::mesh_editor_panel::Requests& r);

// Monta os dados da Scene do quadro: flags, selecao, particulas (abaixo), grade, cortados e icones (acima).
inline void buildSceneValues(Editor& ed, const tool::Camera& cam, editor::sui::Box img, editor::sui::ViewImage tex, int tw, int th) {
  scene_panel::Values v;
  v.shown = true;
  v.cam = cam;
  v.texture = tex;
  v.texW = static_cast<float>(tw);
  v.texH = static_cast<float>(th);
  v.playing = ed.playing;
  v.paused = ed.paused;
  v.freeFly = ed.freeFly;
  v.ctrlDown = editor::frameInput().ctrl;
  v.showGrid = ed.showGridScene && !ed.sceneGameMode;
  v.showGizmos = ed.showGizmos && !ed.sceneGameMode;
  v.showCulled = ed.showCulled && !ed.sceneGameMode;
  v.showPostFx = ed.showPostInScene;
  v.gameMode = ed.sceneGameMode;
  v.showColliders = ed.sceneInfo.physics.drawColliders;   // botao "Ver collision shape" da barra flutuante
  v.gizmoMode = ed.gizmoMode;
  v.localSpace = ed.gizmoLocal;
  v.snapOn = ed.snapOn;
  v.snapStep = ed.snapStep;
  v.sel = sceneSelection(ed);
  v.canvasEdit = ed.canvasEdit;
  v.divisionAdd = ed.canvasDivisionAdd;
  v.selDivision = ed.selDivision;
  v.divisionLine = ed.divisionLineMode;
  v.dottedLine = ed.dottedLine;
  v.selLine = ed.selLine;
  v.lineFrom = ed.lineFrom;
  buildSceneMeshValues(ed, cam, img, v);
  // Canvas da UI de jogo: todos seguem para a janela (ela desenha os visiveis); o selecionado ganha destaque.
  ed.scene.world().each<ed_::CanvasComp>([&](tool::Entity e, ed_::CanvasComp& c) {
    scene_panel::Values::CanvasBox cb;
    cb.id = packEntity(e);
    cb.layout = c.layout;
    cb.ref = ed_::kDesignRef;
    cb.selected = ed.selected.index == e.index && ed.selected.generation == e.generation;
    cb.visible = c.showInScene && !ed.scene.world().has<ed_::Inactive>(e);   // "Mostrar na Scene" e o olho da hierarquia
    cb.locked = ed.scene.world().has<ed_::Locked>(e);                        // cadeado: sem mover nem editar
    cb.divisions = c.divisions;
    cb.divisionLines = c.divisionLines;
    canvas_regions_refresh(c);
    cb.regions = c.regions;
    v.canvases.push_back(cb);
    if (cb.selected) v.selCanvas = true;
  });
  vo::buildCanvasPreview(ed, img, v.above);   // previa dos elementos e do fundo do canvas, sobre a cena
  v.probe = [&ed, cam, img](vm::Pixel p) { return sceneProbe(ed, cam, img, p); };
  const vm::Projection proj = vm::Projection::make(cam, {img.x, img.y, img.w, img.h});
  vo::buildParticles(ed, cam, img, ed.selected, v.below);
  if (!ed.sceneGameMode) {
    if (ed.showGridScene) {   // cena 2D: grade no plano XY; 3D: grade no chao (XZ)
      if (ed.sceneView2D || cam.ortho) vo::buildGrid2D(cam, proj, v.grid);   // camera ortografica 2D (nao so a vista 2D do editor)
      else vo::buildGrid(cam, proj, v.grid);
    }
    if (!ed.playing && ed.showSelectionOutline) vo::buildSelection(ed, proj, v.above);
    if (ed.showCulled) vo::buildCulled(ed, proj, img, v.above);
    if (ed.showGizmos) {
      vo::buildSceneIcons(ed, proj, v.above);
      vo::buildPhysics(ed, proj, v.above);
    } else {
      vo::buildPhysics(ed, proj, v.above, true);   // gizmos off: so os objetos com "Ver collision shape" proprio ligado
    }
    float gmx = 0.f, gmy = 0.f;
    SDL_GetMouseState(&gmx, &gmy);
    vo::buildCameraGizmo(cam, img, ed.sceneView2D, {gmx, gmy}, v.above);
  }
  gSceneValues = std::move(v);
}

// Item do menu de contexto da Scene (botao direito sobre um objeto).
inline void applySceneContext(Editor& ed, scene_panel::CtxAct act, tool::Entity e) {
  auto& w = ed.scene.world();
  if (!w.alive(e)) return;
  const bool locked = w.has<ed_::Locked>(e), hidden = w.has<ed_::Inactive>(e);
  switch (act) {
    case scene_panel::CtxAct::Inspector: ed.showInspector = true; break;
    case scene_panel::CtxAct::Focus: ed.focusOn(e); break;
    case scene_panel::CtxAct::Duplicate: ed.selected = ed.duplicate(e); break;
    case scene_panel::CtxAct::Delete:
      if (locked) ed.statusLine = T("Object is locked: unlock it (padlock) before deleting.");
      else ed.destroy(e);
      break;
    case scene_panel::CtxAct::SnapToContact:
      if (!locked && !snapToContact(ed, e)) ed.statusLine = T("Nothing to snap to here");
      break;
    case scene_panel::CtxAct::ToggleHidden:
      ed.setHiddenTree(e, !hidden);
      break;
    case scene_panel::CtxAct::ToggleLocked:
      if (locked) w.remove<ed_::Locked>(e); else w.add<ed_::Locked>(e, ed_::Locked{});
      break;
  }
}

// Pedidos da Scene: aplicados no Editor com as mesmas regras de antes (botoes, flags, arrasto, menu de contexto).
inline void applySceneRequests(Editor& ed, const scene_panel::Requests& r) {
  auto& w = ed.scene.world();
  if (r.close) ed.showScene = false;
  if (r.help) editor::openHelp("scene");
  if (r.playToggle) { if (ed.playing) ed.stopPlay(); else ed.startPlay(); }
  if (r.pauseToggle) ed.paused = !ed.paused;
  if (r.stepOnce) ed.stepOnce = true;
  if (r.grid) ed.showGridScene = *r.grid;
  if (r.gizmos) ed.showGizmos = *r.gizmos;
  if (r.culled) ed.showCulled = *r.culled;
  if (r.postFx) ed.showPostInScene = *r.postFx;
  if (r.gameMode) { ed.sceneGameMode = *r.gameMode; ed.sceneTex.w = 0; }
  if (r.colliders) { ed.sceneInfo.physics.drawColliders = *r.colliders; ed.settingsDirty = true; }   // marca a cena como modificada
  if (r.gizmoMode) (ed.meshSceneEdit ? ed.meshGizmoMode : ed.gizmoMode) = *r.gizmoMode;   // modo malha: Move/Rotate/Scale mudam o gizmo da malha
  if (r.meshEditMode) applySceneMeshMode(ed, *r.meshEditMode);
  if (ed.meshSceneEdit) applyMeshRequests(ed, r.mesh);   // mesmas funcoes do Mesh Editor isolado: selecao, gizmo, extrude, UM commit
  if (r.localSpace) ed.gizmoLocal = *r.localSpace;
  if (r.snapOn) ed.snapOn = *r.snapOn;
  if (r.snapStep) ed.snapStep = *r.snapStep;
  if (r.canvasEdit) ed.canvasEdit = *r.canvasEdit;
  if (r.divisionAdd) ed.canvasDivisionAdd = *r.divisionAdd;
  if (r.selDivision) ed.selDivision = *r.selDivision;
  if (r.divisionLine) ed.divisionLineMode = *r.divisionLine;
  if (r.dottedLine) ed.dottedLine = *r.dottedLine;
  if (r.selLine) ed.selLine = *r.selLine;
  if (r.lineFrom) ed.lineFrom = *r.lineFrom;
  if (r.line) {
    const tool::Entity ce = unpackEntity(r.line->id);
    if (w.alive(ce) && !w.has<ed_::Locked>(ce)) {   // canvas travado nao muda
      if (auto* c = w.get<ed_::CanvasComp>(ce)) {
        using Op = scene_panel::Requests::LineOp;
        if (r.line->op == Op::Pick) {
          if (ed.lineFrom < 0) {
            ed.lineFrom = static_cast<int>(r.line->index);
          } else {
            editor::canvas_division::addLine(c->divisions, c->divisionLines, static_cast<std::size_t>(ed.lineFrom), r.line->index, ed.dottedLine);
            canvas_regions_refresh(*c);
            ed.lineFrom = -1;
          }
        } else {
          editor::canvas_division::removeLine(c->divisionLines, r.line->index);
          canvas_regions_refresh(*c);
          ed.selLine = -1;
        }
      }
    }
  }
  if (r.division) {
    const tool::Entity ce = unpackEntity(r.division->id);
    if (w.alive(ce) && !w.has<ed_::Locked>(ce)) {
      if (auto* c = w.get<ed_::CanvasComp>(ce)) {
        using Op = scene_panel::Requests::DivisionOp;
        if (r.division->op == Op::Add) {
          editor::canvas_division::add(c->divisions, r.division->x, r.division->y);
          canvas_regions_refresh(*c);
        } else if (r.division->op == Op::Move) {
          editor::canvas_division::move(c->divisions, r.division->index, r.division->x, r.division->y);
          canvas_regions_refresh(*c);
        } else {
          editor::canvas_division::remove(c->divisions, c->divisionLines, r.division->index);
          canvas_regions_refresh(*c);
          ed.selDivision = -1;
          ed.selLine = -1;
          ed.lineFrom = -1;
        }
      }
    }
  }
  if (r.canvasDrag) {
    const tool::Entity ce = unpackEntity(r.canvasDrag->id);
    if (w.alive(ce) && !w.has<ed_::Locked>(ce)) {
      if (auto* c = w.get<ed_::CanvasComp>(ce)) {
        editor::canvas_edit::drag(c->layout, r.canvasDrag->grip, r.canvasDrag->dx, r.canvasDrag->dy, r.canvasDrag->ppu);
      }
    }
  }
  if (r.select && w.alive(unpackEntity(*r.select))) ed.selected = unpackEntity(*r.select);
  if (w.alive(ed.selected)) {
    if (auto* t = w.get<ed_::Transform>(ed.selected)) {
      for (std::size_t i = 0; i < 3; ++i) {
        // Cena 2D: o gizmo trabalha no plano XY. Move e escala nao mexem em Z (a profundidade fica);
        // rotacao so muda Z (gira o sprite no plano, em volta do eixo perpendicular a tela).
        if (r.pos && !(ed.sceneView2D && i == 2)) t->pos[i] = (*r.pos)[i];
        if (r.rot && (!ed.sceneView2D || i == 2)) t->rot[i] = (*r.rot)[i];
        if (r.scale && !(ed.sceneView2D && i == 2)) t->scale[i] = (*r.scale)[i];
      }
    }
  }
  if (r.snapToContact && !snapToContact(ed, ed.selected)) ed.statusLine = T("Nothing to snap to here");
  if (r.ctx) applySceneContext(ed, r.ctx->first, unpackEntity(r.ctx->second));
}

// Teclas do menu da Scene: W, E, R trocam o modo do gizmo; Q alterna mundo e local. A regra fica em scene_transform_menu.
inline void sceneMenuKeys(Editor& ed) {
  namespace stm = editor::scene_transform_menu;
  const std::pair<SDL_Scancode, stm::Action> keys[] = {
      {SDL_SCANCODE_W, stm::Action::Move}, {SDL_SCANCODE_E, stm::Action::Rotate}, {SDL_SCANCODE_R, stm::Action::Scale}, {SDL_SCANCODE_Q, stm::Action::ToggleSpace}};
  const editor::FrameInput& in = editor::frameInput();
  for (const auto& [key, action] : keys) {
    if (in.pressed[key]) stm::applyAction(action, ed.gizmoMode, ed.gizmoLocal);
  }
}

// Teclado e navegacao da Scene. Alt = navegacao livre (WASD); fora dela, W/E/R/Q mudam o menu do gizmo e o botao
// direito/meio movem a camera. Quem consome o clique no gizmo e o painel, entao aqui so vale fora do arrasto.
inline void sceneKeysAndNavigation(Editor& ed, bool hovered, const tool::Camera& cam, editor::sui::Box img) {
  editor::FrameInput& in = editor::frameInput();
  const bool typing = in.typing;
  const bool focused = hovered;
  if (!typing && focused && in.pressed[SDL_SCANCODE_LALT]) { ed.toggleFreeFly(); ed.flyChanged = true; }
  // Clique no gizmo de orientacao da camera (X/-X/Y/-Y/Z/-Z/Persp): alinha a camera instantaneamente.
  if (hovered && !ed.sceneGameMode && in.clicked[0] && !gScenePanel->dragging()) {
    float cmx = 0.f, cmy = 0.f;
    SDL_GetMouseState(&cmx, &cmy);
    const auto snap = vo::hitCameraGizmo(cam, img, {cmx, cmy});
    if (snap != vo::CameraAxisSnap::None) {
      constexpr float kHalfPi = 1.5707963f;
      constexpr float kPi = 3.14159265f;
      if (ed.freeFly) { ed.toggleFreeFly(); ed.flyChanged = true; }
      switch (snap) {
        case vo::CameraAxisSnap::PosX: ed.sceneView2D = false; ed.yaw =  kHalfPi; ed.pitch =  0.f;   break;
        case vo::CameraAxisSnap::NegX: ed.sceneView2D = false; ed.yaw = -kHalfPi; ed.pitch =  0.f;   break;
        case vo::CameraAxisSnap::PosY: ed.sceneView2D = false; ed.yaw =  0.f;     ed.pitch =  1.48f; break;
        case vo::CameraAxisSnap::NegY: ed.sceneView2D = false; ed.yaw =  0.f;     ed.pitch = -1.48f; break;
        case vo::CameraAxisSnap::PosZ: ed.sceneView2D = false; ed.yaw =  0.f;     ed.pitch =  0.f;   break;
        case vo::CameraAxisSnap::NegZ: ed.sceneView2D = false; ed.yaw =  kPi;     ed.pitch =  0.f;   break;
        case vo::CameraAxisSnap::Toggle2D: ed.sceneView2D = !ed.sceneView2D; break;
        default: break;
      }
      ed.requestFrame();
      return;
    }
  }
  if (ed.freeFly) {
    if (in.pressed[SDL_SCANCODE_ESCAPE]) { ed.toggleFreeFly(); ed.flyChanged = true; return; }
    ed.flyLook(ed.mouseDX, ed.mouseDY);
    ed.mouseDX = ed.mouseDY = 0.f;
    auto key = [&in](SDL_Scancode k) { return in.down(k) ? 1.f : 0.f; };
    ed.flyMove(in.dt, key(SDL_SCANCODE_W) - key(SDL_SCANCODE_S), key(SDL_SCANCODE_D) - key(SDL_SCANCODE_A), key(SDL_SCANCODE_E) - key(SDL_SCANCODE_Q), in.shift);
    if (in.wheel != 0.f) ed.flySpeed = std::clamp(ed.flySpeed * (1.f + in.wheel * 0.15f), 0.5f, 500.f);
    return;
  }
  if (!typing && focused && !ed.meshSceneEdit) sceneMenuKeys(ed);   // modo malha: W/E/R/Q dao lugar aos atalhos do Mesh Editor (E = extrude)
  // O arrasto da camera so vale se o botao foi pressionado DENTRO desta vista (um clique que vem de outro painel
  // nao gira a camera sozinho).
  static bool navRight = false, navMid = false;
  if (hovered && in.clicked[2]) navRight = true;
  if (hovered && in.clicked[1]) navMid = true;
  if (!in.held[2]) navRight = false;
  if (!in.held[1]) navMid = false;
  if (!hovered || gScenePanel->dragging()) return;
  if (navRight && in.held[2]) {
    ed.yaw -= in.mdx * 0.008f;
    ed.pitch = std::clamp(ed.pitch + in.mdy * 0.008f, -1.5f, 1.5f);
  }
  if (navMid && in.held[1]) {
    const tool::Camera sceneCam = ed.sceneCamera();
    const tool::Vec3 f = tool::normalize(sceneCam.target - sceneCam.eye), r = tool::normalize(tool::cross(f, {0, 1, 0})), u = tool::cross(r, f);
    const float k = ed.dist * 0.0016f;
    ed.target = ed.target - r * (in.mdx * k) + u * (in.mdy * k);
  }
  // [AI-PARAM] Limite de afastamento da camera da Scene: 5000m (antes 200m impedia navegar terrenos grandes).
  ed.dist = std::clamp(ed.dist - in.wheel * ed.dist * 0.1f, 0.5f, 5000.f);
}

// Textura da Scene: renderiza (ou reusa, com a cena ociosa) no tamanho da imagem.
inline editor::sui::ViewImage updateSceneTexture(Editor& ed, SDL_Renderer* sdl, const tool::Camera& cam, int w, int h, int& tw, int& th) {
  const float scaleNow = ed.renderScaleNow();   // escala efetiva: slider, ou a do modo de qualidade do FSR
  const int rw = std::max(64, static_cast<int>(static_cast<float>(w) * scaleNow));
  const int rh = std::max(36, static_cast<int>(static_cast<float>(h) * scaleNow));
  const bool soft = ed.softScaling();   // upscaling/AA por software: a textura tem o tamanho da janela
  const bool fsr = ed.fsr1Usable();     // FSR 1 / FSR 4 na GPU: amplia na GPU para w x h
  tw = (soft || fsr) ? w : rw;
  th = (soft || fsr) ? h : rh;
  const bool reuse = ed.viewsIdle() && ed.viewImageKept(ed.sceneTex) && ed.sceneTex.w == tw && ed.sceneTex.h == th &&
                     ed.sceneTex.viewSerial == ed.viewsDirtySerial_;
  if (!reuse) {
    // FSR 1 (GPU): a imagem volta ja ampliada para w x h; viewOutW/H diz o tamanho real do buffer devolvido.
    ed.fsrOutW = fsr ? w : 0; ed.fsrOutH = fsr ? h : 0;
    tool::Camera useCam = cam;
    std::uint64_t layerMask = ~0ull;
    tool::PostFx gameFx = ed.sceneInfo.render.post;
    const tool::PostFx* fxPtr = ed.showPostInScene ? &ed.sceneInfo.render.post : nullptr;
    if (ed.sceneGameMode) {
      const auto pcams = ed.principalCameras();
      if (!pcams.empty()) {
        if (const auto* cc = ed.scene.world().get<ed_::CameraComp>(pcams[0])) {
          layerMask = cc->layerMask;
          gameFx = tool::combinePostFx(ed.sceneInfo.render.post, cc->post);
          const tool::Camera gc = ed.cameraFor(pcams[0]);
          useCam.fovY = gc.fovY;
          useCam.nearZ = gc.nearZ;
          useCam.farZ = gc.farZ;
        }
      }
      fxPtr = &gameFx;
    }
    const tool::u8* raw = ed.renderView(useCam, rw, rh, !ed.sceneGameMode, editor::Zone::SceneRender, fxPtr, 0, layerMask);
    ed.fsrOutW = ed.fsrOutH = 0;
    if (!raw && !ed.lastGpuViewTex.isNull()) {
      ed.attachView(ed.sceneTex, 0);
      tw = ed.viewOutW; th = ed.viewOutH;
    } else if (raw) {
      const tool::u8* pixels = soft ? ed.finishView(ed.sceneUp, raw, ed.viewOutW, ed.viewOutH, w, h) : raw;
      if (!ed.sceneTex.uploadIfNew(sdl, pixels, tw, th, soft ? 0 : ed.viewSerial)) ++ed.viewUploadsSkipped;   // SDL_Texture, ou textura dinamica do Diligent no modo UI GPU
      if (!ed.viewStale_) ed.sceneTex.viewSerial = ed.viewsDirtySerial_;
    }
  }
  return ed.sceneTex.image(soft || ed.pixelFilter);   // filtro: vizinho mais proximo (pixel filter / ampliacao por software) ou linear
}

inline void drawSceneSui(Editor& ed, SDL_Renderer* sdl) {
  // A janela (moldura, titulo, X, "?") e do painel SpriteUI: aqui so pegamos a area da cena e montamos os Values.
  int winW = 0, winH = 0;
  SDL_GetWindowSize(editor::sui::UiWindowOf(sdl), &winW, &winH);
  if (winW <= 0 || winH <= 0) return;
  gSceneFrame = true;
  gSceneRect = gScenePanel->prepare(static_cast<float>(winW), static_cast<float>(winH));
  const editor::sui::Box img = scene_panel::imageArea(gSceneRect);
  const tool::Camera cam = ed.sceneCamera();
  // A Scene so e "sob o mouse" se nenhuma outra janela solta cobre o ponteiro. Sem isso, rolar uma barra de uma janela
  // por cima da cena tambem dava zoom na camera (a roda ficava acumulada para a navegacao da Scene).
  float mouseX = 0.f, mouseY = 0.f;
  SDL_GetMouseState(&mouseX, &mouseY);
  const bool coveredByWindow = gDock && gDock->floatingAt({mouseX, mouseY}, editor::dock_host::idOf(editor::dock_host::Kind::Scene));
  sceneKeysAndNavigation(ed, gScenePanel->hovered() && !coveredByWindow, cam, img);
  if (gScenePanel->hovered() && !coveredByWindow) ed.rtFocusView = 0;   // RT so na vista em foco (editor_state.hpp rtViewShouldTrace)
  int tw = 0, th = 0;
  int vw = std::clamp(static_cast<int>(img.w), 64, 1920), vh = std::clamp(static_cast<int>(img.h), 64, 1080);
  if (ed.viewPolicyViews > 0) editor::viewBudgetSize(ed.viewPolicyViews, img.w, img.h, vw, vh);   // tamanho interno fixo; o picking usa o retangulo do painel (img), nao este
  editor::sui::ViewImage tex = updateSceneTexture(ed, sdl, cam, vw, vh, tw, th);
  buildSceneValues(ed, cam, img, tex, tw, th);
}

// --- Game View ----------------------------------------------------------------------------------------------

inline void applyGameRequests(Editor& ed, const game_panel::Requests& r) {
  if (r.close) ed.showGame = false;
  if (r.help) editor::openHelp("game");
  if (r.playToggle) { if (ed.playing) ed.stopPlay(); else ed.startPlay(); }
  if (r.pauseToggle) ed.paused = !ed.paused;
  if (r.stepOnce) ed.stepOnce = true;
  for (const std::string& a : r.uiActions) ed.uiEvents.push_back(a);
}

// Textura de uma camera do jogo: renderiza (ou reusa) e sobe para o SDL_Texture da celula.
inline editor::sui::ViewImage updateGameTexture(Editor& ed, SDL_Renderer* sdl, std::size_t i, const tool::Camera& cam, const tool::PostFx& fx,
                                              int w, int h, int rw, int rh, bool soft, bool fsr, int& tw, int& th, std::uint64_t layerMask = ~0ull) {
  tw = (soft || fsr) ? w : rw;
  th = (soft || fsr) ? h : rh;
  const bool reuse = ed.viewsIdle() && ed.viewImageKept(ed.gameTex[i]) && ed.gameTex[i].w == tw && ed.gameTex[i].h == th &&
                     ed.gameTex[i].viewSerial == ed.viewsDirtySerial_;
  if (!reuse) {
    ed.fsrOutW = fsr ? w : 0; ed.fsrOutH = fsr ? h : 0;   // FSR 1 (GPU), ver updateSceneTexture
    const tool::u8* raw = ed.renderView(cam, rw, rh, false, editor::Zone::GameRender, &fx, i, layerMask);
    ed.fsrOutW = ed.fsrOutH = 0;
    if (!raw && !ed.lastGpuViewTex.isNull()) {
      ed.attachView(ed.gameTex[i], 1 + static_cast<int>(std::min<std::size_t>(i, 1)));
      tw = ed.viewOutW; th = ed.viewOutH;
    } else if (raw) {
      const tool::u8* pixels = soft ? ed.finishView(ed.gameUp[i], raw, ed.viewOutW, ed.viewOutH, w, h) : raw;
      if (!ed.gameTex[i].uploadIfNew(sdl, pixels, tw, th, soft ? 0 : ed.viewSerial)) ++ed.viewUploadsSkipped;   // soft: o AA/ampliacao pode mudar sem quadro novo
      if (!ed.viewStale_) ed.gameTex[i].viewSerial = ed.viewsDirtySerial_;
    }
  }
  return ed.gameTex[i].image(soft || ed.pixelFilter);
}

// Uma celula (uma camera principal): imagem, grade e sobreposicoes. Com resolucao fixa, a imagem ocupa so o
// retangulo de letreiro dentro da celula (sem barras pretas no desenho, o painel faz o Contain).
inline void buildGameCell(Editor& ed, SDL_Renderer* sdl, std::size_t i, tool::Entity e, const gm::Rect& cell, bool fill, game_panel::Cell& out) {
  auto* t = ed.scene.world().get<ed_::Transform>(e);
  auto* c = ed.scene.world().get<ed_::CameraComp>(e);
  if (!t || !c) return;
  int w = std::clamp(static_cast<int>(cell.w), 32, 1920), h = std::clamp(static_cast<int>(cell.h), 32, 1080);
  if (ed.viewPolicyViews > 0) editor::viewBudgetSize(ed.viewPolicyViews, cell.w, cell.h, w, h);   // idem Scene: tamanho interno por contagem de vistas
  const float scaleNow = ed.renderScaleNow();   // escala efetiva (ver updateSceneTexture)
  int rw = std::max(32, static_cast<int>(static_cast<float>(w) * scaleNow));
  int rh = std::max(18, static_cast<int>(static_cast<float>(h) * scaleNow));
  const bool fixedRes = !fill && ed.fixedRes(rw, rh);   // resolucao fixa: a imagem mantem a proporcao (Contain)
  const tool::Camera cam = ed.cameraFor(e);
  const tool::PostFx fx = tool::combinePostFx(ed.sceneInfo.render.post, c->post);
  int tw = 0, th = 0;
  out.texture = updateGameTexture(ed, sdl, i, cam, fx, w, h, rw, rh, ed.softScaling() && !fixedRes, ed.fsr1Usable() && !fixedRes, tw, th, c->layerMask);
  out.box = cell;
  out.texW = static_cast<float>(fixedRes ? rw : tw);
  out.texH = static_cast<float>(fixedRes ? rh : th);
  out.fit = fixedRes ? ImageFit::Contain : ImageFit::Stretch;
  const gm::Rect img = fixedRes ? gm::letterbox(cell, static_cast<float>(rw), static_cast<float>(rh)) : cell;
  const editor::sui::Box imgBox{img.x, img.y, img.w, img.h};
  vo::buildParticles(ed, cam, imgBox, tool::Entity{}, out.overlay);
  // Hover e pressionado dos botoes valem sempre (padrao do elemento); a acao so dispara durante o Play (game_view_panel.hpp).
  vo::buildUi(ed, e, imgBox, true, gGamePanel->hoverHit(i), gGamePanel->pressedHit(i), out);
}

inline void drawGameSui(Editor& ed, SDL_Renderer* sdl, bool player) {
  editor::sui::Box rect{};
  if (player) {   // jogo exportado (--player): janela cheia, sem barra e sem moldura
    int winW = 0, winH = 0;
    SDL_GetWindowSize(editor::sui::UiWindowOf(sdl), &winW, &winH);
    if (winW <= 0 || winH <= 0) return;
    rect = {0.f, 0.f, static_cast<float>(winW), static_cast<float>(winH)};
    gGamePanel->setBody(rect);
  } else {   // janela SpriteUI com moldura (dock, arraste e X): o painel devolve a area do corpo
    int winW = 0, winH = 0;
    SDL_GetWindowSize(editor::sui::UiWindowOf(sdl), &winW, &winH);
    if (winW <= 0 || winH <= 0) return;
    rect = gGamePanel->prepare(static_cast<float>(winW), static_cast<float>(winH));
  }
  gGameFrame = true;
  gGameRect = rect;
  if (gGamePanel->hovered() || player) ed.rtFocusView = 1;
  const editor::sui::Box area = player ? rect
      : editor::sui::Box{rect.x, rect.y + game_panel::kToolbarH, rect.w, std::max(0.f, rect.h - game_panel::kToolbarH)};
  const auto cams = ed.principalCameras();
  game_panel::Values v;
  v.shown = true;
  v.player = player;
  v.playing = ed.playing;
  v.paused = ed.paused;
  if (cams.empty()) {
    v.message = T("No camera has the 'Principal' tag. Create a camera (Hierarchy > + Create > Main Camera) or tick 'Principal' on a camera in the Inspector.");
  } else {
    const std::size_t n = std::min<std::size_t>(2, cams.size());
    const bool vertical = ed.sceneInfo.splitVertical;
    v.cameraLabel = F("Principal cameras: %zu%s", cams.size(), cams.size() >= 2 ? (vertical ? " (vertical split)" : " (horizontal split)") : "");
    const std::vector<gm::Rect> cells = gm::splitCells({area.x, area.y, area.w, area.h}, n, vertical, 2.f);
    const bool fill = n == 2 && ed.sceneInfo.splitFill;   // split "preencher": cada metade usa a propria area
    for (std::size_t i = 0; i < n; ++i) {
      game_panel::Cell out;
      buildGameCell(ed, sdl, i, cams[i], cells[i], fill, out);
      v.cells.push_back(std::move(out));
    }
  }
  gGameValues = std::move(v);
}

// --- Mesh Editor --------------------------------------------------------------------------------------------

// Mesh Editor (plano 43, escopo 3): a malha do objeto selecionado isolada (so a subarvore dele entra na vista), vista pela
// camera orbital do editor. A textura e renderizada a cada quadro com a janela aberta (sem cache: custo de uma vista extra).
inline editor::sui::ViewImage updateMeshTexture(Editor& ed, SDL_Renderer* sdl, const tool::Camera& cam, int w, int h, int& tw, int& th) {
  const bool soft = ed.apiActive == 0;
  tw = w; th = h;
  ed.fsrOutW = ed.fsrOutH = 0;
  const tool::u8* raw = nullptr;
  {
    // Isolamento como na janela Node: o isolatedRoot volta ao valor anterior ao sair (mesmo com retorno antecipado).
    struct IsoRestore { tool::Entity& root; tool::Entity prev; ~IsoRestore() { root = prev; } } iso{ed.isolatedRoot, ed.isolatedRoot};
    ed.isolatedRoot = ed.selected;
    // Q-217: rig de estudio (sem luzes, ceu, sondas nem GI da cena) so durante esta vista.
    struct StudioRestore { bool& f; ~StudioRestore() { f = false; } } studio{ed.meshStudioView};
    ed.meshStudioView = true;
    raw = ed.renderView(cam, w, h, false, editor::Zone::SceneRender, nullptr);
  }
  if (!raw && !ed.lastGpuViewTex.isNull()) {
    ed.attachView(ed.meshTex, 3);
    tw = ed.viewOutW; th = ed.viewOutH;
  } else if (raw) {
    const tool::u8* pixels = soft ? ed.finishView(ed.sceneUp, raw, ed.viewOutW, ed.viewOutH, w, h) : raw;
    ed.meshTex.upload(sdl, pixels, tw, th);
  }
  return ed.meshTex.image(soft || ed.pixelFilter);
}

// Overlay da malha (escopo 3, fatia 2): vertices, arestas ou faces projetadas na imagem isolada e a selecao guardada por
// modo. Elementos acima de kMeshOverlayMax desligam o overlay (o desenho de muitos marcadores pesa na UI).
inline constexpr std::size_t kMeshOverlayMax = 20000;

// Triangulos por face da malha mostrada (vazio = so triangulos): o anel adiantado, senao os quads gravados no OBJ.
inline std::vector<tool::u32> meshGroupsOf(Editor& ed) {
  if (!ed.meshRing.empty() && ed.meshRing.at() > 0 && ed.meshRingOwner == ed.selected) return ed.meshRing.cur().faceTris();
  const auto* mr = ed.scene.world().alive(ed.selected) ? ed.scene.world().get<ed_::MeshRenderer>(ed.selected) : nullptr;
  if (!mr || mr->shape != 3 || mr->node >= 0) return {};
  return editor::mesh_poly::objFileFaceTris(ed.project.resolve(mr->modelPath()));
}

// Arestas unicas da malha sem as diagonais dos quads, em cache por (ponteiro, revisao, quantidade de triangulos).
inline const std::vector<std::pair<tool::u32, tool::u32>>& meshEdgesOf(Editor& ed, const tool::Mesh& m) {
  const std::size_t tris = m.idx.size() / 3;
  if (ed.meshEdgesOf != &m || ed.meshEdgesRev != m.revision || ed.meshEdgesTris != tris) {
    std::vector<int> faceOf;
    const auto groups = meshGroupsOf(ed);
    for (std::size_t f = 0; f < groups.size(); ++f) faceOf.insert(faceOf.end(), groups[f], static_cast<int>(f));
    if (faceOf.size() != tris) faceOf.clear();
    ed.meshEdges = editor::mesh_poly::visibleEdges(m.idx, faceOf);
    ed.meshEdgesOf = &m;
    ed.meshEdgesRev = m.revision;
    ed.meshEdgesTris = tris;
  }
  return ed.meshEdges;
}

// Preenche v.px/pxB/ids/sel do modo atual. Os pontos sao mapeados pelo ajuste Conter da imagem dentro do corpo (body).
inline void buildMeshOverlay(Editor& ed, tool::Entity sel, const tool::Camera& cam, int w, int h, const editor::sui::Box& body, editor::mesh_editor_panel::Values& v) {
  using Pixel = editor::scene_view_model::Pixel;
  if (ed.meshSelOwner != sel) {   // outro objeto: a selecao antiga nao vale mais
    ed.meshSelOwner = sel;
    for (auto& f : ed.meshSel) f.clear();
  }
  const ed_::MeshRenderer* mr = ed.scene.world().get<ed_::MeshRenderer>(sel);
  const tool::Mesh* mesh = mr ? ed.meshOf(*mr) : nullptr;
  if (!mesh) return;
  const std::size_t verts = mesh->pos.size(), tris = mesh->idx.size() / 3;
  if (verts > kMeshOverlayMax || tris > kMeshOverlayMax) { v.note = T("Overlay off: mesh has more than 20000 elements"); return; }
  const int mode = std::clamp(v.mode, 0, 2);
  const std::vector<std::pair<tool::u32, tool::u32>>* edges = mode == 1 ? &meshEdgesOf(ed, *mesh) : nullptr;
  if (edges && edges->size() > kMeshOverlayMax) { v.note = T("Overlay off: mesh has more than 20000 elements"); return; }
  const std::size_t total = mode == 0 ? verts : mode == 1 ? edges->size() : tris;

  // Ajuste Conter: a imagem (texW x texH) fica centralizada no corpo, na escala que cabe.
  const float s = std::min(body.w / v.texW, body.h / v.texH);
  const float ox = body.x + (body.w - v.texW * s) * 0.5f, oy = body.y + (body.h - v.texH * s) * 0.5f;
  const tool::Mat4 vp = cam.projection(static_cast<float>(w), static_cast<float>(h)) * tool::Mat4::lookAt(cam.eye, cam.target, cam.up);
  const tool::Mat4 m = vp * ed.worldMat(sel);
  // X-Ray desligado: so entra no overlay o que nao esta escondido pela superficie da frente.
  // Com X-Ray ligado a grade de profundidade nao e construida e todo elemento continua pickable.
  const bool occlude = !v.xray;
  editor::mesh_visibility::DepthGrid depth;
  if (occlude) {
    std::vector<editor::mesh_visibility::Clip> clip(verts);
    for (std::size_t i = 0; i < verts; ++i) {
      const tool::Vec4 c = m.mul({mesh->pos[i].x, mesh->pos[i].y, mesh->pos[i].z, 1.f});
      clip[i] = {c.x, c.y, c.z, c.w};
    }
    depth.build(std::max(2, static_cast<int>(v.texW) / 2), std::max(2, static_cast<int>(v.texH) / 2), clip, mesh->idx);
  }
  auto toWin = [&](tool::Vec3 p, Pixel& out) {
    const tool::Vec4 c = m.mul({p.x, p.y, p.z, 1.f});
    if (c.w <= 0.f) return false;
    if (occlude && !depth.visible({c.x, c.y, c.z, c.w})) return false;
    out = {ox + (c.x / c.w * 0.5f + 0.5f) * v.texW * s, oy + (1.f - (c.y / c.w * 0.5f + 0.5f)) * v.texH * s};
    return out.x >= body.x && out.x <= body.x + body.w && out.y >= body.y && out.y <= body.y + body.h;
  };

  auto& flags = ed.meshSel[static_cast<std::size_t>(mode)];
  if (flags.size() != total) flags.resize(total, 0);
  Pixel a{}, b{};
  if (mode == 0) {
    for (std::size_t i = 0; i < verts; ++i)
      if (toWin(mesh->pos[i], a)) { v.px.push_back(a); v.ids.push_back(static_cast<std::uint32_t>(i)); }
  } else if (mode == 1) {
    for (std::size_t k = 0; k < edges->size(); ++k) {
      const auto [ia, ib] = (*edges)[k];
      if (toWin(mesh->pos[ia], a) && toWin(mesh->pos[ib], b)) { v.px.push_back(a); v.pxB.push_back(b); v.ids.push_back(static_cast<std::uint32_t>(k)); }
    }
  } else {
    for (std::size_t t = 0; t < tris; ++t) {
      const tool::Vec3 c = (mesh->pos[mesh->idx[t * 3]] + mesh->pos[mesh->idx[t * 3 + 1]] + mesh->pos[mesh->idx[t * 3 + 2]]) * (1.f / 3.f);
      if (toWin(c, a)) { v.px.push_back(a); v.ids.push_back(static_cast<std::uint32_t>(t)); }
    }
    // Contorno da area selecionada: projeta as arestas de borda dos triangulos selecionados.
    auto toWinNoOcc = [&](tool::Vec3 p, Pixel& out) {
      const tool::Vec4 c = m.mul({p.x, p.y, p.z, 1.f});
      if (c.w <= 0.f) return false;
      out = {ox + (c.x / c.w * 0.5f + 0.5f) * v.texW * s, oy + (1.f - (c.y / c.w * 0.5f + 0.5f)) * v.texH * s};
      return out.x >= body.x && out.x <= body.x + body.w && out.y >= body.y && out.y <= body.y + body.h;
    };
    const auto boundary = editor::mesh_edit::selectionBoundaryEdges(*mesh, flags);
    for (const auto& [ia, ib] : boundary) {
      if (toWinNoOcc(mesh->pos[ia], a) && toWinNoOcc(mesh->pos[ib], b)) {
        v.contourA.push_back(a);
        v.contourB.push_back(b);
      }
    }
  }
  v.sel.resize(v.ids.size());
  for (std::size_t i = 0; i < v.ids.size(); ++i) v.sel[i] = flags[v.ids[i]];
}

// P3a: gizmo no pivo da selecao (so com vertices selecionados). `area` = retangulo da imagem na janela, onde `cam` projeta.
inline void fillMeshGizmo(Editor& ed, tool::Entity sel, const tool::Camera& cam, const tool::Mesh& mesh,
                          const std::vector<std::uint8_t>& vmask, vm::Area area, editor::mesh_editor_panel::Values& v) {
  if (!std::any_of(vmask.begin(), vmask.end(), [](std::uint8_t f) { return f != 0; })) return;
  const tool::Mat4 wm = ed.worldMat(sel);
  const tool::Vec3 piv = wm.transformPoint(editor::mesh_edit::computePivot(mesh, vmask, static_cast<editor::mesh_edit::PivotMode>(ed.meshPivotMode)));
  v.gizmoOk = true;
  v.gizmoMode = ed.meshGizmoMode;
  v.gizmoLocal = ed.gizmoLocal;
  v.gizmo.origin = piv;
  v.gizmo.len = vm::axisLength(piv, cam.eye);
  v.gizmo.axes = ed.gizmoLocal ? vm::localAxes(wm) : vm::worldAxes();
  v.cam = cam;
  v.area = area;
}

// Sai de "Editar malha na cena": descarta arrasto/operador em curso e grava a edicao pendente (UM passo em arquivo).
inline void meshSceneExit(Editor& ed) {
  editor::meshOpEnd(ed, false);
  editor::meshGizmoEnd(ed, false);
  editor::meshPolyFlush(ed);
  ed.meshSceneEdit = false;
  ed.requestViews();
}

// Botoes Object/Vertex/Edge/Face da Scene: -1 sai do modo, 0/1/2 entra (ou troca o elemento).
inline void applySceneMeshMode(Editor& ed, int mode) {
  if (mode < 0) { if (ed.meshSceneEdit) meshSceneExit(ed); return; }
  if (ed.playing) return;
  ed.meshSceneEdit = true;
  ed.meshMode = std::clamp(mode, 0, 2);
  ed.requestViews();
}

// "Editar malha na cena" (estilo ProBuilder): os elementos da malha selecionada sao projetados com a camera da Scene, na
// posicao real do objeto. Mesma conta do Mesh Editor isolado (buildMeshOverlay), so que a "imagem" e a propria Scene 1:1.
inline void buildSceneMeshValues(Editor& ed, const tool::Camera& cam, editor::sui::Box img, scene_panel::Values& v) {
  auto& w = ed.scene.world();
  const tool::Entity sel = ed.selected;
  const ed_::MeshRenderer* mr = w.alive(sel) ? w.get<ed_::MeshRenderer>(sel) : nullptr;
  // Sprite vira modelo ao gravar e parte de modelo importado nao e editavel: ficam fora (o Mesh Editor isolado ja os recusa).
  v.canEditMesh = mr && !ed.playing && mr->shape != ed_::kSpriteShape && !(mr->shape == 3 && mr->node >= 0);
  if (!v.canEditMesh) { if (ed.meshSceneEdit) meshSceneExit(ed); return; }
  if (!ed.meshSceneEdit) return;
  namespace mp = editor::mesh_editor_panel;
  mp::Values& m = v.mesh;
  v.meshEdit = true;
  v.gizmoMode = ed.meshGizmoMode;   // a barra flutuante mostra o modo do gizmo da malha
  m.shown = m.hasMesh = true;
  m.mode = std::clamp(ed.meshMode, 0, 2);
  m.xray = ed.meshXRay;
  m.wireframe = ed.meshWireframe;
  m.texW = std::max(1.f, img.w);
  m.texH = std::max(1.f, img.h);
  buildMeshOverlay(ed, sel, cam, static_cast<int>(m.texW), static_cast<int>(m.texH), img, m);
  m.modalActive = ed.meshOp.kind != 0;
  m.canExtrude = m.mode == 2 && std::any_of(ed.meshSel[2].begin(), ed.meshSel[2].end(), [](std::uint8_t f) { return f != 0; });
  const tool::Mesh* mesh = ed.meshOf(*mr);
  if (!mesh || !m.note.empty()) return;   // malha grande demais: sem overlay, sem gizmo
  const auto vmask = editor::mesh_edit::selectedVertexMask(*mesh, ed.meshMode, ed.meshSel[static_cast<std::size_t>(m.mode)], meshEdgesOf(ed, *mesh));
  fillMeshGizmo(ed, sel, cam, *mesh, vmask, {img.x, img.y, img.w, img.h}, m);
}

inline void drawMeshSui(Editor& ed, SDL_Renderer* sdl) {
  int winW = 0, winH = 0;
  SDL_GetWindowSize(editor::sui::UiWindowOf(sdl), &winW, &winH);
  if (winW <= 0 || winH <= 0) return;
  gMeshFrame = true;
  const editor::sui::Box body = gMeshPanel->prepare(static_cast<float>(winW), static_cast<float>(winH));
  editor::mesh_editor_panel::Values v;
  v.shown = true;
  v.mode = ed.meshMode;
  const tool::Entity sel = ed.selected;
  if (!ed.scene.world().alive(sel) || !ed.scene.world().has<ed_::MeshRenderer>(sel)) {
    v.message = T("Select an object with a mesh to edit.");
  } else if (body.w >= 1.f && body.h >= 1.f) {
    // Camera orbital em volta da origem do objeto (yaw/pitch/distancia do editor).
    const tool::Vec3 c0 = ed.worldPos(sel);
    // Ao abrir (ou trocar de objeto) enquadra a malha inteira: sem isso a camera ficava dentro/longe do objeto e a vista era so fundo
    const std::uint64_t framedKey = (static_cast<std::uint64_t>(sel.index) << 32 | sel.generation) + 1u;
    if (ed.meshFramedKey != framedKey) {
      if (const ed_::MeshRenderer* mr0 = ed.scene.world().get<ed_::MeshRenderer>(sel)) {
        if (const tool::Mesh* m0 = ed.meshOf(*mr0)) {
          const auto bb = editor::mesh_edit::selectionBounds(*m0);
          if (bb.valid) {
            const tool::Mat4 wm = ed.worldMat(sel);
            tool::Vec3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
            for (int k = 0; k < 8; ++k) {   // caixa no mundo: 8 cantos (escala e rotacao do objeto contam)
              const tool::Vec3 w = wm.transformPoint({(k & 1) ? bb.max.x : bb.min.x, (k & 2) ? bb.max.y : bb.min.y, (k & 4) ? bb.max.z : bb.min.z});
              lo = {std::min(lo.x, w.x), std::min(lo.y, w.y), std::min(lo.z, w.z)};
              hi = {std::max(hi.x, w.x), std::max(hi.y, w.y), std::max(hi.z, w.z)};
            }
            editor::mesh_edit::Bounds wb;
            wb.valid = true;
            wb.size = {hi.x - lo.x, hi.y - lo.y, hi.z - lo.z};
            ed.meshFocusOffset = {(lo.x + hi.x) * 0.5f - c0.x, (lo.y + hi.y) * 0.5f - c0.y, (lo.z + hi.z) * 0.5f - c0.z};
            ed.meshDist = editor::mesh_edit::frameDistanceForBounds(wb);
            ed.meshFramedKey = framedKey;
          }
        }
      }
    }
    const tool::Vec3 c{c0.x + ed.meshFocusOffset.x, c0.y + ed.meshFocusOffset.y, c0.z + ed.meshFocusOffset.z};
    const float cp = std::cos(ed.meshPitch), sp = std::sin(ed.meshPitch), d = ed.meshDist;
    tool::Camera cam;
    cam.target = c;
    cam.eye = {c.x + std::sin(ed.meshYaw) * cp * d, c.y + sp * d, c.z + std::cos(ed.meshYaw) * cp * d};
    cam.up = {0.f, 1.f, 0.f};
    cam.nearZ = 0.05f;
    cam.farZ = 500.f;
    int tw = 0, th = 0;
    const int w = std::clamp(static_cast<int>(body.w), 64, 1920), h = std::clamp(static_cast<int>(body.h), 64, 1080);
    v.image = updateMeshTexture(ed, sdl, cam, w, h, tw, th);
    v.texW = static_cast<float>(tw);
    v.texH = static_cast<float>(th);
    v.hasMesh = static_cast<bool>(v.image);
    if (v.hasMesh) buildMeshOverlay(ed, sel, cam, w, h, body, v);
    // Botoes da barra e paineis 1.0 (plano 53): estatisticas, diagnostico, limites, modificadores e materiais.
    if (const auto hit = ed.meshHist.find(sel.index); hit != ed.meshHist.end()) {
      v.canUndo = hit->second.at > 0;
      v.canRedo = hit->second.at + 1 < hit->second.files.size();
    }
    if (!ed.meshRing.empty() && ed.meshRingOwner == sel) {   // Q-223: anel de undo em memoria
      v.canUndo = v.canUndo || ed.meshRing.canUndo();
      v.canRedo = v.canRedo || ed.meshRing.canRedo();
    }
    v.modalActive = ed.meshOp.kind != 0;
    v.canExtrude = v.hasMesh && v.mode == 2 && std::any_of(ed.meshSel[2].begin(), ed.meshSel[2].end(), [](std::uint8_t f) { return f != 0; });
    v.snapOn = ed.meshSnapOn;
    v.wireframe = ed.meshWireframe;
    v.xray = ed.meshXRay;
    v.uvChecker = ed.meshUvChecker;
    v.mirrorAxis = ed.meshMirrorAxis;
    v.pivotMode = ed.meshPivotMode;
    v.modifiers = &ed.meshModifiers;
    v.materials = &ed.meshMaterials;
    v.activeMatSlot = ed.meshActiveMatSlot;
    if (const ed_::MeshRenderer* mr = ed.scene.world().get<ed_::MeshRenderer>(sel)) {
      if (const tool::Mesh* mesh = ed.meshOf(*mr)) {
        const auto& edges = meshEdgesOf(ed, *mesh);
        v.stats = editor::mesh_edit::computeStats(*mesh, edges, ed.meshSel[0], ed.meshSel[1], ed.meshSel[2]);
        v.diag = editor::mesh_edit::diagnoseMesh(*mesh);
        const auto vmask = editor::mesh_edit::selectedVertexMask(*mesh, ed.meshMode, ed.meshSel[std::clamp(ed.meshMode, 0, 2)], edges);
        v.bounds = editor::mesh_edit::selectionBounds(*mesh, vmask);
        v.selEdgesLen = editor::mesh_edit::selectedEdgesLength(*mesh, edges, ed.meshSel[1]);
        ed.meshMaterials.syncFaces(mesh->idx.size() / 3);
        // A area da imagem usa o ajuste Conter, como o overlay.
        const float fit = std::min(body.w / v.texW, body.h / v.texH);
        if (v.hasMesh) fillMeshGizmo(ed, sel, cam, *mesh, vmask, {body.x + (body.w - v.texW * fit) * 0.5f, body.y + (body.h - v.texH * fit) * 0.5f, v.texW * fit, v.texH * fit}, v);
      }
    }
  }
  gMeshValues = std::move(v);
}

// Operacoes de malha (D01): extrudir, desfazer, refazer e salvar. Cada operacao grava um OBJ novo em Meshes/edit/ e
// aponta o MeshRenderer para ele (o caminho ja e o do modelo importado). Ver editor::mesh_edit e meshHist.
inline constexpr float kMeshExtrudeStep = 0.25f;   // unidades da malha (antes da escala do objeto)

// (meshEditRel, setMeshModel, meshEditEnsureBase, meshEditCommit e meshStep foram para editor_state.hpp: P3a, para o selftest.)
inline void meshExtrude(Editor& ed) {
  const tool::Entity e = ed.selected;
  auto* mr = ed.scene.world().alive(e) ? ed.scene.world().get<ed_::MeshRenderer>(e) : nullptr;
  if (!mr) return;
  if (!meshEditEnsureBase(ed, e)) return;
  const tool::Mesh* cur = ed.meshOf(*mr);
  if (!cur) return;
  tool::Mesh next = *cur;   // copia: a malha do cache nao muda
  if (!editor::mesh_edit::extrudeFaces(next, ed.meshSel[editor::mesh_editor_panel::kModeCount - 1], kMeshExtrudeStep)) {
    ed.statusLine = "Mesh Editor: select faces (Face mode) to extrude.";
    return;
  }
  if (meshEditCommit(ed, e, next)) ed.statusLine = "Mesh Editor: faces extruded.";
}

inline void meshSave(Editor& ed) {
  ed.saveScene();
  ed.statusLine = "Mesh Editor: scene saved with the mesh.";
}

// Helper generico para aplicar uma mutacao na malha selecionada registrando Undo no historico.
template <typename Fn>
void meshMutate(Editor& ed, const char* okMsg, const char* failMsg, Fn&& fn) {
  const tool::Entity e = ed.selected;
  auto* mr = ed.scene.world().alive(e) ? ed.scene.world().get<ed_::MeshRenderer>(e) : nullptr;
  if (!mr || ed.meshOp.kind) return;
  const bool ring = !ed.meshRing.empty() && ed.meshRingOwner == e;   // Q-223: depois de uma operacao de PolyMesh, tudo segue no anel
  if (!ring && !meshEditEnsureBase(ed, e)) return;
  const tool::Mesh* cur = ed.meshOf(*mr);
  if (!cur) return;
  tool::Mesh next = *cur;
  if (!fn(next)) { if (failMsg) ed.statusLine = failMsg; return; }
  if (ring) {
    const auto groups = next.idx == cur->idx ? meshGroupsOf(ed) : std::vector<tool::u32>{};   // topologia igual: mantem os quads
    std::vector<int> triFace;
    auto p = editor::mesh_poly::fromMesh(next, &triFace, &groups);
    if (const auto* ms = ed.scene.world().get<ed_::MeshSlotsComp>(e)) editor::mesh_poly::setFaceSlots(p, triFace, ms->faceSlot);
    editor::meshPolyCommit(ed, e, std::move(p), nullptr);
    if (okMsg) ed.statusLine = okMsg;
    return;
  }
  if (meshEditCommit(ed, e, next) && okMsg) ed.statusLine = okMsg;
}

// P3a: caixa de selecao e arrasto do gizmo. O arrasto mexe numa previa em memoria e grava UM passo de historico ao soltar.
inline void applyMeshGizmo(Editor& ed, const editor::mesh_editor_panel::Requests& r, int mode) {
  namespace sv = editor::scene_view_model;
  namespace me = editor::mesh_edit;
  if (r.box) me::applyBoxOp(ed.meshSel[mode], r.boxIds, r.boxOp);   // caixa: ids resolvidos pelo painel
  if (ed.meshDrag.active && ed.meshDragEntity != ed.selected) editor::meshGizmoEnd(ed, false);   // trocou de objeto: descarta
  if (r.gizmoPhase == 1) {   // inicio: copia a malha e monta o arrasto com a selecao atual
    const auto* mr = ed.scene.world().alive(ed.selected) ? ed.scene.world().get<ed_::MeshRenderer>(ed.selected) : nullptr;
    const tool::Mesh* cur = mr ? ed.meshOf(*mr) : nullptr;
    if (cur) {
      auto vmask = me::selectedVertexMask(*cur, mode, ed.meshSel[mode], meshEdgesOf(ed, *cur));
      me::expandMaskToCoincident(*cur, vmask);   // move os coincidentes juntos: a face nao descola ao arrastar
      editor::meshGizmoBegin(ed, ed.selected, std::move(vmask), static_cast<sv::Mode>(std::clamp(r.gizmoMode, 0, 2)),
                             static_cast<sv::Handle>(r.gizmoHandle), r.gizmoStartMouse, r.gizmo, r.gizmoEye, r.gizmoLocal);
    }
  }
  if (r.gizmoPhase >= 1 && ed.meshDrag.active) {   // quadro de arrasto: recalcula a previa (ima com Ctrl ou botao Snap)
    sv::DragFrame f;
    f.mouse = r.gizmoMouse;
    f.snap = r.gizmoCtrl || ed.meshSnapOn;
    f.snapStep = 0.25f;
    f.proj = r.gizmoProj;
    editor::meshGizmoUpdate(ed, f);
  }
  if (r.gizmoEnd == 3) { if (editor::meshGizmoEnd(ed, true)) ed.statusLine = "Mesh Editor: gizmo edit applied."; }
  else if (r.gizmoEnd == 4) editor::meshGizmoEnd(ed, false);   // Esc/botao direito/janela fechada: sem passo de historico
}

// Multimaterial: a tabela do Mesh Editor espelha os slots do objeto selecionado (MeshSlotsComp).
// Trocar de objeto recarrega a tabela e as faces; os nomes dos materiais sao relidos a cada pedido (o inspector pode mudar).
inline void loadMeshSlots(Editor& ed, tool::Entity sel) {
  namespace me = editor::mesh_edit;
  tool::World& w = ed.scene.world();
  const auto* ms = w.alive(sel) ? w.get<ed_::MeshSlotsComp>(sel) : nullptr;
  if (!(ed.meshMatOwner == sel)) {   // troca de objeto: a tabela volta ao que o objeto tem salvo
    ed.meshMaterials = me::MaterialTable{};
    ed.meshMaterials.faceSlot = ms ? ms->faceSlot : std::vector<std::uint16_t>{};
    ed.meshMatOwner = sel;
  }
  if (!ms) return;
  auto& slots = ed.meshMaterials.slots;
  slots.resize(ms->materials.size());
  for (std::size_t i = 0; i < slots.size(); ++i) {
    slots[i].materialPath = ms->materials[i];
    if (slots[i].name.empty() || slots[i].name == "Default") slots[i].name = "Slot " + std::to_string(i);
  }
}

// Grava no objeto os slots e as faces da tabela do Mesh Editor (depois de "+Slot" ou "Assign").
inline void storeMeshSlots(Editor& ed) {
  tool::World& w = ed.scene.world();
  if (!w.alive(ed.meshMatOwner)) return;
  auto* ms = w.get<ed_::MeshSlotsComp>(ed.meshMatOwner);
  if (!ms) {
    if (ed.meshMaterials.slots.size() <= 1) return;   // um material so: nao cria componente
    ms = w.tryAdd<ed_::MeshSlotsComp>(ed.meshMatOwner, ed_::MeshSlotsComp{});
    if (!ms) return;
  }
  ms->materials.clear();
  for (const auto& s : ed.meshMaterials.slots) ms->materials.push_back(s.materialPath);
  if (ms->materials.empty()) ms->materials.push_back(std::string());
  ms->faceSlot = ed.meshMaterials.faceSlot;
  if (!ed.meshRing.empty() && ed.meshRingOwner == ed.meshMatOwner) ed.meshRing.setCurSlots(editor::meshPolyTriMap(ed), ms->faceSlot);
  ed.requestFrame();
}

inline constexpr float kTrisToQuadsMaxAngle = 40.f;   // graus entre as normais

// Tris to Quads (Alt+J). Parte do que esta na tela: antes da 1a operacao sao os triangulos do arquivo, e nao os quads
// coplanares que o anel montou por conta propria.
inline void meshTrisToQuads(Editor& ed) {
  namespace mpoly = editor::mesh_poly;
  const tool::Entity e = ed.selected;
  if (ed.meshOp.kind || !editor::meshPolyEnsure(ed, e)) return;
  const auto* mr = ed.scene.world().get<ed_::MeshRenderer>(e);
  const tool::Mesh* mesh = mr ? ed.meshOf(*mr) : nullptr;
  if (!mesh) return;
  std::vector<int> triFace;
  mpoly::PolyMesh p;
  if (ed.meshRing.at() > 0) {
    p = ed.meshRing.cur();
    triFace = p.triFaceMap();
  } else {
    auto groups = meshGroupsOf(ed);
    if (groups.empty()) groups.assign(mesh->idx.size() / 3, 1u);
    p = mpoly::fromMesh(*mesh, &triFace, &groups);
  }
  if (const auto* ms = ed.scene.world().get<ed_::MeshSlotsComp>(e)) mpoly::setFaceSlots(p, triFace, ms->faceSlot);
  const auto fsel = ed.meshMode == 2 ? mpoly::faceSelFromTris(ed.meshSel[2], triFace, p.f.size()) : std::vector<std::uint8_t>{};
  std::vector<std::uint8_t> out;
  const std::size_t n = mpoly::trisToQuads(p, fsel, kTrisToQuadsMaxAngle, &out);
  if (!n) { ed.statusLine = "Mesh Editor: no triangles could be joined into quads."; return; }
  editor::meshPolyCommit(ed, e, std::move(p), out.empty() ? nullptr : &out);
  ed.statusLine = "Mesh Editor: joined " + std::to_string(n) + " triangle pairs into quads.";
}

// Pedidos do Mesh Editor: troca de modo, orbita, zoom, o X da moldura (fecha a janela e a flag) e a selecao por clique.
// Clique sem Ctrl/Shift substitui a selecao; no vazio limpa; Ctrl/Shift alterna o elemento.
inline void applyMeshRequests(Editor& ed, const editor::mesh_editor_panel::Requests& r) {
  namespace mp = editor::mesh_editor_panel;
  namespace me = editor::mesh_edit;
  namespace mpoly = editor::mesh_poly;
  // Operador modal (Q-223): janela fechada ou outro objeto selecionado cancela; senao o painel so manda mouse/teclas/fim.
  if (ed.meshOp.kind && (!(ed.showEditMesh || ed.meshSceneEdit) || !(ed.selected == ed.meshRingOwner))) editor::meshOpEnd(ed, false);
  if (ed.meshOp.kind) {
    editor::meshOpUpdate(ed, r.opDx, r.opKeys);
    if (r.opEnd != 0) editor::meshOpEnd(ed, r.opEnd == 1);
    if (r.close) { editor::meshOpEnd(ed, false); ed.showEditMesh = false; }
    return;
  }
  if (r.setMode >= 0 && r.setMode < mp::kModeCount) ed.meshMode = r.setMode;
  applyMeshGizmo(ed, r, std::clamp(ed.meshMode, 0, 2));
  if (r.selectMatSlot >= 0 && static_cast<std::size_t>(r.selectMatSlot) < ed.meshMaterials.slots.size())
    ed.meshActiveMatSlot = r.selectMatSlot;

  const tool::Entity sel = ed.selected;
  loadMeshSlots(ed, sel);
  const auto* mr = ed.scene.world().alive(sel) ? ed.scene.world().get<ed_::MeshRenderer>(sel) : nullptr;
  const tool::Mesh* curMesh = mr ? ed.meshOf(*mr) : nullptr;
  const int mode = std::clamp(ed.meshMode, 0, 2);

  switch (r.action) {
    case mp::kActExtrude: editor::meshOpBegin(ed, 1); break;   // E: modal (arrasta/digita, clique confirma)
    case mp::kActUndo: meshStep(ed, -1); break;
    case mp::kActRedo: meshStep(ed, 1); break;
    case mp::kActSave: meshSave(ed); break;
    case mp::kActExportObj:
      if (curMesh) {
        const std::string rel = "Meshes/export_mesh.obj";
        ed_::writeTextFile(ed.project.resolve(rel), me::toObj(*curMesh));
        ed.statusLine = "Mesh Editor: exported " + rel;
      }
      break;
    case mp::kActExportGltf:
      if (curMesh) {
        const std::string rel = "Meshes/export_mesh.gltf";
        ed_::writeTextFile(ed.project.resolve(rel), me::toGltf(*curMesh));
        ed.statusLine = "Mesh Editor: exported " + rel;
      }
      break;
    case mp::kActSelectAll:
      if (curMesh) {
        const std::size_t total = mode == 0 ? curMesh->pos.size() : mode == 1 ? meshEdgesOf(ed, *curMesh).size() : curMesh->idx.size() / 3;
        me::selectAll(ed.meshSel[mode], total);
      }
      break;
    case mp::kActSelectNone:
      if (curMesh) {
        const std::size_t total = mode == 0 ? curMesh->pos.size() : mode == 1 ? meshEdgesOf(ed, *curMesh).size() : curMesh->idx.size() / 3;
        me::selectNone(ed.meshSel[mode], total);
      }
      break;
    case mp::kActSelectInvert:
      if (curMesh) {
        const std::size_t total = mode == 0 ? curMesh->pos.size() : mode == 1 ? meshEdgesOf(ed, *curMesh).size() : curMesh->idx.size() / 3;
        me::selectInvert(ed.meshSel[mode], total);
      }
      break;
    case mp::kActSelectLinked:
      if (curMesh) me::selectLinkedVertices(*curMesh, ed.meshSel[0]);
      break;
    case mp::kActSelectMore:
      if (curMesh) me::selectMoreVertices(*curMesh, ed.meshSel[0]);
      break;
    case mp::kActSelectLess:
      if (curMesh) me::selectLessVertices(*curMesh, ed.meshSel[0]);
      break;
    case mp::kActMovePos: case mp::kActMoveNeg:
      meshMutate(ed, "Mesh Editor: moved selection.", nullptr, [&](tool::Mesh& m) {
        auto vmask = me::selectedVertexMask(m, mode, ed.meshSel[mode], meshEdgesOf(ed, m));
        me::expandMaskToCoincident(m, vmask);   // move os coincidentes juntos: a face nao descola
        const float step = (r.action == mp::kActMovePos ? 0.2f : -0.2f);
        return me::translateVertices(m, vmask, {0.f, step, 0.f}, ed.meshSnapOn ? 0.25f : 0.f, ed.meshMirrorAxis);
      });
      break;
    case mp::kActRotatePos:
      meshMutate(ed, "Mesh Editor: rotated selection 15 deg.", nullptr, [&](tool::Mesh& m) {
        auto vmask = me::selectedVertexMask(m, mode, ed.meshSel[mode], meshEdgesOf(ed, m));
        me::expandMaskToCoincident(m, vmask);   // gira os coincidentes juntos: a face nao descola
        const tool::Vec3 piv = me::computePivot(m, vmask, static_cast<me::PivotMode>(ed.meshPivotMode));
        return me::rotateVertices(m, vmask, 1, 15.f, piv);
      });
      break;
    case mp::kActScaleUp: case mp::kActScaleDown:
      meshMutate(ed, "Mesh Editor: scaled selection.", nullptr, [&](tool::Mesh& m) {
        auto vmask = me::selectedVertexMask(m, mode, ed.meshSel[mode], meshEdgesOf(ed, m));
        me::expandMaskToCoincident(m, vmask);   // escala os coincidentes juntos: a face nao descola
        const tool::Vec3 piv = me::computePivot(m, vmask, static_cast<me::PivotMode>(ed.meshPivotMode));
        const float f = r.action == mp::kActScaleUp ? 1.15f : 0.87f;
        return me::scaleVertices(m, vmask, {f, f, f}, piv);
      });
      break;
    case mp::kActInset: editor::meshOpBegin(ed, 2); break;   // I: modal
    case mp::kActBevel:
      meshMutate(ed, "Mesh Editor: beveled edges.", "Mesh Editor: select edges to bevel.", [&](tool::Mesh& m) {
        return me::bevelEdges(m, meshEdgesOf(ed, m), ed.meshSel[1], 0.1f, 1);
      });
      break;
    case mp::kActLoopCut:
      meshMutate(ed, "Mesh Editor: loop cut applied.", nullptr, [&](tool::Mesh& m) {
        return me::loopCutByPlane(m, 1, 0.f);
      });
      break;
    case mp::kActSubdivide:
      meshMutate(ed, "Mesh Editor: subdivided faces.", "Mesh Editor: select faces to subdivide.", [&](tool::Mesh& m) {
        return me::subdivideFaces(m, ed.meshSel[2], 0.f);
      });
      break;
    case mp::kActFillHoles:
      meshMutate(ed, "Mesh Editor: filled holes.", "Mesh Editor: no open holes found.", [&](tool::Mesh& m) {
        return me::fillHoles(m);
      });
      break;
    case mp::kActMergeCenter:
      meshMutate(ed, "Mesh Editor: merged vertices.", "Mesh Editor: select 2+ vertices to merge.", [&](tool::Mesh& m) {
        const auto vmask = me::selectedVertexMask(m, mode, ed.meshSel[mode], meshEdgesOf(ed, m));
        return me::mergeVertices(m, vmask, me::MergeMode::Center);
      });
      break;
    case mp::kActRemoveDoubles: editor::meshPolyWeld(ed, 1e-4f); break;   // Alt+M: merge by distance
    case mp::kActDissolve:   // Ctrl+X: vertices (n-gon ao redor), arestas (une as 2 faces) ou faces (funde a selecao)
      if (curMesh) {
        const tool::Mesh* disp = curMesh;
        const auto vmask = me::selectedVertexMask(*disp, mode, ed.meshSel[mode], meshEdgesOf(ed, *disp));
        editor::meshPolyApply(ed, "Mesh Editor: dissolved selection.", "Mesh Editor: select vertices, edges or faces to dissolve.",
          [&](mpoly::PolyMesh& p, const std::vector<std::uint8_t>& fsel, std::vector<std::uint8_t>*) {
            const auto pm = mpoly::vertMaskFromMesh(p, *disp, vmask);
            if (mode == 0) return mpoly::dissolveVerts(p, pm) > 0;
            if (mode == 1) return mpoly::dissolveEdges(p, mpoly::edgesInMask(p, pm)) > 0;
            return mpoly::dissolveEdges(p, mpoly::edgesBetweenSelected(p, fsel)) > 0;
          });
      }
      break;
    case mp::kActTrisToQuads: meshTrisToQuads(ed); break;   // Alt+J
    case mp::kActDeleteFaces:
      meshMutate(ed, "Mesh Editor: deleted selection.", nullptr, [&](tool::Mesh& m) {
        if (mode == 0) return me::deleteByType(m, me::DeleteKind::Vertices, ed.meshSel[0]);
        return me::deleteByType(m, me::DeleteKind::Faces, ed.meshSel[2]);
      });
      break;
    case mp::kActRecalcNormals:
      meshMutate(ed, "Mesh Editor: normals recalculated outwards.", nullptr, [&](tool::Mesh& m) {
        return me::recalculateNormalsOutward(m);
      });
      break;
    case mp::kActFlipNormals: editor::meshPolyFlip(ed); break;   // Alt+N
    case mp::kActShadeSmooth:
      meshMutate(ed, "Mesh Editor: shade smooth.", nullptr, [&](tool::Mesh& m) { return me::shadeSmooth(m); });
      break;
    case mp::kActShadeFlat:
      meshMutate(ed, "Mesh Editor: shade flat.", nullptr, [&](tool::Mesh& m) { return me::shadeFlat(m); });
      break;
    case mp::kActDeleteLoose:
      meshMutate(ed, "Mesh Editor: loose geometry removed.", "Mesh Editor: no loose vertices.", [&](tool::Mesh& m) {
        return me::deleteLooseGeometry(m) > 0;
      });
      break;
    case mp::kActGizmoMove: ed.meshGizmoMode = 0; break;     // G/R/S e os botoes do trilho escolhem o modo do gizmo
    case mp::kActGizmoRotate: ed.meshGizmoMode = 1; break;
    case mp::kActGizmoScale: ed.meshGizmoMode = 2; break;
    case mp::kActToggleSnap: ed.meshSnapOn = !ed.meshSnapOn; break;
    case mp::kActCycleMirrorAxis: ed.meshMirrorAxis = ed.meshMirrorAxis >= 2 ? -1 : ed.meshMirrorAxis + 1; break;
    case mp::kActCyclePivot: ed.meshPivotMode = (ed.meshPivotMode + 1) % 3; break;
    case mp::kActToggleWireframe: ed.meshWireframe = !ed.meshWireframe; break;
    case mp::kActToggleXRay: ed.meshXRay = !ed.meshXRay; break;
    case mp::kActToggleUvChecker: ed.meshUvChecker = !ed.meshUvChecker; break;
    case mp::kActViewFront: me::viewPresetAngles(me::ViewPreset::Front, ed.meshYaw, ed.meshPitch); break;
    case mp::kActViewRight: me::viewPresetAngles(me::ViewPreset::Right, ed.meshYaw, ed.meshPitch); break;
    case mp::kActViewTop: me::viewPresetAngles(me::ViewPreset::Top, ed.meshYaw, ed.meshPitch); break;
    case mp::kActFrameSel:
      if (curMesh) {
        const auto vmask = me::selectedVertexMask(*curMesh, mode, ed.meshSel[mode], meshEdgesOf(ed, *curMesh));
        ed.meshDist = me::frameDistanceForBounds(me::selectionBounds(*curMesh, vmask));
      }
      break;
    case mp::kActModAddMirror: ed.meshModifiers.push_back({me::ModifierKind::Mirror, true, 0, 0.5f}); break;
    case mp::kActModAddDecimate: ed.meshModifiers.push_back({me::ModifierKind::Decimate, true, 0, 0.5f}); break;
    case mp::kActModAddTriangulate: ed.meshModifiers.push_back({me::ModifierKind::Triangulate, true, 0, 1.f}); break;
    case mp::kActModClear: ed.meshModifiers.clear(); break;
    case mp::kActModApplyAll:
      meshMutate(ed, "Mesh Editor: applied modifiers.", nullptr, [&](tool::Mesh& m) {
        if (ed.meshModifiers.empty()) return false;
        m = me::evaluateModifiers(m, ed.meshModifiers);
        ed.meshModifiers.clear();
        return true;
      });
      break;
    case mp::kActUvRotate90:
      meshMutate(ed, "Mesh Editor: rotated UVs 90 deg.", nullptr, [&](tool::Mesh& m) {
        const auto vmask = me::selectedVertexMask(m, mode, ed.meshSel[mode], meshEdgesOf(ed, m));
        return me::transformUvs(m, vmask, 0.f, 0.f, 90.f, 1.f, 1.f);
      });
      break;
    case mp::kActUvScaleUp:
      meshMutate(ed, "Mesh Editor: scaled UVs.", nullptr, [&](tool::Mesh& m) {
        const auto vmask = me::selectedVertexMask(m, mode, ed.meshSel[mode], meshEdgesOf(ed, m));
        return me::transformUvs(m, vmask, 0.f, 0.f, 0.f, 1.25f, 1.25f);
      });
      break;
    case mp::kActMatAddSlot: {
      me::MaterialSlot slot;
      slot.name = "Mat " + std::to_string(ed.meshMaterials.slots.size());
      const float hue = static_cast<float>((ed.meshMaterials.slots.size() * 67) % 360) / 360.f;
      slot.baseColor[0] = 0.45f + 0.45f * std::fabs(std::sin(hue * 6.28f));
      slot.baseColor[1] = 0.45f + 0.45f * std::fabs(std::sin((hue + 0.33f) * 6.28f));
      slot.baseColor[2] = 0.45f + 0.45f * std::fabs(std::sin((hue + 0.66f) * 6.28f));
      ed.meshMaterials.slots.push_back(std::move(slot));
      ed.meshActiveMatSlot = static_cast<int>(ed.meshMaterials.slots.size()) - 1;
      storeMeshSlots(ed);
      break;
    }
    case mp::kActMatAssign:
      if (curMesh) me::assignMaterialToSelected(ed.meshMaterials, curMesh->idx.size() / 3, ed.meshSel[2], static_cast<std::uint16_t>(std::max(0, ed.meshActiveMatSlot)));
      storeMeshSlots(ed);
      break;
    case mp::kActMatSelect:
      if (curMesh) me::selectByMaterialSlot(ed.meshMaterials, curMesh->idx.size() / 3, static_cast<std::uint16_t>(std::max(0, ed.meshActiveMatSlot)), ed.meshSel[2]);
      break;
    case mp::kActApplyTransform:
      meshMutate(ed, "Mesh Editor: applied object transform.", nullptr, [&](tool::Mesh& m) {
        auto* tr = ed.scene.world().get<ed_::Transform>(sel);
        if (!tr) return false;
        m = me::applyTransformToMesh(m, {tr->scale[0], tr->scale[1], tr->scale[2]}, {tr->rot[0], tr->rot[1], tr->rot[2]});
        tr->scale[0] = tr->scale[1] = tr->scale[2] = 1.f;
        tr->rot[0] = tr->rot[1] = tr->rot[2] = 0.f;
        return true;
      });
      break;
    default: break;
  }
  ed.meshYaw -= r.orbitX * 0.01f;   // mesmo sentido da Scene (yaw -= dx): com += o giro horizontal ficava invertido
  ed.meshPitch = std::clamp(ed.meshPitch + r.orbitY * 0.01f, -1.5f, 1.5f);
  ed.meshDist = std::clamp(ed.meshDist * std::pow(0.9f, r.zoom), 0.3f, 200.f);
  if (r.select) {
    auto& f = ed.meshSel[static_cast<std::size_t>(mode)];
    if (!r.selectAdd) std::fill(f.begin(), f.end(), std::uint8_t{0});
    if (r.selectIndex >= 0 && static_cast<std::size_t>(r.selectIndex) < f.size()) {
      const std::uint8_t nextVal = r.selectAdd ? static_cast<std::uint8_t>(f[static_cast<std::size_t>(r.selectIndex)] ^ 1) : std::uint8_t{1};
      if (mode == 2 && curMesh) {
        // Modo Face: seleciona/desmarca toda a face logica coplanar conectada por aresta.
        for (std::size_t t : me::coplanarFaceGroup(*curMesh, static_cast<std::size_t>(r.selectIndex))) {
          if (t < f.size()) f[t] = nextVal;
        }
      } else {
        f[static_cast<std::size_t>(r.selectIndex)] = nextVal;
      }
    }
  }
  if (r.close) ed.showEditMesh = false;
}

inline void drawMeshWindow(Editor& ed, SDL_Renderer* sdl) {
  if (gMeshPanel) drawMeshSui(ed, sdl);
}

// Desenha o Mesh Editor na passada do dock em que ele esta (acoplado ou flutuante); fora dela, nao toca no painel.
inline void drawMeshPass(Editor& ed, SDL_Renderer* sdl, bool onThisPass) {
  if (!gMeshPanel || !onThisPass) return;
  const editor::mesh_editor_panel::Values none;
  editor::mesh_editor_panel::Requests req;
  if (!gMeshPanel->draw(sdl, gMeshFrame ? gMeshValues : none, req)) tool::logError(std::string("Mesh Editor SpriteUI render failed: ") + SDL_GetError());
  applyMeshRequests(ed, req);
}

// --- Sprite Editor ------------------------------------------------------------------------------------------

// Fatiamento por alfa do Sprite Editor (escopo 7, A3): regioes opacas da imagem do sprite. Limite de opacidade 128 e
// area minima de 4 pixels (descarta pixel solto). Cache pelo caminho da imagem: so recalcula quando ela muda.
inline constexpr std::uint8_t kSpriteAlphaThreshold = 128;
inline constexpr int kSpriteMinRegion = 4;
inline std::vector<editor::sprite_slicing::Rect> gSpriteRegions;
inline std::string gSpriteRegionsPath;

inline void refreshSpriteRegions(const tool::Texture& t, const char* path) {
  if (gSpriteRegionsPath == path) return;
  gSpriteRegions = editor::sprite_slicing::alphaSlices(t.rgba, static_cast<int>(t.w), static_cast<int>(t.h), kSpriteAlphaThreshold, kSpriteMinRegion);
  gSpriteRegionsPath = path;
}

// Indice da regiao que e o frame atual do sprite (-1 se o frame e uma celula da grade ou nenhuma regiao bate).
inline int frameRegionOf(const ed_::SpriteRenderer& sp, const tool::Texture& t) {
  if (!sp.useUvRect || t.w == 0 || t.h == 0) return -1;
  const float w = static_cast<float>(t.w), h = static_cast<float>(t.h);
  for (std::size_t i = 0; i < gSpriteRegions.size(); ++i) {
    const auto& r = gSpriteRegions[i];
    const float eps = 1e-4f;
    if (std::fabs(sp.uvRect[0] - r.x / w) < eps && std::fabs(sp.uvRect[1] - r.y / h) < eps &&
        std::fabs(sp.uvRect[2] - (r.x + r.w) / w) < eps && std::fabs(sp.uvRect[3] - (r.y + r.h) / h) < eps)
      return static_cast<int>(i);
  }
  return -1;
}

// Q-216: imagem em edicao no Sprite Editor: a do Sprite selecionado ou, sem Sprite, o documento proprio (spriteFreeImage).
inline std::string spriteDocRel(Editor& ed) {
  const tool::Entity sel = ed.selected;
  const ed_::SpriteRenderer* sp = ed.scene.world().alive(sel) ? ed.scene.world().get<ed_::SpriteRenderer>(sel) : nullptr;
  return sp ? std::string(sp->texturePath()) : ed.spriteFreeImage;
}

// Copia editavel da pintura lida do ARQUIVO (loadImageFile): a textura da biblioteca pode estar comprimida (BC1/BC3) e
// pintar sobre ela estragaria o PNG. Falha lembrada por 1 s para nao reler o disco todo quadro.
inline bool loadSpritePaintSource(Editor& ed, const std::string& rel, const std::string& full) {
  static std::string failedRel;
  static std::chrono::steady_clock::time_point failedAt;
  if (failedRel == rel && std::chrono::steady_clock::now() - failedAt < std::chrono::seconds(1)) return false;
  tool::Texture t;
  std::string err;
  if (!editor::loadImageFile(full, t, &err) || !t.hasRgba()) { failedRel = rel; failedAt = std::chrono::steady_clock::now(); return false; }
  failedRel.clear();
  return editor::sprite_paint::begin(ed.spritePaint, rel, static_cast<int>(t.w), static_cast<int>(t.h), t.rgba);
}

// Sprite Editor (plano 43, escopo 7): a imagem do sprite selecionado com a grade da folha. A imagem vem do cache de
// imagens do projeto (o mesmo dos canvas); o painel devolve escolha de celula, pivo, botoes e o X.
inline void drawSpriteSui(Editor& ed, SDL_Renderer* sdl) {
  int winW = 0, winH = 0;
  SDL_GetWindowSize(editor::sui::UiWindowOf(sdl), &winW, &winH);
  if (winW <= 0 || winH <= 0) return;
  gSpriteFrame = true;
  gSpritePanel->prepare(static_cast<float>(winW), static_cast<float>(winH));
  editor::sprite_editor_panel::Values v;
  v.shown = true;
  v.pivotMode = ed.spritePivotMode;
  v.alphaMode = ed.spriteAlphaMode;
  v.paintMode = ed.spritePaintMode;
  v.paintTool = static_cast<int>(ed.spritePaint.tool);
  v.brushRound = ed.spritePaint.shape == editor::sprite_paint::BrushShape::Round;
  v.brushSize = ed.spritePaint.size;
  v.fillTolerance = ed.spritePaint.fillTolerance;
  for (int c = 0; c < 4; ++c) v.paintColor[c] = ed.spritePaint.color[c];
  v.snapPixel = ed.spriteSheet.snapPixel;
  v.pivotInPixels = ed.spriteSheet.pivotInPixels;
  v.sheet = &ed.spriteSheet;
  v.warnings = &ed.spriteWarnings;
  v.layers = &ed.spritePaint.layers;
  v.activeLayer = ed.spritePaint.activeLayer;
  v.canUndo = ed.spritePaintMode ? editor::sprite_paint::canUndo(ed.spritePaint) : ed.spriteSheet.canUndo();
  v.canRedo = ed.spritePaintMode ? editor::sprite_paint::canRedo(ed.spritePaint) : ed.spriteSheet.canRedo();
  // Q-213: linha/retangulo em arraste, clipes, fila, preview e pontos nomeados.
  v.shapeFill = ed.spritePaint.shapeFilled;
  v.shapeActive = ed.spritePaint.shapeActive;
  v.shapeKind = ed.spritePaint.tool == editor::sprite_paint::Tool::Rect ? 1 : 0;
  v.shapeX0 = ed.spritePaint.shapeX0; v.shapeY0 = ed.spritePaint.shapeY0; v.shapeX1 = ed.spritePaint.shapeX1; v.shapeY1 = ed.spritePaint.shapeY1;
  for (auto& sl : ed.spriteSheet.slices) editor::sprite_slicing::normalizePivots(sl);   // o principal segue pivotX/pivotY
  v.activePivot = ed.spriteActivePivot;
  v.clips = &ed.spriteClips;
  if (ed.spriteClip >= static_cast<int>(ed.spriteClips.size())) ed.spriteClip = static_cast<int>(ed.spriteClips.size()) - 1;
  v.clip = ed.spriteClip;
  v.clipFrame = ed.spriteClipFrame;
  v.onion = ed.spriteOnion;
  v.previewPlaying = ed.spritePreviewOn;
  if (ed.spriteClip >= 0) {
    const auto& pc = ed.spriteClips[static_cast<std::size_t>(ed.spriteClip)];
    if (pc.frames.empty()) { ed.spritePreviewOn = false; }
    else {
      if (ed.spritePreviewOn) {   // a timeline anda com o fps do clipe; Once termina e para
        const auto sm = editor::sprite_anim::advance(ed.spritePreview, pc, editor::frameInput().dt);
        if (!ed.spritePreview.playing) { ed.spritePreviewOn = false; ed.spritePreview.playing = true; }
        (void)sm;
        ed.requestFrame();
      }
      v.previewFrame = editor::sprite_anim::sampleClip(pc, ed.spritePreview.time).frame;
    }
  }
  const tool::Entity sel = ed.selected;
  const ed_::SpriteRenderer* sp = ed.scene.world().alive(sel) ? ed.scene.world().get<ed_::SpriteRenderer>(sel) : nullptr;
  const std::string rel = spriteDocRel(ed);
  editor::view_overlays::bindCanvasImageLoader();
  if (!ed.spriteInvalidate.empty()) {   // import / imagem nova / gerar: esquece cache de textura e a copia de pintura (e uma falha antiga)
    editor::view::ImageCache::get().invalidate(editor::view_overlays::canvasImagePathOf(ed, ed.spriteInvalidate.c_str()));
    if (ed.spritePaint.path == ed.spriteInvalidate) { ed.spritePaint.path.clear(); ed.spritePaint.rgba.clear(); ed.spritePaint.layers.clear(); }
    ed.spriteInvalidate.clear();
  }
  if (sp) {
    v.cols = sp->sliceCols; v.rows = sp->sliceRows; v.frame = sp->sliceIndex;
    v.pivotX = sp->pivot[0]; v.pivotY = sp->pivot[1];
  } else {
    v.cols = v.rows = 1; v.frame = 0;
    v.importNote = T("No sprite selected: the image opens on its own.");
  }
  if (rel.empty()) {
    v.message = sp ? T("Sprite without image: choose an image in the Inspector.") : T("Import an image or create a new one (Slice tab).");
  } else {
    const std::string texFull = editor::view_overlays::canvasImagePathOf(ed, rel.c_str());
    int iw = 0, ih = 0;
    if (editor::sui::UiGpuSink* gpu = editor::sui::ActiveUiGpu()) {   // UI na GPU (padrao): textura dinamica ligada ao slot da vista
      const auto g = editor::view::ImageCache::get().gpuTexture(*gpu, texFull);
      v.image.gpu = g.id; iw = g.w; ih = g.h;
    } else if (SDL_Texture* tex = editor::view::ImageCache::get().texture(sdl, texFull)) {   // --ui-sdl
      float tw = 0.f, th = 0.f;
      SDL_GetTextureSize(tex, &tw, &th);
      v.image.sdl = tex; iw = static_cast<int>(tw); ih = static_cast<int>(th);
    }
    v.image.linear = !(ed.pixelFilter || std::max(iw, ih) <= 256);   // imagem pequena = pixel art: vizinho mais proximo
    if (v.image) {
      v.texW = static_cast<float>(iw); v.texH = static_cast<float>(ih); v.hasSprite = true;
      if (ed.spritePaint.path != rel || ed.spritePaint.rgba.empty()) loadSpritePaintSource(ed, rel, texFull);   // do arquivo, nao da textura da biblioteca (pode ser comprimida)
      if (ed.spritePaint.path == rel && !ed.spritePaint.rgba.empty()) {
        // Sincroniza documento de recortes e camadas quando muda a imagem.
        if (ed.spriteSheet.imagePath != rel || ed.spriteSheet.slices.empty()) {
          ed.spriteSheet.imagePath = rel;
          ed.spriteSheet.texW = ed.spritePaint.w;
          ed.spriteSheet.texH = ed.spritePaint.h;
          ed.spriteSheet.history.clear();
          const auto rects = editor::sprite_slicing::sliceByGridCount(ed.spritePaint.w, ed.spritePaint.h, v.cols, v.rows);
          ed.spriteSheet.setFromRects(rects, "sprite");
          ed.spriteSheet.history.clear();
          ed.spriteAssetImage.clear();   // recortes novos: relê o .sprite.json logo abaixo
        }
        if (ed.spriteAssetImage != rel) {   // Q-213: recortes, pontos e clipes salvos junto da imagem
          ed.spriteAssetImage = rel;
          ed.spriteClips.clear(); ed.spriteClip = ed.spriteClipFrame = -1; ed.spriteActivePivot = 0;
          ed.spritePreviewOn = false; ed.spritePreview = {};
          std::string jsonText;
          if (ed_::readTextFile(ed.project.resolve(ed.spriteAssetImage + ".sprite.json"), jsonText)) {
            if (auto asset = editor::sprite_anim::parseAsset(jsonText); asset && !asset->slices.empty()) {
              ed.spriteSheet.slices = asset->slices;
              ed.spriteSheet.activeIndex = 0;
              ed.spriteSheet.history.clear();
              ed.spriteClips = asset->clips;
              if (!ed.spriteClips.empty()) ed.spriteClip = 0;
            }
          }
        }
        ed.spriteWarnings = ed.spriteSheet.validate(ed.spritePaint.rgba, ed.spritePaint.w, ed.spritePaint.h);
        if (v.alphaMode) {
          if (gSpriteRegionsPath != rel) {
            tool::Texture px; px.w = static_cast<tool::u32>(ed.spritePaint.w); px.h = static_cast<tool::u32>(ed.spritePaint.h); px.rgba = ed.spritePaint.rgba;
            refreshSpriteRegions(px, rel.c_str());
          }
          v.regions = &gSpriteRegions;
          if (sp) { tool::Texture dims; dims.w = static_cast<tool::u32>(ed.spritePaint.w); dims.h = static_cast<tool::u32>(ed.spritePaint.h); v.frameRegion = frameRegionOf(*sp, dims); }
        }
      }
    } else {
      v.message = sp ? T("Sprite without image: choose an image in the Inspector.") : T("Image could not be loaded.");
    }
  }
  gSpriteValues = std::move(v);
}

// Pintura, cor com alfa, camadas, ajustes e Undo/Redo do Sprite Editor (plano 53, itens 1.0).
inline void applySpritePaint(Editor& ed, SDL_Renderer* sdl, const editor::sprite_editor_panel::Requests& r) {
  using A = editor::sprite_editor_panel::Action;
  namespace sp_ = editor::sprite_paint;
  if (r.action == A::TogglePaint) ed.spritePaintMode = !ed.spritePaintMode;
  if (r.action == A::PaintPencil) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Pencil; }
  if (r.action == A::PaintBrush) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Brush; }
  if (r.action == A::PaintEraser) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Eraser; }
  if (r.action == A::PaintFill) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Fill; }
  if (r.action == A::PaintEyedropper) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Eyedropper; }
  if (r.action == A::PaintLine) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Line; }
  if (r.action == A::PaintRect) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Rect; }
  if (r.action == A::ToggleShapeFill) ed.spritePaint.shapeFilled = !ed.spritePaint.shapeFilled;
  if (r.action == A::ToggleBrushShape)
    ed.spritePaint.shape = ed.spritePaint.shape == sp_::BrushShape::Square ? sp_::BrushShape::Round : sp_::BrushShape::Square;
  if (r.action == A::BrushSizeMinus) ed.spritePaint.size = std::clamp(ed.spritePaint.size - 1, 1, 32);
  if (r.action == A::BrushSizePlus) ed.spritePaint.size = std::clamp(ed.spritePaint.size + 1, 1, 32);
  if (r.action == A::FillTolMinus) ed.spritePaint.fillTolerance = std::clamp(ed.spritePaint.fillTolerance - 8, 0, 255);
  if (r.action == A::FillTolPlus) ed.spritePaint.fillTolerance = std::clamp(ed.spritePaint.fillTolerance + 8, 0, 255);
  if (r.setColor) { for (int c = 0; c < 4; ++c) ed.spritePaint.color[c] = r.color[c]; }

  const std::string docRel = spriteDocRel(ed);   // Sprite selecionado ou imagem livre do editor
  if (r.paintBegin && !docRel.empty()) {
    if (ed.spritePaint.path != docRel) loadSpritePaintSource(ed, docRel, editor::view_overlays::canvasImagePathOf(ed, docRel.c_str()));
    if (ed.spritePaint.path == docRel && ed.spritePaint.tool != sp_::Tool::Eyedropper) sp_::pushUndo(ed.spritePaint); // snapshot antes do traco para Ctrl+Z
    ed.spritePaint.lastX = ed.spritePaint.lastY = -1;
  }
  const bool sameImage = !docRel.empty() && ed.spritePaint.path == docRel && !ed.spritePaint.rgba.empty();
  auto refreshPreview = [&]() {
    if (!sameImage) return;
    const std::string full = editor::view_overlays::canvasImagePathOf(ed, ed.spritePaint.path.c_str());
    editor::view::ImageCache::get().replace(sdl, full, ed.spritePaint.rgba, ed.spritePaint.w, ed.spritePaint.h);
  };

  if (sameImage && ed.spritePaintMode) {
    for (std::size_t i = 0; i < r.paintPts.size(); ++i) {
      const int x = r.paintPts[i].first, y = r.paintPts[i].second;
      if (ed.spritePaint.tool == sp_::Tool::Eyedropper) { sp_::eyedropper(ed.spritePaint, x, y); continue; }
      if (ed.spritePaint.tool == sp_::Tool::Fill) { if (r.paintBegin && i == 0) sp_::fill(ed.spritePaint, x, y); continue; }
      if (ed.spritePaint.tool == sp_::Tool::Line || ed.spritePaint.tool == sp_::Tool::Rect) {   // arraste: so desenha ao soltar
        if (r.paintBegin && i == 0) sp_::beginShape(ed.spritePaint, x, y);
        sp_::moveShape(ed.spritePaint, x, y);
        continue;
      }
      if (ed.spritePaint.lastX < 0) sp_::strokeSegment(ed.spritePaint, x, y, x, y);
      else sp_::strokeSegment(ed.spritePaint, ed.spritePaint.lastX, ed.spritePaint.lastY, x, y);
      ed.spritePaint.lastX = x; ed.spritePaint.lastY = y;
    }
    if (!r.paintPts.empty() && ed.spritePaint.dirty) refreshPreview();   // traco ao vivo: a textura da GPU recebe os pixels a cada quadro
  }
  if (r.paintEnd) {
    if (sameImage && ed.spritePaintMode) sp_::commitShape(ed.spritePaint);
    ed.spritePaint.shapeActive = false;
    ed.spritePaint.lastX = ed.spritePaint.lastY = -1;
    if (sameImage && ed.spritePaint.dirty) refreshPreview();
  }
  if (r.selectLayer >= 0 && r.selectLayer < static_cast<int>(ed.spritePaint.layers.size())) ed.spritePaint.activeLayer = r.selectLayer;
  if (r.toggleLayerVis >= 0 && r.toggleLayerVis < static_cast<int>(ed.spritePaint.layers.size())) {
    const bool curV = ed.spritePaint.layers[static_cast<std::size_t>(r.toggleLayerVis)].visible;
    if (sp_::setLayerVisible(ed.spritePaint, r.toggleLayerVis, !curV)) refreshPreview();
  }
  if (sameImage) {
    if (r.action == A::LayerAdd) { sp_::addLayer(ed.spritePaint); refreshPreview(); }
    if (r.action == A::LayerRemove && sp_::removeLayer(ed.spritePaint, ed.spritePaint.activeLayer)) refreshPreview();
    if (r.action == A::LayerMergeDown && sp_::mergeLayerDown(ed.spritePaint, ed.spritePaint.activeLayer)) refreshPreview();
    if (r.action == A::LayerFlatten && sp_::flattenLayers(ed.spritePaint)) refreshPreview();
    if (r.action == A::LayerOpMinus || r.action == A::LayerOpPlus) {
      const int ai = ed.spritePaint.activeLayer;
      if (ai >= 0 && ai < static_cast<int>(ed.spritePaint.layers.size())) {
        const float op = ed.spritePaint.layers[static_cast<std::size_t>(ai)].opacity + (r.action == A::LayerOpPlus ? 0.1f : -0.1f);
        if (sp_::setLayerOpacity(ed.spritePaint, ai, op)) refreshPreview();
      }
    }
    if (r.action == A::ResizeHalf && sp_::resizeNearest(ed.spritePaint, std::max(1, ed.spritePaint.w / 2), std::max(1, ed.spritePaint.h / 2))) refreshPreview();
    if (r.action == A::ResizeDouble && sp_::resizeNearest(ed.spritePaint, std::min(4096, ed.spritePaint.w * 2), std::min(4096, ed.spritePaint.h * 2))) refreshPreview();
    if (r.action == A::CropToSlice && ed.spriteSheet.activeIndex >= 0 && ed.spriteSheet.activeIndex < static_cast<int>(ed.spriteSheet.slices.size())) {
      const auto rc = ed.spriteSheet.slices[static_cast<std::size_t>(ed.spriteSheet.activeIndex)].rect;
      if (sp_::cropImage(ed.spritePaint, rc.x, rc.y, rc.w, rc.h)) {
        ed.spriteSheet.adjustForImageCrop(rc);
        refreshPreview();
      }
    }
    if (r.action == A::Undo && ed.spritePaintMode && sp_::undo(ed.spritePaint)) refreshPreview();
    if (r.action == A::Redo && ed.spritePaintMode && sp_::redo(ed.spritePaint)) refreshPreview();
  }
  if (r.action == A::PaintSave && sameImage) {
    const std::string full = editor::view_overlays::canvasImagePathOf(ed, ed.spritePaint.path.c_str());
    if (sp_::savePng(full, ed.spritePaint)) {
      ed.spritePaint.dirty = false;
      ed.lib.reloadTexture(ed.spritePaint.path);
      editor::view::ImageCache::get().replace(sdl, full, ed.spritePaint.rgba, ed.spritePaint.w, ed.spritePaint.h);
      ed.statusLine = "Image saved: " + ed.spritePaint.path; tool::logInfo(ed.statusLine);
    } else {
      ed.statusLine = "Image save failed: " + ed.spritePaint.path; tool::logError(ed.statusLine);
    }
  }
}

// Q-213: grava <imagem>.sprite.json (recortes, pontos nomeados, colisores e clipes). Chamado a cada mudanca de clipe/ponto.
inline void saveSpriteAsset(Editor& ed) {
  if (ed.spriteSheet.imagePath.empty()) return;
  editor::sprite_anim::Asset a;
  a.image = ed.spriteSheet.imagePath;
  a.width = ed.spriteSheet.texW; a.height = ed.spriteSheet.texH;
  a.slices = ed.spriteSheet.slices;
  a.clips = ed.spriteClips;
  ed_::writeTextFile(ed.project.resolve(a.image + ".sprite.json"), editor::sprite_anim::exportAsset(a));
}

// Dialogo "Import...": o arquivo entra pela fila de importacao do projeto e vira a imagem do sprite (spriteAssignImport).
inline std::atomic<bool> gSpriteImportCancelled{false};
inline void openSpriteImportDialog() {
  static const SDL_DialogFileFilter filters[] = {{"Images (png, jpg)", "png;jpg;jpeg"}};
  SDL_ShowOpenFileDialog([](void*, const char* const* files, int) {
    if (!files || !files[0]) { gSpriteImportCancelled = true; return; }   // cancelou: o editor limpa o pedido no proximo quadro
    for (; *files; ++files) ed_::queueImport(*files);
  }, nullptr, nullptr, filters, 1, nullptr, false);
}

// Clipes, fila, pontos nomeados, importar e renomear do Sprite Editor (Q-213). Todo ajuste regrava o .sprite.json.
inline void applySpriteAnimRequests(Editor& ed, const editor::sprite_editor_panel::Requests& r) {
  using A = editor::sprite_editor_panel::Action;
  namespace sa_ = editor::sprite_anim;
  namespace ss_ = editor::sprite_slicing;
  if (gSpriteImportCancelled.exchange(false)) ed.spriteAssignImport = false;
  if (r.action == A::ImportImage) { ed.spriteAssignImport = true; openSpriteImportDialog(); }
  if (r.action == A::NewImage) createSpriteImage(ed, std::clamp(r.newW, 1, 2048), std::clamp(r.newH, 1, 2048));
  if (r.action == A::UseAssetImage) {
    const std::string& sel = ed_::ui().selected;
    if (!sel.empty() && ed_::kindOf(sel, false) == ed_::AssetKind::Image) ed.assignSpriteImage(sel);
    else ed.statusLine = "Select an image in the Assets panel first";
  }
  bool dirty = false;
  auto clipPtr = [&]() -> sa_::Clip* {
    return ed.spriteClip >= 0 && ed.spriteClip < static_cast<int>(ed.spriteClips.size()) ? &ed.spriteClips[static_cast<std::size_t>(ed.spriteClip)] : nullptr;
  };
  auto jumpTo = [&](int frame) {   // preview mostra o quadro `frame` e para
    if (sa_::Clip* c = clipPtr(); c && frame >= 0 && frame < static_cast<int>(c->frames.size())) {
      ed.spritePreview.time = sa_::frameStartTime(*c, frame);
      ed.spritePreviewOn = false;
    }
  };
  if (r.clipSelect >= 0 && r.clipSelect < static_cast<int>(ed.spriteClips.size())) {
    ed.spriteClip = r.clipSelect; ed.spriteClipFrame = -1; ed.spritePreview = {}; ed.spritePreviewOn = false;
  }
  if (r.action == A::ClipNew && !ed.spriteSheet.imagePath.empty()) {
    ed.spriteClip = sa_::addClip(ed.spriteClips, "Clip"); ed.spriteClipFrame = -1; ed.spritePreview = {}; ed.spritePreviewOn = false; dirty = true;
  }
  if (r.action == A::ClipDelete && sa_::removeClip(ed.spriteClips, ed.spriteClip)) {
    ed.spriteClip = std::min(ed.spriteClip, static_cast<int>(ed.spriteClips.size()) - 1); ed.spriteClipFrame = -1; ed.spritePreviewOn = false; dirty = true;
  }
  if (sa_::Clip* c = clipPtr()) {
    const int n = static_cast<int>(c->frames.size());
    if (r.action == A::ClipFpsMinus) { c->fps = std::clamp(c->fps - 1.f, 1.f, 120.f); dirty = true; }
    if (r.action == A::ClipFpsPlus) { c->fps = std::clamp(c->fps + 1.f, 1.f, 120.f); dirty = true; }
    if (r.action == A::ClipSpeedMinus) { c->speed = std::clamp(c->speed - 0.25f, 0.f, 8.f); dirty = true; }
    if (r.action == A::ClipSpeedPlus) { c->speed = std::clamp(c->speed + 0.25f, 0.f, 8.f); dirty = true; }
    if (r.action == A::ClipLoop) { c->loop = static_cast<sa_::LoopMode>((static_cast<int>(c->loop) + 1) % 3); dirty = true; }
    if (r.frameSelect >= 0 && r.frameSelect < n) { ed.spriteClipFrame = r.frameSelect; jumpTo(r.frameSelect); }
    if (r.action == A::FrameAdd) {
      const int slice = editor::sprite_editor_panel::SpriteEditorPanel::editSliceIndex(gSpriteValues);
      if (slice >= 0) {
        sa_::addFrame(*c, slice, ed.spriteClipFrame >= 0 ? ed.spriteClipFrame + 1 : -1);
        ed.spriteClipFrame = ed.spriteClipFrame >= 0 ? ed.spriteClipFrame + 1 : static_cast<int>(c->frames.size()) - 1;
        dirty = true;
      } else ed.statusLine = "Pick a slice first (click a cell of the sheet)";
    }
    if (r.action == A::FrameDup && sa_::duplicateFrame(*c, ed.spriteClipFrame)) { ++ed.spriteClipFrame; dirty = true; }
    if (r.action == A::FrameDel && sa_::removeFrame(*c, ed.spriteClipFrame)) {
      ed.spriteClipFrame = std::min(ed.spriteClipFrame, static_cast<int>(c->frames.size()) - 1); dirty = true;
    }
    if (r.action == A::FrameLeft && sa_::moveFrame(*c, ed.spriteClipFrame, ed.spriteClipFrame - 1)) { --ed.spriteClipFrame; dirty = true; }
    if (r.action == A::FrameRight && sa_::moveFrame(*c, ed.spriteClipFrame, ed.spriteClipFrame + 1)) { ++ed.spriteClipFrame; dirty = true; }
    if (r.frameMoveFrom >= 0 && sa_::moveFrame(*c, r.frameMoveFrom, r.frameMoveTo)) { ed.spriteClipFrame = r.frameMoveTo; dirty = true; }
    if ((r.action == A::FrameDurMinus || r.action == A::FrameDurPlus) && ed.spriteClipFrame >= 0 && ed.spriteClipFrame < n) {
      sa_::Frame& f = c->frames[static_cast<std::size_t>(ed.spriteClipFrame)];
      const float base = f.duration > 0.f ? f.duration : 1.f / std::clamp(c->fps, 1.f, 120.f);
      const float next = base + (r.action == A::FrameDurPlus ? 0.01f : -0.01f);
      f.duration = next < 0.01f ? 0.f : std::min(next, 10.f);   // abaixo de 0,01 s volta para "auto" (1/fps)
      dirty = true;
    }
    if (r.action == A::PreviewPlay && n > 0) {
      ed.spritePreviewOn = !ed.spritePreviewOn;
      if (ed.spritePreviewOn && c->loop == sa_::LoopMode::Once && sa_::sampleClip(*c, ed.spritePreview.time).finished) ed.spritePreview.time = 0.f;
      ed.spritePreview.playing = true;
    }
    if ((r.action == A::PreviewBack || r.action == A::PreviewFwd) && n > 0) {
      const int cur = sa_::sampleClip(*c, ed.spritePreview.time).frame;
      jumpTo((cur + (r.action == A::PreviewFwd ? 1 : n - 1)) % n);
      ed.spriteClipFrame = sa_::sampleClip(*c, ed.spritePreview.time).frame;
    }
  }
  if (r.action == A::ToggleOnion) ed.spriteOnion = !ed.spriteOnion;
  // Pontos nomeados do recorte em edicao.
  const int si = editor::sprite_editor_panel::SpriteEditorPanel::editSliceIndex(gSpriteValues);
  if (si >= 0 && si < static_cast<int>(ed.spriteSheet.slices.size())) {
    ss_::SpriteSlice& sl = ed.spriteSheet.slices[static_cast<std::size_t>(si)];
    if (r.pivotSelect >= 0 && r.pivotSelect < static_cast<int>(sl.pivots.size())) ed.spriteActivePivot = r.pivotSelect;
    if (r.action == A::PivotAdd) { ed.spriteSheet.pushUndo(); ed.spriteActivePivot = ss_::addPivot(sl, "point"); dirty = true; }
    if (r.action == A::PivotRemove && !sl.pivots.empty()) {
      ed.spriteSheet.pushUndo();
      if (ss_::removePivot(sl, ed.spriteActivePivot)) { ed.spriteActivePivot = std::clamp(ed.spriteActivePivot, 0, static_cast<int>(sl.pivots.size()) - 1); dirty = true; }
    }
    if (r.action == A::PivotMain && ed.spriteActivePivot < static_cast<int>(sl.pivots.size())) {
      ed.spriteSheet.pushUndo();
      dirty = ss_::setMainPivot(sl, ed.spriteActivePivot) || dirty;
    }
    if (r.pivotDragIdx >= 0 && r.pivotDragIdx < static_cast<int>(sl.pivots.size())) {
      if (r.pivotDragBegin) ed.spriteSheet.pushUndo();
      if (r.pivotDragMoved) {
        float x = r.pivotDragX, y = r.pivotDragY;
        if (ed.spriteSheet.snapPixel && sl.rect.w > 0 && sl.rect.h > 0) {   // encaixa no pixel do recorte
          x = std::round(x * static_cast<float>(sl.rect.w)) / static_cast<float>(sl.rect.w);
          y = std::round(y * static_cast<float>(sl.rect.h)) / static_cast<float>(sl.rect.h);
        }
        ss_::movePivot(sl, r.pivotDragIdx, x, y);
        dirty = true;
      }
    }
    if (r.renameCommit && r.renameTarget == 2 && !r.renameText.empty()) {
      ed.spriteSheet.pushUndo();
      if (ss_::renamePivot(sl, ed.spriteActivePivot, r.renameText)) dirty = true; else ed.statusLine = "Point name already in use";
    }
  }
  if (r.renameCommit && r.renameTarget == 1 && !r.renameText.empty() && sa_::renameClip(ed.spriteClips, ed.spriteClip, r.renameText)) dirty = true;
  if (dirty) saveSpriteAsset(ed);
}

inline void applySpriteRequests(Editor& ed, SDL_Renderer* sdl, const editor::sprite_editor_panel::Requests& r) {
  using A = editor::sprite_editor_panel::Action;
  applySpritePaint(ed, sdl, r);
  applySpriteAnimRequests(ed, r);
  if (r.action == A::ModeSelect) { ed.spritePivotMode = false; ed.spritePaintMode = false; }
  if (r.action == A::TogglePivot) ed.spritePivotMode = !ed.spritePivotMode;
  if (r.action == A::ToggleAlpha) ed.spriteAlphaMode = !ed.spriteAlphaMode;
  if (r.action == A::ToggleSnapPixel) ed.spriteSheet.snapPixel = !ed.spriteSheet.snapPixel;
  if (r.action == A::TogglePivotUnits) ed.spriteSheet.pivotInPixels = !ed.spriteSheet.pivotInPixels;
  if (r.action == A::SelectAllSlices) ed.spriteSheet.selectAll();
  if (r.action == A::DuplicateSlice) ed.spriteSheet.duplicateSelected();
  if (r.action == A::BatchRename) ed.spriteSheet.batchRename("sprite", 1);
  if (r.action == A::PivotCopyAll) ed.spriteSheet.copyPivotToSelected();
  if (r.action == A::Undo && !ed.spritePaintMode) ed.spriteSheet.undo();
  if (r.action == A::Redo && !ed.spritePaintMode) ed.spriteSheet.redo();
  if (r.pickSlice >= 0) ed.spriteSheet.selectIndex(r.pickSlice, r.pickMultiCtrl, r.pickMultiShift);
  if (r.action == A::ColliderNone) ed.spriteSheet.applyColliderToSelected(editor::sprite_slicing::ColliderKind::None);
  if (r.action == A::ColliderBox) ed.spriteSheet.applyColliderToSelected(editor::sprite_slicing::ColliderKind::Box);
  if (r.action == A::ColliderCircle) ed.spriteSheet.applyColliderToSelected(editor::sprite_slicing::ColliderKind::Circle);
  if (r.action == A::ColliderOffXMinus || r.action == A::ColliderOffXPlus || r.action == A::ColliderOffYMinus || r.action == A::ColliderOffYPlus) {
    if (ed.spriteSheet.activeIndex >= 0 && ed.spriteSheet.activeIndex < static_cast<int>(ed.spriteSheet.slices.size())) {
      const auto& c = ed.spriteSheet.slices[static_cast<std::size_t>(ed.spriteSheet.activeIndex)].collider;
      const float dx = r.action == A::ColliderOffXPlus ? 2.f : (r.action == A::ColliderOffXMinus ? -2.f : 0.f);
      const float dy = r.action == A::ColliderOffYPlus ? 2.f : (r.action == A::ColliderOffYMinus ? -2.f : 0.f);
      ed.spriteSheet.applyColliderToSelected(c.kind, c.offsetX + dx, c.offsetY + dy);
    }
  }
  if (r.action == A::ExportJson && !ed.spriteSheet.imagePath.empty()) {
    const std::string rel = ed.spriteSheet.imagePath + ".sprite.json";
    saveSpriteAsset(ed);   // recortes, pontos nomeados, colisores e clipes
    ed.statusLine = "Sprite JSON exported: " + rel;
  }
  if (r.close) ed.showSpriteEditor = false;
  const tool::Entity sel = ed.selected;
  auto& w = ed.scene.world();
  ed_::SpriteRenderer* sp = w.alive(sel) ? w.get<ed_::SpriteRenderer>(sel) : nullptr;
  if (!sp) return;
  bool changed = false;
  if (r.pivotPreset >= 0 && r.pivotPreset <= 8) {
    ed.spriteSheet.applyPivotPreset(r.pivotPreset);
    const float vals[3] = {0.f, 0.5f, 1.f};
    sp->pivot[0] = vals[r.pivotPreset % 3];
    sp->pivot[1] = vals[r.pivotPreset / 3];
    changed = true;
  }
  switch (r.action) {
    case A::ColsMinus: case A::ColsPlus: {
      sp->sliceCols = std::clamp(sp->sliceCols + (r.action == A::ColsPlus ? 1 : -1), 1, 64);
      sp->useUvRect = false;
      ed.spriteSheet.setFromRects(editor::sprite_slicing::sliceByGridCount(ed.spriteSheet.texW, ed.spriteSheet.texH, sp->sliceCols, sp->sliceRows));
      changed = true;
      break;
    }
    case A::RowsMinus: case A::RowsPlus: {
      sp->sliceRows = std::clamp(sp->sliceRows + (r.action == A::RowsPlus ? 1 : -1), 1, 64);
      sp->useUvRect = false;
      ed.spriteSheet.setFromRects(editor::sprite_slicing::sliceByGridCount(ed.spriteSheet.texW, ed.spriteSheet.texH, sp->sliceCols, sp->sliceRows));
      changed = true;
      break;
    }
    default: break;
  }
  if (changed) sp->sliceIndex = std::clamp(sp->sliceIndex, 0, sp->sliceCols * sp->sliceRows - 1);
  if (r.pickFrame >= 0 && r.pickFrame < sp->sliceCols * sp->sliceRows) { sp->sliceIndex = r.pickFrame; sp->useUvRect = false; changed = true; }
  // Clique numa regiao do modo Alfa: o frame vira o retangulo normalizado dela (0..1 da imagem).
  if (r.pickRegion >= 0 && static_cast<std::size_t>(r.pickRegion) < gSpriteRegions.size()) {
    if (const tool::Texture* px = ed.lib.texture(sp->texturePath())) {
      const auto& reg = gSpriteRegions[static_cast<std::size_t>(r.pickRegion)];
      const float fw = static_cast<float>(px->w), fh = static_cast<float>(px->h);
      sp->useUvRect = true;
      sp->uvRect[0] = reg.x / fw; sp->uvRect[1] = reg.y / fh;
      sp->uvRect[2] = (reg.x + reg.w) / fw; sp->uvRect[3] = (reg.y + reg.h) / fh;
      changed = true;
    }
  }
  if (r.setPivot) {
    sp->pivot[0] = r.pivotX; sp->pivot[1] = r.pivotY; changed = true;
    const int psi = editor::sprite_editor_panel::SpriteEditorPanel::editSliceIndex(gSpriteValues);   // o recorte guarda o mesmo pivo principal
    if (psi >= 0 && psi < static_cast<int>(ed.spriteSheet.slices.size())) {
      ed.spriteSheet.slices[static_cast<std::size_t>(psi)].pivotX = r.pivotX;
      ed.spriteSheet.slices[static_cast<std::size_t>(psi)].pivotY = r.pivotY;
    }
  }
  if (r.pivotDragMoved || r.action == A::PivotMain) {   // principal arrastado/escolhido: o sprite da cena usa o mesmo pivo
    const int psi = editor::sprite_editor_panel::SpriteEditorPanel::editSliceIndex(gSpriteValues);
    if (psi >= 0 && psi < static_cast<int>(ed.spriteSheet.slices.size())) {
      const auto& sl = ed.spriteSheet.slices[static_cast<std::size_t>(psi)];
      if (!sl.pivots.empty() && (sp->pivot[0] != sl.pivotX || sp->pivot[1] != sl.pivotY)) { sp->pivot[0] = sl.pivotX; sp->pivot[1] = sl.pivotY; changed = true; }
    }
  }
  if (changed) ed_::syncSpriteMesh(w, sel);
}

inline void drawSpriteWindow(Editor& ed, SDL_Renderer* sdl) {
  if (gSpritePanel) drawSpriteSui(ed, sdl);
}

// Desenha o Sprite Editor na passada do dock em que ele esta; fora dela, nao toca no painel.
inline void drawSpritePass(Editor& ed, SDL_Renderer* sdl, bool onThisPass) {
  if (!gSpritePanel || !onThisPass) return;
  const editor::sprite_editor_panel::Values none;
  editor::sprite_editor_panel::Requests req;
  if (!gSpritePanel->draw(sdl, gSpriteFrame ? gSpriteValues : none, req)) tool::logError(std::string("Sprite Editor SpriteUI render failed: ") + SDL_GetError());
  applySpriteRequests(ed, sdl, req);
}

// --- Entrada unificada das janelas de visualizacao e eventos -------------------------------------------------

// Na build SpriteUI, a janela so existe com o painel (a fonte carregou). Sem fonte, nada e desenhado.
inline void drawSceneWindow(Editor& ed, SDL_Renderer* sdl) {
  if (gScenePanel) drawSceneSui(ed, sdl);
}

inline void drawGameWindow(Editor& ed, SDL_Renderer* sdl, bool player) {
  if (gGamePanel) drawGameSui(ed, sdl, player);
}

// Depois do RenderDrawData: os paineis desenham por cima e devolvem os pedidos do quadro. Sem quadro (janela
// fechada), o painel recebe Values vazio e so solta o estado.
// Desenha Scene e/ou Game somente na passada correta (pass 0 = acoplada no dock, pass 1 = flutuante por cima de tudo).
inline void drawViewPanelsPass(Editor& ed, SDL_Renderer* sdl, bool drawGame, bool drawScene) {
  const scene_panel::Values noScene;
  const game_panel::Values noGame;
  if (drawGame && gGamePanel) {
    game_panel::Requests req;
    if (!gGamePanel->draw(sdl, gGameFrame ? gGameValues : noGame, req)) tool::logError(std::string("Game SpriteUI render failed: ") + SDL_GetError());
    applyGameRequests(ed, req);
  }
  if (drawScene && gScenePanel) {
    scene_panel::Requests req;
    if (!gScenePanel->draw(sdl, gSceneFrame ? gSceneValues : noScene, req)) tool::logError(std::string("Scene SpriteUI render failed: ") + SDL_GetError());
    applySceneRequests(ed, req);
  }
}

// Eventos: Scene e Jogo recebem o evento; devolve true se algum deles o tratou.
inline bool forwardViewEvent(const SDL_Event& e, bool sceneShown, bool gameShown) {
  const bool sceneFrame = sceneShown && gScenePanel && gScenePanel->handleEvent(e);
  const bool gameFrame = gameShown && gGamePanel && gGamePanel->handleEvent(e);
  const bool meshFrame = gMeshPanel && gMeshPanel->visible() && gMeshPanel->handleEvent(e);
  const bool spriteFrame = gSpritePanel && gSpritePanel->visible() && gSpritePanel->handleEvent(e);
  return sceneFrame || gameFrame || meshFrame || spriteFrame;
}
