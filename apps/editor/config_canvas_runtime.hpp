#pragma once

// PN-16 Etapa 2: estado, desenho interativo e acoes em Play do Configuration Canvas.
// Nao adiciona campos em editor_state.hpp (mantem Lei 13) e nao gera ciclos de include.

#include "editor_state.hpp"
#include "scene_flow.hpp"
#include "scene_view_model.hpp"
#include "view_painter.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <span>
#include <string>

namespace editor::config_canvas {

using Snapshot = ConfigCanvasSnapshot;
using State = ConfigCanvasState;

using PlayTrack = State::PlayTrack;

inline bool sameFloat(float a, float b) { return std::fabs(a - b) <= 1e-6f; }
inline bool sameBool(bool a, bool b) { return a == b; }
inline bool sameInt(int a, int b) { return a == b; }

template <class T>
inline T stepClamped(T v, T step, T lo, T hi, bool up) {
  return up ? std::min(hi, v + step) : std::max(lo, v - step);
}

template <class T, class Eq>
inline bool restoreIfCanvasOwned(bool dirty, T& cur, const T& lastCanvas, const T& target, Eq eq) {
  if (!dirty || !eq(cur, lastCanvas)) return false;
  cur = target;
  return true;
}

inline bool restoreRenderFields(RenderSettings& render, const Snapshot& pre, const PlayTrack& tr) {
  bool changed = false;
  changed |= restoreIfCanvasOwned(tr.dirty.shadows, render.lighting.shadows, tr.lastCanvas.shadows, pre.shadows, sameBool);
  changed |= restoreIfCanvasOwned(tr.dirty.bloom, render.lighting.bloom, tr.lastCanvas.bloom, pre.bloom, sameBool);
  changed |= restoreIfCanvasOwned(tr.dirty.postEnabled, render.post.enabled, tr.lastCanvas.postEnabled, pre.postEnabled, sameBool);
  changed |= restoreIfCanvasOwned(tr.dirty.contrast, render.post.contrast, tr.lastCanvas.contrast, pre.contrast, sameFloat);
  changed |= restoreIfCanvasOwned(tr.dirty.exposure, render.post.exposure, tr.lastCanvas.exposure, pre.exposure, sameFloat);
  return changed;
}

inline bool restoreProjChangedFields(Editor& ed, const Snapshot& target, const PlayTrack& tr) {
  bool changed = false;
  changed |= restoreIfCanvasOwned(tr.dirty.renderScale, ed.projSettings.engine.renderScale, tr.lastCanvas.renderScale, target.renderScale, sameFloat);
  if (!ed.projSettings.audio.channels.empty()) {
    changed |= restoreIfCanvasOwned(tr.dirty.masterVolume, ed.projSettings.audio.channels[0].volume, tr.lastCanvas.masterVolume, target.masterVolume, sameFloat);
  }
  changed |= restoreIfCanvasOwned(tr.dirty.maxVoices, ed.projSettings.audio.maxVoices, tr.lastCanvas.maxVoices, target.maxVoices, sameInt);
  changed |= restoreIfCanvasOwned(tr.dirty.uiScale, ed.projSettings.engine.uiScale, tr.lastCanvas.uiScale, target.uiScale, sameFloat);
  return changed;
}

inline void markChangedFromReset(PlayTrack& tr, const Snapshot& before, const Snapshot& after, bool hasMasterVol) {
  auto markF = [](bool& dirty, float& last, float b, float a) {
    if (!sameFloat(b, a) || dirty) { dirty = true; last = a; }
  };
  auto markB = [](bool& dirty, bool& last, bool b, bool a) {
    if (b != a || dirty) { dirty = true; last = a; }
  };
  auto markI = [](bool& dirty, int& last, int b, int a) {
    if (b != a || dirty) { dirty = true; last = a; }
  };
  markF(tr.dirty.renderScale, tr.lastCanvas.renderScale, before.renderScale, after.renderScale);
  markB(tr.dirty.shadows, tr.lastCanvas.shadows, before.shadows, after.shadows);
  if (hasMasterVol) markF(tr.dirty.masterVolume, tr.lastCanvas.masterVolume, before.masterVolume, after.masterVolume);
  markI(tr.dirty.maxVoices, tr.lastCanvas.maxVoices, before.maxVoices, after.maxVoices);
  markF(tr.dirty.uiScale, tr.lastCanvas.uiScale, before.uiScale, after.uiScale);
  markF(tr.dirty.contrast, tr.lastCanvas.contrast, before.contrast, after.contrast);
  markB(tr.dirty.bloom, tr.lastCanvas.bloom, before.bloom, after.bloom);
  markF(tr.dirty.exposure, tr.lastCanvas.exposure, before.exposure, after.exposure);
  markB(tr.dirty.postEnabled, tr.lastCanvas.postEnabled, before.postEnabled, after.postEnabled);
}

// Para onde o Stop devolve os campos do projeto: o ultimo cfg_save deste Play ou o retrato de antes dele.
inline const Snapshot& projTarget(const State& st) { return st.profileSaved ? st.saved : st.prePlayProj; }

// Conta a ProjectSettings o que nao pode ir ao disco se algo gravar o projeto no meio do Play.
inline void holdProjFields(Editor& ed, const State& st) {
  if (!st.hasPrePlay) return;
  const Snapshot& disk = projTarget(st);
  const PlayTrack& tr = st.track;
  auto hold = [](bool dirty, float canvas, float value) { return PlayHold{dirty, canvas, value}; };
  ed.projSettings.playHold = {
      hold(tr.dirty.renderScale, tr.lastCanvas.renderScale, disk.renderScale),
      hold(tr.dirty.uiScale, tr.lastCanvas.uiScale, disk.uiScale),
      hold(tr.dirty.masterVolume, tr.lastCanvas.masterVolume, disk.masterVolume),
      hold(tr.dirty.maxVoices, static_cast<float>(tr.lastCanvas.maxVoices), static_cast<float>(disk.maxVoices))};
}

inline Snapshot captureSnapshot(const Editor& ed) {
  Snapshot s;
  s.renderScale = ed.projSettings.engine.renderScale;
  s.shadows = ed.sceneInfo.render.lighting.shadows;
  s.masterVolume = ed.projSettings.audio.channels.empty() ? 1.f : ed.projSettings.audio.channels[0].volume;
  s.maxVoices = ed.projSettings.audio.maxVoices;
  s.uiScale = ed.projSettings.engine.uiScale;
  s.contrast = ed.sceneInfo.render.post.contrast;
  s.bloom = ed.sceneInfo.render.lighting.bloom;
  s.exposure = ed.sceneInfo.render.post.exposure;
  s.postEnabled = ed.sceneInfo.render.post.enabled;
  return s;
}

inline void applyProjFields(Editor& ed, const Snapshot& s) {
  ed.projSettings.engine.renderScale = s.renderScale;
  if (!ed.projSettings.audio.channels.empty()) ed.projSettings.audio.channels[0].volume = s.masterVolume;
  ed.projSettings.audio.maxVoices = s.maxVoices;
  ed.projSettings.engine.uiScale = s.uiScale;
}

inline void applySnapshot(Editor& ed, const Snapshot& s) {
  applyProjFields(ed, s);
  ed.sceneInfo.render.lighting.shadows = s.shadows;
  ed.sceneInfo.render.post.enabled = s.postEnabled;
  ed.sceneInfo.render.post.contrast = s.contrast;
  ed.sceneInfo.render.lighting.bloom = s.bloom;
  ed.sceneInfo.render.post.exposure = s.exposure;
  ed.requestFrame();
}

inline State& stateFor(Editor& ed) {
  State& st = ed.play.configCanvas;
  if (!st.hasSnapshot) {
    st.saved = captureSnapshot(ed);
    st.hasSnapshot = true;
  }
  return st;
}

inline void clear(Editor& ed) {
  ed.play.configCanvas = State{};
  ed.projSettings.playHold = {};
}

inline void beginPlay(Editor& ed) {
  State& st = ed.play.configCanvas;
  st = State{};
  ed.projSettings.playHold = {};
  st.saved = captureSnapshot(ed);
  st.hasSnapshot = true;
  st.prePlayProj = st.saved;
  st.hasPrePlay = true;
}

// Copia de sceneInfo para gravacao em disco durante o Play: desfaz so ajustes ativos do Canvas, mantendo Settings.
inline SceneFile sceneInfoForSave(const Editor& ed) {
  if (const SceneFile* home = scene_flow::home(ed)) return *home;   // outra cena esta rodando
  SceneFile out = ed.sceneInfo;
  if (!ed.playing || !ed.play.configCanvas.hasPrePlay) return out;
  restoreRenderFields(out.render, ed.play.configCanvas.prePlayProj, ed.play.configCanvas.track);
  return out;
}

inline void endPlay(Editor& ed) {
  const State& st = ed.play.configCanvas;
  ed.projSettings.playHold = {};
  if (!st.hasPrePlay) return;
  // Devolve so campos que o Canvas mudou neste Play e que a janela Settings nao sobrescreveu depois.
  bool restored = restoreRenderFields(ed.sceneInfo.render, st.prePlayProj, st.track);
  restored |= restoreProjChangedFields(ed, projTarget(st), st.track);
  if (restored) ed.requestViews();
}

inline bool handleEvent(Editor& ed, const std::string& ev) {
  if (ev.rfind("cfg_", 0) != 0) return false;
  State& st = stateFor(ed);
  PlayTrack* tr = st.hasPrePlay ? &st.track : nullptr;
  auto setPostOn = [&] {
    const bool was = ed.sceneInfo.render.post.enabled;
    ed.sceneInfo.render.post.enabled = true;
    if (!was && tr) { tr->dirty.postEnabled = true; tr->lastCanvas.postEnabled = true; }
  };
  if (ev == "cfg_tab_0" || ev == "cfg_tab_1" || ev == "cfg_tab_2" || ev == "cfg_tab_3") {
    st.activeTab = ev.back() - '0';
  } else if (ev == "cfg_opt_scale_dn" || ev == "cfg_opt_scale_up") {
    ed.projSettings.engine.renderScale = stepClamped(ed.projSettings.engine.renderScale, 0.1f, 0.5f, 1.5f, ev == "cfg_opt_scale_up");
    if (tr) { tr->dirty.renderScale = true; tr->lastCanvas.renderScale = ed.projSettings.engine.renderScale; }
  } else if (ev == "cfg_opt_shadows") {
    ed.sceneInfo.render.lighting.shadows = !ed.sceneInfo.render.lighting.shadows;
    if (tr) { tr->dirty.shadows = true; tr->lastCanvas.shadows = ed.sceneInfo.render.lighting.shadows; }
  } else if ((ev == "cfg_opt_vol_dn" || ev == "cfg_opt_vol_up") && !ed.projSettings.audio.channels.empty()) {
    ed.projSettings.audio.channels[0].volume = stepClamped(ed.projSettings.audio.channels[0].volume, 0.1f, 0.f, 1.f, ev == "cfg_opt_vol_up");
    if (tr) { tr->dirty.masterVolume = true; tr->lastCanvas.masterVolume = ed.projSettings.audio.channels[0].volume; }
  } else if (ev == "cfg_opt_voices_dn" || ev == "cfg_opt_voices_up") {
    ed.projSettings.audio.maxVoices = stepClamped(ed.projSettings.audio.maxVoices, 16, 16, 512, ev == "cfg_opt_voices_up");
    if (tr) { tr->dirty.maxVoices = true; tr->lastCanvas.maxVoices = ed.projSettings.audio.maxVoices; }
  } else if (ev == "cfg_opt_uiscale_dn" || ev == "cfg_opt_uiscale_up") {
    ed.projSettings.engine.uiScale = stepClamped(ed.projSettings.engine.uiScale, 0.1f, 0.75f, 1.5f, ev == "cfg_opt_uiscale_up");
    if (tr) { tr->dirty.uiScale = true; tr->lastCanvas.uiScale = ed.projSettings.engine.uiScale; }
  } else if (ev == "cfg_opt_sat_dn" || ev == "cfg_opt_sat_up") {
    setPostOn();
    ed.sceneInfo.render.post.contrast = stepClamped(ed.sceneInfo.render.post.contrast, 0.1f, 0.5f, 1.5f, ev == "cfg_opt_sat_up");
    if (tr) { tr->dirty.contrast = true; tr->lastCanvas.contrast = ed.sceneInfo.render.post.contrast; }
  } else if (ev == "cfg_opt_bloom") {
    ed.sceneInfo.render.lighting.bloom = !ed.sceneInfo.render.lighting.bloom;
    if (tr) { tr->dirty.bloom = true; tr->lastCanvas.bloom = ed.sceneInfo.render.lighting.bloom; }
  } else if (ev == "cfg_opt_exp_dn" || ev == "cfg_opt_exp_up") {
    setPostOn();
    ed.sceneInfo.render.post.exposure = stepClamped(ed.sceneInfo.render.post.exposure, 0.25f, -2.f, 2.f, ev == "cfg_opt_exp_up");
    if (tr) { tr->dirty.exposure = true; tr->lastCanvas.exposure = ed.sceneInfo.render.post.exposure; }
  } else if (ev == "cfg_save") {
    st.saved = captureSnapshot(ed);
    ed.projSettings.playHold = {};   // cfg_save grava os valores atuais de proposito
    if (ed.projSettings.saveProfile(ed.project)) st.profileSaved = true;
  } else if (ev == "cfg_reset") {
    const Snapshot before = captureSnapshot(ed);
    applySnapshot(ed, st.saved);
    if (tr) markChangedFromReset(*tr, before, st.saved, !ed.projSettings.audio.channels.empty());
  } else if (ev == "cfg_close") {
    ed.scene.world().each<CanvasComp>([](tool::Entity, CanvasComp& cv) {
      if (cv.isConfigCanvas) cv.visible = false;
    });
  } else {
    return false;
  }
  holdProjFields(ed, st);
  ed.requestFrame();
  return true;
}

template <class CellT>
inline void pushBtn(CellT& cell, scene_view_model::Pixel a, scene_view_model::Pixel b, const char* label, const char* action, float fs,
                    bool interactive, int hoverIdx, std::span<const int> pressed, bool active) {
  const int idx = static_cast<int>(cell.hits.size());
  if (interactive) cell.hits.push_back({a, b, action});
  const bool hov = interactive && hoverIdx == idx;
  const bool down = interactive && std::find(pressed.begin(), pressed.end(), idx) != pressed.end();
  const int boost = down ? -18 : hov ? 22 : (active ? 18 : 0);
  const auto c = [boost](int v) { return static_cast<std::uint8_t>(std::clamp(v + boost, 0, 255)); };
  cell.overlay.rectFilled(a, b, view::Rgba(c(active ? 70 : 45), c(active ? 98 : 56), c(active ? 140 : 76), 230), 4.f);
  cell.overlay.textAligned({(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f}, label, fs, view::Rgba(240, 244, 252), 0.5f, 0.5f, (b.x - a.x) - 6.f, 0.f);
}

// "Rotulo: On" ou "Rotulo: Off", ja traduzido, em buf.
inline const char* onOff(char (&buf)[96], const char* label, bool on) {
  std::snprintf(buf, sizeof buf, "%s: %s", label, on ? T("On") : T("Off"));
  return buf;
}

template <class CellT>
inline void drawTabBody(const Editor& ed, const State& st, float x, float y, float w, float rowH, float fs,
                        bool interactive, int hoverIdx, std::span<const int> pressed, CellT& cell) {
  char buf[96];
  const float bw = std::max(28.f, rowH);
  auto drawStep = [&](float ry, const char* txt, const char* dnAct, const char* upAct) {
    cell.overlay.textAligned({x, ry + rowH * 0.5f}, txt, fs, view::Rgba(210, 220, 235), 0.f, 0.5f, w - 2.f * bw - 12.f, 0.f);
    pushBtn(cell, {x + w - 2.f * bw - 6.f, ry}, {x + w - bw - 6.f, ry + rowH}, "-", dnAct, fs, interactive, hoverIdx, pressed, false);
    pushBtn(cell, {x + w - bw, ry}, {x + w, ry + rowH}, "+", upAct, fs, interactive, hoverIdx, pressed, false);
  };
  if (st.activeTab == 0) {
    std::snprintf(buf, sizeof buf, "%s: %.1f", T("Render scale"), ed.projSettings.engine.renderScale);
    drawStep(y, buf, "cfg_opt_scale_dn", "cfg_opt_scale_up");
    pushBtn(cell, {x, y + rowH + 8.f}, {x + w * 0.5f, y + 2.f * rowH + 8.f},
            onOff(buf, T("Shadows"), ed.sceneInfo.render.lighting.shadows),
            "cfg_opt_shadows", fs, interactive, hoverIdx, pressed, ed.sceneInfo.render.lighting.shadows);
  } else if (st.activeTab == 1) {
    const float vol = ed.projSettings.audio.channels.empty() ? 1.f : ed.projSettings.audio.channels[0].volume;
    std::snprintf(buf, sizeof buf, "%s: %d%%", T("Master volume"), static_cast<int>(vol * 100.f + 0.5f));
    drawStep(y, buf, "cfg_opt_vol_dn", "cfg_opt_vol_up");
    std::snprintf(buf, sizeof buf, "%s: %d", T("Max voices"), ed.projSettings.audio.maxVoices);
    drawStep(y + rowH + 8.f, buf, "cfg_opt_voices_dn", "cfg_opt_voices_up");
  } else if (st.activeTab == 2) {
    std::snprintf(buf, sizeof buf, "%s: %.2f", T("UI scale"), ed.projSettings.engine.uiScale);
    drawStep(y, buf, "cfg_opt_uiscale_dn", "cfg_opt_uiscale_up");
    std::snprintf(buf, sizeof buf, "%s: %.1f", T("Contrast"), ed.sceneInfo.render.post.contrast);
    drawStep(y + rowH + 8.f, buf, "cfg_opt_sat_dn", "cfg_opt_sat_up");
  } else {
    pushBtn(cell, {x, y}, {x + w * 0.5f, y + rowH},
            onOff(buf, T("Bloom"), ed.sceneInfo.render.lighting.bloom),
            "cfg_opt_bloom", fs, interactive, hoverIdx, pressed, ed.sceneInfo.render.lighting.bloom);
    std::snprintf(buf, sizeof buf, "%s: %.2f", T("Exposure"), ed.sceneInfo.render.post.exposure);
    drawStep(y + rowH + 8.f, buf, "cfg_opt_exp_dn", "cfg_opt_exp_up");
  }
}

template <class CellT>
inline void drawInteractive(Editor& ed, tool::canvas::Rect r, bool interactive, int hoverIdx, std::span<const int> pressed, CellT& cell) {
  State& st = stateFor(ed);
  const float pad = std::max(8.f, r.w * 0.02f);
  const float tabW = std::max(40.f, (r.w - 5.f * pad) * 0.25f);
  const float tabH = std::max(24.f, std::min(32.f, r.h * 0.08f));   // 24 px: alvo minimo de clique (WCAG 2.2)
  const float fs = std::max(10.f, tabH * 0.45f);
  const char* const tabs[4] = {T("Graphics"), T("Audio"), T("Accessibility"), T("Effects")};
  static const char* const kTabAct[4] = {"cfg_tab_0", "cfg_tab_1", "cfg_tab_2", "cfg_tab_3"};
  for (int t = 0; t < 4; ++t) {
    const float x = r.x + pad + static_cast<float>(t) * (tabW + pad);
    pushBtn(cell, {x, r.y + pad}, {x + tabW, r.y + pad + tabH}, tabs[t], kTabAct[t], fs, interactive, hoverIdx, pressed, st.activeTab == t);
  }
  drawTabBody(ed, st, r.x + pad, r.y + 2.f * pad + tabH + 4.f, r.w - 2.f * pad, tabH, fs, interactive, hoverIdx, pressed, cell);
  const float btnW = std::max(48.f, (r.w - 4.f * pad) / 3.f);
  const float btnY = r.y + r.h - pad - tabH;
  const char* const foot[3] = {T("Save"), T("Reset"), T("Close")};
  static const char* const kFootAct[3] = {"cfg_save", "cfg_reset", "cfg_close"};
  for (int b = 0; b < 3; ++b) {
    const float x = r.x + pad + static_cast<float>(b) * (btnW + pad);
    pushBtn(cell, {x, btnY}, {x + btnW, btnY + tabH}, foot[b], kFootAct[b], fs, interactive, hoverIdx, pressed, false);
  }
}

}  // namespace editor::config_canvas
