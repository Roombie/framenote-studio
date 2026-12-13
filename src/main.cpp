#include <SDL3/SDL.h>
#include <imgui.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_sdlrenderer3.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "core/Version.h"
#include "io/Settings.h"
#include "ui/Theme.h"
#include "ui/MainWindow.h"
#include "ui/TabManager.h"
#include "ui/IconLoader.h"
#include "tools/ToolManager.h"
#include "platform/DesktopPlatformServices.h"

static constexpr int WINDOW_W = 1280;
static constexpr int WINDOW_H = 800;

int main(int argc, char* argv[]) {
    (void)argc; (void)argv;

    // Files given on the command line (double-click, "Open with", %F in the
    // .desktop entry) are opened once the editor is up.
    std::vector<std::string> filesToOpen;
    for (int i = 1; i < argc; ++i)
        if (argv[i] && argv[i][0] != '-') filesToOpen.emplace_back(argv[i]);

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    Framenote::DesktopPlatformServices platformServices;
    Framenote::PlatformServices::setCurrent(&platformServices);

    // Set the working directory to the folder that holds assets/ so relative
    // asset paths (icons, etc.) resolve regardless of how the app is launched:
    //   portable builds: next to the executable (macOS: Contents/Resources)
    //   installed Linux: <prefix>/share/framenote-studio
    {
        std::vector<std::filesystem::path> candidates;
        if (const char* basePath = SDL_GetBasePath()) {
            candidates.emplace_back(basePath);
            candidates.emplace_back(std::filesystem::path(basePath) / ".." / "share" / "framenote-studio");
        }
#if defined(FRAMENOTE_DATA_DIR)
        candidates.emplace_back(FRAMENOTE_DATA_DIR);
#endif
        for (const auto& candidate : candidates) {
            std::error_code ec;
            if (!std::filesystem::exists(candidate / "assets" / "icons" / "pencil_icon.png", ec))
                continue;
            std::filesystem::current_path(candidate, ec);
            if (!ec) break;
        }
    }

    SDL_Window* window = SDL_CreateWindow(
        FRAMENOTE_APP_TITLE,
        WINDOW_W, WINDOW_H,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY
    );
    if (!window) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    if (!renderer) {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_SetRenderVSync(renderer, 1);

    Framenote::Settings::instance().load();
    const Framenote::AppSettings& settings = Framenote::Settings::instance().values();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    // Window and dock layout persist in the user's preferences directory, so
    // installed (read-only) application folders work on every platform.
    static const std::string iniPath = Framenote::Settings::instance().imguiIniPath();
    io.IniFilename = iniPath.c_str();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;  // Enable docking

    float dpiScale = SDL_GetWindowDisplayScale(window);
    Framenote::Theme::setScale(dpiScale, settings.uiScale);
    Framenote::Theme::apply(settings.theme == "light" ? Framenote::ThemeMode::Light
                                                      : Framenote::ThemeMode::Dark);

    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    {
    // Load icons before TabManager so they can be passed in
    Framenote::ToolIcons icons;
    if (!icons.load(renderer))
        SDL_Log("Warning: some tool icons failed to load");

    Framenote::ToolManager toolManager;
    Framenote::TabManager  tabManager(renderer, &icons);
    Framenote::MainWindow  mainWindow(&tabManager, &toolManager);

    bool running      = true;
    bool pendingQuit  = false;
    bool showQuitDialog = false;

    if (!filesToOpen.empty()) {
        mainWindow.beginDropBatch();
        for (const auto& file : filesToOpen) mainWindow.addDroppedFile(file);
        mainWindow.finishDropBatch();
    }

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT) {
                pendingQuit = true;
            }

            if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
                event.window.windowID == SDL_GetWindowID(window)) {
                pendingQuit = true;
            }

            if (event.type == SDL_EVENT_DROP_BEGIN) {
                if (event.drop.windowID == 0 ||
                    event.drop.windowID == SDL_GetWindowID(window)) {
                    mainWindow.beginDropBatch();
                }
            }

            if (event.type == SDL_EVENT_DROP_FILE) {
                if (event.drop.windowID == 0 ||
                    event.drop.windowID == SDL_GetWindowID(window)) {
                    if (event.drop.data) {
                        mainWindow.addDroppedFile(event.drop.data);
                    }
                }
            }

            if (event.type == SDL_EVENT_DROP_COMPLETE) {
                if (event.drop.windowID == 0 ||
                    event.drop.windowID == SDL_GetWindowID(window)) {
                    mainWindow.finishDropBatch();
                }
            }
        }

        if (pendingQuit) {
            pendingQuit = false;
            if (tabManager.hasUnsavedTabs())
                showQuitDialog = true;
            else
                running = false;
        }

        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        // Tick the active tab's timeline for animation playback
        {
            static Uint64 lastTime = SDL_GetPerformanceCounter();
            Uint64 now = SDL_GetPerformanceCounter();
            float deltaTime = (float)(now - lastTime) / (float)SDL_GetPerformanceFrequency();
            lastTime = now;
            if (deltaTime > 0.1f) deltaTime = 0.1f;
            auto* tab = tabManager.activeTab();
            if (tab) {
                tab->timeline->tick(deltaTime);
                if (tab->previewTimeline)
                    tab->previewTimeline->tick(deltaTime * tab->previewSpeed);
            }
        }

        mainWindow.render();

        if (showQuitDialog)
            ImGui::OpenPopup("Quit##confirm");

        ImGui::SetNextWindowPos(
            ImGui::GetMainViewport()->GetCenter(),
            ImGuiCond_Always, {0.5f, 0.5f});
        if (ImGui::BeginPopupModal("Quit##confirm", nullptr,
                ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("You have unsaved changes.\nDo you want to save before quitting?");
            ImGui::Separator();
            if (ImGui::Button("Don't Save", {120, 0})) {
                running = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", {80, 0})) {
                showQuitDialog = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        ImGui::Render();

        if (Framenote::Theme::current() == Framenote::ThemeMode::Dark)
            SDL_SetRenderDrawColor(renderer, 20, 18, 16, 255);
        else
            SDL_SetRenderDrawColor(renderer, 248, 246, 240, 255);

        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
    }

    icons.destroy();
    Framenote::Settings::instance().save();
    } // Destroy document textures while the SDL renderer is still alive.

    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
