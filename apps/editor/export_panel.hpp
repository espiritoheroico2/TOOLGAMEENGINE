#pragma once

// Janela "Export game" em SpriteUI.
// Moldura padrao do editor (framed::Chrome: titulo, "?", X, grip e dock) com o corpo rolavel por dentro: lista de plataformas (as indisponiveis ficam apagadas e nao clicam), a pasta de
// saida, os campos faltantes do Editor info, o botao "Export game" e o resultado. A exportacao em si fica em startExport
// (para a cena se estiver tocando, salva a cena, grava o projeto e chama xp::exportGame em outra thread).
#include "editor_state.hpp"
#include "framed_window.hpp"
#include "export.hpp"
#include "script_package.hpp"
#include "i18n.hpp"
#include "project_settings.hpp"
#include "sui_panel.hpp"
#include "theme_colors.hpp"
#include "ui_scrollbar.hpp"
#include "usability_hints.hpp"   // motivo de o botao Export estar bloqueado
#include "spriteui_host.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <future>
#include <string>
#include <vector>

namespace editor {

// Nome do executavel do editor neste sistema (o que o CMake gera).
inline std::string editorExeName() {
#if defined(_WIN32)
  return "ToolEditor.exe";
#else
  return "ToolEditor";
#endif
}

// Pasta do executavel do editor (base do SDL); se nao houver, a pasta atual. De la saem o motor e a pasta Export/.
inline fs::path editorFolder() {
  const char* base = SDL_GetBasePath();
  return base ? fs::path(base) : fs::current_path();
}

namespace exportui {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace ST = ToolEngine::SpriteUi::Text;

// Resultado de um evento: Platform quando a plataforma mudou (o host grava), Export quando o botao foi clicado.
enum class Action : std::uint8_t { None, Consumed, Platform, Export };

// Resultado de uma exportacao, para a janela mostrar e o log guardar.
struct Outcome {
  bool ok = false;
  std::string text;
};

inline constexpr float kWidth = 540.f;
inline constexpr float kStartContentH = 460.f;   // altura do corpo antes da primeira montagem
inline constexpr float kScrollStep = 40.f;
inline constexpr float kPad = 16.f;
inline constexpr float kGap = 8.f;
inline constexpr float kFont = 14.f;
inline constexpr float kTitleFont = 18.f;
inline constexpr float kRowH = 26.f;
inline constexpr float kButtonH = 32.f;
inline constexpr float kRowInset = 10.f;

// Da paleta em uso (theme_colors.hpp), refeito em draw(). warning e ok (amarelo e verde de estado) ficam fixos.
struct Colors {
  SU::Vec4 row, rowSelected, button, buttonOff;
  SU::Vec4 warning = sui::Srgb(1.f, 0.8f, 0.3f);
  SU::Vec4 ok = sui::Srgb(0.4f, 0.9f, 0.5f);
  Colors() {
    const editor::theme_colors::Colors t = editor::theme_colors::Active();
    row = sui::PaletteColor(t.surface);
    rowSelected = sui::PaletteColor(t.rowSel);
    button = sui::PaletteColor(t.btnOn);
    buttonOff = sui::PaletteColor(t.btn);
  }
};

// Retorna true se o caminho estiver vazio ou contiver apenas espacos.
inline bool isBlankPath(const std::string& p) {
  return p.find_first_not_of(" \t\r\n") == std::string::npos;
}

// Para o Play e grava a cena; a copia dos arquivos e a compilacao ficam em outra thread, com copias do que precisam.
inline std::future<xp::Result> startExport(Editor& ed, const std::shared_ptr<xp::ExportProgress>& prog = {}) {
  auto& ex = ed.projSettings.exportPreset;
  const fs::path outRoot = editorFolder() / "Export";
  if (isBlankPath(outRoot.string())) return {};
  if (ed.playing) ed.stopPlay();   // exporta a cena parada, como esta salva
  ed.saveScene();
  ed.projSettings.save(ed.project);
  return std::async(std::launch::async, [proj = ed.project, s = ed.projSettings, platform = ex.platform, dir = editorFolder(), outRoot,
                                         scripts = sceneScriptSources(ed.project), prog] {
    return xp::exportGame(proj, s, platform, dir, editorExeName(), outRoot, scripts, prog.get());
  });
}

inline Outcome describe(const xp::Result& r) {
  Outcome out;
  out.ok = r.ok;
  if (r.ok) out.text = F("Exported %zu files (%.1f MB) to %s", r.files, static_cast<double>(r.bytes) / 1048576.0, r.folder.string().c_str());
  else out.text = std::string(T("Export failed:")) + " " + T(r.err.c_str());
  tool::logInfo(out.text);
  return out;
}

// Janela "Export game": escolhe a plataforma, mostra campos faltantes e o botao de exportar. Desenha com SpriteUI e so reconstroi quando algo visivel muda.
class Panel {
 public:
  Panel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl) : sdl_{sdl}, canvas_{text}, chrome_{text, sdl} {}
  Panel(const Panel&) = delete;
  Panel& operator=(const Panel&) = delete;

