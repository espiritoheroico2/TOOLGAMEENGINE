#pragma once

// Controlador da janela Settings (SpriteUI): estado de roteamento/janela, DSL de linhas do formulario,
// construtores das secoes, despacho de pedidos (applyFormRequest), snapshot Values, autoteste de layout
// (selfTestSettingsLayout) e alvo de mudancas (SettingsEditorTarget).
//
// Inclusao em apps/editor/main.cpp: incluir no topo junto aos demais #include "..." (fora de `namespace {`).

#include "assets_panel.hpp"
#include "config_preset.hpp"
#include "editor_persistence.hpp"
#include "editor_state.hpp"
#include "free_values.hpp"
#include "i18n.hpp"
#include "ntbc_import.hpp"
#include "panel_router.hpp"
#include "press_owner.hpp"
#include "selftest.hpp"
#include "settings_bridge.hpp"
#include "settings_changes.hpp"
#include "settings_form.hpp"
#include "settings_model.hpp"
#include "settings_panel.hpp"
#include "skybox.hpp"
#include "sui_palette.hpp"
#include "sui_panel.hpp"
#include "tooltip.hpp"
#include "ui_anim_color.hpp"
#include "ui_style.hpp"
#include "usability_hints.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

// ======================================================================================================
// 1. Estado de janela, roteamento de ponteiro e camada de tooltip
// ======================================================================================================

inline bool gSettingsFrame = false;                     // a janela Configuracoes esta aberta neste quadro
inline editor::sui::Box gSettingsRect{};                // area da janela (faixa e conteudo), em pixels
inline editor::panel_router::PanelRouter gPanelRouter;  // quem recebe ponteiro quando paineis SpriteUI se sobrepoem
inline editor::press_owner::PressOwner gPressOwner;     // clique tomado por menu/lista/aba/janela nao atravessa para a Scene/Game

