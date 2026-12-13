#pragma once

#include "core/DocumentTab.h"

#include <string>
#include <cstdint>
#include <vector>

namespace Framenote {

struct RecoveryEntry {
    std::string id;
    std::string recoveryPath;
    std::string storageKey;
    std::string displayName;
    std::string sourcePath;
    std::string savedAt;

    int canvasWidth  = 0;
    int canvasHeight = 0;
    int fps          = 0;
    int frameCount   = 0;

    int thumbnailWidth  = 0;
    int thumbnailHeight = 0;
    std::vector<uint32_t> thumbnailPixels;

    bool hasThumbnail() const {
        return thumbnailWidth > 0 &&
               thumbnailHeight > 0 &&
               thumbnailPixels.size() ==
                   static_cast<size_t>(thumbnailWidth * thumbnailHeight);
    }
};

class RecoveryManager {
public:
    RecoveryManager();

    void load();
    void save() const;

    bool autosave(DocumentTab& tab, std::string& outError);
    std::unique_ptr<Document> loadDocument(const RecoveryEntry& entry,
                                           std::string& outError) const;

    void remove(const std::string& id);
    void clearAll();
    void clearForRecoveryId(const std::string& id);
    void clearForSourcePath(const std::string& sourcePath);

    const std::vector<RecoveryEntry>& entries() const {
        return m_entries;
    }

    bool hasEntries() const {
        return !m_entries.empty();
    }

private:
    std::string baseDir() const;
    std::string recoveryDir() const;
    std::string indexPath() const;

    static std::string nowString();
    static std::string makeId();
    static std::string fileNameFromPath(const std::string& path);

    void upsertEntry(const RecoveryEntry& entry);
    void pruneMissingFiles();

    std::vector<RecoveryEntry> m_entries;

    static std::vector<uint32_t> buildThumbnail(
        const Document& doc,
        int& outWidth,
        int& outHeight
    );
};

} // namespace Framenote
