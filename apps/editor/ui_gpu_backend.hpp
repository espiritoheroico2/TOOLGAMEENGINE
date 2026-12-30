#pragma once

// Interface do editor (SpriteUI) desenhada pelo MESMO dispositivo Diligent da cena (Vulkan, D3D12, D3D11 ou OpenGL),
// apresentada pela swapchain da janela principal (docs/planos/38_PIPELINE_GRAFICA.md e Etapa 1/4 SpriteUI).
//
// Pipeline 100% GPU (Uber-SDF Instanced):
//  - Cada UIRenderItem vira 1 UIPrimitiveGPU (128 B) sem expandir 4 vertices x 56 B + 6 indices na CPU.
//  - Quad unitario (4 vertices + 6 indices) e buffer de indices de instancia (0..N-1) ficam estaticos na GPU.
//  - Recorte arredondado via ClipVolumeGPU (32 B) no Pixel Shader evita trocas de scissor entre lotes.
//  - Materiais UIMaterialGPU (48 B) e Dual Kawase Backdrop Blur (1/4-res) opcional para FlagBackdropBlur.
//  - Geometria avulsa de triangulos (drawGeometry: gizmos, Canvas) continua no caminho editor_ui em ordem de pintura.

#include "dev_flags.hpp"
#include "spriteui_host.hpp"
#include "ui_retained_cache.hpp"
#include "SpriteUi/Rendering/UIPrimitiveGPU.hpp"
#include "tool/render/pass_cpu_log.hpp"
#include "tool/rhi/rhi.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <future>
#include <iterator>
#include <memory>
#include <numeric>
#include <string>
#include <unordered_map>
#include <vector>

namespace editor::sui {

class UiGpuBackend final : public UiGpuSink {
 public:
  explicit UiGpuBackend(tool::rhi::IDevice& device, std::string shaderDir = "assets/shaders")
      : dev_(device), shaderDir_(std::move(shaderDir)), generation_(++counter()) {
    retain_.setEnabled(!devFlags().uiRetainOff);   // TOOL_UI_RETAIN=0 desliga a UI retida
  }
  ~UiGpuBackend() override { release(); }
  UiGpuBackend(const UiGpuBackend&) = delete;
  UiGpuBackend& operator=(const UiGpuBackend&) = delete;

  bool init() {
    if (ready_) return true;
    if (!dev_.backbuffer().isNull()) backFormat_ = dev_.backbufferFormat();
    else { fail("o dispositivo nao tem swapchain (backbuffer)"); return false; }
    tool::u32 bw = 0, bh = 0;
    dev_.backbufferSize(bw, bh);
    if (bw > 0 && bh > 0) { swapW_ = static_cast<int>(bw); swapH_ = static_cast<int>(bh); }
    const bool gl = dev_.backend() == tool::rhi::Backend::GLES;

    // 1) Pipeline classico (triangulos de drawGeometry + fallback se Uber nao disponivel)
    std::future<void> warmPs;
    if (tool::rhi::ShaderDesc pd; buildShaderDesc(gl, tool::rhi::ShaderStage::Pixel, "PSMain", "editor_ui.ps", "editor_ui.hlsl", pd))
      warmPs = std::async(std::launch::async, [this, pd = std::move(pd)] { dev_.precompileShader(pd); });
    vs_ = loadShader(gl, tool::rhi::ShaderStage::Vertex, "VSMain", "editor_ui.vs", "editor_ui.hlsl");
    if (warmPs.valid()) warmPs.get();
    ps_ = loadShader(gl, tool::rhi::ShaderStage::Pixel, "PSMain", "editor_ui.ps", "editor_ui.hlsl");
    if (vs_.isNull() || ps_.isNull()) { fail("shader editor_ui indisponivel"); return false; }
    pipeBack_ = makePipeline(backFormat_, tool::rhi::Format::D32F, "editor ui (backbuffer)");
    pipeOff_ = makePipeline(tool::rhi::Format::RGBA8, tool::rhi::Format::None, "editor ui (offscreen)");
    if (pipeBack_.isNull() || pipeOff_.isNull()) { fail("pipeline editor_ui falhou"); return false; }
    params_ = dev_.createBuffer({sizeof(Params), tool::rhi::BufferUsage::Uniform, true}, nullptr);
    const std::uint8_t white[4] = {255, 255, 255, 255};
    white_ = dev_.createTexture({1, 1, 1, tool::rhi::Format::RGBA8, false}, white);
    if (params_.isNull() || white_.isNull()) { fail("recursos basicos da UI falharam"); return false; }

    // 2) Pipeline 100% GPU Uber-SDF Instanced (Etapa 1 / Etapa 4)
    initUberPipeline(gl);
    initKawasePipeline(gl);

    ready_ = true;
    return true;
  }

  void setInitialSwapchainSize(int w, int h) {
    if (swapW_ <= 0 || swapH_ <= 0) { swapW_ = std::max(w, 1); swapH_ = std::max(h, 1); }
  }

  // ---- UiGpuSink ----
  [[nodiscard]] std::uint32_t generation() const override { return generation_; }

  bool setSlice(std::uint32_t slice, int w, int h, const std::uint8_t* rgba, bool linear) override {
    if (!ready_ || w <= 0 || h <= 0 || !rgba) return false;
    auto it = slices_.find(slice);
    if (it != slices_.end() && it->second.w == w && it->second.h == h) {
      dev_.updateTexture(it->second.id, rgba, static_cast<tool::u32>(w), static_cast<tool::u32>(h));
      it->second.linear = linear;
      return true;
    }
    const tool::rhi::TextureId t = dev_.createTexture({static_cast<tool::u32>(w), static_cast<tool::u32>(h), 1, tool::rhi::Format::RGBA8, false}, rgba);
    if (t.isNull()) return false;
    if (it != slices_.end()) pendingDestroy_.push_back(it->second.id);
    slices_[slice] = Tex{t, w, h, linear};
    return true;
  }
  [[nodiscard]] bool hasSlice(std::uint32_t slice) const override { return slices_.count(slice) != 0; }

