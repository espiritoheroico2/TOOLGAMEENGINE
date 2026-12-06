#pragma once

// Cache por hash de 64 bits com duas geracoes. Ao encher, a geracao atual vira a antiga e a antiga e descartada; o que for usado
// de novo volta para a atual. Assim o que esta em uso nunca cai junto com o que sobrou: esvaziar tudo de uma vez obriga a UI a
// medir todos os textos em um quadro so (pico de varios ms).
//
// O hash so indexa: quem usa confere o conteudo em `same` (uma colisao vira falha de cache).
// Limite: ate 2 * maxPerGeneration entradas. Ponteiros e referencias valem ate a proxima chamada.
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <utility>

namespace editor::sui {

template <class Entry>
class GenerationCache {
 public:
  explicit GenerationCache(std::size_t maxPerGeneration) : max_(maxPerGeneration) {}

  // Entrada com este hash e aprovada por same(entry), ou nullptr.
  template <class Same>
  Entry* find(std::uint64_t h, Same&& same) {
    if (auto it = cur_.find(h); it != cur_.end() && same(it->second)) return &it->second;
    if (auto it = old_.find(h); it != old_.end() && same(it->second)) {
      Entry kept = std::move(it->second);   // tira da antiga antes: insert pode descartar a geracao
      old_.erase(it);
      return &insert(h, std::move(kept));
    }
    return nullptr;
  }

  Entry& insert(std::uint64_t h, Entry e) {
    if (cur_.size() >= max_) {
      old_.swap(cur_);
      cur_.clear();
      ++evictions_;
    }
    return cur_.insert_or_assign(h, std::move(e)).first->second;
  }

  void clear() { cur_.clear(); old_.clear(); }
  [[nodiscard]] std::size_t size() const { return cur_.size() + old_.size(); }
  [[nodiscard]] std::uint64_t evictions() const { return evictions_; }   // geracoes descartadas
  void resetEvictions() { evictions_ = 0; }

 private:
  std::size_t max_;
  std::unordered_map<std::uint64_t, Entry> cur_, old_;
  std::uint64_t evictions_ = 0;
};

}  // namespace editor::sui
