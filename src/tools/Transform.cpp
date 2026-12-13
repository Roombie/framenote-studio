#include "tools/Transform.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace Framenote {
namespace Transform {

const char* name(TransformKind kind) {
    switch (kind) {
    case TransformKind::FlipHorizontal: return "Flip Horizontal";
    case TransformKind::FlipVertical:   return "Flip Vertical";
    case TransformKind::Rotate90CW:     return "Rotate 90 CW";
    case TransformKind::Rotate90CCW:    return "Rotate 90 CCW";
    case TransformKind::Rotate180:      return "Rotate 180";
    }
    return "Transform";
}

bool swapsDimensions(TransformKind kind) {
    return kind == TransformKind::Rotate90CW || kind == TransformKind::Rotate90CCW;
}

void apply(TransformKind kind, std::vector<uint8_t>& pixels, int& w, int& h, int bpp) {
    if (w <= 0 || h <= 0 || bpp <= 0) return;
    const size_t count = static_cast<size_t>(w) * static_cast<size_t>(h);
    if (pixels.size() != count * static_cast<size_t>(bpp))
        throw std::invalid_argument("Pixel buffer does not match dimensions");

    std::vector<uint8_t> out(pixels.size());
    const int outW = swapsDimensions(kind) ? h : w;
    const int outH = swapsDimensions(kind) ? w : h;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int dx = x, dy = y;
            switch (kind) {
            case TransformKind::FlipHorizontal: dx = w - 1 - x; dy = y; break;
            case TransformKind::FlipVertical:   dx = x; dy = h - 1 - y; break;
            case TransformKind::Rotate180:      dx = w - 1 - x; dy = h - 1 - y; break;
            case TransformKind::Rotate90CW:     dx = h - 1 - y; dy = x; break;
            case TransformKind::Rotate90CCW:    dx = y; dy = w - 1 - x; break;
            }
            std::memcpy(out.data() + (static_cast<size_t>(dy) * outW + dx) * bpp,
                        pixels.data() + (static_cast<size_t>(y) * w + x) * bpp,
                        static_cast<size_t>(bpp));
        }
    }

    pixels = std::move(out);
    w = outW;
    h = outH;
}

void recenter(int& x, int& y, int oldW, int oldH, int newW, int newH) {
    // Floor division keeps the box centered on the same pixel center.
    auto floorDiv2 = [](int v) { return v >= 0 ? v / 2 : -((-v + 1) / 2); };
    x += floorDiv2(oldW - newW);
    y += floorDiv2(oldH - newH);
}

Region lift(const Frame& cel, int x, int y, int w, int h, const Selection* mask) {
    Region region;
    region.x = x;
    region.y = y;
    region.w = std::max(0, w);
    region.h = std::max(0, h);
    const size_t count = static_cast<size_t>(region.w) * static_cast<size_t>(region.h);
    region.pixels.assign(count * 4, 0);
    region.owned.assign(count, 0);

    for (int py = 0; py < region.h; ++py) {
        for (int px = 0; px < region.w; ++px) {
            const int cx = x + px, cy = y + py;
            if (cx < 0 || cy < 0 || cx >= cel.bufferWidth() || cy >= cel.bufferHeight()) continue;
            if (mask && !mask->isSelected(cx, cy)) continue;
            const size_t idx = static_cast<size_t>(py) * region.w + px;
            const uint32_t argb = cel.getPixel(cx, cy);
            region.pixels[idx * 4 + 0] = static_cast<uint8_t>(argb & 0xFF);
            region.pixels[idx * 4 + 1] = static_cast<uint8_t>((argb >> 8) & 0xFF);
            region.pixels[idx * 4 + 2] = static_cast<uint8_t>((argb >> 16) & 0xFF);
            region.pixels[idx * 4 + 3] = static_cast<uint8_t>((argb >> 24) & 0xFF);
            region.owned[idx] = 1;
        }
    }
    return region;
}

void clearOwned(Frame& cel, const Region& region) {
    for (int py = 0; py < region.h; ++py)
        for (int px = 0; px < region.w; ++px)
            if (region.owned[static_cast<size_t>(py) * region.w + px])
                cel.setPixel(region.x + px, region.y + py, 0);
}

void transform(Region& region, TransformKind kind) {
    if (region.w <= 0 || region.h <= 0) return;
    const int oldW = region.w, oldH = region.h;
    int w = oldW, h = oldH;
    apply(kind, region.pixels, w, h, 4);
    int ow = oldW, oh = oldH;
    apply(kind, region.owned, ow, oh, 1);
    region.w = w;
    region.h = h;
    recenter(region.x, region.y, oldW, oldH, w, h);
}

void stamp(Frame& cel, const Region& region, int canvasW, int canvasH) {
    for (int py = 0; py < region.h; ++py) {
        for (int px = 0; px < region.w; ++px) {
            const size_t idx = static_cast<size_t>(py) * region.w + px;
            if (!region.owned[idx]) continue;
            const uint8_t a = region.pixels[idx * 4 + 3];
            if (a == 0) continue;
            const int cx = region.x + px, cy = region.y + py;
            if (cx < 0 || cy < 0 || cx >= canvasW || cy >= canvasH) continue;
            const uint32_t argb =
                (static_cast<uint32_t>(a) << 24) |
                (static_cast<uint32_t>(region.pixels[idx * 4 + 2]) << 16) |
                (static_cast<uint32_t>(region.pixels[idx * 4 + 1]) << 8) |
                region.pixels[idx * 4 + 0];
            cel.setPixel(cx, cy, argb);
        }
    }
}

void toSelection(const Region& region, Selection& out) {
    out.clear();
    for (int py = 0; py < region.h; ++py)
        for (int px = 0; px < region.w; ++px)
            if (region.owned[static_cast<size_t>(py) * region.w + px])
                out.setRect(region.x + px, region.y + py, 1, 1, true);
}

} // namespace Transform
} // namespace Framenote
