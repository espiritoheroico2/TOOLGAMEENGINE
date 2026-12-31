#pragma once
// Nivel de detalhe de um objeto pela distancia da camera (processo 124). So dados e contas: cada parte da engine
// pergunta o nivel e decide sozinha o que fazer. Sem o componente, nada muda.
#include <algorithm>
#include <cstdint>

namespace tool::scene {

enum class DetailLevel : std::uint8_t { Near, Medium, Far };

struct DetailLevelComp {
  bool enabled = true;
  float mediumDistance = 25.f;   // m: daqui em diante e Medium
  float farDistance = 60.f;      // m: daqui em diante e Far
  int scriptMedium = 2;          // script roda a cada N quadros, com o tempo somado
  int scriptFar = 6;
  bool soundFar = false;         // o que continua ligado no nivel Far
  bool shadowFar = false;
  bool rayTracingFar = false;
  bool onlyFar = false;          // este objeto e a malha simples do pai: so aparece com ele em Far, no lugar das outras
};

inline constexpr int kMaxScriptEvery = 60;

// Para voltar a um nivel mais perto e preciso passar 10% do limite: na divisa ele nao fica trocando.
inline DetailLevel detailLevelFor(const DetailLevelComp& c, float distance, DetailLevel now) noexcept {
  if (!c.enabled || !(distance >= 0.f)) return DetailLevel::Near;
  const float farFrom = std::max(c.farDistance, c.mediumDistance);
  const float keepFar = now == DetailLevel::Far ? 0.9f : 1.f;
  const float keepMedium = now != DetailLevel::Near ? 0.9f : 1.f;
  if (distance >= farFrom * keepFar) return DetailLevel::Far;
  return distance >= c.mediumDistance * keepMedium ? DetailLevel::Medium : DetailLevel::Near;
}

inline int scriptEvery(const DetailLevelComp& c, DetailLevel level) noexcept {
  const int n = level == DetailLevel::Far ? c.scriptFar : level == DetailLevel::Medium ? c.scriptMedium : 1;
  return std::clamp(n, 1, kMaxScriptEvery);
}

// Vez deste objeto? O indice reparte a horda entre os quadros: sem ele todos rodariam no mesmo.
inline bool scriptTurn(std::uint64_t frame, std::uint32_t index, int every) noexcept {
  return every <= 1 || (frame + index) % static_cast<std::uint64_t>(every) == 0;
}

}  // namespace tool::scene
