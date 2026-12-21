#pragma once

// Janela "Window > MCP Server" em SpriteUI (moldura padrao framed::Chrome).
// Mostra estado do ConsoleServer (sem nunca expor token de sessao), caminho do exe e do projeto,
// ferramentas MCP expostas e blocos JSON prontos para copiar (Claude Desktop/Code e Antigravity/Gemini CLI).

#include "console_cmd.hpp"
#include "framed_window.hpp"
#include "i18n.hpp"
#include "sui_palette.hpp"
#include "sui_panel.hpp"
#include "theme_colors.hpp"
#include "ui_scrollbar.hpp"
#include "spriteui_host.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

namespace editor::mcp_panel {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace ST = ToolEngine::SpriteUi::Text;

struct ToolDoc {
  const char* name;
  const char* summary;
};

// Ferramentas expostas pela ponte MCP (espelhadas de mcp_bridge.hpp).
inline const std::array<ToolDoc, 8>& exposedTools() {
  static const std::array<ToolDoc, 8> kTools{{
      {"run_console_command",
       "Executa um comando do console do ToolEngine (ex.: feature.list, camera.orbit quadros=300)."},
      {"list_console_commands",
       "Lista os comandos disponiveis no console do editor (equivale a help)."},
      {"project_list_files",
       "Lista arquivos e pastas dentro do projeto aberto (ignora .git e .tool_trash)."},
      {"project_read_file",
       "Le arquivo de texto/script do projeto (ate 256 KB, com recorte opcional por linha)."},
      {"project_create_file",
       "Cria arquivo de texto/script no projeto (sobrescrever exige confirmacao) e valida scripts."},
      {"project_edit_file",
       "Edita trecho exato de arquivo de texto/script, preserva quebras de linha e valida scripts."},
      {"project_rename_file",
       "Renomeia ou move arquivo dentro do projeto (recusa destino ja existente)."},
      {"project_trash_file",
       "Move arquivo do projeto para .tool_trash/ (exige confirmacao e permite file.undo)."},
  }};
  return kTools;
}

// Gera o JSON mcpServers com barras e aspas escapadas para colar no cliente MCP.
inline std::string buildMcpConfigJson(const std::string& exePath, const std::string& projectPath) {
  return "{\n"
         "  \"mcpServers\": {\n"
         "    \"toolengine\": {\n"
         "      \"command\": \"" +
         console_cmd::jsonEscape(exePath) +
         "\",\n"
         "      \"args\": [\"--mcp\", \"--project\", \"" +
         console_cmd::jsonEscape(projectPath) +
         "\"]\n"
         "    }\n"
         "  }\n"
         "}";
}

// Caminho real do executavel do editor a partir da base do SDL.
inline std::string defaultExePath() {
  const char* base = SDL_GetBasePath();
  const std::filesystem::path dir = base ? std::filesystem::path(base) : std::filesystem::current_path();
#if defined(_WIN32)
  return (dir / "ToolEditor.exe").string();
#else
  return (dir / "ToolEditor").string();
#endif
}

enum class Action : std::uint8_t {
  None,
  Consumed,
  ToggleServer,
  ToggleAutoStart,
  ToggleReadOnly,
  CopyClaude,
  CopyAntigravity
};

struct State {
  bool serverRunning = false;
  std::string pipeName;
  bool autoStart = false;
  bool readOnly = false;
  std::string projectPath;
  std::string exePath;
  std::string language;
};

inline constexpr float kWidth = 580.f;
inline constexpr float kStartContentH = 540.f;
inline constexpr float kScrollStep = 40.f;
inline constexpr float kPad = 16.f;
inline constexpr float kGap = 8.f;
inline constexpr float kFont = 14.f;
inline constexpr float kSmall = 12.f;
inline constexpr float kButtonH = 28.f;
inline constexpr float kCheckSize = 18.f;
inline constexpr float kCopyBtnW = 84.f;

struct Colors {
  SU::Vec4 box, codeBg, button, buttonCopy;
  SU::Vec4 ok = sui::Srgb(0.4f, 0.9f, 0.5f);
  Colors() {
    const editor::theme_colors::Colors t = editor::theme_colors::Active();
    box = sui::PaletteColor(t.surface);
    codeBg = sui::PaletteColor(t.field);
    button = sui::PaletteColor(t.btnOn);
    buttonCopy = sui::PaletteColor(t.btn);
  }
};

class McpPanel {
 public:
  McpPanel(const sui::TextAtlasSet& text, sui::SpriteUiSdlRenderer& sdl)
      : sdl_{sdl}, canvas_{text}, chrome_{text, sdl} {}
  McpPanel(const McpPanel&) = delete;
  McpPanel& operator=(const McpPanel&) = delete;

