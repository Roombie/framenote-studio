cmake_minimum_required(VERSION 3.20)
project(FramenoteStudio VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

option(FRAMENOTE_BUILD_APP "Build the SDL3 editor" ON)
option(FRAMENOTE_FETCH_SDL3 "Download and build SDL3 (static) when it is not installed" OFF)
set(FRAMENOTE_SDL3_GIT_TAG "release-3.4.18" CACHE STRING "SDL3 tag used by FRAMENOTE_FETCH_SDL3")

include(CTest)
include(GNUInstallDirs)

# Portable libraries deliberately contain no SDL, ImGui or operating-system
# APIs. They can be built headlessly and are the basis of the WebAssembly port.
add_library(framenote_core STATIC
    src/core/Document.cpp src/core/Frame.cpp src/core/Palette.cpp
    src/core/Timeline.cpp src/core/History.cpp src/core/Thumbnail.cpp
    src/core/Layer.cpp src/core/Canvas.cpp src/core/Selection.cpp
    src/core/PaletteOps.cpp src/tools/Transform.cpp
)
target_include_directories(framenote_core PUBLIC include)

add_library(framenote_application STATIC src/application/EditorCommand.cpp)
target_include_directories(framenote_application PUBLIC include)
target_link_libraries(framenote_application PUBLIC framenote_core)

add_library(framenote_platform_contract STATIC src/platform/PlatformServices.cpp)
target_include_directories(framenote_platform_contract PUBLIC include)

add_library(framenote_retained_ui STATIC
    src/retained/Widget.cpp src/retained/UiContext.cpp src/retained/Controls.cpp)
target_include_directories(framenote_retained_ui PUBLIC include)

add_library(framenote_formats STATIC
    src/io/FileManager.cpp src/io/AtomicFile.cpp src/io/ExportRasterUtils.cpp
    src/io/PngExporter.cpp src/io/GifExporter.cpp src/io/PaletteIO.cpp
)
target_include_directories(framenote_formats PUBLIC include third_party
    third_party/stb third_party/gif-h third_party/nlohmann)
target_link_libraries(framenote_formats PUBLIC framenote_core)

if(BUILD_TESTING)
    add_executable(FramenoteCoreTests tests/CoreTests.cpp)
    target_link_libraries(FramenoteCoreTests PRIVATE
        framenote_core framenote_application framenote_formats)
    add_test(NAME CoreRegression COMMAND FramenoteCoreTests ${CMAKE_BINARY_DIR}/test-output)
    add_executable(FramenotePlatformServiceTests tests/PlatformServiceTests.cpp)
    target_link_libraries(FramenotePlatformServiceTests PRIVATE framenote_platform_contract)
    add_test(NAME PlatformServiceRegression COMMAND FramenotePlatformServiceTests)
    add_executable(FramenoteRetainedUiTests tests/RetainedUiTests.cpp)
    target_link_libraries(FramenoteRetainedUiTests PRIVATE framenote_retained_ui)
    add_test(NAME RetainedUiRegression COMMAND FramenoteRetainedUiTests)
endif()
if(NOT FRAMENOTE_BUILD_APP)
    return()
endif()

# ── SDL3 ──────────────────────────────────────────────────────────────────────
if(FRAMENOTE_FETCH_SDL3)
    include(FetchContent)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG        ${FRAMENOTE_SDL3_GIT_TAG}
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(SDL3)
else()
    find_package(SDL3 REQUIRED CONFIG)
endif()

# Is the SDL3 we link a shared library that must ship next to the app?
set(FRAMENOTE_SDL3_SHARED OFF)
if(TARGET SDL3::SDL3)
    get_target_property(_framenote_sdl3_aliased SDL3::SDL3 ALIASED_TARGET)
    if(NOT _framenote_sdl3_aliased)
        set(_framenote_sdl3_aliased SDL3::SDL3)
    endif()
    get_target_property(_framenote_sdl3_type ${_framenote_sdl3_aliased} TYPE)
    if(_framenote_sdl3_type STREQUAL "SHARED_LIBRARY")
        set(FRAMENOTE_SDL3_SHARED ON)
    endif()
endif()

set(SOURCES
    src/main.cpp

    # Core
    src/core/DocumentTab.cpp

    # Tools
    src/tools/ToolManager.cpp
    src/tools/EditorActions.cpp
    src/tools/PencilTool.cpp
    src/tools/EraserTool.cpp
    src/tools/FillTool.cpp
    src/tools/EyedropperTool.cpp
    src/tools/LineTool.cpp
    src/tools/RectangleTool.cpp
    src/tools/EllipseTool.cpp
    src/tools/SelectionTool.cpp
    src/tools/MoveTool.cpp

    # Renderer
    src/renderer/CanvasRenderer.cpp

    # UI
    src/ui/MainWindow.cpp
    src/ui/MainWindowExport.cpp
    src/ui/TimelinePanel.cpp
    src/ui/ToolsPanel.cpp
    src/ui/Theme.cpp
    src/ui/TabManager.cpp
    src/ui/PalettePanel.cpp
    src/ui/LayersPanel.cpp
    src/ui/PreviewPanel.cpp
    src/ui/CanvasPanel.cpp
    src/ui/CanvasPanelActions.cpp
    src/ui/CanvasPanelInput.cpp
    src/ui/CanvasPanelRender.cpp
    src/ui/IconLoader.cpp

    # I/O
    src/io/FileDialog.cpp
    src/io/RecentFiles.cpp
    src/io/RecoveryManager.cpp
    src/io/Settings.cpp

    # Desktop platform adapter
    src/platform/DesktopPlatformServices.cpp

    # Dear ImGui (vendored)
    third_party/imgui/imgui.cpp
    third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp
    third_party/imgui/backends/imgui_impl_sdl3.cpp
    third_party/imgui/backends/imgui_impl_sdlrenderer3.cpp
)

# Windows app icon — directly embed the .rc file
if(WIN32)
    file(WRITE ${CMAKE_BINARY_DIR}/app_icon.rc
         "IDI_ICON1 ICON \"${CMAKE_SOURCE_DIR}/assets/nibbit.ico\"\n")
    list(APPEND SOURCES ${CMAKE_BINARY_DIR}/app_icon.rc)
endif()

# macOS bundle icon
set(FRAMENOTE_MAC_ICON ${CMAKE_SOURCE_DIR}/assets/nibbit.icns)
if(APPLE AND EXISTS ${FRAMENOTE_MAC_ICON})
    set_source_files_properties(${FRAMENOTE_MAC_ICON} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    list(APPEND SOURCES ${FRAMENOTE_MAC_ICON})
endif()

add_executable(${PROJECT_NAME} ${SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE
    include
    third_party/imgui
    third_party/imgui/backends
    third_party/stb
    third_party/nlohmann
    third_party/gif-h
    third_party
)

target_link_libraries(${PROJECT_NAME} PRIVATE SDL3::SDL3
    framenote_core framenote_application framenote_formats framenote_platform_contract)

if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE shell32)
endif()

if(MSVC)
    target_link_options(${PROJECT_NAME} PRIVATE
        "$<$<CONFIG:Release>:/SUBSYSTEM:WINDOWS>"
        "$<$<CONFIG:Release>:/ENTRY:mainCRTStartup>"
    )
endif()

if(APPLE)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "Framenote Studio"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.roombie.framenotestudio"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_ICON_FILE "nibbit.icns"
        MACOSX_BUNDLE_COPYRIGHT "MIT License"
    )
    # Inside a bundle SDL_GetBasePath() points at Contents/Resources.
    set(FRAMENOTE_ASSET_DEST "$<TARGET_BUNDLE_CONTENT_DIR:${PROJECT_NAME}>/Resources/assets")
else()
    set(FRAMENOTE_ASSET_DEST "$<TARGET_FILE_DIR:${PROJECT_NAME}>/assets")
endif()

if(WIN32 AND FRAMENOTE_SDL3_SHARED)
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL3::SDL3>
            $<TARGET_FILE_DIR:${PROJECT_NAME}>
    )
