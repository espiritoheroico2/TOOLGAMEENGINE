// Janela Settings: estado de janela, tooltip, presets, snapshot Values, autoteste de layout e alvo das mudancas.
#include "editor_settings_internal.hpp"

bool gSettingsFrame = false;                     // a janela Configuracoes esta aberta neste quadro

editor::sui::Box gSettingsRect{};                // area da janela (faixa e conteudo), em pixels

editor::panel_router::PanelRouter gPanelRouter;  // quem recebe ponteiro quando paineis SpriteUI se sobrepoem

editor::press_owner::PressOwner gPressOwner;     // clique tomado por menu/lista/aba/janela nao atravessa para a Scene/Game

bool TooltipLayer::draw(SDL_Renderer* renderer, float w, float h, editor::tooltip::Tooltip* extra) {
  namespace SR = ToolEngine::SpriteUi::Rendering;
  canvas.clear();
  canvas.setFontScale(editor::ui_style::textScale());
  canvas.setTextZ(0.99f);
  // Q-198: rotulos cortados com "..." (Canvas::addTextTip) viram alvos do mesmo balao, com o texto inteiro.
  editor::tooltip::overflow().flush([&](float x, float y, float rw, float rh, const char* t) {
    tip.target(x, y, rw, rh, t);
  });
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

namespace formrow {

Row Head(std::string text) { Row r; r.kind = RowKind::Heading; r.label = std::move(text); return r; }

Row Note(std::string text) { Row r; r.kind = RowKind::Note; r.label = std::move(text); return r; }

Row Dim(std::string text) { Row r; r.kind = RowKind::Note; r.note = std::move(text); return r; }

Row Slide(int id, std::string label, float value, float lo, float hi, bool asInt,
                 std::string note, bool enabled) {
  Row r; r.kind = RowKind::Slider; r.id = id; r.label = std::move(label); r.value = value; r.lo = lo; r.hi = hi;
  r.isInt = asInt; r.note = std::move(note); r.enabled = enabled; return r;
}

Row Toggle(int id, std::string label, bool on, bool enabled) {
  Row r; r.kind = RowKind::Check; r.id = id; r.label = std::move(label); r.on = on; r.enabled = enabled; return r;
}

Row Check(int id, std::string label, bool on, bool enabled) { return Toggle(id, std::move(label), on, enabled); }

Row Drop(int id, std::string label, std::vector<std::string> options, int index, bool enabled) {
  Row r; r.kind = RowKind::Dropdown; r.id = id; r.label = std::move(label); r.options = std::move(options); r.index = index;
  r.enabled = enabled; return r;
}

Row Radio(int id, std::string label, std::vector<std::string> options, int index) {
  Row r; r.kind = RowKind::Radio; r.id = id; r.label = std::move(label); r.options = std::move(options); r.index = index; return r;
}

Row Btn(int id, std::string label, bool enabled) {
  Row r; r.kind = RowKind::Button; r.id = id; r.label = std::move(label); r.enabled = enabled; return r;
}

Row Txt(int id, std::string label, std::string text) {
  Row r; r.kind = RowKind::Text; r.id = id; r.label = std::move(label); r.text = std::move(text); return r;
}

std::string channel(const char* key, const char* c) { return std::string(editor::T(key)) + " (" + c + ")"; }

}  // namespace formrow

bool gSsrRecvOpen = false, gSsrEmitOpen = false, gRtLayersOpen = false;

std::string gSndNewChannelName = "Voice";

TagsFormState gTagsForm;

ConfigFormState gCfgForm;

namespace {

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

// Arquivo escolhido no dialogo nativo ([Edit config]); o SDL responde em outra thread, entao entra sob trava.
std::mutex& cfgPickMutex() { static std::mutex m; return m; }
std::string& cfgPickPath() { static std::string p; return p; }

}  // namespace

void openConfigPicker(editor::Editor& ed) {
  static std::string startDir;   // precisa viver ate o dialogo responder
  startDir = editor::config_preset::folder(ed.project.root.string()) + "/";
  static const SDL_DialogFileFilter filters[] = {{"Config (*.json)", "json"}};
  SDL_ShowOpenFileDialog([](void*, const char* const* files, int) {
    if (files && files[0]) {
      std::lock_guard<std::mutex> lk(cfgPickMutex());
      cfgPickPath() = files[0];
    }
  }, nullptr, nullptr, filters, 1, startDir.c_str(), false);
}

void applyPendingConfigPick(editor::Editor& ed) {
  std::string path;
  {
    std::lock_guard<std::mutex> lk(cfgPickMutex());
    path.swap(cfgPickPath());
  }
  if (path.empty()) return;
  std::string err;
  if (editor::config_preset::load(path, ed.sceneInfo, err)) {
    ed.settingsDirty = true;
    ed.requestFrame();
    gCfgForm.name = std::filesystem::path(path).stem().string();
    gCfgForm.msg = std::string(editor::T("Loaded")) + ": " + gCfgForm.name;
  } else {
    gCfgForm.msg = std::string(editor::T("Could not load")) + ": " + err;
  }
}

std::string cfgPathForName(editor::Editor& ed) {
  const std::string clean = editor::config_preset::sanitizeName(gCfgForm.name);
  if (clean.empty()) return {};
  return (std::filesystem::path(editor::config_preset::folder(ed.project.root.string())) / (clean + ".json")).string();
}

editor::GlobalLight* settingsSunLight(editor::Editor& ed) {
  tool::Entity sun;
  ed.scene.world().each<editor::GlobalLight>([&](tool::Entity e, editor::GlobalLight&) {
    if (!ed.scene.world().alive(sun)) sun = e;
  });
  return ed.scene.world().alive(sun) ? ed.scene.world().get<editor::GlobalLight>(sun) : nullptr;
}

namespace settings_controller_detail {

namespace {

// Cache local de imagens de Assets (equivalente a assetsOfKind(..., Image) para manter o header autossuficiente).
// Reescaneia apenas quando o diretorio do projeto muda ou quando assetsRevision() muda (touchAssets() na criacao/importacao/remocao).
const std::vector<std::string>& cachedImageAssets(const editor::Editor& ed) {
  struct Cache { unsigned rev = ~0u; std::string root; std::vector<std::string> list; };
  static Cache c;
  const std::string root = ed.project.assetsDir().string();
  if (c.rev == editor::assetsRevision() && c.root == root) return c.list;
  c.rev = editor::assetsRevision();
  c.root = root;
  c.list.clear();
  std::error_code ec;
  if (!std::filesystem::exists(ed.project.assetsDir(), ec)) return c.list;
  for (auto& e : std::filesystem::recursive_directory_iterator(
           ed.project.assetsDir(), std::filesystem::directory_options::skip_permission_denied, ec)) {
    if (c.list.size() >= 500) break;
    if (e.is_regular_file(ec) && editor::kindOf(e.path(), false) == editor::AssetKind::Image) {
      c.list.push_back(ed.project.relative(e.path()));
    }
  }
  std::sort(c.list.begin(), c.list.end());
  return c.list;
}

}  // namespace

void fsrOutputSize(editor::Editor& ed, int& w, int& h) {
  if (!ed.fixedRes(w, h)) { w = 1920; h = 1080; }
}

}  // namespace settings_controller_detail

std::vector<std::string> skyFaceOptions(editor::Editor& ed, int face) {
  std::vector<std::string> opts{std::string(editor::T("(none)"))};
  const std::string cur = ed.sceneInfo.sky.face[face];
  const std::vector<std::string>& list = settings_controller_detail::cachedImageAssets(ed);
  opts.insert(opts.end(), list.begin(), list.end());
  if (!cur.empty() && std::find(list.begin(), list.end(), cur) == list.end()) opts.push_back(cur);
  return opts;
}

void syncTextureCompression(editor::Editor& ed) {
  ed.lib.setTextureCompression(ed.apiChoice == 0 ? editor::texture_cache::Mode::Off : ed.projSettings.textureMode);
}

namespace {

// ======================================================================================================
// 4. Construtores de linhas das secoes (add*Rows)
// ======================================================================================================

// Linhas do topo de Settings: Edit config, Config Name, Save e Delete.
void addConfigRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  (void)ed;
  rows.push_back(Head(T("Configuration presets")));
  rows.push_back(Btn(kCfgEdit, T("Edit config")));
  rows.push_back(Txt(kCfgName, T("Config Name:"), gCfgForm.name));
  rows.push_back(Btn(kCfgSave, T("Save")));
  rows.push_back(Btn(kCfgDelete, gCfgForm.arm.Armed(kCfgDelete) ? T("Confirm delete?") : T("Delete")));
  if (!gCfgForm.msg.empty()) rows.push_back(Dim(gCfgForm.msg));
}

void fillAndroidSettingsRows(editor::Editor& ed, editor::settings_panel::Values& v, bool needAndroid, bool needGfx) {
  namespace smod = ::editor::settings_model;
  v.exportPlatform = ed.projSettings.exportPreset.platform;
  if (v.exportPlatform != smod::kAndroidPlatformIndex) return;
  if (needAndroid) addAndroidRows(ed, v.form[smod::kTabAndroid]);
  if (needGfx) addAndroidGraphicsRows(ed, v.form[smod::kTabGraphicsAndroid]);
}

}  // namespace

