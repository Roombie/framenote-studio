#include "io/FileDialog.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

// FRAMENOTE_DIALOG_FORCE_POSIX lets the macOS/Linux code be compiled (not run)
// on Windows as a syntax check: cl /c /DFRAMENOTE_DIALOG_FORCE_POSIX ...
#if defined(_WIN32) && !defined(FRAMENOTE_DIALOG_FORCE_POSIX)
#define FRAMENOTE_DIALOG_WIN32 1
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#pragma comment(lib, "comdlg32.lib")
#else
#define FRAMENOTE_DIALOG_WIN32 0
#if defined(_WIN32)
#define FRAMENOTE_POPEN  _popen
#define FRAMENOTE_PCLOSE _pclose
#else
#define FRAMENOTE_POPEN  popen
#define FRAMENOTE_PCLOSE pclose
#endif
#endif

namespace Framenote {

namespace {
std::string g_lastError;
}

const std::string& FileDialog::lastError() {
    return g_lastError;
}

std::string FileDialog::takeLastError() {
    std::string error = std::move(g_lastError);
    g_lastError.clear();
    return error;
}

std::vector<FileDialog::Filter> FileDialog::parseFilter(const char* filter) {
    std::vector<Filter> filters;
    if (!filter) return filters;

    const char* p = filter;
    while (*p) {
        Filter entry;
        entry.name = p;
        p += entry.name.size() + 1;
        if (!*p) break;
        std::string patterns = p;
        p += patterns.size() + 1;

        size_t start = 0;
        while (start <= patterns.size()) {
            size_t end = patterns.find(';', start);
            if (end == std::string::npos) end = patterns.size();
            std::string pattern = patterns.substr(start, end - start);
            // trim spaces
            while (!pattern.empty() && pattern.front() == ' ') pattern.erase(pattern.begin());
            while (!pattern.empty() && pattern.back() == ' ') pattern.pop_back();
            if (!pattern.empty()) entry.patterns.push_back(pattern);
            start = end + 1;
        }
        if (!entry.patterns.empty()) filters.push_back(std::move(entry));
    }
    return filters;
}

#if FRAMENOTE_DIALOG_WIN32

namespace {
std::wstring widen(const char* text, int length = -1) {
    if (!text) return {};
    int count = MultiByteToWideChar(CP_UTF8, 0, text, length, nullptr, 0);
    if (count <= 0) return {};
    std::wstring result(static_cast<size_t>(count), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text, length, result.data(), count);
    if (length == -1 && !result.empty()) result.pop_back();
    return result;
}
std::wstring widenFilter(const char* filter) {
    if (!filter) return {};
    const char* end = filter;
    while (*end || *(end + 1)) ++end;
    return widen(filter, static_cast<int>(end - filter + 2));
}
std::string utf8(const wchar_t* text) {
    int count = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (count <= 0) return {};
    std::string result(static_cast<size_t>(count), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), count, nullptr, nullptr);
    result.pop_back();
    return result;
}
}

std::string FileDialog::openFile(const char* filter, const char* title) {
    g_lastError.clear();
    wchar_t path[32768] = {};
    const auto wideFilter = widenFilter(filter);
    const auto wideTitle = widen(title);
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = wideFilter.c_str();
    ofn.lpstrFile = path;
    ofn.nMaxFile = 32768;
    ofn.lpstrTitle = wideTitle.c_str();
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) return utf8(path);
    return "";
}

std::string FileDialog::saveFile(const char* filter, const char* defaultExt, const char* title) {
    g_lastError.clear();
    wchar_t path[32768] = {};
    const auto wideFilter = widenFilter(filter);
    const auto wideTitle = widen(title);
    const auto wideExt = widen(defaultExt);
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = wideFilter.c_str();
    ofn.lpstrFile = path;
    ofn.nMaxFile = 32768;
    ofn.lpstrDefExt = wideExt.c_str();
    ofn.lpstrTitle = wideTitle.c_str();
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetSaveFileNameW(&ofn)) return utf8(path);
    return "";
}

#else // macOS / Linux (or the FRAMENOTE_DIALOG_FORCE_POSIX syntax check)

