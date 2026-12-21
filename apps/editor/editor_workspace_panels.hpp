// Orquestracao dos paineis de workspace do editor (Hierarchy, Node, Scenes, Editor info, Assets, Inspector,
// molduras SpriteUI, Console e Profiler). Extraido de apps/editor/main.cpp (SRP).
#pragma once

#include "assets_panel.hpp"
#include "assets_sprite_panel.hpp"
#include "canvas_elems_model.hpp"
#include "confirm_modal.hpp"
#include "console_panel.hpp"
#include "editor_info_panel.hpp"
#include "editor_state.hpp"
#include "extra_ui.hpp"
#include "framed_window.hpp"
#include "fx.hpp"
#include "fx_particles.hpp"
#include "help_panel.hpp"
#include "hierarchy_panel.hpp"
#include "i18n.hpp"
#include "image_io.hpp"
#include "inspector_panel.hpp"
#include "material_asset.hpp"
#include "material_preview.hpp"
#include "node_panel.hpp"
#include "profiler_model.hpp"
#include "scenes_ops.hpp"
#include "scenes_panel.hpp"
#include "script_check.hpp"
#include "script_window.hpp"
#include "statusbar_panel.hpp"
#include "theme_colors.hpp"
#include "ui_style.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

extern editor::script_window::Panel* gScriptPanel;
extern editor::modal::ConfirmModal* gModal;

namespace {

using editor::Editor;
using editor::T;
using editor::F;
using editor::W;
namespace ed_ = editor;

// Lista (caminhos relativos ao projeto) os assets de um tipo, para os menus de escolha do Inspector.
// UMA varredura recursiva serve todos os tipos, e so roda quando a pasta de Assets ou ed_::assetsRevision() muda
// (ProjectWatch em main.cpp sobe a revisao quando um arquivo e criado/apagado/renomeado). Sem relogio: a reconferencia
// "a cada 2 s" varria o disco uma vez por tipo dentro do Inspector e dava um quadro de ~200 ms a cada 2 s.
std::vector<std::string> assetsOfKind(const Editor& ed, ed_::AssetKind kind) {
  struct Cache { unsigned rev = ~0u; std::string root; std::vector<std::string> lists[8]; };
  static Cache c;
  const std::string root = ed.project.assetsDir().string();
  const size_t slot = static_cast<size_t>(kind) < 8 ? static_cast<size_t>(kind) : 7;
  if (c.rev == ed_::assetsRevision() && c.root == root) return c.lists[slot];
  c.rev = ed_::assetsRevision(); c.root = root;
  for (auto& l : c.lists) l.clear();
  std::error_code ec;
  if (!std::filesystem::exists(ed.project.assetsDir(), ec)) return c.lists[slot];
  for (auto& e : std::filesystem::recursive_directory_iterator(ed.project.assetsDir(), std::filesystem::directory_options::skip_permission_denied, ec)) {
    if (!e.is_regular_file(ec)) continue;
    const size_t k = static_cast<size_t>(ed_::kindOf(e.path(), false));
    auto& l = c.lists[k < 8 ? k : 7];
    if (l.size() < 500) l.push_back(ed.project.relative(e.path()));
  }
  for (auto& l : c.lists) std::sort(l.begin(), l.end());
  return c.lists[slot];
}

// Lista (sem extensao) os materiais de <projeto>/Materials em cache.
// A varredura do disco so roda quando o projeto, assetsRevision() (vigia de arquivos) ou materials.serial() mudam.
std::vector<std::string> cachedMaterialNames(const Editor& ed) {
  struct Cache { unsigned rev = ~0u; std::uint64_t matSerial = ~0ull; std::string root; std::vector<std::string> list; };
  static Cache c;
  const std::string root = ed.project.root.string();
  if (c.rev == ed_::assetsRevision() && c.matSerial == ed.materials.serial() && c.root == root) return c.list;
  c.rev = ed_::assetsRevision();
  c.matSerial = ed.materials.serial();
  c.root = root;
  c.list = editor::material_asset::listNames(root);
  return c.list;
}

// Script do objeto: caminho, abrir/editar o texto, salvar.
using editor::ScriptIssue;
using editor::checkScriptSource;
using editor::issueSummary;

// Janela Hierarchy em SpriteUI (hierarchy_panel.hpp). A moldura da janela (titulo, X e posicao) e a SpriteUI (framed::Chrome);
// a lista, a selecao e o arraste sao do painel. Os pedidos do painel sao aplicados aqui, na cena.
editor::sui::Box gHierarchyRect;   // area do conteudo, em pixels da janela

// Id do objeto para o modelo: geracao e indice juntos (um objeto apagado e recriado tem outro id).
editor::hierarchy_model::Id hierarchyKey(tool::Entity e) {
  return (static_cast<editor::hierarchy_model::Id>(e.generation) << 32) | e.index;
}
tool::Entity hierarchyEntity(editor::hierarchy_model::Id id) {
  tool::Entity e{};
  e.index = static_cast<decltype(e.index)>(id & 0xFFFFFFFFu);
  e.generation = static_cast<decltype(e.generation)>(id >> 32);
  return e;
}

editor::hierarchy_model::Kind hierarchyKindOf(tool::World& w, tool::Entity e) {
  using K = editor::hierarchy_model::Kind;
  if (w.has<ed_::CameraComp>(e)) return K::Camera;
  if (w.has<ed_::GlobalLight>(e) || w.has<ed_::LightComp>(e) || w.has<ed_::LightWindowComp>(e)) return K::Light;
  if (w.has<ed_::AudioSource>(e)) return K::Audio;
  if (w.has<ed_::ParticleFxComp>(e)) return K::Particles;
  if (w.has<ed_::CanvasComp>(e)) return K::Canvas;
  return K::Object;
}

// Canvas dono de uma linha de elemento de UI (pelo id de linha), ou entidade vazia se nao existe mais.
tool::Entity canvasOfRow(Editor& ed, editor::hierarchy_model::Id rowId) {
  tool::Entity found{};
  ed.scene.world().each<ed_::CanvasComp>([&](tool::Entity e, ed_::CanvasComp&) {
    if ((hierarchyKey(e) & editor::canvas_elems::kCanvasMask) == editor::canvas_elems::CanvasPartOfRow(rowId)) found = e;
  });
  return found;
}

// Mantem a selecao de elemento de UI coerente: o canvas precisa estar vivo, ser o objeto selecionado e ter o indice.
// Selecionar outro objeto (em qualquer janela), apagar o canvas ou desfazer limpa a selecao do elemento.
void syncUiElemSelection(Editor& ed) {
  ed_::UiElemSel& s = ed.selectedUiElem;
  if (s.index < 0) return;
  tool::World& w = ed.scene.world();
  const ed_::CanvasComp* c = w.alive(s.canvas) ? w.get<ed_::CanvasComp>(s.canvas) : nullptr;
  if (!c || !(ed.selected == s.canvas) || s.index >= c->count) s = ed_::UiElemSel{};
}

// Lista de objetos do quadro (pai, nome, tipo, ocultar e travar) e a selecao do Editor.
// Cada Canvas ganha, logo depois dele, as linhas de acesso dos seus elementos de UI (nao sao objetos da cena).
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
    }
  });
  const std::array<std::uint64_t, 13> key{
      w.structuralEpoch(), w.epochOf<ed_::Parent>(), w.epochOf<ed_::Name>(), w.epochOf<ed_::Inactive>(),
      w.epochOf<ed_::Locked>(), canvasHash,
      static_cast<std::uint64_t>(std::as_const(w).count<ed_::CameraComp>()), static_cast<std::uint64_t>(std::as_const(w).count<ed_::GlobalLight>()),
      static_cast<std::uint64_t>(std::as_const(w).count<ed_::LightComp>()), static_cast<std::uint64_t>(std::as_const(w).count<ed_::AudioSource>()),
      static_cast<std::uint64_t>(std::as_const(w).count<ed_::ParticleFxComp>()), static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(T("(unnamed)"))),
      static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(&w))};   // cena trocada (outro World)
  static std::array<std::uint64_t, 13> lastKey{};
  static bool haveKey = false;
  static std::uint64_t lastLargeRebuildMs = 0;
  static editor::hierarchy_model::Id lastSelected = editor::hierarchy_model::NoId;
  src.selected = w.alive(ed.selected) ? hierarchyKey(ed.selected) : editor::hierarchy_model::NoId;
  if (ed.selectedUiElem.index >= 0 && w.alive(ed.selected)) src.selected = editor::canvas_elems::RowId(hierarchyKey(ed.selected), ed.selectedUiElem.index);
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
  src.items.reserve(std::as_const(w).liveCount());
  w.eachEntity([&](tool::Entity e) {
    editor::hierarchy_model::Item item;
    item.id = hierarchyKey(e);
    const tool::Entity par = ed.parentOf(e);
    item.parent = w.alive(par) ? hierarchyKey(par) : editor::hierarchy_model::NoId;
    const auto* nm = std::as_const(w).get<ed_::Name>(e);   // leitura const: nao sobe a versao de Name (senao a chave mudaria sempre)
    item.label = nm ? std::string(nm->text) : std::string(T("(unnamed)"));
    item.kind = hierarchyKindOf(w, e);
    item.hidden = w.has<ed_::Inactive>(e);
    item.locked = w.has<ed_::Locked>(e);
    item.startCollapsed = w.has<ed_::WbTransient>(e) && !w.has<ed_::MeshRenderer>(e) && w.alive(par);   // grupos da cidade nascem recolhidos, raiz aberta (R72)
    src.items.push_back(std::move(item));
    if (const auto* cv = std::as_const(w).get<ed_::CanvasComp>(e)) editor::canvas_elems::AppendRows(src.items, hierarchyKey(e), *cv);
  });
  return src;
}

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
  if (w.has<ed_::Locked>(canvas)) { ed.statusLine = T("Canvas is locked: unlock it before editing its elements."); return; }
  int sel = ed.selectedUiElem.index >= 0 && ed.selectedUiElem.canvas == canvas ? ed.selectedUiElem.index : ce::kNone;
  ed.undoTick(true);
  switch (a.act) {
    case A::Rename: (void)ce::Rename(*cv, i, a.text); break;
    case A::Duplicate: if (ce::Duplicate(*cv, i, sel) == ce::kNone) ed.statusLine = T("Canvas is full."); break;
    case A::MoveUp: (void)ce::Move(*cv, i, -1, sel); break;
    case A::MoveDown: (void)ce::Move(*cv, i, 1, sel); break;
    case A::Delete: (void)ce::Delete(*cv, i, sel); break;
    default: break;
  }
  ed.undoTick(false);
  ed.selected = canvas;
  ed.selectedUiElem = sel >= 0 ? ed_::UiElemSel{canvas, sel} : ed_::UiElemSel{};
}

