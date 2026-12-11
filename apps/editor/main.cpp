// UI-CONTRATO: a interface do editor e toda SpriteUI. Regras e mapa em ui_contract.hpp.
// Janelas: Hierarchy, Inspector, Scene, Game, Assets, Scenes, Console, Profiler, Narrative Controller, Settings,
// Coding, Input Map, Export game e Help. Quem faz o quadro: o laco SDL deste arquivo (eventos, dock_host, paineis).
// O estado esta em editor_state.hpp; Assets/Scenes em assets_panel.hpp; componentes em components.hpp.
// Uso: tool_editor [--frames N] [--api vulkan|opengl|d3d12|d3d11] [--bench-frames N] [--bench-warmup N] [--bench-dt S] [--no-occlusion] [--lang pt-BR] [--tab N] [--play] [--screenshot-tab ...]
//   (N > 0 roda sem interacao e sai; usado nos testes automaticos)
#include "dev_flags.hpp"
#include "bench_report.hpp"
#include "assets_panel.hpp"
#include <cctype>
#include "editor_state.hpp"
#include "export_panel.hpp"
#include "frame_pacing.hpp"
#include "input_map_panel.hpp"
#include "node_panel.hpp"
#include "frame_input.hpp"
#include "extra_ui.hpp"
#include "fx.hpp"
#include "fx_particles.hpp"   // particulas v2 (biblioteca tool::particles)
#include "i18n.hpp"
#include "profiler_model.hpp"
#include "project_start.hpp"
#include "selftest.hpp"
#include "viewport_tools.hpp"
#include "script_window.hpp"
editor::script_window::Panel* gScriptPanel = nullptr;   // janela de script (SpriteUI); dono: main
#include "mainmenu_model.hpp"
#include "mainmenu_panel.hpp"
#include "spriteui_diagnostics.hpp"
#include "start_screen_spriteui.hpp"
#include "profiler_panel.hpp"
#include "statusbar_panel.hpp"
#include "help_panel.hpp"
#include "test_map_panel.hpp"
#include "console_model.hpp"
#include "console_panel.hpp"
#include "bench_cli.hpp"
#include "confirm_modal.hpp"
editor::modal::ConfirmModal* gModal = nullptr;   // popup modal reutilizavel (confirmar exclusao, nova cena, fechar engine)
#include "hierarchy_panel.hpp"
#include "canvas_elems_model.hpp"
#include "inspector_panel.hpp"
#include "coding_panel.hpp"
#include "scenes_panel.hpp"
#include "scenes_ops.hpp"
#include "narrative_panel.hpp"
#include "shader_graph_panel.hpp"
#include "fluid_panel.hpp"
#include "sss_curve_panel.hpp"
#include "editor_info_panel.hpp"
#include "assets_sprite_panel.hpp"
#include "material_preview.hpp"
#include "settings_changes.hpp"
#include "settings_panel.hpp"
#include "sui_palette.hpp"
#include "load_spinner.hpp"
#include "ui_anim_color.hpp"   // transicoes de hover/selecao/aba e troca de tema suave (OKLab)
#include "panel_router.hpp"
#include "os_perf.hpp"
#include "press_owner.hpp"
#include "scene_view_panel.hpp"
#include "ui_gpu_backend.hpp"   // UI desenhada pelo Diligent (opt-in: TOOL_UI_GPU=1 / --ui-gpu)
#include "view_painter.hpp"
#include "canvas_division.hpp"
#include "canvas_regions.hpp"
#include "game_view_panel.hpp"
#include "mesh_editor_panel.hpp"
#include "mesh_edit.hpp"
#include "mesh_visibility.hpp"
#include "sprite_editor_panel.hpp"
#include "dock_host.hpp"
#include "input_script.hpp"
#include "view_overlays.hpp"
#include "settings_model.hpp"
#include "ui_style.hpp"
#include "pointer_guard.hpp"
#include "config_preset.hpp"     // presets de configuracao (Settings, topo) e config por cena
#include "tooltip.hpp"           // balao de ajuda (Settings e Scenes)
#include "usability_hints.hpp"   // ConfirmArm: confirmacao em dois cliques do Delete
#include <mutex>

// Estado do botao esquerdo visto pelo editor (pointer_guard.hpp): detecta soltura perdida.
static editor::pointer_guard::State gPointerGuard;


#include <SDL3/SDL.h>

#include <algorithm>
#include <functional>
#include <unordered_map>
#include <chrono>
#include <cmath>
#include <memory>
#include <exception>
#include <new>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace {

using editor::Editor;
using editor::T;
using editor::F;
using editor::W;
namespace ed_ = editor;

// Lista (caminhos relativos ao projeto) os assets de um tipo, para os menus de escolha do Inspector.
// Cache por tipo: a varredura recursiva so roda ao mudar a pasta de Assets, ao haver operacao de arquivo
// (ed_::assetsRevision) ou a cada 2 s. Antes rodava a cada abertura de combo.
std::vector<std::string> assetsOfKind(const Editor& ed, ed_::AssetKind kind) {
  struct Cache { unsigned rev = ~0u; double t = -1e9; std::string root; std::vector<std::string> list; };
  static Cache caches[8];
  const size_t slot = static_cast<size_t>(kind) < 8 ? static_cast<size_t>(kind) : 7;
  Cache& c = caches[slot];
  const std::string root = ed.project.assetsDir().string();
  const double now = static_cast<double>(SDL_GetTicks()) / 1000.0;
  if (c.rev == ed_::assetsRevision() && c.root == root && now - c.t < 2.0) return c.list;
  c.rev = ed_::assetsRevision(); c.t = now; c.root = root; c.list.clear();
  std::error_code ec;
  if (!std::filesystem::exists(ed.project.assetsDir(), ec)) return c.list;
  for (auto& e : std::filesystem::recursive_directory_iterator(ed.project.assetsDir(), std::filesystem::directory_options::skip_permission_denied, ec)) {
    if (c.list.size() >= 500) break;
    if (e.is_regular_file(ec) && ed_::kindOf(e.path(), false) == kind) c.list.push_back(ed.project.relative(e.path()));
  }
  std::sort(c.list.begin(), c.list.end());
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

// Menu "+ Create": os objetos na ordem de editor::hierarchy_panel::kCreateLabels (10 = Particle, 11 = Particle (fire)).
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
        if (w.has<ed_::Inactive>(e)) w.remove<ed_::Inactive>(e);
        else w.add<ed_::Inactive>(e, ed_::Inactive{});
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
  // A lista acompanha a pasta de cenas: reconfere a cada 2 s e quando os assets mudam (cena criada ou apagada fora do editor).
  static unsigned scenesRev = ~0u;
  static double scenesAt = -1e9;
  const double scenesNow = static_cast<double>(SDL_GetTicks()) / 1000.0;
  // No Play a conferencia periodica para: sao ~6-11 ms de disco de uma vez, um quadro perdido a cada 2 s.
  const bool recheck = ed.sceneList.empty() || scenesRev != ed_::assetsRevision() || (!ed.playing && scenesNow - scenesAt >= 2.0);
  if (recheck) {
    scenesRev = ed_::assetsRevision();
    scenesAt = scenesNow;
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
  static double listedAt = -1e9;
  static std::filesystem::path kitRoot;
  // Arquivos de apoio do VS Code + estrutura de pastas: uma vez por raiz de projeto (nunca por quadro!).
  if (kitRoot != ed.project.root) {
    kitRoot = ed.project.root;
    ed.project.ensure();
    ed_::ensureScriptKit(kitRoot);
    ed_::writeVsCodeSnippets(kitRoot);
  }
  const double now = static_cast<double>(SDL_GetTicks()) / 1000.0;
  const bool stale = listedFolder != s.folder || listedRev != ed_::assetsRevision() || now - listedAt >= 2.0;
  if (stale) {
    std::error_code ec;
    if (!std::filesystem::exists(ed.project.root / s.folder, ec)) s.folder = std::string(AM::kRoot);
    listedFolder = s.folder;
    listedRev = ed_::assetsRevision();
    listedAt = now;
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
      .add(cw.epochOf<ed_::GlobalLight>()).add(cw.epochOf<ed_::CameraComp>()).add(cw.epochOf<ed_::AudioSource>()).add(cw.epochOf<ed_::ToolsComp>())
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
  h.assetChosen = [&ed](ed_::AssetKind, const std::string& rel) {
    if (!rel.empty()) ed.assignAsset(rel);
    ed.lib.invalidate(rel);
  };
  // Materiais (<projeto>/Materials): lista, avisos de recurso nao suportado e "criar a partir do objeto".
  h.materialNames = [&ed] { return editor::material_asset::listNames(ed.project.root.string()); };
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
    tool::World& w = ed.scene.world();
    if (on) { if (w.has<ed_::Inactive>(ed.selected)) w.remove<ed_::Inactive>(ed.selected); }
    else if (!w.has<ed_::Inactive>(ed.selected)) w.tryAdd<ed_::Inactive>(ed.selected, ed_::Inactive{});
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
  h.syncSprite = [&ed] { ed_::syncSpriteMesh(ed.scene.world(), ed.selected); };
  h.saveMaterialAsset = [&ed] {
    if (ed.selectedMaterialPath.empty()) return;
    std::string err;
    if (editor::material_asset::save(ed.project.resolve(ed.selectedMaterialPath).string(), ed.selectedMaterialAsset, err)) {
      ed.materials.poll(ed.project.root.string());
      ed.requestFrame();
    }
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
  info.frameMs = tool::debug().lastFrameMs();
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

// --- Janelas de visualizacao (Scene e Game) -------------------------------------------------------------------


// Janelas Scene e Jogo em SpriteUI (scene_view_panel.hpp, game_view_panel.hpp). O dock_host encaixa as janelas e
// mede a area; o painel desenha imagem, barra e sobreposicoes. Sem a fonte, a
// janela nao aparece (como as outras janelas SpriteUI).
//
// Exemplo: a Scene calcula a selecao e a grade no quadro, o painel desenha e devolve o que o usuario pediu
// (`Requests`), e applySceneRequests aplica no Editor. Assim a regra de edicao fica em um lugar so.
namespace scene_panel = editor::scene_view_panel;
namespace game_panel = editor::game_view_panel;
namespace vm = editor::scene_view_model;
namespace gm = editor::game_view_model;
namespace vo = editor::view_overlays;
using ImageFit = ToolEngine::SpriteUi::Elements::ImageFit;

editor::scene_view_panel::ScenePanel* gScenePanel = nullptr;   // dono: main (unique_ptr)
editor::game_view_panel::GamePanel* gGamePanel = nullptr;
bool gSceneFrame = false;   // a janela Scene foi desenhada neste quadro
bool gGameFrame = false;
editor::mesh_editor_panel::MeshEditorPanel* gMeshPanel = nullptr;   // dono: main (unique_ptr); Mesh Editor (escopo 3)
bool gMeshFrame = false;                                            // a janela Mesh Editor tem Values neste quadro
editor::sprite_editor_panel::SpriteEditorPanel* gSpritePanel = nullptr;   // dono: main (unique_ptr); Sprite Editor (escopo 7)
bool gSpriteFrame = false;                                          // a janela Sprite Editor tem Values neste quadro
editor::sprite_editor_panel::Values gSpriteValues;
editor::mesh_editor_panel::Values gMeshValues;
editor::dock_host::Host* gDock = nullptr;   // dono: main (unique_ptr); docking das janelas SpriteUI
// Janela visivel: o host decide (aberta e aba ativa, ou flutuante). Sem host, vale a flag do Editor.
bool dockShown(editor::dock_host::Kind k, bool open) { return gDock ? gDock->visible(editor::dock_host::idOf(k), open) : open; }
// Registra uma janela no host. `get` devolve o objeto com frameRect/gripRect/setDock/floatAt, ou nullptr.
template <class GetFn>
void addDockWindow(editor::dock_host::Host& host, editor::dock_host::Kind k, std::function<std::string()> title,
                   std::function<bool&()> flag, GetFn get) {
  editor::dock_host::Window w;
  w.id = editor::dock_host::idOf(k);
  w.title = std::move(title);
  w.open = [flag] { return flag(); };
  w.close = [flag] { flag() = false; };
  w.frame = [get]() -> std::optional<ToolEngine::SpriteUi::Rect> {
    auto* p = get();
    if (!p) return std::nullopt;
    return p->frameRect();
  };
  w.grip = [get]() { auto* p = get(); return p ? p->gripRect() : ToolEngine::SpriteUi::Rect{}; };
  w.setDock = [get](std::optional<ToolEngine::SpriteUi::Rect> d) { if (auto* p = get()) p->setDock(d); };
  w.floatAt = [get](ToolEngine::SpriteUi::Vec2 at) { if (auto* p = get()) p->floatAt(at); };
  // Janelas com moldura propria expoem frameState(); as demais (Scenes, Assets) nao redimensionam pela borda.
  w.frameState = [get]() -> editor::window_frame::Frame* {
    auto* p = get();
    if constexpr (requires { p->frameState(); }) {
      return p ? p->frameState() : nullptr;
    } else {
      return nullptr;
    }
  };
  host.add(std::move(w));
}
editor::sui::Box gSceneRect;   // area da janela (pixels da janela)
editor::sui::Box gGameRect;
scene_panel::Values gSceneValues;   // montado no quadro, desenhado em drawViewPanels
game_panel::Values gGameValues;

void beginViewsFrame() { gSceneFrame = gGameFrame = gMeshFrame = gSpriteFrame = false; }

// Entidade <-> id de 64 bits (o painel so guarda o id).
std::uint64_t packEntity(tool::Entity e) { return (static_cast<std::uint64_t>(e.index) << 32) | e.generation; }
tool::Entity unpackEntity(std::uint64_t id) {
  return tool::Entity{static_cast<std::uint32_t>(id >> 32), static_cast<std::uint32_t>(id & 0xffffffffu)};
}

scene_panel::Selection sceneSelection(Editor& ed) {
  scene_panel::Selection s;
  auto& w = ed.scene.world();
  if (!w.alive(ed.selected)) return s;
  const auto* t = w.get<ed_::Transform>(ed.selected);
  if (!t) return s;
  s.present = true;
  s.locked = w.has<ed_::Locked>(ed.selected);
  for (std::size_t i = 0; i < 3; ++i) {
    s.pos[i] = t->pos[i];
    s.rot[i] = t->rot[i];
    s.scale[i] = t->scale[i];
  }
  s.worldPos = ed.worldPos(ed.selected);
  s.world = ed.worldMat(ed.selected);
  const tool::Entity par = ed.parentOf(ed.selected);
  s.hasParent = w.alive(par);
  s.parentInv = s.hasParent ? editor::inverseAffine(ed.worldMat(par)) : tool::Mat4{};
  return s;
}

// Objeto sob o mouse: raio; sem acerto, o centro mais proximo (luzes, cameras, vazios). Mesma regra de antes.
tool::Entity pickSceneAt(Editor& ed, const tool::Camera& cam, editor::sui::Box img, vm::Pixel mp) {
  const editor::Px origin{img.x, img.y}, size{img.w, img.h}, at{mp.x, mp.y};
  tool::Entity hit = editor::pickByRay(ed, editor::rayFromScreen(cam, origin, size, at));
  if (ed.scene.world().alive(hit)) return hit;
  const vm::Projection proj = vm::Projection::make(cam, {img.x, img.y, img.w, img.h});
  float best = 28.f;
  ed.scene.world().eachEntity([&](tool::Entity e) {
    const auto* t = ed.scene.world().get<ed_::Transform>(e);
    if (!t) return;
    if (ed.hiddenByIsolation(e)) return;   // Node: fora do isolamento nao disputa o clique
    const auto* m = ed.scene.world().get<ed_::MeshRenderer>(e);
    if (m && m->shape == 2) return;   // o chao nao disputa o clique
    vm::Pixel sp{};
    if (!proj.point({t->pos[0], t->pos[1], t->pos[2]}, sp)) return;
    const float d = std::hypot(sp.x - mp.x, sp.y - mp.y);
    if (d < best) { best = d; hit = e; }
  });
  return hit;
}

// O que tem sob o mouse na Scene (botao direito): id, nome e marcas do objeto.
scene_panel::Probe sceneProbe(Editor& ed, const tool::Camera& cam, editor::sui::Box img, vm::Pixel p) {
  scene_panel::Probe r;
  const tool::Entity e = pickSceneAt(ed, cam, img, p);
  auto& w = ed.scene.world();
  if (!w.alive(e)) return r;
  r.found = true;
  r.id = packEntity(e);
  if (const auto* nm = w.get<ed_::Name>(e)) r.name = nm->text;
  r.locked = w.has<ed_::Locked>(e);
  r.hidden = w.has<ed_::Inactive>(e);
  return r;
}

// Monta os dados da Scene do quadro: flags, selecao, particulas (abaixo), grade, cortados e icones (acima).
// Regioes do canvas: recalcula a numeracao a partir de pontos e linhas (ver canvas_regions.hpp).
void canvas_regions_refresh(ed_::CanvasComp& c) {
  editor::canvas_regions::refresh(c.regions, c.divisions, c.divisionLines);
  // Cada elemento sabe a regiao onde esta (pelo centro): acompanha quando e movido.
  for (int i = 0; i < c.count && i < ed_::kMaxUi; ++i) {
    ed_::UiElem& it = c.items[i];
    it.region = editor::canvas_regions::regionOfBox(c.regions, it.x, it.y, it.w, it.h);
  }
}

void buildSceneValues(Editor& ed, const tool::Camera& cam, editor::sui::Box img, editor::sui::ViewImage tex, int tw, int th) {
  scene_panel::Values v;
  v.shown = true;
  v.cam = cam;
  v.texture = tex;
  v.texW = static_cast<float>(tw);
  v.texH = static_cast<float>(th);
  v.playing = ed.playing;
  v.paused = ed.paused;
  v.freeFly = ed.freeFly;
  v.ctrlDown = editor::frameInput().ctrl;
  v.showGrid = ed.showGridScene && !ed.sceneGameMode;
  v.showGizmos = ed.showGizmos && !ed.sceneGameMode;
  v.showCulled = ed.showCulled && !ed.sceneGameMode;
  v.showPostFx = ed.showPostInScene;
  v.gameMode = ed.sceneGameMode;
  v.showColliders = ed.sceneInfo.physics.drawColliders;   // botao "Ver collision shape" da barra flutuante
  v.gizmoMode = ed.gizmoMode;
  v.localSpace = ed.gizmoLocal;
  v.snapOn = ed.snapOn;
  v.snapStep = ed.snapStep;
  v.sel = sceneSelection(ed);
  v.canvasEdit = ed.canvasEdit;
  v.divisionAdd = ed.canvasDivisionAdd;
  v.selDivision = ed.selDivision;
  v.divisionLine = ed.divisionLineMode;
  v.dottedLine = ed.dottedLine;
  v.selLine = ed.selLine;
  v.lineFrom = ed.lineFrom;
  // Canvas da UI de jogo: todos seguem para a janela (ela desenha os visiveis); o selecionado ganha destaque.
  ed.scene.world().each<ed_::CanvasComp>([&](tool::Entity e, ed_::CanvasComp& c) {
    scene_panel::Values::CanvasBox cb;
    cb.id = packEntity(e);
    cb.layout = c.layout;
    cb.ref = ed_::kDesignRef;
    cb.selected = ed.selected.index == e.index && ed.selected.generation == e.generation;
    cb.visible = c.showInScene && !ed.scene.world().has<ed_::Inactive>(e);   // "Mostrar na Scene" e o olho da hierarquia
    cb.locked = ed.scene.world().has<ed_::Locked>(e);                        // cadeado: sem mover nem editar
    cb.divisions = c.divisions;
    cb.divisionLines = c.divisionLines;
    canvas_regions_refresh(c);
    cb.regions = c.regions;
    v.canvases.push_back(cb);
    if (cb.selected) v.selCanvas = true;
  });
  vo::buildCanvasPreview(ed, img, v.above);   // previa dos elementos e do fundo do canvas, sobre a cena
  v.probe = [&ed, cam, img](vm::Pixel p) { return sceneProbe(ed, cam, img, p); };
  const vm::Projection proj = vm::Projection::make(cam, {img.x, img.y, img.w, img.h});
  vo::buildParticles(ed, cam, img, ed.selected, v.below);
  if (!ed.sceneGameMode) {
    if (ed.showGridScene) {   // cena 2D: grade no plano XY; 3D: grade no chao (XZ)
      if (ed.sceneView2D || cam.ortho) vo::buildGrid2D(cam, proj, v.grid);   // camera ortografica 2D (nao so a vista 2D do editor)
      else vo::buildGrid(cam, proj, v.grid);
    }
    if (ed.showCulled) vo::buildCulled(ed, proj, img, v.above);
    if (ed.showGizmos) {
      vo::buildSceneIcons(ed, proj, v.above);
      vo::buildPhysics(ed, proj, v.above);
    } else {
      vo::buildPhysics(ed, proj, v.above, true);   // gizmos off: so os objetos com "Ver collision shape" proprio ligado
    }
    float gmx = 0.f, gmy = 0.f;
    SDL_GetMouseState(&gmx, &gmy);
    vo::buildCameraGizmo(cam, img, ed.sceneView2D, {gmx, gmy}, v.above);
  }
  gSceneValues = std::move(v);
}

// Item do menu de contexto da Scene (botao direito sobre um objeto).
void applySceneContext(Editor& ed, scene_panel::CtxAct act, tool::Entity e) {
  auto& w = ed.scene.world();
  if (!w.alive(e)) return;
  const bool locked = w.has<ed_::Locked>(e), hidden = w.has<ed_::Inactive>(e);
  switch (act) {
    case scene_panel::CtxAct::Inspector: ed.showInspector = true; break;
    case scene_panel::CtxAct::Focus: ed.focusOn(e); break;
    case scene_panel::CtxAct::Duplicate: ed.selected = ed.duplicate(e); break;
    case scene_panel::CtxAct::Delete:
      if (locked) ed.statusLine = T("Object is locked: unlock it (padlock) before deleting.");
      else ed.destroy(e);
      break;
    case scene_panel::CtxAct::SnapToContact:
      if (!locked && !snapToContact(ed, e)) ed.statusLine = T("Nothing to snap to here");
      break;
    case scene_panel::CtxAct::ToggleHidden:
      if (hidden) w.remove<ed_::Inactive>(e); else w.add<ed_::Inactive>(e, ed_::Inactive{});
      break;
    case scene_panel::CtxAct::ToggleLocked:
      if (locked) w.remove<ed_::Locked>(e); else w.add<ed_::Locked>(e, ed_::Locked{});
      break;
  }
}

// Pedidos da Scene: aplicados no Editor com as mesmas regras de antes (botoes, flags, arrasto, menu de contexto).
void applySceneRequests(Editor& ed, const scene_panel::Requests& r) {
  auto& w = ed.scene.world();
  if (r.close) ed.showScene = false;
  if (r.help) editor::openHelp("scene");
  if (r.playToggle) { if (ed.playing) ed.stopPlay(); else ed.startPlay(); }
  if (r.pauseToggle) ed.paused = !ed.paused;
  if (r.stepOnce) ed.stepOnce = true;
  if (r.grid) ed.showGridScene = *r.grid;
  if (r.gizmos) ed.showGizmos = *r.gizmos;
  if (r.culled) ed.showCulled = *r.culled;
  if (r.postFx) ed.showPostInScene = *r.postFx;
  if (r.gameMode) { ed.sceneGameMode = *r.gameMode; ed.sceneTex.w = 0; }
  if (r.colliders) { ed.sceneInfo.physics.drawColliders = *r.colliders; ed.settingsDirty = true; }   // marca a cena como modificada
  if (r.gizmoMode) ed.gizmoMode = *r.gizmoMode;
  if (r.localSpace) ed.gizmoLocal = *r.localSpace;
  if (r.snapOn) ed.snapOn = *r.snapOn;
  if (r.snapStep) ed.snapStep = *r.snapStep;
  if (r.canvasEdit) ed.canvasEdit = *r.canvasEdit;
  if (r.divisionAdd) ed.canvasDivisionAdd = *r.divisionAdd;
  if (r.selDivision) ed.selDivision = *r.selDivision;
  if (r.divisionLine) ed.divisionLineMode = *r.divisionLine;
  if (r.dottedLine) ed.dottedLine = *r.dottedLine;
  if (r.selLine) ed.selLine = *r.selLine;
  if (r.lineFrom) ed.lineFrom = *r.lineFrom;
  if (r.line) {
    const tool::Entity ce = unpackEntity(r.line->id);
    if (w.alive(ce) && !w.has<ed_::Locked>(ce)) {   // canvas travado nao muda
      if (auto* c = w.get<ed_::CanvasComp>(ce)) {
        using Op = scene_panel::Requests::LineOp;
        if (r.line->op == Op::Pick) {
          if (ed.lineFrom < 0) {
            ed.lineFrom = static_cast<int>(r.line->index);
          } else {
            editor::canvas_division::addLine(c->divisions, c->divisionLines, static_cast<std::size_t>(ed.lineFrom), r.line->index, ed.dottedLine);
            canvas_regions_refresh(*c);
            ed.lineFrom = -1;
          }
        } else {
          editor::canvas_division::removeLine(c->divisionLines, r.line->index);
          canvas_regions_refresh(*c);
          ed.selLine = -1;
        }
      }
    }
  }
  if (r.division) {
    const tool::Entity ce = unpackEntity(r.division->id);
    if (w.alive(ce) && !w.has<ed_::Locked>(ce)) {
      if (auto* c = w.get<ed_::CanvasComp>(ce)) {
        using Op = scene_panel::Requests::DivisionOp;
        if (r.division->op == Op::Add) {
          editor::canvas_division::add(c->divisions, r.division->x, r.division->y);
          canvas_regions_refresh(*c);
        } else if (r.division->op == Op::Move) {
          editor::canvas_division::move(c->divisions, r.division->index, r.division->x, r.division->y);
          canvas_regions_refresh(*c);
        } else {
          editor::canvas_division::remove(c->divisions, c->divisionLines, r.division->index);
          canvas_regions_refresh(*c);
          ed.selDivision = -1;
          ed.selLine = -1;
          ed.lineFrom = -1;
        }
      }
    }
  }
  if (r.canvasDrag) {
    const tool::Entity ce = unpackEntity(r.canvasDrag->id);
    if (w.alive(ce) && !w.has<ed_::Locked>(ce)) {
      if (auto* c = w.get<ed_::CanvasComp>(ce)) {
        editor::canvas_edit::drag(c->layout, r.canvasDrag->grip, r.canvasDrag->dx, r.canvasDrag->dy, r.canvasDrag->ppu);
      }
    }
  }
  if (r.select && w.alive(unpackEntity(*r.select))) ed.selected = unpackEntity(*r.select);
  if (w.alive(ed.selected)) {
    if (auto* t = w.get<ed_::Transform>(ed.selected)) {
      for (std::size_t i = 0; i < 3; ++i) {
        // Cena 2D: o gizmo trabalha no plano XY. Move e escala nao mexem em Z (a profundidade fica);
        // rotacao so muda Z (gira o sprite no plano, em volta do eixo perpendicular a tela).
        if (r.pos && !(ed.sceneView2D && i == 2)) t->pos[i] = (*r.pos)[i];
        if (r.rot && (!ed.sceneView2D || i == 2)) t->rot[i] = (*r.rot)[i];
        if (r.scale && !(ed.sceneView2D && i == 2)) t->scale[i] = (*r.scale)[i];
      }
    }
  }
  if (r.snapToContact && !snapToContact(ed, ed.selected)) ed.statusLine = T("Nothing to snap to here");
  if (r.ctx) applySceneContext(ed, r.ctx->first, unpackEntity(r.ctx->second));
}

void applyGameRequests(Editor& ed, const game_panel::Requests& r) {
  if (r.close) ed.showGame = false;
  if (r.help) editor::openHelp("game");
  if (r.playToggle) { if (ed.playing) ed.stopPlay(); else ed.startPlay(); }
  if (r.pauseToggle) ed.paused = !ed.paused;
  if (r.stepOnce) ed.stepOnce = true;
  for (const std::string& a : r.uiActions) ed.uiEvents.push_back(a);
}

// Teclas do menu da Scene: W, E, R trocam o modo do gizmo; Q alterna mundo e local. A regra fica em scene_transform_menu.
void sceneMenuKeys(Editor& ed) {
  namespace stm = editor::scene_transform_menu;
  const std::pair<SDL_Scancode, stm::Action> keys[] = {
      {SDL_SCANCODE_W, stm::Action::Move}, {SDL_SCANCODE_E, stm::Action::Rotate}, {SDL_SCANCODE_R, stm::Action::Scale}, {SDL_SCANCODE_Q, stm::Action::ToggleSpace}};
  const editor::FrameInput& in = editor::frameInput();
  for (const auto& [key, action] : keys) {
    if (in.pressed[key]) stm::applyAction(action, ed.gizmoMode, ed.gizmoLocal);
  }
}

// Teclado e navegacao da Scene. Alt = navegacao livre (WASD); fora dela, W/E/R/Q mudam o menu do gizmo e o botao
// direito/meio movem a camera. Quem consome o clique no gizmo e o painel, entao aqui so vale fora do arrasto.
void sceneKeysAndNavigation(Editor& ed, bool hovered, const tool::Camera& cam, editor::sui::Box img) {
  editor::FrameInput& in = editor::frameInput();
  const bool typing = in.typing;
  const bool focused = hovered;
  if (!typing && focused && in.pressed[SDL_SCANCODE_LALT]) { ed.toggleFreeFly(); ed.flyChanged = true; }
  // Clique no gizmo de orientacao da camera (X/-X/Y/-Y/Z/-Z/Persp): alinha a camera instantaneamente.
  if (hovered && !ed.sceneGameMode && in.clicked[0] && !gScenePanel->dragging()) {
    float cmx = 0.f, cmy = 0.f;
    SDL_GetMouseState(&cmx, &cmy);
    const auto snap = vo::hitCameraGizmo(cam, img, {cmx, cmy});
    if (snap != vo::CameraAxisSnap::None) {
      constexpr float kHalfPi = 1.5707963f;
      constexpr float kPi = 3.14159265f;
      if (ed.freeFly) { ed.toggleFreeFly(); ed.flyChanged = true; }
      switch (snap) {
        case vo::CameraAxisSnap::PosX: ed.sceneView2D = false; ed.yaw =  kHalfPi; ed.pitch =  0.f;   break;
        case vo::CameraAxisSnap::NegX: ed.sceneView2D = false; ed.yaw = -kHalfPi; ed.pitch =  0.f;   break;
        case vo::CameraAxisSnap::PosY: ed.sceneView2D = false; ed.yaw =  0.f;     ed.pitch =  1.48f; break;
        case vo::CameraAxisSnap::NegY: ed.sceneView2D = false; ed.yaw =  0.f;     ed.pitch = -1.48f; break;
        case vo::CameraAxisSnap::PosZ: ed.sceneView2D = false; ed.yaw =  0.f;     ed.pitch =  0.f;   break;
        case vo::CameraAxisSnap::NegZ: ed.sceneView2D = false; ed.yaw =  kPi;     ed.pitch =  0.f;   break;
        case vo::CameraAxisSnap::Toggle2D: ed.sceneView2D = !ed.sceneView2D; break;
        default: break;
      }
      ed.requestFrame();
      return;
    }
  }
  if (ed.freeFly) {
    if (in.pressed[SDL_SCANCODE_ESCAPE]) { ed.toggleFreeFly(); ed.flyChanged = true; return; }
    ed.flyLook(ed.mouseDX, ed.mouseDY);
    ed.mouseDX = ed.mouseDY = 0.f;
    auto key = [&in](SDL_Scancode k) { return in.down(k) ? 1.f : 0.f; };
    ed.flyMove(in.dt, key(SDL_SCANCODE_W) - key(SDL_SCANCODE_S), key(SDL_SCANCODE_D) - key(SDL_SCANCODE_A), key(SDL_SCANCODE_E) - key(SDL_SCANCODE_Q), in.shift);
    if (in.wheel != 0.f) ed.flySpeed = std::clamp(ed.flySpeed * (1.f + in.wheel * 0.15f), 0.5f, 500.f);
    return;
  }
  if (!typing && focused) sceneMenuKeys(ed);
  // O arrasto da camera so vale se o botao foi pressionado DENTRO desta vista (um clique que vem de outro painel
  // nao gira a camera sozinho).
  static bool navRight = false, navMid = false;
  if (hovered && in.clicked[2]) navRight = true;
  if (hovered && in.clicked[1]) navMid = true;
  if (!in.held[2]) navRight = false;
  if (!in.held[1]) navMid = false;
  if (!hovered || gScenePanel->dragging()) return;
  if (navRight && in.held[2]) {
    ed.yaw -= in.mdx * 0.008f;
    ed.pitch = std::clamp(ed.pitch + in.mdy * 0.008f, -1.5f, 1.5f);
  }
  if (navMid && in.held[1]) {
    const tool::Camera sceneCam = ed.sceneCamera();
    const tool::Vec3 f = tool::normalize(sceneCam.target - sceneCam.eye), r = tool::normalize(tool::cross(f, {0, 1, 0})), u = tool::cross(r, f);
    const float k = ed.dist * 0.0016f;
    ed.target = ed.target - r * (in.mdx * k) + u * (in.mdy * k);
  }
  // [AI-PARAM] Limite de afastamento da camera da Scene: 5000m (antes 200m impedia navegar terrenos grandes).
  ed.dist = std::clamp(ed.dist - in.wheel * ed.dist * 0.1f, 0.5f, 5000.f);
}

// Textura da Scene: renderiza (ou reusa, com a cena ociosa) no tamanho da imagem.
editor::sui::ViewImage updateSceneTexture(Editor& ed, SDL_Renderer* sdl, const tool::Camera& cam, int w, int h, int& tw, int& th) {
  const float scaleNow = ed.renderScaleNow();   // escala efetiva: slider, ou a do modo de qualidade do FSR
  const int rw = std::max(64, static_cast<int>(static_cast<float>(w) * scaleNow));
  const int rh = std::max(36, static_cast<int>(static_cast<float>(h) * scaleNow));
  const bool soft = ed.softScaling();   // upscaling/AA por software: a textura tem o tamanho da janela
  const bool fsr = ed.fsr1Usable();     // FSR 1 / FSR 4 na GPU: amplia na GPU para w x h
  tw = (soft || fsr) ? w : rw;
  th = (soft || fsr) ? h : rh;
  const bool reuse = ed.viewsIdle() && ed.viewImageKept(ed.sceneTex) && ed.sceneTex.w == tw && ed.sceneTex.h == th;
  if (!reuse) {
    // FSR 1 (GPU): a imagem volta ja ampliada para w x h; viewOutW/H diz o tamanho real do buffer devolvido.
    ed.fsrOutW = fsr ? w : 0; ed.fsrOutH = fsr ? h : 0;
    tool::Camera useCam = cam;
    std::uint64_t layerMask = ~0ull;
    tool::PostFx gameFx = ed.sceneInfo.render.post;
    const tool::PostFx* fxPtr = ed.showPostInScene ? &ed.sceneInfo.render.post : nullptr;
    if (ed.sceneGameMode) {
      const auto pcams = ed.principalCameras();
      if (!pcams.empty()) {
        if (const auto* cc = ed.scene.world().get<ed_::CameraComp>(pcams[0])) {
          layerMask = cc->layerMask;
          gameFx = tool::combinePostFx(ed.sceneInfo.render.post, cc->post);
          const tool::Camera gc = ed.cameraFor(pcams[0]);
          useCam.fovY = gc.fovY;
          useCam.nearZ = gc.nearZ;
          useCam.farZ = gc.farZ;
        }
      }
      fxPtr = &gameFx;
    }
    const tool::u8* raw = ed.renderView(useCam, rw, rh, !ed.sceneGameMode, editor::Zone::SceneRender, fxPtr, 0, layerMask);
    ed.fsrOutW = ed.fsrOutH = 0;
    if (!raw && !ed.lastGpuViewTex.isNull()) {
      ed.attachView(ed.sceneTex, 0);
      tw = ed.viewOutW; th = ed.viewOutH;
    } else if (raw) {
      const tool::u8* pixels = soft ? ed.finishView(ed.sceneUp, raw, ed.viewOutW, ed.viewOutH, w, h) : raw;
      if (!ed.sceneTex.uploadIfNew(sdl, pixels, tw, th, soft ? 0 : ed.viewSerial)) ++ed.viewUploadsSkipped;   // SDL_Texture, ou textura dinamica do Diligent no modo UI GPU
    }
  }
  return ed.sceneTex.image(soft || ed.pixelFilter);   // filtro: vizinho mais proximo (pixel filter / ampliacao por software) ou linear
}

void drawSceneSui(Editor& ed, SDL_Renderer* sdl) {
  // A janela (moldura, titulo, X, "?") e do painel SpriteUI: aqui so pegamos a area da cena e montamos os Values.
  int winW = 0, winH = 0;
  SDL_GetWindowSize(editor::sui::UiWindowOf(sdl), &winW, &winH);
  if (winW <= 0 || winH <= 0) return;
  gSceneFrame = true;
  gSceneRect = gScenePanel->prepare(static_cast<float>(winW), static_cast<float>(winH));
  const editor::sui::Box img = scene_panel::imageArea(gSceneRect);
  const tool::Camera cam = ed.sceneCamera();
  // A Scene so e "sob o mouse" se nenhuma outra janela solta cobre o ponteiro. Sem isso, rolar uma barra de uma janela
  // por cima da cena tambem dava zoom na camera (a roda ficava acumulada para a navegacao da Scene).
  float mouseX = 0.f, mouseY = 0.f;
  SDL_GetMouseState(&mouseX, &mouseY);
  const bool coveredByWindow = gDock && gDock->floatingAt({mouseX, mouseY}, editor::dock_host::idOf(editor::dock_host::Kind::Scene));
  sceneKeysAndNavigation(ed, gScenePanel->hovered() && !coveredByWindow, cam, img);
  if (gScenePanel->hovered() && !coveredByWindow) ed.rtFocusView = 0;   // RT so na vista em foco (editor_state.hpp rtViewShouldTrace)
  int tw = 0, th = 0;
  int vw = std::clamp(static_cast<int>(img.w), 64, 1920), vh = std::clamp(static_cast<int>(img.h), 64, 1080);
  if (ed.viewPolicyViews > 0) editor::viewBudgetSize(ed.viewPolicyViews, img.w, img.h, vw, vh);   // tamanho interno fixo; o picking usa o retangulo do painel (img), nao este
  editor::sui::ViewImage tex = updateSceneTexture(ed, sdl, cam, vw, vh, tw, th);
  buildSceneValues(ed, cam, img, tex, tw, th);
}

// Textura de uma camera do jogo: renderiza (ou reusa) e sobe para o SDL_Texture da celula.
editor::sui::ViewImage updateGameTexture(Editor& ed, SDL_Renderer* sdl, std::size_t i, const tool::Camera& cam, const tool::PostFx& fx,
                               int w, int h, int rw, int rh, bool soft, bool fsr, int& tw, int& th, std::uint64_t layerMask = ~0ull) {
  tw = (soft || fsr) ? w : rw;
  th = (soft || fsr) ? h : rh;
  const bool reuse = ed.viewsIdle() && ed.viewImageKept(ed.gameTex[i]) && ed.gameTex[i].w == tw && ed.gameTex[i].h == th;
  if (!reuse) {
    ed.fsrOutW = fsr ? w : 0; ed.fsrOutH = fsr ? h : 0;   // FSR 1 (GPU), ver updateSceneTexture
    const tool::u8* raw = ed.renderView(cam, rw, rh, false, editor::Zone::GameRender, &fx, i, layerMask);
    ed.fsrOutW = ed.fsrOutH = 0;
    if (!raw && !ed.lastGpuViewTex.isNull()) {
      ed.attachView(ed.gameTex[i], 1 + static_cast<int>(std::min<std::size_t>(i, 1)));
      tw = ed.viewOutW; th = ed.viewOutH;
    } else if (raw) {
      const tool::u8* pixels = soft ? ed.finishView(ed.gameUp[i], raw, ed.viewOutW, ed.viewOutH, w, h) : raw;
      if (!ed.gameTex[i].uploadIfNew(sdl, pixels, tw, th, soft ? 0 : ed.viewSerial)) ++ed.viewUploadsSkipped;   // soft: o AA/ampliacao pode mudar sem quadro novo
    }
  }
  return ed.gameTex[i].image(soft || ed.pixelFilter);
}

// Uma celula (uma camera principal): imagem, grade e sobreposicoes. Com resolucao fixa, a imagem ocupa so o
// retangulo de letreiro dentro da celula (sem barras pretas no desenho, o painel faz o Contain).
void buildGameCell(Editor& ed, SDL_Renderer* sdl, std::size_t i, tool::Entity e, const gm::Rect& cell, bool fill, game_panel::Cell& out) {
  auto* t = ed.scene.world().get<ed_::Transform>(e);
  auto* c = ed.scene.world().get<ed_::CameraComp>(e);
  if (!t || !c) return;
  int w = std::clamp(static_cast<int>(cell.w), 32, 1920), h = std::clamp(static_cast<int>(cell.h), 32, 1080);
  if (ed.viewPolicyViews > 0) editor::viewBudgetSize(ed.viewPolicyViews, cell.w, cell.h, w, h);   // idem Scene: tamanho interno por contagem de vistas
  const float scaleNow = ed.renderScaleNow();   // escala efetiva (ver updateSceneTexture)
  int rw = std::max(32, static_cast<int>(static_cast<float>(w) * scaleNow));
  int rh = std::max(18, static_cast<int>(static_cast<float>(h) * scaleNow));
  const bool fixedRes = !fill && ed.fixedRes(rw, rh);   // resolucao fixa: a imagem mantem a proporcao (Contain)
  const tool::Camera cam = ed.cameraFor(e);
  const tool::PostFx fx = tool::combinePostFx(ed.sceneInfo.render.post, c->post);
  int tw = 0, th = 0;
  out.texture = updateGameTexture(ed, sdl, i, cam, fx, w, h, rw, rh, ed.softScaling() && !fixedRes, ed.fsr1Usable() && !fixedRes, tw, th, c->layerMask);
  out.box = cell;
  out.texW = static_cast<float>(fixedRes ? rw : tw);
  out.texH = static_cast<float>(fixedRes ? rh : th);
  out.fit = fixedRes ? ImageFit::Contain : ImageFit::Stretch;
  const gm::Rect img = fixedRes ? gm::letterbox(cell, static_cast<float>(rw), static_cast<float>(rh)) : cell;
  const editor::sui::Box imgBox{img.x, img.y, img.w, img.h};
  vo::buildParticles(ed, cam, imgBox, tool::Entity{}, out.overlay);
  // Hover e pressionado dos botoes valem sempre (padrao do elemento); a acao so dispara durante o Play (game_view_panel.hpp).
  vo::buildUi(ed, e, imgBox, true, gGamePanel->hoverHit(i), gGamePanel->pressedHit(i), out);
}

void drawGameSui(Editor& ed, SDL_Renderer* sdl, bool player) {
  editor::sui::Box rect{};
  if (player) {   // jogo exportado (--player): janela cheia, sem barra e sem moldura
    int winW = 0, winH = 0;
    SDL_GetWindowSize(editor::sui::UiWindowOf(sdl), &winW, &winH);
    if (winW <= 0 || winH <= 0) return;
    rect = {0.f, 0.f, static_cast<float>(winW), static_cast<float>(winH)};
    gGamePanel->setBody(rect);
  } else {   // janela SpriteUI com moldura (dock, arraste e X): o painel devolve a area do corpo
    int winW = 0, winH = 0;
    SDL_GetWindowSize(editor::sui::UiWindowOf(sdl), &winW, &winH);
    if (winW <= 0 || winH <= 0) return;
    rect = gGamePanel->prepare(static_cast<float>(winW), static_cast<float>(winH));
  }
  gGameFrame = true;
  gGameRect = rect;
  if (gGamePanel->hovered() || player) ed.rtFocusView = 1;
  const editor::sui::Box area = player ? rect
      : editor::sui::Box{rect.x, rect.y + game_panel::kToolbarH, rect.w, std::max(0.f, rect.h - game_panel::kToolbarH)};
  const auto cams = ed.principalCameras();
  game_panel::Values v;
  v.shown = true;
  v.player = player;
  v.playing = ed.playing;
  v.paused = ed.paused;
  if (cams.empty()) {
    v.message = T("No camera has the 'Principal' tag. Create a camera (Hierarchy > + Create > Main Camera) or tick 'Principal' on a camera in the Inspector.");
  } else {
    const std::size_t n = std::min<std::size_t>(2, cams.size());
    const bool vertical = ed.sceneInfo.splitVertical;
    v.cameraLabel = F("Principal cameras: %zu%s", cams.size(), cams.size() >= 2 ? (vertical ? " (vertical split)" : " (horizontal split)") : "");
    const std::vector<gm::Rect> cells = gm::splitCells({area.x, area.y, area.w, area.h}, n, vertical, 2.f);
    const bool fill = n == 2 && ed.sceneInfo.splitFill;   // split "preencher": cada metade usa a propria area
    for (std::size_t i = 0; i < n; ++i) {
      game_panel::Cell out;
      buildGameCell(ed, sdl, i, cams[i], cells[i], fill, out);
      v.cells.push_back(std::move(out));
    }
  }
  gGameValues = std::move(v);
}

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

// Arestas unicas da malha, em cache por (ponteiro, revisao, quantidade de triangulos).
const std::vector<std::pair<tool::u32, tool::u32>>& meshEdgesOf(Editor& ed, const tool::Mesh& m) {
  const std::size_t tris = m.idx.size() / 3;
  if (ed.meshEdgesOf != &m || ed.meshEdgesRev != m.revision || ed.meshEdgesTris != tris) {
    ed.meshEdges = editor::mesh_editor_panel::uniqueEdges(m.idx);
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
        // P3a: gizmo no pivo da selecao (so com vertices selecionados). A area da imagem usa o ajuste Conter, como o overlay.
        if (v.hasMesh && std::any_of(vmask.begin(), vmask.end(), [](std::uint8_t f) { return f != 0; })) {
          namespace sv = editor::scene_view_model;
          const tool::Mat4 wm = ed.worldMat(sel);
          const tool::Vec3 piv = wm.transformPoint(editor::mesh_edit::computePivot(*mesh, vmask, static_cast<editor::mesh_edit::PivotMode>(ed.meshPivotMode)));
          const float fit = std::min(body.w / v.texW, body.h / v.texH);
          v.gizmoOk = true;
          v.gizmoMode = ed.meshGizmoMode;
          v.gizmoLocal = ed.gizmoLocal;
          v.gizmo.origin = piv;
          v.gizmo.len = sv::axisLength(piv, cam.eye);
          v.gizmo.axes = ed.gizmoLocal ? sv::localAxes(wm) : sv::worldAxes();
          v.cam = cam;
          v.area = {body.x + (body.w - v.texW * fit) * 0.5f, body.y + (body.h - v.texH * fit) * 0.5f, v.texW * fit, v.texH * fit};
        }
      }
    }
  }
  gMeshValues = std::move(v);
}

// Pedidos do Mesh Editor: troca de modo, orbita, zoom, o X da moldura (fecha a janela e a flag) e a selecao por clique.
// Clique sem Ctrl/Shift substitui a selecao; no vazio limpa; Ctrl/Shift alterna o elemento.
// Operacoes de malha (D01): extrudir, desfazer, refazer e salvar. Cada operacao grava um OBJ novo em Meshes/edit/ e
// aponta o MeshRenderer para ele (o caminho ja e o do modelo importado). Ver editor::mesh_edit e meshHist.
constexpr float kMeshExtrudeStep = 0.25f;   // unidades da malha (antes da escala do objeto)

// (meshEditRel, setMeshModel, meshEditEnsureBase, meshEditCommit e meshStep foram para editor_state.hpp: P3a, para o selftest.)
void meshExtrude(Editor& ed) {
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
    editor::meshPolyCommit(ed, e, editor::mesh_poly::fromMesh(next), nullptr);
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
  ed.requestFrame();
}

void applyMeshRequests(Editor& ed, const editor::mesh_editor_panel::Requests& r) {
  namespace mp = editor::mesh_editor_panel;
  namespace me = editor::mesh_edit;
  namespace mpoly = editor::mesh_poly;
  // Operador modal (Q-223): janela fechada ou outro objeto selecionado cancela; senao o painel so manda mouse/teclas/fim.
  if (ed.meshOp.kind && (!ed.showEditMesh || !(ed.selected == ed.meshRingOwner))) editor::meshOpEnd(ed, false);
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
        const auto vmask = me::selectedVertexMask(m, mode, ed.meshSel[mode], meshEdgesOf(ed, m));
        const float step = (r.action == mp::kActMovePos ? 0.2f : -0.2f);
        return me::translateVertices(m, vmask, {0.f, step, 0.f}, ed.meshSnapOn ? 0.25f : 0.f, ed.meshMirrorAxis);
      });
      break;
    case mp::kActRotatePos:
      meshMutate(ed, "Mesh Editor: rotated selection 15 deg.", nullptr, [&](tool::Mesh& m) {
        const auto vmask = me::selectedVertexMask(m, mode, ed.meshSel[mode], meshEdgesOf(ed, m));
        const tool::Vec3 piv = me::computePivot(m, vmask, static_cast<me::PivotMode>(ed.meshPivotMode));
        return me::rotateVertices(m, vmask, 1, 15.f, piv);
      });
      break;
    case mp::kActScaleUp: case mp::kActScaleDown:
      meshMutate(ed, "Mesh Editor: scaled selection.", nullptr, [&](tool::Mesh& m) {
        const auto vmask = me::selectedVertexMask(m, mode, ed.meshSel[mode], meshEdgesOf(ed, m));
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
  ed.meshYaw += r.orbitX * 0.01f;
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

// Desenha o Mesh Editor na passada do dock em que ele esta (acoplado ou flutuante); fora dela, nao toca no painel.
void drawMeshPass(Editor& ed, SDL_Renderer* sdl, bool onThisPass) {
  if (!gMeshPanel || !onThisPass) return;
  const editor::mesh_editor_panel::Values none;
  editor::mesh_editor_panel::Requests req;
  if (!gMeshPanel->draw(sdl, gMeshFrame ? gMeshValues : none, req)) tool::logError(std::string("Mesh Editor SpriteUI render failed: ") + SDL_GetError());
  applyMeshRequests(ed, req);
}

// Fatiamento por alfa do Sprite Editor (escopo 7, A3): regioes opacas da imagem do sprite. Limite de opacidade 128 e
// area minima de 4 pixels (descarta pixel solto). Cache pelo caminho da imagem: so recalcula quando ela muda.
constexpr std::uint8_t kSpriteAlphaThreshold = 128;
constexpr int kSpriteMinRegion = 4;
std::vector<editor::sprite_slicing::Rect> gSpriteRegions;
std::string gSpriteRegionsPath;

void refreshSpriteRegions(const tool::Texture& t, const char* path) {
  if (gSpriteRegionsPath == path) return;
  gSpriteRegions = editor::sprite_slicing::alphaSlices(t.rgba, static_cast<int>(t.w), static_cast<int>(t.h), kSpriteAlphaThreshold, kSpriteMinRegion);
  gSpriteRegionsPath = path;
}

// Indice da regiao que e o frame atual do sprite (-1 se o frame e uma celula da grade ou nenhuma regiao bate).
int frameRegionOf(const ed_::SpriteRenderer& sp, const tool::Texture& t) {
  if (!sp.useUvRect || t.w == 0 || t.h == 0) return -1;
  const float w = static_cast<float>(t.w), h = static_cast<float>(t.h);
  for (std::size_t i = 0; i < gSpriteRegions.size(); ++i) {
    const auto& r = gSpriteRegions[i];
    const float eps = 1e-4f;
    if (std::fabs(sp.uvRect[0] - r.x / w) < eps && std::fabs(sp.uvRect[1] - r.y / h) < eps &&
        std::fabs(sp.uvRect[2] - (r.x + r.w) / w) < eps && std::fabs(sp.uvRect[3] - (r.y + r.h) / h) < eps)
      return static_cast<int>(i);
  }
  return -1;
}

// Q-216: imagem em edicao no Sprite Editor: a do Sprite selecionado ou, sem Sprite, o documento proprio (spriteFreeImage).
std::string spriteDocRel(Editor& ed) {
  const tool::Entity sel = ed.selected;
  const ed_::SpriteRenderer* sp = ed.scene.world().alive(sel) ? ed.scene.world().get<ed_::SpriteRenderer>(sel) : nullptr;
  return sp ? std::string(sp->texturePath()) : ed.spriteFreeImage;
}

// Copia editavel da pintura lida do ARQUIVO (loadImageFile): a textura da biblioteca pode estar comprimida (BC1/BC3) e
// pintar sobre ela estragaria o PNG. Falha lembrada por 1 s para nao reler o disco todo quadro.
bool loadSpritePaintSource(Editor& ed, const std::string& rel, const std::string& full) {
  static std::string failedRel;
  static std::chrono::steady_clock::time_point failedAt;
  if (failedRel == rel && std::chrono::steady_clock::now() - failedAt < std::chrono::seconds(1)) return false;
  tool::Texture t;
  std::string err;
  if (!editor::loadImageFile(full, t, &err) || !t.hasRgba()) { failedRel = rel; failedAt = std::chrono::steady_clock::now(); return false; }
  failedRel.clear();
  return editor::sprite_paint::begin(ed.spritePaint, rel, static_cast<int>(t.w), static_cast<int>(t.h), t.rgba);
}

// Sprite Editor (plano 43, escopo 7): a imagem do sprite selecionado com a grade da folha. A imagem vem do cache de
// imagens do projeto (o mesmo dos canvas); o painel devolve escolha de celula, pivo, botoes e o X.
void drawSpriteSui(Editor& ed, SDL_Renderer* sdl) {
  int winW = 0, winH = 0;
  SDL_GetWindowSize(editor::sui::UiWindowOf(sdl), &winW, &winH);
  if (winW <= 0 || winH <= 0) return;
  gSpriteFrame = true;
  gSpritePanel->prepare(static_cast<float>(winW), static_cast<float>(winH));
  editor::sprite_editor_panel::Values v;
  v.shown = true;
  v.pivotMode = ed.spritePivotMode;
  v.alphaMode = ed.spriteAlphaMode;
  v.paintMode = ed.spritePaintMode;
  v.paintTool = static_cast<int>(ed.spritePaint.tool);
  v.brushRound = ed.spritePaint.shape == editor::sprite_paint::BrushShape::Round;
  v.brushSize = ed.spritePaint.size;
  v.fillTolerance = ed.spritePaint.fillTolerance;
  for (int c = 0; c < 4; ++c) v.paintColor[c] = ed.spritePaint.color[c];
  v.snapPixel = ed.spriteSheet.snapPixel;
  v.pivotInPixels = ed.spriteSheet.pivotInPixels;
  v.sheet = &ed.spriteSheet;
  v.warnings = &ed.spriteWarnings;
  v.layers = &ed.spritePaint.layers;
  v.activeLayer = ed.spritePaint.activeLayer;
  v.canUndo = ed.spritePaintMode ? editor::sprite_paint::canUndo(ed.spritePaint) : ed.spriteSheet.canUndo();
  v.canRedo = ed.spritePaintMode ? editor::sprite_paint::canRedo(ed.spritePaint) : ed.spriteSheet.canRedo();
  // Q-213: linha/retangulo em arraste, clipes, fila, preview e pontos nomeados.
  v.shapeFill = ed.spritePaint.shapeFilled;
  v.shapeActive = ed.spritePaint.shapeActive;
  v.shapeKind = ed.spritePaint.tool == editor::sprite_paint::Tool::Rect ? 1 : 0;
  v.shapeX0 = ed.spritePaint.shapeX0; v.shapeY0 = ed.spritePaint.shapeY0; v.shapeX1 = ed.spritePaint.shapeX1; v.shapeY1 = ed.spritePaint.shapeY1;
  for (auto& sl : ed.spriteSheet.slices) editor::sprite_slicing::normalizePivots(sl);   // o principal segue pivotX/pivotY
  v.activePivot = ed.spriteActivePivot;
  v.clips = &ed.spriteClips;
  if (ed.spriteClip >= static_cast<int>(ed.spriteClips.size())) ed.spriteClip = static_cast<int>(ed.spriteClips.size()) - 1;
  v.clip = ed.spriteClip;
  v.clipFrame = ed.spriteClipFrame;
  v.onion = ed.spriteOnion;
  v.previewPlaying = ed.spritePreviewOn;
  if (ed.spriteClip >= 0) {
    const auto& pc = ed.spriteClips[static_cast<std::size_t>(ed.spriteClip)];
    if (pc.frames.empty()) { ed.spritePreviewOn = false; }
    else {
      if (ed.spritePreviewOn) {   // a timeline anda com o fps do clipe; Once termina e para
        const auto sm = editor::sprite_anim::advance(ed.spritePreview, pc, editor::frameInput().dt);
        if (!ed.spritePreview.playing) { ed.spritePreviewOn = false; ed.spritePreview.playing = true; }
        (void)sm;
        ed.requestFrame();
      }
      v.previewFrame = editor::sprite_anim::sampleClip(pc, ed.spritePreview.time).frame;
    }
  }
  const tool::Entity sel = ed.selected;
  const ed_::SpriteRenderer* sp = ed.scene.world().alive(sel) ? ed.scene.world().get<ed_::SpriteRenderer>(sel) : nullptr;
  const std::string rel = spriteDocRel(ed);
  editor::view_overlays::bindCanvasImageLoader();
  if (!ed.spriteInvalidate.empty()) {   // import / imagem nova / gerar: esquece cache de textura e a copia de pintura (e uma falha antiga)
    editor::view::ImageCache::get().invalidate(editor::view_overlays::canvasImagePathOf(ed, ed.spriteInvalidate.c_str()));
    if (ed.spritePaint.path == ed.spriteInvalidate) { ed.spritePaint.path.clear(); ed.spritePaint.rgba.clear(); ed.spritePaint.layers.clear(); }
    ed.spriteInvalidate.clear();
  }
  if (sp) {
    v.cols = sp->sliceCols; v.rows = sp->sliceRows; v.frame = sp->sliceIndex;
    v.pivotX = sp->pivot[0]; v.pivotY = sp->pivot[1];
  } else {
    v.cols = v.rows = 1; v.frame = 0;
    v.importNote = T("No sprite selected: the image opens on its own.");
  }
  if (rel.empty()) {
    v.message = sp ? T("Sprite without image: choose an image in the Inspector.") : T("Import an image or create a new one (Slice tab).");
  } else {
    const std::string texFull = editor::view_overlays::canvasImagePathOf(ed, rel.c_str());
    int iw = 0, ih = 0;
    if (editor::sui::UiGpuSink* gpu = editor::sui::ActiveUiGpu()) {   // UI na GPU (padrao): textura dinamica ligada ao slot da vista
      const auto g = editor::view::ImageCache::get().gpuTexture(*gpu, texFull);
      v.image.gpu = g.id; iw = g.w; ih = g.h;
    } else if (SDL_Texture* tex = editor::view::ImageCache::get().texture(sdl, texFull)) {   // --ui-sdl
      float tw = 0.f, th = 0.f;
      SDL_GetTextureSize(tex, &tw, &th);
      v.image.sdl = tex; iw = static_cast<int>(tw); ih = static_cast<int>(th);
    }
    v.image.linear = !(ed.pixelFilter || std::max(iw, ih) <= 256);   // imagem pequena = pixel art: vizinho mais proximo
    if (v.image) {
      v.texW = static_cast<float>(iw); v.texH = static_cast<float>(ih); v.hasSprite = true;
      if (ed.spritePaint.path != rel || ed.spritePaint.rgba.empty()) loadSpritePaintSource(ed, rel, texFull);   // do arquivo, nao da textura da biblioteca (pode ser comprimida)
      if (ed.spritePaint.path == rel && !ed.spritePaint.rgba.empty()) {
        // Sincroniza documento de recortes e camadas quando muda a imagem.
        if (ed.spriteSheet.imagePath != rel || ed.spriteSheet.slices.empty()) {
          ed.spriteSheet.imagePath = rel;
          ed.spriteSheet.texW = ed.spritePaint.w;
          ed.spriteSheet.texH = ed.spritePaint.h;
          ed.spriteSheet.history.clear();
          const auto rects = editor::sprite_slicing::sliceByGridCount(ed.spritePaint.w, ed.spritePaint.h, v.cols, v.rows);
          ed.spriteSheet.setFromRects(rects, "sprite");
          ed.spriteSheet.history.clear();
          ed.spriteAssetImage.clear();   // recortes novos: relê o .sprite.json logo abaixo
        }
        if (ed.spriteAssetImage != rel) {   // Q-213: recortes, pontos e clipes salvos junto da imagem
          ed.spriteAssetImage = rel;
          ed.spriteClips.clear(); ed.spriteClip = ed.spriteClipFrame = -1; ed.spriteActivePivot = 0;
          ed.spritePreviewOn = false; ed.spritePreview = {};
          std::string jsonText;
          if (ed_::readTextFile(ed.project.resolve(ed.spriteAssetImage + ".sprite.json"), jsonText)) {
            if (auto asset = editor::sprite_anim::parseAsset(jsonText); asset && !asset->slices.empty()) {
              ed.spriteSheet.slices = asset->slices;
              ed.spriteSheet.activeIndex = 0;
              ed.spriteSheet.history.clear();
              ed.spriteClips = asset->clips;
              if (!ed.spriteClips.empty()) ed.spriteClip = 0;
            }
          }
        }
        ed.spriteWarnings = ed.spriteSheet.validate(ed.spritePaint.rgba, ed.spritePaint.w, ed.spritePaint.h);
        if (v.alphaMode) {
          if (gSpriteRegionsPath != rel) {
            tool::Texture px; px.w = static_cast<tool::u32>(ed.spritePaint.w); px.h = static_cast<tool::u32>(ed.spritePaint.h); px.rgba = ed.spritePaint.rgba;
            refreshSpriteRegions(px, rel.c_str());
          }
          v.regions = &gSpriteRegions;
          if (sp) { tool::Texture dims; dims.w = static_cast<tool::u32>(ed.spritePaint.w); dims.h = static_cast<tool::u32>(ed.spritePaint.h); v.frameRegion = frameRegionOf(*sp, dims); }
        }
      }
    } else {
      v.message = sp ? T("Sprite without image: choose an image in the Inspector.") : T("Image could not be loaded.");
    }
  }
  gSpriteValues = std::move(v);
}

// Pintura, cor com alfa, camadas, ajustes e Undo/Redo do Sprite Editor (plano 53, itens 1.0).
void applySpritePaint(Editor& ed, SDL_Renderer* sdl, const editor::sprite_editor_panel::Requests& r) {
  using A = editor::sprite_editor_panel::Action;
  namespace sp_ = editor::sprite_paint;
  if (r.action == A::TogglePaint) ed.spritePaintMode = !ed.spritePaintMode;
  if (r.action == A::PaintPencil) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Pencil; }
  if (r.action == A::PaintBrush) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Brush; }
  if (r.action == A::PaintEraser) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Eraser; }
  if (r.action == A::PaintFill) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Fill; }
  if (r.action == A::PaintEyedropper) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Eyedropper; }
  if (r.action == A::PaintLine) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Line; }
  if (r.action == A::PaintRect) { ed.spritePaintMode = true; ed.spritePaint.tool = sp_::Tool::Rect; }
  if (r.action == A::ToggleShapeFill) ed.spritePaint.shapeFilled = !ed.spritePaint.shapeFilled;
  if (r.action == A::ToggleBrushShape)
    ed.spritePaint.shape = ed.spritePaint.shape == sp_::BrushShape::Square ? sp_::BrushShape::Round : sp_::BrushShape::Square;
  if (r.action == A::BrushSizeMinus) ed.spritePaint.size = std::clamp(ed.spritePaint.size - 1, 1, 32);
  if (r.action == A::BrushSizePlus) ed.spritePaint.size = std::clamp(ed.spritePaint.size + 1, 1, 32);
  if (r.action == A::FillTolMinus) ed.spritePaint.fillTolerance = std::clamp(ed.spritePaint.fillTolerance - 8, 0, 255);
  if (r.action == A::FillTolPlus) ed.spritePaint.fillTolerance = std::clamp(ed.spritePaint.fillTolerance + 8, 0, 255);
  if (r.setColor) { for (int c = 0; c < 4; ++c) ed.spritePaint.color[c] = r.color[c]; }

  const std::string docRel = spriteDocRel(ed);   // Sprite selecionado ou imagem livre do editor
  if (r.paintBegin && !docRel.empty()) {
    if (ed.spritePaint.path != docRel) loadSpritePaintSource(ed, docRel, editor::view_overlays::canvasImagePathOf(ed, docRel.c_str()));
    if (ed.spritePaint.path == docRel && ed.spritePaint.tool != sp_::Tool::Eyedropper) sp_::pushUndo(ed.spritePaint); // snapshot antes do traco para Ctrl+Z
    ed.spritePaint.lastX = ed.spritePaint.lastY = -1;
  }
  const bool sameImage = !docRel.empty() && ed.spritePaint.path == docRel && !ed.spritePaint.rgba.empty();
  auto refreshPreview = [&]() {
    if (!sameImage) return;
    const std::string full = editor::view_overlays::canvasImagePathOf(ed, ed.spritePaint.path.c_str());
    editor::view::ImageCache::get().replace(sdl, full, ed.spritePaint.rgba, ed.spritePaint.w, ed.spritePaint.h);
  };

  if (sameImage && ed.spritePaintMode) {
    for (std::size_t i = 0; i < r.paintPts.size(); ++i) {
      const int x = r.paintPts[i].first, y = r.paintPts[i].second;
      if (ed.spritePaint.tool == sp_::Tool::Eyedropper) { sp_::eyedropper(ed.spritePaint, x, y); continue; }
      if (ed.spritePaint.tool == sp_::Tool::Fill) { if (r.paintBegin && i == 0) sp_::fill(ed.spritePaint, x, y); continue; }
      if (ed.spritePaint.tool == sp_::Tool::Line || ed.spritePaint.tool == sp_::Tool::Rect) {   // arraste: so desenha ao soltar
        if (r.paintBegin && i == 0) sp_::beginShape(ed.spritePaint, x, y);
        sp_::moveShape(ed.spritePaint, x, y);
        continue;
      }
      if (ed.spritePaint.lastX < 0) sp_::strokeSegment(ed.spritePaint, x, y, x, y);
      else sp_::strokeSegment(ed.spritePaint, ed.spritePaint.lastX, ed.spritePaint.lastY, x, y);
      ed.spritePaint.lastX = x; ed.spritePaint.lastY = y;
    }
    if (!r.paintPts.empty() && ed.spritePaint.dirty) refreshPreview();   // traco ao vivo: a textura da GPU recebe os pixels a cada quadro
  }
  if (r.paintEnd) {
    if (sameImage && ed.spritePaintMode) sp_::commitShape(ed.spritePaint);
    ed.spritePaint.shapeActive = false;
    ed.spritePaint.lastX = ed.spritePaint.lastY = -1;
    if (sameImage && ed.spritePaint.dirty) refreshPreview();
  }
  if (r.selectLayer >= 0 && r.selectLayer < static_cast<int>(ed.spritePaint.layers.size())) ed.spritePaint.activeLayer = r.selectLayer;
  if (r.toggleLayerVis >= 0 && r.toggleLayerVis < static_cast<int>(ed.spritePaint.layers.size())) {
    const bool curV = ed.spritePaint.layers[static_cast<std::size_t>(r.toggleLayerVis)].visible;
    if (sp_::setLayerVisible(ed.spritePaint, r.toggleLayerVis, !curV)) refreshPreview();
  }
  if (sameImage) {
    if (r.action == A::LayerAdd) { sp_::addLayer(ed.spritePaint); refreshPreview(); }
    if (r.action == A::LayerRemove && sp_::removeLayer(ed.spritePaint, ed.spritePaint.activeLayer)) refreshPreview();
    if (r.action == A::LayerMergeDown && sp_::mergeLayerDown(ed.spritePaint, ed.spritePaint.activeLayer)) refreshPreview();
    if (r.action == A::LayerFlatten && sp_::flattenLayers(ed.spritePaint)) refreshPreview();
    if (r.action == A::LayerOpMinus || r.action == A::LayerOpPlus) {
      const int ai = ed.spritePaint.activeLayer;
      if (ai >= 0 && ai < static_cast<int>(ed.spritePaint.layers.size())) {
        const float op = ed.spritePaint.layers[static_cast<std::size_t>(ai)].opacity + (r.action == A::LayerOpPlus ? 0.1f : -0.1f);
        if (sp_::setLayerOpacity(ed.spritePaint, ai, op)) refreshPreview();
      }
    }
    if (r.action == A::ResizeHalf && sp_::resizeNearest(ed.spritePaint, std::max(1, ed.spritePaint.w / 2), std::max(1, ed.spritePaint.h / 2))) refreshPreview();
    if (r.action == A::ResizeDouble && sp_::resizeNearest(ed.spritePaint, std::min(4096, ed.spritePaint.w * 2), std::min(4096, ed.spritePaint.h * 2))) refreshPreview();
    if (r.action == A::CropToSlice && ed.spriteSheet.activeIndex >= 0 && ed.spriteSheet.activeIndex < static_cast<int>(ed.spriteSheet.slices.size())) {
      const auto rc = ed.spriteSheet.slices[static_cast<std::size_t>(ed.spriteSheet.activeIndex)].rect;
      if (sp_::cropImage(ed.spritePaint, rc.x, rc.y, rc.w, rc.h)) {
        ed.spriteSheet.adjustForImageCrop(rc);
        refreshPreview();
      }
    }
    if (r.action == A::Undo && ed.spritePaintMode && sp_::undo(ed.spritePaint)) refreshPreview();
    if (r.action == A::Redo && ed.spritePaintMode && sp_::redo(ed.spritePaint)) refreshPreview();
  }
  if (r.action == A::PaintSave && sameImage) {
    const std::string full = editor::view_overlays::canvasImagePathOf(ed, ed.spritePaint.path.c_str());
    if (sp_::savePng(full, ed.spritePaint)) {
      ed.spritePaint.dirty = false;
      ed.lib.reloadTexture(ed.spritePaint.path);
      editor::view::ImageCache::get().replace(sdl, full, ed.spritePaint.rgba, ed.spritePaint.w, ed.spritePaint.h);
      ed.statusLine = "Image saved: " + ed.spritePaint.path; tool::logInfo(ed.statusLine);
    } else {
      ed.statusLine = "Image save failed: " + ed.spritePaint.path; tool::logError(ed.statusLine);
    }
  }
}

// Q-213: grava <imagem>.sprite.json (recortes, pontos nomeados, colisores e clipes). Chamado a cada mudanca de clipe/ponto.
void saveSpriteAsset(Editor& ed) {
  if (ed.spriteSheet.imagePath.empty()) return;
  editor::sprite_anim::Asset a;
  a.image = ed.spriteSheet.imagePath;
  a.width = ed.spriteSheet.texW; a.height = ed.spriteSheet.texH;
  a.slices = ed.spriteSheet.slices;
  a.clips = ed.spriteClips;
  ed_::writeTextFile(ed.project.resolve(a.image + ".sprite.json"), editor::sprite_anim::exportAsset(a));
}

// Dialogo "Import...": o arquivo entra pela fila de importacao do projeto e vira a imagem do sprite (spriteAssignImport).
std::atomic<bool> gSpriteImportCancelled{false};
void openSpriteImportDialog() {
  static const SDL_DialogFileFilter filters[] = {{"Images (png, jpg)", "png;jpg;jpeg"}};
  SDL_ShowOpenFileDialog([](void*, const char* const* files, int) {
    if (!files || !files[0]) { gSpriteImportCancelled = true; return; }   // cancelou: o editor limpa o pedido no proximo quadro
    for (; *files; ++files) ed_::queueImport(*files);
  }, nullptr, nullptr, filters, 1, nullptr, false);
}

// Clipes, fila, pontos nomeados, importar e renomear do Sprite Editor (Q-213). Todo ajuste regrava o .sprite.json.
void applySpriteAnimRequests(Editor& ed, const editor::sprite_editor_panel::Requests& r) {
  using A = editor::sprite_editor_panel::Action;
  namespace sa_ = editor::sprite_anim;
  namespace ss_ = editor::sprite_slicing;
  if (gSpriteImportCancelled.exchange(false)) ed.spriteAssignImport = false;
  if (r.action == A::ImportImage) { ed.spriteAssignImport = true; openSpriteImportDialog(); }
  if (r.action == A::NewImage) createSpriteImage(ed, std::clamp(r.newW, 1, 2048), std::clamp(r.newH, 1, 2048));
  if (r.action == A::UseAssetImage) {
    const std::string& sel = ed_::ui().selected;
    if (!sel.empty() && ed_::kindOf(sel, false) == ed_::AssetKind::Image) ed.assignSpriteImage(sel);
    else ed.statusLine = "Select an image in the Assets panel first";
  }
  bool dirty = false;
  auto clipPtr = [&]() -> sa_::Clip* {
    return ed.spriteClip >= 0 && ed.spriteClip < static_cast<int>(ed.spriteClips.size()) ? &ed.spriteClips[static_cast<std::size_t>(ed.spriteClip)] : nullptr;
  };
  auto jumpTo = [&](int frame) {   // preview mostra o quadro `frame` e para
    if (sa_::Clip* c = clipPtr(); c && frame >= 0 && frame < static_cast<int>(c->frames.size())) {
      ed.spritePreview.time = sa_::frameStartTime(*c, frame);
      ed.spritePreviewOn = false;
    }
  };
  if (r.clipSelect >= 0 && r.clipSelect < static_cast<int>(ed.spriteClips.size())) {
    ed.spriteClip = r.clipSelect; ed.spriteClipFrame = -1; ed.spritePreview = {}; ed.spritePreviewOn = false;
  }
  if (r.action == A::ClipNew && !ed.spriteSheet.imagePath.empty()) {
    ed.spriteClip = sa_::addClip(ed.spriteClips, "Clip"); ed.spriteClipFrame = -1; ed.spritePreview = {}; ed.spritePreviewOn = false; dirty = true;
  }
  if (r.action == A::ClipDelete && sa_::removeClip(ed.spriteClips, ed.spriteClip)) {
    ed.spriteClip = std::min(ed.spriteClip, static_cast<int>(ed.spriteClips.size()) - 1); ed.spriteClipFrame = -1; ed.spritePreviewOn = false; dirty = true;
  }
  if (sa_::Clip* c = clipPtr()) {
    const int n = static_cast<int>(c->frames.size());
    if (r.action == A::ClipFpsMinus) { c->fps = std::clamp(c->fps - 1.f, 1.f, 120.f); dirty = true; }
    if (r.action == A::ClipFpsPlus) { c->fps = std::clamp(c->fps + 1.f, 1.f, 120.f); dirty = true; }
    if (r.action == A::ClipSpeedMinus) { c->speed = std::clamp(c->speed - 0.25f, 0.f, 8.f); dirty = true; }
    if (r.action == A::ClipSpeedPlus) { c->speed = std::clamp(c->speed + 0.25f, 0.f, 8.f); dirty = true; }
    if (r.action == A::ClipLoop) { c->loop = static_cast<sa_::LoopMode>((static_cast<int>(c->loop) + 1) % 3); dirty = true; }
    if (r.frameSelect >= 0 && r.frameSelect < n) { ed.spriteClipFrame = r.frameSelect; jumpTo(r.frameSelect); }
    if (r.action == A::FrameAdd) {
      const int slice = editor::sprite_editor_panel::SpriteEditorPanel::editSliceIndex(gSpriteValues);
      if (slice >= 0) {
        sa_::addFrame(*c, slice, ed.spriteClipFrame >= 0 ? ed.spriteClipFrame + 1 : -1);
        ed.spriteClipFrame = ed.spriteClipFrame >= 0 ? ed.spriteClipFrame + 1 : static_cast<int>(c->frames.size()) - 1;
        dirty = true;
      } else ed.statusLine = "Pick a slice first (click a cell of the sheet)";
    }
    if (r.action == A::FrameDup && sa_::duplicateFrame(*c, ed.spriteClipFrame)) { ++ed.spriteClipFrame; dirty = true; }
    if (r.action == A::FrameDel && sa_::removeFrame(*c, ed.spriteClipFrame)) {
      ed.spriteClipFrame = std::min(ed.spriteClipFrame, static_cast<int>(c->frames.size()) - 1); dirty = true;
    }
    if (r.action == A::FrameLeft && sa_::moveFrame(*c, ed.spriteClipFrame, ed.spriteClipFrame - 1)) { --ed.spriteClipFrame; dirty = true; }
    if (r.action == A::FrameRight && sa_::moveFrame(*c, ed.spriteClipFrame, ed.spriteClipFrame + 1)) { ++ed.spriteClipFrame; dirty = true; }
    if (r.frameMoveFrom >= 0 && sa_::moveFrame(*c, r.frameMoveFrom, r.frameMoveTo)) { ed.spriteClipFrame = r.frameMoveTo; dirty = true; }
    if ((r.action == A::FrameDurMinus || r.action == A::FrameDurPlus) && ed.spriteClipFrame >= 0 && ed.spriteClipFrame < n) {
      sa_::Frame& f = c->frames[static_cast<std::size_t>(ed.spriteClipFrame)];
      const float base = f.duration > 0.f ? f.duration : 1.f / std::clamp(c->fps, 1.f, 120.f);
      const float next = base + (r.action == A::FrameDurPlus ? 0.01f : -0.01f);
      f.duration = next < 0.01f ? 0.f : std::min(next, 10.f);   // abaixo de 0,01 s volta para "auto" (1/fps)
      dirty = true;
    }
    if (r.action == A::PreviewPlay && n > 0) {
      ed.spritePreviewOn = !ed.spritePreviewOn;
      if (ed.spritePreviewOn && c->loop == sa_::LoopMode::Once && sa_::sampleClip(*c, ed.spritePreview.time).finished) ed.spritePreview.time = 0.f;
      ed.spritePreview.playing = true;
    }
    if ((r.action == A::PreviewBack || r.action == A::PreviewFwd) && n > 0) {
      const int cur = sa_::sampleClip(*c, ed.spritePreview.time).frame;
      jumpTo((cur + (r.action == A::PreviewFwd ? 1 : n - 1)) % n);
      ed.spriteClipFrame = sa_::sampleClip(*c, ed.spritePreview.time).frame;
    }
  }
  if (r.action == A::ToggleOnion) ed.spriteOnion = !ed.spriteOnion;
  // Pontos nomeados do recorte em edicao.
  const int si = editor::sprite_editor_panel::SpriteEditorPanel::editSliceIndex(gSpriteValues);
  if (si >= 0 && si < static_cast<int>(ed.spriteSheet.slices.size())) {
    ss_::SpriteSlice& sl = ed.spriteSheet.slices[static_cast<std::size_t>(si)];
    if (r.pivotSelect >= 0 && r.pivotSelect < static_cast<int>(sl.pivots.size())) ed.spriteActivePivot = r.pivotSelect;
    if (r.action == A::PivotAdd) { ed.spriteSheet.pushUndo(); ed.spriteActivePivot = ss_::addPivot(sl, "point"); dirty = true; }
    if (r.action == A::PivotRemove && !sl.pivots.empty()) {
      ed.spriteSheet.pushUndo();
      if (ss_::removePivot(sl, ed.spriteActivePivot)) { ed.spriteActivePivot = std::clamp(ed.spriteActivePivot, 0, static_cast<int>(sl.pivots.size()) - 1); dirty = true; }
    }
    if (r.action == A::PivotMain && ed.spriteActivePivot < static_cast<int>(sl.pivots.size())) {
      ed.spriteSheet.pushUndo();
      dirty = ss_::setMainPivot(sl, ed.spriteActivePivot) || dirty;
    }
    if (r.pivotDragIdx >= 0 && r.pivotDragIdx < static_cast<int>(sl.pivots.size())) {
      if (r.pivotDragBegin) ed.spriteSheet.pushUndo();
      if (r.pivotDragMoved) {
        float x = r.pivotDragX, y = r.pivotDragY;
        if (ed.spriteSheet.snapPixel && sl.rect.w > 0 && sl.rect.h > 0) {   // encaixa no pixel do recorte
          x = std::round(x * static_cast<float>(sl.rect.w)) / static_cast<float>(sl.rect.w);
          y = std::round(y * static_cast<float>(sl.rect.h)) / static_cast<float>(sl.rect.h);
        }
        ss_::movePivot(sl, r.pivotDragIdx, x, y);
        dirty = true;
      }
    }
    if (r.renameCommit && r.renameTarget == 2 && !r.renameText.empty()) {
      ed.spriteSheet.pushUndo();
      if (ss_::renamePivot(sl, ed.spriteActivePivot, r.renameText)) dirty = true; else ed.statusLine = "Point name already in use";
    }
  }
  if (r.renameCommit && r.renameTarget == 1 && !r.renameText.empty() && sa_::renameClip(ed.spriteClips, ed.spriteClip, r.renameText)) dirty = true;
  if (dirty) saveSpriteAsset(ed);
}

void applySpriteRequests(Editor& ed, SDL_Renderer* sdl, const editor::sprite_editor_panel::Requests& r) {
  using A = editor::sprite_editor_panel::Action;
  applySpritePaint(ed, sdl, r);
  applySpriteAnimRequests(ed, r);
  if (r.action == A::ModeSelect) { ed.spritePivotMode = false; ed.spritePaintMode = false; }
  if (r.action == A::TogglePivot) ed.spritePivotMode = !ed.spritePivotMode;
  if (r.action == A::ToggleAlpha) ed.spriteAlphaMode = !ed.spriteAlphaMode;
  if (r.action == A::ToggleSnapPixel) ed.spriteSheet.snapPixel = !ed.spriteSheet.snapPixel;
  if (r.action == A::TogglePivotUnits) ed.spriteSheet.pivotInPixels = !ed.spriteSheet.pivotInPixels;
  if (r.action == A::SelectAllSlices) ed.spriteSheet.selectAll();
  if (r.action == A::DuplicateSlice) ed.spriteSheet.duplicateSelected();
  if (r.action == A::BatchRename) ed.spriteSheet.batchRename("sprite", 1);
  if (r.action == A::PivotCopyAll) ed.spriteSheet.copyPivotToSelected();
  if (r.action == A::Undo && !ed.spritePaintMode) ed.spriteSheet.undo();
  if (r.action == A::Redo && !ed.spritePaintMode) ed.spriteSheet.redo();
  if (r.pickSlice >= 0) ed.spriteSheet.selectIndex(r.pickSlice, r.pickMultiCtrl, r.pickMultiShift);
  if (r.action == A::ColliderNone) ed.spriteSheet.applyColliderToSelected(editor::sprite_slicing::ColliderKind::None);
  if (r.action == A::ColliderBox) ed.spriteSheet.applyColliderToSelected(editor::sprite_slicing::ColliderKind::Box);
  if (r.action == A::ColliderCircle) ed.spriteSheet.applyColliderToSelected(editor::sprite_slicing::ColliderKind::Circle);
  if (r.action == A::ColliderOffXMinus || r.action == A::ColliderOffXPlus || r.action == A::ColliderOffYMinus || r.action == A::ColliderOffYPlus) {
    if (ed.spriteSheet.activeIndex >= 0 && ed.spriteSheet.activeIndex < static_cast<int>(ed.spriteSheet.slices.size())) {
      const auto& c = ed.spriteSheet.slices[static_cast<std::size_t>(ed.spriteSheet.activeIndex)].collider;
      const float dx = r.action == A::ColliderOffXPlus ? 2.f : (r.action == A::ColliderOffXMinus ? -2.f : 0.f);
      const float dy = r.action == A::ColliderOffYPlus ? 2.f : (r.action == A::ColliderOffYMinus ? -2.f : 0.f);
      ed.spriteSheet.applyColliderToSelected(c.kind, c.offsetX + dx, c.offsetY + dy);
    }
  }
  if (r.action == A::ExportJson && !ed.spriteSheet.imagePath.empty()) {
    const std::string rel = ed.spriteSheet.imagePath + ".sprite.json";
    saveSpriteAsset(ed);   // recortes, pontos nomeados, colisores e clipes
    ed.statusLine = "Sprite JSON exported: " + rel;
  }
  if (r.close) ed.showSpriteEditor = false;
  const tool::Entity sel = ed.selected;
  auto& w = ed.scene.world();
  ed_::SpriteRenderer* sp = w.alive(sel) ? w.get<ed_::SpriteRenderer>(sel) : nullptr;
  if (!sp) return;
  bool changed = false;
  if (r.pivotPreset >= 0 && r.pivotPreset <= 8) {
    ed.spriteSheet.applyPivotPreset(r.pivotPreset);
    const float vals[3] = {0.f, 0.5f, 1.f};
    sp->pivot[0] = vals[r.pivotPreset % 3];
    sp->pivot[1] = vals[r.pivotPreset / 3];
    changed = true;
  }
  switch (r.action) {
    case A::ColsMinus: case A::ColsPlus: {
      sp->sliceCols = std::clamp(sp->sliceCols + (r.action == A::ColsPlus ? 1 : -1), 1, 64);
      sp->useUvRect = false;
      ed.spriteSheet.setFromRects(editor::sprite_slicing::sliceByGridCount(ed.spriteSheet.texW, ed.spriteSheet.texH, sp->sliceCols, sp->sliceRows));
      changed = true;
      break;
    }
    case A::RowsMinus: case A::RowsPlus: {
      sp->sliceRows = std::clamp(sp->sliceRows + (r.action == A::RowsPlus ? 1 : -1), 1, 64);
      sp->useUvRect = false;
      ed.spriteSheet.setFromRects(editor::sprite_slicing::sliceByGridCount(ed.spriteSheet.texW, ed.spriteSheet.texH, sp->sliceCols, sp->sliceRows));
      changed = true;
      break;
    }
    default: break;
  }
  if (changed) sp->sliceIndex = std::clamp(sp->sliceIndex, 0, sp->sliceCols * sp->sliceRows - 1);
  if (r.pickFrame >= 0 && r.pickFrame < sp->sliceCols * sp->sliceRows) { sp->sliceIndex = r.pickFrame; sp->useUvRect = false; changed = true; }
  // Clique numa regiao do modo Alfa: o frame vira o retangulo normalizado dela (0..1 da imagem).
  if (r.pickRegion >= 0 && static_cast<std::size_t>(r.pickRegion) < gSpriteRegions.size()) {
    if (const tool::Texture* px = ed.lib.texture(sp->texturePath())) {
      const auto& reg = gSpriteRegions[static_cast<std::size_t>(r.pickRegion)];
      const float fw = static_cast<float>(px->w), fh = static_cast<float>(px->h);
      sp->useUvRect = true;
      sp->uvRect[0] = reg.x / fw; sp->uvRect[1] = reg.y / fh;
      sp->uvRect[2] = (reg.x + reg.w) / fw; sp->uvRect[3] = (reg.y + reg.h) / fh;
      changed = true;
    }
  }
  if (r.setPivot) {
    sp->pivot[0] = r.pivotX; sp->pivot[1] = r.pivotY; changed = true;
    const int psi = editor::sprite_editor_panel::SpriteEditorPanel::editSliceIndex(gSpriteValues);   // o recorte guarda o mesmo pivo principal
    if (psi >= 0 && psi < static_cast<int>(ed.spriteSheet.slices.size())) {
      ed.spriteSheet.slices[static_cast<std::size_t>(psi)].pivotX = r.pivotX;
      ed.spriteSheet.slices[static_cast<std::size_t>(psi)].pivotY = r.pivotY;
    }
  }
  if (r.pivotDragMoved || r.action == A::PivotMain) {   // principal arrastado/escolhido: o sprite da cena usa o mesmo pivo
    const int psi = editor::sprite_editor_panel::SpriteEditorPanel::editSliceIndex(gSpriteValues);
    if (psi >= 0 && psi < static_cast<int>(ed.spriteSheet.slices.size())) {
      const auto& sl = ed.spriteSheet.slices[static_cast<std::size_t>(psi)];
      if (!sl.pivots.empty() && (sp->pivot[0] != sl.pivotX || sp->pivot[1] != sl.pivotY)) { sp->pivot[0] = sl.pivotX; sp->pivot[1] = sl.pivotY; changed = true; }
    }
  }
  if (changed) ed_::syncSpriteMesh(w, sel);
}

void drawSpriteWindow(Editor& ed, SDL_Renderer* sdl) {
  if (gSpritePanel) drawSpriteSui(ed, sdl);
}

// Desenha o Sprite Editor na passada do dock em que ele esta; fora dela, nao toca no painel.
void drawSpritePass(Editor& ed, SDL_Renderer* sdl, bool onThisPass) {
  if (!gSpritePanel || !onThisPass) return;
  const editor::sprite_editor_panel::Values none;
  editor::sprite_editor_panel::Requests req;
  if (!gSpritePanel->draw(sdl, gSpriteFrame ? gSpriteValues : none, req)) tool::logError(std::string("Sprite Editor SpriteUI render failed: ") + SDL_GetError());
  applySpriteRequests(ed, sdl, req);
}

// Na build SpriteUI, a janela so existe com o painel (a fonte carregou). Sem fonte, nada e desenhado.
void drawSceneWindow(Editor& ed, SDL_Renderer* sdl) {
  if (gScenePanel) drawSceneSui(ed, sdl);
}
void drawGameWindow(Editor& ed, SDL_Renderer* sdl, bool player) {
  if (gGamePanel) drawGameSui(ed, sdl, player);
}

// Depois do RenderDrawData: os paineis desenham por cima e devolvem os pedidos do quadro. Sem quadro (janela
// fechada), o painel recebe Values vazio e so solta o estado.
// Desenha Scene e/ou Game somente na passada correta (pass 0 = acoplada no dock, pass 1 = flutuante por cima de tudo).
void drawViewPanelsPass(Editor& ed, SDL_Renderer* sdl, bool drawGame, bool drawScene) {
  const scene_panel::Values noScene;
  const game_panel::Values noGame;
  if (drawGame && gGamePanel) {
    game_panel::Requests req;
    if (!gGamePanel->draw(sdl, gGameFrame ? gGameValues : noGame, req)) tool::logError(std::string("Game SpriteUI render failed: ") + SDL_GetError());
    applyGameRequests(ed, req);
  }
  if (drawScene && gScenePanel) {
    scene_panel::Requests req;
    if (!gScenePanel->draw(sdl, gSceneFrame ? gSceneValues : noScene, req)) tool::logError(std::string("Scene SpriteUI render failed: ") + SDL_GetError());
    applySceneRequests(ed, req);
  }
}

// Eventos: Scene e Jogo recebem o evento; devolve true se algum deles o tratou.
bool forwardViewEvent(const SDL_Event& e, bool sceneShown, bool gameShown) {
  const bool sceneFrame = sceneShown && gScenePanel && gScenePanel->handleEvent(e);
  const bool gameFrame = gameShown && gGamePanel && gGamePanel->handleEvent(e);
  const bool meshFrame = gMeshPanel && gMeshPanel->visible() && gMeshPanel->handleEvent(e);
  const bool spriteFrame = gSpritePanel && gSpritePanel->visible() && gSpritePanel->handleEvent(e);
  return sceneFrame || gameFrame || meshFrame || spriteFrame;
}








// Janela Configuracoes em SpriteUI (settings_panel.hpp). Os pedidos do painel sao gravados no Editor aqui.
bool gSettingsFrame = false;      // a janela Configuracoes esta aberta neste quadro
editor::sui::Box gSettingsRect;   // area da janela (faixa e conteudo), em pixels
editor::panel_router::PanelRouter gPanelRouter;   // quem recebe ponteiro quando paineis SpriteUI se sobrepoem
editor::press_owner::PressOwner gPressOwner;      // clique tomado por menu/lista/aba/janela nao atravessa para a Scene/Game

// Eventos de ponteiro (os que o roteador decide). Teclado nao passa por ele.
inline bool isPointerEvent(const SDL_Event& e) {
  return e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_MOUSE_MOTION ||
         e.type == SDL_EVENT_MOUSE_WHEEL;
}
inline float pointerX(const SDL_Event& e) {
  if (e.type == SDL_EVENT_MOUSE_MOTION) return e.motion.x;
  if (e.type == SDL_EVENT_MOUSE_WHEEL) return e.wheel.mouse_x;
  return e.button.x;
}
inline float pointerY(const SDL_Event& e) {
  if (e.type == SDL_EVENT_MOUSE_MOTION) return e.motion.y;
  if (e.type == SDL_EVENT_MOUSE_WHEEL) return e.wheel.mouse_y;
  return e.button.y;
}

// Quais APIs de render estao compiladas (o radio so mostra essas).
std::array<bool, editor::settings_bridge::kApiCount> settingsApiBuilt() {
  std::array<bool, editor::settings_bridge::kApiCount> built{};
  built[0] = true;   // Software (CPU) existe sempre
#ifdef TOOL_EDITOR_GPU
  for (auto b : tool::rhi::compiledBackends()) {
    if (b == tool::rhi::Backend::Vulkan) built[1] = true;
    else if (b == tool::rhi::Backend::GLES) built[2] = true;
    else if (b == tool::rhi::Backend::D3D12) built[3] = true;
    else if (b == tool::rhi::Backend::D3D11) built[4] = true;
  }
#endif
  return built;
}

// ====================================================================================================== LINHAS DAS SECOES
// Secoes Game, Physics, Optimizing, Language, Lighting, Tags e Project da janela Configuracoes em SpriteUI. Cada
// controle e uma linha de settings_form.hpp: os
// construtores buildXRows leem o Editor, e applyFormRequest (chamado por SettingsEditorTarget::setForm) grava o pedido
// com a regra do controle. Inventario (controle: tipo, faixa, efeito). Nenhum controle ficou de fora.
//  Game:
//    Grid and gizmos: 3 caixas (grade da Scene, grade do Game, gizmos) e nota da grade.
//    Split screen: combo de 2 opcoes (splitVertical); caixa Fill each half (splitFill); duas notas.
//    Skybox: caixa (sky.enabled); com ela ligada, 6 combos de imagem (um por lado; "(none)" = cor solida),
//      cor solida em 3 deslizantes R/G/B (0 a 1, no lugar do seletor de cor) e nota.
//    Audio: nota com o estado da saida de audio.
//  Optimizing (aba 4): combo Frame rate limit (fpsMode); deslizante Mesh chunk cache (256 a
//    32768, inteiro); deslizante UI scale (0,70 a 2,00); caixa Idle rendering.
//  Language (drawLanguageTab): radio dos pacotes; notas de traducao e da pasta; botoes Reload packs e Export
//    template; nota de status.
//  Physics: caixa Physics enabled; gravidade X/Y/Z (-1000 a 1000, no lugar do
//    DragFloat3); 7 botoes de gravidade pronta; Solver iterations (1 a 30); Steps per second (15 a 240); caixa Draw
//    colliders; Simulation radius (0 a 1000); notas; no Play, o bloco Live com 2 notas de estatisticas.
//  Lighting: Frustum culling, Occlusion culling e Draw distance (com as dicas); Sun: cor (3
//    deslizantes), Intensity, Direction, Height, Ambient (3), Sun casts shadows; Light Prism: Quality preset,
//    Custom values e, com custom, Shadow cascades, Shadow map resolution, Edge softness, Max lights per cluster,
//    Light indices per cluster, Auto radius cutoff (o resto fica apagado sem custom); Light budget (2); Shadows:
//    Enable shadows e 7 controles dele; Point and spot shadow lights e resolucao; SSAO (caixa e 4 deslizantes);
//    Ray tracing (caixa, dica), RT AO (caixa, dica, rays, raio); Bloom (caixa, dica, forca); Ambient intensity;
//    Pre-exposure; Global post-processing: Enable, Exposure, Contrast, Saturation, Tint (3), Tint strength,
//    Vignette, Vignette size (so com vinheta), Sharpen e Reset effect.
//  Tags: lista de tags internas (notas); ligacoes (uma nota e um botao Remove link cada); campo da tag,
//    combo do alvo e botao Link; tags do projeto com contagem, botao Rename (campo New name e cancel, so ao renomear);
//    mensagem de erro; nota final.
//  Project (drawProjectTab): campo Editor command (texto, com dica); notas de exemplos e de exportacao.
// Nao portado como controle: o arrastar de asset do painel Assets para o combo da skybox (o combo ja escolhe o arquivo).
// Cores: o seletor (ColorEdit) virou 3 deslizantes; o DragFloat virou deslizante com a mesma faixa.

namespace formrow {
using editor::settings_form::Row;
using editor::settings_form::RowKind;
using editor::settings_form::Rows;

// Subtitulo (SeparatorText).
inline Row Head(std::string text) { Row r; r.kind = RowKind::Heading; r.label = std::move(text); return r; }
// Texto normal (TextWrapped).
inline Row Note(std::string text) { Row r; r.kind = RowKind::Note; r.label = std::move(text); return r; }
// Texto apagado (TextDisabled): fica em `note`, em tom menor e apagado.
inline Row Dim(std::string text) { Row r; r.kind = RowKind::Note; r.note = std::move(text); return r; }
// Deslizante: `note` vazio mostra o valor; com texto, mostra esse texto (ex.: "30 deg").
inline Row Slide(int id, std::string label, float value, float lo, float hi, bool asInt = false, std::string note = {}, bool enabled = true) {
  Row r; r.kind = RowKind::Slider; r.id = id; r.label = std::move(label); r.value = value; r.lo = lo; r.hi = hi;
  r.isInt = asInt; r.note = std::move(note); r.enabled = enabled; return r;
}
// Toggle (liga/desliga). O painel o desenha como trilho + bolinha; o RowKind::Check do modelo guarda o mesmo dado.
inline Row Toggle(int id, std::string label, bool on, bool enabled = true) {
  Row r; r.kind = RowKind::Check; r.id = id; r.label = std::move(label); r.on = on; r.enabled = enabled; return r;
}
// Nome antigo (caixa de selecao): agora tambem vira toggle; mesmo id e mesmo dado.
inline Row Check(int id, std::string label, bool on, bool enabled = true) { return Toggle(id, std::move(label), on, enabled); }
inline Row Drop(int id, std::string label, std::vector<std::string> options, int index, bool enabled = true) {
  Row r; r.kind = RowKind::Dropdown; r.id = id; r.label = std::move(label); r.options = std::move(options); r.index = index;
  r.enabled = enabled; return r;
}
inline Row Radio(int id, std::string label, std::vector<std::string> options, int index) {
  Row r; r.kind = RowKind::Radio; r.id = id; r.label = std::move(label); r.options = std::move(options); r.index = index; return r;
}
inline Row Btn(int id, std::string label, bool enabled = true) {
  Row r; r.kind = RowKind::Button; r.id = id; r.label = std::move(label); r.enabled = enabled; return r;
}
inline Row Txt(int id, std::string label, std::string text) {
  Row r; r.kind = RowKind::Text; r.id = id; r.label = std::move(label); r.text = std::move(text); return r;
}
// "Rotulo (R)" para cada canal de uma cor.
inline std::string channel(const char* key, const char* c) { return std::string(T(key)) + " (" + c + ")"; }
} // namespace formrow

// Ids das linhas genericas (settings_form.hpp). Cada campo editavel e cada botao tem um id; as faixas de cada secao
// ficam juntas. Os ids de Tags com varios itens (Remove link, Rename) somam o indice da ligacao ou da tag.
enum FormId : int {
    // Game (100)
    // Config presets (50): topo de Settings (os numeros batem com settings_form::DefaultTip)
    kCfgEdit = 50, kCfgName, kCfgSave, kCfgDelete,
    kGameGridScene = 100, kGameGridGame, kGameGizmos, kGameSplit, kGameSplitFill, kGameSkyEnabled,
    kGameSkyFace0 = 110,                       // 110 a 115: um combo por lado do cubo
    kGameSkyRed = 120, kGameSkyGreen, kGameSkyBlue, kGameSkyAlpha,
    // Physics (200)
    kPhysEnabled = 200, kPhysGravX, kPhysGravY, kPhysGravZ,
    kPhysPreset0 = 210,                        // 210 a 216: gravidades prontas
    kPhysIterations = 220, kPhysStepHz, kPhysColliders, kPhysSimRadius,
    kPhysSoftStep, kPhysWarmStart, kPhysIslands, kPhysInterp, kPhysContactHz, kPhysContactDamp,
    // Optimizing (300)
    kOptFps = 300, kOptChunkCache, kOptUiScale, kOptIdle, kOptSimplify, kOptSimplifyDist, kOptSimplifyAmount,
    kOptFsr, kOptFsrSharp,   // FSR 1 (upscale na GPU): 307 e 308 (dicas em settings_form::DefaultTip)
    kOptGraphicsPreset,      // preset grafico global (Ultra Low .. Ultimate); nao altera RT nem FSR
    kOptFsr4, kOptFrameGen, kOptFsrQuality, kOptFsrCustomScale, kOptOccMode, kOptUiAnim,   // FSR 4, frame generation, modo de qualidade, fator personalizado e modo de oclusao: 309 a 313
    // Language (400)
    kLangPack = 400, kLangReload, kLangExport,
    // Tags (500)
    kTagTarget = 500, kTagAlias, kTagLink, kTagRenameText, kTagRenameCancel,
    kTagRemoveBase = 1000,                     // 1000 + indice da ligacao: Remove link
    kTagRenameBase = 2000,                     // 2000 + indice da tag: Rename
    // Project (600)
    kProjEditor = 600,
    kProjSpriteW = 610, kProjSpriteH,   // tamanho padrao da imagem nova do Sprite (Project > Sprite)
    // Lighting (700)
    kLitFrustum = 700, kLitOcclusion, kLitDrawDistance,
    kLitAerialFog, kLitAerialDensity, kLitAerialStart, kLitAerialHeight, kLitAerialFalloff, kLitAerialMax,
    kLitSunR, kLitSunG, kLitSunB, kLitSunIntensity, kLitSunAzimuth, kLitSunElevation,
    kLitAmbR, kLitAmbG, kLitAmbB, kLitSunShadow, kLitSunA,
    kLitTier = 720, kLitCustom, kLitCascades, kLitShadowRes, kLitPcf, kLitMaxLightsCluster, kLitIndicesCluster, kLitAutoRadius,
    kLitMaxPoint = 730, kLitMaxSpot,
    kLitShadows = 740, kLitShadowDistance, kLitSplitLambda, kLitBlend, kLitCasterExt, kLitDepthBias, kLitNormalBias, kLitSnap,
    kLitPointShadowLights = 750, kLitPointShadowRes,
    kLitSsao = 760, kLitSsaoKernel, kLitSsaoRadius, kLitSsaoBias, kLitSsaoPower, kLitAoMethod,
    kLitSsrSteps = 855, kLitSsrMaxDist, kLitSsrThickness, kLitSsrRoughCutoff, kLitSsrBlur,
    kLitSsr = 860, kLitSsrStrength, kLitSsrIgnoreCullDist, kLitSsrRecvToggle, kLitSsrEmitToggle,   // reflexo por tela (SSR)
    kLitSssPrismatic = 865, kLitSssOpen,   // Subsurface Prismatic (curva de 3 tons no Light Prism)
    kLitRayTracing = 770, kLitRtAo, kLitRtAoRays, kLitRtAoRadius,
    kLitRtShadows = 3600, kLitRtShadowDist, kLitRtRefl, kLitRtReflDist, kLitRtGi, kLitRtGiRays, kLitRtGiDist,   // ray tracing: sombra, reflexo, GI
    kLitRtBackend, kLitRtScale, kLitRtDenoise, kLitRtDenoiseStr, kLitRtLocalShadows, kLitRtShadowSoft, kLitRtShadowSamples, kLitRtLayerToggle, kLitRtTemporal,
    kRtPreset = 3650,   // preset de ray tracing (categoria Raytracing): 3650, livre entre o bloco RT (3600..3614) e a camada RT (3700)
    kVol = 3900, kVolIntensity, kVolDistance, kVolDensity, kVolAnisotropy, kVolDust, kVolDustScale, kVolSteps, kVolDustSpeed,   // luz volumetrica: 3900 a 3908
    kGi = 3910, kGiIntensity, kGiSpacing, kGiMinAmbient, kGiDebug,   // GI por sondas: 3910 a 3914
    kLitBloom = 780, kLitBloomStrength,
    kLitAmbient = 790, kLitPreExposure,
    kLitPostEnabled = 800, kLitPostExposure, kLitPostContrast, kLitPostSaturation, kLitPostTintR, kLitPostTintG,
    kLitPostTintB, kLitPostTintStrength, kLitPostVignette, kLitPostVignetteSize, kLitPostSharpen, kLitPostReset,
    kBg2dR = 880, kBg2dG, kBg2dB,   // cor de fundo da cena 2D (sceneInfo.background), so aparece em cena 2D
    kSndFormat = 890, kSndStereo, kSndMode, kSndNewName, kSndAdd,
    kExpPlatform = 910, kExpAppName, kExpCompress, kExpStrip, kExpOpenWindow,
    kPlatDirectStorage = 920, kPlatShaderCache,
    kNtbcOnImport = 930, kNtbcSteps, kNtbcBc4, kNtbcCompressAll,   // Optimization And Tools > NTBC texture compression
    kLitSsrRecvBase = 3000, kLitSsrEmitBase = 3100,   // RenderLayers no SSR (id 0..63)
    kSndVolBase = 3200, kSndMuteBase = 3300, kSndDelBase = 3400,
    kLitRtLayerBase = 3700,   // RenderLayers no Ray Tracing (id 0..63)
};
bool gSsrRecvOpen = false, gSsrEmitOpen = false, gRtLayersOpen = false;
std::string gSndNewChannelName = "Voice";

// Estado da aba Tags (alias digitado, alvo, renomeacao, mensagem).
struct TagsFormState {
    std::string msg;
    std::string alias;
    int target = 1;              // indice em ed_::kBuiltinTags
    int renaming = -1;           // indice da tag em renomeacao, ou -1
    std::string renameBuf;
};
TagsFormState gTagsForm;

// Estado das linhas do topo de Settings (presets de configuracao).
struct ConfigFormState {
    std::string name = "preset 1";      // "Config Name:" (valor padrao pedido)
    std::string msg;                    // feedback curto (Saved / erro); fica ate a proxima acao
    editor::usability::ConfirmArm arm;  // Delete: 1o clique arma, 2o apaga
};
ConfigFormState gCfgForm;

// Arquivo escolhido no dialogo nativo ([Edit config]); o SDL responde em outra thread, entao entra sob trava.
std::mutex& cfgPickMutex() { static std::mutex m; return m; }
std::string& cfgPickPath() { static std::string p; return p; }

// Abre o browser de arquivo (.json) na pasta <projeto>/Configs.
void openConfigPicker(Editor& ed) {
    static std::string startDir;   // precisa viver ate o dialogo responder
    startDir = editor::config_preset::folder(ed.project.root.string()) + "/";
    static const SDL_DialogFileFilter filters[] = {{"Config (*.json)", "json"}};
    SDL_ShowOpenFileDialog([](void*, const char* const* files, int) {
        if (files && files[0]) { std::lock_guard<std::mutex> lk(cfgPickMutex()); cfgPickPath() = files[0]; }
    }, nullptr, nullptr, filters, 1, startDir.c_str(), false);
}

// Chamar uma vez por quadro antes de settingsValues(): aplica no ed.sceneInfo o arquivo escolhido no dialogo.
void applyPendingConfigPick(Editor& ed) {
    std::string path;
    { std::lock_guard<std::mutex> lk(cfgPickMutex()); path.swap(cfgPickPath()); }
    if (path.empty()) return;
    std::string err;
    if (editor::config_preset::load(path, ed.sceneInfo, err)) {
        ed.settingsDirty = true; ed.requestFrame();
        gCfgForm.name = std::filesystem::path(path).stem().string();
        gCfgForm.msg = std::string(T("Loaded")) + ": " + gCfgForm.name;
    } else gCfgForm.msg = std::string(T("Could not load")) + ": " + err;
}

// <projeto>/Configs/<nome limpo>.json do campo Config Name, ou "" se o nome for invalido.
std::string cfgPathForName(Editor& ed) {
    const std::string clean = editor::config_preset::sanitizeName(gCfgForm.name);
    if (clean.empty()) return {};
    return (std::filesystem::path(editor::config_preset::folder(ed.project.root.string())) / (clean + ".json")).string();
}

// Linhas do topo de Settings: Edit config, Config Name, Save e Delete.
void addConfigRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    (void)ed;
    rows.push_back(Head(T("Configuration presets")));
    rows.push_back(Btn(kCfgEdit, T("Edit config")));
    rows.push_back(Txt(kCfgName, T("Config Name:"), gCfgForm.name));
    rows.push_back(Btn(kCfgSave, T("Save")));
    rows.push_back(Btn(kCfgDelete, gCfgForm.arm.Armed(kCfgDelete) ? T("Confirm delete?") : T("Delete")));
    if (!gCfgForm.msg.empty()) rows.push_back(Dim(gCfgForm.msg));
}

// Camada de tooltip no fim do quadro, por cima de tudo: desenha o balao do Settings (tip) e, se dado, o da janela Scenes.
// Usa a mesma fonte ja carregada (TextAtlasSet) e o mesmo renderizador SpriteUI das janelas.
struct TooltipLayer {
    editor::tooltip::Tooltip tip;                         // balao do Settings
    editor::sui::Canvas canvas;
    editor::sui::SpriteUiSdlRenderer& sdl;
    ToolEngine::SpriteUi::Rendering::RenderExtractor extractor;
    ToolEngine::SpriteUi::Rendering::FramePacket packet;
    std::uint64_t frameId = 0;
    TooltipLayer(const editor::sui::TextAtlasSet& text, editor::sui::SpriteUiSdlRenderer& r) : canvas{text}, sdl{r} {}
    // `extra`: outro Tooltip a desenhar no mesmo quadro (o da Scenes); pode ser nullptr.
    bool draw(SDL_Renderer* renderer, float w, float h, editor::tooltip::Tooltip* extra) {
        namespace SR = ToolEngine::SpriteUi::Rendering;
        canvas.clear();
        canvas.setFontScale(editor::ui_style::textScale());
        canvas.setTextZ(0.99f);
        // Q-198: rotulos cortados com "..." (Canvas::addTextTip) viram alvos do mesmo balao, com o texto inteiro.
        editor::tooltip::overflow().flush([&](float x, float y, float rw, float rh, const char* t) { tip.target(x, y, rw, rh, t); });
        tip.draw(canvas, w, h);
        if (extra) extra->draw(canvas, w, h);
        if (!tip.visible() && !(extra && extra->visible())) return true;   // nada a desenhar neste quadro
        std::vector<SR::UIRenderItem> items;
        const std::vector<SR::ClipRectGPU> clips{{0.f, 0.f, w, h}};
        std::uint64_t paint = 1;
        canvas.appendItems(items, 0.f, 0.f, 0.f, 0.f, h, editor::sui::handleFor(0), 0u, paint);
        packet = extractor.Build(++frameId, items, nullptr, clips);
        if (!SR::IsFramePacketValid(packet)) return true;
        return sdl.draw(renderer, packet);
    }
};

// Caminho do Sol (Global Light) desta cena, ou nullptr: a primeira entidade com o componente.
ed_::GlobalLight* settingsSunLight(Editor& ed) {
    tool::Entity sun;
    ed.scene.world().each<ed_::GlobalLight>([&](tool::Entity e, ed_::GlobalLight&) { if (!ed.scene.world().alive(sun)) sun = e; });
    return ed.scene.world().alive(sun) ? ed.scene.world().get<ed_::GlobalLight>(sun) : nullptr;
}

// Opcoes do combo de imagem de um lado da skybox: "(none)" e os arquivos de imagem de Assets. Se o arquivo atual nao
// estiver na pasta, entra no fim para o combo continuar mostrando o que a cena usa.
std::vector<std::string> skyFaceOptions(Editor& ed, int face) {
    std::vector<std::string> opts{std::string(T("(none)"))};
    const std::string cur = ed.sceneInfo.sky.face[face];
    const std::vector<std::string> list = assetsOfKind(ed, ed_::AssetKind::Image);
    opts.insert(opts.end(), list.begin(), list.end());
    if (!cur.empty() && std::find(list.begin(), list.end(), cur) == list.end()) opts.push_back(cur);
    return opts;
}

// Linhas da secao Game.
void addGameRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    rows.push_back(Head(T("Grid and gizmos")));
    rows.push_back(Check(kGameGridScene, T("Show grid in the Scene window"), ed.showGridScene));
    rows.push_back(Check(kGameGridGame, T("Show grid in the Game window"), ed.showGridGame));
    rows.push_back(Check(kGameGizmos, T("Show gizmos (cameras, lights, sounds)"), ed.showGizmos));
    rows.push_back(Dim(T("The grid is an editor aid: it only appears in the Game window if you turn it on here.")));
    rows.push_back(Head(T("Split screen")));
    rows.push_back(Drop(kGameSplit, T("Split screen"),
                        {std::string(T("Vertical split (side by side)")), std::string(T("Horizontal split (top / bottom)"))},
                        ::editor::settings_model::SplitIndex(ed.sceneInfo.splitVertical)));
    rows.push_back(Dim(T("Used when two cameras have the 'Principal' tag. Saved with the scene.")));
    rows.push_back(Check(kGameSplitFill, T("Fill each half (no black bars)"), ed.sceneInfo.splitFill));
    rows.push_back(Dim(T("Each camera renders into its whole half, so a 16:9 resolution no longer leaves black bars. The camera keeps its vertical field of view; the sides are cropped.")));
    rows.push_back(Dim(T("Off: the whole camera image fits the half, with black bars when the proportions differ.")));
    rows.push_back(Head(T("Skybox")));
    rows.push_back(Check(kGameSkyEnabled, T("Skybox (6 images)"), ed.sceneInfo.sky.enabled));
    if (ed.sceneInfo.sky.enabled) {
        for (int i = 0; i < 6; ++i) {   // um combo por lado do cubo; "(none)" = cor solida
            const auto opts = skyFaceOptions(ed, i);
            const std::string cur = ed.sceneInfo.sky.face[i];
            int idx = 0;
            for (std::size_t k = 1; k < opts.size(); ++k) if (opts[k] == cur) { idx = static_cast<int>(k); break; }
            rows.push_back(Drop(kGameSkyFace0 + i, T(editor::kSkyFaceNames[static_cast<size_t>(i)]), opts, idx));
        }
        rows.push_back(Slide(kGameSkyRed, channel("Solid color (sides without image)", "R"), ed.sceneInfo.sky.solid[0], 0.f, 1.f));
        rows.push_back(Slide(kGameSkyGreen, channel("Solid color (sides without image)", "G"), ed.sceneInfo.sky.solid[1], 0.f, 1.f));
        rows.push_back(Slide(kGameSkyBlue, channel("Solid color (sides without image)", "B"), ed.sceneInfo.sky.solid[2], 0.f, 1.f));
        // Sem linha de alfa: skybox.hpp nao usa o alfa da cor solida (tirado da tela por nao ter efeito).
        rows.push_back(Dim(T("Each side shows its image in the direction you look at. Used by the Scene and Game views; 2D cameras have no skybox.")));
    }
    rows.push_back(Head(T("Audio")));
    rows.push_back(Note(F("Audio output: %s", !ed.audioTried ? "starts on Play" : !ed.audioSettled ? "opening" : ed.audioOk ? "ready" : "not available")));
}

// Categoria Quality (linhas depois dos controles fixos de AA/FPS/pixel): os tres presets de qualidade.
// Os ids e o applyFormRequest sao os mesmos de antes; so mudou o lugar onde aparecem.
void addQualityRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    auto& L = ed.sceneInfo.render.lighting;
    rows.push_back(Head(T("Graphics preset")));
    rows.push_back(Drop(kOptGraphicsPreset, T("Preset"),
                        {std::string(T("Ultra Low")), std::string(T("Low")), std::string(T("Standard")),
                         std::string(T("High")), std::string(T("Ultra")), std::string(T("Ultimate"))},
                        std::clamp(ed.graphicsPreset, 0, ::editor::kGraphicsPresetCount - 1)));
    rows.push_back(Dim(T("Adjusts shadows, cascades, lights, ambient occlusion, bloom, AA and scale at once. Keeps Ray Tracing and FSR unchanged.")));
    rows.push_back(Head(T("Preset RayTracing")));
    rows.push_back(Drop(kRtPreset, T("Ray tracing preset"),
                        {std::string(T("Ultra Low")), std::string(T("Low")), std::string(T("Standard")),
                         std::string(T("High")), std::string(T("Ultra")), std::string(T("Custom"))},
                        ::editor::matchRaytracingPreset(L)));
    rows.push_back(Dim(T("Sets the ray tracing options below at once. Custom keeps what you adjusted. Ultra Low turns ray tracing off.")));
    rows.push_back(Head(T("Light Prism: quality")));
    rows.push_back(Drop(kLitTier, T("Quality preset"), {std::string(T("Mobile")), std::string(T("Low")), std::string(T("Medium")), std::string(T("High"))}, L.tier));
}

// Tamanho (saida) usado para mostrar a resolucao de render do FSR: o tamanho fixo do Game, ou 1920x1080 de referencia
// quando o Game acompanha a janela.
static void fsrOutputSize(Editor& ed, int& w, int& h) {
    if (!ed.fixedRes(w, h)) { w = 1920; h = 1080; }
}

// Bloco "Upscaling FSR" (categoria Optimization And Tools; o Graphics preset foi para Quality).
void addFsrRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    auto& r = ed.sceneInfo.render;
    const bool fsr1Ok = ed.apiActive != 0 && ed.gpuDev && ed.gpu.fsr1Available();
    const bool fsr4Ok = ed.fsr4Supported();
    const bool fgOk = ed.frameGenSupported();
    rows.push_back(Head(T("Upscaling FSR")));
    rows.push_back(Toggle(kOptFsr, T("Upscaling FSR 1"), r.fsr1, fsr1Ok));
    if (!fsr1Ok) rows.push_back(Dim(T("FSR 1 is not available on this graphics API or GPU; the software upscaler is used instead.")));
    rows.push_back(Toggle(kOptFsr4, T("Upscaling FSR 4"), r.fsr4, fsr4Ok));
    if (!fsr4Ok) {   // motivo: API nao suporta ou o texto de status da consulta real
        rows.push_back(Dim(ed.apiActive == 0 || !ed.gpuDev ? std::string(T("FSR 4 needs Vulkan or Direct3D 12."))
                                                           : ed.fsrSupport.status()));
    } else {
        rows.push_back(Dim(T("FSR 4 uses GPU EASU + RCAS sharpening now (temporal motion vectors arrive in a future update).")));
    }
    rows.push_back(Toggle(kOptFrameGen, T("Frame generation (FSR 3.1)"), r.frameGen, fgOk));
    if (!fgOk) rows.push_back(Dim(T("Frame generation is not integrated yet.")));
    const bool anyFsr = r.fsr1 || r.fsr4;
    rows.push_back(Drop(kOptFsrQuality, T("FSR quality mode"),
                        {std::string(T("Ultra Quality (1.3x)")), std::string(T("Quality (1.5x)")), std::string(T("Balanced (1.7x)")),
                         std::string(T("Performance (2.0x)")), std::string(T("Ultra Performance (3.0x)")), std::string(T("Custom"))},
                        ::editor::clampFsrQuality(r.fsrQuality)));
    if (::editor::clampFsrQuality(r.fsrQuality) == ::editor::kFsrQualityCustom)
        rows.push_back(Slide(kOptFsrCustomScale, T("Custom render factor"), r.fsrCustomScale, 0.5f, 1.f, false, {}, true));
    rows.push_back(Slide(kOptFsrSharp, T("Sharpness"), r.fsrSharpness, 0.f, 1.f, false, {}, fsr1Ok && anyFsr));
    if (anyFsr) {   // resolucao de render resultante
        int ow = 0, oh = 0;
        fsrOutputSize(ed, ow, oh);
        const float s = ed.renderScaleNow();
        const int rw = std::max(1, static_cast<int>(static_cast<float>(ow) * s)), rh = std::max(1, static_cast<int>(static_cast<float>(oh) * s));
        rows.push_back(Note(F("Render %dx%d -> %dx%d", rw, rh, ow, oh)));
    }
    rows.push_back(Dim(T("While FSR is on, the render scale comes from the quality mode.")));
}

// Linhas extras da categoria Interface (depois dos presets): escala da interface e renderizacao ociosa.
void addInterfaceExtraRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    rows.push_back(Head(T("Interface")));
    rows.push_back(Slide(kOptUiScale, T("UI scale"), ed.theme.scale, ::editor::settings_model::kInterfaceScaleMin, ::editor::settings_model::kInterfaceScaleMax));
    rows.push_back(Toggle(kOptIdle, T("Idle rendering"), ed.idleRendering));
    rows.push_back(Toggle(kOptUiAnim, T("UI animations"), editor::uianim::enabled()));
}

// Linhas da categoria Optimization: culling, Hi-Z, buffers/cache e simplificacao de malhas.
void addOptimizingRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    const auto& r = ed.sceneInfo.render;
    rows.push_back(Head(T("Performance & Culling")));
    rows.push_back(Toggle(kLitFrustum, T("Frustum culling"), r.frustumCull));
    const int occIdx = (r.occlusionMode == "off" || !r.occlusionCull) ? 2 : (r.occlusionMode == "cpu" ? 1 : 0);
    rows.push_back(Drop(kOptOccMode, T("Occlusion culling (Hi-Z / CPU)"),
                        {std::string(T("GPU Hi-Z")), std::string(T("CPU software")), std::string(T("Off"))}, occIdx));
    rows.push_back(Slide(kLitDrawDistance, T("Draw distance (m, 0 = auto 8 km)"), r.drawDistance, 0.f, 20000.f, true));
    rows.push_back(Head(T("Buffers & Mesh Cache")));
    rows.push_back(Slide(kOptChunkCache, T("Mesh chunk cache"), static_cast<float>(ed.chunkCacheMax),
                         static_cast<float>(::editor::settings_model::kChunkCacheMin), static_cast<float>(::editor::settings_model::kChunkCacheMax), true));
    rows.push_back(Head(T("Mesh simplification (LOD & ECS)")));
    rows.push_back(Check(kOptSimplify, T("Simplify distant meshes"), ed.simplifyFar));
    rows.push_back(Slide(kOptSimplifyDist, T("Simplify beyond (m)"), ed.simplifyDistance,
                         ::editor::settings_model::kSimplifyDistanceMin, ::editor::settings_model::kSimplifyDistanceMax));
    rows.push_back(Slide(kOptSimplifyAmount, T("Faces removed"), ed.simplifyAmount, 0.f, ::editor::settings_model::kSimplifyAmountMax));
}

// Tamanho em bytes para a linha de status do NTBC: B, KB ou MB.
std::string ntbcBytesText(std::uint64_t b) {
    if (b < 1024ull) return F("%llu B", static_cast<unsigned long long>(b));
    if (b < 1024ull * 1024ull) return F("%.1f KB", static_cast<double>(b) / 1024.0);
    return F("%.2f MB", static_cast<double>(b) / (1024.0 * 1024.0));
}

// Grupo "NTBC texture compression" (fim da categoria Optimization And Tools). Opcoes em project.json (bloco "ntbc").
void addNtbcRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    namespace ni = ::editor::ntbc_import;
    const ni::Settings& n = ed.projSettings.ntbc;
    ni::Service& sv = ni::service();
    auto tip = [](Row r, const char* key) { r.tip = key; return r; };
    rows.push_back(Head(T("NTBC texture compression")));
    rows.push_back(tip(Check(kNtbcOnImport, T("Compress textures on import (NTBC)"), n.compressOnImport),
                       "When you import an image into Assets, also creates its compressed .ntbc file next to it. The scenes keep pointing at the image."));
    rows.push_back(tip(Slide(kNtbcSteps, T("Compression quality (training steps)"), static_cast<float>(n.trainSteps),
                             static_cast<float>(ni::kStepsMin), static_cast<float>(ni::kStepsMax), true),
                       "More training steps give better quality and take longer to compress."));
    rows.push_back(tip(Check(kNtbcBc4, T("BC4 for single-channel maps"), n.bc4SingleChannel),
                       "Gray maps (roughness, AO, height, masks: every pixel has R = G = B) use BC4 instead of BC1. This saves disk space only: on the GPU they still use RGBA8."));
    rows.push_back(tip(Btn(kNtbcCompressAll, T("Compress all project textures"), !sv.job.running()),
                       "Compresses every image in the project's Assets folder in the background. Images with transparency are skipped."));
    if (sv.job.running()) {
        rows.push_back(Note(F("Compressing textures: %d / %d", sv.job.done(), sv.job.total())));
    } else if (sv.hasLast) {
        const ni::BatchSummary& b = sv.last;
        rows.push_back(Note(F("Last run: %d of %d textures compressed, %d skipped (transparency), %d errors.", b.compressed, b.total, b.skippedAlpha, b.errors)));
        rows.push_back(Dim(F("Disk: %s (images) -> %s (.ntbc). Estimated VRAM saved: %s.", ntbcBytesText(b.bytesBefore).c_str(), ntbcBytesText(b.bytesAfter).c_str(), ntbcBytesText(b.vramSaved).c_str())));
        if (b.errors > 0) rows.push_back(Dim(F("First error: %s", b.firstError.c_str())));
    }
    rows.push_back(Dim(T("BC1 makes a texture 8x smaller on the GPU. The .ntbc file is only used while it is newer than its image.")));
}

// Chamar uma vez por quadro (thread principal): entrega o resultado do lote que acabou, recarrega as texturas que ganharam
// um .ntbc e comeca o proximo lote da fila (importacoes e "Compress all").
void tickNtbc(Editor& ed) {
    namespace ni = ::editor::ntbc_import;
    ni::Service& sv = ni::service();
    ni::BatchSummary done;
    if (sv.job.poll(done)) {
        sv.last = std::move(done);
        sv.hasLast = true;
        for (const auto& f : sv.running) ed.lib.reloadTexture(ed.project.relative(f));
        sv.running.clear();
        ed.statusLine = F("NTBC: %d of %d textures compressed.", sv.last.compressed, sv.last.total);
        ed.requestFrame();
    }
    if (!sv.job.running() && !sv.pending.empty()) {
        sv.running = std::move(sv.pending);
        sv.pending.clear();
        sv.job.start(sv.running, ed.projSettings.ntbc);
    }
    if (sv.job.running()) ed.requestFrame();   // o andamento do Settings atualiza sozinho
}

// Linhas da secao Language (drawLanguageTab).
void addLanguageRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    auto& i18n = editor::I18n::get();
    rows.push_back(Head(T("Language packs")));
    std::vector<std::string> names;
    int current = -1;
    for (std::size_t k = 0; k < i18n.packs().size(); ++k) {
        const auto& p = i18n.packs()[k];
        names.push_back(p.name + "  [" + p.code + "]");
        if (i18n.code() == p.code) current = static_cast<int>(k);
    }
    rows.push_back(Radio(kLangPack, T("Language"), names, current));
    if (i18n.code() != "en") rows.push_back(Dim(F("%zu of %zu phrases seen so far are translated in this language.", i18n.translatedCount(), i18n.phraseCount())));
    else rows.push_back(Dim(T("Base language (English): nothing to translate.")));
    rows.push_back(Head(T("Create or edit a pack")));
    rows.push_back(Note(F("Packs are JSON files in the '%s' folder. Untranslated phrases appear in English.", i18n.dir().c_str())));
    rows.push_back(Btn(kLangReload, T("Reload packs")));
    rows.push_back(Btn(kLangExport, T("Export template")));
    if (!ed.langStatus.empty()) rows.push_back(Dim(ed.langStatus));
}

// Linhas da secao Physics. Nao marca nada como sujo.
void addPhysicsRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    const auto& ps = ed.sceneInfo.physics;
    rows.push_back(Note(T("World physics of this scene (saved with the scene). Objects with 'Vector physics' ignore the world gravity.")));
    rows.push_back(Check(kPhysEnabled, T("Physics enabled"), ps.enabled));
    rows.push_back(Head(T("World gravity (m/s2) - any axis")));
    rows.push_back(Slide(kPhysGravX, T("Gravity X"), ps.gravity[0], -1000.f, 1000.f));
    rows.push_back(Slide(kPhysGravY, T("Gravity Y"), ps.gravity[1], -1000.f, 1000.f));
    rows.push_back(Slide(kPhysGravZ, T("Gravity Z"), ps.gravity[2], -1000.f, 1000.f));
    static const char* kPresets[7] = {"Earth", "Moon", "Mars", "Zero-G", "Sideways (+X)", "Toward -Z", "Upside down"};
    for (int i = 0; i < 7; ++i) rows.push_back(Btn(kPhysPreset0 + i, T(kPresets[i])));
    rows.push_back(Head(T("Simulation")));
    rows.push_back(Slide(kPhysIterations, T("Solver iterations"), static_cast<float>(ps.solverIterations), 1.f, 30.f, true));
    rows.push_back(Slide(kPhysStepHz, T("Steps per second"), static_cast<float>(ps.stepHz), 15.f, 240.f, true));
    rows.push_back(Dim(T("More iterations stack better; more steps per second is more precise. Both cost CPU.")));
    rows.push_back(Check(kPhysColliders, T("Draw colliders in the Scene view"), ps.drawColliders));
    rows.push_back(Slide(kPhysSimRadius, T("Simulation radius (0 = everything)"), ps.simRadius, 0.f, 1000.f));
    rows.push_back(Dim(T("Bodies outside the radius around the camera stop moving until the camera gets closer. Saves CPU in large scenes.")));
    rows.push_back(Head(T("Newtoon solver")));
    rows.push_back(Check(kPhysSoftStep, T("Soft Step contacts"), ps.softStep));
    rows.push_back(Check(kPhysWarmStart, T("Warm starting"), ps.warmStarting));
    rows.push_back(Check(kPhysIslands, T("Simulation islands (groups sleep together)"), ps.islands));
    rows.push_back(Check(kPhysInterp, T("Render interpolation"), ps.interpolation));
    rows.push_back(Slide(kPhysContactHz, T("Contact stiffness (Hz)"), ps.contactHertz, 5.f, 120.f));
    rows.push_back(Slide(kPhysContactDamp, T("Contact damping ratio"), ps.contactDampingRatio, 0.f, 5.f));
    rows.push_back(Dim(T("Soft Step and warm starting keep stacks stable. Interpolation smooths motion on high refresh rate screens. Changes apply the next time you press Play.")));
    if (ed.playing && ed.play.built) {
        const auto& s = ed.play.world.stats;
        rows.push_back(Head(T("Live")));
        rows.push_back(Note(F("bodies %d   awake %d   pairs %d   contacts %d   steps/frame %d", s.bodies, s.awake, s.pairs, s.contacts, s.steps)));
        rows.push_back(Note(F("%s: %d   %s: %d", T("Bodies simulated"), static_cast<int>(s.bodies - ed.play.culledCount),
                              T("Bodies outside the simulation radius"), static_cast<int>(ed.play.culledCount))));
    }
}

// Linhas da secao Light (cena 2D, sol, ambiente/exposicao, orcamento e clusters).
void addLightRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    auto& L = ed.sceneInfo.render.lighting;
    auto u32f = [](tool::u32 v) { return static_cast<float>(v); };
    rows.push_back(Dim(F("These settings belong to the scene '%s' and are saved with it.", ed.sceneInfo.name.c_str())));
    // Fundo da cena 2D: cor RGB (o seletor com alfa do grupo de cor abre ao clicar). So existe em cena 2D.
    if (ed.sceneInfo.twoD) {
        rows.push_back(Head(T("Background (2D scene)")));
        rows.push_back(Slide(kBg2dR, channel("Background color", "R"), ed.sceneInfo.background[0], 0.f, 1.f));
        rows.push_back(Slide(kBg2dG, channel("Background color", "G"), ed.sceneInfo.background[1], 0.f, 1.f));
        rows.push_back(Slide(kBg2dB, channel("Background color", "B"), ed.sceneInfo.background[2], 0.f, 1.f));
    }
    // Sol (Global Light): so existe se a cena tiver um GlobalLight.
    rows.push_back(Head(T("Sun (Global Light)")));
    if (const ed_::GlobalLight* g = settingsSunLight(ed)) {
        rows.push_back(Slide(kLitSunR, channel("Light color", "R"), g->color[0], 0.f, 1.f));
        rows.push_back(Slide(kLitSunG, channel("Light color", "G"), g->color[1], 0.f, 1.f));
        rows.push_back(Slide(kLitSunB, channel("Light color", "B"), g->color[2], 0.f, 1.f));
        rows.push_back(Slide(kLitSunA, channel("Light color", "A"), g->color[3], 0.f, 1.f));
        rows.push_back(Slide(kLitSunIntensity, T("Intensity"), g->intensity, 0.f, 20.f));
        rows.push_back(Slide(kLitSunAzimuth, T("Direction (azimuth)"), g->azimuth, 0.f, 360.f, false, F("%.0f deg", g->azimuth)));
        rows.push_back(Slide(kLitSunElevation, T("Height (elevation)"), g->elevation, -10.f, 90.f, false, F("%.0f deg", g->elevation)));
        rows.push_back(Slide(kLitAmbR, channel("Ambient light", "R"), g->ambient[0], 0.f, 1.f));
        rows.push_back(Slide(kLitAmbG, channel("Ambient light", "G"), g->ambient[1], 0.f, 1.f));
        rows.push_back(Slide(kLitAmbB, channel("Ambient light", "B"), g->ambient[2], 0.f, 1.f));
    } else rows.push_back(Dim(T("No Global Light in this scene (Hierarchy > + Create > Global Light).")));

    rows.push_back(Head(T("Ambient and exposure")));
    rows.push_back(Slide(kLitAmbient, T("Ambient intensity"), L.ambientIntensity, 0.f, 4.f));
    rows.push_back(Slide(kLitPreExposure, T("Pre-exposure"), L.preExposure, 0.1f, 4.f));

    rows.push_back(Head(T("Point and spot lights")));
    rows.push_back(Slide(kLitMaxPoint, T("Max point lights"), u32f(L.maxPointLights), 1.f, 16384.f, true));
    rows.push_back(Slide(kLitMaxSpot, T("Max spot lights"), u32f(L.maxSpotLights), 1.f, 4096.f, true));

    // Light Prism: clusters e controle manual (kLitCustom tambem controla a qualidade de sombra em Shadows).
    rows.push_back(Head(T("Light clusters (Light Prism)")));
    rows.push_back(Check(kLitCustom, T("Custom values (override the preset)"), L.custom));
    rows.push_back(Slide(kLitMaxLightsCluster, T("Max lights per cluster"), u32f(L.maxLightsPerCluster), 1.f, 256.f, true, {}, L.custom));
    rows.push_back(Slide(kLitIndicesCluster, T("Light indices per cluster"), u32f(L.indicesPerCluster), 1.f, 64.f, true, {}, L.custom));
    rows.push_back(Slide(kLitAutoRadius, T("Auto radius cutoff"), L.autoRadiusCutoff, 0.f, 0.2f, false, {}, L.custom));
}

// Linhas da secao Shadows (sombras do sol, qualidade, sombras pontuais/spot e oclusao ambiente).
void addShadowsRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    auto& L = ed.sceneInfo.render.lighting;
    auto u32f = [](tool::u32 v) { return static_cast<float>(v); };
    rows.push_back(Dim(F("These settings belong to the scene '%s' and are saved with it.", ed.sceneInfo.name.c_str())));

    rows.push_back(Head(T("Sun shadows")));
    if (const ed_::GlobalLight* g = settingsSunLight(ed)) {
        rows.push_back(Check(kLitSunShadow, T("Sun casts shadows"), g->castShadow));
    }
    rows.push_back(Check(kLitShadows, T("Enable shadows light prism"), L.shadows));
    rows.push_back(Slide(kLitShadowDistance, T("Max shadow distance (m, 0 = camera far)"), L.shadowDistance, 0.f, 500.f, false, {}, L.shadows));
    rows.push_back(Slide(kLitSplitLambda, T("Cascade split (0 uniform - 1 logarithmic)"), L.splitLambda, 0.f, 1.f, false, {}, L.shadows));
    rows.push_back(Slide(kLitBlend, T("Cascade blend"), L.blendFraction, 0.f, 0.5f, false, {}, L.shadows));
    rows.push_back(Slide(kLitCasterExt, T("Caster extension (m)"), L.casterExtension, 0.f, 200.f, false, {}, L.shadows));
    rows.push_back(Slide(kLitDepthBias, T("Depth bias (m)"), L.depthBias, 0.f, 0.5f, false, {}, L.shadows));
    rows.push_back(Slide(kLitNormalBias, T("Normal bias (texels)"), L.normalBias, 0.f, 4.f, false, {}, L.shadows));
    rows.push_back(Check(kLitSnap, T("Snap to texels (stable shadows, no shimmer)"), L.snapToTexels, L.shadows));

    rows.push_back(Head(T("Shadow quality (Light Prism)")));
    rows.push_back(Check(kLitCustom, T("Custom values (override the preset)"), L.custom));
    rows.push_back(Slide(kLitCascades, T("Shadow cascades"), u32f(L.csmCascades), 1.f, 4.f, true, {}, L.custom));
    {
        const int qi = L.shadowMapResolution <= 512 ? 0 : L.shadowMapResolution <= 1024 ? 1 : L.shadowMapResolution <= 2048 ? 2 : 3;
        rows.push_back(Drop(kLitShadowRes, T("Shadow map resolution (per cascade)"),
                            {std::string(T("Low (512)")), std::string(T("Medium (1024)")), std::string(T("High (2048)")), std::string(T("Ultra (4096)"))},
                            qi, L.custom));
    }
    {
        const int pi = L.pcfTaps <= 1 ? 0 : (L.pcfTaps <= 4 ? 1 : 2);
        rows.push_back(Drop(kLitPcf, T("Edge softness (PCF)"),
                            {std::string(T("Hard edges (1 tap)")), std::string(T("Soft 2x2 (4 taps)")), std::string(T("Softer 3x3 (9 taps)"))},
                            pi, L.custom));
    }

    rows.push_back(Head(T("Point and spot shadows")));
    rows.push_back(Slide(kLitPointShadowLights, T("Point and spot shadow lights"), u32f(L.pointShadowLights), 0.f, 4.f, true));
    {
        const int pi = L.pointShadowResolution <= 128 ? 0 : L.pointShadowResolution <= 256 ? 1 : L.pointShadowResolution <= 512 ? 2 : 3;
        rows.push_back(Drop(kLitPointShadowRes, T("Point/spot shadow resolution (per face)"), {"128", "256", "512", "1024"}, pi));
    }

    rows.push_back(Head(T("Ambient Occlusion (GTAO / SSAO)")));
    const bool canGtao = ed.apiActive != 0 && ed.gpuDev && ed.gpuDev->backend() != tool::rhi::Backend::GLES && ed.gpu.gtaoAvailable();
    rows.push_back(Check(kLitSsao, T("Ambient occlusion"), L.ssao));
    rows.push_back(Drop(kLitAoMethod, T("Ambient occlusion method"),
                        {std::string(T("GTAO (half resolution)")), std::string(T("SSAO (full resolution)"))},
                        L.aoMethod, L.ssao && canGtao));
    if (!canGtao) rows.push_back(Dim(T("This graphics API only has SSAO.")));
    rows.push_back(Slide(kLitSsaoKernel, T("AO samples (8, 16 or 32)"), u32f(L.ssaoKernel), 8.f, 32.f, true, {}, L.ssao));
    rows.push_back(Slide(kLitSsaoRadius, T("AO radius (m)"), L.ssaoRadius, 0.05f, 3.f, false, {}, L.ssao));
    rows.push_back(Slide(kLitSsaoBias, T("AO bias (m)"), L.ssaoBias, 0.f, 0.2f, false, {}, L.ssao));
    rows.push_back(Slide(kLitSsaoPower, T("AO power (contrast)"), L.ssaoPower, 0.1f, 4.f, false, {}, L.ssao));
}

// Categoria Advanced Light: SSR, luz volumetrica, GI por sondas e SSP.
void addAdvancedLightRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    auto& L = ed.sceneInfo.render.lighting;
    auto u32f = [](tool::u32 v) { return static_cast<float>(v); };
    rows.push_back(Head(T("Screen-Space Reflections (SSR)")));
    rows.push_back(Check(kLitSsr, T("Screen-space reflections (SSR)"), L.ssr));
    rows.push_back(Slide(kLitSsrStrength, T("SSR strength"), L.ssrStrength, 0.f, 1.f, false, {}, L.ssr));
    rows.push_back(Slide(kLitSsrSteps, T("SSR ray steps (quality)"), u32f(L.ssrSteps), 4.f, 64.f, true, {}, L.ssr));
    rows.push_back(Slide(kLitSsrMaxDist, T("SSR max distance (m)"), L.ssrMaxDist, 1.f, 200.f, false, {}, L.ssr));
    rows.push_back(Slide(kLitSsrThickness, T("SSR thickness (m)"), L.ssrThickness, 0.01f, 1.5f, false, {}, L.ssr));
    rows.push_back(Slide(kLitSsrRoughCutoff, T("SSR roughness cutoff"), L.ssrRoughCutoff, 0.15f, 1.f, false, {}, L.ssr));
    rows.push_back(Slide(kLitSsrBlur, T("SSR smoothing (denoise)"), L.ssrBlur, 0.f, 1.f, false, {}, L.ssr));
    rows.push_back(Slide(kLitSsrIgnoreCullDist, T("Ignore culling distance (m)"), L.ssrIgnoreCullDist, 0.f, 200.f, false, {}, L.ssr));
    if (L.ssr) {
      rows.push_back(Btn(kLitSsrRecvToggle, gSsrRecvOpen ? T("[-] Receive SSR - Render Layers") : T("[+] Receive SSR - Render Layers")));
      if (gSsrRecvOpen) {
        for (const auto& rl : ed.projSettings.renderLayers.layers) {
          if (rl.id >= editor::kMaxRenderLayers) continue;
          rows.push_back(Check(kLitSsrRecvBase + static_cast<int>(rl.id), rl.name + " (id " + std::to_string(rl.id) + ")", rl.reflects));
        }
      }
      rows.push_back(Btn(kLitSsrEmitToggle, gSsrEmitOpen ? T("[-] Emit SSR - Render Layers") : T("[+] Emit SSR - Render Layers")));
      if (gSsrEmitOpen) {
        for (const auto& rl : ed.projSettings.renderLayers.layers) {
          if (rl.id >= editor::kMaxRenderLayers) continue;
          rows.push_back(Check(kLitSsrEmitBase + static_cast<int>(rl.id), rl.name + " (id " + std::to_string(rl.id) + ")", rl.visibleInReflections));
        }
      }
    }
    // Poeira e qualidade valem tambem para luzes com ajuste proprio e janelas de luz: ficam livres com o global desligado.
    rows.push_back(Head(T("Volumetric light")));
    rows.push_back(Check(kVol, T("Volumetric light (all lights set to Use global)"), L.volumetric));
    rows.push_back(Slide(kVolIntensity, T("Beam intensity"), L.vol.intensity, 0.f, 10.f, false, {}, L.volumetric));
    rows.push_back(Slide(kVolDistance, T("Sun beam distance (m)"), L.vol.distance, 0.f, 250.f, false, {}, L.volumetric));
    rows.push_back(Slide(kVolDensity, T("Air density"), L.vol.density, 0.001f, 0.25f, false, {}, L.volumetric));
    rows.push_back(Slide(kVolAnisotropy, T("Directionality"), L.vol.anisotropy, -0.9f, 0.95f, false, {}, L.volumetric));
    rows.push_back(Slide(kVolDust, T("Dust amount"), L.volDust, 0.f, 1.f));
    rows.push_back(Slide(kVolDustScale, T("Dust scale"), L.volDustScale, 0.05f, 2.f, false, {}, L.volDust > 0.f));
    rows.push_back(Slide(kVolDustSpeed, T("Dust speed"), L.volDustSpeed, 0.f, 10.f, false, {}, L.volDust > 0.f));
    rows.push_back(Slide(kVolSteps, T("Beam steps (quality)"), u32f(L.volSteps), 8.f, 32.f, true));
    rows.push_back(Head(T("Global illumination (light probes)")));
    rows.push_back(Check(kGi, T("Global illumination without ray tracing"), L.probeGi));
    rows.push_back(Slide(kGiIntensity, T("Indirect light intensity"), L.probeGiIntensity, 0.f, 4.f, false, {}, L.probeGi));
    rows.push_back(Slide(kGiMinAmbient, T("Minimum ambient light"), L.probeGiMinAmbient, 0.f, 1.f, false, {}, L.probeGi));
    rows.push_back(Slide(kGiSpacing, T("Probe spacing (m)"), L.probeGiSpacing, 1.f, 4.f, false, {}, L.probeGi));
    rows.push_back(Check(kGiDebug, T("Debug: show GI probes"), L.probeGiDebug, L.probeGi));
    rows.push_back(Dim(T("Smaller spacing: more detail, shorter reach (16 probes around the camera).")));
    rows.push_back(Dim(T("With this on, ray-traced GI is not added (it would count the same light twice).")));
    rows.push_back(Head(T("World Subsurface Prismatic (SSP)")));
    rows.push_back(Check(kLitSssPrismatic, T("Subsurface Prismatic (stylized SSS)"), ed.sssCurve.enabled));
    rows.push_back(Btn(kLitSssOpen, T("Edit Subsurface curve")));
}

// Linhas da categoria Raytracing (Settings > Raytracing): mestre, backend, sombras por raio, AO, reflexos e GI.
// Os ids sao os mesmos de antes (applyFormRequest continua tratando cada um). O status da GPU fica no topo, para mostrar
// se o dispositivo tem ray tracing antes de o usuario mexer nas opcoes.
void addRaytracingRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    auto& L = ed.sceneInfo.render.lighting;
    auto u32f = [](tool::u32 v) { return static_cast<float>(v); };
    rows.push_back(Note(T(::editor::settings_model::RayTracingGpuStatusKey(ed.gpuDev && ed.gpuDev->supportsRayTracing()))));
    rows.push_back(Head(T("Ray tracing")));
    rows.push_back(Check(kLitRayTracing, T("Enable ray tracing"), L.rayTracing));
    rows.push_back(Drop(kLitRtBackend, T("RT backend"), {T("Auto (DXR -> Light Prism GPU)"), T("Light Prism (GPU BVH)"), T("GPU DXR / Vulkan RayQuery"), T("Hybrid (DXR + Light Prism)")}, L.rtBackend, L.rayTracing));
    rows.push_back(Drop(kLitRtScale, T("RT resolution scale"), {T("Full (100%)"), T("Half (50% - 4x faster)"), T("Quarter (25% - 16x faster)")}, L.rtScale, L.rayTracing));
    rows.push_back(Check(kLitRtDenoise, T("RT bilateral denoiser (edge-aware)"), L.rtDenoise, L.rayTracing));
    rows.push_back(Slide(kLitRtDenoiseStr, T("RT denoiser strength"), L.rtDenoiseStrength, 0.f, 1.f, false, {}, L.rayTracing && L.rtDenoise));
    rows.push_back(Check(kLitRtTemporal, T("RT temporal accumulation (GI/AO, uses motion vectors)"), L.rtTemporal, L.rayTracing));
    if (L.rayTracing) {
      rows.push_back(Btn(kLitRtLayerToggle, gRtLayersOpen ? T("[-] Ray Tracing - Render Layers") : T("[+] Ray Tracing - Render Layers")));
      if (gRtLayersOpen) {
        for (const auto& rl : ed.projSettings.renderLayers.layers) {
          if (rl.id >= editor::kMaxRenderLayers) continue;
          const bool on = (L.rtLayerMask & (1ull << rl.id)) != 0ull;
          rows.push_back(Check(kLitRtLayerBase + static_cast<int>(rl.id), rl.name + " (id " + std::to_string(rl.id) + ")", on));
        }
      }
    }
    rows.push_back(Head(T("Sun shadows")));
    rows.push_back(Check(kLitRtShadows, T("Ray-traced sun shadows (GPU & Light Prism)"), L.rtShadows, L.rayTracing));
    rows.push_back(Slide(kLitRtShadowDist, T("RT shadow distance (m)"), L.rtShadowDistance, 1.f, 200.f, false, {}, L.rayTracing && L.rtShadows));
    rows.push_back(Slide(kLitRtShadowSoft, T("RT shadow softness (rad)"), L.rtShadowSoftness, 0.f, 0.15f, false, {}, L.rayTracing && L.rtShadows));
    rows.push_back(Slide(kLitRtShadowSamples, T("RT shadow samples"), u32f(L.rtShadowSamples), 1.f, 8.f, true, {}, L.rayTracing && L.rtShadows));
    rows.push_back(Check(kLitRtLocalShadows, T("Ray-traced local shadows (Point/Spot)"), L.rtLocalShadows, L.rayTracing));
    rows.push_back(Head(T("Ambient occlusion")));
    rows.push_back(Check(kLitRtAo, (L.rtAo && (L.ssao || L.probeGi)) ? T("Ray-traced ambient occlusion (Light Prism) - inactive: SSAO/GTAO or probe GI is on") : T("Ray-traced ambient occlusion (Light Prism)"), L.rtAo, L.rayTracing));
    rows.push_back(Slide(kLitRtAoRays, T("RT AO rays per pixel"), u32f(L.rtAoRays), 1.f, 64.f, true, {}, L.rayTracing && L.rtAo));
    rows.push_back(Slide(kLitRtAoRadius, T("RT AO radius (m)"), L.rtAoRadius, 0.05f, 5.f, false, {}, L.rayTracing && L.rtAo));
    rows.push_back(Head(T("Reflections and illumination")));
    rows.push_back(Check(kLitRtRefl, T("Ray-traced reflections (Light Prism)"), L.rtReflections, L.rayTracing));
    rows.push_back(Slide(kLitRtReflDist, T("RT reflection distance (m)"), L.rtReflectionDistance, 1.f, 200.f, false, {}, L.rayTracing && L.rtReflections));
    rows.push_back(Check(kLitRtGi, (L.rtGi && L.probeGi) ? T("Ray-traced illumination (GI) - inactive: probe GI is on") : T("Ray-traced illumination (GI)"), L.rtGi, L.rayTracing));
    rows.push_back(Slide(kLitRtGiRays, T("RT GI rays per pixel"), u32f(L.rtGiRays), 1.f, 16.f, true, {}, L.rayTracing && L.rtGi));
    rows.push_back(Slide(kLitRtGiDist, T("RT GI distance (m)"), L.rtGiDistance, 0.5f, 50.f, false, {}, L.rayTracing && L.rtGi));
}

// Linhas de pos-processamento global (categoria Post Processing): Bloom, Fog e PostFx.
void addPostRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    auto& r = ed.sceneInfo.render;
    auto& L = r.lighting;
    rows.push_back(Head(T("Bloom & Atmospheric Fog")));
    rows.push_back(Check(kLitBloom, T("Bloom (glow of emissive objects)"), L.bloom));
    rows.push_back(Slide(kLitBloomStrength, T("Bloom strength"), L.bloomStrength, 0.f, 4.f, false, {}, L.bloom));
    rows.push_back(Check(kLitAerialFog, T("Aerial Perspective / Height Fog"), r.aerialFog.enabled));
    if (r.aerialFog.enabled) {
        rows.push_back(Slide(kLitAerialDensity, T("Aerial density"), r.aerialFog.density, 0.f, 0.01f, false, F("%.4f", r.aerialFog.density)));
        rows.push_back(Slide(kLitAerialStart, T("Aerial start distance (m)"), r.aerialFog.startDist, 0.f, 2000.f));
        rows.push_back(Slide(kLitAerialHeight, T("Fog base height (m)"), r.aerialFog.heightBase, -200.f, 500.f));
        rows.push_back(Slide(kLitAerialFalloff, T("Height falloff"), r.aerialFog.heightFalloff, 0.f, 0.1f, false, F("%.3f", r.aerialFog.heightFalloff)));
        rows.push_back(Slide(kLitAerialMax, T("Max haze opacity"), r.aerialFog.maxOpacity, 0.f, 1.f));
    }
    rows.push_back(Head(T("Global post-processing")));
    const tool::PostFx& p = r.post;
    rows.push_back(Check(kLitPostEnabled, T("Enable post-processing"), p.enabled));
    if (p.enabled) {
        rows.push_back(Slide(kLitPostExposure, T("Exposure (EV)"), p.exposure, -3.f, 3.f));
        rows.push_back(Slide(kLitPostContrast, T("Contrast"), p.contrast, 0.5f, 1.8f));
        rows.push_back(Slide(kLitPostSaturation, T("Saturation"), p.saturation, 0.f, 2.f));
        rows.push_back(Slide(kLitPostTintR, channel("Tint color", "R"), p.tint[0], 0.f, 1.f));
        rows.push_back(Slide(kLitPostTintG, channel("Tint color", "G"), p.tint[1], 0.f, 1.f));
        rows.push_back(Slide(kLitPostTintB, channel("Tint color", "B"), p.tint[2], 0.f, 1.f));
        rows.push_back(Slide(kLitPostTintStrength, T("Tint strength"), p.tintStrength, 0.f, 1.f));
        rows.push_back(Slide(kLitPostVignette, T("Vignette"), p.vignette, 0.f, 1.f));
        if (p.vignette > 0.f) rows.push_back(Slide(kLitPostVignetteSize, T("Vignette size"), p.vignetteSize, 0.2f, 1.4f));
        rows.push_back(Slide(kLitPostSharpen, T("Sharpen"), p.sharpen, 0.f, 1.f));
        rows.push_back(Btn(kLitPostReset, T("Reset effect")));
    }
    rows.push_back(Dim(T("Applies to every camera. A camera can add to it or replace it (Inspector > Camera).")));
}

void addSoundRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    const auto& au = ed.projSettings.audio;
    rows.push_back(Head(T("Audio Output")));
    rows.push_back(Drop(kSndFormat, T("Audio format"), {T("PCM 32-bit Float"), T("PCM 16-bit"), T("Compressed (Vorbis/Opus)")}, au.format));
    rows.push_back(Check(kSndStereo, T("Stereo output (off = Mono)"), au.stereo));
    rows.push_back(Drop(kSndMode, T("Listening mode"), {T("Headset"), T("Speakers"), T("TV")}, au.outputMode));
    rows.push_back(Head(T("Audio Channels")));
    for (std::size_t i = 0; i < au.channels.size(); ++i) {
        const auto& c = au.channels[i];
        rows.push_back(Slide(kSndVolBase + static_cast<int>(i), c.name + " " + T("volume"), c.volume, 0.f, 2.f));
        rows.push_back(Check(kSndMuteBase + static_cast<int>(i), T("Mute ") + c.name, c.muted));
        if (i > 0) rows.push_back(Btn(kSndDelBase + static_cast<int>(i), T("Delete ") + c.name));
    }
    rows.push_back(Txt(kSndNewName, T("New channel name"), gSndNewChannelName));
    rows.push_back(Btn(kSndAdd, T("Create audio channel")));
}

void addExportRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    const auto& ex = ed.projSettings.exportPreset;
    std::vector<std::string> plats;
    for (const auto* p : editor::kExportPlatforms) plats.emplace_back(p);
    rows.push_back(Head(T("Export Preset")));
    rows.push_back(Drop(kExpPlatform, T("Target platform"), std::move(plats), ex.platform));
    rows.push_back(Txt(kExpAppName, T("Executable name"), std::string(ex.appName)));
    rows.push_back(Check(kExpCompress, T("Compress assets"), ex.compressAssets));
    rows.push_back(Check(kExpStrip, T("Strip editor data"), ex.stripEditorData));
    rows.push_back(Btn(kExpOpenWindow, T("Open Export Game window")));
}

void addPlatformRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    const auto& pl = ed.projSettings.platform;
    rows.push_back(Head(T("Platform & Runtime Storage")));
    rows.push_back(Check(kPlatDirectStorage, T("DirectStorage streaming"), pl.directStorage));
    rows.push_back(Check(kPlatShaderCache, T("Persistent GPU shader cache"), pl.shaderCache));
    rows.push_back(Dim(T("Saved in project.json for runtime and exported builds.")));
}

// Linhas da secao Tags. Tags internas, ligacoes, criar ligacao, tags do projeto e renomeacao.
void addTagsRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    rows.push_back(Head(T("Built-in tags (used by the engine)")));
    for (auto& b : ed_::kBuiltinTags) rows.push_back(Note(std::string(b.name) + "  -  " + T(b.meaning)));
    rows.push_back(Dim(T("Built-in tags cannot be renamed. To use your own name, link it below.")));
    rows.push_back(Head(T("Links (your tag -> built-in tag)")));
    for (std::size_t i = 0; i < ed.projSettings.links.size(); ++i) {
        const auto& l = ed.projSettings.links[i];
        rows.push_back(Note("\"" + l.alias + "\"  ->  \"" + l.target + "\""));
        rows.push_back(Btn(kTagRemoveBase + static_cast<int>(i), T("Remove link")));
    }
    rows.push_back(Txt(kTagAlias, T("your tag (e.g. jogador)"), gTagsForm.alias));
    {
        std::vector<std::string> names;
        for (auto& b : ed_::kBuiltinTags) names.push_back(b.name);
        rows.push_back(Drop(kTagTarget, T("Link to"), names, gTagsForm.target));
    }
    rows.push_back(Btn(kTagLink, T("Link")));
    rows.push_back(Head(T("All tags in this project")));
    for (tool::TagId i = 0; i < ed.scene.tags().size(); ++i) {
        const std::string name(ed.scene.tags().name(i));
        const bool builtin = ed_::isBuiltinTag(name);
        size_t users = 0;
        ed.scene.world().eachEntity([&](tool::Entity e) { if (ed.scene.world().tagMask(e).test(i)) ++users; });
        Row line = Note(name + (builtin ? "  [built-in]" : ""));
        line.note = std::to_string(users) + (users == 1 ? " object" : " objects");
        rows.push_back(line);
        if (gTagsForm.renaming == static_cast<int>(i)) {
            rows.push_back(Txt(kTagRenameText, T("New name"), gTagsForm.renameBuf));
            rows.push_back(Btn(kTagRenameCancel, T("cancel")));
        } else if (!builtin) {
            rows.push_back(Btn(kTagRenameBase + static_cast<int>(i), T("Rename")));
        }
    }
    if (!gTagsForm.msg.empty()) rows.push_back(Note(gTagsForm.msg));
    rows.push_back(Dim(T("Renaming a tag changes it in every object and in the other scene files.")));
}

// Linhas da secao Project (drawProjectTab).
void addProjectRows(Editor& ed, editor::settings_form::Rows& rows) {
    using namespace formrow;
    rows.push_back(Head(T("External code editor")));
    rows.push_back(Txt(kProjEditor, T("Editor command"), ed.projSettings.externalEditor));
    rows.push_back(Dim(T("empty = system default (Notepad on Windows)")));
    rows.push_back(Dim(T("Examples: code   |   notepad++.exe   |   C:\\Program Files\\Notepad++\\notepad++.exe. Run directly, never through a shell.")));
    rows.push_back(Head(T("Export")));
    rows.push_back(Dim(T("Fill in File > Editor info, then use File > Export game.")));
    rows.push_back(Head(T("Sprite")));
    rows.push_back(Slide(kProjSpriteW, T("New image width"), static_cast<float>(ed.projSettings.spriteNewW), 1.f, 8192.f, true));
    rows.push_back(Slide(kProjSpriteH, T("New image height"), static_cast<float>(ed.projSettings.spriteNewH), 1.f, 8192.f, true));
    rows.push_back(Dim(T("Default size of the image created by Sprite > Generate image (pixels).")));
}

// Aplica um pedido de linha (settings_form.hpp) no Editor: grava o valor do controle.
// Slider usa value; Check usa on; Dropdown e Radio usam index; Text usa text; Button ignora os outros campos.
void applyFormRequest(Editor& ed, int id, float value, bool on, int index, const std::string& text) {
    auto& r = ed.sceneInfo.render;
    auto& L = r.lighting;
    auto u32v = [](float v) { return static_cast<tool::u32>(v < 0.f ? 0.f : v + 0.5f); };
    if (id != kCfgDelete) gCfgForm.arm.Cancel();   // mexer em outra linha desarma o Delete
    switch (id) {
        // Presets de configuracao (topo de Settings)
        case kCfgEdit: openConfigPicker(ed); break;
        case kCfgName: gCfgForm.name = text; break;
        case kCfgSave: {
            std::string err;
            if (editor::config_preset::save(ed.project.root.string(), gCfgForm.name, ed.sceneInfo, err))
                gCfgForm.msg = std::string(T("Saved")) + ": " + editor::config_preset::sanitizeName(gCfgForm.name);
            else gCfgForm.msg = std::string(T("Could not save")) + ": " + err;
            break;
        }
        case kCfgDelete: {
            const std::string path = cfgPathForName(ed);
            std::error_code ec;
            if (path.empty() || !std::filesystem::is_regular_file(path, ec)) { gCfgForm.msg = T("No config with that name"); break; }
            if (!gCfgForm.arm.Click(kCfgDelete)) break;   // 1o clique: so arma (o botao passa a pedir confirmacao)
            std::string err;
            gCfgForm.msg = editor::config_preset::remove(path, err) ? std::string(T("Deleted")) + ": " + gCfgForm.name
                                                                    : std::string(T("Could not delete")) + ": " + err;
            break;
        }
        // Game
        case kGameGridScene: ed.showGridScene = on; ed.settingsDirty = true; break;
        case kGameGridGame: ed.showGridGame = on; ed.settingsDirty = true; break;
        case kGameGizmos: ed.showGizmos = on; ed.settingsDirty = true; break;
        case kGameSplit:
            ed.sceneInfo.splitVertical = ::editor::settings_model::SplitIsVertical(index);
            ed.settingsDirty = true;
            break;
        case kGameSplitFill: ed.sceneInfo.splitFill = on; ed.settingsDirty = true; break;
        case kGameSkyEnabled: ed.sceneInfo.sky.enabled = on; ed.settingsDirty = true; break;
        case kGameSkyRed: ed.sceneInfo.sky.solid[0] = value; ed.settingsDirty = true; break;
        case kGameSkyGreen: ed.sceneInfo.sky.solid[1] = value; ed.settingsDirty = true; break;
        case kGameSkyBlue: ed.sceneInfo.sky.solid[2] = value; ed.settingsDirty = true; break;
        case kGameSkyAlpha: ed.sceneInfo.sky.solid[3] = std::clamp(value, 0.f, 1.f); ed.settingsDirty = true; break;
        // Physics (sem marca de sujo)
        case kPhysEnabled: ed.sceneInfo.physics.enabled = on; break;
        case kPhysGravX: ed.sceneInfo.physics.gravity[0] = value; break;
        case kPhysGravY: ed.sceneInfo.physics.gravity[1] = value; break;
        case kPhysGravZ: ed.sceneInfo.physics.gravity[2] = value; break;
        case kPhysIterations: ed.sceneInfo.physics.solverIterations = static_cast<int>(value + 0.5f); break;
        case kPhysStepHz: ed.sceneInfo.physics.stepHz = static_cast<int>(value + 0.5f); break;
        case kPhysColliders: ed.sceneInfo.physics.drawColliders = on; break;
        case kPhysSimRadius: ed.sceneInfo.physics.simRadius = value; break;
        case kPhysSoftStep: ed.sceneInfo.physics.softStep = on; break;
        case kPhysWarmStart: ed.sceneInfo.physics.warmStarting = on; break;
        case kPhysIslands: ed.sceneInfo.physics.islands = on; break;
        case kPhysInterp: ed.sceneInfo.physics.interpolation = on; break;
        case kPhysContactHz: ed.sceneInfo.physics.contactHertz = value; ::editor::clampPhysicsSettings(ed.sceneInfo.physics); break;
        case kPhysContactDamp: ed.sceneInfo.physics.contactDampingRatio = value; ::editor::clampPhysicsSettings(ed.sceneInfo.physics); break;
        // Optimizing
        case kOptFps: ed.fpsMode = index; ed.fpsDirty = true; ed.settingsDirty = true; break;
        case kOptChunkCache:
            ed.chunkCacheMax = static_cast<size_t>(::editor::settings_model::ClampChunkCacheSize(static_cast<int>(value + 0.5f)));
            ed.settingsDirty = true;
            break;
        case kOptUiScale:
            ed.theme.scale = ::editor::settings_model::ClampInterfaceScale(value);
            editor::ui_style::interfaceFactor() = ed.theme.scale / editor::Theme::kDefaultScale;
            editor::ui_style::refreshScale();
            ed.settingsDirty = true;
            break;
        case kOptIdle: ed.idleRendering = on; ed.settingsDirty = true; break;
        case kOptUiAnim: editor::uianim::setEnabled(on); ed.settingsDirty = true; break;
        case kOptSimplify: ed.simplifyFar = on; ed.settingsDirty = true; break;
        case kOptSimplifyDist: ed.simplifyDistance = ::editor::settings_model::ClampSimplifyDistance(value); ed.settingsDirty = true; break;
        case kOptSimplifyAmount: ed.simplifyAmount = ::editor::settings_model::ClampSimplifyAmount(value); ed.settingsDirty = true; break;
        case kOptFsr: r.fsr1 = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kOptGraphicsPreset:
            ed.graphicsPreset = std::clamp(index, 0, ::editor::kGraphicsPresetCount - 1);
            ::editor::applyGraphicsPreset(ed.graphicsPreset, r, ed.renderScale, ed.renderScaleSet, ed.aaMode);
            ed.settingsDirty = true;
            ed.requestFrame();
            break;
        case kOptFsrSharp: r.fsrSharpness = std::clamp(value, 0.f, 1.f); ed.settingsDirty = true; ed.requestFrame(); break;
        case kOptFsr4: r.fsr4 = on; ed.fsr4NoteShown = false; ed.settingsDirty = true; ed.requestFrame(); break;
        case kOptFrameGen: r.frameGen = on; ed.settingsDirty = true; break;   // so guarda a escolha (ainda nao integrado)
        case kOptFsrQuality: r.fsrQuality = ::editor::clampFsrQuality(index); ed.settingsDirty = true; ed.requestFrame(); break;
        case kOptFsrCustomScale: r.fsrCustomScale = std::clamp(value, 0.5f, 1.f); ed.settingsDirty = true; ed.requestFrame(); break;
        case kOptOccMode:
            if (index == 2) { r.occlusionCull = false; r.occlusionMode = "off"; }
            else { r.occlusionCull = true; r.occlusionMode = (index == 1) ? "cpu" : "gpu"; }
            ed.settingsDirty = true; ed.requestFrame();
            break;
        // Language
        case kLangPack: {
            auto& i18n = editor::I18n::get();
            if (index < 0 || index >= static_cast<int>(i18n.packs().size())) break;
            const std::string code = i18n.packs()[static_cast<std::size_t>(index)].code;
            if (i18n.select(code)) ed.langDirty = true;
            break;
        }
        case kLangReload: {
            auto& i18n = editor::I18n::get();
            const std::string cur = i18n.code();
            i18n.scan(i18n.dir());
            i18n.select(cur);
            break;
        }
        case kLangExport: {
            auto& i18n = editor::I18n::get();
            ed.langStatus = i18n.exportTemplate(i18n.dir() + "/modelo.json") ? F("template written to %s/modelo.json", i18n.dir().c_str()) : std::string(T("failed to save"));
            break;
        }
        // Project
        case kProjSpriteW:
            ed.projSettings.spriteNewW = std::clamp(static_cast<int>(value + 0.5f), 1, 8192);
            ed.projSettings.save(ed.project);
            break;
        case kProjSpriteH:
            ed.projSettings.spriteNewH = std::clamp(static_cast<int>(value + 0.5f), 1, 8192);
            ed.projSettings.save(ed.project);
            break;
        case kProjEditor:
            ed_::ser::copyStr(ed.projSettings.externalEditor, sizeof ed.projSettings.externalEditor, text);
            ed.projSettings.save(ed.project);
            break;
        // Tags
        case kTagTarget: gTagsForm.target = ::editor::settings_model::ClampChoice(index, static_cast<int>(ed_::kBuiltinTags.size())); break;
        case kTagAlias: gTagsForm.alias = text; break;
        case kTagLink:
            if (gTagsForm.alias.empty()) break;
            {
                const std::string alias = gTagsForm.alias.substr(0, 47);   // alias limitado a 47 bytes
                const int target = ::editor::settings_model::ClampChoice(gTagsForm.target, static_cast<int>(ed_::kBuiltinTags.size()));
                if (ed.projSettings.link(alias, ed_::kBuiltinTags[static_cast<size_t>(target)].name)) {
                    ed.scene.tag(alias);
                    ed.projSettings.save(ed.project);
                    gTagsForm.msg.clear();
                    gTagsForm.alias.clear();
                } else {
                    gTagsForm.msg = T("Could not link: the name is empty, too long, or is itself a built-in tag.");
                }
            }
            break;
        case kTagRenameText:
            if (gTagsForm.renaming >= 0) {
                gTagsForm.msg = ed.renameTag(static_cast<tool::TagId>(gTagsForm.renaming), text) ? "" : T("Could not rename: the name is empty, too long, already used, or a built-in tag.");
                gTagsForm.renaming = -1;
            }
            break;
        case kTagRenameCancel: gTagsForm.renaming = -1; break;
        // Lighting: cena
        case kLitFrustum: r.frustumCull = on; ed.settingsDirty = true; break;
        case kLitOcclusion: r.occlusionCull = on; ed.settingsDirty = true; break;
        case kLitDrawDistance: r.drawDistance = value; ed.settingsDirty = true; break;
        case kLitAerialFog: r.aerialFog.enabled = on; ed.settingsDirty = true; break;
        case kLitAerialDensity: r.aerialFog.density = std::clamp(value, 0.f, 0.05f); ed.settingsDirty = true; break;
        case kLitAerialStart: r.aerialFog.startDist = std::clamp(value, 0.f, 5000.f); ed.settingsDirty = true; break;
        case kLitAerialHeight: r.aerialFog.heightBase = std::clamp(value, -1000.f, 2000.f); ed.settingsDirty = true; break;
        case kLitAerialFalloff: r.aerialFog.heightFalloff = std::clamp(value, 0.f, 0.5f); ed.settingsDirty = true; break;
        case kLitAerialMax: r.aerialFog.maxOpacity = std::clamp(value, 0.f, 1.f); ed.settingsDirty = true; break;
        // Fundo da cena 2D (RGB 0..1): a cor e usada como limpeza da vista em cena 2D (ver editor_state.hpp)
        case kBg2dR: case kBg2dG: case kBg2dB:
            ed.sceneInfo.background[id - kBg2dR] = std::clamp(value, 0.f, 1.f); ed.settingsDirty = true; break;
        // Lighting: sol (so existe com um GlobalLight na cena)
        case kLitSunR: case kLitSunG: case kLitSunB: case kLitSunA: case kLitSunIntensity: case kLitSunAzimuth: case kLitSunElevation:
        case kLitAmbR: case kLitAmbG: case kLitAmbB: case kLitSunShadow: {
            ed_::GlobalLight* g = settingsSunLight(ed);
            if (!g) break;
            switch (id) {
                case kLitSunR: g->color[0] = value; break;
                case kLitSunG: g->color[1] = value; break;
                case kLitSunB: g->color[2] = value; break;
                case kLitSunA: g->color[3] = std::clamp(value, 0.f, 1.f); break;
                case kLitSunIntensity: g->intensity = value; break;
                case kLitSunAzimuth: g->azimuth = value; break;
                case kLitSunElevation: g->elevation = value; break;
                case kLitAmbR: g->ambient[0] = value; break;
                case kLitAmbG: g->ambient[1] = value; break;
                case kLitAmbB: g->ambient[2] = value; break;
                default: g->castShadow = on; break;   // kLitSunShadow
            }
            ed.settingsDirty = true;
            break;
        }
        // Lighting: qualidade
        case kLitTier: L.tier = index; ed.settingsDirty = true; break;
        case kLitCustom: L.custom = on; ed.settingsDirty = true; break;
        case kLitCascades: L.csmCascades = u32v(value); ed.settingsDirty = true; break;
        case kLitShadowRes: L.shadowMapResolution = 512u << ::editor::settings_model::ClampChoice(index, 4); ed.settingsDirty = true; break;
        case kLitPcf: L.pcfTaps = index == 0 ? 1u : (index == 1 ? 4u : 9u); ed.settingsDirty = true; break;
        case kLitMaxLightsCluster: L.maxLightsPerCluster = u32v(value); ed.settingsDirty = true; break;
        case kLitIndicesCluster: L.indicesPerCluster = u32v(value); ed.settingsDirty = true; break;
        case kLitAutoRadius: L.autoRadiusCutoff = value; ed.settingsDirty = true; break;
        // Lighting: orcamento
        case kLitMaxPoint: L.maxPointLights = u32v(value); ed.settingsDirty = true; break;
        case kLitMaxSpot: L.maxSpotLights = u32v(value); ed.settingsDirty = true; break;
        // Lighting: sombras do sol
        case kLitShadows: L.shadows = on; ed.settingsDirty = true; break;
        case kLitShadowDistance: L.shadowDistance = value; ed.settingsDirty = true; break;
        case kLitSplitLambda: L.splitLambda = value; ed.settingsDirty = true; break;
        case kLitBlend: L.blendFraction = value; ed.settingsDirty = true; break;
        case kLitCasterExt: L.casterExtension = value; ed.settingsDirty = true; break;
        case kLitDepthBias: L.depthBias = value; ed.settingsDirty = true; break;
        case kLitNormalBias: L.normalBias = value; ed.settingsDirty = true; break;
        case kLitSnap: L.snapToTexels = on; ed.settingsDirty = true; break;
        case kLitPointShadowLights: L.pointShadowLights = u32v(value); ed.settingsDirty = true; break;
        case kLitPointShadowRes: L.pointShadowResolution = 128u << ::editor::settings_model::ClampChoice(index, 4); ed.settingsDirty = true; break;
        // Lighting: SSAO, ray tracing, bloom, ambiente (sempre pede novo quadro para refletir na vista)
        case kLitSsao: L.ssao = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitAoMethod: L.aoMethod = std::clamp(index, 0, 1); ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitSsaoKernel: L.ssaoKernel = u32v(value); ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitSsaoRadius: L.ssaoRadius = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitSsaoBias: L.ssaoBias = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitSsaoPower: L.ssaoPower = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitSsrSteps: L.ssrSteps = u32v(value); ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitSsrMaxDist: L.ssrMaxDist = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitSsrThickness: L.ssrThickness = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitSsrRoughCutoff: L.ssrRoughCutoff = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitSsrBlur: L.ssrBlur = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitSsr: L.ssr = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitSsrStrength: L.ssrStrength = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitSsrIgnoreCullDist: L.ssrIgnoreCullDist = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitSsrRecvToggle: gSsrRecvOpen = !gSsrRecvOpen; ed.requestFrame(); break;
        case kLitSsrEmitToggle: gSsrEmitOpen = !gSsrEmitOpen; ed.requestFrame(); break;
        case kLitSssPrismatic: ed.sssCurve.enabled = on; ed.requestFrame(); break;
        case kLitSssOpen: ed.showSssCurve = true; ed.requestFrame(); break;
        case kLitRayTracing: L.rayTracing = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtAo: L.rtAo = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtAoRays: L.rtAoRays = u32v(value); ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtAoRadius: L.rtAoRadius = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtShadows: L.rtShadows = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtShadowDist: L.rtShadowDistance = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtRefl: L.rtReflections = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtReflDist: L.rtReflectionDistance = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtGi: L.rtGi = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtGiRays: L.rtGiRays = u32v(value); ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtGiDist: L.rtGiDistance = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtBackend: L.rtBackend = std::clamp(index, 0, 3); ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtScale: L.rtScale = std::clamp(index, 0, 2); ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtDenoise: L.rtDenoise = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtDenoiseStr: L.rtDenoiseStrength = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtTemporal: L.rtTemporal = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtLocalShadows: L.rtLocalShadows = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtShadowSoft: L.rtShadowSoftness = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtShadowSamples: L.rtShadowSamples = u32v(value); ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitRtLayerToggle: gRtLayersOpen = !gRtLayersOpen; ed.requestFrame(); break;
        case kRtPreset: ::editor::applyRaytracingPreset(index, L); ed.settingsDirty = true; ed.requestFrame(); break;
        case kGi: L.probeGi = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kGiIntensity: L.probeGiIntensity = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kGiMinAmbient: L.probeGiMinAmbient = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kGiSpacing: L.probeGiSpacing = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kGiDebug: L.probeGiDebug = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kVol: L.volumetric = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kVolIntensity: L.vol.intensity = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kVolDistance: L.vol.distance = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kVolDensity: L.vol.density = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kVolAnisotropy: L.vol.anisotropy = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kVolDust: L.volDust = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kVolDustScale: L.volDustScale = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kVolDustSpeed: L.volDustSpeed = std::clamp(value, 0.f, 10.f); ed.settingsDirty = true; ed.requestFrame(); break;
        case kVolSteps: L.volSteps = u32v(value); ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitBloom: L.bloom = on; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitBloomStrength: L.bloomStrength = value; ed.settingsDirty = true; ed.requestFrame(); break;
        case kLitAmbient: L.ambientIntensity = value; ed.settingsDirty = true; break;
        case kLitPreExposure: L.preExposure = value; ed.settingsDirty = true; break;
        // Lighting: pos-processamento global
        case kLitPostEnabled: r.post.enabled = on; ed.settingsDirty = true; break;
        case kLitPostExposure: r.post.exposure = value; ed.settingsDirty = true; break;
        case kLitPostContrast: r.post.contrast = value; ed.settingsDirty = true; break;
        case kLitPostSaturation: r.post.saturation = value; ed.settingsDirty = true; break;
        case kLitPostTintR: r.post.tint[0] = value; ed.settingsDirty = true; break;
        case kLitPostTintG: r.post.tint[1] = value; ed.settingsDirty = true; break;
        case kLitPostTintB: r.post.tint[2] = value; ed.settingsDirty = true; break;
        case kLitPostTintStrength: r.post.tintStrength = value; ed.settingsDirty = true; break;
        case kLitPostVignette: r.post.vignette = value; ed.settingsDirty = true; break;
        case kLitPostVignetteSize: r.post.vignetteSize = value; ed.settingsDirty = true; break;
        case kLitPostSharpen: r.post.sharpen = value; ed.settingsDirty = true; break;
        case kLitPostReset: {
            const bool add = r.post.additive;
            r.post = tool::PostFx{};
            r.post.enabled = true;
            r.post.additive = add;
            ed.settingsDirty = true;
            break;
        }
        default:
            if (id >= kSndVolBase && id < kSndVolBase + 32) {
              const std::size_t idx = static_cast<std::size_t>(id - kSndVolBase);
              if (idx < ed.projSettings.audio.channels.size()) {
                ed.projSettings.audio.channels[idx].volume = value;
                ed.projSettings.save(ed.project);
              }
              break;
            }
            if (id >= kSndMuteBase && id < kSndMuteBase + 32) {
              const std::size_t idx = static_cast<std::size_t>(id - kSndMuteBase);
              if (idx < ed.projSettings.audio.channels.size()) {
                ed.projSettings.audio.channels[idx].muted = on;
                ed.projSettings.save(ed.project);
              }
              break;
            }
            if (id >= kSndDelBase && id < kSndDelBase + 32) {
              const std::size_t idx = static_cast<std::size_t>(id - kSndDelBase);
              if (idx > 0 && idx < ed.projSettings.audio.channels.size()) {
                ed.projSettings.audio.channels.erase(ed.projSettings.audio.channels.begin() + static_cast<std::ptrdiff_t>(idx));
                ed.projSettings.save(ed.project);
              }
              break;
            }
            if (id == kSndFormat) { ed.projSettings.audio.format = std::clamp(index, 0, 2); ed.projSettings.save(ed.project); break; }
            if (id == kSndStereo) { ed.projSettings.audio.stereo = on; ed.projSettings.save(ed.project); break; }
            if (id == kSndMode) { ed.projSettings.audio.outputMode = std::clamp(index, 0, 2); ed.projSettings.save(ed.project); break; }
            if (id == kSndNewName) { gSndNewChannelName = text; break; }
            if (id == kSndAdd) {
              if (!gSndNewChannelName.empty() && ed.projSettings.audio.channels.size() < 16) {
                ed.projSettings.audio.channels.push_back({gSndNewChannelName.substr(0, 32), 1.f, false});
                ed.projSettings.save(ed.project);
              }
              break;
            }
            if (id == kExpPlatform) { ed.projSettings.exportPreset.platform = std::clamp(index, 0, static_cast<int>(editor::kExportPlatforms.size()) - 1); ed.projSettings.save(ed.project); break; }
            if (id == kExpAppName) { editor::ser::copyStr(ed.projSettings.exportPreset.appName, sizeof ed.projSettings.exportPreset.appName, text.empty() ? "MyGame" : text); ed.projSettings.save(ed.project); break; }
            if (id == kExpCompress) { ed.projSettings.exportPreset.compressAssets = on; ed.projSettings.save(ed.project); break; }
            if (id == kExpStrip) { ed.projSettings.exportPreset.stripEditorData = on; ed.projSettings.save(ed.project); break; }
            if (id == kExpOpenWindow) { ed.showExport = true; ed.requestFrame(); break; }
            if (id == kNtbcOnImport) { ed.projSettings.ntbc.compressOnImport = on; ed.projSettings.save(ed.project); break; }
            if (id == kNtbcSteps) { ed.projSettings.ntbc.trainSteps = ::editor::ntbc_import::Settings::clampSteps(static_cast<int>(value + 0.5f)); ed.projSettings.save(ed.project); break; }
            if (id == kNtbcBc4) { ed.projSettings.ntbc.bc4SingleChannel = on; ed.projSettings.save(ed.project); break; }
            if (id == kNtbcCompressAll) {
              if (!::editor::ntbc_import::service().job.running()) ::editor::ntbc_import::enqueue(::editor::ntbc_import::listImages(ed.project.assetsDir()));
              ed.requestFrame();
              break;
            }
            if (id == kPlatDirectStorage) { ed.projSettings.platform.directStorage = on; ed.projSettings.save(ed.project); break; }
            if (id == kPlatShaderCache) { ed.projSettings.platform.shaderCache = on; ed.projSettings.save(ed.project); break; }
            if (id >= kLitRtLayerBase && id < kLitRtLayerBase + static_cast<int>(editor::kMaxRenderLayers)) {
              const std::uint64_t bit = 1ull << static_cast<std::uint32_t>(id - kLitRtLayerBase);
              if (on) L.rtLayerMask |= bit;
              else L.rtLayerMask &= ~bit;
              ed.settingsDirty = true;
              ed.requestFrame();
              break;
            }
            if (id >= kLitSsrRecvBase && id < kLitSsrRecvBase + static_cast<int>(editor::kMaxRenderLayers)) {
              if (auto* rl = ed.projSettings.renderLayers.findById(static_cast<std::uint32_t>(id - kLitSsrRecvBase))) {
                rl->reflects = on;
                ed.projSettings.save(ed.project);
                ed.requestFrame();
              }
              break;
            }
            if (id >= kLitSsrEmitBase && id < kLitSsrEmitBase + static_cast<int>(editor::kMaxRenderLayers)) {
              if (auto* rl = ed.projSettings.renderLayers.findById(static_cast<std::uint32_t>(id - kLitSsrEmitBase))) {
                rl->visibleInReflections = on;
                ed.projSettings.save(ed.project);
                ed.requestFrame();
              }
              break;
            }
            // Ids com faixa de itens (Remove link, Rename, sombra de cor do sol etc.) tratados abaixo.
            if (id >= kTagRemoveBase && id < kTagRemoveBase + 1000) {
                const std::size_t i = static_cast<std::size_t>(id - kTagRemoveBase);
                if (i < ed.projSettings.links.size()) {
                    const std::string alias = ed.projSettings.links[i].alias;
                    ed.projSettings.unlink(alias);
                    ed.projSettings.save(ed.project);
                }
            } else if (id >= kTagRenameBase && id < kTagRenameBase + 1000) {
                const std::size_t i = static_cast<std::size_t>(id - kTagRenameBase);
                if (i < ed.scene.tags().size()) {
                    gTagsForm.renaming = static_cast<int>(i);
                    gTagsForm.renameBuf = std::string(ed.scene.tags().name(static_cast<tool::TagId>(i)));
                }
            } else if (id >= kGameSkyFace0 && id < kGameSkyFace0 + 6) {
                const int face = id - kGameSkyFace0;
                const auto opts = skyFaceOptions(ed, face);
                if (index < 0 || index >= static_cast<int>(opts.size())) break;
                const std::string before = ed.sceneInfo.sky.face[face];
                if (index == 0) {
                    ed.sceneInfo.sky.face[face][0] = 0;
                } else {
                    ed_::ser::copyStr(ed.sceneInfo.sky.face[face], sizeof ed.sceneInfo.sky.face[face], opts[static_cast<std::size_t>(index)]);
                    ed.assignAsset(opts[static_cast<std::size_t>(index)]);
                }
                ed.lib.invalidate(before);
                ed.lib.invalidate(ed.sceneInfo.sky.face[face]);
                ed.settingsDirty = true;
            } else if (id >= kPhysPreset0 && id < kPhysPreset0 + 7) {
                static const float kPresetG[7][3] = {{0, -9.81f, 0}, {0, -1.62f, 0}, {0, -3.71f, 0}, {0, 0, 0}, {9.81f, 0, 0}, {0, 0, -9.81f}, {0, 9.81f, 0}};
                const int k = id - kPhysPreset0;
                for (int a = 0; a < 3; ++a) ed.sceneInfo.physics.gravity[a] = kPresetG[k][a];
            }
            break;
    }
}

editor::settings_panel::Values settingsValues(Editor& ed, const editor::settings_panel::SettingsPanel* panel = nullptr) {
  editor::settings_panel::Values v;
  auto& L = ed.sceneInfo.render.lighting;
  v.tab = ed.settingsTab < 0 ? editor::settings_model::kTabGraphics : std::clamp(ed.settingsTab, 0, editor::settings_model::kTabCount - 1);
  v.palette = static_cast<int>(editor::palette::activeIndex());
  {   // paleta Custom: cores-base (0..4) e tokens (5..12), cada um R, G, B
    const auto& c = editor::palette::custom();
    for (std::size_t k = 0; k < 13; ++k) {
      const editor::palette::Rgb& col = k < 5 ? c.base[k] : c.token[k - 5];
      v.customColor[k * 3] = col.r; v.customColor[k * 3 + 1] = col.g; v.customColor[k * 3 + 2] = col.b;
    }
  }
  for (const auto& f : ed.theme.files) v.themeFiles.push_back(f.name);
  v.buttonRadius = editor::ui_style::buttonRadius();
  v.windowRadius = editor::ui_style::windowRadius();
  v.textScale = editor::ui_style::textSetting();
  v.api = ed.apiRequested;
  v.apiBuilt = settingsApiBuilt();
  v.apiStatus = F("Active API: %s", ed.apiStatus.c_str());
  // Cada dominio tem sua própria seção; física não fica misturada com a API gráfica.
  namespace smod = ::editor::settings_model;
  // Linhas so das secoes que aparecem: montar as 15 a cada quadro custava mais que desenhar. Sem painel (selftest): todas.
  auto need = [&](int tab) { return !panel || panel->sectionOpen(tab) || tab == v.tab; };
  v.form[smod::kTabGraphics] = {};
  if (need(smod::kTabQuality)) v.form[smod::kTabQuality] = [&] { editor::settings_form::Rows rows; addQualityRows(ed, rows); return rows; }();
  if (need(smod::kTabLight)) v.form[smod::kTabLight] = [&] { editor::settings_form::Rows rows; addLightRows(ed, rows); return rows; }();
  if (need(smod::kTabShadows)) v.form[smod::kTabShadows] = [&] { editor::settings_form::Rows rows; addShadowsRows(ed, rows); return rows; }();
  if (need(smod::kTabAdvancedLight)) v.form[smod::kTabAdvancedLight] = [&] { editor::settings_form::Rows rows; addAdvancedLightRows(ed, rows); return rows; }();
  if (need(smod::kTabPost)) v.form[smod::kTabPost] = [&] { editor::settings_form::Rows rows; addPostRows(ed, rows); return rows; }();
  if (need(smod::kTabOptimization)) v.form[smod::kTabOptimization] = [&] { editor::settings_form::Rows rows; addFsrRows(ed, rows); addOptimizingRows(ed, rows); addNtbcRows(ed, rows); return rows; }();
  if (need(smod::kTabPhysics)) v.form[smod::kTabPhysics] = [&] { editor::settings_form::Rows rows; addPhysicsRows(ed, rows); return rows; }();
  if (need(smod::kTabSound)) v.form[smod::kTabSound] = [&] { editor::settings_form::Rows rows; addSoundRows(ed, rows); return rows; }();
  if (need(smod::kTabInterface)) v.form[smod::kTabInterface] = [&] {
    editor::settings_form::Rows rows; addConfigRows(ed, rows); addInterfaceExtraRows(ed, rows); return rows; }();
  if (need(smod::kTabLanguage)) v.form[smod::kTabLanguage] = [&] { editor::settings_form::Rows rows; addLanguageRows(ed, rows); return rows; }();
  if (need(smod::kTabProject)) {
    editor::settings_form::Rows& g = v.form[smod::kTabProject];
    addGameRows(ed, g);
    addTagsRows(ed, g);
    addProjectRows(ed, g);
  }
  if (need(smod::kTabExport)) v.form[smod::kTabExport] = [&] { editor::settings_form::Rows rows; addExportRows(ed, rows); return rows; }();
  if (need(smod::kTabPlatform)) v.form[smod::kTabPlatform] = [&] { editor::settings_form::Rows rows; addPlatformRows(ed, rows); return rows; }();
  if (need(smod::kTabRaytracing)) v.form[smod::kTabRaytracing] = [&] { editor::settings_form::Rows rows; addRaytracingRows(ed, rows); return rows; }();
  v.resMode = ed.resMode;
  v.customW = ed.customW;
  v.customH = ed.customH;
  int fw = 0, fh = 0;
  v.fixedSize = ed.fixedRes(fw, fh);
  v.fixedW = fw;
  v.fixedH = fh;
  v.scaleLocked = ed.fsrControlsScale();   // FSR ligado: o slider mostra a escala derivada e fica desabilitado
  v.renderScale = ed.renderScaleNow();
  v.upscale = ed.upscaleMode;
  v.aa = ed.aaMode;
  v.textureFilter = ed.sceneInfo.render.textureFilter;
  v.pixelFilter = ed.pixelFilter;
  v.fps = ed.fpsMode;
  v.shadows = L.shadows;
  v.shadowQuality = ::editor::settings_model::ShadowQualityIndex(L.shadowMapResolution);
  v.adapter = F("Adapter: %s", ed.gpuDev ? ed.gpuDev->deviceName().c_str() : "(software renderer)");
  v.pixelsLine = F("Pixels per frame: %.2f M (all views)", static_cast<double>(ed.prof.last.pixels) / 1e6);
  v.gpuErrorLine = F("Consecutive GPU error frames: %d / 5 (then the editor falls back to the CPU renderer)", ed.gpuBadFrames);
  if (ed.gpuDev) {
    const auto s = ed.renderFrameStats.backendTotal();
    v.gpuStatsLine = F("GPU: %u draws, %u triangles, %u uploads/frame",
                       static_cast<unsigned>(s.backendDrawCalls), static_cast<unsigned>(s.backendTriangles),
                       static_cast<unsigned>(s.backendBufferUploads));
  }
  return v;
}

// Selftest da reorganizacao do Settings (docs/planos/settings_reorganizacao.md): quais grupos e opcoes ficam em cada
// categoria e em que ordem. Roda dentro do runSelfTest (selftest.hpp) com o Editor do teste.
void selfTestSettingsLayout(Editor& ed, const editor::SelfTestCheck& check) {
    namespace smod = ::editor::settings_model;
    using editor::settings_form::RowKind;
    const editor::settings_panel::Values v = settingsValues(ed);
    auto heads = [](const editor::settings_form::Rows& rows) {
        std::vector<std::string> h;
        for (const auto& r : rows) if (r.kind == RowKind::Heading) h.push_back(r.label);
        return h;
    };
    auto indexOfId = [](const editor::settings_form::Rows& rows, int id) {
        for (std::size_t i = 0; i < rows.size(); ++i) if (rows[i].id == id && rows[i].kind != RowKind::Heading && rows[i].kind != RowKind::Note) return static_cast<int>(i);
        return -1;
    };
    auto indexOfHead = [](const editor::settings_form::Rows& rows, const char* label) {
        for (std::size_t i = 0; i < rows.size(); ++i) if (rows[i].kind == RowKind::Heading && rows[i].label == label) return static_cast<int>(i);
        return -1;
    };
    auto hasLabel = [](const editor::settings_form::Rows& rows, const char* label) {
        for (const auto& r : rows) if (r.label == label) return true;
        return false;
    };
    const auto& quality = v.form[smod::kTabQuality];
    const auto& rt = v.form[smod::kTabRaytracing];
    const auto& light = v.form[smod::kTabLight];
    const auto& shadows = v.form[smod::kTabShadows];
    const auto& adv = v.form[smod::kTabAdvancedLight];
    const auto& opt = v.form[smod::kTabOptimization];
    check(heads(quality) == std::vector<std::string>{"Graphics preset", "Preset RayTracing", "Light Prism: quality"},
          "Settings layout: Quality has the groups Graphics preset, Preset RayTracing and Light Prism: quality, in this order");
    check(indexOfId(quality, kOptGraphicsPreset) >= 0 && indexOfId(quality, kRtPreset) > indexOfId(quality, kOptGraphicsPreset) &&
              indexOfId(quality, kLitTier) > indexOfId(quality, kRtPreset),
          "Settings layout: Quality holds the Graphics preset, RT preset and Light Prism quality combos in order");
    check(indexOfId(opt, kOptGraphicsPreset) < 0 && indexOfHead(opt, "Graphics preset") < 0, "Settings layout: Optimization And Tools no longer has the Graphics preset");
    check(indexOfId(rt, kRtPreset) < 0 && indexOfHead(rt, "Preset") < 0, "Settings layout: Raytracing no longer has the preset group");
    check(!rt.empty() && rt.front().kind == RowKind::Note, "Settings layout: Raytracing still starts with the GPU status line");
    check(indexOfId(light, kLitTier) < 0 && indexOfId(shadows, kLitTier) < 0, "Settings layout: Light and Shadows no longer have the quality preset combo");
    std::vector<std::string> wantLightHeads{"Sun (Global Light)", "Ambient and exposure", "Point and spot lights", "Light clusters (Light Prism)"};
    if (ed.sceneInfo.twoD) wantLightHeads.insert(wantLightHeads.begin(), "Background (2D scene)");
    check(heads(light) == wantLightHeads, "Settings layout: Light has the expected groups in order");
    check(heads(shadows) == std::vector<std::string>{"Sun shadows", "Shadow quality (Light Prism)", "Point and spot shadows", "Ambient Occlusion (GTAO / SSAO)"},
          "Settings layout: Shadows has the expected groups in order");
    const int shadowAoIds[] = {kLitSunShadow, kLitShadows, kLitShadowDistance, kLitSplitLambda, kLitBlend, kLitCasterExt, kLitDepthBias,
                               kLitNormalBias, kLitSnap, kLitCascades, kLitShadowRes, kLitPcf, kLitPointShadowLights, kLitPointShadowRes,
                               kLitSsao, kLitAoMethod, kLitSsaoKernel, kLitSsaoRadius, kLitSsaoBias, kLitSsaoPower};
    bool noShadowAoInLightOrAdv = true;
    for (int id : shadowAoIds) {
        if (indexOfId(light, id) >= 0 || indexOfId(adv, id) >= 0) noShadowAoInLightOrAdv = false;
    }
    check(noShadowAoInLightOrAdv, "Settings layout: no shadow or AO row remains in Light or Advanced Light");
    check(indexOfId(shadows, kLitAoMethod) >= 0, "Settings layout: kLitAoMethod is in Shadows");
    check(indexOfId(adv, kVolDustSpeed) >= 0, "Settings layout: kVolDustSpeed is in Advanced Light");
    const int alwaysIds[] = {kLitCustom, kLitCascades, kLitShadowRes, kLitPcf, kLitMaxLightsCluster, kLitIndicesCluster, kLitAutoRadius,
                             kLitMaxPoint, kLitMaxSpot, kLitShadows, kLitShadowDistance, kLitSplitLambda, kLitBlend, kLitCasterExt,
                             kLitDepthBias, kLitNormalBias, kLitSnap, kLitPointShadowLights, kLitPointShadowRes, kLitAmbient, kLitPreExposure,
                             kLitSsr, kLitSsrStrength, kLitSsrSteps, kLitSsrMaxDist, kLitSsrThickness, kLitSsrRoughCutoff, kLitSsrBlur,
                             kLitSsrIgnoreCullDist, kVol, kVolIntensity, kVolDistance, kVolDensity, kVolAnisotropy, kVolDust, kVolDustScale,
                             kVolDustSpeed, kVolSteps, kGi, kGiIntensity, kGiMinAmbient, kGiSpacing, kGiDebug, kLitSsao, kLitAoMethod,
                             kLitSsaoKernel, kLitSsaoRadius, kLitSsaoBias, kLitSsaoPower, kLitSssPrismatic, kLitSssOpen};
    bool allPresent = true;
    for (int id : alwaysIds) {
        if (indexOfId(light, id) < 0 && indexOfId(shadows, id) < 0 && indexOfId(adv, id) < 0) allPresent = false;
    }
    if (settingsSunLight(ed)) {
        const int sunIds[] = {kLitSunR, kLitSunG, kLitSunB, kLitSunA, kLitSunIntensity, kLitSunAzimuth, kLitSunElevation,
                              kLitAmbR, kLitAmbG, kLitAmbB, kLitSunShadow};
        for (int id : sunIds) {
            if (indexOfId(light, id) < 0 && indexOfId(shadows, id) < 0) allPresent = false;
        }
    }
    check(allPresent, "Settings layout: every option from Light, Shadows and Advanced Light is present");
    check(hasLabel(shadows, "Enable shadows light prism"), "Settings layout: the light prism shadows toggle is named Enable shadows light prism");
    check(indexOfHead(adv, "World Subsurface Prismatic (SSP)") >= 0, "Settings layout: Advanced Light names the SSP group World Subsurface Prismatic (SSP)");
    const auto optHeads = heads(opt);
    check(!optHeads.empty() && optHeads.back() == "NTBC texture compression", "Settings layout: NTBC texture compression is the last group of Optimization And Tools");
    check(hasLabel(opt, "Compress textures on import (NTBC)") && hasLabel(opt, "Compression quality (training steps)") &&
              hasLabel(opt, "BC4 for single-channel maps") && hasLabel(opt, "Compress all project textures"),
          "Settings layout: the four NTBC options exist");
}

// Alvo dos pedidos da janela Configuracoes (settings_changes.hpp): cada metodo grava um campo no Editor
// (marca o modo de janela como sujo, troca de API pelo applyApi etc.).
// Cor-base da paleta Custom para o tema do editor (editor_theme.json), que guarda as 5 cores-base.
void syncThemeBaseFrom(Editor& ed) {
  const auto& c = editor::palette::custom();
  ed.theme.base.bg = {c.base[0].r, c.base[0].g, c.base[0].b, 1.f};
  ed.theme.base.surface = {c.base[1].r, c.base[1].g, c.base[1].b, 1.f};
  ed.theme.base.text = {c.base[2].r, c.base[2].g, c.base[2].b, 1.f};
  ed.theme.base.accent = {c.base[3].r, c.base[3].g, c.base[3].b, 1.f};
  ed.theme.base.border = {c.base[4].r, c.base[4].g, c.base[4].b, 1.f};
}

struct SettingsEditorTarget {
  Editor& ed;
  int apiRequested() const { return ed.apiRequested; }
  void setTab(int i) { ed.settingsTab = i; }
  void setPalette(int i) {
    editor::palette::activeIndex() = static_cast<std::size_t>(std::clamp(i, 0, static_cast<int>(editor::palette::kCustomIndex)));
    ed.settingsDirty = true;
    ed.requestFrame();   // tema novo: todas as janelas se repintam no proximo quadro
  }
  // Grava uma cor da paleta Custom. Trocar uma cor-base recalcula os tokens; trocar um token so muda ele.
  void setCustomColor(int index, float value) {
    auto& c = editor::palette::custom();
    const int slot = std::clamp(index / 3, 0, 12);
    const int ch = index % 3;
    editor::palette::Rgb& col = slot < 5 ? c.base[slot] : c.token[slot - 5];
    (ch == 0 ? col.r : ch == 1 ? col.g : col.b) = std::clamp(value, 0.f, 1.f);
    if (slot < 5) editor::palette::deriveTokens(c);
    syncThemeBase();
    ed.settingsDirty = true;
    ed.themeDirty = true;
    ed.requestFrame();
  }
  void syncThemeBase() { syncThemeBaseFrom(ed); }
  // Aplica um arquivo de tema da lista: as cores-base vem do arquivo, a paleta vira Custom.
  void setThemeFile(int i) {
    if (i < 0 || i >= static_cast<int>(ed.theme.files.size())) return;
    if (!ed.theme.load(ed.theme.files[static_cast<std::size_t>(i)].path)) return;
    auto& c = editor::palette::custom();
    c.base[0] = {ed.theme.base.bg.x, ed.theme.base.bg.y, ed.theme.base.bg.z};
    c.base[1] = {ed.theme.base.surface.x, ed.theme.base.surface.y, ed.theme.base.surface.z};
    c.base[2] = {ed.theme.base.text.x, ed.theme.base.text.y, ed.theme.base.text.z};
    c.base[3] = {ed.theme.base.accent.x, ed.theme.base.accent.y, ed.theme.base.accent.z};
    c.base[4] = {ed.theme.base.border.x, ed.theme.base.border.y, ed.theme.base.border.z};
    editor::palette::deriveTokens(c);
    editor::palette::activeIndex() = editor::palette::kCustomIndex;
    ed.settingsDirty = true;
    ed.themeDirty = true;
    ed.requestFrame();
  }
  void applyApi(int api) { ed.requestApi(api); ed.settingsDirty = true; }   // pedido: a troca acontece no inicio do proximo quadro
  void setResMode(int i) { ed.resMode = i; ed.settingsDirty = true; }
  void setCustomW(int w) { ed.customW = w; ed.settingsDirty = true; }
  void setCustomH(int h) { ed.customH = h; ed.settingsDirty = true; }
  void setRenderScale(float s) { ed.renderScale = s; ed.renderScaleSet = true; ed.settingsDirty = true; }
  void setUpscale(int i) { ed.upscaleMode = i; ed.settingsDirty = true; }
  void setAa(int i) { ed.aaMode = i; ed.settingsDirty = true; }
  void setTextureFilter(int i) { ed.sceneInfo.render.textureFilter = ::editor::clampTextureFilter(i); ed.settingsDirty = true; ed.requestViews(); }
  void setPixelFilter(bool on) { ed.pixelFilter = on; ed.settingsDirty = true; }
  void setFps(int i) { ed.fpsMode = i; ed.fpsDirty = true; ed.settingsDirty = true; }
  void setShadows(bool on) { ed.sceneInfo.render.lighting.shadows = on; ed.settingsDirty = true; }
  void setRayTracing(bool on) { ed.sceneInfo.render.lighting.rayTracing = on; ed.settingsDirty = true; }
  void setRtAo(bool on) { ed.sceneInfo.render.lighting.rtAo = on; ed.settingsDirty = true; }
  void setRtShadows(bool on) { ed.sceneInfo.render.lighting.rtShadows = on; ed.settingsDirty = true; }
  void setShadowQuality(int i) {
    auto& L = ed.sceneInfo.render.lighting;
    L.shadowMapResolution = ::editor::settings_model::ShadowResolution(i);
    L.custom = true;
    ed.settingsDirty = true;
  }
  void setChunkCacheMax(int value) {
    ed.chunkCacheMax = ::editor::settings_model::ClampChunkCacheSize(value);
    ed.settingsDirty = true;
  }
  void setButtonRadius(float value) {
    editor::ui_style::buttonRadius() = ::editor::settings_model::ClampButtonRadius(value);
    ed.settingsDirty = true;
  }
  void setWindowRadius(float value) {
    editor::ui_style::windowRadius() = ::editor::settings_model::ClampWindowRadius(value);
    ed.settingsDirty = true;
  }
  // Linhas genericas (settings_form.hpp): Game, Physics, Optimizing, Language, Lighting, Tags e Project.
  void setForm(int id, float value, bool on, int index, const std::string& text) { applyFormRequest(ed, id, value, on, index, text); }
  void setTextScale(float value) {
    editor::ui_style::textSetting() = editor::free_values::ClampTypedTextScale(value);   // digitado vale de 0.5 a 4 (o slider arrasta de 0.8 a 1.6)
    editor::ui_style::refreshScale();
    ed.settingsDirty = true;
  }
  void setInterfaceScale(float value) {
    ed.theme.scale = ::editor::settings_model::ClampInterfaceScale(value);
    editor::ui_style::interfaceFactor() = ed.theme.scale / editor::Theme::kDefaultScale;
    editor::ui_style::refreshScale();
    ed.settingsDirty = true;
  }
  void setIdleRendering(bool on) {
    ed.idleRendering = on;
    ed.settingsDirty = true;
  }
};




void openSettings(Editor& ed, int tab) { ed.showSettings = true; ed.settingsTab = tab; ed.focusSettings = 3; }

// Estado da barra de menus principal SpriteUI. Cada marca le um flag do Editor.
editor::mainmenu::MenuState menuStateOf(Editor& ed) {
  editor::mainmenu::MenuState s;
  s.playing = ed.playing;
  s.paused = ed.paused;
  s.scene2D = ed.sceneView2D;
  s.canUndo = ed.undoStack.canUndo();
  s.canRedo = ed.undoStack.canRedo();
  s.hierarchy = ed.showHierarchy;
  s.inspector = ed.showInspector;
  s.console = ed.showConsole;
  s.profiler = ed.showProfiler;
  s.editMesh = ed.showEditMesh;
  s.spriteEditor = ed.showSpriteEditor;
  s.paintMesh = ed.showPaintMesh;
  s.scene = ed.showScene;
  s.game = ed.showGame;
  s.assets = ed.showAssets;
  s.scenes = ed.showScenes;
  s.coding = ed.showCoding;
  s.settings = ed.showSettings;
  s.narrative = ed.showNarrative;
  s.shaderGraph = ed.showShaderGraph;
  s.fluid = ed.showFluid;
  s.sssCurve = ed.showSssCurve;
  s.inputMap = ed.showInputMap;
  s.node = ed.showNode;
  s.spriteUiDiagnostics = ed.showSpriteUiDiagnostics;
  s.help = editor::helpState().open;
  s.lockInterface = ed.lockInterface;
  s.dockWithShift = ed.dockWithShift;
  s.logKeys = ed.logKeys;
  s.language = editor::I18n::get().code();
  return s;
}


// Janelas e opcoes que a barra liga e desliga. false se o pedido nao for uma delas.
bool toggleFromMenu(Editor& ed, editor::mainmenu::Command c) {
  using C = editor::mainmenu::Command;
  bool* flag = nullptr;
  switch (c) {
    case C::ToggleHierarchy: flag = &ed.showHierarchy; break;
    case C::ToggleInspector: flag = &ed.showInspector; break;
    case C::ToggleConsole: flag = &ed.showConsole; break;
    case C::ToggleProfiler: flag = &ed.showProfiler; break;
    case C::ToggleEditMesh: flag = &ed.showEditMesh; break;
    case C::ToggleSpriteEditor: flag = &ed.showSpriteEditor; break;
    case C::TogglePaintMesh: flag = &ed.showPaintMesh; break;
    case C::ToggleScene: flag = &ed.showScene; break;
    case C::ToggleGame: flag = &ed.showGame; break;
    case C::ToggleAssets: flag = &ed.showAssets; break;
    case C::ToggleScenes: flag = &ed.showScenes; break;
    case C::ToggleCoding: flag = &ed.showCoding; break;
    case C::ToggleSettings: flag = &ed.showSettings; break;
    case C::ToggleNarrative: flag = &ed.showNarrative; break;
    case C::ToggleShaderGraph: flag = &ed.showShaderGraph; break;
    case C::ToggleFluid: flag = &ed.showFluid; break;
    case C::ToggleSssCurve: flag = &ed.showSssCurve; break;
    case C::ToggleInputMap: flag = &ed.showInputMap; break;
    case C::ToggleNode: flag = &ed.showNode; ed.isolatedRoot = tool::Entity{}; break;   // Window > Node abre/fecha sem isolamento
    case C::ToggleSpriteUiDiagnostics: flag = &ed.showSpriteUiDiagnostics; break;
    case C::ToggleHelp: flag = &editor::helpState().open; break;
    case C::ToggleLockInterface: flag = &ed.lockInterface; break;
    case C::ToggleDockWithShift: flag = &ed.dockWithShift; break;
    case C::ToggleLogKeys: flag = &ed.logKeys; break;
    default: return false;
  }
  *flag = !*flag;
  return true;
}

// Executa o pedido de um item ou botao da barra de menus.
// Troca o projeto aberto pelo diretorio escolhido em File > Open project...
std::mutex gOpenProjectMutex;
std::string gPendingOpenProject;

void switchProject(Editor& ed, const std::string& folder) {
  if (folder.empty()) return;
  ed.saveScene();
  ed.projSettings.save(ed.project);
  std::error_code ec;
  if (!std::filesystem::is_directory(folder, ec)) {
    ed.statusLine = "Pasta de projeto invalida: " + folder;
    return;
  }
  ed.project.root = std::filesystem::path(folder);
  ed.project.ensure();
  ed.projSettings.load(ed.project);
  ed.applyProjectModeDefaults();
  ed.showNarrative = ed.projSettings.enableNarrative;
  ed.lib.clear();
  ed.emReset();
  ed.refreshScenes();
  if (!ed.sceneList.empty()) ed.openScene(ed.sceneList.front());
  else ed.openScene("Main");
  editor::touchAssets();
  ed.statusLine = "Projeto aberto: " + ed.project.root.filename().string();
  ed.requestFrame();
}

void applyMenuRequest(Editor& ed, bool& quit, SDL_Window* win, bool allowModal, const editor::mainmenu::Request& req) {
  using C = editor::mainmenu::Command;
  if (toggleFromMenu(ed, req.command)) return;
  switch (req.command) {
    case C::NewScene:
      if (allowModal && gModal) {
        gModal->openPrompt(win, "Nome da nova cena", "Digite o nome da nova cena:", "NovaCena", "Criar", "Cancelar",
          [&ed](const std::string& rawName) {
            std::string name = rawName;
            while (!name.empty() && (name.front() == ' ' || name.front() == '\t')) name.erase(name.begin());
            while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) name.pop_back();
            if (name.empty()) { ed.statusLine = "Nome da cena vazio."; return; }
            if (ed.newScene(name, ed.projSettings.projectMode == editor::ProjectMode::Mode2D)) {   // projeto 2D: cena nova ja nasce 2D
              ed.refreshScenes();
              ed.statusLine = "Cena criada: " + name;
            }
            ed.requestFrame();
          });
      } else {
        ed.showScenes = true;
        if (gScenesPanel) gScenesPanel->beginNew();
      }
      break;
    case C::SaveScene: ed.saveScene(); break;
    case C::SaveProject:
      ed.saveScene();
      ed.projSettings.save(ed.project);
      ed.settingsDirty = true;
      ed.statusLine = "Projeto salvo com sucesso.";
      tool::logInfo("Projeto salvo em " + ed.project.root.string());
      break;
    case C::OpenProject:
      SDL_ShowOpenFolderDialog([](void*, const char* const* folders, int) {
        if (folders && folders[0] && folders[0][0]) {
          std::lock_guard<std::mutex> lk(gOpenProjectMutex);
          gPendingOpenProject = folders[0];
        }
      }, nullptr, win, ed.project.root.string().c_str(), false);
      break;
    case C::ImportAsset: SDL_ShowOpenFileDialog([](void*, const char* const* files, int) { if (files) for (; *files; ++files) editor::queueImport(*files); }, nullptr, nullptr, nullptr, 0, nullptr, true); break;
    case C::NewNarrative: ed.narrative.newGraph(); break;
    case C::SaveNarrative: ed.narrative.save(); break;
    case C::Settings: openSettings(ed, req.tab); break;
    case C::EditorInfo: ed.showEditorInfo = true; break;
    case C::ExportGame: ed.showExport = true; break;
    case C::CloseProject: {
      // Fecha o projeto e volta a escolha de projeto (mesmo dialogo do Open project). Para o Play antes; salvar fica a cargo do usuario.
      if (ed.playing) ed.stopPlay();
      const std::string cur = ed.project.root.string();
      auto pick = [win, cur] {
        SDL_ShowOpenFolderDialog([](void*, const char* const* folders, int) {
          if (folders && folders[0] && folders[0][0]) { std::lock_guard<std::mutex> lk(gOpenProjectMutex); gPendingOpenProject = folders[0]; }
        }, nullptr, win, cur.c_str(), false);
      };
      if (allowModal && gModal)
        gModal->openConfirm("Fechar o projeto?", "Escolher outro projeto? Salve antes se quiser manter as mudancas.", "Escolher", "Cancelar", pick, false);
      else pick();
      break;
    }
    case C::Quit:
      if (allowModal && gModal) {
        gModal->openConfirm("Fechar a ToolEngine?", "Deseja realmente sair do editor?", "Sair", "Cancelar",
                            [&quit] { quit = true; }, true);
      } else {
        quit = true;
      }
      break;
    case C::Undo: ed.undo(); break;
    case C::Redo: ed.redo(); break;
    case C::ResetLayout: ed.resetLayout = true; break;
    case C::SaveLayout: gDockSaveRequested = true; break;
    case C::Play: ed.startPlay(); break;
    case C::Stop: ed.stopPlay(); break;
    case C::Pause: ed.paused = !ed.paused; break;
    case C::ToggleScene2D: ed.setSceneType2D(!ed.sceneView2D); ed.saveScene(); ed.requestFrame(); break;   // o botao 2D/3D troca o TIPO da cena e grava no arquivo
    default: break;
  }
}






// --- persistencia (editor_settings.json + editor_theme.json) ---------------------------------------------------
void saveSettings(Editor& ed) {
  tool::Json j = tool::Json::object();
  j.set("language", editor::I18n::get().code());
  j.set("showGridScene", ed.showGridScene); j.set("showGridGame", ed.showGridGame); j.set("showGizmos", ed.showGizmos);
  j.set("graphicsApi", ed.apiRequested);
  j.set("resMode", ed.resMode); j.set("customW", ed.customW); j.set("customH", ed.customH); j.set("pixelFilter", ed.pixelFilter); j.set("fpsMode", ed.fpsMode);
  j.set("upscaleMode", ed.upscaleMode); j.set("aaMode", ed.aaMode);
  j.set("chunkCacheMax", static_cast<double>(ed.chunkCacheMax));
  j.set("idleRendering", ed.idleRendering);
  j.set("uiAnimations", editor::uianim::enabled());
  j.set("simplifyFar", ed.simplifyFar); j.set("simplifyDistance", static_cast<double>(ed.simplifyDistance)); j.set("simplifyAmount", static_cast<double>(ed.simplifyAmount));
  j.set("interfaceScale", static_cast<double>(ed.theme.scale));
  j.set("buttonRadius", static_cast<double>(editor::ui_style::buttonRadius())); j.set("windowRadius", static_cast<double>(editor::ui_style::windowRadius())); j.set("textScale", static_cast<double>(editor::ui_style::textSetting())); j.set("palette", static_cast<double>(editor::palette::activeIndex()));
  { tool::Json pc = tool::Json::array(); const auto& c = editor::palette::custom();   // paleta Custom: 5 cores-base e 8 tokens
    for (std::size_t k = 0; k < 13; ++k) { const editor::palette::Rgb& col = k < 5 ? c.base[k] : c.token[k - 5]; pc.push(col.r); pc.push(col.g); pc.push(col.b); }
    j.set("paletteCustom", pc); }
  j.set("lockInterface", ed.lockInterface); j.set("dockWithShift", ed.dockWithShift);
  j.set("hierarchyTextScale", static_cast<double>(ed.hierarchyTextScale));   // slider de texto da Hierarchy
  j.set("codeFontSize", static_cast<double>(ed.codeFontSize)); j.set("listFontSize", static_cast<double>(ed.listFontSize));   // Coding
  j.set("dockLockV2", true); j.set("dockLockV3", true);
  j.set("renderScaleSet", ed.renderScaleSet); if (ed.renderScaleSet) j.set("renderScale", static_cast<double>(ed.renderScale));
  j.set("drsOn", ed.drsOn); j.set("drsTargetMs", static_cast<double>(ed.drs.config().targetMs));   // DRS (Q-013)
  j.set("lastScene", ed.sceneInfo.name);
  { std::error_code ec; j.set("lastProject", std::filesystem::absolute(ed.project.root, ec).string()); }
  std::ofstream f("editor_settings.json", std::ios::binary | std::ios::trunc); f << j.dump();
  ed.theme.save("editor_theme.json", ed.theme.current);
}
// Retorna a API grafica salva (0 = CPU), ou -1 se nada foi salvo (primeira execucao: o chamador escolhe a GPU sozinho).
int loadSettings(Editor& ed, std::string& lastScene, std::string& lastProject) {
  std::ifstream f("editor_settings.json", std::ios::binary);
  int api = -1;
  bool interfaceScaleSet = false;
  float interfaceScale = ed.theme.scale;
  if (f) {
    std::stringstream ss; ss << f.rdbuf();
    if (auto j = tool::Json::parse(ss.str())) {
      editor::I18n::get().selectOrDefault((*j)["language"].asString());   // sem idioma salvo: ingles
      ed.showGridScene = editor::ser::flag(*j, "showGridScene", true); ed.showGridGame = editor::ser::flag(*j, "showGridGame", false); ed.showGizmos = editor::ser::flag(*j, "showGizmos", true);
      ed.resMode = std::clamp(static_cast<int>(editor::ser::num(*j, "resMode", 0.f)), 0, 5);
      ed.customW = static_cast<int>(editor::ser::num(*j, "customW", 1280.f)); ed.customH = static_cast<int>(editor::ser::num(*j, "customH", 720.f));
      ed.pixelFilter = editor::ser::flag(*j, "pixelFilter", false); ed.fpsMode = std::clamp(static_cast<int>(editor::ser::num(*j, "fpsMode", 4.f)), 0, 4);
      ed.upscaleMode = std::clamp(static_cast<int>(editor::ser::num(*j, "upscaleMode", 2.f)), 0, 3); ed.aaMode = std::clamp(static_cast<int>(editor::ser::num(*j, "aaMode", 0.f)), 0, 1);
      ed.chunkCacheMax = ::editor::settings_model::ClampChunkCacheSize(static_cast<int>(editor::ser::num(*j, "chunkCacheMax", 8192.f)));
      ed.idleRendering = editor::ser::flag(*j, "idleRendering", true);
      editor::uianim::setEnabled(editor::ser::flag(*j, "uiAnimations", true));
      ed.simplifyFar = editor::ser::flag(*j, "simplifyFar", false);
      ed.simplifyDistance = ::editor::settings_model::ClampSimplifyDistance(editor::ser::num(*j, "simplifyDistance", 60.f));
      ed.simplifyAmount = ::editor::settings_model::ClampSimplifyAmount(editor::ser::num(*j, "simplifyAmount", 0.5f));
      editor::ui_style::buttonRadius() = ::editor::settings_model::ClampButtonRadius(editor::ser::num(*j, "buttonRadius", 3.f));
      editor::ui_style::windowRadius() = ::editor::settings_model::ClampWindowRadius(editor::ser::num(*j, "windowRadius", editor::ui_style::kDefaultWindowRadius));
      editor::ui_style::textSetting() = editor::free_values::ClampTypedTextScale(editor::ser::num(*j, "textScale", 1.f));
      editor::palette::activeIndex() = static_cast<std::size_t>(std::clamp(static_cast<int>(editor::ser::num(*j, "palette", 0.f)), 0, static_cast<int>(editor::palette::kCustomIndex)));
      if ((*j)["paletteCustom"].isArray() && (*j)["paletteCustom"].items().size() >= 39) {   // paleta Custom salva
        auto& c = editor::palette::custom();
        const auto& it = (*j)["paletteCustom"].items();
        for (std::size_t k = 0; k < 13; ++k) {
          editor::palette::Rgb& col = k < 5 ? c.base[k] : c.token[k - 5];
          col.r = static_cast<float>(it[k * 3].asNumber(col.r)); col.g = static_cast<float>(it[k * 3 + 1].asNumber(col.g)); col.b = static_cast<float>(it[k * 3 + 2].asNumber(col.b));
        }
        syncThemeBaseFrom(ed);
      }
      if ((*j)["interfaceScale"].isNumber()) {
        interfaceScaleSet = true;
        interfaceScale = static_cast<float>((*j)["interfaceScale"].asNumber(ed.theme.scale));
      }
      // Arquivos anteriores podiam gravar a trava automaticamente; abre destravado uma vez para permitir resize/docking.
      ed.lockInterface = editor::ser::flag(*j, "dockLockV3", false)
          ? editor::ser::flag(*j, "lockInterface", false)
          : false;
      ed.dockWithShift = editor::ser::flag(*j, "dockWithShift", false);
      // Ausente (arquivo antigo): escala padrao 1.0. A faixa e prendida pelo proprio painel ao aplicar.
      ed.hierarchyTextScale = editor::hierarchy_text_scale::clampScale(editor::ser::num(*j, "hierarchyTextScale", 1.f));
      ed.codeFontSize = editor::ser::num(*j, "codeFontSize", 0.f); ed.listFontSize = editor::ser::num(*j, "listFontSize", 0.f);   // 0 = padrao
      ed.drsOn = editor::ser::flag(*j, "drsOn", false); ed.drs.setTarget(editor::ser::num(*j, "drsTargetMs", 16.6f));
      if (editor::ser::flag(*j, "renderScaleSet", false)) { ed.renderScaleSet = true; ed.renderScale = std::clamp(editor::ser::num(*j, "renderScale", 1.f), 0.25f, 2.f); }
      if ((*j)["graphicsApi"].isNumber()) api = static_cast<int>(editor::ser::num(*j, "graphicsApi", 0.f));   // ausente: -1 (auto)
      lastScene = (*j)["lastScene"].asString(); lastProject = (*j)["lastProject"].asString();
    }
  }
  ed.theme.load("editor_theme.json");
  if (interfaceScaleSet) ed.theme.scale = ::editor::settings_model::ClampInterfaceScale(interfaceScale);
  editor::ui_style::interfaceFactor() = ed.theme.scale / editor::Theme::kDefaultScale;
  editor::ui_style::refreshScale();
  return api;
}

// Renderer SDL da interface (SpriteUI). E independente da API da Cena e do Jogo (Diligent).
// No Windows, Direct3D vem antes de OpenGL para evitar que o contexto OpenGL oculto da cena
// substitua o contexto usado pelo SDL_Renderer da interface. Vulkan fica de fora porque a cena ja o usa.
// avoidGl: modo UI no Diligent. A janela principal vai receber a swapchain do Diligent (e, no OpenGL, o contexto dele): o SDL nao
// pode te-la preparado para OpenGL (o formato de pixel so se define uma vez por janela), entao os drivers GL ficam de fora.
SDL_Renderer* createEditorRenderer(SDL_Window* window, bool forceSoftware, bool avoidGl = false) {
  if (!window) return nullptr;
  // TOOL_UI_DRIVER tem prioridade ate sobre o modo headless (--frames usa software): serve para capturar a interface com o
  // driver real do SDL e compara-la com a UI desenhada pelo Diligent.
  if (forceSoftware && editor::devFlags().uiDriver.empty()) return SDL_CreateRenderer(window, "software");
#if defined(_WIN32)
  static constexpr const char* kPreferred[] = {"direct3d11", "direct3d12", "opengl", "opengles2"};
#else
  static constexpr const char* kPreferred[] = {"opengl", "metal", "opengles2", "direct3d11", "direct3d12"};
#endif
  auto accept = [&](const char* driver) -> SDL_Renderer* {
    if (avoidGl && std::strncmp(driver, "opengl", 6) == 0) return nullptr;   // opengl e opengles2
    SDL_Renderer* renderer = SDL_CreateRenderer(window, driver);
    if (renderer) tool::logInfo(std::string("Interface SpriteUI: driver de render ") + SDL_GetRendererName(renderer));
    return renderer;
  };
  // TOOL_UI_DRIVER=<driver do SDL> (direct3d11, direct3d12, vulkan, opengl...): testa a interface em outro driver
  // (medicao da disputa entre a API da interface e a da cena, docs/planos/38). Se falhar, segue a lista normal.
  if (!editor::devFlags().uiDriver.empty()) {
    if (SDL_Renderer* renderer = accept(editor::devFlags().uiDriver.c_str())) return renderer;
  }
  for (const char* driver : kPreferred) {
    if (SDL_Renderer* renderer = accept(driver)) return renderer;
  }
  for (int i = 0; i < SDL_GetNumRenderDrivers(); ++i) {
    const char* driver = SDL_GetRenderDriver(i);
    if (!driver || std::strcmp(driver, "vulkan") == 0 || std::strcmp(driver, "software") == 0) continue;
    if (avoidGl && std::strncmp(driver, "opengl", 6) == 0) continue;
    if (SDL_Renderer* renderer = accept(driver)) return renderer;
  }
  tool::logWarn("Interface SpriteUI: nenhum driver de GPU abriu; usando software (CPU)");
  return SDL_CreateRenderer(window, "software");
}

} // namespace

// O editor le assets/ (shaders, idiomas, temas) por caminho relativo e grava Project/, editor_settings.json e
// editor_theme.json na pasta de trabalho. Por isso a pasta de trabalho e SEMPRE a pasta de execucao do editor
// ("Projeto Final/", que o CMake preenche com assets/), e nunca a raiz do repositorio. Ordem de procura:
//   1. pasta do executavel (dois cliques no .exe e build_editor);
//   2. "Projeto Final/" dentro da pasta de origem gravada na compilacao (TOOL_SOURCE_DIR), para o F5 do Visual Studio;
//   3. pasta atual, pastas acima do executavel e a propria raiz de origem (so como ultimo recurso, para builds antigos).
void enterProjectRoot() {
  namespace fs = std::filesystem;
  std::error_code ec;
  auto isRoot = [&](const fs::path& p) { return fs::exists(p / "assets" / "shaders" / "hlsl" / "pbr.hlsl", ec); };
  const char* base = SDL_GetBasePath();
  if (base && isRoot(fs::path(base))) { fs::current_path(fs::path(base), ec); return; }
#ifdef TOOL_SOURCE_DIR
  if (isRoot(fs::path(TOOL_SOURCE_DIR) / "Projeto Final")) { fs::current_path(fs::path(TOOL_SOURCE_DIR) / "Projeto Final", ec); return; }
#endif
  if (isRoot(fs::current_path(ec))) return;
  if (base) {
    fs::path p = fs::path(base);
    for (int i = 0; i < 8 && !p.empty(); ++i, p = p.parent_path()) {
      if (isRoot(p)) { fs::current_path(p, ec); return; }
      if (p == p.parent_path()) break;
    }
  }
#ifdef TOOL_SOURCE_DIR
  if (isRoot(fs::path(TOOL_SOURCE_DIR))) fs::current_path(fs::path(TOOL_SOURCE_DIR), ec);
#endif
}


// Sem isto, qualquer excecao nao tratada (ex.: falta de memoria com muitas esferas) fecha o editor sem aviso.
// O relatorio vai para stderr e para crash_report.txt, na pasta de trabalho.
static int runEditorMain(int argc, char** argv);

static const auto gProcT0 = std::chrono::steady_clock::now();   // Q-197: relogio da abertura (ms desde o inicio do processo)
static long long procMs() { return static_cast<long long>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - gProcT0).count()); }

int main(int argc, char** argv) {
  try {
    return runEditorMain(argc, argv);
  } catch (const std::bad_alloc&) {
    std::fprintf(stderr, "ToolEditor: memoria insuficiente (bad_alloc). Veja crash_report.txt.\n");
    if (FILE* f = std::fopen("crash_report.txt", "w")) { std::fprintf(f, "Memoria insuficiente (std::bad_alloc). Reduza o teste ECS ou feche outros programas.\n"); std::fclose(f); }
  } catch (const std::exception& e) {
    std::fprintf(stderr, "ToolEditor: erro nao tratado: %s. Veja crash_report.txt.\n", e.what());
    if (FILE* f = std::fopen("crash_report.txt", "w")) { std::fprintf(f, "Erro nao tratado: %s\n", e.what()); std::fclose(f); }
  } catch (...) {
    std::fprintf(stderr, "ToolEditor: erro nao tratado desconhecido. Veja crash_report.txt.\n");
  }
  tool::Logger::get().dropSink();   // o sink aponta para o Editor ja destruido
  tool::Logger::get().stopAsync();  // nenhuma linha de log se perde no erro fatal
  return 1;
}

static int runEditorMain(int argc, char** argv) {
  bool startPlaying = false, selfTest = false, playerMode = false;
  // Opcoes de linha de comando (bench_cli.hpp): leitura pura, sem efeitos colaterais.
  const editor::bench_cli::Options bo = editor::bench_cli::parse(argc, argv);
  int maxFrames = bo.maxFrames;
  long long ecsCount = bo.ecsCount, voxelCount = bo.voxelCount, terrainPlanes = bo.terrainPlanes, terrainTris = bo.terrainTris;
  long long cloudsCount = bo.cloudsCount, crowdCount = bo.crowdCount, instanceCount = bo.instanceCount;
  bool ecsMover = bo.ecsMover, benchNoOcclusion = bo.benchNoOcclusion, benchOrbit = bo.benchOrbit, benchScene = bo.benchScene;
  int forceAa = bo.forceAa, benchFrames = bo.benchFrames, benchWarmup = bo.benchWarmup, instanceShape = bo.instanceShape;
  double benchDt = bo.benchDt;
  int benchRenderW = bo.benchRenderW, benchRenderH = bo.benchRenderH, benchResizeN = bo.benchResizeN;
  int mapSide = bo.mapSide;
  std::string screenshotPath = bo.screenshotPath, projectArg = bo.projectArg;
  int startApi = bo.startApi;   // --api: o editor pode trocar depois (ver applyStartApi)
  // --console-script <arquivo>: roda os comandos do Console (um por linha, "wait N" segura a fila) sem janela de projeto, imprime no
  // stdout e sai. Mede como o --bench-scene (headless, Game renderizada a cada quadro, nada gravado).
  std::string consoleScript;
  if (const char* v_ = argValue(argc, argv, "--console-script")) consoleScript = v_;
  if (!consoleScript.empty()) { benchScene = true; if (benchRenderW <= 0) { benchRenderW = 1280; benchRenderH = 720; } }

  // --script <roteiro>: eventos de mouse por quadro (input_script.hpp). O tempo de cada quadro vai para o stderr.
  std::unique_ptr<editor::input_script::Player> scriptPlayer;
  if (const char* v_ = argValue(argc, argv, "--script")) {
    scriptPlayer = std::make_unique<editor::input_script::Player>();
    if (!scriptPlayer->load(v_)) { std::fprintf(stderr, "script: nao abriu %s\n", v_); return 2; }
  }
  const bool headless = maxFrames > 0 || ecsCount > 0 || voxelCount > 0 || instanceCount > 0 || terrainPlanes > 0 || cloudsCount > 0 || crowdCount > 0 || benchScene;   // sem dialogo de projeto, sem gravar cena/configuracoes
  if ((ecsCount > 0 || voxelCount > 0 || mapSide > 0 || instanceCount > 0 || terrainPlanes > 0 || cloudsCount > 0 || crowdCount > 0) && projectArg.empty()) { std::fprintf(stderr, "--ecs/--voxel/--instances/--terrain/--clouds/--crowd precisam de --project <pasta de teste> (nao grava o projeto)\n"); return 1; }
  if (hasFlag(argc, argv, "--test-map")) ed_::openTestMap();   // --test-map: captura de tela
  if (hasFlag(argc, argv, "--play")) startPlaying = true; if (hasFlag(argc, argv, "--selftest")) selfTest = true; if (hasFlag(argc, argv, "--player")) playerMode = true;   // hasFlag (cli_args.hpp) faz o mesmo laco por argv
  bool openScriptAtStart = false;   // --edit-script: abre a janela de script do objeto selecionado (capturas)
  if (hasFlag(argc, argv, "--edit-script")) openScriptAtStart = true;
  std::string startLang, startTheme, startScene, focusWin, selectName; int startTab = -1; bool showInputMapAtStart = false; bool showExportAtStart = false; std::string narrativeFile;
  if (const char* v_ = argValue(argc, argv, "--lang")) startLang = v_;
  if (const char* v_ = argValue(argc, argv, "--theme")) startTheme = v_;
  editor::uianim::installPaletteMix();   // troca de tema em OKLab
  if (const char* v_ = argValue(argc, argv, "--palette")) editor::palette::activeIndex() = static_cast<std::size_t>(std::atoi(v_));   // captura: paleta de Appearance pelo indice
  if (const char* v_ = argValue(argc, argv, "--tab")) startTab = std::atoi(v_);
  if (const char* v_ = argValue(argc, argv, "--scene")) startScene = v_;
  if (const char* v_ = argValue(argc, argv, "--focus")) focusWin = v_;   // para capturas de tela: traz uma janela (hier, game, assets...) para frente
  if (const char* v_ = argValue(argc, argv, "--select")) selectName = v_; // seleciona um objeto pelo nome
  if (const char* v_ = argValue(argc, argv, "--help-topic")) editor::openHelp(v_); // capturas de tela: abre a janela Help neste topico
  if (const char* v_ = argValue(argc, argv, "--show-inputmap")) showInputMapAtStart = true;
  if (const char* v_ = argValue(argc, argv, "--show-export")) showExportAtStart = true;   // captura: abre Export game
  if (const char* v_ = argValue(argc, argv, "--narrative")) narrativeFile = v_;   // abre um grafo no Narrative Controller (capturas de tela)
  // Sem janela (autoteste ou medicao com quadros fixos): driver de video "dummy", se o usuario nao escolheu outro.
  const bool noWindow = selfTest || (maxFrames > 0 && startApi != 2);
  if (noWindow && !std::getenv("SDL_VIDEODRIVER")) SDL_setenv_unsafe("SDL_VIDEODRIVER", "dummy", 1);

  // Gamepad (SDL_INIT_GAMEPAD) custa ~300 ms de enumeracao de dispositivos: entra so depois do primeiro quadro (ver o laco).
  // O autoteste nao desenha quadros, entao ele inicia tudo aqui.
  if (!SDL_Init(selfTest ? (SDL_INIT_VIDEO | SDL_INIT_GAMEPAD) : SDL_INIT_VIDEO)) { std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
  enterProjectRoot();
  // Prioridade acima do normal e sem EcoQoS: menos preempcao no meio do quadro. TOOL_OS_PERF=off desliga (ver os_perf.hpp).
  const editor::os_perf::Applied osPerf = selfTest ? editor::os_perf::Applied{} : editor::os_perf::apply(editor::os_perf::optionsFromEnv(std::getenv("TOOL_OS_PERF")));
  if (selfTest) { editor::selfTestExtra() = selfTestSettingsLayout; const int rc = editor::runSelfTest("assets/samples"); SDL_Quit(); return rc; } // sem janela
  SDL_Window* window = SDL_CreateWindow("ToolEngine Editor", 1600, 900, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
  // UI no Diligent: ativa automaticamente no Windows quando ha GPU ativa (evita custo de software SDL).
  // Use --ui-sdl ou modo CPU para voltar ao renderizador SDL.
#if defined(_WIN32)
  bool uiGpuWanted = !headless && !hasFlag(argc, argv, "--ui-sdl");
#else
  bool uiGpuWanted = false;   // por enquanto so Windows (swapchain pelo HWND)
#endif
  if (editor::devFlags().uiGpu) uiGpuWanted = true;
  if (hasFlag(argc, argv, "--ui-gpu")) uiGpuWanted = true;
  if (uiGpuWanted) {
    const char* vd = SDL_GetCurrentVideoDriver();
    if (!vd || std::strcmp(vd, "dummy") == 0) { std::fprintf(stderr, "--ui-gpu: o driver de video 'dummy' nao tem janela nativa; usando a UI no SDL\n"); uiGpuWanted = false; }
  }
  // mainSdl = SDL_Renderer real da janela principal (nulo enquanto a janela pertence ao Diligent). `renderer` e o ponteiro que os
  // paineis recebem todo quadro: o real, ou um renderizador-fantasma (software, superficie 1x1) no modo UI GPU, para chamadas
  // SDL soltas (ex.: spriteui_diagnostics, que nao desenha no modo GPU) serem inofensivas.
  SDL_Renderer* mainSdl = window ? createEditorRenderer(window, headless && !uiGpuWanted, uiGpuWanted) : nullptr;
  SDL_Renderer* renderer = mainSdl;
  if (!window || !renderer) { std::fprintf(stderr, "window/renderer: %s\n", SDL_GetError()); return 1; }
  SDL_SetRenderVSync(renderer, 0); // o limite so e ativado se o usuario selecionar VSync ou um FPS fixo
  SDL_Surface* dummySurface = uiGpuWanted ? SDL_CreateSurface(1, 1, SDL_PIXELFORMAT_RGBA32) : nullptr;
  SDL_Renderer* dummyRenderer = dummySurface ? SDL_CreateSoftwareRenderer(dummySurface) : nullptr;
  editor::sui::UiMainWindow() = window;
  // Renderizador de UI unico das janelas SpriteUI (a tela de inicio tem o dela). Declarado aqui, antes do dispositivo de GPU,
  // porque o hook de troca de API (abaixo) o liga e desliga do backend.
  editor::sui::SpriteUiSdlRenderer uiRenderer;
  std::unique_ptr<editor::sui::UiGpuBackend> uiGpu;   // backend de UI no Diligent (nulo = UI no SDL)

  Editor ed;
  ed.mainWindow = window;
  ed.uiGpuWanted = uiGpuWanted;
  // Hook do Editor::applyApi para a UI no Diligent: acompanha o ciclo de vida do dispositivo (ver Editor::UiPhase).
  ed.uiHook = [&](Editor::UiPhase phase) -> bool {
    using P = Editor::UiPhase;
    switch (phase) {
      case P::DetachGpu:   // dispositivo vai morrer: libera tudo que o backend criou nele
        ed.sceneTex.destroy(); ed.gameTex[0].destroy(); ed.gameTex[1].destroy(); ed.meshTex.destroy();   // ids dinamicos (o backend ainda existe)
        uiRenderer.detachGpu();
        editor::sui::ActiveUiGpu() = nullptr;
        uiGpu.reset();
        return true;
      case P::ReleaseWindow:   // a janela vai para o Diligent: o SDL_Renderer sai (com as texturas dele)
        ed.sceneTex.destroy(); ed.gameTex[0].destroy(); ed.gameTex[1].destroy(); ed.meshTex.destroy();
        editor::view::ImageCache::get().clear();
        uiRenderer.destroy();
        if (mainSdl) { SDL_DestroyRenderer(mainSdl); mainSdl = nullptr; }
        renderer = dummyRenderer;
        return true;
      case P::GpuReady: {   // dispositivo pronto na janela principal: cria o backend e o liga a ponte da SpriteUI
        auto backend = std::make_unique<editor::sui::UiGpuBackend>(*ed.gpuDev);
        if (!backend->init()) return false;
        { int pw = 0, ph = 0; SDL_GetWindowSizeInPixels(window, &pw, &ph); backend->setInitialSwapchainSize(pw, ph); }   // tamanho da criacao da swapchain
        uiGpu = std::move(backend);
        editor::sui::ActiveUiGpu() = uiGpu.get();
        uiRenderer.attachGpu(uiGpu.get());
        renderer = dummyRenderer;
        return true;
      }
      case P::UseSdl:   // modo CPU ou falha: a janela volta a ter um SDL_Renderer
        if (!mainSdl) {
          mainSdl = createEditorRenderer(window, maxFrames > 0, uiGpuWanted);
          if (mainSdl) SDL_SetRenderVSync(mainSdl, 0);
          ed.fpsDirty = true;   // reaplica o vsync escolhido
        }
        renderer = mainSdl ? mainSdl : dummyRenderer;
        return mainSdl != nullptr;
    }
    return false;
  };
  // --no-gpu-cull: desliga o culling de frustum por compute (so para comparar A/B no bench; o caminho CPU volta a valer).
  if (hasFlag(argc, argv, "--no-gpu-cull")) ed.gpuCullEnabled = false;
  if (hasFlag(argc, argv, "--gpu-cull-drop-cpu-frustum")) ed.gpuCullKeepCpuFrustum = false;
  // --gpu-motion (experimento, docs/planos/31): cena opaca persistente na GPU; movimento dos MoverComp calculado no compute; draw indireto.
  // Exige Vulkan/D3D12. Sem a flag o caminho de sempre. Para comparar imagem/tempo use TOOL_MOVER_NOSHADOW=1 nos dois lados.
  if (hasFlag(argc, argv, "--gpu-motion")) ed.gpuMotion = true;
  editor::I18n::get().scan("assets/lang");
  editor::I18n::get().select(editor::kDefaultLanguage);   // ingles sem configuracao salva
  ed.theme.scan("assets/themes");
  
  std::string lastScene, lastProject; int savedApi = 0;
  if (!headless) savedApi = loadSettings(ed, lastScene, lastProject);
  if (!startLang.empty()) editor::I18n::get().select(startLang);
  if (startTab >= 0) openSettings(ed, startTab);
  if (!startTheme.empty()) {
    const auto& pr = editor::builtinThemes();
    for (size_t i = 0; i < pr.size(); ++i) if (startTheme == pr[i].key) ed.theme.setPreset(i);
    for (auto& f : ed.theme.files) if (startTheme == f.name) ed.theme.load(f.path);
  }
  tool::Logger::get().startAsync();   // Q-218: a thread de render nunca espera o mutex do log nem o I/O do console
  // O sink roda na thread de log: so empilha; ed.console so muda na thread principal (drainLog, no topo do laco).
  struct LogPending { std::mutex mu; std::vector<std::pair<tool::LogLevel, std::string>> v; };
  const auto logPend = std::make_shared<LogPending>();
  const auto drainLog = [&ed, logPend] {
    std::vector<std::pair<tool::LogLevel, std::string>> take;
    { std::lock_guard lk(logPend->mu); take.swap(logPend->v); }
    for (auto& t : take) {
      ed.console.emplace_back(t.first, std::move(t.second));
      if (ed.console.size() > editor::console_model::kMaxEntries) ed.console.pop_front();
      ++ed.consoleSerial;
    }
  };
  tool::Logger::get().setSink([&ed, logPend](tool::LogLevel l, std::string_view m) {
    { std::lock_guard lk(logPend->mu); logPend->v.emplace_back(l, std::string(m)); }
    ed.requestFrame();   // linha nova no Console: o proximo quadro a mostra
    std::fprintf(l >= tool::LogLevel::Warn ? stderr : stdout, "[%s] %.*s\n", tool::toString(l), static_cast<int>(m.size()), m.data());
  });
  tool::logInfo("Editor started. t=" + std::to_string(procMs()) + " ms");
  // Primeira execucao (nada salvo e sem --api): antes o padrao era o renderizador de CPU, e quem instalava a engine num PC
  // forte rodava tudo no processador sem saber (export do "PC do Lucas", 2026-11-28: API Software, 80% do quadro em
  // rasterizacao de CPU). Agora tenta a GPU na ordem Vulkan -> Direct3D 12 -> OpenGL; so cai na CPU se as tres falharem.
  const bool autoApi = startApi < 0 && savedApi < 0;
  if (startApi < 0) startApi = std::max(savedApi, 0);
  auto applyStartApi = [&] {
    if (!autoApi) { ed.applyApi(startApi); return; }
    for (int choice : {1, 3, 2}) {   // 1 = Vulkan, 3 = Direct3D 12, 2 = OpenGL (ver Editor::apiName)
      ed.applyApi(choice);
      if (ed.apiActive != 0) { tool::logInfo(std::string("Graphics API chosen automatically (first run): ") + Editor::apiName(choice)); return; }
    }
    tool::logWarn("No GPU API could start (Vulkan, Direct3D 12, OpenGL): using the CPU renderer.");
  };
  // UI no Diligent: o dispositivo nasce na janela principal, que a tela de inicio ainda usa com o SDL_Renderer; entao ele so e
  // criado depois dela (logo abaixo). No caminho de sempre, a API sobe aqui.
  if ((startApi > 0 || autoApi) && !uiGpuWanted) applyStartApi();
  tool::logInfo("Graphics API: " + ed.apiStatus);
  // Diagnostico do ray tracing por GPU: mostra se o dispositivo em uso reconhece DXR / ray query (so informativo).
  if (ed.gpuDev) tool::logInfo(std::string("GPU ray tracing: ") + (ed.gpuDev->supportsRayTracing() ? "available" : "not available") + " t=" + std::to_string(procMs()) + " ms");

  // projeto: cria Project/Assets e Project/Scenes; abre a ultima cena (ou cria "Main" na primeira vez)
  // Projeto: --project <pasta> abre direto; senao (uso normal) a janela de inicio pede nome, autor e pasta.
  if (playerMode) { // jogo exportado: o executavel fica na pasta do jogo, com Data/Project ao lado
    std::error_code pe;
    const std::filesystem::path base = editor::editorFolder();
    std::filesystem::current_path(base, pe);
    projectArg = (base / "Data" / "Project").string();
    startPlaying = true;
  }
  if (!projectArg.empty()) {
    std::string err;
    std::error_code mk;
    std::filesystem::create_directories(projectArg, mk);   // --project cria a pasta se ela nao existir (uso de linha de comando)
    const std::filesystem::path root = editor::openProjectFolder(projectArg, err);
    if (root.empty()) { std::fprintf(stderr, "--project: %s (%s)\n", err.c_str(), projectArg.c_str()); SDL_Quit(); return 1; }
    ed.project.root = root;
  } else if (!headless) {
    // Tela de inicio (SpriteUI): criar ou abrir o projeto antes do editor.
    editor::sui::TextAtlasSet startText;   // um atlas por tamanho de texto (como o resto da UI)
    startText.load("assets/fonts/Xmind-Regular.ttf", SDL_GetWindowDisplayScale(window));   // sem a pasta, usa a fonte embutida
    bool closed = false;
    bool startDone = false;
    editor::start::Model model(lastProject, editor::defaultProjectsFolder(lastProject));
    startDone = editor::start::RunStartScreen(window, renderer, model, startText, editor::defaultProjectsFolder(lastProject), closed);
    if (!startDone) { // fechou na tela de inicio: nada foi criado
      SDL_DestroyRenderer(mainSdl); SDL_DestroyWindow(window); SDL_Quit();
      return 0;
    }
    ed.project.root = model.result();
    saveSettings(ed); // lembra o projeto para o proximo "Abrir ultimo projeto"
  }
  // Abertura: cada etapa pesada (dispositivo e shaders, cena, FBX) roda na thread principal. Em cada passo: carimbo no log (tempo da
  // etapa anterior), titulo da janela com a etapa e eventos bombeados, para o Windows nao marcar "nao responde".
  const std::string loadTitle = window ? std::string(SDL_GetWindowTitle(window)) : std::string();
  auto loadClock = std::chrono::steady_clock::now();
  // Anel girando no centro enquanto o projeto abre (a abertura e sincrona: cada etapa/asset redesenha, no maximo 30 vezes por segundo).
  // Janela no SDL: SDL_RenderGeometry. Janela do Diligent (o SDL_Renderer nao pode mais desenhar): um quadro so com o anel no backend de UI.
  // shortcut: sem texto nem porcentagem na tela (a etapa vai no titulo; a abertura nao sabe o total), so o anel indeterminado.
  editor::load_spinner::Throttle spinnerThrottle;
  auto drawLoadSpinner = [&] {
    const double now = static_cast<double>(SDL_GetTicksNS()) * 1e-9;
    if ((!mainSdl && !uiGpu) || !spinnerThrottle.due(now)) return;
    const auto& pal = editor::palette::active();
    const editor::load_spinner::Color track{pal.border.r, pal.border.g, pal.border.b, 1.f}, arc{pal.accent.r, pal.accent.g, pal.accent.b, 1.f};
    if (uiGpu && ed.gpuDev) {
      int pw = 0, ph = 0, lw = 0, lh = 0;
      SDL_GetWindowSizeInPixels(window, &pw, &ph);
      SDL_GetWindowSize(window, &lw, &lh);
      if (pw <= 0 || ph <= 0) return;   // minimizada
      const auto v = editor::load_spinner::build(static_cast<float>(lw), static_cast<float>(lh), now, track, arc);
      std::vector<editor::sui::UiVertex> gv;
      gv.reserve(v.size());
      for (const auto& p : v) gv.push_back({p.x, p.y, 0.f, 0.f, p.r, p.g, p.b, p.a});
      ed.gpuDev->beginFrame();
      uiGpu->beginFrame(pw, ph, lw, lh);
      uiGpu->drawGeometry(gv.data(), static_cast<int>(gv.size()), nullptr, 0, 0, true, nullptr);
      uiGpu->flush(pal.panel.r, pal.panel.g, pal.panel.b);
      ed.gpuDev->endFrame();   // Flush + Present
      uiGpu->endFrame();
    } else if (mainSdl) {
      int ow = 0, oh = 0;
      SDL_GetCurrentRenderOutputSize(mainSdl, &ow, &oh);
      const auto v = editor::load_spinner::build(static_cast<float>(ow), static_cast<float>(oh), now, track, arc);
      std::vector<SDL_Vertex> sv;
      sv.reserve(v.size());
      for (const auto& p : v) sv.push_back(SDL_Vertex{{p.x, p.y}, {p.r, p.g, p.b, p.a}, {0.f, 0.f}});
      SDL_SetRenderDrawColor(mainSdl, static_cast<Uint8>(pal.panel.r * 255), static_cast<Uint8>(pal.panel.g * 255), static_cast<Uint8>(pal.panel.b * 255), 255);
      SDL_RenderClear(mainSdl);
      SDL_RenderGeometry(mainSdl, nullptr, sv.data(), static_cast<int>(sv.size()), nullptr, 0);
      SDL_RenderPresent(mainSdl);
    }
  };
  auto loadStep = [&](const char* what) {
    const auto now = std::chrono::steady_clock::now();
    if (what) tool::logInfo(std::string("Startup: ") + what + " (previous step took " + std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(now - loadClock).count())) + " ms, t=" + std::to_string(procMs()) + " ms)");
    loadClock = now;
    if (!window || headless) return;
    SDL_SetWindowTitle(window, what ? (std::string("ToolEngine Editor - loading: ") + what + "...").c_str() : (ed.projSettings.projectName.empty() ? loadTitle : "ToolEngine Editor - " + ed.projSettings.projectName).c_str());
    SDL_PumpEvents();
    // Gira com o relogio, nao com o progresso: tambem enquanto shaders ainda compilam em segundo plano (ex.: o loadStep(nullptr) final).
    if (what || (ed.gpuDev && ed.gpuDev->pendingShaderCompiles() > 0)) drawLoadSpinner();
  };
  ed.loadProgress = [&loadStep](const std::string& what) { loadStep(what.c_str()); };
  if ((startApi > 0 || autoApi) && uiGpuWanted) {   // UI no Diligent: agora a janela pode passar para o dispositivo (ver ed.uiHook)
    loadStep("graphics device and shaders");
    applyStartApi();
    tool::logInfo("Graphics API: " + ed.apiStatus + (ed.uiGpuActive ? " (editor UI drawn by the GPU device)" : ""));
  }
  loadStep("project settings");
  ed.project.ensure();
  ed.projSettings.load(ed.project);
  if (!ed.projSettings.projectName.empty()) SDL_SetWindowTitle(window, ("ToolEngine Editor - " + ed.projSettings.projectName).c_str()); // Project/project.json (ligacoes de tags, preset de exportacao); ausente = padrao
  if (!ed.inputMap.load(ed.project)) ed.inputMap = editor::InputMap::defaults(); // Project/input_map.json; ausente = mapa padrao
  ed.applyInputMap();
  ed.refreshScenes();
  loadStep("scene and models");
  {
    const std::string want = !startScene.empty() ? startScene : lastScene;
    const bool exists = std::find(ed.sceneList.begin(), ed.sceneList.end(), want) != ed.sceneList.end();
    if (!want.empty() && exists && ed.openScene(want, false)) {}
    else if (!ed.sceneList.empty() && ed.openScene(ed.sceneList.front(), false)) {}
    else { ed.sceneInfo.name = "Main"; if (ed.projSettings.projectMode == editor::ProjectMode::Mode2D) ed.sceneInfo.twoD = true; /* Q-207: projeto 2D nasce com cena 2D */ ed.createDefaultContent(); ed.applyProjectModeDefaults(); ed.saveScene(); ed.undoReset(); }
  }
  ed.applyProjectModeDefaults();
  loadStep(nullptr);   // fim da abertura: restaura o titulo
  tool::logInfo("Startup: abertura pronta t=" + std::to_string(procMs()) + " ms");
  ed.loadProgress = nullptr;   // o lambda vive so neste escopo
  // --preset N (so para teste visual): aplica o preset grafico a cena que acabou de abrir. Nao grava nada.
  if (bo.graphicsPreset >= 0) {
    ed.graphicsPreset = std::clamp(bo.graphicsPreset, 0, ::editor::kGraphicsPresetCount - 1);
    ::editor::applyGraphicsPreset(ed.graphicsPreset, ed.sceneInfo.render, ed.renderScale, ed.renderScaleSet, ed.aaMode);
  }
  if (showInputMapAtStart) ed.showInputMap = true;
  if (showExportAtStart) ed.showExport = true;
  if (!narrativeFile.empty()) ed.narrative.open(narrativeFile);
  if (startPlaying) ed.startPlay();
  // --ecs N: benchmark sem vsync. Cria N esferas (como "test ECS: N"), mede o tempo de cada quadro depois do nascimento
  // e imprime media, p50, p95 e maximo. Sai sozinho ao fim de benchFrames quadros medidos.
  if (benchNoOcclusion) ed.sceneInfo.render.occlusionCull = false;   // so nesta execucao (headless nao grava a cena)
  // --occlusion-mode gpu|cpu|off: modo de oclusao so nesta execucao (comparacao A/B; docs/planos/34_OCLUSAO_GPU.md).
  if (const char* v_ = argValue(argc, argv, "--occlusion-mode")) {
    const char* m = v_;
    ed.sceneInfo.render.occlusionMode = (std::strcmp(m, "cpu") == 0 || std::strcmp(m, "off") == 0) ? m : "gpu";
  }
  if (forceAa >= 0) ed.aaMode = forceAa;
  if (ecsCount > 0) ed.startEcsTest(ecsCount, !ecsMover);   // --ecs-mover: sem fisica
  if (terrainPlanes > 0) { ed.startTerrainTest(terrainPlanes, terrainTris); ed.flushProgressiveTests(); }
  if (cloudsCount > 0) { ed.startCloudsTest(cloudsCount); ed.flushProgressiveTests(); }
  if (crowdCount > 0) { ed.startCrowdTest(crowdCount); ed.flushProgressiveTests(); }
  if (mapSide > 0) ed.generateChunkMap(mapSide);
  long long instancesMade = 0;
  if (instanceCount > 0) instancesMade = editor::createInstanceScene(ed, instanceCount, instanceShape);   // tudo antes do laco
  // --fx-bench N: um emissor de particulas v2 (preset de fumaca, N particulas vivas e paradas em numero, vida longa) no centro da cena.
  // --fx-norender: simula mas NAO entrega os quads ao renderer (mede o custo do passe de particulas: compare com e sem).
  long long fxBench = 0;
  if (const char* v_ = argValue(argc, argv, "--fx-bench")) fxBench = std::clamp<long long>(std::atoll(v_), 0, 1000000);
  if (hasFlag(argc, argv, "--fx-norender")) ed.fxRender = false;
  if (fxBench > 0) {
    tool::Entity fe = ed.make("FxBench");
    ed_::ParticleFxComp& pf = ed.scene.world().add<ed_::ParticleFxComp>(fe);
    pf.maxParticles = static_cast<int>(fxBench);
    pf.fx.emitter.rate = 0.f; pf.fx.emitter.bursts.clear(); pf.fx.emitter.bursts.push_back({0.f, static_cast<tool::u32>(fxBench)});
    pf.fx.emitter.boxHalf[0] = 10.f; pf.fx.emitter.boxHalf[1] = 4.f; pf.fx.emitter.boxHalf[2] = 8.f;
    pf.fx.init.lifeMin = pf.fx.init.lifeMax = 100000.f;   // nenhuma morre durante a medicao: N vivas e constante
    pf.fx.init.sizeMin = 0.15f; pf.fx.init.sizeMax = 0.25f;
    // --fx-mesh cube|sphere: mesma cena com malhas em vez de quads (medicao do passe de malhas de particula).
    if (const char* m_ = argValue(argc, argv, "--fx-mesh")) {
      if (std::strcmp(m_, "cube") == 0) pf.fx.mesh = tool::particles::MeshKind::Cube;
      else if (std::strcmp(m_, "sphere") == 0) pf.fx.mesh = tool::particles::MeshKind::Sphere;
    }
    std::fprintf(stdout, "fx bench: %lld particles (smoke preset, alpha shader, turbulence every %u frame, mesh %s)\n", fxBench, 1u,
                 pf.fx.mesh == tool::particles::MeshKind::Cube ? "cube" : pf.fx.mesh == tool::particles::MeshKind::Sphere ? "sphere" : "sprite");
  }
  if (voxelCount > 0) {   // chunks em grade quadrada, todos com terreno
    const long long side = static_cast<long long>(std::ceil(std::sqrt(static_cast<double>(voxelCount))));
    for (long long i = 0; i < voxelCount; ++i) ed.makeVoxel("Chunk", static_cast<int>(i % side), static_cast<int>(i / side), true);
  }
  if (!selectName.empty()) ed.scene.world().eachEntity([&](tool::Entity e) { auto* n = ed.scene.world().get<editor::Name>(e); if (n && selectName == n->text) ed.selected = e; });

  bool gamepadStarted = selfTest;   // o subsistema de gamepad sobe depois do primeiro quadro (ver SDL_Init acima)
  bool quit = false;
  int frame = 0;
  const Uint64 t0 = SDL_GetTicksNS();
  if (!consoleScript.empty()) {
    std::string serr;
    if (!editor::consoleHostOf(ed).startScript(consoleScript, serr)) { std::fprintf(stderr, "--console-script: %s\n", serr.c_str()); return 2; }
  }
  const bool bench = ecsCount > 0 || voxelCount > 0 || instanceCount > 0 || terrainPlanes > 0 || cloudsCount > 0 || crowdCount > 0 || benchScene;
  int benchRenderFrame = 0;   // indice do quadro renderizado (da a posicao da camera em --bench-camera orbit)
  // Escala da distancia da camera: acompanha o lado da grade (1 = ~100 mil instancias); --ecs usa a area das esferas.
  const long long scaleRef = instanceCount > 0 ? instanceCount : crowdCount;
  const float benchCamK = scaleRef > 0 ? std::max(0.1f, std::ceil(std::sqrt(static_cast<float>(scaleRef))) / 316.f) : 0.3f;
  std::vector<double> benchMs;
  double benchMinMs = 1e30, benchCpuWorkSum = 0.0, benchCpuWorkMax = 0.0;
  uint64_t benchUpload0 = 0;   // uploads do BatchCB no primeiro quadro medido
  std::array<double, static_cast<size_t>(editor::Zone::Count)> benchZoneMs{};
  std::map<std::string, std::pair<double, int>> benchGpuZones;   // zona de GPU -> (soma em ms, quadros): so com TOOL_GPU_TIMERS=1
  // Fases do benchmark: nascimento (spawn) -> aquecimento (descartado) -> janela medida (steady state).
  int benchSpawnFrames = 0, benchWarmupLeft = benchWarmup;
  Uint64 benchSpawnStartNs = 0, benchSpawnEndNs = 0;
  // Estado fisico no primeiro e no ultimo quadro medido QUE DEU PASSO (quadro sem passo zera os contadores).
  Newtoon::PhysicsWorld::Stats benchPhysStart{}, benchPhysEnd{};
  bool benchPhysHaveStart = false;
  BenchPhysSum benchPhys;
  // TOOL_BENCH_CSV=<arquivo>: grava cada quadro medido (ms total e de cada zona) para achar a origem dos picos.
  std::FILE* benchCsv = nullptr;
  if (!editor::devFlags().benchCsv.empty()) {
    benchCsv = std::fopen(editor::devFlags().benchCsv.c_str(), "w");
    if (benchCsv) { std::fprintf(benchCsv, "frame,total_ms"); for (int z = 0; z < static_cast<int>(editor::Zone::Count); ++z) std::fprintf(benchCsv, ",z%d", z); std::fprintf(benchCsv, ",phys_steps,phys_awake,phys_pairs,phys_contacts,phys_colors\n"); }
  }
  bool benchArmed = false;
  std::uint64_t benchImgHashGame = 1469598103934665603ull, benchImgHashScene = 1469598103934665603ull;   // TOOL_BENCH_IMGHASH
  editor::SpriteUiDiagnostics spriteUiDiagnostics;
  // Fonte e renderizador unicos das janelas SpriteUI.
  editor::sui::TextAtlasSet uiText;   // atlas de glifos por tamanho (texto nitido em qualquer tamanho)
  // O modo --player tambem carrega a fonte: a janela do jogo desenha o texto da UI com ela (mesma fonte do editor).
  // Em --frames as janelas SpriteUI nao aparecem, salvo com --screenshot (print com as janelas reais).
  const bool fontReady = (!headless || !screenshotPath.empty()) &&
      uiText.load("assets/fonts/Xmind-Regular.ttf", SDL_GetWindowDisplayScale(window));
  uiRenderer.setTextSet(&uiText);
  const bool uiReady = fontReady && !playerMode;
  // Janelas do editor em SpriteUI. Sem a fonte, elas nao aparecem.
  std::unique_ptr<editor::profiler_panel::ProfilerPanel> profPanel;
  if (uiReady) profPanel = std::make_unique<editor::profiler_panel::ProfilerPanel>(uiText, uiRenderer);
  {   // Console interativo: o painel Profiler e dono da exportacao; o canal externo so liga com --console-server
    editor::ConsoleHost& ch = editor::consoleHostOf(ed);
    ch.beginProfilerExport = [&]() { if (!profPanel) return false; profPanel->beginExport(static_cast<double>(SDL_GetTicksNS()) * 1e-9); return true; };
    ch.profilerExporting = [&]() { return profPanel && profPanel->exporting(); };
    ch.profilerExportStatus = [&]() { return profPanel ? profPanel->exportStatus() : std::string(); };
    ch.viewVisible = [&](bool game) {
      return game ? dockShown(editor::dock_host::Kind::Game, ed.showGame) : dockShown(editor::dock_host::Kind::Scene, ed.showScene);
    };
    ch.showBothViews = [&] {
      if (!gDock) return false;
      ed.showScene = ed.showGame = true;
      ed.requestFrame();
      return gDock->showSideBySide(editor::dock_host::idOf(editor::dock_host::Kind::Scene), editor::dock_host::idOf(editor::dock_host::Kind::Game));
    };
    ch.showView = [&](bool game) {
      if (!gDock) return false;
      (game ? ed.showGame : ed.showScene) = true;
      gDock->show(editor::dock_host::idOf(game ? editor::dock_host::Kind::Game : editor::dock_host::Kind::Scene));
      ed.requestFrame();
      return true;
    };
    if (hasFlag(argc, argv, "--console-server")) {
      std::string serverErr;
      if (ch.startServer(serverErr)) tool::logInfo("Console server: " + ch.pipeName() + " (session-<pid>.json under LOCALAPPDATA/ToolEngine/console)");
      else tool::logError("Console server failed: " + serverErr);
    }
  }
  std::unique_ptr<editor::statusbar::StatusBarPanel> statusPanel;
  if (uiReady) statusPanel = std::make_unique<editor::statusbar::StatusBarPanel>(uiText, uiRenderer);
  const bool statusSpriteOn = statusPanel != nullptr;
  std::unique_ptr<editor::mainmenu::MainMenuPanel> menuPanel;
  if (uiReady) menuPanel = std::make_unique<editor::mainmenu::MainMenuPanel>(uiText, uiRenderer);
  const bool menuSpriteOn = menuPanel != nullptr;
  std::unique_ptr<editor::modal::ConfirmModal> modalPanel;
  if (uiReady) {
    modalPanel = std::make_unique<editor::modal::ConfirmModal>(uiText, uiRenderer);
    gModal = modalPanel.get();
  }
  std::unique_ptr<editor::help::HelpPanel> helpPanel;
  if (uiReady) helpPanel = std::make_unique<editor::help::HelpPanel>(uiText, uiRenderer);
  std::unique_ptr<editor::testmap::TestMapPanel> testMapPanel;
  if (uiReady) testMapPanel = std::make_unique<editor::testmap::TestMapPanel>(uiText, uiRenderer);
  std::unique_ptr<editor::exportui::Panel> exportPanel;   // Export game em SpriteUI (exportacao em export_panel.hpp)
  if (uiReady) exportPanel = std::make_unique<editor::exportui::Panel>(uiText, uiRenderer);
  std::unique_ptr<editor::inputui::Panel> inputPanel;     // Input Map em SpriteUI (dados em input_map.hpp)
  if (uiReady) inputPanel = std::make_unique<editor::inputui::Panel>(uiText, uiRenderer);
  std::unique_ptr<editor::nodeui::Panel> nodePanel;       // Node em SpriteUI (isolamento: ed.isolatedRoot)
  if (uiReady) nodePanel = std::make_unique<editor::nodeui::Panel>(uiText, uiRenderer);
  bool testMapGenerate = false;   // o botao "Generate map" so marca; o mapa e gerado depois do quadro
  bool exportRequested = false;   // o botao "Export game" so marca; a exportacao roda depois do quadro
  std::unique_ptr<editor::console_panel::ConsolePanel> consolePanel;
  if (uiReady) consolePanel = std::make_unique<editor::console_panel::ConsolePanel>(uiText, uiRenderer);
  SDL_Cursor* spriteTextCursor = uiReady ? SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_TEXT) : nullptr;
  if (uiReady && !spriteTextCursor) {
    static const Uint8 iBeamData[32] = {
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00,
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00,
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00,
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00
    };
    static const Uint8 iBeamMask[32] = {
      0x3C,0x00, 0x7E,0x00, 0xFF,0x00, 0xFF,0x00,
      0x7E,0x00, 0x3C,0x00, 0x18,0x00, 0x18,0x00,
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00,
      0x18,0x00, 0x18,0x00, 0x18,0x00, 0x18,0x00
    };
    spriteTextCursor = SDL_CreateCursor(iBeamData, iBeamMask, 16, 16, 7, 7);
  }
  bool cursorWarningLogged = false;
  if (uiReady && !spriteTextCursor) tool::logWarn(std::string("Could not create text cursor: ") + SDL_GetError());
  std::unique_ptr<editor::hierarchy_panel::HierarchyPanel> hierPanel;
  if (uiReady) hierPanel = std::make_unique<editor::hierarchy_panel::HierarchyPanel>(uiText, uiRenderer);
  if (hierPanel) hierPanel->setTextScale(ed.hierarchyTextScale);   // aplica a escala salva da Hierarchy
  std::unique_ptr<editor::settings_panel::SettingsPanel> settingsPanel;
  if (uiReady) settingsPanel = std::make_unique<editor::settings_panel::SettingsPanel>(uiText, uiRenderer);
  std::unique_ptr<editor::inspector_panel::InspectorPanel> inspPanel;
  if (uiReady) inspPanel = std::make_unique<editor::inspector_panel::InspectorPanel>(uiText, uiRenderer);
  std::unique_ptr<editor::coding::Panel> codingPanel;
  if (uiReady) {
    codingPanel = std::make_unique<editor::coding::Panel>(uiText, uiRenderer);
    codingPanel->onShaderSaved = [&ed](const std::filesystem::path& p) {
      if (ed.apiActive != 0 && ed.gpu.requestPbrHotReload()) {
        ed.statusLine = "Compiling shader in background: " + p.filename().string() + "...";
        tool::logInfo(ed.statusLine);
      }
    };
    codingPanel->onCppScriptSaved = [&ed](const std::filesystem::path& p, const std::string& src) {
      if (ed.scriptHost.requestBackgroundBuild(src, p.filename().string())) {
        ed.statusLine = "Compiling C++ script DLL in background: " + p.filename().string() + "...";
        tool::logInfo(ed.statusLine);
      }
    };
    // Aplica os tamanhos salvos do Coding (0 = padrao do painel) e guarda o valor em uso.
    if (ed.codeFontSize > 0.f) codingPanel->setFontSize(ed.codeFontSize);
    if (ed.listFontSize > 0.f) codingPanel->setListFontSize(ed.listFontSize);
    ed.codeFontSize = codingPanel->fontSize(); ed.listFontSize = codingPanel->listFontSize();
  }
  std::unique_ptr<editor::script_window::Panel> scriptPanel;
  if (uiReady) scriptPanel = std::make_unique<editor::script_window::Panel>(uiText, uiRenderer);
  gScriptPanel = scriptPanel.get();
  if (openScriptAtStart && gScriptPanel) {   // so para captura: anexa um script ja existente ao objeto (em memoria)
    auto& w = ed.scene.world();
    if (!w.has<editor::ScriptComp>(ed.selected)) { editor::ScriptComp sc; editor::ser::copyStr(sc.path, sizeof sc.path, "Assets/Scripts/Scenes/Main.scene.tool.js"); w.add<editor::ScriptComp>(ed.selected, sc); }
    gScriptPanel->open(ed);
  }
  gInspectorPanel = inspPanel.get();
  std::unique_ptr<editor::scenesui::Panel> scenesPanel;
  if (uiReady) scenesPanel = std::make_unique<editor::scenesui::Panel>(uiText, uiRenderer);
  gScenesPanel = scenesPanel.get();
  std::unique_ptr<TooltipLayer> tipLayer;   // balao de ajuda (Settings e Scenes), desenhado no fim do quadro
  if (uiReady) tipLayer = std::make_unique<TooltipLayer>(uiText, uiRenderer);
  std::unique_ptr<editor::NarrativePanel> narrativePanel;   // Narrative Controller em SpriteUI (dados: ed.narrative)
  if (uiReady) narrativePanel = std::make_unique<editor::NarrativePanel>(uiText, uiRenderer, ed.narrative);
  // Janelas novas em SpriteUI: Shader Graph (grafo inicial cinza -> saida), Fluid Mechanics (simulacao) e Subsurface Prismatic (curvas).
  ed.shaderGraph = editor::ShaderGraphPanel::defaultGraph();
  std::unique_ptr<editor::ShaderGraphPanel> shaderGraphPanel;
  std::unique_ptr<editor::FluidPanel> fluidPanel;
  std::unique_ptr<editor::SssCurvePanel> sssPanel;
  tool::Entity sssLocalTarget{};
  if (uiReady) {
    shaderGraphPanel = std::make_unique<editor::ShaderGraphPanel>(uiText, uiRenderer, ed.shaderGraph);
    fluidPanel = std::make_unique<editor::FluidPanel>(uiText, uiRenderer, ed.fluidSim);
    sssPanel = std::make_unique<editor::SssCurvePanel>(uiText, uiRenderer, ed.sssCurve);
  }
  std::unique_ptr<editor::infoui::Panel> editorInfoPanel;   // Editor info em SpriteUI (rascunho em editor_info_model.hpp)
  if (uiReady) editorInfoPanel = std::make_unique<editor::infoui::Panel>(uiText, uiRenderer);
  bool editorInfoWasOpen = false;
  std::unique_ptr<editor::assetsui::Panel> assetsPanel;   // Assets em SpriteUI
  if (uiReady) assetsPanel = std::make_unique<editor::assetsui::Panel>(uiText, uiRenderer);
  std::unique_ptr<editor::scene_view_panel::ScenePanel> scenePanel;
  std::unique_ptr<editor::game_view_panel::GamePanel> gamePanel;
  if (uiReady) scenePanel = std::make_unique<editor::scene_view_panel::ScenePanel>(uiText, uiRenderer);
  if (fontReady) gamePanel = std::make_unique<editor::game_view_panel::GamePanel>(uiText, uiRenderer);
  gScenePanel = scenePanel.get();
  gGamePanel = gamePanel.get();
  std::unique_ptr<editor::mesh_editor_panel::MeshEditorPanel> meshPanel;
  if (fontReady) meshPanel = std::make_unique<editor::mesh_editor_panel::MeshEditorPanel>(uiText, uiRenderer);
  gMeshPanel = meshPanel.get();
  std::unique_ptr<editor::sprite_editor_panel::SpriteEditorPanel> spritePanel;
  if (fontReady) spritePanel = std::make_unique<editor::sprite_editor_panel::SpriteEditorPanel>(uiText, uiRenderer);
  gSpritePanel = spritePanel.get();
  std::unique_ptr<editor::dock_host::Host> dockOwner;   // antes do laço: destruido antes dos paineis
  if (uiReady) {   // docking: as janelas SpriteUI acopláveis; o host decide area, aba e encaixe
    using editor::dock_host::Kind;
    dockOwner = std::make_unique<editor::dock_host::Host>(uiText, uiRenderer);
    gDock = dockOwner.get();
    addDockWindow(*dockOwner, Kind::Hierarchy, [] { return std::string(T("Hierarchy")); }, [&ed]() -> bool& { return ed.showHierarchy; }, [&] { return hierPanel.get(); });
    addDockWindow(*dockOwner, Kind::Scene, [] { return std::string(T("Scene")); }, [&ed]() -> bool& { return ed.showScene; }, [&] { return scenePanel.get(); });
    addDockWindow(*dockOwner, Kind::Game, [] { return std::string(T("Game")); }, [&ed]() -> bool& { return ed.showGame; }, [&] { return gamePanel.get(); });
    addDockWindow(*dockOwner, Kind::MeshEditor, [] { return std::string(T("Mesh Editor")); }, [&ed]() -> bool& { return ed.showEditMesh; }, [&] { return meshPanel.get(); });
    addDockWindow(*dockOwner, Kind::SpriteEditor, [] { return std::string(T("Sprite Editor")); }, [&ed]() -> bool& { return ed.showSpriteEditor; }, [&] { return spritePanel.get(); });
    addDockWindow(*dockOwner, Kind::Scenes, [] { return std::string(T("Scenes")); }, [&ed]() -> bool& { return ed.showScenes; }, [&] { return scenesPanel ? &scenesPanel->view() : nullptr; });
    addDockWindow(*dockOwner, Kind::Assets, [] { return std::string(T("Assets")); }, [&ed]() -> bool& { return ed.showAssets; }, [&] { return assetsPanel ? &assetsPanel->view() : nullptr; });
    addDockWindow(*dockOwner, Kind::Console, [] { return std::string(T("Console")); }, [&ed]() -> bool& { return ed.showConsole; }, [&] { return consolePanel.get(); });
    addDockWindow(*dockOwner, Kind::Profiler, [] { return std::string(T("Profiler")); }, [&ed]() -> bool& { return ed.showProfiler; }, [&] { return profPanel.get(); });
    addDockWindow(*dockOwner, Kind::Inspector, [] { return std::string(T("Inspector")); }, [&ed]() -> bool& { return ed.showInspector; }, [&] { return inspPanel ? &inspPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Settings, [] { return std::string(T("Settings")); }, [&ed]() -> bool& { return ed.showSettings; }, [&] { return settingsPanel ? &settingsPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Coding, [] { return std::string(T("Coding")); }, [&ed]() -> bool& { return ed.showCoding; }, [&] { return codingPanel ? &codingPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Narrative, [] { return std::string(T("Narrative Controller")); }, [&ed]() -> bool& { return ed.showNarrative; }, [&] { return narrativePanel ? &narrativePanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::ShaderGraph, [] { return std::string(T("Shader Graph")); }, [&ed]() -> bool& { return ed.showShaderGraph; }, [&] { return shaderGraphPanel ? &shaderGraphPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Fluid, [] { return std::string(T("Fluid Mechanics")); }, [&ed]() -> bool& { return ed.showFluid; }, [&] { return fluidPanel ? &fluidPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::SssCurve, [] { return std::string(T("Subsurface Prismatic")); }, [&ed]() -> bool& { return ed.showSssCurve; }, [&] { return sssPanel ? &sssPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::InputMap, [] { return std::string(T("Input Map")); }, [&ed]() -> bool& { return ed.showInputMap; }, [&] { return inputPanel ? &inputPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Export, [] { return std::string(T("Export game")); }, [&ed]() -> bool& { return ed.showExport; }, [&] { return exportPanel ? &exportPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Help, [] { return std::string(T("Help")); }, []() -> bool& { return editor::helpState().open; }, [&] { return helpPanel ? &helpPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::TestMap, [] { return std::string(T("Test map of chunks")); }, []() -> bool& { return editor::testMapState().open; }, [&] { return testMapPanel ? &testMapPanel->chrome() : nullptr; });
    addDockWindow(*dockOwner, Kind::Node, [] { return std::string(T("Node")); }, [&ed]() -> bool& { return ed.showNode; }, [&] { return nodePanel ? &nodePanel->chrome() : nullptr; });
    dockOwner->load(kDockLayoutFile);   // organizacao salva na sessao anterior (se houver e for valida)
  }
  // Ritmo dos quadros (frame_pacing.hpp): ocioso e sem nada pedindo, o laco dorme em vez de refazer a interface a cada ~16 ms.
  editor::frame_pacing::Pacer pacer(2, 100.0);   // acorda a cada 100 ms para reconferir as fontes que nao geram evento
  editor::frame_pacing::FrameClock frameClock;   // dt do jogo, das particulas e da interface
  editor::frame_pacing::Limiter fpsLimiter;      // prazos do limite de 30/60/120 FPS
  double lastDrawSec = 0.0;      // inicio do ultimo quadro desenhado
  double trailingAt = -1.0;      // quadro extra ~450 ms depois da ultima atividade (prazos de 0,4 s: checagem de scripts)
  double settingsSaveAt = 0.0;   // debounce de 0,5 s para gravar editor_settings.json sem travar sliders
  struct PollSig {               // fontes de mudanca sem evento SDL: qualquer diferenca pede um quadro
    std::uint64_t console = 0, assetsRev = 0; unsigned loads = 0; std::size_t entities = 0; int errors = 0, warnings = 0; bool imports = false; std::string status;
    bool operator==(const PollSig&) const = default;
  } lastPollSig;
  while (!quit) {
    const auto gapTopT0 = editor::FrameProfiler::Clock::now(); const float gapTopW0 = ed.prof.waitMs;   // zona LoopGap: topo do laco ate beginFrame
    bool idled = false;   // dormiu sem desenhar antes deste quadro
    if (!headless) {   // espera ANTES de iniciar o quadro: iteracao pulada nao entra no historico do Profiler (so soma a espera)
      const auto secNow = [] { return static_cast<double>(SDL_GetTicksNS()) * 1e-9; };
      for (;;) {
        SDL_PumpEvents();
        const double nowS = secNow();
        PollSig sig;
        sig.console = ed.consoleSerial; sig.assetsRev = editor::assetsRevision(); sig.loads = ed.sceneLoads;
        sig.entities = ed.scene.world().liveCount();
        sig.errors = static_cast<int>(tool::debug().count(tool::Severity::Error)); sig.warnings = static_cast<int>(tool::debug().count(tool::Severity::Warning));
        { std::lock_guard lk(editor::importMutex()); sig.imports = !editor::importQueue().empty(); }   // dialogo de arquivos responde em outra thread
        sig.status = ed.statusLine;
        if (!(sig == lastPollSig)) { lastPollSig = sig; ed.requestFrame(); }
        editor::frame_pacing::Inputs in;
        in.eventArrived = SDL_HasEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        in.playing = ed.playing;
        in.anyViewBusy = !ed.viewsIdle();
        in.frameRequested = ed.frameRequested.load(std::memory_order_relaxed);
        // Sempre desenha: jogo exportado, roteiro de teste, primeiros quadros, navegacao livre, troca de API e fila do console.
        in.alwaysRender = playerMode || scriptPlayer != nullptr || frame < 30 || ed.freeFly || ed.apiPending >= 0 ||
                          editor::consoleBusy(ed);
        in.nowSec = nowS;
        double deadline = editor::frame_pacing::kNoDeadline;
        if (trailingAt > 0.0) deadline = std::min(deadline, trailingAt);
        if (settingsSaveAt > 0.0) deadline = std::min(deadline, settingsSaveAt);
        // Profiler visivel e rodando (ou exportando): graficos ao vivo, 4 Hz (o painel limita o refresh a 4 Hz).
        if (profPanel && ((dockShown(editor::dock_host::Kind::Profiler, ed.showProfiler) && !ed.prof.paused) || profPanel->exporting()))
          deadline = std::min(deadline, lastDrawSec + 0.25);   // Q-220: 4 Hz, igual ao refresh do painel
        // Botao esquerdo preso: a guarda do botao precisa conferir o SDL (soltura perdida) sem esperar um evento.
        if (gPointerGuard.leftHeld) deadline = std::min(deadline, lastDrawSec + 0.05);
        in.deadlineSec = deadline;
        const editor::frame_pacing::Decision d = pacer.decide(in);
        if (d.render) {
          ed.frameRequested.store(false, std::memory_order_relaxed);
          lastDrawSec = nowS;
          if (trailingAt > 0.0 && nowS >= trailingAt) trailingAt = -1.0;
          break;
        }
        idled = true;
        const auto waitStart = editor::FrameProfiler::Clock::now();
        SDL_Event waited;
        if (SDL_WaitEventTimeout(&waited, std::max(1, static_cast<int>(std::ceil(d.waitMs))))) SDL_PushEvent(&waited);   // o evento volta para a fila
        ed.prof.addWait(std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - waitStart).count());
      }
    }
    const Uint64 frameStart = SDL_GetTicksNS();
    frameClock.begin(frameStart, idled);
    if (idled) fpsLimiter.reset();
    ed.applyPendingApi();   // troca de API pedida no quadro anterior (com o aviso ja desenhado)
    if (ed.fpsDirty && renderer) { SDL_SetRenderVSync(renderer, ed.fpsMode == 0 && !headless ? 1 : 0); ed.fpsDirty = false; }
    if (ed.gpuDev) ed.gpuDev->setPresentVsync(ed.fpsMode == 0 && !headless);   // vsync do swapchain segue o Frame rate (barato: todo quadro)
    tool::debug().beginFrame();
    ed.prof.spikeDetail = [](bool frameDone) -> std::string {   // spikes.log: qual painel ou etapa pesou naquele quadro
      if (!frameDone) return tool::passCpuLog().topFrame(20);
      tool::passCpuLog().frame.clear();
      return {};
    };
    drainLog();
    ed.prof.add(editor::Zone::LoopGap, std::max(0.f, std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - gapTopT0).count() - (ed.prof.waitMs - gapTopW0)));
    ed.prof.beginFrame();
    if (ed.drsOn && !ed.prof.paused && ed.prof.last.views > 0) {   // DRS (Q-013): so quadros que desenharam vista; GPU por passe se houver, senao o quadro sem a espera ociosa
      constexpr int kH = editor::FrameProfiler::kHistory;
      const size_t pi = static_cast<size_t>((ed.prof.head + kH - 1) % kH);
      float drsMs = ed.prof.workMs[pi] + ed.prof.zoneMs[static_cast<size_t>(editor::Zone::Present)][pi];
      if (ed.gpuDev && ed.gpuDev->gpuTimersEnabled()) { float g = 0.f; for (const auto& z : ed.gpuDev->gpuZones()) g += static_cast<float>(z.second); if (g > 0.f) drsMs = g; }
      ed.drs.update(drsMs);
    }
    tool::passCpuLog().perFrame = ed.prof.spikeThresholdMs > 0.f;
    // Areas dos paineis SpriteUI para o roteador: vem do quadro anterior (o layout so muda ao redimensionar).
    gPanelRouter.beginFrame();
    if (tipLayer) {   // tooltip do Settings: tempo parado do mouse; botao apertado ou menu aberto escondem o balao
      float tmx = 0.f, tmy = 0.f;
      const bool down = (SDL_GetMouseState(&tmx, &tmy) & SDL_BUTTON_LMASK) != 0;
      static Uint64 lastTipNs = SDL_GetTicksNS();
      const Uint64 nowNs = SDL_GetTicksNS();
      const float tdt = std::min(0.25f, static_cast<float>(nowNs - lastTipNs) * 1e-9f);   // salto grande (idle) vale no maximo 0,25 s
      lastTipNs = nowNs;
      tipLayer->tip.beginFrame(tmx, tmy, tdt);
      if (down || (menuPanel && menuPanel->popupOpen())) tipLayer->tip.suppress();
      // Q-198: sobre um rotulo cortado o balao precisa de quadros ate o atraso passar (sem eventos o editor nao redesenha).
      if (editor::tooltip::overflow().hovering(tmx, tmy) && tipLayer->tip.stillSeconds() < editor::tooltip::kDelay) ed.requestFrame();
    }
    namespace pr = editor::panel_router;
    if (menuPanel) {
      int screenW = 0, screenH = 0;
      SDL_GetWindowSize(window, &screenW, &screenH);
      gPanelRouter.add(pr::kMenuBarHandle, {0.f, 0.f, static_cast<float>(screenW), editor::ui_style::barHeight()}, ToolEngine::SpriteUi::UILayer::Docked);
      if (menuPanel->popupOpen()) {
        // Lista aberta: fundo de captura (cliques fora dela nao chegam as janelas de tras) e a propria lista por cima.
        gPanelRouter.add(pr::kMenuBarHandle, {0.f, 0.f, static_cast<float>(screenW), static_cast<float>(screenH)}, ToolEngine::SpriteUi::UILayer::Popup);
        const editor::sui::Box pb = menuPanel->popupBox();
        gPanelRouter.add(pr::kMenuBarHandle, {pb.x, pb.y, pb.w, pb.h}, ToolEngine::SpriteUi::UILayer::Popup);
      }
    }
    // Q-208: camada e z de cada janela do dock (solta fica acima das acopladas; entre soltas, a tocada por ultimo).
    using DK = editor::dock_host::Kind;
    const auto layerOf = [&](DK k) { return gDock && gDock->floating(editor::dock_host::idOf(k)) ? ToolEngine::SpriteUi::UILayer::Floating : ToolEngine::SpriteUi::UILayer::Docked; };
    const auto zOf = [&](DK k) { return gDock ? gDock->zRank(editor::dock_host::idOf(k)) : 0.f; };
    const auto addDock = [&](editor::panel_router::Area a, DK k, ToolEngine::SpriteUi::UIHandle h) { gPanelRouter.add(h, a, layerOf(k), zOf(k)); };
    const auto dockFrame = [&](DK k) -> editor::panel_router::Area {
      const auto f = gDock ? gDock->frameOf(editor::dock_host::idOf(k)) : std::nullopt;
      return f ? editor::panel_router::Area{f->position.x, f->position.y, f->size.x, f->size.y} : editor::panel_router::Area{};
    };
    if (hierPanel && dockShown(editor::dock_host::Kind::Hierarchy, ed.showHierarchy)) {
      const auto hr = hierPanel->frameRect();
      addDock({hr.position.x, hr.position.y, hr.size.x, hr.size.y}, DK::Hierarchy, pr::kHierarchyHandle);
      if (hierPanel->hasOpenMenu()) {
        int hsw = 0, hsh = 0;
        SDL_GetWindowSize(window, &hsw, &hsh);
        gPanelRouter.add(pr::kHierarchyHandle, {0.f, 0.f, static_cast<float>(hsw), static_cast<float>(hsh)}, ToolEngine::SpriteUi::UILayer::Popup);
      }
    }
    if (settingsPanel && ed.showSettings && gSettingsFrame)
      addDock({gSettingsRect.x, gSettingsRect.y, gSettingsRect.w, gSettingsRect.h}, DK::Settings, pr::kSettingsHandle);
    if (assetsPanel && ed.showAssets) {   // Assets: idem; cobre o ponteiro por cima dos outros paineis
      const auto ar = assetsPanel->rect();
      addDock({ar.position.x, ar.position.y, ar.size.x, ar.size.y}, DK::Assets, pr::kAssetsHandle);
    }
    if (scenesPanel && ed.showScenes) {   // Scenes: a janela SpriteUI cobre o ponteiro por cima dos outros paineis
      const auto sr = scenesPanel->rect();
      addDock({sr.position.x, sr.position.y, sr.size.x, sr.size.y}, DK::Scenes, pr::kScenesHandle);
    }
    if (codingPanel && ed.showCoding && gCodingBody.h > 0.f) {   // Coding: corpo SpriteUI cobre o ponteiro por cima dos outros paineis
      addDock({gCodingBody.x, gCodingBody.y, gCodingBody.w, gCodingBody.h}, DK::Coding, pr::kCodingHandle);
    }
    if (narrativePanel && ed.showNarrative && narrativePanel->chrome().visible() && !narrativePanel->chrome().minimized()) {   // Narrative: moldura SpriteUI
      const auto nr = narrativePanel->chrome().frameRect();
      addDock({nr.position.x, nr.position.y, nr.size.x, nr.size.y}, DK::Narrative, pr::kNarrativeHandle);
    }
    // Janelas novas: moldura no roteador (um clique dentro dela nao chega as janelas de baixo).
    if (shaderGraphPanel && ed.showShaderGraph && shaderGraphPanel->chrome().visible() && !shaderGraphPanel->chrome().minimized()) {
      const auto r = shaderGraphPanel->chrome().frameRect();
      addDock({r.position.x, r.position.y, r.size.x, r.size.y}, DK::ShaderGraph, pr::kShaderGraphHandle);
    }
    if (fluidPanel && ed.showFluid && fluidPanel->chrome().visible() && !fluidPanel->chrome().minimized()) {
      const auto r = fluidPanel->chrome().frameRect();
      addDock({r.position.x, r.position.y, r.size.x, r.size.y}, DK::Fluid, pr::kFluidHandle);
    }
    if (sssPanel && ed.showSssCurve && sssPanel->chrome().visible() && !sssPanel->chrome().minimized()) {
      const auto r = sssPanel->chrome().frameRect();
      addDock({r.position.x, r.position.y, r.size.x, r.size.y}, DK::SssCurve, pr::kSssCurveHandle);
    }
    // Inspector, Console e Profiler tambem entram no roteador (antes recebiam tudo sem perguntar).
    // Mesh Editor e Sprite Editor (Q-216): tambem entram no roteador, como os outros paineis.
    if (meshPanel && dockShown(DK::MeshEditor, ed.showEditMesh)) addDock(dockFrame(DK::MeshEditor), DK::MeshEditor, editor::dock_host::idOf(DK::MeshEditor));
    if (spritePanel && dockShown(DK::SpriteEditor, ed.showSpriteEditor)) addDock(dockFrame(DK::SpriteEditor), DK::SpriteEditor, editor::dock_host::idOf(DK::SpriteEditor));
    if (inspPanel) addDock(dockFrame(DK::Inspector), DK::Inspector, pr::kInspectorHandle);
    if (consolePanel) addDock(dockFrame(DK::Console), DK::Console, editor::dock_host::idOf(DK::Console));
    if (profPanel) addDock(dockFrame(DK::Profiler), DK::Profiler, editor::dock_host::idOf(DK::Profiler));
    {   // Popups: o dono captura a tela inteira (clique fora fecha e nao chega a ninguem); modal vence qualquer popup.
      int pw = 0, ph = 0;
      SDL_GetWindowSize(window, &pw, &ph);
      const editor::panel_router::Area screen{0.f, 0.f, static_cast<float>(pw), static_cast<float>(ph)};
      if (inspPanel && inspPanel->popupOpen()) gPanelRouter.add(pr::kInspectorHandle, screen, ToolEngine::SpriteUi::UILayer::Popup);
      if (settingsPanel && settingsPanel->overlayOpen()) gPanelRouter.add(pr::kSettingsHandle, screen, ToolEngine::SpriteUi::UILayer::Popup);
      if (gModal && gModal->isOpen()) gPanelRouter.addModal(pr::kModalHandle, screen);
    }
    // Input Map, Export, Help e Test map: moldura padrao; cada uma cobre o ponteiro com o proprio id do dock.
    auto routeFramed = [&](editor::framed::Chrome* c, editor::dock_host::Kind k, bool open) {
      if (!c || !open || !c->visible() || c->minimized()) return;
      const auto fr = c->frameRect();
      gPanelRouter.add(editor::dock_host::idOf(k), {fr.position.x, fr.position.y, fr.size.x, fr.size.y}, ToolEngine::SpriteUi::UILayer::Docked);
    };
    routeFramed(inputPanel ? &inputPanel->chrome() : nullptr, editor::dock_host::Kind::InputMap, ed.showInputMap);
    routeFramed(exportPanel ? &exportPanel->chrome() : nullptr, editor::dock_host::Kind::Export, ed.showExport);
    routeFramed(testMapPanel ? &testMapPanel->chrome() : nullptr, editor::dock_host::Kind::TestMap, editor::testMapState().open);
    routeFramed(nodePanel ? &nodePanel->chrome() : nullptr, editor::dock_host::Kind::Node, ed.showNode);
    routeFramed(helpPanel ? &helpPanel->chrome() : nullptr, editor::dock_host::Kind::Help, editor::helpState().open);
    if (scriptPlayer) {
      static auto lastStart = std::chrono::steady_clock::now();
      const auto now = std::chrono::steady_clock::now();
      const double ms = std::chrono::duration<double, std::milli>(now - lastStart).count();
      lastStart = now;
      std::fprintf(stderr, "script: quadro %d %.1f ms\n", frame, ms);
      scriptPlayer->pump(frame, SDL_GetWindowID(window));
    }
    SDL_Event e;
    editor::ZoneTimer zone(ed.prof, editor::Zone::Events);
    int nEvents = 0;
    spriteUiDiagnostics.beginFrame();
    // Guarda do botao: se o editor ainda ve o botao esquerdo preso mas o SDL diz que ele foi solto (o BUTTON_UP se
    // perdeu), empurra a soltura sintetica para a fila. Assim nenhum arraste continua depois de soltar o mouse.
    SDL_PumpEvents();
    {
      float mx = 0.f, my = 0.f;
      const bool sdlLeft = (SDL_GetMouseState(&mx, &my) & SDL_BUTTON_LMASK) != 0;
      // Soltura real ainda na fila (SDL_PumpEvents ja atualizou o estado, o laco abaixo ainda nao leu o evento): nao sintetiza.
      const bool upQueued = SDL_HasEvent(SDL_EVENT_MOUSE_BUTTON_UP);
      if (editor::pointer_guard::releaseMissed(gPointerGuard, sdlLeft, scriptPlayer != nullptr, upQueued)) {
        SDL_Event up{};
        up.type = SDL_EVENT_MOUSE_BUTTON_UP;
        up.button.windowID = SDL_GetWindowID(window);
        up.button.button = SDL_BUTTON_LEFT;
        up.button.down = false;
        up.button.clicks = 1;
        up.button.x = mx;
        up.button.y = my;
        SDL_PushEvent(&up);
        editor::pointer_guard::observeLeft(gPointerGuard, false);
      }
    }
    while (SDL_PollEvent(&e)) {
      trailingAt = static_cast<double>(SDL_GetTicksNS()) * 1e-9 + 0.45;   // quadro extra depois da ultima atividade (prazos de 0,4 s)
      editor::frameInput().onEvent(e);   // entrada do quadro (SDL), para a Scene e o Game
      if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) editor::pointer_guard::observeLeft(gPointerGuard, true);
      if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT) editor::pointer_guard::observeLeft(gPointerGuard, false);
      // Movimento do mouse sem botao (so passar por cima) nao conta como atividade: senao a cena nunca fica ociosa
      // e cada pixel de mouse refaz as duas vistas por 3 quadros. A interface continua redesenhando a cada quadro.
      // Q-206: clique/roda tomado so por um painel de interface nao acorda as vistas 3D (so mudanca de cena acorda:
      // undoTick/restoreState e troca de selecao chamam requestViews). O contador entra no destrutor, entao os
      // caminhos com `continue` (modal, menu, popups) e os eventos de teclado continuam acordando como antes.
      const bool hoverOnly = e.type == SDL_EVENT_MOUSE_MOTION && e.motion.state == 0 && !ed.freeFly;
      struct WakeOnExit {
        int& n;
        bool pending;
        ~WakeOnExit() { if (pending) ++n; }
      } wake{nEvents, !hoverOnly};
      const bool clickOrWheel = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_MOUSE_WHEEL;
      // Dono do clique: popup aberto (menu, lista, contexto, seletor de cor, modal) quando o ponteiro chega. O clique
      // que so fecha o popup tambem e dele; a Scene/Game so ve o gesto se nenhuma camada de cima o tomou.
      const bool inspPopupOpen = inspPanel && dockShown(editor::dock_host::Kind::Inspector, ed.showInspector) && inspPanel->popupOpen();
      const bool setPopupOpen = settingsPanel && dockShown(editor::dock_host::Kind::Settings, ed.showSettings) && settingsPanel->overlayOpen();
      // Q-208: entrega unica. Cada painel so recebe ponteiro se o roteador manda (camada, popup, dono do clique);
      // o que nao recebe movimento ganha um ponto fora da tela para apagar o hover.
      const bool pointerEvt = isPointerEvent(e);
      const float ptrX = pointerEvt ? pointerX(e) : 0.f;
      const float ptrY = pointerEvt ? pointerY(e) : 0.f;
      const editor::panel_router::Phase ptrPhase = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? editor::panel_router::Phase::Down
                                                 : e.type == SDL_EVENT_MOUSE_BUTTON_UP ? editor::panel_router::Phase::Up
                                                 : e.type == SDL_EVENT_MOUSE_WHEEL ? editor::panel_router::Phase::Wheel
                                                                                   : editor::panel_router::Phase::Move;
      // Id do ponteiro do evento: mouse = 0, dedo SDL = fingerID + 1 (Q-215 constroi a entrega multitouch em cima disso).
      const editor::panel_router::PointerId ptrId = (e.type >= SDL_EVENT_FINGER_DOWN && e.type <= SDL_EVENT_FINGER_CANCELED) ? static_cast<editor::panel_router::PointerId>(e.tfinger.fingerID) + 1u : editor::panel_router::kMousePointer;
      struct PressEnd { bool up; editor::panel_router::PointerId id; ~PressEnd() { if (up) gPanelRouter.endPress(id); } } pressEnd{e.type == SDL_EVENT_MOUSE_BUTTON_UP, ptrId};
      SDL_Event offEvt = e;   // movimento fora da tela: apaga o hover do painel sem clicar em nada
      if (offEvt.type == SDL_EVENT_MOUSE_MOTION) { offEvt.motion.x = offEvt.motion.y = -1.0e6f; }
      const auto gate = [&](ToolEngine::SpriteUi::UIHandle h, auto&& fn, auto&& onBlocked) -> bool {
        if (!pointerEvt) return fn(e);
        const editor::panel_router::Route r = gPanelRouter.route(h, ptrPhase, ptrX, ptrY, ptrId);
        if (r == editor::panel_router::Route::Deliver) {
          const bool used = fn(e);
          if (used && ptrPhase == editor::panel_router::Phase::Down) gPanelRouter.beginPress(h, ptrId);
          return used;
        }
        onBlocked();
        if (r == editor::panel_router::Route::HoverOff) (void)fn(offEvt);
        return false;
      };
      const auto gateSimple = [&](ToolEngine::SpriteUi::UIHandle h, auto&& fn) { return gate(h, fn, [] {}); };
      // Popup aberto: so o dono recebe; os outros painéis perdem o hover (ponto fora da tela).
      const auto hoverOffOthers = [&](ToolEngine::SpriteUi::UIHandle owner) {
        if (e.type != SDL_EVENT_MOUSE_MOTION) return;
        namespace pr2 = editor::panel_router;
        using DKi = editor::dock_host::Kind;
        if (owner != pr2::kHierarchyHandle && hierPanel) (void)hierPanel->handleEvent(offEvt);
        if (owner != pr2::kInspectorHandle && inspPanel) (void)inspPanel->handleEvent(offEvt);
        if (owner != pr2::kSettingsHandle && settingsPanel) (void)settingsPanel->handleEvent(offEvt);
        if (owner != pr2::kScenesHandle && scenesPanel) (void)scenesPanel->handleEvent(offEvt, true);
        if (owner != pr2::kAssetsHandle && assetsPanel) (void)assetsPanel->handleEvent(offEvt, true);
        if (owner != pr2::kCodingHandle && codingPanel) (void)codingPanel->handleEvent(offEvt);
        if (consolePanel) (void)consolePanel->handleEvent(offEvt, true);
        if (profPanel) (void)profPanel->handleEvent(offEvt, true);
        (void)sizeof(DKi);
      };
      const bool popupOnArrival = pointerEvt &&
          ((gModal && gModal->isOpen()) || (menuPanel && menuPanel->popupOpen()) ||
           (hierPanel && hierPanel->hasOpenMenu()) || inspPopupOpen || setPopupOpen);
      const auto trackPointer = [&](bool uiOwns) {   // true: a vista pode receber este evento de ponteiro
        const int btn = (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) ? e.button.button : 0;
        const editor::press_owner::Phase ph = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? editor::press_owner::Phase::Down
                                            : e.type == SDL_EVENT_MOUSE_BUTTON_UP ? editor::press_owner::Phase::Up
                                            : e.type == SDL_EVENT_MOUSE_WHEEL ? editor::press_owner::Phase::Wheel
                                                                              : editor::press_owner::Phase::Move;
        return gPressOwner.lowerMaySee(ph, btn, uiOwns);
      };
      // Popup modal (confirmar exclusao, nova cena, fechar engine) consome TUDO antes do menu/dock/paineis.
      if (gModal && gModal->isOpen() && gModal->handleEvent(e, window)) {
        if (e.type == SDL_EVENT_MOUSE_WHEEL) editor::frameInput().wheel -= e.wheel.y;
        if (isPointerEvent(e)) (void)trackPointer(true);
        hoverOffOthers(editor::panel_router::kModalHandle);
        ed.requestFrame();
        continue;
      }
      // Alt sobre a vista Scene e navegacao livre (fly), nao abre a barra de menus: nao entrega o Alt ao menu quando a vista esta sob o
      // ponteiro e nenhum menu suspenso esta aberto (com menu aberto, o Alt ainda o fecha). Evita o rastro de abrir um menu ao entrar no fly.
      const bool altForFly = (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) && (e.key.key == SDLK_LALT || e.key.key == SDLK_RALT)
                             && gScenePanel && gScenePanel->hovered() && menuPanel && !menuPanel->popupOpen();
      // Menu principal PRIMEIRO: qualquer clique/roda/tecla consumido pela barra ou por um menu suspenso aberto
      // (File, Edit, Window, Interface, Options) para aqui imediatamente — nunca vaza para o dock ou janelas abaixo.
      if (!altForFly && menuPanel && menuPanel->handleEvent(e)) {
        if (e.type == SDL_EVENT_MOUSE_WHEEL) editor::frameInput().wheel -= e.wheel.y;
        if (isPointerEvent(e)) (void)trackPointer(true);
        hoverOffOthers(editor::panel_router::kMenuBarHandle);
        ed.requestFrame();
        continue;
      }
      // Popup aberto (menu Create/contexto da Hierarchy, lista ou seletor de cor do Inspector/Settings): o dono captura o
      // ponteiro. Clique fora fecha o popup E e consumido: nao chega ao painel, a aba do dock nem a vista de baixo.
      {
        const bool hierMenuOpen = hierPanel && hierPanel->hasOpenMenu() && dockShown(editor::dock_host::Kind::Hierarchy, ed.showHierarchy);
        if (hierMenuOpen || (pointerEvt && (inspPopupOpen || setPopupOpen))) {
          namespace pr2 = editor::panel_router;
          const auto owner = hierMenuOpen ? pr2::kHierarchyHandle : inspPopupOpen ? pr2::kInspectorHandle : pr2::kSettingsHandle;
          const bool used = hierMenuOpen ? hierPanel->handleEvent(e) : inspPopupOpen ? inspPanel->handleEvent(e) : settingsPanel->handleEvent(e);
          if (owner == pr2::kInspectorHandle) gInspDirty = true;
          if (pointerEvt || used) {
            if (e.type == SDL_EVENT_MOUSE_WHEEL) editor::frameInput().wheel -= e.wheel.y;
            if (pointerEvt) (void)trackPointer(true);
            hoverOffOthers(owner);
            ed.requestFrame();
            continue;
          }
        }
      }
      // Docking em seguida: aba ou grip consumidos aqui nao chegam as janelas (o arraste e do host).
      const bool dockHandled = !playerMode && gDock && gDock->onEvent(e);
      [[maybe_unused]] const bool spriteUiHandled =
          spriteUiDiagnostics.handleEvent(e, ed.showSpriteUiDiagnostics);
      [[maybe_unused]] const bool profHandled = !dockHandled && profPanel && gateSimple(editor::dock_host::idOf(editor::dock_host::Kind::Profiler), [&](const SDL_Event& ev) { return profPanel->handleEvent(ev, dockShown(editor::dock_host::Kind::Profiler, ed.showProfiler)); });
      // Help, Test map, Input Map e Export: moldura padrao no dock. Q-208: mesma entrega unica dos outros paineis.
      using DockKind = editor::dock_host::Kind;
      const auto framedGate = [&](DockKind k, auto&& fn) { return !dockHandled && gateSimple(editor::dock_host::idOf(k), fn); };
      const bool helpHandled = helpPanel && framedGate(DockKind::Help, [&](const SDL_Event& ev) { return helpPanel->handleEvent(ev, window, editor::helpState().open); });   // janela Help SpriteUI
      editor::testmap::Action testMapAction = editor::testmap::Action::None;
      if (testMapPanel) (void)framedGate(DockKind::TestMap, [&](const SDL_Event& ev) {
        const auto a = testMapPanel->handleEvent(ev, editor::testMapState().open, editor::testMapState().side);
        if (&ev == &e) testMapAction = a;
        return a != editor::testmap::Action::None;
      });
      if (testMapAction == editor::testmap::Action::Generate) testMapGenerate = true;
      const bool inputHandled = inputPanel && framedGate(DockKind::InputMap, [&](const SDL_Event& ev) { return inputPanel->handleEvent(ev, ed); });   // Input Map (SpriteUI)
      editor::exportui::Action exportAction = editor::exportui::Action::None;
      if (exportPanel) (void)framedGate(DockKind::Export, [&](const SDL_Event& ev) {
        const auto a = exportPanel->handleEvent(ev, ed.showExport, ed.projSettings.exportPreset.platform);
        if (&ev == &e) exportAction = a;
        return a != editor::exportui::Action::None;
      });
      if (exportAction == editor::exportui::Action::Platform) ed.projSettings.save(ed.project);   // a escolha de plataforma vai para o projeto
      if (exportAction == editor::exportui::Action::Export) exportRequested = true;
      // Node: selecionar uma linha seleciona o objeto; "Exit isolation" limpa o isolamento.
      editor::nodeui::Result nodeResult{};
      if (nodePanel) (void)framedGate(DockKind::Node, [&](const SDL_Event& ev) {
        const auto r = nodePanel->handleEvent(ev, ed.showNode);
        if (&ev == &e) nodeResult = r;
        return r.kind != editor::nodeui::Result::Kind::None;
      });
      if (nodeResult.kind == editor::nodeui::Result::Kind::Select) { ed.selected = hierarchyEntity(nodeResult.key); ed.selectedUiElem = ed_::UiElemSel{}; }
      if (nodeResult.kind == editor::nodeui::Result::Kind::Exit) ed.isolatedRoot = tool::Entity{};
      if (nodeResult.kind != editor::nodeui::Result::Kind::None) ed.requestFrame();
      if (helpHandled || inputHandled || testMapAction != editor::testmap::Action::None || exportAction != editor::exportui::Action::None) ed.requestFrame();
      [[maybe_unused]] const bool consoleHandled = !dockHandled && consolePanel && gateSimple(editor::dock_host::idOf(editor::dock_host::Kind::Console), [&](const SDL_Event& ev) { return consolePanel->handleEvent(ev, dockShown(editor::dock_host::Kind::Console, ed.showConsole)); });
      [[maybe_unused]] const bool hierHandled = !dockHandled && hierPanel && dockShown(editor::dock_host::Kind::Hierarchy, ed.showHierarchy) && gateSimple(editor::panel_router::kHierarchyHandle, [&](const SDL_Event& ev) { return hierPanel->handleEvent(ev); });
      // Teclas com Ctrl, Alt ou Gui (atalhos) nunca vao ao campo de texto da janela: o painel consome toda tecla com o
      // campo em foco, e o atalho precisa chegar aos outros paineis. Texto digitado (TEXT_INPUT) passa
      // sempre: sem campo em foco, o painel devolve false e o evento segue.
      const bool shortcutKey = e.type == SDL_EVENT_KEY_DOWN && (e.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) != 0;
      // Editor info (janela flutuante): recebe teclado e ponteiro enquanto esta aberta e ativa o campo clicado.
      [[maybe_unused]] const bool eiHandled = !dockHandled && editorInfoPanel && ed.showEditorInfo && editorInfoPanel->handleEvent(e, true);
      // Narrative vem antes dos outros: um clique em outra janela solta o teclado dele (releaseKeyboard).
      bool narHandled = false;
      if (!dockHandled && narrativePanel && dockShown(editor::dock_host::Kind::Narrative, ed.showNarrative)) {
        narHandled = gate(pr::kNarrativeHandle, [&](const SDL_Event& ev) { return !shortcutKey && narrativePanel->handleEvent(ev); }, [&] { narrativePanel->releaseKeyboard(); });
      }
      // Janelas novas: o clique fora da moldura solta o teclado; dentro, a janela recebe e consome o evento sem vazar para tras.
      bool newPanelHandled = false;
      if (!dockHandled && shaderGraphPanel && dockShown(editor::dock_host::Kind::ShaderGraph, ed.showShaderGraph)) {
        if (gate(pr::kShaderGraphHandle, [&](const SDL_Event& ev) { return !shortcutKey && shaderGraphPanel->handleEvent(ev); }, [&] { shaderGraphPanel->releaseKeyboard(); })) newPanelHandled = true;
      }
      if (!dockHandled && !newPanelHandled && fluidPanel && dockShown(editor::dock_host::Kind::Fluid, ed.showFluid)) {
        if (gate(pr::kFluidHandle, [&](const SDL_Event& ev) { return !shortcutKey && fluidPanel->handleEvent(ev); }, [&] { fluidPanel->releaseKeyboard(); })) newPanelHandled = true;
      }
      if (!dockHandled && !newPanelHandled && sssPanel && dockShown(editor::dock_host::Kind::SssCurve, ed.showSssCurve)) {
        if (sssPanel->isLocal() && ed.scene.world().alive(sssLocalTarget)) {
          if (auto* sl = ed.scene.world().get<ed_::SssLocalComp>(sssLocalTarget)) sssPanel->rebindLocal(&sl->curve);
        }
        if (gate(pr::kSssCurveHandle, [&](const SDL_Event& ev) { return !shortcutKey && sssPanel->handleEvent(ev); }, [&] { sssPanel->releaseKeyboard(); })) { newPanelHandled = true; ed.requestFrame(); }
      }
      if (newPanelHandled) ed.requestFrame();
      const bool inspHandled = !dockHandled && !hierHandled && !newPanelHandled && inspPanel && dockShown(editor::dock_host::Kind::Inspector, ed.showInspector) && gateSimple(editor::panel_router::kInspectorHandle, [&](const SDL_Event& ev) { return inspPanel->handleEvent(ev); });
      if (inspHandled) gInspDirty = true;   // clique/tecla/roda no Inspector: valor pode ter mudado por ponteiro (sem epoca)
      if (inspHandled && !ed.selectedMaterialPath.empty() && !ed.scene.world().alive(ed.selected) &&
          (e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_KEY_DOWN)) {
        std::string err;
        if (editor::material_asset::save(ed.project.resolve(ed.selectedMaterialPath).string(), ed.selectedMaterialAsset, err)) {
          ed.materials.poll(ed.project.root.string());
        }
      }
      [[maybe_unused]] const bool setHandled = !dockHandled && !hierHandled && !newPanelHandled && !inspHandled && settingsPanel && dockShown(editor::dock_host::Kind::Settings, ed.showSettings) && gateSimple(editor::panel_router::kSettingsHandle, [&](const SDL_Event& ev) { return !shortcutKey && settingsPanel->handleEvent(ev); });
      [[maybe_unused]] const bool scrHandled = !dockHandled && !hierHandled && !newPanelHandled && gScriptPanel && gScriptPanel->handleEvent(e, ed);
      [[maybe_unused]] const bool codHandled = !dockHandled && !hierHandled && !newPanelHandled && codingPanel && dockShown(editor::dock_host::Kind::Coding, ed.showCoding) && gateSimple(editor::panel_router::kCodingHandle, [&](const SDL_Event& ev) { return codingPanel->handleEvent(ev); });
      [[maybe_unused]] const bool scnHandled = !dockHandled && !hierHandled && !newPanelHandled && scenesPanel && gateSimple(editor::panel_router::kScenesHandle, [&](const SDL_Event& ev) { return scenesPanel->handleEvent(ev, dockShown(editor::dock_host::Kind::Scenes, ed.showScenes)); });
      [[maybe_unused]] const bool asstHandled = !dockHandled && !hierHandled && !newPanelHandled && assetsPanel && gateSimple(editor::panel_router::kAssetsHandle, [&](const SDL_Event& ev) { return assetsPanel->handleEvent(ev, dockShown(editor::dock_host::Kind::Assets, ed.showAssets)); });
      const bool uiConsumedClick = hierHandled || inspHandled || setHandled || scrHandled || codHandled || scnHandled || asstHandled || consoleHandled || profHandled;
      if (e.type == SDL_EVENT_MOUSE_WHEEL && (dockHandled || newPanelHandled || narHandled || uiConsumedClick || helpHandled || inputHandled || eiHandled)) {
        editor::frameInput().wheel -= e.wheel.y;
      }
      // Regra unica: o clique e de quem o tomou (aba, grip, janela, lista, menu) do pressionar ao soltar; a vista de baixo nao o ve.
      const bool uiOwnsPointer = dockHandled || newPanelHandled || uiConsumedClick || narHandled || helpHandled || inputHandled || eiHandled ||
                                 testMapAction != editor::testmap::Action::None || exportAction != editor::exportui::Action::None ||
                                 nodeResult.kind != editor::nodeui::Result::Kind::None || popupOnArrival;
      const bool viewMaySee = pointerEvt ? trackPointer(uiOwnsPointer) : (!dockHandled && !newPanelHandled && !uiConsumedClick);
      // Q-206: o dono do clique (press owner) decide: pressionar/soltar/rolar que e da UI nao acorda as vistas.
      // Settings, Script e janelas novas (shader graph, fluido, sss) continuam acordando: mexem em dados que a vista mostra.
      if (clickOrWheel && !viewMaySee && !popupOnArrival && !setHandled && !scrHandled && !newPanelHandled) wake.pending = false;
      [[maybe_unused]] const bool sceneFrameHandled = viewMaySee && forwardViewEvent(e, dockShown(editor::dock_host::Kind::Scene, ed.showScene), dockShown(editor::dock_host::Kind::Game, ed.showGame));   // Scene e Jogo veem o evento; a moldura da Scene consome o clique

      if (ed.logKeys && (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP))
        tool::logInfo(std::string("[keys] ") + (e.type == SDL_EVENT_KEY_DOWN ? "down " : "up ") + SDL_GetKeyName(e.key.key) + (e.key.repeat ? " (repeat)" : "") + (SDL_TextInputActive(window) ? " [text field]" : ""));
      // Atalhos globais: so quando nenhum campo de texto esta digitando.
      if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && !SDL_TextInputActive(window)) {
        const bool ctrl = (e.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0, shift = (e.key.mod & SDL_KMOD_SHIFT) != 0;
        if (playerMode && e.key.key == SDLK_ESCAPE) quit = true;   // jogo exportado: Esc fecha
        if (!playerMode && ctrl && e.key.key == SDLK_S) ed.saveScene();
        if (ctrl && !shift && e.key.key == SDLK_Z) ed.undo();
        if (ctrl && (e.key.key == SDLK_Y || (shift && e.key.key == SDLK_Z))) ed.redo();
        if (e.key.key == SDLK_F1) editor::openHelp("start");   // ajuda geral (o topico por janela vem do "?" de cada moldura)
      }
      if (ed.logKeys && e.type == SDL_EVENT_TEXT_INPUT) tool::logInfo(std::string("[keys] text '") + (e.text.text ? e.text.text : "") + "'");
      if (e.type == SDL_EVENT_MOUSE_MOTION && ed.freeFly) { ed.mouseDX += e.motion.xrel; ed.mouseDY += e.motion.yrel; } // navegacao livre: mouse capturado
      if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && e.window.windowID == SDL_GetWindowID(window))) {
        if (!headless && maxFrames <= 0 && !playerMode && gModal) {
          gModal->openConfirm("Fechar a ToolEngine?", "Deseja realmente sair do editor?", "Sair", "Cancelar",
                              [&quit] { quit = true; }, true);
          ed.requestFrame();
        } else {
          quit = true;
        }
      }
      if (e.type == SDL_EVENT_DROP_FILE && e.drop.data) {   // arrastar arquivos do sistema para a janela
        if (gSpritePanel && gSpritePanel->containsPoint(e.drop.x, e.drop.y)) ed.spriteAssignImport = true;   // solto no Sprite Editor: vira a imagem do sprite
        editor::queueImport(e.drop.data);
      }
    }
    {   // troca de selecao (Hierarchy, Scene, console) pede o contorno: acorda as vistas
      static tool::Entity lastSel{};
      if (!(lastSel == ed.selected)) { lastSel = ed.selected; ++nEvents; }
    }
    ed.idleFrames = nEvents > 0 ? 0 : ed.idleFrames + 1;
    zone.restart(editor::Zone::Update);
    ed.time = static_cast<double>(frameStart - t0) * 1e-9;   // inicio do quadro, em ns: em ms inteiros a animacao oscilava ate 1 ms por quadro
    ed.scene.setClock(ed.time);
    ed.scene.collectPool(ed.time);
    ed.uiTyping = SDL_TextInputActive(window);
    if (!ed.playing) ed.tickProgressiveTests();
    { tool::CpuPassScope cs(ed.gpuDev.get(), "upd:console"); editor::consoleTick(ed); }   // fila do console: orbit, bench, export, canal externo e comandos do painel
    if (!consoleScript.empty() && editor::consoleScriptDone(ed)) quit = true;   // --console-script: acabou o roteiro
    { tool::CpuPassScope cs(ed.gpuDev.get(), "upd:play tick"); ed.tick(benchDt > 0.0 ? benchDt : frameClock.dt()); }
    ed.beginRenderStatsFrame();
    if (!ed.paused) {
      tool::CpuPassScope cs(ed.gpuDev.get(), "upd:particles"); 
      ed.updateFx(static_cast<float>(benchDt > 0.0 ? benchDt : frameClock.dt()));   // particulas v2 (no bench, passo fixo = reproduzivel)
    }
    { tool::CpuPassScope cs(ed.gpuDev.get(), "upd:imports"); editor::processImports(ed); tickNtbc(ed); }
    {
      std::string nextProj;
      { std::lock_guard<std::mutex> lk(gOpenProjectMutex); if (!gPendingOpenProject.empty()) nextProj.swap(gPendingOpenProject); }
      if (!nextProj.empty()) switchProject(ed, nextProj);
    }
    { // navegacao livre (Alt): o mouse fica preso na janela (modo relativo) e a UI ignora o mouse ate sair
      if (ed.flyChanged) {
        ed.flyChanged = false; ed.mouseDX = ed.mouseDY = 0.f;
        SDL_SetWindowRelativeMouseMode(window, ed.freeFly);
      }
    }
    zone.stop();
    const auto panelsStart = editor::FrameProfiler::Clock::now();

    editor::FrameInput& frameIn = editor::frameInput();
    frameIn.refresh();
    frameIn.typing = SDL_TextInputActive(window);
    frameIn.dt = std::min(0.1f, static_cast<float>(frameClock.dt()));
    if (headless) editor::uianim::setEnabled(false);   // capturas e testes: valores instantaneos e reproduziveis
    editor::uianim::anim().beginFrame(frameIn.dt);
    if (frame < 3) editor::palette::fade().init = false;   // paleta lida das configuracoes na partida: sem fade inicial
    const bool themeFading = editor::palette::tickFade(frameIn.dt);
    const bool mouseHeld = frameIn.held[0];
    const bool deleteHeld = SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_DELETE] != 0;
    ed.undoTick(mouseHeld || deleteHeld || ed.freeFly); // fim de interacao = novo passo do historico
    beginViewsFrame();
    const int gameViews = static_cast<int>(std::clamp<std::size_t>(ed.principalCameras().size(), 1, 2));   // Game dividido: uma vista por camera
    ed.active3dViews = playerMode ? gameViews : -1;
    if (playerMode) {
      drawGameWindow(ed, renderer, true);
    } else {
      const float barH = editor::ui_style::barHeight();   // barras de menu e de status (SpriteUI)
      const float menuH = menuSpriteOn ? barH : 0.f;
      const float statusH = statusSpriteOn ? barH : 0.f;
      if (gDock) {   // area do dock: entre a barra de menu e a de status
        int dockW = 0, dockH = 0;
        SDL_GetWindowSize(window, &dockW, &dockH);
        if (ed.resetLayout) gDock->resetDefault();   // Janela > Restaurar layout
        if (gDockSaveRequested) {
          gDockSaveRequested = false;
          tool::logInfo(gDock->save(kDockLayoutFile) ? std::string("Layout das janelas salvo") : std::string("Nao foi possivel salvar o layout"));
        }
        editor::window_frame::setFloatArea({0.f, menuH, static_cast<float>(dockW), static_cast<float>(dockH) - menuH - statusH});   // janela solta: dentro do dock
        gDock->beginFrame({{0.f, menuH}, {static_cast<float>(dockW), static_cast<float>(dockH) - menuH - statusH}}, dockW, dockH);
        gInspectorBody = framedBody(inspPanel ? &inspPanel->chrome() : nullptr, dockShown(editor::dock_host::Kind::Inspector, ed.showInspector), dockW, dockH, 340.f, 520.f);
        gSettingsBody = framedBody(settingsPanel ? &settingsPanel->chrome() : nullptr, dockShown(editor::dock_host::Kind::Settings, ed.showSettings), dockW, dockH, 460.f, 480.f);
        gCodingBody = framedBody(codingPanel ? &codingPanel->chrome() : nullptr, dockShown(editor::dock_host::Kind::Coding, ed.showCoding), dockW, dockH, 640.f, 420.f);
        // Geometria dos corpos SpriteUI (Inspector e Settings): corpo vazio (h <= 0) = janela escondida ou minimizada.
        gInspectorOrigin = gInspectorBody;
        gInspectorVisible = gInspectorBody;
        gInspectorFrame = gInspectorBody.h > 0.f;
        if (inspPanel && gInspectorFrame) {
          auto hooks = inspectorHooks(ed);
          hooks.editLocalSss = [&] {
            if (!sssPanel || !ed.scene.world().alive(ed.selected)) return;
            auto* sl = ed.scene.world().get<ed_::SssLocalComp>(ed.selected);
            if (!sl) {
              ed_::SssLocalComp init;
              init.curve = ed.sssCurve;
              init.curve.enabled = true;
              ed.scene.world().add<ed_::SssLocalComp>(ed.selected, init);
              sl = ed.scene.world().get<ed_::SssLocalComp>(ed.selected);
            }
            const auto* nm = ed.scene.world().get<ed_::Name>(ed.selected);
            sssLocalTarget = ed.selected;
            sssPanel->editLocal(&sl->curve, (nm && nm->text[0] != '\0') ? std::string(nm->text) : std::string("Object"));
            ed.showSssCurve = true;
            ed.requestFrame();
          };
          // Q-210a: contexto + controles so quando a assinatura muda ou um evento mexeu no Inspector. TOOL_INSPECTOR_CACHE=0 desliga.
          static editor::inspector_cache::RebuildGate inspGate;
          static const bool cacheOn = [] { const char* v = std::getenv("TOOL_INSPECTOR_CACHE"); return !(v && v[0] == '0'); }();
          const bool cacheable = cacheOn && !ed.playing && ed.scene.world().alive(ed.selected) && !ed.isEntityManager(ed.selected);
          const std::uint64_t sig = cacheable ? inspectorSignature(ed, gInspectorBody.w, inspPanel->scrollY()) : 0ull;
          const bool force = gInspDirty || inspPanel->popupOpen() || inspPanel->labelsChanged() || gPanelRouter.pressOwner(editor::panel_router::kMousePointer) == editor::panel_router::kInspectorHandle;
          if (!cacheable || inspGate.needsRebuild(sig, force)) {
            tool::CpuPassScope prepCpu(ed.gpuDev.get(), "ui:InspPrepare");
            inspPanel->prepare(inspectorContext(ed), std::move(hooks), gInspectorBody.w);   // monta os controles do quadro
            // Assinatura depois de montar: o proprio contexto sobe as epocas (get mutavel), e e isso que vira a referencia.
            if (cacheable) inspGate.built(inspectorSignature(ed, gInspectorBody.w, inspPanel->scrollY()));
            else inspGate.invalidate();
          }
          gInspDirty = false;
        }
        gSettingsRect = gSettingsBody;
        gSettingsFrame = gSettingsBody.h > 0.f;
      }
      ed.resetLayout = false;
      // Visibilidade fixada uma vez: a contagem decide o zero-copy e tem de bater com o que e desenhado logo abaixo.
      const bool sceneVis = dockShown(editor::dock_host::Kind::Scene, ed.showScene);
      const bool gameVis = dockShown(editor::dock_host::Kind::Game, ed.showGame);
      const bool meshVis = dockShown(editor::dock_host::Kind::MeshEditor, ed.showEditMesh);
      // Aquecimento da Game: com ela escondida atras de outra aba, desenha alguns quadros dela logo depois de abrir a cena. Os alvos, as
      // malhas da grade e o primeiro uso de cada pipeline no driver (~180 ms somados) saem do caminho antes do Play.
      static unsigned warmScene = ~0u;
      static int warmApi = -1, warmWait = 0, warmLeft = 0;
      if (warmScene != ed.sceneLoads || warmApi != ed.apiActive) { warmScene = ed.sceneLoads; warmApi = ed.apiActive; warmWait = 6; warmLeft = 3; }   // Q-164: cedo, antes do 1o uso real (era 20)
      bool warmGame = false;
      if (gameVis || ed.playing || ed.apiActive == 0 || !ed.showGame || !gDock || bench || headless) warmLeft = gameVis ? 0 : warmLeft;
      else if (warmLeft > 0) {
        ed.requestFrame();   // ocioso, o laco dormiria antes de terminar
        if (warmWait > 0) --warmWait;
        else { --warmLeft; warmGame = true; }
      }
      // Com a Game aquecendo, a contagem inclui as vistas dela: cada vista fica com a propria copia e a Scene nao perde a imagem.
      ed.active3dViews = (sceneVis ? 1 : 0) + (gameVis || warmGame ? gameViews : 0) + (meshVis ? 1 : 0);
      // Politica de resolucao so conta Scene+Game visiveis (o aquecimento nao entra: nao muda o tamanho da Scene).
      ed.viewPolicyViews = (sceneVis ? 1 : 0) + (gameVis ? gameViews : 0);
      const bool benchNeedPixels = bench && (editor::devFlags().benchImgHash || !editor::devFlags().benchImgDump.empty());
      ed.needViewPixels = benchNeedPixels;
      ed.skipGpuReadback = bench && !benchNeedPixels;
      if (sceneVis) drawSceneWindow(ed, renderer);
      if (gameVis) drawGameWindow(ed, renderer, false);
      else if (warmGame && gGamePanel) {
        gGamePanel->setDock(gDock->model().contentRect(editor::dock_host::idOf(editor::dock_host::Kind::Game)));   // mesmo tamanho de quando a aba abrir
        drawGameWindow(ed, renderer, false);
        gGameFrame = false;   // so a imagem 3D: o painel segue escondido
      }
      if (meshVis) drawMeshWindow(ed, renderer);
      if (dockShown(editor::dock_host::Kind::SpriteEditor, ed.showSpriteEditor)) drawSpriteWindow(ed, renderer);
    }
    if (bench && benchRenderW > 0) {   // sem paineis ninguem pede a imagem: o benchmark renderiza uma vista Game por quadro
      const int benchFrameIdx = benchRenderFrame++;
      if (editor::devFlags().benchMoveOne) {   // um objeto anda a cada quadro: a cena muda, o resto fica parado
        static tool::Entity mover{};
        if (!ed.scene.world().alive(mover)) ed.scene.world().eachRead<ed_::MeshRenderer, ed_::Transform>([&](tool::Entity e, const ed_::MeshRenderer&, const ed_::Transform&) { if (!ed.scene.world().alive(mover)) mover = e; });
        if (ed_::Transform* mt = ed.scene.world().get<ed_::Transform>(mover)) mt->pos[1] = 0.5f * static_cast<float>(benchFrameIdx % 7);
      }
      tool::Camera bc{};
      tool::PostFx benchFx = ed.sceneInfo.render.post;
      std::uint64_t benchLayerMask = ~0ull;
      if (benchScene) {
        const auto pcams = ed.principalCameras();
        if (!pcams.empty()) {
          bc = ed.cameraFor(pcams[0]);
          if (const auto* cc = ed.scene.world().get<ed_::CameraComp>(pcams[0])) {
            benchLayerMask = cc->layerMask;
            benchFx = tool::combinePostFx(ed.sceneInfo.render.post, cc->post);
          }
        } else {
          bc = ed.sceneCamera();
        }
        if (benchOrbit) {
          const float dx = bc.eye.x - bc.target.x;
          const float dz = bc.eye.z - bc.target.z;
          const float ang = static_cast<float>(benchFrameIdx) * 0.5f * 3.14159265f / 180.f;
          const float c = std::cos(ang), s = std::sin(ang);
          bc.eye.x = bc.target.x + dx * c - dz * s;
          bc.eye.z = bc.target.z + dx * s + dz * c;
        }
      } else {
        bc = editor::benchCamera(benchCamK, benchFrameIdx, benchOrbit);
      }
      int bw = benchRenderW, bh = benchRenderH;
      if (benchResizeN > 0) { const int k = (benchRenderFrame - 1) % benchResizeN; bw = std::max(32, benchRenderW - k * 3); bh = std::max(18, benchRenderH - k * 2); }
      // FSR no benchmark: sem paineis o renderView recebia o tamanho final e nunca ampliava (a escala de render e o FSR eram ignorados).
      // Com FSR ligado renderiza na escala efetiva e amplia para bw x bh, como as vistas Scene/Game fazem.
      const float benchScale = ed.renderScaleNow();
      const bool benchFsr = ed.fsr1Usable() && benchScale < 1.f;
      const int brw = benchFsr ? std::max(64, static_cast<int>(static_cast<float>(bw) * benchScale)) : bw, brh = benchFsr ? std::max(36, static_cast<int>(static_cast<float>(bh) * benchScale)) : bh;
      ed.fsrOutW = benchFsr ? bw : 0; ed.fsrOutH = benchFsr ? bh : 0;
      const tool::u8* gameImg = ed.renderView(bc, brw, brh, false, editor::Zone::GameRender, &benchFx, 0, benchLayerMask);
      ed.fsrOutW = ed.fsrOutH = 0;
      // TOOL_BENCH_SYNC=1: espera a GPU acabar o quadro (leitura sincrona de um buffer pequeno) para o tempo incluir a GPU, nao so a CPU.
      const bool benchSyncGpu = editor::devFlags().benchSync;
      if (benchSyncGpu && ed.apiActive != 0) ed.gpu.benchSync();
      // TOOL_BENCH_IMGHASH=1: hash FNV-1a de cada imagem (Game e, com TOOL_BENCH_SCENEVIEW=1, tambem Scene com camera diferente)
      // acumulado nos quadros medidos, para provar "mesma imagem" entre variantes. Fora da medicao de tempo normal.
      const bool imgHash = editor::devFlags().benchImgHash, sceneToo = editor::devFlags().benchSceneView;
      // (a ordem importa: imgDump e dumpPpm vem logo abaixo, antes do uso)
      // TOOL_BENCH_IMGDUMP=<prefixo>: grava o ULTIMO quadro medido (Game e Scene) em <prefixo>_game.ppm / _scene.ppm para comparar pixels (cmp).
      const std::string imgDumpPrefix = editor::devFlags().benchImgDump;   // vazio = sem gravacao
      const char* imgDump = imgDumpPrefix.empty() ? nullptr : imgDumpPrefix.c_str();
      auto dumpPpm = [&](const std::string& path, const tool::u8* img) {
        if (FILE* f = std::fopen(path.c_str(), "wb")) {
          std::fprintf(f, "P6\n%d %d\n255\n", bw, bh);
          for (int y = 0; y < bh; ++y) for (int x = 0; x < bw; ++x) std::fwrite(img + (static_cast<std::size_t>(y) * bw + x) * 4, 1, 3, f);
          std::fclose(f);
        }
      };
      const bool lastMeasured = benchArmed && benchMs.size() + 1 == static_cast<std::size_t>(benchFrames);
      const bool prevMeasured = benchArmed && benchMs.size() + 2 == static_cast<std::size_t>(benchFrames);   // penultimo quadro (diagnostico)
      if (imgDump && prevMeasured && gameImg) dumpPpm(std::string(imgDump) + "_gameprev.ppm", gameImg);
      if (imgDump && lastMeasured && gameImg) dumpPpm(std::string(imgDump) + "_game.ppm", gameImg);
      if (imgHash || imgDump) {
        auto fnv = [](std::uint64_t h, const tool::u8* p, std::size_t n) { for (std::size_t k = 0; k < n; ++k) { h ^= p[k]; h *= 1099511628211ull; } return h; };
        if (gameImg && benchArmed) benchImgHashGame = fnv(benchImgHashGame, gameImg, static_cast<std::size_t>(bw) * static_cast<std::size_t>(bh) * 4);
        if (sceneToo) {
          tool::Camera sc = bc; sc.eye = {sc.eye.x * 0.7f + 5.f, sc.eye.y * 0.9f, sc.eye.z * 0.7f}; sc.farZ = bc.farZ;
          const tool::u8* sceneImg = ed.renderView(sc, bw, bh, false, editor::Zone::SceneRender, nullptr);
          if (imgDump && prevMeasured && sceneImg) dumpPpm(std::string(imgDump) + "_sceneprev.ppm", sceneImg);
          if (imgDump && lastMeasured && sceneImg) dumpPpm(std::string(imgDump) + "_scene.ppm", sceneImg);
          if (sceneImg && benchArmed) benchImgHashScene = fnv(benchImgHashScene, sceneImg, static_cast<std::size_t>(bw) * static_cast<std::size_t>(bh) * 4);
        }
      }
    }
    { // "Panels" = tempo dos paineis SEM as renderizacoes 3D (essas ja foram contadas nas suas proprias zonas)
      const float total = std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - panelsStart).count();
      const float inner = ed.prof.cur[static_cast<int>(editor::Zone::SceneRender)] + ed.prof.cur[static_cast<int>(editor::Zone::GameRender)] + ed.prof.cur[static_cast<int>(editor::Zone::PostFx)] + ed.prof.cur[static_cast<int>(editor::Zone::Sky)];
      ed.prof.add(editor::Zone::Hierarchy, std::max(0.f, total - inner));
    }
    if (themeFading || editor::palette::fade().t < 1.f || editor::uianim::anim().busy()) ed.requestFrame();   // anima so enquanto algo se move; assentou = volta a dormir
    zone.restart(editor::Zone::Ui);
    // Slider de texto da Hierarchy mudou: guarda a escala no Editor e marca para gravar ao soltar o mouse.
    if (hierPanel && hierPanel->textScale() != ed.hierarchyTextScale) { ed.hierarchyTextScale = hierPanel->textScale(); ed.settingsDirty = true; }
    if (codingPanel) {   // tamanhos do Coding (slider da lista e do codigo): mesma regra
      if (codingPanel->fontSize() != ed.codeFontSize) { ed.codeFontSize = codingPanel->fontSize(); ed.settingsDirty = true; }
      if (codingPanel->listFontSize() != ed.listFontSize) { ed.listFontSize = codingPanel->listFontSize(); ed.settingsDirty = true; }
    }
    const double nowSec = static_cast<double>(SDL_GetTicksNS()) * 1e-9;
    const bool settingsNeedSave = ed.themeDirty || ed.langDirty || ed.settingsDirty;
    if (!headless && !playerMode && settingsNeedSave) {
      if (mouseHeld || settingsSaveAt <= 0.0) settingsSaveAt = nowSec + 0.5;
      if (!mouseHeld && nowSec >= settingsSaveAt) {
        saveSettings(ed);
        ed.themeDirty = ed.langDirty = ed.settingsDirty = false;
        settingsSaveAt = 0.0;
      }
    } else {
      settingsSaveAt = 0.0;
    }

    if (uiGpu) {   // UI no Diligent: comeca a gravar o quadro (o fundo e limpo no flush, junto com o desenho)
      int pw = 0, ph = 0, lw = 0, lh = 0;
      SDL_GetWindowSizeInPixels(window, &pw, &ph);
      SDL_GetWindowSize(window, &lw, &lh);
      uiGpu->beginFrame(pw, ph, lw, lh);
    } else {
      const auto bg = editor::palette::active().panel; SDL_SetRenderDrawColor(renderer, static_cast<Uint8>(bg.r * 255), static_cast<Uint8>(bg.g * 255), static_cast<Uint8>(bg.b * 255), 255);
      SDL_RenderClear(renderer);
    }
    // Duas passadas com Z-order estrito:
    //   Pass 0: janelas acopladas (docked) + barras de abas do dock (overlayDockedTabs).
    //   Pass 1: janelas flutuantes (SEMPRE acima de todas as janelas e abas acopladas).
    //   Por ultimo (fora do loop): barra de status, barra de menus + dropdowns, guias de arraste e tooltips.
    for (int pass = 0; pass < 2; ++pass) {
    const bool floatPass = pass == 1;
    auto onPass = [&](editor::dock_host::Kind k) { return (gDock && gDock->floating(editor::dock_host::idOf(k))) == floatPass; };
    { tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:views");   // tempo de CPU por painel: aparece em "passes" do perf.bench
    drawViewPanelsPass(ed, renderer, playerMode ? !floatPass : onPass(editor::dock_host::Kind::Game),
                       !playerMode && onPass(editor::dock_host::Kind::Scene)); }
    drawMeshPass(ed, renderer, onPass(editor::dock_host::Kind::MeshEditor));
    drawSpritePass(ed, renderer, onPass(editor::dock_host::Kind::SpriteEditor));
    if (profPanel && onPass(editor::dock_host::Kind::Profiler)) {   // Profiler: moldura SpriteUI com o botao Exportar
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Profiler");
      if (profPanel->consumeExportRequest()) profPanel->beginExport(nowSec);
      const bool profilerVisible = dockShown(editor::dock_host::Kind::Profiler, ed.showProfiler);
      if (profilerVisible || profPanel->exporting()) {
        if (profPanel->due(nowSec)) profPanel->refresh(nowSec, ed.prof, fillProfilerExtras(ed));   // so 4 vezes por segundo
        profPanel->tickExport(nowSec);
      }
      if (profilerVisible && !profPanel->draw(renderer, window)) {
        tool::logError(std::string("Profiler SpriteUI render failed: ") + SDL_GetError());
        ed.showProfiler = false;
      }
      if (profPanel->consumeClose()) ed.showProfiler = false;   // X da moldura
      if (profPanel->consumeHelp()) editor::openHelp("profiler");   // ? da moldura
    }
    if (hierPanel && onPass(editor::dock_host::Kind::Hierarchy)) {   // Hierarchy: janela SpriteUI com moldura propria
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Hierarchy");
      const bool shown = dockShown(editor::dock_host::Kind::Hierarchy, ed.showHierarchy);
      editor::hierarchy_panel::Requests requests;
      editor::hierarchy_panel::Source source = shown ? hierarchySource(ed) : editor::hierarchy_panel::Source{};
      if (!hierPanel->draw(renderer, window, shown, std::move(source), requests)) {   // move: a lista pode ter milhares de linhas
        tool::logError(std::string("Hierarchy SpriteUI render failed: ") + SDL_GetError());
        hierPanel.reset();
      }
      if (hierPanel && hierPanel->consumeClose()) ed.showHierarchy = false;   // X da moldura
      if (hierPanel && hierPanel->consumeHelp()) editor::openHelp("hierarchy");   // ? da moldura
      applyHierarchyRequests(ed, requests);
    }
    {
      std::string cppMsg;
      const int cr = ed.scriptHost.pollBackgroundBuild(&cppMsg);
      if (cr == 1) {
        ed.statusLine = cppMsg; tool::logInfo(cppMsg);
        if (ed.playing) ed.startScripts();   // hot-reload imediato durante o Play!
      } else if (cr < 0) {
        ed.statusLine = cppMsg; tool::logError(cppMsg);
      }
    }
    if (ed.apiActive != 0) {
      std::string shMsg;
      const int sr = ed.gpu.pollPbrHotReload(&shMsg);
      if (sr == 1) { ed.statusLine = shMsg; tool::logInfo(shMsg); }
      else if (sr < 0) { ed.statusLine = shMsg; tool::logError(shMsg); }
    }
    if (codingPanel && onPass(editor::dock_host::Kind::Coding)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Coding");
      const bool codingVisible = dockShown(editor::dock_host::Kind::Coding, ed.showCoding);
      if (codingVisible) {
        if (!codingPanel->chrome().draw(renderer, T("Coding"))) tool::logError(std::string("Coding frame render failed: ") + SDL_GetError());
        if (codingPanel->chrome().consumeClose()) ed.showCoding = false;
        if (codingPanel->chrome().consumeHelp()) editor::openHelp("script");
        if (!codingPanel->drawBody(renderer, gCodingBody, ed.project.root)) {
          tool::logError(std::string("Coding render failed: ") + SDL_GetError());
        }
      } else if (codingPanel->chrome().visible()) {
        codingPanel->chrome().hide();
      }
    }
    if (assetsPanel && onPass(editor::dock_host::Kind::Assets) && dockShown(editor::dock_host::Kind::Assets, ed.showAssets)) {   // Assets: janela SpriteUI flutuante (lista, grade, acoes e texto)
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Assets");
      syncAssetsPanel(ed, *assetsPanel);
      {   // Miniaturas de material: orcamento por quadro e provedor que o painel consulta ao desenhar cada item
        auto& thumbs = materialThumbs();
        thumbs.beginFrame(static_cast<double>(SDL_GetTicks()) / 1000.0);
        const std::string projDir = ed.project.root.string();
        assetsPanel->view().setThumbProvider([&](const editor::assets_model::Item& it, float uv[4]) {
          if (it.kind == editor::AssetKind::Image) {   // Q-210c: imagem do disco, mesmo atlas e mesmo LRU
            const int islot = thumbs.getImage((ed.project.root / it.rel).string(), [&](int s, const std::uint8_t* px) {
              uiRenderer.uploadMaterialThumb(renderer, s, px);
            });
            if (islot < 0) return false;   // na fila do orcamento ou nao decodifica: icone generico (placeholder)
            editor::material_preview::slotUv(islot, uv);
            return true;
          }
          if (it.kind != editor::AssetKind::Text || it.rel.rfind("Materials/", 0) != 0) return false;   // so .json de Materials/
          const int slot = thumbs.get((ed.project.root / it.rel).string(), projDir, [&](int s, const std::uint8_t* px) {
            uiRenderer.uploadMaterialThumb(renderer, s, px);
          });
          if (slot < 0) return false;   // ainda nao gerada (orcamento do quadro) ou arquivo invalido: icone generico
          editor::material_preview::slotUv(slot, uv);
          return true;
        });
      }
      std::vector<editor::assetsui::View::Action> assetsActs;
      int winW = 0, winH = 0;
      SDL_GetWindowSize(window, &winW, &winH);
      if (!assetsPanel->draw(renderer, static_cast<float>(winW), static_cast<float>(winH), assetsActs)) {
        tool::logError(std::string("Assets SpriteUI render failed: ") + SDL_GetError());
        assetsPanel.reset();
        ed.showAssets = false;
      } else {
        applyAssetsActions(ed, *assetsPanel, assetsActs);
        if (materialThumbs().imagesPending()) ed.requestFrame();   // miniaturas de imagem na fila: continua no quadro seguinte
        if (!assetsActs.empty()) ed.requestFrame();   // garante repintura imediata ao clicar em Voltar / abrir pasta
        if (assetsPanel && tipLayer) {
          // Dicas do Assets: mesmo Tooltip global; so recebe o balao quem esta sob o ponteiro e nao coberto por outra janela.
          float amx = 0.f, amy = 0.f;
          SDL_GetMouseState(&amx, &amy);
          if (gPanelRouter.mayReceive(editor::panel_router::kAssetsHandle, amx, amy))
            for (const auto& t : assetsPanel->view().tips()) tipLayer->tip.target(t.x, t.y, t.w, t.h, t.text.c_str());
          // Idle rendering: enquanto o balao nao apareceu, pede quadros para contar o tempo parado.
          const auto ar = assetsPanel->rect();
          if (tipLayer->tip.stillSeconds() < editor::tooltip::kDelay && amx >= ar.position.x && amy >= ar.position.y &&
              amx < ar.position.x + ar.size.x && amy < ar.position.y + ar.size.y) ed.requestFrame();
        }
      }
    }
    if (scenesPanel && onPass(editor::dock_host::Kind::Scenes) && dockShown(editor::dock_host::Kind::Scenes, ed.showScenes)) {   // Scenes: janela SpriteUI flutuante
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Scenes");
      syncScenesPanel(ed, *scenesPanel);
      std::vector<editor::scenesui::View::Action> scenesActs;
      int winW = 0, winH = 0;
      SDL_GetWindowSize(window, &winW, &winH);
      if (!scenesPanel->draw(renderer, static_cast<float>(winW), static_cast<float>(winH), scenesActs)) {
        tool::logError(std::string("Scenes SpriteUI render failed: ") + SDL_GetError());
        scenesPanel.reset();
        gScenesPanel = nullptr;
        ed.showScenes = false;
      } else {
        applyScenesActions(ed, *scenesPanel, scenesActs);
        if (scenesPanel->needsFrame() || !scenesActs.empty()) ed.requestFrame();   // clique muda o modelo apos o desenho: mostra o resultado
      }
    }
    if (narrativePanel && onPass(editor::dock_host::Kind::Narrative)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Narrative");
      const bool shown = dockShown(editor::dock_host::Kind::Narrative, ed.showNarrative);
      if (shown) {
        int nw = 0, nh = 0;
        SDL_GetWindowSize(window, &nw, &nh);
        if (!narrativePanel->draw(renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Narrative render failed: ") + SDL_GetError());
        if (narrativePanel->chrome().consumeClose()) ed.showNarrative = false;
        if (narrativePanel->chrome().consumeHelp()) editor::openHelp("narrative");
      } else if (narrativePanel->chrome().visible()) {
        narrativePanel->chrome().hide();
      }
    }
    if (shaderGraphPanel && onPass(editor::dock_host::Kind::ShaderGraph)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:ShaderGraph");
      const bool shown = dockShown(editor::dock_host::Kind::ShaderGraph, ed.showShaderGraph);
      if (shown) {
        int nw = 0, nh = 0;
        SDL_GetWindowSize(window, &nw, &nh);
        shaderGraphPanel->setBaseDir(ed.project.root.string());
        if (!shaderGraphPanel->draw(renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Shader Graph render failed: ") + SDL_GetError());
        if (shaderGraphPanel->chrome().consumeClose()) ed.showShaderGraph = false;
        if (shaderGraphPanel->chrome().consumeHelp()) editor::openHelp("shadergraph");
      } else if (shaderGraphPanel->chrome().visible()) {
        shaderGraphPanel->chrome().hide();
      }
    }
    if (fluidPanel && onPass(editor::dock_host::Kind::Fluid)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Fluid");
      const bool shown = dockShown(editor::dock_host::Kind::Fluid, ed.showFluid);
      static Uint64 fluidLast = SDL_GetTicksNS();
      const Uint64 fluidNow = SDL_GetTicksNS();
      if (shown) {
        fluidPanel->tick(static_cast<float>(std::min<double>(0.05, static_cast<double>(fluidNow - fluidLast) * 1e-9)));
        if (fluidPanel->running()) ed.requestFrame();
        int nw = 0, nh = 0;
        SDL_GetWindowSize(window, &nw, &nh);
        if (!fluidPanel->draw(renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Fluid render failed: ") + SDL_GetError());
        if (fluidPanel->chrome().consumeClose()) ed.showFluid = false;
        if (fluidPanel->chrome().consumeHelp()) editor::openHelp("fluid");
      } else if (fluidPanel->chrome().visible()) {
        fluidPanel->chrome().hide();
      }
      fluidLast = fluidNow;
    }
    if (sssPanel && onPass(editor::dock_host::Kind::SssCurve)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:SssCurve");
      if (sssPanel->isLocal() && !ed.scene.world().alive(sssLocalTarget)) {
        sssPanel->editWorld();
        sssLocalTarget = tool::Entity{};
      }
      const bool shown = dockShown(editor::dock_host::Kind::SssCurve, ed.showSssCurve);
      if (shown) {
        int nw = 0, nh = 0;
        SDL_GetWindowSize(window, &nw, &nh);
        if (!sssPanel->draw(renderer, static_cast<float>(nw), static_cast<float>(nh), true)) tool::logError(std::string("Subsurface render failed: ") + SDL_GetError());
        if (sssPanel->chrome().consumeClose()) ed.showSssCurve = false;
        if (sssPanel->chrome().consumeHelp()) editor::openHelp("sss");
      } else if (sssPanel->chrome().visible()) {
        sssPanel->chrome().hide();
      }
    }
    if (helpPanel && onPass(editor::dock_host::Kind::Help)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Help");
      editor::HelpState& help = editor::helpState();
      if (!help.pending.empty()) {
        helpPanel->openTopic(help.pending);
        help.pending.clear();
      }
      const bool shown = dockShown(editor::dock_host::Kind::Help, help.open);
      if (shown) {
        if (!helpPanel->draw(renderer, window, true, editor::helpLanguage())) {
          tool::logError(std::string("Help SpriteUI render failed: ") + SDL_GetError());
          helpPanel.reset();
        } else {
          if (helpPanel->chrome().consumeClose()) help.open = false;
          if (helpPanel->chrome().consumeHelp()) helpPanel->openTopic("start");   // a propria Help: o "?" volta ao topico geral
        }
      } else if (helpPanel->chrome().visible()) {
        helpPanel->chrome().hide();
      }
    }
    if (testMapPanel && onPass(editor::dock_host::Kind::TestMap)) {   // suspenso quando oculto/aba inativa
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:TestMap");
      editor::TestMapState& testMap = editor::testMapState();
      const bool shown = dockShown(editor::dock_host::Kind::TestMap, testMap.open);
      if (shown) {
        if (!testMapPanel->draw(renderer, window, true, testMap.side, editor::I18n::get().code())) {
          tool::logError(std::string("Test map SpriteUI render failed: ") + SDL_GetError());
          testMapPanel.reset();
        } else {
          if (testMapPanel->chrome().consumeClose()) testMap.open = false;
          if (testMapPanel->chrome().consumeHelp()) editor::openHelp("start");
        }
      } else if (testMapPanel->chrome().visible()) {
        testMapPanel->chrome().hide();
      }
      if (testMapGenerate) {
        testMapGenerate = false;
        const int made = ed.generateChunkMap(testMap.side);
        tool::logInfo("Test map: " + std::to_string(made) + " chunks");
      }
    }
    if (editorInfoPanel && floatPass) {   // Editor info (SpriteUI): abre com o que esta salvo; Save e Close viram acoes do host
      if (ed.showEditorInfo && !editorInfoWasOpen) editorInfoPanel->open(ed.projSettings);
      editorInfoWasOpen = ed.showEditorInfo;
      if (ed.showEditorInfo) {
        std::vector<editor::infoui::View::Action> eiActs;
        int ew = 0, eh = 0;
        SDL_GetWindowSize(window, &ew, &eh);
        if (!editorInfoPanel->draw(renderer, static_cast<float>(ew), static_cast<float>(eh), eiActs)) tool::logError(std::string("Editor info SpriteUI render failed: ") + SDL_GetError());
        else applyEditorInfoActions(ed, *editorInfoPanel, eiActs);
      }
    }
    if (settingsPanel && onPass(editor::dock_host::Kind::Settings)) {   // moldura do Settings (SpriteUI)
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Settings");
      if (!settingsPanel->chrome().draw(renderer, T("Settings"))) tool::logError(std::string("Settings frame render failed: ") + SDL_GetError());
      if (settingsPanel->chrome().consumeClose()) ed.showSettings = false;
      if (settingsPanel->chrome().consumeHelp()) editor::openHelp("settings");
    }
    if (settingsPanel && onPass(editor::dock_host::Kind::Settings)) {   // Configuracoes: faixa de abas e conteudo da janela
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Settings");
      const bool shown = ed.showSettings && gSettingsFrame;
      editor::settings_changes::Requests requests;
      if (shown) applyPendingConfigPick(ed);   // arquivo escolhido em [Edit config] (dialogo em outra thread)
      const editor::settings_panel::Values values = shown ? settingsValues(ed, settingsPanel.get()) : editor::settings_panel::Values{};
      if (!settingsPanel->draw(renderer, gSettingsRect, shown, values, requests)) {
        tool::logError(std::string("Settings SpriteUI render failed: ") + SDL_GetError());
        settingsPanel.reset();
      } else if (settingsPanel->needsFrame()) {
        ed.requestFrame();   // Q-209: a largura dos rotulos mudou; mais um quadro assenta o layout
      }
      if (settingsPanel && tipLayer) {
        // Dicas do Settings: so recebe o balao quem esta sob o ponteiro e nao coberto por outra janela.
        float mx = 0.f, my = 0.f;
        SDL_GetMouseState(&mx, &my);
        if (shown) {
          if (settingsPanel->overlayOpen()) tipLayer->tip.suppress();
          if (gPanelRouter.mayReceive(editor::panel_router::kSettingsHandle, mx, my))
            for (const auto& t : settingsPanel->tips()) tipLayer->tip.target(t.x, t.y, t.w, t.h, t.text.c_str());
          // Idle rendering: sem eventos nao ha quadro novo; enquanto o balao ainda nao apareceu, pede quadros.
          if (tipLayer->tip.stillSeconds() < editor::tooltip::kDelay && settingsPanel->containsPoint(mx, my)) ed.requestFrame();
        }
      }
      SettingsEditorTarget target{ed};
      editor::settings_changes::ApplyChanges(target, requests);
    }
    // Inspector por cima das Configuracoes (ordem de desenho: quem desenha por ultimo fica na frente).
    if (inspPanel && onPass(editor::dock_host::Kind::Inspector)) {   // moldura do Inspector (SpriteUI): titulo, X, "?" e grip
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Inspector");
      if (!inspPanel->chrome().draw(renderer, T("Inspector"))) tool::logError(std::string("Inspector frame render failed: ") + SDL_GetError());
      if (inspPanel->chrome().consumeClose()) ed.showInspector = false;
      if (inspPanel->chrome().consumeHelp()) editor::openHelp("objects");
    }
    if (inspPanel && onPass(editor::dock_host::Kind::Inspector)) {   // Inspector: componentes do objeto, no bloco SpriteUI deste quadro
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Inspector");
      const bool shown = ed.showInspector && gInspectorFrame;
      if (!inspPanel->draw(renderer, gInspectorOrigin, gInspectorVisible, shown)) {
        tool::logError(std::string("Inspector SpriteUI render failed: ") + SDL_GetError());
        inspPanel.reset();
        gInspectorPanel = nullptr;
      } else if (tipLayer && shown) {
        // Dicas do Inspector: mesmo Tooltip do Settings (beginFrame no inicio do quadro, desenho no fim).
        // So recebe o balao quem esta sob o ponteiro e nao coberto por menu/Settings/Scenes; lista de escolha ou
        // seletor de cor abertos suprimem o balao (registerTips cuida disso).
        float imx = 0.f, imy = 0.f;
        SDL_GetMouseState(&imx, &imy);
        if (!gPanelRouter.coveredBySui(imx, imy)) inspPanel->registerTips(tipLayer->tip);
        // Idle rendering: sem eventos nao ha quadro novo; enquanto o balao nao apareceu, pede quadros.
        if (tipLayer->tip.stillSeconds() < editor::tooltip::kDelay &&
            imx >= gInspectorVisible.x && imy >= gInspectorVisible.y && imx < gInspectorVisible.x + gInspectorVisible.w &&
            imy < gInspectorVisible.y + gInspectorVisible.h) ed.requestFrame();
      }
    }
    if (consolePanel && onPass(editor::dock_host::Kind::Console)) {
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Console");
      const editor::console_panel::Source source{ed.console, ed.consoleSerial, tool::debug().count(tool::Severity::Error),
                                                 tool::debug().count(tool::Severity::Warning)};
      editor::console_panel::Requests requests;
      if (!consolePanel->draw(renderer, window, dockShown(editor::dock_host::Kind::Console, ed.showConsole), source, requests)) {
        tool::logError(std::string("Console SpriteUI render failed: ") + SDL_GetError());
        ed.showConsole = false;
      }
      if (requests.close) ed.showConsole = false;   // X da moldura SpriteUI
      if (!requests.help.empty()) editor::openHelp(requests.help);   // ? da moldura SpriteUI
      applyConsoleRequests(ed, requests);
    }
    if (inputPanel && onPass(editor::dock_host::Kind::InputMap)) {   // Input Map na moldura padrao
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:InputMap");
      if (!inputPanel->draw(renderer, window, ed, dockShown(editor::dock_host::Kind::InputMap, ed.showInputMap))) {
        tool::logError(std::string("Input map SpriteUI render failed: ") + SDL_GetError());
        inputPanel.reset();
      } else {
        if (inputPanel->chrome().consumeClose()) ed.showInputMap = false;
        if (inputPanel->chrome().consumeHelp()) editor::openHelp("inputmap");
      }
    }
    if (nodePanel && onPass(editor::dock_host::Kind::Node)) {   // Node na moldura padrao: fechar a janela encerra o isolamento
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Node");
      if (!ed.showNode) ed.isolatedRoot = tool::Entity{};
      if (!ed.scene.world().alive(ed.isolatedRoot)) ed.isolatedRoot = tool::Entity{};   // objeto apagado: sem isolamento
      if (!nodePanel->draw(renderer, window, dockShown(editor::dock_host::Kind::Node, ed.showNode), nodeSource(ed))) {
        tool::logError(std::string("Node SpriteUI render failed: ") + SDL_GetError());
        nodePanel.reset();
      } else {
        if (nodePanel->chrome().consumeClose()) { ed.showNode = false; ed.isolatedRoot = tool::Entity{}; }
        if (nodePanel->chrome().consumeHelp()) editor::openHelp("node");
      }
    }
    if (exportPanel && onPass(editor::dock_host::Kind::Export)) {   // Export game na moldura padrao: plataforma indisponivel volta para a primeira disponivel
      tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:Export");
      auto& ex = ed.projSettings.exportPreset;
      if (!editor::platformAvailable(ex.platform)) {
        for (int i = 0; i < static_cast<int>(editor::kExportPlatforms.size()); ++i) if (editor::platformAvailable(i)) { ex.platform = i; break; }
      }
      if (!exportPanel->draw(renderer, window, dockShown(editor::dock_host::Kind::Export, ed.showExport), ex.platform, ed.projSettings.missingInfo(), editor::I18n::get().code())) {
        tool::logError(std::string("Export SpriteUI render failed: ") + SDL_GetError());
        exportPanel.reset();
      } else {
        if (exportRequested) exportPanel->setResult(editor::exportui::runExport(ed));
        if (exportPanel->chrome().consumeClose()) ed.showExport = false;
        if (exportPanel->chrome().consumeHelp()) editor::openHelp("export");
      }
    }
    // Fim da passada 0 (docked): desenha as faixas de abas acopladas ANTES das janelas flutuantes (pass 1).
    if (!floatPass && gDock && !playerMode) { tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:dock tabs"); gDock->overlayDockedTabs(renderer); }
    }
    exportRequested = false;
    if (gScriptPanel && !gScriptPanel->render(renderer, window, ed, SDL_GetTicks() / 1000.0)) tool::logError(std::string("Script render failed: ") + SDL_GetError());   // janela flutuante: por cima das docadas
    if (statusPanel) {   // barra de status na base
      int viewportW = 0, viewportH = 0;
      SDL_GetWindowSize(window, &viewportW, &viewportH);
      if (!statusPanel->draw(renderer, statusBarInfo(ed), [](const char* s) { return T(s); }, nowSec, static_cast<float>(viewportW), static_cast<float>(viewportH), editor::ui_style::barHeight())) {
        tool::logError(std::string("Status bar SpriteUI render failed: ") + SDL_GetError());
        statusPanel.reset();
      }
    }
    if (menuPanel) {   // barra de menus + menus suspensos: SEMPRE por cima de todas as janelas (acopladas e flutuantes)
      std::vector<editor::mainmenu::Request> menuRequests;
      menuPanel->setState(menuStateOf(ed), [](const char* text) { return T(text); });
      if (!menuPanel->draw(renderer, window, editor::ui_style::barHeight(), menuRequests)) {
        tool::logError(std::string("Menu bar SpriteUI render failed: ") + SDL_GetError());
        menuPanel.reset();
      }
      for (const editor::mainmenu::Request& request : menuRequests) applyMenuRequest(ed, quit, window, !headless && maxFrames <= 0 && !playerMode, request);
    }
    if (!headless && !playerMode && ed.showSpriteUiDiagnostics) {
      const auto stats = ed.prof.stats();
      if (!spriteUiDiagnostics.draw(
              renderer, window, ed.showSpriteUiDiagnostics, stats.fps,
              ed.prof.cur[static_cast<int>(editor::Zone::SceneRender)],
              ed.prof.cur[static_cast<int>(editor::Zone::PostFx)])) {
        tool::logError(std::string("SpriteUI diagnostics render failed: ") + SDL_GetError());
        ed.showSpriteUiDiagnostics = false;
      }
    }
    float mouseX = 0.f, mouseY = 0.f;
    SDL_GetMouseState(&mouseX, &mouseY);
    const bool textFieldHovered = SDL_GetMouseFocus() == window && (
        (hierPanel && ed.showHierarchy && hierPanel->wantsTextCursor(mouseX, mouseY)) ||
        (consolePanel && ed.showConsole && consolePanel->wantsTextCursor(mouseX, mouseY)) ||
        (inspPanel && ed.showInspector && gInspectorFrame && inspPanel->wantsTextCursor(mouseX, mouseY)) ||
        (codingPanel && ed.showCoding && codingPanel->wantsTextCursor(mouseX, mouseY)) ||
        (helpPanel && editor::helpState().open && helpPanel->wantsTextCursor(mouseX, mouseY)));
    if (textFieldHovered && spriteTextCursor) {
      if (SDL_GetCursor() != spriteTextCursor && !SDL_SetCursor(spriteTextCursor) && !cursorWarningLogged) {
        tool::logWarn(std::string("Could not activate text cursor: ") + SDL_GetError());
        cursorWarningLogged = true;
      }
    } else {
      SDL_Cursor* defaultCursor = SDL_GetDefaultCursor();
      if (SDL_GetCursor() != defaultCursor && !SDL_SetCursor(defaultCursor) && !cursorWarningLogged) {
        tool::logWarn(std::string("Could not restore default cursor: ") + SDL_GetError());
        cursorWarningLogged = true;
      }
    }
    if (tipLayer) {   // baloes de ajuda (Settings e Scenes) por cima de tudo
      int tw = 0, th = 0;
      SDL_GetWindowSize(window, &tw, &th);
      editor::tooltip::Tooltip* sceneTip = (scenesPanel && ed.showScenes) ? &scenesPanel->view().tooltip() : nullptr;   // so com a Scenes aberta (alvo antigo nao reaparece)
      if (!tipLayer->draw(renderer, static_cast<float>(tw), static_cast<float>(th), sceneTip)) tool::logError(std::string("Tooltip render failed: ") + SDL_GetError());
    }
    if (gDock && !playerMode) gDock->overlayDrag(renderer);   // guias de encaixe/arraste e destaque de bordas: por cima de tudo
    if (hierPanel && !playerMode) {   // menu Create do Hierarchy e submenus: acima de todas as janelas (nao cortados pela Scene)
      if (!hierPanel->drawMenus(renderer)) tool::logError(std::string("Hierarchy menu render failed: ") + SDL_GetError());
    }
    if (inspPanel && !playerMode) {   // listas suspensas e seletor de cor do Inspector: acima de todas as janelas
      if (!inspPanel->drawPopups(renderer)) tool::logError(std::string("Inspector popup render failed: ") + SDL_GetError());
    }
    if (gModal && gModal->isOpen()) {   // popup modal de confirmacao / nova cena: camada mais alta do editor
      int mw = 0, mh = 0;
      SDL_GetWindowSize(window, &mw, &mh);
      (void)gModal->draw(renderer, static_cast<float>(mw), static_cast<float>(mh));
    }
    const bool wantShot = !screenshotPath.empty() && maxFrames > 0 && frame + 1 >= maxFrames;
    if (uiGpu) {   // UI no Diligent: um unico envio com a UI inteira; depois o Present da swapchain (dentro do endFrame do dispositivo)
      const auto bg = editor::palette::active().panel;
      const float cr = static_cast<float>(static_cast<Uint8>(bg.r * 255)) / 255.f, cg = static_cast<float>(static_cast<Uint8>(bg.g * 255)) / 255.f,
                  cb = static_cast<float>(static_cast<Uint8>(bg.b * 255)) / 255.f;
      { tool::CpuPassScope uiCpu(ed.gpuDev.get(), "ui:flush (total)"); uiGpu->flush(cr, cg, cb); }
      if (wantShot) {   // captura: repete o quadro num alvo fora da tela, le de volta e grava o mesmo PPM do caminho SDL
        std::vector<tool::u8> px; tool::u32 sw = 0, sh = 0;
        if (uiGpu->captureOffscreen(cr, cg, cb, px, sw, sh)) {
          if (FILE* f = std::fopen(screenshotPath.c_str(), "wb")) {
            std::fprintf(f, "P6\n%u %u\n255\n", sw, sh);
            std::vector<unsigned char> row(static_cast<std::size_t>(sw) * 3);
            for (tool::u32 y = 0; y < sh; ++y) {
              for (tool::u32 x = 0; x < sw; ++x) for (int c = 0; c < 3; ++c) row[static_cast<std::size_t>(x) * 3 + static_cast<std::size_t>(c)] = px[(static_cast<std::size_t>(y) * sw + x) * 4 + static_cast<std::size_t>(c)];
              std::fwrite(row.data(), 1, row.size(), f);
            }
            std::fclose(f);
          }
        }
      }
      zone.restart(editor::Zone::Present);
      ed.endRenderStatsFrame();   // Flush + Present da swapchain do dispositivo
      uiGpu->endFrame();
      if (tool::passCpuLog().perFrame && ed.gpuDev) {   // spikes.log: em que parte do Present o quadro esperou
        const auto pt = ed.gpuDev->presentTimes();
        tool::passCpuLog().add("present:flush", pt.flush);
        tool::passCpuLog().add("present:swap", pt.swap);
        tool::passCpuLog().add("present:gpu wait", pt.gpuWait);
        if (ed.gpuDev->gpuTimersEnabled()) {   // ~2 quadros de atraso
          double sum = 0;
          for (const auto& z : ed.gpuDev->gpuZones()) { sum += z.second; tool::passCpuLog().frame.push_back({"gpu:" + z.first, z.second}); }
          tool::passCpuLog().frame.push_back({"gpu:passes", sum});
        }
      }
    } else {
      if (wantShot) {
        if (SDL_Surface* shot = SDL_RenderReadPixels(renderer, nullptr)) {
          if (SDL_Surface* rgb = SDL_ConvertSurface(shot, SDL_PIXELFORMAT_RGB24)) {
            if (FILE* f = std::fopen(screenshotPath.c_str(), "wb")) {
              std::fprintf(f, "P6\n%d %d\n255\n", rgb->w, rgb->h);
              const auto* base = static_cast<const unsigned char*>(rgb->pixels);
              for (int y = 0; y < rgb->h; ++y)
                std::fwrite(base + static_cast<std::size_t>(y) * static_cast<std::size_t>(rgb->pitch), 1,
                            static_cast<std::size_t>(rgb->w) * 3, f);
              std::fclose(f);
            }
            SDL_DestroySurface(rgb);
          }
          SDL_DestroySurface(shot);
        }
      }
      zone.restart(editor::Zone::Present);
      ed.endRenderStatsFrame();   // Flush + espera da GPU pertencem ao Present/GPU Wait, nao ao UI draw
      SDL_RenderPresent(renderer);
    }
    editor::frameInput().endFrame();   // bordas do quadro (pressed, clicked, roda) valem so aqui
    zone.stop();
    const auto gapEndT0 = editor::FrameProfiler::Clock::now(); const float gapEndW0 = ed.prof.waitMs;   // zona LoopGap: fim do quadro (avisos, limite de fps)
    tool::debug().endFrame();
    { static editor::PerfWarnings perfWarn; static unsigned seenLoads = 0;
      if (ed.sceneLoads != seenLoads) { seenLoads = ed.sceneLoads; perfWarn.quietFor(240); } // cena nova: compila shaders e cria pipelines
      tool::CpuPassScope cs(ed.gpuDev.get(), "perf warnings"); perfWarn.check(ed.prof); }   // avisos de recurso no Console (a cada 30 quadros)
    if (ed.fpsMode >= 1 && ed.fpsMode <= 3 && !headless) { // limite manual de FPS (30/60/120): espera o que sobrar do quadro
      static const Uint64 target[4] = {0, 1000000000ull / 30, 1000000000ull / 60, 1000000000ull / 120};
      // Espera de precisao: SDL_DelayNS dorme no tique do temporizador do Windows (~15,6 ms por padrao), o que faz
      // 120 FPS (8,3 ms) virar ~60 FPS. Por isso dorme so ate perto do prazo e completa girando ate o instante exato.
      const Uint64 deadlineNs = fpsLimiter.next(frameStart, SDL_GetTicksNS(), target[ed.fpsMode]);
      if (SDL_GetTicksNS() < deadlineNs) {
        const auto waitStart = editor::FrameProfiler::Clock::now();
        const Uint64 coarseMargin = 2000000ull;   // 2 ms: margem para o sono acordar atrasado
        const Uint64 now0 = SDL_GetTicksNS();
        if (deadlineNs - now0 > coarseMargin) SDL_DelayNS(deadlineNs - now0 - coarseMargin);
        while (SDL_GetTicksNS() < deadlineNs) { /* gira ate o prazo (poucos microssegundos) */ }
        ed.prof.addWait(std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - waitStart).count());
      }
    }
    ed.prof.add(editor::Zone::LoopGap, std::max(0.f, std::chrono::duration<float, std::milli>(editor::FrameProfiler::Clock::now() - gapEndT0).count() - (ed.prof.waitMs - gapEndW0)));
    if (!gamepadStarted) { gamepadStarted = true; if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) tool::logWarn(std::string("SDL gamepad: ") + SDL_GetError()); }
    { // Q-197: tempo de parede dos 60 primeiros quadros depois da abertura (mostra o trabalho de GPU/CPU que cai nos primeiros quadros)
      static std::string firstFrames; static const auto tOpen = std::chrono::steady_clock::now();
      if (frame < 60) firstFrames += (frame ? " " : "") + std::to_string(static_cast<int>((SDL_GetTicksNS() - frameStart) / 1000000ull));
      if (frame == 59 || (maxFrames > 0 && frame + 1 >= maxFrames && frame < 59)) tool::logInfo("Startup: ms dos primeiros " + std::to_string(frame + 1) + " quadros: " + firstFrames + " (desde o laco: " + std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tOpen).count())) + " ms)");
    }
    ++frame; if (maxFrames > 0 && frame >= maxFrames) quit = true;
    if (bench && consoleScript.empty()) {   // com --console-script quem mede sao os comandos perf.*
      bool armed = false;
      ed.scene.world().each<editor::SpawnerComp>([&](tool::Entity, editor::SpawnerComp& s) { if (s.armed) armed = true; });
      if (armed) benchArmed = true;
      if ((voxelCount > 0 || terrainPlanes > 0 || cloudsCount > 0) && frame == 10) benchArmed = true;   // cenas diretas: mede a partir do 10o quadro
      if (instanceCount > 0 || crowdCount > 0) benchArmed = true;               // instancias/crowd criadas antes do laco: o aquecimento comeca ja
      if (benchScene && frame == 1) benchArmed = true;                          // --bench-scene: a cena ja esta montada, o aquecimento comeca no 1o quadro
      if (armed) {   // nascimento em andamento: conta quadros e tempo (fora da janela medida)
        if (benchSpawnFrames == 0) benchSpawnStartNs = frameStart;
        ++benchSpawnFrames; benchSpawnEndNs = SDL_GetTicksNS();
      }
      if (benchArmed && !armed && benchWarmupLeft > 0) --benchWarmupLeft;   // aquecimento: descartado
      else if (benchArmed && !armed) {   // nascimento e aquecimento terminaram: mede os proximos quadros (steady state)
        const auto& ps = ed.play.world.stats;
        if (benchMs.empty()) benchUpload0 = ed.gpu.batchCbUploads();
        if (ps.steps > 0) { if (!benchPhysHaveStart) { benchPhysStart = ps; benchPhysHaveStart = true; } benchPhysEnd = ps; }
        const double frameMs = static_cast<double>(SDL_GetTicksNS() - frameStart) / 1e6;
        const double cpuWorkMs = std::max(0.0, frameMs - static_cast<double>(ed.prof.waitMs) - static_cast<double>(ed.prof.cur[static_cast<int>(editor::Zone::Present)]));
        benchMs.push_back(frameMs);
        benchMinMs = std::min(benchMinMs, frameMs);
        benchCpuWorkSum += cpuWorkMs;
        benchCpuWorkMax = std::max(benchCpuWorkMax, cpuWorkMs);
        for (size_t z = 0; z < benchZoneMs.size(); ++z) benchZoneMs[z] += ed.prof.cur[z];
        if (ed.gpuDev && ed.gpuDev->gpuTimersEnabled()) {   // zonas de GPU (TOOL_GPU_TIMERS=1): ultimo valor resolvido (~2 quadros de atraso)
          for (const auto& z : ed.gpuDev->gpuZones()) { auto& acc = benchGpuZones[z.first]; acc.first += z.second; ++acc.second; }
        }
        benchPhys.integrate += ps.integrateMs; benchPhys.prepare += ps.prepareMs; benchPhys.broad += ps.broadphaseMs;
        benchPhys.narrow += ps.narrowphaseMs; benchPhys.solver += ps.solverMs; benchPhys.ccd += ps.ccdMs; benchPhys.finish += ps.finishMs;
        benchPhys.steps += ps.steps; benchPhys.awake += ps.awake; benchPhys.pairs += ps.pairs; benchPhys.contacts += ps.contacts;
        if (ps.hitStepLimit) ++benchPhys.stepLimitFrames;
        if (benchCsv) {
          std::fprintf(benchCsv, "%zu,%.3f", benchMs.size(), benchMs.back());
          for (size_t z = 0; z < benchZoneMs.size(); ++z) std::fprintf(benchCsv, ",%.3f", ed.prof.cur[z]);
          std::fprintf(benchCsv, ",%d,%d,%d,%d,%d\n", ps.steps, ps.awake, ps.pairs, ps.contacts, ps.colorsUsed);
        }
        if (benchMs.size() >= static_cast<size_t>(benchFrames)) {
          if (benchCsv) { std::fclose(benchCsv); benchCsv = nullptr; }
          BenchRun run;   // dados da janela medida; o relatorio e impresso em bench_report.hpp
          run.what = benchScene ? ("scene '" + ed.sceneInfo.name + "'")
                   : ecsCount > 0 ? std::to_string(ecsCount) + " spheres"
                   : instanceCount > 0 ? std::to_string(instancesMade) + " instances"
                   : crowdCount > 0 ? std::to_string(crowdCount) + " crowd proxies"
                   : terrainPlanes > 0 ? (std::to_string(terrainPlanes) + " terrain tiles (" + std::to_string(terrainTris) + " tris)")
                   : cloudsCount > 0 ? (std::to_string(cloudsCount) + " volumetric clouds")
                   : std::to_string(voxelCount) + " voxel chunks";
          run.ms = benchMs;
          run.zoneMs = benchZoneMs;
          run.gpuZones = benchGpuZones;
          run.phys = benchPhys;
          run.physStart = benchPhysStart;
          run.physEnd = benchPhysEnd;   // ultimo estado com passos dentro da janela medida
          run.spawnFrames = benchSpawnFrames; run.spawnStartNs = benchSpawnStartNs; run.spawnEndNs = benchSpawnEndNs;
          run.warmup = benchWarmup; run.dt = benchDt; run.frames = frame; run.uploadStart = benchUpload0;
          run.renderW = benchRenderW; run.renderH = benchRenderH; run.orbit = benchOrbit; run.fxBench = fxBench;
          run.minMs = benchMs.empty() ? 0.0 : benchMinMs;
          run.cpuWorkAvgMs = benchMs.empty() ? 0.0 : benchCpuWorkSum / static_cast<double>(benchMs.size());
          run.cpuWorkMaxMs = benchCpuWorkMax;
          run.gpuDrawCalls = ed.renderFrameStats.backendTotal().backendDrawCalls;
          run.sceneObjectsDrawn = ed.prof.counters.draws;
          run.ramMB = editor::processMemoryMB();
          ed.prof.sys.wait();
          const auto& sysSnap = ed.prof.sys.get();
          run.vramOk = sysSnap.vramOk;
          run.vramUsedMB = sysSnap.vramUsedMB;
          run.vramBudgetMB = sysSnap.vramBudgetMB;
          run.warnings = tool::debug().count(tool::Severity::Warning);
          run.errors = tool::debug().count(tool::Severity::Error);
          printBenchReport(run, ed);
          quit = true;
        }
      }
    }
  }
  tool::logInfo("Startup: laco terminou t=" + std::to_string(procMs()) + " ms");
  if (!headless && !playerMode) { ed.saveScene(); saveSettings(ed); ed.themeDirty = ed.langDirty = ed.settingsDirty = false; } // ao sair, grava a cena e as configuracoes (nunca no jogo exportado)
  ed.stopPlay();
  tool::Logger::get().stopAsync();   // entrega o que falta ao console antes de soltar o sink
  drainLog();
  tool::Logger::get().setSink(nullptr);
  ed.sceneTex.destroy(); ed.gameTex[0].destroy(); ed.gameTex[1].destroy(); ed.meshTex.destroy();
  ed.shutdownGpu();
  SDL_SetCursor(SDL_GetDefaultCursor());
  editor::os_perf::release(osPerf);
  if (ed.consoleHost) ed.consoleHost->stopServer();   // fecha o pipe e apaga o arquivo de sessao
  profPanel.reset();
  menuPanel.reset();
  statusPanel.reset();
  helpPanel.reset();
  testMapPanel.reset();
  if (spriteTextCursor) SDL_DestroyCursor(spriteTextCursor);
  uiRenderer.destroy();   // a textura do atlas e destruida antes do renderer SDL
  editor::view::ImageCache::get().clear();
  if (mainSdl) SDL_DestroyRenderer(mainSdl);
  if (dummyRenderer) SDL_DestroyRenderer(dummyRenderer);
  if (dummySurface) SDL_DestroySurface(dummySurface);
  SDL_DestroyWindow(window); SDL_Quit();
  std::printf("editor exited after %d frames (t=%lld ms)\n", frame, procMs());
  {
    const auto calls = editor::sui::SpriteUiDrawCalls();
    std::printf("SpriteUI: %llu SDL_RenderGeometry no total, %.1f por quadro\n", static_cast<unsigned long long>(calls),
                frame > 0 ? static_cast<double>(calls) / frame : 0.0);
  }
  return 0;
}
