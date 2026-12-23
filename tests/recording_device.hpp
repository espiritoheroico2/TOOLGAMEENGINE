// Dispositivo sem GPU que grava o que cada passe fez: alvo, clear, pipeline, texturas e uploads. O NullDevice so valida.
#pragma once
#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "tool/render/pass_common.hpp"
#include "tool/rhi/null_device.hpp"

namespace tool::testing {

struct RecDraw {
  std::string pipeline; rhi::Format color = rhi::Format::None; u32 indexCount = 0, instances = 0, first = 0;
  std::array<rhi::TextureId, 9> tex{}; std::array<rhi::BufferId, 3> uniform{}; rhi::BufferId storage;
  rhi::TextureId target;   // alvo ligado na hora do desenho (setTargets pode trocar no meio)
};
struct RecPass { rhi::TextureId target, depth; bool keep = false; std::array<f32, 4> clear{}; f32 clearDepth = 1.f; std::vector<RecDraw> draws; };
struct RecUpload { rhi::BufferId buffer; std::vector<u8> bytes; bool insidePass = false; bool storage = false; };

class RecordingDevice final : public rhi::IDevice {
public:
  std::vector<RecPass> passes; std::vector<RecUpload> uploads;
  bool failTextures = false;   // createTexture devolve nulo, como sem memoria de video

  const rhi::TextureDesc& desc(rhi::TextureId t) const { return tex_.at(t.index); }
  size_t liveResources() const { return null_.liveResources(); }
  // Desenhos cujo pipeline declara formato diferente do alvo: o Vulkan exige que sejam iguais.
  u32 formatMismatches() const {
    u32 n = 0;
    for (const RecPass& p : passes) for (const RecDraw& d : p.draws) n += desc(d.target).format != d.color;
    return n;
  }
  // Upload de storage com a lista aberta: proibido no Vulkan.
  u32 storageUploadsInPass() const {
    return static_cast<u32>(std::count_if(uploads.begin(), uploads.end(), [](const RecUpload& u) { return u.insidePass && u.storage; }));
  }

  rhi::Backend backend() const override { return null_.backend(); }
  rhi::BufferId createBuffer(const rhi::BufferDesc& d, const void* data) override {
    const rhi::BufferId b = null_.createBuffer(d, data);
    if (!b.isNull()) storage_[b.index] = d.usage == rhi::BufferUsage::Storage;
    return b;
  }
  rhi::TextureId createTexture(const rhi::TextureDesc& d, const void* data) override {
    if (failTextures) return kNullHandle;
    const rhi::TextureId t = null_.createTexture(d, data);
    if (!t.isNull()) tex_[t.index] = d;
    return t;
  }
  rhi::ShaderId createShader(const rhi::ShaderDesc& d) override { return null_.createShader(d); }
  rhi::PipelineId createPipeline(const rhi::PipelineDesc& d) override {
    const rhi::PipelineId p = null_.createPipeline(d);
    if (!p.isNull()) pipe_[p.index] = {d.name, d.color};
    return p;
  }
  void destroy(Handle h) override { null_.destroy(h); }
  void updateBuffer(rhi::BufferId b, const void* data, size_t size) override {
    const auto* p = static_cast<const u8*>(data);
    uploads.push_back({b, std::vector<u8>(p, p + size), open_, storage_[b.index]});
    null_.updateBuffer(b, data, size);
  }
  void updateBufferRange(rhi::BufferId b, size_t offset, const void* data, size_t size) override { null_.updateBufferRange(b, offset, data, size); }
  std::unique_ptr<rhi::ICommandList> beginCommands() override { return std::make_unique<Cmd>(*this); }
  void submit(rhi::ICommandList& c) override { null_.submit(*static_cast<Cmd&>(c).inner); }
  void present() override { null_.present(); }
  rhi::DrawStats frameStats() const override { return null_.frameStats(); }

private:
  struct Pipe { std::string name; rhi::Format color; };
  class Cmd final : public rhi::ICommandList {
  public:
    explicit Cmd(RecordingDevice& d) : inner(d.null_.beginCommands()), d_(d) {}
    std::unique_ptr<rhi::ICommandList> inner;

