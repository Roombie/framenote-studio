#pragma once

#include <cstdint>
#include <string>

namespace Framenote {

// Layer metadata shared by every frame of a document. Pixel data for a layer
// lives in one Frame ("cel") per animation frame; see Document::cel().
struct Layer {
    std::string name    = "Layer";
    bool        visible = true;
    bool        locked  = false;
    uint8_t     opacity = 255;

    bool editable() const { return visible && !locked; }
};

// "Layer 1", "Layer 2", ... for a layer inserted when `count` layers exist.
std::string defaultLayerName(int count);

} // namespace Framenote
