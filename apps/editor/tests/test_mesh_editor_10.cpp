// Testes dos recursos 1.0 do Mesh Editor (mesh_edit.hpp + UndoStack, plano 53):
// selecao, transformacao, topologia, limpeza, modificadores nao destrutivos, UV, materiais, diagnostico e OBJ/glTF.
#include "test_summary.hpp"
#include "mesh_edit.hpp"
#include "mesh_editor_panel.hpp"
#include "mesh_poly_cut.hpp"
#include "mesh_poly_ops.hpp"
#include "mesh_poly_select.hpp"
#include "tool_editor_shell.hpp"

#include <cmath>
#include <cstdio>

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  if (!ok) {
    ++gFailures;
    std::printf("FALHOU: %s\n", what);
  }
}

namespace me = editor::mesh_edit;
namespace mp = editor::mesh_editor_panel;
namespace poly = editor::mesh_poly;

} // namespace

int FinishMeshEditor10Tests() {
  const auto& tex = me::uvCheckerTexture();
  Check(tex.w == 64 && tex.h == 64 && tex.id != 0 && tex.rgba.size() == 64 * 64 * 4, "uvCheckerTexture gera 64x64 RGBA persistente");
  tool::Material mat;
  mat.albedo = {0.2f, 0.3f, 0.4f};
  me::applyUvChecker(true, mat);
  Check(mat.albedoMap == &tex && mat.albedo.x == 1.f && mat.normalMap == nullptr, "applyUvChecker sobrescreve albedoMap no estudo");

  const tool::Mesh m = tool::Mesh::cube(0.5f);
  std::vector<std::uint8_t> mask(m.pos.size(), 0);
  const tool::Vec3 custom{1.5f, -2.f, 3.f};
  const tool::Vec3 piv = me::computePivot(m, mask, me::PivotMode::Cursor3D, custom);
  Check(std::fabs(piv.x - 1.5f) < 1e-4f && std::fabs(piv.y + 2.f) < 1e-4f && std::fabs(piv.z - 3.f) < 1e-4f,
        "computePivot Cursor3D usa posicao customizada fora da origem");

  tool::Vec3 cur = custom;
  Check(!me::cursorToSelection(m, mask, cur) && std::fabs(cur.x - 1.5f) < 1e-4f,
        "cursorToSelection sem selecao mantem Cursor 3D intacto");
  mask[0] = 1;
  Check(me::cursorToSelection(m, mask, cur) && std::fabs(cur.x - m.pos[0].x) < 1e-4f,
        "cursorToSelection com selecao move Cursor 3D para mediana");

  std::printf("[mesh-editor-10] resultados\n");
  return editor::tests::finish(gFailures);
}

