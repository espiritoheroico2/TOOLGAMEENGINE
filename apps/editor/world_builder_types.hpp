#pragma once
// World Builder (wb.*): tipos, presets, PCG32 e validacao. So std, sem estado global,
// para o mesmo codigo rodar no editor e no ctest sem GPU (plano 80, T1).
#include "scene_limits.hpp"

#include <charconv>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "tool/ai/components.hpp"   // F2 (caminhos de pedestre)
#include "tool/ai/lane_graph.hpp"   // SegmentIn: cubicas cruas do Plan para o LaneGraph (doc 81)
#include "tool/ai/rng.hpp"          // Pcg32 unico entre gerador e IA

namespace editor::wb {

inline constexpr const char* kSchemaVersion = "1.0";

// Faixas aceitas (R98): tudo fora disso e recusado antes de tocar na cena.
inline constexpr int kBlocksMin = 1, kBlocksMax = 32;
inline constexpr float kJitterMax = 0.15f;
inline constexpr int kNpcsMax = 20000, kCarsMax = 5000, kFlyersMax = 2000;

struct V3 { float x = 0, y = 0, z = 0; };

enum class Preset : uint8_t { Small, Medium, Stress, Custom };

// Parametros da spec (secoes 2.2 e 3). Agentes so sao validados e guardados neste lote.
struct Config {
    uint32_t seed = 42;
    Preset preset = Preset::Small;
    int blocksX = 4, blocksZ = 4;
    int npcs = 250, cars = 60, flyers = 25;
    float jitter = 0.0f;       // fracao do passo da grade, [0, 0.15]
    bool force = false;        // libera acima do soft cap (R99)

    float laneW = 4.0f, sidewalkW = 2.5f;
    float planeSize = 60.0f;   // Q1: lado util do quarteirao (padrao assumido)
    float setback = 1.5f;
    float baseMin = 6.0f, baseMax = 18.0f;
    float heightMin = 8.0f, heightMax = 55.0f;
    float gapBld = 1.0f, gapProp = 0.5f;
    float padMinSide = 6.0f, padMinH = 12.0f;
    float propStep = 24.0f;
    float chordTol = 0.05f;
    float rminFactor = 1.25f;  // Rmin = rminFactor * roadW (R13)
    int lutMin = 32, lutMax = 1024;
    int batchMax = 256;        // filhos diretos por grupo (R21)
    uint32_t softCap = 25000;
    uint32_t hardCap = static_cast<uint32_t>(kMaxSceneObjects); // Q2: o mesmo limite da cena

