# Slate Input Debugger

Slate Input Debugger is an Unreal Engine 5.6 editor plugin for tracing Slate and UMG input routing.

## v0.1.0

The first release focuses on:

- Slate route steps from `FSlateDebugging::IWidgetInputRoutingEvent`
- The Slate widget that returned `FReply::Handled`
- `FReply` side effects such as mouse capture, drag detection, drag/drop, and focus changes
- Best-effort Slate to UMG owner resolution
- Aggregated high-frequency logging for `MouseMove`, touch move events, and `DragOver`
- Route owner and continuous owner display for mouse capture, drag detection, and drag/drop sessions
- Automatic Slate/UMG tree focus for handled widgets and continuous input owners
- Automatic tree refresh with Slate and UMG view modes

Open it from:

```text
Window -> Developer Tools -> Slate Input Debugger
```

This is an editor-only tool and does not target shipping builds.

## Installation

Copy the `SlateInputDebugger` folder into your project's `Plugins` directory, then enable it in the `.uproject`:

```json
{
  "Name": "SlateInputDebugger",
  "Enabled": true
}
```

The plugin targets Unreal Engine 5.6.
