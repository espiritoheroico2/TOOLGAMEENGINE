// Camada C++ de script (tool/core/script.hpp): cada membro tem de chamar a funcao certa da ABI C.
#include "test.hpp"
#include "tool/core/script.hpp"
#include "../apps/editor/script_check.hpp"
#include "../apps/editor/script_statics.hpp"
#include "../apps/editor/script_targets.hpp"
#include "tool/ecs/world.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace {

using Log = std::vector<std::string>;

std::string line(const char* fn, const char* t, float a = 0.f, float b = 0.f, float c = 0.f, float d = 0.f) {
  char s[160];
  std::snprintf(s, sizeof s, "%s %s %g %g %g %g", fn, t, a, b, c, d);
  return s;
}
Log& logOf(void* h) { return *static_cast<Log*>(h); }

ToolScriptCtx fakeCtx(Log& log) {
  ToolScriptCtx c{};
  c.apiVersion = TOOL_SCRIPT_API_VERSION;
  c.name = "Eu";
  c.host = &log;
  c.logError = [](void* h, const char*) { logOf(h).push_back("error"); };
  c.sendEvent = [](void* h, const char* t, const char* ev) { logOf(h).push_back(line("send", t) + " " + ev); };
  c.setActive = [](void* h, const char* t, bool on) { logOf(h).push_back(line("active", t, on)); };
  c.destroyObject = [](void* h, const char* t, float s) { logOf(h).push_back(line("destroy", t, s)); };
  c.setPosition = [](void* h, const char* t, float x, float y, float z) { logOf(h).push_back(line("pos", t, x, y, z)); };
  c.setRotation = [](void* h, const char* t, float x, float y, float z) { logOf(h).push_back(line("rot", t, x, y, z)); };
  c.setScale = [](void* h, const char* t, float x, float y, float z) { logOf(h).push_back(line("scale", t, x, y, z)); };
  c.setColor = [](void* h, const char* t, float r, float g, float b) { logOf(h).push_back(line("color", t, r, g, b)); };
  c.setVelocity = [](void* h, const char* t, float x, float y, float z) { logOf(h).push_back(line("vel", t, x, y, z)); };
  c.addImpulse = [](void* h, const char* t, float x, float y, float z) { logOf(h).push_back(line("imp", t, x, y, z)); };
  c.setMotor = [](void* h, const char* t, float v) { logOf(h).push_back(line("motor", t, v)); };
  c.drive = [](void* h, const char* t, float a, float s, float b) { logOf(h).push_back(line("drive", t, a, s, b)); };
  c.setRagdoll = [](void* h, const char* t, bool on) { logOf(h).push_back(line("ragdoll", t, on)); };
  c.fly = [](void* h, const char* t, float a, float p, float r, float y) { logOf(h).push_back(line("fly", t, a, p, r, y)); };
  c.spritePlay = [](void* h, const char* t, const char* clip, bool again) { logOf(h).push_back(line("clip", t, again) + " " + clip); };
  c.spriteSet = [](void* h, const char* t, const char* field, float v) { logOf(h).push_back(line("sprite", t, v) + " " + field); };
  c.spriteClip = [](void*, const char* t) { return std::string(t) == "Heroi" ? "pulo" : ""; };
  c.bodyState = [](void*, const char* t, float v[3], bool* ground, int* kind) {
    if (std::string(t) != "Heroi") return false;
    v[0] = 3.f; v[1] = -2.f; v[2] = 1.f; *ground = true; *kind = 2;
    return true;
  };
  c.hasTag = [](void*, const char* t, const char* tag) { return std::string(t) == "Heroi" && std::string(tag) == "Player"; };
  c.findByTag = [](void*, const char* tag, int i) { return std::string(tag) == "Player" && i == 0 ? "Heroi" : ""; };
  c.varGet = [](void*, const char* n, float d) { return std::string(n) == "moedas" ? 2.f : d; };
  c.setSoundPlaying = [](void* h, const char* t, bool on) { logOf(h).push_back(line("sound", t, on)); };
  c.castPhysics = [](void* h, const ToolCastQuery* q, ToolCastHit* hit) {
    logOf(h).push_back(line(q->draw ? "draw" : "cast", "", static_cast<float>(q->space), static_cast<float>(q->shape), q->size[0], q->maxDistance));
    if (q->maxDistance < 5.f) return false;
    *hit = {};
    hit->distance = 4.f;
    hit->point[0] = q->origin[0] + 4.f;
    hit->normal[0] = -1.f;
    std::snprintf(hit->name, sizeof hit->name, "Parede");
    return true;
  };
  c.varSet = [](void* h, const char* n, float v) { logOf(h).push_back(line("var", n, v)); };
  c.actionState = [](void*, const char* a, float* v, bool* down, bool* pressed, bool* released) {
    if (std::string(a) != "moveX") return false;
    *v = -0.5f; *down = true; *pressed = true; *released = false;
    return true;
  };
  c.touchState = [](void*, int i, float p[2], int* finger, bool* pressed, bool* released) {
    if (i < 0 || i > 1) return false;
    p[0] = 0.25f; p[1] = 0.75f; *finger = i + 3; *pressed = i == 0; *released = i == 1;
    return true;
  };
  c.ragdollLoose = [](void*, const char* t) { return std::string(t) == "Solto"; };
  c.vehicleState = [](void*, const char* t, float* s, float* r, int* g) {
    if (std::string(t) != "Carro") return false;
    *s = 12.f; *r = 3000.f; *g = 3;
    return true;
  };
  return c;
}

}  // namespace

