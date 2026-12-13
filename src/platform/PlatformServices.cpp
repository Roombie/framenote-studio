#include "platform/PlatformServices.h"

namespace Framenote {
namespace { PlatformServices* g_current = nullptr; }
PlatformServices* PlatformServices::current() { return g_current; }
void PlatformServices::setCurrent(PlatformServices* services) { g_current = services; }
} // namespace Framenote
