// ToolEngine - log simples com sink substituivel (editor, arquivo, testes).
#pragma once
#include "tool/core/types.hpp"

#include <atomic>
#include <condition_variable>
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
        queue_.emplace_back(l, std::string(msg));
        cv_.notify_one();
        return;
      }
    }
    deliver(l, msg);
  }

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
  bool async_ = false, stop_ = false;
};

// Atalho para log de nivel Info.
inline void logInfo(std::string_view m) { Logger::get().log(LogLevel::Info, m); }
// Atalho para log de nivel Warn.
inline void logWarn(std::string_view m) { Logger::get().log(LogLevel::Warn, m); }
// Atalho para log de nivel Error.
inline void logError(std::string_view m) { Logger::get().log(LogLevel::Error, m); }

} // namespace tool
