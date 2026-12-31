// Implementacao de scene_view_panel.hpp (plano 12, etapa 4).
#include "game_fullscreen.hpp"
#include "scene_view_panel.hpp"

#include "keycap.hpp"
#include "overflow_tips.hpp"
#include "ui_anim_color.hpp"
#include "window_help_icon.hpp"

#include <cstdio>

namespace editor::scene_view_panel {

namespace {

// Cores da paleta em uso (theme_colors.hpp), refeitas no inicio de draw(): trocar o tema repinta a janela.
// kHighlight (amarelo de selecao) e as cores dos eixos do gizmo ficam fixos: sao identidade, nao tema.
void refreshPalette() {
  const editor::theme_colors::Colors t = editor::theme_colors::Active();
  auto c = [](const editor::palette::Rgb& x) { return view::rgbaF(x.r, x.g, x.b, x.a); };
  kPanelFill = c(editor::theme_colors::WithAlpha(t.panel, 250.f / 255.f));
  kPanelEdge = c(t.hairline);   // Q-198: contorno calmo
  kButtonFill = c(t.btn);
  kButtonOn = c(t.toggleOn);    // Q-198: ligado = degrau de superficie; o destaque vai no texto (kOnText)
  kOnText = c(t.toggleOnText);
  kText = c(t.text);
  kTextDim = c(t.textDim);
  kAccent = c(t.accent);
  kField = c(t.field);
  kMenuFill = c(editor::theme_colors::WithAlpha(t.surface, 250.f / 255.f));
  kFloatFill = c(editor::theme_colors::WithAlpha(t.panel, 230.f / 255.f));
}

}  // namespace

bool ScenePanel::handleEvent(const SDL_Event& e) {
  switch (e.type) {
    case SDL_EVENT_MOUSE_MOTION:
      queue_.push_back({In::Kind::Move, 0, e.motion.x, e.motion.y});
      break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
      if (e.button.button == SDL_BUTTON_LEFT && frameDown(e.button.x, e.button.y)) return true;
      queue_.push_back({In::Kind::Down, e.button.button, e.button.x, e.button.y});
      break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
      queue_.push_back({In::Kind::Up, e.button.button, e.button.x, e.button.y});
      break;
    case SDL_EVENT_KEY_DOWN:
      if (!e.key.repeat && e.key.key == SDLK_ESCAPE) queue_.push_back({In::Kind::Escape, 0, 0.f, 0.f});
      else if (!e.key.repeat && !SDL_TextInputActive(SDL_GetWindowFromID(e.key.windowID))) queue_.push_back({In::Kind::Key, 0, 0.f, 0.f, e.key.key, e.key.mod});   // modo malha: 1/2/3 e atalhos do Mesh Editor
      break;
    default: break;
  }
  return false;
}

sui::Box ScenePanel::prepare(float winW, float winH) {
  frame_.placeIn(winW, winH, dock_, std::max(320.f, winW * 0.6f), std::max(240.f, winH * 0.6f));
  const SU::Rect c = frame_.content();
  rect_ = frame_.minimized() ? sui::Box{} : sui::Box{c.position.x, c.position.y, c.size.x, c.size.y};
  return rect_;
}

bool ScenePanel::draw(SDL_Renderer* renderer, const Values& v, Requests& out) {
  refreshPalette();
  visible_ = v.shown;
  out.close = closeRequested_;
  out.help = helpRequested_;
  closeRequested_ = helpRequested_ = false;
  if (!visible_) {
    queue_.clear();
    ctx_.Close();
    dragging_ = false;
    canvasDragging_ = false;
    canvasUp_ = false;
    mg_ = MGest::None;
    mBodyDown_ = false;
    frame_.reset();
    return true;
  }
  if (!frame_.placed()) return true;   // prepare() ainda nao rodou neste quadro
  const bool minimized = frame_.minimized();
  const sui::Box img = imageArea(rect_);
  meshFrameBegin(v, out);
  if (!minimized) {
    for (const In& ev : queue_) process(ev, v, img, out);
  }
  queue_.clear();
  meshFrameEnd(v, out);
  if (dragging_) updateDrag(v, out);
  if (canvasDragging_ && !minimized) {
    // Delta desde o quadro anterior; o soltar fecha o arrasto depois de mandar o ultimo pedaco.
    const float dx = mouse_.x - canvasLast_.x, dy = mouse_.y - canvasLast_.y;
    if (dx != 0.f || dy != 0.f) out.canvasDrag = Requests::CanvasDrag{canvasId_, dx, dy, canvasGrip_, canvasPpu_};
    canvasLast_ = mouse_;
    if (canvasUp_) {
      canvasDragging_ = false;
      canvasUp_ = false;
    }
  }

  if (divisionDragging_ && !minimized && divisionBox_.w > 0.f && divisionBox_.h > 0.f) {
    const float fx = canvas_division::clamp01((mouse_.x - divisionBox_.x) / divisionBox_.w);
    const float fy = canvas_division::clamp01((mouse_.y - divisionBox_.y) / divisionBox_.h);
    out.division = Requests::DivisionEdit{divisionId_, Requests::DivisionOp::Move, divisionIndex_, fx, fy};
  }

  view::ShapeList overlay;
  if (!minimized && img.w >= 1.f && img.h >= 1.f) {
    const vm::Projection proj = vm::Projection::make(v.cam, areaOf(img));
    overlay.append(v.below);
    overlay.append(v.grid);
    overlay.append(v.above);
    buildCanvases(v, img, overlay);
    if (v.showGizmos && !v.playing && v.sel.present && !v.meshEdit) addGizmo(v, proj, overlay);
    if (meshOn(v)) addMeshOverlay(v, img, overlay);
  }
  view::ShapeList chrome;
  if (!minimized) {
    buildToolbar(v, chrome);
    buildFloatingBar(v, img, chrome);
    buildPopup(img, chrome);
  }
  if (dragging_) chrome.text({mouse_.x + 14.f, mouse_.y + 12.f}, readout_, kFont, kHighlight);
  buildHeader(chrome);

  // Moldura por tras (zOrder -2), depois o corpo, a imagem, as sobreposicoes e a barra.
  const SU::Rect frame = frame_.rect();
  std::vector<SR::ClipRectGPU> clips{{frame.position.x, frame.position.y, frame.position.x + frame.size.x, frame.position.y + frame.size.y}, {img.x, img.y, img.x + img.w, img.y + img.h}};
  view::PaintList list;
  list.owner = sui::handleFor(0);
  list.clips = &clips;
  Wd::WindowFrameState st;
  st.active = true;
  st.dragging = frame_.dragging();
  st.docked = frame_.docked();
  frameColors_ = editor::window_palette::Standard();
  auto frameItems = Wd::BuildWindowFrameItems(list.owner, frame, frame_.metrics(), st, frameColors_, -2.f, list.paint);
  list.paint += frameItems.size() + 1;
  list.items.insert(list.items.end(), frameItems.begin(), frameItems.end());
  if (!minimized) {
    sui::Canvas::appendBody(list.items, rect_.x, rect_.y, rect_.w, rect_.h, view::premultiplied(kPanelFill), 0.f, list.owner, 0u, list.paint);
    appendImage(v, img, list);
    painter_.append(overlay, 1u, list);
  }
  painter_.append(chrome, 0u, list);

  sdl_.setView(kSceneSlot, v.texture);
  return view::drawPaintList(renderer, sdl_, extractor_, packet_, frameId_, clips, list);
}

void ScenePanel::process(const In& ev, const Values& v, const sui::Box& img, Requests& out) {
  const vm::Pixel p{ev.x, ev.y};
  switch (ev.kind) {
    case In::Kind::Move:
      mouse_ = p;
      if (mBodyDown_ && mg_ == MGest::None && mesh_editor_panel::isBoxDrag(p.x - mPress_.x, p.y - mPress_.y)) mg_ = MGest::Box;   // passou do limiar: vira caixa
      if (floatDragging_) {
        floatOffset_.x = floatDragOrigin_.x + p.x - floatDragStart_.x - (img.x + kFloatMargin);
        floatOffset_.y = floatDragOrigin_.y + p.y - floatDragStart_.y - (img.y + img.h - kFloatMargin - kFloatH);
      }
      if (sliderDrag_) setSnapFromX(p.x, out);
      break;
    case In::Kind::Escape:
      ctx_.Close();
      if (meshOn(v)) {   // Esc cancela o gesto de malha; sem gesto, sai do modo (volta a Object)
        if (mg_ != MGest::None) meshCancel(out);
        else if (img.contains(mouse_.x, mouse_.y)) out.meshEditMode = -1;
      }
      break;
    case In::Kind::Key:
      if (meshOn(v) && img.contains(mouse_.x, mouse_.y)) meshKey(ev, v, out);
      else if (ev.key == SDLK_DELETE && vm::deleteKeyRemovesObject(img.contains(mouse_.x, mouse_.y), v.sel.present, v.canvasElementSelected, v.playing, v.meshEdit)) out.deleteSelected = true;
      break;
    case In::Kind::Down:
      if (ev.button == SDL_BUTTON_LEFT) onLeftDown(p, v, img, out);
      else if (ev.button == SDL_BUTTON_RIGHT) {
        if (meshOn(v) && mg_ != MGest::None) meshCancel(out);   // botao direito cancela o gesto de malha
        rightDown_ = true;
        rightStart_ = p;
      }
      break;
    case In::Kind::Up:
      if (ev.button == SDL_BUTTON_LEFT && meshOn(v)) meshLeftUp(p, v, img, out);
      if (ev.button == SDL_BUTTON_LEFT) {
        dragging_ = false;
        sliderDrag_ = false;
        floatDragging_ = false;
        if (canvasDragging_) canvasUp_ = true;
        divisionDragging_ = false;
      }
      if (ev.button == SDL_BUTTON_RIGHT && rightDown_) {
        rightDown_ = false;
        const float dx = p.x - rightStart_.x, dy = p.y - rightStart_.y;
        if (dx * dx + dy * dy < kClickSlop * kClickSlop && img.contains(p.x, p.y) && !v.freeFly && !v.meshEdit) openMenu(p, v, out);
      }
      break;
  }
  mouse_ = p;
}

bool ScenePanel::frameDown(float x, float y) {
  const window_frame::Event ev = frame_.buttonAt({x, y});
  if (ev == window_frame::Event::Close) closeRequested_ = true;
  if (ev == window_frame::Event::Help) helpRequested_ = true;
  return ev != window_frame::Event::None;
}

void ScenePanel::buildHeader(view::ShapeList& out) {
  const SU::Rect head = frame_.header();
  const SU::Rect grip = frame_.gripRect();
  const SU::Rect help = frame_.helpRect();
  const vm::Pixel hc{help.position.x + help.size.x * 0.5f, help.position.y + help.size.y * 0.5f};
  const editor::palette::Rgb hb = editor::window_help_icon::BubbleRgb(help);
  out.circleFilled(hc, help.size.x * 0.5f, view::rgbaF(hb.r, hb.g, hb.b, 1.f));
  const SU::Vec2 qo = editor::window_help_icon::GlyphOrigin(help, *text_.line("?", kFont));
  out.text({qo.x, qo.y}, "?", kFont, kText);
  const float tx = frame_.titleTextX();
  const float ty = head.position.y + (head.size.y - kTitleFont) * 0.5f;
  out.text({tx, ty}, editor::T("Scene"), kTitleFont, kText);
  out.text({tx + 0.7f, ty}, editor::T("Scene"), kTitleFont, kText);
  const float cx = grip.position.x + grip.size.x * 0.5f, cy = grip.position.y + grip.size.y * 0.5f;
  for (int c = 0; c < 2; ++c) {
    for (int r = 0; r < 3; ++r) {
      const vm::Pixel a{cx - 3.f + 4.f * static_cast<float>(c), cy - 4.f + 4.f * static_cast<float>(r)};
      out.rectFilled(a, {a.x + 2.f, a.y + 2.f}, kTextDim);
    }
  }
}

void ScenePanel::onLeftDown(vm::Pixel p, const Values& v, const sui::Box& img, Requests& out) {
  if (ctx_.IsOpen()) {   // menu aberto: clique numa linha escolhe; fora dele, fecha e segue o clique
    const int row = rowAt(p);
    if (row >= 0) {
      if (ctx_.Click(0, static_cast<std::size_t>(row)) == Wd::MenuEvent::Activated) {
        const std::size_t idx = ctx_.ActivationPath().front();
        if (idx < ctxActs_.size() && ctxActs_[idx].valid) out.ctx = std::make_pair(ctxActs_[idx].act, ctxTarget_);
      }
      ctx_.Close();
      return;
    }
    ctx_.Close();
  }
  if (const std::optional<Btn> b = buttonAt(p)) {
    press(*b, v, out);
    return;
  }
  if (floatDragHandle_.contains(p.x, p.y)) {
    floatDragging_ = true;
    floatDragStart_ = p;
    floatDragOrigin_ = {floatRect_.x, floatRect_.y};
    return;
  }
  if (sliderBox_.contains(p.x, p.y)) {
    sliderDrag_ = true;
    setSnapFromX(p.x, out);
    return;
  }
  if (floatRect_.contains(p.x, p.y)) return;
  if (img.contains(p.x, p.y)) {
    if (v.canvasEdit && startCanvas(p, v, img, out)) return;
    if (v.freeFly) return;
    if (meshOn(v)) { meshLeftDown(p, v, out); return; }   // modo malha: o clique e dos elementos, nao do objeto
    if (startGizmo(p, v)) return;
    const Probe hit = v.probe ? v.probe(p) : Probe{};
    if (hit.found) out.select = hit.id;
    return;
  }
}

bool ScenePanel::startCanvas(vm::Pixel p, const Values& v, const sui::Box& img, Requests& out) {
  for (const Values::CanvasBox& c : v.canvases) {
    if (!canvas_division::kDivisionPointsEnabled) break;   // pontos de divisao desligados: nao reage a clique
    if (!c.visible || !c.selected || c.locked) continue;   // travado: sem pontos nem linhas
    const canvas_edit::Box b = canvas_edit::boxFor(c.layout, img.w, img.h, c.ref);
    const canvas_edit::Box win{img.x + b.x, img.y + b.y, b.w, b.h};
    // Pontos de divisao do canvas selecionado: pegar um arrasta; no modo Adicionar, clicar dentro coloca um.
    const canvas_division::Rect rect{win.x, win.y, win.w, win.h};
    const int hit = canvas_division::hitAt(c.divisions, rect, p.x, p.y);
    if (hit >= 0 && v.divisionLine) {
      out.line = Requests::LineEdit{c.id, Requests::LineOp::Pick, static_cast<std::size_t>(hit)};
      return true;
    }
    if (hit >= 0) {
      out.selDivision = hit;
      out.selLine = -1;
      divisionDragging_ = true;
      divisionId_ = c.id;
      divisionIndex_ = static_cast<std::size_t>(hit);
      divisionBox_ = win;
      return true;
    }
    if (!v.divisionLine) {
      const int li = canvas_division::lineAt(c.divisions, c.divisionLines, rect, p.x, p.y);
      if (li >= 0) {
        out.selLine = li;
        out.selDivision = -1;
        return true;
      }
    }
    if (v.divisionAdd && win.contains(p.x, p.y) && win.w > 0.f && win.h > 0.f) {
      const float fx = canvas_division::clamp01((p.x - win.x) / win.w);
      const float fy = canvas_division::clamp01((p.y - win.y) / win.h);
      out.division = Requests::DivisionEdit{c.id, Requests::DivisionOp::Add, c.divisions.size(), fx, fy};
      out.selDivision = static_cast<int>(c.divisions.size());
      return true;
    }
  }
  for (const Values::CanvasBox& c : v.canvases) {
    if (!c.visible) continue;
    const canvas_edit::Box b = canvas_edit::boxFor(c.layout, img.w, img.h, c.ref);
    const canvas_edit::Box win{img.x + b.x, img.y + b.y, b.w, b.h};
    const canvas_edit::Grip g = canvas_edit::gripAt(win, p.x, p.y);
    if (g == canvas_edit::Grip::None) continue;
    if (!c.selected) {
      out.select = c.id;
      return true;
    }
    if (c.locked) return true;   // travado: seleciona, mas nao move nem redimensiona
    canvasDragging_ = true;
    canvasUp_ = false;
    canvasId_ = c.id;
    canvasGrip_ = g;
    canvasPpu_ = canvas_edit::pixelsPerUnit(win, c.layout);
    canvasLast_ = p;
    return true;
  }
  return false;
}

void ScenePanel::buildCanvases(const Values& v, const sui::Box& img, view::ShapeList& out) const {
  for (const Values::CanvasBox& c : v.canvases) {
    if (!c.visible) continue;
    const canvas_edit::Box b = canvas_edit::boxFor(c.layout, img.w, img.h, c.ref);
    const vm::Pixel a{img.x + b.x, img.y + b.y}, z{a.x + b.w, a.y + b.h};
    const view::Color edge = c.selected ? kHighlight : kTextDim;
    out.line(a, {z.x, a.y}, 1.f, edge);
    out.line({z.x, a.y}, z, 1.f, edge);
    out.line(z, {a.x, z.y}, 1.f, edge);
    out.line({a.x, z.y}, a, 1.f, edge);
    out.text({a.x + 4.f, a.y + 4.f}, T("Canvas"), kFont, edge);
    // Linhas entre pontos (pontilhadas ou solidas); a selecionada fica em destaque.
    for (std::size_t i = 0; canvas_division::kDivisionPointsEnabled && i < c.divisionLines.size(); ++i) {
      const canvas_division::Line& l = c.divisionLines[i];
      if (l.a >= c.divisions.size() || l.b >= c.divisions.size()) continue;
      float ax = 0.f, ay = 0.f, bx = 0.f, by = 0.f;
      canvas_division::toPixels(c.divisions[l.a], {a.x, a.y, b.w, b.h}, ax, ay);
      canvas_division::toPixels(c.divisions[l.b], {a.x, a.y, b.w, b.h}, bx, by);
      const view::Color col = c.selected && static_cast<int>(i) == v.selLine ? kHighlight : kTextDim;
      if (!l.dotted) {
        out.line({ax, ay}, {bx, by}, 1.f, col);
      } else {
        const float dx = bx - ax, dy = by - ay, len = std::sqrt(dx * dx + dy * dy);
        const int steps = static_cast<int>(len / 8.f);
        for (int k = 0; k < steps; ++k) {
          const float t0 = static_cast<float>(k) / static_cast<float>(steps), t1 = (static_cast<float>(k) + 0.5f) / static_cast<float>(steps);
          out.line({ax + dx * t0, ay + dy * t0}, {ax + dx * t1, ay + dy * t1}, 1.f, col);
        }
      }
    }
    // Numero de cada regiao, no centro dela.
    for (int id = 1; canvas_division::kDivisionPointsEnabled && id < c.regions.next; ++id) {
      float rx = 0.f, ry = 0.f;
      if (!canvas_regions::centerOf(c.regions, id, rx, ry)) continue;
      out.text({a.x + rx * b.w - 4.f, a.y + ry * b.h - 6.f}, std::to_string(id), kFont, edge);
    }
    // Pontos de divisao: cruz e nome (viewpoint). O ponto selecionado fica em destaque.
    for (std::size_t i = 0; canvas_division::kDivisionPointsEnabled && i < c.divisions.size(); ++i) {
      float px = 0.f, py = 0.f;
      canvas_division::toPixels(c.divisions[i], {a.x, a.y, b.w, b.h}, px, py);
      const bool sel = c.selected && static_cast<int>(i) == v.selDivision;
      const view::Color cross = sel ? kHighlight : edge;
      out.line({px - 6.f, py}, {px + 6.f, py}, 1.f, cross);
      out.line({px, py - 6.f}, {px, py + 6.f}, 1.f, cross);
      out.text({px + 8.f, py - 8.f}, canvas_division::displayName(c.divisions[i], i), kFont, cross);
    }
    if (c.selected && v.canvasEdit) {
      // Alcas do modo Edit canvas: a ancora (canto superior esquerdo, move) e o canto inferior direito (redimensiona).
      out.rectFilled({a.x - 4.f, a.y - 4.f}, {a.x + 4.f, a.y + 4.f}, kHighlight, 1.f);
      out.rectFilled({z.x - 4.f, z.y - 4.f}, {z.x + 4.f, z.y + 4.f}, kHighlight, 1.f);
    }
  }
}

static void removeSelectedLine(const Values& v, Requests& out) {
  for (const Values::CanvasBox& c : v.canvases) {
    if (!c.selected || v.selLine < 0) continue;
    out.line = Requests::LineEdit{c.id, Requests::LineOp::Remove, static_cast<std::size_t>(v.selLine)};
    out.selLine = -1;
  }
}

static void removeSelectedPoint(const Values& v, Requests& out) {
  for (const Values::CanvasBox& c : v.canvases) {
    if (!c.selected || v.selDivision < 0) continue;
    out.division = Requests::DivisionEdit{c.id, Requests::DivisionOp::Remove, static_cast<std::size_t>(v.selDivision), 0.f, 0.f};
    out.selDivision = -1;
  }
}

void ScenePanel::press(Btn b, const Values& v, Requests& out) {
  switch (b) {
    case Btn::PlayStop: out.playToggle = true; break;
    case Btn::Pause: out.pauseToggle = true; break;
    case Btn::Step: out.stepOnce = true; break;
    case Btn::Full: gameFullscreen().toggle(); break;
    case Btn::Grid: out.grid = !v.showGrid; break;
    case Btn::Gizmos: out.gizmos = !v.showGizmos; break;
    case Btn::Culled: out.culled = !v.showCulled; break;
    case Btn::PostFx: out.postFx = !v.showPostFx; break;
    case Btn::SelStyle: out.selectionStyle = static_cast<int>(editor::nextStyle(editor::styleAt(v.selectionStyle))); break;
    case Btn::GameMode: out.gameMode = !v.gameMode; break;
    case Btn::Colliders: out.colliders = !v.showColliders; break;
    case Btn::Spotlight: out.spotlight = !v.spotlight; break;
    case Btn::CanvasShown: out.canvasShown = !v.canvasShown; break;
    case Btn::Mode0: out.gizmoMode = 0; break;
    case Btn::Mode1: out.gizmoMode = 1; break;
    case Btn::Mode2: out.gizmoMode = 2; break;
    case Btn::Magnet: out.snapOn = !v.snapOn; break;
    case Btn::Space: out.localSpace = !v.localSpace; break;
    case Btn::SnapContact: out.snapToContact = true; break;
    case Btn::MeshObj: out.meshEditMode = -1; break;
    case Btn::MeshVert: out.meshEditMode = 0; break;
    case Btn::MeshEdge: out.meshEditMode = 1; break;
    case Btn::MeshFace: out.meshEditMode = 2; break;
    case Btn::EditCanvas: out.canvasEdit = !v.canvasEdit; break;
    case Btn::AddPoint: out.divisionAdd = !v.divisionAdd; break;
    case Btn::AddLine: out.divisionLine = !v.divisionLine; out.lineFrom = -1; break;
    case Btn::DottedLine: out.dottedLine = !v.dottedLine; break;
    case Btn::RemoveLine: removeSelectedLine(v, out); break;
    case Btn::RemovePoint: removeSelectedPoint(v, out); break;
  }
}

bool ScenePanel::startGizmo(vm::Pixel p, const Values& v) {
  if (!v.showGizmos || v.playing || !v.sel.present || v.sel.locked) return false;
  const vm::Projection proj = vm::Projection::make(v.cam, areaOf(imageArea(rect_)));
  const vm::Gizmo g = gizmoOf(v);
  vm::Pixel center{};
  if (!proj.point(v.sel.worldPos, center)) return false;
  const vm::Mode mode = modeOf(v);
  vm::Gizmo at = g;
  at.center = center;
  const vm::Handle hot = vm::hitTest(proj, at, mode, p);
  if (hot == vm::Handle::None) return false;
  start_ = {};
  start_.mode = mode;
  start_.handle = hot;
  start_.pos = v.sel.pos;
  start_.rot = v.sel.rot;
  start_.scale = v.sel.scale;
  start_.mouse0 = p;
  start_.startWorld = v.sel.worldPos;
  start_.angle0 = std::atan2(p.y - center.y, p.x - center.x);
  start_.gizmo = at;
  start_.eye = v.cam.eye;
  start_.worldAxes = !v.localSpace;
  start_.hasParent = v.sel.hasParent;
  start_.parentInv = v.sel.parentInv;
  dragging_ = true;
  return true;
}

void ScenePanel::updateDrag(const Values& v, Requests& out) {
  vm::DragFrame f;
  f.mouse = mouse_;
  f.snap = v.ctrlDown || v.snapOn;
  f.snapStep = v.snapStep;
  f.proj = vm::Projection::make(v.cam, areaOf(imageArea(rect_)));
  const vm::DragResult r = vm::dragEdit(start_, f);
  if (!r.changed) return;
  out.pos = r.pos;
  out.rot = r.rot;
  out.scale = r.scale;
  readout_ = r.readout;
}

void ScenePanel::openMenu(vm::Pixel p, const Values& v, Requests& out) {
  const Probe hit = v.probe ? v.probe(p) : Probe{};
  if (!hit.found) return;
  out.select = hit.id;
  ctxTarget_ = hit.id;
  std::vector<Wd::MenuItem> items;
  ctxActs_.clear();
  auto add = [&](std::string label, std::string shortcut, bool disabled, bool hasAct, CtxAct act) {
    Wd::MenuItem it;
    it.label = std::move(label);
    it.shortcut = std::move(shortcut);
    it.disabled = disabled;
    items.push_back(std::move(it));
    ctxActs_.push_back({act, hasAct});
  };
  auto sep = [&]() {
    Wd::MenuItem it;
    it.kind = Wd::MenuItemKind::Separator;
    items.push_back(it);
    ctxActs_.push_back({CtxAct::Inspector, false});
  };
  add(hit.name.empty() ? T("(unnamed)") : hit.name, "", true, false, CtxAct::Inspector);
  sep();
  add(T("Edit in Inspector"), "", false, true, CtxAct::Inspector);
  add(T("Focus"), "", false, true, CtxAct::Focus);
  add(T("Duplicate"), "", false, true, CtxAct::Duplicate);
  add(T("Delete"), "Del", hit.locked, true, CtxAct::Delete);
  sep();
  add(T("Snap to contact"), "", hit.locked, true, CtxAct::SnapToContact);
  sep();
  add(hit.hidden ? T("Show") : T("Hide"), "", false, true, CtxAct::ToggleHidden);
  add(hit.locked ? T("Unlock") : T("Lock"), "", false, true, CtxAct::ToggleLocked);
  ctxPos_ = p;
  ctx_.Open(items);
}

void ScenePanel::meshFrameBegin(const Values& v, Requests& out) {
  mgz_ = {};
  if (!meshOn(v)) {   // modo desligado no meio de um gesto: descarta sem gravar
    if (mg_ == MGest::Gizmo) out.mesh.gizmoEnd = 4;
    if (mg_ == MGest::Extrude) out.mesh.opEnd = 2;
    mg_ = MGest::None;
    mBodyDown_ = false;
    return;
  }
  if (v.mesh.gizmoOk) {
    mgz_.g = v.mesh.gizmo;
    mgz_.proj = vm::Projection::make(v.mesh.cam, v.mesh.area);
    mgz_.ok = mgz_.proj.point(mgz_.g.origin, mgz_.g.center);   // pivo atras da camera: sem gizmo
    mgz_.mode = std::clamp(v.mesh.gizmoMode, 0, 2);
    mgz_.local = v.mesh.gizmoLocal;
    mgz_.eye = v.mesh.cam.eye;
  }
  if (mg_ == MGest::Extrude) {   // o host abre o operador no quadro do pedido; se nao abriu (sem faces), larga o gesto
    if (mgArm_) mgArm_ = false;
    else if (!v.mesh.modalActive) mg_ = MGest::None;
  } else if (v.mesh.modalActive && mg_ == MGest::None) {   // E/I pelo teclado: o mouse passa a dirigir o operador
    mg_ = MGest::Extrude;
    mgLastX_ = mouse_.x;
  }
}

void ScenePanel::meshFrameEnd(const Values& v, Requests& out) {
  if (!meshOn(v)) return;
  mesh_editor_panel::Requests& m = out.mesh;
  if (mg_ == MGest::Gizmo || m.gizmoEnd != 0) {
    m.gizmoPhase = mgStart_ ? 1 : (m.gizmoEnd == 4 ? 0 : 2);
    mgStart_ = false;
    m.gizmoHandle = mgHandle_;
    m.gizmoStartMouse = mgStartMouse_;
    m.gizmoMouse = mouse_;
    m.gizmo = mgzDrag_.g;
    m.gizmoProj = mgzDrag_.proj;
    m.gizmoEye = mgzDrag_.eye;
    m.gizmoMode = mgzDrag_.mode;
    m.gizmoLocal = mgzDrag_.local;
    m.gizmoCtrl = (SDL_GetModState() & SDL_KMOD_CTRL) != 0;
  }
  if (mg_ == MGest::Extrude && v.mesh.modalActive) {
    m.opDx += mouse_.x - mgLastX_;
    mgLastX_ = mouse_.x;
  }
}

void ScenePanel::meshCancel(Requests& out) {
  if (mg_ == MGest::Gizmo) out.mesh.gizmoEnd = 4;
  else if (mg_ == MGest::Extrude) out.mesh.opEnd = 2;
  mg_ = MGest::None;
  mBodyDown_ = false;
}

void ScenePanel::meshLeftDown(vm::Pixel p, const Values& v, Requests& out) {
  if (mg_ == MGest::Extrude) { out.mesh.opEnd = 1; mg_ = MGest::None; return; }   // operador iniciado por tecla: clique confirma
  mPress_ = p;
  if (mgz_.ok) {
    const vm::Handle hot = vm::hitTest(mgz_.proj, mgz_.g, static_cast<vm::Mode>(mgz_.mode), p);
    if (hot != vm::Handle::None) {
      if ((SDL_GetModState() & SDL_KMOD_SHIFT) != 0 && v.mesh.canExtrude) {   // Shift+arrastar a alca: extrude (operador modal do host)
        mg_ = MGest::Extrude;
        mgArm_ = true;
        mgLastX_ = p.x;
        out.mesh.action = mesh_editor_panel::kActExtrude;
        return;
      }
      mg_ = MGest::Gizmo;
      mgzDrag_ = mgz_;
      mgHandle_ = static_cast<int>(hot);
      mgStartMouse_ = p;
      mgStart_ = true;
      return;
    }
  }
  mBodyDown_ = true;
}

void ScenePanel::meshLeftUp(vm::Pixel p, const Values& v, const sui::Box& img, Requests& out) {
  mouse_ = p;
  const SDL_Keymod mods = SDL_GetModState();
  if (mg_ == MGest::Gizmo) {
    out.mesh.gizmoEnd = 3;   // soltou: o host grava UM passo
  } else if (mg_ == MGest::Extrude) {
    if (!mgArm_) out.mesh.opEnd = 1;   // Shift+arrastar solto: confirma (se ja soltou antes do host abrir, o clique confirma depois)
    else return;
  } else if (mg_ == MGest::Box) {
    mesh_edit::BoxRect r = mesh_edit::makeBox(mPress_.x, mPress_.y, p.x, p.y);
    r.x0 = std::max(r.x0, img.x); r.y0 = std::max(r.y0, img.y);
    r.x1 = std::min(r.x1, img.x + img.w); r.y1 = std::min(r.y1, img.y + img.h);
    out.mesh.box = true;
    out.mesh.boxOp = mesh_editor_panel::boxOpFor((mods & SDL_KMOD_CTRL) != 0, (mods & SDL_KMOD_SHIFT) != 0);
    out.mesh.boxIds = mesh_edit::boxSelectIds(v.mesh.px, v.mesh.pxB, v.mesh.ids, r);
  } else if (mBodyDown_) {
    out.mesh.select = true;
    out.mesh.selectAdd = (mods & (SDL_KMOD_CTRL | SDL_KMOD_SHIFT)) != 0;
    out.mesh.selectIndex = mesh_editor_panel::pickId(v.mesh, p);
  }
  mg_ = MGest::None;
  mBodyDown_ = false;
}

void ScenePanel::meshKey(const In& ev, const Values& v, Requests& out) {
  if (mg_ == MGest::Extrude) {
    if (ev.key == SDLK_RETURN || ev.key == SDLK_KP_ENTER) out.mesh.opEnd = 1;
    else if (ev.key == SDLK_BACKSPACE) out.mesh.opKeys += '\b';
    else if (ev.key >= SDLK_0 && ev.key <= SDLK_9) out.mesh.opKeys += static_cast<char>('0' + (ev.key - SDLK_0));
    else if (ev.key >= SDLK_KP_0 && ev.key <= SDLK_KP_9) out.mesh.opKeys += static_cast<char>('0' + (ev.key - SDLK_KP_0));
    else if (ev.key == SDLK_PERIOD || ev.key == SDLK_KP_PERIOD) out.mesh.opKeys += '.';
    else if (ev.key == SDLK_MINUS || ev.key == SDLK_KP_MINUS) out.mesh.opKeys += '-';
    return;
  }
  if (mg_ != MGest::None || v.mesh.modalActive) return;
  if (ev.key == SDLK_1) out.mesh.setMode = 0;
  else if (ev.key == SDLK_2) out.mesh.setMode = 1;
  else if (ev.key == SDLK_3) out.mesh.setMode = 2;
  else out.mesh.action = mesh_editor_panel::MeshEditorPanel::actionForKey(ev.key, ev.mod);
}

void ScenePanel::addMeshOverlay(const Values& v, const sui::Box& img, view::ShapeList& out) const {
  using P = mesh_editor_panel::MeshEditorPanel;
  P::addElements(v.mesh, out);
  if (v.mesh.gizmoOk) P::addGizmoShape(v.mesh, mg_ == MGest::Gizmo ? mgHandle_ : -1, mg_ == MGest::None && hovered() && !floatRect_.contains(mouse_.x, mouse_.y), mouse_, out);
  if (mg_ == MGest::Box) P::addBoxShape(mesh_edit::makeBox(mPress_.x, mPress_.y, mouse_.x, mouse_.y), out);
  out.text({img.x + 10.f, img.y + 8.f}, T("Edit Mesh: 1/2/3 element | G/R/S gizmo | Shift+drag handle: extrude | E/I modal | Esc: exit"), kFont, kTextDim);
  if (!v.mesh.note.empty()) out.text({img.x + 10.f, img.y + 26.f}, v.mesh.note, kFont, kTextDim);
}

vm::Gizmo ScenePanel::gizmoOf(const Values& v) const {
  vm::Gizmo g;
  g.origin = v.sel.worldPos;
  g.len = vm::axisLength(g.origin, v.cam.eye);
  g.axes = v.localSpace ? vm::localAxes(v.sel.world) : vm::worldAxes();
  return g;
}

std::optional<ScenePanel::Btn> ScenePanel::buttonAt(vm::Pixel p) const {
  for (const Button& b : buttons_) {
    if (b.enabled && b.box.contains(p.x, p.y)) return b.id;
  }
  return std::nullopt;
}

int ScenePanel::rowAt(vm::Pixel p) const {
  for (std::size_t i = 0; i < menuRows_.size(); ++i) {
    if (menuRows_[i].second && menuRows_[i].first.contains(p.x, p.y)) return static_cast<int>(i);
  }
  return -1;
}

void ScenePanel::addGizmo(const Values& v, const vm::Projection& proj, view::ShapeList& out) const {
  vm::Gizmo g = gizmoOf(v);
  if (!proj.point(g.origin, g.center)) return;
  const vm::Mode mode = modeOf(v);
  const vm::Handle shown = dragging_ ? start_.handle : hotHandle(proj, g, mode);
  for (const vm::Stroke& s : vm::strokes(proj, g, mode, shown)) out.line(s.a, s.b, s.highlighted ? 3.5f : 2.5f, handleColor(s.handle, s.highlighted));
  if (mode != vm::Mode::Rotate) {
    for (int i = 0; i < 3; ++i) {
      vm::Pixel tip{};
      if (!proj.point(g.origin + g.axes[static_cast<std::size_t>(i)] * g.len, tip)) continue;
      const vm::Handle h = static_cast<vm::Handle>(i);
      const view::Color col = handleColor(h, shown == h);
      if (mode == vm::Mode::Move) addArrowHead(out, g.center, tip, col);
      else out.rectFilled({tip.x - 5.f, tip.y - 5.f}, {tip.x + 5.f, tip.y + 5.f}, col);
    }
  }
  const view::Color c = mode == vm::Mode::Scale && shown == vm::Handle::Center ? kHighlight : view::Rgba(255, 255, 255, 220);
  out.rectFilled({g.center.x - 3.f, g.center.y - 3.f}, {g.center.x + 3.f, g.center.y + 3.f}, c);
}

void ScenePanel::addArrowHead(view::ShapeList& out, vm::Pixel from, vm::Pixel tip, view::Color col) {
  const float dx = tip.x - from.x, dy = tip.y - from.y, l = std::max(1.f, std::hypot(dx, dy));
  const float ux = dx / l, uy = dy / l;
  const vm::Pixel back{tip.x - ux * 10.f, tip.y - uy * 10.f};
  out.line(tip, {back.x - uy * 5.f, back.y + ux * 5.f}, 2.5f, col);
  out.line(tip, {back.x + uy * 5.f, back.y - ux * 5.f}, 2.5f, col);
}

view::Color ScenePanel::handleColor(vm::Handle h, bool highlighted) {
  if (highlighted) return kHighlight;
  switch (h) {
    case vm::Handle::X: return view::Rgba(235, 70, 70);
    case vm::Handle::Y: return view::Rgba(90, 220, 90);
    case vm::Handle::Z: return view::Rgba(80, 120, 245);
    default: return view::Rgba(230, 230, 230);
  }
}

void ScenePanel::appendImage(const Values& v, const sui::Box& img, view::PaintList& list) const {
  Elm::ImageSource src;
  src.textureSlice = sui::kViewSliceBase + kSceneSlot;
  src.textureSize = {v.texW, v.texH};
  src.loaded = static_cast<bool>(v.texture);
  src.fit = Elm::ImageFit::Stretch;
  const SU::Rect content{{img.x, img.y}, {img.w, img.h}};
  const std::vector<SR::UIRenderItem> built =
      Elm::BuildImageSourceItems(list.owner, content, src, {1.f, 1.f, 1.f, 1.f}, Elm::ImageStyle{}, 1u, 0.f, list.paint);
  list.paint += built.size() + 1;
  list.items.insert(list.items.end(), built.begin(), built.end());
}

void ScenePanel::splitKey(const std::string& full, std::string& label, std::string& key) {
  const std::size_t open = full.rfind(" (");
  if (open != std::string::npos && full.back() == ')' && full.size() - open - 3 <= 5 && full.size() - open > 3) {
    label = full.substr(0, open);
    key = full.substr(open + 2, full.size() - open - 3);
  } else {
    label = full;
    key.clear();
  }
}

float ScenePanel::buttonWidth(const std::string& full, float pad) const {
  std::string label, key;
  splitKey(full, label, key);
  float w = painter_.measure(label, kFont);
  if (!key.empty()) w += 6.f + keycap::width(key, [&](const std::string& k) { return painter_.measure(k, keycap::kFont); });
  return w + pad * 2.f;
}

void ScenePanel::addButton(view::ShapeList& out, float& cursor, float y, float h, const std::string& full, Btn id, bool active, bool enabled, float pad) {
  std::string label, key;
  splitKey(full, label, key);
  const float w = buttonWidth(full, pad);
  const sui::Box b{cursor, y, w, h};
  const bool hot = enabled && b.contains(mouse_.x, mouse_.y);
  const std::uint64_t k0 = static_cast<std::uint64_t>(id);
  const float on = editor::uianim::level(editor::uianim::key(editor::uianim::kSceneBtn, k0, 1), active, true);
  const float hv = editor::uianim::level(editor::uianim::key(editor::uianim::kSceneBtn, k0, 2), hot);
  const view::Color fill = mixColor(mixColor(kButtonFill, kButtonOn, on), kText, 0.08f * hv);
  out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, fill, 4.f);
  const view::Color ink = !enabled ? kTextDim : mixColor(kText, kOnText, on);
  if (on > 0.01f) out.rectFilled({b.x + 8.f, b.y + b.h - 4.f}, {b.x + b.w - 8.f, b.y + b.h - 2.f}, mixColor(fill, kAccent, on), 1.f);   // sublinhado de 2 px: o destaque como sinal
  const float tx = b.x + pad;
  const float labelW = painter_.measure(label, kFont);
  out.text({tx + labelW * 0.5f, b.y + (b.h - kFont) * 0.5f}, label, kFont, ink, true);
  if (!key.empty()) keycap::draw(out, painter_, tx + labelW + 6.f, b.y + b.h * 0.5f, key);
  buttons_.push_back({b, id, enabled});
  cursor += w + 4.f;
}

