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
#include "object_factory.hpp"
#include "shadow_signatures.hpp"
#include "components.hpp"
#include "rig_play.hpp"    // Rig no Play (Onda 7b): skinning na CPU da malha do objeto
#include "anim_play.hpp"    // Animator Graph no Play (Onda 6b): pose do tool::anim::Runtime -> Transform
#include "defaults_2d.hpp"
#include "device_recovery.hpp"   // decisao apos perder o dispositivo grafico
#include "dev_flags.hpp"
#include "drs.hpp"          // resolucao dinamica (Q-013)
#include "layer_spotlight.hpp"
#include "canvas_scene_view.hpp"
#include "scene_components.hpp"
#include "selection_style.hpp"
#include "sprite_paint_store.hpp"   // pintura do Sprite Editor (camadas, undo, PNG) e pinturas nao salvas de outras imagens
#include "sprite_library.hpp"     // arquivos de sprite em uso (jogo e Inspector)
#include "sprite_document.hpp"    // clipes de animacao, pontos nomeados e JSON do asset do sprite (Q-213)
#include "sprite_slicing.hpp" // recortes, pivo, colisor 2D, validacao e JSON do Sprite Editor (plano 53)
#include "mesh_edit.hpp"      // operacoes 1.0 de malha, modificadores, UV, materiais e diagnostico (plano 53)
#include "mesh_edit_visibility.hpp"
#include "mesh_poly_select.hpp"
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
#include "sss_profile_slots.hpp"
#include "node_model.hpp"
#include "profiler.hpp"
#include "project.hpp"
#include "world_builder_types.hpp"   // wb::Config (membro wbLastCfg)
#include "wb_ai_runtime.hpp"         // wb::AiRuntime (membro wbAi): IA dos agentes da cidade, so em Play (doc 81)
#include "console_cmd.hpp"
#include "material_cache.hpp"  // materiais como asset (MeshRenderer.material)
#include "config_preset.hpp"   // config (render + fisica) por cena: aplicada ao abrir a cena
#include "project_settings.hpp"
#include "script.hpp"
#include "entity_manager_script.hpp"
#include "script_vars.hpp"
#include "script_host.hpp"
#include "game_screen_input.hpp"   // com input_map.hpp
#include "input_sampler.hpp"
#include "play_runtime.hpp"
#include "theme.hpp"
#include "undo.hpp"
#include "scene_camera.hpp"
#include "tool/audio/audio.hpp"
#include "tool/particles/quads.hpp"   // particulas v2: sistema CPU + quads de billboard
#include "tool/particles_ecs/world.hpp"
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

