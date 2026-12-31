// Estado compartilhado das vistas, Game View, passada unificada e eventos.
#include "editor_view_internal.hpp"
#include "editor_settings_controller.hpp"   // gPanelRouter
#include "game_screen_save.hpp"
#include "scene_flow.hpp"

editor::scene_view_panel::ScenePanel* gScenePanel = nullptr;   // dono: main (unique_ptr)
editor::game_view_panel::GamePanel* gGamePanel = nullptr;
bool gSceneFrame = false;   // a janela Scene foi desenhada neste quadro
bool gGameFrame = false;
editor::mesh_editor_panel::MeshEditorPanel* gMeshPanel = nullptr;   // dono: main (unique_ptr); Mesh Editor (escopo 3)
bool gMeshFrame = false;                                            // a janela Mesh Editor tem Values neste quadro
editor::sprite_editor_panel::SpriteEditorPanel* gSpritePanel = nullptr;   // dono: main (unique_ptr); Sprite Editor (escopo 7)
bool gSpriteFrame = false;                                          // a janela Sprite Editor tem Values neste quadro
scene_panel::Values gSceneValues;   // montado no quadro, desenhado em drawViewPanels

namespace {

editor::sui::Box gGameRect;

game_panel::Values gGameValues;

// --- Game View ----------------------------------------------------------------------------------------------

void applyGameRequests(Editor& ed, const game_panel::Requests& r) {
  if (r.close) ed.showGame = false;
  if (r.help) editor::openHelp("game");
  if (r.playToggle) { if (ed.playing) ed.stopPlay(); else ed.startPlay(); }
  if (r.pauseToggle) ed.paused = !ed.paused;
  if (r.stepOnce) ed.stepOnce = true;
  if (r.nextShape) {
    auto& s = ed.projSettings.screen;
    s.shape = (s.shape + 1) % editor::settings_model::kScreenShapeCount;
    if (s.resMode == editor::settings_model::kResolutionCustom) s.resMode = 0;   // o tamanho personalizado esconderia o formato
    saveGameScreen(ed);
  }
  if (!editor::scene_flow::covering(ed)) for (const std::string& a : r.screen.clicks) ed.uiEvents.push_back(a);
  ed.screenInput.feed(r.screen, r.heldActions, ed.paused);
}

// Textura de uma camera do jogo: renderiza (ou reusa) e sobe para o SDL_Texture da celula.
editor::sui::ViewImage updateGameTexture(Editor& ed, SDL_Renderer* sdl, std::size_t i, const tool::Camera& cam, const tool::PostFx& fx,
                                              int w, int h, int rw, int rh, bool soft, bool fsr, int& tw, int& th, std::uint64_t layerMask = ~0ull) {
  tw = (soft || fsr) ? w : rw;
  th = (soft || fsr) ? h : rh;
  const bool reuse = ed.viewsIdle() && ed.viewImageKept(ed.gameTex[i]) && ed.gameTex[i].w == tw && ed.gameTex[i].h == th &&
                     ed.gameTex[i].viewSerial == ed.viewsDirtySerial_;
  if (!reuse) {
    ed.fsrOutW = fsr ? w : 0; ed.fsrOutH = fsr ? h : 0;   // FSR 1 (GPU), ver updateSceneTexture
    const tool::u8* raw = ed.renderView(cam, rw, rh, editor::Zone::GameRender, &fx, i, layerMask);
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
void buildGameCell(Editor& ed, SDL_Renderer* sdl, std::size_t i, tool::Entity e, const gm::Rect& cell, bool fill, game_panel::Cell& out) {
  auto* t = ed.scene.world().get<ed_::Transform>(e);
  auto* c = ed.scene.world().get<ed_::CameraComp>(e);
  if (!t || !c) return;
  auto [w, h] = gm::fitPixels(cell.w, cell.h, 1920.f, 1080.f);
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
  out.image = img;
  const editor::sui::Box imgBox{img.x, img.y, img.w, img.h};
  vo::buildParticles(ed, cam, imgBox, tool::Entity{}, out.overlay);
  // Hover e pressionado dos botoes valem sempre (padrao do elemento); a acao so dispara durante o Play (game_view_panel.hpp).
  vo::buildUi(ed, e, imgBox, true, gGamePanel->hoverHit(i), gGamePanel->pressedHits(i), out);
  editor::scene_flow::draw(ed, imgBox, out.overlay);
}

void drawGameSui(Editor& ed, SDL_Renderer* sdl, bool player) {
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
  const editor::sui::Box full = player ? rect
      : editor::sui::Box{rect.x, rect.y + game_panel::kToolbarH, rect.w, std::max(0.f, rect.h - game_panel::kToolbarH)};
  gm::Rect area{full.x, full.y, full.w, full.h};
  float shapeW = 0.f, shapeH = 0.f;
  if (editor::settings_model::ScreenShape(ed.projSettings.screen, shapeW, shapeH)) area = gm::letterbox(area, shapeW, shapeH);
  const auto cams = ed.principalCameras();
  game_panel::Values v;
  v.shown = true;
  v.player = player;
  v.playing = ed.playing;
  v.paused = ed.paused;
  v.shapeLabel = T(editor::settings_model::kScreenShapeNames[static_cast<std::size_t>(ed.projSettings.screen.shape)]);
  if (cams.empty()) {
    v.message = T("No camera has the 'Principal' tag. Create a camera (Hierarchy > + Create > Main Camera) or tick 'Principal' on a camera in the Inspector.");
  } else {
    const std::size_t n = std::min<std::size_t>(2, cams.size());
    const bool vertical = ed.sceneInfo.splitVertical;
    v.cameraLabel = F("Principal cameras: %zu%s", cams.size(), cams.size() >= 2 ? (vertical ? " (vertical split)" : " (horizontal split)") : "");
    const std::vector<gm::Rect> cells = gm::splitCells(area, n, vertical, 2.f);
    const bool fill = n == 2 && ed.sceneInfo.splitFill;   // split "preencher": cada metade usa a propria area
    for (std::size_t i = 0; i < n; ++i) {
      game_panel::Cell out;
      buildGameCell(ed, sdl, i, cams[i], cells[i], fill, out);
      v.cells.push_back(std::move(out));
    }
  }
  gGameValues = std::move(v);
}

}  // namespace

void beginViewsFrame() { gSceneFrame = gGameFrame = gMeshFrame = gSpriteFrame = false; }

void drawGameWindow(Editor& ed, SDL_Renderer* sdl, bool player) {
  if (gGamePanel) drawGameSui(ed, sdl, player);
}

// Depois do RenderDrawData: os paineis desenham por cima e devolvem os pedidos do quadro. Sem quadro (janela
// fechada), o painel recebe Values vazio e so solta o estado.
// Desenha Scene e/ou Game somente na passada correta (pass 0 = acoplada no dock, pass 1 = flutuante por cima de tudo).
void drawViewPanelsPass(Editor& ed, SDL_Renderer* sdl, bool drawGame, bool drawScene) {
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

// Dedos na tela: so o jogo os recebe, um a um; o resto do editor usa o mouse que o SDL cria do primeiro dedo.
// Devolve true se o evento era de dedo (ninguem mais o trata).
bool forwardTouch(Editor& ed, const SDL_Event& e, SDL_Window* window, bool gameShown) {
  if (!gGamePanel) return false;
  if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST) gGamePanel->cancelPointers();   // o soltar pode nao chegar mais
  if (e.type < SDL_EVENT_FINGER_DOWN || e.type > SDL_EVENT_FINGER_CANCELED) return false;
  if (e.tfinger.touchID == SDL_MOUSE_TOUCHID || e.tfinger.touchID == SDL_PEN_TOUCHID) return true;   // ja chegam como mouse
  using Kind = editor::game_pointers::Event::Kind;
  int w = 0, h = 0;
  SDL_GetWindowSize(window, &w, &h);
  const float x = e.tfinger.x * static_cast<float>(w), y = e.tfinger.y * static_cast<float>(h);
  const Kind kind = e.type == SDL_EVENT_FINGER_DOWN ? Kind::Down : e.type == SDL_EVENT_FINGER_UP ? Kind::Up
                  : e.type == SDL_EVENT_FINGER_MOTION ? Kind::Move : Kind::Cancel;
  if (kind == Kind::Down) {
    namespace pr = editor::panel_router;
    const auto game = editor::dock_host::idOf(editor::dock_host::Kind::Game);
    // Em tela cheia as outras janelas estao escondidas: so uma pergunta (modal) fica por cima.
    const bool covered = editor::gameFullscreen().on() ? gPanelRouter.captureOwner() == pr::kModalHandle
                       : !gPanelRouter.mayReceive(game, x, y) || (gDock && gDock->floatingAt({x, y}, game));
    if (!gameShown || covered || !gGamePanel->containsPoint(x, y)) return true;
  }
  gGamePanel->touch({kind, static_cast<std::uint64_t>(e.tfinger.fingerID) + 1u, x, y});
  ed.requestFrame();
  return true;
}

// Eventos: Scene e Jogo recebem o evento; devolve true se algum deles o tratou.
bool forwardViewEvent(const SDL_Event& e, bool sceneShown, bool gameShown) {
  const bool sceneFrame = sceneShown && gScenePanel && gScenePanel->handleEvent(e);
  const bool gameFrame = gameShown && gGamePanel && gGamePanel->handleEvent(e);
  const bool meshFrame = gMeshPanel && gMeshPanel->visible() && gMeshPanel->handleEvent(e);
  const bool spriteFrame = gSpritePanel && gSpritePanel->visible() && gSpritePanel->handleEvent(e);
  return sceneFrame || gameFrame || meshFrame || spriteFrame;
}
