#pragma once

#include "ui/TabManager.h"
#include "tools/ToolManager.h"

#include <string>
#include <vector>

namespace Framenote {

class MainWindow {
public:
    MainWindow(TabManager* tabManager, ToolManager* toolManager);

    void render();

    // SDL drag/drop entry points.
    void beginDropBatch();
    void addDroppedFile(const std::string& path);
    void finishDropBatch();

private:
    void renderMenuBar();
    void renderLayerMenu();
    void renderCanvasSizeDialog();
    void renderExportDialog();
    void renderOnionOpacityDialog();
    void renderPreferencesDialog();
    void renderLayoutDialogs();
    void renderErrorDialog();
    void renderInfoDialog();
    void renderDropImportDialog();

    void showError(const std::string& msg);
    void showInfo(const std::string& msg);
    bool doSave(DocumentTab* tab, const std::string& path);
    bool openFramenoteFile(const std::string& path, std::string& outError);

    // Commits floating pixels, pauses playback, and records a full document
    // entry so the next structural change is undoable.
    void pushFullHistory(DocumentTab* tab);

    enum class ExportType {
        GIF,
        PNG,
        PNGSequence
    };

    enum class DroppedFileType {
        Framenote,
        Png,
        Unsupported
    };

    enum class DropImportMode {
        SeparateTabs,
        PngSequence
    };

    struct DroppedFileInfo {
        std::string path;
        std::string name;
        DroppedFileType type = DroppedFileType::Unsupported;
    };

    DroppedFileInfo classifyDroppedFile(const std::string& path) const;

    size_t droppedFileCount(DroppedFileType type) const;
    size_t compatibleDroppedFileCount() const;

    void processDroppedFiles();

    bool openDroppedFramenote(const std::string& path, std::string& outError);
    bool openDroppedPng(const std::string& path, std::string& outError);
    bool openDroppedPngSequence(const std::vector<std::string>& paths,
                                std::string& outError);

private:
    TabManager*  m_tabManager  = nullptr;
    ToolManager* m_toolManager = nullptr;

    bool        m_showAbout            = false;
    bool        m_showOnionDialog      = false;
    bool        m_showCanvasSizeDialog = false;
    bool        m_showExportDialog     = false;
    bool        m_showErrorDialog      = false;
    bool        m_showInfoDialog       = false;
    bool        m_showPreferences      = false;
    bool        m_showSaveLayoutDialog = false;
    char        m_layoutNameBuffer[64] = "My Layout";
    ExportType  m_exportType           = ExportType::GIF;

    int         m_newCanvasW           = 128;
    int         m_newCanvasH           = 128;

    // Export settings
    int  m_exportFps           = 8;
    bool m_exportLoop          = true;
    int  m_exportScale         = 1;
    bool m_exportUseFrameRange = false;
    int  m_exportStartFrame    = 1; // one-based UI value
    int  m_exportEndFrame      = 1; // one-based UI value
    int  m_exportPngFrame      = 1; // one-based UI value
    int  m_exportBackground    = 0; // 0 transparent, 1 white, 2 black

    // Drag/drop import state
    bool                         m_collectingDropBatch    = false;
    bool                         m_showDropImportDialog   = false;
    bool                         m_dropOpenFramenoteFiles = true;
    DropImportMode               m_dropImportMode         = DropImportMode::SeparateTabs;
    std::vector<std::string>     m_dropBatchPaths;
    std::vector<DroppedFileInfo> m_dropFiles;

    std::string m_statusMsg;
    std::string m_errorMsg;
    std::string m_infoMsg;
};

} // namespace Framenote