// "Add element" (menu do Canvas ou Create): cria o elemento do tipo pedido, com os valores iniciais do tipo, e o seleciona.
// id vazio = o canvas selecionado.
void addUiElemFromHierarchy(Editor& ed, editor::hierarchy_model::Id id, int kind) {
  tool::World& w = ed.scene.world();
  const tool::Entity canvas = id != editor::hierarchy_model::NoId ? hierarchyEntity(id) : ed.selected;
  ed_::CanvasComp* cv = w.alive(canvas) ? w.get<ed_::CanvasComp>(canvas) : nullptr;
  if (!cv) { ed.statusLine = T("Select a Canvas first."); return; }
  if (w.has<ed_::Locked>(canvas)) { ed.statusLine = T("Canvas is locked: unlock it before editing its elements."); return; }
  int sel = ed_::UiElemSel{}.index;
  ed.undoTick(true);
  const int index = editor::canvas_elems::Add(*cv, kind, sel);
  ed.undoTick(false);
  if (index < 0) { ed.statusLine = T("Canvas is full."); return; }
  ed.selected = canvas;
  ed.selectedUiElem = ed_::UiElemSel{canvas, index};
}

void applyHierarchyRequests(Editor& ed, const editor::hierarchy_panel::Requests& reqs) {
  using A = editor::hierarchy_panel::Act;
  tool::World& w = ed.scene.world();
  for (const editor::hierarchy_panel::Action& a : reqs) {
    if (a.act == A::AddElem) { addUiElemFromHierarchy(ed, a.id, a.kind); continue; }
    if (editor::hierarchy_model::IsElemId(a.id)) { applyUiElemRequest(ed, a); continue; }
    if (a.act == A::MoveUp || a.act == A::MoveDown) continue;   // so valem para elementos de UI
    const tool::Entity e = hierarchyEntity(a.id);
    const bool alive = w.alive(e);
    const bool locked = alive && w.has<ed_::Locked>(e);
    switch (a.act) {
      case A::Select: ed.selected = alive ? e : tool::Entity{}; ed.selectedUiElem = ed_::UiElemSel{}; break;
      case A::Activate: if (alive) ed.focusOn(e); break;
      case A::Reparent: {
        const tool::Entity parent = hierarchyEntity(a.parent);
        if (alive && w.alive(parent) && !locked) ed.setParent(e, parent, true);
        break;
      }
      case A::Detach: if (alive && !locked) ed.setParent(e, tool::Entity{}, true); break;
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
      case A::Duplicate: if (alive) ed.selected = ed.duplicate(e); break;
      case A::Delete:
        if (!alive) break;
        if (locked) ed.statusLine = T("Object is locked: unlock it (padlock) before deleting.");
        else ed.destroy(e);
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

// Dados da janela Node neste quadro: o isolado e os filhos dele (recursivo, pelo Parent), na ordem da cena.
editor::nodeui::Source nodeSource(Editor& ed) {
  namespace nm = editor::node_model;
  editor::nodeui::Source src;
  tool::World& w = ed.scene.world();
  src.selected = w.alive(ed.selected) ? hierarchyKey(ed.selected) : 0;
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


// --- Inspetor --------------------------------------------------------------------------------------------------
// Componentes do objeto (nome, Transform, Mesh Renderer, Light, Global Light, Camera, Audio Source) em SpriteUI
// (inspector_panel.hpp). Logo abaixo seguem, no mesmo painel, as secoes de fisica, voxel, UI,
// particulas, recursos, script, tags) e o rodape, todos em SpriteUI.
// --- janela Scenes (SpriteUI) -------------------------------------------------------------------------------
// Copia o estado do Editor para o modelo da janela antes de cada quadro (lista, cena atual, assets, candidato).
void syncScenesPanel(Editor& ed, editor::scenesui::Panel& panel) {
  namespace SM = editor::scenes_model;
  SM::Model& m = panel.model();
  // A lista acompanha a pasta de cenas: reconfere so quando os assets mudam (vigia de arquivos, inclusive fora do editor).
  static unsigned scenesRev = ~0u;
  const bool recheck = ed.sceneList.empty() || scenesRev != ed_::assetsRevision();
  if (recheck) {
    scenesRev = ed_::assetsRevision();
    ed.refreshScenes();
  }
  // Config por cena (engrenagem): pasta do projeto e a config guardada na cena aberta (relativa ao projeto ou absoluta).
  panel.view().setProjectDir(ed.project.root.string());
  panel.view().setScenePreset(ed.sceneInfo.name, ed.sceneInfo.presetPath);
  m.scenes = ed.sceneList;
  m.current = ed.sceneInfo.name;
  const bool assetsChanged = m.assets != ed.sceneInfo.assets || m.assetMissing.size() != ed.sceneInfo.assets.size();
  m.assets = ed.sceneInfo.assets;
  if (std::find(m.scenes.begin(), m.scenes.end(), m.selected) == m.scenes.end()) m.selected = m.current;
  // Acesso a disco (resolve canonicaliza o caminho, ~1 ms por asset): junto com a lista, nunca a cada quadro.
  if (recheck || assetsChanged) {
    m.assetMissing.clear();
    for (const std::string& a : m.assets) {
      std::error_code ec;
      m.assetMissing.push_back(!std::filesystem::exists(ed.project.resolve(a), ec));
    }
  }
  m.assignCandidate.clear();
  const std::string& sel = ed_::ui().selected;   // asset escolhido na janela Assets
  if (!sel.empty()) {
    const ed_::AssetKind k = ed_::kindOf(sel, false);
    if (k == ed_::AssetKind::Model || k == ed_::AssetKind::Audio) m.assignCandidate = sel;
  }
}

// Confirmar criar ou renomear, com as regras da janela Scenes.
void confirmScene(Editor& ed, editor::scenes_model::Model& m) {
  namespace SM = editor::scenes_model;
  if (m.mode == SM::NameMode::New) {
    if (ed.newScene(m.name)) {   // cria o arquivo na pasta Scenes, abre a cena nova e seleciona na lista
      ed.refreshScenes();
      m.selected = m.name;
      SM::FinishName(m);
    } else {
      m.status = ed.statusLine;
      m.nameFocus = true;
    }
    return;
  }
  if (m.mode == SM::NameMode::Rename) {
    const bool cur = m.selected == ed.sceneInfo.name;
    if (cur) ed.saveScene();   // a cena aberta e salva antes de trocar o nome do arquivo
    std::string err;
    if (!editor::scenes_ops::RenameSceneFile(ed.project, m.selected, m.name, err)) {
      m.status = err;
      m.nameFocus = true;
      return;
    }
    if (cur) ed.sceneInfo.name = m.name;
    ed.refreshScenes();
    m.selected = m.name;
    SM::FinishName(m);
    ed.statusLine = "Scene renamed: " + m.selected;
  }
}

// Aplica as acoes que a janela Scenes reportou neste quadro ao Editor.
// Acoes da janela Editor info: Save copia o rascunho para o projeto e grava project.json; Close fecha a janela.
void applyEditorInfoActions(Editor& ed, editor::infoui::Panel& panel, const std::vector<editor::infoui::View::Action>& acts) {
  using A = editor::infoui::View::Action;
  for (A a : acts) {
    if (a == A::Save) {
      panel.model().applyTo(ed.projSettings);
      const bool ok = ed.projSettings.save(ed.project);
      panel.model().setSaveResult(ok, ok ? std::string(T("Saved.")) : std::string(T("Could not save project.json.")));
    } else if (a == A::Close) {
      ed.showEditorInfo = false;
    }
  }
}

void applyScenesActions(Editor& ed, editor::scenesui::Panel& panel, const std::vector<editor::scenesui::View::Action>& acts) {
  using A = editor::scenesui::View::Action;
  namespace SM = editor::scenes_model;
  SM::Model& m = panel.model();
  for (A a : acts) {
    switch (a) {
      case A::Save: ed.saveScene(); break;
      case A::Reload: ed.refreshScenes(); break;
      case A::Open: ed.openScene(m.selected); break;
      case A::Delete: {
        std::string err;
        if (m.selected == ed.sceneInfo.name) err = "Cannot delete the open scene";
        else editor::scenes_ops::DeleteSceneFile(ed.project, m.selected, err);
        ed.refreshScenes();
        m.status = err;   // vazio quando apagou
        m.selected = ed.sceneInfo.name;
        SM::FinishName(m);
        break;
      }
      case A::Confirm: confirmScene(ed, m); break;
      case A::Assign: ed.assignAsset(m.assignCandidate); break;
      case A::RemoveAsset: {
        const std::size_t i = panel.view().removedIndex();
        if (i < ed.sceneInfo.assets.size()) ed.sceneInfo.assets.erase(ed.sceneInfo.assets.begin() + static_cast<std::ptrdiff_t>(i));
        break;
      }
      case A::ScenePreset:   // engrenagem: grava a config escolhida na cena (relativa ao projeto se estiver em Configs)
        ed.setScenePreset(panel.view().presetScene(), panel.view().presetChoice());
        ed.refreshScenes();
        break;
      case A::Help: editor::openHelp("scenes"); break;
      case A::Close:
        ed.showScenes = false;
        SM::FinishName(m);
        break;
      default: break;
    }
  }
}

// --- janela Assets (SpriteUI) -------------------------------------------------------------------------------------
// Lista a pasta atual (so quando muda a pasta, a revisao dos assets ou a cada 2 s) e passa a selecao e a pasta para
// as outras partes do editor: a janela Scenes oferece Assign para o item selecionado; as importacoes usam a pasta.
// Cache das miniaturas de material da janela Assets (material_preview.hpp). A textura do material (se houver) e lida
// do disco pelo image_io, so quando a miniatura e gerada (arquivo novo ou alterado).
editor::material_preview::ThumbCache& materialThumbs() {
  static editor::material_preview::ThumbCache cache = [] {
    editor::material_preview::ThumbCache c;
    c.setTextureLoader([](const std::string& path, tool::Texture& out) { return editor::loadImageFile(path, out, nullptr); });
    return c;
  }();
  return cache;
}

void syncAssetsPanel(Editor& ed, editor::assetsui::Panel& panel) {
  namespace AM = editor::assets_model;
  AM::State& s = panel.model();
  static std::string listedFolder;
  static unsigned listedRev = ~0u;
  static std::filesystem::path kitRoot;
  // Arquivos de apoio do VS Code + estrutura de pastas: uma vez por raiz de projeto (nunca por quadro!).
  if (kitRoot != ed.project.root) {
    kitRoot = ed.project.root;
    ed.project.ensure();
    ed_::ensureScriptKit(kitRoot);
    ed_::writeVsCodeSnippets(kitRoot);
  }
  const bool stale = listedFolder != s.folder || listedRev != ed_::assetsRevision();   // vigia de arquivos sobe a revisao
  if (stale) {
    std::error_code ec;
    if (!std::filesystem::exists(ed.project.root / s.folder, ec)) s.folder = std::string(AM::kRoot);
    listedFolder = s.folder;
    listedRev = ed_::assetsRevision();
    s.items.clear();
    for (const auto& de : std::filesystem::directory_iterator(ed.project.root / s.folder,
                                                              std::filesystem::directory_options::skip_permission_denied, ec)) {
      AM::Item it;
      const std::filesystem::path path = de.path();
      std::error_code de_ec;
      it.dir = de.is_directory(de_ec);
      it.name = path.filename().string();
      it.rel = ed.project.relative(path);
      it.kind = ed_::kindOf(path, it.dir);
      if (!it.dir) {
        std::error_code se;
        it.size = std::filesystem::file_size(path, se);
        if (se) it.size = 0;
      }
      s.items.push_back(std::move(it));
    }
    // A pasta de materiais fica ao lado de Assets/ (<projeto>/Materials): na raiz da janela aparece como a pasta
    // "Materials", onde cada .json mostra a miniatura do material. So aparece se a pasta existe.
    if (s.folder == AM::kRoot && std::filesystem::is_directory(ed.project.root / "Materials", ec)) {
      AM::Item mi;
      mi.name = "Materials";
      mi.rel = "Materials";
      mi.dir = true;
      mi.kind = editor::AssetKind::Folder;
      s.items.push_back(std::move(mi));
    }
    AM::Sort(s.items);
  }
  ed_::ui().folder = s.folder;       // importacoes (processImports) usam a pasta desta janela
  ed_::ui().selected = s.selected;    // a janela Scenes oferece Assign para o item selecionado
  // Clicar em um material no Assets abre todas as suas configuracoes no Inspector.
  static std::string lastPickedAsset;
  if (s.selected != lastPickedAsset) {
    lastPickedAsset = s.selected;
    auto isMatFile = [](const std::string& p) {
      return (p.rfind("Materials/", 0) == 0 && p.size() > 5 && p.compare(p.size() - 5, 5, ".json") == 0) ||
             (p.size() > 9 && p.compare(p.size() - 9, 9, ".mat.json") == 0);
    };
    if (isMatFile(s.selected)) {
      ed.selectedMaterialPath = s.selected;
      ed.selectedMaterialLoadedPath.clear();
      ed.selected = tool::Entity{};
      ed.requestFrame();
    }
  }
}

// Item da pasta atual pelo caminho relativo (nullptr se nao existe).
const editor::assets_model::Item* assetItemOf(const editor::assets_model::State& s, const std::string& rel) {
  for (const auto& it : s.items) {
    if (it.rel == rel) return &it;
  }
  return nullptr;
}

// Abre um texto no lugar da lista (so ate o limite de bytes do modelo).
void openAssetText(Editor& ed, editor::assets_model::State& s, const editor::assets_model::Item& it) {
  namespace AM = editor::assets_model;
  if (!AM::TextEditable(it.size)) {
    s.status = "File too large to edit here (60 KB limit)";
    return;
  }
  std::string text;
  if (!ed_::readTextFile(ed.project.resolve(it.rel), text, 60000)) {
    s.status = "Could not read the file.";
    return;
  }
  AM::Finish(s);
  s.textOpen = true;
  s.textPath = it.rel;
  s.text = std::move(text);
  s.status.clear();
  s.scroll = 0;
}

// Duplo clique (e botao Open): o que o tipo do item oferece.
void openAssetItem(Editor& ed, editor::assets_model::State& s, const editor::assets_model::Item& it) {
  namespace AM = editor::assets_model;
  switch (AM::DoubleClickAction(it.kind)) {
    case AM::Open::EnterFolder:
      s.folder = it.rel;
      s.selected.clear();
      s.scroll = 0;
      break;
    case AM::Open::Instantiate: ed_::instantiateAsset(ed, it.rel); break;
    case AM::Open::OpenScene: ed.openScene(AM::SceneNameFrom(it.name)); break;
    case AM::Open::EditText: openAssetText(ed, s, it); break;
    default: break;
  }
}

// Criar pasta, criar arquivo ou renomear, com o nome que ja passou nas regras da janela.
void confirmAsset(Editor& ed, editor::assets_model::State& s) {
  namespace AM = editor::assets_model;
  const std::filesystem::path base = ed.project.root / s.folder;
  std::error_code ec;
  if (s.mode == AM::State::Mode::NewFolder) {
    std::filesystem::create_directories(base / s.name, ec);
    if (ec) {
      s.status = ec.message();
      return;
    }
    ed_::touchAssets();
    s.selected = ed.project.relative(base / s.name);
    AM::Finish(s);
  } else if (s.mode == AM::State::Mode::NewFile) {
    if (std::filesystem::exists(base / s.name, ec)) {
      s.status = "A file with that name already exists.";
      return;
    }
    if (!ed_::writeTextFile(base / s.name, "")) {
      s.status = "Failed to create the file.";
      return;
    }
    ed_::touchAssets();
    s.selected = ed.project.relative(base / s.name);
    AM::Finish(s);
  } else if (s.mode == AM::State::Mode::Rename) {
    const std::string old = s.selected;
    const std::string err = ed_::renameAsset(ed, old, s.name);
    if (!err.empty()) {
      s.status = err;
      return;
    }
    const std::string nr = ed.project.relative(ed.project.resolve(old).parent_path() / s.name);
    s.folder = AM::FollowRename(s.folder, old, nr);
    s.selected = nr;
    AM::Finish(s);
  }
}

// Apagar o item selecionado. Se a pasta atual estava dentro dele, a janela volta para Assets.
void deleteSelectedAsset(Editor& ed, editor::assets_model::State& s) {
  namespace AM = editor::assets_model;
  const std::string rel = s.selected;
  const std::string err = ed_::deleteAsset(ed, rel);
  if (!err.empty()) {
    AM::Finish(s);   // Finish limpa o status: o erro so pode ser gravado depois dele, senao nunca aparece
    s.status = err;
    return;
  }
  s.selected = AM::AfterDelete(s.selected, rel);
  s.folder = AM::AfterDelete(s.folder, rel);
  if (s.folder.empty()) s.folder = std::string(AM::kRoot);
  AM::Finish(s);
}

// Aplica as acoes que a janela Assets reportou neste quadro ao Editor e ao disco.
void applyAssetsActions(Editor& ed, editor::assetsui::Panel& panel, const std::vector<editor::assetsui::View::Action>& acts) {
  using A = editor::assetsui::View::Action;
  namespace AM = editor::assets_model;
  AM::State& s = panel.model();
  auto& view = panel.view();
  for (A a : acts) {
    switch (a) {
      case A::Up:
        if (AM::CanGoUp(s.folder)) {
          s.folder = AM::Parent(s.folder);
          s.selected.clear();
          s.scroll = 0;
        }
        break;
      case A::Crumb:
        s.folder = view.pickedCrumb();
        s.selected.clear();
        s.scroll = 0;
        break;
      case A::Import:
        SDL_ShowOpenFileDialog([](void*, const char* const* files, int) { if (files) for (; *files; ++files) ed_::queueImport(*files); },
                               nullptr, nullptr, nullptr, 0, nullptr, true);
        break;
      case A::Open:
        if (const AM::Item* it = assetItemOf(s, s.selected)) openAssetItem(ed, s, *it);
        break;
      case A::Activate: {
        const std::size_t i = view.activatedItem();
        if (i < s.items.size()) openAssetItem(ed, s, s.items[i]);
        break;
      }
      case A::Instantiate:
        if (const AM::Item* it = assetItemOf(s, s.selected)) {
          if (it->kind == ed_::AssetKind::Model || it->kind == ed_::AssetKind::Audio) ed_::instantiateAsset(ed, it->rel);
        }
        break;
      case A::Assign:
        if (const AM::Item* it = assetItemOf(s, s.selected)) {
          if (it->kind == ed_::AssetKind::Model || it->kind == ed_::AssetKind::Audio) {
            ed.assignAsset(it->rel);
            s.status = "Assigned to scene: " + it->rel;
          }
        }
        break;
      case A::Confirm: confirmAsset(ed, s); break;
      case A::Delete:
        AM::Finish(s);   // garante que nenhum botao da barra fique bloqueado em modo inline
        if (gModal && !s.selected.empty()) {
          const std::string targetRel = s.selected;
          gModal->openConfirm("Excluir arquivo?", "Excluir '" + targetRel + "' permanentemente?", "Excluir", "Cancelar",
            [&ed, &panel, targetRel] {
              auto& st = panel.model();
              st.selected = targetRel;
              deleteSelectedAsset(ed, st);
              ed.requestFrame();
            }, true);
          ed.requestFrame();   // exibe o popup no quadro imediato sem esperar novo movimento do mouse
        } else {
          deleteSelectedAsset(ed, s);
        }
        break;
      case A::Duplicate: {
        if (s.selected.empty()) break;
        const auto src = ed.project.resolve(s.selected);
        std::error_code ec;
        if (!std::filesystem::exists(src, ec)) { s.status = T("Item not found."); break; }
        const auto dir = src.parent_path();
        const std::string stem = src.stem().string(), ext = src.extension().string();
        std::filesystem::path dst;
        for (int n = 1; n < 1000; ++n) {
          const std::string suf = n == 1 ? "_copy" : ("_copy" + std::to_string(n));
          dst = dir / (stem + suf + ext);
          if (!std::filesystem::exists(dst, ec)) break;
        }
        if (std::filesystem::is_directory(src, ec)) std::filesystem::copy(src, dst, std::filesystem::copy_options::recursive, ec);
        else std::filesystem::copy_file(src, dst, ec);
        if (ec) s.status = std::string(T("Copy failed: ")) + ec.message();
        else {
          const std::string relDst = std::filesystem::relative(dst, ed.project.root, ec).generic_string();
          s.selected = relDst;
          s.status = std::string(T("Copied: ")) + relDst;
          ed_::touchAssets();
        }
        break;
      }
      case A::CopyPath:
        if (!s.selected.empty()) {
          SDL_SetClipboardText(s.selected.c_str());
          s.status = std::string(T("Path copied: ")) + s.selected;
        }
        break;
      case A::SaveText: {
        const bool ok = ed_::writeTextFile(ed.project.resolve(s.textPath), s.text);
        s.status = ok ? "Saved." : "Failed to save.";
        ed_::touchAssets();
        ed.lib.clear();
        break;
      }
      case A::CloseText:
        s.textOpen = false;
        s.text.clear();
        s.textPath.clear();
        s.status.clear();
        break;
      case A::Help: editor::openHelp("assets"); break;
      case A::Close:
        ed.showAssets = false;
        s.textOpen = false;
        AM::Finish(s);
        break;
      case A::NewMaterial: {
        std::error_code ec;
        const std::filesystem::path dir = ed.project.root / s.folder;
        std::filesystem::create_directories(dir, ec);
        const bool inMatFolder = s.folder == "Materials" || s.folder.rfind("Materials/", 0) == 0;
        const std::string ext = inMatFolder ? ".json" : ".mat.json";
        std::filesystem::path dst;
        std::string matName;
        for (int n = 1; n < 1000; ++n) {
          matName = n == 1 ? "NewMaterial" : ("NewMaterial_" + std::to_string(n));
          dst = dir / (matName + ext);
          if (!std::filesystem::exists(dst, ec)) break;
        }
        editor::material_asset::MaterialAsset ma;
        ma.name = matName;
        std::string err;
        if (editor::material_asset::save(dst.string(), ma, err)) {
          ed_::touchAssets();
          const std::string rel = ed.project.relative(dst);
          s.selected = rel;
          ed.selectedMaterialPath = rel;
          ed.selectedMaterialAsset = ma;
          ed.selectedMaterialLoadedPath = rel;
          ed.selected = tool::Entity{};
          s.status = std::string(T("Created material: ")) + rel;
          ed.requestFrame();
        } else {
          s.status = err;
        }
        break;
      }
      default: break;
    }
  }
}

editor::scenesui::Panel* gScenesPanel = nullptr;   // o painel existe (dono: main); usado pelo atalho "Nova cena"

editor::inspector_panel::InspectorPanel* gInspectorPanel = nullptr;   // o painel existe (dono: main)
bool gInspectorFrame = false;        // a janela do Inspector esta aberta neste quadro
editor::sui::Box gInspectorOrigin;   // canto do bloco SpriteUI na tela (preenchido no quadro)
editor::sui::Box gInspectorVisible;  // parte do bloco que cabe na janela (a janela rola e corta)
editor::sui::Box gProfilerRect;       // area de conteudo da janela dockavel Profiler
bool gProfilerExportRequested = false;
bool gProfilerExportActive = false;
std::string gProfilerExportStatus;

// Dados do objeto selecionado para o painel. Os ponteiros valem neste quadro.
// Copiar e colar componentes de dados (Inspector > Resources > Copy component / Paste component). So componentes
// sem estado do motor entram: Mesh, Sprite, Physics, SolidBody e Canvas dependem de sincronizacao, e Audio tem voz,
// Script tem arquivo por objeto e Global Light e unico na cena.
namespace {
struct CompClipboard {
  int id = -1;                    // im::Resource do componente copiado (-1: vazio)
  std::shared_ptr<void> data;     // copia do componente
};
CompClipboard gCompClip;

using CopyResource = editor::inspector_model::Resource;
[[nodiscard]] bool isCopyableResource(CopyResource r) {
  return r == CopyResource::PointLight || r == CopyResource::LightProbe || r == CopyResource::LightWindow || r == CopyResource::Camera || r == CopyResource::ParticlesFx;
}
template <class T> bool hasComp(tool::World& w, tool::Entity e) { return w.has<T>(e); }
template <class T> std::shared_ptr<void> captureComp(tool::World& w, tool::Entity e) {
  const T* p = w.get<T>(e);
  return p ? std::make_shared<T>(*p) : nullptr;
}
template <class T> void putComp(tool::World& w, tool::Entity e, const void* v) {
  const T& src = *static_cast<const T*>(v);
  if (T* p = w.get<T>(e)) *p = src; else w.add<T>(e, src);
}
// Tem o componente do recurso? (so para os copiaveis)
[[nodiscard]] bool hasCopyable(tool::World& w, tool::Entity e, CopyResource r) {
  switch (r) {
    case CopyResource::PointLight: return hasComp<ed_::LightComp>(w, e);
    case CopyResource::LightProbe: return hasComp<ed_::LightProbeComp>(w, e);
    case CopyResource::LightWindow: return hasComp<ed_::LightWindowComp>(w, e);
    case CopyResource::Camera: return hasComp<ed_::CameraComp>(w, e);
    case CopyResource::ParticlesFx: return hasComp<ed_::ParticleFxComp>(w, e);
    default: return false;
  }
}
// Copia o componente do objeto para a area de transferencia (true se havia o componente).
bool copyResourceFrom(tool::World& w, tool::Entity e, int id) {
  const auto r = static_cast<CopyResource>(id);
  if (!isCopyableResource(r) || !hasCopyable(w, e, r)) return false;
  switch (r) {
    case CopyResource::PointLight: gCompClip.data = captureComp<ed_::LightComp>(w, e); break;
    case CopyResource::LightProbe: gCompClip.data = captureComp<ed_::LightProbeComp>(w, e); break;
    case CopyResource::LightWindow: gCompClip.data = captureComp<ed_::LightWindowComp>(w, e); break;
    case CopyResource::Camera: gCompClip.data = captureComp<ed_::CameraComp>(w, e); break;
    case CopyResource::ParticlesFx: gCompClip.data = captureComp<ed_::ParticleFxComp>(w, e); break;
    default: return false;
  }
  gCompClip.id = id;
  return gCompClip.data != nullptr;
}
// Cola a area de transferencia no objeto (cria o componente ou sobrescreve o que ja existe).
bool pasteResourceInto(tool::World& w, tool::Entity e) {
  if (gCompClip.id < 0 || !gCompClip.data) return false;
  switch (static_cast<CopyResource>(gCompClip.id)) {
    case CopyResource::PointLight: putComp<ed_::LightComp>(w, e, gCompClip.data.get()); break;
    case CopyResource::LightProbe: putComp<ed_::LightProbeComp>(w, e, gCompClip.data.get()); break;
    case CopyResource::LightWindow: putComp<ed_::LightWindowComp>(w, e, gCompClip.data.get()); break;
    case CopyResource::Camera: putComp<ed_::CameraComp>(w, e, gCompClip.data.get()); break;
    case CopyResource::ParticlesFx: putComp<ed_::ParticleFxComp>(w, e, gCompClip.data.get()); break;
    default: return false;
  }
  return true;
}
} // namespace

// Q-210a: assinatura do que o Inspector mostra. Igual de um quadro ao outro = reaproveita contexto e controles.
// So le (epochOf/has const): nao sobe nenhuma epoca. Fora daqui (cache desligado): ver gInspDirty no laco de eventos.
bool gInspDirty = true;   // evento tomado pelo Inspector (ou arraste dele): refaz o quadro e as epocas voltam a subir, como antes
std::uint64_t inspectorSignature(Editor& ed, float width, float scrollY) {
  const tool::World& cw = ed.scene.world();
  editor::inspector_cache::Sig s;
  s.add(ed.selected.index).add(ed.selected.generation).add(cw.structuralEpoch());
  s.add(cw.epochOf<ed_::Name>()).add(cw.epochOf<ed_::Inactive>()).add(cw.epochOf<ed_::Locked>()).add(cw.epochOf<ed_::ScriptVars>())
      .add(cw.epochOf<ed_::ScriptComp>()).add(cw.epochOf<ed_::CanvasComp>()).add(cw.epochOf<ed_::Transform>()).add(cw.epochOf<ed_::MeshRenderer>())
      .add(cw.epochOf<ed_::PartOverrides>()).add(cw.epochOf<ed_::MeshImportFix>()).add(cw.epochOf<ed_::MeshSlotsComp>()).add(cw.epochOf<ed_::LightComp>())
      .add(cw.epochOf<ed_::LightProbeComp>()).add(cw.epochOf<ed_::LightWindowComp>()).add(cw.epochOf<ed_::PlanarMirrorComp>()).add(cw.epochOf<ed_::SpriteRenderer>())
      .add(cw.epochOf<ed_::GlobalLight>()).add(cw.epochOf<ed_::CameraComp>()).add(cw.epochOf<ed_::AudioSource>()).add(cw.epochOf<ed_::AnimatorComp>()).add(cw.epochOf<ed_::RigComp>()).add(cw.epochOf<ed_::ToolsComp>())
      .add(cw.epochOf<ed_::PhysicsComp>()).add(cw.epochOf<ed_::SolidBodyComp>()).add(cw.epochOf<ed_::RigidBody2DComp>()).add(cw.epochOf<ed_::VoxelChunk>())
      .add(cw.epochOf<ed_::ParticleFxComp>()).add(cw.epochOf<ed_::RenderLayerComp>()).add(cw.epochOf<ed_::SssLocalComp>()).add(cw.epochOf<ed_::Parent>());
  const auto bits = [](float f) { std::uint32_t u; std::memcpy(&u, &f, sizeof u); return static_cast<std::uint64_t>(u); };
  s.add(static_cast<std::uint64_t>(ed.selectedUiElem.index + 1)).add(ed.materials.serial()).add(ed.lib.serial()).add(static_cast<std::uint64_t>(gCompClip.id + 2))
      .add(editor::theme_colors::Signature()).add(bits(editor::ui_style::textScale())).add(bits(editor::ui_style::buttonRadius()))
      .add(std::hash<std::string>{}(editor::I18n::get().code())).add(bits(width)).add(bits(scrollY)).add(ed_::assetsRevision())
      .add(ed.scene.tags().size()).add(ed.sceneInfo.splitVertical ? 1u : 0u).add(bits(static_cast<float>(ed.sceneInfo.physics.gravity[0])))
      .add(bits(static_cast<float>(ed.sceneInfo.physics.gravity[1]))).add(bits(static_cast<float>(ed.sceneInfo.physics.gravity[2])))
      .add(ed.principalCameras().size()).add(ed.projSettings.renderLayers.layers.size());
  const tool::TagMask mask = cw.tagMask(ed.selected);
  for (tool::TagId i = 0; i < ed.scene.tags().size(); ++i) s.add(mask.test(i) ? 1u : 0u);
  return s.value();
}

editor::inspector_panel::Context inspectorContext(Editor& ed) {
  editor::inspector_panel::Context c;
  syncUiElemSelection(ed);
  tool::World& w = ed.scene.world();
  c.world = &w;
  c.hasObject = w.alive(ed.selected);
  if (c.hasObject) {
    ed.selectedMaterialPath.clear();
  } else {
    if (!ed.selectedMaterialPath.empty()) {
      if (ed.selectedMaterialLoadedPath != ed.selectedMaterialPath) {
        std::string err;
        if (editor::material_asset::load(ed.project.resolve(ed.selectedMaterialPath).string(), ed.selectedMaterialAsset, err)) {
          ed.selectedMaterialLoadedPath = ed.selectedMaterialPath;
        } else {
          ed.selectedMaterialPath.clear();
          ed.selectedMaterialLoadedPath.clear();
        }
      }
      if (!ed.selectedMaterialPath.empty()) {
        c.materialAsset = &ed.selectedMaterialAsset;
        c.materialAssetPath = ed.selectedMaterialPath;
      }
    }
    return c;
  }
  const tool::Entity e = ed.selected;
  if (!ed.playing) ed.refreshScriptVars(e);   // M9: variaveis [visible] do script (antes de pegar os outros ponteiros)
  c.scriptVars = w.get<ed_::ScriptVars>(e);
  c.entityManager = ed.isEntityManager(e);
  c.entityIndex = e.index;
  c.entityGeneration = e.generation;
  c.active = !w.has<ed_::Inactive>(e);
  c.locked = w.has<ed_::Locked>(e);
  c.name = w.get<ed_::Name>(e);
  c.renderLayers = &ed.projSettings.renderLayers;
  c.entityLayerId = ed.entityRenderLayer(e);
  if (ed.selectedUiElem.index >= 0) {   // elemento de UI selecionado: o Inspector mostra so as propriedades dele
    if (auto* cv = w.get<ed_::CanvasComp>(e)) {
      c.uiElem = &cv->items[ed.selectedUiElem.index];
      c.uiIndex = ed.selectedUiElem.index;
      if (c.name) c.uiCanvasName = c.name->text;
      return c;
    }
  }
  c.transform = w.get<ed_::Transform>(e);
  c.mesh = w.get<ed_::MeshRenderer>(e);
  c.sssLocal = w.has<ed_::SssLocalComp>(e) ? w.get<ed_::SssLocalComp>(e) : nullptr;
  c.overrides = w.get<ed_::PartOverrides>(e);
  c.importFix = w.get<ed_::MeshImportFix>(e);
  c.meshSlots = w.get<ed_::MeshSlotsComp>(e);
  if (c.mesh && c.mesh->shape == 3 && c.mesh->node >= 0) {   // no de modelo: nomes das partes
    if (const auto* lm = ed.lib.model(c.mesh->modelPath()); lm && static_cast<size_t>(c.mesh->node) < lm->data.nodes.size()) {
      for (int pi : lm->data.nodes[static_cast<size_t>(c.mesh->node)].parts) {
        c.parts.emplace_back(pi, lm->data.parts[static_cast<size_t>(pi)].name);
      }
    }
  }
  c.light = w.get<ed_::LightComp>(e);
  c.lightProbe = w.get<ed_::LightProbeComp>(e);
  c.lightWindow = w.get<ed_::LightWindowComp>(e);
  c.planarMirror = w.get<ed_::PlanarMirrorComp>(e);
  c.sprite = w.get<ed_::SpriteRenderer>(e);
  if (c.sprite) c.mesh = nullptr;   // sprite: o MeshRenderer derivado nao aparece como malha no Inspector
  c.global = w.get<ed_::GlobalLight>(e);
  c.camera = w.get<ed_::CameraComp>(e);
  c.principal = ed.isPrincipal(e);
  c.principalCount = ed.principalCameras().size();
  c.splitVertical = ed.sceneInfo.splitVertical;
  c.audio = w.get<ed_::AudioSource>(e);
  if ((c.animator = w.get<ed_::AnimatorComp>(e))) {
    const auto g = ed.animGraph(c.animator->graph);
    c.animGraphBad = c.animator->graph[0] && !g;
    if (g && !ed.playing) editor::animplay::syncParams(*c.animator, *g);   // parametros do arquivo -> campos do Inspector
  }
  if ((c.rig = w.get<ed_::RigComp>(e))) c.rigBad = c.rig->rig[0] && !ed.rigFile(c.rig->rig);   // .toolrig ausente ou invalido
  if (w.has<ed_::EntityManagerTag>(e)) {   // Entity Manager: ajustes e estado (docs/planos/40)
    c.emTag = w.get<ed_::EntityManagerTag>(e);
    if (const auto* emp = ed.emStore_.get()) {
      const tool::render::EmStats st = emp->stats();
      c.emStatus = std::string(ed.emLive_ ? "Active: " : "Idle (CPU): ") + std::to_string(st.proxies) + " proxies, " + std::to_string(st.groups) + " GPU groups, " +
                   std::to_string(ed.emChunks_.size()) + " chunks, CPU " + std::to_string(ed.emCpuList_.size());
      if (c.emTag->streamingEnabled) {
        c.emStatus += " | Areas: " + std::to_string(ed.emStreamLoaded_) + " loaded, " + std::to_string(ed.emStreamUnloaded_) + " unloaded";
      }
    } else c.emStatus = "Not active (Vulkan/D3D12 only; TOOL_EM=0 disables)";
  }
  // Script: o componente, o caminho do arquivo e, durante o Play, o status vindo do ScriptHost.
  c.script = w.get<ed_::ScriptComp>(e);
  if (c.script) c.scriptPath = c.script->path;
  c.playing = ed.playing;
  if (ed.playing) c.scriptStatus = ed.scriptHost.statusOf(e.index, e.generation);
  c.scriptRuntime = ed_::ScriptHost::compiledIn();
  // Ferramentas prontas do objeto e se ele tem fisica (algumas ferramentas precisam).
  c.tools = w.get<ed_::ToolsComp>(e);
  c.hasPhysics = w.has<ed_::PhysicsComp>(e);
  // Voxel: os blocos do objeto e quantos estao preenchidos.
  c.voxel = w.get<ed_::VoxelChunk>(e);
  if (c.voxel) c.voxelSolid = editor::solidCount(*c.voxel);
  // Particulas do objeto (componente direto: o painel le e grava nos campos, como nas outras secoes).
  c.particlesFx = w.get<ed_::ParticleFxComp>(e);   // particulas (biblioteca)
  // Recursos: o que o objeto ainda pode receber e o que ele tem (listas do Add / Remove Resource).
  using R = editor::inspector_model::Resource;
  const auto addR = [&c](R r) { c.addable.push_back(static_cast<int>(r)); };
  const auto remR = [&c](R r) { c.removable.push_back(static_cast<int>(r)); };
  if (!w.has<ed_::PhysicsComp>(e)) addR(R::Physics); else remR(R::Physics);
  if (!w.has<ed_::SolidBodyComp>(e)) addR(R::SolidBody); else remR(R::SolidBody);
  if (!w.has<ed_::RigidBody2DComp>(e)) addR(R::RigidBody2D); else remR(R::RigidBody2D);
  for (int k = 0; k < static_cast<int>(ed_::ToolKind::Count); ++k) addR(static_cast<R>(static_cast<int>(R::ToolJump) + k));
  if (w.has<ed_::ToolsComp>(e)) remR(R::ToolsAll);
  // Sprite: o MeshRenderer dele e derivado (ver syncSpriteMesh), entao nao e oferecido para adicionar ou remover.
  if (w.has<ed_::SpriteRenderer>(e)) { /* sem Mesh */ }
  else if (!w.has<ed_::MeshRenderer>(e)) addR(R::Mesh);
  else remR(R::Mesh);
  if (!w.has<ed_::SpriteRenderer>(e)) addR(R::SpriteRenderer); else remR(R::SpriteRenderer);
  if (!w.has<ed_::LightComp>(e)) addR(R::PointLight); else remR(R::PointLight);
  if (!w.has<ed_::LightProbeComp>(e)) addR(R::LightProbe); else remR(R::LightProbe);
  if (!w.has<ed_::LightWindowComp>(e)) addR(R::LightWindow); else remR(R::LightWindow);
  if (!w.has<ed_::GlobalLight>(e)) addR(R::GlobalLight); else remR(R::GlobalLight);
  if (!w.has<ed_::CameraComp>(e)) addR(R::Camera); else remR(R::Camera);
  if (!w.has<ed_::AudioSource>(e)) addR(R::Audio); else remR(R::Audio);
  if (!w.has<ed_::AnimatorComp>(e)) addR(R::Animator); else remR(R::Animator);
  if (!w.has<ed_::RigComp>(e)) addR(R::Rig); else remR(R::Rig);
  if (!w.has<ed_::ParticleFxComp>(e)) addR(R::ParticlesFx); else remR(R::ParticlesFx);
  if (!w.has<ed_::ScriptComp>(e)) addR(R::Script); else remR(R::Script);
  if (!w.has<ed_::CanvasComp>(e)) addR(R::Canvas); else remR(R::Canvas);
  if (!w.has<ed_::VoxelChunk>(e)) addR(R::Voxel); else remR(R::Voxel);
  for (CopyResource r : {CopyResource::PointLight, CopyResource::LightProbe, CopyResource::LightWindow, CopyResource::Camera, CopyResource::ParticlesFx}) {
    if (hasCopyable(w, e, r)) c.copyable.push_back(static_cast<int>(r));
  }
  // Colar: so se o copiado ainda nao existe no objeto (colar sobre um existente sobrescreveria; o usuario remove antes).
  if (gCompClip.id >= 0 && !hasCopyable(w, e, static_cast<CopyResource>(gCompClip.id))) {
    c.pasteId = gCompClip.id;
  }
  // Canvas (UI de jogo) do objeto e os nomes das cameras da cena (a escolha de onde o canvas aparece).
  c.cv = w.get<ed_::CanvasComp>(e);
  w.each<ed_::CameraComp>([&](tool::Entity ce, ed_::CameraComp&) {
    if (auto* n = w.get<ed_::Name>(ce)) c.cameraNames.emplace_back(n->text);
  });
  // Fisica: o componente, a gravidade da cena e, no Play, a velocidade e o estado do corpo.
  c.physics = w.get<ed_::PhysicsComp>(e);
  c.solidBody = w.get<ed_::SolidBodyComp>(e);
  c.rigid2d = w.get<ed_::RigidBody2DComp>(e);
  for (int k = 0; k < 3; ++k) c.worldGravity[k] = static_cast<float>(ed.sceneInfo.physics.gravity[k]);
  if (ed.playing && ed.play.built) {
    auto it = ed.play.indexOf.find(e.index);
    if (it != ed.play.indexOf.end()) {
      const auto& rb = ed.play.rb[it->second];
      c.playPhysics = F("Play: velocity %.2f, %.2f, %.2f  %s%s", static_cast<double>(rb.velocity.x), static_cast<double>(rb.velocity.y),
                        static_cast<double>(rb.velocity.z), rb.grounded ? "grounded " : "", rb.isSleeping ? "asleep" : "");
    }
  }
  // Tags: todas as da cena e quais o objeto tem (secao Tags do painel SpriteUI).
  const tool::TagMask mask = w.tagMask(e);
  for (tool::TagId i = 0; i < ed.scene.tags().size(); ++i) {
    c.tagNames.emplace_back(ed.scene.tags().name(i));
    c.tagOn.push_back(mask.test(i));
    c.tagBuiltin.push_back(ed_::isBuiltinTag(std::string(ed.scene.tags().name(i))));
  }
  return c;
}

// Acoes com efeito fora do objeto.
// Gerar imagem do Sprite (Inspector > Sprite > Generate image): cria Assets/Textures/sprite_N.png transparente e
// aponta o SpriteRenderer selecionado para ela. Largura e altura vem de dois prompts (padrao: Project > Sprite).
namespace {
int parseSpriteSide(const std::string& text, int fallback) {
  try {
    const long v = std::stol(text);
    return static_cast<int>(std::clamp(v, 1L, 8192L));
  } catch (...) {
    return fallback;
  }
}

void createSpriteImage(Editor& ed, int w, int h) {
  auto& world = ed.scene.world();
  const tool::Entity sel = ed.selected;
  (void)world; (void)sel;
  namespace fs = std::filesystem;
  const fs::path dir = ed.project.root / "Assets" / "Textures";
  std::error_code ec;
  fs::create_directories(dir, ec);
  std::string name;
  for (int n = 1;; ++n) {
    name = "sprite_" + std::to_string(n) + ".png";
    if (!fs::exists(dir / name, ec)) break;
  }
  std::string err;
  if (!editor::writeTransparentPng((dir / name).string(), w, h, &err)) {
    ed.statusLine = "Could not create the image: " + err;
    return;
  }
  ed.assignSpriteImage("Assets/Textures/" + name);   // com Sprite selecionado vira a imagem dele; sem ele, o documento do Sprite Editor
  ed.statusLine = "Image created: Assets/Textures/" + name + " (" + std::to_string(w) + " x " + std::to_string(h) + ")";
  ed.requestFrame();
}

// Dois prompts seguidos (largura, depois altura) com o padrao do projeto; Enter confirma, Cancelar sai.
void openSpriteImagePrompts(Editor& ed) {
  if (!gModal) return;
  if (!ed.scene.world().alive(ed.selected) || !ed.scene.world().has<ed_::SpriteRenderer>(ed.selected)) {
    ed.statusLine = "Select an object with a sprite to edit.";
    return;
  }
  SDL_Window* win = SDL_GetKeyboardFocus();
  gModal->openPrompt(win, T("Generate image"), T("Width (px):"), std::to_string(ed.projSettings.spriteNewW), T("Next"), T("Cancel"),
    [&ed, win](const std::string& wText) {
      const int w = parseSpriteSide(wText, ed.projSettings.spriteNewW);
      gModal->openPrompt(win, T("Generate image"), T("Height (px):"), std::to_string(ed.projSettings.spriteNewH), T("Create"), T("Cancel"),
        [&ed, w](const std::string& hText) { createSpriteImage(ed, w, parseSpriteSide(hText, ed.projSettings.spriteNewH)); });
    });
}
} // namespace

editor::inspector_panel::Hooks inspectorHooks(Editor& ed) {
  editor::inspector_panel::Hooks h;
  h.assets = [&ed](ed_::AssetKind k) { return assetsOfKind(ed, k); };
  h.setRenderLayer = [&ed](std::uint32_t layerId) {
    if (ed.scene.world().alive(ed.selected)) ed.setEntityRenderLayer(ed.selected, layerId);
  };
  h.saveRenderLayers = [&ed] {
    ed.sanitizeDeletedRenderLayers();
    ed.projSettings.save(ed.project);
  };
  h.assetChosen = [&ed](ed_::AssetKind kind, const std::string& rel) {
    if (!rel.empty()) {
      ed.assignAsset(rel);
      if (kind == ed_::AssetKind::Image) {
        ed.lib.clearFailedTexture(rel);
        (void)ed.lib.textureAsync(rel);
      } else {
        ed.lib.invalidate(rel);
      }
    }
    ed.requestViews();
  };
  // Materiais (<projeto>/Materials): lista, avisos de recurso nao suportado e "criar a partir do objeto".
  h.materialNames = [&ed] { return cachedMaterialNames(ed); };
  h.setLocalSssMode = [&ed](int mode) {
    if (!ed.scene.world().alive(ed.selected)) return;
    if (auto* mr = ed.scene.world().get<ed_::MeshRenderer>(ed.selected)) mr->sspEnabled = (mode != 0);
    if (mode == 0) {
      if (auto* sl = ed.scene.world().get<ed_::SssLocalComp>(ed.selected)) {
        sl->curve.mode = 0;
        sl->curve.enabled = false;
      }
      return;
    }
    auto* sl = ed.scene.world().get<ed_::SssLocalComp>(ed.selected);
    if (!sl) {
      ed_::SssLocalComp init;
      init.curve = ed.sssCurve;
      init.curve.mode = mode;
      init.curve.enabled = true;
      if (mode == 1) editor::sss::applyPhysicalPreset(init.curve, init.curve.preset);
      ed.scene.world().add<ed_::SssLocalComp>(ed.selected, init);
    } else {
      sl->curve.mode = mode;
      sl->curve.enabled = true;
      if (mode == 1 && sl->curve.preset >= 0 && sl->curve.preset <= 3) {
        editor::sss::applyPhysicalPreset(sl->curve, sl->curve.preset);
      }
    }
  };
  h.materialFlags = [&ed](const std::string& name) {
    const auto* a = ed.materials.find(ed.project.root.string(), name);
    if (!a) return 1;
    return (a->blend == editor::material_asset::Blend::Additive ? 2 : 0) | (a->shader == "unlit" ? 4 : 0);
  };
  h.materialFromObject = [&ed] {
    tool::World& w = ed.scene.world();
    auto* mr = w.get<ed_::MeshRenderer>(ed.selected);
    if (!mr) return;
    editor::material_asset::MaterialAsset a;
    if (const auto* nm = w.get<ed_::Name>(ed.selected)) a.name = nm->text;
    if (a.name.empty()) a.name = "Material";
    for (int i = 0; i < 3; ++i) { a.albedo[i] = mr->color[i]; a.emissive[i] = mr->emissive[i]; }
    a.emissive[3] = mr->emissive[3];   // alfa da emissao do objeto segue para o material
    a.albedo[3] = mr->opacity;
    a.blend = mr->opacity < 1.f ? editor::material_asset::Blend::Alpha : editor::material_asset::Blend::Opaque;
    a.roughness = mr->roughness; a.metallic = mr->metallic;
    a.emissiveStrength = mr->emissionOn ? mr->emissiveIntensity : 0.f;
    a.texture = mr->texturePath();
    // Campos avancados do objeto viram campos do material (clamped() prende as faixas ao salvar).
    a.normalMap = mr->normalMapPath(); a.normalStrength = mr->normalStrength; a.doubleSided = mr->doubleSided;
    a.uvTiling[0] = mr->uvTiling[0]; a.uvTiling[1] = mr->uvTiling[1]; a.uvOffset[0] = mr->uvOffset[0]; a.uvOffset[1] = mr->uvOffset[1];
    a.alphaCutoff = mr->alphaCutoff;
    std::string err;
    if (!editor::material_asset::save(ed.project.root.string(), a, err)) { tool::logWarn("Could not save the material: " + err); return; }
    ed.materials.invalidate();
    mr->setMaterialName(editor::material_asset::sanitizeName(a.name));   // atribui o material criado
    ed.statusLine = "Material saved: " + a.name;
  };
  h.previewSound = [&ed](const std::string& rel) { ed.previewSound(rel); };
  h.stopSound = [&ed] { ed.mixer.stop(ed.previewVoice); };
  h.hasNamed = [&ed](const std::string& name) { tool::Entity found = ed.selected; return ed.findNamed(name, found); };
  h.setActive = [&ed](bool on) {
    ed.setHiddenTree(ed.selected, !on);
  };
  h.setLocked = [&ed](bool on) {
    tool::World& w = ed.scene.world();
    if (on) w.tryAdd<ed_::Locked>(ed.selected, ed_::Locked{});
    else w.remove<ed_::Locked>(ed.selected);
  };
  h.deleteMaterial = [&ed](const std::string& matName) {
    if (matName.empty()) return;
    auto doDelete = [&ed, matName] {
      const std::string rel = "Materials/" + matName + ".json";
      const std::filesystem::path p = ed.project.root / rel;
      std::error_code ec;
      std::filesystem::remove(p, ec);
      if (auto* mr = ed.scene.world().get<ed_::MeshRenderer>(ed.selected)) {
        if (std::string(mr->materialName()) == matName) mr->setMaterialName("");
      }
      editor::touchAssets();
      ed.statusLine = ec ? ("Delete material failed: " + ec.message()) : ("Deleted material " + matName);
      ed.requestFrame();
    };
    if (gModal) {
      gModal->openConfirm("Excluir material?", "Excluir o material '" + matName + "'?", "Excluir", "Cancelar", doDelete, true);
    } else {
      doDelete();
    }
  };
  h.generateSpriteImage = [&ed] { openSpriteImagePrompts(ed); };
  h.generateNormalMap = [&ed] {
    tool::World& w = ed.scene.world();
    auto* mr = w.get<ed_::MeshRenderer>(ed.selected);
    if (!mr) return;
    std::string baseName = "object";
    if (const auto* nm = w.get<ed_::Name>(ed.selected); nm && nm->text[0]) baseName = nm->text;
    for (char& ch : baseName) {
      if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')) ch = '_';
    }
    const tool::Texture* srcTex = (mr->textureId != 0) ? ed.lib.texture(mr->texturePath()) : nullptr;
    const int W = (srcTex && srcTex->valid()) ? static_cast<int>(srcTex->w) : 128;
    const int H = (srcTex && srcTex->valid()) ? static_cast<int>(srcTex->h) : 128;
    std::vector<float> height(static_cast<std::size_t>(W) * static_cast<std::size_t>(H), 0.5f);
    if (srcTex && srcTex->valid()) {
      for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
          const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(W) + static_cast<std::size_t>(x)) * 4u;
          const float r = srcTex->rgba[idx + 0] / 255.f;
          const float g = srcTex->rgba[idx + 1] / 255.f;
          const float b = srcTex->rgba[idx + 2] / 255.f;
          height[static_cast<std::size_t>(y) * static_cast<std::size_t>(W) + static_cast<std::size_t>(x)] = 0.299f * r + 0.587f * g + 0.114f * b;
        }
      }
    } else {
      // Sem textura atribuida: gera relevo procedural suave a partir da geometria/rugosidade do objeto.
      const float freq = 6.2831853f * (mr->shape == 2 ? 8.f : 4.f);
      for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
          const float u = static_cast<float>(x) / static_cast<float>(W);
          const float v = static_cast<float>(y) / static_cast<float>(H);
          const float hval = 0.5f + 0.25f * std::sin(u * freq) * std::cos(v * freq)
                           + 0.12f * std::sin((u + v) * freq * 2.f);
          height[static_cast<std::size_t>(y) * static_cast<std::size_t>(W) + static_cast<std::size_t>(x)] = std::clamp(hval, 0.f, 1.f);
        }
      }
    }
    auto sampleH = [&](int x, int y) {
      x = (x % W + W) % W;
      y = (y % H + H) % H;
      return height[static_cast<std::size_t>(y) * static_cast<std::size_t>(W) + static_cast<std::size_t>(x)];
    };
    const std::string rel = "Assets/" + baseName + "_normal.tga";
    const std::filesystem::path dst = ed.project.root / rel;
    std::error_code ec;
    std::filesystem::create_directories(dst.parent_path(), ec);
    std::ofstream f(dst, std::ios::binary | std::ios::trunc);
    if (!f) { ed.statusLine = "Failed to write normal map"; return; }
    unsigned char hdr[18] = {};
    hdr[2] = 2; // uncompressed true-color TGA
    hdr[12] = static_cast<unsigned char>(W & 0xFF);
    hdr[13] = static_cast<unsigned char>((W >> 8) & 0xFF);
    hdr[14] = static_cast<unsigned char>(H & 0xFF);
    hdr[15] = static_cast<unsigned char>((H >> 8) & 0xFF);
    hdr[16] = 24; // 24-bit BGR
    hdr[17] = 0x20; // top-left origin
    f.write(reinterpret_cast<const char*>(hdr), 18);
    std::vector<unsigned char> bgr(static_cast<std::size_t>(W) * static_cast<std::size_t>(H) * 3u);
    const float strength = 2.5f;
    for (int y = 0; y < H; ++y) {
      for (int x = 0; x < W; ++x) {
        const float tl = sampleH(x - 1, y - 1), t = sampleH(x, y - 1), tr = sampleH(x + 1, y - 1);
        const float l  = sampleH(x - 1, y),                             r = sampleH(x + 1, y);
        const float bl = sampleH(x - 1, y + 1), b = sampleH(x, y + 1), br = sampleH(x + 1, y + 1);
        const float dx = (tr + 2.f * r + br) - (tl + 2.f * l + bl);
        const float dy = (bl + 2.f * b + br) - (tl + 2.f * t + tr);
        float nx = -dx * strength, ny = -dy * strength, nz = 1.f;
        const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (len > 1e-6f) { nx /= len; ny /= len; nz /= len; }
        const std::size_t o = (static_cast<std::size_t>(y) * static_cast<std::size_t>(W) + static_cast<std::size_t>(x)) * 3u;
        bgr[o + 0] = static_cast<unsigned char>(std::clamp((nz * 0.5f + 0.5f) * 255.f, 0.f, 255.f)); // B = Z
        bgr[o + 1] = static_cast<unsigned char>(std::clamp((ny * 0.5f + 0.5f) * 255.f, 0.f, 255.f)); // G = Y
        bgr[o + 2] = static_cast<unsigned char>(std::clamp((nx * 0.5f + 0.5f) * 255.f, 0.f, 255.f)); // R = X
      }
    }
    f.write(reinterpret_cast<const char*>(bgr.data()), static_cast<std::streamsize>(bgr.size()));
    f.close();
    ed.lib.invalidate(rel);
    mr->setNormalMapPath(rel);
    if (mr->normalStrength <= 0.01f) mr->normalStrength = 1.f;
    editor::touchAssets();
    ed.statusLine = "Generated normal map: " + rel;
  };
  h.deleteNormalMap = [&ed] {
    auto* mr = ed.scene.world().get<ed_::MeshRenderer>(ed.selected);
    if (!mr) return;
    const std::string prev = mr->normalMapPath();
    mr->setNormalMapPath("");
    mr->normalStrength = 0.f;
    if (!prev.empty() && prev.find("_normal.tga") != std::string::npos) {
      std::error_code ec;
      std::filesystem::remove(ed.project.root / prev, ec);
      ed.lib.invalidate(prev);
      editor::touchAssets();
    }
    ed.statusLine = "Normal map removed";
  };
  h.setPrincipal = [&ed](bool on) { ed.setPrincipal(ed.selected, on); };
  h.setSplitVertical = [&ed](bool vertical) { ed.sceneInfo.splitVertical = vertical; };
  h.addTagNamed = [&ed](const std::string& name) {
    const tool::TagId id = ed.scene.tag(name.c_str());
    if (id == tool::kInvalidIndex) return false;
    ed.scene.world().addTag(ed.selected, id);
    return true;
  };
  h.addTagIndex = [&ed](std::size_t i) { ed.scene.world().addTag(ed.selected, static_cast<tool::TagId>(i)); };
  h.removeTagIndex = [&ed](std::size_t i) { ed.scene.world().removeTag(ed.selected, static_cast<tool::TagId>(i)); };
  h.renameTagIndex = [&ed](std::size_t i, const std::string& to) { return ed.renameTag(static_cast<tool::TagId>(i), to); };
  h.openScriptHelp = [] { editor::openHelp("script_examples"); };
  h.addScript = [&ed] { ed.attachScript(ed.selected); };
  h.openScriptExternal = [&ed](const std::string& rel) { editor::openInExternalEditor(ed, rel); };
  h.openScriptWindow = [&ed] { if (gScriptPanel) gScriptPanel->open(ed); };
  h.reloadScripts = [&ed] { ed.startScripts(); };
  h.bakeProbe = [&ed] { ed.bakeLightProbe(ed.selected); };
  h.setPlanarMirror = [&ed](bool on) { ed.setPlanarMirror(ed.selected, on); };
  h.setImportFix = [&ed](bool on) { ed.setImportFix(ed.selected, on); };
  // Multimaterial: criar (2 slots, o do objeto e um extra), adicionar ou remover slots do objeto selecionado.
  // Zerar meshMatOwner faz o Mesh Editor recarregar a tabela do objeto na proxima vez.
  h.addMeshSlot = [&ed] {
    tool::World& w = ed.scene.world();
    if (!w.alive(ed.selected) || !w.has<ed_::MeshRenderer>(ed.selected)) return;
    auto* ms = w.get<ed_::MeshSlotsComp>(ed.selected);
    if (!ms) ms = w.tryAdd<ed_::MeshSlotsComp>(ed.selected, ed_::MeshSlotsComp{});
    if (!ms) return;
    if (ms->materials.empty()) ms->materials.push_back(std::string());   // slot 0 = material do objeto
    ms->materials.push_back(std::string());
    ed.meshMatOwner = tool::Entity{};
    ed.requestFrame();
  };
  h.removeMeshSlot = [&ed] {
    auto* ms = ed.scene.world().get<ed_::MeshSlotsComp>(ed.selected);
    if (!ms || ms->materials.size() <= 1) return;
    ms->materials.pop_back();   // faces que estavam no slot removido voltam ao slot 0
    for (std::uint16_t& f : ms->faceSlot) if (f >= ms->materials.size()) f = 0;
    ed.meshMatOwner = tool::Entity{};
    ed.requestFrame();
  };
  h.syncMeshSlots = [&ed] { ed.meshMatOwner = tool::Entity{}; ed.requestFrame(); };
  h.syncSprite = [&ed] { ed_::syncSpriteMesh(ed.scene.world(), ed.selected); ed.requestViews(); };
  h.saveMaterialAsset = [&ed] {
    if (ed.selectedMaterialPath.empty()) return;
    std::string err;
    if (editor::material_asset::save(ed.project.root.string(), ed.selectedMaterialAsset, err)) {
      ed.materials.invalidate();
      ed.materials.poll(ed.project.root.string());
      ed.requestViews();
    }
  };
  h.openShaderGraph = [&ed](const std::string& rel) {
    if (rel.empty()) return;
    ed.shaderGraphEditRequest = rel;
    ed.showShaderGraph = true;
    ed.requestFrame();
  };
  h.removePhysics = [&ed] { ed.scene.world().remove<ed_::PhysicsComp>(ed.selected); };
  h.removeSolidBody = [&ed] { ed.scene.world().remove<ed_::SolidBodyComp>(ed.selected); };
  h.actionNames = [&ed](int player, int kind) {   // lista do combo de acao (scheme do jogador)
    std::vector<std::string> out;
    const std::size_t si = static_cast<std::size_t>(std::clamp(player, 1, 8) - 1);
    if (si < ed.inputMap.schemes.size()) {
      for (const auto& r : ed.inputMap.schemes[si].rows) {
        if (r.kind == kind) out.emplace_back(r.action);
      }
    }
    return out;
  };
  h.voxelPaint = [&ed](int x, int layer, int z, int brush) {   // cada acao discreta no grid cria um passo de undo
    ed.undoTick(true);
    if (auto* vc = ed.scene.world().get<ed_::VoxelChunk>(ed.selected)) editor::setBlock(*vc, x, layer, z, static_cast<unsigned char>(brush));
    ed.undoTick(false);
  };
  h.voxelFill = [&ed] {   // o terreno acompanha a posicao do objeto
    ed.undoTick(true);
    auto& w = ed.scene.world();
    auto* vc = w.get<ed_::VoxelChunk>(ed.selected);
    if (vc) {
      const auto* tr = w.get<ed_::Transform>(ed.selected);
      const float span = vc->cell * ed_::kChunkSize;
      editor::fillTerrain(*vc, tr ? static_cast<int>(std::lround(tr->pos[0] / span)) : 0, tr ? static_cast<int>(std::lround(tr->pos[2] / span)) : 0);
    }
    ed.undoTick(false);
  };
  h.voxelClear = [&ed] {
    ed.undoTick(true);
    if (auto* vc = ed.scene.world().get<ed_::VoxelChunk>(ed.selected)) editor::clearChunk(*vc);
    ed.undoTick(false);
  };
  h.removeUi = [&ed] { ed.scene.world().remove<ed_::CanvasComp>(ed.selected); };
  h.addResource = [&ed](int id) {   // regras do menu "+ Add Resource"
    using R = editor::inspector_model::Resource;
    tool::World& w = ed.scene.world();
    const tool::Entity sel = ed.selected;
    const R r = static_cast<R>(id);
    if (r == R::Physics) {
      ed_::PhysicsComp pc;
      if (auto* m = w.get<ed_::MeshRenderer>(sel)) if (m->shape == 2) pc.body = 0;
      w.add<ed_::PhysicsComp>(sel, pc);
    } else if (r == R::SolidBody) {
      w.add<ed_::SolidBodyComp>(sel, ed_::SolidBodyComp{});
    } else if (r == R::RigidBody2D) {
      w.add<ed_::RigidBody2DComp>(sel, ed_::RigidBody2DComp{});   // caixa 0.5 x 0.5, massa 1 (padrao do componente)
    } else if (r == R::Mesh) {
      w.add<ed_::MeshRenderer>(sel, ed_::MeshRenderer{});
    } else if (r == R::PointLight) {
      tool::Light l; l.type = tool::LightType::Point; l.range = 12.f; l.intensity = 18.f; l.color = {1.f, 0.7f, 0.4f}; l.castShadow = true;
      w.add<ed_::LightComp>(sel, ed_::LightComp{l});
    } else if (r == R::LightProbe) {
      w.add<ed_::LightProbeComp>(sel, ed_::LightProbeComp{});
    } else if (r == R::LightWindow) {
      w.add<ed_::LightWindowComp>(sel, ed_::LightWindowComp{});
    } else if (r == R::SpriteRenderer) {
      w.add<ed_::SpriteRenderer>(sel, ed_::SpriteRenderer{});
      ed_::syncSpriteMesh(w, sel);
    } else if (r == R::GlobalLight) {
      w.add<ed_::GlobalLight>(sel, ed_::GlobalLight{});
    } else if (r == R::Camera) {
      w.add<ed_::CameraComp>(sel);
    } else if (r == R::Audio) {
      w.add<ed_::AudioSource>(sel);
    } else if (r == R::Animator) {
      w.add<ed_::AnimatorComp>(sel);
    } else if (r == R::Rig) {
      w.add<ed_::RigComp>(sel);
    } else if (r == R::ParticlesFx) {
      auto& pf = w.add<ed_::ParticleFxComp>(sel);   // fumaca por padrao; grava Effects/*.json se ainda nao existem
      editor::fxlib::applyPreset(ed, pf, 0);
    } else if (r == R::Script) {
      ed.attachScript(sel);
    } else if (r == R::Canvas) {
      ed_::CanvasComp cv = ed_::FullCanvas(); ed_::UiElem& e = cv.items[cv.count++];
      std::snprintf(e.text, sizeof e.text, "%s", "Hello UI");
      ed_::stampNew(e, cv);
      w.add<ed_::CanvasComp>(sel, cv);
    } else if (r == R::Voxel) {
      ed_::VoxelChunk vc; editor::fillTerrain(vc, 0, 0);
      w.add<ed_::VoxelChunk>(sel, vc);
    } else if (static_cast<int>(r) >= static_cast<int>(R::ToolJump) && static_cast<int>(r) <= static_cast<int>(R::ToolOnCollision)) {
      const int k = static_cast<int>(r) - static_cast<int>(R::ToolJump);   // tipo da ferramenta (ToolKind)
      auto* tl = w.get<ed_::ToolsComp>(sel);
      if (!tl) { w.add<ed_::ToolsComp>(sel, ed_::ToolsComp{}); tl = w.get<ed_::ToolsComp>(sel); }
      if (tl->count >= ed_::kMaxTools) return;
      ed_::ToolItem& it = tl->items[tl->count++];
      it = ed_::ToolItem{};
      it.kind = k;
      if (k == 0) { std::snprintf(it.action, sizeof it.action, "%s", "jump"); it.a = 1.5f; }
      if (k == 1) { std::snprintf(it.action, sizeof it.action, "%s", "moveX"); std::snprintf(it.target, sizeof it.target, "%s", "moveY"); it.a = 5.f; it.b = 1.f; }
      if (k == 2) { it.b = 4.f; it.c = 8.f; it.d = 6.f; it.mode = 1; }
      if (k == 3) it.b = 90.f;
    }
  };
  h.copyResource = [&ed](int id) {
    if (!copyResourceFrom(ed.scene.world(), ed.selected, id)) ed.statusLine = "Nothing copied: this component cannot be copied.";
    else ed.statusLine = "Component copied. Select another object and use Paste component.";
  };
  h.pasteResource = [&ed] {
    if (pasteResourceInto(ed.scene.world(), ed.selected)) ed.statusLine = "Component pasted.";
  };
  h.removeResource = [&ed](int id) {   // regras do menu "- Remove Resource"
    using R = editor::inspector_model::Resource;
    tool::World& w = ed.scene.world();
    const tool::Entity sel = ed.selected;
    switch (static_cast<R>(id)) {
      case R::Physics: w.remove<ed_::PhysicsComp>(sel); break;
      case R::SolidBody: w.remove<ed_::SolidBodyComp>(sel); break;
      case R::RigidBody2D: w.remove<ed_::RigidBody2DComp>(sel); break;
      case R::ToolsAll: w.remove<ed_::ToolsComp>(sel); break;
      case R::Mesh: w.remove<ed_::MeshRenderer>(sel); break;
      case R::PointLight: w.remove<ed_::LightComp>(sel); break;
      case R::LightProbe: w.remove<ed_::LightProbeComp>(sel); break;
      case R::LightWindow: w.remove<ed_::LightWindowComp>(sel); break;
      case R::SpriteRenderer:   // tira o sprite e o MeshRenderer derivado (so quando ele e do sprite)
        w.remove<ed_::SpriteRenderer>(sel);
        if (const auto* mr = w.get<ed_::MeshRenderer>(sel); mr && mr->shape == ed_::kSpriteShape) w.remove<ed_::MeshRenderer>(sel);
        break;
      case R::GlobalLight: w.remove<ed_::GlobalLight>(sel); break;
      case R::Camera: w.remove<ed_::CameraComp>(sel); break;
      case R::Audio:
        if (auto* a = w.get<ed_::AudioSource>(sel)) ed.mixer.stop(a->voice);
        w.remove<ed_::AudioSource>(sel);
        break;
      case R::Animator: w.remove<ed_::AnimatorComp>(sel); break;
      case R::Rig: w.remove<ed_::RigComp>(sel); break;
      case R::ParticlesFx: w.remove<ed_::ParticleFxComp>(sel); break;
      case R::Canvas: w.remove<ed_::CanvasComp>(sel); break;
      case R::Voxel: w.remove<ed_::VoxelChunk>(sel); break;
      case R::Script:
        if (ed.isEntityManager(sel)) { ed.statusLine = "The Entity Manager script cannot be removed."; break; }   // M8
        w.remove<ed_::ScriptComp>(sel); w.remove<ed_::ScriptVars>(sel); break;
      default: break;
    }
  };
  h.fxPreset = [&ed](int i) { if (auto* p = ed.scene.world().get<ed_::ParticleFxComp>(ed.selected)) editor::fxlib::applyPreset(ed, *p, i); };
  h.fxLoad = [&ed] { if (auto* p = ed.scene.world().get<ed_::ParticleFxComp>(ed.selected)) editor::fxlib::loadFile(ed, *p, p->file); };
  h.fxSave = [&ed] {   // grava o efeito atual (cores do Inspector incluidas) no arquivo indicado no componente
    if (auto* p = ed.scene.world().get<ed_::ParticleFxComp>(ed.selected)) {
      ed_::fxPush(*p);
      if (editor::fxlib::saveFile(ed, *p, p->file)) tool::logInfo(std::string("Efeito salvo em ") + p->file);
    }
  };
  h.uiImages = [&ed] {   // imagens do projeto aceitas pelos elementos de UI: so PNG e JPEG
    std::vector<std::string> out;
    for (const std::string& rel : assetsOfKind(ed, ed_::AssetKind::Image)) {
      const std::string ext = std::filesystem::path(rel).extension().string();
      std::string low;
      for (char ch : ext) low.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
      if (low == ".png" || low == ".jpg" || low == ".jpeg") out.push_back(rel);
    }
    return out;
  };
  h.removeTool = [&ed](std::size_t i) {   // desloca os itens seguintes
    auto* tl = ed.scene.world().get<ed_::ToolsComp>(ed.selected);
    if (!tl || static_cast<int>(i) >= tl->count) return;
    for (int k = static_cast<int>(i); k + 1 < tl->count; ++k) tl->items[k] = tl->items[k + 1];
    --tl->count;
  };
  h.setPartOverride = [&ed](int pi, bool on) {   // material editado por parte de um modelo importado
    tool::World& w = ed.scene.world();
    const auto* mr = w.get<ed_::MeshRenderer>(ed.selected);
    if (!mr) return;
    const auto* lm = ed.lib.model(mr->modelPath());
    if (!lm || pi < 0 || static_cast<size_t>(pi) >= lm->data.parts.size()) return;
    const auto& part = lm->data.parts[static_cast<size_t>(pi)];
    auto* po = w.get<ed_::PartOverrides>(ed.selected);
    if (on) {
      if (!po) { po = w.tryAdd<ed_::PartOverrides>(ed.selected, ed_::PartOverrides{}); if (!po) return; }
      for (const auto& it : po->items) if (it.part == pi) return;
      ed_::PartOverride ov;
      ov.part = pi;
      ov.color[0] = part.material.albedo.x; ov.color[1] = part.material.albedo.y; ov.color[2] = part.material.albedo.z;
      ov.roughness = part.material.roughness; ov.metallic = part.material.metallic;
      po->items.push_back(ov);
    } else if (po) {
      po->items.erase(std::remove_if(po->items.begin(), po->items.end(), [&](const ed_::PartOverride& it) { return it.part == pi; }), po->items.end());
    }
  };
  h.setPartTexture = [&ed](int pi, const std::string& texture) {
    auto* overrides = ed.scene.world().get<ed_::PartOverrides>(ed.selected);
    if (!overrides) return;
    for (auto& item : overrides->items) if (item.part == pi) {
      ed_::ser::copyStr(item.texture, sizeof item.texture, texture);
      return;
    }
  };
  return h;
}

