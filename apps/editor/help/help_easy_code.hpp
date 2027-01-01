// Exemplos da categoria "Easy scripting" da Ajuda. Cada um e um script inteiro: serve para os dois idiomas,
// o botao Copiar entrega algo que funciona, e o selftest play compila todos.
#pragma once

namespace editor::easy_code {

#define EASY_CODE(name, body) inline constexpr const char* name = "```\n#include \"tool/core/easy.hpp\"\n" body "```\n"

EASY_CODE(kFirst, R"H(ON_START {
  print("Hello from", me.pos());
}

ON_UPDATE(dt) {
  me.x += moveX() * 5 * dt;
  me.z -= moveY() * 5 * dt;
}
)H");
EASY_CODE(kSkeleton, R"H(ON_START {
}

ON_UPDATE(dt) {
}

ON_EVENT(ev) {
}
)H");
EASY_CODE(kMove, R"H(ON_UPDATE(dt) {
  me.x += moveX() * 5 * dt;
  me.z -= moveY() * 5 * dt;
}
)H");
EASY_CODE(kBody, R"H(ON_UPDATE(dt) {
  me.body.move(moveX() * 6, -moveY() * 6);
  if (pressed("jump") && me.body.grounded()) me.body.jump(7);
}
)H");
EASY_CODE(kBodyPush, R"H(ON_START {
  me.body.impulse(0, 5, -20);
}

ON_UPDATE(dt) {
  if (me.body.velocityY() < -20) print("Falling fast");
}
)H");
EASY_CODE(kGoTo, R"H(ON_UPDATE(dt) {
  me.x = moveTowards(me.x, 10, 3 * dt);
}
)H");
EASY_CODE(kInput, R"H(ON_UPDATE(dt) {
  if (pressed("jump")) print("jump: this frame only");
  if (held("fire")) print("fire: while it is down");
  if (released("fire")) print("fire: let go now");
  if (key("Shift")) print("Shift is down");
}
)H");
EASY_CODE(kMouse, R"H(struct Look { float turn = 0; };

ON_UPDATE(dt) {
  Look& look = my<Look>();
  look.turn -= mouseX() * 0.2f;
  me.rotation(0, look.turn, 0);
}
)H");
EASY_CODE(kTouch, R"H(ON_UPDATE(dt) {
  if (auto t = tapped()) print("Tap at", t.x, t.y);
}
)H");
EASY_CODE(kObjects, R"H(ON_START {
  Object door = obj("Door");
  if (!door.exists()) { print("There is no Door in this scene"); return; }
  door.position(0, 3, 0);
  door.color(1, 0.2f, 0.2f);
  obj("Lamp").active = false;
}
)H");
EASY_CODE(kTagged, R"H(ON_UPDATE(dt) {
  float alive = 0;
  for (Object enemy : tagged("Enemy")) {
    alive += 1;
    if (enemy.pos().y < -20) enemy.destroy();
  }
  game("enemies") = alive;
}
)H");
EASY_CODE(kSpawn, R"H(ON_START {
  for (int i = 0; i < 20; ++i) spawn("Enemy", {random(-8, 8), 0, random(-8, 8)});
}
)H");
EASY_CODE(kChild, R"H(ON_EVENT(ev) {
  if (ev == "hit") me.child("Shield").color(1, 0, 0);
}
)H");
EASY_CODE(kReticle, R"H(ON_UPDATE(dt) {
  if (pressed("rifle")) setReticle("Hud", "Aim", "Rifle");
  if (pressed("pistol")) setReticle("Hud", "Aim", "Pistol");
  if (pressed("fire")) reticleShot("Hud", "Aim");
  aimReticle("Hud", "Aim", held("aim"));
}
)H");
EASY_CODE(kLook, R"H(ON_UPDATE(dt) {
  me.material("roughness", 0.2f);
  if (pressed("jump")) me.color(random(0, 1), random(0, 1), random(0, 1));
}
)H");
EASY_CODE(kEvents, R"H(ON_EVENT(ev) {
  if (ev == "open") me.y += 3;
  if (ev == "close") me.y -= 3;
}
)H");
EASY_CODE(kSend, R"H(ON_UPDATE(dt) {
  if (pressed("fire")) obj("Door").send("open");
  if (pressed("jump")) emit("alarm");
}
)H");
EASY_CODE(kTouching, R"H(ON_EVENT(ev) {
  if (const char* who = entered(ev.text)) print(who, "touched me");
  if (const char* who = left(ev.text)) print(who, "went away");
}
)H");
EASY_CODE(kGameVars, R"H(ON_START {
  game("score") = 0;
}

ON_EVENT(ev) {
  if (ev == "coin") game("score") += 10;
  if (game("score") >= 100) show("Victory");
}
)H");
EASY_CODE(kMyVars, R"H(struct Enemy {
  float life = 3;
  bool awake = false;
};