// Icone de camadas (tres losangos empilhados) e o nome. A folga dos dois lados guarda o lugar do icone.
void ScenePanel::addSpotlightButton(view::ShapeList& out, float& cursor, float y, const Values& v) {
  const float x0 = cursor;
  addButton(out, cursor, y, kBtnH, T("Layers"), Btn::Spotlight, v.spotlight, v.spotlightReady, kLayersPad);
  const view::Color ink = !v.spotlightReady ? kTextDim : v.spotlight ? kOnText : kText;
  const float cx = x0 + kLayersPad * 0.5f + 1.f, cy = y + kBtnH * 0.5f;
  for (int i = 0; i < 3; ++i) {
    const float top = cy - 3.f + static_cast<float>(i) * 3.f;
    if (i == 0) {
      out.line({cx - 6.f, top}, {cx, top - 3.f}, 1.2f, ink);
      out.line({cx, top - 3.f}, {cx + 6.f, top}, 1.2f, ink);
    }
    out.line({cx - 6.f, top}, {cx, top + 3.f}, 1.2f, ink);
    out.line({cx, top + 3.f}, {cx + 6.f, top}, 1.2f, ink);
  }
  editor::tooltip::overflow().add(x0, y, cursor - 4.f - x0, kBtnH,
                                  v.spotlightReady ? T("Highlight the open layer: everything outside it fades. Only here, never in the game.")
                                                   : T("Open a layer tab in the Hierarchy to use this. \"All\" has nothing to highlight."));
}

