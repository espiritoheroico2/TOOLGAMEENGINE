// ToolEngine Editor - fila e executor dos comandos do Console (sem SDL, sem Editor; roda so na thread principal).
//
// Origens: 0 = painel Console; 1.. = conexoes do canal externo (uma por cliente conectado).
// Regras (testadas em tests/test_console_exec.cpp):
//  - No maximo `maxPerFrame` comandos e ~`budgetMs` ms por quadro (sempre roda pelo menos um se houver fila).
//  - Cada origem tem a sua fila; comando com deferFrames > 0 (ou deferKey) segura SO a fila daquela origem:
//    a resposta final sai depois de N quadros (beginFrame) ou quando o dono da chave concluir (resolveKey).
//  - resolveKey conclui/cancela pendencias pela chave (ex.: "orbit" cancelado vira code "cancelled").
//  - dropOrigin (cliente desconectou) descarta fila e pendencias da origem sem responder a ninguem.
//  - Teto de `maxQueued` pedidos aguardando; acima disso submit() recusa (o chamador responde "busy").
#pragma once

#include "console_cmd.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>

namespace editor::console_exec {

using console_cmd::Perm;
using console_cmd::Result;

struct Request {
  std::uint64_t origin = 0;
  std::optional<std::int64_t> id;   // so o canal externo tem id
  std::string line;
  Perm maxPerm = Perm::Edit;
};

struct Options {
  std::size_t maxPerFrame = 16;
  double budgetMs = 2.0;
  std::size_t maxQueued = 64;
  std::function<double()> nowMs;   // relogio em ms; vazio = steady_clock
  std::function<void(const Request&, const Result&)> onRun;   // chamado logo apos executar cada comando (auditoria)
};

class Executor {
 public:
  using Sink = std::function<void(const Request&, Result&&)>;

  Executor(const console_cmd::Registry& reg, Sink sink, Options opt = {})
      : reg_(reg), sink_(std::move(sink)), opt_(std::move(opt)) {
    if (!opt_.nowMs) {
      opt_.nowMs = []() {
        using C = std::chrono::steady_clock;
        return std::chrono::duration<double, std::milli>(C::now().time_since_epoch()).count();
      };
    }
  }

  // false = fila cheia (o chamador responde code "busy").
  bool submit(Request rq) {
    if (queued_ >= opt_.maxQueued) return false;
    ++queued_;
    origins_[rq.origin].q.push_back(std::move(rq));
    return true;
  }

  // Chamar uma vez por quadro, antes de runFrame: adianta os contadores e conclui o que chegou a zero.
  void beginFrame() {
    std::vector<std::pair<Request, Result>> done;
    for (auto& kv : origins_) {
      Origin& o = kv.second;
      if (!o.pending || !o.pending->framed) continue;
      if (o.pending->remaining > 0) --o.pending->remaining;
      if (o.pending->remaining == 0) {
        done.emplace_back(std::move(o.pending->req), std::move(o.pending->res));
        o.pending.reset();
      }
    }
    for (auto& d : done) sink_(d.first, std::move(d.second));
    prune();
  }

  // Executa comandos ate o limite do quadro. Devolve quantos rodaram.
  std::size_t runFrame() {
    const double start = opt_.nowMs();
    std::size_t executed = 0;
    running_ = true;
    struct Done { Executor* e; ~Done() { e->running_ = false; e->prune(); } } done{this};
    bool progress = true;
    while (progress && executed < opt_.maxPerFrame) {
      progress = false;
      for (auto it = origins_.begin(); it != origins_.end() && executed < opt_.maxPerFrame; ++it) {
        Origin& o = it->second;
        if (o.pending || o.q.empty()) continue;
        Request rq = std::move(o.q.front());
        o.q.pop_front();
        --queued_;
        Result res = reg_.execute(rq.line, rq.maxPerm);
        if (opt_.onRun) opt_.onRun(rq, res);
        ++executed;
        progress = true;
        if (res.ok && (res.deferFrames > 0 || !res.deferKey.empty())) {
          Pending p;
          p.framed = res.deferFrames > 0;
          p.remaining = res.deferFrames;
          p.key = res.deferKey;
          p.req = std::move(rq);
          p.res = std::move(res);
          p.res.deferFrames = 0;
          o.pending = std::move(p);
        } else {
          sink_(rq, std::move(res));
        }
        if (opt_.nowMs() - start >= opt_.budgetMs) return executed;
      }
    }
    return executed;
  }

  // Conclui as pendencias com a chave dada, respondendo `r`. true se havia alguma.
  bool resolveKey(const std::string& key, const Result& r) {
    std::vector<Request> reqs;
    for (auto& kv : origins_) {
      Origin& o = kv.second;
      if (o.pending && !o.pending->key.empty() && o.pending->key == key) {
        reqs.push_back(std::move(o.pending->req));
        o.pending.reset();
      }
    }
    for (Request& rq : reqs) {
      Result copy = r;
      sink_(rq, std::move(copy));
    }
    prune();
    return !reqs.empty();
  }

  // Cliente foi embora: nada mais e entregue a ele.
  void dropOrigin(std::uint64_t origin) {
    const auto it = origins_.find(origin);
    if (it == origins_.end()) return;
    queued_ -= it->second.q.size();
    origins_.erase(it);
  }

  [[nodiscard]] bool busy() const { return !origins_.empty(); }
  [[nodiscard]] std::size_t queued() const { return queued_; }
  // true se existe pendencia (comando adiado) com essa chave.
  [[nodiscard]] bool hasKey(const std::string& key) const {
    for (const auto& kv : origins_)
      if (kv.second.pending && kv.second.pending->key == key) return true;
    return false;
  }

 private:
  struct Pending {
    Request req;
    Result res;
    std::uint32_t remaining = 0;
    bool framed = false;
    std::string key;
  };
  struct Origin {
    std::deque<Request> q;
    std::optional<Pending> pending;
  };

  void prune() {
    if (running_) return;   // resolveKey chamado por um comando durante runFrame: nao apagar origens em uso
    for (auto it = origins_.begin(); it != origins_.end();) {
      if (it->second.q.empty() && !it->second.pending) it = origins_.erase(it);
      else ++it;
    }
  }

  const console_cmd::Registry& reg_;
  Sink sink_;
  Options opt_;
  std::map<std::uint64_t, Origin> origins_;
  std::size_t queued_ = 0;
  bool running_ = false;
};

}  // namespace editor::console_exec
