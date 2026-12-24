#pragma once

// Arquivo dos objetos presos da Hierarchy: <projeto>/hierarchy_pins.json, separado da cena (e gosto de quem edita, nao
// dado do jogo). So e gravado quando o usuario prende ou solta algo; abrir um projeto nunca o cria.
// Formato: { "version": 1, "scenes": { "Main": [ ["0:Rua", "1:Poste"] ] } } (caminho: ver hierarchy_pins.hpp).

#include "hierarchy_pins.hpp"
#include "project.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace editor::hierarchy_pins {

namespace hm = editor::hierarchy_model;

inline std::filesystem::path file(const std::filesystem::path& projectDir) { return projectDir / "hierarchy_pins.json"; }

// Presos da cena. Sem arquivo, ou com um que nao se le: nenhum.
inline std::vector<hm::PinPath> load(const std::filesystem::path& projectDir, const std::string& scene) {
    std::vector<hm::PinPath> out;
    std::string text;
    if (projectDir.empty() || !readTextFile(file(projectDir), text)) return out;
    const auto j = tool::Json::parse(text);
    if (!j) return out;
    for (const tool::Json& p : (*j)["scenes"][scene].items()) {
        hm::PinPath path;
        for (const tool::Json& part : p.items()) path.push_back(part.asString());
        if (!path.empty()) out.push_back(std::move(path));
    }
    return out;
}

// Troca os presos desta cena e mantem os das outras. Arquivo que nao se le nao e sobrescrito: false.
inline bool save(const std::filesystem::path& projectDir, const std::string& scene, const std::vector<hm::PinPath>& pins) {
    if (projectDir.empty()) return false;
    tool::Json root = tool::Json::object();
    std::error_code ec;
    if (std::filesystem::exists(file(projectDir), ec)) {
        std::string text;
        if (!readTextFile(file(projectDir), text)) return false;
        std::optional<tool::Json> old = tool::Json::parse(text);
        if (!old || !old->isObject()) return false;
        root = std::move(*old);
    }
    tool::Json scenes = root["scenes"];
    tool::Json list = tool::Json::array();
    for (const hm::PinPath& path : pins) {
        tool::Json p = tool::Json::array();
        for (const std::string& part : path) p.push(part);
        list.push(std::move(p));
    }
    if (pins.empty()) scenes.erase(scene);
    else scenes.set(scene, std::move(list));
    root.set("version", 1);
    root.set("scenes", std::move(scenes));
    return writeTextFile(file(projectDir), root.dump());
}

}  // namespace editor::hierarchy_pins
