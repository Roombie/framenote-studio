#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Framenote {

using PlatformBytes = std::vector<std::uint8_t>;
using Completion = std::function<void(bool, std::string)>;

struct PlatformCapabilities {
    bool persistentFileHandles = false;
    bool revealInFileManager = false;
    bool systemFileAssociations = false;
    bool unrestrictedClipboard = false;
    bool detachedWindows = false;
    bool nativeMenuBar = false;
    bool touchInput = false;
    bool penPressure = false;
};

class IKeyValueStorage {
public:
    using ReadCallback = std::function<void(bool, PlatformBytes, std::string)>;
    virtual ~IKeyValueStorage() = default;
    virtual void get(const std::string& key, ReadCallback callback) = 0;
    virtual void put(const std::string& key, PlatformBytes data, Completion callback) = 0;
    virtual void erase(const std::string& key, Completion callback) = 0;
    virtual bool contains(const std::string& key) const = 0;
    // Optional desktop bridge for libraries that still require a native path.
    virtual std::string nativePath(const std::string& key) const { (void)key; return {}; }
};

struct FileRequest {
    std::string title;
    std::string filter;
    std::string defaultExtension;
};

struct FileResource {
    std::string displayName;
    std::string opaqueId;
    PlatformBytes data;
};

class IFileService {
public:
    using OpenCallback = std::function<void(bool, FileResource, std::string)>;
    using SaveCallback = std::function<void(bool, std::string, std::string)>;
    virtual ~IFileService() = default;
    virtual void requestOpen(const FileRequest& request, OpenCallback callback) = 0;
    virtual void requestSave(const FileRequest& request, PlatformBytes data,
                             SaveCallback callback) = 0;
    virtual void chooseSaveDestination(const FileRequest& request,
                                       SaveCallback callback) = 0;
    virtual void read(const std::string& opaqueId, OpenCallback callback) = 0;
    virtual void write(const std::string& opaqueId, PlatformBytes data,
                       Completion callback) = 0;
    virtual bool exists(const std::string& opaqueId) const = 0;
};

class IClipboardService {
public:
    using TextCallback = std::function<void(bool, std::string, std::string)>;
    virtual ~IClipboardService() = default;
    virtual void readText(TextCallback callback) = 0;
    virtual void writeText(std::string text, Completion callback) = 0;
};

class IShellService {
public:
    virtual ~IShellService() = default;
    virtual void openExternalUrl(const std::string& url, Completion callback) = 0;
    virtual void revealResource(const std::string& opaqueId, Completion callback) = 0;
};

class IClock {
public:
    virtual ~IClock() = default;
    virtual std::uint64_t monotonicMilliseconds() const = 0;
};

class ITaskScheduler {
public:
    using Task = std::function<void()>;
    virtual ~ITaskScheduler() = default;
    virtual void post(Task task) = 0;
    virtual void runBackground(Task task, Task completion) = 0;
};

enum class LifecycleState { Active, Background, Suspended, Terminating };
class ILifecycleService {
public:
    virtual ~ILifecycleService() = default;
    virtual LifecycleState state() const = 0;
    virtual void requestQuit() = 0;
};

class PlatformServices {
public:
    virtual ~PlatformServices() = default;
    virtual const PlatformCapabilities& capabilities() const = 0;
    virtual IKeyValueStorage& storage() = 0;
    virtual IFileService& files() = 0;
    virtual IClipboardService& clipboard() = 0;
    virtual IShellService& shell() = 0;
    virtual IClock& clock() = 0;
    virtual ITaskScheduler& tasks() = 0;
    virtual ILifecycleService& lifecycle() = 0;

    static PlatformServices* current();
    static void setCurrent(PlatformServices* services);
};

} // namespace Framenote
