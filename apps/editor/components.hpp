// ToolEngine Editor - componentes dos objetos da cena e sua (de)serializacao em JSON.
//
// Todo objeto do editor e uma Entity do ECS com alguns destes componentes:
//   Name, Transform            -> todo objeto
//   MeshRenderer               -> desenha uma forma (cubo/esfera/plano) ou um modelo importado (glTF/FBX)
//   LightComp                  -> luz pontual/spot/direcional comum
//   GlobalLight                -> "sol" do mundo: cor + direcao + ciclo dinamico (so um e usado)
//   CameraComp                 -> camera do jogo; com a tag "Principal" ela e a camera ativa
//   AudioSource                -> toca um som (ver tool::isAudioExtension) do projeto
//   PhysicsComp                -> corpo fisico Newtoon (estatico/dinamico/cinematico) + collider + "vector physics"
//   ToolsComp                  -> "Tools": comportamentos prontos acoplados ao objeto (Jump, Move, Follow, Spin, OnCollision, Script lib)
//   ScriptComp                 -> script ToolObject (arquivo .tool.js em Assets/Scripts): start/update/OnDelete/DeleteAndReuse
// A mesma funcao (saveEntity/loadEntity) grava e le cena inteira, entao o formato do arquivo .scene.json
// e documentado aqui: ver saveEntity() e os scene_io_*.hpp que ela chama.
#pragma once
#include "canvas_division.hpp"
#include "canvas_regions.hpp"
#include "free_values.hpp"
#include "ui_ids.hpp"
#include "ui_element_scale.hpp"
#include "canvas_model.hpp"  // UiElem, CanvasComp e JSON do Canvas
#include "tool/audio/audio.hpp"
#include "tool/canvas/canvas_layout.hpp"
#include "tool/core/json.hpp"
#include "physics_link_comps.hpp"
#include "scene_json.hpp"
#include "scene_layers.hpp"
#include "shader_graph.hpp"   // grafo de nos: shader por particula e material
#include "sss_prismatic.hpp"
#include "tool/core/parallel.hpp"
#include "tool/scene/detail_level.hpp"
#include "tool/scene/effect_box.hpp"
#include "tool/scene/projectile_pool.hpp"
#include "tool/math/math.hpp"
#include "tool/render/planar_mirror.hpp"
#include "tool/particles/effect.hpp"
#include "tool/particles/legacy.hpp"
#include "tool/particles/presets.hpp"
#include "tool/render/lighting.hpp"
#include "tool/render/postfx.hpp"
#include "tool/render/soft_renderer.hpp"
#include "tool/scene/scene.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace editor {

// Graus -> radianos.
constexpr float kDeg2Rad = 3.14159265f / 180.f;

// Nome do objeto na hierarquia (buffer fixo de 40 bytes).
struct Name { char text[40] = "Object"; };
// Posicao, rotacao (graus, X/Y/Z) e escala locais do objeto.
struct Transform { float pos[3] = {0, 0, 0}, rot[3] = {0, 0, 0}, scale[3] = {1, 1, 1}; };

// Pool global de strings internadas para caminhos frios do MeshRenderer (model, texture, material, normalMap).
// Reduz sizeof(MeshRenderer) de 652 B para ~116 B (~5,6x menor; economiza >530 MB em 1M de entidades).
// id == 0 significa "" (caminho rapido sem lock). Ponteiros devolvidos por c_str() sao estaveis (std::deque).
struct MeshStringPool {
  static MeshStringPool& instance() { static MeshStringPool p; return p; }
  std::uint32_t intern(std::string_view s) {
    if (s.empty()) return 0u;
    if (s.size() > 159) s = s.substr(0, 159);
    std::lock_guard<std::mutex> lk(mu_);
    std::string key(s);
    if (auto it = map_.find(key); it != map_.end()) return it->second;
    const std::uint32_t id = static_cast<std::uint32_t>(items_.size()) + 1u;
    items_.push_back(std::move(key));
    map_.emplace(items_.back(), id);
    return id;
  }
  const char* c_str(std::uint32_t id) const {
    if (id == 0u) return "";
    std::lock_guard<std::mutex> lk(mu_);
    return id <= items_.size() ? items_[id - 1u].c_str() : "";
  }
private:
  mutable std::mutex mu_;
  std::deque<std::string> items_;
  std::unordered_map<std::string, std::uint32_t> map_;
};

// Aparencia 3D do objeto: forma ou modelo, cor/PBR, textura, emissao, sombras e neblina.
struct MeshRenderer {
  int shape = 0;
  float color[3] = {0.8f, 0.3f, 0.2f};
  float roughness = 0.5f, metallic = 0.f;
  std::uint32_t modelId = 0;       // caminho internado em MeshStringPool (0 = "")
  std::uint32_t textureId = 0;     // caminho internado em MeshStringPool (0 = "")
  std::uint32_t materialId = 0;    // nome do material internado em MeshStringPool (0 = "")
  std::uint32_t normalMapId = 0;   // caminho do normal map internado em MeshStringPool (0 = "")
  bool castShadow = true, receiveShadow = true;
  bool emissionOn = false;
  bool fogOn = false;
  bool doubleSided = false;             // desenha as duas faces
  bool sspEnabled = false;              // ativa Subsurface Prismatic (curva de 3 tons) neste objeto
  std::uint8_t shaderMode = 0;          // 0=PBR, 1=Unlit, 2=Glossy, 3=Reflective, 4=Hologram, 5=Toon, 6=Emissive
  std::uint8_t blendMode = 0;           // 0=Opaque, 1=Alpha Clip, 2=Transparent, 3=Additive
  int node = -1;
  float emissive[4] = {1.f, 1.f, 1.f, 1.f};   // RGBA: o alfa segue o color picker padrao (sem efeito na imagem por enquanto)
  float emissiveIntensity = 0.f;
  float opacity = 1.f;
  float fogColor[4] = {0.6f, 0.65f, 0.7f, 1.f};   // RGBA: o alfa segue o color picker padrao (sem efeito na imagem por enquanto)
  float fogStart = 5.f, fogEnd = 50.f;
  float fogAmount = 1.f;
  float normalStrength = 1.f;           // 0..2
  float uvTiling[2] = {1.f, 1.f};       // repeticoes da UV (> 0)
  float uvOffset[2] = {0.f, 0.f};       // deslocamento da UV
  float alphaCutoff = 0.f;              // 0..1; > 0 descarta pixels transparentes (objeto com opacidade < 1)
  float clearcoat = 0.f;                // 0..1: verniz especular misturavel (estilo Blender Principled BSDF)
  float transmission = 0.f;             // 0..1: vidro/transmissao misturavel (estilo Blender Principled BSDF)
  int sortOrder = 0;                    // so sprite (shape 10): copia de SpriteRenderer::order, ordem no passe transparente

