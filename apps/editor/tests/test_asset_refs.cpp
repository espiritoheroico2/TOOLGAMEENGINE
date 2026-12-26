// Troca de caminhos ao renomear e nome da copia ao duplicar (asset_refs.hpp). Sem janela. Roda como Editor.AssetRefs.
#include "asset_refs.hpp"

#include <cstdio>

namespace ar = editor::asset_refs;
static int g_fail = 0;
static void check(bool ok, const char* what) { if (!ok) { std::printf("FALHOU: %s\n", what); ++g_fail; } }

int main() {
  { // texto: o caminho inteiro e o prefixo de pasta mudam; nome parecido e chave ficam
    std::string t = R"({"normalMap":"Assets/a.png","path":"Assets/a.png.bak","x":["Assets/a.png/b"],"note":"see Assets/a.png"})";
    check(ar::renameInText(t, "Assets/a.png", "Assets/b.png"), "text: reports the change");
    check(t == R"({"normalMap":"Assets/b.png","path":"Assets/a.png.bak","x":["Assets/b.png/b"],"note":"see Assets/a.png"})", "text: only whole paths change");
    std::string spaced = "{\n  \"image\" : \"Assets/Art/h.png\"\n}\n";
    check(ar::renameInText(spaced, "Assets/Art", "Assets/Arte") && spaced == "{\n  \"image\" : \"Assets/Arte/h.png\"\n}\n", "text: a folder keeps the file layout");
    std::string same = R"({"a":1})";
    check(!ar::renameInText(same, "Assets/a", "Assets/b") && !ar::renameInText(same, "", "x"), "text: nothing to change");
  }
  { // material: so onde ele e usado; objeto e etiqueta de mesmo nome ficam
    auto j = *tool::Json::parse(R"({"entities":[{"name":"Ouro","tags":["Ouro"],"mesh":{"material":"Ouro"},"meshSlots":{"materials":["","Ouro","Prata"]}}]})");
    check(ar::renameMaterial(j, "Ouro", "Ouro velho"), "material: reports the change");
    const tool::Json& e = j["entities"].items()[0];
    check(e["mesh"]["material"].asString() == "Ouro velho" && e["meshSlots"]["materials"].items()[1].asString() == "Ouro velho", "material: mesh and slots follow");
    check(e["name"].asString() == "Ouro" && e["tags"].items()[0].asString() == "Ouro" && e["meshSlots"]["materials"].items()[2].asString() == "Prata", "material: the rest stays");
    check(ar::materialOf("Materials/Ouro.json") == "Ouro" && ar::materialOf("Assets/Ouro.json").empty() && ar::materialOf("Materials/a.png").empty(), "material: name from the path");
  }
  check(ar::copyName("Hero.tool.cpp", 1, false) == "Hero_copy.tool.cpp", "copy: script stays a script");
  check(ar::copyName("Main.scene.json", 2, false) == "Main_copy2.scene.json", "copy: scene stays a scene");
  check(ar::copyName("a.png", 1, false) == "a_copy.png" && ar::copyName("v1.2.png", 1, false) == "v1.2_copy.png", "copy: single extension");
  check(ar::copyName("Art.v2", 1, true) == "Art.v2_copy" && ar::copyName("LICENSE", 1, false) == "LICENSE_copy", "copy: folder and no extension");
  std::printf("%s\n", g_fail ? "FALHAS" : "ok: asset refs");
  return g_fail ? 1 : 0;
}
