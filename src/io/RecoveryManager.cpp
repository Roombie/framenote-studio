#include "io/RecoveryManager.h"

#include "io/FileManager.h"
#include "io/AtomicFile.h"
#include "platform/PlatformServices.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <random>
#include <sstream>
#include "core/Frame.h"
#include "core/Thumbnail.h"
#include <cstdint>
using json = nlohmann::json;

namespace Framenote {

std::vector<uint32_t> RecoveryManager::buildThumbnail(
    const Document& doc,
    int& outWidth,
    int& outHeight
) {
    constexpr int ThumbSize = 32;

    outWidth = ThumbSize;
    outHeight = ThumbSize;

    if (doc.frameCount() <= 0)
        return std::vector<uint32_t>(ThumbSize * ThumbSize, 0x00000000);

    // Composite of all visible layers of the first frame.
    return buildDocumentThumbnail(doc, 0, ThumbSize);
}

RecoveryManager::RecoveryManager() {
    load();
}

std::string RecoveryManager::baseDir() const {
    if (auto* platform = PlatformServices::current())
        return platform->storage().nativePath(".");
    return ".";
}

std::string RecoveryManager::recoveryDir() const {
    std::filesystem::path dir = std::filesystem::path(baseDir()) / "recovery";
    std::filesystem::create_directories(dir);
    return dir.string();
}

std::string RecoveryManager::indexPath() const {
    return (std::filesystem::path(recoveryDir()) / "recovery_index.json").string();
}

std::string RecoveryManager::fileNameFromPath(const std::string& path) {
    std::filesystem::path p = std::filesystem::u8path(path);

    if (!p.filename().u8string().empty())
        return p.filename().u8string();

    return path;
}

std::string RecoveryManager::nowString() {
    auto now = std::chrono::system_clock::now();
    std::time_t nowTime = std::chrono::system_clock::to_time_t(now);

    std::tm localTime{};

#if defined(_WIN32)
    localtime_s(&localTime, &nowTime);
#else
    localtime_r(&nowTime, &localTime);
#endif

    std::ostringstream ss;
    ss << std::put_time(&localTime, "%Y-%m-%d %H:%M");

    return ss.str();
}

std::string RecoveryManager::makeId() {
    auto now = std::chrono::high_resolution_clock::now();
    auto ticks = now.time_since_epoch().count();

    static std::mt19937_64 rng{std::random_device{}()};
    uint64_t randomPart = rng();

    std::ostringstream ss;
    ss << std::hex << ticks << "_" << randomPart;

    return ss.str();
}

void RecoveryManager::load() {
    m_entries.clear();

    auto* platform = PlatformServices::current();
    constexpr const char* IndexKey = "recovery/recovery_index.json";
    if (!platform || !platform->storage().contains(IndexKey)) return;
    std::string contents; bool available = false;
    platform->storage().get(IndexKey, [&](bool ok, PlatformBytes data, std::string) {
        available = ok;
        if (ok) contents.assign(reinterpret_cast<const char*>(data.data()), data.size());
    });
    if (!available) return;

    try {
        json j = json::parse(contents);

        if (!j.contains("recoveries") || !j["recoveries"].is_array())
            return;

        for (const auto& item : j["recoveries"]) {
            if (!item.is_object())
                continue;

            RecoveryEntry entry;

            entry.id           = item.value("id", "");
            entry.recoveryPath = item.value("recoveryPath", "");
            entry.storageKey   = item.value("storageKey", "");
            if (entry.storageKey.empty() && !entry.id.empty())
                entry.storageKey = "recovery/" + entry.id + ".framenote";
            entry.displayName  = item.value("displayName", "");
            entry.sourcePath   = item.value("sourcePath", "");
            entry.savedAt      = item.value("savedAt", "");

            entry.canvasWidth  = item.value("canvasWidth", 0);
            entry.canvasHeight = item.value("canvasHeight", 0);
            entry.fps          = item.value("fps", 0);
            entry.frameCount   = item.value("frameCount", 0);

            entry.thumbnailWidth  = item.value("thumbnailWidth", 0);
            entry.thumbnailHeight = item.value("thumbnailHeight", 0);

            if (item.contains("thumbnailPixels") &&
                item["thumbnailPixels"].is_array()) {
                for (const auto& px : item["thumbnailPixels"]) {
                    if (px.is_number_unsigned()) {
                        uint64_t value = px.get<uint64_t>();

                        if (value <= 0xFFFFFFFFull) {
                            entry.thumbnailPixels.push_back(
                                static_cast<uint32_t>(value)
                            );
                        }
                    }
                    else if (px.is_number_integer()) {
                        int64_t value = px.get<int64_t>();

                        if (value >= 0 && value <= 0xFFFFFFFFll) {
                            entry.thumbnailPixels.push_back(
                                static_cast<uint32_t>(value)
                            );
                        }
                    }
                }
            }

            if (!entry.hasThumbnail()) {
                entry.thumbnailWidth = 0;
                entry.thumbnailHeight = 0;
                entry.thumbnailPixels.clear();
            }

            if (!entry.id.empty() && !entry.recoveryPath.empty())
                m_entries.push_back(entry);
        }

        pruneMissingFiles();
    }
    catch (...) {
        m_entries.clear();
    }
}

void RecoveryManager::save() const {
    json j;
    j["recoveries"] = json::array();

    for (const auto& entry : m_entries) {
        json item = {
            {"id", entry.id},
            {"recoveryPath", entry.recoveryPath},
            {"storageKey", entry.storageKey},
            {"displayName", entry.displayName},
            {"sourcePath", entry.sourcePath},
            {"savedAt", entry.savedAt},
            {"canvasWidth", entry.canvasWidth},
            {"canvasHeight", entry.canvasHeight},
            {"fps", entry.fps},
            {"frameCount", entry.frameCount}
        };

        if (entry.hasThumbnail()) {
            item["thumbnailWidth"] = entry.thumbnailWidth;
            item["thumbnailHeight"] = entry.thumbnailHeight;
            item["thumbnailPixels"] = json::array();

            for (uint32_t px : entry.thumbnailPixels) {
                item["thumbnailPixels"].push_back(px);
            }
        }

        j["recoveries"].push_back(item);
    }

    if (auto* platform = PlatformServices::current()) {
        const std::string text = j.dump(2);
        platform->storage().put("recovery/recovery_index.json",
            PlatformBytes(text.begin(), text.end()), [](bool, std::string) {});
    }
}

bool RecoveryManager::autosave(DocumentTab& tab, std::string& outError) {
    if (!tab.document)
        return false;

    if (!tab.document->isDirty())
        return false;

    if (tab.recoveryId.empty())
        tab.recoveryId = makeId();

    auto* platform = PlatformServices::current();
    if (!platform) { outError = "No recovery storage service is available"; return false; }
    const std::string storageKey = "recovery/" + tab.recoveryId + ".framenote";
    FileManager::Bytes bytes;
    if (!FileManager::serialize(*tab.document, bytes, outError))
        return false;
    bool stored = false;
    platform->storage().put(storageKey, std::move(bytes),
        [&](bool ok, std::string error) { stored = ok; if (!ok) outError = std::move(error); });
    if (!stored) return false;
    tab.recoveryPath = platform->storage().nativePath(storageKey);
    if (tab.recoveryPath.empty()) tab.recoveryPath = storageKey;

    RecoveryEntry entry;

    entry.id = tab.recoveryId;
    entry.recoveryPath = tab.recoveryPath;
    entry.storageKey = storageKey;
    entry.displayName = tab.name.empty() ? "untitled" : tab.name;
    entry.sourcePath = tab.document->filePath();
    entry.savedAt = nowString();

    entry.canvasWidth  = tab.document->canvasSize().width;
    entry.canvasHeight = tab.document->canvasSize().height;
    entry.fps          = tab.document->fps();
    entry.frameCount   = tab.document->frameCount();
    entry.thumbnailPixels = buildThumbnail(
        *tab.document,
        entry.thumbnailWidth,
        entry.thumbnailHeight
    );

    upsertEntry(entry);
    save();

    return true;
}

std::unique_ptr<Document> RecoveryManager::loadDocument(const RecoveryEntry& entry,
                                                        std::string& outError) const {
    auto* platform = PlatformServices::current();
    if (!platform) { outError = "No recovery storage service is available"; return nullptr; }
    const std::string key = entry.storageKey.empty()
        ? "recovery/" + entry.id + ".framenote" : entry.storageKey;
    PlatformBytes bytes; bool loaded = false;
    platform->storage().get(key, [&](bool ok, PlatformBytes data, std::string error) {
        loaded = ok; bytes = std::move(data); if (!ok) outError = std::move(error);
    });
    if (!loaded) return nullptr;
    DocumentOrigin origin;
    origin.kind = DocumentOriginKind::Recovery;
    origin.displayName = entry.displayName;
    origin.opaqueId = key;
    return FileManager::deserialize(bytes, outError, nullptr, std::move(origin));
}

void RecoveryManager::upsertEntry(const RecoveryEntry& entry) {
    auto it = std::find_if(
        m_entries.begin(),
        m_entries.end(),
        [&entry](const RecoveryEntry& existing) {
            return existing.id == entry.id;
        }
    );

    if (it != m_entries.end()) {
        *it = entry;
    }
    else {
        m_entries.push_back(entry);
    }

    std::stable_sort(
        m_entries.begin(),
        m_entries.end(),
        [](const RecoveryEntry& a, const RecoveryEntry& b) {
            return a.savedAt > b.savedAt;
        }
    );
}

void RecoveryManager::remove(const std::string& id) {
    auto it = std::find_if(
        m_entries.begin(),
        m_entries.end(),
        [&id](const RecoveryEntry& entry) {
            return entry.id == id;
        }
    );

    if (it != m_entries.end()) {
        if (auto* platform = PlatformServices::current()) {
            const std::string key = it->storageKey.empty()
                ? "recovery/" + it->id + ".framenote" : it->storageKey;
            platform->storage().erase(key, [](bool, std::string) {});
        }

        m_entries.erase(it);
        save();
    }
}

void RecoveryManager::clearAll() {
    for (const auto& entry : m_entries) {
        if (auto* platform = PlatformServices::current()) {
            const std::string key = entry.storageKey.empty()
                ? "recovery/" + entry.id + ".framenote" : entry.storageKey;
            platform->storage().erase(key, [](bool, std::string) {});
        }
    }

    m_entries.clear();
    save();
}

void RecoveryManager::clearForRecoveryId(const std::string& id) {
    if (!id.empty())
        remove(id);
}

void RecoveryManager::clearForSourcePath(const std::string& sourcePath) {
    if (sourcePath.empty())
        return;

    std::vector<std::string> idsToRemove;

    for (const auto& entry : m_entries) {
        if (entry.sourcePath == sourcePath)
            idsToRemove.push_back(entry.id);
    }

    for (const auto& id : idsToRemove)
        remove(id);
}

void RecoveryManager::pruneMissingFiles() {
    bool changed = false;

    m_entries.erase(
        std::remove_if(
            m_entries.begin(),
            m_entries.end(),
            [&changed](const RecoveryEntry& entry) {
                if (entry.id.empty())
                    return true;
                auto* platform = PlatformServices::current();
                const std::string key = entry.storageKey.empty()
                    ? "recovery/" + entry.id + ".framenote" : entry.storageKey;
                if (!platform || !platform->storage().contains(key)) {
                    changed = true;
                    return true;
                }

                return false;
            }
        ),
        m_entries.end()
    );

    if (changed)
        save();
}

} // namespace Framenote