endif()

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets
        ${FRAMENOTE_ASSET_DEST}
)

if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4)
    target_compile_definitions(${PROJECT_NAME} PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Installed Linux/BSD layouts keep assets under the data directory.
if(NOT WIN32 AND NOT APPLE)
    target_compile_definitions(${PROJECT_NAME} PRIVATE
        FRAMENOTE_DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/framenote-studio")
endif()

if(BUILD_TESTING)
    set(EDITOR_TEST_SOURCES ${SOURCES})
    list(REMOVE_ITEM EDITOR_TEST_SOURCES src/main.cpp)
    if(APPLE)
        list(REMOVE_ITEM EDITOR_TEST_SOURCES ${FRAMENOTE_MAC_ICON})
    endif()
    add_executable(FramenoteEditorTests tests/EditorTests.cpp ${EDITOR_TEST_SOURCES})
    target_include_directories(FramenoteEditorTests PRIVATE
        $<TARGET_PROPERTY:FramenoteStudio,INCLUDE_DIRECTORIES>)
    target_link_libraries(FramenoteEditorTests PRIVATE SDL3::SDL3
        framenote_core framenote_application framenote_formats framenote_platform_contract)
    if(WIN32)
        target_link_libraries(FramenoteEditorTests PRIVATE shell32)
    endif()
    if(MSVC)
        target_compile_definitions(FramenoteEditorTests PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    if(WIN32 AND FRAMENOTE_SDL3_SHARED)
        add_custom_command(TARGET FramenoteEditorTests POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE_DIR:FramenoteEditorTests>)
    endif()
    add_test(NAME EditorRegression COMMAND FramenoteEditorTests ${CMAKE_BINARY_DIR}/test-output)
endif()

# ── Install ───────────────────────────────────────────────────────────────────
if(APPLE)
    install(TARGETS ${PROJECT_NAME} BUNDLE DESTINATION .)
    if(FRAMENOTE_SDL3_SHARED)
        # Copy the SDL3 dylib into the bundle and rewrite its install name.
        # Not exercised on the Windows development machine; verify on macOS.
        install(CODE "
            include(BundleUtilities)
            fixup_bundle(\"\${CMAKE_INSTALL_PREFIX}/${PROJECT_NAME}.app\" \"\" \"$<TARGET_FILE_DIR:SDL3::SDL3>\")
        ")
    endif()
elseif(WIN32)
    install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION .)
    install(DIRECTORY assets DESTINATION .)
    install(FILES LICENSE README.md CHANGELOG.md DESTINATION .)
    if(FRAMENOTE_SDL3_SHARED)
        install(FILES $<TARGET_FILE:SDL3::SDL3> DESTINATION .)
    endif()
else()
    install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(DIRECTORY assets DESTINATION ${CMAKE_INSTALL_DATADIR}/framenote-studio)
    install(FILES packaging/linux/framenote-studio.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/linux/framenote-studio.xml
            DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages)
    if(EXISTS ${CMAKE_SOURCE_DIR}/packaging/linux/framenote-studio.png)
        install(FILES packaging/linux/framenote-studio.png
                DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
    endif()
    install(FILES LICENSE README.md CHANGELOG.md
            DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/framenote-studio)
endif()

# ── CPack ─────────────────────────────────────────────────────────────────────
set(CPACK_PACKAGE_NAME "FramenoteStudio")
set(CPACK_PACKAGE_VENDOR "Roombie")
set(CPACK_PACKAGE_CONTACT "Roombie")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Lightweight pixel animation editor")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://roombiedev.itch.io/")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE")
set(CPACK_RESOURCE_FILE_README "${CMAKE_SOURCE_DIR}/README.md")
set(CPACK_PACKAGE_FILE_NAME "FramenoteStudio-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "Framenote Studio")
set(CPACK_STRIP_FILES ON)
set(CPACK_SOURCE_IGNORE_FILES "/build.*/" "/\\\\.git/" "/third_party/" "/out/")

if(WIN32)
    set(CPACK_GENERATOR "ZIP")
elseif(APPLE)
    set(CPACK_GENERATOR "DragNDrop")
    set(CPACK_DMG_VOLUME_NAME "Framenote Studio")
else()
    set(CPACK_GENERATOR "TGZ;DEB")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Roombie")
    set(CPACK_DEBIAN_PACKAGE_SECTION "graphics")
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    if(FRAMENOTE_SDL3_SHARED)
        set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    endif()
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "zenity | kdialog")
endif()

include(CPack)

message(STATUS "Framenote Studio v${PROJECT_VERSION} configured")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "SDL3 shared: ${FRAMENOTE_SDL3_SHARED}")
