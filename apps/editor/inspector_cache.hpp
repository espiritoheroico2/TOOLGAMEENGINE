#pragma once

// Q-210: o Inspector so e refeito quando a assinatura muda (entidade selecionada + epocas dos componentes + estado de UI)
// ou quando um evento mexeu nele. Antes: contexto + controles refeitos todo quadro, e o proprio contexto subia a epoca dos
// componentes (get mutavel) e invalidava os caches da cena. IntervalGate: o stat do script, no maximo a cada `interval`.
#include <cstdint>
#include <unordered_map>

namespace editor::inspector_cache {

// Assinatura incremental (FNV-1a sobre palavras de 64 bits).
class Sig {
 public:
  Sig& add(std::uint64_t v) {
    h_ ^= v;
    h_ *= 1099511628211ull;
    return *this;
  }
  [[nodiscard]] std::uint64_t value() const { return h_; }

 private:
  std::uint64_t h_ = 1469598103934665603ull;
};

class RebuildGate {
 public:
  // force: evento do Inspector (clique, tecla, arraste) ou tela mudou por dentro: refaz mesmo com a mesma assinatura.
  [[nodiscard]] bool needsRebuild(std::uint64_t sig, bool force) const { return force || !valid_ || sig != sig_; }
  void built(std::uint64_t sig) { sig_ = sig; valid_ = true; }
  void invalidate() { valid_ = false; }

 private:
  std::uint64_t sig_ = 0;
  bool valid_ = false;
};

class IntervalGate {
 public:
  // true na primeira vez da chave e depois so quando passou `interval` desde a ultima vez que devolveu true.
  bool due(std::uint64_t key, double nowSec, double interval) {
    auto [it, fresh] = last_.try_emplace(key, nowSec);
    if (fresh) return true;
    if (nowSec - it->second < interval) return false;
    it->second = nowSec;
    return true;
  }
  void forget(std::uint64_t key) { last_.erase(key); }

 private:
  std::unordered_map<std::uint64_t, double> last_;
};

}  // namespace editor::inspector_cache
