#pragma once
// Amostradores do RHI para o Diligent e a descricao de cada recurso para o MemoryLedger.
#include "Buffer.h"
#include "GraphicsAccessories.hpp"
#include "Sampler.h"
#include "Texture.h"
#include "tool/rhi/rhi.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace tool::rhi {

inline Diligent::SamplerDesc toDlSamplerDesc(const SamplerDesc& d) {
  Diligent::SamplerDesc sd;
  switch (d.filter) {
  case FilterMode::Nearest:
    sd.MinFilter = Diligent::FILTER_TYPE_POINT; sd.MagFilter = Diligent::FILTER_TYPE_POINT; sd.MipFilter = Diligent::FILTER_TYPE_POINT; break;
  case FilterMode::Bilinear:
    sd.MinFilter = Diligent::FILTER_TYPE_LINEAR; sd.MagFilter = Diligent::FILTER_TYPE_LINEAR; sd.MipFilter = Diligent::FILTER_TYPE_POINT; break;
  case FilterMode::Trilinear:
    sd.MinFilter = Diligent::FILTER_TYPE_LINEAR; sd.MagFilter = Diligent::FILTER_TYPE_LINEAR; sd.MipFilter = Diligent::FILTER_TYPE_LINEAR; break;
  case FilterMode::Anisotropic:
    sd.MinFilter = Diligent::FILTER_TYPE_ANISOTROPIC; sd.MagFilter = Diligent::FILTER_TYPE_ANISOTROPIC; sd.MipFilter = Diligent::FILTER_TYPE_ANISOTROPIC;
    sd.MaxAnisotropy = std::clamp<Diligent::Uint32>(d.maxAnisotropy, 1u, 16u);
    break;
  }
  sd.AddressU = d.addressU == AddressMode::Clamp ? Diligent::TEXTURE_ADDRESS_CLAMP : Diligent::TEXTURE_ADDRESS_WRAP;
  sd.AddressV = d.addressV == AddressMode::Clamp ? Diligent::TEXTURE_ADDRESS_CLAMP : Diligent::TEXTURE_ADDRESS_WRAP;
  sd.AddressW = Diligent::TEXTURE_ADDRESS_WRAP;
  return sd;
}

inline std::vector<Diligent::ImmutableSamplerDesc> buildImmutableSamplers(Diligent::SHADER_TYPE stage, const std::vector<ImmutableSampler>& src) {
  std::vector<Diligent::ImmutableSamplerDesc> out;
  out.reserve(src.size());
  for (const auto& s : src)
    out.emplace_back(stage, s.name.c_str(), toDlSamplerDesc(s.desc));
  return out;
}

// Blocos BC (sem isto o Vulkan os usa sem permissao da API) e troca de canais (BC4 lido como cinza), se a GPU tiver.
inline void requestTextureFeatures(Diligent::EngineCreateInfo& ci) {
  ci.Features.TextureCompressionBC = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
  ci.Features.TextureComponentSwizzle = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
}
// Bytes de uma textura: todos os mips e fatias.
inline u64 textureBytes(const Diligent::TextureDesc& d) {
  u64 n = 0;
  for (u32 m = 0; m < d.MipLevels; ++m) n += Diligent::GetMipLevelProperties(d, m).MipSize;
  return n * (d.Is3D() ? 1u : d.ArraySize) * std::max(1u, static_cast<u32>(d.SampleCount));
}
// "alvo RGBA16_FLOAT 1920x1080", "textura BC1_UNORM 2048x2048 mips=12".
inline std::string textureLabel(const Diligent::TextureDesc& d) {
  std::string f = Diligent::GetTextureFormatAttribs(d.Format).Name;
  if (const auto p = f.find("TEX_FORMAT_"); p == 0) f.erase(0, 11);
  std::string s = (d.BindFlags & Diligent::BIND_DEPTH_STENCIL) ? "profundidade " : (d.BindFlags & Diligent::BIND_RENDER_TARGET) ? "alvo " : (d.BindFlags & Diligent::BIND_UNORDERED_ACCESS) ? "imagem " : "textura ";
  s += f + ' ' + std::to_string(d.Width) + 'x' + std::to_string(d.Height);
  if (d.ArraySizeOrDepth() > 1) s += 'x' + std::to_string(d.ArraySizeOrDepth());
  if (d.MipLevels > 1) s += " mips=" + std::to_string(d.MipLevels);
  return s;
}
inline std::string bufferLabel(const Diligent::BufferDesc& d) {
  const auto has = [&](Diligent::BIND_FLAGS f) { return (d.BindFlags & f) != 0; };
  const char* k = has(Diligent::BIND_INDIRECT_DRAW_ARGS) ? "buffer indireto" : has(Diligent::BIND_UNORDERED_ACCESS) ? "buffer de escrita" : has(Diligent::BIND_VERTEX_BUFFER) ? "vertices"
                : has(Diligent::BIND_INDEX_BUFFER) ? "indices" : has(Diligent::BIND_UNIFORM_BUFFER) ? "uniform" : "buffer de leitura";
  return std::string(k) + (d.Usage == Diligent::USAGE_DYNAMIC ? " (dinamico)" : "");
}

} // namespace tool::rhi
