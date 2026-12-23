#include "pss/acoustics/acoustics.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace pss {
namespace {
constexpr std::uint32_t kMaxHits = 64;

Vec3 unit(Vec3 v, Vec3 fallback) noexcept {
    const float l = length(v);
    return l > 1e-5f ? v * (1.0f / l) : fallback;
}
} // namespace

BandGains transmission(const IAcousticScene& scene, Vec3 from, Vec3 to) {
    AcousticHit hits[kMaxHits];
    const std::uint32_t n = std::min(scene.raycast(from, to, hits), kMaxHits);
    std::sort(hits, hits + n, [](const AcousticHit& a, const AcousticHit& b) { return a.distance < b.distance; });
    const Vec3 dir = unit(to - from, {1, 0, 0});
    BandGains db{0, 0, 0};
    auto add = [&db](const AcousticMaterial& m, float thickness) {
        for (std::size_t b = 0; b < 3; ++b) db[b] += std::max(0.0f, m.surfaceDb[b] + m.dbPerMeter[b] * std::max(0.0f, thickness));
    };
    bool used[kMaxHits] = {};
    for (std::uint32_t i = 0; i < n; ++i) {
        if (used[i]) continue;
        const AcousticHit& in = hits[i];
        std::uint32_t j = i + 1;
        if (dot(in.normal, dir) < 0.0f) // entrada: procura a saida correspondente
            while (j < n && (used[j] || dot(hits[j].normal, dir) <= 0.0f)) ++j;
        else j = n;
        if (j < n) {
            used[j] = true;
            add(in.material, hits[j].distance - in.distance);
        } else {
            add(in.material, in.material.thickness);
        }
    }
    return {std::pow(10.0f, -db[0] / 20.0f), std::pow(10.0f, -db[1] / 20.0f), std::pow(10.0f, -db[2] / 20.0f)};
}

