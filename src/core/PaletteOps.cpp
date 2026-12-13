#include "core/PaletteOps.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <utility>

namespace Framenote {

namespace {

Color colorFromARGB(uint32_t argb) {
    return {static_cast<uint8_t>((argb >> 16) & 0xFF), static_cast<uint8_t>((argb >> 8) & 0xFF),
            static_cast<uint8_t>(argb & 0xFF), static_cast<uint8_t>((argb >> 24) & 0xFF)};
}

Color hexColor(uint32_t rgb) {
    return {static_cast<uint8_t>((rgb >> 16) & 0xFF), static_cast<uint8_t>((rgb >> 8) & 0xFF),
            static_cast<uint8_t>(rgb & 0xFF), 255};
}

std::vector<Color> withTransparent(std::initializer_list<uint32_t> rgbs) {
    std::vector<Color> colors;
    colors.reserve(rgbs.size() + 1);
    colors.push_back(Color::transparent());
    for (uint32_t rgb : rgbs) colors.push_back(hexColor(rgb));
    return colors;
}

float hueOf(const Color& c, float& outSat, float& outVal) {
    const float r = c.r / 255.0f, g = c.g / 255.0f, b = c.b / 255.0f;
    const float mx = std::max({r, g, b}), mn = std::min({r, g, b});
    const float d = mx - mn;
    outVal = mx;
    outSat = mx <= 0.0f ? 0.0f : d / mx;
    if (d <= 0.0f) return 0.0f;
    float h;
    if (mx == r)      h = std::fmod((g - b) / d, 6.0f);
    else if (mx == g) h = (b - r) / d + 2.0f;
    else              h = (r - g) / d + 4.0f;
    h *= 60.0f;
    if (h < 0.0f) h += 360.0f;
    return h;
}

float lightnessOf(const Color& c) {
    return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b;
}

template <typename Less>
std::vector<Color> sortOpaque(std::vector<Color> colors, Less less) {
    std::vector<Color> transparent, opaque;
    for (const auto& c : colors) (c.a == 0 ? transparent : opaque).push_back(c);
    std::stable_sort(opaque.begin(), opaque.end(), less);
    transparent.insert(transparent.end(), opaque.begin(), opaque.end());
    return transparent;
}

} // namespace

const std::vector<PalettePreset>& palettePresets() {
    static const std::vector<PalettePreset> presets = [] {
        std::vector<PalettePreset> list;

        {
            Palette p;
            p.loadDefault();
            std::vector<Color> colors;
            for (int i = 0; i < p.size(); ++i) colors.push_back(p.color(i));
            list.push_back({"Framenote Default", colors});
        }
        list.push_back({"PICO-8", withTransparent({
            0x000000, 0x1D2B53, 0x7E2553, 0x008751, 0xAB5236, 0x5F574F, 0xC2C3C7, 0xFFF1E8,
            0xFF004D, 0xFFA300, 0xFFEC27, 0x00E436, 0x29ADFF, 0x83769C, 0xFF77A8, 0xFFCCAA})});
        list.push_back({"Sweetie 16", withTransparent({
            0x1A1C2C, 0x5D275D, 0xB13E53, 0xEF7D57, 0xFFCD75, 0xA7F070, 0x38B764, 0x257179,
            0x29366F, 0x3B5DC9, 0x41A6F6, 0x73EFF7, 0xF4F4F4, 0x94B0C2, 0x566C86, 0x333C57})});
        list.push_back({"Endesga 32", withTransparent({
            0xBE4A2F, 0xD77643, 0xEAD4AA, 0xE4A672, 0xB86F50, 0x733E39, 0x3E2731, 0xA22633,
            0xE43B44, 0xF77622, 0xFEAE34, 0xFEE761, 0x63C74D, 0x3E8948, 0x265C42, 0x193C3E,
            0x124E89, 0x0099DB, 0x2CE8F5, 0xFFFFFF, 0xC0CBDC, 0x8B9BB4, 0x5A6988, 0x3A4466,
            0x262B44, 0x181425, 0xFF0044, 0x68386C, 0xB55088, 0xF6757A, 0xE8B796, 0xC28569})});
        list.push_back({"Game Boy", withTransparent({0x0F380F, 0x306230, 0x8BAC0F, 0x9BBC0F})});
        list.push_back({"1-bit", withTransparent({0x000000, 0xFFFFFF})});
        list.push_back({"Grayscale 8", withTransparent({
            0x000000, 0x242424, 0x494949, 0x6D6D6D, 0x929292, 0xB6B6B6, 0xDBDBDB, 0xFFFFFF})});
        return list;
    }();
    return presets;
}

namespace PaletteOps {

std::vector<Color> extractColors(const Document& doc, int maxColors) {
    std::unordered_map<uint32_t, long long> counts;
    std::vector<uint32_t> order;
    const int w = doc.canvasSize().width, h = doc.canvasSize().height;
    for (int f = 0; f < doc.frameCount(); ++f) {
        for (int l = 0; l < doc.layerCount(); ++l) {
            const Frame& cel = doc.cel(f, l);
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    const uint32_t argb = cel.getPixel(x, y);
                    if ((argb >> 24) == 0) continue;
                    auto it = counts.find(argb);
                    if (it == counts.end()) { counts.emplace(argb, 1); order.push_back(argb); }
                    else ++it->second;
                }
            }
        }
    }
    std::stable_sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return counts[a] > counts[b]; });
    std::vector<Color> colors;
    for (uint32_t argb : order) {
        if (static_cast<int>(colors.size()) >= std::max(1, maxColors)) break;
        colors.push_back(colorFromARGB(argb));
    }
    return colors;
}

