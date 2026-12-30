#pragma once
// World Builder (wb.*): adaptador Plan -> entidades do editor e comandos de console (plano 80, T6; secao 4.7).
// Incluido por console_commands.hpp, depois da definicao de Editor. Sintaxe: chave=valor (posicionais tambem valem,
// na ordem declarada). Nenhuma validacao falha depois do wb.clear: tudo que pode dar errado roda antes (R98).
#include <chrono>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "console_cmd.hpp"
#include "world_builder_gen.hpp"

namespace editor::wbcmd {

using console_cmd::Arg;
using console_cmd::Command;
using console_cmd::Parsed;
using console_cmd::Perm;
using console_cmd::Result;

inline constexpr int kShape = 11;   // MeshRenderer.shape da malha WB (Editor::meshOf, case 11)

// Mesma ordem nome=valor primeiro, posicionais depois, do console_detail::arg.
inline const std::string* argOf(const Parsed& p, const std::vector<Arg>& order, const char* target) {
  std::size_t posIdx = 0;
  for (const Arg& a : order) {
    const auto it = p.named.find(a.name);
    const std::string* val = nullptr;
    if (it != p.named.end()) val = &it->second;
    else if (posIdx < p.pos.size()) val = &p.pos[posIdx++];
    if (a.name == target) return val;
  }
  return nullptr;
}

inline bool parseSeed(std::string_view s, std::uint32_t& out) {
  unsigned long long v = 0;
  if (s.empty()) return false;
  auto r = std::from_chars(s.data(), s.data() + s.size(), v);   // sem sinal: "-1" e recusado
  if (r.ec != std::errc() || r.ptr != s.data() + s.size() || v > 0xFFFFFFFFull) return false;
  out = std::uint32_t(v);
  return true;
}

inline bool parseFloatStrict(const std::string& s, float& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end == s.c_str() || *end != '\0' || !std::isfinite(v)) return false;
  out = float(v);
  return true;
}

inline std::string hex64(std::uint64_t h) {
  char b[24];
  std::snprintf(b, sizeof b, "0x%016llx", static_cast<unsigned long long>(h));
  return b;
}

// Conta entidades WbTransient. Varre tudo: e comando de console, nao de quadro.
inline std::size_t countWb(Editor& ed) {
  std::size_t n = 0;
  const tool::World& w = std::as_const(ed.scene.world());
  w.eachAlive([&](tool::Entity e) { if (w.has<WbTransient>(e)) ++n; });
  return n;
}

// Troca de cena / carregar cena destroi a cidade (clearScene sem keepTransient) mas nao avisa o Editor:
// a raiz morta denuncia isso e as malhas orfas sao soltas aqui (plano 3.3), sem tocar em openScene/newScene.
inline void syncStale(Editor& ed) {
  if (!ed.wbMeshes.empty() && !ed.scene.world().alive(ed.wbRoot)) { ed.wbMeshes.clear(); ed.wbRoot = {}; }
}

// wb.clear (R52): solta objetos do usuario presos num grupo WB (mantendo o mundo), apaga a cidade, zera malhas.
inline std::size_t clearCity(Editor& ed) {
  syncStale(ed);
  ed.wbAi.reset();   // antes de destruir as entidades: nenhum Entity morto sobra no AiWorld nem no snapshot
  tool::World& w = ed.scene.world();
  std::vector<tool::Entity> orphans, city;
  std::as_const(w).eachAlive([&](tool::Entity e) {   // inclui os dormentes
    if (w.has<WbTransient>(e)) { city.push_back(e); return; }
    if (const Parent* p = std::as_const(w).get<Parent>(e)) if (w.has<WbTransient>(p->e)) orphans.push_back(e);
  });
  for (tool::Entity e : orphans) ed.bakeWorld(e);   // nada do usuario e destruido (plano 3.2)
  if (w.alive(ed.wbRoot)) ed.destroy(ed.wbRoot);   // raiz primeiro: leva a subarvore toda de uma vez, sem varrer por filho (O(N^2))
  for (tool::Entity e : city) if (w.alive(e)) ed.destroy(e);   // sobras fora da raiz
  const std::size_t removed = city.size();
  ed.wbMeshes.clear();   // so depois das entidades: elas apontam para estas malhas
  ed.wbRoot = {};
  ed.requestViews();
  return removed;
}

