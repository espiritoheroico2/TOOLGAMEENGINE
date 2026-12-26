// ToolEngine - GpuRenderer: desenha a cena 3D iluminada (PBR) sobre o RHI (Diligent: Vulkan / D3D12).
#pragma once
#include "tool/core/parallel.hpp"
#include "tool/render/ao_pass.hpp"
#include "tool/render/bloom_pass.hpp"
#include "tool/render/emission_pass.hpp"
#include "tool/render/frame_graph.hpp"
#include "tool/render/fxaa_pass.hpp"
#include "tool/render/particle_pass.hpp"
#include "tool/render/postfx_pass.hpp"
#include "tool/render/ssr_pass.hpp"
#include "tool/render/sss_pass.hpp"
#include "tool/render/volumetric_pass.hpp"
#include "tool/render/lazy_target.hpp"
#include "tool/render/screen_plan.hpp"
#include "tool/render/sun_shadow_plan.hpp"
#include "tool/render/ddgi_pass.hpp"
#include "tool/render/pass_cpu_log.hpp"
#include "tool/render/lighting.hpp"
#include "tool/render/instance_batch.hpp"
#include "tool/render/indirect_plan.hpp"
#include "tool/render/render_queue.hpp"
#include "tool/render/entity_manager.hpp"
#include "tool/render/gpu_scene.hpp"
#include "tool/render/gpu_geometry_cache.hpp"
#include "tool/render/frustum_cull.hpp"
#include "tool/render/fsr1.hpp"
#include "tool/render/motion_vectors.hpp"
#include "tool/render/rt_accum.hpp"
#include "tool/render/render_stats.hpp"
#include "tool/render/occlusion.hpp"   // define kOccluderMaxTris (limite unico de triangulos do oclusor)
#include "tool/render/postfx.hpp"
#include "tool/render/mipmap.hpp"
#include "tool/render/soft_renderer.hpp"
#include "tool/render/probe_atlas.hpp"
#include "tool/render/planar_mirror.hpp"
#include "tool/render/size_lru.hpp"
#include "tool/particles_ecs/world.hpp"
#include "tool/rhi/rhi.hpp"
#include "tool/render/gpu_pipeline_store.hpp"

#include "LightPrism/Backends/DiligentDevice.hpp"
#include "LightPrism/Cluster/ClusterSystem.hpp"
#include "LightPrism/Rt/Bvh.hpp"
#include "LightPrism/Rt/DdgiVolume.hpp"
#include "LightPrism/Rt/TwoLevel.hpp"
#include "LightPrism/Shadow/CascadeCache.hpp"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <set>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <functional>
#include <future>
#include <iterator>
#include <sstream>
#include <unordered_map>

namespace tool {

class GpuRenderer {
public:
  ~GpuRenderer() { release(); }
  GpuRenderer() = default;
  GpuRenderer(const GpuRenderer&) = delete;
  GpuRenderer& operator=(const GpuRenderer&) = delete;
  void shutdown() { release(); }

private:

public:
  bool init(rhi::IDevice& dev, std::unique_ptr<LightPrism::IGraphicsDevice> lp, const std::string& shaderDir, u32 w, u32 h);

  // Indirect Light Probe: a luz indireta da sonda ativa (SH9 de irradiancia, E/pi, ja com a intensidade da sonda).
  // `weight` (0..1) mistura com o ambiente do ceu: 1 = so a sonda. Desligado, o ambiente volta a ser o da cena.
  void setIndirectProbe(bool on, const LightPrism::Ibl::Sh9& sh, f32 weight) {
    indirectOn_ = on && weight > 0.f;
    indirectSh_ = sh;
    indirectWeight_ = std::clamp(weight, 0.f, 1.f);
  }

  void resize(u32 w, u32 h);

  // reuse = permite cache de sombra por cascata; casterKey = assinatura dos casters SEM a camera (0 = desconhecida);
  // viewId = vista que chama (Scene/Game dividem os alvos de sombra; adiar so na mesma vista).
  bool uploadClusterLighting(LightRig& rig, const Mat4& view, const Mat4& proj);
  void updateCsmCache(const LightFrame& fr, bool reuse, u64 casterKey, int viewId);
  LightPrism::Ibl::Sh9 uploadPointShadowsAndIbl(const LightFrame& fr);
  void updateRtAndFxState(const LightFrame& fr, const LightPrism::Ibl::Sh9& ambientSh, const Mat4& view, const Mat4& proj);
  bool setLighting(LightRig& rig, const Mat4& view, const Mat4& proj, bool reuse = false, u64 casterKey = 0, int viewId = -1);

  const std::string& lastError() const { return lastError_; }
  bool shadowPassSkipped() const { return shadowSkip_; }
  // Sombra do sol por raio ativa no ultimo quadro (TLAS montado e visibilidade gravada); usado pelo selftest.
  bool sunShadowActive() const { return sunVisActive_; }
  const render::SunShadowPlan& sunShadowPlan() const { return sunPlan_; }   // do ultimo quadro
  bool rtReflectionsActive() const { return rtReflActive_; }
  using Ddgi2Settings = render::DdgiPass::Settings;
  bool ddgi2Available() const { return ddgi_.ready(); }
  bool ddgi2Active() const { return ddgi2On_; }
  // Com raios por hardware as sondas usam a TLAS: quem chama nao precisa montar a BVH da Light Prism para elas.
  bool ddgi2NeedsBvh() const { return ddgi_.ready() && !ddgiHardware(); }
  bool ddgi2WarmingUp() const { return ddgi_.warmingUp(); }
  void setDdgi2Params(const Ddgi2Settings& s) { ddgi_.configure(s); }
  const render::DdgiPass& ddgi() const { return ddgi_; }
  bool probeGiAvailable() const { return ddgi_.ready(); }
  bool probeGiActive() const { return ddgi2On_; }
  bool rtGiActive() const { return rtGi_; }
  bool rtAoActive() const { return rtAo_; }               // estado efetivo (apos a regra de AO duplicado)
  bool rtAoSkipped() const { return rtAoSkipped_; }       // RT AO pedido mas desligado por SSAO/GTAO ou GI por sondas
  // RT so na vista que importa (foco): false = esta vista nao traca raios neste quadro (Scene e Game visiveis ao mesmo tempo).
  // Chamar antes de begin(); o padrao e true. rtDispatchCount() conta os dispatches do passe de RT (selftest).
  void setRtViewActive(bool on) { rtViewActive_ = on; }
  u32 rtDispatchCount() const { return rtDispatchCount_; }
  bool gtaoActive() const { return ssaoOn_ && aoMethod_ == 0 && aoPass_.gtaoReady(); }
  bool ssaoActive() const { return ssaoOn_; }   // oclusao de tela ligada: GTAO ou SSAO
  bool gtaoAvailable() const { return aoPass_.gtaoReady(); }
  // Desliga o GI so neste quadro, mantendo as sondas ja tracadas (vista isolada do Mesh Editor; a Scene religa no quadro dela).
  void suspendProbeGi() { ddgi_.suspend(); }
  // A luz volumetrica roda neste quadro (ha feixe de sol, janela ou luz local); usado pelo selftest.
  bool volumetricActive() const { return volOn_; }
  // ---- RT preguicoso (Q-023) ----
  // Os shaders de RT (DXC SM 6.5: sunvis, rt_refl; mais rt_lightprism) custam segundos na abertura mesmo com o RT desligado.
  // Com setLazyRt(true) (editor) o init nao os cria: o 1o quadro com algum efeito de RT ligado aquece os shaders numa thread
  // (cache em disco do dispositivo) e, quando prontos, os pipelines sao criados aqui (rapido: o shader vem do cache).
  // Ate la as flags *Ready_ ficam falsas e o RT e simplesmente pulado. Padrao: falso (testes criam tudo no init).
  void setLazyRt(bool on) { lazyRt_ = on; }
  bool rtPipelinesBuilt() const { return rtPipesBuilt_; }
  // block=true: espera o aquecimento e cria na hora (testes). block=false: avanca sem bloquear; chamar todo quadro enquanto o RT esta ligado.
  void ensureRtPipelines(bool block);
  // Pre-aquece shaders e PSOs de compute/RT em segundo plano antes do Play (nao bloqueia).
  void warmUpForPlay();

private:
  void initGlSamplers(rhi::IDevice& dev);
  bool initCoreAndShadowPipelines(rhi::IDevice& dev, const std::string& shaderDir, const std::string& hlslDir, bool gl,
                                   std::string& pbrSrc, std::string& shSrc, std::string& shpSrc, std::string& prepassSrc);
  void initEntityManagerPipelines(rhi::IDevice& dev, const std::string& hlslDir, const std::string& pbrSrc,
                                  const std::string& shSrc, const std::string& shpSrc, const std::string& prepassSrc, bool gl);
  bool initGiAndAoPipelines(rhi::IDevice& dev, const std::string& shaderDir, const std::string& hlslDir, bool gl);
  void initMotionAndMirrorPipelines(rhi::IDevice& dev, const std::string& shaderDir, const std::string& hlslDir, bool gl);
  void initScreenFxAndSkyPipelines(rhi::IDevice& dev, const std::string& shaderDir, const std::string& hlslDir, bool gl);
  void initGpuCullPipelines(rhi::IDevice& dev, const std::string& hlslDir, bool gl);
  void initRtAccumAndDeferred(rhi::IDevice& dev, const std::string& hlslDir, bool gl);
  bool initCommonBuffersAndBrdf(rhi::IDevice& dev);
  void startRtWarm();
  void buildSunVisPipeline(rhi::IDevice& dev, const std::string& hlslDir);
  void buildRtReflPipeline(rhi::IDevice& dev, const std::string& hlslDir);
  void buildLpRtPipeline(rhi::IDevice& dev, const std::string& hlslDir, bool gl);
  void buildRtPipelines();
public:
  bool rtReflectionsReady() const { return rtReflReady_; }
  bool rtLightPrismReady() const { return lpRtReady_; }
  bool rtLightPrismActive() const { return lpRtActive_; }

  // Envia os emissores de GI para a GPU (caminho DXR sem construir a BVH completa do Light Prism).
  void setLightPrismEmitters(std::vector<RtEmTri> em, u64 sig);

  // Envia o FlatBvh da Light Prism para a GPU (so reenvia quando `sig` muda: custo 0 em cena estatica).
  // `prepVerts4` (opcional): os mesmos vertices ja em xyz0, prontos de um job em segundo plano (evita a conversao na thread principal).
  void setLightPrismBvh(const LightPrism::Rt::FlatBvh& flat, const std::vector<RtInstInfo>& triMats, u64 sig, const std::vector<f32>* prepVerts4 = nullptr);
  // BVH de dois niveis (TLAS por instancia + BLAS por malha, ver LightPrism/Rt/TwoLevel.hpp). A BLAS (nos e triangulos, concatenadas)
  // so sobe quando `blasGen` muda e so do primeiro elemento sujo ate o fim; TLAS e instancias (pequenos) sobem so nos blocos que mudaram.
  // O material vem da instancia: `BvhTriMat` fica como um buffer de 1 elemento (o shader exige o slot ligado).
  struct LpTwoLevelUpload {
    const LightPrism::Rt::BvhNode* blasNodes = nullptr; size_t blasNodeCount = 0;
    const f32* blasVerts4 = nullptr; size_t blasTriCount = 0;       // 12 floats por triangulo (3 x xyz0)
    u64 blasGen = 0; size_t blasDirtyNode = 0, blasDirtyTri = 0;    // a partir de onde mudou (so vale com blasGen novo)
    const LightPrism::Rt::BvhNode* tlasNodes = nullptr; size_t tlasNodeCount = 0;
    const LightPrism::Rt::TlInst* inst = nullptr; size_t instCount = 0;
  };
  bool setLightPrismTwoLevel(const LpTwoLevelUpload& up, u64 sig);
  bool lightPrismTwoLevel() const { return lpTwoLevel_ && lpBvhValid_; }
  bool shadowsActive() const { return shadowOn_; }
  // Testes e depuracao do GI do Light Prism: numero de triangulos emissores enviados e chave da amostragem direta.
  u32 lpEmitterCount() const { return lpEmCount_; }
  bool rtGiDirectLight() const { return rtGiDirect_; }
  // Verdadeiro quando o ultimo passe DXR ligou a amostragem direta de emissor no GI (lista de emissores enviada).
  bool rtDxrDirectEmitters() const { return rtDxrNee_; }
  void setRtGiDirectLight(bool on) { rtGiDirect_ = on; }

  void begin(const Camera& cam, Vec3 clear = {0.02f, 0.025f, 0.035f}, f32 clearAlpha = 1.f) {
    if (!dev_) return;
    ++frame_;
    cam_ = cam; clear_ = clear; clearAlpha_ = clearAlpha;
    cam_zNear_ = cam.nearZ; cam_zFar_ = cam.farZ;
    // FSR 4: so com upscaler nativo pronto, usuario com FSR ligado e render menor que a saida. Fora disso o jitter e sempre zero.
    fsr4Use_ = fsr4Wanted_ && fsr4_.dispatch && !fsr4Failed_ && fsrWant_ && (fsrOutW_ != w_ || fsrOutH_ != h_) && mvReady_ &&
               !pipes_.mvDepthPipe.isNull() && !pipes_.mvCopyPipe.isNull() && !gbuf_.isNull() && !cam.ortho;
    cam_.jitterX = cam_.jitterY = 0.f; fsr4JitPx_[0] = fsr4JitPx_[1] = 0.f;
    if (fsr4Use_) {
      const int vi = mvView_;
      int phases = fsr4_.phaseCount ? fsr4_.phaseCount(w_, fsrOutW_) : 0;
      if (phases <= 0) phases = render::fsrJitterPhaseCount(w_, fsrOutW_);
      fsr4Idx_[vi] = (fsr4Idx_[vi] + 1) % phases;
      render::fsrJitterPixels(fsr4Idx_[vi], phases, fsr4JitPx_[0], fsr4JitPx_[1]);
      render::jitterPixelsToNdc(fsr4JitPx_[0], fsr4JitPx_[1], w_, h_, cam_.jitterX, cam_.jitterY);
      const auto now = std::chrono::steady_clock::now();   // tempo desde o ultimo quadro DESTA vista (limitado: pausa/depurador nao pode virar passo gigante)
      fsr4Dt_ = fsr4T_[vi].time_since_epoch().count() == 0 ? 16.6f : std::clamp(std::chrono::duration<f32, std::milli>(now - fsr4T_[vi]).count(), 0.1f, 100.f);
      fsr4T_[vi] = now;
    }
    // Chave dos draws da CPU so com consumidor de velocidade (rtTemporalWanted vem do quadro anterior: setLighting roda depois de begin).
    mvKeyOn_ = (mvWanted_ || fsr4Use_ || rtTemporalWanted()) && mvReady_ && !cam.ortho;
    mvKey_ = 0; mvKeyOrd_ = 0;
    draws_.clear(); tdraws_.clear(); pdraws_.clear(); mirrors_.clear(); sssMaskDraws_.clear(); anyPhysicalSss_ = false; shadowOn_ = false; shadowSkip_ = false; open_ = true;
    skyWanted_ = false;   // o skybox vale por quadro (drawSkybox)
    stats_ = {};
    stats_.valid = true;
    if (dev_) geomCache_.evictUnused(*dev_, frame_);
  }

  void drawDynamic(u32 slot, const Mesh& m, const Mat4& world, const Material& mat) {
    if (!open_ || m.idx.empty()) return;
    GpuMesh& g = geomCache_.dynamicSlot(*dev_, slot, m, frame_);
    if (g.index.isNull()) return;
    addDraw(makeDraw(&g, world, mat));
  }

  // Pede o desenho de um lote de particulas neste quadro (entre begin() e end()). Sem pipelines de particulas (OpenGL, shader
  // ausente) ou com o passe desligado (setParticlesEnabled), o pedido e ignorado.
  void drawParticles(const ParticleDraw& d) {
    if (!open_ || !particles_.ready() || !partEnabled_ || !d.quads || d.count == 0) return;
    pdraws_.push_back(d);
  }
  // Liga/desliga o passe de particulas (medicao A/B). Ligado por padrao.
  void setParticlesEnabled(bool on) { partEnabled_ = on; }
  bool particlesAvailable() const { return particles_.ready(); }

  // ---- Skybox de 6 imagens na GPU ----
  // Pede o skybox no proximo end() (vale so para esse quadro: begin() limpa o pedido). Devolve false se o passe nao
  // existe neste backend: nesse caso o chamador aplica o skybox da CPU na imagem lida. Cameras ortograficas: nao chame.
  bool drawSkybox(const SkyboxDraw& s) {
    if (!open_ || !skyReady_) return false;
    sky_ = s; skyWanted_ = true;
    return true;
  }
  bool skyboxAvailable() const { return skyReady_; }
  // Particulas desenhadas no ultimo quadro (soma dos lotes).
  u32 particlesDrawn() const { return partDrawn_; }

  void draw(const Mesh& m, const Mat4& world, const Material& mat) {
    if (!open_) return;
    GpuMesh& g = upload(m);
    if (g.index.isNull()) return;
    addDraw(makeDraw(&g, world, mat));
  }

  // Registra uma malha para o passe de mascara do SSS fisico (Burley separavel em espaco de tela).
  void drawSssMask(const Mesh& m, const Mat4& world, Vec3 scatterColor, f32 radius, bool doubleSided = false) {
    if (!open_ || m.idx.empty()) return;
    GpuMesh& g = upload(m);
    if (g.index.isNull()) return;
    sssMaskDraws_.push_back({&g, world, scatterColor, radius, doubleSided});
  }

  // Espelho planar (docs/planos/54): desenha o objeto como draw() e, se `s.on`, marca a superficie plana para receber a
  // imagem refletida neste quadro. O plano sai da matriz de mundo (normal = eixo Y local); o objeto deve ser um plano.
  // Sem pipeline do espelho (OpenGL sem o GLSL, falha de compilacao) o pedido vira um draw() comum.
  void drawMirror(const Mesh& m, const Mat4& world, const Material& mat, const render::mirror::Settings& s) {
    if (!open_) return;
    GpuMesh& g = upload(m);
    if (g.index.isNull()) return;
    const u32 drawIdx = mat.transparent() ? ~0u : static_cast<u32>(draws_.size());
    addDraw(makeDraw(&g, world, mat));
    if (s.on && mirrorReady_ && mirrors_.size() < kMaxMirrors) mirrors_.push_back({&g, world, s, drawIdx});
  }

