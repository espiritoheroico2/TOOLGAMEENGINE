// Teste do atributo //[visible] (script_vars.hpp): leitura das declaracoes, tipos, sincronizacao com o Inspector,
// troca do literal no texto do script e ida e volta no JSON da cena. Sem janela. Roda como Editor.ScriptVars.
#include "scene_components_cases.hpp"
#include "script_vars.hpp"

#include <cmath>
#include <cstdio>
#include <string>

static int g_fail = 0;
static void check(bool ok, const char* what) {
  if (!ok) { std::printf("FALHOU: %s\n", what); ++g_fail; }
}

// Cor da nevoa da Efx Area: ida e volta, faixa 0..1 e cena antiga sem a chave.
static void effectBoxFogColor() {
  tool::Scene scene; tool::World& w = scene.world();
  const tool::Entity e = w.create();
  auto& box = w.add<tool::scene::EffectBoxComp>(e, tool::scene::EffectBoxComp{});
  box.fogColor[0] = 0.1f; box.fogColor[1] = 0.25f; box.fogColor[2] = 0.5f;
  const tool::Json saved = editor::saveEntity(scene, e);
  const auto* back = w.get<tool::scene::EffectBoxComp>(editor::loadEntity(scene, saved));
  check(back && back->fogColor[0] == 0.1f && back->fogColor[1] == 0.25f && back->fogColor[2] == 0.5f, "effect box fog color survives save and load");
  const auto old = tool::Json::parse(R"({"effectBox":{"overrideFog":true}})");
  const auto* def = w.get<tool::scene::EffectBoxComp>(editor::loadEntity(scene, *old));
  check(def && def->fogColor[0] == 0.6f && def->fogColor[1] == 0.7f && def->fogColor[2] == 0.8f, "effect box without fogColor keeps the default");
  const auto bad = tool::Json::parse(R"({"effectBox":{"fogColor":[-1,2,0.5]}})");
  const auto* lim = w.get<tool::scene::EffectBoxComp>(editor::loadEntity(scene, *bad));
  check(lim && lim->fogColor[0] == 0.f && lim->fogColor[1] == 1.f && lim->fogColor[2] == 0.5f, "effect box fog color is clamped to 0..1");
}

// Fonte no estilo Lua/JS: declaracoes com //[visible], comentarios, linha em branco e uma nao marcada.
static std::string luaLikeSource() {
  return
    "// cabecalho\n"
    "//[visible]\n"
    "let speed = 3;\n"
    "// [visible]\n"
    "const title = \"Hello\";   // comentario\n"
    "//[visible]\n"
    "var active = true;\n"
    "//[visible]\n"
    "let tint = \"#FF8000\";\n"
    "let hidden = 7;\n"
    "//[visible]\n"
    "let calc = 3 + 4;\n"
    "//[visible]\n"
    "\n"
    "let afterBlank = -1.5e1;\n";
}

// Leitura das declaracoes Lua/JS: nomes, tipos e literais.
static void luaLikeDeclarations(const std::string& src) {
  using namespace editor;
  const auto d = parseVisibleVars(src);
  check(d.size() == 5, "five declarations are read (the 3 + 4 expression and the unmarked one are ignored)");
  check(d.size() >= 5 && d[0].name == "speed" && d[0].type == ScriptVarType::Number && d[0].literal == "3", "number variable");
  check(d.size() >= 5 && d[1].name == "title" && d[1].type == ScriptVarType::Text, "text variable (with '// [visible]' spacing)");
  check(d.size() >= 5 && d[2].name == "active" && d[2].type == ScriptVarType::Bool, "bool variable");
  check(d.size() >= 5 && d[3].name == "tint" && d[3].type == ScriptVarType::Color, "color variable (#RRGGBB text)");
  check(d.size() >= 5 && d[4].name == "afterBlank" && d[4].literal == "-1.5e1", "a blank line between the directive and the declaration is allowed");
}

