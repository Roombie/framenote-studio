#include "platform/DesktopPlatformServices.h"

#include "io/AtomicFile.h"
#include "io/FileDialog.h"

#include <SDL3/SDL.h>
#include <fstream>
#include <iterator>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#endif

namespace Framenote {
namespace {

PlatformBytes readBytes(const std::filesystem::path& path, std::string& error) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) { error = "Cannot open: " + path.string(); return {}; }
    const auto length = file.tellg();
    if (length < 0) { error = "Cannot determine file size"; return {}; }
    file.seekg(0, std::ios::beg);
    PlatformBytes data(static_cast<std::size_t>(length));
    if (length > 0 && !file.read(reinterpret_cast<char*>(data.data()), length)) {
        error = "Failed to read: " + path.string(); return {};
    }
    return data;
}

std::string fileName(const std::string& path) {
    try { return std::filesystem::u8path(path).filename().u8string(); }
    catch (...) { return path; }
}

} // namespace

DesktopPlatformServices::DesktopPlatformServices() {
    char* pref = SDL_GetPrefPath("Roombie", "FramenoteStudio");
    m_preferencesRoot = pref ? std::filesystem::u8path(pref) : std::filesystem::path(".");
    if (pref) SDL_free(pref);
    std::error_code ec;
    std::filesystem::create_directories(m_preferencesRoot, ec);
    m_capabilities.persistentFileHandles = true;
    m_capabilities.revealInFileManager = true;
    m_capabilities.systemFileAssociations = true;
    m_capabilities.unrestrictedClipboard = true;
    m_capabilities.detachedWindows = true;
}

DesktopPlatformServices::~DesktopPlatformServices() {
    if (PlatformServices::current() == this) PlatformServices::setCurrent(nullptr);
}

std::filesystem::path DesktopPlatformServices::storagePath(const std::string& key) const {
    const std::filesystem::path relative = std::filesystem::u8path(key).lexically_normal();
    if (relative.empty() || relative.is_absolute()) return {};
    for (const auto& part : relative)
        if (part == "..") return {};
    return m_preferencesRoot / relative;
}

void DesktopPlatformServices::get(const std::string& key, IKeyValueStorage::ReadCallback callback) {
    std::string error; const auto path = storagePath(key);
    if (path.empty()) { callback(false, {}, "Invalid storage key"); return; }
    auto data = readBytes(path, error);
    callback(error.empty(), std::move(data), std::move(error));
}

void DesktopPlatformServices::put(const std::string& key, PlatformBytes data, Completion callback) {
    const auto path = storagePath(key);
    if (path.empty()) { callback(false, "Invalid storage key"); return; }
    std::error_code ec; std::filesystem::create_directories(path.parent_path(), ec);
    std::string error;
    const bool ok = writeAtomicText(path.u8string(),
        std::string(reinterpret_cast<const char*>(data.data()), data.size()), error);
    callback(ok, std::move(error));
}

void DesktopPlatformServices::erase(const std::string& key, Completion callback) {
    const auto path = storagePath(key);
    if (path.empty()) { callback(false, "Invalid storage key"); return; }
    std::error_code ec; std::filesystem::remove(path, ec);
    callback(!ec, ec ? ec.message() : std::string{});
}

bool DesktopPlatformServices::contains(const std::string& key) const {
    std::error_code ec; const auto path = storagePath(key);
    return !path.empty() && std::filesystem::exists(path, ec);
}

std::string DesktopPlatformServices::nativePath(const std::string& key) const {
    const auto path = storagePath(key); return path.empty() ? std::string{} : path.string();
}

void DesktopPlatformServices::requestOpen(const FileRequest& request, IFileService::OpenCallback callback) {
    const std::string path = FileDialog::openFile(request.filter.c_str(), request.title.c_str());
    if (path.empty()) { callback(false, {}, FileDialog::takeLastError()); return; }
    read(path, std::move(callback));
}