  const char* modelPath() const { return MeshStringPool::instance().c_str(modelId); }
  const char* texturePath() const { return MeshStringPool::instance().c_str(textureId); }
  const char* materialName() const { return MeshStringPool::instance().c_str(materialId); }
  const char* normalMapPath() const { return MeshStringPool::instance().c_str(normalMapId); }
  void setModelPath(std::string_view s) { modelId = MeshStringPool::instance().intern(s); }
  void setTexturePath(std::string_view s) { textureId = MeshStringPool::instance().intern(s); }
  void setMaterialName(std::string_view s) { materialId = MeshStringPool::instance().intern(s.substr(0, 63)); }
  void setNormalMapPath(std::string_view s) { normalMapId = MeshStringPool::instance().intern(s); }
};
static_assert(sizeof(MeshRenderer) <= 160, "MeshRenderer deve permanecer compacto (<= 160 B)");
} // namespace editor
// Sprite usa MeshRenderer e MeshStringPool, ja definidos acima: o include fica aqui, fora do namespace.
#include "physics_axes.hpp"
#include "sprite_component.hpp"
namespace editor {

// Material trocado so em uma parte (indice) de um modelo importado.
struct PartOverride {
  int part = 0;
  float color[3] = {0.8f, 0.8f, 0.8f};
  float roughness = 0.5f, metallic = 0.f;
  char texture[160] = "";
};
// Lista de PartOverride de um objeto.
struct PartOverrides { std::vector<PartOverride> items; };
// Multimaterial por faces (estilo Blender): materials[i] e o material do slot i ("" = material do proprio objeto);
// faceSlot[t] e o slot do triangulo t (faltando = slot 0). So existe no objeto quando ele tem mais de um slot.
struct MeshSlotsComp {
  std::vector<std::string> materials{std::string()};
  std::vector<std::uint16_t> faceSlot;
};
// Ajuste de importacao por objeto: corrige pivo e eixos de uma malha sem mexer no arquivo do asset.
// A malha e tratada como F = Rotacao(rot) * Espelho(flip) * Translacao(-pivot) antes da matriz do objeto.
// So existe no objeto quando o usuario ativa; os valores padrao (pivot 0, rot 0, flip 1) nao mudam nada.
struct MeshImportFix {
  float pivot[3] = {0.f, 0.f, 0.f};   // deslocamento do pivo em unidades locais (a malha anda por -pivot)
  float rot[3] = {0.f, 0.f, 0.f};     // rotacao da malha em graus (X, Y, Z), aplicada depois do espelho
  float flip[3] = {1.f, 1.f, 1.f};    // espelho por eixo: -1 inverte o eixo (ex.: Y invertido vira -1)
};
// Pai na hierarquia (so existe se o objeto tem pai).
struct Parent { tool::Entity e; };
// Ordem do objeto entre os irmaos na Hierarchy (persistida na cena).
struct HierOrder { int order = 0; };
// Luz da cena; syncRot acompanha a rotacao do objeto e target e o nome do objeto mirado.
// colorAlpha: alfa da cor da luz (color picker padrao). So e armazenado; o render ainda nao usa o alfa da luz.
struct LightComp { tool::Light light; bool syncRot = false; char target[40] = ""; float colorAlpha = 1.f; };

// Indirect Light Probe: captura a cena ao redor e vira luz indireta difusa (SH9) dentro do raio. Sem reflexos.
struct LightProbeComp {
  float radius = 15.f;        // raio de influencia em metros
  float intensity = 1.f;      // multiplicador da luz indireta capturada
  int resolution = 64;        // resolucao de cada face do cubemap (32, 64, 128, 256)
  bool autoBake = true;       // atualiza automaticamente ao carregar a cena
  bool realtime = false;      // atualiza em tempo real (mais pesado)
  float transition = 3.f;     // transicao (m): a luz entra e sai gradualmente nessa faixa perto da borda do raio
  bool occlusion = true;      // so vale se nenhuma parede (malha) cortar o caminho entre a camera e o centro da sonda
  float occlusionFade = 0.5f; // tempo (s) para a luz sumir/voltar quando a camera cruza uma parede (transicao no tempo)
  bool bloom = false;         // liga o bloom enquanto a camera esta dentro do raio (forca = bloom da cena, ou 0.5)
  float insideExposure = 0.f; // EV dentro do raio: + mais brilho, - mais escuro (aplicado so com a camera dentro)
  std::uint8_t shape = 0;     // 0 = esfera (usa radius); 1 = caixa alinhada ao mundo (usa boxHalf)
  float boxHalf[3] = {15.f, 15.f, 15.f};   // caixa: meias-medidas em X, Y, Z (metros) a partir do centro da sonda
};

// Distancia com sinal (m) de um ponto ate a superficie da area da sonda; q = ponto - centro da sonda. < 0 dentro, > 0 fora.
// Esfera: |q| - raio. Caixa: distancia com sinal de uma caixa alinhada ao mundo (a mesma conta de SDF de caixa).
inline float probeSignedDistance(const LightProbeComp& lp, const float q[3]) {
  if (lp.shape == 0) return std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]) - lp.radius;
  float outside[3], inside = -1e30f;
  for (int i = 0; i < 3; ++i) {
    const float a = std::fabs(q[i]) - lp.boxHalf[i];
    outside[i] = std::max(a, 0.f);
    inside = std::max(inside, a);
  }
  return std::sqrt(outside[0] * outside[0] + outside[1] * outside[1] + outside[2] * outside[2]) + std::min(inside, 0.f);
}

