// Scene View: selecao, picking, overlays, pedidos, navegacao e textura.
#include "editor_view_internal.hpp"
#include "lock_state.hpp"
#include "alt_gesture.hpp"
#include "view_physics_links.hpp"
#include "play_queries.hpp"
#include "view_selection.hpp"

namespace {

editor::sui::Box gSceneRect;   // area da janela (pixels da janela)
editor::alt_gesture::Gesture gAlt;

// Entidade <-> id de 64 bits (o painel so guarda o id).
std::uint64_t packEntity(tool::Entity e) {
  return (static_cast<std::uint64_t>(e.index) << 32) | e.generation;
}

tool::Entity unpackEntity(std::uint64_t id) {
  return tool::Entity{static_cast<std::uint32_t>(id >> 32), static_cast<std::uint32_t>(id & 0xffffffffu)};
}

// --- Scene View ---------------------------------------------------------------------------------------------

scene_panel::Selection sceneSelection(Editor& ed) {
  scene_panel::Selection s;
  auto& w = ed.scene.world();
  if (!w.alive(ed.selected)) return s;
  const auto* t = w.get<ed_::Transform>(ed.selected);
  if (!t) return s;
  s.present = true;
  s.locked = editor::isLocked(w, ed.selected);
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
tool::Entity pickSceneAt(Editor& ed, const tool::Camera& cam, editor::sui::Box img, vm::Pixel mp) {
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
scene_panel::Probe sceneProbe(Editor& ed, const tool::Camera& cam, editor::sui::Box img, vm::Pixel p) {
  scene_panel::Probe r;
  const tool::Entity e = pickSceneAt(ed, cam, img, p);
  auto& w = ed.scene.world();
  if (!w.alive(e)) return r;
  r.found = true;
  r.id = packEntity(e);
  if (const auto* nm = w.get<ed_::Name>(e)) r.name = nm->text;
  r.locked = editor::isLocked(w, e);
  r.hidden = w.has<ed_::Inactive>(e);
  return r;
}

// Regioes do canvas: recalcula a numeracao a partir de pontos e linhas (ver canvas_regions.hpp).
void canvas_regions_refresh(ed_::CanvasComp& c) {
  editor::canvas_regions::refresh(c.regions, c.divisions, c.divisionLines);
  // Cada elemento sabe a regiao onde esta (pelo centro): acompanha quando e movido.
  for (int i = 0; i < c.count && i < ed_::kMaxUi; ++i) {
    ed_::UiElem& it = c.items[i];
    it.region = editor::canvas_regions::regionOfBox(c.regions, it.x, it.y, it.w, it.h);
  }
}

// Monta os dados da Scene do quadro: flags, selecao, particulas (abaixo), grade, cortados e icones (acima).
void buildSceneValues(Editor& ed, const tool::Camera& cam, editor::sui::Box img, editor::sui::ViewImage tex, int tw, int th) {
  scene_panel::Values v;
  v.shown = true;
  v.cam = cam;
  v.texture = tex;
  v.texW = static_cast<float>(tw);
  v.texH = static_cast<float>(th);
  v.playing = ed.playing;
  v.canvasElementSelected = ed.selectedUiElem.index >= 0;
  v.paused = ed.paused;
  v.freeFly = ed.view.freeFly;
  v.ctrlDown = editor::frameInput().ctrl;
  v.showGrid = ed.showGridScene && !ed.sceneGameMode;
  v.showGizmos = ed.showGizmos && !ed.sceneGameMode;
  v.showCulled = ed.showCulled && !ed.sceneGameMode;
  v.showPostFx = ed.showPostInScene;
  v.selectionStyle = static_cast<int>(ed.selectionStyle);
  v.altHeld = gAlt.active();
  v.gameMode = ed.sceneGameMode;
  v.spotlightReady = editor::LayerSpotlight::openLayer(ed.scene.world()) != editor::scene_layers::kAll;
  v.spotlight = ed.spotlight.on && v.spotlightReady;
  v.canvasShown = !ed.canvasView.hideAll;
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
    cb.visible = ed.canvasView.shows(ed.scene.world(), e, ed.selected);
    cb.locked = editor::isLocked(ed.scene.world(), e);                         // cadeado: sem mover nem editar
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
      if (ed.view.sceneView2D || cam.ortho) vo::buildGrid2D(cam, proj, v.grid);   // camera ortografica 2D (nao so a vista 2D do editor)
      else vo::buildGrid(cam, proj, v.grid);
    }
    if (!ed.playing) vo::buildSelection(ed, cam, proj, img, v.above);
    if (ed.showCulled) vo::buildCulled(ed, proj, img, v.above);
    vo::buildCastTraces(ed, proj, v.above);   // so existe se um script pediu .debug()
    if (ed.showGizmos) {
      vo::buildSceneIcons(ed, proj, v.above);
      vo::buildPhysics(ed, proj, v.above);
      vo::buildPhysicsLinks(ed, proj, v.above);
    } else {
      vo::buildPhysics(ed, proj, v.above, true);   // gizmos off: so os objetos com "Ver collision shape" proprio ligado
    }
    float gmx = 0.f, gmy = 0.f;
    SDL_GetMouseState(&gmx, &gmy);
    vo::buildCameraGizmo(cam, img, ed.view.sceneView2D, {gmx, gmy}, v.above);
  }
  gSceneValues = std::move(v);
}

// Item do menu de contexto da Scene (botao direito sobre um objeto).
void applySceneContext(Editor& ed, scene_panel::CtxAct act, tool::Entity e) {
  auto& w = ed.scene.world();
  if (!w.alive(e)) return;
  const bool locked = editor::isLocked(w, e), hidden = w.has<ed_::Inactive>(e);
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
      if (w.has<ed_::Locked>(e)) w.remove<ed_::Locked>(e); else w.add<ed_::Locked>(e, ed_::Locked{});
      break;
  }
}

}  // namespace