  std::uint32_t createDynamic(int w, int h, const std::uint8_t* rgba) override {
    if (!ready_ || w <= 0 || h <= 0) return 0;
    const tool::rhi::TextureId t = dev_.createTexture({static_cast<tool::u32>(w), static_cast<tool::u32>(h), 1, tool::rhi::Format::RGBA8, false}, rgba);
    if (t.isNull()) return 0;
    const std::uint32_t id = nextDynamic_++;
    dynamic_[id] = Tex{t, w, h, true};
    return id;
  }
  void updateDynamic(std::uint32_t id, const std::uint8_t* rgba) override {
    const auto it = dynamic_.find(id);
    if (it == dynamic_.end() || !rgba) return;
    dev_.updateTexture(it->second.id, rgba, static_cast<tool::u32>(it->second.w), static_cast<tool::u32>(it->second.h));
  }
  void destroyDynamic(std::uint32_t id) override {
    const auto it = dynamic_.find(id);
    if (it == dynamic_.end()) return;
    if (it->second.owned) pendingDestroy_.push_back(it->second.id);
    dynamic_.erase(it);
    for (View& v : views_) if (v.dyn == id) v.dyn = 0;
  }
  std::uint32_t attachExternalTexture(std::uint64_t packedRhiTex, int w, int h) override {
    if (!ready_ || w <= 0 || h <= 0) return 0;
    tool::rhi::TextureId t{static_cast<tool::u32>(packedRhiTex & 0xffffffffull), static_cast<tool::u32>(packedRhiTex >> 32)};
    if (t.isNull()) return 0;
    const std::uint32_t id = nextDynamic_++;
    dynamic_[id] = Tex{t, w, h, true, false, true};
    return id;
  }
  void updateExternalTexture(std::uint32_t id, std::uint64_t packedRhiTex, int w, int h) override {
    const auto it = dynamic_.find(id);
    if (it == dynamic_.end() || it->second.owned) return;
    tool::rhi::TextureId t{static_cast<tool::u32>(packedRhiTex & 0xffffffffull), static_cast<tool::u32>(packedRhiTex >> 32)};
    if (t.isNull()) return;
    it->second.id = t; it->second.w = w; it->second.h = h; it->second.srgb = true;
  }
  bool dynamicSize(std::uint32_t id, int& w, int& h) const override {
    const auto it = dynamic_.find(id);
    if (it == dynamic_.end()) return false;
    w = it->second.w; h = it->second.h;
    return true;
  }

  void bindView(std::uint32_t slot, std::uint32_t id, bool linear) override {
    if (slot < kViewSlots) views_[slot] = View{id, linear};
  }

  // Materiais de efeitos de UI para o quadro atual (0 = sem efeito; indice N referencia materials[N - 1]).
  void setUiMaterials(std::span<const SR::UIMaterialGPU> mats) {
    uberMats_.assign(1, SR::UIMaterialGPU{});   // posicao 0 = neutro
    uberMats_.insert(uberMats_.end(), mats.begin(), mats.end());
  }
  void setFrameTimeSeconds(float t) noexcept { frameTimeSec_ = t; }
  void setCursorLogical(float x, float y) noexcept { cursorX_ = x * scaleX_; cursorY_ = y * scaleY_; }

  // ---- Quadro ----
  void beginFrame(int pxW, int pxH, int logW, int logH) {
    vertices_.clear();
    indices_.clear();
    uberPrims_.clear();
    uberClips_.assign(1, SR::NeutralClipVolume());
    hasBackdropBlur_ = false;
    draws_.clear();
    retain_.beginFrame();
    if (pxW <= 0 || pxH <= 0) return;
    pxW_ = pxW; pxH_ = pxH;
    scaleX_ = logW > 0 ? static_cast<float>(pxW_) / static_cast<float>(logW) : 1.f;
    scaleY_ = logH > 0 ? static_cast<float>(pxH_) / static_cast<float>(logH) : 1.f;
    if (pxW_ != swapW_ || pxH_ != swapH_) {
      dev_.resizeSwapchain(static_cast<tool::u32>(pxW_), static_cast<tool::u32>(pxH_));
      tool::u32 bw = 0, bh = 0;
      dev_.backbufferSize(bw, bh);
      if (bw > 0 && bh > 0) { swapW_ = static_cast<int>(bw); swapH_ = static_cast<int>(bh); }
      else { swapW_ = pxW_; swapH_ = pxH_; }
    }
  }

  bool drawPacket(const SR::FramePacket& packet) override {
    if (!ready_) return false;
    tool::CpuPassScope cpu(&dev_, "ui:packets (total)");
    std::uint64_t seed = 0;
    const std::size_t itemCount = uberReady_ ? packet.uberPrimitives.size() : packet.instances.size();
    const bool retain = retain_.enabled() && itemCount >= kRetainMinInstances;
    resolvePacketTextures(packet, retain, seed);

    if (uberReady_) {
      return drawPacketUber(packet, seed, retain);
    }

    std::uint64_t key = 0;
    if (retain) {
      key = hashFramePacket(packet, buildRetainSeed(seed));
      if (const auto* e = retain_.find(key)) {
        const std::uint32_t vBase = static_cast<std::uint32_t>(vertices_.size());
        const std::uint32_t iBase = static_cast<std::uint32_t>(indices_.size());
        vertices_.insert(vertices_.end(), e->verts.begin(), e->verts.end());
        for (const std::uint32_t i : e->idx) indices_.push_back(vBase + i);
        for (const Draw& d : e->draws) addGeomDrawRange(iBase + d.first, d.count, d.tex, d.sc);
        return true;
      }
    }
    const std::size_t vStart = vertices_.size(), iStart = indices_.size();
    recDraws_.clear();
    vertices_.reserve(vertices_.size() + packet.instances.size() * 4);
    indices_.reserve(indices_.size() + packet.instances.size() * 6);
    for (std::size_t b = 0; b < packet.batches.size(); ++b) {
      const auto& batch = packet.batches[b];
      const BatchTex& bt = batchTex_[b];
      Scissor sc;
      if (!scissorFor(packet, batch.clipIndex, sc)) continue;
      const std::uint32_t first = static_cast<std::uint32_t>(indices_.size());
      for (std::uint32_t i = 0; i < batch.instanceCount; ++i) {
        const auto& inst = packet.instances[batch.firstInstance + i];
        if (inst.tint[3] <= 0.f) continue;
        appendInstance(inst, bt.textured, bt.tex);
      }
      const std::uint32_t count = static_cast<std::uint32_t>(indices_.size()) - first;
      if (count == 0) continue;
      if (retain) recDraws_.push_back(Draw{false, first - static_cast<std::uint32_t>(iStart), count, bt.tex.id, true, sc});
      addGeomDrawRange(first, count, bt.tex.id, sc);
    }
    if (retain && retain_.shouldStore(key)) {
      Retained::Entry e;
      e.verts.assign(vertices_.begin() + static_cast<std::ptrdiff_t>(vStart), vertices_.end());
      e.idx.reserve(indices_.size() - iStart);
      for (std::size_t i = iStart; i < indices_.size(); ++i) e.idx.push_back(indices_[i] - static_cast<std::uint32_t>(vStart));
      e.draws = recDraws_;
      retain_.store(key, std::move(e));
    }
    return true;
  }

  [[nodiscard]] std::uint64_t retainHits() const { return retain_.hits(); }
  [[nodiscard]] std::uint64_t retainMisses() const { return retain_.misses(); }

