// Busca e presos da Hierarchy (hierarchy_filter.hpp, hierarchy_pins.hpp e o uso deles em hierarchy_model.hpp).
// Sem janela. Roda no ctest como Editor.HierarchyFilter.
#include "hierarchy_model.hpp"

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace editor::hierarchy_model;
namespace hf = editor::hierarchy_filter;
namespace Wd = ToolEngine::SpriteUi::Widgets;

int run = 0;
int failed = 0;

void Check(bool ok, const char* expr, int line) {
    ++run;
    if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr); }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)

Item Obj(Id id, Id parent, const std::string& label, Kind kind = Kind::Object, bool mesh = false, bool script = false) {
    Item item;
    item.id = id; item.parent = parent; item.label = label; item.kind = kind; item.hasMesh = mesh; item.hasScript = script;
    return item;
}

// Bar (1) > Balcao (2) > Lampada bar (3, luz); Rua (4) > Poste (5, luz); tri (6); Vida (7, canvas); Olho (8, camera).
std::vector<Item> Scene() {
    return {Obj(1, NoId, "Bar"), Obj(2, 1, "Balcao", Kind::Object, true), Obj(3, 2, "Lampada bar", Kind::Light), Obj(4, NoId, "Rua"),
            Obj(5, 4, "Poste", Kind::Light), Obj(6, NoId, "tri", Kind::Object, true, true), Obj(7, NoId, "Vida", Kind::Canvas), Obj(8, NoId, "Olho", Kind::Camera)};
}

std::vector<Id> Rows(const HierarchyModel& m) {
    std::vector<Id> out;
    for (std::size_t r = 0; r < m.RowCount(); ++r) out.push_back(m.IdOfRow(r));
    return out;
}
using Ids = std::vector<Id>;

bool Matches(const char* text, const Item& item) { return hf::Parse(text).matches(item); }

void TestRules() {
    const Item lamp = Obj(1, NoId, "Lampada BAR", Kind::Light), cube = Obj(2, NoId, "Cubo", Kind::Object, true), tri = Obj(3, NoId, "Tri", Kind::Object, true, true);
    CHECK(!hf::Parse("").active() && !hf::Parse("   ").active());
    CHECK(Matches("bar", lamp) && Matches("BAR", lamp) && !Matches("bar", cube));
    CHECK(Matches("tri", lamp) && Matches("TRI", lamp) && !Matches("tri", tri));
    CHECK(Matches("\"tri\"", tri) && !Matches("\"tri\"", lamp));
    CHECK(Matches("tri bar", lamp) && !Matches("tri rua", lamp));
    CHECK(Matches("circle", cube) && !Matches("circle", lamp));
    CHECK(Matches("mesh", cube) && !Matches("mesh", lamp) && Matches("mesh script", tri) && !Matches("mesh script", cube));
    CHECK(Matches("tri circle", lamp) && Matches("tri circle", cube));   // duas formas mostram as duas
    CHECK(!Matches("tri circle", Obj(4, NoId, "x", Kind::Camera)));
    CHECK(Matches("\"lampada bar", lamp));   // aspas ainda abertas
    CHECK(Matches("ab", Obj(5, NoId, "Tabela")) && !hf::Parse("\"\"").active());
}

void TestKindWordsAndAccents() {
    CHECK(Matches("audio", Obj(1, NoId, "Som", Kind::Audio)) && Matches("\xC3\x81UDIO", Obj(1, NoId, "Som", Kind::Audio)));
    CHECK(!Matches("circle", Obj(1, NoId, "Som", Kind::Audio)) && !Matches("circle", Obj(1, NoId, "Fogo", Kind::Particles)));
    CHECK(Matches("dots", Obj(1, NoId, "Fogo", Kind::Particles)) && Matches("diamond", Obj(1, NoId, "Som", Kind::Audio)));
    CHECK(Matches("ring", Obj(1, NoId, "Olho", Kind::Camera)) && Matches("quad", Obj(1, NoId, "Vida", Kind::Canvas)));
    CHECK(Matches("\xC3\xA1rvore", Obj(1, NoId, "\xC3\x81rvore")));   // acento maiusculo e minusculo
    CHECK(hf::IsHelp("help") && hf::IsHelp(" AJUDA ") && !hf::IsHelp("helper") && !hf::IsHelp("\"help\""));
    CHECK(!hf::Parse("help").active());
    CHECK(Matches("\"help\"", Obj(1, NoId, "Help me")));
}