// Janela de luz (docs/planos/66): retangulo no plano XY local, posto num vao. O feixe do sol sai dele com comprimento, densidade
// e intensidade proprios, mesmo com a luz volumetrica global desligada. A escala do Transform multiplica a largura e a altura.
struct LightWindowComp {
  float width = 1.f, height = 1.f;                        // metros
  tool::VolumetricParams vol{0.5f, 0.1f, 0.2f, 6.f};       // distance = comprimento do feixe
  tool::Vec3 tint{1.f, 1.f, 1.f};
};
inline tool::LightWindow lightWindowOf(const LightWindowComp& c, const tool::Mat4& world) {
  tool::LightWindow w;
  const tool::Vec3 x{world.m[0][0], world.m[0][1], world.m[0][2]}, y{world.m[1][0], world.m[1][1], world.m[1][2]};
  const float sx = std::sqrt(tool::dot(x, x)), sy = std::sqrt(tool::dot(y, y));
  w.center = {world.m[3][0], world.m[3][1], world.m[3][2]};
  w.halfX = 0.5f * c.width * sx; w.halfY = 0.5f * c.height * sy;
  if (sx > 1e-6f) w.axisX = x * (1.f / sx);
  if (sy > 1e-6f) w.axisY = y * (1.f / sy);
  w.params = c.vol; w.tint = c.tint;
  return w;
}

// Espelho planar (docs/planos/54): a superficie plana deste objeto mostra a cena refletida. A presenca do componente liga
// o espelho. O objeto deve ser um plano (a normal e o eixo Y local). Sem o componente, a malha e desenhada como antes.
struct PlanarMirrorComp {
  float strength = 1.f;      // 0..1: quanto da imagem refletida aparece por cima do plano
  float resScale = 0.5f;     // escala da imagem refletida em relacao a tela (0.25..1)
  float cullRadius = 30.f;   // raio em volta do espelho: so objetos dentro dele entram no reflexo (metros)
  float maxDist = 200.f;     // distancia da camera em que o reflexo some por completo (metros)
};
// Converte o componente nas configuracoes que o renderizador le (o espelho esta ligado por estar presente).
inline tool::render::mirror::Settings mirrorSettingsOf(const PlanarMirrorComp& m) {
  return {true, m.strength, m.resScale, m.cullRadius, m.maxDist};
}

// Ponto do ciclo dia/noite: na hora `hour` (0 a dayHours) a luz do sol tem esta cor RGBA. Entre dois pontos a cor e interpolada.
// O alfa (1 = opaco) e editado pelo color picker padrao; a luz usa so o RGB (o alfa fica para materiais e nevoa).
struct SkyKey {
  float hour = 12.f;
  float color[4] = {1.f, 0.95f, 0.85f, 1.f};
};

// Sol da cena (luz direcional + ambiente); com dynamic o sol gira com o relogio do jogo.
// O relogio anda `secondsPerHour` segundos reais por hora do jogo e volta a zero a cada `dayHours` horas.
struct GlobalLight {
  float color[4] = {1.f, 0.95f, 0.85f, 1.f};   // RGBA: o quarto numero e o alfa (1 = opaco; dados antigos sem alfa carregam com 1)
  float intensity = 2.2f;
  float azimuth = 35.f, elevation = 55.f;
  float ambient[3] = {0.03f, 0.03f, 0.04f};
  bool dynamic = false;
  float dayHours = 24.f;            // horas do jogo em um ciclo completo (loop do relogio)
  float secondsPerHour = 60.f;      // segundos reais que equivalem a uma hora do jogo (24 h com 60 s = 24 min)
  std::vector<SkyKey> skyKeys;      // cores da luz em horarios especificos; vazio = usa `color` o tempo todo
  bool castShadow = true;
  tool::VolumetricMode volMode = tool::VolumetricMode::Global;   // feixe do sol no ar (docs/planos/66)
  tool::VolumetricParams vol;
  tool::Vec3 volTint{1.f, 1.f, 1.f};
};

// Camera do jogo: campo de visao, planos, modo 2D ortografico, audio (soundEar), mascara de RenderLayers e pos-processamento proprio.
struct CameraComp {
  float fovDeg = 55.f, nearZ = 0.1f, farZ = 5000.f;
  bool ortho2D = false;
  float orthoSize = 10.f;
  bool soundEar = false;
  float earVolume = 1.f;
  float zoom = 1.f;                  // luneta: so o script muda, durante o Play; nao vai para o arquivo
  std::uint64_t layerMask = ~0ull;   // bit N = RenderLayer id N visivel por esta camera (todas ligadas por padrao)
  tool::PostFx post;
};

// Camada de renderizacao do objeto (id em ProjectSettings::renderLayers; 0 = Default).
struct RenderLayerComp {
  std::uint32_t layerId = 0;
};

// Curva SSP local de um objeto (anexada quando o usuario edita a curva SSP do objeto no MeshRenderer).
struct SssLocalComp {
  sss::Curve curve;
};

// Script (.js) anexado ao objeto.
struct ScriptComp {
  char path[160] = "";
  bool enabled = true;
};

// Corpo fisico: tipo de corpo e colisor, massa, atrito, amortecimento e gravidade propria opcional.
struct PhysicsComp {
  int body = 1, collider = 0;
  float mass = 1.f, friction = 0.5f, bounciness = 0.f;
  float linearDamping = 0.01f, angularDamping = 0.05f, gravityScale = 1.f;
  bool useGravity = true, ccd = false, trigger = false;
  std::uint8_t lockedAxes = 0;   // physics_axes.hpp
  bool overrideGravity = false;
  bool showCollider = false;   // "Ver collision shape": desenha so o colisor deste objeto na Scene
  float gravity[3] = {0.f, -9.81f, 0.f};
  // Colisor "Simplified hull": em objetos com modelo (shape 3), usa a capa simplificada (casco com <= 24 pontos,
  // cacheada por malha) em vez de recalcular o colisor a partir de todos os vertices. Padrao false = modo atual.
  // Salvo no JSON como "simplified"; ausente = false.
  bool simplifiedHull = false;
};

// Corpo solido estatico leve (Escopo 05): sem massa, velocidade ou integracao dinamica.
// Outros objetos colidem com ele na BVH4 estatica da Newtoon, mas ele nunca se move (~4x menor que PhysicsComp).
struct SolidBodyComp {
  int collider = 0;            // 0 = Auto, 1 = Box, 2 = Sphere
  float friction = 0.5f;
  float bounciness = 0.f;
  bool trigger = false;
  bool showCollider = false;
  bool simplifiedHull = false;
};

