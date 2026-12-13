#pragma once
#include <string>
namespace Framenote {
// Write and close a same-directory temporary file before replacing the target.
// An unsuccessful replacement preserves the existing target.
bool writeAtomicText(const std::string& path, const std::string& text, std::string& error);
}