// Eventos de ponteiro (os que o roteador decide). Teclado nao passa por ele.
inline bool isPointerEvent(const SDL_Event& e) {
  return e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP ||
         e.type == SDL_EVENT_MOUSE_MOTION || e.type == SDL_EVENT_MOUSE_WHEEL;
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

// Camada de tooltip no fim do quadro, por cima de tudo: desenha o balao do Settings (tip) e, se dado, o da janela Scenes.
// Usa a mesma fonte ja carregada (TextAtlasSet) e o mesmo renderizador SpriteUI das janelas.
struct TooltipLayer {
  editor::tooltip::Tooltip tip;                         // balao do Settings
  editor::sui::Canvas canvas;
  editor::sui::SpriteUiSdlRenderer& sdl;
  ToolEngine::SpriteUi::Rendering::RenderExtractor extractor;
  ToolEngine::SpriteUi::Rendering::FramePacket packet;
  std::uint64_t frameId = 0;

  TooltipLayer(const editor::sui::TextAtlasSet& text, editor::sui::SpriteUiSdlRenderer& r)
      : canvas{text}, sdl{r} {}

  // `extra`: outro Tooltip a desenhar no mesmo quadro (o da Scenes); pode ser nullptr.
  bool draw(SDL_Renderer* renderer, float w, float h, editor::tooltip::Tooltip* extra) {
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
};

// ======================================================================================================
// 2. DSL de linhas (formrow) e IDs de formulario (FormId)
// ======================================================================================================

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
inline Row Slide(int id, std::string label, float value, float lo, float hi, bool asInt = false,
                 std::string note = {}, bool enabled = true) {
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
inline std::string channel(const char* key, const char* c) { return std::string(editor::T(key)) + " (" + c + ")"; }
} // namespace formrow

// Ids das linhas genericas (settings_form.hpp). Cada campo editavel e cada botao tem um id; as faixas de cada secao
// ficam juntas. Os ids de Tags com varios itens (Remove link, Rename) somam o indice da ligacao ou da tag.
enum FormId : int {
  // Config presets (50): topo de Settings (os numeros batem com settings_form::DefaultTip)
  kCfgEdit = 50, kCfgName, kCfgSave, kCfgDelete,
  // Game (100)
  kGameGridScene = 100, kGameGridGame, kGameGizmos, kGameSplit, kGameSplitFill, kGameSkyEnabled, kGameSelOutline,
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
  kLitAmbR, kLitAmbG, kLitAmbB, kLitSunShadow, kLitSunA,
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
  kGiNormalBias = 3920, kGiViewBias = 3921, kGiWallMask = 3922, kGiVisSharp = 3923, kGiDebugMode = 3924,
  kGiFarSpacing = 3925, kGiDualCascade = 3926, kGiMultiBounce = 3927, kGiContactGi = 3928,
  kLitRenderPath = 3929,
  kVolMotes = 3930, kVolMotesDensity = 3931, kVolMotesSize = 3932, kVolMotesSpeed = 3933, kVolMotesBrightness = 3934,
  kLitBloom = 780, kLitBloomStrength,
  kLitAmbient = 790, kLitPreExposure,
  kLitPostEnabled = 800, kLitPostExposure, kLitPostContrast, kLitPostSaturation, kLitPostTintR, kLitPostTintG,
  kLitPostTintB, kLitPostTintStrength, kLitPostVignette, kLitPostVignetteSize, kLitPostSharpen, kLitPostReset,
  kLitTonemapMode,
  kBg2dR = 880, kBg2dG, kBg2dB,              // cor de fundo da cena 2D (sceneInfo.background), so aparece em cena 2D
  kSndFormat = 890, kSndStereo, kSndMode, kSndNewName, kSndAdd,
  kExpPlatform = 910, kExpAppName, kExpCompress, kExpStrip, kExpOpenWindow,
  kPlatDirectStorage = 920, kPlatShaderCache,
  kNtbcOnImport = 930, kNtbcSteps, kNtbcBc4, kNtbcCompressAll,   // Optimization And Tools > NTBC texture compression
  kLitSsrRecvBase = 3000, kLitSsrEmitBase = 3100,   // RenderLayers no SSR (id 0..63)
  kSndVolBase = 3200, kSndMuteBase = 3300, kSndDelBase = 3400,
  kLitRtLayerBase = 3700,   // RenderLayers no Ray Tracing (id 0..63)
};

// ======================================================================================================
// 3. Subestado de abas, presets de configuracao e helpers de consulta
// ======================================================================================================

inline bool gSsrRecvOpen = false, gSsrEmitOpen = false, gRtLayersOpen = false;
inline std::string gSndNewChannelName = "Voice";

// Estado da aba Tags (alias digitado, alvo, renomeacao, mensagem).
struct TagsFormState {
  std::string msg;
  std::string alias;
  int target = 1;              // indice em editor::kBuiltinTags
  int renaming = -1;           // indice da tag em renomeacao, ou -1
  std::string renameBuf;
};
inline TagsFormState gTagsForm;

// Estado das linhas do topo de Settings (presets de configuracao).
struct ConfigFormState {
  std::string name = "preset 1";      // "Config Name:" (valor padrao pedido)
  std::string msg;                    // feedback curto (Saved / erro); fica ate a proxima acao
  editor::usability::ConfirmArm arm;  // Delete: 1o clique arma, 2o apaga
};
inline ConfigFormState gCfgForm;

// Quais APIs de render estao compiladas (o radio so mostra essas).
inline std::array<bool, editor::settings_bridge::kApiCount> settingsApiBuilt() {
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
inline std::mutex& cfgPickMutex() { static std::mutex m; return m; }
inline std::string& cfgPickPath() { static std::string p; return p; }

// Abre o browser de arquivo (.json) na pasta <projeto>/Configs.
inline void openConfigPicker(editor::Editor& ed) {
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

// Chamar uma vez por quadro antes de settingsValues(): aplica no ed.sceneInfo o arquivo escolhido no dialogo.
inline void applyPendingConfigPick(editor::Editor& ed) {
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

// <projeto>/Configs/<nome limpo>.json do campo Config Name, ou "" se o nome for invalido.
inline std::string cfgPathForName(editor::Editor& ed) {
  const std::string clean = editor::config_preset::sanitizeName(gCfgForm.name);
  if (clean.empty()) return {};
  return (std::filesystem::path(editor::config_preset::folder(ed.project.root.string())) / (clean + ".json")).string();
}

// Caminho do Sol (Global Light) desta cena, ou nullptr: a primeira entidade com o componente.
inline editor::GlobalLight* settingsSunLight(editor::Editor& ed) {
  tool::Entity sun;
  ed.scene.world().each<editor::GlobalLight>([&](tool::Entity e, editor::GlobalLight&) {
    if (!ed.scene.world().alive(sun)) sun = e;
  });
  return ed.scene.world().alive(sun) ? ed.scene.world().get<editor::GlobalLight>(sun) : nullptr;
}

namespace settings_controller_detail {
// Cache local de imagens de Assets (equivalente a assetsOfKind(..., Image) para manter o header autossuficiente).
// Reescaneia apenas quando o diretorio do projeto muda ou quando assetsRevision() muda (touchAssets() na criacao/importacao/remocao).
inline const std::vector<std::string>& cachedImageAssets(const editor::Editor& ed) {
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

// Tamanho (saida) usado para mostrar a resolucao de render do FSR: o tamanho fixo do Game, ou 1920x1080 de referencia
// quando o Game acompanha a janela.
inline void fsrOutputSize(editor::Editor& ed, int& w, int& h) {
  if (!ed.fixedRes(w, h)) { w = 1920; h = 1080; }
}
} // namespace settings_controller_detail

// Opcoes do combo de imagem de um lado da skybox: "(none)" e os arquivos de imagem de Assets. Se o arquivo atual nao
// estiver na pasta, entra no fim para o combo continuar mostrando o que a cena usa.
inline std::vector<std::string> skyFaceOptions(editor::Editor& ed, int face) {
  std::vector<std::string> opts{std::string(editor::T("(none)"))};
  const std::string cur = ed.sceneInfo.sky.face[face];
  const std::vector<std::string>& list = settings_controller_detail::cachedImageAssets(ed);
  opts.insert(opts.end(), list.begin(), list.end());
  if (!cur.empty() && std::find(list.begin(), list.end(), cur) == list.end()) opts.push_back(cur);
  return opts;
}

// Tamanho em bytes para a linha de status do NTBC: B, KB ou MB.
inline std::string ntbcBytesText(std::uint64_t b) {
  if (b < 1024ull) return editor::F("%llu B", static_cast<unsigned long long>(b));
  if (b < 1024ull * 1024ull) return editor::F("%.1f KB", static_cast<double>(b) / 1024.0);
  return editor::F("%.2f MB", static_cast<double>(b) / (1024.0 * 1024.0));
}

// Chamar uma vez por quadro (thread principal): entrega o resultado do lote que acabou, recarrega as texturas que ganharam
// um .ntbc e comeca o proximo lote da fila (importacoes e "Compress all").
inline void tickNtbc(editor::Editor& ed) {
  namespace ni = ::editor::ntbc_import;
  ni::Service& sv = ni::service();
  ni::BatchSummary done;
  if (sv.job.poll(done)) {
    sv.last = std::move(done);
    sv.hasLast = true;
    for (const auto& f : sv.running) ed.lib.reloadTexture(ed.project.relative(f));
    sv.running.clear();
    ed.statusLine = editor::F("NTBC: %d of %d textures compressed.", sv.last.compressed, sv.last.total);
    ed.requestFrame();
  }
  if (!sv.job.running() && !sv.pending.empty()) {
    sv.running = std::move(sv.pending);
    sv.pending.clear();
    sv.job.start(sv.running, ed.projSettings.ntbc);
  }
  if (sv.job.running()) ed.requestFrame();   // o andamento do Settings atualiza sozinho
}

// ======================================================================================================
// 4. Construtores de linhas das secoes (add*Rows)
// ======================================================================================================

// Linhas do topo de Settings: Edit config, Config Name, Save e Delete.
inline void addConfigRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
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

// Linhas da secao Game.
inline void addGameRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  using editor::F;
  rows.push_back(Head(T("Grid and gizmos")));
  rows.push_back(Check(kGameGridScene, T("Show grid in the Scene window"), ed.showGridScene));
  rows.push_back(Check(kGameGridGame, T("Show grid in the Game window"), ed.showGridGame));
  rows.push_back(Check(kGameGizmos, T("Show gizmos (cameras, lights, sounds)"), ed.showGizmos));
  rows.push_back(Check(kGameSelOutline, T("Show selection outline on the object"), ed.showSelectionOutline));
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

// Categoria Quality (linhas depois dos controles fixos de AA/FPS/pixel): os tres presets de qualidade.
// Os ids e o applyFormRequest sao os mesmos de antes; so mudou o lugar onde aparecem.
inline void addQualityRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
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

// Bloco "Upscaling FSR" (categoria Optimization And Tools; o Graphics preset foi para Quality).
inline void addFsrRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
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
    settings_controller_detail::fsrOutputSize(ed, ow, oh);
    const float s = ed.renderScaleNow();
    const int rw = std::max(1, static_cast<int>(static_cast<float>(ow) * s));
    const int rh = std::max(1, static_cast<int>(static_cast<float>(oh) * s));
    rows.push_back(Note(F("Render %dx%d -> %dx%d", rw, rh, ow, oh)));
  }
  rows.push_back(Dim(T("While FSR is on, the render scale comes from the quality mode.")));
}

// Linhas extras da categoria Interface (depois dos presets): escala da interface e renderizacao ociosa.
inline void addInterfaceExtraRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  rows.push_back(Head(T("Interface")));
  rows.push_back(Slide(kOptUiScale, T("UI scale"), ed.theme.scale,
                       ::editor::settings_model::kInterfaceScaleMin, ::editor::settings_model::kInterfaceScaleMax));
  rows.push_back(Toggle(kOptIdle, T("Idle rendering"), ed.idleRendering));
  rows.push_back(Toggle(kOptUiAnim, T("UI animations"), editor::uianim::enabled()));
}

// Linhas da categoria Optimization: culling, Hi-Z, buffers/cache e simplificacao de malhas.
inline void addOptimizingRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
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

// Grupo "NTBC texture compression" (fim da categoria Optimization And Tools). Opcoes em project.json (bloco "ntbc").
inline void addNtbcRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  using editor::F;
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
    rows.push_back(Note(F("Last run: %d of %d textures compressed, %d skipped (transparency), %d errors.",
                          b.compressed, b.total, b.skippedAlpha, b.errors)));
    rows.push_back(Dim(F("Disk: %s (images) -> %s (.ntbc). Estimated VRAM saved: %s.",
                         ntbcBytesText(b.bytesBefore).c_str(), ntbcBytesText(b.bytesAfter).c_str(),
                         ntbcBytesText(b.vramSaved).c_str())));
    if (b.errors > 0) rows.push_back(Dim(F("First error: %s", b.firstError.c_str())));
  }
  rows.push_back(Dim(T("BC1 makes a texture 8x smaller on the GPU. The .ntbc file is only used while it is newer than its image.")));
}

// Linhas da secao Language (drawLanguageTab).
inline void addLanguageRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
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

// Linhas da secao Physics. Nao marca nada como sujo.
inline void addPhysicsRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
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

// Linhas da secao Light (cena 2D, sol, ambiente/exposicao, orcamento e clusters).
inline void addLightRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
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
    rows.push_back(Slide(kLitSunA, channel("Light color", "A"), g->color[3], 0.f, 1.f));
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

// Linhas da secao Shadows (sombras do sol, qualidade, sombras pontuais/spot e oclusao ambiente).
inline void addShadowsRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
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
inline void addAdvancedLightRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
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
  rows.push_back(Toggle(kVolMotes, T("Light beam motes"), L.volMotes));
  rows.push_back(Slide(kVolMotesDensity, T("Motes amount"), L.volMotesDensity, 0.f, 2.f, false, {}, L.volMotes));
  rows.push_back(Slide(kVolMotesSize, T("Motes size"), L.volMotesSize, 0.005f, 0.15f, false, {}, L.volMotes));
  rows.push_back(Slide(kVolMotesSpeed, T("Motes speed"), L.volMotesSpeed, 0.f, 3.f, false, {}, L.volMotes));
  rows.push_back(Slide(kVolMotesBrightness, T("Motes brightness"), L.volMotesBrightness, 0.f, 5.f, false, {}, L.volMotes));
  const int giRaysIdx = (L.probeGiRaysPerProbe <= 48u) ? 0
                      : (L.probeGiRaysPerProbe <= 80u ? 1
                      : (L.probeGiRaysPerProbe <= 112u ? 2
                      : (L.probeGiRaysPerProbe <= 192u ? 3 : 4)));
  const int giDbgMode = L.probeGiDebugMode != 0 ? std::clamp(L.probeGiDebugMode, 0, 3) : (L.probeGiDebug ? 1 : 0);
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
  rows.push_back(Slide(kGiHysteresis, T("Temporal hysteresis"), L.probeGiHysteresis, 0.80f, 0.98f, false, {}, L.probeGi));
  rows.push_back(Slide(kGiNormalBias, T("Normal bias scale"), L.probeGiNormalBiasScale, 0.25f, 2.5f, false, {}, L.probeGi));
  rows.push_back(Slide(kGiViewBias, T("View bias scale"), L.probeGiViewBiasScale, 0.25f, 2.5f, false, {}, L.probeGi));
  rows.push_back(Slide(kGiWallMask, T("Wall-mask strictness"), L.probeGiWallMaskStrict, 0.f, 1.f, false, {}, L.probeGi));
  rows.push_back(Slide(kGiVisSharp, T("Visibility sharpness"), L.probeGiVisSharpness, 1.f, 64.f, false, {}, L.probeGi));
  rows.push_back(Check(kGiDebug, T("Debug: show GI probes"), giDbgMode != 0, L.probeGi));
  rows.push_back(Drop(kGiDebugMode, T("Debug visualization mode"),
                      {T("Off"), T("Irradiance"), T("Probe State"), T("WallMask & BorderFade")},
                      giDbgMode, L.probeGi));
  rows.push_back(Dim(T("Smaller spacing: more detail, shorter reach (16 probes around the camera).")));
  rows.push_back(Dim(T("With this on, ray-traced GI is not added (it would count the same light twice).")));
  rows.push_back(Head(T("World Subsurface Prismatic (SSP)")));
  rows.push_back(Check(kLitSssPrismatic, T("Subsurface Prismatic (stylized SSS)"), ed.sssCurve.enabled));
  rows.push_back(Btn(kLitSssOpen, T("Edit Subsurface curve")));
}

