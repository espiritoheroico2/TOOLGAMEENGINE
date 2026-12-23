// ToolEngine Editor - estado central do editor (cena, projeto, renderizacao, audio) sem nenhum codigo de janela.
// As janelas (main.cpp, assets_panel.hpp) so leem e alteram este objeto.
//
// COMO O EDITOR DESENHA UM QUADRO
//   1. As janelas "Scene" e "Game" pedem uma imagem: renderView(camera, largura, altura).
//   2. renderView escolhe o caminho: GPU (Diligent -> readback) ou CPU (SoftRenderer, multithread).
//   3. A imagem vira uma textura SDL e a SpriteUI a mostra (elemento Image). O grid do Game e geometria 3D com teste de profundidade;
//      ferramentas da Scene permanecem como sobreposicoes projetadas.
#pragma once
#include <chrono>
#include "inspector_cache.hpp"
#include "components.hpp"
#include "rig_play.hpp"    // Rig no Play (Onda 7b): skinning na CPU da malha do objeto
#include "anim_play.hpp"    // Animator Graph no Play (Onda 6b): pose do tool::anim::Runtime -> Transform
#include "defaults_2d.hpp"
#include "device_recovery.hpp"   // decisao apos perder o dispositivo grafico
#include "dev_flags.hpp"
#include "drs.hpp"          // resolucao dinamica (Q-013)
#include "sprite_paint.hpp"   // pintura do Sprite Editor (copia em memoria, camadas, undo e gravacao PNG)
#include "sprite_anim.hpp"    // clipes de animacao, pontos nomeados e JSON do asset do sprite (Q-213)
#include "sprite_slicing.hpp" // recortes, pivo, colisor 2D, validacao e JSON do Sprite Editor (plano 53)
#include "mesh_edit.hpp"      // operacoes 1.0 de malha, modificadores, UV, materiais e diagnostico (plano 53)
#include "mesh_poly.hpp"      // PolyMesh (n-gons), undo em anel e operadores de modelagem (Q-223/Q-224)
#include "mesh_studio_rig.hpp"  // luz de estudio fixa do Mesh Editor (Q-217)
#include "mesh_slots.hpp"     // multimaterial por faces: separa a malha em um pedaco por slot de material
#include "voxel.hpp"
#include "chunk_cache.hpp"
#include "game_grid.hpp"
#include "narrative_model.hpp"
#include "shader_graph.hpp"
#include "shader_bake.hpp"
#include "fluid_mechanics.hpp"
#include "sss_prismatic.hpp"
#include "node_model.hpp"
#include "profiler.hpp"
#include "perf_warnings.hpp"
#include "project.hpp"
#include "world_builder_types.hpp"   // wb::Config (membro wbLastCfg)
#include "wb_ai_runtime.hpp"         // wb::AiRuntime (membro wbAi): IA dos agentes da cidade, so em Play (doc 81)
#include "console_cmd.hpp"
#include "material_cache.hpp"  // materiais como asset (MeshRenderer.material)
#include "config_preset.hpp"   // config (render + fisica) por cena: aplicada ao abrir a cena
#include "project_settings.hpp"
#include "script.hpp"
#include "script_vars.hpp"
#include "script_host.hpp"
#include "script_check.hpp"
#include "input_map.hpp"
#include "input_sampler.hpp"
#include "play_runtime.hpp"
#include "theme.hpp"
#include "undo.hpp"
#include "tool/audio/audio.hpp"
#include "tool/particles/quads.hpp"   // particulas v2: sistema CPU + quads de billboard
#include "tool/particles_ecs/bridge.hpp"
#if defined(TOOL_EDITOR_GPU)
#include "tool/particles_ecs/gpu_backend.hpp"
#endif
#include "tool/render/gpu_renderer.hpp"
#include "tool/render/occlusion.hpp"
#include "tool/render/postfx.hpp"
#include "tool/render/bloom.hpp"
#include "tool/render/upscale.hpp"
#include "tool/render/lighting.hpp"
#include "tool/render/soft_renderer.hpp"
#include "tool/render/mesh_simplify.hpp"
#include "settings_model.hpp"
#ifdef TOOL_EDITOR_GPU
#include "tool/rhi/diligent_device.hpp"
#endif
#include "fsr_support.hpp"   // FSR 4 (ponte para o modulo FidelityFX; so o fsr_support.hpp toca no SDK)
#include "tool/rhi/null_device.hpp"
#include "tool/scene/scene.hpp"

#include "ui_gpu_sink.hpp"
#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <future>
#include <cstring>
#include <array>

#include "settings_model.hpp"
#include <deque>
#include <memory>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <map>
#include <functional>
#include <string>
#include <vector>

namespace editor {

// Tamanho interno de uma vista pela quantidade de vistas na tela (Q-190): ~2,07 MP com uma, ~0,92 MP cada com duas ou mais.
// Orcamento fixo de pixels (nao o tamanho do painel) deixa o custo previsivel; o painel so estica a imagem. Mantem a
// proporcao do painel para nao distorcer. shortcut: proporcao limitada a 1:2..3:1, painel mais extremo estica a imagem.
inline void viewBudgetSize(int views, float panelW, float panelH, int& w, int& h) {
  const double px = views >= 2 ? 1280.0 * 720.0 : 1920.0 * 1080.0;
  const double a = (panelW > 0.f && panelH > 0.f) ? std::clamp(static_cast<double>(panelW) / static_cast<double>(panelH), 0.5, 3.0) : 16.0 / 9.0;
  h = std::max(36, static_cast<int>(std::sqrt(px / a) + 0.5)) & ~1;
  w = std::max(64, static_cast<int>(static_cast<double>(h) * a + 0.5)) & ~1;
}

// Textura de uma vista (Scene ou Game): no caminho SDL e um SDL_Texture; com a UI desenhada pelo Diligent (ui_gpu_sink.hpp)
// e uma textura dinamica do backend GPU. `gen` e a geracao do backend que criou `gpu`: se o backend mudou (troca de API),
// o id morreu junto e a textura e recriada no proximo upload.
struct ViewTex {
  SDL_Texture* tex = nullptr;
  std::uint32_t gpu = 0, gen = 0;
  int w = 0, h = 0;
  bool external = false;
  bool ownImage = false;      // external, mas numa copia so desta vista (Editor::attachView): outra vista nao a sobrescreve
  std::uint64_t serial = 0;   // quadro que esta textura mostra (Editor::viewSerial); 0 = desconhecido
  std::uint64_t viewSerial = 0;   // revisao de conteudo do Editor (viewsDirtySerial_) que esta textura reflete
  // true se ha uma imagem valida no backend atual (SDL ou GPU).
  bool valid() const {
    if (tex) return true;
    const sui::UiGpuSink* g = sui::ActiveUiGpu();
    return g && gpu != 0 && gen == g->generation();
  }
  // Zero-Copy Viewport (Escopo 02): liga uma textura RHI diretamente na UI GPU sem copiar pixels pela CPU.
  void attachGpu(tool::rhi::TextureId t, int nw, int nh) {
    sui::UiGpuSink* g = sui::ActiveUiGpu();
    if (!g || t.isNull() || nw <= 0 || nh <= 0) return;
    if (tex) { SDL_DestroyTexture(tex); tex = nullptr; }
    const std::uint64_t packed = static_cast<std::uint64_t>(t.index) | (static_cast<std::uint64_t>(t.generation) << 32);
    const bool alive = gpu != 0 && gen == g->generation();
    if (!alive || !external) {
      if (alive) g->destroyDynamic(gpu);
      gpu = g->attachExternalTexture(packed, nw, nh);
      gen = g->generation();
      external = true;
    } else {
      g->updateExternalTexture(gpu, packed, nw, nh);
    }
    w = nw; h = nh;
  }
  // upload() que nao reenvia o mesmo quadro: a leitura assincrona pode nao ter trazido nada novo (Q-002). Falso = ja estava la.
  bool uploadIfNew(SDL_Renderer* r, const tool::u8* pixels, int nw, int nh, std::uint64_t frame) {
    if (frame != 0 && frame == serial && valid() && !external && w == nw && h == nh) return false;
    upload(r, pixels, nw, nh);
    serial = frame;
    return true;
  }
  // Garante a textura no tamanho pedido e sobe os pixels (RGBA8, nw*nh*4 bytes).
  void upload(SDL_Renderer* r, const tool::u8* pixels, int nw, int nh) {
    if (sui::UiGpuSink* g = sui::ActiveUiGpu()) {   // UI no Diligent: textura dinamica do backend
      if (tex) { SDL_DestroyTexture(tex); tex = nullptr; }
      const bool alive = gpu != 0 && gen == g->generation();
      if (!alive || external || w != nw || h != nh) {
        if (alive) g->destroyDynamic(gpu);
        gpu = g->createDynamic(nw, nh, pixels);
        gen = g->generation();
        external = false;
        w = nw; h = nh;
        return;   // createDynamic ja subiu os pixels
      }
      g->updateDynamic(gpu, pixels);
      return;
    }
    if (!tex || w != nw || h != nh) {
      if (tex) SDL_DestroyTexture(tex);
      tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, nw, nh);
      if (tex) SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR); // o modo e reaplicado todo quadro (opcao "pixel filter")
      w = nw; h = nh;
    }
    external = false;
    if (tex) SDL_UpdateTexture(tex, nullptr, pixels, nw * 4);
  }
  // Handle para o painel desenhar. `nearest` = filtro de pixel (vizinho mais proximo); no SDL aplica no SDL_Texture.
  sui::ViewImage image(bool nearest) const {
    sui::ViewImage v;
    if (tex) {
      SDL_SetTextureScaleMode(tex, nearest ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
      v.sdl = tex;
    } else if (valid()) {
      v.gpu = gpu;
    }
    v.linear = !nearest;
    return v;
  }
  void destroy() {
    if (tex) SDL_DestroyTexture(tex);
    tex = nullptr;
    if (sui::UiGpuSink* g = sui::ActiveUiGpu(); g && gpu != 0 && gen == g->generation()) g->destroyDynamic(gpu);
    gpu = 0;
    external = false;
    serial = 0;
    viewSerial = 0;
    w = h = 0;
  }
};

// Elemento de UI selecionado (linha de acesso na Hierarchy): o canvas e o indice na lista dele. index -1 = nenhum.
struct UiElemSel {
  tool::Entity canvas{};   // objeto Canvas dono do elemento
  int index = -1;          // posicao do elemento em CanvasComp::items
};

// Revisao da pasta Assets: cada operacao de arquivo chama touchAssets(), e os caches recarregam.
// Definida aqui (antes de ecs_test.hpp/console_commands.hpp) para evitar ciclo de inclusao com assets_panel.hpp.
inline unsigned& assetsRevision() { static unsigned r = 0; return r; }
inline void touchAssets() { ++assetsRevision(); }

class ConsoleHost;   // console_commands.hpp
struct Editor;
inline void meshPolyFlush(Editor& ed);   // grava a malha em memoria do Mesh Editor (definida junto das operacoes de malha)
struct Editor {
  tool::Scene scene;
  tool::Entity selected;
  // World Builder (plano 80): malhas das ruas em deque (endereco estavel); a revisao nunca volta, senao um endereco
  // reaproveitado enganaria os caches de bounds/BLAS/GPU. Estado so da cidade; nada disso e salvo.
  tool::Entity wbRoot{};
  std::deque<tool::Mesh> wbMeshes;
  std::uint32_t wbMeshRevision = 0;
  wb::Config wbLastCfg{};
  bool wbHasCfg = false;
  std::string wbLastStats, wbLastError;
  std::uint64_t wbLastHash = 0;
  wb::AiRuntime wbAi;   // AiWorld + acumulador + snapshot do Play; zerado por clearCity antes de destruir as entidades
  UiElemSel selectedUiElem;   // um elemento por vez; limpo ao selecionar outro objeto (ver syncUiElemSelection no main.cpp)
  std::deque<std::pair<tool::LogLevel, std::string>> console;
  std::uint64_t consoleSerial = 0;   // cresce a cada mudanca no log (o painel SpriteUI refaz a lista so nesse caso)
  std::shared_ptr<class ConsoleHost> consoleHost;   // console interativo (console_commands.hpp); criado sob demanda
  std::vector<float> frameHistory = std::vector<float>(120, 0.f);
  ::editor::NarrativeModel narrative;   // dados do Narrative (a janela SpriteUI le e altera este modelo)
  // Janelas novas (dados): grafo do Shader Graph, simulacao do Fluid Mechanics e a curva do Subsurface Prismatic.
  // As janelas SpriteUI leem e alteram estes dados; a simulacao so anda quando o Play da janela Fluid esta ligado.
  ::editor::shader_graph::Graph shaderGraph;
  ::editor::shader_bake::BakeCache shaderBakeCache;
  std::string shaderGraphEditRequest;
  ::editor::fluid::Sim fluidSim;
  ::editor::sss::Curve sssCurve;
  std::string selectedMaterialPath;   // material selecionado no Assets para edicao no Inspector
  std::string selectedMaterialLoadedPath;
  material_asset::MaterialAsset selectedMaterialAsset;
  std::unique_ptr<tool::rhi::IDevice> device = tool::rhi::createNullDevice();

  // janelas
  bool showHierarchy = true, showInspector = true, showConsole = true, showProfiler = true, showScene = true, showGame = true;
  bool showEditMesh = true, showPaintMesh = false;   // janelas de recursos futuros (so aviso de "em desenvolvimento")
  bool showAssets = true, showScenes = true, showCoding = true, showNarrative = true, showSettings = true, showInputMap = false;
  bool showShaderGraph = false, showFluid = false, showSssCurve = false, showAnimGraph = false;   // janelas novas: fechadas ao abrir o editor
  bool showMcpServer = false;         // janela Window > MCP Server
  bool autoStartConsoleServer = false; // liga ConsoleServer automaticamente ao abrir o editor (sem headless)
  bool mcpReadOnly = false;           // restringe canal externo/MCP a comandos e ferramentas de leitura
  // Hook na thread principal para avisar a janela Coding quando o MCP altera um arquivo no disco.
  std::function<std::string(const std::filesystem::path& absPath, std::string_view kind)> onMcpFileChanged;
  // Mesh Editor (plano 43, escopo 3): a flag showEditMesh abre a janela; a camera orbital e o modo sao do editor.
  float meshYaw = 0.6f, meshPitch = 0.35f, meshDist = 3.f;
  std::uint64_t meshFramedKey = 0;      // entidade (indice+geracao+1) cuja camera ja foi enquadrada na malha
  tool::Vec3 meshFocusOffset{0.f, 0.f, 0.f};   // centro da malha em relacao a origem do objeto (mundo)
  int meshMode = 0;   // 0 = vertice, 1 = aresta, 2 = face
  // Sprite Editor (plano 53): folha, recortes, pivo, colisor 2D, pintura com camadas e undo.
  bool showSpriteEditor = true;   // padrao: aberto, junto de Game/Scene (ver buildDefault do dock)
  bool spritePivotMode = false;
  bool spriteAlphaMode = false;   // Sprite Editor: mostra as regioes opacas da imagem (fatiamento por alfa) em vez da grade
  bool spritePaintMode = false;   // Sprite Editor: modo de pintura (lapis, pincel, borracha, balde, conta-gotas)
  sprite_paint::State spritePaint;
  sprite_slicing::SpriteSheetDoc spriteSheet;
  std::vector<sprite_slicing::SliceWarning> spriteWarnings;
  // Q-213: clipes do sprite em edicao (gravados no <imagem>.sprite.json), selecao, ponto nomeado ativo e preview.
  std::vector<sprite_anim::Clip> spriteClips;
  int spriteClip = -1, spriteClipFrame = -1, spriteActivePivot = 0;
  bool spriteOnion = false;
  sprite_anim::Player spritePreview;
  bool spritePreviewOn = false;          // timeline do Sprite Editor tocando (Player so acumula tempo com isto ligado)
  bool spriteAssignImport = false;       // proximo arquivo importado vira a imagem do sprite selecionado
  std::string spriteAssetImage;          // imagem cujo .sprite.json ja foi lido para spriteSheet/spriteClips
  std::string spriteFreeImage;           // Q-216: imagem aberta no Sprite Editor quando nenhum Sprite esta selecionado (caminho relativo)
  std::string spriteInvalidate;          // Q-216: imagem trocada/gerada: o Sprite Editor esquece cache de textura e copia de pintura
  std::string spriteRenaming;            // texto do campo de renomear clipe (vazio = nao esta renomeando)
  bool spriteRenameOn = false;
  // Mesh Editor 1.0 (plano 53): snap, wireframe, raio-X, UV checker, espelho, pivo, modificadores e slots de material.
  bool meshSnapOn = false;
  bool meshWireframe = false;
  bool meshXRay = false;
  bool meshUvChecker = false;
  int meshMirrorAxis = -1;        // -1=Off, 0=X, 1=Y, 2=Z
  int meshPivotMode = 0;          // 0=Median, 1=Cursor3D, 2=IndividualOrigins
  int meshActiveMatSlot = 0;
  std::vector<mesh_edit::Modifier> meshModifiers;
  mesh_edit::MaterialTable meshMaterials;
  tool::Entity meshMatOwner{};   // objeto cujos slots de material estao carregados em meshMaterials (troca = recarrega)
  // Selecao da malha (fatia 2): uma lista de flags por modo, indexada pelo id do elemento; dona = objeto selecionado.
  tool::Entity meshSelOwner{};
  std::vector<std::uint8_t> meshSel[3];
  // Historico do Mesh Editor por objeto (chave = indice da entidade): cada operacao grava um OBJ em Meshes/edit/ e
  // o historico guarda os caminhos. Desfazer/refazer apenas mudam `at` e o modelo do MeshRenderer.
  struct MeshHistory { std::vector<std::string> files; std::size_t at = 0; };
  std::map<std::uint32_t, MeshHistory> meshHist;
  // Q-223: undo em memoria das operacoes de modelagem (PolyMesh). `polyLive` e a malha mostrada enquanto o anel esta
  // adiantado em relacao ao arquivo; meshPolyFlush grava um passo de OBJ so ao salvar / trocar de ferramenta.
  mesh_poly::PolyRing meshRing;
  tool::Entity meshRingOwner{};
  std::vector<int> meshRingTriFace;                 // triangulo da malha em arquivo -> face da PolyMesh base (anel em 0)
  tool::Mesh polyLive;
  bool polyLiveOn = false;
  const MeshRenderer* polyLiveFor = nullptr;
  std::uint32_t polyLiveRev = 0;
  // Operador modal (meshOp): tecla inicia, arrasto muda o valor, clique/Enter confirma, Esc/botao direito cancela.
  struct MeshOp {
    int kind = 0;               // 0 nenhum, 1 extrude, 2 inset, 3 weld
    float amount = 0.f;
    bool typed = false;         // valor digitado: o mouse para de mexer
    std::string text;
    mesh_poly::PolyMesh start;  // snapshot em que a operacao parte (Esc volta para ele)
    std::vector<std::uint8_t> faceSel;
  } meshOp;
  // P3a: gizmo do Mesh Editor. Modo (0 mover, 1 girar, 2 escalar) e sessao de arrasto com a malha de previa em memoria.
  int meshGizmoMode = 0;
  bool meshSceneEdit = false;   // "Editar malha na cena": edita a malha selecionada na Scene, na posicao real (sem isolar)
  mesh_edit::GizmoDrag meshDrag;
  tool::Entity meshDragEntity{};                       // objeto que esta sendo arrastado
  const MeshRenderer* meshPreviewFor = nullptr; // MeshRenderer que enxerga a previa (so comparado, nunca lido)
  bool meshPreviewOn = false;                          // meshOf devolve a previa enquanto o arrasto mudou a malha
  // Arestas unicas da malha em cache, refeitas quando a malha, a revisao ou a contagem mudam.
  std::vector<std::pair<std::uint32_t, std::uint32_t>> meshEdges;
  const tool::Mesh* meshEdgesOf = nullptr;
  tool::u32 meshEdgesRev = 0;
  std::size_t meshEdgesTris = 0;
  bool showSpriteUiDiagnostics = false;
  bool showNode = false;   // janela Node (edicao individual)
  // Isolamento da janela Node: objeto raiz cuja subarvore e a unica desenhada/clicavel na Scene (vazio = sem isolamento).
  // So afeta a vista; a cena salva nao muda.
  tool::Entity isolatedRoot{};
  // true se o isolamento esta ativo e `e` fica fora da subarvore isolada (a Scene nao o desenha nem o seleciona).
  bool hiddenByIsolation(tool::Entity e) {
    if (!scene.world().alive(isolatedRoot)) return false;
    return !node_model::InSubtree(isolatedRoot, e, [&](tool::Entity c) {
      std::optional<tool::Entity> r;
      const tool::Entity p = parentOf(c);
      if (scene.world().alive(p)) r = p;
      return r;
    });
  }
  bool showEditorInfo = false, showExport = false;   // File > Editor info / Export game
  bool resetLayout = false;
  unsigned sceneLoads = 0;          // conta aberturas de cena: os avisos de desempenho esperam o carregamento acabar
  bool lockInterface = false;  // A interface inicia destravada; o usuario pode trava-la pelo menu Interface.
  float hierarchyTextScale = 1.f;  // escala do texto da lista da Hierarchy (slider da barra); gravada em editor_settings.json
  float codeFontSize = 0.f;        // tamanho do codigo no painel Coding; 0 = padrao do painel (gravado em editor_settings.json)
  float listFontSize = 0.f;        // tamanho do texto da lista de arquivos do Coding; 0 = padrao do painel
  bool dockWithShift = false;  // encaixar/desencaixar janelas so segurando Shift (evita encaixes acidentais)
  bool showCulled = false;     // Scene: mostra em vermelho os objetos que a camera de jogo nao desenha
  bool logKeys = false;        // depuracao: escreve no Console cada tecla e texto digitado
  int focusSettings = 0, settingsTab = -1;

  // projeto / cena
  Project project;
  AssetLib lib{&project};
  MaterialCache materials;       // materiais do projeto (<projeto>/Materials), lidos do disco so quando mudam
  SceneFile sceneInfo;           // nome da cena atual, orientacao do split, assets alocados, render (sombras/pos-proc.)
  ProjectSettings projSettings;  // Project/project.json: ligacoes de tags e preset de exportacao
  FrameProfiler prof;            // dados do Profiler (tempos por zona, contadores)
  std::vector<std::string> sceneList;
  std::string statusLine;        // ultima mensagem de acao (salvou, importou...)
  int created = 0;
  double time = 0;

  // visualizacao
  tool::SoftRenderer rendererScene{640, 360}, rendererGame{640, 360};   // um por vista (ver renderView)
  editor::game_grid::GameGrid gameGrid[2];                              // uma malha por camera do Game dividido
  tool::LightRig lightRig;       // Light Prism: luzes, clusters, cascatas e ambiente (um quadro para CPU e GPU)
  tool::Mesh cube = tool::Mesh::cube(0.5f), sphere = tool::Mesh::sphere(0.5f), plane = tool::Mesh::plane(0.5f);
  std::map<std::pair<int, int>, tool::Mesh> spriteMeshes_;   // quads de sprite por pivo (ver spriteMeshOf)
  // Nivel de detalhe: esfera de baixa resolucao (8x5 = ~80 triangulos contra ~576) para objetos longe da camera.
  tool::Mesh sphereFar = tool::Mesh::sphere(0.5f, 8, 5);
  // Malhas dos chunks de blocos, por entidade. Refeitas so quando a revisao do chunk muda.
  // F-08: ao passar de chunkCacheMax, remove so o lote menos usado recentemente (ver chunk_cache.hpp),
  // em vez de limpar o cache inteiro (que forcava reconstruir todas as malhas no quadro seguinte).
  struct ChunkCacheEntry { std::unique_ptr<ChunkMeshes> mesh; uint64_t lastUsed = 0; };
  std::unordered_map<uint64_t, ChunkCacheEntry> chunkCache_;
  size_t chunkCacheMax = 8192;   // teto configuravel de malhas de chunk em memoria
  // Simplificacao de malhas distantes (aba Optimizing): objeto alem de simplifyDistance usa uma malha com menos faces.
  bool simplifyFar = false;
  float simplifyDistance = 60.f;   // metros, da camera ate a origem do objeto
  float simplifyAmount = 0.5f;     // fracao de faces removida (0 a 0.9)
  struct SimplifiedEntry { uint32_t revision = 0; size_t faces = 0; float keep = 1.f; std::unique_ptr<tool::Mesh> mesh; };
  std::unordered_map<const tool::Mesh*, SimplifiedEntry> simplified_;
  uint32_t simplifiedSeq_ = 0;     // revisao nova para cada malha simplificada (o GPU reconhece a troca pelo endereco e revisao)
  uint64_t chunkUseTick_ = 0;    // relogio monotonico por acesso (refina um "ultimo quadro usado")
  // Chamada depois de marcar a entrada em uso: a mais recente nunca e removida (alvo >= 1), entao a
  // referencia devolvida por chunkMeshesOf continua valida.
  void evictChunkCache() {
    const size_t n = chunkcache::evictionCount(chunkCache_.size(), std::max<size_t>(chunkCacheMax, 1));
    if (n == 0) return;
    std::vector<std::pair<uint64_t, uint64_t>> entries;
    entries.reserve(chunkCache_.size());
    for (const auto& [key, entry] : chunkCache_) entries.push_back({key, entry.lastUsed});
    for (uint64_t key : chunkcache::leastRecent(std::move(entries), n)) {
      if (emStore_) {
        auto it = chunkCache_.find(key);
        if (it != chunkCache_.end() && it->second.mesh)
          for (const auto& m : it->second.mesh->byType) emStore_->forgetMeshSource(m);
      }
      chunkCache_.erase(key);
    }
  }
  // A malha e refeita quando o proprio chunk OU um vizinho muda (o carimbo junta as revisoes de todos).
  ChunkMeshes& chunkMeshesOf(tool::Entity e, const VoxelChunk& c, const ChunkNeighbors& nb = ChunkNeighbors{}) {
    const uint64_t key = (static_cast<uint64_t>(e.generation) << 32) | e.index;
    auto& entry = chunkCache_[key];
    if (!entry.mesh) entry.mesh = std::make_unique<ChunkMeshes>();
    entry.lastUsed = ++chunkUseTick_;
    evictChunkCache();
    ChunkMeshes& p = *entry.mesh;
    uint64_t stamp = c.revision * 1000003ull + static_cast<uint64_t>(c.cell * 1000.f);
    for (const VoxelChunk* n : nb) stamp = stamp * 1315423911ull + (n ? n->revision + 1ull : 0ull);
    if (!p.built || p.stamp != stamp || p.cell != c.cell) { buildChunkMeshes(c, p, nb); p.stamp = stamp; p.cell = c.cell; }
    return p;
  }
  // Cria um chunk de blocos. `terrain` = preenche com o terreno de teste. A origem fica na quina (0,0,0) do chunk.
  tool::Entity makeVoxel(const char* name, int cx, int cz, bool terrain) {
    tool::Entity e = make(name);
    VoxelChunk vc; if (terrain) fillTerrain(vc, cx, cz);
    const float span = vc.cell * kChunkSize;
    Transform* t = scene.world().get<Transform>(e); t->pos[0] = static_cast<float>(cx) * span; t->pos[2] = static_cast<float>(cz) * span;
    scene.world().add<VoxelChunk>(e, vc);
    return e;
  }
  // Mapa de teste: side x side chunks de terreno (16x16x16 blocos cada), centrado na origem. Substitui os chunks que
  // ja existem. Cada chunk e uma entidade: o custo cresce com side^2. Use a Draw distance para ver so o que esta perto.
  int generateChunkMap(int side) {
    side = std::clamp(side, 1, 256);
    std::vector<tool::Entity> old;
    scene.world().each<VoxelChunk>([&](tool::Entity e, VoxelChunk&) { old.push_back(e); });
    for (tool::Entity e : old) scene.world().destroy(e);
    selected = {};
    const int half = side / 2;
    for (int z = 0; z < side; ++z)
      for (int x = 0; x < side; ++x) makeVoxel("Chunk", x - half, z - half, true);
    return side * side;
  }
  static constexpr float kSphereFarDistance = 25.f;   // metros; alem disso a esfera usa a malha simples

  tool::Mesh cylinder = tool::Mesh::cylinder(0.5f, 1.f), cone = tool::Mesh::cone(0.5f, 1.f), capsule = tool::Mesh::capsule(0.35f, 1.f),
           wheel = tool::Mesh::wheel(), triPrism = tool::Mesh::prism(3, 0.5f, 1.f), hexPrism = tool::Mesh::prism(6, 0.5f, 1.f); // formas extras (shape 4..9)
  ViewTex sceneTex, gameTex[2], meshTex;
  float yaw = 0.6f, pitch = 0.35f, dist = 9.f;
  tool::Vec3 target{0, 0.5f, 0};
  bool showGridScene = true, showGridGame = false, showGizmos = true;
  bool showSelectionOutline = true;   // contorno laranja do objeto selecionado na cena (pode desligar no Settings)
  bool showPostInScene = true; // aplicar o pos-processamento GLOBAL tambem na janela Scene
  bool sceneGameMode = false;  // Scene: usar culling/layers/post-fx da camera principal do jogo (sem grade/gizmos)
  tool::render::FrameRenderStats renderFrameStats;
  // Gizmo de transformacao (Scene): 0 = mover (W), 1 = rotacionar (E), 2 = escalar (R); espaco global/local nao e usado (eixos do mundo)
  int gizmoMode = 0;
  bool gizmoLocal = false;   // Q: gizmo na Scene pelos eixos do objeto (Local) ou do mundo
  bool canvasEdit = false;   // Edit canvas: na Scene, arrastar move e redimensiona o canvas selecionado
  bool canvasDivisionAdd = false;   // modo Adicionar ponto de divisao (Edit canvas)
  int selDivision = -1;             // ponto de divisao selecionado no canvas selecionado
  bool divisionLineMode = false;    // modo Linha: dois pontos ligam uma linha
  bool dottedLine = false;          // linhas novas pontilhadas
  int selLine = -1;                 // linha selecionada no canvas selecionado
  int lineFrom = -1;                // primeiro ponto escolhido no modo Linha
  bool snapOn = false;       // ima da barra flutuante: o gizmo encaixa na grade de snapStep (igual a Ctrl ao arrastar)
  float snapStep = 0.25f;    // passo da grade do ima, em metros
  // Desfazer/Refazer (undo.hpp). `interactingPrev` detecta o fim de uma interacao do usuario.
  UndoStack undoStack; bool interactingPrev = false;
  // Navegacao livre (tecla Alt): camera em primeira pessoa na janela Scene. WASD anda, Q/E desce/sobe, Shift acelera.
  bool freeFly = false;
  tool::Vec3 flyPos{0, 2, 6};
  float flyYaw = 0.f, flyPitch = 0.f;   // yaw 0 = olhando para -Z
  float flySpeed = 6.f;                 // m/s
  bool flyChanged = false;              // a UI pediu para entrar/sair da navegacao livre: main.cpp ajusta o mouse (modo relativo)
  float mouseDX = 0.f, mouseDY = 0.f;   // movimento bruto do mouse acumulado no quadro (so usado na navegacao livre)

  // execucao (Play)
  bool playing = false;
  // Variaveis do jogo (SavePoint/UI/Narrative) e eventos de UI da ultima passada (limpos a cada quadro de Play).
  std::uint64_t sigGpu = 0, sigCpu[2] = {0, 0}; bool sigGpuValid = false, sigCpuValid[2] = {false, false};   // assinatura (casters + luz) do ultimo shadow map, por renderer/vista (sleeper de sombras)
  std::unordered_map<std::string, float> vars;
  // Eventos enviados a objetos (acao "send" do Narrative / futuro script): fila por objeto, limpa a cada Play.
  std::unordered_map<uint32_t, std::vector<std::string>> objectInbox;
  std::vector<std::string> narrPending;   // eventos do Narrative a disparar DEPOIS do quadro (evita reentrar no runtime)
  // Scripts ToolObject (QuickJS): so ativos durante o Play. Pedidos dos scripts entram na fila e sao aplicados depois do quadro.
  ScriptHost scriptHost;
  std::vector<std::pair<std::string, float>> scriptDelayed;   // destroy(nome, segundos) pendentes
  ScriptHost::Entry scriptEntryFor(tool::Entity e);
  void startScripts(); void checkAllScripts(); void tickScripts(float dt); void applyScriptCmds(); void fillScriptInput();
  void scriptCall(ScriptHost::Inst& in, int what, float dt, const std::string& ev);   // what: 1 evento, 2 update
  // copia um objeto (sem gravar arquivos de script novos). newName: nome da copia ("" = mantem o nome);
  // pos: posicao local da copia (nullptr = mantem a do original).
  tool::Entity spawnCopy(const std::string& name, const std::string& newName = std::string(), const float* pos = nullptr);
  void stopScripts() { scriptHost.close(); scriptDelayed.clear(); }
  // Teste de ECS (ecs_test.hpp): cria/atualiza o objeto ECScall com N esferas e da Play.
  bool pushRuntimeBody(tool::Entity e);   // corpo fisico para um objeto criado durante o Play (sem Rebuild)
  void pushVoxelChunkPhysics(tool::Entity e, const VoxelChunk& chunk, const Transform& t);   // colunas solidas -> caixas estaticas Newtoon
  void tickSpawners(float dt);
  void tickMovers(float dt);   // "test ecs": move as instancias sem fisica (so Transform)
  void startEcsTest(long long n, bool physics = true);
  void startChunkTest(long long n);
  void startTerrainTest(long long planes, long long totalTris);
  void startTerrain2Test(long long planes, long long totalTris, long long grassPerTile);
  void startCloudsTest(long long count);
  void startCrowdTest(long long n);
  void clearCrowdTest();
  void clearGrassTest();
  void syncGrassToEm();
  void tickProgressiveTests();
  void flushProgressiveTests();
  void cancelProgressiveTests();
  void sendEvent(const std::string& target, const std::string& ev); void setActiveByName(const std::string& n, bool on);
  struct Bounds { tool::Vec3 center{}; float radius = 0.f; tool::Vec3 lo{}, hi{}; };
  struct BoundsEntry { size_t n = 0; const void* data = nullptr; tool::u32 revision = 0; Bounds b; };
  std::unordered_map<const tool::Mesh*, BoundsEntry> boundsCache_;   // esfera de cada malha (para o frustum culling)
  // Cache de matrizes mundiais por quadro de preparacao: vetor plano indexado por e.index (sem alocar no por objeto).
  // Uma entrada vale se `stamp` == renderWorldMatStamp_ e a geracao confere; limpar o cache = ++stamp (O(1)).
  struct WorldMatSlot { tool::Mat4 m; std::uint32_t gen = 0; std::uint32_t stamp = 0; };
  std::vector<WorldMatSlot> renderWorldMatCache_;
  std::uint32_t renderWorldMatStamp_ = 0;
  bool renderWorldMatCacheActive_ = false;
  // Hash dos casters de sombra calculado uma vez por vista e compartilhado entre a assinatura do sol e a das luzes pontuais.
  // Assinaturas por valor dos vetores densos de Transform e Parent (ver beginWorldMatFrame): o cache de matrizes mundiais
  // vale ENTRE quadros e vistas enquanto elas nao mudarem. Exatas para qualquer caminho de escrita (nao dependem de API).
  // VERSOES vistas na ultima construcao do cache (World::epochOf / structuralEpoch): sem mudanca = cache valido, custo O(1).
  std::uint64_t worldTxEpoch_ = 0, worldParEpoch_ = 0, worldStructEpoch_ = 0; bool worldMatBuilt_ = false;
  // Cache dos pedacos de multimaterial por objeto (chave = indice da entidade). So e usado na thread de desenho.
  struct SlotCacheEntry {
    const tool::Mesh* src = nullptr;
    std::uint32_t srcRevision = 0;
    std::size_t slots = 0;
    std::vector<std::uint16_t> faces;
    std::vector<mesh_slots::SlotPart> parts;
  };
  std::map<std::uint32_t, SlotCacheEntry> slotCache_;
  std::uint32_t slotRevision_ = 0x40000000u;   // base das revisoes dos pedacos (longe das revisoes das malhas comuns)
  // Pedacos de um objeto com varios slots; refaz so quando a malha, a revisao ou as faces mudam.
  const std::vector<mesh_slots::SlotPart>& slotPartsOf(tool::Entity e, const tool::Mesh& base, const MeshSlotsComp& ms) {
    SlotCacheEntry& en = slotCache_[e.index];
    if (en.src != &base || en.srcRevision != base.revision || en.slots != ms.materials.size() || en.faces != ms.faceSlot) {
      en.src = &base; en.srcRevision = base.revision; en.slots = ms.materials.size(); en.faces = ms.faceSlot;
      en.parts = mesh_slots::split(base, ms.faceSlot, ms.materials.size(), slotRevision_);
      slotRevision_ += static_cast<std::uint32_t>(ms.materials.size()) + 1u;
    }
    return en.parts;
  }
  std::atomic<unsigned> worldMatMisses_{0};   // falhas de cache em worldMat() desde o ultimo zerar (o bench imprime por quadro)
  unsigned long long worldMatRebuilds_ = 0;   // quantas vezes o cache foi atualizado (completo ou incremental; versao mudou)
  unsigned long long worldMatMissTotal_ = 0;  // soma das falhas de cache (antes de zerar a cada vista)
  void beginWorldMatFrame();   // valida/atualiza o cache de matrizes mundiais: so o que mudou (e descendentes) se der, senao tudo (editor_hier.hpp)
  // ---- Atualizacao INCREMENTAL do cache de matrizes (docs/planos/40_ENTITY_MANAGER.md, secao "Mudancas por entidade") ----
  // O cache persiste entre quadros (o carimbo so muda em reconstrucao completa). Com o cursor do World::changeMark, so as entidades cujo
  // Transform/Parent/estado mudou (+ descendentes, pelo indice de filhos abaixo) sao recalculadas; o resto fica como esta.
  std::uint64_t wmChangeMark_ = 0;                 // cursor da ultima atualizacao do cache de matrizes
  bool wmIncValid_ = false;                        // o cache esta completo e o indice de filhos confere: permite atualizar so o que mudou
  bool wmCacheStale_ = false;                      // true quando gpuMotionAll pulou a reconstrucao do cache da CPU (reconstroi ao sair)
  std::vector<std::uint32_t> wmFirstChild_, wmNextSib_, wmPrevSib_, wmParent_;   // filhos por pai (lista encadeada indexada por e.index; ~0u = nenhum)
  std::vector<std::uint32_t> wmScratch_, wmStack_, wmParChanged_;                // reservas reusadas (sem alocar por quadro)
  std::vector<std::uint32_t> wmDirty_;             // matrizes que MUDARAM desde o ultimo consumo (o em_sync consome; ver emSyncScene)
  std::vector<std::uint8_t> wmDirtyFlag_;          // 1 = ja esta em wmDirty_
  bool wmDirtyAll_ = true;                         // reconstrucao completa (ou lista cheia): o consumidor varre tudo
  unsigned long long worldMatIncremental_ = 0, worldMatIncRecomputed_ = 0;   // atualizacoes incrementais e matrizes recalculadas nelas
  void wmLink(std::uint32_t child, std::uint32_t parent);     // (re)liga child sob parent no indice de filhos
  void wmUnlink(std::uint32_t child);
  unsigned long long wmFail_[5] = {0, 0, 0, 0, 0};   // por que a atualizacao incremental desistiu: Transform em massa, Parent em massa, entidades em massa, mudou demais, orcamento
  bool wmUpdateIncremental();                      // false = nao deu (escrita em massa, cursor velho, mudou demais): reconstrucao completa
  void wmMarkRtMoved(std::uint32_t i);
  void wmMarkDirty(std::uint32_t i);
  std::uint64_t casterSignatureEpoch();   // assinatura dos casters por VERSAO, O(1) + O(voxel chunks) (ver casterHash)
  // Verificador por VALOR (nao e o mecanismo): somas dos vetores densos para pegar escrita sem passar pela versao.
  struct ValueSums { std::uint64_t tf = 0, par = 0, mr = 0, inactive = 0; bool operator==(const ValueSums&) const = default; };
  ValueSums valueSumsNow();
  struct VersionSample { std::uint64_t tf = 0, par = 0, mr = 0, inact = 0, st = 0; ValueSums v; bool valid = false; } versionSample_;
  // true = coerente: se nenhuma versao mudou desde a amostra anterior, as somas por valor tambem nao mudaram.
  bool verifyVersionsByValue();
  std::uint64_t casterHashFrame_ = 0; bool casterHashFrameValid_ = false;
  tool::Vec3 casterHashCamEye_{};   // olho da camera para a qual casterHashFrame_ foi calculado
  std::unique_ptr<LightPrism::Rt::Bvh> rtBvh_;                         // BVH da cena para o RT AO (CPU); refeito so se a cena mudou
  std::uint64_t rtSig_ = 0; bool rtHave_ = false;
  bool rtBvhTruncWarned_ = false;                                      // aviso unico quando a cena passa do teto de triangulos da BVH
  std::uint64_t rtTopoSig_ = 0;                                        // hash de topologia: refaz BVH so quando a geometria/ordem muda
  std::size_t rtBuiltTris_ = 0;                                        // contagem no ultimo Build: garante seguranca antes do Refit
  float rtBaseSah_ = 0.f;                                              // custo SAH do ultimo Build para detectar degradacao apos refits
  std::uint32_t rtRefitCount_ = 0;                                     // refits desde o ultimo Build: reavalia SAH a cada 8 refits
  std::uint32_t rtBvhBuilds = 0, rtBvhRefits = 0;                      // contadores para diagnostico e testes automatizados
  // TOOL_RT_PROF=1: media por quadro (ms) de cada etapa da zona RtBvh, impressa a cada 120 quadros (so diagnostico).
  struct { double sig = 0, gather = 0, refit = 0, flat = 0, upload = 0; int n = 0; } rtProf_;
  const bool rtProfOn_ = devFlags().rtProf;
  static double rtMsSince(std::chrono::steady_clock::time_point t0) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); }
  std::uint32_t rtSigFullHashes = 0;                                  // quantas vezes a assinatura varreu a cena inteira (O(N))
  struct RtSigMesh { const tool::Mesh* m; unsigned revision; std::size_t pos, idx; };
  struct { bool valid = false; std::array<std::uint64_t, 17> key{}; std::uint64_t sig = 0, changes = 0; bool meshesValid = false; std::vector<RtSigMesh> meshes; } rtSigCache_;   // ver rtSignature
  std::uint64_t lpGpuSentSig_ = 0;
  std::uint64_t lpEmSentSig_ = 0;
  bool lpEmSentValid_ = false;
  std::vector<LightPrism::Rt::Triangle> rtTris_;                       // buffer reutilizado entre quadros para evitar alocacoes
  // Dados por triangulo do BVH (cor base, normal e emissao) para os efeitos RT: mesma ordem dos triangulos do BVH.
  std::vector<tool::RtTriInfo> rtTriInfo_;
  struct RtBvhAsyncResult {
    std::unique_ptr<LightPrism::Rt::Bvh> bvh;
    LightPrism::Rt::FlatBvh flat;
    std::vector<tool::RtInstInfo> leafMats;
    std::vector<LightPrism::Rt::Triangle> tris;
    std::vector<tool::RtTriInfo> triInfo;
    std::uint64_t sig = 0, topo = 0;
    std::size_t builtTris = 0;
    float baseSah = 0.f;
    bool hasFlat = false;
    bool fromSahRefit = false;
    bool refit = false, rebuilt = false;   // job de Refit (arvore devolvida) e se o SAH degradado forcou Build dentro dele
    std::vector<float> verts4;             // vertices ja no formato da GPU (xyz0): o upload na thread principal so copia
  };
  std::vector<float> rtLastVerts4_;
  // Coleta incremental da BVH de RT: triangulos locais e faixa de cada entidade da ultima coleta completa, mais as matrizes
  // marcadas desde entao pelo cache (wmMarkDirty). rtMovedAll_ = algo fora da lista mudou: proxima coleta e completa.
  struct RtLocalTri { tool::Vec3 a, b, c; };
  struct RtRec { std::uint32_t gen, first, count; };
  std::vector<RtLocalTri> rtLocalTris_;
  std::vector<RtRec> rtRecs_;
  std::vector<std::int32_t> rtRecOf_;
  std::vector<std::uint32_t> rtMoved_;
  std::vector<std::uint8_t> rtMovedFlag_;
  bool rtMovedAll_ = true, rtRecsValid_ = false;
  std::array<std::uint64_t, 17> rtGatherKey_{};
  std::chrono::steady_clock::time_point rtLastGather_{};                // ultima coleta da BVH de RT (limite de 20 por segundo em cena grande)
  std::future<RtBvhAsyncResult> rtBvhFuture_;
  std::uint64_t rtBvhInFlightSig_ = 0;
  bool rtBvhInFlight_ = false;
  LightPrism::Rt::FlatBvh rtLastFlat_;
  std::vector<tool::RtInstInfo> rtLastLeafMats_;
  std::uint64_t rtLastFlatSig_ = 0;
  bool rtLastFlatValid_ = false;
  std::vector<LightPrism::Rt::Triangle> rtScratchTris_;
  std::vector<tool::RtTriInfo> rtScratchTriInfo_;
  // ---- BVH de dois niveis para o RT da Light Prism na GPU (doc 74, secao 9) ----
  // BLAS por malha distinta (espaco do objeto, em cache por ponteiro + revision) e TLAS sobre as instancias (uma por peca de MeshRenderer).
  // Mover um objeto atualiza so o registro da instancia e faz Refit do TLAS (pequeno): sem recoletar triangulos nem tocar nas BLAS.
  // TOOL_RT_FLAT=1 volta a BVH achatada de antes (rtFlat_ pode ser trocado em teste). A CPU (SoftRenderer) segue na BVH achatada.
  bool rtFlat_ = devFlags().rtFlat;
  // hash = amostra do conteudo da malha: um Mesh novo no mesmo endereco, com mesma revision e tamanhos, nao reaproveita a BLAS velha.
  struct Rt2Blas { bool built = false; unsigned revision = 0; std::size_t pos = 0, idx = 0; std::uint64_t hash = 0; std::uint32_t id = LightPrism::Rt::BlasArena::kNone; std::uint64_t seen = 0; };
  struct Rt2Inst { Rt2Blas* blas = nullptr; float o2w[12]{}; LightPrism::Rt::TlInst rec{}; };   // rec: w2o, material e flags (offsets da BLAS entram ao empacotar)
  LightPrism::Rt::BlasArena rt2Arena_;
  LightPrism::Rt::Tlas rt2Tlas_;
  std::unordered_map<const tool::Mesh*, Rt2Blas> rt2BlasOf_;
  std::vector<Rt2Inst> rt2Inst_;                       // ordem da coleta
  std::vector<LightPrism::Rt::TlInst> rt2Gpu_;         // ordem das folhas do TLAS: o que sobe para a GPU
  std::vector<RtRec> rt2Recs_;                         // faixa de instancias de cada entidade
  std::vector<std::int32_t> rt2RecOf_;
  std::vector<std::uint32_t> rt2Emissive_;             // instancias com emissao (amostragem direta do GI)
  std::array<std::uint64_t, 17> rt2GatherKey_{};
  std::uint64_t rt2Sig_ = 0, rt2SentSig_ = 0, rt2Epoch_ = 0;
  bool rt2Valid_ = false, rt2RecsValid_ = false, rt2EmDirty_ = true, rt2BudgetWarned_ = false;
  // Build assincrono de BLAS grande (dois niveis): a thread principal nao trava no join do Prepare da malha enorme (ex.: Bistro).
  // Malhas acima de rt2AsyncTris_ constroem o BVH fora da thread principal; ficam fora do RT por 1-3 quadros ate o Commit, como o caminho flat.
  struct Rt2Pending { const tool::Mesh* mesh = nullptr; unsigned revision = 0; std::size_t pos = 0, idx = 0; std::uint64_t hash = 0; std::future<LightPrism::Rt::BlasArena::Built> fut; };
  std::vector<Rt2Pending> rt2Pending_;
  std::size_t rt2AsyncTris_ = 80000;   // acima disto a BLAS vai para segundo plano (testes baixam o valor para exercitar o caminho)
  std::uint32_t blasBuilds = 0, tlasBuilds = 0, tlasRefits = 0;   // contadores do caminho de dois niveis (diagnostico e testes)
  std::uint32_t tlasBuildSah = 0, tlasBuildStruct = 0;            // motivo do rebuild de TLAS: SAH degradado (dinamico) vs mudanca estrutural (auditoria P0)
  std::uint32_t rtStructCollects_ = 0;                            // coletas estruturais completas do TLAS (diagnostico do stutter "laranja+azul": quantas vezes o portao incremental caiu)
  std::uint8_t rtStructReasonLast_ = 255;                         // ultima chave que forcou a coleta: 0..16 = indice de rtSignature (makeKey); 200=malha, 201=rtMovedAll, 202=rt2RecsValid, 203=1a vez
  std::uint64_t psigCpu[2] = {0, 0}; bool psigCpuValid[2] = {false, false};   // assinatura das sombras de pontual/spot (CPU), por vista (0 = Scene, 1 = Game)
 std::vector<std::string> uiEvents;
  // Particulas (biblioteca tool::particles, componente ParticleFxComp): sistema CPU por entidade + quads do ultimo quadro.
  // updateFx avanca a simulacao; submitFx entrega os quads ao GpuRenderer (ver fx_particles.hpp).
  struct FxRuntime {
    std::unique_ptr<tool::particles::ParticleSystem> sys;
    // Fluido (ParticleFxComp::fluid): simulacao SPH da entidade; quando existe, substitui o sistema de efeito.
    std::unique_ptr<fluid::Sim> fluidSim;
    tool::particles_ecs::EmitterHandle ecsHandle{};   // handle no ParticleWorld quando ParticleFxComp::useEcs = true
    bool usingEcs = false;
    tool::u32 cap = 0;                         // capacidade do pool com que o sistema foi criado
    uint32_t gen = 0;                          // geracao da entidade dona deste slot
    uint32_t touched = 0;                      // ultimo fxFrame em que a entidade existia (limpeza)
    bool effectSynced = false;                 // evita copiar std::vector<Module/Burst> todo quadro quando nada mudou
    tool::Mat4 lastWm{};
    tool::particles::QuadBatch batch;          // quads do ultimo desenho (billboards da camera da vista)
    std::vector<tool::particles::QuadInstance> sorted;   // copia ordenada de tras para frente (alfa)
    tool::particles::QuadSortScratch scratch;
  };
  std::vector<tool::particles::ParticleSystem*> fxUpdateBatch_;
  std::unordered_map<uint32_t, FxRuntime> fxRt;          // por indice de entidade
  uint32_t fxFrame = 0;
  bool fxRender = true;                                  // false: so simula, sem entregar quads ao renderer (medicao A/B)
  tool::u64 fxQuadsLast = 0;                             // quads entregues ao renderer no ultimo submitFx
  void updateFx(float dt);
  void submitFx(const tool::Camera& cam);
  // Narrative Controller em execucao (so durante o Play) + codigo da cena
  struct NarrRun { tool::narr::Program prog; std::unique_ptr<tool::narr::Runtime> rt; };
  std::unique_ptr<NarrRun> narrRun;
  bool ensureSceneCode(); void openSceneNarrative(); tool::Entity findByName(const std::string& n);
  void startNarrative(); void syncNarrativeVars(); void tickNarrative(float dt, const std::vector<std::string>& events);
  void narrativeAction(const std::string& name, const std::string& arg); void onCreated(tool::Entity e, const std::string& templateName = "");
  bool paused = false, stepOnce = false;   // Pause: congela fisica/tools/sol; Step avanca 1/60 s
  // Entrada (Input Map) e Play
  InputMap inputMap = InputMap::defaults();   // Project/input_map.json
  tool::InputSystem input;                    // acoes "Player 1/jump"... (preenchido por tick() durante o Play)
  tool::RawInput rawInput;
  InputSampler sampler;
  bool injectInput = false;                   // testes: nao ler o SDL, usar rawInput como esta
  bool uiTyping = false;                      // a UI esta recebendo texto: o jogo nao le o teclado
  PlayRuntime play;                           // fisica + estado do Play (so durante o Play)
  void applyInputMap() { inputMap.apply(input); }
  float sunRuntime = 0.f;   // horas do jogo decorridas desde o Play (o relogio do sol faz o loop em dayHours)
  // Sondas de reflexo (plano 43, escopo 2): uma entrada por LightProbeComp, com o atlas RGBA8 (3 x 2 faces) e o progresso.
  // sh = luz indireta da sonda (SH9 de irradiancia, E/pi) calculada do atlas quando a captura termina.
  struct ProbeBake { tool::Entity e{}; tool::u32 nextFace = 0; bool complete = false; std::vector<tool::u8> atlas; LightPrism::Ibl::Sh9 sh{};
  };
  std::vector<ProbeBake> probeBakes_;
  bool probeBaking_ = false;               // true durante a captura: renderScene nao escolhe sonda nem captura outra
  bool probeStepDone_ = false;             // uma face por quadro: reseta em beginRenderStatsFrame
  tool::AudioSystem audio;
  tool::VoiceId previewVoice{};
  struct PlayingSource { tool::Entity e; tool::VoiceId voice; };
  std::vector<PlayingSource> playingSources;   // sons do Play: acha os que ficaram sem dono (objeto apagado, componente tirado)

  // API grafica: 0 = Software (CPU); 1 = Vulkan; 2 = OpenGL; 3 = D3D12 (so Windows)
  int apiChoice = 0, apiActive = 0;   // apiActive: API em uso; apiChoice: o que esta ativo agora (0 = CPU)
  int apiRequested = 0;               // o que o usuario escolheu (radio e projeto); sobrevive a uma falha de inicializacao
  int apiPending = -1;                // troca pedida que ainda nao foi aplicada (-1 = nenhuma)
  // Culling de frustum de objetos na GPU (compute + draw indireto, so passe opaco). Desligavel por --no-gpu-cull (A/B no bench).
  // Ver gpuCullKeepCpuFrustum: por padrao a CPU segue filtrando por objeto; com o drop, a GPU e a unica fonte do frustum.
  bool gpuCullEnabled = true;
  // Padrao: a CPU continua filtrando por objeto (barato: so os visiveis viram Draw no renderer) e o compute vira 2o filtro.
  // Medido (5000 instancias, Vulkan): largar o frustum da CPU manda os ~5000 objetos ao renderer (Draw/Material, empacotar e
  // subir 160 B cada) e custou +1 a +1,5 ms por quadro. --gpu-cull-drop-cpu-frustum deixa SO a GPU como fonte do frustum.
  bool gpuCullKeepCpuFrustum = true;
  bool gpuFrustumActive = false;      // este quadro: GPU ativa e culling GPU de objetos valendo (calculado em renderView)
  // Modo de oclusao efetivo no ultimo quadro: "gpu" (HiZ no compute de culling), "cpu" (buffer por software) ou "off". Ver RenderSettings::occlusionMode.
  const char* occlusionModeUsed = "off";
  const char* lastOcclusionOffReason_ = "ok";
  const char* occlusionOffReason() const { return lastOcclusionOffReason_; }
  // Experimento --gpu-motion (docs/planos/31): objetos opacos viram uma cena PERSISTENTE na GPU (buffer gravado uma vez), o movimento dos
  // MoverComp roda no compute (motion_cull.hlsl) a partir do tempo uniforme e o desenho e indireto. A CPU nao calcula posicao nem monta Draw
  // por objeto. Sem a flag nada muda. Limites: so passe opaco (sem sombra projetada, prepasso/SSAO e emissao dessa cena), so Vulkan/D3D12.
  bool gpuMotion = false;             // pedido (--gpu-motion)
  bool gpuMotionLive_ = false;        // a cena persistente esta valendo na ultima vista
  double gpuMotionTime_ = 0.0;        // tempo uniforme T (s) enviado ao compute; avanca em tickMovers
  std::array<std::uint64_t, 9> gpuMotionKey_{};   // versoes/estado que geraram a cena persistente atual
  bool gpuMotionKeyValid_ = false;
  std::vector<tool::Entity> gpuCpuList_;          // entidades que a cena persistente NAO cobre (translucidas, selecionada, com sombra, emissivas): a CPU as desenha
  bool gpuMotionBuildFailed_ = false;
  unsigned long long gpuMotionBuilds_ = 0;        // quantas vezes a cena persistente foi regravada
  // Entity Manager (docs/planos/40_ENTITY_MANAGER.md): o objeto C++ que e dono de todas as instancias de malha opacas da cena. O editor
  // so registra/atualiza proxies por VERSAO (em_sync.hpp); a copia na GPU, o culling e o LOD ficam no GpuRenderer. TOOL_EM=0 desliga.
  std::unique_ptr<tool::render::EntityManager> emStore_;
  bool emLive_ = false;                            // este quadro/vista desenha pelo Entity Manager (so Vulkan/D3D12)
  bool motionTeleport_ = false, emTeleport_ = false;   // salto de proposito (undo/redo, play, cena): velocidade de objeto zero no proximo quadro
  void motionTeleport() { motionTeleport_ = true; }
  int emMotionLastVi_ = 9;                         // ultima vista que passou por emSyncScene (detecta o inicio de um quadro; ver advanceMotion)
  bool emFailed_ = false;                         // a GPU falhou ao sincronizar: volta ao caminho da CPU ate recarregar a cena
  // Streaming espacial por regiao (autoridade do EntityManager para carregar/descarregar objetos via dormancy).
  bool emStreamWasOn_ = false;
  int emStreamFocusRx_ = 0x7fffffff, emStreamFocusRz_ = 0x7fffffff;
  std::uint64_t emStreamSig_ = 0;
  std::size_t emStreamLoaded_ = 0, emStreamUnloaded_ = 0;
  void updateRegionStreaming(const tool::Vec3& focusPos);
  // Por entidade (indexado por e.index): proxy, assinatura do MeshRenderer, geracao e destino (0 = nada, 1 = proxy do EM, 2 = lista da CPU, 3 = inativo).
  struct EmEntry { tool::render::ProxyHandle h = tool::kNullHandle; std::uint64_t sigMr = 0; std::uint32_t gen = ~0u, seen = 0, cand = 0; std::uint8_t state = 0, casts = 0, sel = 0, candMr = 0; };   // cand = carimbo de "ja candidato" (sincronizacao incremental)
  std::vector<EmEntry> emEntry_;
  std::unordered_map<std::uint32_t, std::vector<tool::render::ProxyHandle>> emMultiParts_;   // submeshes extras (parte 1..N-1) de modelos multi-material no EM GPU
  struct EmStaticBatch { std::unique_ptr<tool::Mesh> mesh; tool::render::EmMeshId meshId = tool::render::kEmNone; tool::render::ProxyHandle h = tool::kNullHandle; };
  std::vector<EmStaticBatch> emStaticBatches_;       // lotes espaciais 16m de nos estaticos (shape=3, node>=0) com count==1
  std::vector<std::uint32_t> emStaticMembers_;       // entidades absorvidas pelos lotes atuais (state == 4)
  bool emStaticDirty_ = true;
  bool emDeferStaticBatch = false;
  std::size_t emStaticBatchCount() const { return emStaticBatches_.size(); }
  std::vector<tool::Entity> emCpuList_;            // MeshRenderer que o EM NAO cobre (translucidos, emissivos, selecionado, no de modelo, sem malha): a CPU desenha
  std::vector<tool::Entity> emShadowList_;         // donos de proxy que projetam sombra: a CPU manda so a sombra (EM3 move isso para a GPU)
  // Por entidade VoxelChunk: ate kBlockTypes-1 proxies no EntityManager (um por tipo de bloco nao vazio),
  // entrando no Mega-Buffer, Hi-Z Occlusion, CSM GPU e geracao automatica de LOD0/LOD1/LOD2.
  struct EmChunkEntry {
    tool::render::ProxyHandle h[kBlockTypes] = {};
    std::uint64_t sig = 0;
    std::uint32_t gen = ~0u, seen = 0, layer = 0;
    tool::render::Mat34 world{};
    bool hasWorld = false;
  };
  std::unordered_map<std::uint32_t, EmChunkEntry> emChunks_;
  std::vector<tool::render::ProxyHandle> emCrowd_;   // Tier::CrowdMass (proxies 100% GPU no EntityManager, custo 0 de ECS/CPU)
  std::vector<tool::render::ProxyHandle> emGrass_;   // Tier::CrowdMass de grama (test terrain2: losango 4 pontas 100% GPU)
  struct GrassBladeInstance { float x, y, z, yaw, scale, r, g, b; };
  std::vector<GrassBladeInstance> grassData_;        // fonte persistente da grama: sobrevive a rebuild do emStore_ (assetsChanged/troca de API)
  std::uint64_t emGrassStoreUid_ = 0;                // uid do emStore_ onde emGrass_ foi registrado
  tool::Mesh grassBladeMesh_;                        // malha estatica da grama (4 vertices, 2 tris, dupla face)
  struct TerrainJob {
    bool active = false;
    int cols = 0, rows = 0, sub = 1;
    std::size_t total = 0, next = 0, perFrame = 1;
    std::size_t actualTris = 0, actualVerts = 0, grassSpawned = 0;
    long long grassPerTile = 0;
    float tileSize = 24.f, gridOriginX = 0.f, gridOriginZ = 0.f;
    std::uint32_t seed = 0, grassSeed = 0;
    double startedAt = 0.0;
    tool::render::EmMeshId grassMeshId = tool::render::kEmNone;
    tool::render::EmMaterialId grassMatId = tool::render::kEmNone;
  } terrainJob_;
  struct CloudsJob {
    bool active = false;
    long long total = 0, spawned = 0, perFrame = 1;
    std::size_t totalBudget = 0;
    float skySpan = 60.f;
    std::uint32_t seed = 0;
    double startedAt = 0.0;
    tool::particles::Effect baseFx{};
  } cloudsJob_;
  struct ChunkJob {
    bool active = false;
    long long targetBlocks = 0, spawnedBlocks = 0;
    int maxChunks = 256, maxCy = 0, chunksCreated = 0, maxPeakSeen = 0;
    std::size_t nextCoord = 0, perFrame = 4;
    std::vector<std::pair<int, int>> coords;
    MountainParams mp{};
    double startedAt = 0.0;
  } chunkJob_;
  struct CrowdJob {
    bool active = false;
    std::size_t total = 0, spawned = 0, perFrame = 2048;
    float span = 30.f;
    std::uint32_t seed = 0x51C0FFEEu;
    double startedAt = 0.0;
    tool::render::EmMeshId meshId = tool::render::kEmNone;
    tool::render::EmMaterialId matId = tool::render::kEmNone;
  } crowdJob_;
  std::uint32_t emChunkSeenStamp_ = 0;
  std::array<std::uint64_t, 13> emKey_{}; bool emKeyValid_ = false;   // versoes da ultima sincronizacao: igual = nada a fazer (O(1))
  std::uint32_t emSeenStamp_ = 0;
  std::uint64_t emChangeMark_ = 0;                 // cursor do World::changeMark da ultima sincronizacao do EM (so o que mudou depois dele)
  std::uint32_t emCandStamp_ = 0;                  // carimbo de candidatos da sincronizacao incremental atual
  std::vector<std::uint32_t> emCandScratch_;       // candidatos (indices de entidade) reusados entre quadros
  struct EmSyncWork { std::uint32_t idx = 0; std::uint8_t kind = 0; tool::render::Mat34 m{}; };
  struct EmGridKeyHash {
    std::size_t operator()(const std::array<int, 3>& k) const noexcept {
      std::uint64_t h = static_cast<std::uint32_t>(k[0]);
      h = (h * 0x9E3779B97F4A7C15ull) ^ static_cast<std::uint32_t>(k[1]);
      h = (h * 0x9E3779B97F4A7C15ull) ^ static_cast<std::uint32_t>(k[2]);
      return static_cast<std::size_t>(h ^ (h >> 29));
    }
  };
  struct EmSyncScratch {
    std::vector<EmSyncWork> work;
    std::unordered_map<std::array<int, 3>, const VoxelChunk*, EmGridKeyHash> grid;
  } emScratch_;
  tool::Entity emPrevSelected_{};
  struct EmSyncStats { std::uint64_t syncs = 0, added = 0, removed = 0, moved = 0, refreshed = 0; std::uint64_t mrDirtySyncs = 0, cleanSyncs = 0; double cleanScanMs = 0.0, cleanApplyMs = 0.0; double lastMs = 0.0, totalMs = 0.0, scanMs = 0.0, applyMs = 0.0; std::uint64_t incSyncs = 0, fullSyncs = 0, candidates = 0; } emSync_;   // scanMs = passada paralela, applyMs = passada serial
  void emReset();                                  // descarta o Entity Manager (nova cena / nova GPU): o proximo emSyncScene recria tudo
  void emSyncScene();                              // registra/remove/atualiza proxies das entidades que mudaram (em_sync.hpp)
  // Tabela por objeto de SSS/SSP (slot 0 = mundo/desligado, 1..63 = perfis locais deduplicados para GPU & EntityManager).
  static constexpr std::size_t kMaxSssProfiles = 64u;
  std::array<tool::SssProfileGPU, kMaxSssProfiles> sssProfileTable_{};
  tool::u32 sssProfileCount_ = 1u;
  bool anyPhysicalSss_ = false;
  std::uint64_t sssTableSig_ = 0;
  std::array<std::uint64_t, 4> sssBuildKey_{};
  bool sssBuildKeyValid_ = false;
  std::vector<tool::u8> sssSlotByEntity_;
  std::vector<tool::Entity> physicalSssEntities_;
  std::uint64_t sssCurveHash() const {
    std::uint64_t h = sssCurve.enabled ? 0xA0761D6478BD642Full : 0x517CC1B727220A95ull;
    auto mixF = [&](float f) {
      std::uint32_t u = 0;
      std::memcpy(&u, &f, sizeof u);
      h = (h ^ u) * 0x9E3779B97F4A7C15ull;
    };
    mixF(sssCurve.shadow.x); mixF(sssCurve.shadow.y); mixF(sssCurve.shadow.z);
    mixF(sssCurve.neutral.x); mixF(sssCurve.neutral.y); mixF(sssCurve.neutral.z);
    mixF(sssCurve.highlight.x); mixF(sssCurve.highlight.y); mixF(sssCurve.highlight.z);
    mixF(sssCurve.wrap); mixF(sssCurve.strength);
    return h;
  }
  bool fillLocalSss(tool::Entity e, const MeshRenderer& mr, tool::Material::LocalSss& out) const {
    out = tool::Material::LocalSss{};
    if (!mr.sspEnabled) return false;
    const SssLocalComp* sl = std::as_const(scene.world()).get<SssLocalComp>(e);
    const int slMode = sl ? ((sl->curve.mode != 0) ? std::clamp(sl->curve.mode, 0, 2) : (sl->curve.enabled ? 2 : 0)) : 0;
    if (sl && slMode != 0) {
      out.enabled = true;
      out.mode = slMode;
      out.preset = std::clamp(sl->curve.preset, 0, 4);
      out.scatterColor = {sl->curve.scatterColor[0], sl->curve.scatterColor[1], sl->curve.scatterColor[2]};
      out.radius = sl->curve.radius;
      out.transmission = sl->curve.transmission;
      out.thickness = sl->curve.thickness;
      out.distortion = sl->curve.distortion;
      out.power = sl->curve.power;
      out.shadow = {sl->curve.shadow.x, sl->curve.shadow.y, sl->curve.shadow.z};
      out.neutral = {sl->curve.neutral.x, sl->curve.neutral.y, sl->curve.neutral.z};
      out.highlight = {sl->curve.highlight.x, sl->curve.highlight.y, sl->curve.highlight.z};
      out.wrap = sl->curve.wrap;
      out.strength = sl->curve.strength;
      return true;
    }
    if (!sssCurve.enabled || sssCurve.strength <= 0.001f) {
      out.enabled = true;
      out.mode = 2;
      out.shadow = {sssCurve.shadow.x, sssCurve.shadow.y, sssCurve.shadow.z};
      out.neutral = {sssCurve.neutral.x, sssCurve.neutral.y, sssCurve.neutral.z};
      out.highlight = {sssCurve.highlight.x, sssCurve.highlight.y, sssCurve.highlight.z};
      out.wrap = sssCurve.wrap;
      out.strength = (sssCurve.strength > 0.001f) ? sssCurve.strength : 1.f;
      return true;
    }
    return false;
  }
  void applyLocalSssToMaterial(tool::Entity e, const MeshRenderer& mr, tool::Material& m) const {
    if (fillLocalSss(e, mr, m.localSss)) {
      m.localSss.profileIdx = (e.index < sssSlotByEntity_.size()) ? sssSlotByEntity_[e.index] : 0u;
    } else {
      m.localSss = tool::Material::LocalSss{};
    }
  }
  void rebuildSssProfileTable() {
    const tool::World& cw = std::as_const(scene.world());
    const std::uint64_t ch = sssCurveHash();
    const std::array<std::uint64_t, 4> key = {cw.structuralEpoch(), cw.epochOf<MeshRenderer>(), cw.epochOf<SssLocalComp>(), ch};
    if (sssBuildKeyValid_ && key == sssBuildKey_) return;
    sssBuildKey_ = key;
    sssBuildKeyValid_ = true;
    sssProfileTable_[0] = tool::SssProfileGPU{};
    sssProfileCount_ = 1u;
    anyPhysicalSss_ = false;
    physicalSssEntities_.clear();
    const auto mv = cw.denseView<MeshRenderer>();
    std::uint32_t maxIdx = 0;
    for (std::size_t p = 0; p < mv.n; ++p) maxIdx = std::max(maxIdx, mv.idx[p]);
    if (mv.n == 0) sssSlotByEntity_.clear();
    else sssSlotByEntity_.assign(static_cast<std::size_t>(maxIdx) + 1u, 0u);
    struct ActiveSss { std::uint32_t idx; std::uint32_t gen; tool::Material::LocalSss ls; };
    std::vector<ActiveSss> active;
    for (std::size_t p = 0; p < mv.n; ++p) {
      const std::uint32_t i = mv.idx[p];
      if (!cw.aliveIndex(i)) continue;
      const tool::Entity e{i, cw.generationAt(i)};
      tool::Material::LocalSss ls;
      if (fillLocalSss(e, mv.data[p], ls)) active.push_back({i, e.generation, ls});
    }
    std::sort(active.begin(), active.end(), [](const ActiveSss& a, const ActiveSss& b) { return a.idx < b.idx; });
    for (const ActiveSss& item : active) {
      const tool::SssProfileGPU gp = item.ls.toGpu();
      tool::u8 slot = 0;
      for (tool::u32 s = 1u; s < sssProfileCount_; ++s) {
        if (std::memcmp(&sssProfileTable_[s], &gp, sizeof(gp)) == 0) { slot = static_cast<tool::u8>(s); break; }
      }
      if (slot == 0) {
        if (sssProfileCount_ < kMaxSssProfiles) {
          slot = static_cast<tool::u8>(sssProfileCount_);
          sssProfileTable_[sssProfileCount_++] = gp;
        } else {
          slot = static_cast<tool::u8>(kMaxSssProfiles - 1u);
        }
      }
      sssSlotByEntity_[item.idx] = slot;
      if (item.ls.mode == 1) {
        anyPhysicalSss_ = true;
        physicalSssEntities_.push_back(tool::Entity{item.idx, item.gen});
      }
    }
    std::uint64_t sig = ch ^ (static_cast<std::uint64_t>(sssProfileCount_) * 0x9E3779B97F4A7C15ull) ^ (anyPhysicalSss_ ? 0xBF58476D1CE4E5B9ull : 0ull);
    for (tool::u32 s = 1u; s < sssProfileCount_; ++s) {
      const auto* w = reinterpret_cast<const std::uint32_t*>(&sssProfileTable_[s]);
      for (std::size_t k = 0; k < sizeof(tool::SssProfileGPU) / 4u; ++k) {
        sig = (sig ^ w[k]) * 0x9E3779B97F4A7C15ull;
        sig ^= sig >> 29;
      }
    }
    sssTableSig_ = sig;
  }
  // GI por sondas (gi_sync.hpp): copia da cena entregue a thread das sondas e a ultima grade retirada.
  struct GiTrack { tool::RestTracker rest; std::uint32_t stamp = 0; };
  struct GiMeshCopy { std::shared_ptr<const tool::GiMesh> mesh; std::uint32_t revision = 0; std::size_t verts = 0, indices = 0; std::uint64_t used = 0; };
  struct GiState {
    std::unordered_map<std::uint64_t, GiTrack> tracks;
    std::unordered_map<const tool::Mesh*, GiMeshCopy> meshes;
    std::unordered_map<std::uint64_t, tool::Vec3> texMean;
    tool::GiLightState light;
    tool::GiPublished pub;
    std::uint64_t sig = 0, gather = 0; std::uint32_t stamp = 0;
    bool lightSent = false, geoSent = false, pending = false, warned = false;   // pending = ha objeto em movimento esperando para voltar
    std::chrono::steady_clock::time_point nextCheck{}, seen[2]{};
    tool::Vec3 ddgiFocus{};
    bool ddgiFocusSet = false;
    tool::GiProbes probes;
  } gi_;
  void giReset();
  void giSync(const tool::Camera& cam, int vi, const tool::Light* sun, const tool::Vec3& ambient);
  void drawGiDebugProbes(const tool::Camera& cam, const tool::Frustum& frustum);
  tool::Vec3 giTextureMean(const tool::Texture* t);
  std::shared_ptr<const tool::GiMesh> giMeshOf(const tool::Mesh& m);
  template <class F> void giEachObject(F&& fn);
  bool emWantedByUser();                           // TOOL_EM e a opcao do objeto Entity Manager
  int apiPendingFrames = 0;           // quadros desenhados com o aviso "Trocando" antes de aplicar
  // Escala padrao 1.0 (modo Standard): 0.5 renderizava a cena pela metade e deixava sombras e AO borrados em projeto novo.
  float renderScale = 1.f;
  bool renderScaleSet = false; // o usuario mexeu na escala: nao sobrescrever ao trocar de API
  // Resolucao dinamica (Q-013): desligada por padrao. Com ela ligada, a escala efetiva e o menor entre a do usuario e a do DRS.
  bool drsOn = false;
  editor::DrsController drs;
  // Upscaling e antialiasing POR SOFTWARE (CPU, tool/render/upscale.hpp), aplicados no tamanho da janela.
  // upscaleMode: 0 = desligado (SDL escala linear), 1 = bilinear, 2 = bicubic, 3 = Lanczos2. aaMode: 0 = desligado, 1 = FXAA.
  int upscaleMode = 2, aaMode = 0;
  int graphicsPreset = 2; // 0 Ultra Low, 1 Low, 2 Standard, 3 High, 4 Ultra, 5 Ultimate
  std::vector<tool::u8> sceneUp, gameUp[2], aaScratch;
  // FSR 1 (GPU): quem chama renderView define fsrOutW/H (tamanho final da imagem; 0 = sem FSR). Depois de renderView,
  // viewOutW/H e o tamanho REAL do buffer devolvido: = fsrOutW/H se o FSR rodou; senao o tamanho de render (w x h).
  int fsrOutW = 0, fsrOutH = 0, viewOutW = 0, viewOutH = 0;
  bool fsrUnavailableWarned = false;   // o aviso "FSR 1 indisponivel" sai uma unica vez
  // O FSR 1 (EASU + RCAS na GPU) vale para esta vista: ligado via FSR 1 ou como fallback real do FSR 4 enquanto motion vectors nao entram.
  bool fsr1Usable() const { return (sceneInfo.render.fsr1 || (sceneInfo.render.fsr4 && fsr4Supported())) && apiActive != 0 && gpuDev && gpu.fsr1Available(); }
  // FSR 4: Vulkan (consulta real do driver FidelityFX) ou D3D12 (paridade via GPU EASU+RCAS enquanto motion vectors/initDx12 entram).
  bool fsr4Supported() const {
#if defined(TOOL_EDITOR_GPU)
    if (apiActive == 0 || !gpuDev) return false;
    if (gpuDev->backend() == tool::rhi::Backend::D3D12) return gpu.fsr1Available();
    return fsrSupport.fsr4Ready();
#else
    return false;
#endif
  }
  // Frame generation (FSR 3.1): ainda nao consultado/integrado, entao sempre false.
  bool frameGenSupported() const {
#if defined(TOOL_EDITOR_GPU)
    return fsrSupport.frameGenReady();
#else
    return false;
#endif
  }
  // Algum FSR esta controlando a escala de render somente quando ha upscaler GPU ativo (nunca reduz resolucao sem upscale!).
  bool fsrControlsScale() const { return fsr1Usable(); }
  // Escala de render efetiva: o UNICO lugar que decide entre o slider e o FSR (usa effectiveRenderScale de project.hpp).
  float renderScaleNow() const {
    RenderSettings r = sceneInfo.render;
    r.fsr1 = fsr1Usable();
    r.fsr4 = false;
    const float base = effectiveRenderScale(r, renderScale);
    return (drsOn && apiActive != 0) ? std::min(base, drs.scale()) : base;
  }
  bool fsr4NoteShown = false;   // o aviso "FSR 4 ainda nao e aplicado" sai uma unica vez no console
  // Consulta o suporte ao FSR 4 uma vez por dispositivo Vulkan (initVulkan cria o contexto e consulta o driver).
  FsrSupport fsrSupport;   // estado do FSR 4 (consulta do driver, contexto, status)
  void probeFsr4() {
    if (!gpuDev) return;
    fsrSupport.probe(*gpuDev);
#if defined(TOOL_EDITOR_GPU)
    gpu.setFsr4Backend(fsrSupport.backend(*gpuDev));   // vazio sem FSR 4 nativo (D3D12, GPU sem suporte): o renderer fica com o FSR 1
#endif
  }
  // FSR 4 de verdade (FFX temporal com velocidade e jitter): so no Vulkan com o contexto pronto. Em D3D12 o toggle vale como FSR 1.
  bool fsr4Native() const {
#if defined(TOOL_EDITOR_GPU)
    return apiActive != 0 && gpuDev && gpuDev->backend() == tool::rhi::Backend::Vulkan && fsrSupport.fsr4Ready();
#else
    return false;
#endif
  }
  // Em todas as APIs de GPU (Vulkan, D3D12, D3D11 e OpenGL) o FXAA roda 100% na GPU (sem fallback de CPU).
  bool gpuFxaaActive() const { return apiActive != 0 && aaMode == 1; }
  // Em modo GPU, escala/AA/FSR rodam na GPU (zero-copy + FSR/FXAA GPU); software scaling so no modo Software (CPU).
  bool softScaling() const { return apiActive == 0 && (upscaleMode != 0 || aaMode != 0); }
  // Converte a imagem renderizada (rw x rh) para a janela (w x h): upscaling + AA (AA na CPU so no modo Software apiActive == 0).
  const tool::u8* finishView(std::vector<tool::u8>& dst, const tool::u8* src, int rw, int rh, int w, int h) {
    const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h) * 4;
    dst.resize(n);
    if (rw == w && rh == h) std::memcpy(dst.data(), src, n);
    else {
      static const tool::UpscaleFilter filters[4] = {tool::UpscaleFilter::Bilinear, tool::UpscaleFilter::Bilinear, tool::UpscaleFilter::Bicubic, tool::UpscaleFilter::Lanczos2};
      ZoneTimer zt(prof, Zone::PostFx);
      tool::upscaleRgba(src, rw, rh, dst.data(), w, h, filters[std::clamp(upscaleMode, 0, 3)]);
    }
    if (aaMode == 1 && apiActive == 0) { ZoneTimer zt(prof, Zone::PostFx); tool::fxaaRgba(dst.data(), w, h, aaScratch); }
    return dst.data();
  }
  // Resolucao do jogo (janela Game): 0 = acompanha a janela x escala; 1..4 = fixa (640x360, 1280x720, 1920x1080, 2560x1440); 5 = personalizada
  int resMode = 0, customW = 1280, customH = 720;
  bool pixelFilter = false; // ampliar a imagem com pixels nitidos (nearest) em vez de suave (linear)
  bool vsync = false;       // VSync isolado do limite de FPS (padrao: desligado)
  int fpsMode = 4;          // 1 = 30; 2 = 60; 3 = 120; 4 = sem limite (padrao)
  bool idleRendering = true; // economiza redesenho quando a interface e a cena estao paradas
  // Ocioso: sem evento (mouse, teclado, janela) ha 3 quadros e sem Play, as vistas 3D nao sao redesenhadas (economiza GPU/CPU).
  int idleFrames = 0;
  // Ocioso = nada muda na tela: sem Play, sem emissor de particulas animando (ou pausado) e sem interacao ha 3 quadros.
  bool fxAnimating = false;   // definido por updateFx: ha particulas animando na cena
  // "Idle rendering" desligado (Settings): as vistas nunca reaproveitam a textura, redesenham todo quadro.
  bool viewsIdle() const { return idleRendering && !playing && !(fxAnimating && !paused) && idleFrames > 3; }
  // Ritmo dos quadros (frame_pacing.hpp): ocioso, o laco dorme e so monta a interface quando algo pede. Qualquer codigo
  // (inclusive outra thread) chama requestFrame() para forcar o proximo quadro.
  std::atomic<bool> frameRequested{false};
  void requestFrame() { frameRequested.store(true, std::memory_order_relaxed); }
  std::uint64_t viewsDirtySerial_ = 1;
  // So na thread principal: alem do quadro da interface, redesenha as vistas 3D (requestFrame sozinho reaproveita a imagem quando ocioso).
  void requestViews() { ++viewsDirtySerial_; idleFrames = 0; viewStaleRetries_ = 0; requestFrame(); }
  bool fpsDirty = true;
  int gpuBadFrames = 0;
  // Tamanho fixo escolhido (retorna false se o modo e "acompanha a janela").
  bool fixedRes(int& w, int& h) const { return ::editor::settings_model::FixedGameSize(resMode, customW, customH, w, h); }
  std::string apiStatus = "Software (CPU)";
  std::unique_ptr<tool::rhi::IDevice> gpuDev;
  tool::GpuRenderer gpu;
  static constexpr tool::u32 kFxEcsWorldBudget = 4000000u;
#if defined(TOOL_EDITOR_GPU)
  std::unique_ptr<tool::particles_ecs::GpuBackend> fxEcsGpu;   // declarado apos gpuDev (destruido antes dele)
#endif
  std::unique_ptr<tool::particles_ecs::ParticleWorld> fxEcsWorld;   // declarado apos fxEcsGpu (solta buffers antes do backend)

  void fxEcsReleaseGpu() {
#if defined(TOOL_EDITOR_GPU)
    if (fxEcsWorld) fxEcsWorld->setBackend(&tool::particles_ecs::cpuBackend());
    fxEcsGpu.reset();
#endif
  }

  void fxEcsSyncBackend() {
    if (!fxEcsWorld) fxEcsWorld = std::make_unique<tool::particles_ecs::ParticleWorld>(kFxEcsWorldBudget);
#if defined(TOOL_EDITOR_GPU)
    if (apiActive != 0 && gpuDev && gpuDev->supportsCompute()) {
      if (!fxEcsGpu) fxEcsGpu = std::make_unique<tool::particles_ecs::GpuBackend>(*gpuDev);
      if (fxEcsGpu && fxEcsGpu->ready()) {
        fxEcsWorld->setBackend(fxEcsGpu.get());
        return;
      }
    }
    fxEcsWorld->setBackend(&tool::particles_ecs::cpuBackend());
#endif
  }

  std::size_t fxRuntimeAlive(const FxRuntime& rt) const {
    if (rt.usingEcs && fxEcsWorld) {
      if (const auto* ec = fxEcsWorld->get(rt.ecsHandle)) return ec->pool.alive();
      return 0;
    }
    if (rt.fluidSim) return rt.fluidSim->alive();   // fluido: as particulas vivas da simulacao SPH
    return rt.sys ? rt.sys->alive() : 0;
  }
  SDL_Window* gpuWin = nullptr;
  // ---- Interface desenhada pelo Diligent (docs/planos/38, etapa 3): o dispositivo da GPU usa a janela principal e
  // apresenta a UI; o SDL_Renderer sai. O main liga uiHook para criar/destruir o backend junto com o dispositivo.
  enum class UiPhase {
    DetachGpu,       // antes de destruir o dispositivo: libera os recursos do backend de UI (ele usa o dispositivo)
    ReleaseWindow,   // antes de criar o dispositivo na janela principal: o SDL_Renderer precisa soltar a janela
    GpuReady,        // dispositivo criado na janela principal: cria e liga o backend (devolve false se falhar)
    UseSdl           // modo CPU ou falha da GPU: a janela volta a ter um SDL_Renderer
  };
  bool uiGpuWanted = false;               // opt-in: TOOL_UI_GPU=1 ou --ui-gpu
  bool uiGpuActive = false;               // a UI esta no Diligent agora (a janela principal pertence ao dispositivo)
  int active3dViews = -1;                 // vistas 3D desenhadas neste quadro (main.cpp, depois do dock); -1 = nao informado
  int viewPolicyViews = 0;                // vistas Scene+Game na tela para a politica de resolucao (viewBudgetSize); 0 = legado (tamanho do painel)
  const void* gpuOutOwner = nullptr;     // ViewTex cuja imagem esta em gpu.out_ (zero-copy); outra vista desenhada a invalida
  // Com a cena parada a vista reusa a imagem anterior. No zero-copy ela mora em gpu.out_, que outra vista pode ter sobrescrito
  // (trocar de aba Scene/Game): ai precisa desenhar de novo.
  // Com mais de uma vista no quadro, a outra vai sobrescrever gpu.out_ logo depois: tambem precisa desenhar (com leitura).
  bool viewImageKept(const ViewTex& t) const { return t.valid() && (!t.external || t.ownImage || (gpuOutOwner == &t && !severalViews())); }
  bool severalViews() const { return active3dViews >= 0 ? active3dViews > 1 : (showScene && showGame); }
  tool::rhi::TextureId lastGpuViewTex{};  // Escopo 02: textura RHI final entregue sem readback quando Zero-Copy esta ativo
  bool renderViewHasCpuPost_ = false;
  bool needViewPixels = false;                 // --bench: desenha vistas proprias e le os pixels na CPU (sem zero-copy)
  bool skipGpuReadback = false;                // --bench sem hash/dump: pula leitura e flush mid-frame sem cair na CPU
  tool::rhi::TextureId viewCopy_[4]{};         // copia por vista: 0 = Scene, 1 e 2 = Game, 3 = Mesh Editor
  bool viewCopyFailed_ = false;
  // Liga a imagem recem-desenhada (lastGpuViewTex) na textura da vista, sem passar pela CPU.
  void attachView(ViewTex& t, int slot) {
    tool::rhi::TextureId img = lastGpuViewTex;
    const bool copy = severalViews();
    if (copy) {
      img = gpuDev->copyTexture(lastGpuViewTex, viewCopy_[slot]);
      if (img.isNull()) { viewCopyFailed_ = true; viewCopyRetryFrame_ = prof.frameIndex + 60; return; }   // a vista mantem a imagem anterior; o proximo quadro usa a leitura
      viewCopyFailed_ = false;
      viewCopy_[slot] = img;
    } else {
      gpuOutOwner = &t;
    }
    t.attachGpu(img, viewOutW, viewOutH);
    t.ownImage = copy;
    t.viewSerial = viewsDirtySerial_;
  }
  // Pos-processamento de imagem (exposicao, vinheta...) na GPU: renderView guarda o fx do pedido; renderScene o entrega ao GpuRenderer
  // antes de end(); gpuPostDone_ diz que a imagem devolvida ja saiu com ele aplicado (a CPU, applyPostFx, so roda sem isso).
  const tool::PostFx* pendingFx_ = nullptr;
  // Indirect Light Probe: exposicao interna (EV) e peso do bloom da sonda ativa neste quadro (ver selectActiveProbe).
  float probeExposureEv_ = 0.f, probeBloomW_ = 0.f;
  // Transicao temporal da oclusao: fator 0..1 (0 = parede bloqueando) que sobe/desce no tempo e o instante do quadro anterior.
  float probeOccFactor_ = 1.f;
  std::chrono::steady_clock::time_point probeOccLast_{};
  bool probeOccInit_ = false;
  // Caixa (AABB local) de cada malha para o teste de oclusao da sonda; revisao e contagem detectam mudanca de malha.
  struct ProbeAabb { tool::u32 revision = 0; std::size_t count = 0; tool::Vec3 lo{}, hi{}; };
  std::unordered_map<const tool::Mesh*, ProbeAabb> probeAabbCache_;
  bool gpuPostDone_ = false;
  bool gpuPostPossible() const { return apiActive != 0 && gpu.postFxReady() && !devFlags().postFxCpu; }
  // Por que a vista NAO usa o zero-copy (nullptr = usa). O texto vai para o log quando muda (ver renderScene): o "GPU readback"
  // de ~15 ms na Scene so some se a causa for conhecida.
  const char* zeroCopyBlocker(int vi) const {
    if (!uiGpuActive) return "UI is not on the GPU device";
    if (apiActive == 0) return "Software (CPU) renderer";
    if (softScaling()) return "software upscaling/AA";
    if (renderViewHasCpuPost_) return "post-processing runs on the CPU (GPU post-fx unavailable or TOOL post-fx CPU flag)";
    if (needViewPixels) return "bench needs CPU pixels";
    // gpu.out_ e um so para todas as vistas: com 2 ou mais NA TELA, attachView copia a imagem na GPU para uma textura da vista.
    // Sem a contagem do quadro (selftest) ou se a copia falhou (tenta de novo apos 60 quadros), volta a leitura + upload.
    if (severalViews() && active3dViews < 0) return "several views and no on-screen view count";
    if (severalViews() && viewCopyFailed_ && prof.frameIndex < viewCopyRetryFrame_) return "GPU copy of the view failed (retrying)";
    if (skyActive() && !skyOnGpu_[vi]) return "skybox images are drawn by the CPU";
    if (devFlags().dump) return "dump flag";
    return nullptr;
  }
  bool canZeroCopyView(int vi) const { return zeroCopyBlocker(vi) == nullptr; }
  std::uint64_t viewCopyRetryFrame_ = 0;
  const char* zcWhyLogged_[2] = {nullptr, nullptr};   // ultimo motivo logado por vista (evita repetir a cada quadro)
  SDL_Window* mainWindow = nullptr;
  bool windowHadD3d12 = false;            // a janela principal ja recebeu uma swapchain D3D12 (ver applyApi)
  std::function<bool(UiPhase)> uiHook;
  SDL_GLContext glCtx = nullptr; // so Linux/OpenGL: contexto criado pelo SDL, ativado apenas durante o desenho da GPU
  // Serie do conteudo devolvido pelo ultimo renderView: muda a cada quadro novo e se repete quando a leitura assincrona devolveu
  // os mesmos pixels. Uma serie (e nao um "novo: sim/nao") porque duas texturas podem dividir o mesmo slot de leitura.
  std::uint64_t viewSerial = 0, viewSerialNext_ = 0, gpuPixSerial_[2] = {0, 0};
  bool viewStale_ = false;                      // renderScene devolveu pixels ja processados pelo ceu/pos da CPU
  int viewStaleRetries_ = 0;
  std::uint32_t viewUploadsSkipped = 0;        // envios evitados (perf.bench)
  std::vector<tool::u8> gpuPixels[2];          // ultimo quadro lido da GPU, por vista (0 = Scene, 1 = Game)
  int gpuPixW[2] = {0, 0}, gpuPixH[2] = {0, 0};
  bool skyOnGpu_[2] = {false, false};          // o skybox desta vista foi desenhado na GPU neste quadro (sem skybox da CPU)
  std::vector<tool::u8> gpuScaled;             // auxiliar da reamostragem do ultimo quadro da GPU durante um resize

  // aparencia/idioma
  ::editor::Theme theme;
  char themeName[48] = "meu-tema";
  std::string themeStatus, langStatus;
  bool themeDirty = false, langDirty = false, settingsDirty = false;

  Editor() {
    lib.onMeshForget = [this](const tool::Mesh* m) { if (apiActive != 0) gpu.forget(*m); };
    lib.onTextureForget = [this](tool::u64 id) { if (apiActive != 0) gpu.forgetTexture(id); };   // textura editada/recarregada: libera a antiga na GPU
  }
  ~Editor() { waitRtBvhAsync(); }

  void waitRtBvhAsync() {
    if (rtBvhFuture_.valid()) rtBvhFuture_.wait();
    rtBvhInFlight_ = false;
    rtBvhInFlightSig_ = 0;
  }

  // ---------------------------------------------------------------- API grafica
  void shutdownGpu() {
    waitRtBvhAsync();
    if (uiHook && uiGpuActive) { uiHook(UiPhase::DetachGpu); uiGpuActive = false; }   // o backend de UI usa o dispositivo: sai antes
    lastGpuViewTex = {};
    for (auto& c : viewCopy_) c = {};   // morrem com o dispositivo
    viewCopyFailed_ = false;
    gpuOutOwner = nullptr;
    if (glCtx && gpuWin) SDL_GL_MakeCurrent(gpuWin, glCtx); // o OpenGL precisa do contexto ativo para liberar recursos
    gpu.setEntityManager(nullptr);
    emFailed_ = false;
    gpuMotionKeyValid_ = false; gpuMotionBuildFailed_ = false;
    gpu.shutdown();  // libera recursos antes do dispositivo
    lpGpuSentSig_ = 0;
    lpEmSentSig_ = 0;
    lpEmSentValid_ = false;
    rt2SentSig_ = 0; rt2EmDirty_ = true;   // dispositivo novo: a BVH de dois niveis e os emissores sobem de novo (a copia na CPU segue valendo)
    rtLastFlat_ = LightPrism::Rt::FlatBvh{};
    rtLastLeafMats_.clear();
    rtLastFlatValid_ = false;
    giReset();
    lightRig.releaseGpu();   // solta os buffers Diligent do LightingSystem antes de destruir o dispositivo (evita vazar VkDevice)
    fsrSupport.release();   // o contexto FFX usa o VkDevice: cai antes do dispositivo
    fxEcsReleaseGpu();      // baixa estado e solta buffers de compute de particulas ECS antes de destruir o dispositivo
    gpuDev.reset();
    if (glCtx) { SDL_GL_DestroyContext(glCtx); glCtx = nullptr; }
    if (gpuWin) { SDL_DestroyWindow(gpuWin); gpuWin = nullptr; }
    apiActive = 0;
    for (int i = 0; i < 2; ++i) {
      gpuPixels[i].clear();
      gpuPixW[i] = gpuPixH[i] = 0;
    }
    sigGpuValid = false;
    gpuBadFrames = 0;
  }
  std::string fallbackReason_;
  void fallbackToCpu(const std::string& reason) {
    if (gpuDev && gpuDev->isLost()) return;   // nao e falha do renderizador: applyPendingApi recria o dispositivo
    gpuBadFrames = 0;
    if (uiGpuActive) {
      // Com UI no Diligent ativa, evita destruir uiGpu no meio da gravacao do quadro; aplica no inicio do proximo quadro.
      fallbackReason_ = reason;
      apiRequested = 0;
      apiPending = 0;
      apiPendingFrames = 1;
      apiStatus = reason;
      return;
    }
    applyApi(0);
    apiStatus = reason;
  }
  void beginRenderStatsFrame() {
    probeStepDone_ = false;   // libera um passo de captura de sonda neste quadro
    renderFrameStats.beginFrame();
    if (gpuDev) gpuDev->beginFrame();
  }
  void endRenderStatsFrame() {
    if (gpuDev) gpuDev->endFrame();
  }
  static const char* apiName(int c) {
    return c == 0 ? "Software (CPU)" : c == 1 ? "Vulkan" : c == 2 ? "OpenGL" : c == 3 ? "Direct3D 12" : "Direct3D 11";
  }
  // Pedido de troca: responde na hora (o radio ja mostra a escolha) e deixa a troca pesada para o inicio do proximo
  // quadro, depois que a interface desenhou o aviso. Pedidos seguidos valem so o ultimo.
  void requestApi(int choice) {
    apiRequested = choice;
    if (choice == apiChoice && apiPending < 0) return;   // ja e essa a API: nada a fazer
    apiPending = choice;
    apiPendingFrames = 0;
    apiStatus = std::string("Switching to ") + apiName(choice) + "...";
  }
  // Dispositivo perdido: joga fora tudo que vive nele e cria outro (applyApi). Devolve true se havia perda.
  std::chrono::steady_clock::time_point lastDeviceLoss_{};
  bool recoverLostDevice() {
    if (!gpuDev || !gpuDev->isLost()) return false;
    const auto now = std::chrono::steady_clock::now();
    const double since = lastDeviceLoss_.time_since_epoch().count() == 0 ? -1.0 : std::chrono::duration<double>(now - lastDeviceLoss_).count();
    lastDeviceLoss_ = now;
    const int requested = fallbackReason_.empty() ? apiPending : -1;   // fallbackReason_ preenchido = troca automatica, nao do usuario
    const int target = editor::apiAfterDeviceLoss(apiActive, requested, since);
    apiPending = -1; apiPendingFrames = 0;
    if (target == 0 && requested != 0) fallbackReason_ = "Software (CPU) - the graphics driver reset twice in a row (see Console)";
    tool::logWarn(std::string("Graphics device lost: recreating on ") + apiName(target));
    applyApi(target);
    return true;
  }
  // Chamado no comeco de cada quadro: aplica a troca pendente depois de um quadro com o aviso.
  void applyPendingApi() {
    if (recoverLostDevice()) return;
    if (apiPending < 0) return;
    if (apiPendingFrames++ < 1) return;
    const int c = apiPending;
    apiPending = -1;
    apiPendingFrames = 0;
    applyApi(c);
  }
  // Troca a API grafica em execucao; se falhar, volta para o renderizador em CPU e mostra o motivo.
  void applyApi(int choice) {
    // Diagnostico: se a troca travar, a ultima linha do console mostra ate onde chegou.
    tool::logInfo(std::string("Graphics API: switching to ") + apiName(choice) + "...");
    shutdownGpu();
    apiRequested = choice;
    apiChoice = choice;
    if (choice == 0) {
      apiStatus = fallbackReason_.empty() ? "Software (CPU)" : std::move(fallbackReason_);
      fallbackReason_.clear();
      if (!renderScaleSet) renderScale = 0.5f;
      if (uiHook && uiGpuWanted) uiHook(UiPhase::UseSdl);   // a janela volta ao SDL_Renderer (o modo CPU nao tem dispositivo)
      return;
    }
    fallbackReason_.clear();
#ifdef TOOL_EDITOR_GPU
    // UI no Diligent (so Windows por enquanto): o dispositivo nasce na janela principal, sem a janela oculta.
#if defined(_WIN32)
    // Limitacao medida (AMD): depois de uma swapchain D3D12 na janela principal, o Vulkan nao consegue criar a dele nela
    // (ERROR_FORMAT_NOT_SUPPORTED, nem passando por um SDL_Renderer). Nesse caso a UI fica no SDL ate a proxima troca
    // (D3D12 -> OpenGL -> Vulkan funciona); o Vulkan roda sem swapchain, como antes da etapa 3.
    const bool vulkanBlocked = choice == 1 && windowHadD3d12;
    const bool uiOnDevice = uiGpuWanted && uiHook && mainWindow != nullptr && !vulkanBlocked;
    if (uiGpuWanted && uiHook && vulkanBlocked) {
      tool::logWarn("UI on the GPU: Vulkan cannot present on a window that used Direct3D 12 in this session; the editor UI stays on SDL for Vulkan (switch to OpenGL first, or restart)");
      uiHook(UiPhase::UseSdl);   // a janela volta ao SDL_Renderer (o dispositivo Vulkan nasce sem swapchain)
    }
#else
    const bool uiOnDevice = false;
#endif
    // Falha do dispositivo: a janela precisa de um SDL_Renderer de novo (no modo UI GPU ela foi entregue ao Diligent).
    const auto failToSdl = [&] { if (uiHook && uiGpuWanted) uiHook(UiPhase::UseSdl); };
    tool::rhi::DeviceInfo info; info.width = 640; info.height = 360;
    info.validation = devFlags().gpuValidation; // depuracao: TOOL_GPU_VALIDATION liga as camadas de validacao (mais lento)
    info.backend = choice == 1 ? tool::rhi::Backend::Vulkan
                  : choice == 2 ? tool::rhi::Backend::GLES
                  : choice == 3 ? tool::rhi::Backend::D3D12
                                : tool::rhi::Backend::D3D11;
    if (uiOnDevice) {
      // O SDL_Renderer da janela principal precisa sair antes (uma janela so aceita uma swapchain). A janela tambem NAO pode
      // ter sido preparada para OpenGL pelo SDL: o main nao cria renderer OpenGL no modo UI GPU.
      uiHook(UiPhase::ReleaseWindow);
      if (info.backend == tool::rhi::Backend::D3D12) windowHadD3d12 = true;
      else if (info.backend == tool::rhi::Backend::GLES) windowHadD3d12 = false;   // o OpenGL deixa a janela limpa para o Vulkan (testado)
      int pw = 0, ph = 0;
      SDL_GetWindowSizeInPixels(mainWindow, &pw, &ph);
      info.width = static_cast<tool::u32>(std::max(pw, 1)); info.height = static_cast<tool::u32>(std::max(ph, 1));
      info.srgbSwapchain = false;      // UNORM: a UI mistura em sRGB como o SDL_Renderer
      info.presentToWindow = true;     // a swapchain aparece (o OpenGL tambem troca os buffers)
      info.nativeWindow = SDL_GetPointerProperty(SDL_GetWindowProperties(mainWindow), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
      if (!info.nativeWindow) { apiStatus = "UI on GPU: main window has no native handle"; apiChoice = 0; failToSdl(); return; }
    } else if (info.backend == tool::rhi::Backend::GLES) {
#if defined(_WIN32)
      // Windows: o Diligent cria o contexto OpenGL sozinho a partir do HWND. A janela NAO pode ter sido
      // preparada para OpenGL pelo SDL (o formato de pixel so pode ser definido uma vez por janela).
      gpuWin = SDL_CreateWindow("gpu", 64, 64, SDL_WINDOW_HIDDEN);
#else
      // Linux: o Diligent usa o contexto GL que ESTIVER ativo; por isso o criamos aqui (4.3 core) via SDL.
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
      gpuWin = SDL_CreateWindow("gpu", 64, 64, SDL_WINDOW_HIDDEN | SDL_WINDOW_OPENGL);
      if (gpuWin) { glCtx = SDL_GL_CreateContext(gpuWin); if (!glCtx) std::fprintf(stderr, "SDL_GL_CreateContext: %s\n", SDL_GetError()); }
#endif
      if (!gpuWin) { apiStatus = std::string("OpenGL: could not create the context window: ") + SDL_GetError(); apiChoice = 0; return; }
    }
    if (uiOnDevice) { /* sem janela oculta: usa a principal (HWND acima) */ }
    else
    // D3D12 e D3D11: janela oculta com swapchain. O Present dela custa ~1,2 ms por quadro no D3D12 sem ninguem ver (a cena
    // e lida por textura), mas SEM ela o D3D12 vaza o heap de descritores dinamicos e trava (medido: ~300 quadros com o heap
    // padrao, ~8000 com 64k). Investigacao e o que ja foi descartado: docs/planos/38_PIPELINE_GRAFICA.md (item aberto).
    if (info.backend == tool::rhi::Backend::D3D12 || info.backend == tool::rhi::Backend::D3D11) {
#if defined(_WIN32)
      gpuWin = SDL_CreateWindow("gpu", 64, 64, SDL_WINDOW_HIDDEN);
#endif
    }
    if (gpuWin) {
      const SDL_PropertiesID p = SDL_GetWindowProperties(gpuWin);
#if defined(_WIN32)
      info.nativeWindow = SDL_GetPointerProperty(p, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
#else
      info.nativeWindow = reinterpret_cast<void*>(static_cast<uintptr_t>(SDL_GetNumberProperty(p, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0)));
      info.nativeDisplay = SDL_GetPointerProperty(p, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
#endif
    }
    std::string err;
    info.gpuTimers = devFlags().gpuTimers; // tempo de GPU por passe (docs/planos/33_TEMPO_GPU.md)
    const auto tDev0 = std::chrono::steady_clock::now();
    auto devMs = [&] { return std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tDev0).count())); };
    gpuDev = tool::rhi::createDiligentDevice(info, &err);
    tool::logInfo("Startup: dispositivo grafico criado em " + devMs() + " ms");
    gpu.setRtGiDirectLight(!devFlags().rtGiDirectOff);
    gpu.setLazyRt(true);   // pipelines de RT (DXC SM 6.5) so quando um efeito de RT ligar (Q-023)
    if (!gpuDev || !gpu.init(*gpuDev, tool::rhi::createLightPrismDevice(*gpuDev), "assets/shaders", 640, 360)) {
      apiStatus = "FAILED (" + (err.empty() ? std::string("shaders/pipeline") : err) + "): using CPU";
      tool::logError("Graphics API " + std::string(apiName(choice)) + " failed: " + apiStatus);
      shutdownGpu(); apiChoice = 0; failToSdl(); return;
    }
    tool::logInfo("Startup: renderizador (shaders/pipelines) pronto em " + devMs() + " ms (acumulado)");
    if (uiOnDevice) {
      // Backend de UI sobre o dispositivo novo (shaders, pipelines, atlas). Falhou: volta para a CPU com a UI no SDL.
      if (!uiHook(UiPhase::GpuReady)) {
        apiStatus = "FAILED (UI renderer on the GPU device): using CPU";
        tool::logError("Graphics API " + std::string(apiName(choice)) + " failed: " + apiStatus);
        shutdownGpu(); apiChoice = 0; failToSdl(); return;
      }
      uiGpuActive = true;
    }
    if (glCtx) SDL_GL_MakeCurrent(gpuWin, nullptr); // solta o contexto: ele so e usado dentro de renderView
    gpuDev->saveShaderCache();   // pipelines novos (1a execucao ou shader mudado) vao para o disco: a proxima abertura sai do cache
    tool::logInfo("Startup: UI e cache de shaders em " + devMs() + " ms (acumulado)");
    probeFsr4();   // consulta real de suporte ao FSR 4 (so Vulkan); o toggle de Settings le o resultado
    apiActive = choice; if (!renderScaleSet) renderScale = 1.f;
    apiStatus = std::string(tool::rhi::toString(gpuDev->backend())) + " - " + gpuDev->deviceName();
    tool::logInfo("Graphics API ready: " + apiStatus);
    tool::logInfo("Startup: FSR4 e estado final em " + devMs() + " ms (acumulado)");
    lib.clear(); // as malhas importadas sobem para a GPU de novo (os ponteiros mudam)
#else
    apiStatus = "This build has no GPU backends (use the editor-gpu preset)"; apiChoice = 0;
#endif
  }

  // ---------------------------------------------------------------- objetos
  tool::Entity make(const char* name, bool withTransform = true) {
    tool::World& w = scene.world();
    tool::Entity e = w.create();
    Name n; std::snprintf(n.text, sizeof n.text, "%s", name); w.add<Name>(e, n);
    w.add<RenderLayerComp>(e, RenderLayerComp{kDefaultRenderLayerId});
    if (withTransform) w.add<Transform>(e);
    return e;   // sem script: o script ToolObject so existe quando o usuario clica em "Add Script"
  }
  // Camada de renderizacao do objeto (0 = Default se nao existir ou se a camada foi apagada).
  std::uint32_t entityRenderLayer(tool::Entity e) const {
    const auto& cw = std::as_const(scene.world());
    if (!cw.alive(e)) return kDefaultRenderLayerId;
    const RenderLayerComp* rl = cw.get<RenderLayerComp>(e);
    const std::uint32_t id = rl ? rl->layerId : kDefaultRenderLayerId;
    return projSettings.renderLayers.findById(id) ? id : kDefaultRenderLayerId;
  }
  std::uint32_t subtreeVisitStamp_ = 0;
  std::vector<std::uint32_t> subtreeVisited_;
  // Coleta subarvore em ordem topologica em O(K) quando wmFirstChild_/wmNextSib_ estao sincronizados (ou 1 passada O(N_parent + K) caso contrario),
  // com guarda de visitados O(1) contra qualquer ciclo corrompido em Parent.
  void collectSubtree(tool::Entity root, std::vector<tool::Entity>& order, std::vector<int>* parentIdx = nullptr, bool skipEm = false) {
    order.clear();
    if (parentIdx) parentIdx->clear();
    const tool::World& cw = scene.world();
    if (!cw.alive(root)) return;
    constexpr std::uint32_t kNone = ~0u;
    const bool canUseWmIndex = wmIncValid_ && cw.epochOf<Parent>() == worldParEpoch_ && cw.structuralEpoch() == worldStructEpoch_;
    std::vector<std::uint32_t> tmpFirst, tmpNext;
    const std::uint32_t* firstChild = nullptr;
    const std::uint32_t* nextSib = nullptr;
    std::size_t firstCap = 0;
    if (canUseWmIndex) {
      firstChild = wmFirstChild_.data();
      nextSib = wmNextSib_.data();
      firstCap = wmFirstChild_.size();
    } else {
      const auto pv = cw.denseView<Parent>();
      std::uint32_t maxIdx = root.index;
      for (std::size_t p = 0; p < pv.n; ++p) maxIdx = std::max(maxIdx, std::max(pv.idx[p], pv.data[p].e.index));
      firstCap = static_cast<std::size_t>(maxIdx) + 1u;
      tmpFirst.assign(firstCap, kNone);
      tmpNext.assign(firstCap, kNone);
      for (std::size_t p = pv.n; p-- > 0;) {
        const std::uint32_t ci = pv.idx[p];
        const tool::Entity pe = pv.data[p].e;
        if (!cw.aliveIndex(ci) || !cw.alive(pe) || ci == pe.index) continue;
        tmpNext[ci] = tmpFirst[pe.index];
        tmpFirst[pe.index] = ci;
      }
      firstChild = tmpFirst.data();
      nextSib = tmpNext.data();
    }
    if (++subtreeVisitStamp_ == 0) { std::fill(subtreeVisited_.begin(), subtreeVisited_.end(), 0u); subtreeVisitStamp_ = 1; }
    auto markVisited = [&](std::uint32_t idx) -> bool {
      if (idx >= subtreeVisited_.size()) subtreeVisited_.resize(static_cast<std::size_t>(idx) + 64u, 0u);
      if (subtreeVisited_[idx] == subtreeVisitStamp_) return false;
      subtreeVisited_[idx] = subtreeVisitStamp_;
      return true;
    };
    markVisited(root.index);
    order.push_back(root);
    if (parentIdx) parentIdx->push_back(-1);
    for (std::size_t head = 0; head < order.size(); ++head) {
      const tool::Entity cur = order[head];
      if (cur.index >= firstCap) continue;
      for (std::uint32_t ci = firstChild[cur.index]; ci != kNone; ci = nextSib[ci]) {
        if (!cw.aliveIndex(ci)) continue;
        const tool::Entity ch{ci, cw.generationAt(ci)};
        const Parent* par = cw.getByIndex<Parent>(ci);
        if (!par || par->e != cur) continue;
        if (skipEm && cw.hasByIndex<EntityManagerTag>(ci)) continue;
        if (!markVisited(ci)) continue;
        order.push_back(ch);
        if (parentIdx) parentIdx->push_back(static_cast<int>(head));
      }
    }
  }
  // Define a RenderLayer do objeto e propaga para TODOS os descendentes (filhos) em O(K); mudar um filho NAO altera o pai.
  void setEntityRenderLayer(tool::Entity e, std::uint32_t layerId) {
    tool::World& w = scene.world();
    if (!w.alive(e)) return;
    if (!projSettings.renderLayers.findById(layerId)) layerId = kDefaultRenderLayerId;
    std::vector<tool::Entity> sub;
    collectSubtree(e, sub);
    for (tool::Entity t : sub) {
      if (auto* rl = w.get<RenderLayerComp>(t)) rl->layerId = layerId;
      else w.add<RenderLayerComp>(t, RenderLayerComp{layerId});
    }
  }
  // Apos apagar uma camada (ou todas), realoca objetos que apontavam para camada inexistente de volta para Default (0).
  void sanitizeDeletedRenderLayers() {
    tool::World& w = scene.world();
    w.each<RenderLayerComp>([&](tool::Entity, RenderLayerComp& rl) {
      if (!projSettings.renderLayers.findById(rl.layerId)) rl.layerId = kDefaultRenderLayerId;
    });
  }
  // Script ToolObject: opcional. Criado sob demanda (botao "Add Script") como arquivo em Assets/Scripts.
  void attachScript(tool::Entity e) {
    tool::World& w = scene.world();
    const std::string rel = createScriptFile(project, w.get<Name>(e)->text);
    if (rel.empty()) { tool::logWarn("Could not create the script file for a new object."); return; }
    ScriptComp sc; ser::copyStr(sc.path, sizeof sc.path, rel); w.add<ScriptComp>(e, sc);
  }
  // Ao duplicar, o clone recebe uma COPIA do script (editar um nao altera o outro).
  void cloneScript(tool::Entity c) {
    tool::World& w = scene.world();
    auto* sc = w.get<ScriptComp>(c);
    if (!sc) return;   // o clone so ganha script se o original tiver
    std::string text; const bool had = readScript(project, sc->path, text);
    const std::string rel = createScriptFile(project, w.get<Name>(c)->text);
    sc->path[0] = 0;
    if (rel.empty()) return;
    if (had) writeScript(project, rel, text);
    ser::copyStr(sc->path, sizeof sc->path, rel);
  }
  // Ao apagar um objeto, o script some junto SE ainda for o texto inicial (nunca apagamos codigo que o usuario escreveu)
  // e se nenhum outro objeto usa o mesmo arquivo.
  void releaseScript(tool::Entity e) {
    tool::World& w = scene.world();
    auto* sc = w.get<ScriptComp>(e); auto* n = w.get<Name>(e);
    if (!sc || !n || !sc->path[0]) return;
    bool shared = false;
    w.each<ScriptComp>([&](tool::Entity o, ScriptComp& other) { if (o != e && std::strcmp(other.path, sc->path) == 0) shared = true; });
    std::string text;
    if (!shared && readScript(project, sc->path, text) && text == scriptTemplate(n->text)) { std::error_code ec; fs::remove(project.resolve(sc->path), ec); }
  }
  tool::Entity makeMesh(const char* name, int shape, float x, float y, float z) {
    tool::Entity e = make(name);
    scene.world().get<Transform>(e)->pos[0] = x; scene.world().get<Transform>(e)->pos[1] = y; scene.world().get<Transform>(e)->pos[2] = z;
    MeshRenderer m; m.shape = shape; scene.world().add<MeshRenderer>(e, m);
    return e;
  }
  // Objeto Sprite (plano 43, escopo 6): objeto com SpriteRenderer e o MeshRenderer derivado que o desenha.
  tool::Entity makeSprite(const char* name, float x, float y, float z) {
    tool::Entity e = make(name);
    auto* t = scene.world().get<Transform>(e); t->pos[0] = x; t->pos[1] = y; t->pos[2] = z;
    scene.world().add<SpriteRenderer>(e, SpriteRenderer{});
    syncSpriteMesh(scene.world(), e);
    return e;
  }
  tool::Entity makeCamera(bool principal) {
    tool::Entity e = make(principal ? "Main Camera" : "Camera");
    auto* t = scene.world().get<Transform>(e); t->pos[1] = 2.5f; t->pos[2] = 7.f; t->rot[0] = -15.f;
    scene.world().add<CameraComp>(e);
    if (principal) { scene.world().addTag(e, scene.tag("Principal")); scene.world().get<CameraComp>(e)->soundEar = true; }
    // Toda camera (3D ou 2D) nasce com um filho "Audio Listener" na mesma posicao: o ouvido de audio acompanha a camera.
    tool::Entity ear = make("Audio Listener");
    scene.world().add<Parent>(ear, Parent{e});
    return e;
  }
  // Camera 2D: camera ortografica de jogo (CameraComp::ortho2D). O render da vista dela pula iluminacao 3D
  // (sombra, SSAO, bloom) mesmo com a cena em 3D; sprites, particulas e SpriteUI continuam.
  tool::Entity makeCamera2D() {
    tool::Entity e = makeCamera(false);
    scene.world().get<CameraComp>(e)->ortho2D = true;
    if (auto* n = scene.world().get<Name>(e)) std::snprintf(n->text, sizeof n->text, "%s", "Camera 2D");
    return e;
  }
  tool::Entity makeCanvas() { tool::Entity e = make("Canvas"); scene.world().add<CanvasComp>(e, FullCanvas()); return e; }
  tool::Entity makeGlobalLight() { tool::Entity e = make("Global Light"); scene.world().get<Transform>(e)->pos[1] = 6.f; scene.world().add<GlobalLight>(e); return e; }
  tool::Entity makePointLight() {
    tool::Entity e = make("Point Light"); scene.world().get<Transform>(e)->pos[1] = 2.5f;
    tool::Light l; l.type = tool::LightType::Point; l.range = 12.f; l.intensity = 18.f; l.color = {1.f, 0.7f, 0.4f}; l.castShadow = true; scene.world().add<LightComp>(e, LightComp{l});
    return e;
  }
  tool::Entity makeAudio(const std::string& clipRel) {
    tool::Entity e = make("Audio Source");
    AudioSource a; ser::copyStr(a.clip, sizeof a.clip, clipRel); scene.world().add<AudioSource>(e, a);
    if (!clipRel.empty()) ser::copyStr(scene.world().get<Name>(e)->text, sizeof(Name::text), fs::path(clipRel).stem().string());
    return e;
  }
  // Modelo importado: um objeto "pai" e um objeto por no do arquivo, ligados por Parent (editor_hier.hpp).
  tool::Entity makeModel(const std::string& rel);
  void assignAsset(const std::string& rel) { if (std::find(sceneInfo.assets.begin(), sceneInfo.assets.end(), rel) == sceneInfo.assets.end()) sceneInfo.assets.push_back(rel); }
  // --- Entity Manager (M8): objeto unico por cena, sem apagar nem duplicar; script em <projeto>/Scripts ---
  bool isEntityManager(tool::Entity e) { return scene.world().alive(e) && scene.world().has<EntityManagerTag>(e); }
  tool::Entity entityManager() {
    tool::Entity found{};
    scene.world().each<EntityManagerTag>([&](tool::Entity e, EntityManagerTag&) { if (!scene.world().alive(found)) found = e; });
    return found;
  }
  // Garante UM Entity Manager na cena (cria se faltar; marcas repetidas viram objetos comuns) ligado ao EntityManagerScript.
  tool::Entity ensureEntityManager() {
    tool::World& w = scene.world();
    tool::Entity em = entityManager();
    if (!w.alive(em)) {
      em = make("Entity Manager");
      w.add<EntityManagerTag>(em, EntityManagerTag{});
    }
    std::vector<tool::Entity> extra;   // copias da marca (cena editada a mao): so o primeiro vale
    w.each<EntityManagerTag>([&](tool::Entity e, EntityManagerTag&) { if (e != em) extra.push_back(e); });
    for (tool::Entity e : extra) w.remove<EntityManagerTag>(e);
    // O Entity Manager roda 100% em C++ nativo: remove ScriptComp .js legado de cenas antigas salvas.
    if (const ScriptComp* sc = w.get<ScriptComp>(em)) {
      const std::string sp(sc->path);
      if (sp.size() >= 3 && sp.compare(sp.size() - 3, 3, ".js") == 0) w.remove<ScriptComp>(em);
    }
    (void)ensureEntityManagerScript(project);
    return em;
  }
  // [visible] (M9): relÃª o script do objeto e atualiza as variaveis do Inspector (so reanalisa se o arquivo mudou).
  // Devolve o componente (nullptr se o objeto nao tem script ou o script nao declara variaveis).
  ScriptVars* refreshScriptVars(tool::Entity e) {
    tool::World& w = scene.world();
    const ScriptComp* sc = w.get<ScriptComp>(e);
    if (!sc || !sc->path[0]) return w.get<ScriptVars>(e);
    const std::string path = sc->path;
    const std::uint64_t key = (static_cast<std::uint64_t>(e.generation) << 32) | e.index;
    ScriptVarsStamp& st = scriptVarsStamp_[key];
    // Q-210b: o stat do arquivo (last_write_time) era por quadro; agora so a cada 0,5 s por objeto. Script novo ou
    // trocado confere na hora (st nao vale ainda).
    const double nowSec = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (st.path == path && st.valid && !scriptStatGate_.due(key, nowSec, 0.5)) return w.get<ScriptVars>(e);
    std::error_code ec;
    const fs::path p = project.resolve(sc->path);
    const auto mt = p.empty() ? fs::file_time_type{} : fs::last_write_time(p, ec);
    if (st.path == path && st.valid && st.time == mt && !ec) return w.get<ScriptVars>(e);
    std::string text;
    if (!readScript(project, path, text)) return w.get<ScriptVars>(e);
    st.path = path; st.time = mt; st.valid = !ec;
    const std::vector<VisibleDecl> decls = parseVisibleVars(text);
    ScriptVars* sv = w.get<ScriptVars>(e);
    if (decls.empty()) { if (sv) w.remove<ScriptVars>(e); return nullptr; }
    if (!sv) { w.add<ScriptVars>(e, ScriptVars{}); sv = w.get<ScriptVars>(e); }
    syncScriptVars(*sv, decls);
    return sv;
  }
  struct ScriptVarsStamp { std::string path; fs::file_time_type time{}; bool valid = false; };
  inspector_cache::IntervalGate scriptStatGate_;   // Q-210b: intervalo do stat de script
  std::unordered_map<std::uint64_t, ScriptVarsStamp> scriptVarsStamp_;   // ultima leitura do script por objeto

  // Prototype Binario (DOD): clona componentes diretamente em memoria (zero JSON serialize/parse).
  static tool::Entity cloneEntityBinary(tool::World& w, tool::Entity src) {
    tool::Entity dst = w.create();
    auto copy = [&](auto tag) {
      using T = decltype(tag);
      if (const T* p = std::as_const(w).get<T>(src)) w.add<T>(dst, *p);
    };
    copy(Name{}); copy(Transform{}); copy(MeshRenderer{}); copy(PartOverrides{}); copy(MeshImportFix{}); copy(MeshSlotsComp{});
    copy(LightComp{}); copy(GlobalLight{}); copy(CameraComp{}); copy(RenderLayerComp{});
    copy(PhysicsComp{}); copy(SolidBodyComp{}); copy(RigidBody2DComp{}); copy(ToolsComp{}); copy(ScriptComp{});
    copy(AnimatorComp{}); copy(RigComp{}); copy(AudioSource{}); copy(Inactive{}); copy(Locked{}); copy(ScriptVars{});
    copy(VoxelChunk{}); copy(CanvasComp{}); copy(ParticleFxComp{});
    if (auto* a = w.get<AudioSource>(dst)) a->voice = {};   // zera voz ativa de runtime
    return dst;
  }

  // Make Script Unique (Copy-on-Write): separa o script compartilhado criando copia propria em disco sob demanda.
  void makeScriptUnique(tool::Entity e) { cloneScript(e); }

  // shareScript = true (Flyweight / Copy-on-Write): compartilha o mesmo .tool.cpp sem duplicar arquivo em disco.
  tool::Entity duplicate(tool::Entity e, bool shareScript = false) {
    if (isEntityManager(e)) { statusLine = "The Entity Manager cannot be duplicated."; return e; }   // um por cena
    tool::World& w = scene.world();
    if (!w.alive(e)) return {};
    std::vector<tool::Entity> order;
    std::vector<int> parentIdx;
    collectSubtree(e, order, &parentIdx, true);
    const tool::Entity par = parentOf(e);
    std::vector<tool::Entity> clones(order.size());
    for (std::size_t i = 0; i < order.size(); ++i) clones[i] = cloneEntityBinary(w, order[i]);
    tool::Entity c = clones[0];
    if (!shareScript) cloneScript(c);
    if (auto* t = w.get<Transform>(c)) t->pos[0] += 0.5f;
    if (w.alive(par)) setParent(c, par, false);
    for (std::size_t i = 1; i < clones.size(); ++i) setParent(clones[i], clones[static_cast<std::size_t>(parentIdx[i])], false);
    return c;
  }
  void destroy(tool::Entity e);                     // apaga o objeto e todos os seus filhos (editor_hier.hpp)
  // --- hierarquia pai/filho (editor_hier.hpp) ---
  tool::Entity parentOf(tool::Entity e);            // pai valido ou {}
  tool::Mat4 worldMatWalk(tool::Entity e);          // matriz de mundo sem cache (sobe a cadeia de pais)
  tool::Mat4 worldMat(tool::Entity e);              // matriz de mundo (compoe os pais; sem pai = a propria)
  tool::Mat4 drawMat(tool::Entity e);               // matriz de desenho da malha: worldMat(e) * ajuste de pivo/eixos (MeshImportFix)
  tool::Vec3 worldPos(tool::Entity e);
  bool findNamed(const std::string& name, tool::Entity& out);  // primeiro objeto com esse nome (Name)
  tool::Vec3 lightDir(tool::Entity le, const LightComp& lc);   // direcao efetiva: sincronizada com o Transform ou a propria
  bool isDescendant(tool::Entity e, tool::Entity anc);
  void setHiddenTree(tool::Entity e, bool hide);   // liga/desliga Inactive em e e em todos os descendentes
  bool setParent(tool::Entity child, tool::Entity parent, bool keepWorld = true); // parent invalido = solta (raiz)
  void bakeWorld(tool::Entity e);                   // grava o transform de mundo no local e solta do pai
  tool::Camera cameraFor(tool::Entity e);           // camera do renderizador a partir do objeto (considera os pais)

  // Cena nova padrao: chao, sol, camera Principal e um cubo.
  // Conteudo inicial de uma cena 2D: camera ortografica no plano XY e a UI de exemplo. Sem chao 3D, sem luz global,
  // sem skybox e sem particulas 3D (essas partes so pesam numa cena 3D).
  void createDefaultContent2D() {
    makeCamera(true);   // camera Principal (criada antes do perfil, que a deixa ortografica)
    applyScene2DProfile();
    // Exemplo minimo: um chao escuro (corpo rigido 2D estatico, massa 0) e um jogador quadrado (dinamico) que cai sobre ele.
    // Serve de ponto de partida: Play mostra a queda; o usuario troca ou apaga os dois.
    for (const auto& sp : defaults2d::initialSprites()) {
      const tool::Entity e = makeSprite(sp.name.c_str(), sp.x, sp.y, 0.f);
      scene.world().get<Transform>(e)->scale[0] = sp.sx;
      scene.world().get<Transform>(e)->scale[1] = sp.sy;
      if (auto* sr = scene.world().get<SpriteRenderer>(e)) { for (int i = 0; i < 4; ++i) sr->color[i] = sp.color[i]; syncSpriteMesh(scene.world(), e); }
      if (sp.name == "Floor") { RigidBody2DComp gb; gb.mass = 0.f; scene.world().add<RigidBody2DComp>(e, gb); }
      if (sp.name == "Player") { RigidBody2DComp pb; pb.mass = 1.f; scene.world().add<RigidBody2DComp>(e, pb); }
    }
    selected = {};
    ensureEntityManager();
  }
  // Perfil de cena 2D: liga a vista 2D do editor e desliga os recursos 3D pesados (sombra, SSAO, oclusao, bloom, nevoa, skybox).
  // Cameras viram ortograficas. Valores ficam em sceneInfo (gravados no salvar), como o perfil 2D do projeto.
  void applyScene2DProfile() {
    sceneView2D = true;
    sceneInfo.render.lighting.shadows = false;
    sceneInfo.render.lighting.ssao = false;
    sceneInfo.render.occlusionCull = false;
    sceneInfo.render.occlusionMode = "off";
    sceneInfo.render.lighting.bloom = false;
    sceneInfo.render.aerialFog.enabled = false;
    sceneInfo.sky.enabled = false;
    scene.world().each<CameraComp>([](tool::Entity, CameraComp& c) { c.ortho2D = true; });
  }
  // Troca o tipo da cena aberta (botao 2D/3D da barra). Ao ligar 2D aplica o perfil leve; ao desligar so volta a vista 3D.
  void setSceneType2D(bool on) {
    sceneInfo.twoD = on;
    if (on) applyScene2DProfile();
    else sceneView2D = false;
    statusLine = on ? "Scene type: 2D (saved with the scene)" : "Scene type: 3D (saved with the scene)";
  }
  void createDefaultContent() {
    if (sceneInfo.twoD) { createDefaultContent2D(); return; }   // cena 2D: so camera ortografica e UI (ver createDefaultContent2D)
    sceneInfo.sky.enabled = true;   // cena nova: skybox de montanhas e mar (cenas antigas continuam como estavam)
    tool::Entity g = makeMesh("Ground", 2, 0, 0, 0);
    scene.world().get<Transform>(g)->scale[0] = scene.world().get<Transform>(g)->scale[2] = 14.f;
    { PhysicsComp pc; pc.body = 0; scene.world().add<PhysicsComp>(g, pc); } // o chao e estatico
    auto* gm = scene.world().get<MeshRenderer>(g); gm->color[0] = gm->color[1] = gm->color[2] = 0.55f;
    makeGlobalLight();
    makeCamera(true);
    { tool::Entity cubeE = makeMesh("Cube", 0, 0, 0.5f, 0); scene.world().add<PhysicsComp>(cubeE, PhysicsComp{}); } // cai e colide ao apertar Play
    { tool::Entity fx = make("Particles"); scene.world().get<Transform>(fx)->pos[0] = 3.f; scene.world().get<Transform>(fx)->pos[1] = 0.2f;
      ParticleFxComp& pf = scene.world().add<ParticleFxComp>(fx);   // exemplo: fogo (preset embutido; o arquivo Effects/fire.json nasce ao aplicar o preset no Inspector)
      if (auto fire = tool::particles::effectFromText(tool::particles::kPresetFire)) pf.fx = std::move(*fire);
      ser::copyStr(pf.file, sizeof pf.file, "Effects/fire.json"); }
    { tool::Entity ui = make("UI"); CanvasComp u = FullCanvas(); // exemplo de UI: texto com variavel, barra e botao (canvas sobre a camera Principal)
      UiElem& t = u.items[u.count++]; ser::copyStr(t.text, sizeof t.text, "Score: {score}"); t.x = 0.03f; t.y = 0.03f; t.fontScale = 1.4f;
      UiElem& b = u.items[u.count++]; b.kind = 3; b.x = 0.03f; b.y = 0.1f; b.w = 0.25f; b.h = 0.03f; ser::copyStr(b.action, sizeof b.action, "score"); b.maxValue = 10.f; b.color[0] = 0.9f; b.color[1] = 0.2f; b.color[2] = 0.2f;
      UiElem& k = u.items[u.count++]; k.kind = 2; k.x = 0.03f; k.y = 0.16f; k.w = 0.16f; k.h = 0.06f; ser::copyStr(k.text, sizeof k.text, "Add score"); ser::copyStr(k.action, sizeof k.action, "add_score"); k.color[0] = 0.9f; k.color[1] = 0.8f; k.color[2] = 0.3f;
      stampNew(t, u); stampNew(b, u); stampNew(k, u);   // ids unicos e ordem Z (texto embaixo, botao em cima)
      scene.world().add<CanvasComp>(ui, u); }
    ensureEntityManager();   // M8: toda cena nova nasce com o Entity Manager (e o EntityManagerScript.js do projeto)
    selected = {};
  }

  // ---------------------------------------------------------------- cenas
  void refreshScenes() { sceneList = project.listScenes(); }
  bool saveScene() {
    meshPolyFlush(*this);   // edicao de malha so em memoria vai para o arquivo antes de salvar a cena
    ensureSceneCode(); openSceneNarrative();
    if (!sceneInfo.narrative.empty() && narrative.path() == project.resolve(sceneInfo.narrative).string()) narrative.save();
    const bool ok = saveSceneFile(project, scene, sceneInfo);
    statusLine = ok ? "Scene saved: " + sceneInfo.name : "Failed to save scene";
    if (ok) tool::logInfo(statusLine); else tool::logError(statusLine);
    refreshScenes();
    return ok;
  }
  std::function<void(const std::string&)> loadProgress;   // abertura: avisa cada asset pesado (main.cpp bombeia eventos e mostra a etapa)
  void preloadSceneAssets() {
    for (auto& a : sceneInfo.assets) {
      const auto k = tool::assets::isModelExtension(a) ? 1 : tool::isAudioExtension(fs::path(a).extension().string()) ? 2 : 0;
      if (k == 1 && sceneInfo.twoD) continue;   // cena 2D: malhas 3D (pesadas) nao sao carregadas ao abrir
      if (loadProgress && k != 0) loadProgress("loading " + a);
      if (k == 1) lib.model(a); else if (k == 2) lib.sound(a);
    }
  }
  bool openScene(const std::string& name, bool saveCurrent = true) {
    boundsCache_.clear();   // malhas da cena anterior nao valem mais (o cache e por endereco)
    if (playing) stopPlay();
    if (saveCurrent && !sceneInfo.name.empty() && sceneInfo.name != name) saveScene();  // troca de cena = salva a atual (nao ha "sem salvar")
    SceneFile info; std::string err;
    if (!loadSceneFile(project, scene, name, info, &err)) { statusLine = err; tool::logError(err); return false; }
    // Config da cena (render + fisica): o arquivo escolhido na janela Scenes, ou o padrao do jogo (Configs/default.json).
    // Aplica antes de a cena ser montada. Arquivo inexistente = a cena segue com os proprios valores; erro = aviso e segue.
    {
      const std::string presetFile = config_preset::resolveForScene(project.root.string(), info.presetPath);
      std::error_code pec;
      if (fs::is_regular_file(presetFile, pec)) {
        std::string perr;
        if (!config_preset::load(presetFile, info, perr)) tool::logWarn("Scene config ignored: " + perr);
      }
    }
    motionTeleport();
    sceneInfo = info; selected = {}; clearProbeBakes();
    scriptVarsStamp_.clear();
    ensureEntityManager();   // cena antiga (sem Entity Manager) ganha um ao abrir
    const auto tPre = std::chrono::steady_clock::now();
    preloadSceneAssets();
    const auto tPost = std::chrono::steady_clock::now();
    ensureSceneCode(); openSceneNarrative();
    undoReset();
    tool::logInfo("Startup: assets da cena " + std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(tPost - tPre).count())) + " ms, resto da abertura da cena " + std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tPost).count())) + " ms");
    statusLine = "Scene opened: " + name; tool::logInfo(statusLine);
    ++sceneLoads;
    emReset();   // as entidades da cena antiga sumiram: o Entity Manager recomeca
    return true;
  }
  // Define a config personalizada de uma cena (janela Scenes, engrenagem). `path` vazio = padrao do jogo.
  // Cena aberta: grava em sceneInfo e salva a cena (nao ha flag de "modificada": o save e o jeito de persistir).
  // Outra cena: altera so a chave "presetPath" no arquivo dela, sem abri-la. true se gravou.
  bool setScenePreset(const std::string& name, const std::string& rawPath) {
    // Dentro de <projeto>/Configs grava relativo ao projeto; fora, absoluto (config_preset::toStored).
    const std::string path = config_preset::toStored(project.root.string(), rawPath);
    if (name == sceneInfo.name) { sceneInfo.presetPath = path; return saveScene(); }
    std::string text;
    if (!readTextFile(project.scenePath(name), text)) { statusLine = "cannot read scene '" + name + "'"; return false; }
    auto j = tool::Json::parse(text);
    if (!j || !j->isObject()) { statusLine = "scene file is not valid JSON"; return false; }
    j->set("presetPath", path);
    const bool ok = writeTextFile(project.scenePath(name), j->dump());
    statusLine = ok ? "Scene config set: " + name : "Failed to save scene";
    return ok;
  }
  // Cria uma cena nova. twoD = true cria cena 2D (conteudo leve, camera ortografica); padrao 3D.
  bool newScene(const std::string& name, bool twoD = false) {
    if (!safeName(name)) { statusLine = "Invalid scene name"; return false; }
    if (fs::exists(project.scenePath(name))) { statusLine = "A scene with this name already exists"; return false; }
    if (!sceneInfo.name.empty()) saveScene();
    motionTeleport(); clearScene(scene); scriptVarsStamp_.clear();
    sceneInfo = SceneFile{}; sceneInfo.name = name; sceneInfo.twoD = twoD; clearProbeBakes();
    if (twoD) sceneInfo.background[0] = sceneInfo.background[1] = sceneInfo.background[2] = 1.f;   // cena 2D nova: fundo branco
    createDefaultContent();
    ensureSceneCode(); openSceneNarrative();
    undoReset();
    return saveScene();
  }

  // ---------------------------------------------------------------- cameras
  // --- tags com significado para a engine ("Principal", "player", "enemy") e seus apelidos (Settings > Tags) ---
  // Ids de TODAS as tags que a engine deve tratar como `builtin`: ela mesma + as ligadas a ela. So consulta: nao cria tags.
  std::vector<tool::TagId> tagIdsFor(const std::string& builtin) {
    std::vector<tool::TagId> ids;
    for (auto& n : projSettings.namesFor(builtin)) { const tool::TagId id = scene.tags().find(n); if (id != tool::kInvalidIndex) ids.push_back(id); }
    return ids;
  }
  // O objeto tem a tag pre-definida OU algum apelido ligado a ela? (ex.: hasTagLinked(e, "player") vale para "jogador")
  bool hasTagLinked(tool::Entity e, const std::string& builtin) {
    const tool::TagMask m = scene.world().tagMask(e);
    for (auto id : tagIdsFor(builtin)) if (m.test(id)) return true;
    return false;
  }
  // Renomeia uma tag em todos os objetos (a cena aberta) e nos arquivos das outras cenas; atualiza as ligacoes.
  // Tags pre-definidas ("Principal", "player", "enemy") nao podem ser renomeadas.
  bool renameTag(tool::TagId id, const std::string& to) {
    const std::string from(scene.tags().name(id));
    if (from.empty() || ed_isBuiltin(from)) return false;
    if (!scene.tags().rename(id, to)) return false;
    projSettings.renameAlias(from, to);
    const int n = renameTagInSceneFiles(project, sceneInfo.name, from, to);
    projSettings.save(project);
    statusLine = "Tag renamed: " + from + " -> " + to + (n ? " (" + std::to_string(n) + " other scene file(s) updated)" : "");
    return true;
  }
  static bool ed_isBuiltin(const std::string& n) { return isBuiltinTag(n); }
  std::vector<tool::Entity> principalCameras() {
    std::vector<tool::Entity> out;
    const auto ids = tagIdsFor("Principal");
    scene.world().eachRead<CameraComp, Transform>([&](tool::Entity e, const CameraComp&, const Transform&) {
      const tool::TagMask m = scene.world().tagMask(e);
      for (auto id : ids) if (m.test(id)) { out.push_back(e); return; }
    });
    std::sort(out.begin(), out.end(), [](tool::Entity a, tool::Entity b) { return a.index < b.index; });
    return out;
  }
  bool isPrincipal(tool::Entity e) { return hasTagLinked(e, "Principal"); }
  void setPrincipal(tool::Entity e, bool on) {
    if (on) { scene.world().addTag(e, scene.tag("Principal")); return; }
    for (auto id : tagIdsFor("Principal")) scene.world().removeTag(e, id); // desligar remove tambem os apelidos
  }

  // ---------------------------------------------------------------- camera da janela Scene (orbita ou navegacao livre)
  tool::Vec3 flyForward() const { return {std::sin(flyYaw) * std::cos(flyPitch) * -1.f, std::sin(flyPitch), -std::cos(flyYaw) * std::cos(flyPitch)}; }
  // Distancia de desenho da cena (Draw distance, em Settings): sobrescreve o Far de cada camera quando > 0.
  tool::Camera withDrawDistance(tool::Camera c) const { if (sceneInfo.render.drawDistance > 0.f) c.farZ = sceneInfo.render.drawDistance; return c; }
  bool sceneView2D = false;   // alternancia rapida 3D <-> 2D (botao ao lado do Play; camera ortografica frontal)
  // Aplica o perfil leve quando o projeto foi criado no modo 2D (desativa recursos 3D pesados e liga camera 2D).
  // Tambem vale para cena marcada como 2D (sceneInfo.twoD), mesmo num projeto 3D.
  void applyProjectModeDefaults() {
    if (projSettings.projectMode != ProjectMode::Mode2D && !sceneInfo.twoD) return;
    applyScene2DProfile();
  }
  tool::Camera sceneCamera() const {
    tool::Camera cam; cam.farZ = sceneInfo.render.drawDistance > 0.f ? sceneInfo.render.drawDistance : 8000.f;
    if (sceneView2D) {
      cam.ortho = true;
      cam.orthoHeight = std::max(1.f, dist * 0.85f);
      cam.target = {target.x, target.y, 0.f};
      cam.eye = {target.x, target.y, 50.f};
      cam.up = {0.f, 1.f, 0.f};
      return cam;
    }
    if (freeFly) { cam.eye = flyPos; cam.target = flyPos + flyForward(); return cam; }
    cam.target = target;
    cam.eye = {target.x + dist * std::cos(pitch) * std::sin(yaw), target.y + dist * std::sin(pitch), target.z + dist * std::cos(pitch) * std::cos(yaw)};
    return cam;
  }
  // Alt: entra/sai da navegacao livre. Ao entrar, a camera livre comeca exatamente onde a de orbita esta; ao sair, a
  // orbita passa a girar em torno de um ponto a frente (nada "pula").
  void toggleFreeFly() {
    if (!freeFly) {
      const tool::Camera c = sceneCamera(); flyPos = c.eye;
      const tool::Vec3 f = tool::normalize(c.target - c.eye);
      flyPitch = std::asin(std::clamp(f.y, -1.f, 1.f)); flyYaw = std::atan2(-f.x, -f.z);
      freeFly = true;
    } else {
      const tool::Vec3 f = flyForward(); dist = std::max(dist, 3.f);
      target = flyPos + f * dist;
      yaw = std::atan2(-f.x, -f.z); pitch = std::asin(std::clamp(-f.y, -1.f, 1.f)); // eye = target - f*dist
      freeFly = false;
    }
  }
  // Navegacao livre (Alt): dx positivo (mouse para direita) gira para direita (diminui flyYaw, pois flyForward usa -sin(flyYaw)).
  void flyLook(float dx, float dy) { flyYaw -= dx * 0.003f; flyPitch = std::clamp(flyPitch - dy * 0.003f, -1.5f, 1.5f); }
  void flyMove(float dt, float fwd, float right, float up, bool fast) {
    const tool::Vec3 f = flyForward(), r = tool::normalize(tool::cross(f, {0, 1, 0}));
    const float v = flySpeed * (fast ? 3.f : 1.f) * dt;
    flyPos = flyPos + f * (fwd * v) + r * (right * v) + tool::Vec3{0, up * v, 0};
  }
  // Duplo clique na hierarquia: leva a camera do editor ate o objeto (tamanho do objeto define a distancia).
  void focusOn(tool::Entity e) {
    auto* t = scene.world().get<Transform>(e); if (!t) return;
    const tool::Mat4 wm = worldMat(e); float sz = 0.f; for (int c = 0; c < 3; ++c) sz = std::max(sz, std::sqrt(wm.m[c][0] * wm.m[c][0] + wm.m[c][1] * wm.m[c][1] + wm.m[c][2] * wm.m[c][2]));
    const bool big = scene.world().has<MeshRenderer>(e) && scene.world().get<MeshRenderer>(e)->shape == 2; // plano grande: nao afasta demais
    const float radius = std::clamp(big ? 3.f : sz * 0.9f, 0.5f, 30.f);
    const tool::Vec3 p = worldPos(e);
    dist = std::clamp(radius * 3.f, 2.5f, 80.f);
    if (freeFly) flyPos = p - flyForward() * dist; else target = p;
  }

  // ---------------------------------------------------------------- renderizacao
  // Junta as luzes da cena. A primeira Global Light e o "sol": e a unica que projeta sombras.
  // `sunIdx` = posicao do sol em `lights` (-1 se nao ha sol).
  // Esfera (centro + raio) da malha, em espaco local. Cacheada por malha (refeita se a malha for recarregada).
  // Malha simplificada de `m`, refeita so quando a malha original muda ou a quantidade muda. Custa caro: fica em cache.
  const tool::Mesh& simplifiedMesh(const tool::Mesh& m) {
    const float keep = 1.f - ::editor::settings_model::ClampSimplifyAmount(simplifyAmount);
    if (keep >= 1.f) return m;
    auto it = simplified_.find(&m);
    if (it != simplified_.end() && it->second.revision == m.revision && it->second.faces == m.idx.size() && it->second.keep == keep)
      return *it->second.mesh;
    SimplifiedEntry& entry = simplified_[&m];
    entry.mesh = std::make_unique<tool::Mesh>(tool::render::SimplifyMesh(m, keep));
    entry.mesh->revision = ++simplifiedSeq_;
    entry.revision = m.revision;
    entry.faces = m.idx.size();
    entry.keep = keep;
    return *entry.mesh;
  }
  // Malha usada para desenhar: a original perto da camera; alem de simplifyDistance, a versao simplificada (desligada quando EM GPU esta ativo).
  const tool::Mesh& pickMesh(const tool::Mesh& m, tool::Entity e, const tool::Camera& cam) {
    if (!simplifyFar || emLive_) return m;
    const tool::Mat4 wm = worldMat(e);
    const float dx = wm.m[3][0] - cam.eye.x, dy = wm.m[3][1] - cam.eye.y, dz = wm.m[3][2] - cam.eye.z;
    const float d = ::editor::settings_model::ClampSimplifyDistance(simplifyDistance);
    if (dx * dx + dy * dy + dz * dz <= d * d) return m;
    return simplifiedMesh(m);
  }

  Bounds meshBounds(const tool::Mesh& m) {
    const size_t n = m.pos.size(); const void* dp = m.pos.data();
    auto it = boundsCache_.find(&m);
    if (it != boundsCache_.end() && it->second.n == n && it->second.data == dp && it->second.revision == m.revision)
      return it->second.b;
    // Teto de tamanho: o cache indexa pelo endereco da malha; enderecos reaproveitados sao cobertos pela checagem acima.
    if (boundsCache_.size() > 4096) boundsCache_.clear();
    Bounds b;
    if (n) {
      tool::Vec3 lo = m.pos[0], hi = m.pos[0];
      for (const tool::Vec3& p : m.pos) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
      b.lo = lo; b.hi = hi;
      b.center = (lo + hi) * 0.5f; float r2 = 0.f;
      for (const tool::Vec3& p : m.pos) { const tool::Vec3 d = p - b.center; r2 = std::max(r2, d.x * d.x + d.y * d.y + d.z * d.z); }
      b.radius = std::sqrt(r2);
    }
    boundsCache_[&m] = BoundsEntry{n, dp, m.revision, b};
    return b;
  }
  // 6 planos do frustum (normalizados) a partir de view*proj. Usa o plano "near" de GL (-1..1): conservador tambem para D3D (0..1).
  static std::array<tool::Vec4, 6> framePlanes(const tool::Camera& cam, int w, int h) {
    const tool::Mat4 vp = tool::Mat4::perspective(cam.fovY, static_cast<float>(w) / static_cast<float>(std::max(1, h)), cam.nearZ, cam.farZ) * tool::Mat4::lookAt(cam.eye, cam.target, cam.up);
    auto row = [&](int r) { return tool::Vec4{vp.m[0][r], vp.m[1][r], vp.m[2][r], vp.m[3][r]}; };
    const tool::Vec4 r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
    auto mk = [](const tool::Vec4& a, const tool::Vec4& b, float s) { return tool::Vec4{a.x + s * b.x, a.y + s * b.y, a.z + s * b.z, a.w + s * b.w}; };
    std::array<tool::Vec4, 6> pl{mk(r3, r0, 1.f), mk(r3, r0, -1.f), mk(r3, r1, 1.f), mk(r3, r1, -1.f), mk(r3, r2, 1.f), mk(r3, r2, -1.f)};
    for (tool::Vec4& p : pl) { const float l = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z); if (l > 1e-8f) { p.x /= l; p.y /= l; p.z /= l; p.w /= l; } }
    return pl;
  }
  // Q-217: ligado so durante o render do Mesh Editor. A vista usa o rig de estudio (mesh_studio_rig.hpp) e ignora luzes,
  // ceu, sondas de reflexo e GI da cena. O main liga/desliga em volta de renderView (RAII).
  bool meshStudioView = false;
  bool skyActive() const { return sceneInfo.sky.enabled && !meshStudioView; }
  void collectLights(std::vector<tool::Light>& lights, tool::Vec3& ambient, int* sunIdx = nullptr) {
    if (sunIdx) *sunIdx = -1;
    if (meshStudioView) {
      const int k = mesh_studio::fillRig(lights, ambient);
      if (sunIdx) *sunIdx = k;
      return;
    }
    ambient = {0.03f, 0.03f, 0.04f};
    bool haveSun = false;
    scene.world().eachRead<GlobalLight>([&](tool::Entity ge, const GlobalLight& g) {
      if (haveSun || scene.world().has<Inactive>(ge)) return; // so a primeira Global Light vale
      haveSun = true;
      tool::Light l = sunLight(g, sunRuntime); l.castShadow = g.castShadow && sceneInfo.render.lighting.shadows;
      if (sunIdx) *sunIdx = static_cast<int>(lights.size());
      lights.push_back(l); ambient = {g.ambient[0], g.ambient[1], g.ambient[2]};
    });
    scene.world().eachRead<LightComp, Transform>([&](tool::Entity le, const LightComp& lc, const Transform&) { if (scene.world().has<Inactive>(le)) return; tool::Light l = lc.light; l.position = worldPos(le); if (lc.syncRot) l.direction = lightDir(le, lc); lights.push_back(l); }); // castShadow vem do inspector: as N luzes mais proximas recebem sombra (LightRig)
    // Luzes emitidas por sistemas de particulas (ex.: fogo/faiscas) com ruido multi-oitava para movimento organico.
    const double nowSec = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    scene.world().eachRead<ParticleFxComp, Transform>([&](tool::Entity pe, const ParticleFxComp& pf, const Transform&) {
      if (!pf.emitLight || !pf.playing || pf.lightIntensity <= 0.f || scene.world().has<Inactive>(pe)) return;
      const double seed = static_cast<double>(pe.index) * 1.73205 + 0.37;
      const double t = nowSec * static_cast<double>(std::max(0.1f, pf.lightNoiseSpeed)) + seed;
      const float n1 = static_cast<float>(std::sin(t) * 0.55 + std::sin(t * 2.17 + 1.3) * 0.30 + std::sin(t * 4.63 + 2.9) * 0.15);
      const float amp = std::clamp(pf.lightNoise, 0.f, 1.f);
      const float mult = std::max(0.05f, 1.f + n1 * amp);
      const float jit = std::clamp(pf.lightJitter, 0.f, 2.f);
      const float jx = static_cast<float>(std::sin(t * 1.41 + 0.7)) * jit;
      const float jy = static_cast<float>(std::sin(t * 2.09 + 2.1)) * jit * 0.6f;
      const float jz = static_cast<float>(std::cos(t * 1.73 + 1.1)) * jit;
      tool::Vec3 wp = worldPos(pe);
      tool::Light l;
      l.type = tool::LightType::Point;
      // Com sombra, a posicao e o alcance ficam fixos: a sombra e re-renderizada so quando a luz muda de verdade. Jitter e
      // flicker de alcance invalidavam o cache das 6 faces a cada quadro (+draw calls). O flicker de intensidade continua.
      if (pf.lightCastShadow) l.position = wp;
      else l.position = {wp.x + jx, wp.y + jy, wp.z + jz};
      l.color = {pf.lightColor[0], pf.lightColor[1], pf.lightColor[2]};
      l.intensity = pf.lightIntensity * mult;
      l.range = pf.lightCastShadow ? std::max(0.1f, pf.lightRange) : std::max(0.1f, pf.lightRange * (0.9f + 0.1f * mult));
      l.castShadow = pf.lightCastShadow;
      lights.push_back(l);
    });
  }
  // Quad de sprite (shape 10) no plano XY, com o pivo em `pivot` (0..1). Tamanho 1 x 1 como o cubo. Um quad por pivo
  // (chave com 3 casas): std::map mantem os ponteiros validos enquanto o editor vive.
  const tool::Mesh* spriteMeshOf(int packedPivot) {
    const int px = (packedPivot >> 8) & 255, py = packedPivot & 255;   // 0..255 (ver syncSpriteMesh)
    auto [it, fresh] = spriteMeshes_.try_emplace(std::pair<int, int>{px, py});
    if (fresh) {
      const float fx = px / 255.f, fy = py / 255.f;
      const float x0 = -fx, x1 = 1.f - fx, y0 = -fy, y1 = 1.f - fy;
      tool::Mesh& q = it->second;
      q.pos = {{x0, y0, 0.f}, {x1, y0, 0.f}, {x1, y1, 0.f}, {x0, y1, 0.f}};
      q.normal = {{0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}};
      q.uv = {0.f, 1.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f};   // origem da imagem no canto superior esquerdo
      q.idx = {0, 1, 2, 0, 2, 3};
      q.revision = 1;
    }
    return &it->second;
  }

  const tool::Mesh* meshOf(const MeshRenderer& mr, tool::Vec3* tint = nullptr) {
    if (meshPreviewOn && &mr == meshPreviewFor) return &meshDrag.preview;   // P3a: durante o arrasto do gizmo, mostra a previa
    if (polyLiveOn && &mr == polyLiveFor) return &polyLive;                 // Q-223: malha do anel de undo (ainda nao gravada)
    if (!rigInsts_.empty()) if (const tool::Mesh* sk = skinnedMeshOf(mr)) return sk;   // Rig no Play (7b): malha deformada
    if (mr.shape == 3) return mr.node >= 0 ? lib.nodeMesh(mr.modelPath(), mr.node) : lib.mesh(mr.modelPath(), tint);
    switch (mr.shape) {
      case 1: return &sphere;
      case 2: return &plane;
      case 4: return &cylinder;
      case 5: return &cone;
      case 6: return &capsule;
      case 7: return &wheel;
      case 8: return &triPrism;
      case 9: return &hexPrism;
      case kSpriteShape: return spriteMeshOf(mr.node);
      case 11: return (mr.node >= 0 && size_t(mr.node) < wbMeshes.size()) ? &wbMeshes[size_t(mr.node)] : &cube;   // 11 = malha do World Builder
      default: return &cube;
    }
  }

  // Malha de um MeshRenderer escolhida pela distancia da camera. So a esfera tem nivel de detalhe.
  const tool::Mesh* lodMeshOf(tool::Entity e, const MeshRenderer& mr, const tool::Camera& cam) {
    if (mr.shape == 1) {
      const tool::Mat4 wm = worldMat(e);
      const float dx = wm.m[3][0] - cam.eye.x, dy = wm.m[3][1] - cam.eye.y, dz = wm.m[3][2] - cam.eye.z;
      if (dx * dx + dy * dy + dz * dz > kSphereFarDistance * kSphereFarDistance) return &sphereFar;
    }
    return meshOf(mr);
  }

  // Assinatura da geometria que o RT enxerga: objetos visiveis, malhas e transformacoes (muda = BVH refeito).
  // Varrer 100 mil instancias (matriz + 16 floats cada) custava ~17 ms POR QUADRO mesmo com a cena parada (doc 74, P2b):
  // por isso o valor e guardado e so recalculado quando alguma VERSAO de componente/asset mudou (padrao do em_sync).
  // `full`: varre a cena para um hash por valor (usado pelo caminho de emissores DXR, que nao passa pela coleta da BVH).
  std::uint64_t rtSignature(bool full = false) {
    const tool::World& cw = std::as_const(scene.world());
    const std::uint64_t isoKey = renderIsolated_ ? ((static_cast<std::uint64_t>(isolatedRoot.index) << 32) | isolatedRoot.generation) + 1u : 0u;
    auto makeKey = [&] {
      return std::array<std::uint64_t, 17>{cw.structuralEpoch(), cw.epochOf<Transform>(), cw.epochOf<Parent>(), cw.epochOf<MeshRenderer>(), cw.epochOf<Inactive>(),
                                           cw.epochOf<RenderLayerComp>(), cw.epochOf<MeshImportFix>(), cw.epochOf<MeshSlotsComp>(), lib.serial(), materials.serial(),
                                           lib.meshCount(), sceneInfo.render.lighting.rtLayerMask, isoKey, renderLayerMask_,
                                           (meshPreviewOn ? static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(meshPreviewFor)) : 0u) ^
                                           (polyLiveOn ? static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(polyLiveFor)) * 3u + 1u : 0u), sceneLoads,
                                           projSettings.renderLayers.reflectionSignature()};   // camada apagada/recriada muda hiddenInView/entityRenderLayer
    };
    if (rtSigCache_.valid && rtSigCache_.key == makeKey()) {
      // Malha editada no lugar (revision++) nao mexe em componente: confere so as malhas distintas usadas (poucas), nao as instancias.
      bool same = true;
      // Confere mesmo com meshesValid falso: um movimento zera o flag mas nao troca as malhas (isso muda a chave), e sem a conferencia
      // a edicao de malha depois de qualquer movimento nunca chegava ao RT.
      if (!rtSigCache_.meshes.empty()) for (const RtSigMesh& s : rtSigCache_.meshes) if (s.m->revision != s.revision || s.m->pos.size() != s.pos || s.m->idx.size() != s.idx) { same = false; break; }
      // Sem lista de malhas (a coleta ainda nao rodou) a chave basta: a coleta le as malhas no estado atual.
      if (same && (rtSigCache_.meshesValid || !full)) return rtSigCache_.sig;
    }
    if (!full) {
      // Mudou: a cena JA se sabe diferente, entao nao varre as instancias (17 ms com 100 mil): so um valor novo. Mudanca sem efeito
      // real (versao subiu sem alterar valor) custa um Refit a mais, nunca um resultado velho.
      std::uint64_t hs = 1469598103934665603ull;
      for (const std::uint64_t k : makeKey()) { hs ^= k; hs *= 1099511628211ull; }
      hs ^= ++rtSigCache_.changes; hs *= 1099511628211ull;
      rtSigCache_.key = makeKey(); rtSigCache_.sig = hs; rtSigCache_.valid = true; rtSigCache_.meshesValid = false;
      return hs;
    }
    ++rtSigFullHashes;
    rtSigCache_.meshes.clear();
    const tool::Mesh* lastMesh = nullptr;
    std::unordered_set<const tool::Mesh*> seen;
    std::uint64_t hs = 1469598103934665603ull;
    auto mixu = [&](std::uint64_t v) { hs ^= v; hs *= 1099511628211ull; };
    auto mixf = [&](float f) { std::uint32_t b; std::memcpy(&b, &f, 4); mixu(b); };
    const std::uint64_t rtMask = sceneInfo.render.lighting.rtLayerMask;
    mixu(rtMask);
    scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
      if ((cw.has<Inactive>(e) || hiddenInView(e))) return;
      const auto* rl = cw.get<RenderLayerComp>(e);   // const: o get mutavel subiria a versao a cada chamada e anularia o cache
      const std::uint32_t lid = rl ? std::min<std::uint32_t>(rl->layerId, 63u) : 0u;
      if ((rtMask & (1ull << lid)) == 0ull) return;
      const tool::Mesh* m = meshOf(mr); if (!m) return;
      if (m != lastMesh) {
        lastMesh = m;
        if (seen.insert(m).second) rtSigCache_.meshes.push_back({m, m->revision, m->pos.size(), m->idx.size()});
      }
      mixu(e.index); mixu(e.generation); mixu(reinterpret_cast<std::uintptr_t>(m));
      mixu(m->revision); mixu(m->pos.size()); mixu(m->idx.size());
      const tool::Mat4 wm = drawMat(e);   // a coleta usa drawMat: pivo/eixos editados precisam invalidar a BVH
      for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mixf(wm.m[c][r]);
      // Cor, emissao e material tambem entram: o RT le a cor base de cada triangulo.
      for (int c = 0; c < 3; ++c) { mixf(mr.color[c]); mixf(mr.emissive[c]); }
      mixf(mr.roughness); mixf(mr.metallic); mixu(static_cast<std::uint64_t>(mr.shaderMode));
    });
    // A chave e amostrada DEPOIS da varredura: se algum get mutavel subiu uma versao la dentro, o proximo quadro ve a versao nova.
    rtSigCache_.key = makeKey();
    rtSigCache_.sig = hs; rtSigCache_.valid = true; rtSigCache_.meshesValid = true;
    return hs;
  }

  // Assinatura do que define o mapa de sombras: sol, objetos ativos que projetam, camera e ajustes da Light Prism.
  // Igual ao quadro anterior = os mapas de sombra sao reaproveitados (ver renderScene).
  // Parte da assinatura SEM camera/tamanho: o cache por cascata do renderizador compara a matriz de cada cascata a parte,
  // entao mover a camera so refaz as cascatas cuja matriz mudou (nunca 0: 0 significa "desconhecida" no renderizador).
  std::uint64_t shadowContentKey(const tool::Camera& cam, const std::vector<tool::Light>& lights) {
    std::uint64_t hs = 1469598103934665603ull;
    auto mixu = [&](std::uint64_t v) { hs ^= v; hs *= 1099511628211ull; };
    auto mixf = [&](float f) { std::uint32_t b; std::memcpy(&b, &f, 4); mixu(b); };
    const tool::LightingSettings& st = sceneInfo.render.lighting;
    mixu(st.csmCascades); mixu(st.shadowMapResolution); mixu(st.pcfTaps); mixu(st.snapToTexels ? 1u : 0u);
    mixf(st.splitLambda); mixf(st.shadowDistance); mixf(st.blendFraction); mixf(st.casterExtension); mixf(st.depthBias); mixf(st.normalBias);
    for (const tool::Light& l : lights) if (l.type == tool::LightType::Directional) {
      mixf(l.direction.x); mixf(l.direction.y); mixf(l.direction.z); mixf(l.intensity); mixu(l.castShadow ? 1u : 0u);
    }
    mixu(casterHash(cam));
    return hs | 1ull;
  }

  std::uint64_t shadowSignature(const tool::Camera& cam, int w, int h, const std::vector<tool::Light>& lights) {
    std::uint64_t hs = shadowContentKey(cam, lights);
    auto mixu = [&](std::uint64_t v) { hs ^= v; hs *= 1099511628211ull; };
    auto mixf = [&](float f) { std::uint32_t b; std::memcpy(&b, &f, 4); mixu(b); };
    for (const tool::Vec3* v : {&cam.eye, &cam.target, &cam.up}) { mixf(v->x); mixf(v->y); mixf(v->z); }
    mixf(cam.fovY); mixf(cam.nearZ); mixf(cam.farZ); mixu(cam.ortho ? 1u : 0u); mixf(cam.orthoHeight);
    mixu(static_cast<std::uint64_t>(w)); mixu(static_cast<std::uint64_t>(h));
    return hs;
  }

  // Hash de todos os casters. Dentro de renderScene e calculado UMA vez por vista (o sol e as luzes pontuais
  // compartilham o resultado: antes o laco O(N) rodava duas vezes por quadro). Fora do renderScene, sempre recalcula.
  std::uint64_t casterHash(const tool::Camera& cam) {
    // O valor em cache so vale para a MESMA camera (o LOD da esfera depende da posicao do olho): se a camera mudou
    // dentro da mesma vista, recalcula em vez de devolver um hash de outra camera.
    const bool sameCam = casterHashCamEye_.x == cam.eye.x && casterHashCamEye_.y == cam.eye.y && casterHashCamEye_.z == cam.eye.z;
    if (renderWorldMatCacheActive_ && casterHashFrameValid_ && sameCam) return casterHashFrame_;
    std::uint64_t hs = 1469598103934665603ull;
    if (renderWorldMatCacheActive_) {
      hs = casterSignatureEpoch();   // por VERSAO dos componentes: sem varrer a cena
    } else {
      auto mixu = [&](std::uint64_t v) { hs ^= v; hs *= 1099511628211ull; };
      auto mixf = [&](float f) { std::uint32_t b; std::memcpy(&b, &f, 4); mixu(b); };
      hashCasters(cam, mixu, mixf);
    }
    if (renderWorldMatCacheActive_) { casterHashFrame_ = hs; casterHashFrameValid_ = true; casterHashCamEye_ = cam.eye; }
    return hs;
  }

  // Quem projeta sombra (objetos ativos com castShadow e chunks), incluindo revisao da malha e transformacao mundial.
  template <class MU, class MF>
  void hashCasters(const tool::Camera& cam, MU&& mixu, MF&& mixf) {
    scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
      if ((scene.world().has<Inactive>(e) || hiddenInView(e)) || !mr.castShadow) return;
      const tool::Mesh* m = lodMeshOf(e, mr, cam); if (!m) return;
      mixu(e.index); mixu(e.generation); mixu(reinterpret_cast<std::uintptr_t>(m));
      mixu(m->revision); mixu(m->pos.size()); mixu(m->idx.size());
      const tool::Mat4 wm = drawMat(e);   // os casters sao desenhados com drawMat: pivo/eixos editados precisam refazer a sombra
      for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mixf(wm.m[c][r]);
    });
    scene.world().eachRead<VoxelChunk, Transform>([&](tool::Entity ce, const VoxelChunk& vc, const Transform&) {
      if ((scene.world().has<Inactive>(ce) || hiddenInView(ce))) return;
      mixu(ce.index); mixu(ce.generation); mixu(vc.revision); mixf(vc.cell);
      const tool::Mat4 wm = worldMat(ce);
      for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mixf(wm.m[c][r]);
    });
  }

  // Assinatura dos mapas de face das luzes pontuais/spot. NAO inclui a camera: so as luzes escolhidas (vp de cada
  // face), a resolucao e os casters. Assim, mover a camera nao refaz essas sombras.
  std::uint64_t pointShadowSignature(const tool::Camera& cam, const tool::LightFrame& lf) {
    std::uint64_t hs = 1469598103934665603ull;
    auto mixu = [&](std::uint64_t v) { hs ^= v; hs *= 1099511628211ull; };
    auto mixf = [&](float f) { std::uint32_t b; std::memcpy(&b, &f, 4); mixu(b); };
    mixu(lf.pointShadowResolution); mixu(lf.shadowLights.size());
    for (const tool::ShadowLight& sl : lf.shadowLights) {
      mixu(static_cast<std::uint64_t>(sl.type)); mixu(sl.faces); mixf(sl.range); mixf(sl.nearZ);
      for (tool::u32 f = 0; f < sl.faces; ++f) for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mixf(sl.vp[f].m[c][r]);
    }
    mixu(casterHash(cam));
    return hs;
  }

  // Renderiza a cena para um buffer RGBA w*h. `highlight` realca o objeto selecionado (so na janela Scene).
  // `zone` = onde contar o tempo no Profiler; `fx` = pos-processamento a aplicar na imagem pronta (nullptr = nenhum).
  // ---- Sondas de reflexo (plano 43, escopo 2) ----
  // Uma entrada por sonda. A captura anda uma face por quadro (nextFace); o atlas vai para a GPU com updateTexture (sem criar
  // textura no meio da sessao). So entra na selecao depois de as 6 faces estarem prontas (complete).
  // Cena nova ou aberta: as capturas antigas nao valem mais.
  void clearProbeBakes() { probeBakes_.clear(); giReset(); }

  bool hasProbeBake(tool::Entity e) const {
    return std::any_of(probeBakes_.begin(), probeBakes_.end(), [e](const ProbeBake& pb) { return pb.e == e; });
  }

  // Pede a captura completa da sonda (6 faces, uma por quadro). O atlas antigo continua valendo ate cada face ser trocada.
  // Liga ou desliga o espelho planar de um objeto com malha (docs/planos/54). Ligar cria o componente com os padroes.
  void setPlanarMirror(tool::Entity e, bool on) {
    if (!scene.world().has<MeshRenderer>(e)) return;
    if (on) { if (!scene.world().has<PlanarMirrorComp>(e)) scene.world().add<PlanarMirrorComp>(e, PlanarMirrorComp{}); }
    else if (scene.world().has<PlanarMirrorComp>(e)) scene.world().remove<PlanarMirrorComp>(e);
    requestFrame();
  }
  // Liga ou desliga o ajuste de pivo e eixos (MeshImportFix) de um objeto com malha. Ligar cria com os padroes (sem efeito no desenho).
  void setImportFix(tool::Entity e, bool on) {
    if (!scene.world().has<MeshRenderer>(e)) return;
    if (on) { if (!scene.world().has<MeshImportFix>(e)) scene.world().add<MeshImportFix>(e, MeshImportFix{}); }
    else if (scene.world().has<MeshImportFix>(e)) scene.world().remove<MeshImportFix>(e);
    requestFrame();
  }

  bool bakeLightProbe(tool::Entity e) {
    namespace probe = tool::render::probe;
    if (!scene.world().has<LightProbeComp>(e)) return false;
    for (ProbeBake& pb : probeBakes_) if (pb.e == e) { pb.nextFace = 0; return true; }
    const std::size_t n = static_cast<std::size_t>(probe::kCols * probe::kFaceSize) * (probe::kRows * probe::kFaceSize) * 4;
    probeBakes_.push_back(ProbeBake{e, 0, false, std::vector<tool::u8>(n, 0)});
    return true;
  }

  // Captura UMA face da primeira sonda pendente (chamado uma vez por quadro). Custo: um renderScene de face_size x face_size.
  void captureProbeFace() {
    namespace probe = tool::render::probe;
    if (probeBaking_) return;
    std::size_t idx = probeBakes_.size();
    for (std::size_t i = 0; i < probeBakes_.size(); ++i)
      if (probeBakes_[i].nextFace < probe::kFaces) { idx = i; break; }
    if (idx == probeBakes_.size()) return;
    ProbeBake& pb = probeBakes_[idx];
    if (!scene.world().has<LightProbeComp>(pb.e)) { pb.nextFace = probe::kFaces; return; }   // entidade removida
    const tool::u32 f = pb.nextFace;
    const std::size_t sz = probe::kFaceSize;
    const std::size_t faceBytes = sz * sz * 4;
    const std::size_t rowBytes = sz * probe::kCols * 4;   // uma linha do atlas: 3 faces lado a lado
    // Restaura o estado do editor ao sair: a captura usa todas as camadas e sem grade do jogo.
    struct BakeState {
      bool& baking; bool& grid; bool gridPrev; std::uint64_t& mask; std::uint64_t maskPrev;
      ~BakeState() { baking = false; grid = gridPrev; mask = maskPrev; }
    };
    probeBaking_ = true;
    BakeState st{probeBaking_, showGridGame, showGridGame, renderLayerMask_, renderLayerMask_};
    renderLayerMask_ = ~0ull;
    showGridGame = false;
    const tool::Camera cam = probe::faceCamera(worldPos(pb.e), f, 0.05f, 200.f);
    const int S = static_cast<int>(sz);
    // Abordagem: a face e desenhada pelo renderizador por software (CPU), que devolve os pixels na mesma chamada. Antes a
    // face saia da GPU por leitura (readback), e essa leitura falhava na vista do editor. A API fica desligada so durante esta
    // captura (o RAII restaura no fim), e a CPU nao usa a sonda (probeBaking_), entao a face nao depende de estado da GPU.
    struct ApiOff { int& a; int prev; ~ApiOff() { a = prev; } } apiOff{apiActive, apiActive};
    apiActive = 0;
    const tool::u8* pix = renderScene(cam, S, S, false, 1, 0);
    if (!pix) {
      tool::logWarn("Light Probe: o renderizador por software nao devolveu imagem; sonda desativada");
      pb.nextFace = probe::kFaces;
      return;
    }
    const std::vector<tool::u8> face(pix, pix + faceBytes);
    const std::size_t ox = (f % probe::kCols) * sz * 4, oy = (f / probe::kCols) * sz;
    for (std::size_t y = 0; y < sz; ++y)
      std::copy_n(face.data() + y * sz * 4, sz * 4, pb.atlas.data() + (oy + y) * rowBytes + ox);
    ++pb.nextFace;
    // Atlas pronto: a luz indireta (SH9) e calculada uma vez; o atlas fica so como fonte dessa integracao.
    if (pb.nextFace == probe::kFaces) { pb.complete = true; pb.sh = probe::indirectFromAtlas(pb.atlas.data(), probe::kFaceSize); }
  }

  // Sonda do quadro: a mais proxima da camera dentro do raio de influencia (so as completas). O atlas so vai para a GPU quando a escolha muda.
  // Oclusao da sonda: a luz indireta so entra se nenhuma parede cortar o caminho entre a camera e o centro da sonda.
  // As paredes sao as caixas (AABB no mundo) das malhas da cena; a propria sonda e as caixas que contem a camera ou o centro
  // da sonda sao ignoradas. Aproximacao barata: uma caixa por objeto, sem teste triangulo a triangulo.
  bool probeLineBlocked(tool::Vec3 a, tool::Vec3 b, tool::Entity self) {
    const tool::Vec3 d{b.x - a.x, b.y - a.y, b.z - a.z};
    bool blocked = false;
    scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
      if (blocked || e == self || mr.shape == kSpriteShape) return;
      const tool::Mesh* m = meshOf(mr);
      if (!m || m->pos.empty()) return;
      tool::Vec3 lo{}, hi{};
      auto& cache = probeAabbCache_[m];
      if (cache.revision != m->revision || cache.count != m->pos.size()) {
        lo = hi = m->pos[0];
        for (const tool::Vec3& p : m->pos) {
          lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
          hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
        }
        cache = {m->revision, m->pos.size(), lo, hi};
      }
      lo = cache.lo; hi = cache.hi;
      // Caixa local -> mundo: os 8 cantos transformados e a caixa que os envolve (conservadora para objetos girados).
      const tool::Mat4 M = worldMat(e);
      tool::Vec3 wlo{1e30f, 1e30f, 1e30f}, whi{-1e30f, -1e30f, -1e30f};
      for (int k = 0; k < 8; ++k) {
        const tool::Vec3 c{(k & 1) ? hi.x : lo.x, (k & 2) ? hi.y : lo.y, (k & 4) ? hi.z : lo.z};
        const tool::Vec3 w = M.transformPoint(c);
        wlo = {std::min(wlo.x, w.x), std::min(wlo.y, w.y), std::min(wlo.z, w.z)};
        whi = {std::max(whi.x, w.x), std::max(whi.y, w.y), std::max(whi.z, w.z)};
      }
      auto inside = [&](tool::Vec3 p) { return p.x >= wlo.x && p.x <= whi.x && p.y >= wlo.y && p.y <= whi.y && p.z >= wlo.z && p.z <= whi.z; };
      if (inside(a) || inside(b)) return;   // a camera ou a sonda dentro da caixa: nao conta como parede
      // Teste segmento x caixa (slabs) para t em (0, 1).
      float t0 = 0.f, t1 = 1.f;
      const float o[3] = {a.x, a.y, a.z}, dd[3] = {d.x, d.y, d.z}, mn[3] = {wlo.x, wlo.y, wlo.z}, mx[3] = {whi.x, whi.y, whi.z};
      for (int k = 0; k < 3; ++k) {
        if (std::fabs(dd[k]) < 1e-9f) { if (o[k] < mn[k] || o[k] > mx[k]) return; continue; }
        float ta = (mn[k] - o[k]) / dd[k], tb = (mx[k] - o[k]) / dd[k];
        if (ta > tb) std::swap(ta, tb);
        t0 = std::max(t0, ta); t1 = std::min(t1, tb);
        if (t0 > t1) return;
      }
      if (t0 > 0.f && t0 < 1.f) blocked = true;
    });
    return blocked;
  }

  // Sonda de luz indireta ativa para a camera. Dentro do raio a luz indireta tem peso que sobe na faixa de transicao (Transition),
  // e a oclusao (parede entre a camera e a sonda) nao corta a luz de uma vez: o fator de oclusao vai a 0 em occlusionFade segundos
  // (e volta a 1 do mesmo jeito quando a camera sai da parede), como ao cruzar uma parede. O peso final multiplica a luz indireta e
  // a exposicao interna (insideExposure). Escolhe a sonda com menor distancia relativa ao raio. Fora do raio nada e aplicado.
  void selectActiveProbe(tool::Vec3 eye) {
    int best = -1;
    float bestSdf = 0.f;
    for (std::size_t i = 0; i < probeBakes_.size(); ++i) {
      const ProbeBake& pb = probeBakes_[i];
      if (!pb.complete || !scene.world().has<LightProbeComp>(pb.e)) continue;
      const tool::Vec3 c = worldPos(pb.e);
      const float q[3] = {eye.x - c.x, eye.y - c.y, eye.z - c.z};
      const float sdf = probeSignedDistance(*std::as_const(scene.world()).get<LightProbeComp>(pb.e), q);
      if (sdf > 0.f) continue;   // so dentro da area da sonda (esfera ou caixa)
      if (best < 0 || sdf < bestSdf) { best = static_cast<int>(i); bestSdf = sdf; }
    }
    // Dt do quadro para a transicao temporal: limitado a 0.1 s para que um quadro longo nao pule a transicao.
    const auto now = std::chrono::steady_clock::now();
    float dt = probeOccInit_ ? std::chrono::duration<float>(now - probeOccLast_).count() : 0.f;
    dt = std::clamp(dt, 0.f, 0.1f);
    probeOccLast_ = now; probeOccInit_ = true;
    probeExposureEv_ = 0.f; probeBloomW_ = 0.f;
    if (best < 0) { probeOccFactor_ = 1.f; gpu.setIndirectProbe(false, LightPrism::Ibl::Sh9{}, 0.f); return; }
    const ProbeBake& pb = probeBakes_[static_cast<std::size_t>(best)];
    const LightProbeComp* lp = std::as_const(scene.world()).get<LightProbeComp>(pb.e);
    const float tr = std::max(lp->transition, 1e-3f);
    // Peso espacial: 1 a partir de `transition` metros para dentro da borda (esfera ou caixa), 0 na borda.
    const float spatial = std::clamp(-bestSdf / tr, 0.f, 1.f);
    // Oclusao com transicao no tempo: o alvo e 0 com parede no caminho, 1 sem parede (ou sem oclusao ligada).
    const bool blocked = lp->occlusion && spatial > 0.f && probeLineBlocked(eye, worldPos(pb.e), pb.e);
    const float target = blocked ? 0.f : 1.f;
    const float fade = std::max(lp->occlusionFade, 1e-3f);
    const float step = dt / fade;
    if (probeOccFactor_ < target) probeOccFactor_ = std::min(target, probeOccFactor_ + step);
    else probeOccFactor_ = std::max(target, probeOccFactor_ - step);
    const float weight = spatial * probeOccFactor_;
    if (weight <= 0.f) { gpu.setIndirectProbe(false, LightPrism::Ibl::Sh9{}, 0.f); return; }
    LightPrism::Ibl::Sh9 sh = pb.sh;   // a intensidade da sonda multiplica a luz indireta
    for (auto& c : sh.c) { c.x *= lp->intensity; c.y *= lp->intensity; c.z *= lp->intensity; }
    gpu.setIndirectProbe(true, sh, weight);
    if (lp->bloom) probeBloomW_ = weight;                       // bloom da sonda: segue o peso (ver renderScene)
    probeExposureEv_ = lp->insideExposure * weight;               // EV interna: entra e sai junto com o peso
  }

  // Probes "Auto bake" sem entrada nesta cena: entram na fila uma vez (a captura e feita pelo quadro).
  void bakeAutoProbes() {
    if (scene.world().storageCount<LightProbeComp>() == 0) return;
    std::vector<tool::Entity> todo;
    scene.world().eachRead<LightProbeComp, Transform>([&](tool::Entity e, const LightProbeComp& lp, const Transform&) {
      if (lp.autoBake && !hasProbeBake(e)) todo.push_back(e);
    });
    for (tool::Entity e : todo) bakeLightProbe(e);
  }

  // RT so na vista em foco: com Scene e Game visiveis ao mesmo tempo cada uma traca de novo (custo 2x). Vista "visivel" = desenhada
  // nos ultimos 300 ms. A vista sem foco fica sem RT (cai no SSR/AO de tela); o foco segue o ponteiro (main.cpp muda rtFocusView).
  int rtFocusView = 0;   // 0 = Scene, 1 = Game
  bool rtViewShouldTrace(int vi) {
    using clk = std::chrono::steady_clock;
    const auto now = clk::now();
    rtViewSeen_[vi] = now;
    const auto other = rtViewSeen_[vi ^ 1];
    const bool otherVisible = other != clk::time_point{} && now - other < std::chrono::milliseconds(300);
    return !otherVisible || rtFocusView == vi;
  }
  std::chrono::steady_clock::time_point rtViewSeen_[2]{};

  const tool::u8* renderView(const tool::Camera& cam, int w, int h, bool highlight, Zone zone = Zone::SceneRender,
                             const tool::PostFx* fx = nullptr, std::size_t gameGridSlot = 0, std::uint64_t layerMask = ~0ull) {
    gpuOutOwner = nullptr;   // esta vista vai sobrescrever gpu.out_
    const std::uint64_t prevLayerMask = renderLayerMask_;
    renderLayerMask_ = layerMask;
    struct LayerMaskRestore { std::uint64_t& m; std::uint64_t prev; ~LayerMaskRestore() { m = prev; } } layerMaskGuard{renderLayerMask_, prevLayerMask};
    // Exposicao externa da sonda (EV): soma no pos-processamento desta vista. Copia local: o fx da cena nao muda.
    tool::PostFx probeFx;
    if (!meshStudioView && std::abs(probeExposureEv_) > 1e-4f) {
      if (fx) probeFx = *fx;
      probeFx.enabled = true;
      probeFx.exposure += probeExposureEv_;
      fx = &probeFx;
    }
    if (!probeBaking_ && !probeStepDone_) { probeStepDone_ = true; bakeAutoProbes(); captureProbeFace(); }   // um passo de captura por quadro, antes da vista
    const tool::u8* out = nullptr;
    const int vi = zone == Zone::GameRender ? 1 : 0;                       // vista: 0 = Scene, 1 = Game
    gpu.setRtViewActive(rtViewShouldTrace(vi));   // Scene e Game juntas: so a vista em foco traca raios
    tool::SoftRenderer& renderer = vi ? rendererGame : rendererScene;      // cada vista tem o seu renderizador CPU
    viewOutW = w; viewOutH = h;   // renderScene troca por fsrOutW/H se o FSR 1 entregou a imagem ampliada
    {
      ZoneTimer zt(prof, zone);
      pendingFx_ = (fx && fx->active()) ? fx : nullptr;
      gpuPostDone_ = false;
      // Sem GPU de pos-processamento (Software ou shader ausente), o zero-copy fica desligado: a CPU precisa da imagem.
      renderViewHasCpuPost_ = pendingFx_ && !gpuPostPossible();
      viewStale_ = false;
      viewSerial = ++viewSerialNext_;
      out = renderScene(cam, w, h, highlight, vi, gameGridSlot);
      renderViewHasCpuPost_ = false;
      pendingFx_ = nullptr;
    }
    if (viewStale_) return out;   // mesmos pixels do quadro anterior: ceu e pos da CPU ja estao neles (aplicar de novo somaria o efeito)
    // Tamanho real do buffer devolvido (o FSR 1 amplia na GPU antes da leitura).
    const int ow = viewOutW, oh = viewOutH;
    // Imagem que veio da GPU com o skybox ja desenhado la: nada a fazer na CPU.
    const bool skyDoneOnGpu = apiActive != 0 && out == gpuPixels[vi].data() && skyOnGpu_[vi];
    if (out && skyActive() && !cam.ortho && !skyDoneOnGpu) { // skybox de imagens (CPU): preenche so o fundo (alfa 0), antes do pos-processamento
      ZoneTimer zt(prof, Zone::Sky);
      tool::u8* px = (apiActive != 0 && out == gpuPixels[vi].data()) ? gpuPixels[vi].data() : renderer.pixelsMutable();
      SkyTextures skyTex{};
      for (size_t i = 0; i < 6; ++i) if (sceneInfo.sky.face[i][0]) skyTex[i] = lib.texture(sceneInfo.sky.face[i]); // cache no AssetLib
      applySkybox(px, ow, oh, cam, sceneInfo.sky, skyTex);
      out = px;
    }
    // Bloom da CPU (o da GPU roda dentro do GpuRenderer, em end()). Depois do ceu e antes do pos-processamento.
    if (out && sceneInfo.render.lighting.bloom && !cam.ortho && !(apiActive != 0 && out == gpuPixels[vi].data())) {   // camera 2D: sem bloom
      ZoneTimer zt(prof, Zone::PostFx);
      const tool::LightingSettings& L = sceneInfo.render.lighting;
      tool::u8* px = renderer.pixelsMutable();
      tool::applyGlowRgba8(px, static_cast<unsigned>(w), static_cast<unsigned>(h), renderer.glowLinear(), L.bloomStrength); // so o que emite brilha
      out = px;
    }
    if (out && fx && fx->active() && !(gpuPostDone_ && apiActive != 0 && out == gpuPixels[vi].data())) {
      ZoneTimer zt(prof, Zone::PostFx);
      tool::u8* px = (apiActive != 0 && out == gpuPixels[vi].data()) ? gpuPixels[vi].data() : renderer.pixelsMutable();
      tool::applyPostFx(px, ow, oh, *fx);
      out = px;
    }
    return out;
  }

private:
  // Isolamento vale so na vista Scene (vi == 0): o Game continua mostrando a cena toda. Ativo durante renderScene.
  bool renderIsolated_ = false;
  // Mascara de RenderLayers ativa na vista atual (~0ull = todas; nas cameras de jogo vem de CameraComp::layerMask).
  std::uint64_t renderLayerMask_ = ~0ull;
  // true se o objeto fica fora do isolamento ou fora das RenderLayers visiveis nesta camera.
  bool hiddenInView(tool::Entity e) {
    if (renderIsolated_ && hiddenByIsolation(e)) return true;
    if (renderLayerMask_ != ~0ull) {
      const std::uint32_t lid = entityRenderLayer(e);
      if (lid < kMaxRenderLayers && (renderLayerMask_ & (1ull << lid)) == 0) return true;
    }
    return false;
  }

  // Emissao do objeto: cor x intensidade (linear). Vale para todas as partes de um modelo.
  // Sem "Enable emission" o objeto nao emite: nem cor extra nem brilho (bloom).
  static tool::Vec3 emissionOf(const MeshRenderer& mr) { const float k = mr.emissionOn ? mr.emissiveIntensity : 0.f; return {mr.emissive[0] * k, mr.emissive[1] * k, mr.emissive[2] * k}; }
  // Neblina por objeto: sem "Fog" ligado a quantidade fica 0 e o objeto nao recebe neblina.
  static void applyFog(tool::Material& m, const MeshRenderer& mr) {
    m.fogAmount = mr.fogOn ? mr.fogAmount : 0.f;
    m.fogColor = {mr.fogColor[0], mr.fogColor[1], mr.fogColor[2]};
    m.fogStart = mr.fogStart; m.fogEnd = mr.fogEnd;
  }
  // Objetos vizinhos quase sempre usam o mesmo caminho de textura/material: guardamos o ultimo (chave std::string, sem truncar) e o ponteiro resolvido.
  struct AssetMemo { std::string key; bool valid = false; const void* ptr = nullptr; };
  struct MaterialMemo { AssetMemo tex, nm, mat; };
  template <class F> static const void* memoLookup(AssetMemo& memo, const char* key, F&& resolve) {
    if (memo.valid && memo.key == key) return memo.ptr;
    memo.ptr = resolve(); memo.valid = true; memo.key = key;
    return memo.ptr;
  }
  // Amostra uma textura do projeto para o bake CPU do Shader Graph (PNG/JPG/etc via AssetLib).
  shader_graph::V4 sampleProjectTexture(const std::string& rel, float u, float v) {
    const tool::Texture* t = lib.texture(rel);
    if (!t || !t->valid()) return {1.f, 1.f, 1.f, 1.f};
    tool::u8 px[4]{255, 255, 255, 255};
    t->texel(u, v, px);
    return {px[0] / 255.f, px[1] / 255.f, px[2] / 255.f, px[3] / 255.f};
  }
  std::string matRoot_;   // raiz do projeto em string (atualizada em renderScene): evita converter o caminho a cada objeto
  // Material de um MeshRenderer (campos locais + material do projeto + texturas). `highlightSel` realca o objeto selecionado.
  // Fonte unica: o desenho da CPU (renderScene) e o Entity Manager (em_sync.hpp) usam esta funcao, entao os dois desenham igual.
  tool::Material materialFor(tool::Entity e, const MeshRenderer& mr, MaterialMemo& memo, bool highlightSel) {
    tool::Material m{{mr.color[0], mr.color[1], mr.color[2]}, mr.roughness, mr.metallic, mr.castShadow, mr.receiveShadow};
    m.emissive = emissionOf(mr); m.opacity = mr.opacity; applyFog(m, mr);
    // Com material atribuido (e encontrado) ele manda em cor, rugosidade, metalico, emissao e opacidade; sem ele, campos locais.
    const material_asset::MaterialAsset* ma = mr.materialId != 0
        ? static_cast<const material_asset::MaterialAsset*>(memoLookup(memo.mat, mr.materialName(), [&]() -> const void* { return materials.find(matRoot_, mr.materialName()); }))
        : nullptr;
    // Campos avancados locais (normal map, UV, cutoff, dupla face, Blender BSDF); com material encontrado, applyMaterialAsset sobrepoe.
    m.normalStrength = mr.normalStrength; m.doubleSided = mr.doubleSided;
    m.uvTiling[0] = mr.uvTiling[0]; m.uvTiling[1] = mr.uvTiling[1]; m.uvOffset[0] = mr.uvOffset[0]; m.uvOffset[1] = mr.uvOffset[1];
    m.alphaCutoff = mr.alphaCutoff;
    m.shaderMode = mr.shaderMode;
    m.sspEnabled = mr.sspEnabled;
    m.clearcoat = std::clamp(mr.clearcoat, 0.f, 1.f);
    m.transmission = std::clamp(mr.transmission, 0.f, 1.f);
    if (mr.blendMode == 1 && m.alphaCutoff <= 0.f) m.alphaCutoff = 0.5f;
    m.opacity = defaults2d::blendOpacity(mr.blendMode, m.opacity, mr.shape == kSpriteShape);   // sprite mantem o alfa (Q-207e)
    if (mr.shape == kSpriteShape) { m.alphaBlend = true; m.sortOrder = mr.sortOrder; }   // Q-213: passe transparente, alfa da imagem vale
    if (m.transmission > 0.01f && m.opacity >= 0.999f) m.opacity = 0.96f;
    if (ma) { applyMaterialAsset(m, *ma); m.shaderMode = material_asset::shaderModeOf(ma->shader); }
    bool bakedApplied = false;
    if (ma && !ma->shaderGraph.empty()) {
      const fs::path gpath = project.resolve(ma->shaderGraph);
      if (!gpath.empty()) {
        const auto* baked = shaderBakeCache.get(
            gpath.string(), ma->bakeRes, time,
            [this](const std::string& rel) -> const tool::Texture* { return lib.texture(rel); },
            [this](tool::u64 id) { if (apiActive != 0) gpu.forgetTexture(id); });
        if (baked) {
          m.albedoMap = &baked->albedoOpacity;
          m.albedo = {1.f, 1.f, 1.f};
          m.normalMap = baked->hasNormal ? &baked->normal : nullptr;
          m.roughness = baked->avgRoughness;
          m.metallic = baked->avgMetallic;
          m.emissive = emissionOf(mr) + baked->avgEmissive;
          m.opacity = ma->blend == material_asset::Blend::Opaque ? 1.f : baked->avgOpacity;
          bakedApplied = true;
        }
      }
    }
    if (!bakedApplied) {
      if (const char* tex = textureOf(mr, ma); tex[0]) m.albedoMap = static_cast<decltype(m.albedoMap)>(memoLookup(memo.tex, tex, [&]() -> const void* { return lib.textureAsync(tex); }));
      if (const char* nm = ma ? normalMapOf(ma) : mr.normalMapPath(); nm[0]) m.normalMap = static_cast<decltype(m.normalMap)>(memoLookup(memo.nm, nm, [&]() -> const void* { return lib.textureAsync(nm); }));   // normal map (nullptr se nao carregou)
    }
    if (highlightSel && e == selected) m.albedo = m.albedo * 1.25f;
    return m;
  }

  const tool::u8* renderScene(const tool::Camera& cam, int w, int h, bool highlight, int vi, std::size_t gameGridSlot) {
    renderIsolated_ = vi == 0;
    struct IsoGuard { bool& f; ~IsoGuard() { f = false; } } isoGuard{renderIsolated_};
    casterHashFrameValid_ = false;
    renderWorldMatCacheActive_ = true;
    beginWorldMatFrame();   // reaproveita as matrizes do quadro/vista anterior se as VERSOES de Transform/Parent nao mudaram; senao recalcula (em paralelo)
#ifndef NDEBUG
    // Debug: ao fim da vista, as somas por valor devem ser as do inicio (escrita em Transform/Parent no meio do render deixaria o cache velho).
    const ValueSums sumsAtBegin = valueSumsNow();
    struct EndCheck { Editor& ed; ValueSums s0; ~EndCheck() { assert(ed.valueSumsNow() == s0 && "Transform/Parent/MeshRenderer escritos durante renderScene: cache de matrizes/sombras velho"); } } endCheck{*this, sumsAtBegin};
#endif
    struct RenderWorldMatCacheGuard {
      Editor& editor;
      ~RenderWorldMatCacheGuard() { editor.renderWorldMatCacheActive_ = false; }
    } renderWorldMatCacheGuard{*this};
    ZoneTimer prepareTimer(prof, Zone::ScenePrepare);
    ZoneTimer lightsTimer(prof, Zone::ScenePrepLights);   // subzona: ate as assinaturas das sombras
    tool::SoftRenderer& renderer = vi ? rendererGame : rendererScene;   // renderizador e assinatura da vista (0 = Scene, 1 = Game)
    std::vector<tool::Light> lights; tool::Vec3 ambient; int sunIdx = -1;
    // Com skybox ligado, o fundo sai com alfa 0 (o skybox e pintado depois, em renderView). 2D nao usa skybox.
    const float bgAlpha = (skyActive() && !cam.ortho) ? 0.f : 1.f;
    collectLights(lights, ambient, &sunIdx);
    // Light Prism: um unico quadro de iluminacao (luzes, ambiente e cascatas de sombra do sol) para CPU e GPU.
    // As cascatas usam a mesma view/projecao da camera que os renderizadores.
    // Camera 2D (cam.ortho) nao usa sombra, SSAO nem bloom: a configuracao desta vista sai desligada, sem mudar a cena.
    tool::LightingSettings lightCfg = sceneInfo.render.lighting;
    if (cam.ortho) { lightCfg.shadows = false; lightCfg.ssao = false; lightCfg.bloom = false; }
    if (meshStudioView) { lightCfg.shadows = false; lightCfg.rayTracing = false; }   // rig de estudio: sem sombra nem RT da cena
    lightRig.configure(lightCfg);
    std::vector<tool::LightWindow> windows;
    scene.world().eachRead<LightWindowComp, Transform>([&](tool::Entity we, const LightWindowComp& wc, const Transform&) {
      if (!meshStudioView && !scene.world().has<Inactive>(we)) windows.push_back(lightWindowOf(wc, worldMat(we)));   // estudio: sem janelas de luz da cena
    });
    lightRig.setLightWindows(std::move(windows));
    const tool::Mat4 view = tool::Mat4::lookAt(cam.eye, cam.target, cam.up);
    const tool::Mat4 proj = cam.projection(static_cast<tool::f32>(w), static_cast<tool::f32>(h));
    const tool::LightFrame& lf = lightRig.build(lights, ambient, cam.eye, view, proj.m[0][0], proj.m[1][1], cam.nearZ, cam.farZ);
    editor::game_grid::GameGrid* depthGrid = nullptr;
    if (vi == 1 && showGridGame) {
      depthGrid = &gameGrid[std::min<std::size_t>(gameGridSlot, 1u)];
      depthGrid->Sync(cam, h);
    }
    const bool shadows = lf.shadows();
    // "Sleeper" de sombras: se a assinatura do shadow map e igual a do quadro anterior, o renderizador reaproveita os mapas.
    const std::uint64_t sigNow = shadows ? shadowSignature(cam, w, h, lights) : 0;
    if (!shadows) { sigGpuValid = false; sigCpuValid[vi] = false; }   // (renderView tambem usa vi nas assinaturas da GPU)
    // Sombras de pontual/spot: assinatura sem a camera (ver pointShadowSignature). Igual para a GPU e a CPU.
    const bool pointShadows = !lf.shadowLights.empty();
    const std::uint64_t psigNow = pointShadows ? pointShadowSignature(cam, lf) : 0;
    if (!pointShadows) psigCpuValid[vi] = false;
    lightsTimer.stop();
    tool::u64 tris = 0; unsigned draws = 0, casters = 0;
    // Materiais do projeto: o cache le o disco uma vez e confere mudancas 1x por segundo (nunca por objeto/quadro).
    const std::string matRoot = project.root.string();
    { tool::CpuPassScope c(gpuDev.get(), "prep:materials"); materials.poll(matRoot); }
    matRoot_ = matRoot;
    // Resolucao de assets por quadro SEM lookup de string por objeto (ver materialFor/MaterialMemo): vale so dentro desta
    // preparacao de vista (nenhum asset e recarregado no meio dela), entao nao ha resultado velho.
    MaterialMemo memo;
    auto applyLocalSss = [&](tool::Entity e, const MeshRenderer& mr, tool::Material& m) {
      applyLocalSssToMaterial(e, mr, m);
    };
    auto material = [&](tool::Entity e, const MeshRenderer& mr) {
      tool::Material m = materialFor(e, mr, memo, highlight);
      applyLocalSss(e, mr, m);
      return m;
    };
    // Pedacos desenhados por um objeto: um por parte (no de modelo, cada parte com o seu material; a cor editada
    // no inspector sobrepoe o material do arquivo) ou o objeto inteiro (formas e modelos antigos).
    auto pieces = [&](tool::Entity e, const MeshRenderer& mr, auto&& fn) {
      if (mr.shape == 3 && mr.node >= 0) {
        const auto* lm = lib.model(mr.modelPath()); if (!lm) return;
        if (static_cast<size_t>(mr.node) >= lm->data.nodes.size()) return;
        const PartOverrides* po = std::as_const(scene.world()).get<PartOverrides>(e);
        const auto& nodeParts = lm->data.nodes[static_cast<size_t>(mr.node)].parts;
        const bool singlePart = nodeParts.size() == 1;
        for (int pi : nodeParts) {
          if (pi < 0 || static_cast<size_t>(pi) >= lm->data.parts.size()) continue;
          const tool::assets::ModelPart& part = lm->data.parts[static_cast<size_t>(pi)];
          tool::Material m = part.material;
          m.castShadow = mr.castShadow; m.receiveShadow = mr.receiveShadow;
          m.sspEnabled = mr.sspEnabled;
          m.emissive = emissionOf(mr); m.opacity = mr.opacity; applyFog(m, mr);
          const PartOverride* override = nullptr;
          if (po) for (const PartOverride& ov : po->items) if (ov.part == pi) {
            override = &ov;
            m.albedo = {ov.color[0], ov.color[1], ov.color[2]}; m.roughness = ov.roughness; m.metallic = ov.metallic;
          }
          if (override && override->texture[0]) m.albedoMap = lib.texture(override->texture);
          else if (singlePart && mr.textureId != 0) m.albedoMap = lib.texture(mr.texturePath());
          if (singlePart && mr.normalMapId != 0) { m.normalMap = lib.texture(mr.normalMapPath()); m.normalStrength = mr.normalStrength; }
          if (highlight && e == selected) m.albedo = m.albedo * 1.25f;
          applyLocalSss(e, mr, m);
          fn(pickMesh(part.meshRef(), e, cam), m);
        }
        return;
      }
      // Multimaterial por faces (estilo Blender): a malha vira um pedaco por slot, cada um com o material do seu slot.
      // Slot com nome vazio usa o material do proprio objeto. Os pedacos ficam em cache (slotPartsOf).
      if (const MeshSlotsComp* ms = std::as_const(scene.world()).get<MeshSlotsComp>(e); ms && ms->materials.size() > 1) {
        if (const tool::Mesh* base = lodMeshOf(e, mr, cam)) {
          for (const mesh_slots::SlotPart& sp : slotPartsOf(e, pickMesh(*base, e, cam), *ms)) {
            MeshRenderer slotMr = mr;
            if (sp.slot < ms->materials.size() && !ms->materials[sp.slot].empty()) slotMr.setMaterialName(ms->materials[sp.slot]);
            fn(sp.mesh, material(e, slotMr));
          }
        }
        return;
      }
      if (const tool::Mesh* m = lodMeshOf(e, mr, cam)) fn(pickMesh(*m, e, cam), material(e, mr));
    };
    auto makeLeafMats = [](const LightPrism::Rt::FlatBvh& flat, const std::vector<tool::RtTriInfo>& info) {
      std::vector<tool::RtInstInfo> leafMats(flat.triIndex.size());
      for (size_t k = 0; k < flat.triIndex.size(); ++k) {
        const auto& ti = info[flat.triIndex[k]];
        leafMats[k].albedoRough[0] = ti.albedo.x; leafMats[k].albedoRough[1] = ti.albedo.y; leafMats[k].albedoRough[2] = ti.albedo.z; leafMats[k].albedoRough[3] = 0.5f;
        leafMats[k].emissiveMetal[0] = ti.emit.x; leafMats[k].emissiveMetal[1] = ti.emit.y; leafMats[k].emissiveMetal[2] = ti.emit.z; leafMats[k].emissiveMetal[3] = 0.f;
        leafMats[k].layer[0] = ti.dbl;
      }
      return leafMats;
    };
    // Vertices xyz -> xyz0 (formato do buffer da GPU); feito no job para o upload da thread principal virar so copia.
    auto makeVerts4 = [](const LightPrism::Rt::FlatBvh& flat) {
      std::vector<float> v4(flat.verts.size() / 3 * 4, 0.f);
      for (size_t i = 0, n = flat.verts.size() / 3; i < n; ++i) for (int c = 0; c < 3; ++c) v4[i * 4 + c] = flat.verts[i * 3 + c];
      return v4;
    };
    // Atualiza ou refaz a BVH de RT compartilhada entre GPU e CPU.
    // Reusa a arvore com Refit quando a topologia e a mesma (objetos so se moveram), evitando SAH Build a cada quadro.
    // Cenas grandes (> 8k tris) constroem a BVH + ExportFlat em background via std::async mantendo a arvore anterior viva.
    auto syncRtBvh = [&](std::uint64_t sig, bool wantFlat) {
      constexpr std::size_t kMaxRtBvhTris = 300000u;
      constexpr std::size_t kAsyncRtBvhThreshold = 8000u;
      if (rtBvhInFlight_ && rtBvhFuture_.valid() && rtBvhFuture_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        RtBvhAsyncResult res = rtBvhFuture_.get();
        rtBvhInFlight_ = false;
        rtBvhInFlightSig_ = 0;
        // Se um Refit mais novo ja atualizou rtSig_ durante um rebuild de SAH, descarta o rebuild atrasado.
        const bool staleSahRebuild = res.fromSahRefit && res.sig != rtSig_;
        if (!staleSahRebuild) {
          rtBvh_ = std::move(res.bvh);
          rtTris_ = std::move(res.tris);
          rtTriInfo_ = std::move(res.triInfo);
          rtHave_ = rtBvh_ && !rtTris_.empty();
          rtSig_ = res.sig;
          rtTopoSig_ = res.topo;
          rtBuiltTris_ = res.builtTris;
          rtBaseSah_ = res.baseSah;
          rtRefitCount_ = 0;
          lpGpuSentSig_ = 0;
          if (res.refit) { ++rtBvhRefits; if (res.rebuilt) ++rtBvhBuilds; } else ++rtBvhBuilds;
          if (res.hasFlat) {
            rtLastFlat_ = std::move(res.flat);
            rtLastLeafMats_ = std::move(res.leafMats);
            rtLastVerts4_ = std::move(res.verts4);
            rtLastFlatSig_ = res.sig;
            rtLastFlatValid_ = true;
          } else {
            rtLastFlatValid_ = false;
          }
        }
      }
      if (rtBvh_ && sig == rtSig_) return;
      if (rtBvhInFlight_) return;   // mantem a BVH anterior viva ate o build em segundo plano terminar
      const auto tGather = std::chrono::steady_clock::now();
      // Cena grande com algo se movendo: coleta + envio custam ~7 ms (100 mil instancias). Limita a 20 atualizacoes por
      // segundo; o RT (AO/GI/sombras) atrasa no maximo 50 ms atras do objeto, o raster segue em tempo real.
      if (rtHave_ && rtBuiltTris_ > kAsyncRtBvhThreshold && tGather - rtLastGather_ < std::chrono::milliseconds(50)) return;
      rtLastGather_ = tGather;
      // Triangulo local -> mundo, mais a normal geometrica (usado pela coleta completa e pela incremental).
      auto xformTri = [](const tool::Mat4& wm, const RtLocalTri& L, LightPrism::Rt::Triangle& out, LightPrism::Vec3& nrm) {
        const tool::Vec3 a = wm.transformPoint(L.a), b = wm.transformPoint(L.b), c = wm.transformPoint(L.c);
        out = {{a.x, a.y, a.z}, {b.x, b.y, b.z}, {c.x, c.y, c.z}};
        const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
        nrm = {uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
        const float nl = std::sqrt(nrm.x * nrm.x + nrm.y * nrm.y + nrm.z * nrm.z);
        if (nl > 1e-12f) nrm = {nrm.x / nl, nrm.y / nl, nrm.z / nl};
      };
      // Coleta INCREMENTAL: desde a ultima coleta completa so mudaram Transform/Parent (mesmos objetos, malhas, materiais e camadas).
      // Copia os triangulos anteriores e retransforma so as entidades que o cache de matrizes marcou (rtMoved_): com 100 mil
      // instancias e um objeto andando, troca ~20 ms de coleta (pieces/material de todas) por uma copia de ~1 ms.
      bool incremental = !rtMovedAll_ && rtRecsValid_ && rtHave_ && rtBvh_ && rtTris_.size() == rtBuiltTris_ && rtLocalTris_.size() == rtTris_.size();
      if (incremental)
        for (std::size_t k = 0; k < rtGatherKey_.size(); ++k)
          if (k != 1 && k != 2 && rtGatherKey_[k] != rtSigCache_.key[k]) { incremental = false; break; }   // 1, 2 = Transform, Parent
      // Malha editada no lugar (revision++) nao muda componente: os triangulos locais guardados ficaram velhos, coleta completa.
      if (incremental)
        for (const RtSigMesh& sm : rtSigCache_.meshes)
          if (sm.m->revision != sm.revision || sm.m->pos.size() != sm.pos || sm.m->idx.size() != sm.idx) { incremental = false; break; }
      bool rtBvhTruncated = false;
      std::uint64_t topo = 1469598103934665603ull;
      auto mixTopo = [&](std::uint64_t v) { topo ^= v; topo *= 1099511628211ull; };
      const std::uint64_t rtMask = sceneInfo.render.lighting.rtLayerMask;
      if (incremental) {
        // Move em vez de copiar (~21 MB com 100 mil instancias): o Refit devolve os vetores em rtTris_/rtTriInfo_ quando termina.
        rtScratchTris_ = std::move(rtTris_);
        rtScratchTriInfo_ = std::move(rtTriInfo_);
        rtTris_.clear(); rtTriInfo_.clear();
        for (const std::uint32_t d : rtMoved_) {
          if (d >= rtRecOf_.size() || rtRecOf_[d] < 0) continue;   // sem triangulos na BVH (escondido, sem malha, fora da camada)
          const RtRec& r = rtRecs_[static_cast<std::size_t>(rtRecOf_[d])];
          const tool::Mat4 wm = drawMat(tool::Entity{d, r.gen});
          for (std::uint32_t t = r.first; t < r.first + r.count; ++t) xformTri(wm, rtLocalTris_[t], rtScratchTris_[t], rtScratchTriInfo_[t].normal);
        }
        topo = rtTopoSig_;
      } else {
      rtScratchTris_.clear();
      rtScratchTriInfo_.clear();
      // Sem realocar no meio da coleta: a contagem da ultima coleta (ou o teto) serve de estimativa.
      rtScratchTris_.reserve(std::max<std::size_t>(rtBuiltTris_, rtTris_.size()));
      rtScratchTriInfo_.reserve(rtScratchTris_.capacity());
      rtLocalTris_.clear();
      rtLocalTris_.reserve(rtScratchTris_.capacity());
      rtRecs_.clear();
      std::fill(rtRecOf_.begin(), rtRecOf_.end(), -1);
      // Malhas distintas vistas aqui alimentam o conferidor da assinatura por versao (rtSignature): a cena inteira nao e mais varrida so para isso.
      rtSigCache_.meshes.clear();
      const tool::Mesh* lastRtMesh = nullptr;
      std::unordered_set<const tool::Mesh*> seenRtMesh;
      scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
        if (rtBvhTruncated) return;   // teto de triangulos atingido: o resto da cena nao entra, nao adianta visitar
        if (rtScratchTris_.size() >= kMaxRtBvhTris) { rtBvhTruncated = true; return; }
        if (scene.world().has<Inactive>(e) || hiddenInView(e)) return;
        const auto* rl = std::as_const(scene.world()).get<RenderLayerComp>(e);
        const std::uint32_t lid = rl ? std::min<std::uint32_t>(rl->layerId, 63u) : 0u;
        if ((rtMask & (1ull << lid)) == 0ull) return;
        if (const tool::Mesh* sm = meshOf(mr); sm && sm != lastRtMesh) {
          lastRtMesh = sm;
          if (seenRtMesh.insert(sm).second) rtSigCache_.meshes.push_back({sm, sm->revision, sm->pos.size(), sm->idx.size()});
        }
        const tool::Mat4 wm = drawMat(e);   // a BVH precisa dos triangulos ja corrigidos (pivo/eixos)
        const std::size_t recFirst = rtScratchTris_.size();
        struct RecOnExit { Editor& ed; tool::Entity e; std::size_t first; ~RecOnExit() {   // registra a faixa de triangulos desta entidade
          const std::size_t n = ed.rtScratchTris_.size() - first; if (n == 0) return;
          if (ed.rtRecOf_.size() <= e.index) ed.rtRecOf_.resize(static_cast<std::size_t>(e.index) + 1, -1);
          ed.rtRecOf_[e.index] = static_cast<std::int32_t>(ed.rtRecs_.size());
          ed.rtRecs_.push_back({e.generation, static_cast<std::uint32_t>(first), static_cast<std::uint32_t>(n)});
        } } recOnExit{*this, e, recFirst};
        pieces(e, mr, [&](const tool::Mesh& m, const tool::Material& mat) {
          if (rtScratchTris_.size() >= kMaxRtBvhTris) { rtBvhTruncated = true; return; }
          // Identifica a topologia por peca: Refit exige mesmo numero e mesma ordem de triangulos.
          mixTopo(e.index);
          mixTopo(e.generation);
          mixTopo(reinterpret_cast<std::uintptr_t>(&m));
          mixTopo(m.revision);
          mixTopo(m.idx.size());
          for (size_t i = 0; i + 2 < m.idx.size(); i += 3) {
            if (rtScratchTris_.size() >= kMaxRtBvhTris) { rtBvhTruncated = true; break; }
            const tool::u32 i0 = m.idx[i], i1 = m.idx[i + 1], i2 = m.idx[i + 2];
            if (i0 >= m.pos.size() || i1 >= m.pos.size() || i2 >= m.pos.size()) continue;
            rtLocalTris_.push_back({m.pos[i0], m.pos[i1], m.pos[i2]});   // guardado para a coleta incremental
            LightPrism::Rt::Triangle tri; LightPrism::Vec3 nrm;
            xformTri(wm, rtLocalTris_.back(), tri, nrm);
            rtScratchTris_.push_back(tri);
            rtScratchTriInfo_.push_back({{mat.albedo.x, mat.albedo.y, mat.albedo.z}, nrm, {mat.emissive.x, mat.emissive.y, mat.emissive.z}, mat.doubleSided ? 1.f : 0.f});
          }
        });
      });
      if (rtBvhTruncated && !rtBvhTruncWarned_) {
        rtBvhTruncWarned_ = true;
        tool::debug().report("TOOL-W158", tool::Severity::Warning, "RT BVH (Light Prism): a cena passa de 300 mil triangulos; os demais ficaram fora da BVH de CPU");
      }
      rtSigCache_.meshesValid = true;
      rtGatherKey_ = rtSigCache_.key;
      rtRecsValid_ = true;
      }
      // Marcas consumidas (completa ou incremental): o que mudar depois entra na proxima coleta.
      for (const std::uint32_t d : rtMoved_) if (d < rtMovedFlag_.size()) rtMovedFlag_[d] = 0;
      rtMoved_.clear(); rtMovedAll_ = false;
      rt2RecsValid_ = false;   // as marcas de movimento foram consumidas aqui: a coleta incremental de dois niveis nao pode confiar nelas
      if (rtProfOn_) rtProf_.gather += rtMsSince(tGather);
      struct RefitLap { Editor& e; std::chrono::steady_clock::time_point t0; ~RefitLap() { if (e.rtProfOn_) e.rtProf_.refit += rtMsSince(t0); } } refitLap{*this, std::chrono::steady_clock::now()};
      auto launchAsyncBuild = [&](std::vector<LightPrism::Rt::Triangle> trisSnap, std::vector<tool::RtTriInfo> infoSnap,
                                  LightPrism::Rt::BvhBuild mode, bool fromSahRefit) {
        rtBvhInFlightSig_ = sig;
        rtBvhInFlight_ = true;
        rtBvhFuture_ = std::async(std::launch::async,
          [tris = std::move(trisSnap), info = std::move(infoSnap), sig, topo, mode, wantFlat, fromSahRefit, makeLeafMats, makeVerts4]() mutable -> RtBvhAsyncResult {
            RtBvhAsyncResult out;
            out.bvh = std::make_unique<LightPrism::Rt::Bvh>();
            out.bvh->Build(tris, mode);
            out.sig = sig;
            out.topo = topo;
            out.builtTris = tris.size();
            out.baseSah = out.bvh->SahCost();
            out.fromSahRefit = fromSahRefit;
            if (wantFlat) {
              out.flat = LightPrism::Rt::ExportFlat(*out.bvh);
              out.leafMats = makeLeafMats(out.flat, info);
              out.verts4 = makeVerts4(out.flat);
              out.hasFlat = true;
            }
            out.tris = std::move(tris);
            out.triInfo = std::move(info);
            return out;
          });
      };
      const LightPrism::Rt::BvhBuild bvhMode = rtScratchTris_.size() > 80000u ? LightPrism::Rt::BvhBuild::Lbvh : LightPrism::Rt::BvhBuild::BinnedSah;
      const bool refitOk = !devFlags().rtBvhRebuild && rtBvh_ && rtHave_ && !rtScratchTris_.empty() && topo == rtTopoSig_ && rtScratchTris_.size() == rtBuiltTris_;
      if (refitOk && wantFlat && rtScratchTris_.size() > kAsyncRtBvhThreshold) {
        // GPU + cena grande: Refit, ExportFlat e a conversao de vertices rodam em segundo plano; a thread principal so coleta e copia o resultado.
        // A arvore vai para o job (rtBvh_ fica nulo ate ele voltar) e a BVH da GPU anterior segue valendo: o RT atrasa 1 a 3 quadros atras do objeto.
        rtBvhInFlightSig_ = sig;
        rtBvhInFlight_ = true;
        rtBvhFuture_ = std::async(std::launch::async,
          [bvh = std::move(rtBvh_), tris = std::move(rtScratchTris_), info = std::move(rtScratchTriInfo_), sig, topo, bvhMode, baseSah = rtBaseSah_, makeLeafMats, makeVerts4]() mutable -> RtBvhAsyncResult {
            RtBvhAsyncResult out;
            out.bvh = std::move(bvh);
            out.bvh->Refit(tris);
            out.baseSah = baseSah;
            if (out.bvh->SahCost() > 1.35f * baseSah) { out.bvh->Build(tris, bvhMode); out.baseSah = out.bvh->SahCost(); out.rebuilt = true; }
            out.refit = true; out.sig = sig; out.topo = topo; out.builtTris = tris.size();
            out.flat = LightPrism::Rt::ExportFlat(*out.bvh);
            out.leafMats = makeLeafMats(out.flat, info);
            out.verts4 = makeVerts4(out.flat);
            out.hasFlat = true;
            out.tris = std::move(tris);
            out.triInfo = std::move(info);
            return out;
          });
        rtScratchTris_.clear(); rtScratchTriInfo_.clear();   // moved-from: volta a um estado conhecido para a proxima coleta
      } else if (refitOk) {
        rtTris_.swap(rtScratchTris_);
        rtTriInfo_.swap(rtScratchTriInfo_);
        rtLastFlatValid_ = false;
        rtBvh_->Refit(rtTris_);
        ++rtBvhRefits;
        rtSig_ = sig;
        // Refits sucessivos esticam caixas quando objetos cruzam entre si; checa SAH periodicamente para reconstruir.
        if (++rtRefitCount_ >= 8u) {
          rtRefitCount_ = 0;
          if (rtBvh_->SahCost() > 1.35f * rtBaseSah_) {
            if (rtTris_.size() > kAsyncRtBvhThreshold) {
              launchAsyncBuild(rtTris_, rtTriInfo_, bvhMode, true);
            } else {
              rtBvh_->Build(rtTris_, bvhMode);
              rtBaseSah_ = rtBvh_->SahCost();
              ++rtBvhBuilds;
            }
          }
        }
      } else if (rtScratchTris_.empty()) {
        if (!rtBvh_) rtBvh_ = std::make_unique<LightPrism::Rt::Bvh>();
        rtTris_.clear();
        rtTriInfo_.clear();
        rtHave_ = false;
        *rtBvh_ = LightPrism::Rt::Bvh{};
        rtTopoSig_ = 0;
        rtBuiltTris_ = 0;
        rtBaseSah_ = 0.f;
        rtRefitCount_ = 0;
        rtLastFlatValid_ = false;
        rtSig_ = sig;
      } else if (rtScratchTris_.size() > kAsyncRtBvhThreshold) {
        std::vector<LightPrism::Rt::Triangle> trisSnap;
        std::vector<tool::RtTriInfo> infoSnap;
        trisSnap.swap(rtScratchTris_);
        infoSnap.swap(rtScratchTriInfo_);
        launchAsyncBuild(std::move(trisSnap), std::move(infoSnap), bvhMode, false);
      } else {
        if (!rtBvh_) rtBvh_ = std::make_unique<LightPrism::Rt::Bvh>();
        rtTris_.swap(rtScratchTris_);
        rtTriInfo_.swap(rtScratchTriInfo_);
        rtHave_ = true;
        rtBvh_->Build(rtTris_, bvhMode);
        rtTopoSig_ = topo;
        rtBuiltTris_ = rtTris_.size();
        rtBaseSah_ = rtBvh_->SahCost();
        ++rtBvhBuilds;
        rtRefitCount_ = 0;
        rtLastFlatValid_ = false;
        rtSig_ = sig;
      }
    };
    // BVH de dois niveis para o RT da Light Prism na GPU (membros rt2*; doc 74 secao 9). Coleta completa so quando algo alem de
    // Transform/Parent mudou (objeto novo/removido/escondido, material, malha, camada): reaproveita as BLAS por malha e refaz o TLAS.
    // Quando so objetos se moveram: recalcula o registro das instancias marcadas (rtMoved_) e faz Refit do TLAS. Nunca toca nas BLAS.
    auto syncRtTwoLevel = [&](std::uint64_t sig) {
      namespace LPR = LightPrism::Rt;
      constexpr std::size_t kMaxRt2Tris = 6000000u;     // teto de triangulos nas BLAS (vivas + mortas): ~64 B cada = ~380 MB
      constexpr std::size_t kLbvhAbove = 80000u;        // acima disso LBVH (mais rapido de construir), como na BVH achatada
      // Pickup dos BLAS grandes construidos em segundo plano: Commit na thread principal (so aqui mexe no arena) e recoleta para a malha entrar no TLAS.
      for (std::size_t k = 0; k < rt2Pending_.size();) {
        Rt2Pending& p = rt2Pending_[k];
        if (!p.fut.valid() || p.fut.wait_for(std::chrono::seconds(0)) != std::future_status::ready) { ++k; continue; }
        LPR::BlasArena::Built b = p.fut.get();
        auto it = rt2BlasOf_.find(p.mesh);
        if (it != rt2BlasOf_.end()) {
          Rt2Blas& bl = it->second;
          if (bl.id != LPR::BlasArena::kNone) { rt2Arena_.Remove(bl.id); bl.id = LPR::BlasArena::kNone; }
          const std::size_t add = b.flat.verts.size() / 9;
          if (rt2Arena_.TriCount() + add > kMaxRt2Tris) rt2Arena_.Compact();
          if (rt2Arena_.TriCount() + add <= kMaxRt2Tris) {
            bl.id = rt2Arena_.Commit(b);
            if (bl.id != LPR::BlasArena::kNone) { ++blasBuilds; bl.built = true; bl.revision = p.revision; bl.pos = p.pos; bl.idx = p.idx; bl.hash = p.hash; }
          }
        }
        rt2Valid_ = false;   // forca recoleta: a malha pronta entra no TLAS no proximo quadro
        rt2Pending_.erase(rt2Pending_.begin() + static_cast<std::ptrdiff_t>(k));
      }
      if (rt2Valid_ && sig == rt2Sig_) return;
      const auto tGather = std::chrono::steady_clock::now();
      // Mat4 (coluna-maior) -> 3 linhas (3x3 | translacao), o formato de TlInvertAffine/TlWorldBox.
      auto toRows = [](const tool::Mat4& wm, float o2w[12]) {
        for (int r = 0; r < 3; ++r) { for (int c = 0; c < 3; ++c) o2w[r * 4 + c] = wm.m[c][r]; o2w[r * 4 + 3] = wm.m[3][r]; }
      };
      // Calcula w2o/flags da instancia e devolve a caixa de mundo. Matriz singular (escala 0, NaN) = instancia que nao acerta nada
      // (w2o zerado: direcao nula, determinante 0 em todo triangulo) e caixa de um ponto.
      auto place = [&](Rt2Inst& in) {
        bool mirrored = false;
        std::uint32_t fl = in.rec.flags & LPR::kTlDouble;
        if (!LPR::TlInvertAffine(in.o2w, in.rec.w2o, mirrored)) {
          std::fill(in.rec.w2o, in.rec.w2o + 12, 0.f);
          in.rec.flags = fl;
          LPR::Aabb pt; pt.lo = pt.hi = LightPrism::Vec3{in.o2w[3], in.o2w[7], in.o2w[11]};
          return pt;
        }
        if (mirrored) fl |= LPR::kTlMirror;
        in.rec.flags = fl;
        return LPR::TlWorldBox(in.o2w, rt2Arena_.Get(in.blas->id).bounds);
      };
      auto pack = [&](const Rt2Inst& in) {
        LPR::TlInst t = in.rec;
        const LPR::BlasArena::Entry& be = rt2Arena_.Get(in.blas->id);
        t.blasNode = be.nodeOff; t.triOffset = be.triOff;
        return t;
      };
      auto isEmissive = [](const Rt2Inst& in) { return in.rec.emissiveMetal[0] + in.rec.emissiveMetal[1] + in.rec.emissiveMetal[2] > 0.f; };
      auto repack = [&] {
        rt2Gpu_.resize(rt2Inst_.size());
        const std::vector<std::uint32_t>& order = rt2Tlas_.Order();
        for (std::size_t pos = 0; pos < order.size(); ++pos) rt2Gpu_[pos] = pack(rt2Inst_[order[pos]]);
      };
      // Coleta incremental: desde a ultima coleta completa so mudaram Transform/Parent (as outras 15 posicoes da chave iguais) e nenhuma malha foi editada.
      bool incr = rt2Valid_ && rt2RecsValid_ && !rtMovedAll_;
      std::uint8_t structReason = !rt2Valid_ ? 203 : (!rt2RecsValid_ ? 202 : (rtMovedAll_ ? 201 : 255));   // por que o portao caiu (diagnostico do stutter)
      if (incr)
        for (std::size_t k = 0; k < rt2GatherKey_.size(); ++k)
          if (k != 1 && k != 2 && rt2GatherKey_[k] != rtSigCache_.key[k]) { incr = false; structReason = static_cast<std::uint8_t>(k); break; }   // 1, 2 = Transform, Parent
      if (incr)
        for (const RtSigMesh& sm : rtSigCache_.meshes)
          if (sm.m->revision != sm.revision || sm.m->pos.size() != sm.pos || sm.m->idx.size() != sm.idx) { incr = false; structReason = 200; break; }   // malha editada
      if (incr) {
        bool any = false, emMoved = false;
        for (const std::uint32_t d : rtMoved_) {
          if (d >= rt2RecOf_.size() || rt2RecOf_[d] < 0) continue;   // sem instancias (escondido, sem malha, fora da camada)
          const RtRec& r = rt2Recs_[static_cast<std::size_t>(rt2RecOf_[d])];
          const tool::Mat4 wm = drawMat(tool::Entity{d, r.gen});
          for (std::uint32_t ii = r.first; ii < r.first + r.count; ++ii) {
            Rt2Inst& in = rt2Inst_[ii];
            toRows(wm, in.o2w);
            rt2Tlas_.SetBox(ii, place(in));
            rt2Gpu_[rt2Tlas_.PosOf()[ii]] = pack(in);
            any = true;
            if (isEmissive(in)) emMoved = true;
          }
        }
        for (const std::uint32_t d : rtMoved_) if (d < rtMovedFlag_.size()) rtMovedFlag_[d] = 0;
        rtMoved_.clear(); rtMovedAll_ = false;
        if (any) {
          // Rebuild por movimento (cena dinamica): LBVH e O(N) e barato vs BinnedSah. So vale quando este caminho incremental roda; com
          // vetores de movimento (gpuMotion) ligados, rtMovedAll_ forca a coleta completa todo quadro e isto nao e tomado (medido, Q-243).
          if (rt2Tlas_.Refit()) { rt2Tlas_.Rebuild(LPR::BvhBuild::Lbvh); repack(); ++tlasBuilds; ++tlasBuildSah; }   // Refit repetido esticou as caixas: reconstroi
          else ++tlasRefits;
          if (emMoved) rt2EmDirty_ = true;
        }
        rt2Sig_ = sig;
        if (rtProfOn_) rtProf_.refit += rtMsSince(tGather);
        return;
      }

      // Coleta completa.
      ++rtStructCollects_; rtStructReasonLast_ = structReason;   // diagnostico: o portao incremental caiu; structReason diz por que (qual chave churnou todo quadro)
      ++rt2Epoch_;
      rt2Inst_.clear(); rt2Recs_.clear(); rt2Emissive_.clear();
      std::fill(rt2RecOf_.begin(), rt2RecOf_.end(), -1);
      rtSigCache_.meshes.clear();
      std::unordered_set<const tool::Mesh*> sigMeshes;
      auto noteSigMesh = [&](const tool::Mesh* m) { if (m && sigMeshes.insert(m).second) rtSigCache_.meshes.push_back({m, m->revision, m->pos.size(), m->idx.size()}); };
      auto meshHash = [](const tool::Mesh& m) {
        std::uint64_t h = 1469598103934665603ull;
        auto mix = [&](std::uint64_t v) { h ^= v; h *= 1099511628211ull; };
        const std::size_t np = m.pos.size(), ni = m.idx.size(), sp = std::max<std::size_t>(1, np / 64), si = std::max<std::size_t>(1, ni / 64);
        for (std::size_t i = 0; i < np; i += sp) { std::uint32_t b[3]; std::memcpy(b, &m.pos[i], 12); mix(b[0]); mix(b[1]); mix(b[2]); }
        for (std::size_t i = 0; i < ni; i += si) mix(m.idx[i]);
        return h;
      };
      std::vector<const tool::Mesh*> todo;   // malhas sem BLAS valida (nova, revision nova ou conteudo diferente)
      const tool::Mesh* lastMesh = nullptr; Rt2Blas* lastBlas = nullptr;
      rt2Inst_.reserve(std::max<std::size_t>(rt2Inst_.capacity(), 1024u));
      const std::uint64_t rtMask = sceneInfo.render.lighting.rtLayerMask;
      scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
        if (scene.world().has<Inactive>(e) || hiddenInView(e)) return;
        const auto* rl = std::as_const(scene.world()).get<RenderLayerComp>(e);
        const std::uint32_t lid = rl ? std::min<std::uint32_t>(rl->layerId, 63u) : 0u;
        if ((rtMask & (1ull << lid)) == 0ull) return;
        noteSigMesh(meshOf(mr));
        bool wmReady = false; tool::Mat4 wm{};
        const std::size_t recFirst = rt2Inst_.size();
        pieces(e, mr, [&](const tool::Mesh& m, const tool::Material& mat) {
          if (m.idx.size() < 3) return;
          Rt2Blas* b = lastBlas;
          if (&m != lastMesh) {
            b = &rt2BlasOf_[&m];
            if (b->seen != rt2Epoch_) {
              b->seen = rt2Epoch_;
              noteSigMesh(&m);
              if (!b->built || b->revision != m.revision || b->pos != m.pos.size() || b->idx != m.idx.size() || b->hash != meshHash(m)) todo.push_back(&m);
            }
            lastMesh = &m; lastBlas = b;
          }
          if (!wmReady) { wm = drawMat(e); wmReady = true; }   // a BVH precisa da matriz ja corrigida (pivo/eixos)
          Rt2Inst in;
          in.blas = b;
          toRows(wm, in.o2w);
          const tool::Vec3 tm = giTextureMean(mat.albedoMap);
          in.rec.albedoRough[0] = std::clamp(mat.albedo.x * tm.x, 0.f, 0.95f);
          in.rec.albedoRough[1] = std::clamp(mat.albedo.y * tm.y, 0.f, 0.95f);
          in.rec.albedoRough[2] = std::clamp(mat.albedo.z * tm.z, 0.f, 0.95f);
          in.rec.albedoRough[3] = 0.5f;
          in.rec.emissiveMetal[0] = mat.emissive.x; in.rec.emissiveMetal[1] = mat.emissive.y; in.rec.emissiveMetal[2] = mat.emissive.z;
          in.rec.flags = mat.doubleSided ? LPR::kTlDouble : 0u;
          rt2Inst_.push_back(in);
        });
        const std::size_t n = rt2Inst_.size() - recFirst;
        if (n == 0) return;
        if (rt2RecOf_.size() <= e.index) rt2RecOf_.resize(static_cast<std::size_t>(e.index) + 1, -1);
        rt2RecOf_[e.index] = static_cast<std::int32_t>(rt2Recs_.size());
        rt2Recs_.push_back({e.generation, static_cast<std::uint32_t>(recFirst), static_cast<std::uint32_t>(n)});
      });
      // Extrai os triangulos de uma malha para o formato do BVH (compartilhado pelo build sincrono e pelo assincrono).
      auto extractTris = [](const tool::Mesh& m) {
        std::vector<LPR::Triangle> tris;
        tris.reserve(m.idx.size() / 3);
        for (std::size_t i = 0; i + 2 < m.idx.size(); i += 3) {
          const tool::u32 i0 = m.idx[i], i1 = m.idx[i + 1], i2 = m.idx[i + 2];
          if (i0 >= m.pos.size() || i1 >= m.pos.size() || i2 >= m.pos.size()) continue;
          const tool::Vec3 a = m.pos[i0], bb = m.pos[i1], c = m.pos[i2];
          tris.push_back({{a.x, a.y, a.z}, {bb.x, bb.y, bb.z}, {c.x, c.y, c.z}});
        }
        return tris;
      };
      bool needFilter = false;
      // BLAS novas ou editadas: a malha grande (> rt2AsyncTris_) constroi em segundo plano (nao trava o quadro no join); as pequenas constroem agora, em paralelo.
      std::vector<std::size_t> todoSync; todoSync.reserve(todo.size());
      for (std::size_t k = 0; k < todo.size(); ++k) {
        const tool::Mesh& m = *todo[k];
        if (std::any_of(rt2Pending_.begin(), rt2Pending_.end(), [&](const Rt2Pending& p) { return p.mesh == &m; })) { needFilter = true; continue; }   // ja em construcao: fica fora deste quadro
        if (m.idx.size() / 3 > rt2AsyncTris_) {
          Rt2Pending p; p.mesh = &m; p.revision = m.revision; p.pos = m.pos.size(); p.idx = m.idx.size(); p.hash = meshHash(m);
          const auto mode = (m.idx.size() / 3) > kLbvhAbove ? LPR::BvhBuild::Lbvh : LPR::BvhBuild::BinnedSah;
          p.fut = std::async(std::launch::async, [tris = extractTris(m), mode]() mutable { return LPR::BlasArena::Prepare(tris, mode); });
          rt2Pending_.push_back(std::move(p));
          needFilter = true;   // as instancias desta malha ficam fora ate o Commit no pickup
          continue;
        }
        todoSync.push_back(k);
      }
      std::vector<LPR::BlasArena::Built> built(todoSync.size());
      tool::parallelFor(todoSync.size(), 1, [&](std::size_t b0, std::size_t b1) {
        for (std::size_t j = b0; j < b1; ++j) {
          auto tris = extractTris(*todo[todoSync[j]]);
          built[j] = LPR::BlasArena::Prepare(tris, tris.size() > kLbvhAbove ? LPR::BvhBuild::Lbvh : LPR::BvhBuild::BinnedSah);
        }
      });
      for (std::size_t j = 0; j < todoSync.size(); ++j) {
        const tool::Mesh& m = *todo[todoSync[j]];
        Rt2Blas& b = rt2BlasOf_[&m];
        if (b.id != LPR::BlasArena::kNone) { rt2Arena_.Remove(b.id); b.id = LPR::BlasArena::kNone; }
        const std::size_t add = built[j].flat.verts.size() / 9;
        if (rt2Arena_.TriCount() + add > kMaxRt2Tris) rt2Arena_.Compact();   // so as mortas saem; compactar sobe tudo, mas so quando o teto aperta
        if (rt2Arena_.TriCount() + add > kMaxRt2Tris) {
          b.built = false; needFilter = true;   // sem orcamento: as instancias dessa malha ficam fora ate sobrar espaco
          if (!rt2BudgetWarned_) {
            rt2BudgetWarned_ = true;
            tool::debug().report("TOOL-W159", tool::Severity::Warning, "RT BVH de dois niveis (Light Prism): as BLAS passam de 6 milhoes de triangulos; as malhas que nao couberam ficaram fora do RT");
          }
          continue;
        }
        b.id = rt2Arena_.Commit(built[j]);
        if (b.id != LPR::BlasArena::kNone) ++blasBuilds; else needFilter = true;
        b.built = true; b.revision = m.revision; b.pos = m.pos.size(); b.idx = m.idx.size(); b.hash = meshHash(m);
      }
      // Malhas que sumiram da cena (ou que esta coleta nao viu) saem da arena; cada coleta completa revisita todas as instancias.
      for (auto it = rt2BlasOf_.begin(); it != rt2BlasOf_.end();) {
        if (it->second.seen != rt2Epoch_) { if (it->second.id != LPR::BlasArena::kNone) rt2Arena_.Remove(it->second.id); it = rt2BlasOf_.erase(it); }
        else ++it;
      }
      // Instancias de malha sem BLAS (vazia ou fora do orcamento) saem, e as faixas por entidade se ajustam.
      if (needFilter) {
        std::size_t w = 0;
        for (RtRec& r : rt2Recs_) {
          const std::uint32_t first = r.first, count = r.count;
          r.first = static_cast<std::uint32_t>(w);
          for (std::uint32_t ii = first; ii < first + count; ++ii)
            if (rt2Inst_[ii].blas->id != LPR::BlasArena::kNone) { if (w != ii) rt2Inst_[w] = rt2Inst_[ii]; ++w; }
          r.count = static_cast<std::uint32_t>(w) - r.first;
        }
        rt2Inst_.resize(w);
      }
      std::vector<LPR::Aabb> boxes(rt2Inst_.size());
      for (std::size_t ii = 0; ii < rt2Inst_.size(); ++ii) {
        boxes[ii] = place(rt2Inst_[ii]);
        if (isEmissive(rt2Inst_[ii])) rt2Emissive_.push_back(static_cast<std::uint32_t>(ii));
      }
      // Recoleta de cena ja valida (churn dinamico, ex.: Inactive/material/structuralEpoch subindo versao) usa LBVH (O(N), ~ms) no lugar de
      // BinnedSah (recursivo, ate ~1.4 s): quando a coleta completa repete, o custo de reconstrucao domina e a qualidade de travessia do SAH
      // nao compensa. So a 1a coleta (fria: rt2Valid_ falso) e as cenas enormes (> kLbvhAbove) usam SAH/LBVH como antes.
      rt2Tlas_.Build(boxes, (rt2Valid_ || rt2Inst_.size() > kLbvhAbove) ? LPR::BvhBuild::Lbvh : LPR::BvhBuild::BinnedSah);
      ++tlasBuilds; ++tlasBuildStruct;   // coleta completa: o conjunto de instancias mudou (auditoria P0)
      repack();
      rt2EmDirty_ = true;
      rtSigCache_.meshesValid = true;
      rt2GatherKey_ = rtSigCache_.key;
      rt2RecsValid_ = true; rtRecsValid_ = false;   // as marcas consumidas aqui nao servem mais a coleta incremental da BVH achatada
      for (const std::uint32_t d : rtMoved_) if (d < rtMovedFlag_.size()) rtMovedFlag_[d] = 0;
      rtMoved_.clear(); rtMovedAll_ = false;
      rt2Valid_ = true; rt2Sig_ = sig;
      if (rtProfOn_) rtProf_.gather += rtMsSince(tGather);
    };
    // Emissores (triangulos com emissao, em mundo) para a amostragem direta de luz do GI, a partir das instancias emissivas.
    auto rt2Emitters = [&]() {
      std::vector<tool::RtEmTri> em;
      constexpr std::size_t kMaxEm = 300000u;
      const std::vector<float>& v4 = rt2Arena_.Verts4();
      for (const std::uint32_t ii : rt2Emissive_) {
        const Rt2Inst& in = rt2Inst_[ii];
        const LightPrism::Rt::BlasArena::Entry& be = rt2Arena_.Get(in.blas->id);
        for (std::uint32_t k = 0; k < be.triCount && em.size() < kMaxEm; ++k) {
          const float* p = &v4[static_cast<std::size_t>(be.triOff + k) * 12];
          float w[3][3];
          for (int vtx = 0; vtx < 3; ++vtx)
            for (int r = 0; r < 3; ++r) w[vtx][r] = in.o2w[r * 4 + 0] * p[vtx * 4 + 0] + in.o2w[r * 4 + 1] * p[vtx * 4 + 1] + in.o2w[r * 4 + 2] * p[vtx * 4 + 2] + in.o2w[r * 4 + 3];
          tool::RtEmTri t{};
          for (int c = 0; c < 3; ++c) { t.v0[c] = w[0][c]; t.e1[c] = w[1][c] - w[0][c]; t.e2[c] = w[2][c] - w[0][c]; t.emis[c] = in.rec.emissiveMetal[c]; }
          em.push_back(t);
        }
      }
      return em;
    };
    // Frustum culling: pula objetos fora da visao. Oclusao: pula objetos inteiramente atras de objetos grandes
    // (so camera em perspectiva; ver tool/render/occlusion.hpp). Objeto que projeta sombra nunca e pulado.
    const bool doCull = sceneInfo.render.frustumCull;
    const std::array<tool::Vec4, 6> planes = doCull ? framePlanes(cam, w, h) : std::array<tool::Vec4, 6>{};
    // Fonte de verdade do frustum POR OBJETO: com o culling GPU ativo (renderer GpuRenderer, passe opaco) a CPU nao refaz
    // o teste em skipCulled; os planos continuam servindo ao pre-filtro de oclusores e ao culling de chunks.
    if (apiActive != 0) gpu.setGpuCulling(gpuCullEnabled);
    const bool objFrustumOnCpu = doCull && (gpuCullKeepCpuFrustum || !(apiActive != 0 && gpuCullEnabled && gpu.gpuCullActive()));
    gpuFrustumActive = doCull && !objFrustumOnCpu;
    // --gpu-motion: cena persistente na GPU. Regrava (O(N), so quando algo ESTRUTURAL muda: criacao/destruicao, troca de malha/material,
    // Transform/Parent editados, selecao) e, nos quadros estaveis, so envia o tempo uniforme. As entidades que entram ficam marcadas
    // em gpuDriven_ e os lacos por objeto abaixo (oclusao e lista de desenho) as pulam, ou sao pulados por inteiro quando todas entraram.
    // Espelho planar na cena: apenas o proprio objeto espelho fica em gpuCpuList_/emCpuList_ (drawMirror), mantendo --gpu-motion e EntityManager ativos!
    tool::CpuPassScope motionCpu(gpuDev.get(), "prep:gpu motion");   // medidor do preparo (spikes.log)
    if (gpuMotion && apiActive != 0 && gpu.persistentSupported()) {
      const auto& cw = std::as_const(scene.world());
      const std::array<std::uint64_t, 9> key = {cw.structuralEpoch(), cw.epochOf<MeshRenderer>() ^ (cw.epochOf<PlanarMirrorComp>() * 0x9E3779B97F4A7C15ull), playing ? 0ull : cw.epochOf<Transform>(), cw.epochOf<Parent>(), cw.epochOf<MoverComp>(),
                                                cw.epochOf<Inactive>(), (static_cast<std::uint64_t>(selected.index) << 32) | selected.generation,
                                                highlight ? 1ull : 0ull, static_cast<std::uint64_t>(vi)};
      if (!gpuMotionKeyValid_ || key != gpuMotionKey_ || (gpuMotionLive_ && !gpu.persistentReady())) {
        std::vector<tool::GpuRenderer::PersistentItem> items;
        items.reserve(cw.count<MeshRenderer>());
        gpuCpuList_.clear();
        // Quem a cena persistente ainda NAO cobre fica na lista da CPU: translucidos, espelhos planares, selecionado em destaque, quem projeta sombra
        // (o passe de sombras so le os Draw da CPU) e quem emite (passe de emissao/bloom). O resto vai para a GPU.
        const bool shadowPasses = shadows || !lf.shadowLights.empty();
        scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform& tr) {
          if (cw.has<Inactive>(e) || hiddenInView(e)) return;
          const tool::Vec3 em = emissionOf(mr);
          if (mr.opacity < 1.f || mr.shape == kSpriteShape || cw.has<PlanarMirrorComp>(e) || cw.has<MeshImportFix>(e) || (highlight && e == selected) || (mr.castShadow && shadowPasses) || em.x > 0.f || em.y > 0.f || em.z > 0.f) { gpuCpuList_.push_back(e); return; }
          tool::Mat4 wm = worldMat(e);
          float motion[4] = {0.f, 0.f, 0.f, 0.f};
          if (const MoverComp* mv = cw.get<MoverComp>(e)) {
            // A matriz grava a posicao BASE (o Transform pode ter sido movido pela CPU antes da cena persistente existir). Supoe pai sem
            // rotacao/escala (ECScall), como no teste "test ecs".
            for (int k = 0; k < 3; ++k) wm.m[3][k] += mv->base[k] - tr.pos[k];
            motion[0] = mv->amp; motion[1] = mv->freq; motion[2] = mv->phase; motion[3] = mv->t;
          }
          bool any = false;
          pieces(e, mr, [&](const tool::Mesh& m, const tool::Material& mat) {
            tool::GpuRenderer::PersistentItem it;
            it.mesh = &m; it.world = wm; it.mat = mat;
            std::memcpy(it.motion, motion, sizeof motion);
            items.push_back(std::move(it));
            any = true;
          });
          if (!any) gpuCpuList_.push_back(e);
        });
        const bool ok = !items.empty() && gpu.setPersistentScene(items);
        if (!ok) {   // nada na GPU: a CPU desenha tudo pelo caminho de sempre
          gpuCpuList_.clear(); gpuMotionBuildFailed_ = true;
        } else gpuMotionBuildFailed_ = false;
        gpuMotionKey_ = key; gpuMotionKeyValid_ = true; ++gpuMotionBuilds_;
      }
      gpu.setPersistentTime(static_cast<float>(gpuMotionTime_));
      gpuMotionLive_ = gpu.persistentReady() && !gpuMotionBuildFailed_;
    } else gpuMotionLive_ = false;
    motionCpu.stop();
    { tool::CpuPassScope c(gpuDev.get(), "prep:sss table"); rebuildSssProfileTable(); }
    // Entity Manager (EM2): em Vulkan/D3D12 ele e o dono das instancias opacas. Sincroniza so o que mudou (por versao, O(1) com cena parada),
    // e o GpuRenderer faz scatter, culling por frustum + tamanho + LOD em compute e draw indireto. A vista Scene com isolamento ativo desenha a
    // cena filtrada pela CPU (o EM tem todos os objetos). OpenGL, modo CPU, --gpu-motion e TOOL_EM=0 ficam no caminho da lista da CPU.
    // Teleporte pedido desde o ultimo quadro: vale so para esta vista (o sync incremental consome as mudancas na primeira); zera tambem a CPU.
    emTeleport_ = motionTeleport_; motionTeleport_ = false;
    if (emTeleport_) gpu.resetMotionObjects();
    emLive_ = false;
    { tool::CpuPassScope c(gpuDev.get(), "prep:region streaming"); updateRegionStreaming(cam.eye); }
    lib.pollTextures();   // texturas decodificadas em segundo plano entram aqui, antes do EM e da GI
    tool::CpuPassScope emCpu(gpuDev.get(), "prep:entity manager");
    if (apiActive != 0) {
      if (!gpuMotion && !emFailed_ && emWantedByUser() && gpu.entityManagerSupported() && !(renderIsolated_ && scene.world().alive(isolatedRoot))) {
        // Vetores de movimento: um "quadro" do EM por rodada de vistas (Scene = 0 antes de Game = 1; se so uma vista desenha, cada chamada
        // e um quadro). advanceMotion vem ANTES do sync: as matrizes que mudarem agora guardam a de antes como "anterior".
        if (emStore_) { if (vi <= emMotionLastVi_) emStore_->advanceMotion(); emMotionLastVi_ = vi; }
        emSyncScene();
        emLive_ = true;
        tool::render::EmCullSettings ecs;
        if (const auto emd = std::as_const(scene.world()).denseView<EntityManagerTag>(); emd.n > 0) { ecs.minPixels = emd.data[0].minPixels; ecs.lodPixels1 = emd.data[0].lodPixels1; ecs.lodPixels2 = emd.data[0].lodPixels2; }
        ecs.lodHeightScale = 1.f / std::max(0.25f, renderScaleNow());
        ecs.frustum = doCull;
        ecs.ignoreCullDist = sceneInfo.render.lighting.ssr ? sceneInfo.render.lighting.ssrIgnoreCullDist : 0.f;
        ecs.layerMask = renderLayerMask_;
        std::array<LayerLodThresholds, kMaxRenderLayers> th{};
        projSettings.renderLayers.fillGpuThresholds(th);
        for (std::size_t li = 0; li < kMaxRenderLayers; ++li) {
          ecs.layerLod[li][0] = th[li].lod1Dist; ecs.layerLod[li][1] = th[li].lod2Dist; ecs.layerLod[li][2] = th[li].cullDist; ecs.layerLod[li][3] = th[li].dissolveHighDist;
        }
        if (simplifyFar) {
          const float d1 = std::max(1.f, simplifyDistance);
          const float d2 = d1 + (1.f - std::clamp(simplifyAmount, 0.f, 0.9f)) * 40.f;
          const float d3 = d2 + 20.f;
          ecs.lodPixels1 = std::max(ecs.lodPixels1, 24.f + simplifyAmount * 48.f);
          ecs.lodPixels2 = std::max(ecs.lodPixels2, 8.f + simplifyAmount * 24.f);
          for (std::size_t li = 0; li < kMaxRenderLayers; ++li) {
            ecs.layerLod[li][0] = std::min(ecs.layerLod[li][0], d1);
            ecs.layerLod[li][1] = std::min(ecs.layerLod[li][1], d2);
            ecs.layerLod[li][3] = std::min(ecs.layerLod[li][3], d3);
          }
        }
        gpu.setEntityCullSettings(ecs);
        gpu.setEntityManager(emStore_.get());
      } else gpu.setEntityManager(nullptr);
    }
    emCpu.stop();
    // Modo de oclusao do quadro (RenderSettings::occlusionMode): "gpu" = HiZ no compute de culling (precisa de GPU ativa com culling
    // GPU, camera em perspectiva); "cpu" = buffer por software (teste e medicao); "off". "gpu" sem suporte cai em "cpu".
    // A mesma interface para os dois: quem decide se o objeto aparece e o teste conservador de esfera/caixa contra os oclusores
    // (so opacos, raio projetado >= 8 px); a CPU o aplica em skipCulled, a GPU no compute (gpu.setGpuOcclusion).
    // Cena pequena (menos de kOcclusionMinObjects renderizaveis): sem oclusao. Montar o buffer/HiZ custa mais do que ele
    // economiza (medido com 2 objetos: HiZ = 0,49 ms de GPU e ~10 draws a mais por quadro para nao esconder nada).
    static constexpr std::size_t kOcclusionMinObjects = 64;
    const std::size_t occTotalRenderables = std::as_const(scene.world()).storageCount<MeshRenderer>() + (emStore_ ? emStore_->size() : 0u);
    const bool occWorth = occTotalRenderables >= kOcclusionMinObjects;   // O(1) (inclui proxies de VoxelChunk e CrowdMass no EM)
    // Com o Entity Manager na vista, o Hi-Z na GPU (EmOcclusionCS) roda direto no EM; a oclusao por CPU fica desligada.
    const bool occWanted = sceneInfo.render.occlusionCull && sceneInfo.render.occlusionMode != "off" && !cam.ortho && !gpuMotionLive_ && occWorth;
    const bool occGpu = occWanted && sceneInfo.render.occlusionMode == "gpu" && apiActive != 0 && gpu.gpuOcclusionAvailable() && (gpu.gpuCullActive() || emLive_);
    const bool occCpu = occWanted && !occGpu && !emLive_ && (apiActive == 0 || sceneInfo.render.occlusionMode == "cpu");
    occlusionModeUsed = occGpu ? "gpu" : (occCpu ? "cpu" : "off");
    if (!sceneInfo.render.occlusionCull || sceneInfo.render.occlusionMode == "off") lastOcclusionOffReason_ = "disabled_setting";
    else if (cam.ortho) lastOcclusionOffReason_ = "ortho_camera";
    else if (gpuMotionLive_) lastOcclusionOffReason_ = "gpu_motion";
    else if (!occWorth) lastOcclusionOffReason_ = "too_few_objects";
    else if (!occGpu && !occCpu) lastOcclusionOffReason_ = "not_supported";
    else lastOcclusionOffReason_ = "ok";
    // Buffer de oclusao do quadro. Fica inativo (sem begin) se a oclusao estiver desligada ou for feita na GPU.
    tool::render::OcclusionBuffer occ;
    if (occCpu) {   // cena persistente valendo: sem buffer de oclusao na CPU (a GPU recorta por frustum)
      ZoneTimer occlusionTimer(prof, Zone::ScenePrepOcclusion);
      // Oclusores: triangulos de todos os objetos visiveis. Malhas muito densas ficam de fora (custo por quadro).
      // Oclusor com raio projetado menor que isto (em pixels) nao esconde nada util: nao entra no buffer. Com
      // milhares de objetos pequenos, rasterizar todos custava ~25 ms por quadro. Erra so para o lado seguro
      // (menos oclusao, nunca esconder algo visivel): a distancia usada e a do centro menos o raio.
      constexpr float kOccluderMinPx = 8.f;
      const float tanHalfFov = std::tan(0.5f * cam.fovY);
      const tool::Mat4 occVp = proj * view;
      occ.begin(static_cast<tool::u32>(w), static_cast<tool::u32>(h), occVp);
      scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
        if ((scene.world().has<Inactive>(e) || hiddenInView(e))) return;
        const tool::Mesh* m = lodMeshOf(e, mr, cam);
        if (!m || m->idx.size() / 3 > tool::render::kOccluderMaxTris) return;   // limite unico definido em occlusion.hpp
        const tool::Mat4 wm = worldMat(e);
        // Esfera envolvente no mundo: serve para o frustum e para o tamanho projetado.
        const Bounds b = meshBounds(*m);
        const float sc = std::max({std::hypot(wm.m[0][0], wm.m[0][1], wm.m[0][2]), std::hypot(wm.m[1][0], wm.m[1][1], wm.m[1][2]), std::hypot(wm.m[2][0], wm.m[2][1], wm.m[2][2])});
        const tool::Vec3 c = wm.transformPoint(b.center); const float r = b.radius * sc;
        // Oclusor totalmente fora de um plano do frustum projeta fora da tela: nao esconde nada visivel. Pula.
        if (doCull) for (const tool::Vec4& p : planes) if (p.x * c.x + p.y * c.y + p.z * c.z + p.w < -r) return;
        // Tamanho projetado: raio * (metade da altura) / (tan(fov/2) * distancia). Pequeno demais: pula.
        const float ex = c.x - cam.eye.x, ey = c.y - cam.eye.y, ez = c.z - cam.eye.z;
        const float dist = std::sqrt(ex * ex + ey * ey + ez * ez) - r;
        if (dist <= cam.nearZ || r * (0.5f * static_cast<float>(h)) / (tanHalfFov * dist) < kOccluderMinPx) return;
        for (size_t i = 0; i + 2 < m->idx.size(); i += 3) {
          // Dois triangulos de uma face (a,b,c)+(a,c,d), como em Mesh::cube e Mesh::plane, viram um quad.
          if (i + 5 < m->idx.size() && m->idx[i + 3] == m->idx[i] && m->idx[i + 4] == m->idx[i + 2]) {
            occ.addQuad(wm.transformPoint(m->pos[m->idx[i]]), wm.transformPoint(m->pos[m->idx[i + 1]]), wm.transformPoint(m->pos[m->idx[i + 2]]), wm.transformPoint(m->pos[m->idx[i + 5]]));
            i += 3;
            continue;
          }
          occ.addTriangle(wm.transformPoint(m->pos[m->idx[i]]), wm.transformPoint(m->pos[m->idx[i + 1]]), wm.transformPoint(m->pos[m->idx[i + 2]]));
        }
      });
    }
    // Direcao em que a luz do sol viaja (a mesma usada pela LightPrism para montar as cascatas).
    tool::Vec3 sunTravel{0.f, -1.f, 0.f};
    for (const tool::Light& l : lights) if (l.type == tool::LightType::Directional) { sunTravel = tool::normalize(l.direction); break; }
    const tool::LightingSettings& shadowCfg = sceneInfo.render.lighting;
    // Objeto entra na lista de sombras do sol so se cair numa fatia: a coluna de cada cascata e infinita na direcao da
    // luz (o casterExtension fica nela), entao basta a distancia do centro ate o eixo da cascata. Alem de shadowDistance
    // (mais o casterExtension), nao projeta sombra em nada visivel e nao entra.
    auto sunShadowNeeded = [&](const tool::Vec3& c, float r) -> bool {
      if (!shadows) return false;
      if (shadowCfg.shadowDistance > 0.f) {
        const float dx = c.x - cam.eye.x, dy = c.y - cam.eye.y, dz = c.z - cam.eye.z;
        if (std::sqrt(dx * dx + dy * dy + dz * dz) - r > shadowCfg.shadowDistance + shadowCfg.casterExtension) return false;
      }
      for (tool::u32 k = 0; k < lf.csm.gpu.cascadeCount; ++k) {
        const auto& sc0 = lf.csm.sphereCenter[k];
        const float dx = c.x - sc0.x, dy = c.y - sc0.y, dz = c.z - sc0.z;
        const float t = dx * sunTravel.x + dy * sunTravel.y + dz * sunTravel.z;
        const float px = dx - t * sunTravel.x, py = dy - t * sunTravel.y, pz = dz - t * sunTravel.z;
        if (std::sqrt(px * px + py * py + pz * pz) <= lf.csm.sphereRadius[k] + r) return true;
      }
      return false;
    };
    auto skipCulled = [&](tool::Entity e, const tool::Mesh& m, const MeshRenderer& mr) -> bool {
      // Sombras de pontual/spot: quem projeta continua sempre desenhado (sem culling para essas sombras).
      if (!lf.shadowLights.empty() && mr.castShadow) return false;
      const bool sunCaster = shadows && mr.castShadow;
      if (!(objFrustumOnCpu || occ.active()) && !sunCaster) return false;
      const Bounds b = meshBounds(m); const tool::Mat4 wm = worldMat(e);
      const float sc = std::max({std::hypot(wm.m[0][0], wm.m[0][1], wm.m[0][2]), std::hypot(wm.m[1][0], wm.m[1][1], wm.m[1][2]), std::hypot(wm.m[2][0], wm.m[2][1], wm.m[2][2])});
      const tool::Vec3 c = wm.transformPoint(b.center); const float r = b.radius * sc;
      // Quem projeta sombra numa fatia do sol fica na lista (o passe de sombra precisa dele), mesmo fora da camera.
      if (sunCaster && sunShadowNeeded(c, r)) return false;
      if (!(objFrustumOnCpu || occ.active())) return false;
      if (objFrustumOnCpu) for (const tool::Vec4& p : planes) if (p.x * c.x + p.y * c.y + p.z * c.z + p.w < -r) { ++prof.counters.culled; return true; }
      if (occ.active()) {
        // Caixa do tamanho da esfera (contem a esfera, entao "escondida" aqui vale para o objeto inteiro).
        tool::Vec3 box[8]; int k = 0;
        for (float x : {-r, r}) for (float y : {-r, r}) for (float z : {-r, r}) box[k++] = c + tool::Vec3{x, y, z};
        if (occ.hidden(box)) { ++prof.counters.culled; ++prof.counters.culledOcc; return true; }
      }
      return false;
    };
    auto count = [&](const tool::Mesh& m, const tool::Material& mat) { tris += m.idx.size() / 3; ++draws; if (shadows && mat.castShadow) ++casters; };
    // Chunks de blocos: uma malha por tipo de bloco, desenhada uma vez. Culling pela esfera do chunk.
    auto drawChunks = [&](auto& target) {
      // Indice da grade: chunk alinhado a um multiplo do seu tamanho tem vizinhos (para o culling de borda).
      std::map<std::array<int, 3>, const VoxelChunk*> grid;
      scene.world().eachRead<VoxelChunk>([&](tool::Entity ce, const VoxelChunk& vc) {
        if ((scene.world().has<Inactive>(ce) || hiddenInView(ce))) return;
        const tool::Mat4 wm = worldMat(ce);
        const float s = vc.cell * kChunkSize;
        const float px = wm.m[3][0] / s, py = wm.m[3][1] / s, pz = wm.m[3][2] / s;
        const int gx = static_cast<int>(std::lround(px)), gy = static_cast<int>(std::lround(py)), gz = static_cast<int>(std::lround(pz));
        if (std::fabs(px - gx) < 1e-3f && std::fabs(py - gy) < 1e-3f && std::fabs(pz - gz) < 1e-3f) grid[{gx, gy, gz}] = &vc;
      });
      scene.world().eachRead<VoxelChunk>([&](tool::Entity ce, const VoxelChunk& vc) {
        if ((scene.world().has<Inactive>(ce) || hiddenInView(ce))) return;
        const tool::Mat4 wm = worldMat(ce);
        const float s = vc.cell * kChunkSize;
        const int gx = static_cast<int>(std::lround(wm.m[3][0] / s)), gy = static_cast<int>(std::lround(wm.m[3][1] / s)), gz = static_cast<int>(std::lround(wm.m[3][2] / s));
        auto neighborAt = [&](int dx, int dy, int dz) -> const VoxelChunk* { auto it = grid.find({gx + dx, gy + dy, gz + dz}); return it == grid.end() ? nullptr : it->second; };
        const ChunkNeighbors nb = {neighborAt(1, 0, 0), neighborAt(-1, 0, 0), neighborAt(0, 1, 0), neighborAt(0, -1, 0), neighborAt(0, 0, 1), neighborAt(0, 0, -1)};
        if (doCull) {
          const float half = vc.cell * kChunkSize * 0.5f, r = half * 1.7321f;   // meia diagonal do chunk
          const tool::Vec3 c = wm.transformPoint({half, half, half});
          // Chunk de bloco projeta sombra (material com castShadow): se cai numa fatia do sol, fica mesmo fora da camera.
          if (!(shadows && sunShadowNeeded(c, r)))
            for (const tool::Vec4& p : planes) if (p.x * c.x + p.y * c.y + p.z * c.z + p.w < -r) { ++prof.counters.culled; return; }
        }
        ChunkMeshes& cm = chunkMeshesOf(ce, vc, nb);
        for (int t = 1; t < kBlockTypes; ++t) {
          const tool::Mesh& m = cm.byType[t]; if (m.idx.empty()) continue;
          const tool::Material mat{{vc.palette[t][0], vc.palette[t][1], vc.palette[t][2]}, 0.8f, 0.f, true, true};
          count(m, mat); target.draw(m, wm, mat);
        }
      });
    };
    prepareTimer.stop();
    ++prof.counters.views; prof.counters.pixels += static_cast<tool::u64>(w) * static_cast<tool::u64>(h);
    if (apiActive != 0) {
      ZoneTimer gpuTimer(prof, Zone::GpuRender);
      // Protecao: se a GPU reportar erros em quadros seguidos (ex.: memoria esgotada, driver instavel), volta para a CPU
      // em vez de congelar o editor com milhares de mensagens. O motivo fica em Settings > Graphics e no Console.
      tool::CpuPassScope preCpu(gpuDev.get(), "cpu:before begin");
      const size_t errBefore = tool::debug().count(tool::Severity::Error);
      if (glCtx) SDL_GL_MakeCurrent(gpuWin, glCtx);
      struct Release { Editor& e; ~Release() { if (e.glCtx && e.gpuWin) SDL_GL_MakeCurrent(e.gpuWin, nullptr); } } release{*this};
      const tool::rhi::DrawStats gpuViewBefore = gpuDev->frameStats();
      { tool::CpuPassScope cs(gpuDev.get(), "cpu:targets"); gpu.resize(static_cast<tool::u32>(w), static_cast<tool::u32>(h)); }
      // FSR 1: so quando a cena renderiza menor que o tamanho final pedido (render scale < 1). Escala 1.0 = caminho de sempre.
      if (sceneInfo.render.fsr1 && !gpu.fsr1Available() && !fsrUnavailableWarned) {   // aviso UMA vez: o upscale de software segue valendo
        fsrUnavailableWarned = true;
        tool::debug().report("TOOL-W144", tool::Severity::Warning, "FSR 1 desligado: " + (gpu.fsr1Why().empty() ? std::string("sem suporte neste backend") : gpu.fsr1Why()));
      }
      const bool fsrWant = fsr1Usable() && (fsrOutW > w || fsrOutH > h);
      if (sceneInfo.render.fsr4 && !fsr4Native() && !fsr4NoteShown) {   // sem backend FFX nesta API: o FSR 4 vale como FSR 1 (aviso uma vez)
        fsr4NoteShown = true;
        tool::debug().report("TOOL-W145", tool::Severity::Warning, "FSR 4 escolhido, mas esta API nao tem o upscaler FFX (so Vulkan com GPU compativel): usando FSR 1 na escala do modo de qualidade.");
      }
      gpu.setFsr1(fsrWant, sceneInfo.render.fsrSharpness, static_cast<tool::u32>(fsrOutW), static_cast<tool::u32>(fsrOutH));
      gpu.setFsr4Wanted(sceneInfo.render.fsr4 && fsr4Native());   // jitter, velocidade e FFX so nesse caso; o renderer confere o resto (render menor que a saida)
      gpu.setGpuOcclusion(occGpu);   // HiZ no compute de culling (so vale se o culling GPU rodar no quadro)
      if (meshStudioView) gpu.setIndirectProbe(false, LightPrism::Ibl::Sh9{}, 0.f);   // sem sonda de reflexo da cena (a proxima vista Scene escolhe a dela)
      else if (!probeBaking_) { tool::CpuPassScope cs(gpuDev.get(), "cpu:probe"); selectActiveProbe(cam.eye); }   // sonda mais proxima da camera (so envia a GPU quando troca)
      // Cena 2D usa a cor de fundo da cena; 3D mantem a cor escura de antes.
      const tool::Vec3 clearGpu = sceneInfo.twoD ? tool::Vec3{sceneInfo.background[0], sceneInfo.background[1], sceneInfo.background[2]} : tool::Vec3{0.02f, 0.025f, 0.035f};
      // Vetores de movimento: cada vista (0 = Scene, 1 = Game) guarda o proprio viewProj anterior. O alvo de velocidade so existe com
      // consumidor; enquanto o passo 6 (acumulacao temporal do RT, FSR 4) nao existe, TOOL_MOTION_VECTORS=1 liga so para teste/medicao.
      gpu.setMotionView(vi);
      gpu.setMotionVectorsWanted(devFlags().motionVectors);
      preCpu.stop();
      { tool::CpuPassScope cpuBegin(gpuDev.get(), "cpu:begin"); gpu.begin(cam, clearGpu, bgAlpha); }
      // Light Prism GPU BVH: sobe a BVH da cena para a GPU quando o usuario escolhe Light Prism (1), Hibrido (3) ou Auto sem DXR.
      // Quando DXR/Auto esta ativo com GI, extrai apenas os triangulos emissores (RtEmTri) sem construir a BVH completa na CPU.
      {
        const tool::LightingSettings& lset = sceneInfo.render.lighting;
        const bool anyRtFx = lset.rayTracing && (lset.rtShadows || lset.rtLocalShadows || lset.rtReflections || lset.rtGi || lset.rtAo);
        const bool hasDxr = gpuDev && gpuDev->supportsRayTracing() && gpu.rtReflectionsReady();
        const bool wantDdgi2Bvh = !sceneInfo.twoD && lset.probeGi && gpu.ddgi2Available();
        const bool dxrOnlyGi = !wantDdgi2Bvh && anyRtFx && lset.rtGi && (lset.rtBackend == 2 || (lset.rtBackend == 0 && hasDxr));
        const bool wantLpGpu = anyRtFx && !dxrOnlyGi && (lset.rtBackend == 1 || lset.rtBackend == 3 || (lset.rtBackend == 0 && !hasDxr));
        const bool wantLpTwoLevelOnly = wantDdgi2Bvh && !(wantLpGpu && gpu.rtLightPrismReady());
        if (dxrOnlyGi) {
          ZoneTimer bvhTimer(prof, Zone::RtBvh);
          tool::CpuPassScope bvhCpu(gpuDev.get(), "cpu:rt emitters");
          const std::uint64_t sig = rtSignature(true);
          if (!lpEmSentValid_ || lpEmSentSig_ != sig) {
            constexpr std::size_t kMaxRtEmitters = 300000u;
            std::vector<tool::RtEmTri> em;
            const std::uint64_t rtMask = lset.rtLayerMask;
            scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
              if (em.size() >= kMaxRtEmitters || scene.world().has<Inactive>(e) || hiddenInView(e)) return;
              const auto* rl = std::as_const(scene.world()).get<RenderLayerComp>(e);
              const std::uint32_t lid = rl ? std::min<std::uint32_t>(rl->layerId, 63u) : 0u;
              if ((rtMask & (1ull << lid)) == 0ull) return;
              bool wmReady = false;
              tool::Mat4 wm{};
              pieces(e, mr, [&](const tool::Mesh& m, const tool::Material& mat) {
                if (em.size() >= kMaxRtEmitters) return;
                if (mat.emissive.x + mat.emissive.y + mat.emissive.z <= 0.f) return;
                if (!wmReady) { wm = drawMat(e); wmReady = true; }
                for (size_t i = 0; i + 2 < m.idx.size(); i += 3) {
                  if (em.size() >= kMaxRtEmitters) break;
                  const tool::u32 i0 = m.idx[i], i1 = m.idx[i + 1], i2 = m.idx[i + 2];
                  if (i0 >= m.pos.size() || i1 >= m.pos.size() || i2 >= m.pos.size()) continue;
                  const tool::Vec3 a = wm.transformPoint(m.pos[i0]), b = wm.transformPoint(m.pos[i1]), c = wm.transformPoint(m.pos[i2]);
                  tool::RtEmTri t{};
                  t.v0[0] = a.x; t.v0[1] = a.y; t.v0[2] = a.z;
                  t.e1[0] = b.x - a.x; t.e1[1] = b.y - a.y; t.e1[2] = b.z - a.z;
                  t.e2[0] = c.x - a.x; t.e2[1] = c.y - a.y; t.e2[2] = c.z - a.z;
                  t.emis[0] = mat.emissive.x; t.emis[1] = mat.emissive.y; t.emis[2] = mat.emissive.z;
                  em.push_back(t);
                }
              });
            });
            gpu.setLightPrismEmitters(std::move(em), sig);
            lpEmSentSig_ = sig;
            lpEmSentValid_ = true;
          }
        } else if ((wantLpGpu && gpu.rtLightPrismReady()) || wantDdgi2Bvh) {
          ZoneTimer bvhTimer(prof, Zone::RtBvh);
          tool::CpuPassScope bvhCpu(gpuDev.get(), "cpu:rt bvh");
          auto tp = std::chrono::steady_clock::now();
          const std::uint64_t sig = rtSignature();
          if (rtProfOn_) { rtProf_.sig += rtMsSince(tp); }
          if (!rtFlat_ || wantLpTwoLevelOnly) {
            // Dois niveis (padrao): BLAS por malha + TLAS por instancia. Por quadro so sobem o TLAS e as instancias (e a BLAS nova, se houver).
            syncRtTwoLevel(sig);
            if (rtProfOn_) tp = std::chrono::steady_clock::now();
            if (rt2SentSig_ != rt2Sig_) {
              tool::GpuRenderer::LpTwoLevelUpload up;
              up.blasNodes = rt2Arena_.Nodes().data(); up.blasNodeCount = rt2Arena_.Nodes().size();
              up.blasVerts4 = rt2Arena_.Verts4().data(); up.blasTriCount = rt2Arena_.TriCount();
              up.blasGen = rt2Arena_.Gen(); up.blasDirtyNode = rt2Arena_.DirtyNodeFrom(); up.blasDirtyTri = rt2Arena_.DirtyTriFrom();
              up.tlasNodes = rt2Tlas_.Nodes().data(); up.tlasNodeCount = rt2Tlas_.Nodes().size();
              up.inst = rt2Gpu_.data(); up.instCount = rt2Gpu_.size();
              if (gpu.setLightPrismTwoLevel(up, rt2Sig_)) {
                rt2Arena_.ClearDirty();
                if (rt2EmDirty_) { gpu.setLightPrismEmitters(rt2Emitters(), rt2Sig_); rt2EmDirty_ = false; }
                rt2SentSig_ = rt2Sig_; lpGpuSentSig_ = 0;
                lpEmSentSig_ = rt2Sig_; lpEmSentValid_ = true;
              }
              if (rtProfOn_) rtProf_.upload += rtMsSince(tp);
            }
          } else {
            syncRtBvh(sig, true);
          }
          if (rtProfOn_) tp = std::chrono::steady_clock::now();
          // O resultado plano de um job pode chegar no mesmo quadro em que o proximo job leva a arvore (rtBvh_ nulo): com o objeto
          // andando todo quadro isso era SEMPRE, e a GPU nunca recebia nada. Por isso o resultado plano pronto basta para enviar.
          const bool flatReady = !wantLpTwoLevelOnly && rtFlat_ && rtLastFlatValid_ && rtLastFlatSig_ == rtSig_;
          if (!wantLpTwoLevelOnly && rtFlat_ && lpGpuSentSig_ != rtSig_ && (flatReady || (rtHave_ && rtBvh_))) {
            rt2SentSig_ = 0;   // a GPU passa a ter o formato plano: voltar ao de dois niveis reenvia tudo
            if (flatReady) {
              gpu.setLightPrismBvh(rtLastFlat_, rtLastLeafMats_, rtSig_, &rtLastVerts4_);
              rtLastFlat_ = LightPrism::Rt::FlatBvh{};
              rtLastLeafMats_.clear();
              rtLastVerts4_.clear();
              rtLastFlatValid_ = false;
            } else {
              const LightPrism::Rt::FlatBvh flat = LightPrism::Rt::ExportFlat(*rtBvh_);
              const std::vector<tool::RtInstInfo> leafMats = makeLeafMats(flat, rtTriInfo_);
              if (rtProfOn_) { rtProf_.flat += rtMsSince(tp); tp = std::chrono::steady_clock::now(); }
              gpu.setLightPrismBvh(flat, leafMats, rtSig_);
            }
            if (rtProfOn_) rtProf_.upload += rtMsSince(tp);
            lpGpuSentSig_ = rtSig_;
            lpEmSentSig_ = rtSig_;
            lpEmSentValid_ = true;
          }
          if (rtProfOn_ && ++rtProf_.n == 120) {
            std::fprintf(stderr, "RTPROF por quadro (ms): hash %.2f, coleta %.2f, refit/build %.2f, ExportFlat+leaf %.2f, upload %.2f\n", rtProf_.sig / 120, rtProf_.gather / 120, rtProf_.refit / 120, rtProf_.flat / 120, rtProf_.upload / 120);
            rtProf_ = {};
          }
        }
      }
      if (meshStudioView) gpu.suspendProbeGi();   // sem GI da cena neste quadro; a grade fica guardada para a Scene
      else giSync(cam, vi, sunIdx >= 0 ? &lights[static_cast<std::size_t>(sunIdx)] : nullptr, ambient);
      // Cache de sombra por cascata (matriz + chave dos casters sem camera): vale tambem com a camera andando.
      tool::CpuPassScope recCpu(gpuDev.get(), "cpu:lighting to end");
      if (!gpu.setLighting(lightRig, view, proj, shadows, shadows ? shadowContentKey(cam, lights) : 0u, static_cast<int>(vi))) {
        // Light Prism nao conseguiu montar a iluminacao na GPU: a CPU desenha este quadro e os seguintes.
        const std::string why = gpu.lastError();
        fallbackToCpu("Software (CPU) - " + why);
      } else {
        if (shadows) { sigGpu = sigNow; sigGpuValid = true; if (gpu.shadowPassSkipped()) ++prof.counters.shadowReused; }
        if (depthGrid) {
          for (std::size_t i = 0; i < editor::game_grid::kBatchCount; ++i) {
            const tool::Mesh& mesh = depthGrid->MeshAt(i);
            if (!mesh.idx.empty()) gpu.draw(mesh, {}, editor::game_grid::GameGrid::MaterialAt(i));
          }
        }
        {
          ZoneTimer drawListTimer(prof, Zone::DrawList);
          tool::CpuPassScope listCpu(gpuDev.get(), "cpu:draw list");
          auto drawEntity = [&](tool::Entity e, const MeshRenderer& mr) {
            gpu.setMotionKey((static_cast<std::uint64_t>(e.generation) << 32 | e.index) + 1u);   // matriz anterior por entidade (so com consumidor de velocidade)
            pieces(e, mr, [&](const tool::Mesh& m, const tool::Material& mat) { if (skipCulled(e, m, mr)) return; count(m, mat); if (const PlanarMirrorComp* pm = scene.world().get<PlanarMirrorComp>(e)) gpu.drawMirror(m, drawMat(e), mat, mirrorSettingsOf(*pm)); else gpu.draw(m, drawMat(e), mat); });
          };
          if (gpuMotionLive_) {
            // Cena persistente valendo: a CPU so percorre a lista dos que a GPU nao cobre (poucos), nao as N entidades.
            const auto& cw2 = std::as_const(scene.world());
            for (const tool::Entity e : gpuCpuList_) {
              if (!cw2.alive(e) || cw2.has<Inactive>(e) || hiddenInView(e)) continue;
              if (const MeshRenderer* mr = cw2.get<MeshRenderer>(e)) drawEntity(e, *mr);
            }
          } else if (emLive_) {
            // Entity Manager valendo: a CPU nao percorre as N entidades. So desenha o que o EM nao cobre (translucidos, emissivos, selecionado,
            // nos de modelo) e, enquanto a sombra ainda e da CPU (EM3), manda so a sombra de quem projeta (o opaco e o prepasso saem da GPU).
            const auto& cw2 = std::as_const(scene.world());
            for (const tool::Entity e : emCpuList_) {
              if (!cw2.alive(e) || cw2.has<Inactive>(e) || hiddenInView(e)) continue;
              if (const MeshRenderer* mr = cw2.get<MeshRenderer>(e)) drawEntity(e, *mr);
            }
            // EM3: sombras dos proxies do Entity Manager rodam 100% na GPU (sem emShadowList_ na CPU).
            if ((shadows || !lf.shadowLights.empty()) && !gpu.entityManagerShadowsSupported()) {
              tool::Material shadowOnlyMat{};
              shadowOnlyMat.castShadow = true;
              for (const tool::Entity e : emShadowList_) {
                if (!cw2.alive(e) || cw2.has<Inactive>(e) || hiddenInView(e)) continue;
                if (const MeshRenderer* mr = cw2.get<MeshRenderer>(e)) {
                  if (mr->shape != 3 || mr->node < 0) {
                    if (const tool::Mesh* m = lodMeshOf(e, *mr, cam)) {
                      const tool::Mesh& pm = pickMesh(*m, e, cam);
                      if (!skipCulled(e, pm, *mr)) gpu.drawShadowOnly(pm, drawMat(e), shadowOnlyMat);
                    }
                  } else {
                    pieces(e, *mr, [&](const tool::Mesh& m, const tool::Material& mat) { if (skipCulled(e, m, *mr)) return; gpu.drawShadowOnly(m, drawMat(e), mat); });
                  }
                }
              }
            }
          } else scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
            if ((scene.world().has<Inactive>(e) || hiddenInView(e))) return;
            drawEntity(e, mr);
          });
          gpu.setMotionKey(0);   // chunks, sondas e particulas nao tem velocidade de objeto
          if (!emLive_) drawChunks(gpu);
          drawGiDebugProbes(cam, tool::Frustum::fromViewProj(proj * view));
        }
        { tool::CpuPassScope cs(gpuDev.get(), "cpu:fx"); submitFx(cam); }   // particulas v2: quads do frame, desenhados pelo passe de particulas do GpuRenderer
        // Skybox na GPU (passe de tela cheia no GpuRenderer). Se o backend nao tem o passe, renderView aplica o da CPU.
        if (!meshStudioView) skyOnGpu_[vi] = false;   // Mesh Editor nao mexe no estado do ceu da Scene (mesmo indice de vista)
        // TOOL_SKY_CPU: forca o skybox antigo da CPU (comparacao A/B de imagem e de tempo com o da GPU).
        if (skyActive() && !cam.ortho && gpu.skyboxAvailable() && !devFlags().skyCpu) {
          tool::CpuPassScope skyCpu(gpuDev.get(), "cpu:sky");
          tool::SkyboxDraw sd;
          for (int i = 0; i < 4; ++i) sd.solid[i] = sceneInfo.sky.solid[i];
          for (size_t i = 0; i < 6; ++i) if (sceneInfo.sky.face[i][0]) sd.faces[i] = lib.texture(sceneInfo.sky.face[i]);   // cache no AssetLib
          skyOnGpu_[vi] = gpu.drawSkybox(sd);
        }
        // Bloom: o da cena, ou o da sonda (com peso) quando a camera esta dentro de uma sonda que ligou o bloom.
        const bool probeBloom = probeBloomW_ > 1e-3f && !cam.ortho;
        const float sceneBloom = sceneInfo.render.lighting.bloom ? sceneInfo.render.lighting.bloomStrength : 0.f;
        // Forca do bloom da sonda: a da cena quando ela esta ligada, senao 0.5 (sem controle proprio; so o liga/desliga da sonda).
        const float bloomStr = probeBloom ? std::max(sceneBloom, 0.5f * probeBloomW_) : sceneInfo.render.lighting.bloomStrength;
        gpu.setBloom((sceneInfo.render.lighting.bloom || probeBloom) && !cam.ortho, sceneInfo.render.lighting.bloomThreshold, bloomStr);   // camera 2D: sem bloom
        { auto fog = sceneInfo.render.aerialFog; if (meshStudioView) fog.enabled = false; gpu.setAerialFog(fog); }   // estudio: sem neblina da cena
        gpu.setSssPrismatic(sssCurve.enabled && !cam.ortho,
                            {sssCurve.shadow.x, sssCurve.shadow.y, sssCurve.shadow.z},
                            {sssCurve.neutral.x, sssCurve.neutral.y, sssCurve.neutral.z},
                            {sssCurve.highlight.x, sssCurve.highlight.y, sssCurve.highlight.z},
                            sssCurve.wrap, sssCurve.strength);
        bool anyVisiblePhysicalSss = false;
        if (anyPhysicalSss_) {
          const auto& cw2 = std::as_const(scene.world());
          for (const tool::Entity pe : physicalSssEntities_) {
            if (!cw2.alive(pe) || cw2.has<Inactive>(pe) || cw2.dormantAt(pe.index) || hiddenInView(pe)) continue;
            const MeshRenderer* pmr = cw2.get<MeshRenderer>(pe);
            const SssLocalComp* psl = cw2.get<SssLocalComp>(pe);
            if (!pmr || !pmr->sspEnabled || !psl) continue;
            anyVisiblePhysicalSss = true;
            const tool::Vec3 sc{psl->curve.scatterColor[0], psl->curve.scatterColor[1], psl->curve.scatterColor[2]};
            const float rad = psl->curve.radius;
            const tool::Mat4 wm = drawMat(pe);
            const auto* fx = cw2.get<MeshImportFix>(pe);
            const bool dbl = pmr->doubleSided || (fx && (fx->flip[0] * fx->flip[1] * fx->flip[2] < 0.f));
            if (pmr->shape == 3 && pmr->node >= 0) {
              const auto* lm = lib.model(pmr->modelPath());
              if (lm && static_cast<size_t>(pmr->node) < lm->data.nodes.size()) {
                for (int pi : lm->data.nodes[static_cast<size_t>(pmr->node)].parts) {
                  if (pi < 0 || static_cast<size_t>(pi) >= lm->data.parts.size()) continue;
                  const tool::Mesh& m = pickMesh(lm->data.parts[static_cast<size_t>(pi)].meshRef(), pe, cam);
                  if (!skipCulled(pe, m, *pmr)) gpu.drawSssMask(m, wm, sc, rad, dbl);
                }
              }
            } else if (const tool::Mesh* base = lodMeshOf(pe, *pmr, cam)) {
              const tool::Mesh& m = pickMesh(*base, pe, cam);
              if (!skipCulled(pe, m, *pmr)) gpu.drawSssMask(m, wm, sc, rad, dbl);
            }
          }
        }
        gpu.setSssProfiles(sssProfileTable_.data(), sssProfileCount_, anyVisiblePhysicalSss);
        gpu.setFxaa(aaMode == 1);
        gpu.setTextureFilter(sceneInfo.render.textureFilter);
        // Pos-processamento na GPU: so se o ceu tambem ja foi desenhado la (o da CPU entra DEPOIS do pos-processamento no caminho da CPU).
        gpu.setPostFx((pendingFx_ && gpuPostPossible() && (skyOnGpu_[vi] || !skyActive() || cam.ortho)) ? *pendingFx_ : tool::PostFx{});
        { tool::CpuPassScope cpuEnd(gpuDev.get(), "cpu:end (total)"); gpu.end(); }
        recCpu.stop();
        tool::CpuPassScope postCpu(gpuDev.get(), "cpu:after end");
        gpuPostDone_ = gpu.postFxApplied();
        if (emLive_) {
          if (gpu.entityManagerFailed()) {   // a GPU nao conseguiu sincronizar o EM: este quadro saiu sem os objetos dele; volta ao caminho da CPU
            emFailed_ = true;
            tool::debug().report("TOOL-W148", tool::Severity::Warning, "Entity Manager: falha ao sincronizar com a GPU; usando a lista da CPU");
          }
          draws += gpu.entityDraws();
        }
        // Tamanho da imagem que a GPU entrega: com o FSR 1 ativo e a ampliada (fsrOutW x fsrOutH); senao o tamanho de render.
        const int ow = gpu.fsr1Active() ? fsrOutW : w, oh = gpu.fsr1Active() ? fsrOutH : h;
        auto viewStats = gpu.renderStats();
        const tool::rhi::DrawStats deviceStats = tool::rhi::drawStatsDelta(gpuDev->frameStats(), gpuViewBefore);
        viewStats.backendDrawCalls = deviceStats.draws;
        viewStats.backendTriangles = deviceStats.triangles;
        viewStats.backendBufferUploads = deviceStats.bufferUploads;
        viewStats.backendPipelineSwitches = deviceStats.pipelineSwitches;
        viewStats.backendSubmitCount = deviceStats.submitCount;
        viewStats.backendFlushCount = deviceStats.flushCount;
        renderFrameStats.views[static_cast<std::size_t>(vi)] = viewStats;
        lastGpuViewTex = {};
        if (canZeroCopyView(vi) && !gpu.outputTexture().isNull()) {
          // Escopo 02 (Zero-Copy Viewport): entrega a textura RHI direto para a UI Diligent, pulando readbackAsync e upload CPU.
          if (tool::debug().count(tool::Severity::Error) > errBefore) {
            if (++gpuBadFrames >= 5) fallbackToCpu("Software (CPU) - the GPU reported errors in several frames in a row (see Console)");
          } else gpuBadFrames = 0;
          if (apiActive != 0) {
            prof.counters.tris += tris; prof.counters.draws += draws; prof.counters.shadowCasters += casters;
            viewOutW = ow; viewOutH = oh;
            lastGpuViewTex = gpu.outputTexture();
            // O backend de UI compartilha o mesmo IDevice/IDeviceContext: CommitShaderResources com TRANSITION ja insere a barreira, e present() faz o flush unico do quadro.
            return nullptr;
          }
        }
        if (skipGpuReadback && apiActive != 0 && !renderViewHasCpuPost_ && !softScaling() && (!skyActive() || skyOnGpu_[vi]) && !gpu.outputTexture().isNull()) {
          // Benchmark sem leitura de pixels: pula readbackAsync e flush mid-frame (present faz o envio unico) sem cair na CPU.
          if (tool::debug().count(tool::Severity::Error) > errBefore) {
            if (++gpuBadFrames >= 5) fallbackToCpu("Software (CPU) - the GPU reported errors in several frames in a row (see Console)");
          } else gpuBadFrames = 0;
          if (apiActive != 0) {
            prof.counters.tris += tris; prof.counters.draws += draws; prof.counters.shadowCasters += casters;
            viewOutW = ow; viewOutH = oh;
            return nullptr;
          }
        }
        tool::u32 rw = 0, rh = 0;
        if (const char* why = zeroCopyBlocker(vi); why != zcWhyLogged_[vi]) {   // ponteiros de literais: igual = mesmo motivo
          zcWhyLogged_[vi] = why;
          tool::logInfo(std::string(vi ? "Game" : "Scene") + " view: GPU readback in use, zero-copy off: " + (why ? why : "none (benchmark path)"));
        }
        // Leitura sem esperar a GPU: o quadro lido pode ser de 1 ou 2 quadros atras (ver readTextureAsync).
        int rd = 0;
        {
          ZoneTimer readbackTimer(prof, Zone::GpuReadback);
          rd = gpu.readbackAsync(vi, gpuPixels[vi], rw, rh);
        }
        bool newPixels = rd == 1;
        if (rd == 1) { gpuPixW[vi] = static_cast<int>(rw); gpuPixH[vi] = static_cast<int>(rh); }
        if (tool::debug().count(tool::Severity::Error) > errBefore) {
          if (++gpuBadFrames >= 5) fallbackToCpu("Software (CPU) - the GPU reported errors in several frames in a row (see Console)");
        } else gpuBadFrames = 0;
        // Resize: a leitura assincrona ainda traz o quadro do tamanho antigo. Antes isso caia na rasterizacao da CPU a cada passo
        // do arrasto (163 ms/quadro medido em --bench-resize = o "congelamento"). Agora reamostra o ultimo quadro da GPU (vizinho
        // mais proximo, ~1 ms) ate chegar o quadro do tamanho novo, 1 ou 2 quadros depois.
        if (rd >= 0 && !gpuPixels[vi].empty() && gpuPixW[vi] > 0 && gpuPixH[vi] > 0 && (gpuPixW[vi] != ow || gpuPixH[vi] != oh)
            && gpuPixels[vi].size() == static_cast<size_t>(gpuPixW[vi]) * static_cast<size_t>(gpuPixH[vi]) * 4) {
          const int sw = gpuPixW[vi], sh = gpuPixH[vi];
          gpuScaled.resize(static_cast<size_t>(ow) * static_cast<size_t>(oh) * 4);
          const tool::u32* src = reinterpret_cast<const tool::u32*>(gpuPixels[vi].data());
          tool::u32* dst = reinterpret_cast<tool::u32*>(gpuScaled.data());
          for (int y = 0; y < oh; ++y) {
            const tool::u32* srow = src + static_cast<size_t>(y * sh / oh) * static_cast<size_t>(sw);
            for (int x = 0; x < ow; ++x) *dst++ = srow[x * sw / ow];
          }
          gpuPixels[vi].swap(gpuScaled);
          gpuPixW[vi] = ow; gpuPixH[vi] = oh;
          if (!newPixels) { gpuPixSerial_[vi] = viewSerial; viewStale_ = true; if (viewStaleRetries_ < 4) { ++viewStaleRetries_; idleFrames = 0; requestFrame(); } }   // so mudou de tamanho: precisa subir, sem refazer ceu/pos
        }
        const bool haveFrame = rd >= 0 && gpuPixW[vi] == ow && gpuPixH[vi] == oh && !gpuPixels[vi].empty();
        if (apiActive != 0 && haveFrame) {
          if (devFlags().dump) { // depuracao: media de brilho do quadro (para comparar APIs sem olhar a tela)
            const auto& gp = gpuPixels[vi];
            unsigned long long sum = 0; for (size_t i = 0; i < gp.size(); i += 4) sum += gp[i] + gp[i + 1] + gp[i + 2];
            std::fprintf(stderr, "GPU frame mean brightness: %.1f\n", static_cast<double>(sum) / (static_cast<double>(gp.size()) / 4.0 * 3.0));
          }
          prof.counters.tris += tris; prof.counters.draws += draws; prof.counters.shadowCasters += casters;
          viewOutW = ow; viewOutH = oh;   // tamanho real do buffer (renderView usa para sky e pos-processamento)
          if (newPixels) { gpuPixSerial_[vi] = viewSerial; viewStaleRetries_ = 0; }
          else { viewStale_ = true; viewSerial = gpuPixSerial_[vi]; if (viewStaleRetries_ < 4) { ++viewStaleRetries_; idleFrames = 0; requestFrame(); } }
          return gpuPixels[vi].data();
        }
        // Sem quadro da GPU ainda (primeiros quadros ou tamanho mudou): este quadro sai pela CPU e a API continua.
        if (apiActive != 0 && rd < 0) fallbackToCpu("Software (CPU) - GPU readback failed");
      }
      tris = 0; draws = 0; casters = 0; // a CPU vai contar de novo
    }
    viewStale_ = false;   // daqui em diante a imagem e da CPU, sempre nova
    viewStaleRetries_ = 0;
    ZoneTimer cpuTimer(prof, Zone::CpuRender);
    // Um renderizador e uma assinatura de sombra por vista: Scene e Game nao apagam o shadow map uma da outra.
    if (static_cast<int>(renderer.width()) != w || static_cast<int>(renderer.height()) != h) renderer.resize(static_cast<tool::u32>(w), static_cast<tool::u32>(h));
    // Cena 2D usa a cor de fundo da cena; 3D mantem a cor escura de antes.
    const tool::Vec3 clearSw = sceneInfo.twoD ? tool::Vec3{sceneInfo.background[0], sceneInfo.background[1], sceneInfo.background[2]} : tool::Vec3{0.08f, 0.09f, 0.11f};
    renderer.begin(cam, clearSw, bgAlpha);
    const bool reCpu = shadows && sigCpuValid[vi] && sigCpu[vi] == sigNow;
    const bool rePoint = pointShadows && psigCpuValid[vi] && psigCpu[vi] == psigNow;
    renderer.setLighting(lf, reCpu, rePoint);
    renderer.setSssPrismatic(sssCurve.enabled && !cam.ortho,
                             {sssCurve.shadow.x, sssCurve.shadow.y, sssCurve.shadow.z},
                             {sssCurve.neutral.x, sssCurve.neutral.y, sssCurve.neutral.z},
                             {sssCurve.highlight.x, sssCurve.highlight.y, sssCurve.highlight.z},
                             sssCurve.wrap, sssCurve.strength);
    if (shadows) { sigCpu[vi] = sigNow; sigCpuValid[vi] = true; if (renderer.shadowPassSkipped()) ++prof.counters.shadowReused; }
    if (pointShadows) { psigCpu[vi] = psigNow; psigCpuValid[vi] = true; } else psigCpuValid[vi] = false;
    if (depthGrid) {
      for (std::size_t i = 0; i < editor::game_grid::kBatchCount; ++i) {
        const tool::Mesh& mesh = depthGrid->MeshAt(i);
        if (!mesh.idx.empty()) renderer.draw(mesh, {}, editor::game_grid::GameGrid::MaterialAt(i));
      }
    }
    {
      ZoneTimer drawListTimer(prof, Zone::DrawList);
      scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
        if ((scene.world().has<Inactive>(e) || hiddenInView(e))) return;
        pieces(e, mr, [&](const tool::Mesh& m, const tool::Material& mat) { if (skipCulled(e, m, mr)) return; count(m, mat); renderer.draw(m, drawMat(e), mat); });
      });
      drawChunks(renderer);
    }
    // Ray tracing (CPU): BVH da LightPrism com os triangulos dos objetos visiveis (voxels de fora, por enquanto), e a cor base,
    // normal e emissao de cada triangulo (para o ponto atingido pelo raio). Vive ate o pixels() abaixo, que conclui o desenho e aplica os efeitos.
    const tool::LightingSettings& lset = sceneInfo.render.lighting;
    const bool rtFxOn = lset.rayTracing && (lset.rtShadows || lset.rtLocalShadows || lset.rtReflections || lset.rtGi);
    if (lset.rayTracing && (lset.rtAo || rtFxOn)) {
      syncRtBvh(rtSignature(), false);
    } else {
      if (rtBvhInFlight_ && rtBvhFuture_.valid() && rtBvhFuture_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        (void)rtBvhFuture_.get();
        rtBvhInFlight_ = false;
        rtBvhInFlightSig_ = 0;
      }
      rtBvh_.reset(); rtHave_ = false; rtSig_ = 0; rtTopoSig_ = 0; rtBuiltTris_ = 0; rtBaseSah_ = 0.f; rtRefitCount_ = 0; rtTriInfo_.clear();
      rtLastFlat_ = LightPrism::Rt::FlatBvh{}; rtLastLeafMats_.clear(); rtLastFlatValid_ = false;
    }
    LightPrism::Rt::RtAoConfig rtCfg; rtCfg.rays = lset.rtAoRays; rtCfg.radius = lset.rtAoRadius;
    renderer.setRayTracedAo(rtHave_ && lset.rtAo ? rtBvh_.get() : nullptr, rtCfg);
    // Sombra do sol, reflexos e GI por raios: a mesma BVH, com a configuracao do Settings.
    tool::RtEffects fx;
    fx.shadows = lset.rtShadows; fx.localShadows = lset.rtLocalShadows; fx.reflections = lset.rtReflections; fx.gi = lset.rtGi;
    fx.shadow.maxDistance = lset.rtShadowDistance;
    fx.shadow.coneHalfAngle = lset.rtShadowSoftness;
    fx.shadow.samples = lset.rtShadowSamples;
    fx.reflDistance = lset.rtReflectionDistance;
    fx.giRays = lset.rtGiRays; fx.giDistance = lset.rtGiDistance;
    renderer.setRayTracingFx(rtHave_ && rtFxOn ? rtBvh_.get() : nullptr, fx, &rtTriInfo_);
    prof.counters.tris += tris; prof.counters.draws += draws; prof.counters.shadowCasters += casters; prof.counters.shadowTris += renderer.shadowTriangles();
    return renderer.pixels();
  }

public:
  // ---------------------------------------------------------------- audio / Play
  // Unico passo de som por quadro, com ou sem Play (a pre-visualizacao toca fora dele).
  void updateAudio() {
    if (playing) updateListener();
    std::erase_if(playingSources, [&](const PlayingSource& p) {
      if (!audio.playing(p.voice)) return true;
      const auto* a = scene.world().get<AudioSource>(p.e);
      if (!a || a->voice != p.voice) { audio.stop(p.voice); return true; }
      if (scene.world().has<Transform>(p.e)) audio.setPosition(p.voice, audioVec(worldPos(p.e)));
      return false;
    });
    audio.update();
  }
  static tool::AudioVec3 audioVec(tool::Vec3 v) { return {v.x, v.y, v.z}; }
  // O "ouvido": camera Principal marcada como Sound Ear, senao qualquer camera com Sound Ear, senao a camera da janela Scene.
  void updateListener() {
    tool::Entity ear;
    for (auto e : principalCameras()) if (scene.world().get<CameraComp>(e)->soundEar) { ear = e; break; }
    if (!scene.world().alive(ear)) scene.world().eachRead<CameraComp, Transform>([&](tool::Entity e, const CameraComp& c, const Transform&) { if (!scene.world().alive(ear) && c.soundEar) ear = e; });
    const bool hasEar = scene.world().alive(ear);
    const tool::Camera ec = hasEar ? cameraFor(ear) : sceneCamera();
    const tool::Vec3 f = tool::normalize(ec.target - ec.eye); const float n = std::sqrt(f.x * f.x + f.z * f.z);
    tool::AudioListener l; l.position = audioVec(ec.eye);
    if (n > 1e-4f) l.right = {-f.z / n, 0.f, f.x / n};
    l.forward = audioVec(f);
    l.up = {-l.right.z * f.y, l.right.z * f.x - l.right.x * f.z, l.right.x * f.y};   // right x forward (right.y = 0)
    audio.setListener(l);
    audio.setBusVolume(tool::kBusMaster, hasEar ? scene.world().get<CameraComp>(ear)->earVolume : 1.f);
  }
  void playSource(tool::Entity e) {
    auto* a = scene.world().get<AudioSource>(e); auto* t = scene.world().get<Transform>(e);
    if (!a || !t || !a->clip[0]) return;
    const tool::AudioClipPtr s = lib.sound(a->clip);
    if (!s) return;
    tool::PlayParams p; p.gain = a->volume; p.loop = a->loop; p.spatial = a->spatial;
    p.space.position = audioVec(worldPos(e)); p.space.minDistance = a->minDistance; p.space.maxDistance = a->maxDistance;
    audio.stop(a->voice);
    a->voice = audio.play(s, p);
    if (a->voice) playingSources.push_back({e, a->voice});
  }
  // ---------------------------------------------------------------- desfazer / refazer
  UndoState captureState() {
    int sel = -1, i = 0; scene.world().eachEntity([&](tool::Entity e) { if (scene.world().has<WbTransient>(e)) return; if (e == selected) sel = i; ++i; });   // mesmo filtro de saveAllEntities
    return {saveAllEntities(scene).dump(), sel};
  }
  void undoReset() { undoStack.reset(captureState()); interactingPrev = false; }
  // Chamado todo quadro com "o usuario esta no meio de uma interacao?" (mouse apertado, campo ativo, gizmo arrastando).
  void undoTick(bool interacting) {
    if (playing) { interactingPrev = false; return; }   // o Play altera a cena: nao entra no historico
    if (interactingPrev && !interacting && undoStack.commit(captureState())) requestViews();   // editou a cena: repinta (Q-206)
    interactingPrev = interacting;
  }
  void restoreState(const UndoState& st) {
    motionTeleport(); clearScene(scene, true); selected = {};   // (true = mantem a cidade WB) undo/redo/Stop: a cena volta de um salto
    if (auto j = tool::Json::parse(st.data); j && j->isArray()) {
      const auto ents = loadAllEntities(scene, *j);
      if (st.selected >= 0 && static_cast<size_t>(st.selected) < ents.size()) selected = ents[static_cast<size_t>(st.selected)];
    }
    interactingPrev = false;
    undoStack.rebase(captureState());
    requestViews();
  }
  bool undo() { if (playing) return false; undoStack.commit(captureState()); const UndoState* s = undoStack.undo(); if (!s) return false; restoreState(*s); statusLine = "Undo"; return true; }
  bool redo() { if (playing) return false; const UndoState* s = undoStack.redo(); if (!s) return false; restoreState(*s); statusLine = "Redo"; return true; }

  // --- Play: fisica Newtoon + Tools + Input Map (implementado em editor_play.hpp) ---
  Newtoon::Collider colliderFor(tool::Entity e);   // collider de um objeto com PhysicsComp (tamanho = escala)
  void startPhysics();                              // cria o mundo de fisica a partir da cena
  void stepPlay(float dt);                          // entrada -> Tools -> fisica -> sincroniza Transforms -> eventos

  void startPlay() {
    gpu.warmUpForPlay();
    { tool::CpuPassScope cs(gpuDev.get(), "play:audio"); audio.openDevice(); }
    bool logic = false;
    scene.world().each<PhysicsComp>([&](tool::Entity, PhysicsComp&) { logic = true; });
    scene.world().each<ToolsComp>([&](tool::Entity, ToolsComp&) { logic = true; });
    scene.world().each<RigidBody2DComp>([&](tool::Entity, RigidBody2DComp&) { logic = true; });   // o corpo 2D move o Transform: Stop restaura
    scene.world().each<SpawnerComp>([&](tool::Entity, SpawnerComp&) { logic = true; });
    if (hasRigs()) logic = true;   // parametros de osso editados durante o Play nao podem ficar na cena
    if (hasAnimators()) logic = true;   // o Animator escreve no Transform: o Stop precisa restaurar
    if (hasSpriteAnims()) logic = true;   // a animacao troca o recorte do sprite: o Stop precisa restaurar a cena   // o Stop precisa desfazer as esferas criadas
    if (logic) { /* snapshot abaixo cobre o bake */ }
    motionTeleport();   // o Play pode reposicionar tudo no primeiro quadro
    play.clear(); vars.clear(); uiEvents.clear();
    if (logic) { tool::CpuPassScope cs(gpuDev.get(), "play:snapshot"); const UndoState st = captureState(); play.snapshot = st.data; play.snapshotSel = st.selected; play.hasSnapshot = true; } // o Play pode mover/apagar objetos: ao parar, volta tudo
    { std::vector<tool::Entity> bodies; scene.world().each<PhysicsComp>([&](tool::Entity e, PhysicsComp&) { if (scene.world().alive(parentOf(e))) bodies.push_back(e); });
      for (tool::Entity e : bodies) bakeWorld(e); } // corpo fisico dentro de um pai: solta do pai (a fisica trabalha em espaco de mundo); Stop restaura
    applyInputMap();
    { tool::CpuPassScope cs(gpuDev.get(), "play:physics"); startPhysics(); }
    playSec = 0.0;
    wbAi.snapshot(scene.world());   // tick 0 dos agentes (R74); sem agentes nao faz nada
    startSpriteAnims();
    startAnimators();
    startRigs();
    playing = true; paused = false; stepOnce = false; sunRuntime = 0.f; objectInbox.clear(); narrPending.clear();
    updateListener();
    scene.world().each<AudioSource>([&](tool::Entity e, AudioSource& a) { if (a.playOnStart) playSource(e); });
    { tool::CpuPassScope cs(gpuDev.get(), "play:narrative"); startNarrative(); }
    { tool::CpuPassScope cs(gpuDev.get(), "play:scripts"); startScripts(); }
  }
  void stopPlay() {
    cancelProgressiveTests();
    clearGrassTest();
    narrRun.reset();
    stopScripts();
    animInsts_.clear();
    stopRigs();
    playing = false; paused = false; stepOnce = false; sunRuntime = 0.f;
    for (const PlayingSource& p : playingSources) audio.stop(p.voice);
    playingSources.clear();
    scene.world().each<AudioSource>([&](tool::Entity, AudioSource& a) { a.voice = {}; });
    audio.setBusVolume(tool::kBusMaster, 1.f);   // o volume do ouvido e do jogo: nao pode ficar na pre-visualizacao
    if (play.hasSnapshot) { restoreState(UndoState{play.snapshot, play.snapshotSel}); statusLine = "Play stopped: scene restored"; }
    wbAi.restore(scene.world());   // depois do restoreState: agentes sao WbTransient e sobrevivem, entao so o estado deles volta
    play.clear();
  }
  // Ouve um arquivo de audio do projeto (pre-visualizacao no painel Assets), sem espacializacao.
  void previewSound(const std::string& rel) {
    audio.openDevice();
    audio.stop(previewVoice);
    if (const tool::AudioClipPtr s = lib.sound(rel)) previewVoice = audio.play(s);
  }
  // --- Animator Graph (Onda 6b): .toolanim por caminho (cache compartilhado) e instancias do Play ---
  // Invalida o cache de um caminho (ou tudo, com ""): chamar depois de salvar o .toolanim.
  std::string animEditRequest;   // .toolanim que o Inspector pediu para abrir no editor de nos (o main consome)
  void dropAnimGraph(const std::string& rel = {}) { if (rel.empty()) animGraphs_.clear(); else animGraphs_.erase(rel); }
  // nullptr se o arquivo nao existe ou nao e um .toolanim valido (falha tambem fica no cache: nao relê todo quadro).
  std::shared_ptr<const tool::anim::Graph> animGraph(const std::string& rel) {
    if (rel.empty()) return nullptr;
    auto it = animGraphs_.find(rel);
    if (it == animGraphs_.end()) {
      std::shared_ptr<const tool::anim::Graph> g;
      std::string text;
      if (readTextFile(project.resolve(rel), text)) if (auto parsed = tool::anim::fromText(text)) g = std::make_shared<const tool::anim::Graph>(std::move(*parsed));
      it = animGraphs_.emplace(rel, std::move(g)).first;
    }
    return it->second;
  }
  // Play: uma instancia por entidade com Animator ativo e grafo valido.
  void startAnimators() {
    animGraphs_.clear(); animInsts_.clear();   // le o arquivo de novo: o usuario pode ter editado antes do Play
    scene.world().eachRead<AnimatorComp>([&](tool::Entity e, const AnimatorComp& a) {
      if (!a.enabled || scene.world().has<Inactive>(e)) return;
      if (auto g = animGraph(a.graph)) animInsts_.push_back(animplay::makeInst(e, a, std::move(g)));
    });
  }
  bool hasAnimators() { bool any = false; scene.world().eachRead<AnimatorComp>([&](tool::Entity, const AnimatorComp&) { any = true; }); return any; }
  void tickAnimators(float dt) {
    tool::World& w = scene.world();
    const auto& cw = std::as_const(w);
    for (auto& in : animInsts_) {
      if (!w.alive(in.e) || w.has<Inactive>(in.e)) continue;
      const Transform* cur = cw.get<Transform>(in.e);
      Transform next;
      if (cur && animplay::tick(in, *cur, next, dt)) if (Transform* t = w.get<Transform>(in.e)) *t = next;
    }
  }
  std::unordered_map<std::string, std::shared_ptr<const tool::anim::Graph>> animGraphs_;

  // --- Rig (Onda 7b): .toolrig por caminho (cache compartilhado) e skinning na CPU no Play ---
  // nullptr se o arquivo nao existe ou nao e um .toolrig valido (falha tambem fica no cache).
  std::shared_ptr<const tool::anim::Rig> rigFile(const std::string& rel) {
    if (rel.empty()) return nullptr;
    auto it = rigFiles_.find(rel);
    if (it == rigFiles_.end()) {
      std::shared_ptr<const tool::anim::Rig> r;
      std::string text;
      if (readTextFile(project.resolve(rel), text)) if (auto parsed = tool::anim::rigFromText(text)) r = std::make_shared<const tool::anim::Rig>(std::move(*parsed));
      it = rigFiles_.emplace(rel, std::move(r)).first;
    }
    return it->second;
  }
  bool hasRigs() { bool any = false; scene.world().eachRead<RigComp>([&](tool::Entity, const RigComp&) { any = true; }); return any; }
  // Play: uma instancia por objeto com Rig ativo, malha e rig compativeis. A malha original e copiada antes de o meshOf ser desviado.
  void startRigs() {
    rigFiles_.clear(); rigInsts_.clear();
    std::vector<tool::Entity> todo;
    scene.world().eachRead<RigComp>([&](tool::Entity e, const RigComp& r) { if (r.enabled && !scene.world().has<Inactive>(e)) todo.push_back(e); });
    for (tool::Entity e : todo) {
      MeshRenderer* mr = scene.world().get<MeshRenderer>(e);   // nao-const: sobe a epoca e o em_sync reavalia (objeto vai para o caminho de CPU)
      const tool::Mesh* base = mr ? meshOf(*mr) : nullptr;
      const RigComp* rc = std::as_const(scene.world()).get<RigComp>(e);
      auto in = base && rc ? rigplay::makeInst(e, rigFile(rc->rig), *base) : nullptr;
      if (!in) { if (rc && rc->rig[0]) statusLine = std::string("Rig skipped (missing file or vertex count differs from mesh): ") + rc->rig; continue; }
      in->mr = mr;
      rigInsts_.push_back(std::move(in));
    }
    tickRigs();
  }
  void stopRigs() {
    for (auto& in : rigInsts_) if (scene.world().alive(in->e)) scene.world().get<MeshRenderer>(in->e);   // epoca: volta ao caminho normal
    rigInsts_.clear();
  }
  void tickRigs() {
    tool::World& w = scene.world();
    for (auto& in : rigInsts_) {
      if (!w.alive(in->e) || w.has<Inactive>(in->e)) continue;
      in->mr = std::as_const(w).get<MeshRenderer>(in->e);
      rigplay::tick(*in, std::as_const(w).get<AnimatorComp>(in->e));
    }
  }
  // Malha deformada do MeshRenderer (nullptr: nao tem rig ativo). Linear: poucos objetos com rig por cena.
  const tool::Mesh* skinnedMeshOf(const MeshRenderer& mr) const {
    for (const auto& in : rigInsts_) if (in->mr == &mr) return &in->out;
    return nullptr;
  }
  bool isSkinned(tool::Entity e) const { for (const auto& in : rigInsts_) if (in->e == e) return true; return false; }
  std::unordered_map<std::string, std::shared_ptr<const tool::anim::Rig>> rigFiles_;
  std::vector<std::unique_ptr<rigplay::Inst>> rigInsts_;
  std::vector<animplay::Inst> animInsts_;

  // --- Animacao de sprites (Q-213) ---
  // Asset do sprite (<imagem>.sprite.json) lido do projeto uma vez por Play; nullptr se nao existe ou nao le.
  std::unordered_map<std::string, std::shared_ptr<sprite_anim::Asset>> spriteAssets_;
  const sprite_anim::Asset* spriteAssetFor(const std::string& imageRel) {
    if (imageRel.empty()) return nullptr;
    auto it = spriteAssets_.find(imageRel);
    if (it == spriteAssets_.end()) {
      std::shared_ptr<sprite_anim::Asset> a;
      std::string text;
      if (readTextFile(project.resolve(imageRel + ".sprite.json"), text))
        if (auto parsed = sprite_anim::parseAsset(text)) a = std::make_shared<sprite_anim::Asset>(std::move(*parsed));
      it = spriteAssets_.emplace(imageRel, std::move(a)).first;
    }
    return it->second.get();
  }
  // Play: zera os reprodutores. So o que tem clipe e "tocar ao iniciar" anda; o resto fica parado no quadro da cena.
  void startSpriteAnims() {
    spriteAssets_.clear();
    scene.world().each<SpriteRenderer>([&](tool::Entity, SpriteRenderer& s) { s.animTime = 0.f; s.animPlaying = s.animClip[0] && s.animPlayOnStart; });
  }
  bool hasSpriteAnims() {
    bool any = false;
    scene.world().eachRead<SpriteRenderer>([&](tool::Entity, const SpriteRenderer& s) { if (s.animClip[0]) any = true; });
    return any;
  }
  // Cada quadro de Play: avanca o clipe e troca o retangulo de UV do sprite (refaz o MeshRenderer derivado).
  void tickSpriteAnims(float dt) {
    tool::World& w = scene.world();
    std::vector<tool::Entity> todo;   // o MeshRenderer derivado e mexido depois da varredura, nunca dentro dela
    w.eachRead<SpriteRenderer>([&](tool::Entity e, const SpriteRenderer& s) { if (s.animClip[0] && s.animPlaying && !w.has<Inactive>(e)) todo.push_back(e); });
    for (tool::Entity e : todo) {
      SpriteRenderer* s = w.get<SpriteRenderer>(e);
      if (!s) continue;
      const sprite_anim::Asset* a = spriteAssetFor(s->texturePath());
      const sprite_anim::Clip* c = a ? sprite_anim::findClip(a->clips, s->animClip) : nullptr;
      if (!c || c->frames.empty()) { s->animPlaying = false; continue; }
      sprite_anim::Player p{s->animTime, true};
      const sprite_anim::Sample smp = sprite_anim::advance(p, *c, dt, s->animSpeed);
      s->animTime = p.time;
      if (!p.playing) s->animPlaying = false;   // Once terminou: fica no ultimo quadro
      float uv[4];
      if (!sprite_anim::sliceUv(*a, c->frames[static_cast<std::size_t>(smp.frame)].slice, uv)) continue;
      if (s->useUvRect && std::memcmp(s->uvRect, uv, sizeof uv) == 0) continue;
      s->useUvRect = true;
      std::memcpy(s->uvRect, uv, sizeof uv);
      syncSpriteMesh(w, e);
    }
  }
  // Troca a imagem do sprite selecionado (importar / usar asset). Zera o quadro e o recorte.
  bool assignSpriteImage(const std::string& rel) {
    tool::World& w = scene.world();
    SpriteRenderer* s = w.alive(selected) ? w.get<SpriteRenderer>(selected) : nullptr;
    lib.reloadTexture(rel);        // esquece textura/falha antiga do mesmo caminho
    spriteInvalidate = rel;
    if (!s) {   // sem Sprite selecionado: o Sprite Editor abre a imagem como documento proprio
      spriteFreeImage = rel;
      spriteAssetImage.clear();
      statusLine = "Sprite Editor image: " + rel;
      return true;
    }
    s->setTexturePath(rel);
    s->sliceCols = s->sliceRows = 1; s->sliceIndex = 0; s->useUvRect = false;
    syncSpriteMesh(w, selected);
    spriteAssetImage.clear();   // o Sprite Editor relê recortes e clipes da imagem nova
    statusLine = "Sprite image: " + rel;
    return true;
  }
  double playSec = 0.0;   // tempo de jogo desde o Play (soma dos dt): profiler.stats compara com o relogio
  void tick(double dt) {
    if (playing) tickPlay(dt);
    updateAudio();   // por ultimo: as fontes e o ouvinte ja estao na posicao deste quadro
  }
  void tickPlay(double dt) {
    if (paused) { if (!stepOnce) return; stepOnce = false; dt = 1.0 / 60.0; }
    playSec += dt;
    { ZoneTimer aiTimer(prof, Zone::AiTick); wbAi.step(scene.world(), dt); }   // IA dos agentes: so aqui (Play e fora de pausa); Step = dt 1/60 = 1 tick
    // Relogio do sol: horas do jogo por segundo real = 1 / secondsPerHour do primeiro Global Light dinamico.
    float hoursPerSec = 0.f;
    scene.world().eachRead<GlobalLight>([&](tool::Entity, const GlobalLight& g) { if (hoursPerSec == 0.f && g.dynamic && g.secondsPerHour > 0.f) hoursPerSec = 1.f / g.secondsPerHour; });
    sunRuntime += hoursPerSec * static_cast<float>(dt);
    // Eventos de UI embutidos: "add_<var>" soma 1 a variavel, "sub_<var>" subtrai 1, "reset_<var>" zera. Narrative/scripts leem os mesmos eventos/variaveis.
    for (const std::string& ev : uiEvents) {
      if (ev.rfind("add_", 0) == 0) vars[ev.substr(4)] += 1.f; else if (ev.rfind("sub_", 0) == 0) vars[ev.substr(4)] -= 1.f; else if (ev.rfind("reset_", 0) == 0) vars[ev.substr(6)] = 0.f;
    }
    std::vector<std::string> evs; evs.swap(uiEvents);
    tickNarrative(static_cast<float>(dt), evs);
    try { tool::CpuPassScope cs(gpuDev.get(), "tick:scripts"); tickScripts(static_cast<float>(dt)); }   // uma falha do sistema de scripts para os scripts, nao o editor
    catch (...) { tool::debug().report("TOOL-S009", tool::Severity::Error, "script system stopped after an internal error; the editor keeps running"); scriptHost.close(); }
    tickSpawners(static_cast<float>(dt));
    tickMovers(static_cast<float>(dt));
    tickSpriteAnims(static_cast<float>(dt));
    tickAnimators(static_cast<float>(dt));
    tickRigs();
    { tool::CpuPassScope cs(gpuDev.get(), "tick:physics"); stepPlay(static_cast<float>(dt)); }
  }
};

} // namespace editor
#include "editor_hier.hpp"
#include "em_sync.hpp"
#include "gi_sync.hpp"
#include "editor_play.hpp"
#include "scene_logic.hpp"
#include "editor_scripts.hpp"
#include "ecs_test.hpp"

// --- Mesh Editor: historico em arquivos e arrasto do gizmo (P3a). Ficam aqui (e nao no main.cpp) para o selftest alcancar. ---
namespace editor {

// Caminho relativo do passo `n` do historico do objeto `e`.
inline std::string meshEditRel(tool::Entity e, std::size_t n) {
  return "Meshes/edit/e" + std::to_string(e.index) + "g" + std::to_string(e.generation) + "_" + std::to_string(n) + ".obj";
}

// Aponta o MeshRenderer para um OBJ do historico (modelo importado).
inline void setMeshModel(Editor& ed, tool::Entity e, const std::string& rel) {
  auto* mr = ed.scene.world().get<MeshRenderer>(e);
  if (!mr) return;
  mr->shape = 3;   // modelo importado: a malha vem do arquivo do historico
  mr->node = -1;
  mr->setModelPath(rel);
}

// Quads gravados no OBJ que o objeto mostra hoje (vazio = so triangulos).
inline std::vector<std::uint32_t> meshEditFaceTris(Editor& ed, const MeshRenderer& mr) {
  if (mr.shape != 3 || mr.node >= 0) return {};
  return mesh_poly::objFileFaceTris(ed.project.resolve(mr.modelPath()));
}

// Garante o historico do objeto: a primeira operacao grava a malha atual (primitiva ou importada) como base.
inline bool meshEditEnsureBase(Editor& ed, tool::Entity e) {
  auto& h = ed.meshHist[e.index];
  if (!h.files.empty()) return true;
  auto* mr = ed.scene.world().get<MeshRenderer>(e);
  if (!mr) return false;
  if (mr->shape == 3 && mr->node >= 0) { ed.statusLine = "Mesh Editor: edit a whole model, not one part of it."; return false; }
  const tool::Mesh* cur = ed.meshOf(*mr);
  if (!cur || cur->pos.empty()) return false;
  const std::string rel = meshEditRel(e, 0);
  if (!writeTextFile(ed.project.resolve(rel), mesh_edit::toObj(*cur, meshEditFaceTris(ed, *mr)))) { ed.statusLine = "Mesh Editor: could not write " + rel; return false; }
  h.files.push_back(rel);
  h.at = 0;
  return true;
}

// Grava `next` como novo passo do historico (descarta o que estava para refazer) e mostra o novo modelo.
// `faceTris` = faces de `next`; sem ele, mantem os quads do arquivo atual se a topologia nao mudou.
inline bool meshEditCommit(Editor& ed, tool::Entity e, const tool::Mesh& next, const std::vector<std::uint32_t>* faceTris = nullptr) {
  std::vector<std::uint32_t> keep;
  if (faceTris) keep = *faceTris;
  else if (const auto* mr = ed.scene.world().get<MeshRenderer>(e)) {
    if (const tool::Mesh* cur = ed.meshOf(*mr); cur && cur->idx == next.idx) keep = meshEditFaceTris(ed, *mr);
  }
  auto& h = ed.meshHist[e.index];
  h.files.resize(h.at + 1);
  const std::string rel = meshEditRel(e, h.files.size());
  if (!writeTextFile(ed.project.resolve(rel), mesh_edit::toObj(next, keep))) { ed.statusLine = "Mesh Editor: could not write " + rel; return false; }
  h.files.push_back(rel);
  h.at = h.files.size() - 1;
  setMeshModel(ed, e, rel);
  return true;
}

// --- Q-223: undo em memoria (anel de PolyMesh) e operador modal ---------------------------------------------------------
// Mostra `p` no lugar da malha em arquivo (sem OBJ, sem recarregar): o arquivo so e gravado em meshPolyFlush.
inline void polyShowMesh(Editor& ed, tool::Entity e, const mesh_poly::PolyMesh& p) {
  auto* mr = ed.scene.world().alive(e) ? ed.scene.world().get<MeshRenderer>(e) : nullptr;
  if (!mr) return;
  ed.polyLive = p.toMesh();
  ed.polyLive.revision = ++ed.polyLiveRev;   // GPU/BVH/bounds so reenviam quando a revisao muda
  ed.polyLiveFor = mr;
  ed.polyLiveOn = true;
  ed.requestFrame();
}

// Snapshot atual do anel: o 0 e a malha do arquivo (nao precisa de malha viva).
inline void polyShowRing(Editor& ed, tool::Entity e) {
  // Multimaterial: faceSlot e por triangulo, entao segue a ordem de triangulos de cada snapshot (inclusive no undo).
  auto* ms = ed.scene.world().alive(e) ? ed.scene.world().get<MeshSlotsComp>(e) : nullptr;
  if (ms && ms->materials.size() > 1 && !ed.meshRing.empty()) {
    const auto& cur = ed.meshRing.cur();
    if (ed.meshRing.at() == 0) {   // base: ordem do arquivo
      ms->faceSlot.resize(ed.meshRingTriFace.size(), 0);
      for (std::size_t t = 0; t < ed.meshRingTriFace.size(); ++t)
        if (const int f = ed.meshRingTriFace[t]; f >= 0) ms->faceSlot[t] = cur.f[static_cast<std::size_t>(f)].slot;
    } else {
      ms->faceSlot = cur.triSlots();
    }
    if (ed.meshMatOwner == e) ed.meshMaterials.faceSlot = ms->faceSlot;
  }
  if (ed.meshRing.empty() || ed.meshRing.at() == 0) { ed.polyLiveOn = false; ed.requestFrame(); return; }
  polyShowMesh(ed, e, ed.meshRing.cur());
}

// Grava a malha em memoria como UM passo do historico em arquivo e encerra a sessao do anel (salvar, trocar de objeto,
// ferramenta antiga). A selecao vira invalida: a malha recarregada tem outra ordem de vertices.
inline void meshPolyFlush(Editor& ed) {
  if (ed.meshRing.empty()) return;
  const tool::Entity e = ed.meshRingOwner;
  if (ed.meshRing.at() > 0 && ed.scene.world().alive(e)) {
    const tool::Mesh m = ed.meshRing.cur().toMesh();
    ed.polyLiveOn = false;
    const auto faceTris = ed.meshRing.cur().faceTris();
    meshEditCommit(ed, e, m, &faceTris);
  }
  ed.polyLiveOn = false;
  ed.meshRing.clear();
  ed.meshOp.kind = 0;
  for (auto& s : ed.meshSel) s.clear();
}

// Cria o anel do objeto na 1a operacao: base = malha mostrada, soldada e com quads.
inline bool meshPolyEnsure(Editor& ed, tool::Entity e) {
  if (!ed.meshRing.empty() && ed.meshRingOwner == e) return true;
  meshPolyFlush(ed);   // outro objeto podia ter edicao pendente
  auto* mr = ed.scene.world().alive(e) ? ed.scene.world().get<MeshRenderer>(e) : nullptr;
  if (!mr || !meshEditEnsureBase(ed, e)) return false;   // base em arquivo: o passo 0 do historico antigo
  ed.meshPreviewOn = false;
  const tool::Mesh* cur = ed.meshOf(*mr);
  if (!cur || cur->pos.empty()) return false;
  auto groups = meshEditFaceTris(ed, *mr);
  const auto* ms = ed.scene.world().get<MeshSlotsComp>(e);
  if (groups.empty() && ms && ms->materials.size() > 1) groups.assign(cur->idx.size() / 3, 1u);   // nao juntar materiais diferentes
  auto base = mesh_poly::fromMesh(*cur, &ed.meshRingTriFace, &groups);
  if (ms) mesh_poly::setFaceSlots(base, ed.meshRingTriFace, ms->faceSlot);
  ed.meshRing.reset(std::move(base));
  ed.meshRingOwner = e;
  return true;
}

// Triangulo da malha mostrada -> face da PolyMesh atual (a selecao da UI e por triangulo).
inline std::vector<int> meshPolyTriMap(const Editor& ed) {
  return ed.meshRing.at() == 0 ? ed.meshRingTriFace : ed.meshRing.cur().triFaceMap();
}

// Confirma `p` como novo snapshot. `outFaceSel` (por face de p) vira a nova selecao de faces; sem ele a selecao e limpa.
inline void meshPolyCommit(Editor& ed, tool::Entity e, mesh_poly::PolyMesh p, const std::vector<std::uint8_t>* outFaceSel) {
  ed.meshRing.push(std::move(p));
  polyShowRing(ed, e);
  ed.meshSel[0].clear();
  ed.meshSel[1].clear();
  ed.meshSel[2] = outFaceSel ? mesh_poly::trisFromFaceSel(*outFaceSel, ed.meshRing.cur().triFaceMap()) : std::vector<std::uint8_t>{};
}

// Aplica uma operacao de PolyMesh ao objeto selecionado: fn(PolyMesh&, faceSel, outFaceSel*) -> bool.
template <typename Fn>
bool meshPolyApply(Editor& ed, const char* okMsg, const char* failMsg, Fn&& fn) {
  const tool::Entity e = ed.selected;
  if (ed.meshOp.kind || !meshPolyEnsure(ed, e)) return false;
  mesh_poly::PolyMesh p = ed.meshRing.cur();
  const auto fsel = mesh_poly::faceSelFromTris(ed.meshSel[2], meshPolyTriMap(ed), p.f.size());
  std::vector<std::uint8_t> out;
  if (!fn(p, fsel, &out)) { if (failMsg) ed.statusLine = failMsg; return false; }
  meshPolyCommit(ed, e, std::move(p), out.empty() ? nullptr : &out);
  if (okMsg) ed.statusLine = okMsg;
  return true;
}

inline bool meshPolyFlip(Editor& ed) {
  return meshPolyApply(ed, "Mesh Editor: flipped selected faces.", "Mesh Editor: select faces to flip.",
                       [](mesh_poly::PolyMesh& p, const std::vector<std::uint8_t>& sel, std::vector<std::uint8_t>* out) {
                         *out = sel;
                         return mesh_poly::flipFaces(p, sel);
                       });
}

inline bool meshPolyWeld(Editor& ed, float dist) {
  return meshPolyApply(ed, "Mesh Editor: merged vertices by distance.", "Mesh Editor: no vertices within the distance.",
                       [dist](mesh_poly::PolyMesh& p, const std::vector<std::uint8_t>&, std::vector<std::uint8_t>*) {
                         return mesh_poly::weldByDistance(p, dist) > 0;
                       });
}

// Aplica a operacao modal ao snapshot de partida (sempre a partir dele: o valor pode subir e descer sem acumular erro).
inline bool meshOpApply(const Editor::MeshOp& op, mesh_poly::PolyMesh& p, std::vector<std::uint8_t>* outSel) {
  p = op.start;
  if (op.kind == 1) return mesh_poly::extrudeRegion(p, op.faceSel, op.amount, outSel);
  if (op.kind == 2) return mesh_poly::insetRegion(p, op.faceSel, std::max(op.amount, 0.f), 0.f, outSel);
  return false;
}

inline void meshOpPreview(Editor& ed) {
  auto& op = ed.meshOp;
  mesh_poly::PolyMesh p;
  const bool ok = meshOpApply(op, p, nullptr);
  polyShowMesh(ed, ed.meshRingOwner, ok ? p : op.start);
  char buf[160];
  std::snprintf(buf, sizeof buf, "Mesh Editor: %s %s  (drag or type a value, click/Enter = apply, Esc/right-click = cancel)",
                op.kind == 1 ? "Extrude" : "Inset", op.typed ? op.text.c_str() : std::to_string(op.amount).c_str());
  ed.statusLine = buf;
}

// Tecla E (kind 1) ou I (kind 2): parte do snapshot atual e mostra a previa com valor 0.
inline bool meshOpBegin(Editor& ed, int kind) {
  if (ed.meshOp.kind) return false;
  const tool::Entity e = ed.selected;
  if (!meshPolyEnsure(ed, e)) return false;
  auto& op = ed.meshOp;
  op.start = ed.meshRing.cur();
  op.faceSel = mesh_poly::faceSelFromTris(ed.meshSel[2], meshPolyTriMap(ed), op.start.f.size());
  if (std::none_of(op.faceSel.begin(), op.faceSel.end(), [](std::uint8_t f) { return f != 0; })) {
    ed.statusLine = "Mesh Editor: select faces (Face mode) first.";
    return false;
  }
  op.kind = kind;
  op.amount = 0.f;
  op.typed = false;
  op.text.clear();
  meshOpPreview(ed);
  return true;
}

// Um quadro do operador: `dx` = pixels que o mouse andou; `keys` = teclas digitadas (0-9 . - e '\b' apaga).
inline void meshOpUpdate(Editor& ed, float dx, const std::string& keys) {
  auto& op = ed.meshOp;
  if (!op.kind) return;
  for (const char c : keys) {
    if (c == '\b') { if (!op.text.empty()) op.text.pop_back(); }
    else if ((c >= '0' && c <= '9') || c == '.' || c == '-') op.text.push_back(c);
    op.typed = true;
  }
  if (op.typed) op.amount = op.text.empty() ? 0.f : static_cast<float>(std::atof(op.text.c_str()));
  else op.amount += dx * 0.01f;   // 100 px = 1 unidade da malha
  if (dx != 0.f || !keys.empty()) meshOpPreview(ed);
}

// Clique/Enter (confirm) ou Esc/botao direito (cancela e volta ao snapshot de partida).
inline bool meshOpEnd(Editor& ed, bool confirm) {
  auto& op = ed.meshOp;
  if (!op.kind) return false;
  const tool::Entity e = ed.meshRingOwner;
  mesh_poly::PolyMesh p;
  std::vector<std::uint8_t> out;
  const bool ok = confirm && std::fabs(op.amount) > 1e-6f && meshOpApply(op, p, &out);   // valor 0 = nada a fazer
  const int kind = op.kind;
  op.kind = 0;
  op.start = {};
  if (!ok) { polyShowRing(ed, e); ed.statusLine = confirm ? "Mesh Editor: nothing to apply." : "Mesh Editor: operation cancelled."; return false; }
  meshPolyCommit(ed, e, std::move(p), &out);
  ed.statusLine = kind == 1 ? "Mesh Editor: faces extruded." : "Mesh Editor: faces inset.";
  return true;
}

// Ctrl+Z / Ctrl+Y no anel. true = tratou. Ao chegar na base (0) o anel se desfaz e o proximo desfazer usa o historico em arquivo.
inline bool meshPolyStep(Editor& ed, int dir) {
  if (ed.meshOp.kind || ed.meshRing.empty() || !(ed.meshRingOwner == ed.selected)) return false;
  if (dir < 0) {
    if (!ed.meshRing.undo()) { ed.meshRing.clear(); ed.polyLiveOn = false; return false; }
  } else if (!ed.meshRing.redo()) {
    return false;
  }
  polyShowRing(ed, ed.selected);
  for (auto& s : ed.meshSel) s.clear();   // a topologia mudou: indices da selecao nao valem mais
  return true;
}

// Desfazer (dir < 0) ou refazer (dir > 0): troca o modelo entre os arquivos do historico.
inline void meshStep(Editor& ed, int dir) {
  if (meshPolyStep(ed, dir)) return;   // Q-223: operacoes de modelagem desfazem pelo anel em memoria
  const tool::Entity e = ed.selected;
  auto it = ed.meshHist.find(e.index);
  if (it == ed.meshHist.end() || !ed.scene.world().alive(e)) return;
  auto& h = it->second;
  if (h.files.empty()) return;
  if (dir < 0) { if (h.at == 0) return; --h.at; }
  else { if (h.at + 1 >= h.files.size()) return; ++h.at; }
  setMeshModel(ed, e, h.files[h.at]);
}

// Comeca o arrasto do gizmo no objeto `e`. `mask` = vertices da selecao (ja convertida do modo atual). Nao grava nada.
inline bool meshGizmoBegin(Editor& ed, tool::Entity e, std::vector<std::uint8_t> mask, scene_view_model::Mode mode,
                           scene_view_model::Handle handle, scene_view_model::Pixel mouse0, const scene_view_model::Gizmo& g,
                           tool::Vec3 eye, bool localAxes) {
  ed.meshPreviewOn = false;   // a malha lida abaixo e a real, nao uma previa antiga
  auto* mr = ed.scene.world().alive(e) ? ed.scene.world().get<MeshRenderer>(e) : nullptr;
  const tool::Mesh* cur = mr ? ed.meshOf(*mr) : nullptr;
  if (!cur || cur->pos.empty()) return false;
  const tool::Vec3 piv = mesh_edit::computePivot(*cur, mask, static_cast<mesh_edit::PivotMode>(ed.meshPivotMode));
  const tool::Mat4 world = ed.worldMat(e);
  if (!mesh_edit::gizmoBegin(ed.meshDrag, *cur, std::move(mask), piv, world, inverseAffine(world), mode, handle, mouse0, g, eye,
                             localAxes, ed.meshMirrorAxis))
    return false;
  ed.meshDragEntity = e;
  ed.meshPreviewFor = mr;
  return true;
}

// Um quadro do arrasto: atualiza a previa em memoria (sem arquivo, sem historico).
inline void meshGizmoUpdate(Editor& ed, const scene_view_model::DragFrame& f) {
  if (!ed.meshDrag.active) return;
  if (mesh_edit::gizmoUpdate(ed.meshDrag, f)) ed.meshPreviewOn = true;
}

// Fim do arrasto. commit = soltou o botao (grava UM passo se a malha mudou); senao descarta a previa. true se gravou.
inline bool meshGizmoEnd(Editor& ed, bool commit) {
  if (!ed.meshDrag.active) return false;
  ed.meshDrag.active = false;
  ed.meshPreviewOn = false;   // a partir daqui meshOf volta a malha real
  const bool had = commit && ed.meshDrag.changed;
  ed.meshPreviewFor = nullptr;
  if (!had) return false;     // clique sem mover ou cancelado: nenhum arquivo, nenhum passo de Undo
  mesh_edit::gizmoFinish(ed.meshDrag);
  if (!ed.meshRing.empty() && ed.meshRingOwner == ed.meshDragEntity) {   // Q-223: com o anel ativo o gizmo vira mais um snapshot
    const auto* mr = ed.scene.world().get<MeshRenderer>(ed.meshDragEntity);
    const auto groups = ed.meshRing.at() > 0 ? ed.meshRing.cur().faceTris() : mr ? meshEditFaceTris(ed, *mr) : std::vector<std::uint32_t>{};
    std::vector<int> triFace;
    auto p = mesh_poly::fromMesh(ed.meshDrag.preview, &triFace, &groups);
    if (const auto* ms = ed.scene.world().get<MeshSlotsComp>(ed.meshDragEntity)) mesh_poly::setFaceSlots(p, triFace, ms->faceSlot);
    meshPolyCommit(ed, ed.meshDragEntity, std::move(p), nullptr);
    return true;
  }
  if (!meshEditEnsureBase(ed, ed.meshDragEntity)) return false;
  return meshEditCommit(ed, ed.meshDragEntity, ed.meshDrag.preview);
}

} // namespace editor
