// Exemplos de codigo da ajuda. Cada um existe UMA vez e vale para ingles e portugues; so a prosa muda.
// As cercas ``` ficam dentro do texto: o leitor da Help e o selftest procuram por elas.
#pragma once
#include "help_types.hpp"

namespace editor {

static const char* const kHelpSample01 = R"H(```
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  ctx->rot[1] += 45.0f * dt;
  if (ctx->keyPressed(ctx->host, "Space")) ctx->sendEvent(ctx->host, "Door", "open");
}
```)H";
static const char* const kHelpSample02 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  ctx->pos[1] = 1.0f + std::sin(static_cast<float>(ctx->timeNow)) * 0.5f;  // go up and down
  ctx->rot[1] += 45.0f * dt;                                              // spin 45 degrees per second (Y axis)
}
```)H";
static const char* const kHelpSample03 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  const float r = ctx->rot[1] * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r);   // object's forward
  const float rx = std::cos(r),  rz = -std::sin(r);   // object's right
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(ctx->host, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(ctx->host, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(ctx->host, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(ctx->host, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
}
```)H";
static const char* const kHelpSample04 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

// Yaw and pitch are kept per object (see the note about entityIndex below).
struct Look { float yaw = 0.0f, pitch = 0.0f; };
static Look look[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Look& L = look[ctx->entityIndex & 255];
  L.yaw -= ctx->mouseDx * 0.2f;                                         // moving the mouse sideways turns
  L.pitch -= ctx->mouseDy * 0.2f;                                       // moving the mouse up looks up
  if (L.pitch > 80.0f) L.pitch = 80.0f;
  if (L.pitch < -80.0f) L.pitch = -80.0f;
  ctx->rot[1] = L.yaw;
  const float r = L.yaw * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r), rx = std::cos(r), rz = -std::sin(r);
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(ctx->host, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(ctx->host, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(ctx->host, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(ctx->host, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
  ctx->setPosition(ctx->host, "Camera", ctx->pos[0], ctx->pos[1] + 1.6f, ctx->pos[2]);  // eyes 1.6 m above the ground
  ctx->setRotation(ctx->host, "Camera", L.pitch, L.yaw, 0.0f);
}
```)H";
static const char* const kHelpSample05 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

struct Orbit { float yaw = 0.0f; };
static Orbit orbit[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Orbit& O = orbit[ctx->entityIndex & 255];
  O.yaw -= ctx->mouseDx * 0.3f;                          // dragging the mouse orbits the camera
  ctx->rot[1] = O.yaw;
  const float r = O.yaw * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r), rx = std::cos(r), rz = -std::sin(r);
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(ctx->host, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(ctx->host, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(ctx->host, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(ctx->host, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
  const float d = 4.0f, alt = 1.8f;                      // camera distance and height
  ctx->setPosition(ctx->host, "Camera", ctx->pos[0] - fx * d, ctx->pos[1] + alt, ctx->pos[2] - fz * d);
  ctx->setRotation(ctx->host, "Camera", -15.0f, O.yaw, 0.0f);  // looks slightly down at the player
}
```)H";
static const char* const kHelpSample06 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cstdio>

static int shots = 0;

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (!ctx->keyPressed(ctx->host, "F")) return;
  char name[64];
  std::snprintf(name, sizeof name, "Bala_%d", ++shots);       // unique name for each copy
  const float p[3] = {ctx->pos[0], ctx->pos[1] + 1.0f, ctx->pos[2]};
  ctx->spawnCopy(ctx->host, "Bala", name, p);                 // copy of the object "Bala"
  ctx->setRotation(ctx->host, name, 0.0f, ctx->rot[1], 0.0f); // same direction as the player
  ctx->destroyObject(ctx->host, name, 3.0f);                  // the copy is removed after 3 s
}
```)H";
static const char* const kHelpSample07 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (std::strncmp(ctx->name, "Bala_", 5) != 0) return;      // the model "Bala" stays still
  const float r = ctx->rot[1] * 3.14159265f / 180.0f, v = 25.0f * dt;
  ctx->pos[0] -= std::sin(r) * v;
  ctx->pos[2] -= std::cos(r) * v;
  float a[3];
  if (ctx->lookupPos(ctx->host, "Alvo", a)) {
    const float dx = a[0] - ctx->pos[0], dy = a[1] - ctx->pos[1], dz = a[2] - ctx->pos[2];
    if (dx * dx + dy * dy + dz * dz < 0.25f) {
      ctx->sendEvent(ctx->host, "Alvo", "acertado");          // tell the target
      ctx->destroyObject(ctx->host, ctx->name, 0.0f);         // the bullet disappears
    }
  }
}
```)H";
static const char* const kHelpSample08 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "acertado") == 0) {
    ctx->setColor(ctx->host, ctx->name, 1.0f, 0.0f, 0.0f);
    ctx->logInfo(ctx->host, "hit the target!");
  }
}
```)H";
static const char* const kHelpSample09 = R"H(```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const int i = static_cast<int>(ctx->timeNow * 2.0) % 3;
  if (i == 0) ctx->setColor(ctx->host, ctx->name, 1.0f, 0.2f, 0.2f);
  else if (i == 1) ctx->setColor(ctx->host, ctx->name, 0.2f, 1.0f, 0.2f);
  else ctx->setColor(ctx->host, ctx->name, 0.2f, 0.4f, 1.0f);
}
```)H";
static const char* const kHelpSample10 = R"H(```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (ctx->keyPressed(ctx->host, "E")) {
    ctx->sendEvent(ctx->host, "Porta", "abrir");
    ctx->sendEvent(ctx->host, "Guarda", "alerta");
  }
}
```)H";
static const char* const kHelpSample11 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "abrir") == 0) {
    ctx->setColor(ctx->host, ctx->name, 0.2f, 1.0f, 0.2f);
    ctx->logInfo(ctx->host, "open event received");
  }
}
```)H";
static const char* const kHelpSample12 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  float a[3];
  if (!ctx->lookupPos(ctx->host, "Alvo", a)) return;      // false if the object does not exist
  const float dx = a[0] - ctx->pos[0], dz = a[2] - ctx->pos[2];
  const float d = std::sqrt(dx * dx + dz * dz);
  if (d > 0.1f) { ctx->pos[0] += dx / d * 2.0f * dt; ctx->pos[2] += dz / d * 2.0f * dt; }
}
```)H";
static const char* const kHelpSample13 = R"H(```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  const float p[3] = {0.0f, 2.0f, 0.0f};
  ctx->spawnCopy(ctx->host, "Bala", "Bala_teste", p);      // copy of "Bala", named Bala_teste
  ctx->destroyObject(ctx->host, "Bala_teste", 2.0f);       // removes the copy after 2 s
}
```)H";
static const char* const kHelpSample14 = R"H(```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (ctx->keyPressed(ctx->host, "1")) ctx->setActive(ctx->host, "Inimigo 3", false);
  if (ctx->keyPressed(ctx->host, "2")) ctx->setActive(ctx->host, "Inimigo 3", true);
}
```)H";
static const char* const kHelpSample15 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float height = std::fabs(std::sin(static_cast<float>(ctx->timeNow) * 3.0f)) * 2.0f;  // never negative
  ctx->pos[1] = 0.5f + height;                             // 0.5 m base + bounce height
}
```)H";
static const char* const kHelpSample16 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float a = static_cast<float>(ctx->timeNow) * 0.8f, radius = 3.0f;   // center is (0, 0, 0)
  ctx->pos[0] = std::cos(a) * radius;
  ctx->pos[2] = std::sin(a) * radius;
  ctx->rot[1] = (1.5707963f - a) * 180.0f / 3.14159265f;  // always turns toward the center
}
```)H";
static const char* const kHelpSample17 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  float t[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", t)) return;   // no target: do nothing
  const float k = std::fmin(1.0f, 3.0f * dt);             // fraction of the gap closed this frame
  for (int i = 0; i < 3; i++) ctx->pos[i] += (t[i] - ctx->pos[i]) * k;
}
```)H";
static const char* const kHelpSample18 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float f = (static_cast<float>(std::sin(ctx->timeNow * 4.0)) + 1.0f) * 0.5f;  // 0 to 1 and back
  ctx->setColor(ctx->host, ctx->name, f, 0.2f, 1.0f - f);
}
```)H";
static const char* const kHelpSample19 = R"H(```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const bool on = (static_cast<int>(ctx->timeNow * 2.0) % 2) == 0;   // switches every 0.5 s
  ctx->scale[1] = on ? 1.0f : 0.05f;                                 // 5% of the height is almost invisible
}
```)H";
static const char* const kHelpSample20 = R"H(```
#include "tool/core/native_script_api.hpp"
struct Toggle { bool on = true; };
static Toggle toggle[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Toggle& T = toggle[ctx->entityIndex & 255];
  if (ctx->keyPressed(ctx->host, "Space")) {               // only on the frame the key goes down
    T.on = !T.on;
    const float v = T.on ? 1.0f : 0.1f;                    // white when on, dark gray when off
    ctx->setColor(ctx->host, ctx->name, v, v, v);
  }
}
```)H";
static const char* const kHelpSample21 = R"H(```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (!ctx->keyDown(ctx->host, "Shift")) return;          // only while Shift is held
  ctx->rot[1] += ctx->mouseDx * 0.5f;                     // horizontal drag spins on Y
  ctx->rot[0] += ctx->mouseDy * 0.5f;                     // vertical drag tilts on X
}
```)H";
static const char* const kHelpSample22 = R"H(```
#include "tool/core/native_script_api.hpp"
struct Countdown { float left = 10.0f; };
static Countdown countdown[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  countdown[ctx->entityIndex & 255].left = 10.0f;          // restart on every Play
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Countdown& C = countdown[ctx->entityIndex & 255];
  if (C.left <= 0.0f) return;                              // already finished
  C.left -= dt;                                            // subtract the frame time
  if (C.left <= 0.0f) {
    ctx->logInfo(ctx->host, "Time is up!");
    ctx->sendEvent(ctx->host, "Jogador", "tempo");
  }
}
```)H";
static const char* const kHelpSample23 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cstdio>

struct Spawner { double next = 0.0; int count = 0; };
static Spawner spawner[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  spawner[ctx->entityIndex & 255] = Spawner{};
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Spawner& S = spawner[ctx->entityIndex & 255];
  if (ctx->timeNow < S.next) return;                       // not time yet
  S.next = ctx->timeNow + 2.0;                             // next copy in 2 seconds
  char name[64];
  std::snprintf(name, sizeof name, "Coin_%u_%d", ctx->entityIndex, ++S.count);
  const float p[3] = {ctx->pos[0], 1.0f, ctx->pos[2]};
  ctx->spawnCopy(ctx->host, "Moeda", name, p);
  ctx->destroyObject(ctx->host, name, 3.0f);               // the copy is removed after 3 s
}
```)H";
static const char* const kHelpSample24 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cstring>

