#pragma once

#include "core/Document.h"
#include "core/Palette.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Framenote {

// Built-in palettes. Index 0 of every preset is transparent so the default
// secondary color keeps working.
struct PalettePreset {
    std::string name;
    std::vector<Color> colors;
};
const std::vector<PalettePreset>& palettePresets();

namespace PaletteOps {

// Unique opaque colors used by any cel, most frequent first, capped at maxColors.
std::vector<Color> extractColors(const Document& doc, int maxColors = 256);

// Sort helpers keep fully transparent entries at the front, in their order.
std::vector<Color> sortedByHue(std::vector<Color> colors);
std::vector<Color> sortedByLightness(std::vector<Color> colors);

// Removes later duplicates (exact RGBA match), keeping the first occurrence.
std::vector<Color> withoutDuplicates(const std::vector<Color>& colors);

// For each palette entry, true when some cel pixel has exactly that color.
std::vector<bool> usedFlags(const Document& doc, const std::vector<Color>& colors);

// Replaces every pixel equal to `from` with `to` in every cel. Returns the
// number of pixels changed. Colors are ARGB values (see Color::toRGBA).
int replaceColor(Document& doc, uint32_t from, uint32_t to);

} // namespace PaletteOps
} // namespace Framenote
