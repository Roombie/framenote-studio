#include "platform/PlatformServices.h"

#include <iostream>
#include <map>
#include <stdexcept>

using namespace Framenote;

namespace {
void check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }

class MemoryPlatform final : public PlatformServices, public IKeyValueStorage,
    public IFileService, public IClipboardService, public IShellService,
    public IClock, public ITaskScheduler, public ILifecycleService {
public:
    const PlatformCapabilities& capabilities() const override { return caps; }
    IKeyValueStorage& storage() override { return *this; }
    IFileService& files() override { return *this; }
    IClipboardService& clipboard() override { return *this; }
    IShellService& shell() override { return *this; }
    IClock& clock() override { return *this; }
    ITaskScheduler& tasks() override { return *this; }
    ILifecycleService& lifecycle() override { return *this; }

    void get(const std::string& key, ReadCallback callback) override {
        auto it=values.find(key); callback(it!=values.end(),it==values.end()?PlatformBytes{}:it->second,
                                           it==values.end()?"missing":"");
    }
    void put(const std::string& key, PlatformBytes data, Completion callback) override {
        values[key]=std::move(data); callback(true,{});
    }
    void erase(const std::string& key, Completion callback) override {
        values.erase(key); callback(true,{});
    }
    bool contains(const std::string& key) const override { return values.count(key)!=0; }

    void requestOpen(const FileRequest&, OpenCallback cb) override { cb(false,{},"cancelled"); }
    void requestSave(const FileRequest&, PlatformBytes, SaveCallback cb) override { cb(false,{},"cancelled"); }
    void chooseSaveDestination(const FileRequest&, SaveCallback cb) override { cb(false,{},"cancelled"); }
    void read(const std::string& id, OpenCallback cb) override {
        auto it=filesById.find(id); cb(it!=filesById.end(),{"name",id,it==filesById.end()?PlatformBytes{}:it->second},
                                      it==filesById.end()?"missing":"");
    }
    void write(const std::string& id, PlatformBytes data, Completion cb) override {
        filesById[id]=std::move(data); cb(true,{});
    }
    bool exists(const std::string& id) const override { return filesById.count(id)!=0; }
    void readText(TextCallback cb) override { cb(true,clipboardText,{}); }
    void writeText(std::string text, Completion cb) override { clipboardText=std::move(text);cb(true,{}); }
    void openExternalUrl(const std::string& url, Completion cb) override { lastUrl=url;cb(true,{}); }
    void revealResource(const std::string& id, Completion cb) override { lastReveal=id;cb(true,{}); }
    std::uint64_t monotonicMilliseconds() const override { return 42; }
    void post(Task task) override { task(); }
    void runBackground(Task task, Task completion) override { task();completion(); }
    LifecycleState state() const override { return LifecycleState::Active; }
    void requestQuit() override { quitRequested=true; }

    PlatformCapabilities caps;
    std::map<std::string,PlatformBytes> values,filesById;
    std::string clipboardText,lastUrl,lastReveal;
    bool quitRequested=false;
};
}

int main() {
    int passed=0,failed=0;
    auto run=[&](const char* name,auto test){try{test();++passed;std::cout<<"PASS "<<name<<'\n';}
        catch(const std::exception& e){++failed;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}};
    MemoryPlatform platform; PlatformServices::setCurrent(&platform);
    run("platform registry exposes selected host",[&]{check(PlatformServices::current()==&platform,"wrong host");});
    run("storage contract transports opaque bytes",[&]{
        platform.storage().put("settings",{0,1,0,2},[](bool ok,std::string){check(ok,"put failed");});
        platform.storage().get("settings",[](bool ok,PlatformBytes data,std::string){
            check(ok && data==PlatformBytes({0,1,0,2}),"byte round-trip failed");});
        check(platform.storage().contains("settings"),"contains failed");
        platform.storage().erase("settings",[](bool ok,std::string){check(ok,"erase failed");});
    });
    run("services use callbacks and opaque resource ids",[&]{
        platform.files().write("browser-handle",{7,8},[](bool ok,std::string){check(ok,"write failed");});
        platform.files().read("browser-handle",[](bool ok,FileResource file,std::string){
            check(ok && file.opaqueId=="browser-handle" && file.data.size()==2,"read failed");});
        platform.clipboard().writeText("pixel",[](bool ok,std::string){check(ok,"clipboard failed");});
        platform.shell().revealResource("opaque",[](bool ok,std::string){check(ok,"reveal failed");});
        check(platform.clock().monotonicMilliseconds()==42,"clock failed");
    });
    PlatformServices::setCurrent(nullptr);
    std::cout<<passed<<" passed, "<<failed<<" failed\n"; return failed?1:0;
}
