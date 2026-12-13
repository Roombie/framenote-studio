#include "io/FileManager.h"
#include "io/AtomicFile.h"
#include "io/ProjectLimits.h"
#include "core/Frame.h"
#include "core/Layer.h"
#include "core/Version.h"

#include <cstring>
#include <limits>
#include <filesystem>
#include <cctype>

#include <nlohmann/json.hpp>

#if defined(_WIN32)
#define STBI_WINDOWS_UTF8
#define STBIW_WINDOWS_UTF8
#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using json = nlohmann::json;

namespace Framenote {

// ── PNG encode/decode helpers ─────────────────────────────────────────────────
//
// Internal Frame memory uses SDL_PIXELFORMAT_ARGB8888 on little-endian machines,
// which is byte-ordered as BGRA. PNG/stb expects RGBA. These helpers always
// crop to the visible canvas size and convert channel order explicitly.

static std::vector<uint8_t> frameToVisibleRGBA(const Frame& frame) {
    const int w = frame.width();
    const int h = frame.height();

    const int bufW = frame.bufferWidth();
    const int bufH = frame.bufferHeight();

    std::vector<uint8_t> rgba(static_cast<size_t>(w * h * 4), 0);
    const auto& src = frame.pixels();

    const int copyW = std::min(w, bufW);
    const int copyH = std::min(h, bufH);

    for (int y = 0; y < copyH; ++y) {
        for (int x = 0; x < copyW; ++x) {
            size_t srcIdx = static_cast<size_t>((y * bufW + x) * 4);
            size_t dstIdx = static_cast<size_t>((y * w    + x) * 4);

            // Internal BGRA -> external RGBA
            rgba[dstIdx + 0] = src[srcIdx + 2]; // R
            rgba[dstIdx + 1] = src[srcIdx + 1]; // G
            rgba[dstIdx + 2] = src[srcIdx + 0]; // B
            rgba[dstIdx + 3] = src[srcIdx + 3]; // A
        }
    }

    return rgba;
}

static std::vector<uint8_t> rgbaToInternalBGRA(const uint8_t* rgba,
                                               int w,
                                               int h) {
    std::vector<uint8_t> bgra(static_cast<size_t>(w * h * 4), 0);

    for (int i = 0; i < w * h; ++i) {
        bgra[i * 4 + 0] = rgba[i * 4 + 2]; // B
        bgra[i * 4 + 1] = rgba[i * 4 + 1]; // G
        bgra[i * 4 + 2] = rgba[i * 4 + 0]; // R
        bgra[i * 4 + 3] = rgba[i * 4 + 3]; // A
    }

    return bgra;
}

static std::vector<uint8_t> encodePNG(const Frame& frame) {
    std::vector<uint8_t> out;

    auto writeFunc = [](void* ctx, void* data, int size) {
        auto* buf = static_cast<std::vector<uint8_t>*>(ctx);
        auto* bytes = static_cast<uint8_t*>(data);

        buf->insert(buf->end(), bytes, bytes + size);
    };

    auto rgba = frameToVisibleRGBA(frame);

    stbi_write_png_to_func(
        writeFunc,
        &out,
        frame.width(),
        frame.height(),
        4,
        rgba.data(),
        frame.width() * 4
    );

    return out;
}

static bool decodePNG(const std::vector<uint8_t>& pngData, Frame& outFrame,
                      int maximumWidth = 8192, int maximumHeight = 8192) {
    int w = 0;
    int h = 0;
    int channels = 0;

    if (pngData.size() > static_cast<size_t>(std::numeric_limits<int>::max()) ||
        !stbi_info_from_memory(pngData.data(), static_cast<int>(pngData.size()), &w, &h, &channels) ||
        w <= 0 || h <= 0 || w > maximumWidth || h > maximumHeight)
        return false;

    uint8_t* data = stbi_load_from_memory(
        pngData.data(),
        static_cast<int>(pngData.size()),
        &w,
        &h,
        &channels,
        4
    );

    (void)channels;

    if (!data)
        return false;

    auto bgra = rgbaToInternalBGRA(data, w, h);

    stbi_image_free(data);

    outFrame.restoreBuffer(std::move(bgra), w, h);
    outFrame.setVisibleSize(w, h);

    return true;
}

// ── Base64 encode/decode ─────────────────────────────────────────────────────

static const char B64_CHARS[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static std::string base64Encode(const std::vector<uint8_t>& in) {
    std::string out;

    uint32_t val = 0;
    int valb = -6;

    for (uint8_t c : in) {
        val = (val << 8) + c;
        valb += 8;

        while (valb >= 0) {
            out += B64_CHARS[(val >> valb) & 0x3F];
            valb -= 6;
        }
    }

    if (valb > -6) {
        out += B64_CHARS[((val << 8) >> (valb + 8)) & 0x3F];
    }

    while (out.size() % 4) {
        out += '=';
    }

    return out;
}

static std::vector<uint8_t> base64Decode(const std::string& in) {
    if (in.empty() || in.size() % 4 != 0) return {};
    size_t contentEnd = in.size();
    while (contentEnd > 0 && in[contentEnd - 1] == '=') --contentEnd;
    if (in.size() - contentEnd > 2) return {};
    for (size_t i = 0; i < contentEnd; ++i) {
        unsigned char c = static_cast<unsigned char>(in[i]);
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '+' || c == '/')) return {};
    }
    std::vector<int> table(256, -1);

