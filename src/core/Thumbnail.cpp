#include "core/Thumbnail.h"
#include <algorithm>
#include <functional>
#include <stdexcept>
namespace Framenote {
namespace {
std::vector<uint32_t> sampleThumbnail(int w, int h, int size,
                                      const std::function<uint32_t(int, int)>& sample) {
    if (size < 1 || size > 256) throw std::invalid_argument("Invalid thumbnail size");
    std::vector<uint32_t> pixels(static_cast<size_t>(size) * size, 0);
    if (w <= 0 || h <= 0) return pixels;
    const int drawW = w >= h ? size : std::max(1, w * size / h);
    const int drawH = h >= w ? size : std::max(1, h * size / w);
    const int ox = (size - drawW) / 2, oy = (size - drawH) / 2;
    for (int y = 0; y < drawH; ++y)
        for (int x = 0; x < drawW; ++x)
            pixels[(oy + y) * size + ox + x] = sample(x * w / drawW, y * h / drawH);
    return pixels;
}
}
std::vector<uint32_t> buildFrameThumbnail(const Frame& frame, int size) {
    return sampleThumbnail(frame.width(), frame.height(), size,
                           [&](int x, int y) { return frame.getPixel(x, y); });
}
std::vector<uint32_t> buildDocumentThumbnail(const Document& doc, int frameIndex, int size) {
    if (frameIndex < 0 || frameIndex >= doc.frameCount()) throw std::out_of_range("Frame index out of range");
    return sampleThumbnail(doc.canvasSize().width, doc.canvasSize().height, size,
                           [&](int x, int y) { return doc.compositePixel(frameIndex, x, y); });
}
}
