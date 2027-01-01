#pragma once

// Formas das janelas Scene e Jogo montadas a partir dos dados do Editor: particulas (e a trajetoria do objeto
// selecionado), UI do jogo, objetos cortados pela camera de jogo e formas de fisica. Cada funcao so grava em uma
// view::ShapeList (ou numa celula do jogo) e nao desenha: quem desenha e o painel SpriteUI. As contas e as cores
// sao as mesmas que fx.hpp e extra_ui.hpp usavam com ImDrawList (que continuam so na build sem SpriteUI).
//
// Exemplo: uma particula de fogo de 4 px vira um disco com halo. Uma UI "Vida" com fundo vermelho vira um
// retangulo, e o texto "Vida" entra por cima, centrado, dentro da celula da camera.
//
// Como funciona:
//   buildParticles:  particulas da vista; a trajetoria do objeto selecionado (Scene) sai antes.
//   buildUi:         elementos de UI de cada Canvas da camera (texto, painel, barra e botao). Botao vira um
//                    acerto (UiHit) na celula: o clique no Play devolve a acao dele.
//   buildCulled:     contorno vermelho dos objetos que a camera de jogo principal nao desenha.
//   buildPhysics:    contornos dos colisores (esferas e caixas) quando "Draw colliders" esta ligado.

#include "audio_debug_overlay.hpp"
#include "config_canvas_runtime.hpp"
#include "editor_hier.hpp"
#include "canvas_hud.hpp"
#include "canvas_text_place.hpp"
#include "canvas_edit.hpp"
#include "canvas_elems_model.hpp"
#include "canvas_paint.hpp"
#include "SpriteUi/Animation/AnimRegistry.hpp"
#include "canvas_widgets.hpp"
#include "ui_element_scale.hpp"
#include "image_io.hpp"
#include "view_painter.hpp"
#include "editor_state.hpp"
#include "fx.hpp"                 // uiFormat
#include "game_view_panel.hpp"
#include "scene_view_model.hpp"
#include "view_shapes.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>

