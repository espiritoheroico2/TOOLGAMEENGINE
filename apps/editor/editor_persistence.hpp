#pragma once

// Persistencia de configuracoes e tema do editor (editor_settings.json e editor_theme.json) e localizacao da pasta de trabalho.
#include "sprite_sheet_overlay.hpp"
#include "components.hpp"
#include "device_recovery.hpp"
#include "editor_state.hpp"
#include "free_values.hpp"
#include "hierarchy_text_scale.hpp"
#include "i18n.hpp"
#include "recent_projects.hpp"
#include "settings_model.hpp"
#include "sui_palette.hpp"
#include "theme.hpp"
#include "ui_anim.hpp"
#include "ui_style.hpp"
#include "tool/core/json.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>

namespace editor {

// Cor-base da paleta Custom para o tema do editor (editor_theme.json), que guarda as 5 cores-base.
inline void syncThemeBaseFrom(Editor& ed) {
  const auto& c = editor::palette::custom();
  ed.theme.base.bg = {c.base[0].r, c.base[0].g, c.base[0].b, 1.f};
  ed.theme.base.surface = {c.base[1].r, c.base[1].g, c.base[1].b, 1.f};
  ed.theme.base.text = {c.base[2].r, c.base[2].g, c.base[2].b, 1.f};
  ed.theme.base.accent = {c.base[3].r, c.base[3].g, c.base[3].b, 1.f};
  ed.theme.base.border = {c.base[4].r, c.base[4].g, c.base[4].b, 1.f};
}

// --- persistencia (editor_settings.json + editor_theme.json) ---------------------------------------------------
// Falso = o disco recusou; o motivo sai no Console uma vez por sequencia de falhas (TOOL-W174), nao a cada tentativa.
inline bool saveSettings(Editor& ed) {
  tool::Json j = tool::Json::object();
  j.set("language", editor::I18n::get().code());
  j.set("showGridScene", ed.showGridScene); j.set("showGridGame", ed.showGridGame); j.set("showGizmos", ed.showGizmos); j.set("selectionStyle", kSelectionStyleIds[static_cast<int>(ed.selectionStyle)]);
  j.set("graphicsApi", ed.apiRequested); j.set("graphicsApiByUser", ed.apiByUser);
  j.set("screen", editor::screenJson(ed.projSettings.screen)); j.set("pixelFilter", ed.pixelFilter);
  j.set("vsync", ed.vsync);
  j.set("fpsMode", (ed.fpsMode >= 1 && ed.fpsMode <= 3) ? ed.fpsMode : 4);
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
  j.set("autoStartConsoleServer", ed.autoStartConsoleServer);
  { const auto& v = editor::sprite_sheet_overlay::sheetView(); j.set("spriteDivisions", v.divs); j.set("spriteLightSheet", v.lightBg); }
  j.set("hierarchyTextScale", static_cast<double>(ed.hierarchyTextScale));   // slider de texto da Hierarchy
  j.set("codeFontSize", static_cast<double>(ed.codeFontSize)); j.set("listFontSize", static_cast<double>(ed.listFontSize));   // Coding
  j.set("dockLockV2", true); j.set("dockLockV3", true);
  j.set("renderScaleSet", ed.renderScaleSet); if (ed.renderScaleSet) j.set("renderScale", static_cast<double>(ed.renderScale));
  j.set("drsOn", ed.drsOn); j.set("drsTargetMs", static_cast<double>(ed.drs.config().targetMs));   // DRS (Q-013)
  j.set("lastScene", ed.sceneInfo.name);
  bool saved = false;
  {
    std::error_code ec;
    const std::string root = std::filesystem::absolute(ed.project.root, ec).string();
    j.set("lastProject", root);
    recent_projects::push(ed.recentProjects, root);
    tool::Json list = tool::Json::array();
    for (const std::string& p : ed.recentProjects) list.push(p);
    j.set("recentProjects", list);
  }
  {
    namespace fs = std::filesystem;
    const fs::path dstPath("editor_settings.json");
    const fs::path tmpPath("editor_settings.json.tmp");
    const std::string payload = j.dump();
    bool wroteOk = false;
    {
      std::ofstream f(tmpPath, std::ios::binary | std::ios::trunc);
      if (f.is_open()) {
        f.write(payload.data(), static_cast<std::streamsize>(payload.size()));
        f.flush();
        wroteOk = f.good();
      }
    }
    std::error_code ec;
    if (wroteOk) {
      fs::rename(tmpPath, dstPath, ec);
      if (ec) { wroteOk = false; std::error_code drop; fs::remove(tmpPath, drop); }
    } else {
      fs::remove(tmpPath, ec);
    }
    saved = wroteOk;
  }
  saved = ed.theme.save("editor_theme.json", ed.theme.current) && saved;
  static bool warned = false;
  if (!saved && !warned) {
    ed.statusLine = "Editor settings were not saved (is the folder read-only?)";
    std::error_code ec;
    tool::debug().report("TOOL-W174", tool::Severity::Warning,
                         "editor_settings.json / editor_theme.json could not be written in " + std::filesystem::current_path(ec).string());
  }
  warned = !saved;
  return saved;
}

// Retorna a API grafica salva (0 = CPU), ou -1 se nada foi salvo (primeira execucao: o chamador escolhe a GPU sozinho).
inline int loadSettings(Editor& ed, std::string& lastScene, std::string& lastProject) {
  std::ifstream f("editor_settings.json", std::ios::binary);
  int api = -1;
  bool interfaceScaleSet = false;
  float interfaceScale = ed.theme.scale;
  if (f) {
    std::stringstream ss; ss << f.rdbuf();
    if (auto j = tool::Json::parse(ss.str())) {
      editor::I18n::get().selectOrDefault((*j)["language"].asString());   // sem idioma salvo: ingles
      ed.showGridScene = editor::ser::flag(*j, "showGridScene", true); ed.showGridGame = editor::ser::flag(*j, "showGridGame", false); ed.showGizmos = editor::ser::flag(*j, "showGizmos", true); ed.selectionStyle = styleFrom((*j)["selectionStyle"].asString(), editor::ser::flag(*j, "showSelectionOutline", true));
      if ((*j)["screen"].isObject()) ed.projSettings.screen = editor::screenFromJson((*j)["screen"]);
      else {   // arquivo de antes do 4K: "resMode" 5 era o personalizado
        auto& s = ed.projSettings.screen;
        s = editor::screenFromJson(*j);
        const int old = std::clamp(static_cast<int>(editor::ser::num(*j, "resMode", 0.f)), 0, 5);
        s.resMode = old == 5 ? editor::settings_model::kResolutionCustom : old;
      }
      ed.pixelFilter = editor::ser::flag(*j, "pixelFilter", false);
      const int rawFps = std::clamp(static_cast<int>(editor::ser::num(*j, "fpsMode", 4.f)), 0, 4);
      if (j->has("vsync")) {
        ed.vsync = editor::ser::flag(*j, "vsync", false);
        ed.fpsMode = (rawFps == 0) ? 4 : rawFps;
      } else {
        ed.vsync = (rawFps == 0);
        ed.fpsMode = (rawFps == 0) ? 4 : rawFps;
      }
      ed.upscaleMode = std::clamp(static_cast<int>(editor::ser::num(*j, "upscaleMode", 2.f)), 0, 3); ed.aaMode = std::clamp(static_cast<int>(editor::ser::num(*j, "aaMode", 0.f)), 0, 1);
      ed.chunkCacheMax = ::editor::settings_model::ClampChunkCacheSize(static_cast<int>(editor::ser::num(*j, "chunkCacheMax", 8192.f)));
      ed.idleRendering = editor::ser::flag(*j, "idleRendering", true);
      { auto& v = editor::sprite_sheet_overlay::sheetView(); v.divs = editor::ser::flag(*j, "spriteDivisions", true); v.lightBg = editor::ser::flag(*j, "spriteLightSheet", false); }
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
      ed.autoStartConsoleServer = editor::ser::flag(*j, "autoStartConsoleServer", false);
      // Ausente (arquivo antigo): escala padrao 1.0. A faixa e prendida pelo proprio painel ao aplicar.
      ed.hierarchyTextScale = editor::hierarchy_text_scale::clampScale(editor::ser::num(*j, "hierarchyTextScale", 1.f));
      ed.codeFontSize = editor::ser::num(*j, "codeFontSize", 0.f); ed.listFontSize = editor::ser::num(*j, "listFontSize", 0.f);   // 0 = padrao
      ed.drsOn = editor::ser::flag(*j, "drsOn", false); ed.drs.setTarget(editor::ser::num(*j, "drsTargetMs", 16.6f));
      if (editor::ser::flag(*j, "renderScaleSet", false)) { ed.renderScaleSet = true; ed.renderScale = std::clamp(editor::ser::num(*j, "renderScale", 1.f), 0.25f, 2.f); }
      if ((*j)["graphicsApi"].isNumber()) api = static_cast<int>(editor::ser::num(*j, "graphicsApi", 0.f));   // ausente: -1 (auto)
      ed.apiByUser = editor::ser::flag(*j, "graphicsApiByUser", false);
      api = savedApiChoice(api, ed.apiByUser);
      lastScene = (*j)["lastScene"].asString(); lastProject = (*j)["lastProject"].asString();
      ed.recentProjects = recent_projects::read((*j)["recentProjects"]);
    }
  }
  ed.theme.load("editor_theme.json");
  if (interfaceScaleSet) ed.theme.scale = ::editor::settings_model::ClampInterfaceScale(interfaceScale);
  editor::ui_style::interfaceFactor() = ed.theme.scale / editor::Theme::kDefaultScale;
  editor::ui_style::refreshScale();
  return api;
}

// O editor le assets/ (shaders, idiomas, temas) por caminho relativo e grava Project/, editor_settings.json e
// editor_theme.json na pasta de trabalho. Por isso a pasta de trabalho e SEMPRE a pasta de execucao do editor
// ("Projeto Final/", que o CMake preenche com assets/), e nunca a raiz do repositorio. Ordem de procura:
//   1. pasta do executavel (dois cliques no .exe e build_editor);
//   2. "Projeto Final/" dentro da pasta de origem gravada na compilacao (TOOL_SOURCE_DIR), para o F5 do Visual Studio;
//   3. pasta atual, pastas acima do executavel e a propria raiz de origem (so como ultimo recurso, para builds antigos).
inline void enterProjectRoot() {
  namespace fs = std::filesystem;
  std::error_code ec;
  auto isRoot = [&](const fs::path& p) { return fs::exists(p / "assets" / "shaders" / "hlsl" / "pbr.hlsl", ec); };
#if defined(__ANDROID__)
  if (const char* own = SDL_GetAndroidInternalStoragePath()) fs::current_path(own, ec);   // GameActivity.java abre o game.zip aqui
#endif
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

} // namespace editor
