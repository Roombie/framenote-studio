#pragma once

#include <string>
#include <utility>

namespace Framenote {

enum class DocumentOriginKind { Untitled, LocalFile, BrowserFile, BrowserStorage, Recovery };

// Portable document identity. Only a platform adapter interprets opaqueId.
struct DocumentOrigin {
    DocumentOriginKind kind = DocumentOriginKind::Untitled;
    std::string displayName;
    std::string opaqueId;

    bool isUntitled() const { return kind == DocumentOriginKind::Untitled; }

    static DocumentOrigin localFile(std::string path, std::string name = {}) {
        DocumentOrigin result;
        result.kind = DocumentOriginKind::LocalFile;
        result.displayName = std::move(name);
        result.opaqueId = std::move(path);
        return result;
    }
};

} // namespace Framenote
