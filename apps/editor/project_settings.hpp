// ToolEngine Editor - configuracoes DO PROJETO (Project/project.json): ligacoes entre tags e preset de exportacao.
//
// TAGS PRE-DEFINIDAS: algumas tags tem significado para a engine ("Principal" = camera ativa do jogo, "player",
// "enemy"). Elas nao podem ser renomeadas. Para usar outro nome no seu projeto, crie sua tag (ex.: "jogador") e
// LIGUE-A a uma pre-definida em Settings > Tags: a engine passa a tratar "jogador" como "player".
//
// EXPORTACAO: "Editor info" guarda os dados do estudio/criador (usados no pacote e no export.json). O jogo
// exportado e uma copia do proprio editor em modo --player mais a pasta Data/Project (ver export.hpp).
//
// SEGURANCA: o arquivo e texto editavel -> toda leitura limita tamanho/quantidade e so aceita alvos conhecidos.
#pragma once
#include "texture_cache.hpp"
#include "project.hpp"
#include "project_engine_settings.hpp"
#include "render_layers.hpp"
#include "settings_model.hpp"

#include <algorithm>
#include <cmath>
#include <array>
#include <string>
#include <vector>

namespace editor {

struct BuiltinTag { const char* name; const char* meaning; };
inline constexpr std::array<BuiltinTag, 4> kBuiltinTags = {{
  {"Principal", "Main game camera (player 1)"},
  {"player", "The player object"},
  {"enemy", "Enemies / things that attack the player"},
  {"SplitScreen", "Camera of another local player: shares the screen with the main camera (up to 4)"},
}};
inline bool isBuiltinTag(const std::string& n) { for (auto& b : kBuiltinTags) if (n == b.name) return true; return false; }

struct TagLink { std::string alias, target; };  // alias (tag do usuario) -> target (tag pre-definida)

// Plataformas de exportacao previstas (ver doc de design, secao de exportacao).
inline constexpr std::array<const char*, 6> kExportPlatforms = {"Windows x64", "Windows ARM64", "Linux x64", "Android (ARM64)", "Web (WebAssembly)", "UWP"};
// Quais plataformas ESTE build consegue exportar: a copia do editor so roda no sistema em que foi compilada.
// Windows x64 no build Windows, Linux x64 no build Linux. Android, Web e UWP ainda precisam de toolchain proprio.
inline bool platformAvailable(int i) {
#if defined(_WIN32)
  return i == 0;
#elif defined(__linux__)
  return i == 2;
#else
  return false;
#endif
}

struct ExportPreset {
  int platform = 0;                // indice em kExportPlatforms
  char appName[48] = "MyGame";
  char exeName[64] = "";           // vazio = usa projectName sanitizado
  char iconPath[160] = "";         // caminho relativo dentro do projeto (.ico/.png)
  bool compressAssets = true, stripEditorData = true;
  // Configuracoes de exportacao Android (nunca armazena senhas de keystore em texto puro).
  char androidApplicationId[96] = "com.example.mygame";
  int androidVersionCode = 1;
  char androidVersionName[32] = "1.0.0";
  int androidMinSdk = 24;
  int androidTargetSdk = 36;
  int androidOutputFormat = 0;     // 0=APK, 1=AAB Play Store, 2=Pacote .toolpack
  char androidKeystorePath[160] = "";
  char androidKeyAlias[64] = "";
  bool androidSignRelease = false;
};

struct AudioChannelDef {
  std::string name = "Master";
  float volume = 1.f;
  bool muted = false;
};

struct AudioSettings {
  int format = 0;       // 0 = PCM 32-bit Float, 1 = PCM 16-bit, 2 = Compressed (Vorbis/Opus)
  bool stereo = true;   // true = Stereo, false = Mono
  int outputMode = 0;   // 0 = Headset, 1 = Speakers, 2 = TV
  int maxVoices = 256;  // 16..512
  bool hrtfEnabled = false;
  float dopplerFactor = 1.f;
  bool reverbEnabled = false;
  float reverbWet = 0.3f;
  float reverbRoomSize = 1.2f;
  bool limiterEnabled = true;
  bool debugAudioSources = false;
  std::vector<AudioChannelDef> channels{{"Master", 1.f, false}, {"SFX", 1.f, false}, {"Music", 0.8f, false}, {"Voice", 1.f, false}, {"Ambient", 0.8f, false}};
};

struct PlatformSettings {
  bool directStorage = true;
  bool shaderCache = true;
};

struct AndroidSettings {
  int orientation = 0;       // 0=Auto, 1=Landscape, 2=Portrait
  bool respectSafeArea = true;
  float dpiScale = 1.0f;     // 0.5..2.0
  int textureFormat = 0;     // 0=ASTC, 1=ETC2
  bool aaudioLowLatency = true;
};

struct AndroidGraphicsSettings {
  int preset = 1;            // 0=Mobile Low, 1=Mobile Balanced, 2=Mobile High
  float renderScale = 0.75f; // 0.5..1.0
  bool simpleShadows = true;
  int maxLocalLights = 4;    // 0..16
  int aaMode = 1;            // 0=Off, 1=FXAA, 2=MSAA 2x
  bool disableHeavyGiRt = true;
  int targetFps = 1;         // 0=30 FPS, 1=60 FPS
};

// Defaults exclusivos de runtime Android isolados fora do target PC.
inline void applyAndroidRuntimeDefaults(AndroidSettings& a, AndroidGraphicsSettings& g) noexcept {
#if defined(__ANDROID__) || defined(TOOL_TARGET_ANDROID)
  a.respectSafeArea = true;
  a.aaudioLowLatency = true;
  g.disableHeavyGiRt = true;
#else
  (void)a;
  (void)g;
#endif
}

inline void androidPresetToJson(tool::Json& ex, const ExportPreset& p) {
  ex.set("androidApplicationId", std::string(p.androidApplicationId));
  ex.set("androidVersionCode", p.androidVersionCode);
  ex.set("androidVersionName", std::string(p.androidVersionName));
  ex.set("androidMinSdk", p.androidMinSdk);
  ex.set("androidTargetSdk", p.androidTargetSdk);
  ex.set("androidOutputFormat", p.androidOutputFormat);
  ex.set("androidKeystorePath", std::string(p.androidKeystorePath));
  ex.set("androidKeyAlias", std::string(p.androidKeyAlias));
  ex.set("androidSignRelease", p.androidSignRelease);
}

inline void androidPresetFromJson(const tool::Json& ex, ExportPreset& p) {
  const std::string appId = ex["androidApplicationId"].asString();
  if (!appId.empty()) ser::copyStr(p.androidApplicationId, sizeof p.androidApplicationId, appId);
  p.androidVersionCode = std::clamp(static_cast<int>(ser::num(ex, "androidVersionCode", 1.f)), 1, 999999999);
  const std::string verName = ex["androidVersionName"].asString();
  if (!verName.empty()) ser::copyStr(p.androidVersionName, sizeof p.androidVersionName, verName);
  p.androidMinSdk = std::clamp(static_cast<int>(ser::num(ex, "androidMinSdk", 24.f)), 21, 36);
  p.androidTargetSdk = std::clamp(static_cast<int>(ser::num(ex, "androidTargetSdk", 36.f)), 24, 36);
  p.androidOutputFormat = std::clamp(static_cast<int>(ser::num(ex, "androidOutputFormat", 0.f)), 0, 2);
  ser::copyStr(p.androidKeystorePath, sizeof p.androidKeystorePath, ex["androidKeystorePath"].asString());
  ser::copyStr(p.androidKeyAlias, sizeof p.androidKeyAlias, ex["androidKeyAlias"].asString());
  p.androidSignRelease = ser::flag(ex, "androidSignRelease", false);
}

inline void androidSettingsToJson(tool::Json& j, const AndroidSettings& a, const AndroidGraphicsSettings& g) {
  tool::Json an = tool::Json::object();
  an.set("orientation", a.orientation);
  an.set("respectSafeArea", a.respectSafeArea);
  an.set("dpiScale", static_cast<double>(a.dpiScale));
  an.set("textureFormat", a.textureFormat);
  an.set("aaudioLowLatency", a.aaudioLowLatency);
  j.set("androidSettings", an);

  tool::Json ag = tool::Json::object();
  ag.set("preset", g.preset);
  ag.set("renderScale", static_cast<double>(g.renderScale));
  ag.set("simpleShadows", g.simpleShadows);
  ag.set("maxLocalLights", g.maxLocalLights);
  ag.set("aaMode", g.aaMode);
  ag.set("disableHeavyGiRt", g.disableHeavyGiRt);
  ag.set("targetFps", g.targetFps);
  j.set("androidGraphics", ag);
}

inline void androidSettingsFromJson(const tool::Json& j, AndroidSettings& a, AndroidGraphicsSettings& g) {
  if (j.has("androidSettings") && j["androidSettings"].isObject()) {
    const auto& an = j["androidSettings"];
    a.orientation = std::clamp(static_cast<int>(ser::num(an, "orientation", 0.f)), 0, 2);
    a.respectSafeArea = ser::flag(an, "respectSafeArea", true);
    a.dpiScale = ser::clampNum(an, "dpiScale", 1.f, 0.5f, 2.f);
    a.textureFormat = std::clamp(static_cast<int>(ser::num(an, "textureFormat", 0.f)), 0, 1);
    a.aaudioLowLatency = ser::flag(an, "aaudioLowLatency", true);
  }
  if (j.has("androidGraphics") && j["androidGraphics"].isObject()) {
    const auto& ag = j["androidGraphics"];
    g.preset = std::clamp(static_cast<int>(ser::num(ag, "preset", 1.f)), 0, 2);
    g.renderScale = ser::clampNum(ag, "renderScale", 0.75f, 0.5f, 1.f);
    g.simpleShadows = ser::flag(ag, "simpleShadows", true);
    g.maxLocalLights = std::clamp(static_cast<int>(ser::num(ag, "maxLocalLights", 4.f)), 0, 16);
    g.aaMode = std::clamp(static_cast<int>(ser::num(ag, "aaMode", 1.f)), 0, 2);
    g.disableHeavyGiRt = ser::flag(ag, "disableHeavyGiRt", true);
    g.targetFps = std::clamp(static_cast<int>(ser::num(ag, "targetFps", 1.f)), 0, 1);
  }
}

// Modo do projeto escolhido na criacao: 3D (completo), 2D (desativa recursos 3D pesados e trava camera 2D) ou Hibrido.
enum class ProjectMode : int { Mode3D = 0, Mode2D = 1, Hybrid = 2 };

// Tela do jogo <-> JSON. O mesmo bloco "screen" vai no project.json e nas configuracoes do editor.
inline tool::Json screenJson(const settings_model::GameScreen& s) {
  tool::Json j = tool::Json::object();
  j.set("shape", s.shape); j.set("resolution", s.resMode); j.set("customW", s.customW); j.set("customH", s.customH);
  return j;
}
inline settings_model::GameScreen screenFromJson(const tool::Json& j) {
  settings_model::GameScreen s;
  s.shape = std::clamp(static_cast<int>(ser::num(j, "shape", 0.f)), 0, settings_model::kScreenShapeCount - 1);
  s.resMode = std::clamp(static_cast<int>(ser::num(j, "resolution", 0.f)), 0, settings_model::kResolutionCustom);
  s.customW = std::clamp(static_cast<int>(ser::num(j, "customW", 1280.f)), settings_model::kCustomWidthMin, settings_model::kCustomWidthMax);
  s.customH = std::clamp(static_cast<int>(ser::num(j, "customH", 720.f)), settings_model::kCustomHeightMin, settings_model::kCustomHeightMax);
  return s;
}

// Ajuste do Configuration Canvas no Play: vale so na memoria. Enquanto o campo ainda tem o valor deixado pelo Canvas,
// a gravacao usa `disk`; se a janela Settings mudou o campo depois, vai o valor dela. Nao entra no JSON.
struct PlayHold {
  bool on = false;
  float canvas = 0.f, disk = 0.f;
  float pick(float cur) const { return on && std::fabs(cur - canvas) <= 1e-6f ? disk : cur; }
};
struct PlayHolds { PlayHold renderScale, uiScale, masterVolume, maxVoices; };

struct ProjectSettings {
  PlayHolds playHold;
  std::vector<TagLink> links;
  ExportPreset exportPreset;
  // Editor de codigo externo para o botao "Edit external" dos scripts. Vazio = padrao da plataforma (Windows: notepad.exe). Executado SEM shell.
  char externalEditor[160] = "";
  // Identificacao do projeto, escolhida na janela de inicio (nome, autor e modo 3D/2D/Hibrido). Ficam em project.json.
  std::string projectName, author;
  ProjectMode projectMode = ProjectMode::Mode3D;
  bool enableNarrative = true;   // opcional na criacao do projeto: ativa ou oculta o Narrative Controller
  // Tamanho padrao da imagem nova do Sprite (Gerar imagem no Inspector): 64 x 64, de 1 a 8192 pixels por lado.
  int spriteNewW = 64, spriteNewH = 64;
  // "Editor info": dados do estudio e do jogo que vao para o pacote exportado (export.json).
  struct Info { std::string studio, country, city, version = "1.0.0.0", description, copyright, website; } info;
  // Configuracoes da engine e do usuario deste projeto (bloco "engine" do project.json).
  EngineSettings engine;
  AudioSettings audio;
  PlatformSettings platform;
  AndroidSettings android;
  AndroidGraphicsSettings androidGraphics;
  // Compressao das texturas (Settings > Optimization And Tools, texture_cache.hpp). Bloco "textures" do project.json.
  texture_cache::Mode textureMode = texture_cache::Mode::Quality;
  settings_model::GameScreen screen;   // formato e resolucao do jogo
  // Camadas de renderizacao e LOD Dissolve por camada (salvos em project.json).
  RenderLayerRegistry renderLayers;
  // Ordem personalizada das cenas na janela Scenes (sceneOrder[0] = cena inicial de boot).
  std::vector<std::string> sceneOrder;

