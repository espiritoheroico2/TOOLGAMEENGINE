#include "test.hpp"
#include "tool/narrative/narrative.hpp"
#include "../apps/editor/narrative_codegen.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

using namespace tool;
using namespace tool::narr;

namespace {
struct Quiet { Quiet() { Logger::get().setSink([](LogLevel, std::string_view) {}); debug().reset(); } ~Quiet() { Logger::get().setSink(nullptr); } };

Program build(const char* text, std::string* err = nullptr) {
  auto j = Json::parse(text);
  Program p; std::string e;
  bool ok = j && Compiler().compile(*j, p, e);
  if (err) *err = ok ? "" : e;
  if (!ok && !err) CHECK(false);
  return p;
}

// Exemplo 1: cinematica de abertura (one-shot).
const char* kOpening = R"({
 "variables":{"seen_intro":{"value":0}},
 "nodes":[
  {"id":"t","type":"trigger","event":"player_enter_area","mode":"oneshot"},
  {"id":"a1","type":"action","name":"lock_input","arg":"true"},
  {"id":"a2","type":"action","name":"play_cutscene","arg":"intro"},
  {"id":"d","type":"delay","seconds":2},
  {"id":"a3","type":"action","name":"lock_input","arg":"false"},
  {"id":"s","type":"set","var":"seen_intro","value":1}],
 "links":[{"from":"t","to":"a1"},{"from":"a1","to":"a2"},{"from":"a2","to":"d"},{"from":"d","to":"a3"},{"from":"a3","to":"s"}]})";

// Exemplo 2: porta trancada (condicao E de duas variaveis, reativavel).
const char* kDoor = R"({
 "variables":{"has_key":{"value":0},"power_on":{"value":1}},
 "nodes":[
  {"id":"t","type":"trigger","event":"interact_door","mode":"reactivable"},
  {"id":"c1","type":"compare","var":"has_key","op":"==","value":1},
  {"id":"c2","type":"compare","var":"power_on","op":"==","value":1},
  {"id":"and","type":"and","inputs":["c1","c2"]},
  {"id":"b","type":"branch","cond":"and"},
  {"id":"open","type":"action","name":"open_door","arg":""},
  {"id":"deny","type":"action","name":"show_message","arg":"Trancada"}],
 "links":[{"from":"t","to":"b"},{"from":"b","port":"then","to":"open"},{"from":"b","port":"else","to":"deny"}]})";

// Exemplo 3: chefe (fases por variavel observada, com histerese).
const char* kBoss = R"({
 "variables":{"boss_hp":{"value":100}},
 "nodes":[
  {"id":"p2","type":"onvar","var":"boss_hp","op":"<","value":50,"hysteresis":10,"mode":"reactivable"},
  {"id":"a","type":"action","name":"boss_phase","arg":"2"},
  {"id":"p3","type":"onvar","var":"boss_hp","op":"<","value":20,"mode":"oneshot"},
  {"id":"b","type":"action","name":"boss_phase","arg":"3"}],
 "links":[{"from":"p2","to":"a"},{"from":"p3","to":"b"}]})";

struct Log { std::vector<std::string> v; void operator()(const std::string& n, const std::string& a) { v.push_back(n + ":" + a); } };
}

TEST(narr_opening_oneshot_with_delay) {
  Quiet q; Program p = build(kOpening); Runtime rt(p); Log log; rt.setActionHandler([&](auto& n, auto& a) { log(n, a); });
  CHECK(rt.fire("player_enter_area") == 1);
  CHECK(log.v.size() == 2 && log.v[1] == "play_cutscene:intro");
  CHECK(rt.runningFlows() == 1 && rt.var("seen_intro") == 0);
  rt.update(1.0); CHECK(log.v.size() == 2);
  rt.update(1.5); CHECK(log.v.size() == 3 && rt.var("seen_intro") == 1 && rt.runningFlows() == 0);
  CHECK(rt.fire("player_enter_area") == 0); // one-shot: nao repete
  CHECK(log.v.size() == 3);
}