    for (int i = 0; i < 64; ++i) {
        table[static_cast<uint8_t>(B64_CHARS[i])] = i;
    }

    std::vector<uint8_t> out;

    uint32_t val = 0;
    int valb = -8;

    for (uint8_t c : in) {
        if (table[c] == -1)
            break;

        val = (val << 6) + table[c];
        valb += 6;

        if (valb >= 0) {
            out.push_back(static_cast<uint8_t>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }

    return out;
}

// ── JSON helpers ──────────────────────────────────────────────────────────────

static bool readInt(const json& obj, const char* key, int& out) {
    if (!obj.contains(key))
        return false;

    if (!obj[key].is_number_integer())
        return false;

    out = obj[key].get<int>();
    return true;
}

static bool readHexColor(const std::string& hex, Color& outColor) {
    Color c {0, 0, 0, 255};

    int result = std::sscanf(
        hex.c_str(),
        "#%02hhX%02hhX%02hhX%02hhX",
        &c.r,
        &c.g,
        &c.b,
        &c.a
    );

    if (result != 4)
        return false;

    outColor = c;
    return true;
}

static const char* playbackModeName(PlaybackMode mode) {
    switch (mode) {
    case PlaybackMode::Once:     return "once";
    case PlaybackMode::PingPong: return "pingpong";
    case PlaybackMode::Loop:
    default:                     return "loop";
    }
}

static bool parsePlaybackMode(const std::string& name, PlaybackMode& out) {
    if (name == "once")     { out = PlaybackMode::Once;     return true; }
    if (name == "loop")     { out = PlaybackMode::Loop;     return true; }
    if (name == "pingpong") { out = PlaybackMode::PingPong; return true; }
    return false;
}

// ── Public API ────────────────────────────────────────────────────────────────

bool FileManager::serialize(const Document& doc, Bytes& outData, std::string& outError) {
    outData.clear();
    try {
    if (doc.frameCount() <= 0 || static_cast<std::size_t>(doc.frameCount()) > ProjectLimits::MAX_FRAMES ||
        doc.layerCount() <= 0 || static_cast<std::size_t>(doc.layerCount()) > ProjectLimits::MAX_LAYERS ||
        static_cast<std::size_t>(doc.palette().size()) > ProjectLimits::MAX_PALETTE_COLORS) {
        outError = "Document structure exceeds the safe project limits";
        return false;
    }
    const std::uint64_t pixelBytes = static_cast<std::uint64_t>(doc.canvasSize().width) *
                                     static_cast<std::uint64_t>(doc.canvasSize().height) * 4ull *
                                     static_cast<std::uint64_t>(doc.frameCount()) *
                                     static_cast<std::uint64_t>(doc.layerCount());
    if (pixelBytes > ProjectLimits::MAX_TOTAL_PIXEL_BYTES) {
        outError = "Document pixels exceed the safe project memory budget";
        return false;
    }
    for (int l = 0; l < doc.layerCount(); ++l) {
        if (doc.layer(l).name.size() > ProjectLimits::MAX_LAYER_NAME_BYTES) {
            outError = "Layer name exceeds the safe project limit";
            return false;
        }
    }
    json j;

    j["version"]          = FORMAT_VERSION;
    j["minReader"]        = MIN_READER_VERSION;
    j["app"]              = FRAMENOTE_APP_TITLE;
    j["canvas"]["width"]  = doc.canvasSize().width;
    j["canvas"]["height"] = doc.canvasSize().height;
    j["fps"]              = doc.fps();

    json playback;
    playback["mode"]      = playbackModeName(doc.playbackMode());
    playback["loopStart"] = doc.loopStart();
    playback["loopEnd"]   = doc.loopEnd();
    j["playback"]         = playback;

    // Palette
    json palette = json::array();

    for (int i = 0; i < doc.palette().size(); ++i) {
        Color c = doc.palette().color(i);

        char hex[10];

        std::snprintf(
            hex,
            sizeof(hex),
            "#%02X%02X%02X%02X",
            c.r,
            c.g,
            c.b,
            c.a
        );

        palette.push_back(std::string(hex));
    }

    j["palette"] = palette;

    // Layers (bottom first)
    json layers = json::array();

    for (int l = 0; l < doc.layerCount(); ++l) {
        const Layer& info = doc.layer(l);

        layers.push_back({
            {"name",    info.name},
            {"visible", info.visible},
            {"locked",  info.locked},
            {"opacity", static_cast<int>(info.opacity)}
        });
    }

    j["layers"]      = layers;
    j["activeLayer"] = doc.activeLayer();

    // Frames — each cel encoded as base64 PNG, in layer order
    json frames = json::array();

    for (int i = 0; i < doc.frameCount(); ++i) {
        json cels = json::array();

        for (int l = 0; l < doc.layerCount(); ++l) {
            auto png = encodePNG(doc.cel(i, l));

            if (png.empty()) {
                outError = "Failed to encode frame " + std::to_string(i) +
                           " layer " + std::to_string(l) + " as PNG";
                return false;
            }

            cels.push_back({{"pixels", base64Encode(png)}});
        }

        frames.push_back({
            {"hold", doc.frameHold(i)},
            {"cels", cels}
        });
    }

    j["frames"] = frames;

    std::string encoded = j.dump(2);
    if (encoded.size() > ProjectLimits::MAX_PROJECT_BYTES) {
        outError = "Project is too large to serialize safely";
        return false;
    }
    outData.assign(encoded.begin(), encoded.end());
    return true;
    } catch (const std::exception& e) {
        outError = std::string("Failed to serialize project: ") + e.what();
        return false;
    }
}

bool FileManager::save(const Document& doc,
                       const std::string& path,
                       std::string& outError) {
    if (path.empty()) {
        outError = "No output path provided.";
        return false;
    }
    Bytes data;
    if (!serialize(doc, data, outError)) return false;
    return writeAtomicText(path,
                           std::string(reinterpret_cast<const char*>(data.data()), data.size()),
                           outError);
}

static bool decodeCelInto(const json& celJson, Frame& cel, int w, int h, std::string& outError) {
    if (!celJson.is_object() ||
        !celJson.contains("pixels") ||
        !celJson["pixels"].is_string()) {
        outError = "Invalid .framenote file: cel is missing pixel data";
        return false;
    }

    const auto& encoded = celJson["pixels"].get_ref<const std::string&>();
    if (encoded.size() > ProjectLimits::MAX_EMBEDDED_CEL_BYTES * 4 / 3 + 4) {
        outError = "Invalid .framenote file: embedded cel data is too large";
        return false;
    }
    auto pngData = base64Decode(encoded);

    if (pngData.empty()) {
        outError = "Invalid .framenote file: empty cel PNG data";
        return false;
    }

    if (!decodePNG(pngData, cel, w, h)) {
        outError = "Failed to decode cel PNG data";
        return false;
    }

    // The document canvas size is authoritative.
    // If the decoded PNG buffer is smaller, expand it so drawing still works.
    cel.expandBuffer(w, h);
    cel.setVisibleSize(w, h);
    return true;
}

std::unique_ptr<Document> FileManager::deserialize(const Bytes& data,
                                                   std::string& outError,
                                                   std::string* outWarning,
                                                   DocumentOrigin origin) {
    if (outWarning)
        outWarning->clear();

    if (data.empty()) {
        outError = "Cannot open an empty project";
        return nullptr;
    }
    if (data.size() > ProjectLimits::MAX_PROJECT_BYTES) {
        outError = "Project file exceeds the safe size limit";
        return nullptr;
    }

    json j;

    try {
        j = json::parse(data.begin(), data.end());
    }
    catch (const json::exception& e) {
        outError = std::string("JSON parse error: ") + e.what();
        return nullptr;
    }

    try {
        if (!j.is_object()) {
            outError = "Invalid .framenote file: root must be a JSON object";
            return nullptr;
        }

        // Version validation. Missing version is treated as version 1 for older files.
        int fileVersion = 1;

        if (j.contains("version")) {
            if (!j["version"].is_number_integer()) {
                outError = "Invalid .framenote file: version must be an integer";
                return nullptr;
            }

            fileVersion = j["version"].get<int>();
        }

        int minReader = fileVersion;

        if (j.contains("minReader")) {
            if (!j["minReader"].is_number_integer()) {
                outError = "Invalid .framenote file: minReader must be an integer";
                return nullptr;
            }

            minReader = j["minReader"].get<int>();
        }

        if (fileVersion < OLDEST_SUPPORTED_VERSION) {
            outError = "Unsupported .framenote format version " + std::to_string(fileVersion) +
                       " (oldest supported is " + std::to_string(OLDEST_SUPPORTED_VERSION) + ")";
            return nullptr;
        }

        if (minReader > FORMAT_VERSION) {
            std::string app = j.value("app", std::string());

            outError = "This project was saved in .framenote format version " +
                       std::to_string(fileVersion) + (app.empty() ? "" : " by " + app) +
                       ", which needs a newer Framenote Studio (this build reads up to version " +
                       std::to_string(FORMAT_VERSION) + "). Please update the application.";
            return nullptr;
        }

        if (fileVersion > FORMAT_VERSION && outWarning) {
            *outWarning = "This project uses .framenote format version " +
                          std::to_string(fileVersion) + ", newer than this build's version " +
                          std::to_string(FORMAT_VERSION) +
                          ". It was opened in compatibility mode: unknown settings were ignored and "
                          "saving will rewrite it as version " + std::to_string(FORMAT_VERSION) + ".";
        }

        // Canvas validation
        if (!j.contains("canvas") || !j["canvas"].is_object()) {
            outError = "Invalid .framenote file: missing canvas data";
            return nullptr;
        }

        int w = 0;
        int h = 0;

        if (!readInt(j["canvas"], "width", w) ||
            !readInt(j["canvas"], "height", h)) {
            outError = "Invalid .framenote file: canvas width/height must be integers";
            return nullptr;
        }

        if (w <= 0 || h <= 0 || w > 8192 || h > 8192) {
            outError = "Invalid .framenote file: canvas size is out of range";
            return nullptr;
        }

        const std::uint64_t canvasPixels = static_cast<std::uint64_t>(w) *
                                           static_cast<std::uint64_t>(h);
        if (canvasPixels * 4ull > ProjectLimits::MAX_TOTAL_PIXEL_BYTES) {
            outError = "Invalid .framenote file: canvas exceeds the memory budget";
            return nullptr;
        }

        auto doc = std::make_unique<Document>(w, h);

        // FPS validation
        if (j.contains("fps")) {
            if (!j["fps"].is_number_integer()) {
                outError = "Invalid .framenote file: fps must be an integer";
                return nullptr;
            }

            int fps = j["fps"].get<int>();

            if (fps < 1 || fps > 60) {
                outError = "Invalid .framenote file: fps out of range (1-60)";
                return nullptr;
            }

            doc->setFps(fps);
        }

        // Palette
        if (j.contains("palette")) {
            if (!j["palette"].is_array()) {
                outError = "Invalid .framenote file: palette must be an array";
                return nullptr;
            }

            if (j["palette"].size() > ProjectLimits::MAX_PALETTE_COLORS) {
                outError = "Invalid .framenote file: palette has too many colors";
                return nullptr;
            }

            std::vector<Color> loadedColors;

            for (const auto& item : j["palette"]) {
                if (!item.is_string())
                    continue;

                Color c;

                if (readHexColor(item.get<std::string>(), c)) {
                    loadedColors.push_back(c);
                }
            }

            if (!loadedColors.empty()) {
                doc->palette().setColors(std::move(loadedColors));
            }
        }

        // Frames
        if (!j.contains("frames") || !j["frames"].is_array()) {
            outError = "Invalid .framenote file: frames must be an array";
            return nullptr;
        }
        if (j["frames"].size() > ProjectLimits::MAX_FRAMES) {
            outError = "Invalid .framenote file: too many frames";
            return nullptr;
        }

        // Layers. Version 1 files have exactly one implicit layer.
        std::vector<Layer> layers;

        if (j.contains("layers")) {
            if (!j["layers"].is_array()) {
                outError = "Invalid .framenote file: layers must be an array";
                return nullptr;
            }

            if (j["layers"].size() > ProjectLimits::MAX_LAYERS) {
                outError = "Invalid .framenote file: too many layers";
                return nullptr;
            }

            for (const auto& lj : j["layers"]) {
                if (!lj.is_object()) {
                    outError = "Invalid .framenote file: layer must be an object";
                    return nullptr;
                }

                Layer info;
                info.name = lj.value("name", defaultLayerName(static_cast<int>(layers.size())));
                if (info.name.size() > ProjectLimits::MAX_LAYER_NAME_BYTES) {
                    outError = "Invalid .framenote file: layer name is too long";
                    return nullptr;
                }

                if (lj.contains("visible")) {
                    if (!lj["visible"].is_boolean()) {
                        outError = "Invalid .framenote file: layer visible must be a boolean";
                        return nullptr;
                    }
                    info.visible = lj["visible"].get<bool>();
                }

                if (lj.contains("locked")) {
                    if (!lj["locked"].is_boolean()) {
                        outError = "Invalid .framenote file: layer locked must be a boolean";
                        return nullptr;
                    }
                    info.locked = lj["locked"].get<bool>();
                }

                if (lj.contains("opacity")) {
                    int opacity = 0;

                    if (!readInt(lj, "opacity", opacity) || opacity < 0 || opacity > 255) {
                        outError = "Invalid .framenote file: layer opacity must be 0-255";
                        return nullptr;
                    }

                    info.opacity = static_cast<uint8_t>(opacity);
                }

                layers.push_back(info);
            }

            if (layers.empty()) {
                outError = "Invalid .framenote file: layers array is empty";
                return nullptr;
            }
        }

        std::vector<std::unique_ptr<Frame>> cels;
        std::vector<int> holds;

        const std::uint64_t minimumLayerCount = layers.empty() ? 1ull :
                                                static_cast<std::uint64_t>(layers.size());
        const std::uint64_t minimumCelCount = static_cast<std::uint64_t>(j["frames"].size()) *
                                              minimumLayerCount;
        if (minimumCelCount > 0 && canvasPixels >
            ProjectLimits::MAX_TOTAL_PIXEL_BYTES / 4ull / minimumCelCount) {
            outError = "Invalid .framenote file: decoded project exceeds the memory budget";
            return nullptr;
        }

        for (const auto& fj : j["frames"]) {
            if (!fj.is_object()) {
                outError = "Invalid .framenote file: frame must be an object";
                return nullptr;
            }

            int hold = 1;

            if (fj.contains("hold")) {
                if (!readInt(fj, "hold", hold) || hold < 1 || hold > Document::MAX_HOLD) {
                    outError = "Invalid .framenote file: frame hold out of range (1-" +
                               std::to_string(Document::MAX_HOLD) + ")";
                    return nullptr;
                }
            }

            if (fj.contains("cels")) {
                if (!fj["cels"].is_array() || fj["cels"].empty()) {
                    outError = "Invalid .framenote file: frame cels must be a non-empty array";
                    return nullptr;
                }

                if (layers.empty()) {
                    // No layer list: infer one default layer per cel of the first frame.
                    for (size_t l = 0; l < fj["cels"].size(); ++l)
                        layers.push_back(Layer{defaultLayerName(static_cast<int>(l))});
                }

                if (layers.size() > ProjectLimits::MAX_LAYERS) {
                    outError = "Invalid .framenote file: too many inferred layers";
                    return nullptr;
                }

                const std::uint64_t celCount = static_cast<std::uint64_t>(j["frames"].size()) *
                                               static_cast<std::uint64_t>(layers.size());
                if (celCount > 0 && canvasPixels >
                    ProjectLimits::MAX_TOTAL_PIXEL_BYTES / 4ull / celCount) {
                    outError = "Invalid .framenote file: decoded project exceeds the memory budget";
                    return nullptr;
                }

                if (fj["cels"].size() != layers.size()) {
                    outError = "Invalid .framenote file: frame cel count does not match layer count";
                    return nullptr;
                }

                for (const auto& cj : fj["cels"]) {
                    auto cel = std::make_unique<Frame>(w, h);

                    if (!decodeCelInto(cj, *cel, w, h, outError))
                        return nullptr;

                    cels.push_back(std::move(cel));
                }
            }
            else {
                // Version 1 single-layer frame.
                if (layers.empty())
                    layers.push_back(Layer{defaultLayerName(0)});

                if (layers.size() != 1) {
                    outError = "Invalid .framenote file: single-cel frame in a multi-layer document";
                    return nullptr;
                }

                auto cel = std::make_unique<Frame>(w, h);

                if (!decodeCelInto(fj, *cel, w, h, outError))
                    return nullptr;

                cels.push_back(std::move(cel));
            }

            holds.push_back(hold);
        }

        // Always guarantee at least one frame.
        if (holds.empty()) {
            if (layers.empty())
                layers.push_back(Layer{defaultLayerName(0)});

            for (size_t l = 0; l < layers.size(); ++l)
                cels.push_back(std::make_unique<Frame>(w, h));

            holds.push_back(1);
        }

        doc->restoreStructure(std::move(cels), std::move(layers), std::move(holds), w, h);

        if (j.contains("activeLayer")) {
            int active = 0;

            if (readInt(j, "activeLayer", active))
                doc->setActiveLayer(active);
        }

        if (j.contains("playback") && j["playback"].is_object()) {
            const json& pj = j["playback"];

            if (pj.contains("mode") && pj["mode"].is_string()) {
                PlaybackMode mode = PlaybackMode::Loop;

                if (!parsePlaybackMode(pj["mode"].get<std::string>(), mode)) {
                    outError = "Invalid .framenote file: unknown playback mode";
                    return nullptr;
                }

                doc->setPlaybackMode(mode);
            }

            int loopStart = -1;
            int loopEnd = -1;

            if (readInt(pj, "loopStart", loopStart) && readInt(pj, "loopEnd", loopEnd)) {
                if (loopStart >= 0 && loopEnd >= 0)
                    doc->setLoopRange(loopStart, loopEnd);
            }
        }

        doc->setOrigin(std::move(origin));
        doc->clearDirty();

        return doc;
    }
    catch (const json::exception& e) {
        outError = std::string("Invalid .framenote file: ") + e.what();
        return nullptr;
    }
    catch (const std::exception& e) {
        outError = std::string("Failed to load .framenote file: ") + e.what();
        return nullptr;
    }
}

std::unique_ptr<Document> FileManager::load(const std::string& path,
                                            std::string& outError,
                                            std::string* outWarning) {
    std::ifstream file(std::filesystem::u8path(path), std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        outError = "Cannot open file: " + path;
        return nullptr;
    }
    const std::streamoff length = file.tellg();
    if (length <= 0 || static_cast<std::uint64_t>(length) > ProjectLimits::MAX_PROJECT_BYTES) {
        outError = "Project file is empty or exceeds the safe size limit";
        return nullptr;
    }
    file.seekg(0, std::ios::beg);
    Bytes data(static_cast<std::size_t>(length));
    if (!file.read(reinterpret_cast<char*>(data.data()), length)) {
        outError = "Failed to read project: " + path;
        return nullptr;
    }
    return deserialize(data, outError, outWarning, DocumentOrigin::localFile(path));
}

// ── PNG import helpers ────────────────────────────────────────────────────────

struct LoadedPngImage {
    std::string path;
    int width  = 0;
    int height = 0;
    std::vector<uint8_t> bgra;
};

static std::string filenameOnly(const std::string& path) {
    try {
        return std::filesystem::u8path(path).filename().u8string();
    }
    catch (...) {
        size_t slash = path.find_last_of("/\\");
        return slash == std::string::npos ? path : path.substr(slash + 1);
    }
}

static std::string lowercaseCopy(std::string s) {
    std::transform(
        s.begin(),
        s.end(),
        s.begin(),
        [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        }
    );

    return s;
}

static bool naturalFilenameLess(const std::string& a, const std::string& b) {
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        const bool digitA = a[i] >= '0' && a[i] <= '9';
        const bool digitB = b[j] >= '0' && b[j] <= '9';
        if (digitA && digitB) {
            size_t endA = i, endB = j;
            while (endA < a.size() && a[endA] >= '0' && a[endA] <= '9') ++endA;
            while (endB < b.size() && b[endB] >= '0' && b[endB] <= '9') ++endB;
            size_t firstA = i, firstB = j;
            while (firstA + 1 < endA && a[firstA] == '0') ++firstA;
            while (firstB + 1 < endB && b[firstB] == '0') ++firstB;
            if (endA - firstA != endB - firstB) return endA - firstA < endB - firstB;
            int cmp = a.compare(firstA, endA - firstA, b, firstB, endB - firstB);
            if (cmp != 0) return cmp < 0;
            i = endA; j = endB;
        } else {
            if (a[i] != b[j]) return a[i] < b[j];
            ++i; ++j;
        }
    }
    if (i != a.size() || j != b.size()) return i == a.size();
    return a < b; // Deterministic tie-break for differently padded numbers.
}

static bool loadPngImageFromDisk(const std::string& path,
                                 LoadedPngImage& outImage,
                                 std::string& outError) {
    int w = 0;
    int h = 0;
    int channels = 0;

    if (!stbi_info(path.c_str(), &w, &h, &channels) || w <= 0 || h <= 0 || w > 8192 || h > 8192) {
        outError = "PNG size is invalid or out of range: " + path;
        return false;
    }
    uint8_t* rgba = stbi_load(
        path.c_str(),
        &w,
        &h,
        &channels,
        4
    );

    (void)channels;

    if (!rgba) {
        outError = "Failed to load PNG: " + path;
        return false;
    }

    if (w <= 0 || h <= 0 || w > 8192 || h > 8192) {
        stbi_image_free(rgba);
        outError = "PNG size is out of range: " + path;
        return false;
    }

    outImage.path   = path;
    outImage.width  = w;
    outImage.height = h;
    outImage.bgra   = rgbaToInternalBGRA(rgba, w, h);

    stbi_image_free(rgba);

    return true;
}

// ── PNG import public API ─────────────────────────────────────────────────────

std::unique_ptr<Document> FileManager::loadPngAsDocument(
    const std::string& path,
    std::string& outError
) {
    LoadedPngImage image;

    if (!loadPngImageFromDisk(path, image, outError))
        return nullptr;

    auto doc = std::make_unique<Document>(image.width, image.height);

    int frameIndex = doc->addFrame();
    Frame& frame = doc->frame(frameIndex);

    frame.restoreBuffer(std::move(image.bgra), image.width, image.height);
    frame.setVisibleSize(image.width, image.height);

    // PNG imports are intentionally unsaved Framenote documents.
    // Save As should create the .framenote file later.
    doc->setFilePath("");
    doc->markDirty();

    return doc;
}

std::unique_ptr<Document> FileManager::loadPngSequenceAsDocument(
    const std::vector<std::string>& paths,
    int fps,
    std::string& outError
) {
    if (paths.empty()) {
        outError = "No PNG files were provided.";
        return nullptr;
    }

    std::vector<std::string> sortedPaths = paths;

    std::sort(
        sortedPaths.begin(),
        sortedPaths.end(),
        [](const std::string& a, const std::string& b) {
            return naturalFilenameLess(lowercaseCopy(filenameOnly(a)),
                                       lowercaseCopy(filenameOnly(b)));
        }
    );

    std::vector<LoadedPngImage> images;
    images.reserve(sortedPaths.size());

    int canvasW = 0;
    int canvasH = 0;

    for (const auto& path : sortedPaths) {
        LoadedPngImage image;

        if (!loadPngImageFromDisk(path, image, outError))
            return nullptr;

        canvasW = std::max(canvasW, image.width);
        canvasH = std::max(canvasH, image.height);

        images.push_back(std::move(image));
    }

    if (canvasW <= 0 || canvasH <= 0) {
        outError = "Could not determine PNG sequence canvas size.";
        return nullptr;
    }

    auto doc = std::make_unique<Document>(canvasW, canvasH);
    doc->setFps(fps);

    for (auto& image : images) {
        std::vector<uint8_t> canvasPixels(
            static_cast<size_t>(canvasW * canvasH * 4),
            0
        );

        // Place each PNG at the top-left of the sequence canvas.
        // This allows mixed-size PNGs without failing the whole import.
        for (int y = 0; y < image.height; ++y) {
            size_t srcOffset = static_cast<size_t>(y * image.width * 4);
            size_t dstOffset = static_cast<size_t>(y * canvasW * 4);

            std::memcpy(
                canvasPixels.data() + dstOffset,
                image.bgra.data() + srcOffset,
                static_cast<size_t>(image.width * 4)
            );
        }

        int frameIndex = doc->addFrame();
        Frame& frame = doc->frame(frameIndex);

        frame.restoreBuffer(std::move(canvasPixels), canvasW, canvasH);
        frame.setVisibleSize(canvasW, canvasH);
    }

    doc->setFilePath("");
    doc->markDirty();

    return doc;
}

} // namespace Framenote