namespace editor::view_overlays {

namespace vm = editor::scene_view_model;
namespace view = editor::view;
namespace gp = editor::game_view_panel;

inline constexpr float kUiFont = 15.f;   // fonte padrao do editor (AddFontFromFileTTF, 15 px)

// Contorno de retangulo com 4 linhas (cantos retos).
inline void outlineRect(view::ShapeList& out, vm::Pixel a, vm::Pixel b, view::Color col) {
  out.line({a.x, a.y}, {b.x, a.y}, 1.f, col);
  out.line({b.x, a.y}, {b.x, b.y}, 1.f, col);
  out.line({b.x, b.y}, {a.x, b.y}, 1.f, col);
  out.line({a.x, b.y}, {a.x, a.y}, 1.f, col);
}

// Particulas e trajetoria. `selected` mostra a trajetoria do objeto selecionado na Scene.
inline void buildParticles(Editor& ed, const tool::Camera& cam, sui::Box area, tool::Entity selected, view::ShapeList& out) {
  if (area.w < 2.f || area.h < 2.f) return;
  tool::World& w = ed.scene.world();
  const tool::Mat4 vp = cam.projection(area.w, area.h) * tool::Mat4::lookAt(cam.eye, cam.target, cam.up);
  const tool::Vec3 right = tool::normalize(tool::cross(tool::normalize(cam.target - cam.eye), cam.up));
  auto toScr = [&](tool::Vec3 p, vm::Pixel& s) {
    const tool::Vec4 c = vp.mul({p.x, p.y, p.z, 1.f});
    if (!cam.ortho && c.w < cam.nearZ) return false;
    s = {area.x + (c.x / c.w * 0.5f + 0.5f) * area.w, area.y + (1.f - (c.y / c.w * 0.5f + 0.5f)) * area.h};
    return true;
  };
  // Trajetoria (modulo Route) do objeto selecionado: a curva e os pontos, em coordenadas locais do objeto.
  w.each<ParticleFxComp>([&](tool::Entity e, ParticleFxComp& pc) {
    if (w.has<Inactive>(e) || e != selected) return;
    const tool::particles::Module* rm = fxmod::find(pc.fx, fxmod::ModuleKind::Route);
    if (!rm || rm->routeCount < 2) return;
    const tool::Mat4 wm = ed.worldMat(e);
    vm::Pixel prev{};
    bool hasPrev = false;
    for (int k = 0; k <= 64; ++k) {
      float l[3];
      tool::particles::routeSample(*rm, static_cast<float>(k) / 64.f, l);
      const tool::Vec4 wp = wm.mul({l[0], l[1], l[2], 1.f});
      vm::Pixel s{};
      if (!toScr({wp.x, wp.y, wp.z}, s)) { hasPrev = false; continue; }
      if (hasPrev) out.line(prev, s, 2.f, view::Rgba(255, 220, 80, 230));
      prev = s;
      hasPrev = true;
    }
    for (std::uint32_t i = 0; i < rm->routeCount; ++i) {
      const tool::Vec4 wp = wm.mul({rm->pts[i][0], rm->pts[i][1], rm->pts[i][2], 1.f});
      vm::Pixel s{};
      if (toScr({wp.x, wp.y, wp.z}, s)) {
        out.circleFilled(s, 4.f, view::Rgba(255, 220, 80, 255));
        out.circle(s, 6.f, view::Rgba(0, 0, 0, 200), 1.f);
      }
    }
  });
  // Particulas SEM GPU (renderer por software): ate ~3000 por objeto, sem teste de profundidade; a forma do efeito
  // (bolinha, quadrado, triangulo, estrela, anel, risco, fumaca) so existe nesta vista. Com a GPU ativa quem desenha e o
  // passe de particulas do GpuRenderer (profundidade, alfa ordenado, soft particles).
  if (ed.apiActive == 0) {
    w.each<ParticleFxComp>([&](tool::Entity e, ParticleFxComp& pc) {
      if (w.has<Inactive>(e)) return;
      auto fit = ed.fxRt.find(e.index);
      if (fit == ed.fxRt.end()) return;
      if (fit->second.usingEcs && ed.fxEcsWorld) {
        const auto* ec = ed.fxEcsWorld->get(fit->second.ecsHandle);
        if (!ec || ec->pool.alive() == 0) return;
        const auto& ep = ec->pool;
        const tool::u32 strideEcs = std::max<tool::u32>(1u, ep.alive() / 3000u);
        for (tool::u32 i = 0; i < ep.alive(); i += strideEcs) {
          const tool::Vec3 p{ep.px[i], ep.py[i], pc.mode2D ? 0.f : ep.pz[i]};
          vm::Pixel s{}, sr{};
          if (!toScr(p, s) || !toScr(p + right * (ep.size[i] * 0.5f), sr)) continue;
          const float r = std::max(1.f, std::hypot(sr.x - s.x, sr.y - s.y));
          if (s.x + r < area.x || s.x - r > area.x + area.w || s.y + r < area.y || s.y - r > area.y + area.h) continue;
          const tool::u32 col = ep.color[i];
          const float a = static_cast<float>(col >> 24) / 255.f;
          if (a <= 0.01f) continue;
          const float cr = static_cast<float>(col & 255u) / 255.f, cg = static_cast<float>((col >> 8) & 255u) / 255.f, cb = static_cast<float>((col >> 16) & 255u) / 255.f;
          out.circleFilled(s, r, view::rgbaF(cr, cg, cb, a * 0.6f));
        }
        return;
      }
      if (!fit->second.sys) return;
      const auto& pool = fit->second.sys->pool();
      const tool::u32 stride = std::max<tool::u32>(1u, pool.alive() / 3000u);
      tool::u32 k = 0;
      for (tool::u32 c = 0; c < pool.chunkCount(); ++c) {
        const auto& ch = pool.chunk(c);
        for (tool::u32 i = 0; i < ch.count; ++i) {
          if ((k++ % stride) != 0) continue;
          const tool::Vec3 p{ch.px[i], ch.py[i], pc.mode2D ? 0.f : ch.pz[i]};
          vm::Pixel s{}, sr{};
          if (!toScr(p, s) || !toScr(p + right * (ch.size[i] * 0.5f), sr)) continue;
          const float r = std::max(1.f, std::hypot(sr.x - s.x, sr.y - s.y));
          if (s.x + r < area.x || s.x - r > area.x + area.w || s.y + r < area.y || s.y - r > area.y + area.h) continue;
          const tool::u32 col = ch.color[i];
          const float a = std::clamp(ch.alpha[i], 0.f, 1.f) * static_cast<float>(col >> 24) / 255.f;
          if (a <= 0.01f) continue;
          const float cr = static_cast<float>(col & 255u) / 255.f, cg = static_cast<float>((col >> 8) & 255u) / 255.f, cb = static_cast<float>((col >> 16) & 255u) / 255.f;
          const view::Color cc = view::rgbaF(cr, cg, cb, a * 0.6f);
          switch (pc.fx.form) {
            case 1: out.rectFilled({s.x - r, s.y - r}, {s.x + r, s.y + r}, cc); break;
            case 2: out.triangleFilled({s.x, s.y - r * 1.2f}, {s.x - r, s.y + r * 0.8f}, {s.x + r, s.y + r * 0.8f}, cc); break;
            case 3: {   // estrela: leque de triangulos a partir do centro
              vm::Pixel pts[10];
              for (int v = 0; v < 10; ++v) {
                const float ang = -1.5708f + static_cast<float>(v) * 0.6283185f, rr = (v % 2) ? r * 0.45f : r * 1.2f;
                pts[v] = {s.x + std::cos(ang) * rr, s.y + std::sin(ang) * rr};
              }
              for (int v = 0; v < 10; ++v) out.triangleFilled(s, pts[v], pts[(v + 1) % 10], cc);
              break;
            }
            case 4: out.circle(s, r, cc, std::max(1.f, r * 0.35f)); break;
            case 5: {   // risco na direcao do movimento
              vm::Pixel q = s, qb{};
              const tool::Vec3 vel{ch.vx[i], ch.vy[i], pc.mode2D ? 0.f : ch.vz[i]};
              if (toScr(p - vel * 0.04f, qb)) q = qb;
              out.line(q, s, std::max(1.f, r * 0.8f), cc);
              break;
            }
            case 6:   // fumaca: halo leve por fora, borda densa e miolo quase transparente
              out.circleFilled(s, r, view::rgbaF(cr, cg, cb, a * 0.22f));
              out.circle(s, r * 0.82f, view::rgbaF(cr, cg, cb, a * 0.7f), std::max(1.f, r * 0.4f));
              out.circleFilled(s, r * 0.4f, view::rgbaF(cr, cg, cb, a * 0.1f));
              break;
            default: out.circleFilled(s, r, cc); break;
          }
        }
      }
    });
  }
}

// UI do jogo de uma camera: desenha os Canvas que pertencem a camEnt dentro da celula. Cada canvas se posiciona na
// area da camera (ancora e tamanho do layout); os elementos sao fracoes do canvas. Os botoes viram acertos na
// celula (com a cor de hover/pressionado vinda de hoverIdx/pressed, indices de botao da celula).
// Liga o decodificador de imagens do editor (image_io, PNG/JPEG via stb) ao cache de texturas do pintor, uma vez.
// O aviso de arquivo ausente sai no log uma unica vez por arquivo (o cache lembra a falha).
inline void bindCanvasImageLoader() {
  view::ImageCache& cache = view::ImageCache::get();
  if (cache.hasLoader()) return;
  cache.setLoader(
      [](const std::string& path, view::ImagePixels& out, std::string* err) {
        tool::Texture t;
        if (!loadImageFile(path, t, err)) return false;
        tool::render::fillHiddenColor(t.rgba, t.w, t.h);   // sem linha clara na borda da imagem
        out.w = static_cast<int>(t.w); out.h = static_cast<int>(t.h);
        if (!t.rgba.empty()) out.rgba = std::move(t.rgba);
        else t.toRgba(out.rgba);
        return !out.rgba.empty();
      },
      [](const std::string& msg) { tool::logWarn(msg); });
}

// Caminho absoluto da imagem de um elemento (relativo ao projeto). Vazio se o elemento nao tem imagem.
inline std::string canvasImagePathOf(Editor& ed, const char* rel) {
  if (!rel[0]) return {};
  const std::string full = ed.project.resolve(rel).string();
  return full.empty() ? std::string(rel) : full;   // caminho invalido: o pintor avisa e desenha o placeholder
}
inline std::string canvasImagePath(Editor& ed, const UiElem& it) { return canvasImagePathOf(ed, it.image); }

// Expande {variavel} nas entradas de Menu, List, Inventory e ListContainer usando ed.vars (mesma regra de it.text).
inline std::vector<std::string> formatUiEntries(Editor& ed, const UiElem& it) {
  const int cnt = std::clamp(it.entryCount, 0, kMaxUiEntries);
  std::vector<std::string> out;
  out.reserve(static_cast<std::size_t>(cnt));
  for (int j = 0; j < cnt; ++j) out.push_back(uiFormat(ed, it.entries[j]));
  return out;
}

inline void drawCanvasComposite(Editor& ed, view::ShapeList& out, const UiElem& it, vm::Pixel a, vm::Pixel b, float k, float fs) {
  const std::vector<std::string> entries = formatUiEntries(ed, it);
  const int count = static_cast<int>(entries.size());
  switch (static_cast<UiKind>(it.kind)) {
    case UiKind::Menu: canvas_widgets::drawMenu(out, a, b, it.color, it.radius * k, fs, k, entries, count); break;
    case UiKind::List: canvas_widgets::drawList(out, a, b, it.color, it.radius * k, fs, entries, count); break;
    case UiKind::Inventory:
      canvas_widgets::drawInventory(out, a, b, it.color, it.radius * k, fs, k, it.rows, it.cols, entries, count,
                                    canvasImagePathOf(ed, it.slotBackImage), canvasImagePathOf(ed, it.slotFrontImage), it.preserveAspect);
      break;
    case UiKind::ListContainer: canvas_widgets::drawListContainer(out, a, b, it.color, it.radius * k, fs, entries, count); break;
    default: break;
  }
}

// Registra o elemento como alvo do ponteiro e devolve o visual com hover e pressionado.
inline canvas_hud::Look canvasHit(const UiElem& it, vm::Pixel a, vm::Pixel b, canvas_hud::Look look, bool interactive, int hoverIdx,
                                  std::span<const int> pressed, gp::Cell& cell) {
  using Pad = game_pointers::Pad;
  const UiKind kind = static_cast<UiKind>(it.kind);
  const int id = static_cast<int>(cell.hits.size());
  cell.hits.push_back({a, b, it.action, kind == UiKind::Stick ? Pad::Stick : kind == UiKind::DPad ? Pad::Cross : Pad::None});
  look.hover = interactive && hoverIdx == id;
  look.down = interactive && std::find(pressed.begin(), pressed.end(), id) != pressed.end();
  return look;
}

// Desenha no estilo pronto escolhido no elemento (it.skin).
inline void drawCanvasSkin(Editor& ed, view::ShapeList& out, const UiElem& it, vm::Pixel a, vm::Pixel b, const canvas_hud::Look& look,
                           const std::string& txt, const canvas_text_place::Place& place) {
  switch (static_cast<UiKind>(it.kind)) {
    case UiKind::Menu: {
      const auto entries = formatUiEntries(ed, it);
      canvas_hud::drawSkinnedMenu(out, it, a, b, look, entries, static_cast<int>(entries.size()));
      return;
    }
    case UiKind::Window: canvas_hud::drawSkinnedWindow(out, it, a, b, look, txt); return;
    case UiKind::Bar: {
      const auto v = ed.vars.find(it.action);
      canvas_hud::drawSkinnedBar(out, it, a, b, look, v == ed.vars.end() ? 0.f : v->second / it.maxValue);
      return;
    }
    default: break;
  }
  const auto t = canvas_hud::drawSkin(out, it, a, b, look);
  if (!txt.empty()) out.textAligned({place.at.x + t.offset.x, place.at.y + t.offset.y}, txt, look.font, t.color, place.ax, place.ay, place.room, 0.f);
}

// Elemento com estilo pronto, reticula ou controle de toque. Falso = o elemento usa o desenho classico.
inline bool drawCanvasHud(Editor& ed, const UiElem& it, vm::Pixel a, vm::Pixel b, canvas_hud::Look look, const std::string& txt,
                          const canvas_text_place::Place& place, bool interactive, int hoverIdx, std::span<const int> pressed, gp::Cell& cell) {
  const UiKind kind = static_cast<UiKind>(it.kind);
  if (kind == UiKind::Reticle) { canvas_hud::drawReticle(cell.overlay, it, a, b, look.k); return true; }
  if (canvas_hud::isTouch(it.kind)) {
    look = canvasHit(it, a, b, look, interactive, hoverIdx, pressed, cell);
    canvas_hud::drawTouch(cell.overlay, it, a, b, look, interactive ? ed.screenInput.pad(it.action) : nullptr, txt);
    return true;
  }
  if (it.skin <= 0 || !canvas_hud::acceptsSkin(it.kind)) return false;
  if (kind == UiKind::Button) {
    if (it.image[0]) return false;   // botao com imagem: a imagem manda
    look = canvasHit(it, a, b, look, interactive, hoverIdx, pressed, cell);
  }
  drawCanvasSkin(ed, cell.overlay, it, a, b, look, txt, place);
  return true;
}

inline void drawCanvasButton(const UiElem& it, vm::Pixel a, vm::Pixel b, float k, const std::string& imgPath,
                             bool interactive, int hoverIdx, std::span<const int> pressed, gp::Cell& cell) {
  view::ShapeList& out = cell.overlay;
  const int k2 = static_cast<int>(cell.hits.size());
  cell.hits.push_back({a, b, it.action});
  const bool hov = interactive && hoverIdx == k2, down = interactive && std::find(pressed.begin(), pressed.end(), k2) != pressed.end();
  const float m = down ? 0.7f : hov ? 1.15f : 1.f;
  const float tint[4] = {std::min(1.f, it.color[0] * m), std::min(1.f, it.color[1] * m), std::min(1.f, it.color[2] * m), it.color[3]};
  if (!imgPath.empty()) {   // imagem de fundo no lugar da forma (sem raio: o recorte do SDL e so retangular)
    const auto q = [](float v) { return static_cast<int>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
    canvas_paint::drawImageBox(out, a, b, imgPath, view::Rgba(q(m), q(m), q(m), q(it.color[3])));   // hover/pressionado escurece ou clareia
  } else if (it.radius > 0.f) {   // borda arredondada junto com o fundo
    canvas_paint::drawBox(out, a, b, canvas_paint::shapeColor(tint), view::Rgba(255, 255, 255, 160), it.radius * k, true);
  } else {
    out.rectFilled(a, b, canvas_paint::shapeColor(tint), 0.f);
    outlineRect(out, a, b, view::Rgba(255, 255, 255, 160));
  }
}

// Caixa em pixels do elemento i no Canvas r; se tiver Window pai, devolve tambem a area cliente do pai para recorte.
inline bool elemBox(const CanvasComp& cv, int i, tool::canvas::Rect r, vm::Pixel& a, vm::Pixel& b,
                    vm::Pixel* clipA = nullptr, vm::Pixel* clipB = nullptr) {
  const UiElem& it = cv.items[i];
  const float sc = editor::ui_element_scale::clampScale(it.scale);
  const auto eb = editor::ui_element_scale::scaledBox(it.x, it.y, it.w, it.h, sc);
  const int p = canvas_elems::ParentIndex(cv, i);
  if (p < 0) {
    if (it.useAnchor9) {
      const auto ar = tool::canvas::resolveAnchoredRect(r.w, r.h, 0.f, static_cast<tool::canvas::Anchor9>(it.anchor9),
                                                        eb.x * r.w, eb.y * r.h, eb.w * r.w, eb.h * r.h);
      a = {r.x + ar.x, r.y + ar.y};
      b = {a.x + ar.w, a.y + ar.h};
    } else {
      a = {r.x + eb.x * r.w, r.y + eb.y * r.h};
      b = {a.x + eb.w * r.w, a.y + eb.h * r.h};
    }
    return false;
  }
  vm::Pixel pa{}, pb{};
  (void)elemBox(cv, p, r, pa, pb);
  const float winSc = editor::ui_element_scale::clampScale(cv.items[p].scale);
  const float winFs = kUiFont * cv.items[p].fontScale * std::max(0.5f, r.h / 600.f) * winSc;
  const float th = std::min(winFs * 2.f, (pb.y - pa.y) * 0.5f);
  const vm::Pixel ca{pa.x + 2.f, pa.y + th + 2.f};
  const vm::Pixel cb{std::max(ca.x + 1.f, pb.x - 2.f), std::max(ca.y + 1.f, pb.y - 2.f)};
  const float cw = cb.x - ca.x, ch = cb.y - ca.y;
  if (it.useAnchor9) {
    const auto ar = tool::canvas::resolveAnchoredRect(cw, ch, 0.f, static_cast<tool::canvas::Anchor9>(it.anchor9),
                                                      eb.x * cw, eb.y * ch, eb.w * cw, eb.h * ch);
    a = {ca.x + ar.x, ca.y + ar.y};
    b = {a.x + ar.w, a.y + ar.h};
  } else {
    a = {ca.x + eb.x * cw, ca.y + eb.y * ch};
    b = {a.x + eb.w * cw, a.y + eb.h * ch};
  }
  if (clipA) *clipA = ca;
  if (clipB) *clipB = cb;
  return true;
}

// Emite idx e seus descendentes ordenados por z crescente, evitando ciclos.
inline void appendCanvasNodeOrder(const CanvasComp& cv, int idx, const std::vector<std::vector<int>>& children,
                                  std::vector<char>& visited, std::vector<int>& order) {
  if (idx < 0 || static_cast<std::size_t>(idx) >= visited.size() || visited[static_cast<std::size_t>(idx)]) return;
  visited[static_cast<std::size_t>(idx)] = 1;
  order.push_back(idx);
  auto kids = children[static_cast<std::size_t>(idx)];
  std::stable_sort(kids.begin(), kids.end(), [&cv](int a, int b) { return cv.items[a].z < cv.items[b].z; });
  for (int c : kids) appendCanvasNodeOrder(cv, c, children, visited, order);
}

// Ordem de desenho do Canvas: ordena por z crescente (empate na ordem da lista), mantendo filhos de uma Window
// imediatamente apos a Window pai para que nao fiquem atras dela mesmo quando z_filho < z_window.
inline std::vector<int> canvasDrawOrder(const CanvasComp& cv) {
  const int n = std::min(cv.count, kMaxUi);
  std::vector<int> roots;
  std::vector<std::vector<int>> children(static_cast<std::size_t>(std::max(0, n)));
  for (int i = 0; i < n; ++i) {
    const int p = canvas_elems::ParentIndex(cv, i);
    if (p >= 0 && p < n) children[static_cast<std::size_t>(p)].push_back(i);
    else roots.push_back(i);
  }
  std::stable_sort(roots.begin(), roots.end(), [&cv](int a, int b) { return cv.items[a].z < cv.items[b].z; });
  std::vector<char> visited(static_cast<std::size_t>(std::max(0, n)), 0);
  std::vector<int> order;
  order.reserve(static_cast<std::size_t>(std::max(0, n)));
  for (int r : roots) appendCanvasNodeOrder(cv, r, children, visited, order);
  for (int i = 0; i < n; ++i) appendCanvasNodeOrder(cv, i, children, visited, order);
  return order;
}

inline void drawCanvasAnchorMarkers(view::ShapeList& out, tool::canvas::Rect r) {
  const view::Color col = view::Rgba(80, 210, 255, 190);
  for (int row = 0; row < 3; ++row) {
    for (int colIdx = 0; colIdx < 3; ++colIdx) {
      const float cx = r.x + (colIdx == 0 ? 0.f : (colIdx == 1 ? 0.5f : 1.f)) * r.w;
      const float cy = r.y + (row == 0 ? 0.f : (row == 1 ? 0.5f : 1.f)) * r.h;
      out.line({cx - 5.f, cy}, {cx + 5.f, cy}, 1.5f, col);
      out.line({cx, cy - 5.f}, {cx, cy + 5.f}, 1.5f, col);
    }
  }
}

inline void drawConfigCanvasOverlay(Editor& ed, tool::canvas::Rect r, view::ShapeList& out) {
  struct DummyHit { vm::Pixel a, b; std::string act; };
  struct DummyCell { view::ShapeList& overlay; std::vector<DummyHit> hits; } cell{out, {}};
  config_canvas::drawInteractive(ed, r, false, -1, {}, cell);
}

// Animacao do elemento (Fade, ScalePulse, Shake...): mexe na caixa e devolve a opacidade.
inline float animateCanvasBox(Editor& ed, const UiElem& it, float k, vm::Pixel& a, vm::Pixel& b) {
  float animAlpha = it.color[3];
  if (it.animName[0] != 0) {
    static const ToolEngine::SpriteUi::Animation::AnimRegistry kAnimReg;
    ToolEngine::SpriteUi::Animation::AnimState st;
    const float tNorm = ed.playing ? std::fmod(std::max(0.f, static_cast<float>(ed.time)), 1.f) : 0.5f;
    if (kAnimReg.evaluate(it.animName, tNorm, 1.f, ToolEngine::SpriteUi::Animation::Easing::EaseInOutCubic, st)) {
      const float cx = (a.x + b.x) * 0.5f + st.offsetX * k, cy = (a.y + b.y) * 0.5f + st.offsetY * k;
      const float hw = (b.x - a.x) * 0.5f * st.scaleX, hh = (b.y - a.y) * 0.5f * st.scaleY;
      a = {cx - hw, cy - hh}; b = {cx + hw, cy + hh};
      animAlpha = std::clamp(animAlpha * st.opacity, 0.f, 1.f);
    }
  }
  return animAlpha;
}

// Um canvas no retangulo r (pixels de janela): fundo, borda e elementos (fracoes do canvas). Os botoes viram acertos
// em cell.hits quando interactive; a previa da Scene desenha sem acertos.
inline void drawCanvas(Editor& ed, CanvasComp& cv, tool::canvas::Rect r, bool interactive, int hoverIdx, std::span<const int> pressed,
                       gp::Cell& cell) {
  view::ShapeList& out = cell.overlay;
  bindCanvasImageLoader();
  const float k = cv.layout.width > 0.f ? r.w / cv.layout.width : 1.f;   // raio e borda acompanham a escala do canvas
  canvas_paint::drawBase(out, {r.x, r.y}, {r.x + r.w, r.y + r.h}, cv.bg, cv.edge, cv.style.radius * k, cv.style.borderWidth * k);
  // PN-04: margem interna das bordas (safeMargin) aplicada ao retangulo de layout dos filhos.
  tool::canvas::Rect layoutR = r;
  if (cv.safeMargin > 0.f) {
    const float m = std::min({cv.safeMargin * k, layoutR.w * 0.45f, layoutR.h * 0.45f});
    layoutR.x += m; layoutR.y += m;
    layoutR.w = std::max(0.f, layoutR.w - 2.f * m);
    layoutR.h = std::max(0.f, layoutR.h - 2.f * m);
  }
  const std::vector<int> order = canvasDrawOrder(cv);
  for (int i : order) {
    UiElem& it = cv.items[i];
    const float sc = editor::ui_element_scale::clampScale(it.scale);
    vm::Pixel a{}, b{}, clipA{}, clipB{};
    const bool clipped = elemBox(cv, i, layoutR, a, b, &clipA, &clipB);
    const float animAlpha = animateCanvasBox(ed, it, k, a, b);
    if (clipped) out.pushClip(clipA, clipB);
    const std::string txt = uiFormat(ed, it.text);
    const float fs = kUiFont * it.fontScale * std::max(0.5f, r.h / 600.f) * sc;
    float animCol[4]{it.color[0], it.color[1], it.color[2], animAlpha};
    const view::Color col = canvas_paint::shapeColor(animCol);
    const auto place = canvas_text_place::placeText(a, b, it.alignX, it.alignY, it.padding * k * sc);
    auto label = [&](view::Color c) { out.textAligned(place.at, txt, fs, c, place.ax, place.ay, place.room, 0.f); };
    // Sombra do elemento: deslocamento e blur em pixels de projeto, escalados para a tela.
    canvas_paint::Shadow sh;
    sh.on = it.shadow;
    sh.x = it.shadowX * k; sh.y = it.shadowY * k; sh.blur = it.shadowBlur * k;
    for (int c = 0; c < 4; ++c) sh.color[c] = it.shadowColor[c];
    const std::string imgPath = canvasImagePath(ed, it);
    const UiKind kind = static_cast<UiKind>(it.kind);
    if (kind == UiKind::Panel || kind == UiKind::Button || kind == UiKind::Image || kind == UiKind::Window) {
      canvas_paint::drawShadowBox(out, a, b, kind == UiKind::Image ? 0.f : it.radius * k, sh);   // sombra fica embaixo do elemento
    }
    const canvas_hud::Look look{k * sc, fs, ed.playing ? static_cast<float>(ed.time) : 0.f, false, false, col};
    if (drawCanvasHud(ed, it, a, b, look, txt, place, interactive, hoverIdx, pressed, cell)) {
      if (clipped) out.popClip();
      continue;
    }
    switch (kind) {
      case UiKind::Text:
        {
          auto put = [&](vm::Pixel at, view::Color c) { out.textAligned(at, txt, fs, c, place.ax, place.ay, 0.f, std::max(0.f, it.wrapWidth) * k * sc); };
          canvas_paint::drawShadowText(place.at, sh, put);
          put(place.at, col);
        }
        break;
      case UiKind::Image:
        canvas_paint::drawImageBox(out, a, b, imgPath, view::Rgba(255, 255, 255, static_cast<int>(std::clamp(it.color[3], 0.f, 1.f) * 255.f + 0.5f)), it.preserveAspect);
        break;
      case UiKind::Window: canvas_widgets::drawWindow(out, a, b, it.color, it.radius * k, fs, txt); break;
      case UiKind::Menu:
      case UiKind::List:
      case UiKind::Inventory:
      case UiKind::ListContainer:
        drawCanvasComposite(ed, out, it, a, b, k, fs);
        break;
      case UiKind::Panel:
        canvas_paint::drawBox(out, a, b, col, view::Rgba(0, 0, 0, 0), it.radius * k, false);
        if (!txt.empty()) label(view::Rgba(255, 255, 255));
        break;
      case UiKind::Bar: {
        const auto vit = ed.vars.find(it.action);
        const float v = vit == ed.vars.end() ? 0.f : vit->second;
        const float f = std::clamp(v / it.maxValue, 0.f, 1.f);
        out.rectFilled(a, b, view::Rgba(20, 20, 20, 180), 3.f);
        out.rectFilled(a, {a.x + (b.x - a.x) * f, b.y}, col, 3.f);
        outlineRect(out, a, b, view::Rgba(255, 255, 255, 120));
        break;
      }
      case UiKind::Button:
        drawCanvasButton(it, a, b, k, imgPath, interactive, hoverIdx, pressed, cell);
        label(canvas_paint::labelOn(it.color, !imgPath.empty()));
        break;
      default: break;
    }
    if (clipped) out.popClip();
  }
  if (cv.isConfigCanvas) config_canvas::drawInteractive(ed, layoutR, interactive, hoverIdx, pressed, cell);
  if (cv.showAnchors) drawCanvasAnchorMarkers(out, layoutR);
}

// UI do jogo de uma camera: os Canvas visiveis no jogo que pertencem a camEnt. Cada canvas se posiciona na area da
// camera (ancora e tamanho do layout, com cache); os elementos sao fracoes do canvas.
inline void buildUi(Editor& ed, tool::Entity camEnt, sui::Box area, bool interactive, int hoverIdx, std::span<const int> pressed, gp::Cell& cell) {
  tool::World& w = ed.scene.world();
  const auto* cn = std::as_const(w).get<Name>(camEnt);
  w.each<CanvasComp>([&](tool::Entity ce, CanvasComp& cv) {
    if (!cv.visible || w.has<Inactive>(ce)) return;   // olho da hierarquia desligado: o canvas some do jogo
    if (cv.camera[0]) {
      if (!cn || std::string(cv.camera) != cn->text) return;
    } else if (!ed.isPrincipal(camEnt) && !ed.hasTagLinked(camEnt, "SplitScreen")) {   // canvas da tela: aparece para todos os jogadores
      return;
    }
    // O canvas se calcula na area da camera; refaz so quando o layout ou a area mudam (cache).
    tool::canvas::Refresh(cv.cache, cv.layout, {area.w, area.h}, kDesignRef);
    const tool::canvas::Rect& r = cv.cache.rect;
    drawCanvas(ed, cv, {area.x + r.x, area.y + r.y, r.w, r.h}, interactive, hoverIdx, pressed, cell);
  });
}

// Previa da Scene: os canvas com "Mostrar na Scene" ligado, sobre a area da cena. Sem filtro de camera (a Scene nao
// tem camera de jogo) e sem acertos de botao. Nao usa o cache do canvas: o tamanho da area da Scene e outro.
inline void buildCanvasPreview(Editor& ed, sui::Box area, view::ShapeList& out) {
  gp::Cell scratch;
  tool::World& w = ed.scene.world();
  w.each<CanvasComp>([&](tool::Entity ce, CanvasComp& cv) {
    if (!ed.canvasView.shows(w, ce, ed.selected)) return;
    const canvas_edit::Box b = canvas_edit::boxFor(cv.layout, area.w, area.h, kDesignRef);
    const std::size_t first = scratch.overlay.shapes().size();
    drawCanvas(ed, cv, {area.x + b.x, area.y + b.y, b.w, b.h}, false, -1, {}, scratch);
    if (const float f = ed.spotlight.factor(w, ce); f < 1.f) scratch.overlay.fadeFrom(first, f);
  });
  out.append(scratch.overlay);
}

// Segmento 3D recortado no plano da camera, como linha da vista.
inline void axisSeg(const vm::Projection& proj, tool::Vec3 a, tool::Vec3 b, view::Color col, float th, view::ShapeList& out) {
  vm::Pixel pa{}, pb{};
  if (proj.segment(a, b, pa, pb)) out.line(pa, pb, th, col);
}

// Texto de um ponto 3D (legenda dos eixos), centrado no ponto projetado.
inline void labelAt(const vm::Projection& proj, tool::Vec3 p, const char* text, view::Color col, view::ShapeList& out) {
  vm::Pixel s{};
  if (proj.point(p, s)) out.text(s, text, kUiFont, col);
}

// Objetos que a camera de jogo principal NAO desenha (fora do campo de visao ou alem da distancia): contorno vermelho.
inline void buildCulled(Editor& ed, const vm::Projection& proj, sui::Box area, view::ShapeList& out) {
  const auto cams = ed.principalCameras();
  if (cams.empty()) return;
  const tool::Camera gc = ed.cameraFor(cams[0]);
  const auto planes = Editor::framePlanes(gc, std::max(1, static_cast<int>(area.w)), std::max(1, static_cast<int>(area.h)));
  tool::World& w = ed.scene.world();
  w.eachRead<MeshRenderer>([&](tool::Entity e, const MeshRenderer& mr) {   // so leitura (each marcaria a cena inteira como mudada)
    if (w.has<Inactive>(e)) return;
    const tool::Mesh* m = ed.meshOf(mr);
    if (!m) return;
    const Editor::Bounds bd = ed.meshBounds(*m);
    const tool::Mat4 wm = ed.worldMat(e);
    const float sc = std::max({std::hypot(wm.m[0][0], wm.m[0][1], wm.m[0][2]), std::hypot(wm.m[1][0], wm.m[1][1], wm.m[1][2]), std::hypot(wm.m[2][0], wm.m[2][1], wm.m[2][2])});
    const tool::Vec3 c = wm.transformPoint(bd.center);
    const float r = bd.radius * sc;
    bool culled = false;
    for (const tool::Vec4& p : planes) {
      if (p.x * c.x + p.y * c.y + p.z * c.z + p.w < -r) { culled = true; break; }
    }
    if (!culled) return;   // dentro de todos os planos: a camera desenha
    const tool::Vec3 lo{c.x - r, c.y - r, c.z - r}, hi{c.x + r, c.y + r, c.z + r};
    const tool::Vec3 k[8] = {{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z},
                             {lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}};
    const int edges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (const auto& pr : edges) axisSeg(proj, k[pr[0]], k[pr[1]], view::Rgba(255, 70, 70, 230), 1.f, out);
  });
}

// Grade do chao e os eixos X, Y, Z (Scene e Jogo com a grade ligada).
inline void buildGrid(const tool::Camera& cam, const vm::Projection& proj, view::ShapeList& out) {
  for (const vm::GridLine& l : vm::gridLines(cam.eye)) {
    vm::Pixel a{}, b{};
    if (proj.segment(l.a, l.b, a, b)) out.line(a, b, 1.f, view::Rgba(200, 200, 215, l.alpha));
  }
  axisSeg(proj, {0, 0, 0}, {1.e4f, 0, 0}, view::Rgba(230, 70, 70, 190), 1.6f, out);
  axisSeg(proj, {0, 0, 0}, {0, 0, 1.e4f}, view::Rgba(70, 110, 240, 190), 1.6f, out);
  axisSeg(proj, {0, 0, 0}, {0, 6, 0}, view::Rgba(80, 220, 90, 220), 1.6f, out);
  labelAt(proj, {6.4f, 0, 0}, "X", view::Rgba(230, 90, 90, 255), out);
  labelAt(proj, {0, 6.4f, 0}, "Y", view::Rgba(100, 230, 110, 255), out);
  labelAt(proj, {0, 0, 6.4f}, "Z", view::Rgba(100, 140, 255, 255), out);
}

// Grade da cena 2D (plano 43, escopo 8): linhas no plano XY (z = 0), com passo em potencia de 10 pela altura visivel
// da camera ortografica, e os eixos X (vermelho) e Y (verde). A grade de 3D (XZ) nao serve vista de cima.
inline void buildGrid2D(const tool::Camera& cam, const vm::Projection& proj, view::ShapeList& out) {
  const float h = std::max(1.f, cam.orthoHeight);
  const float s = std::max(0.001f, std::pow(10.f, std::floor(std::log10(h / 10.f))));   // ~10 a 100 linhas na altura visivel
  const float cx = std::round(cam.target.x / s) * s, cy = std::round(cam.target.y / s) * s;
  const float reach = h * 1.2f;
  const int n = std::min(200, static_cast<int>(std::ceil(reach / s)));
  for (int k = -n; k <= n; ++k) {
    const float off = static_cast<float>(k) * s;
    const bool major = k % 5 == 0;
    const int alpha = major ? 70 : 34;
    vm::Pixel a{}, b{};
    if (proj.segment({cx - reach, cy + off, 0.f}, {cx + reach, cy + off, 0.f}, a, b)) out.line(a, b, 1.f, view::Rgba(200, 200, 215, alpha));
    if (proj.segment({cx + off, cy - reach, 0.f}, {cx + off, cy + reach, 0.f}, a, b)) out.line(a, b, 1.f, view::Rgba(200, 200, 215, alpha));
  }
  axisSeg(proj, {0, 0, 0}, {1.e4f, 0, 0}, view::Rgba(230, 70, 70, 190), 1.6f, out);
  axisSeg(proj, {0, 0, 0}, {0, 1.e4f, 0}, view::Rgba(80, 220, 90, 190), 1.6f, out);
  // Rotulos dos eixos: perto do alvo da camera, para ficarem sempre na tela (a origem pode estar fora dela).
  labelAt(proj, {std::clamp(cam.target.x + h * 0.55f, -1.e4f, 1.e4f), 0.f, 0.f}, "X", view::Rgba(230, 90, 90, 255), out);
  labelAt(proj, {0.f, std::clamp(cam.target.y + h * 0.40f, -1.e4f, 1.e4f), 0.f}, "Y", view::Rgba(100, 230, 110, 255), out);
}

// Circulo no plano XZ (24 lados).
inline void circleXZ(const vm::Projection& proj, tool::Vec3 c, float r, view::Color col, view::ShapeList& out, float thickness = 1.f) {
  constexpr int kSides = 48;
  for (int i = 0; i < kSides; ++i) {
    const float a0 = 6.2831853f * static_cast<float>(i) / kSides, a1 = 6.2831853f * static_cast<float>(i + 1) / kSides;
    axisSeg(proj, {c.x + r * std::cos(a0), c.y, c.z + r * std::sin(a0)}, {c.x + r * std::cos(a1), c.y, c.z + r * std::sin(a1)}, col, thickness, out);
  }
}

// Caixa de meias-medidas (hx, hy, hz) centrada em c: 12 arestas (usada pelo gizmo da sonda em forma de caixa).
inline void wireBoxAt(const vm::Projection& proj, tool::Vec3 c, float hx, float hy, float hz, view::Color col, view::ShapeList& out, float thickness) {
  const tool::Vec3 k[8] = {{-hx, -hy, -hz}, {hx, -hy, -hz}, {hx, -hy, hz}, {-hx, -hy, hz},
                           {-hx, hy, -hz}, {hx, hy, -hz}, {hx, hy, hz}, {-hx, hy, hz}};
  static const int e[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
  for (const auto& ed : e) {
    const tool::Vec3 a{c.x + k[ed[0]].x, c.y + k[ed[0]].y, c.z + k[ed[0]].z};
    const tool::Vec3 b{c.x + k[ed[1]].x, c.y + k[ed[1]].y, c.z + k[ed[1]].z};
    axisSeg(proj, a, b, col, thickness, out);
  }
}

// Icones dos objetos sem malha: camera (piramide), sol e luzes (cruz e seta), fonte de som (circulo). O objeto
// selecionado sai amarelo. Antes era drawGizmos (ImDrawList).
inline void buildSceneIcons(Editor& ed, const vm::Projection& proj, view::ShapeList& out) {
  tool::World& w = ed.scene.world();
  const tool::TagId tp = ed.scene.tag("Principal");
  auto colorFor = [&](tool::Entity e, view::Color base) { return e == ed.selected ? view::Rgba(255, 230, 80) : base; };
  w.eachRead<CameraComp, Transform>([&](tool::Entity e, const CameraComp& c, const Transform& t) {
    const tool::Vec3 p{t.pos[0], t.pos[1], t.pos[2]}, f = forwardOf(t), u = upOf(t), r = tool::normalize(tool::cross(f, u));
    const float d = 1.1f, hh = std::tan(c.fovDeg * kDeg2Rad * 0.5f) * d, hw = hh * 16.f / 9.f;
    const tool::Vec3 ctr = p + f * d, corner[4] = {ctr + r * hw + u * hh, ctr - r * hw + u * hh, ctr - r * hw - u * hh, ctr + r * hw - u * hh};
    const view::Color col = colorFor(e, w.hasTag(e, tp) ? view::Rgba(255, 150, 40) : view::Rgba(170, 170, 180));
    for (int i = 0; i < 4; ++i) {
      axisSeg(proj, p, corner[i], col, 1.f, out);
      axisSeg(proj, corner[i], corner[(i + 1) % 4], col, 1.f, out);
    }
    axisSeg(proj, ctr + u * hh, ctr + u * (hh * 1.4f), col, 1.f, out);
  });
  w.eachRead<GlobalLight, Transform>([&](tool::Entity e, const GlobalLight& g, const Transform& t) {
    const tool::Vec3 p{t.pos[0], t.pos[1], t.pos[2]}, d = sunDirection(g.azimuth, g.elevation);
    const view::Color col = colorFor(e, view::Rgba(255, 220, 90));
    for (tool::Vec3 a : {tool::Vec3{.4f, 0, 0}, tool::Vec3{0, .4f, 0}, tool::Vec3{0, 0, .4f}}) axisSeg(proj, p - a, p + a, col, 1.f, out);
    axisSeg(proj, p, p + d * 2.5f, col, 2.f, out);
    const tool::Vec3 tip = p + d * 2.5f, s = tool::normalize(tool::cross(d, {0, 1, 0}));
    axisSeg(proj, tip, tip - d * 0.4f + s * 0.2f, col, 1.f, out);
    axisSeg(proj, tip, tip - d * 0.4f - s * 0.2f, col, 1.f, out);
  });
  w.eachRead<LightComp, Transform>([&](tool::Entity e, const LightComp& lc, const Transform& t) {
    const tool::Vec3 p{t.pos[0], t.pos[1], t.pos[2]};
    const view::Color col = colorFor(e, view::Rgba(255, 190, 120));
    for (tool::Vec3 a : {tool::Vec3{.25f, 0, 0}, tool::Vec3{0, .25f, 0}, tool::Vec3{0, 0, .25f}}) axisSeg(proj, p - a, p + a, col, 1.f, out);
    if (lc.light.type != tool::LightType::Point) axisSeg(proj, p, p + ed.lightDir(e, lc) * 1.5f, col, 1.5f, out);
    if (e == ed.selected && lc.light.type == tool::LightType::Point) circleXZ(proj, p, lc.light.range, view::Rgba(255, 190, 120, 90), out);
  });
  // Janela de luz: o retangulo e, com ela selecionada, o contorno do feixe na direcao do sol.
  tool::Vec3 sunTravel{0.f, 0.f, 0.f};
  w.eachRead<GlobalLight>([&](tool::Entity e, const GlobalLight& g) {
    if (sunTravel.x == 0.f && sunTravel.y == 0.f && sunTravel.z == 0.f && !w.has<Inactive>(e)) sunTravel = sunLight(g, ed.sunRuntime).direction;
  });
  w.eachRead<LightWindowComp, Transform>([&](tool::Entity e, const LightWindowComp& lw, const Transform&) {
    const tool::LightWindow win = lightWindowOf(lw, ed.worldMat(e));
    const view::Color col = colorFor(e, view::Rgba(255, 220, 90));
    const tool::Vec3 x = win.axisX * win.halfX, y = win.axisY * win.halfY, beam = sunTravel * lw.vol.distance;
    const tool::Vec3 corner[4] = {win.center + x + y, win.center - x + y, win.center - x - y, win.center + x - y};
    for (int i = 0; i < 4; ++i) {
      axisSeg(proj, corner[i], corner[(i + 1) % 4], col, 1.5f, out);
      if (e != ed.selected) continue;
      axisSeg(proj, corner[i], corner[i] + beam, view::Rgba(255, 220, 90, 120), 1.f, out);
      axisSeg(proj, corner[i] + beam, corner[(i + 1) % 4] + beam, view::Rgba(255, 220, 90, 120), 1.f, out);
    }
  });
  w.eachRead<LightProbeComp, Transform>([&](tool::Entity e, const LightProbeComp& lp, const Transform& t) {
    const tool::Vec3 p{t.pos[0], t.pos[1], t.pos[2]};
    const view::Color col = colorFor(e, view::Rgba(90, 215, 255));
    vm::Pixel sp{};
    if (proj.point(p, sp)) {
      out.circleFilled(sp, 6.f, view::Rgba(80, 200, 255, 220));
      out.circle(sp, 8.f, col, 1.5f);
    }
    // Area da sonda: esfera (raio grosso, faixa de transicao e um circulo de alcance) ou caixa (arestas e faixa interna).
    if (e == ed.selected) {
      if (lp.shape == 0) {
        circleXZ(proj, p, lp.radius, view::Rgba(90, 215, 255, 200), out, 4.f);
        if (lp.transition > 0.05f && lp.transition < lp.radius)
          circleXZ(proj, p, lp.radius - lp.transition, view::Rgba(90, 215, 255, 110), out, 2.f);
        circleXZ(proj, p, lp.radius * 2.f, view::Rgba(90, 215, 255, 60), out, 1.5f);
      } else {
        // Caixa: 12 arestas da caixa alinhada ao mundo; a faixa de transicao aparece como uma caixa menor (dentro).
        const view::Color bc = view::Rgba(90, 215, 255, 200), ic = view::Rgba(90, 215, 255, 110);
        const float hx = lp.boxHalf[0], hy = lp.boxHalf[1], hz = lp.boxHalf[2];
        wireBoxAt(proj, p, hx, hy, hz, bc, out, 4.f);
        const float tx = std::max(0.f, hx - lp.transition), ty = std::max(0.f, hy - lp.transition), tz = std::max(0.f, hz - lp.transition);
        if (lp.transition > 0.05f && tx > 0.f && ty > 0.f && tz > 0.f) wireBoxAt(proj, p, tx, ty, tz, ic, out, 2.f);
      }
    }
  });
  audio_debug_overlay::draw(ed, proj, out);
}

// Colisores: esfera = tres circulos, caixa = doze arestas. Cor pelo tipo de corpo (ou gatilho).
// Desenha se (drawColliders global) OU (PhysicsComp::showCollider do objeto). onlyPerObject: ignora o global.
// Otimizacao para cenas densas (test chunk / test ecsf):
//   - colisores estaticos (body == 0) acima de 64 corpos sao agrupados por celula 8x8x8 m em 1 AABB por grupo;
//   - colisores individuais respeitam culling de distancia/tela e limite de 512 por quadro para nunca travar a UI.
inline void buildPhysics(Editor& ed, const vm::Projection& proj, view::ShapeList& out, bool onlyPerObject = false) {
  const bool drawAll = ed.sceneInfo.physics.drawColliders && !onlyPerObject;
  tool::World& w = ed.scene.world();
  const std::size_t totalPhys = w.storageCount<PhysicsComp>() + w.storageCount<SolidBodyComp>();
  if (totalPhys == 0) return;
  const bool groupStatic = drawAll && totalPhys > 64;
  constexpr float kCellSize = 8.f;
  constexpr int kMaxIndividual = 512;
  const float maxDistSq = totalPhys > 512 ? (60.f * 60.f) : (250.f * 250.f);
  const tool::Vec3 eye = ed.view.sceneCamera(ed.sceneInfo.render.drawDistance).eye;

  struct GroupBox { float minX, minY, minZ, maxX, maxY, maxZ; };
  std::unordered_map<std::uint64_t, GroupBox> staticGroups;
  if (groupStatic) staticGroups.reserve(std::min<std::size_t>(totalPhys / 8 + 16, 2048));

  auto packCell = [](int cx, int cy, int cz) -> std::uint64_t {
    const std::uint64_t ux = static_cast<std::uint64_t>(cx + 0x100000) & 0x1FFFFFull;
    const std::uint64_t uy = static_cast<std::uint64_t>(cy + 0x100000) & 0x1FFFFFull;
    const std::uint64_t uz = static_cast<std::uint64_t>(cz + 0x100000) & 0x1FFFFFull;
    return (ux << 42) | (uy << 21) | uz;
  };
  auto drawAabb = [&](float x0, float y0, float z0, float x1, float y1, float z1, view::Color col) {
    const tool::Vec3 corner[8] = {
      {x0, y0, z0}, {x1, y0, z0}, {x0, y1, z0}, {x1, y1, z0},
      {x0, y0, z1}, {x1, y0, z1}, {x0, y1, z1}, {x1, y1, z1}
    };
    for (int i = 0; i < 8; ++i)
      for (int b = 0; b < 3; ++b)
        if (!(i & (1 << b))) axisSeg(proj, corner[i], corner[i | (1 << b)], col, 1.f, out);
  };

  int drawnIndividual = 0;
  auto emitCollider = [&](tool::Entity e, const Transform& t, int bodyType, bool isTrigger, bool showCol) {
    if (!drawAll && !showCol) return;   // filtro: global ligado ou toggle proprio do componente
    if (w.has<Inactive>(e)) return;
    const bool isSelected = (e == ed.selected);
    const tool::Vec3 wp = ed.worldPos(e);
    const float dx = wp.x - eye.x, dy = wp.y - eye.y, dz = wp.z - eye.z;
    const float distSq = dx * dx + dy * dy + dz * dz;
    if (!isSelected && !showCol && distSq > maxDistSq) return;

    // Agrupa colisores estaticos (PhysicsComp body==0 ou SolidBodyComp) em 1 AABB por celula 8x8x8 m.
    if (groupStatic && bodyType == 0 && !isTrigger && !isSelected && !showCol) {
      const float hx = 0.5f * std::fabs(t.scale[0]), hy = 0.5f * std::fabs(t.scale[1]), hz = 0.5f * std::fabs(t.scale[2]);
      const int cx = static_cast<int>(std::floor(wp.x / kCellSize));
      const int cy = static_cast<int>(std::floor(wp.y / kCellSize));
      const int cz = static_cast<int>(std::floor(wp.z / kCellSize));
      const std::uint64_t key = packCell(cx, cy, cz);
      auto it = staticGroups.find(key);
      if (it == staticGroups.end()) {
        staticGroups.emplace(key, GroupBox{wp.x - hx, wp.y - hy, wp.z - hz, wp.x + hx, wp.y + hy, wp.z + hz});
      } else {
        GroupBox& g = it->second;
        g.minX = std::min(g.minX, wp.x - hx); g.minY = std::min(g.minY, wp.y - hy); g.minZ = std::min(g.minZ, wp.z - hz);
        g.maxX = std::max(g.maxX, wp.x + hx); g.maxY = std::max(g.maxY, wp.y + hy); g.maxZ = std::max(g.maxZ, wp.z + hz);
      }
      return;
    }

    if (!isSelected && !showCol && drawnIndividual >= kMaxIndividual) return;
    vm::Pixel sp{};
    if (!isSelected && !proj.point(wp, sp)) return;   // atras da camera: nao desenha
    ++drawnIndividual;

    const Newtoon::Collider c = ed.colliderFor(e);
    float unusedPos[3], rot[3], unusedScale[3]; decomposeTRS(ed.worldMat(e), unusedPos, rot, unusedScale);
    const Newtoon::Mat3 R = eulerToQuat(rot).ToMat3();
    const Newtoon::Vec3 off = R * c.offset;
    const tool::Vec3 ctr{wp.x + off.x, wp.y + off.y, wp.z + off.z};
    const view::Color col = isTrigger ? view::Rgba(230, 90, 230, 200) : bodyType == 0 ? view::Rgba(90, 160, 255, 170) : bodyType == 2 ? view::Rgba(255, 210, 80, 200) : view::Rgba(110, 230, 120, 190);
    if (c.type == Newtoon::ShapeType::Sphere) {
      const tool::Vec3 ax[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
      const int segs = totalPhys > 128 ? 12 : 24;
      for (int a = 0; a < 3; ++a) {
        const tool::Vec3 u = ax[(a + 1) % 3], q = ax[(a + 2) % 3];
        tool::Vec3 prev = ctr + u * c.radius;
        for (int s = 1; s <= segs; ++s) {
          const float an = static_cast<float>(s) * 6.2831853f / static_cast<float>(segs);
          const tool::Vec3 cur = ctr + u * (std::cos(an) * c.radius) + q * (std::sin(an) * c.radius);
          axisSeg(proj, prev, cur, col, 1.f, out);
          prev = cur;
        }
      }
      return;
    }
    tool::Vec3 corner[8];
    for (int i = 0; i < 8; ++i) {
      const Newtoon::Vec3 l{(i & 1 ? 1.f : -1.f) * c.extents.x, (i & 2 ? 1.f : -1.f) * c.extents.y, (i & 4 ? 1.f : -1.f) * c.extents.z};
      const Newtoon::Vec3 wv = R * l;
      corner[i] = {ctr.x + wv.x, ctr.y + wv.y, ctr.z + wv.z};
    }
    for (int i = 0; i < 8; ++i) {
      for (int b = 0; b < 3; ++b) {
        if (!(i & (1 << b))) axisSeg(proj, corner[i], corner[i | (1 << b)], col, 1.f, out);
      }
    }
  };
  w.eachRead<PhysicsComp, Transform>([&](tool::Entity e, const PhysicsComp& p, const Transform& t) {
    emitCollider(e, t, p.body, p.trigger, p.showCollider);
  });
  w.eachRead<SolidBodyComp, Transform>([&](tool::Entity e, const SolidBodyComp& sb, const Transform& t) {
    if (w.has<PhysicsComp>(e)) return;
    emitCollider(e, t, 0, sb.trigger, sb.showCollider);
  });

  if (!staticGroups.empty()) {
    const view::Color gcol = view::Rgba(90, 185, 255, 190);
    for (const auto& kv : staticGroups) {
      const GroupBox& g = kv.second;
      drawAabb(g.minX, g.minY, g.minZ, g.maxX, g.maxY, g.maxZ, gcol);
    }
  }
}

// ============================================================================
// Transformation Camera Gizmo (estilo Unity ViewCube / Axis Orientation Gizmo)
// Fica no canto superior direito da janela Scene. Clicar em X/-X/Y/-Y/Z/-Z alinha
// a camera do editor naquele eixo; clicar no rotulo Persp/2D alterna 3D <-> 2D.
// ============================================================================
enum class CameraAxisSnap { None, PosX, NegX, PosY, NegY, PosZ, NegZ, Toggle2D };

struct CameraGizmoAxis {
  CameraAxisSnap snap;
  tool::Vec3 dir;
  const char* label;
  view::Color color;
  bool positive;
  vm::Pixel screen;
  float depth;
};

inline void computeCameraGizmoAxes(const tool::Camera& cam, sui::Box area,
                                   vm::Pixel& center, float& radius,
                                   std::array<CameraGizmoAxis, 6>& axes) {
  radius = 32.f;
  center = {area.x + area.w - 58.f, area.y + 56.f};
  const tool::Vec3 fwd = tool::normalize(cam.target - cam.eye);
  const tool::Vec3 right = tool::normalize(tool::cross(fwd, cam.up));
  const tool::Vec3 up = tool::cross(right, fwd);
  axes = {{
      {CameraAxisSnap::PosX, { 1.f,  0.f,  0.f}, "X",  view::Rgba(235, 78, 78, 255),  true,  {}, 0.f},
      {CameraAxisSnap::NegX, {-1.f,  0.f,  0.f}, "-X", view::Rgba(145, 55, 55, 210),  false, {}, 0.f},
      {CameraAxisSnap::PosY, { 0.f,  1.f,  0.f}, "Y",  view::Rgba(92, 205, 92, 255),  true,  {}, 0.f},
      {CameraAxisSnap::NegY, { 0.f, -1.f,  0.f}, "-Y", view::Rgba(55, 130, 55, 210),  false, {}, 0.f},
      {CameraAxisSnap::PosZ, { 0.f,  0.f,  1.f}, "Z",  view::Rgba(78, 145, 245, 255), true,  {}, 0.f},
      {CameraAxisSnap::NegZ, { 0.f,  0.f, -1.f}, "-Z", view::Rgba(50, 92, 155, 210),  false, {}, 0.f},
  }};
  for (auto& a : axes) {
    const float sx = tool::dot(a.dir, right);
    const float sy = tool::dot(a.dir, up);
    a.depth = tool::dot(a.dir, fwd);
    a.screen = {center.x + sx * radius, center.y - sy * radius};
  }
  // Ordena do mais distante para o mais proximo da camera (painter's algorithm).
  std::sort(axes.begin(), axes.end(), [](const CameraGizmoAxis& a, const CameraGizmoAxis& b) {
    return a.depth > b.depth;
  });
}

// Hit-test do gizmo de camera: devolve qual eixo (ou botao Persp/2D) foi clicado.
inline CameraAxisSnap hitCameraGizmo(const tool::Camera& cam, sui::Box area, vm::Pixel mouse) {
  if (area.w < 140.f || area.h < 140.f) return CameraAxisSnap::None;
  vm::Pixel center{};
  float radius = 32.f;
  std::array<CameraGizmoAxis, 6> axes{};
  computeCameraGizmoAxes(cam, area, center, radius, axes);
  // Testa do mais proximo para o mais distante (ordem reversa do desenho).
  for (int i = 5; i >= 0; --i) {
    const auto& a = axes[static_cast<std::size_t>(i)];
    const float hitR = a.positive ? 12.f : 10.f;
    if (std::hypot(mouse.x - a.screen.x, mouse.y - a.screen.y) <= hitR) return a.snap;
  }
  // Pilula Persp/2D logo abaixo do circulo.
  const float pillY = center.y + radius + 14.f;
  if (mouse.x >= center.x - 24.f && mouse.x <= center.x + 24.f &&
      mouse.y >= pillY - 9.f && mouse.y <= pillY + 9.f) {
    return CameraAxisSnap::Toggle2D;
  }
  return CameraAxisSnap::None;
}

// Desenha o gizmo de orientacao de camera (X, Y, Z, -X, -Y, -Z + rotulo Persp/2D) na Scene.
inline void buildCameraGizmo(const tool::Camera& cam, sui::Box area, bool is2D, vm::Pixel mouse, view::ShapeList& out) {
  if (area.w < 140.f || area.h < 140.f) return;
  vm::Pixel center{};
  float radius = 32.f;
  std::array<CameraGizmoAxis, 6> axes{};
  computeCameraGizmoAxes(cam, area, center, radius, axes);
  const CameraAxisSnap hovered = hitCameraGizmo(cam, area, mouse);

  // Fundo circular sutil para contraste sobre qualquer ceu ou terreno.
  out.circleFilled(center, radius + 12.f, view::Rgba(18, 22, 30, 155));
  out.circle(center, radius + 12.f, view::Rgba(110, 125, 150, 95), 1.f);

  // Cubo/pivo central.
  out.circleFilled(center, 6.f, view::Rgba(180, 190, 205, 220));

  for (const auto& a : axes) {
    const bool isHover = hovered == a.snap;
    const float lineW = a.positive ? 2.4f : 1.4f;
    out.line(center, a.screen, lineW, a.color);
    const float knobR = a.positive ? (isHover ? 11.5f : 10.f) : (isHover ? 9.5f : 8.f);
    out.circleFilled(a.screen, knobR, a.color);
    if (isHover) out.circle(a.screen, knobR + 1.5f, view::Rgba(255, 255, 255, 240), 1.5f);
    out.textMiddle(a.screen, a.label, a.positive ? 11.f : 9.5f,
                   a.positive ? view::Rgba(255, 255, 255, 255) : view::Rgba(235, 240, 248, 225), true);
  }

  // Botao Persp / 2D abaixo do gizmo.
  const float pillY = center.y + radius + 14.f;
  const bool pillHover = hovered == CameraAxisSnap::Toggle2D;
  out.rectFilled({center.x - 24.f, pillY - 9.f}, {center.x + 24.f, pillY + 9.f},
                 pillHover ? view::Rgba(65, 110, 190, 220) : view::Rgba(22, 27, 36, 185));
  out.textMiddle({center.x, pillY}, is2D ? "2D" : T("Persp"), 10.5f, view::Rgba(235, 240, 250, 240), true);
}

}  // namespace editor::view_overlays