TEST(narr_door_branch_and_reactivable) {
  Quiet q; Program p = build(kDoor); Runtime rt(p); Log log; rt.setActionHandler([&](auto& n, auto& a) { log(n, a); });
  rt.fire("interact_door");
  CHECK(log.v.back() == "show_message:Trancada");
  rt.setVar("has_key", 1);
  rt.fire("interact_door");
  CHECK(log.v.back() == "open_door:");
  rt.setVar("power_on", 0);
  rt.fire("interact_door");
  CHECK(log.v.back() == "show_message:Trancada");
  CHECK(log.v.size() == 3);
}

TEST(narr_boss_phases_hysteresis) {
  Quiet q; Program p = build(kBoss); Runtime rt(p); Log log; rt.setActionHandler([&](auto& n, auto& a) { log(n, a); });
  rt.setVar("boss_hp", 60); CHECK(log.v.empty());
  rt.setVar("boss_hp", 45); CHECK(log.v.size() == 1 && log.v[0] == "boss_phase:2");
  rt.setVar("boss_hp", 40); CHECK(log.v.size() == 1);   // ja disparou
  rt.setVar("boss_hp", 55); rt.setVar("boss_hp", 49);   // dentro da histerese: nao rearma
  CHECK(log.v.size() == 1);
  rt.setVar("boss_hp", 65); rt.setVar("boss_hp", 30);   // acima de 60: rearmou
  CHECK(log.v.size() == 2 && log.v[1] == "boss_phase:2");
  rt.setVar("boss_hp", 10);
  CHECK(log.v.size() == 3 && log.v[2] == "boss_phase:3"); // one-shot
  rt.setVar("boss_hp", 90); rt.setVar("boss_hp", 5);
  CHECK(log.v.size() == 4 && log.v[3] == "boss_phase:2"); // fase 3 nao repete
}

TEST(narr_mutual_exclusion_group_per_tick) {
  Quiet q;
  Program p = build(R"({"variables":{},"nodes":[
   {"id":"a","type":"trigger","event":"x","mode":"reactivable","group":1},{"id":"aa","type":"action","name":"A","arg":""},
   {"id":"b","type":"trigger","event":"y","mode":"reactivable","group":1},{"id":"bb","type":"action","name":"B","arg":""}],
   "links":[{"from":"a","to":"aa"},{"from":"b","to":"bb"}]})");
  Runtime rt(p); Log log; rt.setActionHandler([&](auto& n, auto& a) { log(n, a); });
  rt.beginTick(); rt.fire("x"); rt.fire("y");
  CHECK(log.v.size() == 1 && log.v[0] == "A:");
  rt.beginTick(); rt.fire("y");
  CHECK(log.v.size() == 2);
}

TEST(narr_save_load_roundtrip_with_pending_flow) {
  Quiet q; Program p = build(kOpening);
  Runtime a(p); Log la; a.setActionHandler([&](auto& n, auto& x) { la(n, x); });
  a.fire("player_enter_area"); a.update(0.5);
  Json saved = a.save();
  Runtime b(p); Log lb; b.setActionHandler([&](auto& n, auto& x) { lb(n, x); });
  CHECK(b.load(*Json::parse(saved.dump())));
  CHECK(b.fire("player_enter_area") == 0);   // one-shot ja consumido no save
  b.update(2.0);
  CHECK(lb.v.size() == 1 && lb.v[0] == "lock_input:false"); // retomou o fluxo pendente
  CHECK(b.var("seen_intro") == 1);
}

TEST(narr_corrupted_save_is_rejected_and_state_kept) {
  Quiet q; Program p = build(kDoor); Runtime rt(p);
  rt.setVar("has_key", 1);
  CHECK(!rt.load(*Json::parse(R"({"version":1,"vars":{"nao_existe":1}})")));
  CHECK(!rt.load(*Json::parse(R"({"version":1,"vars":{},"flows":[{"pc":99999,"wait":0,"stack":[]}]})")));
  CHECK(!rt.load(*Json::parse(R"({"version":7})")));
  CHECK(rt.var("has_key") == 1);
  CHECK(debug().hasCode(code::kBadSave));
}

