#pragma once
// Traducao de ShaderDesc para o Diligent e a chave dos caches de shader (memoria e disco).
#include "Shader.h"
#include "tool/rhi/rhi.hpp"

#include <string>

namespace tool::rhi {

inline void fillShaderCI(const ShaderDesc& d, Diligent::ShaderCreateInfo& ci) {
  ci.Desc.Name = d.name.empty() ? "tool shader" : d.name.c_str();
  ci.Desc.ShaderType = d.stage == ShaderStage::Vertex ? Diligent::SHADER_TYPE_VERTEX : d.stage == ShaderStage::Pixel ? Diligent::SHADER_TYPE_PIXEL : Diligent::SHADER_TYPE_COMPUTE;
  ci.Desc.UseCombinedTextureSamplers = !d.separateSamplers;
  const bool glsl = d.lang == ShaderLang::GLSL;
  ci.EntryPoint = glsl ? "main" : d.entry.c_str();
  ci.Source = d.source.c_str();
  ci.SourceLength = d.source.size();
  ci.SourceLanguage = glsl ? Diligent::SHADER_SOURCE_LANGUAGE_GLSL_VERBATIM : Diligent::SHADER_SOURCE_LANGUAGE_HLSL;
  ci.ShaderCompiler = Diligent::SHADER_COMPILER_DEFAULT;
  if (d.rayQuery) {   // RayQuery precisa de SM 6.5 (DXR 1.1) e so o DXC compila isso (o FXC para em SM 5.1)
    ci.HLSLVersion.Major = 6; ci.HLSLVersion.Minor = 5;
    ci.ShaderCompiler = Diligent::SHADER_COMPILER_DXC;
  }
}
// Muda com tudo que muda o bytecode, inclusive a fonte.
inline u64 shaderWarmKey(const ShaderDesc& d) {
  u64 h = 14695981039346656037ull;
  auto mixByte = [&](u8 v) { h ^= v; h *= 1099511628211ull; };
  auto mixStr = [&](const std::string& s) {
    for (unsigned char c : s) mixByte(c);
    mixByte(0xffu);
  };
  mixByte(static_cast<u8>(d.stage));
  mixByte(static_cast<u8>(d.lang));
  mixByte(d.rayQuery ? 1u : 0u);
  mixByte(d.separateSamplers ? 1u : 0u);
  mixStr(d.entry);
  mixStr(d.name);
  mixStr(d.source);
  return h;
}

} // namespace tool::rhi