void ScenePanel::buildToolbar(const Values& v, view::ShapeList& out) {
  buttons_.clear();
  float x = rect_.x + kPad;
  const float y = rect_.y + (kToolbarH - kBtnH) * 0.5f;
  addButton(out, x, y, kBtnH, v.playing ? T("Stop") : T("Play"), Btn::PlayStop, v.playing, true, 9.f);
  if (v.playing) {
    addButton(out, x, y, kBtnH, v.paused ? T("Resume") : T("Pause"), Btn::Pause, v.paused, true, 9.f);
    if (v.paused) addButton(out, x, y, kBtnH, T("Step"), Btn::Step, false, true, 9.f);
  }
  addButton(out, x, y, kBtnH, T("Full screen"), Btn::Full, gameFullscreen().armed() || gameFullscreen().on(), true, 9.f);
  x += 8.f;   // entre grupos 12 px (4 do botao + 8); dentro do grupo 4
  addButton(out, x, y, kBtnH, T("Grid"), Btn::Grid, v.showGrid, true, 9.f);
  addButton(out, x, y, kBtnH, T("Gizmos"), Btn::Gizmos, v.showGizmos, true, 9.f);
  addButton(out, x, y, kBtnH, T("Culled"), Btn::Culled, v.showCulled, true, 9.f);
  addButton(out, x, y, kBtnH, T("Post-fx"), Btn::PostFx, v.showPostFx, true, 9.f);
  addButton(out, x, y, kBtnH, std::string(T("Selection")) + ": " + T(editor::kSelectionStyleNames[static_cast<int>(editor::styleAt(v.selectionStyle))]), Btn::SelStyle, v.selectionStyle != 2, true, 9.f);
  if (v.canEditMesh) {   // elemento da malha: Object = modo normal; Vertex/Edge/Face editam a malha na posicao real da cena
    x += 8.f;
    addButton(out, x, y, kBtnH, T("Object"), Btn::MeshObj, !v.meshEdit, true, 9.f);
    addButton(out, x, y, kBtnH, T("Vertex (1)"), Btn::MeshVert, v.meshEdit && v.mesh.mode == 0, !v.playing, 9.f);
    addButton(out, x, y, kBtnH, T("Edge (2)"), Btn::MeshEdge, v.meshEdit && v.mesh.mode == 1, !v.playing, 9.f);
    addButton(out, x, y, kBtnH, T("Face (3)"), Btn::MeshFace, v.meshEdit && v.mesh.mode == 2, !v.playing, 9.f);
  }
  // Dica de navegacao da Scene vai para o "?" da moldura (sem 3o "?" pontilhado na barra).
  const float right = rect_.x + rect_.w - kPad;
  if (v.freeFly) {
    const std::string hint = v.altHeld ? T("LOOKING AROUND: move the mouse; release Alt to go back")
                                       : T("FREE NAVIGATION: WASD move, Q/E down/up, Shift fast, wheel speed, Alt/Esc exit");
    out.text({x + 8.f, rect_.y + (kToolbarH - kFont) * 0.5f}, hint, kFont, kTextDim, false, std::max(0.f, right - x - 8.f));
  }
  const std::string navHint = T("right: orbit | middle: pan | wheel: zoom | tap Alt: free navigation | hold Alt: look around | double-click in Hierarchy: focus");
  const SU::Rect help = frame_.helpRect();
  if (help.size.x > 0.f && help.size.y > 0.f) {
    editor::tooltip::overflow().add(help.position.x, help.position.y, help.size.x, help.size.y, navHint);
  }
}

