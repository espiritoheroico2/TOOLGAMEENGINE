// Animacao por keyframe de propriedades (Onda 6a). Logica pura: sem ECS, sem GPU, sem alocacao ao amostrar.
// Uma pose e um vetor de float indexado pela tabela de propriedades do grafo; NaN = "propriedade nao animada".
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace tool::anim {

enum class Interp : unsigned char { Step, Linear, Smooth };

// A interpolacao vale para o trecho que COMECA nesta chave.
struct Key { float t = 0, v = 0; Interp interp = Interp::Linear; };
// prop = indice na tabela Graph::props (nomes tipo "pos.x", "rot.y", "scale.z" ou floats nomeados).
struct Track { int prop = 0; std::vector<Key> keys; };   // keys em ordem crescente de t

struct Clip {
  std::string name;
  float length = 0;
  bool loop = false;
  std::vector<Track> tracks;

  void updateLength() {
    length = 0;
    for (auto& tr : tracks) if (!tr.keys.empty()) length = std::max(length, tr.keys.back().t);
  }

  // Escreve so as propriedades que o clipe anima; o resto de `pose` fica intocado (para mistura depois).
  void sample(float t, std::vector<float>& pose) const {
    if (loop && length > 0) { t = std::fmod(t, length); if (t < 0) t += length; }
    else t = std::clamp(t, 0.0f, length);
    for (const Track& tr : tracks) {
      if (tr.keys.empty() || tr.prop < 0 || tr.prop >= static_cast<int>(pose.size())) continue;
      const auto& k = tr.keys;
      float v;
      if (t <= k.front().t) v = k.front().v;
      else if (t >= k.back().t) v = k.back().v;
      else {
        size_t i = 0;
        while (k[i + 1].t <= t) ++i;                 // chaves por trilha sao poucas: varredura linear basta
        const Key &a = k[i], &b = k[i + 1];
        float u = (t - a.t) / (b.t - a.t);           // b.t > t >= a.t, nunca divide por zero
        if (a.interp == Interp::Step) u = 0;
        else if (a.interp == Interp::Smooth) u = u * u * (3 - 2 * u);
        v = a.v + (b.v - a.v) * u;
      }
      pose[static_cast<size_t>(tr.prop)] = v;
    }
  }
};

}  // namespace tool::anim
