// O que os passes repetem: pipeline e desenho de tela cheia, alvo por tamanho e buffer que cresce.
#pragma once
#include <array>
#include <functional>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "tool/render/render_stats.hpp"
#include "tool/render/size_lru.hpp"
#include "tool/rhi/rhi.hpp"

namespace tool::render {

using MakeShader = std::function<rhi::ShaderId(rhi::ShaderDesc)>;   // o renderer troca HLSL por GLSL no OpenGL
struct FullscreenTriangle { rhi::BufferId vertex, index; };
using TargetLru = SizeLru<rhi::TextureId, 3>;   // Scene e Game tem tamanhos diferentes no mesmo quadro
inline constexpr rhi::Format kGlowFormat = rhi::Format::R11G11B10F;   // brilho: emissao, particulas e bloom

inline rhi::PipelineDesc fullscreenPipeline(const char* name, rhi::ShaderId vs, rhi::ShaderId ps, const char* uniform,
                                            std::vector<std::string> textures, rhi::Format color) {
  rhi::PipelineDesc p; p.name = name; p.vs = vs; p.ps = ps; p.layout = {{3, 0}}; p.vertexStride = 12;
  p.depth = rhi::Format::None; p.cull = rhi::CullMode::None; p.color = color;
  p.uniformNames = {uniform}; p.textureNames = std::move(textures);
  return p;
}

// `stat` nulo = o desenho nao entra nas estatisticas.
inline void drawFullscreen(rhi::IDevice& dev, const FullscreenTriangle& tri, rhi::TextureId target, const std::array<f32, 4>& clear,
                           rhi::PipelineId pipe, std::initializer_list<rhi::BufferId> uniforms,
                           std::initializer_list<rhi::TextureId> textures, rhi::BufferId storage = kNullHandle, PassStats* stat = nullptr) {
  auto c = dev.beginCommands();
  c->begin(target, kNullHandle, clear[0], clear[1], clear[2], clear[3]);
  c->setPipeline(pipe);
  u32 slot = 0;
  for (rhi::BufferId b : uniforms) c->setUniform(slot++, b);
  if (!storage.isNull()) c->setStorage(0, storage);
  slot = 0;
  for (rhi::TextureId t : textures) c->setTexture(slot++, t);
  c->setVertexBuffer(tri.vertex); c->setIndexBuffer(tri.index);
  c->drawIndexed(3, 1);
  if (stat) stat->recordDraw(3, 1);
  c->end(); dev.submit(*c);
}

// Alvo (w, h, fmt) criado so na primeira vez de cada tamanho; nulo se a criacao falhar.
inline rhi::TextureId cachedTarget(rhi::IDevice& dev, TargetLru& lru, u32 w, u32 h, rhi::Format fmt, bool storage = false) {
  return lru.get(w, h, static_cast<u32>(fmt) * 2u + (storage ? 1u : 0u),
                 [&] { return dev.createTexture({w, h, 1, fmt, true, storage}, nullptr); },
                 [&](rhi::TextureId t) { dev.destroy(t); });
}
inline void dropTargets(rhi::IDevice& dev, TargetLru& lru) { lru.clear([&](rhi::TextureId t) { dev.destroy(t); }); }

// Garante espaco para `required` itens, dobrando a partir de 64. O conteudo antigo se perde. False = criacao falhou.
inline bool growBuffer(rhi::IDevice& dev, rhi::BufferId& buf, u32& cap, size_t required, size_t stride,
                       rhi::BufferUsage usage = rhi::BufferUsage::Storage, bool dynamic = false, bool vertexBuffer = false) {
  if (required == 0 || (required <= cap && !buf.isNull())) return true;
  u32 newCap = cap ? cap : 64u;
  while (newCap < required) newCap *= 2u;
  if (!buf.isNull()) dev.destroy(buf);
  buf = dev.createBuffer({static_cast<size_t>(newCap) * stride, usage, dynamic, usage == rhi::BufferUsage::Indirect ? 0u : static_cast<u32>(stride), vertexBuffer}, nullptr);
  cap = newCap;
  return !buf.isNull();
}

}  // namespace tool::render