struct Points { int value = 0; };
static Points points[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  Points& P = points[ctx->entityIndex & 255];
  if (std::strcmp(name, "moeda") == 0) {                   // sent by a coin
    P.value += 1;
    ctx->logInfo(ctx->host, "coin collected");
  }
  if (std::strcmp(name, "reset") == 0) P.value = 0;        // another event resets the count
}
```)H";
static const char* const kHelpSample25 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const float dx = p[0] - ctx->pos[0], dy = p[1] - ctx->pos[1], dz = p[2] - ctx->pos[2];
  if (std::sqrt(dx * dx + dy * dy + dz * dz) < 1.5f) {     // close enough to pick it up
    ctx->sendEvent(ctx->host, "Jogador", "moeda");         // the player's script gets the event
    ctx->destroyObject(ctx->host, ctx->name, 0.0f);        // the coin disappears
  }
}
```)H";
static const char* const kHelpSample26 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

static const float waypoints[4][3] = {{-3, 0, 0}, {3, 0, 0}, {3, 0, 3}, {-3, 0, 3}};
struct Patrol { int target = 0; };
static Patrol patrol[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Patrol& P = patrol[ctx->entityIndex & 255];
  const float* w = waypoints[P.target];
  const float dx = w[0] - ctx->pos[0], dy = w[1] - ctx->pos[1], dz = w[2] - ctx->pos[2];
  const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
  if (d < 0.1f) { P.target = (P.target + 1) % 4; return; }  // arrived: next waypoint
  const float step = std::fmin(d, 2.0f * dt);               // do not overshoot
  ctx->pos[0] += dx / d * step;
  ctx->pos[1] += dy / d * step;
  ctx->pos[2] += dz / d * step;
}
```)H";
static const char* const kHelpSample27 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float s = 1.0f + static_cast<float>(std::sin(ctx->timeNow * 6.0)) * 0.15f;  // grows and shrinks by 15%
  ctx->scale[0] = ctx->scale[1] = ctx->scale[2] = s;
}
```)H";
static const char* const kHelpSample28 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static float wrapf(float v, float lo, float hi) {
  const float t = hi - lo;
  float m = std::fmod(v - lo, t);
  if (m < 0.0f) m += t;
  return m + lo;
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  ctx->pos[0] = clampf(ctx->pos[0], -5.0f, 5.0f);          // stays inside -5 .. 5 on X
  ctx->pos[2] = wrapf(ctx->pos[2] + 2.0f * dt, -5.0f, 5.0f);  // walks forever on Z, back on the other side
}
```)H";
static const char* const kHelpSample29 = R"H(```
#include "tool/core/native_script_api.hpp"
struct Zig { float dir = 1.0f, x = 0.0f, z = 0.0f; };
static Zig zig[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Zig& Z = zig[ctx->entityIndex & 255];
  Z.x += Z.dir * 3.0f * dt;
  if (Z.x > 3.0f) { Z.x = 3.0f; Z.dir = -1.0f; Z.z += 1.0f; }   // right side: turn back, step forward on Z
  if (Z.x < -3.0f) { Z.x = -3.0f; Z.dir = 1.0f; Z.z += 1.0f; }  // left side: turn back, step forward on Z
  ctx->pos[0] = Z.x;
  ctx->pos[2] = Z.z;
}
```)H";
static const char* const kHelpSample30 = R"H(```
#include "tool/core/native_script_api.hpp"
enum class Phase { Idle, Move, Return };
struct Machine { Phase phase = Phase::Idle; float timer = 0.0f; };
static Machine machine[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  machine[ctx->entityIndex & 255] = Machine{};
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Machine& M = machine[ctx->entityIndex & 255];
  M.timer += dt;
  if (M.phase == Phase::Idle && M.timer > 1.0f) { M.phase = Phase::Move; M.timer = 0.0f; }   // wait 1 s, then go
  else if (M.phase == Phase::Move) {
    ctx->pos[0] += 2.0f * dt;
    if (ctx->pos[0] > 3.0f) { M.phase = Phase::Return; M.timer = 0.0f; }                     // far enough: come back
  } else if (M.phase == Phase::Return) {
    ctx->pos[0] -= 2.0f * dt;
    if (ctx->pos[0] <= 0.0f) { ctx->pos[0] = 0.0f; M.phase = Phase::Idle; M.timer = 0.0f; }  // home: rest again
  }
}
```)H";
static const char* const kHelpSample31 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cstdio>

struct Logger { int last = -1; };
static Logger logger[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Logger& L = logger[ctx->entityIndex & 255];
  const int sec = static_cast<int>(ctx->timeNow);          // whole seconds since Play
  if (sec == L.last) return;                               // same second as before: stay quiet
  L.last = sec;
  char msg[128];
  std::snprintf(msg, sizeof msg, "%s has been running for %d s", ctx->name, sec);
  ctx->logInfo(ctx->host, msg);
}
```)H";
static const char* const kHelpSample32 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const float dx = p[0] - ctx->pos[0], dz = p[2] - ctx->pos[2];
  const bool near = std::sqrt(dx * dx + dz * dz) < 2.0f;   // horizontal distance under 2 m
  ctx->setActive(ctx->host, "Dica", near);                 // show the hint only when near
}
```)H";
static const char* const kHelpSample33 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float t[3];
  if (!ctx->lookupPos(ctx->host, "Alvo", t)) return;
  const float dx = t[0] - ctx->pos[0], dz = t[2] - ctx->pos[2];
  ctx->rot[1] = std::atan2(-dx, -dz) * 180.0f / 3.14159265f;  // the front is (-sin, -cos) of the yaw
}
```)H";
static const char* const kHelpSample34 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstdio>