ON_EVENT(ev) {
  Enemy& e = my<Enemy>();
  if (ev == "hit") e.life -= 1;
  if (e.life <= 0) me.destroy();
}
)H");
EASY_CODE(kAhead, R"H(ON_UPDATE(dt) {
  Hit hit = me.lookAhead(5);
  if (hit.is("Player")) hit.other.send("seen");
  else if (hit) print("Something ahead at", hit.distance, "m");
}
)H");
EASY_CODE(kCasts, R"H(ON_UPDATE(dt) {
  if (auto floor = me.physics.raycast(me.pos(), {0, -1, 0}, 2)) print("Floor:", floor.name);
  if (me.physics.sphereCast(me.pos(), 0.5f, {1, 0, 0}, 3)) print("Wall on the right");
}
)H");
EASY_CODE(kCooldown, R"H(ON_UPDATE(dt) {
  if (held("fire") && cooldown("shot", 0.3f)) {
    play("shot");
    Hit hit = me.lookAhead(50);
    if (hit) hit.other.send("hit");
  }
}
)H");
EASY_CODE(kTimer, R"H(struct Bomb { Timer fuse; };

ON_START {
  my<Bomb>().fuse.start(3);
}

ON_UPDATE(dt) {
  if (my<Bomb>().fuse.done()) {
    play("boom");
    me.destroy();
  }
}
)H");
EASY_CODE(kRandom, R"H(ON_START {
  me.x = random(-10, 10);
  me.z = random(-10, 10);
}
)H");
EASY_CODE(kCanvas, R"H(ON_START {
  hide("GameOver");
  show("Hud");
  text("Hud", "Title", "Get ready!");
}

ON_EVENT(ev) {
  if (ev == "player_died") show("GameOver");
}
)H");
EASY_CODE(kSound, R"H(ON_EVENT(ev) {
  if (ev == "explode") {
    play("boom");
    particles("Smoke");
  }
  if (ev == "calm") particles("Smoke", false);
}
)H");
EASY_CODE(kScope, R"H(ON_START {
  obj("Rifle").layer("Weapon");
}

ON_UPDATE(dt) {
  Object eye = obj("Main Camera");
  if (pressed("Mouse2")) eye.zoom(4);
  if (released("Mouse2")) eye.zoom(1);
}
)H");
EASY_CODE(kSprite, R"H(ON_UPDATE(dt) {
  const float side = moveX();
  me.x += side * 5 * dt;
  if (side != 0) me.sprite.flip = side < 0;
  me.sprite.play(side != 0 ? "run" : "idle");
}
)H");
EASY_CODE(kCar, R"H(ON_UPDATE(dt) {
  me.vehicle.drive(moveY(), moveX(), key("Space") ? 1.0f : 0.0f);
  game("speed") = me.vehicle.speed() * 3.6f;
}
)H");
EASY_CODE(kRagdoll, R"H(ON_EVENT(ev) {
  if (ev == "die") me.ragdoll.trigger();
  if (ev == "stand_up") me.ragdoll.enable = false;
}
)H");
EASY_CODE(kScene, R"H(ON_EVENT(ev) {
  if (ev == "start_game") changeSceneOnLoad("Level1");
  if (ev == "credits") changeSceneOnLoad("Credits", {.fade = Black});
}
)H");
EASY_CODE(kSceneWait, R"H(ON_START {
  loadScene("Level2");
}

ON_UPDATE(dt) {
  game("loading") = sceneProgress() * 100;
  if (sceneReady() && pressed("jump")) changeSceneOnLoad();
}
)H");
EASY_CODE(kPlayer, R"H(ON_START {
  game("life") = 3;
}

ON_UPDATE(dt) {
  me.body.move(moveX() * 6, -moveY() * 6);
  if (pressed("jump") && me.body.grounded()) {
    me.body.jump(7);
    play("jump");
  }
}

ON_EVENT(ev) {
  if (!(ev == "hurt") || game("life") <= 0 || !cooldown("hurt", 1)) return;
  game("life") -= 1;
  if (game("life") <= 0) emit("player_died");
}
)H");
EASY_CODE(kCoin, R"H(ON_EVENT(ev) {
  const char* who = entered(ev.text);
  if (!who || !obj(who).hasTag("Player")) return;
  game("score") += 10;
  play("coin");
  me.destroy();
}
)H");
EASY_CODE(kChase, R"H(ON_UPDATE(dt) {
  Object player = obj("Player");
  if (!player.exists()) return;
  const Point p = player.pos();
  const float dx = p.x - me.x, dz = p.z - me.z;
  const float dist = sqrtf(dx * dx + dz * dz);
  if (dist < 12 && dist > 1.5f) {
    me.x += dx / dist * 2 * dt;
    me.z += dz / dist * 2 * dt;
  }
  if (dist <= 1.5f && cooldown("bite", 1)) player.send("hurt");
}
)H");
EASY_CODE(kDoor, R"H(struct Door { float closed = 0; };

ON_START {
  my<Door>().closed = me.y;
}

ON_UPDATE(dt) {
  const Point p = obj("Player").pos();
  const bool close = fabsf(p.x - me.x) < 3 && fabsf(p.z - me.z) < 3;
  const float goal = my<Door>().closed + (close ? 3.0f : 0.0f);
  me.y = moveTowards(me.y, goal, 4 * dt);
}
)H");
EASY_CODE(kCountdown, R"H(ON_START {
  game("time") = 60;
}

ON_UPDATE(dt) {
  if (game("time") <= 0) return;
  game("time") -= dt;
  if (game("time") <= 0) emit("time_over");
}
)H");

#undef EASY_CODE

}  // namespace editor::easy_code
