#pragma once

// UI retida no caminho GPU (Q-221): guarda os vertices/indices/desenhos ja gerados de um pacote da SpriteUI, chaveados por
// um hash de TUDO que influencia a saida (pacote, escala, tamanho do alvo, texturas resolvidas). Pacote igual -> copia
// a faixa pronta em vez de refazer hypot/cor/quad por item. Sem estado de GPU: testavel na CPU.
//
// Corretude: scroll, hover, animacao e recorte mudam instancias/recortes do pacote, entao mudam o hash e dao erro de cache.
// Colisao de 64 bits e rara; o pior caso e um painel ficar uma vez com a faixa errada (nunca crash).
// Medicao esperada: o hash custa ~1 multiplicacao por 8 bytes; a geracao custa ~100 flops + 4 vertices de 56 B por item,
// entao o hash e bem mais barato, mas nao e de graca (tela em movimento so paga o hash, nao a copia: ver shouldStore).
#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/SpriteInstanceGPU.hpp"
#include "SpriteUi/Rendering/UIPrimitiveGPU.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace editor::sui {

// FNV-1a por palavras de 64 bits (mesma regra do cache SDL).
inline std::uint64_t hashMix(std::uint64_t h, const void* data, std::size_t bytes) {
  const auto* p = static_cast<const unsigned char*>(data);
  std::size_t i = 0;
  for (; i + 8 <= bytes; i += 8) {
    std::uint64_t word = 0;
    std::memcpy(&word, p + i, 8);
    h = (h ^ word) * 1099511628211ull;
  }
  for (; i < bytes; ++i) h = (h ^ p[i]) * 1099511628211ull;
  return h;
}
inline std::uint64_t hashMixU64(std::uint64_t h, std::uint64_t v) { return (h ^ v) * 1099511628211ull; }

// Hash do conteudo do pacote (instancias, lotes e recortes) com uma semente.
inline std::uint64_t hashFramePacket(const ToolEngine::SpriteUi::Rendering::FramePacket& packet, std::uint64_t seed) {
  std::uint64_t h = 1469598103934665603ull ^ seed;
  h = hashMix(h, packet.instances.data(), packet.instances.size() * sizeof(ToolEngine::SpriteUi::Rendering::SpriteInstanceGPU));
  h = hashMix(h, packet.batches.data(), packet.batches.size() * sizeof(ToolEngine::SpriteUi::Rendering::DrawBatch));
  h = hashMix(h, packet.clipRects.data(), packet.clipRects.size() * sizeof(ToolEngine::SpriteUi::Rendering::ClipRectGPU));
  return h;
}

// Hash do pacote Uber-SDF (uberPrimitives, clipVolumes e batches) com semente de escala/alvo/texturas.
inline std::uint64_t hashUberPacket(const ToolEngine::SpriteUi::Rendering::FramePacket& packet, std::uint64_t seed) {
  std::uint64_t h = 1469598103934665603ull ^ seed;
  h = hashMix(h, packet.uberPrimitives.data(),
              packet.uberPrimitives.size() * sizeof(ToolEngine::SpriteUi::Rendering::UIPrimitiveGPU));
  h = hashMix(h, packet.clipVolumes.data(),
              packet.clipVolumes.size() * sizeof(ToolEngine::SpriteUi::Rendering::ClipVolumeGPU));
  h = hashMix(h, packet.batches.data(), packet.batches.size() * sizeof(ToolEngine::SpriteUi::Rendering::DrawBatch));
  return h;
}

struct UberDraw {
  std::uint32_t firstPrim = 0;   // relativo ao inicio de `prims` na entrada
  std::uint32_t primCount = 0;
  std::uint64_t texPacked = 0;   // (index << 32) | generation
  bool linear = true;
};

struct UberEntry {
  std::vector<ToolEngine::SpriteUi::Rendering::UIPrimitiveGPU> prims;
  std::vector<ToolEngine::SpriteUi::Rendering::ClipVolumeGPU> clips;   // sem o slot 0 neutro
  std::vector<UberDraw> draws;
  bool hasBackdropBlur = false;
  std::uint64_t lastFrame = 0;
};