// Linhas da categoria Raytracing (Settings > Raytracing): mestre, backend, sombras por raio, AO, reflexos e GI.
// Os ids sao os mesmos de antes (applyFormRequest continua tratando cada um). O status da GPU fica no topo, para mostrar
// se o dispositivo tem ray tracing antes de o usuario mexer nas opcoes.
inline void addRaytracingRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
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
  rows.push_back(Check(kLitRtAo,
                       (L.rtAo && (L.ssao || L.probeGi))
                           ? T("Ray-traced ambient occlusion (Light Prism) - inactive: SSAO/GTAO or probe GI is on")
                           : T("Ray-traced ambient occlusion (Light Prism)"),
                       L.rtAo, L.rayTracing));
  rows.push_back(Slide(kLitRtAoRays, T("RT AO rays per pixel"), u32f(L.rtAoRays), 1.f, 64.f, true, {}, L.rayTracing && L.rtAo));
  rows.push_back(Slide(kLitRtAoRadius, T("RT AO radius (m)"), L.rtAoRadius, 0.05f, 5.f, false, {}, L.rayTracing && L.rtAo));
  rows.push_back(Head(T("Reflections and illumination")));
  rows.push_back(Check(kLitRtRefl, T("Ray-traced reflections (Light Prism)"), L.rtReflections, L.rayTracing));
  rows.push_back(Slide(kLitRtReflDist, T("RT reflection distance (m)"), L.rtReflectionDistance, 1.f, 200.f, false, {}, L.rayTracing && L.rtReflections));
  rows.push_back(Check(kLitRtGi,
                       (L.rtGi && L.probeGi) ? T("Ray-traced illumination (GI) - inactive: probe GI is on")
                                             : T("Ray-traced illumination (GI)"),
                       L.rtGi, L.rayTracing));
  rows.push_back(Slide(kLitRtGiRays, T("RT GI rays per pixel"), u32f(L.rtGiRays), 1.f, 16.f, true, {}, L.rayTracing && L.rtGi));
  rows.push_back(Slide(kLitRtGiDist, T("RT GI distance (m)"), L.rtGiDistance, 0.5f, 50.f, false, {}, L.rayTracing && L.rtGi));
}

