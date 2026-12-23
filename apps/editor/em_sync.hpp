// ToolEngine Editor - sincronizacao do Entity Manager (docs/planos/40_ENTITY_MANAGER.md, EM2).
//
// O Entity Manager (tool::render::EntityManager, engine/render) e o dono das instancias de malha opacas da cena. Este arquivo e a ponte
// do editor: registra, atualiza e remove proxies a partir dos componentes MeshRenderer/Transform/Parent, SO do que mudou.
//
// Como detecta mudanca (sem varrer a cena a cada quadro):
//   1. Chave de VERSOES (World::epochOf de Transform/Parent/MeshRenderer/Inactive + estrutural + selecao + assets): igual a da ultima
//      sincronizacao = nada a fazer (O(1)). E o caso da cena parada.
//   2. Mudou algo: uma passada PARALELA sobre o vetor denso de MeshRenderer compara, por entidade, (a) a matriz de mundo do cache do editor
//      com a do proxy (cobre Transform e hierarquia) e, so se o MeshRenderer pode ter mudado, (b) um hash dos bytes dele. Quem diferiu
//      vira trabalho para a passada serial, que registra malha/material e chama add/setWorld/setParams/remove no Entity Manager.
//   3. Quem o EM nao cobre fica numa lista da CPU (emCpuList_): translucidos, emissivos, o objeto selecionado (destaque), nos de modelo com
//      varias partes e malhas que nao carregaram. Quem projeta sombra tambem entra em emShadowList_ (a sombra segue pela CPU ate o EM3).
//   Custo: parado = 0; mover K objetos = uma passada paralela de N comparacoes de matriz + K atualizacoes; editar o MeshRenderer de qualquer
//   objeto = uma passada paralela de N hashes (so no quadro da edicao).
// Os metodos sao declarados em Editor; corpos em em_sync.cpp.
#pragma once
#include "editor_state.hpp"
