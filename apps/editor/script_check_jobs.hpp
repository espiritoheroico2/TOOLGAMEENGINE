// Conferencia de scripts em segundo plano, para os arquivos que chegam pelo MCP: o compilador leva segundos e a
// thread principal nao pode esperar por ele. Uma tarefa por alteracao; quem chama recolhe as prontas em poll().
#pragma once
#include "script_check.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <future>
#include <string>
#include <utility>
#include <vector>

namespace editor {

struct ScriptCheckJob {
  std::uint64_t origin = 0;   // conexao que espera a resposta
  std::int64_t reqId = 0;
  bool respond = false;       // false: ninguem espera (cliente saiu, ou so recarrega o Play)
  std::string execKey;        // pedido por comando (script.check): a resposta sai pelo executor com esta chave
  std::string path;           // relativo ao projeto
  std::string summary;        // texto da resposta
  std::string dataJson;       // dados da resposta, sem os problemas do script
  std::vector<ScriptIssue> issues;   // preenchido ao terminar
};

class ScriptCheckJobs {
 public:
  void start(ScriptCheckJob job, std::string source) {
    std::string path = job.path;
    running_.push_back({std::move(job), std::async(std::launch::async, [src = std::move(source), path = std::move(path)] {
                          return checkScriptSource(src, path);
                        })});
  }

  // Devolve as que terminaram, na ordem em que comecaram.
  std::vector<ScriptCheckJob> poll() {
    std::vector<ScriptCheckJob> done;
    for (auto it = running_.begin(); it != running_.end();) {
      if (it->result.wait_for(std::chrono::seconds(0)) != std::future_status::ready) { ++it; continue; }
      it->job.issues = it->result.get();
      done.push_back(std::move(it->job));
      it = running_.erase(it);
    }
    return done;
  }

  // O cliente foi embora: a conferencia continua, a resposta nao.
  void dropOrigin(std::uint64_t origin) {
    for (Running& r : running_) if (r.job.origin == origin) r.job.respond = false;
  }

  // Ha uma alteracao mais nova do mesmo arquivo ainda em conferencia?
  [[nodiscard]] bool pending(const std::string& path) const {
    return std::any_of(running_.begin(), running_.end(), [&](const Running& r) { return r.job.path == path; });
  }
  [[nodiscard]] bool busy() const { return !running_.empty(); }

 private:
  struct Running { ScriptCheckJob job; std::future<std::vector<ScriptIssue>> result; };
  std::vector<Running> running_;
};

}  // namespace editor
