#pragma once

#include "core/Frame.h"
#include "core/Selection.h"

#include <cstdint>
#include <vector>

namespace Framenote {

enum class TransformKind {
    FlipHorizontal,
    FlipVertical,
    Rotate90CW,
    Rotate90CCW,
    Rotate180
};

// Pure pixel transforms shared by the editor actions and the tests.
namespace Transform {

const char* name(TransformKind kind);
bool swapsDimensions(TransformKind kind);

// Transforms a tightly packed buffer of w*h pixels of `bytesPerPixel` bytes.
// For 90-degree rotations w and h are swapped on return.
void apply(TransformKind kind, std::vector<uint8_t>& pixels, int& w, int& h, int bytesPerPixel = 4);

// Moves (x, y) so a w x h box becomes a newW x newH box with the same center.
void recenter(int& x, int& y, int oldW, int oldH, int newW, int newH);

// A rectangle of pixels lifted from a cel. `owned` marks the pixels that
// belong to the region (all of them, or only the selected ones).
struct Region {
    int x = 0, y = 0, w = 0, h = 0;
    std::vector<uint8_t> pixels; // BGRA, w*h*4
    std::vector<uint8_t> owned;  // w*h, 0 or 1
};

// Copies the rect out of the cel. With `mask`, only selected pixels are owned.
// With clearSource, owned pixels are set to transparent in the cel.
Region lift(const Frame& cel, int x, int y, int w, int h, const Selection* mask);
void   clearOwned(Frame& cel, const Region& region);

// Transforms the region in place, keeping it centered on the same point.
void transform(Region& region, TransformKind kind);

// Writes owned, non-transparent pixels back into the cel (clipped to the canvas).
void stamp(Frame& cel, const Region& region, int canvasW, int canvasH);

// Replaces `out` with a mask of the region's owned pixels.
void toSelection(const Region& region, Selection& out);

} // namespace Transform
} // namespace Framenote
