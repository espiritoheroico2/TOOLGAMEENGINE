// Paineis de workspace: Hierarchy e editor de nos.
#include "editor_workspace_internal.hpp"
#include "hierarchy_pins_file.hpp"
#include "lock_state.hpp"

namespace {

// Janela Hierarchy em SpriteUI (hierarchy_panel.hpp). A moldura da janela (titulo, X e posicao) e a SpriteUI (framed::Chrome);
// a lista, a selecao e o arraste sao do painel. Os pedidos do painel sao aplicados aqui, na cena.
editor::sui::Box gHierarchyRect;   // area do conteudo, em pixels da janela

// Id do objeto para o modelo: geracao e indice juntos (um objeto apagado e recriado tem outro id).
editor::hierarchy_model::Id hierarchyKey(tool::Entity e) {
  return editor::hierarchy_model::MakeId(e.index, e.generation);
}

}  // namespace

tool::Entity hierarchyEntity(editor::hierarchy_model::Id id) {
  tool::Entity e{};
  e.index = editor::hierarchy_model::IndexOf(id);
  e.generation = editor::hierarchy_model::GenerationOf(id);
  return e;
}

namespace {

editor::hierarchy_model::Kind hierarchyKindOf(tool::World& w, tool::Entity e) {
  using K = editor::hierarchy_model::Kind;
  if (w.has<ed_::CameraComp>(e)) return K::Camera;
  if (w.has<ed_::GlobalLight>(e) || w.has<ed_::LightComp>(e) || w.has<ed_::LightWindowComp>(e)) return K::Light;
  if (w.has<ed_::AudioSource>(e)) return K::Audio;
  if (w.has<ed_::ParticleFxComp>(e)) return K::Particles;
  if (w.has<ed_::CanvasComp>(e)) return K::Canvas;
  return K::Object;
}

// Linhas dos elementos de um Canvas, na camada dele.
void appendElemRows(std::vector<editor::hierarchy_model::Item>& items, editor::hierarchy_model::Id canvas, const ed_::CanvasComp& cv, std::uint32_t layer) {
  const std::size_t first = items.size();
  editor::canvas_elems::AppendRows(items, canvas, cv);
  for (std::size_t i = first; i < items.size(); ++i) items[i].layer = layer;   // elemento de UI fica na aba do Canvas
}

// Canvas dono de uma linha de elemento de UI (pelo id de linha), ou entidade vazia se nao existe mais.
tool::Entity canvasOfRow(Editor& ed, editor::hierarchy_model::Id rowId) {
  tool::Entity found{};
  ed.scene.world().each<ed_::CanvasComp>([&](tool::Entity e, ed_::CanvasComp&) {
    if ((hierarchyKey(e) & editor::canvas_elems::kCanvasMask) == editor::canvas_elems::CanvasPartOfRow(rowId)) found = e;
  });
  return found;
}

int hierOrderOf(const tool::World& w, tool::Entity e) {
  const auto* ho = w.get<ed_::HierOrder>(e);
  return ho ? ho->order : static_cast<int>(e.index);
}

std::vector<tool::Entity> sortedEntities(tool::World& w) {
  std::vector<tool::Entity> out;
  out.reserve(std::as_const(w).liveCount());
  w.eachEntity([&](tool::Entity e) { out.push_back(e); });
  std::stable_sort(out.begin(), out.end(), [&](tool::Entity a, tool::Entity b) {
    const int oa = hierOrderOf(std::as_const(w), a), ob = hierOrderOf(std::as_const(w), b);
    return oa != ob ? oa < ob : a.index < b.index;
  });
  return out;
}

}  // namespace

void syncUiElemSelection(Editor& ed) {
  ed_::UiElemSel& s = ed.selectedUiElem;
  if (s.index < 0) return;
  tool::World& w = ed.scene.world();
  const ed_::CanvasComp* c = w.alive(s.canvas) ? w.get<ed_::CanvasComp>(s.canvas) : nullptr;
  if (!c || !(ed.selected == s.canvas) || s.index >= c->count) s = ed_::UiElemSel{};
}

