// GI por sondas na GPU (LP-GI 2.0): traca raios das sondas, mistura nos atlas e le a grade em meia resolucao.
// Dono dos shaders, pipelines, atlas e buffers das duas cascatas; a cena, o GBuf e os alvos de tela sao do renderer.
#pragma once
#include <array>
#include <string>
#include <vector>

#include "LightPrism/Rt/DdgiVolume.hpp"
#include "tool/math/math.hpp"
#include "tool/render/ddgi_budget.hpp"
#include "tool/render/pass_common.hpp"

namespace tool::render {

class DdgiPass {
public:
  struct Settings {
    bool enabled = false, dualCascade = true, multiBounce = true;
    int gridPreset = 0;
    f32 intensity = 1.f, minAmbient = 0.2f;
    f32 spacingNear = 1.5f, spacingFar = 4.5f;
    u32 raysPerProbe = 64;
    u32 budget = 96;                              // sondas pedidas por quadro
    u32 frameRays = kDdgiDefaultFrameRays;        // teto de raios por quadro: e ele que limita o custo
    f32 hysteresis = 0.95f, normalBiasScale = 1.f, viewBiasScale = 0.8f, visSharpness = 50.f, contactGi = 0.f;
    Vec3 skyZenith{0.25f, 0.38f, 0.60f}, skyHorizon{0.55f, 0.65f, 0.75f}, skyGround{0.12f, 0.11f, 0.10f};
    Vec3 sunToLight{0.f, 1.f, 0.f}, sunIrradiance{0.f, 0.f, 0.f};
    bool hasSun = false;
    Vec3 focusPos{0.f, 0.f, 0.f};
    bool hasFocusPos = false;
  };
  // HLSL ja com os includes. `traceRays` vazio = sem o caminho por hardware.
  struct Sources { std::string clear, trace, traceRays, relocate, blendIrradiance, blendDistance, sample; };
  // Luzes e um dos dois conjuntos: BVH de dois niveis (software) ou `tlas` + `rayInstances` (hardware, que tem prioridade).
  struct Scene {
    rhi::BufferId points, spots, tlasNodes, bvhNodes, bvhVerts, instances, rayInstances, rayNormals;
    rhi::AccelId tlas;
    u32 pointCount = 0, spotCount = 0, tlasNodeCount = 0;
    bool hardware() const { return !tlas.isNull() && !rayInstances.isNull() && !rayNormals.isNull(); }
    bool software() const { return !tlasNodes.isNull() && !bvhNodes.isNull() && !bvhVerts.isNull() && !instances.isNull(); }
    bool valid() const { return !points.isNull() && !spots.isNull() && (hardware() || software()); }
  };
  struct View { const Mat4& view; const Mat4& proj; Vec3 eye; u32 width, height; f32 weight; u64 frame; rhi::TextureId gbuf; };   // weight = 1 - sonda indireta

  void init(rhi::IDevice& dev, const Sources& src, rhi::ShaderId fullscreenVs, const MakeShader& makeShader);
  void release(rhi::IDevice& dev);
  bool ready() const { return ready_; }
  bool hardwareReady() const { return initialized_ ? !traceRaysPipe_.isNull() : hasHardwareSrc_; }

  void configure(const Settings& s) { settings_ = s; }
  void suspend() { settings_.enabled = false; }   // so neste quadro: o proximo configure religa
  const Settings& settings() const { return settings_; }
  bool wanted() const { return settings_.enabled && ready_; }
  bool warmingUp() const;   // ainda ha sonda sem dado: quem desenha sob demanda precisa pedir mais quadros

  // Cascata proxima, para o desenho de depuracao.
  Vec3 nearOrigin() const;
  f32 nearSpacing() const { return cascades_[0].initialized ? cascades_[0].state.Desc().spacing : settings_.spacingNear; }
  DdgiGridDim nearDim() const;

  // Atualiza as sondas e escreve a luz indireta em `half`. False = falta memoria ou cena; nada foi escrito.
  bool run(rhi::IDevice& dev, const Scene& scene, const View& view, rhi::TextureId half, const FullscreenTriangle& tri, PassStats* stat = nullptr);
  // Borra `half` (`blur` = rascunho do mesmo tamanho; nulo = sem borrao) e amplia para `full`.
  void resolve(rhi::IDevice& dev, rhi::TextureId gbuf, rhi::TextureId half, rhi::TextureId blur, rhi::TextureId full, const FullscreenTriangle& tri, PassStats* stat = nullptr);

private:
  using Desc = LightPrism::Rt::DdgiVolumeDesc;
  struct Cascade {
    LightPrism::Rt::DdgiVolumeState state;
    rhi::TextureId irrAtlas, distAtlas;
    rhi::BufferId probeStateBuf, probeListBuf, probeListCb, rayOutBuf, cb, recycledBuf, clearCb;
    u32 stateCap = 0, listCap = 0, rayCap = 0, recycledCap = 0;
    u32 irrW = 0, irrH = 0, distW = 0, distH = 0;
    bool initialized = false;
  };

  Desc makeDesc(f32 spacing) const;
  bool ensureInitialized(rhi::IDevice& dev);
  bool prepare(rhi::IDevice& dev, Cascade& c, const Desc& desc, const LightPrism::Vec3& focus);
  bool createAtlases(rhi::IDevice& dev, Cascade& c);
  bool uploadClearList(rhi::IDevice& dev, Cascade& c, const Desc& desc, const std::vector<u32>& slots);
  void recordClear(rhi::ICommandList& cl, const Cascade& c, u32 count) const;
  void recordTrace(rhi::ICommandList& cl, const Cascade& c, const Scene& scene) const;
  bool uploadProbes(rhi::IDevice& dev, Cascade& c, const Desc& desc, const Scene& scene, u32 count);
  // `maxRays` 0 = teto das configuracoes.
  void update(rhi::IDevice& dev, Cascade& c, const Desc& desc, const Scene& scene, u32 budget, u32 maxRays = 0u);
  void updateAll(rhi::IDevice& dev, const Desc& nearDesc, const Desc& farDesc, const Scene& scene, u64 frame);
  void uploadSample(rhi::IDevice& dev, const View& v, const Desc& nearDesc, const Desc& farDesc);

  bool ready_ = false;
  bool initialized_ = false;
  bool hasHardwareSrc_ = false;
  Sources pendingSrc_;
  rhi::ShaderId fullscreenVs_;
  Settings settings_;
  std::array<Cascade, 2> cascades_;
  rhi::ShaderId clearCs_, traceCs_, traceRaysCs_, relocCs_, blendIrrCs_, blendDistCs_, samplePs_, blurHPs_, blurVPs_, upPs_;
  rhi::PipelineId clearPipe_, tracePipe_, traceRaysPipe_, relocPipe_, blendIrrPipe_, blendDistPipe_, samplePipe_, blurHPipe_, blurVPipe_, upPipe_;
  rhi::BufferId sampleCb_;
  std::vector<u32> packed_, toroidal_;   // rascunho da lista de sondas do quadro
};

}  // namespace tool::render