  framed::Chrome& chrome() { return chrome_; }

  void setServerError(const std::string& err) { serverError_ = err; }

  Action handleEvent(const SDL_Event& e, bool& open) {
    if (!open || !chrome_.visible()) return Action::None;
    if (chrome_.handleEvent(e)) return Action::Consumed;
    switch (e.type) {
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button != SDL_BUTTON_LEFT || !body_.contains(e.button.x, e.button.y)) return Action::None;
        if (bar_.pointerDown(e.button.x, e.button.y, scroll_)) {
          scroll_ = ui_scrollbar::clampScroll(scroll_, contentH_, body_.h);
          return Action::Consumed;
        }
        return press(e.button.x, e.button.y);
      case SDL_EVENT_MOUSE_MOTION:
        if (bar_.pointerMove(e.motion.x, e.motion.y, scroll_))
          scroll_ = ui_scrollbar::clampScroll(scroll_, contentH_, body_.h);
        return bar_.dragging() ? Action::Consumed : Action::None;
      case SDL_EVENT_MOUSE_BUTTON_UP:
        return e.button.button == SDL_BUTTON_LEFT && bar_.pointerUp() ? Action::Consumed : Action::None;
      case SDL_EVENT_MOUSE_WHEEL:
        if (!body_.contains(e.wheel.mouse_x, e.wheel.mouse_y)) return Action::None;
        scroll_ = ui_scrollbar::clampScroll(scroll_ - e.wheel.y * kScrollStep, contentH_, body_.h);
        return Action::Consumed;
      default:
        return Action::None;
    }
  }

  bool draw(SDL_Renderer* renderer, SDL_Window* window, bool open, const State& st) {
    if (!open) {
      chrome_.hide();
      return true;
    }
    if (!renderer || !window) return false;
    int ww = 0, wh = 0;
    if (!SDL_GetWindowSize(window, &ww, &wh)) return false;
    if (ww <= 0 || wh <= 0) return true;
    const sui::Box body = chrome_.prepare(
        static_cast<float>(ww), static_cast<float>(wh), kWidth,
        framed::frameHeightFor(contentH_ > 0.f ? contentH_ : kStartContentH));
    if (!chrome_.draw(renderer, T("MCP Server"))) return false;
    if (body.w <= 0.f || body.h <= 0.f) {
      body_ = {};
      return true;
    }
    body_ = body;
    theme_ = sui::Theme{};
    colors_ = Colors{};
    // Limpa o estado de copiado se o projeto ou executavel mudou (o JSON gerado tambem mudou).
    if (st.exePath != lastExe_ || st.projectPath != lastProject_) copiedBlock_ = 0;
    lastExe_ = st.exePath;
    lastProject_ = st.projectPath;
    const float w = body.w;
    const std::string key = std::to_string(editor::theme_colors::Signature()) + "#" +
                            (st.serverRunning ? "1" : "0") + "|" + st.pipeName + "|" +
                            (st.autoStart ? "1" : "0") + "|" + (st.readOnly ? "1" : "0") + "|" +
                            st.projectPath + "|" + st.exePath + "|" +
                            st.language + "|" + serverError_ + "|" + std::to_string(copiedBlock_) + "|" +
                            std::to_string(w);
    if (!built_ || key != builtKey_) rebuild(st, w, key);
    scroll_ = ui_scrollbar::clampScroll(scroll_, contentH_, body_.h);
    return drawPacket(renderer);
  }

 private:
  struct Rect {
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
    [[nodiscard]] bool contains(float px, float py) const {
      return px >= x && py >= y && px < x + w && py < y + h;
    }
  };

  Action press(float x, float y) {
    const float lx = x - body_.x;
    const float ly = y - body_.y + scroll_;
    if (serverBtn_.contains(lx, ly)) return Action::ToggleServer;
    if (autoCheck_.contains(lx, ly)) return Action::ToggleAutoStart;
    if (readOnlyCheck_.contains(lx, ly)) return Action::ToggleReadOnly;
    if (copyClaudeBtn_.contains(lx, ly)) {
      const std::string json = buildMcpConfigJson(lastExe_, lastProject_);
      SDL_SetClipboardText(json.c_str());
      copiedBlock_ = 1;
      return Action::CopyClaude;
    }
    if (copyAgBtn_.contains(lx, ly)) {
      const std::string json = buildMcpConfigJson(lastExe_, lastProject_);
      SDL_SetClipboardText(json.c_str());
      copiedBlock_ = 2;
      return Action::CopyAntigravity;
    }
    return Action::Consumed;
  }