#include "view_on_top.hpp"
#include "editor_rt_types.hpp"
#include "editor_world_cache.hpp"
#include "editor_jobs.hpp"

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
  void attachGpu(tool::rhi::TextureId t, int nw, int nh);
  // upload() que nao reenvia o mesmo quadro: a leitura assincrona pode nao ter trazido nada novo (Q-002). Falso = ja estava la.
  bool uploadIfNew(SDL_Renderer* r, const tool::u8* pixels, int nw, int nh, std::uint64_t frame);
  // Garante a textura no tamanho pedido e sobe os pixels (RGBA8, nw*nh*4 bytes).
  void upload(SDL_Renderer* r, const tool::u8* pixels, int nw, int nh);
  // Handle para o painel desenhar. `nearest` = filtro de pixel (vizinho mais proximo); no SDL aplica no SDL_Texture.
  sui::ViewImage image(bool nearest) const;
  void destroy();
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
inline bool meshPolyFlush(Editor& ed);   // false = nao gravou e a edicao continua em memoria. Grava a malha em memoria do Mesh Editor (definida junto das operacoes de malha)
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
  sprite_paint::Shelf spritePaintShelf;   // nao salvas de outras imagens
  sprite_slicing::SpriteSheetDoc spriteSheet;
  std::vector<sprite_slicing::SliceWarning> spriteWarnings;
  sprite_doc::Document spriteDoc;   // o <imagem>.sprite.json em disco; os clipes moram em spriteSheet
  int spriteClip = -1, spriteClipFrame = -1, spriteActivePivot = 0;
  bool spriteOnion = false;
  sprite_anim::Player spritePreview;
  bool spritePreviewOn = false;          // timeline do Sprite Editor tocando (Player so acumula tempo com isto ligado)
  bool spriteAssignImport = false;       // proximo arquivo importado vira a imagem do sprite selecionado
  std::string spriteAssetImage;          // imagem cujo .sprite.json ja foi lido para spriteSheet/spriteClips
  std::string spriteFreeFile;            // .toolsprite aberto pela janela Assets, sem Sprite selecionado
  std::string spriteFreeImage;           // Q-216: imagem aberta no Sprite Editor quando nenhum Sprite esta selecionado (caminho relativo)
  std::string spriteInvalidate;          // Q-216: imagem trocada/gerada: o Sprite Editor esquece cache de textura e copia de pintura
  // Mesh Editor 1.0 (plano 53): snap, wireframe, raio-X, UV checker, espelho, pivo, modificadores e slots de material.
  bool meshSnapOn = false, meshWireframe = false, meshXRay = false, meshUvChecker = false;
  int meshMirrorAxis = -1;        // -1=Off, 0=X, 1=Y, 2=Z
  int meshPivotMode = 0;          // 0=Median, 1=Cursor3D, 2=IndividualOrigins
  tool::Vec3 meshCursor3D{};      // pivo Cursor 3D no espaco local da malha (BUG-037)
  int meshActiveMatSlot = 0;
  std::vector<mesh_edit::Modifier> meshModifiers;
  mesh_edit::MaterialTable meshMaterials;
  tool::Entity meshMatOwner{};   // objeto cujos slots de material estao carregados em meshMaterials (troca = recarrega)
  // Selecao da malha (fatia 2): uma lista de flags por modo, indexada pelo id do elemento; dona = objeto selecionado.
  tool::Entity meshSelOwner{};
  std::vector<std::uint8_t> meshSel[3];
  mesh_vis::State meshVis;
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
    int kind = 0;               // kMeshOp* de mesh_edit_session.hpp; 0 = nenhum
    float amount = 0.f;
    bool typed = false;         // valor digitado: o mouse para de mexer
    std::string text;
    mesh_poly::PolyMesh start;  // snapshot em que a operacao parte (Esc volta para ele)
    std::vector<std::uint8_t> faceSel;                                // extrude e inset
    std::vector<std::pair<std::uint32_t, std::uint32_t>> edges;       // bevel e loop cut
  } meshOp;
  // P3a: gizmo do Mesh Editor. Modo (0 mover, 1 girar, 2 escalar) e sessao de arrasto com a malha de previa em memoria.
  int meshGizmoMode = 0;
  bool meshSceneEdit = false;   // "Editar malha na cena": edita a malha selecionada na Scene, na posicao real (sem isolar)
  mesh_edit::GizmoDrag meshDrag;
  tool::Entity meshDragEntity{};                       // objeto que esta sendo arrastado
  const MeshRenderer* meshPreviewFor = nullptr; // MeshRenderer que enxerga a previa (so comparado, nunca lido)
  bool meshPreviewOn = false;                          // meshOf devolve a previa enquanto o arrasto mudou a malha
  // Malha mostrada ligada a de poligonos, em cache: refeita quando a malha, a revisao ou a contagem mudam (meshTopology).
  mesh_poly::ShownTopology meshTopo;
  const tool::Mesh* meshTopoOf = nullptr;
  const std::uint32_t* meshTopoIdx = nullptr;   // o endereco da malha pode ser reaproveitado; o dos indices confirma
  tool::u32 meshTopoRev = 0;
  std::size_t meshTopoTris = 0;
  bool showSpriteUiDiagnostics = false;
  bool showNode = false;   // janela Node (edicao individual)
  // Isolamento da janela Node: objeto raiz cuja subarvore e a unica desenhada/clicavel na Scene (vazio = sem isolamento).
  // So afeta a vista; a cena salva nao muda.
  tool::Entity isolatedRoot{};
  // true se o isolamento esta ativo e `e` fica fora da subarvore isolada (a Scene nao o desenha nem o seleciona).
  bool hiddenByIsolation(tool::Entity e);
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
  editor::game_grid::GameGrid gameGrid[4];                              // uma malha por camera do Game dividido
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
  void evictChunkCache();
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
  tool::Entity makeVoxel(const char* name, int cx, int cz, bool terrain);
  // Mapa de teste: side x side chunks de terreno (16x16x16 blocos cada), centrado na origem. Substitui os chunks que
  // ja existem. Cada chunk e uma entidade: o custo cresce com side^2. Use a Draw distance para ver so o que esta perto.
  int generateChunkMap(int side);
  static constexpr float kSphereFarDistance = 25.f;   // metros; alem disso a esfera usa a malha simples

  tool::Mesh cylinder = tool::Mesh::cylinder(0.5f, 1.f), cone = tool::Mesh::cone(0.5f, 1.f), capsule = tool::Mesh::capsule(0.35f, 1.f),
           wheel = tool::Mesh::wheel(), triPrism = tool::Mesh::prism(3, 0.5f, 1.f), hexPrism = tool::Mesh::prism(6, 0.5f, 1.f); // formas extras (shape 4..9)
  ViewTex sceneTex, gameTex[4], meshTex;
  SceneCamera view;   // camera da janela Scene (orbita e voo): scene_camera.hpp
  bool showGridScene = true, showGridGame = false, showGizmos = true;
  SelectionStyle selectionStyle = SelectionStyle::Outline;   // destaque do selecionado na Scene (barra da Scene e Settings)
  bool showPostInScene = true; // aplicar o pos-processamento GLOBAL tambem na janela Scene
  CanvasSceneView canvasView; LayerSpotlight spotlight;    // Scene: apaga o que esta fora da camada aberta na Hierarchy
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

  // execucao (Play)
  bool playing = false;
  // Variaveis do jogo (SavePoint/UI/Narrative) e eventos de UI da ultima passada (limpos a cada quadro de Play).
  ShadowSignatures shadowSigs;   // assinatura (casters + luz) do ultimo shadow map, por renderer/vista (sleeper de sombras)
  std::unordered_map<std::string, float> vars;
  // Eventos enviados a objetos (acao "send" do Narrative / futuro script): fila por objeto, limpa a cada Play.
  std::unordered_map<uint32_t, std::vector<std::string>> objectInbox;
  std::vector<std::string> narrPending;   // eventos do Narrative a disparar DEPOIS do quadro (evita reentrar no runtime)
  // Scripts ToolObject (QuickJS): so ativos durante o Play. Pedidos dos scripts entram na fila e sao aplicados depois do quadro.
  std::unique_ptr<ScriptWatchdog> scriptWatchdog;   // antes do scriptHost, que o usa ate no destrutor; nulo sem janela
  ScriptHost scriptHost;
  std::vector<std::pair<tool::Entity, float>> scriptDelayed;   // destroy(segundos) pendentes
  ScriptHost::Entry scriptEntryFor(tool::Entity e);
  void startScripts(); void checkAllScripts(); void tickScripts(float dt); void applyScriptCmds(); void fillScriptInput();
  void scriptCall(ScriptHost::Inst& in, int what, float dt, const std::string& ev);   // what: 1 evento, 2 update
  // copia um objeto (sem gravar arquivos de script novos). newName: nome da copia ("" = mantem o nome);
  // pos: posicao local da copia (nullptr = mantem a do original).
  tool::Entity spawnCopy(const std::string& name, const std::string& newName = std::string(), const float* pos = nullptr, tool::Entity shooter = {});   // molde com Projectile: dispara e nao devolve objeto
  void stopScripts() { scriptHost.close(); scriptDelayed.clear(); if (scriptWatchdog) scriptWatchdog->stop(); }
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
  using Bounds = editor::Bounds;
  using BoundsEntry = editor::BoundsEntry;
  std::unordered_map<const tool::Mesh*, BoundsEntry> boundsCache_;   // esfera de cada malha (para o frustum culling)
  // Cache de matrizes mundiais por quadro de preparacao: vetor plano indexado por e.index (sem alocar no por objeto).
  using WorldMatSlot = editor::WorldMatSlot;
  std::vector<WorldMatSlot> renderWorldMatCache_; LocalMatCache wmLocal_{devFlags().hierFast};   // wmLocal_: experimental, hier_fast.hpp
  std::uint32_t renderWorldMatStamp_ = 0;
  bool renderWorldMatCacheActive_ = false;
  // Hash dos casters de sombra calculado uma vez por vista e compartilhado entre a assinatura do sol e a das luzes pontuais.
  // Assinaturas por valor dos vetores densos de Transform e Parent (ver beginWorldMatFrame): o cache de matrizes mundiais
  // vale ENTRE quadros e vistas enquanto elas nao mudarem. Exatas para qualquer caminho de escrita (nao dependem de API).
  // VERSOES vistas na ultima construcao do cache (World::epochOf / structuralEpoch): sem mudanca = cache valido, custo O(1).
  std::uint64_t worldTxEpoch_ = 0, worldParEpoch_ = 0, worldStructEpoch_ = 0; bool worldMatBuilt_ = false;
  // Cache dos pedacos de multimaterial por objeto (chave = indice da entidade). So e usado na thread de desenho.
  using SlotCacheEntry = editor::SlotCacheEntry;
  std::map<std::uint32_t, SlotCacheEntry> slotCache_;
  std::uint32_t slotRevision_ = 0x40000000u;   // base das revisoes dos pedacos (longe das revisoes das malhas comuns)
  // Pedacos de um objeto com varios slots; refaz so quando a malha, a revisao ou as faces mudam.
  const std::vector<mesh_slots::SlotPart>& slotPartsOf(tool::Entity e, const tool::Mesh& base, const MeshSlotsComp& ms);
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
  using ValueSums = editor::ValueSums;
  ValueSums valueSumsNow();
  using VersionSample = editor::VersionSample;
  VersionSample versionSample_;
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
  using RtSigMesh = editor::RtSigMesh;
  struct { bool valid = false; std::array<std::uint64_t, 17> key{}; std::uint64_t sig = 0, changes = 0; bool meshesValid = false; std::vector<RtSigMesh> meshes; } rtSigCache_;   // ver rtSignature
  std::uint64_t lpGpuSentSig_ = 0;
  std::uint64_t lpEmSentSig_ = 0; bool lpEmSentValid_ = false;
  RtEmissiveSet rtEmissive_;
  std::vector<LightPrism::Rt::Triangle> rtTris_;                       // buffer reutilizado entre quadros para evitar alocacoes
  // Dados por triangulo do BVH (cor base, normal e emissao) para os efeitos RT: mesma ordem dos triangulos do BVH.
  std::vector<tool::RtTriInfo> rtTriInfo_;
  using RtBvhAsyncResult = editor::RtBvhAsyncResult;
  std::vector<float> rtLastVerts4_;
  using RtLocalTri = editor::RtLocalTri;
  using RtRec = editor::RtRec;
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
  using Rt2Blas = editor::Rt2Blas;
  using Rt2Inst = editor::Rt2Inst;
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
  using Rt2Pending = editor::Rt2Pending;
  std::vector<Rt2Pending> rt2Pending_;
  void pickupRtBvhAsync();
  void collectRtBvhIncremental(std::uint64_t& topo);
  void collectRtBvhFull(std::uint64_t rtMask, std::uint64_t& topo, const RtPieceEmitter& emitPieces);
  void launchRtBvhAsyncBuild(std::vector<LightPrism::Rt::Triangle> trisSnap, std::vector<tool::RtTriInfo> infoSnap,
                             std::uint64_t sig, std::uint64_t topo, LightPrism::Rt::BvhBuild mode,
                             bool wantFlat, bool fromSahRefit);
  void finishRtBvhUpdate(std::uint64_t sig, std::uint64_t topo, bool wantFlat);
  void syncRtBvh(std::uint64_t sig, bool wantFlat, const RtPieceEmitter& emitPieces);
  void pickupRt2Pending();
  void repackRt2Gpu();
  void syncRt2Incremental(std::uint64_t sig);
  void collectRt2Full(const RtPieceEmitter& emitPieces, std::vector<const tool::Mesh*>& todo);
  void buildRt2BlasBatch(const std::vector<const tool::Mesh*>& todo, bool& needFilter);
  void finalizeRt2Tlas(std::uint64_t sig, bool needFilter);
  void syncRtTwoLevel(std::uint64_t sig, const RtPieceEmitter& emitPieces);
  std::size_t rt2AsyncTris_ = 80000;   // acima disto a BLAS vai para segundo plano (testes baixam o valor para exercitar o caminho)
  std::uint32_t blasBuilds = 0, tlasBuilds = 0, tlasRefits = 0;   // contadores do caminho de dois niveis (diagnostico e testes)
  std::uint32_t tlasBuildSah = 0, tlasBuildStruct = 0;            // motivo do rebuild de TLAS: SAH degradado (dinamico) vs mudanca estrutural (auditoria P0)
  std::uint32_t rtStructCollects_ = 0;                            // coletas estruturais completas do TLAS (diagnostico do stutter "laranja+azul": quantas vezes o portao incremental caiu)
  std::uint8_t rtStructReasonLast_ = 255;                         // ultima chave que forcou a coleta: 0..16 = indice de rtSignature (makeKey); 200=malha, 201=rtMovedAll, 202=rt2RecsValid, 203=1a vez
 std::vector<std::string> uiEvents;
  ScriptNameIndex<Name, tool::Entity> nameIndex;   // findByName
  // Particulas (biblioteca tool::particles, componente ParticleFxComp): sistema CPU por entidade + quads do ultimo quadro.
  // updateFx avanca a simulacao; submitFx entrega os quads ao GpuRenderer (ver fx_particles.hpp).
  using FxRuntime = editor::FxRuntime;
  std::vector<tool::particles::ParticleSystem*> fxUpdateBatch_;
  std::unordered_map<uint32_t, FxRuntime> fxRt;          // por indice de entidade
  uint32_t fxFrame = 0;
  bool fxRender = true;                                  // false: so simula, sem entregar quads ao renderer (medicao A/B)
  tool::u64 fxQuadsLast = 0;                             // quads entregues ao renderer no ultimo submitFx
  void updateFx(float dt);
  void submitFx(const tool::Camera& cam);
  // Narrative Controller em execucao (so durante o Play) + codigo da cena
  using NarrRun = editor::NarrRun;
  std::unique_ptr<NarrRun> narrRun;
  bool ensureSceneCode(); void openSceneNarrative(); tool::Entity findByName(const std::string& n);
  void startNarrative(); void syncNarrativeVars(); void tickNarrative(float dt, const std::vector<std::string>& events);
  void narrativeAction(const std::string& name, const std::string& arg); void onCreated(tool::Entity e, const std::string& templateName = "");
  bool paused = false, stepOnce = false;   // Pause: congela fisica/tools/sol; Step avanca 1/60 s
  // Entrada (Input Map) e Play
  InputMap inputMap = InputMap::defaults();   // Project/input_map.json
  tool::InputSystem input;                    // acoes "Player 1/jump"... (preenchido por tick() durante o Play)
  tool::RawInput rawInput; GameScreenInput screenInput; bool inputRead = false;   // teclas e controle; mouse e dedos na tela do jogo; ja lido neste quadro
  InputSampler sampler;
  bool injectInput = false;                   // testes: nao ler o SDL, usar rawInput como esta
  bool uiTyping = false;                      // a UI esta recebendo texto: o jogo nao le o teclado
  PlayRuntime play;                           // fisica + estado do Play (so durante o Play)
  void applyInputMap() { inputMap.apply(input); } void readPlayInput();
  float sunRuntime = 0.f;   // horas do jogo decorridas desde o Play (o relogio do sol faz o loop em dayHours)
  // Sondas de reflexo (plano 43, escopo 2): uma entrada por LightProbeComp, com o atlas RGBA8 (3 x 2 faces) e o progresso.
  // sh = luz indireta da sonda (SH9 de irradiancia, E/pi) calculada do atlas quando a captura termina.
  using ProbeBake = editor::ProbeBake;
  std::vector<ProbeBake> probeBakes_;
  bool probeBaking_ = false;               // true durante a captura: renderScene nao escolhe sonda nem captura outra
  bool probeStepDone_ = false;             // uma face por quadro: reseta em beginRenderStatsFrame
  tool::AudioSystem audio;
  tool::VoiceId previewVoice{};
  using PlayingSource = editor::PlayingSource;
  std::vector<PlayingSource> playingSources;   // sons do Play: acha os que ficaram sem dono (objeto apagado, componente tirado)

  // API grafica: 0 = Software (CPU); 1 = Vulkan; 2 = OpenGL; 3 = D3D12 (so Windows)
  int apiChoice = 0, apiActive = 0;   // apiActive: API em uso; apiChoice: o que esta ativo agora (0 = CPU)
  int apiRequested = 0; bool apiByUser = false; std::vector<std::string> recentProjects;   // API gravada (sobrevive a uma falha) e se foi a pessoa que escolheu; ultimos projetos abertos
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
  std::array<std::uint64_t, 8> gpuMotionKey_{};   // versoes/estado que geraram a cena persistente atual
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
  using EmEntry = editor::EmEntry;
  std::vector<EmEntry> emEntry_;
  std::unordered_map<std::uint32_t, std::vector<tool::render::ProxyHandle>> emMultiParts_;   // submeshes extras (parte 1..N-1) de modelos multi-material no EM GPU
  using EmStaticBatch = editor::EmStaticBatch;
  std::vector<EmStaticBatch> emStaticBatches_;       // lotes espaciais 16m de nos estaticos (shape=3, node>=0) com count==1
  std::vector<std::uint32_t> emStaticMembers_;       // entidades absorvidas pelos lotes atuais (state == 4)
  bool emStaticDirty_ = true;
  bool emDeferStaticBatch = false;
  std::size_t emStaticBatchCount() const { return emStaticBatches_.size(); }
  std::vector<tool::Entity> emCpuList_;            // MeshRenderer que o EM NAO cobre (translucidos, emissivos, selecionado, no de modelo, sem malha): a CPU desenha
  std::vector<tool::Entity> emShadowList_;         // donos de proxy que projetam sombra: a CPU manda so a sombra (EM3 move isso para a GPU)
  // Por entidade VoxelChunk: ate kBlockTypes-1 proxies no EntityManager (um por tipo de bloco nao vazio),
  // entrando no Mega-Buffer, Hi-Z Occlusion, CSM GPU e geracao automatica de LOD0/LOD1/LOD2.
  using EmChunkEntry = editor::EmChunkEntry;
  std::unordered_map<std::uint32_t, EmChunkEntry> emChunks_;
  std::vector<tool::render::ProxyHandle> emCrowd_;   // Tier::CrowdMass (proxies 100% GPU no EntityManager, custo 0 de ECS/CPU)
  std::vector<tool::render::ProxyHandle> emGrass_;   // Tier::CrowdMass de grama (test terrain2: losango 4 pontas 100% GPU)
  using GrassBladeInstance = editor::GrassBladeInstance;
  std::vector<GrassBladeInstance> grassData_;        // fonte persistente da grama: sobrevive a rebuild do emStore_ (assetsChanged/troca de API)
  std::uint64_t emGrassStoreUid_ = 0;                // uid do emStore_ onde emGrass_ foi registrado
  tool::Mesh grassBladeMesh_;                        // malha estatica da grama (4 vertices, 2 tris, dupla face)
  using TerrainJob = editor::TerrainJob;
  TerrainJob terrainJob_;
  using CloudsJob = editor::CloudsJob;
  CloudsJob cloudsJob_;
  using ChunkJob = editor::ChunkJob;
  ChunkJob chunkJob_;
  using CrowdJob = editor::CrowdJob;
  CrowdJob crowdJob_;
  std::uint32_t emChunkSeenStamp_ = 0;
  std::array<std::uint64_t, 13> emKey_{}; bool emKeyValid_ = false;   // versoes da ultima sincronizacao: igual = nada a fazer (O(1))
  std::uint32_t emSeenStamp_ = 0;
  std::uint64_t emChangeMark_ = 0;                 // cursor do World::changeMark da ultima sincronizacao do EM (so o que mudou depois dele)
  std::uint32_t emCandStamp_ = 0;                  // carimbo de candidatos da sincronizacao incremental atual
  std::vector<std::uint32_t> emCandScratch_;       // candidatos (indices de entidade) reusados entre quadros
  using EmSyncWork = editor::EmSyncWork;
  using EmGridKeyHash = editor::EmGridKeyHash;
  using EmSyncScratch = editor::EmSyncScratch;
  EmSyncScratch emScratch_;
  tool::Entity emPrevSelected_{};
  using EmSyncStats = editor::EmSyncStats;
  EmSyncStats emSync_;   // scanMs = passada paralela, applyMs = passada serial
  void emReset();                                  // descarta o Entity Manager (nova cena / nova GPU): o proximo emSyncScene recria tudo
  void emSyncScene();                              // registra/remove/atualiza proxies das entidades que mudaram (em_sync.hpp)
  // Tabela por objeto de SSS/SSP (slot 0 = mundo/desligado, 1..63 = perfis locais deduplicados para GPU & EntityManager).
  static constexpr std::size_t kMaxSssProfiles = 64u;
  std::array<tool::SssProfileGPU, kMaxSssProfiles> sssProfileTable_{};
  tool::u32 sssProfileCount_ = 1u;
  bool anyPhysicalSss_ = false, sssOverflowWarned_ = false;
  std::uint64_t sssTableSig_ = 0;
  std::array<std::uint64_t, 4> sssBuildKey_{};
  bool sssBuildKeyValid_ = false;
  std::vector<tool::u8> sssSlotByEntity_;
  std::vector<tool::Entity> physicalSssEntities_;
  std::uint64_t sssCurveHash() const;
  bool fillLocalSss(tool::Entity e, const MeshRenderer& mr, tool::Material::LocalSss& out) const;
  void applyLocalSssToMaterial(tool::Entity e, const MeshRenderer& mr, tool::Material& m) const;
  void rebuildSssProfileTable();
  // GI por sondas (gi_sync.cpp).
  using GiState = editor::GiState;
  GiState gi_;
  void giSync(const tool::Camera& cam, int vi, const tool::Light* sun, const tool::Vec3& ambient);
  void drawGiDebugProbes(const tool::Camera& cam, const tool::Frustum& frustum);
  tool::Vec3 giTextureMean(const tool::Texture* t);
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
  bool fsr4Supported() const;
  // Frame generation (FSR 3.1): ainda nao consultado/integrado, entao sempre false.
  bool frameGenSupported() const;
  // Algum FSR esta controlando a escala de render somente quando ha upscaler GPU ativo (nunca reduz resolucao sem upscale!).
  bool fsrControlsScale() const { return fsr1Usable(); }
  // Escala de render efetiva: o UNICO lugar que decide entre o slider e o FSR (usa effectiveRenderScale de project.hpp).
  float renderScaleNow() const;
  bool fsr4NoteShown = false;   // o aviso "FSR 4 ainda nao e aplicado" sai uma unica vez no console
  // Consulta o suporte ao FSR 4 uma vez por dispositivo Vulkan (initVulkan cria o contexto e consulta o driver).
  FsrSupport fsrSupport;   // estado do FSR 4 (consulta do driver, contexto, status)
  void probeFsr4();
  // FSR 4 de verdade (FFX temporal com velocidade e jitter): so no Vulkan com o contexto pronto. Em D3D12 o toggle vale como FSR 1.
  bool fsr4Native() const;
  // Em todas as APIs de GPU (Vulkan, D3D12, D3D11 e OpenGL) o FXAA roda 100% na GPU (sem fallback de CPU).
  bool gpuFxaaActive() const { return apiActive != 0 && aaMode == 1; }
  // Em modo GPU, escala/AA/FSR rodam na GPU (zero-copy + FSR/FXAA GPU); software scaling so no modo Software (CPU).
  bool softScaling() const { return apiActive == 0 && (upscaleMode != 0 || aaMode != 0); }
  // Converte a imagem renderizada (rw x rh) para a janela (w x h): upscaling + AA (AA na CPU so no modo Software apiActive == 0).
  const tool::u8* finishView(std::vector<tool::u8>& dst, const tool::u8* src, int rw, int rh, int w, int h);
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
  bool fixedRes(int& w, int& h) const { const auto& s = projSettings.screen; return ::editor::settings_model::FixedGameSize(s.resMode, s.customW, s.customH, w, h, s.shape); }
  std::string apiStatus = "Software (CPU)";
  std::unique_ptr<tool::rhi::IDevice> gpuDev;
  tool::GpuRenderer gpu;
  static constexpr tool::u32 kFxEcsWorldBudget = 4000000u;
