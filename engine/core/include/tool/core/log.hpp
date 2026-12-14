// ToolEngine - log simples com sink substituivel (editor, arquivo, testes).
#pragma once
#include "tool/core/types.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <condition_variable>
#include <cstddef>
#include <cstdio>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace tool {

// Severidade da mensagem, do menos ao mais grave.
enum class LogLevel : u8 { Trace, Info, Warn, Error };

// Texto fixo do nivel (ex.: "WARN") para impressao.
inline const char* toString(LogLevel l) {
  switch (l) {
  case LogLevel::Trace: return "TRACE";
  case LogLevel::Info: return "INFO";
  case LogLevel::Warn: return "WARN";
  case LogLevel::Error: return "ERROR";
  }
  return "?";
}

// Subsistema emissor do registro estruturado.
enum class LogSubsystem : u8 { Core, Scene, Assets, Rhi, Render, Physics, Audio, Script, Editor, Ui };

// Nome legivel do subsistema (ex.: "Render").
inline const char* logSubsystemName(LogSubsystem s) {
  switch (s) {
  case LogSubsystem::Core: return "Core";
  case LogSubsystem::Scene: return "Scene";
  case LogSubsystem::Assets: return "Assets";
  case LogSubsystem::Rhi: return "Rhi";
  case LogSubsystem::Render: return "Render";
  case LogSubsystem::Physics: return "Physics";
  case LogSubsystem::Audio: return "Audio";
  case LogSubsystem::Script: return "Script";
  case LogSubsystem::Editor: return "Editor";
  case LogSubsystem::Ui: return "Ui";
  }
  return "?";
}

// Limite da fila assincrona: evita crescimento sem teto de RAM sob rajadas de log sem bloquear a thread chamadora.
inline constexpr std::size_t kMaxPendingLogs = 4096;

// Q-249: remove prefixos pessoais de caminho (C:\Users\<nome>\..., /home/<nome>/..., /Users/<nome>/...) ao exportar diagnosticos.
inline std::string sanitizeLogPath(std::string_view text) {
  auto isAlpha = [](char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); };
  auto toLow = [](char c) -> char { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c; };
  auto eqI = [&](std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t k = 0; k < a.size(); ++k) if (toLow(a[k]) != toLow(b[k])) return false;
    return true;
  };
  auto isNameEnd = [](char c) {
    return c == '/' || c == '\\' || c == ' ' || c == '\t' || c == '\r' || c == '\n' ||
           c == '"' || c == '\'' || c == ',' || c == ';' || c == ')' || c == ']' || c == '>';
  };
  std::string out;
  out.reserve(text.size());
  for (std::size_t i = 0; i < text.size();) {
    std::size_t prefixLen = 0;
    // Windows: <drive>:\Users\<name> ou <drive>:/Users/<name>
    if (i + 9 <= text.size() && isAlpha(text[i]) && text[i + 1] == ':' &&
        (text[i + 2] == '\\' || text[i + 2] == '/') &&
        eqI(text.substr(i + 3, 5), "users") &&
        (text[i + 8] == '\\' || text[i + 8] == '/')) {
      prefixLen = 9;
    } else if (text[i] == '/') {
      const bool boundary = (i == 0) ||
                            (!std::isalnum(static_cast<unsigned char>(text[i - 1])) && text[i - 1] != '_' && text[i - 1] != '/') ||
                            (i >= 2 && text[i - 1] == '/' && text[i - 2] == '/');
      if (boundary) {
        if (i + 6 <= text.size() && text.substr(i, 6) == "/home/") prefixLen = 6;
        else if (i + 7 <= text.size() && text.substr(i, 7) == "/Users/") prefixLen = 7;
      }
    }
    if (prefixLen > 0) {
      std::size_t j = i + prefixLen;
      while (j < text.size() && !isNameEnd(text[j])) ++j;
      if (j > i + prefixLen) {
        out.append("<user>");
        i = j;
        continue;
      }
    }
    out.push_back(text[i++]);
  }
  return out;
}

// Logger global (singleton). Sem sink definido, imprime em stdout (Trace/Info) ou stderr (Warn/Error).
class Logger {
public:
  using Sink = std::function<void(LogLevel, std::string_view)>;

  // Instancia unica do logger.
  static Logger& get() {
    static Logger inst;
    return inst;
  }
  // Define o destino das mensagens (ex.: console do editor ou arquivo). Passe vazio para voltar a imprimir na tela.
  void setSink(Sink s) {
    flush();   // linhas ja enfileiradas vao para o sink antigo
    std::lock_guard lk(mu_);
    sink_ = std::move(s);
  }
  // Descarta o sink sem entregar a fila (caminho de excecao: o sink pode apontar para objetos ja destruidos).
  void dropSink() {
    std::lock_guard lk(mu_);
    sink_ = nullptr;
  }
  // Mensagens abaixo deste nivel sao descartadas. Padrao: Info.
  void setMinLevel(LogLevel l) { min_.store(l, std::memory_order_relaxed); }