  void drawCodeBlock(float x, float& y, float width, const std::string& title, const std::string& json,
                     Rect& outCopyBtn, int blockId) {
    const float lh = canvas_.lineHeight(kFont);
    canvas_.addText(x, y + (kButtonH - lh) * 0.5f, title, kFont, theme_.text, width - kCopyBtnW - kGap);
    outCopyBtn = {x + width - kCopyBtnW, y, kCopyBtnW, kButtonH};
    canvas_.addSolid(outCopyBtn.x, outCopyBtn.y, outCopyBtn.w, outCopyBtn.h, colors_.buttonCopy, 0.3f);
    const std::string btnLabel = (copiedBlock_ == blockId) ? T("Copied") : T("Copy");
    const ST::TextLayoutResult bl = canvas_.layout(btnLabel, kSmall);
    canvas_.addText(outCopyBtn.x + (outCopyBtn.w - bl.size.x) * 0.5f,
                    outCopyBtn.y + (outCopyBtn.h - bl.lineHeight) * 0.5f,
                    btnLabel, kSmall, theme_.text, outCopyBtn.w);
    y += kButtonH + 4.f;

    const float boxTop = y;
    std::vector<std::string> lines;
    std::istringstream iss(json);
    for (std::string line; std::getline(iss, line);) lines.push_back(std::move(line));
    const float codeLh = canvas_.lineHeight(kSmall);
    const float boxPad = 8.f;
    float innerY = boxTop + boxPad;
    // Calcula altura antes de desenhar texto para o fundo ficar atras do codigo.
    const float estH = boxPad * 2.f + static_cast<float>(std::max<std::size_t>(1, lines.size())) * (codeLh + 2.f);
    canvas_.addSolid(x, boxTop, width, estH, colors_.codeBg, 0.3f);
    for (const std::string& line : lines) {
      canvas_.addText(x + boxPad, innerY, line, kSmall, theme_.text, width - 2.f * boxPad);
      innerY += codeLh + 2.f;
    }
    y = boxTop + estH + kGap;
  }