    // Derivados: evita campo redundante que possa divergir.
    float roadW() const { return 2.0f * laneW; }
    float corridorW() const { return roadW() + 2.0f * sidewalkW; }
    float trim() const { return roadW() * 0.5f; }
    float rMin() const { return rminFactor * roadW(); }
};

// Tipo de quarteirao, sorteado 1x por bloco com o Pcg32 do proprio bloco (mesmo seed = mesmos tipos).
// Pesos em %: predios dominam para a cidade continuar parecendo cidade e para manter pads de telhado (R09);
// so predios geram pads. Soma obrigatoriamente 100 (pickBlockKind usa r % 100).
enum class BlockKind : uint8_t { Predios, Casas, Verde, Estacionamento };
inline constexpr int kWeightPredios = 60, kWeightCasas = 20, kWeightVerde = 10, kWeightEstac = 10;
static_assert(kWeightPredios + kWeightCasas + kWeightVerde + kWeightEstac == 100, "pesos de bloco devem somar 100");
// Casas: altura e base fixas e baixas (abaixo de padMinH padrao 12, sem pad).
inline constexpr float kHouseHMin = 4.0f, kHouseHMax = 7.0f, kHouseBaseMin = 6.0f, kHouseBaseMax = 9.0f;

inline BlockKind pickBlockKind(uint32_t r) {
    const int v = int(r % 100u);
    if (v < kWeightPredios) return BlockKind::Predios;
    if (v < kWeightPredios + kWeightCasas) return BlockKind::Casas;
    if (v < kWeightPredios + kWeightCasas + kWeightVerde) return BlockKind::Verde;
    return BlockKind::Estacionamento;
}

// Contagens de estradas reais (grade BX*(BZ+1)+(BX+1)*BZ), nao as da tabela da spec.
inline Config presetConfig(Preset p) {
    Config c;
    c.preset = p;
    switch (p) {
    case Preset::Medium: c.blocksX = c.blocksZ = 8;  c.npcs = 1200; c.cars = 300; c.flyers = 100; break;  // 144 ruas
    case Preset::Stress: c.blocksX = c.blocksZ = 12; c.npcs = 4000; c.cars = 900; c.flyers = 300; break;  // 312 ruas
    default:             c.blocksX = c.blocksZ = 4;  c.npcs = 250;  c.cars = 60;  c.flyers = 25;  break;  // 40 ruas
    }
    return c;
}

inline const char* presetName(Preset p) {
    switch (p) {
    case Preset::Small:  return "small";
    case Preset::Medium: return "medium";
    case Preset::Stress: return "stress";
    default:             return "custom";
    }
}

// "custom" nao e aceito: so existe como resultado de blocks= explicito.
inline bool parsePreset(std::string_view s, Preset& out) {
    if (s == "small")  { out = Preset::Small;  return true; }
    if (s == "medium") { out = Preset::Medium; return true; }
    if (s == "stress") { out = Preset::Stress; return true; }
    return false;
}

// from_chars nao lanca e rejeita lixo; exigimos consumir a string inteira.
inline bool parseIntFull(std::string_view s, int& v) {
    if (s.empty()) return false;
    int t = 0;
    auto r = std::from_chars(s.data(), s.data() + s.size(), t);
    if (r.ec != std::errc() || r.ptr != s.data() + s.size()) return false;
    v = t;
    return true;
}

// Formato "AxB" (ou "AXB"), A e B em [1, 32].
inline bool parseBlocks(std::string_view s, int& x, int& z) {
    size_t p = s.find_first_of("xX");
    if (p == std::string_view::npos) return false;
    int a = 0, b = 0;
    if (!parseIntFull(s.substr(0, p), a) || !parseIntFull(s.substr(p + 1), b)) return false;
    if (a < kBlocksMin || a > kBlocksMax || b < kBlocksMin || b > kBlocksMax) return false;
    x = a;
    z = b;
    return true;
}

enum class Err : uint8_t {
    Ok, Blocks, Jitter, Npcs, Cars, Flyers, Geometry, Caps, BadPreset
};

inline const char* errName(Err e) {
    switch (e) {
    case Err::Ok:        return "";
    case Err::Blocks:    return "blocks fora de 1..32";
    case Err::Jitter:    return "jitter fora de 0..0.15";
    case Err::Npcs:      return "npcs fora de 0..20000";
    case Err::Cars:      return "cars fora de 0..5000";
    case Err::Flyers:    return "flyers fora de 0..2000";
    case Err::Geometry:  return "geometria invalida (valor nao finito ou fora de faixa)";
    case Err::Caps:      return "caps invalidos (hardCap < softCap)";
    case Err::BadPreset: return "preset invalido";
    }
    return "erro desconhecido";
}

// Nunca lanca. Compara com `!(x >= a && x <= b)` para NaN cair como invalido.
inline Err validateCode(const Config& c) {
    auto in = [](float v, float a, float b) { return v >= a && v <= b; };
    if (c.preset > Preset::Custom) return Err::BadPreset;
    if (c.blocksX < kBlocksMin || c.blocksX > kBlocksMax ||
        c.blocksZ < kBlocksMin || c.blocksZ > kBlocksMax) return Err::Blocks;
    if (!in(c.jitter, 0.0f, kJitterMax)) return Err::Jitter;
    if (c.npcs < 0 || c.npcs > kNpcsMax) return Err::Npcs;
    if (c.cars < 0 || c.cars > kCarsMax) return Err::Cars;
    if (c.flyers < 0 || c.flyers > kFlyersMax) return Err::Flyers;
    // planeSize >= 10 (4.1); BSP exige baseMin <= baseMax e minLot*2 <= maxLot (4.2).
    if (!in(c.laneW, 0.5f, 20.0f) || !in(c.sidewalkW, 0.0f, 20.0f) ||
        !in(c.planeSize, 10.0f, 1000.0f) || !in(c.setback, 0.0f, 20.0f) ||
        !in(c.baseMin, 1.0f, 100.0f) || !in(c.baseMax, c.baseMin, 100.0f) ||
        !in(c.heightMin, 0.1f, 1000.0f) || !in(c.heightMax, c.heightMin, 1000.0f) ||
        !in(c.gapBld, 0.0f, 10.0f) || !in(c.gapProp, 0.0f, 10.0f) ||
        !in(c.padMinSide, 0.1f, 100.0f) || !in(c.padMinH, 0.0f, 1000.0f) ||
        !in(c.propStep, 1.0f, 1000.0f) || !in(c.chordTol, 1e-4f, 1.0f) ||
        !in(c.rminFactor, 0.1f, 10.0f)) return Err::Geometry;
    if (c.lutMin < 2 || c.lutMax < c.lutMin || c.lutMax > 65536 ||
        c.batchMax < 1 || c.batchMax > 4096) return Err::Geometry;
    if (c.hardCap < c.softCap) return Err::Caps;
    return Err::Ok;
}

// Vazio = ok; senao mensagem curta. Contrato do plano.
inline std::string validate(const Config& c) { return errName(validateCode(c)); }

// PCG32 oficial (O'Neill). Inteiro puro: igual em qualquer compilador (R01).
// Mesmo algoritmo e mesma classe do nucleo de IA (tool::ai::Pcg32): um so sorteador para gerador e agentes.
using Pcg32 = tool::ai::Pcg32;

enum class NodeKind : uint8_t { Group, Ground, Plane, Building, Prop, Road, Intersection, Car, Npc };

struct PlanNode {
    char name[40] = {};        // mesmo tamanho de Name do editor
    int32_t parent = -1;       // indice em Plan.nodes, sempre menor que o do filho (R23)
    NodeKind kind = NodeKind::Group;
    V3 pos{}, scale{1, 1, 1};
    float color[3] = {1, 1, 1};
    int32_t mesh = -1;         // indice em Plan.meshes (Road/Intersection)
};

// Vertices em espaco de mundo (costura exata, plano 3.3). pos/normal xyz, uv 2 por vertice.
struct WbMesh {
    std::vector<float> pos, normal, uv;
    std::vector<uint32_t> idx;
};

struct RooftopPad { V3 center; float sizeX = 0, sizeZ = 0; };

struct PlanCounts {
    uint32_t groups = 0, planes = 0, buildings = 0, props = 0,
             roads = 0, intersections = 0, total = 0, cars = 0, npcs = 0;
};

// Agente do estagio 5. Carro: lane = pista de rua (2*segmento = A->B, 2*segmento+1 = B->A), s = metros desde o inicio da pista.
// Pedestre: lane = indice (0..3) do proximo waypoint do anel, s nao usado, pathId = deslocamento em Plan.paths.
enum class AgentKind : uint8_t { Car, Npc };
struct PlanAgent {
    int32_t node = -1;         // indice em Plan.nodes
    AgentKind kind = AgentKind::Car;
    uint32_t lane = 0;
    float s = 0, patience = 0;
    uint32_t pathId = 0;
};

struct Plan {
    std::vector<PlanNode> nodes;
    std::vector<WbMesh> meshes;
    std::vector<RooftopPad> pads;
    std::vector<tool::ai::SegmentIn> segments;   // cubicas das ruas, na ordem das malhas; fora do hash (planHash nao muda)
    std::vector<tool::ai::F2> paths;             // aneis de calcada dos pedestres, 4 pontos por quarteirao (fora do hash)
    std::vector<PlanAgent> agents;
    PlanCounts counts{};
    uint64_t hash = 0;
    std::string error;         // vazio = ok
};

} // namespace editor::wb