TEST(narr_atomic_file_save) {
  Quiet q; Program p = build(kDoor); Runtime rt(p); rt.setVar("has_key", 1);
  const std::string path = "narr_test_save.json";
  CHECK(rt.saveToFile(path));
  std::error_code tmpEc;
  CHECK(!std::filesystem::exists(path + ".tmp", tmpEc) && !tmpEc);
  Runtime r2(p); CHECK(r2.loadFromFile(path) && r2.var("has_key") == 1);
  std::remove(path.c_str());
  CHECK(!r2.loadFromFile("nao_existe.json"));
}

TEST(narr_compiler_rejects_bad_graphs) {
  Quiet q; std::string e;
  build(R"({"variables":{},"nodes":[{"id":"t","type":"trigger","event":"e"},{"id":"s","type":"set","var":"nope","value":1}],"links":[{"from":"t","to":"s"}]})", &e);
  CHECK(e.find("TOOL-E201") == 0);
  build(R"({"variables":{},"nodes":[{"id":"t","type":"trigger","event":"e"}],"links":[{"from":"t","to":"fantasma"}]})", &e);
  CHECK(e.find("TOOL-E202") == 0);
  build(R"({"variables":{},"nodes":[{"id":"t","type":"trigger","event":"e"},{"id":"a","type":"emit","event":"x"},{"id":"b","type":"emit","event":"y"}],
    "links":[{"from":"t","to":"a"},{"from":"a","to":"b"},{"from":"b","to":"a"}]})", &e);
  CHECK(e.find("TOOL-E203") == 0);                       // ciclo de fluxo
  build(R"({"variables":{},"nodes":[{"id":"t","type":"trigger","event":"e"},{"id":"a","type":"voar"}],"links":[{"from":"t","to":"a"}]})", &e);
  CHECK(e.find("TOOL-E200") == 0);
  build(R"({"nodes":[{"id":"x"},{"id":"x"}]})", &e);
  CHECK(e.find("TOOL-E200") == 0);                       // id duplicado
}

TEST(narr_unreachable_node_warns) {
  Quiet q; Program p = build(R"({"variables":{},"nodes":[{"id":"t","type":"trigger","event":"e"},{"id":"orfao","type":"emit","event":"x"}],"links":[]})");
  CHECK(p.warnings.size() == 1);
}

TEST(narr_emit_handler_and_instruction_budget) {
  Quiet q;
  Program p = build(R"({"variables":{"n":{"value":0}},"nodes":[{"id":"t","type":"trigger","event":"go","mode":"reactivable"},{"id":"e","type":"emit","event":"done"}],"links":[{"from":"t","to":"e"}]})");
  Runtime rt(p); std::string got; rt.setEmitHandler([&](auto& ev, auto&) { got = ev; });
  rt.fire("go"); CHECK(got == "done");
}

