# Framenote Studio

**Flipnote’s soul. Aseprite’s precision.**

Framenote Studio is a lightweight pixel animation editor inspired by Flipnote Studio and Aseprite. It focuses on quick frame-by-frame drawing, layers, simple animation playback, onion skinning, palette-based pixel art, selection-aware editing, and export tools for small animations.

Current version: **v0.3.0**

The codebase now includes a portable foundation split into headless core,
application-command, and byte-format libraries. See
[`docs/PORTABLE_FOUNDATION.md`](docs/PORTABLE_FOUNDATION.md) for the platform
boundary used by desktop and the future WebAssembly frontend.
Platform integration is defined in
[`docs/PLATFORM_SERVICES.md`](docs/PLATFORM_SERVICES.md).
The new UI architecture is documented in
[`docs/RETAINED_UI_FOUNDATION.md`](docs/RETAINED_UI_FOUNDATION.md).

---

## Features

### Drawing

- Pencil, Eraser, Fill, Eyedropper, Line, Rectangle, Ellipse, Selection, and Move tools
- Adjustable brush size
- Filled and outline shape drawing
- Palette-based color selection with primary and secondary colors
- Transparent canvas support
- Pixel-perfect drawing workflow
- Selection-aware drawing, erasing, fill, line, rectangle, and ellipse behavior
- Shape previews that match the final committed result
- Delete / Backspace support for selected pixels or full-frame clearing
- Eyedropper samples the blended image of all visible layers

### Layers

- Layers shared across every frame, one cel per layer per frame
- Visibility, lock, and opacity per layer
- Add, duplicate, delete, rename, drag reorder, merge down, and flatten
- Locked or hidden layers refuse pixel edits and show a banner on the canvas
- Structural layer edits are undoable

### Selection and movement

- Rectangle, ellipse, lasso, and magic wand selection shapes
- Magic wand tolerance and contiguous/global options
- `Shift` adds, `Alt` (or right-drag) subtracts, `Shift+Alt` intersects
- Deselect, Invert Selection, Select Layer Content, Grow, and Shrink
- Marching ants selection outline
- Floating selected-pixel movement and full-canvas move tool
- Commit floating selection/canvas movement with Enter, cancel with Escape
- Photoshop/Aseprite-like separation between selected-pixel movement and full-canvas movement

### Transforms

- Flip Horizontal, Flip Vertical, Rotate 90° CW/CCW, Rotate 180°
- Applies to floating pixels, the selection, or the current layer frame
- Sprite-wide flips and rotations across every frame and layer (90° rotations swap the canvas size)
- All transforms are undoable

### Animation

- Frame-by-frame timeline with live composite thumbnails
- Per-frame holds (display a frame for several ticks)
- Add, insert before/after, duplicate, delete, and drag to reorder frames
- Once, Loop, and Ping-Pong playback modes
- Loop range markers for playing a sub-range
- Previous/next frame onion skinning with adjustable opacity
- Playback preview with adjustable FPS and total duration readout
- Preview panel with an independent playback head, zoom, and speed

### Palette

- Swatch grid with multi-select, drag reorder, and drag-to-delete
- Color picker, color edit boxes, and Color Lab ramp suggestions
- Presets: Framenote Default, PICO-8, Sweetie 16, Endesga 32, Game Boy, 1-bit, Grayscale 8
- Import and export: Framenote `.pal`, GIMP `.gpl`, JASC `.pal`, Paint.NET `.txt`, hex `.hex`
- Palette from Sprite, Sort by Hue, Sort by Lightness, Remove Duplicates, Remove Unused Colors
- Optional pixel remapping when a palette color is edited
- Palette operations are undoable

### Documents

- Multiple document tabs with reorderable tabs, including the Home tab
- Custom canvas size when creating a document, canvas resize support
- Per-document FPS, playback mode, and loop range
- Native `.framenote` format (version 2) with forward-compatibility rules
- Recent projects/home screen and recovery files UI
- Drag-and-drop opening and command-line opening for compatible files

### Export

- Export current frame as PNG, animation as PNG sequence, or animation as GIF
- Exports flatten all visible layers
- GIF export honors frame holds
- Correct color conversion and visible-canvas cropping

### Workspace

