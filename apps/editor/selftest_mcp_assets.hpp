// Autoteste dos comandos de material e de assets do MCP (mat.* e asset.*).
#pragma once

#include "assets_panel.hpp"
#include "selftest_mcp_cmds.hpp"

#include <string>

namespace editor {

template <class Check>
inline void runMcpMaterialChecks(Editor& ed, McpRun& run, Check&& check) {
  using console_cmd::Perm;
  auto& w = ed.scene.world();
  const std::string root = ed.project.root.string();
  const auto refused = [&](const char* cmd, const char* code) { return !run(cmd) && run.code == code; };
  const auto box = [&] { return ed.findByName("MatBox"); };
  const auto used = [&] { const MeshRenderer* mr = w.get<MeshRenderer>(box()); return std::string(mr ? mr->materialName() : "sem objeto"); };
  (void)ed.makeMesh("MatBox", 0, 0, 0, 0);
  ed.undoReset();   // o objeto faz parte do ponto de partida: desfazer o material nao pode leva-lo junto

  check(run("mat.create OuroMcp") && fs::exists(material_asset::pathFor(root, "OuroMcp")), "MCP material: create writes the file");
  check(refused("mat.create OuroMcp", "exists") && refused("mat.create ../fora", "bad_arg") && refused("mat.create", "missing_arg"), "MCP material: existing and invalid names are refused");
  check(run("mat.assign MatBox OuroMcp") && used() == "OuroMcp" && run("undo.run") && used().empty() && run("redo.run") && used() == "OuroMcp", "MCP material: assign, undo and redo");
  check(refused("mat.assign MatBox NaoExiste", "not_found") && refused("mat.assign MatBox OuroMcp 3", "bad_arg") && used() == "OuroMcp", "MCP material: an unknown material or slot is refused");
  check(run("mat.set OuroMcp albedo [1,0.5,0.25,1]") && ed.materials.find(root, "OuroMcp") && ed.materials.find(root, "OuroMcp")->albedo[1] == 0.5f, "MCP material: set reaches what is drawn");
  check(run("mat.set OuroMcp roughness 9") && run.data["adjusted"].asBool() && run.data["value"].asNumber() == 1.0, "MCP material: a value past the limit is adjusted and said");
  check(refused("mat.set OuroMcp albedo [1,0]", "bad_arg") && refused("mat.set OuroMcp cor 1", "bad_arg") && refused("mat.set OuroMcp name Outro", "bad_arg") &&
        refused("mat.set OuroMcp shader vidro", "bad_arg") && refused("mat.set OuroMcp blend mix", "bad_arg") && refused("mat.set OuroMcp texture Assets/nada.png", "bad_arg"), "MCP material: wrong shape, field and value are refused");
  check(run("mat.set OuroMcp metallic 1") && run("file.undo") && run("mat.get OuroMcp", Perm::Read) && run.data["metallic"].asNumber(-1.0) == 0.0, "MCP material: file.undo brings the value back");
  check(run("mat.list", Perm::Read) && run.data["materials"].items().size() >= 1, "MCP material: list");
  check(!run("mat.delete OuroMcp") && run.code == "denied" && fs::exists(material_asset::pathFor(root, "OuroMcp")), "MCP material: delete needs confirmation");

  // O material aberto no Inspector e regravado a cada clique: tem de acompanhar o que o comando mudou.
  ed.selectedMaterialPath = "Materials/OuroMcp.json";
  check(run("mat.set OuroMcp metallic 0.5") && ed.selectedMaterialAsset.metallic == 0.5f, "MCP material: the Inspector copy follows the file");
  check(run("mat.delete OuroMcp", Perm::Danger) && run.data["usedByCount"].asNumber() == 1.0 && ed.selectedMaterialPath.empty() && !fs::exists(material_asset::pathFor(root, "OuroMcp")), "MCP material: delete goes to the trash and tells who used it");
  check(run("file.undo") && ed.materials.find(root, "OuroMcp"), "MCP material: file.undo brings a deleted material back");
  check(run("mat.assign MatBox \"\"") && used().empty(), "MCP material: an empty name takes the material off");

  // Copia pelo sistema de arquivos: editar a copia nao pode gravar no original.
  std::error_code ec;
  std::string err;
  const fs::path original = material_asset::pathFor(root, "OuroMcp"), copy = material_asset::pathFor(root, "OuroMcp_copy");
  fs::copy_file(original, copy, ec);
  material_asset::MaterialAsset c, o;
  check(material_asset::load(copy.string(), c, err) && c.name == "OuroMcp_copy", "material: the name is the file name");
  c.roughness = 0.125f;
  check(material_asset::save(root, c, err) && material_asset::load(original.string(), o, err) && o.roughness == 1.f, "material: editing a copy keeps the original");
  const std::string rel = material_asset::createNew(root, c, err);
  check(!rel.empty() && fs::is_regular_file(ed.project.resolve(rel)) && c.name == fs::path(rel).stem().string(), "material: New material writes a usable file");
  const std::string second = material_asset::createNew(root, c, err);
  check(!second.empty() && second != rel, "material: New material never reuses a name");
  for (const std::string& r : {rel, second}) fs::remove(ed.project.resolve(r), ec);
  fs::remove(original, ec);
  fs::remove(copy, ec);
  ed.materials.invalidate();
}

template <class Check>
inline void runMcpAssetChecks(Editor& ed, const std::string& samplesDir, Check&& check) {
  using console_cmd::Perm;
  const UndoState before = ed.captureState();
  clearScene(ed.scene, true);
  ed.undoReset();
  McpRun run{consoleHostOf(ed), {}, {}, {}};
  runMcpMaterialChecks(ed, run, check);

  std::error_code ec;
  const fs::path dir = ed.project.root / "Assets" / "McpTeste";
  fs::create_directories(dir, ec);
  for (const char* f : {"piramide.gltf", "textura_xadrez.png"}) fs::copy_file(fs::path(samplesDir) / f, dir / f, fs::copy_options::overwrite_existing, ec);
  const auto refused = [&](const char* cmd, const char* code) { return !run(cmd, Perm::Danger) && run.code == code; };
  auto& w = ed.scene.world();

  check(run("asset.list Assets/McpTeste", Perm::Read) && run.data["total"].asNumber() == 2.0 && run("asset.list Assets/McpTeste model", Perm::Read) && run.data["total"].asNumber() == 1.0, "MCP asset: list by folder and kind");
  check(run("asset.info Assets/McpTeste/piramide.gltf", Perm::Read) && run.data["triangles"].asNumber() > 0.0 && run.data["max"].items().size() == 3, "MCP asset: info of a model");
  check(run("asset.info Assets/McpTeste/textura_xadrez.png", Perm::Read) && run.data["width"].asNumber() > 0.0, "MCP asset: info of an image");
  const std::size_t live = w.liveCount();
  check(run("asset.spawn_model Assets/McpTeste/piramide.gltf 1 2 3") && w.liveCount() > live && run.data["objects"].asNumber() == static_cast<double>(w.liveCount() - live), "MCP asset: spawn a model");
  const Transform* t = w.get<Transform>(ed.selected);
  check(t && t->pos[0] == 1.f && t->pos[1] == 2.f && t->pos[2] == 3.f, "MCP asset: the model is where it was asked");
  check(run("asset.info Assets/McpTeste/piramide.gltf", Perm::Read) && run.data["usedByCount"].asNumber() >= 1.0, "MCP asset: info tells who uses it");
  check(run("asset.reload Assets/McpTeste/piramide.gltf") && ed.lib.model("Assets/McpTeste/piramide.gltf"), "MCP asset: reload");
  check(!run("asset.delete Assets/McpTeste/piramide.gltf") && run.code == "denied", "MCP asset: delete needs confirmation");
  check(run("asset.delete Assets/McpTeste/piramide.gltf", Perm::Danger) && !fs::exists(dir / "piramide.gltf") && run("file.undo") && fs::exists(dir / "piramide.gltf") && ed.lib.model("Assets/McpTeste/piramide.gltf"),
        "MCP asset: delete goes to the trash and file.undo brings it back");
  check(run("undo.run") && w.liveCount() == live, "MCP asset: undo removes the model from the scene");
  writeTextFile(dir / "ruim.glb", "nao e um modelo");
  check(refused("asset.spawn_model Assets/McpTeste/ruim.glb", "error") && refused("asset.spawn_model Assets/McpTeste/textura_xadrez.png", "bad_arg") && w.liveCount() == live, "MCP asset: a broken model leaves no empty object");
  check(refused("asset.delete Assets/../project.json", "denied") && refused("asset.delete ../fora.glb", "denied") && refused("asset.info C:/Windows/win.ini", "denied") &&
        refused("asset.list ..", "denied") && refused("asset.delete Assets/McpTeste", "not_found") && fs::exists(dir), "MCP asset: paths outside Assets and folders are refused");
  // Objeto dormente (streaming por regiao) segue como usuario do arquivo e tem o caminho trocado ao renomear.
  check(run("asset.spawn_model Assets/McpTeste/piramide.gltf 4 5 6"), "MCP asset: spawn for the dormant check");
  // O modelo nasce com um pai sem malha: quem usa o arquivo e a parte com MeshRenderer.
  tool::Entity dorm{};
  w.eachRead<MeshRenderer>([&](tool::Entity e, const MeshRenderer& m) { if (std::string(m.modelPath()) == "Assets/McpTeste/piramide.gltf") dorm = e; });
  check(w.alive(dorm), "MCP asset: the spawned model has a mesh part");
  w.setDormant(dorm, true);
  check(run("asset.info Assets/McpTeste/piramide.gltf", Perm::Read) && run.data["usedByCount"].asNumber() == 1.0, "MCP asset: a dormant object counts as a user");
  check(renameAsset(ed, "Assets/McpTeste/piramide.gltf", "piramide2.gltf").empty(), "MCP asset: rename of a file used by a dormant object");
  const MeshRenderer* mr = w.get<MeshRenderer>(dorm);
  check(mr && std::string(mr->modelPath()).find("piramide2.gltf") != std::string::npos, "MCP asset: the dormant object follows the new name");
  check(run("asset.info Assets/McpTeste/piramide2.gltf", Perm::Read) && run.data["usedByCount"].asNumber() == 1.0, "MCP asset: the use list still finds the dormant object");
  check(renameAsset(ed, "Assets/McpTeste/piramide2.gltf", "piramide.gltf").empty(), "MCP asset: rename back");
  w.setDormant(dorm, false);
  check(run("play") && refused("asset.spawn_model Assets/McpTeste/piramide.gltf", "denied") && refused("asset.delete Assets/McpTeste/piramide.gltf", "denied") && refused("asset.reload Assets/McpTeste/piramide.gltf", "denied") && run("stop"),
        "MCP asset: refused during Play");
  ed.lib.clear();
  fs::remove_all(dir, ec);
  touchAssets();
  ed.restoreState(before);
}

}  // namespace editor