// C++: os tipos que um script .tool.cpp usa, com o valor do Inspector de volta no formato do tipo.
static void cppTypedDeclarations() {
  using namespace editor;
  const std::string cpp =
    "//[visible]\nstatic float speed = 3.f;\n//[visible]\nint lives = 3;\n//[visible]\nconst char* title = \"Hello\";  // nome\n"
    "//[visible]\nstatic const bool active = true;\n//[visible]\nstd::string who = \"Ana\";\n//[visible]\nconst char* tint = \"#FF8000\";\n"
    "//[visible]\nunsigned long big = 16777217ul;\n//[visible]\ndouble half = 0.5;\n";
  const auto cd = parseVisibleVars(cpp);
  check(cd.size() == 8, "C++: the eight typed declarations are read");
  if (cd.size() == 8) {
    check(cd[0].name == "speed" && cd[0].literal == "3.f" && cd[1].type == ScriptVarType::Number && cd[2].type == ScriptVarType::Text &&
          cd[3].type == ScriptVarType::Bool && cd[4].name == "who" && cd[5].type == ScriptVarType::Color, "C++: names and types");
    ScriptVars cv; (void)syncScriptVars(cv, cd);
    check(applyScriptVars(cpp, cv) == cpp, "C++: an untouched value leaves the source as it was");
    cv.items[0].num = 8.5f; cv.items[1].num = 4.6f; std::snprintf(cv.items[2].text, sizeof cv.items[2].text, "%s", "Oi"); cv.items[3].flag = false;
    cv.items[7].num = 2.f;
    const std::string co = applyScriptVars(cpp, cv);
    check(co.find("static float speed = 8.5f;") != std::string::npos && co.find("int lives = 5;") != std::string::npos &&
          co.find("const char* title = \"Oi\";  // nome") != std::string::npos && co.find("bool active = false;") != std::string::npos &&
          co.find("big = 16777217ul;") != std::string::npos && co.find("double half = 2;") != std::string::npos, "C++: Inspector values reach the code in the type's format");
    cv.items[0].num = 8.f;
    check(applyScriptVars(cpp, cv).find("speed = 8.f;") != std::string::npos, "C++: a whole number keeps the float suffix");
  }
}

// Declaracoes que nao sao variavel simples (multipla, ponteiro, char, expressao...) sao ignoradas.
static void unsupportedDeclarationsAreIgnored() {
  using namespace editor;
  for (const char* no : {"float a = 1.f, b = 2.f;", "float* p = 0;", "char c = 'x';", "char name[8] = \"abc\";", "bool on = 1;", "int n = true;", "float x = f(2);", "Vec3 v = 3;", "float y{3.f};", "auto z = 3;"})
    check(parseVisibleVars(std::string("//[visible]\n") + no + "\n").empty(), no);
}

// Sincroniza com o objeto: codigo -> lista, usuario muda no Inspector, lista -> codigo, e o codigo editado vence.
static void inspectorAndCodeSync(const std::string& src, editor::ScriptVars& sv) {
  using namespace editor;
  const auto d = parseVisibleVars(src);
  check(syncScriptVars(sv, d) && sv.items.size() == 5, "first sync fills the list");
  check(sv.items[0].num == 3.f && std::string(sv.items[1].text) == "Hello" && sv.items[2].flag && std::fabs(sv.items[3].rgb[0] - 1.f) < 1e-3f, "values come from the script");
  check(!syncScriptVars(sv, d), "second sync with the same script changes nothing");

  // O usuario muda os valores no Inspector.
  sv.items[0].num = 12.5f; std::snprintf(sv.items[1].text, sizeof sv.items[1].text, "%s", "Say \"hi\""); sv.items[2].flag = false;
  sv.items[3].rgb[0] = 0.f; sv.items[3].rgb[1] = 0.f; sv.items[3].rgb[2] = 1.f;
  const std::string out = applyScriptVars(src, sv);
  check(out.find("let speed = 12.5;") != std::string::npos, "number from the Inspector reaches the script");
  check(out.find("const title = \"Say \\\"hi\\\"\";   // comentario") != std::string::npos, "text is escaped and the trailing comment stays");
  check(out.find("var active = false;") != std::string::npos, "bool from the Inspector reaches the script");
  check(out.find("let tint = \"#0000FF\";") != std::string::npos, "color from the Inspector reaches the script");
  check(out.find("let hidden = 7;") != std::string::npos && out.find("let calc = 3 + 4;") != std::string::npos, "other lines are untouched");
  const auto d2 = parseVisibleVars(out);
  check(d2.size() == 5 && d2[0].literal == "12.5", "the rewritten script is read back with the new value");

  // Mudou o codigo: o valor do codigo vence o do Inspector; variavel nova entra; variavel removida sai.
  std::string edited = src; edited.replace(edited.find("let speed = 3;"), 14, "let speed = 9;");
  check(syncScriptVars(sv, parseVisibleVars(edited)), "editing the script literal updates the list");
  check(sv.items[0].num == 9.f, "the literal edited in the code wins over the Inspector value");
  check(std::string(sv.items[1].text) == "Say \"hi\"", "an unchanged variable keeps the Inspector value");
}