  // Moldura padrao (titulo, "?", X, grip, dock). O host registra no dock e le consumeClose()/consumeHelp().
  framed::Chrome& chrome() { return chrome_; }

  // Vincula o ExportPreset do projeto para edicao dos campos Android quando platform == 3.
  void setPreset(ExportPreset* preset) { preset_ = preset; }

  // Uma vez por quadro: comeca a exportacao pedida e mostra o resultado quando ela acaba.
  void update(Editor& ed, bool requested) {
    if (requested && !job_.valid()) {
      const fs::path outRoot = editorFolder() / "Export";
      if (isBlankPath(outRoot.string())) {
        result_ = T("Choose a destination folder before exporting.");
        resultOk_ = false;
        return;
      }
      progress_ = std::make_shared<xp::ExportProgress>();
      job_ = startExport(ed, progress_);
      result_ = job_.valid() ? T("Exporting... You can keep using the editor.") : T("Choose a destination folder before exporting.");
      resultOk_ = job_.valid();
    }
    if (!job_.valid() || job_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    const Outcome out = describe(job_.get());
    result_ = out.text;
    resultOk_ = out.ok;
  }

  // Eventos do SDL. `open` = janela aberta; `platform` = indice escolhido (muda ao clicar).
  Action handleEvent(const SDL_Event& e, bool& open, int& platform) {
    if (!open || !chrome_.visible()) return Action::None;
    if (chrome_.handleEvent(e)) return Action::Consumed;   // X, "?" e minimizar da moldura
    switch (e.type) {
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button != SDL_BUTTON_LEFT || !body_.contains(e.button.x, e.button.y)) return Action::None;
        if (bar_.pointerDown(e.button.x, e.button.y, scroll_)) {   // barra de rolagem unica: arrasta ou pagina
          scroll_ = ui_scrollbar::clampScroll(scroll_, contentH_, body_.h);
          return Action::Consumed;
        }
        return press(e.button.x, e.button.y, platform);
      case SDL_EVENT_MOUSE_MOTION:
        if (bar_.pointerMove(e.motion.x, e.motion.y, scroll_)) scroll_ = ui_scrollbar::clampScroll(scroll_, contentH_, body_.h);
        return bar_.dragging() ? Action::Consumed : Action::None;
      case SDL_EVENT_MOUSE_BUTTON_UP:
        return e.button.button == SDL_BUTTON_LEFT && bar_.pointerUp() ? Action::Consumed : Action::None;
      case SDL_EVENT_MOUSE_WHEEL:
        if (!body_.contains(e.wheel.mouse_x, e.wheel.mouse_y)) return Action::None;
        scroll_ = ui_scrollbar::clampScroll(scroll_ - e.wheel.y * kScrollStep, contentH_, body_.h);
        return Action::Consumed;
      case SDL_EVENT_TEXT_INPUT:
        return handleTextInput(e.text.text);
      case SDL_EVENT_KEY_DOWN:
        return handleKeyDown(e.key.key);
      default:
        return Action::None;
    }
  }

