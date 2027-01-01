// Janela Settings: construtores das linhas de cada secao (add*Rows).
#include "editor_settings_internal.hpp"
#include "settings_render_status.hpp"

void addGameRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  using editor::F;
  rows.push_back(Head(T("Grid and gizmos")));
  rows.push_back(Check(kGameGridScene, T("Show grid in the Scene window"), ed.showGridScene));
  rows.push_back(Check(kGameGridGame, T("Show grid in the Game window"), ed.showGridGame));
  rows.push_back(Check(kGameGizmos, T("Show gizmos (cameras, lights, sounds)"), ed.showGizmos));
  std::vector<std::string> styles;
  for (const char* n : editor::kSelectionStyleNames) styles.emplace_back(T(n));
  rows.push_back(Drop(kGameSelOutline, T("Selected object in the Scene"), styles, static_cast<int>(ed.selectionStyle)));
  rows.push_back(Dim(T("The grid is an editor aid: it only appears in the Game window if you turn it on here.")));
  rows.push_back(Head(T("Game screen")));
  namespace gs = ::editor::settings_model;
  std::vector<std::string> shapes;
  for (const char* n : gs::kScreenShapeNames) shapes.emplace_back(T(n));
  rows.push_back(Drop(kGameShape, T("Screen shape"), shapes, ed.projSettings.screen.shape));
  rows.push_back(Dim(T(ed.projSettings.screen.resMode == gs::kResolutionCustom
      ? "The custom resolution sets the shape. Pick another Game resolution to use this option."
      : "16:9 and 16:10 are computer screens; 9:16 is a phone held upright. Saved with the project, so the exported game uses it too.")));
  rows.push_back(Head(T("Split screen")));
  std::vector<std::string> three, four;
  for (const char* n : gs::kSplitThreeNames) three.emplace_back(T(n));
  for (const char* n : gs::kSplitFourNames) four.emplace_back(T(n));
  rows.push_back(Drop(kGameSplit, T("Two players"),
                      {std::string(T("Vertical split (side by side)")), std::string(T("Horizontal split (top / bottom)"))},
                      ::editor::settings_model::SplitIndex(ed.sceneInfo.splitVertical)));
  rows.push_back(Drop(kGameSplit3, T("Three players"), three, ed.sceneInfo.splitThree));
  rows.push_back(Drop(kGameSplit4, T("Four players"), four, ed.sceneInfo.splitFour));
  rows.push_back(Dim(T("The main camera is player 1. Give the 'SplitScreen' tag to the cameras of the other players (up to 4 on screen). Saved with the scene.")));
  rows.push_back(Check(kGameSplitFill, T("Fill each part (no black bars)"), ed.sceneInfo.splitFill));
  rows.push_back(Dim(T("Each camera renders into its whole half, so a 16:9 resolution no longer leaves black bars. The camera keeps its vertical field of view; the sides are cropped.")));
  rows.push_back(Dim(T("Off: the whole camera image fits the half, with black bars when the proportions differ.")));
  rows.push_back(Head(T("Skybox")));
  rows.push_back(Check(kGameSkyEnabled, T("Skybox (6 images)"), ed.sceneInfo.sky.enabled));
  if (ed.sceneInfo.sky.enabled) {
    for (int i = 0; i < 6; ++i) {   // um combo por lado do cubo; "(none)" = cor solida
      const auto opts = skyFaceOptions(ed, i);
      const std::string cur = ed.sceneInfo.sky.face[i];
      int idx = 0;
      for (std::size_t k = 1; k < opts.size(); ++k) {
        if (opts[k] == cur) { idx = static_cast<int>(k); break; }
      }
      rows.push_back(Drop(kGameSkyFace0 + i, T(editor::kSkyFaceNames[static_cast<std::size_t>(i)]), opts, idx));
    }
    rows.push_back(Slide(kGameSkyRed, channel("Solid color (sides without image)", "R"), ed.sceneInfo.sky.solid[0], 0.f, 1.f));
    rows.push_back(Slide(kGameSkyGreen, channel("Solid color (sides without image)", "G"), ed.sceneInfo.sky.solid[1], 0.f, 1.f));
    rows.push_back(Slide(kGameSkyBlue, channel("Solid color (sides without image)", "B"), ed.sceneInfo.sky.solid[2], 0.f, 1.f));
    // Sem linha de alfa: skybox.hpp nao usa o alfa da cor solida (tirado da tela por nao ter efeito).
    rows.push_back(Dim(T("Each side shows its image in the direction you look at. Used by the Scene and Game views; 2D cameras have no skybox.")));
  }
  rows.push_back(Head(T("Audio")));
  using Out = tool::AudioSystem::Output;
  const Out out = ed.audio.output();
  rows.push_back(Note(F("Audio output: %s",
                        out == Out::Closed ? "starts on Play" : out == Out::Opening ? "opening" : out == Out::Ready ? "ready" : "not available")));
}

void addQualityRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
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
  rows.push_back(Drop(kLitTier, T("Quality preset"),
                      {std::string(T("Mobile")), std::string(T("Low")), std::string(T("Medium")), std::string(T("High"))},
                      L.tier));
  rows.push_back(Drop(kLitRenderPath, T("Renderer"),
                      {std::string(T("Forward")), std::string(T("Forward+")),
                       std::string(T("Deferred")), std::string(T("Prism+"))},
                      std::clamp(static_cast<int>(L.renderPath), 0, 3)));
  rows.push_back(Dim(T("Forward: single-pass lights. Forward+: clustered lights (default). Deferred: G-Buffer multi-pass. Prism+: Light Prism hybrid pipeline.")));
}

void addFsrRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  using editor::F;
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
  if (fgOk) {   // A13 / Lei 5: oculta controle de Frame Generation quando nao suportado
    rows.push_back(Toggle(kOptFrameGen, T("Frame generation (FSR 3.1)"), r.frameGen, fgOk));
  }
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
    settings_controller_detail::fsrOutputSize(ed, ow, oh);
    const float s = ed.renderScaleNow();
    const int rw = std::max(1, static_cast<int>(static_cast<float>(ow) * s));
    const int rh = std::max(1, static_cast<int>(static_cast<float>(oh) * s));
    rows.push_back(Note(F("Render %dx%d -> %dx%d", rw, rh, ow, oh)));
  }
  rows.push_back(Dim(T("While FSR is on, the render scale comes from the quality mode.")));
}

void addInterfaceExtraRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  rows.push_back(Head(T("Interface")));
  rows.push_back(Slide(kOptUiScale, T("UI scale"), ed.theme.scale,
                       ::editor::settings_model::kInterfaceScaleMin, ::editor::settings_model::kInterfaceScaleMax));
  rows.push_back(Toggle(kOptIdle, T("Idle rendering"), ed.idleRendering));
  rows.push_back(Toggle(kOptUiAnim, T("UI animations"), editor::uianim::enabled()));
}

void addOptimizingRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  const auto& r = ed.sceneInfo.render;
  rows.push_back(Head(T("Performance & Culling")));
  rows.push_back(Toggle(kLitFrustum, T("Frustum culling"), r.frustumCull));
  const int occIdx = (r.occlusionMode == "off" || !r.occlusionCull) ? 2 : (r.occlusionMode == "cpu" ? 1 : 0);
  rows.push_back(Drop(kOptOccMode, T("Occlusion culling (Hi-Z / CPU)"),
                      {std::string(T("GPU Hi-Z")), std::string(T("CPU software")), std::string(T("Off"))}, occIdx));
  rows.push_back(Slide(kLitDrawDistance, T("Draw distance (m, 0 = auto 8 km)"), r.drawDistance, 0.f, 20000.f, true));
  rows.push_back(Head(T("Buffers & Mesh Cache")));
  rows.push_back(Slide(kOptChunkCache, T("Mesh chunk cache"), static_cast<float>(ed.chunkCacheMax),
                       static_cast<float>(::editor::settings_model::kChunkCacheMin),
                       static_cast<float>(::editor::settings_model::kChunkCacheMax), true));
  rows.push_back(Head(T("Mesh simplification (LOD & ECS)")));
  rows.push_back(Check(kOptSimplify, T("Simplify distant meshes"), ed.simplifyFar));
  rows.push_back(Slide(kOptSimplifyDist, T("Simplify beyond (m)"), ed.simplifyDistance,
                       ::editor::settings_model::kSimplifyDistanceMin, ::editor::settings_model::kSimplifyDistanceMax));
  rows.push_back(Slide(kOptSimplifyAmount, T("Faces removed"), ed.simplifyAmount,
                       0.f, ::editor::settings_model::kSimplifyAmountMax));
}

void addTextureRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  using editor::F;
  auto tip = [](Row r, const char* key) { r.tip = key; return r; };
  rows.push_back(Head(T("Texture compression")));
  rows.push_back(tip(Radio(kTexMode, T("Compression mode"), {T("Off"), T("Quality (BC7)"), T("Memory (BC1)")}, static_cast<int>(ed.projSettings.textureMode)),
                     "Quality uses 4x less video memory than the original image. Memory uses 8x less, with visible loss; transparent images and normal maps stay in BC7. Gray maps use BC4 (8x less) in both."));
  rows.push_back(tip(Check(kTexOnExport, T("Compress on export"), ed.projSettings.exportPreset.compressAssets),
                     "The exported game opens with the textures already compressed. With the mode Off, the export uses Quality."));
  rows.push_back(tip(Btn(kTexRecompress, T("Recompress all textures"), ed.lib.compressingTextures()),
                     "Use it if a texture looks wrong. Deletes the compressed copies and makes them again from the original images, which are never changed."));
  if (const auto left = ed.lib.texturesCompressing()) rows.push_back(Note(F("Compressing textures: %d left", static_cast<int>(left))));
}

void addLanguageRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  using editor::F;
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
  if (i18n.code() != "en")
    rows.push_back(Dim(F("%zu of %zu phrases seen so far are translated in this language.", i18n.translatedCount(), i18n.phraseCount())));
  else
    rows.push_back(Dim(T("Base language (English): nothing to translate.")));
  rows.push_back(Head(T("Create or edit a pack")));
  rows.push_back(Note(F("Packs are JSON files in the '%s' folder. Untranslated phrases appear in English.", i18n.dir().c_str())));
  rows.push_back(Btn(kLangReload, T("Reload packs")));
  rows.push_back(Btn(kLangExport, T("Export template")));
  if (!ed.langStatus.empty()) rows.push_back(Dim(ed.langStatus));
}

void addPhysicsRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  using editor::F;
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

void addLightRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  using editor::F;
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
  if (const editor::GlobalLight* g = settingsSunLight(ed)) {
    rows.push_back(Slide(kLitSunR, channel("Light color", "R"), g->color[0], 0.f, 1.f));
    rows.push_back(Slide(kLitSunG, channel("Light color", "G"), g->color[1], 0.f, 1.f));
    rows.push_back(Slide(kLitSunB, channel("Light color", "B"), g->color[2], 0.f, 1.f));
    rows.push_back(Slide(kLitSunIntensity, T("Intensity"), g->intensity, 0.f, 20.f));
    rows.push_back(Slide(kLitSunAzimuth, T("Direction (azimuth)"), g->azimuth, 0.f, 360.f, false, F("%.0f deg", g->azimuth)));
    rows.push_back(Slide(kLitSunElevation, T("Height (elevation)"), g->elevation, -10.f, 90.f, false, F("%.0f deg", g->elevation)));
    rows.push_back(Slide(kLitAmbR, channel("Ambient light", "R"), g->ambient[0], 0.f, 1.f));
    rows.push_back(Slide(kLitAmbG, channel("Ambient light", "G"), g->ambient[1], 0.f, 1.f));
    rows.push_back(Slide(kLitAmbB, channel("Ambient light", "B"), g->ambient[2], 0.f, 1.f));
  } else {
    rows.push_back(Dim(T("No Global Light in this scene (Hierarchy > + Create > Global Light).")));
  }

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

// De onde sai a sombra do sol. So no renderizador por GPU: o de CPU nao tem o plano.
static void addSunStatus(editor::Editor& ed, editor::settings_form::Rows& rows) {
  if (ed.apiActive == 0) return;
  rows.push_back(formrow::Dim(editor::T(editor::settings_status::sunKey(ed.gpu.sunShadowPlan(), ed.sceneInfo.render.lighting.shadows))));
}

void addShadowsRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  using editor::F;
  auto& L = ed.sceneInfo.render.lighting;
  auto u32f = [](tool::u32 v) { return static_cast<float>(v); };
  rows.push_back(Dim(F("These settings belong to the scene '%s' and are saved with it.", ed.sceneInfo.name.c_str())));

  rows.push_back(Head(T("Sun shadows")));
  if (const editor::GlobalLight* g = settingsSunLight(ed)) {
    rows.push_back(Check(kLitSunShadow, T("Sun casts shadows"), g->castShadow));
  }
  rows.push_back(Check(kLitShadows, T("Enable shadows light prism"), L.shadows));
  addSunStatus(ed, rows);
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
  const bool canGtao = ed.apiActive != 0 && ed.gpuDev && ed.gpu.gtaoAvailable();
  rows.push_back(Check(kLitSsao, T("Ambient occlusion"), L.ssao));
  if (ed.apiActive != 0) {
    const auto& g = ed.gpu;
    rows.push_back(Dim(T(editor::settings_status::aoKey({g.gtaoActive(), g.ssaoActive() && !g.gtaoActive(), g.rtAoActive(), g.probeGiActive()}))));
  }
  rows.push_back(Drop(kLitAoMethod, T("Ambient occlusion method"),
                      {std::string(T("GTAO (half resolution)")), std::string(T("SSAO (full resolution)"))},
                      L.aoMethod, L.ssao && canGtao));
  if (!canGtao) rows.push_back(Dim(T("This graphics API only has SSAO.")));
  rows.push_back(Slide(kLitSsaoKernel, T("AO samples (8, 16 or 32)"), u32f(L.ssaoKernel), 8.f, 32.f, true, {}, L.ssao));
  rows.push_back(Slide(kLitSsaoRadius, T("AO radius (m)"), L.ssaoRadius, 0.05f, 3.f, false, {}, L.ssao));
  rows.push_back(Slide(kLitSsaoBias, T("AO bias (m)"), L.ssaoBias, 0.f, 0.2f, false, {}, L.ssao));
  rows.push_back(Slide(kLitSsaoPower, T("AO power (contrast)"), L.ssaoPower, 0.1f, 4.f, false, {}, L.ssao));
  rows.push_back(Slide(kLitAoDenoise, T("AO denoise (SSAO and GTAO)"), L.aoDenoise, 0.f, 20.f, false, {}, L.ssao));
}

void addAdvancedLightRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  using editor::F;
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
  rows.push_back(Slide(kVolViewDist, T("Lamp beams visible up to (m, 0 = no limit)"), L.volViewDist, 0.f, 250.f));
  rows.push_back(Slide(kVolDensity, T("Air density"), L.vol.density, 0.001f, 0.25f, false, {}, L.volumetric));
  rows.push_back(Slide(kVolAnisotropy, T("Directionality"), L.vol.anisotropy, -0.9f, 0.95f, false, {}, L.volumetric));
  rows.push_back(Slide(kVolDust, T("Dust amount"), L.volDust, 0.f, 1.f));
  rows.push_back(Slide(kVolDustScale, T("Dust scale"), L.volDustScale, 0.05f, 2.f, false, {}, L.volDust > 0.f));
  rows.push_back(Slide(kVolDustSpeed, T("Dust speed"), L.volDustSpeed, 0.f, 10.f, false, {}, L.volDust > 0.f));
  rows.push_back(Slide(kVolSteps, T("Beam steps (quality)"), u32f(L.volSteps), 8.f, 32.f, true));
  rows.push_back(Toggle(kVolMotes, T("Light beam motes"), L.volMotes));
  rows.push_back(Slide(kVolMotesDensity, T("Motes amount"), L.volMotesDensity, 0.f, 2.f, false, {}, L.volMotes));
  rows.push_back(Slide(kVolMotesSize, T("Motes size"), L.volMotesSize, 0.005f, 0.15f, false, {}, L.volMotes));
  rows.push_back(Slide(kVolMotesSpeed, T("Motes speed"), L.volMotesSpeed, 0.f, 3.f, false, {}, L.volMotes));
  rows.push_back(Slide(kVolMotesBrightness, T("Motes brightness"), L.volMotesBrightness, 0.f, 5.f, false, {}, L.volMotes));
  const int giRaysIdx = (L.probeGiRaysPerProbe <= 48u) ? 0
                      : (L.probeGiRaysPerProbe <= 80u ? 1
                      : (L.probeGiRaysPerProbe <= 112u ? 2
                      : (L.probeGiRaysPerProbe <= 192u ? 3 : 4)));
  const int giDbgMode = L.probeGiDebugMode != 0 ? std::clamp(L.probeGiDebugMode, 0, 2) : (L.probeGiDebug ? 1 : 0);
  rows.push_back(Head(T("Global illumination (Light Prism DDGI 2.0)")));
  rows.push_back(Check(kGi, T("Global illumination without ray tracing"), L.probeGi));
  rows.push_back(Drop(kGiPreset, T("GI quality preset"),
                      {T("Low"), T("Medium"), T("High"), T("Ultra"), T("Custom")},
                      std::clamp(L.probeGiPreset, 0, 4), L.probeGi));
  rows.push_back(Drop(kGiGridRes, T("Grid resolution"),
                      {T("16x8x16"), T("24x12x24"), T("32x12x32")},
                      std::clamp(L.probeGiGridPreset, 0, 2), L.probeGi));
  rows.push_back(Slide(kGiIntensity, T("Indirect light intensity"), L.probeGiIntensity, 0.f, 4.f, false, {}, L.probeGi));
  rows.push_back(Slide(kGiMinAmbient, T("Minimum ambient light"), L.probeGiMinAmbient, 0.f, 1.f, false, {}, L.probeGi));
  rows.push_back(Slide(kGiSpacing, T("Probe spacing (m)"), L.probeGiSpacing, 1.f, 4.f, false, {}, L.probeGi));
  rows.push_back(Check(kGiDualCascade, T("Dual cascade (near + far clipmap)"), L.probeGiDualCascade, L.probeGi));
  rows.push_back(Slide(kGiFarSpacing, T("Far cascade spacing (m)"), L.probeGiFarSpacing, 2.5f, 24.f, false, {}, L.probeGi && L.probeGiDualCascade));
  rows.push_back(Check(kGiMultiBounce, T("Multi-bounce irradiance feedback"), L.probeGiMultiBounce, L.probeGi));
  rows.push_back(Slide(kGiContactGi, T("Screen-space contact GI"), L.probeGiContactGi, 0.f, 1.f, false, {}, L.probeGi));
  rows.push_back(Drop(kGiRays, T("Rays per probe"), {T("32"), T("64"), T("96"), T("128"), T("256")}, giRaysIdx, L.probeGi));
  rows.push_back(Slide(kGiBudget, T("Probes / step budget"), u32f(L.probeGiBudget), 16.f, 512.f, true, {}, L.probeGi));
  rows.push_back(Slide(kGiFrameRays, T("Ray limit per frame"), u32f(L.probeGiFrameRays), 1024.f, 32768.f, true, {}, L.probeGi));
  if (L.probeGi) {
    const auto cost = editor::settings_status::giCost(L);
    rows.push_back(Dim(F("Cost: %u probes and %u rays per frame.", cost.probes, cost.rays)));
    if (cost.limited) rows.push_back(Dim(T("The ray limit is holding the probe budget back. Raise the limit for faster light, lower it for more FPS.")));
  }
  rows.push_back(Slide(kGiHysteresis, T("Temporal hysteresis"), L.probeGiHysteresis, 0.80f, 0.98f, false, {}, L.probeGi));
  rows.push_back(Slide(kGiDenoise, T("GI denoise (averages more frames)"), L.giDenoise, 0.f, 20.f, false, {}, L.probeGi));
  rows.push_back(Slide(kGiNormalBias, T("Normal bias scale"), L.probeGiNormalBiasScale, 0.25f, 2.5f, false, {}, L.probeGi));
  rows.push_back(Slide(kGiViewBias, T("View bias scale"), L.probeGiViewBiasScale, 0.25f, 2.5f, false, {}, L.probeGi));
  rows.push_back(Slide(kGiVisSharp, T("Visibility sharpness"), L.probeGiVisSharpness, 1.f, 64.f, false, {}, L.probeGi));
  rows.push_back(Check(kGiDebug, T("Debug: show GI probes"), giDbgMode != 0, L.probeGi));
  rows.push_back(Drop(kGiDebugMode, T("Debug visualization mode"),
                      {T("Off"), T("Irradiance"), T("Probe State")},
                      giDbgMode, L.probeGi));
  rows.push_back(Dim(T("Smaller spacing: more detail, shorter reach (16 probes around the camera).")));
  rows.push_back(Dim(T("With this on, ray-traced GI is not added (it would count the same light twice).")));
  rows.push_back(Head(T("World Subsurface Prismatic (SSP)")));
  rows.push_back(Check(kLitSssPrismatic, T("Subsurface Prismatic (stylized SSS)"), ed.sssCurve.enabled));
  rows.push_back(Btn(kLitSssOpen, T("Edit Subsurface curve")));
}

void addRaytracingRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  auto& L = ed.sceneInfo.render.lighting;
  auto u32f = [](tool::u32 v) { return static_cast<float>(v); };
  rows.push_back(Note(T(::editor::settings_model::RayTracingGpuStatusKey(ed.gpuDev && ed.gpuDev->supportsRayTracing()))));
  rows.push_back(Head(T("Ray tracing")));
  rows.push_back(Check(kLitRayTracing, T("Enable ray tracing"), L.rayTracing));
  rows.push_back(Drop(kLitRtBackend, T("RT backend"),
                      {T("Auto (DXR -> Light Prism GPU)"), T("Light Prism (GPU BVH)"), T("GPU DXR / Vulkan RayQuery"), T("Hybrid (DXR + Light Prism)")},
                      L.rtBackend, L.rayTracing));
  rows.push_back(Drop(kLitRtScale, T("RT resolution scale"),
                      {T("Full (100%)"), T("Half (50% - 4x faster)"), T("Quarter (25% - 16x faster)")},
                      L.rtScale, L.rayTracing));
  rows.push_back(Check(kLitRtDenoise, T("RT bilateral denoiser (edge-aware)"), L.rtDenoise, L.rayTracing));
  rows.push_back(Slide(kLitRtDenoiseStr, T("RT denoiser strength"), L.rtDenoiseStrength, 0.f, 20.f, false, {}, L.rayTracing && L.rtDenoise));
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
  addSunStatus(ed, rows);
  rows.push_back(Slide(kLitRtShadowDist, T("RT shadow distance (m)"), L.rtShadowDistance, 1.f, 200.f, false, {}, L.rayTracing && L.rtShadows));
  rows.push_back(Slide(kLitRtShadowSoft, T("RT shadow softness (rad)"), L.rtShadowSoftness, 0.f, 0.15f, false, {}, L.rayTracing && L.rtShadows));
  rows.push_back(Slide(kLitRtShadowSamples, T("RT shadow samples"), u32f(L.rtShadowSamples), 1.f, 8.f, true, {}, L.rayTracing && L.rtShadows));
  rows.push_back(Check(kLitRtLocalShadows, T("Ray-traced local shadows (Point/Spot)"), L.rtLocalShadows, L.rayTracing));
  rows.push_back(Head(T("Ambient occlusion")));
  rows.push_back(Check(kLitRtAo,
                       (L.rtAo && (L.ssao || L.probeGi))
                           ? T("Ray-traced ambient occlusion (Light Prism) - inactive: SSAO/GTAO or probe GI is on")
                           : T("Ray-traced ambient occlusion (Light Prism)"),
                       L.rtAo, L.rayTracing));
  rows.push_back(Slide(kLitRtAoRays, T("RT AO rays per pixel"), u32f(L.rtAoRays), 1.f, u32f(tool::kMaxRtAoRays), true, {}, L.rayTracing && L.rtAo));
  rows.push_back(Slide(kLitRtAoRadius, T("RT AO radius (m)"), L.rtAoRadius, 0.05f, 5.f, false, {}, L.rayTracing && L.rtAo));
  rows.push_back(Head(T("Reflections and illumination")));
  rows.push_back(Check(kLitRtRefl, T("Ray-traced reflections"), L.rtReflections, L.rayTracing));
  rows.push_back(Slide(kLitRtReflDist, T("RT reflection distance (m)"), L.rtReflectionDistance, 1.f, 200.f, false, {}, L.rayTracing && L.rtReflections));
  rows.push_back(Check(kLitRtGi,
                       (L.rtGi && L.probeGi) ? T("Ray-traced illumination (GI) - inactive: probe GI is on")
                                             : T("Ray-traced illumination (GI)"),
                       L.rtGi, L.rayTracing));
  rows.push_back(Slide(kLitRtGiRays, T("RT GI rays per pixel"), u32f(L.rtGiRays), 1.f, 16.f, true, {}, L.rayTracing && L.rtGi));
  rows.push_back(Slide(kLitRtGiDist, T("RT GI distance (m)"), L.rtGiDistance, 0.5f, 50.f, false, {}, L.rayTracing && L.rtGi));
}

void addPostRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  using editor::F;
  auto& r = ed.sceneInfo.render;
  auto& L = r.lighting;
  rows.push_back(Head(T("Tone mapping")));
  rows.push_back(Drop(kLitTonemapMode, T("Tone mapping"),
                      {std::string(T(::editor::settings_model::kTonemapModeNames[0])),
                       std::string(T(::editor::settings_model::kTonemapModeNames[1])),
                       std::string(T(::editor::settings_model::kTonemapModeNames[2]))},
                      ::editor::settings_model::ClampTonemapMode(L.tonemapMode)));
  rows.push_back(Head(T("Bloom & Atmospheric Fog")));
  rows.push_back(Check(kLitBloom, T("Bloom (glow of emissive objects)"), L.bloom));
  rows.push_back(Slide(kLitBloomStrength, T("Bloom strength"), L.bloomStrength, 0.f, 4.f, false, {}, L.bloom));
  rows.push_back(Check(kLitAerialFog, T("Aerial Perspective / Height Fog"), r.aerialFog.enabled));
  if (r.aerialFog.enabled) {
    rows.push_back(Slide(kLitAerialR, channel("Fog color", "R"), r.aerialFog.color.x, 0.f, 1.f));
    rows.push_back(Slide(kLitAerialG, channel("Fog color", "G"), r.aerialFog.color.y, 0.f, 1.f));
    rows.push_back(Slide(kLitAerialB, channel("Fog color", "B"), r.aerialFog.color.z, 0.f, 1.f));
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
    for (std::size_t i = 0; i < editor::kPostFxFields.size(); ++i) {
      const editor::PostFxField& f = editor::kPostFxFields[i];
      rows.push_back(Slide(kLitPostField + static_cast<int>(i), T(f.label), editor::postFxValue(f, p), f.lo, f.hi));
    }
    rows.push_back(Btn(kLitPostReset, T("Reset effect")));
  }
  rows.push_back(Dim(T("Applies to every camera. A camera can add to it or replace it (Inspector > Camera).")));
}

void addSoundRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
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
  rows.push_back(Head(T("PrincipiaSound Engine & Debug")));
  rows.push_back(Slide(kSndMaxVoices, T("Max simultaneous voices"), static_cast<float>(au.maxVoices), 16.f, 512.f, "%.0f"));
  rows.push_back(Check(kSndHrtf, T("3D spatialization (HRTF)"), au.hrtfEnabled));
  rows.push_back(Slide(kSndDoppler, T("Doppler factor"), au.dopplerFactor, 0.f, 4.f, "%.2f"));
  rows.push_back(Check(kSndReverb, T("Reverb (FDN)"), au.reverbEnabled));
  rows.push_back(Slide(kSndReverbWet, T("Reverb wet mix"), au.reverbWet, 0.f, 1.f, "%.2f"));
  rows.push_back(Slide(kSndReverbRoom, T("Reverb room size (RT60 s)"), au.reverbRoomSize, 0.1f, 10.f, "%.2f"));
  rows.push_back(Check(kSndLimiter, T("Limiter protection"), au.limiterEnabled));
  rows.push_back(Check(kSndDebugSources, T("Debug: show sound sources"), au.debugAudioSources));
}

void addExportRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  const auto& ex = ed.projSettings.exportPreset;
  std::vector<std::string> plats;
  for (const auto* p : editor::kExportPlatforms) plats.emplace_back(p);
  rows.push_back(Head(T("Export Preset")));
  rows.push_back(Drop(kExpPlatform, T("Target platform"), std::move(plats), ex.platform));
  rows.push_back(Txt(kExpAppName, T("Executable name"), std::string(ex.appName)));
  rows.push_back(Check(kExpCompress, T("Compress on export"), ex.compressAssets));
  rows.push_back(Check(kExpStrip, T("Strip editor data"), ex.stripEditorData));
  rows.push_back(Btn(kExpOpenWindow, T("Open Export Game window")));
}

void addPlatformRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  const auto& pl = ed.projSettings.platform;
  rows.push_back(Head(T("Platform & Runtime Storage")));
  rows.push_back(Check(kPlatDirectStorage, T("DirectStorage streaming"), pl.directStorage));
  rows.push_back(Check(kPlatShaderCache, T("Persistent GPU shader cache"), pl.shaderCache));
  rows.push_back(Dim(T("Saved in project.json for runtime and exported builds.")));
}

void addAndroidRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  const auto& an = ed.projSettings.android;
  rows.push_back(Head(T("Android Device & Runtime")));
  rows.push_back(Drop(kAndOrientation, T("Orientation"), {T("Auto"), T("Landscape"), T("Portrait")}, an.orientation));
  rows.push_back(Check(kAndSafeArea, T("Respect SafeArea"), an.respectSafeArea));
  rows.push_back(Slide(kAndDpiScale, T("DPI scale"), an.dpiScale, 0.5f, 2.0f));
  rows.push_back(Drop(kAndTexFormat, T("Mobile texture format"), {"ASTC", "ETC2"}, an.textureFormat));
  rows.push_back(Check(kAndAaudio, T("AAudio low latency"), an.aaudioLowLatency));
  rows.push_back(Dim(T("Visible only when Export target platform is Android (ARM64).")));
}

void addAndroidGraphicsRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  const auto& ag = ed.projSettings.androidGraphics;
  rows.push_back(Head(T("Android Graphics Preset")));
  rows.push_back(Drop(kAndGfxPreset, T("Mobile quality preset"), {T("Mobile Low"), T("Mobile Balanced"), T("Mobile High")}, ag.preset));
  rows.push_back(Slide(kAndGfxScale, T("Internal resolution scale"), ag.renderScale, 0.5f, 1.0f));
  rows.push_back(Check(kAndGfxSimpleShadows, T("Simplified shadows"), ag.simpleShadows));
  rows.push_back(Slide(kAndGfxMaxLights, T("Local lights limit"), static_cast<float>(ag.maxLocalLights), 0.f, 16.f, true));
  rows.push_back(Drop(kAndGfxAa, T("Mobile anti-aliasing"), {T("Off"), "FXAA", "MSAA 2x"}, ag.aaMode));
  rows.push_back(Check(kAndGfxDisableHeavy, T("Disable heavy RT/DDGI on mobile"), ag.disableHeavyGiRt));
  rows.push_back(Drop(kAndGfxTargetFps, T("Target FPS"), {"30 FPS", "60 FPS"}, ag.targetFps));
}

void addTagsRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  rows.push_back(Head(T("Built-in tags (used by the engine)")));
  for (auto& b : editor::kBuiltinTags) rows.push_back(Note(std::string(b.name) + "  -  " + T(b.meaning)));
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
    for (auto& b : editor::kBuiltinTags) names.push_back(b.name);
    rows.push_back(Drop(kTagTarget, T("Link to"), names, gTagsForm.target));
  }
  rows.push_back(Btn(kTagLink, T("Link")));
  rows.push_back(Head(T("All tags in this project")));
  for (tool::TagId i = 0; i < ed.scene.tags().size(); ++i) {
    const std::string name(ed.scene.tags().name(i));
    const bool builtin = editor::isBuiltinTag(name);
    std::size_t users = 0;
    ed.scene.world().eachAlive([&](tool::Entity e) { if (ed.scene.world().tagMask(e).test(i)) ++users; });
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

void addProjectRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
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