editor::hierarchy_panel::Source hierarchySource(Editor& ed) {
  syncUiElemSelection(ed);
  tool::World& w = ed.scene.world();
  editor::hierarchy_panel::Source src;
  // Chave de mudanca: tudo o que entra nas linhas. As versoes vem do World em O(1) (epochOf/structuralEpoch). Para os
  // componentes que so decidem o icone (camera, luz, audio, particulas) usa a CONTAGEM: eles sao acessados de forma
  // mutavel todo quadro (a versao subiria sempre), mas so a presenca muda o tipo da linha. Canvas tambem e acessado de
  // forma mutavel todo quadro (animacao/estado da UI), entao entra um hash so do que vira linha: quantidade, tipo e nome de
  // cada elemento (sao poucos canvases). A traducao de "(unnamed)" entra pelo endereco do texto (troca de idioma).
  std::uint64_t canvasHash = 1469598103934665603ull;
  w.eachRead<ed_::CanvasComp>([&](tool::Entity ce, const ed_::CanvasComp& c) {   // leitura: nao sobe a versao
    const auto mix = [&](std::uint64_t v) { canvasHash = (canvasHash ^ v) * 1099511628211ull; };
    mix(hierarchyKey(ce)); mix(static_cast<std::uint64_t>(c.count));
    for (int i = 0; i < c.count && i < ed_::kMaxUi; ++i) {
      mix(static_cast<std::uint64_t>(c.items[i].kind));
      for (const char* p = c.items[i].name; *p; ++p) mix(static_cast<unsigned char>(*p));
      for (const char* p = c.items[i].parentId; *p; ++p) mix(static_cast<unsigned char>(*p));
    }
  });
  const std::array<std::uint64_t, 18> key{
      w.structuralEpoch(), w.epochOf<ed_::Parent>(), w.epochOf<ed_::Name>(), w.epochOf<ed_::Inactive>(),
      w.epochOf<ed_::Locked>(), canvasHash,
      static_cast<std::uint64_t>(std::as_const(w).count<ed_::CameraComp>()), static_cast<std::uint64_t>(std::as_const(w).count<ed_::GlobalLight>()),
      static_cast<std::uint64_t>(std::as_const(w).count<ed_::LightComp>()), static_cast<std::uint64_t>(std::as_const(w).count<ed_::AudioSource>()),
      static_cast<std::uint64_t>(std::as_const(w).count<ed_::ParticleFxComp>()), static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(T("(unnamed)"))),
      static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(&w)),   // cena trocada (outro World)
      static_cast<std::uint64_t>(std::as_const(w).count<ed_::MeshRenderer>()), static_cast<std::uint64_t>(std::as_const(w).count<ed_::ScriptComp>()),   // filtro "mesh" e "script"
      w.epochOf<ed_::SceneLayers>(), w.epochOf<ed_::SceneLayerComp>(), w.epochOf<ed_::HierOrder>()};
  static std::array<std::uint64_t, 18> lastKey{};
  static bool haveKey = false;
  static std::uint64_t lastLargeRebuildMs = 0;
  static editor::hierarchy_model::Id lastSelected = editor::hierarchy_model::NoId;
  src.selected = w.alive(ed.selected) ? hierarchyKey(ed.selected) : editor::hierarchy_model::NoId;
  if (ed.selectedUiElem.index >= 0 && w.alive(ed.selected)) src.selected = editor::canvas_elems::RowId(hierarchyKey(ed.selected), ed.selectedUiElem.index);
  src.playing = ed.playing;
  const ed_::SceneLayers* layers = editor::scene_layers::table(w);
  src.activeLayer = layers ? layers->active : editor::scene_layers::kAll;
  static std::string pinsOf;   // projeto e cena cujos presos ja foram lidos
  if (const std::string scene = ed.project.root.string() + "|" + ed.sceneInfo.name; scene != pinsOf) {
    pinsOf = scene;
    src.pins = editor::hierarchy_pins::load(ed.project.root, ed.sceneInfo.name);
    haveKey = false;   // manda a lista junto: os presos se resolvem nela
  }
  const bool same = haveKey && key == lastKey;
  if (same) { src.unchanged = true; return src; }   // nada mudou: o painel reusa a arvore (sem varrer a cena)
  // Cenas massivas (>512 entidades): limita rebuild da arvore SpriteUI a 4 Hz (evita picos de 200+ ms em spawns em massa).
  const std::uint64_t nowMs = SDL_GetTicks();
  if (haveKey && key[12] == lastKey[12] && src.selected == lastSelected &&
      std::as_const(w).liveCount() > 512 && (nowMs - lastLargeRebuildMs) < 250) {
    src.unchanged = true;
    return src;
  }
  lastKey = key; haveKey = true; lastLargeRebuildMs = nowMs; lastSelected = src.selected;
  if (layers) src.layers = layers->items;
  src.items.reserve(std::as_const(w).liveCount());
  for (tool::Entity e : sortedEntities(w)) {
    editor::hierarchy_model::Item item;
    item.id = hierarchyKey(e);
    const tool::Entity par = ed.parentOf(e);
    item.parent = w.alive(par) ? hierarchyKey(par) : editor::hierarchy_model::NoId;
    const auto* nm = std::as_const(w).get<ed_::Name>(e);   // leitura const: nao sobe a versao de Name (senao a chave mudaria sempre)
    item.label = nm ? std::string(nm->text) : std::string(T("(unnamed)"));
    item.kind = hierarchyKindOf(w, e);
    item.hidden = w.has<ed_::Inactive>(e);
    const editor::LockSource lock = editor::lockSource(w, e);
    item.locked = lock == editor::LockSource::Own;
    item.lockedByParent = lock == editor::LockSource::Parent;
    item.hasMesh = w.has<ed_::MeshRenderer>(e);
    item.hasScript = w.has<ed_::ScriptComp>(e);
    item.startCollapsed = w.has<ed_::WbTransient>(e) && !w.has<ed_::MeshRenderer>(e) && w.alive(par);   // grupos da cidade nascem recolhidos, raiz aberta (R72)
    item.protectedItem = ed.isEntityManager(e);
    const auto* layer = std::as_const(w).get<ed_::SceneLayerComp>(e);
    item.layer = layer ? layer->id : 0u;
    const std::uint32_t own = item.layer;
    src.items.push_back(std::move(item));
    if (const auto* cv = std::as_const(w).get<ed_::CanvasComp>(e)) appendElemRows(src.items, hierarchyKey(e), *cv, own);
  }
  return src;
}

