#pragma once

// Usado so entre os .cpp da janela Settings (nao incluir fora deles).

#include "editor_settings_controller.hpp"

namespace formrow {

using editor::settings_form::Row;
using editor::settings_form::RowKind;
using editor::settings_form::Rows;

// Subtitulo (SeparatorText).
Row Head(std::string text);
// Texto normal (TextWrapped).
Row Note(std::string text);
// Texto apagado (TextDisabled): fica em `note`, em tom menor e apagado.
Row Dim(std::string text);
// Deslizante: `note` vazio mostra o valor; com texto, mostra esse texto (ex.: "30 deg").
Row Slide(int id, std::string label, float value, float lo, float hi, bool asInt = false,
                 std::string note = {}, bool enabled = true);
// Toggle (liga/desliga). O painel o desenha como trilho + bolinha; o RowKind::Check do modelo guarda o mesmo dado.
Row Toggle(int id, std::string label, bool on, bool enabled = true);
// Nome antigo (caixa de selecao): agora tambem vira toggle; mesmo id e mesmo dado.
Row Check(int id, std::string label, bool on, bool enabled = true);
Row Drop(int id, std::string label, std::vector<std::string> options, int index, bool enabled = true);
Row Radio(int id, std::string label, std::vector<std::string> options, int index);
Row Btn(int id, std::string label, bool enabled = true);
Row Txt(int id, std::string label, std::string text);
// "Rotulo (R)" para cada canal de uma cor.
std::string channel(const char* key, const char* c);

}  // namespace formrow