void ScenePanel::buildFloatingBar(const Values& v, const sui::Box& img, view::ShapeList& out) {
  if (img.w < 120.f || img.h < 60.f) return;
  char val[32];
  std::snprintf(val, sizeof val, "%.2f m", static_cast<double>(v.snapStep));
  const float valW = painter_.measure(val, kFont);
  const float totalW = floatingBarWidth(v);
  const float row2W = 8.f + kSliderW + 6.f + valW + 10.f + buttonWidth(T("Snap to contact"), 8.f) + 4.f + 8.f +
                      buttonWidth(T("GameMode"), 8.f) + 4.f;
  const float row1W = std::max(0.f, totalW - 26.f - row2W - 4.f);
  const FloatingBarLayout lay = ComputeFloatingBarLayout(row1W, row2W, img, floatOffset_.x, floatOffset_.y);
  const float x0 = lay.x0;
  const float y = lay.y;
  view::ShapeList bar;
  float x = x0 + 26.f;
  const float by = y + (kFloatH - kBtnH) * 0.5f;
  const int mode = std::clamp(v.gizmoMode, 0, 2);
  addButton(bar, x, by, kBtnH, T("Move (W)"), Btn::Mode0, mode == 0, true, 8.f);
  addButton(bar, x, by, kBtnH, T("Rotate (E)"), Btn::Mode1, mode == 1, true, 8.f);
  addButton(bar, x, by, kBtnH, T("Scale (R)"), Btn::Mode2, mode == 2, true, 8.f);
  x += 8.f;
  addButton(bar, x, by, kBtnH, T("Magnet"), Btn::Magnet, v.snapOn, true, 8.f);
  addButton(bar, x, by, kBtnH, T("View collision shape"), Btn::Colliders, v.showColliders, true, 8.f);   // liga/desliga o desenho dos colisores
  addSpotlightButton(bar, x, by, v);
  const float canvasX = x;
  addButton(bar, x, by, kBtnH, T("Canvas"), Btn::CanvasShown, v.canvasShown, true, 8.f);
  editor::tooltip::overflow().add(canvasX, by, x - 4.f - canvasX, kBtnH, T("Shows or hides every Canvas in this window. With a Canvas selected, only that one is drawn. The game does not change."));
  x += 8.f;
  addButton(bar, x, by, kBtnH, v.localSpace ? T("Local (Q)") : T("World (Q)"), Btn::Space, v.localSpace, true, 8.f);
  if (v.selCanvas) addButton(bar, x, by, kBtnH, T("Edit canvas"), Btn::EditCanvas, v.canvasEdit, true, 8.f);
  constexpr bool kDiv = canvas_division::kDivisionPointsEnabled;   // botoes de divisao so com a chave ligada
  if (kDiv && v.selCanvas && v.canvasEdit) addButton(bar, x, by, kBtnH, T("Add point"), Btn::AddPoint, v.divisionAdd, true, 8.f);
  if (kDiv && v.selCanvas && v.canvasEdit && v.selDivision >= 0) addButton(bar, x, by, kBtnH, T("Remove point"), Btn::RemovePoint, false, true, 8.f);
  if (kDiv && v.selCanvas && v.canvasEdit) addButton(bar, x, by, kBtnH, T("Line"), Btn::AddLine, v.divisionLine, true, 8.f);
  if (kDiv && v.selCanvas && v.canvasEdit && v.divisionLine) addButton(bar, x, by, kBtnH, T("Dotted"), Btn::DottedLine, v.dottedLine, true, 8.f);
  if (kDiv && v.selCanvas && v.canvasEdit && v.selLine >= 0) addButton(bar, x, by, kBtnH, T("Remove line"), Btn::RemoveLine, false, true, 8.f);
  float right = x + 4.f;
  const float y2 = lay.row2Y;
  const float by2 = y2 + (kFloatH - kBtnH) * 0.5f;
  x = lay.row2X + 8.f;
  sliderBox_ = {x, y2 + (kFloatH - 8.f) * 0.5f, kSliderW, 8.f};
  const float t = stm::sliderFromSnapStep(v.snapStep);
  bar.rectFilled({sliderBox_.x, sliderBox_.y}, {sliderBox_.x + sliderBox_.w, sliderBox_.y + sliderBox_.h}, kField, 4.f);
  bar.rectFilled({sliderBox_.x, sliderBox_.y}, {sliderBox_.x + sliderBox_.w * t, sliderBox_.y + sliderBox_.h}, kAccent, 4.f);
  const float valX = sliderBox_.x + sliderBox_.w + 6.f;
  bar.text({valX, y2 + (kFloatH - kFont) * 0.5f}, val, kFont, kText);
  x = valX + valW + 10.f;
  addButton(bar, x, by2, kBtnH, T("Snap to contact"), Btn::SnapContact, false, v.sel.present && !v.sel.locked, 8.f);
  x += 8.f;
  addButton(bar, x, by2, kBtnH, T("GameMode"), Btn::GameMode, v.gameMode, true, 8.f);
  right = std::max(right, x - 4.f + 8.f);
  floatRect_ = {x0, y, right - x0, lay.h};
  floatDragHandle_ = {x0 + 2.f, y + 3.f, 18.f, lay.h - 6.f};
  out.panel({x0, y}, {right, y + lay.h}, 6.f, kFloatFill, kPanelEdge);
  for (int i = 0; i < 3; ++i) {
    const float gx = floatDragHandle_.x + 5.f + static_cast<float>(i) * 4.f;
    bar.line({gx, y + (lay.h - 10.f) * 0.5f}, {gx, y + (lay.h + 10.f) * 0.5f}, 1.5f, kTextDim);
  }
  out.append(bar);
}

