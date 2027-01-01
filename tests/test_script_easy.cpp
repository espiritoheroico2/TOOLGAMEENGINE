// Sintaxe facil (tool/core/easy.hpp): cada palavra curta tem de chamar a mesma funcao da ABI C que a forma crua.
#include "test.hpp"
#include "tool/core/easy.hpp"
#include "tool/debug/debug.hpp"
#include "../apps/editor/scene_request_text.hpp"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Host {
  std::map<std::string, float> vars;
  std::string last;
  ToolSceneRequest scene{};
  std::vector<std::string> log;
  float speed[3] = {};
  ToolCastQuery cast{};
};
Host& of(void* h) { return *static_cast<Host*>(h); }

ToolScriptCtx fakeCtx(Host& h) {
  ToolScriptCtx c{};
  c.apiVersion = TOOL_SCRIPT_API_VERSION;
  c.name = "Eu";
  c.host = &h;
  c.varGet = [](void* p, const char* n, float d) { const auto it = of(p).vars.find(n); return it == of(p).vars.end() ? d : it->second; };
  c.varSet = [](void* p, const char* n, float v) { of(p).vars[n] = v; };
  c.setSoundPlaying = [](void* p, const char* t, bool on) { of(p).last = std::string(t) + (on ? " on" : " off"); };
  c.setCanvasText = [](void* p, const char* a, const char* b, const char* t) { of(p).last = std::string(a) + "/" + b + "=" + t; };
  c.sceneRequest = [](void* p, const ToolSceneRequest* r) { of(p).scene = *r; return true; };
  c.sceneProgress = [](void*) { return 1.f; };
  c.lockMouse = [](void* p, bool on) { of(p).last = on ? "mouse preso" : "mouse solto"; };
  c.setRenderLayer = [](void* p, const char* n, const char* l) { of(p).last = std::string(n) + ">" + l; };
  c.setCameraLens = [](void* p, const char*, float fov, float zoom) { of(p).speed[0] = fov; of(p).speed[1] = zoom; };
  c.logInfo = c.logError = [](void* p, const char* m) { of(p).log.push_back(m); };
  c.lookupPos = [](void*, const char* n, float out[3]) { out[0] = 4.f; out[1] = 5.f; out[2] = 6.f; return std::string(n) != "Nada"; };
  c.setVelocity = [](void* p, const char*, float x, float y, float z) { of(p).speed[0] = x; of(p).speed[1] = y; of(p).speed[2] = z; };
  // Tag "Inimigo": A, B (desativado) e C.
  c.findByTag = [](void*, const char*, int i) { static const char* const all[] = {"A", "B", "C"}; return i < 3 ? all[i] : ""; };
  c.hasTag = [](void*, const char* n, const char* tag) { return std::string(n) == "Muro" && std::string(tag) == "Parede"; };
  c.getParam = [](void*, const char* n, const char*, float* out) { *out = std::string(n) == "B" ? 0.f : 1.f; return true; };
  c.childOf = [](void*, const char* owner, const char* n) {
    static std::string ref;
    return (ref = std::string(n) == "Nada" ? "" : std::string(owner) + "/" + n).c_str();
  };
  c.spawn = [](void* p, const char* mold, const float* at) {
    static std::string born;
    for (int i = 0; i < 3; ++i) of(p).speed[i] = at ? at[i] : -1.f;
    return (born = std::string(mold) + "#1").c_str();
  };
  c.castPhysics = [](void* p, const ToolCastQuery* q, ToolCastHit* hit) {
    of(p).cast = *q;
    std::snprintf(hit->ref, sizeof hit->ref, "Muro");
    hit->distance = 2.f;
    return true;
  };
  return c;
}

}  // namespace

ON_UPDATE(dt) { me.x += 10.0f * dt; }
ON_EVENT(ev) { if (ev == "go") game("went") = 1.0f; }

TEST(easy_macros_export_the_script_functions) {
  Host h;
  ToolScriptCtx c = fakeCtx(h);
  ToolScript_Update(&c, 0.01f);
  CHECK(c.pos[0] > 0.09f && c.pos[0] < 0.11f);
  ToolScript_Update(&c, 5.0f);   // quadro travado: no maximo 0,05 s
  CHECK(c.pos[0] < 0.61f);
  ToolScript_OnEvent(&c, "go");
  CHECK(h.vars["went"] == 1.0f);
}

