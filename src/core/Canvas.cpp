#include "core/Canvas.h"

#include <algorithm>
#include <cstddef>

namespace Framenote {
namespace Canvas {

uint32_t blendOver(uint32_t dst, uint32_t src, int opacity) {
    opacity = std::clamp(opacity, 0, 255);
    const uint32_t sa = (((src >> 24) & 0xFFu) * static_cast<uint32_t>(opacity) + 127u) / 255u;
    if (sa == 0)
        return dst;

    const uint32_t da = (dst >> 24) & 0xFFu;
    if (sa == 255 || da == 0)
        return (sa << 24) | (src & 0x00FFFFFFu);

    const uint32_t inv = 255u - sa;
    const uint32_t oa = sa + (da * inv + 127u) / 255u;

    auto channel = [&](int shift) -> uint32_t {
        const uint32_t sc = (src >> shift) & 0xFFu;
        const uint32_t dc = (dst >> shift) & 0xFFu;
        const uint32_t num = sc * sa * 255u + dc * da * inv; // scaled by 255*oa
        const uint32_t den = oa * 255u;
        return std::min(255u, (num + den / 2u) / den);
    };

    return (oa << 24) | (channel(16) << 16) | (channel(8) << 8) | channel(0);
}

void compositeCel(std::vector<uint8_t>& dst, int w, int h, const Frame& cel, int opacity) {
    if (w <= 0 || h <= 0)
        return;

    opacity = std::clamp(opacity, 0, 255);
    if (opacity == 0)
        return;

    const size_t needed = static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
    if (dst.size() != needed)
        dst.assign(needed, 0);

    const auto& src = cel.pixels();
    const int bufW = cel.bufferWidth();
    const int copyW = std::min(w, bufW);
    const int copyH = std::min(h, cel.bufferHeight());

    for (int y = 0; y < copyH; ++y) {
        const uint8_t* s = src.data() + static_cast<size_t>(y) * bufW * 4u;
        uint8_t* d = dst.data() + static_cast<size_t>(y) * w * 4u;

        for (int x = 0; x < copyW; ++x, s += 4, d += 4) {
            const uint8_t srcA = s[3];
            if (srcA == 0)
                continue;

            if (opacity == 255 && (srcA == 255 || d[3] == 0)) {
                d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = srcA;
                continue;
            }

            const uint32_t srcColor =
                (static_cast<uint32_t>(s[3]) << 24) | (static_cast<uint32_t>(s[2]) << 16) |
                (static_cast<uint32_t>(s[1]) << 8) | s[0];
            const uint32_t dstColor =
                (static_cast<uint32_t>(d[3]) << 24) | (static_cast<uint32_t>(d[2]) << 16) |
                (static_cast<uint32_t>(d[1]) << 8) | d[0];
            const uint32_t out = blendOver(dstColor, srcColor, opacity);

            d[0] = static_cast<uint8_t>(out & 0xFF);
            d[1] = static_cast<uint8_t>((out >> 8) & 0xFF);
            d[2] = static_cast<uint8_t>((out >> 16) & 0xFF);
            d[3] = static_cast<uint8_t>((out >> 24) & 0xFF);
        }
    }
}

void compositeCelOnto(Frame& dst, const Frame& src, int w, int h, int opacity) {
    const int copyW = std::min({w, dst.bufferWidth(), src.bufferWidth()});
    const int copyH = std::min({h, dst.bufferHeight(), src.bufferHeight()});

    for (int y = 0; y < copyH; ++y)
        for (int x = 0; x < copyW; ++x)
            dst.setPixel(x, y, blendOver(dst.getPixel(x, y), src.getPixel(x, y), opacity));
}

} // namespace Canvas
} // namespace Framenote
