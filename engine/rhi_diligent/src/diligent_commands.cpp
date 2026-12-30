#include "diligent_device_internal.hpp"

namespace tool::rhi {

// Lista de comandos sobre o contexto imediato do Diligent. Cada comando valida o estado e traduz para o Diligent.
class DiligentCommands final : public ICommandList {
public:
  // Liga a lista ao DiligentDevice que a criou.
  explicit DiligentCommands(DiligentDevice& d) : d_(d) {}

  // Define alvo de cor e profundidade, viewport e scissor no tamanho do alvo, e limpa cor e profundidade.
  void begin(TextureId target, TextureId depth, f32 r, f32 g, f32 b, f32 a, f32 clearDepthVal = 1.f) override {
    if (open_) d_.err("begin() dentro de begin()");
    open_ = true;
    auto [rtv, dsv] = views(target, depth);
    if (!rtv) { d_.err("begin() com alvo invalido"); open_ = false; return; }
    dl::ITextureView* rtvs[] = {rtv};
    applyRenderTargets(rtvs, 1, dsv);
    const float clear[4] = {r, g, b, a};
    d_.ctx->ClearRenderTarget(rtv, clear, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    if (dsv && clearDepthVal >= 0.f) d_.ctx->ClearDepthStencil(dsv, dl::CLEAR_DEPTH_FLAG, clearDepthVal, 0, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  }

  // Abre a lista em modo MRT (1..8 alvos), define viewport/scissor pelo tamanho de RT0, limpa cada RTV (se `clears` != nullptr) e limpa DSV (se >= 0).
  void beginMrt(const TextureId* targets, u32 count, TextureId depth, const f32 (*clears)[4], f32 clearDepthVal = 1.f) override {
    if (open_) d_.err("beginMrt() dentro de begin()");
    open_ = true;
    if (!targets || count == 0 || count > 8) { d_.err("beginMrt() com contagem invalida (1..8)"); open_ = false; return; }
    dl::ITextureView* rtvs[8] = {};
    for (u32 i = 0; i < count; ++i) {
      if (d_.isBackbuffer(targets[i]) && d_.swapchain) rtvs[i] = d_.windowRtv();
      else if (auto* t = d_.obj<dl::ITexture>(targets[i], DiligentDevice::Kind::Texture)) rtvs[i] = t->GetDefaultView(dl::TEXTURE_VIEW_RENDER_TARGET);
      if (!rtvs[i]) { d_.err("beginMrt() com alvo invalido"); open_ = false; return; }
    }
    dl::ITextureView* dsv = nullptr;
    if (!depth.isNull()) {
      if (auto* t = d_.obj<dl::ITexture>(depth, DiligentDevice::Kind::Texture)) dsv = t->GetDefaultView(dl::TEXTURE_VIEW_DEPTH_STENCIL);
      if (!dsv) { d_.err("beginMrt() com profundidade invalida"); open_ = false; return; }
    }
    applyRenderTargets(rtvs, count, dsv);
    if (clears) {
      for (u32 i = 0; i < count; ++i)
        d_.ctx->ClearRenderTarget(rtvs[i], clears[i], dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    }
    if (dsv && clearDepthVal >= 0.f)
      d_.ctx->ClearDepthStencil(dsv, dl::CLEAR_DEPTH_FLAG, clearDepthVal, 0, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  }

  // Abre a lista sem limpar o alvo.
  void beginKeep(TextureId target, TextureId depth) override {
    if (open_) d_.err("beginKeep() dentro de begin()");
    open_ = true;
    auto [rtv, dsv] = views(target, depth);
    if (!rtv) { d_.err("beginKeep() com alvo invalido"); open_ = false; return; }
    dl::ITextureView* rtvs[] = {rtv};
    applyRenderTargets(rtvs, 1, dsv);
  }

  // Troca o alvo de cor e profundidade sem limpar nada.
  void setTargets(TextureId target, TextureId depth) override {
    if (!check()) return;
    auto [rtv, dsv] = views(target, depth);
    if (!rtv) { d_.err("setTargets() com alvo invalido"); return; }
    dl::ITextureView* rtvs[] = {rtv};
    applyRenderTargets(rtvs, 1, dsv);
  }

  // Limpa a profundidade do alvo atual, sem tocar na cor.
  void clearDepth(f32 depth) override {
    if (!check()) return;
    if (!dsv_) { d_.err("clearDepth sem alvo de profundidade"); return; }
    d_.ctx->ClearDepthStencil(dsv_, dl::CLEAR_DEPTH_FLAG, depth, 0, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
  }

  // Liga o PSO e guarda os dados do pipeline (nomes dos slots) para setUniform, setTexture e setStorage.
  void setPipeline(PipelineId p) override {
    auto* pdc = d_.pipelineData(p);
    if (!(pdc && pdc->compute) && !check()) return;
    auto* pso = d_.obj<dl::IPipelineState>(p, DiligentDevice::Kind::Pipeline);
    if (!pso) { d_.err("setPipeline com handle invalido"); pipe_ = nullptr; return; }
    d_.ctx->SetPipelineState(pso);
    pipe_ = d_.pipelineData(p);
    ++d_.stats_.pipelineSwitches;
  }

  // Liga o vertex buffer no slot 0 e marca vb_.
  void setVertexBuffer(BufferId b) override {
    if (!check()) return;
    auto* buf = d_.obj<dl::IBuffer>(b, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("vertex buffer invalido"); vb_ = false; return; }
    dl::IBuffer* bufs[] = {buf}; dl::Uint64 off[] = {0};
    d_.ctx->SetVertexBuffers(0, 1, bufs, off, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, dl::SET_VERTEX_BUFFERS_FLAG_RESET);
    vb_ = true;
  }

  // Liga o buffer de indices de instancia (slot 1, PER_INSTANCE) sem resetar o slot 0.
  void setInstanceBuffer(BufferId b) override {
    if (!check()) return;
    auto* buf = d_.obj<dl::IBuffer>(b, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("instance buffer invalido"); return; }
    dl::IBuffer* bufs[] = {buf}; dl::Uint64 off[] = {0};
    d_.ctx->SetVertexBuffers(1, 1, bufs, off, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, dl::SET_VERTEX_BUFFERS_FLAG_NONE);
  }

  // Liga o index buffer (32 bits, offset 0) e marca ib_.
  void setIndexBuffer(BufferId b) override {
    if (!check()) return;
    auto* buf = d_.obj<dl::IBuffer>(b, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("index buffer invalido"); ib_ = false; return; }
    d_.ctx->SetIndexBuffer(buf, 0, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    ib_ = true;
  }

  // Liga o buffer uniforme ao slot em VS/PS ou CS (O(1) via cache do SRB). Exige setPipeline antes.
  void setUniform(u32 slot, BufferId b) override {
    if (!okBind()) return;
    auto* buf = d_.obj<dl::IBuffer>(b, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("uniform buffer invalido"); return; }
    if (!pipe_ || slot >= pipe_->uniformVars.size()) { d_.err("setUniform: slot sem nome (defina PipelineDesc::uniformNames e chame setPipeline antes)"); return; }
    for (auto* var : pipe_->uniformVars[slot])
      if (var) var->Set(buf);
  }

  // Liga a textura ao slot no pixel shader (ou compute). Exige setPipeline antes.
  void setTexture(u32 slot, TextureId t) override {
    if (!okBind()) return;
    auto* tex = d_.obj<dl::ITexture>(t, DiligentDevice::Kind::Texture);
    if (!tex) { d_.err("textura invalida"); return; }
    if (!pipe_ || slot >= pipe_->textureVars.size()) { d_.err("setTexture: slot sem nome (defina PipelineDesc::textureNames e chame setPipeline antes)"); return; }
    if (auto* var = pipe_->textureVars[slot]) var->Set(tex->GetDesc().Format == dl::TEX_FORMAT_BC4_UNORM ? d_.textureSamplerView(t.index, tex, ~0u, nullptr) : tex->GetDefaultView(dl::TEXTURE_VIEW_SHADER_RESOURCE));
  }

  // Liga textura + sampler (view clonada em cache por par textura/sampler). Sampler nulo cai em setTexture.
  void setTextureSampler(u32 slot, TextureId t, SamplerId s) override {
    if (s.isNull()) { setTexture(slot, t); return; }
    if (!okBind()) return;
    auto* tex = d_.obj<dl::ITexture>(t, DiligentDevice::Kind::Texture);
    if (!tex) { d_.err("textura invalida"); return; }
    auto* samp = d_.obj<dl::ISampler>(s, DiligentDevice::Kind::Sampler);
    if (!samp) { d_.err("sampler invalido"); return; }
    if (!pipe_ || slot >= pipe_->textureVars.size()) {
      d_.err("setTextureSampler: slot sem nome (defina PipelineDesc::textureNames e chame setPipeline antes)");
      return;
    }
    if (auto* var = pipe_->textureVars[slot]) {
      if (auto* view = d_.textureSamplerView(t.index, tex, s.index, samp)) var->Set(view);
    }
  }

  // Liga o buffer como SRV de StructuredBuffer ao slot em VS/PS ou CS.
  void setStorage(u32 slot, BufferId b) override {
    if (!okBind()) return;
    auto* buf = d_.obj<dl::IBuffer>(b, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("storage buffer invalido"); return; }
    if (!pipe_ || slot >= pipe_->storageVars.size()) { d_.err("setStorage: slot sem nome (defina PipelineDesc::storageNames e chame setPipeline antes)"); return; }
    auto* view = buf->GetDefaultView(dl::BUFFER_VIEW_SHADER_RESOURCE);
    for (auto* var : pipe_->storageVars[slot])
      if (var) var->Set(view);
  }

  // Liga o buffer como UAV (escrita pela GPU) ao slot no compute shader.
  void setStorageRW(u32 slot, BufferId b) override {
    if (!okBind()) return;
    auto* buf = d_.obj<dl::IBuffer>(b, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("storageRW buffer invalido"); return; }
    if (!pipe_ || !pipe_->compute || slot >= pipe_->storageRWVars.size()) { d_.err("setStorageRW: exige pipeline de compute e slot nomeado (PipelineDesc::storageRWNames)"); return; }
    auto* view = buf->GetDefaultView(dl::BUFFER_VIEW_UNORDERED_ACCESS);
    if (!view) { d_.err("setStorageRW: buffer sem UAV (use BufferUsage::StorageRW ou Indirect)"); return; }
    if (auto* var = pipe_->storageRWVars[slot]) {
      var->Set(view);
      const auto bf = buf->GetDesc().BindFlags;
      if ((bf & (dl::BIND_VERTEX_BUFFER | dl::BIND_INDIRECT_DRAW_ARGS | dl::BIND_SHADER_RESOURCE)) && uavPostCount_ < 8) {
        const bool alreadyQueued = std::find(uavPost_, uavPost_ + uavPostCount_, buf) != (uavPost_ + uavPostCount_);
        if (!alreadyQueued) uavPost_[uavPostCount_++] = buf;
      }
    } else d_.err("setStorageRW: nome nao encontrado no shader");
  }

  // Liga a textura como UAV (escrita pela GPU) ao slot no compute shader.
  void setTextureRW(u32 slot, TextureId t) override {
    if (!okBind()) return;
    auto* tex = d_.obj<dl::ITexture>(t, DiligentDevice::Kind::Texture);
    if (!tex) { d_.err("textureRW textura invalida"); return; }
    if (!pipe_ || !pipe_->compute || slot >= pipe_->textureRWVars.size()) {
      d_.err("setTextureRW: exige pipeline de compute e slot nomeado (PipelineDesc::textureRWNames)");
      return;
    }
    auto* view = tex->GetDefaultView(dl::TEXTURE_VIEW_UNORDERED_ACCESS);
    if (!view) { d_.err("setTextureRW: textura sem UAV (use TextureDesc::storage = true)"); return; }
    if (auto* var = pipe_->textureRWVars[slot]) {
      var->Set(view);
      const auto bf = tex->GetDesc().BindFlags;
      if ((bf & dl::BIND_SHADER_RESOURCE) && texUavPostCount_ < 8) {
        const bool alreadyQueued = std::find(texUavPost_, texUavPost_ + texUavPostCount_, tex) != (texUavPost_ + texUavPostCount_);
        if (!alreadyQueued) texUavPost_[texUavPostCount_++] = tex;
      }
    } else d_.err("setTextureRW: nome nao encontrado no shader");
  }

  // Liga um TLAS ao slot de ray query do compute (PipelineDesc::accelNames). O TLAS precisa estar construido (buildTlas).
  void setAccel(u32 slot, AccelId a) override {
    if (!okBind()) return;
    auto* tlas = d_.obj<dl::ITopLevelAS>(a, DiligentDevice::Kind::Tlas);
    if (!tlas) { d_.err("setAccel: TLAS invalido"); return; }
    if (!pipe_ || !pipe_->compute || slot >= pipe_->accelVars.size()) { d_.err("setAccel: exige pipeline de compute e slot nomeado (PipelineDesc::accelNames)"); return; }
    if (auto* var = pipe_->accelVars[slot]) var->Set(tlas);
    else d_.err("setAccel: nome nao encontrado no shader");
  }

  // Despacha o compute e transiciona UAVs que serao lidos como VB/Indirect/SRV fora de render pass.
  void dispatch(u32 gx, u32 gy, u32 gz) override {
    if (!d_.supportsCompute()) return;
    if (!pipe_ || !pipe_->compute) { d_.err("dispatch sem pipeline de compute"); return; }
    d_.ctx->CommitShaderResources(pipe_->srb, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    dl::DispatchComputeAttribs da; da.ThreadGroupCountX = gx; da.ThreadGroupCountY = gy; da.ThreadGroupCountZ = gz;
    d_.ctx->DispatchCompute(da);
    if (uavPostCount_ > 0 || texUavPostCount_ > 0) {
      dl::StateTransitionDesc st[16];
      dl::Uint32 n = 0;
      for (u32 i = 0; i < uavPostCount_; ++i) {
        const auto bf = uavPost_[i]->GetDesc().BindFlags;
        // Inclui SHADER_RESOURCE mesmo em buffers indiretos/VB para evitar leitura sem barreira UAV->SRV no Vulkan.
        dl::Uint32 dstMask = 0;
        if (bf & dl::BIND_INDIRECT_DRAW_ARGS) dstMask |= dl::RESOURCE_STATE_INDIRECT_ARGUMENT;
        if (bf & dl::BIND_VERTEX_BUFFER)      dstMask |= dl::RESOURCE_STATE_VERTEX_BUFFER;
        if (bf & dl::BIND_SHADER_RESOURCE)    dstMask |= dl::RESOURCE_STATE_SHADER_RESOURCE;
        if (dstMask != 0)
          st[n++] = dl::StateTransitionDesc(uavPost_[i], dl::RESOURCE_STATE_UNKNOWN, static_cast<dl::RESOURCE_STATE>(dstMask), dl::STATE_TRANSITION_FLAG_UPDATE_STATE);
      }
      for (u32 i = 0; i < texUavPostCount_; ++i) {
        st[n++] = dl::StateTransitionDesc(texUavPost_[i], dl::RESOURCE_STATE_UNKNOWN, dl::RESOURCE_STATE_SHADER_RESOURCE, dl::STATE_TRANSITION_FLAG_UPDATE_STATE);
      }
      d_.ctx->TransitionResourceStates(n, st);
      uavPostCount_ = 0;
      texUavPostCount_ = 0;
    }
  }

  // Draw indexado com argumentos vindos de um buffer escrito pela GPU.
  void drawIndexedIndirect(BufferId args, u32 offset) override {
    if (!d_.supportsIndirect()) return;
    if (!check()) return;
    if (!pipe_ || pipe_->compute || !vb_ || !ib_) { d_.err("drawIndexedIndirect sem pipeline grafico/vertex/index buffer"); return; }
    auto* buf = d_.obj<dl::IBuffer>(args, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("buffer de argumentos indiretos invalido"); return; }
    d_.ctx->CommitShaderResources(pipe_->srb, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    dl::DrawIndexedIndirectAttribs ia;
    ia.IndexType = dl::VT_UINT32; ia.pAttribsBuffer = buf; ia.DrawArgsOffset = offset;
    ia.Flags = dl::DRAW_FLAG_NONE;
    ia.AttribsBufferStateTransitionMode = dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
    d_.ctx->DrawIndexedIndirect(ia);
    ++d_.stats_.draws;
  }

  // Multi-Draw indireto indexado: executa `drawCount` comandos contiguos em `args`.
  void multiDrawIndexedIndirect(BufferId args, u32 offset, u32 drawCount) override {
    if (drawCount == 0 || !d_.supportsIndirect()) return;
    if (!check()) return;
    if (!pipe_ || pipe_->compute || !vb_ || !ib_) { d_.err("multiDrawIndexedIndirect sem pipeline grafico/vertex/index buffer"); return; }
    auto* buf = d_.obj<dl::IBuffer>(args, DiligentDevice::Kind::Buffer);
    if (!buf) { d_.err("buffer de argumentos indiretos invalido"); return; }
    d_.ctx->CommitShaderResources(pipe_->srb, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    const u32 maxPerCall = (d_.kind == Backend::Vulkan) ? 1u : drawCount;
    u32 done = 0;
    while (done < drawCount) {
      const u32 batch = std::min(drawCount - done, maxPerCall);
      dl::DrawIndexedIndirectAttribs ia;
      ia.IndexType = dl::VT_UINT32; ia.pAttribsBuffer = buf;
      ia.DrawArgsOffset = static_cast<dl::Uint64>(offset) + static_cast<dl::Uint64>(done) * sizeof(DrawIndexedIndirectArgs);
      ia.DrawCount = batch;
      ia.DrawArgsStride = static_cast<u32>(sizeof(DrawIndexedIndirectArgs));
      ia.Flags = dl::DRAW_FLAG_NONE;
      ia.AttribsBufferStateTransitionMode = dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION;
      d_.ctx->DrawIndexedIndirect(ia);
      ++d_.stats_.draws;
      done += batch;
    }
  }

  // Viewport dentro do alvo atual, em pixels. Nao altera o scissor.
  void setViewport(u32 x, u32 y, u32 w, u32 h) override {
    if (!check()) return;
    if (w == 0 || h == 0 || x + w > targetW_ || y + h > targetH_) { d_.err("setViewport fora do alvo"); return; }
    dl::Viewport vp; vp.TopLeftX = static_cast<float>(x); vp.TopLeftY = static_cast<float>(nativeTop(y, h));
    vp.Width = static_cast<float>(w); vp.Height = static_cast<float>(h); vp.MinDepth = 0.f; vp.MaxDepth = 1.f;
    d_.ctx->SetViewports(1, &vp, targetW_, targetH_);
  }

  // Confirma os recursos do SRB e desenha n indices com inst instancias.
  void drawIndexed(u32 n, u32 inst) override { drawIndexed(n, inst, 0); }
  void drawIndexed(u32 n, u32 inst, u32 firstInstance) override {
    if (!check()) return;
    if (!pipe_ || !vb_ || !ib_) { d_.err("draw sem pipeline/vertex/index buffer"); return; }
    d_.ctx->CommitShaderResources(pipe_->srb, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    dl::DrawIndexedAttribs da; da.IndexType = dl::VT_UINT32; da.NumIndices = n; da.NumInstances = inst;
    da.FirstInstanceLocation = firstInstance; da.Flags = dl::DRAW_FLAG_VERIFY_ALL;
    d_.ctx->DrawIndexed(da);
    ++d_.stats_.draws; d_.stats_.triangles += (n / 3) * inst;
  }

  // Scissor em pixels, origem no topo-esquerdo. No GLES a faixa vertical e convertida antes do Diligent.
  void setScissor(u32 x, u32 y, u32 w, u32 h) override {
    if (!check()) return;
    if (w == 0 || h == 0 || x + w > targetW_ || y + h > targetH_) { d_.err("setScissor fora do alvo"); return; }
    dl::Rect r;
    r.left = static_cast<int>(x);
    r.right = static_cast<int>(x + w);
    r.top = static_cast<int>(nativeTop(y, h));
    r.bottom = static_cast<int>(nativeTop(y, h) + h);
    d_.ctx->SetScissorRects(1, &r, targetW_, targetH_);
  }

  // Como drawIndexed(), a partir do indice first do index buffer.
  void drawIndexedRange(u32 first, u32 n, u32 inst) override {
    if (!check()) return;
    if (!pipe_ || !vb_ || !ib_) { d_.err("draw sem pipeline/vertex/index buffer"); return; }
    if (n == 0) { d_.err("drawIndexedRange sem indices"); return; }
    d_.ctx->CommitShaderResources(pipe_->srb, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    dl::DrawIndexedAttribs da; da.IndexType = dl::VT_UINT32; da.NumIndices = n; da.NumInstances = inst;
    da.FirstIndexLocation = first; da.BaseVertex = 0; da.Flags = dl::DRAW_FLAG_VERIFY_ALL;
    d_.ctx->DrawIndexed(da);
    ++d_.stats_.draws; d_.stats_.triangles += (n / 3) * inst;
  }

  // Fecha a lista e esquece o alvo de profundidade.
  void end() override { if (!open_) d_.err("end() sem begin()"); open_ = false; dsv_ = nullptr; }
  void beginGpuZone(const char* name) override { d_.gpuZoneBegin(name); }
  void endGpuZone() override { d_.gpuZoneEnd(); }

private:
  std::pair<dl::ITextureView*, dl::ITextureView*> views(TextureId target, TextureId depth) {
    dl::ITextureView* rtv = nullptr; dl::ITextureView* dsv = nullptr;
    if (d_.isBackbuffer(target)) { rtv = d_.windowRtv(); dsv = d_.windowDsv(); }
    else if (auto* t = d_.obj<dl::ITexture>(target, DiligentDevice::Kind::Texture)) rtv = t->GetDefaultView(dl::TEXTURE_VIEW_RENDER_TARGET);
    if (!depth.isNull()) { if (auto* t = d_.obj<dl::ITexture>(depth, DiligentDevice::Kind::Texture)) dsv = t->GetDefaultView(dl::TEXTURE_VIEW_DEPTH_STENCIL); }
    return {rtv, dsv};
  }
  bool check() { if (!open_) d_.err("comando fora de begin()/end()"); return open_; }
  u32 nativeTop(u32 y, u32 h) const { return d_.backend() == Backend::GLES ? targetH_ - (y + h) : y; }
  bool okBind() { return (pipe_ && pipe_->compute) || check(); }
  void applyRenderTargets(dl::ITextureView** rtvs, u32 count, dl::ITextureView* dsv) {
    dsv_ = dsv;
    d_.ctx->SetRenderTargets(static_cast<dl::Uint32>(count), rtvs, dsv, dl::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    const auto& td = rtvs[0]->GetTexture()->GetDesc();
    dl::Viewport vp; vp.Width = static_cast<float>(td.Width); vp.Height = static_cast<float>(td.Height);
    d_.ctx->SetViewports(1, &vp, td.Width, td.Height);
    targetW_ = static_cast<u32>(td.Width); targetH_ = static_cast<u32>(td.Height);
    defineScissorDoAlvo();
  }
  void defineScissorDoAlvo() {
    dl::Rect r;
    r.left = 0; r.top = 0;
    r.right = static_cast<int>(targetW_); r.bottom = static_cast<int>(targetH_);
    d_.ctx->SetScissorRects(1, &r, targetW_, targetH_);
  }
  DiligentDevice& d_;
  bool open_ = false, vb_ = false, ib_ = false;
  dl::ITextureView* dsv_ = nullptr;
  u32 targetW_ = 0, targetH_ = 0;
  DiligentDevice::PipelineData* pipe_ = nullptr;
  dl::IBuffer* uavPost_[8] = {};
  u32 uavPostCount_ = 0;
  dl::ITexture* texUavPost_[8] = {};
  u32 texUavPostCount_ = 0;
};

std::unique_ptr<ICommandList> DiligentDevice::beginCommands() { return std::make_unique<DiligentCommands>(*this); }

} // namespace tool::rhi
