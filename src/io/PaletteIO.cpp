#include "io/PaletteIO.h"
#include "io/AtomicFile.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace Framenote {
namespace PaletteIO {

namespace {

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool isHexDigits(const std::string& s) {
    if (s.empty()) return false;
    for (unsigned char c : s) if (!std::isxdigit(c)) return false;
    return true;
}

std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> lines;
    std::string line;
    std::istringstream in(text);
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    return lines;
}

bool parseFramenote(const std::vector<std::string>& lines, std::vector<Color>& out, std::string& err) {
    for (size_t i = 1; i < lines.size(); ++i) {
        const std::string line = trim(lines[i]);
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        int r, g, b, a;
        if (!(ss >> r >> g >> b >> a)) { err = "Invalid FRAMENOTE_PAL line " + std::to_string(i + 1); return false; }
        out.push_back({static_cast<uint8_t>(std::clamp(r, 0, 255)), static_cast<uint8_t>(std::clamp(g, 0, 255)),
                       static_cast<uint8_t>(std::clamp(b, 0, 255)), static_cast<uint8_t>(std::clamp(a, 0, 255))});
    }
    return true;
}

bool parseGpl(const std::vector<std::string>& lines, std::vector<Color>& out, std::string& err) {
    for (size_t i = 1; i < lines.size(); ++i) {
        const std::string line = trim(lines[i]);
        if (line.empty() || line[0] == '#') continue;
        const std::string lowered = lower(line);
        if (lowered.rfind("name:", 0) == 0 || lowered.rfind("columns:", 0) == 0) continue;
        std::istringstream ss(line);
        int r, g, b;
        if (!(ss >> r >> g >> b)) { err = "Invalid GIMP palette line " + std::to_string(i + 1); return false; }
        out.push_back({static_cast<uint8_t>(std::clamp(r, 0, 255)), static_cast<uint8_t>(std::clamp(g, 0, 255)),
                       static_cast<uint8_t>(std::clamp(b, 0, 255)), 255});
    }
    return true;
}

bool parseJasc(const std::vector<std::string>& lines, std::vector<Color>& out, std::string& err) {
    if (lines.size() < 3) { err = "JASC palette is truncated"; return false; }
    for (size_t i = 3; i < lines.size(); ++i) {
        const std::string line = trim(lines[i]);
        if (line.empty()) continue;
        std::istringstream ss(line);
        int r, g, b;
        if (!(ss >> r >> g >> b)) { err = "Invalid JASC palette line " + std::to_string(i + 1); return false; }
        out.push_back({static_cast<uint8_t>(std::clamp(r, 0, 255)), static_cast<uint8_t>(std::clamp(g, 0, 255)),
                       static_cast<uint8_t>(std::clamp(b, 0, 255)), 255});
    }
    return true;
}

// RRGGBB (hex) or AARRGGBB (Paint.NET) per line.
bool parseHexLines(const std::vector<std::string>& lines, std::vector<Color>& out, std::string& err, Format& detected) {
    bool anyEight = false;
    for (size_t i = 0; i < lines.size(); ++i) {
        std::string line = trim(lines[i]);
        if (line.empty() || line[0] == ';' || line[0] == '#' && line.size() != 7 && line.size() != 9) continue;
        if (line[0] == '#') line = line.substr(1);
        if (!isHexDigits(line) || (line.size() != 6 && line.size() != 8)) {
            err = "Line " + std::to_string(i + 1) + " is not a hex color";
            return false;
        }
        unsigned long value = std::stoul(line, nullptr, 16);
        Color c;
        if (line.size() == 8) {
            anyEight = true;
            c.a = static_cast<uint8_t>((value >> 24) & 0xFF);
            c.r = static_cast<uint8_t>((value >> 16) & 0xFF);
            c.g = static_cast<uint8_t>((value >> 8) & 0xFF);
            c.b = static_cast<uint8_t>(value & 0xFF);
        }
        else {
            c.a = 255;
            c.r = static_cast<uint8_t>((value >> 16) & 0xFF);
            c.g = static_cast<uint8_t>((value >> 8) & 0xFF);
            c.b = static_cast<uint8_t>(value & 0xFF);
        }
        out.push_back(c);
    }
    detected = anyEight ? Format::PaintNetTxt : Format::Hex;
    return true;
}

} // namespace

