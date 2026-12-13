# Portable foundation

Milestone 1 separates the editor model from desktop transport and establishes
the boundaries required by Windows, macOS, Linux and a future WebAssembly host.

## Dependency direction

```
framenote_core <- framenote_application <- frontend
       ^
       +--------- framenote_formats <---- platform byte transport
```

- `framenote_core` contains the document, frames, layers, history, selection,
  palette, timeline and transforms. It has no SDL, ImGui or OS dependencies.
- `framenote_application` owns portable editor commands. Commands create one
  undoable transaction and are the future controlled boundary for plugins.
- `framenote_formats` serializes projects to/from byte buffers and implements
  portable image/export codecs. Its path APIs are compatibility adapters only.
- Desktop UI and platform services remain outside these libraries.

## Project transport

Portable hosts call `FileManager::serialize()` and
`FileManager::deserialize()`. Desktop code may continue calling `save()` and
`load()` while platform services are introduced in the next milestone.

`DocumentOrigin` replaces the assumption that every document is identified by
a local path. `opaqueId` is interpreted only by its owning host.

## Untrusted input limits

`ProjectLimits` caps project bytes, embedded cel data, decoded pixel memory,
frame count, layer count, palette size and layer-name size before large
allocations. Embedded PNG buffers may not exceed their declared canvas.

## Command boundary

`EditorCommandExecutor` currently covers frame/layer structure, frame holds and
layer metadata. The existing timeline and most layer-panel mutations use this
gateway. Pixel gestures and complex merge/flatten operations remain specialized
transactions until their command payload and coalescing rules are defined.

## Compatibility rules

- Existing `.framenote` version 1 and 2 files remain supported.
- The file format version is unchanged because the serialized schema is
  unchanged.
- The legacy `Document::filePath()` API remains as a desktop bridge and maps to
  a local-file `DocumentOrigin`.
- Existing UI code remains operational during the retained-UI migration.

## Headless validation

The portable libraries are separate CMake targets. `FramenoteCoreTests` links
only the portable targets and exercises byte round-tripping, origins, resource
limits, commands, undo/redo, formats and exports.
