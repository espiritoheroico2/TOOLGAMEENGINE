#pragma once

// Autoteste do Mesh Editor de ponta a ponta (processo 001): os mesmos pedidos que o painel envia, sobre um cubo da cena.
// Depois de cada operacao a malha mostrada tem de continuar fechada, o desfazer tem de voltar ao inicio e a selecao tem de
// apontar para o elemento certo. Sem janela.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "editor_state.hpp"
#include "editor_view_internal.hpp"
#include "mesh_editor_panel.hpp"

namespace editor {

// Regressao BUG-329: exportar OBJ ou glTF gera nome livre (_2, _3) sem sobrescrever e informa em ed.statusLine.
template <class Check>
inline void runMeshExportChecks(Editor& ed, Check&& check) {
  namespace mp = editor::mesh_editor_panel;
  const tool::Entity before = ed.selected;
  const std::string statusBefore = ed.statusLine;
  const tool::Entity box = ed.makeMesh("Bug329Box", 0, 0.f, 0.f, 0.f);
  ed.selected = box;

  auto exportTwice = [&](int act, const std::string& ext) {
    mp::Requests req;
    req.action = act;
    applyMeshRequests(ed, req);
    const std::string first = "Meshes/Bug329Box" + ext;
    check(ed.statusLine.find(first) != std::string::npos, "mesh export: statusLine reports first path");
    const std::string firstText = [&] { std::string s; readTextFile(ed.project.resolve(first), s); return s; }();
    applyMeshRequests(ed, req);
    const std::string second = "Meshes/Bug329Box_2" + ext;
    check(ed.statusLine.find(second) != std::string::npos, "mesh export: statusLine reports unique _2 path");
    std::string kept, secondText;
    check(readTextFile(ed.project.resolve(first), kept) && kept == firstText && !firstText.empty(),
          "mesh export: second export never overwrites first file");
    check(readTextFile(ed.project.resolve(second), secondText) && !secondText.empty(),
          "mesh export: _2 file is written on disk");
    std::error_code ec;
    fs::remove(ed.project.resolve(first), ec);
    fs::remove(ed.project.resolve(second), ec);
  };

  exportTwice(mp::kActExportObj, ".obj");
  exportTwice(mp::kActExportGltf, ".gltf");

  ed.destroy(box);
  ed.selected = before;
  ed.statusLine = statusBefore;
}

template <class Check>
inline void runMeshEditorChecks(Editor& ed, Check&& check) {
  namespace mp = mesh_editor_panel;
  const tool::Entity before = ed.selected;
  const int modeBefore = ed.meshMode;
  const bool shownBefore = ed.showEditMesh;
  ed.showEditMesh = true;   // o operador modal cancela com a janela fechada

  const auto shown = [&]() -> const tool::Mesh& { return *ed.meshOf(*ed.scene.world().get<MeshRenderer>(ed.selected)); };
  const auto topo = [&]() -> const mesh_poly::ShownTopology& { return meshTopology(ed, shown()); };
  const auto send = [&](int action) { mp::Requests r; r.action = action; applyMeshRequests(ed, r); };
  const auto click = [&](int mode, int id, bool add) { mp::Requests r; r.setMode = mode; r.select = true; r.selectIndex = id; r.selectAdd = add; applyMeshRequests(ed, r); };
  const auto modal = [&](const char* value) { mp::Requests r; r.opKeys = value; applyMeshRequests(ed, r); r = {}; r.opEnd = 1; applyMeshRequests(ed, r); };
  const auto selCount = [&](int mode) { return std::count(ed.meshSel[mode].begin(), ed.meshSel[mode].end(), std::uint8_t{1}); };
  const auto fresh = [&](const char* name) {
    ed.selected = ed.makeMesh(name, 0, 0.f, 0.f, 0.f);
    const auto& t = topo();
    ed.meshSel[0].assign(t.owner.size(), 0);
    ed.meshSel[1].assign(t.edges.size(), 0);
    ed.meshSel[2].assign(t.triFace.size(), 0);
  };
  const auto closed = [&](std::size_t faces, const std::string& what) {
    const auto& t = topo();
    check(t.poly.isClosedManifold() && t.poly.f.size() == faces && t.poly.hasUv,
          ("mesh editor: " + what + " keeps the mesh closed, with UVs, and has the expected faces").c_str());
  };
  const auto undoAll = [&](const std::string& what) {
    for (int i = 0; i < 8; ++i) send(mp::kActUndo);
    const auto& t = topo();
    check(t.poly.isClosedManifold() && t.poly.f.size() == 6 && t.poly.v.size() == 8, ("mesh editor: undo after " + what + " restores the cube").c_str());
  };

  fresh("MeCube");
  check(topo().edges.size() == 12 && topo().diag.boundaryEdges == 0, "mesh editor: a new cube shows 12 edges and is not reported as open");

  click(1, 0, false);
  send(mp::kActBevel);
  check(ed.meshOp.kind == kMeshOpBevel, "mesh editor: Bevel opens the modal operator");
  modal("0.1");
  closed(7, "bevel of one edge");
  check(selCount(2) == 2, "mesh editor: the bevel strip ends up selected");
  undoAll("bevel");

  fresh("MeCube2");
  click(1, 0, false);
  send(mp::kActLoopCut);
  modal("0.5");
  closed(10, "loop cut");
  click(2, 0, false);
  check(selCount(2) == 2, "mesh editor: clicking a face after a cut selects only that face");
  send(mp::kActSubdivide);
  closed(13, "subdivide of one face");
  meshPolyFlush(ed);   // grava o OBJ: o que vem agora e o arquivo relido
  check(topo().poly.isClosedManifold() && topo().poly.f.size() == 13, "mesh editor: save and reload keep the mesh closed and every face");
  check(selCount(0) == 0 && selCount(2) == 0, "mesh editor: no stale selection after the reload");

  fresh("MeCube3");
  click(2, 0, false);
  send(mp::kActDeleteFaces);
  check(topo().poly.f.size() == 5 && topo().diag.boundaryEdges == 4, "mesh editor: Delete in Face mode removes one face");
  send(mp::kActFillHoles);
  closed(6, "fill holes");
  send(mp::kActFillHoles);
  check(topo().poly.f.size() == 6, "mesh editor: Fill Holes does nothing on a closed mesh");
  undoAll("delete and fill");

  fresh("MeCube4");
  click(1, 0, false);
  ed.meshSel[2].assign(ed.meshSel[2].size(), 0);
  ed.meshSel[2][5] = 1;   // selecao velha de outro modo nao pode influir
  send(mp::kActDeleteFaces);
  check(topo().poly.f.size() == 4, "mesh editor: Delete in Edge mode removes the two faces of the edge");
  undoAll("edge delete");

  fresh("MeCube5");
  click(1, 0, false);
  send(mp::kActMergeCenter);
  check(topo().poly.isClosedManifold() && topo().poly.v.size() == 7, "mesh editor: merging an edge keeps the mesh closed");
  undoAll("merge");

  fresh("MeCube6");
  click(0, 0, false);
  const auto moved = mesh_poly::captureSel(topo(), ed.meshSel).verts;
  send(mp::kActMovePos);
  check(topo().poly.isClosedManifold() && topo().poly.f.size() == 6 && mesh_poly::captureSel(topo(), ed.meshSel).verts == moved,
        "mesh editor: moving a vertex keeps the quads and the selection");
  send(mp::kActSelectMore);
  check(selCount(0) == 4, "mesh editor: Select More works after a move");
  send(mp::kActSelectAll);
  send(mp::kActDeleteFaces);
  check(topo().poly.f.size() == 6, "mesh editor: deleting everything is refused");

  fresh("MeCube7");
  send(mp::kActModAddMirror);
  send(mp::kActModApplyAll);
  check(topo().poly.isClosedManifold() && ed.meshModifiers.empty(), "mesh editor: the Mirror modifier keeps the cube closed");
  ed.meshModifiers.clear();

  fresh("MeCube8");   // o anterior ficou com edicao pendente: grava-lo nao pode apagar a selecao deste. P2: o material segue a face quando a topologia muda, no desfazer e no arquivo relido
  {
    MeshSlotsComp ms;
    ms.materials = {"a.mat", "b.mat"};
    ms.faceSlot.assign(shown().idx.size() / 3, 0);
    ms.faceSlot[0] = ms.faceSlot[1] = 1;   // a primeira face do cubo
    const auto n0 = topo().poly.faceNormal(static_cast<std::size_t>(topo().triFace[0]));
    ed.scene.world().add<MeshSlotsComp>(ed.selected, ms);
    ed.meshTopoOf = nullptr;
    const auto slotFaces = [&](bool& rightSide) {
      const auto& slots = ed.scene.world().get<MeshSlotsComp>(ed.selected)->faceSlot;
      const auto& t = topo();
      std::vector<std::uint8_t> f(t.poly.f.size(), 0);
      rightSide = slots.size() == t.triFace.size();
      for (std::size_t i = 0; i < slots.size() && i < t.triFace.size(); ++i) {
        if (slots[i] != 1 || t.triFace[i] < 0) continue;
        f[static_cast<std::size_t>(t.triFace[i])] = 1;
        const auto n = t.poly.faceNormal(static_cast<std::size_t>(t.triFace[i]));
        rightSide = rightSide && n.x * n0.x + n.y * n0.y + n.z * n0.z > 0.f;
      }
      return std::count(f.begin(), f.end(), std::uint8_t{1});
    };
    bool side = false;
    click(2, 0, false);
    send(mp::kActSubdivide);
    check(slotFaces(side) == 4 && side, "mesh editor: the four new faces keep the material of the original face");
    send(mp::kActUndo);
    check(slotFaces(side) == 1 && side, "mesh editor: undo gives the material back to one face");
    send(mp::kActRedo);
    meshPolyFlush(ed);
    check(slotFaces(side) == 4 && side, "mesh editor: materials are still on the right faces after save and reload");
    // Triangulos -> quads: com a malha em memoria e lendo o arquivo. O material cobre os mesmos 8 triangulos.
    const auto triangulate = [&] {
      const std::vector<std::uint32_t> single(shown().idx.size() / 3, 1u);
      auto p = mesh_poly::fromMesh(shown(), nullptr, &single, &ed.scene.world().get<MeshSlotsComp>(ed.selected)->faceSlot);
      meshPolyCommit(ed, ed.selected, std::move(p), nullptr);
    };
    const auto quadsKeepMaterial = [&] {
      const auto tris = shown().idx.size() / 3;   // e nao as faces: um OBJ so de triangulos reabre com os quads planos ja juntos
      send(mp::kActSelectAll);
      ed.statusLine.clear();
      send(mp::kActTrisToQuads);
      const bool ran = ed.statusLine.find("triangle pairs joined into quads") != std::string::npos;   // so a contagem nao prova: relida, a malha ja mostra quads
      const auto& slots = ed.scene.world().get<MeshSlotsComp>(ed.selected)->faceSlot;
      return ran && topo().poly.f.size() < tris && slotFaces(side) >= 4 && side && std::count(slots.begin(), slots.end(), std::uint16_t{1}) == 8;
    };
    triangulate();
    check(quadsKeepMaterial(), "mesh editor: tris to quads keeps the materials of the edited mesh");
    triangulate();
    meshPolyFlush(ed);
    check(quadsKeepMaterial(), "mesh editor: tris to quads keeps the materials of the saved mesh");
  }

  fresh("MeCube9");   // sem poder gravar, a edicao nao pode sumir
  {
    click(2, 0, false);
    send(mp::kActSubdivide);
    const auto root = ed.project.root;
    const auto blocker = root / "zz_not_a_folder";
    writeTextFile(blocker, "x");   // um arquivo no lugar da pasta do projeto: toda gravacao falha
    ed.project.root = blocker;
    const std::size_t errors = tool::debug().count(tool::Severity::Error);
    const bool wrote = meshPolyFlush(ed);
    const bool reported = tool::debug().count(tool::Severity::Error) == errors + 1;
    ed.project.root = root;
    std::error_code ec;
    fs::remove(blocker, ec);
    check(!wrote && reported && !ed.meshRing.empty() && topo().poly.f.size() == 9, "mesh editor: a failed write is reported and keeps the edit in memory");
    check(meshPolyFlush(ed) && topo().poly.f.size() == 9 && topo().poly.isClosedManifold(), "mesh editor: saving again works once the folder is back");

    // A cena grava, mas a malha nao: uma pasta com o nome do proximo OBJ. Salvar tem de dizer que falhou.
    send(mp::kActSelectAll);
    send(mp::kActSubdivide);
    const auto faces = topo().poly.f.size();
    const auto wall = ed.project.resolve(meshEditRel(ed.selected, ed.meshHist[ed.selected.index].files.size()));
    fs::create_directories(wall, ec);
    const bool saved = ed.saveScene();
    check(!saved && ed.statusLine.find("could not write") != std::string::npos && !ed.meshRing.empty() && topo().poly.f.size() == faces,
          "mesh editor: saving the scene fails when the mesh cannot be written, and the edit stays open");
    fs::remove(wall, ec);
    check(ed.saveScene() && ed.meshRing.empty() && topo().poly.f.size() == faces, "mesh editor: the scene saves once the mesh can be written");

    // Continuar depois de reabrir: seleciona, opera, desfaz e refaz sobre o arquivo relido.
    click(2, 0, false);
    send(mp::kActSubdivide);
    const auto more = topo().poly.f.size();
    check(more > faces && topo().poly.isClosedManifold(), "mesh editor: editing goes on after save and reload");
    send(mp::kActUndo);
    const bool back = topo().poly.f.size() == faces;
    send(mp::kActRedo);
    check(back && topo().poly.f.size() == more, "mesh editor: undo and redo work on the reloaded mesh");
  }

  // Processo 106: ocultar, isolar, mostrar tudo, Select All com oculto e limpeza ao trocar de objeto.
  {
    fresh("MeVisCube");
    const auto* mr = ed.scene.world().get<MeshRenderer>(ed.selected);
    click(2, 0, false);
    send(mp::kActHideSel);
    check(mesh_vis::hiddenCount(ed.meshVis, topo().triFace) == 1 && selCount(2) == 0,
          "mesh editor: Hide Selected hides 1 face and clears selection");
    check(ed.meshOf(*mr)->idx.size() == 36, "mesh editor: meshOf outside studio view still has 12 triangles");
    send(mp::kActSelectAll);
    check(selCount(2) == 10, "mesh editor: Select All skips the hidden face");
    send(mp::kActUnhideAll);
    check(mesh_vis::hiddenCount(ed.meshVis, topo().triFace) == 0, "mesh editor: Unhide All restores all faces");
    ed.meshMode = 2;
    send(mp::kActSelectNone);
    send(mp::kActIsolateSel);
    check(!mesh_vis::anyHidden(ed.meshVis), "mesh editor: Isolate with nothing selected hides nothing");
    ed.meshMode = 0;
    send(mp::kActSelectAll);   // selecao de outro modo, que nao pode sobrar em vertice oculto
    click(2, 0, false);
    send(mp::kActIsolateSel);
    check(mesh_vis::hiddenCount(ed.meshVis, topo().triFace) == 5 && selCount(0) < static_cast<long>(ed.meshSel[0].size()),
          "mesh editor: Isolate leaves 1 face and drops hidden vertices from the vertex selection");
    send(mp::kActSelectMore);
    check(selCount(2) == 2, "mesh editor: Select More does not reach hidden faces");
    send(mp::kActUnhideAll);
    click(2, 0, false);
    send(mp::kActHideSel);
    check(mesh_vis::anyHidden(ed.meshVis), "mesh editor: hidden mask active before switching object");
    fresh("MeVisCube2");
    send(mp::kActSelectNone);   // dispara applyMeshRequests no objeto novo
    check(!mesh_vis::anyHidden(ed.meshVis), "mesh editor: switching object clears hidden mask");
  }

  meshPolyFlush(ed);
  ed.selected = before;
  ed.meshMode = modeBefore;
  ed.showEditMesh = shownBefore;
  runMeshExportChecks(ed, check);
}

}  // namespace editor