TEST(narrative_start_update_create_and_savepoint) {
  Quiet q;
  Program p = build(R"({"variables":{"n":{"value":0}},"nodes":[
    {"id":"s","type":"start"},{"id":"a","type":"add","var":"n","value":1},
    {"id":"u","type":"update"},{"id":"b","type":"add","var":"n","value":10},
    {"id":"c","type":"create","object":"Enemy"},{"id":"d","type":"action","name":"log","arg":"enemy"},
    {"id":"sp","type":"savepoint","slot":"slot1"},{"id":"lp","type":"loadpoint","slot":"slot1"},
    {"id":"t","type":"trigger","event":"save","mode":"reactivable"},{"id":"t2","type":"trigger","event":"load","mode":"reactivable"}],
   "links":[{"from":"s","to":"a"},{"from":"u","to":"b"},{"from":"c","to":"d"},{"from":"t","to":"sp"},{"from":"t2","to":"lp"}]})");
  Runtime rt(p); std::string saved, action;
  rt.setSaveHandler([&](const std::string& s) { saved = s; }); rt.setActionHandler([&](const std::string& n, const std::string&) { action = n; });
  rt.fire("Start"); CHECK(rt.var("n") == 1);
  rt.fire("Update"); rt.fire("Update"); CHECK(rt.var("n") == 21);   // Update e reativavel: roda a cada quadro
  rt.fire("Create:Enemy"); CHECK(action == "log");
  rt.fire("Create:Other"); // nao casa
  rt.fire("save"); CHECK(saved == "slot1");
  rt.fire("load"); CHECK(rt.takePendingLoad() == "slot1"); CHECK(rt.takePendingLoad().empty());
  // slot invalido (caminho) e recusado na compilacao
  std::string err; build(R"({"nodes":[{"id":"s","type":"start"},{"id":"x","type":"savepoint","slot":"../x"}],"links":[{"from":"s","to":"x"}]})", &err);
  CHECK(!err.empty());
}

namespace {
std::filesystem::path findSamplesDir() {
#ifdef TOOL_SAMPLES_DIR
  {
    const std::filesystem::path configured = std::filesystem::path(TOOL_SAMPLES_DIR) / "narrative_flows";
    std::error_code ec;
    if (std::filesystem::exists(configured, ec)) return configured;
  }
#endif
  for (const char* cand : {"assets/samples/narrative_flows", "../assets/samples/narrative_flows", "../../assets/samples/narrative_flows", "../../../assets/samples/narrative_flows"}) {
    std::error_code ec;
    if (std::filesystem::exists(cand, ec)) return cand;
  }
  return {};
}

bool loadSampleJson(const std::filesystem::path& p, Json& out) {
  std::ifstream f(p, std::ios::binary);
  if (!f) return false;
  std::ostringstream ss;
  ss << f.rdbuf();
  auto j = Json::parse(ss.str());
  if (!j) return false;
  out = *j;
  return true;
}
} // namespace

TEST(narr_samples_dir_resolves) {
  Quiet q;
  const std::filesystem::path dir = findSamplesDir();
  CHECK(!dir.empty());
  if (dir.empty()) return;
  std::error_code ec;
  CHECK(std::filesystem::is_directory(dir, ec) && !ec);
  CHECK(std::filesystem::exists(dir / "flow_01_porta_cartao.json", ec) && !ec);
}

TEST(narr_30_samples_compile_and_codegen) {
  Quiet q;
  const std::filesystem::path dir = findSamplesDir();
  CHECK(!dir.empty());
  if (dir.empty()) return;
  int count = 0;
  std::error_code ec;
  std::filesystem::directory_iterator it(dir, ec);
  CHECK(!ec);
  if (ec) return;
  // increment(ec) e nao ++it: o ++ de range-for lanca se a pasta falhar no meio.
  for (const std::filesystem::directory_iterator end; it != end && !ec; it.increment(ec)) {
    const auto& entry = *it;
    if (entry.path().extension() != ".json") continue;
    Json g;
    CHECK(loadSampleJson(entry.path(), g));
    Program p; std::string err;
    CHECK(Compiler().compile(g, p, err));
    CHECK(!p.entries.empty());
    CHECK(!p.code.empty());
    const auto tr = editor::narrative_code::transpile(g, entry.path().stem().string());
    CHECK(tr.ok);
    CHECK(tr.cppSource.find("ctx->destroyObject(ctx->host, \"") == std::string::npos ||
          tr.cppSource.find("0.000f);") != std::string::npos);
    ++count;
  }
  CHECK(!ec);  // erro de leitura da pasta no meio do laco
  CHECK(count == 30);
}

