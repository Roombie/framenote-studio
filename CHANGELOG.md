# Changelog

All notable changes to Framenote Studio are documented here.

---

## [v0.3.0] — 2026-10-12

This release implements every item that the v0.2.x roadmap listed under
"Future versions".

### Added

- **Layer system.** Documents now hold a list of layers shared by every frame,
  with one cel per layer per frame. Layers have a name, visibility, lock, and
  opacity; the canvas, thumbnails, exports, and the eyedropper use the blended
  composite while tools edit the active layer. A Layers panel supports add,
  duplicate, delete, rename (double-click), drag reorder, merge down, flatten,
  and per-layer opacity, plus a Layer menu with `Shift+N` (new) and `Ctrl+E`
  (merge down). Locked or hidden layers refuse pixel edits and show a banner.
- **Advanced transforms.** Edit → Transform flips and rotates the floating
  pixels, the selection, or the current layer frame (`Shift+H`, `Shift+V`,
  `Shift+R`, `Shift+T`, Rotate 180). Sprite → Flip/Rotate Sprite apply to every
  frame and layer; 90° sprite rotations swap the canvas size. All are undoable.
- **Advanced selection modes.** Rectangle, ellipse, lasso, and magic wand
  shapes (with tolerance and contiguous/global options); `Shift` adds, `Alt`
  (or right-drag) subtracts, `Shift+Alt` intersects; Deselect (`Ctrl+D`),
  Invert (`Ctrl+Shift+I`), Select Layer Content, Grow, and Shrink.
- **Timeline improvements.** Per-frame holds (right-click → Hold slider, shown
  as a `xN` badge), Insert Before/After, drag-and-drop frame reordering, loop
  range markers (Set Loop Start/End Here), Once/Loop/Ping-Pong playback modes,
  total duration readout, auto-scroll to the current frame, Clear Frame, and a
  next-frame onion skin (red) next to the previous-frame ghost (blue).
- **Animation preview.** A Preview panel with its own playback head that keeps
  looping while you draw, with Fit/1x/2x/4x/8x zoom, 0.25x–2x speed, and an
  optional checkerboard. While paused it mirrors the frame being edited.
- **Palette workflows.** Presets (Framenote Default, PICO-8, Sweetie 16,
  Endesga 32, Game Boy, 1-bit, Grayscale 8), import/export of Framenote `.pal`,
  GIMP `.gpl`, JASC `.pal`, Paint.NET `.txt`, and hex `.hex` lists, Palette
  from Sprite, Sort by Hue/Lightness, Remove Duplicates, Remove Unused Colors,
  and an optional "remap pixels when editing colors" mode. Palette operations
  are undoable (palette-only history entries; remaps record a full snapshot).
- **Workspace settings.** `settings.json` in the preferences folder stores
  theme, UI scale, timeline thumbnail size, autosave interval, default document
  size/FPS, palette remap preference, panel visibility, and saved layouts.
  View → Panels toggles each panel; View → Layout offers Default, Animation,
  and Painting presets plus "Save Current Layout As…" and Reset. The Dear ImGui
  ini now lives in the preferences folder and persists between launches.
  Edit → Preferences… edits the settings; a Notice dialog reports
  compatibility-mode loads.
- **Cross-platform native file dialogs.** macOS uses AppleScript through
  `osascript`; Linux uses `zenity` or `kdialog` and reports a clear error when
  neither is installed. Filters keep the Windows string convention.
- **macOS and Linux packaging.** CMake install rules, a macOS app bundle with
  `nibbit.icns`, Linux `.desktop`, MIME type, and icon files, CPack targets
  (ZIP, TGZ, DEB, DragNDrop), `FRAMENOTE_FETCH_SDL3` to build SDL3 from source,
  asset lookup for installed layouts, files passed on the command line are
  opened at startup, and a GitHub Actions workflow that builds, tests, and
  packages on Windows, Linux, and macOS.
- **Format versioning.** `.framenote` version 2 adds `minReader`, `app`,
  `layers`, `activeLayer`, per-frame `hold` and `cels`, and `playback`
  (mode and loop range). Version 1 files load as a single layer; files from
  newer apps load in compatibility mode when their `minReader` allows it and
  are otherwise rejected with an explanatory message.
- 18 new core regression scenarios and 4 new editor scenarios, plus a Pillow
  check for GIF frame holds.

### Changed

- History entries record the layer of each cel snapshot; structural entries
  also store the layer list, holds, active layer, and palette.
- GIF export honors frame holds with cumulative delay rounding.
- Playback uses holds, playback modes, and loop ranges; `Enter` still toggles
  play/pause and `Loop` became a mode selector.
- Tool shortcuts ignore `Shift` so `Shift+letter` chords can be used.
- `.framenote` files are now written as version 2 and cannot be opened by
  v0.2.x builds.

### Fixed

- Palette color extraction decodes ARGB correctly.

### Known limitations

- Layer rename, visibility, lock, and opacity changes are not undoable (like
  FPS changes); structural layer edits are.