// Ids das linhas genericas (settings_form.hpp). Cada campo editavel e cada botao tem um id; as faixas de cada secao
// ficam juntas. Os ids de Tags com varios itens (Remove link, Rename) somam o indice da ligacao ou da tag.
enum FormId : int {
  // Config presets (50): topo de Settings (os numeros batem com settings_form::DefaultTip)
  kCfgEdit = 50, kCfgName, kCfgSave, kCfgDelete,
  // Game (100)
  kGameGridScene = 100, kGameGridGame, kGameGizmos, kGameSplit, kGameSplitFill, kGameSplit3, kGameSplit4, kGameSkyEnabled, kGameSelOutline, kGameShape,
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
  kProjSpriteW = 610, kProjSpriteH,          // tamanho padrao da imagem nova do Sprite (Project > Sprite)
  // Lighting (700)
  kLitFrustum = 700, kLitOcclusion, kLitDrawDistance,
  kLitAerialFog, kLitAerialDensity, kLitAerialStart, kLitAerialHeight, kLitAerialFalloff, kLitAerialMax,
  kLitSunR, kLitSunG, kLitSunB, kLitSunIntensity, kLitSunAzimuth, kLitSunElevation,
  kLitAmbR, kLitAmbG, kLitAmbB, kLitSunShadow,
  kLitTier = 720, kLitCustom, kLitCascades, kLitShadowRes, kLitPcf, kLitMaxLightsCluster, kLitIndicesCluster, kLitAutoRadius,
  kLitMaxPoint = 730, kLitMaxSpot,
  kLitShadows = 740, kLitShadowDistance, kLitSplitLambda, kLitBlend, kLitCasterExt, kLitDepthBias, kLitNormalBias, kLitSnap,
  kLitPointShadowLights = 750, kLitPointShadowRes,
  kLitSsao = 760, kLitSsaoKernel, kLitSsaoRadius, kLitSsaoBias, kLitSsaoPower, kLitAoMethod,
  kLitSsrSteps = 855, kLitSsrMaxDist, kLitSsrThickness, kLitSsrRoughCutoff, kLitSsrBlur,
  kLitSsr = 860, kLitSsrStrength, kLitSsrIgnoreCullDist, kLitSsrRecvToggle, kLitSsrEmitToggle,   // reflexo por tela (SSR)
  kLitSssPrismatic = 865, kLitSssOpen,       // Subsurface Prismatic (curva de 3 tons no Light Prism)
  kLitRayTracing = 770, kLitRtAo, kLitRtAoRays, kLitRtAoRadius,
  kLitRtShadows = 3600, kLitRtShadowDist, kLitRtRefl, kLitRtReflDist, kLitRtGi, kLitRtGiRays, kLitRtGiDist,   // ray tracing: sombra, reflexo, GI
  kLitRtBackend, kLitRtScale, kLitRtDenoise, kLitRtDenoiseStr, kLitRtLocalShadows, kLitRtShadowSoft, kLitRtShadowSamples, kLitRtLayerToggle, kLitRtTemporal,
  kRtPreset = 3650,   // preset de ray tracing (categoria Raytracing): 3650, livre entre o bloco RT (3600..3614) e a camada RT (3700)
  kVol = 3900, kVolIntensity, kVolDistance, kVolDensity, kVolAnisotropy, kVolDust, kVolDustScale, kVolSteps, kVolDustSpeed,   // luz volumetrica: 3900 a 3908
  kGi = 3910, kGiIntensity, kGiSpacing, kGiMinAmbient, kGiDebug,   // GI por sondas: 3910 a 3914
  kGiPreset = 3915, kGiGridRes = 3916, kGiRays = 3917, kGiBudget = 3918, kGiHysteresis = 3919,
  kGiNormalBias = 3920, kGiViewBias = 3921, kGiVisSharp = 3923, kGiDebugMode = 3924,
  kGiFarSpacing = 3925, kGiDualCascade = 3926, kGiMultiBounce = 3927, kGiContactGi = 3928, kGiFrameRays = 3935,
  kLitRenderPath = 3929,
  kVolViewDist = 3936, kGiDenoise = 3937, kLitAoDenoise = 3938, kLitAerialR = 3939, kLitAerialG, kLitAerialB,
  kVolMotes = 3930, kVolMotesDensity = 3931, kVolMotesSize = 3932, kVolMotesSpeed = 3933, kVolMotesBrightness = 3934,
  kLitBloom = 780, kLitBloomStrength,
  kLitAmbient = 790, kLitPreExposure,
  kLitPostEnabled = 800, kLitPostExposure, kLitPostContrast, kLitPostSaturation, kLitPostTintR, kLitPostTintG,
  kLitPostTintB, kLitPostTintStrength, kLitPostVignette, kLitPostVignetteSize, kLitPostSharpen, kLitPostReset,
  kLitTonemapMode,
  kLitPostField = 3950, kLitPostFieldEnd = kLitPostField + 30,   // um id por linha de kPostFxFields (postfx_fields.hpp)
  kBg2dR = 880, kBg2dG, kBg2dB,              // cor de fundo da cena 2D (sceneInfo.background), so aparece em cena 2D
  kSndFormat = 890, kSndStereo, kSndMode, kSndNewName, kSndAdd,
  kSndMaxVoices, kSndHrtf, kSndDoppler, kSndReverb, kSndReverbWet, kSndReverbRoom, kSndLimiter, kSndDebugSources,
  kExpPlatform = 910, kExpAppName, kExpCompress, kExpStrip, kExpOpenWindow,
  kPlatDirectStorage = 920, kPlatShaderCache,
  kTexMode = 930, kTexOnExport, kTexRecompress,   // Optimization And Tools > Texture compression
  kAndOrientation = 940, kAndSafeArea, kAndDpiScale, kAndTexFormat, kAndAaudio,
  kAndGfxPreset = 950, kAndGfxScale, kAndGfxSimpleShadows, kAndGfxMaxLights, kAndGfxAa, kAndGfxDisableHeavy, kAndGfxTargetFps,
  kLitSsrRecvBase = 3000, kLitSsrEmitBase = 3100,   // RenderLayers no SSR (id 0..63)
  kSndVolBase = 3200, kSndMuteBase = 3300, kSndDelBase = 3400,
  kLitRtLayerBase = 3700,   // RenderLayers no Ray Tracing (id 0..63)
};

// ======================================================================================================
// 3. Subestado de abas, presets de configuracao e helpers de consulta
// ======================================================================================================

extern bool gSsrRecvOpen, gSsrEmitOpen, gRtLayersOpen;
extern std::string gSndNewChannelName;

// Estado da aba Tags (alias digitado, alvo, renomeacao, mensagem).
struct TagsFormState {
  std::string msg;
  std::string alias;
  int target = 1;              // indice em editor::kBuiltinTags
  int renaming = -1;           // indice da tag em renomeacao, ou -1
  std::string renameBuf;
};
extern TagsFormState gTagsForm;