struct Warn { bool warned = false; };
static Warn warn[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Warn& W = warn[ctx->entityIndex & 255];
  float t[3];
  if (!ctx->lookupPos(ctx->host, "Alvo", t)) return;
  const float dx = t[0] - ctx->pos[0], dy = t[1] - ctx->pos[1], dz = t[2] - ctx->pos[2];
  const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
  if (d > 10.0f && !W.warned) {
    W.warned = true;                                       // warn once, not on every frame
    char msg[128];
    std::snprintf(msg, sizeof msg, "%s is more than 10 m from Alvo", ctx->name);
    ctx->logWarn(ctx->host, msg);
  }
  if (d <= 10.0f) W.warned = false;                        // back in range: warn again next time
}
```)H";
static const char* const kHelpSample35 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

struct Ease { float t = 0.0f; };
static Ease ease[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  ease[ctx->entityIndex & 255] = Ease{};
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Ease& E = ease[ctx->entityIndex & 255];
  if (E.t >= 1.0f) return;                                 // animation finished
  E.t = std::fmin(1.0f, E.t + dt * 0.5f);                  // takes 2 seconds
  const float e = 1.0f - std::pow(1.0f - E.t, 3.0f);       // fast at the start, slow at the end
  ctx->pos[0] = e * 4.0f;                                  // moves from 0 to 4 on X
}
```)H";
static const char* const kHelpSample36 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const double t = ctx->timeNow;
  ctx->pos[0] = static_cast<float>(std::sin(t)) * 2.0f;          // X: back and forth
  ctx->pos[1] = 1.0f + static_cast<float>(std::sin(t * 2.0)) * 0.5f;  // Y: faster up and down
  ctx->pos[2] = static_cast<float>(std::sin(t * 0.5)) * 3.0f;   // Z: slow drift
}
```)H";
static const char* const kHelpSample37 = R"H(```
#include "tool/core/native_script_api.hpp"
struct Jump { float vy = 0.0f; };
static Jump jump[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Jump& J = jump[ctx->entityIndex & 255];
  const float floorY = 0.5f;                               // height of the ground
  if (ctx->keyPressed(ctx->host, "Space") && ctx->pos[1] <= floorY + 0.01f) J.vy = 6.0f;  // jump speed
  J.vy -= 15.0f * dt;                                      // gravity pulls down
  ctx->pos[1] += J.vy * dt;
  if (ctx->pos[1] < floorY) { ctx->pos[1] = floorY; J.vy = 0.0f; }   // landed
}
```)H";
static const char* const kHelpSample38 = R"H(```
#include "tool/core/native_script_api.hpp"
struct Start0 { float pos[3] = {0, 0, 0}; };
static Start0 start0[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  Start0& S = start0[ctx->entityIndex & 255];              // remember where it started
  for (int i = 0; i < 3; i++) S.pos[i] = ctx->pos[i];
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (!ctx->keyPressed(ctx->host, "R")) return;
  const Start0& S = start0[ctx->entityIndex & 255];
  for (int i = 0; i < 3; i++) { ctx->pos[i] = S.pos[i]; ctx->rot[i] = 0.0f; }   // back to the start
}
```)H";
static const char* const kHelpSample39 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float a[3] = {1.0f, 0.2f, 0.2f}, b[3] = {0.2f, 0.4f, 1.0f};   // two colors
  const float t = (static_cast<float>(std::sin(ctx->timeNow)) + 1.0f) * 0.5f;   // 0 to 1 and back
  ctx->setColor(ctx->host, ctx->name,
                a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t);
}
```)H";
static const char* const kHelpSample40 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