  // Desenha a moldura e o corpo quando `open`. `missing` = campos obrigatorios que faltam. Retorna false so em falha do SDL.
  bool draw(SDL_Renderer* renderer, SDL_Window* window, bool open, int platform, const std::vector<std::string>& missing,
            const std::string& language) {
    if (!open) {
      chrome_.hide();
      return true;
    }
    if (!renderer || !window) return false;
    int ww = 0, wh = 0;
    if (!SDL_GetWindowSize(window, &ww, &wh)) return false;
    if (ww <= 0 || wh <= 0) return true;   // janela minimizada
    const sui::Box body = chrome_.prepare(static_cast<float>(ww), static_cast<float>(wh), kWidth, framed::frameHeightFor(contentH_ > 0.f ? contentH_ : kStartContentH));
    if (!chrome_.draw(renderer, T("Export game"))) return false;
    if (body.w <= 0.f || body.h <= 0.f) {   // minimizada: so o cabecalho
      body_ = {};
      return true;
    }
    body_ = body;
    theme_ = sui::Theme{};   // paleta em uso (Configuracoes > Appearance)
    colors_ = Colors{};
    const float w = body.w;
    std::string key = std::to_string(editor::theme_colors::Signature()) + "#" + std::to_string(platform) + "|" + language + "|" + std::to_string(w) + "|" + result_ + (resultOk_ ? "1" : "0") + (job_.valid() ? "e" : "") + (progress_ ? std::to_string(progress_->done.load()) + "/" + std::to_string(progress_->total.load()) : "") + generalCacheKey() + androidCacheKey(platform);
    for (const std::string& m : missing) key += "|" + m;
    if (!built_ || key != builtKey_) rebuild(platform, missing, language, w, key);
    scroll_ = ui_scrollbar::clampScroll(scroll_, contentH_, body_.h);
    return drawPacket(renderer);
  }

 private:
  // Linha de plataforma: posicao Y, altura e se esta disponivel (clicavel).
  struct Row {
    float y = 0.f, h = kRowH;
    bool enabled = false;
  };

  struct AndroidFieldBox {
    int id = 0;   // 0=AppId, 1=VerName, 2=VerCode-, 3=VerCode+, 4=MinSdk-, 5=MinSdk+, 6=TargetSdk-, 7=TargetSdk+, 8=Fmt, 9=Sign, 10=Keystore, 11=Alias
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
  };

  [[nodiscard]] static bool inside(float x, float y, float left, float top, float w, float h) {
    return x >= left && y >= top && x < left + w && y < top + h;
  }

  [[nodiscard]] std::string generalCacheKey() const {
    if (!preset_) return {};
    return "|" + std::string(preset_->exeName) + "|" + std::string(preset_->iconPath) + "|" + std::to_string(editingField_);
  }

  [[nodiscard]] std::string androidCacheKey(int platform) const {
    if (platform != settings_model::kAndroidPlatformIndex || !preset_) return {};
    return "|" + std::string(preset_->androidApplicationId) + "|" + std::to_string(preset_->androidVersionCode) + "|" +
           std::string(preset_->androidVersionName) + "|" + std::to_string(preset_->androidMinSdk) + "|" +
           std::to_string(preset_->androidTargetSdk) + "|" + std::to_string(preset_->androidOutputFormat) + "|" +
           std::string(preset_->androidKeystorePath) + "|" + std::string(preset_->androidKeyAlias) + "|" +
           (preset_->androidSignRelease ? "1" : "0") + "|" + std::to_string(editingField_);
  }

