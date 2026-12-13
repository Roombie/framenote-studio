#pragma once

#include <cstddef>
#include <cstdint>

namespace Framenote {

struct ProjectLimits {
    static constexpr std::size_t MAX_PROJECT_BYTES = 256u * 1024u * 1024u;
    static constexpr std::size_t MAX_EMBEDDED_CEL_BYTES = 64u * 1024u * 1024u;
    static constexpr std::uint64_t MAX_TOTAL_PIXEL_BYTES = 512ull * 1024ull * 1024ull;
    static constexpr std::size_t MAX_FRAMES = 10000;
    static constexpr std::size_t MAX_LAYERS = 256;
    static constexpr std::size_t MAX_PALETTE_COLORS = 4096;
    static constexpr std::size_t MAX_LAYER_NAME_BYTES = 1024;
};

} // namespace Framenote