struct Zone { bool inside = false; };
static Zone zone[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Zone& Z = zone[ctx->entityIndex & 255];
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const bool now = std::fabs(p[0] - ctx->pos[0]) < 1.0f && std::fabs(p[2] - ctx->pos[2]) < 1.0f;  // 2 x 2 m box
  if (now && !Z.inside) { Z.inside = true; ctx->sendEvent(ctx->host, "Porta", "enter_zone"); }   // just entered
  if (!now && Z.inside) { Z.inside = false; ctx->sendEvent(ctx->host, "Porta", "exit_zone"); }   // just left
}
```)H";
static const char* const kHelpSample41 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

static float distance3(const float* a, const float* b) {
  const float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  float t[3];
  if (!ctx->lookupPos(ctx->host, "Alvo", t)) return;
  const float step = 2.0f * dt;                            // at most 2 m/s
  const float d = distance3(ctx->pos, t);
  if (d <= step) { for (int i = 0; i < 3; i++) ctx->pos[i] = t[i]; return; }
  for (int i = 0; i < 3; i++) ctx->pos[i] += (t[i] - ctx->pos[i]) / d * step;
}
```)H";
static const char* const kHelpSample42 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const float a = static_cast<float>(ctx->timeNow) * 2.0f; // angle grows with time
  ctx->setPosition(ctx->host, "Escudo", p[0] + std::cos(a) * 1.2f, p[1] + 1.0f, p[2] + std::sin(a) * 1.2f);
}
```)H";
static const char* const kHelpSample43 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const double sec = std::fmod(ctx->timeNow, 60.0);        // seconds inside the current minute
  ctx->setRotation(ctx->host, "Ponteiro", 0.0f, 0.0f, static_cast<float>(-sec * 6.0));  // 6 degrees per second
}
```)H";
static const char* const kHelpSample44 = R"H(```
#include "tool/core/native_script_api.hpp"
struct Pause { bool paused = false; };
static Pause pause[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Pause& P = pause[ctx->entityIndex & 255];
  if (ctx->keyPressed(ctx->host, "Escape")) P.paused = !P.paused;   // Escape toggles the pause
  if (P.paused) return;                                    // paused: skip the rotation below
  ctx->rot[1] += 90.0f * dt;
}
```)H";
static const char* const kHelpSample45 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (!ctx->keyDown(ctx->host, "Shift")) return;           // only while Shift is held
  const float s = std::fmin(3.0f, ctx->scale[0] + dt);     // grows 1 unit per second, up to 3
  ctx->scale[0] = ctx->scale[1] = ctx->scale[2] = s;
}
```)H";
static const char* const kHelpSample46 = R"H(```
#include "tool/core/native_script_api.hpp"
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (ctx->keyDown(ctx->host, "E")) ctx->pos[1] += 2.0f * dt;   // E raises
  if (ctx->keyDown(ctx->host, "Q")) ctx->pos[1] -= 2.0f * dt;   // Q lowers
  if (ctx->pos[1] < 0.0f) ctx->pos[1] = 0.0f;                   // never below the floor
}
```)H";
static const char* const kHelpSample47 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  const float phase = static_cast<float>(std::strlen(ctx->name)) * 0.7f;   // each name gives a different phase
  ctx->pos[1] = 1.0f + static_cast<float>(std::sin(ctx->timeNow * 2.0 + phase)) * 0.3f;
}
```)H";
static const char* const kHelpSample48 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "fim") == 0) {                     // another object sent "fim"
    ctx->setColor(ctx->host, ctx->name, 1.0f, 1.0f, 1.0f);
    ctx->destroyObject(ctx->host, ctx->name, 1.0f);        // removes itself 1 s later
  }
}
```)H";
static const char* const kHelpSample49 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cstring>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "alarme") == 0) {                  // heard the alarm
    ctx->sendEvent(ctx->host, "Guarda", "alerta");         // pass it on
    ctx->logInfo(ctx->host, "relayed the alarm");
  }
}
```)H";
static const char* const kHelpSample50 = R"H(```
#include "tool/core/native_script_api.hpp"
struct Cycle { int index = 0; };
static Cycle cycle[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Cycle& C = cycle[ctx->entityIndex & 255];
  if (!ctx->keyPressed(ctx->host, "R")) return;           // one press
  static const float colors[3][3] = {{1.0f, 0.2f, 0.2f}, {0.2f, 1.0f, 0.2f}, {0.2f, 0.4f, 1.0f}};
  C.index = (C.index + 1) % 3;                             // next color in the list
  ctx->setColor(ctx->host, ctx->name, colors[C.index][0], colors[C.index][1], colors[C.index][2]);
}
```)H";
static const char* const kHelpSample51 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

struct Spin { float speed = 30.0f; };
static Spin spin[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Spin& S = spin[ctx->entityIndex & 255];
  const float target = ctx->keyDown(ctx->host, "Space") ? 360.0f : 30.0f;   // fast while Space is held
  S.speed += (target - S.speed) * std::fmin(1.0f, 4.0f * dt);               // eases toward the target
  ctx->rot[1] += S.speed * dt;
}
```)H";
static const char* const kHelpSample52 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  float p[3];
  if (!ctx->lookupPos(ctx->host, "Jogador", p)) return;
  const float dx = p[0] - ctx->pos[0], dz = p[2] - ctx->pos[2];
  const float d = std::sqrt(dx * dx + dz * dz);
  const float s = std::fmax(0.5f, std::fmin(2.0f, 4.0f - d));   // 2 when close, 0.5 when far
  ctx->scale[0] = ctx->scale[1] = ctx->scale[2] = s;
}
```)H";
static const char* const kHelpSample53 = R"H(```
#include "tool/core/native_script_api.hpp"
struct Timer { double next = 3.0; };
static Timer timer[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  timer[ctx->entityIndex & 255] = Timer{};
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  Timer& T = timer[ctx->entityIndex & 255];
  if (ctx->timeNow < T.next) return;
  T.next = ctx->timeNow + 3.0;                             // every 3 seconds
  ctx->sendEvent(ctx->host, "Luz", "blink");
}
```)H";
static const char* const kHelpSample54 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float) {
  if (!ctx->keyPressed(ctx->host, "Enter")) return;        // snap only when Enter is pressed
  const float grid = 0.5f;                                 // grid size: 0.5 m
  ctx->pos[0] = std::round(ctx->pos[0] / grid) * grid;     // snaps X to the grid
  ctx->pos[2] = std::round(ctx->pos[2] / grid) * grid;     // snaps Z to the grid
}
```)H";
static const char* const kHelpSample55 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstdio>