  // Uma string por campo obrigatorio que ainda falta (ou tem valor invalido). Vazio = pronto para exportar.
  std::vector<std::string> missingInfo() const {
    std::vector<std::string> m;
    if (projectName.empty()) m.push_back("Product name");
    if (author.empty()) m.push_back("Creator");
    if (info.studio.empty()) m.push_back("Studio");
    if (info.country.empty()) m.push_back("Country");
    if (!validVersion(info.version)) m.push_back("Version");
    if (info.description.empty()) m.push_back("Description");
    return m;
  }
  // Versao no formato 1.2 ate 1.2.3.4; cada parte e um numero de 0 a 65535 (limite do Windows).
  static bool validVersion(const std::string& v) {
    int parts = 0; size_t i = 0;
    while (true) {
      size_t start = i; long n = 0;
      while (i < v.size() && v[i] >= '0' && v[i] <= '9') { n = n * 10 + (v[i] - '0'); if (n > 65535) return false; ++i; }
      if (i == start) return false;
      ++parts;
      if (i == v.size()) break;
      if (v[i] != '.') return false;
      ++i;
    }
    return parts >= 1 && parts <= 4;
  }
  // Copyright automatico quando o usuario deixa em branco: "Copyright (c) <ano> <estudio>".
  std::string copyrightText(int year) const {
    if (!info.copyright.empty()) return info.copyright;
    return "Copyright (c) " + std::to_string(year) + " " + info.studio;
  }