// JSON da cena: ida e volta (usa o mesmo World do editor).
static void sceneRoundTrip(editor::ScriptVars& sv) {
  using namespace editor;
  tool::Scene scene; tool::World& w = scene.world();
  tool::Entity e = w.create();
  w.add<Name>(e, Name{}); w.add<ScriptVars>(e, sv);
  tool::Entity c = loadEntity(scene, saveEntity(scene, e));
  const ScriptVars* back = w.get<ScriptVars>(c);
  check(back && back->items.size() == sv.items.size() && back->items[0].num == 9.f && std::string(back->items[1].text) == "Say \"hi\"", "[visible] values survive save and load of the scene");
  w.add<EntityManagerTag>(e, EntityManagerTag{});
  tool::Entity c2 = loadEntity(scene, saveEntity(scene, e));
  check(w.has<EntityManagerTag>(c2), "the Entity Manager mark survives save and load of the scene");
}

// [ref]: variavel texto que recebe nome de objeto/asset arrastado no Inspector.
static void refVariables() {
  using namespace editor;
  const std::string rsrc = "//[ref]\nlet target = \"\";\n//[ref]\nlet n = 3;\n";
  const auto rd = parseVisibleVars(rsrc);
  check(rd.size() == 2 && rd[0].type == ScriptVarType::Ref && rd[1].type == ScriptVarType::Number, "[ref] on a text variable gives type Ref (on a number it stays a number)");
  ScriptVars rv; (void)syncScriptVars(rv, rd);
  std::snprintf(rv.items[0].text, sizeof rv.items[0].text, "%s", "Player");
  check(applyScriptVars(rsrc, rv).find("let target = \"Player\";") != std::string::npos, "dropped reference reaches the script as a string");
}

int main(int argc, char** argv) {
  // --write-scene <arquivo>: grava a cena de referencia de hoje. Confira a diferenca antes de por em tests/data.
  if (argc == 3 && std::string(argv[1]) == "--write-scene") {
    std::ofstream(argv[2], std::ios::binary) << scene_components_cases::sceneText();
    return 0;
  }
  using namespace editor;
  const std::string src = luaLikeSource();
  luaLikeDeclarations(src);
  cppTypedDeclarations();
  unsupportedDeclarationsAreIgnored();
  editor::ScriptVars sv;
  inspectorAndCodeSync(src, sv);
  sceneRoundTrip(sv);
  refVariables();

  scene_components_cases::everyComponentIsClassified(check);
  scene_components_cases::duplicateKeepsEverySavedComponent([](tool::World& w, tool::Entity e, const tool::TagMask& skip) { return cloneEntity(w, e, skip); }, check);
  scene_components_cases::sceneFileIsIdentical(check);
  effectBoxFogColor();

  if (g_fail == 0) std::printf("OK: script_vars\n");
  return g_fail == 0 ? 0 : 1;
}
