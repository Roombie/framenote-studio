#pragma once
#include <string>
#include <vector>

namespace Framenote {

// Native file dialogs without extra libraries.
//   Windows: GetOpenFileNameW / GetSaveFileNameW
//   macOS:   AppleScript "choose file" / "choose file name" through osascript
//   Linux:   zenity, falling back to kdialog
//
// Filters use the Windows convention everywhere:
//   "Framenote Files\0*.framenote\0All Files\0*.*\0"
// Multiple patterns per entry are separated by ';' ("*.pal;*.gpl").
class FileDialog {
public:
    struct Filter {
        std::string name;
        std::vector<std::string> patterns;
    };

    // Returns empty string if user cancelled (or no backend exists; see lastError()).
    static std::string openFile(const char* filter, const char* title = "Open");
    static std::string saveFile(const char* filter, const char* defaultExt, const char* title = "Save");

    // Non-empty after a call that failed for a reason other than cancelling,
    // for example when no dialog program is installed on Linux.
    static const std::string& lastError();
    static std::string takeLastError();

    static std::vector<Filter> parseFilter(const char* filter);
};

} // namespace Framenote
