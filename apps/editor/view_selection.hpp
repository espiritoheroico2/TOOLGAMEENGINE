#pragma once

// Destaque do objeto selecionado na Scene (SelectionStyle): contorno da forma ou caixa, por cima da imagem.
// A imagem da cena nao muda: a cor do material aparece como ela e.

#include "silhouette.hpp"
#include "view_overlays.hpp"

#include <array>
#include <vector>

namespace editor::view_overlays {

inline constexpr std::size_t kOutlineMaxTriangles = 60000;   // ~10 ms na CPU enquanto a camera anda; acima disto, caixa

// Laranja sobre um halo escuro: le em tema claro e escuro.
inline constexpr view::Color kSelectionHalo = view::Rgba(0, 0, 0, 150);
inline constexpr view::Color kSelectionInk = view::Rgba(255, 150, 20, 255);

// Caixa orientada da malha do objeto (os filhos nao entram).
inline void buildSelectionBox(Editor& ed, const vm::Projection& proj, view::ShapeList& out) {
  const tool::World& w = std::as_const(ed.scene.world());
  const auto* mr = w.get<MeshRenderer>(ed.selected);
  const tool::Mesh* m = mr ? ed.meshOf(*mr) : nullptr;
  if (!m) return;
  const Editor::Bounds bd = ed.meshBounds(*m);
  const tool::Mat4 wm = ed.drawMat(ed.selected);
  const tool::Vec3 lo = bd.lo, hi = bd.hi;
  const tool::Vec3 k[8] = {{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z},
                           {lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}};
  tool::Vec3 c[8];
  for (int i = 0; i < 8; ++i) c[i] = wm.transformPoint(k[i]);
  static const int edges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
  for (const auto& pr : edges) axisSeg(proj, c[pr[0]], c[pr[1]], kSelectionHalo, 4.f, out);
  for (const auto& pr : edges) axisSeg(proj, c[pr[0]], c[pr[1]], kSelectionInk, 2.f, out);
}

// Contorno guardado: so e refeito quando a camera, a area, a selecao ou a cena mudam.
struct OutlineCache {
  std::array<std::uint64_t, 7> scene{};
  std::array<float, 16> view{};
  bool valid = false, tooBig = false;
  std::vector<silhouette::Line> lines;
};

// Malhas do selecionado e dos descendentes visiveis; false se passam do limite de triangulos.
inline bool selectionMeshes(Editor& ed, std::vector<std::pair<const tool::Mesh*, tool::Mat4>>& out, std::uint64_t& revisions) {
  static std::vector<tool::Entity> tree;
  const tool::World& w = std::as_const(ed.scene.world());
  ed.collectSubtree(ed.selected, tree);
  std::size_t tris = 0;
  for (const tool::Entity e : tree) {
    const auto* mr = w.has<Inactive>(e) ? nullptr : w.get<MeshRenderer>(e);
    const tool::Mesh* m = mr ? ed.meshOf(*mr) : nullptr;
    if (!m) continue;
    tris += m->idx.size() / 3;
    if (tris > kOutlineMaxTriangles) return false;
    revisions = (revisions ^ m->revision) * 1099511628211ull;
    out.push_back({m, ed.drawMat(e)});
  }
  return true;
}

// Pinta as malhas na mascara. Triangulo que cruza o plano da camera e recortado.
inline void paintMask(const vm::Projection& proj, const std::vector<std::pair<const tool::Mesh*, tool::Mat4>>& meshes, sui::Box area, silhouette::Mask& mask) {
  std::vector<vm::Pixel> px;
  std::vector<std::uint8_t> front;
  for (const auto& [m, wm] : meshes) {
    px.assign(m->pos.size(), {});
    front.assign(m->pos.size(), 0);
    for (std::size_t i = 0; i < m->pos.size(); ++i) front[i] = proj.point(wm.transformPoint(m->pos[i]), px[i]) ? 1 : 0;
    const auto local = [&](vm::Pixel p) { return silhouette::P{p.x - area.x, p.y - area.y}; };
    for (std::size_t t = 0; t + 2 < m->idx.size(); t += 3) {
      const std::uint32_t a = m->idx[t], b = m->idx[t + 1], c = m->idx[t + 2];
      if (a >= px.size() || b >= px.size() || c >= px.size()) continue;
      const int seen = front[a] + front[b] + front[c];
      if (seen == 3) { mask.triangle(local(px[a]), local(px[b]), local(px[c])); continue; }
      if (seen == 0) continue;
      vm::Pixel poly[4];
      const int n = proj.clipTriangle(wm.transformPoint(m->pos[a]), wm.transformPoint(m->pos[b]), wm.transformPoint(m->pos[c]), poly);
      for (int k = 2; k < n; ++k) mask.triangle(local(poly[0]), local(poly[k - 1]), local(poly[k]));
    }
  }
}

inline void buildSelection(Editor& ed, const tool::Camera& cam, const vm::Projection& proj, sui::Box area, view::ShapeList& out) {
  const tool::World& w = std::as_const(ed.scene.world());
  if (ed.selectionStyle == SelectionStyle::None || !w.alive(ed.selected) || w.has<Inactive>(ed.selected)) return;
  if (ed.selectionStyle == SelectionStyle::Box) { buildSelectionBox(ed, proj, out); return; }
  static OutlineCache cache;
  std::vector<std::pair<const tool::Mesh*, tool::Mat4>> meshes;
  std::uint64_t revisions = 1469598103934665603ull;
  const bool fits = selectionMeshes(ed, meshes, revisions);
  const std::array<std::uint64_t, 7> scene{(static_cast<std::uint64_t>(ed.selected.index) << 32) | ed.selected.generation, w.structuralEpoch(), w.epochOf<Transform>(),
                                           w.epochOf<Parent>(), w.epochOf<MeshRenderer>() ^ w.epochOf<Inactive>() * 0x9E3779B97F4A7C15ull, ed.lib.serial(), revisions};
  const std::array<float, 16> view{cam.eye.x, cam.eye.y, cam.eye.z, cam.target.x, cam.target.y, cam.target.z, cam.up.x, cam.up.y, cam.up.z,
                                   cam.fovY, cam.ortho ? cam.orthoHeight : 0.f, area.x, area.y, area.w, area.h, cam.ortho ? 1.f : 0.f};
  const bool dragging = ed.meshDrag.active;   // a previa da malha muda sem subir versao de componente
  if (!cache.valid || dragging || cache.scene != scene || cache.view != view) {
    cache.scene = scene;
    cache.view = view;
    cache.valid = true;
    cache.tooBig = !fits;
    cache.lines.clear();
    if (fits && area.w >= 1.f && area.h >= 1.f) {
      silhouette::Mask mask(area.w, area.h);
      paintMask(proj, meshes, area, mask);
      cache.lines = silhouette::outline(mask);
    }
  }
  if (cache.tooBig) { buildSelectionBox(ed, proj, out); return; }
  const auto at = [&](silhouette::P p) { return vm::Pixel{area.x + p.x, area.y + p.y}; };
  for (const silhouette::Line& l : cache.lines) out.line(at(l.a), at(l.b), 4.f, kSelectionHalo);
  for (const silhouette::Line& l : cache.lines) out.line(at(l.a), at(l.b), 2.f, kSelectionInk);
}

}  // namespace editor::view_overlays
