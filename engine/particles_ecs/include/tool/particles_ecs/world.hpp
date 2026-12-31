// ToolEngine - Particulas ECS: mundo de emissores (dono dos componentes, budget global e passo de simulacao).
// Budget: cada emissor reserva a capacidade da sua pool ao ser criado; a soma das reservas nao passa do
// budget total do mundo. Alem disso, setSpawnBudgetPerStep limita quantas particulas podem nascer por passo
// no mundo inteiro, para uma rajada de muitos emissores nao travar o quadro.
#pragma once
#include <functional>
#include <memory>
#include <vector>

#include "tool/particles_ecs/backend.hpp"
#include "tool/particles_ecs/mesh.hpp"

namespace tool::particles_ecs {

// Lote de desenho de um emissor: arrays SoA prontos para o renderizador (sem copia).
// Cada indice i de [0, count) e uma instancia da malha `mesh` com o material `material`.
struct DrawBatch {
  u32 mesh = kNone;               // id da malha (MeshLibrary)
  u32 material = kNone;           // id do material (MaterialLibrary)
  u32 count = 0;                  // instancias vivas
  const f32* px = nullptr;        // posicoes X, Y, Z
  const f32* py = nullptr;
  const f32* pz = nullptr;
  const f32* size = nullptr;      // tamanho atual (escala uniforme)
  const f32* stretch = nullptr;   // comprimento do rastro (0 quando o emissor nao tem o modulo Stretch)
  const u32* color = nullptr;     // cor RGBA8 atual
  // So para malhas que giram; nulos = sem rotacao.
  const f32* vx = nullptr;        // velocidade
  const f32* vy = nullptr;
  const f32* vz = nullptr;
  const f32* age = nullptr;       // idade em segundos
  const f32* life = nullptr;      // vida total: nao muda, entao serve de sorteio fixo por particula
};

// Contadores agregados do mundo.
struct WorldStats {
  u32 emitters = 0;               // emissores vivos
  u64 alive = 0;                  // particulas vivas no total
  u64 capacity = 0;               // capacidade reservada no total (soma das pools)
  u64 spawned = 0;                // criadas desde o inicio
  u64 dropped = 0;                // pedidas e nao criadas (teto do emissor ou budget do passo)
  u64 killed = 0;                 // removidas por fim de vida
};

class ParticleWorld {
public:
  // Cria o mundo com um budget total de particulas (soma das capacidades dos emissores).
  // `backend` = nullptr usa o backend da CPU.
  explicit ParticleWorld(u32 totalBudget, ISimBackend* backend = nullptr);
  ~ParticleWorld();
  ParticleWorld(const ParticleWorld&) = delete;
  ParticleWorld& operator=(const ParticleWorld&) = delete;
  ParticleWorld(ParticleWorld&& other) noexcept;
  ParticleWorld& operator=(ParticleWorld&& other) noexcept;

  // Troca o backend de simulacao em tempo de execucao (sincroniza para CPU e solta recursos do backend anterior).
  void setBackend(ISimBackend* backend);

  // Cria um emissor. Devolve handle invalido (hasSlot() falso) se a capacidade dele nao couber no budget.
  EmitterHandle create(EmitterDesc desc);
  // Destroi o emissor e devolve a capacidade ao budget. O handle fica obsoleto.
  void destroy(EmitterHandle h);
  // Verdadeiro se o handle ainda aponta para um emissor vivo.
  bool valid(EmitterHandle h) const;
  // Componente do emissor, ou nullptr se o handle nao for valido.
  EmitterComponent* get(EmitterHandle h);
  const EmitterComponent* get(EmitterHandle h) const;

  // Pede uma rajada de `count` particulas ao emissor (gasta no proximo passo, sujeita aos mesmos limites).
  void burst(EmitterHandle h, u32 count);

  // Teto de particulas que podem nascer por passo, no mundo inteiro. Padrao: sem teto.
  void setSpawnBudgetPerStep(u32 count) { spawnBudget_ = count; }

  // Avanca o mundo em dt segundos: emite (taxa + rajadas, com budget) e simula cada emissor ligado.
  void step(f32 dt);

  // Entrega um DrawBatch por emissor com particulas vivas. O sink nao deve guardar os ponteiros.
  void collectDraws(const std::function<void(const DrawBatch&)>& sink) const;

  // Contadores agregados.
  WorldStats stats() const;
  // Capacidade reservada agora (soma das pools) e budget total.
  u64 reservedCapacity() const { return reserved_; }
  u32 totalBudget() const { return budget_; }
  // Nome do backend em uso ("cpu" hoje).
  const char* backendName() const { return backend_->name(); }

private:
  // Slot do mundo: geracao para handles obsoletos e o componente (no heap, uma vez por emissor).
  struct Slot {
    u32 generation = 0;
    bool used = false;
    std::unique_ptr<EmitterComponent> comp;
  };

  std::vector<Slot> slots_;      // slots de emissores (reaproveitados pela lista de livres)
  std::vector<u32> freeSlots_;   // indices de slots livres
  u32 budget_ = 0;               // budget total de capacidade
  u64 reserved_ = 0;             // capacidade reservada pelos emissores vivos
  u32 spawnBudget_ = 0xFFFFFFFFu;  // teto de nascimentos por passo (sem teto por padrao)
  ISimBackend* backend_ = nullptr; // backend de simulacao (nao e dono)
};

} // namespace tool::particles_ecs