void TestResultsKeepTheirParents() {
    HierarchyModel m;
    m.Sync(Scene());
    CHECK(m.SetFilter(hf::Parse("tri")));
    CHECK((Rows(m) == Ids{1, 2, 3, 4, 5}));
    CHECK(m.OnlyPath(*m.Find(1)) && m.OnlyPath(*m.Find(2)) && !m.OnlyPath(*m.Find(3)));
    CHECK(m.SetFilter(hf::Parse("tri bar")) && (Rows(m) == Ids{1, 2, 3}));
    CHECK(m.SetFilter(hf::Parse("xyz")) && m.RowCount() == 0);
    CHECK(!m.SetFilter(hf::Parse("xyz")));   // mesmo filtro: nada a refazer
}

void TestClearingGivesTheSameTreeBack() {
    HierarchyModel m;
    m.Sync(Scene());
    (void)m.Toggle(2);      // recolhido pelo usuario
    m.TogglePin(4);         // preso
    const Ids before = Rows(m);
    CHECK((before == Ids{1, 2, 4, 6, 7, 8}));
    m.SetFilter(hf::Parse("tri"));
    CHECK((Rows(m) == Ids{1, 2, 3, 4, 5}));   // o filtro mostra ate dentro do preso e do recolhido
    CHECK(!m.Toggle(1).selectionChanged && m.RowCount() == 5);   // seta nao mexe com o filtro ligado
    m.SetFilter({});
    CHECK(Rows(m) == before && m.Pinned(4));
}

void TestSelectingAResultSurvivesTheClear() {
    HierarchyModel m;
    m.Sync(Scene());
    (void)m.Toggle(2);
    m.SetFilter(hf::Parse("tri"));
    CHECK(m.Select(3).selectionChanged && m.Selected() == 3);
    CHECK(m.Key(Wd::TreeKey::Enter).activate == 3);
    m.SetFilter({});
    (void)m.SelectAndReveal(3);
    CHECK(m.Selected() == 3);
}

void TestSelectionOutsideTheFilterMarksNoRow() {
    HierarchyModel m;
    m.Sync(Scene());
    (void)m.Select(3);
    m.SetFilter(hf::Parse("tri"));
    (void)m.SelectAndReveal(7);   // a Scene escolheu o Canvas, que o filtro esconde
    CHECK(m.Selected() == NoId);
    m.SetFilter({});
    CHECK(m.Selected() == 7);
}

void TestNewObjectsRespectTheFilter() {
    HierarchyModel m;
    m.Sync(Scene());
    m.SetFilter(hf::Parse("mesh"));
    const std::size_t rows = m.RowCount();
    std::vector<Item> next = Scene();
    next[6].hasMesh = true;   // ganhou malha: nome e pai iguais
    m.Sync(next);
    CHECK(m.RowCount() == rows + 1);
}

void TestPinnedDoesNotOpen() {
    HierarchyModel m;
    m.Sync(Scene());
    (void)m.Select(1);
    m.TogglePin(1);
    CHECK(m.Pinned(1) && (Rows(m) == Ids{1, 4, 5, 6, 7, 8}));
    (void)m.Toggle(1);
    (void)m.Key(Wd::TreeKey::Right);
    (void)m.Key(Wd::TreeKey::Enter);
    CHECK(m.RowCount() == 6);
    (void)m.SelectAndReveal(3);   // clicado na Scene
    CHECK(m.RowCount() == 6 && m.Selected() == NoId && m.PinHiding(3) == 1);
    m.TogglePin(1);
    CHECK(m.RowCount() == 8 && m.Selected() == 3 && m.PinHiding(3) == NoId);
}

void TestReleasingRestoresWhatTheUserHad() {
    HierarchyModel m;
    m.Sync(Scene());
    (void)m.Toggle(2);      // fechado pelo usuario, dentro do que vai ser preso
    (void)m.Toggle(4);      // fechado pelo usuario e depois preso
    m.TogglePin(1);
    m.TogglePin(4);
    (void)m.Select(6);
    m.Sync(Scene());
    m.TogglePin(1);
    m.TogglePin(4);
    CHECK((Rows(m) == Ids{1, 2, 4, 6, 7, 8}));
}

