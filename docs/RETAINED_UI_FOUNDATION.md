# Retained UI foundation

Milestone 3 introduces a small platform-neutral retained-mode toolkit while the
existing ImGui editor remains the production frontend.

## Implemented foundation

- Persistent `Widget` ownership with explicit parent/context attachment.
- Measure and layout passes in logical coordinates.
- Abstract paint commands and a recording painter for headless tests.
- Nested clipping.
- Reverse-order hit testing.
- Pointer routing, bubbling and per-pointer capture.
- Keyboard focus, focus traversal and event bubbling.
- UTF-8 text input, composition state and codepoint-aware backspace.
- Modal/non-modal overlay stack.
- Scroll view with bounded offsets and wheel routing.
- Display-scale tracking without mixing physical and logical coordinates.
- Separate layout and paint invalidation; a rendered idle tree becomes clean.
- Accessibility roles, labels and values on persistent widgets.
- Initial reusable controls: vertical/horizontal stack, button, text field and
  scroll view.

The toolkit has no SDL, ImGui or operating-system dependency. It is built as
`framenote_retained_ui` and validated through `FramenoteRetainedUiTests`.

## Current boundary

This milestone deliberately does not replace editor panels or implement a
renderer backend. The next vertical slice should add an SDL painter/event
adapter and use these widgets for a canvas shell, tool rail, color tray,
transport controls and a virtualized timeline.

The existing ImGui frontend remains operational until the retained frontend
reaches workflow parity and passes desktop/WebAssembly validation.