  static void detectAndroidEnv(bool& hasRoot, bool& hasNdk, std::string& summary) {
    std::error_code ec;
    const char* envHome = std::getenv("ANDROID_HOME");
    const char* envNdk = std::getenv("ANDROID_NDK_HOME");
    const bool cAndroid = fs::exists("C:\\ANDROID", ec);
    hasRoot = cAndroid || (envHome && envHome[0] && fs::exists(envHome, ec));
    hasNdk = (envNdk && envNdk[0] && fs::exists(envNdk, ec)) || (cAndroid && fs::exists("C:\\ANDROID\\ndk", ec));
    if (cAndroid) summary = "C:\\ANDROID";
    else if (envHome && envHome[0]) summary = envHome;
    else summary = "C:\\ANDROID / ANDROID_HOME";
  }

  Action pressAndroid(float lx, float ly) {
    if (!preset_) return Action::Consumed;
    for (const AndroidFieldBox& b : androidBoxes_) {
      if (!inside(lx, ly, b.x, b.y, b.w, b.h)) continue;
      if (b.id == 0 || b.id == 1 || b.id == 10 || b.id == 11) {
        editingField_ = b.id;
        return Action::Consumed;
      }
      editingField_ = -1;
      if (b.id == 2) preset_->androidVersionCode = std::max(1, preset_->androidVersionCode - 1);
      else if (b.id == 3) preset_->androidVersionCode = std::min(999999999, preset_->androidVersionCode + 1);
      else if (b.id == 4) preset_->androidMinSdk = std::max(21, preset_->androidMinSdk - 1);
      else if (b.id == 5) preset_->androidMinSdk = std::min(preset_->androidTargetSdk, preset_->androidMinSdk + 1);
      else if (b.id == 6) preset_->androidTargetSdk = std::max(preset_->androidMinSdk, preset_->androidTargetSdk - 1);
      else if (b.id == 7) preset_->androidTargetSdk = std::min(36, preset_->androidTargetSdk + 1);
      else if (b.id == 8) preset_->androidOutputFormat = (preset_->androidOutputFormat + 1) % 3;
      else if (b.id == 9) preset_->androidSignRelease = !preset_->androidSignRelease;
      return Action::Platform;
    }
    editingField_ = -1;
    return Action::None;
  }

  Action handleTextInput(const char* txt) {
    if (!preset_ || editingField_ < 0 || !txt || !txt[0]) return Action::None;
    char* dst = nullptr;
    std::size_t cap = 0;
    if (editingField_ == 0) { dst = preset_->androidApplicationId; cap = sizeof preset_->androidApplicationId; }
    else if (editingField_ == 1) { dst = preset_->androidVersionName; cap = sizeof preset_->androidVersionName; }
    else if (editingField_ == 10) { dst = preset_->androidKeystorePath; cap = sizeof preset_->androidKeystorePath; }
    else if (editingField_ == 11) { dst = preset_->androidKeyAlias; cap = sizeof preset_->androidKeyAlias; }
    else if (editingField_ == 100) { dst = preset_->exeName; cap = sizeof preset_->exeName; }
    else if (editingField_ == 101) { dst = preset_->iconPath; cap = sizeof preset_->iconPath; }
    if (!dst) return Action::None;
    const std::size_t cur = std::strlen(dst);
    const std::size_t add = std::strlen(txt);
    if (cur + add < cap) std::memcpy(dst + cur, txt, add + 1);
    return Action::Platform;
  }

  Action handleKeyDown(SDL_Keycode key) {
    if (!preset_ || editingField_ < 0) return Action::None;
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_ESCAPE) {
      editingField_ = -1;
      return Action::Consumed;
    }
    if (key == SDLK_BACKSPACE) {
      char* dst = editingField_ == 0 ? preset_->androidApplicationId
                : editingField_ == 1 ? preset_->androidVersionName
                : editingField_ == 10 ? preset_->androidKeystorePath
                : editingField_ == 11 ? preset_->androidKeyAlias
                : editingField_ == 100 ? preset_->exeName
                : preset_->iconPath;
      const std::size_t len = std::strlen(dst);
      if (len > 0) dst[len - 1] = '\0';
      return Action::Platform;
    }
    return Action::None;
  }