const char* formatName(Format format) {
    switch (format) {
    case Format::Framenote:   return "Framenote palette";
    case Format::GimpGpl:     return "GIMP palette";
    case Format::JascPal:     return "JASC palette";
    case Format::PaintNetTxt: return "Paint.NET palette";
    case Format::Hex:         return "Hex list";
    case Format::Auto:
    default:                  return "Auto";
    }
}

const char* defaultExtension(Format format) {
    switch (format) {
    case Format::GimpGpl:     return "gpl";
    case Format::PaintNetTxt: return "txt";
    case Format::Hex:         return "hex";
    case Format::JascPal:
    case Format::Framenote:
    case Format::Auto:
    default:                  return "pal";
    }
}

Format formatFromExtension(const std::string& path) {
    std::string ext;
    try { ext = lower(std::filesystem::u8path(path).extension().u8string()); }
    catch (...) { ext.clear(); }
    if (ext == ".gpl") return Format::GimpGpl;
    if (ext == ".txt") return Format::PaintNetTxt;
    if (ext == ".hex") return Format::Hex;
    return Format::Framenote;
}

bool parse(const std::string& text, std::vector<Color>& outColors, std::string& outError, Format* outFormat) {
    outColors.clear();
    outError.clear();
    const auto lines = splitLines(text);
    if (lines.empty()) { outError = "Palette file is empty"; return false; }

    Format detected = Format::Hex;
    const std::string head = trim(lines[0]);
    bool ok = false;
    if (head == "FRAMENOTE_PAL")              { detected = Format::Framenote; ok = parseFramenote(lines, outColors, outError); }
    else if (head.rfind("GIMP Palette", 0) == 0) { detected = Format::GimpGpl;   ok = parseGpl(lines, outColors, outError); }
    else if (head == "JASC-PAL")              { detected = Format::JascPal;   ok = parseJasc(lines, outColors, outError); }
    else                                       { ok = parseHexLines(lines, outColors, outError, detected); }

    if (!ok) return false;
    if (outColors.empty()) { outError = "Palette file contains no colors"; return false; }
    if (outFormat) *outFormat = detected;
    return true;
}

std::string serialize(const std::vector<Color>& colors, Format format, const std::string& paletteName) {
    std::ostringstream out;
    char buf[32];
    switch (format) {
    case Format::GimpGpl:
        out << "GIMP Palette\nName: " << paletteName << "\nColumns: 8\n#\n";
        for (const auto& c : colors) {
            std::snprintf(buf, sizeof(buf), "%3d %3d %3d", c.r, c.g, c.b);
            out << buf << "\tUntitled\n";
        }
        break;
    case Format::JascPal:
        out << "JASC-PAL\n0100\n" << colors.size() << "\n";
        for (const auto& c : colors) out << static_cast<int>(c.r) << ' ' << static_cast<int>(c.g) << ' ' << static_cast<int>(c.b) << '\n';
        break;
    case Format::PaintNetTxt:
        out << "; " << paletteName << "\n";
        for (const auto& c : colors) {
            std::snprintf(buf, sizeof(buf), "%02X%02X%02X%02X", c.a, c.r, c.g, c.b);
            out << buf << '\n';
        }
        break;
    case Format::Hex:
        for (const auto& c : colors) {
            std::snprintf(buf, sizeof(buf), "%02x%02x%02x", c.r, c.g, c.b);
            out << buf << '\n';
        }
        break;
    case Format::Framenote:
    case Format::Auto:
    default:
        out << "FRAMENOTE_PAL\n";
        for (const auto& c : colors)
            out << static_cast<int>(c.r) << ' ' << static_cast<int>(c.g) << ' '
                << static_cast<int>(c.b) << ' ' << static_cast<int>(c.a) << '\n';
        break;
    }
    return out.str();
}

bool load(const std::string& path, std::vector<Color>& outColors, std::string& outError, Format* outFormat) {
    std::ifstream file(std::filesystem::u8path(path), std::ios::binary);
    if (!file.is_open()) { outError = "Cannot open palette file: " + path; return false; }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return parse(buffer.str(), outColors, outError, outFormat);
}

bool save(const std::string& path, const std::vector<Color>& colors, Format format,
          std::string& outError, const std::string& paletteName) {
    if (colors.empty()) { outError = "Palette is empty"; return false; }
    if (format == Format::Auto) format = formatFromExtension(path);
    return writeAtomicText(path, serialize(colors, format, paletteName), outError);
}

} // namespace PaletteIO
} // namespace Framenote