TEST(easy_child_and_spawn_give_an_object_to_command) {
  Host h;
  ToolScriptCtx c = fakeCtx(h);
  detail::Frame f(&c);
  obj("Zumbi").child("Braco").sound.play();
  CHECK(h.last == "Zumbi/Braco on");
  CHECK(!obj("Zumbi").child("Nada"));
  spawn("Molde", {1, 2, 3}).child("Voz").sound.play();
  CHECK(h.last == "Molde#1/Voz on" && h.speed[2] == 3.f);
  CHECK(static_cast<bool>(spawn("Molde")) && h.speed[0] == -1.f);
  c.apiVersion = 15u;   // host antigo: nada acontece e nada quebra
  CHECK(!spawn("Molde") && !obj("Zumbi").child("Braco"));
}

TEST(easy_game_variables_copy_the_value) {
  Host h;
  ToolScriptCtx c = fakeCtx(h);
  tool::detail::Frame f(&c);
  game("a") = 3.0f;
  game("a") += 2.0f;
  game("b") = game("a");
  CHECK(h.vars["a"] == 5.0f && h.vars["b"] == 5.0f);
}

TEST(easy_tagged_skips_objects_that_are_off) {
  Host h;
  ToolScriptCtx c = fakeCtx(h);
  tool::detail::Frame f(&c);
  int n = 0;
  for (Object o : tagged("Inimigo")) n += static_cast<bool>(o);
  CHECK(n == 2);
  CHECK(tagged("Inimigo", 1) && !tagged("Inimigo", 2));
}

TEST(easy_position_print_and_exists) {
  Host h;
  ToolScriptCtx c = fakeCtx(h);
  c.pos[0] = 1.5f;
  tool::detail::Frame f(&c);
  const tool::Me me(&c);
  CHECK(obj("Player").exists() && !obj("Nada").exists() && obj("Player").pos().y == 5.0f);
  game("vida") = 3.0f;
  print("vida", game("vida"), 7, true, me.pos());
  CHECK(h.log.size() == 1 && h.log[0] == "vida 3 7 true (1.5, 0, 0)");
  print(std::string(500, 'a').c_str());
  CHECK(h.log[1].size() == 239 && h.log[1].substr(236) == "...");
}

TEST(easy_cooldown_waits_for_its_own_name) {
  Host h;
  ToolScriptCtx c = fakeCtx(h);
  c.entityIndex = 77;
  c.timeNow = 1.0;
  tool::detail::Frame f(&c);
  CHECK(cooldown("tiro", 0.5f) && !cooldown("tiro", 0.5f) && cooldown("pulo", 0.5f));
  c.timeNow = 1.6;
  CHECK(cooldown("tiro", 0.5f));
  c.entityIndex = 78;   // outro objeto com o mesmo script tem a sua propria contagem
  CHECK(cooldown("tiro", 0.5f));
}

TEST(easy_move_and_jump_keep_the_other_axis) {
  Host h;
  ToolScriptCtx c = fakeCtx(h);
  tool::detail::Frame f(&c);
  const tool::Me me(&c);
  me.body.move(3.0f, 4.0f);
  CHECK(h.speed[0] == 3.0f && h.speed[1] == TOOL_KEEP_SPEED && h.speed[2] == 4.0f);
  me.body.jump(9.0f);
  CHECK(h.speed[0] == TOOL_KEEP_SPEED && h.speed[1] == 9.0f && h.speed[2] == TOOL_KEEP_SPEED);
}

TEST(easy_look_ahead_follows_the_rotation) {
  Host h;
  ToolScriptCtx c = fakeCtx(h);
  tool::detail::Frame f(&c);
  const tool::Me me(&c);
  const Hit hit = me.lookAhead(8.0f);
  CHECK(hit && hit.is("Parede") && !hit.is("Muro") && hit.distance == 2.0f);
  CHECK(h.cast.direction[2] < -0.999f && h.cast.maxDistance == 8.0f);
  c.rot[1] = 90.0f;   // girado 90 graus em Y, a frente (-Z) vira -X
  (void)me.lookAhead(8.0f);
  CHECK(h.cast.direction[0] < -0.999f && std::fabs(h.cast.direction[2]) < 0.001f);
}

TEST(easy_released_and_tapped) {
  Host h;
  ToolScriptCtx c = fakeCtx(h);
  c.actionState = [](void*, const char* n, float* v, bool* down, bool* pressed, bool* released) {
    *v = 0.f; *down = *pressed = false; *released = std::string(n) == "fire";
    return true;
  };
  // Dois dedos: o primeiro ja estava na tela, o segundo tocou agora.
  c.touchState = [](void*, int i, float at[2], int* finger, bool* pressed, bool* released) {
    at[0] = 0.25f * static_cast<float>(i + 1); at[1] = 0.5f;
    *finger = i; *pressed = i == 1; *released = false;
    return i < 2;
  };
  tool::detail::Frame f(&c);
  CHECK(released("fire") && !released("jump"));
  const auto t = tapped();
  CHECK(t && t.x == 0.5f && t.finger == 1);
  c.touchState = [](void*, int, float*, int*, bool*, bool*) { return false; };
  CHECK(!tapped());
}

