// ToolEngine - Particulas ECS: interface do backend de simulacao (ponto de troca CPU <-> GPU).
// O mundo so conhece esta interface. Hoje o CpuBackend faz tudo na CPU com parallelFor. Uma versao GPU
// implementa as mesmas duas funcoes (nascer e simular) com compute shaders, sem mudar o mundo nem os dados.
#pragma once
#include "tool/particles_ecs/emitter.hpp"

namespace tool::particles_ecs {

// Backend de simulacao: cria particulas no fim da pool e avanca a simulacao de um emissor.
class ISimBackend {
public:
  virtual ~ISimBackend() = default;

  // Nome do backend, para diagnostico ("cpu", depois "gpu-compute").
  virtual const char* name() const = 0;

  // Cria `count` particulas no fim da pool do emissor. count <= pool.freeRows() e garantido pelo mundo.
  // Deve sortear cada particula so pelo indice global (spawnedTotal + i), para o resultado nao depender do
  // numero de threads nem da ordem de execucao.
  virtual void spawn(EmitterComponent& e, u32 count) = 0;

  // Avanca a simulacao do emissor em dt segundos: modulos, integracao, envelhecimento e remocao das mortas.
  virtual void simulate(EmitterComponent& e, f32 dt) = 0;

  // Garante que os vetores da pool na CPU reflitam o estado vivo atual antes de ler (ex.: collectDraws).
  virtual void syncToCpu(EmitterComponent&) {}

  // Libera recursos externos associados ao emissor (ex.: buffers na GPU ao destruir o emissor).
  virtual void release(const EmitterComponent&) {}

  // Fim do passo do mundo: o backend pode ler de uma vez os resultados pendentes (1 espera por quadro, nao 1 por emissor).
  virtual void endStep() {}
};

// Backend da CPU. Divide as linhas em blocos e usa tool::parallelFor (pool de threads da engine).
class CpuBackend final : public ISimBackend {
public:
  const char* name() const override { return "cpu"; }
  void spawn(EmitterComponent& e, u32 count) override;
  void simulate(EmitterComponent& e, f32 dt) override;
};

// Instancia unica do backend da CPU (o mundo usa esta quando nao recebe outra).
CpuBackend& cpuBackend();

} // namespace tool::particles_ecs
