#pragma once
#include "core/Document.h"
#include "core/Frame.h"
#include <vector>
#include <cstdint>
namespace Framenote {
// Aspect-fitted, nearest-neighbor ARGB thumbnail, with transparent letterboxing.
std::vector<uint32_t> buildFrameThumbnail(const Frame& frame, int size = 48);
// Same, sampling the composite of all visible layers of one animation frame.
// Only size*size composite pixels are evaluated, so this stays cheap per UI frame.
std::vector<uint32_t> buildDocumentThumbnail(const Document& doc, int frameIndex, int size = 48);
}
