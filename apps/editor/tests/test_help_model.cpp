// Modelo da janela Help (SpriteUI): blocos do texto, busca por idioma, topico aberto e edicao da busca.
// Nao usa SDL. Roda no ctest como Editor.HelpModel.
#include "help_model.hpp"
#include "script_keys.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <set>
#include <string>

namespace {

using editor::help::Block;
using editor::help::BlockKind;
using editor::help::HelpModel;
using editor::help::SearchKey;

int run = 0;
int failed = 0;
const char* current = "";

void Check(bool ok, const char* expr) {
  ++run;
  if (!ok) {
    ++failed;
    std::fprintf(stderr, "[FAIL] %s: %s\n", current, expr);
  }
}
#define CHECK(expr) Check((expr), #expr)

bool Contains(const std::vector<std::size_t>& indices, std::size_t value) {
  for (std::size_t i : indices) {
    if (i == value) return true;
  }
  return false;
}

void TypeInSearch(HelpModel& model, const std::string& text) {
  model.SetSearchFocus(true);
  model.InsertSearchText(text);
}

void TestParseBodyBlocks() {
  current = "TestParseBodyBlocks";
  const auto blocks = editor::help::ParseBody("# Titulo\nTexto\n- item\n```\nlinha 1\nlinha 2\n```\n");
  CHECK(blocks.size() == 4);
  CHECK(blocks[0].kind == BlockKind::Heading && blocks[0].text == "Titulo");
  CHECK(blocks[1].kind == BlockKind::Paragraph && blocks[1].text == "Texto");
  CHECK(blocks[2].kind == BlockKind::Bullet && blocks[2].text == "item");
  CHECK(blocks[3].kind == BlockKind::Code && blocks[3].text == "linha 1\nlinha 2");
}

void TestParseBodySkipsBlankLinesAndDropsOpenCode() {
  current = "TestParseBodySkipsBlankLinesAndDropsOpenCode";
  CHECK(editor::help::ParseBody("\n\nSo texto\n\n").size() == 1);
  CHECK(editor::help::ParseBody("```\nsem fechamento").empty());
}

void TestVisibleTopicsWithoutSearchShowsAll() {
  current = "TestVisibleTopicsWithoutSearchShowsAll";
  HelpModel model;
  CHECK(model.VisibleTopics().size() == editor::helpTopics().size());
}

void TestSearchMatchesTitleCaseInsensitive() {
  current = "TestSearchMatchesTitleCaseInsensitive";
  HelpModel model;
  TypeInSearch(model, "GETTING STARTED");
  CHECK(Contains(model.VisibleTopics(), 0));   // topico "start" tem o titulo "Getting started"
}

void TestSearchIgnoresAccents() {
  current = "TestSearchIgnoresAccents";
  HelpModel plain, accented;
  plain.SetPortuguese(true);
  accented.SetPortuguese(true);
  TypeInSearch(plain, "FISICA (newtoon)");
  TypeInSearch(accented, "f\xC3\xADsica (Newtoon)");
  CHECK(!plain.VisibleTopics().empty());
  CHECK(plain.VisibleTopics() == accented.VisibleTopics());
}

void TestSearchWithoutMatchShowsNothing() {
  current = "TestSearchWithoutMatchShowsNothing";
  HelpModel model;
  TypeInSearch(model, "zz-sem-resultado-zz");
  CHECK(model.VisibleTopics().empty());
}

void TestSearchUsesOnlyActiveLanguage() {
  current = "TestSearchUsesOnlyActiveLanguage";
  HelpModel model;
  model.SetPortuguese(true);
  TypeInSearch(model, "getting started");   // so existe em ingles
  CHECK(model.VisibleTopics().empty());
}

void TestOpenKnownTopicSelectsIt() {
  current = "TestOpenKnownTopicSelectsIt";
  HelpModel model;
  const std::string id = editor::helpTopics()[3].id;
  model.Open(id);
  CHECK(model.SelectedIndex() == 3);
  CHECK(model.Current().id == id);
}

void TestOpenUnknownTopicKeepsCurrent() {
  current = "TestOpenUnknownTopicKeepsCurrent";
  HelpModel model;
  model.SelectTopic(2);
  model.Open("topico-que-nao-existe");
  CHECK(model.SelectedIndex() == 2);
}

void TestCurrentTitleFollowsLanguage() {
  current = "TestCurrentTitleFollowsLanguage";
  HelpModel model;
  CHECK(std::string(model.CurrentTitle()) == "Getting started");
  model.SetPortuguese(true);
  CHECK(std::string(model.CurrentTitle()) == "Primeiros passos");
}

void TestSelectedTopicStaysWhenSearchHidesIt() {
  current = "TestSelectedTopicStaysWhenSearchHidesIt";
  HelpModel model;
  model.SelectTopic(0);
  TypeInSearch(model, "zz-sem-resultado-zz");
  CHECK(model.SelectedIndex() == 0);
  CHECK(!model.CurrentBlocks().empty());
}

void TestSearchEditingKeys() {
  current = "TestSearchEditingKeys";
  HelpModel model;
  TypeInSearch(model, "abc");
  model.PressSearch(SearchKey::Backspace, false);
  CHECK(model.SearchText() == "ab");
  model.PressSearch(SearchKey::Left, false);
  model.PressSearch(SearchKey::Delete, false);
  CHECK(model.SearchText() == "a");
}

void TestSearchIgnoresTextWithoutFocus() {
  current = "TestSearchIgnoresTextWithoutFocus";
  HelpModel model;
  model.InsertSearchText("abc");
  CHECK(model.SearchText().empty());
  model.SetSearchFocus(true);
  model.InsertSearchText("abc");
  model.SetSearchFocus(false);
  model.InsertSearchText("x");
  CHECK(model.SearchText() == "abc");
}

// ---- Conteudo da ajuda (help_content.hpp) ------------------------------------------------------------

// Todos os textos de um topico: titulo e corpo nos idiomas preenchidos.
std::vector<std::string> Bodies(const editor::HelpTopic& t) {
  std::vector<std::string> out{t.bodyEn, t.bodyPt};
  if (t.bodyEs) out.push_back(t.bodyEs);
  return out;
}

const editor::HelpTopic* Find(const std::string& id) {
  for (const editor::HelpTopic& t : editor::helpTopics()) {
    if (id == t.id) return &t;
  }
  return nullptr;
}

// Falha com o id do topico na mensagem.
void CheckTopic(bool ok, const editor::HelpTopic& t, const std::string& what) {
  const std::string msg = std::string(t.id) + ": " + what;
  Check(ok, msg.c_str());
}

void TestTopicIdsAreUniqueAndTextsFilled() {
  current = "TestTopicIdsAreUniqueAndTextsFilled";
  std::set<std::string> ids;
  for (const editor::HelpTopic& t : editor::helpTopics()) {
    CheckTopic(ids.insert(t.id).second, t, "id repetido");
    CheckTopic(*t.titleEn && *t.titlePt && *t.bodyEn && *t.bodyPt, t, "titulo ou corpo vazio");
  }
}

// Cada grupo aparece uma vez na lista (a janela repete o titulo do grupo quando ele muda).
void TestGroupsAreContiguous() {
  current = "TestGroupsAreContiguous";
  std::set<std::string> seen;
  std::string last;
  for (const editor::HelpTopic& t : editor::helpTopics()) {
    if (last == t.group) continue;
    last = t.group;
    CheckTopic(seen.insert(last).second, t, "grupo partido em dois");
  }
}

// Ids que o editor abre ("?" de cada janela e F1): lidos do proprio codigo do editor.
void TestEveryOpenedIdExists() {
  current = "TestEveryOpenedIdExists";
  namespace fs = std::filesystem;
  int found = 0;
  for (const auto& file : fs::directory_iterator(fs::path(__FILE__).parent_path().parent_path())) {
    const std::string ext = file.path().extension().string();
    if (ext != ".cpp" && ext != ".hpp") continue;
    std::ifstream in(file.path(), std::ios::binary);
    const std::string src((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    for (const std::string mark : {"openHelp(\"", ".help = \""}) {
      for (std::size_t p = src.find(mark); p != std::string::npos; p = src.find(mark, p + 1)) {
        const std::size_t a = p + mark.size();
        const std::string id = src.substr(a, src.find('"', a) - a);
        ++found;
        const std::string msg = file.path().filename().string() + " abre um id que nao existe: " + id;
        Check(Find(id) != nullptr, msg.c_str());
      }
    }
  }
  CHECK(found >= 20);
}

void TestCodeFencesAreClosed() {
  current = "TestCodeFencesAreClosed";
  for (const editor::HelpTopic& t : editor::helpTopics()) {
    for (const std::string& body : Bodies(t)) {
      int fences = 0;
      for (const std::string& line : editor::help::SplitLines(body)) {
        if (line.rfind("```", 0) == 0) ++fences;
      }
      CheckTopic(fences % 2 == 0, t, "cerca ``` sem par");
    }
  }
}

// Nomes de coisas que nao existem mais no editor.
void TestNoRemovedNames() {
  current = "TestNoRemovedNames";
  for (const editor::HelpTopic& t : editor::helpTopics()) {
    for (const std::string& body : Bodies(t)) {
      for (const char* name : {"Shader Graph", "Wall-mask", "Add Physics", "Add Tool", "Settings > Tags", ".tmat", "AddForce"}) {
        CheckTopic(body.find(name) == std::string::npos, t, std::string("nome removido: ") + name);
      }
    }
  }
}

// O leitor desenha de U+0020 a U+017F (text_atlas_set.hpp). O MSVC sem /utf-8 copia os bytes: confere que chegam inteiros.
void TestTextsAreUtf8TheFontCanDraw() {
  current = "TestTextsAreUtf8TheFontCanDraw";
  for (const editor::HelpTopic& t : editor::helpTopics()) {
    std::vector<std::string> texts = Bodies(t);
    texts.insert(texts.end(), {t.titleEn, t.titlePt});
    for (const std::string& s : texts) {
      bool ok = true;
      for (std::size_t i = 0; i < s.size() && ok; ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) continue;
        ok = c >= 0xC2 && c <= 0xC5 && i + 1 < s.size() && (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80;
        ++i;
      }
      CheckTopic(ok, t, "byte fora de UTF-8 ou de U+017F");
    }
  }
  const editor::HelpTopic* learn = Find("learn");
  CHECK(learn && std::string(learn->bodyPt).find("\xC3\xA3") != std::string::npos);   // "a" com til chega como UTF-8
}

// Tecla que o host de script nao le nunca dispara: os exemplos so usam as de script_keys.hpp.
void TestScriptExamplesUseKnownKeys() {
  current = "TestScriptExamplesUseKnownKeys";
  for (const editor::HelpTopic& t : editor::helpTopics()) {
    for (const std::string& body : Bodies(t)) {
      for (const std::string call : {"keyDown", "keyPressed"}) {
        for (std::size_t p = body.find(call); p != std::string::npos; p = body.find(call, p + 1)) {
          const std::size_t end = body.find(')', p), open = body.find('"', p);
          if (open == std::string::npos || open > end) continue;
          const std::string key = body.substr(open + 1, body.find('"', open + 1) - open - 1);
          CheckTopic(editor::isScriptKey(key), t, "tecla que o script nao le: " + key);
        }
      }
    }
  }
}

// O roteiro, o glossario e os problemas comuns ficam em Basics; o roteiro cita topicos pelo titulo exato.
void TestBeginnerTopics() {
  current = "TestBeginnerTopics";
  for (const char* id : {"learn", "help_fix", "glossary"}) {
    const editor::HelpTopic* t = Find(id);
    Check(t && std::string(t->group) == "Basics", id);
  }
  const editor::HelpTopic* learn = Find("learn");
  if (!learn) return;
  for (const bool pt : {false, true}) {
    const std::string body = pt ? learn->bodyPt : learn->bodyEn;
    int cited = 0;
    for (std::size_t a = body.find('"'); a != std::string::npos; a = body.find('"', a)) {
      const std::size_t b = body.find('"', a + 1);
      const std::string title = body.substr(a + 1, b - a - 1);
      bool exists = false;
      for (const editor::HelpTopic& t : editor::helpTopics()) exists = exists || title == editor::help::TitleOf(t, pt);
      CheckTopic(exists, *learn, "titulo citado nao existe: " + title);
      ++cited;
      a = b + 1;
    }
    CheckTopic(cited >= 10, *learn, "roteiro cita poucos topicos");
  }
}

// Comando novo na sintaxe facil sem linha na cola da Ajuda = teste vermelho.
void TestEveryEasyCommandIsInTheCheatSheet() {
  current = "TestEveryEasyCommandIsInTheCheatSheet";
  namespace fs = std::filesystem;
  const editor::HelpTopic* sheet = Find("easy_all");
  Check(sheet != nullptr, "easy_all");
  if (!sheet) return;
  const fs::path root = fs::path(__FILE__).parent_path().parent_path().parent_path().parent_path();
  const std::set<std::string> inner{"forward", "clampAxis", "v13", "isOn", "sceneCall"};   // apoio, nao comando
  const std::regex decl(R"(^inline [\w:&]+ (\w+)\()");
  int found = 0;
  for (const auto& file : fs::directory_iterator(root / "engine/core/include/tool/core/easy")) {
    std::ifstream in(file.path());
    for (std::string line; std::getline(in, line);) {
      std::smatch m;
      if (!std::regex_search(line, m, decl) || inner.count(m[1])) continue;
      ++found;
      for (const std::string& body : Bodies(*sheet))
        CheckTopic(body.find(m[1].str() + "(") != std::string::npos, *sheet, "comando sem linha na cola: " + m[1].str());
    }
  }
  CHECK(found >= 25);
}

void TestUiCppHelp() {
  current = "TestUiCppHelp";
  for (const char* id : {"canvas", "scripts_ui_cpp"}) {
    const editor::HelpTopic* t = Find(id);
    Check(t != nullptr, id);
    if (!t) continue;
    for (const std::string& body : Bodies(*t)) {
      Check(body.find("self.game.set") != std::string::npos, "usa self.game.set (ABI 9)");
      Check(body.find("tool::Object") != std::string::npos, "usa tool::Object (ABI 9)");
      Check(body.find("tool::state") != std::string::npos, "usa tool::state (ABI 9)");
    }
  }
}

void TestNarrativeHelpMentionsActionsAndIds() {
  current = "TestNarrativeHelpMentionsActionsAndIds";
  const editor::HelpTopic* t = Find("narrative");
  Check(t != nullptr, "narrative");
  if (!t) return;
  for (const std::string& body : Bodies(*t)) {
    for (const char* key : {"#N", "id:N", "setPos", "setRot", "setScale", "getParam", "select", "pos.x|"}) {
      Check(body.find(key) != std::string::npos, key);
    }
    Check(body.find("|pos|") == std::string::npos, "sem |pos|");
  }
}

}  // namespace

int main() {
  TestParseBodyBlocks();
  TestParseBodySkipsBlankLinesAndDropsOpenCode();
  TestVisibleTopicsWithoutSearchShowsAll();
  TestSearchMatchesTitleCaseInsensitive();
  TestSearchIgnoresAccents();
  TestSearchWithoutMatchShowsNothing();
  TestSearchUsesOnlyActiveLanguage();
  TestOpenKnownTopicSelectsIt();
  TestOpenUnknownTopicKeepsCurrent();
  TestCurrentTitleFollowsLanguage();
  TestSelectedTopicStaysWhenSearchHidesIt();
  TestSearchEditingKeys();
  TestSearchIgnoresTextWithoutFocus();
  TestTopicIdsAreUniqueAndTextsFilled();
  TestGroupsAreContiguous();
  TestEveryOpenedIdExists();
  TestCodeFencesAreClosed();
  TestNoRemovedNames();
  TestTextsAreUtf8TheFontCanDraw();
  TestScriptExamplesUseKnownKeys();
  TestBeginnerTopics();
  TestEveryEasyCommandIsInTheCheatSheet();
  TestUiCppHelp();
  TestNarrativeHelpMentionsActionsAndIds();
  std::printf("Editor.HelpModel: %d checks, %d failed\n", run, failed);
  return failed == 0 ? 0 : 1;
}
