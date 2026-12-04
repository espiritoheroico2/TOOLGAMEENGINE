// ToolEngine - Particulas ECS (fase 2): backend GPU por compute, sobre a interface do RHI (tool::rhi).
// Biblioteca separada (tool_particles_ecs_gpu): a biblioteca base continua sem GPU.
//
// Modelo: a GPU guarda uma copia SoA da pool (dois conjuntos de buffers, A e B, para a compactacao estavel).
//   - nascer: o nascimento e sorteado pela CPU (mesmo hash, mesmo resultado) e so as linhas novas sobem para a GPU;
//   - simular: 1) kernel integra (forcas, posicao, idade, curvas de vida, rastro); 2) kernel marca as vivas;
//     3) scan por grupo de 256 linhas; 4) a CPU le as somas dos grupos (uma leitura pequena) e calcula os deslocamentos;
//     5) kernel copia as vivas do conjunto A para o B, na mesma ordem. A ordem e a mesma da compactacao da CPU.
//   - modulos sem versao GPU (fluido, ruido, mais de um modulo do mesmo tipo de campo): o emissor recua para a CPU
//     (baixa o estado, simula na CPU, sobe de volta). O resultado e o mesmo, mas custa caro.
// Sincronizacao: simulate() so envia os comandos; a contagem de vivas e lida em endStep() (fim do passo do mundo),
// com uma unica espera da GPU por quadro. Otimizacao pendente: scan hierarquico na GPU, sem leitura da CPU.
#pragma once
#include <array>
#include <memory>
#include <unordered_map>
#include <vector>

#include "tool/particles_ecs/backend.hpp"
#include "tool/rhi/rhi.hpp"

namespace tool::particles_ecs {

class GpuBackend final : public ISimBackend {
public:
  // Cria os pipelines de compute no dispositivo (use ready() para saber se deu certo). O dispositivo nao e dono.
  explicit GpuBackend(tool::rhi::IDevice& dev);
  ~GpuBackend() override;
  GpuBackend(const GpuBackend&) = delete;
  GpuBackend& operator=(const GpuBackend&) = delete;

  const char* name() const override { return "gpu-compute"; }
  // Pipelines criados e dispositivo com compute.
  bool ready() const;

  void spawn(EmitterComponent& e, u32 count) override;
  void simulate(EmitterComponent& e, f32 dt) override;
  void syncToCpu(EmitterComponent& e) override;
  // Le as contagens pendentes de todos os emissores simulados neste passo (uma espera da GPU no total).
  void endStep() override;

  // Copia o estado da GPU (linhas vivas) para o pool da CPU, para leitura. Devolve falso se nao houver estado do emissor.
  bool download(EmitterComponent& e);
  // Libera os buffers do emissor (chamado automaticamente por ParticleWorld::destroy e ~ParticleWorld).
  void release(const EmitterComponent& e) override;

private:
  struct Kernels;
  struct State;

  // Estado GPU do emissor, criado na primeira vez (com a capacidade da pool).
  State& stateFor(EmitterComponent& e);
  // Envia para a GPU as linhas [first, first + count) de todos os atributos (conjunto atual).
  void upload(State& s, const EmitterComponent& e, u32 first, u32 count);
  // Caminho de recuo: baixa, simula na CPU e sobe de volta.
  void simulateOnCpu(State& s, EmitterComponent& e, f32 dt);
  // Le a contagem viva pendente de um emissor (se houver) e atualiza o pool e o estado.
  void resolvePending(State& s);

  tool::rhi::IDevice& dev_;
  std::unique_ptr<Kernels> k_;
  std::unordered_map<u64, std::unique_ptr<State>> states_;
  std::vector<u64> pending_;   // uids (e.uid) com contagem ainda nao lida neste passo
};

} // namespace tool::particles_ecs