float ScenePanel::floatingBarWidth(const Values& v) const {
  float cursor = 26.f;
  const auto addWidth = [&](const std::string& label, float pad) {
    cursor += buttonWidth(label, pad) + 4.f;
  };
  addWidth(T("Move (W)"), 8.f);
  addWidth(T("Rotate (E)"), 8.f);
  addWidth(T("Scale (R)"), 8.f);
  cursor += 8.f;
  addWidth(T("Magnet"), 8.f);
  addWidth(T("View collision shape"), 8.f);   // mesma regra do botao
  addWidth(T("Layers"), kLayersPad);
  cursor += 8.f;
  addWidth(v.localSpace ? T("Local (Q)") : T("World (Q)"), 8.f);
  if (v.selCanvas) addWidth(T("Edit canvas"), 8.f);
  constexpr bool kDiv = canvas_division::kDivisionPointsEnabled;   // mesma regra dos botoes
  if (kDiv && v.selCanvas && v.canvasEdit) addWidth(T("Add point"), 8.f);
  if (kDiv && v.selCanvas && v.canvasEdit && v.selDivision >= 0) addWidth(T("Remove point"), 8.f);
  if (kDiv && v.selCanvas && v.canvasEdit) addWidth(T("Line"), 8.f);
  if (kDiv && v.selCanvas && v.canvasEdit && v.divisionLine) addWidth(T("Dotted"), 8.f);
  if (kDiv && v.selCanvas && v.canvasEdit && v.selLine >= 0) addWidth(T("Remove line"), 8.f);
  cursor += 8.f + kSliderW + 6.f;
  char val[32];
  std::snprintf(val, sizeof val, "%.2f m", static_cast<double>(v.snapStep));
  cursor += painter_.measure(val, kFont) + 10.f;
  addWidth(T("Snap to contact"), 8.f);
  cursor += 8.f;
  addWidth(T("GameMode"), 8.f);
  return cursor + 4.f;
}

