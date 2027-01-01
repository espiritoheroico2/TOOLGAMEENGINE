// ToolEngine - camada C++ sobre a ABI C (native_script_api.hpp), so de cabecalho. Object nao aloca memoria.
//   tool::Object self(ctx);              // o dono do script
//   tool::Object player(ctx, "Player");  // outro objeto, pelo nome
//   player.ragdoll.trigger();            // ou player.ragdoll.enable = true / false
//   player.sprite.play("correndo");      // pode pedir todo quadro: so recomeca com restart("correndo")
//   if (self.body.grounded()) ...        // apoiado no chao, em 2D e em 3D
//   self.game.add("moedas", 1);          // variavel do jogo: aparece no Canvas em {moedas}
//   if (self.input.pressed("jump")) ...  // acao do Mapa de botoes: tecla, controle ou botao do Canvas
//   self.sound.play();                    // toca o Audio Source do objeto; self.sound.playFile("Assets/tiro.wav")
//   if (auto hit = self.physics.raycast(ctx->pos, {0, -1, 0}, 1.1f)) ...   // script_physics.hpp
//   const float lado = self.input.axis("moveX");   // de -1 a 1
//   for (int i = 0; auto t = self.input.touch(i); ++i) ...   // t.x e t.y de 0 a 1 na imagem do jogo
//   if (const char* quem = tool::entered(eventName)) ...   // em ToolScript_OnEvent: alguem encostou
//   auto& v = tool::state<Vida>(ctx);   // variaveis deste objeto (script_state.hpp); `static` e de todos
// Vida util: o alvo (nome, ou a referencia do proprio objeto) e copiado; o ctx nao. Crie o Object dentro da funcao do script e nao guarde em static:
// a DLL e a mesma para todos os objetos que usam o script.
// Os comandos sao aplicados depois do script, no mesmo quadro: ler enable logo apos escrever ainda da o valor antigo.
#pragma once
#include "tool/core/native_script_api.hpp"
#include "tool/core/script_physics.hpp"
#include "tool/core/script_state.hpp"

#include <string.h>

namespace tool {

class Object {
public:
  static constexpr size_t kNameSize = 40;   // limite dos nomes no editor, com o terminador

  explicit Object(ToolScriptCtx* ctx) : Object(ctx, ctx->name) {}
  Object(ToolScriptCtx* ctx, const char* name) : ctx_(ctx), physics(ctx), physics2D(ctx) {
    // O proprio objeto vai por referencia (ABI 6): com nomes repetidos, o nome acertaria o primeiro deles.
    if (name == ctx->name && ctx->apiVersion >= 6u && ctx->selfRef) name = ctx->selfRef;
    const size_t n = name ? strlen(name) : 0;
    // Nome que nao cabe nao e cortado: cortar podia acertar outro objeto.
    if (n >= kNameSize) ctx->logError(ctx->host, "tool::Object: nome com 40 caracteres ou mais");
    else if (n) memcpy(name_, name, n);
  }
  Object(const Object& o) : ctx_(o.ctx_), physics(o.ctx_), physics2D(o.ctx_) { memcpy(name_, o.name_, kNameSize); }
  Object& operator=(const Object& o) {   // os membros continuam apontando para este objeto
    ctx_ = o.ctx_;
    physics = o.physics;
    physics2D = o.physics2D;
    memmove(name_, o.name_, kNameSize);
    return *this;
  }