  // Varias instancias da mesma malha de uma vez (lote). A malha e a textura sao resolvidas uma vez; cada instancia
  // recebe a sua matriz (worlds), a sua cor (albedo) e, se emissive nao for nullptr, a sua emissao. O resto do material
  // vem de `base`. Mesmo resultado de chamar draw() para cada instancia, com menos trabalho por instancia.
  // Consome um DrawBatch SoA de tool::particles_ecs como instancias 3D (Cube/Sphere/malha customizada) via drawMany,
  // reaproveitando buffers temporarios e aplicando alongamento vertical quando Stretch > 0.
  void drawParticleEcsMeshes(const particles_ecs::DrawBatch& b, const Mesh& shape, const Material& base,
                             bool lit, bool bloom, f32 emissiveGain, std::size_t maxCount = 65536) {
    if (!open_ || b.count == 0) return;
    const std::size_t n = std::min<std::size_t>(b.count, maxCount);
    ecsPartWorlds_.resize(n);
    ecsPartAlbedo_.resize(n);
    ecsPartEmissive_.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
      Mat4 w{};
      const f32 sz = b.size[i];
      const f32 sy = b.stretch ? std::max(sz, sz + b.stretch[i]) : sz;
      w.m[0][0] = sz; w.m[1][1] = sy; w.m[2][2] = sz;
      w.m[3][0] = b.px[i]; w.m[3][1] = b.py[i]; w.m[3][2] = b.pz[i];
      ecsPartWorlds_[i] = w;
      const u32 col = b.color[i];
      const Vec3 alb{static_cast<f32>(col & 0xffu) / 255.f,
                     static_cast<f32>((col >> 8) & 0xffu) / 255.f,
                     static_cast<f32>((col >> 16) & 0xffu) / 255.f};
      ecsPartAlbedo_[i] = alb;
      if (!lit) ecsPartEmissive_[i] = alb;
      else if (bloom) ecsPartEmissive_[i] = {alb.x * emissiveGain, alb.y * emissiveGain, alb.z * emissiveGain};
      else ecsPartEmissive_[i] = {0.f, 0.f, 0.f};
    }
    drawMany(shape, ecsPartWorlds_.data(), ecsPartAlbedo_.data(), ecsPartEmissive_.data(), n, base);
  }

  void drawMany(const Mesh& m, const Mat4* worlds, const Vec3* albedo, const Vec3* emissive, std::size_t n, const Material& base) {
    if (!open_ || n == 0) return;
    GpuMesh& g = upload(m);
    if (g.index.isNull()) return;
    const Draw tmpl = makeDraw(&g, Mat4{}, base);
    std::vector<Draw>& q = base.transparent() ? tdraws_ : draws_;
    q.reserve(q.size() + n);
    for (std::size_t i = 0; i < n; ++i) {
      Draw d = tmpl;
      d.world = worlds[i];
      d.mat.albedo = albedo[i];
      if (emissive) d.mat.emissive = emissive[i];
      q.push_back(std::move(d));
    }
  }

  // Objeto do Entity Manager que projeta sombra: entra SO nas listas de sombra (CSM e pontual). O desenho opaco e o prepasso dele
  // saem do Entity Manager (EM3 move a sombra tambem). Mesmo resultado de draw() para a sombra.
  void drawShadowOnly(const Mesh& m, const Mat4& world, const Material& mat) {
    if (!open_ || !mat.castShadow) return;
    GpuMesh& g = upload(m);
    if (g.index.isNull()) return;
    Draw d = makeDraw(&g, world, mat);
    d.shadowOnly = true;
    addDraw(std::move(d));
  }

  // ---------------------------------------------------------------------------------------------------------------
  // Entity Manager (docs/planos/40, EM2): o EntityManager e dono das instancias opacas; a copia na GPU e persistente (so o que mudou
  // sobe) e o culling por frustum + tamanho + LOD roda em compute, com draw indireto por (grupo, LOD) no prepasso e no opaco.
  // Valido em Vulkan/D3D12 (precisa de compute + indirect); no OpenGL e sem suporte entityManagerSupported() e falso.
  // Sombras, emissao, transparencia e o destaque de selecao seguem pelo caminho da CPU (draw/drawShadowOnly).
  bool entityManagerSupported() const { return dev_ && emReady_; }
  bool entityManagerShadowsSupported() const { return dev_ && emShadowReady_; }
  // Liga (em != nullptr) ou desliga o Entity Manager para os proximos end(). O ponteiro deve viver ate o fim do quadro.
  void setEntityManager(render::EntityManager* em) {
    const u64 uid = em ? em->uid() : 0u;
    if (uid != emUid_) { emUid_ = uid; resetMotionHistory(); }   // outro dono dos proxies = outra cena: sem quadro anterior
    em_ = em;
  }
  void setEntityCullSettings(const render::EmCullSettings& s) { emCull_ = s; }
  // O ultimo end() desenhou o Entity Manager (sincronizou, fez o culling e gravou os draws indiretos).
  bool entityManagerUsedLastFrame() const { return emFrame_; }
  // A sincronizacao com a GPU falhou no ultimo end() (falta de memoria/recurso): quem chama volta ao caminho da lista da CPU.
  bool entityManagerFailed() const { return emUpdateFailed_; }
  const render::GpuScene& entityScene() const { return scene_; }
  render::GpuScene& entityScene() { return scene_; }
  u32 entityDraws() const { return emDraws_; }   // draws indiretos (grupo, LOD) do ultimo quadro, no opaco

  // ---------------------------------------------------------------------------------------------------------------
  // Cena PERSISTENTE (experimento --gpu-motion, docs/planos/31). Os objetos opacos entram aqui UMA vez (criacao,
  // destruicao, troca de malha/material) e ficam na GPU: o buffer de instancias e imutavel, o movimento (seno/cosseno,
  // mesma formula de Editor::tickMovers) e o culling de frustum rodam no compute motion_cull.hlsl e o desenho e indireto.
  // Por quadro a CPU so grava o tempo uniforme, os argumentos indiretos zerados (20 B por lote) e o BatchCB de cada lote.
  // Limites: so passe opaco principal (sem sombras, prepasso/SSAO, emissao), sem destaque de selecao, malha/bounds lidos na gravacao.
  struct PersistentItem {
    const Mesh* mesh = nullptr;   // malha da instancia (o editor mantem o ponteiro vivo)
    Mat4 world;                   // matriz mundial na posicao BASE
    Material mat;
    f32 motion[4] = {0.f, 0.f, 0.f, 0.f};   // amplitude, frequencia, fase, t0; amplitude 0 = parado
  };

  // Verdadeiro se o backend roda o compute de movimento+culling (Vulkan/D3D12; nao o GL nem o Null).
  bool persistentSupported() const { return dev_ && !pipes_.motionPipe.isNull() && !pipes_.motionCb.isNull(); }
  bool persistentReady() const { return persistReady_; }
  u32 persistentCount() const { return persistCount_; }
  u32 persistentBatches() const { return static_cast<u32>(persistBatches_.size()); }
  // Tempo uniforme T (s) do movimento; chamado a cada quadro (unico dado por quadro, 4 B uteis).
  void setPersistentTime(f32 t) { persistTime_ = t; }
  // Bytes gravados na GPU na ultima gravacao da cena persistente e quantas gravacoes houve (deve ficar em 1 com cena estavel).
  u64 persistentBuildBytes() const { return persistBuildBytes_; }
  u64 persistentBuilds() const { return persistBuilds_; }
  // Bytes que a CPU grava por quadro no modo persistente (cbuffer + args indiretos).
  u64 persistentFrameBytes() const { return persistReady_ ? sizeof(MotionCullCB) + persistBatches_.size() * sizeof(rhi::DrawIndexedIndirectArgs) : 0u; }
  // Instancias visiveis pela GPU no ultimo quadro persistente nao e lido (leitura sincrona); o editor usa o que ja mede.

  // Grava a cena persistente (substitui a anterior). Devolve false (e deixa o modo desligado) se o backend nao suporta.
  bool setPersistentScene(const std::vector<PersistentItem>& items);

  void clearPersistentScene();

  rhi::TextureId textureFor(const Texture* t, f32& tw, f32& th, render::MipMode mode = render::MipMode::Color, f32 alphaCutoff = 0.5f);