// Corpo rigido 2D (Escopo A): simulado pelo PhysicsWorld2D no Play, no plano XY (o Z do objeto nao entra na fisica).
// mass = 0 -> estatico (chao, parede). shape 0 = caixa (halfExtents, multiplicado pela escala do objeto), 1 = circulo (radius).
// Corpos 2D tem mundo proprio (Physics2DRuntime em play_runtime.hpp): nao entram na BVH 3D.
struct RigidBody2DComp {
  int shape = 0;
  float halfExtents[2] = {0.5f, 0.5f};
  float radius = 0.5f;
  float mass = 1.f;
  float gravityScale = 1.f;
  float linearDamping = 0.02f;
  std::uint8_t lockedAxes = 0;   // physics_axes.hpp: X, Y e rotacao Z
  bool sensor = false;           // percebe quem encosta, mas nao empurra nem serve de chao
};

// Tipos de "tool" (comportamento pronto) que um objeto pode ter.
enum class ToolKind : int { Jump = 0, Move = 1, FollowTarget = 2, Spin = 3, OnCollision = 4, Count };
// Uma tool configurada; a/b/c/d dependem do kind (valores numericos da tool).
struct ToolItem {
  int kind = 0; bool enabled = true;
  char action[40] = "";
  char target[40] = "";
  float a = 0.f, b = 0.f, c = 0.f, d = 0.f;
  int player = 1;
  int mode = 0;
};
// Maximo de tools por objeto.
constexpr int kMaxTools = 8;
// Conjunto de ate kMaxTools tools do objeto.
struct ToolsComp { int count = 0; ToolItem items[kMaxTools]; };

// Marca: objeto desativado (nao simula nem desenha).
struct Inactive { bool self = false; };   // self: apagado por conta propria; religar o pai nao acende
// Marca: objeto travado (nao pode ser selecionado/movido no editor).
struct Locked {};
// Marca: objeto do World Builder (cidade). Nao e salvo, nao entra no undo e sobrevive ao undo/Stop (clearScene keepTransient).
struct WbTransient {};
// Marca: o Entity Manager da cena (M8). Toda cena tem exatamente um; ele nao pode ser apagado nem duplicado.
// O script dele (Scripts/EntityManagerScript.tool.cpp) e o lugar onde o jogo gerencia LODs, impostores e grupos de malhas.
// Ajustes do Entity Manager (docs/planos/40): gpuDriven liga o caminho de GPU (cena persistente + culling/LOD em compute, so Vulkan/D3D12);
// minPixels = raio projetado minimo (px) para um objeto ser desenhado; lodPixels1/2 = raio projetado (px) abaixo do qual usa o LOD1/LOD2.
// Variavel de ambiente TOOL_EM=0 desliga o caminho de GPU (comparacao A/B) sem mexer na cena.
struct EntityManagerTag {
  int version = 1;
  bool gpuDriven = true;
  float minPixels = 0.5f, lodPixels1 = 24.f, lodPixels2 = 8.f;
  // Streaming espacial por regiao: autoridade do EntityManager para carregar/descarregar objetos (suporta grandes horizontes).
  bool streamingEnabled = false;
  float regionSize = 64.f;
  float loadRadius = 400.f;
  float unloadRadius = 520.f;
};

// Variavel de script marcada com "//[visible]" (M9): aparece no Inspector do objeto que tem o script.
// O valor editado fica na cena (por objeto) e entra no codigo do script ao dar Play (ver script_vars.hpp).
enum class ScriptVarType : int { Number = 0, Text = 1, Bool = 2, Color = 3, Ref = 4 };   // Ref: texto com nome de objeto ou caminho de asset (arrastar no Inspector)
struct ScriptVar {
  char name[40] = "";       // nome da variavel no script
  int type = 0;             // ScriptVarType
  float num = 0.f;          // valor numero
  bool flag = false;        // valor booleano
  float rgb[3] = {1.f, 1.f, 1.f};   // valor cor (texto "#RRGGBB" no script)
  char text[96] = "";       // valor texto
  char def[96] = "";        // literal original do script quando o valor foi lido (se o codigo mudar, o do codigo vence)
};
constexpr int kMaxScriptVars = 24;
// Lista de variaveis [visible] do script do objeto.
struct ScriptVars { std::vector<ScriptVar> items; };

constexpr int kChunkSize = 16;
constexpr int kChunkBlocks = kChunkSize * kChunkSize * kChunkSize;
constexpr int kBlockTypes = 8;
// Pedaco 16x16x16 de blocos (voxels) com paleta de cores; revision sobe a cada edicao para refazer a malha.
struct VoxelChunk {
  unsigned char blocks[kChunkBlocks] = {};
  float cell = 1.f;
  // Cor de cada tipo de bloco em RGBA (o alfa segue o color picker padrao; so armazenado por enquanto).
  float palette[kBlockTypes][4] = {{0, 0, 0, 1}, {0.45f, 0.72f, 0.30f, 1}, {0.52f, 0.37f, 0.22f, 1}, {0.52f, 0.53f, 0.55f, 1},
                                   {0.86f, 0.80f, 0.55f, 1}, {0.30f, 0.55f, 0.85f, 1}, {0.80f, 0.25f, 0.22f, 1}, {0.95f, 0.95f, 0.95f, 1}};
  unsigned revision = 1;  // Contador de edicao: o renderizador compara para saber se refaz a malha.
  // Indice linear de (x, y, z) em blocks[].
  static int index(int x, int y, int z) { return (y * kChunkSize + z) * kChunkSize + x; }
  // Tipo do bloco em (x, y, z); fora do pedaco devolve 0 (ar).
  unsigned char at(int x, int y, int z) const { return (x < 0 || y < 0 || z < 0 || x >= kChunkSize || y >= kChunkSize || z >= kChunkSize) ? 0 : blocks[index(x, y, z)]; }
};
// Gerador de objetos em massa (teste de carga): total, quantos por quadro, altura/area e semente do sorteio.
struct SpawnerComp {
  long long total = 0, spawned = 0; int perFrame = 1;
  float height = 15.f, area = 20.f;
  bool armed = false, logged = false;
  bool physics = true;   // true: "test ecsf" (esferas com fisica, caindo); false: "test ecs" (sem fisica, movendo)
  double startedAt = -1.0;
  uint32_t seed = 2463534242u;
};

// Movimento de uma instancia do teste "test ecs" (sem fisica): a posicao local oscila em torno de `base`, sobre
// um caminho de Lissajous. Atualizado por Editor::tickMovers a cada quadro de Play; so mexe no Transform.
struct MoverComp {
  float base[3] = {0.f, 0.f, 0.f};   // centro do movimento (local ao ECScall)
  float amp = 4.f;                   // amplitude em metros
  float freq = 0.5f;                 // ciclos por segundo (aproximado)
  float phase = 0.f;                 // fase inicial (rad)
  float t = 0.f;                     // tempo acumulado em segundos
};

