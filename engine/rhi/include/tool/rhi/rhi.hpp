// ToolEngine - RHI: interface unica de GPU. Backends: Diligent (Vulkan/DX12/WebGPU/GLES)
// e Null (testes/servidor). Shaders sao HLSL, compilados offline para cada alvo.
#pragma once
#include "tool/core/handle.hpp"
#include "tool/core/types.hpp"
#include "tool/debug/debug.hpp"
#include "tool/rhi/memory_ledger.hpp"

#include <memory>
#include <string>
#include <vector>

namespace tool::rhi {

// Backend grafico concreto escolhido em tempo de execucao (Null = sem GPU).
enum class Backend : u8 { Null, Vulkan, D3D12, WebGPU, GLES, D3D11, Count };
// Plataforma-alvo; define a ordem de preferencia dos backends (ver backendPriority).
enum class Platform : u8 { Windows, Linux, Android, Web, UWP, MacOS, Count };

// Nome curto do backend (vulkan, d3d12, ...), para logs e diagnosticos.
inline const char* toString(Backend b) {
  static const char* n[] = {"null", "vulkan", "d3d12", "webgpu", "gles", "d3d11"};
  return n[static_cast<int>(b)];
}

// Ordem de preferencia por plataforma (secao de multi-API). `available` diz o que o dispositivo suporta.
inline std::vector<Backend> backendPriority(Platform p) {
  switch (p) {
  case Platform::Windows: return {Backend::D3D12, Backend::D3D11, Backend::Vulkan, Backend::GLES};
  case Platform::UWP: return {Backend::D3D12, Backend::D3D11};
  case Platform::Linux: return {Backend::Vulkan, Backend::GLES};
  case Platform::Android: return {Backend::Vulkan, Backend::GLES};
  case Platform::Web: return {Backend::WebGPU, Backend::GLES}; // GLES == WebGL2
  case Platform::MacOS: return {Backend::Vulkan}; // via MoltenVK
  default: return {};
  }
}

// Escolhe o backend: se forced estiver em available, usa-o; senao segue backendPriority(p).
// forced = Count significa sem preferencia. Forcado indisponivel gera aviso (TOOL-W120). Sem nada, devolve Null.
inline Backend chooseBackend(Platform p, const std::vector<Backend>& available, Backend forced = Backend::Count) {
  if (forced != Backend::Count) {
    for (Backend a : available)
      if (a == forced) return forced;
    debug().report("TOOL-W120", Severity::Warning, std::string("backend forcado indisponivel: ") + toString(forced));
  }
  for (Backend b : backendPriority(p))
    for (Backend a : available)
      if (a == b) return b;
  return Backend::Null; // fail-safe: roda sem GPU
}

// Formatos de textura do RHI: cor (RGBA/BGRA), ponto flutuante e profundidade.
// None = sem attachment de profundidade (PSO de passes so de cor, como o HiZ): sem isso o Diligent avisa que o DSV nao confere.
// R8 (1 canal, 0..1) e R11G11B10F (HDR sem alfa, 4 bytes) existem para reduzir banda: AO, visibilidade do sol e glow.
// RG16F (2 canais half) guarda os vetores de movimento (motion.hlsl).
enum class Format : u8 { RGBA8, RGBA8_SRGB, BGRA8, RGBA16F, R32F, D32F, D24S8, BC1_UNORM, BC4_UNORM, BC3_UNORM, BC5_UNORM, BC7_UNORM, R8, R11G11B10F, RG16F, None };
// Descarte de faces: None, Back (padrao) ou Front.
enum class CullMode : u8 { None, Back, Front };
// Uso de um buffer: vertices, indices, uniform (cbuffer) ou storage (StructuredBuffer).
// StorageRW = buffer lido/escrito pela GPU em compute (UAV, StructuredBuffer/RWStructuredBuffer);
// Indirect = argumentos de draw indireto (DrawIndexedIndirectArgs), tambem gravavel por compute (UAV raw).
enum class BufferUsage : u8 { Vertex, Index, Uniform, Storage, StorageRW, Indirect };

// Layout dos argumentos de drawIndexedIndirect (igual ao D3D12/Vulkan/Diligent: 5 x 32 bits).
struct DrawIndexedIndirectArgs { u32 indexCount = 0, instanceCount = 0, firstIndex = 0; i32 baseVertex = 0; u32 firstInstance = 0; };
// Estagio do shader: vertex, pixel (fragment) ou compute.
enum class ShaderStage : u8 { Vertex, Pixel, Compute };

// Descricao de um buffer: tamanho em bytes, uso, se muda por quadro, stride (storage) e se tambem e vertex buffer (MDI).
// `rayTracing` = o buffer pode ser fonte de geometria de um BLAS (BIND_RAY_TRACING), sem copia extra.
struct BufferDesc { size_t size = 0; BufferUsage usage = BufferUsage::Vertex; bool dynamic = false; u32 elementStride = 0; bool vertexBuffer = false; bool rayTracing = false; };
// Descricao de uma textura 2D: dimensoes, niveis de mip, formato e se e alvo de renderizacao.
// `storage` = a textura tambem pode ser escrita como UAV/imagem de armazenamento (ex.: saida de um upscaler externo como o FSR 4).
// `isCube` = TextureCube de 6 faces (+X,-X,+Y,-Y,+Z,-Z) para IBL / mapas de reflexo / skybox.
struct TextureDesc { u32 width = 1, height = 1, mips = 1; Format format = Format::RGBA8; bool renderTarget = false; bool storage = false; bool isCube = false; };
// `source` = HLSL (backends reais compilam para SPIR-V/GLSL/DXIL); `bytecode` = binario ja compilado (opcional).
enum class ShaderLang : u8 { HLSL, GLSL };
// Descricao de um shader: codigo HLSL/GLSL (ou bytecode), estagio e nome da funcao de entrada.
// `rayQuery` = o shader usa RayQuery (ray tracing inline): compila em SM 6.5 (exigido pelo DXR 1.1 no D3D12).
// `separateSamplers` = desliga combined texture samplers no Diligent (samplers imutaveis na root signature).
struct ShaderDesc { ShaderLang lang = ShaderLang::HLSL; ShaderStage stage = ShaderStage::Vertex; std::string entry = "main"; std::string name; std::string source; std::vector<u8> bytecode; bool rayQuery = false; bool separateSamplers = false; };
// Modo de filtragem de textura (amostrador).
enum class FilterMode : u8 { Nearest, Bilinear, Trilinear, Anisotropic };
// Modo de enderecamento de UV fora de 0..1.
enum class AddressMode : u8 { Wrap, Clamp };
// Descricao de um amostrador (sampler) de textura.
struct SamplerDesc {
  FilterMode filter = FilterMode::Anisotropic;
  AddressMode addressU = AddressMode::Wrap;
  AddressMode addressV = AddressMode::Wrap;
  u8 maxAnisotropy = 8; // usado quando filter == Anisotropic (1..16)
};
// Sampler fixo de pipeline (D3D12 static sampler / Vulkan immutable sampler): zero descritores dinamicos por draw.
struct ImmutableSampler { std::string name; SamplerDesc desc; };
// Atributo de vertice na ordem da entrada do vertex shader (location 0, 1, 2...). `components` = numero de floats.
struct VertexAttrib { u32 components = 3; u32 offset = 0; };
// Estado fixo do pipeline grafico: shaders vs/ps, depth, blend, cull, layout de vertices e nomes dos slots.
struct PipelineDesc {
  Handle vs, ps;
  bool depthTest = true, depthWrite = true, depthReverse = false, blend = false;
  // Blend premultiplicado (ONE, INV_SRC_ALPHA) para UI e sprites com cor ja multiplicada por alfa. Tem prioridade sobre `blend`.
  bool blendPremultiplied = false;
  // Blend aditivo (ONE, ONE): soma a cor do pixel ao alvo (fogo, brilho, particulas aditivas). Tem prioridade sobre os outros.
  bool blendAdditive = false;
  // Blend "por baixo" (cor: INV_DEST_ALPHA, DEST_ALPHA; alfa: INV_DEST_ALPHA, ONE): so pinta onde o alvo ainda tem alfa 0
  // (substitui a cor de limpeza) e completa o alfa. Usado pelo skybox,
  // que preenche o fundo depois da cena sem tocar na geometria. Tem prioridade sobre blendPremultiplied e blend.
  bool blendUnder = false;
  Format color = Format::RGBA8_SRGB, depth = Format::D32F;
  // Se vazio, alvo unico (`color`). Se nao vazio, MRT com ate 8 alvos (blend desabilitado em RT1..N-1).
  std::vector<Format> colorFormats;
  CullMode cull = CullMode::Back;
  std::vector<VertexAttrib> layout; u32 vertexStride = 0;
  // Quando true, adiciona ATTRIB<layout.size()> no slot 1 (PER_INSTANCE, uint32) para Multi-Draw Indirect (VisIdx).
  bool instanceIndexSlot = false;
  std::vector<std::string> uniformNames; // slot i -> nome do cbuffer no HLSL
  std::vector<std::string> textureNames; // slot i -> textura no shader de pixel; esta interface nao expoe sampler (Load/texelFetch = Nearest)
  std::vector<std::string> storageNames; // slot i -> nome de um StructuredBuffer somente leitura (SRV) em VS e PS (setStorage)
  std::vector<std::string> accelNames;   // slot i -> nome de um RaytracingAccelerationStructure no compute (setAccel; ray query)
  std::vector<ImmutableSampler> immutableSamplers; // samplers fixos no estagio pixel ou compute (D3D12 static / Vulkan immutable)
  std::string name;
  // Pipeline de COMPUTE: se `cs` nao for nulo, vs/ps sao ignorados e o pipeline e de compute. Os slots usam
  // uniformNames (cbuffer), storageNames (SRV de leitura), storageRWNames (UAV, setStorageRW), textureRWNames (RWTexture2D UAV, setTextureRW)
  // e textureNames (textura lida no compute; setTexture; so texturas de cor/renderTarget, a profundidade D32F nao e legivel).
  Handle cs;
  std::vector<std::string> storageRWNames; // slot i -> nome de um RWStructuredBuffer/RWByteAddressBuffer no compute
  std::vector<std::string> textureRWNames; // slot i -> nome de uma RWTexture2D (UAV, TextureDesc::storage=true) no compute
};

using BufferId = Handle;
// Estrutura de aceleracao (BLAS ou TLAS) para ray tracing por GPU: handle opaco criado pelo IDevice.
using AccelId = Handle;
// Geometria de triangulos de um BLAS. Os vertices ficam em `vertices` (posicao float3 no inicio de cada stride) a partir de
// `vertexOffsetBytes`; os indices em `indices` (u32, ou u16 se indices16) a partir de `indexOffsetBytes`. indexCount 0 = sem indice (vertexCount/3).
struct AccelGeometry {
  BufferId vertices{}; u32 vertexStride = 0; u32 vertexCount = 0; u64 vertexOffsetBytes = 0;
  BufferId indices{}; u32 indexCount = 0; u64 indexOffsetBytes = 0; bool indices16 = false;
};
// Instancia de um TLAS: BLAS + transformacao 3x4 (linha-maior, como o Mat4 do motor sem a ultima linha) + id de usuario (24 bits).
struct AccelInstance { AccelId blas{}; float transform[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; u32 userId = 0; };
using TextureId = Handle;
using SamplerId = Handle;
using ShaderId = Handle;
using PipelineId = Handle;

// Contadores de um quadro (draws, triangulos, trocas de pipeline, uploads, submits). Lidos por frameStats().
struct DrawStats {
  u32 draws = 0, triangles = 0, pipelineSwitches = 0, bufferUploads = 0;
  u32 submitCount = 0, flushCount = 0;
};

// Diferenca campo a campo entre dois instantaneos de DrawStats (after - before).
inline DrawStats drawStatsDelta(const DrawStats& after, const DrawStats& before) {
  return {
    after.draws - before.draws,
    after.triangles - before.triangles,
    after.pipelineSwitches - before.pipelineSwitches,
    after.bufferUploads - before.bufferUploads,
    after.submitCount - before.submitCount,
    after.flushCount - before.flushCount
  };
}

// Lista de comandos gravavel; o backend a executa. Mantida simples de proposito.
inline constexpr f32 kDepthLoad = -1.f;   // valor de clearDepthVal que preserva o depth
class ICommandList {
public:
  // Destrutor virtual: a lista e destruida pela interface.
  virtual ~ICommandList() = default;
  // clearDepthVal < 0 (kDepthLoad) NAO limpa a profundidade: o passe reaproveita o depth ja gravado (prepasso).
  // Abre a lista limpando o alvo com a cor (r, g, b, a) e profundidade `clearDepthVal` (0.0 para Reversed-Z). Depth pode ser nulo.
  virtual void begin(TextureId target, TextureId depth, f32 r, f32 g, f32 b, f32 a, f32 clearDepthVal = 1.f) = 0; // depth pode ser nulo
  // Abre a lista com ate 8 alvos de cor (MRT) e profundidade opcional. Se `clears` nao for nulo, limpa cada RT[i] com clears[i].
  virtual void beginMrt(const TextureId* targets, u32 count, TextureId depth, const f32 (*clears)[4], f32 clearDepthVal = 1.f) {
    if (count >= 1 && targets) {
      if (clears) begin(targets[0], depth, clears[0][0], clears[0][1], clears[0][2], clears[0][3], clearDepthVal);
      else {
        beginKeep(targets[0], depth);
        if (!depth.isNull() && clearDepthVal >= 0.f) clearDepth(clearDepthVal);
      }
    }
  }
  // Troca o alvo sem limpar nada (para passes que reaproveitam a profundidade). depth pode ser nulo.
  virtual void setTargets(TextureId, TextureId) {}
  // Abre a lista SEM limpar o alvo (passes extras, como o transparente): equivale a begin() sem clear.
  virtual void beginKeep(TextureId target, TextureId depth) = 0;
  // Limpa somente o depth target atual, preservando a cor. depth pode ser nulo apenas se este metodo nao for chamado.
  virtual void clearDepth(f32 depth = 1.f) = 0;
  // Define o pipeline (shaders e estado fixo) para os proximos draws.
  virtual void setPipeline(PipelineId p) = 0;
  // Liga o buffer de vertices (slot 0).
  virtual void setVertexBuffer(BufferId b) = 0;
  // Liga o buffer de indices (inteiros de 32 bits).
  virtual void setIndexBuffer(BufferId b) = 0;
  // Liga um buffer uniforme ao slot; o nome vem de PipelineDesc::uniformNames (chamar apos setPipeline).
  virtual void setUniform(u32 slot, BufferId b) = 0;
  // Liga uma textura ao slot de PipelineDesc::textureNames.
  virtual void setTexture(u32 slot, TextureId t) = 0; // textura criada com renderTarget=true pode ser lida no shader (ex.: mapa de sombra)
  // Liga textura + sampler no slot (padrao: ignora sampler e chama setTexture(slot, t)).
  virtual void setTextureSampler(u32 slot, TextureId t, SamplerId /*s*/) { setTexture(slot, t); }
  // Viewport (e scissor) dentro do alvo atual, em pixels. begin() ja define o alvo inteiro; use isto para desenhar
  // varias faces num alvo empilhado (mapa de sombra de cubo em uma textura R x 6R). Chamar depois de begin().
  virtual void setViewport(u32 x, u32 y, u32 w, u32 h) = 0;
  // Buffer estruturado somente leitura (StructuredBuffer) no slot de PipelineDesc::storageNames, ligado em VS e PS.
  virtual void setStorage(u32 /*slot*/, BufferId /*b*/) {}
  // Desenha indexCount indices com `instances` instancias, a partir do inicio do index buffer.
  virtual void drawIndexed(u32 indexCount, u32 instances) = 0;
  // Mesmo drawIndexed com instancia inicial (firstInstance). Padrao cai em drawIndexed(indexCount, instances).
  virtual void drawIndexed(u32 indexCount, u32 instances, u32 /*firstInstance*/) { drawIndexed(indexCount, instances); }
  // Recorte (scissor) em pixels do alvo atual. Padrao depois de begin()/setViewport: alvo inteiro.
  virtual void setScissor(u32 x, u32 y, u32 w, u32 h) = 0;
  // Desenha a partir de um deslocamento do index buffer (firstIndex), sem base de vertice. Usado para desenhar
  // lotes diferentes de um mesmo buffer dentro de um quadro.
  virtual void drawIndexedRange(u32 firstIndex, u32 indexCount, u32 instances = 1) = 0;
  // ---- Compute / GPU-driven (padrao: no-op, para backends sem suporte; ver IDevice::supportsCompute) ----
  // Despacha o compute shader do pipeline ligado (setPipeline com PipelineDesc::cs) em gx*gy*gz grupos.
  // Pode ser chamado dentro ou fora de begin()/end() (compute nao usa alvo de render), mas nao dentro de um render pass ativo no Vulkan:
  // chame antes de begin() ou depois de end(). Barreiras UAV->SRV/INDIRECT sao feitas pelo backend.
  virtual void dispatch(u32 /*gx*/, u32 /*gy*/, u32 /*gz*/) {}
  // Liga o buffer (BufferUsage::StorageRW ou Indirect) como UAV ao slot de PipelineDesc::storageRWNames.
  virtual void setStorageRW(u32 /*slot*/, BufferId /*b*/) {}
  // Liga uma textura (TextureDesc::storage=true) como UAV ao slot de PipelineDesc::textureRWNames.
  virtual void setTextureRW(u32 /*slot*/, TextureId /*t*/) {}
  // Liga um TLAS (buildTlas) ao nome do slot em PipelineDesc::accelNames, para ray query no compute. Sem efeito no Null.
  virtual void setAccel(u32 /*slot*/, AccelId /*a*/) {}
  // Liga o buffer de indices de instancia (slot 1, PER_INSTANCE, uint32) para Multi-Draw Indirect. Chamar apos setVertexBuffer.
  virtual void setInstanceBuffer(BufferId /*b*/) {}
  // Desenho indireto indexado: os argumentos (DrawIndexedIndirectArgs) vem de `args` no byte `offset`, gravados pela GPU.
  virtual void drawIndexedIndirect(BufferId /*args*/, u32 /*offset*/) {}
  // Multi-Draw indireto indexado: executa `drawCount` comandos contiguos em `args` a partir de `offset` (stride 20 B).
  virtual void multiDrawIndexedIndirect(BufferId args, u32 offset, u32 drawCount) {
    for (u32 i = 0; i < drawCount; ++i) drawIndexedIndirect(args, offset + i * static_cast<u32>(sizeof(DrawIndexedIndirectArgs)));
  }
  // ---- Tempo de GPU (padrao: no-op; so tem efeito com IDevice::setGpuTimers(true) num backend com timestamps) ----
  // Marca o inicio de um intervalo de GPU com nome. Zonas com o mesmo nome no mesmo quadro somam. Podem aninhar.
  // O resultado sai em IDevice::gpuZoneMs(name) com ~2 quadros de atraso (leitura assincrona, nunca bloqueia).
  virtual void beginGpuZone(const char* /*name*/) {}
  // Fecha a zona aberta mais recente (par de beginGpuZone).
  virtual void endGpuZone() {}
  // Fecha a lista. Depois disso ela pode ser enviada com IDevice::submit().
  virtual void end() = 0;
};

// Capacidades reais do backend de GPU, consultadas pelo renderizador e pelo editor.
struct RenderCapabilities {
  bool supportsCompute = false;
  bool supportsIndirect = false;
  bool supportsRayTracing = false;
  bool supportsInlineRT = false;
  bool supportsPersistentPsoCache = false;
  bool supportsReversedZ = false;
  bool supportsBindless = false;
  bool supportsAsyncCompute = false;
  u32 maxIndirectDraws = 1u;
};

// Interface do dispositivo de GPU: cria recursos, grava listas de comandos, controla quadros e estatisticas.
// Implementacoes: DiligentDevice (GPU real) e NullDevice (testes e servidor).
class IDevice {
public:
  // Destrutor virtual: libera os recursos do backend.
  virtual ~IDevice() = default;
  // Backend concreto deste dispositivo.
  virtual Backend backend() const = 0;
  // Cria um buffer; data pode ser nulo. Devolve handle nulo em falha.
  virtual BufferId createBuffer(const BufferDesc&, const void* data) = 0;
  // Cria uma textura; data (RGBA8, nivel 0) pode ser nulo. Devolve handle nulo em falha.
  virtual TextureId createTexture(const TextureDesc&, const void* data) = 0;
  // Pre-cria textura sem dados iniciais (pode ser chamado de thread de trabalho).
  virtual bool precreateTexture(const TextureDesc&) { return false; }
  // Descarta texturas pre-criadas ainda nao consumidas.
  virtual void dropPrecreatedTextures() {}
  // Cria um amostrador de textura. Padrao: handle nulo (backends simples).
  virtual SamplerId createSampler(const SamplerDesc&) { return kNullHandle; }
  // Cria textura com cadeia de mipmaps pronta na CPU (subData[0..d.mips-1]). Padrao: cai em createTexture(d, subData[0]).
  virtual TextureId createTextureMips(const TextureDesc& d, const void* const* subData) {
    return createTexture(d, subData ? subData[0] : nullptr);
  }
  // Compila um shader a partir do codigo ou do bytecode. Handle nulo se a compilacao falhar.
  virtual ShaderId createShader(const ShaderDesc&) = 0;
  // Cria o pipeline a partir dos shaders vs e ps ja criados. Handle nulo se algum for invalido.
  virtual PipelineId createPipeline(const PipelineDesc&) = 0;
  // Compila o shader so para aquecer o cache em disco/memoria; pode ser chamado de OUTRA thread (nao toca nas tabelas de handles).
  // O createShader seguinte, com o mesmo desc, sai do cache sem recompilar. false = sem cache (nada foi aquecido).
  virtual bool precompileShader(const ShaderDesc&) { return false; }
  // Aquece shader + PSO de compute no cache (thread-safe). false = sem suporte ou sem cache.
  virtual bool precompileComputePipeline(const ShaderDesc& cs, const PipelineDesc& pd) { (void)cs; (void)pd; return false; }
  // Compilacoes de shader/PSO em andamento e concluidas no lote atual (thread-safe; o rodape do editor mostra o progresso).
  // done volta a 0 quando pending chega a 0. Backends sem contagem devolvem 0.
  virtual unsigned pendingShaderCompiles() const { return 0; }
  virtual unsigned doneShaderCompiles() const { return 0; }
  // Quantos shaders foram criados a partir do bytecode em disco (cache quente) em vez de recompilados. Para teste/diagnostico.
  virtual unsigned byteCacheLoads() const { return 0; }
  // Grava o cache de shaders/PSOs em disco (no-op se nao ha cache). Chamar ao fechar e apos compilacoes novas.
  virtual void saveShaderCache() {}
  // Libera o recurso do handle. Handle obsoleto gera aviso e nao faz nada.
  virtual void destroy(Handle h) = 0;
  // Substitui o conteudo inteiro (nivel 0) de uma textura RGBA8 criada com createTexture: `rgba` tem w*h*4 bytes, e w e h
  // devem ser as dimensoes da textura (outra dimensao e recusada com erro). Para texturas que mudam todo quadro (a UI do
  // editor sobe as vistas Scene/Game e os atlas por aqui). Padrao: no-op (Null).
  virtual void updateTexture(TextureId, const void* /*rgba*/, u32 /*w*/, u32 /*h*/) {}
  // Atualiza uma face (0..5) e nivel de mip especificos de uma TextureCube (ou slice 0 de 2D).
  // Usado por mapas de reflexo IBL / PMREM (LightPrism::BuildPrefilteredEnv) e skyboxes.
  virtual void updateTextureFace(TextureId, u32 /*face*/, u32 /*mip*/, const void* /*data*/, u32 /*w*/, u32 /*h*/, u32 /*bytesPerPixel*/ = 4) {}
  // Escreve `size` bytes de data no inicio do buffer. size nao pode passar do tamanho do buffer.
  virtual void updateBuffer(BufferId b, const void* data, size_t size) = 0;
  // Escreve `size` bytes de data a partir do byte `offset` do buffer e preserva o resto do conteudo.
  // offset+size alem do tamanho do buffer (ou estouro da soma) e rejeitado com aviso e nada e escrito.
  // size 0 nao faz nada. Buffers dinamicos (BufferDesc::dynamic / uniform) nao aceitam escrita parcial: sao rejeitados com aviso.
  // Como o updateBuffer de buffers nao dinamicos, grava um comando de copia: chame fora de um render pass
  // (antes de begin() ou depois de end() da lista que usa o buffer), pois Vulkan/D3D12 nao aceitam copias dentro de um passe.
  // Conta um bufferUploads por escrita aceita.
  virtual void updateBufferRange(BufferId b, size_t offset, const void* data, size_t size) = 0;
  // Cria uma lista de comandos nova para gravar um lote de draws.
  virtual std::unique_ptr<ICommandList> beginCommands() = 0;
  // Envia para a GPU uma lista ja fechada com end().
  virtual void submit(ICommandList& cl) = 0;
  // Delimita o estatistico de um frame real. beginFrame() inicia a acumulacao; endFrame() finaliza,
  // apresenta (quando aplicavel) e publica frameStats() sem apagar os dados das vistas.
  virtual void beginFrame() {}
  // Finaliza o quadro. Por padrao so chama present().
  virtual void endFrame() { present(); }
  // Apresenta o quadro (swapchain) e fecha as estatisticas do frame.
  virtual void present() = 0;
  // Envia ja para a GPU o que foi gravado, sem esperar: ela trabalha enquanto a CPU monta o resto do quadro.
  virtual void flushCommands() {}
  // Garante barreira explicita para leitura em shader/compute (ex.: piramide Hi-Z antes do compute de oclusao).
  virtual void transitionToShaderResource(TextureId) {}
  // Copia `src` na GPU para uma textura propria (mesmo tamanho e formato, so para amostrar). `reuse` = copia anterior: e reaproveitada se
  // ainda serve, ou destruida e trocada. Devolve a textura da copia; nulo em falha ou sem suporte (`reuse` continua valida).
  virtual TextureId copyTexture(TextureId /*src*/, TextureId /*reuse*/) { return kNullHandle; }
  // O driver perdeu o dispositivo (GPU travou, driver reiniciou ou foi trocado): nada mais e desenhado e as esperas voltam na hora.
  // O dono deve destruir este IDevice e criar outro. O motivo sai uma vez no log (TOOL-E155).
  virtual bool isLost() { return false; }
  // Vsync da apresentacao (SyncInterval 1 = espera o monitor; 0 = so o limite do Frame rate). Sem efeito no Null/CPU.
  // Sem isso, o Present do Diligent espera o vsync sempre: em 60 Hz, qualquer quadro acima de 16,7 ms cai para 30 FPS.
  virtual void setPresentVsync(bool) {}
  // Partes do ultimo present(), em ms: enviar os comandos, trocar a imagem da janela e esperar a GPU terminar o quadro N-2.
  struct PresentTimes { double flush = 0, swap = 0, gpuWait = 0, finish = 0, postFlush = 0; };   // finish = FinishFrame + liberar recursos + ler consultas de GPU; postFlush = Flush() Vulkan pos-Present
  virtual PresentTimes presentTimes() const { return {}; }
  // Backbuffer da janela (nulo se o dispositivo for offscreen) e leitura de textura para a CPU (RGBA8, origem no topo-esquerdo).
  virtual TextureId backbuffer() { return kNullHandle; }
  // Formato real do backbuffer (a swapchain pode trocar RGBA8 por BGRA8 conforme o driver). Pipelines que desenham nele
  // precisam usar este formato em PipelineDesc::color. RGBA8 se nao houver swapchain.
  virtual Format backbufferFormat() const { return Format::RGBA8; }
  // Tamanho real (px) da textura do backbuffer da swapchain. 0x0 se offscreen ou indisponivel.
  virtual void backbufferSize(u32& w, u32& h) const { w = h = 0; }
  // Redimensiona a swapchain. Devolve false se o dispositivo for offscreen.
  virtual bool resizeSwapchain(u32, u32) { return false; }
  // Le a textura para a CPU como RGBA8, esperando a GPU. rgba recebe os pixels; w e h, as dimensoes.
  // Devolve false em falha.
  virtual bool readTexture(TextureId, std::vector<u8>&, u32&, u32&) { return false; }
  // Le uma textura RG16F (w*h*2 floats) ou RGBA16F (w*h*4) para a CPU como floats com sinal, esperando a GPU. So para testes e dump do RT (Q-199).
  virtual bool readTextureRg16f(TextureId, std::vector<float>&, u32&, u32&) { return false; }
  // Leitura sem esperar a GPU (para o editor): copia o alvo para um slot e devolve o quadro mais recente que a GPU
  // ja terminou. Retorna 1 = `rgba` recebeu um quadro novo (w, h preenchidos); 0 = ainda nao ha quadro novo, `rgba`
  // fica como estava; -1 = falha. Sem suporte, cai na leitura sincrona.
  virtual int readTextureAsync(TextureId t, int slot, std::vector<u8>& rgba, u32& w, u32& h) {
    (void)slot; return readTexture(t, rgba, w, h) ? 1 : -1;
  }
  // Leitura sincrona (espera a GPU) do conteudo de um buffer para a CPU. Para testes e depuracao; devolve false em falha/sem suporte.
  virtual bool readBuffer(BufferId, std::vector<u8>&) { return false; }
  // Capacidades: compute shader + UAV, e draw indireto. Falso por padrao (Null, GL sem compute).
  virtual bool supportsCompute() const { return false; }
  virtual bool supportsIndirect() const { return false; }
  // Ray tracing por GPU (ray query / aceleracao de cena). Falso por padrao: o RHI ainda nao expoe RT por GPU
  // (isso entra na fase F1 do plano de ray tracing). Serve so para o editor mostrar o estado real.
  virtual bool supportsRayTracing() const { return false; }
  // Resumo das capacidades do dispositivo (backends concretos sobrescrevem com o suporte real).
  virtual RenderCapabilities capabilities() const {
    RenderCapabilities c;
    c.supportsCompute = supportsCompute();
    c.supportsIndirect = supportsIndirect();
    c.supportsRayTracing = supportsRayTracing();
    c.supportsInlineRT = c.supportsRayTracing;
    return c;
  }
  // Estruturas de aceleracao para ray tracing por GPU (fase F1). Handle opaco; kNullHandle = nao criado / sem suporte.
  // buildBlas: uma geometria de triangulos (posicoes float3 no inicio de cada vertice). Constroi na hora e espera a GPU.
  virtual AccelId buildBlas(const AccelGeometry&) { return kNullHandle; }
  // buildTlas: instancias (BLAS + matriz 3x4 linha-maior + id do usuario). `reuse` != kNullHandle reconstroi o TLAS existente.
  virtual AccelId buildTlas(const AccelInstance*, u32 /*count*/, AccelId /*reuse*/ = kNullHandle) { return kNullHandle; }
  // Libera uma estrutura criada por buildBlas/buildTlas. Sem efeito em handles nulos.
  virtual void destroyAccel(AccelId) {}
  // Nome do adaptador (GPU) em uso, para diagnostico.
  virtual std::string deviceName() const { return "null"; }
  // Importa um buffer criado por outra biblioteca na mesma GPU (ex.: IBuffer do Diligent da Light Prism). O handle NAO
  // e dono do recurso: o chamador continua responsavel pelo buffer original. Nulo se o backend nao suporta.
  virtual BufferId importBuffer(void* /*nativeBuffer*/) { return kNullHandle; }
  // Dispositivo e contexto imediato nativos (Diligent: IRenderDevice* e IDeviceContext*), para bibliotecas que falam com a API direto.
  virtual void* nativeDevice() const { return nullptr; }
  // Contexto imediato nativo (Diligent: IDeviceContext*). Nulo fora do backend Diligent.
  virtual void* nativeContext() const { return nullptr; }
  // Durante o quadro, as estatisticas acumuladas; depois de present(), as do ultimo quadro.
  virtual DrawStats frameStats() const = 0;
  // Memoria de GPU por recurso vivo; nulo se o backend nao conta.
  virtual const MemoryLedger* memory() const { return nullptr; }