// wb.lock_statics: (des)trava Locked nas entidades WB com malha; separado do comando para o selftest chamar direto.
inline std::size_t lockStatics(Editor& ed, bool on) {
  tool::World& w = ed.scene.world();
  std::vector<tool::Entity> hit;
  std::as_const(w).eachAlive([&](tool::Entity e) { if (w.has<WbTransient>(e) && w.has<MeshRenderer>(e)) hit.push_back(e); });
  for (tool::Entity e : hit) { if (on) { if (!w.has<Locked>(e)) w.add<Locked>(e); } else w.remove<Locked>(e); }
  ed.requestViews();
  return hit.size();
}

// WbMesh -> tool::Mesh, validando tamanhos e indices (nunca confiar no gerador para nao travar o renderer).
inline bool toMesh(const wb::WbMesh& m, tool::Mesh& out) {
  const std::size_t nv = m.pos.size() / 3;
  if (nv == 0 || m.pos.size() % 3 || m.normal.size() != m.pos.size() || m.uv.size() != nv * 2 ||
      m.idx.empty() || m.idx.size() % 3) return false;
  for (std::uint32_t i : m.idx) if (i >= nv) return false;
  out.pos.resize(nv);
  out.normal.resize(nv);
  for (std::size_t i = 0; i < nv; ++i) {
    out.pos[i] = {m.pos[i * 3], m.pos[i * 3 + 1], m.pos[i * 3 + 2]};
    out.normal[i] = {m.normal[i * 3], m.normal[i * 3 + 1], m.normal[i * 3 + 2]};
  }
  out.uv.assign(m.uv.begin(), m.uv.end());
  out.idx.assign(m.idx.begin(), m.idx.end());
  return true;
}