TEST(easy_sound_and_text) {
  Host h;
  ToolScriptCtx c = fakeCtx(h);
  tool::detail::Frame f(&c);
  play("wall");
  CHECK(h.last == "Assets/Sounds/wall.wav on");
  play("Assets/Music/tema.mp3");
  CHECK(h.last == "Assets/Music/tema.mp3 on");
  text("Hud", "Score", "10");
  CHECK(h.last == "Hud/Score=10");
}

TEST(easy_scene_options_are_all_optional) {
  Host h;
  ToolScriptCtx c = fakeCtx(h);
  tool::detail::Frame f(&c);
  CHECK(changeSceneOnLoad("Jogo"));
  CHECK(h.scene.change == 1 && std::string(h.scene.scene) == "Jogo" && !h.scene.miniScene && !h.scene.image && !h.scene.music && h.scene.fade[3] == 0.0f);
  loadScene(2, {.miniScene = "Mini", .music = "espera", .fade = White.lasting(1.0f), .minTime = 2.0f});
  CHECK(h.scene.change == 0 && !h.scene.scene && h.scene.id == 2 && std::string(h.scene.miniScene) == "Mini");
  CHECK(h.scene.fade[0] == 1.0f && h.scene.fade[3] == 1.0f && h.scene.minTime == 2.0f);
  changeSceneOnLoad();
  CHECK(h.scene.change == 1 && !h.scene.scene && h.scene.id == -1);
  CHECK(sceneReady());
  lockMouse();
  CHECK(h.last == "mouse preso");
  lockMouse(false);
  CHECK(h.last == "mouse solto");
  c.apiVersion = 13u;   // editor antigo: nao chama funcao que nao existe
  lockMouse();
  CHECK(h.last == "mouse solto");
  c.apiVersion = 12u;   // host antigo: os campos novos nao existem
  CHECK(!loadScene("Jogo") && sceneProgress() == -1.0f);
}

TEST(easy_scene_text_of_the_narrative_block) {
  std::string wrong;
  const auto r = editor::scene_flow::parseRequest("Jogo|miniScene=Mini|fade=white|seconds=1.5|leaveTime=0.5|cor=azul", true, &wrong);
  CHECK(r.change && r.target == "Jogo" && r.mini == "Mini" && r.fade[0] == 1.0f && r.fade[3] == 1.5f && r.leaveTime == 0.5f);
  CHECK(wrong == "cor=azul");
  const auto plain = editor::scene_flow::parseRequest("Jogo", false);
  CHECK(!plain.change && plain.target == "Jogo" && plain.fade[3] == 0.0f && plain.mini.empty());
}

// A carga de cena em segundo plano escreve no log e no registro de erros junto com a thread principal.
TEST(log_and_reports_from_many_threads) {
  for (const bool async : {false, true}) {
    std::atomic<int> whole{0}, broken{0};
    auto& log = tool::Logger::get();
    log.setSink([&](tool::LogLevel, std::string_view m) {
      if (m.find("hilo-") == std::string_view::npos) return;
      (m.size() > 4 && m.substr(m.size() - 4) == "-fim" ? whole : broken)++;
    });
    if (async) log.startAsync();
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t)
      threads.emplace_back([] {
        for (int i = 0; i < 100; ++i) tool::debug().report("TOOL-W111", tool::Severity::Warning, "hilo-" + std::to_string(i) + "-fim");
      });
    for (auto& t : threads) t.join();
    if (async) { log.flush(); log.stopAsync(); }
    log.dropSink();
    CHECK(whole == 400 && broken == 0);
  }
}

TEST(easy_layer_and_camera_lens) {
  Host h;
  ToolScriptCtx c = fakeCtx(h);
  tool::detail::Frame f(&c);
  obj("Arma").layer("Na frente");
  CHECK(h.last == "Arma>Na frente");
  obj("Camera").fov(70);
  CHECK(h.speed[0] == 70.f && h.speed[1] == 0.f);
  obj("Camera").zoom(4);
  CHECK(h.speed[0] == 0.f && h.speed[1] == 4.f);
  c.apiVersion = 14u;   // editor antigo: nao chama funcao que nao existe
  obj("Arma").layer("Outra");
  CHECK(h.last == "Arma>Na frente");
}
