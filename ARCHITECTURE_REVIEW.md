# Framenote Studio: architecture review

Updated for v0.3.0 on 2026-10-12. The v0.3.0 section describes the systems
added for the former "Future versions" roadmap; the v0.2.1 review that follows
is kept for its invariants and bug history.

## v0.3.0 update

| Area | Main classes/files | Responsibility and relationships |
|---|---|---|
| Layers | `Layer`, `Document`, `Canvas` | `Document` stores `m_layers` plus `m_frames[f].cels[l]` (one `Frame` per layer per frame). `frame(i)` is the active layer's cel so every tool keeps editing one buffer. `composite()`/`compositePixel()` blend visible layers bottom to top with straight alpha and layer opacity (`Canvas::blendOver`). |
| History | `History`, `Snapshot`, `HistoryEntry` | Snapshots carry `layerIndex`. Full entries store every cel (frame-major), the layer list, holds, active layer, and palette; palette-only entries store just colors. `restore()` validates cel ordering against the stored layer count before touching the document. |
| Timeline | `Timeline`, `Document` | Holds come from `frameHoldProvider` (a callback into the document) so the timeline never holds a stale copy. Playback mode (Once/Loop/Ping-Pong) and loop range live in both the timeline (session) and the document (persisted); `DocumentTab::syncTimelineWithDocument()` copies document to timeline, and the timeline panel writes both. |
| Preview | `PreviewPanel`, `DocumentTab::previewTimeline` | A second `Timeline` with the same hold provider; while paused it mirrors the edited frame. `CanvasRenderer` gained onion-next and preview textures. |
| Transforms | `Transform`, `EditorActions::applyTransform` | Pure buffer/region transforms; the editor action picks floating pixels, selection, or cel, and sprite scope rebuilds every cel through `restoreStructure()` (90-degree rotations swap the canvas). |
| Selection | `Selection`, `SelectionTool`, `ToolManager` | Mask operations (ellipse, polygon, color wand, boolean combine, grow/shrink, invert, translate). The tool reads `SelectionShape` and modifier flags from `ToolEvent` and merges the gesture shape with `SelectionCombine`. |
| Palette | `PaletteOps`, `PaletteIO`, `PalettePanel` | Presets, extraction, sorting, duplicates, usage flags, and color replacement in core; five text formats in io; the panel records palette-only history entries, and remapping records a full entry once per gesture. |
| Settings | `Settings`, `Theme`, `TabManager` | `settings.json` and `imgui.ini` in the SDL preferences folder. Layout changes are queued and applied by `TabManager::applyPendingLayout()` at the start of a frame (DockBuilder for built-ins, `LoadIniSettingsFromMemory` for saved layouts). The default layout is only rebuilt when no restored dock split exists. |
| Dialogs | `FileDialog` | Windows common dialogs; AppleScript via `osascript` on macOS; `zenity` then `kdialog` on Linux. A missing backend sets `lastError()`, which `MainWindow::render()` surfaces once. `FRAMENOTE_DIALOG_FORCE_POSIX` compiles the POSIX branch on MSVC as a syntax check. |
| Packaging | `CMakeLists.txt`, `packaging/`, `.github/workflows/build.yml` | Install rules per platform, CPack (ZIP/TGZ/DEB/DragNDrop), optional SDL3 FetchContent (static), asset lookup for installed layouts, command-line file opening. |
| File format | `FileManager` | Version 2 with `minReader`; see README "File format" for the rules. Version 1 loads as one layer. |

### Invariants added in v0.3.0

- Every frame has exactly `layerCount()` cels; `restoreStructure()` and the
  loader reject any other count.
- Full history entries are frame-major and their snapshots must match
  `(i / layerCount, i % layerCount)`.
- Tools never modify a locked or hidden layer: `ToolEvent::layerEditable`
  disables pixel tools, ctrl-drag, delete, and selection lifting.
- Transforms keep the region centered with floor division (`Transform::recenter`)
  so the floating buffer, its start position, and the selection mask move
  together.