BandGains occlusion(const IAcousticScene& scene, Vec3 listener, Vec3 source, float radius, std::uint32_t rays) {
    rays = std::clamp(rays, 1u, 33u);
    const Vec3 dir = unit(source - listener, {1, 0, 0});
    const Vec3 ref = std::fabs(dir.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    const Vec3 u = unit({dir.y * ref.z - dir.z * ref.y, dir.z * ref.x - dir.x * ref.z, dir.x * ref.y - dir.y * ref.x}, {0, 0, 1});
    const Vec3 v{dir.y * u.z - dir.z * u.y, dir.z * u.x - dir.x * u.z, dir.x * u.y - dir.y * u.x};
    BandGains power{0, 0, 0};
    for (std::uint32_t i = 0; i < rays; ++i) { // o primeiro vai ao centro; os outros, a um anel em volta
        Vec3 p = source;
        if (i > 0) {
            const float a = float(i - 1) * 2.0f * std::numbers::pi_v<float> / float(rays - 1);
            p = source + u * (radius * std::cos(a)) + v * (radius * std::sin(a));
        }
        const BandGains g = transmission(scene, listener, p);
        for (std::size_t b = 0; b < 3; ++b) power[b] += g[b] * g[b];
    }
    for (float& p : power) p = std::sqrt(p / float(rays));
    return power;
}

float sabineRt60(const Room& r, float absorption) noexcept {
    const Vec3 s = r.max - r.min;
    const float volume = std::fabs(s.x * s.y * s.z), area = 2.0f * (std::fabs(s.x * s.y) + std::fabs(s.y * s.z) + std::fabs(s.x * s.z));
    if (area <= 0.0f) return 0.1f;
    return std::clamp(0.161f * volume / (area * std::clamp(absorption, 0.01f, 1.0f)), 0.1f, 20.0f);
}

int RoomMap::roomAt(Vec3 p) const noexcept {
    for (std::size_t i = 0; i < rooms.size(); ++i) {
        const Room& r = rooms[i];
        if (p.x >= r.min.x && p.x <= r.max.x && p.y >= r.min.y && p.y <= r.max.y && p.z >= r.min.z && p.z <= r.max.z) return int(i);
    }
    return -1;
}

PortalRoute RoomMap::route(Vec3 source, Vec3 listener) const {
    PortalRoute out;
    const int from = roomAt(source), to = roomAt(listener);
    if (from < 0 || to < 0 || from == to) return out;
    // Dijkstra sobre portais: poucas salas, entao a busca linear basta.
    struct Node {
        float dist = 1e30f;
        int prev = -1, room = -1; // sala em que se entra ao passar
        bool done = false;
    };
    std::vector<Node> nodes(portals.size());
    auto side = [this](std::size_t p, int room) { return int(portals[p].a) == room ? int(portals[p].b) : int(portals[p].a); };
    auto touches = [this](std::size_t p, int room) { return int(portals[p].a) == room || int(portals[p].b) == room; };
    for (std::size_t p = 0; p < portals.size(); ++p)
        if (portals[p].open > 0.0f && touches(p, from)) nodes[p] = {length(portals[p].center - source), -1, side(p, from), false};
    float best = 1e30f;
    int last = -1;
    for (;;) {
        int at = -1;
        for (std::size_t p = 0; p < nodes.size(); ++p)
            if (!nodes[p].done && nodes[p].dist < 1e30f && (at < 0 || nodes[p].dist < nodes[std::size_t(at)].dist)) at = int(p);
        if (at < 0 || nodes[std::size_t(at)].dist >= best) break;
        Node& n = nodes[std::size_t(at)];
        n.done = true;
        if (n.room == to) {
            const float total = n.dist + length(listener - portals[std::size_t(at)].center);
            if (total < best) best = total, last = at;
            continue;
        }
        for (std::size_t p = 0; p < portals.size(); ++p) {
            if (nodes[p].done || portals[p].open <= 0.0f || !touches(p, n.room)) continue;
            const float d = n.dist + length(portals[p].center - portals[std::size_t(at)].center);
            if (d < nodes[p].dist) nodes[p] = {d, at, side(p, n.room), false};
        }
    }
    if (last < 0) return out;
    out.found = true;
    out.length = best;
    out.entry = portals[std::size_t(last)].center;
    out.id = 1469598103934665603ull;
    for (int p = last; p >= 0; p = nodes[std::size_t(p)].prev) {
        out.openness *= std::clamp(portals[std::size_t(p)].open, 0.0f, 1.0f);
        out.id = (out.id ^ std::uint64_t(p + 1)) * 1099511628211ull;
    }
    return out;
}

void AcousticsSystem::add(VoiceHandle v, Vec3 position, float radius) {
    remove(v);
    Emitter e;
    e.voice = v;
    e.position = position;
    e.radius = std::max(0.0f, radius);
    emitters_.push_back(e);
}

void AcousticsSystem::move(VoiceHandle v, Vec3 position, Vec3 velocity) {
    for (Emitter& e : emitters_)
        if (e.voice == v) e.position = position, e.velocity = velocity;
}

void AcousticsSystem::remove(VoiceHandle v) {
    std::erase_if(emitters_, [v](const Emitter& e) { return e.voice == v; });
}

bool AcousticsSystem::state(VoiceHandle v, State& out) const noexcept {
    for (const Emitter& e : emitters_)
        if (e.voice == v) {
            out = e.state;
            return true;
        }
    return false;
}

void AcousticsSystem::trace(Emitter& e, const IAcousticScene& scene, const RoomMap* rooms, const Listener& listener) {
    const Vec3 direct = e.position - listener.position;
    const float d = length(direct);
    BandGains through = occlusion(scene, listener.position, e.position, e.radius, cfg_.raysPerEmitter);
    Vec3 dir = unit(direct, {1, 0, 0});
    float dist = d;
    std::uint64_t id = 0;
    if (rooms) {
        const PortalRoute r = rooms->route(e.position, listener.position);
        if (r.found) {
            // Pesa cada caminho pela energia que chega; os medios representam o todo.
            const float portal = std::sqrt(r.openness);
            const float pe = portal * portal / std::max(r.length * r.length, 1.0f);
            const float de = through[1] * through[1] / std::max(d * d, 1.0f);
            const float w = pe / std::max(pe + de, 1e-20f);
            dir = unit(unit(r.entry - listener.position, dir) * w + dir * (1.0f - w), dir);
            dist = r.length * w + d * (1.0f - w);
            // Porta entreaberta tira mais agudo que grave.
            const BandGains door{std::pow(portal, 0.5f), portal, std::pow(portal, 1.5f)};
            for (std::size_t b = 0; b < 3; ++b) through[b] = std::min(1.0f, std::sqrt(through[b] * through[b] + door[b] * door[b]));
            if (w > 0.5f) id = r.id;
        }
    }
    e.target = through;
    e.direction = dir;
    e.distance = dist;
    e.route = id;
    e.traced = true;
}

void AcousticsSystem::update(Mixer& mixer, const IAcousticScene& scene, const RoomMap* rooms, const Listener& listener, float dt) {
    std::erase_if(emitters_, [&mixer](const Emitter& e) { return !mixer.isAlive(e.voice); });
    if (emitters_.empty()) return;
    const std::size_t count = std::min<std::size_t>(std::max(cfg_.emittersPerUpdate, 1u), emitters_.size());
    for (std::size_t i = 0; i < count; ++i) trace(emitters_[next_++ % emitters_.size()], scene, rooms, listener);

    dt = std::clamp(dt, 1e-4f, 1.0f);
    const float k = 1.0f - std::exp(-dt / std::max(cfg_.smoothSeconds, 1e-3f));
    for (Emitter& e : emitters_) {
        if (!e.traced) continue;
        float rate = 0;
        if (!e.started) {
            e.started = true;
            e.state.bands = e.target;
            e.smoothDir = e.direction;
            e.smoothDistance = e.distance;
        } else {
            for (std::size_t b = 0; b < 3; ++b) e.state.bands[b] += (e.target[b] - e.state.bands[b]) * k;
            e.smoothDir = unit(e.smoothDir + (e.direction - e.smoothDir) * k, e.direction);
            const float before = e.smoothDistance;
            if (e.route != e.smoothRoute) e.smoothDistance = e.distance; // outro caminho: o salto nao e movimento
            else e.smoothDistance += (e.distance - e.smoothDistance) * k;
            rate = e.route != e.smoothRoute ? e.rate : (e.smoothDistance - before) / dt;
        }
        e.smoothRoute = e.route;
        e.rate += (rate - e.rate) * k;
        // Doppler pela variacao do caminho: a velocidade radial enviada reproduz d(comprimento)/dt.
        e.state.apparent = listener.position + e.smoothDir * e.smoothDistance;
        e.state.velocity = e.smoothDir * (e.rate + dot(listener.velocity, e.smoothDir));
        mixer.setPosition(e.voice, e.state.apparent, e.state.velocity);
        mixer.setBands(e.voice, std::clamp(e.state.bands[0], 0.0f, 1.0f), std::clamp(e.state.bands[1], 0.0f, 1.0f),
                       std::clamp(e.state.bands[2], 0.0f, 1.0f));
    }
}

} // namespace pss
