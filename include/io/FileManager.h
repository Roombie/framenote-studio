#pragma once

#include <string>
#include <memory>
#include <vector>
#include <cstdint>

#include "core/Document.h"

namespace Framenote {

// Handles reading and writing .framenote files.
// Format: JSON manifest + PNG cel data (Base64).
//
// Versioning rules:
//  - "version" is the format the file was written in.
//  - "minReader" is the oldest format a reader must understand to open the
//    file safely. Writers bump it only when a change is not backward compatible.
//  - A reader accepts a file when minReader <= FORMAT_VERSION. If version is
//    newer than FORMAT_VERSION the file still loads, unknown fields are ignored,
//    and a warning is reported because saving will rewrite it as FORMAT_VERSION.
//  - Files older than OLDEST_SUPPORTED_VERSION are rejected.
//
// Version history:
//  1  canvas, fps, palette, frames[].pixels (one layer)
//  2  layers[], activeLayer, frames[].cels[].pixels, frames[].hold, playback{}
class FileManager {
public:
    using Bytes = std::vector<std::uint8_t>;

    // Portable project codec: no filesystem or desktop API calls.
    static std::unique_ptr<Document> deserialize(
        const Bytes& data,
        std::string& outError,
        std::string* outWarning = nullptr,
        DocumentOrigin origin = {}
    );
    static bool serialize(const Document& doc, Bytes& outData, std::string& outError);

    // Desktop compatibility adapter. New frontends should transport bytes and
    // call serialize/deserialize directly.
    // Returns nullptr on failure, sets outError. Sets outWarning (if given)
    // when the file loaded in compatibility mode.
    static std::unique_ptr<Document> load(const std::string& path,
                                          std::string& outError,
                                          std::string* outWarning = nullptr);

    // Returns false on failure, sets outError.
    static bool save(const Document& doc,
                     const std::string& path,
                     std::string& outError);

    // Imports a PNG as a new unsaved one-frame document.
    static std::unique_ptr<Document> loadPngAsDocument(
        const std::string& path,
        std::string& outError
    );

    // Imports multiple PNG files as one unsaved animation document.
    // Files are sorted by filename before importing.
    static std::unique_ptr<Document> loadPngSequenceAsDocument(
        const std::vector<std::string>& paths,
        int fps,
        std::string& outError
    );

    static constexpr const char* FILE_EXTENSION          = ".framenote";
    static constexpr int         FORMAT_VERSION          = 2; // version written
    static constexpr int         MIN_READER_VERSION      = 2; // declared in files we write
    static constexpr int         OLDEST_SUPPORTED_VERSION = 1; // oldest file we read
};

} // namespace Framenote