// Desfazer, Stop e reabrir trocam todos os ids: o preso segue o caminho.
void TestPinsFollowThePathWhenIdsChange() {
    HierarchyModel m;
    std::vector<Item> a = {Obj(1, NoId, "Rua"), Obj(2, 1, "Poste"), Obj(3, 2, "Luz"), Obj(4, 1, "Poste"), Obj(5, 4, "Luz")};
    m.Sync(a);
    m.TogglePin(4);
    CHECK(m.Pins().TakeDirty() && !m.Pins().TakeDirty());
    const auto saved = m.Pins().Paths();
    CHECK(saved.size() == 1 && (saved[0] == PinPath{"0:Rua", "1:Poste"}));
    for (Item& i : a) { i.id += 100; if (i.parent != NoId) i.parent += 100; }
    m.Sync(a);
    CHECK(m.Pinned(104) && !m.Pinned(102) && m.RowCount() == 4);

    HierarchyModel reopened;
    reopened.LoadPins(saved);
    reopened.Sync(a);
    CHECK(reopened.Pinned(104) && reopened.RowCount() == 4 && !reopened.Pins().TakeDirty());
}

void TestPinSurvivesRenameDeleteAndUndo() {
    HierarchyModel m;
    m.Sync(Scene());
    m.TogglePin(4);
    (void)m.Pins().TakeDirty();
    std::vector<Item> renamed = Scene();
    renamed[3].label = "Avenida";
    m.Sync(renamed);
    CHECK(m.Pinned(4) && m.Pins().TakeDirty() && m.Pins().Paths()[0] == PinPath{"0:Avenida"});
    std::vector<Item> gone = renamed;
    gone.erase(gone.begin() + 3, gone.begin() + 5);
    m.Sync(gone);
    CHECK(!m.Pinned(4));
    for (Item& i : renamed) { i.id += 50; if (i.parent != NoId) i.parent += 50; }
    m.Sync(renamed);   // desfez o apagar
    CHECK(m.Pinned(54));
}

void TestUnknownPathsAreDroppedOnLoad() {
    HierarchyModel m;
    m.Sync({});
    m.LoadPins({{"0:Nao existe"}, {"sem ordem"}, {}, {"0:Bar", "0:Balcao"}});
    m.Sync(Scene());
    CHECK(m.Pinned(2) && m.Pins().Paths().size() == 1);
    CHECK((Rows(m) == Ids{1, 2, 4, 5, 6, 7, 8}));
}

// No Play o script troca o nome do objeto preso; o Stop recria a cena com o nome original e outros ids.
void TestPinSurvivesPlayAndStop() {
    HierarchyModel m;
    m.Sync(Scene());
    m.TogglePin(4);
    (void)m.Pins().TakeDirty();
    std::vector<Item> play = Scene();
    play[3].label = "Rua 2";
    m.Sync(play, true);
    CHECK(m.Pinned(4) && !m.Pins().TakeDirty());
    std::vector<Item> back = Scene();
    for (Item& i : back) { i.id += 200; if (i.parent != NoId) i.parent += 200; }
    m.Sync(back);
    CHECK(m.Pinned(204));
}

// Meta: ate 4 ms por tecla com 10 mil objetos (o tempo real sai no log; o limite do teste e folgado).
void TestTenThousandObjects() {
    std::vector<Item> items;
    for (Id g = 0; g < 1000; ++g) {
        const Id base = g * 10 + 1;
        items.push_back(Obj(base, NoId, "Predio " + std::to_string(g)));
        for (Id k = 1; k < 10; ++k) items.push_back(Obj(base + k, base + k - 1, "Janela " + std::to_string(k), k % 3 == 0 ? Kind::Light : Kind::Object, true));
    }
    HierarchyModel m;
    m.Sync(items);
    double worst = 0.0;
    for (const char* text : {"j", "ja", "jan", "janela 9", "tri", "tri 3", "predio 99", "xyz", ""}) {
        const auto t0 = std::chrono::steady_clock::now();
        m.SetFilter(hf::Parse(text));
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::printf("hierarchy filter: 10000 objects, '%s': %.2f ms, %zu rows\n", text, ms, m.RowCount());
        worst = ms > worst ? ms : worst;
    }
    CHECK(m.RowCount() == 10000);
    CHECK(worst < 100.0);
}

}  // namespace

int main() {
    TestRules();
    TestKindWordsAndAccents();
    TestResultsKeepTheirParents();
    TestClearingGivesTheSameTreeBack();
    TestSelectingAResultSurvivesTheClear();
    TestSelectionOutsideTheFilterMarksNoRow();
    TestNewObjectsRespectTheFilter();
    TestPinnedDoesNotOpen();
    TestReleasingRestoresWhatTheUserHad();
    TestPinsFollowThePathWhenIdsChange();
    TestPinSurvivesRenameDeleteAndUndo();
    TestUnknownPathsAreDroppedOnLoad();
    TestPinSurvivesPlayAndStop();
    TestTenThousandObjects();
    std::printf("hierarchy filter: %d checks, %d failed\n", run, failed);
    return failed == 0 ? 0 : 1;
}