  // Tags (nomes) que a engine deve tratar como `builtin`: ela mesma + todas as ligadas a ela.
  std::vector<std::string> namesFor(const std::string& builtin) const {
    std::vector<std::string> out{builtin};
    for (auto& l : links) if (l.target == builtin) out.push_back(l.alias);
    return out;
  }
  // Cria/atualiza a ligacao. Recusa alias vazio/longo, alias igual a uma pre-definida, alvo desconhecido.
  bool link(const std::string& alias, const std::string& target) {
    if (alias.empty() || alias.size() > 40 || isBuiltinTag(alias) || !isBuiltinTag(target)) return false;
    for (auto& l : links) if (l.alias == alias) { l.target = target; return true; }
    if (links.size() >= 64) return false;
    links.push_back({alias, target});
    return true;
  }
  void unlink(const std::string& alias) { for (size_t i = 0; i < links.size(); ++i) if (links[i].alias == alias) { links.erase(links.begin() + static_cast<long>(i)); return; } }
  void renameAlias(const std::string& from, const std::string& to) { for (auto& l : links) if (l.alias == from) l.alias = to; }

  void toProfileJson(tool::Json& j) const {
    using tool::Json;
    EngineSettings eng = engine;
    eng.renderScale = playHold.renderScale.pick(eng.renderScale);
    eng.uiScale = playHold.uiScale.pick(eng.uiScale);
    j.set("engine", eng.toJson());
    j.set("renderLayers", renderLayers.toJson());
    {
      Json au = Json::object();
      au.set("format", audio.format);
      au.set("stereo", audio.stereo);
      au.set("outputMode", audio.outputMode);
      au.set("maxVoices", static_cast<int>(playHold.maxVoices.pick(static_cast<float>(audio.maxVoices))));
      au.set("hrtfEnabled", audio.hrtfEnabled);
      au.set("dopplerFactor", static_cast<double>(audio.dopplerFactor));
      au.set("reverbEnabled", audio.reverbEnabled);
      au.set("reverbWet", static_cast<double>(audio.reverbWet));
      au.set("reverbRoomSize", static_cast<double>(audio.reverbRoomSize));
      au.set("limiterEnabled", audio.limiterEnabled);
      au.set("debugAudioSources", audio.debugAudioSources);
      Json chs = Json::array();
      for (const auto& c : audio.channels) {
        const float vol = &c == &audio.channels.front() ? playHold.masterVolume.pick(c.volume) : c.volume;
        Json co = Json::object();
        co.set("name", c.name);
        co.set("volume", static_cast<double>(vol));
        co.set("muted", c.muted);
        chs.push(co);
      }
      au.set("channels", chs);
      j.set("audioSettings", au);
    }
    {
      Json pl = Json::object();
      pl.set("directStorage", platform.directStorage);
      pl.set("shaderCache", platform.shaderCache);
      j.set("platformSettings", pl);
    }
    { Json tx = Json::object(); tx.set("compression", static_cast<double>(textureMode)); j.set("textures", tx); }
    androidSettingsToJson(j, android, androidGraphics);
  }

