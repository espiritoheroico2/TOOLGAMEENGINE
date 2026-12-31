// Normal geometrica de cada triangulo que esta na cena de ray tracing por hardware.
// O RayQuery devolve so o numero do triangulo; o shader (lightprism/Rt/TriangleNormal.hlsli) le a normal desta tabela.
// Uma malha entra uma vez, com a BLAS dela como chave: 4 bytes por triangulo, igual para objetos do Entity Manager e soltos.
#pragma once
#include "tool/math/math.hpp"
#include "tool/core/types.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace tool::render {

class RtTriangleNormals {
public:
  static constexpr u32 kNoOffset = 0xFFFFFFFFu;     // instancia sem normais: o shader usa a direcao do raio
  static constexpr u32 kDegenerate = 0x80008000u;   // triangulo sem area: nenhum snorm16 valido usa -32768

  // Normal de cross(b - a, c - a) em octaedro, snorm16 x 2 (x nos 16 bits baixos).
  static u32 pack(Vec3 a, Vec3 b, Vec3 c) {
    const Vec3 n = cross(b - a, c - a);
    const f32 sum = std::abs(n.x) + std::abs(n.y) + std::abs(n.z);
    if (!(sum > 0.f) || !std::isfinite(sum)) return kDegenerate;
    f32 x = n.x / sum, y = n.y / sum;
    if (n.z < 0.f) {
      const f32 ox = x;
      x = (1.f - std::abs(y)) * (ox >= 0.f ? 1.f : -1.f);
      y = (1.f - std::abs(ox)) * (y >= 0.f ? 1.f : -1.f);
    }
    return snorm16(x) | (snorm16(y) << 16u);
  }

  // Espelho de RtUnpackTriangleNormal (TriangleNormal.hlsli), para os testes.
  static Vec3 unpack(u32 p) {
    const f32 x = static_cast<f32>(static_cast<std::int16_t>(p & 0xFFFFu)) / 32767.f;
    const f32 y = static_cast<f32>(static_cast<std::int16_t>(p >> 16u)) / 32767.f;
    Vec3 n{x, y, 1.f - std::abs(x) - std::abs(y)};
    if (n.z < 0.f) {
      n.x = (1.f - std::abs(y)) * (x >= 0.f ? 1.f : -1.f);
      n.y = (1.f - std::abs(x)) * (y >= 0.f ? 1.f : -1.f);
    }
    return normalize(n);
  }

  // Acrescenta a normal de cada triangulo, na ordem dos indices (a mesma do PrimitiveIndex da BLAS).
  static void append(std::vector<u32>& out, std::span<const Vec3> pos, std::span<const u32> idx) {
    out.reserve(out.size() + idx.size() / 3u);
    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
      const u32 a = idx[i], b = idx[i + 1], c = idx[i + 2];
      const bool valid = a < pos.size() && b < pos.size() && c < pos.size();
      out.push_back(valid ? pack(pos[a], pos[b], pos[c]) : kDegenerate);
    }
  }

  // Posicao da malha na tabela; `fill(vector&)` so roda na primeira vez que a chave aparece.
  template <class Fill>
  u32 offsetOf(u64 key, Fill&& fill) {
    if (const auto it = offsets_.find(key); it != offsets_.end()) return it->second;
    const size_t first = data_.size();
    fill(data_);
    const u32 off = data_.size() > first ? static_cast<u32>(first) : kNoOffset;
    offsets_.emplace(key, off);
    return off;
  }

  // Malhas trocadas deixam sobras: passou do dobro do tamanho medido no ultimo preenchimento completo, vale refazer.
  bool wantsReset() const { return data_.size() > 2u * base_ + kSlackTris; }
  void reset() { data_.clear(); offsets_.clear(); base_ = uploaded_ = 0; }
  // Fim de um preenchimento: o primeiro depois de reset() vira a medida de referencia.
  void settle() { if (base_ == 0) base_ = data_.size(); }

  std::span<const u32> data() const { return data_; }
  size_t firstDirty() const { return uploaded_; }
  void markUploaded() { uploaded_ = data_.size(); }

private:
  static constexpr size_t kSlackTris = 1u << 20;   // 4 MiB de folga antes de pensar em refazer
  static u32 snorm16(f32 v) {
    return static_cast<u32>(static_cast<u16>(static_cast<std::int16_t>(std::lround(std::clamp(v, -1.f, 1.f) * 32767.f))));
  }

  std::vector<u32> data_;
  std::unordered_map<u64, u32> offsets_;
  size_t base_ = 0, uploaded_ = 0;
};

} // namespace tool::render