  // Clique esquerdo no corpo: escolhe plataforma, edita Android ou pede exportar. Clique em area vazia e consumido.
  Action press(float x, float y, int& platform) {
    const float lx = x - body_.x, ly = y - body_.y + scroll_;
    for (std::size_t i = 0; i < rows_.size(); ++i) {
      const Row& r = rows_[i];
      if (!r.enabled || !inside(lx, ly, kPad, r.y, width_, r.h)) continue;
      editingField_ = -1;
      const int chosen = static_cast<int>(i);
      if (platform == chosen) return Action::Consumed;
      platform = chosen;
      return Action::Platform;
    }
    if (preset_) {
      for (const AndroidFieldBox& b : generalBoxes_) {
        if (inside(lx, ly, b.x, b.y, b.w, b.h)) { editingField_ = b.id; return Action::Consumed; }
      }
    }
    if (platform == settings_model::kAndroidPlatformIndex) {
      const Action a = pressAndroid(lx, ly);
      if (a != Action::None) return a;
    }
    editingField_ = -1;
    if (job_.valid() && progress_ && inside(lx, ly, kPad, cancelBtn_.y, width_, kButtonH)) {
      progress_->cancel.store(true, std::memory_order_relaxed);
      return Action::Consumed;
    }
    if (buttonEnabled_ && inside(lx, ly, kPad, button_.y, width_, kButtonH)) return Action::Export;
    return Action::Consumed;
  }

  void drawGeneralIdentitySection(float& y, float width) {
    if (!preset_) return;
    const float lh = canvas_.lineHeight(kFont);
    const auto drawBox = [&](const char* label, const char* val, const char* fallback, int fieldId) {
      const float labelW = std::min(160.f, width * 0.42f);
      const float boxX = kPad + labelW + 8.f;
      const float boxW = std::max(80.f, width - labelW - 8.f);
      canvas_.addText(kPad, y + (kRowH - lh) * 0.5f, label, kFont, theme_.textDim, labelW);
      canvas_.addSolid(boxX, y, boxW, kRowH, editingField_ == fieldId ? colors_.rowSelected : colors_.row, 0.25f);
      const bool hasVal = val && val[0] != '\0';
      canvas_.addText(boxX + 6.f, y + (kRowH - lh) * 0.5f, hasVal ? val : fallback, kFont, hasVal ? theme_.text : theme_.textDim, boxW - 12.f);
      generalBoxes_.push_back({fieldId, boxX, y, boxW, kRowH});
      y += kRowH + 4.f;
    };
    y += kGap;
    drawBox(T("Executable name"), preset_->exeName, T("(project name)"), 100);
    drawBox(T("Application icon"), preset_->iconPath, T("(.ico / .png in project)"), 101);
  }

  void drawAndroidTextField(float& y, float width, const char* label, const char* val, int fieldId) {
    const float lh = canvas_.lineHeight(kFont);
    const float labelW = std::min(160.f, width * 0.42f);
    const float boxX = kPad + labelW + 8.f;
    const float boxW = std::max(80.f, width - labelW - 8.f);
    canvas_.addText(kPad, y + (kRowH - lh) * 0.5f, label, kFont, theme_.textDim, labelW);
    canvas_.addSolid(boxX, y, boxW, kRowH, editingField_ == fieldId ? colors_.rowSelected : colors_.row, 0.25f);
    const char* shown = (val && val[0]) ? val : "(empty)";
    canvas_.addText(boxX + 6.f, y + (kRowH - lh) * 0.5f, shown, kFont, (val && val[0]) ? theme_.text : theme_.textDim, boxW - 12.f);
    androidBoxes_.push_back({fieldId, boxX, y, boxW, kRowH});
    y += kRowH + 4.f;
  }

