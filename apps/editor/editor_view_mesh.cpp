// Mesh Editor e "Editar malha na cena".
#include "editor_view_internal.hpp"
#include "lock_state.hpp"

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
    // Processo 106: prepara a malha filtrada antes de ligar meshStudioView, para incluir previa de arrasto/polyLive.
    struct VisRestore { const void*& ptr; ~VisRestore() { ptr = nullptr; } } visGuard{ed.meshVis.shownFor};
    if (editor::mesh_vis::anyHidden(ed.meshVis)) {
      const auto* mr = ed.scene.world().alive(ed.selected) ? ed.scene.world().get<ed_::MeshRenderer>(ed.selected) : nullptr;
      if (const tool::Mesh* src = mr ? ed.meshOf(*mr) : nullptr) {
        if (ed.meshVis.lastSrc != src || ed.meshVis.lastSrcRev != src->revision || ed.meshVis.lastRev != ed.meshVis.rev) {
          editor::mesh_vis::buildShown(*src, ed.meshVis.hiddenTri, ed.meshVis.shown);
          ed.meshVis.lastSrc = src;
          ed.meshVis.lastSrcRev = src->revision;
          ed.meshVis.lastRev = ed.meshVis.rev;
        }
        ed.meshVis.shownFor = mr;
      }
    }
    // Q-217: rig de estudio (sem luzes, ceu, sondas nem GI da cena) so durante esta vista.
    struct StudioRestore { bool& f; ~StudioRestore() { f = false; } } studio{ed.meshStudioView};
    ed.meshStudioView = true;
    raw = ed.renderView(cam, w, h, editor::Zone::SceneRender, nullptr);
  }
  if (!raw && !ed.lastGpuViewTex.isNull()) {
    ed.attachView(ed.meshTex, 5);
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

// Projeta marcadores e contorno das faces visiveis no modo Face (<= 80L, Lei 34).
template <class ToWin>
void buildMeshOverlayFaces(Editor& ed, const tool::Mesh& mesh, const editor::mesh_poly::ShownTopology& topo,
                           const tool::Mat4& m, const editor::sui::Box& body, float ox, float oy, float s,
                           bool hasHidden, const std::vector<std::uint8_t>& flags,
                           editor::mesh_editor_panel::Values& v, ToWin&& toWin) {
  using Pixel = editor::scene_view_model::Pixel;
  const std::size_t tris = mesh.idx.size() / 3;
  v.faces.x0 = ox; v.faces.y0 = oy; v.faces.width = v.texW * s; v.faces.height = v.texH * s;
  v.faces.idx = mesh.idx;
  if (hasHidden) v.faces.hidden = ed.meshVis.hiddenTri;
  v.faces.verts.reserve(mesh.pos.size());
  for (const tool::Vec3& p : mesh.pos) {
    const tool::Vec4 c = m.mul({p.x, p.y, p.z, 1.f});
    v.faces.verts.push_back({c.x, c.y, c.w});
  }
  if (&mesh == &ed.meshDrag.preview && tris > 40000) return;
  std::vector<std::uint8_t> shownFace(topo.poly.f.size(), 0);   // um marcador por face, no meio dela (e nao um por triangulo)
  Pixel a{}, b{};
  for (std::size_t t = 0; t < tris && t < topo.triFace.size(); ++t) {
    if (hasHidden && t < ed.meshVis.hiddenTri.size() && ed.meshVis.hiddenTri[t]) continue;
    if (topo.triFace[t] < 0) continue;
    const auto fi = static_cast<std::size_t>(topo.triFace[t]);
    if (shownFace[fi]) continue;
    shownFace[fi] = 1;
    tool::Vec3 c{0.f, 0.f, 0.f};
    const auto& loops = topo.poly.f[fi].loops;
    if (&mesh == &ed.meshDrag.preview) c = (mesh.pos[mesh.idx[t * 3]] + mesh.pos[mesh.idx[t * 3 + 1]] + mesh.pos[mesh.idx[t * 3 + 2]]) * (1.f / 3.f);
    else { for (const auto& l : loops) c = c + topo.poly.v[l.v]; c = c * (1.f / static_cast<float>(loops.size())); }
    if (toWin(c, a)) { v.px.push_back(a); v.ids.push_back(static_cast<std::uint32_t>(t)); }
  }
  auto toWinNoOcc = [&](tool::Vec3 p, Pixel& out) {
    const tool::Vec4 c = m.mul({p.x, p.y, p.z, 1.f});
    if (c.w <= 0.f) return false;
    out = {ox + (c.x / c.w * 0.5f + 0.5f) * v.texW * s, oy + (1.f - (c.y / c.w * 0.5f + 0.5f)) * v.texH * s};
    return out.x >= body.x && out.x <= body.x + body.w && out.y >= body.y && out.y <= body.y + body.h;
  };
  for (const auto& [ia, ib] : editor::mesh_edit::selectionBoundaryEdges(mesh, flags)) {
    if (toWinNoOcc(mesh.pos[ia], a) && toWinNoOcc(mesh.pos[ib], b)) {
      v.contourA.push_back(a);
      v.contourB.push_back(b);
    }
  }
}

// Preenche v.px/pxB/ids/sel do modo atual. Os pontos sao mapeados pelo ajuste Conter da imagem dentro do corpo (body).
void buildMeshOverlay(Editor& ed, tool::Entity sel, const tool::Camera& cam, int w, int h, const editor::sui::Box& body, editor::mesh_editor_panel::Values& v) {
  using Pixel = editor::scene_view_model::Pixel;
  if (ed.meshSelOwner != sel) {   // outro objeto: a selecao antiga nao vale mais
    ed.meshSelOwner = sel;
    for (auto& f : ed.meshSel) f.clear();
  }
  ed.meshVis.syncOwner(sel.index, sel.generation);
  const ed_::MeshRenderer* mr = ed.scene.world().get<ed_::MeshRenderer>(sel);
  const tool::Mesh* mesh = mr ? ed.meshOf(*mr) : nullptr;
  if (!mesh) return;
  const std::size_t verts = mesh->pos.size(), tris = mesh->idx.size() / 3;
  if (!ed.meshVis.hiddenTri.empty() && ed.meshVis.hiddenTri.size() != tris) ed.meshVis.clear();   // contagem mudou fora de meshKeepSel
  const bool hasHidden = editor::mesh_vis::anyHidden(ed.meshVis);
  if (verts > kMeshOverlayMax || tris > kMeshOverlayMax) { v.note = T("Overlay off: mesh has more than 20000 elements"); return; }
  const int mode = std::clamp(v.mode, 0, 2);
  const auto& topo = editor::meshTopology(ed, *mesh);
  const std::vector<std::pair<tool::u32, tool::u32>>* edges = mode == 1 ? &topo.edges : nullptr;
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
    if (hasHidden) {
      std::vector<std::uint32_t> visIdx;
      visIdx.reserve(mesh->idx.size());
      for (std::size_t t = 0; t < tris; ++t) {
        if (t < ed.meshVis.hiddenTri.size() && ed.meshVis.hiddenTri[t]) continue;
        visIdx.insert(visIdx.end(), {mesh->idx[t * 3], mesh->idx[t * 3 + 1], mesh->idx[t * 3 + 2]});
      }
      depth.build(std::max(2, static_cast<int>(v.texW) / 2), std::max(2, static_cast<int>(v.texH) / 2), clip, visIdx);
    } else {
      depth.build(std::max(2, static_cast<int>(v.texW) / 2), std::max(2, static_cast<int>(v.texH) / 2), clip, mesh->idx);
    }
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
    const auto visV = hasHidden ? editor::mesh_vis::visibleVertexMask(verts, mesh->idx, ed.meshVis.hiddenTri, topo.owner)
                                : std::vector<std::uint8_t>{};
    for (std::size_t i = 0; i < verts; ++i) {
      if (hasHidden && !visV[i]) continue;
      if (topo.firstCopy[i] && toWin(mesh->pos[i], a)) { v.px.push_back(a); v.ids.push_back(static_cast<std::uint32_t>(i)); }
    }
  } else if (mode == 1) {
    const auto visE = hasHidden ? editor::mesh_vis::visibleEdgeMask(*edges, mesh->idx, ed.meshVis.hiddenTri, topo.owner)
                                : std::vector<std::uint8_t>{};
    for (std::size_t k = 0; k < edges->size(); ++k) {
      if (hasHidden && !visE[k]) continue;
      const auto [ia, ib] = (*edges)[k];
      if (toWin(mesh->pos[ia], a) && toWin(mesh->pos[ib], b)) { v.px.push_back(a); v.pxB.push_back(b); v.ids.push_back(static_cast<std::uint32_t>(k)); }
    }
  } else {
    buildMeshOverlayFaces(ed, *mesh, topo, m, body, ox, oy, s, hasHidden, flags, v, toWin);
  }
  v.sel.resize(v.ids.size());
  for (std::size_t i = 0; i < v.ids.size(); ++i) v.sel[i] = flags[v.ids[i]];
}

