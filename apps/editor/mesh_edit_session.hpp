#pragma once

// Sessao do Mesh Editor: historico (anel em memoria e arquivos), operador modal e arrasto do gizmo. Sem janela, para o
// selftest alcancar. Incluido SO no fim de editor_state.hpp (precisa do Editor completo); nao inclui nada de volta.
// Regra: o que muda faces passa por meshPolyApply; o que so move pontos ou UV passa por meshPointsApply ou pelo gizmo.

#include "material_asset.hpp"
#include "mesh_poly_cut.hpp"
#include "mesh_poly_ops.hpp"
#include "mesh_poly_select.hpp"

namespace editor {
tool::Mat4 inverseAffine(const tool::Mat4& a);   // corpo em editor_hier.cpp

// Caminho relativo do passo `n` do historico do objeto `e`.
inline std::string meshEditRel(tool::Entity e, std::size_t n) {
  return "Meshes/edit/e" + std::to_string(e.index) + "g" + std::to_string(e.generation) + "_" + std::to_string(n) + ".obj";
}

// Exporta para Meshes/<nome do objeto>.ext; se ja existe, _2, _3...: nunca grava por cima de uma exportacao anterior.
inline std::string meshExport(Editor& ed, tool::Entity e, const std::string& ext, const std::string& text) {
  const auto* n = ed.scene.world().get<Name>(e);
  const std::string base = "Meshes/" + material_asset::sanitizeName(n && n->text[0] ? n->text : "mesh");
  std::string rel = base + ext;
  std::error_code ec;
  for (int i = 2; std::filesystem::exists(ed.project.resolve(rel), ec); ++i) rel = base + "_" + std::to_string(i) + ext;
  if (writeTextFile(ed.project.resolve(rel), text)) { ed.statusLine = "Mesh Editor: exported: " + rel; return rel; }
  ed.statusLine = "Mesh Editor: export failed: " + rel;
  tool::logError("Mesh Editor: could not write " + rel);
  return {};
}

// Aponta o MeshRenderer para um OBJ do historico (modelo importado).
inline void setMeshModel(Editor& ed, tool::Entity e, const std::string& rel) {
  auto* mr = ed.scene.world().get<MeshRenderer>(e);
  if (!mr) return;
  mr->shape = 3;   // modelo importado: a malha vem do arquivo do historico
  mr->node = -1;
  mr->setModelPath(rel);
}

// Largura inicial de cada operador modal e nomes para a barra de status.
inline constexpr int kMeshOpExtrude = 1, kMeshOpInset = 2, kMeshOpBevel = 3, kMeshOpLoopCut = 4;
inline constexpr float kMeshBevelStart = 0.05f;   // o chanfro ja nasce visivel; os outros partem de 0
// Nome do operador modal na barra de status; "" quando `kind` nao e um operador.
inline const char* meshOpName(int kind) {
  constexpr const char* kNames[] = {"", "Extrude", "Inset", "Bevel", "Loop Cut"};
  return kind >= kMeshOpExtrude && kind <= kMeshOpLoopCut ? kNames[kind] : "";
}

// Quads gravados no OBJ que o objeto mostra hoje (vazio = so triangulos).
inline std::vector<std::uint32_t> meshEditFaceTris(Editor& ed, const MeshRenderer& mr) {
  if (mr.shape != 3 || mr.node >= 0) return {};
  return mesh_poly::objFileFaceTris(ed.project.resolve(mr.modelPath()));
}

// Falha ao gravar um OBJ da edicao: codigo no log e aviso na barra. Quem chama mantem a edicao em memoria.
inline bool meshWriteFailed(Editor& ed, const std::string& rel) {
  ed.statusLine = "Mesh Editor: could not write " + rel + ". The edit is still open: free disk space or check the folder, then save again.";
  tool::debug().report("TOOL-E163", tool::Severity::Error, "Mesh Editor: falha ao gravar " + ed.project.resolve(rel).string());
  return false;
}

// Garante o historico do objeto: a primeira operacao grava a malha atual (primitiva ou importada) como base.
inline bool meshEditEnsureBase(Editor& ed, tool::Entity e) {
  auto& h = ed.meshHist[e.index];
  if (!h.files.empty()) return true;
  auto* mr = ed.scene.world().get<MeshRenderer>(e);
  if (!mr) return false;
  if (mr->shape == 3 && mr->node >= 0) { ed.statusLine = "Mesh Editor: edit a whole model, not one part of it."; return false; }
  const tool::Mesh* cur = ed.meshOf(*mr);
  if (!cur || cur->pos.empty()) return false;
  const std::string rel = meshEditRel(e, 0);
  if (!writeTextFile(ed.project.resolve(rel), mesh_edit::toObj(*cur, meshEditFaceTris(ed, *mr)))) return meshWriteFailed(ed, rel);
  h.files.push_back(rel);
  h.at = 0;
  return true;
}

// Grava `next` como novo passo do historico (descarta o que estava para refazer) e mostra o novo modelo.
// `faceTris` = faces de `next`; sem ele, mantem os quads do arquivo atual se a topologia nao mudou.
inline bool meshEditCommit(Editor& ed, tool::Entity e, const tool::Mesh& next, const std::vector<std::uint32_t>* faceTris = nullptr) {
  std::vector<std::uint32_t> keep;
  if (faceTris) keep = *faceTris;
  else if (const auto* mr = ed.scene.world().get<MeshRenderer>(e)) {
    if (const tool::Mesh* cur = ed.meshOf(*mr); cur && cur->idx == next.idx) keep = meshEditFaceTris(ed, *mr);
  }
  auto& h = ed.meshHist[e.index];
  h.files.resize(h.at + 1);
  const std::string rel = meshEditRel(e, h.files.size());
  if (!writeTextFile(ed.project.resolve(rel), mesh_edit::toObj(next, keep))) return meshWriteFailed(ed, rel);
  h.files.push_back(rel);
  h.at = h.files.size() - 1;
  setMeshModel(ed, e, rel);
  return true;
}

// --- Q-223: undo em memoria (anel de PolyMesh) e operador modal ---------------------------------------------------------
// Guarda no cache a ligacao entre a malha mostrada `m` e `t`.
inline void meshTopologyStore(Editor& ed, const tool::Mesh& m, mesh_poly::ShownTopology t) {
  ed.meshTopo = std::move(t);
  ed.meshTopoOf = &m;
  ed.meshTopoIdx = m.idx.data();
  ed.meshTopoRev = m.revision;
  ed.meshTopoTris = m.idx.size() / 3;
}

// Malha mostrada -> PolyMesh, com as faces gravadas. Sem faces gravadas, junta em quads so triangulos do mesmo material.
inline mesh_poly::PolyMesh meshPolyRead(Editor& ed, tool::Entity e, const MeshRenderer& mr, const tool::Mesh& m, std::vector<int>* triFace) {
  const auto groups = meshEditFaceTris(ed, mr);
  const auto* ms = ed.scene.world().get<MeshSlotsComp>(e);
  return mesh_poly::fromMesh(m, triFace, &groups, ms ? &ms->faceSlot : nullptr);
}

// Vertices, arestas e faces que a tela mostra para `m` (a malha do objeto selecionado). E a fonte unica da selecao.
inline const mesh_poly::ShownTopology& meshTopology(Editor& ed, const tool::Mesh& m) {
  const std::size_t tris = m.idx.size() / 3;
  if (&m == &ed.meshDrag.preview && ed.meshTopoTris == tris && ed.meshTopo.owner.size() == m.pos.size()) return ed.meshTopo;   // arrasto so move pontos
  if (ed.meshTopoOf == &m && ed.meshTopoIdx == m.idx.data() && ed.meshTopoRev == m.revision && ed.meshTopoTris == tris) return ed.meshTopo;
  const auto* mr = ed.scene.world().alive(ed.selected) ? ed.scene.world().get<MeshRenderer>(ed.selected) : nullptr;
  std::vector<int> triFace;
  auto p = mr ? meshPolyRead(ed, ed.selected, *mr, m, &triFace) : mesh_poly::fromMesh(m, &triFace);
  auto owner = mesh_poly::weldedOwners(p, m);
  meshTopologyStore(ed, m, mesh_poly::makeTopology(std::move(p), m.idx, std::move(owner), std::move(triFace)));
  return ed.meshTopo;
}

// Nada selecionado, mas ja no tamanho da malha: com o vetor vazio, um clique antes do proximo quadro era ignorado.
inline void meshSelNone(Editor& ed, const mesh_poly::ShownTopology& t) {
  ed.meshSel[0].assign(t.owner.size(), 0);
  ed.meshSel[1].assign(t.edges.size(), 0);
  ed.meshSel[2].assign(t.triFace.size(), 0);
}

// Troca a malha mostrada mantendo a selecao se as faces continuam as mesmas; senao limpa (indice velho nao vale na malha nova).
template <typename Fn>
void meshKeepSel(Editor& ed, tool::Entity e, Fn&& change) {
  const auto shown = [&]() -> const tool::Mesh* {
    const auto* mr = ed.scene.world().alive(e) ? ed.scene.world().get<MeshRenderer>(e) : nullptr;
    return mr ? ed.meshOf(*mr) : nullptr;
  };
  const tool::Mesh* before = e == ed.selected ? shown() : nullptr;
  mesh_poly::ElementSel sel;
  mesh_poly::PolyMesh old;
  if (before) { const auto& t = meshTopology(ed, *before); sel = mesh_poly::captureSel(t, ed.meshSel); old = t.poly; }
  change();
  const tool::Mesh* after = before ? shown() : nullptr;
  if (after) {
    const auto& t = meshTopology(ed, *after);
    if (mesh_poly::sameTopology(old, t.poly)) { mesh_poly::applySel(t, sel, ed.meshSel); return; }
    meshSelNone(ed, t);
    ed.meshVis.clear();   // topologia mudou: indices antigos da mascara nao valem mais
    return;
  }
  for (auto& s : ed.meshSel) s.clear();
  ed.meshVis.clear();
}

// Mostra `p` no lugar da malha em arquivo (sem OBJ, sem recarregar): o arquivo so e gravado em meshPolyFlush.
// `preview` = quadro do operador modal: mantem o diagnostico anterior, que e a parte cara e nao muda a previa.
inline void polyShowMesh(Editor& ed, tool::Entity e, const mesh_poly::PolyMesh& p, bool preview = false) {
  auto* mr = ed.scene.world().alive(e) ? ed.scene.world().get<MeshRenderer>(e) : nullptr;
  if (!mr) return;
  ed.polyLive = p.toMesh();
  ed.polyLive.revision = ++ed.polyLiveRev;   // GPU/BVH/bounds so reenviam quando a revisao muda
  ed.polyLiveFor = mr;
  ed.polyLiveOn = true;
  meshTopologyStore(ed, ed.polyLive, mesh_poly::makeTopology(p, ed.polyLive.idx, mesh_poly::emittedOwners(p), p.triFaceMap(), preview ? &ed.meshTopo.diag : nullptr));
  ed.requestFrame();
}

// Snapshot atual do anel: o 0 e a malha do arquivo (nao precisa de malha viva).
inline void polyShowRing(Editor& ed, tool::Entity e) {
  // Multimaterial: faceSlot e por triangulo, entao segue a ordem de triangulos de cada snapshot (inclusive no undo).
  auto* ms = ed.scene.world().alive(e) ? ed.scene.world().get<MeshSlotsComp>(e) : nullptr;
  if (ms && ms->materials.size() > 1 && !ed.meshRing.empty()) {
    const auto& cur = ed.meshRing.cur();
    if (ed.meshRing.at() == 0) {   // base: ordem do arquivo
      ms->faceSlot.resize(ed.meshRingTriFace.size(), 0);
      for (std::size_t t = 0; t < ed.meshRingTriFace.size(); ++t)
        if (const int f = ed.meshRingTriFace[t]; f >= 0) ms->faceSlot[t] = cur.f[static_cast<std::size_t>(f)].slot;
    } else {
      ms->faceSlot = cur.triSlots();
    }
    if (ed.meshMatOwner == e) ed.meshMaterials.faceSlot = ms->faceSlot;
  }
  if (ed.meshRing.empty() || ed.meshRing.at() == 0) { ed.polyLiveOn = false; ed.requestFrame(); return; }
  polyShowMesh(ed, e, ed.meshRing.cur());
}

// Grava a malha em memoria como UM passo do historico em arquivo e encerra a sessao do anel (salvar, trocar de objeto,
// ferramenta antiga). A selecao vira invalida: a malha recarregada tem outra ordem de vertices.
inline bool meshPolyFlush(Editor& ed) {
  if (ed.meshRing.empty()) return true;
  const tool::Entity e = ed.meshRingOwner;
  if (ed.meshRing.at() > 0 && ed.scene.world().alive(e)) {
    const tool::Mesh m = ed.meshRing.cur().toMesh();
    const bool live = std::exchange(ed.polyLiveOn, false);
    const auto faceTris = ed.meshRing.cur().faceTris();
    if (!meshEditCommit(ed, e, m, &faceTris)) { ed.polyLiveOn = live; return false; }   // o anel fica: apagar aqui perderia a edicao
  }
  ed.polyLiveOn = false;
  ed.meshRing.clear();
  ed.meshOp.kind = 0;
  if (e == ed.selected) {   // trocou de objeto com edicao pendente: a selecao na tela ja e do objeto novo
    const auto* mr = ed.scene.world().alive(e) ? ed.scene.world().get<MeshRenderer>(e) : nullptr;
    const tool::Mesh* shown = mr ? ed.meshOf(*mr) : nullptr;
    if (shown) meshSelNone(ed, meshTopology(ed, *shown));
    else for (auto& s : ed.meshSel) s.clear();
    ed.meshVis.clear();
  }
  return true;
}

// Cria o anel do objeto na 1a operacao: base = malha mostrada, soldada e com quads.
inline bool meshPolyEnsure(Editor& ed, tool::Entity e) {
  if (!ed.meshRing.empty() && ed.meshRingOwner == e) return true;
  if (!meshPolyFlush(ed)) return false;   // outro objeto tem edicao que nao deu para gravar
  auto* mr = ed.scene.world().alive(e) ? ed.scene.world().get<MeshRenderer>(e) : nullptr;
  if (!mr || !meshEditEnsureBase(ed, e)) return false;   // base em arquivo: o passo 0 do historico antigo
  ed.meshPreviewOn = false;
  const tool::Mesh* cur = ed.meshOf(*mr);
  if (!cur || cur->pos.empty()) return false;
  ed.meshRing.reset(meshPolyRead(ed, e, *mr, *cur, &ed.meshRingTriFace));
  ed.meshRingOwner = e;
  return true;
}

// Triangulo da malha mostrada -> face da PolyMesh atual (a selecao da UI e por triangulo).
inline std::vector<int> meshPolyTriMap(const Editor& ed) {
  return ed.meshRing.at() == 0 ? ed.meshRingTriFace : ed.meshRing.cur().triFaceMap();
}

// Confirma `p` como novo snapshot. `outFaceSel` (por face de p) vira a selecao de faces; sem ele a selecao fica se as faces
// sao as mesmas e e limpa se mudaram.
inline void meshPolyCommit(Editor& ed, tool::Entity e, mesh_poly::PolyMesh p, const std::vector<std::uint8_t>* outFaceSel) {
  meshKeepSel(ed, e, [&] { ed.meshRing.push(std::move(p)); polyShowRing(ed, e); });
  if (!outFaceSel) return;
  std::fill(ed.meshSel[0].begin(), ed.meshSel[0].end(), std::uint8_t{0});
  std::fill(ed.meshSel[1].begin(), ed.meshSel[1].end(), std::uint8_t{0});
  ed.meshSel[2] = mesh_poly::trisFromFaceSel(*outFaceSel, ed.meshRing.cur().triFaceMap());
}

// Selecao atual em elementos da PolyMesh do anel (chamar depois de meshPolyEnsure).
inline mesh_poly::ElementSel meshPolySel(Editor& ed, tool::Entity e) {
  const auto* mr = ed.scene.world().get<MeshRenderer>(e);
  const tool::Mesh* cur = mr ? ed.meshOf(*mr) : nullptr;
  return cur ? mesh_poly::captureSel(meshTopology(ed, *cur), ed.meshSel) : mesh_poly::ElementSel{};
}

// Aplica uma operacao de PolyMesh ao objeto selecionado: fn(PolyMesh&, const ElementSel&, outFaceSel*) -> bool.
// E o unico caminho das operacoes que mudam faces.
template <typename Fn>
bool meshPolyApply(Editor& ed, const char* okMsg, const char* failMsg, Fn&& fn) {
  const tool::Entity e = ed.selected;
  if (ed.meshOp.kind || !meshPolyEnsure(ed, e)) return false;
  mesh_poly::PolyMesh p = ed.meshRing.cur();
  const auto sel = meshPolySel(ed, e);
  std::vector<std::uint8_t> out;
  if (!fn(p, sel, &out)) { if (failMsg) ed.statusLine = failMsg; return false; }
  if (p.f.empty()) { ed.statusLine = "Mesh Editor: this would remove the whole mesh. Delete the object instead."; return false; }
  meshPolyCommit(ed, e, std::move(p), out.empty() ? nullptr : &out);
  if (okMsg) ed.statusLine = okMsg;
  return true;
}

// Operacao que so move pontos ou muda UV: fn(tool::Mesh&) -> bool sobre a malha mostrada. As faces continuam as mesmas.
template <typename Fn>
bool meshPointsApply(Editor& ed, const char* okMsg, const char* failMsg, Fn&& fn) {
  const tool::Entity e = ed.selected;
  if (ed.meshOp.kind || !meshPolyEnsure(ed, e)) return false;
  const tool::Mesh* cur = ed.meshOf(*ed.scene.world().get<MeshRenderer>(e));
  if (!cur) return false;
  tool::Mesh next = *cur;
  if (!fn(next)) { if (failMsg) ed.statusLine = failMsg; return false; }
  mesh_poly::PolyMesh p = ed.meshRing.cur();
  const auto& topo = meshTopology(ed, *cur);
  mesh_poly::movePoints(p, topo.owner, *cur, next);
  if (next.uv != cur->uv) mesh_poly::setLoopUvs(p, topo, next);
  meshPolyCommit(ed, e, std::move(p), nullptr);
  if (okMsg) ed.statusLine = okMsg;
  return true;
}

// Inverte o lado das faces selecionadas. false = nada selecionado, e a malha nao muda.
inline bool meshPolyFlip(Editor& ed) {
  return meshPolyApply(ed, "Mesh Editor: flipped selected faces.", "Mesh Editor: select faces to flip.",
                       [](mesh_poly::PolyMesh& p, const mesh_poly::ElementSel& s, std::vector<std::uint8_t>* out) {
                         *out = s.faces;
                         return mesh_poly::flipFaces(p, s.faces);
                       });
}

// Junta vertices mais proximos que `dist`. false = nenhum par dentro da distancia, e a malha nao muda.
inline bool meshPolyWeld(Editor& ed, float dist) {
  return meshPolyApply(ed, "Mesh Editor: merged vertices by distance.", "Mesh Editor: no vertices within the distance.",
                       [dist](mesh_poly::PolyMesh& p, const mesh_poly::ElementSel&, std::vector<std::uint8_t>*) {
                         return mesh_poly::weldByDistance(p, dist) > 0;
                       });
}

// Modificadores ligados, na ordem da lista. false = algum nao se aplica a esta malha (nada muda).
inline bool meshModifiersApply(mesh_poly::PolyMesh& p, const std::vector<mesh_edit::Modifier>& stack) {
  bool any = false;
  for (const auto& mod : stack) {
    if (!mod.enabled) continue;
    any = true;
    if (mod.kind == mesh_edit::ModifierKind::Mirror) {
      if (!mesh_poly::mirror(p, mod.mirrorAxis)) return false;
      continue;
    }
    // Decimate e Triangulate trabalham em triangulos; Triangulate mantem os materiais; Decimate nao (as faces mudam).
    const auto slots = p.triSlots();
    const bool decimate = mod.kind == mesh_edit::ModifierKind::Decimate;
    const tool::Mesh in = p.toMesh();
    const tool::Mesh out = decimate ? mesh_edit::applyDecimateModifier(in, mod.decimateRatio) : in;
    const std::vector<std::uint32_t> single(out.idx.size() / 3, 1u);
    p = mesh_poly::fromMesh(out, nullptr, &single, decimate ? nullptr : &slots);
  }
  return any && !p.f.empty();
}

// Aplica a operacao modal ao snapshot de partida (sempre a partir dele: o valor pode subir e descer sem acumular erro).
inline bool meshOpApply(const Editor::MeshOp& op, mesh_poly::PolyMesh& p, std::vector<std::uint8_t>* outSel) {
  p = op.start;
  switch (op.kind) {
    case kMeshOpExtrude: return std::fabs(op.amount) > 1e-6f && mesh_poly::extrudeRegion(p, op.faceSel, op.amount, outSel);
    case kMeshOpInset: return op.amount > 1e-6f && mesh_poly::insetRegion(p, op.faceSel, op.amount, 0.f, outSel);
    case kMeshOpBevel: return mesh_poly::bevelEdges(p, op.edges, op.amount, outSel);
    case kMeshOpLoopCut: return mesh_poly::loopCut(p, op.edges, std::clamp(op.amount, -1.f, 1.f)) > 0;
    default: return false;
  }
}

// Mostra o operador modal com o valor atual, sem criar passo de historico (quem confirma e o commit).
inline void meshOpPreview(Editor& ed) {
  auto& op = ed.meshOp;
  mesh_poly::PolyMesh p;
  const bool ok = meshOpApply(op, p, nullptr);
  polyShowMesh(ed, ed.meshRingOwner, ok ? p : op.start, true);
  char buf[256];
  std::snprintf(buf, sizeof buf, T("Mesh Editor: %s %s  (drag or type a value, click/Enter = apply, Esc/right-click = cancel)"),
                T(meshOpName(op.kind)), op.typed ? op.text.c_str() : std::to_string(op.amount).c_str());
  ed.statusLine = buf;
}

// Comeca um operador modal (E, I, Ctrl+B, Ctrl+R): parte do snapshot atual e mostra a previa.
inline bool meshOpBegin(Editor& ed, int kind) {
  if (ed.meshOp.kind) return false;
  const tool::Entity e = ed.selected;
  if (!meshPolyEnsure(ed, e)) return false;
  auto& op = ed.meshOp;
  op.start = ed.meshRing.cur();
  const auto sel = meshPolySel(ed, e);
  op.faceSel = sel.faces;
  op.edges.clear();
  if (kind == kMeshOpExtrude || kind == kMeshOpInset) {
    if (std::none_of(op.faceSel.begin(), op.faceSel.end(), [](std::uint8_t f) { return f != 0; })) {
      ed.statusLine = "Mesh Editor: select faces (Face mode) first.";
      return false;
    }
  } else {
    op.edges = kind == kMeshOpLoopCut ? (ed.meshMode == 1 ? sel.edges : decltype(sel.edges){}) : mesh_poly::edgesOfSel(op.start, sel, ed.meshMode);
    if (op.edges.empty()) {
      ed.statusLine = kind == kMeshOpLoopCut ? "Mesh Editor: select an edge (Edge mode) for the cut to go through." : "Mesh Editor: select edges to bevel.";
      return false;
    }
  }
  op.kind = kind;
  op.amount = kind == kMeshOpBevel ? kMeshBevelStart : 0.f;
  op.typed = false;
  op.text.clear();
  mesh_poly::PolyMesh probe;
  if (kind == kMeshOpLoopCut && !meshOpApply(op, probe, nullptr)) {   // anel sem nenhum quad: diz o que fazer em vez de abrir um operador que nao mexe em nada
    op.kind = 0;
    ed.statusLine = "Mesh Editor: Loop Cut needs quads next to the edge. Use Tris to Quads (Alt+J) first.";
    return false;
  }
  meshOpPreview(ed);
  return true;
}

// Um quadro do operador: `dx` = pixels que o mouse andou; `keys` = teclas digitadas (0-9 . - e '\b' apaga).
inline void meshOpUpdate(Editor& ed, float dx, const std::string& keys) {
  auto& op = ed.meshOp;
  if (!op.kind) return;
  for (const char c : keys) {
    if (c == '\b') { if (!op.text.empty()) op.text.pop_back(); }
    else if ((c >= '0' && c <= '9') || c == '.' || c == '-') op.text.push_back(c);
    op.typed = true;
  }
  if (op.typed) op.amount = op.text.empty() ? 0.f : static_cast<float>(std::atof(op.text.c_str()));
  else op.amount += dx * 0.01f;   // 100 px = 1 unidade da malha
  if (dx != 0.f || !keys.empty()) meshOpPreview(ed);
}

// Clique/Enter (confirm) ou Esc/botao direito (cancela e volta ao snapshot de partida).
inline bool meshOpEnd(Editor& ed, bool confirm) {
  auto& op = ed.meshOp;
  if (!op.kind) return false;
  const tool::Entity e = ed.meshRingOwner;
  mesh_poly::PolyMesh p;
  std::vector<std::uint8_t> out;
  const bool ok = confirm && meshOpApply(op, p, &out);   // extrude/inset/bevel com valor 0 = nada a fazer
  const int kind = op.kind;
  op.kind = 0;
  op.start = {};
  if (!ok) { polyShowRing(ed, e); ed.statusLine = confirm ? "Mesh Editor: nothing to apply." : "Mesh Editor: operation cancelled."; return false; }
  polyShowRing(ed, e);   // tira a previa antes de guardar a selecao
  meshPolyCommit(ed, e, std::move(p), out.empty() ? nullptr : &out);
  ed.statusLine = std::string("Mesh Editor: applied: ") + T(meshOpName(kind));
  return true;
}

// Ctrl+Z / Ctrl+Y no anel. true = tratou. Ao chegar na base (0) o anel se desfaz e o proximo desfazer usa o historico em arquivo.
inline bool meshPolyStep(Editor& ed, int dir) {
  if (ed.meshOp.kind || ed.meshRing.empty() || !(ed.meshRingOwner == ed.selected)) return false;
  if (dir < 0 && !ed.meshRing.canUndo()) { ed.meshRing.clear(); ed.polyLiveOn = false; return false; }
  if (dir > 0 && !ed.meshRing.canRedo()) return false;
  const mesh_poly::PolyRing::PoseStep step = ed.meshRing.poseStep(dir);   // Apply Transform: o objeto volta junto com a malha
  meshKeepSel(ed, ed.selected, [&] { if (dir < 0) ed.meshRing.undo(); else ed.meshRing.redo(); polyShowRing(ed, ed.selected); });
  if (auto* tr = step.has ? ed.scene.world().get<Transform>(ed.selected) : nullptr) {
    const auto& p = dir < 0 ? step.before : step.after;
    for (int i = 0; i < 3; ++i) { tr->rot[i] = p[static_cast<std::size_t>(i)]; tr->scale[i] = p[static_cast<std::size_t>(i) + 3]; }
  }
  return true;
}

// Desfazer (dir < 0) ou refazer (dir > 0): troca o modelo entre os arquivos do historico.
inline void meshStep(Editor& ed, int dir) {
  if (meshPolyStep(ed, dir)) return;   // Q-223: operacoes de modelagem desfazem pelo anel em memoria
  const tool::Entity e = ed.selected;
  auto it = ed.meshHist.find(e.index);
  if (it == ed.meshHist.end() || !ed.scene.world().alive(e)) return;
  auto& h = it->second;
  if (h.files.empty()) return;
  if (dir < 0) { if (h.at == 0) return; --h.at; }
  else { if (h.at + 1 >= h.files.size()) return; ++h.at; }
  meshKeepSel(ed, e, [&] { setMeshModel(ed, e, h.files[h.at]); });
}

// Comeca o arrasto do gizmo no objeto `e`. `mask` = vertices da selecao (ja convertida do modo atual). Nao grava nada.
inline bool meshGizmoBegin(Editor& ed, tool::Entity e, std::vector<std::uint8_t> mask, scene_view_model::Mode mode,
                           scene_view_model::Handle handle, scene_view_model::Pixel mouse0, const scene_view_model::Gizmo& g,
                           tool::Vec3 eye, bool localAxes) {
  ed.meshPreviewOn = false;   // a malha lida abaixo e a real, nao uma previa antiga
  auto* mr = ed.scene.world().alive(e) ? ed.scene.world().get<MeshRenderer>(e) : nullptr;
  const tool::Mesh* cur = mr ? ed.meshOf(*mr) : nullptr;
  if (!cur || cur->pos.empty()) return false;
  const tool::Vec3 piv = mesh_edit::computePivot(*cur, mask, static_cast<mesh_edit::PivotMode>(ed.meshPivotMode), ed.meshCursor3D);
  const tool::Mat4 world = ed.worldMat(e);
  if (!mesh_edit::gizmoBegin(ed.meshDrag, *cur, std::move(mask), piv, world, inverseAffine(world), mode, handle, mouse0, g, eye,
                             localAxes, ed.meshMirrorAxis))
    return false;
  ed.meshDragEntity = e;
  ed.meshPreviewFor = mr;
  return true;
}

// Um quadro do arrasto: atualiza a previa em memoria (sem arquivo, sem historico).
inline void meshGizmoUpdate(Editor& ed, const scene_view_model::DragFrame& f) {
  if (!ed.meshDrag.active) return;
  if (mesh_edit::gizmoUpdate(ed.meshDrag, f)) ed.meshPreviewOn = true;
}

// Fim do arrasto. commit = soltou o botao (grava UM passo se a malha mudou); senao descarta a previa. true se gravou.
inline bool meshGizmoEnd(Editor& ed, bool commit) {
  if (!ed.meshDrag.active) return false;
  ed.meshDrag.active = false;
  ed.meshPreviewOn = false;   // a partir daqui meshOf volta a malha real
  const bool had = commit && ed.meshDrag.changed;
  ed.meshPreviewFor = nullptr;
  if (!had) return false;     // clique sem mover ou cancelado: nenhum arquivo, nenhum passo de Undo
  mesh_edit::gizmoFinish(ed.meshDrag);
  if (!ed.meshRing.empty() && ed.meshRingOwner == ed.meshDragEntity) {   // Q-223: com o anel ativo o gizmo vira mais um snapshot
    const auto* mr = ed.scene.world().get<MeshRenderer>(ed.meshDragEntity);
    const tool::Mesh* cur = mr ? ed.meshOf(*mr) : nullptr;
    if (!cur) return false;
    auto p = ed.meshRing.cur();
    mesh_poly::movePoints(p, meshTopology(ed, *cur).owner, *cur, ed.meshDrag.preview);
    meshPolyCommit(ed, ed.meshDragEntity, std::move(p), nullptr);
    return true;
  }
  if (!meshEditEnsureBase(ed, ed.meshDragEntity)) return false;
  // Os quads da tela vao junto: sem isso a face que deixou de ser plana voltava do arquivo em triangulos.
  const auto* mr = ed.scene.world().get<MeshRenderer>(ed.meshDragEntity);
  const tool::Mesh* cur = mr ? ed.meshOf(*mr) : nullptr;
  const auto groups = cur ? mesh_poly::groupsOfTriFace(meshTopology(ed, *cur).triFace) : std::vector<std::uint32_t>{};
  bool saved = false;
  meshKeepSel(ed, ed.meshDragEntity, [&] { saved = meshEditCommit(ed, ed.meshDragEntity, ed.meshDrag.preview, groups.empty() ? nullptr : &groups); });
  return saved;
}

} // namespace editor
