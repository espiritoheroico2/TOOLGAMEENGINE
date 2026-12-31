// Paineis de workspace: Scenes, Editor info e Assets.
#include "editor_workspace_internal.hpp"
#include "scene_flow.hpp"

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
  m.sceneOrder = ed.projSettings.sceneOrder;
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

namespace {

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
    if (editor::scene_flow::home(ed)) ed.stopPlay();   // outra cena rodando: volta para a editada antes de mexer nos arquivos
    const bool cur = m.selected == ed.sceneInfo.name;
    if (cur && !ed.saveScene()) { m.status = ed.statusLine; return; }   // salva antes de trocar o nome do arquivo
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

}  // namespace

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
      case A::Reorder:
        ed.projSettings.sceneOrder = ed.sceneList;
        if (SM::reorderSceneList(ed.projSettings.sceneOrder, panel.view().reorderFrom(), panel.view().reorderTo())) {
          ed.projSettings.save(ed.project);
          ed.refreshScenes();
        }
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
      if (editor::material_asset::isShaderGraphFile(p)) return false;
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

namespace {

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
    s.status = T("File too large to edit here (60 KB limit)");
    return;
  }
  std::string text;
  if (!ed_::readTextFile(ed.project.resolve(it.rel), text, 60000)) {
    s.status = T("Could not read the file.");
    return;
  }
  AM::Finish(s);
  s.textOpen = true;
  s.textPath = it.rel;
  s.text = std::move(text);
  s.textSaved = s.text;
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
      s.filter.clear();
      s.filterFocus = false;
      s.scroll = 0;
      break;
    case AM::Open::Instantiate: ed_::instantiateAsset(ed, it.rel); break;
    case AM::Open::OpenScene: ed.openScene(AM::SceneNameFrom(it.name)); break;
    case AM::Open::OpenSprite: ed.openSpriteFile(it.rel); break;
    case AM::Open::EditText:
      if (editor::material_asset::isShaderGraphFile(it.rel)) {
        ed.shaderGraphEditRequest = it.rel;
        ed.showShaderGraph = true;
      } else {
        openAssetText(ed, s, it);
      }
      break;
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
      s.status = T("A file with that name already exists.");
      return;
    }
    if (!ed_::writeTextFile(base / s.name, "")) {
      s.status = T("Failed to create the file.");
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

// Cria novo material em Materials/ e seleciona no editor.
void createNewMaterialAsset(Editor& ed, editor::assets_model::State& s) {
  std::string err;
  const std::string rel = editor::material_asset::createNew(ed.project.root.string(), ed.selectedMaterialAsset, err);
  if (rel.empty()) { s.status = err; return; }
  ed_::touchAssets();
  s.folder = "Materials";
  s.selected = rel;
  s.scroll = 0;
  ed.selectedMaterialPath = ed.selectedMaterialLoadedPath = rel;
  ed.selected = tool::Entity{};
  s.status = std::string(T("Created material: ")) + rel;
  ed.requestFrame();
}

// Abre popup de confirmacao de exclusao ou apaga direto em modo headless.
void requestDeleteAsset(Editor& ed, editor::assetsui::Panel& panel, editor::assets_model::State& s) {
  editor::assets_model::Finish(s);   // garante que nenhum botao da barra fique bloqueado em modo inline
  if (gModal && !s.selected.empty()) {
    const std::string targetRel = s.selected;
    gModal->openConfirm(T("Delete file?"), T("This cannot be undone: ") + targetRel, T("Delete"), T("Cancel"),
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
}

// Fecha o editor de texto (e opcionalmente a janela), perguntando se ha alteracoes nao salvas.
void requestCloseText(Editor& ed, editor::assetsui::Panel& panel, bool closeWindow) {
  auto& s = panel.model();
  auto closeNow = [&ed, &panel, closeWindow] {
    auto& st = panel.model();
    st.textOpen = false;
    st.text.clear();
    st.textSaved.clear();
    st.textPath.clear();
    st.status.clear();
    if (closeWindow) {
      ed.showAssets = false;
      editor::assets_model::Finish(st);
    }
    ed.requestFrame();
  };
  if (editor::assets_model::TextDirty(s) && gModal) {
    gModal->openConfirm(T("Discard changes?"), std::string(T("The text was not saved:")) + " " + s.textPath,
                        T("Discard"), T("Cancel"), closeNow, true);
    ed.requestFrame();
    return;
  }
  closeNow();
}

}  // namespace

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
          s.selected.clear(); s.filter.clear(); s.filterFocus = false; s.scroll = 0;
        }
        break;
      case A::Crumb:
        s.folder = view.pickedCrumb();
        s.selected.clear(); s.filter.clear(); s.filterFocus = false; s.scroll = 0;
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
            s.status = std::string(T("Assigned to scene: ")) + it->rel;
          }
        }
        break;
      case A::Confirm: confirmAsset(ed, s); break;
      case A::Delete: requestDeleteAsset(ed, panel, s); break;
      case A::Duplicate: {
        if (s.selected.empty()) break;
        std::string copy;
        const std::string err = editor::asset_refs::duplicate(ed, s.selected, copy);
        if (err.empty()) s.selected = copy;
        s.status = err.empty() ? std::string(T("Copied: ")) + copy : err;
        break;
      }
      case A::CopyPath:
        if (!s.selected.empty()) { SDL_SetClipboardText(s.selected.c_str()); s.status = std::string(T("Path copied: ")) + s.selected; }
        break;
      case A::SaveText: {
        const bool ok = ed_::writeTextFile(ed.project.resolve(s.textPath), s.text);
        if (ok) s.textSaved = s.text;
        s.status = T(ok ? "Saved." : "Failed to save.");
        ed_::touchAssets();
        ed.lib.clear();
        break;
      }
      case A::CloseText: requestCloseText(ed, panel, false); break;
      case A::Help: editor::openHelp("assets"); break;
      case A::Close: requestCloseText(ed, panel, true); break;
      case A::NewMaterial: createNewMaterialAsset(ed, s); break;
      default: break;
    }
  }
}
