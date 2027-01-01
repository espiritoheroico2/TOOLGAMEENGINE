// Inspector: nome, Transform, malha e materiais, luzes, camera, pos-processamento, sonda e sprite.
#include "inspector_panel.hpp"

namespace editor::inspector_panel {

void InspectorPanel::header() {
    canvas_.addText(Metrics::kPad, y_, F("Entity %u (generation %u)", ctx_.entityIndex, ctx_.entityGeneration), Metrics::kSmallFont + 1.f,
                    theme_.textDim, width_ - 2.f * Metrics::kPad);
    y_ += Metrics::kRowH - 4.f;
    if (ctx_.name) textRow(T("Name"), ctx_.name->text, sizeof ctx_.name->text);
    if (ctx_.renderLayers && !ctx_.renderLayers->layers.empty()) {
        std::vector<std::string> opts;
        opts.reserve(ctx_.renderLayers->layers.size());
        std::size_t curIdx = 0;
        for (std::size_t i = 0; i < ctx_.renderLayers->layers.size(); ++i) {
            const auto& l = ctx_.renderLayers->layers[i];
            opts.push_back(l.name + " (id " + std::to_string(l.id) + ")");
            if (l.id == ctx_.entityLayerId) curIdx = i;
        }
        drop(T("Render Layer"), std::move(opts), curIdx, [this](std::size_t idx) {
            if (ctx_.renderLayers && idx < ctx_.renderLayers->layers.size() && hooks_.setRenderLayer) {
                hooks_.setRenderLayer(ctx_.renderLayers->layers[idx].id);
            }
        });
    }
    check(T("Active"), ctx_.active, [this](bool on) { hooks_.setActive(on); });
    // Travado: o checkbox funciona mesmo com o resto do bloco so de leitura.
    tipRow(T("Locked (editor only)"));   // dica da linha
    Control& lk = add(Kind::Check, rect(ctrlX_, y_, ctrlW_, Metrics::kRowH), nextKey());
    lk.disabled = false;
    lk.checked = ctx_.locked;
    lk.setB = [this](bool on) { hooks_.setLocked(on); };
    canvas_.addText(ctrlX_ + Metrics::kCheckBox + Metrics::kCheckGap, y_ + 5.f, ctx_.lockedByParent ? T("Locked by the parent object") : T("Locked (editor only)"), Metrics::kFont, theme_.text,
                    ctrlW_ - Metrics::kCheckBox - Metrics::kCheckGap);
    nextRow();
}

void InspectorPanel::transform() {
    Transform& t = *ctx_.transform;
    if (!beginSection(im::Section::Transform, T("Transform"))) return;
    vecRow(T("Position"), t.pos, 2);
    const bool isSprite = ctx_.sprite != nullptr;
    const std::uint64_t me = (static_cast<std::uint64_t>(ctx_.entityIndex) << 32) | ctx_.entityGeneration;
    const bool unlocked = rotUnlockedFor_ == me;
    int lockMask = 0;
    for (int a = 0; a < 3; ++a) if (defaults2d::rotationLocked(isSprite, unlocked, a)) lockMask |= 1 << a;
    vecRow(T("Rotation"), t.rot, 1, {-1e9f, 1e9f}, lockMask);   // sprite: so Z por padrao (Q-207d)
    if (isSprite) check(T("Unlock X/Y rotation"), unlocked, [this, me](bool on) { rotUnlockedFor_ = on ? me : 0; });
    vecRow(T("Scale"), t.scale, 2);
    endSection();
}

void InspectorPanel::materialRows(MeshRenderer& m) {
    std::vector<std::string> options{T("(none)")};
    std::size_t selected = 0;
    const char* curMat = m.materialName();
    if (hooks_.materialNames) for (const std::string& n : hooks_.materialNames()) {
        if (n == curMat) selected = options.size();
        options.push_back(n);
    }
    if (curMat[0] && selected == 0) { options.push_back(curMat); selected = options.size() - 1; }   // material que sumiu: mostra o nome
    const std::vector<std::string> list = options;
    const float matY = y_;
    drop(T("Material"), std::move(options), selected, [&m, list](std::size_t i) {
        m.setMaterialName(i == 0 || i >= list.size() ? std::string() : list[i]);
    });
    // Arrastar um material (Materials/*.json) ou grafo Shader Nodes para o campo aplica no objeto.
    dropZone(rect(ctrlX_, matY, ctrlW_, Metrics::kRowH), "asset-material asset-shadergraph", [this, &m](const std::string& rel) {
        if (material_asset::isShaderGraphFile(rel)) {
            if (hooks_.assignShaderGraphToObject) hooks_.assignShaderGraphToObject(rel);
            return;
        }
        const std::string n = dragref::materialNameOf(rel);
        if (!n.empty()) m.setMaterialName(n);
    });
    std::vector<RowButton> actions{{T("Create from object"), [this] { if (hooks_.materialFromObject) hooks_.materialFromObject(); }, tool_icons::Icon::Material},
                                   {T("Clear"), [&m] { m.setMaterialName(""); }, tool_icons::Icon::Close, "Clear material"}};   // "Clear" tambem existe no Voxel
    if (m.materialId != 0 && hooks_.deleteMaterial) {
        const std::string matToDel = m.materialName();
        actions.push_back({T("Delete"), [this, matToDel] { if (hooks_.deleteMaterial) hooks_.deleteMaterial(matToDel); }, tool_icons::Icon::Delete});
    }
    buttonRow(ctrlX_, actions);
    if (m.materialId == 0) return;
    const int flags = hooks_.materialFlags ? hooks_.materialFlags(m.materialName()) : 0;
    auto note = [&](const char* key) {
        canvas_.addText(ctrlX_, y_ + 2.f, T(key), Metrics::kSmallFont, theme_.textDim, ctrlW_);
        nextRow();
    };
    if (flags & 1) note("Material not found: using this object's own values.");
    else note("Values come from the material.");
}

void InspectorPanel::advancedMaterialRows(MeshRenderer& m, bool hasMat) {
    (void)hasMat;   // PN-19: nao bloqueia edicao de parametros do material quando ha shader/material vinculado
    const bool prevDisabled = disabled_;
    assetRowStr(T("Normal map"), editor::AssetKind::Image, m.normalMapPath(), [&m](const std::string& s) { m.setNormalMapPath(s); });
    // Gerar normal map a partir do modelo/textura do objeto ou excluir o normal map atual.
    std::vector<RowButton> actions{{T("Generate normal"), [this] { if (hooks_.generateNormalMap) hooks_.generateNormalMap(); }, tool_icons::Icon::Normals}};
    if (m.normalMapId != 0) actions.push_back({T("Delete"), [this] { if (hooks_.deleteNormalMap) hooks_.deleteNormalMap(); }, tool_icons::Icon::Delete});
    buttonRow(ctrlX_, actions);
    slider(T("Normal strength"), &m.normalStrength, {0.f, 2.f}, m.normalMapId != 0);
    // Tiling (> 0) e offset: dois campos numericos por linha (U e V).
    const float cell = (ctrlW_ - Metrics::kGap) / 2.f;
    label(y_, T("UV tiling"));
    tipRow(T("UV tiling"));   // dica da linha
    numberCell(ctrlX_, cell, 'U', &m.uvTiling[0], 2, {0.01f, 1000.f});
    numberCell(ctrlX_ + cell + Metrics::kGap, cell, 'V', &m.uvTiling[1], 2, {0.01f, 1000.f});
    nextRow();
    label(y_, T("UV offset"));
    tipRow(T("UV offset"));   // dica da linha
    numberCell(ctrlX_, cell, 'U', &m.uvOffset[0], 2, {-1000.f, 1000.f});
    numberCell(ctrlX_ + cell + Metrics::kGap, cell, 'V', &m.uvOffset[1], 2, {-1000.f, 1000.f});
    nextRow();
    slider(T("Alpha cutoff"), &m.alphaCutoff, {0.f, 1.f});
    checkField(T("Double sided"), &m.doubleSided);
    // Espelho planar (docs/planos/54): liga/desliga pelo hook (adiciona ou tira o componente); os valores editam o componente.
    {
        bool mirrorOn = ctx_.planarMirror != nullptr;
        const bool wasOn = mirrorOn;
        checkField(T("Planar mirror"), &mirrorOn);
        if (mirrorOn != wasOn && hooks_.setPlanarMirror) hooks_.setPlanarMirror(mirrorOn);
        if (ctx_.planarMirror) {
            slider(T("Mirror strength"), &ctx_.planarMirror->strength, {0.f, 1.f});
            slider(T("Mirror resolution"), &ctx_.planarMirror->resScale, {0.25f, 1.f});
            slider(T("Mirror cull radius (m)"), &ctx_.planarMirror->cullRadius, {0.5f, 200.f});
            slider(T("Mirror max distance (m)"), &ctx_.planarMirror->maxDist, {1.f, 1000.f});
        }
    }
    disabled_ = prevDisabled;
}

void InspectorPanel::materialAssetSection() {
    material_asset::MaterialAsset& ma = *ctx_.materialAsset;
    if (!beginSection(im::Section::MaterialAsset, T("Material Asset"))) return;
    canvas_.addText(innerX_, y_ + 2.f, ctx_.materialAssetPath, Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
    nextRow();
    auto saveNow = [this] { if (hooks_.saveMaterialAsset) hooks_.saveMaterialAsset(); };
    swatch(T("Color"), ma.albedo, true, &ma.albedo[3]);
    static const char* const kShaders[] = {"pbr", "unlit", "glossy", "reflective", "hologram", "toon", "emissive"};
    std::size_t shIdx = 0;
    for (std::size_t i = 0; i < 7; ++i) if (ma.shader == kShaders[i]) shIdx = i;
    drop(T("Shader"), tr({"PBR (Principled)", "Unlit", "Glossy", "Reflective", "Hologram", "Toon", "Emissive"}), shIdx,
         [&ma, saveNow](std::size_t i) { ma.shader = kShaders[std::min<std::size_t>(i, 6)]; saveNow(); });
    drop(T("Blend mode"), tr({"Opaque", "Alpha", "Additive"}), static_cast<std::size_t>(ma.blend),
         [&ma, saveNow](std::size_t i) { ma.blend = static_cast<material_asset::Blend>(std::min<std::size_t>(i, 2)); saveNow(); });
    slider(T("Roughness"), &ma.roughness, {0.05f, 1.f});
    slider(T("Metallic"), &ma.metallic, {0.f, 1.f});
    assetRowStr(T("Texture"), editor::AssetKind::Image, ma.texture.c_str(), [&ma, saveNow](const std::string& s) { ma.texture = s; saveNow(); });
    assetRowStr(T("Normal map"), editor::AssetKind::Image, ma.normalMap.c_str(), [&ma, saveNow](const std::string& s) { ma.normalMap = s; saveNow(); });
    slider(T("Normal strength"), &ma.normalStrength, {0.f, 2.f}, !ma.normalMap.empty());
    const float cell = (ctrlW_ - Metrics::kGap) / 2.f;
    label(y_, T("UV tiling"));
    tipRow(T("UV tiling"));
    numberCell(ctrlX_, cell, 'U', &ma.uvTiling[0], 2, {0.01f, 1000.f}, saveNow);
    numberCell(ctrlX_ + cell + Metrics::kGap, cell, 'V', &ma.uvTiling[1], 2, {0.01f, 1000.f}, saveNow);
    nextRow();
    label(y_, T("UV offset"));
    tipRow(T("UV offset"));
    numberCell(ctrlX_, cell, 'U', &ma.uvOffset[0], 2, {-1000.f, 1000.f}, saveNow);
    numberCell(ctrlX_ + cell + Metrics::kGap, cell, 'V', &ma.uvOffset[1], 2, {-1000.f, 1000.f}, saveNow);
    nextRow();
    slider(T("Alpha cutoff"), &ma.alphaCutoff, {0.f, 1.f});
    check(T("Double sided"), ma.doubleSided, [&ma, saveNow](bool on) { ma.doubleSided = on; saveNow(); });
    check(T("Pixel art (no filtering)"), ma.textureNearest, [&ma, saveNow](bool on) { ma.textureNearest = on; saveNow(); });
    swatch(T("Emission color"), ma.emissive, true, &ma.emissive[3]);
    slider(T("Emission intensity"), &ma.emissiveStrength, {0.f, 50.f});
    // Shader Nodes (bake CPU -> texturas do material): escolha por lista ou arraste do Assets.
    materialShaderGraphRows(ma);
    endSection();
}

void InspectorPanel::materialShaderGraphRows(material_asset::MaterialAsset& ma) {
    auto saveNow = [this] { if (hooks_.saveMaterialAsset) hooks_.saveMaterialAsset(); };
    std::vector<std::string> sgOpts{T("(none)")};
    std::size_t sgSel = 0;
    const std::vector<std::string> found = hooks_.shaderGraphAssets ? hooks_.shaderGraphAssets()
        : (hooks_.assets ? hooks_.assets(editor::AssetKind::Text) : std::vector<std::string>{});
    for (const std::string& rel : found) {
        if (!material_asset::isShaderGraphFile(rel)) continue;
        if (rel == ma.shaderGraph) sgSel = sgOpts.size();
        sgOpts.push_back(rel);
    }
    if (!ma.shaderGraph.empty() && sgSel == 0) {
        sgOpts.push_back(ma.shaderGraph);
        sgSel = sgOpts.size() - 1;
    }
    const std::vector<std::string> sgList = sgOpts;
    const float sgY = y_;
    drop(T("Shader Nodes"), std::move(sgOpts), sgSel, [&ma, saveNow, sgList](std::size_t i) {
        ma.shaderGraph = (i == 0 || i >= sgList.size()) ? std::string() : sgList[i];
        saveNow();
    });
    dropZone(rect(ctrlX_, sgY, ctrlW_, Metrics::kRowH), "asset-shadergraph", [&ma, saveNow](const std::string& rel) {
        ma.shaderGraph = rel;
        saveNow();
    });
    if (ma.shaderGraph.empty()) return;
    static constexpr int kBakeRes[] = {128, 256, 512, 1024};
    std::size_t resIdx = 2;
    for (std::size_t i = 0; i < 4; ++i) if (ma.bakeRes == kBakeRes[i]) resIdx = i;
    drop(T("Bake resolution"), {"128", "256", "512", "1024"}, resIdx, [&ma, saveNow](std::size_t i) {
        ma.bakeRes = kBakeRes[std::min<std::size_t>(i, 3)];
        saveNow();
    });
    buttonRow(ctrlX_, {{T("Open in Shader Nodes"), [this, &ma] { if (hooks_.openShaderGraph) hooks_.openShaderGraph(ma.shaderGraph); }, tool_icons::Icon::Pencil},
                       {T("Clear"), [&ma, saveNow] { ma.shaderGraph.clear(); saveNow(); }, tool_icons::Icon::Close}});
    canvas_.addText(innerX_, y_, T("Shader Nodes bake on CPU (Time = 0). Roughness/metallic/emission use graph average."),
                    Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
    nextRow();
}

void InspectorPanel::mesh() {
    MeshRenderer& m = *ctx_.mesh;
    if (!beginSection(im::Section::MeshRenderer, T("Mesh Renderer"))) return;
    const bool hasMat = m.materialId != 0;   // com material, cor/rugosidade/metalico/opacidade vem dele
    float top = 0.f;
    if (sub(im::Section::MeshSubMat, T("Mesh & Material"), top)) {
        drop(T("Shape"), tr({"Cube", "Sphere", "Plane", "Model", "Cylinder", "Cone", "Capsule", "Wheel", "Triangle prism", "Hexagon prism"}),
             static_cast<std::size_t>(std::clamp(m.shape, 0, 9)), [&m](std::size_t i) { m.shape = static_cast<int>(i); });
        if (m.shape == 3) {
            assetRowStr(T("Model file"), editor::AssetKind::Model, m.modelPath(), [&m](const std::string& s) { m.setModelPath(s); });
            if (m.modelId == 0) {
                canvas_.addText(ctrlX_, y_ + 2.f, T("Import a .glb/.gltf/.fbx in Assets and pick it here."), Metrics::kSmallFont, theme_.textDim, ctrlW_);
                nextRow();
            }
        }
        assetRowStr(T("Texture"), editor::AssetKind::Image, m.texturePath(), [&m](const std::string& s) { m.setTexturePath(s); });
        materialRows(m);
        if (m.shape == 3 && m.node >= 0) {
            canvas_.addText(innerX_, y_, T("Imported node. Each part keeps its file material unless you override it below."), Metrics::kSmallFont,
                            theme_.textDim, width_ - innerX_ - Metrics::kPad);
            nextRow();
            partsRows();
        }
        meshSlotRows();
    }
    endSub(top);

    if (sub(im::Section::MeshSubSurface, T("Surface & Shader"), top)) {
        if (!(m.shape == 3 && m.node >= 0)) {
            swatch(T("Color"), m.color, !hasMat, &m.opacity);
            drop(T("Shader"), tr({"PBR (Principled)", "Unlit", "Glossy", "Reflective", "Hologram", "Toon", "Emissive"}),
                 static_cast<std::size_t>(std::clamp<int>(m.shaderMode, 0, 6)),
                 [&m](std::size_t i) { m.shaderMode = static_cast<std::uint8_t>(i); });
            drop(T("Blend mode"), tr({"Opaque", "Alpha Clip (Cutout)", "Transparent", "Additive"}),
                 static_cast<std::size_t>(std::clamp<int>(m.blendMode, 0, 3)),
                 [&m](std::size_t i) {
                     m.blendMode = static_cast<std::uint8_t>(i);
                     if (i == 0) { m.opacity = 1.f; m.alphaCutoff = 0.f; }
                     else if (i == 1) { m.opacity = 1.f; if (m.alphaCutoff <= 0.f) m.alphaCutoff = 0.5f; }
                     else if (i == 2) { if (m.opacity >= 0.99f) m.opacity = 0.5f; }
                 });
            slider(T("Roughness"), &m.roughness, {0.05f, 1.f}, !hasMat);
            slider(T("Metallic"), &m.metallic, {0.f, 1.f}, !hasMat);
            slider(T("Clearcoat"), &m.clearcoat, {0.f, 1.f}, !hasMat);
            slider(T("Transmission (Glass)"), &m.transmission, {0.f, 1.f}, !hasMat);
        }
        slider(T("Opacity"), &m.opacity, {0.f, 1.f}, !hasMat);
        advancedMaterialRows(m, hasMat);
    }
    endSub(top);

    if (sub(im::Section::MeshSubLighting, T("Lighting & Effects"), top)) {
        SssLocalComp* sl = ctx_.sssLocal;
        int sssMode = 0;
        if (m.sspEnabled) {
            if (sl) {
                sssMode = (sl->curve.mode != 0) ? std::clamp(sl->curve.mode, 0, 2) : (sl->curve.enabled ? 2 : 0);
            } else {
                sssMode = 2;
            }
        }
        drop(T("Subsurface (SSS)"), tr({"Off", "Physical (Burley SSS)", "Stylized (SSP)"}),
             static_cast<std::size_t>(sssMode), [this, &m, sl](std::size_t idx) {
                 const int newMode = static_cast<int>(std::clamp<std::size_t>(idx, 0, 2));
                 m.sspEnabled = (newMode != 0);
                 if (hooks_.setLocalSssMode) {
                     hooks_.setLocalSssMode(newMode);
                 } else if (sl) {
                     sl->curve.mode = newMode;
                     sl->curve.enabled = (newMode != 0);
                     if (newMode == 1 && sl->curve.preset >= 0 && sl->curve.preset <= 3) {
                         editor::sss::applyPhysicalPreset(sl->curve, sl->curve.preset);
                     }
                 }
             });
        if (sssMode == 1 && sl) {
            if (sl->curve.preset >= 0 && sl->curve.preset <= 3 && !editor::sss::matchesPhysicalPreset(sl->curve, sl->curve.preset)) {
                sl->curve.preset = 4;
            }
            drop(T("SSS preset"), tr({"Skin", "Wax", "Marble", "Foliage", "Custom"}),
                 static_cast<std::size_t>(std::clamp(sl->curve.preset, 0, 4)), [sl](std::size_t idx) {
                     const int p = static_cast<int>(std::clamp<std::size_t>(idx, 0, 4));
                     if (p <= 3) editor::sss::applyPhysicalPreset(sl->curve, p);
                     else sl->curve.preset = 4;
                 });
            auto markCustom = [sl] { sl->curve.preset = 4; };
            swatch(T("Scatter color"), sl->curve.scatterColor);
            slider(T("Radius (m)"), &sl->curve.radius, {0.0005f, 0.2f}, true, {0.0005f, 1.f}, markCustom);
            slider(T("Transmission"), &sl->curve.transmission, {0.f, 2.f}, true, {}, markCustom);
            slider(T("Thickness"), &sl->curve.thickness, {0.01f, 5.f}, true, {}, markCustom);
            slider(T("Distortion"), &sl->curve.distortion, {0.f, 1.f}, true, {}, markCustom);
            slider(T("Power"), &sl->curve.power, {1.f, 16.f}, true, {}, markCustom);
        } else if (sssMode == 2) {
            if (sl) {
                slider(T("SSS wrap"), &sl->curve.wrap, {0.f, 1.f});
                slider(T("SSS strength"), &sl->curve.strength, {0.f, 1.f});
            }
            if (hooks_.editLocalSss) {
                label(y_, T("SSP curve"));
                tipRow(T("SSP curve"));
                button(ctrlX_, T("Edit curve"), hooks_.editLocalSss, ctrlW_);
                nextRow();
            }
        }
        checkField(T("Cast shadow"), &m.castShadow);
        checkField(T("Receive shadow"), &m.receiveShadow);
        checkField(T("Enable emission"), &m.emissionOn);
        swatch(T("Emission color"), m.emissive, m.emissionOn, &m.emissive[3]);
        slider(T("Emission intensity"), &m.emissiveIntensity, {0.f, 50.f}, m.emissionOn);
        checkField(T("Enable fog"), &m.fogOn);
        swatch(T("Fog color"), m.fogColor, m.fogOn, &m.fogColor[3]);
        slider(T("Fog amount"), &m.fogAmount, {0.f, 1.f}, m.fogOn);
        slider(T("Fog start"), &m.fogStart, {0.f, 1000.f}, m.fogOn);
        slider(T("Fog end"), &m.fogEnd, {0.f, 1000.f}, m.fogOn);
    }
    endSub(top);

    if (sub(im::Section::MeshSubPivot, T("Pivot & Axes"), top)) {
        meshImportFixRows();
    }
    endSub(top);
    endSection();
}

void InspectorPanel::meshSlotRows() {
    MeshSlotsComp* ms = ctx_.meshSlots;
    if (!ms) {
        button(ctrlX_, T("Add material slot"), [this] { if (hooks_.addMeshSlot) hooks_.addMeshSlot(); }, Metrics::kButtonW + 60.f);
        nextRow();
        return;
    }
    canvas_.addText(innerX_, y_, T("Slot 0 is the object material above. Assign faces to slots in the Mesh Editor."), Metrics::kSmallFont,
                    theme_.textDim, width_ - innerX_ - Metrics::kPad);
    nextRow();
    // Opcoes: "(object)" (vazio = material do objeto) e os materiais do projeto.
    std::vector<std::string> options{T("(object)")};
    if (hooks_.materialNames) for (const std::string& n : hooks_.materialNames()) options.push_back(n);
    for (std::size_t i = 1; i < ms->materials.size(); ++i) {
        std::size_t cur = 0;
        for (std::size_t k = 1; k < options.size(); ++k) if (options[k] == ms->materials[i]) cur = k;
        // Rotulos fixos (ponteiros validos): ate 8 slots tem rotulo proprio; acima disso usa o ultimo.
        static const char* const kSlotLabels[] = {"Slot 1 material", "Slot 2 material", "Slot 3 material", "Slot 4 material",
                                                   "Slot 5 material", "Slot 6 material", "Slot 7 material", "Slot 8 material"};
        const char* label = kSlotLabels[std::min<std::size_t>(i - 1, 7)];
        const float slotY = y_;
        drop(label, options, cur, [this, ms, i, options](std::size_t k) {
            ms->materials[i] = k == 0 ? std::string() : options[k];
            if (hooks_.syncMeshSlots) hooks_.syncMeshSlots();
        });
        dropZone(rect(ctrlX_, slotY, ctrlW_, Metrics::kRowH), "asset-material asset-shadergraph", [this, ms, i](const std::string& rel) {
            if (material_asset::isShaderGraphFile(rel)) {
                if (hooks_.assignShaderGraphToSlot) hooks_.assignShaderGraphToSlot(i, rel);
                return;
            }
            const std::string n = dragref::materialNameOf(rel);
            if (n.empty()) return;
            ms->materials[i] = n;
            if (hooks_.syncMeshSlots) hooks_.syncMeshSlots();
        });
    }
    std::vector<RowButton> slots{{T("Add slot"), [this] { if (hooks_.addMeshSlot) hooks_.addMeshSlot(); }, tool_icons::Icon::Plus}};
    if (ms->materials.size() > 1) slots.push_back({T("Remove last slot"), [this] { if (hooks_.removeMeshSlot) hooks_.removeMeshSlot(); }, tool_icons::Icon::Minus});
    buttonRow(ctrlX_, slots);
}

void InspectorPanel::meshImportFixRows() {
    bool on = ctx_.importFix != nullptr;
    const bool wasOn = on;
    checkField(T("Fix pivot and axes"), &on);
    if (on != wasOn && hooks_.setImportFix) hooks_.setImportFix(on);
    if (!ctx_.importFix) return;
    MeshImportFix& f = *ctx_.importFix;
    numberRow(T("Pivot X"), &f.pivot[0], 3, {-1e4f, 1e4f});
    numberRow(T("Pivot Y"), &f.pivot[1], 3, {-1e4f, 1e4f});
    numberRow(T("Pivot Z"), &f.pivot[2], 3, {-1e4f, 1e4f});
    numberRow(T("Rotate X (deg)"), &f.rot[0], 1, {-360.f, 360.f});
    numberRow(T("Rotate Y (deg)"), &f.rot[1], 1, {-360.f, 360.f});
    numberRow(T("Rotate Z (deg)"), &f.rot[2], 1, {-360.f, 360.f});
    // Espelho: marca = eixo invertido (valor -1). Grava direto no componente ao mudar.
    bool fx = f.flip[0] < 0.f, fy = f.flip[1] < 0.f, fz = f.flip[2] < 0.f;
    checkField(T("Flip X"), &fx);
    checkField(T("Flip Y (Y upside down)"), &fy);
    checkField(T("Flip Z"), &fz);
    f.flip[0] = fx ? -1.f : 1.f; f.flip[1] = fy ? -1.f : 1.f; f.flip[2] = fz ? -1.f : 1.f;
}

void InspectorPanel::partsRows() {
    for (const auto& [part, name] : ctx_.parts) {
        canvas_.addText(innerX_, y_ + 5.f, name.empty() ? T("Part") : name.c_str(), Metrics::kFont, headingColor_, width_ - innerX_ - Metrics::kPad);
        nextRow();
        PartOverride* ov = findOverride(part);
        check(T("Override material"), ov != nullptr, [this, part](bool on) { hooks_.setPartOverride(part, on); });
        if (ov) {
            swatch(T("Color"), ov->color);
            slider(T("Roughness"), &ov->roughness, {0.05f, 1.f});
            slider(T("Metallic"), &ov->metallic, {0.f, 1.f});
            partTextureRow(part, ov->texture);
        } else {
            canvas_.addText(innerX_, y_ + 5.f, T("File material"), Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
            nextRow();
        }
    }
}

PartOverride* InspectorPanel::findOverride(int part) const {
    if (!ctx_.overrides) return nullptr;
    for (PartOverride& it : ctx_.overrides->items) {
        if (it.part == part) return &it;
    }
    return nullptr;
}

void InspectorPanel::partTextureRow(int part, char* texture) {
    std::vector<std::string> options{T("(none)")};
    std::size_t selected = 0;
    if (hooks_.assets) for (const std::string& rel : hooks_.assets(editor::AssetKind::Image)) {
        if (rel == texture) selected = options.size();
        options.push_back(rel);
    }
    if (texture[0] && selected == 0) { options.push_back(texture); selected = options.size() - 1; }
    const std::vector<std::string> list = options;
    const float rowY = y_;
    dropZone(rect(ctrlX_, rowY, ctrlW_, Metrics::kRowH), "asset-image", [this, part, texture](const std::string& chosen) {
        std::snprintf(texture, 160, "%s", chosen.c_str());
        if (hooks_.setPartTexture) hooks_.setPartTexture(part, chosen);
    });
    drop(T("Texture"), std::move(options), selected, [this, part, texture, list](std::size_t i) {
        const std::string chosen = i == 0 || i >= list.size() ? std::string() : list[i];
        std::snprintf(texture, 160, "%s", chosen.c_str());
        if (hooks_.setPartTexture) hooks_.setPartTexture(part, chosen);
    });
}

void InspectorPanel::light() {
    LightComp& lc = *ctx_.light;
    if (!beginSection(im::Section::Light, T("Light source"))) return;
    drop(T("Type"), tr({"Directional", "Point", "Spot"}), static_cast<std::size_t>(std::clamp(static_cast<int>(lc.light.type), 0, 2)),
         [&lc](std::size_t i) { lc.light.type = static_cast<tool::LightType>(i); });
    swatch(T("Light color"), &lc.light.color.x, true, &lc.colorAlpha);   // seletor com alfa (so armazenado)
    slider(T("Intensity"), &lc.light.intensity, {0.f, 200.f});
    slider(T("Range"), &lc.light.range, {0.1f, 200.f});
    checkField(T("Sync rotation with Transform"), &lc.syncRot);
    textRow(T("Object name to follow"), lc.target, sizeof lc.target);
    if (lc.target[0] && !hooks_.hasNamed(lc.target)) {
        canvas_.addText(innerX_, y_, T("No object with this name: uses this object."), Metrics::kSmallFont, warnColor_, width_ - innerX_ - Metrics::kPad);
        nextRow();
    }
    if (!lc.syncRot) vecRow(T("Direction"), &lc.light.direction.x, 3);
    if (lc.light.type == tool::LightType::Spot) {
        degrees(T("Cone angle"), &lc.light.outerAngle, {1.f, 85.f});
        degrees(T("Cone soft edge starts at"), &lc.light.innerAngle, {0.f, 85.f});
    }
    if (lc.light.type != tool::LightType::Directional) checkField(T("Cast shadow"), &lc.light.castShadow);
    const bool sun = lc.light.type == tool::LightType::Directional;
    volumetricRows(lc.light.volMode, lc.light.vol, lc.light.volTint, sun ? "Beam distance (m)" : "Beam distance (m, 0 = light range)");
    if (!sun && !lc.light.castShadow && lc.light.volMode != tool::VolumetricMode::Off) note(T("Without Cast shadow the beam goes through walls."), warnColor_);
    endSection();
}

void InspectorPanel::note(const char* text, const SU::Vec4& color) {
    canvas_.addText(innerX_, y_, text, Metrics::kSmallFont, color, width_ - innerX_ - Metrics::kPad);
    nextRow();
}

void InspectorPanel::degrees(const char* text, float* rad, im::Range range) {
    constexpr float kDeg = 57.2957795f;
    float shown = *rad * kDeg;
    slider(text, &shown, range);
    for (std::size_t i = controls_.size() - 2; i < controls_.size(); ++i) controls_[i].setF = [rad](float v) { *rad = v / kDeg; };
}

void InspectorPanel::volumetricRows(tool::VolumetricMode& mode, tool::VolumetricParams& p, tool::Vec3& tint, const char* distanceLabel) {
    drop(T("Volumetric beam"), tr({"Off", "Use global settings", "Custom"}), static_cast<std::size_t>(mode),
         [&mode](std::size_t i) { mode = static_cast<tool::VolumetricMode>(i); });
    if (mode == tool::VolumetricMode::Custom) beamRows(p, tint, distanceLabel);
}

void InspectorPanel::beamRows(tool::VolumetricParams& p, tool::Vec3& tint, const char* distanceLabel) {
    slider(T("Beam intensity"), &p.intensity, {0.f, 10.f});
    slider(T(distanceLabel), &p.distance, {0.f, 250.f});
    slider(T("Air density"), &p.density, {0.001f, 0.25f});
    slider(T("Directionality"), &p.anisotropy, {-0.9f, 0.95f});
    swatch(T("Beam tint"), &tint.x);
}

void InspectorPanel::lightWindowSection() {
    LightWindowComp& lw = *ctx_.lightWindow;
    if (!beginSection(im::Section::LightWindow, T("Light Window (sun beam)"))) return;
    slider(T("Width (m)"), &lw.width, {0.01f, 20.f}, true, {0.01f, 100.f});
    slider(T("Height (m)"), &lw.height, {0.01f, 20.f}, true, {0.01f, 100.f});
    beamRows(lw.vol, lw.tint, "Beam length (m)");
    note(T("Place it in a window or gap. The beam follows the sun of the Global Light."), theme_.textDim);
    endSection();
}

void InspectorPanel::global() {
    GlobalLight& g = *ctx_.global;
    if (!beginSection(im::Section::GlobalLight, T("Global Light (sun)"))) return;
    swatch(T("Light color"), g.color);   // sem alfa: o render do sol so usa RGB
    slider(T("Intensity"), &g.intensity, {0.f, 20.f});
    slider(T("Direction (azimuth)"), &g.azimuth, {0.f, 360.f});
    slider(T("Height (elevation)"), &g.elevation, {-10.f, 90.f});
    swatch(T("Ambient light"), g.ambient);
    checkField(T("Sun casts shadows"), &g.castShadow);
    volumetricRows(g.volMode, g.vol, g.volTint, "Beam distance (m)");
    if (!g.castShadow && g.volMode != tool::VolumetricMode::Off) note(T("Without Cast shadow the beam goes through walls."), warnColor_);
    checkField(T("Dynamic (day/night cycle while playing)"), &g.dynamic);
    if (g.dynamic) {
        numberRow(T("Hours per day"), &g.dayHours, 1, {0.5f, 240.f});
        numberRow(T("Real seconds per hour"), &g.secondsPerHour, 1, {0.1f, 3600.f});
        // Pontos de cor do ciclo: cada um fixa a cor do sol em uma hora; entre eles a cor e interpolada (fade).
        for (std::size_t i = 0; i < g.skyKeys.size(); ++i) {
            SkyKey& k = g.skyKeys[i];
            swatch(T("Color"), k.color);
            // Hora do ponto de cor, editavel em HH:MM (digitado grava; a faixa vai de 00:00 ate o fim do dia).
            timeRow(T("in time"), &k.hour, g.dayHours);
            button(innerX_, T("Remove"), [&g, i] { g.skyKeys.erase(g.skyKeys.begin() + static_cast<std::ptrdiff_t>(i)); });
            nextRow();
        }
        button(innerX_, T("Add sun color"), [&g] { SkyKey k; k.hour = g.dayHours * 0.5f; std::copy(g.color, g.color + 4, k.color); g.skyKeys.push_back(k); });
        nextRow();
    }
    canvas_.addText(innerX_, y_, T("Only the first Global Light in the scene is used."), Metrics::kSmallFont, theme_.textDim, width_ - innerX_ - Metrics::kPad);
    nextRow();
    endSection();
}

void InspectorPanel::camera() {
    CameraComp& c = *ctx_.camera;
    if (!beginSection(im::Section::Camera, T("Camera"))) return;
    checkField(T("2D camera (orthographic)"), &c.ortho2D);
    if (c.ortho2D) numberRow(T("Visible height (world units)"), &c.orthoSize, 1, {0.5f, 500.f});
    else slider(T("Field of view"), &c.fovDeg, {10.f, 120.f});
    numberRow(T("Near"), &c.nearZ, 2, {0.01f, 10.f});
    numberRow(T("Far"), &c.farZ, 1, {1.f, 50000.f});
    check(T("Principal (active game camera)"), ctx_.principal, [this](bool on) { hooks_.setPrincipal(on); });
    if (!ctx_.principal) check(T("Split screen (another player)"), ctx_.splitCamera, [this](bool on) { hooks_.setSplitCamera(on); });
    if ((ctx_.principal || ctx_.splitCamera) && ctx_.principalCount >= 2) splitScreenRows();
    checkField(T("Sound ear (audio listener)"), &c.soundEar);
    if (c.soundEar) slider(T("Master volume"), &c.earVolume, {0.f, 2.f});
    cameraRenderLayers(c);
    postFx(c.post);
    endSection();
}

// Divisao da tela para o numero de cameras que a cena tem agora. Le e escreve os mesmos campos da janela Settings.
void InspectorPanel::splitScreenRows() {
    namespace gs = ::editor::settings_model;
    const std::size_t n = std::min<std::size_t>(ctx_.principalCount, 4);
    canvas_.addText(innerX_, y_, F("%zu players: split screen is on.", n), Metrics::kSmallFont, okColor_, width_ - innerX_ - Metrics::kPad);
    nextRow();
    std::vector<std::string> names;
    std::size_t selected = 0;
    if (n == 2) {
        names = tr({"Vertical split (side by side)", "Horizontal split (top / bottom)"});
        selected = ctx_.splitVertical ? 0 : 1;
    } else if (n == 3) {
        for (const char* s : gs::kSplitThreeNames) names.emplace_back(T(s));
        selected = static_cast<std::size_t>(ctx_.splitThree);
    } else {
        for (const char* s : gs::kSplitFourNames) names.emplace_back(T(s));
        selected = static_cast<std::size_t>(ctx_.splitFour);
    }
    drop(T("Split screen"), names, selected, [this, n](std::size_t i) { hooks_.setSplit(n, static_cast<int>(i)); });
}

void InspectorPanel::cameraRenderLayers(CameraComp& c) {
    if (!ctx_.renderLayers || ctx_.renderLayers->layers.empty()) return;
    const float top = y_;
    const float w = width_ - innerX_ - Metrics::kPad;
    tipAt(rect(innerX_, y_, w, Metrics::kRowH), T("RenderLayersGroups"));
    Control& h = add(Kind::Header, rect(innerX_, y_, w, Metrics::kRowH), nextKey());
    h.disabled = false;
    h.onClick = [this] { camLayersOpen_ = !camLayersOpen_; };
    canvas_.addSolid(innerX_, y_, w, Metrics::kRowH, headerColor_, Metrics::kZFill);
    canvas_.addText(innerX_ + 8.f, y_ + 5.f, T("RenderLayersGroups"), Metrics::kFont, headingColor_, w - 30.f);
    canvas_.addText(innerX_ + w - 12.f, y_ + 4.f, camLayersOpen_ ? "-" : "+", Metrics::kFont + 1.f, theme_.textDim, 12.f);
    y_ += Metrics::kRowH + Metrics::kGap;
    if (camLayersOpen_) {
        canvas_.addText(innerX_ + 6.f, y_ + 3.f, T("Layers rendered by this camera"), Metrics::kSmallFont, theme_.textDim, w - 12.f);
        y_ += Metrics::kRowH - 4.f;
        for (const auto& l : ctx_.renderLayers->layers) {
            if (l.id >= kMaxRenderLayers) continue;
            const std::uint64_t bit = 1ull << l.id;
            const bool on = (c.layerMask & bit) != 0;
            const std::string lbl = l.name + " (id " + std::to_string(l.id) + ")";
            check(lbl.c_str(), on, [&c, bit](bool v) {
                if (v) c.layerMask |= bit;
                else c.layerMask &= ~bit;
            });
        }
    }
    frames_.push_back(rect(innerX_ - 4.f, top, w + 8.f, y_ - top));
    y_ += Metrics::kGap;
}

void InspectorPanel::postFx(tool::PostFx& p) {
    const float top = y_;
    const float w = width_ - innerX_ - Metrics::kPad;
    tipAt(rect(innerX_, y_, w, Metrics::kRowH), T("Post-processing (this camera)"));   // dica do subgrupo
    Control& h = add(Kind::Header, rect(innerX_, y_, w, Metrics::kRowH), nextKey());
    h.section = im::Section::PostFx;
    h.disabled = false;
    h.onClick = [this] { expanders_.Toggle(im::Section::PostFx); };
    canvas_.addSolid(innerX_, y_, w, Metrics::kRowH, headerColor_, Metrics::kZFill);
    canvas_.addText(innerX_ + 8.f, y_ + 5.f, T("Post-processing (this camera)"), Metrics::kFont, headingColor_, w - 30.f);
    canvas_.addText(innerX_ + w - 12.f, y_ + 4.f, expanders_.IsOpen(im::Section::PostFx) ? "-" : "+", Metrics::kFont + 1.f, theme_.textDim, 12.f);
    y_ += Metrics::kRowH + Metrics::kGap;
    if (expanders_.IsOpen(im::Section::PostFx)) {
        checkField(T("Enable post-processing"), &p.enabled);
        if (p.enabled) {
            drop(T("Mode"), tr({"Add to the scene's global effect", "Replace the global effect"}), p.additive ? 0 : 1,
                 [&p](std::size_t i) { p.additive = i == 0; });
            slider(T("Exposure (EV)"), &p.exposure, {-3.f, 3.f});
            slider(T("Contrast"), &p.contrast, {0.5f, 1.8f});
            slider(T("Saturation"), &p.saturation, {0.f, 2.f});
            swatch(T("Tint color"), p.tint, true, &p.tint[3]);
            slider(T("Tint strength"), &p.tintStrength, {0.f, 1.f});
            slider(T("Vignette"), &p.vignette, {0.f, 1.f});
            if (p.vignette > 0.f) slider(T("Vignette size"), &p.vignetteSize, {0.2f, 1.4f});
            slider(T("Sharpen"), &p.sharpen, {0.f, 1.f});
            for (const editor::PostFxField& f : editor::kPostFxFields) slider(T(f.label), &f.at(p), {f.lo, f.hi});
            button(ctrlX_, T("Reset effect"), [&p] {
                const bool add = p.additive;
                p = tool::PostFx{};
                p.enabled = true;
                p.additive = add;
            });
            nextRow();
        }
    }
    frames_.push_back(rect(innerX_ - 4.f, top, w + 8.f, y_ - top));
}

void InspectorPanel::lightProbeSection() {
    LightProbeComp& lp = *ctx_.lightProbe;
    if (!beginSection(im::Section::LightProbe, T("Indirect Light Probe"))) return;
    // Forma da area da sonda: esfera (raio) ou caixa (meias-medidas em X, Y e Z).
    {
        std::size_t shapeIdx = lp.shape == 1 ? 1 : 0;
        drop(T("Shape"), tr({"Sphere", "Box"}), shapeIdx, [&lp](std::size_t i) { lp.shape = i == 1 ? 1 : 0; });
    }
    if (lp.shape == 0) slider(T("Radius"), &lp.radius, {1.f, 200.f});
    else {
        slider(T("Box half X (m)"), &lp.boxHalf[0], {0.5f, 200.f});
        slider(T("Box half Y (m)"), &lp.boxHalf[1], {0.5f, 200.f});
        slider(T("Box half Z (m)"), &lp.boxHalf[2], {0.5f, 200.f});
    }
    slider(T("Indirect intensity"), &lp.intensity, {0.f, 5.f});
    slider(T("Transition (m)"), &lp.transition, {0.f, 50.f});   // faixa em que a luz entra e sai gradualmente
    checkField(T("Occlusion (walls block the probe)"), &lp.occlusion);
    slider(T("Occlusion fade (s)"), &lp.occlusionFade, {0.f, 5.f});   // tempo para a luz sumir/voltar ao cruzar uma parede
    checkField(T("Bloom inside the radius"), &lp.bloom);
    slider(T("Exposure inside radius (EV)"), &lp.insideExposure, {-4.f, 4.f});   // EV so com a camera dentro do raio
    const int resOpts[4] = {32, 64, 128, 256};
    std::size_t resIdx = 1;
    for (std::size_t i = 0; i < 4; ++i) if (lp.resolution == resOpts[i]) resIdx = i;
    drop(T("Resolution"), {"32", "64", "128", "256"}, resIdx, [&lp](std::size_t i) {
        const int v[4] = {32, 64, 128, 256};
        if (i < 4) lp.resolution = v[i];
    });
    checkField(T("Auto bake"), &lp.autoBake);
    checkField(T("Realtime"), &lp.realtime);
    button(innerX_, T("Bake indirect light"), [this] { if (hooks_.bakeProbe) hooks_.bakeProbe(); }, Metrics::kButtonW + 24.f);
    nextRow();
    endSection();
}

// Animacao do Sprite: lista das que o arquivo tem. Sem arquivo ou sem animacao, campo de texto.
void InspectorPanel::spriteAnimRow(const SpriteRenderer& s, std::function<void(const std::string&)> set) {
    if (ctx_.spriteClips.empty()) { textRowVal(T("Animation clip"), s.animClip, std::move(set)); return; }
    std::vector<std::string> names{T("(none)")};
    names.insert(names.end(), ctx_.spriteClips.begin(), ctx_.spriteClips.end());
    std::size_t cur = 0;
    for (std::size_t i = 1; i < names.size() && !cur && s.animClip[0]; ++i) if (names[i] == s.animClip) cur = i;
    const bool missing = s.animClip[0] && !cur;
    if (missing) { cur = names.size(); names.push_back(s.animClip); }   // nome errado continua a vista
    std::vector<std::string> shown = names;
    if (missing) shown.back() += std::string(" ") + T("(missing)");
    drop(T("Animation clip"), std::move(shown), cur, [names = std::move(names), set = std::move(set)](std::size_t i) {
        set(i == 0 || i >= names.size() ? std::string() : names[i]);
    });
}

void InspectorPanel::spriteSection() {
    const SpriteRenderer& s = *ctx_.sprite;
    if (!beginSection(im::Section::SpriteRenderer, T("Sprite"))) return;
    const tool::Entity ent{ctx_.entityIndex, ctx_.entityGeneration};
    auto spritePtr = [this, ent]() -> SpriteRenderer* {
        if (!ctx_.sprite) return nullptr;
        if (ctx_.world) return ctx_.world->alive(ent) ? ctx_.world->get<SpriteRenderer>(ent) : nullptr;
        return ctx_.sprite;
    };
    auto sync = [this] { if (hooks_.syncSprite) hooks_.syncSprite(); };
    assetRowStr(T("Image"), editor::AssetKind::Image, s.texturePath(), [spritePtr, sync](const std::string& rel) {
        if (SpriteRenderer* sp = spritePtr()) {
            sp->setTexturePath(rel);
            sp->useUvRect = false;
            sync();
        }
    });
    assetRowStr(T("Sprite file"), editor::AssetKind::Sprite, s.spriteFile(), [this](const std::string& rel) { if (hooks_.setSpriteFile) hooks_.setSpriteFile(rel); });
    if (!s.hasSpriteFile() && s.textureId) {
        button(ctrlX_, T("Create sprite file"), [this] { if (hooks_.createSpriteFile) hooks_.createSpriteFile(); }, Metrics::kButtonW + 60.f);
        nextRow();
    }
    sliderVal(T("Red"), s.color[0], {0.f, 1.f}, [spritePtr, sync](float v) {
        if (SpriteRenderer* sp = spritePtr()) { sp->color[0] = v; sync(); }
    });
    sliderVal(T("Green"), s.color[1], {0.f, 1.f}, [spritePtr, sync](float v) {
        if (SpriteRenderer* sp = spritePtr()) { sp->color[1] = v; sync(); }
    });
    sliderVal(T("Blue"), s.color[2], {0.f, 1.f}, [spritePtr, sync](float v) {
        if (SpriteRenderer* sp = spritePtr()) { sp->color[2] = v; sync(); }
    });
    sliderVal(T("Alpha"), s.color[3], {0.f, 1.f}, [spritePtr, sync](float v) {
        if (SpriteRenderer* sp = spritePtr()) { sp->color[3] = v; sync(); }
    });
    check(T("Flip X"), s.flipX, [spritePtr, sync](bool on) {
        if (SpriteRenderer* sp = spritePtr()) { sp->flipX = on; sync(); }
    });
    check(T("Flip Y"), s.flipY, [spritePtr, sync](bool on) {
        if (SpriteRenderer* sp = spritePtr()) { sp->flipY = on; sync(); }
    });
    sliderVal(T("Pivot X"), s.pivot[0], {0.f, 1.f}, [spritePtr, sync](float v) {
        if (SpriteRenderer* sp = spritePtr()) { sp->pivot[0] = v; sync(); }
    });
    sliderVal(T("Pivot Y"), s.pivot[1], {0.f, 1.f}, [spritePtr, sync](float v) {
        if (SpriteRenderer* sp = spritePtr()) { sp->pivot[1] = v; sync(); }
    });
    sliderVal(T("Order"), static_cast<float>(s.order), {-100.f, 100.f}, [spritePtr, sync](float v) {
        if (SpriteRenderer* sp = spritePtr()) { sp->order = static_cast<int>(std::lround(v)); sync(); }
    });
    // Folha de sprites: colunas e linhas (1 a 64) e o frame da celula (0 a colunas x linhas - 1).
    sliderVal(T("Columns"), static_cast<float>(s.sliceCols), {1.f, 64.f}, [spritePtr, sync](float v) {
        if (SpriteRenderer* sp = spritePtr()) {
            sp->sliceCols = std::clamp(static_cast<int>(std::lround(v)), 1, 64);
            sp->sliceIndex = std::clamp(sp->sliceIndex, 0, sp->sliceCols * sp->sliceRows - 1);
            sync();
        }
    });
    sliderVal(T("Rows"), static_cast<float>(s.sliceRows), {1.f, 64.f}, [spritePtr, sync](float v) {
        if (SpriteRenderer* sp = spritePtr()) {
            sp->sliceRows = std::clamp(static_cast<int>(std::lround(v)), 1, 64);
            sp->sliceIndex = std::clamp(sp->sliceIndex, 0, sp->sliceCols * sp->sliceRows - 1);
            sync();
        }
    });
    sliderVal(T("Frame"), static_cast<float>(s.sliceIndex), {0.f, static_cast<float>(std::max(1, s.sliceCols * s.sliceRows - 1))},
              [spritePtr, sync](float v) {
                  if (SpriteRenderer* sp = spritePtr()) {
                      const int cols = std::clamp(sp->sliceCols, 1, 64);
                      const int rows = std::clamp(sp->sliceRows, 1, 64);
                      sp->sliceIndex = std::clamp(static_cast<int>(std::lround(v)), 0, cols * rows - 1);
                      sync();
                  }
              });
    spriteAnimRow(s, [spritePtr, sync](const std::string& v) {
        if (SpriteRenderer* sp = spritePtr()) {
            std::snprintf(sp->animClip, sizeof sp->animClip, "%s", v.c_str());
            sync();
        }
    });
    check(T("Play on start"), s.animPlayOnStart, [spritePtr, sync](bool on) {
        if (SpriteRenderer* sp = spritePtr()) { sp->animPlayOnStart = on; sync(); }
    });
    sliderVal(T("Animation speed"), s.animSpeed, {0.f, 4.f}, [spritePtr, sync](float v) {
        if (SpriteRenderer* sp = spritePtr()) { sp->animSpeed = v; sync(); }
    });
    check(T("Use frame pivot"), s.framePivot, [spritePtr](bool on) { if (SpriteRenderer* sp = spritePtr()) sp->framePivot = on; });
    check(T("Use frame collider"), s.frameCollider, [spritePtr](bool on) { if (SpriteRenderer* sp = spritePtr()) sp->frameCollider = on; });
    button(ctrlX_, T("Generate image"), [this] { if (hooks_.generateSpriteImage) hooks_.generateSpriteImage(); }, Metrics::kButtonW + 40.f);
    nextRow();
    endSection();
}

}  // namespace editor::inspector_panel