TEST(script_object_calls_the_c_abi) {
  Log log;
  ToolScriptCtx ctx = fakeCtx(log);
  tool::Object self(&ctx), player(&ctx, "Player");
  player.ragdoll.trigger();
  player.ragdoll.enable = false;
  player.body.velocity(1, 2, 3);
  player.body.impulse(4, 5, 6);
  player.joint.motor(90);
  player.vehicle.drive(1, -1, 0.5f);
  player.vehicle.fly(1, 0.5f, -0.5f, -1);
  self.active = false;
  self.position(1, 2, 3);
  self.rotation(4, 5, 6);
  self.color(1, 0, 0);
  self.send("abrir");
  self.destroy();
  self.destroy(2);
  const Log want = {
      line("ragdoll", "Player", 1), line("ragdoll", "Player", 0), line("vel", "Player", 1, 2, 3),
      line("imp", "Player", 4, 5, 6), line("motor", "Player", 90), line("drive", "Player", 1, -1, 0.5f),
      line("fly", "Player", 1, 0.5f, -0.5f, -1), line("active", "Eu", 0), line("pos", "Eu", 1, 2, 3),
      line("rot", "Eu", 4, 5, 6), line("color", "Eu", 1, 0, 0), line("send", "Eu") + " abrir",
      line("destroy", "Eu", 0), line("destroy", "Eu", 2)};
  CHECK(log == want);
}

TEST(script_object_reads_state) {
  Log log;
  ToolScriptCtx ctx = fakeCtx(log);
  tool::Object loose(&ctx, "Solto"), held(&ctx, "Preso"), car(&ctx, "Carro");
  CHECK(loose.ragdoll.enable);
  CHECK(!held.ragdoll.enable);
  CHECK(car.vehicle.speed() == 12.f && car.vehicle.rpm() == 3000.f && car.vehicle.gear() == 3);
  CHECK(held.vehicle.speed() == 0.f && held.vehicle.rpm() == 0.f && held.vehicle.gear() == 0);
  held.ragdoll.enable = loose.ragdoll.enable;   // copiar o valor de outro objeto tem de enviar o comando
  CHECK(log == Log{line("ragdoll", "Preso", 1)});
}

TEST(script_object_keeps_its_own_name) {
  Log log;
  ToolScriptCtx ctx = fakeCtx(log);
  std::string name = "Caixa7";
  tool::Object box(&ctx, name.c_str());
  name = "outro";
  tool::Object copy = box;
  tool::Object other(&ctx, "Outra");
  other = box;
  copy.joint.motor(1);
  other.joint.motor(2);
  CHECK(log == (Log{line("motor", "Caixa7", 1), line("motor", "Caixa7", 2)}));
  log.clear();
  const std::string fits(39, 'a'), tooLong(40, 'a');
  tool::Object ok(&ctx, fits.c_str());
  CHECK(log.empty());
  tool::Object bad(&ctx, tooLong.c_str());
  bad.joint.motor(1);
  CHECK(log == (Log{"error", line("motor", "", 1)}));   // avisa e nao acerta um objeto de nome cortado
}

