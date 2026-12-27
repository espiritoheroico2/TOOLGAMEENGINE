// ToolEngine Editor - bake CPU de Shader Nodes para texturas de material (albedo+opacidade e normal).
// Usado por Editor::materialFor quando MaterialAsset::shaderGraph esta preenchido: assim o grafo funciona em todos os
// backends (CPU, Vulkan, D3D12, OpenGL, RT e GI) sem compilar pipeline por grafo.
// Limites documentados:
//   - Time = 0 no bake (animacoes por pixel ficam para o pipeline GPU);
//   - tool::Material so possui albedoMap e normalMap, entao rugosidade, metalico e emissao entram como media escalar.
#pragma once

#include "shader_graph.hpp"
#include "tool/core/parallel.hpp"
#include "tool/render/texture.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace editor::shader_bake {

using TextureSamplerFn = std::function<shader_graph::V4(const std::string& path, float u, float v)>;
using TextureLookupFn = std::function<const tool::Texture*(const std::string& path)>;

struct BakedMaterial {
  tool::Texture albedoOpacity;   // RGBA8: RGB = albedo, A = opacidade
  tool::Texture normal;          // RGBA8: normal em espaco tangente empacotada (n*0.5+0.5), valida se hasNormal
  bool hasNormal = false;
  float avgRoughness = shader_graph::kDefRoughness;
  float avgMetallic = shader_graph::kDefMetallic;
  tool::Vec3 avgEmissive{shader_graph::kDefEmissive[0], shader_graph::kDefEmissive[1], shader_graph::kDefEmissive[2]};
  float avgOpacity = shader_graph::kDefOpacity;
};

namespace detail {
inline tool::u8 toByte(float v) {
  const float c = std::isfinite(v) ? std::clamp(v, 0.f, 1.f) : 0.f;
  return static_cast<tool::u8>(c * 255.f + 0.5f);
}
}  // namespace detail

