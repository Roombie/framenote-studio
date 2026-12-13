#pragma once

#include "core/Frame.h"

#include <cstdint>
#include <vector>

namespace Framenote {
namespace Canvas {

// All colors use the Frame layout: (A<<24)|(R<<16)|(G<<8)|B with straight
// (non-premultiplied) alpha. `opacity` (0..255) scales the source alpha.

// Alpha-composites `src` over `dst` ("over" operator) and returns the result.
uint32_t blendOver(uint32_t dst, uint32_t src, int opacity = 255);

// Composites a cel over a BGRA canvas buffer of `w` x `h` pixels.
// The cel's visible size must cover the canvas; its backing buffer may be larger.
void compositeCel(std::vector<uint8_t>& dst, int w, int h, const Frame& cel, int opacity = 255);

// Composites `src` over `dst` pixel by pixel inside the visible canvas.
void compositeCelOnto(Frame& dst, const Frame& src, int w, int h, int opacity = 255);

} // namespace Canvas
} // namespace Framenote
