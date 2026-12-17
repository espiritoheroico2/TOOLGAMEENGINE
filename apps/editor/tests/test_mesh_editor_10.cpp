// Testes dos recursos 1.0 do Mesh Editor (mesh_edit.hpp + UndoStack, plano 53):
// selecao, transformacao, topologia, limpeza, modificadores nao destrutivos, UV, materiais, diagnostico e OBJ/glTF.
#include "test_summary.hpp"
#include "mesh_edit.hpp"
#include "mesh_editor_panel.hpp"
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

} // namespace

int main() {
  tool::Mesh m = tool::Mesh::cube(0.5f);
  editor::tool_shell::UndoStack<tool::Mesh> undo(32);

  // 1) Selecao: all, none, invert, linked, more, less, hide/isolate, material.
  {
    std::vector<std::uint8_t> sel;
    me::selectAll(sel, m.pos.size());
    Check(sel.size() == m.pos.size() && sel[0] == 1, "selectAll marca todos os vertices");
    me::selectInvert(sel, m.pos.size());
    Check(sel[0] == 0, "selectInvert limpa quando todos estavam marcados");
    sel[0] = 1;
    me::selectMoreVertices(m, sel);
    int cntMore = 0;
    for (auto f : sel) cntMore += f;
    Check(cntMore > 1, "selectMoreVertices expande para vizinhos");
    me::selectLinkedVertices(m, sel);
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

  // 3) Topologia: Inset, Subdivide, Bevel, Loop Cut, Fill Holes e Slide Vertex com Undo.
  {
    const std::size_t baseTris = m.idx.size() / 3;
    std::vector<std::uint8_t> oneFace(baseTris, 0);
    oneFace[0] = 1;

    undo.push(m);
    Check(me::insetFaces(m, oneFace, 0.3f) && m.idx.size() / 3 == baseTris + 6, "insetFaces cria anel interno (+6 triangulos)");
    Check(undo.undo(m) && m.idx.size() / 3 == baseTris, "undo desfaz inset");

    undo.push(m);
    Check(me::subdivideFaces(m, oneFace, 0.2f) && m.idx.size() / 3 == baseTris + 3, "subdivideFaces divide 1 triangulo em 4");
    Check(undo.undo(m) && m.idx.size() / 3 == baseTris, "undo desfaz subdivisao");

    undo.push(m);
    const auto edges = mp::uniqueEdges(m.idx);
    std::vector<std::uint8_t> oneEdge(edges.size(), 0);
    oneEdge[0] = 1;
    Check(me::bevelEdges(m, edges, oneEdge, 0.1f, 2) && m.idx.size() / 3 > baseTris, "bevelEdges chanfra aresta selecionada");
    Check(undo.undo(m) && m.idx.size() / 3 == baseTris, "undo desfaz bevel");

    undo.push(m);
    Check(me::loopCutByPlane(m, 1, 0.f) && m.idx.size() / 3 > baseTris, "loopCutByPlane corta a malha no eixo Y");
    Check(undo.undo(m) && m.idx.size() / 3 == baseTris, "undo desfaz loop cut");

    // Deletar 1 face abre buraco; fillHoles fecha o buraco.
    undo.push(m);
    Check(me::deleteByType(m, me::DeleteKind::Faces, oneFace) && m.idx.size() / 3 == baseTris - 1, "deleteByType remove face");
    Check(me::fillHoles(m) && m.idx.size() / 3 > baseTris - 1, "fillHoles fecha o buraco aberto");
    Check(undo.undo(m) && m.idx.size() / 3 == baseTris, "undo restaura malha antes de deletar/preencher");

    // Deslizar vertice ao longo da aresta.
    undo.push(m);
    const tool::Vec3 beforeSlide = m.pos[0];
    Check(me::slideVertex(m, 0, 1, 0.5f) && me::vecLen(me::vecSub(m.pos[0], beforeSlide)) > 1e-4f, "slideVertex desliza vertice");
    Check(undo.undo(m), "undo desfaz deslize de vertice");
  }

  // 4) Limpeza: removeDoubles, mergeVertices, flipNormals, recalculateNormalsOutward, shadeFlat/Smooth, deleteLoose.
  {
    tool::Mesh dirty = tool::Mesh::cube(0.5f);
    dirty.pos.push_back({9.f, 9.f, 9.f}); // vertice solto
    Check(me::diagnoseMesh(dirty).looseVertices == 1, "diagnoseMesh detecta vertice solto");
    Check(me::deleteLooseGeometry(dirty) == 1 && me::diagnoseMesh(dirty).looseVertices == 0, "deleteLooseGeometry remove vertice solto");

    const std::size_t vertsBefore = dirty.pos.size();
    Check(me::shadeFlat(dirty) && dirty.pos.size() == dirty.idx.size(), "shadeFlat descompartilha vertices por face");
    Check(me::shadeSmooth(dirty) && dirty.pos.size() <= vertsBefore, "shadeSmooth solda duplicados e suaviza");

    std::vector<std::uint8_t> f0(dirty.idx.size() / 3, 0);
    f0[0] = 1;
    Check(me::flipSelectedNormals(dirty, f0), "flipSelectedNormals inverte face selecionada");
    Check(me::recalculateNormalsOutward(dirty), "recalculateNormalsOutward reorienta faces para fora");
  }

  // 5) Modificadores nao destrutivos (Mirror, Decimate, Triangulate), UV, Materiais, Medicao e IO (OBJ/glTF).
  {
    std::vector<me::Modifier> stack = {
      {me::ModifierKind::Mirror, true, 0, 1.f},
      {me::ModifierKind::Triangulate, true, 0, 1.f},
    };
    const tool::Mesh evaluated = me::evaluateModifiers(m, stack);
    Check(evaluated.idx.size() == m.idx.size() * 2, "Mirror + Triangulate dobra triangulos sem alterar a malha base");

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

  // 6) Integridade do registro unico do Mesh Editor.
  {
    const auto& reg = mp::toolRegistry();
    Check(editor::tool_shell::validateRegistry(reg.data(), reg.size()), "registro do Mesh Editor e integro e sem ids repetidos");
  }

  std::printf("[mesh-editor-10] resultados\n");
  return editor::tests::finish(gFailures);
}
