#pragma once

// Autoteste do pacote P3a (caixa de selecao e gizmo de mover/girar/escalar no Mesh Editor), sem janela.
// Chamado de runSelfTest (selftest.hpp). Cobre as funcoes puras (caixa, arrasto) e o fluxo com historico (previa em
// memoria, um unico passo ao soltar, Undo, clique sem mover nao grava nada).

#include "editor_state.hpp"
#include "mesh_edit.hpp"
#include "mesh_editor_panel.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace editor {

// `check(ok, descricao)` e o mesmo lambda do runSelfTest.
template <class Check>
inline void runP3aChecks(Editor& ed, Check&& check) {
  namespace me = mesh_edit;
  namespace sv = scene_view_model;
  namespace mp = mesh_editor_panel;
  auto closeTo = [](float a, float b, float eps = 2e-3f) { return std::fabs(a - b) <= eps; };   // comparacao com tolerancia
  auto has = [](const std::vector<std::uint32_t>& v, std::uint32_t id) { return std::find(v.begin(), v.end(), id) != v.end(); };

  { // ---- caixa de selecao (puro) ----
    // Quatro vertices na tela: so os de id 1 e 2 caem dentro da caixa (40,40)-(100,100).
    const std::vector<sv::Pixel> px{{10.f, 10.f}, {50.f, 50.f}, {90.f, 90.f}, {200.f, 200.f}};
    const std::vector<std::uint32_t> ids{0, 1, 2, 3};
    const me::BoxRect box = me::makeBox(100.f, 100.f, 40.f, 40.f);   // cantos em qualquer ordem: a caixa normaliza
    const auto hits = me::boxSelectIds(px, std::vector<sv::Pixel>{}, ids, box);
    check(hits.size() == 2 && has(hits, 1) && has(hits, 2), "P3a box select: only the vertices inside the rectangle are picked");

    // Aresta: so entra com as DUAS pontas dentro. A aresta 0 (50,50)-(90,90) entra; a 1 (50,50)-(200,200) nao.
    const std::vector<sv::Pixel> a{{50.f, 50.f}, {50.f, 50.f}}, b{{90.f, 90.f}, {200.f, 200.f}};
    const auto eh = me::boxSelectIds(a, b, std::vector<std::uint32_t>{0, 1}, box);
    check(eh.size() == 1 && eh[0] == 0, "P3a box select: an edge needs both endpoints inside the rectangle");

    // Substitui / soma (Shift) / subtrai (Ctrl) sobre a selecao existente.
    std::vector<std::uint8_t> sel{0, 1, 0, 1};
    me::applyBoxOp(sel, std::vector<std::uint32_t>{2}, 0);
    check(sel == std::vector<std::uint8_t>({0, 0, 1, 0}), "P3a box select: no modifier replaces the selection");
    sel = {0, 1, 0, 0};
    me::applyBoxOp(sel, std::vector<std::uint32_t>{2}, 1);
    check(sel == std::vector<std::uint8_t>({0, 1, 1, 0}), "P3a box select: Shift adds to the selection");
    me::applyBoxOp(sel, std::vector<std::uint32_t>{1}, 2);
    check(sel == std::vector<std::uint8_t>({0, 0, 1, 0}), "P3a box select: Ctrl removes from the selection");
    check(mp::boxOpFor(false, false) == 0 && mp::boxOpFor(false, true) == 1 && mp::boxOpFor(true, false) == 2,
          "P3a box select: modifiers map to replace/add/subtract");
    // Limiar: ate 4 px e clique (sem caixa e sem historico); acima disso e caixa.
    check(!mp::isBoxDrag(4.f, 0.f) && !mp::isBoxDrag(2.f, 2.f) && mp::isBoxDrag(5.f, 0.f) && mp::isBoxDrag(3.f, 3.f),
          "P3a drag threshold: up to 4 px is a click, more is a box");
  }

  { // ---- gizmo: arrasto com previa em memoria e um unico passo de historico ----
    const tool::Entity e = ed.makeMesh("P3aCube", 0, 0.f, 0.f, 0.f);
    ed.selected = e;
    const auto* mr = ed.scene.world().get<MeshRenderer>(e);
    const tool::Mesh base = ed.cube;   // malha original (copia para comparar)
    std::vector<std::uint8_t> all(base.pos.size(), 1);   // todos os vertices selecionados: pivo no centro do cubo

    tool::Camera cam;
    cam.target = {0.f, 0.f, 0.f};
    cam.eye = {0.f, 0.f, 5.f};
    cam.up = {0.f, 1.f, 0.f};
    cam.nearZ = 0.05f;
    cam.farZ = 500.f;
    const sv::Projection proj = sv::Projection::make(cam, {0.f, 0.f, 800.f, 600.f});
    sv::Gizmo g;
    g.origin = {0.f, 0.f, 0.f};
    g.len = sv::axisLength(g.origin, cam.eye);
    (void)proj.point(g.origin, g.center);
    sv::Pixel tipX{}, tipY{};
    (void)proj.point({g.len, 0.f, 0.f}, tipX);
    (void)proj.point({0.f, g.len, 0.f}, tipY);
    check(sv::hitTest(proj, g, sv::Mode::Move, tipX) == sv::Handle::X, "P3a gizmo: the X handle is hit at the axis tip");

    // Selecao vazia: nao ha o que mover.
    check(!meshGizmoBegin(ed, e, std::vector<std::uint8_t>(base.pos.size(), 0), sv::Mode::Move, sv::Handle::X, g.center, g, cam.eye, false),
          "P3a gizmo: an empty selection does not start a drag");

    // Clique no gizmo sem mover: nenhum arquivo e nenhum passo de historico.
    check(meshGizmoBegin(ed, e, all, sv::Mode::Move, sv::Handle::X, g.center, g, cam.eye, false), "P3a gizmo: drag starts on the selection");
    check(!meshGizmoEnd(ed, true) && ed.meshHist.find(e.index) == ed.meshHist.end() && mr->shape == 0,
          "P3a gizmo: press and release without moving creates no history");

    // Arrasto de mover: inicio, 3 atualizacoes, fim. O mouse vai do centro ate a ponta do eixo X (1 comprimento = g.len).
    sv::DragFrame f;
    f.proj = proj;
    const tool::Entity selBefore = ed.selected;
    ed.selected = e;
    ed.meshSel[1].assign(meshTopology(ed, *ed.meshOf(*mr)).edges.size(), 0);
    ed.meshSel[0] = all;
    ed.meshSel[2].assign(base.idx.size() / 3, 0);
    ed.meshSel[2][0] = ed.meshSel[2][1] = 1;   // uma face do cubo
    check(meshGizmoBegin(ed, e, all, sv::Mode::Move, sv::Handle::X, g.center, g, cam.eye, false), "P3a gizmo: move drag starts");
    for (int k = 1; k <= 3; ++k) {   // tres quadros: 1/3, 2/3 e o ponto final
      f.mouse = {g.center.x + (tipX.x - g.center.x) * static_cast<float>(k) / 3.f, g.center.y + (tipX.y - g.center.y) * static_cast<float>(k) / 3.f};
      meshGizmoUpdate(ed, f);
    }
    const tool::Mesh* during = ed.meshOf(*mr);
    check(during == &ed.meshDrag.preview && ed.meshHist.find(e.index) == ed.meshHist.end(),
          "P3a gizmo: while dragging the editor shows the in-memory preview and writes no history");
    bool deltaOk = during->pos.size() == base.pos.size();
    for (std::size_t i = 0; deltaOk && i < base.pos.size(); ++i)
      deltaOk = closeTo(during->pos[i].x, base.pos[i].x + g.len) && closeTo(during->pos[i].y, base.pos[i].y) && closeTo(during->pos[i].z, base.pos[i].z);
    check(deltaOk, "P3a gizmo: dragging the X handle one axis length moves every vertex by that delta on X only");
    check(meshGizmoEnd(ed, true), "P3a gizmo: release commits");
    const auto hit = ed.meshHist.find(e.index);
    check(hit != ed.meshHist.end() && hit->second.files.size() == 2 && hit->second.at == 1,
          "P3a gizmo: a whole drag writes exactly one history step (base + 1)");
    const tool::Mesh* after = ed.meshOf(*mr);
    check(after != &ed.meshDrag.preview && after && after->pos.size() == base.pos.size() && closeTo(after->pos[0].x, base.pos[0].x + g.len),
          "P3a gizmo: after the commit the edited mesh is loaded from the history file");
    // A tela marca um ponto por vertice, nao cada copia: o cubo tem 8.
    check(std::count(ed.meshSel[0].begin(), ed.meshSel[0].end(), std::uint8_t{1}) == 8 &&
              std::count(ed.meshSel[2].begin(), ed.meshSel[2].end(), std::uint8_t{1}) == 2,
          "P3a gizmo: the selection survives the first drag, when the mesh moves to a file");
    ed.selected = selBefore;
    meshStep(ed, -1);   // Undo
    const tool::Mesh* undone = ed.meshOf(*mr);
    bool backOk = undone && undone->pos.size() == base.pos.size();
    for (std::size_t i = 0; backOk && i < base.pos.size(); ++i)
      backOk = closeTo(undone->pos[i].x, base.pos[i].x) && closeTo(undone->pos[i].y, base.pos[i].y) && closeTo(undone->pos[i].z, base.pos[i].z);
    check(backOk && hit->second.at == 0, "P3a gizmo: undo restores the original positions");

    // Girar 90 graus em Y: o mouse gira em volta do centro. O vertice (0.5, y, 0.5) vai para (0.5, y, -0.5). Cancelar nao grava.
    std::size_t corner = 0;
    for (std::size_t i = 0; i < base.pos.size(); ++i)
      if (closeTo(base.pos[i].x, 0.5f) && closeTo(base.pos[i].z, 0.5f)) { corner = i; break; }
    check(meshGizmoBegin(ed, e, all, sv::Mode::Rotate, sv::Handle::Y, {g.center.x + 100.f, g.center.y}, g, cam.eye, false),
          "P3a gizmo: rotate drag starts");
    f.mouse = {g.center.x, g.center.y + 100.f};
    meshGizmoUpdate(ed, f);
    const tool::Mesh* rot = ed.meshOf(*mr);
    check(rot == &ed.meshDrag.preview && closeTo(rot->pos[corner].x, 0.5f) && closeTo(rot->pos[corner].z, -0.5f) && closeTo(rot->pos[corner].y, base.pos[corner].y),
          "P3a gizmo: rotating 90 degrees about Y turns the corner (0.5, y, 0.5) into (0.5, y, -0.5)");
    check(!meshGizmoEnd(ed, false) && hit->second.files.size() == 2 && ed.meshOf(*mr) != &ed.meshDrag.preview,
          "P3a gizmo: cancelling discards the preview and writes no history");

    // Escalar uniforme (centro): mouse 100 px para a direita = fator 1.6 (regra da Scene).
    check(meshGizmoBegin(ed, e, all, sv::Mode::Scale, sv::Handle::Center, g.center, g, cam.eye, false), "P3a gizmo: scale drag starts");
    f.mouse = {g.center.x + 100.f, g.center.y};
    meshGizmoUpdate(ed, f);
    const tool::Mesh* sc = ed.meshOf(*mr);
    check(sc == &ed.meshDrag.preview && closeTo(std::fabs(sc->pos[corner].x), 0.8f), "P3a gizmo: center handle scales the selection uniformly about the pivot");
    meshGizmoEnd(ed, false);
    check(hit->second.files.size() == 2, "P3a gizmo: only the move drag created a history step");

    // Selecao parcial: normais incrementais ao vivo batem exatamente com recomputeNormals completo.
    std::vector<std::uint8_t> partial(base.pos.size(), 0);
    partial[0] = 1;
    if (base.pos.size() > 1) partial[1] = 1;
    check(meshGizmoBegin(ed, e, partial, sv::Mode::Move, sv::Handle::Y, g.center, g, cam.eye, false), "P3a gizmo: partial selection drag starts");
    f.mouse = {g.center.x + (tipY.x - g.center.x) * 0.5f, g.center.y + (tipY.y - g.center.y) * 0.5f};
    meshGizmoUpdate(ed, f);
    tool::Mesh expected = ed.meshDrag.preview;
    me::recomputeNormals(expected);
    bool normExact = ed.meshDrag.preview.normal.size() == expected.normal.size();
    for (std::size_t i = 0; normExact && i < expected.normal.size(); ++i) {
      normExact = closeTo(ed.meshDrag.preview.normal[i].x, expected.normal[i].x, 1e-4f) &&
                  closeTo(ed.meshDrag.preview.normal[i].y, expected.normal[i].y, 1e-4f) &&
                  closeTo(ed.meshDrag.preview.normal[i].z, expected.normal[i].z, 1e-4f);
    }
    check(normExact, "P3a gizmo: incremental dirty-triangle normals match full recomputeNormals");
    meshGizmoEnd(ed, false);

    // Malha densa (> kLiveNormalMaxTris): adia recomputeNormals durante gizmoUpdate e finaliza em gizmoFinish.
    {
      tool::Mesh dense;
      const std::size_t tris = me::kLiveNormalMaxTris + 64;
      dense.pos.resize(tris * 3);
      dense.idx.resize(tris * 3);
      for (std::size_t t = 0; t < tris; ++t) {
        const float ox = static_cast<float>(t) * 0.01f;
        dense.pos[t * 3 + 0] = {ox, 0.f, 0.f};
        dense.pos[t * 3 + 1] = {ox + 0.005f, 0.f, 0.01f};
        dense.pos[t * 3 + 2] = {ox + 0.01f, 0.f, 0.f};
        dense.idx[t * 3 + 0] = static_cast<std::uint32_t>(t * 3 + 0);
        dense.idx[t * 3 + 1] = static_cast<std::uint32_t>(t * 3 + 1);
        dense.idx[t * 3 + 2] = static_cast<std::uint32_t>(t * 3 + 2);
      }
      me::recomputeNormals(dense);
      me::GizmoDrag dd;
      std::vector<std::uint8_t> denseAll(dense.pos.size(), 1);
      const tool::Mat4 id{};
      check(me::gizmoBegin(dd, dense, std::move(denseAll), {0.f, 0.f, 0.f}, id, id, sv::Mode::Rotate, sv::Handle::X,
                           {g.center.x + 100.f, g.center.y}, g, cam.eye, false, -1),
            "P3a dense gizmo: rotate drag begins on >16k-tri mesh");
      f.mouse = {g.center.x, g.center.y + 100.f};
      check(me::gizmoUpdate(dd, f) && dd.normalsDeferred,
            "P3a dense gizmo: >16k dirty triangles defer full recomputeNormals during mouse move");
      me::gizmoFinish(dd);
      check(!dd.normalsDeferred && std::fabs(dd.preview.normal[0].y) < 0.5f,
            "P3a dense gizmo: gizmoFinish recomputes final normals once on release");
    }
    ed.destroy(e);
  }
}

} // namespace editor
