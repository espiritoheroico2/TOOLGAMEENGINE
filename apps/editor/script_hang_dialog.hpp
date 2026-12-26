// Aviso de script preso no editor: registra TOOL-E005 e pergunta se o usuario quer parar o script, esperar ou fechar.
#pragma once
#include "script_watchdog.hpp"
#include "tool/debug/debug.hpp"

#include <memory>
#include <string>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace editor {

// 5 s: bem acima de um quadro lento e do tempo em que o Windows marca a janela como "Nao respondendo".
inline std::unique_ptr<ScriptWatchdog> makeScriptWatchdog() {
  return std::make_unique<ScriptWatchdog>(std::chrono::seconds(5), [](const ScriptWatchdog::Hang& h) {
    const std::string saved = h.saved.empty() ? std::string("The scene could not be saved.")
                                              : "The scene from before Play was saved as:\n" + h.saved.string();
    const std::string msg = "The script \"" + h.script + "\" has not returned for 5 seconds. It may be in an infinite loop.";
    tool::debug().report("TOOL-E005", tool::Severity::Error, msg + " " + saved);
#if defined(_WIN32)
    // Thread do vigia: a principal esta presa no script, entao a caixa e do Windows e nao pode ter a janela dela como dona.
    const auto yes = [](const std::string& text) {
      const int len = MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, nullptr, 0);
      std::wstring w(static_cast<size_t>(len), L'\0');
      MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, w.data(), len);
      return MessageBoxW(nullptr, w.c_str(), L"ToolEngine: script not responding",
                         MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 | MB_TOPMOST | MB_SETFOREGROUND) == IDYES;
    };
    if (!yes(msg + "\n\n" + saved + "\n\nStop this script? The editor stays open. Choose No to keep waiting.")) return;
    if (h.stop()) return;
    if (yes("The script \"" + h.script + "\" could not be stopped, or it has just returned.\n\n" + saved +
            "\n\nClose the editor now? Choose No to keep waiting."))
      TerminateProcess(GetCurrentProcess(), 3);   // sem destrutores: eles esperariam o script
#endif
  });
}

}  // namespace editor