  void position(float x, float y, float z) const { ctx_->setPosition(ctx_->host, name_, x, y, z); }
  void rotation(float x, float y, float z) const { ctx_->setRotation(ctx_->host, name_, x, y, z); }
  void scale(float x, float y, float z) const { if (v11()) ctx_->setScale(ctx_->host, name_, x, y, z); }
  Point pos() const {   // (0, 0, 0) se o objeto nao existe: pergunte antes com exists()
    float p[3] = {};
    return ctx_->lookupPos(ctx_->host, name_, p) ? Point(p) : Point();
  }
  bool exists() const { float p[3]; return name_[0] && ctx_->lookupPos(ctx_->host, name_, p); }
  void material(const char* property, float value) const { ctx_->setMaterialValue(ctx_->host, name_, property, value); }
  void color(float r, float g, float b) const { ctx_->setColor(ctx_->host, name_, r, g, b); }
  void send(const char* event) const { ctx_->sendEvent(ctx_->host, name_, event); }
  void destroy(float seconds = 0.0f) const { ctx_->destroyObject(ctx_->host, name_, seconds); }
  // Camada de renderizacao criada no Inspector: obj("Arma").layer("Na frente"). Vale para os filhos tambem.
  void layer(const char* name) const { if (v15() && name) ctx_->setRenderLayer(ctx_->host, name_, name); }
  // So em cameras: angulo de visao em graus e aumento da luneta (1 = normal, 4 = quatro vezes maior).
  void fov(float degrees) const { if (v15()) ctx_->setCameraLens(ctx_->host, name_, degrees, 0.0f); }
  void zoom(float times) const { if (v15()) ctx_->setCameraLens(ctx_->host, name_, 0.0f, times); }
  // Parte deste objeto pelo nome, em qualquer nivel: me.child("Arm"). Falso quando nao tem.
  Object child(const char* name) const {
    return Object(ctx_, ctx_->apiVersion >= 16u && name ? ctx_->childOf(ctx_->host, name_, name) : "");
  }
  bool hasTag(const char* tag) const { return v8() && tag && ctx_->hasTag(ctx_->host, name_, tag); }
  // Objeto numero index com a tag, para percorrer: for (int i = 0; auto o = tool::Object::withTag(ctx, "Inimigo", i); ++i)
  static Object withTag(ToolScriptCtx* ctx, const char* tag, int index = 0) {
    return Object(ctx, ctx->apiVersion >= 8u && tag ? ctx->findByTag(ctx->host, tag, index) : "");
  }
  explicit operator bool() const { return name_[0] != 0; }   // false = withTag nao achou

private:
  // Campos novos da ABI 5: um host mais antigo tem a struct menor.
  bool v5() const { return ctx_->apiVersion >= 5u; }
  bool v7() const { return ctx_->apiVersion >= 7u; }
  bool v8() const { return ctx_->apiVersion >= 8u; }
  bool v9() const { return ctx_->apiVersion >= 9u; }
  bool v11() const { return ctx_->apiVersion >= 11u; }
  bool v12() const { return ctx_->apiVersion >= 12u; }
  bool v13() const { return ctx_->apiVersion >= 13u; }
  bool v15() const { return ctx_->apiVersion >= 15u; }

  struct Member {
    explicit Member(const Object* owner) : o(owner) {}
    const Object* o;
  };

