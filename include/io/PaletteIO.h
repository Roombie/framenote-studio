#pragma once

#include "core/Palette.h"

#include <string>
#include <vector>

namespace Framenote {
namespace PaletteIO {

enum class Format {
    Auto,        // detect from content (load) or extension (save)
    Framenote,   // FRAMENOTE_PAL text, RGBA per line   (.pal)
    GimpGpl,     // GIMP Palette                        (.gpl)
    JascPal,     // JASC-PAL 0100                       (.pal)
    PaintNetTxt, // AARRGGBB hex per line               (.txt)
    Hex          // RRGGBB hex per line (Lospec style)  (.hex)
};

const char* formatName(Format format);
const char* defaultExtension(Format format);
Format formatFromExtension(const std::string& path);

// Loads a palette file, auto-detecting the format from its content and
// falling back to the extension. Keeps colors in file order.
bool load(const std::string& path, std::vector<Color>& outColors,
          std::string& outError, Format* outFormat = nullptr);

// Writes the palette. Format::Auto picks a format from the extension
// (unknown extensions use the Framenote format).
bool save(const std::string& path, const std::vector<Color>& colors,
          Format format, std::string& outError,
          const std::string& paletteName = "Framenote Palette");

// In-memory parsing/serialization, used by load/save and the tests.
bool parse(const std::string& text, std::vector<Color>& outColors,
           std::string& outError, Format* outFormat = nullptr);
std::string serialize(const std::vector<Color>& colors, Format format,
                      const std::string& paletteName = "Framenote Palette");

} // namespace PaletteIO
} // namespace Framenote