  tool::Json toProjectJson() const {
    using tool::Json;
    Json j = Json::object(), ls = Json::array(), ex = Json::object();
    j.set("version", 1);
    for (auto& l : links) { Json o = Json::object(); o.set("alias", l.alias); o.set("target", l.target); ls.push(o); }
    j.set("tagLinks", ls);
    ex.set("platform", exportPreset.platform); ex.set("appName", std::string(exportPreset.appName));
    ex.set("exeName", std::string(exportPreset.exeName)); ex.set("iconPath", std::string(exportPreset.iconPath));
    ex.set("compressAssets", exportPreset.compressAssets); ex.set("stripEditorData", exportPreset.stripEditorData);
    androidPresetToJson(ex, exportPreset);
    j.set("exportPreset", ex); j.set("externalEditor", std::string(externalEditor));
    j.set("name", projectName); j.set("author", author);
    j.set("projectMode", projectMode == ProjectMode::Mode2D ? "2d" : (projectMode == ProjectMode::Hybrid ? "hybrid" : "3d"));
    j.set("enableNarrative", enableNarrative);
    j.set("spriteNewW", spriteNewW); j.set("spriteNewH", spriteNewH);
    Json in = Json::object();
    in.set("studio", info.studio); in.set("country", info.country); in.set("city", info.city); in.set("version", info.version);
    in.set("description", info.description); in.set("copyright", info.copyright); in.set("website", info.website);
    j.set("editorInfo", in);
    j.set("screen", screenJson(screen));
    {
      Json so = Json::array();
      for (const auto& sn : sceneOrder) if (!sn.empty() && so.items().size() < 256) so.push(sn);
      j.set("sceneOrder", so);
    }
    return j;
  }