// Linhas de pos-processamento global (categoria Post Processing): Tone mapping, Bloom, Fog e PostFx.
inline void addPostRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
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

inline void addSoundRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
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
}

inline void addExportRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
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

inline void addPlatformRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
  using namespace formrow;
  using editor::T;
  const auto& pl = ed.projSettings.platform;
  rows.push_back(Head(T("Platform & Runtime Storage")));
  rows.push_back(Check(kPlatDirectStorage, T("DirectStorage streaming"), pl.directStorage));
  rows.push_back(Check(kPlatShaderCache, T("Persistent GPU shader cache"), pl.shaderCache));
  rows.push_back(Dim(T("Saved in project.json for runtime and exported builds.")));
}

// Linhas da secao Tags. Tags internas, ligacoes, criar ligacao, tags do projeto e renomeacao.
inline void addTagsRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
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
inline void addProjectRows(editor::Editor& ed, editor::settings_form::Rows& rows) {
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

// ======================================================================================================
// 5. Despacho de pedidos de formulario por dominio (applyFormRequest)
// ======================================================================================================

namespace settings_controller_detail {

inline bool applyConfigFormRequest(editor::Editor& ed, int id, const std::string& text) {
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

inline bool applyGameFormRequest(editor::Editor& ed, int id, float value, bool on, int index) {
  switch (id) {
    case kGameGridScene: ed.showGridScene = on; ed.settingsDirty = true; return true;
    case kGameGridGame: ed.showGridGame = on; ed.settingsDirty = true; return true;
    case kGameGizmos: ed.showGizmos = on; ed.settingsDirty = true; return true;
    case kGameSelOutline: ed.showSelectionOutline = on; ed.settingsDirty = true; return true;
    case kGameSplit:
      ed.sceneInfo.splitVertical = ::editor::settings_model::SplitIsVertical(index);
      ed.settingsDirty = true;
      return true;
    case kGameSplitFill: ed.sceneInfo.splitFill = on; ed.settingsDirty = true; return true;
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

inline bool applyPhysicsFormRequest(editor::Editor& ed, int id, float value, bool on) {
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

inline bool applyOptimizingFormRequest(editor::Editor& ed, int id, float value, bool on, int index) {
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

inline bool applyLanguageFormRequest(editor::Editor& ed, int id, int index) {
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

inline bool applyProjectFormRequest(editor::Editor& ed, int id, float value, const std::string& text) {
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

inline bool applyTagsFormRequest(editor::Editor& ed, int id, int index, const std::string& text) {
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

inline bool applyLightingFormRequest(editor::Editor& ed, int id, float value, bool on, int index) {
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
    case kLitAerialMax: r.aerialFog.maxOpacity = std::clamp(value, 0.f, 1.f); ed.settingsDirty = true; return true;
    // Fundo da cena 2D (RGB 0..1): a cor e usada como limpeza da vista em cena 2D (ver editor_state.hpp)
    case kBg2dR: case kBg2dG: case kBg2dB:
      ed.sceneInfo.background[id - kBg2dR] = std::clamp(value, 0.f, 1.f);
      ed.settingsDirty = true;
      return true;
    // Sol (so existe com um GlobalLight na cena)
    case kLitSunR: case kLitSunG: case kLitSunB: case kLitSunA: case kLitSunIntensity:
    case kLitSunAzimuth: case kLitSunElevation:
    case kLitAmbR: case kLitAmbG: case kLitAmbB: case kLitSunShadow: {
      editor::GlobalLight* g = settingsSunLight(ed);
      if (!g) return true;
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
      L.probeGiDebugMode = on ? (L.probeGiDebugMode != 0 ? std::clamp(L.probeGiDebugMode, 1, 3) : 1) : 0;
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
    case kGiWallMask:
      L.probeGiWallMaskStrict = std::clamp(value, 0.f, 1.f);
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
      L.probeGiDebugMode = std::clamp(index, 0, 3);
      L.probeGiDebug = (L.probeGiDebugMode != 0);
      ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVol: L.volumetric = on; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolIntensity: L.vol.intensity = value; ed.settingsDirty = true; ed.requestFrame(); return true;
    case kVolDistance: L.vol.distance = value; ed.settingsDirty = true; ed.requestFrame(); return true;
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
  return false;
}

inline bool applySoundFormRequest(editor::Editor& ed, int id, float value, bool on, int index, const std::string& text) {
  if (id >= kSndVolBase && id < kSndVolBase + 32) {
    const std::size_t idx = static_cast<std::size_t>(id - kSndVolBase);
    if (idx < ed.projSettings.audio.channels.size()) {
      ed.projSettings.audio.channels[idx].volume = value;
      ed.projSettings.save(ed.project);
    }
    return true;
  }
  if (id >= kSndMuteBase && id < kSndMuteBase + 32) {
    const std::size_t idx = static_cast<std::size_t>(id - kSndMuteBase);
    if (idx < ed.projSettings.audio.channels.size()) {
      ed.projSettings.audio.channels[idx].muted = on;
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

inline bool applyExportFormRequest(editor::Editor& ed, int id, bool on, int index, const std::string& text) {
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

inline bool applyNtbcPlatformFormRequest(editor::Editor& ed, int id, float value, bool on) {
  if (id == kNtbcOnImport) { ed.projSettings.ntbc.compressOnImport = on; ed.projSettings.save(ed.project); return true; }
  if (id == kNtbcSteps) {
    ed.projSettings.ntbc.trainSteps = ::editor::ntbc_import::Settings::clampSteps(static_cast<int>(value + 0.5f));
    ed.projSettings.save(ed.project);
    return true;
  }
  if (id == kNtbcBc4) { ed.projSettings.ntbc.bc4SingleChannel = on; ed.projSettings.save(ed.project); return true; }
  if (id == kNtbcCompressAll) {
    if (!::editor::ntbc_import::service().job.running())
      ::editor::ntbc_import::enqueue(::editor::ntbc_import::listImages(ed.project.assetsDir()));
    ed.requestFrame();
    return true;
  }
  if (id == kPlatDirectStorage) { ed.projSettings.platform.directStorage = on; ed.projSettings.save(ed.project); return true; }
  if (id == kPlatShaderCache) { ed.projSettings.platform.shaderCache = on; ed.projSettings.save(ed.project); return true; }
  return false;
}

} // namespace settings_controller_detail

// Aplica um pedido de linha (settings_form.hpp) no Editor: grava o valor do controle.
// Slider usa value; Check usa on; Dropdown e Radio usam index; Text usa text; Button ignora os outros campos.
inline void applyFormRequest(editor::Editor& ed, int id, float value, bool on, int index, const std::string& text) {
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
  (void)D::applyNtbcPlatformFormRequest(ed, id, value, on);
}

// ======================================================================================================
// 6. Snapshot Values e SelfTest de layout
// ======================================================================================================

inline editor::settings_panel::Values settingsValues(editor::Editor& ed,
                                                     const editor::settings_panel::SettingsPanel* panel = nullptr) {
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
    editor::settings_form::Rows rows; addFsrRows(ed, rows); addOptimizingRows(ed, rows); addNtbcRows(ed, rows); return rows;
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

// Selftest da reorganizacao do Settings (docs/planos/settings_reorganizacao.md): quais grupos e opcoes ficam em cada
// categoria e em que ordem. Roda dentro do runSelfTest (selftest.hpp) com o Editor do teste.
inline void selfTestSettingsLayout(editor::Editor& ed, const editor::SelfTestCheck& check) {
  namespace smod = ::editor::settings_model;
  using editor::settings_form::RowKind;
  const editor::settings_panel::Values v = settingsValues(ed);
  auto heads = [](const editor::settings_form::Rows& rows) {
    std::vector<std::string> h;
    for (const auto& r : rows) if (r.kind == RowKind::Heading) h.push_back(r.label);
    return h;
  };
  auto indexOfId = [](const editor::settings_form::Rows& rows, int id) {
    for (std::size_t i = 0; i < rows.size(); ++i)
      if (rows[i].id == id && rows[i].kind != RowKind::Heading && rows[i].kind != RowKind::Note) return static_cast<int>(i);
    return -1;
  };
  auto indexOfHead = [](const editor::settings_form::Rows& rows, const char* label) {
    for (std::size_t i = 0; i < rows.size(); ++i)
      if (rows[i].kind == RowKind::Heading && rows[i].label == label) return static_cast<int>(i);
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
            indexOfId(quality, kLitTier) > indexOfId(quality, kRtPreset) &&
            indexOfId(quality, kLitRenderPath) > indexOfId(quality, kLitTier),
        "Settings layout: Quality holds the Graphics preset, RT preset, Light Prism quality and Renderer combos in order");
  check(indexOfId(opt, kOptGraphicsPreset) < 0 && indexOfHead(opt, "Graphics preset") < 0,
        "Settings layout: Optimization And Tools no longer has the Graphics preset");
  check(indexOfId(rt, kRtPreset) < 0 && indexOfHead(rt, "Preset") < 0,
        "Settings layout: Raytracing no longer has the preset group");
  check(!rt.empty() && rt.front().kind == RowKind::Note,
        "Settings layout: Raytracing still starts with the GPU status line");
  check(indexOfId(light, kLitTier) < 0 && indexOfId(shadows, kLitTier) < 0,
        "Settings layout: Light and Shadows no longer have the quality preset combo");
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
                           kVolDustSpeed, kVolSteps, kVolMotes, kVolMotesDensity, kVolMotesSize, kVolMotesSpeed, kVolMotesBrightness,
                           kGi, kGiIntensity, kGiMinAmbient, kGiSpacing, kGiDebug,
                           kGiPreset, kGiGridRes, kGiRays, kGiBudget, kGiHysteresis, kGiNormalBias, kGiViewBias, kGiWallMask, kGiVisSharp, kGiDebugMode,
                           kLitSsao, kLitAoMethod,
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
  check(hasLabel(shadows, "Enable shadows light prism"),
        "Settings layout: the light prism shadows toggle is named Enable shadows light prism");
  check(indexOfHead(adv, "World Subsurface Prismatic (SSP)") >= 0,
        "Settings layout: Advanced Light names the SSP group World Subsurface Prismatic (SSP)");
  const auto optHeads = heads(opt);
  check(!optHeads.empty() && optHeads.back() == "NTBC texture compression",
        "Settings layout: NTBC texture compression is the last group of Optimization And Tools");
  check(hasLabel(opt, "Compress textures on import (NTBC)") && hasLabel(opt, "Compression quality (training steps)") &&
            hasLabel(opt, "BC4 for single-channel maps") && hasLabel(opt, "Compress all project textures"),
        "Settings layout: the four NTBC options exist");
}

// ======================================================================================================
// 7. Alvo SettingsEditorTarget (settings_changes.hpp)
// ======================================================================================================

// Alvo dos pedidos da janela Configuracoes (settings_changes.hpp): cada metodo grava um campo no Editor
// (marca o modo de janela como sujo, troca de API pelo applyApi etc.).
struct SettingsEditorTarget {
  editor::Editor& ed;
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
  void syncThemeBase() { editor::syncThemeBaseFrom(ed); }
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
  void setVsync(bool on) { ed.vsync = on; ed.fpsDirty = true; ed.settingsDirty = true; }
  void setFps(int i) { ed.fpsMode = (i >= 1 && i <= 3) ? i : 4; ed.fpsDirty = true; ed.settingsDirty = true; }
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
