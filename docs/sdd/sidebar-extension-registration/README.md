# Sidebar extension registration

Shell reads `${XDG_CONFIG_HOME:-$HOME/.config}/holonight/sidebar-extensions.json` when it starts. To enable a local tab, add its registration and restart Shell.

```json
[
  {
    "id": "example.tools",
    "label": "Tools",
    "icon": "applications",
    "iconSource": "extensions/tools.svg",
    "component": "extensions/Tools.qml",
    "preferredWidth": 360,
    "enabled": true
  }
]
```

Each unique ID identifies one tab. Built-in IDs are reserved. The optional `iconSource` accepts an absolute local SVG path or a path relative to the manifest directory. Shell renders symbolic SVG artwork at 24 logical pixels using the sidebar foreground for the current selection state. The required `icon` uses the built-in icon lookup and serves as the fallback when artwork is absent, invalid, or fails to render. Older Shell builds use `icon`. The component path can be absolute or relative to the manifest directory. The preferred width is optional and defaults to 360 logical pixels. A component may expose `preferredHeight` for sizing. Its Loader is active only while its tab is visible. Enable only QML that you trust to run inside the shell process.

The same registry provides the tab buttons and content sources. Built-in registration order is preserved for the shell surface's numeric tab state, and tab-to-tab navigation uses IDs.

Use `holonight-shell --open-sidebar [tab-id]` from extensions, scripts, or
keybindings. With no ID, or with an unknown or disabled ID, the command opens
Overview. A registered ID selects its tab, including when the sidebar is already
open. The command targets the focused monitor and falls back to the primary
monitor when focus is unavailable. It exits with an error if it cannot connect
to the running shell.
