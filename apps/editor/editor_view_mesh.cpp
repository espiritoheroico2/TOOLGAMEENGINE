// Mesh Editor e "Editar malha na cena".
#include "editor_view_internal.hpp"

namespace {

editor::mesh_editor_panel::Values gMeshValues;

// --- Mesh Editor --------------------------------------------------------------------------------------------

// Mesh Editor (plano 43, escopo 3): a malha do objeto selecionado isolada (so a subarvore dele entra na vista), vista pela
// camera orbital do editor. A textura e renderizada a cada quadro com a janela aberta (sem cache: custo de uma vista extra).
editor::sui::ViewImage updateMeshTexture(Editor& ed, SDL_Renderer* sdl, const tool::Camera& cam, int w, int h, int& tw, int& th) {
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
constexpr std::size_t kMeshOverlayMax = 20000;

// Triangulos por face da malha mostrada (vazio = so triangulos): o anel adiantado, senao os quads gravados no OBJ.
std::vector<tool::u32> meshGroupsOf(Editor& ed) {
  if (!ed.meshRing.empty() && ed.meshRing.at() > 0 && ed.meshRingOwner == ed.selected) return ed.meshRing.cur().faceTris();
  const auto* mr = ed.scene.world().alive(ed.selected) ? ed.scene.world().get<ed_::MeshRenderer>(ed.selected) : nullptr;
  if (!mr || mr->shape != 3 || mr->node >= 0) return {};
  return editor::mesh_poly::objFileFaceTris(ed.project.resolve(mr->modelPath()));
}

// Arestas unicas da malha sem as diagonais dos quads, em cache por (ponteiro, revisao, quantidade de triangulos).
const std::vector<std::pair<tool::u32, tool::u32>>& meshEdgesOf(Editor& ed, const tool::Mesh& m) {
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
void buildMeshOverlay(Editor& ed, tool::Entity sel, const tool::Camera& cam, int w, int h, const editor::sui::Box& body, editor::mesh_editor_panel::Values& v) {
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
void fillMeshGizmo(Editor& ed, tool::Entity sel, const tool::Camera& cam, const tool::Mesh& mesh,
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
void meshSceneExit(Editor& ed) {
  editor::meshOpEnd(ed, false);
  editor::meshGizmoEnd(ed, false);
  editor::meshPolyFlush(ed);
  ed.meshSceneEdit = false;
  ed.requestViews();
}

}  // namespace

// Botoes Object/Vertex/Edge/Face da Scene: -1 sai do modo, 0/1/2 entra (ou troca o elemento).
void applySceneMeshMode(Editor& ed, int mode) {
  if (mode < 0) { if (ed.meshSceneEdit) meshSceneExit(ed); return; }
  if (ed.playing) return;
  ed.meshSceneEdit = true;
  ed.meshMode = std::clamp(mode, 0, 2);
  ed.requestViews();
}

// "Editar malha na cena" (estilo ProBuilder): os elementos da malha selecionada sao projetados com a camera da Scene, na
// posicao real do objeto. Mesma conta do Mesh Editor isolado (buildMeshOverlay), so que a "imagem" e a propria Scene 1:1.
void buildSceneMeshValues(Editor& ed, const tool::Camera& cam, editor::sui::Box img, scene_panel::Values& v) {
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

namespace {

void drawMeshSui(Editor& ed, SDL_Renderer* sdl) {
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
constexpr float kMeshExtrudeStep = 0.25f;   // unidades da malha (antes da escala do objeto)

// (meshEditRel, setMeshModel, meshEditEnsureBase, meshEditCommit e meshStep foram para editor_state.hpp: P3a, para o selftest.)
[[maybe_unused]] void meshExtrude(Editor& ed) {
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

void meshSave(Editor& ed) {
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
void applyMeshGizmo(Editor& ed, const editor::mesh_editor_panel::Requests& r, int mode) {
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
void loadMeshSlots(Editor& ed, tool::Entity sel) {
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
void storeMeshSlots(Editor& ed) {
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

constexpr float kTrisToQuadsMaxAngle = 40.f;   // graus entre as normais

// Tris to Quads (Alt+J). Parte do que esta na tela: antes da 1a operacao sao os triangulos do arquivo, e nao os quads
// coplanares que o anel montou por conta propria.
void meshTrisToQuads(Editor& ed) {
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

}  // namespace

// Pedidos do Mesh Editor: troca de modo, orbita, zoom, o X da moldura (fecha a janela e a flag) e a selecao por clique.
// Clique sem Ctrl/Shift substitui a selecao; no vazio limpa; Ctrl/Shift alterna o elemento.
void applyMeshRequests(Editor& ed, const editor::mesh_editor_panel::Requests& r) {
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

void drawMeshWindow(Editor& ed, SDL_Renderer* sdl) {
  if (gMeshPanel) drawMeshSui(ed, sdl);
}

void drawMeshPass(Editor& ed, SDL_Renderer* sdl, bool onThisPass) {
  if (!gMeshPanel || !onThisPass) return;
  const editor::mesh_editor_panel::Values none;
  editor::mesh_editor_panel::Requests req;
  if (!gMeshPanel->draw(sdl, gMeshFrame ? gMeshValues : none, req)) tool::logError(std::string("Mesh Editor SpriteUI render failed: ") + SDL_GetError());
  applyMeshRequests(ed, req);
}