  bool drawGeometry(const UiVertex* v, int vertexCount, const int* idx, int indexCount, std::uint32_t texture, bool linear,
                    const ToolEngine::SpriteUi::Rendering::ClipRectGPU* clip) override {
    if (!ready_ || !v || vertexCount <= 0) return false;
    Tex tex{white_, 1, 1, false};
    bool textured = false;
    if (texture != 0) {
      const auto it = dynamic_.find(texture);
      if (it != dynamic_.end()) { tex = it->second; tex.linear = linear; textured = true; }
    }
    Scissor sc;
    if (!scissorForClip(clip, sc)) return true;
    const std::uint32_t first = static_cast<std::uint32_t>(indices_.size());
    const std::uint32_t base = static_cast<std::uint32_t>(vertices_.size());
    vertices_.reserve(vertices_.size() + static_cast<std::size_t>(vertexCount));
    indices_.reserve(indices_.size() + static_cast<std::size_t>((idx && indexCount > 0) ? indexCount : vertexCount));
    for (int i = 0; i < vertexCount; ++i) {
      const UiVertex& s = v[i];
      Vtx o{};
      o.pos[0] = s.x * scaleX_; o.pos[1] = s.y * scaleY_;
      o.uv[0] = textured ? s.u * static_cast<float>(tex.w) : 0.5f;
      o.uv[1] = textured ? s.v * static_cast<float>(tex.h) : 0.5f;
      o.tint[0] = s.r * s.a; o.tint[1] = s.g * s.a; o.tint[2] = s.b * s.a; o.tint[3] = s.a;
      o.mode[0] = 0.f;
      o.mode[1] = textured ? ((tex.linear ? 1.f : 0.f) + (tex.srgb ? 2.f : 0.f)) : 0.f;
      vertices_.push_back(o);
    }
    if (idx && indexCount > 0) for (int i = 0; i < indexCount; ++i) indices_.push_back(base + static_cast<std::uint32_t>(idx[i]));
    else for (int i = 0; i + 2 < vertexCount; i += 3) for (int k = 0; k < 3; ++k) indices_.push_back(base + static_cast<std::uint32_t>(i + k));
    addGeomDraw(first, tex.id, sc);
    return true;
  }

  bool flush(float r, float g, float b) {
    if (!ready_) return false;
    if (!uploadBuffers(backFormat_ == tool::rhi::Format::RGBA8_SRGB)) return false;
    recordPass(dev_.backbuffer(), true, r, g, b);
    return true;
  }

  bool captureOffscreen(float r, float g, float b, std::vector<tool::u8>& rgba, tool::u32& w, tool::u32& h) {
    if (!ready_) return false;
    if (off_.isNull() || offW_ != pxW_ || offH_ != pxH_) {
      if (!off_.isNull()) dev_.destroy(off_);
      off_ = dev_.createTexture({static_cast<tool::u32>(pxW_), static_cast<tool::u32>(pxH_), 1, tool::rhi::Format::RGBA8, true}, nullptr);
      offW_ = pxW_; offH_ = pxH_;
      if (off_.isNull()) return false;
    }
    if (!uploadBuffers(false)) return false;
    recordPass(off_, false, r, g, b);
    return dev_.readTexture(off_, rgba, w, h);
  }

  void endFrame() {
    for (const tool::rhi::TextureId& t : pendingDestroy_) if (!t.isNull()) dev_.destroy(t);
    pendingDestroy_.clear();
  }

  [[nodiscard]] std::size_t drawCount() const { return draws_.size(); }
  [[nodiscard]] std::size_t vertexCount() const { return vertices_.size(); }
  [[nodiscard]] std::size_t primitiveCount() const { return uberPrims_.size(); }
  [[nodiscard]] bool usingUber() const noexcept override { return uberReady_; }
  [[nodiscard]] bool usingUberPipeline() const noexcept { return uberReady_; }
  [[nodiscard]] bool usingComputeCull() const noexcept { return false; }

 private:
  struct Vtx {
    float pos[2];
    float uv[2];
    float tint[4];
    float shape[4];
    float mode[2];
  };
  static_assert(sizeof(Vtx) == 56, "Vtx deve bater com o layout do pipeline");
  struct Params { float viewport[2]; float padding[2]; };
  struct UberParams {
    float viewportAndSrgb[4]; // pxW, pxH, scaleX, outToSrgb
    float scaleAndMsdf[4];    // scaleY, msdfPxRange, timeSec, hasBackdropBlur
    float cursor[4]; // cursorX, cursorY, reservado, reservado
  };
  static_assert(sizeof(UberParams) == 48);
  struct KawaseParams { float texelSizeAndOffset[4]; };
  struct BlurVtx { float pos[2]; float uv[2]; };
  struct Tex { tool::rhi::TextureId id; int w = 0, h = 0; bool linear = true; bool owned = true; bool srgb = false; };
  struct View { std::uint32_t dyn = 0; bool linear = true; };
  struct Scissor {
    std::uint32_t x = 0, y = 0, w = 0, h = 0;
    bool operator==(const Scissor&) const = default;
  };
  struct Draw {
    bool uber = false;
    std::uint32_t first = 0, count = 0;
    tool::rhi::TextureId tex;
    bool linear = true;
    Scissor sc;
  };

  struct BatchTex { Tex tex; bool textured = false; };
  using Retained = RetainedUiCache<Vtx, Draw>;
  static constexpr std::size_t kRetainMinInstances = 8;

  static std::uint32_t& counter() { static std::uint32_t c = 0; return c; }

  void fail(const std::string& why) const { tool::debug().report("TOOL-E160", tool::Severity::Error, "UI GPU: " + why); }

  bool buildShaderDesc(bool gl, tool::rhi::ShaderStage stage, const char* entry, const char* glName, const char* hlslName, tool::rhi::ShaderDesc& d) {
    d.stage = stage; d.entry = entry; d.name = glName;
    const std::string path = gl ? shaderDir_ + "/glsl/" + glName + ".430.glsl" : shaderDir_ + "/hlsl/" + hlslName;
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    d.source.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    d.lang = gl ? tool::rhi::ShaderLang::GLSL : tool::rhi::ShaderLang::HLSL;
    if (gl) d.entry = "main";
    d.separateSamplers = !gl;
    return true;
  }
  tool::rhi::ShaderId loadShader(bool gl, tool::rhi::ShaderStage stage, const char* entry, const char* glName, const char* hlslName) {
    tool::rhi::ShaderDesc d;
    if (!buildShaderDesc(gl, stage, entry, glName, hlslName, d)) {
      fail("nao achei shader " + std::string(gl ? glName : hlslName));
      return tool::rhi::ShaderId{};
    }
    return dev_.createShader(d);
  }

  tool::rhi::PipelineId makePipeline(tool::rhi::Format color, tool::rhi::Format depth, const char* name) {
    tool::rhi::PipelineDesc pd;
    pd.vs = vs_; pd.ps = ps_; pd.name = name;
    pd.depthTest = false; pd.depthWrite = false; pd.cull = tool::rhi::CullMode::None;
    pd.blendPremultiplied = true;
    pd.color = color; pd.depth = depth;
    pd.layout = {{2, 0}, {2, 8}, {4, 16}, {4, 32}, {2, 48}};
    pd.vertexStride = sizeof(Vtx);
    pd.uniformNames = {"EditorUiParams"};
    pd.textureNames = {"uiTex"};
    return dev_.createPipeline(pd);
  }

