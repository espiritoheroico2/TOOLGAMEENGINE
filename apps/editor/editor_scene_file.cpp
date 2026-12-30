// Salvar, abrir e criar cenas (metodos de Editor). Regra unica: nenhum caminho troca a cena aberta, nem grava por cima de
// outra, sem ter salvo o trabalho atual.
#include "editor_state.hpp"
#include "config_canvas_runtime.hpp"
#include "scenes_model.hpp"

#include <chrono>

namespace editor {

void Editor::refreshScenes() {
  sceneList = project.listScenes();
  scenes_model::applySceneOrder(sceneList, projSettings.sceneOrder);
}

bool Editor::saveScene() {
  const bool meshOk = meshPolyFlush(*this);   // edicao de malha so em memoria vai para o arquivo antes de salvar a cena
  ensureSceneCode(); openSceneNarrative();
  if (!sceneInfo.narrative.empty() && narrative.path() == project.resolve(sceneInfo.narrative).string()) narrative.save();
  if (narrRun && narrRun->rt) { narrRun->rt->fire("Save"); syncNarrativeVars(); }
  // No Play os objetos estao onde o jogo os deixou, e rodas e corpos estao soltos do pai: grava a cena de antes do Play.
  const SceneFile saveInfo = config_canvas::sceneInfoForSave(*this);
  const bool written = playing && play.hasSnapshot ? writeSceneEntities(project, saveInfo, play.snapshotJson(), play.snapshotObjects)
                                                   : saveSceneFile(project, scene, saveInfo);
  const bool ok = written && meshOk;
  if (!written) {
    statusLine = "Failed to save scene: " + project.scenePath(sceneInfo.name).string();
    tool::debug().report("TOOL-E007", tool::Severity::Error, statusLine);
  } else if (meshOk) {   // senao fica o aviso da malha
    statusLine = "Scene saved: " + sceneInfo.name;
    tool::logInfo(statusLine);
  } else {
    tool::logError(statusLine);
  }
  refreshScenes();
  return ok;
}

bool Editor::openScene(const std::string& name, bool saveCurrent) {
  boundsCache_.clear();   // malhas da cena anterior nao valem mais (o cache e por endereco)
  if (playing) stopPlay();
  // Trocar de cena salva a atual (nao ha "sem salvar"). Se nao gravou, ela continua aberta: trocar perderia o trabalho.
  if (saveCurrent && !sceneInfo.name.empty() && sceneInfo.name != name && !saveScene()) return false;
  SceneFile info; std::string err;
  if (!loadSceneFile(project, scene, name, info, &err)) { statusLine = err; tool::logError(err); return false; }
  // Config da cena (render + fisica): o arquivo escolhido na janela Scenes, ou o padrao do jogo (Configs/default.json).
  // Aplica antes de a cena ser montada. Arquivo inexistente = a cena segue com os proprios valores; erro = aviso e segue.
  {
    const std::string presetFile = config_preset::resolveForScene(project.root.string(), info.presetPath);
    std::string ptext;
    if (readTextFile(presetFile, ptext, 1u << 20)) {
      const auto pj = tool::Json::parse(ptext);
      if (pj && pj->isObject() && (!info.presetPath.empty() || pj->has("render") || pj->has("physics"))) {
        std::string perr;
        if (!config_preset::load(presetFile, info, perr)) tool::logWarn("Scene config ignored: " + perr);
      } else if (!pj || !pj->isObject()) {
        tool::logWarn("Scene config ignored: config file is not valid JSON");
      }
    }
  }
  motionTeleport();
  sceneInfo = info; selected = {}; clearProbeBakes();
  config_canvas::clear(*this);
  scriptVarsStamp_.clear();
  ensureEntityManager();   // cena antiga (sem Entity Manager) ganha um ao abrir
  const auto tPre = std::chrono::steady_clock::now();
  preloadSceneAssets();
  const auto tPost = std::chrono::steady_clock::now();
  ensureSceneCode(); openSceneNarrative();
  undoReset();
  tool::logInfo("Startup: assets da cena " + std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(tPost - tPre).count())) + " ms, resto da abertura da cena " + std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tPost).count())) + " ms");
  statusLine = "Scene opened: " + name; tool::logInfo(statusLine);
  ++sceneLoads;
  emReset(); sssOverflowWarned_ = false;   // cena nova: o Entity Manager recomeca e o TOOL-W160 pode sair de novo
  return true;
}

