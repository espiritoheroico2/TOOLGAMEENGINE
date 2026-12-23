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
// e documentado aqui: ver saveEntity().
// ToolEngine Editor - componentes dos objetos da cena e sua (de)serializacao em JSON.
#pragma once
#include "canvas_division.hpp"
#include "canvas_regions.hpp"
#include "free_values.hpp"
#include "ui_ids.hpp"
#include "ui_element_scale.hpp"
#include "tool/audio/audio.hpp"
#include "tool/canvas/canvas_layout.hpp"
#include "tool/core/json.hpp"
#include "shader_graph.hpp"   // grafo de nos: shader por particula e material
#include "sss_prismatic.hpp"
#include "tool/core/parallel.hpp"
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
// Luz da cena; syncRot acompanha a rotacao do objeto e target e o nome do objeto mirado.
// colorAlpha: alfa da cor da luz (color picker padrao). So e armazenado; o render ainda nao usa o alfa da luz.
struct LightComp { tool::Light light; bool syncRot = false; char target[40] = ""; float colorAlpha = 1.f; };

// Sprite 2D (plano 43, escopo 6): imagem inteira de um arquivo do projeto, com cor RGBA (alfa = opacidade), espelho
// em X e Y, pivo e ordem de desenho. O objeto e desenhado por um MeshRenderer derivado (shape 10, quad no plano XY),
// mantido por syncSpriteMesh(): quem altera o SpriteRenderer deve chamar essa funcao.
struct SpriteRenderer {
  std::uint32_t textureId = 0;     // caminho da imagem internado em MeshStringPool (0 = sem imagem)
  float color[4] = {1.f, 1.f, 1.f, 1.f};   // RGBA: o alfa multiplica a imagem
  bool flipX = false, flipY = false;
  float pivot[2] = {0.5f, 0.5f};   // 0..1; 0.5 = centro
  int order = 0;                   // ordem de desenho (maior fica na frente): vira MeshRenderer::sortOrder, usado no passe transparente da GPU
  // Folha de sprites (escopo 7): a imagem e cortada em colunas x linhas e o quad mostra so a celula `sliceIndex`
  // (0 = canto superior esquerdo, lendo da esquerda para a direita). 1 x 1 = a imagem inteira.
  int sliceCols = 1, sliceRows = 1, sliceIndex = 0;
  // Frame por alfa (escopo 7, A3): retangulo normalizado 0..1 da imagem (u0, v0, u1, v1; origem no canto superior
  // esquerdo). Quando useUvRect e true, substitui a grade (sliceCols, sliceRows e sliceIndex nao valem).
  bool useUvRect = false;
  float uvRect[4] = {0.f, 0.f, 1.f, 1.f};
  // Animacao (Q-213): nome do clipe criado no Sprite Editor (vazio = sem animacao), tocar ao iniciar e velocidade.
  // animTime/animPlaying sao so de execucao (nao salvos): o Play zera e o Stop restaura o quadro pela cena salva.
  char animClip[40] = "";
  bool animPlayOnStart = true;
  float animSpeed = 1.f;
  float animTime = 0.f;
  bool animPlaying = false;

  const char* texturePath() const { return MeshStringPool::instance().c_str(textureId); }
  void setTexturePath(std::string_view s) { textureId = MeshStringPool::instance().intern(s); }
};

// Shape do quad de sprite no MeshRenderer derivado (0..9 sao as formas primitivas e os modelos).
inline constexpr int kSpriteShape = 10;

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
  bool useGravity = true, freezeRotation = false, ccd = false, trigger = false;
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
  bool freezeRotation = false;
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

// Tipos de elemento de UI do jogo.
// Os quatro primeiros valores sao os antigos (arquivos salvos dependem deles): nao reordenar.
// Image = imagem do projeto; Window = painel com faixa de titulo; Menu = botoes em coluna; List = linhas de texto;
// Inventory = grade de slots (rows x cols); ListContainer = regiao com rolagem (linhas cortadas pela caixa).
enum class UiKind : int { Text = 0, Panel, Button, Bar, Image, Window, Menu, List, Inventory, ListContainer, Count };
// Maximo de textos (itens de Menu/List/ListContainer, rotulos de slots do Inventory) por elemento.
constexpr int kMaxUiEntries = 12;
// Tamanho de cada texto de entrada, com o zero final.
constexpr int kUiEntryLen = 32;
// Elemento de UI dentro de um canvas: posicao e tamanho em fracao do canvas, cor, texto e acao do botao.
struct UiElem {
  char id[32] = "";   // id unico do elemento no jogo inteiro, gerado na criacao (ver ui_ids.hpp): "e" + base36
  int region = 0;     // regiao do canvas onde o elemento esta (calculada pelo editor, ver canvas_regions.hpp)
  int z = 0;          // ordem Z: o de valor maior fica por cima dos outros
  int kind = 0; char text[64] = "Text"; float x = 0.05f, y = 0.05f, w = 0.2f, h = 0.08f; float color[4] = {1.f, 1.f, 1.f, 1.f};
  char action[40] = "";
  float maxValue = 100.f;
  float fontScale = 1.f;
  float scale = 1.f;          // escala do elemento a partir do centro (animacao de crescer e diminuir); 1 = normal
  float radius = 0.f; // raio do canto em pixels de projeto (0 = quadrado); limitado a metade do menor lado ao desenhar
  char name[64] = "";         // nome do elemento (so para a Hierarchy e o Inspector)
  char image[96] = "";        // imagem PNG/JPEG do projeto (caminho relativo); vazio = sem imagem. Image e Button usam
  bool shadow = false;        // sombra projetada (texto e elementos); desligada por padrao
  float shadowX = 2.f, shadowY = 2.f;   // deslocamento da sombra, em pixels de projeto
  float shadowBlur = 0.f;     // suavizacao da sombra em pixels de projeto (0 = borda dura); vira camadas com alfa decrescente
  float shadowColor[4] = {0.f, 0.f, 0.f, 0.6f};   // cor RGBA 0..1 da sombra
  float wrapWidth = 0.f;      // Text: largura de quebra de linha em pixels de projeto (0 = sem quebra)
  int rows = 3, cols = 4;     // Inventory: linhas e colunas de slots
  int entryCount = 0;         // quantidade de textos validos em entries (Menu, List, ListContainer, rotulos do Inventory)
  char entries[kMaxUiEntries][kUiEntryLen] = {};   // textos das entradas (um por botao, linha ou slot)
  bool preserveAspect = false;   // Image e Inventory: imagem encaixada mantendo a proporcao (sem esticar); padrao: estica
  char slotBackImage[96] = "";   // Inventory: imagem de fundo de cada slot (caminho do projeto); vazio = quadrado de sempre
  char slotFrontImage[96] = "";  // Inventory: imagem da frente de cada slot, sobre o fundo e abaixo do rotulo
};
// Maximo de elementos de UI por canvas.
constexpr int kMaxUi = 16;
// Poe o tamanho padrao (fracao do canvas), o raio e as entradas de exemplo de um tipo de elemento novo. Nao mexe em
// posicao, cor, id nem z. Os tipos antigos ficam como estao (so o kind muda).
inline void initUiKind(UiElem& e, int kind) {
  e.kind = kind;
  auto entry = [&e](const char* t) {
    if (e.entryCount < kMaxUiEntries) std::snprintf(e.entries[e.entryCount++], kUiEntryLen, "%s", t);
  };
  e.entryCount = 0;
  switch (static_cast<UiKind>(kind)) {
    case UiKind::Image: e.w = 0.12f; e.h = 0.2f; e.text[0] = 0; break;
    case UiKind::Window: e.w = 0.3f; e.h = 0.4f; e.radius = 4.f; std::snprintf(e.text, sizeof e.text, "%s", "Window"); break;
    case UiKind::Menu: e.w = 0.18f; e.h = 0.3f; e.radius = 6.f; e.text[0] = 0; entry("Start"); entry("Options"); entry("Quit"); break;
    case UiKind::List: e.w = 0.2f; e.h = 0.3f; e.text[0] = 0; entry("Item 1"); entry("Item 2"); entry("Item 3"); break;
    case UiKind::Inventory: e.w = 0.25f; e.h = 0.25f; e.radius = 3.f; e.rows = 3; e.cols = 4; e.text[0] = 0; break;
    case UiKind::ListContainer: e.w = 0.25f; e.h = 0.35f; e.radius = 4.f; e.text[0] = 0;
      for (int i = 1; i <= 8; ++i) { char b[kUiEntryLen]; std::snprintf(b, sizeof b, "Row %d", i); entry(b); } break;
    default: break;
  }
}
// Marca: objeto desativado (nao simula nem desenha).
struct Inactive {};
// Marca: objeto travado (nao pode ser selecionado/movido no editor).
struct Locked {};
// Marca: objeto do World Builder (cidade). Nao e salvo, nao entra no undo e sobrevive ao undo/Stop (clearScene keepTransient).
struct WbTransient {};
// Marca: o Entity Manager da cena (M8). Toda cena tem exatamente um; ele nao pode ser apagado nem duplicado.
// O script dele (Scripts/EntityManagerScript.js) e o lugar onde o jogo gerencia LODs, impostores e grupos de malhas.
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
// Canvas: a UI de jogo. Fica sobre a camera escolhida (camera vazia = todas as Principais), com ancora e tamanho
// (engine/canvas), e os elementos (texto, painel, botao, barra) em fracoes do proprio canvas. O cache guarda o
// retangulo do quadro atual e so e refeito quando o layout ou a area da camera mudam.
inline constexpr tool::canvas::Screen kDesignRef{1920.f, 1080.f};   // referencia dos layouts (pixels de projeto)
// Canvas de UI do jogo: layout/estilo/cache, camera alvo, cores, pontos e linhas de divisao, regioes e ate kMaxUi elementos.
struct CanvasComp {
  tool::canvas::Layout layout;
  tool::canvas::Style style;
  tool::canvas::Cache cache;
  char camera[40] = "";
  bool visible = true;        // "Visível no jogo": desenha na Game, para a camera escolhida
  bool showInScene = true;    // "Mostrar na Scene": previa (caixa e elementos) sobre a cena do editor
  float bg[4] = {0.f, 0.f, 0.f, 0.f};       // fundo RGBA 0..1 (alfa 0 = transparente)
  float edge[4] = {1.f, 1.f, 1.f, 1.f};    // cor da borda RGBA 0..1
  std::vector<canvas_division::Point> divisions;   // pontos de divisao (cruzes), em fracao do canvas
  std::vector<canvas_division::Line> divisionLines;   // linhas entre pontos de divisao
  canvas_regions::Regions regions;   // regioes cortadas pelas linhas, com numero (ver canvas_regions.hpp)
  int count = 0;
  UiElem items[kMaxUi];
};

