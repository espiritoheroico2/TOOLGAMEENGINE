// Troca de caminhos ao renomear e nome da copia ao duplicar (asset_refs.hpp). Sem janela. Roda como Editor.AssetRefs.
#include "asset_refs.hpp"

#include <cstdio>

namespace ar = editor::asset_refs;
static int g_fail = 0;
static void check(bool ok, const char* what) { if (!ok) { std::printf("FALHOU: %s\n", what); ++g_fail; } }

static void testRenameInText() {
  std::string t = R"({"normalMap":"Assets/a.png","path":"Assets/a.png.bak","x":["Assets/a.png/b"],"note":"see Assets/a.png"})";
  check(ar::renameInText(t, "Assets/a.png", "Assets/b.png"), "text: reports the change");
  check(t == R"({"normalMap":"Assets/b.png","path":"Assets/a.png.bak","x":["Assets/b.png/b"],"note":"see Assets/a.png"})", "text: only whole paths change");
  std::string spaced = "{\n  \"image\" : \"Assets/Art/h.png\"\n}\n";
  check(ar::renameInText(spaced, "Assets/Art", "Assets/Arte") && spaced == "{\n  \"image\" : \"Assets/Arte/h.png\"\n}\n", "text: a folder keeps the file layout");
  std::string same = R"({"a":1})";
  check(!ar::renameInText(same, "Assets/a", "Assets/b") && !ar::renameInText(same, "", "x"), "text: nothing to change");

  // BUG-300: normalMap, script, animator, rig, canvas e texturas dentro de material.
  std::string comp = R"({"mesh":{"normalMap":"Assets/n.png"},"script":{"path":"Assets/s.tool.cpp"},"animator":{"graph":"Assets/a.anim.json"},"rigComp":{"rig":"Assets/r.rig.json"},"canvas":{"elems":[{"image":"Assets/ui.png","slotBackImage":"Assets/sb.png","slotFrontImage":"Assets/sf.png"}]}})";
  check(ar::renameInText(comp, "Assets/n.png", "Assets/n2.png") && comp.find("\"Assets/n2.png\"") != std::string::npos, "bug300: normalMap");
  check(ar::renameInText(comp, "Assets/s.tool.cpp", "Assets/s2.tool.cpp") && comp.find("\"Assets/s2.tool.cpp\"") != std::string::npos, "bug300: script");
  check(ar::renameInText(comp, "Assets/a.anim.json", "Assets/a2.anim.json") && comp.find("\"Assets/a2.anim.json\"") != std::string::npos, "bug300: animator");
  check(ar::renameInText(comp, "Assets/r.rig.json", "Assets/r2.rig.json") && comp.find("\"Assets/r2.rig.json\"") != std::string::npos, "bug300: rig");
  check(ar::renameInText(comp, "Assets/ui.png", "Assets/ui2.png") && comp.find("\"Assets/ui2.png\"") != std::string::npos, "bug300: canvas image");
  std::string mat = R"({"name":"Ouro","texture":"Assets/tex.png","normalMap":"Assets/n.png","shaderGraph":"Materials/g.shadernodes.json"})";
  check(ar::renameInText(mat, "Assets/tex.png", "Assets/tex2.png") && mat.find("\"Assets/tex2.png\"") != std::string::npos, "bug300: material texture");
}

static void testRenameMaterial() {
  auto j = *tool::Json::parse(R"({"entities":[{"name":"Ouro","tags":["Ouro"],"mesh":{"material":"Ouro"},"meshSlots":{"materials":["","Ouro","Prata"]}}]})");
  check(ar::renameMaterial(j, "Ouro", "Ouro velho"), "material: reports the change");
  const tool::Json& e = j["entities"].items()[0];
  check(e["mesh"]["material"].asString() == "Ouro velho" && e["meshSlots"]["materials"].items()[1].asString() == "Ouro velho", "material: mesh and slots follow");
  check(e["name"].asString() == "Ouro" && e["tags"].items()[0].asString() == "Ouro" && e["meshSlots"]["materials"].items()[2].asString() == "Prata", "material: the rest stays");
  check(ar::materialOf("Materials/Ouro.json") == "Ouro" && ar::materialOf("Assets/Ouro.json").empty() && ar::materialOf("Materials/a.png").empty(), "material: name from the path");
  check(ar::materialOf("Materials/g.shadernodes.json").empty() && ar::materialOf("Materials/g.shadergraph.json").empty(), "material: ignores shader graphs");
}

static void testCopyName() {
  check(ar::copyName("Hero.tool.cpp", 1, false) == "Hero_copy.tool.cpp", "copy: script stays a script");
  check(ar::copyName("Legacy.tool.js", 1, false) == "Legacy_copy.tool.js", "copy: legacy script stays a script");
  check(ar::copyName("Main.scene.json", 2, false) == "Main_copy2.scene.json", "copy: scene stays a scene");
  check(ar::copyName("Walk.anim.json", 1, false) == "Walk_copy.anim.json", "copy: anim stays anim");
  check(ar::copyName("Body.rig.json", 1, false) == "Body_copy.rig.json", "copy: rig stays rig");
  check(ar::copyName("Hud.canvas.json", 1, false) == "Hud_copy.canvas.json", "copy: canvas stays canvas");
  check(ar::copyName("Intro.narrative.json", 1, false) == "Intro_copy.narrative.json", "copy: narrative stays narrative");
  check(ar::copyName("Hero.png.sprite.json", 1, false) == "Hero.png_copy.sprite.json", "copy: sprite stays sprite");
  check(ar::copyName("Glow.shadernodes.json", 1, false) == "Glow_copy.shadernodes.json", "copy: shadernodes stays shadernodes");
  check(ar::copyName("a.png", 1, false) == "a_copy.png" && ar::copyName("v1.2.png", 1, false) == "v1.2_copy.png", "copy: single extension");
  check(ar::copyName("Art.v2", 1, true) == "Art.v2_copy" && ar::copyName("LICENSE", 1, false) == "LICENSE_copy", "copy: folder and no extension");
}

int main() {
  testRenameInText();
  testRenameMaterial();
  testCopyName();
  std::printf("%s\n", g_fail ? "FALHAS" : "ok: asset refs");
  return g_fail ? 1 : 0;
}