  void drawAndroidStepper(float& y, float width, const char* label, int val, int decId, int incId) {
    const float lh = canvas_.lineHeight(kFont);
    const float labelW = std::min(160.f, width * 0.42f);
    const float btnW = 28.f;
    const float boxX = kPad + labelW + 8.f;
    canvas_.addText(kPad, y + (kRowH - lh) * 0.5f, label, kFont, theme_.textDim, labelW);
    canvas_.addSolid(boxX, y, btnW, kRowH, colors_.row, 0.25f);
    canvas_.addText(boxX + 9.f, y + (kRowH - lh) * 0.5f, "-", kFont, theme_.text, btnW);
    androidBoxes_.push_back({decId, boxX, y, btnW, kRowH});
    canvas_.addText(boxX + btnW + 10.f, y + (kRowH - lh) * 0.5f, std::to_string(val), kFont, theme_.text, 70.f);
    const float incX = boxX + btnW + 76.f;
    canvas_.addSolid(incX, y, btnW, kRowH, colors_.row, 0.25f);
    canvas_.addText(incX + 8.f, y + (kRowH - lh) * 0.5f, "+", kFont, theme_.text, btnW);
    androidBoxes_.push_back({incId, incX, y, btnW, kRowH});
    y += kRowH + 4.f;
  }

  void drawAndroidSection(float& y, float width) {
    if (!preset_) return;
    const float lh = canvas_.lineHeight(kFont);
    y += kPad;
    canvas_.addSolid(kPad, y, width, 1.f, theme_.divider, 0.2f);
    y += kPad;
    canvas_.addText(kPad, y, T("Android"), kFont, theme_.text, width);
    y += lh + kGap;
    bool hasRoot = false, hasNdk = false;
    std::string envPath;
    detectAndroidEnv(hasRoot, hasNdk, envPath);
    const std::string envMsg = std::string(T("Android SDK")) + ": " + envPath + " (" + (hasRoot ? T("Found") : T("Missing")) + ", NDK: " + (hasNdk ? T("Found") : T("Missing")) + ")";
    y += canvas_.addParagraph(kPad, y, envMsg, kFont - 1.f, hasRoot ? colors_.ok : colors_.warning, width) + kGap;
    drawAndroidTextField(y, width, T("Application ID"), preset_->androidApplicationId, 0);
    drawAndroidTextField(y, width, T("Version name"), preset_->androidVersionName, 1);
    drawAndroidStepper(y, width, T("Version code"), preset_->androidVersionCode, 2, 3);
    drawAndroidStepper(y, width, T("Min SDK"), preset_->androidMinSdk, 4, 5);
    drawAndroidStepper(y, width, T("Target SDK"), preset_->androidTargetSdk, 6, 7);
    static const char* const kFormats[3] = {"APK", "AAB (Play Store)", ".toolpack"};
    drawAndroidTextField(y, width, T("Output format"), kFormats[std::clamp(preset_->androidOutputFormat, 0, 2)], 8);
    drawAndroidTextField(y, width, T("Sign release"), preset_->androidSignRelease ? T("Yes") : T("No"), 9);
    if (preset_->androidSignRelease) {
      drawAndroidTextField(y, width, T("Keystore path"), preset_->androidKeystorePath, 10);
      drawAndroidTextField(y, width, T("Key alias"), preset_->androidKeyAlias, 11);
    }
    y += canvas_.addParagraph(kPad, y, T("Security: keystore passwords are never saved in project.json."), kFont - 1.f, colors_.warning, width) + kGap;
  }

