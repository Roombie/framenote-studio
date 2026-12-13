# Platform services

Milestone 2 moves operating-system operations behind capability-oriented
interfaces. The editor model and application commands do not depend on these
interfaces; frontends select a host at startup through `PlatformServices`.

## Contracts

- `IKeyValueStorage`: asynchronous opaque-byte persistence for settings,
  recovery data and browser-compatible storage.
- `IFileService`: asynchronous open/save selection and resource byte transport.
- `IClipboardService`: permission/failure-aware text clipboard operations.
- `IShellService`: external URLs and optional file-manager reveal.
- `IClock`: monotonic time.
- `ITaskScheduler`: main/background task boundary.
- `ILifecycleService`: active/background/suspended/terminating state.
- `PlatformCapabilities`: feature discovery rather than scattered platform
  preprocessor checks.

Callbacks may complete later. The desktop implementation currently completes
dialog and storage operations synchronously, but portable callers must not rely
on that behavior.

## Desktop adapter

`DesktopPlatformServices` is installed after SDL initialization. It provides
preference-directory storage with atomic replacement, desktop file dialogs,
clipboard and URL integration, native file reveal, monotonic time and a safe
synchronous task-scheduler baseline.

Windows file reveal uses `SHOpenFolderAndSelectItems`; no shell command is
constructed from a user-controlled path.

## Current frontend migration

The existing ImGui frontend uses `PlatformDialogBridge` temporarily because its
menu code expects immediate return values. Actual platform work still passes
through `IFileService`. The retained-mode frontend must use callbacks directly.

Settings, recent-file metadata and recovery data use `IKeyValueStorage`.
Recovery projects are serialized to bytes and loaded through storage, so their
identity no longer has to be a native filesystem path.

## Future web host

An Emscripten host can implement the same contracts with browser pickers and
downloads, IndexedDB, permission-aware clipboard APIs, `performance.now`, and
browser lifecycle events. Unsupported behavior is exposed through capabilities
and ordinary callback failures.