namespace {

// Runs a shell command and returns its trimmed stdout. `exitCode` receives the
// process exit status (-1 when the command could not be started).
std::string runCommand(const std::string& command, int& exitCode) {
    exitCode = -1;
    FILE* pipe = FRAMENOTE_POPEN(command.c_str(), "r");
    if (!pipe) return "";
    std::string output;
    char buffer[4096];
    while (true) {
        size_t n = std::fread(buffer, 1, sizeof(buffer), pipe);
        if (n == 0) break;
        output.append(buffer, n);
    }
    int status = FRAMENOTE_PCLOSE(pipe);
#if defined(_WIN32)
    exitCode = status;
#else
    exitCode = (status == -1) ? -1 : ((status & 0x7f) == 0 ? (status >> 8) & 0xff : -1);
#endif
    while (!output.empty() && (output.back() == '\n' || output.back() == '\r')) output.pop_back();
    return output;
}

bool commandExists(const char* name) {
    int code = -1;
    runCommand(std::string("command -v ") + name + " >/dev/null 2>&1 && echo yes", code);
    return code == 0;
}

// POSIX shell single-quote escaping.
std::string shellQuote(const std::string& text) {
    std::string out = "'";
    for (char c : text) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
}

// Escapes a string for use inside an AppleScript double-quoted literal.
std::string appleScriptString(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    out += "\"";
    return out;
}

std::string extensionOf(const std::string& pattern) {
    // "*.png" -> "png"; "*.*" or "*" -> ""
    size_t dot = pattern.find_last_of('.');
    if (dot == std::string::npos) return "";
    std::string ext = pattern.substr(dot + 1);
    if (ext.empty() || ext == "*") return "";
    return ext;
}

bool acceptsAnything(const std::vector<FileDialog::Filter>& filters) {
    if (filters.empty()) return true;
    for (const auto& f : filters)
        for (const auto& p : f.patterns)
            if (extensionOf(p).empty()) return true;
    return false;
}

std::string ensureExtension(std::string path, const char* defaultExt) {
    if (path.empty() || !defaultExt || !*defaultExt) return path;
    std::string ext = defaultExt;
    if (ext[0] == '.') ext.erase(0, 1);
    size_t slash = path.find_last_of('/');
    size_t dot = path.find_last_of('.');
    const bool hasExtension = dot != std::string::npos && (slash == std::string::npos || dot > slash);
    if (!hasExtension) path += "." + ext;
    return path;
}

#if defined(__APPLE__)

std::string macDialog(bool save, const std::vector<FileDialog::Filter>& filters,
                      const char* defaultExt, const char* title) {
    std::string script;
    if (save) {
        std::string defaultName = "untitled";
        if (defaultExt && *defaultExt) defaultName += std::string(".") + (defaultExt[0] == '.' ? defaultExt + 1 : defaultExt);
        script = "POSIX path of (choose file name with prompt " + appleScriptString(title ? title : "Save") +
                 " default name " + appleScriptString(defaultName) + ")";
    }
    else {
        script = "POSIX path of (choose file with prompt " + appleScriptString(title ? title : "Open");
        if (!acceptsAnything(filters)) {
            script += " of type {";
            bool first = true;
            for (const auto& f : filters) {
                for (const auto& p : f.patterns) {
                    const std::string ext = extensionOf(p);
                    if (ext.empty()) continue;
                    if (!first) script += ", ";
                    script += appleScriptString(ext);
                    first = false;
                }
            }
            script += "}";
        }
        script += ")";
    }

    int code = -1;
    std::string result = runCommand("osascript -e " + shellQuote(script) + " 2>/dev/null", code);
    if (code != 0) return ""; // cancelled (exit code 1) or failed
    return save ? ensureExtension(result, defaultExt) : result;
}

#else // Linux and other POSIX desktops

std::string zenityDialog(bool save, const std::vector<FileDialog::Filter>& filters,
                         const char* defaultExt, const char* title) {
    std::string command = "zenity --file-selection --title=" + shellQuote(title ? title : (save ? "Save" : "Open"));
    if (save) {
        std::string defaultName = "untitled";
        if (defaultExt && *defaultExt) defaultName += std::string(".") + (defaultExt[0] == '.' ? defaultExt + 1 : defaultExt);
        command += " --save --confirm-overwrite --filename=" + shellQuote(defaultName);
    }
    for (const auto& f : filters) {
        std::string spec = f.name + " |";
        for (const auto& p : f.patterns) spec += " " + p;
        command += " --file-filter=" + shellQuote(spec);
    }
    command += " 2>/dev/null";

    int code = -1;
    std::string result = runCommand(command, code);
    if (code != 0 || result.empty()) return "";
    return save ? ensureExtension(result, defaultExt) : result;
}

std::string kdialogDialog(bool save, const std::vector<FileDialog::Filter>& filters,
                          const char* defaultExt, const char* title) {
    std::string filterSpec;
    for (const auto& f : filters) {
        if (!filterSpec.empty()) filterSpec += "\n";
        filterSpec += f.name + " (";
        for (size_t i = 0; i < f.patterns.size(); ++i) filterSpec += (i ? " " : "") + f.patterns[i];
        filterSpec += ")";
    }
    std::string command = std::string("kdialog ") + (save ? "--getsavefilename" : "--getopenfilename") +
                          " . " + shellQuote(filterSpec) + " --title " +
                          shellQuote(title ? title : (save ? "Save" : "Open")) + " 2>/dev/null";

    int code = -1;
    std::string result = runCommand(command, code);
    if (code != 0 || result.empty()) return "";
    return save ? ensureExtension(result, defaultExt) : result;
}

std::string linuxDialog(bool save, const std::vector<FileDialog::Filter>& filters,
                        const char* defaultExt, const char* title) {
    if (commandExists("zenity")) return zenityDialog(save, filters, defaultExt, title);
    if (commandExists("kdialog")) return kdialogDialog(save, filters, defaultExt, title);
    g_lastError = "No file dialog program was found. Install 'zenity' (GNOME) or 'kdialog' (KDE), "
                  "or drag and drop files onto the window to open them.";
    return "";
}

#endif

} // namespace

std::string FileDialog::openFile(const char* filter, const char* title) {
    g_lastError.clear();
    const auto filters = parseFilter(filter);
#if defined(__APPLE__)
    return macDialog(false, filters, nullptr, title);
#else
    return linuxDialog(false, filters, nullptr, title);
#endif
}

std::string FileDialog::saveFile(const char* filter, const char* defaultExt, const char* title) {
    g_lastError.clear();
    const auto filters = parseFilter(filter);
#if defined(__APPLE__)
    return macDialog(true, filters, defaultExt, title);
#else
    return linuxDialog(true, filters, defaultExt, title);
#endif
}

#endif

} // namespace Framenote