TEST(narr_30_samples_runtime_effects) {
  Quiet q;
  const std::filesystem::path dir = findSamplesDir();
  CHECK(!dir.empty());
  if (dir.empty()) return;
  {
    Json g; CHECK(loadSampleJson(dir / "flow_01_porta_cartao.json", g));
    Program p; std::string err; CHECK(Compiler().compile(g, p, err));
    Runtime rt(p); Log log; rt.setActionHandler([&](auto& n, auto& a) { log(n, a); });
    CHECK(rt.fire("Input:E") == 1);
    CHECK(!log.v.empty() && log.v.back().find("Precisa do cartao!") != std::string::npos);
    rt.setVar("hasKeycard", 1);
    CHECK(rt.fire("Input:E") == 1);
    CHECK(!log.v.empty() && log.v.back().find("Porta aberta!") != std::string::npos);
  }
  {
    Json g; CHECK(loadSampleJson(dir / "flow_02_vida_dano_respawn.json", g));
    Program p; std::string err; CHECK(Compiler().compile(g, p, err));
    Runtime rt(p); std::string emitted; rt.setEmitHandler([&](auto& ev, auto&) { emitted = ev; });
    CHECK(rt.fire("OnDamage") == 1 && rt.var("hp") == 75);
    rt.setVar("hp", 0);
    CHECK(rt.var("deaths") == 1 && rt.var("hp") == 100 && emitted == "OnRespawn");
  }
  {
    Json g; CHECK(loadSampleJson(dir / "flow_03_coleta_moedas_hud.json", g));
    Program p; std::string err; CHECK(Compiler().compile(g, p, err));
    Runtime rt(p); Log log; rt.setActionHandler([&](auto& n, auto& a) { log(n, a); });
    rt.fire("OnCoinPickup"); rt.fire("OnCoinPickup");
    CHECK(rt.var("coins") == 2 && log.v.size() >= 6);
  }
  {
    Json g; CHECK(loadSampleJson(dir / "flow_21_horda_spawner_loop.json", g));
    Program p; std::string err; CHECK(Compiler().compile(g, p, err));
    Runtime rt(p); int spawns = 0;
    rt.setActionHandler([&](auto& n, auto& a) { if (n == "spawn" && a == "EnemyGrunt") ++spawns; });
    rt.fire("OnNextWave");
    CHECK(spawns == 5 && rt.var("wave") == 2);
  }
}

TEST(narr_057_entries_and_all_actions) {
  Quiet q;
  // Gatilhos input, collision, timer e cleanup + acoes move, spawn, destroy, audio, material, particle, ui, camera, dialogue, quest.
  const char* graph = R"({"variables":{},"nodes":[
    {"id":"in","type":"input","key":"F"},
    {"id":"mv","type":"move","object":"Player","dx":1,"dy":2,"dz":3},
    {"id":"col","type":"collision","event":"OnBump"},
    {"id":"au","type":"audio","clip":"sfx_hit"},
    {"id":"mat","type":"material","object":"Door","material":"Glow"},
    {"id":"tm","type":"timer","seconds":1.0},
    {"id":"pt","type":"particle","preset":"Sparks"},
    {"id":"ui","type":"ui","element":"Hud","text":"Oi"},
    {"id":"cam","type":"camera","target":"Boss"},
    {"id":"dlg","type":"dialogue","speaker":"NPC","text":"Ola"},
    {"id":"qst","type":"quest","quest":"Q1","state":"active"},
    {"id":"cl","type":"cleanup"},
    {"id":"dst","type":"destroy","object":"Temp"}
  ],"links":[
    {"from":"in","to":"mv"},
    {"from":"col","to":"au"},{"from":"au","to":"mat"},
    {"from":"tm","to":"pt"},{"from":"pt","to":"ui"},{"from":"ui","to":"cam"},{"from":"cam","to":"dlg"},{"from":"dlg","to":"qst"},
    {"from":"cl","to":"dst"}
  ]})";
  Program p = build(graph);
  Runtime rt(p);
  std::vector<std::string> seen;
  rt.setActionHandler([&](std::string_view n, std::string_view) { seen.emplace_back(n); });
  CHECK(rt.fire("Input:F") == 1);
  CHECK(rt.fire("OnBump") == 1);
  rt.update(0.6);
  rt.update(0.6);   // 1.2s >= 1.0s: dispara timer
  CHECK(rt.fire("Cleanup") == 1);
  for (const char* want : {"move", "audio", "material", "particle", "ui", "camera", "dialogue", "quest", "destroy"}) {
    CHECK(std::find(seen.begin(), seen.end(), want) != seen.end());
  }
}

