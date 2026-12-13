#pragma once

namespace Framenote {

enum class ThemeMode {
    Dark,
    Light
};

class Theme {
public:
    static void applyDark();
    static void applyLight();
    static void apply(ThemeMode mode);
    static ThemeMode current() { return s_current; }
    static void toggle();

    // Display DPI scale times the user's UI scale preference. Re-applies the
    // current theme so paddings and fonts are scaled from their base values.
    static void setScale(float displayScale, float userScale);
    static float scale() { return s_displayScale * s_userScale; }
    static float userScale() { return s_userScale; }

private:
    static void applyScale();

    static ThemeMode s_current;
    static float     s_displayScale;
    static float     s_userScale;
};

} // namespace Framenote