#if defined(TOOL_EDITOR_GPU)
  std::unique_ptr<tool::particles_ecs::GpuBackend> fxEcsGpu;   // declarado apos gpuDev (destruido antes dele)
#endif
  std::unique_ptr<tool::particles_ecs::ParticleWorld> fxEcsWorld;   // declarado apos fxEcsGpu (solta buffers antes do backend)

  void fxEcsReleaseGpu();
  void fxEcsSyncBackend();
  std::size_t fxRuntimeAlive(const FxRuntime& rt) const;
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
  tool::rhi::TextureId viewCopy_[6]{};         // copia por vista: 0 = Scene, 1 a 4 = Game, 5 = Mesh Editor
  bool viewCopyFailed_ = false;
  // Liga a imagem recem-desenhada (lastGpuViewTex) na textura da vista, sem passar pela CPU.
  void attachView(ViewTex& t, int slot);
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
  const char* zeroCopyBlocker(int vi) const;
  bool canZeroCopyView(int vi) const { return zeroCopyBlocker(vi) == nullptr; }
  std::uint64_t viewCopyRetryFrame_ = 0;
  const char* zcWhyLogged_[2] = {nullptr, nullptr};   // ultimo motivo logado por vista (evita repetir a cada quadro)
  SDL_Window* mainWindow = nullptr;
  void* presentHandle = nullptr;          // HWND em que o dispositivo apresenta; o uiHook preenche em ReleaseWindow (present_window.hpp)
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

  void waitRtBvhAsync();

  // ---------------------------------------------------------------- API grafica
  void shutdownGpu();
  std::string fallbackReason_;
  void fallbackToCpu(const std::string& reason);
  void beginRenderStatsFrame();
  void endRenderStatsFrame() {
    if (gpuDev) gpuDev->endFrame();
  }
  static const char* apiName(int c) {
    return c == 0 ? "Software (CPU)" : c == 1 ? "Vulkan" : c == 2 ? "OpenGL" : c == 3 ? "Direct3D 12" : "Direct3D 11";
  }
  // Pedido de troca: responde na hora (o radio ja mostra a escolha) e deixa a troca pesada para o inicio do proximo
  // quadro, depois que a interface desenhou o aviso. Pedidos seguidos valem so o ultimo.
  void requestApi(int choice);
  // Dispositivo perdido: joga fora tudo que vive nele e cria outro (applyApi). Devolve true se havia perda.
  std::chrono::steady_clock::time_point lastDeviceLoss_{};
  bool recoverLostDevice();
  // Chamado no comeco de cada quadro: aplica a troca pendente depois de um quadro com o aviso.
  void applyPendingApi();
  // Troca a API grafica em execucao; se falhar, volta para o renderizador em CPU e mostra o motivo.
  void applyApi(int choice);

  // ---------------------------------------------------------------- objetos
  tool::Entity make(const char* name, bool withTransform = true) { return ObjectFactory::make(scene, name, withTransform); }
  // Camada de renderizacao do objeto (0 = Default se nao existir ou se a camada foi apagada).
  std::uint32_t entityRenderLayer(tool::Entity e) const;
  std::uint32_t subtreeVisitStamp_ = 0;
  std::vector<std::uint32_t> subtreeVisited_;
  // Coleta subarvore em ordem topologica em O(K) quando wmFirstChild_/wmNextSib_ estao sincronizados (ou 1 passada O(N_parent + K) caso contrario),
  // com guarda de visitados O(1) contra qualquer ciclo corrompido em Parent.
  void collectSubtree(tool::Entity root, std::vector<tool::Entity>& order, std::vector<int>* parentIdx = nullptr, bool skipEm = false);
  // Define a RenderLayer do objeto e propaga para TODOS os descendentes (filhos) em O(K); mudar um filho NAO altera o pai.
  void setEntityRenderLayer(tool::Entity e, std::uint32_t layerId);
  // Apos apagar uma camada (ou todas), realoca objetos que apontavam para camada inexistente de volta para Default (0).
  void sanitizeDeletedRenderLayers();
  // Script ToolObject: opcional (assets/Scripts). Encaminhado para ObjectFactory (Passo 1b).
  void attachScript(tool::Entity e) { ObjectFactory::attachScript(scene, project, e); }
  void cloneScript(tool::Entity c) { ObjectFactory::cloneScript(scene, project, c); }
  void releaseScript(tool::Entity e) { ObjectFactory::releaseScript(scene, project, e); }
  tool::Entity makeMesh(const char* name, int shape, float x, float y, float z) { return ObjectFactory::makeMesh(scene, name, shape, x, y, z); }
  tool::Entity makeSprite(const char* name, float x, float y, float z) { return ObjectFactory::makeSprite(scene, name, x, y, z); }
  tool::Entity makeCamera(bool principal) { return ObjectFactory::makeCamera(scene, principal); }
  tool::Entity makeCamera2D() { return ObjectFactory::makeCamera2D(scene); }
  tool::Entity makeCanvas(); void groupCanvases(); int organizeObjects(std::string& err);   // scene_organize.cpp
  tool::Entity makeGlobalLight() { return ObjectFactory::makeGlobalLight(scene); }
  tool::Entity makePointLight() { return ObjectFactory::makePointLight(scene); }
  tool::Entity makeAudio(const std::string& clipRel) { return ObjectFactory::makeAudio(scene, clipRel); }
  // Modelo importado: um objeto "pai" e um objeto por no do arquivo, ligados por Parent (editor_hier.hpp).
  tool::Entity makeModel(const std::string& rel);
  void assignAsset(const std::string& rel) { if (std::find(sceneInfo.assets.begin(), sceneInfo.assets.end(), rel) == sceneInfo.assets.end()) sceneInfo.assets.push_back(rel); }
  // --- Entity Manager (M8): objeto unico por cena, sem apagar nem duplicar; script em <projeto>/Scripts ---
  bool isEntityManager(tool::Entity e) { return scene.world().alive(e) && scene.world().has<EntityManagerTag>(e); }
  tool::Entity entityManager();
  // Garante UM Entity Manager na cena (cria se faltar; marcas repetidas viram objetos comuns) ligado ao EntityManagerScript.
  tool::Entity ensureEntityManager();
  // [visible] (M9): rele o script do objeto e atualiza as variaveis do Inspector (so reanalisa se o arquivo mudou).
  // Devolve o componente (nullptr se o objeto nao tem script ou o script nao declara variaveis).
  ScriptVars* refreshScriptVars(tool::Entity e);
  struct ScriptVarsStamp { std::string path; fs::file_time_type time{}; bool valid = false; };
  inspector_cache::IntervalGate scriptStatGate_;   // Q-210b: intervalo do stat de script
  std::unordered_map<std::uint64_t, ScriptVarsStamp> scriptVarsStamp_;   // ultima leitura do script por objeto

  // Make Script Unique (Copy-on-Write): separa o script compartilhado criando copia propria em disco sob demanda.
  void makeScriptUnique(tool::Entity e) { cloneScript(e); }

  // shareScript = true (Flyweight / Copy-on-Write): compartilha o mesmo .tool.cpp sem duplicar arquivo em disco.
  tool::Entity duplicate(tool::Entity e, bool shareScript = false) { return ObjectFactory::duplicate(*this, e, shareScript); }
  void destroy(tool::Entity e);                     // apaga o objeto e todos os seus filhos (editor_hier.hpp)
  // --- hierarquia pai/filho (editor_hier.hpp) ---
  tool::Entity parentOf(tool::Entity e);            // pai valido ou {}
  tool::Mat4 worldMatWalk(tool::Entity e);          // matriz de mundo sem cache (sobe a cadeia de pais)
  tool::Mat4 worldMat(tool::Entity e);              // matriz de mundo (compoe os pais; sem pai = a propria)
  bool drawsAlone(tool::Entity e, std::uint64_t inFront) const { return e == selected || ((inFront >> (entityRenderLayer(e) & 63u)) & 1ull); }   // fora do lote da GPU
  tool::Mat4 viewMat(tool::Entity e, const tool::Mat4& w) const { return onTop_.mask && onTop_.covers(entityRenderLayer(e)) ? onTop_.apply(w) : w; }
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
  void createDefaultContent2D();
  // Perfil de cena 2D: liga a vista 2D do editor e desliga os recursos 3D pesados (sombra, SSAO, oclusao, bloom, nevoa, skybox).
  // Cameras viram ortograficas. Valores ficam em sceneInfo (gravados no salvar), como o perfil 2D do projeto.
  void applyScene2DProfile();
  // Troca o tipo da cena aberta (botao 2D/3D da barra). Ao ligar 2D aplica o perfil leve; ao desligar so volta a vista 3D.
  void setSceneType2D(bool on);
  void createDefaultContent();

  // ---------------------------------------------------------------- cenas
  void refreshScenes();
  // Salvar, abrir e criar cenas: editor_scene_file.cpp. false = nao gravou/abriu; o motivo fica em statusLine.
  bool saveScene();
  bool openScene(const std::string& name, bool saveCurrent = true);
  bool openFirstScene(const std::string& want);   // abre `want`, ou a primeira que abrir, ou cria uma com nome livre
  bool newScene(const std::string& name, bool twoD = false);   // twoD: conteudo leve e camera ortografica
  void startNewScene(const std::string& name, bool twoD);      // so monta; quem chama salva
  std::function<void(const std::string&)> loadProgress;   // abertura: avisa cada asset pesado (main.cpp bombeia eventos e mostra a etapa)
  void preloadSceneAssets();   // scene_logic.cpp
  // Define a config personalizada de uma cena (janela Scenes, engrenagem). `path` vazio = padrao do jogo.
  // Cena aberta: grava em sceneInfo e salva a cena (nao ha flag de "modificada": o save e o jeito de persistir).
  // Outra cena: altera so a chave "presetPath" no arquivo dela, sem abri-la. true se gravou.
  bool setScenePreset(const std::string& name, const std::string& rawPath);
  // ---------------------------------------------------------------- cameras
  // --- tags com significado para a engine ("Principal", "player", "enemy") e seus apelidos (Settings > Tags) ---
  // Ids de TODAS as tags que a engine deve tratar como `builtin`: ela mesma + as ligadas a ela. So consulta: nao cria tags.
  std::vector<tool::TagId> tagIdsFor(const std::string& builtin);
  // O objeto tem a tag pre-definida OU algum apelido ligado a ela? (ex.: hasTagLinked(e, "player") vale para "jogador")
  bool hasTagLinked(tool::Entity e, const std::string& builtin);
  // Renomeia uma tag em todos os objetos (a cena aberta) e nos arquivos das outras cenas; atualiza as ligacoes.
  // Tags pre-definidas ("Principal", "player", "enemy") nao podem ser renomeadas.
  bool renameTag(tool::TagId id, const std::string& to);
  static bool ed_isBuiltin(const std::string& n) { return isBuiltinTag(n); }
  std::vector<tool::Entity> principalCameras(); void setSplitScreen(tool::Entity e, bool on);   // cameras do jogo na ordem dos jogadores
  bool isPrincipal(tool::Entity e) { return hasTagLinked(e, "Principal"); }
  void setPrincipal(tool::Entity e, bool on);

  // ---------------------------------------------------------------- camera da janela Scene (orbita ou navegacao livre)
  // Distancia de desenho da cena (Draw distance, em Settings): sobrescreve o Far de cada camera quando > 0.
  tool::Camera withDrawDistance(tool::Camera c) const { if (sceneInfo.render.drawDistance > 0.f) c.farZ = sceneInfo.render.drawDistance; return c; }
  void applyProjectModeDefaults();
  // Duplo clique na hierarquia: leva a camera do editor ate o objeto (tamanho do objeto define a distancia).
  void focusOn(tool::Entity e);

  // ---------------------------------------------------------------- renderizacao
  // Junta as luzes da cena. A primeira Global Light e o "sol": e a unica que projeta sombras.
  // `sunIdx` = posicao do sol em `lights` (-1 se nao ha sol).
  // Esfera (centro + raio) da malha, em espaco local. Cacheada por malha (refeita se a malha for recarregada).
  // Malha simplificada de `m`, refeita so quando a malha original muda ou a quantidade muda. Custa caro: fica em cache.
  const tool::Mesh& simplifiedMesh(const tool::Mesh& m);
  // Malha usada para desenhar: a original perto da camera; alem de simplifyDistance, a versao simplificada (desligada quando EM GPU esta ativo).
  const tool::Mesh& pickMesh(const tool::Mesh& m, tool::Entity e, const tool::Camera& cam);

  Bounds meshBounds(const tool::Mesh& m);
  // 6 planos do frustum (normalizados) a partir de view*proj. Usa o plano "near" de GL (-1..1): conservador tambem para D3D (0..1).
  static std::array<tool::Vec4, 6> framePlanes(const tool::Camera& cam, int w, int h);
  // Q-217: ligado so durante o render do Mesh Editor. A vista usa o rig de estudio (mesh_studio_rig.hpp) e ignora luzes,
  // ceu, sondas de reflexo e GI da cena. O main liga/desliga em volta de renderView (RAII).
  bool meshStudioView = false;
  bool skyActive() const { return sceneInfo.sky.enabled && !meshStudioView; }
  void collectLights(std::vector<tool::Light>& lights, tool::Vec3& ambient, int* sunIdx = nullptr);
  // Quad de sprite (shape 10) no plano XY, com o pivo em `pivot` (0..1). Tamanho 1 x 1 como o cubo. Um quad por pivo
  // (chave com 3 casas): std::map mantem os ponteiros validos enquanto o editor vive.
  const tool::Mesh* spriteMeshOf(int packedPivot);

  const tool::Mesh* meshOf(const MeshRenderer& mr, tool::Vec3* tint = nullptr);

  // Malha de um MeshRenderer escolhida pela distancia da camera. So a esfera tem nivel de detalhe.
  const tool::Mesh* lodMeshOf(tool::Entity e, const MeshRenderer& mr, const tool::Camera& cam);

  // Assinatura da geometria que o RT enxerga: objetos visiveis, malhas e transformacoes (muda = BVH refeito).
  // Varrer 100 mil instancias (matriz + 16 floats cada) custava ~17 ms POR QUADRO mesmo com a cena parada (doc 74, P2b):
  // por isso o valor e guardado e so recalculado quando alguma VERSAO de componente/asset mudou (padrao do em_sync).
  // `full`: varre a cena para um hash por valor (usado pelo caminho de emissores DXR, que nao passa pela coleta da BVH).
  std::uint64_t rtSignature(bool full = false);

  // Assinatura do que define o mapa de sombras: sol, objetos ativos que projetam, camera e ajustes da Light Prism.
  // Igual ao quadro anterior = os mapas de sombra sao reaproveitados (ver renderScene).
  // Parte da assinatura SEM camera/tamanho: o cache por cascata do renderizador compara a matriz de cada cascata a parte,
  // entao mover a camera so refaz as cascatas cuja matriz mudou (nunca 0: 0 significa "desconhecida" no renderizador).
  std::uint64_t shadowContentKey(const tool::Camera& cam, const std::vector<tool::Light>& lights);

  std::uint64_t shadowSignature(const tool::Camera& cam, int w, int h, const std::vector<tool::Light>& lights);

  // Hash de todos os casters. Dentro de renderScene e calculado UMA vez por vista (o sol e as luzes pontuais
  // compartilham o resultado: antes o laco O(N) rodava duas vezes por quadro). Fora do renderScene, sempre recalcula.
  std::uint64_t casterHash(const tool::Camera& cam);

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
  std::uint64_t pointShadowSignature(const tool::Camera& cam, const tool::LightFrame& lf);

  // Renderiza a cena para um buffer RGBA w*h.
  // `zone` = onde contar o tempo no Profiler; `fx` = pos-processamento a aplicar na imagem pronta (nullptr = nenhum).
  // ---- Sondas de reflexo (plano 43, escopo 2) ----
  // Uma entrada por sonda. A captura anda uma face por quadro (nextFace); o atlas vai para a GPU com updateTexture (sem criar
  // textura no meio da sessao). So entra na selecao depois de as 6 faces estarem prontas (complete).
  // Cena nova ou aberta: as capturas antigas nao valem mais.
  void clearProbeBakes() { probeBakes_.clear(); }

  bool hasProbeBake(tool::Entity e) const {
    return std::any_of(probeBakes_.begin(), probeBakes_.end(), [e](const ProbeBake& pb) { return pb.e == e; });
  }

  // Pede a captura completa da sonda (6 faces, uma por quadro). O atlas antigo continua valendo ate cada face ser trocada.
  // Liga ou desliga o espelho planar de um objeto com malha (docs/planos/54). Ligar cria o componente com os padroes.
  void setPlanarMirror(tool::Entity e, bool on);
  // Liga ou desliga o ajuste de pivo e eixos (MeshImportFix) de um objeto com malha. Ligar cria com os padroes (sem efeito no desenho).
  void setImportFix(tool::Entity e, bool on);

  bool bakeLightProbe(tool::Entity e);

  // Captura UMA face da primeira sonda pendente (chamado uma vez por quadro). Custo: um renderScene de face_size x face_size.
  void captureProbeFace();

  // Sonda do quadro: a mais proxima da camera dentro do raio de influencia (so as completas). O atlas so vai para a GPU quando a escolha muda.
  // Oclusao da sonda: a luz indireta so entra se nenhuma parede cortar o caminho entre a camera e o centro da sonda.
  // As paredes sao as caixas (AABB no mundo) das malhas da cena; a propria sonda e as caixas que contem a camera ou o centro
  // da sonda sao ignoradas. Aproximacao barata: uma caixa por objeto, sem teste triangulo a triangulo.
  bool probeLineBlocked(tool::Vec3 a, tool::Vec3 b, tool::Entity self);

  // Sonda de luz indireta ativa para a camera. Dentro do raio a luz indireta tem peso que sobe na faixa de transicao (Transition),
  // e a oclusao (parede entre a camera e a sonda) nao corta a luz de uma vez: o fator de oclusao vai a 0 em occlusionFade segundos
  // (e volta a 1 do mesmo jeito quando a camera sai da parede), como ao cruzar uma parede. O peso final multiplica a luz indireta e
  // a exposicao interna (insideExposure). Escolhe a sonda com menor distancia relativa ao raio. Fora do raio nada e aplicado.
  void selectActiveProbe(tool::Vec3 eye);

  // Probes "Auto bake" sem entrada nesta cena: entram na fila uma vez (a captura e feita pelo quadro).
  void bakeAutoProbes();

  // RT so na vista em foco: com Scene e Game visiveis ao mesmo tempo cada uma traca de novo (custo 2x). Vista "visivel" = desenhada
  // nos ultimos 300 ms. A vista sem foco fica sem RT (cai no SSR/AO de tela); o foco segue o ponteiro (main.cpp muda rtFocusView).
  int rtFocusView = 0;   // 0 = Scene, 1 = Game
  bool rtViewShouldTrace(int vi);
  std::chrono::steady_clock::time_point rtViewSeen_[2]{};

  const tool::u8* renderView(const tool::Camera& cam, int w, int h, Zone zone = Zone::SceneRender,
                             const tool::PostFx* fx = nullptr, std::size_t gameGridSlot = 0, std::uint64_t layerMask = ~0ull);