// P3a: gizmo no pivo da selecao (so com vertices selecionados). `area` = retangulo da imagem na janela, onde `cam` projeta.
void fillMeshGizmo(Editor& ed, tool::Entity sel, const tool::Camera& cam, const tool::Mesh& mesh,
                          const std::vector<std::uint8_t>& vmask, vm::Area area, editor::mesh_editor_panel::Values& v) {
  if (!std::any_of(vmask.begin(), vmask.end(), [](std::uint8_t f) { return f != 0; })) return;
  const tool::Mat4 wm = ed.worldMat(sel);
  const tool::Vec3 piv = wm.transformPoint(editor::mesh_edit::computePivot(mesh, vmask, static_cast<editor::mesh_edit::PivotMode>(ed.meshPivotMode), ed.meshCursor3D));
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
  if (!editor::meshPolyFlush(ed)) return;   // nao gravou: continua no modo para nao perder a edicao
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
  v.canEditMesh = mr && !ed.playing && !editor::isLocked(w, sel) && mr->shape != ed_::kSpriteShape && !(mr->shape == 3 && mr->node >= 0);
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
  const auto vmask = editor::mesh_edit::selectedVertexMask(*mesh, ed.meshMode, ed.meshSel[static_cast<std::size_t>(m.mode)], editor::meshTopology(ed, *mesh).edges);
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
        const auto& topo = editor::meshTopology(ed, *mesh);
        const auto& edges = topo.edges;
        const auto& curSel = ed.meshSel[std::clamp(ed.meshMode, 0, 2)];
        v.hasSelection = std::any_of(curSel.begin(), curSel.end(), [](std::uint8_t f) { return f != 0; });
        v.hiddenFaces = editor::mesh_vis::hiddenCount(ed.meshVis, topo.triFace);
        v.stats = editor::mesh_edit::computeStats(*mesh, edges, ed.meshSel[0], ed.meshSel[1], ed.meshSel[2]);
        v.stats.vertices = topo.poly.v.size();   // conta os elementos da malha, nao as copias da tela
        v.stats.faces = topo.poly.f.size();
        const auto faces = editor::mesh_poly::faceSelFromTris(ed.meshSel[2], topo.triFace, topo.poly.f.size());
        v.stats.selFaces = static_cast<std::size_t>(std::count(faces.begin(), faces.end(), std::uint8_t{1}));
        v.diag = topo.diag;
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

void meshSave(Editor& ed) {
  ed.saveScene();
  ed.statusLine = "Mesh Editor: scene saved with the mesh.";
}

// P3a: caixa de selecao e arrasto do gizmo. O arrasto mexe numa previa em memoria e grava UM passo de historico ao soltar.
void applyMeshGizmo(Editor& ed, const editor::mesh_editor_panel::Requests& r, int mode) {
  namespace sv = editor::scene_view_model;
  namespace me = editor::mesh_edit;
  if (r.box) {   // caixa: ids resolvidos pelo painel
    std::vector<std::uint32_t> hits = r.boxIds;
    const auto* bmr = ed.scene.world().alive(ed.selected) ? ed.scene.world().get<ed_::MeshRenderer>(ed.selected) : nullptr;
    const tool::Mesh* shown = bmr ? ed.meshOf(*bmr) : nullptr;
    if (mode == 2 && shown) {   // o marcador e um por face: marca todos os triangulos dela
      const auto& topo = editor::meshTopology(ed, *shown);
      std::vector<std::uint8_t> tri(topo.triFace.size(), 0);
      for (const auto t : r.boxIds) if (t < tri.size()) tri[t] = 1;
      const auto all = editor::mesh_poly::trisFromFaceSel(editor::mesh_poly::faceSelFromTris(tri, topo.triFace, topo.poly.f.size()), topo.triFace);
      hits.clear();
      for (std::size_t t = 0; t < all.size(); ++t) if (all[t]) hits.push_back(static_cast<std::uint32_t>(t));
    }
    me::applyBoxOp(ed.meshSel[mode], hits, r.boxOp);
  }
  if (ed.meshDrag.active && ed.meshDragEntity != ed.selected) editor::meshGizmoEnd(ed, false);   // trocou de objeto: descarta
  if (r.gizmoPhase == 1) {   // inicio: copia a malha e monta o arrasto com a selecao atual
    const auto* mr = ed.scene.world().alive(ed.selected) ? ed.scene.world().get<ed_::MeshRenderer>(ed.selected) : nullptr;
    const tool::Mesh* cur = mr ? ed.meshOf(*mr) : nullptr;
    if (cur) {
      auto vmask = me::selectedVertexMask(*cur, mode, ed.meshSel[mode], editor::meshTopology(ed, *cur).edges);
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
    auto groups = editor::meshEditFaceTris(ed, *mr);
    if (groups.empty()) groups.assign(mesh->idx.size() / 3, 1u);
    const auto* ms = ed.scene.world().get<ed_::MeshSlotsComp>(e);
    p = mpoly::fromMesh(*mesh, &triFace, &groups, ms ? &ms->faceSlot : nullptr);
  }
  const auto fsel = ed.meshMode == 2 ? mpoly::faceSelFromTris(ed.meshSel[2], triFace, p.f.size()) : std::vector<std::uint8_t>{};
  std::vector<std::uint8_t> out;
  const std::size_t n = mpoly::trisToQuads(p, fsel, kTrisToQuadsMaxAngle, &out);
  if (!n) { ed.statusLine = "Mesh Editor: no triangles could be joined into quads."; return; }
  editor::meshPolyCommit(ed, e, std::move(p), out.empty() ? nullptr : &out);
  ed.statusLine = "Mesh Editor: triangle pairs joined into quads: " + std::to_string(n);
}

// Objeto trancado (ou com o pai trancado): tira do pedido o que muda a malha; selecao, vista e exportar seguem.
editor::mesh_editor_panel::Requests lockedMeshRequests(Editor& ed, editor::mesh_editor_panel::Requests r) {
  if (!editor::isLocked(ed.scene.world(), ed.selected)) return r;
  const bool edits = editor::mesh_editor_panel::actionEditsMesh(r.action);
  if (edits || r.gizmoPhase == 1) ed.statusLine = T("Object is locked: unlock it (padlock) before editing.");
  if (edits) r.action = -1;
  r.gizmoPhase = 0;
  if (ed.meshDrag.active) r.gizmoEnd = 4;   // trancado no meio do arrasto: descarta
  return r;
}

}  // namespace

// Pedidos do Mesh Editor: troca de modo, orbita, zoom, o X da moldura (fecha a janela e a flag) e a selecao por clique.
// Clique sem Ctrl/Shift substitui a selecao; no vazio limpa; Ctrl/Shift alterna o elemento.
// Ponto unico: o que esta oculto nunca fica selecionado, em nenhum modo (mover depois de trocar de modo o arrastaria).
void dropHiddenFromSel(Editor& ed, tool::Entity sel) {
  namespace mv = editor::mesh_vis;
  if (!mv::anyHidden(ed.meshVis)) return;
  const auto* mr = ed.scene.world().alive(sel) ? ed.scene.world().get<ed_::MeshRenderer>(sel) : nullptr;
  const tool::Mesh* mesh = mr ? ed.meshOf(*mr) : nullptr;
  if (!mesh) return;
  const auto& topo = editor::meshTopology(ed, *mesh);
  const auto keep = [](std::vector<std::uint8_t>& s, const std::vector<std::uint8_t>& shown) {
    for (std::size_t i = 0; i < s.size() && i < shown.size(); ++i) if (!shown[i]) s[i] = 0;
  };
  keep(ed.meshSel[0], mv::visibleVertexMask(mesh->pos.size(), mesh->idx, ed.meshVis.hiddenTri, topo.owner));
  keep(ed.meshSel[1], mv::visibleEdgeMask(topo.edges, mesh->idx, ed.meshVis.hiddenTri, topo.owner));
  for (std::size_t t = 0; t < ed.meshSel[2].size() && t < ed.meshVis.hiddenTri.size(); ++t) if (ed.meshVis.hiddenTri[t]) ed.meshSel[2][t] = 0;
}

bool applyMeshSelAction(Editor& ed, const tool::Mesh* curMesh, int mode, int action) {
  namespace mp = editor::mesh_editor_panel;
  namespace me = editor::mesh_edit;
  namespace mpoly = editor::mesh_poly;
  namespace mv = editor::mesh_vis;
  if (!curMesh) return action >= mp::kActSelectAll && action <= mp::kActIsolateSel;
  const auto& topo = editor::meshTopology(ed, *curMesh);
  const std::size_t total = mode == 0 ? curMesh->pos.size() : mode == 1 ? topo.edges.size() : curMesh->idx.size() / 3;
  switch (action) {
    case mp::kActSelectAll: me::selectAll(ed.meshSel[mode], total); return true;
    case mp::kActSelectNone: me::selectNone(ed.meshSel[mode], total); return true;
    case mp::kActSelectInvert: me::selectInvert(ed.meshSel[mode], total); return true;
    case mp::kActHideSel: {
      const auto triMask = mv::trisFromSelection(mode, ed.meshSel[mode], curMesh->idx, topo.edges, topo.triFace, topo.owner);
      mv::hide(ed.meshVis, triMask);
      editor::meshSelNone(ed, topo);
      ed.requestViews();
      return true;
    }
    case mp::kActUnhideAll:
      mv::unhideAll(ed.meshVis);
      ed.requestViews();
      return true;
    case mp::kActIsolateSel: {
      const auto triMask = mv::trisFromSelection(mode, ed.meshSel[mode], curMesh->idx, topo.edges, topo.triFace, topo.owner);
      if (std::find(triMask.begin(), triMask.end(), std::uint8_t{1}) == triMask.end()) return true;   // sem selecao, isolar esconderia tudo
      mv::isolate(ed.meshVis, triMask);
      ed.requestViews();
      return true;
    }
    case mp::kActSelectLinked: case mp::kActSelectMore: case mp::kActSelectLess: {
      const auto& topo = editor::meshTopology(ed, *curMesh);
      const auto cur = mpoly::captureSel(topo, ed.meshSel);
      const auto next = action == mp::kActSelectLinked ? mpoly::linkedSel(topo.poly, cur, mode)
                      : action == mp::kActSelectMore ? mpoly::growSel(topo.poly, cur, mode) : mpoly::shrinkSel(topo.poly, cur, mode);
      mpoly::applySel(topo, next, ed.meshSel);
      return true;
    }
    default: return false;
  }
}

bool applyMeshTransformAction(Editor& ed, tool::Entity sel, const tool::Mesh* curMesh, int mode,
                              const std::vector<std::pair<tool::u32, tool::u32>>& edgesShown, int action) {
  namespace mp = editor::mesh_editor_panel;
  namespace me = editor::mesh_edit;
  switch (action) {
    case mp::kActMovePos: case mp::kActMoveNeg:
      editor::meshPointsApply(ed, "Mesh Editor: moved selection.", nullptr, [&](tool::Mesh& m) {
        auto vmask = me::selectedVertexMask(m, mode, ed.meshSel[mode], edgesShown);
        me::expandMaskToCoincident(m, vmask);
        return me::translateVertices(m, vmask, {0.f, action == mp::kActMovePos ? 0.2f : -0.2f, 0.f}, ed.meshSnapOn ? 0.25f : 0.f, ed.meshMirrorAxis);
      });
      return true;
    case mp::kActRotatePos:
      editor::meshPointsApply(ed, "Mesh Editor: rotated selection 15 deg.", nullptr, [&](tool::Mesh& m) {
        auto vmask = me::selectedVertexMask(m, mode, ed.meshSel[mode], edgesShown);
        me::expandMaskToCoincident(m, vmask);
        return me::rotateVertices(m, vmask, 1, 15.f, me::computePivot(m, vmask, static_cast<me::PivotMode>(ed.meshPivotMode), ed.meshCursor3D));
      });
      return true;
    case mp::kActScaleUp: case mp::kActScaleDown:
      editor::meshPointsApply(ed, "Mesh Editor: scaled selection.", nullptr, [&](tool::Mesh& m) {
        auto vmask = me::selectedVertexMask(m, mode, ed.meshSel[mode], edgesShown);
        me::expandMaskToCoincident(m, vmask);
        const float f = action == mp::kActScaleUp ? 1.15f : 0.87f;
        return me::scaleVertices(m, vmask, {f, f, f}, me::computePivot(m, vmask, static_cast<me::PivotMode>(ed.meshPivotMode), ed.meshCursor3D));
      });
      return true;
    case mp::kActCyclePivot: ed.meshPivotMode = (ed.meshPivotMode + 1) % 3; return true;
    case mp::kActCursorToSel:
      if (curMesh) {
        const auto vmask = me::selectedVertexMask(*curMesh, mode, ed.meshSel[mode], edgesShown);
        me::cursorToSelection(*curMesh, vmask, ed.meshCursor3D);
      }
      return true;
    case mp::kActCursorToOrigin: ed.meshCursor3D = {0.f, 0.f, 0.f}; return true;
    case mp::kActApplyTransform:
      if (editor::mesh_poly::PolyRing::PoseStep pose{true}; editor::meshPointsApply(ed, "Mesh Editor: applied object transform.", nullptr, [&](tool::Mesh& m) {
        auto* tr = ed.scene.world().get<ed_::Transform>(sel);
        if (!tr) return false;
        pose.before = {tr->rot[0], tr->rot[1], tr->rot[2], tr->scale[0], tr->scale[1], tr->scale[2]};
        m = me::applyTransformToMesh(m, {tr->scale[0], tr->scale[1], tr->scale[2]}, {tr->rot[0], tr->rot[1], tr->rot[2]});
        tr->scale[0] = tr->scale[1] = tr->scale[2] = 1.f;
        tr->rot[0] = tr->rot[1] = tr->rot[2] = 0.f;
        return true;
      })) ed.meshRing.setCurPose(pose);
      return true;
    default: return false;
  }
}

bool applyMeshPolyAction(Editor& ed, int mode, int action) {
  namespace mp = editor::mesh_editor_panel;
  namespace mpoly = editor::mesh_poly;
  switch (action) {
    case mp::kActSubdivide:
      editor::meshPolyApply(ed, "Mesh Editor: subdivided faces.", "Mesh Editor: select faces (Face mode) to subdivide.",
        [](mpoly::PolyMesh& p, const mpoly::ElementSel& s, std::vector<std::uint8_t>* out) { return mpoly::subdivideFaces(p, s.faces, out); });
      return true;
    case mp::kActFillHoles:
      editor::meshPolyApply(ed, "Mesh Editor: filled holes.", "Mesh Editor: no open holes found.",
        [](mpoly::PolyMesh& p, const mpoly::ElementSel&, std::vector<std::uint8_t>*) { return mpoly::fillHoles(p) > 0; });
      return true;
    case mp::kActMergeCenter:
      editor::meshPolyApply(ed, "Mesh Editor: merged vertices.", "Mesh Editor: select 2+ vertices to merge.",
        [mode](mpoly::PolyMesh& p, const mpoly::ElementSel& s, std::vector<std::uint8_t>*) { return mpoly::mergeVerts(p, mpoly::vertsOfSel(p, s, mode)) > 0; });
      return true;
    case mp::kActRemoveDoubles: editor::meshPolyWeld(ed, 1e-4f); return true;
    case mp::kActDissolve:
      editor::meshPolyApply(ed, "Mesh Editor: dissolved selection.", "Mesh Editor: select vertices, edges or faces to dissolve.",
        [mode](mpoly::PolyMesh& p, const mpoly::ElementSel& s, std::vector<std::uint8_t>*) {
          return mode == 0 ? mpoly::dissolveVerts(p, s.verts) > 0
                           : mpoly::dissolveEdges(p, mode == 1 ? s.edges : mpoly::edgesBetweenSelected(p, s.faces)) > 0;
        });
      return true;
    case mp::kActTrisToQuads: meshTrisToQuads(ed); return true;
    case mp::kActDeleteFaces:
      editor::meshPolyApply(ed, "Mesh Editor: deleted selection.", "Mesh Editor: nothing selected to delete.",
        [mode](mpoly::PolyMesh& p, const mpoly::ElementSel& s, std::vector<std::uint8_t>*) {
          if (mode == 0) return mpoly::deleteVerts(p, s.verts) > 0;
          return (mode == 1 ? mpoly::deleteEdges(p, s.edges) : mpoly::deleteFaces(p, s.faces)) > 0;
        });
      return true;
    case mp::kActRecalcNormals:
      editor::meshPolyApply(ed, "Mesh Editor: normals recalculated outwards.", "Mesh Editor: normals already point outwards.",
        [](mpoly::PolyMesh& p, const mpoly::ElementSel&, std::vector<std::uint8_t>*) { return mpoly::orientOutward(p) > 0; });
      return true;
    case mp::kActFlipNormals: editor::meshPolyFlip(ed); return true;
    case mp::kActShadeSmooth: case mp::kActShadeFlat:
      editor::meshPolyApply(ed, action == mp::kActShadeSmooth ? "Mesh Editor: shade smooth." : "Mesh Editor: shade flat.", "Mesh Editor: shading is already like this.",
        [smooth = action == mp::kActShadeSmooth](mpoly::PolyMesh& p, const mpoly::ElementSel&, std::vector<std::uint8_t>*) {
          return std::exchange(p.smooth, smooth) != smooth;
        });
      return true;
    case mp::kActDeleteLoose:
      editor::meshPolyApply(ed, "Mesh Editor: loose geometry removed.", "Mesh Editor: no loose vertices.",
        [](mpoly::PolyMesh& p, const mpoly::ElementSel&, std::vector<std::uint8_t>*) {
          const std::size_t before = p.v.size();
          p.compact();
          return p.v.size() != before;
        });
      return true;
    default: return false;
  }
}

void applyMeshViewMatAction(Editor& ed, tool::Entity sel, const tool::Mesh* curMesh, int mode,
                            const std::vector<std::pair<tool::u32, tool::u32>>& edgesShown, int action) {
  namespace mp = editor::mesh_editor_panel;
  namespace me = editor::mesh_edit;
  namespace mpoly = editor::mesh_poly;
  switch (action) {
    case mp::kActExtrude: editor::meshOpBegin(ed, editor::kMeshOpExtrude); break;
    case mp::kActInset: editor::meshOpBegin(ed, editor::kMeshOpInset); break;
    case mp::kActBevel: editor::meshOpBegin(ed, editor::kMeshOpBevel); break;
    case mp::kActLoopCut: editor::meshOpBegin(ed, editor::kMeshOpLoopCut); break;
    case mp::kActUndo: editor::meshStep(ed, -1); break;
    case mp::kActRedo: editor::meshStep(ed, 1); break;
    case mp::kActSave: meshSave(ed); break;
    case mp::kActExportObj: if (curMesh) editor::meshExport(ed, sel, ".obj", me::toObj(*curMesh)); break;
    case mp::kActExportGltf: if (curMesh) editor::meshExport(ed, sel, ".gltf", me::toGltf(*curMesh)); break;
    case mp::kActGizmoMove: ed.meshGizmoMode = 0; break;
    case mp::kActGizmoRotate: ed.meshGizmoMode = 1; break;
    case mp::kActGizmoScale: ed.meshGizmoMode = 2; break;
    case mp::kActToggleSnap: ed.meshSnapOn = !ed.meshSnapOn; break;
    case mp::kActCycleMirrorAxis: ed.meshMirrorAxis = ed.meshMirrorAxis >= 2 ? -1 : ed.meshMirrorAxis + 1; break;
    case mp::kActToggleWireframe: ed.meshWireframe = !ed.meshWireframe; break;
    case mp::kActToggleXRay: ed.meshXRay = !ed.meshXRay; break;
    case mp::kActToggleUvChecker: ed.meshUvChecker = !ed.meshUvChecker; break;
    case mp::kActViewFront: me::viewPresetAngles(me::ViewPreset::Front, ed.meshYaw, ed.meshPitch); break;
    case mp::kActViewRight: me::viewPresetAngles(me::ViewPreset::Right, ed.meshYaw, ed.meshPitch); break;
    case mp::kActViewTop: me::viewPresetAngles(me::ViewPreset::Top, ed.meshYaw, ed.meshPitch); break;
    case mp::kActFrameSel:
      if (curMesh) {
        const auto vmask = me::selectedVertexMask(*curMesh, mode, ed.meshSel[mode], editor::meshTopology(ed, *curMesh).edges);
        ed.meshDist = me::frameDistanceForBounds(me::selectionBounds(*curMesh, vmask));
      }
      break;
    case mp::kActModAddMirror: ed.meshModifiers.push_back({me::ModifierKind::Mirror, true, 0, 0.5f}); break;
    case mp::kActModAddDecimate: ed.meshModifiers.push_back({me::ModifierKind::Decimate, true, 0, 0.5f}); break;
    case mp::kActModAddTriangulate: ed.meshModifiers.push_back({me::ModifierKind::Triangulate, true, 0, 1.f}); break;
    case mp::kActModClear: ed.meshModifiers.clear(); break;
    case mp::kActModApplyAll:
      if (editor::meshPolyApply(ed, "Mesh Editor: applied modifiers.", "Mesh Editor: no modifier applies to this mesh.",
            [&ed](mpoly::PolyMesh& p, const mpoly::ElementSel&, std::vector<std::uint8_t>*) { return editor::meshModifiersApply(p, ed.meshModifiers); }))
        ed.meshModifiers.clear();
      break;
    case mp::kActUvRotate90:
      editor::meshPointsApply(ed, "Mesh Editor: rotated UVs 90 deg.", nullptr, [&](tool::Mesh& m) {
        return me::transformUvs(m, me::selectedVertexMask(m, mode, ed.meshSel[mode], edgesShown), 0.f, 0.f, 90.f, 1.f, 1.f);
      });
      break;
    case mp::kActUvScaleUp:
      editor::meshPointsApply(ed, "Mesh Editor: scaled UVs.", nullptr, [&](tool::Mesh& m) {
        return me::transformUvs(m, me::selectedVertexMask(m, mode, ed.meshSel[mode], edgesShown), 0.f, 0.f, 0.f, 1.25f, 1.25f);
      });
      break;
    case mp::kActMatAddSlot: {
      me::MaterialSlot slot{"Mat " + std::to_string(ed.meshMaterials.slots.size()), {}, {0.7f, 0.7f, 0.7f, 1.f}};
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
    default: break;
  }
}

void applyMeshRequests(Editor& ed, const editor::mesh_editor_panel::Requests& asked) {
  if (asked.help) editor::openHelp("mesh_editor");
  const editor::mesh_editor_panel::Requests r = lockedMeshRequests(ed, asked);
  namespace mp = editor::mesh_editor_panel;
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
  ed.meshVis.syncOwner(sel.index, sel.generation);
  loadMeshSlots(ed, sel);
  const auto* mr = ed.scene.world().alive(sel) ? ed.scene.world().get<ed_::MeshRenderer>(sel) : nullptr;
  const tool::Mesh* curMesh = mr ? ed.meshOf(*mr) : nullptr;
  const int mode = std::clamp(ed.meshMode, 0, 2);
  const auto edgesShown = curMesh && r.action >= 0 ? editor::meshTopology(ed, *curMesh).edges : std::vector<std::pair<tool::u32, tool::u32>>{};

  if (r.action >= 0 && !applyMeshSelAction(ed, curMesh, mode, r.action) &&
      !applyMeshTransformAction(ed, sel, curMesh, mode, edgesShown, r.action) &&
      !applyMeshPolyAction(ed, mode, r.action)) {
    applyMeshViewMatAction(ed, sel, curMesh, mode, edgesShown, r.action);
  }
  if (r.action >= 0) dropHiddenFromSel(ed, sel);
  ed.meshYaw -= r.orbitX * 0.01f;
  ed.meshPitch = std::clamp(ed.meshPitch + r.orbitY * 0.01f, -1.5f, 1.5f);
  ed.meshDist = std::clamp(ed.meshDist * std::pow(0.9f, r.zoom), 0.3f, 200.f);
  if (r.select) {
    auto& f = ed.meshSel[static_cast<std::size_t>(mode)];
    if (!r.selectAdd) std::fill(f.begin(), f.end(), std::uint8_t{0});
    if (r.selectIndex >= 0 && static_cast<std::size_t>(r.selectIndex) < f.size()) {
      const std::uint8_t nextVal = r.selectAdd ? static_cast<std::uint8_t>(f[static_cast<std::size_t>(r.selectIndex)] ^ 1) : std::uint8_t{1};
      if (mode == 2 && curMesh) {
        const auto& triFace = editor::meshTopology(ed, *curMesh).triFace;
        const auto hit = static_cast<std::size_t>(r.selectIndex);
        for (std::size_t t = 0; t < triFace.size() && t < f.size(); ++t)
          if (t == hit || (hit < triFace.size() && triFace[hit] >= 0 && triFace[t] == triFace[hit])) f[t] = nextVal;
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