TEST(script_object_plays_sprite_animations) {
  Log log;
  ToolScriptCtx ctx = fakeCtx(log);
  tool::Object hero(&ctx, "Heroi"), box(&ctx, "Caixa");
  hero.sprite.play("correndo");
  hero.sprite.restart("pulo");
  hero.sprite.flip = true;
  hero.sprite.flipY = false;
  hero.sprite.speed = 1.5f;
  hero.sprite.play(nullptr);
  CHECK(log == (Log{line("clip", "Heroi", 0) + " correndo", line("clip", "Heroi", 1) + " pulo", line("sprite", "Heroi", 1) + " flipX",
                    line("sprite", "Heroi", 0) + " flipY", line("sprite", "Heroi", 1.5f) + " speed"}));
  CHECK(hero.sprite.playing("pulo") && !hero.sprite.playing("correndo") && !box.sprite.playing("pulo"));
}

TEST(abi6_script_ignores_sprite) {
  Log log;
  ToolScriptCtx ctx = fakeCtx(log);
  ctx.apiVersion = 6;
  tool::Object hero(&ctx, "Heroi");
  hero.sprite.play("correndo");
  hero.sprite.flip = true;
  CHECK(!hero.sprite.playing("pulo") && log.empty());
}

TEST(script_reads_velocity_and_ground) {
  Log log;
  ToolScriptCtx ctx = fakeCtx(log);
  tool::Object hero(&ctx, "Heroi"), box(&ctx, "Caixa");
  CHECK(hero.body.velocityX() == 3.f && hero.body.velocityY() == -2.f && hero.body.velocityZ() == 1.f && hero.body.grounded());
  CHECK(box.body.velocityX() == 0.f && box.body.velocityY() == 0.f && !box.body.grounded());
}

TEST(script_uses_tags_and_game_variables) {
  Log log;
  ToolScriptCtx ctx = fakeCtx(log);
  tool::Object self(&ctx);
  int found = 0;
  for (int i = 0; auto o = tool::Object::withTag(&ctx, "Player", i); ++i) found += o.hasTag("Player");
  CHECK(found == 1);
  CHECK(!tool::Object::withTag(&ctx, "Nada") && !self.hasTag("Player"));
  CHECK(self.game.get("moedas") == 2.f && self.game.get("vidas", 3.f) == 3.f);
  self.game.set("vidas", 1);
  self.game.add("moedas", 5);
  CHECK(log == (Log{line("var", "vidas", 1), line("var", "moedas", 7)}));
}

TEST(script_contact_event_names_the_other) {
  CHECK(std::string(tool::entered("enter:Moeda")) == "Moeda" && !tool::left("enter:Moeda"));
  CHECK(std::string(tool::left("exit:Chao")) == "Chao" && !tool::entered("exit:Chao"));
  CHECK(!tool::entered("entrou") && !tool::entered(nullptr) && !tool::left(nullptr));
}

TEST(abi7_script_ignores_contact) {
  Log log;
  ToolScriptCtx ctx = fakeCtx(log);
  ctx.apiVersion = 7;
  tool::Object hero(&ctx, "Heroi");
  hero.game.set("vidas", 1);
  CHECK(!hero.body.grounded() && hero.body.velocityX() == 0.f && !hero.hasTag("Player"));
  CHECK(hero.game.get("moedas", 9.f) == 9.f && !tool::Object::withTag(&ctx, "Player") && log.empty());
}

TEST(script_object_reads_actions_and_touches) {
  Log log;
  ToolScriptCtx ctx = fakeCtx(log);
  tool::Object self(&ctx);
  CHECK(self.input.axis("moveX") == -0.5f && self.input.down("moveX") && self.input.pressed("moveX") && !self.input.released("moveX"));
  CHECK(!self.input.down("nada") && self.input.axis("nada") == 0.f && !self.input.down(nullptr));
  int n = 0;
  for (int i = 0; auto t = self.input.touch(i); ++i) n += t.finger;
  CHECK(n == 7 && self.input.touch().x == 0.25f && self.input.touch().y == 0.75f && self.input.touch(1).released && !self.input.touch(-1));
}

TEST(abi8_script_ignores_input) {
  Log log;
  ToolScriptCtx ctx = fakeCtx(log);
  ctx.apiVersion = 8;
  tool::Object self(&ctx);
  CHECK(!self.input.down("moveX") && self.input.axis("moveX") == 0.f && !self.input.touch());
}

