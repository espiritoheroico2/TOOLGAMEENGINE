// Vigia de script preso (lei 131). Script e C++ nativo na thread principal: um laco infinito para o editor inteiro.
// O vigia salva o que se perderia (a cena de antes do Play), diz qual script travou e deixa o usuario decidir: parar so o
// script (script_interrupt.hpp), esperar ou fechar. A memoria que o script tinha alocado na hora vaza.
#pragma once
#include "script_interrupt.hpp"
#include "tool/core/cpp23_compat.hpp"

#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

namespace editor {

class ScriptWatchdog {
public:
  using Clock = std::chrono::steady_clock;
  static constexpr int kRepeat = 6;   // enquanto a mesma chamada continuar presa, avisa de novo a cada kRepeat limites
  struct Hang {
    std::string script;
    std::filesystem::path saved;   // copia de recuperacao; vazio se nao havia cena ou se a gravacao falhou
    std::function<bool()> stop;    // para o script; false = nao deu (ele nao passou pelo proprio codigo) ou ja tinha voltado
  };
  using OnHang = std::function<void(const Hang&)>;   // roda na thread do vigia

  ScriptWatchdog(std::chrono::milliseconds limit, OnHang onHang) : limit_(limit), onHang_(std::move(onHang)) {}
  ~ScriptWatchdog() { stop(); }
  ScriptWatchdog(const ScriptWatchdog&) = delete;
  ScriptWatchdog& operator=(const ScriptWatchdog&) = delete;

  // Inicio do Play. O texto da cena e copiado aqui: com o script preso, nada do editor pode ser lido com seguranca.
  void start(std::string sceneText, std::filesystem::path recoveryFile) {
    stop();
    interrupt_.bindCurrentThread();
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

  // Chamada em curso: de quem e, desde quando e a funcao, que diz qual e a DLL.
  struct Running {
    std::string script;
    const void* fn = nullptr;
    Clock::time_point since{};
    unsigned long long serial = 0;
    bool inside = false;
  };

  // Em volta de cada chamada de script. Nulo = sem vigia (selftest, jogo exportado).
  class Call {
  public:
    Call(ScriptWatchdog* w, const std::string& script, const void* fn = nullptr) : w_(w) {
      if (!w_) return;
      std::lock_guard lk(w_->mu_);
      outer_ = std::exchange(w_->now_, Running{script, fn, Clock::now(), ++w_->lastSerial_, true});
    }
    ~Call() {
      if (!w_) return;
      std::lock_guard lk(w_->mu_);
      w_->now_ = std::move(outer_);   // um script chamado por outro devolve a vigia a quem chamou
    }
    Call(const Call&) = delete;
    Call& operator=(const Call&) = delete;

  private:
    ScriptWatchdog* w_;
    Running outer_;
  };

private:
  // Na thread do vigia. A trava garante que a chamada pausada e a mesma do aviso: sem ela, nenhuma comeca nem termina.
  bool interrupt(unsigned long long serial, const void* fn) {
    const ScriptInterrupt::Range script = ScriptInterrupt::moduleOf(fn);   // antes de pausar: usa a trava do carregador
    for (const auto end = Clock::now() + std::chrono::seconds(3); Clock::now() < end; std::this_thread::yield()) {
      const std::lock_guard lk(mu_);
      if (!now_.inside || now_.serial != serial) return false;
      if (interrupt_.tryOnce(script)) return true;
    }
    return false;
  }

  void run() {
    std::unique_lock lk(mu_);
    unsigned long long told = 0;
    Clock::time_point again{};
    while (!cv_.wait_for(lk, limit_ / 4, [this] { return quit_; })) {
      if (!now_.inside || Clock::now() - now_.since < limit_ || (told == now_.serial && Clock::now() < again)) continue;
      told = now_.serial;
      Hang h{now_.script, {}, [this, serial = now_.serial, fn = now_.fn] { return interrupt(serial, fn); }};
      lk.unlock();   // gravar e perguntar demoram; o script pode terminar nesse meio-tempo
      if (!scene_.empty() && !file_.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(file_.parent_path(), ec);
        std::filesystem::path tmp = file_;
        tmp += ".tmp";
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        f.write(scene_.data(), static_cast<std::streamsize>(scene_.size()));
        f.flush();
        const bool ok = f.good();
        f.close();
        if (ok && !f.fail()) {
          std::filesystem::rename(tmp, file_, ec);
          if (ec) {
            std::error_code ec2;
            std::filesystem::remove(file_, ec2);
            ec.clear();
            std::filesystem::rename(tmp, file_, ec);
          }
          if (!ec) h.saved = file_;
          else std::filesystem::remove(tmp, ec);
        } else {
          std::filesystem::remove(tmp, ec);
        }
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
  Running now_;
  ScriptInterrupt interrupt_;
  unsigned long long lastSerial_ = 0;
  bool quit_ = true;
  std::thread thread_;
};

}  // namespace editor
