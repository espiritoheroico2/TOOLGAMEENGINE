// Autoteste: comandos que refazem ou limpam a cena tratam tambem os objetos dormentes (streaming por regiao).
#pragma once

#include "editor_state.hpp"
#include "object_factory.hpp"
#include "world_builder_cmds.hpp"

#include <string>

namespace editor {

// Mexe na cena: quem chama restaura o estado depois.
template <class Check>
inline void runDormantSceneChecks(Editor& ed, Check&& check) {
  auto& w = ed.scene.world();
  const tool::Entity named = ed.make("DormNome");
  w.setDormant(named, true);
  check(uniqueEntityName(w, "DormNome") != "DormNome", "dormant: a new object does not repeat the name of a dormant one");

  w.add<RenderLayerComp>(named, RenderLayerComp{987654u});
  ed.sanitizeDeletedRenderLayers();
  check(w.get<RenderLayerComp>(named)->layerId != 987654u, "dormant: a deleted render layer is cleared on dormant objects");
  w.destroy(named);

  const tool::Entity piece = ed.make("DormPeca"), mine = ed.make("DormMeu");
  w.add<WbTransient>(piece);
  ed.setParent(mine, piece, false);
  w.setDormant(piece, true);
  w.setDormant(mine, true);
  wbcmd::clearCity(ed);
  check(!w.alive(piece), "dormant: clearing the city removes dormant pieces");
  check(w.alive(mine) && !w.has<Parent>(mine), "dormant: clearing the city keeps the user's dormant object");

  ed.generateChunkMap(1);
  tool::Entity old{};
  w.eachAlive([&](tool::Entity e) { if (w.has<VoxelChunk>(e)) old = e; });
  w.setDormant(old, true);
  ed.generateChunkMap(1);
  std::size_t chunks = 0;
  w.eachAlive([&](tool::Entity e) { chunks += w.has<VoxelChunk>(e); });
  check(chunks == 1 && !w.alive(old), "dormant: a new chunk map replaces the dormant chunks");
}

}  // namespace editor