// Pedidos da Scene: aplicados no Editor com as mesmas regras de antes (botoes, flags, arrasto, menu de contexto).
void applySceneRequests(Editor& ed, const scene_panel::Requests& r) {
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
  if (r.canvasShown) { ed.canvasView.hideAll = !*r.canvasShown; ed.requestViews(); }
  if (r.spotlight) { ed.spotlight.on = *r.spotlight; ed.requestViews(); }
  if (r.colliders) { ed.sceneInfo.physics.drawColliders = *r.colliders; ed.settingsDirty = true; }   // marca a cena como modificada
  if (r.gizmoMode) (ed.meshSceneEdit ? ed.meshGizmoMode : ed.gizmoMode) = *r.gizmoMode;   // modo malha: Move/Rotate/Scale mudam o gizmo da malha
  if (r.meshEditMode) applySceneMeshMode(ed, *r.meshEditMode);
  if (ed.meshSceneEdit) applyMeshRequests(ed, r.mesh);   // mesmas funcoes do Mesh Editor isolado: selecao, gizmo, extrude, UM commit
  if (r.selectionStyle) { ed.selectionStyle = editor::styleAt(*r.selectionStyle); ed.settingsDirty = true; }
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
    if (w.alive(ce) && !editor::isLocked(w, ce)) {   // canvas travado nao muda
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
    if (w.alive(ce) && !editor::isLocked(w, ce)) {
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
    if (w.alive(ce) && !editor::isLocked(w, ce)) {
      if (auto* c = w.get<ed_::CanvasComp>(ce)) {
        editor::canvas_edit::drag(c->layout, r.canvasDrag->grip, r.canvasDrag->dx, r.canvasDrag->dy, r.canvasDrag->ppu);
      }
    }
  }
  if (r.select && w.alive(unpackEntity(*r.select))) ed.selected = unpackEntity(*r.select);
  if ((r.pos || r.rot || r.scale) && w.alive(ed.selected) && !editor::isLocked(w, ed.selected)) {
    if (auto* t = w.get<ed_::Transform>(ed.selected)) {
      for (std::size_t i = 0; i < 3; ++i) {
        // Cena 2D: o gizmo trabalha no plano XY. Move e escala nao mexem em Z (a profundidade fica);
        // rotacao so muda Z (gira o sprite no plano, em volta do eixo perpendicular a tela).
        if (r.pos && !(ed.view.sceneView2D && i == 2)) t->pos[i] = (*r.pos)[i];
        if (r.rot && (!ed.view.sceneView2D || i == 2)) t->rot[i] = (*r.rot)[i];
        if (r.scale && !(ed.view.sceneView2D && i == 2)) t->scale[i] = (*r.scale)[i];
      }
    }
  }
  if (r.snapToContact && !snapToContact(ed, ed.selected)) ed.statusLine = T("Nothing to snap to here");
  if (r.ctx) applySceneContext(ed, r.ctx->first, unpackEntity(r.ctx->second));
  if (r.deleteSelected) applySceneContext(ed, scene_panel::CtxAct::Delete, ed.selected);
}

namespace {

// Teclas do menu da Scene: W, E, R trocam o modo do gizmo; Q alterna mundo e local. A regra fica em scene_transform_menu.
void sceneMenuKeys(Editor& ed) {
  namespace stm = editor::scene_transform_menu;
  const std::pair<SDL_Scancode, stm::Action> keys[] = {
      {SDL_SCANCODE_W, stm::Action::Move}, {SDL_SCANCODE_E, stm::Action::Rotate}, {SDL_SCANCODE_R, stm::Action::Scale}, {SDL_SCANCODE_Q, stm::Action::ToggleSpace}};
  const editor::FrameInput& in = editor::frameInput();
  for (const auto& [key, action] : keys) {
    if (in.pressed[key]) stm::applyAction(action, ed.gizmoMode, ed.gizmoLocal);
  }
}

// Alt sobre a Scene: toque liga ou desliga a navegacao livre; segurar olha em volta ate soltar (alt_gesture.hpp).
void sceneAltKey(Editor& ed, bool hovered) {
  const editor::FrameInput& in = editor::frameInput();
  const auto flip = [&ed] { ed.view.toggleFreeFly(); ed.view.flyChanged = true; };
  const double now = static_cast<double>(SDL_GetTicksNS()) * 1e-9;
  if (gAlt.active() && !ed.view.freeFly) gAlt.cancel();   // saiu por outro caminho (gizmo da camera, Console)
  if (!in.typing && editor::alt_gesture::canPress(hovered, ed.view.freeFly) && in.pressed[SDL_SCANCODE_LALT] && !gAlt.active()) {
    if (!ed.view.freeFly) gAlt.press(now);
    flip();
    return;
  }
  if (!gAlt.active()) return;
  bool used = in.clicked[0] || in.clicked[1] || in.clicked[2] || in.wheel != 0.f;
  for (int k = 0; k < SDL_SCANCODE_COUNT; ++k) used = used || (k != SDL_SCANCODE_LALT && in.pressed[k]);
  const auto done = gAlt.frame(now, ed.view.mouseDX, ed.view.mouseDY, used, in.down(SDL_SCANCODE_LALT), SDL_GetKeyboardFocus() != nullptr);
  if (done == editor::alt_gesture::Result::StopLooking) flip();
  ed.requestFrame();
}

// Teclado e navegacao da Scene. Alt = navegacao livre (WASD); fora dela, W/E/R/Q mudam o menu do gizmo e o botao
// direito/meio movem a camera. Quem consome o clique no gizmo e o painel, entao aqui so vale fora do arrasto.
void sceneKeysAndNavigation(Editor& ed, bool hovered, const tool::Camera& cam, editor::sui::Box img) {
  editor::FrameInput& in = editor::frameInput();
  const bool typing = in.typing;
  const bool focused = hovered;
  sceneAltKey(ed, hovered);
  // Clique no gizmo de orientacao da camera (X/-X/Y/-Y/Z/-Z/Persp): alinha a camera instantaneamente.
  if (hovered && !ed.sceneGameMode && in.clicked[0] && !gScenePanel->dragging()) {
    float cmx = 0.f, cmy = 0.f;
    SDL_GetMouseState(&cmx, &cmy);
    const auto snap = vo::hitCameraGizmo(cam, img, {cmx, cmy});
    if (snap != vo::CameraAxisSnap::None) {
      constexpr float kHalfPi = 1.5707963f;
      constexpr float kPi = 3.14159265f;
      if (ed.view.freeFly) { ed.view.toggleFreeFly(); ed.view.flyChanged = true; }
      switch (snap) {
        case vo::CameraAxisSnap::PosX: ed.view.sceneView2D = false; ed.view.yaw =  kHalfPi; ed.view.pitch =  0.f;   break;
        case vo::CameraAxisSnap::NegX: ed.view.sceneView2D = false; ed.view.yaw = -kHalfPi; ed.view.pitch =  0.f;   break;
        case vo::CameraAxisSnap::PosY: ed.view.sceneView2D = false; ed.view.yaw =  0.f;     ed.view.pitch =  1.48f; break;
        case vo::CameraAxisSnap::NegY: ed.view.sceneView2D = false; ed.view.yaw =  0.f;     ed.view.pitch = -1.48f; break;
        case vo::CameraAxisSnap::PosZ: ed.view.sceneView2D = false; ed.view.yaw =  0.f;     ed.view.pitch =  0.f;   break;
        case vo::CameraAxisSnap::NegZ: ed.view.sceneView2D = false; ed.view.yaw =  kPi;     ed.view.pitch =  0.f;   break;
        case vo::CameraAxisSnap::Toggle2D: ed.view.sceneView2D = !ed.view.sceneView2D; break;
        default: break;
      }
      ed.requestFrame();
      return;
    }
  }
  if (ed.view.freeFly) {
    if (in.pressed[SDL_SCANCODE_ESCAPE]) { ed.view.toggleFreeFly(); ed.view.flyChanged = true; return; }
    ed.view.flyLook(ed.view.mouseDX, ed.view.mouseDY);
    ed.view.mouseDX = ed.view.mouseDY = 0.f;
    auto key = [&in](SDL_Scancode k) { return in.down(k) ? 1.f : 0.f; };
    ed.view.flyMove(in.dt, key(SDL_SCANCODE_W) - key(SDL_SCANCODE_S), key(SDL_SCANCODE_D) - key(SDL_SCANCODE_A), key(SDL_SCANCODE_E) - key(SDL_SCANCODE_Q), in.shift);
    if (in.wheel != 0.f) ed.view.flySpeed = std::clamp(ed.view.flySpeed * (1.f + in.wheel * 0.15f), 0.5f, 500.f);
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
    ed.view.yaw -= in.mdx * 0.008f;
    ed.view.pitch = std::clamp(ed.view.pitch + in.mdy * 0.008f, -1.5f, 1.5f);
  }
  if (navMid && in.held[1]) {
    const tool::Camera sceneCam = ed.view.sceneCamera(ed.sceneInfo.render.drawDistance);
    const tool::Vec3 f = tool::normalize(sceneCam.target - sceneCam.eye), r = tool::normalize(tool::cross(f, {0, 1, 0})), u = tool::cross(r, f);
    const float k = ed.view.dist * 0.0016f;
    ed.view.target = ed.view.target - r * (in.mdx * k) + u * (in.mdy * k);
  }
  // [AI-PARAM] Limite de afastamento da camera da Scene: 5000m (antes 200m impedia navegar terrenos grandes).
  ed.view.dist = std::clamp(ed.view.dist - in.wheel * ed.view.dist * 0.1f, 0.5f, 5000.f);
}

// Textura da Scene: renderiza (ou reusa, com a cena ociosa) no tamanho da imagem.
editor::sui::ViewImage updateSceneTexture(Editor& ed, SDL_Renderer* sdl, const tool::Camera& cam, int w, int h, int& tw, int& th) {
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
    const tool::u8* raw = nullptr;
    {
      const auto lit = ed.spotlight.view(ed.scene.world(), !ed.sceneGameMode);   // so esta vista
      raw = ed.renderView(useCam, rw, rh, editor::Zone::SceneRender, fxPtr, 0, layerMask);
    }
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

void drawSceneSui(Editor& ed, SDL_Renderer* sdl) {
  // A janela (moldura, titulo, X, "?") e do painel SpriteUI: aqui so pegamos a area da cena e montamos os Values.
  int winW = 0, winH = 0;
  SDL_GetWindowSize(editor::sui::UiWindowOf(sdl), &winW, &winH);
  if (winW <= 0 || winH <= 0) return;
  gSceneFrame = true;
  gSceneRect = gScenePanel->prepare(static_cast<float>(winW), static_cast<float>(winH));
  const editor::sui::Box img = scene_panel::imageArea(gSceneRect);
  const tool::Camera cam = ed.view.sceneCamera(ed.sceneInfo.render.drawDistance);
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

}  // namespace

void drawSceneWindow(Editor& ed, SDL_Renderer* sdl) {
  if (gScenePanel) drawSceneSui(ed, sdl);
}
