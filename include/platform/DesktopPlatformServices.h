#pragma once

#include "platform/PlatformServices.h"

#include <filesystem>

namespace Framenote {

class DesktopPlatformServices final : public PlatformServices,
    private IKeyValueStorage, private IFileService, private IClipboardService,
    private IShellService, private IClock, private ITaskScheduler,
    private ILifecycleService {
public:
    DesktopPlatformServices();
    ~DesktopPlatformServices() override;

    const PlatformCapabilities& capabilities() const override { return m_capabilities; }
    IKeyValueStorage& storage() override { return *this; }
    IFileService& files() override { return *this; }
    IClipboardService& clipboard() override { return *this; }
    IShellService& shell() override { return *this; }
    IClock& clock() override { return *this; }
    ITaskScheduler& tasks() override { return *this; }
    ILifecycleService& lifecycle() override { return *this; }

private:
    void get(const std::string& key, IKeyValueStorage::ReadCallback callback) override;
    void put(const std::string& key, PlatformBytes data, Completion callback) override;
    void erase(const std::string& key, Completion callback) override;
    bool contains(const std::string& key) const override;
    std::string nativePath(const std::string& key) const override;

    void requestOpen(const FileRequest&, IFileService::OpenCallback) override;
    void requestSave(const FileRequest&, PlatformBytes, IFileService::SaveCallback) override;
    void chooseSaveDestination(const FileRequest&, IFileService::SaveCallback) override;
    void read(const std::string& opaqueId, IFileService::OpenCallback callback) override;
    void write(const std::string& opaqueId, PlatformBytes data, Completion callback) override;
    bool exists(const std::string& opaqueId) const override;

    void readText(IClipboardService::TextCallback callback) override;
    void writeText(std::string text, Completion callback) override;
    void openExternalUrl(const std::string& url, Completion callback) override;
    void revealResource(const std::string& opaqueId, Completion callback) override;
    std::uint64_t monotonicMilliseconds() const override;
    void post(ITaskScheduler::Task task) override;
    void runBackground(ITaskScheduler::Task task, ITaskScheduler::Task completion) override;
    LifecycleState state() const override { return m_lifecycle; }
    void requestQuit() override;

    std::filesystem::path storagePath(const std::string& key) const;
    PlatformCapabilities m_capabilities;
    std::filesystem::path m_preferencesRoot;
    LifecycleState m_lifecycle = LifecycleState::Active;
};

} // namespace Framenote