TEST(narr_canvas_show_hide_no_double_escape) {
  const char* graph = R"({"variables":{},"nodes":[
    {"id":"st","type":"start"},
    {"id":"cs","type":"action","name":"canvasShow","arg":"HUD\\Main"},
    {"id":"ch","type":"action","name":"canvasHide","arg":"Menu\"1"}
  ],"links":[{"from":"st","to":"cs"},{"from":"cs","to":"ch"}]})";
  const auto g = tool::Json::parse(graph);
  CHECK(g.has_value());
  const auto tr = editor::narrative_code::transpile(*g, "canvas_escape");
  CHECK(tr.ok);
  CHECK(tr.cppSource.find("ctx->setActive(ctx->host, \"HUD\\\\Main\", true)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->setActive(ctx->host, \"Menu\\\"1\", false)") != std::string::npos);
  CHECK(tr.cppSource.find("HUD\\\\\\\\Main") == std::string::npos);
}

TEST(narr_globals_persist_and_clear) {
  using namespace tool::narr;
  NarrativeGlobals::clearGlobals();
  Program p1 = build(R"({"variables":{},"nodes":[{"id":"s","type":"start"}],"links":[]})");
  Program p2 = build(R"({"variables":{},"nodes":[{"id":"s","type":"start"}],"links":[]})");
  Runtime r1(p1);
  r1.setGlobal("quest_stage", 3.0);
  Runtime r2(p2);
  CHECK(r2.getGlobal("quest_stage", 0.0) == 3.0);
  NarrativeGlobals::clearGlobals();
  CHECK(r2.getGlobal("quest_stage", -1.0) == -1.0);
}