  // ---- Tempo de GPU (contadores de timestamp). Desligado por padrao: sem custo. ----
  // O backend tem consultas de timestamp? Falso em Null, OpenGL e D3D11 (nesses, gpuZoneMs() devolve sempre 0).
  virtual bool gpuTimersSupported() const { return false; }
  // Liga/desliga a medicao. Sem suporte, fica desligada (e o backend avisa uma vez). Tambem pode ser pedida na criacao
  // com DeviceInfo::gpuTimers.
  virtual void setGpuTimers(bool /*on*/) {}
  // Medicao ligada de fato (pedida E suportada).
  virtual bool gpuTimersEnabled() const { return false; }
  // Marca/fecha uma zona direto no dispositivo (para zonas que cobrem varias listas de comandos, como um passe com
  // varios submits). Mesma semantica de ICommandList::beginGpuZone/endGpuZone. No-op com a medicao desligada.
  virtual void gpuZoneBegin(const char* /*name*/) {}
  virtual void gpuZoneEnd() {}
  // Ultimo valor resolvido da zona, em ms (soma das ocorrencias do quadro). 0 se a zona nao existe, a medicao esta desligada
  // ou o backend nao suporta. Resolvido de forma assincrona com atraso de ~2 quadros (nao bloqueia o quadro).
  virtual double gpuZoneMs(const char* /*name*/) const { return 0.0; }
  // Todas as zonas do ultimo quadro resolvido, na ordem em que apareceram (para o profiler).
  virtual std::vector<std::pair<std::string, double>> gpuZones() const { return {}; }
  // Tempo de GPU do quadro INTEIRO (do beginFrame ate o fim da fila, antes do Present), em ms, mesma defasagem das zonas.
  // NAO entra em gpuZones() (senao somaria em dobro); cobertura = soma das zonas / gpuFrameMs().
  virtual double gpuFrameMs() const { return 0.0; }
  // Ociosidade da GPU entre o fim do quadro anterior e o inicio deste (ms, mesmo atraso): >0 = a GPU esperou a CPU entregar trabalho.
  virtual double gpuIdleMs() const { return 0.0; }
};

// Tamanho do "dynamic heap" do Vulkan (MiB). O Diligent usa 8 MB por padrao, pequeno demais para os buffers
// uniformes por objeto do editor ("Space in dynamic heap is exhausted"). Configuravel no CMake:
// -DTOOL_DYNAMIC_HEAP_MB=128. (OpenGL e D3D12 nao expoem um tamanho total no Diligent.)
#ifndef TOOL_DYNAMIC_HEAP_MB
#define TOOL_DYNAMIC_HEAP_MB 32
#endif

// Parametros de criacao de um dispositivo real. nativeWindow = HWND / X11 Window (+ display) / nullptr (offscreen).
struct DeviceInfo {
  Backend backend = Backend::Null;
  void* nativeWindow = nullptr;   // janela nativa (Windows: HWND; X11: Window id como ponteiro)
  void* nativeDisplay = nullptr;  // X11: Display*
  u32 width = 1280, height = 720;
  bool validation = false;        // camadas de validacao (Vulkan/D3D12) e depuracao GL. Custam CPU: ligue so para depurar
  u32 dynamicHeapMB = TOOL_DYNAMIC_HEAP_MB;
  // Swapchain em formato sRGB (padrao: o 3D escreve em linear e o hardware converte). A UI do editor usa false (UNORM) para
  // misturar em sRGB como o SDL_Renderer fazia.
  bool srgbSwapchain = true;
  // A swapchain e mostrada ao usuario (janela principal do editor): present() troca os buffers tambem no OpenGL. Falso = janela
  // oculta so para criar o contexto (a cena e lida por textura).
  bool presentToWindow = false;
  // Leitura de buffer fora do limite em shader tem resultado definido (como no Direct3D) em vez de poder derrubar a GPU. So Vulkan tem
  // essa escolha. Desligue nos testes para que um indice invalido apareca.
  bool robustBufferAccess = true;
  bool gpuTimers = false;         // tempo de GPU por zona (timestamps). Desligado: sem custo. Ver IDevice::setGpuTimers
};

} // namespace tool::rhi
