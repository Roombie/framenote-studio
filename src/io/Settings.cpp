#include "io/Settings.h"
#include "io/AtomicFile.h"
#include "platform/PlatformServices.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

using json = nlohmann::json;

namespace Framenote {

void AppSettings::clamp() {
    if (theme != "dark" && theme != "light") theme = "dark";
    uiScale = std::clamp(uiScale, 0.5f, 3.0f);
    timelineThumbSize = std::clamp(timelineThumbSize, 32, 96);
    autosaveSeconds = std::clamp(autosaveSeconds, 5, 600);
    defaultCanvasW = std::clamp(defaultCanvasW, 1, 4096);
    defaultCanvasH = std::clamp(defaultCanvasH, 1, 4096);
    defaultFps = std::clamp(defaultFps, 1, 60);
    if (activeLayout.empty()) activeLayout = "Default";
}

Settings& Settings::instance() {
    static Settings settings;
    return settings;
}

std::string Settings::preferencesDir() {
    if (auto* platform = PlatformServices::current()) {
        const std::string path = platform->storage().nativePath(".");
        if (!path.empty()) return path;
    }
    return ".";
}

std::string Settings::settingsPath() const {
    return (std::filesystem::path(preferencesDir()) / "settings.json").string();
}

std::string Settings::imguiIniPath() const {
    return (std::filesystem::path(preferencesDir()) / "imgui.ini").string();
}

std::string Settings::serialize() const {
    const AppSettings& v = m_values;
    json j;
    j["version"] = 1;
    j["theme"] = v.theme;
    j["uiScale"] = v.uiScale;
    j["timelineThumbSize"] = v.timelineThumbSize;
    j["autosaveSeconds"] = v.autosaveSeconds;
    j["defaultCanvasW"] = v.defaultCanvasW;
    j["defaultCanvasH"] = v.defaultCanvasH;
    j["defaultFps"] = v.defaultFps;
    j["remapPixelsOnPaletteEdit"] = v.remapPixelsOnPaletteEdit;
    j["panels"] = {
        {"tools", v.showTools}, {"palette", v.showPalette}, {"layers", v.showLayers},
        {"preview", v.showPreview}, {"timeline", v.showTimeline}
    };
    j["activeLayout"] = v.activeLayout;
    j["customLayouts"] = json::object();
    for (const auto& [name, ini] : v.customLayouts) j["customLayouts"][name] = ini;
    return j.dump(2);
}

bool Settings::parse(const std::string& text, std::string& outError) {
    outError.clear();
    json j;
    try {
        j = json::parse(text);
    }
    catch (const json::exception& e) {
        outError = std::string("Invalid settings JSON: ") + e.what();
        return false;
    }
    if (!j.is_object()) { outError = "Settings root must be an object"; return false; }

    AppSettings v; // defaults for anything missing
    try {
        v.theme = j.value("theme", v.theme);
        v.uiScale = j.value("uiScale", v.uiScale);
        v.timelineThumbSize = j.value("timelineThumbSize", v.timelineThumbSize);
        v.autosaveSeconds = j.value("autosaveSeconds", v.autosaveSeconds);
        v.defaultCanvasW = j.value("defaultCanvasW", v.defaultCanvasW);
        v.defaultCanvasH = j.value("defaultCanvasH", v.defaultCanvasH);
        v.defaultFps = j.value("defaultFps", v.defaultFps);
        v.remapPixelsOnPaletteEdit = j.value("remapPixelsOnPaletteEdit", v.remapPixelsOnPaletteEdit);
        if (j.contains("panels") && j["panels"].is_object()) {
            const json& p = j["panels"];
            v.showTools = p.value("tools", v.showTools);
            v.showPalette = p.value("palette", v.showPalette);
            v.showLayers = p.value("layers", v.showLayers);
            v.showPreview = p.value("preview", v.showPreview);
            v.showTimeline = p.value("timeline", v.showTimeline);
        }
        v.activeLayout = j.value("activeLayout", v.activeLayout);
        if (j.contains("customLayouts") && j["customLayouts"].is_object()) {
            for (auto it = j["customLayouts"].begin(); it != j["customLayouts"].end(); ++it)
                if (it.value().is_string() && !it.key().empty())
                    v.customLayouts[it.key()] = it.value().get<std::string>();
        }
    }
    catch (const json::exception& e) {
        outError = std::string("Invalid settings value: ") + e.what();
        return false;
    }
    v.clamp();
    m_values = std::move(v);
    return true;
}

bool Settings::loadFrom(const std::string& path, std::string& outError) {
    std::ifstream file(std::filesystem::u8path(path), std::ios::binary);
    if (!file.is_open()) { outError = "Cannot open settings file: " + path; return false; }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return parse(buffer.str(), outError);
}

bool Settings::saveTo(const std::string& path, std::string& outError) const {
    return writeAtomicText(path, serialize(), outError);
}

void Settings::load() {
    auto* platform = PlatformServices::current();
    if (!platform || !platform->storage().contains("settings.json")) return;
    platform->storage().get("settings.json", [this](bool ok, PlatformBytes data, std::string) {
        if (!ok) return;
        std::string error;
        parse(std::string(reinterpret_cast<const char*>(data.data()), data.size()), error);
    });
}

void Settings::save() const {
    auto* platform = PlatformServices::current();
    if (!platform) return;
    const std::string text = serialize();
    platform->storage().put("settings.json", PlatformBytes(text.begin(), text.end()),
                              [](bool, std::string) {});
}

} // namespace Framenote