- Dark and light theme, UI scale
- Dockable panels: Tools, Palette, Layers, Preview, Timeline, Canvas
- View → Panels toggles, View → Layout presets (Default, Animation, Painting), saved custom layouts
- Edit → Preferences for theme, UI scale, thumbnail size, autosave interval, default document, and palette remapping
- Settings and window layout persist in the user preferences folder
- Per-tab undo/redo history with an adjustable memory budget (Edit → Undo Memory)

---

## Known issues / limitations

- Layer rename, visibility, lock, and opacity changes are not undoable (structural layer edits are).
- Selection masks are not part of history; undo clears transient selections.
- GIF export is limited to 256 colors and binary transparency; use PNG for partial alpha.
- The macOS and Linux file dialogs and packaging were compiled and reviewed on Windows but have not yet been exercised on those platforms. Please report issues.
- On Linux the file dialogs need `zenity` or `kdialog`; without them you can still drag and drop files onto the window or pass them on the command line.
- v0.3.0 writes `.framenote` version 2, which v0.2.x builds cannot open.

---

## Requirements

### Windows

- Windows 10 or newer
- Visual Studio 2022 or newer (tested with Visual Studio 2026)
- CMake 3.20 or newer
- SDL3 development package (tested with SDL 3.4.x), or `-DFRAMENOTE_FETCH_SDL3=ON`

### macOS / Linux

- CMake 3.20 or newer
- A C++17 compiler
- SDL3 development files, or `-DFRAMENOTE_FETCH_SDL3=ON` to build SDL3 from source
- Git, if using the dependency setup scripts
- Linux file dialogs: `zenity` (GNOME) or `kdialog` (KDE)

---

## Getting started

### 1. Clone the repository

```bash
git clone <your-repo-url>
cd framenote-studio
```

### 2. Get third-party dependencies

On Windows:

```powershell
.\setup-deps.bat
```

On macOS / Linux:

```bash
./setup-deps.sh
```

These scripts download the header/source dependencies used by the project, such as Dear ImGui (docking branch), stb, nlohmann/json, and gif-h.

SDL3 must be installed separately, provided to CMake through `SDL3_DIR`, or built automatically with `-DFRAMENOTE_FETCH_SDL3=ON`.

---

## Building on Windows

If CMake can already find SDL3:

```powershell
cmake -B .\build -S .
cmake --build .\build --config Debug
```

If CMake cannot find SDL3, provide the SDL3 CMake path manually:

```powershell
cmake -B .\build -S . -DSDL3_DIR="C:\SDL3\cmake"
cmake --build .\build --config Debug
```

Run the app:

```powershell
.\build\bin\Debug\FramenoteStudio.exe
```

For Release:

```powershell
cmake --build .\build --config Release
.\build\bin\Release\FramenoteStudio.exe
```

---

## Building on macOS / Linux

Install SDL3 development files through your package manager, provide `SDL3_DIR`, or let CMake fetch SDL3:

```bash
./setup-deps.sh

cmake -B build -S . -DCMAKE_BUILD_TYPE=Release -DFRAMENOTE_FETCH_SDL3=ON
cmake --build build --parallel
```

Run the app:

```bash
./build/bin/FramenoteStudio             # Linux
open ./build/bin/FramenoteStudio.app    # macOS
```

---

## Packaging

Install rules and CPack configuration cover all three platforms:

| Platform | Generator | Output |
|---|---|---|
| Windows | `ZIP` | Portable folder with `FramenoteStudio.exe`, `SDL3.dll`, and assets |
| Linux | `TGZ`, `DEB` | `bin/FramenoteStudio`, assets under `share/framenote-studio`, `.desktop`, MIME type, and icon |
| macOS | `DragNDrop` | `FramenoteStudio.app` bundle with `nibbit.icns` |

```bash
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release -DFRAMENOTE_FETCH_SDL3=ON
cmake --build build --config Release --parallel
cpack --config build/CPackConfig.cmake -C Release -B build/packages
```

`cmake --install build --prefix <dir>` works too. The GitHub Actions workflow in `.github/workflows/build.yml` builds, tests, and packages on Windows, Linux, and macOS and uploads the packages as artifacts.

Files passed on the command line are opened at startup, so the Linux `.desktop` entry and Windows "Open with" both work.

---

## Controls