- Layout requests are only honored before any window of the frame is submitted.

### Validation (v0.3.0, Windows 10, Visual Studio 2026, SDL 3.4.18)

- Debug and Release builds of the app and both test executables.
- 37 core scenarios and 13 editor scenarios pass (`tests/VALIDATION_RESULTS.txt`).
- Pillow decode checks pass, including the GIF frame-hold timing fixture.
- CPack ZIP package generated and inspected.
- macOS/Linux dialog code compiled with MSVC under `FRAMENOTE_DIALOG_FORCE_POSIX`
  (both the Linux and the `__APPLE__` branch) but not executed on those platforms.

### Remaining limitations after v0.3.0

- Layer rename/visibility/lock/opacity edits and selection masks are not undoable.
- macOS bundle fix-up for a shared SDL3 (`fixup_bundle`) and the Linux dialog
  programs have not been run on real hardware.
- `ToolManager` still shares tool instances across tabs.
- Project PNG data is still Base64 inside JSON.

---

# Framenote Studio v0.2.1: architecture review and fixes

Reviewed and updated: 2026-10-12. This is a source update based on the uploaded
v0.2.0 project. It includes the requested persistence fix, structural undo,
frame thumbnails, and bounded history, plus related fixes found by tracing
editing, persistence, playback, rendering, and export paths.

## How the project works

| Area | Main classes/files | Responsibility and relationships |
|---|---|---|
| Application | `main.cpp` | Owns SDL/ImGui initialization, events, playback ticks, render loop, and shutdown. Document textures now release before the SDL renderer. |
| Document model | `Document`, `Frame`, `Palette` | Document owns ordered frames, canvas dimensions, palette, FPS, file path, and dirty state. Frames store BGRA bytes and separate visible size from backing-buffer size. |
| Editing history | `History`, `Snapshot`, `HistoryEntry` | Drawing snapshots store one frame. Structural/resize entries store the frame list, canvas size, and focused frame. Capture/restore logic lives in the dependency-free core. |
| Session state | `DocumentTab` | Combines document, timeline, selection, history, renderer, view state, stroke state, floating pixels, and recovery identity. Persistent Ctrl-drag state belongs here rather than in temporary panel objects. |
| Tool dispatch | `ToolManager`, concrete tools | One instance per tool, selected through the strategy interface. Tools modify document pixels and use selection clipping. `EditorActions` centralizes floating-pixel commits. |
| UI orchestration | `MainWindow`, `TabManager` | Menus, dialogs, tabs, home/recovery screens, and per-document panels. Panel objects are recreated as the UI renders. |
| Canvas UI | `CanvasPanel*` files | Actions, input routing, pixel/selection/shape previews, panning, and zooming. Canvas rendering precedes input processing, so changes appear on the following render. |
| Timeline UI | `TimelinePanel`, `Thumbnail` | Playback controls, aspect-fitted live thumbnails, frame navigation, and structural edits. Edits are deferred until after the strip has finished iterating. |
| Rendering | `CanvasRenderer`, SDL renderer | Owns canvas/onion/checker textures. Crops larger buffers to visible bounds. Thumbnail rendering uses sampled pixels and horizontal color runs instead of per-frame GPU resources. |
| Persistence | `FileManager`, `AtomicFile`, `RecoveryManager`, `RecentFiles` | Native JSON with embedded PNGs, PNG import, recovery and recent-file metadata. Project and metadata replacements use the same temporary-write helper. |
| Export | `ExportRasterUtils`, `PngExporter`, `GifExporter` | Shared visible-canvas cropping, BGRA-to-RGBA conversion, scaling, background compositing, and dimension validation. GIF has an opt-in local gif-h extension. |

`Canvas` and `Layer` were placeholders in v0.2.1; v0.3.0 turned them into the
compositing and layer metadata modules described above.

### Relationships

```mermaid
flowchart TD
    A["Application: SDL and ImGui"] --> B["MainWindow and TabManager"]
    B --> C["DocumentTab: session state"]
    B --> D["Canvas and timeline panels"]
    C --> E["Document, frames, palette, history"]
    D --> F["Tools and editing actions"]
    F --> E
    D --> G["CanvasRenderer and thumbnails"]
    E --> H["Persistence and exporters"]
```