namespace {

// Menu "+ Create": os objetos na ordem de editor::kCreateRegistry (10 = Particle, 11 = Particle (fire)).
static_assert(editor::hierarchy_panel::kCreateCount == 16, "a lista do menu + Create mudou: confira createFromHierarchyMenu");
void createFromHierarchyMenu(Editor& ed, int kind) {
  switch (kind) {
    case 0: ed.selected = ed.make("Empty"); break;
    case 1: ed.selected = ed.makeMesh("Cube", 0, 0, 0.5f, 0); break;
    case 2: ed.selected = ed.makeMesh("Sphere", 1, 0, 0.5f, 0); break;
    case 3: ed.selected = ed.makeMesh("Plane", 2, 0, 0, 0); break;
    case 4: ed.selected = ed.makeCamera(false); break;
    case 5: ed.selected = ed.makeCamera(true); break;
    case 6: ed.selected = ed.makeGlobalLight(); break;
    case 7: ed.selected = ed.makePointLight(); break;
    case 8: ed.selected = ed.makeAudio(""); break;
    case 9: ed.selected = ed.makeCanvas(); break;
    case 14: ed.selected = ed.makeCamera2D(); break;   // Camera 2D: ortografica, sem luz/sombra/SSAO/bloom (ver render)
    case 10: case 11: {   // "Particle" (fumaca) e "Particle (fire)": objeto com ParticleFxComp ja com o preset (grava Effects/*.json se faltar)
      ed.selected = editor::fxlib::makeParticleObject(ed, kind == 10 ? 0 : 1);
      break;
    }
    case 12: {   // "Indirect Light Probe": captura a cena e aplica luz indireta difusa na regiao (Light Prism)
      tool::Entity lp = ed.make("Indirect Light Probe");
      if (auto* t = ed.scene.world().get<ed_::Transform>(lp)) t->pos[1] = 2.f;
      ed.scene.world().add<ed_::LightProbeComp>(lp, ed_::LightProbeComp{});
      ed.selected = lp;
      break;
    }
    case 15: {
      ed.selected = ed.make("Light Window");
      if (auto* t = ed.scene.world().get<ed_::Transform>(ed.selected)) t->pos[1] = 1.5f;
      ed.scene.world().add<ed_::LightWindowComp>(ed.selected, ed_::LightWindowComp{});
      break;
    }
    case 13: ed.selected = ed.makeSprite("Sprite", 0, 0.5f, 0); break;   // "Sprite": objeto 2D com SpriteRenderer (escopo 6)
    default: break;
  }
}

// Pedido da Hierarchy sobre uma linha de elemento de UI (selecionar, renomear, duplicar, mover, apagar). Cada
// mudanca na lista vira um passo de desfazer (a cena inteira e fotografada, como nas outras edicoes).
void applyUiElemRequest(Editor& ed, const editor::hierarchy_panel::Action& a) {
  using A = editor::hierarchy_panel::Act;
  namespace ce = editor::canvas_elems;
  tool::World& w = ed.scene.world();
  const tool::Entity canvas = canvasOfRow(ed, a.id);
  ed_::CanvasComp* cv = w.alive(canvas) ? w.get<ed_::CanvasComp>(canvas) : nullptr;
  const int i = ce::IndexOfRow(a.id);
  if (!cv || !ce::ValidIndex(*cv, i)) return;
  if (a.act == A::Select) {
    ed.selected = canvas;
    ed.selectedUiElem = ed_::UiElemSel{canvas, i};
    return;
  }
  if (editor::isLocked(w, canvas)) { ed.statusLine = T("Canvas is locked: unlock it before editing its elements."); return; }
  int sel = ed.selectedUiElem.index >= 0 && ed.selectedUiElem.canvas == canvas ? ed.selectedUiElem.index : ce::kNone;
  ed.undoTick(true);
  switch (a.act) {
    case A::Rename: (void)ce::Rename(*cv, i, a.text); break;
    case A::Duplicate: if (ce::Duplicate(*cv, i, sel) == ce::kNone) ed.statusLine = T("Canvas is full."); break;
    case A::MoveUp: (void)ce::Move(*cv, i, -1, sel); break;
    case A::MoveDown: (void)ce::Move(*cv, i, 1, sel); break;
    case A::Delete: (void)ce::Delete(*cv, i, sel); break;
    case A::Reparent:
      if (editor::hierarchy_model::IsElemId(a.parent) && canvasOfRow(ed, a.parent) == canvas) {
        (void)ce::SetParent(*cv, i, ce::IndexOfRow(a.parent));
      }
      break;
    case A::Detach: (void)ce::SetParent(*cv, i, ce::kNone); break;
    default: break;
  }
  ed.undoTick(false);
  ed.selected = canvas;
  ed.selectedUiElem = sel >= 0 ? ed_::UiElemSel{canvas, sel} : ed_::UiElemSel{};
}

// Resolve o Canvas alvo para criar um elemento de UI sem selecao previa: selecionado -> primeiro Canvas livre -> novo Canvas.
tool::Entity resolveOrCreateCanvas(Editor& ed, bool& created) {
  created = false;
  tool::World& w = ed.scene.world();
  if (w.alive(ed.selected) && w.get<ed_::CanvasComp>(ed.selected) && !editor::isLocked(w, ed.selected)) return ed.selected;
  tool::Entity found{};
  w.each<ed_::CanvasComp>([&](tool::Entity e, ed_::CanvasComp&) {
    if (!w.alive(found) && w.alive(e) && !editor::isLocked(w, e)) found = e;
  });
  if (w.alive(found)) return found;
  created = true;
  return ed.makeCanvas();
}

// "Add element" (menu do Canvas, Window ou Create): cria o elemento do tipo pedido e o seleciona.
void addUiElemFromHierarchy(Editor& ed, editor::hierarchy_model::Id id, int kind) {
  tool::World& w = ed.scene.world();
  const bool fromElem = editor::hierarchy_model::IsElemId(id);
  const int parentIdx = fromElem ? editor::canvas_elems::IndexOfRow(id) : editor::canvas_elems::kNone;
  const tool::Entity explicitCanvas = fromElem ? canvasOfRow(ed, id) : (id != editor::hierarchy_model::NoId ? hierarchyEntity(id) : tool::Entity{});
  if (id != editor::hierarchy_model::NoId && editor::isLocked(w, explicitCanvas)) {
    ed.statusLine = T("Canvas is locked: unlock it before editing its elements.");
    return;
  }
  int sel = ed_::UiElemSel{}.index;
  ed.undoTick(true);
  bool created = false;
  const tool::Entity canvas = id != editor::hierarchy_model::NoId ? explicitCanvas : resolveOrCreateCanvas(ed, created);
  (void)created;
  ed_::CanvasComp* cv = w.alive(canvas) ? w.get<ed_::CanvasComp>(canvas) : nullptr;
  const int index = cv ? editor::canvas_elems::Add(*cv, kind, sel, parentIdx) : editor::canvas_elems::kNone;
  ed.undoTick(false);
  if (!cv) { ed.statusLine = T("Select a Canvas first."); return; }
  if (index < 0) { ed.statusLine = T("Canvas is full."); return; }
  ed.selected = canvas;
  ed.selectedUiElem = ed_::UiElemSel{canvas, index};
}

void applyOrganize(Editor& ed) {
  std::string err;
  ed.undoTick(true);
  const int moved = ed.organizeObjects(err);
  ed.undoTick(false);
  ed.requestViews();
  if (!err.empty()) err.insert(0, "TOOL-E015: ");
  ed.statusLine = err.empty() ? F(T("Organized: %d objects received a layer."), moved) : err;
}

// "Layer N" com o primeiro N livre.
void createNumberedLayer(Editor& ed, std::string& err) {
  namespace sl = editor::scene_layers;
  tool::World& w = ed.scene.world();
  int n = 1;
  for (std::uint32_t id = 0; sl::resolve(w, "Layer " + std::to_string(n), id); ++n) {}
  (void)sl::create(w, ed.ensureEntityManager(), "Layer " + std::to_string(n), err);
}

// Pedidos da barra de camadas. false: o pedido nao e de camada. Cada mudanca e um passo de desfazer.
bool applyLayerRequest(Editor& ed, const editor::hierarchy_panel::Action& a) {
  using A = editor::hierarchy_panel::Act;
  namespace sl = editor::scene_layers;
  tool::World& w = ed.scene.world();
  const std::uint32_t layer = static_cast<std::uint32_t>(a.act == A::SetLayer || a.act == A::ShowLayer ? a.parent : a.id);
  if (a.act == A::ShowLayer) { sl::setActive(w, layer); ed.requestViews(); return true; }   // nao vai para o arquivo nem para o desfazer
  if (a.act == A::Organize) { applyOrganize(ed); return true; }
  if (a.act != A::SetLayer && a.act != A::AddLayer && a.act != A::RenameLayer && a.act != A::DeleteLayer) return false;
  const tool::Entity e = a.act == A::SetLayer ? hierarchyEntity(a.id) : tool::Entity{};
  if (a.act == A::SetLayer && (!w.alive(e) || editor::isLocked(w, e))) {
    ed.statusLine = T("Object is locked: unlock it (padlock) before moving it in the tree.");
    return true;
  }
  std::string err;
  ed.undoTick(true);
  if (a.act == A::SetLayer) {
    std::vector<tool::Entity> sub;
    ed.collectSubtree(e, sub);   // os filhos vao junto
    for (const tool::Entity t : sub) if (!sl::assign(w, t, layer, err)) break;
  } else if (a.act == A::RenameLayer) {
    (void)sl::rename(w, layer, a.text, err);
  } else if (a.act == A::DeleteLayer) {
    (void)sl::remove(w, layer, err);
  } else if (a.kind == 1) {
    for (const char* name : {"Environment", "Characters", "Efx", "Hud"})
      if (std::uint32_t id = 0; !sl::resolve(w, name, id)) (void)sl::create(w, ed.ensureEntityManager(), name, err);
  } else {
    createNumberedLayer(ed, err);
  }
  ed.undoTick(false);
  ed.requestViews();   // o destaque de camada na Scene depende disto
  if (!err.empty()) { err.insert(0, "TOOL-E015: "); ed.statusLine = err; }
  return true;
}

void applyReorder(Editor& ed, const editor::hierarchy_panel::Action& a) {
  tool::World& w = ed.scene.world();
  const tool::Entity child = hierarchyEntity(a.id), target = hierarchyEntity(a.parent);
  if (!w.alive(child) || !w.alive(target) || child == target) return;
  const bool firstChild = a.kind == 3;
  const tool::Entity newParent = firstChild ? target : ed.parentOf(target);
  if (editor::isLocked(w, child) || (w.alive(newParent) && editor::isLocked(w, newParent))) {
    ed.statusLine = T("Object is locked: unlock it (padlock) before moving it in the tree.");
    return;
  }
  for (tool::Entity up = newParent; w.alive(up); up = ed.parentOf(up)) if (up == child) return;
  ed.undoTick(true);
  if (!(ed.parentOf(child) == newParent)) ed.setParent(child, newParent, true);
  std::vector<tool::Entity> sibs;
  for (tool::Entity e : sortedEntities(w)) {
    if (e != child && ed.parentOf(e) == newParent) sibs.push_back(e);
  }
  auto pos = sibs.end();
  if (firstChild) pos = sibs.begin();
  else if (auto it = std::find(sibs.begin(), sibs.end(), target); it != sibs.end()) pos = a.kind == 2 ? it + 1 : it;
  sibs.insert(pos, child);
  for (int idx = 0; idx < static_cast<int>(sibs.size()); ++idx) {
    if (auto* ho = w.get<ed_::HierOrder>(sibs[static_cast<std::size_t>(idx)])) ho->order = idx;
    else w.add<ed_::HierOrder>(sibs[static_cast<std::size_t>(idx)], ed_::HierOrder{idx});
  }
  ed.undoTick(false);
}

}  // namespace