| Action | Shortcut |
|---|---|
| Pencil tool | B |
| Eraser tool | E |
| Fill tool | F |
| Eyedropper tool | I |
| Line tool | L |
| Rectangle tool | R |
| Ellipse tool | O |
| Selection tool | M |
| Move tool | V |
| New document | Ctrl + N |
| Open document | Ctrl + O |
| Save document | Ctrl + S |
| Save document as | Ctrl + Shift + S |
| Undo | Ctrl + Z |
| Redo | Ctrl + Y or Ctrl + Shift + Z |
| Canvas size | C |
| New layer | Shift + N |
| Merge layer down | Ctrl + E |
| Select all | Ctrl + A |
| Deselect | Ctrl + D |
| Invert selection | Ctrl + Shift + I |
| Add / subtract / intersect selection | Shift-drag / Alt-drag / Shift+Alt-drag |
| Flip horizontal / vertical | Shift + H / Shift + V |
| Rotate 90° CW / CCW | Shift + R / Shift + T |
| Previous frame | Left Arrow |
| Next frame | Right Arrow |
| First frame | Shift + Left Arrow |
| Last frame | Shift + Right Arrow |
| Play / Pause | Enter |
| Commit floating selection/canvas movement | Enter |
| Deselect / cancel selection | Escape |
| Delete selected pixels / clear current frame | Delete / Backspace |
| Increase brush size | ] |
| Decrease brush size | [ |
| Zoom in / out | Mouse wheel or +/- |
| Reset zoom | Ctrl + 0 |
| Pan | Middle mouse drag or Space + left drag |
| Move selection or canvas with any tool | Ctrl + drag |

---

## Project structure

```text
framenote-studio/
├── .github/workflows/      build.yml (Windows/Linux/macOS build, test, package)
├── assets/
│   ├── icons/
│   ├── nibbit.ico          Windows icon
│   └── nibbit.icns         macOS bundle icon
├── packaging/linux/        .desktop, MIME type, icon
│
├── include/ and src/
│   ├── core/               Document, Frame, Layer, Canvas (compositing), Timeline,
│   │                       History, Palette, PaletteOps, Selection, Thumbnail, DocumentTab, Version
│   ├── io/                 FileManager, FileDialog, PaletteIO, Settings, exporters, recovery
│   ├── renderer/           CanvasRenderer
│   ├── tools/              Tools, ToolManager, EditorActions, Transform
│   └── ui/                 MainWindow, TabManager, panels (Canvas, Timeline, Layers, Preview,
│                           Palette, Tools), Theme
│
├── tests/                  CoreTests, EditorTests, check_exports.py
├── third_party/            gif-h, imgui, nlohmann, stb (downloaded by setup scripts)
├── CMakeLists.txt
├── setup-deps.bat / setup-deps.sh
└── README.md
```

---

## Core architecture

Framenote Studio is split into independent systems:

### `core/`

Contains the document model, layers, cels, timeline state, palette data, selection masks, tab state, and undo/redo history. No SDL or ImGui dependencies.

- `Document` owns the layer list, one `Frame` (cel) per layer per animation frame, per-frame holds, playback mode, loop range, canvas size, and the palette. `frame(i)` returns the active layer's cel so tools edit one buffer; `composite(i)` blends all visible layers.
- `Layer` holds name, visibility, lock, and opacity.
- `Canvas` implements straight-alpha "over" compositing with layer opacity.
- `History` records cel snapshots (with layer index), palette-only entries, and full structural entries.
- `Timeline` drives playback with holds, Once/Loop/Ping-Pong modes, and loop ranges.
- `Selection` is a pixel mask with rectangle, ellipse, polygon, and color-based selection plus boolean operations and morphology.
- `PaletteOps` provides presets, extraction, sorting, de-duplication, usage flags, and color replacement.

### `tools/`

Drawing and editing tools that operate on the active layer cel, `ToolManager` (tool state, selection shape, wand options), `EditorActions` (floating commits, transforms, selection commands), and `Transform` (pure pixel/region transforms).

### `renderer/`

`CanvasRenderer` owns the canvas, onion skin (previous and next), preview, and checkerboard textures.

### `ui/`

Main window, menus, dialogs, tab manager with dock layouts, and the Canvas, Timeline, Layers, Preview, Palette, and Tools panels.

### `io/`

Saving/loading, native file dialogs, palette import/export, settings, PNG/GIF export, recent files, and recovery.

---

## File format

Framenote Studio uses a custom `.framenote` JSON format, currently version 2:

- `version`, `minReader`, `app`
- `canvas` (width, height), `fps`, `playback` (mode, loopStart, loopEnd)
- `palette` as `#RRGGBBAA` strings
- `layers` (name, visible, locked, opacity) and `activeLayer`
- `frames`, each with `hold` and `cels` (one Base64 PNG per layer, bottom first)

Versioning rules:

- A reader opens a file when `minReader` is at most the reader's format version.
- Files with a newer `version` but a compatible `minReader` load in compatibility mode; unknown fields are ignored and a notice explains that saving rewrites the file as version 2.
- Files whose `minReader` is too new are rejected with a message that names the app that wrote them.
- Version 1 files (v0.2.x) load as a single layer.

---

## Development notes

### Pixel format

Internally, frame memory uses SDL-style ARGB8888 byte layout on little-endian systems, which appears in memory as BGRA. Exporters and the file format convert to RGBA.

### Compositing

Layers composite bottom to top with straight alpha and per-layer opacity. The canvas uploads the composite each frame; thumbnails sample composite pixels on demand, so no per-frame texture cache is needed.

### Canvas resizing

Cels may keep a larger backing buffer after the visible canvas is resized smaller. Export and save logic always respect the visible canvas size while using the backing buffer width as the row stride.

### History

Drawing entries store one cel (frame and layer). Structural entries store every cel, the layer list, holds, the active layer, and the palette. Palette-only entries store just the palette. An edit whose snapshot exceeds the memory budget clears history instead of leaving unsafe indices.

### Settings

`settings.json` and `imgui.ini` live in the SDL preferences directory (for example `%APPDATA%\Roombie\FramenoteStudio` on Windows). Delete them to reset the workspace.

---

## Tests

```powershell
cmake -S . -B build -DSDL3_DIR="C:/SDL3/cmake" -DBUILD_TESTING=ON
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

The editor tests use SDL's dummy video driver and a software renderer. The core suite can also be built without SDL3:

```bash
cmake -S . -B build-core -DFRAMENOTE_BUILD_APP=OFF -DBUILD_TESTING=ON
cmake --build build-core
ctest --test-dir build-core --output-on-failure
```

For independent PNG/GIF decoding checks, install Pillow and run:

```bash
python tests/check_exports.py build/test-output
```

See `ARCHITECTURE_REVIEW.md` for the structure audit and `tests/VALIDATION_RESULTS.txt` for captured results.

---

## Roadmap

### v0.2.0 / v0.2.1

- [x] Tool icons, brush size, palette editing, more drawing tools
- [x] Selection and move tools, line/rectangle/ellipse tools
- [x] Recent projects/home screen, recovery files, drag-and-drop opening
- [x] Selection-aware drawing and shape previews
- [x] CanvasPanel refactor, improved save/load validation, better export options
- [x] Live timeline thumbnails, undoable frame operations, bounded history

### v0.3.0

- [x] Layer system
- [x] Advanced transform tools
- [x] Cross-platform native file dialogs
- [x] macOS and Linux packaging
- [x] Timeline improvements
- [x] Animation preview improvements
- [x] Custom workspace/layout settings
- [x] More robust `.framenote` format versioning
- [x] More advanced selection modes
- [x] More advanced palette workflows

### Ideas for later

- [ ] Undo for layer property edits and selection masks
- [ ] Free rotation and scaling of selections
- [ ] Sprite sheet export and import
- [ ] Compressed `.framenote` container
- [ ] Per-tab tool state

---

## Clean build

If the build folder becomes corrupted or Visual Studio reports PDB/linker issues, delete the build folder and configure again.

```powershell
Remove-Item -Recurse -Force .\build
cmake -B .\build -S . -DSDL3_DIR="C:\SDL3\cmake"
cmake --build .\build --config Debug
```

If the application compiles but does not open, make sure `SDL3.dll` exists beside the executable. The CMake configuration copies it automatically on Windows when SDL3 is a shared library.

---

## License

MIT License. See `LICENSE`.

---

## Credits

Framenote Studio uses:

- SDL3
- Dear ImGui
- stb
- nlohmann/json
- gif-h

Built-in palettes: PICO-8 (Lexaloffle), Sweetie 16 (GrafxKid), Endesga 32 (Endesga).

Mascot and visual identity: **Nibbit**
