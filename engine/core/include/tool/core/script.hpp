// ToolEngine - camada C++ sobre a ABI C (native_script_api.hpp), so de cabecalho e sem alocar memoria.
//   tool::Object self(ctx);              // o dono do script
//   tool::Object player(ctx, "Player");  // outro objeto, pelo nome
//   player.ragdoll.trigger();            // ou player.ragdoll.enable = true / false
// Vida util: o alvo (nome, ou a referencia do proprio objeto) e copiado; o ctx nao. Crie o Object dentro da funcao do script e nao guarde em static:
// a DLL e a mesma para todos os objetos que usam o script.
// Os comandos sao aplicados depois do script, no mesmo quadro: ler enable logo apos escrever ainda da o valor antigo.
#pragma once
#include "tool/core/native_script_api.hpp"

#include <string.h>

namespace tool {

class Object {
public:
  static constexpr size_t kNameSize = 40;   // limite dos nomes no editor, com o terminador

  explicit Object(ToolScriptCtx* ctx) : Object(ctx, ctx->name) {}
  Object(ToolScriptCtx* ctx, const char* name) : ctx_(ctx) {
    // O proprio objeto vai por referencia (ABI 6): com nomes repetidos, o nome acertaria o primeiro deles.
    if (name == ctx->name && ctx->apiVersion >= 6u && ctx->selfRef) name = ctx->selfRef;
    const size_t n = name ? strlen(name) : 0;
    // Nome que nao cabe nao e cortado: cortar podia acertar outro objeto.
    if (n >= kNameSize) ctx->logError(ctx->host, "tool::Object: nome com 40 caracteres ou mais");
    else if (n) memcpy(name_, name, n);
  }
  Object(const Object& o) : ctx_(o.ctx_) { memcpy(name_, o.name_, kNameSize); }
  Object& operator=(const Object& o) {   // os membros continuam apontando para este objeto
    ctx_ = o.ctx_;
    memmove(name_, o.name_, kNameSize);
    return *this;
  }

  void position(float x, float y, float z) const { ctx_->setPosition(ctx_->host, name_, x, y, z); }
  void rotation(float x, float y, float z) const { ctx_->setRotation(ctx_->host, name_, x, y, z); }
  void color(float r, float g, float b) const { ctx_->setColor(ctx_->host, name_, r, g, b); }
  void send(const char* event) const { ctx_->sendEvent(ctx_->host, name_, event); }
  void destroy(float seconds = 0.0f) const { ctx_->destroyObject(ctx_->host, name_, seconds); }

private:
  // Campos novos da ABI 5: um host mais antigo tem a struct menor.
  bool v5() const { return ctx_->apiVersion >= 5u; }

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
    void impulse(float x, float y, float z) const { o->ctx_->addImpulse(o->ctx_->host, o->name_, x, y, z); }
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
  Active active{this};
};

}  // namespace tool