TEST(script_object_never_reads_past_an_old_host) {
  Log log;
  ToolScriptCtx ctx = fakeCtx(log);
  ctx.apiVersion = 4;   // host antigo: os campos novos nao existem na struct dele
  tool::Object car(&ctx, "Carro"), loose(&ctx, "Solto");
  car.vehicle.fly(1, 0, 0, 0);
  CHECK(!loose.ragdoll.enable);
  CHECK(car.vehicle.speed() == 0.f);
  CHECK(log.empty());
}

#if defined(_WIN32)
namespace {
const char* kNewStyle =
    "#include \"tool/core/script.hpp\"\n"
    "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {\n"
    "  tool::Object self(ctx);\n"
    "  tool::Object player(ctx, \"Player\");\n"
    "  if (player.ragdoll.enable) player.ragdoll.enable = false; else player.ragdoll.trigger();\n"
    "  self.vehicle.fly(1.0f, 0.5f, -0.5f, -1.0f);\n"
    "  self.position(self.vehicle.speed(), self.vehicle.rpm(), (float)self.vehicle.gear());\n"
    "}\n";
}

TEST(script_object_new_syntax_passes_the_checker) {
  const auto issues = editor::checkScriptSource(kNewStyle, "Eu");
  for (const auto& i : issues) std::printf("  linha %d: %s\n", i.line, i.msg.c_str());
  CHECK(issues.empty());
}

TEST(script_object_runs_through_the_script_host) {
  using K = editor::ScriptHost::CmdKind;
  editor::ScriptHost host;
  std::string asked;
  host.readLoose = [&](const std::string& n) { asked = n; return false; };
  host.readVehicle = [](const std::string&, float& s, float& r, int& g) { s = 7.f; r = 900.f; g = -1; return true; };
  editor::ScriptHost::Entry en;
  en.name = "Eu"; en.source = kNewStyle;
  host.open({en});
  CHECK(!host.instances().empty() && !host.instances()[0]->failed);
  if (host.instances().empty() || host.instances()[0]->failed) return;
  host.callUpdate(*host.instances()[0], 0.016f);
  CHECK(asked == "Player");
  CHECK(host.cmds.size() == 3);
  if (host.cmds.size() != 3) return;
  CHECK(host.cmds[0].kind == K::Ragdoll && host.cmds[0].a == "Player" && host.cmds[0].v[0] == 1.f);
  const auto& f = host.cmds[1];
  CHECK(f.kind == K::Fly && f.v[0] == 1.f && f.v[1] == 0.5f && f.v[2] == -0.5f && f.v[3] == -1.f);
  const auto& p = host.cmds[2];
  CHECK(p.kind == K::SetPos && p.v[0] == 7.f && p.v[1] == 900.f && p.v[2] == -1.f);
}
#endif

// Alvo do proprio objeto: indice+geracao, nao o nome (nomes repetidos sao comuns: duplicar mantem o nome).
namespace {
struct TName { char text[40]; };

tool::Entity named(tool::World& w, const char* n) {
  const tool::Entity e = w.create();
  TName t{};
  std::snprintf(t.text, sizeof t.text, "%s", n);
  w.add<TName>(e, t);
  return e;
}
tool::Entity target(tool::World& w, const std::string& n, const editor::ScriptFound& found = {}) {
  editor::ScriptNameIndex<TName, tool::Entity> index;
  return editor::findScriptTarget<TName, tool::Entity>(w, n, found, index);
}
}  // namespace

TEST(script_target_by_name_is_a_const_read) {
  tool::World w;
  const tool::Entity first = named(w, "Enemy");
  named(w, "Enemy");
  const auto epoch = w.epochOf<TName>();
  CHECK(target(w, "Enemy") == first);
  CHECK(w.epochOf<TName>() == epoch);   // Hierarchy e Inspector usam esta versao como chave
  CHECK(!w.alive(target(w, "Nada")));
}

TEST(script_name_index_follows_the_scene) {
  tool::World w;
  editor::ScriptNameIndex<TName, tool::Entity> index;
  const tool::Entity a = named(w, "Enemy"), b = named(w, "Enemy");
  CHECK(index.find(w, "Enemy") == a);
  w.setDormant(a, true);
  CHECK(index.find(w, "Enemy") == b);
  w.setDormant(a, false);
  CHECK(index.find(w, "Enemy") == a);
  std::snprintf(w.get<TName>(a)->text, 40, "Boss");
  CHECK(index.find(w, "Boss") == a && index.find(w, "Enemy") == b);
  w.destroy(b);
  CHECK(!w.alive(index.find(w, "Enemy")));
  const tool::Entity c = named(w, "Enemy");
  CHECK(index.find(w, "Enemy") == c);
}

