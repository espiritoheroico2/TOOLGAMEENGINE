// PN-16 Etapa 2: testa interatividade do Configuration Canvas em Play (abas, ajuste em tempo real, Save, Reset, Close).
#include "config_canvas_runtime.hpp"
#include "game_view_panel.hpp"
#include "test_summary.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

namespace {

int gFail = 0;
void check(bool ok, const char* what) {
  if (!ok) { ++gFail; std::printf("FALHOU: %s\n", what); }
}

bool hasAction(const editor::game_view_panel::Cell& cell, const std::string& act) {
  for (const auto& h : cell.hits) if (h.action == act) return true;
  return false;
}

void testEditModeButtons() {
  editor::Editor ed;
  const tool::Entity ce = ed.scene.world().create();
  editor::CanvasComp cv;
  cv.visible = true;
  cv.isConfigCanvas = true;
  ed.scene.world().add<editor::CanvasComp>(ce, cv);

  // 1. Desenho interativo gera hitboxes das 4 abas e dos botoes Save/Reset/Close
  editor::game_view_panel::Cell cell;
  editor::config_canvas::drawInteractive(ed, {0.f, 0.f, 640.f, 360.f}, true, -1, {}, cell);
  check(hasAction(cell, "cfg_tab_0") && hasAction(cell, "cfg_tab_1") &&
            hasAction(cell, "cfg_tab_2") && hasAction(cell, "cfg_tab_3"),
        "4 abas clicaveis presentes");
  check(hasAction(cell, "cfg_save") && hasAction(cell, "cfg_reset") && hasAction(cell, "cfg_close"),
        "botoes Save/Reset/Close presentes");

  // 2. Troca de aba e ajuste em tempo real + Reset
  const float origScale = ed.projSettings.engine.renderScale;
  const int origVoices = ed.projSettings.audio.maxVoices;
  check(editor::config_canvas::handleEvent(ed, "cfg_tab_1"), "troca para aba Audio");
  check(editor::config_canvas::handleEvent(ed, "cfg_opt_voices_dn"), "reduz maxVoices em tempo real");
  check(ed.projSettings.audio.maxVoices == origVoices - 16, "maxVoices alterado");
  check(editor::config_canvas::handleEvent(ed, "cfg_reset"), "Reset restaura snapshot");
  check(ed.projSettings.audio.maxVoices == origVoices &&
            std::fabs(ed.projSettings.engine.renderScale - origScale) < 1e-4f,
        "Reset restaurou valores originais");

  // 3. Save atualiza snapshot e Close esconde o Configuration Canvas
  check(editor::config_canvas::handleEvent(ed, "cfg_tab_0"), "volta para aba Graphics");
  check(editor::config_canvas::handleEvent(ed, "cfg_opt_scale_dn"), "ajusta renderScale");
  const float savedScale = ed.projSettings.engine.renderScale;
  check(editor::config_canvas::handleEvent(ed, "cfg_save"), "Save fixa novo snapshot");
  check(editor::config_canvas::handleEvent(ed, "cfg_opt_scale_up"), "altera apos Save");
  check(editor::config_canvas::handleEvent(ed, "cfg_reset"), "Reset volta para o ultimo Save");
  check(std::fabs(ed.projSettings.engine.renderScale - savedScale) < 1e-4f, "Reset manteve valor salvo");

  check(editor::config_canvas::handleEvent(ed, "cfg_close"), "Close desativa Configuration Canvas");
  const auto* cvAfter = ed.scene.world().get<editor::CanvasComp>(ce);
  check(cvAfter && !cvAfter->visible, "CanvasComp.isConfigCanvas ficou invisivel apos Close");
}

// 4. Play sem cfg_save: ajustes em sceneInfo.render e projSettings nao vazam apos Stop
void testPlayWithoutSave() {
  editor::Editor edPlay;
  const tool::Entity pce = edPlay.scene.world().create();
  editor::CanvasComp pcv;
  pcv.visible = true;
  pcv.isConfigCanvas = true;
  edPlay.scene.world().add<editor::CanvasComp>(pce, pcv);

  edPlay.projSettings.engine.renderScale = 1.0f;
  edPlay.projSettings.engine.uiScale = 1.25f;
  edPlay.projSettings.audio.maxVoices = 256;
  edPlay.projSettings.audio.channels[0].volume = 1.0f;
  edPlay.sceneInfo.render.lighting.shadows = true;
  edPlay.sceneInfo.render.lighting.bloom = false;
  edPlay.sceneInfo.render.post.enabled = false;
  edPlay.sceneInfo.render.post.contrast = 1.0f;
  edPlay.sceneInfo.render.post.exposure = 0.0f;

  edPlay.startPlay();
  check(editor::config_canvas::handleEvent(edPlay, "cfg_tab_2"), "muda aba durante Play");
  check(editor::config_canvas::handleEvent(edPlay, "cfg_opt_scale_dn"), "ajusta renderScale em Play");
  check(editor::config_canvas::handleEvent(edPlay, "cfg_opt_shadows"), "ajusta shadows em Play");
  check(editor::config_canvas::handleEvent(edPlay, "cfg_opt_vol_dn"), "ajusta volume em Play");
  check(editor::config_canvas::handleEvent(edPlay, "cfg_opt_voices_dn"), "ajusta maxVoices em Play");
  check(editor::config_canvas::handleEvent(edPlay, "cfg_opt_uiscale_dn"), "ajusta uiScale em Play");
  check(editor::config_canvas::handleEvent(edPlay, "cfg_opt_sat_up"), "ajusta contrast em Play");
  check(editor::config_canvas::handleEvent(edPlay, "cfg_opt_bloom"), "ajusta bloom em Play");
  check(editor::config_canvas::handleEvent(edPlay, "cfg_opt_exp_up"), "ajusta exposure em Play");
  check(edPlay.sceneInfo.render.post.enabled, "ajuste de pos-processamento habilita post.enabled");
  check(editor::config_canvas::handleEvent(edPlay, "cfg_reset"), "Reset em Play restaura tambem post.enabled");
  check(!edPlay.sceneInfo.render.post.enabled, "Reset restaurou post.enabled=false");
  check(editor::config_canvas::handleEvent(edPlay, "cfg_opt_scale_dn"), "reajusta renderScale antes de Stop");
  check(editor::config_canvas::handleEvent(edPlay, "cfg_opt_exp_up"), "reajusta exposure antes de Stop");
  edPlay.stopPlay();

  check(std::fabs(edPlay.projSettings.engine.renderScale - 1.0f) < 1e-4f, "Stop restaura renderScale sem cfg_save");
  check(std::fabs(edPlay.projSettings.engine.uiScale - 1.25f) < 1e-4f, "Stop restaura uiScale sem cfg_save");
  check(edPlay.projSettings.audio.maxVoices == 256, "Stop restaura maxVoices sem cfg_save");
  check(std::fabs(edPlay.projSettings.audio.channels[0].volume - 1.0f) < 1e-4f, "Stop restaura masterVolume sem cfg_save");
  check(edPlay.sceneInfo.render.lighting.shadows, "Stop restaura shadows sem cfg_save");
  check(!edPlay.sceneInfo.render.lighting.bloom, "Stop restaura bloom sem cfg_save");
  check(!edPlay.sceneInfo.render.post.enabled, "Stop restaura post.enabled sem cfg_save");
  check(std::fabs(edPlay.sceneInfo.render.post.contrast - 1.0f) < 1e-4f, "Stop restaura contrast sem cfg_save");
  check(std::fabs(edPlay.sceneInfo.render.post.exposure - 0.0f) < 1e-4f, "Stop restaura exposure sem cfg_save");
  check(!edPlay.play.configCanvas.hasSnapshot && !edPlay.play.configCanvas.hasPrePlay &&
            edPlay.play.configCanvas.activeTab == 0,
        "estado do Configuration Canvas morre no Stop");
}

// 5. Play com cfg_save: mantem apenas o que saveProfile grava (projSettings), restaura sceneInfo.render e novo Play nasce limpo
void testPlayWithSave() {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto tmpDir = std::filesystem::temp_directory_path() / ("tool_cfg_canvas_test_" + std::to_string(stamp));
  std::filesystem::create_directories(tmpDir);

  editor::Editor edSave;
  edSave.project.root = tmpDir;
  edSave.project.ensure();
  (void)edSave.projSettings.save(edSave.project);

  edSave.sceneInfo.render.lighting.shadows = true;
  edSave.sceneInfo.render.lighting.bloom = false;
  edSave.sceneInfo.render.post.enabled = false;

  edSave.startPlay();
  check(editor::config_canvas::handleEvent(edSave, "cfg_tab_3"), "Play 1 muda para aba 3");
  check(editor::config_canvas::handleEvent(edSave, "cfg_opt_scale_dn"), "Play 1 ajusta renderScale para 0.9");
  check(editor::config_canvas::handleEvent(edSave, "cfg_opt_voices_dn"), "Play 1 ajusta maxVoices para 240");
  check(editor::config_canvas::handleEvent(edSave, "cfg_opt_shadows"), "Play 1 altera shadows da cena");
  check(editor::config_canvas::handleEvent(edSave, "cfg_opt_bloom"), "Play 1 altera bloom da cena");
  check(editor::config_canvas::handleEvent(edSave, "cfg_opt_exp_up"), "Play 1 altera exposure da cena");
  check(editor::config_canvas::handleEvent(edSave, "cfg_save"), "cfg_save grava perfil em Configs/default.json");
  // Ajustes apos cfg_save nao devem vazar depois do Stop
  check(editor::config_canvas::handleEvent(edSave, "cfg_opt_scale_dn"), "ajuste extra de renderScale apos cfg_save");
  check(editor::config_canvas::handleEvent(edSave, "cfg_opt_voices_dn"), "ajuste extra de maxVoices apos cfg_save");
  edSave.stopPlay();

  check(std::fabs(edSave.projSettings.engine.renderScale - 0.9f) < 1e-4f, "Stop preserva renderScale salvo por cfg_save");
  check(edSave.projSettings.audio.maxVoices == 240, "Stop preserva maxVoices salvo por cfg_save");
  check(edSave.sceneInfo.render.lighting.shadows, "Stop restaura shadows mesmo apos cfg_save (nao vai para saveProfile)");
  check(!edSave.sceneInfo.render.lighting.bloom, "Stop restaura bloom mesmo apos cfg_save");
  check(!edSave.sceneInfo.render.post.enabled, "Stop restaura post.enabled mesmo apos cfg_save");
  check(std::fabs(edSave.sceneInfo.render.post.exposure - 0.0f) < 1e-4f, "Stop restaura exposure mesmo apos cfg_save");

  editor::ProjectSettings reloaded;
  check(reloaded.load(edSave.project) && std::fabs(reloaded.engine.renderScale - 0.9f) < 1e-4f &&
            reloaded.audio.maxVoices == 240,
        "Configs/default.json gravado por cfg_save bate com projSettings pos-Stop");

  // Novo Play nasce limpo (aba 0, snapshot novo com valor atualizado do editor)
  edSave.projSettings.engine.renderScale = 1.4f;
  edSave.startPlay();
  check(edSave.play.configCanvas.activeTab == 0, "Play 2 nasce com activeTab zerado");
  check(editor::config_canvas::handleEvent(edSave, "cfg_opt_scale_dn"), "Play 2 ajusta renderScale");
  check(editor::config_canvas::handleEvent(edSave, "cfg_reset"), "Play 2 Reset usa snapshot do Play 2");
  check(std::fabs(edSave.projSettings.engine.renderScale - 1.4f) < 1e-4f, "Play 2 nao herda snapshot antigo do Play 1");
  edSave.stopPlay();

  std::error_code ec;
  std::filesystem::remove_all(tmpDir, ec);
}

void testSettingsPreservedDuringPlay() {
  // 6a. Sem usar Canvas no Play, ajustes da janela Settings ficam apos Stop
  editor::Editor ed;
  ed.sceneInfo.render.lighting.ambientIntensity = 1.0f;
  ed.sceneInfo.render.lighting.shadows = true;
  ed.sceneInfo.render.lighting.bloom = false;
  ed.sceneInfo.render.post.enabled = false;
  ed.sceneInfo.render.post.saturation = 1.0f;
  ed.sceneInfo.render.post.exposure = 0.0f;
  ed.projSettings.audio.maxVoices = 256;
  ed.projSettings.audio.channels[0].volume = 1.0f;

  ed.startPlay();
  ed.sceneInfo.render.lighting.ambientIntensity = 2.4f;
  ed.sceneInfo.render.lighting.shadows = false;
  ed.sceneInfo.render.post.enabled = true;
  ed.sceneInfo.render.post.saturation = 1.35f;
  ed.projSettings.audio.maxVoices = 128;
  ed.projSettings.audio.channels[0].volume = 0.6f;
  ed.stopPlay();

  check(std::fabs(ed.sceneInfo.render.lighting.ambientIntensity - 2.4f) < 1e-4f,
        "Stop preserva ambientIntensity ajustado em Settings sem usar Canvas");
  check(!ed.sceneInfo.render.lighting.shadows, "Stop preserva shadows ajustado em Settings sem usar Canvas");
  check(ed.sceneInfo.render.post.enabled && std::fabs(ed.sceneInfo.render.post.saturation - 1.35f) < 1e-4f,
        "Stop preserva post.enabled e saturation ajustados em Settings sem usar Canvas");
  check(ed.projSettings.audio.maxVoices == 128 &&
            std::fabs(ed.projSettings.audio.channels[0].volume - 0.6f) < 1e-4f,
        "Stop preserva maxVoices e volume ajustados em Settings sem usar Canvas");

  // 6b. Campo alterado pelo Canvas e depois pela janela Settings respeita a janela; campo so do Canvas volta
  ed.projSettings.engine.renderScale = 1.0f;
  ed.sceneInfo.render.lighting.bloom = false;
  ed.sceneInfo.render.post.enabled = false;
  ed.sceneInfo.render.post.exposure = 0.0f;
  ed.startPlay();
  check(editor::config_canvas::handleEvent(ed, "cfg_opt_scale_dn"), "Canvas ajusta renderScale para 0.9");
  check(editor::config_canvas::handleEvent(ed, "cfg_opt_bloom"), "Canvas liga bloom");
  check(editor::config_canvas::handleEvent(ed, "cfg_opt_exp_up"), "Canvas ajusta exposure para 0.25");
  ed.projSettings.engine.renderScale = 1.2f;
  ed.sceneInfo.render.post.exposure = 1.5f;
  ed.sceneInfo.render.lighting.ambientIntensity = 3.1f;
  ed.stopPlay();

  check(std::fabs(ed.projSettings.engine.renderScale - 1.2f) < 1e-4f,
        "Stop respeita renderScale sobrescrito pela janela Settings");
  check(std::fabs(ed.sceneInfo.render.post.exposure - 1.5f) < 1e-4f,
        "Stop respeita exposure sobrescrito pela janela Settings");
  check(std::fabs(ed.sceneInfo.render.lighting.ambientIntensity - 3.1f) < 1e-4f,
        "Stop preserva ambientIntensity alterado em Settings junto com uso do Canvas");
  check(!ed.sceneInfo.render.lighting.bloom, "Stop ainda restaura bloom alterado so pelo Canvas");
}

void testSaveSceneAndSceneSwitchDuringPlay() {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto tmpDir = std::filesystem::temp_directory_path() / ("tool_cfg_canvas_scene_" + std::to_string(stamp));
  std::filesystem::create_directories(tmpDir);

  editor::Editor ed;
  ed.project.root = tmpDir;
  ed.project.ensure();

  // 7. saveScene durante o Play grava Settings, mas nao grava ajustes temporarios do Canvas
  ed.sceneInfo.name = "CenaA";
  ed.sceneInfo.render.lighting.shadows = true;
  ed.sceneInfo.render.lighting.bloom = false;
  ed.sceneInfo.render.lighting.ambientIntensity = 1.0f;
  ed.sceneInfo.render.post.enabled = false;
  ed.sceneInfo.render.post.exposure = 0.0f;
  check(ed.saveScene(), "grava CenaA inicial");

  ed.startPlay();
  check(editor::config_canvas::handleEvent(ed, "cfg_opt_shadows"), "Play CenaA: Canvas desliga shadows");
  check(editor::config_canvas::handleEvent(ed, "cfg_opt_bloom"), "Play CenaA: Canvas liga bloom");
  check(editor::config_canvas::handleEvent(ed, "cfg_opt_exp_up"), "Play CenaA: Canvas ajusta exposure");
  ed.sceneInfo.render.lighting.ambientIntensity = 2.2f;
  check(ed.saveScene(), "saveScene durante Play em CenaA");
  check(!ed.sceneInfo.render.lighting.shadows && ed.sceneInfo.render.lighting.bloom &&
            std::fabs(ed.sceneInfo.render.post.exposure - 0.25f) < 1e-4f,
        "saveScene durante Play mantem valores ativos do Canvas em memoria");

  tool::Scene probeSc;
  editor::SceneFile diskA;
  check(editor::loadSceneFile(ed.project, probeSc, "CenaA", diskA), "recarrega CenaA do disco");
  check(diskA.render.lighting.shadows && !diskA.render.lighting.bloom && !diskA.render.post.enabled &&
            std::fabs(diskA.render.post.exposure) < 1e-4f,
        "saveScene durante Play nao grava ajustes do Canvas no arquivo da cena");
  check(std::fabs(diskA.render.lighting.ambientIntensity - 2.2f) < 1e-4f,
        "saveScene durante Play grava ajuste da janela Settings no arquivo da cena");

  // 8. Trocar de cena durante o Play nao aplica retrato da cena velha na nova
  {
    tool::Scene scB;
    editor::SceneFile infoB;
    infoB.name = "CenaB";
    infoB.render.lighting.shadows = false;
    infoB.render.lighting.bloom = true;
    infoB.render.lighting.ambientIntensity = 3.0f;
    infoB.render.post.enabled = true;
    infoB.render.post.exposure = -0.5f;
    check(editor::saveSceneFile(ed.project, scB, infoB), "grava CenaB distinta");
  }
  check(editor::config_canvas::handleEvent(ed, "cfg_opt_scale_dn"), "Play CenaA: ajusta renderScale antes de abrir CenaB");
  check(ed.openScene("CenaB", false), "abre CenaB durante Play de CenaA");
  check(!ed.playing, "openScene durante Play encerra Play");
  check(ed.sceneInfo.name == "CenaB" && !ed.sceneInfo.render.lighting.shadows && ed.sceneInfo.render.lighting.bloom &&
            ed.sceneInfo.render.post.enabled && std::fabs(ed.sceneInfo.render.post.exposure + 0.5f) < 1e-4f &&
            std::fabs(ed.sceneInfo.render.lighting.ambientIntensity - 3.0f) < 1e-4f,
        "CenaB nao herda retrato de CenaA ao trocar de cena durante Play");

  ed.startPlay();
  check(editor::config_canvas::handleEvent(ed, "cfg_opt_exp_up"), "Play CenaB: altera exposure");
  check(editor::config_canvas::handleEvent(ed, "cfg_reset"), "Play CenaB: Reset usa retrato de CenaB");
  check(std::fabs(ed.sceneInfo.render.post.exposure + 0.5f) < 1e-4f, "Reset em CenaB volta para -0.5");
  ed.stopPlay();

  std::error_code ec;
  std::filesystem::remove_all(tmpDir, ec);
}

std::string readAll(const std::filesystem::path& p) {
  std::string text;
  (void)editor::readTextFile(p, text, 1u << 20);
  return text;
}

// 9. Gravar o projeto no meio do Play (Settings) nao leva ajuste do Canvas ao disco
void testProjectSaveDuringPlay() {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto tmpDir = std::filesystem::temp_directory_path() / ("tool_cfg_canvas_proj_" + std::to_string(stamp));
  std::filesystem::create_directories(tmpDir);

  editor::Editor ed;
  ed.project.root = tmpDir;
  ed.project.ensure();
  check(ed.projSettings.save(ed.project), "grava o projeto antes do Play");
  const std::string project = readAll(tmpDir / "project.json");
  const std::string profile = readAll(tmpDir / "Configs" / "default.json");

  ed.startPlay();
  for (const char* ev : {"cfg_opt_scale_dn", "cfg_opt_uiscale_dn", "cfg_opt_voices_dn", "cfg_opt_vol_dn"})
    check(editor::config_canvas::handleEvent(ed, ev), "Canvas ajusta campo do projeto");
  check(ed.projSettings.save(ed.project), "Settings grava durante o Play");
  check(readAll(tmpDir / "Configs" / "default.json") == profile, "gravacao no Play nao leva ajuste do Canvas");
  ed.stopPlay();
  check(readAll(tmpDir / "project.json") == project && readAll(tmpDir / "Configs" / "default.json") == profile,
        "arquivos do projeto iguais aos de antes do Play");

  ed.startPlay();
  check(editor::config_canvas::handleEvent(ed, "cfg_opt_scale_dn"), "Canvas ajusta renderScale para 0.9");
  check(editor::config_canvas::handleEvent(ed, "cfg_save"), "cfg_save grava 0.9 de proposito");
  check(editor::config_canvas::handleEvent(ed, "cfg_opt_scale_dn"), "Canvas volta a mexer (0.8)");
  editor::ProjectSettings disk;
  check(ed.projSettings.save(ed.project) && disk.load(ed.project) && std::fabs(disk.engine.renderScale - 0.9f) < 1e-4f,
        "depois do cfg_save o disco fica com o valor salvo");
  ed.projSettings.engine.renderScale = 1.2f;
  check(ed.projSettings.save(ed.project) && disk.load(ed.project) && std::fabs(disk.engine.renderScale - 1.2f) < 1e-4f,
        "mudanca da janela Settings no mesmo campo vai ao disco");
  ed.stopPlay();
  check(!ed.projSettings.playHold.renderScale.on, "nada pendente depois do Stop");

  std::error_code ec;
  std::filesystem::remove_all(tmpDir, ec);
}

}  // namespace

int main() {
  testEditModeButtons();
  testPlayWithoutSave();
  testPlayWithSave();
  testSettingsPreservedDuringPlay();
  testSaveSceneAndSceneSwitchDuringPlay();
  testProjectSaveDuringPlay();
  return editor::tests::finish(gFail);
}