private:
  friend struct RenderSceneAccess; friend void submitProjectiles(Editor& ed);   // o desenho dos tiros usa o mesmo material da cena
  struct EmSyncDetail;
  // Isolamento vale so na vista Scene (vi == 0): o Game continua mostrando a cena toda. Ativo durante renderScene.
  bool renderIsolated_ = false;
  // Mascara de RenderLayers ativa na vista atual (~0ull = todas; nas cameras de jogo vem de CameraComp::layerMask).
  std::uint64_t renderLayerMask_ = ~0ull;   OnTopView onTop_;   // camadas na frente, so na vista do jogo

  // Emissao do objeto: cor x intensidade (linear). Vale para todas as partes de um modelo.
  // Sem "Enable emission" o objeto nao emite: nem cor extra nem brilho (bloom).
  static tool::Vec3 emissionOf(const MeshRenderer& mr) { const float k = mr.emissionOn ? mr.emissiveIntensity : 0.f; return {mr.emissive[0] * k, mr.emissive[1] * k, mr.emissive[2] * k}; }
  // Neblina por objeto: sem "Fog" ligado a quantidade fica 0 e o objeto nao recebe neblina.
  static void applyFog(tool::Material& m, const MeshRenderer& mr);
  // Objetos vizinhos quase sempre usam o mesmo caminho de textura/material: guardamos o ultimo (chave std::string, sem truncar) e o ponteiro resolvido.
  struct AssetMemo { std::string key; bool valid = false; const void* ptr = nullptr; };
  struct MaterialMemo { AssetMemo tex, nm, mat; };
  template <class F> static const void* memoLookup(AssetMemo& memo, const char* key, F&& resolve) {
    if (memo.valid && memo.key == key) return memo.ptr;
    memo.ptr = resolve(); memo.valid = true; memo.key = key;
    return memo.ptr;
  }
  // Amostra uma textura do projeto para o bake CPU do Shader Graph (PNG/JPG/etc via AssetLib).
  shader_graph::V4 sampleProjectTexture(const std::string& rel, float u, float v);
  std::string matRoot_;   // raiz do projeto em string (atualizada em renderScene): evita converter o caminho a cada objeto
  // Material de um MeshRenderer (campos locais + material do projeto + texturas).
  // Fonte unica: o desenho da CPU (renderScene) e o Entity Manager (em_sync.hpp) usam esta funcao, entao os dois desenham igual.
  tool::Material materialFor(tool::Entity e, const MeshRenderer& mr, MaterialMemo& memo);

  const tool::u8* renderScene(const tool::Camera& cam, int w, int h, int vi, std::size_t gameGridSlot);

