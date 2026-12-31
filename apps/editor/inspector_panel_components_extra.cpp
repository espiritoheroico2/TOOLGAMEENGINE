// Inspector: secoes independentes movidas de inspector_panel_components.cpp (Lei 13).
#include "inspector_panel.hpp"

namespace editor::inspector_panel {

void InspectorPanel::script() {
    if (!beginSection(im::Section::Script, T("ToolObject Script"))) return;
    button(innerX_, T("Help: script examples"), [this] { hooks_.openScriptHelp(); }, Metrics::kHelpW);
    nextRow();
    if (!ctx_.script) {
        button(ctrlX_, T("Add Script"), [this] { hooks_.addScript(); });
        nextRow();
        canvas_.addText(innerX_, y_, T("Creates a script file for this object (optional)."), Metrics::kSmallFont, theme_.textDim,
                        width_ - innerX_ - Metrics::kPad);
        nextRow();
        endSection();
        return;
    }
    checkField(T("Script enabled"), &ctx_.script->enabled);
    label(y_, T("File"));
    tipRow(T("File"));   // dica da linha
    canvas_.addText(ctrlX_, y_ + 5.f, ctx_.scriptPath.empty() ? std::string(T("(no file)")) : ctx_.scriptPath, Metrics::kSmallFont + 1.f,
                    theme_.textDim, ctrlW_);
    nextRow();
    button(ctrlX_, T("Edit script"), [this] { hooks_.openScriptWindow(); }, Metrics::kEditW);
    if (!ctx_.scriptPath.empty()) {
        button(ctrlX_ + Metrics::kEditW + Metrics::kGap, T("Edit external"), [this] { hooks_.openScriptExternal(ctx_.scriptPath); },
               Metrics::kExternalW);
    }
    nextRow();
    if (ctx_.playing) {
        canvas_.addText(innerX_, y_ + 5.f, std::string(T("Script status")) + ": " + ctx_.scriptStatus, Metrics::kSmallFont + 1.f,
                        theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
        button(ctrlX_, T("Reload scripts"), [this] { hooks_.reloadScripts(); }, Metrics::kEditW);
        nextRow();
    } else {
        canvas_.addText(innerX_, y_ + 5.f, T("Scripts run while the game is playing (Play)."), Metrics::kSmallFont + 1.f, theme_.textDim,
                        width_ - innerX_ - Metrics::kPad);
        nextRow();
    }
    if (!ctx_.scriptRuntime) {
        canvas_.addText(innerX_, y_ + 5.f, T("This build has no script runtime."), Metrics::kSmallFont + 1.f, warnColor_,
                        width_ - innerX_ - Metrics::kPad);
        nextRow();
    }
    if (ctx_.entityManager) {   // M8: o Entity Manager nao pode ser apagado
        canvas_.addText(innerX_, y_ + 5.f, T("Entity Manager: it cannot be deleted. Its script manages the entities of the game."), Metrics::kSmallFont + 1.f,
                        theme_.textDim, width_ - innerX_ - Metrics::kPad);
        nextRow();
    }
    scriptVariables();
    endSection();
}

void InspectorPanel::scriptVariables() {
    if (!ctx_.scriptVars || ctx_.scriptVars->items.empty()) return;
    canvas_.addText(innerX_, y_ + 5.f, T("Script variables"), Metrics::kFont, headingColor_, width_ - innerX_ - Metrics::kPad);
    tipRow("Script variables");   // dica da linha do titulo
    nextRow();
    for (ScriptVar& v : ctx_.scriptVars->items) {
        switch (static_cast<ScriptVarType>(v.type)) {
            case ScriptVarType::Number: tipKey_ = "Script variable (number)"; numberRow(v.name, &v.num, 3, {-1e9f, 1e9f}); break;
            case ScriptVarType::Text: tipKey_ = "Script variable (text)"; textRow(v.name, v.text, sizeof v.text); break;
            case ScriptVarType::Bool: tipKey_ = "Script variable (yes/no)"; label(y_, v.name); checkField("", &v.flag); break;
            case ScriptVarType::Color: tipKey_ = "Script variable (color)"; swatch(v.name, v.rgb); break;
            case ScriptVarType::Ref: tipKey_ = "Script variable (reference)"; refRow(v); break;
        }
        tipKey_ = nullptr;
    }
}

void InspectorPanel::tags() {
    if (!beginSection(im::Section::Tags, T("Tags"))) return;
    for (std::size_t i = 0; i < ctx_.tagNames.size() && i < ctx_.tagOn.size(); ++i) {
        if (!ctx_.tagOn[i]) continue;
        if (renaming_ == static_cast<int>(i)) {
            tagRenameRow(i);
            continue;
        }
        const bool builtin = i < ctx_.tagBuiltin.size() && ctx_.tagBuiltin[i];
        label(y_, ctx_.tagNames[i].c_str());
        Control& hit = add(Kind::Button, rect(innerX_, y_, labelW_, Metrics::kRowH), nextKey());
        hit.flat = true;
        tipAt(hit.box, "Tag name");   // dica do nome da tag (duplo clique renomeia)
        hit.disabled = disabled_;
        hit.onClick = [this, i, builtin] { onTagNameClick(i, builtin); };
        button(ctrlX_, T("Remove"), [this, i] { hooks_.removeTagIndex(i); }, Metrics::kButtonW);
        nextRow();
    }
    textRow(T("New tag"), newTag_, sizeof newTag_);
    button(ctrlX_, T("Add tag"), [this] {
        if (disabled_ || newTag_[0] == 0) return;
        tagMsg_ = hooks_.addTagNamed(newTag_) ? std::string() : std::string(T("Too many tags (limit 128)."));
        newTag_[0] = 0;
    }, Metrics::kButtonW);
    nextRow();
    std::vector<std::string> options;
    std::vector<std::size_t> ids;
    for (std::size_t i = 0; i < ctx_.tagNames.size() && i < ctx_.tagOn.size(); ++i) {
        if (ctx_.tagOn[i]) continue;
        options.push_back(ctx_.tagNames[i]);
        ids.push_back(i);
    }
    drop(T("Existing tag"), options, options.size(), [this, ids](std::size_t k) {
        if (k < ids.size()) hooks_.addTagIndex(ids[k]);
    });
    if (!tagMsg_.empty()) {
        canvas_.addText(innerX_, y_, tagMsg_, Metrics::kFont, theme_.error, width_ - innerX_ - Metrics::kPad);
        nextRow();
    }
    endSection();
}

void InspectorPanel::onTagNameClick(std::size_t i, bool builtin) {
    if (disabled_ || builtin) return;
    const std::uint32_t now = static_cast<std::uint32_t>(SDL_GetTicks());
    const bool twice = lastTagClick_ == static_cast<int>(i) && now - lastTagClickMs_ < 400u;
    lastTagClick_ = static_cast<int>(i);
    lastTagClickMs_ = now;
    if (!twice) return;
    renaming_ = static_cast<int>(i);
    std::snprintf(renameBuf_, sizeof renameBuf_, "%s", ctx_.tagNames[i].c_str());
    renameFocus_ = true;
    tagMsg_ = T("Enter confirms, Esc cancels.");
    lastTagClick_ = -1;
}

void InspectorPanel::tagRenameRow(std::size_t i) {
    label(y_, ctx_.tagNames[i].c_str());
    tipAt(rect(innerX_, y_, width_ - innerX_ - Metrics::kPad, Metrics::kRowH), "Rename tag");   // dica da linha em renomeacao
    Control& c = add(Kind::Text, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
    c.text = renameBuf_;
    c.setText = [this](const std::string& t) { std::snprintf(renameBuf_, sizeof renameBuf_, "%s", t.c_str()); };
    c.onEnter = [this, i] {
        const std::string to = renameBuf_;
        renaming_ = -1;
        if (hooks_.renameTagIndex && hooks_.renameTagIndex(i, to)) tagMsg_.clear();
        else tagMsg_ = std::string(T("Could not rename: the name is empty, too long, already used, or a built-in tag."));
    };
    c.onCancel = [this] { renaming_ = -1; tagMsg_.clear(); };
    if (renameFocus_) {
        renameFocus_ = false;
        startEdit(c, SDL_GetKeyboardFocus());
    }
    nextRow();
}

void InspectorPanel::animatorSection() {
    AnimatorComp& a = *ctx_.animator;
    if (!beginSection(im::Section::Animator, T("Animator"))) return;
    refField(T("Controller"), a.graph, sizeof a.graph, "asset-anim");
    checkField(T("Enabled"), &a.enabled);
    slider(T("Speed"), &a.speed, {0.f, 4.f}, true, {-100.f, 100.f});
    if (ctx_.animGraphBad) note(T("Controller file not found or not a valid .toolanim."), theme_.error);
    if (a.graph[0] && hooks_.editAnimGraph) { button(ctrlX_, T("Edit graph"), hooks_.editAnimGraph, Metrics::kButtonW); nextRow(); }
    for (AnimParam& p : a.params) numberRow(p.name, &p.value, 3);
    endSection();
}

void InspectorPanel::rigSection() {
    RigComp& r = *ctx_.rig;
    if (!beginSection(im::Section::Rig, T("Rig"))) return;
    refField(T("Rig file"), r.rig, sizeof r.rig, "asset-rig");
    checkField(T("Enabled"), &r.enabled);
    if (ctx_.rigBad) note(T("Rig file not found or not a valid .toolrig."), theme_.error);
    endSection();
}

void InspectorPanel::audio() {
    AudioSource& a = *ctx_.audio;
    if (!beginSection(im::Section::Audio, T("Audio Source"))) return;
    assetRow(T("Sound file"), editor::AssetKind::Audio, a.clip, sizeof a.clip);
    slider(T("Volume"), &a.volume, {0.f, 2.f});
    checkField(T("Loop"), &a.loop);
    checkField(T("Play on start"), &a.playOnStart);
    checkField(T("3D sound (needs a Sound Ear)"), &a.spatial);
    if (a.spatial) {
        slider(T("Min distance"), &a.minDistance, {0.1f, 100.f});
        slider(T("Max distance (m, silent beyond Sound Ear)"), &a.maxDistance, {1.f, 1000.f});
        if (!ctx_.audioSilent.empty()) note(ctx_.audioSilent.c_str(), theme_.error);
    }
    button(ctrlX_, T("Preview"), [this, &a] {
        if (a.clip[0]) hooks_.previewSound(a.clip);
    });
    button(ctrlX_ + Metrics::kButtonW + Metrics::kGap, T("Stop"), [this] { hooks_.stopSound(); });
    nextRow();
    endSection();
}

void InspectorPanel::fxMeshRows(tool::particles::Effect& fx) {
    using tool::particles::MeshKind;
    using tool::particles::MeshTurn;
    tipKey_ = "Particle shape";   // "Shape" tambem existe no Mesh Renderer
    drop(T("Shape"), tr({"Dot", "Square", "Triangle", "Star", "Ring", "Streak (motion)", "Smoke"}),
         static_cast<std::size_t>(std::min<tool::u32>(fx.form, 6u)), [&fx](std::size_t i) { fx.form = static_cast<tool::u32>(i); });
    drop(T("Particle body"), tr({"Sprite (faces the camera)", "Cube", "Sphere", "Project model", "Ribbon (follows the object)"}), static_cast<std::size_t>(fx.mesh),
         [&fx](std::size_t i) { fx.mesh = static_cast<MeshKind>(i); });
    if (fx.mesh == MeshKind::Ribbon) { ribbonRows(fx.ribbon); return; }
    if (fx.mesh == MeshKind::Sprite) return;
    if (fx.mesh == MeshKind::Model) {
        assetRowStr(T("Particle model"), editor::AssetKind::Model, fx.meshFile.c_str(), [&fx](const std::string& s) { fx.meshFile = s; });
        intRow(T("Max bodies"), &fx.meshMax, 1, 65536);
    }
    drop(T("Body rotation"), tr({"None", "Faces where it goes", "Spins on a random axis"}), static_cast<std::size_t>(fx.meshTurn),
         [&fx](std::size_t i) { fx.meshTurn = static_cast<MeshTurn>(i); });
    if (fx.meshTurn == MeshTurn::Tumble) numberRow(T("Body spin (deg/s)"), &fx.meshSpin, 0, {-7200.f, 7200.f});
}

void InspectorPanel::ribbonRows(tool::particles::RibbonDesc& r) {
    numberRow(T("Ribbon life (s)"), &r.life, 2, {0.05f, 60.f});
    numberRow(T("Ribbon width"), &r.width, 3, {0.f, 50.f});
    numberRow(T("Ribbon end width"), &r.widthEnd, 3, {0.f, 50.f});
    numberRow(T("Ribbon rise (m/s)"), &r.rise, 2, {-50.f, 50.f});
    numberRow(T("Ribbon wave (m/s)"), &r.wave, 2, {0.f, 50.f});
    intRow(T("Ribbon points"), &r.points, tool::particles::kMinRibbonPoints, tool::particles::kMaxRibbonPoints);
}

void InspectorPanel::projectileSection() {
    tool::scene::ProjectileComp& pr = *ctx_.projectile;
    if (!beginSection(im::Section::Tools, T("Projectile"))) return;
    checkField(T("Launch on create"), &pr.launchOnCreate);
    numberRow(T("Launch force (m/s)"), &pr.speed, 2, {0.f, 5000.f});
    vecRow(T("Shot direction"), pr.direction, 2, {-1000.f, 1000.f});
    numberRow(T("Max life (s)"), &pr.maxLife, 2, {0.05f, 300.f});
    numberRow(T("Max distance (0 = no limit)"), &pr.maxDistance, 0, {0.f, 1e6f});
    numberRow(T("Radius"), &pr.radius, 2, {0.01f, 50.f});
    checkField(T("Destroy on collide"), &pr.destroyOnCollide);
    textRow(T("Hit event"), pr.hitEvent, sizeof pr.hitEvent);
    int cap = static_cast<int>(pr.maxCapacity);
    intRow(T("Max alive"), &cap, 1, 16384);
    pr.maxCapacity = static_cast<std::uint32_t>(std::clamp(cap, 1, 16384));
    checkField(T("Recycle oldest"), &pr.recycleOldest);
    button(ctrlX_, T("Remove Projectile"), [this] { hooks_.removeResource(static_cast<int>(im::Resource::Projectile)); }, Metrics::kRemoveW);
    nextRow();
    endSection();
}

void InspectorPanel::gameplaySections() {
    if (ctx_.projectile) projectileSection();
    if (ctx_.detail) detailSection();
}

void InspectorPanel::detailSection() {
    tool::scene::DetailLevelComp& d = *ctx_.detail;
    if (!beginSection(im::Section::Tools, T("Level of Detail"))) return;
    checkField(T("Enabled"), &d.enabled);
    numberRow(T("Medium from (m)"), &d.mediumDistance, 1, {0.f, 1e5f});
    numberRow(T("Far from (m)"), &d.farDistance, 1, {0.f, 1e5f});
    intRow(T("Medium: script every N frames"), &d.scriptMedium, 1, tool::scene::kMaxScriptEvery);
    intRow(T("Far: script every N frames"), &d.scriptFar, 1, tool::scene::kMaxScriptEvery);
    checkField(T("Far: play sounds"), &d.soundFar);
    checkField(T("Far: cast shadows"), &d.shadowFar);
    checkField(T("Far: ray tracing"), &d.rayTracingFar);
    checkField(T("Simple mesh: show only when the parent is far"), &d.onlyFar);
    button(ctrlX_, T("Remove Level of Detail"), [this] { hooks_.removeResource(static_cast<int>(im::Resource::DetailLevel)); }, Metrics::kRemoveW);
    nextRow();
    endSection();
}

void InspectorPanel::effectBoxSection() {
    tool::scene::EffectBoxComp& b = *ctx_.effectBox;
    if (!beginSection(im::Section::Tools, T("Effect Box"))) return;
    checkField(T("Enabled"), &b.enabled);
    int sh = static_cast<int>(b.shape);
    drop(T("Shape"), tr({"Box", "Sphere", "Global"}), static_cast<std::size_t>(std::clamp(sh, 0, 2)),
         [&b](std::size_t i) { b.shape = static_cast<tool::scene::EffectBoxComp::Shape>(i); });
    if (b.shape == tool::scene::EffectBoxComp::Shape::Sphere) numberRow(T("Radius"), &b.radius, 2, {0.f, 10000.f});
    else if (b.shape == tool::scene::EffectBoxComp::Shape::Box) vecRow(T("Half extents"), b.halfExtents, 2, {0.f, 10000.f});
    numberRow(T("Blend distance"), &b.blendDistance, 2, {0.f, 1000.f});
    intRow(T("Priority"), &b.priority, -1000, 1000);
    checkField(T("Override PostFx"), &b.overridePostFx);
    if (b.overridePostFx) {
        slider(T("Exposure"), &b.exposure, {0.05f, 10.f});
        slider(T("Saturation"), &b.saturation, {0.f, 3.f});
    }
    checkField(T("Override Fog"), &b.overrideFog);
    if (b.overrideFog) {
        swatch(T("Fog color"), b.fogColor);
        slider(T("Fog density"), &b.fogDensity, {0.f, 1.f});
    }
    checkField(T("Override Reverb"), &b.overrideReverb);
    if (b.overrideReverb) {
        slider(T("Reverb wet"), &b.reverbWet, {0.f, 1.f});
        slider(T("Reverb room size"), &b.reverbRoomSize, {0.1f, 10.f});
    }
    checkField(T("Override Particles"), &b.overrideParticles);
    if (b.overrideParticles) slider(T("Particle rate scale"), &b.particleRateScale, {0.f, 10.f});
    endSection();
}

void InspectorPanel::narrativeManagerSection() {
    NarrativeManagerComp& nm = *ctx_.narrativeMgr;
    if (!beginSection(im::Section::Tools, T("Narrative Manager"))) return;
    textRow(T("Narrative graph"), nm.graphPath, sizeof nm.graphPath);
    checkField(T("Persist globals"), &nm.persistGlobals);
    endSection();
}

}  // namespace editor::inspector_panel