  tool::Json toJson() const {
    tool::Json j = toProjectJson();
    toProfileJson(j);
    return j;
  }
  void fromProfileJson(const tool::Json& j) {
    if (j.has("engine")) engine = EngineSettings::fromJson(j["engine"]);
    if (j.has("renderLayers")) renderLayers.fromJson(j["renderLayers"]);
    if (j.has("audioSettings") && j["audioSettings"].isObject()) {
      const auto& au = j["audioSettings"];
      audio.format = std::clamp(static_cast<int>(ser::num(au, "format", 0.f)), 0, 2);
      audio.stereo = ser::flag(au, "stereo", true);
      audio.outputMode = std::clamp(static_cast<int>(ser::num(au, "outputMode", 0.f)), 0, 2);
      audio.maxVoices = std::clamp(static_cast<int>(ser::num(au, "maxVoices", 256.f)), 16, 512);
      audio.hrtfEnabled = ser::flag(au, "hrtfEnabled", false);
      audio.dopplerFactor = ser::clampNum(au, "dopplerFactor", 1.f, 0.f, 4.f);
      audio.reverbEnabled = ser::flag(au, "reverbEnabled", false);
      audio.reverbWet = ser::clampNum(au, "reverbWet", 0.3f, 0.f, 1.f);
      audio.reverbRoomSize = ser::clampNum(au, "reverbRoomSize", 1.2f, 0.1f, 10.f);
      audio.limiterEnabled = ser::flag(au, "limiterEnabled", true);
      audio.debugAudioSources = ser::flag(au, "debugAudioSources", false);
      if (au["channels"].isArray() && !au["channels"].items().empty()) {
        audio.channels.clear();
        for (const auto& co : au["channels"].items()) {
          if (!co.isObject() || audio.channels.size() >= 16) continue;
          AudioChannelDef c;
          c.name = co["name"].asString().empty() ? "Channel" : co["name"].asString().substr(0, 32);
          c.volume = ser::clampNum(co, "volume", 1.f, 0.f, 2.f);
          c.muted = ser::flag(co, "muted", false);
          audio.channels.push_back(std::move(c));
        }
      }
    }
    if (j.has("platformSettings") && j["platformSettings"].isObject()) {
      const auto& pl = j["platformSettings"];
      platform.directStorage = ser::flag(pl, "directStorage", true);
      platform.shaderCache = ser::flag(pl, "shaderCache", true);
    }
    if (j.has("textures") && j["textures"].isObject())
      textureMode = static_cast<texture_cache::Mode>(std::clamp(static_cast<int>(ser::num(j["textures"], "compression", 1)), 0, 2));
    androidSettingsFromJson(j, android, androidGraphics);
  }