// Bloco SpriteUI: prepara os controles, reserva a altura e guarda a parte visivel dentro da janela.
bool gDockSaveRequested = false;   // Janela > Salvar layout: o host salva no proximo quadro
constexpr const char* kDockLayoutFile = "editor_dock_layout.txt";
editor::sui::Box gInspectorBody{}, gSettingsBody{}, gCodingBody{};   // corpo (abaixo do cabecalho) da moldura SpriteUI neste quadro
// Corpo de uma janela de moldura SpriteUI neste quadro. Escondida (ou sem painel): a moldura some e o corpo e vazio.
editor::sui::Box framedBody(editor::framed::Chrome* chrome, bool shown, int winW, int winH, float w, float h) {
  if (!chrome) return {};
  if (!shown) {
    chrome->hide();
    return {};
  }
  return chrome->prepare(static_cast<float>(winW), static_cast<float>(winH), w, h);
}

// Clicar numa linha "[Nome] ..." seleciona o objeto Nome na cena (nome vazio: nada).
void selectObjectNamed(Editor& ed, const std::string& name) {
  if (name.empty()) return;
  const tool::Entity e = ed.findByName(name);
  if (ed.scene.world().alive(e)) ed.selected = e;
}

editor::statusbar::Info statusBarInfo(Editor& ed) {
  editor::statusbar::Info info;
  info.api = ed.apiStatus;
  const double profAvg = ed.prof.displayAvgMs();
  info.frameMs = profAvg > 0.0 ? profAvg : tool::debug().lastFrameMs();
  info.scene = ed.sceneInfo.name;
  info.entities = ed.scene.world().liveCount();
  info.errors = tool::debug().count(tool::Severity::Error);
  info.warnings = tool::debug().count(tool::Severity::Warning);
  info.statusLine = ed.statusLine;
  info.language = editor::I18n::get().code();
  if (ed.gpuDev) { info.shaderPending = ed.gpuDev->pendingShaderCompiles(); info.shaderDone = ed.gpuDev->doneShaderCompiles(); }
  return info;
}

