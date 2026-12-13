#include "ui/MainWindow.h"

#include "core/Frame.h"
#include "core/History.h"
#include "core/Version.h"
#include "tools/EditorActions.h"
#include "io/FileDialog.h"
#include "io/FileManager.h"
#include "io/Settings.h"
#include "ui/ModalUtils.h"
#include "ui/Theme.h"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace Framenote {

static const char* FILTER_FRAMENOTE =
    "Framenote Files\0*.framenote\0All Files\0*.*\0";

static std::string toLowerCopy(std::string s) {
    std::transform(
        s.begin(),
        s.end(),
        s.begin(),
        [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        }
    );

    return s;
}

static std::string pathFilename(const std::string& path) {
    try {
        return std::filesystem::u8path(path).filename().u8string();
    }
    catch (...) {
        size_t slash = path.find_last_of("/\\");
        return slash == std::string::npos ? path : path.substr(slash + 1);
    }
}

static std::string pathExtensionLower(const std::string& path) {
    try {
        return toLowerCopy(std::filesystem::u8path(path).extension().u8string());
    }
    catch (...) {
        std::string name = pathFilename(path);
        size_t dot = name.find_last_of('.');

        if (dot == std::string::npos)
            return "";

        return toLowerCopy(name.substr(dot));
    }
}

static bool endsWithIgnoreCase(
    const std::string& value,
    const std::string& suffix
) {
    if (value.size() < suffix.size())
        return false;

    std::string tail = value.substr(value.size() - suffix.size());

    return toLowerCopy(tail) == toLowerCopy(suffix);
}

static std::string normalizeFramenotePath(std::string path) {
    const std::string ext = ".framenote";
    const std::string doubleExt = ".framenote.framenote";

    while (endsWithIgnoreCase(path, doubleExt)) {
        path.erase(path.size() - ext.size());
    }

    if (!endsWithIgnoreCase(path, ext)) {
        path += ext;
    }

    return path;
}

static std::string parentFolderName(const std::string& path) {
    try {
        std::string parent =
            std::filesystem::u8path(path).parent_path().filename().u8string();

        if (!parent.empty())
            return parent;
    }
    catch (...) {
    }

    return "Imported PNG Sequence";
}

static std::string joinImportErrors(const std::vector<std::string>& errors) {
    std::ostringstream oss;

    for (const auto& err : errors) {
        oss << "- " << err << "\n";
    }

    return oss.str();
}

static void applyHistoryEntry(DocumentTab* tab, HistoryEntry& entry) {
    const auto oldSize = tab->document->canvasSize();
    int focus = History::restore(*tab->document, entry);
    const auto size = tab->document->canvasSize();
    if (size.width != oldSize.width || size.height != oldSize.height)
        tab->renderer->resize(size.width, size.height);
    tab->timeline->pause();
    tab->timeline->setFrameCount(tab->document->frameCount());
    tab->timeline->setCurrentFrame(focus);
    if (tab->selection) tab->selection->resize(size.width, size.height);
    tab->hasFloating = false;
    tab->floatingSource = FloatingSource::None;
    tab->floatCanvasErased = false;
    tab->floatPixels.clear();
    tab->floatW = tab->floatH = 0;
    tab->canvasStrokeActive = false;
    tab->canvasStrokeFrameIndex = -1;
    tab->canvasToolDragArmed = false;
    tab->ctrlDragActive = tab->ctrlDragLifted = false;
}

MainWindow::MainWindow(TabManager* tabManager, ToolManager* toolManager)
    : m_tabManager(tabManager)
    , m_toolManager(toolManager)
{}

void MainWindow::showError(const std::string& msg) {
    m_errorMsg = msg;
    m_showErrorDialog = true;
}

void MainWindow::showInfo(const std::string& msg) {
    m_infoMsg = msg;
    m_showInfoDialog = true;
}