  void fromJson(const tool::Json& j) {
    const settings_model::GameScreen lastUsed = screen;   // projeto antigo, sem o bloco: vale o ultimo escolhido no editor
    *this = ProjectSettings{};
    screen = j["screen"].isObject() ? screenFromJson(j["screen"]) : lastUsed;
    size_t n = 0;
    for (auto& o : j["tagLinks"].items()) if (++n <= 64 && o.isObject()) link(o["alias"].asString(), o["target"].asString());
    ser::copyStr(externalEditor, sizeof externalEditor, j["externalEditor"].asString());
    projectName = j["name"].asString().substr(0, 100);
    author = j["author"].asString().substr(0, 100);
    const std::string pm = j["projectMode"].asString();
    projectMode = (pm == "2d") ? ProjectMode::Mode2D : ((pm == "hybrid") ? ProjectMode::Hybrid : ProjectMode::Mode3D);
    enableNarrative = j["enableNarrative"].asBool(true);
    spriteNewW = std::clamp(static_cast<int>(j["spriteNewW"].asNumber(64.0)), 1, 8192);
    spriteNewH = std::clamp(static_cast<int>(j["spriteNewH"].asNumber(64.0)), 1, 8192);
    const auto& in = j["editorInfo"];
    info.studio = in["studio"].asString().substr(0, 100); info.country = in["country"].asString().substr(0, 100);
    info.city = in["city"].asString().substr(0, 100);
    if (!in["version"].asString().empty()) info.version = in["version"].asString().substr(0, 32);
    info.description = in["description"].asString().substr(0, 400); info.copyright = in["copyright"].asString().substr(0, 200);
    info.website = in["website"].asString().substr(0, 200);
    const auto& ex = j["exportPreset"];
    exportPreset.platform = std::clamp(static_cast<int>(ser::num(ex, "platform", 0.f)), 0, static_cast<int>(kExportPlatforms.size()) - 1);
    ser::copyStr(exportPreset.appName, sizeof exportPreset.appName, ex["appName"].asString().empty() ? "MyGame" : ex["appName"].asString());
    ser::copyStr(exportPreset.exeName, sizeof exportPreset.exeName, ex["exeName"].asString());
    ser::copyStr(exportPreset.iconPath, sizeof exportPreset.iconPath, ex["iconPath"].asString());
    exportPreset.compressAssets = ser::flag(ex, "compressAssets", true); exportPreset.stripEditorData = ser::flag(ex, "stripEditorData", true);
    androidPresetFromJson(ex, exportPreset);
    if (j["sceneOrder"].isArray()) {
      for (const auto& sn : j["sceneOrder"].items()) {
        if (sn.isString() && !sn.asString().empty() && sceneOrder.size() < 256) sceneOrder.push_back(sn.asString().substr(0, 128));
      }
    }
    renderLayers.ensureDefault();
    fromProfileJson(j);
  }