  void drawExportFooter(float& y, float width, int platform, const std::vector<std::string>& missing) {
    if (missing.empty()) {
      if (const char* why = editor::usability::ExportBlockedReason(false, platformAvailable(platform))) {
        y += canvas_.addParagraph(kPad, y, T(why), kFont - 1.f, colors_.warning, width) + kGap;
      }
    }
    if (job_.valid() && progress_) {
      const std::size_t done = progress_->done.load(std::memory_order_relaxed);
      const std::size_t tot = std::max<std::size_t>(1, progress_->total.load(std::memory_order_relaxed));
      const float frac = std::clamp(static_cast<float>(done) / static_cast<float>(tot), 0.f, 1.f);
      canvas_.addSolid(kPad, y, width, 8.f, colors_.row, 0.25f);
      canvas_.addSolid(kPad, y, width * frac, 8.f, colors_.button, 0.25f);
      y += 12.f;
      canvas_.addText(kPad, y, F("%s %zu / %zu", T("Exporting"), done, tot), kFont - 1.f, theme_.textDim, width);
      y += canvas_.lineHeight(kFont - 1.f) + kGap;
      cancelBtn_ = {kPad, y};
      canvas_.addSolid(kPad, y, width, kButtonH, colors_.buttonOff, 0.3f);
      const std::string cl = T("Cancel");
      const ST::TextLayoutResult clLay = canvas_.layout(cl, kFont);
      canvas_.addText(kPad + (width - clLay.size.x) * 0.5f, y + (kButtonH - clLay.lineHeight) * 0.5f, cl, kFont, theme_.text, width);
      y += kButtonH + kGap;
    }
    if (!result_.empty()) {
      y += kGap;
      y += canvas_.addParagraph(kPad, y, result_, kFont, resultOk_ ? colors_.ok : theme_.error, width) + kGap;
    }
    y += kPad;
    canvas_.addSolid(kPad, y, width, 1.f, theme_.divider, 0.2f);
    y += kPad;
    y += canvas_.addParagraph(kPad, y, T("Open the output folder and double-click Play.bat (Windows) or run play.sh (Linux). The Data/Project folder holds the game files in plain text, so you can open them in other tools."), kFont - 1.f, theme_.textDim, width);
  }

  // Monta o texto e a posicao dos controles (coordenadas do corpo, sem rolagem). Roda so quando algo que aparece muda (plataforma, idioma, faltantes, resultado).
  void rebuild(int platform, const std::vector<std::string>& missing, const std::string& language, float panelW, const std::string& key) {
    canvas_.clear();
    generalBoxes_.clear();
    androidBoxes_.clear();
    built_ = true;
    builtKey_ = key;
    width_ = panelW - 2.f * kPad;
    const float width = width_;
    float y = kPad;
    const float lh = canvas_.lineHeight(kFont);
    canvas_.addText(kPad, y, T("Target platform"), kFont, theme_.textDim, width);
    y += lh + kGap;

    bool anyUnavailable = false;
    for (std::size_t i = 0; i < rows_.size(); ++i) {
      const bool ok = platformAvailable(static_cast<int>(i));
      const bool selectable = ok || static_cast<int>(i) == settings_model::kAndroidPlatformIndex;
      anyUnavailable |= !ok;
      rows_[i] = {y, kRowH, selectable};
      const bool selected = platform == static_cast<int>(i);
      if (selected) canvas_.addSolid(kPad, y, width, kRowH, colors_.rowSelected, 0.3f);
      const SU::Vec4 color = !selectable ? theme_.textDim : theme_.text;
      canvas_.addText(kPad + kRowInset, y + (kRowH - lh) * 0.5f, kExportPlatforms[i], kFont, color, width - 2.f * kRowInset);
      y += kRowH + 2.f;
    }
    if (anyUnavailable) {
      y += kGap;
      y += canvas_.addParagraph(kPad, y, T("Not available in this build yet. Android, Web and UWP need their own toolchains."), kFont - 1.f, theme_.textDim, width);
    }
    drawGeneralIdentitySection(y, width);
    if (platform == settings_model::kAndroidPlatformIndex) drawAndroidSection(y, width);

    y += kPad;
    canvas_.addSolid(kPad, y, width, 1.f, theme_.divider, 0.2f);
    y += kPad;
    canvas_.addText(kPad, y, T("Output folder:"), kFont, theme_.textDim, width);
    y += lh + 2.f;
    const fs::path outRoot = editorFolder() / "Export";
    const bool hasOutDir = !isBlankPath(outRoot.string());
    y += canvas_.addParagraph(kPad, y, hasOutDir ? outRoot.string() : T("Choose a destination folder before exporting."), kFont,
                              hasOutDir ? theme_.text : colors_.warning, width) + kGap;

    if (!missing.empty()) {
      std::string list;
      for (const std::string& m : missing) {
        if (!list.empty()) list += ", ";
        list += T(m.c_str());
      }
      y += kGap;
      y += canvas_.addParagraph(kPad, y, std::string(T("Fill in the Editor info first (File > Editor info). Missing:")) + " " + list, kFont, colors_.warning, width) + kGap;
    }

    buttonEnabled_ = missing.empty() && hasOutDir && platformAvailable(platform) && !job_.valid();
    y += kGap;
    button_ = {kPad, y};
    canvas_.addSolid(kPad, y, width, kButtonH, buttonEnabled_ ? colors_.button : colors_.buttonOff, 0.3f);
    const std::string label = T("Export game");
    const ST::TextLayoutResult labelLayout = canvas_.layout(label, kFont);
    canvas_.addText(kPad + (width - labelLayout.size.x) * 0.5f, y + (kButtonH - labelLayout.lineHeight) * 0.5f, label, kFont,
                    buttonEnabled_ ? theme_.text : theme_.textDim, width);
    y += kButtonH + kGap;
    drawExportFooter(y, width, platform, missing);
    contentH_ = y + kPad;
    (void)language;   // o texto muda com o idioma: a chave do cache ja inclui o idioma
  }