  void initUberPipeline(bool gl) {
    tool::rhi::ShaderDesc vsd, psd;
    if (!buildShaderDesc(gl, tool::rhi::ShaderStage::Vertex, "VSMain", "spriteui_uber.vs", "spriteui_uber.hlsl", vsd) ||
        !buildShaderDesc(gl, tool::rhi::ShaderStage::Pixel, "PSMain", "spriteui_uber.ps", "spriteui_uber.hlsl", psd)) {
      return;
    }
    uberVs_ = dev_.createShader(vsd);
    uberPs_ = dev_.createShader(psd);
    if (uberVs_.isNull() || uberPs_.isNull()) return;

    auto mkUberPipe = [&](tool::rhi::Format color, tool::rhi::Format depth, const char* pname) {
      tool::rhi::PipelineDesc pd;
      pd.vs = uberVs_; pd.ps = uberPs_; pd.name = pname;
      pd.depthTest = false; pd.depthWrite = false; pd.cull = tool::rhi::CullMode::None;
      pd.blendPremultiplied = true;
      pd.color = color; pd.depth = depth;
      pd.layout = {{2, 0}};
      pd.vertexStride = sizeof(float) * 2;
      pd.instanceIndexSlot = true;
      pd.uniformNames = {"UberParams"};
      pd.storageNames = {"UIPrimitives", "ClipVolumes", "UIMaterials"};
      pd.textureNames = {"uiTex", "uiBackdropTex"};
      // Imutaveis: um sampler ligado por desenho gasta o heap de samplers do D3D12 (teto de 2048), e a janela maximizada o esgotava.
      if (!gl) pd.immutableSamplers = {{"UiLinear", {tool::rhi::FilterMode::Bilinear, tool::rhi::AddressMode::Clamp, tool::rhi::AddressMode::Clamp, 1}},
                                       {"UiNearest", {tool::rhi::FilterMode::Nearest, tool::rhi::AddressMode::Clamp, tool::rhi::AddressMode::Clamp, 1}},
                                       {"uiBackdropTex_sampler", {tool::rhi::FilterMode::Bilinear, tool::rhi::AddressMode::Clamp, tool::rhi::AddressMode::Clamp, 1}}};
      return dev_.createPipeline(pd);
    };
    uberPipeBack_ = mkUberPipe(backFormat_, tool::rhi::Format::D32F, "spriteui uber (backbuffer)");
    uberPipeOff_ = mkUberPipe(tool::rhi::Format::RGBA8, tool::rhi::Format::None, "spriteui uber (offscreen)");

    static constexpr float kQuadVerts[8] = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    static constexpr std::uint32_t kQuadIdx[6] = {0, 1, 2, 0, 2, 3};
    unitVb_ = dev_.createBuffer({sizeof(kQuadVerts), tool::rhi::BufferUsage::Vertex, false}, kQuadVerts);
    unitIb_ = dev_.createBuffer({sizeof(kQuadIdx), tool::rhi::BufferUsage::Index, false}, kQuadIdx);
    uberParams_ = dev_.createBuffer({sizeof(UberParams), tool::rhi::BufferUsage::Uniform, true}, nullptr);
    if (gl) {   // nas outras APIs ficam nulos: setTextureSampler liga so a textura
      linSamp_ = dev_.createSampler({tool::rhi::FilterMode::Bilinear, tool::rhi::AddressMode::Clamp, tool::rhi::AddressMode::Clamp, 1});
      ptSamp_ = dev_.createSampler({tool::rhi::FilterMode::Nearest, tool::rhi::AddressMode::Clamp, tool::rhi::AddressMode::Clamp, 1});
    }

    uberReady_ = !uberPipeBack_.isNull() && !uberPipeOff_.isNull() && !unitVb_.isNull() &&
                 !unitIb_.isNull() && !uberParams_.isNull() && (!gl || (!linSamp_.isNull() && !ptSamp_.isNull()));
  }

  void initKawasePipeline(bool gl) {
    tool::rhi::ShaderDesc vsd, psd;
    if (!buildShaderDesc(gl, tool::rhi::ShaderStage::Vertex, "VSMain", "ui_kawase_blur.vs", "ui_kawase_blur.hlsl", vsd) ||
        !buildShaderDesc(gl, tool::rhi::ShaderStage::Pixel, "PSMain", "ui_kawase_blur.ps", "ui_kawase_blur.hlsl", psd)) {
      return;
    }
    kawaseVs_ = dev_.createShader(vsd);
    kawasePs_ = dev_.createShader(psd);
    if (kawaseVs_.isNull() || kawasePs_.isNull()) return;
    tool::rhi::PipelineDesc pd;
    pd.vs = kawaseVs_; pd.ps = kawasePs_; pd.name = "ui kawase blur";
    pd.depthTest = false; pd.depthWrite = false; pd.cull = tool::rhi::CullMode::None;
    pd.color = tool::rhi::Format::RGBA8; pd.depth = tool::rhi::Format::None;
    pd.layout = {{2, 0}, {2, 8}};
    pd.vertexStride = sizeof(BlurVtx);
    pd.uniformNames = {"KawaseParams"};
    pd.textureNames = {"srcTex"};
    if (!gl) pd.immutableSamplers = {{"srcTex_sampler", {tool::rhi::FilterMode::Bilinear, tool::rhi::AddressMode::Clamp, tool::rhi::AddressMode::Clamp, 1}}};
    kawasePipe_ = dev_.createPipeline(pd);
    static constexpr BlurVtx kBlurQuad[4] = {{0.f,0.f,0.f,0.f},{1.f,0.f,1.f,0.f},{1.f,1.f,1.f,1.f},{0.f,1.f,0.f,1.f}};
    kawaseVb_ = dev_.createBuffer({sizeof(kBlurQuad), tool::rhi::BufferUsage::Vertex, false}, kBlurQuad);
    kawaseParams_ = dev_.createBuffer({sizeof(KawaseParams), tool::rhi::BufferUsage::Uniform, true}, nullptr);
    kawaseReady_ = !kawasePipe_.isNull() && !kawaseVb_.isNull() && !kawaseParams_.isNull() && !unitIb_.isNull();
  }

