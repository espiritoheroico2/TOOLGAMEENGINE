// ToolEngine - Inicializacao, aquecimento de shaders e liberacao de pipelines do GpuRenderer.
#include "tool/render/gpu_renderer.hpp"

namespace tool {

static rhi::ShaderId makeRendererShader(rhi::IDevice& dev, const std::string& shaderDir, bool gl, rhi::ShaderDesc d) {
  if (!gl) return dev.createShader(d);
  std::ifstream in(shaderDir + "/glsl/" + d.name + ".430.glsl", std::ios::binary);
  if (!in) debug().report("TOOL-E140", Severity::Error, "nao achei o GLSL '" + d.name + ".430.glsl' em " + shaderDir + "/glsl");
  d.source.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  d.lang = rhi::ShaderLang::GLSL;
  d.entry = "main";
  return dev.createShader(d);
}

void GpuRenderer::initGlSamplers(rhi::IDevice& dev) {
  debug().report("TOOL-W142", Severity::Warning, "OpenGL: modo de compatibilidade (GLSL 430 gerado de HLSL, sem ray tracing nem tempo de GPU). Prefira Vulkan ou D3D12 para a versao final.");
  using rhi::FilterMode;
  using rhi::AddressMode;
  const rhi::SamplerDesc descs[7] = {
    {FilterMode::Nearest, AddressMode::Wrap, AddressMode::Wrap, 1},
    {FilterMode::Bilinear, AddressMode::Wrap, AddressMode::Wrap, 1},
    {FilterMode::Trilinear, AddressMode::Wrap, AddressMode::Wrap, 1},
    {FilterMode::Anisotropic, AddressMode::Wrap, AddressMode::Wrap, 2},
    {FilterMode::Anisotropic, AddressMode::Wrap, AddressMode::Wrap, 4},
    {FilterMode::Anisotropic, AddressMode::Wrap, AddressMode::Wrap, 8},
    {FilterMode::Anisotropic, AddressMode::Wrap, AddressMode::Wrap, 16},
  };
  for (size_t i = 0; i < 7; ++i) pipes_.filterSamplers[i] = dev.createSampler(descs[i]);
}

bool GpuRenderer::initCoreAndShadowPipelines(rhi::IDevice& dev, const std::string& shaderDir, const std::string& hlslDir, bool gl,
                                              std::string& pbrSrc, std::string& shSrc, std::string& shpSrc, std::string& prepassSrc) {
  std::string shClear;
  if (!loadHlsl(hlslDir, "pbr.hlsl", pbrSrc) || !loadHlsl(hlslDir, "shadow.hlsl", shSrc) ||
      !loadHlsl(hlslDir, "prepass.hlsl", prepassSrc) || !loadHlsl(hlslDir, "shadow_point.hlsl", shpSrc) ||
      !loadHlsl(hlslDir, "shadow_clear.hlsl", shClear)) {
    debug().report("TOOL-E140", Severity::Error, "nao achei shaders base (pbr/shadow/prepass) em " + hlslDir);
    return false;
  }
  rhi::ShaderDesc vs; vs.stage = rhi::ShaderStage::Vertex; vs.entry = "VSMain"; vs.name = "pbr.vs"; vs.source = pbrSrc; vs.separateSamplers = !gl;
  rhi::ShaderDesc ps; ps.stage = rhi::ShaderStage::Pixel; ps.entry = "PSMain"; ps.name = "pbr.ps"; ps.source = pbrSrc; ps.separateSamplers = !gl;
  pipes_.vs = makeRendererShader(dev, shaderDir, gl, vs);
  pipes_.ps = makeRendererShader(dev, shaderDir, gl, ps);
  reversedZ_ = dev.capabilities().supportsReversedZ;
  normalSlot_ = true;
  colorFmt_ = rhi::Format::RGBA8_SRGB;

  rhi::PipelineDesc pd; pd.vs = pipes_.vs; pd.ps = pipes_.ps; pd.name = "pbr"; pd.depthReverse = reversedZ_;
  pd.layout = {{3, 0}, {3, 12}, {2, 24}}; pd.vertexStride = 32; pd.instanceIndexSlot = true;
  pd.uniformNames = pbrUniformNames(); pd.textureNames = pbrTextureNames(normalSlot_); pd.storageNames = pbrStorageNames();
  if (!gl) pd.immutableSamplers = pbrImmutableSamplers();
  pd.color = colorFmt_;
  pipes_.pipe = dev.createPipeline(pd);
  pd.name = "pbr_ds"; pd.cull = rhi::CullMode::None;
  pipes_.pipeDs = dev.createPipeline(pd);

  const rhi::ShaderId emiPs = makeRendererShader(dev, shaderDir, gl, render::EmissionPass::shaderDesc(pbrSrc, ps.separateSamplers));
  emission_.adopt(dev, emiPs, dev.createPipeline(render::EmissionPass::pipelineDesc(pipes_.vs, emiPs, reversedZ_)));

  rhi::PipelineDesc td = pd; td.name = "transparent"; td.cull = rhi::CullMode::Back; td.blend = true; td.depthWrite = false;
  pipes_.transPipe = dev.createPipeline(td);
  td.name = "transparent_ds"; td.cull = rhi::CullMode::None;
  pipes_.transPipeDs = dev.createPipeline(td);

  rhi::ShaderDesc svs = vs, sps = ps; svs.name = "shadow.vs"; sps.name = "shadow.ps"; svs.source = shSrc; sps.source = shSrc;
  pipes_.shVs = makeRendererShader(dev, shaderDir, gl, svs);
  pipes_.shPs = makeRendererShader(dev, shaderDir, gl, sps);
  rhi::PipelineDesc sd; sd.vs = pipes_.shVs; sd.ps = pipes_.shPs; sd.name = "shadow"; sd.color = rhi::Format::R32F; sd.cull = rhi::CullMode::None;
  sd.layout = {{3, 0}}; sd.vertexStride = 32; sd.instanceIndexSlot = true; sd.uniformNames = {"ShadowBuffer"}; sd.storageNames = {"Instances"};
  pipes_.shPipe = dev.createPipeline(sd);
  sd.name = "shadow_ds"; pipes_.shDsPipe = dev.createPipeline(sd);

  rhi::ShaderDesc pvs = svs, pps = sps; pvs.name = "shadowpoint.vs"; pps.name = "shadowpoint.ps"; pvs.source = shpSrc; pps.source = shpSrc;
  pipes_.ptVs = makeRendererShader(dev, shaderDir, gl, pvs);
  pipes_.ptPs = makeRendererShader(dev, shaderDir, gl, pps);
  sd.vs = pipes_.ptVs; sd.ps = pipes_.ptPs; sd.name = "shadowpoint";
  pipes_.ptPipe = dev.createPipeline(sd);

  rhi::ShaderDesc clearPs; clearPs.stage = rhi::ShaderStage::Pixel; clearPs.entry = "PSMain"; clearPs.name = "shadowclear.ps"; clearPs.source = shClear;
  pipes_.pointClearPs = makeRendererShader(dev, shaderDir, gl, clearPs);

  rhi::ShaderDesc pre; pre.stage = rhi::ShaderStage::Vertex; pre.entry = "VSMain"; pre.name = "prepass.vs"; pre.source = prepassSrc;
  rhi::ShaderDesc prePs = pre; prePs.stage = rhi::ShaderStage::Pixel; prePs.entry = "PSMain"; prePs.name = "prepass.ps";
  pipes_.preVs = makeRendererShader(dev, shaderDir, gl, pre);
  pipes_.prePs = makeRendererShader(dev, shaderDir, gl, prePs);
  rhi::PipelineDesc pp; pp.vs = pipes_.preVs; pp.ps = pipes_.prePs; pp.name = "prepass"; pp.depthReverse = reversedZ_;
  pp.layout = {{3, 0}, {3, 12}, {2, 24}}; pp.vertexStride = 32; pp.instanceIndexSlot = true;
  pp.uniformNames = {"FrameBuffer"}; pp.storageNames = {"Instances"}; pp.color = rhi::Format::RGBA16F; pp.cull = rhi::CullMode::Back;
  pipes_.prePipe = dev.createPipeline(pp);
  return true;
}

void GpuRenderer::initEntityManagerPipelines(rhi::IDevice& dev, const std::string& hlslDir, const std::string& pbrSrc,
                                             const std::string& shSrc, const std::string& shpSrc, const std::string& prepassSrc, bool gl) {
  emReady_ = false; emShadowReady_ = false;
  if (gl || !dev.supportsCompute() || !dev.supportsIndirect()) return;
  std::string emSrc;
  if (!loadHlsl(hlslDir, "entity_cull.hlsl", emSrc)) {
    debug().report("TOOL-W148", Severity::Warning, "nao achei entity_cull.hlsl em " + hlslDir + ": Entity Manager na GPU desligado");
    return;
  }
  if (!scene_.init(dev, emSrc)) {
    debug().report("TOOL-W148", Severity::Warning, "Entity Manager na GPU indisponivel; usando o caminho CPU");
    return;
  }
  rhi::ShaderDesc evs; evs.stage = rhi::ShaderStage::Vertex; evs.entry = "VSMainEm"; evs.name = "pbr.vsem"; evs.source = pbrSrc; evs.separateSamplers = true;
  pipes_.vsEm = dev.createShader(evs);
  rhi::ShaderDesc pvs2; pvs2.stage = rhi::ShaderStage::Vertex; pvs2.entry = "VSMainEm"; pvs2.name = "prepass.vsem"; pvs2.source = prepassSrc;
  pipes_.preVsEm = dev.createShader(pvs2);
  if (!pipes_.vsEm.isNull() && !pipes_.preVsEm.isNull()) {
    rhi::PipelineDesc ep; ep.vs = pipes_.vsEm; ep.ps = pipes_.ps; ep.name = "pbr_em"; ep.depthReverse = reversedZ_;
    ep.layout = {{3, 0}, {3, 12}, {2, 24}}; ep.vertexStride = 32; ep.instanceIndexSlot = true;
    ep.uniformNames = pbrUniformNames(); ep.textureNames = pbrTextureNames(normalSlot_);
    ep.storageNames = pbrStorageNames(); ep.storageNames.push_back("VisIdx");
    ep.immutableSamplers = pbrImmutableSamplers(); ep.color = colorFmt_;
    pipes_.pipeEm = dev.createPipeline(ep);
    ep.name = "pbr_em_ds"; ep.cull = rhi::CullMode::None;
    pipes_.pipeEmDs = dev.createPipeline(ep);

    rhi::PipelineDesc epp; epp.vs = pipes_.preVsEm; epp.ps = pipes_.prePs; epp.name = "prepass_em"; epp.depthReverse = reversedZ_;
    epp.layout = {{3, 0}, {3, 12}, {2, 24}}; epp.vertexStride = 32; epp.instanceIndexSlot = true;
    epp.uniformNames = {"FrameBuffer"}; epp.storageNames = {"EmInstances", "VisIdx"};
    epp.color = rhi::Format::RGBA16F; epp.cull = rhi::CullMode::Back;
    pipes_.preEmPipe = dev.createPipeline(epp);
  }
  emReady_ = !pipes_.pipeEm.isNull() && !pipes_.pipeEmDs.isNull() && !pipes_.preEmPipe.isNull();
  if (emReady_) {
    rhi::ShaderDesc svem; svem.stage = rhi::ShaderStage::Vertex; svem.entry = "VSMainEm"; svem.name = "shadow.vsem"; svem.source = shSrc; svem.separateSamplers = true;
    rhi::ShaderDesc pvem = svem; pvem.name = "shadowpoint.vsem"; pvem.source = shpSrc;
    pipes_.shVsEm = dev.createShader(svem); pipes_.ptVsEm = dev.createShader(pvem);
    if (!pipes_.shVsEm.isNull() && !pipes_.ptVsEm.isNull()) {
      rhi::PipelineDesc esd; esd.vs = pipes_.shVsEm; esd.ps = pipes_.shPs; esd.name = "shadow_em"; esd.color = rhi::Format::R32F;
      esd.cull = rhi::CullMode::None; esd.layout = {{3, 0}}; esd.vertexStride = 32; esd.instanceIndexSlot = true;
      esd.uniformNames = {"ShadowBuffer"}; esd.storageNames = {"EmInstances", "VisIdx"};
      pipes_.shEmPipe = dev.createPipeline(esd);
      esd.name = "shadow_em_ds"; pipes_.shEmDsPipe = dev.createPipeline(esd);
      esd.vs = pipes_.ptVsEm; esd.ps = pipes_.ptPs; esd.name = "shadowpoint_em";
      pipes_.ptEmPipe = dev.createPipeline(esd);
    }
    emShadowReady_ = !pipes_.shEmPipe.isNull() && !pipes_.shEmDsPipe.isNull() && !pipes_.ptEmPipe.isNull();
  }
  if (!emReady_) debug().report("TOOL-W148", Severity::Warning, "Entity Manager na GPU indisponivel; usando o caminho CPU");
}

bool GpuRenderer::initGiAndAoPipelines(rhi::IDevice& dev, const std::string& shaderDir, const std::string& hlslDir, bool gl) {
  std::string ssaoSrc;
  if (!loadHlsl(hlslDir, "ssao.hlsl", ssaoSrc)) {
    debug().report("TOOL-E140", Severity::Error, "nao achei ssao.hlsl em " + hlslDir);
    return false;
  }
  auto mk = [&](rhi::ShaderDesc d) { return makeRendererShader(dev, shaderDir, gl, std::move(d)); };
  rhi::ShaderDesc fsv; fsv.stage = rhi::ShaderStage::Vertex; fsv.entry = "VSMain"; fsv.name = "ssao.vs"; fsv.source = ssaoSrc;
  pipes_.fsVs = mk(fsv);
  rhi::PipelineDesc clearDesc; clearDesc.vs = pipes_.fsVs; clearDesc.ps = pipes_.pointClearPs;
  clearDesc.name = "shadowclear"; clearDesc.layout = {{3, 0}}; clearDesc.vertexStride = 12;
  clearDesc.color = rhi::Format::R32F; clearDesc.depthTest = false; clearDesc.depthWrite = false; clearDesc.cull = rhi::CullMode::None;
  pipes_.pointClearPipe = dev.createPipeline(clearDesc);

  aoPass_.initSsao(dev, ssaoSrc, pipes_.fsVs, mk);
  if (!gl) {
    std::string aoSrc;
    if (loadHlsl(hlslDir, "gtao.hlsl", aoSrc)) aoPass_.initGtao(dev, aoSrc, pipes_.fsVs, mk);
    if (!aoPass_.gtaoReady()) debug().report("TOOL-W155", Severity::Warning, "GTAO indisponivel (gtao.hlsl nao carregou ou o pipeline falhou); usando o SSAO");

    if (dev.supportsCompute()) {
      const std::string dir = shaderDir + "/lightprism/Rt/Ddgi2";
      render::DdgiPass::Sources src;
      if (loadHlsl(dir, "DdgiClear.compute.hlsl", src.clear) && loadHlsl(dir, "DdgiTrace.compute.hlsl", src.trace) &&
          loadHlsl(dir, "DdgiRelocateClassify.compute.hlsl", src.relocate) && loadHlsl(dir, "DdgiBlendIrradiance.compute.hlsl", src.blendIrradiance) &&
          loadHlsl(dir, "DdgiBlendDistance.compute.hlsl", src.blendDistance) && loadHlsl(hlslDir, "ddgi_sample.hlsl", src.sample)) {
        const bool rays = (dev.backend() == rhi::Backend::D3D12 || dev.backend() == rhi::Backend::Vulkan) && dev.supportsRayTracing();
        if (rays && !loadHlsl(dir, "DdgiTraceDxr.compute.hlsl", src.traceRays)) src.traceRays.clear();
        ddgi_.init(dev, src, pipes_.fsVs, mk);
      }
      if (!ddgi_.ready()) debug().report("TOOL-W156", Severity::Warning, "GI por sondas indisponivel (shaders em " + dir + "); usando o ambiente uniforme");
    }
  }
  std::string bloomSrc;
  if (!loadHlsl(hlslDir, "bloom.hlsl", bloomSrc)) {
    debug().report("TOOL-E140", Severity::Error, "nao achei bloom.hlsl em " + hlslDir);
    return false;
  }
  bloom_.init(dev, bloomSrc, pipes_.fsVs, colorFmt_, mk);

  // Lazy-init: adia compilacao de ssr.hlsl para o 1o quadro com SSR ativo (BUG-386/050).
  ssrPending_ = std::filesystem::exists(hlslDir + "/ssr.hlsl");
  ssrAttempted_ = false;

  sssProfilesCpu_.fill(SssProfileGPU{});
  pipes_.sssProfilesBuf = dev.createBuffer({64u * sizeof(SssProfileGPU), rhi::BufferUsage::Storage, true, static_cast<u32>(sizeof(SssProfileGPU))}, nullptr);
  if (!pipes_.sssProfilesBuf.isNull()) dev.updateBuffer(pipes_.sssProfilesBuf, sssProfilesCpu_.data(), sssProfilesCpu_.size() * sizeof(SssProfileGPU));
  // Lazy-init: adia compilacao de sss_separable.hlsl para o 1o quadro com SSS ativo (BUG-386/050).
  sssPending_ = !gl && std::filesystem::exists(hlslDir + "/sss_separable.hlsl");
  sssAttempted_ = false;
  return true;
}

void GpuRenderer::ensureSssPass() {
  if (sssAttempted_ || !dev_ || !sssPending_) return;
  sssAttempted_ = true;
  sssPending_ = false;
  std::string sssSrc;
  auto mk = [&](rhi::ShaderDesc d) { return makeRendererShader(*dev_, {}, false, std::move(d)); };
  if (loadHlsl(hlslDir_, "sss_separable.hlsl", sssSrc)) sssPass_.init(*dev_, sssSrc, colorFmt_, reversedZ_, mk);
}

void GpuRenderer::ensureSsrPass() {
  if (ssrAttempted_ || !dev_ || !ssrPending_) return;
  ssrAttempted_ = true;
  ssrPending_ = false;
  const bool gl = dev_->backend() == rhi::Backend::GLES;
  std::string ssrSrc;
  auto mk = [&](rhi::ShaderDesc d) { return makeRendererShader(*dev_, shaderDir_, gl, std::move(d)); };
  if (loadHlsl(hlslDir_, "ssr.hlsl", ssrSrc)) ssrPass_.init(*dev_, ssrSrc, pipes_.fsVs, colorFmt_, mk);
  if (!ssrPass_.ready()) debug().report("TOOL-W150", Severity::Warning, "SSR indisponivel (ssr.hlsl nao carregou ou o pipeline falhou); reflexo desligado");
}

void GpuRenderer::ensureVolumetricPass() {
  if (volAttempted_ || !dev_ || !volPending_) return;
  volAttempted_ = true;
  volPending_ = false;
  const bool gl = dev_->backend() == rhi::Backend::GLES;
  std::string vSrc;
  auto mk = [&](rhi::ShaderDesc d) { return makeRendererShader(*dev_, shaderDir_, gl, std::move(d)); };
  if (loadHlsl(hlslDir_, "volumetric.hlsl", vSrc)) volumetric_.init(*dev_, vSrc, pipes_.fsVs, colorFmt_, mk);
  if (!volumetric_.ready()) debug().report("TOOL-W154", Severity::Warning, "Luz volumetrica indisponivel (volumetric.hlsl nao carregou ou o pipeline falhou); feixes desligados");
}

void GpuRenderer::ensureFsrPass() {
  if (fsrAttempted_ || !dev_ || !fsrPending_) return;
  fsrAttempted_ = true;
  fsrPending_ = false;
  fsrOk_ = fsr_.init(*dev_, hlslDir_, colorFmt_);
  if (!fsrOk_) fsrWhy_ = fsr_.whyNot();
}

void GpuRenderer::initMotionAndMirrorPipelines(rhi::IDevice& dev, const std::string& shaderDir, const std::string& hlslDir, bool gl) {
  auto mk = [&](rhi::ShaderDesc d) { return makeRendererShader(dev, shaderDir, gl, std::move(d)); };
  mvReady_ = false; mvObjReady_ = false;
  std::string mvSrc;
  if (!gl && loadHlsl(hlslDir, "motion.hlsl", mvSrc)) {
    rhi::ShaderDesc d; d.stage = rhi::ShaderStage::Vertex; d.entry = "VSMain"; d.name = "motion.vs"; d.source = mvSrc;
    pipes_.mvVs = mk(d);
    d.stage = rhi::ShaderStage::Pixel; d.entry = "MotionCamMain"; d.name = "motion.ps"; pipes_.mvPs = mk(d);
    rhi::PipelineDesc cp; cp.vs = pipes_.mvVs; cp.ps = pipes_.mvPs; cp.name = "motion_cam"; cp.layout = {{3, 0}}; cp.vertexStride = 12;
    cp.depth = rhi::Format::None; cp.uniformNames = {"MotionCB"}; cp.textureNames = {"GBuf"}; cp.color = rhi::Format::RG16F; cp.cull = rhi::CullMode::None;
    pipes_.mvCamPipe = dev.createPipeline(cp);
    pipes_.mvCb = dev.createBuffer({sizeof(MotionGPU), rhi::BufferUsage::Uniform, true}, nullptr);
    mvReady_ = !pipes_.mvVs.isNull() && !pipes_.mvPs.isNull() && !pipes_.mvCamPipe.isNull() && !pipes_.mvCb.isNull();
    if (mvReady_) {
      rhi::ShaderDesc fd; fd.stage = rhi::ShaderStage::Pixel; fd.entry = "DepthCamMain"; fd.name = "motion.psdepth"; fd.source = mvSrc;
      pipes_.mvDepthPs = mk(fd);
      fd.entry = "CopyMain"; fd.name = "motion.pscopy"; pipes_.mvCopyPs = mk(fd);
      rhi::PipelineDesc dp = cp; dp.ps = pipes_.mvDepthPs; dp.name = "motion_depth"; dp.color = rhi::Format::R32F;
      pipes_.mvDepthPipe = dev.createPipeline(dp);
      rhi::PipelineDesc yp = cp; yp.ps = pipes_.mvCopyPs; yp.name = "motion_copy"; yp.color = colorFmt_;
      pipes_.mvCopyPipe = dev.createPipeline(yp);

      rhi::ShaderDesc o; o.stage = rhi::ShaderStage::Vertex; o.entry = "VSMainObj"; o.name = "motion.vsobj"; o.source = mvSrc;
      pipes_.mvVsObj = mk(o);
      o.stage = rhi::ShaderStage::Pixel; o.entry = "MotionObjMain"; o.name = "motion.psobj"; pipes_.mvPsObj = mk(o);
      rhi::PipelineDesc op; op.vs = pipes_.mvVsObj; op.ps = pipes_.mvPsObj; op.name = "motion_obj"; op.depthReverse = reversedZ_; op.depthWrite = false;
      op.layout = {{3, 0}, {3, 12}, {2, 24}}; op.vertexStride = 32; op.instanceIndexSlot = true; op.uniformNames = {"MotionCB"}; op.storageNames = {"Objs"};
      op.color = rhi::Format::RG16F; op.cull = rhi::CullMode::Back;
      pipes_.mvObjPipe = dev.createPipeline(op);
      mvObjReady_ = !pipes_.mvVsObj.isNull() && !pipes_.mvPsObj.isNull() && !pipes_.mvObjPipe.isNull();
    }
  }

  // Lazy-init: adia compilacao de volumetric.hlsl para o 1o quadro com feixes ativos (BUG-386/050).
  volPending_ = std::filesystem::exists(hlslDir + "/volumetric.hlsl");
  volAttempted_ = false;

  mirrorReady_ = false;
  if (!pipes_.pipeDs.isNull()) {
    std::string mirrorSrc;
    if (loadHlsl(hlslDir, "mirror.hlsl", mirrorSrc)) {
      rhi::ShaderDesc mv; mv.stage = rhi::ShaderStage::Vertex; mv.entry = "VSMain"; mv.name = "mirror.vs"; mv.source = mirrorSrc;
      rhi::ShaderDesc mp = mv; mp.stage = rhi::ShaderStage::Pixel; mp.entry = "MirrorMain"; mp.name = "mirror.ps";
      pipes_.mirrorVs = mk(mv); pipes_.mirrorPs = mk(mp);
      rhi::PipelineDesc mpd; mpd.vs = pipes_.mirrorVs; mpd.ps = pipes_.mirrorPs; mpd.name = "mirror";
      mpd.depthReverse = reversedZ_; mpd.depthWrite = false; mpd.depthTest = true; mpd.blend = true; mpd.cull = rhi::CullMode::None;
      mpd.layout = {{3, 0}, {3, 12}, {2, 24}}; mpd.vertexStride = 32; mpd.uniformNames = {"MirrorCB"}; mpd.textureNames = {"ReflTex"}; mpd.color = colorFmt_;
      pipes_.mirrorPipe = dev.createPipeline(mpd);
      mirrorReady_ = !pipes_.mirrorVs.isNull() && !pipes_.mirrorPs.isNull() && !pipes_.mirrorPipe.isNull();
    }
    if (!mirrorReady_) debug().report("TOOL-W151", Severity::Warning, "espelho planar indisponivel (mirror.hlsl nao carregou ou o pipeline falhou); reflexo de espelho desligado");
  }
}

void GpuRenderer::initScreenFxAndSkyPipelines(rhi::IDevice& dev, const std::string& shaderDir, const std::string& hlslDir, bool gl) {
  auto mk = [&](rhi::ShaderDesc d) { return makeRendererShader(dev, shaderDir, gl, std::move(d)); };
  std::string fxaaSrc, pfSrc, partSrc;
  if ((gl && std::ifstream(shaderDir + "/glsl/fxaa.ps.430.glsl", std::ios::binary)) || (!gl && loadHlsl(hlslDir, "fxaa.hlsl", fxaaSrc))) {
    fxaa_.init(dev, fxaaSrc, pipes_.fsVs, colorFmt_, mk);
  }
  if ((gl && std::ifstream(shaderDir + "/glsl/postfx.ps.430.glsl", std::ios::binary)) || (!gl && loadHlsl(hlslDir, "postfx.hlsl", pfSrc))) {
    postFxPass_.init(dev, pfSrc, pipes_.fsVs, colorFmt_, mk);
  }
  if (!gl && !loadHlsl(hlslDir, "particles.hlsl", partSrc)) {
    debug().report("TOOL-W146", Severity::Warning, "nao achei particles.hlsl em " + hlslDir + ": particulas desligadas");
  } else {
    particles_.init(dev, partSrc, colorFmt_, reversedZ_, mk);
    if (!particles_.ready()) debug().report("TOOL-W146", Severity::Warning, "pipelines de particulas indisponiveis: particulas desligadas");
  }

  skyReady_ = false;
  std::string skySrc;
  const bool haveSky = gl ? static_cast<bool>(std::ifstream(shaderDir + "/glsl/skybox.ps.430.glsl", std::ios::binary)) : loadHlsl(hlslDir, "skybox.hlsl", skySrc);
  if (haveSky) {
    rhi::ShaderDesc sps2; sps2.stage = rhi::ShaderStage::Pixel; sps2.entry = "PSMain"; sps2.name = "skybox.ps"; sps2.source = skySrc;
    pipes_.skyPs = mk(sps2);
    if (!pipes_.skyPs.isNull()) {
      rhi::PipelineDesc k; k.vs = pipes_.fsVs; k.ps = pipes_.skyPs; k.name = "skybox"; k.layout = {{3, 0}}; k.vertexStride = 12;
      k.depth = rhi::Format::None; k.depthTest = false; k.depthWrite = false; k.cull = rhi::CullMode::None;
      k.color = colorFmt_; k.blendUnder = true;
      k.uniformNames = {"SkyCB"}; k.textureNames = {"Face0", "Face1", "Face2", "Face3", "Face4", "Face5"};
      pipes_.skyPipe = dev.createPipeline(k);
    }
    pipes_.skyCb = dev.createBuffer({sizeof(SkyCB), rhi::BufferUsage::Uniform, true}, nullptr);
    skyReady_ = !pipes_.skyPipe.isNull() && !pipes_.skyCb.isNull();
  }
  if (!skyReady_) debug().report("TOOL-I147", Severity::Info, "skybox na GPU indisponivel neste backend: o editor usa o skybox da CPU");
}

void GpuRenderer::initGpuCullPipelines(rhi::IDevice& dev, const std::string& hlslDir, bool gl) {
  if (dev.supportsCompute() && dev.supportsIndirect() && !gl) {
    std::string cullSrc;
    if (loadHlsl(hlslDir, "frustum_cull.hlsl", cullSrc)) {
      rhi::ShaderDesc cs; cs.stage = rhi::ShaderStage::Compute; cs.entry = "CullInstancesCS"; cs.name = "frustum_cull.cs"; cs.source = cullSrc;
      pipes_.cullCs = dev.createShader(cs);
      if (!pipes_.cullCs.isNull()) {
        rhi::PipelineDesc cd2; cd2.cs = pipes_.cullCs; cd2.name = "frustum_cull";
        cd2.uniformNames = {"CullCB"}; cd2.storageNames = {"CullBatches", "SrcInstances"}; cd2.storageRWNames = {"DstInstances", "DrawArgs"};
        pipes_.cullPipe = dev.createPipeline(cd2);
      }
      pipes_.cullCb = dev.createBuffer({sizeof(CullCB), rhi::BufferUsage::Uniform, true}, nullptr);
    }
    if (pipes_.cullPipe.isNull() || pipes_.cullCb.isNull()) debug().report("TOOL-W143", Severity::Warning, "culling de frustum na GPU indisponivel; usando o caminho CPU");

    std::string motionSrc;
    if (loadHlsl(hlslDir, "motion_cull.hlsl", motionSrc)) {
      rhi::ShaderDesc ms; ms.stage = rhi::ShaderStage::Compute; ms.entry = "MotionCullCS"; ms.name = "motion_cull.cs"; ms.source = motionSrc;
      pipes_.motionCs = dev.createShader(ms);
      if (!pipes_.motionCs.isNull()) {
        rhi::PipelineDesc md; md.cs = pipes_.motionCs; md.name = "motion_cull";
        md.uniformNames = {"MotionCullCB"}; md.storageNames = {"CullBatches", "SrcInstances", "Motion"}; md.storageRWNames = {"DstInstances", "DrawArgs"};
        pipes_.motionPipe = dev.createPipeline(md);
      }
      pipes_.motionCb = dev.createBuffer({sizeof(MotionCullCB), rhi::BufferUsage::Uniform, true}, nullptr);
    }
    initOcclusionGpu(dev, hlslDir);
  }
  fsrOk_ = false; fsrWarned_ = false; fsrWhy_.clear();
  fsrPending_ = false; fsrAttempted_ = false;
  if (!gl) {
    fsrPending_ = std::filesystem::exists(hlslDir + "/fsr1.hlsl");
    fsrOk_ = fsrPending_;
    if (!fsrPending_) fsrWhy_ = "nao achei fsr1.hlsl em " + hlslDir;
  } else {
    fsrWhy_ = "OpenGL nao tem o FSR 1";
  }
}

void GpuRenderer::initRtAccumAndDeferred(rhi::IDevice& dev, const std::string& hlslDir, bool gl) {
  rtAccumReady_ = false;
  if (!gl && dev.supportsCompute()) {
    std::string acSrc;
    if (loadHlsl(hlslDir, "rt_accum.hlsl", acSrc)) {
      rhi::ShaderDesc acs; acs.stage = rhi::ShaderStage::Compute; acs.entry = "RtAccumCS"; acs.name = "rt_accum.cs"; acs.source = acSrc;
      pipes_.rtAccumCs = dev.createShader(acs);
      if (!pipes_.rtAccumCs.isNull()) {
        rhi::PipelineDesc acp; acp.cs = pipes_.rtAccumCs; acp.name = "rt_accum";
        acp.uniformNames = {"RtAccumCB"}; acp.textureNames = {"GBuf", "Motion"};
        acp.storageNames = {"Cur", "HistPrev", "MetaPrev"}; acp.storageRWNames = {"HistOut", "MetaOut"};
        pipes_.rtAccumPipe = dev.createPipeline(acp);
      }
      pipes_.rtAccumCb = dev.createBuffer({sizeof(RtAccumCB), rhi::BufferUsage::Uniform, true}, nullptr);
    }
    rtAccumReady_ = !pipes_.rtAccumCs.isNull() && !pipes_.rtAccumPipe.isNull() && !pipes_.rtAccumCb.isNull();
  }

  defReady_ = false; defWarned_ = false;
  std::string dgSrc, dlSrc;
  if (!gl && loadHlsl(hlslDir, "deferred_gbuf.hlsl", dgSrc) && loadHlsl(hlslDir, "deferred_light.hlsl", dlSrc)) {
    rhi::ShaderDesc dvs; dvs.stage = rhi::ShaderStage::Vertex; dvs.entry = "VSMain"; dvs.name = "deferred_gbuf.vs"; dvs.source = dgSrc; dvs.separateSamplers = true;
    rhi::ShaderDesc dps = dvs; dps.stage = rhi::ShaderStage::Pixel; dps.entry = "PSMain"; dps.name = "deferred_gbuf.ps";
    pipes_.defGbufVs = dev.createShader(dvs);
    pipes_.defGbufPs = dev.createShader(dps);
    if (emReady_) {
      rhi::ShaderDesc dvem = dvs; dvem.entry = "VSMainEm"; dvem.name = "deferred_gbuf.vsem";
      pipes_.defGbufVsEm = dev.createShader(dvem);
    }
    rhi::ShaderDesc lps; lps.stage = rhi::ShaderStage::Pixel; lps.entry = "PSMain"; lps.name = "deferred_light.ps"; lps.source = dlSrc; lps.separateSamplers = true;
    pipes_.defLightPs = dev.createShader(lps);

    if (!pipes_.defGbufVs.isNull() && !pipes_.defGbufPs.isNull()) {
      rhi::PipelineDesc dg; dg.vs = pipes_.defGbufVs; dg.ps = pipes_.defGbufPs; dg.name = "deferred_gbuf";
      dg.depthReverse = reversedZ_; dg.depth = rhi::Format::D32F;
      dg.colorFormats = {rhi::Format::RGBA8_SRGB, rhi::Format::RGBA16F, rhi::Format::RGBA16F, rhi::Format::R32F};
      dg.layout = {{3, 0}, {3, 12}, {2, 24}}; dg.vertexStride = 32; dg.instanceIndexSlot = true;
      dg.uniformNames = {"FrameBuffer"}; dg.textureNames = {"AlbedoMap", "NormalMap"}; dg.storageNames = {"Instances"};
      dg.immutableSamplers = pbrImmutableSamplers();
      pipes_.defGbufPipe = dev.createPipeline(dg);
      dg.name = "deferred_gbuf_ds"; dg.cull = rhi::CullMode::None;
      pipes_.defGbufDsPipe = dev.createPipeline(dg);
      if (emReady_ && !pipes_.defGbufVsEm.isNull()) {
        rhi::PipelineDesc dge = dg; dge.vs = pipes_.defGbufVsEm; dge.name = "deferred_gbuf_em"; dge.cull = rhi::CullMode::Back;
        dge.storageNames = {"Instances", "VisIdx"};
        pipes_.defGbufEmPipe = dev.createPipeline(dge);
        dge.name = "deferred_gbuf_em_ds"; dge.cull = rhi::CullMode::None;
        pipes_.defGbufEmDsPipe = dev.createPipeline(dge);
      }
    }
    if (!pipes_.defLightPs.isNull()) {
      rhi::PipelineDesc dl; dl.vs = pipes_.fsVs; dl.ps = pipes_.defLightPs; dl.name = "deferred_light";
      dl.layout = {{3, 0}}; dl.vertexStride = 12; dl.depth = rhi::Format::None; dl.depthTest = false; dl.depthWrite = false; dl.cull = rhi::CullMode::None;
      dl.color = colorFmt_;
      dl.uniformNames = {"DeferredFrameCB", "GlobalLightCB", "SunLightCB", "CsmCB", "IblCB", "ClusterGridCB", "PointShadowCB"};
      dl.storageNames = {"PointLightsBuffer", "SpotLightsBuffer", "LightGrid", "LightIndexList", "SssProfiles"};
      dl.textureNames = {"CsmMap0", "CsmMap1", "CsmMap2", "CsmMap3", "PointShadowMap0", "PointShadowMap1", "PointShadowMap2", "PointShadowMap3",
                         "AoMap", "IblBrdfLut", "SunVisMap", "GiMap", "GBuffer0", "GBuffer1", "GBuffer2", "DepthTex"};
      dl.immutableSamplers = {{"TexBilinear", {rhi::FilterMode::Bilinear, rhi::AddressMode::Wrap, rhi::AddressMode::Wrap, 1}}};
      pipes_.defLightPipe = dev.createPipeline(dl);
    }
    pipes_.defFrameCb = dev.createBuffer({sizeof(DeferredFrameCB), rhi::BufferUsage::Uniform, true}, nullptr);
    defReady_ = !pipes_.defGbufPipe.isNull() && !pipes_.defGbufDsPipe.isNull() && !pipes_.defLightPipe.isNull() && !pipes_.defFrameCb.isNull() &&
                (!emReady_ || (!pipes_.defGbufEmPipe.isNull() && !pipes_.defGbufEmDsPipe.isNull()));
  }
  if (!gl && !defReady_) debug().report("TOOL-W159", Severity::Warning, "Deferred shading indisponivel (deferred_gbuf/deferred_light nao carregou ou pipeline falhou); usando Forward+");
}

bool GpuRenderer::initCommonBuffersAndBrdf(rhi::IDevice& dev) {
  static const float fsTri[9] = {-1.f, -1.f, 0.f, 3.f, -1.f, 0.f, -1.f, 3.f, 0.f};
  static const u32 fsIdx[3] = {0, 1, 2};
  pipes_.fsVb = dev.createBuffer({sizeof fsTri, rhi::BufferUsage::Vertex, false}, fsTri);
  pipes_.fsIb = dev.createBuffer({sizeof fsIdx, rhi::BufferUsage::Index, false}, fsIdx);
  pipes_.frameCb = dev.createBuffer({sizeof(FrameCB), rhi::BufferUsage::Uniform, true}, nullptr);
  pipes_.objCb = dev.createBuffer({sizeof(ObjectCB), rhi::BufferUsage::Uniform, true}, nullptr);
  pipes_.shCb = dev.createBuffer({sizeof(ShadowCB), rhi::BufferUsage::Uniform, true}, nullptr);
  pipes_.csmCb = dev.createBuffer({sizeof(LightPrism::CsmGPU), rhi::BufferUsage::Uniform, true}, nullptr);
  pipes_.iblCb = dev.createBuffer({sizeof(LightPrism::Ibl::IblGPU), rhi::BufferUsage::Uniform, true}, nullptr);
  pipes_.pointCb = dev.createBuffer({sizeof(PointShadowGPU), rhi::BufferUsage::Uniform, true}, nullptr);

  const LightPrism::Ibl::BrdfLut& lut = sharedBrdfLut();
  std::vector<u8> px(size_t(lut.size) * lut.size * 4);
  for (size_t t = 0; t < size_t(lut.size) * lut.size; ++t) {
    auto q = [](float v) { return static_cast<u8>(std::lround(std::clamp(v, 0.f, 1.f) * 255.f)); };
    px[t * 4 + 0] = q(lut.ab[t * 2 + 0]); px[t * 4 + 1] = q(lut.ab[t * 2 + 1]); px[t * 4 + 2] = 0; px[t * 4 + 3] = 255;
  }
  pipes_.brdfTex = dev.createTexture({lut.size, lut.size, 1, rhi::Format::RGBA8, false}, px.data());

  return !pipes_.prePipe.isNull() && aoPass_.ssaoReady() && !pipes_.pointClearPipe.isNull() && !pipes_.fsVb.isNull() &&
         !pipes_.fsIb.isNull() && !pipes_.pipe.isNull() && !pipes_.transPipe.isNull() && !pipes_.shPipe.isNull() &&
         !pipes_.ptPipe.isNull() && !pipes_.frameCb.isNull() && !pipes_.objCb.isNull() && !pipes_.shCb.isNull() &&
         !pipes_.csmCb.isNull() && !pipes_.iblCb.isNull() && !pipes_.pointCb.isNull() && !pipes_.sssProfilesBuf.isNull();
}

bool GpuRenderer::init(rhi::IDevice& dev, std::unique_ptr<LightPrism::IGraphicsDevice> lp, const std::string& shaderDir, u32 w, u32 h) {
  release();
  if (!lp) { debug().report("TOOL-E142", Severity::Error, "dispositivo Light Prism indisponivel (backend sem Diligent)"); return false; }
  dev_ = &dev; lp_ = std::move(lp);
  shaderDir_ = shaderDir;
  hlslDir_ = shaderDir + "/hlsl";
  LightPrism::ClusterSystemDesc cd; cd.shaderDirectory = shaderDir + "/lightprism"; cd.adaptiveIndexBudget = false;
  clusters_ = std::make_unique<LightPrism::ClusterSystem>(cd);

  const bool gl = dev.backend() == rhi::Backend::GLES;
  if (gl) initGlSamplers(dev);

  std::string pbrSrc, shSrc, shpSrc, prepassSrc;
  if (!initCoreAndShadowPipelines(dev, shaderDir, hlslDir_, gl, pbrSrc, shSrc, shpSrc, prepassSrc)) { release(); return false; }
  initEntityManagerPipelines(dev, hlslDir_, pbrSrc, shSrc, shpSrc, prepassSrc, gl);
  if (!initGiAndAoPipelines(dev, shaderDir, hlslDir_, gl)) { release(); return false; }
  initMotionAndMirrorPipelines(dev, shaderDir, hlslDir_, gl);
  initScreenFxAndSkyPipelines(dev, shaderDir, hlslDir_, gl);
  initGpuCullPipelines(dev, hlslDir_, gl);

  sunVisReady_ = false; rtReflReady_ = false; lpRtReady_ = false; rtPipesBuilt_ = false; rtWarmStarted_ = false;
  if (!lazyRt_) buildRtPipelines();

  initRtAccumAndDeferred(dev, hlslDir_, gl);
  if (!initCommonBuffersAndBrdf(dev)) { release(); return false; }
  ensureShadowTargets(64); // marcador ate a cena pedir a resolucao real
  ensurePointTargets(64);
  resize(w, h);
  return !color_.isNull();
}

void GpuRenderer::ensureRtPipelines(bool block) {
  if (!dev_ || rtPipesBuilt_) return;
  if (!rtWarmStarted_) startRtWarm();
  if (rtWarmFut_.valid()) {
    if (!block && rtWarmFut_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    rtWarmFut_.get();
  }
  buildRtPipelines();
}

void GpuRenderer::warmUpForPlay() {
  if (dev_ && lazyRt_ && !rtPipesBuilt_ && !rtWarmStarted_) startRtWarm();
}

void GpuRenderer::startRtWarm() {
  rtWarmStarted_ = true;
  const rhi::RenderCapabilities caps = dev_->capabilities();
  const bool gl = dev_->backend() == rhi::Backend::GLES;
  if (!caps.supportsPersistentPsoCache && dev_->backend() != rhi::Backend::D3D12 && dev_->backend() != rhi::Backend::Vulkan) return;
  struct WarmEntry { const char* file; rhi::ShaderDesc sd; rhi::PipelineDesc pd; bool isCompute = false; };
  std::vector<WarmEntry> v;
  auto addShader = [&](const char* file, rhi::ShaderStage st, const char* entry, const char* name, bool rq) {
    WarmEntry e{file, {}, {}, false};
    e.sd.stage = st; e.sd.entry = entry; e.sd.name = name; e.sd.rayQuery = rq;
    v.push_back(std::move(e));
  };
  auto addCompute = [&](const char* file, const char* entry, const char* name, bool rq, rhi::PipelineDesc pd) {
    WarmEntry e{file, {}, std::move(pd), true};
    e.sd.stage = rhi::ShaderStage::Compute; e.sd.entry = entry; e.sd.name = name; e.sd.rayQuery = rq;
    v.push_back(std::move(e));
  };
  if ((dev_->backend() == rhi::Backend::D3D12 || dev_->backend() == rhi::Backend::Vulkan) && caps.supportsCompute && caps.supportsRayTracing) {
    rhi::PipelineDesc svp; svp.name = "sunvis";
    svp.uniformNames = {"SunCB"}; svp.textureNames = {"GBuf"}; svp.storageRWNames = {"SunVis"}; svp.accelNames = {"SunTlas"};
    addCompute("sunvis.hlsl", "SunVisCS", "sunvis.cs", true, std::move(svp));
    addShader("sunvis_copy.hlsl", rhi::ShaderStage::Pixel, "SunVisCopyPS", "sunvis.copy.ps", false);
    rhi::PipelineDesc rrp; rrp.name = "rt_refl";
    rrp.uniformNames = {"RtReflCB"}; rrp.textureNames = {"GBuf", "Src"}; rrp.storageNames = {"RtInst", "RtLights", "LpEm", "RtTriNormals"};
    rrp.storageRWNames = {"RtReflOut"}; rrp.accelNames = {"SceneTlas"};
    addCompute("rt_refl.hlsl", "RtReflCS", "rt_refl.cs", true, std::move(rrp));
  }
  if (!gl && caps.supportsCompute) {
    rhi::PipelineDesc lpp; lpp.name = "rt_lightprism";
    lpp.uniformNames = {"RtReflCB"}; lpp.textureNames = {"GBuf", "Src"};
    lpp.storageNames = {"BvhNodes", "BvhVerts", "BvhTriMat", "RtLights", "LpEm", "TlasNodes", "BvhInst"};
    lpp.storageRWNames = {"RtReflOut"};
    addCompute("rt_lightprism.hlsl", "RtLightPrismCS", "rt_lightprism.cs", false, std::move(lpp));
    addShader("rt_refl_comp.hlsl", rhi::ShaderStage::Pixel, "RtReflCompPS", "rt_refl_comp.ps", false);
  }
  if (v.empty()) return;
  rhi::IDevice* d = dev_;
  const bool saveDiskCache = caps.supportsPersistentPsoCache;
  std::string hlslDir = hlslDir_;
  rtWarmFut_ = std::async(std::launch::async, [d, saveDiskCache, hlslDir = std::move(hlslDir), v = std::move(v)]() mutable {
    bool any = false;
    for (WarmEntry& e : v) {
      if (!loadHlsl(hlslDir, e.file, e.sd.source)) continue;
      if (e.isCompute) any = d->precompileComputePipeline(e.sd, e.pd) || any;
      else any = d->precompileShader(e.sd) || any;
    }
    if (any && saveDiskCache) d->saveShaderCache();
  });
}

void GpuRenderer::buildSunVisPipeline(rhi::IDevice& dev, const std::string& hlslDir) {
  sunVisReady_ = false;
  std::string svSrc;
  if (!loadHlsl(hlslDir, "sunvis.hlsl", svSrc)) {
    debug().report("TOOL-W152", Severity::Warning, "sombra do sol por raio indisponivel (sunvis.hlsl nao carregou ou o pipeline falhou)");
    return;
  }
  rhi::ShaderDesc sv; sv.stage = rhi::ShaderStage::Compute; sv.entry = "SunVisCS"; sv.name = "sunvis.cs"; sv.source = svSrc; sv.rayQuery = true;
  pipes_.sunVisCs = dev.createShader(sv);
  if (!pipes_.sunVisCs.isNull()) {
    rhi::PipelineDesc svp; svp.cs = pipes_.sunVisCs; svp.name = "sunvis";
    svp.uniformNames = {"SunCB"}; svp.textureNames = {"GBuf"}; svp.storageRWNames = {"SunVis"}; svp.accelNames = {"SunTlas"};
    pipes_.sunVisPipe = dev.createPipeline(svp);
  }
  pipes_.sunVisCb = dev.createBuffer({sizeof(SunVisCB), rhi::BufferUsage::Uniform, true}, nullptr);
  std::string cpSrc;
  if (loadHlsl(hlslDir, "sunvis_copy.hlsl", cpSrc)) {
    rhi::ShaderDesc cps; cps.stage = rhi::ShaderStage::Pixel; cps.entry = "SunVisCopyPS"; cps.name = "sunvis.copy.ps"; cps.source = cpSrc; cps.separateSamplers = true;
    pipes_.sunVisCopyPs = dev.createShader(cps);
  }
  if (!pipes_.sunVisCopyPs.isNull()) {
    rhi::PipelineDesc cpd; cpd.vs = pipes_.fsVs; cpd.ps = pipes_.sunVisCopyPs; cpd.name = "sunvis_copy";
    cpd.layout = {{3, 0}}; cpd.vertexStride = 12; cpd.depth = rhi::Format::None;
    cpd.uniformNames = {"SunCB"}; cpd.textureNames = {"GBuf"}; cpd.storageNames = {"SunVisSrc"}; cpd.color = rhi::Format::R8; cpd.cull = rhi::CullMode::None;
    cpd.immutableSamplers = {{"PointClamp", {rhi::FilterMode::Nearest, rhi::AddressMode::Clamp, rhi::AddressMode::Clamp, 1}}};
    pipes_.sunVisCopyPipe = dev.createPipeline(cpd);
  }
  sunVisReady_ = !pipes_.sunVisCs.isNull() && !pipes_.sunVisPipe.isNull() && !pipes_.sunVisCb.isNull() && !pipes_.sunVisCopyPipe.isNull();
  if (!sunVisReady_) debug().report("TOOL-W152", Severity::Warning, "sombra do sol por raio indisponivel (sunvis.hlsl nao carregou ou o pipeline falhou)");
}

void GpuRenderer::buildRtReflPipeline(rhi::IDevice& dev, const std::string& hlslDir) {
  rtReflReady_ = false;
  std::string rrSrc;
  if (loadHlsl(hlslDir, "rt_refl.hlsl", rrSrc)) {
    rhi::ShaderDesc rrs; rrs.stage = rhi::ShaderStage::Compute; rrs.entry = "RtReflCS"; rrs.name = "rt_refl.cs"; rrs.source = rrSrc; rrs.rayQuery = true;
    pipes_.rtReflCs = dev.createShader(rrs);
    if (!pipes_.rtReflCs.isNull()) {
      rhi::PipelineDesc rrp; rrp.cs = pipes_.rtReflCs; rrp.name = "rt_refl";
      rrp.uniformNames = {"RtReflCB"}; rrp.textureNames = {"GBuf", "Src"}; rrp.storageNames = {"RtInst", "RtLights", "LpEm", "RtTriNormals"};
      rrp.storageRWNames = {"RtReflOut"}; rrp.accelNames = {"SceneTlas"};
      pipes_.rtReflPipe = dev.createPipeline(rrp);
    }
    pipes_.rtReflCb = dev.createBuffer({sizeof(RtReflCB), rhi::BufferUsage::Uniform, true}, nullptr);
    std::string rrcSrc;
    if (loadHlsl(hlslDir, "rt_refl_comp.hlsl", rrcSrc)) {
      rhi::ShaderDesc rrc; rrc.stage = rhi::ShaderStage::Pixel; rrc.entry = "RtReflCompPS"; rrc.name = "rt_refl_comp.ps"; rrc.source = rrcSrc;
      pipes_.rtReflCompPs = dev.createShader(rrc);
    }
    if (!pipes_.rtReflCompPs.isNull()) {
      rhi::PipelineDesc rcpd; rcpd.vs = pipes_.fsVs; rcpd.ps = pipes_.rtReflCompPs; rcpd.name = "rt_refl_comp";
      rcpd.layout = {{3, 0}}; rcpd.vertexStride = 12; rcpd.depth = rhi::Format::None;
      rcpd.uniformNames = {"RtReflCB"}; rcpd.textureNames = {"Src", "GBuf"}; rcpd.storageNames = {"RtReflSrc"};
      rcpd.color = colorFmt_; rcpd.cull = rhi::CullMode::None;
      pipes_.rtReflCompPipe = dev.createPipeline(rcpd);
    }
  }
  rtReflReady_ = !pipes_.rtReflCs.isNull() && !pipes_.rtReflPipe.isNull() && !pipes_.rtReflCb.isNull() && !pipes_.rtReflCompPipe.isNull();
  if (!rtReflReady_) debug().report("TOOL-W153", Severity::Warning, "reflexos por raio na GPU indisponiveis (rt_refl.hlsl nao carregou ou o pipeline falhou)");
}

void GpuRenderer::buildLpRtPipeline(rhi::IDevice& dev, const std::string& hlslDir, bool gl) {
  lpRtReady_ = false;
  if (gl || !dev.supportsCompute()) return;
  std::string lpSrc;
  if (loadHlsl(hlslDir, "rt_lightprism.hlsl", lpSrc)) {
    rhi::ShaderDesc lps; lps.stage = rhi::ShaderStage::Compute; lps.entry = "RtLightPrismCS"; lps.name = "rt_lightprism.cs"; lps.source = lpSrc;
    pipes_.lpRtCs = dev.createShader(lps);
    if (!pipes_.lpRtCs.isNull()) {
      rhi::PipelineDesc lpp; lpp.cs = pipes_.lpRtCs; lpp.name = "rt_lightprism";
      lpp.uniformNames = {"RtReflCB"}; lpp.textureNames = {"GBuf", "Src"};
      lpp.storageNames = {"BvhNodes", "BvhVerts", "BvhTriMat", "RtLights", "LpEm", "TlasNodes", "BvhInst"};
      lpp.storageRWNames = {"RtReflOut"};
      pipes_.lpRtPipe = dev.createPipeline(lpp);
    }
    if (pipes_.rtReflCb.isNull()) pipes_.rtReflCb = dev.createBuffer({sizeof(RtReflCB), rhi::BufferUsage::Uniform, true}, nullptr);
    if (pipes_.rtReflCompPipe.isNull()) {
      std::string rrcSrc;
      if (loadHlsl(hlslDir, "rt_refl_comp.hlsl", rrcSrc)) {
        rhi::ShaderDesc rrc; rrc.stage = rhi::ShaderStage::Pixel; rrc.entry = "RtReflCompPS"; rrc.name = "rt_refl_comp.ps"; rrc.source = rrcSrc;
        pipes_.rtReflCompPs = dev.createShader(rrc);
      }
      if (!pipes_.rtReflCompPs.isNull()) {
        rhi::PipelineDesc rcpd; rcpd.vs = pipes_.fsVs; rcpd.ps = pipes_.rtReflCompPs; rcpd.name = "rt_refl_comp";
        rcpd.layout = {{3, 0}}; rcpd.vertexStride = 12; rcpd.depth = rhi::Format::None;
        rcpd.uniformNames = {"RtReflCB"}; rcpd.textureNames = {"Src", "GBuf"}; rcpd.storageNames = {"RtReflSrc"};
        rcpd.color = colorFmt_; rcpd.cull = rhi::CullMode::None;
        pipes_.rtReflCompPipe = dev.createPipeline(rcpd);
      }
    }
  }
  lpRtReady_ = !pipes_.lpRtCs.isNull() && !pipes_.lpRtPipe.isNull() && !pipes_.rtReflCb.isNull() && !pipes_.rtReflCompPipe.isNull();
  if (!lpRtReady_) debug().report("TOOL-W154", Severity::Warning, "Light Prism RT na GPU indisponivel (rt_lightprism.hlsl nao carregou ou o pipeline falhou)");
}

void GpuRenderer::buildRtPipelines() {
  rtPipesBuilt_ = true;
  rhi::IDevice& dev = *dev_;
  const bool gl = dev.backend() == rhi::Backend::GLES;
  sunVisReady_ = false;
  rtReflReady_ = false;
  if ((dev.backend() == rhi::Backend::D3D12 || dev.backend() == rhi::Backend::Vulkan) && dev.supportsCompute() && dev.supportsRayTracing()) {
    buildSunVisPipeline(dev, hlslDir_);
    buildRtReflPipeline(dev, hlslDir_);
  }
  buildLpRtPipeline(dev, hlslDir_, gl);
  dev.saveShaderCache();
}

void GpuRenderer::initOcclusionEm(rhi::IDevice& dev, const rhi::ShaderDesc& ov, const rhi::ShaderDesc& oc,
                                  const rhi::PipelineDesc& od, const rhi::PipelineDesc& cd) {
  occEmReady_ = false;
  rhi::ShaderDesc ove = ov; ove.entry = "VSMainEm"; ove.name = "occluder.vsem";
  rhi::ShaderDesc oce = oc; oce.entry = "EmOcclusionCullCS"; oce.name = "occlusion_cull_em.cs";
  pipes_.occVsEm = dev.createShader(ove); pipes_.occCsEm = dev.createShader(oce);
  if (!pipes_.occVsEm.isNull() && !pipes_.occCsEm.isNull()) {
    rhi::PipelineDesc ode = od; ode.vs = pipes_.occVsEm; ode.name = "occluder_em";
    ode.instanceIndexSlot = true; ode.storageNames = {"EmInstances", "VisIdx", "EmBounds"};
    pipes_.occDepthEmPipe = dev.createPipeline(ode);
    rhi::PipelineDesc cde = cd; cde.cs = pipes_.occCsEm; cde.name = "occlusion_cull_em";
    cde.storageNames = {"EmGroups", "SrcInstances", "VisIn"};
    cde.storageRWNames = {"ArgsIn", "VisOut", "DrawArgs"};
    pipes_.occEmPipe = dev.createPipeline(cde);
  }
  occEmReady_ = !pipes_.occDepthEmPipe.isNull() && !pipes_.occEmPipe.isNull();
}

void GpuRenderer::initOcclusionGpu(rhi::IDevice& dev, const std::string& hlslDir) {
  occReady_ = false;
  std::string odSrc, hzSrc, ocSrc;
  if (!loadHlsl(hlslDir, "occluder.hlsl", odSrc) || !loadHlsl(hlslDir, "hiz_reduce.hlsl", hzSrc) || !loadHlsl(hlslDir, "occlusion_cull.hlsl", ocSrc)) {
    debug().report("TOOL-W147", Severity::Warning, "shaders de oclusao GPU nao encontrados em " + hlslDir + ": oclusao GPU indisponivel");
    return;
  }
  rhi::ShaderDesc ov; ov.stage = rhi::ShaderStage::Vertex; ov.entry = "VSMain"; ov.name = "occluder.vs"; ov.source = odSrc;
  rhi::ShaderDesc op = ov; op.stage = rhi::ShaderStage::Pixel; op.entry = "PSMain"; op.name = "occluder.ps";
  pipes_.occVs = dev.createShader(ov); pipes_.occPs = dev.createShader(op);
  rhi::ShaderDesc hp; hp.stage = rhi::ShaderStage::Pixel; hp.entry = "HizReduce"; hp.name = "hiz_reduce.ps"; hp.source = hzSrc;
  pipes_.hizPs = dev.createShader(hp);
  rhi::ShaderDesc oc; oc.stage = rhi::ShaderStage::Compute; oc.entry = "OcclusionCullCS"; oc.name = "occlusion_cull.cs"; oc.source = ocSrc;
  pipes_.occCs = dev.createShader(oc);
  if (pipes_.occVs.isNull() || pipes_.occPs.isNull() || pipes_.hizPs.isNull() || pipes_.occCs.isNull() || pipes_.fsVs.isNull()) {
    debug().report("TOOL-W147", Severity::Warning, "falha ao compilar os shaders da oclusao GPU"); return;
  }
  rhi::PipelineDesc od; od.vs = pipes_.occVs; od.ps = pipes_.occPs; od.name = "occluder"; od.depthReverse = reversedZ_;
  od.layout = {{3, 0}, {3, 12}, {2, 24}}; od.vertexStride = 32; od.instanceIndexSlot = true;
  od.uniformNames = {"FrameBuffer", "OccBatchBuffer"}; od.storageNames = {"Instances"}; od.color = rhi::Format::R32F; od.cull = rhi::CullMode::Back;
  pipes_.occDepthPipe = dev.createPipeline(od);
  rhi::PipelineDesc hd; hd.vs = pipes_.fsVs; hd.ps = pipes_.hizPs; hd.name = "hiz_reduce"; hd.layout = {{3, 0}}; hd.vertexStride = 12;
  hd.uniformNames = {"HizCB"}; hd.textureNames = {"Src"}; hd.color = rhi::Format::R32F; hd.depth = rhi::Format::None; hd.cull = rhi::CullMode::None; hd.depthTest = false; hd.depthWrite = false;
  pipes_.hizPipe = dev.createPipeline(hd);
  rhi::PipelineDesc cd; cd.cs = pipes_.occCs; cd.name = "occlusion_cull";
  cd.uniformNames = {"OccCB"}; cd.storageNames = {"CullBatches", "SrcInstances"}; cd.storageRWNames = {"ArgsIn", "DstInstances", "DrawArgs"};
  for (u32 l = 0; l < kHizMaxLevels; ++l) cd.textureNames.push_back("Hiz" + std::to_string(l));
  pipes_.occPipe = dev.createPipeline(cd);
  pipes_.occCb = dev.createBuffer({sizeof(OccCB), rhi::BufferUsage::Uniform, true}, nullptr);
  pipes_.occBatchCb = dev.createBuffer({sizeof(OccBatchCB), rhi::BufferUsage::Uniform, true}, nullptr);
  bool cbs = true;
  for (auto& b : pipes_.hizCb) { b = dev.createBuffer({sizeof(HizCB), rhi::BufferUsage::Uniform, true}, nullptr); cbs = cbs && !b.isNull(); }
  occReady_ = !pipes_.occDepthPipe.isNull() && !pipes_.hizPipe.isNull() && !pipes_.occPipe.isNull() && !pipes_.occCb.isNull() && !pipes_.occBatchCb.isNull() && cbs;
  if (occReady_) initOcclusionEm(dev, ov, oc, od, cd);
  if (!occReady_) debug().report("TOOL-W147", Severity::Warning, "pipelines da oclusao GPU indisponiveis; o editor usa a oclusao por CPU");
}

void GpuRenderer::release() {
  if (!dev_) return;
  if (rtWarmFut_.valid()) rtWarmFut_.wait();   // o std::async nao pode sobreviver ao dispositivo
  if (shWarmFut_.valid()) shWarmFut_.wait();
  shWarmRes_ = 0;
  dev_->dropPrecreatedTextures();
  rtPipesBuilt_ = false; rtWarmStarted_ = false;
  fsr_.release(); fsrOk_ = false; fsrActive_ = false; fsrWant_ = false; fsr4_ = {}; fsr4Use_ = fsr4Wanted_ = fsr4Ran_ = false;
  releaseTargetCaches();
  releaseImports();
  geomCache_.release(*dev_);
  for (auto& [k, t] : targets_) destroyTarget(t);
  targets_.clear(); color_ = depth_ = bloomA_ = bloomB_ = outFull_ = out_ = glow_ = ssr_ = sssMask_ = sssTmp_ = defGbuf0_ = defGbuf1_ = defGbuf2_ = defDepth_ = kNullHandle;
  for (auto& [k, t] : texs_) if (!t.isNull()) dev_->destroy(t);
  texs_.clear();
  clearPersistentScene();
  scene_.release(); em_ = nullptr; emReady_ = false; emShadowReady_ = false; emFrame_ = false; emGroupDraw_.clear(); emGroupSerial_ = ~0ull;
  mvObjCap_ = mvArgsCap_ = 0; mvReady_ = mvObjReady_ = mvActive_ = false; mvTex_ = kNullHandle;
  cullBatchCap_ = compactCap_ = cullArgsCap_ = 0; gpuCullFrame_ = false;
  for (auto& [k, s] : hizSets_) destroyHiz(s);
  hizSets_.clear(); occCompactCap_ = occArgsCap_ = emOccVisCap_ = emOccArgsCap_ = 0; occReady_ = occEmReady_ = gpuOccFrame_ = emOccFrame_ = false;
  drawCompact_ = drawArgs_ = emDrawVis_ = emDrawArgs_ = kNullHandle;
  for (u32 i = 0; i < kMaxMirrors; ++i) {
    for (auto* h : {&reflColor_[i], &reflDepth_[i], &mirrorFrameCb_[i], &mirrorCb_[i], &mirrorInstBuf_[i]}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
    mirrorActive_[i] = false; reflW_[i] = reflH_[i] = 0; mirrorInstCap_[i] = 0;
  }
  mirrorReady_ = false; mirrors_.clear();
  for (auto* h : {&mvObjBuf_, &mvArgsBuf_, &cullBatchBuf_, &compactBuf_, &cullArgsBuf_, &occCompactBuf_, &occArgsBuf_, &emOccVis_, &emOccArgs_,
                  &defFwdInstBuf_, &identityInstBuf_, &instBuf_, &transInstBuf_, &shadowInstBuf_, &prepassInstBuf_, &shDepth_, &pointDepth_,
                  &sunVisBuf_, &rtReflBuf_, &rtInstBuf_, &triNormalsBuf_, &rtLightsBuf_, &lpBvhNodes_, &lpBvhVerts_, &lpBvhMats_, &lpTlasNodes_, &lpInst_, &lpEmBuf_}) {
    if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
  }
  pipes_.release(*dev_);
  aoPass_.release(*dev_); bloom_.release(*dev_); emission_.release(*dev_); fxaa_.release(*dev_); particles_.release(*dev_);
  postFxPass_.release(*dev_); ssrPass_.release(*dev_); sssPass_.release(*dev_); volumetric_.release(*dev_);
  for (auto& v : rtAccum_) { for (int i = 0; i < 2; ++i) for (auto* h : {&v.color[i], &v.meta[i]}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; } v = RtAccumView{}; }
  rtAccumReady_ = false; rtAccumUsed_ = false;
  sunVisReady_ = false; sunVisCap_ = 0; sunTo_ = {0.f, 1.f, 0.f}; sunMaxDist_ = 60.f; rtSunSoftness_ = 0.02f; rtSunSamples_ = 1; sunVisActive_ = false;
  rtReflReady_ = false; rtReflActive_ = false; lpRtReady_ = false; lpRtActive_ = false; lpBvhValid_ = false; lpBvhSig_ = 0; lpEmValid_ = false; lpEmSig_ = 0;
  rtRefl_ = rtAo_ = rtGi_ = rtLocalShadows_ = false;
  triNormals_.reset(); triNormalsCap_ = 0;
  rtReflCap_ = rtInstCap_ = rtInstSig_ = rtLightsCap_ = lpBvhNodesCap_ = lpBvhVertsCap_ = lpBvhMatsCap_ = lpTlasCap_ = lpInstCap_ = 0;
  lpTwoLevel_ = false; lpBlasGen_ = 0; lpMirrorNodes_.clear(); lpMirrorVerts_.clear(); lpMirrorMats_.clear(); lpMirrorTlas_.clear(); lpMirrorInst_.clear();
  lpEmCap_ = lpEmCount_ = 0; lpEmTotalPower_ = 0.f; rtLocalLightCount_ = 0; rtInstCpu_.clear(); rtLightsCpu_.clear();
  partLight_ = {}; pdraws_.clear(); emiBatches_.clear(); sssMasks_.clear(); framePlanWarned_ = false; failedPasses_ = 0u;
  defReady_ = false; defWarned_ = false; defFwdInstCap_ = 0; defFwdQueue_.clear(); defFwdInstCpu_.clear(); renderPath_ = RenderPath::ForwardPlus;
  aoMethod_ = 0; giTex_ = kNullHandle; ddgi_.release(*dev_); ddgi2On_ = false; lpTlasCount_ = ddgiPointCount_ = ddgiSpotCount_ = 0u;
  postFxOn_ = false; postFxApplied_ = false; skyReady_ = false; skyWanted_ = false;
  for (auto& t : shColor_) if (!t.isNull()) { dev_->destroy(t); t = kNullHandle; }
  for (auto& t : pointStrip_) if (!t.isNull()) { dev_->destroy(t); t = kNullHandle; }
  pointW_ = 0; pointOn_ = false; pointCount_ = 0; pointFaceCache_ = {};
  instCap_ = transInstCap_ = shadowInstCap_ = prepassInstCap_ = identityInstCap_ = 0;
  sssCallerCount_ = 0; sssCallerAnyPhysical_ = false; sssCallerSet_ = false; sssProfilesDirty_ = false; anyPhysicalSss_ = false;
  sssPending_ = sssAttempted_ = ssrPending_ = ssrAttempted_ = volPending_ = volAttempted_ = fsrPending_ = fsrAttempted_ = false;
  shaderDir_.clear();
  sssMaskDraws_.clear(); drawSssSlots_.clear(); tdrawSssSlots_.clear();
  instCpu_.clear(); emiCpu_.clear(); transCpu_.clear(); clusters_.reset(); lp_.reset();
  releaseSunAccel(); accelInst_.clear(); rtSun_ = false;
  shW_ = 0; shRes_ = 0; shadowCount_ = 0; shadowValid_ = false;
  csmCache_.Invalidate(); csmCasterKey_ = 0; csmKeyValid_ = false;
  draws_.clear(); dev_ = nullptr;
}

} // namespace tool