- Selection masks are not part of history; undo clears transient selections.
- The macOS and Linux dialog and packaging paths were compiled and reviewed on
  Windows but not executed on those platforms.

---

## [v0.2.1] — 2026-10-12

- Added live timeline thumbnails, undoable frame operations, and frame reordering.
- Added a 64 MiB default history budget, selectable from Edit → Undo Memory.
- Fixed Windows overwrite saves using a same-directory temporary replacement.
- Fixed Ctrl+Shift+Z, overlapping ellipse/onion shortcuts, and modal shortcut handling.
- Fixed Move/Selection stride after canvas shrinking and Ctrl-drag state/erasing.
- Fixed floating pixel commits before frame changes, save, export, and history capture.
- Fixed renderer/selection bounds during resize undo and SDL texture shutdown order.
- Fixed GIF orientation, binary transparency, disposal, output errors, and timing.
- Added export allocation bounds, strict Base64 validation, early PNG size validation,
  consistent FPS validation, and natural PNG sequence ordering.
- Made recovery/recent indexes atomic, deferred autosave during active edits,
  rate-limited autosave errors, and removed saved-tab recovery entries.
- Added UTF-8 Windows dialog/import/export paths and platform-independent asset copying.
- Added core and real SDL/ImGui editor regression suites plus Pillow decoding checks.

---

## [v0.2.0] — 2026-05-02

### Added

- Tool icons for all drawing and editing tools
- Brush size control with `[` and `]` shortcuts
- Basic palette editing
- Selection tool with marching ants outline
- Move tool with full-canvas and floating-pixel behavior
- Line, rectangle, and ellipse tools with filled/outline modes
- Shape previews that match the final committed result
- Selection-aware drawing, erasing, fill, line, rectangle, and ellipse behavior
- Recent projects home screen with thumbnails, pinning, and path display
- Recovery files UI for crash recovery
- Drag-and-drop file opening for `.framenote` files
- Canvas resize support
- Onion skinning with configurable opacity
- Per-document FPS and animation state
- Reorderable tabs including the Home tab
- Home screen interaction blocking while any modal is open
- Modal centering and viewport-clamping so dialogs stay visible on window resize
- Dark and light theme support with theme-aware recent project thumbnails
- Export current frame as PNG, animation as PNG sequence, or animation as GIF
- Per-tab undo/redo history
- Keyboard shortcut for canvas size dialog (`C`)

### Fixed

- Recent project card hover state incorrectly active while a modal was open
- Modal dialogs drifting off-screen after the application window was resized
- Recent project card backgrounds and borders not reflecting the active theme
- Framenote project file paths not being normalized on save
- Red/blue channel swap during PNG and GIF export
- Canvas export and save correctly respecting visible canvas size when the backing buffer is larger

### Changed

- CanvasPanel split into `CanvasPanel`, `CanvasPanelActions`, `CanvasPanelInput`, and `CanvasPanelRender` for maintainability
- Selection-aware pixel clipping centralized into `SelectionPixelClip` so all drawing tools behave consistently
- All modal dialogs share positioning helpers from `ModalUtils`
- New Document modal moved into the home tab window context so popup state is always consistent
- Improved save/load validation and error reporting
- CMake exporter sources cleaned up

---

## [v0.1.0] — Initial release

- Basic pixel canvas with pencil and eraser tools
- Frame-by-frame timeline
- Animation playback
- `.framenote` save/load format
- PNG export
- GIF export

## Retained UI foundation milestone

- Added a portable retained widget tree with measure/layout, painting,
  clipping, hit testing, focus, pointer capture and invalidation.
- Added modal overlays, scrolling, UTF-8/IME text input, DPI-scale tracking and
  accessibility metadata.
- Added initial stack, button, text-field and scroll-view controls.
- Added six headless retained-UI regression scenarios while keeping the ImGui
  production frontend intact.

## Platform services milestone

- Added capability-oriented contracts for files, key-value storage, clipboard,
  shell integration, clock, tasks and application lifecycle.
- Added a Windows/macOS/Linux desktop service adapter and installed it at the
  application boundary.
- Routed settings, recent-file metadata and recovery projects through storage
  services; recovery projects now travel as serialized bytes.
- Removed direct shell command execution and direct platform calls from UI
  code, including file reveal, links and file-dialog entry points.
- Added headless service-contract regression tests and WebAssembly host
  guidance.

## Portable foundation milestone

- Split the headless model, application commands, and project codecs into
  reusable CMake libraries with no SDL/ImGui dependency in the core.
- Added byte-based `.framenote` serialization/deserialization while preserving
  desktop path adapters.
- Added portable document origins for local files, browser handles, recovery,
  and future storage providers.
- Added an undoable editor-command gateway for frame/layer structure, holds,
  and layer metadata; migrated timeline and common layer actions to it.
- Added project resource limits before large untrusted-file allocations.
- Added regression coverage for byte transport, origins, limits, and commands.