  void rebuild(const State& st, float panelW, const std::string& key) {
    canvas_.clear();
    built_ = true;
    builtKey_ = key;
    const float width = std::max(120.f, panelW - 2.f * kPad);
    float y = kPad;
    const float lh = canvas_.lineHeight(kFont);
    const float smallLh = canvas_.lineHeight(kSmall);

    // Estado do ConsoleServer (nunca exibe token de sessao).
    canvas_.addText(kPad, y, T("Console Server"), kFont, theme_.textDim, width);
    y += lh + 4.f;
    const std::string statusText = st.serverRunning ? T("Status: Running") : T("Status: Stopped");
    canvas_.addText(kPad, y, statusText, kFont, st.serverRunning ? colors_.ok : theme_.textDim, width);
    y += lh + 2.f;
    if (st.serverRunning && !st.pipeName.empty()) {
      y += canvas_.addParagraph(kPad, y, std::string("Pipe: ") + st.pipeName, kSmall, theme_.textDim, width) + 2.f;
    }
    if (!serverError_.empty()) {
      y += canvas_.addParagraph(kPad, y, serverError_, kSmall, theme_.error, width) + 4.f;
    }

    y += 4.f;
    serverBtn_ = {kPad, y, width, kButtonH};
    canvas_.addSolid(serverBtn_.x, serverBtn_.y, serverBtn_.w, serverBtn_.h, colors_.button, 0.3f);
    const std::string srvLabel = st.serverRunning ? T("Stop server") : T("Start server");
    const ST::TextLayoutResult srvL = canvas_.layout(srvLabel, kFont);
    canvas_.addText(kPad + (width - srvL.size.x) * 0.5f, y + (kButtonH - srvL.lineHeight) * 0.5f, srvLabel, kFont,
                    theme_.text, width);
    y += kButtonH + kGap;

    // Checkbox persistente de inicio automatico.
    autoCheck_ = {kPad, y, width, std::max(kCheckSize, lh) + 4.f};
    const float boxY = y + (autoCheck_.h - kCheckSize) * 0.5f;
    canvas_.addSolid(kPad, boxY, kCheckSize, kCheckSize, st.autoStart ? colors_.button : colors_.codeBg, 0.3f);
    if (st.autoStart) {
      const ST::TextLayoutResult ck = canvas_.layout("x", kSmall);
      canvas_.addText(kPad + (kCheckSize - ck.size.x) * 0.5f, boxY + (kCheckSize - ck.lineHeight) * 0.5f, "x",
                      kSmall, theme_.text, kCheckSize);
    }
    canvas_.addText(kPad + kCheckSize + 8.f, y + (autoCheck_.h - lh) * 0.5f,
                    T("Start MCP/Console server on editor startup"), kFont, theme_.text,
                    width - kCheckSize - 8.f);
    y += autoCheck_.h + kGap;

    // Checkbox de modo somente leitura: bloqueia mutacoes vindas do canal externo/MCP.
    readOnlyCheck_ = {kPad, y, width, std::max(kCheckSize, lh) + 4.f};
    const float roBoxY = y + (readOnlyCheck_.h - kCheckSize) * 0.5f;
    canvas_.addSolid(kPad, roBoxY, kCheckSize, kCheckSize, st.readOnly ? colors_.button : colors_.codeBg, 0.3f);
    if (st.readOnly) {
      const ST::TextLayoutResult ck = canvas_.layout("x", kSmall);
      canvas_.addText(kPad + (kCheckSize - ck.size.x) * 0.5f, roBoxY + (kCheckSize - ck.lineHeight) * 0.5f, "x",
                      kSmall, theme_.text, kCheckSize);
    }
    canvas_.addText(kPad + kCheckSize + 8.f, y + (readOnlyCheck_.h - lh) * 0.5f,
                    T("Read-only mode"), kFont, theme_.text,
                    width - kCheckSize - 8.f);
    y += readOnlyCheck_.h + kGap;

    canvas_.addSolid(kPad, y, width, 1.f, theme_.divider, 0.2f);
    y += kGap;

    // Caminhos reais do executavel e do projeto atual.
    canvas_.addText(kPad, y, T("Executable:"), kSmall, theme_.textDim, width);
    y += smallLh + 2.f;
    y += canvas_.addParagraph(kPad, y, st.exePath, kSmall, theme_.text, width) + 4.f;
    canvas_.addText(kPad, y, T("Project:"), kSmall, theme_.textDim, width);
    y += smallLh + 2.f;
    y += canvas_.addParagraph(kPad, y, st.projectPath, kSmall, theme_.text, width) + kGap;

    canvas_.addSolid(kPad, y, width, 1.f, theme_.divider, 0.2f);
    y += kGap;

    // Lista das ferramentas MCP expostas (mcp_bridge.hpp).
    canvas_.addText(kPad, y, T("Exposed MCP tools"), kFont, theme_.textDim, width);
    y += lh + 4.f;
    for (const ToolDoc& t : exposedTools()) {
      canvas_.addText(kPad, y, t.name, kFont, theme_.text, width);
      y += lh + 1.f;
      y += canvas_.addParagraph(kPad + 8.f, y, t.summary, kSmall, theme_.textDim, width - 8.f) + 4.f;
    }
    y += canvas_.addParagraph(
             kPad, y,
             T("Tip: console command 'help' lists all commands available via run_console_command."),
             kSmall, theme_.textDim, width) +
         kGap;

    canvas_.addSolid(kPad, y, width, 1.f, theme_.divider, 0.2f);
    y += kGap;

    // Blocos de configuracao prontos para copiar.
    const std::string json = buildMcpConfigJson(st.exePath, st.projectPath);
    drawCodeBlock(kPad, y, width, "Claude Desktop / Claude Code", json, copyClaudeBtn_, 1);
    drawCodeBlock(kPad, y, width, "Antigravity / Gemini CLI", json, copyAgBtn_, 2);

    contentH_ = y + kPad;
  }

  bool drawPacket(SDL_Renderer* renderer) {
    std::vector<SR::UIRenderItem> items;
    const std::vector<SR::ClipRectGPU> clips{{body_.x, body_.y, body_.x + body_.w, body_.y + body_.h}};
    const SU::UIHandle owner = sui::handleFor(0);
    std::uint64_t paint = 1;
    canvas_.appendItems(items, body_.x, body_.y, scroll_, body_.y, body_.y + body_.h, owner, 0u, paint);
    bar_.layout({body_.x + body_.w - ui_scrollbar::kWidth - ui_scrollbar::kInset, body_.y, ui_scrollbar::kWidth,
                 body_.h},
                contentH_, body_.h);
    for (const ui_scrollbar::Quad& q : bar_.quads(palette::active(), scroll_)) {
      if (q.rect.w > 0.f && q.rect.h > 0.f) {
        items.push_back(sui::Canvas::solidItem(q.rect.x, q.rect.y, q.rect.w, q.rect.h,
                                               sui::PaletteColor(q.color), 0.8f, owner, 0u, paint++));
      }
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

  Rect serverBtn_{};
  Rect autoCheck_{};
  Rect readOnlyCheck_{};
  Rect copyClaudeBtn_{};
  Rect copyAgBtn_{};
  framed::Chrome chrome_;
  sui::Box body_{};
  ui_scrollbar::Scrollbar bar_;
  float scroll_ = 0.f;
  float contentH_ = 0.f;
  bool built_ = false;
  std::string builtKey_;
  std::string lastExe_;
  std::string lastProject_;
  std::string serverError_;
  int copiedBlock_ = 0;
};

}  // namespace editor::mcp_panel