// First-person player: look with the mouse, walk with WASD, shoot with F.
struct Look { float yaw = 0.0f, pitch = 0.0f, cooldown = 0.0f; };
static Look look[256];
static int shots = 0;

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Look& L = look[ctx->entityIndex & 255];
  void* h = ctx->host;
  // 1. look with the mouse
  L.yaw -= ctx->mouseDx * 0.2f;
  L.pitch -= ctx->mouseDy * 0.2f;
  if (L.pitch > 80.0f) L.pitch = 80.0f;
  if (L.pitch < -80.0f) L.pitch = -80.0f;
  ctx->rot[1] = L.yaw;
  // 2. walk with WASD, in the direction you look
  const float r = L.yaw * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r), rx = std::cos(r), rz = -std::sin(r);
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(h, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(h, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(h, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(h, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
  // 3. camera at eye height
  ctx->setPosition(h, "Camera", ctx->pos[0], ctx->pos[1] + 1.6f, ctx->pos[2]);
  ctx->setRotation(h, "Camera", L.pitch, L.yaw, 0.0f);
  // 4. shoot with F (hold it for automatic fire, one shot every 0.25 s)
  L.cooldown -= dt;
  if (ctx->keyDown(h, "F") && L.cooldown <= 0.0f) {
    L.cooldown = 0.25f;
    char name[64];
    std::snprintf(name, sizeof name, "Bala_%d", ++shots);
    const float p[3] = {ctx->pos[0] + fx * 0.8f, ctx->pos[1] + 1.5f, ctx->pos[2] + fz * 0.8f};
    ctx->spawnCopy(h, "Bala", name, p);
    ctx->setRotation(h, name, L.pitch, L.yaw, 0.0f);       // the bullet follows where you look (up and down too)
    ctx->destroyObject(h, name, 2.0f);                     // the copy disappears after 2 s
  }
}
```)H";
static const char* const kHelpSample56 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstring>

// The copies (Bala_1, Bala_2...) fly and hit the target. The model "Bala" stays still under the floor.
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  if (std::strncmp(ctx->name, "Bala_", 5) != 0) return;     // the model does not move
  const float rx = ctx->rot[0] * 3.14159265f / 180.0f, ry = ctx->rot[1] * 3.14159265f / 180.0f;
  const float speed = 40.0f * dt;
  ctx->pos[0] += -std::cos(rx) * std::sin(ry) * speed;
  ctx->pos[1] += std::sin(rx) * speed;
  ctx->pos[2] += -std::cos(rx) * std::cos(ry) * speed;
  // hit the target? (distance under 0.8 m)
  float t[3];
  if (ctx->lookupPos(ctx->host, "Alvo", t)) {
    const float dx = t[0] - ctx->pos[0], dy = t[1] - ctx->pos[1], dz = t[2] - ctx->pos[2];
    if (std::sqrt(dx * dx + dy * dy + dz * dz) < 0.8f) {
      ctx->sendEvent(ctx->host, "Alvo", "acertado");
      ctx->destroyObject(ctx->host, ctx->name, 0.0f);
    }
  }
}
```)H";
static const char* const kHelpSample57 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cstring>

// Target: turns red when a bullet hits it.
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "acertado") == 0) {
    ctx->setColor(ctx->host, ctx->name, 1.0f, 0.1f, 0.1f);
    ctx->logInfo(ctx->host, "hit the target!");
  }
}
```)H";
static const char* const kHelpSample58 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>

// WASD movement (same as example 2 of the examples list).
extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  const float r = ctx->rot[1] * 3.14159265f / 180.0f;
  const float fx = -std::sin(r), fz = -std::cos(r), rx = std::cos(r), rz = -std::sin(r);
  float mx = 0.0f, mz = 0.0f;
  if (ctx->keyDown(ctx->host, "W")) { mx += fx; mz += fz; }
  if (ctx->keyDown(ctx->host, "S")) { mx -= fx; mz -= fz; }
  if (ctx->keyDown(ctx->host, "D")) { mx += rx; mz += rz; }
  if (ctx->keyDown(ctx->host, "A")) { mx -= rx; mz -= rz; }
  ctx->pos[0] += mx * 5.0f * dt;
  ctx->pos[2] += mz * 5.0f * dt;
}
```)H";
static const char* const kHelpSample59 = R"H(```
#include "tool/core/native_script_api.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