// Particulas (biblioteca tool::particles): objeto colocavel na cena, 3D (billboards) ou 2D (plano XY do objeto).
// O efeito (emissor com formas volumetricas, velocidade, turbulencia, empuxo, chao com rebote, trajetoria, redemoinho,
// cor/tamanho/opacidade ao longo da vida, shader, emissivo) fica NO componente e vai junto na cena; `file` so lembra de
// qual Effects/<nome>.json ele foi carregado.
// O ParticleComp do sistema antigo foi removido: cenas antigas (chave "particles") sao convertidas ao abrir (loadEntity).
struct ParticleFxComp {
  tool::particles::Effect fx = tool::particles::effectFromText(tool::particles::kPresetSmoke).value_or(tool::particles::Effect{});
  char file[160] = "Effects/smoke.json";   // arquivo de origem (relativo ao projeto); vazio = efeito feito a mao
  bool playing = true;                      // simulando e emitindo (Pause = false)
  bool mode2D = false;                      // quads no plano XY do objeto (2D) em vez de billboards virados para a camera (3D)
  bool auto2D = true;                       // true: mode2D segue a cena (2D liga, 3D desliga); false: escolha explicita do usuario
  bool useEcs = false;                      // true = simula no ParticleWorld SoA/GPU (tool::particles_ecs)
  int maxParticles = 4000;                  // capacidade do pool deste objeto (1 a 1.000.000)
  int cmd = 0;                              // pedido pendente (consumido por Editor::updateFx): 1 Play, 2 Pause, 3 Stop (limpa), 4 Burst, 5 Comecar, 6 Parar de emitir
  // Ligar e desligar pelo jogo: desligado para de criar, o que esta no ar termina; efeito sem loop recomeca a cada pedido.
  void emit(bool on) {
    if (on && playing && fx.emitter.loop) return;
    playing = on;
    cmd = on ? 5 : 6;
  }
  // Shader por particula (substitui o "dot" padrao): o grafo recolore cada quad (cor e opacidade) com a cor e o temp da particula.
  bool useShaderGraph = false;
  shader_graph::Graph graph;
  // Fluido (fluid_mechanics.hpp): liga a simulacao SPH no lugar do efeito. As particulas do fluido viram quads
  // e seguem o mesmo caminho de desenho (Light Prism). Desligado = efeito normal, sem custo extra.
  bool fluid = false;
  // Luz emitida pelas particulas (ex.: fogo, tocha, faiscas) com ruido organico de flicker e micro-movimento.
  bool emitLight = false;
  float lightColor[3] = {1.f, 0.55f, 0.18f};
  float lightIntensity = 3.5f;
  float lightRange = 8.f;
  float lightNoise = 0.35f;        // 0..1: amplitude da variacao de brilho (flicker)
  float lightNoiseSpeed = 7.f;     // Hz: velocidade da oscilacao organica da chama
  float lightJitter = 0.12f;       // metros: deslocamento irregular da fonte de luz para simular movimento
  bool lightCastShadow = false;
  // Campos que o Inspector edita por ponteiro estavel e que NAO existem assim no efeito (cores sao RGBA8 la; `every` e u32):
  // fxPull copia efeito -> ui (quando !synced) e fxPush copia ui -> efeito (todo quadro, em Editor::updateFx). Nao serializado.
  struct Ui {
    float start[3] = {1.f, 1.f, 1.f}, from[3] = {1.f, 1.f, 1.f}, to[3] = {1.f, 1.f, 1.f}, mid1[3] = {1.f, 1.f, 1.f}, mid2[3] = {1.f, 1.f, 1.f};
    int every = 1;
    int curlEvery = 1;
    char subPreset[64] = "smoke";
    int subCount = 4;
    int residueBudget = 256;
    int fxMaxParticles = 2048;
    bool synced = false;
  } ui;
};

// Modulos do efeito: achar, ligar e desligar por tipo (o Inspector mostra uma caixa "ligado" por modulo).
namespace fxmod {
using tool::particles::Effect;
using tool::particles::Module;
using tool::particles::ModuleKind;
// Modulo do tipo k, ou nullptr se o efeito nao o tem.
inline Module* find(Effect& fx, ModuleKind k) { for (Module& m : fx.modules) if (m.kind == k) return &m; return nullptr; }
// Liga (cria com valores padrao seguros) ou desliga (remove) o modulo k. Devolve o modulo, ou nullptr se ficou desligado.
inline Module* set(Effect& fx, ModuleKind k, bool on) {
  if (!on) { fx.modules.erase(std::remove_if(fx.modules.begin(), fx.modules.end(), [k](const Module& m) { return m.kind == k; }), fx.modules.end()); return nullptr; }
  if (Module* m = find(fx, k)) return m;
  Module m; m.kind = k;
  if (k == ModuleKind::Drag) m.drag = 0.5f;
  if (k == ModuleKind::Turbulence) { m.amp = 1.f; m.freq = 0.5f; m.scroll = 0.3f; m.every = 1; }
  if (k == ModuleKind::CurlTurbulence) { m.amp = 1.f; m.freq = 0.5f; m.scroll = 0.3f; m.every = 1; }
  if (k == ModuleKind::Buoyancy) { m.amp = 1.f; m.cooling = 0.f; }
  if (k == ModuleKind::AlphaOverLife) { m.a0 = 1.f; m.a1 = 0.f; }
  if (k == ModuleKind::Floor) { m.floorY = 0.f; m.bounce = 0.5f; m.friction = 0.9f; }
  fx.modules.push_back(m);
  return &fx.modules.back();
}
} // namespace fxmod