int main() {
  tool::Mesh m = tool::Mesh::cube(0.5f);
  editor::tool_shell::UndoStack<tool::Mesh> undo(32);

  // 1) Selecao: all, none, invert, hide/isolate, material (more, less e linked: test_mesh_poly_select).
  {
    std::vector<std::uint8_t> sel;
    me::selectAll(sel, m.pos.size());
    Check(sel.size() == m.pos.size() && sel[0] == 1, "selectAll marca todos os vertices");
    me::selectInvert(sel, m.pos.size());
    Check(sel[0] == 0, "selectInvert limpa quando todos estavam marcados");
    sel[0] = 1;
    std::vector<std::uint8_t> hidden;
    me::isolateSelected(sel, hidden);
    Check(hidden.size() == sel.size() && hidden[0] == 0, "isolateSelected mantem selecao visivel");
    me::unhideAll(hidden);
    Check(hidden[0] == 0, "unhideAll reexibe elementos");
  }

  // 1b) Coincidentes: o cubo de 24 verts tem 3 vertices por canto; a mascara deve expandir para todos (anti-descolamento).
  {
    std::vector<std::uint8_t> mask(m.pos.size(), 0);
    mask[0] = 1;
    const tool::Vec3 p0 = m.pos[0];
    me::expandMaskToCoincident(m, mask);
    int same = 0, diff = 0;
    for (std::size_t i = 0; i < m.pos.size(); ++i) {
      const bool coincident = std::fabs(m.pos[i].x - p0.x) < 1e-5f && std::fabs(m.pos[i].y - p0.y) < 1e-5f && std::fabs(m.pos[i].z - p0.z) < 1e-5f;
      if (coincident) { ++same; Check(mask[i] == 1, "expandMaskToCoincident marca cada coincidente do canto"); }
      else if (mask[i]) ++diff;
    }
    Check(same >= 2, "expandMaskToCoincident encontra >=2 coincidentes no canto do cubo");
    Check(diff == 0, "expandMaskToCoincident nao seleciona vertices de outra posicao");
  }

  // 2) Transformacao (translate + snap + rotate + scale) com Undo/Redo.
  {
    const float y0 = m.pos[0].y;
    std::vector<std::uint8_t> mask(m.pos.size(), 0);
    mask[0] = 1;
    undo.push(m);
    Check(me::translateVertices(m, mask, {0.f, 0.37f, 0.f}, 0.25f), "translateVertices com snap 0.25 aplica deslocamento");
    Check(std::fabs((m.pos[0].y - y0) - 0.25f) < 1e-4f, "snap arredonda 0.37 para 0.25");
    Check(undo.undo(m) && std::fabs(m.pos[0].y - y0) < 1e-4f, "undo restaura posicao original do vertice");
    Check(undo.redo(m) && std::fabs((m.pos[0].y - y0) - 0.25f) < 1e-4f, "redo reaplica translacao");
    Check(undo.undo(m), "volta ao cubo base");

    const tool::Vec3 piv = me::computePivot(m, mask, me::PivotMode::Cursor3D, {0.f, 0.f, 0.f});
    undo.push(m);
    Check(me::rotateVertices(m, mask, 1, 90.f, piv), "rotateVertices gira em torno do pivo");
    Check(undo.undo(m), "undo desfaz rotacao");
    undo.push(m);
    Check(me::scaleVertices(m, mask, {2.f, 2.f, 2.f}, piv), "scaleVertices escala em torno do pivo");
    Check(undo.undo(m), "undo desfaz escala");
  }

  // 3) Topologia sobre PolyMesh, com desfazer: cada operacao muda a malha, deixa-a fechada e volta ao cubo.
  poly::PolyMesh p = poly::fromMesh(m);
  {
    editor::tool_shell::UndoStack<poly::PolyMesh> steps(32);
    const std::size_t faces = p.f.size();
    const std::uint64_t start = p.hash();
    std::vector<std::uint8_t> oneFace(faces, 0);
    oneFace[0] = 1;
    const auto edge = p.edges().front();
    std::vector<std::uint8_t> edgeEnds(p.v.size(), 0);
    edgeEnds[edge.first] = edgeEnds[edge.second] = 1;
    const auto step = [&](const char* what, std::size_t expected, auto&& op) {
      steps.push(p);
      Check(op() && p.isClosedManifold() && p.f.size() == expected, what);
      Check(steps.undo(p) && p.hash() == start, what);
    };
    step("inset: anel de 4 faces, fechada, desfaz", faces + 4, [&] { return poly::insetRegion(p, oneFace, 0.1f, 0.f, nullptr); });
    step("extrude: 4 paredes, fechada, desfaz", faces + 4, [&] { return poly::extrudeRegion(p, oneFace, 0.25f, nullptr); });
    step("subdivide: 1 face vira 4, fechada, desfaz", faces + 3, [&] { return poly::subdivideFaces(p, oneFace, nullptr); });
    step("bevel: 1 faixa nova, fechada, desfaz", faces + 1, [&] { return poly::bevelEdges(p, {edge}, 0.1f, nullptr); });
    step("loop cut: 4 faces divididas, fechada, desfaz", faces + 4, [&] { return poly::loopCut(p, {edge}, 0.f) > 0; });
    step("apagar e fechar o buraco volta a 6 faces, desfaz", faces, [&] { return poly::deleteFaces(p, oneFace) == 1 && p.f.size() == faces - 1 && poly::fillHoles(p) == 1; });
    step("juntar 2 vertices, fechada, desfaz", faces, [&] { return poly::mergeVerts(p, edgeEnds) == 1; });
  }

  // 4) Limpeza: vertice solto, sombreamento plano e liso, inverter e recalcular normais.
  {
    tool::Mesh dirty = tool::Mesh::cube(0.5f);
    dirty.pos.push_back({9.f, 9.f, 9.f}); // vertice solto
    Check(me::diagnoseMesh(dirty).looseVertices == 1, "diagnoseMesh detecta vertice solto");
    poly::PolyMesh c = p;
    c.v.push_back({9.f, 9.f, 9.f});
    c.compact();
    Check(c.v.size() == p.v.size(), "compact remove vertice solto");

    c.smooth = false;
    Check(c.toMesh().pos.size() == 24, "sombreamento plano repete o vertice por face");
    c.smooth = true;
    c.hasUv = false;
    for (auto& f : c.f) for (auto& l : f.loops) l.u = l.w = 0.f;   // sem costura de UV sobra um vertice por canto
    Check(c.toMesh().pos.size() == 8, "sombreamento liso compartilha o vertice");

    std::vector<std::uint8_t> f0(c.f.size(), 0);
    f0[0] = 1;
    Check(poly::flipFaces(c, f0) && !c.isClosedManifold(), "flipFaces inverte a face selecionada");
    Check(poly::orientOutward(c) == 1 && c.isClosedManifold(), "orientOutward desvira a face");
  }

  // 5) Mirror, UV, Materiais, Medicao e IO (OBJ/glTF).
  {
    poly::PolyMesh side = p;
    for (auto& v : side.v) v.x += 2.f;   // todo do lado positivo: o espelho e uma segunda peca
    Check(poly::mirror(side, 0) && side.f.size() == p.f.size() * 2 && side.isClosedManifold(), "mirror duplica a peca que nao toca o plano");
    poly::PolyMesh centered = p;
    Check(poly::mirror(centered, 0) && centered.isClosedManifold(), "mirror do cubo centrado solda no plano");

    const auto checker = me::generateUvCheckerRgba(32, 4);
    Check(checker.size() == 32 * 32 * 4, "generateUvCheckerRgba gera textura xadrez 32x32");
    tool::Mesh uvM = m;
    Check(me::transformUvs(uvM, {}, 0.25f, 0.f, 90.f, 2.f, 2.f) && uvM.uv.size() == uvM.pos.size() * 2,
          "transformUvs gera/transforma coordenadas UV");

    me::MaterialTable mt;
    mt.slots.push_back({"Metal", "Materials/metal.mat", {0.7f, 0.7f, 0.8f, 1.f}});
    std::vector<std::uint8_t> fSel(m.idx.size() / 3, 0);
    fSel[0] = fSel[1] = 1;
    Check(me::assignMaterialToSelected(mt, m.idx.size() / 3, fSel, 1), "assignMaterialToSelected atribui slot 1");
    std::vector<std::uint8_t> reSel;
    me::selectByMaterialSlot(mt, m.idx.size() / 3, 1, reSel);
    Check(reSel[0] == 1 && reSel[1] == 1 && reSel[2] == 0, "selectByMaterialSlot recupera faces do slot 1");

    const me::Bounds b = me::selectionBounds(m);
    Check(b.valid && std::fabs(b.size.x - 1.f) < 1e-3f, "selectionBounds mede cubo 1x1x1 m");

    const tool::Mesh scaled = me::applyTransformToMesh(m, {2.f, 1.f, 1.f}, {0.f, 0.f, 0.f});
    Check(std::fabs(me::selectionBounds(scaled).size.x - 2.f) < 1e-3f, "applyTransformToMesh aplica escala na geometria");

    const std::string obj = me::toObj(m);
    tool::Mesh roundTrip;
    Check(me::fromObj(obj, roundTrip) && roundTrip.idx.size() == m.idx.size(), "OBJ ida-e-volta preserva triangulos");

    const std::string gltf = me::toGltf(m, "CubeTest");
    Check(gltf.find("\"version\": \"2.0\"") != std::string::npos && gltf.find("data:application/octet-stream;base64,") != std::string::npos,
          "toGltf exporta glTF 2.0 autocontido com buffer base64");
  }

  // 6) Integridade do registro unico do Mesh Editor, atalhos e estado habilitado/desabilitado (processo 106).
  {
    const auto& reg = mp::toolRegistry();
    Check(editor::tool_shell::validateRegistry(reg.data(), reg.size()), "registro do Mesh Editor e integro e sem ids repetidos");
    const auto* selNone = editor::tool_shell::findTool(reg.data(), reg.size(), mp::kActSelectNone);
    const auto* hideSel = editor::tool_shell::findTool(reg.data(), reg.size(), mp::kActHideSel);
    const auto* unhideAll = editor::tool_shell::findTool(reg.data(), reg.size(), mp::kActUnhideAll);
    const auto* isolateSel = editor::tool_shell::findTool(reg.data(), reg.size(), mp::kActIsolateSel);
    Check(selNone && hideSel && unhideAll && isolateSel, "registro contem Select None, Hide Selected, Unhide All e Isolate");
    Check(mp::MeshEditorPanel::actionForKey(SDLK_A, SDL_KMOD_NONE) == mp::kActSelectAll, "atalho A resolve para Select All");
    Check(mp::MeshEditorPanel::actionForKey(SDLK_A, SDL_KMOD_ALT) == mp::kActSelectNone, "atalho Alt+A resolve para Select None");
    Check(mp::MeshEditorPanel::actionForKey(SDLK_H, SDL_KMOD_NONE) == mp::kActHideSel, "atalho H resolve para Hide Selected");
    Check(mp::MeshEditorPanel::actionForKey(SDLK_H, SDL_KMOD_ALT) == mp::kActUnhideAll, "atalho Alt+H resolve para Unhide All");
    Check(mp::MeshEditorPanel::actionForKey(SDLK_H, SDL_KMOD_SHIFT) == mp::kActIsolateSel, "atalho Shift+H resolve para Isolate");

    mp::Values v;
    v.hasMesh = true;
    v.hasSelection = false;
    v.hiddenFaces = 0;
    Check(!mp::MeshEditorPanel::actionEnabled(v, mp::kActSelectNone) && !mp::MeshEditorPanel::actionEnabled(v, mp::kActHideSel) &&
          !mp::MeshEditorPanel::actionEnabled(v, mp::kActIsolateSel), "SelectNone/Hide/Isolate desabilitados sem selecao");
    Check(!mp::MeshEditorPanel::actionEnabled(v, mp::kActUnhideAll), "Unhide All desabilitado sem faces ocultas");
    v.hasSelection = true;
    v.hiddenFaces = 2;
    Check(mp::MeshEditorPanel::actionEnabled(v, mp::kActSelectNone) && mp::MeshEditorPanel::actionEnabled(v, mp::kActHideSel) &&
          mp::MeshEditorPanel::actionEnabled(v, mp::kActIsolateSel) && mp::MeshEditorPanel::actionEnabled(v, mp::kActUnhideAll),
          "SelectNone/Hide/Isolate/Unhide habilitados com selecao e ocultos");
  }

  return FinishMeshEditor10Tests();
}