// Door: press E near "Jogador" (under 2.5 m) to open it. The event "abrir" opens it too.
struct Door { bool open = false, ready = false; float closedY = 0.0f; };
static Door door[256];

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx* ctx) {
  Door& D = door[ctx->entityIndex & 255];
  D.closedY = ctx->pos[1];
  D.ready = true;
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx* ctx, float dt) {
  Door& D = door[ctx->entityIndex & 255];
  if (!D.ready) return;
  if (!D.open && ctx->keyPressed(ctx->host, "E")) {
    float p[3];
    if (ctx->lookupPos(ctx->host, "Jogador", p)) {          // false when the player is not in the scene
      const float dx = p[0] - ctx->pos[0], dz = p[2] - ctx->pos[2];
      const float dist = std::sqrt(dx * dx + dz * dz);
      if (dist < 2.5f) { D.open = true; ctx->logInfo(ctx->host, "door opened"); }
      else {
        char msg[96];
        std::snprintf(msg, sizeof msg, "get closer to the door (%.1f m)", dist);
        ctx->logInfo(ctx->host, msg);
      }
    }
  }
  // rises 3 m slowly, or goes back to the floor
  const float target = D.open ? D.closedY + 3.0f : D.closedY;
  ctx->pos[1] += (target - ctx->pos[1]) * std::fmin(1.0f, dt * 4.0f);
}