// Pedidos do painel SpriteUI do Console (o painel nao conhece o Editor). Aplicados depois do desenho.
void applyConsoleRequests(Editor& ed, const editor::console_panel::Requests& req) {
  if (req.clear) {
    ed.console.clear();
    ++ed.consoleSerial;
  }
  if (req.checkScripts) ed.checkAllScripts();
  if (!req.command.empty()) editor::consoleHostOf(ed).submitPanel(req.command);
  selectObjectNamed(ed, req.select);
}

// Dados que o Profiler nao conhece (API, luz, GPU, cena): entram no modelo do painel SpriteUI a cada refresh.
editor::profiler_model::Extras fillProfilerExtras(Editor& ed) {
  editor::profiler_model::Extras x;
  x.api = ed.apiStatus;
  x.adapter = ed.gpuDev ? ed.gpuDev->deviceName() : std::string("(software renderer)");
  x.hasGpu = ed.gpuDev != nullptr;
  x.renderStats = ed.renderFrameStats;
  if (ed.gpuDev) {
    const auto g = ed.renderFrameStats.backendTotal();
    x.gpuDraws = static_cast<unsigned>(g.backendDrawCalls);
    x.gpuTriangles = static_cast<unsigned>(g.backendTriangles);
    x.gpuUploads = static_cast<unsigned>(g.backendBufferUploads);
    x.gpuPipelineSwitches = static_cast<unsigned>(g.backendPipelineSwitches);
    if (ed.gpuDev->gpuTimersEnabled()) {   // zonas de GPU (resolvidas com ~2 quadros de atraso)
      char b[48];
      for (const auto& z : ed.gpuDev->gpuZones()) {
        std::snprintf(b, sizeof b, "%s%s %.2f ms", x.gpuPasses.empty() ? "" : " | ", z.first.c_str(), z.second);
        x.gpuPasses += b;
      }
    }
  }
  const auto q = tool::makeQuality(ed.sceneInfo.render.lighting);
  const auto& lf = ed.lightRig.frame();
  x.lightShadows = lf.shadows();
  x.lightCascades = static_cast<unsigned>(q.csmCascades);
  x.lightShadowRes = static_cast<unsigned>(q.shadowMapResolution);
  x.lightDropped = static_cast<unsigned>(lf.droppedLights);
  x.postOn = ed.sceneInfo.render.post.active();
  const auto s = ed.scene.stats();
  x.entities = ed.scene.world().liveCount();
  x.dormant = ed.scene.dormantCount();
  x.reused = s.reused;
  x.freed = s.freed;
  x.meshes = ed.lib.meshCount();
  x.sounds = ed.lib.soundCount();
  x.tags = ed.scene.tags().size();
  x.errors = static_cast<unsigned>(tool::debug().count(tool::Severity::Error));
  x.warnings = static_cast<unsigned>(tool::debug().count(tool::Severity::Warning));
  return x;
}

} // namespace
