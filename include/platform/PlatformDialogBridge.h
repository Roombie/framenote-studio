#pragma once

#include "platform/PlatformServices.h"

namespace Framenote {

inline std::string& platformDialogErrorStorage() {
    static std::string error;
    return error;
}

inline std::string takePlatformDialogError() {
    std::string error = std::move(platformDialogErrorStorage());
    platformDialogErrorStorage().clear();
    return error;
}

inline std::string copyLegacyFilter(const char* filter) {
    std::string result;
    if (!filter) return result;
    const char* p = filter;
    while (*p) {
        const std::string name = p; p += name.size() + 1;
        if (!*p) break;
        const std::string patterns = p; p += patterns.size() + 1;
        result.append(name); result.push_back('\0');
        result.append(patterns); result.push_back('\0');
    }
    result.push_back('\0');
    return result;
}

// Transitional helpers for the current immediate-mode desktop frontend.
// Portable/new frontends should use the callback APIs directly.
inline std::string chooseOpenPath(const char* filter, const std::string& title) {
    auto* platform = PlatformServices::current();
    if (!platform) return {};
    std::string path;
    platform->files().requestOpen({title, copyLegacyFilter(filter), {}},
        [&](bool ok, FileResource resource, std::string error) {
            if (ok) path = std::move(resource.opaqueId);
            else platformDialogErrorStorage() = std::move(error);
        });
    return path;
}

inline std::string chooseSavePath(const char* filter,
                                  const std::string& extension,
                                  const std::string& title) {
    auto* platform = PlatformServices::current();
    if (!platform) return {};
    std::string path;
    platform->files().chooseSaveDestination({title, copyLegacyFilter(filter), extension},
        [&](bool ok, std::string opaqueId, std::string error) {
            if (ok) path = std::move(opaqueId);
            else platformDialogErrorStorage() = std::move(error);
        });
    return path;
}

} // namespace Framenote