void DesktopPlatformServices::requestSave(const FileRequest& request, PlatformBytes data,
                                          IFileService::SaveCallback callback) {
    const std::string path = FileDialog::saveFile(request.filter.c_str(),
        request.defaultExtension.c_str(), request.title.c_str());
    if (path.empty()) { callback(false, {}, FileDialog::takeLastError()); return; }
    write(path, std::move(data), [path, callback=std::move(callback)](bool ok, std::string error) mutable {
        callback(ok, path, std::move(error));
    });
}

void DesktopPlatformServices::chooseSaveDestination(const FileRequest& request,
                                                     IFileService::SaveCallback callback) {
    const std::string path = FileDialog::saveFile(request.filter.c_str(),
        request.defaultExtension.c_str(), request.title.c_str());
    callback(!path.empty(), path, path.empty() ? FileDialog::takeLastError() : std::string{});
}

void DesktopPlatformServices::read(const std::string& opaqueId, IFileService::OpenCallback callback) {
    std::string error; auto data = readBytes(std::filesystem::u8path(opaqueId), error);
    callback(error.empty(), {fileName(opaqueId), opaqueId, std::move(data)}, std::move(error));
}

void DesktopPlatformServices::write(const std::string& opaqueId, PlatformBytes data,
                                    Completion callback) {
    std::string error;
    const bool ok = writeAtomicText(opaqueId,
        std::string(reinterpret_cast<const char*>(data.data()), data.size()), error);
    callback(ok, std::move(error));
}

bool DesktopPlatformServices::exists(const std::string& opaqueId) const {
    std::error_code ec; return std::filesystem::exists(std::filesystem::u8path(opaqueId), ec);
}

void DesktopPlatformServices::readText(IClipboardService::TextCallback callback) {
    char* text = SDL_GetClipboardText();
    if (!text) { callback(false, {}, SDL_GetError()); return; }
    std::string copy(text); SDL_free(text); callback(true, std::move(copy), {});
}

void DesktopPlatformServices::writeText(std::string text, Completion callback) {
    const bool ok = SDL_SetClipboardText(text.c_str()); callback(ok, ok ? "" : SDL_GetError());
}

void DesktopPlatformServices::openExternalUrl(const std::string& url, Completion callback) {
    const bool ok = SDL_OpenURL(url.c_str()); callback(ok, ok ? "" : SDL_GetError());
}

void DesktopPlatformServices::revealResource(const std::string& opaqueId, Completion callback) {
#if defined(_WIN32)
    const auto path = std::filesystem::u8path(opaqueId);
    PIDLIST_ABSOLUTE item = ILCreateFromPathW(path.c_str());
    if (!item) { callback(false, "Cannot resolve file for Explorer"); return; }
    const HRESULT result = SHOpenFolderAndSelectItems(item, 0, nullptr, 0);
    ILFree(item); callback(SUCCEEDED(result), SUCCEEDED(result) ? "" : "Explorer could not reveal the file");
#else
    const auto parent = std::filesystem::u8path(opaqueId).parent_path();
    const bool ok = SDL_OpenURL((std::string("file://") + parent.string()).c_str());
    callback(ok, ok ? "" : SDL_GetError());
#endif
}

std::uint64_t DesktopPlatformServices::monotonicMilliseconds() const { return SDL_GetTicks(); }
void DesktopPlatformServices::post(ITaskScheduler::Task task) { if (task) task(); }
void DesktopPlatformServices::runBackground(ITaskScheduler::Task task,
                                            ITaskScheduler::Task completion) {
    // Synchronous baseline preserves main-thread document ownership. A queued
    // worker implementation can replace this without changing callers.
    if (task) task(); if (completion) completion();
}

void DesktopPlatformServices::requestQuit() {
    m_lifecycle = LifecycleState::Terminating;
    SDL_Event event{}; event.type = SDL_EVENT_QUIT; SDL_PushEvent(&event);
}

} // namespace Framenote