// Assa o grafo em grade res x res na CPU (Time = 0, TBN identidade). Retorna false se o grafo for invalido.
inline bool bakeGraph(const shader_graph::Graph& g, int res, const TextureSamplerFn& sampler, BakedMaterial& out) {
  res = std::clamp(res, 1, 2048);
  const shader_graph::Plan plan = shader_graph::makePlan(g);
  if (!plan.ok) return false;

  const int outId = g.outputId();
  const bool hasNormal = outId >= 0 && g.nodes[static_cast<std::size_t>(outId)].in[shader_graph::kOutNormal] >= 0;

  out.albedoOpacity = tool::Texture{};
  out.albedoOpacity.w = static_cast<tool::u32>(res);
  out.albedoOpacity.h = static_cast<tool::u32>(res);
  out.albedoOpacity.rgba.resize(static_cast<std::size_t>(res) * static_cast<std::size_t>(res) * 4u);

  out.hasNormal = hasNormal;
  out.normal = tool::Texture{};
  if (hasNormal) {
    out.normal.w = static_cast<tool::u32>(res);
    out.normal.h = static_cast<tool::u32>(res);
    out.normal.rgba.resize(static_cast<std::size_t>(res) * static_cast<std::size_t>(res) * 4u);
  }

  // Acumulador por linha evita contencao entre threads durante o parallelFor.
  struct RowAcc {
    double r = 0.0, m = 0.0, op = 0.0, ex = 0.0, ey = 0.0, ez = 0.0;
  };
  std::vector<RowAcc> rowAcc(static_cast<std::size_t>(res));

  const float invRes = 1.f / static_cast<float>(res);
  tool::parallelFor(static_cast<std::size_t>(res), 8, [&](std::size_t yb, std::size_t ye) {
    shader_graph::Context cx;
    cx.time = 0.f;
    cx.sample = sampler;
    for (std::size_t y = yb; y < ye; ++y) {
      cx.v = (static_cast<float>(y) + 0.5f) * invRes;
      RowAcc acc{};
      for (int x = 0; x < res; ++x) {
        cx.u = (static_cast<float>(x) + 0.5f) * invRes;
        const shader_graph::Result r = shader_graph::evaluate(g, plan, cx);
        const std::size_t idx = (y * static_cast<std::size_t>(res) + static_cast<std::size_t>(x)) * 4u;
        out.albedoOpacity.rgba[idx + 0u] = detail::toByte(r.albedo[0]);
        out.albedoOpacity.rgba[idx + 1u] = detail::toByte(r.albedo[1]);
        out.albedoOpacity.rgba[idx + 2u] = detail::toByte(r.albedo[2]);
        out.albedoOpacity.rgba[idx + 3u] = detail::toByte(r.opacity);

        if (hasNormal) {
          out.normal.rgba[idx + 0u] = detail::toByte(r.normal[0] * 0.5f + 0.5f);
          out.normal.rgba[idx + 1u] = detail::toByte(r.normal[1] * 0.5f + 0.5f);
          out.normal.rgba[idx + 2u] = detail::toByte(r.normal[2] * 0.5f + 0.5f);
          out.normal.rgba[idx + 3u] = 255u;
        }

        if (std::isfinite(r.roughness)) acc.r += std::clamp(r.roughness, 0.f, 1.f);
        if (std::isfinite(r.metallic)) acc.m += std::clamp(r.metallic, 0.f, 1.f);
        if (std::isfinite(r.opacity)) acc.op += std::clamp(r.opacity, 0.f, 1.f);
        if (std::isfinite(r.emissive[0])) acc.ex += std::max(0.f, r.emissive[0]);
        if (std::isfinite(r.emissive[1])) acc.ey += std::max(0.f, r.emissive[1]);
        if (std::isfinite(r.emissive[2])) acc.ez += std::max(0.f, r.emissive[2]);
      }
      rowAcc[y] = acc;
    }
  });

  double sumR = 0.0, sumM = 0.0, sumOp = 0.0, sumEx = 0.0, sumEy = 0.0, sumEz = 0.0;
  for (const RowAcc& a : rowAcc) {
    sumR += a.r;
    sumM += a.m;
    sumOp += a.op;
    sumEx += a.ex;
    sumEy += a.ey;
    sumEz += a.ez;
  }
  const double n = static_cast<double>(res) * static_cast<double>(res);
  out.avgRoughness = std::clamp(static_cast<float>(sumR / n), 0.f, 1.f);
  out.avgMetallic = std::clamp(static_cast<float>(sumM / n), 0.f, 1.f);
  out.avgOpacity = std::clamp(static_cast<float>(sumOp / n), 0.f, 1.f);
  out.avgEmissive = {
      std::max(0.f, static_cast<float>(sumEx / n)),
      std::max(0.f, static_cast<float>(sumEy / n)),
      std::max(0.f, static_cast<float>(sumEz / n)),
  };
  return true;
}

// Pre-carrega texturas do grafo na thread principal antes do parallelFor: AssetLib nao e thread-safe.
inline bool bakeGraphPreloaded(const shader_graph::Graph& g, int res, const TextureLookupFn& lookup, BakedMaterial& out) {
  std::unordered_map<std::string, const tool::Texture*> texTable;
  if (lookup) {
    const shader_graph::Plan plan = shader_graph::makePlan(g);
    if (!plan.ok) return false;
    for (const shader_graph::TexSlot& slot : shader_graph::textureSlots(g, plan.order)) {
      if (!slot.path.empty() && texTable.find(slot.path) == texTable.end()) {
        texTable.emplace(slot.path, lookup(slot.path));
      }
    }
  }
  TextureSamplerFn safeSampler;
  if (!texTable.empty()) {
    // Tabela imutavel: std::unordered_map::find concorrente e seguro sem escrita.
    safeSampler = [&texTable](const std::string& path, float u, float v) -> shader_graph::V4 {
      const auto it = texTable.find(path);
      if (it == texTable.end() || !it->second || !it->second->valid()) return {1.f, 1.f, 1.f, 1.f};
      tool::u8 px[4]{255, 255, 255, 255};
      it->second->texel(u, v, px);
      return {px[0] / 255.f, px[1] / 255.f, px[2] / 255.f, px[3] / 255.f};
    };
  }
  return bakeGraph(g, res, safeSampler, out);
}