// Canvas que cobre a camera inteira e acompanha a tela: o padrao de um canvas novo e de uma UI migrada.
inline CanvasComp FullCanvas() {
  CanvasComp c;
  c.layout.anchorX = 0.f;
  c.layout.anchorY = 0.f;
  c.layout.width = kDesignRef.w;
  c.layout.height = kDesignRef.h;
  c.layout.resize = tool::canvas::Resize::Scale;
  return c;
}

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
  int cmd = 0;                              // pedido pendente (consumido por Editor::updateFx): 1 Play, 2 Pause, 3 Stop (limpa), 4 Burst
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
  cam.fovY = c.fovDeg * kDeg2Rad; cam.nearZ = c.nearZ; cam.farZ = c.farZ;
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

// Ajudantes de serializacao JSON (ler com padrao/limite, gravar vetores).
namespace ser {

// float[n] -> array JSON.
inline tool::Json vec(const float* v, int n) { tool::Json a = tool::Json::array(); for (int i = 0; i < n; ++i) a.push(static_cast<double>(v[i])); return a; }
// Array JSON -> float[n]; so preenche os numeros que existem (o resto fica como estava).
inline void readVec(const tool::Json& j, float* v, int n) { const auto& it = j.items(); for (int i = 0; i < n && static_cast<size_t>(i) < it.size(); ++i) v[i] = static_cast<float>(it[static_cast<size_t>(i)].asNumber(v[i])); }
// Le uma cor RGBA (4 numeros): dados antigos so com RGB carregam com alfa 1.
inline void readRgba(const tool::Json& j, float* rgba) { std::vector<double> d; for (const auto& it : j.items()) d.push_back(it.asNumber(0.0)); editor::free_values::ReadRgba(d.data(), d.size(), rgba); }
// Numero da chave k, ou o padrao d se a chave nao existir.
inline float num(const tool::Json& j, const char* k, float d) { return j.has(k) ? static_cast<float>(j[k].asNumber(d)) : d; }
inline bool flag(const tool::Json& j, const char* k, bool d) { return j.has(k) ? j[k].asBool(d) : d; }
inline void copyStr(char* dst, size_t cap, const std::string& s) { std::snprintf(dst, cap, "%s", s.c_str()); }
// Numero da chave k preso em [lo, hi] (arquivos editados a mao).
inline float clampNum(const tool::Json& j, const char* k, float d, float lo, float hi) { return std::clamp(num(j, k, d), lo, hi); }

// Pos-processamento -> JSON.
inline tool::Json postFx(const tool::PostFx& p) {
  tool::Json o = tool::Json::object();
  o.set("enabled", p.enabled); o.set("exposure", static_cast<double>(p.exposure)); o.set("contrast", static_cast<double>(p.contrast)); o.set("saturation", static_cast<double>(p.saturation));
  o.set("tint", vec(p.tint, 4)); o.set("tintStrength", static_cast<double>(p.tintStrength)); o.set("vignette", static_cast<double>(p.vignette));
  o.set("vignetteSize", static_cast<double>(p.vignetteSize)); o.set("sharpen", static_cast<double>(p.sharpen)); o.set("additive", p.additive);
  return o;
}
// JSON -> pos-processamento, com cada valor preso numa faixa segura.
inline tool::PostFx readPostFx(const tool::Json& o) {
  tool::PostFx p;
  p.enabled = flag(o, "enabled", false); p.exposure = clampNum(o, "exposure", 0.f, -5.f, 5.f); p.contrast = clampNum(o, "contrast", 1.f, 0.2f, 3.f);
  p.saturation = clampNum(o, "saturation", 1.f, 0.f, 3.f); readVec(o["tint"], p.tint, 4); for (float& t : p.tint) t = std::clamp(t, 0.f, 1.f);
  p.tintStrength = clampNum(o, "tintStrength", 0.f, 0.f, 1.f); p.vignette = clampNum(o, "vignette", 0.f, 0.f, 1.f);
  p.vignetteSize = clampNum(o, "vignetteSize", 0.75f, 0.1f, 1.5f); p.sharpen = clampNum(o, "sharpen", 0.f, 0.f, 1.f); p.additive = flag(o, "additive", true);
  return p;
}

// Luz volumetrica: ajustes de um feixe e o modo da luz (cena antiga sem o campo: segue o global).
inline tool::Json volumetric(const tool::VolumetricParams& p) {
  tool::Json o = tool::Json::object();
  o.set("intensity", static_cast<double>(p.intensity)); o.set("density", static_cast<double>(p.density));
  o.set("anisotropy", static_cast<double>(p.anisotropy)); o.set("distance", static_cast<double>(p.distance));
  return o;
}
inline tool::VolumetricParams readVolumetric(const tool::Json& o, tool::VolumetricParams p) {
  p.intensity = num(o, "intensity", p.intensity); p.density = num(o, "density", p.density);
  p.anisotropy = num(o, "anisotropy", p.anisotropy); p.distance = num(o, "distance", p.distance);
  return tool::clampVolumetric(p);
}
inline tool::VolumetricMode volumetricMode(const tool::Json& o) {
  return static_cast<tool::VolumetricMode>(static_cast<int>(clampNum(o, "volMode", 1.f, 0.f, 2.f)));
}
} // namespace ser

// Elementos da UI <-> JSON. Um so formato para o Canvas e para a migracao de cenas antigas (bloco "ui").
inline tool::Json itemsJson(const CanvasComp& c) {
  tool::Json arr = tool::Json::array();
  for (int i = 0; i < c.count && i < kMaxUi; ++i) {
    const UiElem& it = c.items[i];
    tool::Json q = tool::Json::object();
    q.set("kind", it.kind); q.set("text", std::string(it.text)); q.set("action", std::string(it.action));
    q.set("id", std::string(it.id)); q.set("region", static_cast<double>(it.region)); q.set("z", static_cast<double>(it.z));
    q.set("rect", ser::vec(&it.x, 4)); q.set("color", ser::vec(it.color, 4));
    q.set("max", static_cast<double>(it.maxValue)); q.set("font", static_cast<double>(it.fontScale)); q.set("scale", static_cast<double>(it.scale));
    q.set("radius", static_cast<double>(it.radius));
    q.set("name", std::string(it.name)); q.set("image", std::string(it.image));
    q.set("preserveAspect", it.preserveAspect);
    q.set("slotBackImage", std::string(it.slotBackImage)); q.set("slotFrontImage", std::string(it.slotFrontImage));
    tool::Json sh = tool::Json::object();
    sh.set("on", it.shadow); sh.set("x", static_cast<double>(it.shadowX)); sh.set("y", static_cast<double>(it.shadowY));
    sh.set("blur", static_cast<double>(it.shadowBlur)); sh.set("color", ser::vec(it.shadowColor, 4));
    q.set("shadow", sh);
    q.set("wrap", static_cast<double>(it.wrapWidth));
    q.set("rows", static_cast<double>(it.rows)); q.set("cols", static_cast<double>(it.cols));
    tool::Json ents = tool::Json::array();
    for (int e = 0; e < it.entryCount && e < kMaxUiEntries; ++e) ents.push(std::string(it.entries[e]));
    q.set("entries", ents);
    arr.push(q);
  }
  return arr;
}
// Pontos de divisao do canvas -> JSON.
inline tool::Json divisionsJson(const CanvasComp& c) {
  tool::Json arr = tool::Json::array();
  for (const canvas_division::Point& p : c.divisions) {
    tool::Json q = tool::Json::object();
    q.set("x", static_cast<double>(p.x)); q.set("y", static_cast<double>(p.y)); q.set("name", p.name);
    arr.push(q);
  }
  return arr;
}
// Linhas entre pontos de divisao -> JSON.
inline tool::Json divisionLinesJson(const CanvasComp& c) {
  tool::Json arr = tool::Json::array();
  for (const canvas_division::Line& l : c.divisionLines) {
    tool::Json q = tool::Json::object();
    q.set("a", static_cast<double>(l.a)); q.set("b", static_cast<double>(l.b)); q.set("dotted", l.dotted);
    arr.push(q);
  }
  return arr;
}
// JSON -> linhas (maximo 128); ignora indices invalidos e linhas de um ponto nele mesmo.
inline void readDivisionLines(const tool::Json& arr, CanvasComp& c) {
  const auto& it = arr.items();
  for (size_t i = 0; i < it.size() && c.divisionLines.size() < 128; ++i) {
    canvas_division::Line l;
    l.a = static_cast<size_t>(std::max(0.0, it[i]["a"].asNumber(0.0)));
    l.b = static_cast<size_t>(std::max(0.0, it[i]["b"].asNumber(0.0)));
    l.dotted = it[i]["dotted"].asBool(false);
    if (l.a < c.divisions.size() && l.b < c.divisions.size() && l.a != l.b) c.divisionLines.push_back(l);
  }
}
// JSON -> pontos de divisao (maximo 64), posicoes presas em [0, 1].
inline void readDivisions(const tool::Json& arr, CanvasComp& c) {
  const auto& it = arr.items();
  for (size_t i = 0; i < it.size() && c.divisions.size() < 64; ++i) {
    canvas_division::Point p;
    p.x = canvas_division::clamp01(static_cast<float>(it[i]["x"].asNumber(0.5)));
    p.y = canvas_division::clamp01(static_cast<float>(it[i]["y"].asNumber(0.5)));
    p.name = it[i]["name"].asString();
    c.divisions.push_back(p);
  }
}
// JSON -> elementos de UI (ate kMaxUi); gera id novo se faltar e limita posicao, tamanho e fonte.
inline void readItems(const tool::Json& arr, CanvasComp& c) {
  for (const auto& q : arr.items()) {
    if (c.count >= kMaxUi || !q.isObject()) break;
    UiElem& it = c.items[c.count++];
    it.kind = std::clamp(static_cast<int>(q["kind"].asNumber(0)), 0, static_cast<int>(UiKind::Count) - 1);
    ser::copyStr(it.text, sizeof it.text, q["text"].asString()); ser::copyStr(it.action, sizeof it.action, q["action"].asString());
    ser::copyStr(it.id, sizeof it.id, q["id"].asString());
    if (ui_ids::parse(it.id) == 0) ser::copyStr(it.id, sizeof it.id, ui_ids::next());   // sem id valido: gera um novo
    else ui_ids::observe(it.id);                                                       // novos ids nao repetem este
    it.z = static_cast<int>(q["z"].asNumber(static_cast<double>(c.count - 1)));
    float r[4] = {it.x, it.y, it.w, it.h}; ser::readVec(q["rect"], r, 4);
    it.x = std::clamp(r[0], -2.f, 3.f); it.y = std::clamp(r[1], -2.f, 3.f); it.w = std::clamp(r[2], 0.f, 4.f); it.h = std::clamp(r[3], 0.f, 4.f);
    ser::readVec(q["color"], it.color, 4); it.maxValue = ser::clampNum(q, "max", 100.f, 0.0001f, 1e9f); it.fontScale = editor::free_values::ClampCanvasFontScale(ser::num(q, "font", 1.f));
    it.scale = editor::ui_element_scale::clampScale(static_cast<float>(q["scale"].asNumber(1.0)));   // cena antiga: 1
    // Arquivo antigo sem o campo: mantem o visual de antes (Panel 4 px, Button 6 px, demais 0).
    const float legacy = it.kind == static_cast<int>(UiKind::Panel) ? 4.f : it.kind == static_cast<int>(UiKind::Button) ? 6.f : 0.f;
    it.radius = ser::clampNum(q, "radius", legacy, 0.f, 1e4f);
    // Campos novos: arquivo antigo sem eles fica sem imagem, sem sombra, sem quebra (mesmo visual de antes).
    ser::copyStr(it.image, sizeof it.image, q["image"].asString());
    it.preserveAspect = ser::flag(q, "preserveAspect", false);   // arquivo antigo: estica como antes
    ser::copyStr(it.slotBackImage, sizeof it.slotBackImage, q["slotBackImage"].asString());
    ser::copyStr(it.slotFrontImage, sizeof it.slotFrontImage, q["slotFrontImage"].asString());
    ser::copyStr(it.name, sizeof it.name, q["name"].asString());   // arquivo antigo sem nome: fica ""
    const tool::Json& sh = q["shadow"];
    it.shadow = ser::flag(sh, "on", false);
    it.shadowX = ser::clampNum(sh, "x", 2.f, -200.f, 200.f); it.shadowY = ser::clampNum(sh, "y", 2.f, -200.f, 200.f);
    it.shadowBlur = ser::clampNum(sh, "blur", 0.f, 0.f, 100.f);
    ser::readVec(sh["color"], it.shadowColor, 4); for (float& ch : it.shadowColor) ch = std::clamp(ch, 0.f, 1.f);
    it.wrapWidth = ser::clampNum(q, "wrap", 0.f, 0.f, 1e5f);
    it.rows = std::clamp(static_cast<int>(ser::num(q, "rows", 3.f)), 1, 16); it.cols = std::clamp(static_cast<int>(ser::num(q, "cols", 4.f)), 1, 16);
    it.entryCount = 0;
    for (const auto& en : q["entries"].items()) {
      if (it.entryCount >= kMaxUiEntries) break;
      ser::copyStr(it.entries[it.entryCount++], kUiEntryLen, en.asString());
    }
  }
}