  void end() {
    if (!open_ || !dev_) return;
    open_ = false;
    // Ordena por buffer de vertices (mesma ordem estavel de antes). Ordena INDICES de 4 B (chave pre-lida) e move cada Draw
    // (~230 B) uma unica vez, em vez de mover Draws inteiros ao longo de todas as passadas do stable_sort.
    // Se a lista ja esta em ordem (caso comum: uma malha so, ou objetos criados por malha) nem ha o que mover.
    {
      const size_t n = draws_.size();
      sortKeys_.resize(n);
      bool sorted = true;
      for (size_t i = 0; i < n; ++i) { sortKeys_[i] = draws_[i].mesh->vertex.index; if (i && sortKeys_[i] < sortKeys_[i - 1]) sorted = false; }
      if (!sorted) {
        sortOrder_.resize(n);
        for (size_t i = 0; i < n; ++i) sortOrder_[i] = static_cast<u32>(i);
        std::stable_sort(sortOrder_.begin(), sortOrder_.end(), [&](u32 a, u32 b) { return sortKeys_[a] < sortKeys_[b]; });
        // Aplica a permutacao NO LUGAR (seguindo ciclos): so um Draw temporario, sem segundo vetor de ~300 B/objeto
        for (MirrorDraw& md : mirrors_) md.drawIndex = static_cast<u32>(std::find(sortOrder_.begin(), sortOrder_.end(), md.drawIndex) - sortOrder_.begin());   // segue o objeto na ordem nova
        render::applyPermutationInPlace(draws_, sortOrder_);
      }
    }
    const Mat4 view = Mat4::lookAt(cam_.eye, cam_.target, cam_.up);
    const Mat4 proj = cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_), reversedZ_);
    const Mat4 vp = proj * view;
    // Vetores de movimento: so com consumidor, pipeline e GBuf (perspectiva). Vista ortografica reseta apenas a propria historia
    // e mantem o tracking do EM ativo enquanto algum consumidor de perspectiva precisar de velocidade.
    const bool mvConsumers = mvWanted_ || fsr4Use_ || rtTemporalWanted();
    mvOn_ = mvConsumers && mvReady_ && !gbuf_.isNull() && !cam_.ortho;
    mvActive_ = false; mvObjDrawn_ = 0; fsr4Ran_ = false; fsr4Reset_ = false;
    if (!mvOn_) { mvHist_[mvView_].reset(); for (auto& m : mvPrevCpu_) if (!m.empty()) m.clear(); }   // sem consumidor: nenhuma matriz guardada
    if (em_) em_->setMotionTracking((mvConsumers || (fsr4Wanted_ && fsr4_.dispatch && !fsr4Failed_ && fsrWant_)) && mvReady_ && !gbuf_.isNull() && mvObjReady_);
    const Mat4 vpFrustum = reversedZ_ ? (cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_), false) * view) : vp;
    const render::Frustum cameraFrustum = render::frustumFromViewProj(vpFrustum.m, dev_->backend() != rhi::Backend::GLES);

    // Avaliacao paralela de frustum culling e flags de fila para milhares de objetos
    // Culling GPU ligado: a fila opaca principal recebe TODOS os opacos (o compute descarta os fora do frustum). O frustum
    // da CPU continua so para os passes que ainda nao usam o culling GPU (prepasso e emissao, fase 1): `prepass` = visivel.
    const bool gpuCull = gpuCullActive();
    const size_t drawTotal = draws_.size();
    queueItems_.resize(drawTotal);
    if (drawTotal > 0) {
      tool::parallelFor(drawTotal, 256, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
          const Draw& d = draws_[i];
          if (d.shadowOnly) {
            queueItems_[i] = {false, false, false, false, d.mat.castShadow && d.mesh->count > 0};
            continue;
          }
          const render::SphereBounds worldBounds = render::transformSphere(d.world.m, d.mesh->bounds);
          const bool cameraVisible = render::sphereInFrustum(cameraFrustum, worldBounds);
          const bool emissive = !(d.mat.emissive.x <= 0.f && d.mat.emissive.y <= 0.f && d.mat.emissive.z <= 0.f);
          // skipDepthPrepass tira o objeto do prepasso (SSAO e soft) sem tirar do desenho opaco.
          queueItems_[i] = {gpuCull || cameraVisible, false, cameraVisible && emissive, (!gpuCull || cameraVisible) && !d.mat.skipDepthPrepass, d.mat.castShadow && d.mesh->count > 0};
        }
      });
    }
    render::buildRenderQueues(queueItems_, renderQueues_);
    cpuVisibleOpaque_ = static_cast<u32>(renderQueues_.prepass.size());   // visiveis pelo frustum da CPU (referencia p/ comparar com a GPU)

    tdraws_.erase(std::remove_if(tdraws_.begin(), tdraws_.end(), [&](const Draw& d) {
      const render::SphereBounds worldBounds = render::transformSphere(d.world.m, d.mesh->bounds);
      return !render::sphereInFrustum(cameraFrustum, worldBounds);
    }), tdraws_.end());

    prepareSssFrame(cameraFrustum);

    if (!ensureBuffer(instBuf_, instCap_, std::max(renderQueues_.opaque.size(), tdraws_.size()), sizeof(InstanceGPU))) {
      lastError_ = "storage buffer de instancias indisponivel";
      releaseImports();
      return;
    }

    shadowCasters_.clear();
    shadowInstances_.clear();
    shadowCasters_.reserve(draws_.size());
    for (const Draw& d : draws_) {
      if (d.mat.castShadow && d.mesh->count > 0) shadowCasters_.push_back(&d);
    }

    // ---- 0) Entity Manager: sobe so o que mudou ANTES das sombras (EM3 usa o mesmo buffer persistente em CSM, pontuais, prepasso e opaco) ----
    emFrame_ = false; emDraws_ = 0; emUpdateFailed_ = false;
    render::EmView emCamView{};
    if (em_ && emReady_) {
      { GpuZoneScope zone(dev_, "em_scatter"); emFrame_ = scene_.update(*em_); emUpdateFailed_ = !emFrame_; }
      if (emFrame_) {
        refreshEmGroupDraws();
        emCamView.frustum = cameraFrustum;
        emCamView.eye[0] = cam_.eye.x; emCamView.eye[1] = cam_.eye.y; emCamView.eye[2] = cam_.eye.z;
        emCamView.ortho = cam_.ortho;
        const Mat4 projEm = cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_));
        emCamView.pxScale = cam_.ortho ? static_cast<f32>(h_) / std::max(cam_.orthoHeight, 1e-3f) : 0.5f * static_cast<f32>(h_) * projEm.m[1][1];
      }
    }
    // ---- TLAS do sol (sombra por raio): inclui draws_ e proxies do Entity Manager (filtrado por rtLayerMask_) ----
    { CpuPassScope cpuAccel(dev_, "cpu:accel"); buildSunAccel(); }
    ddgi2On_ = ddgi2On_ && ddgiScene().valid();   // cena vazia: sem TLAS nem BVH, este quadro usa o ambiente uniforme
    // Roteamento dos backends de RT na GPU: Auto (DXR -> Light Prism GPU), Light Prism GPU BVH, DXR/Vulkan RayQuery, ou Hybrid (DXR + Light Prism).
    const bool dxrScreenAvail = (rtBackend_ != 1) && dev_->supportsRayTracing() && rtReflReady_ && !tlas_.isNull() && !rtInstBuf_.isNull();
    const bool lpScreenAvail = lpRtReady_ && lpBvhValid_ && !lpBvhNodes_.isNull() && !lpBvhVerts_.isNull() && !lpBvhMats_.isNull() && !lpTlasNodes_.isNull() && !lpInst_.isNull();
    const bool useHybrid = (rtBackend_ == 3) && dxrScreenAvail && lpScreenAvail;
    const bool useDxr = !useHybrid && (rtBackend_ == 2 || (rtBackend_ == 0 && dxrScreenAvail)) && dxrScreenAvail;
    const bool useLp = !useHybrid && !useDxr && (rtBackend_ == 1 || rtBackend_ == 0) && lpScreenAvail;
    const u32 rtFx = (rtRefl_ ? render::kRtRefl : 0u) | (rtGi_ ? render::kRtGi : 0u) | (rtAo_ ? render::kRtAo : 0u) |
                     ((rtLocalShadows_ && rtLocalLightCount_ > 0) ? render::kRtLocalShadows : 0u) | ((useLp && rtSun_) ? render::kRtSun : 0u);
    const bool rtPossible = rtViewActive_ && rtFx != 0u && (useHybrid || useDxr || useLp), ssrWanted = (!rtRefl_ || !rtViewActive_) && ssrOn_;   // vista sem RT cai no SSR
    auto planScreen = [&](bool rt, bool ssr, bool hasFull) { return render::planScreenPasses({rt, useHybrid, useLp, rtFx, ssr, hasFull}); };
    acquireEffectTargets(planScreen(rtPossible, ssrWanted, true));
    const bool rtScreenWanted = rtPossible && !rtLightsBuf_.isNull() && !cam_.ortho && !gbuf_.isNull() && !ssr_.isNull();
    // ---- Sombra do sol: raios ou cascatas (sun_shadow_plan.hpp), antes de montar qualquer fila de sombra ----
    sunVisActive_ = rtSun_ && rtBackend_ != 1 && sunVisReady_ && !tlas_.isNull() && !cam_.ortho && !gbuf_.isNull() && prepareSunVis();
    sunPlan_ = render::planSunShadow({sunVisActive_, rtScreenWanted && useLp && rtSun_, volOn_ && sunBeams_,
                                      mirrorReady_ && std::any_of(mirrors_.begin(), mirrors_.end(), [](const MirrorDraw& m) { return m.s.on && m.s.strength > 0.f; })});
    if (shadowOn_ && !sunPlan_.cascades) skipCascades();
    shadowCasterBounds_.resize(shadowCasters_.size());
    if (!shadowCasters_.empty() && ((shadowOn_ && !shadowSkip_) || pointOn_)) {
      tool::parallelFor(shadowCasters_.size(), 512, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
          const Draw* d = shadowCasters_[i];
          shadowCasterBounds_[i] = render::transformSphere(d->world.m, d->mesh->bounds);
        }
      });
    }
    const bool emShadows = emFrame_ && emShadowReady_;

    std::array<render::Frustum, LightPrism::kMaxCsmCascades> csmFrustums{};
    std::array<std::array<render::Frustum, kMaxPointShadowFaces>, kMaxPointShadowLights> pointFrustums{};
    std::array<std::array<bool, kMaxPointShadowFaces>, kMaxPointShadowLights> pointFaceDirty{};
    std::array<std::array<PointFaceSignature, kMaxPointShadowFaces>, kMaxPointShadowLights> pointFaceSignatures{};
    for (u32 k = 0; k < shadowCount_ && shadowOn_ && !shadowSkip_; ++k) {
      if (!cascadeRender_[k]) continue;   // cascata reaproveitada/adiada: mantem o mapa anterior
      csmFrustums[k] = render::frustumFromViewProj(cascadeVp_[k].m, dev_->backend() != rhi::Backend::GLES);
      buildShadowQueue(csmQueues_[k], csmFrustums[k], true, shadowCasters_, true, cascadeTexel_[k]);
    }

    for (u32 i = 0; i < pointCount_ && pointOn_; ++i) {
      for (u32 f = 0; f < pointFaces_[i]; ++f) {
        pointFrustums[i][f] = render::frustumFromViewProj(pointVp_[i][f].m, dev_->backend() != rhi::Backend::GLES);
        ShadowQueue& queue = pointQueues_[i * kMaxPointShadowFaces + f];
        buildShadowQueue(queue, pointFrustums[i][f], false, shadowCasters_, false);
        PointFaceSignature signature = pointShadowFaceSignature(pointLights_[i], f, queue);
        if (emShadows) {
          signature.casters = (signature.casters ^ scene_.contentSerial()) * 1099511628211ull;
          signature.casters = (signature.casters ^ scene_.layoutSerial()) * 1099511628211ull;
        }
        pointFaceSignatures[i][f] = signature;
        PointFaceCache& cache = pointFaceCache_[i][f];
        pointFaceDirty[i][f] = !cache.valid || !(cache.signature == signature);
        if (pointFaceDirty[i][f]) {
          if (!cache.valid) {
            if (cache.targetResetPending) {
              ++stats_.shadowCache.pointFacesTargetReset;
              cache.targetResetPending = false;
            } else if (!cache.renderFailed) {
              ++stats_.shadowCache.pointFacesFirstUse;
            }
          } else if (cache.signature.light != signature.light) {
            ++stats_.shadowCache.pointFacesLightChanged;
          } else {
            ++stats_.shadowCache.pointFacesCastersChanged;
          }
          cache.valid = false;
          appendShadowInstances(queue);
        } else {
          ++stats_.shadowCache.pointFacesReused;
        }
      }
    }

    if (!shadowInstances_.empty()) {
      if (ensureBuffer(shadowInstBuf_, shadowInstCap_, shadowInstances_.size(), sizeof(ShadowInstanceGPU))) {
        dev_->updateBuffer(shadowInstBuf_, shadowInstances_.data(), shadowInstances_.size() * sizeof(ShadowInstanceGPU));
      }
    }

    // Garante buffer de indices identidade antes de abrir qualquer render pass (usado por instanceIndexSlot em todos os passes).
    const size_t maxInstNeeded = std::max({
        renderQueues_.opaque.size(),
        renderQueues_.prepass.size(),
        renderQueues_.emissive.size(),
        tdraws_.size(),
        sssMaskDraws_.size(),
        shadowInstances_.size(),
        static_cast<size_t>(persistReady_ ? persistCount_ : 0u),
        static_cast<size_t>(emFrame_ && em_ ? em_->visibleCapacity() : 0u),
        static_cast<size_t>(mvOn_ ? kMvMaxObjects : 0u)
    });
    if (maxInstNeeded > 0 && !ensureIdentityInstBuf(static_cast<u32>(std::min<size_t>(maxInstNeeded, 0xFFFFFFFFu)))) {
      lastError_ = "buffer de indices de instancia indisponivel";
      releaseImports();
      return;
    }

    // ---- 1) sombras CSM ----
    if (shadowOn_ && !shadowSkip_) {
      render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::CsmShadow)]};
      GpuZoneScope gpuZone(dev_, "shadow");   // tempo de GPU (CSM + pontual somam no mesmo nome)
      for (u32 k = 0; k < shadowCount_; ++k) {
        if (!cascadeRender_[k]) continue;
        bool emSh = false;
        if (emShadows) {
          render::EmView shView = emCamView;
          shView.frustum = csmFrustums[k];
          emSh = scene_.cull(shView, emCull_, true);
        }
        auto cl = dev_->beginCommands();
        cl->begin(shColor_[k], shDepth_, 1.f, 1.f, 1.f, 1.f);
        ShadowCB sc{};
        sc.lightViewProj = cascadeVp_[k];
        dev_->updateBuffer(pipes_.shCb, &sc, sizeof sc);
        const ShadowQueue& queue = csmQueues_[k];
        if (!queue.plan.batches.empty()) {
          rhi::PipelineId curSh = pipes_.shPipe;
          cl->setPipeline(curSh);
          cl->setUniform(0, pipes_.shCb);
          if (!shadowInstances_.empty()) cl->setStorage(0, shadowInstBuf_);
          for (const InstanceBatch& b : queue.plan.batches) {
            const Draw& d = *queue.orderedDraws[b.first];
            const rhi::PipelineId want = (d.mat.doubleSided && !pipes_.shDsPipe.isNull()) ? pipes_.shDsPipe : pipes_.shPipe;
            if (want != curSh) {
              curSh = want;
              cl->setPipeline(curSh);
              cl->setUniform(0, pipes_.shCb);
              if (!shadowInstances_.empty()) cl->setStorage(0, shadowInstBuf_);
            }
            cl->setVertexBuffer(d.mesh->vertex); cl->setIndexBuffer(d.mesh->index);
            if (!identityInstBuf_.isNull()) cl->setInstanceBuffer(identityInstBuf_);
            recordDraw(*cl, render::RenderPassId::CsmShadow, d.mesh->count, b.count, static_cast<u32>(queue.instanceBase + b.first));
          }
        }
        if (emSh) {
          for (int sweep = 0; sweep < 2; ++sweep) {
            if (sweep == 1 && !emHasDs_) break;
            cl->setPipeline(sweep ? pipes_.shEmDsPipe : pipes_.shEmPipe);
            cl->setUniform(0, pipes_.shCb);
            cl->setStorage(0, scene_.instances());
            cl->setStorage(1, scene_.visible());
            recordEmDraws(*cl, render::RenderPassId::CsmShadow, false, sweep, scene_.args(), &csmFrustums[k], true);
          }
        }
        cl->end(); dev_->submit(*cl);
      }
      shadowValid_ = true;
    }

    // ---- 1b) sombras Point/Spot ----
    bool anyPointFaceDirty = false;
    for (u32 i = 0; i < pointCount_; ++i)
      for (u32 f = 0; f < pointFaces_[i]; ++f) anyPointFaceDirty = anyPointFaceDirty || pointFaceDirty[i][f];
    if (pointOn_ && anyPointFaceDirty) {
      render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::PointShadow)]};
      GpuZoneScope gpuZone(dev_, "shadow");
      for (u32 i = 0; i < pointCount_; ++i) {
        for (u32 f = 0; f < pointFaces_[i]; ++f) {
          if (!pointFaceDirty[i][f]) continue;
          bool emSh = false;
          if (emShadows) {
            render::EmView shView = emCamView;
            shView.frustum = pointFrustums[i][f];
            emSh = scene_.cull(shView, emCull_, true);
          }
          const std::size_t errorsBefore = debug().count(Severity::Error);
          auto cl = dev_->beginCommands();
          if (!cl) {
            pointFaceCache_[i][f].renderFailed = true;
            ++stats_.shadowCache.pointFaceRenderFailures;
            continue;
          }
          cl->beginKeep(pointStrip_[i], pointDepth_);
          cl->clearDepth();
          cl->setViewport(0, f * pointRes_, pointRes_, pointRes_);
          cl->setScissor(0, f * pointRes_, pointRes_, pointRes_);
          cl->setPipeline(pipes_.pointClearPipe);
          cl->setVertexBuffer(pipes_.fsVb); cl->setIndexBuffer(pipes_.fsIb);
          recordDraw(*cl, render::RenderPassId::PointShadow, 3, 1);
          ShadowCB sc{};
          sc.lightViewProj = pointVp_[i][f];
          dev_->updateBuffer(pipes_.shCb, &sc, sizeof sc);
          const ShadowQueue& queue = pointQueues_[i * kMaxPointShadowFaces + f];
          if (!queue.plan.batches.empty()) {
            cl->setPipeline(pipes_.ptPipe);
            cl->setUniform(0, pipes_.shCb);
            cl->setStorage(0, shadowInstBuf_);
            for (const InstanceBatch& b : queue.plan.batches) {
              const Draw& d = *queue.orderedDraws[b.first];
              cl->setVertexBuffer(d.mesh->vertex); cl->setIndexBuffer(d.mesh->index);
              if (!identityInstBuf_.isNull()) cl->setInstanceBuffer(identityInstBuf_);
              recordDraw(*cl, render::RenderPassId::PointShadow, d.mesh->count, b.count, static_cast<u32>(queue.instanceBase + b.first));
            }
          }
          if (emSh) {
            cl->setPipeline(pipes_.ptEmPipe);
            cl->setUniform(0, pipes_.shCb);
            cl->setStorage(0, scene_.instances());
            cl->setStorage(1, scene_.visible());
            recordEmDraws(*cl, render::RenderPassId::PointShadow, false, -1, scene_.args(), &pointFrustums[i][f], true);
          }
          cl->end();
          dev_->submit(*cl);
          if (debug().count(Severity::Error) == errorsBefore) {
            PointFaceCache& cache = pointFaceCache_[i][f];
            cache.signature = pointFaceSignatures[i][f];
            cache.valid = true;
            cache.renderFailed = false;
            ++stats_.shadowCache.pointFacesRendered;
          } else {
            pointFaceCache_[i][f].renderFailed = true;
            ++stats_.shadowCache.pointFaceRenderFailures;
          }
        }
      }
    }

    // ---- 2) passe principal ----
    FrameCB fc{};
    fc.viewProj = vp; fc.view = view; fc.camera[0] = cam_.eye.x; fc.camera[1] = cam_.eye.y; fc.camera[2] = cam_.eye.z;
    fc.sunRt = sunPlan_.shaderMode();
    fc.probeHalf[3] = static_cast<f32>(std::clamp(texFilter_, 0, 6));
    if (aerialFog_.enabled && aerialFog_.density > 0.f && aerialFog_.maxOpacity > 0.f) {
      fc.aerialColor[0] = aerialFog_.color.x; fc.aerialColor[1] = aerialFog_.color.y; fc.aerialColor[2] = aerialFog_.color.z;
      fc.aerialColor[3] = aerialFog_.density;
      fc.aerialParams[0] = aerialFog_.startDist; fc.aerialParams[1] = aerialFog_.heightBase;
      fc.aerialParams[2] = aerialFog_.heightFalloff; fc.aerialParams[3] = std::clamp(aerialFog_.maxOpacity, 0.f, 1.f);
    }
    for (int k = 0; k < 4; ++k) {
      fc.sssShadow[k] = sssShadow_[k];
      fc.sssNeutral[k] = sssNeutral_[k];
      fc.sssHighlight[k] = sssHighlight_[k];
    }
    { GpuZoneScope z(dev_, "upload"); dev_->updateBuffer(pipes_.frameCb, &fc, sizeof fc); }   // copias de buffers do quadro (fora das zonas dos passes)
    const f32 depthClear = reversedZ_ ? 0.f : 1.f;

    // ---- 1d) Entity Manager: culling de camera (frustum + tamanho + LOD) e oclusao Hi-Z (EM) para prepasso e opaco ----
    emOccFrame_ = false;
    emDrawVis_ = scene_.visible();
    emDrawArgs_ = scene_.args();
    if (emFrame_) {
      {
        GpuZoneScope zone(dev_, "cull");
        emFrame_ = scene_.cull(emCamView, emCull_, false);
      }
      if (emFrame_ && gpuOcc_ && occEmReady_ && !cam_.ortho) {
        emOccFrame_ = runEmGpuOcclusion(view, cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_)), emCamView.frustum);
        if (emOccFrame_) { emDrawVis_ = emOccVis_; emDrawArgs_ = emOccArgs_; }
      }
    }

    // ---- 1c) SSAO (e prepasso de profundidade tambem quando ha particulas com fade suave: "soft particles") ----
    bool softWanted = false;
    for (const ParticleDraw& pd : pdraws_) softWanted = softWanted || pd.soft > 0.f;
    softWanted = softWanted && !gbuf_.isNull();
    const bool sunVisWanted = sunVisActive_;
    softReady_ = false; bool aoReady = false;
    const bool sssWanted = sssFrame();
    if (ssaoOn_ || softWanted || ssrOn_ || sunVisWanted || rtScreenWanted || volOn_ || mvOn_ || ddgi2On_ || sssWanted) {   // o SSR, o RT, o SSS, o DDGI2, a luz volumetrica e a velocidade tambem precisam do GBuf deste quadro
      planQueuedBatches(renderQueues_.prepass, prepassItemsScratch_, prepassPlan_, [&](u32 index) {
        return BatchItem{reinterpret_cast<u64>(draws_[index].mesh), 0u};
      }, 4096);
      prepassCpu_.resize(prepassPlan_.order.size());
      if (!prepassCpu_.empty()) {
        tool::parallelFor(prepassCpu_.size(), 256, [&](size_t b, size_t e) {
          for (size_t i = b; i < e; ++i) {
            const Draw& d = draws_[renderQueues_.prepass[prepassPlan_.order[i]]];
            prepassCpu_[i].world = d.world;
            prepassCpu_[i].mat[0] = d.mat.metallic; prepassCpu_[i].mat[1] = d.mat.roughness;
            prepassCpu_[i].mat[2] = 3.f; prepassCpu_[i].mat[3] = 0.f;   // caminho legado sem camadas: recebe e aparece nos reflexos
          }
        });
        if (ensureBuffer(prepassInstBuf_, prepassInstCap_, prepassCpu_.size(), sizeof(PrepassInstanceGPU))) {
          GpuZoneScope z(dev_, "upload");
          dev_->updateBuffer(prepassInstBuf_, prepassCpu_.data(), prepassCpu_.size() * sizeof(PrepassInstanceGPU));
        }
      }
      render::PassTimer prepassTimer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Prepass)]};
      GpuZoneScope prepassGpuZone(dev_, "prepass");   // tempo de GPU do prepasso (medicao da fase 0 do plano 48)
      auto pl = dev_->beginCommands();
      pl->begin(gbuf_, depth_, 0.f, 0.f, 0.f, 0.f, depthClear);
      pl->setPipeline(pipes_.prePipe);
      pl->setUniform(0, pipes_.frameCb);
      if (!prepassCpu_.empty()) pl->setStorage(0, prepassInstBuf_);
      for (const InstanceBatch& b : prepassPlan_.batches) {
        const Draw& d = draws_[renderQueues_.prepass[prepassPlan_.order[b.first]]];
        pl->setVertexBuffer(d.mesh->vertex); pl->setIndexBuffer(d.mesh->index);
        if (!identityInstBuf_.isNull()) pl->setInstanceBuffer(identityInstBuf_);
        recordDraw(*pl, render::RenderPassId::Prepass, d.mesh->count, b.count, b.first);
      }
      if (emFrame_) {   // Entity Manager: mesmas normais/profundidade, instancias por indirecao (com Hi-Z se ativo)
        pl->setPipeline(pipes_.preEmPipe);
        pl->setUniform(0, pipes_.frameCb);
        pl->setStorage(0, scene_.instances());
        pl->setStorage(1, emDrawVis_);
        recordEmDraws(*pl, render::RenderPassId::Prepass, false, -1, emDrawArgs_, emCull_.frustum ? &cameraFrustum : nullptr, false);
      }
      pl->end(); dev_->submit(*pl);
      prepassTimer.stop();
      prepassGpuZone.stop();   // a zona cobria o resto do bloco (SSAO, velocidade...) por estar no escopo; fecha aqui
      softReady_ = true;   // GBuf (w = profundidade linear de view) vale neste quadro
      if (mvOn_) runMotionVectors(view, proj, vp);   // velocidade logo apos o prepasso (usa o GBuf e o depth dele)
      if (sunVisWanted) { GpuZoneScope z(dev_, "sunvis"); dispatchSunVis(view); }   // visibilidade do sol por raio, logo apos o prepasso

      giTex_ = ddgi2On_ ? runDdgi2(view, proj) : rhi::TextureId{kNullHandle};
      if (ssaoOn_) {   // sem GTAO (OpenGL) ou com SSAO escolhido (aoMethod_ == 1): SSAO em resolucao cheia
        const bool gtao = gtaoActive();
        GpuZoneScope gpuZone(dev_, gtao ? "gtao" : "ssao");   // calculo + borrao (o prepasso fica fora)
        aoReady = aoPass_.run(*dev_, gtao ? render::AoPass::Method::Gtao : render::AoPass::Method::Ssao, {gbuf_, aoRaw_, ao_}, screenTri(), w_, h_, stats_);
        if (!aoReady) passFailed(render::RenderPassId::Ssao);
      }
    } else giTex_ = kNullHandle;
    if (pipes_.giZero.isNull()) { const u8 z[4] = {0, 0, 0, 0}; pipes_.giZero = dev_->createTexture({1, 1, 1, rhi::Format::RGBA8, false}, z); }
    if (pipes_.white.isNull()) pipes_.white = makeWhite();
    const rhi::TextureId aoMap = aoReady ? ao_ : pipes_.white;   // sem oclusao ambiente: 1 em toda a tela

    auto bindScene = [&](rhi::ICommandList* c, rhi::PipelineId p) {
      c->setPipeline(p);
      c->setUniform(0, pipes_.frameCb);
      c->setUniform(1, imp_.globals);
      c->setUniform(2, imp_.sun);
      c->setUniform(3, pipes_.csmCb);
      c->setUniform(4, pipes_.iblCb);
      c->setUniform(5, imp_.grid);
      c->setUniform(6, pipes_.pointCb);
      c->setStorage(0, imp_.points);
      c->setStorage(1, imp_.spots);
      c->setStorage(2, imp_.cells);
      c->setStorage(3, imp_.indices);
      c->setStorage(5, pipes_.sssProfilesBuf);
      for (u32 k = 0; k < 4; ++k) c->setTexture(1 + k, shColor_[k < shadowCount_ ? k : 0]);
      for (u32 i = 0; i < 4; ++i) c->setTexture(5 + i, pointStrip_[i < pointCount_ ? i : 0]);
      c->setTexture(9, aoMap);
      c->setTexture(10, pipes_.brdfTex);
      if (normalSlot_) c->setTexture(kSunVisMapSlot, sunVisActive_ ? sunVisTex_ : pipes_.white);
      if (normalSlot_) c->setTexture(kGiMapSlot, giTex_.isNull() ? pipes_.giZero : giTex_);
    };

    render::PassTimer opaqueTimer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)]};
    // Seleciona o RenderPath deste quadro: Forward (0), Forward+ (1), Deferred (2) ou Prism+ (3, Deferred automatico com >= 16 objetos).
    defFwdQueue_.clear();
    defFwdPlan_.order.clear();
    defFwdPlan_.batches.clear();
    const size_t totalSceneCount = draws_.size() + ((emFrame_ && em_) ? static_cast<size_t>(em_->size()) : 0u);
    bool wantDeferred = false;
    if (renderPath_ == RenderPath::Deferred) wantDeferred = true;
    else if (renderPath_ == RenderPath::PrismPlus) wantDeferred = (totalSceneCount >= 16u);
    const bool useDeferred = wantDeferred && defReady_ && ensureDeferredTargets();
    if (wantDeferred && !defReady_ && !defWarned_) {
      defWarned_ = true;
      debug().report("TOOL-W159", Severity::Warning, "Deferred/Prism+ caiu para Forward+ (pipelines deferred indisponiveis neste backend)");
    }
    if (useDeferred && !renderQueues_.opaque.empty()) {
      size_t keep = 0;
      for (size_t qi = 0; qi < renderQueues_.opaque.size(); ++qi) {
        const u32 drawIdx = renderQueues_.opaque[qi];
        const Draw& d = draws_[drawIdx];
        const bool deferOk = (d.mat.shaderMode == 0) && (d.mat.transmission <= 0.004f) && (d.mat.fogAmount <= 0.f) && !d.mat.sspEnabled;
        if (deferOk) {
          renderQueues_.opaque[keep++] = drawIdx;
        } else if (!gpuCull || render::sphereInFrustum(cameraFrustum, render::transformSphere(d.world.m, d.mesh->bounds))) {
          defFwdQueue_.push_back(drawIdx);
        }
      }
      renderQueues_.opaque.resize(keep);
    }

    // A lista do passe opaco so abre (begin) depois do compute de culling: dispatch nao pode ficar dentro de um render pass.
    planQueuedBatches(renderQueues_.opaque, opaqueItemsScratch_, opaquePlan_, [&](u32 index) {
      const Draw& d = draws_[index];
      const u64 meshId = reinterpret_cast<u64>(d.mesh);
      return BatchItem{meshId, textureKey(d)};
    }, 4096);

    // Empacotamento paralelo das instancias opacas no SSBO
    const size_t opaqueCount = opaquePlan_.order.size();
    instCpu_.resize(opaqueCount);
    if (opaqueCount > 0) {
      tool::parallelFor(opaqueCount, 256, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
          const u32 drawIdx = renderQueues_.opaque[opaquePlan_.order[i]];
          const Draw& d = draws_[drawIdx];
          instCpu_[i] = makeInstanceGPU(d, 1.f, drawSssSlots_[drawIdx]);
        }
      });
      if (!ensureBuffer(instBuf_, instCap_, instCpu_.size(), sizeof(InstanceGPU))) {
        lastError_ = "storage buffer de instancias indisponivel";
        releaseImports();
        return;
      }
      GpuZoneScope z(dev_, "upload");
      dev_->updateBuffer(instBuf_, instCpu_.data(), instCpu_.size() * sizeof(InstanceGPU));
    }
    if (useDeferred) {
      if (!defFwdQueue_.empty()) {
        planQueuedBatches(defFwdQueue_, defFwdItemsScratch_, defFwdPlan_, [&](u32 index) {
          const Draw& d = draws_[index];
          return BatchItem{reinterpret_cast<u64>(d.mesh), textureKey(d)};
        }, 4096);
        defFwdInstCpu_.resize(defFwdPlan_.order.size());
        for (size_t i = 0; i < defFwdPlan_.order.size(); ++i) {
          const u32 drawIdx = defFwdQueue_[defFwdPlan_.order[i]];
          defFwdInstCpu_[i] = makeInstanceGPU(draws_[drawIdx], 1.f, drawSssSlots_[drawIdx]);
        }
        if (!ensureBuffer(defFwdInstBuf_, defFwdInstCap_, defFwdInstCpu_.size(), sizeof(InstanceGPU))) {
          lastError_ = "storage buffer de instancias forward-fallback indisponivel";
          releaseImports();
          return;
        }
        GpuZoneScope z(dev_, "upload");
        dev_->updateBuffer(defFwdInstBuf_, defFwdInstCpu_.data(), defFwdInstCpu_.size() * sizeof(InstanceGPU));
      }
      DeferredFrameCB dc{};
      dc.invViewProj = invertMat4(vp);
      dc.view = view;
      dc.camera[0] = cam_.eye.x; dc.camera[1] = cam_.eye.y; dc.camera[2] = cam_.eye.z; dc.sunRt = fc.sunRt;
      for (int k = 0; k < 4; ++k) { dc.aerialColor[k] = fc.aerialColor[k]; dc.aerialParams[k] = fc.aerialParams[k]; }
      dc.screenSize[0] = static_cast<f32>(w_); dc.screenSize[1] = static_cast<f32>(h_);
      dc.isReversedZ = reversedZ_ ? 1.f : 0.f;
      GpuZoneScope z(dev_, "upload");
      dev_->updateBuffer(pipes_.defFrameCb, &dc, sizeof dc);
    }

    // Culling de frustum na GPU (fase 1: so este passe; sombras, prepasso, emissao e transparentes seguem no caminho CPU).
    // Fica ativo no quadro se o compute foi criado, ha lotes e o dispatch cabe (gy <= 65535 grupos); senao o quadro usa o
    // caminho CPU (a fila opaca pode ter instancias fora da tela, que a GPU recorta no rasterizador: so perde desempenho).
    gpuCullFrame_ = gpuCullActive() && opaqueCount > 0 && !opaquePlan_.batches.empty() && opaquePlan_.batches.size() <= 65535u;
    {
      GpuZoneScope cullZone(dev_, "cull");   // tempo de GPU dos computes de culling (so mede se algum rodar)
      if (gpuCullFrame_) gpuCullFrame_ = runGpuCull(opaqueCount, cameraFrustum);
      // Cena persistente: movimento + culling por compute, tambem fora do passe de render (o dispatch nao cabe dentro dele).
      persistFrame_ = persistReady_ && runPersistCull(cameraFrustum);
    }
    // Oclusao por GPU (HiZ): segundo estagio, sobre o que o frustum deixou passar. Zonas proprias: occ_depth, hiz e occlusion.
    // Sem ela (desligada, camera ortografica ou falta de recurso) o desenho usa a saida do frustum, como antes.
    gpuOccFrame_ = gpuCullFrame_ && gpuOcc_ && occReady_ && !cam_.ortho && runGpuOcclusion(opaqueCount, view, cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_)));
    drawCompact_ = gpuOccFrame_ ? occCompactBuf_ : compactBuf_;
    drawArgs_ = gpuOccFrame_ ? occArgsBuf_ : cullArgsBuf_;

    { GpuZoneScope z(dev_, "mirror"); renderMirrorPass(fc, opaqueCount, cameraFrustum, emCamView, bindScene); }   // espelhos: a cena vista pela camera espelhada (antes do opaco)
    GpuZoneScope opaqueZone(dev_, "opaque");
    if (useDeferred) {
      // 1) G-Buffer MRT (RGBA8 albedo+shadow, RGBA16F octN+rough+metal, RGBA16F emissive+sss/cc, R32F clip.z)
      const rhi::TextureId mrtTargets[4] = {defGbuf0_, defGbuf1_, defGbuf2_, defDepth_};
      const f32 mrtClears[4][4] = {{0.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, {depthClear, 0.f, 0.f, 0.f}};
      cl_ = dev_->beginCommands();
      cl_->beginMrt(mrtTargets, 4, depth_, mrtClears, softReady_ ? rhi::kDepthLoad : depthClear);
      cl_->setPipeline(pipes_.defGbufPipe);
      cl_->setUniform(0, pipes_.frameCb);
      if (opaqueCount > 0) cl_->setStorage(0, gpuCullFrame_ ? drawCompact_ : instBuf_);
      u32 batchIndex = 0;
      rhi::PipelineId curPipe = pipes_.defGbufPipe;
      for (const InstanceBatch& b : opaquePlan_.batches) {
        const Draw& d = draws_[renderQueues_.opaque[opaquePlan_.order[b.first]]];
        const rhi::PipelineId want = d.mat.doubleSided ? pipes_.defGbufDsPipe : pipes_.defGbufPipe;
        if (want != curPipe) {
          curPipe = want;
          cl_->setPipeline(curPipe);
          cl_->setUniform(0, pipes_.frameCb);
          if (opaqueCount > 0) cl_->setStorage(0, gpuCullFrame_ ? drawCompact_ : instBuf_);
        }
        bindMaterialTextures(*cl_, d.tex, d.ntex, d.mat.textureNearest, 1u);
        cl_->setVertexBuffer(d.mesh->vertex); cl_->setIndexBuffer(d.mesh->index);
        if (!identityInstBuf_.isNull()) cl_->setInstanceBuffer(identityInstBuf_);
        if (gpuCullFrame_) {
          cl_->drawIndexedIndirect(drawArgs_, batchIndex * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));
          stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)].recordDraw(d.mesh->count, b.count);
        } else {
          recordDraw(*cl_, render::RenderPassId::Opaque, d.mesh->count, b.count, b.first);
        }
        ++batchIndex;
      }
      if (persistFrame_) {
        cl_->setPipeline(pipes_.defGbufPipe);
        cl_->setUniform(0, pipes_.frameCb);
        cl_->setStorage(0, persistCompact_);
        curPipe = pipes_.defGbufPipe;
        for (size_t pbi = 0; pbi < persistBatches_.size(); ++pbi) {
          const PersistBatch& pb = persistBatches_[pbi];
          const GpuMesh& g = upload(*pb.mesh);
          const rhi::PipelineId want = pb.doubleSided ? pipes_.defGbufDsPipe : pipes_.defGbufPipe;
          if (want != curPipe) {
            curPipe = want;
            cl_->setPipeline(curPipe);
            cl_->setUniform(0, pipes_.frameCb);
            cl_->setStorage(0, persistCompact_);
          }
          bindMaterialTextures(*cl_, pb.tex, pb.ntex, pb.textureNearest, 1u);
          cl_->setVertexBuffer(g.vertex); cl_->setIndexBuffer(g.index);
          if (!identityInstBuf_.isNull()) cl_->setInstanceBuffer(identityInstBuf_);
          cl_->drawIndexedIndirect(persistArgs_, static_cast<u32>(pbi * sizeof(rhi::DrawIndexedIndirectArgs)));
          stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)].recordDraw(g.count, pb.count);
        }
      }
      if (emFrame_) {
        for (int sweep = 0; sweep < 2; ++sweep) {
          if (sweep == 1 && !emHasDs_) break;
          cl_->setPipeline(sweep ? pipes_.defGbufEmDsPipe : pipes_.defGbufEmPipe);
          cl_->setUniform(0, pipes_.frameCb);
          cl_->setStorage(0, scene_.instances());
          cl_->setStorage(1, emDrawVis_);
          recordEmDraws(*cl_, render::RenderPassId::Opaque, true, sweep, emDrawArgs_, emCull_.frustum ? &cameraFrustum : nullptr, false, 1u);
        }
      }
      cl_->end(); dev_->submit(*cl_); cl_.reset();

      // 2) Fullscreen Deferred Lighting -> color_ (sky pixels discard, preserving clear_ / clearAlpha_ for skybox)
      {
        auto dl = dev_->beginCommands();
        dl->begin(color_, kNullHandle, clear_.x, clear_.y, clear_.z, clearAlpha_);
        dl->setPipeline(pipes_.defLightPipe);
        dl->setUniform(0, pipes_.defFrameCb);
        dl->setUniform(1, imp_.globals);
        dl->setUniform(2, imp_.sun);
        dl->setUniform(3, pipes_.csmCb);
        dl->setUniform(4, pipes_.iblCb);
        dl->setUniform(5, imp_.grid);
        dl->setUniform(6, pipes_.pointCb);
        dl->setStorage(0, imp_.points);
        dl->setStorage(1, imp_.spots);
        dl->setStorage(2, imp_.cells);
        dl->setStorage(3, imp_.indices);
        dl->setStorage(4, pipes_.sssProfilesBuf);
        for (u32 k = 0; k < 4; ++k) dl->setTexture(k, shColor_[k < shadowCount_ ? k : 0]);
        for (u32 i = 0; i < 4; ++i) dl->setTexture(4 + i, pointStrip_[i < pointCount_ ? i : 0]);
        dl->setTexture(8, aoMap);
        dl->setTexture(9, pipes_.brdfTex);
        dl->setTexture(10, sunVisActive_ ? sunVisTex_ : pipes_.white);
        dl->setTexture(11, giTex_.isNull() ? pipes_.giZero : giTex_);
        dl->setTexture(12, defGbuf0_);
        dl->setTexture(13, defGbuf1_);
        dl->setTexture(14, defGbuf2_);
        dl->setTexture(15, defDepth_);
        dl->setVertexBuffer(pipes_.fsVb); dl->setIndexBuffer(pipes_.fsIb);
        recordDraw(*dl, render::RenderPassId::Opaque, 3, 1);
        dl->end(); dev_->submit(*dl);
      }

      // 3) Forward fallback for non-PBR shaderMode != 0, transmissive, per-object fog, or legacy SSP draws
      if (!defFwdPlan_.order.empty()) {
        auto fl = dev_->beginCommands();
        fl->beginKeep(color_, depth_);
        bindScene(fl.get(), pipes_.pipe);
        fl->setStorage(4, defFwdInstBuf_);
        rhi::PipelineId curFwd = pipes_.pipe;
        for (const InstanceBatch& b : defFwdPlan_.batches) {
          const Draw& d = draws_[defFwdQueue_[defFwdPlan_.order[b.first]]];
          const rhi::PipelineId want = (d.mat.doubleSided && !pipes_.pipeDs.isNull()) ? pipes_.pipeDs : pipes_.pipe;
          if (want != curFwd) {
            curFwd = want;
            bindScene(fl.get(), curFwd);
            fl->setStorage(4, defFwdInstBuf_);
          }
          bindMaterialTextures(*fl, d.tex, d.ntex, d.mat.textureNearest);
          fl->setVertexBuffer(d.mesh->vertex); fl->setIndexBuffer(d.mesh->index);
          if (!identityInstBuf_.isNull()) fl->setInstanceBuffer(identityInstBuf_);
          recordDraw(*fl, render::RenderPassId::Opaque, d.mesh->count, b.count, b.first);
        }
        fl->end(); dev_->submit(*fl);
      }
    } else {
    cl_ = dev_->beginCommands();
    // Prepasso rodou: mantem o depth dele (early-Z). Pipelines opacos usam LESS_EQUAL/GREATER_EQUAL com escrita ligada,
    // entao o que nao esta no prepasso (skipDepthPrepass, persistente, diferencas de culling) ainda desenha certo.
    cl_->begin(color_, depth_, clear_.x, clear_.y, clear_.z, clearAlpha_, softReady_ ? rhi::kDepthLoad : depthClear);
    bindScene(cl_.get(), pipes_.pipe);
    // Caminho GPU: o VS le do buffer compactado (mesma faixa de cada lote, entao DrawIndexedIndirectArgs.firstInstance continua valendo).
    if (opaqueCount > 0) cl_->setStorage(4, gpuCullFrame_ ? drawCompact_ : instBuf_);

    u32 batchIndex = 0;
    rhi::PipelineId curPipe = pipes_.pipe;   // pipeline ligado agora (pipes_.pipe ou a variante dupla face)
    for (const InstanceBatch& b : opaquePlan_.batches) {
      const Draw& d = draws_[renderQueues_.opaque[opaquePlan_.order[b.first]]];
      // Dupla face: troca para o pipeline sem cull (rebind da cena) quando o lote pede; volta ao normal no lote seguinte.
      {
        const rhi::PipelineId want = (d.mat.doubleSided && !pipes_.pipeDs.isNull()) ? pipes_.pipeDs : pipes_.pipe;
        if (want != curPipe) {
          curPipe = want;
          bindScene(cl_.get(), curPipe);
          cl_->setStorage(4, gpuCullFrame_ ? drawCompact_ : instBuf_);
        }
      }
      bindMaterialTextures(*cl_, d.tex, d.ntex, d.mat.textureNearest);
      cl_->setVertexBuffer(d.mesh->vertex); cl_->setIndexBuffer(d.mesh->index);
      if (!identityInstBuf_.isNull()) cl_->setInstanceBuffer(identityInstBuf_);
      if (gpuCullFrame_) {
        // instanceCount vem da GPU; nas estatisticas entra o total do lote (limite superior, so a GPU sabe o visivel).
        cl_->drawIndexedIndirect(drawArgs_, batchIndex * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));
        stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)].recordDraw(d.mesh->count, b.count);
      } else {
        recordDraw(*cl_, render::RenderPassId::Opaque, d.mesh->count, b.count, b.first);
      }
      ++batchIndex;
    }
    // Cena persistente: um draw indireto por lote (instanceCount vem do compute); sem nenhum Draw montado na CPU.
    if (persistFrame_) {
      bindScene(cl_.get(), pipes_.pipe);
      cl_->setStorage(4, persistCompact_);
      curPipe = pipes_.pipe;
      for (size_t pbi = 0; pbi < persistBatches_.size(); ++pbi) {
        const PersistBatch& pb = persistBatches_[pbi];
        const GpuMesh& g = upload(*pb.mesh);
        const rhi::PipelineId want = (pb.doubleSided && !pipes_.pipeDs.isNull()) ? pipes_.pipeDs : pipes_.pipe;
        if (want != curPipe) {
          curPipe = want;
          bindScene(cl_.get(), curPipe);
          cl_->setStorage(4, persistCompact_);
        }
        bindMaterialTextures(*cl_, pb.tex, pb.ntex, pb.textureNearest);
        cl_->setVertexBuffer(g.vertex); cl_->setIndexBuffer(g.index);
        if (!identityInstBuf_.isNull()) cl_->setInstanceBuffer(identityInstBuf_);
        cl_->drawIndexedIndirect(persistArgs_, static_cast<u32>(pbi * sizeof(rhi::DrawIndexedIndirectArgs)));
        stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)].recordDraw(g.count, pb.count);
      }
    }
    // Entity Manager: um draw indireto por (grupo, LOD). Duas varreduras: face unica e dupla face (outro pipeline, sem cull).
    if (emFrame_) {
      for (int sweep = 0; sweep < 2; ++sweep) {
        if (sweep == 1 && !emHasDs_) break;
        bindScene(cl_.get(), sweep ? pipes_.pipeEmDs : pipes_.pipeEm);
        cl_->setStorage(4, scene_.instances());
        cl_->setStorage(6, emDrawVis_);
        recordEmDraws(*cl_, render::RenderPassId::Opaque, true, sweep, emDrawArgs_, emCull_.frustum ? &cameraFrustum : nullptr, false);
      }
    }
    cl_->end(); dev_->submit(*cl_); cl_.reset();
    }
    renderMirrorComposite(vp, cam_.eye);   // espelhos: imagem refletida sobre o plano (antes dos transparentes)
    opaqueTimer.stop();
    opaqueZone.stop();

    // O que falta do quadro (emissao ao pos-processamento) sai de um plano so; o grafo diz o que alguem ainda vai ler.
    const render::ScreenPlan screen = planScreen(rtScreenWanted && softReady_, ssrWanted && softReady_ && !ssr_.isNull(), !outFull_.isNull());
    render::FrameInput want; want.screen = screen;
    want.emission = want.bloom = bloomOn_ && !glow_.isNull();
    want.sss = sssWanted && softReady_;
    want.particles = !pdraws_.empty() && particles_.ready() && partEnabled_;
    want.particleGlow = want.particles && render::ParticlePass::wantsGlow(pdraws_);
    want.volumetric = volOn_;
    want.upscale = fsrWant_ && (fsrOutW_ != w_ || fsrOutH_ != h_);
    want.fxaa = fxaaOn_ && fxaa_.ready();
    want.postFx = postFxOn_ && postFxPass_.ready();
    const render::FramePlan frame = render::planFrame(want);
    if (!frame.plan.ok() && !framePlanWarned_) {
      framePlanWarned_ = true;
      debug().report("TOOL-E149", Severity::Error, std::string("plano do quadro invalido no passe '") + frame.errorName() + "'; todos os passes ligados vao rodar");
    }
    auto runs = [&](render::FramePass p, bool wanted) { return wanted && (!frame.plan.ok() || frame.runs(p)); };

    if (runs(render::FramePass::Emission, want.emission)) {
      planEmission();
      if (!emission_.run(*dev_, {glow_, depth_, pipes_.frameCb, identityInstBuf_, emiCpu_, emiBatches_}, stats_)) lastError_ = "storage buffer de emissao indisponivel";
    }

    // Skybox: preenche o fundo (alfa 0) logo depois dos opacos, ANTES de transparentes e particulas. Ele mistura "por baixo"
    // (pesado pelo alfa do destino); particulas aditivas nao gravam alfa, entao um skybox depois delas as cobria por inteiro
    // e elas so apareciam na frente de malhas (bug visto em 2026-11-28). Antes era feito na CPU depois da leitura
    // (~1,8 ms por quadro a 1280x720) e, com bloom ligado, nem aparecia (a composicao do bloom grava alfa 1 em tudo).
    if (skyWanted_ && skyReady_) { GpuZoneScope gpuZone(dev_, "skybox"); renderSkybox(); }

    // Passe transparente: usa buffer dedicado (transInstBuf_) para preservar integridade dos passes anteriores
    if (!tdraws_.empty() && !pipes_.transPipe.isNull()) {
      render::PassTimer transparentTimer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Transparent)]};
      GpuZoneScope gpuZone(dev_, "transparent");
      const Vec3 eye = cam_.eye;
      auto dist2 = [&](const Draw& d) { const Vec3 p = d.world.transformPoint({0, 0, 0}); const Vec3 q = p - eye; return dot(q, q); };
      // Sprites (alphaBlend) por ultimo e por `sortOrder`; o resto, do mais longe ao mais perto.
      // shortcut: sprite vs vidro 3D fica sempre "sprite na frente"; ordem total simples, trocar por camadas se precisar misturar.
      std::sort(tdraws_.begin(), tdraws_.end(), [&](const Draw& a, const Draw& b) {
        if (a.mat.alphaBlend != b.mat.alphaBlend) return b.mat.alphaBlend;
        if (a.mat.alphaBlend && a.mat.sortOrder != b.mat.sortOrder) return a.mat.sortOrder < b.mat.sortOrder;
        return dist2(a) > dist2(b);
      });
      transparentItemsScratch_.clear();
      transparentItemsScratch_.reserve(tdraws_.size());
      for (const Draw& d : tdraws_) {
        const u64 meshId = reinterpret_cast<u64>(d.mesh);
        transparentItemsScratch_.push_back({meshId, textureKey(d)});
      }
      planAdjacentInstanceBatches(transparentItemsScratch_, transparentPlan_, 4096);
      transCpu_.resize(transparentPlan_.order.size());
      for (size_t i = 0; i < transparentPlan_.order.size(); ++i) {
        const u32 tIdx = transparentPlan_.order[i];
        const Draw& d = tdraws_[tIdx];
        transCpu_[i] = makeInstanceGPU(d, d.mat.opacity, tdrawSssSlots_[tIdx]);
      }
      if (!transCpu_.empty()) {
        if (!ensureBuffer(transInstBuf_, transInstCap_, transCpu_.size(), sizeof(InstanceGPU))) {
          lastError_ = "storage buffer de instancias transparentes indisponivel";
          transparentTimer.stop();
          releaseImports();
          return;
        }
        dev_->updateBuffer(transInstBuf_, transCpu_.data(), transCpu_.size() * sizeof(InstanceGPU));
      }
      auto tl = dev_->beginCommands();
      tl->beginKeep(color_, depth_);
      bindScene(tl.get(), pipes_.transPipe);
      if (!transCpu_.empty()) tl->setStorage(4, transInstBuf_);
      rhi::PipelineId curTrans = pipes_.transPipe;
      for (const InstanceBatch& b : transparentPlan_.batches) {
        const Draw& d = tdraws_[transparentPlan_.order[b.first]];
        {   // dupla face: pipeline transparente sem cull (rebind da cena quando o lote muda)
          const rhi::PipelineId want = (d.mat.doubleSided && !pipes_.transPipeDs.isNull()) ? pipes_.transPipeDs : pipes_.transPipe;
          if (want != curTrans) {
            curTrans = want;
            bindScene(tl.get(), curTrans);
            if (!transCpu_.empty()) tl->setStorage(4, transInstBuf_);
          }
        }
        bindMaterialTextures(*tl, d.tex, d.ntex, d.mat.textureNearest);
        tl->setVertexBuffer(d.mesh->vertex);
        tl->setIndexBuffer(d.mesh->index);
        if (!identityInstBuf_.isNull()) tl->setInstanceBuffer(identityInstBuf_);
        recordDraw(*tl, render::RenderPassId::Transparent, d.mesh->count, b.count, b.first);
      }
      tl->end(); dev_->submit(*tl);
    }

    // SSS fisico separavel em espaco de tela (Burley): mascara apenas malhas modo 1 e suaviza color_ antes de RT/SSR/particulas/bloom.
    if (runs(render::FramePass::Sss, want.sss)) {
      GpuZoneScope gpuZone(dev_, "sss");
      runSssSeparable(view, proj);
    }

    // Cada passe le a imagem que o anterior deixou em `lit`. Passes de tela: RT e SSR, na ordem do plano.
    rtReflActive_ = false; lpRtActive_ = false; rtAccumUsed_ = false;
    rhi::TextureId lit = color_;
    for (u32 k = 0; k < screen.count; ++k) {
      const render::ScreenPass& p = screen.pass[k];
      GpuZoneScope gpuZone(dev_, p.zone);
      if (p.kind == render::ScreenPassKind::Ssr) {
        if (ssrPass_.run(*dev_, gbuf_, lit, ssr_, screenTri(), w_, h_, stats_)) lit = ssr_;
        else passFailed(render::RenderPassId::Ssr);   // segue a imagem de entrada
        continue;
      }
      const bool lp = p.kind == render::ScreenPassKind::LightPrism;
      const rhi::TextureId dst = p.out == render::ScreenImage::Full ? outFull_ : ssr_;
      dispatchRtPass(view, lit, dst, lp, p.effects);
      lit = dst; (lp ? lpRtActive_ : rtReflActive_) = true;
    }
    // Particulas: depois do transparente e antes do bloom (o brilho delas entra no halo).
    partDrawn_ = 0;
    if (runs(render::FramePass::Particles, want.particles)) {
      GpuZoneScope gpuZone(dev_, "particles");
      const rhi::TextureId glow = runs(render::FramePass::ParticleGlow, want.particleGlow && want.emission) ? glow_ : rhi::TextureId{};
      if (!particles_.run(*dev_, pdraws_, {lit, depth_, gbuf_, glow}, pipes_.frameCb, partLight_, softReady_, stats_, partDrawn_)) lastError_ = "storage buffer de particulas indisponivel";
    }
    // Luz volumetrica por cima do que ja foi desenhado (inclusive particulas); a saida vira a entrada do bloom.
    if (runs(render::FramePass::Volumetric, want.volumetric)) {
      GpuZoneScope gpuZone(dev_, "volumetric");
      render::VolumetricPass::Images images{gbuf_, lit, {}, {}};
      for (u32 k = 0; k < 4; ++k) {   // vaga sem mapa neste quadro recebe a textura branca; o shader nao a le
        images.csm[k] = k < shadowCount_ ? shColor_[k] : pipes_.white;
        images.point[k] = k < pointCount_ ? pointStrip_[k] : pipes_.white;
      }
      const rhi::TextureId beams = volumetric_.run(*dev_, images, {pipes_.csmCb, pipes_.pointCb}, screenTri(), w_, h_, &passStats(render::RenderPassId::Volumetric));
      if (!beams.isNull()) lit = beams;
      else passFailed(render::RenderPassId::Volumetric);
    }
    out_ = lit;
    if (runs(render::FramePass::Bloom, want.bloom)) {
      GpuZoneScope gpuZone(dev_, "bloom");
      const rhi::TextureId halo = bloom_.run(*dev_, {lit, glow_, bloomA_, bloomB_, outFull_, ssr_}, screenTri(), {w_, h_, bloomStr_}, stats_);
      if (!halo.isNull()) out_ = halo;
      else passFailed(render::RenderPassId::BloomComposite);
    }
    // FSR 1: amplia a imagem renderizada (w_ x h_) para o tamanho de saida pedido; a leitura (readback) passa a vir dela.
    fsrActive_ = false;
    if (runs(render::FramePass::Upscale, want.upscale)) {
      rhi::TextureId up;
      if (fsr4Use_) { GpuZoneScope gpuZone(dev_, "fsr4"); up = runFsr4(); fsr4Ran_ = !up.isNull(); }
      if (up.isNull() && fsrOk_) up = fsr_.run(out_, w_, h_, fsrOutW_, fsrOutH_, fsrSharp_);   // sem FSR 4 (ou ele falhou): FSR 1 de sempre
      if (!up.isNull()) { out_ = up; fsrActive_ = true; }
      else {   // falhou: desliga o FSR 1 e avisa UMA vez (o chamador amplia pelo caminho normal)
        fsrOk_ = false;
        if (fsrWhy_.empty()) fsrWhy_ = "falha ao rodar o FSR 1";
        if (!fsrWarned_) { fsrWarned_ = true; debug().report("TOOL-W144", Severity::Warning, "FSR 1 desligado: " + fsrWhy_); }
      }
    }
    const u32 outW = fsrActive_ ? fsrOutW_ : w_, outH = fsrActive_ ? fsrOutH_ : h_;
    if (runs(render::FramePass::Fxaa, want.fxaa)) {
      GpuZoneScope gpuZone(dev_, "fxaa");
      const rhi::TextureId aa = fxaa_.run(*dev_, out_, screenTri(), outW, outH, &passStats(render::RenderPassId::Fxaa));
      if (!aa.isNull()) out_ = aa;
      else passFailed(render::RenderPassId::Fxaa);
    }
    postFxApplied_ = false;
    if (runs(render::FramePass::PostFx, want.postFx)) {
      GpuZoneScope gpuZone(dev_, "Post-processing");
      const rhi::TextureId graded = postFxPass_.run(*dev_, out_, screenTri(), outW, outH, postFx_, &passStats(render::RenderPassId::PostFx));
      if (!graded.isNull()) { out_ = graded; postFxApplied_ = true; }
      else passFailed(render::RenderPassId::PostFx);
    }
    releaseImports();
    drawCount_ = static_cast<u32>(opaquePlan_.batches.size()) + emDraws_ + (useDeferred ? static_cast<u32>(defFwdPlan_.batches.size()) : 0u);
  }

  bool readback(std::vector<u8>& rgba, u32& w, u32& h) { return dev_ && dev_->readTexture(out_, rgba, w, h); }
  int readbackAsync(int slot, std::vector<u8>& rgba, u32& w, u32& h) { return dev_ ? dev_->readTextureAsync(out_, slot, rgba, w, h) : -1; }
  void setBloom(bool on, f32 strength) { bloomOn_ = on; bloomStr_ = strength; }
  // Filtro global de texturas: 0=Nearest, 1=Bilinear, 2=Trilinear, 3..6=Anisotropic 2x..16x (padrao 5 = 8x).
  void setTextureFilter(int mode) { texFilter_ = std::clamp(mode, 0, 6); }
  int textureFilter() const { return texFilter_; }
  void setFxaa(bool on) { fxaaOn_ = on; }
  bool fxaaReady() const { return fxaa_.ready(); }
  // Pos-processamento de imagem na GPU (mesma matematica de applyPostFx). Vale so para o proximo end(); passe PostFx inativo para desligar.
  void setPostFx(const PostFx& fx) { postFxOn_ = fx.active(); postFx_ = fx; }
  bool postFxReady() const { return postFxPass_.ready(); }
  bool postFxApplied() const { return postFxApplied_; }   // o ultimo end() ja aplicou o pos-processamento na imagem entregue
  void setAerialFog(const AerialFogSettings& f) { aerialFog_ = f; }
  void setSssPrismatic(bool enabled, Vec3 shadow, Vec3 neutral, Vec3 highlight, f32 wrap, f32 strength);
  void setSssProfiles(const SssProfileGPU* profiles, u32 count, bool anyPhysicalSss);
  bool sssAvailable() const { return sssPass_.ready(); }
  bool reversedZ() const { return reversedZ_; }

  // Escopo 06: pre-processamento em segundo plano (worker thread) + hot-reload atomico de pbr.hlsl / surface_common.hlsl.
  bool requestPbrHotReload();
  // Retorna 0 = nada pronto, 1 = hot-reload aplicado com sucesso, -1 = erro de compilacao (mantem shaders anteriores intactos).
  int pollPbrHotReload(std::string* msgOut = nullptr);
  // ---- FSR 1 (upscale na GPU) ----
  // Pede (on) que end() amplie a cena renderizada em w x h para outW x outH com EASU + RCAS (sharpness 0..1).
  // So vale se fsr1Available(); se o chamador pedir sem suporte, avisa UMA vez e a imagem sai no tamanho de render.
  void setFsr1(bool on, f32 sharpness, u32 outW, u32 outH) {
    fsrWant_ = on; fsrSharp_ = sharpness; fsrOutW_ = outW; fsrOutH_ = outH;
    if (on && !fsrOk_ && !fsrWarned_) { fsrWarned_ = true; debug().report("TOOL-W144", Severity::Warning, "FSR 1 indisponivel neste backend: " + (fsrWhy_.empty() ? std::string("sem suporte") : fsrWhy_)); }
  }
  // O backend e os shaders suportam o FSR 1.
  bool fsr1Available() const { return fsrOk_; }

  // ---- FSR 4 (FidelityFX, Vulkan; docs/planos/motion_vectors.md passo 6b) ----
  // Entradas de um despacho do upscaler: texturas do RHI (o dono do backend as converte em imagens nativas), tudo em resolucao de render
  // exceto `output` (saida). Velocidade em UV (uvAnterior - uvAtual, y para baixo, SEM jitter): o FFX recebe motionScale = renderSize.
  struct Fsr4Frame {
    rhi::TextureId color, depth, motion, output;
    u32 renderW = 0, renderH = 0, outW = 0, outH = 0;
    f32 jitterX = 0.f, jitterY = 0.f;     // pixels de render, -0.5..0.5 (a projecao ja leva esse jitter)
    f32 deltaMs = 16.6f, nearZ = 0.1f, farZ = 100.f, fovY = 1.f;
    bool reset = false;                   // primeiro quadro, corte de camera, troca de cena, mudanca de tamanho, troca de vista
    bool depthInverted = false;           // Reversed-Z (o contexto FFX precisa ser criado com DEPTH_INVERTED)
  };
  // O renderer nao conhece o FFX: quem liga o upscaler (o editor) entrega o despacho e, se quiser, a contagem de fases do FFX.
  struct Fsr4Backend {
    std::function<bool(const Fsr4Frame&)> dispatch;          // nulo = sem FSR 4 nativo; devolve false se falhou (o renderer cai no FSR 1 e para de tentar)
    std::function<int(u32 renderW, u32 outW)> phaseCount;    // opcional: fases de jitter do FFX; sem ela usa a mesma conta do FFX (render::fsrJitterPhaseCount)
  };
  void setFsr4Backend(Fsr4Backend b) { fsr4_ = std::move(b); fsr4Failed_ = false; }
  // Liga o FSR 4 neste quadro (vale se o backend existe, setFsr1 pediu upscale e o render e menor que a saida). Desligado: nada muda.
  void setFsr4Wanted(bool on) { fsr4Wanted_ = on; }
  bool fsr4Active() const { return fsr4Ran_; }             // o ultimo end() usou o FSR 4
  bool fsr4Jittering() const { return fsr4Use_; }          // o ultimo begin() aplicou jitter a projecao
  void fsr4JitterPixels(f32& x, f32& y) const { x = fsr4JitPx_[0]; y = fsr4JitPx_[1]; }
  void cameraJitterNdc(f32& x, f32& y) const { x = cam_.jitterX; y = cam_.jitterY; }
  // O ultimo end() entregou a imagem ampliada pelo FSR 1 (o readback tem outW x outH).
  bool fsr1Active() const { return fsrActive_; }
  const std::string& fsr1Why() const { return fsrWhy_; }
  rhi::TextureId colorTarget() const { return color_; }
  rhi::TextureId outputTexture() const { return out_; }   // alvo final (color_ ou fsrOut_), pronto para Zero-Copy na UI GPU
  rhi::TextureId depthTarget() const { return depth_; }
  // ---- Vetores de movimento (docs/planos/motion_vectors.md) ----
  // Um consumidor (acumulacao temporal do RT, FSR 4) liga com true; desligado (padrao) nada e criado nem desenhado. Vale a partir do
  // proximo end(). Precisa do GBuf (o prepasso roda sozinho se for preciso); camera ortografica fica sem velocidade.
  void setMotionVectorsWanted(bool on) { mvWanted_ = on; }
  // Acumulacao temporal do RT (passo 6a): peso minimo do quadro atual no blend (0.1 padrao; 1 = sem blend, mas com a semente por quadro:
  // so para teste/medicao do ruido bruto). rtAccumHistoryUsed(): o ultimo passe de acumulacao usou historia (falso no 1o quadro e apos reset).
  void setRtTemporalAlpha(f32 a) { rtTemporalAlpha_ = std::clamp(a, 0.02f, 1.f); }
  bool rtAccumHistoryUsed() const { return rtAccumUsed_; }
  // Q-199: captura do dataset do denoiser. Com armed = true, o proximo passe de RT com GI/AO (da vista pedida) roda SEM acumulacao
  // temporal e com a semente `seed`, e entrega o GI/AO bruto de 1 quadro (+ GBuf e cor pre-RT se wantAux). Parado, nada muda.
  struct RtDumpCap {
    bool armed = false, ready = false, fail = false, wantAux = false;
    u32 seed = 0;
    int view = -1;                    // -1 = qualquer vista; depois do 1o quadro o comando fixa a vista
    u32 w = 0, h = 0, fullW = 0, fullH = 0;
    bool lp = false;
    std::vector<f32> giao;            // w*h*4: rgb = GI somado, a = fator de AO (RtPixelOut.giAo)
    std::vector<f32> depth, normal, base, mat;   // w*h*{1,3,3,2}: profundidade de view, normal view-space, cor lit pre-RT, rough/metal
    f32 eye[3]{}, right[3]{}, up[3]{}, fwd[3]{}, proj[2]{};
    f32 denoiseStrength = 0.f; bool denoiseOn = false;
    std::string settings;             // trecho JSON com as configuracoes de RT
  };
  RtDumpCap& rtDump() { return rtDump_; }
  // Vista que vai desenhar neste quadro (0 = Scene, 1 = Game): cada uma guarda o proprio viewProj anterior. Chamar antes de begin().
  void setMotionView(int vi) { mvView_ = std::clamp(vi, 0, kMvViews - 1); }
  // Esquece o quadro anterior de todas as vistas (troca de cena, corte de camera conhecido): o proximo quadro sai com velocidade zero.
  void resetMotionHistory() { for (auto& h : mvHist_) h.reset(); resetMotionObjects(); }
  // Chave estavel do objeto para os draw()/drawMirror() seguintes (0 = sem rastreio). So conta com consumidor de velocidade; o editor
  // chama antes de cada entidade da lista da CPU. Pecas do mesmo objeto recebem a ordem de desenho como sufixo.
  void setMotionKey(u64 key) { mvKey_ = key; mvKeyOrd_ = 0; }
  // Teleporte / troca de cena: esquece as matrizes anteriores dos objetos da CPU (o quadro seguinte tem velocidade de objeto zero).
  void resetMotionObjects() { for (auto& m : mvPrevCpu_) m.clear(); }
  size_t motionCpuTracked() const { size_t n = 0; for (const auto& m : mvPrevCpu_) n += m.prev.size() + m.next.size(); return n; }
  // Alvo RG16F de velocidade em resolucao de render (convencao em motion_vectors.hpp); nulo se o ultimo end() nao gerou velocidade.
  rhi::TextureId motionTexture() const { return mvActive_ ? mvTex_ : kNullHandle; }
  // O passe de velocidade rodou no ultimo end() (nulo = nao houve passe nenhum).
  bool motionPassRan() const { return mvActive_; }
  // Quantos objetos em movimento do EM foram desenhados no passe de velocidade do ultimo end().
  u32 motionObjectsDrawn() const { return mvObjDrawn_; }
  u32 width() const { return w_; }
  u32 height() const { return h_; }
  u32 draws() const { return drawCount_; }
  // ---- Culling de frustum na GPU (compute + draw indireto), fase 1: so o passe opaco principal ----
  // Liga/desliga. Mesmo ligado, so vale se o backend tem compute+indirect e o shader foi criado (gpuCullActive()).
  void setGpuCulling(bool on) { gpuCull_ = on; }
  bool gpuCullActive() const { return gpuCull_ && dev_ && !pipes_.cullPipe.isNull() && !pipes_.cullCb.isNull(); }
  // O ultimo quadro usou o caminho GPU no passe opaco.
  bool gpuCullUsedLastFrame() const { return gpuCullFrame_; }
  // Opacos visiveis pelo frustum da CPU no ultimo quadro (referencia para comparar com a GPU).
  u32 cpuVisibleOpaque() const { return cpuVisibleOpaque_; }
  // Le da GPU (espera o fim do quadro: so para teste/bench) a soma de instanceCount dos draws indiretos do ultimo quadro.
  bool readGpuVisibleCount(u32& out);
  // Medicao (TOOL_BENCH_SYNC=1): espera a GPU terminar o trabalho enviado, lendo de volta um buffer pequeno (args indiretos do ultimo
  // quadro; a leitura faz WaitForIdle). Sem isto o tempo por quadro e so o da CPU: com a CPU quase ociosa a GPU fica atras na fila.
  bool benchSync();
  size_t cachedMeshes() const { return geomCache_.cachedMeshes(); }
  const render::RenderViewStats& renderStats() const { return stats_; }
  const LightPrism::ClusterSystem* clusters() const { return clusters_.get(); }
  // Total de uploads do BatchCB desde a criacao (um por lote desenhado). Diferenca entre dois quadros = uploads por quadro.
  u64 batchCbUploads() const { return batchCbUploads_; }

  // ---- Oclusao por GPU (HiZ), docs/planos/34_OCLUSAO_GPU.md ----
  // Segundo estagio do culling dos opacos: depois do frustum, desenha os oclusores (filtro de 8 px) num alvo R32F de profundidade
  // linear, reduz a piramide HiZ (maximo por nivel) e testa a esfera de cada instancia contra ela. Conservador: na duvida, visivel.
  // Precisa do culling GPU ativo no quadro (compute + indirect) e de camera em perspectiva.
  void setGpuOcclusion(bool on) { gpuOcc_ = on; }
  // Os shaders e pipelines da oclusao existem (backend com compute + indirect, nao GL).
  bool gpuOcclusionAvailable() const { return dev_ && occReady_; }
  // O ultimo quadro rodou o teste de oclusao na GPU.
  bool gpuOcclusionUsedLastFrame() const { return gpuOccFrame_ || emOccFrame_; }
  // Le da GPU (espera o fim do quadro: so teste/bench) a posicao mundial (translacao da matriz) de cada instancia que o desenho
  // indireto final do passe opaco vai desenhar. Serve para conferir a oclusao objeto a objeto.
  bool readGpuVisiblePositions(std::vector<std::array<f32, 3>>& out);

  // Libera a textura da GPU de um Texture::id que saiu do cache da CPU (recarga/edicao). Sem isso ficava orfa ate o fim.
  void forgetTexture(u64 id);
  size_t cachedTextures() const { return texs_.size(); }

  void forget(const Mesh& m) {
    if (!dev_) return;
    if (geomCache_.forget(*dev_, m)) emAccelValid_ = false;
  }

