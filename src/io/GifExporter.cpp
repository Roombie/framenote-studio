#include "io/GifExporter.h"

#include "io/ExportRasterUtils.h"

#define GIF_INPUT_ALPHA
#define GIF_DISPOSAL_METHOD 2
#include <gif.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <cstdint>
#include <string>
#include <vector>

namespace Framenote {
namespace {

ExportRasterOptions toRasterOptions(const GifExporter::Options& opts) {
    ExportRasterOptions raster;
    raster.scale = opts.scale;
    raster.background = opts.background;
    raster.useFrameRange = opts.useFrameRange;
    raster.startFrame = opts.startFrame;
    raster.endFrame = opts.endFrame;
    return raster;
}

bool gifBeginWithLoopOption(
    GifWriter* writer,
    const char* filename,
    uint32_t width,
    uint32_t height,
    uint32_t delay,
    bool loop
) {
#if defined(_MSC_VER) && (_MSC_VER >= 1400)
    writer->f = nullptr;
    _wfopen_s(&writer->f, std::filesystem::u8path(filename).c_str(), L"wb");
#elif defined(_WIN32)
    writer->f = _wfopen(std::filesystem::u8path(filename).c_str(), L"wb");
#else
    writer->f = std::fopen(filename, "wb");
#endif

    (void)delay;
    if (!writer->f)
        return false;

    writer->firstFrame = true;
    writer->oldImage = static_cast<uint8_t*>(GIF_MALLOC(width * height * 4));

    if (!writer->oldImage) {
        std::fclose(writer->f);
        writer->f = nullptr;
        return false;
    }

    fputs("GIF89a", writer->f);

    fputc(width & 0xff, writer->f);
    fputc((width >> 8) & 0xff, writer->f);
    fputc(height & 0xff, writer->f);
    fputc((height >> 8) & 0xff, writer->f);

    fputc(0xf0, writer->f);
    fputc(0, writer->f);
    fputc(0, writer->f);

    // Minimal global color table.
    fputc(0, writer->f);
    fputc(0, writer->f);
    fputc(0, writer->f);

    fputc(0, writer->f);
    fputc(0, writer->f);
    fputc(0, writer->f);

    if (loop) {
        fputc(0x21, writer->f);
        fputc(0xff, writer->f);
        fputc(11, writer->f);
        fputs("NETSCAPE2.0", writer->f);
        fputc(3, writer->f);

        fputc(1, writer->f);
        fputc(0, writer->f);
        fputc(0, writer->f);

        fputc(0, writer->f);
    }

    return true;
}

} // namespace

bool GifExporter::exportGif(
    const Document& doc,
    const std::string& outputPath,
    const Options& opts,
    std::string& outError
) {
    const int scale = std::clamp(opts.scale, 1, 64);
    const int fps = std::clamp(opts.fps, 1, 60);

    ExportRasterOptions rasterOpts = toRasterOptions(opts);
    rasterOpts.scale = scale;

    int startFrame = 0;
    int endFrame = 0;

    if (!ExportRasterUtils::normalizeFrameRange(
            doc,
            rasterOpts,
            startFrame,
            endFrame,
            outError)) {
        return false;
    }

    int canvasW = doc.canvasSize().width;
    int canvasH = doc.canvasSize().height;

    int outW = 0, outH = 0;
    if (!ExportRasterUtils::validateRasterSize(canvasW, canvasH, scale, outW, outH, outError)) return false;

    int delay = std::max(
        1,
        static_cast<int>(std::round(100.0 / static_cast<double>(fps)))
    );

    GifWriter writer = {};

    if (!gifBeginWithLoopOption(
            &writer,
            outputPath.c_str(),
            static_cast<uint32_t>(outW),
            static_cast<uint32_t>(outH),
            static_cast<uint32_t>(delay),
            opts.loop)) {
        outError = "Could not open output file: " + outputPath;
        return false;
    }

    std::vector<uint8_t> frameBuffer;
    long long elapsedTicks = 0;

    for (int i = startFrame; i <= endFrame; ++i) {
        // Flatten all visible layers before scaling.
        const Frame composite = doc.compositeFrame(i);
        ExportRasterUtils::writeScaledVisibleRGBA(
            composite,
            canvasW,
            canvasH,
            scale,
            opts.background,
            frameBuffer
        );

        // Frame holds extend the delay; cumulative rounding keeps average timing exact.
        const int previousElapsed = static_cast<int>(std::llround(elapsedTicks * 100.0 / fps));
        elapsedTicks += doc.frameHold(i);
        const int elapsed = static_cast<int>(std::llround(elapsedTicks * 100.0 / fps));
        const int frameDelay = std::max(1, elapsed - previousElapsed);
        // Encode complete frames because disposal restores the transparent background.
        writer.firstFrame = true;
        if (!GifWriteFrame(
                &writer,
                frameBuffer.data(),
                static_cast<uint32_t>(outW),
                static_cast<uint32_t>(outH),
                static_cast<uint32_t>(frameDelay))) {
            GifEnd(&writer);
            outError = "Failed to write GIF frame.";
            return false;
        }
    }

    const bool writeOK = std::ferror(writer.f) == 0;
    const bool closeOK = GifEnd(&writer);
    if (!writeOK || !closeOK) { outError = "Failed to finalize GIF output."; return false; }
    return true;
}

} // namespace Framenote