#pragma once

#include <map>
#include <string>

namespace Framenote {

// Application preferences persisted as settings.json in the SDL preferences
// directory. Window/dock positions live next to it in imgui.ini.
struct AppSettings {
    std::string theme = "dark";          // "dark" or "light"
    float uiScale = 1.0f;                // user scale multiplied with the display scale
    int   timelineThumbSize = 48;        // 32..96 px
    int   autosaveSeconds = 30;          // 5..600
    int   defaultCanvasW = 128;
    int   defaultCanvasH = 128;
    int   defaultFps = 8;
    bool  remapPixelsOnPaletteEdit = false;

    bool showTools = true;
    bool showPalette = true;
    bool showLayers = true;
    bool showPreview = true;
    bool showTimeline = true;

    std::string activeLayout = "Default";
    std::map<std::string, std::string> customLayouts; // name -> Dear ImGui ini text

    void clamp();
};

class Settings {
public:
    static Settings& instance();

    AppSettings&       values()       { return m_values; }
    const AppSettings& values() const { return m_values; }

    void load();        // settings.json in the preferences directory (missing file = defaults)
    void save() const;

    bool loadFrom(const std::string& path, std::string& outError);
    bool saveTo(const std::string& path, std::string& outError) const;

    std::string serialize() const;
    bool parse(const std::string& json, std::string& outError);

    static std::string preferencesDir(); // created on demand
    std::string settingsPath() const;
    std::string imguiIniPath() const;

private:
    AppSettings m_values;
};

} // namespace Framenote