// Elemento novo no canvas: id unico da sessao e ordem Z acima de todos os outros elementos do canvas.
inline void stampNew(UiElem& e, const CanvasComp& c) {
  std::snprintf(e.id, sizeof e.id, "%s", ui_ids::next().c_str());
  int top = -1;
  for (int i = 0; i < c.count && i < kMaxUi; ++i) {
    if (&c.items[i] != &e) top = std::max(top, c.items[i].z);
  }
  e.z = top + 1;
}

// Sprite: deixa o MeshRenderer derivado igual ao SpriteRenderer (quad XY, textura, cor, alfa, espelho e pivo).
// Chamar ao criar, carregar ou editar o SpriteRenderer. O MeshRenderer nao e salvo para sprites: e refeito ao carregar.
inline void syncSpriteMesh(tool::World& w, tool::Entity e) {
  const SpriteRenderer* s = w.get<SpriteRenderer>(e);
  if (!s) return;
  MeshRenderer m;
  m.shape = kSpriteShape;
  m.color[0] = s->color[0]; m.color[1] = s->color[1]; m.color[2] = s->color[2];
  m.opacity = std::clamp(s->color[3], 0.f, 1.f);
  m.roughness = 1.f; m.metallic = 0.f;
  m.shaderMode = 1;                    // Unlit: sprite nao recebe sombreamento
  m.blendMode = 2;                     // transparente: a alfa da imagem e da cor vale
  m.castShadow = false; m.receiveShadow = false; m.doubleSided = true;
  m.setTexturePath(s->texturePath());
  // UV do material = uv * tiling + offset. A celula (c, r) de uma folha cols x rows vai de c/cols a (c+1)/cols; espelhada,
  // o sentido inverte (tiling negativo e offset na borda direita/inferior). Sem folha (1 x 1), vale o espelho puro.
  if (s->useUvRect) {
    // Frame por alfa: o retangulo (u0..u1, v0..v1) vale direto; espelhado, o inicio passa a ser a borda oposta.
    const float du = s->uvRect[2] - s->uvRect[0], dv = s->uvRect[3] - s->uvRect[1];
    m.uvTiling[0] = s->flipX ? -du : du;
    m.uvTiling[1] = s->flipY ? -dv : dv;
    m.uvOffset[0] = s->flipX ? s->uvRect[2] : s->uvRect[0];
    m.uvOffset[1] = s->flipY ? s->uvRect[3] : s->uvRect[1];
  } else {
    const int cols = std::clamp(s->sliceCols, 1, 64), rows = std::clamp(s->sliceRows, 1, 64);
    const int idx = std::clamp(s->sliceIndex, 0, cols * rows - 1);
    const int c = idx % cols, r = idx / cols;
    const float su = 1.f / static_cast<float>(cols), sv = 1.f / static_cast<float>(rows);
    m.uvTiling[0] = s->flipX ? -su : su;
    m.uvTiling[1] = s->flipY ? -sv : sv;
    m.uvOffset[0] = s->flipX ? static_cast<float>(c + 1) * su : static_cast<float>(c) * su;
    m.uvOffset[1] = s->flipY ? static_cast<float>(r + 1) * sv : static_cast<float>(r) * sv;
  }
  // Pivo empacotado em `node` (so modelos usam node; sprite nao): x << 8 | y, cada um 0..255 = 0..1 (128 = centro).
  const int px = static_cast<int>(std::lround(std::clamp(s->pivot[0], 0.f, 1.f) * 255.f));
  const int py = static_cast<int>(std::lround(std::clamp(s->pivot[1], 0.f, 1.f) * 255.f));
  m.node = (px << 8) | py;
  m.sortOrder = s->order;
  if (MeshRenderer* cur = w.get<MeshRenderer>(e)) *cur = m;
  else w.add<MeshRenderer>(e, m);
}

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
  if (auto* mr = w.get<MeshRenderer>(e); mr && !w.has<SpriteRenderer>(e)) {   // sprite: o MeshRenderer e derivado, nao salvo
    Json o = Json::object(); o.set("shape", mr->shape); o.set("color", ser::vec(mr->color, 3)); o.set("roughness", static_cast<double>(mr->roughness));
    o.set("metallic", static_cast<double>(mr->metallic)); o.set("model", std::string(mr->modelPath())); o.set("texture", std::string(mr->texturePath()));
    o.set("castShadow", mr->castShadow); o.set("receiveShadow", mr->receiveShadow); o.set("node", mr->node);
    o.set("emissive", ser::vec(mr->emissive, 4)); o.set("emissiveIntensity", static_cast<double>(mr->emissiveIntensity)); o.set("emissionOn", mr->emissionOn); o.set("opacity", static_cast<double>(mr->opacity));
    o.set("fogOn", mr->fogOn); o.set("fogColor", ser::vec(mr->fogColor, 4)); o.set("fogStart", static_cast<double>(mr->fogStart)); o.set("fogEnd", static_cast<double>(mr->fogEnd)); o.set("fogAmount", static_cast<double>(mr->fogAmount));
    if (mr->materialId != 0) o.set("material", std::string(mr->materialName()));   // so quando ha material (cenas sem material ficam iguais)
    // Campos avancados: so gravados quando diferem do padrao (cenas antigas ficam identicas).
    if (mr->normalMapId != 0) o.set("normalMap", std::string(mr->normalMapPath()));
    if (mr->normalStrength != 1.f) o.set("normalStrength", static_cast<double>(mr->normalStrength));
    if (mr->uvTiling[0] != 1.f || mr->uvTiling[1] != 1.f) o.set("uvTiling", ser::vec(mr->uvTiling, 2));
    if (mr->uvOffset[0] != 0.f || mr->uvOffset[1] != 0.f) o.set("uvOffset", ser::vec(mr->uvOffset, 2));
    if (mr->alphaCutoff != 0.f) o.set("alphaCutoff", static_cast<double>(mr->alphaCutoff));
    if (mr->doubleSided) o.set("doubleSided", true);
    if (mr->shaderMode != 0) o.set("shaderMode", static_cast<int>(mr->shaderMode));
    if (mr->blendMode != 0) o.set("blendMode", static_cast<int>(mr->blendMode));
    if (mr->clearcoat > 0.f) o.set("clearcoat", static_cast<double>(mr->clearcoat));
    if (mr->transmission > 0.f) o.set("transmission", static_cast<double>(mr->transmission));
    if (mr->sspEnabled) o.set("sspEnabled", true);
    j.set("mesh", o);
  }
  if (auto* sp = w.get<SpriteRenderer>(e)) {
    Json o = Json::object(); o.set("texture", std::string(sp->texturePath())); o.set("color", ser::vec(sp->color, 4));
    o.set("flipX", sp->flipX); o.set("flipY", sp->flipY); o.set("pivot", ser::vec(sp->pivot, 2)); o.set("order", sp->order);
    if (sp->sliceCols != 1 || sp->sliceRows != 1 || sp->sliceIndex != 0) {   // so quando ha folha (cenas antigas ficam iguais)
      o.set("sliceCols", sp->sliceCols); o.set("sliceRows", sp->sliceRows); o.set("sliceIndex", sp->sliceIndex);
    }
    if (sp->useUvRect) { o.set("useUvRect", true); o.set("uvRect", ser::vec(sp->uvRect, 4)); }
    if (sp->animClip[0]) {   // so com animacao (cenas antigas ficam iguais)
      o.set("animClip", std::string(sp->animClip)); o.set("animPlayOnStart", sp->animPlayOnStart); o.set("animSpeed", static_cast<double>(sp->animSpeed));
    }
    j.set("sprite", o);
  }
  if (auto* po = w.get<PartOverrides>(e)) {
    Json arr = Json::array();
    for (const PartOverride& it : po->items) {
      Json o = Json::object(); o.set("part", it.part); o.set("color", ser::vec(it.color, 3));
      o.set("roughness", static_cast<double>(it.roughness)); o.set("metallic", static_cast<double>(it.metallic));
      o.set("texture", std::string(it.texture)); arr.push(o);
    }
    j.set("partMaterials", arr);
  }
  if (auto* ms = w.get<MeshSlotsComp>(e)) {   // multimaterial: nomes dos slots + slot de cada face
    Json o = Json::object(); Json names = Json::array(); Json faces = Json::array();
    for (const std::string& n : ms->materials) names.push(n);
    for (std::uint16_t f : ms->faceSlot) faces.push(static_cast<int>(f));
    o.set("materials", names); o.set("faces", faces);
    j.set("meshSlots", o);
  }
  if (auto* fx = w.get<MeshImportFix>(e)) {   // ajuste de pivo/eixos do objeto (so existe quando ativado)
    Json o = Json::object(); o.set("pivot", ser::vec(fx->pivot, 3)); o.set("rot", ser::vec(fx->rot, 3)); o.set("flip", ser::vec(fx->flip, 3));
    j.set("meshFix", o);
  }
  if (auto* lc = w.get<LightComp>(e)) {
    Json o = Json::object(); const tool::Light& l = lc->light;
    o.set("type", static_cast<int>(l.type)); o.set("color", ser::vec(&l.color.x, 3)); o.set("intensity", static_cast<double>(l.intensity)); o.set("range", static_cast<double>(l.range));
    o.set("direction", ser::vec(&l.direction.x, 3)); o.set("castShadow", l.castShadow); o.set("syncRot", lc->syncRot); o.set("target", std::string(lc->target)); o.set("colorAlpha", static_cast<double>(lc->colorAlpha));
    o.set("innerAngle", static_cast<double>(l.innerAngle)); o.set("outerAngle", static_cast<double>(l.outerAngle));
    o.set("volMode", static_cast<int>(l.volMode)); o.set("vol", ser::volumetric(l.vol)); o.set("volTint", ser::vec(&l.volTint.x, 3)); j.set("light", o);
  }
  if (auto* g = w.get<GlobalLight>(e)) {
    Json o = Json::object(); o.set("color", ser::vec(g->color, 4)); o.set("intensity", static_cast<double>(g->intensity)); o.set("azimuth", static_cast<double>(g->azimuth));
    o.set("elevation", static_cast<double>(g->elevation)); o.set("ambient", ser::vec(g->ambient, 3)); o.set("dynamic", g->dynamic); o.set("dayHours", static_cast<double>(g->dayHours)); o.set("secondsPerHour", static_cast<double>(g->secondsPerHour));
    Json keys = Json::array();   // pontos de cor do ciclo: {hour, color[3]}
    for (const SkyKey& k : g->skyKeys) { Json kk = Json::object(); kk.set("hour", static_cast<double>(k.hour)); kk.set("color", ser::vec(k.color, 4)); keys.push(kk); }
    o.set("skyKeys", keys);
    o.set("volMode", static_cast<int>(g->volMode)); o.set("vol", ser::volumetric(g->vol)); o.set("volTint", ser::vec(&g->volTint.x, 3));
    o.set("castShadow", g->castShadow); j.set("globalLight", o);
  }
  if (auto* c = w.get<CameraComp>(e)) {
    Json o = Json::object(); o.set("fov", static_cast<double>(c->fovDeg)); o.set("near", static_cast<double>(c->nearZ)); o.set("far", static_cast<double>(c->farZ));
    o.set("ortho2D", c->ortho2D); o.set("orthoSize", static_cast<double>(c->orthoSize));
    o.set("soundEar", c->soundEar); o.set("earVolume", static_cast<double>(c->earVolume));
    o.set("layerMaskLo", static_cast<double>(static_cast<std::uint32_t>(c->layerMask & 0xffffffffull)));
    o.set("layerMaskHi", static_cast<double>(static_cast<std::uint32_t>(c->layerMask >> 32)));
    o.set("post", ser::postFx(c->post)); j.set("camera", o);
  }
  if (auto* rl = w.get<RenderLayerComp>(e); rl && rl->layerId != 0) j.set("renderLayer", static_cast<double>(rl->layerId));
  if (auto* sl = w.get<SssLocalComp>(e)) {
    Json o = Json::object();
    auto v3 = [&](const sss::V3& v) { float a[3] = {v.x, v.y, v.z}; return ser::vec(a, 3); };
    const int effMode = (sl->curve.mode != 0) ? std::clamp(sl->curve.mode, 0, 2) : (sl->curve.enabled ? 2 : 0);
    o.set("enabled", sl->curve.enabled);
    o.set("mode", effMode);
    o.set("preset", std::clamp(sl->curve.preset, 0, 4));
    o.set("scatterColor", ser::vec(sl->curve.scatterColor, 3));
    o.set("radius", static_cast<double>(sl->curve.radius));
    o.set("transmission", static_cast<double>(sl->curve.transmission));
    o.set("thickness", static_cast<double>(sl->curve.thickness));
    o.set("distortion", static_cast<double>(sl->curve.distortion));
    o.set("power", static_cast<double>(sl->curve.power));
    o.set("shadow", v3(sl->curve.shadow));
    o.set("neutral", v3(sl->curve.neutral));
    o.set("highlight", v3(sl->curve.highlight));
    o.set("wrap", static_cast<double>(sl->curve.wrap));
    o.set("strength", static_cast<double>(sl->curve.strength));
    j.set("sssLocal", o);
  }
  if (auto* p = w.get<PhysicsComp>(e)) {
    Json o = Json::object(); o.set("body", p->body); o.set("collider", p->collider); o.set("mass", static_cast<double>(p->mass)); o.set("friction", static_cast<double>(p->friction));
    o.set("bounciness", static_cast<double>(p->bounciness)); o.set("linearDamping", static_cast<double>(p->linearDamping)); o.set("angularDamping", static_cast<double>(p->angularDamping));
    o.set("gravityScale", static_cast<double>(p->gravityScale)); o.set("useGravity", p->useGravity); o.set("freezeRotation", p->freezeRotation); o.set("ccd", p->ccd); o.set("trigger", p->trigger);
    o.set("overrideGravity", p->overrideGravity); o.set("showCollider", p->showCollider); o.set("gravity", ser::vec(p->gravity, 3));
    if (p->simplifiedHull) o.set("simplified", true); // so grava quando ligado (cenas antigas ficam identicas)
    j.set("physics", o);
  }
  if (auto* sb = w.get<SolidBodyComp>(e)) {
    Json o = Json::object();
    o.set("collider", sb->collider); o.set("friction", static_cast<double>(sb->friction)); o.set("bounciness", static_cast<double>(sb->bounciness));
    o.set("trigger", sb->trigger); o.set("showCollider", sb->showCollider);
    if (sb->simplifiedHull) o.set("simplified", true);
    j.set("solidBody", o);
  }
  if (auto* rb2 = w.get<RigidBody2DComp>(e)) {   // corpo 2D: so grava as chaves relevantes (todas com valor padrao na leitura)
    Json o = Json::object();
    o.set("shape", rb2->shape); o.set("halfExtents", ser::vec(rb2->halfExtents, 2)); o.set("radius", static_cast<double>(rb2->radius));
    o.set("mass", static_cast<double>(rb2->mass)); o.set("gravityScale", static_cast<double>(rb2->gravityScale));
    o.set("linearDamping", static_cast<double>(rb2->linearDamping)); o.set("freezeRotation", rb2->freezeRotation);
    j.set("rigidbody2d", o);
  }
  if (auto* tl = w.get<ToolsComp>(e)) {
    Json arr = Json::array();
    for (int i = 0; i < tl->count && i < kMaxTools; ++i) {
      const ToolItem& t = tl->items[i]; Json o = Json::object();
      o.set("kind", t.kind); o.set("enabled", t.enabled); o.set("action", std::string(t.action)); o.set("target", std::string(t.target));
      o.set("a", static_cast<double>(t.a)); o.set("b", static_cast<double>(t.b)); o.set("c", static_cast<double>(t.c)); o.set("d", static_cast<double>(t.d)); o.set("player", t.player); o.set("mode", t.mode); arr.push(o);
    }
    j.set("tools", arr);
  }
  if (auto* lp = w.get<LightProbeComp>(e)) {
    Json o = Json::object();
    o.set("radius", static_cast<double>(lp->radius)); o.set("intensity", static_cast<double>(lp->intensity)); o.set("resolution", static_cast<double>(lp->resolution));
    o.set("autoBake", lp->autoBake); o.set("realtime", lp->realtime);
    o.set("transition", static_cast<double>(lp->transition)); o.set("occlusion", lp->occlusion);
    o.set("occlusionFade", static_cast<double>(lp->occlusionFade));
    o.set("bloom", lp->bloom); o.set("insideExposure", static_cast<double>(lp->insideExposure));
    o.set("shape", static_cast<double>(lp->shape));
    o.set("boxHalfX", static_cast<double>(lp->boxHalf[0])); o.set("boxHalfY", static_cast<double>(lp->boxHalf[1])); o.set("boxHalfZ", static_cast<double>(lp->boxHalf[2]));
    j.set("lightProbe", o);
  }
  if (auto* lw = w.get<LightWindowComp>(e)) {
    Json o = Json::object();
    o.set("width", static_cast<double>(lw->width)); o.set("height", static_cast<double>(lw->height));
    o.set("vol", ser::volumetric(lw->vol)); o.set("tint", ser::vec(&lw->tint.x, 3));
    j.set("lightWindow", o);
  }
  if (auto* pm = w.get<PlanarMirrorComp>(e)) {   // espelho planar: configuracao vai para a cena
    Json o = Json::object();
    o.set("strength", static_cast<double>(pm->strength)); o.set("resScale", static_cast<double>(pm->resScale));
    o.set("cullRadius", static_cast<double>(pm->cullRadius)); o.set("maxDist", static_cast<double>(pm->maxDist));
    j.set("planarMirror", o);
  }
  if (auto* sc2 = w.get<ScriptComp>(e)) { Json o = Json::object(); o.set("path", std::string(sc2->path)); o.set("enabled", sc2->enabled); j.set("script", o); }
  if (auto* a = w.get<AudioSource>(e)) {
    Json o = Json::object(); o.set("clip", std::string(a->clip)); o.set("volume", static_cast<double>(a->volume)); o.set("loop", a->loop); o.set("playOnStart", a->playOnStart);
    o.set("spatial", a->spatial); o.set("minDistance", static_cast<double>(a->minDistance)); o.set("maxDistance", static_cast<double>(a->maxDistance)); j.set("audio", o);
  }
  if (auto* an = w.get<AnimatorComp>(e)) {
    Json o = Json::object(); o.set("graph", std::string(an->graph)); o.set("speed", static_cast<double>(an->speed)); o.set("enabled", an->enabled);
    Json arr = Json::array();
    for (const AnimParam& p : an->params) { Json po = Json::object(); po.set("name", std::string(p.name)); po.set("value", static_cast<double>(p.value)); arr.push(po); }
    o.set("params", arr); j.set("animator", o);
  }
  if (auto* rg = w.get<RigComp>(e)) { Json o = Json::object(); o.set("rig", std::string(rg->rig)); o.set("enabled", rg->enabled); j.set("rigComp", o); }
  if (w.has<Inactive>(e)) j.set("inactive", true);
  if (w.has<Locked>(e)) j.set("locked", true);
  if (w.has<EntityManagerTag>(e)) {   // Entity Manager da cena (M8) + ajustes do caminho de GPU
    j.set("entityManager", true);
    if (const EntityManagerTag* emt = std::as_const(w).get<EntityManagerTag>(e)) {
      Json o = Json::object(); o.set("gpu", emt->gpuDriven); o.set("minPixels", static_cast<double>(emt->minPixels));
      o.set("lodPixels1", static_cast<double>(emt->lodPixels1)); o.set("lodPixels2", static_cast<double>(emt->lodPixels2));
      o.set("streaming", emt->streamingEnabled); o.set("regionSize", static_cast<double>(emt->regionSize));
      o.set("loadRadius", static_cast<double>(emt->loadRadius)); o.set("unloadRadius", static_cast<double>(emt->unloadRadius));
      j.set("entityManagerCfg", o);
    }
  }
  if (auto* sv = w.get<ScriptVars>(e); sv && !sv->items.empty()) {   // variaveis [visible] do script (M9)
    Json arr = Json::array();
    for (const ScriptVar& v : sv->items) {
      Json o = Json::object(); o.set("name", std::string(v.name)); o.set("type", v.type); o.set("def", std::string(v.def));
      o.set("num", static_cast<double>(v.num)); o.set("flag", v.flag); o.set("text", std::string(v.text)); o.set("rgb", ser::vec(v.rgb, 3));
      arr.push(o);
    }
    j.set("scriptVars", arr);
  }
  if (auto* vc = w.get<VoxelChunk>(e)) {
    Json o = Json::object(); o.set("cell", static_cast<double>(vc->cell)); o.set("palette", ser::vec(&vc->palette[0][0], kBlockTypes * 4));
    Json rle = Json::array();
    for (int i = 0; i < kChunkBlocks;) { const unsigned char v = vc->blocks[i]; int n = 1; while (i + n < kChunkBlocks && vc->blocks[i + n] == v) ++n; rle.push(static_cast<int>(v)); rle.push(n); i += n; }
    o.set("rle", rle); j.set("voxels", o);
  }
  if (auto* c = w.get<CanvasComp>(e)) {
    Json o = Json::object(); const auto& L = c->layout; const auto& S = c->style;
    o.set("ax", static_cast<double>(L.anchorX)); o.set("ay", static_cast<double>(L.anchorY));
    o.set("ox", static_cast<double>(L.offsetX)); o.set("oy", static_cast<double>(L.offsetY));
    o.set("w", static_cast<double>(L.width)); o.set("h", static_cast<double>(L.height));
    o.set("resize", std::string(L.resize == tool::canvas::Resize::Scale ? "scale" : "follow"));
    o.set("elem_scale", static_cast<double>(L.scale));   // escala do elemento (animacao de crescer e diminuir)
    o.set("radius", static_cast<double>(S.radius)); o.set("border_width", static_cast<double>(S.borderWidth));
    o.set("bg", ser::vec(c->bg, 4)); o.set("bc", ser::vec(c->edge, 4));
    o.set("camera", std::string(c->camera)); o.set("visible", c->visible); o.set("scene", c->showInScene);
    o.set("items", itemsJson(*c));
    o.set("divisions", divisionsJson(*c));
    o.set("lines", divisionLinesJson(*c));
    {
      tool::Json rg = tool::Json::object();
      rg.set("next", static_cast<double>(c->regions.next));
      tool::Json cells = tool::Json::array();
      for (std::uint16_t v : c->regions.cell) cells.push(static_cast<double>(v));
      rg.set("cells", cells);
      o.set("regions", rg);
    }
    j.set("canvas", o);
  }
  if (auto* p = w.get<ParticleFxComp>(e)) {   // particulas: o efeito vai inteiro na cena (formato da biblioteca)
    Json o = Json::object(); o.set("file", std::string(p->file)); o.set("playing", p->playing); o.set("mode2D", p->mode2D); o.set("auto2D", p->auto2D);
    if (p->useEcs) o.set("ecs", true);
    o.set("max", p->maxParticles); o.set("effect", tool::particles::effectToJson(p->fx));
    if (p->useShaderGraph) { o.set("shaderGraph", true); o.set("graph", shader_graph::toJson(p->graph)); }   // so quando ligado
    if (p->fluid) o.set("fluid", true);   // so quando ligado
    if (p->emitLight) {
      o.set("emitLight", true);
      o.set("lightColor", ser::vec(p->lightColor, 3));
      o.set("lightIntensity", static_cast<double>(p->lightIntensity));
      o.set("lightRange", static_cast<double>(p->lightRange));
      o.set("lightNoise", static_cast<double>(p->lightNoise));
      o.set("lightNoiseSpeed", static_cast<double>(p->lightNoiseSpeed));
      o.set("lightJitter", static_cast<double>(p->lightJitter));
      if (p->lightCastShadow) o.set("lightCastShadow", true);
    }
    j.set("particlesFx", o);
  }
  return j;
}