TEST(script_state_is_one_per_object) {
  struct Life { float hp = 30.f; };
  ToolScriptCtx a{}, b{}, other{};
  a.entityIndex = 1; b.entityIndex = 2; other.entityIndex = 257;   // 257 & 255 == 1: no array dos exemplos antigos os dois dividiam a vida
  a.entityGen = b.entityGen = other.entityGen = 1;
  tool::state<Life>(&a).hp -= 10.f;
  CHECK(tool::state<Life>(&a).hp == 20.f && tool::state<Life>(&b).hp == 30.f && tool::state<Life>(&other).hp == 30.f);
  a.entityGen = 2;   // outro objeto no lugar do apagado
  CHECK(tool::state<Life>(&a).hp == 30.f);
}

TEST(script_static_that_changes_is_found) {
  int line = 0;
  CHECK(editor::sharedStatic("#include <x>\n  static float vida = 3.0f;\n", line) == "vida" && line == 2);
  CHECK(editor::sharedStatic("static Look look[256];", line) == "look");
  CHECK(editor::sharedStatic("static const float k = 1;\nstatic constexpr int n = 2;\nstatic void anda(int x) {\n}\n// static int z = 1;\n", line).empty() && line == 0);
}

TEST(script_target_reuses_what_the_check_found) {
  tool::World w;
  const tool::Entity first = named(w, "Enemy"), second = named(w, "Enemy");
  const editor::ScriptFound found{{"Enemy", {second.index, second.generation}}};
  CHECK(target(w, "Enemy", found) == second);   // valido: nao varre de novo
  std::snprintf(w.get<TName>(second)->text, 40, "Boss");
  CHECK(target(w, "Enemy", found) == first);    // renomeado: volta a procurar
  std::snprintf(w.get<TName>(second)->text, 40, "Enemy");
  w.setDormant(second, true);
  CHECK(target(w, "Enemy", found) == first);    // apagado no editor (dormente)
  w.destroy(second);
  CHECK(target(w, "Enemy", found) == first);    // destruido
}

#if defined(_WIN32)
namespace {
const char* kSelf =
    "#include \"tool/core/script.hpp\"\n"
    "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {\n"
    "  tool::Object self(ctx);\n"
    "  self.destroy();\n"
    "  self.position(1.0f, 2.0f, 3.0f);\n"
    "  self.body.impulse(0.0f, 1.0f, 0.0f);\n"
    "  ctx->destroyObject(ctx->host, ctx->name, 2.0f);\n"
    "  tool::Object(ctx, ctx->name).send(\"oi\");\n"
    "  tool::Object(ctx, \"Enemy\").joint.motor(1.0f);\n"
    "  ctx->spawnCopy(ctx->host, ctx->name, 0, 0);\n"
    "}\n";
}

// BUG-021 e BUG-023: a copia pedida neste quadro aceita comando; nome errado em destroy e em spawn avisa e nao vira comando.
TEST(script_commands_reach_the_copy_and_wrong_names_stop) {
  editor::ScriptHost host;
  host.exists = [](const std::string& n) { return n == "Bala"; };
  editor::ScriptHost::Entry en;
  en.name = "Torre";
  en.source =
      "#include \"tool/core/script.hpp\"\n"
      "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {\n"
      "  ctx->spawnCopy(ctx->host, \"Bala\", \"Tiro\", 0);\n"
      "  tool::Object(ctx, \"Tiro\").body.velocity(0.0f, 0.0f, -20.0f);\n"
      "  ctx->spawnCopy(ctx->host, \"Bla\", \"Outro\", 0);\n"
      "  ctx->destroyObject(ctx->host, \"Inimgo\", 0.0f);\n"
      "}\n";
  host.open({en});
  CHECK(!host.instances().empty() && !host.instances()[0]->failed);
  if (host.instances().empty() || host.instances()[0]->failed) return;
  host.callUpdate(*host.instances()[0], 0.016f);
  CHECK(host.cmds.size() == 2);
  if (host.cmds.size() != 2) return;
  CHECK(host.cmds[0].b == "Tiro" && host.cmds[1].a == "Tiro" && host.cmds[1].v[2] == -20.f);
}