// Estado das linhas do topo de Settings (presets de configuracao).
struct ConfigFormState {
  std::string name = "preset 1";      // "Config Name:" (valor padrao pedido)
  std::string msg;                    // feedback curto (Saved / erro); fica ate a proxima acao
  editor::usability::ConfirmArm arm;  // Delete: 1o clique arma, 2o apaga
};
extern ConfigFormState gCfgForm;

// Abre o browser de arquivo (.json) na pasta <projeto>/Configs.
void openConfigPicker(editor::Editor& ed);

// <projeto>/Configs/<nome limpo>.json do campo Config Name, ou "" se o nome for invalido.
std::string cfgPathForName(editor::Editor& ed);

// Caminho do Sol (Global Light) desta cena, ou nullptr: a primeira entidade com o componente.
editor::GlobalLight* settingsSunLight(editor::Editor& ed);

namespace settings_controller_detail {

// Tamanho (saida) usado para mostrar a resolucao de render do FSR: o tamanho fixo do Game, ou 1920x1080 de referencia
// quando o Game acompanha a janela.
void fsrOutputSize(editor::Editor& ed, int& w, int& h);

}  // namespace settings_controller_detail

// Opcoes do combo de imagem de um lado da skybox: "(none)" e os arquivos de imagem de Assets. Se o arquivo atual nao
// estiver na pasta, entra no fim para o combo continuar mostrando o que a cena usa.
std::vector<std::string> skyFaceOptions(editor::Editor& ed, int face);

// Linhas da secao Game.
void addGameRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Categoria Quality (linhas depois dos controles fixos de AA/FPS/pixel): os tres presets de qualidade.
// Os ids e o applyFormRequest sao os mesmos de antes; so mudou o lugar onde aparecem.
void addQualityRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Bloco "Upscaling FSR" (categoria Optimization And Tools; o Graphics preset foi para Quality).
void addFsrRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Linhas extras da categoria Interface (depois dos presets): escala da interface e renderizacao ociosa.
void addInterfaceExtraRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Linhas da categoria Optimization: culling, Hi-Z, buffers/cache e simplificacao de malhas.
void addOptimizingRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Grupo "Texture compression" (fim da categoria Optimization And Tools; texture_cache.hpp).
void addTextureRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Linhas da secao Language (drawLanguageTab).
void addLanguageRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Linhas da secao Physics. Nao marca nada como sujo.
void addPhysicsRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Linhas da secao Light (cena 2D, sol, ambiente/exposicao, orcamento e clusters).
void addLightRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Linhas da secao Shadows (sombras do sol, qualidade, sombras pontuais/spot e oclusao ambiente).
void addShadowsRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Categoria Advanced Light: SSR, luz volumetrica, GI por sondas e SSP.
void addAdvancedLightRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Linhas da categoria Raytracing (Settings > Raytracing): mestre, backend, sombras por raio, AO, reflexos e GI.
// Os ids sao os mesmos de antes (applyFormRequest continua tratando cada um). O status da GPU fica no topo, para mostrar
// se o dispositivo tem ray tracing antes de o usuario mexer nas opcoes.
void addRaytracingRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Linhas de pos-processamento global (categoria Post Processing): Tone mapping, Bloom, Fog e PostFx.
void addPostRows(editor::Editor& ed, editor::settings_form::Rows& rows);

void addSoundRows(editor::Editor& ed, editor::settings_form::Rows& rows);

void addExportRows(editor::Editor& ed, editor::settings_form::Rows& rows);

void addPlatformRows(editor::Editor& ed, editor::settings_form::Rows& rows);

void addAndroidRows(editor::Editor& ed, editor::settings_form::Rows& rows);

void addAndroidGraphicsRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Linhas da secao Tags. Tags internas, ligacoes, criar ligacao, tags do projeto e renomeacao.
void addTagsRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Linhas da secao Project (drawProjectTab).
void addProjectRows(editor::Editor& ed, editor::settings_form::Rows& rows);

// Aplica um pedido de linha (settings_form.hpp) no Editor: grava o valor do controle.
// Slider usa value; Check usa on; Dropdown e Radio usam index; Text usa text; Button ignora os outros campos.
void applyFormRequest(editor::Editor& ed, int id, float value, bool on, int index, const std::string& text);
