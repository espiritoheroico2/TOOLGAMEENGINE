// ToolEngine - Armazem coeso de shaders, pipelines, constant buffers e samplers do GpuRenderer.
#pragma once
#include "tool/render/gpu_renderer_types.hpp"

#include <array>

namespace tool {

// Reune os handles de pipeline/shader/CB criados na inicializacao para reduzir campos diretos em GpuRenderer
// e centralizar a destruicao em release().
struct GpuPipelineStore {
  // Core / PBR / Shadow / Prepass / Skybox / BRDF / Samplers
  rhi::ShaderId vs, ps, legacyVs, legacyPs, shVs, shPs, ptVs, ptPs, pointClearPs, preVs, prePs, fsVs;
  rhi::PipelineId pipe, pipeDs, transPipe, transPipeDs, shPipe, shDsPipe, ptPipe, pointClearPipe, prePipe;
  rhi::BufferId fsVb, fsIb, frameCb, objCb, shCb, csmCb, iblCb, pointCb, sssProfilesBuf;
  rhi::TextureId brdfTex, white, giZero;
  std::array<rhi::SamplerId, 7> filterSamplers{};
  rhi::ShaderId skyPs;
  rhi::PipelineId skyPipe;
  rhi::BufferId skyCb;

  // Entity Manager
  rhi::ShaderId vsEm, preVsEm, shVsEm, ptVsEm;
  rhi::PipelineId pipeEm, pipeEmDs, preEmPipe, shEmPipe, shEmDsPipe, ptEmPipe;

  // Vetores de movimento e FSR 4 depth/copy
  rhi::ShaderId mvVs, mvPs, mvVsObj, mvPsObj, mvDepthPs, mvCopyPs;
  rhi::PipelineId mvCamPipe, mvObjPipe, mvDepthPipe, mvCopyPipe;
  rhi::BufferId mvCb;

  // Espelho planar
  rhi::ShaderId mirrorVs, mirrorPs;
  rhi::PipelineId mirrorPipe;

  // Culling GPU e movimento persistente
  rhi::ShaderId cullCs, motionCs;
  rhi::PipelineId cullPipe, motionPipe;
  rhi::BufferId cullCb, motionCb;

  // Oclusao GPU (Hi-Z)
  rhi::ShaderId occVs, occPs, hizPs, occCs, occVsEm, occCsEm;
  rhi::PipelineId occDepthPipe, occDepthEmPipe, hizPipe, occPipe, occEmPipe;
  rhi::BufferId occCb, occBatchCb;
  std::array<rhi::BufferId, kHizMaxLevels> hizCb{};

  // Ray tracing (SunVis, RtRefl, LightPrism RT e acumulacao temporal)
  rhi::ShaderId sunVisCs, sunVisCopyPs, rtReflCs, rtReflCompPs, lpRtCs, rtAccumCs;
  rhi::PipelineId sunVisPipe, sunVisCopyPipe, rtReflPipe, rtReflCompPipe, lpRtPipe, rtAccumPipe;
  rhi::BufferId sunVisCb, rtReflCb, rtAccumCb;

  // Deferred Shading
  rhi::ShaderId defGbufVs, defGbufVsEm, defGbufPs, defLightPs;
  rhi::PipelineId defGbufPipe, defGbufDsPipe, defGbufEmPipe, defGbufEmDsPipe, defLightPipe;
  rhi::BufferId defFrameCb;

  // Destroi todos os handles RHI armazenados e zera os IDs para permitir reinicializacao segura.
  void release(rhi::IDevice& dev) {
    for (auto& s : filterSamplers) if (!s.isNull()) { dev.destroy(s); s = kNullHandle; }
    for (auto* t : {&brdfTex, &white, &giZero}) if (!t->isNull()) { dev.destroy(*t); *t = kNullHandle; }
    for (auto* h : {&vs, &ps, &legacyVs, &legacyPs, &shVs, &shPs, &ptVs, &ptPs, &pointClearPs, &preVs, &prePs, &fsVs,
                    &skyPs, &vsEm, &preVsEm, &shVsEm, &ptVsEm, &mvVs, &mvPs, &mvVsObj, &mvPsObj, &mvDepthPs, &mvCopyPs,
                    &mirrorVs, &mirrorPs, &cullCs, &motionCs, &occVs, &occPs, &hizPs, &occCs, &occVsEm, &occCsEm,
                    &sunVisCs, &sunVisCopyPs, &rtReflCs, &rtReflCompPs, &lpRtCs, &rtAccumCs,
                    &defGbufVs, &defGbufVsEm, &defGbufPs, &defLightPs}) {
      if (!h->isNull()) { dev.destroy(*h); *h = kNullHandle; }
    }
    for (auto* h : {&pipe, &pipeDs, &transPipe, &transPipeDs, &shPipe, &shDsPipe, &ptPipe, &pointClearPipe, &prePipe,
                    &skyPipe, &pipeEm, &pipeEmDs, &preEmPipe, &shEmPipe, &shEmDsPipe, &ptEmPipe,
                    &mvCamPipe, &mvObjPipe, &mvDepthPipe, &mvCopyPipe, &mirrorPipe, &cullPipe, &motionPipe,
                    &occDepthPipe, &occDepthEmPipe, &hizPipe, &occPipe, &occEmPipe,
                    &sunVisPipe, &sunVisCopyPipe, &rtReflPipe, &rtReflCompPipe, &lpRtPipe, &rtAccumPipe,
                    &defGbufPipe, &defGbufDsPipe, &defGbufEmPipe, &defGbufEmDsPipe, &defLightPipe}) {
      if (!h->isNull()) { dev.destroy(*h); *h = kNullHandle; }
    }
    for (auto* h : {&fsVb, &fsIb, &frameCb, &objCb, &shCb, &csmCb, &iblCb, &pointCb, &sssProfilesBuf,
                    &skyCb, &mvCb, &cullCb, &motionCb, &occCb, &occBatchCb,
                    &sunVisCb, &rtReflCb, &rtAccumCb, &defFrameCb}) {
      if (!h->isNull()) { dev.destroy(*h); *h = kNullHandle; }
    }
    for (auto& h : hizCb) if (!h.isNull()) { dev.destroy(h); h = kNullHandle; }
  }
};

} // namespace tool