extern "C" TOOL_SCRIPT_EXPORT void ToolScript_OnEvent(ToolScriptCtx* ctx, const char* name) {
  if (std::strcmp(name, "abrir") == 0) door[ctx->entityIndex & 255].open = true;
}
```)H";
static const char* const kHelpSample60 = R"H(```
// Exemplo: um botao na tela. O clique dispara um evento do engine; o botao sai como FramePacket para o backend.
#include "SpriteUi/Elements/Button.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "tool/events/events.hpp"

#include <cstdint>

namespace Elm = ToolEngine::SpriteUi::Elements;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace SU = ToolEngine::SpriteUi;

constexpr tool::EventId kEventStart = 1;   // numero unico do evento (o mesmo usado em subscribe)

struct StartMenu {
  Elm::Button startButton;
  Elm::ButtonStyle style;
  SR::RenderExtractor extractor;
  std::uint64_t frame = 0;

  StartMenu() { startButton.border = SU::Rect{SU::Vec2{20.f, 20.f}, SU::Vec2{160.f, 40.f}}; }

  // Chamado pela entrada (mouse ou teclado) a cada evento de ponteiro.
  void onPointer(Elm::PointerPhase phase, SU::Vec2 p, tool::EventBus& bus, double now) {
    const bool inside = startButton.border.Contains(p);
    const Elm::ButtonEvents ev = startButton.OnPointer(Elm::PointerEvent{phase, p, 0u, inside});
    if (ev.clicked) bus.emit(kEventStart, now);
  }

  // Chamado a cada quadro: vira geometria pronta para o backend (GPU ou CPU).
  SR::FramePacket build() {
    const auto items = Elm::BuildButtonBackground(startButton, style, 0.f, 1);
    return extractor.Build(++frame, items);
  }
};

void wire(tool::EventBus& bus) {
  bus.subscribe(kEventStart, [](const std::any&) { /* abrir o jogo, trocar de cena... */ });
}
```)H";

}  // namespace editor