TEST(script_self_commands_hit_itself_among_equal_names) {
  tool::World w;
  const tool::Entity first = named(w, "Enemy"), second = named(w, "Enemy");
  editor::ScriptHost host;
  host.exists = [&](const std::string& n) { return w.alive(target(w, n)); };
  editor::ScriptHost::Entry en;
  en.entity = second.index; en.gen = second.generation; en.name = "Enemy"; en.source = kSelf;
  host.open({en});
  CHECK(!host.instances().empty() && !host.instances()[0]->failed);
  if (host.instances().empty() || host.instances()[0]->failed) return;
  host.callUpdate(*host.instances()[0], 0.016f);
  CHECK(host.cmds.size() == 7);
  if (host.cmds.size() != 7) return;
  for (int i : {0, 1, 2, 3, 4, 6}) CHECK(target(w, host.cmds[i].a) == second);
  CHECK(host.cmds[5].a == "Enemy" && target(w, host.cmds[5].a) == first);   // pelo nome: como sempre
  CHECK(host.cmds[6].b == "Enemy#1");                                       // nome da copia como antes
  CHECK(host.labelOf(host.cmds[0].a) == "Enemy");                           // avisos mostram o nome
  CHECK(host.labelOf("Porta") == "Porta");
  w.destroy(second);
  CHECK(!w.alive(target(w, host.cmds[0].a)));   // destruido: nao cai no outro "Enemy"
}
#endif

TEST(script_targets_hash_and_id_prefix) {
  tool::World w;
  const tool::Entity zero = named(w, "Zero");
  const tool::Entity boss = named(w, "#boss");
  const std::string refHash = "#" + std::to_string(zero.index);
  const std::string refId = "id:" + std::to_string(zero.index);
  CHECK(target(w, refHash) == zero);
  CHECK(target(w, refId) == zero);
  CHECK(target(w, "#boss") == boss);
  CHECK(!w.alive(target(w, "#9999")));
  w.setDormant(zero, true);
  CHECK(!w.alive(target(w, refHash)));
  CHECK(!w.alive(target(w, refId)));
}

TEST(script_object_scale_calls_abi_v11) {
  Log log;
  ToolScriptCtx ctx = fakeCtx(log);
  tool::Object self(&ctx);
  self.scale(2.f, 3.f, 4.f);
  CHECK(log == Log{line("scale", "Eu", 2.f, 3.f, 4.f)});
  log.clear();
  ctx.apiVersion = 10u;
  self.scale(5.f, 6.f, 7.f);
  CHECK(log.empty());
}

TEST(script_object_sound_and_casts_v12) {
  Log log;
  ToolScriptCtx ctx = fakeCtx(log);
  ctx.pos[0] = 1.f;
  tool::Object self(&ctx), radio(&ctx, "Radio");
  self.sound.play();
  radio.sound.stop();
  self.sound.playFile("Assets/tiro.wav");
  CHECK(log == (Log{line("sound", "Eu", 1), line("sound", "Radio", 0), line("sound", "Assets/tiro.wav", 1)}));
  log.clear();
  const tool::CastHit hit = self.physics.raycast(ctx.pos, {1, 0, 0}, 10);
  CHECK(hit && hit.distance == 4.f && hit.point.x == 5.f && hit.normal.x == -1.f && std::string(hit.name) == "Parede");
  CHECK(!self.physics.sphereCast(ctx.pos, 0.5f, {1, 0, 0}, 2));
  self.physics.boxCast(ctx.pos, {0.25f, 1, 1}, {0, 45, 0}, {1, 0, 0}, 10);
  self.physics2D.raycast(ctx.pos, {1, 0}, 10);
  self.physics2D.circleCast(ctx.pos, 0.5f, {1, 0}, 10);
  self.physics2D.debug().boxCast(ctx.pos, {0.25f, 1}, 30, {1, 0}, 10);
  CHECK(log == (Log{line("cast", "", 3, 0, 0, 10), line("cast", "", 3, 1, 0.5f, 2), line("cast", "", 3, 2, 0.25f, 10),
                    line("cast", "", 2, 0, 0, 10), line("cast", "", 2, 1, 0.5f, 10), line("draw", "", 2, 2, 0.25f, 10)}));
  log.clear();
  ctx.apiVersion = 11u;   // editor antigo: nao chama funcao que nao existe
  self.sound.play();
  CHECK(!self.physics.raycast(ctx.pos, {1, 0, 0}, 10) && log.empty());
}
