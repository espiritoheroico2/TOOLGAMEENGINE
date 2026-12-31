// Contatos da fisica no Play, na mesma forma para o mundo 3D e o 2D: cada batida vira dois avisos, um por objeto.
#pragma once

#include "tool/ecs/world.hpp"
#include "tool/physics/newtoon_types.hpp"

#include <vector>

namespace editor {

struct BodyContact {
  tool::Entity self, other;
  bool enter = true;   // false = separou
};

// `ents[i]` e o objeto do corpo i. Copia os avisos antes de alguem agir: uma acao pode apagar objetos no meio da lista.
// Stay fica de fora: seria um aviso por par em contato a cada passo.
template <class Events>   // o 3D guarda num anel, o 2D num vetor
std::vector<BodyContact> bodyContacts(const Events& events, const std::vector<tool::Entity>& ents) {
  std::vector<BodyContact> out;
  for (const auto& ev : events) {
    if (ev.type == Newtoon::CollisionType::Stay || ev.entityA >= ents.size() || ev.entityB >= ents.size()) continue;
    const bool enter = ev.type == Newtoon::CollisionType::Enter;
    out.push_back({ents[ev.entityA], ents[ev.entityB], enter});
    out.push_back({ents[ev.entityB], ents[ev.entityA], enter});
  }
  return out;
}

struct Editor;

// Entrega "enter:<nome>" e "exit:<nome>" ao script de quem encostou e aplica os pedidos dele no mesmo quadro (editor_scripts.cpp).
void deliverContacts(Editor& ed, const std::vector<BodyContact>& contacts);
// Guarda as batidas para os blocos "collision" do Narrative, que rodam no proximo quadro (scene_logic.cpp).
void queueNarrativeContacts(Editor& ed, const std::vector<BodyContact>& contacts);

}  // namespace editor