  // Modo assincrono: log() so enfileira (mutex curto, sem chamar o sink); uma thread propria entrega em ordem.
  // Evita que a thread de render espere o mutex do sink ou I/O do console (paradas de 200+ ms no soak).
  void startAsync() {
    std::lock_guard lk(qmu_);
    if (async_) return;
    stop_ = false;
    async_ = true;
    dropped_.store(0, std::memory_order_relaxed);
    queue_.reserve(std::min<std::size_t>(kMaxPendingLogs, 256));
    worker_ = std::thread([this] { run(); });
  }
  // Entrega tudo o que falta e volta ao modo sincrono. Chamar ao sair e em erro fatal.
  void stopAsync() {
    {
      std::lock_guard lk(qmu_);
      if (!async_) return;
      stop_ = true;
    }
    cv_.notify_one();
    if (worker_.joinable()) worker_.join();
    flush();
    std::lock_guard lk(qmu_);
    async_ = false;
  }
  // Entrega agora, na thread chamadora, tudo o que esta na fila (em ordem). No modo sincrono nao faz nada.
  void flush() {
    std::lock_guard dk(drainMu_);   // uma entrega por vez: preserva a ordem entre a thread de log e quem chama flush()
    std::vector<Item> batch;
    {
      std::lock_guard lk(qmu_);
      batch.swap(queue_);
    }
    for (auto& it : batch) deliver(it.first, it.second);
  }

  // Envia uma mensagem ao sink ou ao console de forma segura entre threads.
  void log(LogLevel l, std::string_view msg) {
    if (l < min_.load(std::memory_order_relaxed)) return;
    {
      std::lock_guard lk(qmu_);
      if (async_ && !stop_) {
        if (queue_.size() >= kMaxPendingLogs) {
          dropped_.fetch_add(1, std::memory_order_relaxed);
          return;
        }
        queue_.emplace_back(l, std::string(msg));
        cv_.notify_one();
        return;
      }
    }
    deliver(l, msg);
  }

  // Quantidade de mensagens descartadas por saturacao da fila assincrona (kMaxPendingLogs).
  std::size_t droppedLogCount() const { return dropped_.load(std::memory_order_relaxed); }

  ~Logger() { stopAsync(); }

private:
  using Item = std::pair<LogLevel, std::string>;

  void deliver(LogLevel l, std::string_view msg) {
    std::lock_guard lk(mu_);
    if (sink_) {
      sink_(l, msg);
      return;
    }
    std::fprintf(l >= LogLevel::Warn ? stderr : stdout, "[%s] %.*s\n", toString(l), static_cast<int>(msg.size()),
                 msg.data());
  }
  void run() {
    for (;;) {
      {
        std::unique_lock lk(qmu_);
        cv_.wait(lk, [this] { return stop_ || !queue_.empty(); });
        if (stop_) return;   // stopAsync() faz o flush final
      }
      flush();
    }
  }

  mutable std::recursive_mutex mu_;   // recursivo: um sink que chame log() de novo nao trava
  Sink sink_;
  std::atomic<LogLevel> min_{LogLevel::Info};
  std::mutex qmu_, drainMu_;          // qmu_ so guarda a fila (tempo minimo); drainMu_ serializa as entregas
  std::condition_variable cv_;
  std::vector<Item> queue_;
  std::thread worker_;
  std::atomic<std::size_t> dropped_{0};
  bool async_ = false, stop_ = false;
};

// Atalho para log de nivel Info.
inline void logInfo(std::string_view m) { Logger::get().log(LogLevel::Info, m); }
// Atalho para log de nivel Warn.
inline void logWarn(std::string_view m) { Logger::get().log(LogLevel::Warn, m); }
// Atalho para log de nivel Error.
inline void logError(std::string_view m) { Logger::get().log(LogLevel::Error, m); }
// Quantidade de logs descartados pela fila assincrona saturada.
inline std::size_t droppedLogCount() { return Logger::get().droppedLogCount(); }
// Log estruturado com codigo e subsistema: "[code][Subsystem] msg".
inline void logStructured(LogSubsystem sub, LogLevel lvl, std::string_view code, std::string_view msg) {
  std::string formatted;
  formatted.reserve(code.size() + 24 + msg.size());
  if (!code.empty()) {
    formatted.push_back('[');
    formatted.append(code);
    formatted.push_back(']');
  }
  formatted.push_back('[');
  formatted.append(logSubsystemName(sub));
  formatted.append("] ");
  formatted.append(msg);
  Logger::get().log(lvl, formatted);
}

} // namespace tool