### Important invariants

- Pixel byte order is BGRA internally and RGBA for image encoders.
- Row stride comes from `bufferWidth()`, never the resized visible width.
- The frame list, history indices, timeline count, and focused frame must change
  together when restoring structural history.
- Commit floating pixels to the original current frame before navigation,
  saving, exporting, resizing, or capturing the inverse history state.
- Autosave waits until a stroke/drag/floating operation is finished.
- SDL textures must be destroyed while their owning renderer is still alive.

## Implemented features

1. Live 48-pixel timeline thumbnails, preserving aspect ratio and showing alpha
   over a theme-aware checkerboard. Offscreen cells are not sampled.
2. Undo/redo for adding, duplicating, deleting, and reordering frames. Context
   menus add Move Left and Move Right.
3. A 64 MiB default budget per document for retained undo and redo snapshots,
   retaining at most 50 undo steps. Edit → Undo Memory offers 32/64/128/256 MiB.
4. Windows-compatible replacement saves without deleting the original first.

An edit larger than the selected history budget clears history to avoid undoing
across an unrecorded structural change. Temporary captures and live document
memory are outside the retained-history budget.

## Bugs fixed

| Area | Previous behavior | Result |
|---|---|---|
| Windows project/recovery saves | CRT rename fails when the destination already exists. | Closed temporary files replace destinations with `MoveFileExW`; POSIX uses filesystem rename. Errors preserve the old target and remove temporary files. |
| Structural editing | Frame operations bypassed history; insertions/deletions invalidated drawing indices. | Complete structural entries restore the frame list before subsequent drawing undo/redo. |
| Drawing redo | Every undo captured every document frame, including for single-frame edits. | Inverse capture matches the entry being undone/redone. |
| Memory | Fifty full snapshots had no byte budget. | Combined undo/redo retention is bounded and configurable. Oversized edits create a history barrier. |
| Timeline deletion | Deleting inside a loop left iteration using the old frame count. | Structural actions execute after rendering the strip. |
| Redo shortcut | Ctrl+Shift+Z satisfied the undo condition before running redo. | Undo excludes Shift; the chord performs only redo. |
| Shortcut overlap | O selected Ellipse and also toggled onion skin. | O selects Ellipse only; onion skin stays on its checkbox/menu controls. |
| Modal dialogs | Global shortcuts could reach the editor behind an open popup. | Global shortcut processing respects popup blocking. |
| Resize editing | Move and Selection lifted pixels using visible width as row stride. | Both use backing-buffer width, preserving the correct rows after shrinking. |
| Resize undo | Selection bounds could remain at the wrong canvas size. | Selection and renderer bounds synchronize during resize and history restore. |
| Ctrl-drag | Its state reset because CanvasPanel is recreated each render; whole-canvas lifting also did not erase the source. | Drag state persists in DocumentTab, and whole-canvas Ctrl-drag erases/stamps correctly. |
| Floating edits | Frame changes or persistence could operate while pixels were lifted from their source frame. | Shared commits resolve floats before these actions; snapshots include the complete visible state. |
| Playback during editing | Playback could advance while a stroke was being drawn. | Starting a stroke/drag pauses playback; shortcut changes wait for active interactions to finish. |
| Playback timing | Tick advanced only one frame after a slow render; nonlooping playback remained active at the end. | Tick accounts for elapsed frame intervals and stops at the last nonlooping frame. |
| GIF orientation | Top-down raster data was vertically flipped again. | GIF output preserves the canvas orientation. |
| GIF alpha/disposal | Encoder ignored source alpha; unchanged-pixel optimization could conflict with transparent full frames. | Binary alpha and restore-background disposal encode complete frames without trails. |
| GIF timing/errors | A fixed rounded delay changed average FPS; close errors were ignored. | Centisecond delays alternate to preserve average timing; write/close failures report errors. |
| Export allocation | Large scale factors could overflow signed size calculations or request unreasonable buffers. | Validate dimensions and a 256 MiB raster limit before opening output files; use unsigned allocation sizes. |
| Native input | Base64 accumulators used signed shifts; malformed suffixes could be silently ignored. | Unsigned accumulation and syntax checks reject corrupt Base64. |
| PNG input | Dimension checks occurred after decompression, and embedded PNGs lacked the same checks. | Read image metadata first and enforce dimension limits before decompression. |
| Native FPS | Loader accepted 120 FPS even though document/editor clamp at 60. | Validation consistently supports 1–60 FPS. |
| PNG sequence order | Lexicographic sorting put frame10 before frame2. | Numeric filename segments sort naturally without integer conversion overflow. |
| Autosave metadata | Recovery/recent indexes were directly truncated; failed autosaves retried every render. | Index replacements are atomic and failures are rate-limited/logged. Saved-tab recovery entries are cleared. |
| Windows filenames | Native dialogs used ANSI paths, conflicting with SDL UTF-8 drag/drop paths. | Wide native dialogs return UTF-8; project/image/GIF file access uses the corresponding Unicode APIs. |
| Shutdown | Tab-owned textures could be destroyed after SDL had already freed the renderer and its textures. | Document lifetime ends before renderer shutdown. |
| Builds/dependencies | Asset copy was Windows-only; fresh ImGui checkout lacked the required docking branch; setup overwrote vendored changes. | All platforms copy assets; setup selects docking, preserves existing files, and applies the gif-h extension when needed. |
| C++ declarations | Eyedropper relied on a transitive declaration of INT_MAX; ToolEvent fields could be uninitialized. | Explicit `<climits>` and safe ToolEvent defaults. |