// V = vertice, D = registro de desenho (campo `first` em indices, relativo ao inicio da faixa guardada).
template <class V, class D>
class RetainedUiCache {
 public:
  struct Entry {
    std::vector<V> verts;
    std::vector<std::uint32_t> idx;   // relativos ao primeiro vertice da faixa
    std::vector<D> draws;             // `first` relativo ao primeiro indice da faixa
    std::uint64_t lastFrame = 0;
  };

  static constexpr std::size_t kMaxEntries = 96;
  static constexpr std::uint64_t kIdleFrames = 240;   // entrada sem uso por tantos quadros sai

  void setEnabled(bool on) { enabled_ = on; if (!on) clear(); }
  [[nodiscard]] bool enabled() const { return enabled_; }

  // Chamar no inicio de cada quadro.
  void beginFrame() {
    ++frame_;
    prev_.swap(cur_);
    cur_.clear();
    if (frame_ % 128 == 0) {
      for (auto it = entries_.begin(); it != entries_.end();) {
        if (frame_ - it->second.lastFrame > kIdleFrames) it = entries_.erase(it);
        else ++it;
      }
      for (auto it = uberEntries_.begin(); it != uberEntries_.end();) {
        if (frame_ - it->second.lastFrame > kIdleFrames) it = uberEntries_.erase(it);
        else ++it;
      }
    }
  }

  // Acerto: devolve a faixa pronta. Erro: nullptr. Conta os dois.
  const Entry* find(std::uint64_t h) {
    if (!enabled_) return nullptr;
    cur_.insert(h);
    const auto it = entries_.find(h);
    if (it == entries_.end()) { ++misses_; return nullptr; }
    it->second.lastFrame = frame_;
    ++hits_;
    return &it->second;
  }

  const UberEntry* findUber(std::uint64_t h) {
    if (!enabled_) return nullptr;
    cur_.insert(h);
    const auto it = uberEntries_.find(h);
    if (it == uberEntries_.end()) { ++misses_; return nullptr; }
    it->second.lastFrame = frame_;
    ++hits_;
    return &it->second;
  }

  // So vale guardar conteudo que ja apareceu no quadro anterior: tela animando nunca paga a copia.
  [[nodiscard]] bool shouldStore(std::uint64_t h) const { return enabled_ && prev_.count(h) != 0; }

  void store(std::uint64_t h, Entry&& e) {
    if (!enabled_) return;
    if (entries_.size() >= kMaxEntries) entries_.clear();   // limite simples: refaz sob demanda
    e.lastFrame = frame_;
    entries_[h] = std::move(e);
  }

  void storeUber(std::uint64_t h, UberEntry&& e) {
    if (!enabled_) return;
    if (uberEntries_.size() >= kMaxEntries && uberEntries_.count(h) == 0) {
      auto lru = uberEntries_.begin();
      for (auto it = uberEntries_.begin(); it != uberEntries_.end(); ++it) {
        if (it->second.lastFrame < lru->second.lastFrame) lru = it;
      }
      if (lru != uberEntries_.end()) uberEntries_.erase(lru);
    }
    e.lastFrame = frame_;
    uberEntries_[h] = std::move(e);
  }

  void clear() { entries_.clear(); uberEntries_.clear(); prev_.clear(); cur_.clear(); }

  [[nodiscard]] std::uint64_t hits() const { return hits_; }
  [[nodiscard]] std::uint64_t misses() const { return misses_; }
  [[nodiscard]] std::size_t size() const { return entries_.size(); }
  [[nodiscard]] std::size_t uberSize() const { return uberEntries_.size(); }

 private:
  bool enabled_ = true;
  std::uint64_t frame_ = 0, hits_ = 0, misses_ = 0;
  std::unordered_map<std::uint64_t, Entry> entries_;
  std::unordered_map<std::uint64_t, UberEntry> uberEntries_;
  std::unordered_set<std::uint64_t> prev_, cur_;
};

}  // namespace editor::sui
