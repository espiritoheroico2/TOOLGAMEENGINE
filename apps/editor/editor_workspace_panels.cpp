// Paineis de workspace: listas de assets em cache, molduras SpriteUI, barra de status, Console e Profiler.
#include "editor_workspace_internal.hpp"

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

std::vector<std::string> shaderGraphAssets(const Editor& ed) {
  struct Cache { unsigned rev = ~0u; std::string root; std::vector<std::string> list; };
  static Cache c;
  const std::string root = ed.project.root.string();
  if (c.rev == ed_::assetsRevision() && c.root == root) return c.list;
  c.rev = ed_::assetsRevision(); c.root = root; c.list.clear();
  std::error_code ec;
  for (const auto& dir : {ed.project.assetsDir(), ed.project.root / "Materials"}) {
    if (!std::filesystem::exists(dir, ec)) continue;
    for (auto& e : std::filesystem::recursive_directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
      if (!e.is_regular_file(ec)) continue;
      if (editor::material_asset::isShaderGraphFile(e.path().filename().string()))
        c.list.push_back(ed.project.relative(e.path()));
    }
  }
  std::sort(c.list.begin(), c.list.end());
  return c.list;
}

editor::scenesui::Panel* gScenesPanel = nullptr;   // o painel existe (dono: main); usado pelo atalho "Nova cena"

editor::inspector_panel::InspectorPanel* gInspectorPanel = nullptr;   // o painel existe (dono: main)

bool gInspectorFrame = false;        // a janela do Inspector esta aberta neste quadro

editor::sui::Box gInspectorOrigin;   // canto do bloco SpriteUI na tela (preenchido no quadro)

editor::sui::Box gInspectorVisible;  // parte do bloco que cabe na janela (a janela rola e corta)

namespace {
editor::sui::Box gProfilerRect;       // area de conteudo da janela dockavel Profiler
bool gProfilerExportRequested = false;
bool gProfilerExportActive = false;
std::string gProfilerExportStatus;

}  // namespace

bool gDockSaveRequested = false;   // Janela > Salvar layout: o host salva no proximo quadro

editor::sui::Box gInspectorBody{}, gSettingsBody{}, gCodingBody{};   // corpo (abaixo do cabecalho) da moldura SpriteUI neste quadro

editor::sui::Box framedBody(editor::framed::Chrome* chrome, bool shown, int winW, int winH, float w, float h) {
  if (!chrome) return {};
  if (!shown) {
    chrome->hide();
    return {};
  }
  return chrome->prepare(static_cast<float>(winW), static_cast<float>(winH), w, h);
}

namespace {

// Clicar numa linha "[Nome] ..." seleciona o objeto Nome na cena (nome vazio: nada).
void selectObjectNamed(Editor& ed, const std::string& name) {
  if (name.empty()) return;
  const tool::Entity e = ed.findByName(name);
  if (ed.scene.world().alive(e)) ed.selected = e;
}

}  // namespace

editor::statusbar::Info statusBarInfo(Editor& ed) {
  editor::statusbar::Info info;
  info.api = ed.apiStatus;
  const double profAvg = ed.prof.displayAvgMs();
  info.frameMs = profAvg > 0.0 ? profAvg : tool::debug().lastFrameMs();
  info.scene = ed.sceneInfo.name;
  info.entities = ed.scene.world().liveCount();
  info.errors = tool::debug().count(tool::Severity::Error);
  info.warnings = tool::debug().count(tool::Severity::Warning);
  info.statusLine = editor::translateMessage(ed.statusLine);
  info.language = editor::I18n::get().code();
  if (ed.gpuDev) { info.shaderPending = ed.gpuDev->pendingShaderCompiles(); info.shaderDone = ed.gpuDev->doneShaderCompiles(); }
  return info;
}

void applyConsoleRequests(Editor& ed, const editor::console_panel::Requests& req) {
  if (req.clear) {
    ed.console.clear();
    ++ed.consoleSerial;
  }
  if (req.checkScripts) ed.checkAllScripts();
  if (!req.command.empty()) editor::consoleHostOf(ed).submitPanel(req.command);
  selectObjectNamed(ed, req.select);
}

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