// JSON -> objeto novo com os componentes do arquivo; o que falta usa o padrao. O pai e ligado depois, em loadAllEntities.
inline tool::Entity loadEntity(tool::Scene& sc, const tool::Json& j) {
  tool::World& w = sc.world();
  tool::Entity e = w.create();
  Name n; ser::copyStr(n.text, sizeof n.text, j["name"].asString().empty() ? "Object" : j["name"].asString()); w.add<Name>(e, n);
  for (auto& t : j["tags"].items()) if (t.isString() && !t.asString().empty()) w.addTag(e, sc.tag(t.asString()));
  if (j.has("transform")) { Transform t; const auto& o = j["transform"]; ser::readVec(o["pos"], t.pos, 3); ser::readVec(o["rot"], t.rot, 3); ser::readVec(o["scale"], t.scale, 3); w.add<Transform>(e, t); }
  if (j.has("mesh")) {
    MeshRenderer m; const auto& o = j["mesh"]; m.shape = static_cast<int>(o["shape"].asNumber(0)); ser::readVec(o["color"], m.color, 3);
    m.roughness = ser::num(o, "roughness", 0.5f); m.metallic = ser::num(o, "metallic", 0.f); m.setModelPath(o["model"].asString()); m.setTexturePath(o["texture"].asString());
    m.castShadow = ser::flag(o, "castShadow", true); m.receiveShadow = ser::flag(o, "receiveShadow", true);
    m.node = static_cast<int>(o["node"].asNumber(-1));
    ser::readVec(o["emissive"], m.emissive, 4); m.emissiveIntensity = ser::num(o, "emissiveIntensity", 0.f);
    m.opacity = ser::clampNum(o, "opacity", 1.f, 0.f, 1.f);
    m.emissionOn = o.has("emissionOn") ? ser::flag(o, "emissionOn", false) : m.emissiveIntensity > 0.f;
    m.fogOn = ser::flag(o, "fogOn", false); ser::readVec(o["fogColor"], m.fogColor, 4);
    m.fogStart = ser::num(o, "fogStart", 5.f); m.fogEnd = ser::num(o, "fogEnd", 50.f);
    m.fogAmount = ser::clampNum(o, "fogAmount", 1.f, 0.f, 1.f);
    m.setMaterialName(o["material"].asString());   // ausente = vazio
    m.setNormalMapPath(o["normalMap"].asString());
    m.normalStrength = ser::clampNum(o, "normalStrength", 1.f, 0.f, 2.f);
    ser::readVec(o["uvTiling"], m.uvTiling, 2); ser::readVec(o["uvOffset"], m.uvOffset, 2);
    for (float& t : m.uvTiling) if (!(t > 0.f)) t = 1.f;   // tiling precisa ser > 0
    m.alphaCutoff = ser::clampNum(o, "alphaCutoff", 0.f, 0.f, 1.f);
    m.doubleSided = ser::flag(o, "doubleSided", false);
    m.shaderMode = static_cast<std::uint8_t>(std::clamp(static_cast<int>(ser::num(o, "shaderMode", 0.f)), 0, 6));
    m.blendMode = static_cast<std::uint8_t>(std::clamp(static_cast<int>(ser::num(o, "blendMode", 0.f)), 0, 3));
    m.clearcoat = ser::clampNum(o, "clearcoat", 0.f, 0.f, 1.f);
    m.transmission = ser::clampNum(o, "transmission", 0.f, 0.f, 1.f);
    m.sspEnabled = ser::flag(o, "sspEnabled", false);
    if (m.shape < 0 || m.shape > 9) m.shape = 0;
    w.add<MeshRenderer>(e, m);
  }
  if (j.has("sprite")) {
    SpriteRenderer sp; const auto& o = j["sprite"];
    sp.setTexturePath(o["texture"].asString());
    ser::readVec(o["color"], sp.color, 4);
    for (float& c : sp.color) c = std::clamp(c, 0.f, 1.f);
    sp.flipX = ser::flag(o, "flipX", false); sp.flipY = ser::flag(o, "flipY", false);
    ser::readVec(o["pivot"], sp.pivot, 2);
    for (float& p : sp.pivot) p = std::clamp(p, 0.f, 1.f);
    sp.order = static_cast<int>(o["order"].asNumber(0));
    sp.sliceCols = std::clamp(static_cast<int>(o["sliceCols"].asNumber(1)), 1, 64);
    sp.sliceRows = std::clamp(static_cast<int>(o["sliceRows"].asNumber(1)), 1, 64);
    sp.sliceIndex = std::clamp(static_cast<int>(o["sliceIndex"].asNumber(0)), 0, sp.sliceCols * sp.sliceRows - 1);
    sp.useUvRect = ser::flag(o, "useUvRect", false);
    if (o.has("uvRect")) {
      ser::readVec(o["uvRect"], sp.uvRect, 4);
      for (float& f : sp.uvRect) f = std::clamp(f, 0.f, 1.f);
    }
    ser::copyStr(sp.animClip, sizeof sp.animClip, o["animClip"].asString());
    sp.animPlayOnStart = ser::flag(o, "animPlayOnStart", true);
    sp.animSpeed = ser::clampNum(o, "animSpeed", 1.f, 0.f, 8.f);
    w.add<SpriteRenderer>(e, sp);
    syncSpriteMesh(w, e);
  }
  if (j.has("partMaterials")) {
    PartOverrides po;
    for (const auto& o : j["partMaterials"].items()) {
      PartOverride it; it.part = static_cast<int>(o["part"].asNumber(0));
      ser::readVec(o["color"], it.color, 3); it.roughness = ser::num(o, "roughness", 0.5f); it.metallic = ser::num(o, "metallic", 0.f);
      ser::copyStr(it.texture, sizeof it.texture, o["texture"].asString());
      po.items.push_back(it);
    }
    w.add<PartOverrides>(e, po);
  }
  if (j.has("meshSlots")) {   // cenas antigas nao tem a chave: nada e criado
    const auto& o = j["meshSlots"];
    MeshSlotsComp ms;
    ms.materials.clear();
    for (const auto& n : o["materials"].items()) ms.materials.push_back(n.asString());
    if (ms.materials.empty()) ms.materials.push_back(std::string());
    for (const auto& f : o["faces"].items()) {
      const double v = f.asNumber(0.0);
      ms.faceSlot.push_back(static_cast<std::uint16_t>(v < 0.0 ? 0.0 : (v > 65535.0 ? 0.0 : v)));
    }
    w.add<MeshSlotsComp>(e, ms);
  }
  if (j.has("meshFix")) {   // cenas antigas nao tem a chave: nada e criado
    const auto& o = j["meshFix"];
    MeshImportFix fx;
    ser::readVec(o["pivot"], fx.pivot, 3); ser::readVec(o["rot"], fx.rot, 3); ser::readVec(o["flip"], fx.flip, 3);
    for (float& f : fx.flip) f = (f < 0.f) ? -1.f : 1.f;   // espelho so vale -1 ou 1 (evita escala acidental)
    w.add<MeshImportFix>(e, fx);
  }
  if (j.has("light")) {
    tool::Light l; const auto& o = j["light"]; const int ty = static_cast<int>(o["type"].asNumber(1)); l.type = static_cast<tool::LightType>(ty < 0 || ty > 2 ? 1 : ty);
    ser::readVec(o["color"], &l.color.x, 3); l.intensity = ser::num(o, "intensity", 1.f); l.range = ser::num(o, "range", 10.f); ser::readVec(o["direction"], &l.direction.x, 3); l.castShadow = ser::flag(o, "castShadow", false);
    l.outerAngle = ser::clampNum(o, "outerAngle", l.outerAngle, 0.02f, 1.5f); l.innerAngle = ser::clampNum(o, "innerAngle", l.innerAngle, 0.f, l.outerAngle);
    l.volMode = ser::volumetricMode(o); l.vol = ser::readVolumetric(o["vol"], l.vol); if (o.has("volTint")) ser::readVec(o["volTint"], &l.volTint.x, 3);
    LightComp lcomp{l}; lcomp.syncRot = ser::flag(o, "syncRot", false); lcomp.colorAlpha = ser::clampNum(o, "colorAlpha", 1.f, 0.f, 1.f); ser::copyStr(lcomp.target, sizeof lcomp.target, o["target"].asString());
    w.add<LightComp>(e, lcomp);
  }
  if (j.has("globalLight")) {
    GlobalLight g; const auto& o = j["globalLight"]; ser::readRgba(o["color"], g.color); g.intensity = ser::num(o, "intensity", g.intensity);
    g.azimuth = ser::num(o, "azimuth", g.azimuth); g.elevation = ser::num(o, "elevation", g.elevation); ser::readVec(o["ambient"], g.ambient, 3);
    g.dynamic = ser::flag(o, "dynamic", false);
    g.dayHours = ser::clampNum(o, "dayHours", 24.f, 0.5f, 240.f);
    g.secondsPerHour = ser::clampNum(o, "secondsPerHour", 60.f, 0.1f, 3600.f);
    if (o.has("skyKeys")) for (const auto& it : o["skyKeys"].items()) {   // cores do ciclo; pontos sem cor valida ficam de fora
      SkyKey k; k.hour = ser::clampNum(it, "hour", 12.f, 0.f, 240.f); ser::readRgba(it["color"], k.color);   // dados antigos sem alfa: alfa 1
      g.skyKeys.push_back(k);
    }
    g.volMode = ser::volumetricMode(o); g.vol = ser::readVolumetric(o["vol"], g.vol); if (o.has("volTint")) ser::readVec(o["volTint"], &g.volTint.x, 3);
    g.castShadow = ser::flag(o, "castShadow", true); w.add<GlobalLight>(e, g);
  }
  if (j.has("camera")) {
    CameraComp c; const auto& o = j["camera"]; c.fovDeg = ser::num(o, "fov", c.fovDeg); c.nearZ = ser::num(o, "near", c.nearZ); c.farZ = ser::num(o, "far", c.farZ);
    c.ortho2D = ser::flag(o, "ortho2D", false); c.orthoSize = ser::num(o, "orthoSize", c.orthoSize);
    c.soundEar = ser::flag(o, "soundEar", false); c.earVolume = ser::num(o, "earVolume", 1.f);
    if (o.has("layerMaskLo") || o.has("layerMaskHi")) {
      const std::uint64_t lo = static_cast<std::uint32_t>(o["layerMaskLo"].asNumber(0xffffffffu));
      const std::uint64_t hi = static_cast<std::uint32_t>(o["layerMaskHi"].asNumber(0xffffffffu));
      c.layerMask = lo | (hi << 32);
    }
    if (o.has("post")) c.post = ser::readPostFx(o["post"]);
    w.add<CameraComp>(e, c);
  }
  if (j.has("renderLayer") && j["renderLayer"].isNumber()) {
    const int lid = std::clamp(static_cast<int>(j["renderLayer"].asNumber(0)), 0, 63);
    w.add<RenderLayerComp>(e, RenderLayerComp{static_cast<std::uint32_t>(lid)});
  }
  if (j.has("sssLocal") && j["sssLocal"].isObject()) {
    SssLocalComp sl;
    const auto& o = j["sssLocal"];
    sl.curve.enabled = ser::flag(o, "enabled", true);
    if (o.has("mode") && o["mode"].isNumber()) {
      sl.curve.mode = std::clamp(static_cast<int>(o["mode"].asNumber(0)), 0, 2);
      sl.curve.enabled = (sl.curve.mode != 0);
    } else {
      sl.curve.mode = sl.curve.enabled ? 2 : 0;
    }
    sl.curve.preset = std::clamp(static_cast<int>(o["preset"].asNumber(0)), 0, 4);
    if (o.has("scatterColor")) {
      ser::readVec(o["scatterColor"], sl.curve.scatterColor, 3);
      for (float& c : sl.curve.scatterColor) c = std::clamp(c, 0.f, 1.f);
    }
    sl.curve.radius = ser::clampNum(o, "radius", 0.012f, 0.0005f, 1.f);
    sl.curve.transmission = ser::clampNum(o, "transmission", 0.35f, 0.f, 2.f);
    sl.curve.thickness = ser::clampNum(o, "thickness", 0.5f, 0.01f, 5.f);
    sl.curve.distortion = ser::clampNum(o, "distortion", 0.25f, 0.f, 1.f);
    sl.curve.power = ser::clampNum(o, "power", 4.f, 1.f, 16.f);
    auto readV3 = [&](const char* k, sss::V3& dst) {
      float a[3] = {dst.x, dst.y, dst.z};
      ser::readVec(o[k], a, 3);
      dst = {std::clamp(a[0], 0.f, 1.f), std::clamp(a[1], 0.f, 1.f), std::clamp(a[2], 0.f, 1.f)};
    };
    readV3("shadow", sl.curve.shadow);
    readV3("neutral", sl.curve.neutral);
    readV3("highlight", sl.curve.highlight);
    sl.curve.wrap = ser::clampNum(o, "wrap", 0.3f, 0.f, 1.f);
    sl.curve.strength = ser::clampNum(o, "strength", 1.f, 0.f, 1.f);
    w.add<SssLocalComp>(e, sl);
  }
  if (j.has("physics")) {
    PhysicsComp p; const auto& o = j["physics"];
    p.body = std::clamp(static_cast<int>(o["body"].asNumber(1)), 0, 2); p.collider = std::clamp(static_cast<int>(o["collider"].asNumber(0)), 0, 2);
    p.mass = ser::clampNum(o, "mass", 1.f, 0.001f, 1e6f); p.friction = ser::clampNum(o, "friction", 0.5f, 0.f, 5.f); p.bounciness = ser::clampNum(o, "bounciness", 0.f, 0.f, 1.f);
    p.linearDamping = ser::clampNum(o, "linearDamping", 0.01f, 0.f, 100.f); p.angularDamping = ser::clampNum(o, "angularDamping", 0.05f, 0.f, 100.f);
    p.gravityScale = ser::clampNum(o, "gravityScale", 1.f, -10.f, 10.f); p.useGravity = ser::flag(o, "useGravity", true); p.freezeRotation = ser::flag(o, "freezeRotation", false);
    p.ccd = ser::flag(o, "ccd", false); p.trigger = ser::flag(o, "trigger", false); p.overrideGravity = ser::flag(o, "overrideGravity", false);
    p.showCollider = ser::flag(o, "showCollider", false);   // ausente = false
    p.simplifiedHull = ser::flag(o, "simplified", false);   // ausente = modo atual
    ser::readVec(o["gravity"], p.gravity, 3); for (float& g : p.gravity) g = std::clamp(g, -1000.f, 1000.f);
    w.add<PhysicsComp>(e, p);
  }
  if (j.has("solidBody")) {
    SolidBodyComp sb; const auto& o = j["solidBody"];
    sb.collider = std::clamp(static_cast<int>(o["collider"].asNumber(0)), 0, 2);
    sb.friction = ser::clampNum(o, "friction", 0.5f, 0.f, 5.f);
    sb.bounciness = ser::clampNum(o, "bounciness", 0.f, 0.f, 1.f);
    sb.trigger = ser::flag(o, "trigger", false);
    sb.showCollider = ser::flag(o, "showCollider", false);
    sb.simplifiedHull = ser::flag(o, "simplified", false);
    w.add<SolidBodyComp>(e, sb);
  }
  if (j.has("rigidbody2d")) {
    RigidBody2DComp rb2; const auto& o = j["rigidbody2d"];
    rb2.shape = std::clamp(static_cast<int>(o["shape"].asNumber(0)), 0, 1);
    ser::readVec(o["halfExtents"], rb2.halfExtents, 2);
    for (float& h : rb2.halfExtents) h = std::clamp(h, 0.005f, 1000.f);
    rb2.radius = ser::clampNum(o, "radius", 0.5f, 0.005f, 1000.f);
    rb2.mass = ser::clampNum(o, "mass", 1.f, 0.f, 100000.f);
    rb2.gravityScale = ser::clampNum(o, "gravityScale", 1.f, -10.f, 10.f);
    rb2.linearDamping = ser::clampNum(o, "linearDamping", 0.02f, 0.f, 10.f);
    rb2.freezeRotation = ser::flag(o, "freezeRotation", false);
    w.add<RigidBody2DComp>(e, rb2);
  }
  if (j.has("tools")) {
    ToolsComp tl;
    for (auto& o : j["tools"].items()) {
      if (tl.count >= kMaxTools || !o.isObject()) break;
      const int kind = static_cast<int>(o["kind"].asNumber(0));
      if (kind < 0 || kind >= static_cast<int>(ToolKind::Count)) continue;   // ferramenta removida (ex.: Script library)
      ToolItem& t = tl.items[tl.count++];
      t.kind = kind; t.enabled = ser::flag(o, "enabled", true);
      ser::copyStr(t.action, sizeof t.action, o["action"].asString()); ser::copyStr(t.target, sizeof t.target, o["target"].asString());
      t.a = ser::clampNum(o, "a", 0.f, -1e6f, 1e6f); t.b = ser::clampNum(o, "b", 0.f, -1e6f, 1e6f); t.c = ser::clampNum(o, "c", 0.f, -1e6f, 1e6f); t.d = ser::clampNum(o, "d", 0.f, -1e6f, 1e6f);
      t.player = std::clamp(static_cast<int>(o["player"].asNumber(1)), 1, 8); t.mode = std::clamp(static_cast<int>(o["mode"].asNumber(0)), 0, 3);
    }
    w.add<ToolsComp>(e, tl);
  }
  if (j.has("lightWindow")) {
    const auto& o = j["lightWindow"]; LightWindowComp lw;
    lw.width = ser::clampNum(o, "width", lw.width, 0.01f, 100.f); lw.height = ser::clampNum(o, "height", lw.height, 0.01f, 100.f);
    lw.vol = ser::readVolumetric(o["vol"], lw.vol); if (o.has("tint")) ser::readVec(o["tint"], &lw.tint.x, 3);
    w.add<LightWindowComp>(e, lw);
  }
  if (j.has("lightProbe")) {   // Indirect Light Probe: a configuracao vai para a cena (a luz indireta baked nao; ela e refeita ao abrir)
    const auto& o = j["lightProbe"]; LightProbeComp lp;
    lp.radius = static_cast<float>(o["radius"].asNumber(lp.radius)); lp.intensity = static_cast<float>(o["intensity"].asNumber(lp.intensity));
    lp.resolution = static_cast<int>(o["resolution"].asNumber(lp.resolution));
    lp.autoBake = ser::flag(o, "autoBake", lp.autoBake); lp.realtime = ser::flag(o, "realtime", lp.realtime);
    lp.transition = ser::clampNum(o, "transition", 3.f, 0.f, 50.f);
    lp.occlusion = ser::flag(o, "occlusion", lp.occlusion);
    lp.occlusionFade = ser::clampNum(o, "occlusionFade", 0.5f, 0.f, 5.f);
    lp.bloom = ser::flag(o, "bloom", lp.bloom);
    lp.insideExposure = ser::clampNum(o, "insideExposure", 0.f, -4.f, 4.f);
    lp.shape = static_cast<std::uint8_t>(std::clamp(static_cast<int>(ser::num(o, "shape", 0.f)), 0, 1));
    lp.boxHalf[0] = ser::clampNum(o, "boxHalfX", 15.f, 0.5f, 200.f);
    lp.boxHalf[1] = ser::clampNum(o, "boxHalfY", 15.f, 0.5f, 200.f);
    lp.boxHalf[2] = ser::clampNum(o, "boxHalfZ", 15.f, 0.5f, 200.f);
    w.add<LightProbeComp>(e, lp);
  }
  if (j.has("planarMirror")) {   // espelho planar: valores limitados a faixas seguras
    const auto& o = j["planarMirror"]; PlanarMirrorComp pm;
    pm.strength = std::clamp(static_cast<float>(o["strength"].asNumber(pm.strength)), 0.f, 1.f);
    pm.resScale = std::clamp(static_cast<float>(o["resScale"].asNumber(pm.resScale)), 0.25f, 1.f);
    pm.cullRadius = std::clamp(static_cast<float>(o["cullRadius"].asNumber(pm.cullRadius)), 0.5f, 1000.f);
    pm.maxDist = std::clamp(static_cast<float>(o["maxDist"].asNumber(pm.maxDist)), 1.f, 5000.f);
    w.add<PlanarMirrorComp>(e, pm);
  }
  if (j.has("script")) { ScriptComp sc2; const auto& o = j["script"]; ser::copyStr(sc2.path, sizeof sc2.path, o["path"].asString()); sc2.enabled = ser::flag(o, "enabled", true); w.add<ScriptComp>(e, sc2); }
  if (j.has("audio")) {
    AudioSource a; const auto& o = j["audio"]; ser::copyStr(a.clip, sizeof a.clip, o["clip"].asString()); a.volume = ser::num(o, "volume", 1.f);
    a.loop = ser::flag(o, "loop", true); a.playOnStart = ser::flag(o, "playOnStart", true); a.spatial = ser::flag(o, "spatial", true);
    a.minDistance = ser::num(o, "minDistance", 1.f); a.maxDistance = ser::num(o, "maxDistance", 30.f); w.add<AudioSource>(e, a);
  }
  if (j.has("animator") && j["animator"].isObject()) {   // entrada nao confiavel: limita parametros e prende a velocidade
    AnimatorComp an; const auto& o = j["animator"];
    ser::copyStr(an.graph, sizeof an.graph, o["graph"].asString()); an.speed = std::clamp(ser::num(o, "speed", 1.f), -100.f, 100.f); an.enabled = ser::flag(o, "enabled", true);
    if (o.has("params")) for (auto& po : o["params"].items()) {
      if (an.params.size() >= static_cast<size_t>(kMaxAnimParams) || !po.isObject()) break;
      AnimParam p; ser::copyStr(p.name, sizeof p.name, po["name"].asString()); p.value = std::clamp(ser::num(po, "value", 0.f), -1e9f, 1e9f);
      if (p.name[0]) an.params.push_back(p);
    }
    w.add<AnimatorComp>(e, an);
  }
  if (j.has("rigComp") && j["rigComp"].isObject()) { RigComp rg; const auto& o = j["rigComp"]; ser::copyStr(rg.rig, sizeof rg.rig, o["rig"].asString()); rg.enabled = ser::flag(o, "enabled", true); w.add<RigComp>(e, rg); }
  if (j["inactive"].isBool() && j["inactive"].asBool()) w.add<Inactive>(e, Inactive{});
  if (j["locked"].isBool() && j["locked"].asBool()) w.add<Locked>(e, Locked{});
  if (j["entityManager"].isBool() && j["entityManager"].asBool()) {
    EntityManagerTag emt;
    if (j.has("entityManagerCfg") && j["entityManagerCfg"].isObject()) {   // cenas antigas nao tem: ficam os padroes
      const auto& o = j["entityManagerCfg"];
      emt.gpuDriven = ser::flag(o, "gpu", true);
      emt.minPixels = std::clamp(ser::num(o, "minPixels", 0.5f), 0.f, 64.f);
      emt.lodPixels1 = std::clamp(ser::num(o, "lodPixels1", 24.f), 0.f, 4096.f);
      emt.lodPixels2 = std::clamp(ser::num(o, "lodPixels2", 8.f), 0.f, 4096.f);
      emt.streamingEnabled = ser::flag(o, "streaming", false);
      emt.regionSize = std::clamp(ser::num(o, "regionSize", 64.f), 4.f, 256.f);
      emt.loadRadius = std::clamp(ser::num(o, "loadRadius", 400.f), 8.f, 10000.f);
      emt.unloadRadius = std::clamp(ser::num(o, "unloadRadius", 520.f), emt.loadRadius + 4.f, 12000.f);
    }
    w.add<EntityManagerTag>(e, emt);
  }
  if (j.has("scriptVars")) {   // entrada nao confiavel: limita a quantidade e prende os valores
    ScriptVars sv;
    for (auto& o : j["scriptVars"].items()) {
      if (sv.items.size() >= static_cast<size_t>(kMaxScriptVars) || !o.isObject()) break;
      ScriptVar v;
      ser::copyStr(v.name, sizeof v.name, o["name"].asString()); ser::copyStr(v.def, sizeof v.def, o["def"].asString());
      ser::copyStr(v.text, sizeof v.text, o["text"].asString());
      v.type = std::clamp(static_cast<int>(o["type"].asNumber(0)), 0, 3);
      v.num = std::clamp(ser::num(o, "num", 0.f), -1e9f, 1e9f); v.flag = ser::flag(o, "flag", false);
      ser::readVec(o["rgb"], v.rgb, 3); for (float& c : v.rgb) c = std::clamp(c, 0.f, 1.f);
      if (v.name[0]) sv.items.push_back(v);
    }
    if (!sv.items.empty()) w.add<ScriptVars>(e, sv);
  }
  if (j.has("voxels")) {
    VoxelChunk vc; const auto& o = j["voxels"]; vc.cell = ser::clampNum(o, "cell", 1.f, 0.01f, 100.f);
    // Paleta: cenas novas gravam RGBA por tipo (kBlockTypes * 4); antigas, so RGB (kBlockTypes * 3). Le por tipo, para
    // que o formato antigo nao desloque as cores; sem alfa gravado, o alfa fica 1.
    {
      const auto& pal = o["palette"].items();
      const std::size_t stride = pal.size() >= static_cast<std::size_t>(kBlockTypes) * 4 ? 4 : 3;
      for (int t = 0; t < kBlockTypes; ++t) {
        for (int c = 0; c < 3; ++c) {
          const std::size_t idx = static_cast<std::size_t>(t) * stride + static_cast<std::size_t>(c);
          if (idx < pal.size()) vc.palette[t][c] = static_cast<float>(pal[idx].asNumber(vc.palette[t][c]));
        }
        if (stride == 4) vc.palette[t][3] = static_cast<float>(pal[static_cast<std::size_t>(t) * 4 + 3].asNumber(1.0));
      }
    }
    int pos = 0; const auto& runs = o["rle"].items();
    for (size_t k = 0; k + 1 < runs.size() && pos < kChunkBlocks; k += 2) {
      const int v = std::clamp(static_cast<int>(runs[k].asNumber(0)), 0, kBlockTypes - 1);
      const int cnt = std::clamp(static_cast<int>(runs[k + 1].asNumber(0)), 0, kChunkBlocks - pos);
      for (int q = 0; q < cnt; ++q) vc.blocks[pos++] = static_cast<unsigned char>(v);
    }
    w.add<VoxelChunk>(e, vc);
  }
  if (j.has("ui") && !j.has("canvas")) {   // cena antiga: a UI do jogo vira um canvas que cobre a camera inteira
    CanvasComp c = FullCanvas(); const auto& o = j["ui"];
    ser::copyStr(c.camera, sizeof c.camera, o["camera"].asString()); c.visible = ser::flag(o, "visible", true);
    readItems(o["items"], c);
    w.add<CanvasComp>(e, c);
  }
  if (j.has("canvas")) {
    CanvasComp c; const auto& o = j["canvas"];
    c.layout.anchorX = ser::clampNum(o, "ax", 0.5f, -2.f, 3.f); c.layout.anchorY = ser::clampNum(o, "ay", 0.5f, -2.f, 3.f);
    c.layout.offsetX = ser::clampNum(o, "ox", 0.f, -1e5f, 1e5f); c.layout.offsetY = ser::clampNum(o, "oy", 0.f, -1e5f, 1e5f);
    c.layout.width = ser::clampNum(o, "w", 320.f, 1.f, 1e5f); c.layout.height = ser::clampNum(o, "h", 240.f, 1.f, 1e5f);
    c.layout.resize = o["resize"].asString() == "scale" ? tool::canvas::Resize::Scale : tool::canvas::Resize::Follow;
    c.layout.scale = ser::clampNum(o, "elem_scale", 1.f, 0.01f, 100.f);   // cenas antigas sem o campo ficam em 1
    c.style.radius = ser::clampNum(o, "radius", 0.f, 0.f, 1e4f); c.style.borderWidth = ser::clampNum(o, "border_width", 0.f, 0.f, 1000.f);
    ser::readVec(o["bg"], c.bg, 4); ser::readVec(o["bc"], c.edge, 4);
    ser::copyStr(c.camera, sizeof c.camera, o["camera"].asString()); c.visible = ser::flag(o, "visible", true);
    c.showInScene = ser::flag(o, "scene", true);
    readItems(o["items"], c);
    readDivisions(o["divisions"], c);
    readDivisionLines(o["lines"], c);
    {
      const auto& cells = o["regions"]["cells"].items();
      if (cells.size() == c.regions.cell.size()) {
        for (std::size_t i = 0; i < cells.size(); ++i) c.regions.cell[i] = static_cast<std::uint16_t>(std::max(0.0, cells[i].asNumber(0.0)));
        c.regions.next = std::max(1, static_cast<int>(o["regions"]["next"].asNumber(1.0)));
      }
    }
    w.add<CanvasComp>(e, c);
  }
  if (j.has("particles") && !j.has("particlesFx")) {   // cena antiga (ParticleComp, removido): vira ParticleFxComp equivalente
    tool::particles::LegacyEmitter p; const auto& o = j["particles"]; p.emitting = ser::flag(o, "emitting", true); p.loop = ser::flag(o, "loop", true); p.maxParticles = std::clamp(static_cast<int>(o["max"].asNumber(200)), 1, 5000);
    p.rate = ser::clampNum(o, "rate", 40.f, 0.f, 5000.f); p.lifetime = ser::clampNum(o, "lifetime", 1.5f, 0.05f, 60.f); p.speed = ser::clampNum(o, "speed", 3.f, 0.f, 500.f); p.spread = ser::clampNum(o, "spread", 25.f, 0.f, 180.f);
    p.size = ser::clampNum(o, "size", 0.12f, 0.001f, 50.f); p.sizeEnd = ser::clampNum(o, "sizeEnd", 0.02f, 0.f, 50.f); p.gravityScale = ser::clampNum(o, "gravityScale", 1.f, -10.f, 10.f);
    p.bounce = ser::clampNum(o, "bounce", 0.f, 0.f, 1.f); p.floorY = ser::clampNum(o, "floorY", -1000.f, -1e5f, 1e5f);
    ser::readVec(o["color"], p.color, 3); ser::readVec(o["colorEnd"], p.colorEnd, 3); p.alpha = ser::clampNum(o, "alpha", 0.9f, 0.f, 1.f); p.worldSpace = ser::flag(o, "worldSpace", true);
    for (int c = 0; c < 3; ++c) { p.color2[c] = p.color[c] + (p.colorEnd[c] - p.color[c]) / 3.f; p.color3[c] = p.color[c] + (p.colorEnd[c] - p.color[c]) * 2.f / 3.f; }
    ser::readVec(o["color2"], p.color2, 3); ser::readVec(o["color3"], p.color3, 3);
    p.form = std::clamp(static_cast<int>(o["form"].asNumber(0)), 0, 6); p.area = std::clamp(static_cast<int>(o["area"].asNumber(0)), 0, 2);
    ser::readVec(o["areaSize"], p.areaSize, 3);
    p.fadeOpacity = ser::flag(o, "fadeOpacity", true); p.fadeDelay = ser::clampNum(o, "fadeDelay", 0.f, 0.f, 600.f);
    p.route = ser::flag(o, "route", false); { int k = 0; for (auto& v : o["routePts"].items()) if (k < 8) { ser::readVec(v, p.routePts[k], 3); ++k; } p.routeCount = k; }
    p.tornado = ser::flag(o, "tornado", false); p.tornadoSpeed = ser::clampNum(o, "tornadoSpeed", 1.5f, -20.f, 20.f);
    p.tornadoRadius = ser::clampNum(o, "tornadoRadius", 0.6f, 0.f, 50.f); p.tornadoHeight = ser::clampNum(o, "tornadoHeight", 2.f, -100.f, 100.f);
    const float g0[3] = {0.f, -9.8f, 0.f};   // gravidade padrao do mundo (a da cena nao e conhecida aqui)
    tool::particles::LegacyConversion cv = tool::particles::effectFromLegacy(p, g0);
    ParticleFxComp pf; pf.fx = std::move(cv.fx); pf.playing = cv.playing; pf.maxParticles = cv.maxParticles; pf.file[0] = 0;   // sem arquivo: efeito feito a mao
    w.add<ParticleFxComp>(e, std::move(pf));
    tool::logInfo("Particulas: o objeto '" + j["name"].asString() + "' tinha o sistema antigo (ParticleComp) e foi convertido para ParticleFxComp (taxa " +
                  std::to_string(static_cast<int>(p.rate)) + ", maximo " + std::to_string(cv.maxParticles) + "). Salve a cena para gravar no formato novo.");
  }
  if (j.has("particlesFx")) {   // particulas v2; efeito invalido na cena: aviso e fica o padrao (fumaca)
    ParticleFxComp p; const auto& o = j["particlesFx"];
    ser::copyStr(p.file, sizeof p.file, o["file"].asString()); p.playing = ser::flag(o, "playing", true); p.mode2D = ser::flag(o, "mode2D", false); p.auto2D = ser::flag(o, "auto2D", !o.has("mode2D") || !p.mode2D);   // arquivo antigo com 2D ligado = escolha explicita
    p.useEcs = ser::flag(o, "ecs", false);
    p.maxParticles = std::clamp(static_cast<int>(o["max"].asNumber(4000)), 1, 1000000);
    if (o.has("effect")) {
      if (auto fx = tool::particles::effectFromJson(o["effect"])) p.fx = std::move(*fx);
      else tool::logWarn("Particulas: efeito invalido na cena (formato/modulo/valor desconhecido); usando o padrao.");
    }
    if (ser::flag(o, "shaderGraph", false) && o.has("graph")) { p.useShaderGraph = true; p.graph = shader_graph::fromJson(o["graph"]); }
    p.fluid = ser::flag(o, "fluid", false);
    p.emitLight = ser::flag(o, "emitLight", false);
    if (o.has("lightColor")) ser::readVec(o["lightColor"], p.lightColor, 3);
    p.lightIntensity = ser::clampNum(o, "lightIntensity", 3.5f, 0.f, 50.f);
    p.lightRange = ser::clampNum(o, "lightRange", 8.f, 0.1f, 200.f);
    p.lightNoise = ser::clampNum(o, "lightNoise", 0.35f, 0.f, 1.f);
    p.lightNoiseSpeed = ser::clampNum(o, "lightNoiseSpeed", 7.f, 0.1f, 40.f);
    p.lightJitter = ser::clampNum(o, "lightJitter", 0.12f, 0.f, 2.f);
    p.lightCastShadow = ser::flag(o, "lightCastShadow", false);
    w.add<ParticleFxComp>(e, std::move(p));
  }
  return e;
}

