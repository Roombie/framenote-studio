#include "core/Layer.h"

namespace Framenote {

std::string defaultLayerName(int count) {
    return "Layer " + std::to_string(count < 0 ? 1 : count + 1);
}

} // namespace Framenote