TEST(narr_codegen_transform_and_param_actions) {
  const char* graph = R"({"variables":{},"nodes":[
    {"id":"st","type":"start"},
    {"id":"a1","type":"action","name":"setPos","arg":"Hero|1.5,2,3"},
    {"id":"a2","type":"action","name":"setRot","arg":"Hero|0,90,0"},
    {"id":"a3","type":"action","name":"setScale","arg":"Hero|2,2,2"},
    {"id":"a4","type":"action","name":"move","arg":"Hero|0.5,0,-1"},
    {"id":"a5","type":"action","name":"getParam","arg":"Hero|pos.x|hx"},
    {"id":"a6","type":"action","name":"ui_show","arg":"Hud"},
    {"id":"a7","type":"action","name":"ui_hide","arg":"Menu"},
    {"id":"a8","type":"action","name":"particles_on","arg":"Spark"},
    {"id":"a9","type":"action","name":"particles_off","arg":"Smoke"},
    {"id":"s1","type":"action","name":"sound_play","arg":"Radio"},
    {"id":"s2","type":"action","name":"sound_stop","arg":"Radio"},
    {"id":"s3","type":"audio","clip":"Assets/tiro.wav"},
    {"id":"sc","type":"action","name":"scene_change","arg":"Jogo|miniScene=Mini|fade=black"},
    {"id":"a10","type":"action","name":"spawn","arg":"Enemy"},
    {"id":"a11","type":"action","name":"select","arg":"Hero"},
    {"id":"mv","type":"move","object":"Hero","dx":1,"dy":0,"dz":0}
  ],"links":[
    {"from":"st","to":"a1"},{"from":"a1","to":"a2"},{"from":"a2","to":"a3"},{"from":"a3","to":"a4"},
    {"from":"a4","to":"a5"},{"from":"a5","to":"a6"},{"from":"a6","to":"a7"},{"from":"a7","to":"a8"},
    {"from":"a8","to":"a9"},{"from":"a9","to":"s1"},{"from":"s1","to":"s2"},{"from":"s2","to":"s3"},{"from":"s3","to":"sc"},{"from":"sc","to":"a10"},{"from":"a10","to":"a11"},{"from":"a11","to":"mv"}
  ]})";
  const auto g = tool::Json::parse(graph);
  CHECK(g.has_value());
  const auto tr = editor::narrative_code::transpile(*g, "parity");
  CHECK(tr.ok);
  CHECK(tr.cppSource.find("float v_hx = 0.000f;") != std::string::npos);
  CHECK(tr.cppSource.find("ToolSceneRequest r = {1, \"Jogo\", -1, \"Mini\", nullptr, nullptr, {0.000f, 0.000f, 0.000f, 0.400f}, 0.000f, 0.000f}") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->setPosition(ctx->host, \"Hero\", 1.500f, 2.000f, 3.000f)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->setRotation(ctx->host, \"Hero\", 0.000f, 90.000f, 0.000f)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->setScale(ctx->host, \"Hero\", 2.000f, 2.000f, 2.000f)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->moveBy(ctx->host, \"Hero\", 0.500f, 0.000f, -1.000f)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->getParam(ctx->host, \"Hero\", \"pos.x\", &gState.v_hx)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->varSet(ctx->host, \"hx\", gState.v_hx)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->setCanvasVisible(ctx->host, \"Hud\", true)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->setCanvasVisible(ctx->host, \"Menu\", false)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->setParticlesPlaying(ctx->host, \"Spark\", true)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->setParticlesPlaying(ctx->host, \"Smoke\", false)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->setSoundPlaying(ctx->host, \"Radio\", true)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->setSoundPlaying(ctx->host, \"Radio\", false)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->setSoundPlaying(ctx->host, \"Assets/tiro.wav\", true)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->spawnCopy(ctx->host, \"Enemy\", nullptr, nullptr)") != std::string::npos);
  CHECK(tr.cppSource.find("select (editor-only)") != std::string::npos);
  CHECK(tr.cppSource.find("ctx->moveBy(ctx->host, \"Hero\", 1.000f, 0.000f, 0.000f)") != std::string::npos);
}

TEST(narr_codegen_invalid_vec3_warns) {
  const char* graph = R"({"variables":{},"nodes":[
    {"id":"st","type":"start"},
    {"id":"a1","type":"action","name":"setPos","arg":"Hero|1,2"}
  ],"links":[{"from":"st","to":"a1"}]})";
  const auto g = tool::Json::parse(graph);
  CHECK(g.has_value());
  const auto tr = editor::narrative_code::transpile(*g, "bad_vec3");
  CHECK(tr.ok);
  CHECK(!tr.warnings.empty());
  CHECK(tr.cppSource.find("ctx->setPosition(") == std::string::npos);
}

// BUG-422: o alvo do bloco emit chega a quem entrega o evento.
TEST(narr_emit_carries_its_target) {
  const Json g = Json::parse(R"({"variables":{},"nodes":[{"id":"s","type":"trigger","event":"go"},{"id":"e","type":"emit","event":"abrir","target":"Porta"}],
    "links":[{"from":"s","to":"e"}]})").value_or(Json{});
  Program p; std::string err;
  CHECK(Compiler().compile(g, p, err));
  Runtime rt(p); std::string got; rt.setEmitHandler([&](auto& ev, auto& to) { got = ev + "->" + to; });
  rt.fire("go");
  CHECK(got == "abrir->Porta");
}