  // Monta os itens de desenho (canvas em cache e barra de rolagem) e envia ao renderizador SpriteUI. Retorna false so se o SDL falhar.
  bool drawPacket(SDL_Renderer* renderer) {
    std::vector<SR::UIRenderItem> items;
    const std::vector<SR::ClipRectGPU> clips{{body_.x, body_.y, body_.x + body_.w, body_.y + body_.h}};
    const SU::UIHandle owner = sui::handleFor(0);
    std::uint64_t paint = 1;
    canvas_.appendItems(items, body_.x, body_.y, scroll_, body_.y, body_.y + body_.h, owner, 0u, paint);
    // Barra de rolagem unica do editor (ui_scrollbar.hpp): so aparece quando o conteudo passa do corpo.
    bar_.layout({body_.x + body_.w - ui_scrollbar::kWidth - ui_scrollbar::kInset, body_.y, ui_scrollbar::kWidth, body_.h}, contentH_, body_.h);
    for (const ui_scrollbar::Quad& q : bar_.quads(palette::active(), scroll_)) {
      if (q.rect.w > 0.f && q.rect.h > 0.f) items.push_back(sui::Canvas::solidItem(q.rect.x, q.rect.y, q.rect.w, q.rect.h, sui::PaletteColor(q.color), 0.8f, owner, 0u, paint++));
    }
    packet_ = extractor_.Build(++frameId_, items, nullptr, clips);
    if (!SR::IsFramePacketValid(packet_)) return true;
    return sdl_.draw(renderer, packet_);
  }

  sui::Theme theme_;
  Colors colors_;
  sui::SpriteUiSdlRenderer& sdl_;
  sui::Canvas canvas_;
  SR::RenderExtractor extractor_;
  SR::FramePacket packet_;
  std::uint64_t frameId_ = 0;

  std::array<Row, kExportPlatforms.size()> rows_{};
  std::vector<AndroidFieldBox> generalBoxes_;
  std::vector<AndroidFieldBox> androidBoxes_;
  ExportPreset* preset_ = nullptr;
  int editingField_ = -1;
  SU::Vec2 button_{};
  SU::Vec2 cancelBtn_{};
  bool buttonEnabled_ = false;
  float width_ = 0.f;
  framed::Chrome chrome_;
  sui::Box body_;   // corpo da moldura neste quadro (vazio: escondida ou minimizada)
  ui_scrollbar::Scrollbar bar_;
  float scroll_ = 0.f;
  float contentH_ = 0.f;
  bool built_ = false;
  std::string builtKey_;
  std::string result_;
  bool resultOk_ = false;
  std::future<xp::Result> job_;   // fechar o editor espera ela acabar: a pasta nao fica pela metade
  std::shared_ptr<xp::ExportProgress> progress_;
};

}  // namespace exportui
}  // namespace editor