// Todos os objetos -> array JSON; "parent" guarda a posicao do pai nesse array.
inline tool::Json saveAllEntities(tool::Scene& sc) {
  tool::World& w = sc.world(); std::unordered_map<uint32_t, int> idx; int i = 0;
  w.eachEntity([&](tool::Entity e) { if (!w.has<WbTransient>(e)) idx[e.index] = i++; });   // cidade WB nunca e salva (R73)
  tool::Json arr = tool::Json::array();
  w.eachEntity([&](tool::Entity e) {
    if (w.has<WbTransient>(e)) return;
    tool::Json j = saveEntity(sc, e);
    if (auto* p = w.get<Parent>(e)) { auto it = idx.find(p->e.index); if (w.alive(p->e) && it != idx.end()) j.set("parent", it->second); }
    arr.push(j);
  });
  return arr;
}

// Array JSON -> objetos (maximo 100000), depois liga os pais pelo indice (ignora indice invalido ou o proprio objeto).
inline std::vector<tool::Entity> loadAllEntities(tool::Scene& sc, const tool::Json& arr) {
  std::vector<tool::Entity> out; size_t n = 0;
  for (auto& e : arr.items()) { if (++n > 100000) break; out.push_back(e.isObject() ? loadEntity(sc, e) : tool::Entity{}); }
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