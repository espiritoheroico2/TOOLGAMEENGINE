// Janela Settings: despacho dos pedidos das linhas (applyFormRequest).
#include "editor_settings_internal.hpp"

namespace settings_controller_detail {

namespace {

bool applyConfigFormRequest(editor::Editor& ed, int id, const std::string& text) {
  using editor::T;
  switch (id) {
    case kCfgEdit: openConfigPicker(ed); return true;
    case kCfgName: gCfgForm.name = text; return true;
    case kCfgSave: {
      std::string err;
      if (editor::config_preset::save(ed.project.root.string(), gCfgForm.name, ed.sceneInfo, err))
        gCfgForm.msg = std::string(T("Saved")) + ": " + editor::config_preset::sanitizeName(gCfgForm.name);
      else
        gCfgForm.msg = std::string(T("Could not save")) + ": " + err;
      return true;
    }
    case kCfgDelete: {
      const std::string path = cfgPathForName(ed);
      std::error_code ec;
      if (path.empty() || !std::filesystem::is_regular_file(path, ec)) {
        gCfgForm.msg = T("No config with that name");
        return true;
      }
      if (!gCfgForm.arm.Click(kCfgDelete)) return true;   // 1o clique: so arma (o botao passa a pedir confirmacao)
      std::string err;
      gCfgForm.msg = editor::config_preset::remove(path, err) ? std::string(T("Deleted")) + ": " + gCfgForm.name
                                                              : std::string(T("Could not delete")) + ": " + err;
      return true;
    }
    default: return false;
  }
}

// Divisao da tela para 2, 3 e 4 cameras: grava na cena, o mesmo lugar que o Inspector da camera usa.
bool applySplitRequest(editor::Editor& ed, int id, bool on, int index) {
  namespace gs = ::editor::settings_model;
  auto& s = ed.sceneInfo;
  if (id == kGameSplit) s.splitVertical = gs::SplitIsVertical(index);
  else if (id == kGameSplit3) s.splitThree = gs::ClampChoice(index, static_cast<int>(gs::kSplitThreeNames.size()));
  else if (id == kGameSplit4) s.splitFour = gs::ClampChoice(index, static_cast<int>(gs::kSplitFourNames.size()));
  else if (id == kGameSplitFill) s.splitFill = on;
  else return false;
  ed.settingsDirty = true;
  return true;
}

bool applyGameFormRequest(editor::Editor& ed, int id, float value, bool on, int index) {
  if (applySplitRequest(ed, id, on, index)) return true;
  switch (id) {
    case kGameGridScene: ed.showGridScene = on; ed.settingsDirty = true; return true;
    case kGameGridGame: ed.showGridGame = on; ed.settingsDirty = true; return true;
    case kGameGizmos: ed.showGizmos = on; ed.settingsDirty = true; return true;
    case kGameSelOutline: ed.selectionStyle = editor::styleAt(index); ed.settingsDirty = true; return true;
    case kGameShape:
      ed.projSettings.screen.shape = std::clamp(index, 0, ::editor::settings_model::kScreenShapeCount - 1);
      saveGameScreen(ed);
      return true;
    case kGameSkyEnabled: ed.sceneInfo.sky.enabled = on; ed.settingsDirty = true; return true;
    case kGameSkyRed: ed.sceneInfo.sky.solid[0] = value; ed.settingsDirty = true; return true;
    case kGameSkyGreen: ed.sceneInfo.sky.solid[1] = value; ed.settingsDirty = true; return true;
    case kGameSkyBlue: ed.sceneInfo.sky.solid[2] = value; ed.settingsDirty = true; return true;
    case kGameSkyAlpha: ed.sceneInfo.sky.solid[3] = std::clamp(value, 0.f, 1.f); ed.settingsDirty = true; return true;
    default: break;
  }
  if (id >= kGameSkyFace0 && id < kGameSkyFace0 + 6) {
    const int face = id - kGameSkyFace0;
    const auto opts = skyFaceOptions(ed, face);
    if (index < 0 || index >= static_cast<int>(opts.size())) return true;
    const std::string before = ed.sceneInfo.sky.face[face];
    if (index == 0) {
      ed.sceneInfo.sky.face[face][0] = 0;
    } else {
      editor::ser::copyStr(ed.sceneInfo.sky.face[face], sizeof ed.sceneInfo.sky.face[face], opts[static_cast<std::size_t>(index)]);
      ed.assignAsset(opts[static_cast<std::size_t>(index)]);
    }
    ed.lib.invalidate(before);
    ed.lib.invalidate(ed.sceneInfo.sky.face[face]);
    ed.settingsDirty = true;
    return true;
  }
  return false;
}

bool applyPhysicsFormRequest(editor::Editor& ed, int id, float value, bool on) {
  switch (id) {
    case kPhysEnabled: ed.sceneInfo.physics.enabled = on; return true;
    case kPhysGravX: ed.sceneInfo.physics.gravity[0] = value; return true;
    case kPhysGravY: ed.sceneInfo.physics.gravity[1] = value; return true;
    case kPhysGravZ: ed.sceneInfo.physics.gravity[2] = value; return true;
    case kPhysIterations: ed.sceneInfo.physics.solverIterations = static_cast<int>(value + 0.5f); return true;
    case kPhysStepHz: ed.sceneInfo.physics.stepHz = static_cast<int>(value + 0.5f); return true;
    case kPhysColliders: ed.sceneInfo.physics.drawColliders = on; return true;
    case kPhysSimRadius: ed.sceneInfo.physics.simRadius = value; return true;
    case kPhysSoftStep: ed.sceneInfo.physics.softStep = on; return true;
    case kPhysWarmStart: ed.sceneInfo.physics.warmStarting = on; return true;
    case kPhysIslands: ed.sceneInfo.physics.islands = on; return true;
    case kPhysInterp: ed.sceneInfo.physics.interpolation = on; return true;
    case kPhysContactHz:
      ed.sceneInfo.physics.contactHertz = value;
      ::editor::clampPhysicsSettings(ed.sceneInfo.physics);
      return true;
    case kPhysContactDamp:
      ed.sceneInfo.physics.contactDampingRatio = value;
      ::editor::clampPhysicsSettings(ed.sceneInfo.physics);
      return true;
    default: break;
  }
  if (id >= kPhysPreset0 && id < kPhysPreset0 + 7) {
    static const float kPresetG[7][3] = {
        {0, -9.81f, 0}, {0, -1.62f, 0}, {0, -3.71f, 0}, {0, 0, 0}, {9.81f, 0, 0}, {0, 0, -9.81f}, {0, 9.81f, 0}};
    const int k = id - kPhysPreset0;
    for (int a = 0; a < 3; ++a) ed.sceneInfo.physics.gravity[a] = kPresetG[k][a];
    return true;
  }
  return false;
}

bool applyOptimizingFormRequest(editor::Editor& ed, int id, float value, bool on, int index) {
  auto& r = ed.sceneInfo.render;
  switch (id) {
    case kOptFps: ed.fpsMode = (index >= 1 && index <= 3) ? index : 4; ed.fpsDirty = true; ed.settingsDirty = true; return true;
    case kOptChunkCache:
      ed.chunkCacheMax = static_cast<std::size_t>(::editor::settings_model::ClampChunkCacheSize(static_cast<int>(value + 0.5f)));
      ed.settingsDirty = true;
      return true;
    case kOptUiScale:
      ed.theme.scale = ::editor::settings_model::ClampInterfaceScale(value);
      editor::ui_style::interfaceFactor() = ed.theme.scale / editor::Theme::kDefaultScale;
      editor::ui_style::refreshScale();
      ed.settingsDirty = true;
      return true;
    case kOptIdle: ed.idleRendering = on; ed.settingsDirty = true; return true;
    case kOptUiAnim: editor::uianim::setEnabled(on); ed.settingsDirty = true; return true;
    case kOptSimplify: ed.simplifyFar = on; ed.settingsDirty = true; return true;
    case kOptSimplifyDist: ed.simplifyDistance = ::editor::settings_model::ClampSimplifyDistance(value); ed.settingsDirty = true; return true;
    case kOptSimplifyAmount: ed.simplifyAmount = ::editor::settings_model::ClampSimplifyAmount(value); ed.settingsDirty = true; return true;
    case kOptFsr: r.fsr1 = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kOptGraphicsPreset:
      ed.graphicsPreset = std::clamp(index, 0, ::editor::kGraphicsPresetCount - 1);
      ::editor::applyGraphicsPreset(ed.graphicsPreset, r, ed.renderScale, ed.renderScaleSet, ed.aaMode);
      ed.settingsDirty = true;
      ed.requestFrame();
      return true;
    case kOptFsrSharp: r.fsrSharpness = std::clamp(value, 0.f, 1.f); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kOptFsr4: r.fsr4 = on; ed.fsr4NoteShown = false; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kOptFrameGen: r.frameGen = on; ed.settingsDirty = true; return true;   // so guarda a escolha (ainda nao integrado)
    case kOptFsrQuality: r.fsrQuality = ::editor::clampFsrQuality(index); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kOptFsrCustomScale: r.fsrCustomScale = std::clamp(value, 0.5f, 1.f); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kOptOccMode:
      if (index == 2) { r.occlusionCull = false; r.occlusionMode = "off"; }
      else { r.occlusionCull = true; r.occlusionMode = (index == 1) ? "cpu" : "gpu"; }
      ed.settingsDirty = true;
      ed.requestFrame();
      return true;
    default: return false;
  }
}

bool applyLanguageFormRequest(editor::Editor& ed, int id, int index) {
  using editor::T;
  using editor::F;
  switch (id) {
    case kLangPack: {
      auto& i18n = editor::I18n::get();
      if (index < 0 || index >= static_cast<int>(i18n.packs().size())) return true;
      const std::string code = i18n.packs()[static_cast<std::size_t>(index)].code;
      if (i18n.select(code)) ed.langDirty = true;
      return true;
    }
    case kLangReload: {
      auto& i18n = editor::I18n::get();
      const std::string cur = i18n.code();
      i18n.scan(i18n.dir());
      i18n.select(cur);
      return true;
    }
    case kLangExport: {
      auto& i18n = editor::I18n::get();
      ed.langStatus = i18n.exportTemplate(i18n.dir() + "/modelo.json")
                          ? F("template written to %s/modelo.json", i18n.dir().c_str())
                          : std::string(T("failed to save"));
      return true;
    }
    default: return false;
  }
}

bool applyProjectFormRequest(editor::Editor& ed, int id, float value, const std::string& text) {
  switch (id) {
    case kProjSpriteW:
      ed.projSettings.spriteNewW = std::clamp(static_cast<int>(value + 0.5f), 1, 8192);
      ed.projSettings.save(ed.project);
      return true;
    case kProjSpriteH:
      ed.projSettings.spriteNewH = std::clamp(static_cast<int>(value + 0.5f), 1, 8192);
      ed.projSettings.save(ed.project);
      return true;
    case kProjEditor:
      editor::ser::copyStr(ed.projSettings.externalEditor, sizeof ed.projSettings.externalEditor, text);
      ed.projSettings.save(ed.project);
      return true;
    default: return false;
  }
}

bool applyTagsFormRequest(editor::Editor& ed, int id, int index, const std::string& text) {
  using editor::T;
  switch (id) {
    case kTagTarget:
      gTagsForm.target = ::editor::settings_model::ClampChoice(index, static_cast<int>(editor::kBuiltinTags.size()));
      return true;
    case kTagAlias: gTagsForm.alias = text; return true;
    case kTagLink:
      if (gTagsForm.alias.empty()) return true;
      {
        const std::string alias = gTagsForm.alias.substr(0, 47);   // alias limitado a 47 bytes
        const int target = ::editor::settings_model::ClampChoice(gTagsForm.target, static_cast<int>(editor::kBuiltinTags.size()));
        if (ed.projSettings.link(alias, editor::kBuiltinTags[static_cast<std::size_t>(target)].name)) {
          ed.scene.tag(alias);
          ed.projSettings.save(ed.project);
          gTagsForm.msg.clear();
          gTagsForm.alias.clear();
        } else {
          gTagsForm.msg = T("Could not link: the name is empty, too long, or is itself a built-in tag.");
        }
      }
      return true;
    case kTagRenameText:
      if (gTagsForm.renaming >= 0) {
        gTagsForm.msg = ed.renameTag(static_cast<tool::TagId>(gTagsForm.renaming), text)
                            ? ""
                            : T("Could not rename: the name is empty, too long, already used, or a built-in tag.");
        gTagsForm.renaming = -1;
      }
      return true;
    case kTagRenameCancel: gTagsForm.renaming = -1; return true;
    default: break;
  }
  if (id >= kTagRemoveBase && id < kTagRemoveBase + 1000) {
    const std::size_t i = static_cast<std::size_t>(id - kTagRemoveBase);
    if (i < ed.projSettings.links.size()) {
      const std::string alias = ed.projSettings.links[i].alias;
      ed.projSettings.unlink(alias);
      ed.projSettings.save(ed.project);
    }
    return true;
  }
  if (id >= kTagRenameBase && id < kTagRenameBase + 1000) {
    const std::size_t i = static_cast<std::size_t>(id - kTagRenameBase);
    if (i < ed.scene.tags().size()) {
      gTagsForm.renaming = static_cast<int>(i);
      gTagsForm.renameBuf = std::string(ed.scene.tags().name(static_cast<tool::TagId>(i)));
    }
    return true;
  }
  return false;
}

// Linha da lista unica do pos-processamento (postfx_fields.hpp).
static bool applyPostFxField(editor::Editor& ed, int id, float value) {
  const std::size_t i = static_cast<std::size_t>(id - kLitPostField);
  if (id < kLitPostField || i >= editor::kPostFxFields.size()) return false;
  const editor::PostFxField& f = editor::kPostFxFields[i];
  f.at(ed.sceneInfo.render.post) = std::clamp(value, f.lo, f.hi);
  ed.settingsDirty = true; ed.requestFrame();
  return true;
}

bool applyLightingFormRequest(editor::Editor& ed, int id, float value, bool on, int index) {
  auto& r = ed.sceneInfo.render;
  auto& L = r.lighting;
  auto u32v = [](float v) { return static_cast<tool::u32>(v < 0.f ? 0.f : v + 0.5f); };
  switch (id) {
    // Cena e fog
    case kLitFrustum: r.frustumCull = on; ed.settingsDirty = true; return true;
    case kLitOcclusion: r.occlusionCull = on; ed.settingsDirty = true; return true;
    case kLitDrawDistance: r.drawDistance = value; ed.settingsDirty = true; return true;
    case kLitAerialFog: r.aerialFog.enabled = on; ed.settingsDirty = true; return true;
    case kLitAerialDensity: r.aerialFog.density = std::clamp(value, 0.f, 0.05f); ed.settingsDirty = true; return true;
    case kLitAerialStart: r.aerialFog.startDist = std::clamp(value, 0.f, 5000.f); ed.settingsDirty = true; return true;
    case kLitAerialHeight: r.aerialFog.heightBase = std::clamp(value, -1000.f, 2000.f); ed.settingsDirty = true; return true;
    case kLitAerialFalloff: r.aerialFog.heightFalloff = std::clamp(value, 0.f, 0.5f); ed.settingsDirty = true; return true;
    case kLitAerialR: r.aerialFog.color.x = value; ed.settingsDirty = true; return true;
    case kLitAerialG: r.aerialFog.color.y = value; ed.settingsDirty = true; return true;
    case kLitAerialB: r.aerialFog.color.z = value; ed.settingsDirty = true; return true;
    case kLitAerialMax: r.aerialFog.maxOpacity = std::clamp(value, 0.f, 1.f); ed.settingsDirty = true; return true;
    // Fundo da cena 2D (RGB 0..1): a cor e usada como limpeza da vista em cena 2D (ver editor_state.hpp)
    case kBg2dR: case kBg2dG: case kBg2dB:
      ed.sceneInfo.background[id - kBg2dR] = std::clamp(value, 0.f, 1.f);
      ed.settingsDirty = true;
      return true;
    // Sol (so existe com um GlobalLight na cena)
    case kLitSunR: case kLitSunG: case kLitSunB: case kLitSunIntensity:
    case kLitSunAzimuth: case kLitSunElevation:
    case kLitAmbR: case kLitAmbG: case kLitAmbB: case kLitSunShadow: {
      editor::GlobalLight* g = settingsSunLight(ed);
      if (!g) return true;
      switch (id) {
        case kLitSunR: g->color[0] = value; break;
        case kLitSunG: g->color[1] = value; break;
        case kLitSunB: g->color[2] = value; break;
        case kLitSunIntensity: g->intensity = value; break;
        case kLitSunAzimuth: g->azimuth = value; break;
        case kLitSunElevation: g->elevation = value; break;
        case kLitAmbR: g->ambient[0] = value; break;
        case kLitAmbG: g->ambient[1] = value; break;
        case kLitAmbB: g->ambient[2] = value; break;
        default: g->castShadow = on; break;   // kLitSunShadow
      }
      ed.settingsDirty = true;
      return true;
    }
    // Qualidade e clusters
    case kLitTier: L.tier = index; ed.settingsDirty = true; return true;
    case kLitRenderPath:
      L.renderPath = static_cast<tool::RenderPath>(std::clamp(index, 0, 3));
      ed.settingsDirty = true;
      ed.requestFrame();
      return true;
    case kLitCustom: L.custom = on; ed.settingsDirty = true; return true;
    case kLitCascades: L.csmCascades = u32v(value); ed.settingsDirty = true; return true;
    case kLitShadowRes: L.shadowMapResolution = 512u << ::editor::settings_model::ClampChoice(index, 4); ed.settingsDirty = true; return true;
    case kLitPcf: L.pcfTaps = index == 0 ? 1u : (index == 1 ? 4u : 9u); ed.settingsDirty = true; return true;
    case kLitMaxLightsCluster: L.maxLightsPerCluster = u32v(value); ed.settingsDirty = true; return true;
    case kLitIndicesCluster: L.indicesPerCluster = u32v(value); ed.settingsDirty = true; return true;
    case kLitAutoRadius: L.autoRadiusCutoff = value; ed.settingsDirty = true; return true;
    // Orcamento
    case kLitMaxPoint: L.maxPointLights = u32v(value); ed.settingsDirty = true; return true;
    case kLitMaxSpot: L.maxSpotLights = u32v(value); ed.settingsDirty = true; return true;
    // Sombras do sol e pontuais/spot
    case kLitShadows: L.shadows = on; ed.settingsDirty = true; return true;
    case kLitShadowDistance: L.shadowDistance = value; ed.settingsDirty = true; return true;
    case kLitSplitLambda: L.splitLambda = value; ed.settingsDirty = true; return true;
    case kLitBlend: L.blendFraction = value; ed.settingsDirty = true; return true;
    case kLitCasterExt: L.casterExtension = value; ed.settingsDirty = true; return true;
    case kLitDepthBias: L.depthBias = value; ed.settingsDirty = true; return true;
    case kLitNormalBias: L.normalBias = value; ed.settingsDirty = true; return true;
    case kLitSnap: L.snapToTexels = on; ed.settingsDirty = true; return true;
    case kLitPointShadowLights: L.pointShadowLights = u32v(value); ed.settingsDirty = true; return true;
    case kLitPointShadowRes: L.pointShadowResolution = 128u << ::editor::settings_model::ClampChoice(index, 4); ed.settingsDirty = true; return true;
    // SSAO, SSR, SSP, Ray Tracing, Volumetric, GI, Bloom, Ambiente
    case kLitSsao: L.ssao = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitAoMethod: L.aoMethod = std::clamp(index, 0, 1); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitSsaoKernel: L.ssaoKernel = u32v(value); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitSsaoRadius: L.ssaoRadius = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitSsaoBias: L.ssaoBias = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitSsaoPower: L.ssaoPower = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitAoDenoise: L.aoDenoise = std::clamp(value, 0.f, 20.f); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitSsrSteps: L.ssrSteps = u32v(value); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitSsrMaxDist: L.ssrMaxDist = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitSsrThickness: L.ssrThickness = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitSsrRoughCutoff: L.ssrRoughCutoff = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitSsrBlur: L.ssrBlur = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitSsr: L.ssr = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitSsrStrength: L.ssrStrength = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitSsrIgnoreCullDist: L.ssrIgnoreCullDist = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitSsrRecvToggle: gSsrRecvOpen = !gSsrRecvOpen; ed.requestFrame(); return true;
    case kLitSsrEmitToggle: gSsrEmitOpen = !gSsrEmitOpen; ed.requestFrame(); return true;
    case kLitSssPrismatic: ed.sssCurve.enabled = on; ed.requestFrame(); return true;
    case kLitSssOpen: ed.showSssCurve = true; ed.requestFrame(); return true;
    case kLitRayTracing: L.rayTracing = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtAo: L.rtAo = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtAoRays: L.rtAoRays = u32v(value); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtAoRadius: L.rtAoRadius = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtShadows: L.rtShadows = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtShadowDist: L.rtShadowDistance = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtRefl: L.rtReflections = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtReflDist: L.rtReflectionDistance = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtGi: L.rtGi = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtGiRays: L.rtGiRays = u32v(value); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtGiDist: L.rtGiDistance = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtBackend: L.rtBackend = std::clamp(index, 0, 3); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtScale: L.rtScale = std::clamp(index, 0, 2); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtDenoise: L.rtDenoise = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtDenoiseStr: L.rtDenoiseStrength = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtTemporal: L.rtTemporal = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtLocalShadows: L.rtLocalShadows = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtShadowSoft: L.rtShadowSoftness = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtShadowSamples: L.rtShadowSamples = u32v(value); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitRtLayerToggle: gRtLayersOpen = !gRtLayersOpen; ed.requestFrame(); return true;
    case kRtPreset: ::editor::applyRaytracingPreset(index, L); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGi: L.probeGi = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiIntensity: L.probeGiIntensity = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiMinAmbient: L.probeGiMinAmbient = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiSpacing: L.probeGiSpacing = value; L.probeGiPreset = 4; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiDebug:
      L.probeGiDebug = on;
      L.probeGiDebugMode = on ? (L.probeGiDebugMode != 0 ? std::clamp(L.probeGiDebugMode, 1, 2) : 1) : 0;
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiPreset:
      tool::applyProbeGiPreset(index, L);
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiGridRes:
      L.probeGiGridPreset = std::clamp(index, 0, 2);
      L.probeGiPreset = 4;
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiRays: {
      static constexpr tool::u32 kRays[5] = {32u, 64u, 96u, 128u, 256u};
      L.probeGiRaysPerProbe = kRays[std::clamp(index, 0, 4)];
      L.probeGiPreset = 4;
      ed.settingsDirty = true; ed.requestFrame(); return true;
    }
    case kGiBudget:
      L.probeGiBudget = std::clamp(u32v(value), 16u, 512u);
      L.probeGiPreset = 4;
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiFrameRays:
      L.probeGiFrameRays = std::clamp(u32v(value), tool::render::kDdgiMinFrameRays, tool::render::kDdgiMaxFrameRays);
      L.probeGiPreset = 4;
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiDenoise: L.giDenoise = std::clamp(value, 0.f, 20.f); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiHysteresis:
      L.probeGiHysteresis = std::clamp(value, 0.80f, 0.98f);
      L.probeGiPreset = 4;
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiNormalBias:
      L.probeGiNormalBiasScale = std::clamp(value, 0.25f, 2.5f);
      L.probeGiPreset = 4;
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiViewBias:
      L.probeGiViewBiasScale = std::clamp(value, 0.25f, 2.5f);
      L.probeGiPreset = 4;
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiVisSharp:
      L.probeGiVisSharpness = std::clamp(value, 1.f, 64.f);
      L.probeGiPreset = 4;
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiFarSpacing:
      L.probeGiFarSpacing = std::clamp(value, 2.5f, 24.f);
      L.probeGiPreset = 4;
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiDualCascade:
      L.probeGiDualCascade = on;
      L.probeGiPreset = 4;
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiMultiBounce:
      L.probeGiMultiBounce = on;
      L.probeGiPreset = 4;
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiContactGi:
      L.probeGiContactGi = std::clamp(value, 0.f, 1.f);
      L.probeGiPreset = 4;
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kGiDebugMode:
      L.probeGiDebugMode = std::clamp(index, 0, 2);
      L.probeGiDebug = (L.probeGiDebugMode != 0);
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVol: L.volumetric = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolIntensity: L.vol.intensity = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolDistance: L.vol.distance = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolViewDist: L.volViewDist = std::clamp(value, 0.f, 500.f); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolDensity: L.vol.density = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolAnisotropy: L.vol.anisotropy = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolDust: L.volDust = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolDustScale: L.volDustScale = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolDustSpeed: L.volDustSpeed = std::clamp(value, 0.f, 10.f); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolSteps: L.volSteps = u32v(value); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolMotes: L.volMotes = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolMotesDensity: L.volMotesDensity = std::clamp(value, 0.f, 2.f); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolMotesSize: L.volMotesSize = std::clamp(value, 0.005f, 0.15f); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolMotesSpeed: L.volMotesSpeed = std::clamp(value, 0.f, 3.f); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolMotesBrightness: L.volMotesBrightness = std::clamp(value, 0.f, 5.f); ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitBloom: L.bloom = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitBloomStrength: L.bloomStrength = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kLitAmbient: L.ambientIntensity = value; ed.settingsDirty = true; return true;
    case kLitPreExposure: L.preExposure = value; ed.settingsDirty = true; return true;
    // Pos-processamento global
    case kLitPostEnabled: r.post.enabled = on; ed.settingsDirty = true; return true;
    case kLitPostExposure: r.post.exposure = value; ed.settingsDirty = true; return true;
    case kLitPostContrast: r.post.contrast = value; ed.settingsDirty = true; return true;
    case kLitPostSaturation: r.post.saturation = value; ed.settingsDirty = true; return true;
    case kLitPostTintR: r.post.tint[0] = value; ed.settingsDirty = true; return true;
    case kLitPostTintG: r.post.tint[1] = value; ed.settingsDirty = true; return true;
    case kLitPostTintB: r.post.tint[2] = value; ed.settingsDirty = true; return true;
    case kLitPostTintStrength: r.post.tintStrength = value; ed.settingsDirty = true; return true;
    case kLitPostVignette: r.post.vignette = value; ed.settingsDirty = true; return true;
    case kLitPostVignetteSize: r.post.vignetteSize = value; ed.settingsDirty = true; return true;
    case kLitPostSharpen: r.post.sharpen = value; ed.settingsDirty = true; return true;
    case kLitPostReset: {
      const bool add = r.post.additive;
      r.post = tool::PostFx{};
      r.post.enabled = true;
      r.post.additive = add;
      ed.settingsDirty = true;
      return true;
    }
    case kLitTonemapMode:
      L.tonemapMode = ::editor::settings_model::ClampTonemapMode(index);
      ed.settingsDirty = true;
      ed.requestFrame();
      return true;
    default: break;
  }
  if (id >= kLitRtLayerBase && id < kLitRtLayerBase + static_cast<int>(editor::kMaxRenderLayers)) {
    const std::uint64_t bit = 1ull << static_cast<std::uint32_t>(id - kLitRtLayerBase);
    if (on) L.rtLayerMask |= bit;
    else L.rtLayerMask &= ~bit;
    ed.settingsDirty = true;
    ed.requestFrame();
    return true;
  }
  if (id >= kLitSsrRecvBase && id < kLitSsrRecvBase + static_cast<int>(editor::kMaxRenderLayers)) {
    if (auto* rl = ed.projSettings.renderLayers.findById(static_cast<std::uint32_t>(id - kLitSsrRecvBase))) {
      rl->reflects = on;
      ed.projSettings.save(ed.project);
      ed.requestFrame();
    }
    return true;
  }
  if (id >= kLitSsrEmitBase && id < kLitSsrEmitBase + static_cast<int>(editor::kMaxRenderLayers)) {
    if (auto* rl = ed.projSettings.renderLayers.findById(static_cast<std::uint32_t>(id - kLitSsrEmitBase))) {
      rl->visibleInReflections = on;
      ed.projSettings.save(ed.project);
      ed.requestFrame();
    }
    return true;
  }
  return applyPostFxField(ed, id, value);
}

void syncAudioRuntime(editor::Editor& ed) {
  const auto& au = ed.projSettings.audio;
  for (std::size_t i = 0; i < au.channels.size() && i < 5; ++i) {
    const auto bus = static_cast<tool::BusId>(i);
    if (bus != tool::kBusMaster || !ed.playing) ed.audio.setBusVolume(bus, au.channels[i].volume);   // no Play o Master e do updateListener
    ed.audio.setBusMuted(bus, au.channels[i].muted);
  }
  tool::AudioRuntimeSettings rt;
  rt.maxVoices = static_cast<tool::u32>(std::clamp(au.maxVoices, 16, 512));
  rt.hrtfEnabled = au.hrtfEnabled;
  rt.dopplerFactor = au.dopplerFactor;
  rt.reverbEnabled = au.reverbEnabled;
  rt.reverbWet = au.reverbWet;
  rt.reverbRoomSize = au.reverbRoomSize;
  rt.limiterEnabled = au.limiterEnabled;
  ed.audio.applySettings(rt);
}

bool applySoundFormRequest(editor::Editor& ed, int id, float value, bool on, int index, const std::string& text) {
  if (id >= kSndVolBase && id < kSndVolBase + 32) {
    const std::size_t idx = static_cast<std::size_t>(id - kSndVolBase);
    if (idx < ed.projSettings.audio.channels.size()) {
      ed.projSettings.audio.channels[idx].volume = value;
      syncAudioRuntime(ed);
      ed.projSettings.save(ed.project);
    }
    return true;
  }
  if (id >= kSndMuteBase && id < kSndMuteBase + 32) {
    const std::size_t idx = static_cast<std::size_t>(id - kSndMuteBase);
    if (idx < ed.projSettings.audio.channels.size()) {
      ed.projSettings.audio.channels[idx].muted = on;
      syncAudioRuntime(ed);
      ed.projSettings.save(ed.project);
    }
    return true;
  }
  if (id >= kSndDelBase && id < kSndDelBase + 32) {
    const std::size_t idx = static_cast<std::size_t>(id - kSndDelBase);
    if (idx > 0 && idx < ed.projSettings.audio.channels.size()) {
      ed.projSettings.audio.channels.erase(ed.projSettings.audio.channels.begin() + static_cast<std::ptrdiff_t>(idx));
      ed.projSettings.save(ed.project);
    }
    return true;
  }
  if (id == kSndFormat) { ed.projSettings.audio.format = std::clamp(index, 0, 2); ed.projSettings.save(ed.project); return true; }
  if (id == kSndStereo) { ed.projSettings.audio.stereo = on; ed.projSettings.save(ed.project); return true; }
  if (id == kSndMode) { ed.projSettings.audio.outputMode = std::clamp(index, 0, 2); ed.projSettings.save(ed.project); return true; }
  if (id == kSndMaxVoices) { ed.projSettings.audio.maxVoices = std::clamp(static_cast<int>(std::lround(value)), 16, 512); syncAudioRuntime(ed); ed.projSettings.save(ed.project); return true; }
  if (id == kSndHrtf) { ed.projSettings.audio.hrtfEnabled = on; syncAudioRuntime(ed); ed.projSettings.save(ed.project); return true; }
  if (id == kSndDoppler) { ed.projSettings.audio.dopplerFactor = std::clamp(value, 0.f, 4.f); syncAudioRuntime(ed); ed.projSettings.save(ed.project); return true; }
  if (id == kSndReverb) { ed.projSettings.audio.reverbEnabled = on; syncAudioRuntime(ed); ed.projSettings.save(ed.project); return true; }
  if (id == kSndReverbWet) { ed.projSettings.audio.reverbWet = std::clamp(value, 0.f, 1.f); syncAudioRuntime(ed); ed.projSettings.save(ed.project); return true; }
  if (id == kSndReverbRoom) { ed.projSettings.audio.reverbRoomSize = std::clamp(value, 0.1f, 10.f); syncAudioRuntime(ed); ed.projSettings.save(ed.project); return true; }
  if (id == kSndLimiter) { ed.projSettings.audio.limiterEnabled = on; syncAudioRuntime(ed); ed.projSettings.save(ed.project); return true; }
  if (id == kSndDebugSources) { ed.projSettings.audio.debugAudioSources = on; ed.projSettings.save(ed.project); ed.requestViews(); return true; }
  if (id == kSndNewName) { gSndNewChannelName = text; return true; }
  if (id == kSndAdd) {
    if (!gSndNewChannelName.empty() && ed.projSettings.audio.channels.size() < 16) {
      ed.projSettings.audio.channels.push_back({gSndNewChannelName.substr(0, 32), 1.f, false});
      ed.projSettings.save(ed.project);
    }
    return true;
  }
  return false;
}

bool applyExportFormRequest(editor::Editor& ed, int id, bool on, int index, const std::string& text) {
  if (id == kExpPlatform) {
    ed.projSettings.exportPreset.platform = std::clamp(index, 0, static_cast<int>(editor::kExportPlatforms.size()) - 1);
    ed.projSettings.save(ed.project);
    return true;
  }
  if (id == kExpAppName) {
    editor::ser::copyStr(ed.projSettings.exportPreset.appName, sizeof ed.projSettings.exportPreset.appName, text.empty() ? "MyGame" : text);
    ed.projSettings.save(ed.project);
    return true;
  }
  if (id == kExpCompress) { ed.projSettings.exportPreset.compressAssets = on; ed.projSettings.save(ed.project); return true; }
  if (id == kExpStrip) { ed.projSettings.exportPreset.stripEditorData = on; ed.projSettings.save(ed.project); return true; }
  if (id == kExpOpenWindow) { ed.showExport = true; ed.requestFrame(); return true; }
  return false;
}

bool applyTexturePlatformFormRequest(editor::Editor& ed, int id, bool on, int index) {
  if (id == kTexMode) { ed.projSettings.textureMode = static_cast<editor::texture_cache::Mode>(std::clamp(index, 0, 2)); ed.projSettings.save(ed.project); return true; }
  if (id == kTexOnExport) { ed.projSettings.exportPreset.compressAssets = on; ed.projSettings.save(ed.project); return true; }
  if (id == kTexRecompress) {
    ed.lib.recompressTextures(); ed.requestFrame();
    ed.statusLine = editor::T("Compressed copies deleted. The textures in use are being compressed again."); return true;
  }
  if (id == kPlatDirectStorage) { ed.projSettings.platform.directStorage = on; ed.projSettings.save(ed.project); return true; }
  if (id == kPlatShaderCache) { ed.projSettings.platform.shaderCache = on; ed.projSettings.save(ed.project); return true; }
  return false;
}

void applyAndroidGraphicsPreset(editor::AndroidGraphicsSettings& g, int preset) {
  g.preset = std::clamp(preset, 0, 2);
  if (g.preset == 0) {
    g.renderScale = 0.6f; g.simpleShadows = true; g.maxLocalLights = 2; g.aaMode = 0; g.disableHeavyGiRt = true; g.targetFps = 0;
  } else if (g.preset == 1) {
    g.renderScale = 0.75f; g.simpleShadows = true; g.maxLocalLights = 4; g.aaMode = 1; g.disableHeavyGiRt = true; g.targetFps = 1;
  } else {
    g.renderScale = 1.0f; g.simpleShadows = false; g.maxLocalLights = 8; g.aaMode = 2; g.disableHeavyGiRt = true; g.targetFps = 1;
  }
}

bool applyAndroidFormRequest(editor::Editor& ed, int id, float value, bool on, int index) {
  auto& an = ed.projSettings.android;
  auto& ag = ed.projSettings.androidGraphics;
  if (id == kAndOrientation) { an.orientation = std::clamp(index, 0, 2); ed.projSettings.save(ed.project); return true; }
  if (id == kAndSafeArea) { an.respectSafeArea = on; ed.projSettings.save(ed.project); return true; }
  if (id == kAndDpiScale) { an.dpiScale = std::clamp(value, 0.5f, 2.0f); ed.projSettings.save(ed.project); return true; }
  if (id == kAndTexFormat) { an.textureFormat = std::clamp(index, 0, 1); ed.projSettings.save(ed.project); return true; }
  if (id == kAndAaudio) { an.aaudioLowLatency = on; ed.projSettings.save(ed.project); return true; }
  if (id == kAndGfxPreset) { applyAndroidGraphicsPreset(ag, index); ed.projSettings.save(ed.project); return true; }
  if (id == kAndGfxScale) { ag.renderScale = std::clamp(value, 0.5f, 1.0f); ed.projSettings.save(ed.project); return true; }
  if (id == kAndGfxSimpleShadows) { ag.simpleShadows = on; ed.projSettings.save(ed.project); return true; }
  if (id == kAndGfxMaxLights) { ag.maxLocalLights = std::clamp(static_cast<int>(std::lround(value)), 0, 16); ed.projSettings.save(ed.project); return true; }
  if (id == kAndGfxAa) { ag.aaMode = std::clamp(index, 0, 2); ed.projSettings.save(ed.project); return true; }
  if (id == kAndGfxDisableHeavy) { ag.disableHeavyGiRt = on; ed.projSettings.save(ed.project); return true; }
  if (id == kAndGfxTargetFps) { ag.targetFps = std::clamp(index, 0, 1); ed.projSettings.save(ed.project); return true; }
  return false;
}

}  // namespace

}  // namespace settings_controller_detail

void applyFormRequest(editor::Editor& ed, int id, float value, bool on, int index, const std::string& text) {
  namespace D = settings_controller_detail;
  if (id != kCfgDelete) gCfgForm.arm.Cancel();   // mexer em outra linha desarma o Delete
  if (D::applyConfigFormRequest(ed, id, text)) return;
  if (D::applyGameFormRequest(ed, id, value, on, index)) return;
  if (D::applyPhysicsFormRequest(ed, id, value, on)) return;
  if (D::applyOptimizingFormRequest(ed, id, value, on, index)) return;
  if (D::applyLanguageFormRequest(ed, id, index)) return;
  if (D::applyProjectFormRequest(ed, id, value, text)) return;
  if (D::applyTagsFormRequest(ed, id, index, text)) return;
  if (D::applyLightingFormRequest(ed, id, value, on, index)) return;
  if (D::applySoundFormRequest(ed, id, value, on, index, text)) return;
  if (D::applyExportFormRequest(ed, id, on, index, text)) return;
  if (D::applyAndroidFormRequest(ed, id, value, on, index)) return;
  (void)D::applyTexturePlatformFormRequest(ed, id, on, index);
}
