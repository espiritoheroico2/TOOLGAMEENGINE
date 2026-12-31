// PN-20 Etapa 2: testa 4 blocos (Create/Start/Update/Save), Update por frame em Play, Save ao salvar e acesso a objetos por nome/ID.
#include "editor_state.hpp"
#include "narrative_model.hpp"
#include "scene_logic.hpp"
#include "test_summary.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace {

int gFail = 0;
void check(bool ok, const char* what) {
  if (!ok) { ++gFail; std::printf("FALHOU: %s\n", what); }
}

bool hasNodeType(const editor::NarrativeModel& m, const std::string& type) {
  const tool::Json* nodes = m.nodeList();
  if (!nodes || !nodes->isArray()) return false;
  for (const auto& n : nodes->items()) {
    if (n["type"].asString() == type) return true;
  }
  return false;
}

}  // namespace

int main() {
  // 1. newManagedGraph cria os 4 blocos base: create, start, update, savepoint
  editor::NarrativeModel nm;
  nm.newManagedGraph();
  check(hasNodeType(nm, "create") && hasNodeType(nm, "start") &&
            hasNodeType(nm, "update") && hasNodeType(nm, "savepoint"),
        "newManagedGraph contem os 4 blocos Create/Start/Update/Save");

  // 2. Acesso/selecao de objeto da cena por nome e por ID (#<idx>), leitura e escrita de parametros
  editor::Editor ed;
  const tool::Entity hero = ed.scene.world().create();
  ed.scene.world().add<editor::Name>(hero, editor::Name{"Heroi"});
  ed.scene.world().add<editor::Transform>(hero, editor::Transform{{1.f, 2.f, 3.f}, {0.f, 0.f, 0.f}, {1.f, 1.f, 1.f}});

  const std::string byId = "#" + std::to_string(hero.index);
  ed.narrativeAction("select", byId);
  check(ed.selected == hero, "narrativeAction select por ID selecionou entidade");

  ed.narrativeAction("setPos", "Heroi|10,20,30");
  const auto* tr = ed.scene.world().get<editor::Transform>(hero);
  check(tr && std::fabs(tr->pos[0] - 10.f) < 1e-4f && std::fabs(tr->pos[1] - 20.f) < 1e-4f,
        "setPos por nome moveu entidade");

  ed.narrativeAction("getParam", byId + "|pos.y|heroY");
  check(std::fabs(ed.vars["heroY"] - 20.f) < 1e-4f, "getParam por ID leu pos.y para ed.vars");

  // 3. Disparo de Update por frame em Play e Save ao salvar
  const auto tmpDir = std::filesystem::temp_directory_path() / "tool_pn20_narr_test";
  std::filesystem::create_directories(tmpDir / "Assets" / "Narrative");
  std::filesystem::create_directories(tmpDir / "Assets" / "Scripts" / "Scenes");
  ed.project.root = tmpDir;
  ed.sceneInfo.name = "Main";
  ed.sceneInfo.narrative = "Assets/Narrative/Main.narr.json";

  const char* kGraph = R"({"version":1,"variables":{"ticks":{"type":"number","value":0},"saved":{"type":"number","value":0}},
    "nodes":[
      {"id":"u1","type":"update","x":0,"y":0},
      {"id":"a1","type":"add","var":"ticks","value":1,"x":100,"y":0},
      {"id":"s1","type":"trigger","event":"Save","mode":"reactivable","x":0,"y":100},
      {"id":"a2","type":"set","var":"saved","value":1,"x":100,"y":100}
    ],
    "links":[{"from":"u1","to":"a1"},{"from":"s1","to":"a2"}]})";
  // Arquivo do grafo ausente: o Play segue sem Narrative, mas avisa (antes falhava calado).
  {
    bool warned = false;
    tool::Logger::get().setSink([&](tool::LogLevel, std::string_view msg) { warned = warned || msg.find("TOOL-W209") != std::string_view::npos; });
    ed.startNarrative();
    tool::Logger::get().setSink(nullptr);
    check(warned, "grafo ausente avisa com TOOL-W209");
  }
  check(editor::writeTextFile(tmpDir / ed.sceneInfo.narrative, kGraph), "grafo de teste gravado");
  ed.startNarrative();
  ed.tickNarrative(1.f / 60.f, {});
  ed.tickNarrative(1.f / 60.f, {});
  check(ed.vars["ticks"] >= 2.f, "Update disparou por frame em Play");

  ed.saveScene();
  check(std::fabs(ed.vars["saved"] - 1.f) < 1e-4f, "Save disparou ao chamar saveScene()");

  // 3b. BUG-437: evento emitido no ultimo quadro de um Play nao chega aos scripts do Play seguinte, mesmo sem grafo na cena nova.
  {
    std::string log;
    tool::Logger::get().setSink([&](tool::LogLevel, std::string_view msg) { log.append(msg).push_back('\n'); });
    const auto undelivered = [&](const char* ev) { return log.find(std::string("emit '") + ev + "'") != std::string::npos; };
    const auto play = [&](const char* ev) {   // o alvo nao existe: a entrega aparece como aviso
      ed.sceneInfo.narrative = "Assets/Narrative/Emit.narr.json";
      check(editor::writeTextFile(tmpDir / ed.sceneInfo.narrative, std::string(R"({"version":1,"variables":{},"nodes":[{"id":"u","type":"update","x":0,"y":0},
        {"id":"e","type":"emit","target":"Fantasma","x":100,"y":0,"event":")") + ev + R"("}],"links":[{"from":"u","to":"e"}]})"), "grafo com emit gravado");
      ed.startNarrative();
      ed.tickNarrative(1.f / 60.f, {});
    };
    play("sobra");
    ed.sceneInfo.narrative.clear();
    ed.startNarrative();
    ed.deliverUiEvents({});
    check(!undelivered("sobra"), "BUG-437: evento do Play anterior nao vaza para o seguinte");
    play("mesmo_play");
    ed.deliverUiEvents({});
    check(undelivered("mesmo_play"), "BUG-437: no mesmo Play o evento e entregue (controle do teste)");
    tool::Logger::get().setSink(nullptr);
  }

  // 3c. BUG-436: pedido de script que nao pode ser atendido avisa com codigo.
  {
    editor::Editor edCmd;
    const tool::Entity box = edCmd.scene.world().create();
    edCmd.scene.world().add<editor::Name>(box, editor::Name{"Vazio"});
    edCmd.scene.world().add<editor::Transform>(box, editor::Transform{});
    std::string log;
    tool::Logger::get().setSink([&](tool::LogLevel, std::string_view msg) { log.append(msg).push_back('\n'); });
    using K = editor::ScriptHost::CmdKind;
    const auto warnsWith = [&](K kind, const char* b, const char* code) {
      log.clear();
      edCmd.scriptHost.cmds.push_back({kind, "Vazio", b, true});
      edCmd.applyScriptCmds();
      return log.find(code) != std::string::npos && (log.find("Vazio") != std::string::npos || log.find(b) != std::string::npos);
    };
    check(warnsWith(K::SetCanvasVisible, "", "TOOL-S011"), "BUG-436: show sem Canvas avisa");
    check(warnsWith(K::SetParticlesPlaying, "", "TOOL-S011"), "BUG-436: particles sem Particle System avisa");
    check(warnsWith(K::SetColor, "", "TOOL-S011"), "BUG-436: color sem malha avisa");
    check(warnsWith(K::SetMat, "roughness", "TOOL-S011"), "BUG-436: material sem malha avisa");
    check(warnsWith(K::AddComp, "Inexistente", "TOOL-S018"), "BUG-436: componente que nao se troca por script avisa");
    tool::Logger::get().setSink(nullptr);
  }
  std::filesystem::remove_all(tmpDir);

  // 4. resolveNarrativeTarget: #idx e id:idx vao pelo indice; prefixo nao-numerico ou indice inexistente tenta o nome completo
  {
    editor::Editor edTgt;
    auto& w = edTgt.scene.world();
    const tool::Entity entIdx = w.create();
    w.add<editor::Name>(entIdx, editor::Name{"AlvoPorIndice"});
    const tool::Entity entHash = w.create();
    w.add<editor::Name>(entHash, editor::Name{"#boss"});
    const tool::Entity entIdName = w.create();
    w.add<editor::Name>(entIdName, editor::Name{"id:porta"});
    const tool::Entity entNumName = w.create();
    w.add<editor::Name>(entNumName, editor::Name{"#9999"});

    edTgt.narrativeAction("select", "#" + std::to_string(entIdx.index));
    check(edTgt.selected == entIdx, "resolveNarrativeTarget: #idx seleciona por indice");
    edTgt.selected = {};
    edTgt.narrativeAction("select", "id:" + std::to_string(entIdx.index));
    check(edTgt.selected == entIdx, "resolveNarrativeTarget: id:idx seleciona por indice");
    edTgt.selected = {};
    edTgt.narrativeAction("select", "#boss");
    check(edTgt.selected == entHash, "resolveNarrativeTarget: #boss resolve pelo nome completo");
    edTgt.selected = {};
    edTgt.narrativeAction("select", "id:porta");
    check(edTgt.selected == entIdName, "resolveNarrativeTarget: id:porta resolve pelo nome completo");
    edTgt.selected = {};
    edTgt.narrativeAction("select", "#9999");
    check(edTgt.selected == entNumName, "resolveNarrativeTarget: indice inexistente tenta o nome completo #9999");
  }

  // 5. narrativeAction emite aviso quando alvo de setPos/setRot/setScale/select/getParam falta ou vetor/arg e invalido
  {
    std::vector<std::string> warns;
    struct SinkGuard {
      ~SinkGuard() { tool::Logger::get().setSink(nullptr); }
    } sinkGuard;
    tool::Logger::get().setSink([&](tool::LogLevel lvl, std::string_view msg) {
      if (lvl == tool::LogLevel::Warn) warns.emplace_back(msg);
    });
    auto hasNewWarn = [&](std::size_t from, const char* needle) {
      for (std::size_t i = from; i < warns.size(); ++i) {
        if (warns[i].find(needle) != std::string::npos && warns[i].find("unknown action") == std::string::npos) return true;
      }
      return false;
    };

    editor::Editor edWarn;
    const tool::Entity box = edWarn.scene.world().create();
    edWarn.scene.world().add<editor::Name>(box, editor::Name{"Caixa"});
    edWarn.scene.world().add<editor::Transform>(box, editor::Transform{{1.f, 2.f, 3.f}, {4.f, 5.f, 6.f}, {1.f, 1.f, 1.f}});

    std::size_t n0 = warns.size();
    edWarn.narrativeAction("select", "Fantasma");
    check(hasNewWarn(n0, "select"), "select com alvo ausente emite aviso");

    n0 = warns.size();
    edWarn.narrativeAction("setPos", "Fantasma|1,2,3");
    check(hasNewWarn(n0, "setPos"), "setPos com alvo ausente emite aviso");

    n0 = warns.size();
    edWarn.narrativeAction("setRot", "Fantasma|1,2,3");
    check(hasNewWarn(n0, "setRot"), "setRot com alvo ausente emite aviso");

    n0 = warns.size();
    edWarn.narrativeAction("setScale", "Fantasma|1,2,3");
    check(hasNewWarn(n0, "setScale"), "setScale com alvo ausente emite aviso");

    n0 = warns.size();
    edWarn.narrativeAction("getParam", "Fantasma|pos.x|out");
    check(hasNewWarn(n0, "getParam"), "getParam com alvo ausente emite aviso");

    n0 = warns.size();
    edWarn.narrativeAction("setPos", "Caixa|1,2");
    check(hasNewWarn(n0, "setPos"), "setPos com vetor incompleto emite aviso");

    n0 = warns.size();
    edWarn.narrativeAction("setRot", "Caixa|abc,0,0");
    check(hasNewWarn(n0, "setRot"), "setRot com vetor nao numerico emite aviso");

    n0 = warns.size();
    edWarn.narrativeAction("setScale", "Caixa|1,2,3extra");
    check(hasNewWarn(n0, "setScale"), "setScale com sufixo invalido no vetor emite aviso");

    for (const char* bad : {"Fantasma|1,2,3", "Caixa", "Caixa|1,2", "Caixa|1,5"}) {
      n0 = warns.size();
      edWarn.narrativeAction("move", bad);
      check(hasNewWarn(n0, "move"), "move com alvo ou vetor invalido emite aviso");
    }

    n0 = warns.size();
    edWarn.narrativeAction("setPos", "Caixa|nan,0,0");
    check(hasNewWarn(n0, "setPos"), "setPos com NaN emite aviso");

    const auto* trAfter = edWarn.scene.world().get<editor::Transform>(box);
    check(trAfter && std::fabs(trAfter->pos[0] - 1.f) < 1e-4f && std::fabs(trAfter->rot[0] - 4.f) < 1e-4f &&
              std::fabs(trAfter->scale[0] - 1.f) < 1e-4f,
          "vetores invalidos nao alteram Transform");

    n0 = warns.size();
    edWarn.narrativeAction("getParam", "Caixa|pos.x");
    check(hasNewWarn(n0, "getParam"), "getParam sem segundo separador emite aviso");
  }

  return editor::tests::finish(gFail);
}