public:
  // true se o objeto fica fora do isolamento ou fora das RenderLayers visiveis nesta camera.
  bool hiddenInView(tool::Entity e);
  // ---------------------------------------------------------------- audio / Play
  // Unico passo de som por quadro, com ou sem Play (a pre-visualizacao toca fora dele).
  void updateAudio();
  static tool::AudioVec3 audioVec(tool::Vec3 v) { return {v.x, v.y, v.z}; }
  // O "ouvido": camera Principal marcada como Sound Ear, senao qualquer camera com Sound Ear, senao a camera da janela Scene.
  void updateListener();
  void playSource(tool::Entity e);
  // ---------------------------------------------------------------- desfazer / refazer
  UndoState captureState();
  void undoReset() { undoStack.reset(captureState()); interactingPrev = false; }
  // Chamado todo quadro com "o usuario esta no meio de uma interacao?" (mouse apertado, campo ativo, gizmo arrastando).
  void undoTick(bool interacting);
  bool restoreState(const UndoState& st);   // editor_scene_file.cpp: desfazer, refazer e Stop; falso = texto estragado, a cena fica
  bool undo();
  bool redo();

  // --- Play: fisica Newtoon + Tools + Input Map (implementado em editor_play.hpp) ---
  Newtoon::Collider colliderFor(tool::Entity e);   // collider de um objeto com PhysicsComp (tamanho = escala)
  void startPhysics();                              // cria o mundo de fisica a partir da cena
  void stepPlay(float dt);                          // entrada -> Tools -> fisica -> sincroniza Transforms -> eventos

  void startPlay();
  void stopPlay();
  // Ouve um arquivo de audio do projeto (pre-visualizacao no painel Assets), sem espacializacao.
  void previewSound(const std::string& rel);
  // --- Animator Graph (Onda 6b): .toolanim por caminho (cache compartilhado) e instancias do Play ---
  // Invalida o cache de um caminho (ou tudo, com ""): chamar depois de salvar o .toolanim.
  std::string animEditRequest;   // .toolanim que o Inspector pediu para abrir no editor de nos (o main consome)
  void dropAnimGraph(const std::string& rel = {}) { if (rel.empty()) animGraphs_.clear(); else animGraphs_.erase(rel); }
  // nullptr se o arquivo nao existe ou nao e um .toolanim valido: avisa uma vez (TOOL-W173) e guarda a falha no cache.
  std::shared_ptr<const tool::anim::Graph> animGraph(const std::string& rel);
  void deliverUiEvents(const std::vector<std::string>& evs);
  void startAnimators();                        // Play: uma instancia por objeto com Animator (play_animation.cpp)
  void joinAnimation(tool::Entity copy);        // objeto criado durante o Play, com os filhos
  bool hasAnimators() { bool any = false; scene.world().eachRead<AnimatorComp>([&](tool::Entity, const AnimatorComp&) { any = true; }); return any; }
  void tickAnimators(float dt);
  std::unordered_map<std::string, std::shared_ptr<const tool::anim::Graph>> animGraphs_;

  // --- Rig (Onda 7b): .toolrig por caminho (cache compartilhado) e skinning na CPU no Play ---
  // nullptr se o arquivo nao existe ou nao e um .toolrig valido (idem).
  std::shared_ptr<const tool::anim::Rig> rigFile(const std::string& rel);
  bool hasRigs() { bool any = false; scene.world().eachRead<RigComp>([&](tool::Entity, const RigComp&) { any = true; }); return any; }
  void startRigs();                             // Play: uma instancia por objeto com Rig, malha e rig compativeis
  void addRig(tool::Entity e);
  void stopRigs();
  void tickRigs();
  const tool::Mesh* skinnedMeshOf(const MeshRenderer& mr) const;
  bool isSkinned(tool::Entity e) const;
  std::unordered_map<std::string, std::shared_ptr<const tool::anim::Rig>> rigFiles_;
  std::vector<std::unique_ptr<rigplay::Inst>> rigInsts_;
  std::vector<animplay::Inst> animInsts_;

  // --- Animacao de sprites (Q-213) ---
  // Uso dos arquivos de sprite: sprites (biblioteca) e, no Play, sprite_play.cpp. `recheck` relê o arquivo que mudou no disco.
  SpriteLibrary sprites;
  const SpriteLibrary::File* spriteFileOf(const SpriteRenderer& s, bool recheck = true);
  void startSpriteAnims();
  void tickSpriteAnims(float dt);
  bool playSprite(tool::Entity e, const std::string& clip, bool restart);   // false = sem Sprite ou clipe que nao existe (avisa)
  void setSpriteFile(const std::string& rel);   // objeto selecionado; "" = volta ao <imagem>.sprite.json
  void openSpriteFile(const std::string& rel);  // duplo clique em Assets: abre no Sprite Editor, sem objeto
  void createSpriteFile();                      // .toolsprite a partir da imagem do objeto selecionado
  // Troca a imagem do sprite selecionado (importar / usar asset). Zera o quadro e o recorte.
  bool assignSpriteImage(const std::string& rel);
  double playSec = 0.0;   // tempo de jogo desde o Play (soma dos dt): profiler.stats compara com o relogio
  void tick(double dt) {
    if (playing) tickPlay(dt);
    updateAudio();   // por ultimo: as fontes e o ouvinte ja estao na posicao deste quadro
  }
  void tickPlay(double dt);
};

} // namespace editor
#include "editor_world_mat.hpp"   // inline por objeto; nao inclui nada de volta

#include "mesh_edit_session.hpp"   // sessao do Mesh Editor: historico, operador modal e gizmo