  void resolvePacketTextures(const SR::FramePacket& packet, bool retain, std::uint64_t& seed) {
    batchTex_.resize(packet.batches.size());
    std::uint32_t lastSlice = SR::WhiteTextureSlice;
    bool lastTextured = false, hasLastSlice = false;
    Tex lastTex{white_, 1, 1, false};
    for (std::size_t b = 0; b < packet.batches.size(); ++b) {
      const auto& batch = packet.batches[b];
      BatchTex& bt = batchTex_[b];
      if (hasLastSlice && batch.textureSlice == lastSlice) {
        bt.textured = lastTextured;
        bt.tex = lastTex;
      } else {
        bt.textured = batch.textureSlice != SR::WhiteTextureSlice && resolveSlice(batch.textureSlice, bt.tex);
        if (!bt.textured) bt.tex = Tex{white_, 1, 1, false};
        lastSlice = batch.textureSlice;
        lastTextured = bt.textured;
        lastTex = bt.tex;
        hasLastSlice = true;
      }
      if (retain) {
        seed = hashMixU64(seed, (static_cast<std::uint64_t>(bt.tex.id.index) << 32) | bt.tex.id.generation);
        seed = hashMixU64(seed, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(bt.tex.w)) << 32) | static_cast<std::uint32_t>(bt.tex.h));
        seed = hashMixU64(seed, (bt.textured ? 1u : 0u) | (bt.tex.linear ? 2u : 0u) | (bt.tex.srgb ? 4u : 0u));
      }
    }
  }

  std::uint64_t buildRetainSeed(std::uint64_t seed) const noexcept {
    std::uint32_t sx = 0, sy = 0;
    std::memcpy(&sx, &scaleX_, 4); std::memcpy(&sy, &scaleY_, 4);
    seed = hashMixU64(seed, (static_cast<std::uint64_t>(sx) << 32) | sy);
    seed = hashMixU64(seed, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(pxW_)) << 32) | static_cast<std::uint32_t>(pxH_));
    return hashMixU64(seed, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(swapW_)) << 32) | static_cast<std::uint32_t>(swapH_));
  }

  void replayRetainedUber(const UberEntry& e) {
    const std::uint32_t clipShift = static_cast<std::uint32_t>(uberClips_.size()) - 1u;
    const std::uint32_t primBase = static_cast<std::uint32_t>(uberPrims_.size());
    uberClips_.insert(uberClips_.end(), e.clips.begin(), e.clips.end());
    if (clipShift == 0u) {
      uberPrims_.insert(uberPrims_.end(), e.prims.begin(), e.prims.end());
    } else {
      uberPrims_.reserve(uberPrims_.size() + e.prims.size());
      for (SR::UIPrimitiveGPU prim : e.prims) {
        if (prim.meta[1] != SR::NeutralSlot) prim.meta[1] += clipShift;
        uberPrims_.push_back(prim);
      }
    }
    for (const UberDraw& d : e.draws) {
      const tool::rhi::TextureId tex{static_cast<tool::u32>(d.texPacked >> 32),
                                     static_cast<tool::u32>(d.texPacked & 0xffffffffull)};
      addUberDraw(primBase + d.firstPrim, d.primCount, tex, d.linear);
    }
    if (e.hasBackdropBlur) hasBackdropBlur_ = true;
  }

  void storeRetainedUber(std::uint64_t key, std::size_t clipStart, std::size_t primStart,
                         std::uint32_t clipShift, bool packetBackdropBlur) {
    UberEntry e;
    e.clips.assign(uberClips_.begin() + static_cast<std::ptrdiff_t>(clipStart), uberClips_.end());
    e.prims.assign(uberPrims_.begin() + static_cast<std::ptrdiff_t>(primStart), uberPrims_.end());
    if (clipShift != 0u) {
      for (SR::UIPrimitiveGPU& prim : e.prims) {
        if (prim.meta[1] != SR::NeutralSlot) prim.meta[1] -= clipShift;
      }
    }
    e.draws = recUberDraws_;
    e.hasBackdropBlur = packetBackdropBlur;
    retain_.storeUber(key, std::move(e));
  }

  bool drawPacketUber(const SR::FramePacket& packet, std::uint64_t texSeed, bool retain) {
    if (packet.uberPrimitives.empty()) return true;
    if ((!packet.instances.empty() && packet.uberPrimitives.size() != packet.instances.size()) ||
        packet.clipVolumes.size() != packet.clipRects.size() + 1) {
      fail("FramePacket sem as tabelas do uber-shader (monte com RenderExtractor)");
      return false;
    }
    for (const auto& batch : packet.batches)
      if (batch.materialIndex >= uberMats_.size()) {
        fail("material de UI " + std::to_string(batch.materialIndex) + " fora da tabela (chame setUiMaterials antes)");
        return false;
      }
    std::uint64_t key = 0;
    if (retain) {
      key = hashUberPacket(packet, buildRetainSeed(texSeed));
      if (const auto* e = retain_.findUber(key)) { replayRetainedUber(*e); return true; }
    }
    // Junta os recortes do pacote na tabela do quadro. O neutro (posicao 0) e um so para o quadro inteiro.
    const std::size_t clipStart = uberClips_.size(), primStart = uberPrims_.size();
    const std::uint32_t clipShift = static_cast<std::uint32_t>(clipStart) - 1u;
    uberClips_.reserve(clipStart + packet.clipRects.size());
    if (scaleX_ == 1.f && scaleY_ == 1.f) {
      uberClips_.insert(uberClips_.end(), packet.clipVolumes.begin() + 1, packet.clipVolumes.end());
    } else {
      const float avgScale = 0.5f * (scaleX_ + scaleY_);
      for (std::size_t c = 1; c < packet.clipVolumes.size(); ++c) {
        SR::ClipVolumeGPU scaled = packet.clipVolumes[c];
        scaled.rect[0] *= scaleX_; scaled.rect[1] *= scaleY_;
        scaled.rect[2] *= scaleX_; scaled.rect[3] *= scaleY_;
        for (float& r : scaled.cornerRadii) r *= avgScale;
        uberClips_.push_back(scaled);
      }
    }

    const bool recordRetain = retain && retain_.shouldStore(key);
    recUberDraws_.clear();
    uberPrims_.reserve(primStart + packet.uberPrimitives.size());
    std::uint32_t lastClip = SR::NoClipIndex;
    bool hasLastClip = false, lastScOk = false, packetBackdropBlur = false;
    Scissor lastSc{};
    for (std::size_t b = 0; b < packet.batches.size(); ++b) {
      const auto& batch = packet.batches[b];
      const BatchTex& bt = batchTex_[b];
      if (!hasLastClip || batch.clipIndex != lastClip) {
        lastScOk = scissorFor(packet, batch.clipIndex, lastSc);
        lastClip = batch.clipIndex;
        hasLastClip = true;
      }
      if (!lastScOk) continue;
      const std::uint32_t firstPrim = static_cast<std::uint32_t>(uberPrims_.size());
      const bool linear = bt.textured ? bt.tex.linear : false;
      for (std::uint32_t i = 0; i < batch.instanceCount; ++i) {
        const std::uint32_t idx = batch.firstInstance + i;
        SR::UIPrimitiveGPU prim = packet.uberPrimitives[idx];
        // Compativel com ExtractionTarget::UberPrimitives (instances pode estar vazio).
        if (prim.fillColor0[3] <= 0.f && (prim.meta[3] & (SR::FlagDropShadow | SR::FlagBackdropBlur)) == 0u) continue;
        if (prim.meta[1] != SR::NeutralSlot) prim.meta[1] += clipShift;
        if (bt.textured && !bt.tex.srgb) prim.meta[3] |= SR::FlagSrgbTexture;
        if (linear) prim.meta[3] |= SR::FlagLinearFilter;
        if ((prim.meta[3] & SR::FlagBackdropBlur) != 0u) { hasBackdropBlur_ = true; packetBackdropBlur = true; }
        uberPrims_.push_back(prim);
      }
      const std::uint32_t primCount = static_cast<std::uint32_t>(uberPrims_.size()) - firstPrim;
      if (primCount > 0) {
        if (recordRetain) {
          const std::uint64_t packed = (static_cast<std::uint64_t>(bt.tex.id.index) << 32) | bt.tex.id.generation;
          recUberDraws_.push_back(UberDraw{firstPrim - static_cast<std::uint32_t>(primStart), primCount, packed, linear});
        }
        addUberDraw(firstPrim, primCount, bt.tex.id, linear);
      }
    }
    if (recordRetain) storeRetainedUber(key, clipStart, primStart, clipShift, packetBackdropBlur);
    return true;
  }

  bool resolveSlice(std::uint32_t slice, Tex& out) const {
    if (slice >= kViewSliceBase && slice - kViewSliceBase < kViewSlots) {
      const View& v = views_[slice - kViewSliceBase];
      const auto it = dynamic_.find(v.dyn);
      if (v.dyn == 0 || it == dynamic_.end()) return false;
      out = it->second;
      out.linear = v.linear;
      return true;
    }
    const auto it = slices_.find(slice);
    if (it == slices_.end()) return false;
    out = it->second;
    return true;
  }

  bool scissorFor(const SR::FramePacket& packet, std::uint32_t clipIndex, Scissor& out) const {
    if (clipIndex == SR::NoClipIndex || clipIndex >= packet.clipRects.size()) return scissorForClip(nullptr, out);
    return scissorForClip(&packet.clipRects[clipIndex], out);
  }
  bool scissorForClip(const SR::ClipRectGPU* clip, Scissor& out) const {
    const int maxW = swapW_ > 0 ? std::min(pxW_, swapW_) : pxW_;
    const int maxH = swapH_ > 0 ? std::min(pxH_, swapH_) : pxH_;
    if (maxW <= 0 || maxH <= 0) return false;
    if (!clip) { out = Scissor{0, 0, static_cast<std::uint32_t>(maxW), static_cast<std::uint32_t>(maxH)}; return true; }
    const float x0 = std::clamp(std::floor(std::floor(clip->minX) * scaleX_), 0.f, static_cast<float>(maxW));
    const float y0 = std::clamp(std::floor(std::floor(clip->minY) * scaleY_), 0.f, static_cast<float>(maxH));
    const float x1 = std::clamp(std::ceil(std::ceil(clip->maxX) * scaleX_), 0.f, static_cast<float>(maxW));
    const float y1 = std::clamp(std::ceil(std::ceil(clip->maxY) * scaleY_), 0.f, static_cast<float>(maxH));
    const std::uint32_t ix0 = static_cast<std::uint32_t>(x0);
    const std::uint32_t iy0 = static_cast<std::uint32_t>(y0);
    const std::uint32_t ix1 = static_cast<std::uint32_t>(x1);
    const std::uint32_t iy1 = static_cast<std::uint32_t>(y1);
    if (ix1 <= ix0 || iy1 <= iy0) return false;
    out = Scissor{ix0, iy0, ix1 - ix0, iy1 - iy0};
    return true;
  }

  void appendInstance(const SR::SpriteInstanceGPU& inst, bool textured, const Tex& tex) {
    const float m00 = inst.transformRow0[0], m01 = inst.transformRow0[1], tx = inst.transformRow0[2];
    const float m10 = inst.transformRow1[0], m11 = inst.transformRow1[1], ty = inst.transformRow1[2];
    const float sizeX = (m10 == 0.f) ? std::fabs(m00) : std::sqrt(m00 * m00 + m10 * m10);
    const float sizeY = (m01 == 0.f) ? std::fabs(m11) : std::sqrt(m01 * m01 + m11 * m11);
    const bool rounded = (inst.resourceIds[3] & SR::FlagRoundedPanel) != 0u && inst.transformRow1[3] > 0.f;
    float radius = rounded ? inst.transformRow1[3] : 0.f;
    radius = std::clamp(radius, 0.f, std::max(0.f, std::min(sizeX, sizeY) * 0.5f));
    const SDL_FColor c = SpriteUiSdlRenderer::sdlColor(inst);
    const float tint[4] = {c.r * c.a, c.g * c.a, c.b * c.a, c.a};
    const float s = 0.5f * (scaleX_ + scaleY_);
    static constexpr float corners[4][2] = {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}};
    const std::uint32_t base = static_cast<std::uint32_t>(vertices_.size());
    for (const auto& corner : corners) {
      const float u = corner[0], v = corner[1];
      Vtx o{};
      o.pos[0] = (tx + m00 * u + m01 * v) * scaleX_;
      o.pos[1] = (ty + m10 * u + m11 * v) * scaleY_;
      if (textured) {
        o.uv[0] = (inst.uvRect[0] + u * inst.uvRect[2]) * static_cast<float>(tex.w);
        o.uv[1] = (inst.uvRect[1] + v * inst.uvRect[3]) * static_cast<float>(tex.h);
      } else {
        o.uv[0] = o.uv[1] = 0.5f;
      }
      for (int k = 0; k < 4; ++k) o.tint[k] = tint[k];
      o.shape[0] = (u - 0.5f) * sizeX * s; o.shape[1] = (v - 0.5f) * sizeY * s;
      o.shape[2] = sizeX * 0.5f * s;       o.shape[3] = sizeY * 0.5f * s;
      o.mode[0] = radius * s;
      o.mode[1] = textured ? ((tex.linear ? 1.f : 0.f) + (tex.srgb ? 2.f : 0.f)) : 0.f;
      vertices_.push_back(o);
    }
    indices_.push_back(base); indices_.push_back(base + 1); indices_.push_back(base + 2);
    indices_.push_back(base); indices_.push_back(base + 2); indices_.push_back(base + 3);
  }

  void addUberDraw(std::uint32_t first, std::uint32_t count, const tool::rhi::TextureId& tex, bool linear) {
    if (count == 0) return;
    if (!draws_.empty()) {
      Draw& last = draws_.back();
      if (last.uber && last.tex == tex && last.linear == linear && last.first + last.count == first) {
        last.count += count;
        return;
      }
    }
    draws_.push_back(Draw{true, first, count, tex, linear, {}});
  }
  void addGeomDrawRange(std::uint32_t first, std::uint32_t count, const tool::rhi::TextureId& tex, const Scissor& sc) {
    if (count == 0) return;
    if (!draws_.empty()) {
      Draw& last = draws_.back();
      if (!last.uber && last.tex == tex && last.sc == sc && last.first + last.count == first) { last.count += count; return; }
    }
    draws_.push_back(Draw{false, first, count, tex, true, sc});
  }
  void addGeomDraw(std::uint32_t first, const tool::rhi::TextureId& tex, const Scissor& sc) {
    addGeomDrawRange(first, static_cast<std::uint32_t>(indices_.size()) - first, tex, sc);
  }

  template <typename T>
  bool ensureStorageDynamic(tool::rhi::BufferId& buf, std::size_t& capCount, std::size_t needCount, tool::rhi::BufferUsage usage, const T* data) {
    const std::size_t reqCount = std::max<std::size_t>(needCount, 1u);
    if (buf.isNull() || capCount < reqCount) {
      if (!buf.isNull()) dev_.destroy(buf);
      capCount = std::max<std::size_t>(reqCount + reqCount / 2, 256u);
      buf = dev_.createBuffer({capCount * sizeof(T), usage, true, static_cast<tool::u32>(sizeof(T))}, nullptr);
      if (buf.isNull()) return false;
    }
    if (needCount > 0 && data) dev_.updateBuffer(buf, data, needCount * sizeof(T));
    return true;
  }

  bool uploadBuffers(bool targetIsSrgb) {
    if (!vertices_.empty() && !indices_.empty()) {
      Params p{};
      p.viewport[0] = static_cast<float>(pxW_); p.viewport[1] = static_cast<float>(pxH_);
      dev_.updateBuffer(params_, &p, sizeof(p));

      const std::size_t vbBytes = vertices_.size() * sizeof(Vtx), ibBytes = indices_.size() * sizeof(std::uint32_t);
      if (vb_.isNull() || vbCap_ < vbBytes) {
        if (!vb_.isNull()) dev_.destroy(vb_);
        vbCap_ = std::max<std::size_t>(vbBytes + vbBytes / 2, 256u * 1024u);
        vb_ = dev_.createBuffer({vbCap_, tool::rhi::BufferUsage::Vertex, true}, nullptr);
        if (vb_.isNull()) { fail("vertex buffer falhou"); return false; }
      }
      if (ib_.isNull() || ibCap_ < ibBytes) {
        if (!ib_.isNull()) dev_.destroy(ib_);
        ibCap_ = std::max<std::size_t>(ibBytes + ibBytes / 2, 256u * 1024u);
        ib_ = dev_.createBuffer({ibCap_, tool::rhi::BufferUsage::Index, true}, nullptr);
        if (ib_.isNull()) { fail("index buffer falhou"); return false; }
      }
      dev_.updateBuffer(vb_, vertices_.data(), vbBytes);
      dev_.updateBuffer(ib_, indices_.data(), ibBytes);
    }

    if (uberReady_ && !uberPrims_.empty()) {
      const std::size_t needPrims = uberPrims_.size();
      if (!ensureStorageDynamic(uberPrimBuf_, uberPrimCap_, needPrims, tool::rhi::BufferUsage::Storage, uberPrims_.data())) {
        fail("buffer UIPrimitives falhou");
        return false;
      }
      if (!ensureStorageDynamic(uberClipBuf_, uberClipCap_, uberClips_.size(), tool::rhi::BufferUsage::Storage, uberClips_.data())) {
        fail("buffer ClipVolumes falhou");
        return false;
      }
      if (!ensureStorageDynamic(uberMatBuf_, uberMatCap_, uberMats_.size(), tool::rhi::BufferUsage::Storage, uberMats_.data())) {
        fail("buffer UIMaterials falhou");
        return false;
      }
      if (identityInstBuf_.isNull() || identityCap_ < needPrims) {
        if (!identityInstBuf_.isNull()) dev_.destroy(identityInstBuf_);
        identityCap_ = std::max<std::size_t>(needPrims + needPrims / 2, 512u);
        std::vector<std::uint32_t> ids(identityCap_);
        std::iota(ids.begin(), ids.end(), 0u);
        identityInstBuf_ = dev_.createBuffer({identityCap_ * sizeof(std::uint32_t), tool::rhi::BufferUsage::Vertex, false}, ids.data());
        if (identityInstBuf_.isNull()) { fail("identityInstBuf falhou"); return false; }
      }
      UberParams up{};
      up.viewportAndSrgb[0] = static_cast<float>(pxW_);
      up.viewportAndSrgb[1] = static_cast<float>(pxH_);
      up.viewportAndSrgb[2] = scaleX_;
      up.viewportAndSrgb[3] = targetIsSrgb ? 0.f : 1.f;
      up.scaleAndMsdf[0] = scaleY_;
      up.scaleAndMsdf[1] = 4.0f;
      up.scaleAndMsdf[2] = frameTimeSec_;
      up.scaleAndMsdf[3] = (hasBackdropBlur_ && kawaseReady_) ? 1.f : 0.f;
      up.cursor[0] = cursorX_;
      up.cursor[1] = cursorY_;
      dev_.updateBuffer(uberParams_, &up, sizeof(up));
    }

    return true;
  }

  tool::rhi::TextureId runKawaseIfNeeded(tool::u32 tw, tool::u32 th, bool backbuffer) {
    if (!hasBackdropBlur_ || !kawaseReady_ || tw < 4 || th < 4) return white_;
    tool::rhi::TextureId src{};
    if (backbuffer) {
      if (views_[0].dyn != 0) {
        const auto it = dynamic_.find(views_[0].dyn);
        if (it != dynamic_.end()) src = it->second.id;
      }
      if (src.isNull()) return white_;
    } else {
      src = off_.isNull() ? white_ : off_;
    }
    const tool::u32 kw = std::max(1u, tw / 4u), kh = std::max(1u, th / 4u);
    if (kawaseTexA_.isNull() || kawaseTexB_.isNull() || kawaseW_ != kw || kawaseH_ != kh) {
      if (!kawaseTexA_.isNull()) dev_.destroy(kawaseTexA_);
      if (!kawaseTexB_.isNull()) dev_.destroy(kawaseTexB_);
      // Formatos RGBA8 UNORM (nunca RGBA8_SRGB): quando `src` e RGBA8_SRGB, o sampler decodifica sRGB->linear
      // uma unica vez no downsample e kawaseTexA_/kawaseTexB_ preservam linear sem dupla decodificacao sRGB.
      kawaseTexA_ = dev_.createTexture({kw, kh, 1, tool::rhi::Format::RGBA8, true}, nullptr);
      kawaseTexB_ = dev_.createTexture({kw, kh, 1, tool::rhi::Format::RGBA8, true}, nullptr);
      kawaseW_ = kw; kawaseH_ = kh;
    }
    if (kawaseTexA_.isNull() || kawaseTexB_.isNull()) return white_;
    auto runStep = [&](tool::rhi::TextureId dst, tool::rhi::TextureId stepSrc, float offset, float down) {
      KawaseParams kp{{1.f / static_cast<float>(kw), 1.f / static_cast<float>(kh), offset, down}};
      dev_.updateBuffer(kawaseParams_, &kp, sizeof(kp));
      auto cl = dev_.beginCommands();
      cl->begin(dst, tool::rhi::TextureId{}, 0.f, 0.f, 0.f, 1.f);
      cl->setPipeline(kawasePipe_);
      cl->setVertexBuffer(kawaseVb_);
      cl->setIndexBuffer(unitIb_);
      cl->setUniform(0, kawaseParams_);
      cl->setTextureSampler(0, stepSrc, linSamp_);
      cl->drawIndexed(6, 1);
      cl->end();
      dev_.submit(*cl);
    };
    runStep(kawaseTexA_, src, 1.5f, 1.f);
    runStep(kawaseTexB_, kawaseTexA_, 2.5f, 0.f);
    return kawaseTexB_;
  }

  struct GpuZoneGuard {
    tool::rhi::IDevice* dev = nullptr;
    explicit GpuZoneGuard(tool::rhi::IDevice* d, const char* name)
        : dev(d && d->gpuTimersEnabled() ? d : nullptr) {
      if (dev) dev->gpuZoneBegin(name);
    }
    ~GpuZoneGuard() {
      if (dev) dev->gpuZoneEnd();
    }
    GpuZoneGuard(const GpuZoneGuard&) = delete;
    GpuZoneGuard& operator=(const GpuZoneGuard&) = delete;
  };

  void recordPass(tool::rhi::TextureId target, bool backbuffer, float r, float g, float b) {
    tool::u32 tw = 0, th = 0;
    if (backbuffer) {
      dev_.backbufferSize(tw, th);
      if (tw == 0 || th == 0) {
        tw = static_cast<tool::u32>(std::max(swapW_, 0));
        th = static_cast<tool::u32>(std::max(swapH_, 0));
      }
    } else {
      tw = static_cast<tool::u32>(std::max(offW_, 0));
      th = static_cast<tool::u32>(std::max(offH_, 0));
    }
    // Wrap the active backbuffer UI pass (Kawase backdrop blur + main UI command list) before present().
    const GpuZoneGuard gpuZone(backbuffer && !target.isNull() ? &dev_ : nullptr, "ui");
    const tool::rhi::TextureId backdrop = hasBackdropBlur_ ? runKawaseIfNeeded(tw, th, backbuffer) : white_;

    std::unique_ptr<tool::rhi::ICommandList> cl = dev_.beginCommands();
    cl->begin(target, tool::rhi::TextureId{}, r, g, b, 1.f);
    if (tw > 0 && th > 0 && !draws_.empty()) {
      enum class BoundKind : std::uint8_t { None, Uber, Geom };
      BoundKind bound = BoundKind::None;
      Scissor lastSc{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
      tool::rhi::TextureId lastTex{};
      bool lastLin = true;
      for (const Draw& d : draws_) {
        if (d.uber) {
          if (!uberReady_ || uberPrimBuf_.isNull()) continue;
          if (bound != BoundKind::Uber) {
            cl->setPipeline(backbuffer ? uberPipeBack_ : uberPipeOff_);
            cl->setVertexBuffer(unitVb_);
            cl->setInstanceBuffer(identityInstBuf_);
            cl->setIndexBuffer(unitIb_);
            cl->setUniform(0, uberParams_);
            cl->setStorage(0, uberPrimBuf_);
            cl->setStorage(1, uberClipBuf_);
            cl->setStorage(2, uberMatBuf_);
            cl->setTextureSampler(1, backdrop, linSamp_);
            cl->setScissor(0, 0, tw, th);
            lastSc = Scissor{0, 0, tw, th};
            lastTex = tool::rhi::TextureId{};
            bound = BoundKind::Uber;
          }
          if (d.tex != lastTex || d.linear != lastLin) {
            cl->setTextureSampler(0, d.tex, d.linear ? linSamp_ : ptSamp_);
            lastTex = d.tex;
            lastLin = d.linear;
          }
          cl->drawIndexed(6, d.count, d.first);
        } else {
          if (vb_.isNull() || ib_.isNull() || d.sc.x >= tw || d.sc.y >= th) continue;
          const std::uint32_t cw = std::min(d.sc.w, tw - d.sc.x);
          const std::uint32_t ch = std::min(d.sc.h, th - d.sc.y);
          if (cw == 0 || ch == 0) continue;
          if (bound != BoundKind::Geom) {
            cl->setPipeline(backbuffer ? pipeBack_ : pipeOff_);
            cl->setVertexBuffer(vb_);
            cl->setIndexBuffer(ib_);
            cl->setUniform(0, params_);
            lastSc = Scissor{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
            lastTex = tool::rhi::TextureId{};
            bound = BoundKind::Geom;
          }
          const Scissor clSc{d.sc.x, d.sc.y, cw, ch};
          if (!(clSc == lastSc)) { cl->setScissor(clSc.x, clSc.y, clSc.w, clSc.h); lastSc = clSc; }
          if (d.tex != lastTex) { cl->setTexture(0, d.tex); lastTex = d.tex; }
          cl->drawIndexedRange(d.first, d.count, 1);
        }
      }
    }
    cl->end();
    dev_.submit(*cl);
  }

  void release() {
    endFrame();
    for (auto& [k, t] : slices_) if (!t.id.isNull()) dev_.destroy(t.id);
    for (auto& [k, t] : dynamic_) if (t.owned && !t.id.isNull()) dev_.destroy(t.id);
    slices_.clear();
    dynamic_.clear();
    for (tool::Handle* h : {
             &vb_, &ib_, &params_, &white_, &off_, &pipeBack_, &pipeOff_, &vs_, &ps_,
             &unitVb_, &unitIb_, &identityInstBuf_, &uberParams_, &uberPrimBuf_, &uberClipBuf_, &uberMatBuf_,
             &uberPipeBack_, &uberPipeOff_, &uberVs_, &uberPs_, &linSamp_, &ptSamp_,
             &kawaseVb_, &kawaseParams_, &kawaseTexA_, &kawaseTexB_, &kawasePipe_, &kawaseVs_, &kawasePs_}) {
      if (!h->isNull()) dev_.destroy(*h);
      *h = tool::Handle{};
    }
    ready_ = false;
    uberReady_ = false;
    kawaseReady_ = false;
    kawaseW_ = 0;
    kawaseH_ = 0;
  }

  tool::rhi::IDevice& dev_;
  std::string shaderDir_;
  std::uint32_t generation_ = 0;
  bool ready_ = false;
  bool uberReady_ = false;
  bool kawaseReady_ = false;
  bool hasBackdropBlur_ = false;
  tool::rhi::Format backFormat_ = tool::rhi::Format::RGBA8;
  tool::rhi::ShaderId vs_, ps_;
  tool::rhi::PipelineId pipeBack_, pipeOff_;
  tool::rhi::BufferId vb_, ib_, params_;
  tool::rhi::TextureId white_, off_;
  tool::rhi::ShaderId uberVs_, uberPs_, kawaseVs_, kawasePs_;
  tool::rhi::PipelineId uberPipeBack_, uberPipeOff_, kawasePipe_;
  tool::rhi::BufferId unitVb_, unitIb_, identityInstBuf_, uberParams_, uberPrimBuf_, uberClipBuf_, uberMatBuf_,
      kawaseVb_, kawaseParams_;
  tool::rhi::SamplerId linSamp_, ptSamp_;
  tool::rhi::TextureId kawaseTexA_, kawaseTexB_;
  tool::u32 kawaseW_ = 0, kawaseH_ = 0;
  std::size_t vbCap_ = 0, ibCap_ = 0;
  std::size_t uberPrimCap_ = 0, uberClipCap_ = 0, uberMatCap_ = 0, identityCap_ = 0;
  int offW_ = 0, offH_ = 0;
  float frameTimeSec_ = 0.f, cursorX_ = 0.f, cursorY_ = 0.f;
  std::unordered_map<std::uint32_t, Tex> slices_;
  std::unordered_map<std::uint32_t, Tex> dynamic_;
  std::uint32_t nextDynamic_ = 1;
  View views_[kViewSlots];
  std::vector<tool::rhi::TextureId> pendingDestroy_;
  // quadro
  std::vector<Vtx> vertices_;
  std::vector<std::uint32_t> indices_;
  std::vector<SR::UIPrimitiveGPU> uberPrims_;
  // Tabelas lidas pelo shader: a posicao 0 e sempre o registro neutro (contrato em SpriteUi/Rendering/UIPrimitiveGPU.hpp).
  std::vector<SR::ClipVolumeGPU> uberClips_{SR::NeutralClipVolume()};
  std::vector<SR::UIMaterialGPU> uberMats_{SR::UIMaterialGPU{}};
  std::vector<Draw> draws_;
  Retained retain_;
  std::vector<BatchTex> batchTex_;
  std::vector<Draw> recDraws_;
  std::vector<UberDraw> recUberDraws_;
  int pxW_ = 1, pxH_ = 1, swapW_ = 0, swapH_ = 0;
  float scaleX_ = 1.f, scaleY_ = 1.f;
};

}  // namespace editor::sui