inline double msSince(std::chrono::steady_clock::time_point t0) {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

// Estagio 5 no editor: componentes de IA de cada agente do Plan, LaneGraph e AiWorld. Nada aqui falha (o grafo ja foi
// validado antes do clear). Carro = AgentPose + LaneFollower + IdmParams + TrafficToken; pedestre = AgentPose + AgentSteer +
// AgentPath + PatrolRoute (anel de calcada em loop). Pose inicial = a do Plan; o Transform vem do mesmo TransformSync do Play.
inline void spawnAgents(Editor& ed, const wb::Plan& plan, const wb::Config& cfg, const std::vector<tool::Entity>& ents, tool::ai::LaneGraph&& graph) {
  namespace ai = tool::ai;
  if (plan.agents.empty()) return;
  tool::World& w = ed.scene.world();
  wb::AiRuntime& rt = ed.wbAi;
  rt.ai.graph = std::move(graph);
  rt.ai.clock.seed = cfg.seed;
  if (!plan.paths.empty()) rt.ai.paths.add(plan.paths.data(), static_cast<std::uint32_t>(plan.paths.size()));   // pathId do Plan = deslocamento (pool vazio: comeca em 0)
  double x0 = 1e30, z0 = 1e30, x1 = -1e30, z1 = -1e30;   // caixa da cidade = pontas das cubicas
  for (const ai::SegmentIn& s : plan.segments)
    for (const int k : {0, 3}) { x0 = std::fmin(x0, s.p[k][0]); x1 = std::fmax(x1, s.p[k][0]); z0 = std::fmin(z0, s.p[k][1]); z1 = std::fmax(z1, s.p[k][1]); }
  const double pad = double(cfg.corridorW()) + 25.0;
  rt.bind(float(x0 - pad), float(z0 - pad), float(x1 + pad), float(z1 + pad), plan.counts.cars, plan.counts.npcs);
  const std::size_t nAg = plan.agents.size(), nCar = plan.counts.cars;
  w.reserveAdditional<ai::AgentPose>(nAg);
  w.reserveAdditional<ai::LaneFollower>(nCar); w.reserveAdditional<ai::IdmParams>(nCar); w.reserveAdditional<ai::TrafficToken>(nCar);
  w.reserveAdditional<ai::AgentSteer>(nAg - nCar); w.reserveAdditional<ai::AgentPath>(nAg - nCar); w.reserveAdditional<ai::PatrolRoute>(nAg - nCar);
  for (const wb::PlanAgent& a : plan.agents) {
    const tool::Entity e = ents[std::size_t(a.node)];
    ai::AgentPose po;
    if (a.kind == wb::AgentKind::Car) {
      ai::LaneFollower lf;
      lf.lane = a.lane;
      lf.s = a.s;
      ai::TrafficToken tk;
      tk.patience = a.patience;
      ai::pickExit(rt.ai.graph, rt.ai.occ, a.lane, cfg.seed, e.index, 0, lf, tk);   // pista de saida da primeira intersecao
      rt.ai.graph.poseAt(a.lane, a.s, po.x, po.z, po.yaw);
      po.y = wb::kRoadY;
      w.add<ai::LaneFollower>(e, lf);
      w.add<ai::IdmParams>(e, ai::IdmParams{});
      w.add<ai::TrafficToken>(e, tk);
    } else {
      const wb::PlanNode& n = plan.nodes[std::size_t(a.node)];
      po.x = n.pos.x;
      po.z = n.pos.z;
      ai::AgentPath ap;
      ap.pathId = a.pathId;
      ap.wp = static_cast<std::uint16_t>(a.lane);
      ap.count = 4;
      w.add<ai::AgentSteer>(e, ai::AgentSteer{});
      w.add<ai::AgentPath>(e, ap);
      w.add<ai::PatrolRoute>(e, ai::PatrolRoute{});   // mode 0 = loop
    }
    w.add<ai::AgentPose>(e, po);
  }
  wb::syncTransforms(w);
}

// Build completo. Tudo que falha (parse, validacao, geracao, caps, conversao de malha) acontece antes do clear.
inline Result build(Editor& ed, const wb::Config& cfg) {
  using console_cmd::fail;
  using console_cmd::okText;
  if (ed.playing) return fail("error", "wb.build: pare o Play antes");
  const std::string verr = wb::validate(cfg);
  if (!verr.empty()) return fail("bad_arg", "wb.build: " + verr);

  const auto t0 = std::chrono::steady_clock::now();
  wb::Plan plan = wb::generate(cfg);
  const double genMs = msSince(t0);
  if (!plan.error.empty()) { ed.wbLastError = plan.error; return fail("error", "wb.build: " + plan.error); }

  const std::size_t total = plan.nodes.size();   // caps pelo tamanho exato do plano (R99)
  if (total > cfg.hardCap) return fail("bad_arg", "wb.build: " + std::to_string(total) + " objetos acima do Hard Cap " + std::to_string(cfg.hardCap));
  if (total > cfg.softCap && !cfg.force) return fail("bad_arg", "wb.build: " + std::to_string(total) + " objetos acima do Soft Cap " + std::to_string(cfg.softCap) + "; use force=1");

  std::vector<tool::Mesh> meshes(plan.meshes.size());
  for (std::size_t i = 0; i < meshes.size(); ++i)
    if (!toMesh(plan.meshes[i], meshes[i])) { ed.wbLastError = "malha invalida"; return fail("error", "wb.build: malha " + std::to_string(i) + " invalida"); }
  for (const wb::PlanNode& n : plan.nodes)
    if (n.mesh >= 0 && std::size_t(n.mesh) >= meshes.size()) return fail("error", "wb.build: indice de malha fora do plano");

  tool::ai::LaneGraph graph;   // montado antes do clear: se falhar (nao deveria, o gerador ja montou o mesmo), a cena fica intacta (R98)
  if (cfg.cars > 0 && !wb::buildLaneGraph(plan, cfg, graph)) return fail("error", "wb.build: grafo de pistas invalido");

  // ---- ponto sem volta: daqui em diante nada deve falhar
  clearCity(ed);
  const auto t1 = std::chrono::steady_clock::now();
  tool::World& w = ed.scene.world();
  w.reserve(w.liveCount() + total);
  w.reserveAdditional<Name>(total);
  w.reserveAdditional<Transform>(total);
  w.reserveAdditional<RenderLayerComp>(total);
  w.reserveAdditional<Parent>(total);
  w.reserveAdditional<MeshRenderer>(total);
  w.reserveAdditional<WbTransient>(total);

  const std::size_t base = ed.wbMeshes.size();   // 0 depois do clear; mantido por clareza do indice
  for (tool::Mesh& m : meshes) {
    m.revision = ++ed.wbMeshRevision;   // contador global que nunca volta
    ed.wbMeshes.push_back(std::move(m));
  }

  std::vector<tool::Entity> ents(total);
  for (std::size_t i = 0; i < total; ++i) {
    const wb::PlanNode& n = plan.nodes[i];
    const tool::Entity e = ed.make(n.name);
    ents[i] = e;
    if (Transform* t = w.get<Transform>(e)) {
      t->pos[0] = n.pos.x; t->pos[1] = n.pos.y; t->pos[2] = n.pos.z;
      t->scale[0] = n.scale.x; t->scale[1] = n.scale.y; t->scale[2] = n.scale.z;
    }
    if (n.parent >= 0) w.add<Parent>(e, ents[std::size_t(n.parent)]);   // pai sempre antes do filho (R23)
    w.add<WbTransient>(e);
    if (n.kind == wb::NodeKind::Group) continue;
    MeshRenderer mr;
    mr.color[0] = n.color[0]; mr.color[1] = n.color[1]; mr.color[2] = n.color[2];
    switch (n.kind) {
      case wb::NodeKind::Ground:
      case wb::NodeKind::Plane: mr.shape = 2; break;
      case wb::NodeKind::Road:
      case wb::NodeKind::Intersection: mr.shape = kShape; mr.node = int(base) + n.mesh; break;
      case wb::NodeKind::Npc: mr.shape = 6; break;   // capsula
      default: mr.shape = 0; break;   // Building / Prop / Car: cubo unitario escalado
    }
    w.add<MeshRenderer>(e, mr);
  }
  spawnAgents(ed, plan, cfg, ents, std::move(graph));
  ed.wbRoot = ents[0];
  ed.wbLastCfg = cfg;
  ed.wbHasCfg = true;
  ed.wbLastHash = plan.hash;
  ed.wbLastError.clear();
  const double spawnMs = msSince(t1);

  const wb::PlanCounts& c = plan.counts;
  std::size_t verts = 0, tris = 0;
  for (const tool::Mesh& m : ed.wbMeshes) { verts += m.pos.size(); tris += m.idx.size() / 3; }
  char b[768];
  std::snprintf(b, sizeof b,
                "{\"wb_schema_version\":\"%s\",\"seed\":%u,\"preset\":\"%s\",\"blocks\":[%d,%d],\"jitter\":%.4f,"
                "\"counts\":{\"groups\":%u,\"planes\":%u,\"buildings\":%u,\"props\":%u,\"roads\":%u,\"intersections\":%u,\"cars\":%u,\"npcs\":%u,\"total\":%u},"
                "\"rooftopPads\":%zu,\"meshVerts\":%zu,\"meshTris\":%zu,\"genMs\":%.2f,\"spawnMs\":%.2f,\"hash\":\"%s\"}",
                wb::kSchemaVersion, cfg.seed, wb::presetName(cfg.preset), cfg.blocksX, cfg.blocksZ, double(cfg.jitter),
                c.groups, c.planes, c.buildings, c.props, c.roads, c.intersections, c.cars, c.npcs, c.total,
                plan.pads.size(), verts, tris, genMs, spawnMs, hex64(plan.hash).c_str());
  ed.wbLastStats = b;
  ed.requestViews();
  char t[160];
  std::snprintf(t, sizeof t, "wb.build: %u objetos, %zu malhas, gen %.1f ms, spawn %.1f ms, hash %s",
                c.total, ed.wbMeshes.size(), genMs, spawnMs, hex64(plan.hash).c_str());
  return okText(t, ed.wbLastStats);
}

// Argumentos de wb.build, na ordem dos posicionais (plano 4.7). Falha aqui = cena intacta.
inline const std::vector<Arg>& buildArgs() {
  static const std::vector<Arg> a = {
      Arg{"preset", false, "small|medium|stress (padrao small)"}, Arg{"seed", false, "0..4294967295 (padrao 42)"},
      Arg{"blocks", false, "AxB, A e B em 1..32 (preset vira custom)"}, Arg{"npcs", false, "0..20000"},
      Arg{"cars", false, "0..5000"}, Arg{"flyers", false, "0..2000"},
      Arg{"jitter", false, "0..0.15"}, Arg{"force", false, "1 libera acima do Soft Cap"}};
  return a;
}

inline Result parseBuild(const Parsed& p, wb::Config& cfg) {
  using console_cmd::fail;
  const auto& A = buildArgs();
  wb::Preset preset = wb::Preset::Small;
  if (const std::string* s = argOf(p, A, "preset")) if (!wb::parsePreset(*s, preset)) return fail("bad_arg", "preset: small, medium ou stress");
  cfg = wb::presetConfig(preset);
  if (const std::string* s = argOf(p, A, "seed")) if (!parseSeed(*s, cfg.seed)) return fail("bad_arg", "seed: inteiro de 0 a 4294967295");
  if (const std::string* s = argOf(p, A, "blocks")) {
    if (!wb::parseBlocks(*s, cfg.blocksX, cfg.blocksZ)) return fail("bad_arg", "blocks: formato AxB com A e B de 1 a 32");
    cfg.preset = wb::Preset::Custom;
  }
  struct IntArg { const char* name; int* dst; int hi; };
  for (const IntArg& ia : {IntArg{"npcs", &cfg.npcs, wb::kNpcsMax}, IntArg{"cars", &cfg.cars, wb::kCarsMax}, IntArg{"flyers", &cfg.flyers, wb::kFlyersMax}})
    if (const std::string* s = argOf(p, A, ia.name)) {
      int v = 0;
      if (!wb::parseIntFull(*s, v) || v < 0 || v > ia.hi) return fail("bad_arg", std::string(ia.name) + ": inteiro de 0 a " + std::to_string(ia.hi));
      *ia.dst = v;
    }
  if (const std::string* s = argOf(p, A, "jitter")) if (!parseFloatStrict(*s, cfg.jitter) || !(cfg.jitter >= 0.f && cfg.jitter <= wb::kJitterMax)) return fail("bad_arg", "jitter: numero de 0 a 0.15");
  if (const std::string* s = argOf(p, A, "force")) {
    if (*s != "0" && *s != "1") return fail("bad_arg", "force: 0 ou 1 (sintaxe force=1, nao --force)");
    cfg.force = (*s == "1");
  }
  return console_cmd::okText("");
}

inline Result notInBuild(const char* name) {
  return console_cmd::fail("not_in_build", std::string(name) + ": nao existe nesta build (fases posteriores do plano 80)");
}

inline void registerCommands(console_cmd::Registry& reg, Editor& ed) {
  using console_cmd::fail;
  using console_cmd::okText;
  Editor* E = &ed;

  reg.add(Command{"wb.build", "wb", "gera a cidade: preset=small|medium|stress seed=N blocks=AxB npcs= cars= flyers= jitter=0..0.15 force=1", Perm::Edit, buildArgs(),
                  [E](const Parsed& p) -> Result {
    wb::Config cfg;
    Result pr = parseBuild(p, cfg);
    if (!pr.ok) return pr;
    return build(*E, cfg);
  }});

  reg.add(Command{"wb.rebuild", "wb", "refaz a ultima cidade; seed=N troca so a semente", Perm::Edit, {Arg{"seed", false, "0..4294967295"}},
                  [E](const Parsed& p) -> Result {
    if (!E->wbHasCfg) return fail("error", "wb.rebuild: nenhum wb.build anterior");
    wb::Config cfg = E->wbLastCfg;
    static const std::vector<Arg> A = {Arg{"seed", false, ""}};
    if (const std::string* s = argOf(p, A, "seed")) if (!parseSeed(*s, cfg.seed)) return fail("bad_arg", "seed: inteiro de 0 a 4294967295");
    return build(*E, cfg);
  }});

  reg.add(Command{"wb.clear", "wb", "apaga a cidade (objetos do usuario dentro dela sao soltos, mantendo a posicao)", Perm::Edit, {},
                  [E](const Parsed&) -> Result {
    if (E->playing) return fail("error", "wb.clear: pare o Play antes");
    const std::size_t n = clearCity(*E);
    E->wbLastStats.clear();
    return okText("wb.clear: " + std::to_string(n) + " objetos removidos", "{\"removed\":" + std::to_string(n) + "}");
  }});

  reg.add(Command{"wb.stats", "wb", "entidades e malhas da cidade, hash do plano e ultimo erro", Perm::Read, {},
                  [E](const Parsed&) -> Result {
    syncStale(*E);
    const std::size_t ents = countWb(*E), meshes = E->wbMeshes.size();
    const bool alive = E->scene.world().alive(E->wbRoot);
    const std::string hash = hex64(E->wbLastHash);
    std::string d = std::string("{\"wb_schema_version\":\"") + wb::kSchemaVersion + "\",\"alive\":" + (alive ? "true" : "false") +
                    ",\"entities\":" + std::to_string(ents) + ",\"meshes\":" + std::to_string(meshes) +
                    ",\"hash\":\"" + hash + "\",\"error\":\"" + console_cmd::jsonEscape(E->wbLastError) +
                    "\",\"build\":" + (E->wbLastStats.empty() ? std::string("null") : E->wbLastStats) + "}";
    std::string t = "wb.stats: " + std::to_string(ents) + " entidades, " + std::to_string(meshes) + " malhas, hash " + hash;
    if (!E->wbLastError.empty()) t += ", erro: " + E->wbLastError;
    return okText(t, d);
  }});

  reg.add(Command{"wb.ai.stats", "wb", "IA dos agentes: tick, carros/pedestres, carros por estado, tokens, contadores de guarda, ultimo AiTick (ms) e stateHash", Perm::Read, {},
                  [E](const Parsed&) -> Result {
    namespace ai = tool::ai;
    const tool::World& w = std::as_const(E->scene.world());
    const ai::AiStats& st = E->wbAi.ai.stats;
    const std::size_t cars = w.storageCount<ai::TrafficToken>(), peds = w.storageCount<ai::AgentSteer>();   // contagem viva, nao a do ultimo tick
    const std::string hash = hex64(E->wbAi.hash(w));
    static const char* const kSt[ai::St::Count] = {"cruising", "approaching", "yielding", "assertive", "forced", "crossing"};
    std::string states = "{";
    for (int i = 0; i < ai::St::Count; ++i) states += std::string(i ? "," : "") + "\"" + kSt[i] + "\":" + std::to_string(st.stateCount[i]);
    states += "}";
    char d[640];
    std::snprintf(d, sizeof d,
                  "{\"tick\":%llu,\"cars\":%zu,\"peds\":%zu,\"states\":%s,\"tokensActive\":%u,\"deadlocksResolved\":%u,\"gridlockTimeouts\":%u,"
                  "\"nanFrozen\":%u,\"splineGuard\":%u,\"droppedTicks\":%u,\"unaligned\":%u,\"aiTickMs\":%.4f,\"stateHash\":\"%s\"}",
                  static_cast<unsigned long long>(E->wbAi.ai.clock.tick), cars, peds, states.c_str(), st.tokensActive, st.deadlocksResolved,
                  st.gridlockTimeouts, st.nanFrozen, st.splineGuard, st.droppedTicks, st.unaligned, E->wbAi.lastMs, hash.c_str());
    char t[200];
    std::snprintf(t, sizeof t, "wb.ai.stats: tick %llu, %zu carros, %zu pedestres, %u tokens, %.3f ms, hash %s",
                  static_cast<unsigned long long>(E->wbAi.ai.clock.tick), cars, peds, st.tokensActive, E->wbAi.lastMs, hash.c_str());
    return okText(t, d);
  }});

  reg.add(Command{"wb.lock_statics", "wb", "on|off: trava (Locked) os objetos da cidade com malha, contra arrasto acidental", Perm::Edit,
                  {Arg{"estado", true, "on ou off"}},
                  [E](const Parsed& p) -> Result {
    static const std::vector<Arg> A = {Arg{"estado", true, ""}};
    const std::string* s = argOf(p, A, "estado");
    if (!s || (*s != "on" && *s != "off")) return fail("bad_arg", "uso: wb.lock_statics on|off");
    const bool on = (*s == "on");
    const std::size_t n = lockStatics(*E, on);
    return okText(std::string("wb.lock_statics ") + (on ? "on" : "off") + ": " + std::to_string(n) + " objetos",
                  "{\"locked\":" + std::string(on ? "true" : "false") + ",\"count\":" + std::to_string(n) + "}");
  }});

  // Comandos da spec 2.1 de fases posteriores: recusa explicita, nunca no-op silencioso.
  static const char* const kLater[] = {"wb.pause", "wb.resume", "wb.timescale", "wb.toggle", "wb.heatmap", "wb.bench", "wb.stress_ramp", "wb.bake"};
  for (const char* name : kLater)
    reg.add(Command{name, "wb", "nao existe nesta build (fase posterior do plano 80)", Perm::Edit, {},
                    [name](const Parsed&) -> Result { return notInBuild(name); }});
}

}  // namespace editor::wbcmd

namespace editor {
inline void registerWorldBuilderCommands(console_cmd::Registry& reg, Editor& ed) { wbcmd::registerCommands(reg, ed); }
}  // namespace editor
