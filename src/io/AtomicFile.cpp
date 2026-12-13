#include "io/AtomicFile.h"
#include <filesystem>
#include <fstream>
#include <atomic>
#include <chrono>
#include <system_error>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace Framenote {
bool writeAtomicText(const std::string& path, const std::string& text, std::string& error) {
    namespace fs = std::filesystem;
    error.clear();
    if (path.empty()) { error = "No output path provided."; return false; }
    static std::atomic<unsigned long long> sequence{0};
    fs::path temporary;
    auto cleanup = [&]() { std::error_code ignored; if (!temporary.empty()) fs::remove(temporary, ignored); };
    try {
        fs::path target = fs::u8path(path);
        temporary = target;
        temporary += ".tmp." + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())
                   + "." + std::to_string(sequence++);
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file) { error = "Cannot open temporary file for writing: " + path; cleanup(); return false; }
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
        file.flush();
        const bool flushed = file.good();
        file.close();
        if (!flushed || file.fail()) {
            error = "Failed while writing or closing file: " + path;
            cleanup(); return false;
        }
#if defined(_WIN32)
        // CRT rename cannot replace an existing file on Windows.
        if (!MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            error = "Failed to finalize save: " + std::system_category().message(GetLastError());
            cleanup(); return false;
        }
#else
        std::error_code ec;
        fs::rename(temporary, target, ec);
        if (ec) { error = "Failed to finalize save: " + ec.message(); cleanup(); return false; }
#endif
        return true;
    } catch (const std::exception& e) {
        error = std::string("Failed to save file: ") + e.what();
        cleanup(); return false;
    }
}
}
