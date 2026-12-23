// Vigia de script preso (lei 131). Script e C++ nativo na thread principal: um laco infinito para o editor inteiro, e
// interromper codigo nativo no meio deixaria travas e memoria pela metade. Entao o vigia nao mexe no script: ele salva o que
// se perderia (a cena de antes do Play), diz qual script travou e deixa o usuario decidir entre esperar e fechar.
#pragma once
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace editor {

class ScriptWatchdog {
public:
  using Clock = std::chrono::steady_clock;
  static constexpr int kRepeat = 6;   // enquanto a mesma chamada continuar presa, avisa de novo a cada kRepeat limites
  struct Hang {
    std::string script;
    std::filesystem::path saved;   // copia de recuperacao; vazio se nao havia cena ou se a gravacao falhou
  };
  using OnHang = std::function<void(const Hang&)>;   // roda na thread do vigia

  ScriptWatchdog(std::chrono::milliseconds limit, OnHang onHang) : limit_(limit), onHang_(std::move(onHang)) {}
  ~ScriptWatchdog() { stop(); }
  ScriptWatchdog(const ScriptWatchdog&) = delete;
  ScriptWatchdog& operator=(const ScriptWatchdog&) = delete;

  // Inicio do Play. O texto da cena e copiado aqui: com o script preso, nada do editor pode ser lido com seguranca.
  void start(std::string sceneText, std::filesystem::path recoveryFile) {
    stop();
    scene_ = std::move(sceneText);
    file_ = std::move(recoveryFile);
    quit_ = false;
    thread_ = std::thread([this] { run(); });
  }
  void stop() {
    {
      std::lock_guard lk(mu_);
      quit_ = true;
    }
    cv_.notify_all();
    if (thread_.joinable()) thread_.join();
  }

  // Em volta de cada chamada de script. Nulo = sem vigia (selftest, jogo exportado).
  class Call {
  public:
    Call(ScriptWatchdog* w, const std::string& script) : w_(w) {
      if (!w_) return;
      std::lock_guard lk(w_->mu_);
      w_->script_ = script;
      w_->since_ = Clock::now();
      w_->inside_ = true;
      ++w_->serial_;
    }
    ~Call() {
      if (!w_) return;
      std::lock_guard lk(w_->mu_);
      w_->inside_ = false;
    }
    Call(const Call&) = delete;
    Call& operator=(const Call&) = delete;

  private:
    ScriptWatchdog* w_;
  };

private:
  void run() {
    std::unique_lock lk(mu_);
    unsigned long long told = 0;
    Clock::time_point again{};
    while (!cv_.wait_for(lk, limit_ / 4, [this] { return quit_; })) {
      if (!inside_ || Clock::now() - since_ < limit_ || (told == serial_ && Clock::now() < again)) continue;
      told = serial_;
      Hang h{script_, {}};
      lk.unlock();   // gravar e perguntar demoram; o script pode terminar nesse meio-tempo
      if (!scene_.empty() && !file_.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(file_.parent_path(), ec);
        std::ofstream f(file_, std::ios::binary | std::ios::trunc);
        f.write(scene_.data(), static_cast<std::streamsize>(scene_.size()));
        f.close();
        if (f) h.saved = file_;
      }
      if (onHang_) onHang_(h);
      lk.lock();
      again = Clock::now() + limit_ * kRepeat;   // conta da resposta do usuario
    }
  }

  const std::chrono::milliseconds limit_;
  const OnHang onHang_;
  std::string scene_;               // so muda com a thread parada
  std::filesystem::path file_;      // idem
  std::mutex mu_;
  std::condition_variable cv_;
  std::string script_;
  Clock::time_point since_{};
  unsigned long long serial_ = 0;
  bool inside_ = false;
  bool quit_ = true;
  std::thread thread_;
};

}  // namespace editor