## Validation

- Full Debug editor compilation and linking against SDL3 3.4.4 and the supplied
  Dear ImGui sources on Linux.
- 19 core regression scenarios and 9 editor regression scenarios.
- The editor suite runs the actual SDL software renderer, ImGui backends,
  MainWindow, TabManager, and production panel/tool code with synthetic input.
- AddressSanitizer and UndefinedBehaviorSanitizer runs of both suites.
  LeakSanitizer is disabled because this execution environment cannot perform
  its process inspection; this is not a leak-test result.
- Independent Pillow decoding checks for PNG/GIF orientation, channels, alpha,
  frame disposal, loop behavior, scaling, and 60 FPS cumulative GIF timing.
- Rendered dark/light timeline thumbnails inspected visually.
- Shell dependency script syntax and the local gif-h patch checked.

See `tests/VALIDATION_RESULTS.txt` for the final captured results. See README for
build/test commands. Old cached binaries and Git metadata are excluded from this
source package to prevent running the pre-fix executable.

## Remaining limitations and next work

- The Windows-specific replacement and native-dialog branches need a Windows
  build/runtime check. Linux tests do not validate those OS calls. Recommended
  checks: overwrite the same project twice, trigger two autosaves to one recovery
  file, use an accented filename, and attempt a save to a read-only location.
- Native open/save dialogs remain Windows-only. The Linux build used here is
  headless; interactive desktop, HiDPI, and macOS behavior were not validated.
- Palette changes, FPS changes, and selection masks are not themselves undoable.
  Undo/redo clears transient selections rather than restoring mask history.
- Layers and advanced transforms remain planned features.
- GIF is limited to 256 colors and binary alpha. Alpha below 128 is transparent;
  partial alpha should use PNG. Timing is quantized to centiseconds.
- Very large projects can still consume significant document, selection, and
  texture memory. The history limit is not a total application memory cap.
- Project PNG data is still Base64 inside JSON. A compressed container and
  format migrations would be useful future work before v1.0.
- ToolManager still shares tool instances across tabs. Stroke/drag entry points
  reset tool state, but a broader tab/tool-state refactor would make future
  simultaneous editing and complex tools easier to reason about.

The audit and tests cover the paths above; they are not a claim that every
possible editor interaction has been verified.
