// Transmissao por raios, portais e o que o sistema manda para o mixer.
#include "alloc_guard.hpp"

#include "box_scene.hpp"
#include "check.hpp"

using namespace pss;

namespace {

std::vector<float> render(Mixer& m, std::size_t frames) {
    std::vector<float> buf(2 * frames), left(frames);
    const AllocGuard g;
    m.render(buf.data(), std::uint32_t(frames));
    CHECK(g.ops() == 0);
    g_guard = false;
    for (std::size_t i = 0; i < frames; ++i) left[i] = buf[2 * i];
    return left;
}

void walls() {
    BoxScene s;
    CHECK(transmission(s, {0, 0, 0}, {10, 0, 0}) == (BandGains{1, 1, 1}));
    s.boxes.push_back({{4, -5, -5}, {4.2f, 5, 5}, {}});
    const BandGains thin = transmission(s, {0, 0, 0}, {10, 0, 0});
    CHECK(thin[0] > thin[1] && thin[1] > thin[2] && thin[0] < 1); // agudo perde mais
    CHECK_NEAR(20 * std::log10(thin[0]), -(6 + 40 * 0.2), 0.05);
    CHECK_NEAR(20 * std::log10(transmission(s, {10, 0, 0}, {0, 0, 0})[0]), -(6 + 40 * 0.2), 0.05); // nos dois sentidos
    s.boxes[0].max.x = 5.0f;
    CHECK(transmission(s, {0, 0, 0}, {10, 0, 0})[0] < thin[0]); // mais espessa
    s.boxes[0].max.x = 4.0f; // superficie sem verso: espessura do material
    CHECK_NEAR(20 * std::log10(transmission(s, {0, 0, 0}, {10, 0, 0})[0]), -(6 + 40 * 0.1), 0.05);
    CHECK_NEAR(20 * std::log10(transmission(s, {0, 0, 0}, {4.1f, 0, 0})[0]), -(6 + 40 * 0.1), 0.05);

    // Parede que cobre a fonte aos poucos: a oclusao muda aos poucos.
    float last = 1.01f;
    int levels = 0;
    for (float edge = -1.0f; edge <= 1.0f; edge += 0.1f) {
        s.boxes[0] = {{4, -5, -5}, {4.2f, 5, edge}, {}};
        const float g = occlusion(s, {0, 0, 0}, {5, 0, 0}, 0.5f, 17)[1];
        CHECK_LE(g, last + 1e-5f);
        if (last - g > 0.02f) ++levels;
        last = g;
    }
    CHECK_GE(levels, 4);
}

// Duas salas lado a lado, separadas por uma parede em x = 0 com duas portas.
struct House {
    BoxScene scene;
    RoomMap map;
    House() {
        AcousticMaterial brick;
        brick.dbPerMeter = {200, 250, 300};
        brick.surfaceDb = {30, 35, 40};
        scene.boxes.push_back({{-0.1f, -3, -10}, {0.1f, 3, 10}, brick});
        map.rooms = {{{-10, -3, -10}, {0, 3, 10}}, {{0, -3, -10}, {10, 3, 10}}};
        map.portals = {{0, 1, {0, 0, -4}, 1.0f}, {0, 1, {0, 0, 7}, 1.0f}};
    }
};

void portals() {
    House h;
    CHECK(h.map.roomAt({-5, 0, 0}) == 0 && h.map.roomAt({5, 0, 0}) == 1 && h.map.roomAt({20, 0, 0}) == -1);
    const PortalRoute r = h.map.route({5, 0, 0}, {-5, 0, 0});
    CHECK(r.found && r.entry.z == -4);
    CHECK_NEAR(r.length, 2 * std::sqrt(41.0), 1e-3);
    CHECK(!h.map.route({5, 0, 0}, {4, 0, 0}).found);
    CHECK_NEAR(sabineRt60({{0, 0, 0}, {5, 3, 4}}, 0.2f), 0.161 * 60 / (94 * 0.2), 1e-3);

    Mixer m;
    const auto tone = t::sine(440, 48000, 48000);
    std::shared_ptr<const Sound> sound;
    Sound::create(48000, 1, tone, sound);
    Listener ear;
    ear.position = {-5, 0, 0};
    ear.forward = {1, 0, 0}; // de frente para a parede; a porta do fundo (-z) fica a esquerda, o canal medido
    ear.right = {0, 0, 1};
    m.setListener(ear);
    PlayParams p;
    p.spatial = true;
    p.loop = true;
    p.space.position = {5, 0, 0};
    const VoiceHandle v = m.play(sound, p);
    AcousticsSystem sys;
    sys.add(v, {5, 0, 0});

    std::vector<float> all;
    float fastest = 0;
    AcousticsSystem::State st;
    auto frame = [&] {
        sys.update(m, h.scene, &h.map, ear, 0.01f);
        const auto block = render(m, 480);
        all.insert(all.end(), block.begin(), block.end());
        CHECK(sys.state(v, st));
        fastest = std::max(fastest, length(st.velocity));
    };
    for (int i = 0; i < 50; ++i) frame();
    Vec3 to = st.apparent - ear.position;
    const Vec3 door = h.map.portals[0].center - ear.position;
    CHECK_GE(dot(to, door) / (length(to) * length(door)), 0.999); // o som chega pela porta
    CHECK_NEAR(length(to), r.length, 0.1);
    h.map.portals[0].open = 0; // passa a vir pela outra porta, com caminho bem mais longo
    for (int i = 0; i < 100; ++i) frame();
    to = st.apparent - ear.position;
    const Vec3 other = h.map.portals[1].center - ear.position;
    CHECK_GE(dot(to, other) / (length(to) * length(other)), 0.999);
    std::printf("troca de portal: velocidade radial maxima %.3f m/s\n", fastest);
    CHECK_LE(fastest, 0.5); // o salto de caminho nao vira Doppler
    CHECK_NEAR(t::crossingHz(all.data() + 4800, all.size() - 4800, 48000), 440.0, 440.0 * 0.002);

    // Porta abrindo devagar: ganho em rampa, sem degrau.
    h.map.portals[1].open = 0;
    for (int i = 0; i < 100; ++i) frame();
    all.clear();
    for (int i = 0; i < 100; ++i) {
        h.map.portals[0].open = float(i) / 99.0f;
        frame();
    }
    double peak = 0, step = 0;
    for (std::size_t i = 1; i < all.size(); ++i) {
        peak = std::max(peak, double(std::fabs(all[i])));
        step = std::max(step, std::fabs(double(all[i]) - all[i - 1]));
    }
    CHECK_GE(peak, 0.01);
    CHECK_LE(step, peak * 2 * std::numbers::pi * 440 / 48000 * 1.2); // o maior salto e o do proprio seno

    CHECK(!m.setBands(v, 2, 0, 0));
    m.stop(v, 0);
    render(m, 480);
    m.update();
    sys.update(m, h.scene, &h.map, ear, 0.01f);
    CHECK(!sys.state(v, st)); // voz que acabou sai do sistema
}

// Sem obstaculo nenhum, as tres bandas em 1 nao mudam o som; um corte brusco de banda sobe em rampa.
void bandFilter() {
    const auto tone = t::sine(5000, 48000, 9600);
    std::shared_ptr<const Sound> sound;
    Sound::create(48000, 1, tone, sound);
    Mixer m;
    PlayParams p;
    p.pan = -1;
    const VoiceHandle v = m.play(sound, p);
    const auto a = render(m, 2048);
    for (std::size_t i = 128; i < a.size(); ++i) CHECK_NEAR(a[i], tone[i - 128], 1e-6);
    m.setBands(v, 1, 1, 0);
    const auto b = render(m, 7000);
    double step = 0;
    float prev = a.back();
    for (float x : b) step = std::max(step, std::fabs(double(x) - prev)), prev = x;
    CHECK_LE(step, 0.5 * 2 * std::sin(std::numbers::pi * 5000 / 48000) * 1.05);
    double tail = 0;
    for (std::size_t i = 5000; i < 6500; ++i) tail = std::max(tail, double(std::fabs(b[i])));
    CHECK_LE(tail, 0.4); // divisor de um polo: 5 kHz ainda vaza pelos medios, mas cai
}

} // namespace

int main() {
    walls();
    portals();
    bandFilter();
    return t::report("acoustics");
}