std::vector<Color> sortedByHue(std::vector<Color> colors) {
    return sortOpaque(std::move(colors), [](const Color& a, const Color& b) {
        float sa, va, sb, vb;
        const float ha = hueOf(a, sa, va), hb = hueOf(b, sb, vb);
        const bool grayA = sa < 0.08f, grayB = sb < 0.08f;
        if (grayA != grayB) return grayA; // grays first, by lightness
        if (grayA) return lightnessOf(a) < lightnessOf(b);
        if (std::fabs(ha - hb) > 0.5f) return ha < hb;
        return lightnessOf(a) < lightnessOf(b);
    });
}

std::vector<Color> sortedByLightness(std::vector<Color> colors) {
    return sortOpaque(std::move(colors), [](const Color& a, const Color& b) {
        return lightnessOf(a) < lightnessOf(b);
    });
}

std::vector<Color> withoutDuplicates(const std::vector<Color>& colors) {
    std::vector<Color> result;
    for (const auto& c : colors) {
        const bool seen = std::any_of(result.begin(), result.end(), [&](const Color& r) {
            return r.r == c.r && r.g == c.g && r.b == c.b && r.a == c.a;
        });
        if (!seen) result.push_back(c);
    }
    return result;
}

std::vector<bool> usedFlags(const Document& doc, const std::vector<Color>& colors) {
    std::unordered_map<uint32_t, size_t> lookup;
    for (size_t i = 0; i < colors.size(); ++i) lookup.emplace(colors[i].toRGBA(), i);
    std::vector<bool> used(colors.size(), false);
    size_t remaining = lookup.size();
    const int w = doc.canvasSize().width, h = doc.canvasSize().height;
    for (int f = 0; f < doc.frameCount() && remaining > 0; ++f) {
        for (int l = 0; l < doc.layerCount() && remaining > 0; ++l) {
            const Frame& cel = doc.cel(f, l);
            for (int y = 0; y < h && remaining > 0; ++y) {
                for (int x = 0; x < w; ++x) {
                    auto it = lookup.find(cel.getPixel(x, y));
                    if (it == lookup.end()) continue;
                    for (size_t i = 0; i < colors.size(); ++i)
                        if (!used[i] && colors[i].toRGBA() == it->first) used[i] = true;
                    lookup.erase(it);
                    if (--remaining == 0) break;
                }
            }
        }
    }
    return used;
}

int replaceColor(Document& doc, uint32_t from, uint32_t to) {
    if (from == to) return 0;
    int changed = 0;
    const int w = doc.canvasSize().width, h = doc.canvasSize().height;
    for (int f = 0; f < doc.frameCount(); ++f) {
        for (int l = 0; l < doc.layerCount(); ++l) {
            Frame& cel = doc.cel(f, l);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    if (cel.getPixel(x, y) == from) { cel.setPixel(x, y, to); ++changed; }
        }
    }
    if (changed > 0) doc.markDirty();
    return changed;
}

} // namespace PaletteOps
} // namespace Framenote