// BUG-424: o C++ gerado le o valor atual da variavel antes de comparar ou somar.
TEST(narr_codegen_reads_variables_before_using_them) {
  const Json g = Json::parse(R"({"variables":{"vida":{"value":10}},"nodes":[{"id":"u","type":"update"},{"id":"a","type":"add","var":"vida","value":1}],
    "links":[{"from":"u","to":"a"}]})").value_or(Json{});
  const std::string src = editor::narrative_code::transpile(g, "Vida").cppSource;
  const size_t update = src.find("ToolScript_Update"), read = src.find("readVars(ctx)", update), add = src.find("gState.v_vida +=", update);
  CHECK(read != std::string::npos && add != std::string::npos && read < add);
  CHECK(src.find("ctx->varGet(ctx->host, \"vida\", gState.v_vida)") != std::string::npos);
}

// BUG-427: "uma vez" trava depois do primeiro evento; "reactivable" nao.
TEST(codegen_trigger_once_and_many) {
  const auto source = [](const char* mode) {
    const Json g = Json::parse(std::string(R"({"variables":{},"nodes":[{"id":"t","type":"trigger","event":"abrir","mode":")") + mode +
        R"("},{"id":"e","type":"emit","event":"ok"}],"links":[{"from":"t","to":"e"}]})").value_or(Json{});
    return editor::narrative_code::transpile(g, "Porta").cppSource;
  };
  for (const char* mode : {"", "oneshot", "session"}) CHECK(source(mode).find("!gState.latch_t") != std::string::npos);
  CHECK(source("reactivable").find("latch_t &&") == std::string::npos);
}

// BUG-426: a batida da fisica dispara o bloco collision, so do objeto pedido; o recado com o mesmo nome nao dobra o disparo.
TEST(narr_contact_fires_the_collision_block) {
  const Json g = Json::parse(R"({"variables":{"n":{"value":0}},"nodes":[{"id":"c","type":"collision","event":"enter:Bola","object":"Gol"},
    {"id":"a","type":"add","var":"n","value":1}],"links":[{"from":"c","to":"a"}]})").value_or(Json{});
  Program p; std::string err;
  CHECK(Compiler().compile(g, p, err));
  Runtime rt(p);
  CHECK(rt.wantsContacts());
  CHECK(rt.fireContact("enter:Bola", "Chao") == 0 && rt.fireContact("exit:Bola", "Gol") == 0 && rt.fire("enter:Bola") == 0);
  CHECK(rt.fireContact("enter:Bola", "Gol") == 1);
  rt.beginTick();
  CHECK(rt.fireContact("enter:Bola", "Gol") == 1 && rt.varAt(0) == 2.0);
}

// BUG-433: a espera depois do Start continua nos quadros seguintes; antes somava dt = 0 e nunca acabava.
TEST(codegen_delay_keeps_waiting_after_start) {
  const Json g = Json::parse(R"({"variables":{},"nodes":[{"id":"s","type":"start"},{"id":"d","type":"delay","seconds":1},
    {"id":"e","type":"emit","event":"fim"}],"links":[{"from":"s","to":"d"},{"from":"d","to":"e"},{"from":"e","to":"d"}]})").value_or(Json{});
  const std::string src = editor::narrative_code::transpile(g, "Espera").cppSource;
  const size_t start = src.find("ToolScript_Start"), update = src.find("ToolScript_Update");
  CHECK(src.find("gState.wait_d.push_back(", start) < update && src.find("runWaits(ctx, dt);", update) != std::string::npos);
  CHECK(src.find("\"fim\"") < start);   // o que vem depois da espera esta na funcao dela
}

// BUG-434: savepoint e create nao existem no C++ gerado, e quem gera fica sabendo.
TEST(codegen_warns_about_blocks_that_only_work_in_the_graph) {
  const Json g = Json::parse(R"({"variables":{},"nodes":[{"id":"s","type":"start"},{"id":"p","type":"savepoint","slot":"slot2"},
    {"id":"c","type":"create","object":"Bala"}],"links":[{"from":"s","to":"p"}]})").value_or(Json{});
  const auto tr = editor::narrative_code::transpile(g, "Salvar");
  CHECK(tr.ok && tr.warnings.size() == 2);
  CHECK(tr.cppSource.find("Narrative:savepoint:slot2") != std::string::npos);
}