// Cache de materiais assados: chave = caminho absoluto + resolucao (evita rebake em loop quando dois materiais diferem em res).
// Confere last_write_time no maximo 1x/s e libera as texturas antigas na GPU antes de regenerar.
class BakeCache {
 public:
  using ForgetFn = std::function<void(tool::u64 texId)>;

  const BakedMaterial* get(const std::string& absPath, int res, double nowSeconds,
                           const TextureLookupFn& lookup, const ForgetFn& onForget = {}) {
    if (absPath.empty()) return nullptr;
    res = std::clamp(res, 16, 2048);
    const std::string key = absPath + "#" + std::to_string(res);
    Entry& e = map_[key];
    e.absPath = absPath;
    e.res = res;
    if (!e.checked || e.failed || (nowSeconds - e.checkedAt) >= 1.0) {
      std::error_code ec;
      const auto mt = std::filesystem::last_write_time(absPath, ec);
      std::error_code fec;
      const std::uintmax_t fsz = ec ? 0u : std::filesystem::file_size(absPath, fec);
      e.checkedAt = nowSeconds;
      if (ec || fec) {
        forgetEntry(e, onForget);
        e.ready = false;
        e.failed = true;
        e.checked = true;
        return nullptr;
      }
      if (!e.checked || e.failed || mt != e.mtime || fsz != e.fileSize) {
        e.mtime = mt;
        e.fileSize = fsz;
        e.ready = false;
        e.failed = false;
      }
      e.checked = true;
    }
    if (e.failed) return nullptr;
    if (e.ready) return &e.baked;

    std::ifstream f(absPath, std::ios::binary);
    if (!f) {
      e.failed = true;
      forgetEntry(e, onForget);
      return nullptr;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    auto json = tool::Json::parse(ss.str());
    if (!json || !json->isObject()) {
      e.failed = true;
      forgetEntry(e, onForget);
      return nullptr;
    }
    const shader_graph::Graph g = shader_graph::fromJson(*json);
    BakedMaterial fresh;
    if (!bakeGraphPreloaded(g, res, lookup, fresh)) {
      e.failed = true;
      forgetEntry(e, onForget);
      return nullptr;
    }

    forgetEntry(e, onForget);
    // IDs altos reservados para texturas assadas, sem colidir com AssetLib.
    fresh.albedoOpacity.id = nextTexId_++;
    if (fresh.hasNormal) fresh.normal.id = nextTexId_++;
    e.baked = std::move(fresh);
    e.ready = true;
    ++serial_;
    return &e.baked;
  }

  void invalidate(const std::string& absPath, const ForgetFn& onForget = {}) {
    if (absPath.empty()) return;
    bool any = false;
    for (auto& [k, e] : map_) {
      if (e.absPath != absPath) continue;
      forgetEntry(e, onForget);
      e.ready = false;
      e.checked = false;
      e.failed = false;
      any = true;
    }
    if (any) ++serial_;
  }

  void clear(const ForgetFn& onForget = {}) {
    for (auto& [k, e] : map_) forgetEntry(e, onForget);
    map_.clear();
    ++serial_;
  }

  std::uint64_t serial() const { return serial_; }

 private:
  struct Entry {
    std::string absPath;
    std::filesystem::file_time_type mtime{};
    std::uintmax_t fileSize = 0;
    double checkedAt = 0.0;
    int res = 512;
    bool checked = false, ready = false, failed = false;
    BakedMaterial baked;
  };

  static void forgetEntry(Entry& e, const ForgetFn& onForget) {
    if (onForget) {
      if (e.baked.albedoOpacity.id != 0) onForget(e.baked.albedoOpacity.id);
      if (e.baked.normal.id != 0) onForget(e.baked.normal.id);
    }
    e.baked.albedoOpacity.id = 0;
    e.baked.normal.id = 0;
  }

  std::unordered_map<std::string, Entry> map_;
  tool::u64 nextTexId_ = 0x7000000000000001ull;
  std::uint64_t serial_ = 1;
};

}  // namespace editor::shader_bake