// RGBA8 (R no byte baixo) <-> rgb float 0..1 (o alfa fica como esta no efeito).
inline void fxUnpackRgb(std::uint32_t c, float rgb[3]) { for (int k = 0; k < 3; ++k) rgb[k] = static_cast<float>((c >> (8 * k)) & 0xFFu) / 255.f; }
inline std::uint32_t fxPackRgb(const float rgb[3], std::uint32_t keepAlphaFrom) {
  auto q = [](float v) { return static_cast<std::uint32_t>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
  return q(rgb[0]) | (q(rgb[1]) << 8) | (q(rgb[2]) << 16) | (keepAlphaFrom & 0xFF000000u);
}
// Efeito -> campos do Inspector (cores, taxa da turbulencia, sub-emissor e orcamento).
inline void fxPull(ParticleFxComp& p) {
  fxUnpackRgb(p.fx.init.color, p.ui.start);
  if (auto* m = fxmod::find(p.fx, fxmod::ModuleKind::ColorOverLife)) {
    fxUnpackRgb(m->c0, p.ui.from); fxUnpackRgb(m->c1, p.ui.to); fxUnpackRgb(m->c2, p.ui.mid1); fxUnpackRgb(m->c3, p.ui.mid2);
  } else for (int k = 0; k < 3; ++k) p.ui.from[k] = p.ui.to[k] = p.ui.mid1[k] = p.ui.mid2[k] = p.ui.start[k];
  p.ui.every = 1;
  p.ui.curlEvery = 1;
  if (auto* m = fxmod::find(p.fx, fxmod::ModuleKind::Turbulence)) p.ui.every = static_cast<int>(m->every);
  if (auto* cm = fxmod::find(p.fx, fxmod::ModuleKind::CurlTurbulence)) p.ui.curlEvery = static_cast<int>(cm->every);
  std::snprintf(p.ui.subPreset, sizeof p.ui.subPreset, "%s", p.fx.subEmitter.preset.c_str());
  p.ui.subCount = static_cast<int>(p.fx.subEmitter.count);
  p.ui.residueBudget = static_cast<int>(p.fx.persistent.maxResidueBudget);
  p.ui.fxMaxParticles = static_cast<int>(p.fx.maxParticles);
  p.ui.synced = true;
}
// Campos do Inspector -> efeito.
inline void fxPush(ParticleFxComp& p) {
  p.fx.init.color = fxPackRgb(p.ui.start, p.fx.init.color);
  if (auto* m = fxmod::find(p.fx, fxmod::ModuleKind::ColorOverLife)) {
    m->c0 = fxPackRgb(p.ui.from, m->c0); m->c1 = fxPackRgb(p.ui.to, m->c1);
    if (m->stops >= 4) { m->c2 = fxPackRgb(p.ui.mid1, m->c2); m->c3 = fxPackRgb(p.ui.mid2, m->c3); }
  }
  if (auto* m = fxmod::find(p.fx, fxmod::ModuleKind::Turbulence)) m->every = static_cast<std::uint32_t>(std::clamp(p.ui.every, 1, 64));
  if (auto* cm = fxmod::find(p.fx, fxmod::ModuleKind::CurlTurbulence)) cm->every = static_cast<std::uint32_t>(std::clamp(p.ui.curlEvery, 1, 64));
  p.fx.subEmitter.preset = p.ui.subPreset;
  p.fx.subEmitter.count = static_cast<std::uint32_t>(std::clamp(p.ui.subCount, 0, 1000));
  p.fx.persistent.maxResidueBudget = static_cast<std::uint32_t>(std::clamp(p.ui.residueBudget, 1, 8192));
  p.fx.maxParticles = static_cast<std::uint32_t>(std::clamp(p.ui.fxMaxParticles, 1, 1000000));
}

// Fonte de som: arquivo, volume, loop, 3D (spatial) com distancias minima/maxima; voice e o som tocando agora.
struct AudioSource {
  char clip[160] = "";
  float volume = 1.f;
  bool loop = true, playOnStart = true, spatial = true;
  float minDistance = 1.f, maxDistance = 30.f;
  tool::VoiceId voice{};
};

// Animator (Onda 6b): aponta para um .toolanim e guarda o valor inicial de cada parametro do grafo.
// params espelha Graph::params (syncAnimParams); o runtime (Play) vive em anim_play.hpp, nada dele e salvo.
struct AnimParam { char name[40] = ""; float value = 0.f; };
struct AnimatorComp { char graph[160] = ""; float speed = 1.f; bool enabled = true; std::vector<AnimParam> params; };
constexpr int kMaxAnimParams = 64;

// Rig (Onda 7b): aponta para um .toolrig; no Play a malha do objeto e deformada na CPU (rig_play.hpp).
// Definido aqui (nao em engine/anim) porque muitos alvos de teste incluem components.hpp sem linkar tool::anim.
struct RigComp { char rig[160] = ""; bool enabled = true; };

// Matriz local->mundo: T * Ry * Rx * Rz * S (rotacao em graus, ordem Y, X, Z).
inline tool::Mat4 worldMatrix(const Transform& t) {
  return tool::Mat4::translation({t.pos[0], t.pos[1], t.pos[2]}) * tool::Mat4::rotationY(t.rot[1] * kDeg2Rad) * tool::Mat4::rotationX(t.rot[0] * kDeg2Rad) *
         tool::Mat4::rotationZ(t.rot[2] * kDeg2Rad) * tool::Mat4::scale({t.scale[0], t.scale[1], t.scale[2]});
}

// Matriz do ajuste de importacao: primeiro move o pivo para a origem, depois espelha e por fim rotaciona os eixos.
// Retorna a identidade quando o ajuste e o padrao (assim o desenho nao muda nada).
inline tool::Mat4 importFixMatrix(const MeshImportFix& f) {
  const bool identity = f.pivot[0] == 0.f && f.pivot[1] == 0.f && f.pivot[2] == 0.f && f.rot[0] == 0.f && f.rot[1] == 0.f &&
                        f.rot[2] == 0.f && f.flip[0] == 1.f && f.flip[1] == 1.f && f.flip[2] == 1.f;
  if (identity) return tool::Mat4::identity();
  const tool::Mat4 rot = tool::Mat4::rotationY(f.rot[1] * kDeg2Rad) * tool::Mat4::rotationX(f.rot[0] * kDeg2Rad) * tool::Mat4::rotationZ(f.rot[2] * kDeg2Rad);
  return rot * tool::Mat4::scale({f.flip[0], f.flip[1], f.flip[2]}) * tool::Mat4::translation({-f.pivot[0], -f.pivot[1], -f.pivot[2]});
}

// Direcao "para frente" (-Z) do objeto, sem escala nem posicao.
inline tool::Vec3 forwardOf(const Transform& t) {
  Transform r = t; r.scale[0] = r.scale[1] = r.scale[2] = 1.f; r.pos[0] = r.pos[1] = r.pos[2] = 0.f;
  const tool::Vec4 f = worldMatrix(r).mul({0, 0, -1, 0});
  return tool::normalize({f.x, f.y, f.z});
}
// Direcao "para cima" (+Y) do objeto, sem escala nem posicao.
inline tool::Vec3 upOf(const Transform& t) {
  Transform r = t; r.scale[0] = r.scale[1] = r.scale[2] = 1.f; r.pos[0] = r.pos[1] = r.pos[2] = 0.f;
  const tool::Vec4 f = worldMatrix(r).mul({0, 1, 0, 0});
  return tool::normalize({f.x, f.y, f.z});
}

// Monta a camera do motor a partir do Transform e do CameraComp.
inline tool::Camera cameraOf(const Transform& t, const CameraComp& c) {
  tool::Camera cam;
  cam.eye = {t.pos[0], t.pos[1], t.pos[2]};
  cam.target = cam.eye + forwardOf(t);
  cam.up = upOf(t);
  cam.fovY = c.fovDeg * kDeg2Rad; cam.setZoom(c.zoom); cam.nearZ = c.nearZ; cam.farZ = c.farZ;
  cam.ortho = c.ortho2D; cam.orthoHeight = c.orthoSize;
  return cam;
}

// Direcao da luz do sol (apontando para o chao) a partir de azimute e elevacao em graus.
inline tool::Vec3 sunDirection(float azimuthDeg, float elevationDeg) {
  const float az = azimuthDeg * kDeg2Rad, el = elevationDeg * kDeg2Rad;
  return tool::normalize({-std::cos(el) * std::sin(az), -std::sin(el), -std::cos(el) * std::cos(az)});
}

// Cor da luz do sol na hora `hour` do ciclo. Interpola linearmente entre o ponto anterior e o seguinte,
// dando a volta na meia-noite. Sem pontos, devolve a cor base `fallback` (RGB).
inline tool::Vec3 skyColorAt(const std::vector<SkyKey>& keys, const float* fallback, float hour, float dayHours) {
  if (keys.empty() || dayHours <= 0.f) return {fallback[0], fallback[1], fallback[2]};
  // a: ultimo ponto com hora <= hour (ou o de hora maior, vindo da noite anterior); b: o proximo (ou o de hora menor).
  const SkyKey* a = nullptr; const SkyKey* b = nullptr; const SkyKey* lastKey = &keys[0]; const SkyKey* firstKey = &keys[0];
  for (const SkyKey& k : keys) {
    if (k.hour <= hour && (!a || k.hour > a->hour)) a = &k;
    if (k.hour > hour && (!b || k.hour < b->hour)) b = &k;
    if (k.hour > lastKey->hour) lastKey = &k;
    if (k.hour < firstKey->hour) firstKey = &k;
  }
  if (!a) a = lastKey;
  if (!b) b = firstKey;
  if (a == b) return {a->color[0], a->color[1], a->color[2]};
  float span = b->hour - a->hour; if (span <= 0.f) span += dayHours;
  float off = hour - a->hour; if (off < 0.f) off += dayHours;
  const float t = std::clamp(off / span, 0.f, 1.f);
  return {a->color[0] + (b->color[0] - a->color[0]) * t, a->color[1] + (b->color[1] - a->color[1]) * t, a->color[2] + (b->color[2] - a->color[2]) * t};
}

// Luz direcional do sol. `clockHours` e a hora atual do relogio (0 a dayHours). No modo dinamico o azimute gira
// com o relogio, a elevacao oscila, a intensidade cai perto do horizonte e a cor segue os pontos de skyKeys.
inline tool::Light sunLight(const GlobalLight& g, float clockHours) {
  tool::Light l; l.type = tool::LightType::Directional;
  const float dayH = g.dayHours > 0.f ? g.dayHours : 24.f;
  const float clock = std::fmod(std::max(clockHours, 0.f), dayH);
  const float deg = 360.f * clock / dayH;            // uma volta de azimute por ciclo
  const float az = g.azimuth + (g.dynamic ? deg : 0.f);
  float el = g.elevation, k = 1.f;
  if (g.dynamic) {
    el = 15.f + 60.f * std::sin(deg * kDeg2Rad * 0.5f + g.elevation * kDeg2Rad);
    k = std::clamp((el + 5.f) / 20.f, 0.f, 1.f);
  }
  l.direction = sunDirection(az, el);
  const tool::Vec3 c = g.dynamic ? skyColorAt(g.skyKeys, g.color, clock, dayH) : tool::Vec3{g.color[0], g.color[1], g.color[2]};
  l.color = c;
  l.intensity = g.intensity * k;
  l.castShadow = g.castShadow;
  l.volMode = g.volMode; l.vol = g.vol; l.volTint = g.volTint;
  return l;
}

struct NarrativeManagerComp {
  char graphPath[160] = "";
  bool persistGlobals = true;
};

}  // namespace editor
// Salvar/abrir por grupo: usam os tipos acima.
#include "scene_io_render.hpp"
#include "scene_io_physics.hpp"
#include "scene_io_misc.hpp"
namespace editor {

// Objeto -> JSON: nome, tags e cada componente que ele tem (um bloco por componente).
inline tool::Json saveEntity(tool::Scene& sc, tool::Entity e) {
  using tool::Json;
  tool::World& w = sc.world();
  Json j = Json::object();
  if (auto* n = w.get<Name>(e)) j.set("name", std::string(n->text));
  Json tags = Json::array();
  const tool::TagMask m = w.tagMask(e);
  for (tool::TagId i = 0; i < sc.tags().size(); ++i) if (m.test(i)) tags.push(std::string(sc.tags().name(i)));
  j.set("tags", tags);
  if (auto* t = w.get<Transform>(e)) { Json o = Json::object(); o.set("pos", ser::vec(t->pos, 3)); o.set("rot", ser::vec(t->rot, 3)); o.set("scale", ser::vec(t->scale, 3)); j.set("transform", o); }
  scene_io::saveMesh(w, e, j);
  saveSpriteJson(w, e, j);
  scene_layers::save(w, e, j);
  scene_io::savePartMaterials(w, e, j);
  scene_io::saveMeshSlots(w, e, j);
  scene_io::saveMeshFix(w, e, j);
  scene_io::saveLight(w, e, j);
  scene_io::saveGlobalLight(w, e, j);
  scene_io::saveCamera(w, e, j);
  scene_io::saveRenderLayer(w, e, j);
  scene_io::saveSssLocal(w, e, j);
  scene_io::savePhysics(w, e, j);
  scene_io::saveSolidBody(w, e, j);
  scene_io::saveRigidBody2D(w, e, j);
  savePhysicsLinks(w, e, j);
  scene_io::saveTools(w, e, j);
  scene_io::saveLightProbe(w, e, j);
  scene_io::saveLightWindow(w, e, j);
  scene_io::savePlanarMirror(w, e, j);
  scene_io::saveScript(w, e, j);
  scene_io::saveAudio(w, e, j);
  scene_io::saveAnimator(w, e, j);
  scene_io::saveRig(w, e, j);
  scene_io::saveFlags(w, e, j);
  scene_io::saveEntityManager(w, e, j);
  scene_io::saveScriptVars(w, e, j);
  scene_io::saveVoxels(w, e, j);
  scene_io::saveProjectile(w, e, j);
  scene_io::saveDetailLevel(w, e, j);
  scene_io::saveEffectBox(w, e, j);
  scene_io::saveNarrativeManager(w, e, j);
  saveCanvasJson(w, e, j);
  scene_io::saveParticles(w, e, j);
  if (const auto* ho = w.get<HierOrder>(e)) j.set("hierOrder", static_cast<double>(ho->order));
  return j;
}

// JSON -> objeto novo com os componentes do arquivo; o que falta usa o padrao. O pai e ligado depois, em loadAllEntities.
inline tool::Entity loadEntity(tool::Scene& sc, const tool::Json& j) {
  tool::World& w = sc.world();
  tool::Entity e = w.create();
  Name n; ser::copyStr(n.text, sizeof n.text, j["name"].asString().empty() ? "Object" : j["name"].asString()); w.add<Name>(e, n);
  for (auto& t : j["tags"].items()) if (t.isString() && !t.asString().empty()) w.addTag(e, sc.tag(t.asString()));
  if (j.has("transform")) { Transform t; const auto& o = j["transform"]; ser::readVec(o["pos"], t.pos, 3); ser::readVec(o["rot"], t.rot, 3); ser::readVec(o["scale"], t.scale, 3); w.add<Transform>(e, t); }
  scene_io::loadMesh(w, e, j);
  loadSpriteJson(w, e, j);
  scene_io::loadPartMaterials(w, e, j);
  scene_io::loadMeshSlots(w, e, j);
  scene_io::loadMeshFix(w, e, j);
  scene_io::loadLight(w, e, j);
  scene_io::loadGlobalLight(w, e, j);
  scene_io::loadCamera(w, e, j);
  scene_io::loadRenderLayer(w, e, j);
  scene_io::loadSssLocal(w, e, j);
  scene_io::loadPhysics(w, e, j);
  scene_io::loadSolidBody(w, e, j);
  scene_io::loadRigidBody2D(w, e, j);
  loadPhysicsLinks(w, e, j);
  scene_io::loadTools(w, e, j);
  scene_io::loadLightWindow(w, e, j);
  scene_io::loadLightProbe(w, e, j);
  scene_io::loadPlanarMirror(w, e, j);
  scene_io::loadScript(w, e, j);
  scene_io::loadAudio(w, e, j);
  scene_io::loadAnimator(w, e, j);
  scene_io::loadRig(w, e, j);
  scene_io::loadFlags(w, e, j);
  scene_io::loadEntityManager(w, e, j);
  scene_io::loadScriptVars(w, e, j);
  scene_io::loadVoxels(w, e, j);
  scene_io::loadProjectile(w, e, j);
  scene_io::loadDetailLevel(w, e, j);
  scene_io::loadEffectBox(w, e, j);
  scene_io::loadNarrativeManager(w, e, j);
  loadCanvasJson(w, e, j);
  scene_layers::load(w, e, j);
  scene_io::loadLegacyParticles(w, e, j);
  scene_io::loadParticles(w, e, j);
  if (j.has("hierOrder")) w.add<HierOrder>(e, HierOrder{static_cast<int>(j["hierOrder"].asNumber(0.0))});
  return e;
}

// Percurso unico do que entra na cena salva (texto, undo e indice da selecao). Inclui as dormentes
// (streaming por regiao): eachEntity as pularia. Antes, flushPool: o pool guarda o que o jogo ja apagou.
template <class F> void eachSavedEntity(tool::Scene& sc, F&& fn) {
  sc.flushPool();
  sc.world().eachAlive([&](tool::Entity e) { if (!sc.world().has<WbTransient>(e)) fn(e); });   // cidade WB nunca e salva (R73)
}

// Todos os objetos -> array JSON; "parent" guarda a posicao do pai nesse array.
inline tool::Json saveAllEntities(tool::Scene& sc) {
  tool::World& w = sc.world();
  std::vector<tool::Entity> list;
  eachSavedEntity(sc, [&](tool::Entity e) { list.push_back(e); });
  std::unordered_map<uint32_t, int> idx;
  for (size_t i = 0; i < list.size(); ++i) idx[list[i].index] = static_cast<int>(i);
  tool::Json arr = tool::Json::array();
  for (const tool::Entity e : list) {
    tool::Json j = saveEntity(sc, e);
    if (auto* p = w.get<Parent>(e)) { auto it = idx.find(p->e.index); if (w.alive(p->e) && it != idx.end()) j.set("parent", it->second); }
    arr.push(j);
  }
  return arr;
}

// Array JSON -> objetos, depois liga os pais pelo indice (ignora indice invalido ou o proprio objeto).
inline std::vector<tool::Entity> loadAllEntities(tool::Scene& sc, const tool::Json& arr) {
  std::vector<tool::Entity> out;   // o limite de objetos e conferido por quem le o arquivo (scene_limits.hpp)
  for (auto& e : arr.items()) out.push_back(e.isObject() ? loadEntity(sc, e) : tool::Entity{});
  size_t k = 0;
  for (auto& e : arr.items()) {
    if (k >= out.size()) break;
    if (e.isObject() && e.has("parent") && sc.world().alive(out[k])) {
      const int pi = static_cast<int>(e["parent"].asNumber(-1));
      if (pi >= 0 && static_cast<size_t>(pi) < out.size() && static_cast<size_t>(pi) != k && sc.world().alive(out[static_cast<size_t>(pi)])) sc.world().add<Parent>(out[k], Parent{out[static_cast<size_t>(pi)]});
    }
    ++k;
  }
  return out;
}

} // namespace editor