void ScenePanel::buildPopup(const sui::Box& img, view::ShapeList& out) {
  menuRows_.clear();
  if (!ctx_.IsOpen()) return;
  const auto& items = ctx_.Items(0);
  float h = 0.f;
  for (const auto& it : items) h += it.kind == Wd::MenuItemKind::Separator ? kSepH : kRowH;
  const float x = std::max(img.x + 4.f, std::min(ctxPos_.x, img.x + img.w - kMenuW - 4.f));
  const float y = std::max(img.y + 4.f, std::min(ctxPos_.y, img.y + img.h - h - 4.f));
  out.panel({x, y}, {x + kMenuW, y + h}, 4.f, kMenuFill, kPanelEdge);
  const std::size_t hi = ctx_.Highlighted(0);
  float row = y;
  for (std::size_t i = 0; i < items.size(); ++i) {
    const Wd::MenuItem& it = items[i];
    if (it.kind == Wd::MenuItemKind::Separator) {
      out.line({x + 6.f, row + kSepH * 0.5f}, {x + kMenuW - 6.f, row + kSepH * 0.5f}, 1.f, kPanelEdge);
      menuRows_.push_back({{x, row, kMenuW, kSepH}, false});
      row += kSepH;
      continue;
    }
    const bool enabled = !it.disabled;
    if (i == hi && enabled) out.rectFilled({x + 2.f, row + 1.f}, {x + kMenuW - 2.f, row + kRowH - 1.f}, kButtonOn, 3.f);
    out.text({x + 10.f, row + (kRowH - kFont) * 0.5f}, it.label, kFont, enabled ? kText : kTextDim);
    if (!it.shortcut.empty()) {
      const float kw = keycap::width(it.shortcut, [&](const std::string& k) { return painter_.measure(k, keycap::kFont); });
      keycap::draw(out, painter_, x + kMenuW - 10.f - kw, row + kRowH * 0.5f, it.shortcut);   // atalho como teclas
    }
    menuRows_.push_back({{x, row, kMenuW, kRowH}, enabled});
    row += kRowH;
  }
}

}  // namespace editor::scene_view_panel