void applyHierarchyRequests(Editor& ed, const editor::hierarchy_panel::Requests& reqs) {
  using A = editor::hierarchy_panel::Act;
  tool::World& w = ed.scene.world();
  for (const editor::hierarchy_panel::Action& a : reqs) {
    if (applyLayerRequest(ed, a)) continue;
    if (a.act == A::AddElem) { addUiElemFromHierarchy(ed, a.id, a.kind); continue; }
    if (editor::hierarchy_model::IsElemId(a.id)) { applyUiElemRequest(ed, a); continue; }
    if (a.act == A::MoveUp || a.act == A::MoveDown) continue;   // so valem para elementos de UI
    const tool::Entity e = hierarchyEntity(a.id);
    const bool alive = w.alive(e);
    const bool locked = alive && editor::isLocked(w, e);
    switch (a.act) {
      case A::Select: ed.selected = alive ? e : tool::Entity{}; ed.selectedUiElem = ed_::UiElemSel{}; break;
      case A::Activate: if (alive) ed.focusOn(e); break;
      case A::Reparent: {
        const tool::Entity parent = hierarchyEntity(a.parent);
        if (!alive || !w.alive(parent)) break;
        if (locked || editor::isLocked(w, parent)) ed.statusLine = T("Object is locked: unlock it (padlock) before moving it in the tree.");
        else ed.setParent(e, parent, true);
        break;
      }
      case A::Detach:
        if (!alive) break;
        if (locked) ed.statusLine = T("Object is locked: unlock it (padlock) before moving it in the tree.");
        else ed.setParent(e, tool::Entity{}, true);
        break;
      case A::Reorder: applyReorder(ed, a); break;
      case A::ToggleHidden:
        if (!alive) break;
        ed.setHiddenTree(e, !w.has<ed_::Inactive>(e));
        break;
      case A::ToggleLocked:
        if (!alive) break;
        if (w.has<ed_::Locked>(e)) w.remove<ed_::Locked>(e);
        else w.add<ed_::Locked>(e, ed_::Locked{});
        break;
      case A::Rename:
        if (alive && !a.text.empty()) if (auto* nm = w.get<ed_::Name>(e)) ed_::ser::copyStr(nm->text, sizeof nm->text, a.text.c_str());
        break;
      case A::Duplicate:
        if (!alive) break;
        if (ed.isEntityManager(e)) ed.statusLine = T("The Entity Manager is required in every scene and cannot be deleted.");
        else ed.selected = ed.duplicate(e);
        break;
      case A::Delete:
        if (!alive) break;
        if (ed.isEntityManager(e)) ed.statusLine = T("The Entity Manager is required in every scene and cannot be deleted.");
        else if (locked) ed.statusLine = T("Object is locked: unlock it (padlock) before deleting.");
        else ed.destroy(e);
        break;
      case A::SavePins:
        if (!editor::hierarchy_pins::save(ed.project.root, ed.sceneInfo.name, a.pins)) ed.statusLine = T("Could not save the pinned objects of the Hierarchy.");
        break;
      case A::Create: createFromHierarchyMenu(ed, a.kind); break;
      case A::EditIndividual:   // "Edit individual": isola o objeto (so ele e os filhos na Scene) e abre a janela Node
        if (!alive) break;
        ed.isolatedRoot = e;
        ed.selected = e;
        ed.selectedUiElem = ed_::UiElemSel{};
        ed.showNode = true;
        break;
      default: break;
    }
  }
}

editor::nodeui::Source nodeSource(Editor& ed) {
  namespace nm = editor::node_model;
  editor::nodeui::Source src;
  tool::World& w = ed.scene.world();
  src.selected = w.alive(ed.selected) ? hierarchyKey(ed.selected) : editor::hierarchy_model::NoId;
  if (!w.alive(ed.isolatedRoot)) return src;
  std::vector<nm::Link<tool::Entity>> all;
  w.eachEntity([&](tool::Entity e) {
    nm::Link<tool::Entity> l;
    l.id = e;
    const tool::Entity par = ed.parentOf(e);
    if (w.alive(par)) l.parent = par;
    all.push_back(l);
  });
  src.isolated = true;
  const auto* rootName = w.get<ed_::Name>(ed.isolatedRoot);
  src.title = rootName ? std::string(rootName->text) : std::string(T("(unnamed)"));
  for (const nm::Row<tool::Entity>& r : nm::CollectSubtree(ed.isolatedRoot, all)) {
    const auto* nme = w.get<ed_::Name>(r.id);
    src.rows.push_back({hierarchyKey(r.id), nme ? std::string(nme->text) : std::string(T("(unnamed)")), r.depth});
  }
  return src;
}
