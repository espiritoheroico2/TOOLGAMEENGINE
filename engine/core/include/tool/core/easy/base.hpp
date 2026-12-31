// ToolEngine - sintaxe facil: o objeto do script, eventos, variaveis do jogo e print. Entra por tool/core/easy.hpp.
#pragma once
#include "tool/core/script.hpp"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace tool {
namespace detail {
inline thread_local ToolScriptCtx* now = nullptr;
struct Frame {
  ToolScriptCtx* before;
  explicit Frame(ToolScriptCtx* c) : before(now) { now = c; }
  ~Frame() { now = before; }
};
inline bool v13() { return now->apiVersion >= 13u; }
}  // namespace detail

inline Point forward(const float (&rot)[3]) {   // -Z do objeto girado, como o Inspector mostra
  constexpr float rad = 3.14159265f / 180.0f;
  const float flat = cosf(rot[0] * rad);
  return {-sinf(rot[1] * rad) * flat, sinf(rot[0] * rad), -cosf(rot[1] * rad) * flat};
}

// O que um raio acertou. `is` olha a tag; `other` e o objeto, para mandar nele.
struct Hit {
  bool found = false;
  float distance = 0.0f;
  Point point, normal;
  Object other;
  Hit(const CastHit& h) : found(h.hit), distance(h.distance), point(h.point), normal(h.normal), other(detail::now, h.ref) {}
  explicit operator bool() const { return found; }
  bool is(const char* tag) const { return found && other.hasTag(tag); }
};

struct Me : Object {
  float &x, &y, &z;   // a posicao do proprio objeto
  explicit Me(ToolScriptCtx* c) : Object(c), x(c->pos[0]), y(c->pos[1]), z(c->pos[2]) {}
  Point pos() const { return {x, y, z}; }
  Hit lookAhead(float distance) const { return physics.raycast(pos(), forward(detail::now->rot), distance); }
};
struct Event {
  const char* text;
  bool operator==(const char* other) const { return strcmp(text, other) == 0; }
};


inline Object obj(const char* name) { return Object(detail::now, name); }
template <class T> T& my() { return state<T>(detail::now); }

// Variavel do jogo (a mesma do Canvas {nome} e do Narrative).
struct GameVar {
  const char* name;
  operator float() const { return detail::now->varGet(detail::now->host, name, 0.0f); }
  GameVar(const GameVar&) = default;
  explicit GameVar(const char* n) : name(n) {}
  GameVar& operator=(const GameVar& other) { return *this = static_cast<float>(other); }   // copia o valor, nao o nome
  GameVar& operator=(float v) { detail::now->varSet(detail::now->host, name, v); return *this; }
  GameVar& operator+=(float v) { return *this = static_cast<float>(*this) + v; }
  GameVar& operator-=(float v) { return *this = static_cast<float>(*this) - v; }
};
inline GameVar game(const char* name) { return GameVar(name); }

inline void emit(const char* event) { obj("*").send(event); }   // para todos os scripts

namespace detail {
struct Line {   // texto montado sem alocar; o que nao cabe e cortado com "..."
  char s[240] = {};
  int n = 0;
  void put(const char* t) {
    if (n) add(" ");
    add(t ? t : "(null)");
  }
  void put(bool v) { put(v ? "true" : "false"); }
  void put(const Point& p) { char b[96]; snprintf(b, sizeof b, "(%g, %g, %g)", p.x, p.y, p.z); put(b); }
  void put(double v) { char b[32]; snprintf(b, sizeof b, "%g", v); put(b); }
  void put(float v) { put(static_cast<double>(v)); }
  void put(int v) { char b[16]; snprintf(b, sizeof b, "%d", v); put(b); }
  void put(const GameVar& v) { put(static_cast<double>(static_cast<float>(v))); }
private:
  void add(const char* t) {
    const int room = static_cast<int>(sizeof s) - n, wrote = snprintf(s + n, static_cast<size_t>(room), "%s", t);
    if (wrote < room) { n += wrote; return; }
    n = static_cast<int>(sizeof s) - 1;
    memcpy(s + n - 3, "...", 3);
  }
};
}  // namespace detail
// print("vida", vida, me.pos()) = uma linha no Console.
template <class... T> void print(const T&... values) {
  detail::Line line;
  (line.put(values), ...);
  detail::now->logInfo(detail::now->host, line.s);
}
}  // namespace tool