  bool saveProfile(const Project& p) const {
    const fs::path defPath = p.root / "Configs" / "default.json";
    tool::Json def = tool::Json::object();
    std::string cur;
    if (readTextFile(defPath, cur, 1u << 20)) {
      if (auto parsed = tool::Json::parse(cur); parsed && parsed->isObject()) def = *parsed;
    }
    if (!def.has("version")) def.set("version", 1);
    toProfileJson(def);
    return writeTextFile(defPath, def.dump());
  }

  bool save(const Project& p) const {
    return writeTextFile(p.root / "project.json", toProjectJson().dump()) && saveProfile(p);
  }

  bool load(const Project& p) {
    std::string text;
    if (!readTextFile(p.root / "project.json", text, 1u << 20)) return false;
    auto j = tool::Json::parse(text);
    if (!j || !j->isObject()) return false;
    fromJson(*j);
    const fs::path defPath = p.root / "Configs" / "default.json";
    std::string defText;
    if (readTextFile(defPath, defText, 1u << 20)) {
      if (auto dj = tool::Json::parse(defText); dj && dj->isObject()) fromProfileJson(*dj);
    } else if (j->has("engine") || j->has("audioSettings") || j->has("textures")) {
      // Migracao automatica Lei 17: projeto legado sem Configs/default.json ganha o arquivo separado sem perder dados.
      (void)saveProfile(p);
    }
    return true;
  }
};

// Cria um projeto NOVO em <location>/<name>: pastas Assets/Scripts e Scenes e project.json (nome e autor).
// Recusa nome invalido (safeName) e pasta que ja tem um projeto ou nao esta vazia. Retorna a raiz, ou vazio com `err`
// preenchido com uma chave em ingles (a janela traduz com T()).
inline fs::path createProjectFolder(const std::string& name, const std::string& author, const fs::path& location, std::string& err,
                                    ProjectMode mode = ProjectMode::Mode3D, bool enableNarrative = true) {
  std::error_code ec;
  if (!safeName(name)) { err = "Invalid project name."; return {}; }
  if (author.size() > 100 || author.find_first_of("\r\n\t") != std::string::npos) { err = "Invalid author name."; return {}; }
  if (location.empty()) { err = "Choose a folder for the project."; return {}; }
  const fs::path root = fs::absolute(location, ec) / name;
  if (fs::exists(root, ec) && (!fs::is_directory(root, ec) || !fs::is_empty(root, ec))) { err = "This folder already exists and is not empty."; return {}; }
  fs::create_directories(root / "Assets" / "Scripts", ec);
  fs::create_directories(root / "Scripts", ec);   // EntityManagerScript.js (M8)
  fs::create_directories(root / "Scenes", ec);
  if (ec) { err = "Could not create the folder."; return {}; }
  Project p; p.root = root;
  ProjectSettings ps;
  ps.projectName = name; ps.author = author; ps.projectMode = mode; ps.enableNarrative = enableNarrative;
  if (!ps.save(p)) { err = "Could not write project.json."; return {}; }
  return root;
}

// Abre uma pasta existente como projeto. Se nao tiver project.json, cria um (nome = nome da pasta).
inline fs::path openProjectFolder(const fs::path& folder, std::string& err) {
  std::error_code ec;
  if (folder.empty() || !fs::is_directory(folder, ec)) { err = "Folder not found."; return {}; }
  const fs::path root = fs::absolute(folder, ec);
  Project p; p.root = root;
  if (!fs::exists(root / "project.json", ec)) {
    ProjectSettings ps; ps.projectName = root.filename().string().substr(0, 100);
    if (!ps.save(p)) { err = "Could not write project.json."; return {}; }
  }
  p.ensure();
  return root;
}

// Renomeia uma tag nos ARQUIVOS de todas as outras cenas (a cena aberta e salva normalmente pelo editor).
// Retorna quantos arquivos foram alterados.
inline int renameTagInSceneFiles(const Project& proj, const std::string& skipScene, const std::string& from, const std::string& to) {
  int changed = 0;
  for (auto& name : proj.listScenes()) {
    if (name == skipScene) continue;
    auto j = readSceneJson(proj.scenePath(name)); if (!j) continue;
    bool dirty = false;
    tool::Json ents = tool::Json::array();
    for (auto& e : (*j)["entities"].items()) {
      tool::Json copy = e;
      if (e.isObject() && e.has("tags")) {
        tool::Json tags = tool::Json::array();
        for (auto& t : e["tags"].items()) { if (t.isString() && t.asString() == from) { tags.push(to); dirty = true; } else tags.push(t); }
        copy.set("tags", tags);
      }
      ents.push(copy);
    }
    if (dirty) { j->set("entities", ents); if (writeSceneText(proj.scenePath(name), j->dump())) ++changed; }
  }
  return changed;
}

} // namespace editor