private:
  void recordDraw(rhi::ICommandList& commands, render::RenderPassId pass, u32 indexCount, u32 instances, u32 firstInstance = 0) {
    commands.drawIndexed(indexCount, instances, firstInstance);
    stats_.passes[static_cast<std::size_t>(pass)].recordDraw(indexCount, instances);
  }

  using GpuMesh = render::GpuMesh;
  using Draw = GpuDraw;
  using Target = GpuTarget;
  using Imports = GpuImports;
  // Chave de lote de textura: nearest (1 bit) + albedo (31 bits) + normal map (31 bits) + dupla face (1 bit).
  // Instancias com chaves diferentes nunca entram no mesmo lote (textura/sampler/pipeline mudam por lote).
  static u64 textureKey(const Draw& d) {
    auto pack = [](const rhi::TextureId& t) -> u64 { return t.isNull() ? 0u : (static_cast<u64>(t.generation & 0x7FFFu) << 16) | (t.index & 0xFFFFu); };
    return (static_cast<u64>(d.mat.textureNearest ? 1u : 0u) << 63) | (pack(d.tex) << 32) | (pack(d.ntex) << 1) | (d.mat.doubleSided ? 1u : 0u);
  }
  template <typename T, typename = void> struct HasSssMode : std::false_type {};
  template <typename T> struct HasSssMode<T, std::void_t<decltype(std::declval<const T&>().mode)>> : std::true_type {};
  template <typename T, typename = void> struct HasSssProfileIdx : std::false_type {};
  template <typename T> struct HasSssProfileIdx<T, std::void_t<decltype(std::declval<const T&>().profileIdx)>> : std::true_type {};
  template <typename T, typename = void> struct HasSssToGpu : std::false_type {};
  template <typename T> struct HasSssToGpu<T, std::void_t<decltype(std::declval<const T&>().toGpu())>> : std::true_type {};

  static u8 localSssMode(const Material::LocalSss& s);
  static u8 localSssProfileIdx(const Material::LocalSss& s);
  static SssProfileGPU localSssToGpu(const Material::LocalSss& s);
  void prepareSssFrame(const render::Frustum& cameraFrustum);
  // Alvos dos efeitos deste quadro (lazy_target.hpp): so os que o plano dos passes de tela ou o bloom usam.
  void acquireEffectTargets(const render::ScreenPlan& plan);
  bool sssFrame() const { return anyPhysicalSss_ && !sssMaskDraws_.empty() && sssPass_.ready() && !gbuf_.isNull(); }
  render::PassStats& passStats(render::RenderPassId id) { return stats_.passes[static_cast<std::size_t>(id)]; }
  // Um aviso por passe ate o renderer ser recriado; o quadro segue sem o efeito.
  void passFailed(render::RenderPassId id) {
    const u32 bit = 1u << static_cast<u32>(id);
    if (!(failedPasses_ & bit)) debug().report("TOOL-W167", Severity::Warning, std::string("Efeito '") + render::renderPassName(id) + "' nao pode ser desenhado (falta de memoria de video?); o quadro segue sem ele");
    failedPasses_ |= bit;
  }
  void runSssSeparable(const Mat4& view, const Mat4& proj);
  // Lotes dos emissivos do quadro em emiCpu_ e emiBatches_.
  void planEmission();

  static Mat4 toTool(const LightPrism::Mat4& m) { Mat4 r; for (int c = 0; c < 4; ++c) for (int k = 0; k < 4; ++k) r.m[c][k] = m.m[k][c]; return r; }

  void buildShadowQueue(ShadowQueue& queue, const render::Frustum& frustum, bool csm,
                       const std::vector<const Draw*>& casters, bool appendInstances = true, f32 texelWorld = 0.f);

  void appendShadowInstances(ShadowQueue& queue);

  PointFaceSignature pointShadowFaceSignature(const ShadowLight& light, u32 face, const ShadowQueue& queue) const;

  // TLAS do sol (passo 2 da sombra por raio na GPU): uma instancia por malha estatica desenhada neste quadro, com a matriz de
  // mundo. O `userId` da instancia e o indice do Draw em draws_ (o passo de sombra o usa para achar o objeto). Malhas dinamicas
  // ficam de fora (o BLAS seria refeito a cada quadro). Liga so com fr.rtShadows (rtSun_); sem isso o TLAS e liberado.
  void buildDrawSunAccel();
  void buildEmSunAccel(u64 uid, u64 cSer, u64 lSer, bool needNonCasters);
  void commitSunTlas(bool needInstBuf, u64 drawSig, bool emActive);
  void buildSunAccel();

  std::pair<u32, u32> sunVisSize() const {
    const u32 div = (rtScale_ == 2) ? 4u : ((rtScale_ == 1) ? 2u : 1u);
    return {std::max(1u, (w_ + div - 1u) / div), std::max(1u, (h_ + div - 1u) / div)};
  }

  // Memoria da visibilidade do sol, pedida antes de abrir mao das cascatas: se faltar, a sombra continua por elas.
  bool prepareSunVis();

  // O mapa fica velho enquanto nao e desenhado: o cache cai para a volta redesenhar todas as cascatas.
  void skipCascades();

  // Passo 3 da sombra por raio: grava a visibilidade do sol por pixel em sunVisBuf_ (1 = iluminado, 0 = na sombra), com o GBuf
  // deste quadro (prepasso) e o TLAS de buildSunAccel. A camera vem da matriz de vista: eixos nas linhas 0..2 (lookAt).
  // Chamada logo depois do prepasso; so com perspectiva (a reconstrucao da posicao nao vale para ortografica).
  void dispatchSunVis(const Mat4& view);

  // Passe unificado de RT na GPU (useLightPrism=false -> DXR/RayQuery; useLightPrism=true -> Light Prism GPU BVH).
  // Suporta escala de resolucao (Full/Half/Quarter) e denoiser matematico bilateral (depth + normal edge-aware).
  RtReflCB buildRtReflCB(const Mat4& view, u32 rtW, u32 rtH, u32 flags, bool dumpCap, bool accumOn) const;
  void dispatchRtPass(const Mat4& view, rhi::TextureId srcTex, rhi::TextureId dstTex, bool useLightPrism, u32 flags);

  // Q-199: le para a CPU o GI/AO bruto deste passe (e, se pedido, GBuf e cor pre-RT amostrados na resolucao do RT). Leitura sincrona:
  // so roda no comando rt.dump, nunca no uso normal.
  void rtDumpCapture(const RtReflCB& cb, u32 rtW, u32 rtH, rhi::TextureId srcTex, bool useLightPrism);

  // Grava o dispatch de rt_accum.hlsl na lista do RT (mesma lista: o buffer do RT passa de UAV a SRV com a transicao dentro dela).
  // Devolve o buffer acumulado deste quadro (o que o composite deve ler) ou nulo se falhou. A historia vale so se: o passo de velocidade
  // deste quadro teve quadro anterior valido (MotionHistory: nao e o 1o quadro, nem apos reset, corte de camera, troca de cena ou de
  // tamanho), o RT tem o mesmo tamanho e a mesma configuracao (backend/escala/efeitos) e a vista nao ficou parada por mais de 4 quadros.
  rhi::BufferId recordRtAccum(rhi::ICommandList& cl, u32 rtW, u32 rtH, bool useLightPrism, u32 flags);

  void releaseEmBlasCache();

  void releaseSunAccel();

  // Desenha os lotes de particulas pedidos no quadro. Teste de profundidade ligado e escrita desligada (nao tapam nada que
  // esta na frente e nao escondem outras particulas); alfa ja chega ordenado. Lotes "bloom" tambem somam (cor * emissive)
  // no alvo de brilho, que o bloom da engine borra e compoe.
  // Passe do skybox (ver skybox.hlsl): um triangulo de tela cheia sobre color_, blend "por baixo", sem profundidade.
  // Base da camera = a do applySkybox da CPU (frente, direita = frente x up, cima = direita x frente).
  // Passe do skybox para qualquer alvo e camera (principal ou espelho planar): blend "por baixo" sobre alfa 0.
  void renderSkyboxTo(rhi::TextureId target, u32 targetW, u32 targetH, const Camera& cam);

  void renderSkybox() { renderSkyboxTo(color_, w_, h_, cam_); }

  // Alvos de cor e profundidade do espelho i, na escala pedida. Recriados quando a tela muda de tamanho.
  void ensureMirrorTargets(u32 i, f32 resScale);

  // Passe de espelhos (antes do opaco). Para cada espelho ativo, visivel, dentro de maxDist e de frente para a camera:
  // renderiza no alvo do espelho tanto a lista da CPU quanto o Entity Manager / cena persistente (GPU) e o Skybox.
  struct MirrorRun { u32 first, count; const Draw* d; };
  void collectMirrorCpuDraws(u32 i, const MirrorDraw& md, const render::mirror::Plane& pl, std::vector<MirrorRun>& runs);
  void setupMirrorEmAndPersist(u32 i, const MirrorDraw& md, const render::mirror::Plane& pl,
                               const render::EmView& mainEmView, bool hasEm, bool hasPersist,
                               Camera& mc, Mat4& mview, render::Frustum& mFrustum, bool& emMir, bool& persistMir);
  template <class BindScene>
  void renderMirrorPass(const FrameCB& base, size_t opaqueCount, const render::Frustum& mainFrustum,
                        const render::EmView& mainEmView, BindScene&& bindScene) {
    for (u32 i = 0; i < kMaxMirrors; ++i) mirrorActive_[i] = false;
    const bool mirrorSky = skyWanted_ && skyReady_ && !cam_.ortho;
    const bool hasEm = emFrame_ && !pipes_.pipeEmDs.isNull(), hasPersist = persistFrame_ && !pipes_.pipeDs.isNull();
    const bool hasCpuOpaque = opaqueCount > 0 && !opaquePlan_.batches.empty() && !pipes_.pipeDs.isNull();
    if (!mirrorReady_ || mirrors_.empty() || (!hasCpuOpaque && !hasEm && !hasPersist && !mirrorSky)) return;
    bool anyEmCull = false, anyPersistCull = false;
    for (size_t mi = 0; mi < mirrors_.size() && mi < kMaxMirrors; ++mi) {
      const MirrorDraw& md = mirrors_[mi];
      if (!md.s.on || md.s.strength <= 0.f || md.s.maxDist <= 0.f) continue;
      if (md.mesh && md.mesh->bounds.valid) {
        const Vec3 mc = md.world.transformPoint({md.mesh->bounds.center[0], md.mesh->bounds.center[1], md.mesh->bounds.center[2]});
        const f32 msc = std::max({length(Vec3{md.world.m[0][0], md.world.m[0][1], md.world.m[0][2]}),
                                  length(Vec3{md.world.m[1][0], md.world.m[1][1], md.world.m[1][2]}),
                                  length(Vec3{md.world.m[2][0], md.world.m[2][1], md.world.m[2][2]})});
        if (length(cam_.eye - mc) - md.mesh->bounds.radius * msc >= md.s.maxDist) continue;
      }
      const u32 i = static_cast<u32>(mi);
      const render::mirror::Plane pl = render::mirror::planeOf(md.world);
      if (!render::mirror::cameraSeesFront(cam_.eye, pl)) continue;
      std::vector<MirrorRun> runs;
      if (hasCpuOpaque) collectMirrorCpuDraws(i, md, pl, runs);
      if (runs.empty() && !hasEm && !hasPersist && !mirrorSky) continue;
      if (runs.empty()) ensureMirrorTargets(i, md.s.resScale);
      Camera mc; Mat4 mview; render::Frustum mFrustum{}; bool emMir = false, persistMir = false;
      setupMirrorEmAndPersist(i, md, pl, mainEmView, hasEm, hasPersist, mc, mview, mFrustum, emMir, persistMir);
      anyEmCull = anyEmCull || emMir; anyPersistCull = anyPersistCull || persistMir;
      if (runs.empty() && !emMir && !persistMir && !mirrorSky) continue;
      FrameCB mfc = base; mfc.sunRt = 0.f; mfc.viewProj = mirrorVp_[i]; mfc.view = mview;
      mfc.camera[0] = mc.eye.x; mfc.camera[1] = mc.eye.y; mfc.camera[2] = mc.eye.z;
      dev_->updateBuffer(mirrorFrameCb_[i], &mfc, sizeof mfc);
      auto c = dev_->beginCommands();
      c->begin(reflColor_[i], reflDepth_[i], clear_.x, clear_.y, clear_.z, 0.f, reversedZ_ ? 0.f : 1.f);
      if (!runs.empty()) {
        bindScene(c.get(), pipes_.pipeDs); c->setTexture(9, pipes_.white);
        if (normalSlot_) c->setTexture(kGiMapSlot, pipes_.giZero);
        c->setUniform(0, mirrorFrameCb_[i]); c->setStorage(4, mirrorInstBuf_[i]);
        for (const MirrorRun& r : runs) {
          bindMaterialTextures(*c, r.d->tex, r.d->ntex, r.d->mat.textureNearest);
          c->setVertexBuffer(r.d->mesh->vertex); c->setIndexBuffer(r.d->mesh->index);
          if (!identityInstBuf_.isNull()) c->setInstanceBuffer(identityInstBuf_);
          c->drawIndexed(r.d->mesh->count, r.count, r.first);
        }
      }
      if (persistMir) {
        bindScene(c.get(), pipes_.pipeDs); c->setTexture(9, pipes_.white);
        if (normalSlot_) c->setTexture(kGiMapSlot, pipes_.giZero);
        c->setUniform(0, mirrorFrameCb_[i]); c->setStorage(4, persistCompact_);
        for (size_t pbi = 0; pbi < persistBatches_.size(); ++pbi) {
          const PersistBatch& pb = persistBatches_[pbi]; const GpuMesh& g = upload(*pb.mesh);
          bindMaterialTextures(*c, pb.tex, pb.ntex, pb.textureNearest);
          c->setVertexBuffer(g.vertex); c->setIndexBuffer(g.index);
          if (!identityInstBuf_.isNull()) c->setInstanceBuffer(identityInstBuf_);
          c->drawIndexedIndirect(persistArgs_, static_cast<u32>(pbi * sizeof(rhi::DrawIndexedIndirectArgs)));
        }
      }
      if (emMir) {
        bindScene(c.get(), pipes_.pipeEmDs); c->setTexture(9, pipes_.white);
        if (normalSlot_) c->setTexture(kGiMapSlot, pipes_.giZero);
        c->setUniform(0, mirrorFrameCb_[i]); c->setStorage(4, scene_.instances()); c->setStorage(6, scene_.visible());
        recordEmDraws(*c, render::RenderPassId::Opaque, true, -1, scene_.args(), &mFrustum, false);
      }
      c->end(); dev_->submit(*c);
      if (mirrorSky) renderSkyboxTo(reflColor_[i], reflW_[i], reflH_[i], mc);
      mirrorActive_[i] = true;
    }
    if (anyEmCull) scene_.cull(mainEmView, emCull_, false);
    if (anyPersistCull) runPersistCull(mainFrustum);
  }

  // Composicao dos espelhos renderizados neste quadro: a imagem refletida sobre o plano, pelo alfa do mirror.hlsl.
  void renderMirrorComposite(const Mat4& vp, Vec3 eye);

  // Passe de velocidade (motion.hlsl): (a) camera em tela cheia a partir do GBuf.w e do viewProj do quadro anterior; (b) so os objetos
  // em movimento do EM, com teste de profundidade menor-igual contra o depth do prepasso. Limites: o objeto e desenhado no LOD 0
  // (se o culling escolheu um LOD mais grosso, a borda pode ficar so com o movimento de camera); o caminho legado (lista draws_ da
  // CPU) nao tem matriz anterior e fica so com o movimento de camera; mais de kMvMaxObjects objetos em movimento: o excedente tambem.
  size_t collectMotionObjects(int vi);
  void recordMotionPasses(Target& tgt, size_t emCount);
  void runMotionVectors(const Mat4& view, const Mat4& proj, const Mat4& vp);

  // FSR 4: o backend grava o upscale (cor out_ em resolucao de render -> RGBA16F na de saida) e uma copia leva o resultado ao formato de cor
  // do renderer, com alfa 1 (o FFX nao escreve alfa). Devolve a textura final ou nulo (o chamador cai no FSR 1; falha de despacho desliga o FSR 4).
  rhi::TextureId runFsr4();


  render::FullscreenTriangle screenTri() const { return {pipes_.fsVb, pipes_.fsIb}; }
  void fullscreenPass(rhi::TextureId target, rhi::PipelineId pipe, rhi::BufferId cb, std::initializer_list<rhi::TextureId> texs, rhi::BufferId storage = kNullHandle, render::PassStats* stat = nullptr) {
    render::drawFullscreen(*dev_, screenTri(), target, {}, pipe, {cb}, texs, storage, stat);
  }

  // Dentro de uma Indirect Light Probe posta pelo usuario vale a sonda dele, pelo peso dela.
  void updateDdgi2() {
    const f32 weight = indirectOn_ ? 1.f - indirectWeight_ : 1.f;
    ddgi2On_ = ddgi_.wanted() && !cam_.ortho && !gbuf_.isNull() && weight > 0.f;
  }
  bool ddgiHardware() const { return dev_ && rtBackend_ != 1 && dev_->supportsRayTracing() && ddgi_.hardwareReady(); }
  render::DdgiPass::Scene ddgiScene() const;

  rhi::TextureId runDdgi2(const Mat4& view, const Mat4& proj);

  void releaseImports() {
    for (auto h : imports_) if (dev_) dev_->destroy(h);
    imports_.clear(); imp_ = Imports{};
  }

  GpuMesh& upload(const Mesh& m) { return geomCache_.upload(*dev_, m, frame_); }

  void ensureShadowTargets(u32 res);

  void ensurePointTargets(u32 res);

  void release();

  GpuPipelineStore pipes_;

  rhi::IDevice* dev_ = nullptr;
  // Sombra do sol por raio (GPU): TLAS do quadro, capacidade dele, instancias montadas e se o quadro pediu o efeito.
  rhi::AccelId tlas_ = kNullHandle;
  u32 tlasCap_ = 0;
  u64 tlasSig_ = 0;
  u64 rtInstSig_ = 0;
  u64 lastDrawSig_ = 0;
  bool lastEmActive_ = false;
  std::vector<rhi::AccelInstance> accelInst_;
  u64 emAccelContentSerial_ = 0, emAccelLayoutSerial_ = 0, emAccelLayerMask_ = 0, emAccelUid_ = 0;
  bool emAccelValid_ = false, emAccelNonCasters_ = false;
  std::vector<rhi::AccelInstance> emAccelInst_;
  std::vector<RtInstInfo> emRtInstCpu_;
  struct EmBlasEntry { rhi::AccelId blas; u32 version = 0; i32 vertexOffset = 0; u32 indexOffset = 0; };
  std::unordered_map<u32, EmBlasEntry> emBlasCache_;
  u64 emBlasLayoutSerial_ = 0, emBlasUid_ = 0;
  rhi::BufferId emBlasVb_, emBlasIb_;
  bool rtSun_ = false;
  u64 rtLayerMask_ = ~0ull;
  // Visibilidade do sol por pixel (sunvis.hlsl): pipeline de compute, buffer de saida (um f32 por pixel) e o estado do quadro.
  rhi::BufferId sunVisBuf_;
  u32 sunVisCap_ = 0;
  bool sunVisReady_ = false;
  rhi::TextureId sunVisTex_;            // SunVisMap: visibilidade por pixel na resolucao da tela
  bool sunVisActive_ = false, sunVisWarned_ = false, sunBeams_ = false;   // mapa por raio em uso; falta de memoria ja avisada; feixe do sol ou janela
  render::SunShadowPlan sunPlan_;
  Vec3 sunTo_{0.f, 1.f, 0.f};   // direcao da superficie ate o sol (do LightFrame)
  f32 sunMaxDist_ = 60.f;       // alcance do raio de sombra em metros (do LightFrame)
  // Passe unificado de RT na GPU (DXR/RayQuery + Light Prism GPU BVH + Hibrido + Denoiser Bilateral + Escala de Resolucao).
  bool rtRefl_ = false, rtReflReady_ = false, rtReflActive_ = false, rtSunHas_ = false;
  bool lpRtReady_ = false, lpRtActive_ = false, lpBvhValid_ = false;
  bool lazyRt_ = false, rtPipesBuilt_ = false, rtWarmStarted_ = false;   // RT preguicoso (ver setLazyRt)
  std::future<void> rtWarmFut_;
  bool rtAo_ = false, rtGi_ = false, rtLocalShadows_ = false, rtDenoise_ = true;
  int rtBackend_ = 0, rtScale_ = 0;
  bool rtTemporal_ = false, rtAccumUsed_ = false, rtAccumReady_ = false;
  bool rtAoSkipped_ = false, rtViewActive_ = true;
  u32 rtDispatchCount_ = 0;
  f32 rtTemporalAlpha_ = 0.1f;
  RtDumpCap rtDump_;
  // Acumulacao temporal do RT: cbuffer igual a rt_accum.hlsl e a historia por vista (Scene/Game): saida acumulada e metadados
  // (profundidade, contagem, gbuf.xy) em ping-pong. Reset: ver recordRtAccum.
  RtAccumView rtAccum_[2];
  // O RT em modo temporal pede os vetores de movimento (como o FSR 4): ha efeito com ruido por quadro para acumular.
  bool rtTemporalWanted() const { return rtTemporal_ && (rtGi_ || rtAo_ || rtLocalShadows_ || rtSun_); }
  u32 rtAoRays_ = 16, rtGiRays_ = 2, rtSunSamples_ = 1, rtLocalLightCount_ = 0;
  f32 rtReflMaxDist_ = 50.f, rtReflStrength_ = 1.f, rtReflRoughCutoff_ = 0.55f, rtReflBlur_ = 1.f, rtSunIntensity_ = 1.f;
  f32 rtAoRadius_ = 0.6f, rtGiDist_ = 8.f, rtSunSoftness_ = 0.02f, rtDenoiseStrength_ = 0.85f;
  Vec3 rtSunColor_{1.f, 1.f, 1.f}, rtSkyColor_{0.25f, 0.35f, 0.5f};
  std::vector<RtInstInfo> rtInstCpu_;
  std::vector<RtLocalLight> rtLightsCpu_;
  rhi::BufferId rtInstBuf_, rtLightsBuf_, rtReflBuf_;
  rhi::BufferId lpEmBuf_;   // emissores para o GI do Light Prism (ver RtEmTri)
  u32 lpEmCap_ = 0, lpEmCount_ = 0;
  f32 lpEmTotalPower_ = 0.f;
  bool lpEmValid_ = false;
  u64 lpEmSig_ = 0;
  void uploadEmitters(std::vector<RtEmTri>& em, u64 sig);
  // Amostragem direta de emissor no GI do Light Prism (MIS). setRtGiDirectLight(false) desliga, para comparar.
  bool rtGiDirect_ = true;
  bool rtDxrNee_ = false;   // ultimo passe DXR usou a amostragem direta de emissor (ver rtDxrDirectEmitters)
  rhi::BufferId lpBvhNodes_, lpBvhVerts_, lpBvhMats_;
  rhi::BufferId lpTlasNodes_, lpInst_;   // TLAS e instancias (sempre ligados; no modo plano sao 1 folha e 1 instancia)
  u32 rtInstCap_ = 0, rtLightsCap_ = 0, rtReflCap_ = 0;
  u32 lpBvhNodesCap_ = 0, lpBvhVertsCap_ = 0, lpBvhMatsCap_ = 0, lpTlasCap_ = 0, lpInstCap_ = 0;
  bool lpTwoLevel_ = false;   // o conteudo atual dos buffers da BVH e de dois niveis (senao plano)
  u64 lpBlasGen_ = 0;         // geracao das BLAS ja enviadas
  std::vector<u8> lpMirrorTlas_, lpMirrorInst_;
  // Copia na CPU do ultimo envio da BVH do Light Prism: um Refit mantem tamanho e ordem, entao so os blocos que mudaram sobem.
  std::vector<u8> lpMirrorNodes_, lpMirrorVerts_, lpMirrorMats_;
  // Envia so os blocos de 64 KB diferentes do ultimo envio. Com 100 mil instancias e um objeto andando, a BVH inteira (~30 MB)
  // custava ~10 ms por atualizacao no PCIe x4 da RX 6500 XT; o Refit muda poucos blocos (folhas do objeto e o caminho ate a raiz).
  void uploadChanged(rhi::BufferId buf, std::vector<u8>& mirror, const void* data, size_t bytes, bool full);
  u64 lpBvhSig_ = 0;
  // FSR 1: passe, pedido do chamador e estado (disponivel / ativo no ultimo quadro / aviso ja dado).
  render::Fsr1Pass fsr_;
  bool fsrOk_ = false, fsrWant_ = false, fsrActive_ = false, fsrWarned_ = false;
  f32 fsrSharp_ = 0.2f; u32 fsrOutW_ = 0, fsrOutH_ = 0; std::string fsrWhy_;
  std::unique_ptr<LightPrism::IGraphicsDevice> lp_;
  std::unique_ptr<LightPrism::ClusterSystem> clusters_;
  u64 batchCbUploads_ = 0;
  rhi::BufferId identityInstBuf_, instBuf_, transInstBuf_, shadowInstBuf_, prepassInstBuf_;
  u32 identityInstCap_ = 0, instCap_ = 0, transInstCap_ = 0, shadowInstCap_ = 0, prepassInstCap_ = 0;
  // Culling GPU: pipeline de compute, cbuffer de planos, descritores de lote, buffer compactado (UAV+SRV) e args indiretos.
  rhi::BufferId cullBatchBuf_, compactBuf_, cullArgsBuf_;
  u32 cullBatchCap_ = 0, compactCap_ = 0, cullArgsCap_ = 0;
  std::vector<CullBatchGPU> cullBatchCpu_;
  std::vector<rhi::DrawIndexedIndirectArgs> cullArgsCpu_;
  bool gpuCull_ = true, gpuCullFrame_ = false;
  // Oclusao GPU (HiZ): pipelines, buffers do estagio 2, piramides por tamanho de vista e os buffers que o passe opaco desenha
  // (drawCompact_/drawArgs_ = saida do frustum, ou do teste de oclusao quando ele rodou no quadro).
  bool gpuOcc_ = false, gpuOccFrame_ = false, emOccFrame_ = false, occReady_ = false, occEmReady_ = false;
  rhi::BufferId occCompactBuf_, occArgsBuf_, emOccVis_, emOccArgs_, drawCompact_, drawArgs_, emDrawVis_, emDrawArgs_;
  u32 occCompactCap_ = 0, occArgsCap_ = 0, emOccVisCap_ = 0, emOccArgsCap_ = 0;
  std::unordered_map<u64, HizSet> hizSets_;
  // Entity Manager (EM2): cena persistente na GPU (scene_), pipelines com VS por indirecao e o cache de texturas por grupo.
  render::GpuScene scene_;
  render::EntityManager* em_ = nullptr;
  render::EmCullSettings emCull_;
  bool emReady_ = false, emShadowReady_ = false, emFrame_ = false, emHasDs_ = false, emUpdateFailed_ = false;
  u32 emDraws_ = 0;
  struct EmGroupDraw { rhi::TextureId tex, ntex; bool ds = false; bool nearest = false; };
  std::vector<EmGroupDraw> emGroupDraw_;
  u64 emGroupSerial_ = ~0ull;
  // Cena persistente (experimento --gpu-motion): pipeline de movimento+culling, buffers imutaveis e lotes fixos.
  struct PersistBatch { const Mesh* mesh = nullptr; rhi::TextureId tex, ntex; bool doubleSided = false; bool textureNearest = false; u32 first = 0, count = 0; };
  rhi::BufferId persistInst_, persistMotion_, persistBatchBuf_, persistCompact_, persistArgs_;
  std::vector<PersistBatch> persistBatches_;
  std::vector<rhi::DrawIndexedIndirectArgs> persistArgsCpu_;
  bool persistReady_ = false, persistFrame_ = false;
  u32 persistCount_ = 0, persistMaxCount_ = 0;
  f32 persistTime_ = 0.f;
  u64 persistBuildBytes_ = 0, persistBuilds_ = 0;
  u32 cpuVisibleOpaque_ = 0;
  std::vector<InstanceGPU> instCpu_, emiCpu_, transCpu_;
  std::vector<render::EmissionPass::Batch> emiBatches_;
  std::vector<Mat4> ecsPartWorlds_;
  std::vector<Vec3> ecsPartAlbedo_, ecsPartEmissive_;
  std::vector<PrepassInstanceGPU> prepassCpu_;
  std::array<ShadowQueue, LightPrism::kMaxCsmCascades> csmQueues_;
  std::array<ShadowQueue, kMaxPointShadowLights * kMaxPointShadowFaces> pointQueues_;
  std::vector<const Draw*> shadowCasters_, shadowDrawsScratch_;
  std::vector<render::SphereBounds> shadowCasterBounds_;
  std::vector<render::RenderQueueItem> queueItems_;
  render::RenderQueues renderQueues_;
  std::vector<BatchItem> opaqueItemsScratch_, prepassItemsScratch_, emissionItemsScratch_, transparentItemsScratch_, shadowItemsScratch_;
  BatchPlan opaquePlan_, prepassPlan_, emissionPlan_, transparentPlan_;
  std::vector<ShadowInstanceGPU> shadowInstances_;
  bool indirectOn_ = false;                     // sonda de luz indireta ativa neste quadro (ver setIndirectProbe)
  LightPrism::Ibl::Sh9 indirectSh_{};           // SH9 da sonda (ja multiplicada pela intensidade)
  f32 indirectWeight_ = 0.f;
  rhi::TextureId pointStrip_[kMaxPointShadowLights], pointDepth_;
  u32 pointW_ = 0, pointCount_ = 0, pointRes_ = 512;
  bool pointOn_ = false, ssaoOn_ = false;
  bool ssrOn_ = false;
  // ---- Vetores de movimento (motion.hlsl) ----
  // MotionCB (208 B): igual ao cbuffer do shader. Objeto em movimento: mundo atual e anterior (128 B), lido por Objs[batchInfo.x].
  static constexpr int kMvViews = 2;            // Scene e Game
  static constexpr u32 kMvMaxObjects = 4096;    // objetos em movimento por quadro; o excedente fica so com o movimento de camera
  bool mvWanted_ = false, mvReady_ = false, mvObjReady_ = false;
  bool mvOn_ = false;                           // este quadro gera velocidade
  bool mvActive_ = false;                       // o ultimo end() gerou velocidade
  int mvView_ = 0;
  u32 mvObjDrawn_ = 0;
  u64 emUid_ = 0;
  render::MotionHistory mvHist_[kMvViews];
  render::MotionPrevWorlds mvPrevCpu_[kMvViews];   // mundo anterior dos draws da CPU com chave, por vista (vazio sem consumidor)
  u64 mvKey_ = 0; u32 mvKeyOrd_ = 0; bool mvKeyOn_ = false;
  std::vector<const GpuMesh*> mvCpuMesh_;          // malha de cada objeto da CPU no passe de velocidade (mesma ordem de mvObjCpu_ depois dos do EM)
  u32 mvHistW_[kMvViews] = {}, mvHistH_[kMvViews] = {};
  u64 mvHistFrame_[kMvViews] = {};
  std::chrono::steady_clock::time_point mvHistT_[kMvViews] = {};   // instante do ultimo step() de cada vista (dt do corte por giro)
  rhi::TextureId mvTex_;
  // FSR 4 (passo 6b): backend, estado por vista e alvos. fsr4Use_ vale o quadro inteiro (decidido em begin()): jitter, velocidade e despacho andam juntos.
  Fsr4Backend fsr4_;
  bool fsr4Wanted_ = false, fsr4Use_ = false, fsr4Failed_ = false, fsr4Ran_ = false, fsr4Reset_ = false;
  int fsr4Idx_[2] = {-1, -1};                      // fase de jitter por vista (Scene e Game tem cameras independentes)
  f32 fsr4JitPx_[2] = {0.f, 0.f};                  // jitter deste quadro em pixels (o que o FFX recebe)
  f32 fsr4Dt_ = 16.6f; std::chrono::steady_clock::time_point fsr4T_[2]{};
  int fsr4LastView_ = -1; u32 fsr4LastOutW_ = 0, fsr4LastOutH_ = 0;
  rhi::TextureId fsr4Depth_, fsr4Raw_, fsr4Final_;  // profundidade R32F (res. de render), saida do FFX RGBA16F e a copia no formato de cor (res. de saida)
  // Q-006: alvos de pos-processo por tamanho (Scene e Game renderizam em tamanhos diferentes no mesmo quadro). Os membros
  // sunVisTex_/fsr4Raw_/fsr4Final_ apontam para a entrada da vista atual; quem libera e o cache.
  struct Fsr4Pair { rhi::TextureId raw, final; bool isNull() const { return raw.isNull() || final.isNull(); } };
  render::TargetLru sunVisLru_, giHalfLru_, giBlurLru_, giLru_;
  render::SizeLru<Fsr4Pair, 3> fsr4Lru_;
  // Cria o alvo (w, h, fmt) so se ainda nao existe para esse tamanho; devolve o handle (nulo se a criacao falhar).
  rhi::TextureId cachedTarget(render::TargetLru& lru, u32 w, u32 h, rhi::Format fmt, bool storage) { return render::cachedTarget(*dev_, lru, w, h, fmt, storage); }
  void releaseTargetCaches();
  rhi::BufferId mvObjBuf_, mvArgsBuf_;
  u32 mvObjCap_ = 0, mvArgsCap_ = 0;
  std::vector<MotionObjGPU> mvObjCpu_;
  std::vector<rhi::DrawIndexedIndirectArgs> mvArgsCpu_;
  std::vector<u32> mvMovedScratch_;
  // ---- Espelho planar (docs/planos/54) ----
  static constexpr u32 kMaxMirrors = 4;   // espelhos por quadro: cada um renderiza a cena de novo, na sua escala
  struct MirrorDraw { const GpuMesh* mesh = nullptr; Mat4 world; render::mirror::Settings s; u32 drawIndex = ~0u; };
  std::vector<MirrorDraw> mirrors_;
  bool mirrorReady_ = false;
  rhi::TextureId reflColor_[kMaxMirrors], reflDepth_[kMaxMirrors];
  u32 reflW_[kMaxMirrors] = {}, reflH_[kMaxMirrors] = {};
  rhi::BufferId mirrorFrameCb_[kMaxMirrors], mirrorCb_[kMaxMirrors], mirrorInstBuf_[kMaxMirrors];
  u32 mirrorInstCap_[kMaxMirrors] = {};
  Mat4 mirrorVp_[kMaxMirrors];
  bool mirrorActive_[kMaxMirrors] = {};
  int aoMethod_ = 0;
  rhi::TextureId giTex_;                // GiMap deste quadro (do cache de alvos)
  render::DdgiPass ddgi_;               // GI por sondas na GPU
  u32 failedPasses_ = 0;                // um bit por RenderPassId ja avisado
  bool ddgi2On_ = false;                // o quadro atual usa ddgi_
  u32 lpTlasCount_ = 0, ddgiPointCount_ = 0, ddgiSpotCount_ = 0;
  bool volOn_ = false;
  std::vector<ParticleDraw> pdraws_;   // pedidos do quadro
  u32 partDrawn_ = 0;
  bool partEnabled_ = true, softReady_ = false;
  render::ParticlePass::Light partLight_;
  bool fxaaOn_ = false, postFxOn_ = false, postFxApplied_ = false, framePlanWarned_ = false;
  PostFx postFx_;
  // Skybox na GPU (renderSkybox): shader, pipeline, constantes e o pedido do quadro (drawSkybox).
  SkyboxDraw sky_{};
  bool skyReady_ = false, skyWanted_ = false;
  std::array<std::array<PointFaceCache, kMaxPointShadowFaces>, kMaxPointShadowLights> pointFaceCache_{};
  u32 pointFaces_[kMaxPointShadowLights] = {};
  ShadowLight pointLights_[kMaxPointShadowLights];
  Mat4 pointVp_[kMaxPointShadowLights][kMaxPointShadowFaces];
  std::vector<rhi::BufferId> imports_;
  Imports imp_{};
  struct TexCacheKey {
    u64 id = 0;
    render::MipMode mode = render::MipMode::Color;
    bool operator==(const TexCacheKey& o) const { return id == o.id && mode == o.mode; }
  };
  struct TexCacheHash {
    size_t operator()(const TexCacheKey& k) const noexcept {
      return std::hash<u64>{}(k.id) ^ (static_cast<size_t>(k.mode) * 0x9E3779B97F4A7C15ull);
    }
  };
  std::unordered_map<TexCacheKey, rhi::TextureId, TexCacheHash> texs_;
  int texFilter_ = 5;   // padrao: Anisotropic 8x
  rhi::SamplerId activeSampler(bool nearest) const {
    return pipes_.filterSamplers[static_cast<size_t>(nearest ? 0 : std::clamp(texFilter_, 0, 6))];
  }
  // OpenGL usa GLSL com sampler combinado; D3D12/D3D11/Vulkan usam samplers imutaveis na root signature.
  void bindMaterialTextures(rhi::ICommandList& c, rhi::TextureId albedo, rhi::TextureId normal, bool nearest, u32 normalSlot = kNormalMapSlot) const;
  rhi::TextureId makeWhite() { const u8 px[4] = {255, 255, 255, 255}; return dev_->createTexture({1, 1, 1, rhi::Format::RGBA8, false}, px); }
  Draw makeDraw(const GpuMesh* g, const Mat4& world, const Material& mat);
  rhi::TextureId shColor_[LightPrism::kMaxCsmCascades], shDepth_; u32 shW_ = 0; int shRes_ = 0;
  u32 shadowCount_ = 0;
  bool shadowOn_ = false, open_ = false, shadowSkip_ = false, shadowValid_ = false;
  Mat4 cascadeVp_[LightPrism::kMaxCsmCascades];
  // Cache por cascata (LightPrism::CascadeCache): ultimo viewProj/texel/profundidade desenhados e assinatura dos casters.
  LightPrism::CascadeCache csmCache_;
  LightPrism::CsmCascadeGPU cascadeRendered_[LightPrism::kMaxCsmCascades]{};
  u64 csmCasterKey_ = 0;
  f32 cascadeTexel_[LightPrism::kMaxCsmCascades]{};
  bool cascadeRender_[LightPrism::kMaxCsmCascades]{}, csmKeyValid_ = false;
  int shadowView_ = -1;
  std::string lastError_;
  Camera cam_; Vec3 clear_; f32 clearAlpha_ = 1.f; f32 cam_zNear_ = 0.1f, cam_zFar_ = 100.f;
  std::vector<Draw> draws_;
  std::vector<Draw> tdraws_;
  std::vector<u32> sortOrder_, sortKeys_;       // indices e chaves da ordenacao de draws_ em end()

  static InstanceGPU makeInstanceGPU(const Draw& d, f32 alpha, u8 sssSlot = 0u);

  bool ensureBuffer(rhi::BufferId& buf, u32& cap, size_t required, size_t stride,
                    rhi::BufferUsage usage = rhi::BufferUsage::Storage, bool dynamic = false, bool vertexBuffer = false) {
    return render::growBuffer(*dev_, buf, cap, required, stride, usage, dynamic, vertexBuffer);
  }

  bool ensureIdentityInstBuf(u32 needed);

  // Entity Manager: texturas e dupla face de cada grupo (refeito so quando a tabela de grupos muda ou um grupo vazio e reativado).
  void refreshEmGroupDraws();

  // Grava os draws indiretos do Entity Manager via Mega-Buffer Unificado (1 bind VB/IB por passe).
  void recordEmDraws(rhi::ICommandList& c, render::RenderPassId pass, bool withTex, int dsFilter, rhi::BufferId argsBuf,
                     const render::Frustum* frustum = nullptr, bool shadowSides = false, u32 normalSlot = kNormalMapSlot);

  // Roda o compute de culling dos lotes opacos (opaquePlan_) sobre instBuf_ -> compactBuf_ + args indiretos (cullArgsBuf_).
  // Chamado fora de qualquer render pass. Devolve false se algum recurso faltar (o quadro cai no caminho CPU).
  bool runGpuCull(size_t opaqueCount, const render::Frustum& fr);

  // ---- Oclusao por GPU: recursos ----
  // Piramide HiZ de um tamanho de vista: niveis R32F (0 = profundidade linear dos oclusores) e o depth buffer do passe de oclusores.
  // O RHI nao expoe vista de mip nem UAV de textura no compute: cada nivel e uma textura propria, reduzida por pixel shader e lida
  // no compute com Texture2D.Load (setTexture em pipeline de compute). Ver docs/planos/34_OCLUSAO_GPU.md.
  // Cria shaders, pipelines e cbuffers da oclusao GPU. Opcional: qualquer falha deixa occReady_ falso (o editor cai na oclusao CPU).
  void initOcclusionEm(rhi::IDevice& dev, const rhi::ShaderDesc& ov, const rhi::ShaderDesc& oc, const rhi::PipelineDesc& od, const rhi::PipelineDesc& cd);
  void initOcclusionGpu(rhi::IDevice& dev, const std::string& hlslDir);

  // Piramide do tamanho atual (cria na primeira vez e guarda por tamanho, como os alvos: Scene e Game alternam tamanhos).
  HizSet* ensureHiz();
  void destroyHiz(HizSet& s);

  // Oclusao Hi-Z na GPU para o Entity Manager: 1) desenha oclusores (>= 8 px, <= 2048 tris) em lvl[0]; 2) reduz piramide Hi-Z;
  // 3) EmOcclusionCullCS testa cada instancia visivel no frustum contra o Hi-Z e grava VisOut + DrawArgs (emOccVis_/emOccArgs_).
  void reduceHizPyramid(HizSet* hz, u32 W, u32 H, f32 clearVal);
  void recordEmOccDepth(HizSet* hz, const Mat4& proj, const render::Frustum& camFrustum, u32 ng);
  bool runEmGpuOcclusion(const Mat4& view, const Mat4& proj, const render::Frustum& camFrustum);

  // Oclusao por GPU. Fora de qualquer render pass; roda DEPOIS de runGpuCull (usa compactBuf_, cullArgsBuf_ e cullBatchBuf_ dele).
  //  1) occ_depth: desenha os oclusores (so opacos, filtro de 8 px no VS) no nivel 0 do HiZ, com o buffer compactado do frustum;
  //  2) hiz      : reduz os niveis seguintes (maximo por 2x2);
  //  3) occlusion: compute que testa a esfera de cada instancia e compacta as que sobram em occCompactBuf_ + occArgsBuf_.
  // Devolve false (sem tocar no desenho) se faltar recurso ou nao houver oclusor: o quadro segue com a saida do frustum.
  // CONSERVADOR: lote de dupla face, malha densa (> kOccluderMaxTris) e bounds invalidos nao sao oclusores; o teste do compute
  // deixa visivel tudo que for duvidoso (ver occlusion_cull.hlsl). Nunca esconde um objeto visivel.
  void recordGpuOccDepth(HizSet* hz, const Mat4& proj, const std::vector<u32>& occBatches);
  bool runGpuOcclusion(size_t opaqueCount, const Mat4& view, const Mat4& proj);

  // Movimento + culling da cena persistente: grava o tempo e os args zerados e despacha o compute (1 dispatch para todos os lotes).
  // Fora de qualquer render pass. Devolve false se algo faltar (o quadro simplesmente nao desenha a cena persistente).
  bool runPersistCull(const render::Frustum& fr);

  void addDraw(Draw&& d);
  bool normalSlot_ = false;                // pipeline tem o slot kNormalMapSlot (normal map)
  rhi::TextureId color_, depth_, gbuf_, aoRaw_, ao_;
  rhi::TextureId ssr_;   // saida do SSR ou do RT
  rhi::TextureId glow_;
  rhi::TextureId bloomA_, bloomB_, outFull_;
  rhi::TextureId out_;
  bool bloomOn_ = false; f32 bloomStr_ = 0.8f;
  bool reversedZ_ = false;
  AerialFogSettings aerialFog_{};
  f32 sssShadow_[4] = {0.25f, 0.18f, 0.35f, 0.3f};
  f32 sssNeutral_[4] = {0.7f, 0.6f, 0.55f, 1.f};
  f32 sssHighlight_[4] = {1.f, 0.95f, 0.8f, 0.f};
  std::string hlslDir_;
  bool shaderReloadBusy_ = false;
  std::future<std::string> shaderReloadFut_;
  render::RenderViewStats stats_{};
  render::AoPass aoPass_;
  render::BloomPass bloom_;
  render::EmissionPass emission_;
  render::FxaaPass fxaa_;
  render::ParticlePass particles_;
  render::PostFxPass postFxPass_;
  render::SsrPass ssrPass_;
  render::SssPass sssPass_;
  render::VolumetricPass volumetric_;
  rhi::TextureId sssMask_, sssTmp_;
  std::array<SssProfileGPU, 64> sssProfilesCpu_{}, frameSssProfiles_{};
  std::vector<SssMaskDraw> sssMaskDraws_;
  std::vector<render::SssPass::Mask> sssMasks_;
  std::vector<u8> drawSssSlots_, tdrawSssSlots_;
  u32 sssCallerCount_ = 0;
  bool sssCallerAnyPhysical_ = false, sssCallerSet_ = false, sssProfilesDirty_ = false, anyPhysicalSss_ = false;
  bool ensureDeferredTargets();
  RenderPath renderPath_ = RenderPath::ForwardPlus;
  bool defReady_ = false, defWarned_ = false;
  rhi::BufferId defFwdInstBuf_;
  u32 defFwdInstCap_ = 0;
  rhi::TextureId defGbuf0_, defGbuf1_, defGbuf2_, defDepth_;
  std::vector<u32> defFwdQueue_;
  std::vector<BatchItem> defFwdItemsScratch_;
  BatchPlan defFwdPlan_;
  std::vector<InstanceGPU> defFwdInstCpu_;
  void destroyTarget(Target& t);
  rhi::Format colorFmt_ = rhi::Format::RGBA8_SRGB;
  std::unordered_map<u64, Target> targets_;
  u64 frame_ = 0;
  std::unique_ptr<rhi::ICommandList> cl_;
  render::GpuGeometryCache geomCache_;
  u32 w_ = 0, h_ = 0, drawCount_ = 0;
};

} // namespace tool