void MainWindow::renderInfoDialog() {
    if (m_showInfoDialog) {
        ImGui::OpenPopup("Notice##infoDlg");
        m_showInfoDialog = false;
    }

    ModalUtils::centerNextWindowOnAppearing();

    ImGui::SetNextWindowSizeConstraints({320, 0}, {600, 400});

    if (ImGui::BeginPopupModal(
            "Notice##infoDlg",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize)) {

        ModalUtils::keepCurrentWindowInsideMainViewport();

        ImGui::TextWrapped("%s", m_infoMsg.c_str());

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Button("OK", {100, 0})) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

bool MainWindow::openFramenoteFile(const std::string& path, std::string& outError) {
    std::string warning;
    auto doc = FileManager::load(path, outError, &warning);

    if (!doc)
        return false;

    m_tabManager->openDocument(std::move(doc), pathFilename(path), path);

    if (auto* opened = m_tabManager->activeTab())
        m_tabManager->recordRecentFile(path, *opened->document);

    if (!warning.empty())
        showInfo(warning);

    return true;
}

void MainWindow::pushFullHistory(DocumentTab* tab) {
    if (!tab)
        return;

    commitFloatingPixels(*tab, *m_toolManager);
    tab->timeline->pause();
    tab->history->push(History::captureDocument(*tab->document, tab->timeline->currentFrame()));
}

void MainWindow::renderErrorDialog() {
    if (m_showErrorDialog) {
        ImGui::OpenPopup("Error##errDlg");
        m_showErrorDialog = false;
    }

    ModalUtils::centerNextWindowOnAppearing();

    ImGui::SetNextWindowSizeConstraints({320, 0}, {600, 400});

    if (ImGui::BeginPopupModal(
            "Error##errDlg",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize)) {

        ModalUtils::keepCurrentWindowInsideMainViewport();

        ImGui::TextWrapped("%s", m_errorMsg.c_str());

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Button("OK", {100, 0})) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

bool MainWindow::doSave(DocumentTab* tab, const std::string& path) {
    if (!tab || path.empty())
        return false;

    commitFloatingPixels(*tab, *m_toolManager);
    std::string finalPath = normalizeFramenotePath(path);

    std::string err;

    if (FileManager::save(*tab->document, finalPath, err)) {
        tab->document->setFilePath(finalPath);
        tab->document->clearDirty();
        tab->name = pathFilename(finalPath);

        m_statusMsg = "Project saved!";

        m_tabManager->recordRecentFile(finalPath, *tab->document);
        if (m_tabManager->activeTab() == tab) m_tabManager->clearRecoveryForActiveTab();

        return true;
    }

    showError("Save failed:\n" + err);
    return false;
}

void MainWindow::render() {
    // Layout changes must happen before any window of this frame is submitted.
    m_tabManager->applyPendingLayout();

    // Native dialogs are synchronous; a missing backend (Linux without zenity
    // or kdialog) is reported here so every call site stays simple.
    {
        const std::string dialogError = FileDialog::takeLastError();
        if (!dialogError.empty())
            showError(dialogError);
    }

    renderMenuBar();

    m_tabManager->render(*m_toolManager);
    m_tabManager->autosaveDirtyTabs(ImGui::GetTime());

    renderCanvasSizeDialog();
    renderExportDialog();
    renderOnionOpacityDialog();
    renderPreferencesDialog();
    renderLayoutDialogs();
    renderDropImportDialog();
    renderInfoDialog();
    renderErrorDialog();

    // -- Global keyboard shortcuts ---------------------------------------------
    ImGuiIO& io = ImGui::GetIO();

    if (!io.WantTextInput && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId)) {
        bool ctrl  = io.KeyCtrl;
        bool shift = io.KeyShift;

        // Ctrl+N -- New document
        if (ctrl && ImGui::IsKeyPressed(ImGuiKey_N, false)) {
            m_tabManager->showNewDialog();
        }

        // Ctrl+O -- Open file
        if (ctrl && ImGui::IsKeyPressed(ImGuiKey_O, false)) {
            std::string path = FileDialog::openFile(
                FILTER_FRAMENOTE,
                "Open Framenote File"
            );

            if (!path.empty()) {
                std::string err;
                if (!openFramenoteFile(path, err))
                    m_statusMsg = "Open failed: " + err;
            }
        }

        // Shift+N -- New layer
        if (!ctrl && shift && ImGui::IsKeyPressed(ImGuiKey_N, false)) {
            auto* tab = m_tabManager->activeTab();

            if (tab && !tab->canvasStrokeActive && !tab->ctrlDragActive) {
                pushFullHistory(tab);
                tab->document->addLayer();
            }
        }

        // Ctrl+E -- Merge layer down
        if (ctrl && !shift && ImGui::IsKeyPressed(ImGuiKey_E, false)) {
            auto* tab = m_tabManager->activeTab();

            if (tab && !tab->canvasStrokeActive && !tab->ctrlDragActive &&
                tab->document->activeLayer() > 0) {
                pushFullHistory(tab);
                tab->document->mergeLayerDown(tab->document->activeLayer());
            }
        }

        // Ctrl+S -- Save project
        if (ctrl && !shift && ImGui::IsKeyPressed(ImGuiKey_S, false)) {
            auto* tab = m_tabManager->activeTab();

            if (tab && tab->document->isDirty()) {
                if (tab->document->filePath().empty()) {
                    std::string path = FileDialog::saveFile(
                        FILTER_FRAMENOTE,
                        "framenote",
                        "Save Framenote Project"
                    );

                    if (!path.empty()) {
                        doSave(tab, path);
                    }
                }
                else {
                    doSave(tab, tab->document->filePath());
                }
            }
        }

        // Ctrl+Shift+S -- Save Project As
        if (ctrl && shift && ImGui::IsKeyPressed(ImGuiKey_S, false)) {
            auto* tab = m_tabManager->activeTab();

            if (tab) {
                std::string path = FileDialog::saveFile(
                    FILTER_FRAMENOTE,
                    "framenote",
                    "Save Framenote Project As"
                );

                if (!path.empty()) {
                    doSave(tab, path);
                }
            }
        }

        // C -- Canvas Size
        if (!ctrl && ImGui::IsKeyPressed(ImGuiKey_C, false)) {
            auto* tab = m_tabManager->activeTab();

            if (tab) {
                m_showCanvasSizeDialog = true;
                m_newCanvasW = tab->document->canvasSize().width;
                m_newCanvasH = tab->document->canvasSize().height;
            }
        }

        // Ctrl+A -- Select all
        if (ctrl && ImGui::IsKeyPressed(ImGuiKey_A, false)) {
            auto* tab = m_tabManager->activeTab();
            if (tab) selectAllPixels(*tab, *m_toolManager);
        }

        // Ctrl+D -- Deselect
        if (ctrl && !shift && ImGui::IsKeyPressed(ImGuiKey_D, false)) {
            auto* tab = m_tabManager->activeTab();
            if (tab) deselectAll(*tab, *m_toolManager);
        }

        // Ctrl+Shift+I -- Invert selection
        if (ctrl && shift && ImGui::IsKeyPressed(ImGuiKey_I, false)) {
            auto* tab = m_tabManager->activeTab();
            if (tab) invertSelection(*tab, *m_toolManager);
        }

        // Shift+H / Shift+V / Shift+R / Shift+T -- transforms
        if (!ctrl && shift) {
            auto* tab = m_tabManager->activeTab();
            const bool busy = !tab || tab->canvasStrokeActive || tab->ctrlDragActive;
            if (!busy) {
                if (ImGui::IsKeyPressed(ImGuiKey_H, false))
                    applyTransform(*tab, *m_toolManager, TransformKind::FlipHorizontal, TransformScope::Auto);
                if (ImGui::IsKeyPressed(ImGuiKey_V, false))
                    applyTransform(*tab, *m_toolManager, TransformKind::FlipVertical, TransformScope::Auto);
                if (ImGui::IsKeyPressed(ImGuiKey_R, false))
                    applyTransform(*tab, *m_toolManager, TransformKind::Rotate90CW, TransformScope::Auto);
                if (ImGui::IsKeyPressed(ImGuiKey_T, false))
                    applyTransform(*tab, *m_toolManager, TransformKind::Rotate90CCW, TransformScope::Auto);
            }
        }

        // Ctrl+Z -- Undo
        if (ctrl && !shift && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
            auto* tab = m_tabManager->activeTab();

            if (tab && !tab->canvasStrokeActive && !tab->ctrlDragActive && tab->history->canUndo()) {
                commitFloatingPixels(*tab, *m_toolManager);
                HistoryEntry current = History::captureCurrent(*tab->document, *tab->history->nextUndo(), tab->timeline->currentFrame());
                HistoryEntry restored = tab->history->undo(std::move(current));

                applyHistoryEntry(tab, restored);
            }
        }

        // Ctrl+Y / Ctrl+Shift+Z -- Redo
        if (ctrl &&
            (ImGui::IsKeyPressed(ImGuiKey_Y, false) ||
             (shift && ImGui::IsKeyPressed(ImGuiKey_Z, false)))) {

            auto* tab = m_tabManager->activeTab();

            if (tab && !tab->canvasStrokeActive && !tab->ctrlDragActive && tab->history->canRedo()) {
                commitFloatingPixels(*tab, *m_toolManager);
                HistoryEntry current = History::captureCurrent(*tab->document, *tab->history->nextRedo(), tab->timeline->currentFrame());
                HistoryEntry restored = tab->history->redo(std::move(current));

                applyHistoryEntry(tab, restored);
            }
        }
    }
}

void MainWindow::renderMenuBar() {
    if (ImGui::BeginMainMenuBar()) {

        // -- File --------------------------------------------------------------
        if (ImGui::BeginMenu("File")) {
            auto* tab = m_tabManager->activeTab();

            bool hasTab = tab != nullptr;
            bool isDirty = hasTab && tab->document->isDirty();

            if (ImGui::MenuItem("New", "Ctrl+N")) {
                m_tabManager->showNewDialog();
            }

            if (ImGui::MenuItem("Open...", "Ctrl+O")) {
                std::string path = FileDialog::openFile(
                    FILTER_FRAMENOTE,
                    "Open Framenote File"
                );

                if (!path.empty()) {
                    std::string err;
                    if (!openFramenoteFile(path, err))
                        m_statusMsg = "Open failed: " + err;
                }
            }

            ImGui::Separator();

            // Save project -- only enabled when there are unsaved changes
            ImGui::BeginDisabled(!isDirty);

            if (ImGui::MenuItem("Save Project", "Ctrl+S")) {
                if (tab->document->filePath().empty()) {
                    std::string path = FileDialog::saveFile(
                        FILTER_FRAMENOTE,
                        "framenote",
                        "Save Framenote Project"
                    );

                    if (!path.empty()) {
                        doSave(tab, path);
                    }
                }
                else {
                    doSave(tab, tab->document->filePath());
                }
            }

            ImGui::EndDisabled();

            // Save Project As -- enabled whenever a tab is open
            ImGui::BeginDisabled(!hasTab);

            if (ImGui::MenuItem("Save Project As...", "Ctrl+Shift+S")) {
                std::string path = FileDialog::saveFile(
                    FILTER_FRAMENOTE,
                    "framenote",
                    "Save Framenote Project As"
                );

                if (!path.empty()) {
                    doSave(tab, path);
                }
            }

            ImGui::EndDisabled();

            ImGui::Separator();

            // Export -- only when a tab is open
            ImGui::BeginDisabled(!hasTab);

            if (ImGui::BeginMenu("Export")) {
                if (ImGui::MenuItem("Export Animation as GIF...")) {
                    m_exportType = ExportType::GIF;
                    m_showExportDialog = true;
                }

                if (ImGui::MenuItem("Export Frame as PNG...")) {
                    m_exportType = ExportType::PNG;
                    m_showExportDialog = true;
                }

                if (ImGui::MenuItem("Export PNG Sequence...")) {
                    m_exportType = ExportType::PNGSequence;
                    m_showExportDialog = true;
                }

                ImGui::EndMenu();
            }

            ImGui::EndDisabled();

            ImGui::Separator();

            if (ImGui::MenuItem("Quit", "Alt+F4")) {
                SDL_Event e;
                e.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&e);
            }

            ImGui::EndMenu();
        }

        // -- Edit --------------------------------------------------------------
        if (ImGui::BeginMenu("Edit")) {
            auto* tab = m_tabManager->activeTab();

            bool canUndo = tab && !tab->canvasStrokeActive && !tab->ctrlDragActive && tab->history->canUndo();
            bool canRedo = tab && !tab->canvasStrokeActive && !tab->ctrlDragActive && tab->history->canRedo();

            ImGui::BeginDisabled(!canUndo);

            if (ImGui::MenuItem("Undo", "Ctrl+Z")) {
                if (tab) {
                    commitFloatingPixels(*tab, *m_toolManager);
                HistoryEntry current = History::captureCurrent(*tab->document, *tab->history->nextUndo(), tab->timeline->currentFrame());
                    HistoryEntry restored = tab->history->undo(std::move(current));

                    applyHistoryEntry(tab, restored);
                }
            }

            ImGui::EndDisabled();

            ImGui::BeginDisabled(!canRedo);

            if (ImGui::MenuItem("Redo", "Ctrl+Y")) {
                if (tab) {
                    commitFloatingPixels(*tab, *m_toolManager);
                HistoryEntry current = History::captureCurrent(*tab->document, *tab->history->nextRedo(), tab->timeline->currentFrame());
                    HistoryEntry restored = tab->history->redo(std::move(current));

                    applyHistoryEntry(tab, restored);
                }
            }

            ImGui::EndDisabled();

            ImGui::Separator();

            ImGui::BeginDisabled(!tab);
            if (ImGui::BeginMenu("Undo Memory")) {
                for (size_t mib : {32u, 64u, 128u, 256u}) {
                    const std::string label = std::to_string(mib) + " MiB";
                    if (ImGui::MenuItem(label.c_str(), nullptr,
                        tab && tab->history->memoryLimit() == mib * 1024u * 1024u))
                        tab->history->setMemoryLimit(mib * 1024u * 1024u);
                }
                if (tab) ImGui::TextDisabled("Using %.2f MiB", tab->history->memoryBytes() / (1024.0 * 1024.0));
                ImGui::EndMenu();
            }

            if (ImGui::MenuItem("Select All", "Ctrl+A")) {
                if (tab) selectAllPixels(*tab, *m_toolManager);
            }

            const bool hasSelection = tab && tab->selection && !tab->selection->isEmpty();

            if (ImGui::MenuItem("Deselect", "Ctrl+D", false, hasSelection || (tab && tab->hasFloating))) {
                if (tab) deselectAll(*tab, *m_toolManager);
            }

            if (ImGui::MenuItem("Invert Selection", "Ctrl+Shift+I")) {
                if (tab) invertSelection(*tab, *m_toolManager);
            }

            if (ImGui::MenuItem("Select Layer Content")) {
                if (tab) selectLayerContent(*tab, *m_toolManager);
            }

            if (ImGui::MenuItem("Grow Selection by 1px", nullptr, false, hasSelection)) {
                if (tab) growSelection(*tab, *m_toolManager, 1);
            }

            if (ImGui::MenuItem("Shrink Selection by 1px", nullptr, false, hasSelection)) {
                if (tab) shrinkSelection(*tab, *m_toolManager, 1);
            }

            ImGui::Separator();

            const bool canTransform = tab && !tab->canvasStrokeActive && !tab->ctrlDragActive &&
                (tab->hasFloating || tab->document->activeLayerEditable());

            if (ImGui::BeginMenu("Transform")) {
                ImGui::TextDisabled(tab && tab->hasFloating ? "Applies to: floating pixels" :
                                    hasSelection ? "Applies to: selection" : "Applies to: current layer frame");
                ImGui::Separator();
                struct Item { const char* label; const char* shortcut; TransformKind kind; };
                const Item items[] = {
                    { "Flip Horizontal", "Shift+H", TransformKind::FlipHorizontal },
                    { "Flip Vertical",   "Shift+V", TransformKind::FlipVertical },
                    { "Rotate 90 CW",    "Shift+R", TransformKind::Rotate90CW },
                    { "Rotate 90 CCW",   "Shift+T", TransformKind::Rotate90CCW },
                    { "Rotate 180",      nullptr,   TransformKind::Rotate180 },
                };
                for (const auto& item : items) {
                    if (ImGui::MenuItem(item.label, item.shortcut, false, canTransform))
                        applyTransform(*tab, *m_toolManager, item.kind, TransformScope::Auto);
                }
                ImGui::EndMenu();
            }

            ImGui::EndDisabled();

            ImGui::Separator();

            if (ImGui::MenuItem("Preferences...")) {
                m_showPreferences = true;
            }

            ImGui::EndMenu();
        }

        // -- Sprite ------------------------------------------------------------
        if (ImGui::BeginMenu("Sprite")) {
            auto* tab = m_tabManager->activeTab();

            bool hasTab = tab != nullptr;

            ImGui::BeginDisabled(!hasTab);

            if (ImGui::MenuItem("Canvas Size...", "C")) {
                m_showCanvasSizeDialog = true;
                m_newCanvasW = tab->document->canvasSize().width;
                m_newCanvasH = tab->document->canvasSize().height;
            }

            ImGui::Separator();

            const bool busy = hasTab && (tab->canvasStrokeActive || tab->ctrlDragActive);
            struct Item { const char* label; TransformKind kind; };
            const Item items[] = {
                { "Flip Sprite Horizontal", TransformKind::FlipHorizontal },
                { "Flip Sprite Vertical",   TransformKind::FlipVertical },
                { "Rotate Sprite 90 CW",    TransformKind::Rotate90CW },
                { "Rotate Sprite 90 CCW",   TransformKind::Rotate90CCW },
                { "Rotate Sprite 180",      TransformKind::Rotate180 },
            };
            for (const auto& item : items) {
                if (ImGui::MenuItem(item.label, nullptr, false, hasTab && !busy))
                    applyTransform(*tab, *m_toolManager, item.kind, TransformScope::Sprite);
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Sprite transforms affect every frame and layer");

            ImGui::EndDisabled();

            ImGui::EndMenu();
        }

        // -- Layer -------------------------------------------------------------
        renderLayerMenu();

        // -- View --------------------------------------------------------------
        if (ImGui::BeginMenu("View")) {
            const char* themeLabel =
                Theme::current() == ThemeMode::Dark
                    ? "Switch to Light Mode"
                    : "Switch to Dark Mode";

            if (ImGui::MenuItem(themeLabel)) {
                Theme::toggle();
                Settings::instance().values().theme =
                    Theme::current() == ThemeMode::Dark ? "dark" : "light";
                Settings::instance().save();
            }

            ImGui::Separator();

            AppSettings& settings = Settings::instance().values();

            if (ImGui::BeginMenu("Panels")) {
                bool changed = false;
                changed |= ImGui::MenuItem("Tools",    nullptr, &settings.showTools);
                changed |= ImGui::MenuItem("Palette",  nullptr, &settings.showPalette);
                changed |= ImGui::MenuItem("Layers",   nullptr, &settings.showLayers);
                changed |= ImGui::MenuItem("Preview",  nullptr, &settings.showPreview);
                changed |= ImGui::MenuItem("Timeline", nullptr, &settings.showTimeline);
                ImGui::Separator();
                if (ImGui::MenuItem("Show All Panels")) {
                    settings.showTools = settings.showPalette = settings.showLayers =
                        settings.showPreview = settings.showTimeline = true;
                    changed = true;
                }
                if (changed) Settings::instance().save();
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Layout")) {
                for (auto layout : {TabManager::BuiltinLayout::Default,
                                    TabManager::BuiltinLayout::Animation,
                                    TabManager::BuiltinLayout::Painting}) {
                    const char* name = TabManager::builtinLayoutName(layout);
                    if (ImGui::MenuItem(name, nullptr, settings.activeLayout == name)) {
                        settings.showTools = settings.showPalette = settings.showLayers =
                            settings.showPreview = settings.showTimeline = true;
                        settings.activeLayout = name;
                        m_tabManager->requestBuiltinLayout(layout);
                        Settings::instance().save();
                    }
                }

                if (!settings.customLayouts.empty()) {
                    ImGui::Separator();
                    ImGui::TextDisabled("Saved layouts");
                    std::string removeName;
                    for (const auto& [name, ini] : settings.customLayouts) {
                        if (ImGui::MenuItem(name.c_str(), nullptr, settings.activeLayout == name)) {
                            settings.showTools = settings.showPalette = settings.showLayers =
                                settings.showPreview = settings.showTimeline = true;
                            settings.activeLayout = name;
                            m_tabManager->requestCustomLayout(ini);
                            Settings::instance().save();
                        }
                        if (ImGui::BeginPopupContextItem()) {
                            if (ImGui::MenuItem("Delete layout")) removeName = name;
                            ImGui::EndPopup();
                        }
                    }
                    if (!removeName.empty()) {
                        settings.customLayouts.erase(removeName);
                        if (settings.activeLayout == removeName) settings.activeLayout = "Default";
                        Settings::instance().save();
                    }
                }

                ImGui::Separator();

                if (ImGui::MenuItem("Save Current Layout As...")) {
                    m_showSaveLayoutDialog = true;
                }

                if (ImGui::MenuItem("Reset Layout")) {
                    settings.showTools = settings.showPalette = settings.showLayers =
                        settings.showPreview = settings.showTimeline = true;
                    settings.activeLayout = "Default";
                    m_tabManager->requestBuiltinLayout(TabManager::BuiltinLayout::Default);
                    Settings::instance().save();
                }
                ImGui::EndMenu();
            }

            ImGui::Separator();

            auto* tab = m_tabManager->activeTab();
            bool hasTab = tab != nullptr;

            ImGui::BeginDisabled(!hasTab);

            if (hasTab) {
                bool onion = tab->timeline->onionSkinEnabled();

                if (ImGui::MenuItem("Onion Skin", "O", &onion)) {
                    tab->timeline->setOnionSkin(onion);
                }

                if (ImGui::MenuItem("Onion Skin Opacity...")) {
                    m_showOnionDialog = true;
                }
            }
            else {
                ImGui::MenuItem("Onion Skin", "O");
                ImGui::MenuItem("Onion Skin Opacity...");
            }

            ImGui::EndDisabled();

            ImGui::EndMenu();
        }

        // -- Help --------------------------------------------------------------
        if (ImGui::BeginMenu("Help")) {
            if (ImGui::MenuItem("About")) {
                m_showAbout = true;
            }

            ImGui::EndMenu();
        }

        // Status area
        auto* tab = m_tabManager->activeTab();

        if (tab) {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 20);

            ImGui::TextDisabled(
                "Frame %d/%d  |  %dx%d  |  %d fps  %s  %s",
                tab->timeline->currentFrame() + 1,
                tab->document->frameCount(),
                tab->document->canvasSize().width,
                tab->document->canvasSize().height,
                tab->timeline->fps(),
                tab->document->isDirty() ? "[unsaved]" : "",
                m_statusMsg.c_str()
            );
        }
        else if (!m_statusMsg.empty()) {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 20);
            ImGui::TextDisabled("%s", m_statusMsg.c_str());
        }

        ImGui::EndMainMenuBar();
    }

    // -- About modal -----------------------------------------------------------
    if (m_showAbout) {
        ImGui::OpenPopup("About##modal");
        m_showAbout = false;
    }

    ModalUtils::centerNextWindowOnAppearing();

    if (ImGui::BeginPopupModal(
            "About##modal",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize)) {

        ModalUtils::keepCurrentWindowInsideMainViewport();

        ImGui::Text("%s", FRAMENOTE_APP_TITLE);
        ImGui::Text("Mascot: Nibbit :)");
        ImGui::Separator();
        ImGui::Text("Built with SDL3 + Dear ImGui");

        ImGui::Spacing();

        if (ImGui::Button("Close", {100, 0})) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void MainWindow::renderCanvasSizeDialog() {
    if (m_showCanvasSizeDialog) {
        ImGui::OpenPopup("Canvas Size##dlg");
        m_showCanvasSizeDialog = false;
    }

    ModalUtils::centerNextWindowOnAppearing();

    if (ImGui::BeginPopupModal(
            "Canvas Size##dlg",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize)) {

        ModalUtils::keepCurrentWindowInsideMainViewport();

        auto* tab = m_tabManager->activeTab();

        if (!tab) {
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            return;
        }

        ImGui::Text(
            "Current: %dx%d",
            tab->document->canvasSize().width,
            tab->document->canvasSize().height
        );

        ImGui::Separator();

        ImGui::SetNextItemWidth(120);
        ImGui::InputInt("Width##cs", &m_newCanvasW);

        ImGui::SetNextItemWidth(120);
        ImGui::InputInt("Height##cs", &m_newCanvasH);

        m_newCanvasW = std::clamp(m_newCanvasW, 1, 4096);
        m_newCanvasH = std::clamp(m_newCanvasH, 1, 4096);

        ImGui::Separator();

        ImGui::Text("Presets:");

        ImGui::SameLine();

        if (ImGui::SmallButton("16")) {
            m_newCanvasW = 16;
            m_newCanvasH = 16;
        }

        ImGui::SameLine();

        if (ImGui::SmallButton("32")) {
            m_newCanvasW = 32;
            m_newCanvasH = 32;
        }

        ImGui::SameLine();

        if (ImGui::SmallButton("64")) {
            m_newCanvasW = 64;
            m_newCanvasH = 64;
        }

        ImGui::SameLine();

        if (ImGui::SmallButton("128")) {
            m_newCanvasW = 128;
            m_newCanvasH = 128;
        }

        ImGui::SameLine();

        if (ImGui::SmallButton("256")) {
            m_newCanvasW = 256;
            m_newCanvasH = 256;
        }

        ImGui::Separator();

        if (ImGui::Button("OK", {80, 0})) {
            int oldW = tab->document->canvasSize().width;
            int oldH = tab->document->canvasSize().height;

            if (m_newCanvasW != oldW || m_newCanvasH != oldH) {
                pushFullHistory(tab);
                tab->document->resizeCanvas(m_newCanvasW, m_newCanvasH);
                tab->renderer->resize(m_newCanvasW, m_newCanvasH);
                if (tab->selection) tab->selection->resize(m_newCanvasW, m_newCanvasH);
            }

            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();

        if (ImGui::Button("Cancel", {80, 0})) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void MainWindow::renderPreferencesDialog() {
    if (m_showPreferences) {
        ImGui::OpenPopup("Preferences##dlg");
        m_showPreferences = false;
    }

    ModalUtils::centerNextWindowOnAppearing();

    if (ImGui::BeginPopupModal(
            "Preferences##dlg",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize)) {

        ModalUtils::keepCurrentWindowInsideMainViewport();

        AppSettings& settings = Settings::instance().values();
        bool changed = false;

        ImGui::TextDisabled("Appearance");

        int themeIndex = settings.theme == "light" ? 1 : 0;
        ImGui::SetNextItemWidth(160);
        if (ImGui::Combo("Theme##pref", &themeIndex, "Dark\0Light\0")) {
            settings.theme = themeIndex == 1 ? "light" : "dark";
            Theme::apply(themeIndex == 1 ? ThemeMode::Light : ThemeMode::Dark);
            changed = true;
        }

        static const float scales[] = {0.75f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f};
        int scaleIndex = 1;
        for (int i = 0; i < 6; ++i) if (std::abs(scales[i] - settings.uiScale) < 0.01f) scaleIndex = i;
        ImGui::SetNextItemWidth(160);
        if (ImGui::Combo("UI scale##pref", &scaleIndex,
                 "75%\0" "100%\0" "125%\0" "150%\0" "175%\0" "200%\0")) {
            settings.uiScale = scales[scaleIndex];
            Theme::setScale(Theme::scale() / std::max(0.1f, Theme::userScale()), settings.uiScale);
            changed = true;
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Multiplied with the display scale");

        ImGui::Spacing();
        ImGui::TextDisabled("Timeline");

        ImGui::SetNextItemWidth(160);
        if (ImGui::SliderInt("Thumbnail size##pref", &settings.timelineThumbSize, 32, 96, "%d px"))
            changed = true;

        ImGui::Spacing();
        ImGui::TextDisabled("Documents");

        ImGui::SetNextItemWidth(160);
        if (ImGui::SliderInt("Autosave interval##pref", &settings.autosaveSeconds, 5, 600, "%d s"))
            changed = true;

        ImGui::SetNextItemWidth(70);
        changed |= ImGui::InputInt("##prefW", &settings.defaultCanvasW, 0, 0);
        ImGui::SameLine();
        ImGui::Text("x");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(70);
        changed |= ImGui::InputInt("##prefH", &settings.defaultCanvasH, 0, 0);
        ImGui::SameLine();
        ImGui::Text("Default canvas");

        ImGui::SetNextItemWidth(70);
        changed |= ImGui::InputInt("Default FPS##pref", &settings.defaultFps, 0, 0);

        ImGui::Spacing();
        ImGui::TextDisabled("Palette");

        changed |= ImGui::Checkbox("Remap pixels when editing palette colors", &settings.remapPixelsOnPaletteEdit);

        ImGui::Spacing();
        ImGui::TextDisabled("Settings file: %s", Settings::instance().settingsPath().c_str());

        if (changed) {
            settings.clamp();
            Settings::instance().save();
        }

        ImGui::Spacing();
        ImGui::Separator();

        if (ImGui::Button("Close", {100, 0})) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void MainWindow::renderLayoutDialogs() {
    if (m_showSaveLayoutDialog) {
        ImGui::OpenPopup("Save Layout##dlg");
        m_showSaveLayoutDialog = false;
    }

    ModalUtils::centerNextWindowOnAppearing();

    if (ImGui::BeginPopupModal(
            "Save Layout##dlg",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize)) {

        ModalUtils::keepCurrentWindowInsideMainViewport();

        ImGui::Text("Save the current panel arrangement as:");
        ImGui::SetNextItemWidth(240);
        ImGui::InputText("##layoutName", m_layoutNameBuffer, sizeof(m_layoutNameBuffer));

        AppSettings& settings = Settings::instance().values();
        const std::string name = m_layoutNameBuffer;
        TabManager::BuiltinLayout builtin;
        const bool clashes = TabManager::builtinLayoutFromName(name, builtin);

        if (clashes)
            ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.35f, 1.0f), "That name is reserved for a built-in layout.");
        else if (settings.customLayouts.count(name))
            ImGui::TextDisabled("An existing layout with this name will be replaced.");

        ImGui::Separator();

        ImGui::BeginDisabled(name.empty() || clashes);
        if (ImGui::Button("Save", {100, 0})) {
            settings.customLayouts[name] = m_tabManager->captureLayoutIni();
            settings.activeLayout = name;
            Settings::instance().save();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();

        ImGui::SameLine();

        if (ImGui::Button("Cancel", {100, 0})) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void MainWindow::renderOnionOpacityDialog() {
    if (m_showOnionDialog) {
        ImGui::OpenPopup("Onion Skin Opacity##dlg");
        m_showOnionDialog = false;
    }

    ModalUtils::centerNextWindowOnAppearing();

    if (ImGui::BeginPopupModal(
            "Onion Skin Opacity##dlg",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize)) {

        ModalUtils::keepCurrentWindowInsideMainViewport();

        auto* tab = m_tabManager->activeTab();

        if (!tab) {
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            return;
        }

        bool onion = tab->timeline->onionSkinEnabled();

        if (ImGui::Checkbox("Enabled", &onion)) {
            tab->timeline->setOnionSkin(onion);
        }

        ImGui::Spacing();

        ImGui::Text("Opacity:");

        float opacityPct = tab->timeline->onionSkinOpacity() * 100.0f;

        ImGui::SetNextItemWidth(220);

        if (ImGui::SliderFloat(
                "##onionpct",
                &opacityPct,
                5.0f,
                100.0f,
                "%.0f%%",
                ImGuiSliderFlags_AlwaysClamp)) {

            tab->timeline->setOnionSkinOpacity(opacityPct / 100.0f);
        }

        ImGui::Spacing();
        ImGui::Separator();

        if (ImGui::Button("Close", {100, 0})) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

// ── Drag/drop import ──────────────────────────────────────────────────────────

void MainWindow::beginDropBatch() {
    m_dropBatchPaths.clear();
    m_collectingDropBatch = true;
}

void MainWindow::addDroppedFile(const std::string& path) {
    if (path.empty())
        return;

    // Some platforms may send DROP_FILE without a DROP_BEGIN first.
    if (!m_collectingDropBatch) {
        beginDropBatch();
    }

    m_dropBatchPaths.push_back(path);
}

void MainWindow::finishDropBatch() {
    if (!m_collectingDropBatch && m_dropBatchPaths.empty())
        return;

    m_collectingDropBatch = false;
    m_dropFiles.clear();

    for (const auto& path : m_dropBatchPaths) {
        m_dropFiles.push_back(classifyDroppedFile(path));
    }

    m_dropBatchPaths.clear();

    size_t compatibleCount = compatibleDroppedFileCount();

    if (compatibleCount == 0) {
        showError(
            "No compatible files were dropped.\n\n"
            "Supported files:\n"
            "- .framenote\n"
            "- .png"
        );

        m_dropFiles.clear();
        return;
    }

    // Single compatible file with no mixed unsupported batch:
    // open/import directly for a fast desktop-native workflow.
    if (m_dropFiles.size() == 1 && compatibleCount == 1) {
        processDroppedFiles();
        return;
    }

    // Multiple files or mixed compatible/unsupported files:
    // show options first.
    m_dropImportMode = DropImportMode::SeparateTabs;
    m_dropOpenFramenoteFiles = true;
    m_showDropImportDialog = true;
}

MainWindow::DroppedFileInfo MainWindow::classifyDroppedFile(
    const std::string& path
) const {
    DroppedFileInfo info;

    info.path = path;
    info.name = pathFilename(path);

    std::string ext = pathExtensionLower(path);

    if (ext == ".framenote") {
        info.type = DroppedFileType::Framenote;
    }
    else if (ext == ".png") {
        info.type = DroppedFileType::Png;
    }
    else {
        info.type = DroppedFileType::Unsupported;
    }

    return info;
}

size_t MainWindow::droppedFileCount(DroppedFileType type) const {
    size_t count = 0;

    for (const auto& file : m_dropFiles) {
        if (file.type == type) {
            ++count;
        }
    }

    return count;
}

size_t MainWindow::compatibleDroppedFileCount() const {
    return droppedFileCount(DroppedFileType::Framenote) +
           droppedFileCount(DroppedFileType::Png);
}

bool MainWindow::openDroppedFramenote(
    const std::string& path,
    std::string& outError
) {
    return openFramenoteFile(path, outError);
}

void MainWindow::renderLayerMenu() {
    if (!ImGui::BeginMenu("Layer"))
        return;

    auto* tab = m_tabManager->activeTab();
    const bool hasTab = tab != nullptr;
    const bool busy = hasTab && (tab->canvasStrokeActive || tab->ctrlDragActive);

    ImGui::BeginDisabled(!hasTab || busy);

    if (hasTab) {
        Document& doc = *tab->document;
        const int active = doc.activeLayer();
        const int count = doc.layerCount();

        if (ImGui::MenuItem("New Layer", "Shift+N")) {
            pushFullHistory(tab);
            doc.addLayer();
        }

        if (ImGui::MenuItem("Duplicate Layer")) {
            pushFullHistory(tab);
            doc.duplicateLayer(active);
        }

        if (ImGui::MenuItem("Delete Layer", nullptr, false, count > 1)) {
            pushFullHistory(tab);
            doc.deleteLayer(active);
        }

        ImGui::Separator();

        if (ImGui::MenuItem("Move Layer Up", nullptr, false, active + 1 < count)) {
            pushFullHistory(tab);
            doc.moveLayer(active, active + 1);
        }

        if (ImGui::MenuItem("Move Layer Down", nullptr, false, active > 0)) {
            pushFullHistory(tab);
            doc.moveLayer(active, active - 1);
        }

        ImGui::Separator();

        if (ImGui::MenuItem("Merge Down", "Ctrl+E", false, active > 0)) {
            pushFullHistory(tab);
            doc.mergeLayerDown(active);
        }

        if (ImGui::MenuItem("Flatten Visible Layers", nullptr, false, count > 1)) {
            pushFullHistory(tab);
            doc.flattenLayers();
        }

        ImGui::Separator();

        bool visible = doc.layer(active).visible;

        if (ImGui::MenuItem("Visible", nullptr, &visible)) {
            doc.layer(active).visible = visible;
            doc.markDirty();
        }

        bool locked = doc.layer(active).locked;

        if (ImGui::MenuItem("Locked", nullptr, &locked)) {
            doc.layer(active).locked = locked;
            doc.markDirty();
        }
    }
    else {
        ImGui::MenuItem("New Layer", "Shift+N");
        ImGui::MenuItem("Duplicate Layer");
        ImGui::MenuItem("Delete Layer");
        ImGui::MenuItem("Merge Down", "Ctrl+E");
        ImGui::MenuItem("Flatten Visible Layers");
    }

    ImGui::EndDisabled();
    ImGui::EndMenu();
}

bool MainWindow::openDroppedPng(
    const std::string& path,
    std::string& outError
) {
    auto doc = FileManager::loadPngAsDocument(path, outError);

    if (!doc)
        return false;

    std::string name = pathFilename(path);

    m_tabManager->openDocument(std::move(doc), name, "");

    return true;
}

bool MainWindow::openDroppedPngSequence(
    const std::vector<std::string>& paths,
    std::string& outError
) {
    auto doc = FileManager::loadPngSequenceAsDocument(
        paths,
        8,
        outError
    );

    if (!doc)
        return false;

    std::string name = "PNG Sequence";

    if (!paths.empty()) {
        std::string parent = parentFolderName(paths.front());

        if (!parent.empty())
            name = parent + " sequence";
    }

    m_tabManager->openDocument(std::move(doc), name, "");

    return true;
}

void MainWindow::processDroppedFiles() {
    int openedCount = 0;

    int ignoredCount =
        static_cast<int>(droppedFileCount(DroppedFileType::Unsupported));

    std::vector<std::string> errors;

    const bool usePngSequence =
        m_dropImportMode == DropImportMode::PngSequence &&
        droppedFileCount(DroppedFileType::Png) > 0;

    if (usePngSequence) {
        std::vector<std::string> pngPaths;

        for (const auto& file : m_dropFiles) {
            if (file.type == DroppedFileType::Png) {
                pngPaths.push_back(file.path);
            }
        }

        if (!pngPaths.empty()) {
            std::string err;

            if (openDroppedPngSequence(pngPaths, err)) {
                ++openedCount;
            }
            else {
                errors.push_back("PNG sequence: " + err);
            }
        }

        if (m_dropOpenFramenoteFiles) {
            for (const auto& file : m_dropFiles) {
                if (file.type != DroppedFileType::Framenote)
                    continue;

                std::string err;

                if (openDroppedFramenote(file.path, err)) {
                    ++openedCount;
                }
                else {
                    errors.push_back(file.name + ": " + err);
                }
            }
        }
    }
    else {
        for (const auto& file : m_dropFiles) {
            std::string err;
            bool opened = false;

            if (file.type == DroppedFileType::Framenote) {
                opened = openDroppedFramenote(file.path, err);
            }
            else if (file.type == DroppedFileType::Png) {
                opened = openDroppedPng(file.path, err);
            }
            else {
                continue;
            }

            if (opened) {
                ++openedCount;
            }
            else {
                errors.push_back(file.name + ": " + err);
            }
        }
    }

    if (openedCount > 0) {
        m_statusMsg = "Opened/imported " + std::to_string(openedCount) +
                      (openedCount == 1 ? " item." : " items.");

        if (ignoredCount > 0) {
            m_statusMsg += " Ignored " + std::to_string(ignoredCount) +
                           " unsupported file";

            m_statusMsg += ignoredCount == 1 ? "." : "s.";
        }
    }

    if (!errors.empty()) {
        showError(
            "Some dropped files could not be opened:\n\n" +
            joinImportErrors(errors)
        );
    }

    m_dropFiles.clear();
    m_dropBatchPaths.clear();
}

void MainWindow::renderDropImportDialog() {
    if (m_showDropImportDialog) {
        ImGui::OpenPopup("Import Dropped Files##dropImport");
        m_showDropImportDialog = false;
    }

    ModalUtils::centerNextWindowOnAppearing();

    ImGui::SetNextWindowSizeConstraints({420, 0}, {680, 560});

    if (ImGui::BeginPopupModal(
            "Import Dropped Files##dropImport",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize)) {

        ModalUtils::keepCurrentWindowInsideMainViewport();

        size_t pngCount = droppedFileCount(DroppedFileType::Png);
        size_t framenoteCount = droppedFileCount(DroppedFileType::Framenote);
        size_t unsupportedCount =
            droppedFileCount(DroppedFileType::Unsupported);

        ImGui::Text("Dropped files:");

        ImGui::TextDisabled(
            "%d PNG  |  %d Framenote  |  %d unsupported",
            static_cast<int>(pngCount),
            static_cast<int>(framenoteCount),
            static_cast<int>(unsupportedCount)
        );

        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::RadioButton(
                "Open each compatible file as a separate tab",
                m_dropImportMode == DropImportMode::SeparateTabs)) {

            m_dropImportMode = DropImportMode::SeparateTabs;
        }

        ImGui::BeginDisabled(pngCount == 0);

        if (ImGui::RadioButton(
                "Import PNG files as one animation sequence",
                m_dropImportMode == DropImportMode::PngSequence)) {

            m_dropImportMode = DropImportMode::PngSequence;
        }

        ImGui::EndDisabled();

        if (pngCount == 0 &&
            m_dropImportMode == DropImportMode::PngSequence) {

            m_dropImportMode = DropImportMode::SeparateTabs;
        }

        if (m_dropImportMode == DropImportMode::PngSequence &&
            framenoteCount > 0) {

            ImGui::Checkbox(
                "Also open dropped .framenote projects",
                &m_dropOpenFramenoteFiles
            );
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::Text("Files:");

        ImGui::BeginChild(
            "##dropped-file-list",
            {560, 170},
            true,
            ImGuiWindowFlags_AlwaysVerticalScrollbar
        );

        for (const auto& file : m_dropFiles) {
            const char* typeLabel = "Unsupported";

            ImVec4 color = ImVec4(1.0f, 0.45f, 0.45f, 1.0f);

            if (file.type == DroppedFileType::Png) {
                typeLabel = "PNG";
                color = ImVec4(0.75f, 0.90f, 1.0f, 1.0f);
            }
            else if (file.type == DroppedFileType::Framenote) {
                typeLabel = "Framenote";
                color = ImVec4(0.75f, 1.0f, 0.75f, 1.0f);
            }

            ImGui::TextColored(color, "[%s]", typeLabel);
            ImGui::SameLine();
            ImGui::TextUnformatted(file.name.c_str());

            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", file.path.c_str());
            }
        }

        ImGui::EndChild();

        if (unsupportedCount > 0) {
            ImGui::TextDisabled(
                "Unsupported files will be ignored. Supported: .framenote, .png"
            );
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        float buttonWidth =
            (ImGui::GetContentRegionAvail().x -
             ImGui::GetStyle().ItemSpacing.x) * 0.5f;

        if (ImGui::Button("Import / Open##drop", {buttonWidth, 0})) {
            ImGui::CloseCurrentPopup();
            processDroppedFiles();
        }

        ImGui::SameLine();

        if (ImGui::Button("Cancel##drop", {buttonWidth, 0})) {
            m_dropFiles.clear();
            m_dropBatchPaths.clear();

            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

} // namespace Framenote