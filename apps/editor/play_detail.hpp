#pragma once
// Nivel de detalhe no Play (processo 124): uma conta por quadro, e cada parte pergunta o que vale para o objeto.
#include "game_switches.hpp"
#include "tool/ecs/world.hpp"
#include "tool/scene/detail_level.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace editor {

struct Editor;

enum DetailOff : std::uint8_t { kDetailNoSound = 1, kDetailNoShadow = 2, kDetailNoRayTracing = 4, kDetailNoDraw = 8 };

struct DetailRuntime {
  struct Slot {
    std::uint32_t gen = ~0u;   // indice reusado por outro objeto nao herda o nivel
    float owed = 0.f;          // tempo que o script ainda nao recebeu
    std::uint8_t every = 1, off = 0;
    std::uint8_t asked = 0;    // o pedido do nivel, antes de saber se ha malha simples
    tool::scene::DetailLevel level = tool::scene::DetailLevel::Near;
  };
  std::vector<Slot> slots;     // por entity.index; vazio = ninguem usa o componente
  std::vector<tool::Entity> owners;   // quem tinha o componente no quadro anterior
  std::uint64_t frame = 0;
  std::array<int, 3> count{};  // objetos em cada nivel, para o console
  int scriptsRun = 0, scriptsSkipped = 0;

  const Slot* find(tool::Entity e) const {
    return e.index < slots.size() && slots[e.index].gen == static_cast<std::uint32_t>(e.generation) ? &slots[e.index] : nullptr;
  }
  std::uint8_t off(tool::Entity e) const { const Slot* s = find(e); return s ? s->off : std::uint8_t{0}; }
  // Vez do script deste objeto? `dt` sai com a soma dos quadros pulados.
  bool scriptTurn(tool::Entity e, float& dt);
};

void stepDetail(Editor& ed);        // antes dos scripts
void stepGameSwitches(Editor& ed);  // chaves do console: solta tecla vencida e cala o som desligado

}  // namespace editor
