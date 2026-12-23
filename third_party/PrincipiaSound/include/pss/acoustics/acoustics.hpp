#pragma once
// Obstaculos e portais. Tudo aqui roda na thread de controle (ou em um job sincronizado com ela) e so fala
// com o mixer por setPosition() e setBands(). A engine implementa IAcousticScene sobre a BVH dela.
#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "pss/core/mixer.hpp"

namespace pss {

using BandGains = std::array<float, 3>; // graves, medios, agudos

struct AcousticMaterial {
    BandGains surfaceDb{6, 10, 15};     // perda por atravessar as faces
    BandGains dbPerMeter{40, 80, 140};  // perda por metro de material
    float thickness = 0.1f;             // usada quando a superficie nao tem verso
};

struct AcousticHit {
    float distance = 0; // a partir de `from`
    Vec3 normal;        // apontando para fora do solido
    AcousticMaterial material;
};

class IAcousticScene {
public:
    virtual ~IAcousticScene() = default;
    // Todos os pontos em que o segmento entra e sai de solidos, em qualquer ordem. Devolve quantos escreveu.
    // A geometria nao pode mudar durante a consulta.
    virtual std::uint32_t raycast(Vec3 from, Vec3 to, std::span<AcousticHit> hits) const = 0;
};

// Ganho por banda que sobra depois de atravessar o que ha entre os dois pontos. Entrada sem saida (ou o
// contrario) conta como parede fina.
BandGains transmission(const IAcousticScene& scene, Vec3 from, Vec3 to);

// Media em energia de `rays` raios ate pontos em volta da fonte (raio `radius`): meia parede da meia oclusao.
BandGains occlusion(const IAcousticScene& scene, Vec3 listener, Vec3 source, float radius, std::uint32_t rays);

// Sala = caixa alinhada aos eixos. Portal = abertura entre duas salas.
struct Room {
    Vec3 min, max;
};
struct Portal {
    std::uint32_t a = 0, b = 0; // indices das salas
    Vec3 center;
    float open = 1.0f;          // 0 = porta fechada, 1 = aberta
};

// RT60 pela formula de Sabine; absorption e o coeficiente medio das superficies (0,01 a 1).
float sabineRt60(const Room& room, float absorption) noexcept;

struct PortalRoute {
    bool found = false;
    float length = 0;    // caminho todo, fonte -> portais -> ouvinte
    Vec3 entry;          // portal por onde o som chega ao ouvinte
    float openness = 1;  // produto das aberturas
    std::uint64_t id = 0; // identifica a sequencia de portais
};

struct RoomMap {
    std::vector<Room> rooms;
    std::vector<Portal> portals;
    int roomAt(Vec3 p) const noexcept; // -1 = fora de todas
    // Caminho mais curto por portais abertos. Sem resultado se estiverem na mesma sala ou fora do mapa.
    PortalRoute route(Vec3 source, Vec3 listener) const;
};

struct AcousticsConfig {
    std::uint32_t raysPerEmitter = 9;
    std::uint32_t emittersPerUpdate = 16; // os raios se dividem entre os quadros
    float smoothSeconds = 0.08f;          // constante de tempo dos ganhos e do caminho
};

// Liga vozes espaciais a cena. Chame update() uma vez por quadro, depois de mover ouvinte e fontes.
class AcousticsSystem {
public:
    explicit AcousticsSystem(const AcousticsConfig& cfg = {}) : cfg_(cfg) {}
    void add(VoiceHandle v, Vec3 position, float radius = 0.3f);
    void move(VoiceHandle v, Vec3 position, Vec3 velocity = {});
    void remove(VoiceHandle v);
    void update(Mixer& mixer, const IAcousticScene& scene, const RoomMap* rooms, const Listener& listener, float seconds);

    struct State {
        Vec3 apparent, velocity; // o que foi enviado ao mixer
        BandGains bands{1, 1, 1};
    };
    bool state(VoiceHandle v, State& out) const noexcept;

private:
    struct Emitter {
        VoiceHandle voice;
        Vec3 position, velocity;
        float radius = 0.3f;
        // alvos do ultimo tracado de raios
        BandGains target{1, 1, 1};
        Vec3 direction{1, 0, 0};
        float distance = 0;
        std::uint64_t route = 0;
        // valores suavizados
        Vec3 smoothDir{1, 0, 0};
        float smoothDistance = 0, rate = 0;
        std::uint64_t smoothRoute = 0;
        bool traced = false, started = false;
        State state;
    };
    void trace(Emitter& e, const IAcousticScene& scene, const RoomMap* rooms, const Listener& listener);
    AcousticsConfig cfg_;
    std::vector<Emitter> emitters_;
    std::size_t next_ = 0;
};

} // namespace pss