    void begin(rhi::TextureId t, rhi::TextureId depth, f32 r, f32 g, f32 b, f32 a, f32 cd = 1.f) override {
      open(t); d_.passes.push_back({t, depth, false, {r, g, b, a}, cd, {}}); inner->begin(t, depth, r, g, b, a, cd);
    }
    void beginKeep(rhi::TextureId t, rhi::TextureId depth) override {
      open(t); d_.passes.push_back({t, depth, true, {}, rhi::kDepthLoad, {}}); inner->beginKeep(t, depth);
    }
    void setTargets(rhi::TextureId t, rhi::TextureId depth) override {
      now_.target = t; d_.passes.back().target = t; d_.passes.back().depth = depth; inner->setTargets(t, depth);
    }
    void clearDepth(f32 v = 1.f) override { d_.passes.back().clearDepth = v; inner->clearDepth(v); }
    void setPipeline(rhi::PipelineId p) override {   // como no backend real, trocar o pipeline perde o que estava ligado
      const rhi::TextureId target = now_.target; now_ = RecDraw{}; now_.target = target;
      if (auto it = d_.pipe_.find(p.index); it != d_.pipe_.end()) { now_.pipeline = it->second.name; now_.color = it->second.color; }
      inner->setPipeline(p);
    }
    void setVertexBuffer(rhi::BufferId b) override { inner->setVertexBuffer(b); }
    void setIndexBuffer(rhi::BufferId b) override { inner->setIndexBuffer(b); }
    void setUniform(u32 slot, rhi::BufferId b) override { now_.uniform.at(slot) = b; inner->setUniform(slot, b); }
    void setTexture(u32 slot, rhi::TextureId t) override { now_.tex.at(slot) = t; inner->setTexture(slot, t); }
    void setStorage(u32 slot, rhi::BufferId b) override { if (slot == 0) now_.storage = b; inner->setStorage(slot, b); }
    void setViewport(u32 x, u32 y, u32 w, u32 h) override { inner->setViewport(x, y, w, h); }
    void setScissor(u32 x, u32 y, u32 w, u32 h) override { inner->setScissor(x, y, w, h); }
    void drawIndexed(u32 n, u32 inst) override { drawIndexed(n, inst, 0); }
    void drawIndexed(u32 n, u32 inst, u32 first) override {
      now_.indexCount = n; now_.instances = inst; now_.first = first;
      d_.passes.back().draws.push_back(now_); inner->drawIndexed(n, inst, first);
    }
    void drawIndexedRange(u32 firstIndex, u32 n, u32 inst = 1) override { inner->drawIndexedRange(firstIndex, n, inst); }
    void end() override { d_.open_ = false; inner->end(); }

  private:
    void open(rhi::TextureId t) { d_.open_ = true; now_ = RecDraw{}; now_.target = t; }
    RecordingDevice& d_;
    RecDraw now_;
  };

  rhi::NullDevice null_;
  bool open_ = false;
  std::unordered_map<u32, rhi::TextureDesc> tex_;
  std::unordered_map<u32, Pipe> pipe_;
  std::unordered_map<u32, bool> storage_;
};

// O que todo teste de passe precisa: dispositivo, triangulo de tela cheia, vertex shader e estatisticas.
struct PassRig {
  RecordingDevice dev; render::FullscreenTriangle tri; rhi::ShaderId vs; render::RenderViewStats stats;
  PassRig() {
    tri = {dev.createBuffer({36, rhi::BufferUsage::Vertex, false}, nullptr), dev.createBuffer({12, rhi::BufferUsage::Index, false}, nullptr)};
    rhi::ShaderDesc d; d.source = "vs"; vs = dev.createShader(d);
  }
  rhi::TextureId tex(rhi::Format f, u32 w = 8, u32 h = 8) { return dev.createTexture({w, h, 1, f, true}, nullptr); }
  render::MakeShader make() { return [this](rhi::ShaderDesc d) { if (d.source.empty()) d.source = "ps"; return dev.createShader(d); }; }
  u64 draws() const { u64 n = 0; for (const render::PassStats& p : stats.passes) n += p.drawCalls; return n; }
};

}  // namespace tool::testing