editor::settings_panel::Values settingsValues(editor::Editor& ed,
                                                     const editor::settings_panel::SettingsPanel* panel) {
  using editor::F;
  editor::settings_panel::Values v;
  auto& L = ed.sceneInfo.render.lighting;
  v.tab = ed.settingsTab < 0 ? editor::settings_model::kTabGraphics
                             : std::clamp(ed.settingsTab, 0, editor::settings_model::kTabCount - 1);
  v.palette = static_cast<int>(editor::palette::activeIndex());
  {   // paleta Custom: cores-base (0..4) e tokens (5..12), cada um R, G, B
    const auto& c = editor::palette::custom();
    for (std::size_t k = 0; k < 13; ++k) {
      const editor::palette::Rgb& col = k < 5 ? c.base[k] : c.token[k - 5];
      v.customColor[k * 3] = col.r;
      v.customColor[k * 3 + 1] = col.g;
      v.customColor[k * 3 + 2] = col.b;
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
  if (need(smod::kTabOptimization)) v.form[smod::kTabOptimization] = [&] {
    editor::settings_form::Rows rows; addFsrRows(ed, rows); addOptimizingRows(ed, rows); addTextureRows(ed, rows); return rows;
  }();
  if (need(smod::kTabPhysics)) v.form[smod::kTabPhysics] = [&] { editor::settings_form::Rows rows; addPhysicsRows(ed, rows); return rows; }();
  if (need(smod::kTabSound)) v.form[smod::kTabSound] = [&] { editor::settings_form::Rows rows; addSoundRows(ed, rows); return rows; }();
  if (need(smod::kTabInterface)) v.form[smod::kTabInterface] = [&] {
    editor::settings_form::Rows rows; addConfigRows(ed, rows); addInterfaceExtraRows(ed, rows); return rows;
  }();
  if (need(smod::kTabLanguage)) v.form[smod::kTabLanguage] = [&] { editor::settings_form::Rows rows; addLanguageRows(ed, rows); return rows; }();
  if (need(smod::kTabProject)) {
    editor::settings_form::Rows& g = v.form[smod::kTabProject];
    addGameRows(ed, g);
    addTagsRows(ed, g);
    addProjectRows(ed, g);
  }
  if (need(smod::kTabExport)) v.form[smod::kTabExport] = [&] { editor::settings_form::Rows rows; addExportRows(ed, rows); return rows; }();
  if (need(smod::kTabPlatform)) v.form[smod::kTabPlatform] = [&] { editor::settings_form::Rows rows; addPlatformRows(ed, rows); return rows; }();
  fillAndroidSettingsRows(ed, v, need(smod::kTabAndroid), need(smod::kTabGraphicsAndroid));
  if (need(smod::kTabRaytracing)) v.form[smod::kTabRaytracing] = [&] { editor::settings_form::Rows rows; addRaytracingRows(ed, rows); return rows; }();
  v.screen = ed.projSettings.screen;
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
  v.vsync = ed.vsync;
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

namespace {

using LayoutRows = editor::settings_form::Rows;
using editor::settings_form::RowKind;

std::vector<std::string> layoutHeads(const LayoutRows& rows) {
  std::vector<std::string> h;
  for (const auto& r : rows) if (r.kind == RowKind::Heading) h.push_back(r.label);
  return h;
}

int layoutIndexOfId(const LayoutRows& rows, int id) {
  for (std::size_t i = 0; i < rows.size(); ++i)
    if (rows[i].id == id && rows[i].kind != RowKind::Heading && rows[i].kind != RowKind::Note) return static_cast<int>(i);
  return -1;
}

int layoutIndexOfHead(const LayoutRows& rows, const char* label) {
  for (std::size_t i = 0; i < rows.size(); ++i)
    if (rows[i].kind == RowKind::Heading && rows[i].label == label) return static_cast<int>(i);
  return -1;
}

bool layoutHasLabel(const LayoutRows& rows, const char* label) {
  for (const auto& r : rows) if (r.label == label) return true;
  return false;
}

// Quality, Raytracing e Optimization: grupos na ordem certa e o preset de cada uma.
void checkQualityLayout(const editor::settings_panel::Values& v, const editor::SelfTestCheck& check) {
  namespace smod = ::editor::settings_model;
  const auto& quality = v.form[smod::kTabQuality];
  const auto& rt = v.form[smod::kTabRaytracing];
  const auto& opt = v.form[smod::kTabOptimization];
  check(layoutHeads(quality) == std::vector<std::string>{"Graphics preset", "Preset RayTracing", "Light Prism: quality"},
        "Settings layout: Quality has the groups Graphics preset, Preset RayTracing and Light Prism: quality, in this order");
  check(layoutIndexOfId(quality, kOptGraphicsPreset) >= 0 &&
            layoutIndexOfId(quality, kRtPreset) > layoutIndexOfId(quality, kOptGraphicsPreset) &&
            layoutIndexOfId(quality, kLitTier) > layoutIndexOfId(quality, kRtPreset) &&
            layoutIndexOfId(quality, kLitRenderPath) > layoutIndexOfId(quality, kLitTier),
        "Settings layout: Quality holds the Graphics preset, RT preset, Light Prism quality and Renderer combos in order");
  check(layoutIndexOfId(opt, kOptGraphicsPreset) < 0 && layoutIndexOfHead(opt, "Graphics preset") < 0,
        "Settings layout: Optimization And Tools no longer has the Graphics preset");
  check(layoutIndexOfId(rt, kRtPreset) < 0 && layoutIndexOfHead(rt, "Preset") < 0,
        "Settings layout: Raytracing no longer has the preset group");
  check(!rt.empty() && rt.front().kind == RowKind::Note,
        "Settings layout: Raytracing still starts with the GPU status line");
}

// Light, Shadows e Advanced Light: cada opcao numa aba so, e nenhuma some ao reorganizar.
void checkLightShadowLayout(editor::Editor& ed, const editor::settings_panel::Values& v, const editor::SelfTestCheck& check) {
  namespace smod = ::editor::settings_model;
  const auto& light = v.form[smod::kTabLight];
  const auto& shadows = v.form[smod::kTabShadows];
  const auto& adv = v.form[smod::kTabAdvancedLight];
  check(layoutIndexOfId(light, kLitTier) < 0 && layoutIndexOfId(shadows, kLitTier) < 0,
        "Settings layout: Light and Shadows no longer have the quality preset combo");
  std::vector<std::string> wantLightHeads{"Sun (Global Light)", "Ambient and exposure", "Point and spot lights", "Light clusters (Light Prism)"};
  if (ed.sceneInfo.twoD) wantLightHeads.insert(wantLightHeads.begin(), "Background (2D scene)");
  check(layoutHeads(light) == wantLightHeads, "Settings layout: Light has the expected groups in order");
  check(layoutHeads(shadows) == std::vector<std::string>{"Sun shadows", "Shadow quality (Light Prism)", "Point and spot shadows", "Ambient Occlusion (GTAO / SSAO)"},
        "Settings layout: Shadows has the expected groups in order");
  const int shadowAoIds[] = {kLitSunShadow, kLitShadows, kLitShadowDistance, kLitSplitLambda, kLitBlend, kLitCasterExt, kLitDepthBias,
                             kLitNormalBias, kLitSnap, kLitCascades, kLitShadowRes, kLitPcf, kLitPointShadowLights, kLitPointShadowRes,
                             kLitSsao, kLitAoMethod, kLitSsaoKernel, kLitSsaoRadius, kLitSsaoBias, kLitSsaoPower};
  bool noShadowAoInLightOrAdv = true;
  for (int id : shadowAoIds) {
    if (layoutIndexOfId(light, id) >= 0 || layoutIndexOfId(adv, id) >= 0) noShadowAoInLightOrAdv = false;
  }
  check(noShadowAoInLightOrAdv, "Settings layout: no shadow or AO row remains in Light or Advanced Light");
  check(layoutIndexOfId(shadows, kLitAoMethod) >= 0, "Settings layout: kLitAoMethod is in Shadows");
  check(layoutIndexOfId(adv, kVolDustSpeed) >= 0, "Settings layout: kVolDustSpeed is in Advanced Light");
  const int alwaysIds[] = {kLitCustom, kLitCascades, kLitShadowRes, kLitPcf, kLitMaxLightsCluster, kLitIndicesCluster, kLitAutoRadius,
                           kLitMaxPoint, kLitMaxSpot, kLitShadows, kLitShadowDistance, kLitSplitLambda, kLitBlend, kLitCasterExt,
                           kLitDepthBias, kLitNormalBias, kLitSnap, kLitPointShadowLights, kLitPointShadowRes, kLitAmbient, kLitPreExposure,
                           kLitSsr, kLitSsrStrength, kLitSsrSteps, kLitSsrMaxDist, kLitSsrThickness, kLitSsrRoughCutoff, kLitSsrBlur,
                           kLitSsrIgnoreCullDist, kVol, kVolIntensity, kVolDistance, kVolDensity, kVolAnisotropy, kVolDust, kVolDustScale,
                           kVolDustSpeed, kVolSteps, kVolMotes, kVolMotesDensity, kVolMotesSize, kVolMotesSpeed, kVolMotesBrightness, kVolViewDist, kGiDenoise, kLitAoDenoise,
                           kGi, kGiIntensity, kGiMinAmbient, kGiSpacing, kGiDebug,
                           kGiPreset, kGiGridRes, kGiRays, kGiBudget, kGiFrameRays, kGiHysteresis, kGiNormalBias, kGiViewBias, kGiVisSharp, kGiDebugMode,
                           kLitSsao, kLitAoMethod,
                           kLitSsaoKernel, kLitSsaoRadius, kLitSsaoBias, kLitSsaoPower, kLitSssPrismatic, kLitSssOpen};
  bool allPresent = true;
  for (int id : alwaysIds) {
    if (layoutIndexOfId(light, id) < 0 && layoutIndexOfId(shadows, id) < 0 && layoutIndexOfId(adv, id) < 0) allPresent = false;
  }
  if (settingsSunLight(ed)) {
    const int sunIds[] = {kLitSunR, kLitSunG, kLitSunB, kLitSunIntensity, kLitSunAzimuth, kLitSunElevation,
                          kLitAmbR, kLitAmbG, kLitAmbB, kLitSunShadow};
    for (int id : sunIds) {
      if (layoutIndexOfId(light, id) < 0 && layoutIndexOfId(shadows, id) < 0) allPresent = false;
    }
  }
  check(allPresent, "Settings layout: every option from Light, Shadows and Advanced Light is present");
  check(!layoutHasLabel(light, formrow::channel("Light color", "A").c_str()),
        "Settings layout: the sun has no alpha slider (the render ignores it)");
  check(layoutHasLabel(shadows, "Enable shadows light prism"),
        "Settings layout: the light prism shadows toggle is named Enable shadows light prism");
}

// Advanced Light (grupo SSP) e o fim de Optimization And Tools (compressao de textura).
void checkAdvancedAndOptLayout(const editor::settings_panel::Values& v, const editor::SelfTestCheck& check) {
  namespace smod = ::editor::settings_model;
  const auto& adv = v.form[smod::kTabAdvancedLight];
  const auto& opt = v.form[smod::kTabOptimization];
  check(layoutIndexOfHead(adv, "World Subsurface Prismatic (SSP)") >= 0,
        "Settings layout: Advanced Light names the SSP group World Subsurface Prismatic (SSP)");
  const auto optHeads = layoutHeads(opt);
  check(!optHeads.empty() && optHeads.back() == "Texture compression",
        "Settings layout: Texture compression is the last group of Optimization And Tools");
  check(layoutHasLabel(opt, "Compression mode") && layoutHasLabel(opt, "Compress on export") && layoutHasLabel(opt, "Recompress all textures"),
        "Settings layout: the texture compression options exist");
}

}  // namespace

void selfTestSettingsLayout(editor::Editor& ed, const editor::SelfTestCheck& check) {
  const editor::settings_panel::Values v = settingsValues(ed);
  checkQualityLayout(v, check);
  checkLightShadowLayout(ed, v, check);
  checkAdvancedAndOptLayout(v, check);
}

void SettingsEditorTarget::setPalette(int i) {
  editor::palette::activeIndex() = static_cast<std::size_t>(std::clamp(i, 0, static_cast<int>(editor::palette::kCustomIndex)));
  ed.settingsDirty = true;
  ed.requestFrame();   // tema novo: todas as janelas se repintam no proximo quadro
}

void SettingsEditorTarget::setCustomColor(int index, float value) {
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

void SettingsEditorTarget::setThemeFile(int i) {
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

void SettingsEditorTarget::setShadowQuality(int i) {
  auto& L = ed.sceneInfo.render.lighting;
  L.shadowMapResolution = ::editor::settings_model::ShadowResolution(i);
  L.custom = true;
  ed.settingsDirty = true;
}

void SettingsEditorTarget::setChunkCacheMax(int value) {
  ed.chunkCacheMax = ::editor::settings_model::ClampChunkCacheSize(value);
  ed.settingsDirty = true;
}

void SettingsEditorTarget::setButtonRadius(float value) {
  editor::ui_style::buttonRadius() = ::editor::settings_model::ClampButtonRadius(value);
  ed.settingsDirty = true;
}

void SettingsEditorTarget::setWindowRadius(float value) {
  editor::ui_style::windowRadius() = ::editor::settings_model::ClampWindowRadius(value);
  ed.settingsDirty = true;
}

void SettingsEditorTarget::setForm(int id, float value, bool on, int index, const std::string& text) { applyFormRequest(ed, id, value, on, index, text); }

void SettingsEditorTarget::setTextScale(float value) {
  editor::ui_style::textSetting() = editor::free_values::ClampTypedTextScale(value);   // digitado vale de 0.5 a 4 (o slider arrasta de 0.8 a 1.6)
  editor::ui_style::refreshScale();
  ed.settingsDirty = true;
}

void SettingsEditorTarget::setInterfaceScale(float value) {
  ed.theme.scale = ::editor::settings_model::ClampInterfaceScale(value);
  editor::ui_style::interfaceFactor() = ed.theme.scale / editor::Theme::kDefaultScale;
  editor::ui_style::refreshScale();
  ed.settingsDirty = true;
}

void SettingsEditorTarget::setIdleRendering(bool on) {
  ed.idleRendering = on;
  ed.settingsDirty = true;
}