  struct Enable : Member {
    using Member::Member;
    Enable& operator=(bool on) { o->ctx_->setRagdoll(o->ctx_->host, o->name_, on); return *this; }
    Enable& operator=(const Enable& other) { return *this = static_cast<bool>(other); }
    operator bool() const { return o->v5() && o->ctx_->ragdollLoose(o->ctx_->host, o->name_); }
  };
  struct Ragdoll {
    explicit Ragdoll(const Object* o) : enable(o) {}
    Enable enable;
    void trigger() { enable = true; }
  };
  struct Body : Member {
    using Member::Member;
    void velocity(float x, float y, float z) const { o->ctx_->setVelocity(o->ctx_->host, o->name_, x, y, z); }
    // Anda sem mexer na queda, e pula sem mexer no andar: os dois valem no mesmo quadro.
    void move(float x, float z = 0.0f) const { if (o->v13()) velocity(x, TOOL_KEEP_SPEED, z); }
    void jump(float speed = 7.0f) const { if (o->v13()) velocity(TOOL_KEEP_SPEED, speed, TOOL_KEEP_SPEED); }
    void impulse(float x, float y, float z) const { o->ctx_->addImpulse(o->ctx_->host, o->name_, x, y, z); }
    float velocityX() const { return state().v[0]; }   // m/s
    float velocityY() const { return state().v[1]; }
    float velocityZ() const { return state().v[2]; }
    bool grounded() const { return state().grounded; }
  private:
    struct State { float v[3] = {}; bool grounded = false; int kind = 0; };
    State state() const {
      State s;
      if (!o->v8() || !o->ctx_->bodyState(o->ctx_->host, o->name_, s.v, &s.grounded, &s.kind)) return State{};
      return s;
    }
  };
  struct Game : Member {
    using Member::Member;
    float get(const char* name, float fallback = 0.0f) const { return o->v8() && name ? o->ctx_->varGet(o->ctx_->host, name, fallback) : fallback; }
    void set(const char* name, float value) const { if (o->v8() && name) o->ctx_->varSet(o->ctx_->host, name, value); }
    void add(const char* name, float amount) const { set(name, get(name) + amount); }
  };
  struct Touch {
    float x = 0.0f, y = 0.0f;   // 0 a 1 na imagem do jogo; (0, 0) e o canto de cima a esquerda
    int finger = -1;            // 0 a 9, o mesmo ate o dedo sair
    bool pressed = false, released = false;   // comecou / acabou neste quadro
    explicit operator bool() const { return finger >= 0; }
  };
  struct Input : Member {   // o mesmo para qualquer objeto: a entrada e do jogador
    using Member::Member;
    bool down(const char* action) const { return state(action).down; }           // segurada
    bool pressed(const char* action) const { return state(action).pressed; }     // so no quadro em que apertou
    bool released(const char* action) const { return state(action).released; }   // so no quadro em que soltou
    float axis(const char* action) const { return state(action).value; }         // eixo: -1 a 1; botao: 0 a 1
    Touch touch(int index = 0) const {
      Touch t;
      float p[2] = {};
      if (!o->v9() || !o->ctx_->touchState(o->ctx_->host, index, p, &t.finger, &t.pressed, &t.released)) return Touch{};
      t.x = p[0]; t.y = p[1];
      return t;
    }
  private:
    struct State { float value = 0.0f; bool down = false, pressed = false, released = false; };
    State state(const char* action) const {
      State s;
      if (!o->v9() || !action || !o->ctx_->actionState(o->ctx_->host, action, &s.value, &s.down, &s.pressed, &s.released)) return State{};
      return s;
    }
  };
  struct Joint : Member {
    using Member::Member;
    void motor(float degreesPerSecond) const { o->ctx_->setMotor(o->ctx_->host, o->name_, degreesPerSecond); }
  };
  struct Vehicle : Member {
    using Member::Member;
    void drive(float throttle, float steer, float brake) const { o->ctx_->drive(o->ctx_->host, o->name_, throttle, steer, brake); }
    void fly(float throttle, float pitch, float roll, float yaw) const {
      if (o->v5()) o->ctx_->fly(o->ctx_->host, o->name_, throttle, pitch, roll, yaw);
    }
    float speed() const { return state().speed; }   // m/s para a frente
    float rpm() const { return state().rpm; }
    int gear() const { return state().gear; }       // -1 = re
  private:
    struct State { float speed = 0.0f, rpm = 0.0f; int gear = 0; };
    State state() const {
      State s;
      if (!o->v5() || !o->ctx_->vehicleState(o->ctx_->host, o->name_, &s.speed, &s.rpm, &s.gear)) return State{};
      return s;
    }
  };
  struct SpriteField {   // so escrita
    const Object* o;
    const char* field;
    void set(float v) const { if (o->v7()) o->ctx_->spriteSet(o->ctx_->host, o->name_, field, v); }
  };
  struct SpriteFlip : SpriteField {
    SpriteFlip(const Object* obj, const char* f) : SpriteField{obj, f} {}
    SpriteFlip& operator=(bool on) { set(on ? 1.0f : 0.0f); return *this; }
    SpriteFlip& operator=(const SpriteFlip&) = delete;
  };
  struct SpriteSpeed : SpriteField {
    explicit SpriteSpeed(const Object* obj) : SpriteField{obj, "speed"} {}
    SpriteSpeed& operator=(float times) { set(times); return *this; }
    SpriteSpeed& operator=(const SpriteSpeed&) = delete;
  };
  struct Sprite : Member {
    explicit Sprite(const Object* obj) : Member(obj), flip(obj, "flipX"), flipY(obj, "flipY"), speed(obj) {}
    SpriteFlip flip, flipY;   // flip = olhar para o outro lado
    SpriteSpeed speed;        // 1 = normal
    void play(const char* clip) const { ask(clip, false); }
    void restart(const char* clip) const { ask(clip, true); }
    const char* clip() const { return o->v7() ? o->ctx_->spriteClip(o->ctx_->host, o->name_) : ""; }   // "" = parado
    bool playing(const char* name) const { return name && strcmp(clip(), name) == 0; }
  private:
    void ask(const char* clip, bool again) const { if (o->v7() && clip) o->ctx_->spritePlay(o->ctx_->host, o->name_, clip, again); }
  };
  struct Sound : Member {
    using Member::Member;
    void play() const { ask(o->name_, true); }    // do comeco
    void stop() const { ask(o->name_, false); }
    void playFile(const char* path) const { ask(path, true); }   // sem posicao na cena: "Assets/tiro.wav"
  private:
    void ask(const char* what, bool on) const { if (o->v12() && what) o->ctx_->setSoundPlaying(o->ctx_->host, what, on); }
  };
  struct Active : Member {   // so escrita
    using Member::Member;
    Active& operator=(bool on) { o->ctx_->setActive(o->ctx_->host, o->name_, on); return *this; }
    Active& operator=(const Active&) = delete;
  };

  ToolScriptCtx* ctx_;
  char name_[kNameSize] = {};

public:
  Ragdoll ragdoll{this};
  Body body{this};
  Joint joint{this};
  Vehicle vehicle{this};
  Sprite sprite{this};
  Active active{this};
  Game game{this};
  Input input{this};
  Sound sound{this};
  Physics physics;       // consultas do proprio objeto (do dono do script): raycast, sphereCast, boxCast
  Physics2D physics2D;
};

// Em ToolScript_OnEvent: o nome de quem encostou (ou se afastou), ou nullptr se o evento e outro.
inline const char* entered(const char* event) { return event && strncmp(event, "enter:", 6) == 0 ? event + 6 : nullptr; }
inline const char* left(const char* event) { return event && strncmp(event, "exit:", 5) == 0 ? event + 5 : nullptr; }

}  // namespace tool