bool Editor::openFirstScene(const std::string& want) {
  const auto listed = std::find(sceneList.begin(), sceneList.end(), want) != sceneList.end();
  if (listed && openScene(want, false)) return true;
  const std::vector<std::string> names = sceneList;
  for (const std::string& n : names) if (n != want && openScene(n, false)) return true;
  std::string name = "Main";   // nome livre: um arquivo que nao abriu continua no disco para ser recuperado
  for (int n = 2; fs::exists(project.scenePath(name)); ++n) name = "Main_" + std::to_string(n);
  startNewScene(name, projSettings.projectMode == ProjectMode::Mode2D);
  applyProjectModeDefaults();
  return saveScene();
}

bool Editor::newScene(const std::string& name, bool twoD) {
  if (!safeName(name)) { statusLine = "Invalid scene name"; return false; }
  if (fs::exists(project.scenePath(name))) { statusLine = "A scene with this name already exists"; return false; }
  if (playing) stopPlay();   // como openScene: encerra os scripts e nao salva o estado do Play
  if (!sceneInfo.name.empty() && !saveScene()) return false;
  startNewScene(name, twoD);
  return saveScene();
}

// Le o texto ANTES de apagar a cena: com texto estragado, a cena de agora fica como esta.
bool Editor::restoreState(const UndoState& st) {
  const auto j = parseSessionEntities(st.data);
  if (!j) {
    statusLine = "The scene could not be restored; nothing was changed.";
    tool::debug().report("TOOL-E018", tool::Severity::Error, "undo or Stop: the saved copy of the scene is not valid (" + std::to_string(st.data.size()) + " bytes)");
    return false;
  }
  boundsCache_.clear();
  motionTeleport(); clearScene(scene, true); selected = {}; isolatedRoot = {};   // (true = mantem a cidade WB) undo/redo/Stop: a cena volta de um salto
  const auto ents = loadAllEntities(scene, *j);
  if (st.selected >= 0 && static_cast<size_t>(st.selected) < ents.size()) selected = ents[static_cast<size_t>(st.selected)];
  emReset();
  interactingPrev = false;
  undoStack.rebase(st);   // reaproveita o snapshot ja capturado (evita 2a serializacao JSON inteira no Stop)
  requestViews();
  return true;
}

inline void createDefaultConfigCanvas(tool::Scene& sc) {
  auto& w = sc.world();
  const tool::Entity e = w.create();
  Name n;
  std::snprintf(n.text, sizeof n.text, "%s", "Configuration Canvas");
  w.add<Name>(e, n);
  CanvasComp cv = FullCanvas();
  cv.isConfigCanvas = true;
  cv.bg[0] = 0.08f; cv.bg[1] = 0.09f; cv.bg[2] = 0.12f; cv.bg[3] = 0.92f;
  w.add<CanvasComp>(e, std::move(cv));
  w.add<Inactive>(e, Inactive{});
}

void Editor::startNewScene(const std::string& name, bool twoD) {
  motionTeleport(); clearScene(scene); scriptVarsStamp_.clear(); sssOverflowWarned_ = false;
  config_canvas::clear(*this);
  sceneInfo = SceneFile{}; sceneInfo.name = name; sceneInfo.twoD = twoD; clearProbeBakes();
  if (twoD) sceneInfo.background[0] = sceneInfo.background[1] = sceneInfo.background[2] = 1.f;   // cena 2D nova: fundo branco
  createDefaultContent();
  createDefaultConfigCanvas(scene);
  ensureSceneCode(); openSceneNarrative();
  undoReset();
}

}  // namespace editor
