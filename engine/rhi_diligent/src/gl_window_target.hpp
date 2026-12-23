#pragma once
// Alvo da janela no OpenGL. O contrato do RHI e origem no topo-esquerdo, e o GLSL da engine ja grava as texturas assim.
// O framebuffer da janela tem origem embaixo e, no Windows, converte linear->sRGB na escrita mesmo pedido como UNORM: desenhar
// direto nele saia de cabeca para baixo e claro demais. Aqui o "backbuffer" e uma textura comum, igual a qualquer outro
// alvo, e so a copia final para a janela conhece as duas diferencas.
#include "DeviceContext.h"
#include "RefCntAutoPtr.hpp"
#include "RenderDevice.h"
#include "SwapChain.h"
#if defined(_WIN32)
#include <windows.h>
#endif
#include <GL/gl.h>

namespace tool::rhi {

class GlWindowTarget {
public:
  // Alvos do tamanho atual da swapchain, criados no primeiro uso e a cada redimensionamento. false se a criacao falhar.
  bool ensure(Diligent::IRenderDevice* dev, Diligent::ISwapChain* sc) {
    const auto& sd = sc->GetDesc();
    if (color_ && color_->GetDesc().Width == sd.Width && color_->GetDesc().Height == sd.Height) return true;
    color_.Release(); depth_.Release(); srb_.Release();
    Diligent::TextureDesc td;
    td.Name = "tool gl window color"; td.Type = Diligent::RESOURCE_DIM_TEX_2D; td.Width = sd.Width; td.Height = sd.Height;
    td.Format = sd.ColorBufferFormat; td.BindFlags = Diligent::BIND_RENDER_TARGET | Diligent::BIND_SHADER_RESOURCE;
    dev->CreateTexture(td, nullptr, &color_);
    td.Name = "tool gl window depth"; td.Format = sd.DepthBufferFormat; td.BindFlags = Diligent::BIND_DEPTH_STENCIL;
    dev->CreateTexture(td, nullptr, &depth_);
    if (!color_ || !depth_) { color_.Release(); return false; }
    return true;
  }
  Diligent::ITextureView* rtv() { return color_ ? color_->GetDefaultView(Diligent::TEXTURE_VIEW_RENDER_TARGET) : nullptr; }
  Diligent::ITextureView* dsv() { return depth_ ? depth_->GetDefaultView(Diligent::TEXTURE_VIEW_DEPTH_STENCIL) : nullptr; }

  // Copia a imagem para a janela, com a origem do OpenGL. false se nao houver o que copiar ou o pipeline falhar.
  bool present(Diligent::IRenderDevice* dev, Diligent::IDeviceContext* ctx, Diligent::ISwapChain* sc) {
    if (!color_ || !makePipeline(dev, sc)) return false;
    if (!srb_) {
      pso_->CreateShaderResourceBinding(&srb_, true);
      auto* v = srb_ ? srb_->GetVariableByName(Diligent::SHADER_TYPE_PIXEL, "Frame") : nullptr;
      if (!v) { srb_.Release(); return false; }
      v->Set(color_->GetDefaultView(Diligent::TEXTURE_VIEW_SHADER_RESOURCE));
    }
    constexpr auto kMove = Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
    const auto& td = color_->GetDesc();
    Diligent::ITextureView* window[] = {sc->GetCurrentBackBufferRTV()};
    ctx->SetRenderTargets(1, window, nullptr, kMove);
    Diligent::Viewport vp; vp.Width = static_cast<float>(td.Width); vp.Height = static_cast<float>(td.Height);
    ctx->SetViewports(1, &vp, td.Width, td.Height);
    ctx->SetPipelineState(pso_);
    ctx->CommitShaderResources(srb_, kMove);
    // UNORM: os valores ja estao prontos para a tela. O Diligent deixa a conversao ligada e as texturas sRGB dependem dela.
    constexpr GLenum kFramebufferSrgb = 0x8DB9;
    const bool raw = td.Format == Diligent::TEX_FORMAT_RGBA8_UNORM || td.Format == Diligent::TEX_FORMAT_BGRA8_UNORM;
    if (raw) glDisable(kFramebufferSrgb);
    Diligent::DrawAttribs da; da.NumVertices = 3; da.Flags = Diligent::DRAW_FLAG_VERIFY_ALL;
    ctx->Draw(da);
    if (raw) glEnable(kFramebufferSrgb);
    return true;
  }
  void release() { srb_.Release(); pso_.Release(); color_.Release(); depth_.Release(); }

private:
  bool makePipeline(Diligent::IRenderDevice* dev, Diligent::ISwapChain* sc) {
    if (pso_) return true;
    static const char* kVs = "#version 430\n"
      "out gl_PerVertex { vec4 gl_Position; };\n"
      "void main() { gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0); }\n";
    static const char* kPs = "#version 430\n"
      "layout(binding = 0) uniform sampler2D Frame;\n"
      "layout(location = 0) out vec4 o_color;\n"
      "void main() { ivec2 p = ivec2(gl_FragCoord.xy); o_color = texelFetch(Frame, ivec2(p.x, textureSize(Frame, 0).y - 1 - p.y), 0); }\n";
    const auto shader = [&](Diligent::SHADER_TYPE type, const char* name, const char* src) {
      Diligent::ShaderCreateInfo ci;
      ci.Desc.Name = name; ci.Desc.ShaderType = type; ci.Desc.UseCombinedTextureSamplers = true;
      ci.Source = src; ci.EntryPoint = "main"; ci.SourceLanguage = Diligent::SHADER_SOURCE_LANGUAGE_GLSL_VERBATIM;
      Diligent::RefCntAutoPtr<Diligent::IShader> s;
      dev->CreateShader(ci, &s);
      return s;
    };
    const auto vs = shader(Diligent::SHADER_TYPE_VERTEX, "tool gl window vs", kVs), ps = shader(Diligent::SHADER_TYPE_PIXEL, "tool gl window ps", kPs);
    if (!vs || !ps) return false;
    Diligent::GraphicsPipelineStateCreateInfo pci;
    pci.PSODesc.Name = "tool gl window copy";
    pci.PSODesc.ResourceLayout.DefaultVariableType = Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE;
    pci.pVS = vs; pci.pPS = ps;
    auto& gp = pci.GraphicsPipeline;
    gp.NumRenderTargets = 1; gp.RTVFormats[0] = sc->GetDesc().ColorBufferFormat;
    gp.PrimitiveTopology = Diligent::PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    gp.RasterizerDesc.CullMode = Diligent::CULL_MODE_NONE;
    gp.DepthStencilDesc.DepthEnable = false;
    dev->CreateGraphicsPipelineState(pci, &pso_);
    return pso_ != nullptr;
  }
  Diligent::RefCntAutoPtr<Diligent::ITexture> color_, depth_;
  Diligent::RefCntAutoPtr<Diligent::IPipelineState> pso_;
  Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> srb_;
};

} // namespace tool::rhi
